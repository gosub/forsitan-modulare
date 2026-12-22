// locus - Wind, a port of Andy Farnell's Pure Data patches `wind4.pd` and
// `warmwind.pd` from Designing Sound (MIT Press, 2010), chapter 41.
//
// The wind has no sound of its own: one speed signal is made and every
// source sounds it in its own way. The speed (`pd windspeed`):
//   a      = 0.25 (1 + cos(2 pi 0.1 t)), a slow ten-second swell
//   gust   = noise, lop~ 0.5 twice, x 50 x ((a + 0.5)^2 - 0.125)
//   squall = noise, lop~ 3 twice, x 20 x (8 (max(a, 0.4) - 0.4))^2
//   speed  = clip(a + gust + squall, 0, 1)
// The patches write it into a delay line and read it back with `vd~ a 100`,
// `vd~ a 300` and so on, meaning a gust to reach each obstacle in turn; but
// vd~ takes its delay from its inlet only, the number after the name is
// ignored, and every source hears a gust at the same moment. Here the gust
// does travel (gust.hpp): it enters on one side, drawn at the reset, and
// reaches each source by its place, across the field in 5 s in a breeze and
// in 1.3 s in a storm. The patch's one building, in the middle, is three
// facades here, left, middle and right, and its tree is two, or the loudest
// sources would not move.
// The sources of `wind4`:
//   buildings  noise bp~ 800 Q 1, times speed + 0.2, through rzero~ with a
//              zero at 0.6 (speed + 0.2), x 0.2
//   doorways   two narrow bands, bp~ 400 Q 40 and bp~ 200 Q 40, each opened
//              by a cosine window of speeds (0.35 .. 0.6 and 0.25 .. 0.5)
//              lowpassed at 0.5 and 0.1 Hz, x 2, and
//              ring modulated by an osc~ at 30 + 200 e and 20 + 100 e Hz
//   wires      two vcf~ at Q 60 on noise, at (v + 0.12)^2 x 1.2 and v^2 x 2.
//              The patch sweeps them 600 + 400 v and 1000 + 1000 v Hz; the
//              tone of a wire is 0.2 x speed / thickness, so here they
//              follow the speed in proportion, 800 and 1500 Hz at half
//   leaves     L = lop~ 0.07 of (speed + 0.3); noise passes where it is
//              above T = 1 - 0.4 L, (noise - T) x T, hip~ 200, lop~ 4000,
//              x (L - 0.2) x 0.8
// and of `warmwind`: a low band (bp~ 80 Q 5, x 2, through a cosine) at the
// speed, a bp~ 160 Q 2 opened past 0.3 of the speed, finer leaves (hip~
// 1200, lop~ 9000, x clip(L - 0.3) x 0.4) and a bp~ 3000 Q 2 hiss opened
// past 0.3, x 0.1. Each source sits where the patch's fcpan puts it. The
// patch's fcpan inverts the left channel's gain; here both are positive.
//
// Variants: Open is wind4 whole; Wires keeps its buildings and wires,
// Doorways its buildings and doorways; Warm is warmwind.
// Knobs: SPEED scales the swell a (the patch at the middle, double at the
// top), GUSTS and SQUALL the gust's 50 and the squall's 20 (0 .. double),
// WHISTLE the level of the tonal sources (wires, doorways; the 3 kHz hiss
// in Warm), OBSTACLE scales their frequencies (x2 .. x0.5: a bigger
// obstacle sounds lower).
//
// Pd's objects keep their formulas: lop~ (2 pi f / sr, clipped), hip~ (Pd
// 0.44 on), bp~ (PdBp), vcf~ (Pd's complex one-pole), rzero~, osc~ / cos~.
// The noise that drives the speed is scaled by sqrt(sr / 48 kHz), so the
// lowpassed control noise has the same size at any rate.
#pragma once

#include "engine.hpp"
#include "gens.hpp"
#include "gust.hpp"

