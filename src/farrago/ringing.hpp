// farrago - Ringing: bands of the spectrum rung in changes, as church bells
// are (ideas.md C11, after CDP's `speculate`, written here from its
// documented behaviour; the methods from their place notation).
//
// WIDTH octaves up from 100 Hz are cut into BELLS bands. In rounds each
// band is where it was; at each change, RATE times a second, the method
// swaps bands in adjacent pairs, except at the places its notation keeps,
// and each band's content is transposed whole to the place its bell now
// stands in. The row returns to rounds at the end of a course.
//
//   Plain Hunt  pairs swapped, alternately from the first and the second
//               place: each bell hunts up to the back and down to the front
//   Plain Bob   plain hunting, with second's place made at each lead end
//               so the bells take turns, and many more rows come before
//               rounds return
//   Grandsire   third's place at the lead head, then hunting with the
//               treble and one more bell plain-hunting; on an even number
//               of bells the last one covers (stays at the back)
//
// A press of HOLD rings rounds again and starts the change clock over, so
// a clock into HOLD keeps the changes on its beat. BLEND mixes the rung
// spectrum with the input's.
#pragma once

#include "spectral.hpp"

namespace farrago {

struct Ringing : Spectral {
    enum { PLAIN_HUNT, PLAIN_BOB, GRANDSIRE, VARIANTS };
    static const int kMaxBells = 12;

    BinMover mover;
    int row[kMaxBells];         // row[place] = bell
    int placeOf[kMaxBells];     // placeOf[bell] = place
    int bells = 6, change = 0;
    float clock = 0.f, rateHz = 2.f, widthOct = 5.f, blend = 1.f;
    bool restart = false;

    const char* name() const override { return "Ringing"; }
    int variantCount() const override { return VARIANTS; }
    const char* variantName(int v) const override {
        static const char* names[VARIANTS] = {"Plain Hunt", "Plain Bob", "Grandsire"};
        return names[v];
    }
    const char* paramLabel(int i) const override {
        static const char* labels[4] = {"rate", "bells", "width", "blend"};
        return labels[i];
    }

    void prepareSpectral(float) override { mover.prepare(kMaxN / 2 + 1); }

    void rounds() {
        for (int i = 0; i < kMaxBells; i++) row[i] = placeOf[i] = i;
        change = 0;
        clock = 0.f;
    }

    void resetSpectral(Context&) override {
        rounds();
        restart = false;
    }

    void setVariant(int v) override {
        if (v != variant) rounds();
        variant = v;
    }

    void control(Context&, const Controls& c) override {
        rateHz = expmap(c.p[0], 0.25f, 16.f);
        int b = 3 + (int)std::lround(c.p[1] * (kMaxBells - 3));
        if (b != bells) {
            bells = b;
            rounds();
        }
        widthOct = 1.f + 7.f * c.p[2];
        blend = c.p[3];
        if (c.press) restart = true;
    }

    // The places change number `ch` keeps, as a bit mask (bit 0 = first's
    // place). No bit set is "x": every pair swaps.
    uint32_t places(int ch) const {
        int nb = bells;
        uint32_t first = 1u, last = 1u << (nb - 1);
        bool odd = nb & 1;
        int lead = 2 * nb;
        if (variant == GRANDSIRE) {
            // on an even number the last bell covers: ring the rest as odd
            int w = odd ? nb : nb - 1;
            uint32_t cover = odd ? 0u : last;
            uint32_t wl = 1u << (w - 1);
            int l = 2 * w;
            int i = ch % l;
            if (i == 0) return (1u << 2) | cover;   // 3
            return ((i & 1) ? first : wl) | cover;  // 1, then w, 1, w ...
        }
        int i = ch % lead;
        // plain hunting: x / 1n on even numbers, n / 1 on odd
        uint32_t a = odd ? last : 0u, b = odd ? first : (first | last);
        uint32_t p = (i & 1) ? b : a;
        if (variant == PLAIN_BOB && i == lead - 1) p = odd ? (first | 2u | last) : (first | 2u); // 12 or 12n
        return p;
    }

    void ring() {
        uint32_t keep = places(change++);
        int i = 0;
        while (i < bells) {
            if ((keep >> i) & 1u || i + 1 >= bells) { i++; continue; }
            if ((keep >> (i + 1)) & 1u) { i++; continue; }
            std::swap(row[i], row[i + 1]);
            i += 2;
        }
        for (int p = 0; p < bells; p++) placeOf[row[p]] = p;
    }

    void frame(Context& ctx, Frame& fr) override {
        int bins = fr.bins;
        if (restart) {
            rounds();
            restart = false;
        }
        clock += rateHz * fr.hop / ctx.sr;
        while (clock >= 1.f) {
            clock -= 1.f;
            ring();
        }

        fr.passThrough();
        float lo = 100.f;
        float hi = std::min(lo * std::pow(2.f, widthOct), 0.45f * ctx.sr);
        float bandOct = std::log2(hi / lo) / bells;
        int a = std::max(1, (int)(lo / fr.binHz));
        int b = std::min(bins - 2, (int)(hi / fr.binHz));
        if (b - a < bells) return;
        mover.begin(fr, a, b);
        const float* m[3] = {fr.mag[0], fr.mag[1], fr.mag[2]};
        for (int k = a; k <= b; k++) {
            float hz = k * fr.binHz;
            int bell = std::min(bells - 1, std::max(0, (int)(std::log2(hz / lo) / bandOct)));
            float ratio = std::pow(2.f, (placeOf[bell] - bell) * bandOct);
            int d = (int)std::lround(k * ratio);
            mover.add(fr, m, k, d, fr.fr[2][k] * ratio, placeOf[bell] == bell);
        }
        mover.end(fr, a, b);
        if (blend >= 1.f) return;
        // BLEND: the rung spectrum against the input's, by power
        for (int k = a; k <= b; k++) {
            for (int c = 0; c < 2; c++) {
                float r = fr.oMag[c][k], in = fr.mag[c][k];
                fr.oMag[c][k] = std::sqrt(blend * r * r + (1.f - blend) * in * in);
            }
            if (blend < 0.5f) {
                fr.oFr[0][k] = fr.fr[0][k];
                fr.oFr[1][k] = fr.fr[1][k];
                fr.oPh[0][k] = fr.ph[0][k];
                fr.oPh[1][k] = fr.ph[1][k];
                fr.own[k] = 1;
            }
        }
    }
};

} // namespace farrago
