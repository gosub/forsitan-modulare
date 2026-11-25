# lusor - design doc

Name: **lusor** (Latin: a player, one who plays, at a game or on an
instrument). A generative pianist: it plays phrases, chords and two
independent hands as polyphonic CV, and the user steers its behaviour rather
than its notes.

Status: design v0.2 (2026-11-25), not built. v0.1 was a brainstorm document
written outside the repo; this version narrows it after review. Its companion
is [fides](fides.md), a modelled piano; the two are independent modules that
happen to fit together (lusor plays any voice, fides is played by any
sequencer).

## 1. What changed from v0.1

- **No flat Markov chain over notes.** A Markov model of piano notes wanders:
  it knows nothing of harmony or phrase, and Markov sequencers are already
  plentiful in the library (`ideas.md` lists them as saturated). v0.2 is a
  hierarchy of small models, each over the right alphabet (section 4).
- **The performance model needs no data.** Expression comes from the KTH
  rule system for musical performance (section 5), whose rule weights map
  almost one to one onto the controls v0.1 already named. The composer/
  performer split of v0.1 falls out of this: *what* is learned from scores,
  *how* is rules.
- **Scores, not performances, as training data.** Scores by composers long
  dead are public domain as works; the editions still need checking, but
  that is a much smaller problem than recorded performances (section 6).
- **No real performers on the panel.** "Glenn Gould" or "Horowitz" as a
  model raises personality and trademark questions, and a table trained on a
  few hours of one pianist does not sound like that pianist: the label would
  promise what the module cannot do. Styles are named for what they do.
  Composer names are replaced by genres for the same reason (section 6.3).
- **New outputs**: SUSTAIN, per-hand outputs, the current chord, and a chord
  input (section 8).
- **Repository layout follows forsitan**: engine in `src/lusor/`, independent
  of Rack; `test/lusor_probe` is the standalone generator v0.1's phase 1 asked
  for; tables in `res/lusor/`. Training code lives in a separate research
  workspace, not in the plugin repo.

## 2. References

- Friberg, A., Bresin, R., Sundberg, J. (2006). *Overview of the KTH rule
  system for musical performance.* Advances in Cognitive Psychology 2(2-3).
  (Director Musices: phrase arch, duration contrast, melodic charge, final
  ritard, and their weights)
- Pachet, F. (2003). *The Continuator: musical interaction with style.*
  Journal of New Music Research 32(3). (variable-order Markov over music, and
  its limits)
- Lerdahl, F., Jackendoff, R. (1983). *A Generative Theory of Tonal Music.*
  (grouping and metrical structure, for the form layer)
- Huron, D. (2006). *Sweet Anticipation.* (expectation, cadence, and why
  local statistics without form sound aimless)
- Rohrmeier, M. (2011). *Towards a generative syntax of tonal harmony.*
  Journal of Mathematics and Music 5(1). (harmony as degrees with functional
  structure)

Datasets considered in v0.1, kept for research only (section 6): ATEPP,
ASAP, PianoCoRe, MAESTRO.

## 3. Shape of the engine

```
             seed ─> one RNG stream per layer
                         │
  PHRASE LEN ─> FORM (phrases, cadences, repeat / contrast)
                         │  bar-level plan
  KEY, MODE ──> HARMONY (degrees: I, ii7, V/V, bVI ...) ─> CHORD out
  CHORD in ───┘          │  chord per beat or bar
  BALANCE, ENERGY ──> LEFT HAND (figures)   RIGHT HAND (melody)
                         │                      │
                         └──── score events ────┘   (time in beats, no expression)
                                    │
  RUBATO, ARTIC, ENERGY ─> PERFORMANCE (KTH rules) ─> pedal, timing, velocity, length
                                    │
                    worker thread, one to two bars ahead
                                    │  event ring buffer
  CLOCK ────────────────────> SCHEDULER (audio thread) ─> V/OCT GATE VEL SUSTAIN ...
```

