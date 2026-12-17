// locus - Machinery, after Farnell's Designing Sound, the clocks and motors
// practicals (chapters 43 and 44), re-implemented from the signal flow of the
// book's Pure Data patches. The patches are Andy Farnell's; none of their
// code is copied here.
//
// Clockwork is the patch CLOCK/clock-all1.pd. A metro (125 ms at the default
// speed) counts round eight steps. Every step fires the escapement (the
// patch's escapement.pd): a bangburst, ten counts 3 ms apart, whose counts
// 1, 3, 6, 8 retrigger a 10 kHz sine and 2, 4, 5, 7 an 8 kHz one, each under
// a squared decay (sqdec.pd: a vline up in 1 ms, down in 10 ms, squared).
// Steps 0 and 4 fire clocktick.pd (bangburst counts 1, 4, 5, 8 into an
// mclick: three bp~ bands at Q 30 over one hip~ 200 noise, 6543 / 3245 /
// 1356 Hz under squared decays of 30 / 20 / 10 ms, times 3), steps 2 and 6
// clocktick2.pd (counts 1, 2, 4, 6, 8; 7543 / 3988 / 2765 Hz), step 0 the
// hand (clockhand.pd, one mclick 300 / 3245 / 5356 Hz, 120 / 20 / 10 ms).
// They are mixed 0.1 / 0.1 / 0.06 / 0.3, times 0.3, and the sum goes out
// with bodyresonance~.pd added: two delays of 1 / size and 1 / (size + 0.02)
// ms, each through a bp~ at size * 10 kHz, Q 3, fed back by 0.3 (the second
// line also takes the first's output), size 0.09 in the patch. POLY puts
// more of these clocks in the room, each its own rate, pitch and case.
//
// Factory, Workshop, Pump and Press are the motor of MOTORS/motor2.pd
// driving the clock's mechanisms. The motor is the patch's: a phasor at the
// drive rate, the rotor (drive^4 gating a 0.71 offset plus bp~ 4000 Q 1
// brush noise at the brush level), the stator (1 / (1 + cos^2 of twice the
// drive) - 0.5) and the tube (the cosine of the drive plus a 178 Hz
// oscillator, through two hip~ 180), mixed at the patch's levels. The shaft
// it drives turns at a fixed gearing below it, and mechanisms geared to the
// shaft at rational ratios strike at fixed points of their turn (ch. 43: a
// deterministic chain of events). Each strike is the clock's own voice: a
// bangburst pattern into an mclick, three noise bands at the mechanism's
// pitches under squared decays, so a heavy part is an mclick tuned low with
// long decays, as the patch's clock hand is. All of them, and the motor,
// excite one bodyresonance~ sized for the machine: the clock case becomes
// the pump house or the press frame.
//
// Knobs onto the patches' controls:
//   speed   clockwork: the metro period (125 ms at the centre); machines:
//           the motor's drive rate (motor2's max-speed)
//   load    clockwork: the body size (bodyresonance's argument, 0.09 at the
//           centre, smaller cases higher); machines: the shaft drags (8%)
//           and the brush level and tube resonance rise (motor2's
//           brush-level and tube-res, the patch's values at the centre)
//   poly    how many clocks, or how many mechanisms
//   impact  the decay times of every sqdec (the patch's at the centre,
//           half to twice)
//   rattle  how much of each bangburst pattern sounds: one click at 0, the
//           patch's pattern at the centre, extra counts of the burst filling
//           in toward 1
// Dropped from the earlier engine, as no patch has them: the per-mechanism
// modal bodies, the loose-part bounces and chatter, the breathing noise
// bands of the pump and press.
#pragma once

#include "engine.hpp"
#include "gens.hpp"

namespace locus {

struct Machinery : Engine {
    const char* name() const override { return "Machinery"; }
    const char* family() const override { return "City and machines"; }
    const char* amountLabel() const override { return "speed"; }
    const char* paramLabel(int i) const override {
        static const char* l[4] = {"load", "poly", "impact", "rattle"};
        return l[i];
    }
    int variantCount() const override { return 5; }
    const char* variantName(int v) const override {
        static const char* n[5] = {"Factory", "Workshop", "Pump", "Clockwork", "Press"};
        return n[v];
    }
    float trim() const override {
        static const float t[5] = {6.5f, 12.f, 4.6f, 11.f, 0.95f};
        return t[variant];
    }
    enum { FACTORY, WORKSHOP, PUMP, CLOCKWORK, PRESS };
    enum { kMechs = 6, kHits = 3, kClocks = 4, kBodyLen = 16384 };

