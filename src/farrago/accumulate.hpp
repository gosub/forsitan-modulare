// farrago - Accumulate: each band of the spectrum holds what it had until
// something louder arrives in it (ideas.md C1, after CDP's `focus accu` and
// `superaccu`, written here from their documented behaviour). The spectrum
// fills with the sound's peaks and renews only where the input pushes
// harder than what is held, which decays meanwhile.
//
// GLIDE moves what is held up or down in pitch; a partial that leaves the
// top comes back in at the bottom, faded at both ends as a Shepard tone is,
// so the tails rise or fall without end. The snap variants put each captured
// partial on the nearest semitone or chord note of ROOT.
//
// Decisions are taken on the mid: a band is captured when the mid is louder
// there than what the mid holds, and then L and R are captured together.
#pragma once

#include "spectral.hpp"

namespace farrago {

struct Accumulate : Spectral {
    enum { FREE, SEMITONES, MAJOR, MINOR, VARIANTS };

    std::vector<float> heldM, heldL, heldR, heldF; // F in Hz
    std::vector<float> nM, nL, nR, nF;             // scratch for the glide
    std::vector<uint8_t> fresh;                    // captured this frame
    float decay = 1.f;     // per hop
    float glide = 0.f;     // octaves per second
    float rootSemis = 0.f; // above C
    float threshold = 0.f; // amplitude, 1.0 = 5 V
    bool clear = false;

    const char* name() const override { return "Accumulate"; }
    int variantCount() const override { return VARIANTS; }
    const char* variantName(int v) const override {
        static const char* names[VARIANTS] = {"Free", "Semitones", "Major", "Minor"};
        return names[v];
    }
    const char* paramLabel(int i) const override {
        static const char* labels[4] = {"decay", "glide", "root", "threshold"};
        if (i == 2 && variant == FREE) return "-";
        return labels[i];
    }
    float pitchSpan(int i) const override { return i == 2 ? 1.f : 0.f; }

    void prepareSpectral(float) override {
        int b = kMaxN / 2 + 1;
        for (std::vector<float>* v : {&heldM, &heldL, &heldR, &heldF, &nM, &nL, &nR, &nF}) v->assign(b, 0.f);
        fresh.assign(b, 0);
    }

    void resetSpectral(Context&) override {
        std::fill(heldM.begin(), heldM.end(), 0.f);
        std::fill(heldL.begin(), heldL.end(), 0.f);
        std::fill(heldR.begin(), heldR.end(), 0.f);
        std::fill(heldF.begin(), heldF.end(), 0.f);
        clear = false;
    }

    void control(Context& ctx, const Controls& c) override {
        // DECAY: the time to fall 60 dB, 0.2 s to 60 s; at the top, never
        float hopSec = (float)hop / ctx.sr;
        if (c.p[0] >= 0.99f) decay = 1.f;
        else decay = std::exp(-6.9078f * hopSec / expmap(c.p[0], 0.2f, 60.f));
        // GLIDE: still in the middle, up to 4 octaves a second either way
        float x = (c.p[1] - 0.5f) * 2.f;
        float a = std::fabs(x) < 0.06f ? 0.f : (std::fabs(x) - 0.06f) / 0.94f;
        glide = (x < 0.f ? -4.f : 4.f) * a * a;
        rootSemis = 12.f * c.p[2];
        threshold = dbToGain(-80.f + 60.f * clampf(c.p[3], 0.f, 1.f));
        if (c.press) clear = true;
    }

    // the frequency a captured partial is held at
    float snap(float hz) const {
        if (variant == FREE || hz <= 0.f) return hz;
        static const float kC0 = 16.3516f;
        float s = 12.f * std::log2(hz / kC0) - rootSemis;
        float q;
        if (variant == SEMITONES) {
            q = std::round(s);
        } else {
            static const float major[3] = {0.f, 4.f, 7.f}, minor[3] = {0.f, 3.f, 7.f};
            const float* deg = variant == MAJOR ? major : minor;
            float oct = std::floor(s / 12.f) * 12.f;
            q = oct;
            float best = 1e9f;
            for (int o = -1; o <= 1; o++)
                for (int d = 0; d < 3; d++) {
                    float cand = oct + 12.f * o + deg[d];
                    if (std::fabs(cand - s) < best) { best = std::fabs(cand - s); q = cand; }
                }
        }
        return kC0 * std::pow(2.f, (q + rootSemis) / 12.f);
    }

