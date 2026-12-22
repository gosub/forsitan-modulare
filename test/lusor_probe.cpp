// lusor_probe - the standalone generator and measurement harness for the
// lusor engine. It drives the headers in src/lusor/ directly and needs no
// Rack. doc/design/lusor.md 9 lists what it counts.
//
//   ./lusor_probe gen --seed N --bars 64 --style sonatina --out file.mid
//       writes a standard MIDI file: the right hand on channel 1, the left
//       on channel 2, the sustain pedal on both, a marker at each phrase.
//       More options: --perf <performance style> --bpm N --root 0..11
//       --scale major|minor --mode strict|harmonic|free, and one for each
//       control, 0..1: --density --energy --variation --rubato
//       --articulation --register --chromaticism --phrase --balance
//   ./lusor_probe list       the styles of writing and performance styles
//   ./lusor_probe measure    what can be counted:
//       key compliance in STRICT (must be 100%), pitch range per hand,
//       events per beat against DENSITY, velocity spread against ENERGY,
//       timing deviation against RUBATO, phrase lengths against PHRASE
//       LENGTH, drift from the clock at phrase boundaries (must be zero),
//       the same notes from the same seed, one layer per control, how the
//       melody treats the chord, what tells the styles of writing apart
//       (chord size, harmonic rhythm, falling fifths, swing ratio,
//       anticipation, fourths, parallel motion, repetition, five-note
//       melody, pedal points), and the engine's CPU.
//       "In the scale" is always the seven-note mode the style puts in force
//       for the SCALE setting (keyScale in src/lusor/tables.hpp).
//
// `measure` exits nonzero on a failed check. Whether the result sounds like
// someone playing is not something it can say: that is the audition's job.

#include "../src/lusor/engine.hpp"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

using namespace lusor;

static int failures = 0;

