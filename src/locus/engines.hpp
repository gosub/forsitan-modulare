// locus - the engine list, in family order. The order is the ENGINE knob's
// and is saved in patches by index: append new engines within the list only
// before the first release, and at the end after it.
#pragma once

#include "engine.hpp"
#include "rain.hpp"
#include "water.hpp"
#include "surf.hpp"
#include "wind.hpp"
#include "foliage.hpp"
#include "fire.hpp"
#include "thunder.hpp"
#include "creak.hpp"
#include "birds.hpp"
#include "insects.hpp"
#include "buzz.hpp"
#include "frogs.hpp"
#include "traffic.hpp"
#include "train.hpp"
#include "aircraft.hpp"
#include "footsteps.hpp"
#include "motor.hpp"
#include "machinery.hpp"
#include "fan.hpp"
#include "electric.hpp"

namespace locus {

static const int kEngineCount = 20;

inline void makeEngines(Engine** e) {
    e[0] = new Rain;
    e[1] = new Water;
    e[2] = new Surf;
    e[3] = new Wind;
    e[4] = new Foliage;
    e[5] = new Fire;
    e[6] = new Thunder;
    e[7] = new Creak;
    e[8] = new Birds;
    e[9] = new Insects;
    e[10] = new Buzz;
    e[11] = new Frogs;
    e[12] = new Traffic;
    e[13] = new Train;
    e[14] = new Aircraft;
    e[15] = new Footsteps;
    e[16] = new Motor;
    e[17] = new Machinery;
    e[18] = new Fan;
    e[19] = new Electric;
}

} // namespace locus
