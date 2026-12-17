// locus - Surf: waves on a shore. The book has no surf patch; this is built
// from Andy Farnell's Designing Sound (MIT Press 2010) patches that a shore is
// made of, re-implemented from the book's Pure Data archive (not copied):
//   - the foam crackle is the drops abstraction of chapter 38 (RAIN/drops,
//     the rain-rain-go-away filler: noise through bp~ 7.7 Hz Q 0.013, the
//     fourth power of what passes a threshold, hip~ 2000), its threshold
//     falling as the foam is fresh and rising as it thins;
//   - the popping bubbles are the bubble factory's bubble (chapter 35,
//     BUBBLES/bubblefactory, ported in water.hpp);
//   - the stones knocking in a shingle backwash are the cpulse of chapter 38
//     (RAIN/cpulse, a parabolic pulse whose level is the square root of its
//     width) through rain1's hip~ 900, ringing short stone modes;
//   - water draining from rocks is chapter 36's waterflow (ported in
//     water.hpp), with bubble-factory drips;
//   - sand drains with the drops filler, dense, under a falling band of hiss.
// The rest keeps its earlier structure, the book's way of shaping noise with
// envelopes as it shapes wind (chapter 41), which no patch does better here:
//
// A shore is one event repeated with variation: a wave. Each wave is a set
// of envelopes over noise, as the book shapes wind, laid out in time:
//   approach  brown noise under 300 Hz swelling as the face steepens
//   crash     the break: noise through a lowpass that opens with the
//             envelope and closes as it decays, over a pink low body; the
//             front travels along the beach while it breaks (a peeling
//             wave), and a plunging break adds the thump of the air pocket
//             it traps (a low mode struck by a parabolic pulse, ch. 38)
//   foam      the drops filler, dense when fresh, thinning into separate
//             pops, with bursting bubbles sprinkled on top
//   backwash  the water drawn back down the beach, by surface:
//             sand      a falling band of hiss
//             pebbles   the drag: a Poisson stream of cpulse knocks through
//                       short stone modes, the rattle of a shingle beach
//             rocks     drainage: the book's running-water source (ch. 36)
//                       gurgling out of the gaps, with drips
// Under the waves a far bed of low pink noise breathes with them: the rest
// of the sea. Wave size drifts slowly, so sets of bigger waves come and go.
#pragma once

#include "engine.hpp"
#include "gens.hpp"

namespace locus {

// Pd's lop~, hip~ and bp~ and two of Farnell's rain generators (Designing
// Sound ch. 38: cpulse, drops), as first ported for Rain. Rain now builds
// its drops otherwise; the shore keeps these.
struct PdRain {
    // lop~: y += k (x - y), k = 2 pi f / sr clipped to 0..1
    struct PdLop {
        float y = 0.f, k = 0.f;
        void set(float sr, float hz) { k = clampf(hz * kTwoPi / sr, 0.f, 1.f); }
        float step(float x) { y += k * (x - y); return y; }
        void reset() { y = 0.f; }
    };
    // hip~ (Pd 0.44 on): a one-pole/one-zero highpass, coef = 1 - 2 pi f / sr,
    // scaled so that the gain at Nyquist is one. Above sr / 2 pi the coefficient
    // clips to zero and it is half the first difference (hip~ 9000 at 48 kHz).
    struct PdHip {
        float last = 0.f, coef = 0.f, norm = 1.f;
        void set(float sr, float hz) {
            coef = clampf(1.f - hz * kTwoPi / sr, 0.f, 1.f);
            norm = 0.5f * (1.f + coef);
        }
        float step(float x) {
            if (coef >= 1.f) return x;
            float n = x + coef * last;
            float y = norm * (n - last);
            last = n;
            return y;
        }
        void reset() { last = 0.f; }
    };
    // bp~: pole radius 1 - w/q, Pd's truncated-series cosine (zero above a
    // quarter of the sample rate) and Pd's gain.
    struct PdBp {
        float c1 = 0.f, c2 = 0.f, g = 0.f, y1 = 0.f, y2 = 0.f;
        static float qcos(float f) {
            if (f < -0.5f * kPi || f > 0.5f * kPi) return 0.f;
            float g = f * f;
            return ((g * g * g * (-1.f / 720.f) + g * g * (1.f / 24.f)) - g * 0.5f) + 1.f;
        }
        void set(float sr, float hz, float q) {
            if (hz < 0.001f) hz = 10.f;
            float w = hz * kTwoPi / sr;
            float o = q < 0.001f ? 1.f : std::min(1.f, w / q);
            float r = 1.f - o;
            c1 = 2.f * qcos(w) * r;
            c2 = -r * r;
            g = 2.f * o * (o + r * w);
        }
        float step(float x) {
            float y = g * x + c1 * y1 + c2 * y2;
            y2 = y1; y1 = y;
            return y;
        }
        void reset() { y1 = y2 = 0.f; }
    };
    // cpulse: vline~ 1 -> 0 over w ms, x = v - 0.5, (1 - 4 x^2) sqrt(w + 0.1)
    struct CPulse {
        float v = 0.f, dec = 0.f, amp = 0.f;
        void fire(float sr, float wms) {
            v = 1.f;
            dec = 1000.f / std::max(1.f, wms * sr);
            amp = std::sqrt(wms + 0.1f);
        }
        bool live() const { return v > 0.f; }
        float step() {
            if (v <= 0.f) return 0.f;
            float x = v - 0.5f;
            float y = (1.f - 4.f * x * x) * amp;
            v -= dec;
            return y;
        }
    };

