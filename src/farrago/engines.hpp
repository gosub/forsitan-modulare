// farrago - the engine list, in ENGINE knob order.
#pragma once

#include "wavesets.hpp"
#include "header.hpp"
#include "accumulate.hpp"
#include "fold.hpp"

namespace farrago {

static const int kEngineCount = 4;

inline void makeEngines(Engine** e) {
    e[0] = new Wavesets;
    e[1] = new Header;
    e[2] = new Accumulate;
    e[3] = new Fold;
}

} // namespace farrago
