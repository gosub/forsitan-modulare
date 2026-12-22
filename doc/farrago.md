# farrago

A stereo effect with many engines. Each engine is a different process. The
four engine knobs change their function when you change the engine.

This manual is written in ASD-STE100 Simplified Technical English.

Status: in development. The twenty engines are in three groups:

- Wavecycle: Wavesets, Reform, Fractal, Splinter, Hover.
- Time: Header, Bubbler, Plane, Self FM, Loop hunter, Packets.
- Spectral: Accumulate, Arpeggiate, Deja vu, Imprint, Fold, Sieve, Blur,
  Waver, Ringing.

![farrago](../img/farrago.png)

## Controls and jacks

| Control or jack | Function |
|---|---|
| ENGINE | Selects the engine. The display shows the name of the engine. |
| VARIANT | Selects the variant of the engine. The display shows the name of the variant. |
| MIX | Sets the level of the dry signal and of the wet signal. At zero, the output is the dry signal. At the maximum, the output is the wet signal. |
| P1 to P4 | The four engine knobs. The label under each knob shows its function for the engine and the variant. |
| CV and attenuator | Each knob (VARIANT, MIX, P1 to P4) has a CV input and an attenuator. A voltage of 10 V with the attenuator at the maximum moves the knob through its full range. Exception: a knob that sets a pitch (FREQ in Hover, ROOT in Bubbler and Accumulate) moves one octave for each volt. |
| HOLD button and HOLD input | Hold. Each engine uses hold in a different way. Refer to the engine. |
| IN L, IN R | The audio inputs. If you do not connect IN R, IN L goes to the two channels. |
| OUT L, OUT R | The audio outputs. |

## Procedures

### Start an engine

1. Connect a sound to IN L. For a stereo sound, also connect IN R.
2. Connect OUT L and OUT R to your mixer or audio interface.
3. Turn MIX to the maximum.
4. Turn ENGINE until the display shows the engine.
5. Turn VARIANT until the display shows the variant.
6. Read the labels under P1 to P4, then turn these knobs.
7. Turn MIX down until you get the balance of dry and wet that you want.

Note: the labels and the function of P1 to P4 change when you change the
engine or the variant. The knobs do not move.

### Use HOLD

Note: each engine uses HOLD in a different way. Refer to the engine.

1. Push and hold the HOLD button. Hold is on while you push it.
2. To keep hold on without the button, set **Hold input behaviour** to
   **Trigger** in the context menu. Then each push changes hold.
3. To control hold from a sequencer, connect a gate or a trigger to the
   HOLD input.

### Play the pitch of an engine

Hover (FREQ), Bubbler (ROOT) and Accumulate (ROOT) have a pitch knob.

1. Set the attenuator of the pitch knob to the maximum.
2. Connect a 1 V/oct signal to the CV input of the pitch knob.
3. Turn the pitch knob to tune the engine.

### Teach a curve to Imprint

1. Select Imprint.
2. Turn P1 (morph) to the minimum. The engine now learns curve A.
3. Push and hold HOLD while the sound that you want to learn plays.
4. Release HOLD after some seconds.
5. To learn curve B, turn P1 to the maximum and do steps 3 and 4 again.
6. Turn P1 to move between curve A and curve B.

Note: the patch keeps the two curves. Initialize clears them.

### Control Waver from an envelope

1. Select Waver, then the variant Waver CV or Warp CV.
2. Turn P2 (swing) to the minimum.
3. Connect an envelope or an LFO to the CV input of P2.
4. Turn the attenuator of P2 to set the range of the movement.
5. Turn P4 (smooth) to make the movement slower.

## Latency

Some engines delay the signal. The module delays the dry signal by the same
time, so the dry signal and the wet signal stay aligned at all positions of
MIX. There is also a delay of 32 samples in all engines.

| Engine | Delay |
|---|---|
| Wavesets, Reform, Fractal | 50 ms |
| Splinter, Hover, Header, Bubbler, Plane, Loop hunter, Packets | 32 samples |
| Self FM | 10 ms |
| All spectral engines | the FFT size in samples (refer to the context menu): 21 ms, 43 ms or 85 ms at 48 kHz |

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

## What the module saves

The patch keeps the engine, the variant, the knobs and the context menu
settings. It also keeps the two curves that Imprint learns. When you change
the engine, Imprint keeps its curves. Initialize clears them.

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

### Bubbler (Time)

The engine plays short grains from a delay line. Each grain has the pitch of
a note of a chord. The engine writes the grains back into the delay line.
Thus the notes stack up on each pass.