    // drops f q t a: noise~ -> bp~ f q -> clip~ 0 1 -> what passes t, shifted
    // to zero -> ^4 -> x a
    struct Drops {
        PdBp bp;
        float th = 0.16f, a = 3.f;
        void init(float sr, float f, float q) { bp.set(sr, f, q); bp.reset(); }
        float step(Rng& rng) {
            float x = clampf(bp.step(rng.bi()), 0.f, 1.f);
            x = std::max(x, th) - th;
            x *= x;
            return x * x * a;
        }
    };
};

// Farnell's running-water source and bubble (Designing Sound ch. 35-36:
// waterflow, fig. 36.6, and the bubble factory's bubble, fig. 35.12), as
// first ported for Water. Water now uses van den Doel's bubble model; the
// rocks' drainage and the foam's pops keep these.
struct PdWater {
    typedef PdRain::PdLop PdLop;

    // bilexp: random 8192, the sign from its top bit, the magnitude
    // exp(9 m) / 23000 for m the rest over 4096
    static float bilexp(Rng& rng) {
        int r = rng.below(8192);
        float v = std::exp(9.f * (float)(r % 4096) / 4096.f) / 23000.f;
        return r > 4096 ? v : -v;
    }

    // waterflow rate depth
    struct Flow {
        float timer = 0.f, f = 800.f, target = 800.f, step = 0.f, ph = 0.f;
        int left = 0;
        PdLop env;
        // set per block: metro period ms, depth Hz, the 1600, slew ms
        float period = 6.f, depth = 800.f, spread = 1600.f, slew = 2.689f;
        float lastA = 0.f;
        void init(float sr, Rng& rng) {
            env.set(sr, 10.f); env.reset();
            f = target = depth;
            left = 0; step = 0.f;
            ph = rng.uni();
            // the metro's phase, from a fixed period so that it does not
            // depend on the controls before a reset
            period = 6.f;
            timer = rng.uni() * period;
            lastA = 0.f;
        }
        float tick(float sr, float ms, Rng& rng) {
            timer -= ms;
            if (timer <= 0.f) {
                timer += period;
                target = depth + spread * bilexp(rng);
                left = std::max(1, (int)(slew * 0.001f * sr));
                step = (target - f) / left;
            }
            float prev = f;
            if (left > 0) { f += step; left--; }
            // fexpr~ $x1 - $x1[-1], per sample at the 48 kHz of the reference
            float rise = clampf((f - prev) * sr / 48000.f, 0.f, 1.f);
            float a = env.step(rise) * 0.9f;
            a *= a;
            lastA = a;
            ph += f / sr;
            ph -= std::floor(ph);
            return std::cos(kTwoPi * ph) * a * 0.3f;
        }
    };

