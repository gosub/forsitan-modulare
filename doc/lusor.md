# lusor

![lusor](../img/lusor.png)

**A generative pianist. It writes phrases for two hands and plays them, with
timing, loudness and pedal; you say how it plays, not which notes.**

*lusor* is Latin for a player, one who plays, at a game or on an instrument.
It does not make sound. It sends polyphonic pitch, gate and velocity, and a
pedal gate, to a piano module or to any polyphonic voice.

What it plays is made in layers: a form of phrases that end on cadences, a
harmony that moves towards each cadence, a figure in the left hand and a
melody in the right over the same chords. Then it is performed: the tempo
bends inside a phrase, phrases rise and fall in loudness, the melody leads
the accompaniment by a few milliseconds, the pedal is changed with the
chords. Nothing is sampled or learned from recordings: it is tables and
rules, and the same seed always gives the same piece.

## Quick start

1. Patch **v/oct**, **gate** and **vel** to a polyphonic voice (16 channels),
   and **sust** to its pedal input if it has one.
2. It is already playing: a tune over a broken-chord bass in C major.
3. Turn **style** for another kind of writing and **play** for another way
   of performing it. The display says which.
4. Turn **energy** and **artic**: you hear them on the next note. Turn
   **dens** and **reg**: you hear them from the next bar line.

## The panel

### The display

The first line is the style of writing and the performance style. The second
is the key: root, scale and key mode.

### What it plays

| control | what it does |
|---|---|
| **style** | The style of writing (below). A new style begins with the next phrase. |
| **play** | The performance style, eleven of them (below). |
| **root** | The tonic, C to B. |
| **scale** | Major (up) or minor (down). Which seven notes that means depends on the style: see the table. |
| **key** | *Strict* (down): every note is in the scale. *Harmonic*: chords and passing notes from outside it, at the rate **chrom** sets. *Free* (up): more of them. |

*Blues* in *strict* is held to its mode, which takes the major third from
its dominant chord; turn **key** to *free* and **chrom** up for the real
dominant sevenths and the blue notes.

In *pointillist* there is no key to be in or out of: **scale** picks one of
two sets of notes with no tonic to lean on, and **key** and **chrom** say
how often a note ignores the set, up to all twelve notes alike.

| style | what you hear | major / minor |
|---|---|---|
| chorale | four even voices, a chord on every beat | major / harmonic minor |
| sonatina | a tune over a broken-chord bass | major / harmonic minor |
| nocturne | a slow tune over wide rolled chords, pedal down | major / harmonic minor |
| waltz | three in a bar: a bass note, then the chord twice | major / harmonic minor |
| ballad | slow jazz: ninth chords, root then chord in the left hand, a light swing | major / harmonic minor |
| swing | medium jazz: a walking bass or short chords off the beat, long-short eighths | major / harmonic minor |
| modal | chords of fourths over a held bass note, one chord for a bar or more | mixolydian / dorian |
| minimal | no tune: a short figure in each hand, repeated, shifting against the other | major / natural minor |
| impression | ninth chords sliding in parallel under a five-note tune, pedal down | lydian / natural minor |
| stride | the left hand leaps between a low bass note and a chord on every beat, under a syncopated, lightly swung tune | major / harmonic minor |
| song | four chords round and round, one a bar: repeated chords in the right hand, the bass in octaves; it never cadences until it stops | major / natural minor |
| drift | no pulse to speak of: a few long, soft notes far apart, a low note when the chord changes, bars where the right hand is silent, pedal down | major / natural minor |
| pointillist | single notes far apart all over the keyboard, short ones and a few held, each at its own loudness; no tonal centre | whole-tone and one note more / octatonic |
| toccata | one unbroken line of fast notes passed from hand to hand: arpeggios, runs, a moving note against a repeated one; a full chord where the phrase ends | major / harmonic minor |
| blues | twelve bars round and round: a phrase, the same again, an answer; a boogie figure in the left hand, swung, a tune on five notes with gaps in it | mixolydian / natural minor |
| invention | two single lines: the right hand states a one-bar figure, the left answers with it a bar later, and so on by turns, a step higher or lower each time | major / harmonic minor |

| play | how it sounds |
|---|---|
| rigid | on the grid, one loudness a hand, no pedal |
| singing | the tune a little ahead and above, phrases that rise and fall |
| romantic | much rubato, much pedal, a long slowing into each close |
| nervous | detached, uneven, the beats pushed |
| contemplative | soft, slow into cadences, long breaths |
| laid back | the tune sits behind the beat |
| driving | everything slightly ahead of the beat, the beats marked, the tempo held |
| light | quiet, short and dry, the top voice brought out |
| heavy | loud, the bass brought out, chords rolled from the bottom up, the pedal down |
| hesitant | a small wait before the notes that matter: the long ones, the high one, the one after a leap |
| dramatic | a long climb to the phrase's peak, then suddenly soft |

### How it plays

| control | what it does |
|---|---|
| **dens** | Notes per beat. The right hand follows it in every style. The left hand chooses among the figures of its style: in **minimal**, **blues**, **swing** and **toccata** it moves a lot, in **waltz** and **chorale** hardly at all. |
| **energy** | Loudness, how far loud and soft are apart, and how often the chordal and climax textures come. |
| **vary** | How far the choices stray from the likely one. Low is plain, high is restless. |
| **reg** | Where on the keyboard: both hands up or down, an octave each way. |
| **bal** | Left hand against right. In the middle both play; fully left or right, one hand rests. |
| **rubato** | How much the tempo bends inside a phrase. At zero every note is on the beat grid. At full a note can be more than half a beat off the clock inside a long phrase; the phrase still ends on it. |
| **artic** | Short and detached at zero, as written in the middle, overlapping at full. |
| **chrom** | How much comes from outside the scale. Does nothing while **key** is strict. |
| **phrase** | Phrase length: two-bar phrases at zero, eight-bar ones at full. *Blues* is always in phrases of four bars, *song* of four or eight. |

