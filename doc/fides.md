# fides

![fides](../img/fides.png)

**A piano made of strings, not of samples: 88 keys that each hold their own
string state, struck by a simulated hammer and heard through a soundboard.**

*fides* is Latin for the strings of a lyre, and for trust. Nothing in it is
a recording. A key's strings are a bank of resonators, one per partial and
per string of the unison; the hammer is a felt-and-mass simulation whose
force on the string depends on how fast it arrives; the strings of a unison
talk to each other through the bridge, which is what gives a piano note its
fast first decay and its long after-sound; the soundboard is a response the
sum of all strings passes through.

The numbers that make it one particular piano (inharmonicity, losses,
unison tuning, the felt, the board's response, the knock of each key) are
fitted to an analysis of the Salamander Grand Piano V3 by Alexander Holm
(CC BY 3.0). They live in `res/fides/` as plain text tables.

## Keys, not voices

A polyphonic cable carries 16 channels, but a piano with the pedal down has
far more than 16 strings ringing. So fides keeps all 88 keys as states: the
16 channels only say which keys go down and how hard.

- A channel's gate going high strikes the key nearest its V/oct (0 V is
  middle C). Pitches off the keyboard play its lowest or highest key.
- The gate going low lets the key go: its damper falls, unless the pedal is
  down or the key is one of the top twenty, which have no dampers.
- Two channels on the same key strike the same strings, as two fingers on
  one key would, and the key is let go when the last of them lets go.
- A channel whose pitch moves to another key while its gate stays high
  strikes the new key and lets the old one go. A MIDI to CV module that has
  run out of channels does exactly that, so no note is lost when it reuses
  one; patch its sustain pedal to **ped** and the note it left rings on.
- Pitch is read two samples after a gate rises, so a source whose pitch
  lands a sample late still plays the right key.
- The sound comes out 32 samples after the gate (0.7 ms at 48 kHz): the
  strings are computed in blocks, which costs much less. The spacing between
  the notes does not change.
- A key that has died away costs nothing until it is struck again, so the
  CPU follows what is sounding: under 1% of a core for a bass note, a tenth
  of that in the treble, about 4% for ten notes held with the pedal, almost nothing at rest. A
  partial also goes to sleep once it is 70 dB under what the whole
  instrument is sounding, so long pedalled passages do not pile up.

## Controls

| control | what it does |
|---|---|
| **bright** | Hardness of the hammers' felt, from a tenth to ten times the fitted one. It is not a filter: a softer felt stays on the string longer and feeds the upper partials less, a harder one more, and the effect grows with how hard the key is struck. The low partials do not move. |
| **dynamics** | How much the VEL input matters. At 100% the 0 to 10 V range is the whole range of the hammer; at 0% every strike is the same mezzo-forte; above 100% the range is stretched. A harder strike is not only louder: the felt stiffens and the tone brightens. |
| **noise** | Level of what a strike sounds like apart from its strings: the knock of the action under the note and the short hiss between its partials. 100%, at noon, is the level fitted to the recordings, and subtle; above noon it rises to 500% (+14 dB) to exaggerate it. |
| **damp** | Strength of the dampers, from a quarter to four times the fitted one. Low values let released notes ring on; high values stop them dead. |
| **resonance** | How much the strings that are free (pedal down, or keys held) answer the ones that are struck. 100% is the coupling the bridge itself gives. |
| **level** | Output level. At 100% played music peaks around 4 V. |
| **pedal** | The sustain pedal as a button: press it and the dampers stay up until it is pressed again. It lights whenever the pedal is down, by the button or by the jack. |

## Jacks

| jack | |
|---|---|
| **v/oct** | Polyphonic pitch. 0 V is middle C. |
| **gate** | Polyphonic gate. Up to 16 channels. |
| **vel** | Polyphonic velocity, 0 to 10 V. Unpatched, every strike is mezzo-forte. |
| **ped** | Sustain pedal. A gate works: from 5 V up the dampers are fully lifted. Between 0.5 and 5 V they are lifted part way, a half pedal: notes ring on but die sooner. The button holds it fully down whatever the jack says. |
| **L, R** | Stereo output, as two microphones over the strings hear it. |

## What to expect

- **It takes a few seconds to appear.** When the module is added, and
  whenever the sample rate changes, the instrument is built: the hammers of
  all 88 keys are simulated at 24 velocities. While that happens the two
  output lights breathe in turn and the outputs are silent. The softer and
  harder felts behind **bright** are built after that, over about twenty
  seconds more: until they are ready the knob reaches only part of its
  range.
- **The pedal changes the sound, not only the length.** With it down, every
  string is free, and the ones in tune with a partial of what you play ring
  with it. Hold a low C without sounding it (a gate with VEL at 0 V is the
  softest strike, not silence: use the pedal for this), play the C above
  short, and the lower strings are left singing the upper note.
- **A released note does not stop at once.** Most of it is gone in a tenth
  of a second, and a thin ring of a few partials follows, as on the
  instrument.
- **Pitch between the keys works.** V/oct picks the nearest key and
  retunes its strings to the exact pitch, and a held key follows its pitch
  within three quarters of a semitone, so bends, vibrato and other
  tunings play as asked. The rest of the key's character (its
  inharmonicity, its hammer, its losses) stays the nearest key's. Two
  channels on one key share its strings, so the last tuning wins.

## What it does not do yet

- One profile, the grand. The tables are made to be swapped, the menu to
  choose them is not there yet.
- No sostenuto or una corda; no pedal or key-release noises.
- The free strings answer the struck ones but not each other.
- The fitted numbers come from every third key of the recorded piano; the
  keys between are interpolated.

## Files

| file | holds |
|---|---|
| `src/fides.cpp` | the Rack module |
| `src/fides/piano.hpp` | the instrument: keys, dampers, pedal, resonance, convolver |
| `src/fides/modal.hpp` | one key's strings |
| `src/fides/hammer.hpp` | the hammer |
| `src/fides/board.hpp`, `knock.hpp` | soundboard, knock and hiss responses |
| `src/fides/params.hpp` | per-key parameters and the profile tables' format |
| `res/fides/grand*.txt` | the fitted tables |
| `test/fides_probe`, `test/smoke_fides` | measurements and checks |
