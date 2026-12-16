// locus - Water, after Farnell chapters 35 (bubbles), 36 (running water)
// and 37 (pouring).
//
// Stream: parallel running-water sources (ch. 36): sines that jump at a
// rate and only sound on the way up, each a cavity closing behind an
// obstacle. One is weak; the book runs three or four with different rates
// and depths, here up to sixteen across the field. At high flow a noise bed
// comes in, the limit where the many traces become a waterfall's hiss.
// Splash adds surfacing bubbles (ch. 35) on top.
//
// Pour: the book's nine-second gesture, glass after glass. Two running-water
// sources speed up as the pour starts, their depth falls as the level rises,
// and the whole goes through the air column above the liquid: a half-open
// tube, four bands at f, 3f, 5f, 7f (Q 30), f rising 100 -> 2100 Hz as the
// glass fills.
//
// Boiling: bubbles rising and bursting, in bursts (ch. 35), over a low
// rumble, with fast high running-water traces for the turbulence.
#pragma once

#include "engine.hpp"
#include "gens.hpp"

namespace locus {

struct Water : Engine {
    const char* name() const override { return "Water"; }
    const char* family() const override { return "Fluids"; }
    const char* amountLabel() const override { return "flow"; }
    const char* paramLabel(int i) const override {
        static const char* l[4] = {"turbul", "bubble", "splash", "width"};
        return l[i];
    }
    int variantCount() const override { return 3; }
    const char* variantName(int v) const override {
        static const char* n[3] = {"Stream", "Pour", "Boiling"};
        return n[v];
    }
    float trim() const override {
        static const float t[3] = {2.79f, 3.22f, 0.38f};
        return t[variant];
    }

    static const int kStreams = 16;
    struct Stream {
        WaterFlow src;
        Spot spot;
        float az = 0.f, depthMul = 1.f, rateMul = 1.f, dist = 1.f;
    };
    Stream st[kStreams];
    Pool<Bubble, 24> bubblesV;
    Spot bubbleSpot[24];
    Bed bed;
    Svf bedBand;
    Brown brownL, brownR;
    OnePole rumbleL, rumbleR;
    // pour
    PdBp pipe[4];
    Spot pourSpot;
    OnePole pourAmp;
    float level = 0.f, pourT = 0.f, pourDur = 9.f, gap = 0.f, flowLine = 1.f;
    int pourStage = 0; // 0 gap, 1 pouring, 2 stopping
    float ampTarget = 0.f;
    // boiling bursts
    float burst = 0.f, burstTimer = 0.f;

    int variant = 0;
    float flow = 0.5f, turb = 0.5f, bsize = 0.5f, splash = 0.3f, width = 0.7f;
    int nStreams = 4;
    float bubbleTimer = 0.f;

    void reset(Context& ctx, int var) override {
        variant = var;
        float sr = ctx.sr;
        Rng& rng = *ctx.rng;
        for (int i = 0; i < kStreams; i++) {
            Stream& s = st[i];
            s.spot.reset();
            s.az = rng.bi();
            s.depthMul = rng.range(0.75f, 1.35f);
            s.rateMul = rng.range(0.7f, 1.4f);
            s.dist = rng.range(0.7f, 1.4f);
            s.src.init(sr, rng);
        }
        bubblesV.clear();
        for (int i = 0; i < 24; i++) bubbleSpot[i].reset();
        bed.reset();
        bedBand.reset();
        rumbleL.setFreq(sr, 180.f); rumbleR.setFreq(sr, 180.f);
        rumbleL.reset(); rumbleR.reset();
        brownL.setSampleRate(sr); brownR.setSampleRate(sr);
        brownL.reset(); brownR.reset();
        for (int i = 0; i < 4; i++) pipe[i].reset();
        pourSpot.reset();
        pourAmp.setFreq(sr, 0.5f); pourAmp.reset();
        level = 0.f; pourT = 0.f; pourStage = 0; gap = 0.3f; ampTarget = 0.f; flowLine = 1.f;
        burst = 0.f; burstTimer = 0.f;
        bubbleTimer = 0.f;
    }

    void control(Context& ctx, const Controls& c) override {
        flow = c.amount;
        turb = c.p[0];
        bsize = c.p[1];
        splash = c.p[2];
        width = c.p[3];
        Space& sp = *ctx.space;
        nStreams = std::min(ctx.cap(kStreams), 2 + (int)(flow * 14.f));
        if (variant == 1) nStreams = 2;
        float sr = ctx.sr;
        // the book's rate is 4 ms (full flow) to 28 ms (sparse); bubble size
        // sets the depth, lower for bigger cavities; turbulence the spread
        // (the book's 1600); splash shortens the slew, which hardens the
        // sound toward drips and pouring
        float period = expmap(1.f - flow, 0.004f, 0.028f);
        float depth = expmap(1.f - bsize, 280.f, 1500.f);
        float spread = expmap(turb, 300.f, 2600.f);
        float slew = expmap(1.f - splash, 0.0008f, 0.005f);
        if (variant == 2) { depth *= 1.8f; period *= 0.7f; }
        for (int i = 0; i < nStreams; i++) {
            Stream& s = st[i];
            s.src.period = period * s.rateMul;
            s.src.depth = depth * s.depthMul;
            s.src.spread = spread * (0.6f + 0.4f * s.depthMul);
            s.src.slew = slew;
            s.spot.update(sp, s.az * width, s.dist);
        }
        bedBand.set(sr, 900.f + 1500.f * turb, 0.6f);
        bed.update(sp, 1.f, width);
        pourSpot.update(sp, 0.f, 0.6f);
    }

