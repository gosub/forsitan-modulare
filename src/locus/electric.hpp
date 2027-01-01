// locus - Electric, a port of Andy Farnell's Pure Data patches for chapter
// 39 of Designing Sound (MIT Press, 2010): `humandsparks.pd` and the
// abstractions it uses (`chplz.pd`, `randgate.pd`, `snap.pd`,
// `spark6formant.pd`, `comb1.pd`), `hum1.pd` and `sparks1.pd`.
//
// humandsparks, a transformer with bad insulation:
//   hum      a rising phasor at twice the mains plus 0.2 Hz and a falling one
//            at twice the mains minus 0.2 Hz, summed, minus 1: a pulse whose
//            width walks round at 0.4 Hz. Its level is a random flicker,
//            500 (noise through lop~ 2 twice)^2, and it is clipped to
//            -0.9 .. 0.1
//   sparks   chplz: the falling phasor times 3 + 700 (noise, lop~ 0.1 twice,
//            rectified); where the product is under 1 it is v, and the
//            output v cos(2 pi 12 (v + 0.1)^2), hip~ 300: a short chirp at
//            the end of every cycle. Through randgate 3 0.0008 (open while
//            noise lowpassed twice at 3 Hz is over 0.0008, the edge smoothed
//            at 30 Hz) and only while the hum, lowpassed twice at 15 Hz and
//            times 500, is over 0.1; x 0.6
//   snaps    threshold~ 0.03 on the hum: each crossing fires snap 1.8, an
//            osc~ falling from 7020 Hz under a 10 ms line and noise under a
//            500 ms line to the fourth power, through spark6formant (bp~
//            1296 Q 8 x 2.5, 864 Q 7 x 1.2, 8280 Q 5 x 2, 12960 Q 5 x 2,
//            then bp~ 2500 Q 0.5); x 0.05
//   comb1    all three into a delay of 20 ms plus the flicker, fed back at
//            0.2 through lop~ 3000
// hum1 is the hum alone: both phasors rising, clipped to +-0.5, times the
// flicker, through the same comb. sparks1 is the sparks alone: chplz on a
// falling phasor at twice the mains, factor 4 + 700 (...), randgate, x 0.4.
//
// Variants: Mains 50 Hz and Mains 60 Hz are humandsparks at 100 and 120 Hz,
// Arcing is sparks1, Transformer is hum1 (at 50 Hz). The phasors run in
// double precision so the mains is exact at any rate.
// Knobs: INTENSITY moves randgate's threshold (x4 .. x0.25 of 0.0008: more
// arcing as it turns up), HARMONICS the comb's feedback (0 .. 0.4, the
// patch's 0.2 at the middle), BUZZ the flicker's 500 (x0.25 .. x4),
// UNSTABLE the phasors' 0.2 Hz slip (0 .. 0.4 Hz), CRACKLE the snaps' 0.05
// (0 .. 0.1).
// After recordings, three things are not the patch's. The hum never falls
// silent between two swells of the flicker (kSteady), and the mains one
// carries the upper partials of loose laminations. And no two sparks are
// alike: each half cycle strikes one of its own strength, length and moment,
// or none, a short tear of noise over the chirp, where the patch's are a
// row of equal pulses, a tone at 100 Hz. Sparks and snaps sit lower against
// the hum than in the patch.
// Pd's objects keep their formulas: lop~, hip~, bp~ with Pd's own cosine
// (zero above a quarter of the rate), clip~, threshold~, vd~. The noise into
// the slow lowpasses is scaled by sqrt(sr / 48 kHz) so the flicker and the
// gates behave as at 48 kHz at any rate.
#pragma once

#include "engine.hpp"
#include "gens.hpp"

