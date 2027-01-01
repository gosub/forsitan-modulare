# libella audition

Rebuild and install before a session, then restart Rack. Then open an item:

```
make && HOME=/home/gg/dl/audio/rackhome/ make install
python3 tools/audition/audition.py libella 1.1
python3 tools/audition/audition.py libella --list
```

---

## 0. The bench

libella sits right of a pellicula playing the `kit` source from
`config.json`: a kit whose first eight samples are eight different drums.
A sequencer hits the eight voices in turn, one a beat, two beats a second,
so the kit walks from voice 1 to voice 8 and starts over. Only libella's
L and R go to the speakers.

Anything that can be measured is not here: `./test/smoke_libella` checks
the pan levels, the latch, when EOC fires and the envelope. The items
below are what needs an ear and an eye.

```python
pl = vcv.source("kit")
lb = vcv.module("libella", beside=pl)
out = vcv.module("Audio 2")
lb["l", "r"] >> out["output 1", "output 2"]

seq = vcv.module("SEQ3", tempo=1, run=1, steps=8)
walk = vcv.module("Merge")
seq["step 1", "step 2", "step 3", "step 4", "step 5", "step 6", "step 7",
    "step 8"] >> walk["channel 1", "channel 2", "channel 3", "channel 4",
                      "channel 5", "channel 6", "channel 7", "channel 8"]
walk["polyphonic"] >> pl["trig poly"]
```

---

## 1. Spread

- [x] 1.1. Defaults: the eight drums walk from left of centre to right of
      centre, one a beat, then start again on the left.
- [x] 1.2. All eight in the middle, the same as pellicula's own mix.
      `lb.set(spread=0)`
- [x] 1.3. The walk now runs from the left ear all the way to the right.
      `lb.set(spread=1)`
- [x] 1.4. Turn **spread** slowly from 0 to full and back while it plays.
      Each drum lands at the width of the moment it is hit; a drum already
      ringing stays where it started.

## 2. Pan

A random voltage, changing eight times a second, on **pan**.

```python
rnd = vcv.module("Random", internal_trigger_rate=3)   # 8 Hz, -5..+5 V
rnd["stepped"] >> lb["pan"]
lb.set(spread=1)
```

- [x] 2.1. Every hit lands somewhere new, left, right or between, and no
      drum moves while it rings.
- [x] 2.2. Everything back in the middle: **spread** at 0 silences the
      random as well.
      `lb.set(spread=0)`

## 3. End and envelope

The scope shows **env** on top and **eoc** below, one trace per voice.

```python
scope = vcv.module("Scope", time=-1)
lb["env", "eoc"] >> scope["ch 1", "ch 2"]
```

- [x] 3.1. On top, each hit jumps up and falls away as its drum fades; long
      drums hold up for as long as the sample plays. Below, a short tick
      where each drum ends.
- [x] 3.2. Shorten voice 1's decay. Its sound is clipped short, and its
      tick moves forward to where the sound now stops.
      ```python
      short = vcv.module("8vert", row_1_gain=-0.7)   # decay 1 -> 0.3
      short["row 1"] >> pl["decay poly"]   # mono: voice 1 only
      ```
- [x] 3.3. **EOC output behaviour** set to **Gate**: the ticks become
      blocks, each as long as its drum sounds.
      `lb.menu(eocGate=True)`
- [x] 3.4. **eoc** fed back into pellicula in place of the sequencer:
      silence. Press pellicula's trigger button 1. That drum repeats back
      to back, each repeat starting the moment the last one ends. Press
      button 5: a second loop runs beside the first, at its own length.
      `lb["eoc"] >> pl["trig poly"]`

## 4. The link

- [x] 4.1. Drag libella one step right, leaving a gap. It falls silent and
      its lights go dark. Push it back against pellicula: it plays again.
- [x] 4.2. The lights on **L** and **R** glow with each side's level, and
      lean with the walk at full spread.
      `lb.set(spread=1)`
