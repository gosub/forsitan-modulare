// heads.hpp - medulla's playhead in FREE: one for both components (H, P),
// so they always play the same moment.
//
// The head is a position in samples of the buffer, a double. Each sample it
// moves by its signed rate (direction / stretch); the region (the loop, or
// the slots chosen) keeps it in bounds in one of three ways, the PLAY switch:
//
//   Loop       it wraps, in either direction
//   One-shot   it stops at the end it runs into, and starts again only from
//              the region's start, on a trigger
//   Ping-pong  it turns round at either end
//
// Freeze holds it where it is. Scrub replaces motion: the head is placed at
// a fraction of the region each sample, and its direction is the way that
// fraction moved.

#pragma once

#include <algorithm>
#include <cmath>

namespace medulla {

enum Play { PLAY_LOOP = 0, PLAY_ONESHOT, PLAY_PINGPONG };
enum Comp { COMP_H = 0, COMP_P, COMP_COUNT };

struct HeadInput {
    double rate = 1.;        // signed samples per sample
    bool freeze = false;
    bool scrub = false;
    double scrubFrac = 0.;   // 0..1 of the region
    bool reset = false;      // back to the region's start (a trigger)
    int play = PLAY_LOOP;
};

struct Transport {
    double pos = 0.;
    bool ended = false;
    bool eoc = false;        // this sample
    int dir = 1;             // the way the head last moved
    int bounce = 1;          // ping-pong: -1 on the way back
    bool scrubbing = false;
    long length = 0;
    double s = 0., e = 0.;   // the region, [s, e)

    // A new buffer: the head keeps its place as a fraction of the region.
    void setLength(long len, double a, double b, long minLoop) {
        double f = frac();
        bool first = length <= 0;
        length = len;
        setRegion(a * (double)len, b * (double)len, minLoop);
        pos = first ? s : s + f * (e - s);
        ended = false;
    }

    // The region in samples, [a, b), widened to minLoop samples.
    void setRegion(double a, double b, long minLoop) {
        if (length <= 0) { s = e = 0.; return; }
        double L = (double)length;
        if (a > b) std::swap(a, b);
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

    // where the head is, 0..1 of the region
    double frac() const {
        double len = e - s;
        if (len <= 0.) return 0.;
        return std::min(1., std::max(0., (pos - s) / len));
    }

    // the start of a direction
    double startOf(int d) const { return d >= 0 ? s : std::max(s, e - 1e-3); }

    void step(const HeadInput& in) {
        eoc = false;
        if (length <= 0 || e <= s) return;
        double len = e - s;
        scrubbing = in.scrub;

        if (in.reset) {
            bounce = 1;
            dir = in.rate < 0. ? -1 : 1;
            pos = startOf(dir);
            ended = false;
            return;
        }
        if (in.scrub) {
            if (in.freeze) return;
            double f = std::min(1., std::max(0., in.scrubFrac));
            double np = s + f * len;
            if (np >= e) np = e - 1e-3;
            if (np != pos) dir = np > pos ? 1 : -1;
            pos = np;
            ended = false;
            return;
        }
        if (in.play != PLAY_PINGPONG) bounce = 1;
        if (in.play != PLAY_ONESHOT) ended = false;
        double r = in.rate * bounce;
        if (r != 0.) dir = r > 0. ? 1 : -1;
        // a region that moved under the head brings it back in, silently
        if (pos < s || pos >= e) {
            if (in.play == PLAY_LOOP)
                pos = s + std::fmod(std::fmod(pos - s, len) + len, len);
            else
                pos = std::min(e - 1e-3, std::max(s, pos));
        }
        if (in.freeze) return;

        double np = pos + r;
        if (in.play == PLAY_ONESHOT) {
            if (ended) return;   // waits for a trigger
            if (np >= e) { np = e; ended = true; eoc = true; }
            else if (np < s) { np = s; ended = true; eoc = true; }
        }
        else if (in.play == PLAY_PINGPONG) {
            // turn round at an end, reflected so no sample is lost
            if (np >= e) {
                np = std::max(s, e - (np - e) - 1e-3);
                bounce = -bounce;
                dir = -dir;
                eoc = true;
            }
            else if (np < s) {
                np = std::min(e - 1e-3, s + (s - np));
                bounce = -bounce;
                dir = -dir;
                eoc = true;
            }
        }
        else {
            if (np >= e) {
                np -= len;
                if (np >= e || np < s) np = s;
                eoc = true;
            }
            else if (np < s) {
                np += len;
                if (np >= e || np < s) np = startOf(-1);
                eoc = true;
            }
        }
        pos = np;
    }
};

} // namespace medulla
