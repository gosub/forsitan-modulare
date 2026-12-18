// locus - Creak, after Farnell chapter 32 (creaking): a port of his
// Pure Data patch doorcreaker.pd and its dfbef.pd delay element, from the
// book's code archive.
//
// One heavy door, voiced as the patch voices it:
//   force      the patch's one slider, the force on the door, here moved by
//              the door's swing; `line` over 100 ms gives the mover its mass
//   stickslip  a metronome runs while the lagged force is over 0.3; its
//              period is 3 ms + 60 ms (1 - force) plus a random part up to
//              6 ms (1 - force), drawn at every tick for the next one. At
//              each tick the time since the last one, capped at 100 ms and
//              normalised, is square-rooted: n. A vline~ jumps to
//              sqrt(n + 0.1), falls to 0 in n milliseconds, and is squared
//   wood       the formant bank: bp~ at 62.5, 125, 250, 395, 560, 790 Hz,
//              Q 1, 1, 2, 2, 3, 3, plus 0.2 of the pulse straight through
//   panel      the square panel: eight dfbef delays in parallel (4.52, 5.06,
//              6.27, 8, 5.48, 7.14, 10.12, 16 ms, each fed back by 0.05),
//              summed into hip~ 125, and * 0.2 out
// The book: "for different sized doors ... you should recalculate the
// resonator and formant characteristics", which SIZE, MATERIAL and DAMPING
// do; at their centres the door is the patch's own numbers.
// Added, not in the patch: the swing that moves the force. A door is
// pushed open, slows to a stop, waits, and is swung shut, where it hits the
// frame and the latch clicks. The force follows the door's speed: the
// slips start once it moves, tick faster as it gathers speed and space out
// as it slows, when the hinge also holds through some of the patch's ticks,
// so the first and last slips come one by one. The patch's slider at the
// door's top speed is about 0.57, not the patch's 0.7 squeal: ticks some
// 30 ms apart, a heavy door's groan.
// The hinge binds a little more at some angles than at others, the same
// angles every time.
#pragma once

#include "engine.hpp"
#include "gens.hpp"

namespace locus {

struct Creak : Engine {
    const char* name() const override { return "Creak"; }
    const char* family() const override { return "Structures"; }
    const char* amountLabel() const override { return "activity"; }
    const char* paramLabel(int i) const override {
        static const char* l[4] = {"speed", "size", "material", "damping"};
        return l[i];
    }
    float trim() const override { return 0.44f; }

    enum { kBands = 6 };
    enum { kTaps = 8 };
    enum { kTapLen = 4096 };

    // Pd's hip~ (0.44 on): a one-pole highpass with its gain normalisation.
    struct PdHip {
        float coef = 0.f, norm = 1.f, last = 0.f;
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

    // the door's swing
    enum { WAIT, OPENING, OPEN, CLOSING };
    int stage = WAIT;
    float stageT = 0.f, stageDur = 1.f;
    float swingDur = 3.f;
    float bind[3] = {0.f, 0.f, 0.f};   // the hinge's tight spots, as phases
    float wob = 0.f, wobT = 0.f, wobTimer = 0.f;
    float force = 0.f, lag = 0.f;
    float move = 0.f;               // the door's speed, 0..1 of its top
    // stickslip
    bool running = false;
    float next = 0.f;               // samples to the next tick
    float since = 1.f;              // s since the last tick
    float quiet = 1.f;              // s since the last tick, for events
    float v = 0.f, slope = 0.f;     // the vline~
    // the frame and the latch: impulses into the same body
    float hit = 0.f;                // the frame's knock, waiting for process()
    float latchIn = -1.f;           // samples until the latch clicks
    float latch = 0.f;
    // the body
    PdBp band[kBands];
    float tapD[kTaps];
    float tapBuf[kTaps][kTapLen];
    int tapW = 0;
    PdHip hip;
    float idle = 1.f;               // s with nothing left ringing
    Spot spot;
    float az = 0.f, dist = 1.f;

    float activity = 0.5f, speed = 0.5f, size = 0.5f, material = 0.5f, damping = 0.5f;
    float lagK = 0.f;
    float direct = 0.2f, fb = 0.05f;
    float tunedSize = -1.f, tunedMat = -1.f, tunedDamp = -1.f;

