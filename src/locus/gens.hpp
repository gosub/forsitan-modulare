// locus - shared generators, after Farnell's practicals. Each is a small
// sound-making object the engines instantiate inside their voices.
#pragma once

#include "dsp.hpp"

namespace locus {

// Farnell's bilinear exponential random (ch. 36): a sign, and a magnitude
// e^(9m)/23000 for m uniform in [0,1), so values cluster hard around zero
// and reach about +-0.35.
inline float bilexp(Rng& rng) {
    float m = rng.uni();
    float v = std::exp(9.f * m) / 23000.f;
    return rng.uni() < 0.5f ? -v : v;
}

// A parabolic pressure pulse, 0 -> 1 -> 0 over `width` seconds (ch. 38
// cpulse): the signature of a drop hitting a hard surface. Under 20 ms it is
// heard as a click whose pitch falls as it widens.
struct Parabola {
    float x = 1.f, inc = 0.f, amp = 0.f;
    void fire(float sr, float width, float a) {
        x = 0.f;
        inc = 1.f / std::max(1.f, width * sr);
        amp = a;
    }
    bool live() const { return x < 1.f; }
    float step() {
        if (x >= 1.f) return 0.f;
        float d = x - 0.5f;
        float p = 1.f - 4.f * d * d;
        x += inc;
        return p * amp;
    }
};

// One resonant mode: a two-pole resonator with a decay time to -60 dB.
// The input is scaled so the ring's peak is about the input's peak.
struct Mode {
    float b1 = 0.f, b2 = 0.f, g = 0.f, y1 = 0.f, y2 = 0.f;
    void set(float sr, float hz, float decay, float gain) {
        hz = clampf(hz, 10.f, 0.45f * sr);
        float r = std::exp(-6.9f / (std::max(1e-3f, decay) * sr));
        float w = kTwoPi * hz / sr;
        b1 = 2.f * r * std::cos(w);
        b2 = -r * r;
        g = gain * (1.f - r) * 2.f;
    }
    float step(float x) {
        float y = g * x + b1 * y1 + b2 * y2;
        y2 = y1; y1 = y;
        return y;
    }
    void reset() { y1 = y2 = 0.f; }
};

template <int N>
struct ModeBank {
    Mode m[N];
    int n = N;
    float step(float x) {
        float y = 0.f;
        for (int i = 0; i < n; i++) y += m[i].step(x);
        return y;
    }
    void reset() { for (int i = 0; i < N; i++) m[i].reset(); }
};

// Farnell's running-water source (ch. 36, `waterflow`): a sine whose
// frequency jumps every `period` to depth + spread * bilexp, slewed over
// `slew`; only the rising slopes sound, at the square of the lowpassed rise.
// Each jump upward is a cavity shrinking: a short rising chirp.
struct WaterFlow {
    float phase = 0.f, freq = 800.f, target = 800.f, step = 0.f;
    int slewLeft = 0;
    float timer = 0.f;
    OnePole env;
    // set per block
    float period = 0.006f, depth = 800.f, spread = 1600.f, slew = 0.0027f;

