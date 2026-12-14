// locus - the engine list, in family order. The order is the ENGINE knob's
// and is saved in patches by index: append new engines within the list only
// before the first release, and at the end after it.
#pragma once

#include "engine.hpp"
#include "rain.hpp"
#include "water.hpp"
#include "wind.hpp"
#include "fire.hpp"
#include "chorus.hpp"

namespace locus {

static const int kEngineCount = 5;

inline void makeEngines(Engine** e) {
    e[0] = new Rain;
    e[1] = new Water;
    e[2] = new Wind;
    e[3] = new Fire;
    e[4] = new Chorus;
}

} // namespace locus