    void tune(Context& ctx) {
        float sr = ctx.sr;
        // the patch's formants (62.5 is the subharmonic "for a little extra
        // weight", then the membrane 1 : 2 : 3.16 : 4.48 : 6.32) and its
        // panel's periods, both as multiples of the fundamental
        static const float fRatio[kBands] = {0.5f, 1.f, 2.f, 3.16f, 4.48f, 6.32f};
        static const float fQ[kBands] = {1.f, 1.f, 2.f, 2.f, 3.f, 3.f};
        static const float tapMs[kTaps] = {4.52f, 5.06f, 6.27f, 8.f, 5.48f, 7.14f, 10.12f, 16.f};
        float fund = 125.f * expmap(size, 1.6f, 0.62f);
        float qm = expmap(material, 0.6f, 1.6f);
        direct = 0.2f * expmap(material, 0.35f, 2.8f);
        // DAMPING: the panel's feedback, the patch's value at the centre
        fb = clampf(0.05f * 9.f * std::pow(1.f - damping, 3.17f), 0.f, 0.6f);
        for (int b = 0; b < kBands; b++) band[b].set(sr, fund * fRatio[b], fQ[b] * qm);
        for (int t = 0; t < kTaps; t++)
            tapD[t] = clampf(tapMs[t] * 0.001f * sr * 125.f / fund, 1.f, (float)(kTapLen - 2));
        hip.set(sr, fund);
        tunedSize = size; tunedMat = material; tunedDamp = damping;
    }

    void reset(Context& ctx, int) override {
        Rng& rng = *ctx.rng;
        stage = WAIT;
        stageT = 0.f;
        stageDur = rng.range(0.2f, 0.8f);
        for (float& b : bind) b = rng.uni();
        wob = wobT = 0.f;
        wobTimer = rng.uni() * 0.2f;
        force = lag = 0.f;
        running = false; next = 0.f; since = 1.f; quiet = 1.f;
        v = slope = 0.f;
        hit = 0.f; latchIn = -1.f; latch = 0.f;
        for (int b = 0; b < kBands; b++) band[b].reset();
        std::memset(tapBuf, 0, sizeof(tapBuf));
        tapW = 0;
        hip.reset();
        idle = 1.f;
        spot.reset();
        az = 0.5f * rng.bi();
        dist = rng.range(0.8f, 1.2f);
        tunedSize = -1.f;
    }

    // The door's speed through a swing, 0..1 of its top speed, at s = 0..1
    // of the swing's time. Pushed open it gathers speed early and coasts to
    // a stop; swung shut it gathers speed late and is still moving when it
    // meets the frame.
    static float openSpeed(float s) {
        float w = std::pow(s, 1.5f) * std::pow(1.f - s, 2.5f);
        return w / 0.0709f; // the peak, at s = 0.375
    }
    static float closeSpeed(float s) {
        float w = std::pow(s, 1.2f) * (1.f - 0.7f * s * s * s);
        return w / 0.499f;  // the peak, near s = 0.74; 0.6 of it at the frame
    }
    // How hard the hinge binds at a place in the swing, 0..1 of the way open.
    float binding(float at) const {
        return 1.f + 0.1f * std::sin(kTwoPi * (2.3f * at + bind[0])) + 0.08f * std::sin(kTwoPi * (5.1f * at + bind[1])) +
               0.06f * std::sin(kTwoPi * (11.7f * at + bind[2]));
    }

    void control(Context& ctx, const Controls& c) override {
        Rng& rng = *ctx.rng;
        float dt = kBlock / ctx.sr;
        activity = c.amount;
        speed = c.p[0]; size = c.p[1]; material = c.p[2]; damping = c.p[3];
        if (std::fabs(size - tunedSize) > 1e-3f || std::fabs(material - tunedMat) > 1e-3f ||
            std::fabs(damping - tunedDamp) > 1e-3f) tune(ctx);
        // the patch's line~ of 100 ms, per sample: a restarted ramp toward a
        // target that moves every block is a lag of the same time
        lagK = 1.f - std::exp(-1.f / (0.1f * ctx.sr));

        stageT += dt;
        float w = 0.f, at = 0.f;
        switch (stage) {
        case WAIT:
            if (stageT >= stageDur) {
                stage = OPENING; stageT = 0.f;
                swingDur = expmap(speed, 6.f, 2.2f) * rng.range(0.85f, 1.2f);
                stageDur = swingDur;
            }
            break;
        case OPENING: {
            float s = std::min(stageT / stageDur, 1.f);
            w = openSpeed(s); at = s;
            if (stageT >= stageDur) { stage = OPEN; stageT = 0.f; stageDur = rng.range(0.8f, 3.5f); }
            break;
        }
        case OPEN:
            at = 1.f;
            if (stageT >= stageDur) {
                stage = CLOSING; stageT = 0.f;
                stageDur = swingDur * rng.range(0.7f, 1.f);
            }
            break;
        case CLOSING: {
            float s = std::min(stageT / stageDur, 1.f);
            w = closeSpeed(s); at = 1.f - s;
            if (stageT >= stageDur) {
                // the frame stops the door dead; the latch follows it in
                hit = (0.65f + 0.4f * closeSpeed(1.f)) * rng.range(0.85f, 1.1f);
                latchIn = rng.range(0.02f, 0.045f) * ctx.sr;
                latch = rng.range(0.5f, 0.7f);
                force = lag = 0.f;
                stage = WAIT; stageT = 0.f;
                // AMOUNT: how often the door is used
                stageDur = expmap(activity, 30.f, 2.5f) * rng.range(0.6f, 1.4f);
            }
            break;
        }
        }

        // a hand is not steady
        wobTimer -= dt;
        if (wobTimer <= 0.f) { wobTimer = rng.expo(0.15f); wobT = rng.bi(); }
        wob += (1.f - std::exp(-dt / 0.08f)) * (wobT - wob);
        // SPEED: the slider at the door's top speed, 0.42..0.72; the slips
        // start just over the patch's threshold as the door moves off
        float top = 0.42f + 0.3f * speed;
        force = w > 0.06f ? (0.33f + (top - 0.33f) * w) * binding(at) * (1.f + 0.06f * wob) : 0.f;
        force = clampf(force, 0.f, 1.f); // the slider's range
        move = w;
        spot.update(*ctx.space, az, dist);
    }