    // env4pow: a ramp that jumps to 1 and falls to 0 in `ms`; 1 - e^4 is the
    // pitch curve, e^4 (pour) or e^8 (the factory) the level
    struct Ramp {
        float e = 0.f, dec = 0.f;
        void fire(float sr, float ms) { e = 1.f; dec = ms > 0.f ? 1000.f / (ms * sr) : 1.f; }
        void step() { e = std::max(0.f, e - dec); }
    };

    // the bubble factory's bubble: s the size; 90 s ms, 2000 (1 - e^4) +
    // 100 + 300 (1 - s) Hz, lop~ 12 of e^8, times s + 0.1
    struct Bubble {
        bool on = false;
        Ramp r;
        PdLop lop;
        Spot spot;
        float ph = 0.f, base = 400.f, gain = 0.f;
        float weight() const { return lop.y * gain + r.e; }
        float step(float isr) {
            float e2 = r.e * r.e, e4 = e2 * e2;
            ph += (2000.f * (1.f - e4) + base) * isr;
            ph -= std::floor(ph);
            float a = lop.step(e4 * e4) * gain;
            r.step();
            if (r.e <= 0.f && a < 1e-5f) on = false;
            return std::cos(kTwoPi * ph) * a;
        }
    };
};

struct Surf : Engine {
    const char* name() const override { return "Surf"; }
    const char* family() const override { return "Fluids"; }
    const char* amountLabel() const override { return "swell"; }
    const char* paramLabel(int i) const override {
        static const char* l[4] = {"period", "break", "foam", "undertow"};
        return l[i];
    }
    int variantCount() const override { return 3; }
    const char* variantName(int v) const override {
        static const char* n[3] = {"Sand", "Pebbles", "Rocks"};
        return n[v];
    }
    float trim() const override {
        static const float t[3] = {0.8f, 0.82f, 0.95f};
        return t[variant];
    }

    struct Wave {
        bool on = false;
        float t = 0.f, A = 0.5f;
        float tb = 1.f, ta = 0.1f, td = 2.f, foamLen = 3.f, bwStart = 3.f, bwLen = 3.f, end = 10.f;
        float az0 = 0.f, az1 = 0.f, bright = 1.f, plunge = 0.5f;
        bool broke = false, sloshed = false;
        float sloshAt = 1.f;
        Brown brown;
        Pink pink;
        OnePole ap1, ap2, aph, body1, body2;
        Svf crash;
        Mode thump;
        Parabola kick;
        OnePole flpL, flpR;
        Svf bwL, bwR;
        Mode pebL[4], pebR[4];
        PdWater::Flow flowL, flowR;
        PdRain::Drops foamL, foamR, sandL, sandR;
        PdRain::PdHip fhpL, fhpR, khL, khR;
        PdRain::CPulse knL, knR;
        float dripT = 0.f;
        int rrL = 0, rrR = 0;
        // block envelopes, ramped: approach, crash, foam, backwash
        float e0[4] = {0.f, 0.f, 0.f, 0.f}, e1[4] = {0.f, 0.f, 0.f, 0.f};
        float foamDens = 0.f, bwHz = 3000.f;
        Spot spot;
        Bed bed;
        float weight() const { return A * (e1[0] + e1[1] + e1[2] + e1[3]); }
    };
    typedef PdWater::Bubble Pop;

    enum { kWaves = 6, kPops = 16 };
    Pool<Wave, kWaves> waves;
    Pool<Pop, kPops> pops;
    Pink seaL, seaR;
    OnePole sea1L, sea2L, sea1R, sea2R;
    Bed seaBed;
    Drift sets;
    float seaLevel = 0.f, seaLevel0 = 0.f;

    int variant = 0;
    float swell = 0.5f, period = 0.5f, brk = 0.5f, foam = 0.5f, under = 0.5f;
    float timer = 0.f, setNow = 0.5f;
    float isr = 1.f / 48000.f, nk = 1.f;

