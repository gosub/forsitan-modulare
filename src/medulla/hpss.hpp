// hpss.hpp - medulla's analysis: harmonic / percussive / residual separation
// by median filtering (Fitzgerald 2010, with the margin and the residual of
// Driedger, Mueller and Disch 2014).
//
// An STFT of the whole buffer; on its magnitude, a median along time per bin
// (what holds still is tonal: H~) and a median along frequency per frame
// (what is broadband is percussive: P~). The two estimates give three masks
// that sum to one, and each mask on the complex spectrum, resynthesised,
// gives a component. The ISTFT divides by the summed squared window sample
// by sample, so with the masks summing to one H + P + R is the input to
// rounding error, edges included.
//
// Offline and Rack-free: medulla runs it on its worker thread, and
// test/medulla_probe drives it directly. doc/design/medulla.md section 6 is
// the specification.

#pragma once

#include "fft.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <vector>

namespace medulla {

struct HpssParams {
    int fftSize = 4096;       // N_a, a power of two; hop is N_a / 4
    float hLenMs = 200.f;     // H LEN: the time median, ms
    float pLenHz = 500.f;     // P LEN: the frequency median, Hz
    float bias = 0.f;         // BIAS -1..+1: P~ is scaled by 4^bias
    float margin = 1.f;       // MARGIN, beta >= 1; at 1 the residual is empty
    bool binary = false;      // Mask: soft (Wiener-like) or binary
    bool linked = true;       // Stereo mask: one mask from the mid, or one per channel
};

// The median lengths in frames and bins, as the design states them: rounded,
// forced odd, at least 3.
inline int hpssOddAtLeast3(double x) {
    int n = (int)std::lround(x);
    if (n < 3) n = 3;
    if (!(n & 1)) n++;
    return n;
}
inline int hpssTimeFrames(const HpssParams& p, float sr) {
    return hpssOddAtLeast3(p.hLenMs * sr / 1000.0 / (p.fftSize / 4));
}
inline int hpssFreqBins(const HpssParams& p, float sr) {
    return hpssOddAtLeast3(p.pLenHz * p.fftSize / sr);
}

// The median of a window of `len` (odd) values sliding along n samples of
// x read with a stride, edges padded by repeating the end values. The
// window is kept sorted: each step overwrites the outgoing value with the
// incoming one and moves it to its place, so a step costs the distance it
// moves rather than a sort.
inline void slidingMedian(const float* x, int n, int stride, int len,
                          float* out, int ostride, std::vector<float>& win) {
    int h = len / 2;
    win.resize(len);
    auto at = [&](int i) {
        if (i < 0) i = 0;
        if (i > n - 1) i = n - 1;
        return x[(size_t)i * stride];
    };
    for (int j = 0; j < len; ++j) win[j] = at(j - h);
    std::sort(win.begin(), win.end());
    out[0] = win[h];
    float* w = win.data();
    for (int i = 1; i < n; ++i) {
        float gone = at(i - 1 - h);
        float come = at(i + h);
        if (gone != come) {
            // find the outgoing value (any copy of it will do)
            int k = (int)(std::lower_bound(w, w + len, gone) - w);
            if (k >= len) k = len - 1;
            w[k] = come;
            while (k > 0 && w[k - 1] > w[k]) { std::swap(w[k - 1], w[k]); --k; }
            while (k < len - 1 && w[k + 1] < w[k]) { std::swap(w[k + 1], w[k]); ++k; }
        }
        out[(size_t)i * ostride] = w[h];
    }
}

// Separate `channels` (1 or 2) buffers of `length` samples into h, p and r
// (each resized to length per channel). r is left all zeros when margin <= 1.
// Returns false if cancelled or out of memory; the outputs are then
// meaningless. progress, if given, goes 0..1.
inline bool hpss(const float* const* in, int channels, size_t length, float sr,
                 const HpssParams& prm,
                 std::vector<float>* h, std::vector<float>* p, std::vector<float>* r,
                 const std::atomic<bool>* cancel = nullptr,
                 std::atomic<float>* progress = nullptr) {
    try {
        const int N = prm.fftSize;
        const int hop = N / 4;
        const int B = N / 2 + 1;
        const bool residual = prm.margin > 1.f;
        const float beta = std::max(1.f, prm.margin);
        const float beta2 = beta * beta;
        const float biasGain = std::pow(4.f, prm.bias);
        const int Lt = hpssTimeFrames(prm, sr);
        const int Lf = std::min(hpssFreqBins(prm, sr), B | 1);
        const long T = (long)((length + hop - 1) / hop) + 1;   // frame t centred at t * hop
        auto cancelled = [&]() { return cancel && cancel->load(std::memory_order_relaxed); };

        for (int c = 0; c < channels; ++c) {
            h[c].assign(length, 0.f);
            p[c].assign(length, 0.f);
            r[c].assign(length, 0.f);
        }
        if (length == 0) return true;

        RealFft fft;
        if (!fft.init(N)) return false;
        AlignedBuf win(N), frame(N), spec(N), specL(N), out(N);
        AlignedBuf sh(N), sp(N), sr_(N);
        hann(win.p, N);

        // the summed squared window under each sample, for the ISTFT
        std::vector<float> wsq(length, 0.f);
        for (long t = 0; t < T; ++t) {
            long start = t * hop - N / 2;
            for (int i = 0; i < N; ++i) {
                long n = start + i;
                if (n >= 0 && n < (long)length) wsq[(size_t)n] += win[i] * win[i];
            }
        }

        auto loadFrame = [&](int c, long t, float* dst) {
            long start = t * hop - N / 2;
            const float* x = in[c];
            for (int i = 0; i < N; ++i) {
                long n = start + i;
                dst[i] = (n >= 0 && n < (long)length) ? x[(size_t)n] * win[i] : 0.f;
            }
        };
        // bin k of an ordered spectrum, as (re, im)
        auto bin = [N](const float* s, int k, float& re, float& im) {
            if (k == 0) { re = s[0]; im = 0.f; }
            else if (k == N / 2) { re = s[1]; im = 0.f; }
            else { re = s[2 * k]; im = s[2 * k + 1]; }
        };
        auto scaleBin = [N](const float* s, float* d, int k, float g) {
            if (k == 0) d[0] = s[0] * g;
            else if (k == N / 2) d[1] = s[1] * g;
            else { d[2 * k] = s[2 * k] * g; d[2 * k + 1] = s[2 * k + 1] * g; }
        };

        // Linked: one group of both channels, masks from the mid. Independent:
        // one group per channel.
        int groups = (prm.linked || channels == 1) ? 1 : channels;
        std::vector<float> mag((size_t)T * B), harm((size_t)T * B);
        std::vector<float> perc(B), medWin;
        const float invN = 1.f / N;

        for (int g = 0; g < groups; ++g) {
            int c0 = (groups == 1) ? 0 : g;
            int c1 = (groups == 1) ? channels : g + 1;
            float base = (float)g / groups, span = 1.f / groups;

            // pass 1: magnitude spectrogram (of the mid when linked)
            for (long t = 0; t < T; ++t) {
                if (cancelled()) return false;
                float* m = &mag[(size_t)t * B];
                if (c1 - c0 == 2) {
                    loadFrame(c0, t, frame.p);
                    fft.forward(frame.p, specL.p);
                    loadFrame(c0 + 1, t, frame.p);
                    fft.forward(frame.p, spec.p);
                    for (int k = 0; k < B; ++k) {
                        float ar, ai, br, bi;
                        bin(specL.p, k, ar, ai);
                        bin(spec.p, k, br, bi);
                        m[k] = 0.5f * std::hypot(ar + br, ai + bi);
                    }
                }
                else {
                    loadFrame(c0, t, frame.p);
                    fft.forward(frame.p, spec.p);
                    for (int k = 0; k < B; ++k) {
                        float re, im;
                        bin(spec.p, k, re, im);
                        m[k] = std::hypot(re, im);
                    }
                }
                if (progress && (t & 63) == 0)
                    progress->store(base + span * 0.3f * t / T, std::memory_order_relaxed);
            }

            // the harmonic estimate: a median along time, per bin
            for (int k = 0; k < B; ++k) {
                if (cancelled()) return false;
                slidingMedian(&mag[k], (int)T, B, Lt, &harm[k], B, medWin);
                if (progress && (k & 63) == 0)
                    progress->store(base + span * (0.3f + 0.3f * k / B), std::memory_order_relaxed);
            }

            // pass 2: masks per frame (the percussive estimate is a median
            // along this frame's bins), applied to each channel's spectrum
            for (long t = 0; t < T; ++t) {
                if (cancelled()) return false;
                const float* m = &mag[(size_t)t * B];
                const float* hm = &harm[(size_t)t * B];
                slidingMedian(m, B, 1, Lf, perc.data(), 1, medWin);
                for (int c = c0; c < c1; ++c) {
                    loadFrame(c, t, frame.p);
                    fft.forward(frame.p, spec.p);
                    for (int k = 0; k < B; ++k) {
                        float H = hm[k] + 1e-9f;
                        float P = perc[k] * biasGain + 1e-9f;
                        float mh, mp;
                        if (prm.binary) {
                            mh = (H / P > beta) ? 1.f : 0.f;
                            mp = (P / H >= beta) ? 1.f : 0.f;
                        }
                        else {
                            float H2 = H * H, P2 = P * P;
                            mh = H2 / (H2 + beta2 * P2);
                            mp = P2 / (P2 + beta2 * H2);
                        }
                        float mr = std::max(0.f, 1.f - mh - mp);
                        scaleBin(spec.p, sh.p, k, mh);
                        scaleBin(spec.p, sp.p, k, mp);
                        if (residual) scaleBin(spec.p, sr_.p, k, mr);
                    }
                    long start = t * hop - N / 2;
                    float* dsts[3] = { h[c].data(), p[c].data(), r[c].data() };
                    float* srcs[3] = { sh.p, sp.p, sr_.p };
                    for (int j = 0; j < (residual ? 3 : 2); ++j) {
                        fft.inverse(srcs[j], out.p);
                        float* d = dsts[j];
                        for (int i = 0; i < N; ++i) {
                            long n = start + i;
                            if (n >= 0 && n < (long)length)
                                d[(size_t)n] += out[i] * win[i] * invN;
                        }
                    }
                }
                if (progress && (t & 63) == 0)
                    progress->store(base + span * (0.6f + 0.4f * t / T), std::memory_order_relaxed);
            }
        }

        for (int c = 0; c < channels; ++c) {
            for (size_t n = 0; n < length; ++n) {
                float g = wsq[n] > 1e-6f ? 1.f / wsq[n] : 0.f;
                h[c][n] *= g;
                p[c][n] *= g;
                r[c][n] *= g;
            }
        }
        if (progress) progress->store(1.f, std::memory_order_relaxed);
        return true;
    }
    catch (...) {
        return false;
    }
}

} // namespace medulla
