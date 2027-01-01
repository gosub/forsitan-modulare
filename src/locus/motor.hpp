// locus - Motor, a port of Andy Farnell's advanced car engine patch
// (Designing Sound, practical 22 "Cars", ENGINES/engine003.pd).
//
// The signal flow is the patch's, block for block:
//   engine speed   a phasor at 30 Hz times the speed, one turn per engine
//                  cycle, behind a 250 ms glide (the patch's line~, its
//                  inertia)
//   fourstroke     four copies of the 1 / (1 + (k cos)^2) shaper on the
//                  phasor shifted by 3/4, 1/2, 1/4 and 0 of a cycle; k is
//                  2 + 3 (1 - speed), narrow and rich when slow; noise
//                  lowpassed twice at 20 Hz goes into two delay lines, read
//                  5, 10, 15 and 20 ms apart for the firing time (so a change
//                  in the mixture reaches the cylinders one after another)
//                  and at no delay for the pulse width
//   transmission   the phasor written into a delay line and read at three
//                  transmission delays, each wrapped at 4, 8 or 16 times the
//                  cycle to drive an overtone exciter: a parabolic wave
//                  restarted at a phase point of the drive, 12 p f cycles
//                  long, under the drive's complement, so a knock or clank
//                  on every turn
//   parabola       the delayed phasor through 3 (1 - 4 (x - 0.5)^2), the
//                  vibration of the whole engine
//   exhaust        the warping circular waveguide: four variable delays in a
//                  ring (e1a > e2a > e1b > e2b > back, the feedback on the
//                  last leg), the parabola entering at a, the overtones at b,
//                  c, d; the delay times are scaled by 0.5 + (1 - cos) w and
//                  0.5 + cos w, the cosine taken from the phasor at the warp
//                  delay and w the speed times the warp behind a 0.2 Hz
//                  lowpass, so the pipe is time-compressed and stretched once
//                  a cycle, a cheap FM for an overdriven tube; out through
//                  two 200 Hz highpasses
//   out            half the waveguide plus half the cylinders through a
//                  2 Hz highpass
// Pd's objects are reproduced as Pd computes them (lop~, hip~, vd~'s
// four-point interpolation, delread~'s whole-sample delay); the constants
// are the patch's, its sliders at their saved positions.
//
// Added for the module: the knobs and variants are the patch's own controls
// set differently (see Preset), the engine sits on a Spot, and an event marks
// the start of each engine cycle.
#pragma once

#include "engine.hpp"
#include "gens.hpp"

namespace locus {

struct Motor : Engine {
    const char* name() const override { return "Motor"; }
    const char* family() const override { return "City and machines"; }
    const char* amountLabel() const override { return "rpm"; }
    const char* paramLabel(int i) const override {
        static const char* l[4] = {"load", "cylinders", "exhaust", "rough"};
        return l[i];
    }
    int variantCount() const override { return 4; }
    const char* variantName(int v) const override {
        static const char* n[4] = {"Generator", "Idling car", "Marine diesel", "Two-stroke"};
        return n[v];
    }
    float trim() const override {
        static const float t[4] = {0.95f, 0.667f, 0.82f, 0.51f};
        return t[variant];
    }

    // Pd's lop~ and hip~ (0.44 and later), as Pd computes them
    struct PdLop {
        float c = 0.f, y = 0.f;
        void set(float sr, float hz) { c = std::min(1.f, std::max(0.f, kTwoPi * hz / sr)); }
        float step(float x) { y += c * (x - y); return y; }
        void reset() { y = 0.f; }
    };
    struct PdHip {
        // double state: a primed DC integrator is large
        double coef = 1.0, norm = 1.0, last = 0.0;
        void set(float sr, float hz) {
            coef = std::min(1.0, std::max(0.0, 1.0 - 2.0 * M_PI * hz / sr));
            norm = 0.5 * (1.0 + coef);
        }
        float step(float x) {
            double n = x + coef * last;
            double y = norm * (n - last);
            last = n;
            return (float)y;
        }
        // as if x had always been there, so a reset does not thump
        void prime(float x) { last = coef < 1.0 ? x / (1.0 - coef) : 0.0; }
        void reset() { last = 0.0; }
    };
    // delwrite~ with vd~ (four-point) and delread~ (whole samples) readers
    template <int N>
    struct Line {
        float buf[N];
        int w = 0;
        void clear() { std::memset(buf, 0, sizeof(buf)); w = 0; }
        void push(float x) { buf[w] = x; w = (w + 1) & (N - 1); }
        float at(int d) const { return buf[(w - 1 - d) & (N - 1)]; }
        // d in samples, at least one (the sample pushed last is d = 0)
        float vd(float d) const {
            d = clampf(d, 1.f, (float)(N - 4));
            int i = (int)d;
            float f = d - (float)i;
            float a = at(i - 1), b = at(i), c = at(i + 1), e = at(i + 2);
            float cb = c - b;
            return b + f * (cb - 0.1666667f * (1.f - f) * ((e - a - 3.f * cb) * f + (e + 2.f * a - 3.f * b)));
        }
    };

