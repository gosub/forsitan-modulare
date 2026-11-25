# fides - design doc

Name: **fides** (Latin, plural *fides, fidium*: the strings of a lyre, and so
a stringed instrument; the same word as *fides*, faith). A physically modelled
piano: hammers, strings, dampers and a soundboard.

Status: design v0.2 (2026-11-25), not built. v0.1 was a brainstorm document
written outside the repo; this version narrows it after review. Its companion
is [lusor](lusor.md), a generative pianist; the two are independent modules
that happen to fit together.

## 1. What changed from v0.1

- **The neural paths are out.** Piano-SSM, DDSP-Piano and neural sample-based
  synthesis are research systems, not 32-note plugin engines; MAESTRO is
  non-commercial, which a GPL-3.0 plugin cannot carry, and the sample-based
  method needs a sample library anyway. Nothing in this design depends on a
  learned model. If one is ever reconsidered it starts from a listening test
  against a finished fides, not from the technology.
- **The goal is restated.** v0.1 asked that "a listener should hear a piano,
  not a synthesizer attempting to imitate a piano". That stays the bar for the
  default profiles, but it is the hardest target in physical modelling, and
  the module must be worth having even if it falls short. So fides has two
  halves of equal weight: a calibrated piano, and a piano that does what no
  sampled or commercial modelled piano does in a modular (section 3).
- **Calibration against real pianos** is now the core of the offline work
  (section 6): the profiles are fitted to an analysis of freely licensed
  recordings, not invented.
- **Keys, not voices.** Polyphony is modelled as 88 strings with state, not a
  pool of 32 voices (section 5).
- **Repository layout follows forsitan.** No separate CMake project: the
  engine is `src/fides/`, independent of Rack; the standalone renderer v0.1
  asked for is `test/fides_probe`; profiles are small data files in
  `res/fides/`. The binary profile format and the "a few MB per instrument"
  budget are dropped: a profile is a few thousand numbers.

## 2. References

- Chaigne, A., Askenfelt, A. (1994). *Numerical simulations of piano strings.
  I. A physical model for a struck string using finite difference methods.*
  JASA 95(2). (felt hammer, F = K x^p, parameter values across the keyboard)
- Smith, J. O., Van Duyne, S. A. (1995). *Commuted piano synthesis.* ICMC.
- Van Duyne, S. A., Smith, J. O. (1995). *Developments for the commuted piano.*
  ICMC.
- Bank, B., Sujbert, L. (2003). *On the nonlinear commuted synthesis of the
  piano.* DAFx-03.
- Bank, B., Avanzini, F., Borin, G., De Poli, G., Fontana, F., Rocchesso, D.
  (2003). *Physically informed signal processing methods for piano sound
  synthesis: a research overview.* EURASIP JASP 2003(10).
- Bank, B., Zambon, S., Fontana, F. (2010). *A modal-based real-time piano
  synthesizer.* IEEE TASLP 18(4).
- Rauhala, J., Välimäki, V. (2006). *Tunable dispersion filter design for
  piano synthesis.* IEEE SPL 13(5).
- Weinreich, G. (1977). *Coupled piano strings.* JASA 62(6). (two-stage decay,
  beating in unisons)
- Fletcher, H., Blackham, E. D., Stratton, R. (1962). *Quality of piano tones.*
  JASA 34(6). (inharmonicity, f_n = n f0 sqrt(1 + B n^2))
- Conklin, H. A. (1996). *Design and tone in the mechanoacoustic piano.* JASA
  99-100, parts I-III.

Perceptual references (listened to, not studied for code): Pianoteq,
Arturia Piano V, Synthogy Ivory II, Native Instruments Noire.

## 3. What fides is for

### 3.1 A calibrated piano

Three profiles at first, each a different instrument, not an EQ:

| profile | what differs |
|---|---|
| Concert Grand | long strings (low B), heavy hammers, rich soundboard, long two-stage decay, three-string unisons from the tenor up |
| Upright | shorter bass strings (higher B, the "upright" bass), smaller soundboard with fewer and higher modes, faster decay, more hammer noise |
| Felt | the upright with a felt strip between hammer and strings: much softer and lighter contact, low exponent, little high partial content, a muted thump |

