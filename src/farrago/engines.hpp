// farrago - the engine list, in ENGINE knob order.
#pragma once

#include "wavesets.hpp"
#include "reform.hpp"
#include "fractal.hpp"
#include "splinter.hpp"
#include "hover.hpp"
#include "header.hpp"
#include "bubbler.hpp"
#include "plane.hpp"
#include "accumulate.hpp"
#include "arpeggiate.hpp"
#include "dejavu.hpp"
#include "imprint.hpp"
#include "fold.hpp"
#include "sieve.hpp"
#include "blur.hpp"
#include "waver.hpp"
#include "ringing.hpp"

namespace farrago {

static const int kEngineCount = 17;

inline void makeEngines(Engine** e) {
    e[0] = new Wavesets;
    e[1] = new Reform;
    e[2] = new Fractal;
    e[3] = new Splinter;
    e[4] = new Hover;
    e[5] = new Header;
    e[6] = new Bubbler;
    e[7] = new Plane;
    e[8] = new Accumulate;
    e[9] = new Arpeggiate;
    e[10] = new DejaVu;
    e[11] = new Imprint;
    e[12] = new Fold;
    e[13] = new Sieve;
    e[14] = new Blur;
    e[15] = new Waver;
    e[16] = new Ringing;
}

} // namespace farrago
