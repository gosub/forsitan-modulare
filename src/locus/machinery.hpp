// locus - Machinery. Clockwork is Farnell's clock (Designing Sound, chapter
// 43), re-implemented from the signal flow of the book's Pure Data patch;
// the patches are Andy Farnell's, none of their code is copied here. The
// four machine rooms are built here from the things a machine room is heard
// as, around the motor of his chapter 44.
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
// The machine rooms. An earlier version voiced every part of a machine with
// the clock's tick, tuned lower, and a factory came out as a room of
// pendulum clocks: a clock's tick is a click with narrow bands, and steel
// struck in a hall is not. So here each machine is made of what it is
// heard as:
//   clank     a blow on a machine is mostly noise: a burst in four broad
//             bands up to 8 kHz, the high ones gone in some hundredths of a
//             second, the low ones a little later, often struck twice
//   steel     what rings of it: a plate bolted to a frame, up to twelve
//             close, uneven modes that die in a few tenths of a second.
//             (They were the six modes of a free beam, ringing for one or
//             two seconds, which is a wind chime.) Only the hammered piece
//             rings out, high up. A strike adds to what is ringing, so a
//             part hit again does not click
//   thud      a heavy blow: three low plate modes (1, 1.6, 2.3 of 45-70 Hz)
//             and a dark burst
//   air       compressed air let out: noise through a wide band at 2.5-5
//             kHz, swelling in 5 ms, dying over a few hundred
//   whine     a hydraulic pump or a gearbox: a tone and two harmonics that
//             fall under load
//   motor     motor2.pd of chapter 44, as before: the hum of the drive
// and the rooms are those layered:
//   Factory   the drive's hum, two stamping presses on their own cycles
//             (a thud and a clank, then another), a conveyor's rollers, air let
//             out of the tooling, parts dropped into a steel bin
//   Workshop  a small motor, a hammer on steel in bursts of strokes, a
//             grinder that bites and lets go, a drill press, a bin, air
//   Pump      the motor, piston pumps (a thud per stroke, the valves
//             knocking, water gurgling through), a relief valve hissing,
//             the pipes knocking now and then
//   Press     a hydraulic press: the pump whines up as the ram loads, the
//             ram lands (a thud and a crash), the air goes out, the
//             whine sinks; a second press out of step, a conveyor, a bin
// Knobs: SPEED the motor's drive and every cycle's rate (half to twice);
// LOAD the motor's brush and tube (motor2's brush-level and tube-res) and
// how hard the blows land; POLY how many machines; IMPACT how hard the
// steel is struck and how long it rings; RATTLE the loose parts: second
// strikes after a blow, the conveyor's rattle.
#pragma once