    // ---- Pd objects ----------------------------------------------------

    // hip~ (Pd 0.44 on): one pole, gain-normalised
    struct PdHip {
        float coef = 0.f, last = 0.f, norm = 1.f;
        void set(float sr, float hz) {
            coef = clampf(1.f - hz * kTwoPi / sr, 0.f, 1.f);
            norm = 0.5f * (1.f + coef);
        }
        float step(float x) {
            float n = x + coef * last;
            float y = norm * (n - last);
            last = n;
            return y;
        }
        void reset() { last = 0.f; }
    };

    // sqdec.pd / expdec.pd: vline~ "1 1 0, 0 D 1" (from where it is up to 1
    // in 1 ms, then down to 0 in D ms), squared
    struct SqDec {
        float v = 0.f, from = 0.f, t = 0.f, d = 0.01f;
        bool on = false;
        void fire(float decay) { from = v; t = 0.f; d = decay; on = true; }
        float step(float isr) {
            if (!on) return 0.f;
            if (t < 0.001f) v = from + (1.f - from) * (t * 1000.f);
            else if (t < 0.001f + d) v = 1.f - (t - 0.001f) / d;
            else { v = 0.f; on = false; }
            t += isr;
            return v * v;
        }
        void reset() { v = from = t = 0.f; on = false; }
    };

    // bangburst.pd: counts 1..10, `gap` apart, the first at once. `mask`
    // has bit k-1 set for each count that fires the voice.
    struct BangBurst {
        int count = 11;
        float left = 0.f;
        void start() { count = 1; left = 0.f; }
        // returns the count that falls in this sample, or 0
        int step(float gapSamples) {
            if (count > 10) return 0;
            if (left > 0.f) { left -= 1.f; return 0; }
            int c = count++;
            left += gapSamples - 1.f;
            return c;
        }
    };

    // mclick.pd: three bp~ at Q 30 on one noise, each under its sqdec,
    // summed, times 3. `q` is 30 in every mclick of the patches.
    struct MClick {
        PdBp bp[3];
        SqDec env[3];
        float f[3], d[3];
        float amp = 0.f;
        void tune(float sr, const float* hz, const float* ms, float q, float fmul) {
            for (int k = 0; k < 3; k++) {
                f[k] = hz[k] * fmul;
                d[k] = ms[k] * 0.001f;
                bp[k].set(sr, f[k], q);
            }
        }
        void fire(float dscale) { for (int k = 0; k < 3; k++) env[k].fire(d[k] * dscale); }
        bool live() const { return env[0].on || env[1].on || env[2].on; }
        float step(float noise, float isr) {
            float y = 0.f;
            for (int k = 0; k < 3; k++) {
                float b = bp[k].step(noise); // the bands run all the time, as in Pd
                y += b * env[k].step(isr);
            }
            return 3.f * y;
        }
        void reset() { for (int k = 0; k < 3; k++) { bp[k].reset(); env[k].reset(); } }
    };

    // bodyresonance~.pd
    struct Body {
        Ring<kBodyLen> l, w;
        PdBp bl, bw;
        float dl = 100.f, dw = 100.f;
        float outL = 0.f, outW = 0.f;
        void set(float sr, float size) {
            // bodyscale.pd: Hz = size * 10000, ms = 1 / size
            dl = clampf(sr * 0.001f / size, 2.f, (float)(kBodyLen - 4));
            dw = clampf(sr * 0.001f / (size + 0.02f), 2.f, (float)(kBodyLen - 4));
            bl.set(sr, size * 10000.f, 3.f);
            bw.set(sr, (size + 0.02f) * 10000.f, 3.f);
        }
        float step(float x) {
            float a = bl.step(l.read(dl - 1.f));
            float b = bw.step(w.read(dw - 1.f) + 0.3f * a);
            l.push(x + 0.3f * a);
            w.push(x + 0.3f * b);
            outL = a; outW = b;
            return a + b;
        }
        void reset() { l.clear(); w.clear(); bl.reset(); bw.reset(); }
    };

