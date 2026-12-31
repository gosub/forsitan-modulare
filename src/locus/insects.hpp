// locus - Insects, populations of insects: Farnell's insect patches, one per
// animal, with the population on top.
//
// Each animal is a port of the signal flow of one of Andy Farnell's Pure
// Data patches for Designing Sound (MIT Press 2010, chapter 50 and the
// insects collection that comes with it); the patch named is the one each
// part follows. Pd's own objects are reproduced where the sound depends on
// them: lop~ and hip~ with Pd's coefficient laws (a lop~ above about 7.6 kHz
// at 48 kHz passes everything, as in Pd), bp~ as PdBp, cos~/osc~ as a
// 2048-point table read with interpolation.
//   field cricket  Gryllus campestris, from published figures of its song and
//                  not from the book's cricket1.pd, whose chirp is eleven
//                  pulses at 118 Hz: 2 to 4 chirps a second, each of four
//                  syllables (a closing of the wings) at about 30 Hz, a
//                  syllable 21 ms long with 16 ms between, on a carrier near
//                  4.7 kHz. The first syllables are softer, the pitch sinks a
//                  little through each. From the patch, the carrier's second
//                  harmonic at 0.3 and the level 0.1
//   tree cricket   "cricket japanese" from insectsall.pd: an osc~ at
//                  3 kHz frequency-modulated by 300 Hz at 120 Hz, under
//                  ((1 + cos 3.6 Hz) / 2)^4, switched by a random gate (the
//                  sign of noise through two lop~ 0.1), * 0.05
//   grasshopper    a meadow grasshopper, from a recording of its song and
//                  not from the collection's rattler, a narrow noise that
//                  hardly stopped: a phrase of some fourteen strokes of the
//                  legs on the wings, eight a second, that starts soft,
//                  grows and stops dead, then some seconds of silence. A
//                  stroke is a run of teeth, 320 a second, louder and
//                  louder, and two last snaps; the sound is wide, 6 to 18
//                  kHz
//   cicada         cicada3.pd, the book's figure 50.10: noise through two
//                  hip~ 5000 (and two lop~ 8000, which pass everything at
//                  this rate), bp~ 7500 and 5500 Q40 summed, ring-modulated
//                  by osc~ 500, pulsed by 1 / (1 + (W cos F)^2), hip~ 4000,
//                  * 0.7; the call type (F, W) is drawn every 5 s from the
//                  patch's three: (30, 3), (8, 6), (0.5, 128)
// The knobs map onto the patches' own numbers: Temp scales the call rates
// (2.7 Hz, 3.6 Hz, a phrase in 5 s and its strokes, F) as crickets chirp faster when warm
// (Dolbear's law) and drifts pitch half a percent a degree; Pitch scales the
// carriers and the filter centres; Pulse the syllables of a chirp (2 to 6), the
// envelope power (4), the strokes of a phrase (6 to 22) or W.
//
// What is ours, the population: each animal's call cycle is the patch's
// slowest oscillator, coupled to the others' (Kuramoto, through the mean
// field: Sync takes the field from every animal on its own clock to one);
// each rests now and then and comes back (a fade of 20 ms in and out); each
// has its own small spread of rate and pitch and its place.
#pragma once

#include "engine.hpp"
#include "gens.hpp"

namespace locus {

struct Insects : Engine {
    const char* name() const override { return "Insects"; }
    const char* family() const override { return "Animals"; }
    const char* amountLabel() const override { return "count"; }
    const char* paramLabel(int i) const override {
        static const char* l[4] = {"temp", "sync", "pitch", "pulse"};
        return l[i];
    }
    int variantCount() const override { return 4; }
    const char* variantName(int v) const override {
        static const char* n[4] = {"Field cricket", "Tree cricket", "Grasshopper", "Cicada"};
        return n[v];
    }
    float trim() const override {
        static const float t[4] = {3.7f, 6.85f, 18.5f, 11.9f};
        return t[variant];
    }
    enum { FIELD, TREE, GRASS, CICADA };

