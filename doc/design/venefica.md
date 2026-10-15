# venefica - design doc

Status: built 2026-10-07, first audition the same day; second pass
("witchcraft": the glass, the ritus, the names, 28HP) built the same day,
audition pending. The module follows this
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
  rhythms the delay sets: 404 times in 8 s on a moving patch (720 after the 2026-10-15 changes), and not at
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
TONIC defaults to 440 Hz (ln 22 / ln 500 = 0.49738333 of its travel; 0.4974
was 440.05), not to noon, which is
447 Hz.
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

The dry side is unfiltered on both instruments (Bruxa's is the input
alone; Strega's Blend recombines "the original external substances and
Strega Tones" with the experiment's results, and its Filter acts on those
results only), so the raw tones can pierce the mix. The user kept that and
asked for softer defaults instead: TONES at 0.2 (a triangle leaning toward
a saw, where noon was the pulse+sub) and BLEND at 0.7. A menu choice of a
Bruxa-style dry side (input only) and a fixed low-pass on the dry tones
were offered and not taken.

## The two menu options (2026-10-08)

Asked whether separatio had two duties (taming the chip's hiss at long
times and shaping the sound), the answer was that the chip's filters are
fixed in the hardware too: nothing tracks the clock in a PT2399 circuit,
which is why it hisses at long delays, and the manuals treat that as the
voice. A render with the chip's filters tracking the clock (a fifth of the
bit rate changed nothing audible, since that stays above the fixed 7 kHz
until 1.3 s; 0.08 of it was heard) convinced the user to offer both.

Looking for anything published on the filters found only reviewers' ears:
Sonic State hears "a 2-pole with no resonance" in the feedback path, which
separatio (Q 0.8) matches; Sound On Sound guesses "a parallel filter
arrangement, one of which feeds back", which with the manual's "absorbed
... and presented for blending" suggested Absorb on the heard path only.
Renders of three versions (terra in the loop, parallel, and in the loop
with its peak scaled to unity, which only shortened every echo and was
dropped) made the user ask for the first two as a menu choice.

- **Terra**: in the loop (default, as built) or parallel: the feedback
  takes separatio's output and terra acts on the wet output only. The probe
  measures what rings 4 s after a burst at circulatio 0.8: in the loop
  5.1 V at terra 0.55 (the loop runs away), parallel 0.23 V.
- **Chip filters**: fixed (default) or tracking: the input and output
  low-passes and the demodulator close to 0.08 of the bit rate, never above
  their fixed 7 and 2.2 kHz. The probe: identical at 25 ms and 316 ms,
  -21 to -31 dBFS at 1.1 s, -14 to -31 at 1.7 s.

## Controls and jacks

The second pass (below) renames every control. In engine terms:

Knobs: TONIC, FINE, TONES, TONIC MOD, CONSTANT, INTERF, LEVEL, TIME, TIME
FINE, TIME MOD, DECAY, FILTER, ABSORB, BLEND; an attenuverter each for
TONES, ACT, TIME, DECAY, FILTER, ABSORB; the ritus: HORA, FORMA, CHAOS, VIS,
ORBIS (loop / once), INVOCA (a button).

In: V/OCT, TONES, TONIC MOD, ACT, IN, TIME MOD (normalled to SUB), TIME,
DECAY, FILTER, ABSORB (those six normalled to the ritus), BLEND, INVOCA.

Out: CORE, SUB, CV OUT, INTERFERENCE, RITUS, OUT.

TIME UNITY is gone. Bruxa has it because a hardware attenuverter rarely
reaches exactly unity, so a full-scale input with no attenuator is a jack of
its own. Here the TIME attenuverter at full is already exactly 10 V the
whole knob, so the jack said nothing the other one did not.

## Witchcraft (second pass, 2026-10-07)

After the first audition the user asked for the module to look like what it
is: a "witchcraft" module. Their brief: a screen in the middle showing a
different symbol each time, not necessarily rectangular; symbols from
witchcraft, runes, alchemy, the zodiac and the 72 seals of the Lesser Key of
Solomon; the symbol depending on the parameters (so CV moves it) or on a
change of sound; knobs radially around the screen; an internal modulator, an
envelope with duration, curve, instability and amplitude, looping or one
shot, with a button; esoteric names on the panel, explained in the manual and
the tooltips; and the bottom row of jacks lower.

### The glass

A round scrying glass in the middle of the panel, drawn in code: black, a
thin rim, and one symbol at a time in the house yellow, fading in when it is
summoned and dissolving when it is replaced (300 ms each way). Round because
the seals are round, and because a ring of knobs wants a centre.