Later candidates: Bright Grand, Vintage Upright, Honky-tonk (detuned
unisons), Una Corda (as a pedal on any profile, section 5.4), Prepared.

### 3.2 A piano that is a modular instrument

This is where fides is not another piano:

- **EXCITE in**: audio into the strings, in place of the hammer or beside it.
  A drum loop plays the keys that are held; a voice makes them ring.
- **BODY in**: audio straight into the soundboard. With the sustain pedal down
  and no key played, the piano is a resonator of 88 tuned strings: the old
  trick of shouting into an open piano. With lusor or a quantiser holding keys
  down silently, it becomes a resonator tuned to a chord.
- **BRIDGE out / BODY in as a send and return**: the string signal leaves at
  the bridge, goes through any chain, and comes back into the soundboard.
- **Physical controls past the real range**: a steel hammer, a hammer point
  at the middle of the string, inharmonicity times twenty, strings that never
  stop ringing. These are the "advanced controls" of v0.1, but they are
  offsets on a calibrated profile, so the default is always the piano.
- **Per-key CV**: hammer position and hardness as polyphonic inputs, one
  value per channel, read at the strike.

## 4. Engine

```
GATE/VEL/V/OCT ─> key state (88) ─> hammer force table ─┐
EXCITE in ──────────────────────────────────────────────┤
                                                        v
                                  strings (1-3 per key, coupled at the bridge)
                                     │          ^
                         dampers <───┤          │ sympathetic feed
                                     v          │
                              bridge sum ───> soundboard ─> stereo out
                                     │          ^
                               BRIDGE out    BODY in
```

### 4.1 Hammer: simulated offline, tabled at runtime

The hammer-string contact is nonlinear (Chaigne-Askenfelt: F = K x^p, with a
hysteresis term), and it is what makes velocity change the timbre and not
only the level: a faster hammer compresses the felt further, the felt is
stiffer there, the contact is shorter and the force pulse brighter. A gain
multiplier cannot do that.

But for a given note, profile and velocity the contact is deterministic, so
it does not need to run in real time. The offline generator simulates it with
a finite-difference string at high sample rate, records the force pulse, and
stores it on a grid (every key, or every few keys with interpolation, times
some 8-16 velocities). At runtime a strike reads two neighbouring pulses and
crossfades between them: this is Bank and Sujbert's nonlinear commuted
synthesis, and it costs a table read per sample during the few milliseconds
of contact.

The live hammer model is kept, and runs only when it has to: when a hammer
control is moved past the range the table covers, or when EXCITE is patched
in a mode that strikes from it.

A repeated strike on a string that is still moving is the normal case on a
piano (repeated notes, pedal), so the string state is never reset by a
strike; the pulse is added to whatever is there. The table is computed
against a string at rest, which is an approximation worth checking by ear in
phase 2.

### 4.2 Strings: waveguide or modal, decided by a bake-off

v0.1 chose digital waveguides. The alternative is modal synthesis of each
string (Bank, Zambon, Fontana 2010): one two-pole resonator per partial,
excited by the hammer pulse.

| | waveguide | modal |
|---|---|---|
| inharmonicity | dispersion allpass cascade, hard to tune in the bass (Rauhala-Välimäki) | exact by construction |
| per-partial decay | loop filter, a few parameters | free, each partial its own T60 |
| two-stage decay | needs coupled strings | per-partial pairs with a beating term |
| cost per string | low, flat with pitch | grows with partial count: 100+ in the bass, a dozen at the top |
| SIMD | little to gain | four partials per float_4, the first real SIMD target in the collection |
| sympathetic feed | a waveguide takes any input naturally | each resonator takes the input, also natural |
| EXCITE in | natural | natural |

A hybrid is possible too: modal in the bass where dispersion matters most,
waveguide above. The bake-off in phase 1 renders C2 and C4 both ways, at
the same set of velocities, measures CPU in the probe, and decides by ear
against the reference recordings.

Either way each key has one, two or three strings by register (single wound
strings in the low bass, pairs above, triples from the tenor up), slightly
mistuned against each other, coupled at the bridge (Weinreich), which gives
the beating and the double decay: a fast prompt sound and a slow aftersound.

### 4.3 Dampers

