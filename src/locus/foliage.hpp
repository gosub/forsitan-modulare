// locus - Foliage: leaves in the wind. There is no foliage patch in Andy
// Farnell's Designing Sound (MIT Press, 2010); this is built from his Pure
// Data patches for chapter 41's wind, `wind4.pd` (its "tree leaves" part and
// `pd windspeed`) and `warmwind.pd` (its finer leaves and its 3 kHz band).
//
// The wind is the patches' windspeed, as Wind has it:
//   a = 0.25 (1 + cos(2 pi 0.1 t)), gust = noise, lop~ 0.5 twice, x 50 x
//   ((a + 0.5)^2 - 0.125), squall = noise, lop~ 3 twice, x 20 x
//   (8 (max(a, 0.4) - 0.4))^2, speed = clip(a + gust + squall, 0, 1)
// The leaves (wind4): L = lop~ 0.07 of (speed + 0.3); noise passes where it
// is above T = 1 - 0.4 L, as (noise - T) x T, so a breeze lets through a few
// spikes and a gust a dense hiss; hip~ 200, lop~ 4000, x (L - 0.2) x 0.8.
// warmwind's finer leaves are the same with hip~ 1200, lop~ 9000 and
// x clip(L - 0.3) x 0.4; its 3 kHz band is noise bp~ 3000 Q 2, hip~ 1, x
// clip(lop~ 0.1 of the speed - 0.3) x 0.1.
// The patch's leaves are one voice; a crown is several: four clumps of the
// same voice, each its own noise, placed across the field; a gust reaches
// them one after another (gust.hpp).
// Variants: Leaves (wind4's tree leaves), Grass (warmwind's finer leaves),
// Pines. Needles do not flutter, each hums as a thin wire does, at 0.2 x
// speed / thickness: a band of noise that climbs with the wind, 2 kHz at the
// half of it, louder with its square, with a little of the fine leaves on top.
// Knobs: WIND scales the swell a (the patch at the middle), DENSITY the
// 0.4 in the threshold (0 .. 0.8: how readily the noise gets through), LEAF
// scales the bands (x2 .. x0.5: bigger leaves lower), SWELL the swell's
// period (the patch's 10 s at the middle, 30 s to 3 s), GUSTS the gust's
// 50 (0 .. 150, the patch at the middle).
// Not the patch's: its lop~ 0.07 also takes in the gusts and leaves nothing
// of them, so here only the swell goes through it, and the gusts reach the
// leaves beside it, by kGustUp above the swell and kGustDown below (a lull
// thins the rustle and does not stop it).
#pragma once

#include "engine.hpp"
#include "gens.hpp"
#include "gust.hpp"

namespace locus {

struct Foliage : Engine {
    const char* name() const override { return "Foliage"; }
    const char* family() const override { return "Air and fire"; }
    const char* amountLabel() const override { return "wind"; }
    const char* paramLabel(int i) const override {
        static const char* l[4] = {"density", "leaf", "swell", "gusts"};
        return l[i];
    }
    int variantCount() const override { return 3; }
    const char* variantName(int v) const override {
        static const char* n[3] = {"Leaves", "Grass", "Pines"};
        return n[v];
    }
    float trim() const override {
        static const float t[3] = {28.f, 45.f, 30.f};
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
            if (c >= 1.f) return x;
            float n = x + c * last;
            float y = norm * (n - last);
            last = n;
            return y;
        }
    };

    enum { kClumps = 4 };
    static constexpr float kGustUp = 0.7f, kGustDown = 0.45f;
    struct Clump {
        Hip hp; Lop lp;           // the leaves' band
        PdBp band; Hip bandHp;    // the needles' band (Pines)
        Spot spot;
    };
    Clump clumps[kClumps];
    GustLine lineL, lineS;          // the leaves' envelope, the speed
    float place[kClumps], lNow[kClumps], sNow[kClumps];
    float crossing = 1.5f;
    bool fresh = true;

    // windspeed and the shared envelopes
    Lop g1, g2, s1, s2, leafL, highL;
    double swell = 0.0;

    int variant = 0;
    float sr = 48000.f, isr = 1.f / 48000.f, nk = 1.f;
    float speedK = 1.f, thresh = 0.4f, fscale = 1.f, swellHz = 0.1f, gustK = 50.f;

    void setBands() {
        float hpHz = variant == 0 ? 200.f : 1200.f;
        float lpHz = variant == 0 ? 4000.f : 9000.f;
        for (int i = 0; i < kClumps; i++) {
            Clump& c = clumps[i];
            c.hp.set(sr, hpHz * fscale);
            c.lp.set(sr, lpHz * fscale);
        }
    }

