// locus - Wind, after Farnell chapter 41.
//
// Wind has no sound of its own: it sounds where it meets things. One air
// speed signal (a base, gusts on a square law, squalls only near the top)
// is written into a history, and every source reads it through its own
// delay, so the scene moves together but not at once: the gust reaches the
// wires a beat after the wall. Sources: a rough-surface band (bandpassed
// noise at 800 Hz), the swept bed (the same band through a moving zero),
// whistles (narrow bands at Q 60 whose pitch follows the speed and the
// obstacle size) and howls (a narrow band ring-modulated by a swept
// oscillator, sounding only inside a window of speeds).
#pragma once

#include "engine.hpp"
#include "gens.hpp"

namespace locus {

struct Wind : Engine {
    const char* name() const override { return "Wind"; }
    const char* family() const override { return "Air and fire"; }
    const char* amountLabel() const override { return "speed"; }
    const char* paramLabel(int i) const override {
        static const char* l[4] = {"gusts", "turbul", "whistle", "obstacle"};
        return l[i];
    }
    int variantCount() const override { return 4; }
    const char* variantName(int v) const override {
        static const char* n[4] = {"Open", "Wires", "Cracks", "Building edges"};
        return n[v];
    }
    float trim() const override {
        static const float t[4] = {0.66f, 0.66f, 0.673f, 0.946f};
        return t[variant];
    }

    // the speed history, one entry per block: 2.5 s at 384 kHz
    static const int kHist = 32768;
    float hist[kHist];
    int hw = 0;
    float blockRate = 1500.f;
    float histAt(float seconds) const {
        int d = std::min(kHist - 1, (int)(seconds * blockRate));
        return hist[(hw - 1 - d) & (kHist - 1)];
    }

    static const int kWhistles = 4, kHowls = 2;
    struct Whistle {
        PdBp band;
        Spot spot;
        float delay, base, span, gain, thresh, az, v = 0.f;
    };
    struct Howl {
        PdBp band;
        Spot spot;
        OnePole env;
        float delay, lo, hi, f0, fspan, phase = 0.f, az, e = 0.f;
    };
    Whistle wh[kWhistles];
    Howl hw2[kHowls];
    int nWhistle = 2, nHowl = 1;

    PdBp roughL, roughR;
    float zl = 0.f, zr = 0.f; // the swept zero's memory
    Bed bed;
    OnePole gustA, gustB, squallA, squallB, gustDc, squallDc;
    Drift swell;
    int variant = 0;
    float speed = 0.3f, gustiness = 0.5f, turb = 0.5f, whistle = 0.5f, obstacle = 0.5f;
    float v = 0.f;         // the speed now
    float vSmooth = 0.f;
    bool above = false;
    float fScale = 1.f;
    float roughHz = 800.f;

    void reset(Context& ctx, int var) override {
        variant = var;
        float sr = ctx.sr;
        Rng& rng = *ctx.rng;
        blockRate = sr / kBlock;
        std::memset(hist, 0, sizeof(hist));
        hw = 0;
        gustA.setFreq(sr, 0.5f); gustB.setFreq(sr, 0.5f);
        squallA.setFreq(sr, 3.f); squallB.setFreq(sr, 3.f);
        gustDc.setFreq(sr / kBlock, 0.05f); squallDc.setFreq(sr / kBlock, 0.05f);
        gustA.reset(); gustB.reset(); squallA.reset(); squallB.reset(); gustDc.reset(); squallDc.reset();
        swell.set(sr / kBlock, 3.f);
        swell.reset(0.5f);
        above = false;
        bed.reset();
        zl = zr = 0.f;
        roughL.reset(); roughR.reset();
        v = vSmooth = 0.f;

        // the obstacles of this place. Delays and pans after the book's
        // example, the rest per variant.
        roughHz = var == 3 ? 400.f : 800.f;
        nWhistle = var == 0 ? 1 : (var == 1 ? 4 : (var == 2 ? 3 : 2));
        nHowl = var == 3 ? 2 : (var == 2 ? 2 : 1);
        for (int i = 0; i < kWhistles; i++) {
            Whistle& w = wh[i];
            w.band.reset(); w.spot.reset();
            w.delay = 0.1f + 0.9f * i / (float)kWhistles + rng.range(0.f, 0.2f);
            w.az = rng.range(-0.9f, 0.9f);
            w.v = 0.f;
            if (var == 2) {        // cracks: small gaps, high and thin
                w.base = rng.range(1400.f, 2600.f); w.span = w.base * 0.8f; w.thresh = 0.25f;
            } else if (var == 1) { // wires: the book's two and two more
                static const float b[4] = {600.f, 1000.f, 800.f, 1300.f};
                static const float s[4] = {400.f, 1000.f, 500.f, 900.f};
                w.base = b[i] * rng.range(0.95f, 1.05f); w.span = s[i]; w.thresh = 0.12f;
            } else {
                w.base = rng.range(600.f, 1000.f); w.span = w.base * 0.7f; w.thresh = 0.12f + 0.1f * i;
            }
            w.gain = 1.4f;
        }
        for (int i = 0; i < kHowls; i++) {
            Howl& h = hw2[i];
            h.band.reset(); h.spot.reset(); h.phase = 0.f; h.e = 0.f;
            h.env.setFreq(sr / kBlock, i ? 0.1f : 0.5f); h.env.reset();
            // the book's two: a window, a band and an oscillator range each
            h.delay = i ? 0.3f : 0.1f;
            h.lo = i ? 0.25f : 0.35f;
            h.hi = i ? 0.5f : 0.6f;
            h.f0 = i ? 20.f : 30.f;
            h.fspan = i ? 100.f : 200.f;
            h.az = i ? -0.9f : 0.8f;
            if (rng.chance(0.5f)) h.az = -h.az;
        }
    }

