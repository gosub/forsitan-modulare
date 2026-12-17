// locus - Foliage: leaves in the wind. There is no foliage patch in Andy
// Farnell's Designing Sound (MIT Press, 2010); this is built from his Pure
// Data patches for chapter 41's wind, `wind4.pd` (its "tree leaves" part and
// `pd windspeed`) and `warmwind.pd` (its finer leaves and its 3 kHz band),
// and for dry leaves the crackle of chapter 34's `fire_crackling3.pd`.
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
// The crackle (fire_crackling3): noise, lop~ 1, env~ (a Hann window of 1024
// samples every 512, in dB with 100 at unity); a reading inside a window
// from 50 dB fires r = random 30, a line 1 -> 0 over r ms to the fourth
// power, on the noise through bp~ 1500 + 500 r Q 1. Here the window's width
// grows with the leaves' L, so the crackles come with the gusts.
//
// The patch's leaves are one voice; a crown is several: four clumps of the
// same voice, each its own noise, placed across the field.
// Variants: Leaves (wind4's tree leaves), Grass (warmwind's finer leaves),
// Pines (warmwind's 3 kHz band and its fine leaves), Dry leaves (wind4's
// leaves with the crackles).
// Knobs: WIND scales the swell a (the patch at the middle), DENSITY the
// 0.4 in the threshold (0 .. 0.8: how readily the noise gets through), LEAF
// scales the bands (x2 .. x0.5: bigger leaves lower), DRY the crackles
// (Dry leaves only, their window up to 4 dB wide, mixed at 0.07), GUSTS the
// gust's 50 (0 .. 100).
#pragma once

#include "engine.hpp"
#include "gens.hpp"

