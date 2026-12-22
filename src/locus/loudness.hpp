// locus - loudness: each engine and variant, in dB, on top of its trim().
//
// trim() brings an engine to about 0.5 V RMS at its default knobs, and RMS
// counts lows the ear hardly hears: a fan or a fireplace came out 20 dB
// quieter than a cricket to a listener. These gains take back half of the
// distance of the A-weighted level at the defaults from -10 dBV, so a
// fireplace is still quieter than a cricket, but not lost under it. A boost
// stops where the peaks reach 7.5 V at the defaults or 14 V, before the
// limiter, with every knob up. `locus_probe loudness` prints the levels.
//
// Scenes reads trim() alone, so the balance of its layers is not touched.
#pragma once

#include <cmath>
#include <cstring>

namespace locus {

struct LoudnessRow {
    const char* engine;
    float db[12];
};

inline float loudnessGain(const char* engine, int variant) {
    static const LoudnessRow rows[] = {
        {"Rain", {0.f, 0.f, 0.f, 1.5f, 0.f, 0.f}},
        {"Water", {-3.f, 1.5f, 0.f, 2.f}},
        {"Surf", {-0.5f, -1.f, 0.f}},
        {"Wind", {-1.f, -1.5f, -0.5f, 4.5f}},
        {"Foliage", {-2.f, -1.f, -1.5f}},
        {"Fire", {5.5f, 4.f, 8.f}},
        {"Thunder", {0.f}},
        {"Birds", {-2.f, -2.5f, -2.5f, -1.f, -1.5f, -3.f, 1.5f, -1.f, -2.5f, 0.f, 0.5f, -2.f}},
        {"Insects", {-2.f, -3.f, -2.f, -2.5f}},
        {"Buzz", {-3.f, -3.5f, -0.5f, -2.f}},
        {"Frogs", {-1.5f, -2.f, -2.5f, 0.f, -2.f, -2.f, -2.f, 1.5f, -3.f}},
        {"Traffic", {0.f, 1.f, 0.f}},
        {"Train", {1.f, 0.f, 2.f}},
        {"Aircraft", {0.5f, 1.f, 3.5f}},
        {"Footsteps", {0.f, -0.5f, 0.f, 0.f, -1.5f, 0.f, 0.f, -2.f}},
        {"Motor", {3.5f, 3.5f, 7.f, 4.f}},
        {"Machinery", {0.f, 0.f, 2.5f, -1.5f, 0.f}},
        {"Fan", {9.5f, 4.5f, 5.5f, 0.f}},
        {"Electric", {-0.5f, -0.5f, -1.5f, 0.f}},
        {"Scenes", {0.5f, -1.f, 0.f, -1.f, -1.f, 0.f, -2.f}},
    };
    for (const LoudnessRow& r : rows)
        if (!std::strcmp(r.engine, engine))
            return variant >= 0 && variant < 12 ? std::pow(10.f, r.db[variant] / 20.f) : 1.f;
    return 1.f;
}

} // namespace locus