    // motor2.pd: rotor + stator + tube, steady (motorenv at its top)
    struct Motor {
        float ph = 0.f, osc = 0.f;
        PdBp brush;
        PdHip t1, t2;
        void init(float sr) {
            brush.reset(); brush.set(sr, 4000.f, 1.f);
            t1.reset(); t2.reset(); t1.set(sr, 180.f); t2.set(sr, 180.f);
        }
        float step(float inc, float oscInc, float noise, float brushLv, float rotorLv, float statorLv, float tubeRes) {
            ph += inc; ph -= (float)(int)ph;
            osc += oscInc; osc -= (float)(int)osc;
            float d2 = ph * ph, d4 = d2 * d2;
            float rotor = (rotorLv + brushLv * brush.step(noise)) * d4;
            float w = 2.f * ph; w -= (float)(int)w;
            float c = std::cos(kTwoPi * w);
            float stator = (1.f / (1.f + c * c) - 0.5f) * statorLv;
            float tube = t2.step(t1.step(std::cos(kTwoPi * (ph + std::cos(kTwoPi * osc)))));
            return rotor + stator + tube * tubeRes;
        }
    };

    // ---- the machines ----------------------------------------------------

    struct Hit { float at, amp, fmul; };
    struct MechDef {
        float ratio;              // turns per shaft turn
        int nHits;
        Hit hit[kHits];
        float f[3], ms[3];        // the mclick
        float q;
        int mask;                 // bangburst counts that fire it
        float az, factor, level;
    };
    struct VarDef {
        float lo, hi;             // motor drive rate over SPEED, Hz
        float gear;               // drive turns per shaft turn
        float motorLevel;
        float size;               // bodyresonance argument
        float bodyLevel;
        MechDef m[kMechs];
    };
    static const VarDef& def(int v) {
        #define H(a, b, c) {a, b, c}
        #define NOH {0.f, 0.f, 1.f}
        #define M(...) (__VA_ARGS__)
        static const VarDef d[4] = {
            // Factory: a hall of stamps, conveyors and ratchets on a low drive
            {60.f, 400.f, 100.f, 0.15f, 0.03f, 1.f, {
                {1.f, 2, {H(0.f, 1.f, 1.f), H(0.5f, 0.45f, 1.3f), NOH},
                 {170.f, 410.f, 1150.f}, {300.f, 160.f, 80.f}, 30.f, 0x5, -0.45f, 1.f, 1.f},
                {2.f, 1, {H(0.25f, 0.7f, 1.f), NOH, NOH},
                 {880.f, 2150.f, 3350.f}, {60.f, 40.f, 25.f}, 30.f, 0xB, 0.45f, 1.1f, 0.7f},
                {1.5f, 2, {H(0.f, 0.6f, 1.f), H(0.08f, 0.3f, 1.1f), NOH},
                 {2450.f, 3720.f, 5150.f}, {35.f, 25.f, 20.f}, 30.f, 0x3, 0.1f, 1.3f, 0.6f},
                {4.f / 3.f, 1, {H(0.6f, 0.9f, 1.f), NOH, NOH},
                 {78.f, 165.f, 330.f}, {400.f, 250.f, 120.f}, 30.f, 0x11, -0.2f, 1.7f, 1.2f},
                {3.f, 3, {H(0.f, 0.4f, 1.f), H(0.333f, 0.35f, 1.f), H(0.667f, 0.4f, 1.05f)},
                 {1480.f, 3080.f, 4420.f}, {30.f, 25.f, 15.f}, 30.f, 0x1, 0.75f, 1.4f, 0.5f},
                {5.f / 4.f, 2, {H(0.1f, 0.8f, 1.f), H(0.35f, 0.5f, 0.8f), NOH},
                 {310.f, 760.f, 1620.f}, {150.f, 90.f, 50.f}, 30.f, 0x23, -0.8f, 2.1f, 0.8f},
            }},
            // Workshop: a lathe and a drill press, a fast small motor
            {300.f, 2000.f, 450.f, 0.12f, 0.07f, 1.f, {
                {1.f, 1, {H(0.f, 0.5f, 1.f), NOH, NOH},
                 {140.f, 290.f, 620.f}, {80.f, 50.f, 30.f}, 30.f, 0x1, -0.3f, 0.9f, 1.f},
                {7.f, 1, {H(0.f, 0.25f, 1.f), NOH, NOH},
                 {2900.f, 4300.f, 6100.f}, {20.f, 15.f, 10.f}, 30.f, 0x1, 0.3f, 1.f, 0.5f},
                {2.f, 1, {H(0.5f, 0.6f, 1.f), NOH, NOH},
                 {520.f, 1240.f, 2600.f}, {50.f, 35.f, 20.f}, 30.f, 0x3, 0.6f, 1.1f, 0.7f},
                {3.f / 2.f, 2, {H(0.f, 0.7f, 1.f), H(0.12f, 0.4f, 1.2f), NOH},
                 {1100.f, 2650.f, 3900.f}, {60.f, 40.f, 25.f}, 30.f, 0x5, -0.7f, 1.3f, 0.7f},
                {1.f / 3.f, 1, {H(0.3f, 1.f, 1.f), NOH, NOH},
                 {230.f, 590.f, 1500.f}, {200.f, 120.f, 60.f}, 30.f, 0x49, 0.05f, 1.5f, 0.9f},
                {5.f / 3.f, 1, {H(0.75f, 0.5f, 1.f), NOH, NOH},
                 {1800.f, 2900.f, 4700.f}, {40.f, 30.f, 20.f}, 30.f, 0x3, 0.85f, 1.6f, 0.5f},
            }},
            // Pump: piston pumps, each turn a suction and a delivery stroke,
            // a valve clacking after each (switchclick's Q 8 bands)
            {40.f, 250.f, 100.f, 0.2f, 0.025f, 1.f, {
                {1.f, 3, {H(0.f, 0.9f, 1.f), H(0.03f, 0.5f, 3.2f), H(0.5f, 0.6f, 1.25f)},
                 {58.f, 125.f, 640.f}, {250.f, 150.f, 60.f}, 8.f, 0x5, -0.1f, 1.f, 1.f},
                {1.f, 3, {H(0.5f, 0.85f, 1.f), H(0.53f, 0.45f, 3.f), H(0.f, 0.55f, 1.3f)},
                 {54.f, 118.f, 700.f}, {250.f, 150.f, 60.f}, 8.f, 0x9, 0.25f, 1.15f, 0.8f},
                {0.93f, 2, {H(0.1f, 0.8f, 1.f), H(0.6f, 0.5f, 1.4f), NOH},
                 {62.f, 140.f, 560.f}, {250.f, 150.f, 60.f}, 8.f, 0x5, -0.6f, 1.6f, 0.8f},
                {1.12f, 2, {H(0.3f, 0.8f, 1.f), H(0.8f, 0.5f, 1.3f), NOH},
                 {50.f, 110.f, 760.f}, {250.f, 150.f, 60.f}, 8.f, 0x5, 0.65f, 1.8f, 0.7f},
                {4.f, 1, {H(0.2f, 0.4f, 1.f), NOH, NOH},
                 {1900.f, 2800.f, 4100.f}, {25.f, 20.f, 15.f}, 30.f, 0x1, 0.f, 1.f, 0.4f},
                {0.5f, 1, {H(0.75f, 0.9f, 1.f), NOH, NOH},
                 {85.f, 210.f, 520.f}, {400.f, 250.f, 120.f}, 30.f, 0x1, -0.35f, 2.2f, 0.9f},
            }},
            // Press: slow stamping presses; the ram comes down (a deep
            // mclick, then the die's high one), the clutch clacks
            {20.f, 120.f, 40.f, 0.25f, 0.028f, 1.f, {
                {1.f, 2, {H(0.f, 1.f, 1.f), H(0.55f, 0.35f, 9.f), NOH},
                 {46.f, 104.f, 230.f}, {700.f, 450.f, 250.f}, 30.f, 0x41, 0.f, 1.f, 1.3f},
                {1.f, 1, {H(0.008f, 0.5f, 1.f), NOH, NOH},
                 {640.f, 1630.f, 2810.f}, {400.f, 300.f, 200.f}, 30.f, 0x1, 0.15f, 1.f, 0.3f},
                {0.75f, 2, {H(0.3f, 1.f, 1.f), H(0.8f, 0.35f, 8.f), NOH},
                 {52.f, 118.f, 270.f}, {700.f, 450.f, 250.f}, 30.f, 0x21, -0.55f, 1.7f, 1.1f},
                {1.25f, 2, {H(0.6f, 1.f, 1.f), H(0.1f, 0.35f, 8.5f), NOH},
                 {41.f, 96.f, 215.f}, {700.f, 450.f, 250.f}, 30.f, 0x81, 0.6f, 2.f, 1.1f},
                {2.f, 1, {H(0.42f, 0.5f, 1.f), NOH, NOH},
                 {380.f, 920.f, 2100.f}, {150.f, 90.f, 60.f}, 8.f, 0x5, -0.85f, 1.4f, 0.6f},
                {2.f / 3.f, 1, {H(0.9f, 1.f, 1.f), NOH, NOH},
                 {36.f, 85.f, 190.f}, {800.f, 500.f, 280.f}, 30.f, 0x1, 0.35f, 2.4f, 1.f},
            }},
        };
        #undef H
        #undef NOH
        #undef M
        int i = v == FACTORY ? 0 : v == WORKSHOP ? 1 : v == PUMP ? 2 : 3;
        return d[i];
    }