static void check(bool ok, const char* what) {
    printf("  %s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++failures;
}

static std::vector<Phrase> render(const Params& p, uint64_t seed, int bars) {
    Engine e;
    e.params = p;
    e.reset(seed);
    e.setLength(bars);
    std::vector<Phrase> out;
    while (!e.finished()) {
        out.push_back(Phrase());
        e.next(out.back());
    }
    return out;
}

static int writingByName(const char* name) {
    for (int i = 0; i < kWritingCount; ++i)
        if (!strcmp(kWritings[i].name, name)) return i;
    return -1;
}
static int performerByName(const char* name) {
    for (int i = 0; i < kPerformerCount; ++i)
        if (!strcmp(kPerformers[i].name, name)) return i;
    return -1;
}

static const char* cadenceName(int c) {
    return c == CAD_HALF ? "half" : (c == CAD_AUTHENTIC ? "authentic" : "deceptive");
}
static const char* textureName(int t) {
    static const char* n[TEX_COUNT] = {"melody", "arpeggio", "chordal", "repetition", "rest", "climax"};
    return n[t];
}

// ---- standard MIDI file ------------------------------------------------------

struct MidiEvent {
    long tick;
    int order;  // at one tick: note-offs, then the pedal, then note-ons
    std::vector<unsigned char> bytes;
};

static void putVar(std::vector<unsigned char>& o, unsigned long v) {
    unsigned char buf[5];
    int n = 0;
    buf[n++] = (unsigned char)(v & 0x7f);
    while ((v >>= 7)) buf[n++] = (unsigned char)((v & 0x7f) | 0x80);
    while (n) o.push_back(buf[--n]);
}
static void put32(std::vector<unsigned char>& o, unsigned long v) {
    for (int s = 24; s >= 0; s -= 8) o.push_back((unsigned char)((v >> s) & 0xff));
}
static void put16(std::vector<unsigned char>& o, unsigned v) {
    o.push_back((unsigned char)((v >> 8) & 0xff));
    o.push_back((unsigned char)(v & 0xff));
}

static void sortEvents(std::vector<MidiEvent>& ev) {
    // insertion-stable sort by (tick, order)
    for (size_t i = 1; i < ev.size(); ++i) {
        MidiEvent x = ev[i];
        size_t j = i;
        while (j > 0 && (ev[j - 1].tick > x.tick ||
                         (ev[j - 1].tick == x.tick && ev[j - 1].order > x.order))) {
            ev[j] = ev[j - 1];
            --j;
        }
        ev[j] = x;
    }
}

static void putTrack(std::vector<unsigned char>& file, std::vector<MidiEvent>& ev) {
    sortEvents(ev);
    std::vector<unsigned char> t;
    long last = 0;
    for (size_t i = 0; i < ev.size(); ++i) {
        putVar(t, (unsigned long)(ev[i].tick - last));
        last = ev[i].tick;
        t.insert(t.end(), ev[i].bytes.begin(), ev[i].bytes.end());
    }
    putVar(t, 0);
    t.push_back(0xff);
    t.push_back(0x2f);
    t.push_back(0x00);
    file.push_back('M'); file.push_back('T'); file.push_back('r'); file.push_back('k');
    put32(file, (unsigned long)t.size());
    file.insert(file.end(), t.begin(), t.end());
}

static MidiEvent meta(long tick, int type, const std::string& text) {
    MidiEvent e;
    e.tick = tick;
    e.order = 0;
    e.bytes.push_back(0xff);
    e.bytes.push_back((unsigned char)type);
    putVar(e.bytes, (unsigned long)text.size());
    e.bytes.insert(e.bytes.end(), text.begin(), text.end());
    return e;
}
static MidiEvent chan(long tick, int order, int status, int a, int b) {
    MidiEvent e;
    e.tick = tick;
    e.order = order;
    e.bytes.push_back((unsigned char)status);
    e.bytes.push_back((unsigned char)a);
    e.bytes.push_back((unsigned char)b);
    return e;
}

static const int kPpq = 480;
// One silent beat before the first bar: the melody may come in a little
// ahead of it.
static const double kLeadIn = 1.0;

static long tickOf(double beat) {
    double t = (beat + kLeadIn) * kPpq;
    return t < 0 ? 0 : (long)(t + 0.5);
}

static bool writeMidi(const char* path, const std::vector<Phrase>& ph, const Params& p) {
    std::vector<MidiEvent> conductor, rh, lh;
    const Writing& w = kWritings[writingIndex(p)];

    // tempo
    {
        unsigned long us = (unsigned long)(60000000.0 / p.bpm + 0.5);
        std::string t;
        t.push_back((char)((us >> 16) & 0xff));
        t.push_back((char)((us >> 8) & 0xff));
        t.push_back((char)(us & 0xff));
        conductor.push_back(meta(0, 0x51, t));
        std::string ts;
        ts.push_back((char)w.beatsPerBar);
        ts.push_back(2);
        ts.push_back(24);
        ts.push_back(8);
        // The lead-in beat stands before the first bar line.
        conductor.push_back(meta(tickOf(0.0), 0x58, ts));
    }
    for (size_t i = 0; i < ph.size(); ++i) {
        const PhrasePlan& pl = ph[i].plan;
        char buf[160];
        snprintf(buf, sizeof buf, "phrase %d: %d bars, %s cadence, %s, material %d", pl.index + 1,
                 pl.bars, cadenceName(pl.cadence), textureName(pl.texture), pl.material);
        conductor.push_back(meta(tickOf(pl.start), 0x06, buf));
        for (size_t c = 0; c < ph[i].chords.size(); ++c) {
            const Chord& ch = ph[i].chords[c];
            std::string name = chordSpelling(w, p, ch.id).name;
            if (ch.bass) name += "6";
            conductor.push_back(meta(tickOf(ch.on), 0x01, name));
        }
    }
    rh.push_back(meta(0, 0x03, "right hand"));
    lh.push_back(meta(0, 0x03, "left hand"));
    rh.push_back(chan(0, 0, 0xc0, 0, 0));
    rh.back().bytes.pop_back();
    lh.push_back(chan(0, 0, 0xc1, 0, 0));
    lh.back().bytes.pop_back();

    for (size_t i = 0; i < ph.size(); ++i) {
        for (size_t k = 0; k < ph[i].played.size(); ++k) {
            const Played& q = ph[i].played[k];
            std::vector<MidiEvent>& tr = q.hand == HAND_RIGHT ? rh : lh;
            int chn = q.hand == HAND_RIGHT ? 0 : 1;
            long on = tickOf(q.on), off = tickOf(q.off);
            if (off <= on) off = on + 1;
            tr.push_back(chan(on, 2, 0x90 | chn, q.pitch, q.vel));
            tr.push_back(chan(off, 0, 0x80 | chn, q.pitch, 0));
        }
        for (size_t k = 0; k < ph[i].pedal.size(); ++k) {
            const PedalEvent& pe = ph[i].pedal[k];
            long t = tickOf(pe.t);
            rh.push_back(chan(t, 1, 0xb0, 64, pe.down ? 127 : 0));
            lh.push_back(chan(t, 1, 0xb1, 64, pe.down ? 127 : 0));
        }
    }

    std::vector<unsigned char> file;
    file.push_back('M'); file.push_back('T'); file.push_back('h'); file.push_back('d');
    put32(file, 6);
    put16(file, 1);
    put16(file, 3);
    put16(file, kPpq);
    putTrack(file, conductor);
    putTrack(file, rh);
    putTrack(file, lh);

    FILE* f = fopen(path, "wb");
    if (!f) return false;
    size_t n = fwrite(file.data(), 1, file.size(), f);
    fclose(f);
    return n == file.size();
}

// ---- gen -------------------------------------------------------------------

static int cmdList() {
    printf("styles of writing:");
    for (int i = 0; i < kWritingCount; ++i) printf(" %s", kWritings[i].name);
    printf("\nperformance styles:");
    for (int i = 0; i < kPerformerCount; ++i) printf(" %s", kPerformers[i].name);
    printf("\n");
    return 0;
}

static int cmdGen(int argc, char** argv) {
    Params p;
    uint64_t seed = 1;
    int bars = 64;
    const char* out = "lusor.mid";
    bool quiet = false;
    for (int i = 2; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--quiet") { quiet = true; continue; }
        if (i + 1 >= argc) { fprintf(stderr, "%s needs a value\n", a.c_str()); return 2; }
        const char* v = argv[++i];
        if (a == "--seed") seed = strtoull(v, 0, 10);
        else if (a == "--bars") bars = atoi(v);
        else if (a == "--out") out = v;
        else if (a == "--bpm") p.bpm = (float)atof(v);
        else if (a == "--root") p.root = ((atoi(v) % 12) + 12) % 12;
        else if (a == "--style") {
            p.writing = writingByName(v);
            if (p.writing < 0) { fprintf(stderr, "no style of writing '%s'\n", v); cmdList(); return 2; }
        } else if (a == "--perf") {
            p.performer = performerByName(v);
            if (p.performer < 0) { fprintf(stderr, "no performance style '%s'\n", v); cmdList(); return 2; }
        } else if (a == "--scale") p.scale = !strcmp(v, "minor") ? SCALE_MINOR : SCALE_MAJOR;
        else if (a == "--mode")
            p.keyMode = !strcmp(v, "free") ? KEY_FREE : (!strcmp(v, "harmonic") ? KEY_HARMONIC : KEY_STRICT);
        else if (a == "--density") p.density = (float)atof(v);
        else if (a == "--energy") p.energy = (float)atof(v);
        else if (a == "--variation") p.variation = (float)atof(v);
        else if (a == "--rubato") p.rubato = (float)atof(v);
        else if (a == "--articulation") p.articulation = (float)atof(v);
        else if (a == "--register") p.registerPos = (float)atof(v);
        else if (a == "--chromaticism") p.chromaticism = (float)atof(v);
        else if (a == "--phrase") p.phraseLength = (float)atof(v);
        else if (a == "--balance") p.balance = (float)atof(v);
        else { fprintf(stderr, "unknown option %s\n", a.c_str()); return 2; }
    }
    if (bars < 4) bars = 4;
    std::vector<Phrase> ph = render(p, seed, bars);
    if (!writeMidi(out, ph, p)) {
        fprintf(stderr, "cannot write %s\n", out);
        return 1;
    }
    if (!quiet) {
        size_t notes = 0;
        double beats = 0;
        for (size_t i = 0; i < ph.size(); ++i) {
            const PhrasePlan& pl = ph[i].plan;
            notes += ph[i].played.size();
            beats = pl.end();
            printf("phrase %2d  bar %3d  %d bars  %-9s %-10s material %d :", pl.index + 1,
                   (int)(pl.start / pl.beatsPerBar) + 1, pl.bars, cadenceName(pl.cadence),
                   textureName(pl.texture), pl.material);
            for (size_t c = 0; c < ph[i].chords.size(); ++c)
                printf(" %s%s", chordSpelling(kWritings[writingIndex(p)], p, ph[i].chords[c].id).name,
                       ph[i].chords[c].bass ? "6" : "");
            printf("\n");
        }
        printf("%s: %zu notes, %.0f beats, %.1f s at %.0f bpm, %s / %s\n", out, notes, beats,
               beats * 60.0 / p.bpm, p.bpm, kWritings[writingIndex(p)].name,
               kPerformers[performerIndex(p)].name);
    }
    return 0;
}

// ---- measure -----------------------------------------------------------------

struct Stats {
    double n, sum, sq, mn, mx;
    Stats() : n(0), sum(0), sq(0), mn(1e30), mx(-1e30) {}
    void add(double x) {
        ++n;
        sum += x;
        sq += x * x;
        if (x < mn) mn = x;
        if (x > mx) mx = x;
    }
    double mean() const { return n > 0 ? sum / n : 0; }
    double sd() const {
        if (n < 2) return 0;
        double m = mean();
        double v = sq / n - m * m;
        return v > 0 ? std::sqrt(v) : 0;
    }
};

static const char* noteName(int pitch) {
    static char buf[4][24];
    static int k = 0;
    static const char* names[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    k = (k + 1) & 3;
    snprintf(buf[k], sizeof buf[k], "%s%d", names[((pitch % 12) + 12) % 12], pitch / 12 - 1);
    return buf[k];
}

static const int kSeeds = 6;
static const int kBars = 64;

static void measureKey() {
    printf("key compliance in STRICT (notes inside the style's mode for the SCALE setting)\n");
    long total = 0, outside = 0, chordsOut = 0, tonesOut = 0;
    for (int wi = 0; wi < kWritingCount; ++wi) {
        for (int sc = 0; sc < SCALE_COUNT; ++sc) {
            long t = 0, o = 0;
            static const int roots[3] = {0, 3, 7};
            for (int r = 0; r < 3; ++r) {
                for (int s = 1; s <= kSeeds; ++s) {
                    Params p;
                    p.writing = wi;
                    p.scale = sc;
                    p.root = roots[r];
                    p.keyMode = KEY_STRICT;
                    p.chromaticism = 1.f;
                    p.variation = 1.f;
                    std::vector<Phrase> ph = render(p, (uint64_t)s, kBars);
                    const int* steps = keyScale(kWritings[wi], p);
                    for (size_t i = 0; i < ph.size(); ++i) {
                        for (size_t k = 0; k < ph[i].played.size(); ++k) {
                            ++t;
                            if (!inScale(ph[i].played[k].pitch, steps, p.root)) ++o;
                        }
                        for (size_t c = 0; c < ph[i].chords.size(); ++c) {
                            const Chord& ch = ph[i].chords[c];
                            if (chordSpelling(kWritings[wi], p, ch.id).cls != CC_DIATONIC) ++chordsOut;
                            // Not trusting the table's own label: the tones.
                            for (int k = 0; k < ch.n; ++k)
                                if (!inScale(p.root + ch.semis[k], steps, p.root)) ++tonesOut;
                        }
                    }
                }
            }
            printf("  %-9s %-5s  %6ld notes  %ld outside  %.2f%%\n", kWritings[wi].name,
                   sc == SCALE_MINOR ? "minor" : "major", t, o, t ? 100.0 * (t - o) / t : 0.0);
            total += t;
            outside += o;
        }
    }
    check(outside == 0 && total > 0, "every note of every strict render is in the scale");
    check(chordsOut == 0, "every chord of every strict render is diatonic");
    check(tonesOut == 0, "and every tone of every such chord is in the style's mode");

    // The other two modes do leave the scale, or they would not be modes.
    for (int mode = KEY_HARMONIC; mode <= KEY_FREE; ++mode) {
        long t = 0, o = 0, ch = 0, cho = 0;
        for (int s = 1; s <= kSeeds; ++s) {
            Params p;
            p.keyMode = mode;
            p.chromaticism = 0.6f;
            std::vector<Phrase> ph = render(p, (uint64_t)s, kBars);
            for (size_t i = 0; i < ph.size(); ++i) {
                for (size_t k = 0; k < ph[i].played.size(); ++k) {
                    ++t;
                    if (!inScale(ph[i].played[k].pitch, keyScale(kWritings[writingIndex(p)], p), p.root)) ++o;
                }
                for (size_t c = 0; c < ph[i].chords.size(); ++c) {
                    ++ch;
                    if (chordSpelling(kWritings[writingIndex(p)], p, ph[i].chords[c].id).cls != CC_DIATONIC) ++cho;
                }
            }
        }
        printf("  %-8s at CHROMATICISM 0.6: %.1f%% of notes and %.1f%% of chords outside the scale\n",
               mode == KEY_HARMONIC ? "HARMONIC" : "FREE", 100.0 * o / t, 100.0 * cho / ch);
        check(o > 0 && cho > 0, mode == KEY_HARMONIC ? "HARMONIC leaves the scale" : "FREE leaves the scale");
    }
}

static void measureRange() {
    printf("pitch range per hand (REGISTER 0.5; the hands split at C4)\n");
    bool apart = true, sane = true;
    for (int wi = 0; wi < kWritingCount; ++wi) {
        Stats l, r;
        for (int s = 1; s <= kSeeds; ++s) {
            Params p;
            p.writing = wi;
            std::vector<Phrase> ph = render(p, (uint64_t)s, kBars);
            for (size_t i = 0; i < ph.size(); ++i)
                for (size_t k = 0; k < ph[i].played.size(); ++k) {
                    const Played& q = ph[i].played[k];
                    (q.hand == HAND_RIGHT ? r : l).add(q.pitch);
                }
        }
        printf("  %-9s left %s..%s (mean %.1f)   right %s..%s (mean %.1f)\n", kWritings[wi].name,
               noteName((int)l.mn), noteName((int)l.mx), l.mean(), noteName((int)r.mn),
               noteName((int)r.mx), r.mean());
        if (l.mx >= r.mn) apart = false;
        if (l.mn < 21 || r.mx > 108) sane = false;
    }
    check(apart, "the left hand's highest note is below the right hand's lowest");
    check(sane, "everything is on an 88-key keyboard");
    Stats lo, hi;
    for (int k = 0; k < 2; ++k) {
        Params p;
        p.registerPos = k ? 1.f : 0.f;
        std::vector<Phrase> ph = render(p, 1, kBars);
        for (size_t i = 0; i < ph.size(); ++i)
            for (size_t j = 0; j < ph[i].played.size(); ++j) (k ? hi : lo).add(ph[i].played[j].pitch);
    }
    printf("  REGISTER 0: %s..%s   REGISTER 1: %s..%s\n", noteName((int)lo.mn), noteName((int)lo.mx),
           noteName((int)hi.mn), noteName((int)hi.mx));
    check(hi.mean() - lo.mean() > 18 && lo.mn >= 21 && hi.mx <= 108,
          "REGISTER moves both hands about two octaves end to end, still on the keyboard");
}

static void measureDensity() {
    printf("events per beat against DENSITY (mean of %d seeds, %d bars)\n", kSeeds, kBars);
    bool allMono = true;
    for (int wi = 0; wi < kWritingCount; ++wi) {
        double prev = -1;
        bool mono = true;
        printf("  %-9s", kWritings[wi].name);
        double first = 0, lastv = 0;
        for (int d = 0; d <= 4; ++d) {
            double notes = 0, beats = 0, rn = 0;
            for (int s = 1; s <= kSeeds; ++s) {
                Params p;
                p.writing = wi;
                p.density = d / 4.f;
                std::vector<Phrase> ph = render(p, (uint64_t)s, kBars);
                for (size_t i = 0; i < ph.size(); ++i) {
                    notes += ph[i].played.size();
                    beats += ph[i].plan.length();
                    for (size_t k = 0; k < ph[i].played.size(); ++k)
                        if (ph[i].played[k].hand == HAND_RIGHT) ++rn;
                }
            }
            double rate = notes / beats;
            printf("  %.2f: %.2f (rh %.2f)", d / 4.0, rate, rn / beats);
            if (rate < prev) mono = false;
            prev = rate;
            if (d == 0) first = rate;
            lastv = rate;
        }
        printf("\n");
        if (!mono || lastv < 1.25 * first) allMono = false;
    }
    check(allMono, "events per beat never fall as DENSITY rises, and rise by a quarter or more end to end");
}

static void measureEnergy() {
    printf("velocity against ENERGY (sonatina, singing)\n");
    double prevMean = -1, prevSd = -1;
    bool mono = true, spread = true;
    for (int d = 0; d <= 4; ++d) {
        Stats v;
        for (int s = 1; s <= kSeeds; ++s) {
            Params p;
            p.energy = d / 4.f;
            std::vector<Phrase> ph = render(p, (uint64_t)s, kBars);
            for (size_t i = 0; i < ph.size(); ++i)
                for (size_t k = 0; k < ph[i].played.size(); ++k) v.add(ph[i].played[k].vel);
        }
        printf("  ENERGY %.2f: mean %5.1f  sd %4.1f  range %3.0f..%3.0f\n", d / 4.0, v.mean(), v.sd(),
               v.mn, v.mx);
        if (v.mean() <= prevMean) mono = false;
        if (v.sd() <= prevSd) spread = false;
        prevMean = v.mean();
        prevSd = v.sd();
    }
    check(mono, "mean velocity rises with ENERGY");
    check(spread, "velocity spread rises with ENERGY");
}

static void measureRubato() {
    printf("timing deviation against RUBATO (sonatina, at 100 bpm, ms from the written time)\n");
    static const char* styles[2] = {"singing", "romantic"};
    bool mono = true;
    for (int st = 0; st < 2; ++st) {
        double prev = -1;
        for (int d = 0; d <= 4; ++d) {
            Stats map, all;
            for (int s = 1; s <= kSeeds; ++s) {
                Params p;
                p.rubato = d / 4.f;
                p.performer = performerByName(styles[st]);
                std::vector<Phrase> ph = render(p, (uint64_t)s, kBars);
                for (size_t i = 0; i < ph.size(); ++i)
                    for (size_t k = 0; k < ph[i].played.size(); ++k) {
                        const Played& q = ph[i].played[k];
                        double ms = 60000.0 / p.bpm;
                        map.add(std::fabs(warpBeat(ph[i].map, q.nominal) - q.nominal) * ms);
                        all.add(std::fabs(q.on - q.nominal) * ms);
                    }
            }
            printf("  %-8s RUBATO %.2f: time map mean %5.1f max %5.1f   with lead and jitter mean %5.1f max %5.1f\n",
                   styles[st], d / 4.0, map.mean(), map.mx, all.mean(), all.mx);
            if (map.mean() < prev) mono = false;
            if (d == 0 && map.mx != 0.0) mono = false;
            prev = map.mean();
        }
    }
    check(mono, "the time map's deviation is zero at RUBATO 0 and never falls as RUBATO rises");
    // the bounds must not leave the knob's upper half dead
    double least = 1e9;
    for (int pi = 0; pi < kPerformerCount; ++pi) {
        if (kPerformers[pi].archTime <= 0.f) continue;
        Stats at[2];
        for (int d = 0; d < 2; ++d) {
            Params p;
            p.rubato = d ? 1.f : 0.5f;
            p.performer = pi;
            std::vector<Phrase> ph = render(p, 1, kBars);
            for (size_t i = 0; i < ph.size(); ++i)
                for (size_t k = 0; k < ph[i].played.size(); ++k)
                    at[d].add(std::fabs(warpBeat(ph[i].map, ph[i].played[k].nominal) - ph[i].played[k].nominal));
        }
        least = std::min(least, at[1].mean() / at[0].mean());
    }
    printf("  RUBATO 1 against 0.5, the performance style that gains least: x%.2f\n", least);
    check(least > 1.3, "the upper half of RUBATO bends the time further in every style that bends it");
    {
        Params p;
        p.performer = performerByName("rigid");
        p.rubato = 1.f;
        Stats all;
        std::vector<Phrase> ph = render(p, 1, kBars);
        for (size_t i = 0; i < ph.size(); ++i)
            for (size_t k = 0; k < ph[i].played.size(); ++k)
                all.add(std::fabs(ph[i].played[k].on - ph[i].played[k].nominal));
        printf("  rigid, RUBATO 1: max %.4f beats\n", all.mx);
        check(all.mx < 0.006, "the rigid style plays on the grid whatever RUBATO says");
    }
}

static void measurePhrases() {
    printf("phrase lengths against PHRASE LENGTH (sonatina, %d seeds of 128 bars)\n", kSeeds);
    double prev = -1;
    bool mono = true;
    for (int d = 0; d <= 4; ++d) {
        int count[3] = {0, 0, 0};
        double bars = 0, n = 0;
        for (int s = 1; s <= kSeeds; ++s) {
            Params p;
            p.phraseLength = d / 4.f;
            std::vector<Phrase> ph = render(p, (uint64_t)s, 128);
            for (size_t i = 0; i < ph.size(); ++i) {
                int b = ph[i].plan.bars;
                ++count[b == 2 ? 0 : (b == 4 ? 1 : 2)];
                bars += b;
                ++n;
            }
        }
        double mean = bars / n;
        printf("  PHRASE LENGTH %.2f: 2 bars %3d   4 bars %3d   8 bars %3d   mean %.2f bars\n", d / 4.0,
               count[0], count[1], count[2], mean);
        if (mean < prev) mono = false;
        prev = mean;
    }
    check(mono, "the mean phrase length never falls as PHRASE LENGTH rises");

    int cad[3] = {0, 0, 0}, tex[TEX_COUNT] = {0}, total = 0, lands = 0, climaxFirst = 0;
    for (int wi = 0; wi < kWritingCount; ++wi)
        for (int s = 1; s <= kSeeds; ++s) {
            Params p;
            p.writing = wi;
            p.energy = 0.7f;
            std::vector<Phrase> ph = render(p, (uint64_t)s, kBars);
            for (size_t i = 0; i < ph.size(); ++i) {
                const PhrasePlan& pl = ph[i].plan;
                ++cad[pl.cadence];
                ++tex[pl.texture];
                if (pl.texture == TEX_CLIMAX && pl.posInPeriod == 0) ++climaxFirst;
                // A style that loops, or goes round twelve bars, has no cadence to land on.
                if (kWritings[wi].form != FORM_PERIODS) continue;
                ++total;
                const Harmony& h = harmonyOf(kWritings[wi]);
                int want = pl.cadence == CAD_HALF ? h.halfFinal : (pl.cadence == CAD_AUTHENTIC ? h.tonic : h.deceptive);
                const Chord& lastc = chordAt(ph[i].chords, pl.cadenceBeat());
                if (lastc.id == want && std::fabs(lastc.on - pl.cadenceBeat()) < 1e-9 && lastc.bass == 0) ++lands;
            }
        }
    printf("  cadences over %d phrases (all styles, ENERGY 0.7): half %d  authentic %d  deceptive %d\n",
           total, cad[0], cad[1], cad[2]);
    printf("  textures:");
    for (int t = 0; t < TEX_COUNT; ++t) printf(" %s %d", textureName(t), tex[t]);
    printf("\n");
    check(lands == total, "every phrase of every style that cadences lands on the chord its cadence was planned for, in root position, on the last bar line");
    check(climaxFirst == 0 && tex[TEX_CLIMAX] > 0, "the climax texture occurs, and only in the second phrase of a period");
}

static void measureDrift() {
    printf("drift from the clock (romantic, RUBATO 1, every style of writing)\n");
    double worst = 0, worstStep = 1e30, worstEarly = 0, worstMap = 0;
    long anchors = 0;
    bool endsMeet = true;
    for (int wi = 0; wi < kWritingCount; ++wi)
        for (int s = 1; s <= kSeeds; ++s) {
            Params p;
            p.writing = wi;
            p.rubato = 1.f;
            p.performer = performerByName("romantic");
            p.phraseLength = (s % 3) / 2.f;
            std::vector<Phrase> ph = render(p, (uint64_t)s, kBars);
            double expect = 0.0;
            for (size_t i = 0; i < ph.size(); ++i) {
                const PhrasePlan& pl = ph[i].plan;
                const TimeMap& m = ph[i].map;
                if (pl.start != expect) endsMeet = false;
                expect = pl.end();
                double pts[3] = {pl.start, pl.cadenceBeat(), pl.end()};
                // The piece's last bar is allowed to slow without coming back.
                int n = pl.closing ? 2 : 3;
                for (int k = 0; k < n; ++k) {
                    double d = std::fabs(warpBeat(m, pts[k]) - pts[k]);
                    if (d > worst) worst = d;
                    ++anchors;
                }
                double prev = warpBeat(m, pl.start);
                for (int k = 1; k <= 400; ++k) {
                    double t = pl.start + pl.length() * k / 400.0;
                    double x = warpBeat(m, t);
                    double step = (x - prev) / (pl.length() / 400.0);
                    if (step < worstStep) worstStep = step;
                    if (t <= pl.cadenceBeat() && std::fabs(x - t) > worstMap) worstMap = std::fabs(x - t);
                    prev = x;
                }
                for (size_t k = 0; k < ph[i].played.size(); ++k) {
                    const Played& q = ph[i].played[k];
                    double early = warpBeat(m, q.nominal) - q.on;
                    if (early > worstEarly) worstEarly = early;
                }
            }
        }
    printf("  %ld anchors (phrase starts, cadence downbeats, phrase ends): worst drift %.3g beats\n",
           anchors, worst);
    printf("  between anchors: furthest from the clock %.3f beats\n", worstMap);
    check(worst == 0.0, "the time map is exactly the clock at every phrase boundary and cadence downbeat");
    check(endsMeet, "each phrase starts on the beat the last one ended on");
    check(worstStep > 0.0, "the time map never runs backwards");
    printf("  time map slope: lowest %.2f (performed beats per written beat)\n", worstStep);
    printf("  furthest a note is played ahead of the time map: %.4f beats\n", worstEarly);
    check(worstEarly <= kMaxEarly + 1e-9, "no note is earlier than the bound the scheduler will look ahead by");
}

static bool samePlayed(const std::vector<Phrase>& a, const std::vector<Phrase>& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        if (a[i].played.size() != b[i].played.size()) return false;
        if (a[i].pedal.size() != b[i].pedal.size()) return false;
        for (size_t k = 0; k < a[i].played.size(); ++k) {
            const Played& x = a[i].played[k];
            const Played& y = b[i].played[k];
            if (x.on != y.on || x.off != y.off || x.pitch != y.pitch || x.vel != y.vel || x.hand != y.hand)
                return false;
        }
        for (size_t k = 0; k < a[i].pedal.size(); ++k)
            if (a[i].pedal[k].t != b[i].pedal[k].t || a[i].pedal[k].down != b[i].pedal[k].down) return false;
    }
    return true;
}
static bool sameChords(const std::vector<Phrase>& a, const std::vector<Phrase>& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        if (a[i].plan.bars != b[i].plan.bars || a[i].plan.cadence != b[i].plan.cadence) return false;
        if (a[i].chords.size() != b[i].chords.size()) return false;
        for (size_t k = 0; k < a[i].chords.size(); ++k)
            if (a[i].chords[k].id != b[i].chords[k].id || a[i].chords[k].on != b[i].chords[k].on ||
                a[i].chords[k].bass != b[i].chords[k].bass)
                return false;
    }
    return true;
}
static bool sameScore(const std::vector<Phrase>& a, const std::vector<Phrase>& b, int hand) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        std::vector<Note> x, y;
        for (size_t k = 0; k < a[i].score.size(); ++k)
            if (hand < 0 || a[i].score[k].hand == hand) x.push_back(a[i].score[k]);
        for (size_t k = 0; k < b[i].score.size(); ++k)
            if (hand < 0 || b[i].score[k].hand == hand) y.push_back(b[i].score[k]);
        if (x.size() != y.size()) return false;
        for (size_t k = 0; k < x.size(); ++k)
            if (x[k].on != y[k].on || x[k].dur != y[k].dur || x[k].pitch != y[k].pitch) return false;
    }
    return true;
}

