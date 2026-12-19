// farrago - the spectral core every spectral engine stands on.
//
// A short-time Fourier transform with a periodic Hann window at both ends,
// hop N/4, N = 1024, 2048 or 4096 (the module's menu). Every hop the last N
// input samples of each channel are analysed into magnitude, phase and
// instantaneous frequency per bin, for L, R and the mid (L + R) / 2, and
// the engine's frame() writes the frame to be heard: a magnitude and a
// frequency per bin and channel, and per bin whether the phase is the one
// the engine gives (own) or runs on from the last frame at that frequency.
// A bin the engine leaves where it found it with its own analysed phase is
// the input, so an engine with nothing to do is the input, delayed by N.
//
// Latency: an output sample is complete once the last frame covering it
// has been added, which is N samples after it came in.
//
// Engines take their decisions on the mid and apply them to both channels,
// so the stereo image holds.
//
// The FFT is medulla's wrapper over pffft (Rack-free, namespace medulla).
// No allocation after prepare(): everything is sized for N = 4096.
#pragma once

#include "engine.hpp"
#include "../medulla/fft.hpp"

#include <cstdint>
#include <cstring>
#include <vector>

namespace farrago {

// princarg: the angle brought into -pi..pi
inline float wrapPi(float a) {
    a = std::fmod(a + kPi, 2.f * kPi);
    if (a < 0.f) a += 2.f * kPi;
    return a - kPi;
}

// What an engine reads and writes once per hop.
struct Frame {
    int n = 2048, bins = 1025, hop = 512;
    float sr = 48000.f;
    float binHz = 23.4375f;
    // analysis: 0 = L, 1 = R, 2 = mid. Magnitudes are scaled so that a sine
    // of amplitude A (1.0 = 5 V) reads A at its peak bin; frequencies are in
    // bins (fractional), phases in radians.
    const float* mag[3];
    const float* ph[3];
    const float* fr[3];
    // synthesis, per channel; own[k] set: the phase is oPh, else it runs on
    // from the last frame at oFr
    float* oMag[2];
    float* oFr[2];
    float* oPh[2];
    uint8_t* own;

    // the input, untouched
    void passThrough() {
        for (int c = 0; c < 2; c++) {
            std::memcpy(oMag[c], mag[c], sizeof(float) * bins);
            std::memcpy(oFr[c], fr[c], sizeof(float) * bins);
            std::memcpy(oPh[c], ph[c], sizeof(float) * bins);
        }
        std::memset(own, 1, bins);
    }
};

// Bins moved to new places. Two bins landing on one place add their
// power, and the louder gives the place its frequency and phase. A bin
// that lands where it was, at the frequency it had, keeps its own phase.
struct BinMover {
    std::vector<float> loud;
    void prepare(int bins) { loud.assign(bins, 0.f); }
    // the range [a, b] is rebuilt from nothing
    void begin(Frame& f, int a, int b) {
        for (int c = 0; c < 2; c++)
            for (int k = a; k <= b; k++) f.oMag[c][k] = 0.f;
        for (int k = a; k <= b; k++) loud[k] = -1.f;
    }
    // bin k (magnitudes m[0..2], L R mid) to place d at frequency f (bins)
    void add(Frame& fr, const float* const* m, int k, int d, float f, bool ownOk) {
        if (d < 1 || d > fr.bins - 2) return;
        for (int c = 0; c < 2; c++) {
            float o = fr.oMag[c][d];
            fr.oMag[c][d] = std::sqrt(o * o + m[c][k] * m[c][k]);
        }
        if (m[2][k] > loud[d]) {
            loud[d] = m[2][k];
            fr.oFr[0][d] = fr.oFr[1][d] = f;
            fr.own[d] = ownOk && d == k;
            fr.oPh[0][d] = fr.ph[0][k];
            fr.oPh[1][d] = fr.ph[1][k];
        }
    }
    // a place nothing landed on keeps silent, and its phase runs on
    void end(Frame& fr, int a, int b) {
        for (int k = a; k <= b; k++)
            if (loud[k] < 0.f) fr.own[k] = 0;
    }
};

// Log-spaced bands from 20 Hz to 20 kHz, for curves that must not depend on
// the FFT size or the sample rate.
struct LogBands {
    int count = 64;
    std::vector<float> place; // per bin: its band, fractional; -1 outside
    void prepare(int maxBins) { place.assign(maxBins, -1.f); }
    void setup(int bands, int bins, float binHz) {
        count = bands;
        float l = std::log(1000.f);
        for (int k = 0; k < bins; k++) {
            float hz = k * binHz;
            place[k] = hz < 20.f || hz > 20000.f ? -1.f : bands * std::log(hz / 20.f) / l;
        }
    }
    // a curve of count values at bin k, linear between band centres
    float at(const float* curve, int k) const {
        float p = place[k];
        if (p < 0.f) p = 0.f;
        p -= 0.5f;
        if (p <= 0.f) return curve[0];
        int i = (int)p;
        if (i >= count - 1) return curve[count - 1];
        float f = p - i;
        return curve[i] + (curve[i + 1] - curve[i]) * f;
    }
};

struct Spectral : Engine {
    static const int kMaxN = 4096;
    static const int kSizes = 3;