| Knob | Function |
|---|---|
| P1 root | Moves all the notes, from one octave down to one octave up. At the center, there is no change. The CV is 1 V for each octave. |
| P2 feedback | The level of the grains that go back into the delay line. At zero, there is no feedback. |
| P3 density | The number of new grains each second, from 2 to 80. More grains are shorter. |
| P4 spread | Moves some grains up or down by octaves, to a maximum of 2 octaves. It also plays some grains in reverse. |

| Variant | The notes |
|---|---|
| Major | Root, major third, fifth. |
| Minor | Root, minor third, fifth. |
| Fifths | Root, fifth, ninth. |
| Cluster | Root, minor second, major second, minor third. |
| Harmonics | The harmonics 1 to 6, an octave down. |

The intervals are in just intonation.

HOLD: the engine stops writing to the delay line while hold is on. The
grains continue to read the last second.

### Plane (Time)

The engine uses L and R as the x and y of a point, as an oscilloscope in XY
mode does. Then it moves the point. If you connect only IN L, the engine
makes y from x with a phase shift of 90 degrees. Thus a sine draws a
circle.

The engine does these steps in this order:

1. SIDES moves the point out to a polygon. A circle becomes a polygon.
2. FOLD makes the point larger, and folds it back into RADIUS.
3. RATE turns the point around the center, or mirrors it across a line that
   turns.

| Knob | Function |
|---|---|
| P1 rate | The number of turns each second. At the center, there is no turn. Turn clockwise or counterclockwise to turn the point in one direction or the other, to a maximum of 1000 turns each second. |
| P2 sides | The number of sides of the polygon, from 3 to 12. At the minimum, there is no polygon. |
| P3 fold | The gain before the fold, from 1 to 8. |
| P4 radius | The size of the area that the engine folds the point into, from 0.5 V to 10 V. |

| Variant | What occurs |
|---|---|
| Rotate | The point turns. The fold uses the distance from the center. |
| Mirror | The point mirrors across a line that turns. The fold uses the distance from the center. |
| Rotate square | The point turns. The fold uses x and y separately. |
| Mirror square | The point mirrors. The fold uses x and y separately. |

OUT L gives x and OUT R gives y.

Note: with only IN L connected, Rotate moves all frequencies up or down by
the rate. This is a frequency shifter.

HOLD: the point stops its turn while hold is on.

### Self FM (Time)

The engine reads the signal from a short delay line. The signal itself sets
the position of the read. Thus the signal changes its own pitch, from a
light shimmer to a strong distortion.

| Knob | Function |
|---|---|
| P1 depth | How much the control signal moves the read, from 0 to 20 ms for each 5 V. At zero, there is no change. |
| P2 bias | Moves the read, up to 10 ms earlier or later. At the center, there is no change. |
| P3 smooth | A low-pass filter on the control signal, from 20 Hz to 20 kHz. |
| P4 feedback | Sends the output back into the delay line. At the center, there is no feedback. Clockwise gives positive feedback, counterclockwise gives negative feedback. The level of the output stays almost the same. |

| Variant | The control signal |
|---|---|
| Input | The input of the same channel. |
| Output | The output of the same channel. The engine reads itself. |
| Cross | The input of the other channel. |

### Loop hunter (Time)

The engine finds a part of the recent input that repeats, and plays it as a
loop. It continues to search. When it finds a better loop, it changes to it
at the end of the current pass.

| Knob | Function |
|---|---|
| P1 search | The length of input that the engine compares, from 0.25 s to 2 s. |
| P2 min length | The shortest loop, from 0.05 s to 1 s. |
| P3 max length | The longest loop, from 0.2 s to 3 s. |
| P4 restless | How easily the engine changes to a new loop. At zero, a new loop must be much better. At the maximum, the engine changes frequently. |

Before the engine finds a loop, the output is the input. The engine cuts
the loop where the signal crosses zero, and it crossfades the two ends of
the loop. A search takes up to 0.75 s.

HOLD: the engine keeps the current loop while hold is on.

### Packets (Time)

The engine makes 2 to 8 copies of the sound. Each copy is later than the
one before it. The engine cuts each copy into short packets. In each packet,
the pitch slides. The packets of the copies start at different times, thus
the copies move against each other.

| Knob | Function |
|---|---|
| P1 streams | The number of copies, from 2 to 8. |
| P2 rate | The number of packets each second, from 0.5 to 50. |
| P3 shift | The maximum pitch slide, from 0 to 12 semitones. |
| P4 offset | The time between the first copy and the last copy, from 0 to 0.5 s. |

