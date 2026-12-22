// farrago - Fold: the bins of a band of the spectrum moved, not reshaped
// (ideas.md C13, after CDP's `specfold`, `strange invert` and `focus exag`,
// written here from their documented behaviour).
//
//   Fold        the band folded like paper, FOLDS times: a sweep that rises
//               through it goes up and down, FOLDS times over
//   Invert      the band turned upside down, AMOUNT of the way: half way,
//               the whole band falls on its centre
//   Shuffle     blocks of the band swapped at random, AMOUNT of them,
//               renewed RATE times a second
//   Exaggerate  the peaks of the band raised and its troughs lowered against
//               their neighbourhood, WIDTH wide, at the band's own energy
//
// A moved bin takes its frequency through the same map as its place, so a
// partial lands where its bin does. SCATTER pushes each bin off its place
// by a small offset of its own that wanders from frame to frame.
//
// HOLD freezes the band where it is: the frame at the press is played on.
#pragma once

#include "spectral.hpp"

namespace farrago {

struct Fold : Spectral {
    enum { FOLD, INVERT, SHUFFLE, EXAGGERATE, VARIANTS };
    static const int kBlockBins = 4; // Shuffle's block, at N = 2048

    std::vector<float> fzM[3], fzF[3], fzP[2]; // the frozen frame
    std::vector<float> scatter;                // per bin, -1..1
    std::vector<float> loud;                   // the mid's loudest per dest
    std::vector<float> cum;                    // Exaggerate's running sum
    std::vector<int> perm;                     // Shuffle's blocks
    float lowHz = 200.f, highHz = 3000.f, amount = 0.5f, p4 = 0.5f;
    bool hold = false, frozen = false;
    int renewIn = 0;

    const char* name() const override { return "Fold"; }
    int variantCount() const override { return VARIANTS; }
    const char* variantName(int v) const override {
        static const char* names[VARIANTS] = {"Fold", "Invert", "Shuffle", "Exaggerate"};
        return names[v];
    }
    const char* paramLabel(int i) const override {
        static const char* third[VARIANTS] = {"folds", "amount", "amount", "amount"};
        static const char* fourth[VARIANTS] = {"scatter", "scatter", "rate", "width"};
        if (i == 0) return "low";
        if (i == 1) return "high";
        return i == 2 ? third[variant] : fourth[variant];
    }

    void prepareSpectral(float) override {
        int b = kMaxN / 2 + 1;
        for (int c = 0; c < 3; c++) { fzM[c].assign(b, 0.f); fzF[c].assign(b, 0.f); }
        for (int c = 0; c < 2; c++) fzP[c].assign(b, 0.f);
        scatter.assign(b, 0.f);
        loud.assign(b, 0.f);
        cum.assign(b + 1, 0.f);
        perm.assign(b, 0);
    }

    void resetSpectral(Context& ctx) override {
        for (size_t k = 0; k < scatter.size(); k++) scatter[k] = ctx.rng->uni() * 2.f - 1.f;
        for (size_t k = 0; k < perm.size(); k++) perm[k] = (int)k;
        frozen = false;
        renewIn = 0;
    }

    void control(Context&, const Controls& c) override {
        lowHz = expmap(c.p[0], 20.f, 2000.f);
        highHz = expmap(c.p[1], 400.f, 20000.f);
        if (lowHz > highHz) std::swap(lowHz, highHz);
        amount = c.p[2];
        p4 = c.p[3];
        hold = c.hold;
    }

    // where a place x in 0..1 of the band goes
    float map(float x) const {
        if (variant == FOLD) {
            // one fold is the band as it is; a frequency just outside an edge
            // must not be turned back in, or its bin would lose its phase
            if (amount <= 0.f) return x;
            float folds = 1.f + 7.f * amount;
            float u = std::fmod(std::max(0.f, x) * folds, 2.f);
            return u <= 1.f ? u : 2.f - u;
        }
        return x + amount * (1.f - 2.f * x); // INVERT
    }