### The symbols, and where they come from

| family | count | source |
|--------|-------|--------|
| the heavens: zodiac and planets | 23 | Noto Sans Symbols (OFL 1.1), outlines baked to SVG |
| alchemy | 116 | Noto Sans Symbols, the Unicode alchemical block |
| runes: the Elder Futhark | 24 | Noto Sans Runic (OFL 1.1) |
| sigils | any | drawn in code, traced on a planetary magic square (below) |
| the Goetia | 72 | the seals of the 1904 Mathers/Crowley *Goetia*, traced with potrace |

The seals are the 72 numbered files on Wikimedia Commons ("Ars Goetia
sigils"), each tagged public domain: 71 extracted from the 1904 edition,
Decarabia (69) from the 1916 De Laurence edition, which the Commons series
uses where the 1904 scan was missing. Where the book gives two seals for a
spirit (Paimon, Beleth, Bathin, Bune, Vepar, Vual, Seere) the first is used.
fromoldbooks.org has better scans, but asks that they not be redistributed
without permission; the Commons files carry no such request.
`tools/panels/gen_venefica_symbols.py` fetches all of it into a cache,
traces and bakes, and writes `res/venefica/`, with the OFL beside the
glyphs it came from. Each family is one file, `<family>.svgs`, a whole SVG
document a line (line N + 1 is symbol N, coordinates to 0.01 px of 100):
ten files in the folder instead of 316, 1.6 MB instead of 2.0. The widget
reads a family once and parses a symbol with `Svg::loadString` the first
time it is shown. Not a zip: Rack's archive calls only unpack to a folder
on disk, and the plugin package is compressed already. The symbols are
staged one file each in the generator's cache, to look at one by one.

A **sigil** is made the way the grimoires make them: a name's letters are
numbers, the numbers are cells of a planetary magic square (the kameas of
Saturn 3x3 to the Moon 9x9), and the sigil is the line through those cells,
a small circle at its start and a bar across its end. Here the "name" is the
state of the knobs, so a setting has a sigil of its own.

### What summons a symbol

The **family** follows TIME, from the clean end to the avalanche: the
heavens at the shortest times, then alchemy, runes, sigils, and the Goetia
where the chip breaks down into noise. Five regions of TIME's travel, CV
included.

Geomancy (the sixteen figures, drawn as dots) and the I Ching (the 64
hexagrams) were families in the first build of the glass. The user rejected
both on sight: the geomantic dots read as braille, and the hexagrams did
not belong. Both are gone, code and all.

The **symbol** within the family is a function of the state: TONIC, TONES,
ACT, DECAY, FILTER and ABSORB as they reach the engine (CV included), each
quantised with hysteresis, hashed. Return to a setting and its symbol
returns. A change is held for at least 150 ms so a sweep does not flicker.

Each start of the ritus **casts**: the same state, a new symbol from its
family, until the state moves.

### The review (2026-10-07)

The user looked at every symbol on a throw-away page and decided:
geomancy and the I Ching out (the dots read as braille); the sigils out
(traced on magic squares, or redrawn as seals or on the Golden Dawn's
rose, they stayed a few thin lines); five glyphs cut because they read as
Latin letters (quintessence "QE", crucible-4, the runes Gebo, Isaz and
Ehwaz); the Goetia kept; the Theban and Enochian alphabets in. Then the
Behenian stars (Agrippa's 15, CC BY 4.0) and the Icelandic staves (23 of
the 25 vector drawings on Wikipedia's list; Tóustefna and Feingur are left
out, their drawings mostly the manuscript's handwriting) went in too, the
stars beside the heavens, the staves beside the runes.

The families run along TIME's travel on explicit edges, not equal shares:
the Goetia below 0.16 (the avalanche), Enochian to 0.25, Theban to 0.34,
the staves to 0.43, runes to 0.58, alchemy to 0.71, the stars to 0.84, the
heavens above. Equal shares put an edge at 0.5, TIME's default, and the
glass showed one family or the next by the way the knob had arrived there.

The alphabets' Commons files carry guide lines, CSS classes and nested
transforms, so the generator renders, thresholds and traces them with
potrace like the seals. Enochian is CC BY-SA 4.0: the credit is in
`res/venefica/SOURCES.md` and the manual.

The glass changed too fast: now at most every 0.4 s, crossfading over
0.6 s. That was still too busy under any moving CV ("constantly changing";
the user wanted it "sometimes to change, sometimes to stay static for a
bit"), so after each change the glass holds for a random while, drawn
log-uniform; a change wanted during the hold is shown when it ends. First
0.4 to 6.4 s, then on the user's word 0.3 to 3 s (median 0.95 s; the probe
measures 55% of holds under 1 s, 17% over 2 s).

The churn's real cause, found by the user: mercurius. It moves the pitch
at audio rate with the loop's own output, so with it up the tonic changed
bin with every cycle. The tonic the glass reads is now sol, luna and scala
without it, and the time without fluxus, which shakes it at audio rate
from umbra the same way (left in for an hour, then out on the user's
word). Everything else stays in, modulation included: the user wants the
glass to move when the ritus fires.

And it is drawn alive: the symbol's brightness breathes with the
experiment's level (fast up, slow down) and flickers while omen switches;
a halo of two wide faint strokes behind the fill; the new symbol condenses
from 12% larger and 4 degrees turned while the old one drifts 15% out and
6 degrees the other way. Smoke (motes rising off the middle, more as the
loop swelled) was built and taken out the same day: the user found it
terrible.

### The ritus

The internal modulator, a looping or one-shot envelope:

- **HORA**: the length of one cycle, 5 ms to 30 s.
- **FORMA**: the shape, a continuum: left an instant attack and an
  exponential fall (a strike), centre a straight rise and fall, right a slow
  swell and an instant cut (a reversed strike).
- **CHAOS**: instability. Each cycle draws its own length (up to 1.5 octaves
  either way), shape and height, and a random offset for each destination.
- **VIS**: its height, 0 to 8 V at RITUS.
- **ORBIS**: loop, or once. Once by default: the first build looped, and the
  glass cast a new symbol every 2.2 s from the moment the module was added,
  hiding the state's own symbol; the user chose once.
- **INVOCA**: a button and a trigger input. Once: fire; looping: restart.

It is **normalled** to the six CV inputs with attenuverters: TONES, ACT,
TIME, DECAY, FILTER, ABSORB. With a jack empty its trimpot reads the ritus
plus that destination's own CHAOS offset, so each trimpot is how much the
rite moves that stage, and CHAOS reaches "any other of the parameters". All
trimpots at zero (the default) and the ritus does nothing until asked.
DECAY gains an attenuverter for this; on Bruxa its CV is direct.

### The names

Latin, as the plugin is: the alchemists' operations for the loop, the
planets and elements for the source. The tooltip gives the plain name
first.

| panel | is |
|-------|----|
| sol | TONIC |
| luna | FINE |
| scala | V/OCT |
| essentia | TONES |
| mercurius | TONIC MOD (the trimpot and jack beside *sol*) |
| ignis | ACT (activation) |
| daemon | INTERF (the experiment into the tones' level) |
| prima | IN (*materia prima*), and its level trimpot |
| solve | TIME (*solve et coagula*: dissolve) |
| mora | TIME FINE (a delay, a pause) |
| fluxus | TIME MOD |
| circulatio | DECAY (the alchemists' repeated distillation) |
| separatio | FILTER |
| terra | ABSORB ("absorbed into the earth") |
| coniunctio | BLEND |
| vox | OUT, the voice (first *lapis*, the stone; the user did not like it) |
| anima | CORE |
| umbra | SUB |
| aura | CV OUT (first *spiritus*; the user asked for a shorter word: breath, and the glow round a body) |
| omen | INTERFERENCE |
| ritus | the envelope, its section and its output |
| hora, forma, chaos, vis | its length, shape, instability, height |
| orbis / semel | loop / once |
| invoca | its button and trigger |

### The layout

The six stages on a hexagon around the glass, at its vertices: *sol* and
*essentia* (the source) left and upper left, *solve*, *circulatio*,
*separatio*, *terra* round the rest in the order the signal takes. Each
stage is a spoke: attenuverter, knob, jack, outward from the glass.

The first build put the source's small knobs in a column on the left, the
ritus in a column on the right and the jacks in two rows of badges along
the bottom. The user's second brief, for space and symmetry: the outputs
as arcs in the bottom corners, the text around the knobs, invoca in the
middle under the work ringed by trimpots for the ritus (no labels, the
tooltips are enough) with its jack at a cardinal point, and every other
control orbiting the work like planets. So:

- **the planets**: fluxus and its jack in the top gap, luna and mora in the
  upper gaps, scala and prima in the top corners (prima's level trimpot
  under its jack: it first orbited coniunctio, which the user found
  disconnected from the jack it scales), and two systems in the lower gaps
  (ignis, big, with its trimpot, jack and daemon; coniunctio, big, with its
  jack), each moon 14 mm from its planet
- **invoca**: the bezel button at the centre, six satellites 10 mm out at
  60 degree steps, echoing the hexagram: hora, forma, chaos, the trigger
  jack (south), vis, and orbis, which became a lit latch button, since a
  toggle switch does not sit in a ring
- **the output badges**: first yellow quarter rings round the bottom
  corners, then white rounded rectangles bent along a circle round the
  glass; the user disliked both. Now two white triangles in the bottom
  corners, one jack over two (anima over ritus and umbra, vox over aura
  and omen), the lower jacks 15 mm apart and 13 mm under the top one, each
  name under its jack. The sides are straight (bulging ones were tried and
  dropped) and the corners rounded at 3 mm: each side is moved in by the
  radius, the moved sides' crossings are the drawn corners, and a stroke of
  twice the radius with round joins puts the sides back. The lit jacks'
  LEDs (vox, aura, omen) sit on the line out from the triangle's centre.
- **the width**: with scala and prima moved from the ends of the horizontal
  spokes to the top corners the panel came down from 28 to 26 HP
- **the labels**: OCR-A bent around each element by
  `tools/panels/gen_venefica_panel.py`, upright either way (standing out
  over the top, hanging in underneath). The labels are not @layout
  elements, so the generator checks their clearance itself.

## CPU

At 48 kHz, one core (the probe, -O2): 2.7% at the shortest TIME (37 bit
ticks a sample, each with three demodulators), 1.1% at noon, 1.0% at the
longest. The short end is the cost of modelling the chip by the bit.

The first build measured 3.9% there, and the user saw 10% and more in Rack
with TIME high. Two causes. The delay could be pushed under the knob's 25 ms
end by CV, mora, fluxus or the ritus, down to a 12.5 ms clamp: twice the
clock, twice the ticks. The clamp is now the knob's end. And each tick
chose the DAC level with `bit ? +l : -l`, four times, on bits that are
close to random, so half the branches were mispredicted; the tick is now
branch-free (the feedback is `copysign(l, i2)`, the taps read a two-entry
table) and the integrators' leak, 0.9999 a tick, is applied once a sample.
Together, a third less at the short end and no way to double it.

## Shortest delay (2026-10-13)

The user heard more varied sounds before the clamp. Measured on 200 random
patches with solve in its short half, the ritus looping, fluxus normalled
to umbra, 4 s each, rendered with the 12.5 ms floor and with 25 ms:

- 60% of them touch the floor, 45% for more than 5% of the time.
- Untouched patches: identical. Touching it more than 25% of the time
  (51 of them): the delay's movement (sd of log2 seconds) falls to 0.71 of
  what it was, spectral change (flux) to 0.89; median spectral distance
  2.5 dB, up to 9 dB, where the movement is halved and flux falls by 40%.
- The spread across patches (centroid, its movement, flatness, flux,
  level; and mean pairwise spectral distance) is the same either way.

So the clamp does not narrow the palette; it flattens one side of the
movement in modulated patches at the short end. Hence a menu option,
off by default, rather than a new default.

The branch-free tick made the old floor affordable: held at 12.5 ms it is
4.2% against 2.7% at 25 ms (the old tick was 9.6% there). A cheaper
emulation was built and dropped: the clock capped at its 25 ms rate and
the ring read nearer the write. Following the delay of the moment it was
wrong, because a clocked chip's delay is the time its ring took to fill,
so audio-rate fluxus averages out on the chip and did not in the emulation.
Each bit kept the place it would have had on the chip's clock, which fixed
that. Whole-bit reads then skipped or repeated bits as the heads moved,
and jittered every edge of the delta-sigma stream: broadband noise as loud
as the signal. Fractional reads fixed that too (median 0.07 dB from the
real chip), but cost 11% of a core, more than the thing it was saving.

## Prima in place of the tones (2026-10-15)

With prima summed with the tones there was no way to send the input alone
into the experiment except ignis at zero, which also silences daemon's
chopping and leaves ignis's CV able to bring the tones back. The menu's
*Replaces the tones* multiplies the tones by zero while prima is patched,
faded over the knobs' smoothing so patching or switching does not click.
What is left with a silent cable is the chip's own floor, the same -58 dBFS
as ignis at zero (the probe's `menu` checks it). anima and umbra are not
touched: they are the oscillator, not the dry path.

## Solve clockwise longer (2026-10-15)

The user expected solve to lengthen the delay clockwise, as a delay's time
knob does; Bruxa's runs the other way because it is a rate. The knob, mora
and the CV now all lengthen it clockwise or positive. Earlier sections keep
the old orientation (9:00 there is 3:00 now). fluxus keeps its sign, so
umbra still pulls the same way, and the glass's families are mapped onto
the new travel, the heavens at the short end as before. The presets were
rewritten (solve to 1 minus itself, its trimpot negated) and measure the
same as before the change.

## Dry path filtered as a repeat (2026-10-15)

The dry went to coniunctio unfiltered, as on Strega, while the wet is
darkened by separatio every pass and by the chip, so the dry's harmonics
sat on top of any blend short of full wet. Four ways were weighed: a copy
of separatio on the heard dry only, separatio before the split (the loop
darker, the presets changed), a filter on vox (the gap stays), or a fixed
low-pass or another blend law (cannot follow separatio). The user chose the
first, as a menu option, with the chip's 7 kHz low-pass: the heard dry goes
through two fixed 7 kHz biquads (the chip's input and output low-passes)
and an Svf sharing separatio's coefficients. terra is left out: its
resonant high-pass would ring at the tone's pitch on the dry. The loop
still takes the dry unfiltered. The filters run whichever way the menu is
set, and the switch fades over the knob smoothing.

The probe's `menu` measures brightness as the RMS of the first difference
over the RMS, as a frequency. With a bright shape at 220 Hz, the wet alone
reads 452 Hz, the dry unfiltered 1365 Hz and filtered 699 Hz: most of the
way, not all. What is left is the chip's demodulator pole at 2.2 kHz and its
modulator, which were not asked for.

## The two options made the defaults (2026-10-15)

After listening the user made both the defaults: a patched prima replaces
the tones, and the heard dry is filtered as a repeat. The keys are read
with the new defaults when missing. The presets write every menu key; all
filter the dry but strepitus and spelunca, whose high tones and chirps are
the point and lost 5 and 2.5 dB under the filter, and vigilia mixes, its
plucks going on under whatever is in prima. The smoke test now patches its
sine into prima only for a preset that mixes.

## Ignis on prima (2026-10-15)

With prima replacing the tones, ignis, its CV, the ritus on it and daemon
did nothing, a whole section idle. The user asked for ignis as a VCA plus
its modulation on the input as well, in both prima modes, as a menu option
defaulting on, with no other default or gain changed: the input is
multiplied by the same activation as the tones, so at the default noon it
goes in at half its level, which the manual says rather than hides. vigilia
keeps it off, its prima steady under its own plucks. The probe's `menu`
runs the ritus into ignis with a sine in prima: 0.16 to 1.43 V on, flat off.

## Daemon cuts the source (2026-10-15)

Audition 2.3 failed: daemon gave "a very sudden tone effect, if any". It
added last sample's wet to activation, and the wet at a steady tone is
that tone's echo: amplitude modulation at the tone's own pitch, a colour.
At 0.6 activation swung 0.18 to 0.85 and never reached zero; at full it
touched zero within single cycles only. Dropouts need the source silent for
milliseconds at a time, at rhythms the echoes set.

Five laws were rendered with daemon off for 5 s and then at 0.6: the old one,
the same at four times the swing (zero 34% of samples, but cycle by cycle:
fuzz), plain ducking by the echoes' envelope (settles at a lower level,
never drops out), echo peaks past a threshold cutting the source for 3 ms
(14 dropouts a second, 15% of the time), and a gate with hysteresis on the
echoes' envelope (about one a second, 79% shut). The user liked the last
two and chose both, as a menu option with the cuts as the default. Both
leave the source alone at daemon zero (the peak cuts did not, as first
drafted). The gate is shut most of the time at 0.6 and does nothing at 0.3;
it was kept as heard. The presets with daemon at 0.3 to 0.4 (exordium, unda,
pulsus, spelunca) now hear almost nothing of it; strepitus and chorus
daemonum chop.

## Audition (2026-10-15)

Every item passed, after four fixes made during the pass: the LFO sweeps
bipolar so they cover the whole knob (1.2, 2.2, 3.2, 3.5), daemon rebuilt
as cuts or gate (2.3), 3.1 plucking the tone (a held tone through the
delay comes back as itself), and 5.3's omen count brought up to the
probe's. The decisions:

- 3.6, the avalanche: kept where it is. At noon (316 ms, -50 dBFS) the
  noise is just starting, which is right.
- 5.3, omen's liveliness: kept. Wind & wave is lively and does not repeat.
- 6.2, golden or rhythmic taps: golden kept; the cloud is right.

vigilia and silentium were cut after the audition: not interesting enough,
and too like the others. That leaves thirteen, and no factory preset now
mixes prima with the tones or puts terra in parallel.

## Left out of v1

- The Agitation generator, the Strength/CV1 follower, the touch plates.
- A second set of taps or a stereo output: both instruments are mono.
- A Level control: the output is modular level, as on Bruxa.
