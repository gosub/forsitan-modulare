// pellicula_link.hpp - what pellicula hands a libella expander on its right.
//
// Written by pellicula into libella's leftExpander every frame, so libella
// reads it one frame late, as Rack delivers every expander message.
#pragma once

#include <cstdint>

namespace pellicula_link {

static const int kVoices = 8;

struct Frame {
    float    out[kVoices]  = {};   // each voice after its level, as at its jack (V)
    float    env[kVoices]  = {};   // the decay envelope, 1 at a hit, 0 when silent
    bool     active[kVoices] = {}; // the voice is playing
    uint32_t hits[kVoices] = {};   // counts every hit that starts the voice
};

}  // namespace pellicula_link
