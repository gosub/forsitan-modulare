// locus - Birds, song from breakpoint tables (Farnell ch. 51; CLM).
//
// Farnell treats birdsong as an AM/FM syrinx: a sinusoidal source whose
// frequency and amplitude the bird steers, a pulse gate for trills, a
// resonance for the trachea. He also says where the difficulty is: not the
// source but the control data, "the huge amount of control data needed to
// run it", and proposes breakpoint parameter lists. That is what this engine
// is: one song model, and the species are data (src/locus/birds_data.hpp,
// written by tools/locus/gen_birds.py).
//
// A note is a sum of up to eight partials under a frequency envelope and an
// amplitude envelope, with optional random line segments on the frequency
// (jitter) and on the level (roughness), FM, a pulse gate whose own
// envelope repeats each period, and one resonance for the tract. Where a
// species comes from Bill Schottstaedt's animals.scm (house sparrow,
// long-eared owl, barn owl, common gull) the envelopes are his, taken from
// sonograms; the others (robin, blackbird, cuckoo, collared dove, scops owl)
// are written from published descriptions of the songs.
//
// A phrase is a sequence of notes; a bout is a run of phrases with the
// species' gaps, then a rest. Per individual: a direction and a depth, a
// size (pitch and tempo, Size), a repertoire (Diversity). Per song: a
// stretch, per note a small pitch wobble, the next phrase by a Markov rule
// (repeat it, or another by weight). Response is countersinging: when a bird
// ends a phrase another may answer within a second. Mix draws its birds from
// a pool in the order Diversity adds species (garden birds first, then the
// gull and the owls).
#pragma once

#include "engine.hpp"
#include "gens.hpp"
#include "birds_data.hpp"

namespace locus {

// A sine table read with linear interpolation, phase 0..1.
struct BirdsSine {
    static const int N = 2048;
    static const float* table() {
        static float t[N + 1];
        static bool done = false;
        if (!done) {
            for (int i = 0; i <= N; i++) t[i] = std::sin(kTwoPi * i / N);
            done = true;
        }
        return t;
    }
    static float at(const float* t, float ph) {
        float x = ph * N;
        int i = (int)x;
        float f = x - (float)i;
        i &= N - 1;
        return t[i] + (t[i + 1] - t[i]) * f;
    }
};

// One note playing: the breakpoint synthesis.
struct BirdsVoice {
    const birdsdata::Note* n = nullptr;
    bool on = false;
    float t = 0.f, dt = 0.f;
    int iF = 0, iA = 0, iP = 0, iPF = 0;
    float ph[birdsdata::kMaxPartials];
    float fmPh = 0.f, pulsePh = 0.f, pulseRate = 0.f;
    float jA = 0.f, jB = 0.f, jPh = 0.f; // jitter segment
    float rA = 0.f, rB = 0.f, rPh = 0.f; // roughness segment
    float pitch = 1.f, level = 1.f;
    float w[birdsdata::kMaxPartials];    // weights, zeroed above Nyquist
    Svf tract;

    void reset() { on = false; tract.reset(); }

    static float env(const birdsdata::Env& e, float x, int& i) {
        using namespace birdsdata;
        if (e.n == 0) return 1.f;
        const float* X = kX + e.at;
        const float* Y = kY + e.at;
        while (i < e.n - 2 && x > X[i + 1]) i++;
        float d = X[i + 1] - X[i];
        float f = d > 0.f ? clampf((x - X[i]) / d, 0.f, 1.f) : 1.f;
        return Y[i] + (Y[i + 1] - Y[i]) * f;
    }

    void start(float sr, Rng& rng, const birdsdata::Note& note, float p, float lv, float stretch) {
        n = &note;
        on = true;
        t = 0.f;
        dt = 1.f / std::max(1.f, note.dur * stretch * sr);
        iF = iA = iP = iPF = 0;
        for (int k = 0; k < birdsdata::kMaxPartials; k++) ph[k] = 0.f;
        fmPh = 0.f;
        pulsePh = 0.f;
        // a pulse rate in the audio band is timbre and follows the pitch
        pulseRate = note.pulseRate > 100.f ? note.pulseRate * p : note.pulseRate / stretch;
        jA = rng.bi(); jB = rng.bi(); jPh = 0.f;
        rA = rng.bi(); rB = rng.bi(); rPh = 0.f;
        pitch = p;
        level = lv * note.gain;
        // the highest frequency the note reaches, for the Nyquist guard
        float fmax = 0.f;
        for (int k = 0; k < note.freq.n; k++) fmax = std::max(fmax, std::fabs(birdsdata::kY[note.freq.at + k]));
        float top = std::fabs(note.fOff) + std::fabs(note.fScale) * (note.freq.n ? fmax : 0.f) + note.jitterHz +
                    note.fmHz + std::fabs(note.pulseFreqScale);
        for (int k = 0; k < birdsdata::kMaxPartials; k++)
            w[k] = (k < note.np && note.mult[k] * top * p < 0.45f * sr) ? note.weight[k] : 0.f;
        if (note.tractMix > 0.f) {
            tract.reset();
            tract.set(sr, note.tractHz * std::sqrt(p), note.tractQ);
        }
    }

