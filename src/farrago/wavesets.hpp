// farrago - Wavesets: the signal cut at its zero crossings and the pieces
// repeated, left out, reversed or swapped.
//
// After Trevor Wishart's waveset distortion as CDP implements it offline
// (`distort repeat`, `omit`, `reverse`, `shuffle`; ideas.md SC1). A
// wavecycle is the stretch between two upward zero crossings; GROUP of them
// make a unit, and the variant decides what each unit becomes.
//
// The cutting and the fixed latency are in wavecycle.hpp. Repeat is the one
// variant that falls behind; when its repeats are done it jumps to the unit
// under t - L, so it plays a unit K times and skips what passed meanwhile.
#pragma once

#include "wavecycle.hpp"

namespace farrago {

struct Wavesets : UnitEngine {
    enum { REPEAT, OMIT, REVERSE, SHUFFLE, VARIANTS };

    float amount = 0.5f, randomness = 0.5f;

    const char* name() const override { return "Wavesets"; }
    int variantCount() const override { return VARIANTS; }
    const char* variantName(int v) const override {
        static const char* names[VARIANTS] = {"Repeat", "Omit", "Reverse", "Shuffle"};
        return names[v];
    }
    const char* paramLabel(int i) const override {
        static const char* amounts[VARIANTS] = {"repeats", "omit", "reverse", "swap"};
        switch (i) {
            case 0: return "group";
            case 1: return amounts[variant];
            case 2: return "random";
            default: return "min length";
        }
    }
    bool keepsTime() const override { return variant != REPEAT; }

    void control(Context& ctx, const Controls& c) override {
        int group = 1 + (int)(c.p[0] * c.p[0] * 15.f + 0.5f);
        int minLen = std::max(3, (int)(expmap(c.p[3], 0.00006f, 0.01f) * sr));
        setCut(ctx, group, minLen);
        amount = c.p[1];
        randomness = c.p[2];
        hold = c.hold;
    }

    void build(Context& ctx, Reader& r, const Cutter& c, int64_t j, bool& head, bool& tail) override {
        int64_t s = c.at(j).pos, b = c.at(j + 1).pos;
        int len = r.len;
        Rng& rng = *ctx.rng;
        switch (variant) {
            case REPEAT: {
                int most = 1 + (int)(amount * 7.f + 0.5f);
                int k = rng.uni() < randomness ? 1 + rng.below(most) : most;
                r.repeatsLeft = k - 1;
                copy(r, 0, s, len, false);
                break;
            }
            case OMIT:
                if (r.pattern.next(rng, amount, randomness)) {
                    for (int k = 0; k < r.nch; k++) std::fill(r.unit[k].begin(), r.unit[k].begin() + len, 0.f);
                    head = tail = false;
                } else {
                    copy(r, 0, s, len, false);
                }
                break;
            case REVERSE:
                if (r.pattern.next(rng, amount, randomness)) {
                    copy(r, 0, s, len, true);
                    std::swap(head, tail);
                } else {
                    copy(r, 0, s, len, false);
                }
                break;
            default: // SHUFFLE: this unit and the next change places
                if (j + 2 < c.count && r.pattern.next(rng, amount, randomness)) {
                    int64_t e = c.at(j + 2).pos;
                    int len2 = (int)(e - b);
                    copy(r, 0, b, len2, false);
                    copy(r, len2, s, len, false);
                    r.len = len + len2;
                    head = tail = c.at(j + 1).forced;
                    r.bi = j + 2;
                } else {
                    copy(r, 0, s, len, false);
                }
                break;
        }
    }
};

} // namespace farrago
