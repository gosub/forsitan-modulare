#!/usr/bin/env python3
"""Write venefica's factory presets.

    python3 tools/presets/gen_venefica_presets.py

Eight are after patches in the Patch Corner of Make Noise's Strega manual,
read from its diagrams to about the nearest clock hour and translated: the
shape of each patch (what the agitation generator moved, how far the knobs
sat) rather than a copy, since Strega's ranges are not published and
venefica's laws are its own. The patches' cables cannot live in a preset;
where one mattered, venefica's own normals stand in (the ritus for the
agitation generator, fluxus for the sub into time, mercurius and daemon for
the loop playing its source). Each says which patch it is after, and the
manual credits the authors. The other seven are venefica's own.

Values are stated in the units the panel shows (Hz, seconds) where a knob
has a law, and converted through the laws of src/venefica/venefica.hpp. A
preset states every control and both menu settings.
"""

import json
import math
import os

# param ids, from src/venefica.cpp
(SOL, LUNA, ESSENTIA, ESSENTIA_ATV, MERCURIUS, IGNIS, DAEMON, IGNIS_ATV, PRIMA,
 SOLVE, MORA, FLUXUS, SOLVE_ATV, CIRCULATIO, CIRCULATIO_ATV, SEPARATIO, SEPARATIO_ATV,
 TERRA, TERRA_ATV, CONIUNCTIO, HORA, FORMA, CHAOS, VIS, ORBIS, INVOCA) = range(26)
NPARAM = 26
SEMEL, LOOP = 0.0, 1.0


# the knob laws, as in venefica.hpp
def sol(hz):            # 20 Hz .. 10 kHz
    return math.log(hz / 20.0) / math.log(500.0)


def solve(seconds):     # 25 ms (CCW) .. 4 s (CW)
    return math.log2(seconds / 0.025) / math.log2(160.0)


def hora(seconds):      # 5 ms .. 30 s
    return math.log(seconds / 0.005) / math.log(6000.0)


def separatio(hz):      # 30 Hz .. 18 kHz
    return math.log(hz / 30.0) / math.log(600.0)


def terra(hz):          # 10 Hz .. 3 kHz
    return math.log(hz / 10.0) / math.log(300.0)


DEFAULTS = {
    SOL: sol(440), LUNA: 0.0, ESSENTIA: 0.2, ESSENTIA_ATV: 0.0, MERCURIUS: 0.0,
    IGNIS: 0.5, DAEMON: 0.0, IGNIS_ATV: 0.0, PRIMA: 0.5,
    SOLVE: 0.5, MORA: 0.0, FLUXUS: 0.0, SOLVE_ATV: 0.0,
    CIRCULATIO: 0.5, CIRCULATIO_ATV: 0.0, SEPARATIO: 0.75, SEPARATIO_ATV: 0.0,
    TERRA: 0.2, TERRA_ATV: 0.0, CONIUNCTIO: 0.7,
    HORA: 0.7, FORMA: 0.0, CHAOS: 0.0, VIS: 1.0, ORBIS: SEMEL, INVOCA: 0.0,
}

