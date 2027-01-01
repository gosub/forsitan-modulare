// locus - Fan, a port of Andy Farnell's ventilation system (Designing
// Sound, practical 23 "Fans", FAN/fan5.pd: "a full ventilation system with
// pipe simulation and shutdown effect").
//
// The signal flow is the patch's:
//   speed    the main speed behind a 0.1 Hz lowpass (the patch's lop~, the
//            fan's inertia), into a phasor, one cycle a turn
//   fan      the pulse 1 / (1 + (w cos)^2), one per blade passing (the
//            patch's cosine gives two a turn, its two blades); noise through
//            a band pass at 700 Hz, Q 1, modulated by the pulse and mixed
//            under it (0.4 times the fan-noise level)
//   motor    the rotor turns at 20 times the fan (motor-ratio): the rotor
//            is its phase to the fourth power gating a constant plus brush
//            noise (a band pass at 4 kHz), the stator 1 / (1 + cos^2) at
//            twice the rotor, less a half; both under the motor level
//   pipe     fan and motor into two delay lines, a (22 ms) and b (70 ms),
//            each fed back into both, 0.3 from a and 0.499 from b; what is
//            heard is b's feedback, the fan only through the pipe
// Pd's objects are reproduced as Pd computes them (lop~, bp~, delread~'s
// whole-sample delay); the constants are the patch's loadbang preset.
//
// Added for the module: a DC blocker on the output (the pulses are all
// positive, the patch's output sits well off zero); the number of blades
// (the cosine runs at half the blade count a turn, so two blades is the
// patch); the variants as other settings of the patch's own controls; the
// fan on a Spot. A reset starts at speed: the patch's spin-up from zero is
// heard when SPEED moves.
#pragma once

#include "engine.hpp"
#include "gens.hpp"

namespace locus {

struct Fan : Engine {
    const char* name() const override { return "Fan"; }
    const char* family() const override { return "City and machines"; }
    const char* amountLabel() const override { return "speed"; }
    const char* paramLabel(int i) const override {
        static const char* l[4] = {"blades", "turbul", "duct", "width"};
        return l[i];
    }
    int variantCount() const override { return 4; }
    const char* variantName(int v) const override {
        static const char* n[4] = {"Fan", "Air conditioner", "Duct", "Extractor"};
        return n[v];
    }
    float trim() const override {
        static const float t[4] = {2.67f, 11.5f, 1.9f, 9.f};
        return t[variant];
    }

    // Pd's lop~
    struct PdLop {
        float c = 0.f, y = 0.f;
        void set(float sr, float hz) { c = std::min(1.f, std::max(0.f, kTwoPi * hz / sr)); }
        float step(float x) { y += c * (x - y); return y; }
    };
    // delwrite~ / delread~ (whole samples)
    template <int N>
    struct Line {
        float buf[N];
        int w = 0;
        void clear() { std::memset(buf, 0, sizeof(buf)); w = 0; }
        void push(float x) { buf[w] = x; w = (w + 1) & (N - 1); }
        float at(int d) const { return buf[(w - 1 - std::min(std::max(d, 0), N - 1)) & (N - 1)]; }
    };

    // The patch's controls (fan5.pd's loadbang message for the Fan).
    struct Preset {
        float speedLo, speedHi; // main-speed at SPEED 0 and 1, turns a second
        int blades;             // index into bladeCount at BLADES 0.5
        float width;            // fan-pulsewidth at WIDTH 0.5
        float fanNoise, noiseHz, fanLevel;
        float motorRatio, motorLevel, brush, rotor, stator;
        float aMs, fbA, bMs, fbB; // the pipe
        float factor;           // distance
        float airHz, airLevel;  // the air it moves, heard beside the pipe
        float tone, stir;       // the blades' own tone, and how far they stir the air
        float hum, rumble;      // a compressor: its mains hum, and the box shaking
    };
    static const Preset& preset(int v) {
        static const Preset p[4] = {
            // Fan: the patch's preset (main-speed 22, two blades, width 4,
            // fan-noise 0.2, fan-level 0.5, motor 20 / 0.2 / 0.05 / 0.1 /
            // 0.3, pipe 22 ms 0.3, 70 ms 0.499)
            {11.f, 44.f, 1, 4.f, 0.2f, 700.f, 0.5f, 20.f, 0.2f, 0.05f, 0.1f, 0.3f, 22.f, 0.3f, 70.f, 0.499f, 0.8f, 320.f, 0.09f, 1.f, 1.f, 0.f, 0.f},
            // Air conditioner: after recordings, a steady rush of air out of
            // a box, a compressor's mains hum under it and only a trace of
            // the three slow blades: with their tone as strong as a fan's it
            // was an engine idling
            {6.f, 24.f, 2, 3.f, 0.3f, 500.f, 0.5f, 25.f, 0.03f, 0.08f, 0.1f, 0.4f, 13.f, 0.3f, 31.f, 0.4f, 1.f, 500.f, 0.055f, 0.12f, 0.2f, 0.0045f, 0.05f},
            // Duct: the fan far up a long ventilation duct, the pipe live
            {10.f, 40.f, 3, 5.f, 0.25f, 600.f, 0.5f, 20.f, 0.2f, 0.05f, 0.1f, 0.3f, 37.f, 0.35f, 150.f, 0.5f, 1.f, 250.f, 0.10f, 1.f, 1.f, 0.f, 0.f},
            // Extractor: small and fast behind a grille, a short housing,
            // the motor geared lower
            {20.f, 80.f, 4, 6.f, 0.35f, 1200.f, 0.5f, 12.f, 0.25f, 0.1f, 0.1f, 0.3f, 9.f, 0.25f, 26.f, 0.35f, 0.8f, 800.f, 0.045f, 1.f, 1.f, 0.f, 0.f},
        };
        return p[v];
    }
    static int bladeCount(int i) {
        static const int k[9] = {1, 2, 3, 4, 5, 6, 7, 8, 10};
        return k[std::min(std::max(i, 0), 8)];
    }

