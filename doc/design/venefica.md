# venefica - design doc

Status: engine built 2026-10-07, module pending. The module follows this
doc, `doc/venefica.md` is the manual, `src/venefica/venefica.hpp` the engine,
and `test/venefica_probe` measures what is claimed here. Where building it
changed a decision, the doc says what was decided and why.

**venefica** is Latin for a witch, literally a maker of potions (*venenum*,
a drug or a poison). Strega and Bruxa both mean "witch", and both manuals
are written as alchemy: substances are activated, dripped into time,
filtered, absorbed into the earth.

## Lineage, and the rule for building it

venefica is a clone of two Make Noise instruments designed with Alessandro
Cortini, put together:

- **Bruxa** (Eurorack, 18 HP, 2024): the Time/Filter experiment alone, a
  delay with filters in its feedback, a CV out and an Interference out.
- **Strega** (desktop, 2021): the same experiment, tuned differently, fed by
  its own oscillator (the Strega Tones), with Activation and the
  Interference paths that let the experiment modulate its own source.

The module is Bruxa's experiment with Strega's Tones and Activation built
in. Strega's Agitation generator (a looping AD), its Strength/CV1 envelope
follower and its touch plates are left out: Rack has all three in any
other module.

Neither instrument has a published schematic, and both manuals describe the
circuit in the register of alchemy. What is **known** is short:

1. The delay is a PT2399 (Make Noise: "a lo-fi delay chip found in karaoke
   machines"), clocked below its datasheet range so that long times turn
   into noise. Both manuals: sweep Time down to "around 9:00" and "you
   should hear an avalanche of noise".
2. The order is source -> delay -> filter, with Filter and Absorb inside the
   loop and Absorb after Filter. Filter full CW passes "all substances ...
   to be Decayed", full CCW "almost none". Absorb sets how much of the
   filtered substance is "absorbed into the earth" and how much is
   "presented for blending"; Cortini's patch notes call Absorb at zero
   "full filter mode".
3. Decay is the feedback, "from a handful to infinity".
4. Bruxa is "a multi-tap delay line with over a dozen unique feedback paths
   and multiple filters within those feedback paths".
5. CV Out is a "DC voltage feedback signal from the Time/Filter circuit"
   (±5 V on Strega). Interference is a second control signal derived from
   the experiment, meant to be patched back into it.
6. The Strega Tones are a triangle core; the Tones knob goes triangle, saw,
   "pulse+sub that sweeps nicely", "a fat jagged square". The Sub output
   carries sub-harmonics the tones do not use, in "a spiky shape".
7. Activation sets the level of the tones into the experiment: a constant,
   an Interference amount (the experiment modulating its own source:
   "crackles, dropouts"), and CV.

Everything else below is **inference**, and the doc says so where it
matters. The rule: each inferred stage is the plainest circuit that gives
the behaviour the manuals describe, and the probe measures the behaviour,
not the circuit.

## Signal flow

    IN x LEVEL ----------------------+
                                     +--> dry --------------------+
    TONES x ACTIVATION --------------+                            |
                                     |                            v
                                     +--> (+) --> PT2399 --> 3 taps, each:
                                           ^                FILTER (LP), ABSORB (HP)
                                           |                     |            |
                                           +-- x DECAY <- fb mix +    wet mix +
                                                                              |
                                                       BLEND(dry, wet) -> OUT v
                                     CV OUT, INTERFERENCE <- the taps

## The delay: one PT2399, three taps

The chip follows MMCCCXCIX's structure (`src/MMCCCXCIX.h`, itself a port of
schollz/pt2399-sc): a pre-ADC low-pass at 7 kHz, a soft clip, a
second-order delta-sigma modulator, 44,000 bits of RAM, a one-pole
demodulator at 2.2 kHz, a post-DAC low-pass at 7 kHz. It shares no code
with it. The differences, all from fact 1:

- **One bit per RAM clock, always.** MMCCCXCIX simulates up to 16 bits per
  tick to clean the chip up; here the grit is the instrument. The delay is
  44,000 bits / bit rate, so a long time is a low bit rate, a low
  oversampling ratio, and noise. Nothing extra is added to get the
  avalanche: it is the modulator's own quantisation noise.
- **The textbook modulator.** The first build used MMCCCXCIX's loop
  (scaled, leaky integrators); at one bit per tick its noise is barely
  shaped, and it measured -10 dBFS of hiss at noon with nothing in. The
  second-order loop with both integrators fed back (Candy) shapes the noise
  by (1 - z^-1)^2, so the in-band noise falls about 15 dB per doubling of
  the bit rate. The probe's curve (50 mV sine in, no feedback, residual
  around it): -94 dBFS at 25 ms, -77 at 89 ms, -50 at noon, -21 at a
  quarter of the knob, -14 at 9:00, -4 at 4 s. Clean at the short end,
  lo-fi at noon, the avalanche at 9:00.