namespace locus {

struct Electric : Engine {
    const char* name() const override { return "Electric"; }
    const char* family() const override { return "City and machines"; }
    const char* amountLabel() const override { return "intensity"; }
    const char* paramLabel(int i) const override {
        static const char* l[4] = {"harmonics", "buzz", "unstable", "crackle"};
        return l[i];
    }
    int variantCount() const override { return 4; }
    const char* variantName(int v) const override {
        static const char* n[4] = {"Mains 50 Hz", "Mains 60 Hz", "Arcing", "Transformer"};
        return n[v];
    }
    float trim() const override {
        static const float t[4] = {6.4f, 6.0f, 3.3f, 14.f};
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
    // Pd's bp~ with its own cosine, which is 0 above a quarter of the rate
    struct Bp {
        float c1 = 0.f, c2 = 0.f, g = 0.f, y1 = 0.f, y2 = 0.f;
        void set(float sr, float hz, float q) {
            float w = hz * kTwoPi / sr;
            float omr = q < 0.001f ? 1.f : std::min(1.f, w / q);
            float r = 1.f - omr;
            float qc = 0.f;
            if (w <= 0.5f * kPi) {
                float g2 = w * w;
                qc = ((g2 * g2 * g2 * (-1.f / 720.f) + g2 * g2 * (1.f / 24.f)) - g2 * 0.5f) + 1.f;
            }
            c1 = 2.f * qc * r;
            c2 = -r * r;
            g = 2.f * omr * (omr + r * w);
        }
        float step(float x) {
            float y = g * x + c1 * y1 + c2 * y2;
            y2 = y1; y1 = y;
            return y;
        }
    };

    // the comb's line, 100 ms at 384 kHz
    // the hum under the flicker: the patch's own falls silent between two
    // swells, a transformer does not
    static constexpr float kSteady = 2.5e-5f;
    enum { kComb = 65536 };
    float comb[kComb];
    int cw = 0;
    Lop combLp;

    double ph1 = 0.0, ph2 = 0.0;
    Lop fl1, fl2;               // the flicker
    Lop ch1, ch2;               // chplz's factor
    Lop rg1, rg2, rgEdge;       // randgate
    Lop hl1, hl2, hEdge;        // the hum's level, gating the sparks
    Hip chHip, lam;
    // threshold~ and snap
    bool armed = true;
    float envA = 0.f, envB = 0.f, decA = 0.f, decB = 0.f, lastSnap = 1.f;
    double oscPh = 0.0;
    Bp f1, f2, f3, f4, fOut;
    bool gateWasOpen = false;
    Spot spot;

    int variant = 0;
    float sr = 48000.f, isr = 1.f / 48000.f, nk = 1.f;
    float thresh = 0.0008f, fb = 0.2f, buzz = 500.f, slip = 0.2f, snapG = 0.05f;

    void reset(Context& ctx, int v) override {
        variant = v;
        sr = ctx.sr;
        isr = 1.f / sr;
        nk = std::sqrt(sr / 48000.f);
        Rng& rng = *ctx.rng;
        std::memset(comb, 0, sizeof(comb));
        cw = 0;
        combLp = Lop(); combLp.set(sr, 3000.f);
        ph1 = rng.uni(); ph2 = rng.uni();
        fl1 = Lop(); fl2 = Lop(); fl1.set(sr, 2.f); fl2.set(sr, 2.f);
        ch1 = Lop(); ch2 = Lop(); ch1.set(sr, 0.1f); ch2.set(sr, 0.1f);
        rg1 = Lop(); rg2 = Lop(); rgEdge = Lop();
        rg1.set(sr, 3.f); rg2.set(sr, 3.f); rgEdge.set(sr, 30.f);
        hl1 = Lop(); hl2 = Lop(); hEdge = Lop();
        hl1.set(sr, 15.f); hl2.set(sr, 15.f); hEdge.set(sr, 30.f);
        chHip = Hip(); chHip.set(sr, 300.f);
        lam = Hip(); lam.set(sr, 600.f);
        spLo.reset(); spHi.reset();
        spLo.set(sr, 2100.f, 0.6f); spHi.set(sr, 6200.f, 0.7f);
        spE = 0.f; spWait = false; spTick = 160.f / sr;
        strike(rng);
        armed = true;
        envA = envB = 0.f;
        decA = 1.f / (0.01f * sr);
        decB = 1.f / (0.5f * sr);
        lastSnap = 1.f;
        oscPh = 0.0;
        f1 = Bp(); f2 = Bp(); f3 = Bp(); f4 = Bp(); fOut = Bp();
        f1.set(sr, 720.f * 1.8f, 8.f);
        f2.set(sr, 480.f * 1.8f, 7.f);
        f3.set(sr, 4600.f * 1.8f, 5.f);
        f4.set(sr, 7200.f * 1.8f, 5.f);
        fOut.set(sr, 2500.f, 0.5f);
        gateWasOpen = false;
        spot.reset();
        spot.update(*ctx.space, rng.range(-0.3f, 0.3f), 1.f, true);
    }

    void control(Context&, const Controls& c) override {
        thresh = 0.0008f * expmap(1.f - c.amount, 0.25f, 4.f);
        fb = 0.4f * c.p[0];
        buzz = 500.f * expmap(c.p[1], 0.25f, 4.f);
        slip = 0.4f * c.p[2];
        snapG = 0.05f * c.p[3];
    }

    // chplz: phasor times factor; under 1 it is v, the chirp v cos(...)
    float chplz(float ph, float k) {
        float x = ph * k;
        float v = x < 1.f ? x : 0.f;
        float u = v + 0.1f;
        return chHip.step(std::cos(kTwoPi * 12.f * u * u) * v);
    }
    // one spark, struck once a half cycle: the patch's chirp, but no two
    // alike in strength, length or moment, some missing, and each tearing
    // the air: a burst of noise, fierce and short, as in recordings
    float spA = 1.f, spK = 1.f, spAt = 0.f, spE = 0.f, spDec = 0.f, spTick = 0.f;
    bool spWait = false;
    Svf spLo, spHi;
    void strike(Rng& rng) {
        spA = rng.chance(0.12f) ? 0.f : 0.25f + 0.75f * rng.uni();
        spK = rng.range(0.7f, 1.5f);
        spAt = rng.range(0.f, 0.35f);
        spDec = std::exp(-1.f / (rng.range(0.0006f, 0.0035f) * sr));
        spWait = true;
    }
    // ph falls 1..0 over the half cycle
    float spark(Rng& rng, float ph, float k) {
        float chirp = chplz(ph, k * spK) * spA;
        if (spWait && 1.f - ph >= spAt) { spWait = false; spE = spA; }
        // and the tail crackles: single grains, fewer and fewer
        if (rng.chance(spTick)) spE = std::max(spE, spA * rng.uni());
        spE *= spDec;
        float w = rng.bi() * spE;
        float n = spHi.bpNorm(w) * 2.2f + spLo.bpNorm(w) * 1.1f;
        return 0.35f * chirp + n;
    }
    // randgate 3 thresh
    float randgate(Rng& rng) {
        float l = rg2.step(rg1.step(rng.bi() * nk));
        float o = clampf(1e9f * (std::max(l, thresh) - thresh), 0.f, 1.f);
        return rgEdge.step(o);
    }
    // the comb: out = the line read at d ms, in = x + fb lop(out)
    float combStep(float x, float dms) {
        float d = clampf(dms * 0.001f * sr, 1.f, (float)(kComb - 2));
        int i = (int)d;
        float f = d - (float)i;
        float a = comb[(cw - i) & (kComb - 1)];
        float b = comb[(cw - i - 1) & (kComb - 1)];
        float out = a + (b - a) * f;
        comb[cw] = x + combLp.step(out * fb);
        cw = (cw + 1) & (kComb - 1);
        return out;
    }

    void process(Context& ctx, Bus& bus) override {
        Rng& rng = *ctx.rng;
        double mainsHz = variant == 1 ? 60.0 : 50.0;
        double f2x = 2.0 * mainsHz;
        double inc1 = (f2x + slip) / sr, inc2 = (f2x - slip) / sr;
        for (int n = 0; n < kBlock; n++) {
            float y = 0.f;
            if (variant == 2) {
                // sparks1
                ph2 -= f2x / sr;
                if (ph2 < 0.0) { ph2 += 1.0; strike(rng); }
                float k = 4.f + 700.f * std::max(0.f, ch2.step(ch1.step(rng.bi() * nk)));
                float s = spark(rng, (float)ph2, k);
                float g = randgate(rng);
                bool open = g > 0.5f;
                if (open && !gateWasOpen) bus.event[n] = 1;
                gateWasOpen = open;
                y = s * g * 0.4f;
            } else if (variant == 3) {
                // hum1
                ph1 += inc1; if (ph1 >= 1.0) ph1 -= 1.0;
                ph2 += inc2; if (ph2 >= 1.0) ph2 -= 1.0;
                float l = fl2.step(fl1.step(rng.bi() * nk));
                float flick = buzz * (kSteady + l * l);
                float h = clampf((float)(ph1 + ph2) - 1.f, -0.5f, 0.5f) * flick;
                y = combStep(h, 20.f + flick);
            } else {
                // humandsparks
                ph1 += inc1; if (ph1 >= 1.0) ph1 -= 1.0;
                ph2 -= inc2; if (ph2 < 0.0) { ph2 += 1.0; strike(rng); }
                float l = fl2.step(fl1.step(rng.bi() * nk));
                float flick = buzz * (kSteady + l * l);
                float h = clampf(((float)(ph1 + ph2) - 1.f) * flick, -0.9f, 0.1f);
                // sparks, gated twice
                float k = 3.f + 700.f * std::max(0.f, ch2.step(ch1.step(rng.bi() * nk)));
                float s = spark(rng, (float)ph2, k);
                float g = randgate(rng);
                float hl = hl2.step(hl1.step(h)) * 500.f;
                float hg = hEdge.step(clampf(1e9f * (std::max(hl, 0.1f) - 0.1f), 0.f, 1.f));
                float sp = s * g * hg * 0.2f;
                // threshold~ 0.03, rearmed below 0
                lastSnap += isr;
                if (armed && h > 0.03f) {
                    armed = false;
                    envA = envB = 1.f;
                    if (lastSnap > 0.08f) bus.event[n] = 1;
                    lastSnap = 0.f;
                } else if (!armed && h < 0.f) {
                    armed = true;
                }
                float sn = 0.f;
                if (envB > 0.f) {
                    oscPh += (20.0 + 7000.0 * envA) / sr;
                    oscPh -= std::floor(oscPh);
                    float tone = (float)std::cos(kTwoPi * oscPh) * envA;
                    float e2 = envB * envB;
                    float nz = rng.bi() * e2 * e2 * 0.5f;
                    float x = tone + nz;
                    sn = fOut.step(f1.step(x) * 2.5f + f2.step(x) * 1.2f + f3.step(x) * 2.f + f4.step(x) * 2.f);
                    envA = std::max(0.f, envA - decA);
                    envB = std::max(0.f, envB - decB);
                } else {
                    sn = fOut.step(f1.step(0.f) * 2.5f + f2.step(0.f) * 1.2f + f3.step(0.f) * 2.f + f4.step(0.f) * 2.f);
                }
                // loose laminations: the plates rattle on the hum and carry
                // its upper partials
                h += 1.6f * lam.step(h);
                y = combStep(h + sp + sn * snapG, 20.f + flick);
            }
            spot.put(y, bus, n);
        }
    }
};

} // namespace locus
