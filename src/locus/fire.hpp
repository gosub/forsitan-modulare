// locus - Fire, a port of Andy Farnell's Pure Data patch `fire_all.pd` from
// Designing Sound (MIT Press, 2010), chapter 34, with its `pd firegen`
// (the same as `fire_generator.pd`) and the steps it is built from,
// `fire_crackling3.pd`, `fire_hissing3.pd`, `fire_lapping3.pd`.
//
// A fire generator is one noise feeding three parts, so they rise and fall
// together:
//   crackles  the noise through lop~ 1 into env~ (a Hann window of 1024
//             samples every 512, in dB with 100 at unity): when it reads from
//             50 up to 51, a crackle: r = random 30, a line from 1 to 0 over
//             r ms, squared, on the noise through bp~ 1500 + 500 r Hz, Q 1.
//             Mixed at 0.2
//   hissing   the noise through hip~ 1000, times 600 (10 lop~ 1)^4: long
//             near silences and sudden loud bursts. Mixed at 0.3
//   lapping   the noise through bp~ 30 Q 5, times 100, hip~ 25, clip~ +-0.9,
//             hip~ 25, x 0.6. Mixed at 0.6
// `fire_all` runs four generators, each through its own band: hip~ 1000,
// bp~ 1200 Q 0.6, bp~ 2600 Q 0.4, bp~ 600 Q 0.2, summed at 0.2.
//
// What is added: the generators are placed across the width of the fire,
// and SIZE sets how many there are (1 to 7; the patch's four at the middle,
// the extra ones taking the four bands again, detuned). The noise into the
// slow lop~ 1 and into the 30 Hz band is scaled by sqrt(sr / 48 kHz) and the
// env~ window by sr / 48 kHz, so the crackle rate and the flutter are the
// patch's at 48 kHz whatever the rate.
//
// Not the patch's: its crackles all start at full level. Here their energies
// follow a power law, as wood gives way (exponent 1.4, over 30 dB): most are
// small ticks, one in ten a crack 3 dB or more over the patch's.
//
// Knobs: SIZE the number of generators; CRACKLE, HISS and ROAR the three
// mix levels (0.2, 0.3, 0.6 at the middle, 0 to double); DENSITY the width
// of the env~ window that fires a crackle (1 dB at the middle, 0.25 to 4).
// Variants are settings of the same patch: Wood is fire_all as it is; Brush
// takes the crackle envelope of fire_crackling3 (the line to the fourth
// power, sharper), twice the crackle window and half the lapping; Fireplace
// half the hiss and the crackle window and more lapping.
#pragma once

#include "engine.hpp"
#include "gens.hpp"

namespace locus {

struct Fire : Engine {
    const char* name() const override { return "Fire"; }
    const char* family() const override { return "Air and fire"; }
    const char* amountLabel() const override { return "size"; }
    const char* paramLabel(int i) const override {
        static const char* l[4] = {"crackle", "density", "hiss", "roar"};
        return l[i];
    }
    int variantCount() const override { return 3; }
    const char* variantName(int v) const override {
        static const char* n[3] = {"Wood", "Brush", "Fireplace"};
        return n[v];
    }
    float trim() const override {
        static const float t[3] = {0.98f, 1.95f, 0.67f};
        return t[variant];
    }

    // Pd's lop~
    struct Lop {
        float y = 0.f, c = 0.f;
        void set(float sr, float hz) { c = clampf(hz * kTwoPi / sr, 0.f, 1.f); }
        float step(float x) { y += c * (x - y); return y; }
    };
    // Pd's hip~ (0.44 and later)
    struct Hip {
        float last = 0.f, c = 1.f, norm = 1.f;
        void set(float sr, float hz) {
            c = clampf(1.f - hz * kTwoPi / sr, 0.f, 1.f);
            norm = 0.5f * (1.f + c);
        }
        float step(float x) {
            float n = x + c * last;
            float y = norm * (n - last);
            last = n;
            return y;
        }
    };

    enum { kGens = 8, kWin = 8192 };
    struct Gen {
        Lop slow;
        // env~: two overlapping windows, half a window apart
        double sumA = 0.0, sumB = 0.0;
        int pos = 0;
        // crackle
        PdBp crack;
        float line = 0.f, dec = 0.f, amp = 1.f;
        // hissing
        Hip hissHp;
        // lapping
        PdBp lap;
        Hip lapHp1, lapHp2;
        // the band fire_all gives it
        PdBp band;
        Hip bandHp;
        bool isHp = false;
        float level = 0.f;   // fades in and out as SIZE moves
        Spot spot;
    };
    Gen gens[kGens];
    float win[kWin];
    int winN = 1024;

    int variant = 0;
    float sr = 48000.f, isr = 1.f / 48000.f, nk = 1.f;
    float count = 4.f, gCrack = 0.2f, gHiss = 0.3f, gLap = 0.6f, winDb = 1.f;
    float fadeK = 0.f;
    bool quartic = false;

    // a crackle's amplitude for u in 0..1: energies between 0.01 and 9 with
    // density E^-1.4
    static float crackleAmp(float u) {
        const float a = 6.3096f, b = 0.4152f; // 0.01^-0.4, 9^-0.4
        return std::pow(a + u * (b - a), -1.25f);
    }