    struct Mech {
        float phase = 0.f;
        float fScale = 1.f;
        float curMul = 1.f;
        MClick click;
        BangBurst burst;
        int mask = 1;
        float amp = 0.f;
        Spot spot;
    };

    // one clock of clock-all1.pd
    struct Clock {
        float timer = 0.f;        // samples to the next metro tick
        int step = 0;
        float rate = 1.f, pitch = 1.f, size = 0.09f;
        float sA = 0.f, sB = 0.f; // the escapement's two sines
        SqDec escA, escB;
        BangBurst escBurst, tickBurst, tock2Burst;
        int tickMask = 0, tock2Mask = 0, escMask = 0;
        MClick tick, tock2, hand;
        Body body;
        Spot spot;
    };

    Mech mech[kMechs];
    Clock clk[kClocks];
    Motor motor;
    Body housing;
    PdHip noiseHp;
    Spot motorSpot;
    Bed room;

    int variant = 0;
    float speed = 0.5f, load = 0.5f, poly = 0.5f, impact = 0.5f, rattle = 0.5f;
    float driveHz = 100.f, shaftHz = 1.f, dscale = 1.f;
    float brushLv = 0.333f, tubeRes = 0.127f;
    int active = 3;
    float mechLevel[kMechs];
    float srNow = 48000.f;

