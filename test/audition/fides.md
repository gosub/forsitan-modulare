# fides audition

Rebuild and install before a session, then restart Rack. Then open an item:

```
make && HOME=/home/gg/dl/audio/rackhome/ make install
python3 tools/audition/audition.py fides 1.1
python3 tools/audition/audition.py fides --list
```

---

## 0. The bench

A sequencer plays eight notes over four octaves into fides, two a second,
each held for half its step, at a middling velocity. fides' L and R go to
the speakers. For the items that say "play", patch a MIDI keyboard through
Rack's MIDI to CV module instead (polyphonic, with velocity and the sustain
pedal's gate).

Anything that can be measured is not here: `./test/smoke_fides` checks that
keys strike and let go, that the pedal holds, that nothing sticks, and
`./test/fides_probe piano check` checks the engine. The items below are what
needs an ear.

The text of the items is in ASD-STE100 Simplified Technical English.

```python
fd = vcv.module("fides")
out = vcv.module("Audio 2")
fd["l", "r"] >> out["output 1", "output 2"]

seq = vcv.module("SEQ3", tempo=1, run=1, steps=8)
seq.set(**{"cv 1 step 1": -2.0, "cv 1 step 2": -1.0, "cv 1 step 3": -0.417,
           "cv 1 step 4": 0.0, "cv 1 step 5": 0.333, "cv 1 step 6": 0.583,
           "cv 1 step 7": 1.0, "cv 1 step 8": 2.0})
seq.set(**{"cv 2 step 1": 6.0, "cv 2 step 2": 6.0, "cv 2 step 3": 6.0,
           "cv 2 step 4": 6.0, "cv 2 step 5": 6.0, "cv 2 step 6": 6.0,
           "cv 2 step 7": 6.0, "cv 2 step 8": 6.0})
seq["cv 1"] >> fd["voct"]
seq["clock"] >> fd["gate"]
seq["cv 2"] >> fd["vel"]
```

---

## 1. The instrument

- [x] 1.1. Wait. For approximately six seconds, the two output lights come
      on and go off in turn, and you hear no notes. This is correct: the
      module builds the piano. Then the notes start.
- [x] 1.2. Listen to the eight notes, from low to high. Each note sounds
      like a piano note of its register: the bass is long and dark, the top
      is short and bright. No note is much louder or duller than the notes
      next to it.
- [x] 1.3. You hear soft strikes. They are quiet, and they are also less
      bright, not only less loud.
      `seq.set(**{"cv 2 step %d" % i: 1.0 for i in range(1, 9)})`
- [x] 1.4. You hear four notes, from low to high. Each note plays two
      times: first with the softest strike, then with the hardest strike.
      The hard strike is much louder and brighter than the soft strike, and
      the hard bass growls. The outputs do not distort.
      ```python
      seq.set(**{"cv 1 step %d" % (i + 1): v
                 for i, v in enumerate([-2, -2, 0, 0, 1, 1, 2, 2])})
      seq.set(**{"cv 2 step %d" % (i + 1): (1.0 if i % 2 == 0 else 10.0)
                 for i in range(8)})
      ```

## 2. Release and pedal

- [x] 2.1. Listen to the end of each note. Each note stops at the middle of
      its step, with a faint ring after it. The top note does not stop, it
      rings on. This is correct: the top strings of a piano have no damper.
- [x] 2.2. The notes run into each other. Strings that the sequencer does
      not play ring with the strings that it plays, as a halo. The pedal
      button is on.
      `fd.set(pedal="down")`
- [x] 2.3. Turn **resonance** to 0: the halo goes away, and the notes only
      overlap. Turn **resonance** to 200%: the halo is clearly there.
      **Decide -** is 100% the correct quantity?
      `fd.set(pedal="down")`
- [x] 2.4. Turn **damp** fully counterclockwise: the notes ring on after
      their step. Turn **damp** fully clockwise: the notes stop immediately.
      **Decide -** does the center sound like the dampers of a piano?

## 3. Controls

- [x] 3.1. The strikes go from soft to hard, from the low note to the high
      note. Turn **dynamics** to 0: the eight notes are equally loud. Turn
      it to 100%: they go from soft to loud. Turn it to 200%: the soft
      notes are softer and the loud notes are louder.
      `seq.set(**{"cv 2 step %d" % i: 1.0 + 1.1 * i for i in range(1, 9)})`
- [x] 3.2. Wait 30 seconds after Rack starts. Turn **bright** fully
      counterclockwise: the sound is muffled, as if cloth covers the
      hammers, and the bass stays full. Turn **bright** fully clockwise: the
      sound is hard and glassy. Between the two ends the change is smooth.
      **Decide -** can you use the two ends?
- [x] 3.3. Turn **noise** to 0, then back to the center. The change is
      small: you hear it mostly on the top note, which loses the knock
      under it and sounds thinner. This is correct: at the center the knock
      is as quiet as on a real piano. Turn **noise** to the maximum: each
      strike has a loud knock and a hiss. **Decide -** is the maximum
      useful, too much or not enough?

## 4. Played

The computer keyboard plays fides through Rack's MIDI to CV module. Before
you play, click an empty area of the rack: a focused knob takes the keys.

```python
kb = vcv.module("MIDIToCVInterface")
kb.menu(midi={"driver": -11, "deviceName": "QWERTY keyboard (US)",
              "channel": -1}, channels=8)
kb["1v_octave_pitch", "gate", "velocity"] >> fd["voct", "gate", "vel"]
```

- [x] 4.1. Click an empty area of the rack. Play scales up and down on the
      computer keyboard: the Z row and the Q row are the white keys, the
      rows above them the black keys. No note is louder, duller or knocks
      more than the notes next to it. **Decide -** if some do, which?
- [x] 4.2. Click an empty area of the rack. Play a slow piece on the
      computer keyboard, and push the **pedal** button of fides to hold the
      notes. It sounds like a piano in a room. **Decide -** if it does not,
      what tells you first?
- [x] 4.3. Click an empty area of the rack. On the computer keyboard, play
      fast repeated notes on one key, then a fast trill on two keys. You
      hear each strike. No strike is lost or doubled.
