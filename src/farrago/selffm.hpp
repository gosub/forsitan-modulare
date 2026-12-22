// farrago - Self FM: the signal read out of a short delay at a place it
// sets itself (an idea from zelfgesprek, taken as an idea only). From a
// light shimmer to the sound tearing itself apart.
//
// The read sits 10 ms behind the writing, plus DEPTH times a control
// signal (DEPTH up to 2 x 10 ms for 1.0, which is 5 V), plus BIAS. The control is, by
// variant, the input (Input), what the engine is putting out (Output: it
// reads itself), or the other channel's input (Cross), smoothed by a
// lowpass at SMOOTH. FEEDBACK writes the output back into the delay; the
// engine's output is turned down by half, in dB, of the 1 / (1 - feedback^2)
// a still loop adds to the power of a broad sound (the moving read and the
// limiter lose the rest), so more feedback is more ringing, not more level. The loop is highpassed at 10 Hz: at full FEEDBACK it
// would hold a drift of the bias or of the input for 26 dB more than it is.
//
// The 10 ms are the engine's latency, so with DEPTH at zero and BIAS at
// its centre the wet path is the input, delayed as the dry one is.
#pragma once

#include "engine.hpp"
#include <vector>

namespace farrago {

struct SelfFm : Engine {
    enum { INPUT, OUTPUT, CROSS, VARIANTS };

    std::vector<float> ring[2];
    int mask = 0;
    int64_t n = 0;
    float sr = 48000.f;
    int lat = 480;
    float ctl[2] = {0.f, 0.f}, last[2] = {0.f, 0.f};
    OnePole smooth[2];
    DcBlock drift[2];
    float depth = 0.f, bias = 0.f, feedback = 0.f, level = 1.f;

    const char* name() const override { return "Self FM"; }
    const char* family() const override { return "Time"; }
    int variantCount() const override { return VARIANTS; }
    const char* variantName(int v) const override {
        static const char* names[VARIANTS] = {"Input", "Output", "Cross"};
        return names[v];
    }
    const char* paramLabel(int i) const override {
        static const char* labels[4] = {"depth", "bias", "smooth", "feedback"};
        return labels[i];
    }
    int latency() const override { return lat; }

    void prepare(float s) override {
        sr = s;
        lat = (int)std::lround(0.01f * s);
        int size = nextPow2(3 * lat + 2 * kBlock + 8);
        mask = size - 1;
        for (int c = 0; c < 2; c++) ring[c].assign(size, 0.f);
    }

    void reset(Context&) override {
        for (int c = 0; c < 2; c++) {
            std::fill(ring[c].begin(), ring[c].end(), 0.f);
            smooth[c].reset();
            drift[c].reset();
            drift[c].setSampleRate(sr);
            ctl[c] = last[c] = 0.f;
        }
        n = 0;
    }

    void control(Context&, const Controls& c) override {
        // DEPTH: 0 to 2 (10 ms a unit), squared, a half at the default
        depth = 2.f * c.p[0] * c.p[0];
        float b = (c.p[1] - 0.5f) * 2.f;
        bias = b * std::fabs(b); // up to 10 ms either way
        for (int k = 0; k < 2; k++) smooth[k].setFreq(sr, expmap(c.p[2], 20.f, 20000.f));
        feedback = 0.95f * (c.p[3] - 0.5f) * 2.f;
        level = std::sqrt(std::sqrt(1.f - feedback * feedback));
    }

    // d samples behind sample n, cubic (Hermite) between samples: the read
    // moves all the time. Counted back from n, so the precision holds
    // however long it runs.
    float readBack(int c, float d) const {
        float df = std::floor(d);
        float f = d - df;
        int64_t i = n - (int64_t)df - 1;
        f = 1.f - f;
        if (f >= 1.f) { i++; f = 0.f; }
        const std::vector<float>& r = ring[c];
        float y0 = r[(i - 1) & mask], y1 = r[i & mask], y2 = r[(i + 1) & mask], y3 = r[(i + 2) & mask];
        float c1 = 0.5f * (y2 - y0);
        float c2 = y0 - 2.5f * y1 + 2.f * y2 - 0.5f * y3;
        float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * f + c2) * f + c1) * f + y1;
    }

    void process(Context&, const float* inL, const float* inR, float* outL, float* outR) override {
        const float* in[2] = {inL, inR};
        float* out[2] = {outL, outR};
        float most = (float)(3 * lat - 4);
        for (int i = 0; i < kBlock; i++) {
            float y[2];
            for (int c = 0; c < 2; c++) {
                float src = variant == INPUT ? in[c][i] : variant == OUTPUT ? last[c] : in[1 - c][i];
                ctl[c] = smooth[c].lp(clampf(src, -2.f, 2.f));
                float d = lat * (1.f + depth * ctl[c] + bias);
                d = clampf(d, 2.f, most);
                // the sample written now is at n; the read is d behind it
                ring[c][n & mask] = in[c][i];
                y[c] = readBack(c, d);
            }
            for (int c = 0; c < 2; c++) {
                // FEEDBACK into what was just written, limited so it cannot run away
                ring[c][n & mask] = in[c][i] + softLimit(feedback * drift[c].step(y[c]), 2.f);
                last[c] = y[c];
                out[c][i] = y[c] * level;
            }
            n++;
        }
    }
};

} // namespace farrago
