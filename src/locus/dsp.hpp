// locus - shared DSP primitives. Rack-free, header-only.
//
// Everything here is allocation-free after construction and takes its sample
// rate explicitly, so the offline probe drives it without Rack.
#pragma once

#include <cmath>
#include <cstdint>
#include <cstring>
#include <algorithm>

namespace locus {

static const float kPi = 3.14159265358979f;
static const float kTwoPi = 6.28318530717959f;

// xoshiro128** seeded through splitmix64. One per module instance: the same
// seed gives the same output, bit for bit.
struct Rng {
    uint32_t s[4] = {1, 2, 3, 4};

    void seed(uint64_t x) {
        for (int i = 0; i < 4; i++) {
            x += 0x9E3779B97F4A7C15ull;
            uint64_t z = x;
            z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
            z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
            s[i] = (uint32_t)((z ^ (z >> 31)) >> 16);
        }
        if (!(s[0] | s[1] | s[2] | s[3])) s[0] = 1;
    }
    static uint32_t rotl(uint32_t x, int k) { return (x << k) | (x >> (32 - k)); }
    uint32_t next() {
        uint32_t r = rotl(s[1] * 5, 7) * 9;
        uint32_t t = s[1] << 9;
        s[2] ^= s[0]; s[3] ^= s[1]; s[1] ^= s[2]; s[0] ^= s[3];
        s[2] ^= t; s[3] = rotl(s[3], 11);
        return r;
    }
    // [0, 1)
    float uni() { return (next() >> 8) * (1.f / 16777216.f); }
    // [-1, 1)
    float bi() { return 2.f * uni() - 1.f; }
    float range(float a, float b) { return a + (b - a) * uni(); }
    // exponential with the given mean (the gap of a Poisson process)
    float expo(float mean) { return -mean * std::log(1.f - uni() * 0.9999999f); }
    // roughly normal, mean 0, sd 1 (sum of four uniforms, rescaled)
    float gauss() { return (uni() + uni() + uni() + uni() - 2.f) * 1.7320508f; }
    bool chance(float p) { return uni() < p; }
    int below(int n) { return (int)(uni() * n) % std::max(1, n); }
};

inline float clampf(float x, float a, float b) { return std::min(std::max(x, a), b); }
inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }
// exponential map of 0..1 onto [a, b], both > 0
inline float expmap(float t, float a, float b) { return a * std::pow(b / a, clampf(t, 0.f, 1.f)); }
inline float dbToGain(float db) { return std::pow(10.f, db * 0.05f); }

// One-pole parameter smoother, time constant in seconds.
struct Smooth {
    float y = 0.f, k = 1.f;
    void setTime(float sr, float tau) { k = 1.f - std::exp(-1.f / (std::max(1e-5f, tau) * sr)); }
    float step(float x) { y += k * (x - y); return y; }
    void jump(float x) { y = x; }
};

// One-pole lowpass (matched pole), also gives the highpass as x - lp.
struct OnePole {
    float y = 0.f, a = 0.f;
    void setFreq(float sr, float hz) { a = std::exp(-kTwoPi * clampf(hz, 1.f, 0.49f * sr) / sr); }
    float lp(float x) { y = x + a * (y - x); return y; }
    float hp(float x) { return x - lp(x); }
    void reset() { y = 0.f; }
};

// Topology-preserving state variable filter (Simper). Gives LP, BP, HP from
// one update; bp is unity gain at the centre when read as bpNorm.
struct Svf {
    float ic1 = 0.f, ic2 = 0.f;
    float g = 0.f, k = 1.f, a1 = 0.f, a2 = 0.f, a3 = 0.f;
    float lpOut = 0.f, bpOut = 0.f, hpOut = 0.f;