# (file name, what it is after or None, knobs, menu)
# Every preset moves on its own, with nothing patched: a steady tone poured
# into a delay comes back as the same steady tone, so each one has the ritus
# looping (or daemon, fluxus) plucking the tones or moving the filter, the
# time or the level. Strega runs its agitation generator from power-on,
# normalled to the filter, for the same reason.
#
# (file name, what it is after or None, knobs, menu)
PRESETS = [
    # after Strega's Patch Corner
    ("exordium", "Welcome (Alessandro Cortini)", {
        SOL: sol(156), ESSENTIA: 0.67, SOLVE: 0.67, IGNIS: 0.15, DAEMON: 0.39,
        CIRCULATIO: 0.1, CIRCULATIO_ATV: 0.9, SEPARATIO: separatio(120), SEPARATIO_ATV: 0.8,
        TERRA: terra(60), CONIUNCTIO: 0.67,
        ORBIS: LOOP, HORA: hora(6.0), FORMA: 0.0, CHAOS: 0.1,
    }, {}),
    ("unda", "Movement (Alessandro Cortini)", {
        SOL: sol(156), ESSENTIA: 0.72, ESSENTIA_ATV: 0.4, SOLVE: 0.61, IGNIS: 0.6, DAEMON: 0.3,
        CIRCULATIO: 0.61, SEPARATIO: separatio(90), SEPARATIO_ATV: 0.7, TERRA: 0.0, CONIUNCTIO: 0.72,
        ORBIS: LOOP, HORA: hora(2.5), FORMA: -1.0,
    }, {}),
    ("pulsus", "Rhythm (Alessandro Cortini)", {
        SOL: sol(40), ESSENTIA: 0.5, SOLVE: 0.28, IGNIS: 0.0, IGNIS_ATV: 0.8, DAEMON: 0.4,
        MERCURIUS: 0.3, FLUXUS: 0.4, CIRCULATIO: 0.3, SEPARATIO: 0.66, TERRA: terra(40),
        CONIUNCTIO: 0.6, ORBIS: LOOP, HORA: hora(0.25), FORMA: -1.0,
    }, {}),
    ("anima_mundi", "Breathing (Alessandro Cortini)", {
        SOL: sol(156), ESSENTIA: 0.39, SOLVE: 0.5, SOLVE_ATV: -0.05, IGNIS: 0.3, IGNIS_ATV: 0.5,
        CIRCULATIO: 0.5, SEPARATIO: 0.83, CONIUNCTIO: 0.7,
        ORBIS: LOOP, HORA: hora(5.0), FORMA: 0.3, CHAOS: 0.25,
    }, {}),
    ("crypta", "Echo-Verb (Pete)", {          # irregular notes into a dark tail
        SOL: sol(220), ESSENTIA: 0.3, SOLVE: 0.67, IGNIS: 0.0, IGNIS_ATV: 0.8,
        CIRCULATIO: 0.7, SEPARATIO: separatio(700), TERRA: terra(25), CONIUNCTIO: 0.65,
        ORBIS: LOOP, HORA: hora(1.0), FORMA: -1.0, CHAOS: 0.5,
    }, {}),
    ("lassa", "Wow and Flutter (Pete)", {      # plucked notes on tired tape
        SOL: sol(220), ESSENTIA: 0.25, IGNIS: 0.0, IGNIS_ATV: 0.8, SOLVE: 0.5,
        CIRCULATIO: 0.75, SEPARATIO: 0.7, TERRA: terra(55), FLUXUS: 0.15, CONIUNCTIO: 0.6,
        ORBIS: LOOP, HORA: hora(1.2), FORMA: -1.0, CHAOS: 0.3,
    }, {}),
    ("strepitus", "Noise patch (Walker)", {      # bursts of high tones into the crunch
        SOL: sol(6900), ESSENTIA: 0.8, IGNIS: 0.0, IGNIS_ATV: 0.9, DAEMON: 0.6, SOLVE: 0.17,
        MERCURIUS: 0.75, FLUXUS: 0.75,                # the user's: both up
        CIRCULATIO: 0.5, SEPARATIO: 0.9, CONIUNCTIO: 0.7,
        ORBIS: LOOP, HORA: hora(0.4), FORMA: -0.6, CHAOS: 0.5,
    }, {"filterDry": False}),     # the high tones heard bright
    ("spelunca", "Bat Cave (Jake)", {           # irregular chirps in a cave
        SOL: sol(3000), ESSENTIA: 0.55, ESSENTIA_ATV: 0.3, IGNIS: 0.0, IGNIS_ATV: 0.9, DAEMON: 0.3,
        FLUXUS: 0.3, SOLVE: 0.72, CIRCULATIO: 0.65, SEPARATIO: 0.6, TERRA: terra(80), CONIUNCTIO: 0.85,
        ORBIS: LOOP, HORA: hora(0.15), FORMA: -1.0, CHAOS: 0.7,
    }, {"filterDry": False}),     # the chirps heard bright
    # venefica's own
    ("vigilia", None, {            # an effect: light plucks of its own, and whatever is in prima
        IGNIS: 0.0, IGNIS_ATV: 0.5, PRIMA: 0.5, SOLVE: 0.45, CIRCULATIO: 0.45, SEPARATIO: 0.7,
        TERRA: terra(30), CONIUNCTIO: 0.5, ORBIS: LOOP, HORA: hora(1.5), FORMA: -1.0,
    }, {"inputReplaces": False, "ignisOnInput": False}),   # the plucks go on under a steady prima
    ("diluvium", None, {           # the avalanche as the voice, its clock drifting
        ESSENTIA: 0.5, IGNIS: 0.1, IGNIS_ATV: 0.8, SOLVE: solve(3.0), SOLVE_ATV: -0.08, CIRCULATIO: 0.75,
        SEPARATIO: 0.75, SEPARATIO_ATV: 0.3, TERRA: terra(30), CONIUNCTIO: 0.9,
        ORBIS: LOOP, HORA: hora(4.0), FORMA: 0.3, CHAOS: 0.5,
    }, {"chipTracking": False}),
    ("nox", None, {                # the same long times, the chip's filters tracking
        ESSENTIA: 0.3, IGNIS: 0.35, IGNIS_ATV: 0.5, SOLVE: solve(2.0), CIRCULATIO: 0.8,
        SEPARATIO: 0.6, CONIUNCTIO: 0.85, ORBIS: LOOP, HORA: hora(8.0), FORMA: 0.4,
    }, {"chipTracking": True}),
    ("campana", None, {            # the chip struck like a bell, and let ring out
        SOL: sol(330), ESSENTIA: 0.6, IGNIS: 0.0, IGNIS_ATV: 0.9, SOLVE: solve(0.03),
        CIRCULATIO: 0.6, SEPARATIO: 0.9, TERRA: terra(300), CONIUNCTIO: 0.8,
        ORBIS: LOOP, HORA: hora(1.6), FORMA: -1.0, CHAOS: 0.25,
    }, {}),
    ("silentium", None, {          # an endless cloud terra colours and cannot break
        IGNIS: 0.25, IGNIS_ATV: 0.3, SOLVE: 0.6, CIRCULATIO: 0.9, SEPARATIO: 0.55, SEPARATIO_ATV: 0.3,
        TERRA: terra(200), CONIUNCTIO: 0.9, ORBIS: LOOP, HORA: hora(10.0), FORMA: 0.0,
    }, {"absorbParallel": True}),
    ("somnium", None, {            # every breath different
        ESSENTIA: 0.35, ESSENTIA_ATV: 0.3, IGNIS: 0.4, SOLVE: 0.55, SOLVE_ATV: -0.08,
        CIRCULATIO: 0.65, SEPARATIO: 0.5, SEPARATIO_ATV: 0.4, CONIUNCTIO: 0.8,
        ORBIS: LOOP, HORA: hora(8.0), FORMA: 0.0, CHAOS: 0.6,
    }, {}),
    ("chorus_daemonum", None, {    # the loop playing its own source, breathing
        ESSENTIA: 0.5, MERCURIUS: 0.6, IGNIS: 0.35, IGNIS_ATV: 0.5, DAEMON: 0.7, SOLVE: 0.4,
        CIRCULATIO: 0.7, SEPARATIO: 0.7, SEPARATIO_ATV: 0.3, CONIUNCTIO: 0.7,
        ORBIS: LOOP, HORA: hora(4.0), FORMA: 0.0, CHAOS: 0.4,
    }, {}),
]


