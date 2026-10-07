# venefica

![venefica](../img/venefica.png)

**An oscillator poured into a crushed delay with filters inside its loop.
Make Noise's Bruxa, fed by the Strega Tones.**

*venefica* is Latin for a witch, literally a maker of potions.

venefica is a clone of two instruments Make Noise designed with Alessandro
Cortini. **Bruxa** is a Eurorack module: the Time/Filter experiment, a
PT2399 delay line with filters in its feedback paths. **Strega** is a
desktop synthesizer built around an earlier version of the same experiment,
fed by its own oscillator, the Strega Tones. venefica is Bruxa's experiment
with Strega's Tones and Activation built in. With nothing patched it plays
by itself; turn ACT down and patch IN, and it is an effect.

Both manuals describe the circuit as alchemy, and neither instrument has a
published schematic. What the manuals say is followed; what they leave out
is inferred, and `doc/design/venefica.md` says which is which.

## The panel

The top row is one knob per stage, left to right in the order the signal
takes: **tonic** and **tones** make the sound, **time** pours it into the
delay, **decay** sets how much comes round again, **filter** and **absorb**
shape what comes round. Each has its CV under it: a trimpot attenuverter on
the left and the jack on the right (under TONIC they are TONIC MOD, below).

The second row is the finer controls: the tonic's **fine** and **v/oct**,
**act** (activation) with its own attenuverter and jack, **interf**,
TIME's modulation (**t.mod**, its jack under it) and **t.fine**, and
**blend** with its jack.

The bottom row: **in** with its level trimpot, the tones' outputs (**core**,
**sub**), **out**, the experiment's two control outputs (**cv**, **int**),
and TIME's **unity** input.

## The Tones

A triangle-core oscillator. **tonic** runs 20 Hz to 10 kHz, **fine** ±6
semitones, **v/oct** is 1 V per octave.

**tones** morphs the shape across the knob:

| tones | shape |
|-------|-------|
| 0 to 1/3 | triangle, skewing into a saw |
| 1/3 to 2/3 | a pulse plus the octave-down square; the pulse narrows from 50% to 10% as you turn |
| 2/3 to full | a folded triangle over a square, folding harder as you turn: a fat, jagged square |

Every shape is kept at the same level, so turning **tones** changes the
colour and not the loudness.

**core** is the triangle, 10 V peak to peak. **sub** is the sub-harmonics
the tones do not use: squares at a third and a quarter of the tonic, through
a coupling capacitor, so at low pitches each edge is a spike that decays.
**sub** is normalled to TIME's modulation input.

**TONIC MOD** (the trimpot and jack under TONIC) is a combo, as on Strega.
With nothing patched, the trimpot sets how much the experiment's own output
moves the pitch, up to an octave each way: the loop playing its own source.
With a cable in, the trimpot is that jack's depth, AC coupled, 1 V/oct at
full.

## Activation and the input

Activation is the tones' level, into the experiment and into the dry path.

- **act** is the constant level: at zero the tones are silent.
- **interf** lets the experiment's output move the level, at audio rate:
  crackles, chopping, dropouts. It is zero by default.
- the trimpot and jack under **act** add a CV, 5 V covering the knob.

**in** is summed with the tones, never replacing them. Patching it changes
nothing about the tones; turn **act** down to process the input alone. The
trimpot beside it is the input's level: unity at noon, +12 dB at full, so a
line-level source can drive the chip's clipping.

## The experiment

**time** is the rate at which the sound is poured into the delay, so
clockwise is faster and shorter: 25 ms fully clockwise to 4 s fully
counterclockwise. The delay is a model of the PT2399 chip clocked one bit at
a time, and the chip holds a fixed 44,000 bits: a long delay is a slow clock
and fewer bits per second of sound. From the clockwise end to noon it
is clean, then lo-fi. Around 9:00 the chip falls apart into "an avalanche
of noise", as both manuals promise. Moving **time** changes the clock under
what is already stored, so it bends the pitch of the echoes the way a tape
speed change does.

The delay is read at three places: the full time, 0.618 of it and 0.382 of
it. The golden ratios keep the three repeats from settling into a rhythm, so
they smear into a cloud. The shorter two have their own fixed tone (one a
little darker, one thinner). What comes round again is mostly the full tap,
so a repeat is an echo with the shorter taps scattered around it.

- **t.fine** is half an octave of clock each way.
- **t.mod** is an attenuator for the jack under it, AC coupled: at full,
  5 V is an octave. With nothing patched it reads **sub**, which at audio
  rate turns the echoes into noise and grit, and at low tonic into wow.
- the trimpot and jack under **time** are an attenuated CV, 10 V the whole
  knob at full.
- **unity**, bottom right, is the same with no attenuator: 10 V is the whole
  knob. Be careful.

**decay** is the feedback, from a handful of repeats to infinity. Near 0.87
the loop holds what is in it. Beyond that it runs away into the chip's
clipping and howls at the pitches where the three taps fall in phase. Its
CV is direct, 10 V the whole knob.

**filter** is a low-pass inside the loop, 30 Hz to 18 kHz: fully clockwise
everything is passed on to be decayed, fully counterclockwise almost
nothing. **absorb** is a resonant high-pass after it, 10 Hz to 3 kHz, its
resonance rising as it rises: what it takes from the bottom is "absorbed
into the earth". At zero it does nothing, which is Cortini's "full filter
mode". Turn **absorb** up and the loop narrows to a band between the two,
with a peak at the high-pass corner: sweep **filter** through it. Both have a
trimpot attenuverter and a jack; **filter**'s CV is 1 V/oct at full.

**blend** is the mix, dry (the input and the tones) to the experiment. It
is a combo, as on Bruxa: with a cable in its jack, the knob scales the CV,
and 5 V is the knob's setting.

**out** is modular level, softly limited to 10 V.

## The control outputs

Both are lit, the T/F activity window of the hardware.

- **cv** is the experiment's envelope, ±5 V, centred on 0 V: a swell goes
  positive, a decay negative, a steady loop sits near zero. Because it
  centres itself it can go back into **time** without walking the delay off
  to one end: that is the wow & flutter patch.
- **int** (interference) compares the loudness of the full tap with the
  short tap's and switches, ±5 V, whenever the echoes move from one to the
  other, at rhythms the delay sets. A steady drone holds it still;
  anything moving sets it switching. Patch it into **absorb** or **filter**
  to gate the loop, or into **in** for a sound of its own.

## Patches

From the hardware's manuals, adapted.

- **The experiment.** Everything at noon. Sweep **time** toward 9:00 for
  the avalanche, then turn **absorb** up and sweep **filter**.
- **Wow & flutter.** A sound into **in**, **act** down, **cv** into the
  **time** jack, its trimpot a little off noon. Longer times are more like
  tape, and noisier.
- **Noise.** **int** into the **absorb** jack, **blend** fully wet.
- **Wind & wave.** **int** into **in**, **cv** into the **filter** jack,
  **blend** and **in**'s level full, **time** fully counterclockwise to
  begin.
- **Echo-verb.** **time** past noon, **decay** around 0.7, **filter** below
  noon: a dark tail that stays after the tones are gone (turn **act** down
  to hear it go).
- **Ring mod.** A sound into the **act** jack, **act** at zero, the
  trimpot up: the input sets the tones' level at audio rate.

## Left out

Strega's Agitation generator (a looping AD), its Strength/CV1 envelope
follower and its touch plates: any Rack LFO, envelope or follower does
their work.

## CPU

About 1.5% of one core at 48 kHz at noon, and up to 4.5% at the shortest
**time**, where the chip model runs 37 bit clocks per sample.
