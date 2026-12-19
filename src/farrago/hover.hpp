// farrago - Hover: any sound turned into a pitched oscillator (ideas.md C6,
// after CDP's `hover2`, written here from its documented behaviour).
//
// Each cycle, at FREQ, reads the input buffer at a zero crossing near
// LOCATION (seconds back from now). Mirror reads forward a quarter of the
// cycle and back again, then the same inverted; Forward reads forward half
// the cycle, then the same inverted. Every read starts from the value at
// the crossing and is measured from it, so each cycle is centred on zero.
// Mirror's cycles join without a step; Forward's turn over with one at each
// half, which makes them brighter. The sound's own grain becomes the timbre
// of the oscillator.
//
// FREQ RANDOM and LOCATION RANDOM move each cycle's pitch and place at
// random. HOLD freezes the buffer: what the oscillator reads stays.
#pragma once

#include "engine.hpp"
#include <vector>

namespace farrago {

struct Hover : Engine {
    enum { MIRROR, FORWARD, VARIANTS };
    static float bufferSec() { return 2.5f; }

    std::vector<float> ring[2];
    int mask = 0;
    int64_t n = 0, head = 0; // samples in; the newest the oscillator reads
    float sr = 48000.f;

    float hz = 523.f, locSec = 0.2f, freqRand = 0.f, locRand = 0.f;
    bool hold = false;

    // the cycle being played
    float period = 92.f, phase = 0.f;
    int64_t z = 0;
    float zl = 0.f, zr = 0.f;

    const char* name() const override { return "Hover"; }
    const char* family() const override { return "Wavecycle"; }
    int variantCount() const override { return VARIANTS; }
    const char* variantName(int v) const override {
        static const char* names[VARIANTS] = {"Mirror", "Forward"};
        return names[v];
    }
    const char* paramLabel(int i) const override {
        static const char* labels[4] = {"freq", "location", "freq random", "loc random"};
        return labels[i];
    }
    // FREQ: 8 octaves from C1, 1 V/oct
    float pitchSpan(int i) const override { return i == 0 ? 8.f : 0.f; }

    void prepare(float s) override {
        sr = s;
        int size = nextPow2((int)(bufferSec() * s) + 2 * kBlock + 8);
        mask = size - 1;
        for (int c = 0; c < 2; c++) ring[c].assign(size, 0.f);
    }

    void reset(Context&) override {
        for (int c = 0; c < 2; c++) std::fill(ring[c].begin(), ring[c].end(), 0.f);
        n = head = 0;
        phase = 0.f;
        period = sr / hz;
        z = 0;
        zl = zr = 0.f;
    }

    void control(Context&, const Controls& c) override {
        hz = clampf(32.703f * std::pow(2.f, 8.f * c.p[0]), 8.f, 0.45f * sr);
        locSec = 2.f * c.p[1];
        freqRand = c.p[2] * c.p[2];
        locRand = c.p[3] * c.p[3];
        hold = c.hold;
    }

    float at(int c, double pos) const {
        int64_t i = (int64_t)std::floor(pos);
        float f = (float)(pos - i);
        const std::vector<float>& r = ring[c];
        return r[i & mask] + (r[(i + 1) & mask] - r[i & mask]) * f;
    }

    void newCycle(Context& ctx) {
        Rng& rng = *ctx.rng;
        float f = hz * std::pow(2.f, freqRand * rng.bi());
        f = clampf(f, 8.f, 0.45f * sr);
        period = sr / f;
        float read = variant == MIRROR ? 0.25f * period : 0.5f * period;
        // the place, back from the newest sample, far enough back for the read
        float back = locSec + locRand * 0.5f * rng.bi();
        int64_t lim = (int64_t)(bufferSec() * sr) - (int64_t)period - 4;
        int64_t b = (int64_t)(back * sr);
        b = std::max((int64_t)std::ceil(read) + 2, std::min(lim, b));
        int64_t base = head - b;
        // the upward crossing of the mid nearest the place, within half a
        // cycle or 10 ms
        int w = std::min((int)(0.5f * period), (int)(0.01f * sr));
        int64_t best = base;
        for (int d = 0; d <= w; d++) {
            bool found = false;
            for (int sgn = -1; sgn <= 1; sgn += 2) {
                int64_t p = base + sgn * d;
                if (p + (int64_t)read + 2 > head || head - p > lim) continue;
                float a = ring[0][(p - 1) & mask] + ring[1][(p - 1) & mask];
                float x = ring[0][p & mask] + ring[1][p & mask];
                if (a < 0.f && x >= 0.f) { best = p; found = true; break; }
            }
            if (found) break;
        }
        z = best;
        zl = ring[0][z & mask];
        zr = ring[1][z & mask];
    }

    void process(Context& ctx, const float* inL, const float* inR, float* outL, float* outR) override {
        for (int i = 0; i < kBlock; i++) {
            if (!hold) {
                ring[0][n & mask] = inL[i];
                ring[1][n & mask] = inR[i];
                head = n;
            }
            n++;
            if (phase >= period) {
                phase -= period;
                newCycle(ctx);
            }
            // where in the read this sample falls, and its sign
            float q = variant == MIRROR ? 0.25f * period : 0.5f * period;
            float u = phase;
            float sign = 1.f;
            if (u >= 2.f * q) { u -= 2.f * q; sign = -1.f; }
            double off = variant == MIRROR ? (u < q ? u : 2.f * q - u) : u;
            double pos = (double)z + off;
            outL[i] = sign * (at(0, pos) - zl);
            outR[i] = sign * (at(1, pos) - zr);
            phase += 1.f;
        }
    }
};

} // namespace farrago
