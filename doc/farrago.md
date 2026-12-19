# farrago

A stereo effect with many engines. Each engine is a different process. The
four engine knobs change their function when you change the engine.

This manual is written in ASD-STE100 Simplified Technical English.

Status: in development. Eight engines of nineteen are available: Wavesets,
Reform, Fractal, Splinter, Hover, Header, Accumulate and Fold.

![farrago](../img/farrago.png)

## Controls and jacks

| Control or jack | Function |
|---|---|
| ENGINE | Selects the engine. The display shows the name of the engine. |
| VARIANT | Selects the variant of the engine. The display shows the name of the variant. |
| MIX | Sets the level of the dry signal and of the wet signal. At zero, the output is the dry signal. At the maximum, the output is the wet signal. |
| P1 to P4 | The four engine knobs. The label under each knob shows its function for the engine and the variant. |
| CV and attenuator | Each knob (VARIANT, MIX, P1 to P4) has a CV input and an attenuator. A voltage of 10 V with the attenuator at the maximum moves the knob through its full range. Exception: a knob that sets a pitch (FREQ in Hover, ROOT in Accumulate) moves one octave for each volt. |
| HOLD button and HOLD input | Hold. Each engine uses hold in a different way. Refer to the engine. |
| IN L, IN R | The audio inputs. If you do not connect IN R, IN L goes to the two channels. |
| OUT L, OUT R | The audio outputs. |

## Latency

Some engines delay the signal. The module delays the dry signal by the same
time, so the dry signal and the wet signal stay aligned at all positions of
MIX. There is also a delay of 32 samples in all engines.

| Engine | Delay |
|---|---|
| Wavesets, Reform, Fractal | 50 ms |
| Splinter, Hover, Header | 32 samples |
| Accumulate, Fold | the FFT size in samples (refer to the context menu): 21 ms, 43 ms or 85 ms at 48 kHz |

When you change the engine, the wet signal goes down to zero in 10 ms. Then
the new engine starts. After the delay of the new engine, the wet signal
comes up in 10 ms. A change of the FFT size has the same effect.

## Context menu

- **Engine**: selects the engine. The engines are in groups.
- **Variant**: selects the variant.
- **FFT size**: applies to the spectral engines. The engine divides the
  signal into frames of this length, in samples.
  - **1024**: the delay is short and the attacks stay clear. The pitch is
    less accurate.
  - **2048**: the default.
  - **4096**: the pitch is more accurate. The delay is long and the attacks
    become soft.
- **Wavecycle stereo**: applies to Wavesets, Reform and Fractal.
  - **Per channel**: the engine cuts each channel at its own zero crossings.
    The two channels change in different ways. The stereo image becomes
    wider.
  - **Linked**: the engine cuts the two channels at the zero crossings of
    their sum. The two channels change in the same way.
- **Hold input behaviour**:
  - **Gate**: hold is on while the button is pushed or the input is high.
  - **Trigger**: each push of the button, or each rising edge at the input,
    changes hold from off to on, or from on to off.

## Engines

### Wavesets (Wavecycle)

The engine cuts the signal at the points where it crosses zero upward. The
part between two such points is a wavecycle. A group of wavecycles is a
unit. The variant changes each unit.

| Knob | Function |
|---|---|
| P1 group | The number of wavecycles in a unit, from 1 to 16. |
| P2 | The quantity of change. Its function changes with the variant (refer to the table below). |
| P3 random | At zero, the changes occur in a regular pattern. At the maximum, the changes occur at random. |
| P4 min length | The minimum length of a wavecycle, from 0.06 ms to 10 ms. A shorter wavecycle joins the next wavecycle. Increase this value to ignore noise near zero. |

| Variant | P2 | What occurs |
|---|---|---|
| Repeat | repeats | The engine plays each unit 1 to 8 times. Then it goes to the unit that is now current. It does not play the units between. |
| Omit | omit | The engine replaces some units with silence. P2 sets the quantity of units that become silent. |
| Reverse | reverse | The engine plays some units in reverse. |
| Shuffle | swap | The engine changes the order of some pairs of units. |

HOLD: the engine plays the current unit again and again while hold is on.

A unit is not longer than 25 ms. If a unit becomes longer, the engine cuts
it. For this reason, a pure low frequency or a constant voltage gives units
of 25 ms.

Note: a pure sine has wavecycles that are all the same. On a pure sine,
Repeat, Reverse and Shuffle make almost no change. Use a signal with more
than one frequency.

### Reform (Wavecycle)

The engine cuts the signal into wavecycles and units, as Wavesets does. Then
it changes the shape of each wavecycle. The length of each wavecycle does
not change.

| Knob | Function |
|---|---|
| P1 group | The number of wavecycles in a unit, from 1 to 16. All the wavecycles in a unit change in the same way. |
| P2 | Its function changes with the variant (refer to the table below). |
| P3 random | Changes the value of P2 by a different quantity for each unit. At zero, all units get the same value. |
| P4 share | The quantity of units that change. At zero, no unit changes. |

