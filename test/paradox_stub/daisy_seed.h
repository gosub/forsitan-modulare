// Just enough of libDaisy for the Paradox firmware's DSP file to compile on a
// desktop, for adest_probe: the SDRAM section attribute and the audio
// callback's buffer types.
#pragma once
#include <cstddef>
#define DSY_SDRAM_BSS
namespace daisy {
struct AudioHandle {
    typedef const float* const* InputBuffer;
    typedef float** OutputBuffer;
};
}  // namespace daisy
