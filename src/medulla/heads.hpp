// heads.hpp - medulla's two playheads, one per component (H, P).
//
// A head is a position in samples of the buffer, a double. Each sample it
// moves by its signed rate (direction / stretch); the region (the loop, or
// the slot chosen) keeps it in bounds in one of three ways, the PLAY switch:
//
//   Loop       each head wraps on its own, in either direction
//   One-shot   a head stops at the end it runs into, and starts again only
//              from the region's start, on a trigger
//   Ping-pong  a head turns round at either end
//
// Freeze holds a head where it is. Scrub replaces motion: the head is placed
// at a fraction of the region each sample, and its direction is the way that
// fraction moved.

#pragma once

#include <algorithm>
#include <cmath>

namespace medulla {

enum Play { PLAY_LOOP = 0, PLAY_ONESHOT, PLAY_PINGPONG };
enum Comp { COMP_H = 0, COMP_P, COMP_COUNT };

struct HeadInput {
    double rate[COMP_COUNT] = { 1., 1. };   // signed samples per sample
    bool freeze[COMP_COUNT] = { false, false };
    bool scrub = false;
    double scrubFrac[COMP_COUNT] = { 0., 0. };   // 0..1 of the loop
    bool reset = false;      // back to the region's start (a trigger)
    int play = PLAY_LOOP;
};

struct Transport {
    double pos[COMP_COUNT] = { 0., 0. };
    bool ended[COMP_COUNT] = { false, false };
    bool eoc[COMP_COUNT] = { false, false };    // this sample
    int dir[COMP_COUNT] = { 1, 1 };                 // the way each head last moved
    int bounce[COMP_COUNT] = { 1, 1 };              // ping-pong: -1 on the way back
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
        setRegion(a * (double)length, b * (double)length, minLoop);
    }

    // The region in samples, [a, b), widened to minLoop samples.
    void setRegion(double a, double b, long minLoop) {
        if (length <= 0) { s = e = 0.; return; }
        double L = (double)length;
        double ns = std::min(L, std::max(0., a)), ne = std::min(L, std::max(0., b));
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
        scrubbing = in.scrub;

        for (int k = 0; k < COMP_COUNT; ++k) {
            if (in.reset) {
                bounce[k] = 1;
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
            if (in.play != PLAY_PINGPONG) bounce[k] = 1;
            if (in.play != PLAY_ONESHOT) ended[k] = false;
            double r = in.rate[k] * bounce[k];
            if (r != 0.) dir[k] = r > 0. ? 1 : -1;
            // a region that moved under a head brings it back in, silently
            if (pos[k] < s || pos[k] >= e) {
                if (in.play == PLAY_LOOP)
                    pos[k] = s + std::fmod(std::fmod(pos[k] - s, len) + len, len);
                else
                    pos[k] = std::min(e - 1e-3, std::max(s, pos[k]));
            }
            if (in.freeze[k]) continue;

            double np = pos[k] + r;
            if (in.play == PLAY_ONESHOT) {
                if (ended[k]) continue;   // waits for a trigger
                if (np >= e) { np = e; ended[k] = true; eoc[k] = true; }
                else if (np < s) { np = s; ended[k] = true; eoc[k] = true; }
            }
            else if (in.play == PLAY_PINGPONG) {
                // turn round at an end, reflected so no sample is lost
                if (np >= e) {
                    np = std::max(s, e - (np - e) - 1e-3);
                    bounce[k] = -bounce[k];
                    dir[k] = -dir[k];
                    eoc[k] = true;
                }
                else if (np < s) {
                    np = std::min(e - 1e-3, s + (s - np));
                    bounce[k] = -bounce[k];
                    dir[k] = -dir[k];
                    eoc[k] = true;
                }
            }
            else {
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
            }
            pos[k] = np;
        }
    }
};

} // namespace medulla