| Variant | The slide in each packet |
|---|---|
| Arch | Up to SHIFT and back down. |
| Dip | Down to SHIFT and back up. |
| Ramp | Up from no change to SHIFT. The next packet starts again. Thus the sound seems to rise without end. |
| Alternate | Half of the copies go up and back, the other half go down and back. |

Note: this is not a phaser.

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

### Arpeggiate (Spectral)

A narrow band moves across the spectrum. The engine plays the parts of the
sound that the band touches. After the band goes away, these parts continue
and decay.

| Knob | Function |
|---|---|
| P1 rate | The number of sweeps each second, from 0.05 to 20. |
| P2 width | The width of the band, from a semitone to 2 octaves. In Glisten: the number of sets, from 2 to 32. |
| P3 sustain | The decay time of a part after the band goes away, from 0.05 s to 10 s. |
| P4 range | The range of the sweep, from 1 octave to 9 octaves. The center of the range is 1 kHz. |

| Variant | What occurs |
|---|---|
| Up | The band moves from the bottom of the range to the top. |
| Down | The band moves from the top of the range to the bottom. |
| Up-down | The band moves up and then down. |
| Random | The band goes to a random point, 8 times in each sweep. |
| Glisten | The engine divides the parts of the range into sets at random. It plays the sets one after the other. |

HOLD: a push, or a rising edge at the input, starts the sweep again from
its start. Connect a clock to the HOLD input to keep the sweep in time with
the clock.

Note: the engine plays only the parts that the band touches. Thus the output
can have gaps.

### Deja vu (Spectral)

The engine keeps the last seconds of the input in a memory. For each frame
of the input, it finds a louder frame in the memory with a similar
spectrum. Then it plays that frame in place of the input. The sound
changes into its loudest moments.

| Knob | Function |
|---|---|
| P1 memory | The length of the memory, from 0.5 s to 20 s. |
| P2 similarity | How different a frame can be, from 1 dB to 20 dB in each band. Increase this value to replace more frames. |
| P3 reuse | How many times the engine can use one frame of the memory, from 1 to 32. At the maximum, there is no limit. |
| P4 loudness | How much louder a frame of the memory must be, from -6 dB to 12 dB. |

The engine does not replace silence. After it uses a frame of the memory,
it tries the next frame of the memory first. Thus a memory continues to
play for some time.

HOLD: the memory stops while hold is on. It does not take new frames, and
its frames do not become older.

Note: the output is usually louder than the input.

### Imprint (Spectral)

The engine learns spectra from the input and applies them to the input.

To learn a spectrum, push HOLD (or set the HOLD input high) while the input
plays the sound to learn. Release HOLD to stop. If MORPH is below the
center, the engine learns curve A. If MORPH is above the center, it learns
curve B.

| Knob | Function |
|---|---|
| P1 morph | Selects a mix of curve A (minimum) and curve B (maximum). |
| P2 depth | At the center, there is no change. Turn clockwise to apply the curve. Turn counterclockwise to apply the opposite of the curve. |
| P3 | Filter: tilt, a slope from -6 dB to +6 dB for each octave, around 1 kHz. Gate: threshold, from -12 dB to +24 dB above the curve. |
| P4 smooth | Filter: makes the curve smoother. Gate: makes the gate slower. |

| Variant | What occurs |
|---|---|
| Filter | The input gets the shape of the curve. At the minimum of DEPTH, the engine removes the shape of the curve from the input. If the output becomes louder than the input, the engine decreases it slowly to the level of the input. |
| Gate | The curve is a floor. With DEPTH clockwise, the engine decreases the parts of the input that are below the floor. With DEPTH counterclockwise, it decreases the parts that are above the floor. |

Use Gate to remove a constant noise: learn the noise alone, then turn DEPTH
clockwise.

Note: before the engine learns a curve, Filter does not change the input,
and Gate uses a floor at -100 dB.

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

### Sieve (Spectral)

The engine selects some parts of the spectrum. It decreases the selected
parts or the parts that are not selected.

| Knob | Function |
|---|---|
| P1 count | The number of parts: 1 to 64 peaks, or 1 to 32 blocks. |
| P2 rate | How frequently the engine selects again, from 0.25 to 50 times each second. At the maximum, it selects again for each frame. |
| P3 width | The width of each part. |
| P4 depth | How much the engine decreases the parts. At zero, there is no change. At the maximum, the parts become silent. |

| Variant | What occurs |
|---|---|
| Keep loudest | The engine selects the loudest peaks and decreases all other parts. |
| Drop loudest | The engine decreases the loudest peaks. |
| Keep blocks | The engine selects blocks at random and decreases all other parts. |
| Drop blocks | The engine decreases blocks that it selects at random. |