    void control(Context& ctx, const Controls& c) override {
        speed = c.amount;
        gustiness = c.p[0];
        turb = c.p[1];
        whistle = c.p[2];
        obstacle = c.p[3];
        // a bigger obstacle sheds slower vortices: lower whistles and howls
        fScale = expmap(1.f - obstacle, 0.45f, 2.2f);
        Space& sp = *ctx.space;
        bed.update(sp, 1.f, 1.f);
        for (int i = 0; i < nWhistle; i++) wh[i].spot.update(sp, wh[i].az, 0.7f + 0.3f * i);
        for (int i = 0; i < nHowl; i++) hw2[i].spot.update(sp, hw2[i].az, 0.8f);
    }

    void process(Context& ctx, Bus& bus) override {
        float sr = ctx.sr;
        Rng& rng = *ctx.rng;

        // the air speed, once per block: the base follows the knob with a
        // slow swell (gusts knob), gusts grow on a square law of the base,
        // squalls appear only above 0.4 (the book's windspeed patch)
        float sw = swell.tick(sr / kBlock, rng, 6.f);
        float base = speed * (0.85f + 0.3f * gustiness * (sw - 0.5f)) * 0.6f;
        float gust = 0.f, squall = 0.f;
        for (int i = 0; i < kBlock; i++) {
            gust = gustA.lp(gustB.lp(rng.bi()));
            squall = squallA.lp(squallB.lp(rng.bi()));
        }
        gust = (gust - gustDc.lp(gust)) * 50.f;
        squall = (squall - squallDc.lp(squall)) * 20.f * (0.5f + turb);
        float g = (base + 0.5f) * (base + 0.5f) - 0.125f;
        float q = (std::max(base, 0.4f) - 0.4f) * 8.f;
        float vNew = clampf(base + gust * g * gustiness * 2.f + squall * q * q * (0.3f + gustiness), 0.f, 1.f);
        hist[hw] = vNew;
        hw = (hw + 1) & (kHist - 1);
        if (!above && vNew > 0.75f) { above = true; bus.event[0] = 1; }
        if (above && vNew < 0.6f) above = false;

        float v0 = histAt(0.f);
        float coef = clampf((v0 + 0.2f) * 0.6f, 0.f, 0.99f);
        roughL.set(sr, roughHz, 1.f);
        roughR.set(sr, roughHz, 1.f);

        for (int i = 0; i < nWhistle; i++) {
            Whistle& w = wh[i];
            float vv = histAt(w.delay);
            w.v = vv;
            w.band.set(sr, (w.base + w.span * vv) * fScale, 60.f);
        }
        float howlAmp[kHowls], howlF[kHowls];
        for (int i = 0; i < nHowl; i++) {
            Howl& h = hw2[i];
            float vv = histAt(h.delay);
            float w = (clampf(vv, h.lo, h.hi) - h.lo) / (h.hi - h.lo) * 0.5f - 0.25f;
            float e = h.env.lp(std::cos(kTwoPi * w) * (vv > h.lo && vv < h.hi ? 1.f : 0.f));
            h.e = e;
            howlF[i] = (h.f0 + h.fspan * e) * fScale;
            howlAmp[i] = e * 2.f;
            h.band.set(sr, (i ? 200.f : 400.f) * fScale, 40.f);
        }

        // the bed's level slides across the block from the last speed
        float vs0 = vSmooth;
        vSmooth = v0;
        for (int n = 0; n < kBlock; n++) {
            float vv = vs0 + (v0 - vs0) * (n + 1) / kBlock + 0.2f;
            float wl = rng.bi(), wr = rng.bi();
            // the rough surface and the swept bed, a decorrelated pair
            float sl = roughL.step(wl) * vv, sr2 = roughR.step(wr) * vv;
            float swl = sl - coef * zl, swr = sr2 - coef * zr;
            zl = sl; zr = sr2;
            float mixS = 0.3f, mixW = 0.2f + 0.4f * turb;
            bed.put((sl * mixS + swl * mixW) * 2.2f, (sr2 * mixS + swr * mixW) * 2.2f, bus, n);

            float white = rng.bi();
            for (int i = 0; i < nWhistle; i++) {
                Whistle& w = wh[i];
                float a = w.v + w.thresh - 0.12f;
                a = a > 0.f ? a * a : 0.f;
                if (w.v < w.thresh * 0.5f) a = 0.f;
                w.spot.put(w.band.step(white) * a * w.gain * whistle * 2.f, bus, n);
            }
            for (int i = 0; i < nHowl; i++) {
                Howl& h = hw2[i];
                h.phase += howlF[i] / sr;
                h.phase -= (float)(int)h.phase;
                float y = h.band.step(white) * howlAmp[i] * std::cos(kTwoPi * h.phase);
                h.spot.put(y * (0.4f + whistle) * 2.f, bus, n);
            }
        }
    }
};

} // namespace locus
