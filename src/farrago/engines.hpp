// farrago - the engine list, in ENGINE knob order.
#pragma once

#include "wavesets.hpp"
#include "reform.hpp"
#include "fractal.hpp"
#include "header.hpp"
#include "accumulate.hpp"
#include "fold.hpp"

namespace farrago {

static const int kEngineCount = 6;

inline void makeEngines(Engine** e) {
    e[0] = new Wavesets;
    e[1] = new Reform;
    e[2] = new Fractal;
    e[3] = new Header;
    e[4] = new Accumulate;
    e[5] = new Fold;
}

} // namespace farrago
