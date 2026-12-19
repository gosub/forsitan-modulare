// farrago - Splinter: a piece of the sound dropped like a ball (ideas.md C5,
// after CDP's `bounce`, `shrink` and `splinter`, written here from their
// documented behaviour).
//
// A press of HOLD takes the last GAP of the input and plays it again and
// again, each pass SHORTEN times as long as the last and quieter, down to
// END LEVEL at the last of COUNT passes.
//
//   Bounce    each pass plays the start of the piece, cut to its pass:
//             the bounces come faster and shorter
//   Splinter  each pass plays the whole piece squeezed into its pass, so
//             the repeats rise in pitch as they shrink
//   Attacks   Bounce, set off by every attack in the input instead of the
//             button: the piece is what follows the attack, and the first
//             bounce comes GAP after it
//
// The passes are added to the input, which goes on through: with nothing
// set off the engine is the input.
#pragma once

#include "engine.hpp"
#include <vector>

namespace farrago {

struct Splinter : Engine {
    enum { BOUNCE, SPLINTER, ATTACKS, VARIANTS };

    std::vector<float> ring[2], seg[2];
    int mask = 0;
    int64_t n = 0;
    float sr = 48000.f;
    int maxSeg = 48000;

    // the knobs
    int count = 8;
    float gap = 0.25f, ratio = 0.8f, endDb = -30.f;

    // the sequence
    bool active = false, waiting = false;
    int64_t capStart = 0, playAt = 0;
    int segLen = 0, passes = 0, pass = 0, passLen = 0, at = 0;
    float passGain = 1.f, latRatio = 0.8f, latEndDb = -30.f;
    float passDur = 0.f;
    int firstPass = 0; // 1 when the attack itself was the first bounce

    // attacks
    float fast = 0.f, slow = 0.f, fa = 0.f, fr = 0.f, sa = 0.f;
    int refractory = 0;

    const char* name() const override { return "Splinter"; }
    const char* family() const override { return "Wavecycle"; }
    int variantCount() const override { return VARIANTS; }
    const char* variantName(int v) const override {
        static const char* names[VARIANTS] = {"Bounce", "Splinter", "Attacks"};
        return names[v];
    }
    const char* paramLabel(int i) const override {
        static const char* labels[4] = {"count", "gap", "shorten", "end level"};
        return labels[i];
    }

    void prepare(float s) override {
        sr = s;
        maxSeg = (int)s; // GAP is at most 1 s
        int size = nextPow2(2 * maxSeg + 2 * kBlock);
        mask = size - 1;
        for (int c = 0; c < 2; c++) {
            ring[c].assign(size, 0.f);
            seg[c].assign(maxSeg + 2, 0.f);
        }
        fa = 1.f - std::exp(-1.f / (0.0005f * s));
        fr = 1.f - std::exp(-1.f / (0.02f * s));
        sa = 1.f - std::exp(-1.f / (0.1f * s));
    }

    void reset(Context&) override {
        for (int c = 0; c < 2; c++) std::fill(ring[c].begin(), ring[c].end(), 0.f);
        n = 0;
        active = waiting = false;
        fast = slow = 0.f;
        refractory = 0;
    }

    void control(Context&, const Controls& c) override {
        count = 2 + (int)std::lround(c.p[0] * 30.f);
        gap = expmap(c.p[1], 0.02f, 1.f);
        ratio = 1.f - 0.5f * c.p[2];
        endDb = -60.f + 60.f * c.p[3];
        if (c.press && variant != ATTACKS) trigger(false);
    }

    // Set off a sequence. Back: the piece is the last GAP (the button).
    // Forward: the piece is the GAP to come (an attack).
    void trigger(bool forward) {
        segLen = std::max(16, std::min(maxSeg, (int)(gap * sr)));
        capStart = forward ? n : n - segLen;
        playAt = forward ? n + segLen : n;
        // set off by an attack, the attack was the first fall: the first
        // echo is already a bounce, SHORTEN times GAP long
        firstPass = forward ? 1 : 0;
        waiting = true;
        active = false;
        passes = count;
        latRatio = ratio;
        latEndDb = endDb;
    }

    void beginPass() {
        float len = segLen * std::pow(latRatio, (float)(pass + firstPass));
        passLen = (int)len;
        passDur = len;
        at = 0;
        passGain = dbToGain(latEndDb * (passes > 1 ? (float)pass / (passes - 1) : 1.f));
        if (passLen < (int)(0.002f * sr)) active = false;
    }

    float playSample(int c) {
        int fade = std::max(1, std::min(passLen / 4, (int)(0.003f * sr)));
        float g = passGain;
        if (at < fade) g *= (at + 0.5f) / fade;
        if (passLen - 1 - at < fade) g *= (passLen - at - 0.5f) / fade;
        if (variant == SPLINTER) {
            // the whole piece squeezed into the pass
            float pos = at * (float)(segLen - 1) / std::max(1, passLen - 1);
            int i = (int)pos;
            float f = pos - i;
            int j = std::min(i + 1, segLen - 1);
            return g * (seg[c][i] + (seg[c][j] - seg[c][i]) * f);
        }
        return g * seg[c][std::min(at, segLen - 1)];
    }

    void process(Context&, const float* inL, const float* inR, float* outL, float* outR) override {
        for (int i = 0; i < kBlock; i++) {
            ring[0][n & mask] = inL[i];
            ring[1][n & mask] = inR[i];

            if (variant == ATTACKS) {
                float m = 0.5f * std::fabs(inL[i] + inR[i]);
                fast += (m > fast ? fa : fr) * (m - fast);
                slow += sa * (m - slow);
                if (refractory > 0) refractory--;
                else if (fast > 0.01f && fast > 2.f * slow + 0.002f) {
                    trigger(true);
                    refractory = (int)(0.08f * sr);
                }
            }

            if (waiting && n >= playAt) {
                waiting = false;
                for (int c = 0; c < 2; c++)
                    for (int k = 0; k < segLen; k++) seg[c][k] = ring[c][(capStart + k) & mask];
                active = true;
                pass = 0;
                beginPass();
            }

            float wl = 0.f, wr = 0.f;
            if (active) {
                wl = playSample(0);
                wr = playSample(1);
                if (++at >= passLen) {
                    if (++pass >= passes) active = false;
                    else beginPass();
                }
            }
            outL[i] = inL[i] + wl;
            outR[i] = inR[i] + wr;
            n++;
        }
    }
};

} // namespace farrago