- **The output is analog.** The demodulator and the output filter's first
  pole run at the bit rate, before the bits are decimated to the sample
  rate. Averaged per sample instead, the shaped noise above 24 kHz folds
  into the band.
- **Recirculation adds little.** The doc first claimed the noise
  accumulates with DECAY. It does not, measurably: the loop's low-passes
  take the hiss each pass (a quarter of the knob, DECAY 0.85: -20.4 dBFS
  against -20.8). The
  avalanche is the bit rate, not the feedback.
- **TIME goes past the datasheet.** 25 ms (CW) to 4 s (CCW), exponential
  in the clock: TIME is a *rate*, "the rate at which audio signals are
  poured into the filter", so clockwise is faster and shorter. At 9:00 (a
  sixth of a 270-degree knob's travel) the delay is about 1.7 s and the bit
  rate about 26 kHz, an oversampling ratio of six against the 2.2 kHz
  demodulator. The probe checks that the
  noise floor rises steeply through that region; the 4 s end may move once
  it is heard.

Changing the clock resamples what is already in the RAM, so TIME
modulation bends pitch the way a tape speed change does. That is the
"wow & flutter" patch in the Bruxa manual (CV Out into Time).

**The taps** are inference from fact 4. The RAM is a ring, so a model can
read it anywhere: three taps at 1, 0.618 and 0.382 of the ring. The
golden ratios keep the taps from lining up into a beat, so repeats build a
cloud rather than a rhythm, which is what reviewers hear as "a multitap
repeat". Each tap has its own demodulator, and its own fixed tone, as
fact 4's "multiple filters within those feedback paths": the full tap as
is, the 0.618 tap through a one-pole low-pass at 3 kHz, the 0.382 tap
through a one-pole high-pass at 300 Hz. Each tap then has its own FILTER
and ABSORB (one set of coefficients).

What is heard and what is fed back are weighted apart:

| tap | heard | fed back |
|-----|-------|----------|
| 1 | 0.5 | 0.7 |
| 0.618 | 0.45 | 0.2 |
| 0.382 | 0.45 | 0.1 |

The feedback weights sum to one, so DECAY bounds the loop gain at every
frequency. That bound matters: golden-ratio taps fall nearly in phase at
Fibonacci multiples of 1 / delay (13, 21, 34 ...: 0.382 x 13 = 4.97,
0.618 x 13 = 8.03), and the first build's weights, normalised to unit
*energy* (0.62 / 0.55 / 0.55, sum 1.73) so a smeared cloud would hold,
rang at those frequencies and grew without bound at DECAY 0.75. Mostly
the full tap fed back, a repeat is an echo, and the short taps seed the
cloud around it. The output hears the three about equally, which is the
multi-tap.

## FILTER and ABSORB

From fact 2, read literally:

- **FILTER** is a two-pole low-pass on the taps' sum, 30 Hz (CCW, "almost
  none passed") to 18 kHz (CW, "all passed"), exponential, Q 0.8, a
  trapezoidal state-variable filter. The loop's only clip is the chip's,
  before the modulator. CV is 1 V/oct through the attenuverter, which also
  makes ±10 V the whole range (9.2 octaves).
- **ABSORB** is a two-pole high-pass after it: what is filtered out of the
  bottom goes "into the earth". At zero its cutoff is 10 Hz and it does
  nothing, which is Cortini's "full filter mode". Turned up it rises to
  3 kHz and its Q rises from 0.7 to 2, so with both up the loop is a band
  between the two, with a peak at the high-pass corner: that is why the
  manual says to "turn up the Absorb control and sweep the filter". The
  wet output is taken after ABSORB ("presented for blending").

The other reading considered was Absorb as a second, lossy low-pass. It
was dropped because it would make the two knobs the same knob twice.

## DECAY

The loop gain is `1.15 x DECAY^0.7`: zero is the three taps and nothing
more ("a handful" of repeats). The loop's own filters (the chip's two
low-passes, the taps' tones) take a little every pass, so a gain of one
holds nothing for good: with 1.04 at full, as first built, a burst was
down 15 dB after 40 passes. At 1.15 the loop holds near 0.87 of the knob
and runs away at full into the chip's clip, which bounds it (40 passes at
full: 2.7 V RMS, never past it). The CV is direct, 10 V the whole range,
as on Bruxa.

## CV OUT and INTERFERENCE

Fact 5 says only where they come from. Two signals that do different jobs:

- **CV OUT** is the experiment's envelope: the wet signal rectified, 2 ms
  attack and 60 ms release, through a 0.5 Hz high-pass, scaled to ±5 V.
  The high-pass makes it self-centring: a swell goes positive, a decay
  negative, and a steady loop sits at 0 V with its ripple. A signal that
  centres itself can be patched into TIME without walking the delay off to
  one end, which is what the wow & flutter patch needs.
