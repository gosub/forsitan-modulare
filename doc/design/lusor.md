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

## 12. Styles of writing beyond common practice

Added after step 1 was built and heard: five styles that are not classical,
and what the engine needed so that they are not the first four relabelled.
All hand-written, as in 6.4. Styles are named for what they do.

### 12.1 A harmony per style

Section 4.2 describes one harmony model. In the engine a style of writing
now brings its own **harmony**: its chord vocabulary, how readily each chord
follows another, what a cadence is made of (where it lands, what stands
before it, whether anything does), and the seven-note mode in force for each
SCALE setting. The walk through it is the same function for every style
(`src/lusor/harmony.hpp`); the tables are in `src/lusor/tables.hpp`. Two
kinds of vocabulary:

- **spelled out**, a chord list per scale with a transition table: the
  common-practice table of the first four styles, a jazz table, a minimal
  one;
- **stacked**, built on the seven degrees of the mode by taking every second
  degree (ninth chords) or every third (chords of fourths). These are in the
  mode by construction, and when the degree moves the shape moves with it,
  which is parallel motion without a rule for it. A few more chords are the
  same shapes shifted by semitones; those leave the mode.

| style | harmony | SCALE major / minor |
|---|---|---|
| chorale, sonatina, nocturne, waltz | common practice, as before | major / harmonic minor |
| ballad, swing | sevenths and ninths in falling fifths; ii always before the cadential V; the cadence bar ends on a turnaround dominant | major / harmonic minor |
| modal | chords of fourths moving by step, a chord for a bar or more, often over a tonic pedal; the cadence is the chord below the tonic rising to it | mixolydian / dorian |
| minimal | six chords that share notes with their neighbours, held for bars; no dominant before the last chord | major / natural minor |
| impression | ninth chords sliding by step in parallel | lydian / natural minor |

### 12.2 What STRICT means

The same thing for every style: every note played, and every tone of every
chord, belongs to the seven-note mode the style puts in force. For the jazz
styles that is the key's own scale, so STRICT jazz is diatonic sevenths and
ninths and nothing else. What each style adds outside STRICT, at a rate set
by CHROMATICISM:

- ballad, swing: secondary dominants, the tritone substitute and the altered
  dominant in place of the cadential V and of the turnaround, the borrowed
  minor subdominant and the dominant on the flat seventh; blue notes (a
  passing third, fifth or seventh played a semitone flat); a chromatic
  approach in the walking bass;
- modal: the tonic chord slipping a semitone up or down and back;
- minimal: two borrowed chords;
- impression: the tonic's shape a tone below, a minor third above and a
  major third below (exact parallels), and a whole-tone chord.

Scales stay seven notes throughout. A whole-tone or five-note scale as the
mode itself would need the degree arithmetic of the melody generalised; for
now the whole-tone colour is one chord outside STRICT and the five-note
colour is a weight on the melody's degrees (strong in impression, mild in
modal).

### 12.3 Swing and syncopation

Two different things, in two different layers.

**Swing is performance.** It is a number in the style: where in the beat the
off-beat eighth is played (0.56 for ballad, 0.645 for swing, a ratio of
about 1.3 and 1.8 to 1). The time map of 7.2 bends every beat by it before
anything else. Whole beats do not move, and the anchors of 7.2 are all on
bar lines, so the phrase still meets the clock exactly where it must. The
written layer stays in even eighths, as a lead sheet does.

**Anticipation is writing.** A melody note due on a beat may begin an eighth
early and be held over the beat, taking the eighth from the note before it.
The comping figures do the same with their last chord, which is already the
chord of the next bar.

### 12.4 The left hand

Three ways to voice a chord: *close* (the first four styles), *shell* (third
and seventh led by least motion, the ninth on top, over a root that a figure
may leave out), and *stack* (the chord's fourths in order, over its root or
over a pedal). A style can also ask for the upper tones in fixed order with
no voice leading: impression does, and that is what makes its chords slide.

New figures: root then shell; shells alone; two comping rhythms of rootless
chords with an anticipated last chord; two-feel; a pedal with fourths above
it; fourths as an arpeggio; an open wash (root, fifth, ninth, tenth and up);
parallel chords. Two are written by rule, not from a table: a **walking
bass** (the root when a chord arrives, a neighbour of the next root just
before it arrives, chord tones between) and the minimal style's **cell**.

### 12.5 The minimal style has no melody