    float weight() const { return on ? level * (1.f - t) : 0.f; }

    float tick(float sr, const float* sine, Rng& rng) {
        if (!on) return 0.f;
        const birdsdata::Note& N = *n;
        float isr = 1.f / sr;
        float f = N.fOff + (N.freq.n ? N.fScale * env(N.freq, t, iF) : 0.f);
        float gate = 1.f;
        if (pulseRate > 0.f) {
            float x = pulsePh / N.pulseDuty;
            if (x < 1.f) {
                if (N.pulse.n) gate = env(N.pulse, x, iP);
                if (N.pulseFreq.n) f += N.pulseFreqScale * env(N.pulseFreq, x, iPF);
            } else {
                gate = 0.f;
            }
            pulsePh += pulseRate * isr;
            if (pulsePh >= 1.f) { pulsePh -= 1.f; iP = iPF = 0; }
        }
        f *= pitch;
        if (N.jitterHz > 0.f) {
            jPh += N.jitterRate * isr;
            if (jPh >= 1.f) { jPh -= (float)(int)jPh; jA = jB; jB = rng.bi(); }
            f += N.jitterHz * pitch * (jA + (jB - jA) * jPh);
        }
        if (N.fmHz > 0.f) {
            f += N.fmHz * pitch * BirdsSine::at(sine, fmPh);
            fmPh += (N.fmRatio * f + N.fmRate) * isr;
            fmPh -= (float)(int)fmPh;
            if (fmPh < 0.f) fmPh += 1.f;
        }
        float y = 0.f;
        float inc = std::max(0.f, f) * isr;
        for (int k = 0; k < N.np; k++) {
            y += w[k] * BirdsSine::at(sine, ph[k]);
            ph[k] += N.mult[k] * inc;
            ph[k] -= (float)(int)ph[k];
        }
        float a = env(N.amp, t, iA) * gate * level;
        if (N.rough > 0.f) {
            rPh += N.roughRate * isr;
            if (rPh >= 1.f) { rPh -= (float)(int)rPh; rA = rB; rB = rng.bi(); }
            a *= 1.f - N.rough + N.rough * std::fabs(rA + (rB - rA) * rPh);
        }
        y *= a;
        if (N.tractMix > 0.f) y = (1.f - N.tractMix) * y + N.tractMix * tract.bpNorm(y);
        t += dt;
        if (t >= 1.f) on = false;
        return y;
    }
};

// One animal: a place, a size, a phrase being sung and the note in it.
struct BirdsSinger {
    BirdsVoice voice;
    Spot spot;
    int species = 0;
    float az = 0.f, dist = 1.f, level = 1.f;
    float size = 0.f;          // -1..1, fixed at birth
    float pick = 0.f;          // 0..1, fixed at birth: which species in a mix
    float thin = 0.f;          // 0..1, fixed at birth: sings if under its species' density
    int repOffset = 0;         // where its repertoire starts in the species' phrases
    // the phrase
    bool singing = false, pendingEvent = false;
    int phrase = 0, step = 0;
    float pt = 0.f, stretch = 1.f, pitch = 1.f;
    // the bout
    bool resting = true;
    int boutLeft = 0;
    float timer = 0.f;