static void measureSeed() {
    printf("reproducibility and one stream per layer\n");
    bool same = true, differ = true;
    for (int wi = 0; wi < kWritingCount; ++wi) {
        Params p;
        p.writing = wi;
        p.keyMode = KEY_HARMONIC;
        std::vector<Phrase> a = render(p, 7, kBars), b = render(p, 7, kBars), c = render(p, 8, kBars);
        if (!samePlayed(a, b)) same = false;
        if (samePlayed(a, c)) differ = false;
    }
    check(same, "the same seed and settings give the same notes, times, velocities and pedal");
    check(differ, "another seed gives other notes");

    Params base;
    std::vector<Phrase> a = render(base, 3, kBars);
    {
        Params p = base;
        p.density = 0.9f;
        std::vector<Phrase> b = render(p, 3, kBars);
        check(sameChords(a, b), "DENSITY leaves the form and the chord progression alone");
        check(!sameScore(a, b, HAND_RIGHT), "DENSITY changes the melody");
    }
    {
        Params p = base;
        p.rubato = 1.f;
        p.articulation = 0.1f;
        p.performer = performerByName("romantic");
        std::vector<Phrase> b = render(p, 3, kBars);
        check(sameScore(a, b, -1), "RUBATO, ARTICULATION and the performance style leave the written notes alone");
        check(!samePlayed(a, b), "and change how they are played");
    }
    {
        Params p = base;
        p.balance = 0.7f;
        std::vector<Phrase> b = render(p, 3, kBars);
        check(sameChords(a, b), "BALANCE leaves the form and the chord progression alone");
    }
    {
        // Two phrases of one material open alike: count the antecedent and
        // consequent pairs whose first bar of melody is the same.
        int pairs = 0, alike = 0;
        for (int s = 1; s <= 12; ++s) {
            std::vector<Phrase> ph = render(base, (uint64_t)s, kBars);
            for (size_t i = 0; i + 1 < ph.size(); ++i) {
                const PhrasePlan& x = ph[i].plan;
                const PhrasePlan& y = ph[i + 1].plan;
                // A two-bar phrase has one bar before its cadence, and that
                // bar already bends towards it.
                if (x.period != y.period || x.material != y.material || x.texture != y.texture || x.bars < 4) continue;
                ++pairs;
                std::vector<int> px, py;
                for (size_t k = 0; k < ph[i].score.size(); ++k) {
                    const Note& n = ph[i].score[k];
                    if (n.role == ROLE_MELODY && n.on < x.start + x.beatsPerBar) px.push_back(n.pitch);
                }
                for (size_t k = 0; k < ph[i + 1].score.size(); ++k) {
                    const Note& n = ph[i + 1].score[k];
                    if (n.role == ROLE_MELODY && n.on < y.start + y.beatsPerBar) py.push_back(n.pitch);
                }
                if (px == py) ++alike;
            }
        }
        printf("  %d of %d phrase pairs (four bars or longer) of one material and texture open with the same bar of melody\n",
               alike, pairs);
        check(pairs > 0 && alike == pairs, "a consequent opens as its antecedent did");
    }
}

