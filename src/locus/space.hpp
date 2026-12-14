// locus - placing sounds: the shared distance law, a placed point (Spot),
// a placed stereo bed (Bed), the block bus they write into, and the
// instance's diffuser.
//
// Distance cues, after Farnell chapters 5 and 6: level falls with distance,
// air takes the highs, the reflected share grows, and the image narrows.
// Direction: constant-power pan plus an interaural time difference, the far
// channel delayed by up to 0.66 ms.
#pragma once

#include "dsp.hpp"

namespace locus {

static const int kBlock = 32;

// What every engine writes into during one block: the direct sound in
// stereo, a mono send to the diffuser, and the discrete events.
struct Bus {
    float l[kBlock], r[kBlock], send[kBlock];
    uint8_t event[kBlock];
    void clear() {
        std::memset(l, 0, sizeof(l));
        std::memset(r, 0, sizeof(r));
        std::memset(send, 0, sizeof(send));
        std::memset(event, 0, sizeof(event));
    }
};

// The distance law. DISTANCE sets a reference distance; an emitter sits at
// that distance times its own factor, so a flock keeps its depth as a whole
// moves away.
struct Space {
    float sr = 48000.f;
    float ref = 3.f; // metres

    // DISTANCE 0..1 onto 2..200 m, exponential: each tenth of the knob
    // multiplies the distance by about 1.6
    static float metres(float distance) { return expmap(distance, 2.f, 200.f); }
    void setDistance(float distance) { ref = metres(distance); }

    // Level: a softened inverse law, (3/r)^0.6, unity at 3 m and about
    // -21 dB at 200 m. The true 1/r gives -36 dB, which leaves the far end of
    // the knob unusable without the Level knob; the softer law keeps the
    // knob playable and lets the other cues carry the distance.
    static float gain(float r) { return std::min(1.6f, std::pow(3.f / std::max(r, 0.5f), 0.6f)); }
    // Air absorption: the cutoff of a one-pole lowpass, 20 kHz near, about
    // 3 kHz at 200 m.
    static float airCutoff(float r) { return std::max(1500.f, 20000.f / (1.f + r / 35.f)); }
    // The reflected share: 0 close, toward 1 far (20 m is the crossover).
    static float diffuse(float r) { return r / (r + 20.f); }
};

// A placed point. update() at control rate, put() per sample.
struct Spot {
    Ring<512> ring; // the far channel's delay, enough for 0.66 ms at 384 kHz
    OnePole air;
    float gL = 0.f, gR = 0.f, gS = 0.f;   // current gains
    float tL = 0.f, tR = 0.f, tS = 0.f;   // targets
    float k = 0.f;                        // gain glide per sample
    float itd = 0.f;                      // samples on the delayed side
    bool leftLate = false;

    void reset() {
        ring.clear(); air.reset();
        gL = gR = gS = tL = tR = tS = 0.f;
    }
    // az: -1 left .. +1 right. factor: this emitter's distance relative to
    // the reference. jump: take the new gains at once (a new event).
    void update(const Space& sp, float az, float factor, bool jump = false) {
        float r = std::max(1.f, sp.ref * factor);
        float g = Space::gain(r);
        float s = Space::diffuse(r);
        float a = clampf(az, -1.f, 1.f) * (1.f - 0.5f * s); // far images narrow
        float th = (a + 1.f) * 0.25f * kPi;
        tL = g * std::cos(th) * (1.f - 0.35f * s);
        tR = g * std::sin(th) * (1.f - 0.35f * s);
        tS = g * (0.25f + 1.2f * s);
        air.setFreq(sp.sr, Space::airCutoff(r));
        itd = std::fabs(a) * 0.00066f * sp.sr;
        leftLate = a > 0.f;
        k = 1.f - std::exp(-1.f / (0.005f * sp.sr));
        if (jump) { gL = tL; gR = tR; gS = tS; }
    }
    void put(float x, Bus& b, int i) {
        gL += k * (tL - gL); gR += k * (tR - gR); gS += k * (tS - gS);
        float y = air.lp(x);
        ring.push(y);
        float late = ring.read(itd);
        float l = leftLate ? late : y;
        float r = leftLate ? y : late;
        b.l[i] += gL * l;
        b.r[i] += gR * r;
        b.send[i] += gS * y;
    }
};

// A placed stereo bed: two decorrelated signals, spread across the field.
struct Bed {
    OnePole airL, airR;
    float g = 0.f, t = 0.f, gs = 0.f, ts = 0.f, k = 0.f;
    float width = 1.f;