Its right hand is a cell of up to six notes of the mode, drawn once for the
piece, repeated without a break. The process is additive: the cell is played
three notes long, then four, five, six, five, four, two bars at each length.
The left hand cycles its own cell of three, five or six notes of the chord.
Neither fits the bar at most lengths, so both shift against the beat and
against each other. The right hand's cell stays on the same notes while the
left hand changes the chord under it. DENSITY picks the note value. Form
still deals out phrases, but they are only where the chords may change:
nothing breathes at a phrase end.

### 12.6 What is counted

`test/lusor_probe measure` prints a table per style and checks the
properties each of these styles is meant to have and the first four are not:
time spent on chords of four or more tones, harmonic rhythm, roots falling a
fifth, the swing ratio of off-beat eighths, anticipated melody notes, perfect
fourths and parallel motion in left-hand chords, four-note figures just
heard, melody notes on five notes of the mode, a tonic pedal, a walking
bass; and outside STRICT, the share of substitutes, altered dominants,
out-of-mode chords and blue notes. Whether any of it sounds like the music
it is named for is the audition's question.

## 13. The module as built

Steps 2 and most of 3 of the build order: `src/lusor.cpp`, 14HP. Where it
departs from the sections above, this section is what was built.

### 13.1 Worker, blocks, scheduler

The worker thread is started in the module's constructor (not from
`process()`, and not with `imber_worker::startDetached`, which exists for
threads that must be started from the audio thread). It writes each phrase
into one of twelve preallocated blocks: the notes as played, sorted by time,
and the pedal changes. Two single-writer, single-reader queues carry block
numbers to the scheduler and back. The audio thread never allocates, frees
or locks; `test/smoke_lusor` counts its allocations.

The worker keeps the phrase under the playhead and, from one bar before it
ends, the next. Not earlier: the later a phrase is planned, the sooner a
change of style or phrase length is heard.

### 13.2 How soon a control is heard

Section 3 has the engine a bar or two ahead; as built it works a phrase at
a time (the cadence is planned first and the time map needs both ends), and
a phrase can be eight bars. Waiting that long for a knob was not acceptable,
and writing a bar at a time would have given up the planned cadence. So:

- when a control moves, the worker writes the current phrase **again from
  the same plan** (same length, cadence, texture and style of writing, the
  chords drawn from the same streams) and the scheduler changes over at the
  **next bar line**: notes written before it come from the old version, the
  rest from the new. The pedal is set to where the new version has it;
- what the plan fixes waits for the **next phrase**: the style of writing
  (it can change the metre), PHRASE LENGTH, and the texture ENERGY leans
  towards. A new style drops the period's pending second phrase, so it does
  not wait for the period to end.

The tempo is not a reason to rewrite: the rules that read it (melody lead,
jitter, the pedal change, all stated in milliseconds) take the tempo of the
moment the phrase was last written.

A third answer was added with the CV jacks (section 14.1): what is only a
matter of how a written note is played is applied by the scheduler as it
strikes the note, and is heard **at once**.

### 13.3 The clock

The scheduler only keeps the position in beats; every time in a block is
already in beats, bent by the phrase's time map. With CLOCK patched each
pulse sets the position to its place on the pulse grid, and between pulses
the position runs at the mean of the last eight intervals but never as far
as the next pulse. So phrase boundaries and cadence downbeats fall on their
pulse to the sample (7.2), a faster clock makes the position jump forward at
the pulse, and a slower one makes it wait. Section 7.3's retiming needs
nothing more: nothing is scheduled in seconds.

No pulse for two intervals and a twentieth of a second is a stopped clock:
every gate and the pedal go low, and the pause is not counted as a tempo
when the clock returns. A pulled cable hands over to TEMPO at the same
position; a cable patched with no clock running is silence until its first
pulse.

### 13.4 Channels

V/OCT, GATE and VEL always carry the menu's channel count (16 by default).
A note's pitch and velocity are set one sample before its gate. A new note
takes the free channel that has been silent longest; with none free, the
note that has been down longest gives way. The same key struck again goes to
the channel that holds it, after a millisecond with the gate low (7.4); any
channel whose gate was high within the last millisecond waits that long too.

### 13.5 The panel, and what is not on it

Sixteen HP since section 14.1. Three rows of six controls, each with its
jack right under it: STYLE, PLAY, ROOT, SCALE, KEY, PHRASE; DENSITY, ENERGY,
VARY, REG, BAL, TEMPO; RUBATO, ARTIC, CHROM, then SEED (a trimmer, over the
CLOCK jack), RUN and RESET (buttons, over their jacks). A display names the
style, the performance style and the key.