static void measureMelody() {
    printf("how the melody treats the chord (strict major, all styles, %d seeds)\n", kSeeds);
    for (int wi = 0; wi < kWritingCount; ++wi) {
        long strong = 0, strongCt = 0, nct = 0, nctStep = 0, nctTotal = 0, notes = 0;
        long iv[4] = {0, 0, 0, 0};  // repeat, step, third, wider
        long cadTotal = 0, cadTonic = 0;
        Stats leapSz;
        for (int s = 1; s <= kSeeds; ++s) {
            Params p;
            p.writing = wi;
            std::vector<Phrase> ph = render(p, (uint64_t)s, kBars);
            for (size_t i = 0; i < ph.size(); ++i) {
                const PhrasePlan& pl = ph[i].plan;
                std::vector<Note> mel;
                for (size_t k = 0; k < ph[i].score.size(); ++k)
                    if (ph[i].score[k].role == ROLE_MELODY) mel.push_back(ph[i].score[k]);
                for (size_t k = 0; k < mel.size(); ++k) {
                    const Note& n = mel[k];
                    const Chord& ch = chordAt(ph[i].chords, n.on);
                    bool ct = isChordTone(ch, n.pitch, p.root);
                    double pos = std::fmod(n.on - pl.start, (double)pl.beatsPerBar);
                    bool st = pos < 1e-6 || (pl.beatsPerBar == 4 && std::fabs(pos - 2.0) < 1e-6);
                    ++notes;
                    if (st) {
                        ++strong;
                        if (ct) ++strongCt;
                    }
                    if (!ct) ++nctTotal;
                    if (k + 1 < mel.size()) {
                        int d = std::abs(mel[k + 1].pitch - n.pitch);
                        ++iv[d == 0 ? 0 : (d <= 2 ? 1 : (d <= 4 ? 2 : 3))];
                        if (d > 4) leapSz.add(d);
                        if (!ct) {
                            ++nct;
                            if (d >= 1 && d <= 2) ++nctStep;
                        }
                    }
                }
                if (pl.cadence == CAD_AUTHENTIC && pl.lastOfPeriod && !mel.empty()) {
                    ++cadTotal;
                    if (((mel.back().pitch - p.root) % 12 + 12) % 12 == 0) ++cadTonic;
                }
            }
        }
        long ivn = iv[0] + iv[1] + iv[2] + iv[3];
        printf("  %-9s chord tones on strong beats %5.1f%%   notes outside the chord %4.1f%%, left by step %5.1f%%\n",
               kWritings[wi].name, 100.0 * strongCt / strong, 100.0 * nctTotal / notes,
               nct ? 100.0 * nctStep / nct : 100.0);
        printf("            intervals: repeat %4.1f%%  step %4.1f%%  third %4.1f%%  wider %4.1f%% (largest %.0f semitones)   period ends on the tonic %ld/%ld\n",
               100.0 * iv[0] / ivn, 100.0 * iv[1] / ivn, 100.0 * iv[2] / ivn, 100.0 * iv[3] / ivn,
               leapSz.n ? leapSz.mx : 0.0, cadTonic, cadTotal);
        char buf[120];
        // The pattern style has no melody to hold to these: its numbers are
        // printed and not checked. The styles that anticipate move notes off
        // the beat they were chosen for, so the two chord checks are held to
        // the first four styles only; the other two to every melody.
        const bool classic = wi < 4;
        if (kWritings[wi].pattern || kWritings[wi].gen != WG_NONE) continue;
        if (classic) {
            snprintf(buf, sizeof buf, "%s: 85%% or more chord tones on strong beats", kWritings[wi].name);
            check(100.0 * strongCt / strong >= 85.0, buf);
            snprintf(buf, sizeof buf, "%s: 90%% or more of the notes outside the chord are left by step", kWritings[wi].name);
            check(nct == 0 || 100.0 * nctStep / nct >= 90.0, buf);
        }
        snprintf(buf, sizeof buf, "%s: every period ends with the tonic on top", kWritings[wi].name);
        check(cadTonic == cadTotal && cadTotal > 0, buf);
        snprintf(buf, sizeof buf, "%s: steps outnumber everything wider than a third", kWritings[wi].name);
        check(iv[1] > iv[3], buf);
    }
}

