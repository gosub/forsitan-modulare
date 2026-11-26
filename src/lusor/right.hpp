// right.hpp - lusor's right hand: a melody, and now and then chord tones
// under it. doc/design/lusor.md 4.4.
//
// The melody is written a bar at a time. Its rhythm is one or two cells from
// kCells, weighted by the style of writing and by DENSITY, and often the
// rhythm of an earlier bar again, which is what makes a bar sound like an
// answer to another instead of a new thought. Its pitches move on the degrees
// of the scale in force over the current chord; every candidate within an
// octave of the last note is weighted by:
//   - the size of the step (seconds far ahead of leaps);
//   - what a leap asks for next (a step back into the gap);
//   - the chord: chord tones on the strong beats and under long notes, the
//     others reached by step and left by step;
//   - the contour of the phrase: a line that rises to a high point past the
//     middle and falls to the note the cadence was promised.
// The weights are reshaped, never filtered after the fact (the design's rule),
// with one exception: the note on the cadence's downbeat is the planned one.
//
// The first bars are drawn from the phrase's material and the rest from the
// phrase, as in the harmony, so two phrases of one material open alike.

#pragma once

#include "rng.hpp"
#include "score.hpp"
#include "tables.hpp"

#include "left.hpp"

#include <cmath>
#include <cstdlib>
#include <vector>

