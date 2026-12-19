// locus - placing sounds inside one layer: the depth law, a placed point
// (Spot), a placed stereo bed (Bed) and the block bus they write into.
//
// There is no distance control: how far the whole layer sits is for the
// patch (a lowpass gate, a reverb). What stays is what a patch cannot do
// from outside, the placing of every event within the layer. Each event gets
// a direction, a constant-power pan plus an interaural time difference (the
// far channel delayed by up to 0.66 ms, Farnell ch. 6), and a depth: an
// engine scatters its emitters around a nominal distance, and the nearer ones
// come out louder, brighter and wider than the far ones, so a field of
// crickets has crickets close by and crickets further off.
#pragma once

#include "dsp.hpp"

namespace locus {

static const int kBlock = 32;
// the nominal distance of a layer's emitters, metres; factor 1 is unity gain
static const float kNominal = 8.f;

// What every engine writes into during one block: the sound in stereo and
// the discrete events.
struct Bus {
    float l[kBlock], r[kBlock];
    uint8_t event[kBlock];
    void clear() {
        std::memset(l, 0, sizeof(l));
        std::memset(r, 0, sizeof(r));
        std::memset(event, 0, sizeof(event));
    }
};

// The depth law. An emitter at `factor` sits at kNominal * factor metres.
struct Space {
    float sr = 48000.f;
    // A factor on every distance placed through this space: 1 for an engine
    // on its own; Scenes hands each layer a space of its own and sets it, to
    // put a layer further off as a whole.
    float depth = 1.f;

    // Level: a softened inverse law, (8/r)^0.6, so an emitter at half the
    // nominal distance is +4 dB and one at twice it -4 dB.
    static float gain(float r) { return std::min(2.5f, std::pow(8.f / std::max(r, 0.5f), 0.6f)); }
    // Air absorption: the cutoff of a one-pole lowpass, 20 kHz near, about
    // 9 kHz at 40 m.
    static float airCutoff(float r) { return std::max(1500.f, 20000.f / (1.f + r / 35.f)); }
    // How much the image narrows with depth: 0 close, toward 1 far.
    static float far(float r) { return r / (r + 20.f); }
};

// A placed point. update() at control rate, put() per sample.
struct Spot {
    Ring<512> ring; // the far channel's delay, enough for 0.66 ms at 384 kHz
    OnePole air;
    float gL = 0.f, gR = 0.f;   // current gains
    float tL = 0.f, tR = 0.f;   // targets
    float k = 0.f;              // gain glide per sample
    float itd = 0.f;            // samples on the delayed side
    bool leftLate = false;

    void reset() {
        ring.clear(); air.reset();
        gL = gR = tL = tR = 0.f;
    }
    // az: -1 left .. +1 right. factor: this emitter's distance relative to
    // the nominal one. jump: take the new gains at once (a new event).
    void update(const Space& sp, float az, float factor, bool jump = false) {
        float r = std::max(1.f, kNominal * factor * sp.depth);
        float g = Space::gain(r);
        float a = clampf(az, -1.f, 1.f) * (1.f - 0.5f * Space::far(r)); // far images narrow
        float th = (a + 1.f) * 0.25f * kPi;
        tL = g * std::cos(th);
        tR = g * std::sin(th);
        air.setFreq(sp.sr, Space::airCutoff(r));
        itd = std::fabs(a) * 0.00066f * sp.sr;
        leftLate = a > 0.f;
        k = 1.f - std::exp(-1.f / (0.005f * sp.sr));
        if (jump) { gL = tL; gR = tR; }
    }
    void put(float x, Bus& b, int i) {
        gL += k * (tL - gL); gR += k * (tR - gR);
        float y = air.lp(x);
        ring.push(y);
        float late = ring.read(itd);
        b.l[i] += gL * (leftLate ? late : y);
        b.r[i] += gR * (leftLate ? y : late);
    }
};

// A placed stereo bed: two decorrelated signals, spread across the field.
struct Bed {
    OnePole airL, airR;
    float g = 0.f, t = 0.f, k = 0.f;
    float width = 1.f;

    void reset() { airL.reset(); airR.reset(); g = t = 0.f; }
    void update(const Space& sp, float factor, float w = 1.f) {
        float r = std::max(1.f, kNominal * factor * sp.depth);
        t = Space::gain(r);
        airL.setFreq(sp.sr, Space::airCutoff(r));
        airR.setFreq(sp.sr, Space::airCutoff(r));
        width = clampf(w, 0.f, 1.f) * (1.f - 0.4f * Space::far(r));
        k = 1.f - std::exp(-1.f / (0.02f * sp.sr));
    }
    void put(float xl, float xr, Bus& b, int i) {
        g += k * (t - g);
        float l = airL.lp(xl), r = airR.lp(xr);
        float m = 0.5f * (l + r), d = 0.5f * (l - r) * width;
        b.l[i] += g * (m + d);
        b.r[i] += g * (m - d);
    }
};

} // namespace locus