    void reset(Context& ctx, int v) override {
        variant = v;
        sr = ctx.sr;
        isr = 1.f / sr;
        nk = std::sqrt(sr / 48000.f);
        Rng& rng = *ctx.rng;
        winN = std::min((int)kWin, std::max(64, (int)std::lround(1024.f * sr / 48000.f)));
        for (int i = 0; i < winN; i++) win[i] = (1.f - std::cos(kTwoPi * i / winN)) / winN;
        fadeK = 1.f - std::exp(-1.f / (0.5f * sr / kBlock));
        quartic = v == 1;
        // the patch's four bands, then again a little apart
        static const float bandHz[4] = {1000.f, 1200.f, 2600.f, 600.f};
        static const float bandQ[4] = {0.f, 0.6f, 0.4f, 0.2f};
        for (int i = 0; i < kGens; i++) {
            Gen& g = gens[i];
            g = Gen();
            g.slow.set(sr, 1.f);
            g.pos = rng.below(winN / 2);
            g.crack.set(sr, 4000.f, 1.f);
            g.hissHp.set(sr, 1000.f);
            g.lap.set(sr, 30.f, 5.f);
            g.lapHp1.set(sr, 25.f);
            g.lapHp2.set(sr, 25.f);
            int k = i & 3;
            float f = bandHz[k] * (i < 4 ? 1.f : rng.range(0.8f, 1.25f));
            g.isHp = k == 0;
            if (g.isHp) g.bandHp.set(sr, f);
            else g.band.set(sr, f, bandQ[k]);
            g.level = i < 4 ? 1.f : 0.f;
            g.spot.reset();
            // across the width of the fire, the first four spread evenly
            float az = i < 4 ? -0.45f + 0.3f * i + rng.range(-0.1f, 0.1f) : rng.range(-0.6f, 0.6f);
            g.spot.update(*ctx.space, az, rng.range(0.9f, 1.15f), true);
        }
    }

    void control(Context&, const Controls& c) override {
        static const float vCrack[3] = {1.f, 1.5f, 1.f};
        static const float vHiss[3] = {1.f, 1.f, 0.5f};
        static const float vLap[3] = {1.f, 0.5f, 1.5f};
        static const float vWin[3] = {1.f, 2.f, 0.5f};
        count = 1.f + 6.f * c.amount;
        gCrack = 0.4f * c.p[0] * vCrack[variant];
        winDb = expmap(c.p[1], 0.25f, 4.f) * vWin[variant];
        gHiss = 0.6f * c.p[2] * vHiss[variant];
        gLap = 1.2f * c.p[3] * vLap[variant];
        for (int i = 0; i < kGens; i++) {
            float want = clampf(count - (float)i, 0.f, 1.f);
            gens[i].level += fadeK * (want - gens[i].level);
        }
    }

    void process(Context& ctx, Bus& bus) override {
        Rng& rng = *ctx.rng;
        int half = winN / 2;
        for (int n = 0; n < kBlock; n++) {
            for (int i = 0; i < kGens; i++) {
                Gen& g = gens[i];
                if (g.level < 1e-4f && i >= 4 && g.line <= 0.f) continue;
                float w = rng.bi();
                float sl = g.slow.step(w * nk);
                // env~ on the slow noise
                float s2 = sl * sl;
                g.sumA += win[g.pos] * s2;
                g.sumB += win[g.pos + half] * s2;
                if (++g.pos >= half) {
                    g.pos = 0;
                    // window B has seen all of its samples: read it, it
                    // starts again, and A takes its place
                    double ms = g.sumB;
                    g.sumB = g.sumA;
                    g.sumA = 0.0;
                    float db = ms > 0.0 ? 100.f + 10.f * (float)std::log10(ms) : 0.f;
                    if (db >= 50.f && db < 50.f + winDb) {
                        int r = rng.below(30);
                        float a = crackleAmp(rng.uni());
                        // a small one does not cut off a big one still going
                        if (r > 0 && a > g.amp * g.line * g.line) {
                            g.crack.set(sr, 1500.f + 500.f * r, 1.f);
                            g.line = 1.f;
                            g.amp = a;
                            g.dec = 1000.f / (r * sr);
                            if (a > 1.4f && g.level > 0.5f) bus.event[n] = 1;
                        }
                    }
                }
                float yc = 0.f;
                if (g.line > 0.f) {
                    float e = g.line * g.line;
                    if (quartic) e *= e;
                    yc = g.crack.step(w) * e * g.amp;
                    g.line -= g.dec;
                } else {
                    g.crack.step(w);
                }
                float h = 10.f * sl;
                h *= h;
                float yh = g.hissHp.step(w) * h * h * 600.f;
                float yl = g.lapHp1.step(g.lap.step(w * nk) * 100.f);
                yl = g.lapHp2.step(clampf(yl, -0.9f, 0.9f)) * 0.6f;
                float y = yc * gCrack + yh * gHiss + yl * gLap;
                y = g.isHp ? g.bandHp.step(y) : g.band.step(y);
                g.spot.put(y * 0.2f * g.level, bus, n);
            }
        }
    }
};

} // namespace locus