// ---- what tells the styles apart ---------------------------------------------

struct StyleNumbers {
    double big;        // share of time on chords of four or more tones
    double rhythm;     // mean length of a chord, beats
    double fifths;     // share of chord changes whose root falls a fifth
    double swing;      // long to short ratio of a beat's two eighths
    double early;      // share of melody notes begun on an off-beat and held over the beat
    double fourths;    // share of perfect fourths between neighbours in left-hand chords
    double parallel;   // share of left-hand chord changes where every voice moves the same way
    double repeat;     // share of four-note melody figures heard in the last 32 notes
    double five;       // share of melody notes on five notes of the mode
    double pedal;      // share of left-hand bass time on the tonic
    double walk;       // share of left-hand notes that are lone quarter notes
    double rhLen;      // mean written length of a right-hand note, beats
    double grid;       // share of note onsets on a sixteenth of a beat
    double wide;       // mean distance between one right-hand melody note and the next, semitones
    double rate;       // notes a beat
    double velSd;      // spread of the velocities
    double lhShare;    // share of the notes that are the left hand's
    double sixteenths; // share of quarter-beats with a note on each of their four sixteenths
    double octaves;    // share of the left hand's strokes that are a bare octave
    double leap;       // mean distance between the lowest notes of the left hand's successive strokes, semitones
    int pcs;           // pitch classes used
};

static StyleNumbers styleNumbers(int wi, int keyMode, float chroma) {
    StyleNumbers r;
    double bigT = 0, allT = 0, changes = 0, fifths = 0, chordsN = 0;
    double sw = 0, swN = 0, early = 0, melN = 0;
    double fourths = 0, gaps = 0, par = 0, moves = 0;
    double rep = 0, grams = 0, five = 0;
    double pedal = 0, bassT = 0, walk = 0, lhN = 0, leap = 0, strokes = 0, octs = 0, lhStrokes = 0;
    double lhAll = 0, quarters = 0, full = 0;
    double rhLen = 0, rhN = 0, onGrid = 0, allN = 0, wide = 0, wideN = 0, beats = 0;
    bool pcs[12] = {false};
    Stats vels;
    for (int s = 1; s <= kSeeds; ++s) {
        Params p;
        p.writing = wi;
        p.keyMode = keyMode;
        p.chromaticism = chroma;
        p.performer = performerByName("rigid");
        const int* key = keyScale(kWritings[wi], p);
        const int pentA = key[2] == 4 ? 3 : 1, pentB = key[2] == 4 ? 6 : 5;
        std::vector<Phrase> ph = render(p, (uint64_t)s, kBars);
        std::vector<int> melody;
        std::vector<int> lastChord;
        int lastRoot = -1;
        for (size_t i = 0; i < ph.size(); ++i) {
            for (size_t c = 0; c < ph[i].chords.size(); ++c) {
                const Chord& ch = ph[i].chords[c];
                allT += ch.dur;
                if (ch.n >= 4) bigT += ch.dur;
                ++chordsN;
                if (lastRoot >= 0 && lastRoot != ch.semis[0]) {
                    ++changes;
                    if (((ch.semis[0] - lastRoot) % 12 + 12) % 12 == 5) ++fifths;
                }
                lastRoot = ch.semis[0];
            }
            for (size_t k = 0; k < ph[i].played.size(); ++k) {
                const Played& q = ph[i].played[k];
                pcs[((q.pitch - p.root) % 12 + 12) % 12] = true;
                vels.add(q.vel);
                double f = q.nominal - std::floor(q.nominal);
                if (std::fabs(f - 0.5) < 1e-6) {
                    double g = q.on - std::floor(q.nominal);
                    sw += g / (1.0 - g);
                    ++swN;
                }
            }
            beats += ph[i].plan.length();
            {
                const int nq = (int)(ph[i].plan.length() + 0.5);
                std::vector<int> hit((size_t)nq, 0);
                for (size_t k = 0; k < ph[i].score.size(); ++k) {
                    const Note& n = ph[i].score[k];
                    double g = (n.on - ph[i].plan.start) * 4.0;
                    int gi = (int)std::floor(g + 0.5);
                    if (std::fabs(g - gi) > 1e-6 || gi < 0 || gi / 4 >= nq) continue;
                    hit[(size_t)(gi / 4)] |= 1 << (gi % 4);
                    if (n.hand == HAND_LEFT) ++lhAll;
                }
                for (int q = 0; q < nq; ++q) {
                    ++quarters;
                    if (hit[(size_t)q] == 15) ++full;
                }
            }
            int lastMel = -1;
            for (size_t k = 0; k < ph[i].score.size(); ++k) {
                const Note& n = ph[i].score[k];
                ++allN;
                double g = n.on * 4.0;
                if (std::fabs(g - std::floor(g + 0.5)) < 1e-6) ++onGrid;
                if (n.hand == HAND_RIGHT) {
                    rhLen += n.dur;
                    ++rhN;
                }
                if (n.hand == HAND_RIGHT && n.role == ROLE_MELODY) {
                    if (lastMel >= 0) {
                        wide += std::abs(n.pitch - lastMel);
                        ++wideN;
                    }
                    lastMel = n.pitch;
                }
            }
            // the left hand's chords, in time order
            std::vector<Note> lh, mel;
            for (size_t k = 0; k < ph[i].score.size(); ++k) {
                const Note& n = ph[i].score[k];
                if (n.hand == HAND_LEFT) lh.push_back(n);
                if (n.role == ROLE_MELODY) mel.push_back(n);
            }
            for (size_t a = 1; a < lh.size(); ++a) {
                Note x = lh[a];
                size_t b = a;
                while (b > 0 && (lh[b - 1].on > x.on || (lh[b - 1].on == x.on && lh[b - 1].pitch > x.pitch))) {
                    lh[b] = lh[b - 1];
                    --b;
                }
                lh[b] = x;
            }
            int lastLow = -1;
            for (size_t a = 0; a < lh.size();) {
                size_t b = a;
                std::vector<int> chord;
                if (lastLow >= 0) {
                    leap += std::abs(lh[a].pitch - lastLow);
                    ++strokes;
                }
                lastLow = lh[a].pitch;
                while (b < lh.size() && lh[b].on == lh[a].on) chord.push_back(lh[b++].pitch);
                lhN += (double)chord.size();
                ++lhStrokes;
                if (chord.size() == 2 && chord[1] - chord[0] == 12) ++octs;
                if (chord.size() == 1 && lh[a].dur == 1.0) ++walk;
                for (size_t k = 0; k + 1 < chord.size(); ++k) {
                    ++gaps;
                    if (chord[k + 1] - chord[k] == 5) ++fourths;
                }
                if (chord.size() >= 3) {
                    if (lastChord.size() == chord.size() && lastChord != chord) {
                        ++moves;
                        int up = 0, down = 0;
                        for (size_t k = 0; k < chord.size(); ++k) {
                            if (chord[k] > lastChord[k]) ++up;
                            if (chord[k] < lastChord[k]) ++down;
                        }
                        if (up == (int)chord.size() || down == (int)chord.size()) ++par;
                    }
                    lastChord = chord;
                }
                a = b;
            }
            for (size_t k = 0; k < ph[i].score.size(); ++k) {
                const Note& n = ph[i].score[k];
                if (n.hand == HAND_LEFT && n.role == ROLE_BASS) {
                    bassT += n.dur;
                    if (((n.pitch - p.root) % 12 + 12) % 12 == 0) pedal += n.dur;
                }
            }
            for (size_t k = 0; k < mel.size(); ++k) {
                const Note& n = mel[k];
                ++melN;
                double f = n.on - std::floor(n.on);
                if (std::fabs(f - 0.5) < 1e-6 && n.on + n.dur > std::floor(n.on) + 1.0 + 1e-6) ++early;
                int pc = ((n.pitch - p.root) % 12 + 12) % 12;
                for (int d = 0; d < 7; ++d)
                    if (key[d] == pc && d != pentA && d != pentB) ++five;
                melody.push_back(n.pitch);
            }
        }
        for (size_t k = 3; k < melody.size(); ++k) {
            ++grams;
            size_t from = k >= 35 ? k - 35 : 0;
            for (size_t j = from + 3; j < k; ++j)
                if (melody[j] == melody[k] && melody[j - 1] == melody[k - 1] &&
                    melody[j - 2] == melody[k - 2] && melody[j - 3] == melody[k - 3]) {
                    ++rep;
                    break;
                }
        }
    }
    r.big = allT > 0 ? bigT / allT : 0;
    r.rhythm = chordsN > 0 ? allT / chordsN : 0;
    r.fifths = changes > 0 ? fifths / changes : 0;
    r.swing = swN > 0 ? sw / swN : 1.0;
    r.early = melN > 0 ? early / melN : 0;
    r.fourths = gaps > 0 ? fourths / gaps : 0;
    r.parallel = moves > 0 ? par / moves : 0;
    r.repeat = grams > 0 ? rep / grams : 0;
    r.five = melN > 0 ? five / melN : 0;
    r.pedal = bassT > 0 ? pedal / bassT : 0;
    r.walk = lhN > 0 ? walk / lhN : 0;
    r.leap = strokes > 0 ? leap / strokes : 0;
    r.rhLen = rhN > 0 ? rhLen / rhN : 0;
    r.grid = allN > 0 ? onGrid / allN : 0;
    r.wide = wideN > 0 ? wide / wideN : 0;
    r.rate = beats > 0 ? allN / beats : 0;
    r.velSd = vels.sd();
    r.lhShare = allN > 0 ? lhAll / allN : 0;
    r.sixteenths = quarters > 0 ? full / quarters : 0;
    r.octaves = lhStrokes > 0 ? octs / lhStrokes : 0;
    r.pcs = 0;
    for (int i = 0; i < 12; ++i)
        if (pcs[i]) ++r.pcs;
    return r;
}