| Variant | P2 | What occurs |
|---|---|---|
| Shape | shape | The engine replaces each wavecycle with a shape: sine, triangle, square, ramp or click, from minimum to maximum. The shape keeps the peaks of the wavecycle. |
| Power | power | The engine raises each sample to a power, from 0.25 to 4. At the center, the power is 1 and there is no change. Below the center, the waves become wider, like squares. Above the center, the waves become narrow peaks. |
| Shift | shift | The engine moves the negative half of each wavecycle to a different wavecycle in the unit. At zero, there is no change. |
| Pitch | transpose | The engine changes the pitch of each wavecycle, one octave down to one octave up. At the center, there is no change. |

HOLD: the engine plays the current unit again and again while hold is on.

### Fractal (Wavecycle)

The engine cuts the signal into wavecycles and units, as Wavesets does. Then
it puts copies of the unit, or of its wavecycles, into the unit. The length
of each unit does not change, and its peak level does not change.

| Knob | Function |
|---|---|
| P1 group | The number of wavecycles in a unit, from 1 to 16. |
| P2 | Its function changes with the variant (refer to the table below). |
| P3 | Its function changes with the variant (refer to the table below). |
| P4 chance | The probability that a unit changes. |

| Variant | P2 | P3 | What occurs |
|---|---|---|---|
| Fractal | layers | level | The engine adds small copies of the unit to the unit, at 2, 4, 8 and 16 times the speed. P2 sets the number of copies, from 1 to 4. P3 sets the level of each copy, relative to the previous copy. |
| Harmonic | harmonics | level | The engine adds copies at 2, 3, 4 and more times the speed. These are the harmonics of the unit. P2 sets the number of harmonics, from 1 to 8. |
| Average | blend | - | The engine calculates the average shape of the wavecycles in the unit. Each wavecycle becomes this shape. P2 sets the quantity of change. |
| Replace | blend | pick | The engine finds the loudest wavecycle in the unit. Each wavecycle becomes this wavecycle. P3 sets the probability that the engine uses a random wavecycle. P2 sets the quantity of change. |

HOLD: the engine plays the current unit again and again while hold is on.

### Splinter (Wavecycle)

The engine plays a part of the signal again and again, like a ball that
falls and bounces. Each repeat is shorter than the previous repeat, and
quieter. The engine adds the repeats to the input. If no repeats play, the
output is the input.

| Knob | Function |
|---|---|
| P1 count | The number of repeats, from 2 to 32. |
| P2 gap | The length of the part, and of the first repeat, from 20 ms to 1 s. |
| P3 shorten | How much shorter each repeat is. At zero, all repeats have the same length. At the maximum, each repeat is half as long as the previous repeat. |
| P4 end level | The level of the last repeat, from -60 dB to 0 dB. |

| Variant | What occurs |
|---|---|
| Bounce | A push of HOLD starts the repeats. The part is the last GAP of the input. Each repeat plays the start of the part, cut to its length. |
| Splinter | A push of HOLD starts the repeats. Each repeat plays all of the part, faster. Thus the pitch goes up as the repeats become shorter. |
| Attacks | Each attack in the input starts the repeats. The part is the GAP that follows the attack. The first repeat comes GAP after the attack. HOLD has no function. |

The engine reads the values of the knobs when the repeats start. A change
of a knob has an effect on the next start.

### Hover (Wavecycle)

The engine makes an oscillator from the input. For each cycle at FREQ, it
reads the input buffer at a point where the signal crosses zero, near
LOCATION. It reads forward, and then it reads the same samples inverted.
Thus the sound of the input becomes the timbre of the oscillator.

| Knob | Function |
|---|---|
| P1 freq | The frequency, 8 octaves up from C1 (33 Hz). The CV is 1 V for each octave. |
| P2 location | The point in the buffer, from now to 2 s before now. |
| P3 freq random | Changes the frequency of each cycle by a random quantity, to a maximum of one octave. |
| P4 loc random | Changes the location of each cycle by a random quantity, to a maximum of 0.5 s. |

| Variant | What occurs |
|---|---|
| Mirror | Each half cycle reads forward and then back to the start. The cycles join smoothly. |
| Forward | Each half cycle reads forward only. The sound is brighter. |

HOLD: the engine stops writing to the buffer while hold is on. The
oscillator continues to read the same sound.

### Header (Time)

The engine encodes the signal in one audio format and decodes it as a
different format. This is the result when a computer opens a sound file with
an incorrect header.

| Variant | Encoded as | Decoded as |
|---|---|---|
| mu-law as A-law | mu-law, 8 bits | A-law |
| A-law as mu-law | A-law, 8 bits | mu-law |
| Byte swap | 16 bits | 16 bits, the two bytes in the opposite order |
| Signed as unsigned | 8 bits, signed | 8 bits, unsigned |
| ADPCM as mu-law | IMA ADPCM, 4 bits | mu-law (two ADPCM values make one mu-law byte) |
| mu-law as ADPCM | mu-law, 8 bits | IMA ADPCM (each byte gives two ADPCM values) |

