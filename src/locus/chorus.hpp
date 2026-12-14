// locus - Chorus, insect populations after Farnell chapter 50.
//
// Each individual is a call cycle (a phase) driving a call:
//   field cricket  the book's first model, everything from one phasor: a
//                  0.7 s cycle, a 0.12 s chirp under a parabolic hump, seven
//                  cos^2 pulses inside it, a 4.5 kHz carrier with its second
//                  harmonic at a third; the carrier sags 10% over the chirp
//                  and the pulses grow, as the book's analysis measures
//   tree cricket   the same machinery as a long trill: seconds of pulses
//                  at a lower, purer carrier, then a pause
//   grasshopper    noise through a high band in short pulses, phrases of a
//                  second or two
//   cicada         the book's model: noise cut hard below 5 kHz, two bands at
//                  5.5 and 7.5 kHz (Q 40) ring-modulated at 500 Hz, shaped by
//                  the call pulse 1 / (1 + (W cos 2 pi F t)^2), the call type
//                  (F, W) changing now and then
// Sync couples the call phases (Kuramoto, through the mean field): from
// every animal on its own clock to the whole field chirping as one.
// Temperature moves call rate and pitch together (Dolbear's law: crickets
// chirp faster when warm).
#pragma once

#include "engine.hpp"
#include "gens.hpp"

namespace locus {

struct Chorus : Engine {
    const char* name() const override { return "Chorus"; }
    const char* family() const override { return "Animals"; }
    const char* amountLabel() const override { return "count"; }
    const char* paramLabel(int i) const override {
        static const char* l[4] = {"temp", "sync", "pitch", "pulse"};
        return l[i];
    }
    int variantCount() const override { return 4; }
    const char* variantName(int v) const override {
        static const char* n[4] = {"Field cricket", "Tree cricket", "Grasshopper", "Cicada"};
        return n[v];
    }
    float trim() const override {
        static const float t[4] = {2.81f, 1.43f, 0.555f, 2.58f};
        return t[variant];
    }
    enum { FIELD, TREE, GRASS, CICADA };

    static const int kMax = 24;
    struct Animal {
        float theta = 0.f;      // call cycle phase, 0..1
        float omega = 1.f;      // own rate, cycles per second
        float carrier = 0.f;    // carrier phase
        float pitchMul = 1.f;
        float twin = 0.f, twinMul = 1.f;
        float az = 0.f, dist = 1.f, level = 1.f;
        float call = 0.f;       // cicada call phase
        float callF = 2.f, callW = 67.f, callTimer = 0.f;
        bool resting = false;
        float restTimer = 0.f;
        // cicada / grasshopper noise path
        OnePole h1, h2, l1, l2;
        PdBp b1, b2;
        float am = 0.f;
        Spot spot;
    };
    Animal an[kMax];
    int count = 4;
    int variant = FIELD;
    float temp = 0.5f, sync = 0.3f, pitch = 0.5f, shape = 0.5f;
    float rateMul = 1.f, pitchMulT = 1.f, kuramoto = 0.f;
    float meanC = 0.f, meanS = 0.f;

    // the call cycle's own rate at 25 C, cycles per second
    float baseRate() const {
        switch (variant) {
        case FIELD: return 1.43f;
        case TREE: return 0.16f;   // a trill of a few seconds, then a pause
        case GRASS: return 0.35f;
        default: return 0.2f;
        }
    }
    float baseCarrier() const {
        switch (variant) {
        case FIELD: return 4500.f;
        case TREE: return 2800.f;
        case GRASS: return 7000.f;
        default: return 1.f;
        }
    }

    void reset(Context& ctx, int var) override {
        variant = var;
        float sr = ctx.sr;
        Rng& rng = *ctx.rng;
        for (int i = 0; i < kMax; i++) {
            Animal& a = an[i];
            a.theta = rng.uni();
            a.omega = rng.range(0.88f, 1.12f);
            a.carrier = rng.uni();
            a.pitchMul = rng.range(0.94f, 1.06f);
            a.twinMul = rng.range(1.02f, 1.05f); // the second wing, a touch higher
            a.twin = rng.uni();
            a.az = rng.bi();
            a.dist = rng.range(0.5f, 2.f);
            a.level = rng.range(0.5f, 1.f);
            a.call = rng.uni();
            a.callTimer = rng.range(0.f, 5.f);
            a.callF = 2.f; a.callW = 67.f;
            a.resting = false;
            a.restTimer = rng.expo(40.f);
            a.h1.setFreq(sr, 5000.f); a.h2.setFreq(sr, 5000.f);
            a.l1.setFreq(sr, 8000.f); a.l2.setFreq(sr, 8000.f);
            a.h1.reset(); a.h2.reset(); a.l1.reset(); a.l2.reset();
            float m = rng.range(0.95f, 1.05f);
            a.b1.set(sr, (var == GRASS ? 6500.f : 5500.f) * m, var == GRASS ? 4.f : 40.f);
            a.b2.set(sr, (var == GRASS ? 9000.f : 7500.f) * m, var == GRASS ? 4.f : 40.f);
            a.b1.reset(); a.b2.reset();
            a.am = rng.uni();
            a.spot.reset();
        }
    }