### Blur (Spectral)

The engine keeps the recent frames of the input. Above SPLIT, it plays one
of these frames in place of the current frame. Below SPLIT, the output is
the input.

| Knob | Function |
|---|---|
| P1 range | How far back the engine can go, from 0.05 s to 2 s. |
| P2 step | The size of the movements between frames. |
| P3 split | The frequency above which the engine changes the sound, from 20 Hz to 10 kHz. |
| P4 | Drunk: stay, the probability that the engine stays on the same frame. Weave: pattern, one of four patterns. |

| Variant | What occurs |
|---|---|
| Drunk | The engine moves back or forward at random. |
| Weave | The engine moves in a fixed pattern of steps forward and back. |

HOLD: the engine stops taking new frames while hold is on. It continues to
move among the frames that it has.

### Waver (Spectral)

The engine moves the frequencies above FLOOR. In Waver and Warp, the
movement changes slowly, at RATE. In Waver CV and Warp CV, you set the
movement with P2 or with a CV.

| Knob | Function |
|---|---|
| P1 | Waver and Waver CV: stretch, from 0.5 to 4. At one third of the range, it is 1 and there is no change. Warp and Warp CV: bend, from 0.33 to 3. |
| P2 | Waver and Warp: rate of the movement, from 0.02 Hz to 10 Hz. Waver CV and Warp CV: swing, the position of the movement. At the minimum, there is no change. At the maximum, the full stretch or bend of P1. |
| P3 floor | The engine does not change the frequencies below this frequency, from 20 Hz to 2 kHz. |
| P4 | Waver: shape, from a smooth movement (minimum) to a movement in steps (maximum). Warp: depth of the movement. Waver CV and Warp CV: smooth, the time to go to a new swing, from 0 to 0.5 s. |

| Variant | What occurs |
|---|---|
| Waver | The spectrum moves between its usual shape and a stretched shape. A stretched spectrum is not harmonic: the sound becomes like a bell. Below 1, the spectrum becomes narrower. |
| Warp | The engine bends the frequency axis. The partials move to the bottom or to the top. |
| Waver CV | As Waver, but P2 and its CV set the movement. |
| Warp CV | As Warp, but P2 and its CV set the movement. |

Example: connect an envelope to the CV input of P2 and select Waver CV. Each
note starts with a stretched spectrum and goes back to a harmonic spectrum.

### Ringing (Spectral)

The engine divides a part of the spectrum into bands, the bells. Then it
changes the order of the bells, as bell ringers change the order of church
bells. Each bell keeps its sound, but the engine moves the sound to the
position of the bell.

| Knob | Function |
|---|---|
| P1 rate | The number of changes each second, from 0.25 to 16. |
| P2 bells | The number of bells, from 3 to 12. |
| P3 width | The part of the spectrum, from 1 to 8 octaves above 100 Hz. |
| P4 blend | At the maximum, the output is the changed spectrum. At zero, it is the input. |

| Variant | What occurs |
|---|---|
| Plain Hunt | Each bell moves one position at each change. It goes to the last position and back to the first. |
| Plain Bob | As Plain Hunt, with a different change at the end of each lead. The bells come back to their first order after more changes. |
| Grandsire | A different method for an odd number of bells. With an even number, the last bell does not move. |

HOLD: a push, or a rising edge at the input, puts the bells back into their
first order and starts the changes again. Connect a clock to the HOLD input
to keep the changes in time with the clock.

## The panel

The tree on the panel is figure 1045 of J. C. Loudon, *Arboretum et
fruticetum britannicum* (London, 1844). The scan is on Wikimedia Commons,
from the Internet Archive, with the mark "No restrictions".
`tools/panels/trace_plate.py` traces it.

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
- Bubbler: after `+bubbler~` by Tom Erbe.
- Plane, Self FM, Loop hunter: new processes, from ideas only.
- Packets: after `phasor` in CDP.
- Accumulate: after `focus accu` and `superaccu` in CDP.
- Fold: after `specfold`, `strange invert` and `focus exag` in CDP.
- Arpeggiate: after `hilite arpeg` and `glisten` in CDP.
- Deja vu: after `selfsim` in CDP.
- Imprint: after `+morphfilter~` and `+spectralgate~` by Tom Erbe.
- Sieve: after `hilite trace`, `blur suppress` and `blur scatter` in CDP.
- Blur: after `blur drunk` and `blur weave` in CDP.
- Waver: after `strange waver` in CDP.
- Ringing: after `speculate` in CDP. The methods are from their place
  notation.
