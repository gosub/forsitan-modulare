// rng.hpp - lusor's randomness: one stream per layer, derived from the seed.
// doc/design/lusor.md 4.5 is the specification.
//
// A layer never shares a stream with another, and each stream is derived
// again for every phrase (and, in the melody, for every bar) from the seed
// and a pair of indices. So how many numbers one bar happens to draw changes
// nothing after it: raising DENSITY redraws the melody's rhythm and leaves
// the chord progression alone, and a phrase that repeats earlier material
// draws the same numbers as the first time.
//
// The generator and the weighted choice are written out here rather than
// taken from <random>, whose distributions differ between standard
// libraries: the same seed must give the same notes on every platform.

#pragma once

#include <cmath>
#include <cstdint>

namespace lusor {

enum Layer { L_FORM = 1, L_HARMONY, L_LEFT, L_RIGHT, L_PERFORM };

inline uint64_t mix64(uint64_t z) {
    z += 0x9E3779B97F4A7C15ull;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}

// splitmix64: small, fast, and good enough for a few hundred draws a bar.
struct Rng {
    uint64_t s;
    explicit Rng(uint64_t seed = 1) : s(seed) {}

    uint64_t next() {
        uint64_t z = (s += 0x9E3779B97F4A7C15ull);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        return z ^ (z >> 31);
    }
    // [0, 1)
    double uniform() { return (double)(next() >> 11) * (1.0 / 9007199254740992.0); }
    // Always draws, whatever p is, so a knob that moves p does not shift the
    // numbers every later decision sees.
    bool chance(double p) { return uniform() < p; }
    // lo..hi, both included
    int range(int lo, int hi) { return lo + (int)(uniform() * (double)(hi - lo + 1)); }
    // -1..1
    double bipolar() { return 2.0 * uniform() - 1.0; }

    // An index drawn in proportion to w[]. The temperature is VARIATION: below
    // 1 the likely choices get likelier, above 1 the table flattens. A weight
    // of zero stays zero at any temperature, which is what keeps STRICT a
    // fence rather than a pull. Returns -1 when every weight is zero.
    int pick(const double* w, int n, double temperature = 1.0) {
        double u = uniform();
        double t[64];
        if (n > 64) n = 64;
        double sum = 0.0;
        double inv = 1.0 / (temperature < 0.05 ? 0.05 : temperature);
        for (int i = 0; i < n; ++i) {
            t[i] = w[i] > 0.0 ? std::pow(w[i], inv) : 0.0;
            sum += t[i];
        }
        if (!(sum > 0.0)) return -1;
        double x = u * sum, acc = 0.0;
        int last = -1;
        for (int i = 0; i < n; ++i) {
            if (t[i] <= 0.0) continue;
            acc += t[i];
            last = i;
            if (x < acc) return i;
        }
        return last;
    }
};

// The stream of one layer for one (a, b): a phrase and a bar, a piece of
// material and a purpose.
inline Rng stream(uint64_t seed, int layer, uint64_t a, uint64_t b) {
    uint64_t h = mix64(seed ^ 0x6C75736F72ull);
    h = mix64(h ^ ((uint64_t)layer * 0x100000001B3ull));
    h = mix64(h ^ (a + 0x9E3779B97F4A7C15ull));
    h = mix64(h ^ (b * 0xD6E8FEB86659FD93ull + 1));
    return Rng(h);
}

// VARIATION 0..1 as a sampling temperature.
inline double temperatureOf(float variation) {
    if (variation < 0.f) variation = 0.f;
    if (variation > 1.f) variation = 1.f;
    return 0.45 + 1.3 * variation;
}

} // namespace lusor