    void reset() {
        voice.reset(); spot.reset();
        singing = false; pendingEvent = false; resting = true; boutLeft = 0; timer = 0.f;
        phrase = step = 0; pt = 0.f;
    }
    void begin(int ph, float st, float p) {
        singing = true;
        phrase = ph; step = 0; pt = 0.f;
        stretch = st; pitch = p;
    }
    // One sample; returns the dry voice. Sets `ended` when the phrase is over.
    float tick(float sr, const float* sine, Rng& rng, bool& ended) {
        using namespace birdsdata;
        if (singing) {
            const Phrase& P = kPhrases[phrase];
            while (step < P.n && pt >= kSteps[P.at + step].t * stretch) {
                const Step& S = kSteps[P.at + step];
                const Species& sp = kSpecies[species];
                float p = pitch * S.pitch * (1.f + sp.wobble * rng.bi());
                voice.start(sr, rng, kNotes[S.note], p, S.level, stretch);
                step++;
            }
            pt += 1.f / sr;
            if (step >= P.n && !voice.on) { singing = false; ended = true; }
        }
        return voice.tick(sr, sine, rng);
    }
};

struct Birds : Engine {
    const char* name() const override { return "Birds"; }
    const char* family() const override { return "Animals"; }
    const char* amountLabel() const override { return "count"; }
    const char* paramLabel(int i) const override {
        static const char* l[4] = {"activity", "diversity", "size", "response"};
        return l[i];
    }
    static const int kVariants = birdsdata::kBirdCount + 1;
    int variantCount() const override { return kVariants; }
    const char* variantName(int v) const override {
        return v < birdsdata::kBirdCount ? birdsdata::kSpecies[v].name : "Mix";
    }
    float trim() const override {
        static const float t[kVariants] = {0.61f, 0.44f, 1.13f, 0.63f, 0.73f, 1.07f, 0.83f, 2.5f, 1.88f, 0.56f};
        return t[variant];
    }

    static const int kMax = 24;
    BirdsSinger bird[kMax];
    const float* sine = BirdsSine::table();
    int variant = 0;
    int count = 6;
    int mixN = 5;
    float restMul = 1.f, boutMul = 1.f, diversity = 0.5f, sizeSpread = 0.5f, response = 0.5f;

    bool mix() const { return variant == birdsdata::kBirdCount; }
    int speciesOf(const BirdsSinger& b) const {
        return mix() ? birdsdata::kMix[std::min(mixN - 1, (int)(b.pick * mixN))] : variant;
    }
    // the size as pitch (bigger = lower) and tempo (bigger = slower)
    float pitchOf(const BirdsSinger& b) const { return std::pow(2.f, -b.size * sizeSpread / 12.f); }
    float tempoOf(const BirdsSinger& b) const { return std::pow(2.f, b.size * sizeSpread / 24.f); }
    int repertoire(const birdsdata::Species& sp) const {
        if (mix()) return sp.phraseN;
        return 1 + (int)(diversity * (sp.phraseN - 1) + 0.5f);
    }
    float repeatOf(const birdsdata::Species& sp) const {
        if (mix()) return sp.repeat;
        if (diversity < 0.5f) return lerpf(1.f, sp.repeat, diversity * 2.f);
        return lerpf(sp.repeat, sp.repeat * 0.3f, (diversity - 0.5f) * 2.f);
    }

    void reset(Context& ctx, int var) override {
        variant = var;
        Rng& rng = *ctx.rng;
        for (int i = 0; i < kMax; i++) {
            BirdsSinger& b = bird[i];
            b.reset();
            b.az = rng.bi();
            b.dist = rng.range(0.5f, 2.2f);
            b.level = rng.range(0.6f, 1.f);
            b.size = rng.bi();
            b.pick = rng.uni();
            b.thin = i == 0 ? 0.f : rng.uni();
            b.repOffset = rng.below(64);
            b.species = speciesOf(b);
            // the scene starts mid-morning: about half the birds are in a
            // bout and sing within their gap, the rest come in later
            // the first sings at once, so a low Count is never a silence
            if (i == 0 || rng.chance(0.5f)) {
                b.resting = false;
                b.boutLeft = 1 + rng.below(4);
                b.timer = i == 0 ? rng.range(0.2f, 1.f) : rng.range(0.f, 2.5f);
            } else {
                b.timer = rng.range(1.f, 12.f);
            }
            b.phrase = birdsdata::kSpecies[b.species].phraseAt + (b.repOffset % birdsdata::kSpecies[b.species].phraseN);
        }
    }

