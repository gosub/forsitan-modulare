// locus - Surf: waves on a shore, after an analysis of field recordings of
// surf, a pebble beach and rocks (Wikimedia Commons), and for Sand of
// "Atlantic waves at sandy beach" by Panamatom (Freesound, CC0), all used for
// measurement only, read as spectrograms one wave at a time, A-weighted and
// in the ear's critical bands, so the balance is the one that is heard. On
// sand the crash sits in 800 Hz to 3 kHz, with 3 to 8 kHz some 6 dB under it
// and above 8 kHz some 15; the wash after it, 10 to 14 dB below the crash,
// is darker still: a hiss centred near 1 kHz.
//
// What the recordings show:
//   - a breaking wave is noise, not bubbles. Physically it is bubbles, but
//     millions of them: no single one is heard, and the spectrogram shows no
//     pitched streak at all, only a dense fine-grained noise with tiny clicks
//     across the whole band. (An earlier version voiced the loudest bubbles
//     and sounded like a bath.)
//   - each wave is a hill: the roar rises in under a second, stays full for
//     one to three as the white water runs up the beach, and falls to a
//     wash 10 dB down that lasts seconds more. The highs, the spray and the fizz,
//     come a moment after the lows and outlast them.
//   - on pebbles (seven recordings, Freesound, CC0) the crash is short and
//     sharp, and after a second of near silence comes a second hill, two to
//     four seconds long: the stones dragged down the beach. It is low,
//     500 Hz to 3 kHz, a dense clatter, not a rattle at a few kHz. The
//     recorders lay near the stones, which makes it nearly as loud as the
//     crash; here it is some 8 dB under, as from standing on the shore.
//   - on rocks (seven more) the wave climbs and slaps, the spray falls back
//     over a second or two, and the water never stops running off the rocks, some
//     10 dB under the slap.
//
// So a wave, laid out in time:
//   approach  a low swell rising as the face steepens
//   roar      two layers of noise under one hill: the body, low and mid,
//             brighter at the peak, and the hiss above it, in gouts (the
//             water does not pour evenly); a plunging break adds the thump
//             of the air pocket it traps
//   fizz      spray falling and bubbles bursting, a moment behind the roar
//             and longer: dense tiny clicks on sand, elsewhere mostly a hiss
//   backwash  the water drawn back, well under the roar, by beach:
//             Sand     a falling hiss in gouts and a fine crackle
//             Pebbles  the stones dragged down in the draining water: a
//                      crowd of knocks, each at the pitch of its stone
//             Rocks    a long run-off in gouts, with gurgles and drips; the
//                      water thrown up falls back first
// Under the waves a far bed of noise breathes with them: the rest of the
// sea. Wave size drifts slowly, so sets of bigger waves come and go.
#pragma once