    // Pd's lop~: k = 2 pi f / sr, clipped to 0..1
    struct Lop {
        float y = 0.f, k = 0.f;
        void set(float sr, float hz) { k = clampf(hz * kTwoPi / sr, 0.f, 1.f); }
        float step(float x) { y += k * (x - y); return y; }
        void reset() { y = 0.f; }
    };
    // Pd's hip~ (0.44 on): coef = 1 - 2 pi f / sr, output scaled by (1 + coef) / 2
    struct Hip {
        float last = 0.f, coef = 0.f, norm = 1.f;
        void set(float sr, float hz) { coef = clampf(1.f - hz * kTwoPi / sr, 0.f, 1.f); norm = 0.5f * (1.f + coef); }
        float step(float x) { float n = x + coef * last; float y = norm * (n - last); last = n; return y; }
        void reset() { last = 0.f; }
    };
    // cos(2 pi x), Pd's way: a table read with linear interpolation
    enum { kCos = 2048 };
    static const float* cosTable() {
        static float t[kCos + 1];
        static bool done = false;
        if (!done) {
            for (int i = 0; i <= kCos; i++) t[i] = std::cos(kTwoPi * i / kCos);
            done = true;
        }
        return t;
    }
    static float cosT(const float* t, float x) {
        x -= std::floor(x);
        float f = x * kCos;
        int i = (int)f;
        f -= (float)i;
        i &= kCos - 1;
        return t[i] + (t[i + 1] - t[i]) * f;
    }

    enum { kMax = 24 };
    struct Animal {
        float theta = 0.f;      // the call oscillator's phase, 0..1
        float omega = 1.f;      // own rate, relative
        float car = 0.f, vib = 0.f, ring = 0.f, slow = 0.f;
        float pitchMul = 1.f;
        float az = 0.f, dist = 1.f, level = 1.f;
        bool resting = false;
        float restTimer = 0.f;
        float fade = 0.f;       // 0..1, the rest fade
        // the tree cricket's random gate: noise, two lop~ 0.1, its sign
        Lop g1, g2;
        bool gate = false;
        // the cicada's call type and its metro
        float callF = 30.f, callW = 3.f, callTimer = 0.f;
        Hip h1, h2, h3;
        PdBp b1, b2;
        // the grasshopper: its phrase, in strokes, and its next silence
        bool singing = false;
        float stroke = 0.f, gap = 1.f, tooth = 1.f;
        int strokes = 14, toothN = 0;
        Svf wingLo, wingHi;
        Spot spot;
    };
    Animal an[kMax];
    const float* cs = cosTable();
    int count = 4;
    int variant = FIELD;
    float temp = 0.5f, sync = 0.3f, pitch = 0.5f, shape = 0.5f;
    float rateMul = 1.f, pitchMulT = 1.f, kuramoto = 0.f;
    float meanC = 0.f, meanS = 0.f;
    float sr = 48000.f;
    bool callEvent = false;

    // the call oscillator's rate at 25 C: the patch's slowest
    float baseRate() const {
        switch (variant) {
        case FIELD: return 2.7f;    // chirps a second
        case TREE: return 3.6f;     // japanese: osc~ 3.6
        case GRASS: return 0.2f;    // phrases a second
        default: return 1.f;        // cicada3: F, scaled per animal
        }
    }

    void setFilters(Animal& a) {
        float m = a.pitchMul * pitchMulT;
        if (variant == GRASS) {
            a.wingLo.set(sr, std::min(9000.f * m, 0.42f * sr), 1.4f);
            a.wingHi.set(sr, std::min(15000.f * m, 0.42f * sr), 1.8f);
        } else if (variant == CICADA) {
            a.b1.set(sr, 7500.f * m, 40.f);
            a.b2.set(sr, 5500.f * m, 40.f);
        }
    }