    void control(Context& ctx, const Controls& c) override {
        using namespace birdsdata;
        int cap = ctx.cap(kMax);
        count = std::min(cap, 1 + (int)(c.amount * c.amount * (kMax - 1) + 0.5f));
        // activity: the rests between bouts from 4x to a quarter, bouts
        // from half to twice as long
        restMul = expmap(c.p[0], 4.f, 0.25f);
        boutMul = expmap(c.p[0], 0.5f, 2.f);
        diversity = c.p[1];
        mixN = 1 + (int)(diversity * 8.f + 0.5f);
        // size: +-(6 st * size^2) of pitch, half that in tempo
        sizeSpread = 6.f * c.p[2] * c.p[2];
        response = c.p[3];
        Space& sp = *ctx.space;
        float dt = kBlock / ctx.sr;
        Rng& rng = *ctx.rng;
        for (int i = 0; i < kMax; i++) {
            BirdsSinger& b = bird[i];
            // one dropped by Count finishes its phrase, then falls silent
            if (i >= count && !b.singing && !b.voice.on) continue;
            b.spot.update(sp, b.az, b.dist);
            if (b.singing || i >= count) continue;
            b.species = speciesOf(b);
            // a few cuckoos, a crowd of sparrows
            if (b.thin >= kSpecies[b.species].density) { b.resting = true; continue; }
            b.timer -= dt;
            if (b.timer > 0.f) continue;
            const Species& S = kSpecies[b.species];
            if (b.resting) {
                b.resting = false;
                float n = rng.range((float)S.boutMin, (float)S.boutMax + 1.f) * boutMul;
                b.boutLeft = std::max(1, (int)n);
            }
            // the next phrase: the same again, or another of its repertoire
            int rep = repertoire(S);
            int cur = b.phrase - S.phraseAt;
            if (cur < 0 || cur >= S.phraseN) cur = b.repOffset % S.phraseN;
            if (rep > 1 && !rng.chance(repeatOf(S))) {
                float total = 0.f;
                for (int k = 0; k < rep; k++) {
                    int ph = (b.repOffset + k) % S.phraseN;
                    if (ph != cur) total += kPhrases[S.phraseAt + ph].weight;
                }
                float u = rng.uni() * total;
                for (int k = 0; k < rep; k++) {
                    int ph = (b.repOffset + k) % S.phraseN;
                    if (ph == cur) continue;
                    u -= kPhrases[S.phraseAt + ph].weight;
                    if (u <= 0.f) { cur = ph; break; }
                }
            } else if (rep == 1) {
                cur = b.repOffset % S.phraseN;
            }
            float st = tempoOf(b) * (1.f + S.stretch * rng.bi());
            b.begin(S.phraseAt + cur, st, pitchOf(b));
            b.pendingEvent = true;
        }
    }

    void afterPhrase(Context& ctx, int i) {
        using namespace birdsdata;
        Rng& rng = *ctx.rng;
        BirdsSinger& b = bird[i];
        const Species& S = kSpecies[b.species];
        b.boutLeft--;
        if (b.boutLeft > 0) {
            b.timer = rng.range(S.gapMin, S.gapMax) * tempoOf(b);
        } else {
            b.resting = true;
            b.timer = rng.expo(S.rest * restMul);
        }
        // countersinging: another bird, of the same kind if one is near,
        // answers within a second
        if (count > 1 && rng.chance(response * 0.7f)) {
            int j = -1;
            for (int k = 0; k < 4; k++) {
                int c = rng.below(count);
                if (c == i || bird[c].singing) continue;
                j = c;
                if (bird[c].species == b.species) break;
            }
            if (j >= 0) {
                BirdsSinger& o = bird[j];
                float d = rng.range(0.3f, 1.2f);
                if (o.resting || o.timer > d) {
                    if (o.resting) { o.resting = false; o.boutLeft = 1 + rng.below(3); }
                    o.timer = d;
                }
            }
        }
    }

    void process(Context& ctx, Bus& bus) override {
        float sr = ctx.sr;
        Rng& rng = *ctx.rng;
        for (int i = 0; i < kMax; i++) {
            BirdsSinger& b = bird[i];
            if (b.pendingEvent) { bus.event[0] = 1; b.pendingEvent = false; }
            if (!b.singing && !b.voice.on) continue;
            float lv = b.level * birdsdata::kSpecies[b.species].level;
            for (int n = 0; n < kBlock; n++) {
                bool ended = false;
                float y = b.tick(sr, sine, rng, ended);
                b.spot.put(y * lv, bus, n);
                if (ended) afterPhrase(ctx, i);
            }
        }
    }
};

} // namespace locus