namespace locus {

struct Foliage : Engine {
    const char* name() const override { return "Foliage"; }
    const char* family() const override { return "Air and fire"; }
    const char* amountLabel() const override { return "wind"; }
    const char* paramLabel(int i) const override {
        static const char* l[4] = {"density", "leaf", "dry", "gusts"};
        return l[i];
    }
    int variantCount() const override { return 4; }
    const char* variantName(int v) const override {
        static const char* n[4] = {"Leaves", "Grass", "Pines", "Dry leaves"};
        return n[v];
    }
    float trim() const override {
        static const float t[4] = {28.f, 45.f, 38.f, 15.f};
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

    enum { kClumps = 4, kWin = 8192 };
    struct Clump {
        Hip hp; Lop lp;           // the leaves' band
        PdBp band; Hip bandHp;    // warmwind's 3 kHz band (Pines)
        // the crackle
        Lop slow;
        double sumA = 0.0, sumB = 0.0;
        int pos = 0;
        PdBp crack;
        float line = 0.f, dec = 0.f;
        Spot spot;
    };
    Clump clumps[kClumps];
    float win[kWin];
    int winN = 1024;

    // windspeed and the shared envelopes
    Lop g1, g2, s1, s2, leafL, highL;
    double swell = 0.0;

    int variant = 0;
    float sr = 48000.f, isr = 1.f / 48000.f, nk = 1.f;
    float speedK = 1.f, thresh = 0.4f, fscale = 1.f, dry = 0.5f, gustK = 50.f;

    void setBands() {
        float hpHz = variant == 0 || variant == 3 ? 200.f : 1200.f;
        float lpHz = variant == 0 || variant == 3 ? 4000.f : 9000.f;
        for (int i = 0; i < kClumps; i++) {
            Clump& c = clumps[i];
            c.hp.set(sr, hpHz * fscale);
            c.lp.set(sr, lpHz * fscale);
            c.band.set(sr, 3000.f * fscale, 2.f);
        }
    }

    void reset(Context& ctx, int v) override {
        variant = v;
        sr = ctx.sr;
        isr = 1.f / sr;
        nk = std::sqrt(sr / 48000.f);
        Rng& rng = *ctx.rng;
        winN = std::min((int)kWin, std::max(64, (int)std::lround(1024.f * sr / 48000.f)));
        for (int i = 0; i < winN; i++) win[i] = (1.f - std::cos(kTwoPi * i / winN)) / winN;
        g1 = Lop(); g2 = Lop(); s1 = Lop(); s2 = Lop(); leafL = Lop(); highL = Lop();
        g1.set(sr, 0.5f); g2.set(sr, 0.5f); s1.set(sr, 3.f); s2.set(sr, 3.f);
        leafL.set(sr, 0.07f); highL.set(sr, 0.1f);
        // the slow envelopes start where the wind keeps them, so the scene
        // does not open on the seconds the patch spends rising from zero
        leafL.y = 0.55f; highL.y = 0.25f;
        swell = 0.0;
        for (int i = 0; i < kClumps; i++) {
            Clump& c = clumps[i];
            c = Clump();
            c.bandHp.set(sr, 1.f);
            c.slow.set(sr, 1.f);
            c.pos = rng.below(winN / 2);
            c.crack.set(sr, 4000.f, 1.f);
            c.spot.reset();
            float az = -0.75f + 0.5f * i + rng.range(-0.15f, 0.15f);
            c.spot.update(*ctx.space, az, rng.range(0.7f, 1.4f), true);
        }
        setBands();
    }

    void control(Context&, const Controls& c) override {
        speedK = 2.f * c.amount;
        thresh = 0.8f * c.p[0];
        float fs = expmap(1.f - c.p[1], 0.5f, 2.f);
        if (fs != fscale) { fscale = fs; setBands(); }
        dry = c.p[2];
        gustK = 100.f * c.p[3];
    }

    void process(Context& ctx, Bus& bus) override {
        Rng& rng = *ctx.rng;
        double dph = kTwoPi * 0.1 / sr;
        int half = winN / 2;
        const bool fine = variant == 1 || variant == 2;
        // the crackle window in dB, Dry leaves only
        static const float crackBase[4] = {0.f, 0.f, 0.f, 2.f};
        const float cw = crackBase[variant] * 2.f * dry;
        for (int n = 0; n < kBlock; n++) {
            float a = 0.25f * speedK * (1.f + (float)std::cos(swell));
            swell += dph;
            if (swell > kTwoPi) swell -= kTwoPi;
            float gust = g2.step(g1.step(rng.bi() * nk)) * gustK * ((a + 0.5f) * (a + 0.5f) - 0.125f);
            float q = (std::max(a, 0.4f) - 0.4f) * 8.f;
            float squall = s2.step(s1.step(rng.bi() * nk)) * 20.f * q * q;
            float sp = clampf(a + gust + squall, 0.f, 1.f);
            float L = leafL.step(sp + 0.3f);
            float T = 1.f - thresh * L;
            float lg = fine ? clampf(L - 0.3f, 0.f, 1.f) * 0.4f : (L - 0.2f) * 0.8f;
            float hg = clampf(highL.step(sp) - 0.3f, 0.f, 1.f) * 0.1f;
            float win1 = cw * clampf(L - 0.2f, 0.f, 1.f);
            for (int i = 0; i < kClumps; i++) {
                Clump& c = clumps[i];
                float w = rng.bi();
                float lv = (std::max(w, T) - T) * T;
                float y = c.lp.step(c.hp.step(lv)) * lg;
                if (variant == 2) {
                    // the needles: warmwind's 3 kHz band beside the fine leaves
                    y += c.bandHp.step(c.band.step(rng.bi())) * hg;
                }
                if (cw > 0.f) {
                    float wc = rng.bi();
                    float sl = c.slow.step(wc * nk);
                    float s2v = sl * sl;
                    c.sumA += win[c.pos] * s2v;
                    c.sumB += win[c.pos + half] * s2v;
                    if (++c.pos >= half) {
                        c.pos = 0;
                        double ms = c.sumB;
                        c.sumB = c.sumA;
                        c.sumA = 0.0;
                        float db = ms > 0.0 ? 100.f + 10.f * (float)std::log10(ms) : 0.f;
                        if (db >= 50.f && db < 50.f + win1) {
                            int r = rng.below(30);
                            c.crack.set(sr, (1500.f + 500.f * r) * fscale, 1.f);
                            c.line = r > 0 ? 1.f : 0.f;
                            c.dec = r > 0 ? 1000.f / (r * sr) : 0.f;
                            if (r >= 20) bus.event[n] = 1;
                        }
                    }
                    if (c.line > 0.f) {
                        float e = c.line * c.line;
                        y += c.crack.step(wc) * e * e * 0.07f;
                        c.line -= c.dec;
                    }
                }
                c.spot.put(y * 0.45f, bus, n);
            }
        }
    }
};

} // namespace locus
