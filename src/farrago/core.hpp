// farrago - the core: every engine preallocated, the switch between them,
// HOLD, control smoothing, the dry path delayed to meet the wet one, and
// MIX. Rack-free; the module and the probe both drive this.
//
// Input and output are in volts. The core works in blocks of kBlock
// samples, so the output runs one block behind the input, dry or wet; on
// top of that the dry path is delayed by the engine's latency, so at any
// MIX the two meet in time.
#pragma once

#include "engine.hpp"
#include "engines.hpp"
#include <vector>

namespace farrago {

struct Core {
    Rng rng;
    Context ctx;
    Engine* engines[kEngineCount];

    // the engine heard now and the one asked for; variants switch in place
    int cur = 0, want = 0, wantVariant = 0;
    // the FFT size asked for; it reaches ctx.fftSize under the fade when the
    // engine heard uses it, at once when not
    int wantFft = 2048;
    // the engine switch: the wet path fades out over 10 ms, the engine
    // changes, the wet path fades in over 10 ms while the dry path's delay
    // crossfades from the old engine's latency to the new one's
    float fade = 1.f, fadeStep = 0.f, shown = 1.f;
    bool fadingOut = false;
    // blocks the fade-in waits after a switch: the new engine is silent
    // for its latency, and a fade over before its sound arrives would let
    // that sound in at once
    int waitBlocks = 0;
    int lat = 0, latOld = 0;
    float latX = 1.f;

    Smooth sm[5]; // P1-P4, MIX
    bool jump = true;

    std::vector<float> dryL, dryR;
    int dryMask = 0;
    int64_t dn = 0;

    float inL[kBlock] = {}, inR[kBlock] = {};
    float wetL[kBlock] = {}, wetR[kBlock] = {};
    float outL[kBlock] = {}, outR[kBlock] = {};
    float knobs[5] = {0.5f, 0.5f, 0.5f, 0.5f, 1.f};
    int pos = 0;

    // HOLD: Gate (held while high) or Trigger (each press toggles)
    bool holdTrigger = false;
    bool holdState = false, holdPrev = false, pressed = false;

    float sr = 48000.f;

    Core() {
        makeEngines(engines);
        ctx.rng = &rng;
        rng.seed(1);
        setSampleRate(48000.f);
    }
    ~Core() { for (int i = 0; i < kEngineCount; i++) delete engines[i]; }

    // Allocates: not on the audio thread's hot path.
    void setSampleRate(float s) {
        sr = s;
        ctx.sr = s;
        int most = 0;
        for (int i = 0; i < kEngineCount; i++) {
            engines[i]->prepare(s);
            most = std::max(most, engines[i]->maxLatency());
        }
        int size = nextPow2(most + kBlock + 1);
        dryL.assign(size, 0.f);
        dryR.assign(size, 0.f);
        dryMask = size - 1;
        dn = 0;
        for (int i = 0; i < 5; i++) sm[i].setTime(s / kBlock, 0.02f);
        fadeStep = 1.f / (0.01f * s / kBlock);
        ctx.fftSize = wantFft;
        engines[cur]->setVariant(wantVariant);
        engines[cur]->reset(ctx);
        lat = latOld = engines[cur]->latency();
        latX = 1.f;
        jump = true;
    }

    // Same seed, same output, from the same input.
    void reseed(uint64_t seed) {
        rng.seed(seed);
        engines[cur]->reset(ctx);
        std::fill(dryL.begin(), dryL.end(), 0.f);
        std::fill(dryR.begin(), dryR.end(), 0.f);
        dn = 0;
        pos = 0;
        jump = true;
    }

    void select(int engine, int variant) {
        want = std::min(std::max(engine, 0), kEngineCount - 1);
        int n = engines[want]->variantCount();
        wantVariant = n ? std::min(std::max(variant, 0), n - 1) : 0;
    }

    void setFftSize(int size) { wantFft = size <= 1024 ? 1024 : size >= 4096 ? 4096 : 2048; }

    Engine* engine() const { return engines[cur]; }
    // what the output trails the input by, dry or wet
    int totalLatency() const { return kBlock + lat; }