    void reset() { airL.reset(); airR.reset(); g = t = gs = ts = 0.f; }
    void update(const Space& sp, float factor, float w = 1.f) {
        float r = std::max(1.f, sp.ref * factor);
        float s = Space::diffuse(r);
        t = Space::gain(r) * (1.f - 0.35f * s);
        ts = Space::gain(r) * (0.25f + 1.2f * s);
        airL.setFreq(sp.sr, Space::airCutoff(r));
        airR.setFreq(sp.sr, Space::airCutoff(r));
        width = clampf(w, 0.f, 1.f) * (1.f - 0.4f * s);
        k = 1.f - std::exp(-1.f / (0.02f * sp.sr));
    }
    void put(float xl, float xr, Bus& b, int i) {
        g += k * (t - g); gs += k * (ts - gs);
        float l = airL.lp(xl), r = airR.lp(xr);
        float m = 0.5f * (l + r), d = 0.5f * (l - r) * width;
        b.l[i] += g * (m + d);
        b.r[i] += g * (m - d);
        b.send[i] += gs * m;
    }
};

// Schroeder allpass on a fixed ring.
struct Allpass {
    Ring<4096> ring;
    int d = 1;
    float g = 0.55f;
    float step(float x) {
        float z = ring.tap(d - 1);
        float y = z - g * x;
        ring.push(x + g * y);
        return y;
    }
};

// The instance's diffuser: space, not a room. The mono send goes through
// a tapped delay of early reflections, 2 to 30 ms (the precedence window, so
// the direct sound keeps the position and the reflections add space), each
// channel its own taps, into three allpasses per channel and a lowpass. It
// has no feedback loop: everything is gone within about 300 ms.
struct Diffuser {
    static const int kTaps = 6;
    Ring<16384> early;
    int tapL[kTaps], tapR[kTaps];
    float gainL[kTaps], gainR[kTaps];
    Allpass apL[3], apR[3];
    OnePole lpL, lpR;

    void init(float sr, Rng& rng) {
        early.clear();
        for (int i = 0; i < kTaps; i++) {
            // spread over the window, jittered, later taps quieter
            float lo = 0.002f + 0.028f * i / kTaps, hi = 0.002f + 0.028f * (i + 1) / kTaps;
            tapL[i] = std::min(16380, (int)(rng.range(lo, hi) * sr));
            tapR[i] = std::min(16380, (int)(rng.range(lo, hi) * sr));
            float g = 0.55f * std::pow(0.8f, (float)i);
            gainL[i] = (i & 1) ? -g : g;
            gainR[i] = (i & 1) ? g : -g;
        }
        static const float msL[3] = {4.7f, 7.3f, 11.1f}, msR[3] = {5.3f, 8.1f, 12.7f};
        for (int i = 0; i < 3; i++) {
            apL[i].ring.clear(); apR[i].ring.clear();
            apL[i].d = std::max(1, std::min(4094, (int)(msL[i] * 0.001f * sr)));
            apR[i].d = std::max(1, std::min(4094, (int)(msR[i] * 0.001f * sr)));
        }
        lpL.reset(); lpR.reset();
        lpL.setFreq(sr, 7000.f);
        lpR.setFreq(sr, 7000.f);
    }
    void step(float x, float& l, float& r) {
        early.push(x);
        float a = 0.f, b = 0.f;
        for (int i = 0; i < kTaps; i++) {
            a += gainL[i] * early.tap(tapL[i]);
            b += gainR[i] * early.tap(tapR[i]);
        }
        for (int i = 0; i < 3; i++) { a = apL[i].step(a); b = apR[i].step(b); }
        l = lpL.lp(a);
        r = lpR.lp(b);
    }
};

} // namespace locus