    medulla::RealFft fft[kSizes];
    medulla::AlignedBuf time, spec, back;
    std::vector<float> window[kSizes];
    std::vector<float> in[2];      // input rings, kMaxN each
    std::vector<float> ola[2];     // output accumulators, 2 * kMaxN each
    std::vector<float> mag[3], ph[3], fr[3], prevPh[3];
    std::vector<float> oMag[2], oFr[2], oPh[2], acc[2];
    std::vector<uint8_t> own;
    int n = 2048, hop = 512, sizeIdx = 1;
    int64_t t = 0;   // samples in
    float sr = 48000.f;
    bool first = true;
    Frame f;

    const char* family() const override { return "Spectral"; }
    int latency() const override { return n; }
    int maxLatency() const override { return kMaxN; }
    bool usesFftSize() const override { return true; }

    static int sizeIndex(int size) { return size <= 1024 ? 0 : size >= 4096 ? 2 : 1; }

    void prepare(float s) override {
        sr = s;
        time.resize(kMaxN);
        spec.resize(kMaxN);
        back.resize(kMaxN);
        for (int i = 0; i < kSizes; i++) {
            int size = 1024 << i;
            if (fft[i].n != size) fft[i].init(size);
            window[i].resize(size);
            medulla::hann(window[i].data(), size);
        }
        for (int c = 0; c < 2; c++) {
            in[c].assign(kMaxN, 0.f);
            ola[c].assign(2 * kMaxN, 0.f);
            oMag[c].assign(kMaxN / 2 + 1, 0.f);
            oFr[c].assign(kMaxN / 2 + 1, 0.f);
            oPh[c].assign(kMaxN / 2 + 1, 0.f);
            acc[c].assign(kMaxN / 2 + 1, 0.f);
        }
        for (int c = 0; c < 3; c++) {
            mag[c].assign(kMaxN / 2 + 1, 0.f);
            ph[c].assign(kMaxN / 2 + 1, 0.f);
            fr[c].assign(kMaxN / 2 + 1, 0.f);
            prevPh[c].assign(kMaxN / 2 + 1, 0.f);
        }
        own.assign(kMaxN / 2 + 1, 1);
        prepareSpectral(s);
    }

    void reset(Context& ctx) override {
        sizeIdx = sizeIndex(ctx.fftSize);
        n = 1024 << sizeIdx;
        hop = n / 4;
        t = 0;
        first = true;
        for (int c = 0; c < 2; c++) {
            std::fill(in[c].begin(), in[c].end(), 0.f);
            std::fill(ola[c].begin(), ola[c].end(), 0.f);
            std::fill(acc[c].begin(), acc[c].end(), 0.f);
        }
        for (int c = 0; c < 3; c++) std::fill(prevPh[c].begin(), prevPh[c].end(), 0.f);
        f.n = n;
        f.bins = n / 2 + 1;
        f.hop = hop;
        f.sr = sr;
        f.binHz = sr / n;
        for (int c = 0; c < 3; c++) {
            f.mag[c] = mag[c].data();
            f.ph[c] = ph[c].data();
            f.fr[c] = fr[c].data();
        }
        for (int c = 0; c < 2; c++) {
            f.oMag[c] = oMag[c].data();
            f.oFr[c] = oFr[c].data();
            f.oPh[c] = oPh[c].data();
        }
        f.own = own.data();
        resetSpectral(ctx);
    }

