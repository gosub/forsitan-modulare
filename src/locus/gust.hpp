// locus - the wind crossing the field. The speed the wind has at its upwind
// edge is written into a line, and every place reads it as late as the air
// takes to get there, so a gust is heard to arrive on one side, pass and
// leave on the other.
#pragma once

#include "dsp.hpp"

namespace locus {

struct GustLine {
    enum { N = 4096 };              // over 10 s, at some 375 values a second
    float v[N];
    int w = 0, every = 4, count = 0;
    float rate = 375.f;
    float dir = 1.f;                // 1: from left to right

    void reset(float sr, float d) {
        every = std::max(1, (int)std::lround(sr / kBlock / 375.f));
        rate = sr / kBlock / every;
        w = count = 0;
        dir = d;
    }
    void fill(float x) { for (float& y : v) y = x; }
    // once a block: the speed at the upwind edge
    void push(float x) {
        if (++count < every) return;
        count = 0;
        w = (w + 1) & (N - 1);
        v[w] = x;
    }
    float read(float seconds) const {
        float p = clampf(seconds * rate + 1.f - (float)count / every, 0.f, (float)(N - 3));
        int i = (int)p;
        float f = p - i;
        float a = v[(w - i) & (N - 1)], b = v[(w - i - 1) & (N - 1)];
        return a + (b - a) * f;
    }
    // how late a place hears it, 0..1 of the crossing; az -1 left .. 1 right
    float along(float az) const { return 0.5f + 0.5f * dir * clampf(az, -1.f, 1.f); }
    // the seconds a wind of this strength (0..1) takes to cross the field:
    // 25 m, at 5 to 20 m/s
    static float crossing(float strength) { return 25.f / expmap(strength, 5.f, 20.f); }
};

} // namespace locus