def build(knobs):
    values = dict(DEFAULTS)
    values.update(knobs)
    return [round(float(values[i]), 6) for i in range(NPARAM)]


def main():
    repo = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
    version = json.load(open(os.path.join(repo, "plugin.json")))["version"]
    out = os.path.join(repo, "presets", "venefica")
    os.makedirs(out, exist_ok=True)
    for f in os.listdir(out):
        if f.endswith(".vcvm"):
            os.remove(os.path.join(out, f))
    for n, (name, after, knobs, menu) in enumerate(PRESETS, start=1):
        data = {"absorbParallel": False, "chipTracking": False, "shortDelays": False,
                "inputReplaces": True, "filterDry": True, "ignisOnInput": True,
                "daemonGate": False}
        data.update(menu)
        preset = {
            "plugin": "forsitan",
            "model": "venefica",
            "version": version,
            "params": [{"value": v, "id": i} for i, v in enumerate(build(knobs))],
            "data": data,
        }
        path = os.path.join(out, f"{n:02d}_{name}.vcvm")
        with open(path, "w") as f:
            json.dump(preset, f, indent=2)
            f.write("\n")
        print(f"wrote {os.path.relpath(path, repo)}" + (f"  (after {after})" if after else ""))


if __name__ == "__main__":
    main()