### The jacks under the controls

Every knob and switch but **seed** has a jack right under it.

| jack under | what a voltage does |
|---|---|
| a plain knob (**dens**, **energy**, **vary**, **reg**, **bal**, **rubato**, **artic**, **chrom**, **phrase**) | Adds to the knob: 10 V is its whole travel, negative voltages turn it down. |
| **style**, **play** | Steps on from the knob's position: 10 V is the whole list. |
| **key** | Steps on from the switch: 5 V a step. |
| **scale** | A gate: while it is high you get the scale the switch does not show. |
| **root** | 1 V an octave, added to the knob, to the nearest semitone. |
| **tempo** | 1 V an octave around the knob: +1 V is twice as fast. Not used while **clock** is patched. |
| **run**, **rst** | The same as the button above: a gate for **run**, a trigger for **rst**. |

The display shows the style, the manner and the key as the jacks have made
them.

How soon a knob is heard depends on what it changes:

- **At once**, from the next note struck: how loud (**energy**, and **bal**
  between the hands), how long each note is held (**artic**) and how the
  tempo bends (**rubato**). **bal** turned all the way to one side silences
  the other hand at once too.
- **From the next bar line**: everything that changes which notes are
  written. The phrase being played is written again with the new setting
  and takes over there. That includes the rest of what **energy**, **bal**
  and **artic** do (chord tones under the tune, the pedal).
- **From the next phrase**, because a phrase is planned around them: a new
  **style**, a new **phrase** length, and a change of texture from
  **energy**.

### Time

| control | what it does |
|---|---|
| **tempo** | 30 to 240 beats a minute, when nothing is patched to **clock**. |
| **clock** | The jack under **seed**: an external clock. One pulse a beat, or 2, 4, 24 or 48 (menu). The tempo is the mean of the last eight pulses. |
| **run** | The lit button, or a gate on the jack under it: high plays, low stops and lets every key go. It resumes where it stopped. |
| **rst** | The button, or a trigger on the jack under it: every gate and the pedal go low at once and the piece starts again from its first bar. |
| **seed** | 1 to 99, each a different piece. Turning it resets. |

With a clock patched, lusor still plays rubato, but it cannot drift: it
meets the clock exactly where every phrase begins and at the bar line of
every phrase's last chord. Between those points it may be early or late by
a fraction of a beat. Set **rubato** to zero, or **play** to rigid, to keep every note on
the grid.

If the clock stops, lusor waits two beats, then lets every key and the pedal
go; it picks up again when the clock returns. If the cable is pulled it
carries on at the **tempo** knob.

### Outputs

| jack | what it carries |
|---|---|
| **v/oct** | Pitch, polyphonic, 0 V at middle C. |
| **gate** | 10 V while a key is down, polyphonic. |
| **vel** | Velocity, 0 to 10 V, polyphonic. |
| **sust** | The sustain pedal: 10 V while it is down. |
| **eop** | A trigger at the end of each phrase. |

All three polyphonic outputs always carry the number of channels set in the
menu (16 unless changed). A note's pitch and velocity are on the jacks one
sample before its gate rises. A new note takes the channel that has been
silent longest, so a voice's release is cut as late as possible; only when
every channel is in use does the oldest note give way. When the same key is
struck again its gate drops for a millisecond first.

The gates are the fingers only: a key held by the pedal has a low gate. A
voice with no pedal input will sound drier than the same notes on a piano.

## Context menu

- **Clock input**: 1, 2, 4, 24 or 48 pulses a beat.
- **Polyphony**: 4, 8, 12 or 16 channels. With fewer channels than notes,
  the oldest note is cut.
- **When run goes off**:
  - *Stop at once* (the default) silences everything the moment **run**
    goes off.
  - *Finish the current phrase* plays on to the end of the phrase under way,
    then stops.
  - *Finish at the answering phrase* does the same, and when that phrase
    ends on a question plays its answer too, so the stop falls on a close;
    never more than one phrase further.

  The run light is dim while it finishes. Turning **run** on again before
  the end cancels the stop; turned on after it, the next phrase begins.

## Patch ideas

- **Two voices.** Send the same outputs to a piano and, through a slew or a
  delay, to a pad: the pad follows the pianist.
- **Conducted.** A clock with swing or a tempo ramp on **clock**: lusor
  follows the conductor and still phrases against it.
- **Steered by the patch.** An envelope follower on **energy**, a slow LFO
  on **dens**: it plays more when the rest of the patch does.
- **A piece in sections.** **eop** into a sequencer's clock, the sequencer
  into **style** or **play**: a new manner every few phrases.
- **A section.** Use **eop** to switch something else every phrase: a filter
  setting, another sequence, the **root**.

## Notes

- Two lusors with the same seed and settings play the same piece.
- What it writes is measured by `test/lusor_probe`, the module by
  `test/smoke_lusor`. The design is in [design/lusor.md](design/lusor.md).
- Not built: separate outputs for each hand, a chord output and input,
  half pedalling.