    void reset(Context& ctx, int var) override {
        variant = var;
        sr = ctx.sr;
        Rng& rng = *ctx.rng;
        for (int i = 0; i < kMax; i++) {
            Animal& a = an[i];
            a.theta = rng.uni();
            a.omega = rng.range(0.9f, 1.1f);
            a.car = a.vib = a.ring = 0.f;
            a.slow = rng.uni();
            a.pitchMul = rng.range(0.95f, 1.05f);
            a.az = rng.bi();
            a.dist = rng.range(0.5f, 2.f);
            a.level = rng.range(0.5f, 1.f);
            a.resting = false;
            a.restTimer = rng.expo(40.f);
            a.fade = 0.f;
            a.g1.reset(); a.g2.reset();
            a.g1.set(sr / kBlock, 0.1f); a.g2.set(sr / kBlock, 0.1f);
            // the gate starts open for the first, at random for the rest
            float g0 = (i == 0 || rng.chance(0.5f)) ? 1.f : -1.f;
            a.g1.y = a.g2.y = g0 * 0.01f;
            a.gate = g0 > 0.f;
            a.callTimer = rng.range(0.f, 5.f);
            int k = rng.below(3);
            static const float F[3] = {30.f, 8.f, 0.5f}, W[3] = {3.f, 6.f, 128.f};
            a.callF = F[k]; a.callW = W[k];
            a.h1.reset(); a.h2.reset(); a.h3.reset();
            a.h1.set(sr, 5000.f); a.h2.set(sr, 5000.f); a.h3.set(sr, 4000.f);
            a.b1.reset(); a.b2.reset();
            a.singing = false; a.stroke = 0.f; a.gap = 1.f; a.tooth = 1.f; a.toothN = 0;
            a.wingLo.reset(); a.wingHi.reset();
            // the first grasshopper does not keep anyone waiting
            if (var == GRASS && i == 0) a.theta = 0.95f;
            a.spot.reset();
        }
        callEvent = false;
        pitchMulT = 1.f;
        for (int i = 0; i < kMax; i++) setFilters(an[i]);
    }

    void control(Context& ctx, const Controls& c) override {
        int cap = ctx.cap(kMax);
        count = std::min(cap, 1 + (int)(c.amount * c.amount * (kMax - 1) + 0.5f));
        temp = c.p[0];
        sync = c.p[1];
        float newPitch = c.p[2];
        shape = c.p[3];
        // temperature 10..40 C, 25 C (the patches' own rates) at the centre;
        // the call rate scales as (T - 5) / 20, so a quarter at 10 C; pitch
        // drifts up half a percent a degree
        float tC = 10.f + 30.f * temp;
        rateMul = (tC - 5.f) / 20.f;
        float pm = (1.f + 0.005f * (tC - 25.f)) * expmap(newPitch, 0.7f, 1.4f);
        bool retune = std::fabs(pm - pitchMulT) > 1e-5f;
        pitchMulT = pm;
        pitch = newPitch;
        // coupling strength. The animals' rates spread by +-10%, so a big
        // field locks at about 0.13: the middle stays under it, with
        // neighbours falling in and out, and the lock comes near 0.6
        kuramoto = 1.2f * sync * sync * sync * sync;
        Space& sp = *ctx.space;
        float dt = kBlock / ctx.sr;
        Rng& rng = *ctx.rng;
        // the mean field of the call phases
        float sc = 0.f, ss = 0.f;
        int awake = 0;
        for (int i = 0; i < count; i++) {
            if (an[i].resting) continue;
            sc += std::cos(kTwoPi * an[i].theta);
            ss += std::sin(kTwoPi * an[i].theta);
            awake++;
        }
        if (awake) { meanC = sc / awake; meanS = ss / awake; } else { meanC = meanS = 0.f; }
        for (int i = 0; i < count; i++) {
            Animal& a = an[i];
            a.spot.update(sp, a.az, a.dist);
            if (retune) setFilters(a);
            // some rest now and then and come back; nobody calls forever
            a.restTimer -= dt;
            if (a.restTimer <= 0.f) {
                a.resting = !a.resting;
                a.restTimer = a.resting ? rng.expo(6.f) : rng.expo(40.f);
            }
            if (variant == TREE) {
                // the patch's gate: clip(1e9 * lop(lop(noise))), its sign
                float g = a.g2.step(a.g1.step(rng.bi()));
                a.gate = g > 0.f;
            }
            if (variant == CICADA) {
                // metro 5000 -> random 3 -> the three call types
                a.callTimer -= dt;
                if (a.callTimer <= 0.f) {
                    static const float F[3] = {30.f, 8.f, 0.5f}, W[3] = {3.f, 6.f, 128.f};
                    int k = rng.below(3);
                    a.callF = F[k]; a.callW = W[k];
                    a.callTimer += 5.f;
                    if (!a.resting) callEvent = true;
                }
            }
        }
    }