    void reset(Context& ctx, int var) override {
        variant = var;
        float sr = ctx.sr;
        Rng& rng = *ctx.rng;
        isr = 1.f / sr;
        nk = std::sqrt(sr / 48000.f);
        waves.clear();
        pops.clear();
        for (int i = 0; i < kWaves; i++) { clearWave(waves.v[i]); waves.v[i].brown.setSampleRate(sr); }
        for (int i = 0; i < kPops; i++) { pops.v[i].on = false; pops.v[i].lop.set(sr, 12.f); pops.v[i].lop.reset(); pops.v[i].spot.reset(); pops.v[i].ph = 0.f; pops.v[i].r.e = 0.f; }
        seaL = Pink(); seaR = Pink();
        sea1L.setFreq(sr, 900.f); sea2L.setFreq(sr, 900.f);
        sea1R.setFreq(sr, 900.f); sea2R.setFreq(sr, 900.f);
        sea1L.reset(); sea2L.reset(); sea1R.reset(); sea2R.reset();
        seaBed.reset();
        sets.set(sr / kBlock, 6.f);
        sets.reset(0.5f);
        seaLevel = seaLevel0 = 0.f;
        timer = rng.range(0.05f, 0.5f);
    }

    static void clearWave(Wave& w) {
        w.on = false;
        w.brown.reset(); w.pink = Pink();
        w.ap1.reset(); w.ap2.reset(); w.aph.reset(); w.body1.reset(); w.body2.reset();
        w.crash.reset(); w.thump.reset(); w.kick = Parabola();
        w.fhpL.reset(); w.fhpR.reset(); w.flpL.reset(); w.flpR.reset();
        w.khL.reset(); w.khR.reset(); w.knL = PdRain::CPulse(); w.knR = PdRain::CPulse();
        w.bwL.reset(); w.bwR.reset();
        for (int k = 0; k < 4; k++) { w.pebL[k].reset(); w.pebR[k].reset(); }
        for (int k = 0; k < 4; k++) { w.e0[k] = w.e1[k] = 0.f; }
        w.spot.reset(); w.bed.reset();
    }

    void spawn(Context& ctx) {
        float sr = ctx.sr;
        Rng& rng = *ctx.rng;
        Wave* w = waves.grab(ctx.cap(kWaves));
        clearWave(*w);
        w->on = true;
        w->t = 0.f;
        // the set swell scales this wave around the knob
        float A = swell * (0.55f + 0.9f * setNow) * rng.range(0.75f, 1.15f);
        A = clampf(A, 0.03f, 1.3f);
        w->A = A;
        w->tb = (0.6f + 1.4f * A) * rng.range(0.8f, 1.2f);
        // break: 0 a slow spilling break, 1 a plunging one
        w->plunge = clampf(brk + rng.range(-0.15f, 0.15f), 0.f, 1.f);
        w->ta = expmap(w->plunge, 0.9f, 0.04f);
        w->td = (1.2f + 3.f * A) * (variant == 0 ? 1.3f : 1.f);
        w->foamLen = (1.f + 5.f * foam) * (0.6f + 0.6f * A);
        w->bwStart = w->tb + w->ta + (0.8f + 1.5f * A) * rng.range(0.8f, 1.2f);
        w->bwLen = (0.8f + 4.f * under) * (0.6f + 0.6f * A) * rng.range(0.8f, 1.2f);
        w->end = std::max(w->tb + w->ta + std::max(w->td * 2.f, w->foamLen), w->bwStart + w->bwLen) + 0.3f;
        float c = rng.range(-0.55f, 0.55f);
        float dir = rng.chance(0.5f) ? 1.f : -1.f;
        float run = 0.3f + 0.5f * A;
        w->az0 = clampf(c - 0.5f * run * dir, -1.f, 1.f);
        w->az1 = clampf(c + 0.5f * run * dir, -1.f, 1.f);
        static const float br[3] = {0.7f, 1.f, 1.25f};
        w->bright = br[variant] * (0.6f + 0.5f * std::min(1.f, A));
        w->broke = false;
        w->sloshed = variant != 2;
        w->sloshAt = rng.range(0.35f, 0.7f);
        w->ap1.setFreq(sr, 250.f); w->ap2.setFreq(sr, 250.f); w->aph.setFreq(sr, 1800.f);
        w->body1.setFreq(sr, 700.f); w->body2.setFreq(sr, 700.f);
        float tf = variant == 2 ? rng.range(42.f, 65.f) : rng.range(60.f, 90.f);
        w->thump.set(sr, tf, variant == 2 ? 0.45f : 0.3f, 1.f);
        w->fhpL.set(sr, 2000.f); w->fhpR.set(sr, 2000.f);
        w->foamL.init(sr, 7.7f, 0.013f); w->foamR.init(sr, 7.7f, 0.013f);
        w->sandL.init(sr, 7.7f, 0.013f); w->sandR.init(sr, 7.7f, 0.013f);
        w->sandL.th = w->sandR.th = 0.01f;
        w->khL.set(sr, 900.f); w->khR.set(sr, 900.f);
        w->flpL.setFreq(sr, 9000.f); w->flpR.setFreq(sr, 9000.f);
        // shingle: stones ring briefly, a few kHz
        for (int k = 0; k < 4; k++) {
            static const float hz[4] = {2300.f, 3400.f, 4700.f, 6600.f};
            w->pebL[k].set(sr, hz[k] * rng.range(0.85f, 1.15f), 0.006f + 0.004f * k, 1.f);
            w->pebR[k].set(sr, hz[k] * rng.range(0.85f, 1.15f), 0.006f + 0.004f * k, 1.f);
        }
        w->flowL.depth = rng.range(500.f, 800.f); w->flowR.depth = rng.range(500.f, 800.f);
        w->flowL.spread = w->flowR.spread = 2200.f;
        w->flowL.period = w->flowR.period = 8.f;
        w->flowL.slew = w->flowR.slew = 1.5f;
        w->flowL.init(sr, rng); w->flowR.init(sr, rng);
        w->dripT = 0.f;
        float fac = 1.f + 0.3f * (1.f - std::min(1.f, A));
        w->spot.update(*ctx.space, w->az0, fac, true);
        w->bed.update(*ctx.space, fac, 0.8f);
    }

