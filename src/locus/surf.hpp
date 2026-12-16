// locus - Surf: waves on a shore, after Farnell's methods for wind (ch. 41)
// and rain and water (ch. 36, 38).
//
// A shore is one event repeated with variation: a wave. Each wave is a set
// of envelopes over noise, as the book shapes wind, laid out in time:
//   approach  brown noise under 300 Hz swelling as the face steepens
//   crash     the break: noise through a lowpass that opens with the
//             envelope and closes as it decays, over a pink low body; the
//             front travels along the beach while it breaks (a peeling
//             wave), and a plunging break adds the thump of the air pocket
//             it traps (a low mode struck by a parabolic pulse, ch. 38)
//   foam      the book's thresholded-noise mask (the leaves of ch. 41): only
//             the noise spikes above a threshold pass, so as the foam thins
//             the hiss breaks into separate pops, highpassed, with a few
//             bursting bubbles (ch. 35) sprinkled on top
//   backwash  the water drawn back down the beach, by surface:
//             sand      a falling band of hiss
//             pebbles   the drag: a Poisson stream of impulses through
//                       short stone modes, the rattle of a shingle beach
//             rocks     drainage: the book's running-water source (ch. 36)
//                       gurgling out of the gaps, with drips
// Under the waves a far bed of low pink noise breathes with them: the rest
// of the sea. Wave size drifts slowly, so sets of bigger waves come and go.
#pragma once

#include "engine.hpp"
#include "gens.hpp"

namespace locus {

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
        static const float t[3] = {0.95f, 1.15f, 1.f};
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
        OnePole fhpL, fhpR, flpL, flpR;
        Svf bwL, bwR;
        Mode pebL[4], pebR[4];
        WaterFlow flowL, flowR;
        float dripT = 0.f;
        int rrL = 0, rrR = 0;
        // block envelopes, ramped: approach, crash, foam, backwash
        float e0[4] = {0.f, 0.f, 0.f, 0.f}, e1[4] = {0.f, 0.f, 0.f, 0.f};
        float foamDens = 0.f, bwHz = 3000.f;
        Spot spot;
        Bed bed;
        float weight() const { return A * (e1[0] + e1[1] + e1[2] + e1[3]); }
    };
    struct Pop {
        bool on = false;
        Bubble b;
        Spot spot;
        float weight() const { return b.weight(); }
    };

    static const int kWaves = 6, kPops = 16;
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
        for (int i = 0; i < kPops; i++) { pops.v[i].b = Bubble(); pops.v[i].spot.reset(); }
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
        w->fhpL.setFreq(sr, 2500.f); w->fhpR.setFreq(sr, 2500.f);
        w->flpL.setFreq(sr, 9000.f); w->flpR.setFreq(sr, 9000.f);
        // shingle: stones ring briefly, a few kHz
        for (int k = 0; k < 4; k++) {
            static const float hz[4] = {2300.f, 3400.f, 4700.f, 6600.f};
            w->pebL[k].set(sr, hz[k] * rng.range(0.85f, 1.15f), 0.006f + 0.004f * k, 1.f);
            w->pebR[k].set(sr, hz[k] * rng.range(0.85f, 1.15f), 0.006f + 0.004f * k, 1.f);
        }
        w->flowL.init(sr, rng); w->flowR.init(sr, rng);
        w->flowL.depth = rng.range(500.f, 800.f); w->flowR.depth = rng.range(500.f, 800.f);
        w->flowL.spread = w->flowR.spread = 2200.f;
        w->flowL.period = w->flowR.period = 0.008f;
        w->flowL.slew = w->flowR.slew = 0.0015f;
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
            w.foamDens = 0.015f + 0.35f * eF;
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
    static void knock(float sr, Rng& rng, Mode& m) {
        m.reset();
        m.set(sr, expmap(rng.uni(), 1500.f, 8000.f), rng.range(0.002f, 0.008f), 1.f);
    }

    void firePop(Context& ctx, float az) {
        Rng& rng = *ctx.rng;
        Pop* p = pops.grab(ctx.cap(kPops));
        p->on = true;
        p->b.fire(ctx.sr, rng.range(0.05f, 0.35f), rng.range(0.2f, 0.6f), rng.range(1.5f, 3.f));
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
                    float th = 1.f - w.foamDens;
                    float a = rng.bi(), b = rng.bi();
                    float fa = std::fabs(a) > th ? (a - (a > 0.f ? th : -th)) / w.foamDens : 0.f;
                    float fb = std::fabs(b) > th ? (b - (b > 0.f ? th : -th)) / w.foamDens : 0.f;
                    float s = e[2] * gFoam * foam * 2.f * std::sqrt(std::sqrt(0.365f / w.foamDens));
                    wl += w.flpL.lp(w.fhpL.hp(fa)) * s;
                    wr += w.flpR.lp(w.fhpR.hp(fb)) * s;
                    if (rng.uni() < 12.f * e[2] * foam * dt) firePop(ctx, 0.5f * (w.az0 + w.az1));
                }
                if (e[3] > 1e-5f) {
                    float u = e[3] * (0.3f + 1.4f * under);
                    if (variant == 0) {
                        wl += w.bwL.bp(rng.bi()) * u * gBw;
                        wr += w.bwR.bp(rng.bi()) * u * gBw;
                    } else if (variant == 1) {
                        // a Poisson stream of stone knocks, densest mid-drag
                        float rate = (400.f + 3000.f * under) * e[3] / std::max(0.05f, std::min(1.f, w.A));
                        float p = rate * dt;
                        float il = 0.f, ir = 0.f;
                        if (rng.uni() < p) { il = rng.bi(); il *= std::fabs(il); knock(sr, rng, w.pebL[w.rrL]); w.rrL = (w.rrL + 1) & 3; }
                        if (rng.uni() < p) { ir = rng.bi(); ir *= std::fabs(ir); knock(sr, rng, w.pebR[w.rrR]); w.rrR = (w.rrR + 1) & 3; }
                        float yl = 0.f, yr = 0.f;
                        for (int k = 0; k < 4; k++) { yl += w.pebL[k].step(il); yr += w.pebR[k].step(ir); }
                        float hiss = 0.25f * gBw;
                        wl += yl * u * gPeb + w.bwL.bp(rng.bi()) * u * hiss;
                        wr += yr * u * gPeb + w.bwR.bp(rng.bi()) * u * hiss;
                    } else {
                        wl += w.flowL.tick(sr, rng) * u * 9.f;
                        wr += w.flowR.tick(sr, rng) * u * 9.f;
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
                float y = p.b.tick(sr);
                if (!p.b.on) p.on = false;
                p.spot.put(y * 0.25f, bus, n);
            }
            float sl = seaLevel0 + (seaLevel - seaLevel0) * x;
            float a = sea2L.lp(sea1L.lp(seaL.step(rng.bi()))) * 0.75f * sl;
            float b = sea2R.lp(sea1R.lp(seaR.step(rng.bi()))) * 0.75f * sl;
            seaBed.put(a, b, bus, n);
        }
    }
};

} // namespace locus