namespace locus {

struct Wind : Engine {
    const char* name() const override { return "Wind"; }
    const char* family() const override { return "Air and fire"; }
    const char* amountLabel() const override { return "speed"; }
    const char* paramLabel(int i) const override {
        static const char* l[4] = {"gusts", "squall", "whistle", "obstacle"};
        return l[i];
    }
    int variantCount() const override { return 4; }
    const char* variantName(int v) const override {
        static const char* n[4] = {"Open", "Wires", "Doorways", "Warm"};
        return n[v];
    }
    float trim() const override {
        static const float t[4] = {12.8f, 15.2f, 15.2f, 12.5f};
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
    // Pd's vcf~, the real (bandpass) output
    struct Vcf {
        float re = 0.f, im = 0.f;
        float step(float x, float hz, float q, float sr) {
            float cf = std::max(0.f, hz * kTwoPi / sr);
            float r = q > 0.f ? std::max(0.f, 1.f - cf / q) : 0.f;
            float amp = 2.f - 2.f / (q + 2.f);
            float cr = r * std::cos(cf), ci = r * std::sin(cf);
            float re2 = re;
            re = amp * (1.f - r) * x + cr * re2 - ci * im;
            im = ci * re2 + cr * im;
            return re;
        }
    };

    // windspeed
    Lop g1, g2, s1, s2;
    double swell = 0.0;
    // wind4
    PdBp bBuild[3], bDoorA, bDoorB;
    float rz[3];
    Lop eDoorA, eDoorB;
    double oDoorA = 0.0, oDoorB = 0.0;
    Vcf vWireA, vWireB;
    Lop leafL[2], leafLp[2];
    Hip leafHp[2];
    // warmwind
    PdBp bLow, bMid, bHigh;
    Lop wMidL, wHighL, wLeafL, wLeafLp;
    Hip wLeafHp, wHighHp;
    enum { kSpots = 9 };
    Spot spots[kSpots];             // the patch's six, two more facades, a tree
    GustLine line;
    float place[kSpots], vNow[kSpots];     // along the wind, 0..1; the speed there
    bool fresh = true;
    int variant = 0;
    float speedK = 1.f, gustK = 50.f, squallK = 20.f, whistle = 1.f, fscale = 1.f, crossing = 2.5f;
    float sr = 48000.f, isr = 1.f / 48000.f, nk = 1.f;

    void reset(Context& ctx, int v) override {
        variant = v;
        sr = ctx.sr;
        isr = 1.f / sr;
        nk = std::sqrt(sr / 48000.f);
        g1 = Lop(); g2 = Lop(); s1 = Lop(); s2 = Lop();
        g1.set(sr, 0.5f); g2.set(sr, 0.5f); s1.set(sr, 3.f); s2.set(sr, 3.f);
        swell = 0.0;
        for (int k = 0; k < 3; k++) { bBuild[k].reset(); rz[k] = 0.f; }
        bDoorA.reset(); bDoorB.reset();
        eDoorA = Lop(); eDoorB = Lop();
        eDoorA.set(sr, 0.5f); eDoorB.set(sr, 0.1f);
        oDoorA = oDoorB = 0.0;
        vWireA = Vcf(); vWireB = Vcf();
        for (int k = 0; k < 2; k++) {
            leafL[k] = Lop(); leafLp[k] = Lop(); leafHp[k] = Hip();
            leafL[k].set(sr, 0.07f); leafLp[k].set(sr, 4000.f); leafHp[k].set(sr, 200.f);
        }
        bLow.reset(); bMid.reset(); bHigh.reset();
        wMidL = Lop(); wHighL = Lop(); wLeafL = Lop(); wLeafLp = Lop();
        wLeafHp = Hip(); wHighHp = Hip();
        wMidL.set(sr, 2.f); wHighL.set(sr, 0.1f); wLeafL.set(sr, 0.07f);
        wLeafLp.set(sr, 9000.f); wLeafHp.set(sr, 1200.f); wHighHp.set(sr, 1.f);
        // the slow envelopes start where the wind keeps them, so the scene
        // does not open on the seconds the patch spends rising from zero
        leafL[0].y = leafL[1].y = wLeafL.y = 0.55f;
        wMidL.y = wHighL.y = 0.25f;
        eDoorA.y = eDoorB.y = 0.5f;
        bLow.set(sr, 80.f, 5.f);
        bMid.set(sr, 160.f, 2.f);
        bHigh.set(sr, 3000.f, 2.f);
        for (int k = 0; k < 3; k++) bBuild[k].set(sr, 800.f, 1.f);
        // the patch's fcpan positions, 0 left .. 1 right
        static const float pan4[kSpots] = {0.51f, 0.91f, 0.03f, 0.28f, 0.64f, 0.71f, 0.08f, 0.94f, 0.2f};
        static const float panW[kSpots] = {0.51f, 0.61f, 0.16f, 0.21f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f};
        line.reset(sr, ctx.rng->chance(0.5f) ? 1.f : -1.f);
        fresh = true;
        for (int i = 0; i < kSpots; i++) {
            spots[i].reset();
            float p = v == 3 ? panW[i] : pan4[i];
            spots[i].update(*ctx.space, 2.f * p - 1.f, 1.f, true);
            place[i] = line.along(2.f * p - 1.f);
        }
    }

    void control(Context&, const Controls& c) override {
        speedK = 2.f * c.amount;
        crossing = GustLine::crossing(c.amount);
        gustK = 100.f * c.p[0];
        squallK = 40.f * c.p[1];
        whistle = 2.f * c.p[2];
        fscale = expmap(1.f - c.p[3], 0.5f, 2.f);
        bDoorA.set(sr, 400.f * fscale, 40.f);
        bDoorB.set(sr, 200.f * fscale, 40.f);
        if (variant == 3) {
            bLow.set(sr, 80.f * fscale, 5.f);
            bMid.set(sr, 160.f * fscale, 2.f);
            bHigh.set(sr, 3000.f * fscale, 2.f);
        }
    }

    void process(Context& ctx, Bus& bus) override {
        Rng& rng = *ctx.rng;
        double dph = kTwoPi * 0.1 / sr;
        const bool warm = variant == 3;
        const float wBuild = 1.f;
        const float wDoor = (variant == 0 || variant == 2) ? whistle : 0.f;
        const float wWire = (variant == 0 || variant == 1) ? whistle : 0.f;
        const float wLeaf = variant == 0 ? 1.f : 0.f;

        if (fresh) {
            fresh = false;
            line.fill(clampf(0.5f * speedK, 0.f, 1.f));
            for (float& x : vNow) x = clampf(0.5f * speedK, 0.f, 1.f);
        }
        float dv[kSpots], sp = 0.f;
        for (int i = 0; i < kSpots; i++) dv[i] = (line.read(place[i] * crossing) - vNow[i]) * (1.f / kBlock);

        for (int n = 0; n < kBlock; n++) {
            // windspeed
            float a = 0.25f * speedK * (1.f + (float)std::cos(swell));
            swell += dph;
            if (swell > kTwoPi) swell -= kTwoPi;
            float gust = g2.step(g1.step(rng.bi() * nk)) * gustK * ((a + 0.5f) * (a + 0.5f) - 0.125f);
            float q = (std::max(a, 0.4f) - 0.4f) * 8.f;
            float squall = s2.step(s1.step(rng.bi() * nk)) * squallK * q * q;
            sp = clampf(a + gust + squall, 0.f, 1.f);
            // the speed where each source is
            for (int i = 0; i < kSpots; i++) vNow[i] += dv[i];
            const float* v = vNow;
            float out[kSpots] = {0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f};
            if (!warm) {
                // buildings: three facades sharing the patch's power
                static const int at[3] = {0, 6, 7};
                for (int k = 0; k < 3; k++) {
                    float s = v[at[k]] + 0.2f;
                    float b = bBuild[k].step(rng.bi()) * s;
                    float cz = clampf(0.6f * s, 0.f, 0.99f);
                    float y = b - cz * rz[k];
                    rz[k] = b;
                    out[at[k]] += y * 0.2f * 0.577f * wBuild;
                }
                // leaves: two trees, at 0.71 as in the patch and at 0.2
                static const int tree[2] = {5, 8};
                for (int k = 0; k < 2 && wLeaf > 0.f; k++) {
                    float L = leafL[k].step(v[tree[k]] + 0.3f);
                    float T = 1.f - 0.4f * L;
                    float w = rng.bi();
                    float lv = (std::max(w, T) - T) * T;
                    lv = leafLp[k].step(leafHp[k].step(lv)) * (L - 0.2f) * 0.8f;
                    out[tree[k]] += lv * 0.707f * wLeaf;
                }
                if (wDoor > 0.f) {
                    // doorway at 0.91: 400 Hz, speeds 0.35 .. 0.6
                    float ca = (clampf(v[1], 0.35f, 0.6f) - 0.35f) * 2.f - 0.25f;
                    float ea = eDoorA.step(std::cos(kTwoPi * ca));
                    oDoorA += (30.0 + 200.0 * ea) * fscale / sr;
                    oDoorA -= std::floor(oDoorA);
                    out[1] += bDoorA.step(rng.bi()) * ea * 2.f * (float)std::cos(kTwoPi * oDoorA) * wDoor;
                    // doorway at 0.03: 200 Hz, speeds 0.25 .. 0.5
                    float cb = (clampf(v[2], 0.25f, 0.5f) - 0.25f) * 2.f - 0.25f;
                    float eb = eDoorB.step(std::cos(kTwoPi * cb));
                    oDoorB += (20.0 + 100.0 * eb) * fscale / sr;
                    oDoorB -= std::floor(oDoorB);
                    out[2] += bDoorB.step(rng.bi()) * eb * 2.f * (float)std::cos(kTwoPi * oDoorB) * wDoor;
                } else {
                    // keep the windows' state moving so a switch does not jump
                    float ca = (clampf(v[1], 0.35f, 0.6f) - 0.35f) * 2.f - 0.25f;
                    eDoorA.step(std::cos(kTwoPi * ca));
                    float cb = (clampf(v[2], 0.25f, 0.5f) - 0.25f) * 2.f - 0.25f;
                    eDoorB.step(std::cos(kTwoPi * cb));
                }
                if (wWire > 0.f) {
                    float va = v[3], vb = v[4];
                    float ya = vWireA.step(rng.bi(), 800.f * (va + 0.1f) / 0.6f * fscale, 60.f, sr);
                    out[3] += ya * (va + 0.12f) * (va + 0.12f) * 1.2f * wWire;
                    float yb = vWireB.step(rng.bi(), 1500.f * (vb + 0.1f) / 0.6f * fscale, 60.f, sr);
                    out[4] += yb * vb * vb * 2.f * wWire;
                }
            } else {
                // warmwind: the low band at 0.51
                float lo = std::cos(kTwoPi * (2.f * bLow.step(rng.bi()) - 0.25f));
                out[0] += lo * v[0] * 0.2f;
                // bp 160 at 0.61
                float em = clampf(wMidL.step(v[1]) - 0.3f, 0.f, 1.f) + 0.1f;
                out[1] += bMid.step(rng.bi()) * em;
                // fine leaves at 0.16
                float L = wLeafL.step(v[2] + 0.3f);
                float T = 1.f - 0.4f * L;
                float w = rng.bi();
                float lv = (std::max(w, T) - T) * T;
                lv = wLeafLp.step(wLeafHp.step(lv)) * clampf(L - 0.3f, 0.f, 1.f) * 0.4f;
                out[2] += lv;
                // the 3 kHz hiss at 0.21
                float eh = clampf(wHighL.step(v[3]) - 0.3f, 0.f, 1.f);
                out[3] += wHighHp.step(bHigh.step(rng.bi())) * eh * 0.1f * whistle;
            }
            for (int i = 0; i < kSpots; i++) spots[i].put(out[i] * 0.45f, bus, n);
        }
        line.push(sp);
    }
};

} // namespace locus