static void measureStyles() {
    printf("what tells the styles of writing apart (strict major, rigid, %d seeds of %d bars)\n", kSeeds, kBars);
    printf("  %-10s %6s %6s %6s %6s %6s %7s %8s %6s %5s %6s %5s %4s %5s\n", "", "4+tone", "chord", "fifth", "swing",
           "early", "fourths", "parallel", "repeat", "five", "pedal", "walk", "pcs", "LH");
    printf("  %-10s %6s %6s %6s %6s %6s %7s %8s %6s %5s %6s %5s %4s %5s\n", "", "chords", "beats", "falls", "ratio",
           "notes", "in LH", "LH moves", "4-note", "notes", "tonic", "bass", "", "leap");
    std::vector<StyleNumbers> n;
    for (int wi = 0; wi < kWritingCount; ++wi) {
        StyleNumbers r = styleNumbers(wi, KEY_STRICT, 0.f);
        n.push_back(r);
        printf("  %-10s %5.0f%% %6.2f %5.0f%% %6.2f %5.1f%% %6.0f%% %7.0f%% %5.0f%% %4.0f%% %5.0f%% %4.0f%% %4d %5.1f\n",
               kWritings[wi].name, 100 * r.big, r.rhythm, 100 * r.fifths, r.swing, 100 * r.early,
               100 * r.fourths, 100 * r.parallel, 100 * r.repeat, 100 * r.five, 100 * r.pedal,
               100 * r.walk, r.pcs, r.leap);
    }
    const int ballad = writingByName("ballad"), swing = writingByName("swing"), modal = writingByName("modal"),
              minimal = writingByName("minimal"), impression = writingByName("impression");
    bool ok;

    ok = true;
    for (int wi = 0; wi < kWritingCount; ++wi) {
        bool jazz = wi == ballad || wi == swing;
        if (jazz && n[wi].big < 0.95) ok = false;
        if (wi < 4 && n[wi].big > 0.4) ok = false;
    }
    check(ok, "ballad and swing sit on chords of four or more tones 95% of the time, the first four styles under 40%");

    ok = n[ballad].fifths >= 0.45 && n[swing].fifths >= 0.45 && n[modal].fifths <= 0.15 &&
         n[impression].fifths <= 0.15;
    check(ok, "roots fall a fifth in 45% or more of ballad's and swing's changes, 15% or less of modal's and impression's");

    ok = n[swing].swing >= 1.7 && n[swing].swing <= 2.0 && n[ballad].swing >= 1.15 && n[ballad].swing <= 1.4;
    for (int wi = 0; wi < kWritingCount; ++wi)
        if (kWritings[wi].swing == 0.f && std::fabs(n[wi].swing - 1.0) > 1e-9) ok = false;
    check(ok, "off-beat eighths: swing 1.7 to 2.0 to 1, ballad 1.15 to 1.4 to 1, every style that is not swung exactly even");

    // ---- the second set
    const int stride = writingByName("stride");
    printf("  %-11s %6s %6s %6s %6s %6s\n", "", "notes", "RH len", "on the", "RH", "vel");
    printf("  %-11s %6s %6s %6s %6s %6s\n", "", "a beat", "beats", "grid", "leap", "sd");
    for (int wi = 0; wi < kWritingCount; ++wi)
        printf("  %-11s %6.2f %6.2f %5.0f%% %6.1f %6.1f\n", kWritings[wi].name, n[wi].rate, n[wi].rhLen,
               100 * n[wi].grid, n[wi].wide, n[wi].velSd);
    {
        // Twelve bars: which chord each bar of a chorus begins on, in STRICT.
        const int blues = writingByName("blues");
        static const int want[12] = {B_I, -1, B_I, B_I, B_IV, B_IV, B_I, B_I, B_V, B_IV, B_I, B_I};
        long choruses = 0, right = 0, phrasesOf4 = 0, phrases = 0;
        for (int s = 1; s <= kSeeds; ++s) {
            Params p;
            p.writing = blues;
            std::vector<Phrase> ph = render(p, (uint64_t)s, 96);
            for (size_t i = 0; i < ph.size(); ++i) {
                ++phrases;
                if (ph[i].plan.bars == 4) ++phrasesOf4;
            }
            for (size_t i = 0; i + 2 < ph.size(); i += 3) {
                ++choruses;
                bool good = ph[i].plan.posInPeriod == 0 && ph[i + 2].plan.lastOfPeriod &&
                            ph[i].plan.material == ph[i + 1].plan.material;
                for (int b = 0; b < 12 && good; ++b) {
                    const Phrase& x = ph[i + (size_t)(b / 4)];
                    int id = chordAt(x.chords, x.plan.start + 4.0 * (b % 4)).id;
                    if (want[b] >= 0 && id != want[b]) good = false;
                    if (want[b] < 0 && id != B_I && id != B_IV) good = false;
                }
                if (good) ++right;
            }
        }
        printf("  blues: %ld of %ld choruses are I I I I, IV IV I I, V IV I I, the first phrase said twice\n", right, choruses);
        check(choruses > 0 && right == choruses && phrasesOf4 == phrases && n[blues].swing >= 1.8 && n[blues].swing <= 2.1,
              "blues: every chorus is three phrases of four bars on the twelve-bar chords, swung 1.8 to 2.1 to 1");
    }
    {
        // Imitation: the left hand's bar has the rhythm the right hand's
        // bar before it had, and moves the same way note to note.
        const int inv = writingByName("invention");
        long pairs = 0, sameRhythm = 0, moves = 0, sameWay = 0, strokes = 0, single = 0;
        for (int s = 1; s <= kSeeds; ++s) {
            Params p;
            p.writing = inv;
            std::vector<Phrase> ph = render(p, (uint64_t)s, kBars);
            for (size_t i = 0; i < ph.size(); ++i) {
                const PhrasePlan& pl = ph[i].plan;
                std::vector<Note> sc = ph[i].score;
                std::stable_sort(sc.begin(), sc.end(), [](const Note& a, const Note& b) { return a.on < b.on; });
                for (size_t a = 0; a < sc.size(); ++a) {
                    if (sc[a].on >= pl.cadenceBeat() - 1e-9) continue;
                    ++strokes;
                    bool alone = true;
                    for (size_t b = 0; b < sc.size(); ++b)
                        if (b != a && sc[b].hand == sc[a].hand && std::fabs(sc[b].on - sc[a].on) < 1e-9) alone = false;
                    if (alone) ++single;
                }
                for (int b = 0; b + 1 < pl.bars - 1; b += 2) {
                    std::vector<double> ron, lon;
                    std::vector<int> rp, lp;
                    for (size_t k = 0; k < sc.size(); ++k) {
                        double rel = sc[k].on - pl.start;
                        if (sc[k].hand == HAND_RIGHT && rel >= 4.0 * b - 1e-9 && rel < 4.0 * (b + 1) - 1e-9) {
                            ron.push_back(rel - 4.0 * b);
                            rp.push_back(sc[k].pitch);
                        }
                        if (sc[k].hand == HAND_LEFT && rel >= 4.0 * (b + 1) - 1e-9 && rel < 4.0 * (b + 2) - 1e-9) {
                            lon.push_back(rel - 4.0 * (b + 1));
                            lp.push_back(sc[k].pitch);
                        }
                    }
                    ++pairs;
                    bool same = ron.size() == lon.size() && !ron.empty();
                    for (size_t k = 0; same && k < ron.size(); ++k)
                        if (std::fabs(ron[k] - lon[k]) > 1e-9) same = false;
                    if (!same) continue;
                    ++sameRhythm;
                    for (size_t k = 1; k < rp.size(); ++k) {
                        ++moves;
                        int x = rp[k] - rp[k - 1], y = lp[k] - lp[k - 1];
                        if ((x > 0) == (y > 0) && (x < 0) == (y < 0)) ++sameWay;
                    }
                }
            }
        }
        printf("  invention: the left hand has the right hand's rhythm a bar later in %ld of %ld bar pairs, and moves the same way in %.0f%% of their steps; %.0f%% of strokes are single notes\n",
               sameRhythm, pairs, moves ? 100.0 * sameWay / moves : 0.0, strokes ? 100.0 * single / strokes : 0.0);
        check(pairs > 0 && sameRhythm == pairs && moves > 0 && 100.0 * sameWay / moves >= 80.0 && single == strokes,
              "invention: the left hand answers every statement with its rhythm a bar later, moving the same way 80% of the time or more; neither hand ever has two notes at once before the cadence");
    }
    const int toccata = writingByName("toccata");
    printf("  toccata: %.0f%% of beats are four sixteenths, %.0f%% of its notes are the left hand's\n",
           100 * n[toccata].sixteenths, 100 * n[toccata].lhShare);
    ok = n[toccata].sixteenths >= 0.75 && n[toccata].lhShare >= 0.25 && n[toccata].lhShare <= 0.75;
    for (int wi = 0; wi < kWritingCount; ++wi)
        if (wi != toccata && n[wi].sixteenths > 0.25) ok = false;
    check(ok, "toccata: three beats in four are four sixteenths (one in four at most in any other style), a quarter to three quarters of them the left hand's");
    const int point = writingByName("pointillist");
    ok = n[point].wide >= 12.0 && n[point].velSd >= 14.0;
    for (int wi = 0; wi < kWritingCount; ++wi)
        if (wi != point && (n[wi].wide > 0.8 * n[point].wide || n[wi].velSd > 0.75 * n[point].velSd)) ok = false;
    check(ok, "pointillist: an octave or more from one right-hand note to the next and a velocity spread of 14 or more, both well beyond any other style");
    const int drift = writingByName("drift");
    ok = n[drift].rhLen >= 2.5 && n[drift].grid <= 0.3 && n[drift].rate <= 0.8;
    for (int wi = 0; wi < kWritingCount; ++wi)
        if (wi != drift && (n[wi].grid < 0.95 || n[wi].rate <= n[drift].rate)) ok = false;
    check(ok, "drift: notes of 2.5 beats or more, 0.8 or fewer a beat (the fewest of any style), 30% or fewer on the grid where every other style has 95% or more");
    const int song = writingByName("song");
    ok = std::fabs(n[song].rhythm - 4.0) < 0.2 && n[song].octaves >= 0.5 && n[song].repeat >= 0.6;
    for (int wi = 0; wi < kWritingCount; ++wi)
        if (wi != song && n[wi].octaves > 0.25) ok = false;
    printf("  song: %.0f%% of left-hand strokes are bare octaves\n", 100 * n[song].octaves);
    check(ok, "song: a chord a bar, half or more of the left hand's strokes bare octaves (a quarter or less in any other style), the top line repeating");
    ok = n[stride].leap >= 9.0 && n[stride].swing >= 1.3 && n[stride].swing <= 1.7;
    for (int wi = 0; wi < kWritingCount; ++wi)
        if (wi != stride && kWritings[wi].gen == WG_NONE && n[wi].leap >= n[stride].leap - 2.0) ok = false;
    check(ok, "stride: the left hand leaps 9 semitones or more from stroke to stroke, 2 more than any other style with a left-hand figure, swung 1.3 to 1.7 to 1");

    ok = n[swing].early >= 0.10 && n[ballad].early >= 0.06;
    for (int wi = 0; wi < kWritingCount; ++wi)
        if (wi < 4 && n[wi].early != 0.0) ok = false;
    check(ok, "anticipated melody notes: swing 10% or more, ballad 6% or more, the first four styles none");

    ok = n[modal].rhythm >= 5.0 && n[minimal].rhythm >= 6.0 && n[swing].rhythm <= 3.0;
    check(ok, "a chord lasts 5 beats or more in modal, 6 or more in minimal, 3 or less in swing");

    ok = n[modal].fourths >= 0.6;
    for (int wi = 0; wi < kWritingCount; ++wi)
        if (wi != modal && n[wi].fourths > 0.35) ok = false;
    check(ok, "left-hand chords are 60% or more perfect fourths in modal and 35% or less everywhere else");

    ok = n[impression].parallel >= 0.9;
    for (int wi = 0; wi < kWritingCount; ++wi)
        if (wi < 4 && n[wi].parallel > 0.6) ok = false;
    check(ok, "impression's left-hand chords move with every voice the same way 90% of the time, the first four styles 60% or less");

    ok = n[minimal].repeat >= 0.8;
    for (int wi = 0; wi < kWritingCount; ++wi)
        if (wi != minimal && kWritings[wi].gen == WG_NONE && n[wi].repeat > 0.5) ok = false;
    check(ok, "80% or more of minimal's four-note figures were just heard, 50% or less of any other style with a melody");

    ok = n[impression].five >= 0.88;
    for (int wi = 0; wi < kWritingCount; ++wi)
        if (wi < 4 && n[wi].five > 0.82) ok = false;
    check(ok, "impression's melody keeps to five notes of its mode 88% of the time, the first four styles 82% or less");

    ok = n[modal].pedal >= 0.5;
    check(ok, "modal's bass is on the tonic at least half the time");

    ok = n[swing].walk >= 0.3;
    for (int wi = 0; wi < kWritingCount; ++wi)
        if (wi != swing && kWritings[wi].gen == WG_NONE && n[wi].walk >= n[swing].walk) ok = false;
    check(ok, "swing has the largest share of lone quarter notes in the left hand of any style with a left-hand figure, 30% or more");

    // What CHROMATICISM adds, outside STRICT.
    printf("  outside STRICT (HARMONIC, CHROMATICISM 0.7, %d seeds of %d bars)\n", kSeeds, kBars);
    for (int wi = 0; wi < kWritingCount; ++wi) {
        if (kWritings[wi].harmony == 0) continue;
        const Harmony& h = harmonyOf(kWritings[wi]);
        long chords = 0, secondary = 0, borrowed = 0, subs = 0, alts = 0, mel = 0, blue = 0, outside = 0, notes = 0;
        for (int s = 1; s <= kSeeds; ++s) {
            Params p;
            p.writing = wi;
            p.keyMode = KEY_HARMONIC;
            p.chromaticism = 0.7f;
            std::vector<Phrase> ph = render(p, (uint64_t)s, kBars);
            const int* key = keyScale(kWritings[wi], p);
            for (size_t i = 0; i < ph.size(); ++i) {
                for (size_t c = 0; c < ph[i].chords.size(); ++c) {
                    int id = ph[i].chords[c].id;
                    int cls = chordSpelling(kWritings[wi], p, id).cls;
                    ++chords;
                    if (cls == CC_SECONDARY) ++secondary;
                    if (cls == CC_BORROWED) ++borrowed;
                    if (&h == &kJazzHarmony && id == J_SUB_V) ++subs;
                    if (&h == &kJazzHarmony && id == J_V_ALT) ++alts;
                }
                for (size_t k = 0; k < ph[i].score.size(); ++k) {
                    const Note& nt = ph[i].score[k];
                    ++notes;
                    if (!inScale(nt.pitch, key, p.root)) ++outside;
                    if (nt.role != ROLE_MELODY) continue;
                    ++mel;
                    int pc = ((nt.pitch - p.root) % 12 + 12) % 12;
                    if (pc == 3 || pc == 6 || pc == 10) ++blue;
                }
            }
        }
        printf("  %-10s chords: secondary dominants %4.1f%%  other out-of-mode %4.1f%%", kWritings[wi].name,
               100.0 * secondary / chords, 100.0 * borrowed / chords);
        if (&h == &kJazzHarmony)
            printf(" (tritone substitutes %.1f%%, altered dominants %.1f%%)", 100.0 * subs / chords,
                   100.0 * alts / chords);
        printf("   notes outside the mode %4.1f%%   melody on the flat third, fifth or seventh %4.1f%%\n",
               100.0 * outside / notes, 100.0 * blue / mel);
        char buf[160];
        if (&h == &kJazzHarmony) {
            snprintf(buf, sizeof buf, "%s: tritone substitutes, altered dominants and blue notes all occur", kWritings[wi].name);
            check(subs > 0 && alts > 0 && blue > 0, buf);
        } else {
            snprintf(buf, sizeof buf, "%s: chords or notes from outside the mode occur", kWritings[wi].name);
            check(borrowed > 0 || outside > 0, buf);
        }
    }
}