    // the bangburst pattern, thinned or filled by RATTLE
    int pattern(Rng& rng, int mask) const {
        int bits[10], n = 0;
        for (int k = 0; k < 10; k++) if (mask & (1 << k)) bits[n++] = k;
        if (rattle <= 0.5f) {
            int keep = std::max(1, (int)(n * rattle * 2.f + 0.5f));
            int m = 0;
            for (int k = 0; k < keep && k < n; k++) m |= 1 << bits[k];
            return m;
        }
        int m = mask;
        float p = (rattle - 0.5f) * 1.4f;
        for (int k = 1; k < 10; k++) if (!(mask & (1 << k)) && rng.chance(p)) m |= 1 << k;
        return m;
    }

    void reset(Context& ctx, int var) override {
        variant = var;
        float sr = ctx.sr;
        srNow = sr;
        Rng& rng = *ctx.rng;
        noiseHp.reset();
        noiseHp.set(sr, 200.f);
        room.reset();
        room.update(*ctx.space, 1.1f, 1.f);
        if (variant == CLOCKWORK) {
            // the clocks in the shop: rate, pitch and case each their own
            static const float rate[kClocks] = {1.f, 0.75f, 1.6f, 0.5f};
            static const float pitch[kClocks] = {1.f, 0.85f, 1.15f, 0.7f};
            static const float size[kClocks] = {1.f, 0.8f, 1.3f, 0.62f};
            static const float az[kClocks] = {-0.15f, 0.55f, -0.6f, 0.2f};
            static const float fac[kClocks] = {0.7f, 1.1f, 1.2f, 1.5f};
            for (int i = 0; i < kClocks; i++) {
                Clock& c = clk[i];
                // the first clock is the patch's own
                float jr = rng.range(0.98f, 1.02f), jp = rng.range(0.97f, 1.03f);
                c.rate = i == 0 ? 1.f : rate[i] * jr;
                c.pitch = i == 0 ? 1.f : pitch[i] * jp;
                c.size = size[i];
                c.timer = i == 0 ? 0.f : rng.uni() * 0.125f * sr;
                c.step = 0;
                c.sA = c.sB = 0.f;
                c.escA.reset(); c.escB.reset();
                c.escBurst = BangBurst(); c.tickBurst = BangBurst(); c.tock2Burst = BangBurst();
                c.tick.reset(); c.tock2.reset(); c.hand.reset();
                static const float tf[3] = {6543.f, 3245.f, 1356.f}, td[3] = {30.f, 20.f, 10.f};
                static const float uf[3] = {7543.f, 3988.f, 2765.f}, ud[3] = {30.f, 20.f, 10.f};
                static const float hf[3] = {300.f, 3245.f, 5356.f}, hd[3] = {120.f, 20.f, 10.f};
                c.tick.tune(sr, tf, td, 30.f, c.pitch);
                c.tock2.tune(sr, uf, ud, 30.f, c.pitch);
                c.hand.tune(sr, hf, hd, 30.f, c.pitch);
                c.body.reset();
                c.spot.reset();
                c.spot.update(*ctx.space, az[i] + rng.range(-0.08f, 0.08f), fac[i] * rng.range(0.9f, 1.1f), true);
            }
        } else {
            const VarDef& vd = def(variant);
            for (int i = 0; i < kMechs; i++) {
                Mech& m = mech[i];
                const MechDef& md = vd.m[i];
                m.phase = rng.uni() * 0.02f;
                m.fScale = rng.range(0.93f, 1.07f);
                m.curMul = 1.f;
                m.click.reset();
                m.click.tune(sr, md.f, md.ms, md.q, m.fScale);
                m.burst = BangBurst();
                m.mask = md.mask;
                m.amp = 0.f;
                m.spot.reset();
                m.spot.update(*ctx.space, md.az + rng.range(-0.08f, 0.08f), md.factor * rng.range(0.9f, 1.1f), true);
                mechLevel[i] = 0.f;
            }
            motor.ph = rng.uni();
            motor.osc = 0.f;
            motor.init(sr);
            motorSpot.reset();
            motorSpot.update(*ctx.space, rng.range(-0.2f, 0.2f), 1.1f, true);
            housing.reset();
            housing.set(sr, vd.size * rng.range(0.95f, 1.05f));
        }
    }