    enum { kA = 16384, kB = 65536 };
    Line<kA> la;
    Line<kB> lb;
    PdLop speedLop;
    PdBp fanBand, brushBand;
    OnePole airA, airB, boxLp;
    float humPh = 0.f;
    float airG = 0.f;
    DcBlock dc;
    Spot spot;

    int variant = 0;
    double phase = 0.0;
    float speedTarget = 22.f;
    float halfBlades = 1.f, width = 4.f, fanNoise = 0.2f, fbA = 0.3f, fbB = 0.499f;
    int dA = 1056, dB = 3360;
    float fba = 0.f, fbb = 0.f;
    float in = 0.f;     // the way into the pipe, opened over 20 ms
    bool first = true;

    void reset(Context& ctx, int var) override {
        variant = var;
        float sr = ctx.sr;
        Rng& rng = *ctx.rng;
        const Preset& p = preset(var);
        la.clear(); lb.clear();
        speedLop.set(sr, 0.1f);
        speedLop.y = 0.f;
        fanBand.reset(); brushBand.reset();
        fanBand.set(sr, p.noiseHz, 1.f);
        brushBand.set(sr, 4000.f, 1.f);
        airA.reset(); airB.reset(); boxLp.reset(); boxLp.setFreq(sr, 110.f); humPh = rng.uni();
        airA.setFreq(sr, p.airHz); airB.setFreq(sr, 4.f * p.airHz);
        dc = DcBlock();
        dc.setSampleRate(sr);
        spot.reset();
        spot.update(*ctx.space, rng.range(-0.4f, 0.4f), p.factor * rng.range(0.9f, 1.1f), true);
        phase = rng.uni();
        dA = std::max(1, (int)(p.aMs * 0.001f * sr));
        dB = std::max(1, (int)(p.bMs * 0.001f * sr));
        fba = fbb = 0.f;
        // the pipe holds the sound back longer than a change of engine takes
        // to fade in: let in at once, its front would come out as a click
        in = 0.f;
        first = true;
    }

    void control(Context&, const Controls& c) override {
        const Preset& p = preset(variant);
        speedTarget = expmap(c.amount, p.speedLo, p.speedHi);
        if (first) { speedLop.y = speedTarget; first = false; }
        int idx = p.blades + (int)std::floor((c.p[0] - 0.5f) * 6.f + 0.5f);
        halfBlades = 0.5f * bladeCount(idx);
        float t = 2.f * c.p[1];
        fanNoise = p.fanNoise * t * std::sqrt(t);
        airG = p.airLevel * t * std::sqrt(t);
        float d = 0.4f + 1.2f * c.p[2];
        fbA = p.fbA * d;
        fbB = p.fbB * d;
        // both lines feed both: the loop gain is their sum, kept under one
        float sum = fbA + fbB;
        if (sum > 0.92f) { fbA *= 0.92f / sum; fbB *= 0.92f / sum; }
        width = expmap(c.p[3], 0.25f, 4.f) * p.width;
    }

    void process(Context& ctx, Bus& bus) override {
        const Preset& p = preset(variant);
        Rng& rng = *ctx.rng;
        float isr = 1.f / ctx.sr;
        for (int n = 0; n < kBlock; n++) {
            float sp = speedLop.step(speedTarget);
            float ph = (float)phase;
            phase += sp * isr;
            phase -= std::floor(phase);

            // the fan
            float cs = std::cos(kTwoPi * ph * halfBlades) * width;
            float pulse = 1.f / (1.f + cs * cs);
            float fan = (p.tone * pulse + 0.4f * pulse * fanBand.step(rng.bi()) * fanNoise) * p.fanLevel;

            // the motor
            float d = ph * p.motorRatio;
            d -= std::floor(d);
            float d2 = d * d;
            float rotor = (p.rotor + brushBand.step(rng.bi()) * p.brush) * d2 * d2;
            float c2 = std::cos(kTwoPi * (2.f * d - std::floor(2.f * d)));
            float stator = (1.f / (1.f + c2 * c2) - 0.5f) * p.stator;
            float x = fan + (rotor + stator) * p.motorLevel;

            // the pipe
            float ra = la.at(dA), rb = lb.at(dB);
            fba = fbA * ra;
            fbb = fbB * rb;
            in = std::min(1.f, in + isr * 50.f);
            la.push(x * in + fba + fbb);
            lb.push(fba + fbb);

            // the air itself: a broad breath which the blades stir
            float w = airB.lp(rng.bi());
            float air = (airA.lp(w) + 0.12f * w) * (1.f + p.stir * (0.5f * pulse - 0.25f)) * airG * in;
            air *= std::sqrt(sp / (0.5f * (p.speedLo + p.speedHi)));
            if (p.hum > 0.f) {
                // the compressor: the iron pulls twice a mains cycle, 100 Hz
                // and what is over it, and shakes the sheet metal
                humPh += 100.f * isr; humPh -= (float)(int)humPh;
                float a = kTwoPi * humPh;
                air += in * (p.hum * (std::sin(a) + 0.4f * std::sin(2.f * a) + 0.3f * std::sin(3.f * a + 1.f) + 0.12f * std::sin(5.f * a + 2.f))
                             + p.rumble * boxLp.lp(rng.bi()));
            }
            spot.put(dc.step(fbb) + air, bus, n);
        }
    }
};

} // namespace locus