    void process(Context& ctx, Bus& bus) override {
        Rng& rng = *ctx.rng;
        const float* t = cs;
        if (callEvent) { bus.event[0] = 1; callEvent = false; }
        float base = baseRate() * rateMul;
        float isr = 1.f / sr;
        // fade for rests and gates in the continuous calls: 20 ms
        float fk = 1.f - std::exp(-1.f / ((variant == TREE ? 0.002f : 0.02f) * sr));
        // Pulse: the patches' own shape numbers, the patch's value at 0.5
        int syllables = 2 + (int)(shape * 4.f + 0.5f);   // 4 at the centre
        // a syllable and its pause as a share of the chirp cycle: 30 a second
        const float sylK = 30.f / 2.7f;
        int power = 2 + (int)(shape * 4.f + 0.5f);       // 4 at the centre
        int strokes = 6 + (int)(shape * 16.f + 0.5f);    // 14 at the centre
        float wMul = std::pow(2.f, 2.f * shape - 1.f);
        for (int i = 0; i < kMax; i++) {
            Animal& a = an[i];
            bool present = i < count;
            if (variant == GRASS) {
                // finishes its phrase, then rests
            } else if (variant == FIELD) {
                if ((a.resting || !present) && a.theta < 0.02f) continue; // finishes its chirp, then rests
            } else {
                bool on = present && !a.resting && (variant != TREE || a.gate);
                if (!on && a.fade == 0.f) {
                    // silent: the call oscillator runs on for the coupling
                    if (present) {
                        float r = variant == CICADA ? a.callF * rateMul : base;
                        a.theta += r * a.omega * kBlock * isr;
                        a.theta -= (float)(int)a.theta;
                    }
                    continue;
                }
            }
            float rate = variant == CICADA ? a.callF * rateMul : base;
            float w = rate * a.omega;
            // Kuramoto, through the mean field: dtheta = w + K R sin(psi - theta)
            float th = kTwoPi * a.theta;
            float pull = kuramoto * rate * (meanS * std::cos(th) - meanC * std::sin(th));
            float inc = std::max(0.f, w + pull) * isr;
            float pm = a.pitchMul * pitchMulT;
            float lv = a.level;
            switch (variant) {
            case FIELD: {
                float carInc = 4700.f * pm * isr;
                for (int n = 0; n < kBlock; n++) {
                    a.theta += inc;
                    if (a.theta >= 1.f) {
                        a.theta -= 1.f;
                        if (!a.resting && present) bus.event[n] = 1;
                    }
                    float p = a.theta * sylK;
                    int k = (int)p;
                    float x = (p - (float)k) * (37.f / 21.f);
                    a.car += carInc * (1.02f - 0.04f * std::min(x, 1.f));
                    a.car -= (float)(int)a.car;
                    if (k >= syllables || x >= 1.f) continue;
                    float env = 4.f * x * (1.f - x) * std::min(1.f, 0.5f + 0.25f * k);
                    float c = cosT(t, a.car);
                    float car = c + 0.3f * (2.f * c * c - 1.f);     // cos + 0.3 cos(2x)
                    a.spot.put(env * car * 0.1f * lv, bus, n);
                }
                break;
            }
            case TREE: {
                bool on = present && !a.resting && a.gate;
                float vibInc = 120.f * isr;
                for (int n = 0; n < kBlock; n++) {
                    a.theta += inc;
                    if (a.theta >= 1.f) a.theta -= 1.f;
                    float target = on ? 1.f : 0.f;
                    if (on && a.fade == 0.f) bus.event[n] = 1;
                    a.fade += fk * (target - a.fade);
                    if (!on && a.fade < 1e-4f) a.fade = 0.f;
                    a.vib += vibInc; a.vib -= (float)(int)a.vib;
                    float f = (3000.f + 300.f * cosT(t, a.vib)) * pm;
                    a.car += f * isr; a.car -= (float)(int)a.car;
                    float e = (1.f + cosT(t, a.theta)) * 0.5f;
                    float am = e;
                    for (int k = 1; k < power; k++) am *= e;
                    a.spot.put(cosT(t, a.car) * am * 0.05f * a.fade * lv, bus, n);
                }
                break;
            }
            case GRASS: {
                bool on = present && !a.resting;
                float strokeInc = 8.3f * rateMul * a.omega * isr;
                for (int n = 0; n < kBlock; n++) {
                    // the silences are never the same, unless they sing in step
                    a.theta += inc * a.gap;
                    if (a.theta >= 1.f) {
                        a.theta -= 1.f;
                        a.gap = 1.f + (1.f - std::min(1.f, kuramoto * 2.f)) * rng.range(-0.45f, 0.45f);
                        if (on && !a.singing) {
                            a.singing = true; a.stroke = 0.f; a.toothN = -1;
                            a.strokes = std::max(4, strokes + rng.below(5) - 2);
                            bus.event[n] = 1;
                        }
                    }
                    if (!a.singing) continue;
                    a.stroke += strokeInc;
                    int k = (int)a.stroke;
                    if (k >= a.strokes) { a.singing = false; continue; }
                    float p = a.stroke - (float)k, env = 0.f;
                    if (p < 0.4f) {
                        // the run of teeth: each a short scrape of its own
                        float q = p * (320.f / 8.3f);
                        int tn = k * 64 + (int)q;
                        if (tn != a.toothN) { a.toothN = tn; a.tooth = rng.range(0.4f, 1.f); }
                        float u = p / 0.4f;
                        env = a.tooth * (0.12f + 0.9f * u * u) * std::exp(-3.f * (q - (float)(int)q));
                    } else if (p > 0.43f && p < 0.475f) {
                        float x = (p - 0.43f) / 0.045f; env = 2.4f * x * (1.f - x);
                    } else if (p > 0.55f && p < 0.575f) {
                        float x = (p - 0.55f) / 0.025f; env = 2.f * x * (1.f - x);
                    }
                    // the phrase grows over its first half
                    float grow = std::min(1.f, (a.stroke + 1.f) / (0.5f * a.strokes));
                    env = (env + 0.03f) * grow * grow;
                    float x = rng.bi() * env;
                    float y = a.h2.step(a.h1.step(a.wingLo.bpNorm(x) + 0.45f * a.wingHi.bpNorm(x)));
                    a.spot.put(y * 0.2f * lv, bus, n);
                }
                break;
            }
            default: {
                bool on = present && !a.resting;
                float ringInc = 500.f * pm * isr;
                float W = a.callW * wMul;
                for (int n = 0; n < kBlock; n++) {
                    a.theta += inc;
                    if (a.theta >= 1.f) a.theta -= 1.f;
                    if (on && a.fade == 0.f) bus.event[n] = 1;
                    a.fade += fk * ((on ? 1.f : 0.f) - a.fade);
                    if (!on && a.fade < 1e-4f) a.fade = 0.f;
                    float x = a.h2.step(a.h1.step(rng.bi()));      // lop~ 8000 x2: unity here
                    float bands = (a.b1.step(x) + a.b2.step(x)) * cosT(t, a.ring);
                    a.ring += ringInc; a.ring -= (float)(int)a.ring;
                    float c = W * cosT(t, a.theta);
                    float y = a.h3.step(bands / (1.f + c * c));
                    a.spot.put(y * 0.7f * a.fade * lv, bus, n);
                }
                break;
            }
            }
        }
    }
};

} // namespace locus
