// heads.hpp - medulla's three playheads, one per component (H, P, R).
//
// A head is a position in samples of the buffer, a double. Each sample it
// moves by its signed rate (direction / stretch); the loop region keeps it
// in bounds three ways (doc/design/medulla.md 7.3 and 7.10):
//
//   Independent  each head wraps on its own, in either direction
//   Sync to H    as Independent, and when H wraps, P and R jump to the
//                start of their own direction
//   One-shot     a head stops at the end it runs into, and moves again only
//                if its direction turns away from it or on RESET
//
// Freeze holds a head where it is. Scrub replaces motion: the head is placed
// at a fraction of the loop each sample, and its direction is the way that
// fraction moved.

#pragma once

#include <algorithm>
#include <cmath>

namespace medulla {

enum LoopMode { LOOP_INDEPENDENT = 0, LOOP_SYNC_H, LOOP_ONESHOT };
enum Comp { COMP_H = 0, COMP_P, COMP_R, COMP_COUNT };

struct HeadInput {
    double rate[COMP_COUNT] = { 1., 1., 1. };   // signed samples per sample
    bool freeze[COMP_COUNT] = { false, false, false };
    bool scrub = false;
    double scrubFrac[COMP_COUNT] = { 0., 0., 0. };   // 0..1 of the loop
    bool reset = false;
    int loopMode = LOOP_INDEPENDENT;
};

struct Transport {
    double pos[COMP_COUNT] = { 0., 0., 0. };
    bool ended[COMP_COUNT] = { false, false, false };
    bool eoc[COMP_COUNT] = { false, false, false };    // this sample
    int dir[COMP_COUNT] = { 1, 1, 1 };                 // the way each head last moved
    bool scrubbing = false;
    long length = 0;
    double s = 0., e = 0.;   // the loop, [s, e)

    // A new buffer: heads keep their place as a fraction of the loop.
    void setLength(long len, double loopA, double loopB, long minLoop) {
        double f[COMP_COUNT];
        for (int k = 0; k < COMP_COUNT; ++k) f[k] = frac(k);
        bool first = length <= 0;
        length = len;
        setLoop(loopA, loopB, minLoop);
        for (int k = 0; k < COMP_COUNT; ++k) {
            pos[k] = first ? s : s + f[k] * (e - s);
            ended[k] = false;
        }
    }

    // The loop from two fractions of the buffer, swapped if reversed and
    // widened to minLoop samples.
    void setLoop(double a, double b, long minLoop) {
        if (length <= 0) { s = e = 0.; return; }
        a = std::min(1., std::max(0., a));
        b = std::min(1., std::max(0., b));
        if (a > b) std::swap(a, b);
        double L = (double)length;
        double ns = a * L, ne = b * L;
        double m = std::min((double)minLoop, L);
        if (ne - ns < m) {
            ne = std::min(L, ns + m);
            ns = std::max(0., ne - m);
        }
        s = ns;
        e = ne;
    }

    double loopLength() const { return e - s; }

    // where head k is, 0..1 of the loop
    double frac(int k) const {
        double len = e - s;
        if (len <= 0.) return 0.;
        return std::min(1., std::max(0., (pos[k] - s) / len));
    }

    // the start of a head's direction
    double startOf(int d) const { return d >= 0 ? s : std::max(s, e - 1e-3); }

    void step(const HeadInput& in) {
        for (int k = 0; k < COMP_COUNT; ++k) eoc[k] = false;
        if (length <= 0 || e <= s) return;
        double len = e - s;
        bool wrappedH = false;
        scrubbing = in.scrub;

        for (int k = 0; k < COMP_COUNT; ++k) {
            if (in.reset) {
                dir[k] = in.rate[k] < 0. ? -1 : 1;
                pos[k] = startOf(dir[k]);
                ended[k] = false;
                continue;
            }
            if (in.scrub) {
                if (in.freeze[k]) continue;
                double f = std::min(1., std::max(0., in.scrubFrac[k]));
                double np = s + f * len;
                if (np >= e) np = e - 1e-3;
                if (np != pos[k]) dir[k] = np > pos[k] ? 1 : -1;
                pos[k] = np;
                ended[k] = false;
                continue;
            }
            double r = in.rate[k];
            if (r != 0.) dir[k] = r > 0. ? 1 : -1;
            // a loop that moved under a head brings it back in, silently
            if (pos[k] < s || pos[k] >= e) {
                if (in.loopMode == LOOP_ONESHOT)
                    pos[k] = std::min(e, std::max(s, pos[k]));
                else
                    pos[k] = s + std::fmod(std::fmod(pos[k] - s, len) + len, len);
            }
            if (in.freeze[k]) continue;

            if (in.loopMode == LOOP_ONESHOT) {
                if (ended[k]) {
                    // stopped at an end: wait unless the direction turns away
                    bool atEnd = pos[k] >= e - 1e-9;
                    if ((atEnd && r > 0.) || (!atEnd && r < 0.) || r == 0.) continue;
                    ended[k] = false;
                }
                double np = pos[k] + r;
                if (np >= e) { np = e; ended[k] = true; eoc[k] = true; }
                else if (np < s) { np = s; ended[k] = true; eoc[k] = true; }
                pos[k] = np;
            }
            else {
                double np = pos[k] + r;
                if (np >= e) {
                    np -= len;
                    if (np >= e || np < s) np = s;
                    eoc[k] = true;
                }
                else if (np < s) {
                    np += len;
                    if (np >= e || np < s) np = startOf(-1);
                    eoc[k] = true;
                }
                pos[k] = np;
                if (k == COMP_H && eoc[k]) wrappedH = true;
            }
        }

        if (wrappedH && in.loopMode == LOOP_SYNC_H && !in.scrub && !in.reset) {
            for (int k = COMP_P; k < COMP_COUNT; ++k) {
                if (in.freeze[k]) continue;
                pos[k] = startOf(dir[k]);
                eoc[k] = true;
            }
        }
    }
};

} // namespace medulla