    // The patch's sliders. The Idling car is the patch as saved.
    struct Preset {
        float speedLo, speedHi;     // engine-speed at rpm 0 and 1
        int cyl;                    // cylinders in the sum at cylinders 0.5
        float mixCyl, mixPara;
        float td1, td2, td3;        // transmission delays, 0..1 = 0..100 ms
        float paraDelay, warpDelay; // 0..1 = 0..100 ms
        float warp, fb;
        float l1, l2, w1, w2;       // waveguide quadrants, 0..1 = 0..40 ms
        float ot[3][3];             // overtone 1..3: phase, freq, amp
        float jitter;               // the timing / width noise, 1 = the patch
        float factor;               // distance
        float gain;                 // level, so the variants sit together
    };
    static const Preset& preset(int v) {
        static const Preset p[4] = {
            // Generator: a set on a frame held near 1800 rpm (speed 0.5),
            // two cylinders, a short muffler, the frame shaking
            {0.35f, 0.7f, 2, 0.84f, 1.4f, 0.10f, 0.15f, 0.30f, 0.12f, 0.30f, 0.45f, 0.25f,
             0.20f, 0.38f, 0.25f, 0.18f,
             {{0.55f, 0.35f, 0.05f}, {0.30f, 0.45f, 0.12f}, {0.75f, 0.40f, 0.08f}}, 0.7f, 1.2f, 1.f},
            // Idling car: engine003.pd's sliders as saved (saved / 12700)
            {0.08f, 1.0f, 4, 10700.f / 12700, 11800.f / 12700, 1600.f / 12700, 2500.f / 12700, 4900.f / 12700,
             1800.f / 12700, 4300.f / 12700, 8000.f / 12700, 4100.f / 12700,
             3800.f / 12700, 7900.f / 12700, 4800.f / 12700, 3500.f / 12700,
             {{8200.f / 12700, 3500.f / 12700, 400.f / 12700},
              {3400.f / 12700, 5200.f / 12700, 1400.f / 12700},
              {9300.f / 12700, 4700.f / 12700, 1200.f / 12700}}, 1.f, 1.f, 1.f},
            // Marine diesel: slow, a long and live pipe, heavy knocks, a
            // rougher mixture
            {0.04f, 0.35f, 4, 0.9f, 0.7f, 0.25f, 0.40f, 0.60f, 0.20f, 0.45f, 0.5f, 0.55f,
             0.62f, 0.95f, 0.75f, 0.55f,
             {{0.60f, 0.45f, 0.10f}, {0.25f, 0.60f, 0.25f}, {0.70f, 0.55f, 0.20f}}, 1.6f, 1.3f, 1.f},
            // Two-stroke: one cylinder firing twice a cycle, fast, a short
            // tuned chamber that rings (book: the two-stroke uses its
            // exhaust as a tuned, deliberately amplified standing wave)
            {0.2f, 1.6f, 1, 1.0f, 0.5f, 0.08f, 0.12f, 0.20f, 0.10f, 0.25f, 0.9f, 0.68f,
             0.12f, 0.22f, 0.16f, 0.11f,
             {{0.50f, 0.40f, 0.04f}, {0.30f, 0.50f, 0.08f}, {0.70f, 0.45f, 0.06f}}, 1.2f, 0.9f, 1.f},
        };
        return p[v];
    }

    enum { kTd = 32768, kWg = 16384 };
    Line<kTd> td;           // the transmission delay line (the phasor)
    Line<kWg> e1a, e2a, e1b, e2b;
    Line<2048> jitA, jitB;  // the fuel-stream noise, read 5..20 ms apart
    PdLop jl1, jl2, warpLop;
    PdHip cylHip, aHip, outHip1, outHip2;
    Spot spot;

    int variant = 1;
    double phase = 0.0;
    float freq = 0.f, freqTarget = 0.f, freqStep = 0.f;
    int freqLeft = 0;
    float kLine = 5.f, kTarget = 5.f, kStep = 0.f;
    int kLeft = 0;
    // per block
    int nCyl = 4;
    float cylGain = 1.f, kMul = 1.f, otMul = 1.f, jitMul = 1.f;
    float warpTarget = 0.f, fb = 0.3f;
    float dLate = 64.f;
    float dTd[3], dPara = 0.f, dWarp = 0.f, dJit[4];
    float q[4]; // waveguide quadrants in samples at fm = 1
    float lastSpeed = -1.f;
    bool first = true;
    bool primed = false;
    float in = 0.f;     // the way into the exhaust, opened over 50 ms
    // the gas itself: a tear of noise at each firing, no two as strong
    Svf gasA, gasB;
    float fireK = 1.f, fireT = 1.f;

