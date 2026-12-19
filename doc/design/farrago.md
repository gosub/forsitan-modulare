# farrago - design doc

Status: design v0.1, 2026-12-19. Nothing built yet. Written from the user's
idea of the same day: the processes set aside in `ideas.md` because each was
"a mode, not a module" become the engines of one strange multi-effect.

*Farrago* is Latin for mixed fodder, a mash of grains for cattle; Juvenal
calls his own book of satires "nostri farrago libelli". A hodgepodge, which
is what this module is on purpose.

## Goals and decisions

### Goals

- One stereo effect with many selectable engines and a fixed set of knobs
  whose meaning follows the engine, as in draen and locus.
- Collect the processes from the Erbe sweep (SoundHack), the CDP sweep
  (CDP8) and the sccode sweep that are worth hearing but not worth a panel
  of their own.
- Strange first. Every engine should do something a reverb, delay, chorus,
  filter or distortion in the library does not.

### Decisions taken

- **Spectral engines are in from the first version.** They are the most
  interesting of the candidates, so the shared spectral core (S0 in
  `ideas.md`) is built as part of this module, starting from medulla's
  `fft.hpp` and its overlap-add.
- **One audio input pair, no second source.** Only three candidates needed a
  B input (wavecycle interaction, spectral mutation, cross-convolution).
  They go to a separate module, commixtio, recorded in `ideas.md`.
- **Strange, not crooked, for now.** Familiar effects made odd (combs that
  never settle, a barber-pole frequency shifter, a slew distortion) are kept
  as a later bank; the engine interface must leave room for them. See
  "Later: the crooked bank".
- **No abstract engines.** The abstract originals left in `ideas.md`
  (ordo, plica, the Satan Maximizer, the dissonator) are not part of this
  module.
- **Licences.** CDP8 is LGPL-2.1-or-later and SoundHack's C sources are MIT
  (its Pd externals BSD-3), so their code may be ported into the plugin
  (GPL-3.0-or-later). The ideas taken from femifleming's sürialeuis and
  cirrostratus are taken as ideas only: most of that work is AGPL-3.0, and
  nothing there is ported. Where a licence does not allow porting, the
  process is written anew from its description.

### Non-goals

- Two-input processes (see commixtio in `ideas.md`).
- Standard effects: reverb, delay, chorus, phaser, EQ. perge already is the
  plugin's multi-effect of familiar processes.
- Multichannel output beyond stereo.

## The module's interface

### Controls and I/O

Laid out like locus, plus audio inputs and a HOLD.

| control | role |
|---|---|
| ENGINE | the engine, stepped; the name shows on the display |
| VARIANT | small knob under ENGINE, stepped, its range per engine; also in the menu |
| MIX | dry to wet, equal power; the dry path is delayed by the engine's latency |
| P1 to P4 | four engine knobs, names drawn in code and following the engine |
| CV + attenuverter | one pair per knob: MIX, P1 to P4 |
| HOLD | button and gate jack; what it does depends on the engine (freeze, learn, capture, reset) |
| IN L, IN R | R normalled to L |
| OUT L, OUT R | |

