// locus - the liquid's building blocks: van den Doel's bubble, a noise
// burst for splashes and impacts, a returning random walk. Water, Rain and
// Surf build on them.
#pragma once

#include "dsp.hpp"

namespace locus {

// A bubble after van den Doel ("Physically based models for liquid
// sounds", ACM TAP 2(4), 2005). Radius r: it rings at the Minnaert
// frequency f0 = 3 / r (r in metres: 3 kHz at 1 mm), dies away at
// d = 0.13 / r + 0.0072 r^-3/2 per second, and climbs as it rises,
// f(t) = f0 (1 + xi d t); the paper finds xi near 0.1. The impulse response
// a sin(2 pi integral f) e^-dt is a complex rotator: one rotation per sample
// for the pitch, a second, fixed one that turns the first for the climb,
// the decay folded into the state.
struct VdBubble {
    bool on = false;
    float zr = 0.f, zi = 0.f; // state: amplitude and phase
    float rr = 1.f, ri = 0.f; // rotation per sample: the pitch
    float qr = 1.f, qi = 0.f; // rotation of the rotation: the climb
    float g = 1.f;            // decay per sample
    float w = 0.f;            // what it is still worth
    int src = 0, wait = 0;
    float weight() const { return w; }
    // rMm the radius in mm, dMul a factor on the damping (a vapour
    // bubble condenses: it dies faster than air would); false if it
    // would ring above the band
    bool fire(float sr, float rMm, float xi, float amp, int s, int delay = 0, float dMul = 1.f) {
        float r = std::max(rMm, 0.05f) * 1e-3f;
        float f0 = 3.f / r;
        float fmax = 0.42f * sr;
        if (f0 > fmax) return false;
        float d = (0.13f / r + 0.0072f / (r * std::sqrt(r))) * dMul;
        float sigma = std::max(0.f, xi) * d;
        // the climb stops short of the band edge at the -80 dB point
        float t80 = 9.21f / d;
        if (f0 * (1.f + sigma * t80) > fmax) sigma = (fmax / f0 - 1.f) / t80;
        float w0 = kTwoPi * f0 / sr, dw = kTwoPi * f0 * sigma / (sr * sr);
        rr = std::cos(w0); ri = std::sin(w0);
        qr = std::cos(dw); qi = std::sin(dw);
        zr = amp; zi = 0.f;
        g = std::exp(-d / sr);
        w = amp;
        src = s; wait = delay;
        on = true;
        return true;
    }
    float step() {
        if (wait > 0) { wait--; return 0.f; }
        float nr = zr * rr - zi * ri, ni = zr * ri + zi * rr;
        zr = nr * g; zi = ni * g;
        float tr = rr * qr - ri * qi;
        ri = rr * qi + ri * qr; rr = tr;
        return zi;
    }
    // once a block: keep the rotation on the unit circle, end when quiet
    void tidy() {
        float m = 1.5f - 0.5f * (rr * rr + ri * ri);
        rr *= m; ri *= m;
        if (wait > 0) return;
        w = std::sqrt(zr * zr + zi * zi);
        if (w < 2e-5f) on = false;
    }
};

// A burst of noise, lowpassed or highpassed: the splash a bubble enters
// with, a drop's impact.
struct NoiseBurst {
    float e = 0.f, k = 0.f, amp = 0.f;
    OnePole tone;
    float hp = 0.f; // 0 lowpassed, 1 highpassed
    void fire(float sr, float ms, float a, float hz, bool high) {
        e = 1.f; k = std::exp(-1.f / (std::max(0.05f, ms) * 0.001f * sr));
        amp = a; tone.setFreq(sr, hz); hp = high ? 1.f : 0.f;
    }
    float step(Rng& rng) {
        if (e < 1e-4f) return 0.f;
        float n = rng.bi() * e * amp;
        e *= k;
        float lp = tone.lp(n);
        return hp > 0.5f ? n - lp : lp;
    }
};

// A random walk that returns to 0 (Ornstein-Uhlenbeck), sd about 1, time
// constant tau seconds: gushes, flutter.
struct Walk {
    float x = 0.f, tau = 1.f;
    void step(Rng& rng, float dt) {
        float a = dt / tau;
        x += -x * a + std::sqrt(2.f * a) * rng.gauss();
    }
};

// a radius from the power law r^-beta between lo and hi (mm)
inline float bubbleRadius(Rng& rng, float lo, float hi, float beta) {
    float e = 1.f - beta;
    float a = std::pow(lo, e), b = std::pow(hi, e);
    return std::pow(a + rng.uni() * (b - a), 1.f / e);
}

} // namespace locus