#include "engine.hpp"
#include "gens.hpp"
#include "liquid.hpp"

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
        static const float t[3] = {1.2f, 1.3f, 1.1f};
        return t[variant];
    }
    enum { SAND, PEBBLES, ROCKS };
    enum { kStones = 5 };
    // the backwash against the crash, by beach: heard from where the whole
    // wave is heard, standing on the shore, not from among the stones
    static float drawLevel(int v) {
        static const float g[3] = {1.f, 0.4f, 0.6f};
        return g[v];
    }

    // clicks at a rate: impulses of uneven size, a crowd of small events,
    // shaped afterwards by the filters of whoever owns it
    static float dust(Rng& rng, float rate, float dt) {
        if (rng.uni() >= rate * dt) return 0.f;
        return rng.bi() * std::exp(0.9f * rng.gauss());
    }

    // a drip on the rocks: a burst of noise, panned
    struct Tick {
        bool on = false;
        int wave = 0;
        NoiseBurst burst;
        float pl = 0.7f, pr = 0.7f;
        int life = 0;
        float w = 0.f;
        float weight() const { return w * life; }
    };

    // one channel of a wave's noise layers
    struct Side {
        Pink pink;
        OnePole b1, b2;         // the body's lowpass
        Svf hiss;               // the hiss above it
        OnePole fh1, fh2, fl;   // the fizz: highpass twice, lowpass once
        Svf bw;                 // the backwash band
        OnePole rh1, rh2, rl;   // the rattle
        Svf peb[kStones];       // pebbles: stones of five sizes
        OnePole air;            // the distance to the backwash: dulls it
        Walk clat;              // the drag's unevenness, slower
        Walk gout;              // the roar's unevenness
        Walk bgout;             // the backwash's
        void reset() {
            pink = Pink();
            b1.reset(); b2.reset(); hiss.reset();
            fh1.reset(); fh2.reset(); fl.reset();
            bw.reset(); rh1.reset(); rh2.reset(); rl.reset();
            for (Svf& f : peb) f.reset();
            air.reset();
            gout.x = 0.f; bgout.x = 0.f; clat.x = 0.f;
        }
    };

    struct Wave {
        bool on = false;
        float t = 0.f, A = 0.5f;
        float tb = 1.f, ta = 0.8f, hold = 1.f, tauR = 0.8f, tail = 3.f, bwStart = 3.f, bwLen = 3.f, end = 10.f;
        float az0 = 0.f, az1 = 0.f, az = 0.f, plunge = 0.5f;
        bool broke = false, sloshed = false;
        float sloshAt = 1.f;
        float bodyHz = 900.f;
        Brown brown;
        OnePole ap1, ap2;
        Side s[2];
        Mode thump;
        Parabola kick;
        float dripT = 0.f;
        // block envelopes, ramped: approach, roar, fizz, backwash
        float e0[4] = {0.f, 0.f, 0.f, 0.f}, e1[4] = {0.f, 0.f, 0.f, 0.f};
        float pan0[2] = {0.7f, 0.7f}, pan1[2] = {0.7f, 0.7f};
        float acc = 0.f, accL = 0.f, accR = 0.f;
        Spot spot;
        Bed bed;
        float weight() const { return A * (e1[0] + e1[1] + e1[2] + e1[3]); }
    };

    enum { kWaves = 6, kBub = 48, kTicks = 32 };
    Pool<Wave, kWaves> waves;
    Pool<VdBubble, kBub> bubs;
    Pool<Tick, kTicks> ticks;
    Pink seaL, seaR;
    OnePole seaH1L, seaH1R, sea1L, sea2L, sea1R, sea2R;
    Bed seaBed;
    Drift sets;
    float seaLevel = 0.f, seaLevel0 = 0.f;

    int variant = 0;
    float swell = 0.5f, period = 0.5f, brk = 0.5f, foam = 0.5f, under = 0.5f;
    float timer = 0.f, setNow = 0.5f, trickleT = 0.f;
    float sr = 48000.f, isr = 1.f / 48000.f;

    void reset(Context& ctx, int var) override {
        variant = var;
        sr = ctx.sr;
        isr = 1.f / sr;
        Rng& rng = *ctx.rng;
        waves.clear();
        bubs.clear();
        ticks.clear();
        for (int i = 0; i < kWaves; i++) { clearWave(waves.v[i]); waves.v[i].brown.setSampleRate(sr); }
        seaL = Pink(); seaR = Pink();
        seaH1L.setFreq(sr, 250.f); seaH1R.setFreq(sr, 250.f);
        sea1L.setFreq(sr, 6000.f); sea2L.setFreq(sr, 12000.f);
        sea1R.setFreq(sr, 6000.f); sea2R.setFreq(sr, 12000.f);
        seaH1L.reset(); seaH1R.reset();
        sea1L.reset(); sea2L.reset(); sea1R.reset(); sea2R.reset();
        seaBed.reset();
        sets.set(sr / kBlock, 6.f);
        sets.reset(0.5f);
        seaLevel = seaLevel0 = 0.f;
        timer = rng.range(0.05f, 0.5f);
        trickleT = 0.f;
    }

    static void clearWave(Wave& w) {
        w.on = false;
        w.brown.reset();
        w.ap1.reset(); w.ap2.reset();
        w.s[0].reset(); w.s[1].reset();
        w.thump.reset(); w.kick = Parabola();
        w.dripT = 0.f;
        for (int k = 0; k < 4; k++) { w.e0[k] = w.e1[k] = 0.f; }
        w.acc = w.accL = w.accR = 0.f;
        w.spot.reset(); w.bed.reset();
    }

    void spawn(Context& ctx) {
        Rng& rng = *ctx.rng;
        Wave* w = waves.grab(ctx.cap(kWaves));
        int wi = (int)(w - waves.v);
        // whatever of the old wave still rings goes with it
        for (int i = 0; i < kBub; i++) if (bubs.v[i].on && bubs.v[i].src == wi) bubs.v[i].on = false;
        for (int i = 0; i < kTicks; i++) if (ticks.v[i].on && ticks.v[i].wave == wi) ticks.v[i].on = false;
        clearWave(*w);
        w->on = true;
        w->t = 0.f;
        // the set swell scales this wave around the knob
        float A = swell * (0.55f + 0.9f * setNow) * rng.range(0.75f, 1.15f);
        A = clampf(A, 0.03f, 1.3f);
        w->A = A;
        float Ac = std::min(1.f, A);
        w->tb = (0.6f + 1.2f * Ac) * rng.range(0.8f, 1.2f);
        // break: 0 a slow spilling break, 1 a plunging one. The roar rises
        // over a second and more as a spilling wave peels along the beach,
        // in a little over half a second when it plunges
        w->plunge = clampf(brk + rng.range(-0.15f, 0.15f), 0.f, 1.f);
        w->ta = expmap(w->plunge, 1.6f, 0.6f) * (0.8f + 0.4f * Ac) * rng.range(0.85f, 1.15f);
        w->tauR = (0.3f + 0.4f * Ac) * (variant == SAND ? 1.2f : 1.f) * rng.range(0.85f, 1.15f);
        w->hold = (0.4f + 1.4f * Ac) * rng.range(0.7f, 1.3f);
        w->tail = (2.f + 5.f * foam) * (0.6f + 0.6f * Ac);
        w->bwStart = w->tb + w->ta + w->hold + w->tauR * rng.range(1.2f, 2.f);
        w->bwLen = (1.5f + 4.f * under) * (0.6f + 0.6f * Ac) * rng.range(0.8f, 1.2f);
        if (variant == PEBBLES) {
            // short and sharp, then the drag after a breath
            w->ta = expmap(w->plunge, 0.9f, 0.35f) * (0.8f + 0.4f * Ac) * rng.range(0.85f, 1.15f);
            w->hold = (0.4f + 0.7f * Ac) * rng.range(0.7f, 1.3f);
            w->tauR = 0.3f;
            w->bwStart = w->tb + w->ta + w->hold + rng.range(0.4f, 1.f);
            w->bwLen = (2.8f + 4.f * under) * (0.7f + 0.5f * Ac) * rng.range(0.8f, 1.2f);
        } else if (variant == ROCKS) {
            // up the face of the rock and down; the run-off starts at once
            // and lasts
            w->ta = expmap(w->plunge, 1.4f, 0.35f) * rng.range(0.85f, 1.15f);
            w->hold = (0.25f + 0.6f * Ac) * rng.range(0.7f, 1.3f);
            w->tauR = 0.7f * rng.range(0.85f, 1.15f);
            w->bwStart = w->tb + w->ta;
            w->bwLen = (5.f + 8.f * under) * rng.range(0.8f, 1.2f);
        }
        w->end = std::max(w->tb + w->ta + w->hold + 4.f * w->tail, w->bwStart + w->bwLen) + 0.3f;
        float c = rng.range(-0.55f, 0.55f);
        float dir = rng.chance(0.5f) ? 1.f : -1.f;
        float run = 0.3f + 0.5f * Ac;
        w->az0 = clampf(c - 0.5f * run * dir, -1.f, 1.f);
        w->az1 = clampf(c + 0.5f * run * dir, -1.f, 1.f);
        w->az = w->az0;
        w->broke = false;
        w->sloshed = variant != ROCKS;
        w->sloshAt = rng.range(0.3f, 0.6f);
        w->ap1.setFreq(sr, 250.f); w->ap2.setFreq(sr, 250.f);
        // a bigger wave is lower: more water moving
        w->bodyHz = rng.range(800.f, 1200.f) / std::sqrt(0.5f + A);
        for (int k = 0; k < 2; k++) {
            Side& s = w->s[k];
            float sp = k ? 1.07f : 1.f;
            s.b1.setFreq(sr, w->bodyHz * sp); s.b2.setFreq(sr, w->bodyHz * sp);
            s.hiss.set(sr, 2800.f * sp, 0.4f);
            s.fh1.setFreq(sr, 1800.f); s.fh2.setFreq(sr, 1800.f); s.fl.setFreq(sr, 4500.f);
            s.rh1.setFreq(sr, 2200.f); s.rh2.setFreq(sr, 2200.f); s.rl.setFreq(sr, variant == SAND ? 5000.f : 13000.f);
            s.bw.set(sr, (variant == PEBBLES ? 1100.f : variant == ROCKS ? 1200.f : 2500.f) * sp, variant == ROCKS ? 0.4f : 0.6f);
            if (variant != SAND) s.fl.setFreq(sr, 6000.f); // the spray, sharper than on sand
            if (variant == PEBBLES) {
                // the stones of this stretch of beach, fist to thumb: under
                // the water they knock low and die within milliseconds
                float f0 = rng.range(420.f, 600.f) * sp;
                for (int m = 0; m < kStones; m++) s.peb[m].set(sr, f0 * std::pow(1.5f, (float)m) * rng.range(0.92f, 1.08f), 2.5f);
            }
            s.gout.tau = 0.06f; s.bgout.tau = variant == ROCKS ? 0.15f : 0.04f;
            s.clat.tau = 0.2f;
            s.air.setFreq(sr, 3000.f);
        }
        float tf = variant == ROCKS ? rng.range(42.f, 65.f) : rng.range(60.f, 90.f);
        w->thump.set(sr, tf, variant == ROCKS ? 0.45f : 0.3f, 1.f);
        float fac = 1.f + 0.3f * (1.f - Ac);
        w->spot.update(*ctx.space, w->az0, fac, true);
        w->bed.update(*ctx.space, fac, 0.8f);
        panOf(w->az0, w->pan1);
        w->pan0[0] = w->pan1[0]; w->pan0[1] = w->pan1[1];
    }

    // a partial pan of the wave's stereo layers: never fully to one side,
    // the roar is wide
    static void panOf(float az, float* g) {
        float th = (0.6f * clampf(az, -1.f, 1.f) + 1.f) * 0.25f * kPi;
        g[0] = std::cos(th) * 1.41f; g[1] = std::sin(th) * 1.41f;
    }

    // the hill: up over ta, evenly in decibels from -26 dB as the
    // recordings rise, held a while (sagging 2 dB) as the white water runs
    // up the beach, down with tau to a tail that fades over `tail`;
    // tailLvl is where the fall levels out, relative
    static float hill(float t, float ta, float hold, float tau, float tail, float tailLvl) {
        if (t <= 0.f) return 0.f;
        if (t < ta) {
            float u = 1.f - t / ta;
            return std::exp(-3.f * u) - 0.05f * u;
        }
        if (t < ta + hold) return 1.f - 0.2f * (t - ta) / hold;
        float d = t - ta - hold;
        return 0.8f * ((1.f - tailLvl) * std::exp(-d / tau) + tailLvl * std::exp(-d / tail));
    }

    void control(Context& ctx, const Controls& c) override {
        swell = c.amount;
        period = c.p[0];
        brk = c.p[1];
        foam = c.p[2];
        under = c.p[3];
        Space& sp = *ctx.space;
        Rng& rng = *ctx.rng;
        setNow = sets.tick(sr / kBlock, rng, 25.f);
        float sum = 0.f;
        for (int i = 0; i < kWaves; i++) {
            Wave& w = waves.v[i];
            if (!w.on) continue;
            float t = w.t;
            float level = std::pow(std::min(1.f, w.A), 0.6f);
            float tc = t - w.tb;
            // approach: the swell rising, gone into the roar
            float eA = 0.f;
            if (t < w.tb) { float x = t / w.tb; eA = x * x; }
            else eA = std::exp(-(t - w.tb) / 0.4f);
            float eR = hill(tc, w.ta, w.hold, w.tauR, w.tail, 0.35f);
            // the fizz comes a moment later and stays longer
            float eF = hill(tc - 0.3f * w.ta - 0.1f, w.ta, w.hold, w.tauR * 1.3f, w.tail, 0.08f + 0.12f * foam);
            float eB = 0.f, tw = t - w.bwStart;
            if (tw > 0.f && tw < w.bwLen) {
                float x = tw / w.bwLen;
                if (variant == PEBBLES) {
                    // a hill of its own: the stones gather and settle
                    eB = x < 0.35f ? x / 0.35f : (1.f - x) / 0.65f;
                    eB = eB * eB * (3.f - 2.f * eB);
                } else if (variant == ROCKS) {
                    eB = std::min(1.f, tw / 0.5f) * (1.f - x) * std::exp(-0.6f * x);
                } else eB = std::min(1.f, tw / 0.5f) * (1.f - x) * (1.f - x);
            }
            float e[4] = {eA * 0.25f, eR, eF, eB};
            for (int k = 0; k < 4; k++) { w.e0[k] = w.e1[k]; w.e1[k] = e[k] * level; }
            for (int k = 0; k < 2; k++) {
                // the body brightens at the peak
                float f = w.bodyHz * (k ? 1.07f : 1.f) * (0.9f + 0.5f * eR);
                w.s[k].b1.setFreq(sr, f); w.s[k].b2.setFreq(sr, f);
                // the sand's hiss falls as the sheet drains
                if (variant == SAND) w.s[k].bw.set(sr, (750.f + 900.f * eB) * (k ? 1.07f : 1.f), 0.7f);
            }
            // the front runs along the beach while it breaks
            float kk = clampf(tc / (w.ta + w.hold + w.tauR), 0.f, 1.f);
            w.az = lerpf(w.az0, w.az1, kk);
            w.pan0[0] = w.pan1[0]; w.pan0[1] = w.pan1[1];
            panOf(w.az, w.pan1);
            w.spot.update(sp, w.az, 1.f + 0.3f * (1.f - std::min(1.f, w.A)));
            sum += eR * level + 0.4f * eB * level;
        }
        seaLevel0 = seaLevel;
        seaLevel = (0.05f + 0.14f * swell) * (variant == ROCKS ? 1.6f : 1.f) * (0.7f + 0.5f * std::min(1.f, sum));
        seaBed.update(sp, 2.f, 1.f);
    }

    void drip(Context& ctx, int wi, float ms, float amp, float hz) {
        Rng& rng = *ctx.rng;
        Tick* k = ticks.grab(ctx.cap(kTicks));
        k->on = true;
        k->wave = wi;
        k->burst.e = 0.f; k->burst.tone.reset();
        k->burst.fire(sr, ms, amp, hz, true);
        float p = rng.uni();
        k->pl = std::cos(p * 0.5f * kPi); k->pr = std::sin(p * 0.5f * kPi);
        k->life = (int)((ms * 6.f + 1.f) * 0.001f * sr);
        k->w = amp;
    }

    void bubble(Context& ctx, int wi, float r, float xi, float amp) {
        VdBubble* b = bubs.grab(ctx.cap(kBub));
        if (!b->fire(sr, r, xi, amp, wi)) b->on = false;
    }

    void process(Context& ctx, Bus& bus) override {
        Rng& rng = *ctx.rng;
        float dt = isr;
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
                float pan[2] = {lerpf(w.pan0[0], w.pan1[0], x), lerpf(w.pan0[1], w.pan1[1], x)};
                float mono = 0.f;
                if (e[0] > 1e-5f) mono += w.ap2.lp(w.ap1.lp(w.brown.step(rng.bi()))) * e[0];
                if (!w.broke && w.t >= w.tb + 0.6f * w.ta) {
                    w.broke = true;
                    // the air pocket: a plunging break thumps, a spilling one barely
                    float kk = w.plunge * w.plunge * (variant == SAND ? 0.4f : 0.7f);
                    w.kick.fire(sr, 0.012f, kk * std::min(1.f, w.A));
                    if (w.A > 0.25f) bus.event[n] = 1;
                }
                if (!w.sloshed && w.t >= w.tb + w.ta + w.hold + w.sloshAt) {
                    // rocks: the water thrown up falls back
                    w.sloshed = true;
                    w.kick.fire(sr, 0.02f, 0.3f * std::min(1.f, w.A));
                }
                mono += w.thump.step(w.kick.step()) * 0.5f;
                float out[2] = {0.f, 0.f};
                for (int k = 0; k < 2; k++) {
                    Side& s = w.s[k];
                    float y = 0.f;
                    if (e[1] > 1e-5f) {
                        s.gout.step(rng, dt);
                        float g = std::exp(0.3f * s.gout.x);
                        float body = s.b2.lp(s.b1.lp(s.pink.step(rng.bi()))) * 1.6f;
                        float hs = s.hiss.bp(rng.bi()) * 0.6f * e[1];
                        y += (body + hs) * g * e[1];
                    }
                    if (e[2] > 1e-5f) {
                        float d = dust(rng, 9000.f * e[2], dt);
                        // off the sand the foam is too fine to hear its
                        // grain: mostly a hiss, as loud as the clicks it
                        // stands for, with a few of them left on top
                        if (variant != SAND) d = 0.45f * d + 0.87f * rng.bi() * std::sqrt(e[2]);
                        y += s.fl.lp(s.fh2.hp(s.fh1.hp(d))) * (variant == SAND ? 0.6f : 0.65f) * e[2] * (0.5f + foam);
                    }
                    if (e[3] > 1e-5f) {
                        float u = e[3] * (0.4f + 1.2f * under);
                        s.bgout.step(rng, dt);
                        float g = std::exp((variant == ROCKS ? 0.35f : 0.45f) * s.bgout.x);
                        if (variant == SAND) {
                            y += s.bw.bp(rng.bi()) * u * 0.5f * g;
                            float d = dust(rng, 2500.f * e[3], dt);
                            y += s.rl.lp(s.rh2.hp(s.rh1.hp(d))) * u * 0.08f;
                        } else if (variant == PEBBLES) {
                            // the water they roll in
                            float d = s.bw.bp(rng.bi()) * 0.35f * g;
                            // the stones: a crowd of small knocks and now and
                            // then a bigger one, each on a stone of its size;
                            // so many, and so even, that none stands out: a
                            // knock heard by itself is a stone at the ear
                            s.clat.step(rng, dt);
                            float c = e[3] * std::exp(0.25f * s.clat.x), in[kStones] = {0.f, 0.f, 0.f, 0.f, 0.f};
                            if (rng.uni() < 5000.f * c * dt) in[rng.below(kStones)] += rng.bi() * std::exp(0.5f * rng.gauss());
                            if (rng.uni() < 90.f * c * dt) in[rng.below(kStones)] += 2.2f * rng.bi() * std::exp(0.5f * rng.gauss());
                            float st = 0.f;
                            static const float sg[kStones] = {1.3f, 1.2f, 1.f, 0.7f, 0.4f};
                            for (int m = 0; m < kStones; m++) st += sg[m] * s.peb[m].bp(in[m]);
                            y += s.air.lp(d + st * 3.f) * u * drawLevel(PEBBLES);
                        } else {
                            y += s.air.lp(s.bw.bp(rng.bi())) * u * 1.1f * g * drawLevel(ROCKS);
                        }
                    }
                    out[k] = y * pan[k];
                }
                if (variant == ROCKS && e[3] > 1e-5f) {
                    // the gaps draining: gurgles, and drips
                    float u = e[3] * (0.4f + 1.2f * under);
                    w.dripT -= dt;
                    while (w.dripT <= 0.f) {
                        w.dripT += rng.expo(1.f / std::max(1.f, 60.f * e[3]));
                        float r = bubbleRadius(rng, 1.f, 5.f, 1.8f);
                        bubble(ctx, i, r, 0.15f * std::exp(0.4f * rng.gauss()), 0.05f * std::sqrt(r) * std::min(1.f, u * 2.f) * drawLevel(ROCKS));
                        if (rng.chance(0.08f)) drip(ctx, i, rng.range(0.3f, 0.8f), 0.04f * drawLevel(ROCKS), 2500.f);
                    }
                }
                w.acc += mono;
                w.accL += out[0]; w.accR += out[1];
                w.t += dt;
                if (w.t > w.end && !w.kick.live()) w.on = false;
            }
            for (int i = 0; i < kBub; i++) {
                VdBubble& b = bubs.v[i];
                if (b.on) waves.v[b.src].acc += b.step();
            }
            for (int i = 0; i < kTicks; i++) {
                Tick& k = ticks.v[i];
                if (!k.on) continue;
                float y = k.burst.step(rng);
                Wave& w = waves.v[k.wave];
                w.accL += y * k.pl; w.accR += y * k.pr;
                if (--k.life <= 0) k.on = false;
            }
            for (int i = 0; i < kWaves; i++) {
                Wave& w = waves.v[i];
                // a wave keeps its places until whatever it started has rung out
                w.spot.put(softLimit(w.acc, 1.3f), bus, n);
                w.bed.put(softLimit(w.accL, 1.2f), softLimit(w.accR, 1.2f), bus, n);
                w.acc = w.accL = w.accR = 0.f;
            }
            if (variant == ROCKS && swell > 0.001f) {
                // between the waves the rocks never quite stop draining
                trickleT -= dt;
                while (trickleT <= 0.f) {
                    trickleT += rng.expo(1.f / (6.f + 15.f * swell));
                    int wi = rng.below(kWaves);
                    if (!waves.v[wi].on) continue;
                    float r = bubbleRadius(rng, 1.f, 4.f, 1.8f);
                    bubble(ctx, wi, r, 0.15f, 0.03f * std::sqrt(r));
                }
            }
            // the far sea: the colour of the roar, far and soft
            float sl = seaLevel0 + (seaLevel - seaLevel0) * x;
            float a = sea2L.lp(sea1L.lp(seaH1L.hp(seaL.step(rng.bi())))) * sl;
            float b = sea2R.lp(sea1R.lp(seaH1R.hp(seaR.step(rng.bi())))) * sl;
            seaBed.put(a, b, bus, n);
        }
        for (int i = 0; i < kBub; i++) if (bubs.v[i].on) bubs.v[i].tidy();
    }
};

} // namespace locus