    void control(Context& ctx, const Controls& c) override {
        float sr = ctx.sr;
        speed = c.amount;
        load = c.p[0];
        poly = c.p[1];
        impact = c.p[2];
        rattle = c.p[3];
        dscale = expmap(1.f - impact, 0.5f, 2.f);
        if (variant == CLOCKWORK) {
            active = 1 + (int)(poly * (kClocks - 1) + 0.5f);
            // bodyresonance's size: 0.09 at the centre, a bigger case lower
            float size = 0.09f * std::pow(2.f, (0.5f - load) * 1.4f);
            for (int i = 0; i < kClocks; i++) {
                Clock& k = clk[i];
                k.body.set(sr, size * k.size);
            }
            return;
        }
        const VarDef& vd = def(variant);
        // motor2's max-speed is the drive rate; load drags it
        driveHz = expmap(speed, vd.lo, vd.hi) * (1.f - 0.08f * load);
        shaftHz = driveHz / vd.gear;
        // brush-level 0.333 and tube-res 0.127 at the centre
        brushLv = 0.333f * expmap(load, 0.35f, 2.8f) / 0.99f;
        tubeRes = 0.127f * expmap(load, 0.4f, 2.5f);
        active = 1 + (int)(poly * (kMechs - 1) + 0.5f);
        for (int i = 0; i < kMechs; i++) {
            float t = clampf(poly * (kMechs - 1) + 1.f - i, 0.f, 1.f);
            mechLevel[i] = i == 0 ? 1.f : t;
            mech[i].spot.update(*ctx.space, vd.m[i].az, vd.m[i].factor);
        }
        room.update(*ctx.space, 1.1f, 1.f);
    }

