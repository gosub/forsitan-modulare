// farrago - the engine list, in ENGINE knob order.
#pragma once

#include "wavesets.hpp"
#include "reform.hpp"
#include "fractal.hpp"
#include "splinter.hpp"
#include "hover.hpp"
#include "header.hpp"
#include "accumulate.hpp"
#include "arpeggiate.hpp"
#include "fold.hpp"
#include "sieve.hpp"
#include "blur.hpp"
#include "waver.hpp"
#include "ringing.hpp"

namespace farrago {

static const int kEngineCount = 13;

inline void makeEngines(Engine** e) {
    e[0] = new Wavesets;
    e[1] = new Reform;
    e[2] = new Fractal;
    e[3] = new Splinter;
    e[4] = new Hover;
    e[5] = new Header;
    e[6] = new Accumulate;
    e[7] = new Arpeggiate;
    e[8] = new Fold;
    e[9] = new Sieve;
    e[10] = new Blur;
    e[11] = new Waver;
    e[12] = new Ringing;
}

} // namespace farrago