    void set(float sr, float hz, float q) {
        g = std::tan(kPi * clampf(hz, 5.f, 0.45f * sr) / sr);
        k = 1.f / std::max(0.05f, q);
        a1 = 1.f / (1.f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }
    void tick(float x) {
        float v3 = x - ic2;
        float v1 = a1 * ic1 + a2 * v3;
        float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.f * v1 - ic1;
        ic2 = 2.f * v2 - ic2;
        lpOut = v2; bpOut = v1; hpOut = x - k * v1 - v2;
    }
    float lp(float x) { tick(x); return lpOut; }
    float bp(float x) { tick(x); return bpOut; }
    float bpNorm(float x) { tick(x); return bpOut * k; }
    float hp(float x) { tick(x); return hpOut; }
    void reset() { ic1 = ic2 = 0.f; }
};

// Pd's bp~: a two-pole resonator whose pole radius is 1 - w/Q, with Pd's
// own gain normalisation. Farnell's Q values (30, 60, 1200) are tuned for
// this filter, not for an RBJ biquad, so it is reproduced as is.
struct PdBp {
    float c1 = 0.f, c2 = 0.f, g = 0.f, y1 = 0.f, y2 = 0.f;
    void set(float sr, float hz, float q) {
        float w = kTwoPi * clampf(hz, 1.f, 0.45f * sr) / sr;
        float r = clampf(1.f - w / std::max(0.01f, q), 0.f, 0.99999f);
        c1 = 2.f * std::cos(w) * r;
        c2 = -r * r;
        float o = 1.f - r;
        g = 2.f * o * (o + r * w);
    }
    float step(float x) {
        float y = g * x + c1 * y1 + c2 * y2;
        y2 = y1; y1 = y;
        return y;
    }
    void reset() { y1 = y2 = 0.f; }
};

// Pink noise, Paul Kellet's economy filter on white. Unit-ish RMS.
struct Pink {
    float b0 = 0.f, b1 = 0.f, b2 = 0.f;
    float step(float white) {
        b0 = 0.99765f * b0 + white * 0.0990460f;
        b1 = 0.96300f * b1 + white * 0.2965164f;
        b2 = 0.57000f * b2 + white * 1.0526913f;
        return (b0 + b1 + b2 + white * 0.1848f) * 0.25f;
    }
};

// Brown noise: leaky integrated white, rescaled to about unit RMS.
// Leaky-integrated white noise. The leak corner (38 Hz) and the level per
// hertz do not depend on the sample rate; the defaults are 48 kHz's.
struct Brown {
    float y = 0.f, a = 0.995f, g = 0.1f;
    void setSampleRate(float sr) {
        a = std::exp(-kTwoPi * 38.2f / sr);
        g = 0.1f * std::sqrt(48000.f / sr);
    }
    void reset() { y = 0.f; }
    float step(float white) {
        y = a * y + g * white;
        return y * 1.6f;
    }
};

struct DcBlock {
    float x1 = 0.f, y1 = 0.f, r = 0.995f;
    void setSampleRate(float sr) { r = std::exp(-kTwoPi * 10.f / sr); }
    float step(float x) { float y = x - x1 + r * y1; x1 = x; y1 = y; return y; }
};

// Smooth soft limit: linear up to the knee, then a rational curve that
// approaches `ceiling` and never passes it.
inline float softLimit(float x, float ceiling) {
    float knee = 0.7f * ceiling;
    float a = std::fabs(x);
    if (a <= knee) return x;
    float room = ceiling - knee;
    float over = a - knee;
    float y = knee + room * over / (over + room);
    return x < 0.f ? -y : y;
}

// A short ring of mono samples read at a fractional delay (linear
// interpolation). Size is a power of two.
template <int N>
struct Ring {
    float buf[N];
    int w = 0;
    Ring() { clear(); }
    void clear() { std::memset(buf, 0, sizeof(buf)); w = 0; }
    void push(float x) { buf[w] = x; w = (w + 1) & (N - 1); }
    // d in samples, 0 = the last pushed
    float read(float d) const {
        d = clampf(d, 0.f, (float)(N - 2));
        int i = (int)d;
        float f = d - (float)i;
        float a = buf[(w - 1 - i) & (N - 1)];
        float b = buf[(w - 2 - i) & (N - 1)];
        return a + (b - a) * f;
    }
    float tap(int d) const { return buf[(w - 1 - d) & (N - 1)]; }
};

// Attack/decay envelope that runs once: linear attack, exponential decay.
struct Burst {
    float v = 0.f, inc = 0.f, dec = 0.f;
    bool rising = false;
    void fire(float sr, float attack, float decay, float peak = 1.f) {
        rising = attack > 0.f;
        inc = rising ? peak / (attack * sr) : 0.f;
        if (!rising) v = peak;
        dec = std::exp(-6.9f / (std::max(1e-4f, decay) * sr)); // -60 dB in `decay`
        top = peak;
    }
    float top = 1.f;
    float step() {
        if (rising) {
            v += inc;
            if (v >= top) { v = top; rising = false; }
        } else {
            v *= dec;
        }
        return v;
    }
    bool done() const { return !rising && v < 1e-4f; }
};

} // namespace locus