| Knob | Function |
|---|---|
| P1 rate | The sample rate of the codec, from 2 kHz to the sample rate of Rack. Between two samples, the codec holds its output. |
| P2 blend | At zero, the output is the correct decode. At the maximum, the output is the incorrect decode. |
| P3 error | The probability of a bit error in the incorrect decode. At zero, there are no errors. |
| P4 tone | A low-pass filter on the output, from 200 Hz to 20 kHz. |

The level of the incorrect decode does not follow the level of the input. The
engine adjusts it to the level of the correct decode, in approximately
0.2 s. The engine also adjusts the blend of the two decodes in the same way.
Silence at the input gives silence at the output.

HOLD: the codec reads the last 512 values again and again while hold is on.
This is the sound of a file that skips.

### Accumulate (Spectral)

The engine divides the spectrum into bands. Each band keeps its sound until
a louder sound comes into the same band. The kept sound decays slowly. Thus
the spectrum fills with the loudest parts of the input.

| Knob | Function |
|---|---|
| P1 decay | The time for the kept sound to decrease by 60 dB, from 0.2 s to 60 s. At the maximum, the kept sound does not decay. |
| P2 glide | Moves the pitch of the kept sound. At the center, the pitch does not move. Turn clockwise to move the pitch up, counterclockwise to move it down, to a maximum of 4 octaves each second. |
| P3 root | The root note of the snap variants, from C to the next C. Not used in Free. |
| P4 threshold | The engine ignores a band that is quieter than this level, from -80 dB to -20 dB. |

| Variant | What occurs |
|---|---|
| Free | The engine keeps each band at its frequency. |
| Semitones | The engine moves each new sound to the nearest semitone of ROOT. |
| Major | The engine moves each new sound to the nearest note of the major chord of ROOT. |
| Minor | The engine moves each new sound to the nearest note of the minor chord of ROOT. |

When glide is on, a sound that goes above 16 kHz comes back near 25 Hz. A
sound that goes below 25 Hz comes back near 16 kHz. The engine decreases the
level in the lowest octave and in the highest octave. Thus you do not hear
the jump, and the pitch moves up or down without end.

HOLD: a push of the button, or a rising edge at the input, clears the kept
sound.

Note: with a long decay, the output can be louder than the input.

### Fold (Spectral)

The engine moves the parts of the spectrum in a band. It does not change
their shape. P1 and P2 set the band. The spectrum outside the band does not
change.

| Knob | Function |
|---|---|
| P1 low | The bottom of the band, from 20 Hz to 2 kHz. |
| P2 high | The top of the band, from 400 Hz to 20 kHz. If P1 is higher than P2, the engine uses P1 as the top. |
| P3 | Its function changes with the variant (refer to the table below). |
| P4 | Its function changes with the variant (refer to the table below). |

| Variant | P3 | P4 | What occurs |
|---|---|---|---|
| Fold | folds | scatter | The engine folds the band onto itself, from 1 to 8 times. A sound that goes up through the band goes up and down in the output, once for each fold. |
| Invert | amount | scatter | The engine turns the band upside down. A low sound in the band becomes high. At half of the range, all of the band goes to its center. |
| Shuffle | amount | rate | The engine divides the band into small blocks and changes their order at random. P3 sets the quantity of blocks that move. P4 sets how frequently the order changes, from 0.1 to 20 times each second. |
| Exaggerate | amount | width | The engine makes the peaks of the band louder and the low points quieter. P4 sets the width of the area that the engine compares each peak with. The total level of the band does not change. |

Scatter moves each part of the band by a small quantity. Each part moves in
a different direction, and the movement changes slowly. At zero, there is
no scatter.

HOLD: the engine keeps the spectrum at the time of the push and plays it
again and again while hold is on.

Note: in Fold, with P3 and P4 at zero, the output is the input. In Invert,
with P3 and P4 at zero, the output is the input.

## Sources

- Wavesets: after the waveset processes of Trevor Wishart, as the Composers
  Desktop Project (CDP) does them: `distort repeat`, `omit`, `reverse`,
  `shuffle`.
- Reform: after `distort reform`, `quirk`, `distshift` and `distort pitch`
  in CDP.
- Fractal: after `distort fractal`, `distort harmonic`, `distort average`
  and `distort replace` in CDP.
- Splinter: after `bounce` and `splinter` in CDP.
- Hover: after `hover2` in CDP.
- Header: after SoundHack by Tom Erbe. The codecs are written from ITU-T
  G.711 and the IMA ADPCM tables.
- Accumulate: after `focus accu` and `superaccu` in CDP.
- Fold: after `specfold`, `strange invert` and `focus exag` in CDP.