Still left off: separate outputs for each hand (six jacks), CHORD in and
out, ACTIVITY, and half pedalling (SUSTAIN is a gate). The engine side of
CHORD in is not written either.

## 14. The second set

Added after the first build was heard: jacks for the controls worth moving
from a patch, seven more styles of writing and six more performance styles.

### 14.1 Controls heard at once

An envelope follower on ENERGY that arrives a bar late is no use. So the
performance layer no longer hands the scheduler finished notes. A played
note carries what its time, length and loudness were worked out from: where
it is written, its small offset on the time map, its written length with
the two things a detached touch takes off it, and its velocity as a base
and a slope on ENERGY. Three small functions (`playedOn`, `playedOff`,
`playedVel` in `perform.hpp`) turn those into a time, a length and a
velocity; `perform()` calls them with the controls of the moment the phrase
was written, the scheduler with the controls of the moment the note is
struck. One law, two callers.

RUBATO works the same way through the time map, which now keeps its
deviations at full RUBATO and their bounds; `setRubato()` can be called on
a phrase that is playing, because the map's anchors do not depend on it.

What these controls change in the *writing* (chord tones under the melody
and the bass register for ENERGY, a resting hand for BALANCE, the pedal for
ARTICULATION) still arrives at the next bar line. The worker follows them
in steps of a twentieth, so a CV that never rests does not have the phrase
written again every few milliseconds.

### 14.2 Styles that are not figure and melody

The first nine styles are all a left-hand figure under a right-hand melody
(the minimal style swaps both for cells). Five of the new ones are not, and
have generators of their own in `own.hpp`, over the same plan and chords:

- **song** keeps the left-hand figures (octaves) and replaces the melody
  with the bar's chord repeated in a rhythm DENSITY picks;
- **drift**, **pointillist**, **toccata** and **invention** write both
  hands at once.

Where a style scatters notes (drift, pointillist), every place a note could
go has its own draw, made whatever DENSITY says, and the note is there when
the draw is under a threshold that only rises with DENSITY. So DENSITY
never takes a note away, by construction and not on average.

**Stride** and **blues** stay inside the old machinery: stride is two new
figures and four syncopated rhythm cells that only a style asking for them
draws; blues is a figure written by rule (boogie) under the ordinary
melody.

### 14.3 Forms other than the period

Two styles do not group their phrases in periods of two aimed at cadences
(`FormKind` in `tables.hpp`):

- **song** loops four chords, one a bar. A piece has two loops, one for its
  main idea and one for everything else. Nothing cadences until the piece
  ends, so the left hand's figure runs through every phrase's last bar.
- **blues** is choruses of twelve bars: three phrases of four, the first
  said twice (same material) and then answered. The chords come from where
  a phrase stands in its chorus, not from a walk. The last bar lands on the
  tonic and its second half leads on, so the answer still closes.

A cadence type is still planned for every phrase, because the module's
"finish at the answering phrase" reads it.

### 14.4 The motif

The first set had no motif: phrases of one material shared their opening
bars and nothing else. **Invention** has one: the rhythm of a bar and the
scale steps between its notes, drawn from the phrase's material. It is
stated by one hand, answered by the other a bar later, moved a step each
time it returns to the same hand, sometimes turned upside down, and fitted
to the chords it falls on (a note due on a beat moves a step to a chord
tone; a note outside the chord is left by step). The other styles still do
not have one; this is where to take it from.

### 14.5 No tonal centre

**Pointillist** needed STRICT to mean something. Two seven-note sets stand
where the scale does (the whole-tone scale and one note more; seven notes
of the octatonic), so the rule "every note is in the set" holds unchanged,
and HARMONIC and FREE are how often a note ignores the set. Its chords are
three-note stacks of fourths on the set's degrees: they are there for the
pedal and the form, the notes are not built from them.

### 14.6 Performance styles

Six new weights on a performance style, zero in the first five: every note
ahead of or behind the beat; the melody brought out; the bass brought out;
chords of three notes and more rolled from the bottom up, both hands as one
chord; a wait before the notes that matter (a long melody note on a strong
beat, one reached by a leap, the phrase's highest), which everything struck
with them shares; and a loudness that climbs through the phrase and drops
after its peak. A note may now be up to a fifth of a beat late; the bound
on how early it may be, which is the scheduler's lookahead, is unchanged.
