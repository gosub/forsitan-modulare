// farrago - Waver: the spectrum swings between its own harmonic state and
// a stretched, inharmonic one (ideas.md C8, after CDP's `strange waver`,
// written here from its documented behaviour; Warp after the spectral
// warping in cirrostratus's MIRROR, taken as an idea only).
//
//   Waver  above FLOOR, a partial at f goes to FLOOR * (f / FLOOR)^k, with
//          k swinging between 1 and STRETCH at RATE; SHAPE takes the swing
//          from a sine to a square. STRETCH runs from 0.5 (the spectrum
//          squeezes) to 4; at a third of its travel it is 1, no change
//   Warp   the frequency axis above FLOOR bent by BEND, so the partials
//          crowd at the bottom or at the top, the bend wobbling at RATE by
//          DEPTH
//   Waver CV, Warp CV  the same, moved by hand or by CV instead of the
//          swing: SWING (P2, and the CV under it) is where between the
//          spectrum as it is (0) and stretched by STRETCH, or bent by BEND
//          (1) it stands; SMOOTH glides it, from at once to 0.5 s
//
// A moved bin takes its frequency through the same map as its place.
#pragma once

#include "spectral.hpp"

namespace farrago {

struct Waver : Spectral {
    enum { WAVER, WARP, WAVER_CV, WARP_CV, VARIANTS };

    BinMover mover;
    float p1 = 0.5f, rateHz = 0.5f, floorHz = 100.f, p4 = 0.5f;
    float lfo = 0.f;
    float swing = 0.f, swingTo = 0.f; // the CV variants' position, 0..1

    const char* name() const override { return "Waver"; }
    int variantCount() const override { return VARIANTS; }
    const char* variantName(int v) const override {
        static const char* names[VARIANTS] = {"Waver", "Warp", "Waver CV", "Warp CV"};
        return names[v];
    }
    const char* paramLabel(int i) const override {
        static const char* labels[VARIANTS][4] = {{"stretch", "rate", "floor", "shape"},
                                                  {"bend", "rate", "floor", "depth"},
                                                  {"stretch", "swing", "floor", "smooth"},
                                                  {"bend", "swing", "floor", "smooth"}};
        return labels[variant][i];
    }

    void prepareSpectral(float) override { mover.prepare(kMaxN / 2 + 1); }
    void resetSpectral(Context&) override {
        lfo = 0.f;
        swing = swingTo;
    }

    void control(Context&, const Controls& c) override {
        p1 = c.p[0];
        rateHz = expmap(c.p[1], 0.02f, 10.f);
        floorHz = expmap(c.p[2], 20.f, 2000.f);
        p4 = c.p[3];
        swingTo = clampf(c.p[1], 0.f, 1.f);
    }

    void frame(Context& ctx, Frame& fr) override {
        int bins = fr.bins;
        lfo += rateHz * fr.hop / ctx.sr;
        lfo -= std::floor(lfo);
        float s = std::sin(2.f * kPi * lfo);
        bool byHand = variant == WAVER_CV || variant == WARP_CV;
        if (byHand) {
            // SMOOTH: a glide of up to 0.5 s; at zero, at once
            float tau = p4 <= 0.f ? 0.f : 0.5f * p4 * p4;
            float a = tau <= 0.f ? 1.f : 1.f - std::exp(-(float)fr.hop / (ctx.sr * tau));
            swing += a * (swingTo - swing);
        }

        // the exponent the frequencies above FLOOR are raised to
        float k;
        float top = std::min(20000.f, 0.45f * ctx.sr);
        if (variant == WAVER_CV) {
            k = 1.f + (expmap(p1, 0.5f, 4.f) - 1.f) * swing;
        } else if (variant == WARP_CV) {
            k = std::pow(expmap(p1, 0.33f, 3.f), swing);
        } else if (variant == WAVER) {
            // SHAPE: a sine at zero, nearly a square at the top
            float hard = 0.1f + 20.f * p4 * p4;
            float sw = 0.5f + 0.5f * std::tanh(hard * s) / std::tanh(hard);
            float stretch = expmap(p1, 0.5f, 4.f);
            k = 1.f + (stretch - 1.f) * sw;
        } else {
            float bend = expmap(p1, 0.33f, 3.f);
            k = bend * std::pow(2.f, 1.5f * p4 * s);
        }
        float fl = floorHz / fr.binHz;
        float tp = top / fr.binHz;
        auto map = [&](float b) {
            if (b <= fl) return b;
            if (variant == WAVER || variant == WAVER_CV) return fl * std::pow(b / fl, k);
            float x = std::log(b / fl) / std::log(tp / fl);
            if (x >= 1.f) return b;
            return fl * std::pow(tp / fl, std::pow(x, k));
        };

        fr.passThrough();
        int a = std::max(1, (int)std::ceil(fl));
        int b = bins - 2;
        if (a >= b) return;
        mover.begin(fr, a, b);
        const float* m[3] = {fr.mag[0], fr.mag[1], fr.mag[2]};
        bool still = std::fabs(k - 1.f) < 1e-4f;
        for (int i = a; i <= b; i++) {
            int d = (int)std::lround(map((float)i));
            mover.add(fr, m, i, d, map(fr.fr[2][i]), still);
        }
        mover.end(fr, a, b);
    }
};

} // namespace farrago
