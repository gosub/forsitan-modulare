# fides

![fides](../img/fides.png)

**fides is a piano that uses no samples. It calculates the strings of 88 keys,
the hammers that hit them and the soundboard.**

*fides* is Latin for the strings of a lyre, and for trust.

The module has these parts:

- **The strings**: each key has a group of resonators, one for each partial of
  each string. The strings of one key change each other through the bridge. For
  this reason, a note first decays quickly and then slowly.
- **The hammer**: a model of a mass with felt. The force on the string changes
  with the speed of the hammer.
- **The soundboard**: a filter that the sum of all strings goes through.

The values of the model come from an analysis of the Salamander Grand Piano V3
by Alexander Holm (CC BY 3.0). They are in text tables in `res/fides/`.

## Keys, not voices

A polyphonic cable has a maximum of 16 channels. But on a piano with the pedal
down, many more strings can sound. Thus fides keeps the state of all 88 keys.
The channels only tell the module which keys go down, and how hard.

- When the gate of a channel goes high, the hammer hits the key nearest to its
  V/oct. 0 V is middle C. A pitch outside the keyboard plays the lowest key or
  the highest key.
- When the gate goes low, the key goes up and the damper stops the strings. The
  damper does not stop them if the pedal is down. The top twenty keys have no
  dampers.
- If two channels play the same key, they hit the same strings. The key goes up
  when the two gates are low.
- If the pitch of a channel moves to a different key while its gate is high,
  the module plays the new key and releases the old key. A MIDI to CV module
  does this when it has no free channels. Connect its sustain pedal to **ped**
  to let the old note continue.
- The module reads the pitch two samples after the gate goes high. Thus a pitch
  that comes one sample late is correct.
- The sound starts 32 samples after the gate (0.7 ms at 48 kHz). The time
  between the notes does not change.
- A key that is silent uses no CPU. One bass note uses less than 1% of a core,
  a high note one tenth of that, and ten notes with the pedal approximately 4%.
  A partial stops when it is 70 dB below the sound of the full instrument.

## Controls

| control | function |
|---|---|
| **bright** | The hardness of the felt of the hammers, from 0.1 to 10 times the usual value. Hard felt gives stronger high partials. The effect is larger when you play loud. The low partials do not change. This is not a filter. |
| **dynamics** | How much the VEL input changes the sound. At 100%, 0 V to 10 V is the full range of the hammer. At 0%, all notes have the same medium force. Above 100%, the range is larger. A harder hit is louder and brighter. |
| **noise** | The level of the knock of the key and of the short hiss at the start of a note. At the center, it is 100%, and the effect is small. At the maximum, it is 500% (+14 dB). |
| **damp** | The strength of the dampers, from 0.25 to 4 times the usual value. At low values, released notes continue. At high values, they stop quickly. |
| **resonance** | How much the free strings sound when you play a different note. Strings are free when the pedal is down or when their key is down. 100% is the usual value. |
| **level** | The output level. At 100%, the peaks of usual music are near 4 V. |
| **pedal** | The sustain pedal. Push the button to lift the dampers. Push it again to lower them. The light is on when the button or the jack holds the pedal down. |

## Jacks

| jack | function |
|---|---|
| **v/oct** | The pitch, polyphonic. 0 V is middle C. |
| **gate** | The gate, polyphonic, to a maximum of 16 channels. |
| **vel** | The velocity, polyphonic, from 0 V to 10 V. If it is not connected, all notes have a medium force. |
| **ped** | The sustain pedal. At 5 V or more, the dampers are fully up. Between 0.5 V and 5 V, they are partly up (half pedal): the notes continue, but they decay faster. If the button is on, the pedal is fully down. |
| **L, R** | The stereo output, as from two microphones above the strings. |

## What to expect

- **The module needs some seconds to start.** When you add the module or change
  the sample rate, it calculates the hammers of all 88 keys. During this time,
  the two output lights become bright one after the other, and there is no
  sound. Then the module calculates the soft and hard felts for **bright**, in
  approximately twenty seconds. Until this is complete, **bright** has only part
  of its range.
- **The pedal also changes the sound.** When the pedal is down, all strings are
  free. The strings that are in tune with your notes also sound.
- **A released note does not stop immediately.** Most of the sound stops in
  0.1 s. Some partials continue for a short time, as on a real piano.
- **You can play pitches between the keys.** The module uses the nearest key and
  tunes its strings to the exact pitch. While you hold a key, the pitch can move
  by a maximum of three quarters of a semitone. Thus bends, vibrato and other
  tunings are correct. If two channels play the same key, the last pitch sets
  its tuning.

## What it does not do yet

- There is one piano, the grand. There is no menu to select a different piano.
- There is no sostenuto pedal and no una corda pedal. The pedal and the released
  keys make no noise.
- The free strings answer the notes that you play, but they do not answer each
  other.
- The analysis used every third key. The values of the other keys are
  calculated from the keys near them.
