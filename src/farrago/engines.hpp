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
#include "selffm.hpp"
#include "loophunter.hpp"
#include "packets.hpp"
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

static const int kEngineCount = 20;

inline void makeEngines(Engine** e) {
    e[0] = new Wavesets;
    e[1] = new Reform;
    e[2] = new Fractal;
    e[3] = new Splinter;
    e[4] = new Hover;
    e[5] = new Header;
    e[6] = new Bubbler;
    e[7] = new Plane;
    e[8] = new SelfFm;
    e[9] = new LoopHunter;
    e[10] = new Packets;
    e[11] = new Accumulate;
    e[12] = new Arpeggiate;
    e[13] = new DejaVu;
    e[14] = new Imprint;
    e[15] = new Fold;
    e[16] = new Sieve;
    e[17] = new Blur;
    e[18] = new Waver;
    e[19] = new Ringing;
}

} // namespace farrago
