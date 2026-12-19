// farrago - Blur: time smeared among the recent frames (ideas.md C10, after
// CDP's `blur drunk` and `blur weave`, written here from their documented
// behaviour).
//
// The last RANGE of frames is kept. Each frame heard above SPLIT is one of
// them, chosen by a walk:
//
//   Drunk  a random step of up to STEP frames back or forth; STAY is the
//          chance of not moving at all
//   Weave  a pattern of steps (PATTERN picks one of four) that goes forward
//          on average as time does, so it weaves round the present; STEP
//          scales it
//
// Below SPLIT the sound is the input, so the bass can stay sharp while the
// top blurs. HOLD stops new frames coming in: the walk goes on among the
// ones held.
#pragma once

#include "spectral.hpp"

namespace farrago {

struct Blur : Spectral {
    enum { DRUNK, WEAVE, VARIANTS };

    std::vector<float> hist; // frames x bins x 4 (mag L, mag R, freq L, freq R)
    int cap = 0;             // frames the history holds at this size
    int64_t written = 0;     // frames written
    float pos = 0.f;         // frames back from the newest
    int weaveAt = 0;
    float rangeSec = 0.3f, stepKnob = 0.3f, splitHz = 200.f, p4 = 0.5f;
    bool hold = false;

    const char* name() const override { return "Blur"; }
    int variantCount() const override { return VARIANTS; }
    const char* variantName(int v) const override {
        static const char* names[VARIANTS] = {"Drunk", "Weave"};
        return names[v];
    }
    const char* paramLabel(int i) const override {
        static const char* labels[4] = {"range", "step", "split", "stay"};
        if (i == 3 && variant == WEAVE) return "pattern";
        return labels[i];
    }

    static float maxRange() { return 2.f; }

    void prepareSpectral(float s) override {
        // the most frames x bins any size needs for 2 s
        size_t most = 0;
        for (int i = 0; i < kSizes; i++) {
            int nn = 1024 << i;
            size_t f = (size_t)(maxRange() * s / (nn / 4)) + 2;
            most = std::max(most, f * (size_t)(nn / 2 + 1));
        }
        hist.assign(most * 4, 0.f);
    }

    void resetSpectral(Context& ctx) override {
        int bins = n / 2 + 1;
        cap = (int)(hist.size() / (4 * (size_t)bins));
        cap = std::min(cap, (int)(maxRange() * ctx.sr / hop) + 2);
        // no need to clear the history: nothing older than `written` is read
        written = 0;
        pos = 0.f;
        weaveAt = 0;
    }

    void control(Context&, const Controls& c) override {
        rangeSec = expmap(c.p[0], 0.05f, maxRange());
        stepKnob = c.p[1];
        splitHz = expmap(c.p[2], 20.f, 10000.f);
        p4 = c.p[3];
        hold = c.hold;
    }

    float* slot(int64_t f, int bins) { return hist.data() + (size_t)(f % cap) * bins * 4; }

    void frame(Context& ctx, Frame& fr) override {
        int bins = fr.bins;
        Rng& rng = *ctx.rng;
        if (!hold || written == 0) {
            float* h = slot(written, bins);
            std::memcpy(h, fr.mag[0], sizeof(float) * bins);
            std::memcpy(h + bins, fr.mag[1], sizeof(float) * bins);
            std::memcpy(h + 2 * bins, fr.fr[0], sizeof(float) * bins);
            std::memcpy(h + 3 * bins, fr.fr[1], sizeof(float) * bins);
            written++;
        }
        int range = std::max(1, std::min((int)(rangeSec * ctx.sr / fr.hop), cap - 1));
        range = (int)std::min<int64_t>(range, written - 1);

        // the walk, in frames back from the newest; with new frames coming
        // in, standing still in time means one more frame back
        float advance = hold ? 0.f : 1.f;
        if (variant == DRUNK) {
            float step = 1.f + stepKnob * 8.f;
            if (rng.uni() >= p4 * 0.9f) pos += std::round(step * rng.bi());
        } else {
            static const int patterns[4][4] = {{2, 0, 2, 0}, {3, -1, 3, -1}, {2, 2, -1, 1}, {1, 3, -2, 2}};
            int pat = std::min(3, (int)(p4 * 4.f));
            float scale = 0.5f + 2.f * stepKnob;
            float move = 1.f + (patterns[pat][weaveAt & 3] - 1.f) * scale;
            weaveAt++;
            pos += advance - move;
            advance = 0.f;
        }
        pos += advance;
        // kept inside the range by reflection
        if (range <= 0) pos = 0.f;
        else {
            while (pos < 0.f || pos > range) pos = pos < 0.f ? -pos : 2.f * range - pos;
        }
        int back = (int)pos;
        const float* h = slot(written - 1 - back, bins);

        fr.passThrough();
        int split = std::max(1, (int)(splitHz / fr.binHz));
        for (int k = split; k < bins - 1; k++) {
            fr.oMag[0][k] = h[k];
            fr.oMag[1][k] = h[bins + k];
            fr.oFr[0][k] = h[2 * bins + k];
            fr.oFr[1][k] = h[3 * bins + k];
            fr.own[k] = back == 0 && !hold;
        }
    }
};

} // namespace farrago
