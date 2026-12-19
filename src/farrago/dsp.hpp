// farrago - shared DSP primitives. Rack-free, header-only (after locus).
//
// Everything here is allocation-free after construction and takes its sample
// rate explicitly, so the offline probe drives it without Rack.
#pragma once

#include <cmath>
#include <cstdint>
#include <cstring>
#include <algorithm>

namespace farrago {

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

// One-pole lowpass (matched pole).
struct OnePole {
    float y = 0.f, a = 0.f;
    void setFreq(float sr, float hz) { a = std::exp(-kTwoPi * clampf(hz, 1.f, 0.49f * sr) / sr); }
    float lp(float x) { y = x + a * (y - x); return y; }
    void reset() { y = 0.f; }
};

struct DcBlock {
    float x1 = 0.f, y1 = 0.f, r = 0.995f;
    void setSampleRate(float sr) { r = std::exp(-kTwoPi * 10.f / sr); }
    float step(float x) { float y = x - x1 + r * y1; x1 = x; y1 = y; return y; }
    void reset() { x1 = y1 = 0.f; }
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

inline int nextPow2(int n) {
    int p = 1;
    while (p < n) p <<= 1;
    return p;
}

// A pattern of yes and no at a given share. RANDOM 0 spreads the yeses
// evenly (an accumulator: a share of 1/3 is every third), 1 draws each one
// by chance at the same share, between them a mix of the two.
struct Pattern {
    float acc = 0.f;
    void reset() { acc = 0.f; }
    bool next(Rng& rng, float share, float randomness) {
        if (rng.uni() < randomness) return rng.uni() < share;
        acc += share;
        if (acc >= 1.f) { acc -= 1.f; return true; }
        return false;
    }
};

} // namespace farrago
