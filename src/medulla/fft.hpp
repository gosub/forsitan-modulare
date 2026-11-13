// fft.hpp - a real FFT for medulla, on pffft (which Rack ships and links).
//
// Rack's dsp::RealFFT is the same library behind a Rack header; this keeps
// the engine headers free of Rack so test/medulla_probe can drive them alone.
//
// Spectra are pffft's ordered layout: s[0] = DC, s[1] = Nyquist (both real),
// then (re, im) for bins 1 .. N/2 - 1 at s[2k], s[2k + 1]. The inverse is
// unscaled, as pffft's: forward then inverse multiplies by N.
//
// Everything sits in namespace medulla, members inline: each src/*.cpp is its
// own translation unit in one plugin, so file-scope types must not collide
// (see tools/release/check_symbols.py).

#pragma once

#include <pffft.h>
#include <cmath>
#include <cstddef>
#include <cstring>

namespace medulla {

// An aligned float buffer: pffft wants 16-byte alignment for SIMD.
struct AlignedBuf {
    float* p = nullptr;
    int n = 0;
    AlignedBuf() {}
    explicit AlignedBuf(int count) { resize(count); }
    ~AlignedBuf() { release(); }
    AlignedBuf(const AlignedBuf&) = delete;
    AlignedBuf& operator=(const AlignedBuf&) = delete;
    void resize(int count) {
        release();
        if (count <= 0) return;
        p = (float*)pffft_aligned_malloc(sizeof(float) * (size_t)count);
        if (p) {
            n = count;
            std::memset(p, 0, sizeof(float) * (size_t)count);
        }
    }
    void release() {
        if (p) pffft_aligned_free(p);
        p = nullptr;
        n = 0;
    }
    void zero() { if (p) std::memset(p, 0, sizeof(float) * (size_t)n); }
    float& operator[](int i) { return p[i]; }
    const float& operator[](int i) const { return p[i]; }
};

struct RealFft {
    PFFFT_Setup* setup = nullptr;
    AlignedBuf work;
    int n = 0;

    RealFft() {}
    explicit RealFft(int size) { init(size); }
    ~RealFft() { if (setup) pffft_destroy_setup(setup); }
    RealFft(const RealFft&) = delete;
    RealFft& operator=(const RealFft&) = delete;

    // size must be a power of two >= 32 (pffft's minimum for real transforms)
    bool init(int size) {
        if (setup) pffft_destroy_setup(setup);
        setup = pffft_new_setup(size, PFFFT_REAL);
        n = setup ? size : 0;
        work.resize(size);
        return setup != nullptr && work.p != nullptr;
    }
    // in and out must be aligned, N floats each, and may not alias
    void forward(const float* in, float* out) {
        pffft_transform_ordered(setup, in, out, work.p, PFFFT_FORWARD);
    }
    // unscaled: the result is N times the signal
    void inverse(const float* in, float* out) {
        pffft_transform_ordered(setup, in, out, work.p, PFFFT_BACKWARD);
    }
};

// Hann window of length n, periodic (sums to a constant at hop n/4 and n/2).
inline void hann(float* w, int n) {
    for (int i = 0; i < n; ++i)
        w[i] = 0.5f - 0.5f * (float)std::cos(2.0 * 3.14159265358979323846 * i / n);
}

} // namespace medulla
