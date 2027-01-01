# lusor

![lusor](../img/lusor.png)

**lusor is a pianist. It writes music for two hands and plays it, with timing,
loudness and pedal. You select how it plays. You do not select the notes.**

*lusor* is Latin for a player, of a game or of an instrument.

The module makes no sound. It sends polyphonic pitch, gate and velocity, and a
pedal gate. Connect them to a piano module or to a polyphonic voice.

The module writes the music in this order:

1. The form: phrases that end on a cadence.
2. The harmony, which moves to each cadence.
3. A figure for the left hand and a melody for the right hand.
4. The performance: the tempo moves, the loudness rises and falls, the melody
   plays a little before the other notes, and the pedal changes with the chords.

The module uses tables and rules. It uses no recordings and no machine
learning. The same seed always gives the same music.

## Quick start

1. Connect **v/oct**, **gate** and **vel** to a polyphonic voice with 16
   channels.
2. If the voice has a pedal input, connect **sust** to it. The module plays
   immediately: a melody in C major with broken chords in the bass.
3. Turn **style** to select a different type of music.
4. Turn **play** to select a different way to play it. The display shows the
   two names.
5. Turn **energy** and **artic**. You hear the change on the next note.
6. Turn **dens** and **reg**. You hear the change from the next bar.

## The panel



### The display

The first line shows the style and the performance style. The second line shows
the key: root, scale and key mode.

### What it plays

| control | function |
|---|---|
| **style** | The type of music (refer to the table below). A new style starts at the next phrase. |
| **play** | The performance style. There are eleven (refer to the table below). |
| **root** | The root note, from C to B. |
| **scale** | Major (up) or minor (down). The notes of the scale change with the style (refer to the table below). |
| **key** | *Strict* (down): all notes are in the scale. *Harmonic* (center): some chords and notes are not in the scale. **chrom** sets how many. *Free* (up): more notes are not in the scale. |

Note: with **key** on *strict*, *blues* has no major third in its dominant
chord. For the usual blues sound, set **key** to *free* and turn **chrom** up.

Note: *pointillist* has no key. **scale** selects one of two sets of notes.
**key** and **chrom** set how frequently a note is not in the set.

| style | what you hear | major / minor |
|---|---|---|
| chorale | Four equal voices. A chord on each beat. | major / harmonic minor |
| sonatina | A melody above broken chords. | major / harmonic minor |
| nocturne | A slow melody above wide chords. The pedal is down. | major / harmonic minor |
| waltz | Three beats in a bar: one bass note, then the chord two times. | major / harmonic minor |
| ballad | Slow jazz with ninth chords. The left hand plays the root, then the chord. Light swing. | major / harmonic minor |
| swing | Medium jazz. A walking bass, or short chords between the beats. Long and short eighth notes. | major / harmonic minor |
| modal | Chords of fourths above a long bass note. One chord for one bar or more. | mixolydian / dorian |
| minimal | No melody. Each hand repeats a short figure, and the two figures move against each other. | major / natural minor |
| impression | Ninth chords that move in parallel below a melody of five notes. The pedal is down. | lydian / natural minor |
| stride | The left hand plays a low note, then a chord, on each beat. The melody is syncopated, with a light swing. | major / harmonic minor |
| song | Four chords that repeat, one in each bar. The right hand repeats the chords, and the bass plays octaves. There is no cadence until the music stops. | major / natural minor |
| drift | Almost no beat. Some long, soft notes, far apart. A low note when the chord changes. In some bars the right hand is silent. The pedal is down. | major / natural minor |
| pointillist | Single notes across the full keyboard, far apart. Most are short. Each note has its own loudness. | whole-tone and one more note / octatonic |
| toccata | One line of fast notes that goes from hand to hand. A full chord at the end of the phrase. | major / harmonic minor |
| blues | Twelve bars that repeat: a phrase, the same phrase, an answer. The left hand plays a boogie figure with swing. The melody has five notes. | mixolydian / natural minor |
| invention | Two single lines. The right hand plays a figure of one bar. The left hand answers one bar later. Then the figure starts one step higher or lower. | major / harmonic minor |

| play | how it sounds |
|---|---|
| rigid | On the beat. Each hand has one loudness. No pedal. |
| singing | The melody is a little early and louder. The phrases rise and fall. |
| romantic | The tempo moves much. Much pedal. The music slows down at the end of each phrase. |
| nervous | Short, irregular notes. The beats are early. |
| contemplative | Soft. Slow at the cadences, with long pauses. |
| laid back | The melody is later than the beat. |
| driving | All notes are a little early. The beats are strong, and the tempo is constant. |
| light | Quiet, short and dry. The highest voice is louder. |
| heavy | Loud, with a strong bass. The chords start from the lowest note. The pedal is down. |
| hesitant | A short wait before the important notes. |
| dramatic | The loudness rises slowly to the peak of the phrase. Then the music is suddenly soft. |

### How it plays