    void render() {
        // the switch
        if (wantFft != ctx.fftSize && !engines[cur]->usesFftSize() && !engines[want]->usesFftSize())
            ctx.fftSize = wantFft;
        if ((want != cur || wantFft != ctx.fftSize) && !fadingOut) fadingOut = true;
        if (fadingOut) {
            fade -= fadeStep;
            if (fade <= 0.f) {
                fade = 0.f;
                fadingOut = false;
                latOld = lat;
                cur = want;
                ctx.fftSize = wantFft;
                engines[cur]->setVariant(wantVariant);
                engines[cur]->reset(ctx);
                lat = engines[cur]->latency();
                latX = latOld == lat ? 1.f : 0.f;
                waitBlocks = (lat + kBlock - 1) / kBlock;
            }
        } else if (waitBlocks > 0) {
            waitBlocks--;
        } else if (fade < 1.f) {
            fade = std::min(1.f, fade + fadeStep);
        }
        float x0 = latX;
        if (latX < 1.f && !fadingOut) latX = std::min(1.f, latX + fadeStep);
        float x1 = latX;
        Engine* e = engines[cur];
        if (!fadingOut && want == cur && e->variant != wantVariant) e->setVariant(wantVariant);

        if (jump) {
            for (int i = 0; i < 5; i++) sm[i].jump(knobs[i]);
            jump = false;
        }
        Controls c;
        for (int i = 0; i < 4; i++) c.p[i] = sm[i].step(knobs[i]);
        float m0 = sm[4].y;
        float m1 = sm[4].step(knobs[4]);
        c.hold = holdState;
        c.press = pressed;
        pressed = false;

        for (int i = 0; i < kBlock; i++) {
            inL[i] *= 0.2f;
            inR[i] *= 0.2f;
        }
        e->control(ctx, c);
        e->process(ctx, inL, inR, wetL, wetR);
        float t = e->trim();

        float f0 = shown, f1 = fade;
        shown = fade;
        for (int i = 0; i < kBlock; i++) {
            float u = (i + 1) * (1.f / kBlock);
            float g = f0 + (f1 - f0) * u;
            float m = m0 + (m1 - m0) * u;
            float x = x0 + (x1 - x0) * u;
            dryL[dn & dryMask] = inL[i];
            dryR[dn & dryMask] = inR[i];
            int64_t a = dn - latOld, b = dn - lat;
            float dl = dryL[b & dryMask], dr = dryR[b & dryMask];
            if (x < 1.f) {
                dl = dryL[a & dryMask] + (dl - dryL[a & dryMask]) * x;
                dr = dryR[a & dryMask] + (dr - dryR[a & dryMask]) * x;
            }
            dn++;
            // the wet path is kept under 10 V; the dry path is left alone,
            // so MIX at zero is the input exactly
            float wl = softLimit(wetL[i] * t, 2.f) * g;
            float wr = softLimit(wetR[i] * t, 2.f) * g;
            float ang = m * 1.5707963f;
            float cd = m <= 0.f ? 1.f : std::cos(ang), cw = m <= 0.f ? 0.f : std::sin(ang);
            outL[i] = 5.f * (dl * cd + wl * cw);
            outR[i] = 5.f * (dr * cd + wr * cw);
        }
    }

    // One sample: the input in volts, the knobs 0..1 (P1-P4, then MIX),
    // HOLD as the button or jack has it; the output in volts.
    void tick(float l, float r, const float* k, bool holdRaw, float& ol, float& orr) {
        if (holdRaw && !holdPrev) {
            pressed = true;
            if (holdTrigger) holdState = !holdState;
        }
        if (!holdTrigger) holdState = holdRaw;
        holdPrev = holdRaw;
        for (int i = 0; i < 5; i++) knobs[i] = k[i];
        inL[pos] = l;
        inR[pos] = r;
        ol = outL[pos];
        orr = outR[pos];
        if (++pos >= kBlock) {
            render();
            pos = 0;
        }
    }
};

} // namespace farrago