    void control(Context& ctx, const Controls& c) override {
        int cap = ctx.cap(kMax);
        count = std::min(cap, 1 + (int)(c.amount * c.amount * (kMax - 1) + 0.5f));
        temp = c.p[0];
        sync = c.p[1];
        pitch = c.p[2];
        shape = c.p[3];
        // temperature 10..35 C; the call rate scales as (T - 5) / 20, so 1 at
        // 25 C, a quarter at 10 C; pitch drifts up half a percent a degree
        float tC = 10.f + 25.f * temp;
        rateMul = (tC - 5.f) / 20.f;
        pitchMulT = (1.f + 0.005f * (tC - 25.f)) * expmap(pitch, 0.7f, 1.4f);
        // coupling strength, past the critical value at the top
        kuramoto = sync * sync * 4.f;
        Space& sp = *ctx.space;
        float dt = kBlock / ctx.sr;
        // the mean field of the call phases
        float sc = 0.f, ss = 0.f;
        int awake = 0;
        for (int i = 0; i < count; i++) {
            if (an[i].resting) continue;
            sc += std::cos(kTwoPi * an[i].theta);
            ss += std::sin(kTwoPi * an[i].theta);
            awake++;
        }
        if (awake) { meanC = sc / awake; meanS = ss / awake; } else { meanC = meanS = 0.f; }
        for (int i = 0; i < count; i++) {
            Animal& a = an[i];
            a.spot.update(sp, a.az, a.dist);
            // some rest now and then and come back; nobody calls forever
            a.restTimer -= dt;
            if (a.restTimer <= 0.f) {
                a.resting = !a.resting;
                a.restTimer = a.resting ? ctx.rng->expo(6.f) : ctx.rng->expo(40.f);
            }
            if (variant == CICADA) {
                a.callTimer -= dt;
                if (a.callTimer <= 0.f) {
                    // the book's three calls: (F, W)
                    static const float F[3] = {0.5f, 8.f, 30.f}, W[3] = {128.f, 6.f, 3.f};
                    int k = ctx.rng->below(3);
                    a.callF = F[k]; a.callW = W[k];
                    a.callTimer = ctx.rng->range(3.f, 7.f);
                }
            }
        }
    }

    void process(Context& ctx, Bus& bus) override {
        float sr = ctx.sr;
        Rng& rng = *ctx.rng;
        float base = baseRate() * rateMul;
        float carrier = baseCarrier() * pitchMulT;
        // pulse shape: the cos^2 pulses sharpen toward cos^12
        float sharp = 1.f + 5.f * shape;
        // how much of each cycle is the call
        float duty = variant == FIELD ? 0.1714f : (variant == TREE ? 0.7f : (variant == GRASS ? 0.45f : 1.f));
        // pulses per call: the field cricket's seven; the others trill at a
        // pulse rate (45 and 25 a second at 25 C) for the length of the call
        float pulses = 7.f;
        if (variant == TREE) pulses = 45.f * rateMul * duty / std::max(1e-3f, base);
        if (variant == GRASS) pulses = 25.f * rateMul * duty / std::max(1e-3f, base);

        for (int i = 0; i < count; i++) {
            Animal& a = an[i];
            if (a.resting && a.theta < 0.02f) continue; // finishes its call, then rests
            float w = base * a.omega;
            // Kuramoto, through the mean field: dtheta = w + K R sin(psi - theta)
            float th = kTwoPi * a.theta;
            float pull = kuramoto * base * (meanS * std::cos(th) - meanC * std::sin(th));
            float inc = (w + pull) / sr;
            float cf = carrier * a.pitchMul;
            for (int n = 0; n < kBlock; n++) {
                a.theta += std::max(0.f, inc);
                if (a.theta >= 1.f) {
                    a.theta -= 1.f;
                    if (!a.resting) bus.event[n] = 1;
                }
                float y = 0.f;
                if (variant == CICADA) {
                    float noise = rng.bi();
                    float x = a.h2.hp(a.h1.hp(noise));
                    x = a.l2.lp(a.l1.lp(x));
                    a.am += 500.f / sr; a.am -= (float)(int)a.am;
                    float bands = (a.b1.step(x) + a.b2.step(x)) * std::cos(kTwoPi * a.am);
                    a.call += a.callF * rateMul / sr; a.call -= (float)(int)a.call;
                    float cw = std::cos(kTwoPi * a.call) * a.callW;
                    y = bands / (1.f + cw * cw) * 6.f;
                    if (a.resting) y = 0.f;
                } else if (a.theta < duty && !a.resting) {
                    float r = a.theta / duty;          // 0..1 through the call
                    float env = 1.f - 4.f * (r - 0.5f) * (r - 0.5f);
                    float c = std::cos(kPi * r * pulses);
                    float p = std::pow(c * c, sharp);
                    float grow = 0.5f + 0.5f * r;      // later pulses louder
                    if (variant == GRASS) {
                        float x = a.b1.step(rng.bi()) + 0.5f * a.b2.step(rng.bi());
                        y = x * env * p * 1.5f;
                    } else {
                        float sag = 1.f - 0.1f * r;    // the carrier drops 10% over the chirp
                        a.carrier += cf * sag / sr; a.carrier -= (float)(int)a.carrier;
                        a.twin += cf * sag * a.twinMul / sr; a.twin -= (float)(int)a.twin;
                        float car = std::cos(kTwoPi * a.carrier) + 0.3f * std::cos(2.f * kTwoPi * a.carrier);
                        if (variant == FIELD) car = 0.7f * car + 0.4f * std::cos(kTwoPi * a.twin);
                        else car = std::cos(kTwoPi * a.carrier); // the tree cricket's purer tone
                        y = car * env * p * grow * 0.35f;
                    }
                }
                a.spot.put(y * a.level, bus, n);
            }
        }
    }
};

} // namespace locus