    void control(Context& ctx, const Controls& c) override {
        swell = c.amount;
        period = c.p[0];
        brk = c.p[1];
        foam = c.p[2];
        under = c.p[3];
        Space& sp = *ctx.space;
        Rng& rng = *ctx.rng;
        float sr = ctx.sr;
        setNow = sets.tick(sr / kBlock, rng, 25.f);
        float sum = 0.f;
        for (int i = 0; i < kWaves; i++) {
            Wave& w = waves.v[i];
            if (!w.on) continue;
            float t = w.t;
            float A = w.A;
            float level = std::pow(std::min(1.f, A), 0.6f);
            // approach: swells as the face steepens, gone soon after the break
            float eA = 0.f;
            if (t < w.tb) { float x = t / w.tb; eA = x * x * x; }
            else eA = std::exp(-(t - w.tb) / 0.15f);
            // crash: attack ta from the break, then decay over td
            float eC = 0.f, tc = t - w.tb;
            if (tc > 0.f) {
                if (tc < w.ta) { float x = tc / w.ta; eC = x * x; }
                else { float x = (tc - w.ta) / w.td; eC = std::exp(-1.2f * x) * (1.f - std::min(1.f, 0.5f * x)); }
            }
            // foam: from just after the break, thinning over foamLen
            float eF = 0.f, tf = tc - 0.5f * w.ta;
            if (tf > 0.f) {
                float x = tf / w.foamLen;
                eF = x < 1.f ? std::min(1.f, tf / 0.2f) * (1.f - x) : 0.f;
            }
            // backwash: in over 0.4 s, out over its length
            float eB = 0.f, tw = t - w.bwStart;
            if (tw > 0.f && tw < w.bwLen) {
                float x = tw / w.bwLen;
                eB = std::min(1.f, tw / 0.4f) * (1.f - x) * (1.f - x * x);
            }
            float e[4] = {eA * 0.35f, eC, eF, eB};
            for (int k = 0; k < 4; k++) { w.e0[k] = w.e1[k]; w.e1[k] = e[k] * level; }
            // the drops filler's threshold: low (dense) while the foam is fresh
            w.foamDens = clampf(0.2f - 0.19f * eF, 0.01f, 0.2f);
            // the lowpass opens with the crash, more for a plunging break
            float fc = (500.f + 9000.f * eC * (0.4f + 0.6f * w.plunge)) * w.bright;
            w.crash.set(sr, fc, 0.6f);
            w.bwHz = (1200.f + 3500.f * eB) * (variant == 0 ? 1.f : 0.8f);
            w.bwL.set(sr, w.bwHz, 0.7f);
            w.bwR.set(sr, w.bwHz * 1.07f, 0.7f);
            // the front runs along the beach while it breaks
            float k = clampf(tc / (w.ta + 0.6f * w.td), 0.f, 1.f);
            w.spot.update(sp, lerpf(w.az0, w.az1, k), 1.f + 0.3f * (1.f - std::min(1.f, A)));
            sum += eC * level + 0.5f * eB * level;
        }
        seaLevel0 = seaLevel;
        seaLevel = (0.08f + 0.3f * swell) * (0.6f + 0.6f * std::min(1.f, sum));
        seaBed.update(sp, 2.f, 1.f);
    }