The layers above the scheduler run on a worker thread, a bar or two ahead of
the playhead, and write timed events into a preallocated ring buffer. The
audio thread only reads the buffer and drives the jacks. The worker is started
with `imber_worker::startDetached`, since a thread started from `process()`
inherits the audio thread's real-time priority.

## 4. What to play: the hierarchy

Each layer is small, works over its own alphabet, and samples from
distributions that the controls and constraints reshape before sampling
(v0.1's rule: influence the probabilities, do not filter the output).

### 4.1 Form

Phrases of 2, 4 or 8 bars (PHRASE LENGTH skews the choice), grouped into
periods: antecedent and consequent, statement and repeat, contrast and
return. Each phrase ends on a cadence type (half, authentic, deceptive), and
the cadence is planned when the phrase starts, so harmony and melody can aim
at it. This is the layer v0.1's "musical states" pointed at; v0.2 makes it
the top of the plan rather than a state beside the notes.

The phrase states of v0.1 survive as the texture a phrase is given: melody
and accompaniment, arpeggio, chordal, repetition, rest, climax. ENERGY moves
the choice toward climax and chordal texture, and the form places the climax
in the second half of a period, not anywhere.

### 4.2 Harmony

A variable-order Markov model over **scale degrees with quality** (I, IV,
ii7, V7, V/V, bVI ...), conditioned on the position in the phrase and the
cadence it is heading for. Because degrees are relative to the key, the
model is transposition invariant by construction: the key is applied below,
which settles v0.1's section 3.4 without a separate normalisation step.

The key constraint modes become weights on this model:

- **STRICT**: only diatonic degrees, and notes in the scale.
- **HARMONIC**: secondary dominants, modal mixture and chromatic passing
  notes allowed, at the rates the model learned.
- **FREE**: the key is a pull, not a fence; chromaticism can leave it for a
  while.

CHROMATICISM is a continuous weight on the non-diatonic part of both the
harmony model and the melody's pitch prior.

The chord vocabulary and voicings are shared with **interea**, which already
builds chords from a quality, a voicing and an inversion.

### 4.3 Left hand: figures

Accompaniment is learned as **figures**: a rhythm over chord members, such as
the Alberti bass (1-5-3-5), broken octaves, a bass and a chord, block chords,
waltz, stride, rolled arpeggios across two octaves. A figure is chosen per
phrase or per bar (with a strong tendency to keep it), and instantiated on
the current chord with voice leading that keeps the hand within a span of
about a tenth. REGISTER and ENERGY move the bass's octave and the figure's
density.

### 4.4 Right hand: melody

A variable-order Markov model over **intervals and rhythmic values**,
conditioned on the beat strength, the current chord (chord tones are
favoured on strong beats, non-chord tones prepared and resolved on weak
ones), and a contour target for the phrase (rise to the climax, fall to the
cadence). Chords in the right hand are melody notes with added chord members
below, at a rate set by ENERGY and the texture.

The two hands are coordinated because they read the same chord and the same
phrase plan, not because one listens to the other. LEFT/RIGHT BALANCE shifts
the activity between them: more notes and more prominence to one hand, down
to one hand resting.

### 4.5 Randomness and reproducibility

Each layer has its **own RNG stream** derived from the seed. Turning a knob
that governs one layer changes that layer only: with the same seed, raising
DENSITY changes the melody's rhythm but not the chord progression. Identical
seed, tables, parameters and clock input give identical output. VARIATION is
the sampling temperature, applied per layer.

## 5. How to play it: the performance layer

The score events from section 4 have times in beats and no expression. The
performance layer applies a set of KTH rules, each with a weight:

| rule | effect | control |
|---|---|---|
| phrase arch | crescendo and accelerando into the middle of a phrase, the reverse out of it | RUBATO (timing), ENERGY (dynamics) |
| final ritard | slowing into the last cadence of a period | RUBATO |
| duration contrast | short notes shorter and softer, long notes longer | ARTICULATION |
| melodic charge | notes far from the chord, or the key, get more weight | ENERGY |
| punctuation | small breath between melodic groups | ARTICULATION |
| leap articulation | a gap before a large leap | ARTICULATION |
| melody lead | the melody slightly ahead of the accompaniment, and louder | BALANCE |
| legato / staccato | overlap or gap between consecutive notes | ARTICULATION |

**Pedalling** is part of this layer: the pedal is lifted just after each
chord change and pressed again (syncopated pedalling), held through arpeggio
textures, kept off in staccato ones. It drives the SUSTAIN output.

Performance **styles** are presets of rule weights, named for what they do:
*rigid*, *singing*, *romantic*, *nervous*, *contemplative*. The panel's
controls are offsets on the selected style.

## 6. Data

### 6.1 What can be shipped

lusor is GPL-3.0, which permits commercial use, so nothing it ships can come
from a non-commercial licence. That rules out tables trained on MAESTRO (CC
BY-NC-SA) and, until checked, on any dataset of transcribed performances:
ATEPP and ASAP draw on recordings and scores whose terms must be read one by
one, and PianoCoRe likewise. These stay in the research workspace, for
analysis only.

### 6.2 Scores

The works of Bach, Mozart, Beethoven, Schubert, Chopin are public domain;
an edition or encoding can still carry its own licence, so each source is
checked before use. Candidates: the Mutopia Project (mostly public domain or
CC BY / CC BY-SA, per piece), KernScores and the music21 corpus (per-file
terms, to verify). Every table records its sources and licences in its
header and in `res/lusor/SOURCES.md`.

Preprocessing runs in the research workspace in Python (always in a venv):
parse the score, separate the staves into hands (scores already mark this,
which is a reason to prefer them over performances), extract key, metre and
bar positions, label harmonies as degrees, segment figures, and count.

### 6.3 Styles of writing

A trained table is named after what it was trained on as a genre, not after
the person: *Chorale*, *Invention*, *Sonatina*, *Waltz*, *Nocturne*,
*Mazurka*. "Chopin" would promise Chopin; "Nocturne" promises a texture,
which the hierarchy can deliver.

### 6.4 The first table is hand-written

Phase 1 needs no corpus: the harmony model starts from a hand-written
common-practice table (the functional progressions of any harmony textbook),
the figures from a dozen hand-coded patterns, the melody from a small rule
set. This proves the hierarchy and the scheduler before any training, and it
stays as the default style if the trained ones do not beat it by ear.

### 6.5 A neural model, later

For fides a neural model runs at audio rate and costs too much. lusor runs at
event rate, around ten events a second, on a worker thread with a bar of
lookahead, so a small recurrent or transformer model of a few MB would be
cheap. It is not in this design; the obstacle is the data, not the CPU.

## 7. Time

### 7.1 Clock and internal tempo

CLOCK sets the tempo; its resolution is a menu setting (1, 2, 4, 24, 48
PPQN) and the beat period is the mean of the last eight clock
intervals (as on vates and artifex). With CLOCK unpatched an internal tempo
knob runs it, so lusor plays on its own. RUN and RESET as usual.

### 7.2 Rubato against a clock

Rubato means leaving the clock, and a clocked module must not drift from the
rest of the patch. The rule: inside a phrase lusor may move away from the
clock (the time map is a smooth warp of the beat grid), but the warp is
anchored to the identity at phrase boundaries and at the downbeat of each
cadence. The clock is the conductor, not a metronome.

### 7.3 Playing ahead of the clock

Some deviations are negative: the melody lead, an anticipation, a rolled
chord whose top note falls on the beat. These need the next beat's time
before it arrives. The scheduler predicts it from the tempo estimate and the
lookahead buffer; if the clock changes tempo abruptly, pending events are
retimed against the new estimate. Negative deviations are bounded (a fraction
of a beat), so a stopped clock leaves nothing more than that already played.

### 7.4 Gates

A note repeated on the same pitch while its gate is still high gets a gap of
at least a millisecond, or a Rack voice downstream will not retrigger. Overlap
from legato keeps both gates high on different channels.

## 8. Controls and jacks (provisional)

**Musical**: STYLE OF WRITING (table), PERFORMANCE STYLE (rule preset), ROOT,
SCALE, KEY MODE (strict / harmonic / free).

**Behaviour** (each with CV): DENSITY, ENERGY, VARIATION, RUBATO,
ARTICULATION, REGISTER, CHROMATICISM, PHRASE LENGTH, BALANCE.

**Utility**: SEED, RESET, RUN, TEMPO (when CLOCK is unpatched).

**Inputs**: CLOCK, RESET, RUN; ROOT (V/oct, nearest semitone), SCALE; CV for
the behaviour controls; **CHORD in** (poly V/oct: when patched, lusor follows
an external progression and the harmony layer only voices it; this is the
cheap form of v0.1's "interactive" future mode).

**Outputs**:

| output | what |
|---|---|
| V/OCT, GATE, VEL | both hands, poly, consistent channels |
| LH V/OCT, GATE, VEL | left hand only |
| RH V/OCT, GATE, VEL | right hand only |
| SUSTAIN | pedal gate, or 0-10 V for half pedalling |
| CHORD | current chord, poly V/oct |
| EOP | trigger at the end of each phrase |
| ACTIVITY | 0-10 V, events per beat smoothed |

The panel may not carry every behaviour CV jack; the engine supports all of
them. Channel allocation follows the outputs: up to 16 channels on the mixed
output, the hand outputs with their own channel counts, reuse before
stealing, and stealing the oldest released note first. RESET ends every gate
at once.

Width: a first guess is 20HP.

## 9. Tests and acceptance

- `test/lusor_probe gen --seed N --bars 64 --style chorale` writes a MIDI
  file, for listening on any synth, and later through fides.
- `test/lusor_probe measure` prints what can be counted: key compliance in
  strict mode (must be 100%), pitch range per hand, events per beat against
  DENSITY, velocity spread against ENERGY, timing deviation against RUBATO,
  phrase length distribution, drift from the clock at phrase boundaries (must
  be zero), identical output for identical seed, CPU of the worker and of
  the scheduler.
- `test/smoke_lusor`: no stuck gate after RESET, a stopped clock, a removed
  clock cable, or a style change mid-phrase; no allocation on the audio
  thread.
- The audition, `test/audition/lusor.md`, asks what only a listener can
  answer: does a phrase end, do the hands sound like one pianist, does a
  minute hold attention, are two styles of writing told apart with the same
  performance style, and two performance styles with the same table.

The MVP criteria of v0.1 stand (section 13 there), with two additions: the
phrase anchoring of 7.2 and the per-layer reproducibility of 4.5.

## 10. Build order

1. **Engine with hand-written tables.** Form, harmony, figures, melody,
   KTH rules, all in `src/lusor/`, driven by `test/lusor_probe` writing MIDI.
   Done when a two-minute render in strict major sounds like someone playing,
   not like notes.
2. **The module.** Worker, ring buffer, scheduler, clock and internal tempo,
   the outputs, RESET, SEED; DENSITY, VARIATION, REGISTER first.
3. **Expression on the panel.** RUBATO, ENERGY, ARTICULATION, BALANCE,
   performance styles, SUSTAIN out, CHORD in and out.
4. **Trained styles of writing**, from scores, in the research workspace;
   each shipped only if it beats the hand-written table by ear and its
   sources are clean.
5. Later: modulation between keys, CV root and scale changes on phrase
   boundaries, two lusors in duet sharing a chord, a small neural melody
   model.

## 11. Open questions

- Is the hand-written harmony table enough to tell styles apart once the
  figures and the rules change, so that training can wait?
- Should CHORD in take over the form layer too (phrase ends where the chord
  changes), or only the harmony?
- Half pedalling: a 0-10 V SUSTAIN suits fides; does a gate-only voice
  downstream need a separate gate output?
- How far can a phrase's warp go before an external sequencer patched to the
  same clock sounds out of time against it?
