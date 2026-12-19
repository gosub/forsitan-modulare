// farrago - Fractal: units folded into themselves (after CDP's `distort
// fractal`, `harmonic`, `average`, `telescope` and `replace`, written here
// from their documented behaviour).
//
//   Fractal   miniature copies of the unit, at 2, 4, 8 and 16 times its
//             speed, laid over it, each LEVEL times the one before
//   Harmonic  the same with copies at 2, 3, 4 ... times the speed: the
//             unit's own harmonics added
//   Average   each cycle of a unit replaced by the average shape of all of
//             them, stretched to its length (telescope, without losing time)
//   Replace   each cycle replaced by the loudest of the unit, or by one at
//             random as PICK rises
//
// A unit that changes keeps its peak. CHANCE is the share of units that
// change, drawn at random. Every variant keeps the length of its units.
#pragma once

#include "wavecycle.hpp"

namespace farrago {

// x[0..len) at pos, linear, held at the ends
inline float readClamped(const float* x, int len, float pos) {
    if (pos <= 0.f) return x[0];
    if (pos >= len - 1) return x[len - 1];
    int i = (int)pos;
    float f = pos - i;
    return x[i] + (x[i + 1] - x[i]) * f;
}

struct Fractal : UnitEngine {
    enum { FRACTAL, HARMONIC, AVERAGE, REPLACE, VARIANTS };

    std::vector<float> avg;
    float depth = 0.5f, level = 0.5f, chance = 1.f;

    const char* name() const override { return "Fractal"; }
    int variantCount() const override { return VARIANTS; }
    const char* variantName(int v) const override {
        static const char* names[VARIANTS] = {"Fractal", "Harmonic", "Average", "Replace"};
        return names[v];
    }
    const char* paramLabel(int i) const override {
        static const char* second[VARIANTS] = {"layers", "harmonics", "blend", "blend"};
        static const char* third[VARIANTS] = {"level", "level", "-", "pick"};
        switch (i) {
            case 0: return "group";
            case 1: return second[variant];
            case 2: return third[variant];
            default: return "chance";
        }
    }

    void prepare(float s) override {
        UnitEngine::prepare(s);
        avg.assign(2 * maxUnit + 2, 0.f);
    }

    void control(Context& ctx, const Controls& c) override {
        int group = 1 + (int)(c.p[0] * c.p[0] * 15.f + 0.5f);
        setCut(ctx, group, std::max(3, (int)(0.0005f * sr)));
        depth = c.p[1];
        level = c.p[2];
        chance = c.p[3];
        hold = c.hold;
    }

    static float peakOf(const float* x, int len) {
        float p = 0.f;
        for (int i = 0; i < len; i++) p = std::max(p, std::fabs(x[i]));
        return p;
    }

    void build(Context& ctx, Reader& r, const Cutter& c, int64_t j, bool& head, bool& tail) override {
        (void)head; (void)tail;
        int len = r.len;
        copy(r, 0, c.at(j).pos, len, false);
        Rng& rng = *ctx.rng;
        if (!r.pattern.next(rng, chance, 1.f) || len < 4) return;

        if (variant == FRACTAL || variant == HARMONIC) {
            int layers = variant == FRACTAL ? 1 + (int)std::lround(depth * 3.f) : 1 + (int)std::lround(depth * 7.f);
            for (int k = 0; k < r.nch; k++) {
                float* x = r.unit[k].data();
                float* o = scratch[1].data();
                std::copy(x, x + len, o);
                float before = peakOf(o, len);
                if (before <= 1e-9f) continue;
                float g = 1.f;
                for (int l = 1; l <= layers; l++) {
                    g *= level;
                    float speed = variant == FRACTAL ? (float)(1 << l) : (float)(l + 1);
                    for (int i = 0; i < len; i++) x[i] += g * readWrapped(o, len, i * speed);
                }
                float after = peakOf(x, len);
                if (after > 1e-9f) for (int i = 0; i < len; i++) x[i] *= before / after;
            }
            return;
        }

        const float* gd = guide(r);
        int count = findCycles(gd, len, cut[0].minLen, starts.data(), (int)starts.size() - 1);
        if (count < 2) return;
        float blend = depth;
        for (int k = 0; k < r.nch; k++) {
            float* x = r.unit[k].data();
            float* o = scratch[1].data();
            std::copy(x, x + len, o);
            // the shape every cycle takes, avg.size() samples long at most
            int m = 0;
            for (int q = 0; q < count; q++) m += starts[q + 1] - starts[q];
            m = std::max(2, m / count);
            if (variant == AVERAGE) {
                std::fill(avg.begin(), avg.begin() + m, 0.f);
                for (int q = 0; q < count; q++) {
                    int a = starts[q], cl = starts[q + 1] - a;
                    for (int i = 0; i < m; i++) avg[i] += readClamped(o + a, cl, i * (cl - 1) / (float)(m - 1));
                }
                for (int i = 0; i < m; i++) avg[i] /= count;
            } else {
                // the loudest, or by PICK's chance any of them; the same
                // one for both channels of a linked pair
                int best = 0;
                float most = -1.f;
                for (int q = 0; q < count; q++) {
                    float e = 0.f;
                    for (int i = starts[q]; i < starts[q + 1]; i++) e += gd[i] * gd[i];
                    if (e > most) { most = e; best = q; }
                }
                if (k == 0) pick = rng.uni() < level ? (int)rng.below(count) : best;
                if (pick >= count) pick = best;
                int a = starts[pick], cl = starts[pick + 1] - a;
                m = cl;
                for (int i = 0; i < m; i++) avg[i] = o[a + i];
            }
            for (int q = 0; q < count; q++) {
                int a = starts[q], cl = starts[q + 1] - a;
                for (int i = 0; i < cl; i++) {
                    float y = readClamped(avg.data(), m, cl > 1 ? i * (m - 1) / (float)(cl - 1) : 0.f);
                    x[a + i] = o[a + i] + (y - o[a + i]) * blend;
                }
            }
        }
    }

    int pick = 0;
};

} // namespace farrago