    // each stone knock rings at its own pitch: the oldest mode is retuned
    static void knock(float sr, Rng& rng, Mode& m, PdRain::CPulse& p) {
        m.reset();
        m.set(sr, expmap(rng.uni(), 1500.f, 8000.f), rng.range(0.002f, 0.008f), 1.f);
        // cpraingen's width: random(12) / 100 + base ms
        p.fire(sr, rng.below(12) / 100.f + 0.1f);
    }

    void firePop(Context& ctx, float az) {
        Rng& rng = *ctx.rng;
        Pop* p = pops.grab(ctx.cap(kPops));
        p->on = true;
        // a small bubble from the factory: size s, 90 s ms, base 100 + 300 (1 - s)
        float sz = rng.range(0.05f, 0.35f);
        p->r.fire(ctx.sr, 90.f * sz);
        p->base = 100.f + 300.f * (1.f - sz);
        p->gain = (sz + 0.1f) * rng.range(0.5f, 1.f);
        p->spot.reset();
        p->spot.update(*ctx.space, clampf(az + rng.range(-0.4f, 0.4f), -1.f, 1.f), rng.range(0.7f, 1.3f), true);
    }

    void process(Context& ctx, Bus& bus) override {
        float sr = ctx.sr;
        Rng& rng = *ctx.rng;
        float dt = isr;
        float gPeb = 2.5f, gFoam = 1.2f, gBw = 1.3f * nk, gCrash = 1.f;
        for (int n = 0; n < kBlock; n++) {
            timer -= dt;
            if (timer <= 0.f) {
                float per = expmap(period, 3.f, 18.f);
                timer = per * rng.range(0.7f, 1.3f);
                if (swell > 0.001f) spawn(ctx);
            }
            float x = (n + 1) * (1.f / kBlock);
            for (int i = 0; i < kWaves; i++) {
                Wave& w = waves.v[i];
                if (!w.on) continue;
                float e[4];
                for (int k = 0; k < 4; k++) e[k] = w.e0[k] + (w.e1[k] - w.e0[k]) * x;
                float mono = 0.f, wl = 0.f, wr = 0.f;
                if (e[0] > 1e-5f) {
                    // the face rising, and the hiss of its lip feathering just before it goes
                    mono += w.ap2.lp(w.ap1.lp(w.brown.step(rng.bi()))) * e[0] * 1.5f;
                    mono += w.aph.hp(rng.bi()) * e[0] * e[0] * 1.2f * w.bright;
                }
                if (!w.broke && w.t >= w.tb) {
                    w.broke = true;
                    // the air pocket: a plunging break thumps, a spilling one barely
                    float kk = w.plunge * w.plunge * (variant == 2 ? 0.7f : (variant == 0 ? 0.4f : 0.7f));
                    w.kick.fire(sr, 0.012f, kk * std::min(1.f, w.A));
                    if (w.A > 0.25f) bus.event[n] = 1;
                }
                if (!w.sloshed && w.t >= w.tb + w.sloshAt) {
                    // rocks: the water thrown up falls back
                    w.sloshed = true;
                    w.kick.fire(sr, 0.02f, 0.3f * std::min(1.f, w.A));
                }
                if (e[1] > 1e-5f) {
                    float white = rng.bi();
                    float hi = w.crash.lp(white);
                    float lo = w.body2.lp(w.body1.lp(w.pink.step(rng.bi()))) * 2.5f;
                    float cr = (hi * (1.4f + 0.8f * w.plunge) + lo * 0.5f) * e[1] * gCrash;
                    mono += cr * 0.75f;
                    wl += cr * 0.3f; wr += cr * 0.3f;
                }
                mono += w.thump.step(w.kick.step()) * 0.5f;
                if (e[2] > 1e-5f) {
                    // the foam mask: only the spikes over the threshold pass,
                    // rescaled so a sparse fizz is as loud as a dense one
                    // the drops filler; its level held as the threshold moves
                    w.foamL.th = w.foamR.th = w.foamDens;
                    float s = e[2] * gFoam * foam * 2.f * 40.f * std::exp(9.f * w.foamDens);
                    wl += w.flpL.lp(w.fhpL.step(w.foamL.step(rng))) * s;
                    wr += w.flpR.lp(w.fhpR.step(w.foamR.step(rng))) * s;
                    if (rng.uni() < 12.f * e[2] * foam * dt) firePop(ctx, 0.5f * (w.az0 + w.az1));
                }
                if (e[3] > 1e-5f) {
                    float u = e[3] * (0.3f + 1.4f * under);
                    if (variant == 0) {
                        // the falling hiss, and the drain's crackle
                        wl += w.bwL.bp(rng.bi()) * u * gBw * 0.6f + w.sandL.step(rng) * u * 50.f;
                        wr += w.bwR.bp(rng.bi()) * u * gBw * 0.6f + w.sandR.step(rng) * u * 50.f;
                    } else if (variant == 1) {
                        // a Poisson stream of stone knocks, densest mid-drag
                        float rate = (400.f + 3000.f * under) * e[3] / std::max(0.05f, std::min(1.f, w.A));
                        float p = rate * dt;
                        if (rng.uni() < p) { knock(sr, rng, w.pebL[w.rrL], w.knL); w.rrL = (w.rrL + 1) & 3; }
                        if (rng.uni() < p) { knock(sr, rng, w.pebR[w.rrR], w.knR); w.rrR = (w.rrR + 1) & 3; }
                        float il = w.khL.step(w.knL.step()) * 0.8f, ir = w.khR.step(w.knR.step()) * 0.8f;
                        float yl = 0.f, yr = 0.f;
                        for (int k = 0; k < 4; k++) { yl += w.pebL[k].step(il); yr += w.pebR[k].step(ir); }
                        float hiss = 0.25f * gBw;
                        wl += yl * u * gPeb + w.bwL.bp(rng.bi()) * u * hiss;
                        wr += yr * u * gPeb + w.bwR.bp(rng.bi()) * u * hiss;
                    } else {
                        wl += w.flowL.tick(sr, 1000.f * dt, rng) * u * 9.f;
                        wr += w.flowR.tick(sr, 1000.f * dt, rng) * u * 9.f;
                        w.dripT -= dt;
                        if (w.dripT <= 0.f) {
                            w.dripT = rng.expo(1.f / (2.f + 12.f * e[3]));
                            if (e[3] > 0.02f) firePop(ctx, rng.range(-0.8f, 0.8f));
                        }
                    }
                }
                w.spot.put(softLimit(mono, 1.3f), bus, n);
                w.bed.put(softLimit(wl, 1.2f), softLimit(wr, 1.2f), bus, n);
                w.t += dt;
                if (w.t > w.end && !w.kick.live()) w.on = false;
            }
            for (int i = 0; i < kPops; i++) {
                Pop& p = pops.v[i];
                if (!p.on) continue;
                p.spot.put(p.step(dt) * 0.6f, bus, n);
            }
            float sl = seaLevel0 + (seaLevel - seaLevel0) * x;
            float a = sea2L.lp(sea1L.lp(seaL.step(rng.bi()))) * 0.75f * sl;
            float b = sea2R.lp(sea1R.lp(seaR.step(rng.bi()))) * 0.75f * sl;
            seaBed.put(a, b, bus, n);
        }
    }
};

} // namespace locus