    // engine side
    virtual void prepareSpectral(float s) { (void)s; }
    virtual void resetSpectral(Context& ctx) = 0;
    virtual void frame(Context& ctx, Frame& fr) = 0;

    void analyse() {
        const float* w = window[sizeIdx].data();
        int bins = n / 2 + 1;
        int mask = kMaxN - 1;
        // a sine of amplitude A peaks at A * N / 4 through a Hann window
        float scale = 4.f / n;
        float expect = 2.f * kPi * hop / n; // phase advance per hop, per bin
        float toBins = n / (2.f * kPi * hop);
        // the two spectra; the mid is their mean
        for (int c = 0; c < 2; c++) {
            for (int i = 0; i < n; i++) time[i] = in[c][(t - n + i) & mask] * w[i];
            fft[sizeIdx].forward(time.p, c == 0 ? spec.p : back.p);
        }
        for (int k = 0; k < bins; k++) {
            float re[3], im[3];
            if (k == 0) { re[0] = spec[0]; im[0] = 0.f; re[1] = back[0]; im[1] = 0.f; }
            else if (k == n / 2) { re[0] = spec[1]; im[0] = 0.f; re[1] = back[1]; im[1] = 0.f; }
            else { re[0] = spec[2 * k]; im[0] = spec[2 * k + 1]; re[1] = back[2 * k]; im[1] = back[2 * k + 1]; }
            re[2] = 0.5f * (re[0] + re[1]);
            im[2] = 0.5f * (im[0] + im[1]);
            for (int c = 0; c < 3; c++) {
                float m = std::sqrt(re[c] * re[c] + im[c] * im[c]) * scale;
                float p = std::atan2(im[c], re[c]);
                mag[c][k] = m;
                ph[c][k] = p;
                fr[c][k] = first ? (float)k : k + wrapPi(p - prevPh[c][k] - expect * k) * toBins;
                prevPh[c][k] = p;
            }
        }
        first = false;
    }

    void synthesise() {
        const float* w = window[sizeIdx].data();
        int bins = n / 2 + 1;
        int mask = 2 * kMaxN - 1;
        float adv = 2.f * kPi * hop / n;
        // Hann twice at hop N/4 sums to 1.5; the inverse is unscaled (N);
        // magnitudes were scaled by 4 / N
        float norm = (n / 4.f) / (1.5f * n);
        for (int c = 0; c < 2; c++) {
            for (int k = 0; k < bins; k++) {
                float p = own[k] ? oPh[c][k] : acc[c][k] + adv * oFr[c][k];
                p = wrapPi(p);
                acc[c][k] = p;
                float m = oMag[c][k];
                float re = m * std::cos(p), im = m * std::sin(p);
                if (k == 0) spec[0] = re;
                else if (k == n / 2) spec[1] = re;
                else { spec[2 * k] = re; spec[2 * k + 1] = im; }
            }
            fft[sizeIdx].inverse(spec.p, time.p);
            // the frame covers input t - n .. t - 1, which the output plays
            // n samples later
            for (int i = 0; i < n; i++) ola[c][(t + i) & mask] += time[i] * w[i] * norm;
        }
    }

    void process(Context& ctx, const float* inL, const float* inR, float* outL, float* outR) override {
        int imask = kMaxN - 1, omask = 2 * kMaxN - 1;
        for (int i = 0; i < kBlock; i++) {
            in[0][t & imask] = inL[i];
            in[1][t & imask] = inR[i];
            // the sample that entered n samples ago is complete
            int64_t o = t;
            outL[i] = ola[0][o & omask];
            outR[i] = ola[1][o & omask];
            ola[0][o & omask] = 0.f;
            ola[1][o & omask] = 0.f;
            t++;
            if (t % hop == 0) {
                analyse();
                frame(ctx, f);
                synthesise();
            }
        }
    }
};

} // namespace farrago