    void frame(Context& ctx, Frame& fr) override {
        int bins = fr.bins;
        float binHz = fr.binHz;
        float lo = 25.f, top = std::min(16000.f, 0.45f * ctx.sr);
        float span = std::log2(top / lo);
        if (clear) {
            resetSpectral(ctx);
        }

        for (int k = 0; k < bins; k++) {
            heldM[k] *= decay;
            heldL[k] *= decay;
            heldR[k] *= decay;
        }

        // the glide moves what is held; two partials meeting in one band
        // leave the louder
        if (glide != 0.f) {
            float ratio = std::pow(2.f, glide * fr.hop / ctx.sr);
            std::fill(nM.begin(), nM.begin() + bins, 0.f);
            std::fill(nL.begin(), nL.begin() + bins, 0.f);
            std::fill(nR.begin(), nR.begin() + bins, 0.f);
            std::fill(nF.begin(), nF.begin() + bins, 0.f);
            for (int k = 1; k < bins - 1; k++) {
                if (heldM[k] <= 0.f) continue;
                float f = heldF[k] * ratio;
                if (f > top) f *= lo / top;
                else if (f < lo) f *= top / lo;
                int d = (int)std::lround(f / binHz);
                if (d < 1 || d > bins - 2) continue;
                if (heldM[k] > nM[d]) {
                    nM[d] = heldM[k]; nL[d] = heldL[k]; nR[d] = heldR[k]; nF[d] = f;
                }
            }
            heldM.swap(nM); heldL.swap(nL); heldR.swap(nR); heldF.swap(nF);
        }

        // capture
        std::fill(fresh.begin(), fresh.begin() + bins, 0);
        for (int k = 1; k < bins - 1; k++) {
            float m = fr.mag[2][k];
            if (m < threshold) continue;
            float hz = fr.fr[2][k] * binHz;
            int d = k;
            if (variant != FREE) {
                hz = snap(hz);
                d = (int)std::lround(hz / binHz);
                if (d < 1 || d > bins - 2) continue;
            }
            if (m >= heldM[d]) {
                heldM[d] = m;
                heldL[d] = fr.mag[0][k];
                heldR[d] = fr.mag[1][k];
                heldF[d] = hz;
                // left where it was found, with its own phase, it is the input
                fresh[d] = variant == FREE && glide == 0.f;
            }
        }

        bool shepard = glide != 0.f;
        fr.own[0] = fr.own[bins - 1] = 1;
        for (int c = 0; c < 2; c++) {
            fr.oMag[c][0] = fr.oMag[c][bins - 1] = 0.f;
            fr.oPh[c][0] = fr.oPh[c][bins - 1] = 0.f;
        }
        for (int k = 1; k < bins - 1; k++) {
            float w = 1.f;
            if (shepard && heldF[k] > 0.f) {
                // a raised cosine over the bottom and the top octave
                float o = std::log2(heldF[k] / lo);
                float e = clampf(std::min(o, span - o), 0.f, 1.f);
                w = 0.5f - 0.5f * std::cos(kPi * e);
            }
            fr.oMag[0][k] = heldL[k] * w;
            fr.oMag[1][k] = heldR[k] * w;
            float b = heldF[k] / binHz;
            fr.oFr[0][k] = fr.oFr[1][k] = b;
            fr.own[k] = fresh[k];
            fr.oPh[0][k] = fr.ph[0][k];
            fr.oPh[1][k] = fr.ph[1][k];
        }
        clear = false;
    }
};

} // namespace farrago