- **Pitch knobs.** Where a knob is a pitch (Hover's frequency, Bubbler's and
  Tune's root), its CV is 1 V/oct with the attenuverter at full.
- **Engine change** fades the wet path out over 10 ms, swaps, and fades the
  new engine in, as draen does; the dry path is untouched.
- **Width.** 16HP like locus if the two input jacks and HOLD fit, 18HP if
  not; decided at layout, through `panel_audit.py`.
- **Panel art.** The panel stands on a traced whole tree from J. C. Loudon,
  *Arboretum et fruticetum britannicum* (1844), from Wikimedia Commons,
  marked "No restrictions" there. It was the first candidate the user liked
  for locus, before Clusius's branch was chosen as cleaner. The trace is
  dense (about 1200 paths), so it may need thinning for NanoSVG and for the
  knobs to stay readable over it. The tracer is `gen_locus_plate.py`
  generalised to take a plate (file, crop, threshold, output) rather than a
  second copy of it; the plate number printed on the scan is cropped away.

### Context menu

- Variant (same as the knob).
- FFT size for the spectral engines: 1024, 2048 (default), 4096.
- HOLD input behaviour: Trigger or Gate, per the plugin's convention; each
  engine has its natural default.
- Wavecycle stereo, for the five wavecycle engines: **Per channel** (each
  channel cut at its own zero crossings, so the image drifts and widens) or
  **Linked** (cut at the mid's crossings, so both channels keep step).
  Default decided by ear on the first engine.

### Persistence

Engine, variant, FFT size, and anything an engine has learned that should
survive a reload (Imprint's two curves). Live buffers are not saved.

## DSP architecture

- **Engine interface** as in locus: name, variant count and names, the four
  knob names, `reset`, `control` once per 32-sample block, `process` per
  sample (time engines) or per frame (spectral engines), `latency()`.
- **Time-domain engines** run per sample on the stereo pair.
- **Spectral engines** share one STFT: Hann analysis, hop N/4, overlap-add
  resynthesis, latency N samples (about 43 ms at 2048 and 48 kHz). The
  engine sees magnitude and phase per bin, plus the instantaneous frequency
  where it asks for it (the phase-difference estimate of medulla's `pv.hpp`).
  Decisions about bins (which to keep, sustain, move) are taken on the mid
  and applied to both channels, so the stereo image holds.
- **Dry alignment.** MIX reads the dry signal through a delay equal to the
  current engine's latency, so mixing never combs. Changing FFT size
  changes the latency; the change happens under the engine-change fade.
- **No allocation on the audio thread.** Every buffer is sized for N = 4096
  and the longest time buffer (20 s for Deja vu's memory) at construction.

## Engine catalogue

Nineteen engines in three families. The knobs listed are a first sketch, to
be settled per engine when it is built. Sources point at `ideas.md` entries
(C = CDP sweep, E = Erbe sweep, SC = sccode sweep) and at the programs those
entries cite.

### Wavecycle (time domain, zero latency)

A wavecycle here is the stretch between two upward zero crossings, CDP's
"pseudo-wavecycle". These engines cut the signal at those points and treat
the pieces as units. Zero latency is not quite true: a cycle has to be
finished before it can be repeated, reversed or replaced, so the latency is
one group of cycles, bounded at 50 ms.

1. **Wavesets** (SC1; CDP `distort repeat`, `omit`, `reverse`, `shuffle`).
   Variants: repeat, omit, reverse, shuffle. Knobs: GROUP (cycles per unit),
   AMOUNT (repeats, or share omitted), CHANCE, MIN LENGTH.
2. **Reform** (CDP `distort reform`, `quirk`, `distshift`, `pitch`). Each
   cycle rebuilt: replaced by one of eight shapes of the same length and
   peak, samples raised to a power, alternate half-cycles swapped, or each
   cycle transposed at random. Knobs: SHAPE or POWER, GROUP, RANDOM, TILT.
3. **Fractal** (CDP `distort fractal`, `harmonic`, `telescope`, `average`,
   `replace`). Cycles folded into themselves: miniature copies superimposed,
   harmonics of the cycle added, a group squeezed into one cycle, averaged,
   or replaced by its strongest member. Knobs: GROUP, DEPTH, LEVEL, CHANCE.
4. **Splinter** (C5; CDP `bounce`, `shrink`, `splinter`). HOLD captures a
   segment, which repeats accelerating, decaying and shortening on every
   pass, like a dropped ball; the splinter variant works on a wavecycle
   group, so the repeats shrink into rising pitch. Knobs: COUNT, START GAP,
   SHORTEN, END LEVEL.
5. **Hover** (C6; CDP `hover2`). Over a live buffer, read forward and back
   from a zero crossing near LOCATION, then the same read inverted: every
   read is a symmetric, zero-centred cycle, so any input becomes a pitched
   oscillator with its own timbre. HOLD freezes the buffer. Knobs: FREQ
   (V/oct), LOCATION, FREQ RANDOM, LOCATION RANDOM.

### Time domain, other

6. **Header** (E5, perperam; SoundHack's codecs in `SoundFile/`). The wrong
   header: encode in one format and decode as another. Variants are the
   pairings: mu-law as A-law, A-law as mu-law, IMA ADPCM as mu-law, 16-bit
   byte-swapped, signed as unsigned, 8-bit as 4-bit ADPCM. Knobs: RATE (the
   sample rate the codec runs at, with a zero-order hold), BLEND between
   correct and wrong decode, ERROR (a bit flipped now and then in the
   stream), TONE.
7. **Bubbler** (E4; `+bubbler~.c`). Eight grains read from a delay line,
   each at the pitch of a random note of a chord, a random octave and a
   chance of reversal, written back into the delay through a resonant
   lowpass and an atan clip, so the transpositions stack on every pass.
   Variants are chord sets (major, minor, fifths, cluster, harmonic series),
   12-TET or just. Knobs: ROOT (V/oct), FEEDBACK, DENSITY, SPREAD (octaves
   and reversal). HOLD freezes the delay.
8. **Plane** (idea from roosvenster). L and R are the x and y of a point,
   as on a scope in XY mode, and the engine does geometry to that point:
   rotation (at a rate), mirroring across a turning axis, folding back into
   a circle or a square, snapping to a polygon's edges. On a mono input it
   first makes a y from a quarter-period-shifted copy (Hilbert pair), so the
   point draws a circle. Knobs: ANGLE or RATE, SIDES, FOLD, RADIUS.
9. **Self FM** (idea from zelfgesprek). The signal reads itself out of a
   short delay at a position it sets itself: the delay time is the input's
   own (smoothed) value. From a light shimmer to the sound tearing itself
   apart. Knobs: DEPTH, BASE TIME, SMOOTH, FEEDBACK.
10. **Loop hunter** (idea from lusjager). Autocorrelation over the last few
    seconds finds the stretch the sound most nearly repeats, and loops it,
    cut at matched zero crossings; it goes on hunting and jumps to a better
    loop when one turns up. HOLD keeps the current loop. Knobs: SEARCH (how
    far back), MIN and MAX LENGTH, RESTLESS (how readily it changes loop).

### Spectral (STFT, latency N)

11. **Accumulate** (C1; CDP `focus accu`, `superaccu`). Each band is held
    until louder data arrives in the same band: the spectrum fills with the
    sound's peaks and renews only where the input pushes harder. Variants:
    free, snap to 12-TET, snap to a chord of ROOT. Knobs: DECAY, GLIDE
    (+/- octaves per second, Shepard-like endless tails), ROOT (V/oct),
    THRESHOLD. HOLD clears.
12. **Arpeggiate** (C2; CDP `hilite arpeg`, `glisten`, `pluck`). A narrow
    band sweeps the spectrum with a waveform at a rate and plays the
    partials it touches, which sustain for a while. Variants: the eight arpeg
    modes, and glisten (bins split into N random sets, one set per step).
    Knobs: RATE (the sweep's tempo, sweeps per second), WIDTH,
    SUSTAIN, RANGE. HOLD resets the sweep to its start, so a clock into
    HOLD locks it to a tempo.
13. **Deja vu** (C4; CDP `selfsim`). Each frame is replaced by the most
    similar louder frame from the last MEMORY seconds: the sound dissolves
    into its own strongest moments. Knobs: MEMORY (to 20 s), SIMILARITY,
    REUSE (how many frames one loud frame may take over), LOUDNESS. HOLD
    stops the memory from taking new frames.
14. **Imprint** (E2; `+morphfilter~.c`, with spectralgate's learn as a
    variant). HOLD learns the input's average spectrum into curve A if MORPH
    is below half, into B otherwise; the sound is filtered by a morph of the
    two. Variants: filter, gate against the learned floor. Knobs: MORPH,
    DEPTH (bipolar: below zero removes what was learned), TILT, SMOOTH.
15. **Fold** (C13; CDP `specfold`, `strange invert`, `focus exag`). Bins
    moved, not reshaped: a band of the spectrum folded back on itself,
    turned upside down, randomised, or its peaks and troughs exaggerated.
    Knobs: LOW, HIGH (the band affected), AMOUNT, RANDOM.
16. **Sieve** (C13; CDP `blur scatter`, `blur suppress`, `hilite trace`).
    Keep or drop the N loudest partials, or N random blocks renewed at a
    rate. Knobs: COUNT, RATE, BLOCK SIZE, KEEP or DROP.
17. **Blur** (C10; CDP `blur drunk`, `blur weave`, `caltrain`). Time blurs
    among the recent analysis windows: a drunken walk, a repeating weave
    pattern, or only above a split frequency so the bass stays sharp. Knobs:
    RANGE (windows), STEP, SPLIT, PATTERN. HOLD freezes the window pool.
18. **Waver** (C8; CDP `strange waver`; and spectral warping, an idea from
    cirrostratus's MIRROR). The spectrum swings between its harmonic state
    and a stretched, inharmonic one, at a rate above a floor; the warp
    variant bends the frequency axis by a curve instead. Knobs: STRETCH,
    RATE, FLOOR, SHAPE.
19. **Ringing** (C11; CDP `speculate`). Spectral channels permuted step by
    step by change-ringing methods (Plain Bob first, Grandsire after), a
    step per RATE. Knobs: RATE (changes per second), CHANNELS (how many
    bands are bells), BAND WIDTH, BLEND. HOLD resets the method to rounds
    (the bells in their first order).

Tune (C9; CDP `tunevary`, `spectune`) was considered: without a poly V/OCT
input it is a fixed-chord spectral tuner, which Accumulate's snap variants
already cover. Reconsider if a poly input is added.

### Later: the crooked bank

Familiar effects made strange, kept out of the first version but planned
for: the engine interface must take them without change.

- **Barber pole**: a frequency shifter in a feedback loop, rising or
  falling without end (idea from cirrostratus).
- **Unsettled combs**: four feedback combs whose tuning keeps drifting and
  never settles (idea from kammen).
- **Inertia**: a distortion by slew, not by clipping (idea from traagheid).
- **Snap**: the timbre jumps to a new random setting at every attack (ideas
  from inzet and omslag).
- **Packets** (C7; CDP `phasor`): copies offset in time, each sliding in
  pitch inside every packet. Built as the twentieth engine; see below.
- **Pitch delay** (SoundHack `+pitchdelay`), Chebyshev and decimation:
  ordinary on their own, worth it only crossed with something.

## Phases

0. Skeleton: module, panel, engine interface, the dry delay and engine
   fade, Wavesets and Header (the two cheapest), `test/farrago_probe` and
   `test/smoke_farrago`.
1. The spectral core, with Fold and Accumulate on it; FFT size menu.
2. The other wavecycle engines: Reform, Fractal, Splinter, Hover.
3. The other spectral engines: Arpeggiate, Deja vu, Imprint, Sieve, Blur,
   Waver, Ringing.
4. Bubbler, Plane, Self FM, Loop hunter.
5. Manual (in Simplified Technical English, see below), audition, panel
   art.

## The manual: an experiment in Simplified Technical English

`doc/farrago.md` is written to ASD-STE100, Simplified Technical English, as
an experiment: no other manual in the plugin follows it. The main rules:

- Words from the STE dictionary, each in its approved sense only; technical
  names (engine and knob names, units) are allowed as such.
- Procedures (setting up an engine, patching HOLD) in the imperative, one
  instruction per sentence, at most 20 words.
- Descriptions at most 25 words a sentence, one topic a paragraph, at most
  six sentences a paragraph.
- Active voice, simple tenses, no `-ing` forms used as nouns or adjectives,
  articles kept, no phrasal verbs.
- Notes and warnings as such, before the step they apply to.

The audition (`test/audition/farrago.md`) keeps the plugin's own style.
After the manual is written, record what the rules cost and gave, to decide
whether other manuals should follow.

## Tests

`test/farrago_probe measure`, for every engine and variant:

- MIX at zero returns the input exactly (the dry delay matches the latency
  the engine reports).
- No NaN, no infinity, no output over 12 V on a sine, noise, impulses,
  silence and a full-scale square, with all knobs at both ends.
- The spectral core alone (an engine that changes nothing) reconstructs the
  input within -80 dB, at all three FFT sizes.
- Deterministic per seed.
- CPU per engine at 48 kHz, stereo, reported against a budget of 3% of one
  core.

`smoke_farrago` covers the module: engine sweeps under CV, menu changes,
HOLD both behaviours, save and reload with Imprint's curves.

## Open questions

Settled on 2026-12-19: wavecycle stereo is a menu item (above); one HOLD
jack is enough, since Arpeggiate and Ringing take their tempo from RATE and
use HOLD as a reset, so a clock into HOLD syncs them.

- The order of the ENGINE knob: by family as above, or with the spectral
  engines grouped by how violent they are.

## References

- Composers Desktop Project, release 8 sources:
  https://github.com/ComposersDesktop/CDP8 (LGPL-2.1-or-later).
- Tom Erbe, SoundHack sources and sh-pdexterns: https://github.com/tomerbe
  (MIT, BSD-3).
- Trevor Wishart, *Audible Design* (1994), for the wavecycle processes.
- femifleming, sürialeuis and cirrostratus: https://github.com/femifleming
  (ideas only, not code).
- `ideas.md`: the Erbe sweep (E), the CDP sweep (C), the sccode sweep (SC1),
  and S0, the spectral core.

## As built

Phase 0, 2026-12-19: the module, the core, Wavesets and Header, the probe
and the smoke test. Where it departs from the above:

- **HOLD behaviour** is one menu setting for the module, Gate by default,
  not a natural default per engine. Engines read both the held state and
  the press, so a reset-style engine (Arpeggiate, Ringing) uses the press
  whatever the setting.
- **Wavesets' latency** is exactly 2 x 25 ms (plus two samples): a unit is
  at most 25 ms, and with that much lookahead the end of the unit and of the
  next are always known when a unit starts, which Shuffle needs. Every
  variant but Repeat keeps the input's time exactly (with nothing to do it
  is the input, delayed, to the sample); Repeat plays a unit K times and
  then jumps to the unit under t - L.
- **No DC blocker on the wet path.** It cost Wavesets 0.23 V of error on a
  220 Hz sine (its phase shift) for nothing; Header, the one engine that
  makes DC, blocks its own wrong path.
- **Header's wrong path is level-matched** to the correct one by a 0.2 s
  follower (at most +12 dB): a wrong decode has no relation to the input's
  level, and before this the variants ran 10 to 20 dB hot. ERROR corrupts
  only the wrong path, because an ADPCM decoder fed one bad nibble drifts
  for good, and BLEND at zero should be the clean decode.
- **Panel art** is not there yet: the plain panel, the locus layout with
  IN L, IN R, HOLD (jack and lit button) and the outputs on the bottom row.

Phase 1, 2026-12-19: the spectral core (`src/farrago/spectral.hpp`),
Accumulate and Fold, the FFT size menu. Where it departs from the above:

- **The engine writes frequency, not phase.** Per bin and channel it gives
  a magnitude and a frequency, and says whether the phase is its own (a bin
  left where it was found, with its analysed phase) or runs on from the
  last frame at that frequency. With nothing to do every bin is its own,
  and the core is the input to 2 uV at all three sizes.
- **The fade-in waits for the new engine's latency.** An engine is silent
  for its latency after a reset, so a 10 ms fade over before that let the
  sound in at once (3.4 V steps on an FFT size change). The cost is a gap
  of the latency in the wet path on a change.
- **Pitch knobs** declare their span (`Engine::pitchSpan`); the module
  divides their CV by the span instead of 10 V, and lets them past 0..1.
  ROOT spans one octave, from C.
- **Accumulate's variants** are Free, Semitones, Major and Minor. The
  Shepard fade at the two ends (25 Hz and 16 kHz, an octave each) is on
  only while GLIDE moves, so a still spectrum keeps its bass and its top.
  HOLD clears on the press. Its level grows with DECAY: on drums at a long
  decay it runs about 6 dB over the input.
- **Fold's variants** are Fold (the band folded FOLDS times, continuous
  1 to 8), Invert (AMOUNT morphs from the band to its mirror, through the
  band collapsed on its centre at half), Shuffle (blocks of 4 bins at
  N = 2048, AMOUNT of them swapped, renewed at RATE) and Exaggerate (each
  bin against the mean of its neighbourhood, WIDTH wide, at the band's own
  energy). SCATTER is a per-bin offset that wanders. HOLD freezes the frame.
- **Header's blend is level-matched too**: signed read as unsigned is the
  right decode turned over at small levels, and BLEND half way cancelled
  11 dB. Every engine now sits within 6 dB of the input at its defaults,
  which farrago_probe checks.
- **CPU**: about 1% of a core for a spectral engine at N = 2048, against
  0.1 to 0.2% for Wavesets and Header; the atan2, sqrt and sincos per bin
  are most of it.

Phase 2, 2026-12-19: Reform, Fractal, Splinter, Hover. Where it departs
from the above:

- **`wavecycle.hpp`** holds the cutting and the reading of units, taken
  out of Wavesets: Wavesets, Reform and Fractal fill a unit each in
  `build()`, and say whether their units keep their length. Splinter and
  Hover are not unit engines: no latency, and Wavecycle stereo does not
  apply to them (Hover finds its crossings on the mid).
- **The engine order** is by family: the five wavecycle engines, Header,
  then the spectral ones.
- **Reform's knobs** are GROUP, the variant's value, RANDOM (spread of
  that value unit by unit, and how the changed units are drawn), SHARE.
  Shape works per cycle, keeping the positive and negative peaks and the
  down crossing; the five shapes are sine, triangle, square, ramp, click,
  crossfaded. Pitch is +/- an octave, each cycle read wrapped inside its
  own length with a 16-sample fade at its ends, so time is kept.
  Telescope's contraction is dropped: Average is it without losing time.
- **Fractal's knobs** are GROUP, layers / harmonics / blend, level / pick,
  CHANCE. A changed unit keeps its peak.
- **Splinter** adds its passes to the input. Bounce and Splinter take the
  last GAP at the press; Attacks takes the GAP after an attack, and counts
  the attack as the first fall, so the first echo is already SHORTEN x GAP
  long. The knobs are latched at the start.
- **Hover** has two variants, Mirror (hover2's read) and Forward (half a
  cycle forward then inverted, a step at each half, brighter). FREQ spans
  8 octaves from C1 at 1 V/oct. Every read is measured from the sample at
  its crossing, so a cycle starts at zero even where no crossing was found.

Phase 3, 2026-12-19: Arpeggiate, Deja vu, Imprint, Sieve, Blur, Waver,
Ringing. Where it departs from the above:

- **State that outlives a reload** is an Engine method set (stateSize,
  saveState, loadState, clearState), saved in the module JSON by engine
  name. Only Imprint uses it. Its curves are 64 log bands from 20 Hz to
  20 kHz, so they hold across FFT sizes and sample rates.
- **Arpeggiate's variants** are Up, Down, Up-down, Random (8 jumps a sweep:
  one a sweep left it on silence for seconds) and Glisten; CDP's eight
  arpeg modes became the four sweep shapes. A touched partial is the input
  while the band is on it, then held and decaying. Trim x2.8: only what
  the band touches sounds.
- **Sieve's** keep or drop became four variants with DEPTH as the fourth
  knob: a bipolar KEEP / DROP knob did nothing at its default.
- **Blur** keeps up to 2 s of frames (magnitudes and frequencies, about
  3 MB at 48 kHz); the weave patterns go forward one frame on average, so
  the walk weaves round the present.
- **Waver's STRETCH** runs 0.5 to 4 (1 at a third of the knob), so the
  default stretches.
- **Ringing** rings BELLS bands spread over WIDTH octaves from 100 Hz;
  each band is transposed whole (by ratio, so its harmonics stay) to the
  place of its bell. Plain Bob and Grandsire come round after 60 changes
  on 6 and 30 on 5, measured.
- **Deja vu** keeps 20 s of audio (8 MB at 48 kHz) and a description per
  frame (loudness, 24 band shape); a frame taken is analysed again from
  the audio. Frames under -70 dB are neither stored nor replaced.
- **CPU**: about 1% of a core for each spectral engine.

Phase 4, 2026-12-19: Bubbler, Plane, Self FM, Loop hunter; nineteen
engines. Where it departs from the above:

- **Bubbler** has no 12-TET / just choice: the chords are just. ROOT is a
  transposition of two octaves round the middle, at 1 V/oct. Grains last
  4 / DENSITY (at most 0.3 s, and 0.4 s of reading at their rate), start
  within the last half second, and the feedback path is a TPT lowpass at
  3 kHz, Q 2, then atan.
- **Plane** finds a mono input by L and R being equal in a block (a
  normalled R is L exactly). The steps are SIDES, then FOLD (drive and
  RADIUS), then RATE; the four variants are rotate or mirror by circle or
  square fold. HOLD stops the turning.
- **Self FM** has a fixed latency of 10 ms, the centre the read moves
  about, so at DEPTH 0 it is the input aligned with the dry path; BASE
  TIME became BIAS round it. Variants are what drives the read: Input,
  Output, Cross. DEPTH is unipolar (a bipolar one did nothing at its
  default).
- **Loop hunter** correlates a 64-sample RMS envelope, four lags a block
  (about 0.5% of a core), takes the shortest lag within 95% of the best
  score (above 0.3), refines it on the signal over 2048 samples within one
  envelope hop either side, and cuts at an upward crossing of the mid. The
  playing loop's score decays (0.5 to 20 s by RESTLESS), and a new one
  must beat it by up to 0.2.

After phase 4, 2026-12-19, on the user's ear (all the renders liked), a
round twenty:

- **Waver CV, Warp CV**: Waver's swing was a fixed internal LFO; the CV
  under RATE only changed its speed. The two variants make P2 the swing's
  position (0 the spectrum as it is, 1 the full STRETCH or BEND) so the
  jack drives it, and P4 a glide of up to 0.5 s.
- **Packets** from the crooked bank, as the twentieth engine (the user's
  pick, over a Risset rhythm): STREAMS 2 to 8, RATE 0.5 to 50 packets a
  second, SHIFT 0 to 12 semitones (unipolar, so the default slides),
  OFFSET to 0.5 s between first and last stream; variants Arch, Dip, Ramp,
  Alternate. Two Hann packets a stream overlapping by half, the streams
  staggered by 1/8 of a packet each; summed over the square root of the
  stream count. Mono output (no poly into pavo, as the idea had it).

Phase 5, 2026-12-19: the manual completed, the audition, the panel art.

- **Panel**: `tools/panels/trace_plate.py` is `gen_locus_plate.py` made
  general, a table of plates (Commons file, crop, a mask painted white over
  what is not the picture, threshold, potrace speck size, and a least area
  below which traced shapes are dropped). Loudon's figure 1045 is traced at
  1200 px wide with the figure number masked; 322 of 918 shapes are under
  0.08 mm² and go, which thins the hanging twigs without losing the tree.
  It fits the panel's width, so the crown starts under the display and the
  trunk stands behind the jacks. `gen_farrago_panel.py` slips it in above
  the background at `#303030`. When locus is rebased, its plate moves into
  the same table and `gen_locus_plate.py` goes (done when locus came
  into `next`, the trace path for path the same).
- **Audition**: 28 items, one an engine plus the module; ENGINE's labels are
  built from the engines at run time, so `modspec.py` learned to read a
  `configSwitch` whose labels are a variable, and the range is written out
  (`static_assert` against `kEngineCount`).
- **Manual**: procedures added (start an engine, HOLD, pitch CV, teaching
  Imprint, Waver from an envelope), and the panel's credit.

What STE cost and gave, for the decision on other manuals: it gave a manual
that is even (every engine the same shape: what it does, a knob table, a
variant table, HOLD last) and short sentences that read quickly on a
second visit; procedures as numbered imperatives are clearer than the
plugin's usual prose. It cost words where the sound has to be named: no
"-ing" forms and the approved senses push out the ordinary way to say
"smear", "wash" or "swirl", so the manual says what the engine does and
seldom what it sounds like, which the audition and the readme then carry.
No STE dictionary checker was run: the rules were kept by hand (sentence
lengths checked by script in the procedures), so it is STE in spirit, not
certified. A reasonable split: STE for procedures and control tables in
every manual, ordinary prose for the descriptions of sound.