    void fireBubble(Context& ctx, float size, float amp, float az) {
        int i = 0;
        Bubble* b = bubblesV.grab(ctx.cap(24));
        i = (int)(b - bubblesV.v);
        b->fire(ctx.sr, size, amp, variant == 2 ? 1.3f : 1.f);
        bubbleSpot[i].reset();
        bubbleSpot[i].update(*ctx.space, az, ctx.rng->range(0.7f, 1.3f), true);
    }

    void process(Context& ctx, Bus& bus) override {
        float sr = ctx.sr;
        Rng& rng = *ctx.rng;
        float dt = kBlock / sr;

        // pour: the gesture, once per block
        float pipeHz = 100.f, pourDepth = 900.f;
        if (variant == 1) {
            if (pourStage == 0) {
                gap -= dt;
                ampTarget = 0.f;
                if (gap <= 0.f) {
                    pourStage = 1; pourT = 0.f;
                    pourDur = expmap(1.f - flow, 3.f, 16.f);
                    bus.event[0] = 1;
                }
            } else if (pourStage == 1) {
                pourT += dt;
                level = std::min(1.f, pourT / pourDur);
                ampTarget = std::min(1.f, pourT / 0.3f);
                if (pourT >= pourDur) { pourStage = 2; pourT = 0.f; }
            } else {
                pourT += dt;
                ampTarget = std::max(0.f, 1.f - pourT / 1.2f);
                if (pourT >= 1.2f) { pourStage = 0; gap = rng.range(1.f, 4.f); level = 0.f; }
            }
            // the flow line: full at once, back to sparse when the pour stops
            float wantFlow = pourStage == 1 ? 0.f : 1.f;
            flowLine += (wantFlow - flowLine) * std::min(1.f, dt / 0.8f);
            float period = 0.004f + 0.024f * flowLine;
            pourDepth = ((1.f - level) * 300.f + 600.f) * expmap(1.f - bsize, 0.6f, 1.6f);
            for (int i = 0; i < 2; i++) {
                st[i].src.period = period * (i ? 1.13f : 1.f);
                st[i].src.depth = pourDepth * (i ? 1.07f : 1.f);
            }
            pipeHz = level * 2000.f + 100.f;
            for (int k = 0; k < 4; k++) pipe[k].set(sr, pipeHz * (2 * k + 1), 30.f);
        }

        // the noise bed: the waterfall limit of running water
        float bedGain = variant == 0 ? std::max(0.f, flow - 0.45f) * 1.6f : (variant == 2 ? 0.25f + 0.4f * flow : 0.f);
        bedGain *= (0.5f + turb);

        // surfacing bubbles: splash (stream), the pour's own, or boiling
        float bRate = 0.f;
        if (variant == 0) bRate = splash * splash * 30.f * (0.2f + flow);
        else if (variant == 1) bRate = pourStage == 1 ? 12.f * (0.3f + splash) : 0.f;
        else {
            // boiling comes in bursts: a burst, a lull, another burst
            burstTimer -= dt;
            if (burstTimer <= 0.f) {
                burst = rng.range(0.3f, 1.f);
                burstTimer = rng.expo(expmap(turb, 1.2f, 0.15f));
            }
            bRate = expmap(flow, 8.f, 160.f) * (0.3f + burst) * (0.5f + splash);
        }

        for (int n = 0; n < kBlock; n++) {
            if (bRate > 0.f) {
                bubbleTimer -= 1.f / sr;
                if (bubbleTimer <= 0.f) {
                    bubbleTimer = rng.expo(1.f / bRate);
                    float size = variant == 1 ? 0.2f + 0.6f * level : clampf(bsize + rng.range(0.f, 0.25f) - 0.1f, 0.05f, 1.f);
                    float amp = variant == 2 ? rng.range(0.2f, 0.6f) : rng.range(0.3f, 0.9f);
                    fireBubble(ctx, size, amp * (0.6f + splash), rng.bi() * width);
                    if (variant != 2 && amp > 0.8f) bus.event[n] = 1;
                }
            }

            if (variant == 1) {
                float y = st[0].src.tick(sr, rng) + st[1].src.tick(sr, rng);
                float a = pourAmp.lp(ampTarget);
                float tube = 0.f;
                for (int k = 0; k < 4; k++) tube += pipe[k].step(y);
                pourSpot.put((tube * 1.2f + y * 0.25f) * a, bus, n);
            } else {
                for (int i = 0; i < nStreams; i++) st[i].spot.put(st[i].src.tick(sr, rng) * 1.5f, bus, n);
            }

            if (bedGain > 0.f) {
                float wl = rng.bi(), wr = rng.bi();
                float l, r;
                if (variant == 2) {
                    l = rumbleL.lp(brownL.step(wl)) * 2.f;
                    r = rumbleR.lp(brownR.step(wr)) * 2.f;
                } else {
                    float m = bedBand.bp(0.5f * (wl + wr));
                    l = m + 0.3f * wl * turb; r = m + 0.3f * wr * turb;
                    // a little of each side's own noise keeps it wide
                }
                bed.put(l * bedGain * 0.5f, r * bedGain * 0.5f, bus, n);
            }

            for (int i = 0; i < 24; i++) {
                Bubble& b = bubblesV.v[i];
                if (b.on) bubbleSpot[i].put(b.tick(sr) * 0.5f, bus, n);
            }
        }
    }
};

} // namespace locus
