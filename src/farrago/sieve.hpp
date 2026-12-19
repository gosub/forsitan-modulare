// farrago - Sieve: some parts of the spectrum kept and the rest let go, or
// the other way round (ideas.md C13, after CDP's `hilite trace`, `blur
// suppress` and `blur scatter`, written here from their documented
// behaviour).
//
//   Keep loudest, Drop loudest  the COUNT loudest peaks of the mid, each
//                               WIDTH wide, chosen again RATE times a
//                               second (at the top, every frame)
//   Keep blocks, Drop blocks    COUNT blocks of the spectrum, each WIDTH
//                               wide, chosen at random RATE times a second
//
// Keep turns down what is not chosen, Drop what is, by DEPTH: at zero
// nothing changes, at the top it goes to silence. Each bin's gain glides
// over a few frames, so a new choice does not click.
#pragma once

#include "spectral.hpp"

namespace farrago {

struct Sieve : Spectral {
    enum { KEEP_LOUDEST, DROP_LOUDEST, KEEP_BLOCKS, DROP_BLOCKS, VARIANTS };

    std::vector<uint8_t> chosen;
    std::vector<float> gain;
    std::vector<int> peaks;
    float countKnob = 0.5f, rateHz = 4.f, widthKnob = 0.3f, depth = 0.75f;
    bool everyFrame = false;
    int renewIn = 0;

    const char* name() const override { return "Sieve"; }
    int variantCount() const override { return VARIANTS; }
    const char* variantName(int v) const override {
        static const char* names[VARIANTS] = {"Keep loudest", "Drop loudest", "Keep blocks", "Drop blocks"};
        return names[v];
    }
    const char* paramLabel(int i) const override {
        static const char* labels[4] = {"count", "rate", "width", "depth"};
        return labels[i];
    }

    // dropping the loudest, or keeping a few blocks, takes most of the
    // energy away (farrago_probe's level check)
    float trim() const override { return variant == DROP_LOUDEST || variant == KEEP_BLOCKS ? 1.4f : 1.f; }

    void prepareSpectral(float) override {
        int b = kMaxN / 2 + 1;
        chosen.assign(b, 0);
        gain.assign(b, 1.f);
        peaks.assign(b, 0);
    }

    void resetSpectral(Context&) override {
        std::fill(chosen.begin(), chosen.end(), 0);
        std::fill(gain.begin(), gain.end(), 1.f);
        renewIn = 0;
    }

    void control(Context&, const Controls& c) override {
        countKnob = c.p[0];
        everyFrame = c.p[1] >= 0.98f;
        rateHz = expmap(c.p[1], 0.25f, 50.f);
        widthKnob = c.p[2];
        // a quarter (-12 dB) at the middle of the knob
        float d = 1.f - c.p[3];
        depth = 1.f - d * d;
    }

    void choose(Context& ctx, Frame& fr) {
        int bins = fr.bins;
        Rng& rng = *ctx.rng;
        float scale = fr.n / 2048.f;
        std::fill(chosen.begin(), chosen.begin() + bins, 0);
        if (variant == KEEP_LOUDEST || variant == DROP_LOUDEST) {
            int count = 1 + (int)std::lround(countKnob * countKnob * 63.f);
            int half = (int)std::lround(widthKnob * 8.f * scale);
            // the local maxima of the mid, loudest first
            int np = 0;
            const float* m = fr.mag[2];
            for (int k = 2; k < bins - 2; k++)
                if (m[k] > m[k - 1] && m[k] >= m[k + 1] && m[k] > 1e-6f) peaks[np++] = k;
            int take = std::min(count, np);
            std::partial_sort(peaks.begin(), peaks.begin() + take, peaks.begin() + np,
                              [m](int a, int b) { return m[a] > m[b]; });
            for (int i = 0; i < take; i++)
                for (int k = std::max(1, peaks[i] - half); k <= std::min(bins - 2, peaks[i] + half); k++) chosen[k] = 1;
        } else {
            int count = 1 + (int)std::lround(countKnob * 31.f);
            int w = std::max(1, (int)std::lround(expmap(widthKnob, 2.f, 64.f) * scale));
            int top = std::min(bins - 2, (int)(16000.f / fr.binHz));
            int blocks = std::max(1, top / w);
            for (int i = 0; i < count; i++) {
                int b = rng.below(blocks);
                for (int k = std::max(1, b * w); k < std::min(top + 1, (b + 1) * w); k++) chosen[k] = 1;
            }
        }
    }

    void frame(Context& ctx, Frame& fr) override {
        int bins = fr.bins;
        fr.passThrough();
        if (everyFrame || --renewIn <= 0) {
            choose(ctx, fr);
            renewIn = std::max(1, (int)std::lround(ctx.sr / (rateHz * fr.hop)));
        }
        float d = depth;
        bool keep = variant == KEEP_LOUDEST || variant == KEEP_BLOCKS;
        for (int k = 1; k < bins - 1; k++) {
            float g = keep ? (chosen[k] ? 1.f : 1.f - d) : (chosen[k] ? 1.f - d : 1.f);
            gain[k] += 0.5f * (g - gain[k]);
            fr.oMag[0][k] *= gain[k];
            fr.oMag[1][k] *= gain[k];
        }
    }
};

} // namespace farrago