namespace lusor {

// The right hand of the pattern style: not a melody but a cell, a handful of
// notes above the chord's root drawn once for the whole piece, repeated
// without a break. The process is additive: the cell is played three notes
// long, then four, five, six, five, four and round again, two bars at each
// length, and starts over on the bar line whenever its length changes. At
// three, five and six notes it does not fit the bar, so it shifts against
// the beat and against the left hand's own cell. The cell does not follow
// the chords: it stays on the same notes of the mode while the left hand
// changes the harmony under it, which recolours it. One note of the cell may
// be a rest (never one of the first three, so the shortest cell is whole).
// The piece's last bar is one held tonic.
inline void generateRightPattern(const PhrasePlan& pl, const Params& p, const Writing& w,
                                 const std::vector<Chord>& chords, uint64_t seed,
                                 std::vector<Note>& out) {
    const int* key = keyScale(w, p);
    const int root = p.root;
    const int bpb = pl.beatsPerBar;
    const int split = handSplit(p);
    const int lo = split + 2, hi = split + 27;
    const double step = patternStep(p, HAND_RIGHT);

    // The cell: steps of the mode above the tonic. Thirds and fifths most,
    // the notes between less.
    Rng cr = stream(seed, L_RIGHT, 7777, 0);
    static const int offs[7] = {2, 4, 7, 1, 3, 5, 6};
    static const double offW[7] = {3, 3, 0.8, 1.5, 1, 0.8, 0.2};
    int cell[6];
    cell[0] = 0;
    int restAt = cr.chance(0.5) ? cr.range(3, 5) : -1;
    for (int i = 1; i < 6; ++i) {
        double cw[7];
        for (int k = 0; k < 7; ++k) cw[k] = offs[k] == cell[i - 1] ? 0.0 : offW[k];
        int k = cr.pick(cw, 7, 1.0);
        cell[i] = offs[k < 0 ? 0 : k];
    }

    static const int lengths[6] = {3, 4, 5, 6, 5, 4};
    for (int b = 0; b < pl.bars; ++b) {
        const double barStart = pl.start + (double)(b * bpb);
        if (pl.closing && b == pl.bars - 1) {
            int d = 35;
            while (degreeToPitch(d, key, root) < split + 7) d += 7;
            Note nt = {barStart, (double)bpb, degreeToPitch(d, key, root), HAND_RIGHT, ROLE_MELODY, true, 0};
            out.push_back(nt);
            continue;
        }
        const long absBar = (long)(barStart / bpb + 0.5);
        const long seg = absBar / 2;
        const int len = lengths[seg % 6];
        const long segStart = (long)((double)(seg * 2 * bpb) / step + 0.5);
        const int count = (int)((double)bpb / step + 0.5);
        for (int s = 0; s < count; ++s) {
            const double t = barStart + s * step;
            const long g = (long)(t / step + 0.5) - segStart;
            const int at = (int)(g % len);
            if (at == restAt) continue;
            // Over a chord from outside the mode the cell takes that chord's
            // altered notes, as a melody would.
            const Chord& ch = chordAt(chords, t);
            int ls[7];
            localScale(ch, key, ls);
            int d = 28;
            while (degreeToPitch(d, key, root) < lo + 3) d += 7;
            int q = degreeToPitch(d + cell[at], ls, root);
            while (q > hi) q -= 12;
            Note nt = {t, step, q, HAND_RIGHT, ROLE_MELODY, false, 0};
            out.push_back(nt);
        }
    }
}

struct BarRhythm {
    int n;
    double on[16];     // beats from the bar line
    double dur[16];
    bool restAfter[16];
    BarRhythm() : n(0) {}
};

inline void appendCell(BarRhythm& r, const Cell& c, double at) {
    double t = at;
    for (int i = 0; i < c.n; ++i) {
        double d = c.d[i];
        if (d < 0) {
            if (r.n > 0) r.restAfter[r.n - 1] = true;
            t -= d;
            continue;
        }
        if (r.n < 16) {
            r.on[r.n] = t;
            r.dur[r.n] = d;
            r.restAfter[r.n] = false;
            ++r.n;
        }
        t += d;
    }
}

inline double rightRateTarget(const Params& p, const Writing& w, int texture) {
    double bal = 2.0 * clamp01(p.balance);
    if (bal > 1.3) bal = 1.3;
    double t = w.rhRate * (0.2 + 1.8 * clamp01(p.density)) * bal;
    if (texture == TEX_REST) t *= 0.5;
    if (texture == TEX_ARPEGGIO) t *= 0.7;
    if (texture == TEX_CLIMAX) t *= 1.15;
    return t;
}

inline double cellWeight(const Cell& c, const Writing& w, double target) {
    double x = c.w;
    if (c.flags & CELL_DOTTED) x *= w.dotted;
    if (c.flags & CELL_FAST) x *= w.fast;
    if (c.flags & CELL_REST) x *= w.rests;
    if (c.flags & CELL_SYNC) x *= w.sync;
    int notes = 0;
    for (int i = 0; i < c.n; ++i)
        if (c.d[i] > 0) ++notes;
    double d = ((double)notes / (double)c.beats - target) / 0.45;
    return x * std::exp(-0.5 * d * d);
}

// One bar's rhythm. A bar of four is a whole-bar cell or two half-bar cells,
// the second often the first again. The number of draws does not depend on
// what is drawn.
inline BarRhythm pickRhythm(Rng& rng, const Writing& w, double target, double temp) {
    BarRhythm r;
    double cw[64];
    if (w.beatsPerBar == 3) {
        for (int i = 0; i < kCellCount; ++i)
            cw[i] = kCells[i].beats == 3 ? cellWeight(kCells[i], w, target) : 0.0;
        int c = rng.pick(cw, kCellCount, temp);
        if (c < 0) c = 17;
        appendCell(r, kCells[c], 0.0);
        return r;
    }
    double pairW = 0.0;
    for (int i = 0; i < kCellCount; ++i) {
        cw[i] = kCells[i].beats == 4 ? cellWeight(kCells[i], w, target) : 0.0;
        if (kCells[i].beats == 2) pairW += cellWeight(kCells[i], w, target);
    }
    cw[kCellCount] = 0.6 * pairW;
    int whole = rng.pick(cw, kCellCount + 1, temp);
    for (int i = 0; i < kCellCount; ++i)
        cw[i] = kCells[i].beats == 2 ? cellWeight(kCells[i], w, target) : 0.0;
    int a = rng.pick(cw, kCellCount, temp);
    int b = rng.pick(cw, kCellCount, temp);
    bool same = rng.chance(0.4);
    if (whole >= 0 && whole < kCellCount) {
        appendCell(r, kCells[whole], 0.0);
        return r;
    }
    if (a < 0) a = 1;
    if (b < 0 || same) b = a;
    // A rest opens a bar, not its second half: there it would only be a hole.
    if (kCells[b].d[0] < 0) b = a;
    appendCell(r, kCells[a], 0.0);
    appendCell(r, kCells[b], 2.0);
    return r;
}

// What the choice of one note is conditioned on.
struct MelodyCtx {
    int prevDeg, prevPitch, prevDelta;
    bool prevNonChord;
    const Chord* chord;
    const int* scale;   // the local scale, seven steps
    int root;
    int strength;       // 2 = the bar line or the half bar, 1 = a beat, 0 = between
    double dur;
    double target, sigma;
    int lo, hi;         // pitch range
    bool settle;        // a rest follows: nothing may be left hanging
    const Chord* nextChord;  // the chord under the next note
    const int* nextScale;
    bool aim;           // the next note is the cadence note
    int aimDeg;
    bool repeats;       // a texture that likes a repeated note
    double pent;        // how much the two degrees outside the pentatonic are thinned
    int pentA, pentB;   // which two
};

// Can a note outside the chord be left by step onto a note of the chord the
// next note will sound over? If not it has nowhere to resolve to.
inline bool resolves(const MelodyCtx& c, int d) {
    for (int s = -1; s <= 1; s += 2) {
        int q = degreeToPitch(d + s, c.nextScale, c.root);
        if (q >= c.lo && q <= c.hi && isChordTone(*c.nextChord, q, c.root)) return true;
    }
    return false;
}

// The weight of one candidate, in two parts. `taste` is what VARIATION's
// temperature flattens: the size of the step and the pull of the contour.
// The return value is grammar (how a note outside the chord is reached and
// left, what follows a leap) and is applied after the temperature, so a high
// VARIATION wanders further without forgetting how to resolve.
inline double degreeWeight(const MelodyCtx& c, int d, double& taste) {
    static const double prior[8] = {1.2, 4.0, 2.0, 0.9, 0.7, 0.35, 0.1, 0.3};
    taste = 0.0;
    int pitch = degreeToPitch(d, c.scale, c.root);
    if (pitch < c.lo || pitch > c.hi) return 0.0;
    int delta = d - c.prevDeg;
    int ad = std::abs(delta);
    if (ad > 7) return 0.0;
    taste = prior[ad];
    if (ad == 0 && c.repeats) taste *= 3.0;
    if (c.pent > 0.0) {
        int cls = floorMod(d, 7);
        if (cls == c.pentA || cls == c.pentB) taste *= 1.0 - 0.9 * c.pent;
    }
    double x = 1.0;

    // After a leap, a step back into the gap; not another leap the same way.
    if (std::abs(c.prevDelta) >= 3) {
        bool back = (delta > 0) != (c.prevDelta > 0) && ad > 0;
        if (back && ad <= 2) x *= 2.5;
        if (!back && ad >= 2) x *= 0.25;
    }
    // A note outside the chord is left by step, onward if it was passing.
    if (c.prevNonChord) {
        if (ad != 1) x *= 0.03;
        else if ((delta > 0) == (c.prevDelta > 0)) x *= 1.5;
    }
    bool ct = isChordTone(*c.chord, pitch, c.root);
    if (!ct) {
        // ...and reached by step, on a weak place, and never held.
        if (ad > 1) x *= 0.1;
        x *= c.strength == 2 ? 0.06 : (c.strength == 1 ? 0.3 : 0.9);
        if (c.dur >= 1.5 || c.settle || !resolves(c, d)) x *= 0.03;
        // Before the cadence it may only be the cadence note's neighbour.
        if (c.aim && std::abs(d - c.aimDeg) != 1) x *= 0.02;
    }
    // Intervals a singer avoids: the tritone, and the augmented second of
    // the harmonic minor.
    int semis = std::abs(pitch - c.prevPitch);
    if (semis == 6) x *= 0.15;
    if (ad == 1 && semis == 3) x *= 0.2;

    double z = ((double)d - c.target) / c.sigma;
    taste *= std::exp(-0.5 * z * z);

    if (c.aim) {
        int da = std::abs(d - c.aimDeg);
        x *= da == 1 ? 6.0 : (da == 2 ? 2.0 : (da == 0 ? 0.3 : (da == 3 ? 0.5 : 0.3 / da)));
    }
    return x;
}

inline int chooseDegree(Rng& rng, const MelodyCtx& c, double temp) {
    double cw[15];
    double inv = 1.0 / temp;
    for (int i = 0; i < 15; ++i) {
        double taste;
        double rule = degreeWeight(c, c.prevDeg - 7 + i, taste);
        cw[i] = taste > 0.0 ? std::pow(taste, inv) * rule : 0.0;
    }
    int k = rng.pick(cw, 15, 1.0);
    if (k >= 0) return c.prevDeg - 7 + k;
    // Nothing possible from here (the range moved under the hand): the
    // nearest chord tone inside the range.
    for (int off = 0; off < 30; ++off) {
        for (int s = -1; s <= 1; s += 2) {
            int d = c.prevDeg + s * off;
            int pitch = degreeToPitch(d, c.scale, c.root);
            if (pitch >= c.lo && pitch <= c.hi && isChordTone(*c.chord, pitch, c.root)) return d;
        }
    }
    return c.prevDeg;
}

inline void generateRight(const PhrasePlan& pl, const Params& p, const Writing& w,
                          const std::vector<Chord>& chords, uint64_t seed,
                          std::vector<Note>& out) {
    // BALANCE all the way left: this hand rests.
    if (p.balance < 0.08f) return;
    if (w.pattern) {
        generateRightPattern(pl, p, w, chords, seed, out);
        return;
    }

    const int* key = keyScale(w, p);
    const int root = p.root;
    const int bpb = pl.beatsPerBar;
    const int split = handSplit(p);
    const int lo = split + 2, hi = split + 27;
    const double temp = temperatureOf(p.variation);
    const double rate = rightRateTarget(p, w, pl.texture);
    const uint64_t own = 0x100000ull + (uint64_t)pl.index;

    // The contour, from the material: where the line starts, how far it
    // rises and where its high point falls.
    Rng mr = stream(seed, L_RIGHT, (uint64_t)pl.material, 999);
    int centre = 35;
    {
        int want = split + 12, best = 1 << 30;
        for (int d = 14; d < 70; ++d) {
            int e = std::abs(degreeToPitch(d, key, root) - want);
            if (e < best) {
                best = e;
                centre = d;
            }
        }
    }
    int s0 = centre + mr.range(-2, 2);
    int height = 3 + mr.range(0, 2) + (pl.texture == TEX_CLIMAX ? 2 : 0);
    double peakU = 0.5 + 0.2 * mr.uniform();
    {
        // Start on a note of the opening chord.
        int ls[7];
        localScale(chords[0], key, ls);
        static const int tryOff[5] = {0, 1, -1, 2, -2};
        for (int i = 0; i < 5; ++i) {
            int q = degreeToPitch(s0 + tryOff[i], ls, root);
            if (isChordTone(chords[0], q, root) && q >= lo && q <= hi) {
                s0 += tryOff[i];
                break;
            }
        }
    }

    // The cadence note, promised now: the tonic for a full close, a note of
    // the dominant for a half close, the tonic or its third otherwise.
    Rng tr = stream(seed, L_RIGHT, own, 999);
    int cadDeg = s0;
    {
        double cw[12];
        int cd[12], n = 0;
        for (int d = s0 - 5; d <= s0 + 4 && n < 12; ++d) {
            int cls = floorMod(d, 7);
            bool ok;
            int q = degreeToPitch(d, key, root);
            if (w.harmony) {
                // A style with its own harmony: a note of whatever chord its
                // cadence lands on, the tonic when a period closes on one
                // that has it.
                const Chord& fin = chordAt(chords, pl.cadenceBeat());
                ok = isChordTone(fin, q, root);
                if (pl.cadence == CAD_AUTHENTIC && pl.lastOfPeriod && chordHasPc(fin, 0)) ok = cls == 0;
            } else if (pl.cadence == CAD_HALF) ok = cls == 1 || cls == 4 || cls == 6;
            else if (pl.cadence == CAD_AUTHENTIC && pl.lastOfPeriod) ok = cls == 0;
            else ok = cls == 0 || cls == 2;
            if (!ok || q < lo || q > hi) continue;
            cd[n] = d;
            cw[n] = std::exp(-0.5 * std::abs((double)d - (double)(s0 - 1)));
            ++n;
        }
        int k = tr.pick(cw, n, temp);
        if (k >= 0) cadDeg = cd[k];
        else {
            // Out of reach of the start: the nearest tonic in range.
            for (int off = 0; off < 40; ++off) {
                int d = s0 + ((off & 1) ? -(off + 1) / 2 : off / 2);
                int q = degreeToPitch(d, key, root);
                if (floorMod(d, 7) == 0 && q >= lo && q <= hi) {
                    cadDeg = d;
                    break;
                }
            }
        }
    }

    struct Mel {
        double on, dur;
        int deg, pitch;
        bool restAfter, groupEnd;
        double chromDraw;
    };
    std::vector<Mel> mel;
    BarRhythm rhythms[8];
    std::vector<int> degs[8];

    MelodyCtx c;
    c.prevDeg = s0;
    c.prevPitch = degreeToPitch(s0, key, root);
    c.prevDelta = 0;
    c.prevNonChord = false;
    c.root = root;
    c.lo = lo;
    c.hi = hi;
    c.repeats = pl.texture == TEX_REPETITION;
    // Five notes of the mode: without its fourth and seventh when its third
    // is major, without its second and sixth when it is minor.
    c.pent = w.pent;
    c.pentA = key[2] == 4 ? 3 : 1;
    c.pentB = key[2] == 4 ? 6 : 5;

    const double total = pl.length();
    // The line has fallen to the cadence note by the cadence bar; in a
    // two-bar phrase that leaves the high point no later than a third in.
    const double fallEnd = (double)(pl.bars - 1) / (double)pl.bars;
    if (peakU > fallEnd - 0.15) peakU = fallEnd - 0.15;

    for (int b = 0; b < pl.bars && b < 8; ++b) {
        Rng rng = b < pl.headBars ? stream(seed, L_RIGHT, (uint64_t)pl.material, (uint64_t)b)
                                  : stream(seed, L_RIGHT, own, (uint64_t)b);
        const double barStart = pl.start + (double)(b * bpb);
        const bool cadenceBar = b == pl.bars - 1;

        BarRhythm r;
        int src = -1;
        bool reusePitch = false;
        if (cadenceBar) {
            // One note, then a breath; the piece's last note fills its bar.
            bool shorter = rng.chance(0.35);
            double d = pl.closing ? (double)bpb : (shorter ? (double)bpb - 2.0 : (double)bpb - 1.0);
            r.n = 1;
            r.on[0] = 0.0;
            r.dur[0] = d;
            r.restAfter[0] = true;
        } else {
            double r1 = rng.uniform();
            double r2 = rng.uniform();
            r = pickRhythm(rng, w, rate, temp);
            double pBack2 = c.repeats ? 0.7 : 0.5, pBack1 = c.repeats ? 0.95 : 0.62;
            if (b >= 2 && r1 < pBack2) src = b - 2;
            else if (b >= 1 && r1 < pBack1) src = b - 1;
            if (src >= 0) {
                r = rhythms[src];
                reusePitch = r2 < 0.6;
            }
        }
        rhythms[b] = r;
        degs[b].clear();

        for (int i = 0; i < r.n; ++i) {
            const double t = barStart + r.on[i];
            const Chord& ch = chordAt(chords, t);
            int ls[7];
            localScale(ch, key, ls);
            c.chord = &ch;
            c.scale = ls;
            double pos = r.on[i];
            bool onBeat = std::fabs(pos - std::floor(pos + 0.5)) < 1e-6;
            c.strength = (pos < 1e-6 || (bpb == 4 && std::fabs(pos - 2.0) < 1e-6)) ? 2 : (onBeat ? 1 : 0);
            c.dur = r.dur[i];
            double u = (t - pl.start) / total;
            double top = (double)(s0 + height);
            if (u < peakU) c.target = (double)s0 + (double)height * (u / peakU);
            else {
                double v = (u - peakU) / (fallEnd - peakU);
                if (v > 1.0) v = 1.0;
                c.target = top + ((double)cadDeg - top) * v;
            }
            c.sigma = 2.6 - 1.4 * u;
            c.settle = r.restAfter[i];
            // The next note: the next of this bar, or the next bar line.
            double tn = i + 1 < r.n ? barStart + r.on[i + 1] : barStart + (double)bpb;
            if (tn > pl.end() - 1e-9) tn = t;
            const Chord& chn = chordAt(chords, tn);
            int lsn[7];
            localScale(chn, key, lsn);
            c.nextChord = &chn;
            c.nextScale = lsn;
            // The last note before the cadence aims a step away from it.
            c.aim = b == pl.bars - 2 && i == r.n - 1;
            c.aimDeg = cadDeg;

            int d = chooseDegree(rng, c, temp);
            double fillDraw = rng.uniform();
            double chromDraw = rng.uniform();

            if (cadenceBar) {
                d = cadDeg;
            } else if (reusePitch && i >= 1 && i < (int)degs[src].size()) {
                // The earlier bar's shape, moved to where this bar began, as
                // long as it still fits the chord.
                int cand = c.prevDeg + (degs[src][i] - degs[src][i - 1]);
                int q = degreeToPitch(cand, ls, root);
                int ad = std::abs(cand - c.prevDeg);
                bool ct = isChordTone(ch, q, root);
                bool ok = q >= lo && q <= hi && ad <= 7;
                if (!ct && (c.strength == 2 || c.dur >= 1.5 || ad > 1 || c.settle)) ok = false;
                if (!ct && ok && !resolves(c, cand)) ok = false;
                if (c.prevNonChord && ad != 1) ok = false;
                if (c.aim) ok = false;
                if (ok) d = cand;
            }

            int pitch = degreeToPitch(d, ls, root);
            Mel m;
            m.on = t;
            m.dur = r.dur[i];
            m.deg = d;
            m.pitch = pitch;
            m.restAfter = r.restAfter[i];
            m.groupEnd = r.restAfter[i] || (i == r.n - 1 && (b & 1) && r.dur[i] >= 1.0);
            m.chromDraw = chromDraw;
            mel.push_back(m);
            degs[b].push_back(d);

            c.prevDelta = d - c.prevDeg;
            c.prevDeg = d;
            c.prevPitch = pitch;
            c.prevNonChord = !isChordTone(ch, pitch, root);

            // Chord tones under the note: always in a four-part style, more
            // with ENERGY and in the chordal textures elsewhere.
            double fillP = w.fill + (clamp01(p.energy) - 0.5) * 0.5;
            if (pl.texture == TEX_CHORDAL) fillP += 0.6;
            if (pl.texture == TEX_CLIMAX) fillP += 0.7;
            if (pl.texture == TEX_REST) fillP -= 0.2;
            if (cadenceBar && pl.closing) fillP = 1.0;
            if (m.dur >= 1.0 && fillDraw < fillP && !c.prevNonChord) {
                int want = (pl.texture == TEX_CHORDAL || pl.texture == TEX_CLIMAX ||
                            (cadenceBar && pl.closing)) ? 2 : 1;
                int floor = pitch - 12 > split ? pitch - 12 : split;
                for (int q = pitch - 3; q >= floor && want > 0; --q) {
                    if (!isChordTone(ch, q, root)) continue;
                    Note nt = {t, m.dur, q, HAND_RIGHT, ROLE_FILL, false, 0};
                    out.push_back(nt);
                    --want;
                    --q;  // not the very next semitone: no seconds in the hand
                }
            }
        }
    }

    // Anticipation: a note due on a beat comes an eighth early and is held
    // over it, taking the eighth from the note before. The written layer's
    // half of syncopation (the other half, swing, is in the time map). These
    // draws are a stream of their own, so a style without anticipation
    // draws the same melody as it always did.
    Rng sync = stream(seed, L_RIGHT, own, 555);
    for (size_t i = 1; i < mel.size(); ++i) {
        double a = sync.uniform();
        if (w.anticipate <= 0.f) continue;
        Mel& m = mel[i];
        Mel& before = mel[i - 1];
        double pos = std::fmod(m.on - pl.start, (double)bpb);
        bool onBeat = std::fabs(pos - std::floor(pos + 0.5)) < 1e-6;
        if (!onBeat) continue;
        bool strong = pos < 1e-6 || (bpb == 4 && std::fabs(pos - 2.0) < 1e-6);
        bool joined = m.on - (before.on + before.dur) < 1e-6;
        if (joined && before.dur < 1.0 - 1e-6) continue;
        if (a >= w.anticipate * (strong ? 1.0 : 0.5)) continue;
        m.on -= 0.5;
        m.dur += 0.5;
        if (joined) before.dur -= 0.5;
    }

    // Blue notes: a passing major third, fifth or major seventh of the key
    // played a semitone flat. A colour, so not in STRICT.
    double blueP = p.keyMode == KEY_STRICT ? 0.0
                   : w.blue * (p.keyMode == KEY_HARMONIC ? 0.6 : 1.0) * (0.3 + 0.7 * clamp01(p.chromaticism));
    for (size_t i = 0; i < mel.size(); ++i) {
        double a = sync.uniform();
        if (blueP <= 0.0 || a >= blueP) continue;
        Mel& m = mel[i];
        int pc = floorMod(m.pitch - root, 12);
        if (pc != 4 && pc != 7 && pc != 11) continue;
        if (m.dur > 1.0 || isChordTone(chordAt(chords, m.on), m.pitch, root)) continue;
        if (m.pitch - 1 >= lo) m.pitch -= 1;
    }

    // Chromatic passing notes: between two notes a whole tone apart, the
    // first gives up half a beat to the semitone between them. Not in STRICT.
    double chromP = p.keyMode == KEY_STRICT ? 0.0
                    : (p.keyMode == KEY_HARMONIC ? 0.5 : 0.9) * clamp01(p.chromaticism);
    for (size_t i = 0; i < mel.size(); ++i) {
        Mel m = mel[i];
        bool pass = false;
        int between = 0;
        if (i + 1 < mel.size() && !m.restAfter && m.dur >= 1.0 && m.chromDraw < chromP) {
            int diff = mel[i + 1].pitch - m.pitch;
            if (diff == 2 || diff == -2) {
                pass = true;
                between = m.pitch + diff / 2;
            }
        }
        double dur = pass ? m.dur - 0.5 : m.dur;
        Note nt = {m.on, dur, m.pitch, HAND_RIGHT, ROLE_MELODY, pass ? false : m.groupEnd, 0};
        out.push_back(nt);
        if (pass) {
            Note pn = {m.on + dur, 0.5, between, HAND_RIGHT, ROLE_MELODY, false, 0};
            out.push_back(pn);
        }
    }
}

} // namespace lusor