    void reset(Context& ctx, int var) override {
        variant = var;
        float sr = ctx.sr;
        Rng& rng = *ctx.rng;
        const Preset& p = preset(var);
        td.clear(); e1a.clear(); e2a.clear(); e1b.clear(); e2b.clear();
        jitA.clear(); jitB.clear();
        jl1.reset(); jl2.reset(); warpLop.reset();
        jl1.set(sr, 20.f); jl2.set(sr, 20.f);
        warpLop.set(sr, 0.2f);
        cylHip.reset(); aHip.reset(); outHip1.reset(); outHip2.reset();
        cylHip.set(sr, 2.f); aHip.set(sr, 30.f);
        outHip1.set(sr, 200.f); outHip2.set(sr, 200.f);
        spot.reset();
        spot.update(*ctx.space, rng.range(-0.5f, 0.5f), p.factor * rng.range(0.9f, 1.1f), true);
        phase = rng.uni();
        freq = freqTarget = 0.f; freqLeft = 0;
        kLine = kTarget = 5.f; kLeft = 0;
        float ms = sr * 0.001f;
        dTd[0] = p.td1 * 100.f * ms;
        dTd[1] = p.td2 * 100.f * ms;
        dTd[2] = p.td3 * 100.f * ms;
        dLate = 64.f * sr / 48000.f;
        dPara = p.paraDelay * 100.f * ms;
        dWarp = p.warpDelay * 100.f * ms;
        for (int i = 0; i < 4; i++) dJit[i] = 5.f * (i + 1) * ms;
        q[0] = p.w2 * 40.f * ms; // e1a, scaled by fm2
        q[1] = p.l1 * 40.f * ms; // e2a, fm1
        q[2] = p.w1 * 40.f * ms; // e1b, fm1
        q[3] = p.l2 * 40.f * ms; // e2b, fm2
        lastSpeed = -1.f;
        first = true;
        primed = false;
        // the pipe starts empty and answers late, after a change of engine
        // has faded in: let in at once, the knocks would come out as clicks
        in = 0.f;
        gasA.reset(); gasB.reset();
        float gk = variant == 3 ? 1.f : 0.5f;
        gasA.set(sr, 900.f * gk, 0.7f); gasB.set(sr, 2600.f * gk, 0.8f);
        fireK = fireT = 1.f;
    }

    void control(Context& ctx, const Controls& c) override {
        const Preset& p = preset(variant);
        float sr = ctx.sr;
        float speed = expmap(c.amount, p.speedLo, p.speedHi);
        // line~ over 250 ms on each new value, as the patch's message boxes;
        // the first value is taken at once
        if (std::fabs(speed - lastSpeed) > 1e-6f) {
            float f = 30.f * speed;
            float k = 2.f + 3.f * (1.f - std::min(speed, 1.f));
            if (first) {
                freq = freqTarget = f; kLine = kTarget = k;
                warpLop.y = speed * p.warp;
                freqLeft = kLeft = 0;
            } else {
                int n = (int)(0.25f * sr);
                freqTarget = f; freqStep = (f - freq) / n; freqLeft = n;
                kTarget = k; kStep = (k - kLine) / n; kLeft = n;
            }
            lastSpeed = speed;
        }
        first = false;
        // load: narrower cylinder pulses and harder knocks
        kMul = expmap(c.p[0], 0.5f, 2.f);
        otMul = expmap(c.p[0], 0.4f, 2.5f);
        // cylinders: how many of the patch's four are in the sum
        nCyl = std::min(4, std::max(1, p.cyl + (int)std::floor((c.p[1] - 0.5f) * 4.f + 0.5f)));
        cylGain = p.mixCyl * std::sqrt(4.f / nCyl);
        // exhaust: the waveguide's warp and feedback
        warpTarget = speed * p.warp * 2.f * c.p[2];
        fb = clampf(p.fb + 0.6f * (c.p[2] - 0.5f), 0.f, 0.9f);
        // rough: the fuel-stream noise
        float r = 2.f * c.p[3];
        jitMul = p.jitter * r * r;
    }