    void frame(Context& ctx, Frame& fr) override {
        int bins = fr.bins;
        // HOLD: the frame at the press is kept and played on
        if (hold && !frozen) {
            for (int c = 0; c < 3; c++) {
                std::memcpy(fzM[c].data(), fr.mag[c], sizeof(float) * bins);
                std::memcpy(fzF[c].data(), fr.fr[c], sizeof(float) * bins);
            }
            frozen = true;
        } else if (!hold) {
            frozen = false;
        }
        const float* mag[3];
        const float* frq[3];
        for (int c = 0; c < 3; c++) {
            mag[c] = frozen ? fzM[c].data() : fr.mag[c];
            frq[c] = frozen ? fzF[c].data() : fr.fr[c];
        }

        // everything is the input to start with
        for (int c = 0; c < 2; c++) {
            std::memcpy(fr.oMag[c], mag[c], sizeof(float) * bins);
            std::memcpy(fr.oFr[c], frq[c], sizeof(float) * bins);
            std::memcpy(fr.oPh[c], fr.ph[c], sizeof(float) * bins);
        }
        // a frozen bin runs on at its frozen frequency
        std::memset(fr.own, frozen ? 0 : 1, bins);

        int a = std::max(1, (int)std::lround(lowHz / fr.binHz));
        int b = std::min(bins - 2, (int)std::lround(highHz / fr.binHz));
        if (b - a < 2) return;
        float width = (float)(b - a);

        if (variant == EXAGGERATE) {
            exaggerate(fr, mag, a, b);
            return;
        }

        // the band is rebuilt from nothing
        for (int c = 0; c < 2; c++)
            for (int k = a; k <= b; k++) fr.oMag[c][k] = 0.f;
        for (int k = a; k <= b; k++) loud[k] = -1.f;

        float sc = 0.f;
        if (variant != SHUFFLE) {
            sc = p4 * p4 * 0.25f;
            // the offsets wander
            for (int k = a; k <= b; k++) {
                float s = scatter[k] + (ctx.rng->uni() - 0.5f) * 0.2f;
                scatter[k] = s > 1.f ? 2.f - s : s < -1.f ? -2.f - s : s;
            }
        } else {
            renewShuffle(ctx, fr, a, b);
        }

        int blk = std::max(1, kBlockBins * fr.n / 2048);
        for (int k = a; k <= b; k++) {
            int d;
            float f;
            if (variant == SHUFFLE) {
                int blkIdx = (k - a) / blk;
                int to = perm[blkIdx];
                d = a + to * blk + (k - a) % blk;
                if (d > b) d = k;
                f = frq[2][k] + (d - k);
            } else {
                float off = sc * scatter[k];
                float y = clampf(map((k - a) / width) + off, 0.f, 1.f);
                d = a + (int)std::lround(y * width);
                float yf = clampf(map((frq[2][k] - a) / width) + off, -0.5f, 1.5f);
                f = a + yf * width;
            }
            // two bins on one place: their power adds, the louder gives
            // the frequency and the phase
            for (int c = 0; c < 2; c++) {
                float m = mag[c][k];
                float o = fr.oMag[c][d];
                fr.oMag[c][d] = std::sqrt(o * o + m * m);
            }
            if (mag[2][k] > loud[d]) {
                loud[d] = mag[2][k];
                fr.oFr[0][d] = fr.oFr[1][d] = f;
                bool same = d == k && std::fabs(f - frq[2][k]) < 1e-3f && !frozen;
                fr.own[d] = same;
                fr.oPh[0][d] = fr.ph[0][k];
                fr.oPh[1][d] = fr.ph[1][k];
            }
        }
        // a place nothing landed on keeps silent, and its phase runs on
        for (int k = a; k <= b; k++)
            if (loud[k] < 0.f) fr.own[k] = 0;
    }

    void renewShuffle(Context& ctx, Frame& fr, int a, int b) {
        int blk = std::max(1, kBlockBins * fr.n / 2048);
        int count = (b - a) / blk + 1;
        if (--renewIn > 0) return;
        float rate = expmap(p4, 0.1f, 20.f);
        renewIn = std::max(1, (int)std::lround(ctx.sr / (rate * fr.hop)));
        for (int i = 0; i < count; i++) perm[i] = i;
        for (int i = 0; i < count; i++) {
            if (ctx.rng->uni() >= amount) continue;
            int j = (int)(ctx.rng->uni() * count);
            if (j >= count) j = count - 1;
            std::swap(perm[i], perm[j]);
        }
    }

    void exaggerate(Frame& fr, const float* const* mag, int a, int b) {
        if (amount <= 0.f) return;
        int half = std::max(1, (int)std::lround(expmap(p4, 1.f, 64.f) * fr.n / 2048));
        cum[a] = 0.f;
        for (int k = a; k <= b; k++) cum[k + 1] = cum[k] + mag[2][k];
        float e = 3.f * amount;
        float before = 0.f, after = 0.f;
        for (int k = a; k <= b; k++) {
            int lo = std::max(a, k - half), hi = std::min(b, k + half);
            float mean = (cum[hi + 1] - cum[lo]) / (hi - lo + 1);
            float g = std::pow((mag[2][k] + 1e-9f) / (mean + 1e-9f), e);
            g = std::min(g, 1000.f);
            loud[k] = g;
            before += mag[2][k] * mag[2][k];
            after += mag[2][k] * mag[2][k] * g * g;
        }
        float norm = after > 0.f ? std::sqrt(before / after) : 0.f;
        for (int k = a; k <= b; k++)
            for (int c = 0; c < 2; c++) fr.oMag[c][k] = mag[c][k] * loud[k] * norm;
    }
};

} // namespace farrago