static void measureKeys() {
    printf("held keys and the pedal\n");
    long overlaps = 0, shortNotes = 0, pedalBad = 0, pedals = 0, notes = 0;
    for (int wi = 0; wi < kWritingCount; ++wi)
        for (int pf = 0; pf < kPerformerCount; ++pf)
            for (int s = 1; s <= 3; ++s) {
                Params p;
                p.writing = wi;
                p.performer = pf;
                p.articulation = s == 1 ? 1.f : 0.5f;
                p.rubato = 1.f;
                std::vector<Phrase> ph = render(p, (uint64_t)s, kBars);
                double offAt[128];
                for (int i = 0; i < 128; ++i) offAt[i] = -1e9;
                bool down = false;
                double lastPedal = -1e9;
                for (size_t i = 0; i < ph.size(); ++i) {
                    std::vector<Played> pl = ph[i].played;
                    for (size_t a = 1; a < pl.size(); ++a) {
                        Played x = pl[a];
                        size_t b = a;
                        while (b > 0 && pl[b - 1].on > x.on) {
                            pl[b] = pl[b - 1];
                            --b;
                        }
                        pl[b] = x;
                    }
                    for (size_t k = 0; k < pl.size(); ++k) {
                        ++notes;
                        if (pl[k].on < offAt[pl[k].pitch]) ++overlaps;
                        if (pl[k].off - pl[k].on < 0.004) ++shortNotes;
                        if (pl[k].off > offAt[pl[k].pitch]) offAt[pl[k].pitch] = pl[k].off;
                    }
                    for (size_t k = 0; k < ph[i].pedal.size(); ++k) {
                        ++pedals;
                        const PedalEvent& e = ph[i].pedal[k];
                        if (e.down == down || e.t < lastPedal) ++pedalBad;
                        down = e.down;
                        lastPedal = e.t;
                    }
                }
                if (down) ++pedalBad;
            }
    printf("  %ld notes, %ld pedal changes over every style of writing and performance\n", notes, pedals);
    check(overlaps == 0, "no key is struck while it is still down");
    check(shortNotes == 0, "no note is shorter than 4/1000 of a beat");
    check(pedalBad == 0 && pedals > 0, "the pedal alternates down and up in time order and is up at the end");
}