    void process(Context& ctx, Bus& bus) override {
        Rng& rng = *ctx.rng;
        float sr = ctx.sr, isr = 1.f / sr;
        float msToS = 0.001f * sr;
        if (!running && force <= 0.f && lag < 0.3f && v <= 0.f && hit <= 0.f && latchIn < 0.f && idle > 0.25f) {
            // nothing moving and the panel rung out
            lag += (1.f - std::pow(1.f - lagK, (float)kBlock)) * (force - lag);
            since += kBlock * isr;
            quiet += kBlock * isr;
            return;
        }
        for (int n = 0; n < kBlock; n++) {
            lag += lagK * (force - lag);
            since += isr;
            quiet += isr;
            // [> 0.3] -> [change] -> [metro]: on, it bangs at once
            bool on = lag > 0.3f;
            if (on && !running) { running = true; next = 0.f; }
            if (!on) running = false;
            if (running) {
                next -= 1.f;
                // slow, the hinge holds through some ticks: the slip that
                // comes is the stronger for the longer wait
                if (next <= 0.f && rng.uni() > clampf((move - 0.06f) / 0.4f, 0.12f, 1.f)) {
                    next += (3.f + 60.f * (1.f - std::min(lag, 1.f))) * msToS;
                } else if (next <= 0.f) {
                    float x = std::min(lag, 1.f);
                    float inv = 1.f - x;
                    // the next period: 3 + 60 (1 - x) ms plus a random
                    // part up to 6 (1 - x) ms
                    float period = 3.f + 60.f * inv + rng.uni() * 6.f * inv;
                    next += period * msToS;
                    // [timer] -> [min 100] -> [/ 100] -> [sqrt]
                    float n2 = std::sqrt(std::min(since * 1000.f, 100.f) / 100.f);
                    float a = std::sqrt(n2 + 0.1f);
                    float len = std::max(1.f, n2 * msToS); // n2 ms
                    v = a;
                    slope = v / len;
                    if (quiet > 0.25f) bus.event[n] = 1;
                    since = 0.f;
                    quiet = 0.f;
                }
            }
            if (hit > 0.f) {
                // the frame: one big slip, 1.5 ms long
                v = hit; slope = v / (0.0015f * sr);
                hit = 0.f;
                bus.event[n] = 1;
            }
            if (latchIn >= 0.f) {
                latchIn -= 1.f;
                if (latchIn < 0.f) { v = std::max(v, latch); slope = v / (0.001f * sr); }
            }
            // the vline~, squared
            float p = 0.f;
            if (v > 0.f) {
                p = v * v;
                v -= slope;
                if (v < 0.f) v = 0.f;
            }
            // the wood: formants and 0.2 direct
            float wd = p * direct;
            for (int b = 0; b < kBands; b++) wd += band[b].step(p);
            // the square panel: dfbef delays in parallel, then hip~ 125
            float y = 0.f;
            int wi = tapW;
            for (int t = 0; t < kTaps; t++) {
                float d = tapD[t];
                int i = (int)d;
                float f = d - (float)i;
                const float* buf = tapBuf[t];
                float a0 = buf[(wi - i) & (kTapLen - 1)];
                float a1 = buf[(wi - i - 1) & (kTapLen - 1)];
                float r = a0 + (a1 - a0) * f;
                tapBuf[t][wi] = wd + fb * r;
                y += r;
            }
            tapW = (wi + 1) & (kTapLen - 1);
            y = hip.step(y) * 0.2f;
            if (std::fabs(y) > 1e-5f || p > 0.f) idle = 0.f;
            else idle += isr;
            spot.put(y * 8.f, bus, n);
        }
    }
};

} // namespace locus