A released key brings its damper down: not a gate to silence but a strong,
frequency-dependent increase in loss that takes some tens of milliseconds to
settle, with a soft thud in the soundboard. The top of a real piano has no
dampers (roughly the top octave and a half, the exact point is per profile),
so those strings ring after release, which is part of the sound of fast
treble passages.

### 4.4 Soundboard

Two implementations, compared in phase 1:

1. **Commuted**: the soundboard and body response is a fixed linear filter
   after the strings, so it can be moved before them and folded into the
   hammer pulse table (Smith and Van Duyne). It is the cheapest and the best
   sounding attack: most of what makes a strike sound like wood is in that
   response.
2. **Modal**: a bank of resonators (frequency, damping, amplitude, coupling
   per mode), run once for the whole instrument. Needed for what the commuted
   form cannot do: BODY in, sympathetic resonance through the board, the
   damper thud, and a soundboard that is itself a control.

The likely answer is both: commuted for the attack and the near-field colour,
a small modal board (some tens of modes) for the shared resonance. Two output
taps on the board with different mode amplitudes give the stereo image, on
top of a per-key pan by pitch (player or audience perspective, a menu).

### 4.5 Sympathetic resonance

When strings are undamped (pedal down, or keys held silently) they pick up
the bridge signal. A full model feeds the bridge sum into every undamped
string: with the pedal down that is 88 keys, 200-odd strings. The cheap
version, which v0.1 asked for, feeds it into one light string per undamped
key (one waveguide or the first dozen modes, no unison, no hammer), and adds
their output to the board. Undamped keys that are already sounding are fed
too, at their own string.

## 5. Keys, not voices

### 5.1 The model

Rack's polyphonic cable carries 16 channels, but on a piano the number of
ringing strings is not the number of keys held: with the pedal down every
key struck keeps sounding. A pedalled passage can have forty strings alive
under four held keys. So fides keeps **88 key states** (string state, damper
position, last strike), and the 16 channels only say which keys are down and
with what velocity.

- A channel's gate going high strikes the key nearest to its V/OCT.
- Its V/OCT keeps tuning that string while the gate is high, smoothly and
  continuously, so microtonal and bent input works; the profile data (B,
  hammer table, damping) is read for the nearest key.
- Its gate going low releases the key: the damper falls unless the pedal is
  down or the key has no damper.
- Two channels on the same key strike the same string. That is what a piano
  does.

### 5.2 Budget

The budget is not a voice count but a sleep threshold: a string below about
-80 dB is put to sleep and costs nothing until it is struck or fed. If the
CPU ceiling is ever hit, the weakest string sleeps first. There is no voice
stealing in the usual sense.

### 5.3 Pedals

- **SUSTAIN** is a CV, read continuously: half pedalling lifts the dampers
  part way (less loss, not none).
- **SOSTENUTO** (later): holds the dampers up only for keys down when it was
  pressed.
- **UNA CORDA** (later): the hammer shifts, strikes two of three strings, and
  a softer part of the felt.

### 5.4 Mechanical noises

A real piano is not only strings: there is the key bottoming on the keybed,
the hammer return, the damper returning. These are short noises, recorded
here as part of the hammer table or as a small set of synthetic bursts,
scaled by velocity, with their own level control (default low but not zero).
Their absence is one of the things that makes a modelled piano sound
synthetic.

## 6. Offline work: analysis and profiles

### 6.1 Reference recordings

Two freely licensed piano sample sets serve as the reference:

- **Salamander Grand Piano** (Yamaha C5, CC BY 3.0, Alexander Holm).
- **University of Iowa Musical Instrument Samples** (Steinway, free to use
  without restriction).

Neither is distributed with fides. They are analysed, and only the fitted
numbers are kept: per key the inharmonicity B, the T60 of each partial (and of
the two stages), the beating rate between unison strings, and the spectral
envelope of the attack per velocity layer. Salamander's CC BY asks for
attribution, which the manual and the profile files carry. Any other set
used later goes through the same licence check first.

### 6.2 The research workspace

The analysis, the sample sets and any experiment that is not engine code live
in a separate research repository outside the plugin, where Python (always in
a venv) is fine. What crosses into this repo is a script's output: the
fitted parameter files, and the plots that justify them if they belong in
the manual.