- **INTERFERENCE** is a comparator between the full tap's envelope and the
  short tap's (each the rectified tap through two poles at 15 Hz), through
  a 1 Hz high-pass, with hysteresis of 2% of their mean: ±5 V, square with
  edges rounded at 3 kHz. It flips as the echoes move between the taps, at
  rhythms the delay sets: 404 times in 8 s on a moving patch, and not at
  all on a steady drone, where nothing moves. Into Absorb or Filter it
  gates the loop; into the input it is a sound ("Wind & Wave").

  The first build compared the wet signal itself, low-passed at 200 Hz,
  and switched at the tone's own pitch: a ring modulator, not a control
  signal. The level of the two envelopes cannot be compared either, since
  the short tap is high-passed and always the quieter; their motion can.

Strega's own Interference knobs (Activation, Tonic Mod) are fed by the
experiment's audio instead, last sample's wet: the loop modulating its
source at audio rate is fact 7's "crackles, dropouts", and it acts on a
drone at once, where the comparator would sit still.

Both are lit, one LED each, the "T/F activity window".

## The Tones

A triangle core, TONIC 20 Hz to 10 kHz (fact 6), FINE ±6 semitones, V/OCT.
The oscillator and its shaping run 4x oversampled. TONES (0 to 3 inside,
the knob's travel) morphs:

| TONES | shape |
|-------|-------|
| 0 to 1 | triangle skewing into a saw (rise share 0.5 to 0.97) |
| 1 to 2 | the saw crossfading into a pulse plus the octave-down square; the pulse narrows from 50% to 10% as the knob turns ("sweeps nicely") |
| 2 to 3 | the pulse+sub crossfading into a folded triangle with a hard square under it, the fold gain rising 1 to 5 ("fat jagged square") |

Each step starts with a crossfade over 0.3 of it. Every shape is brought to
the triangle's RMS: the pulse has its DC removed and is scaled by its width
(a 10% pulse is mostly DC otherwise), and the pulse is high at the *end* of
the cycle, where the saw is, so the two are correlated and fade linearly.
Pulse+sub and the fold are close to uncorrelated and cross at equal power.
The probe's sweep at 110 Hz: no step over 0.6 dB between thirtieths of the
knob (the first build, with a linear fade into an anti-correlated pulse,
dipped 5 dB).

**SUB** is the "spiky" sub-harmonics the tones do not use: squares at a
third and a quarter of TONIC, summed 0.6 / 0.4, through a 30 Hz coupling
high-pass, so at low TONIC each edge is a spike that decays and at high
TONIC it is a stepped square. SUB is normalled to TIME MOD (as on Strega).

**CORE** is the triangle, 10 Vpp.

**TONIC MOD** is Strega's combo: with nothing patched, the knob sets how
much the wet signal moves the pitch (±1 octave per 5 V at full); patched,
the knob is the depth of the jack, AC coupled, 1 V/oct at full.

## Activation and the input

Activation is the tones' level, into the experiment and the dry path alike:

    act = clamp(CONSTANT + INTERF x wet/5 + ATV x cv/5, 0, 1)

so with CONSTANT at noon and some INTERF the loop's own audio swings the
tones between louder and gone. The input is summed with the tones,
never replacing them: patching IN changes nothing about the tones, and
CONSTANT at zero leaves the input alone. LEVEL is `(2k)^2`, unity at noon
and +12 dB at full, so line-level sources can drive the chip's clip.

## Blend and output

BLEND is Bruxa's combo: with nothing patched it is the mix, dry to wet;
patched, it scales the CV (0 to 5 V). OUT is modular level, through a
soft limit to 10 V: with DECAY above unity the loop can sit at the chip's
ceiling, and that ceiling is under ±10 V by construction.

## Controls and jacks

Knobs: TONIC, FINE, TONES (+ATV), TONIC MOD, CONSTANT, INTERF, ACT ATV,
LEVEL, TIME, TIME FINE, TIME MOD, TIME ATV, DECAY, FILTER (+ATV),
ABSORB (+ATV), BLEND.

In: V/OCT, TONES CV, TONIC MOD, ACT CV, IN, TIME MOD (normalled to SUB),
TIME CV, TIME UNITY (10 V the whole range, no attenuator), DECAY CV,
FILTER CV, ABSORB CV, BLEND CV.

Out: CORE, SUB, CV OUT, INTERFERENCE, OUT.

## CPU

At 48 kHz, one core: 4.5% at the shortest TIME (37 bit ticks a sample,
each with three demodulators), 1.4% at noon, 1.1% at the longest. The
short end is the cost of modelling the chip by the bit.

## Left out of v1

- The Agitation generator, the Strength/CV1 follower, the touch plates.
- A second set of taps or a stereo output: both instruments are mono.
- A Level control: the output is modular level, as on Bruxa.