| control | function |
|---|---|
| **dens** | The number of notes in each beat. The right hand follows it in all styles. The left hand follows it well in **minimal**, **blues**, **swing** and **toccata**, and very little in **waltz** and **chorale**. |
| **energy** | The loudness, the difference between loud and soft, and how frequently the full chords come. |
| **vary** | How unusual the notes are. Low values give simple music. High values give restless music. |
| **reg** | The position on the keyboard. It moves the two hands up or down by a maximum of one octave. |
| **bal** | The balance of the left hand and the right hand. At the center, the two hands play. At each end, one hand is silent. |
| **rubato** | How much the tempo moves in a phrase. At zero, each note is on the beat. At the maximum, a note can be more than half a beat early or late. The phrase always ends on the beat. |
| **artic** | The length of the notes. At zero, they are short. At the center, they have the written length. At the maximum, they overlap. |
| **chrom** | How many notes are not in the scale. It has no effect when **key** is strict. |
| **phrase** | The length of the phrases, from two bars to eight bars. *Blues* always has four bars. *Song* has four or eight. |

### The jacks under the controls

Each knob and switch has a jack immediately below it. **seed** does not have
one.

| jack below | what a voltage does |
|---|---|
| **dens**, **energy**, **vary**, **reg**, **bal**, **rubato**, **artic**, **chrom**, **phrase** | Adds to the knob. 10 V is the full range. A negative voltage turns the knob down. |
| **style**, **play** | Moves from the position of the knob. 10 V is the full list. |
| **key** | Moves from the position of the switch. 5 V is one step. |
| **scale** | A gate. While it is high, the module uses the other scale. |
| **root** | 1 V for each octave. The voltage adds to the knob and goes to the nearest semitone. |
| **tempo** | 1 V for each octave. +1 V is two times as fast. It has no effect when **clock** is connected. |
| **run**, **rst** | The same function as the button: a gate for **run**, a trigger for **rst**. |

The display shows the style, the performance style and the key with the effect
of the jacks.

Some changes come immediately, and some come later:

- **On the next note**: the loudness (**energy** and **bal**), the length of the
  notes (**artic**) and the movement of the tempo (**rubato**). If you turn
  **bal** fully to one side, the other hand stops immediately.
- **On the next bar**: all changes of the written notes. The module writes the
  phrase again with the new setting. This includes the other effects of
  **energy**, **bal** and **artic** (the chord notes below the melody and the
  pedal).
- **On the next phrase**: a new **style**, a new **phrase** length, and a change
  of the type of chords from **energy**.

### Time

| control | function |
|---|---|
| **tempo** | From 30 to 240 beats each minute, when **clock** is not connected. |
| **clock** | The jack below **seed**, for an external clock. It accepts 1, 2, 4, 24 or 48 pulses each beat (context menu). The tempo is the average of the last eight pulses. |
| **run** | A button with a light, or a gate at the jack below it. High: the module plays. Low: it stops and releases all keys. It starts again from the same point. |
| **rst** | A button, or a trigger at the jack below it. All gates and the pedal go low, and the music starts again from the first bar. |
| **seed** | From 1 to 99. Each number is a different piece of music. When you turn it, the music starts again. |

With a clock, the notes can still be a little early or late. But the music is
exactly on the clock at the start of each phrase and at the bar of its last
chord. To keep all notes on the beat, set **rubato** to zero or **play** to
rigid.

If the clock stops, the module waits for two beats. Then it releases all keys
and the pedal. It continues when the clock starts again. If you disconnect the
cable, the module uses the **tempo** knob.

### Outputs

| jack | function |
|---|---|
| **v/oct** | The pitch, polyphonic. 0 V is middle C. |
| **gate** | 10 V while a key is down, polyphonic. |
| **vel** | The velocity, from 0 V to 10 V, polyphonic. |
| **sust** | The sustain pedal. 10 V while it is down. |
| **eop** | A trigger at the end of each phrase. |

The three polyphonic outputs always have the number of channels that you set in
the context menu. The default is 16. The pitch and the velocity of a note come
one sample before its gate.

A new note uses the channel that was silent for the longest time. If all
channels are in use, the oldest note stops. If the same key plays again, its
gate goes low for 1 ms first.

Note: the gates show only the fingers. If the pedal holds a note, its gate is
low. Thus a voice with no pedal input sounds drier than a piano.

## Context menu

- **Clock input**: 1, 2, 4, 24 or 48 pulses each beat.
- **Polyphony**: 4, 8, 12 or 16 channels. If there are more notes than channels,
  the oldest note stops.
- **When run goes off**:
  - **Stop at once** (the default): the music stops immediately.
  - **Finish the current phrase**: the music stops at the end of the phrase.
  - **Finish at the answering phrase**: the same, but if the phrase ends as a
    question, the module also plays the answer. It plays a maximum of one more
    phrase.

  While the module completes the phrase, the light of **run** is dim. If you set
  **run** on again before the end, the music does not stop. If you set it on
  after the end, the next phrase starts.

## Patch ideas

- **Two voices.** Send the outputs to a piano. Also send them to a pad, through
  a slew or a delay. The pad follows the pianist.
- **Conducted.** Connect a clock with swing or a clock that changes its tempo.
  The module follows the clock and keeps its phrases.
- **Controlled by the patch.** Connect an envelope follower to **energy** and a
  slow LFO to **dens**. The module plays more when the patch is louder.
- **Music in sections.** Connect **eop** to the clock of a sequencer, and the
  sequencer to **style** or **play**. The music changes after some phrases.
- **A change at each phrase.** Use **eop** to change something different: a
  filter, a sequence or the **root**.

## Notes

- Two modules with the same seed and the same settings play the same music.
- `test/lusor_probe` measures the music, and `test/smoke_lusor` tests the
  module. The design is in [design/lusor.md](design/lusor.md).
- The module does not have separate outputs for each hand, a chord input or
  output, or a half pedal.
