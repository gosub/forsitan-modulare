// locus - the core: every engine preallocated, the switch between them,
// control-rate smoothing, the diffuser and the output stage. Rack-free; the
// module and the probe both drive this.
#pragma once

#include "engine.hpp"
#include "engines.hpp"

namespace locus {

struct Core {
    Rng rng;
    Space space;
    Context ctx;
    Diffuser diffuser;
    Bus bus;
    DcBlock dcL, dcR;
    Engine* engines[kEngineCount];

    // the engine and variant heard now, and the ones asked for
    int cur = 0, curVariant = 0;
    int want = 0, wantVariant = 0;
    // the switch: fade out over 25 ms, reset, fade in over 25 ms
    float fade = 1.f, fadeStep = 0.f;
    bool fadingOut = false;
    float shown = 1.f;
    bool jump = true; // the smoothers take the next controls as they are

    Smooth sm[6];       // amount, p1-p4, distance at control rate
    float outL[kBlock], outR[kBlock];
    uint8_t outEvent[kBlock];
    int pos = kBlock;

    float sr = 48000.f;
    float level = 1.f;       // linear, set by the module
    float width = 1.f;       // 0..1
    bool diffuserOn = true;
    int quality = 1;         // 0 Eco, 1 Normal, 2 High

    Core() {
        makeEngines(engines);
        ctx.rng = &rng;
        ctx.space = &space;
        rng.seed(1);
        setSampleRate(48000.f);
    }
    ~Core() { for (int i = 0; i < kEngineCount; i++) delete engines[i]; }

    // Not on the audio thread's hot path: it clears rings and resets voices.
    void setSampleRate(float s) {
        sr = s;
        space.sr = s;
        ctx.sr = s;
        dcL.setSampleRate(s);
        dcR.setSampleRate(s);
        for (int i = 0; i < 6; i++) sm[i].setTime(s / kBlock, 0.03f);
        diffuser.init(s, rng);
        engines[cur]->reset(ctx, curVariant);
        fadeStep = 1.f / (0.025f * s / kBlock);
    }

    // Same seed, same output: reseeds and restarts the engine.
    void reseed(uint64_t seed) {
        rng.seed(seed);
        diffuser.init(sr, rng);
        engines[cur]->reset(ctx, curVariant);
        dcL = DcBlock(); dcR = DcBlock();
        dcL.setSampleRate(sr); dcR.setSampleRate(sr);
        jump = true;
        pos = kBlock;
    }

    void select(int engine, int variant) {
        want = std::min(std::max(engine, 0), kEngineCount - 1);
        int n = engines[want]->variantCount();
        wantVariant = n ? std::min(std::max(variant, 0), n - 1) : 0;
    }

    Engine* engine() const { return engines[cur]; }

    void render(const Controls& raw) {
        static const float qs[3] = {0.5f, 1.f, 2.f};
        ctx.quality = qs[std::min(std::max(quality, 0), 2)];

        // the switch
        if ((want != cur || wantVariant != curVariant) && !fadingOut) fadingOut = true;
        if (fadingOut) {
            fade -= fadeStep;
            if (fade <= 0.f) {
                fade = 0.f;
                fadingOut = false;
                cur = want;
                curVariant = wantVariant;
                engines[cur]->reset(ctx, curVariant);
            }
        } else if (fade < 1.f) {
            fade = std::min(1.f, fade + fadeStep);
        }

        if (jump) {
            sm[0].jump(raw.amount);
            for (int i = 0; i < 4; i++) sm[1 + i].jump(raw.p[i]);
            sm[5].jump(raw.distance);
            jump = false;
        }
        Controls c;
        c.amount = sm[0].step(raw.amount);
        for (int i = 0; i < 4; i++) c.p[i] = sm[1 + i].step(raw.p[i]);
        c.distance = sm[5].step(raw.distance);
        space.setDistance(c.distance);

        bus.clear();
        Engine* e = engines[cur];
        e->control(ctx, c);
        e->process(ctx, bus);
        float t = e->trim();

        // ramp across the block from the gain the last block ended on
        float f0 = shown, f1 = fade;
        shown = fade;
        for (int i = 0; i < kBlock; i++) {
            float g = f0 + (f1 - f0) * (i + 1) / kBlock;
            float l = bus.l[i] * t, r = bus.r[i] * t;
            if (diffuserOn) {
                float dl, dr;
                diffuser.step(bus.send[i] * t, dl, dr);
                l += dl; r += dr;
            }
            l *= g; r *= g;
            // width in M/S
            float m = 0.5f * (l + r), s = 0.5f * (l - r) * width;
            l = m + s; r = m - s;
            // engines aim at about +-1 peak; the jacks carry +-5 V
            l = dcL.step(l) * 5.f * level;
            r = dcR.step(r) * 5.f * level;
            outL[i] = softLimit(l, 10.f);
            outR[i] = softLimit(r, 10.f);
            outEvent[i] = g > 0.5f ? bus.event[i] : 0;
        }
    }

    // One sample out. The block renders when the last one is spent, so the
    // output runs one block (32 samples) behind the controls.
    void tick(const Controls& raw, float& l, float& r, bool& event) {
        if (pos >= kBlock) { render(raw); pos = 0; }
        l = outL[pos];
        r = outR[pos];
        event = outEvent[pos] != 0;
        pos++;
    }
};

} // namespace locus