    void processClocks(Context& ctx, Bus& bus) {
        float sr = ctx.sr, isr = 1.f / sr;
        Rng& rng = *ctx.rng;
        // the metro: 125 ms at the centre, three octaves of range
        float period = 0.125f * sr / std::pow(2.f, (speed - 0.5f) * 3.f);
        float gap = 0.003f * sr;
        float incA = 10000.f * isr, incB = 8000.f * isr;
        for (int n = 0; n < kBlock; n++) {
            float noise = noiseHp.step(rng.bi());
            for (int i = 0; i < active; i++) {
                Clock& c = clk[i];
                c.timer -= 1.f;
                if (c.timer <= 0.f) {
                    c.timer += period / c.rate;
                    int s = c.step;
                    c.step = (c.step + 1) & 7;
                    // escapement every step; its own pattern A 1,3,6,8 B 2,4,5,7
                    c.escBurst.start();
                    c.escMask = pattern(rng, 0xFF);
                    if (s == 0 || s == 4) { c.tickBurst.start(); c.tickMask = pattern(rng, 0x99); }
                    if (s == 2 || s == 6) { c.tock2Burst.start(); c.tock2Mask = pattern(rng, 0xAB); }
                    if (s == 0) c.hand.fire(dscale);
                    if (s == 0 && i == 0) bus.event[n] = 1;
                }
                int k = c.escBurst.step(gap);
                if (k >= 1 && k <= 8 && (c.escMask & (1 << (k - 1)))) {
                    if (k == 1 || k == 3 || k == 6 || k == 8) c.escA.fire(0.01f * dscale);
                    else c.escB.fire(0.01f * dscale);
                }
                k = c.tickBurst.step(gap);
                if (k >= 1 && (c.tickMask & (1 << (k - 1)))) c.tick.fire(dscale);
                k = c.tock2Burst.step(gap);
                if (k >= 1 && (c.tock2Mask & (1 << (k - 1)))) c.tock2.fire(dscale);

                c.sA += incA * c.pitch; c.sA -= (float)(int)c.sA;
                c.sB += incB * c.pitch; c.sB -= (float)(int)c.sB;
                float esc = 0.f;
                if (c.escA.on) esc += std::cos(kTwoPi * c.sA) * c.escA.step(isr);
                if (c.escB.on) esc += std::cos(kTwoPi * c.sB) * c.escB.step(isr);
                float x = c.tick.step(noise, isr) * 0.1f + c.tock2.step(noise, isr) * 0.1f
                          + esc * 0.06f + c.hand.step(noise, isr) * 0.3f;
                x *= 0.3f;
                c.spot.put(x + c.body.step(x), bus, n);
            }
        }
    }

    void process(Context& ctx, Bus& bus) override {
        if (variant == CLOCKWORK) { processClocks(ctx, bus); return; }
        float sr = ctx.sr, isr = 1.f / sr;
        Rng& rng = *ctx.rng;
        const VarDef& vd = def(variant);
        float inc = shaftHz * isr;
        float dInc = driveHz * isr, oInc = 178.f * isr;
        float gap = 0.003f * sr;
        for (int n = 0; n < kBlock; n++) {
            float white = rng.bi();
            float noise = noiseHp.step(white);
            float sum = 0.f;
            for (int i = 0; i < active; i++) {
                Mech& m = mech[i];
                const MechDef& md = vd.m[i];
                float p0 = m.phase;
                float p1 = p0 + inc * md.ratio;
                bool wrap = p1 >= 1.f;
                if (wrap) p1 -= 1.f;
                for (int h = 0; h < md.nHits; h++) {
                    float a = md.hit[h].at;
                    bool crossed = wrap ? (a >= p0 || a < p1) : (a >= p0 && a < p1);
                    if (!crossed) continue;
                    float mul = md.hit[h].fmul;
                    if (mul != m.curMul) { m.click.tune(sr, md.f, md.ms, md.q, m.fScale * mul); m.curMul = mul; }
                    m.amp = md.hit[h].amp * mechLevel[i] * (0.85f + 0.3f * rng.uni());
                    m.mask = pattern(rng, md.mask);
                    m.burst.start();
                    if (m.amp > 0.3f) bus.event[n] = 1;
                }
                m.phase = p1;
                int k = m.burst.step(gap);
                if (k >= 1 && (m.mask & (1 << (k - 1)))) m.click.fire(dscale);
                if (!m.click.live()) continue;
                float y = m.click.step(noise, isr) * m.amp * md.level * 0.3f;
                m.spot.put(y, bus, n);
                sum += y;
            }
            // motor2: (rotor + stator + tube * tube-res) * volume
            float mo = motor.step(dInc, oInc, white, brushLv, 0.714f, 0.635f, tubeRes) * 0.238f * vd.motorLevel;
            motorSpot.put(mo, bus, n);
            housing.step(sum + mo);
            room.put(housing.outL * vd.bodyLevel, housing.outW * vd.bodyLevel, bus, n);
        }
    }
};

} // namespace locus
