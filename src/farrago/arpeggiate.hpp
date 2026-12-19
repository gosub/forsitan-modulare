// farrago - Arpeggiate: a narrow band sweeps the spectrum and plays the
// partials it touches, which ring on after it has passed (ideas.md C2,
// after CDP's `hilite arpeg` and `glisten`, written here from their
// documented behaviour).
//
//   Up, Down, Up-down  the band sweeps RANGE, centred on 1 kHz, RATE times
//                      a second
//   Random             the band jumps to a new place 8 x RATE times a second
//   Glisten            the bins of RANGE dealt at random into SETS sets,
//                      played one after the other, all of them RATE times
//                      a second
//
// A partial the band touches is the input's while the band is on it; then
// it is held, and dies away in SUSTAIN. A press of HOLD sends the sweep
// back to its start, so a clock into HOLD locks it to a tempo.
#pragma once

#include "spectral.hpp"

namespace farrago {

struct Arpeggiate : Spectral {
    enum { UP, DOWN, UPDOWN, RANDOM, GLISTEN, VARIANTS };
    static const int kMaxSets = 32;

    std::vector<float> heldL, heldR, heldF;
    std::vector<uint8_t> setOf;
    float phase = 0.f, rate = 1.f, widthOct = 0.25f, decay = 0.99f, spanOct = 5.f;
    float jump = 0.5f; // Random's place
    int sets = 8, dealtFor = -1, dealtN = 0;
    bool restart = false;

    const char* name() const override { return "Arpeggiate"; }
    int variantCount() const override { return VARIANTS; }
    const char* variantName(int v) const override {
        static const char* names[VARIANTS] = {"Up", "Down", "Up-down", "Random", "Glisten"};
        return names[v];
    }
    const char* paramLabel(int i) const override {
        static const char* labels[4] = {"rate", "width", "sustain", "range"};
        if (i == 1 && variant == GLISTEN) return "sets";
        return labels[i];
    }

    // only the partials touched sound: a narrow band of a full spectrum
    // is quieter than all of it (farrago_probe's level check)
    float trim() const override { return 2.8f; }

    void prepareSpectral(float) override {
        int b = kMaxN / 2 + 1;
        heldL.assign(b, 0.f);
        heldR.assign(b, 0.f);
        heldF.assign(b, 0.f);
        setOf.assign(b, 0);
    }

    void resetSpectral(Context&) override {
        std::fill(heldL.begin(), heldL.end(), 0.f);
        std::fill(heldR.begin(), heldR.end(), 0.f);
        phase = 0.f;
        dealtFor = -1;
        restart = false;
    }

    void control(Context& ctx, const Controls& c) override {
        rate = expmap(c.p[0], 0.05f, 20.f);
        widthOct = expmap(c.p[1], 1.f / 12.f, 2.f);
        sets = 2 + (int)std::lround(c.p[1] * (kMaxSets - 2));
        decay = std::exp(-6.9078f * hop / (ctx.sr * expmap(c.p[2], 0.05f, 10.f)));
        spanOct = 1.f + 8.f * c.p[3];
        if (c.press) restart = true;
    }

    void frame(Context& ctx, Frame& fr) override {
        int bins = fr.bins;
        Rng& rng = *ctx.rng;
        if (restart) {
            phase = 0.f;
            restart = false;
        }
        float before = phase;
        phase += rate * fr.hop / ctx.sr;
        bool wrapped = false;
        while (phase >= 1.f) { phase -= 1.f; wrapped = true; }
        if (variant == RANDOM && (wrapped || before == 0.f || (int)(phase * 8.f) != (int)(before * 8.f)))
            jump = rng.uni();

        float lo = std::max(20.f, 1000.f * std::pow(2.f, -0.5f * spanOct));
        float hi = std::min(0.45f * ctx.sr, 1000.f * std::pow(2.f, 0.5f * spanOct));
        float span = std::log2(hi / lo);

        // which bins are played now
        int set = -1;
        float c0 = 0.f, c1 = 0.f;
        if (variant == GLISTEN) {
            if (dealtFor != sets || dealtN != bins) {
                for (int k = 0; k < bins; k++) setOf[k] = (uint8_t)rng.below(sets);
                dealtFor = sets;
                dealtN = bins;
            }
            set = std::min(sets - 1, (int)(phase * sets));
        } else {
            float x = variant == UP ? phase : variant == DOWN ? 1.f - phase
                    : variant == UPDOWN ? 1.f - std::fabs(2.f * phase - 1.f) : jump;
            float centre = span * x;
            c0 = centre - 0.5f * widthOct;
            c1 = centre + 0.5f * widthOct;
        }

        fr.own[0] = fr.own[bins - 1] = 1;
        for (int c = 0; c < 2; c++) fr.oMag[c][0] = fr.oMag[c][bins - 1] = 0.f;
        for (int k = 1; k < bins - 1; k++) {
            float hz = k * fr.binHz;
            bool on = false;
            if (hz >= lo && hz <= hi) {
                if (set >= 0) on = setOf[k] == set;
                else {
                    float o = std::log2(hz / lo);
                    on = o >= c0 && o <= c1;
                }
            }
            if (on) {
                heldL[k] = fr.mag[0][k];
                heldR[k] = fr.mag[1][k];
                heldF[k] = fr.fr[2][k];
            } else {
                heldL[k] *= decay;
                heldR[k] *= decay;
            }
            fr.oMag[0][k] = heldL[k];
            fr.oMag[1][k] = heldR[k];
            fr.oFr[0][k] = fr.oFr[1][k] = on ? fr.fr[2][k] : heldF[k];
            fr.oPh[0][k] = fr.ph[0][k];
            fr.oPh[1][k] = fr.ph[1][k];
            fr.own[k] = on;
        }
    }
};

} // namespace farrago
