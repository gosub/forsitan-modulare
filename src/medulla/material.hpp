// material.hpp - what medulla plays: the two components of one analysis and
// the hits found in it, as read-only views. The module owns the arrays (in
// its Analysis) and swaps whole materials between samples; nothing here
// allocates or frees.

#pragma once

#include "heads.hpp"   // COMP_*
#include "pv.hpp"      // Source

namespace medulla {

struct Material {
    int channels = 0;
    long length = 0;
    const float* comp[COMP_COUNT][2] = { { nullptr, nullptr }, { nullptr, nullptr } };
    // hits, ascending (onsets.hpp): where each attack starts and how long
    // the hit lasts, in samples; none when the buffer has no attacks
    const long* onset = nullptr;
    const long* hitLen = nullptr;
    const double* target = nullptr;   // where each attack plays (QUANT); null = the attack itself
    long nHits = 0;

    Source source(int k) const {
        Source s;
        s.channels = channels;
        s.length = length;
        s.ch[0] = comp[k][0];
        s.ch[1] = comp[k][1] ? comp[k][1] : comp[k][0];
        return s;
    }
};

} // namespace medulla
