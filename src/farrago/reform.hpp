// farrago - Reform: each wavecycle rebuilt (after CDP's `distort reform`,
// `quirk`, `distshift` and `distort pitch`, written here from their
// documented behaviour).
//
//   Shape  each cycle replaced by a shape (sine, triangle, square, ramp,
//          click) of the same length, with its positive and negative peaks
//          and the point where it crosses down
//   Power  the samples of each unit raised to a power against its peak:
//          below 1 the waves swell towards squares, above 1 they thin to
//          spikes
//   Shift  the negative half-cycles of a unit moved SHIFT cycles on, each
//          joined to another cycle's positive half
//   Pitch  each cycle transposed inside its own length, read faster or
//          slower and wrapped, so the timing stays
//
// RANDOM spreads P2 unit by unit, and draws which units change; SHARE is
// how many change. Every variant keeps the length of its units, so the
// output keeps the input's time.
#pragma once

#include "wavecycle.hpp"

namespace farrago {

struct Reform : UnitEngine {
    enum { SHAPE, POWER, SHIFT, PITCH, VARIANTS };
    static const int kShapes = 5;

    float value = 0.5f, randomness = 0.5f, share = 1.f;

    const char* name() const override { return "Reform"; }
    int variantCount() const override { return VARIANTS; }
    const char* variantName(int v) const override {
        static const char* names[VARIANTS] = {"Shape", "Power", "Shift", "Pitch"};
        return names[v];
    }
    const char* paramLabel(int i) const override {
        static const char* second[VARIANTS] = {"shape", "power", "shift", "transpose"};
        switch (i) {
            case 0: return "group";
            case 1: return second[variant];
            case 2: return "random";
            default: return "share";
        }
    }

    void control(Context& ctx, const Controls& c) override {
        int group = 1 + (int)(c.p[0] * c.p[0] * 15.f + 0.5f);
        setCut(ctx, group, std::max(3, (int)(0.0005f * sr)));
        value = c.p[1];
        randomness = c.p[2];
        share = c.p[3];
        hold = c.hold;
    }

    // half of a shape, u in 0..1, peak 1
    static float half(int shape, float u) {
        switch (shape) {
            case 0: return std::sin(kPi * u);
            case 1: return 1.f - std::fabs(2.f * u - 1.f);
            case 2: return 1.f;
            case 3: return u;
            default: { float d = (u - 0.5f) / 0.08f; return std::exp(-d * d); }
        }
    }

    void shape(float* x, const float* g, int a, int b, float v) {
        int len = b - a;
        int h = findDown(g + a, len);
        if (h <= 0 || h >= len) h = len / 2;
        float pos = 0.f, neg = 0.f;
        for (int i = a; i < a + h; i++) pos = std::max(pos, x[i]);
        for (int i = a + h; i < b; i++) neg = std::max(neg, -x[i]);
        float s = clampf(v, 0.f, 1.f) * (kShapes - 1);
        int i0 = std::min((int)s, kShapes - 2);
        float fr = s - i0;
        for (int i = 0; i < h; i++) {
            float u = (i + 0.5f) / h;
            x[a + i] = pos * (half(i0, u) + (half(i0 + 1, u) - half(i0, u)) * fr);
        }
        for (int i = 0; i < len - h; i++) {
            float u = (i + 0.5f) / (len - h);
            x[a + h + i] = -neg * (half(i0, u) + (half(i0 + 1, u) - half(i0, u)) * fr);
        }
    }

    void build(Context& ctx, Reader& r, const Cutter& c, int64_t j, bool& head, bool& tail) override {
        (void)head; (void)tail;
        int64_t s = c.at(j).pos;
        int len = r.len;
        copy(r, 0, s, len, false);
        Rng& rng = *ctx.rng;
        if (!r.pattern.next(rng, share, randomness)) return;
        float v = clampf(value + randomness * (rng.uni() - 0.5f), 0.f, 1.f);
        const float* g = guide(r);
        int minLen = cut[0].minLen;

        if (variant == POWER) {
            float e = expmap(v, 0.25f, 4.f);
            for (int k = 0; k < r.nch; k++) {
                float* x = r.unit[k].data();
                float peak = 0.f;
                for (int i = 0; i < len; i++) peak = std::max(peak, std::fabs(x[i]));
                if (peak <= 1e-9f) continue;
                for (int i = 0; i < len; i++) {
                    float m = std::pow(std::fabs(x[i]) / peak, e) * peak;
                    x[i] = x[i] < 0.f ? -m : m;
                }
            }
            return;
        }

        // the guide lives in scratch[0] when linked, so the cycles are
        // found before anything else is written there
        int count = findCycles(g, len, minLen, starts.data(), (int)starts.size() - 1);
        if (variant == SHAPE) {
            // the down crossings are read off the guide, which shape()
            // must not overwrite: keep a copy when it is a channel
            const float* gd = g;
            if (r.nch == 1) {
                std::copy(g, g + len, scratch[1].begin());
                gd = scratch[1].data();
            }
            for (int k = 0; k < r.nch; k++)
                for (int q = 0; q < count; q++) shape(r.unit[k].data(), gd, starts[q], starts[q + 1], v);
        } else if (variant == SHIFT) {
            if (count < 2) return;
            int downs[256];
            int cyc = std::min(count, 256);
            for (int q = 0; q < cyc; q++) downs[q] = starts[q] + findDown(g + starts[q], starts[q + 1] - starts[q]);
            int shift = (int)std::lround(v * (cyc - 1));
            if (shift == 0) return;
            for (int k = 0; k < r.nch; k++) {
                float* x = r.unit[k].data();
                float* o = scratch[1].data();
                int w = 0;
                for (int q = 0; q < cyc; q++) {
                    for (int i = starts[q]; i < downs[q]; i++) o[w++] = x[i];
                    int m = (q + shift) % cyc;
                    for (int i = downs[m]; i < starts[m + 1]; i++) o[w++] = x[i];
                }
                // the halves of other lengths add up to the unit's
                for (int i = 0; i < len; i++) x[i] = i < w ? o[i] : 0.f;
            }
        } else { // PITCH
            float ratio = std::pow(2.f, (v - 0.5f) * 2.f);
            if (std::fabs(ratio - 1.f) < 1e-3f) return;
            for (int k = 0; k < r.nch; k++) {
                float* x = r.unit[k].data();
                float* o = scratch[1].data();
                std::copy(x, x + len, o);
                for (int q = 0; q < count; q++) {
                    int a = starts[q], cl = starts[q + 1] - a;
                    if (cl < 2) continue;
                    int t = std::min(16, cl / 8);
                    for (int i = 0; i < cl; i++) {
                        float y = readWrapped(o + a, cl, i * ratio);
                        // the wrapped read ends anywhere: a short fade at both ends
                        if (t > 0 && i < t) y *= (i + 0.5f) / t;
                        if (t > 0 && cl - 1 - i < t) y *= (cl - i - 0.5f) / t;
                        x[a + i] = y;
                    }
                }
            }
        }
    }
};

} // namespace farrago