### 6.3 The generator

The generator turns a profile description (string scaling, hammer mass and
stiffness across the keyboard, soundboard modes, damper reach, unison
mistuning) into the runtime data: hammer pulse tables, string parameters per
key, board modes. It runs against the same engine code the module uses, so it
is a mode of the probe (`test/fides_probe bake <profile>`), not a separate
program. Its output is `res/fides/<profile>.*`, checked in and reproducible
from the description and the fitted analysis numbers.

### 6.4 The profile file

Plain and versioned: a header (name, version, sample rate of the tables,
licence and attribution of the analysis it was fitted to), the per-key
parameters, the board modes, and the hammer tables as float32 (float16 if
that is transparent, measured). Expected size: hundreds of kB, not MB.
Loaded on a worker thread, swapped in through an atomic pointer, never read
from disk on the audio thread.

## 7. Controls and jacks (provisional)

**Main**: PROFILE, BRIGHTNESS (hammer hardness offset, which changes timbre
through the table, not a filter), DYNAMICS (velocity curve), RELEASE (damper
strength), RESONANCE (sympathetic feed), DETUNE (unison mistuning offset),
NOISE (mechanical noise level), LEVEL.

**Advanced** (offsets around the profile, free when at their centre):
hammer position, string stiffness, string damping, board damping, string
coupling, damper reach.

**Inputs**: V/OCT, GATE, VEL (poly); SUSTAIN; EXCITE, BODY (audio);
BRIGHTNESS, RESONANCE CV; later per-key HAMMER POS and HARDNESS (poly).

**Outputs**: L, R; BRIDGE (mono, the strings before the board).

Panel width is not fixed yet; a first guess is 20HP.

## 8. Tests and acceptance

- `test/fides_probe render --key 60 --vel 90 --dur 4 --profile grand` writes
  a WAV; the standard set is C2-C7 at velocities 30, 60, 90 and 120, per
  profile.
- `test/fides_probe measure` prints what can be measured, so it never goes
  in an audition: CPU per string and per key count (1, 8, 16, 32, 32 with the
  pedal, 32 with resonance), inharmonicity of the render against the
  profile's B, T60 per partial against the analysis, spectral centroid against
  velocity, peak level and DC.
- `test/smoke_fides`: no NaN, no denormal storm, silence after release with
  the pedal up, no allocation in process.
- The audition, `test/audition/fides.md`, is the A/B by ear against the
  reference recordings and the questions only a listener answers: does the
  attack sound like a hammer, does the bass sound like a grand or an upright,
  does a pedalled chord bloom.

The central criterion stands from v0.1: a listener should hear a piano.
It applies to the default profiles at the end of phase 2, and is a go/no-go.

## 9. Build order

0. **Analysis.** Reference sets into the research workspace; per-key B, T60s,
   beating and attack spectra out. Done when the fitted curves are smooth
   across the keyboard and match the published values (Fletcher, Conklin) in
   order of magnitude.
1. **Spike, timeboxed to about two weeks.** C4 only: tabled hammer, strings
   both ways, commuted board. A/B against the reference. Decides the string
   method. If C4 cannot be made to sound like a piano here, fides is redrawn
   around section 3.2 (the resonator and the prepared piano), which is worth
   a module on its own.
2. **One note across the range.** Register scaling, 1/2/3 strings, dampers,
   the C2-C7 set. Go/no-go on the central criterion.
3. **The key engine.** 88 keys, poly mapping, pedal, sleep, sympathetic
   resonance, the modal board, stereo.
4. **Profiles.** Grand, Upright, Felt, each calibrated on its own.
5. **The module.** Panel, controls, EXCITE, BODY, BRIDGE, menus, presets.
6. **Measure and audition**, then optimise what the measurements point at.

## 10. Open questions

- Is the hammer table, computed against a string at rest, good enough for
  repeated notes on a ringing string, or does the strike need the live model
  then?
- How many board modes before the sympathetic resonance stops sounding like
  a filter?
- Is 48 kHz enough for the top octave's partials without oversampling, or do
  the top keys need fewer partials and a brighter hammer to compensate?
- Felt: a separate profile, or a pedal on every profile (as on some
  uprights)?