#include "engine.hpp"
#include "gens.hpp"
#include "liquid.hpp"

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
        static const float t[5] = {1.3f, 2.f, 1.8f, 11.f, 0.85f};
        return t[variant];
    }
    enum { FACTORY, WORKSHOP, PUMP, CLOCKWORK, PRESS };
    enum { kMachines = 6, kClocks = 4, kBodyLen = 16384 };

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

    // ---- the machine rooms ------------------------------------------------

    // A struck part: up to six damped phasors. strike() adds to what rings.
    struct Modes {
        enum { kN = 12 };
        float zr[kN], zi[kN], rr[kN], ri[kN], g[kN], wt[kN], t60[kN];
        int n = 0;
        float level = 0.f;   // a rough magnitude, for skipping silence
        float dull = 0.6f;   // how fast a soft strike loses the high modes
        void tune(float sr, float f0, const float* ratio, int nm, float decay, float tilt, Rng& rng) {
            n = 0;
            for (int k = 0; k < nm && k < kN; k++) {
                float f = f0 * ratio[k] * (1.f + 0.012f * rng.bi());
                if (f > 0.42f * sr) break;
                float w = kTwoPi * f / sr;
                rr[k] = std::cos(w); ri[k] = std::sin(w);
                t60[k] = decay / (1.f + tilt * k);
                wt[k] = 1.f / std::pow(1.f + k, 0.7f);
                zr[k] = zi[k] = 0.f;
                n++;
            }
            level = 0.f;
            ring(sr, 1.f);
        }
        // a plate held in a frame: nm uneven modes from lo to hi Hz, no
        // one of them its pitch, all short
        void plate(float sr, float lo, float hi, int nm, float decay, Rng& rng) {
            n = 0;
            for (int k = 0; k < nm && k < kN; k++) {
                float f = lo * std::pow(hi / lo, (k + rng.range(0.1f, 0.9f)) / nm);
                if (f > 0.42f * sr) break;
                float w = kTwoPi * f / sr;
                rr[k] = std::cos(w); ri[k] = std::sin(w);
                t60[k] = decay * std::pow(lo / f, 0.35f) * rng.range(0.6f, 1.2f);
                wt[k] = rng.range(0.4f, 1.f);
                zr[k] = zi[k] = 0.f;
                n++;
            }
            dull = 0.25f;
            level = 0.f;
            ring(sr, 1.f);
        }
        // how long it rings, times its own decay
        void ring(float sr, float mul) {
            for (int k = 0; k < n; k++) g[k] = std::exp(-6.9f / (std::max(0.01f, t60[k] * mul) * sr));
        }
        // bright: 0 dull (the low modes only) .. 1 every mode at its weight
        void strike(float amp, float bright, Rng& rng) {
            for (int k = 0; k < n; k++) {
                float a = amp * wt[k] * std::pow(bright, dull * k) * rng.range(0.6f, 1.f);
                // the place struck moves the modes' signs
                zr[k] += rng.chance(0.5f) ? a : -a;
            }
            level = std::max(level, amp);
        }
        float step() {
            float y = 0.f;
            for (int k = 0; k < n; k++) {
                float nr = (zr[k] * rr[k] - zi[k] * ri[k]) * g[k];
                float ni = (zr[k] * ri[k] + zi[k] * rr[k]) * g[k];
                zr[k] = nr; zi[k] = ni;
                y += ni;
            }
            return y;
        }
        // once a block: the level, and silence skipped
        void tidy() {
            float m = 0.f;
            for (int k = 0; k < n; k++) m += std::fabs(zr[k]) + std::fabs(zi[k]);
            level = m;
            if (m < 1e-6f) for (int k = 0; k < n; k++) zr[k] = zi[k] = 0.f;
        }
        void reset() { for (int k = 0; k < kN; k++) zr[k] = zi[k] = 0.f; level = 0.f; }
    };

    // The blow itself: noise in four broad bands, each dying at its own pace.
    struct Clank {
        Svf bp[4];
        float e[4] = {}, k[4] = {}, tau[4] = {}, gain[4] = {};
        bool live = false;
        void tune(float sr, const float* hz, const float* ms, const float* g, Rng& rng) {
            for (int i = 0; i < 4; i++) {
                bp[i].set(sr, std::min(hz[i] * rng.range(0.8f, 1.25f), 0.42f * sr), 1.3f);
                tau[i] = ms[i] * 0.001f * rng.range(0.8f, 1.25f);
                gain[i] = g[i];
            }
            ring(sr, 1.f);
        }
        void ring(float sr, float mul) { for (int i = 0; i < 4; i++) k[i] = std::exp(-1.f / (tau[i] * mul * sr)); }
        void fire(float amp, float bright, Rng& rng) {
            for (int i = 0; i < 4; i++)
                e[i] = std::max(e[i], amp * gain[i] * std::pow(bright, 0.5f * i) * rng.range(0.6f, 1.f));
            live = true;
        }
        float step(Rng& rng) {
            float x = rng.bi(), y = 0.f;
            for (int i = 0; i < 4; i++) { y += bp[i].bpNorm(x * e[i]); e[i] *= k[i]; }
            return y;
        }
        void tidy() { if (live && e[0] + e[1] + e[2] + e[3] < 1e-5f) live = false; }
        void reset() { for (int i = 0; i < 4; i++) { bp[i].reset(); e[i] = 0.f; } live = false; }
    };

    enum Kind { STAMP, CONVEYOR, AIR, BIN, HAMMER, GRINDER, DRILL, PISTON, PIPES, PRESSRAM };

    struct Machine {
        int kind = STAMP;
        Spot spot;
        float az = 0.f, dist = 1.f, level = 1.f, rate = 1.f;
        float timer = 0.f, phase = 0.f;
        int count = 0;                 // strokes left in a burst
        Modes steel, low;
        Clank clank;
        float steelG = 1.f, clankG = 1.f;
        NoiseBurst contact, dark;
        OnePole contactLp, darkLp;
        float bounceIn = -1.f, bounceAmp = 0.f;
        // air
        Svf airBp;
        float airE = 0.f, airK = 0.f, airA = 0.f, airAtk = 0.f, airTarget = 0.f;
        // whine (hydraulics, gearbox, grinder, drill)
        float wPh = 0.f, wHz = 300.f, wTarget = 300.f, wAmp = 0.f, wAmpT = 0.f;
        Svf grit;
        // conveyor
        float rollPh = 0.f;
        // pump
        Pool<VdBubble, 8> bubs;
        int stage = 0;
        float stageT = 0.f;
        Walk drift;
    };

    Machine mach[kMachines];
    Motor motor;
    PdHip noiseHp;
    Spot motorSpot;
    Bed room;
    Svf roomBand;
    OnePole hallA[2], hallB[2]; // the hall's own air: ventilation and everything further off

    int variant = 0;
    float speed = 0.5f, load = 0.5f, poly = 0.5f, impact = 0.5f, rattle = 0.5f;
    float driveHz = 100.f, rateMul = 1.f, dscale = 1.f, hard = 0.5f;
    float brushLv = 0.333f, tubeRes = 0.127f, motorLevel = 0.2f, driveLo = 60.f, driveHi = 400.f;
    int active = 3;
    float ringNow = -1.f; // the ring the steel is set to; -1 after a reset
    bool fired = false;   // a blow landed this block: the event jack
    float srNow = 48000.f;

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

    Clock clk[kClocks];

    // the machines of each room, in the order POLY adds them
    static const int* layout(int v) {
        static const int f[kMachines] = {STAMP, CONVEYOR, AIR, BIN, STAMP, PIPES};
        static const int w[kMachines] = {HAMMER, GRINDER, DRILL, BIN, AIR, HAMMER};
        static const int p[kMachines] = {PISTON, PIPES, AIR, PISTON, BIN, PIPES};
        static const int r[kMachines] = {PRESSRAM, AIR, CONVEYOR, PRESSRAM, BIN, STAMP};
        return v == FACTORY ? f : v == WORKSHOP ? w : v == PUMP ? p : r;
    }

    void tuneMachine(Machine& m, float sr, Rng& rng) {
        static const float mid[4] = {450.f, 1400.f, 3600.f, 7500.f};
        static const float deep[4] = {220.f, 800.f, 2400.f, 6000.f};
        static const float high[4] = {900.f, 2200.f, 4600.f, 8000.f};
        auto clank = [&](const float* hz, float ms, float g0, float g1, float g2, float g3) {
            const float t[4] = {ms, 0.7f * ms, 0.45f * ms, 0.3f * ms}, g[4] = {g0, g1, g2, g3};
            m.clank.tune(sr, hz, t, g, rng);
        };
        // how much of a blow rings, how much is noise
        auto mix = [&](float ringing, float noise) { m.steelG = ringing; m.clankG = noise; };
        m.clankG = 0.f;
        static const float plate[3] = {1.f, 1.6f, 2.3f};
        switch (m.kind) {
        case STAMP:
            m.steel.plate(sr, rng.range(320.f, 450.f), 5000.f, 12, 0.3f, rng);
            clank(mid, 60.f, 1.f, 1.f, 0.9f, 0.7f); mix(0.25f, 1.f);
            m.low.tune(sr, rng.range(48.f, 66.f), plate, 3, 0.35f, 0.8f, rng);
            m.rate = rng.range(0.5f, 0.9f);
            break;
        case PRESSRAM:
            m.steel.plate(sr, rng.range(180.f, 260.f), 3500.f, 12, 0.5f, rng);
            clank(deep, 100.f, 1.f, 1.f, 0.8f, 0.5f); mix(0.25f, 1.f);
            m.low.tune(sr, rng.range(40.f, 55.f), plate, 3, 0.5f, 0.7f, rng);
            m.rate = rng.range(0.15f, 0.25f);
            m.wHz = rng.range(180.f, 260.f);
            m.wTarget = 0.8f;
            m.wAmpT = 0.12f;  // the pump idles between strokes
            break;
        case BIN:
            m.steel.plate(sr, rng.range(700.f, 1100.f), 7500.f, 12, 0.35f, rng);
            clank(high, 22.f, 0.7f, 1.f, 1.f, 0.7f); mix(0.3f, 0.8f);
            m.low.tune(sr, rng.range(90.f, 140.f), plate, 3, 0.25f, 0.8f, rng);
            m.rate = rng.range(0.15f, 0.35f);
            break;
        case HAMMER:
            m.steel.plate(sr, rng.range(1500.f, 2100.f), 8000.f, 9, 0.45f, rng);
            clank(high, 14.f, 0.8f, 1.f, 1.f, 0.8f); mix(0.5f, 1.f);
            m.low.tune(sr, rng.range(110.f, 160.f), plate, 3, 0.12f, 0.8f, rng);
            m.rate = rng.range(0.12f, 0.25f);
            break;
        case PIPES:
            m.steel.plate(sr, rng.range(180.f, 300.f), 1900.f, 9, 0.25f, rng);
            clank(deep, 25.f, 1.f, 0.8f, 0.5f, 0.2f); mix(0.4f, 0.7f);
            m.low.tune(sr, rng.range(70.f, 100.f), plate, 3, 0.2f, 0.8f, rng);
            m.rate = rng.range(0.08f, 0.2f);
            break;
        case PISTON:
            m.steel.plate(sr, rng.range(500.f, 700.f), 4000.f, 8, 0.1f, rng);
            clank(mid, 15.f, 0.7f, 0.8f, 0.5f, 0.3f); mix(0.5f, 0.6f);
            m.low.tune(sr, rng.range(45.f, 60.f), plate, 3, 0.22f, 0.8f, rng);
            m.rate = rng.range(0.8f, 1.3f);
            break;
        case CONVEYOR:
            m.steel.plate(sr, rng.range(700.f, 1000.f), 5000.f, 8, 0.1f, rng);
            clank(mid, 15.f, 0.7f, 0.8f, 0.6f, 0.4f); mix(0.6f, 0.6f);
            m.low.tune(sr, rng.range(80.f, 120.f), plate, 3, 0.1f, 0.8f, rng);
            m.rate = rng.range(5.f, 8.f);
            break;
        case GRINDER:
            m.wHz = rng.range(2600.f, 3400.f);
            m.wTarget = 1.f;
            m.grit.set(sr, 4500.f, 0.7f);
            m.rate = rng.range(0.1f, 0.2f);
            break;
        case DRILL:
            m.wHz = rng.range(900.f, 1300.f);
            m.wTarget = 1.f;
            m.grit.set(sr, 2500.f, 1.2f);
            m.rate = rng.range(0.06f, 0.12f);
            break;
        case AIR:
            m.rate = rng.range(0.1f, 0.25f);
            break;
        }
        m.contactLp.setFreq(sr, 3000.f);
        m.darkLp.setFreq(sr, 300.f);
    }

    void reset(Context& ctx, int var) override {
        variant = var;
        float sr = ctx.sr;
        srNow = sr;
        Rng& rng = *ctx.rng;
        ringNow = -1.f;
        fired = false;
        noiseHp.reset();
        noiseHp.set(sr, 200.f);
        room.reset();
        room.update(*ctx.space, 1.4f, 1.f);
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
            static const float azs[kMachines] = {-0.5f, 0.45f, 0.05f, -0.8f, 0.8f, -0.2f};
            static const float fac[kMachines] = {1.f, 1.2f, 1.1f, 1.5f, 1.7f, 2.f};
            const int* lay = layout(variant);
            for (int i = 0; i < kMachines; i++) {
                Machine& m = mach[i];
                m.kind = lay[i];
                m.steel.reset(); m.low.reset(); m.clank.reset();
                m.contact.e = 0.f; m.contact.tone.reset(); m.dark.e = 0.f; m.dark.tone.reset();
                m.contactLp.reset(); m.darkLp.reset();
                m.bounceIn = -1.f;
                m.airBp.reset(); m.airE = m.airA = m.airTarget = 0.f;
                m.airBp.set(sr, rng.range(2500.f, 4500.f), 0.9f);
                m.wPh = 0.f; m.wAmp = m.wAmpT = 0.f;
                m.grit.reset();
                m.rollPh = rng.uni();
                m.bubs.clear();
                m.stage = 0; m.stageT = 0.f;
                m.drift.x = 0.f; m.drift.tau = 2.f;
                m.count = 0;
                tuneMachine(m, sr, rng);
                m.phase = rng.uni();
                m.timer = rng.range(0.1f, 1.5f);
                m.az = azs[i] + rng.range(-0.08f, 0.08f);
                m.dist = fac[i] * rng.range(0.9f, 1.1f);
                m.level = 1.f;
                m.spot.reset();
                m.spot.update(*ctx.space, m.az, m.dist, true);
            }
            // the drive: a big slow motor in the factory, a small fast one
            // in the shop, a pump motor, the press's hydraulic pump motor
            static const float lo[5] = {60.f, 300.f, 40.f, 0.f, 50.f};
            static const float hi[5] = {400.f, 2000.f, 250.f, 0.f, 300.f};
            static const float lv[5] = {0.5f, 0.3f, 0.6f, 0.f, 0.45f};
            driveLo = lo[variant]; driveHi = hi[variant]; motorLevel = lv[variant];
            motor.ph = rng.uni();
            motor.osc = 0.f;
            motor.init(sr);
            motorSpot.reset();
            motorSpot.update(*ctx.space, rng.range(-0.2f, 0.2f), 1.3f, true);
            roomBand.reset();
            for (int k = 0; k < 2; k++) {
                hallA[k].reset(); hallB[k].reset();
                hallA[k].setFreq(sr, 450.f); hallB[k].setFreq(sr, 3500.f);
            }
            roomBand.set(sr, 160.f, 0.7f);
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
        Rng& rng = *ctx.rng;
        float dt = kBlock / sr;
        // motor2's max-speed is the drive rate; load drags it
        driveHz = expmap(speed, driveLo, driveHi) * (1.f - 0.08f * load);
        rateMul = expmap(speed, 0.5f, 2.f);
        hard = clampf(0.25f + 0.75f * impact, 0.f, 1.f);
        // brush-level 0.333 and tube-res 0.127 at the centre
        brushLv = 0.333f * expmap(load, 0.35f, 2.8f) / 0.99f;
        tubeRes = 0.127f * expmap(load, 0.4f, 2.5f);
        active = 1 + (int)(poly * (kMachines - 1) + 0.5f);
        // harder struck, the steel rings longer
        float ring = expmap(impact, 0.5f, 2.f);
        if (std::fabs(ring - ringNow) > 1e-4f) {
            ringNow = ring;
            for (Machine& m : mach) { m.steel.ring(sr, ring); if (m.clankG > 0.f) m.clank.ring(sr, std::sqrt(ring)); }
        }
        for (int i = 0; i < kMachines; i++) {
            Machine& m = mach[i];
            m.level = i == 0 ? 1.f : clampf(poly * (kMachines - 1) + 1.f - i, 0.f, 1.f);
            m.steel.tidy(); m.low.tidy(); m.clank.tidy();
            for (int b = 0; b < m.bubs.size(); b++) if (m.bubs.v[b].on) m.bubs.v[b].tidy();
            m.drift.step(rng, dt);
            if (i < active) schedule(ctx, m, dt);
            m.spot.update(*ctx.space, m.az, m.dist);
        }
        room.update(*ctx.space, 1.4f, 1.f);
    }

    // a blow: the steel rings, the low body thuds, the contact cracks; a
    // loose part may strike again a moment later
    void blow(Context& ctx, Machine& m, float amp, float low) {
        Rng& rng = *ctx.rng;
        float sr = ctx.sr;
        float a = amp * m.level * expmap(load, 0.6f, 1.5f);
        if (a > 0.5f) fired = true;
        m.steel.strike(0.5f * a, hard, rng);
        if (m.clankG > 0.f) m.clank.fire(a, hard, rng);
        if (low > 0.f) {
            m.low.strike(low * a, 0.6f, rng);
            m.dark.fire(sr, rng.range(4.f, 9.f), 0.8f * low * a, 400.f, false);
        }
        m.contactLp.setFreq(sr, 1500.f + 5000.f * hard);
        m.contact.fire(sr, rng.range(0.3f, 1.2f), 0.5f * a * hard, 8000.f, false);
        if (rng.chance(0.15f + 0.7f * rattle)) {
            m.bounceIn = rng.range(0.04f, 0.14f) * sr;
            m.bounceAmp = 0.25f * amp * rng.range(0.4f, 1.f);
        }
    }

    void hiss(Machine& m, float amp, float atk, float dec, float sr) {
        m.airTarget = amp * m.level;
        m.airAtk = 1.f / (atk * sr);
        m.airK = std::exp(-6.9f / (dec * sr));
        m.airA = 0.f;
        m.airE = 0.f;
    }

    // what each machine does next, at control rate
    void schedule(Context& ctx, Machine& m, float dt) {
        Rng& rng = *ctx.rng;
        float sr = ctx.sr;
        float r = m.rate * rateMul;
        m.timer -= dt;
        switch (m.kind) {
        case STAMP:
            if (m.timer <= 0.f) {
                m.timer = 1.f / r * rng.range(0.97f, 1.03f);
                blow(ctx, m, 1.f, 1.f);
                // the die lands, then the sheet or the stop: seldom one blow
                m.count = 1 + rng.below(2);
                m.bounceIn = rng.range(0.03f, 0.1f) * sr;
                m.bounceAmp = rng.range(0.4f, 0.8f);
                if (rng.chance(0.3f)) hiss(m, 0.25f, 0.005f, 0.25f, sr);
            }
            break;
        case PRESSRAM:
            // 0 rest, 1 loading (the whine rises), 2 the ram lands, 3 return
            m.stageT += dt;
            if (m.stage == 0 && m.timer <= 0.f) { m.stage = 1; m.stageT = 0.f; m.wAmpT = 1.f; }
            if (m.stage == 1) {
                float u = std::min(1.f, m.stageT / 1.4f);
                m.wTarget = lerpf(1.f, 1.45f, u);
                if (m.stageT >= 1.4f / std::sqrt(rateMul)) {
                    blow(ctx, m, 1.3f, 1.4f);
                    m.stage = 2; m.stageT = 0.f;
                    m.wTarget = 0.7f;
                }
            } else if (m.stage == 2 && m.stageT > 0.35f) {
                hiss(m, 0.6f, 0.004f, 0.6f, sr);
                m.stage = 3; m.stageT = 0.f;
                m.wAmpT = 0.35f; m.wTarget = 0.9f;
            } else if (m.stage == 3 && m.stageT > 1.f) {
                m.stage = 0; m.wAmpT = 0.12f; m.wTarget = 0.8f;
                m.timer = 1.f / r * rng.range(0.8f, 1.2f);
            }
            break;
        case BIN:
        case PIPES:
            if (m.timer <= 0.f) {
                m.timer = rng.expo(1.f / r);
                int k = m.kind == BIN ? 1 + rng.below(3) : 1;
                m.count = k - 1;
                blow(ctx, m, rng.range(0.4f, 1.f), m.kind == BIN ? 0.3f : 0.5f);
                if (m.count > 0) { m.bounceIn = rng.range(0.06f, 0.2f) * sr; m.bounceAmp = rng.range(0.3f, 0.8f); }
            }
            break;
        case HAMMER:
            // bursts of strokes, a pause to look, again
            if (m.timer <= 0.f) {
                if (m.count <= 0) {
                    m.count = 3 + rng.below(8);
                    m.timer = rng.range(1.f, 4.f) / rateMul;
                } else {
                    m.count--;
                    blow(ctx, m, rng.range(0.7f, 1.f), 0.4f);
                    m.timer = rng.range(0.38f, 0.5f) / std::sqrt(rateMul);
                }
            }
            break;
        case PISTON:
            if (m.timer <= 0.f) {
                m.timer = 1.f / r;
                // the stroke: a thud, the valve knocking after it
                blow(ctx, m, 0.5f, 1.f);
                m.bounceIn = rng.range(0.05f, 0.09f) * sr / std::sqrt(rateMul);
                m.bounceAmp = 0.5f;
                // water through the valve
                int nb = 2 + rng.below(4);
                for (int b = 0; b < nb; b++) {
                    VdBubble* v = m.bubs.grab(8);
                    float rr = bubbleRadius(rng, 2.f, 8.f, 1.5f);
                    if (!v->fire(sr, rr, 0.12f, 0.03f * std::sqrt(rr) * m.level, 0, (int)(rng.range(0.f, 0.15f) * sr))) v->on = false;
                }
            }
            break;
        case CONVEYOR:
            break;
        case GRINDER:
        case DRILL:
            // it bites and lets go: on, the tone sinks under the load
            if (m.timer <= 0.f) {
                if (m.wAmpT > 0.5f) { m.wAmpT = 0.f; m.timer = rng.range(1.5f, 5.f) / rateMul; }
                else { m.wAmpT = 1.f; m.timer = rng.range(1.f, 4.f); }
            }
            m.wTarget = m.wAmpT > 0.5f ? 1.f - (m.kind == GRINDER ? 0.12f : 0.2f) * load * (0.6f + 0.4f * std::exp(0.3f * m.drift.x)) : 1.f;
            break;
        case AIR:
            if (m.timer <= 0.f) {
                m.timer = rng.expo(1.f / r);
                hiss(m, rng.range(0.4f, 0.9f), rng.range(0.004f, 0.03f), rng.range(0.2f, 0.9f), sr);
            }
            break;
        }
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
        float dInc = driveHz * isr, oInc = 178.f * isr;
        float wk = 1.f - std::exp(-1.f / (0.15f * sr));
        if (fired) { bus.event[0] = 1; fired = false; }
        for (int n = 0; n < kBlock; n++) {
            float white = rng.bi();
            float lowSum = 0.f;
            for (int i = 0; i < active; i++) {
                Machine& m = mach[i];
                float y = 0.f;
                if (m.bounceIn >= 0.f) {
                    m.bounceIn -= 1.f;
                    if (m.bounceIn < 0.f) {
                        m.steel.strike(0.5f * m.bounceAmp * m.level, hard * 0.8f, rng);
                        if (m.clankG > 0.f) m.clank.fire(m.bounceAmp * m.level, hard, rng);
                        m.contact.fire(sr, 0.4f, 0.3f * m.bounceAmp * m.level * hard, 8000.f, false);
                        if (m.count > 0) {
                            m.count--;
                            m.bounceIn = rng.range(0.05f, 0.18f) * sr;
                            m.bounceAmp *= rng.range(0.4f, 0.8f);
                        }
                    }
                }
                if (m.steel.level > 1e-6f) y += m.steel.step() * 0.35f * m.steelG;
                if (m.clank.live) y += m.clank.step(rng) * m.clankG;
                if (m.low.level > 1e-6f) { float l = m.low.step(); y += l * 0.9f; lowSum += l; }
                if (m.contact.e > 1e-4f) y += m.contactLp.lp(m.contact.step(rng));
                if (m.dark.e > 1e-4f) y += m.darkLp.lp(m.dark.step(rng)) * 2.f;
                if (m.airTarget > 0.f) {
                    if (m.airAtk > 0.f) { m.airE += m.airAtk; if (m.airE >= 1.f) { m.airE = 1.f; m.airAtk = 0.f; } }
                    else m.airE *= m.airK;
                    y += m.airBp.bpNorm(rng.bi()) * m.airE * m.airTarget * 0.35f;
                    if (m.airAtk == 0.f && m.airE < 1e-4f) m.airTarget = 0.f;
                }
                switch (m.kind) {
                case PRESSRAM: case GRINDER: case DRILL: {
                    // the whine: a tone and two harmonics, gliding
                    m.wAmp += wk * (m.wAmpT * m.level - m.wAmp);
                    float ratio = m.wTarget;
                    m.wPh += m.wHz * ratio * (1.f + 0.004f * m.drift.x) * isr;
                    m.wPh -= (float)(int)m.wPh;
                    if (m.wAmp > 1e-4f) {
                        float s1 = std::sin(kTwoPi * m.wPh), s2 = std::sin(2.f * kTwoPi * m.wPh), s3 = std::sin(3.f * kTwoPi * m.wPh);
                        float tone = s1 + 0.4f * s2 + 0.2f * s3;
                        float lv = m.kind == PRESSRAM ? 0.05f : 0.035f;
                        y += tone * m.wAmp * lv;
                        if (m.kind != PRESSRAM) {
                            // the bite: grit, rough with the load
                            float bite = m.wTarget < 0.99f ? 1.f : 0.25f;
                            y += m.grit.bpNorm(white) * m.wAmp * bite * (0.05f + 0.1f * load) * (1.f + 0.6f * s1);
                        }
                    }
                    break;
                }
                case CONVEYOR: {
                    // rollers: soft knocks at the rollers' rate, a rumble, a rattle
                    float rr = m.rate * rateMul;
                    m.rollPh += rr * isr;
                    if (m.rollPh >= 1.f) {
                        m.rollPh -= 1.f;
                        m.steel.strike(0.05f * m.level * rng.range(0.5f, 1.f), 0.5f, rng);
                        m.low.strike(0.12f * m.level * rng.range(0.6f, 1.f), 0.5f, rng);
                        m.clank.fire(0.08f * m.level, 0.5f, rng);
                    }
                    if (rng.uni() < (200.f + 1500.f * rattle) * isr)
                        m.contact.fire(sr, 0.3f, 0.12f * rattle * m.level * rng.range(0.3f, 1.f), 8000.f, false);
                    break;
                }
                case PISTON: {
                    for (int b = 0; b < m.bubs.size(); b++) if (m.bubs.v[b].on) y += m.bubs.v[b].step();
                    break;
                }
                default: break;
                }
                m.spot.put(y, bus, n);
            }
            // motor2: (rotor + stator + tube * tube-res) * volume
            float mo = motor.step(dInc, oInc, white, brushLv, 0.714f, 0.635f, tubeRes) * 0.238f * motorLevel;
            motorSpot.put(mo, bus, n);
            // the hall answers the low blows
            float rb = roomBand.bp(lowSum) * 0.3f;
            // and is never silent: a broad roar under the machines
            static const float hallK[5] = {0.17f, 0.04f, 0.06f, 0.f, 0.09f};
            float hg = hallK[variant] * (0.6f + 0.8f * poly);
            float h0 = hallB[0].lp(rng.bi()), h1 = hallB[1].lp(rng.bi());
            h0 = hallA[0].lp(h0) * 1.4f + h0 * 0.45f;
            h1 = hallA[1].lp(h1) * 1.4f + h1 * 0.45f;
            room.put(rb + h0 * hg, h1 * hg - rb, bus, n);
        }
    }
};

} // namespace locus