    void reset(Context& ctx, int v) override {
        variant = v;
        sr = ctx.sr;
        isr = 1.f / sr;
        nk = std::sqrt(sr / 48000.f);
        Rng& rng = *ctx.rng;
        g1 = Lop(); g2 = Lop(); s1 = Lop(); s2 = Lop(); leafL = Lop(); highL = Lop();
        g1.set(sr, 0.5f); g2.set(sr, 0.5f); s1.set(sr, 3.f); s2.set(sr, 3.f);
        leafL.set(sr, 0.07f); highL.set(sr, 0.6f);
        // the slow envelopes start where the wind keeps them, so the scene
        // does not open on the seconds the patch spends rising from zero
        leafL.y = 0.55f; highL.y = 0.25f;
        swell = 0.0;
        float dir = rng.chance(0.5f) ? 1.f : -1.f;
        lineL.reset(sr, dir); lineS.reset(sr, dir);
        fresh = true;
        for (int i = 0; i < kClumps; i++) {
            Clump& c = clumps[i];
            c = Clump();
            c.bandHp.set(sr, 1.f);
            c.spot.reset();
            float az = -0.75f + 0.5f * i + rng.range(-0.15f, 0.15f);
            c.spot.update(*ctx.space, az, rng.range(0.7f, 1.4f), true);
            place[i] = lineL.along(az);
        }
        setBands();
    }

    void control(Context&, const Controls& c) override {
        speedK = 2.f * c.amount;
        // a crown or two, not the whole field
        crossing = 0.6f * GustLine::crossing(c.amount);
        thresh = 0.8f * c.p[0];
        float fs = expmap(1.f - c.p[1], 0.5f, 2.f);
        if (fs != fscale) { fscale = fs; setBands(); }
        swellHz = 1.f / expmap(c.p[2], 30.f, 3.f);
        gustK = c.p[3] < 0.5f ? 100.f * c.p[3] : 50.f * std::pow(3.f, 2.f * c.p[3] - 1.f);
    }

    void process(Context& ctx, Bus& bus) override {
        Rng& rng = *ctx.rng;
        double dph = kTwoPi * swellHz / sr;
        const bool fine = variant == 1 || variant == 2;
        if (fresh) {
            fresh = false;
            lineL.fill(leafL.y); lineS.fill(highL.y);
            for (int i = 0; i < kClumps; i++) { lNow[i] = leafL.y; sNow[i] = highL.y; }
        }
        float dL[kClumps], dS[kClumps], L = 0.f, S = 0.f;
        for (int i = 0; i < kClumps; i++) {
            dL[i] = (lineL.read(place[i] * crossing) - lNow[i]) * (1.f / kBlock);
            dS[i] = (lineS.read(place[i] * crossing) - sNow[i]) * (1.f / kBlock);
            if (variant == 2) clumps[i].band.set(sr, clampf(2000.f * (sNow[i] + 0.1f) / 0.6f * fscale, 150.f, 0.2f * sr), 1.2f);
        }
        for (int n = 0; n < kBlock; n++) {
            float a = 0.25f * speedK * (1.f + (float)std::cos(swell));
            swell += dph;
            if (swell > kTwoPi) swell -= kTwoPi;
            float gust = g2.step(g1.step(rng.bi() * nk)) * gustK * ((a + 0.5f) * (a + 0.5f) - 0.125f);
            float q = (std::max(a, 0.4f) - 0.4f) * 8.f;
            float squall = s2.step(s1.step(rng.bi() * nk)) * 20.f * q * q;
            float sp = clampf(a + gust + squall, 0.f, 1.f);
            float base = clampf(a, 0.f, 1.f), dev = sp - base;
            L = leafL.step(base + 0.3f) + dev * (dev > 0.f ? kGustUp : kGustDown);
            S = highL.step(sp);
            for (int i = 0; i < kClumps; i++) {
                Clump& c = clumps[i];
                lNow[i] += dL[i]; sNow[i] += dS[i];
                float Li = lNow[i];
                float T = 1.f - thresh * Li;
                float lg = fine ? clampf(Li - 0.3f, 0.f, 1.f) * 0.4f : (Li - 0.2f) * 0.8f;
                float w = rng.bi();
                float lv = (std::max(w, T) - T) * T;
                float y = c.lp.step(c.hp.step(lv)) * lg;
                if (variant == 2) {
                    float u = sNow[i] + 0.1f;
                    y = 0.12f * y + c.bandHp.step(c.band.step(rng.bi())) * u * u * 0.08f;
                }
                c.spot.put(y * 0.45f, bus, n);
            }
        }
        lineL.push(L); lineS.push(S);
    }
};

} // namespace locus