// ---- what tells the performance styles apart ------------------------------------

struct PlayNumbers {
    double melLate, accLate;  // ms after the time map, melody and the rest
    double vel, melVel, bassVel, innerVel;
    double rolled;            // ms between the lowest and highest note of a chord of three or more
    double held;              // share of notes 30 ms or more after the time map
    double climb, drop;       // mean velocity at 50-72% of a phrase, and at 75-95%
    double pedal;             // pedal changes a phrase
    double length;            // sounding share of a written length
};

static PlayNumbers playNumbers(int pf) {
    PlayNumbers r;
    Stats ml, al, v, mv, bv, iv, roll, climb, drop, len;
    long late = 0, n = 0, ped = 0, phrases = 0;
    for (int s = 1; s <= kSeeds; ++s) {
        Params p;
        p.performer = pf;
        p.writing = writingByName("nocturne");
        std::vector<Phrase> ph = render(p, (uint64_t)s, kBars);
        const double ms = 60000.0 / p.bpm;
        for (size_t i = 0; i < ph.size(); ++i) {
            const PhrasePlan& pl = ph[i].plan;
            ++phrases;
            ped += (long)ph[i].pedal.size();
            for (size_t k = 0; k < ph[i].played.size(); ++k) {
                const Played& q = ph[i].played[k];
                double d = (q.on - warpBeat(ph[i].map, q.nominal)) * ms;
                (q.role == ROLE_MELODY ? ml : al).add(d);
                ++n;
                if (d >= 30.0) ++late;
                v.add(q.vel);
                if (q.role == ROLE_MELODY) mv.add(q.vel);
                if (q.role == ROLE_BASS) bv.add(q.vel);
                if (q.role == ROLE_INNER) iv.add(q.vel);
                double u = (q.nominal - pl.start) / pl.length();
                if (u >= 0.5 && u < 0.72) climb.add(q.vel);
                if (u >= 0.75 && u < 0.95 && q.nominal < pl.cadenceBeat()) drop.add(q.vel);
                len.add((q.off - q.on) / q.dur);
                // the chord it is the lowest note of
                double lo = q.on, hi = q.on;
                int size = 0;
                bool lowest = true;
                for (size_t j = 0; j < ph[i].played.size(); ++j) {
                    const Played& o = ph[i].played[j];
                    if (std::fabs(o.nominal - q.nominal) > 1e-9) continue;
                    ++size;
                    if (o.pitch < q.pitch) lowest = false;
                    if (o.on > hi) hi = o.on;
                }
                if (lowest && size >= 3) roll.add((hi - lo) * ms);
            }
        }
    }
    r.melLate = ml.mean();
    r.accLate = al.mean();
    r.vel = v.mean();
    r.melVel = mv.mean();
    r.bassVel = bv.mean();
    r.innerVel = iv.mean();
    r.rolled = roll.n ? roll.mean() : 0.0;
    r.held = n ? (double)late / n : 0.0;
    r.climb = climb.mean();
    r.drop = drop.mean();
    r.pedal = phrases ? (double)ped / phrases : 0.0;
    r.length = len.mean();
    return r;
}

static void measurePlay() {
    printf("what tells the performance styles apart (nocturne, %d seeds of %d bars, 100 bpm)\n", kSeeds, kBars);
    printf("  %-14s %7s %7s %5s %6s %6s %6s %6s %5s %6s %6s %5s %5s\n", "", "melody", "others", "mean", "melody",
           "bass", "inner", "chord", "30 ms", "at the", "after", "pedal", "note");
    printf("  %-14s %7s %7s %5s %6s %6s %6s %6s %5s %6s %6s %5s %5s\n", "", "ms late", "ms late", "vel", "vel",
           "vel", "vel", "roll", "late", "peak", "it", "/phr", "len");
    std::vector<PlayNumbers> n;
    for (int pf = 0; pf < kPerformerCount; ++pf) {
        PlayNumbers r = playNumbers(pf);
        n.push_back(r);
        printf("  %-14s %7.1f %7.1f %5.1f %6.1f %6.1f %6.1f %6.1f %4.0f%% %6.1f %6.1f %5.1f %5.2f\n",
               kPerformers[pf].name, r.melLate, r.accLate, r.vel, r.melVel, r.bassVel, r.innerVel, r.rolled,
               100 * r.held, r.climb, r.drop, r.pedal, r.length);
    }
    const int singing = performerByName("singing"), laid = performerByName("laid back"),
              driving = performerByName("driving"), light = performerByName("light"),
              heavy = performerByName("heavy"), hesitant = performerByName("hesitant"),
              dramatic = performerByName("dramatic");
    check(n[laid].melLate - n[laid].accLate >= 15.0 && n[singing].melLate - n[singing].accLate <= -8.0,
          "laid back: the melody is 15 ms or more behind the other notes; in singing it leads them by 8 or more");
    check(n[driving].melLate <= -8.0 && n[driving].accLate <= -8.0,
          "driving: every voice is 8 ms or more ahead of the beat on average");
    check(n[light].vel <= n[singing].vel - 6.0 && n[light].pedal == 0.0 && n[light].length <= n[singing].length - 0.1 &&
          n[light].melVel - n[light].innerVel >= n[singing].melVel - n[singing].innerVel + 6.0,
          "light: softer than singing by 6 or more, no pedal, shorter notes, the melody further over the inner notes");
    check(n[heavy].vel >= n[singing].vel + 6.0 && n[heavy].bassVel - n[heavy].melVel >= n[singing].bassVel - n[singing].melVel + 5.0 &&
          n[heavy].rolled >= 30.0,
          "heavy: louder than singing by 6 or more, the bass brought out by 5 or more, chords rolled over 30 ms or more");
    bool onlyHeavy = true, onlyHesitant = true;
    for (int pf = 0; pf < kPerformerCount; ++pf) {
        // Laid back counts in neither: its tune is behind on purpose.
        if (pf != heavy && pf != laid && n[pf].rolled > 15.0) onlyHeavy = false;
        if (pf != hesitant && pf != heavy && pf != laid && n[pf].held > 0.03) onlyHesitant = false;
    }
    check(onlyHeavy, "no style but heavy (and laid back, whose tune is late) spreads a chord over more than 15 ms");
    check(n[hesitant].held >= 0.1 && onlyHesitant,
          "hesitant: one note in ten or more comes 30 ms or more late; 3% or less in the styles that do not hold back");
    check(n[dramatic].climb - n[dramatic].drop >= 10.0 && n[singing].climb - n[singing].drop <= 6.0,
          "dramatic: the phrase drops by 10 or more after its peak; singing by 6 or less");
}

static void measureCpu() {
    printf("engine CPU\n");
    Engine e;
    e.reset(1);
    Phrase ph;
    long bars = 0, notes = 0;
    double beats = 0;
    auto t0 = std::chrono::steady_clock::now();
    while (bars < 40000) {
        e.next(ph);
        bars += ph.plan.bars;
        beats += ph.plan.length();
        notes += (long)ph.played.size();
    }
    auto t1 = std::chrono::steady_clock::now();
    double us = std::chrono::duration<double, std::micro>(t1 - t0).count();
    double realSeconds = beats * 60.0 / 120.0;
    printf("  %ld bars, %ld notes in %.1f ms: %.1f us a bar, %.2f us a note\n", bars, notes, us / 1000.0,
           us / bars, us / notes);
    printf("  at 120 bpm that is %.5f%% of one core (the engine runs on the worker thread)\n",
           100.0 * (us / 1e6) / realSeconds);
    printf("  the scheduler is not built yet (step 2): nothing to time there\n");
    check(us / bars < 500.0, "a bar is written and performed in under half a millisecond");
}

static int cmdMeasure() {
    measureKey();
    measureRange();
    measureDensity();
    measureEnergy();
    measureRubato();
    measurePhrases();
    measureDrift();
    measureSeed();
    measureMelody();
    measureStyles();
    measureKeys();
    measurePlay();
    measureCpu();
    printf(failures ? "%d FAILED\n" : "all checks passed\n", failures);
    return failures ? 1 : 0;
}

int main(int argc, char** argv) {
    if (argc >= 2 && !strcmp(argv[1], "gen")) return cmdGen(argc, argv);
    if (argc >= 2 && !strcmp(argv[1], "measure")) return cmdMeasure();
    if (argc >= 2 && !strcmp(argv[1], "list")) return cmdList();
    fprintf(stderr, "usage: lusor_probe gen [--seed N] [--bars N] [--style S] [--perf S] [--out file.mid] ...\n"
                    "       lusor_probe measure\n"
                    "       lusor_probe list\n");
    return 2;
}