    // the overtone exciter: drive d, phase point ph, freq f, amp a
    static float overtone(float d, float env, float ph, float f, float a) {
        float ramp = (std::max(d, ph) - ph) / (1.f - ph);
        float w = ramp * 12.f * ph * f;
        w -= std::floor(w);
        w -= 0.5f;
        float par = 0.5f * (1.f - 4.f * w * w);
        return par * (1.f - env) * a * 12.f;
    }
    static float wrap(float x) { return x - std::floor(x); }

    void process(Context& ctx, Bus& bus) override {
        const Preset& p = preset(variant);
        Rng& rng = *ctx.rng;
        float isr = 1.f / ctx.sr;
        static const float gasK[4] = {0.08f, 0.07f, 0.08f, 0.5f};
        static const float off[4] = {0.75f, 0.5f, 0.25f, 0.f};
        const float* ot0 = p.ot[0];
        const float* ot1 = p.ot[1];
        const float* ot2 = p.ot[2];
        for (int n = 0; n < kBlock; n++) {
            if (freqLeft > 0) { freq += freqStep; if (--freqLeft == 0) freq = freqTarget; }
            if (kLeft > 0) { kLine += kStep; if (--kLeft == 0) kLine = kTarget; }
            float ph = (float)phase;
            phase += freq * isr;
            if (phase >= 1.0) { phase -= 1.0; bus.event[n] = 1; fireT = rng.range(1.f - std::min(0.8f, gasK[variant] * 0.9f * jitMul), 1.f); }
            if (!primed) {
                // the delay line holds the phasor's past, as if it had run
                for (int k = kTd - 1; k >= 1; k--) td.push(wrap(ph - k * freq * isr));
            }
            td.push(ph);

            // fourstroke engine
            float nz = jl2.step(jl1.step(rng.bi())) * jitMul;
            jitA.push(nz * 0.5f);
            jitB.push(nz * 10.f);
            float width = (kLine + jitB.vd(1.f)) * kMul;
            float cyl = 0.f;
            for (int i = 0; i < nCyl; i++) {
                float x = std::cos(kTwoPi * (ph + jitA.at((int)dJit[i]) - off[i])) * width;
                cyl += 1.f / (1.f + x * x);
            }
            if (!primed) cylHip.prime(cyl * cylGain);
            cyl = cylHip.step(cyl * cylGain);

            // the transmission paths
            float d2 = wrap(td.at((int)dTd[0]) * 8.f);
            float d1 = wrap(td.at((int)dTd[1]) * 16.f);
            float d3 = wrap(td.at((int)dTd[2]) * 4.f);
            // the patch's overtone 1 takes its envelope through s~ / r~, which
            // Pd runs a block (64 samples) late: the burst is cut off with a
            // step at each wrap of the drive, part of its sound
            float d1env = wrap(td.at((int)(dTd[1] + dLate)) * 16.f);
            float b = overtone(d1, d1env, ot0[0], ot0[1], ot0[2] * otMul);
            float cc = overtone(d2, d2, ot1[0], ot1[1], ot1[2] * otMul);
            float dd = overtone(d3, d3, ot2[0], ot2[1], ot2[2] * otMul);
            float px = td.at((int)dPara) - 0.5f;
            float a = 3.f * (1.f - 4.f * px * px) * p.mixPara;
            float wv = warpLop.step(warpTarget);
            float cw = std::cos(kTwoPi * td.at((int)dWarp));
            float fm1 = (1.f - cw) * wv + 0.5f;
            float fm2 = cw * wv + 0.5f;

            // the warping circular waveguide
            float v1 = e1a.vd(fm2 * q[0]);
            float v2 = e2a.vd(fm1 * q[1]);
            float v3 = e1b.vd(fm1 * q[2]);
            float v4 = e2b.vd(fm2 * q[3]);
            in = std::min(1.f, in + isr * 20.f);
            float s17 = v1 + b * in;
            float s15 = v2 + cc * in;
            float s20 = v3 + dd * in;
            if (!primed) { aHip.prime(a); primed = true; }
            e1a.push(aHip.step(a) * in + fb * v4);
            e2a.push(s17);
            e1b.push(s15);
            e2b.push(s20);
            float wg = outHip2.step(outHip1.step(s17 + v2 + s20 + v4));

            float y = 0.5f * (cyl + wg) * p.gain;
            if (gasK[variant] > 0.f) {
                fireK += 0.01f * (fireT - fireK);
                float w = rng.bi() * (0.12f + std::max(0.f, cyl)) * in;
                y = (y + (gasA.bpNorm(w) + 0.8f * gasB.bpNorm(w)) * gasK[variant] * (0.6f + 0.4f * otMul)) * fireK;
            }
            spot.put(y, bus, n);
        }
    }
};

} // namespace locus