    void init(float sr, Rng& rng) {
        env.setFreq(sr, 10.f);
        env.reset();
        freq = target = 800.f;
        slewLeft = 0;
        step = 0.f;
        phase = rng.uni();
        timer = rng.uni() * 0.006f;
    }
    float tick(float sr, Rng& rng) {
        timer -= 1.f / sr;
        if (timer <= 0.f) {
            // a little jitter on the clock keeps parallel streams apart
            timer += period * rng.range(0.8f, 1.2f);
            target = std::max(60.f, depth + spread * bilexp(rng));
            slewLeft = std::max(1, (int)(slew * sr));
            step = (target - freq) / slewLeft;
        }
        float prev = freq;
        if (slewLeft > 0) { freq += step; slewLeft--; }
        // the rise in Hz per sample at 44.1 kHz, as the original measures it
        float rise = clampf((freq - prev) * sr / 44100.f, 0.f, 1.f);
        float a = env.lp(rise) * 0.9f;
        phase += freq / sr;
        phase -= (float)(int)phase;
        return std::sin(kTwoPi * phase) * a * a * 0.3f * 10.f;
    }
};

// A drop into water (ch. 38, fig. 38.7): one ramp e drives a pitch that
// rises as a power of e toward F while the level falls as (1 - e)^4, so the
// bubble rings up as it dies.
struct WaterDrop {
    bool on = false;
    float e = 0.f, inc = 0.f, F = 500.f, n = 4.f, amp = 0.f;
    float phase = 0.f;
    OnePole soft, top;
    Ring<1024> lag; // the pitch runs 3 ms late
    int lagN = 1;
    float weight() const { return amp * (1.f - e); }
    void fire(float sr, float dur, float base, float expo, float a) {
        on = true;
        e = 0.f;
        inc = 1.f / std::max(1.f, dur * sr);
        F = base; n = expo; amp = a;
        phase = 0.f;
        soft.setFreq(sr, 12.f); soft.reset();
        top.setFreq(sr, 1000.f); top.reset();
        lag.clear();
        lagN = std::min(1000, (int)(0.003f * sr));
    }
    float tick(float sr) {
        if (!on) return 0.f;
        lag.push(e);
        float el = lag.tap(lagN);
        float f = F * std::pow(el, n);
        phase += f / sr;
        phase -= (float)(int)phase;
        float u = 1.f - e;
        float a = soft.lp(u * u * u * u);
        float y = top.lp(std::sin(kTwoPi * phase) * a * amp);
        e += inc;
        if (e >= 1.f) { e = 1.f; if (a < 1e-4f) on = false; }
        return y;
    }
};

// A surfacing bubble (ch. 35, the bubble factory): one ramp e falls 1 -> 0
// over 90 ms times the size; the pitch climbs base + 2000 (1 - e^4) as the
// cavity closes, base 100..400 Hz (small bubbles higher), and the level
// follows e^6 smoothed at 12 Hz.
struct Bubble {
    bool on = false;
    float e = 0.f, dec = 0.f, base = 200.f, sweep = 2000.f, amp = 0.f, phase = 0.f;
    OnePole smooth;
    float weight() const { return amp * e; }
    void fire(float sr, float size, float a, float pitch = 1.f) {
        on = true;
        e = 1.f;
        dec = 1.f / std::max(1.f, 0.09f * std::max(0.05f, size) * sr);
        base = (100.f + 300.f * (1.f - clampf(size, 0.f, 1.f))) * pitch;
        sweep = 2000.f * pitch;
        amp = a;
        phase = 0.f;
        smooth.setFreq(sr, 12.f);
        smooth.y = 0.f;
    }
    float tick(float sr) {
        if (!on) return 0.f;
        float e2 = e * e, e4 = e2 * e2;
        float f = base + sweep * (1.f - e4);
        phase += f / sr;
        phase -= (float)(int)phase;
        float a = smooth.lp(e4 * e2);
        e -= dec;
        if (e <= 0.f) { e = 0.f; if (a < 1e-4f) on = false; }
        return std::cos(kTwoPi * phase) * a * amp;
    }
};

// A slow random walk for gusts and swells: a lowpassed random target that
// changes every `hold` seconds on average. Output roughly 0..1.
struct Drift {
    float y = 0.5f, target = 0.5f, timer = 0.f, k = 0.f;
    void set(float sr, float tau) { k = 1.f - std::exp(-1.f / (std::max(1e-3f, tau) * sr)); }
    void reset(float v) { y = target = v; timer = 0.f; }
    float tick(float sr, Rng& rng, float hold) {
        timer -= 1.f / sr;
        if (timer <= 0.f) { timer = rng.expo(hold); target = rng.uni(); }
        y += k * (target - y);
        return y;
    }
};

} // namespace locus
