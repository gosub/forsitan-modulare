// farrago - the engine list, in ENGINE knob order.
#pragma once

#include "wavesets.hpp"
#include "header.hpp"

namespace farrago {

static const int kEngineCount = 2;

inline void makeEngines(Engine** e) {
    e[0] = new Wavesets;
    e[1] = new Header;
}

} // namespace farrago
