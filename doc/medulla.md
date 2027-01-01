# medulla

![medulla](../img/medulla.png)

**medulla divides a recording into a tonal part and a noisy part. It plays the
two parts slower, faster, in reverse or at a different pitch, each with its own
level. In BEAT mode, it stretches a drum loop but does not stretch the hits. It
can also cut the loop into slices.**

*medulla* is Latin for "marrow, pith, the inmost part".

The module records up to one minute of audio, or loads a WAV, FLAC or MP3 file.
It divides the audio into two parts. The sum of the two parts is the initial
recording:

- **H**, harmonic: the sounds that keep their pitch, for example notes.
- **P**, percussive: the sounds that have many frequencies at the same time, for
  example hits, breath and noise.

The module does this analysis one time for each recording. After this, all
controls operate in real time and accept CV. The module uses a different method
to stretch each part: a phase vocoder for H, and short overlapped grains for P.
Thus the notes stay smooth and the hits stay sharp. The methods are from
Fitzgerald (2010) and from Driedger, Mueller and Ewert (2014) (refer to
References).

There are two modes:

- **FREE**: one playhead plays the two parts, at the speed, direction and pitch
  that you set. Use it for all sounds.
- **BEAT**: for loops with a rhythm. The module cuts the recording at each hit.
  The hits do not change. They move to their correct time in the new tempo. Only
  the sound between the hits (the tail) becomes longer or shorter. A clock can
  set the tempo.

In this manual, the **buffer** is the audio in the module. The **region** is the
part of the buffer that plays.

## The panel

| row | contents |
|---|---|
| top | The display. It shows H in yellow above the line and P in blue below it, a tick for each hit, the region, the playhead and its direction, and a line with the tempo. Click to select a slot. Drag to select more than one. |
| first | **rec** (button), its jack, and **clear**. The **free / beat** switch and the **tails** switch. The trimpots **sens**, **hold**, **body**, **quant** and **div**. The **onset / grid** switch. |
| second | **stretch**, **start**, **len**, the **free / slots** switch, **freeze**, **rev**, **pitch**, **trig** (button), the **play** switch, and the **hrmn** level with its CV. |
| third | The CV or gate input of each control, below it. **pos** is below **play**. The **perc** level with its CV. |
| bottom | The inputs **in L**, **in R** and **clock**. The outputs **pos**, **eoc** and **hit**, and the stereo outputs **hrmn**, **perc** and **mix**. |

## Getting a sound in

| control | function |
|---|---|
| **rec** | Starts and stops a recording. The light is on during the recording. The recording starts at the beginning of the buffer. It stops automatically at **Max length**. |
| **rec** jack | A gate (the module records while it is high), or a trigger that starts and stops. Select this in the context menu. |
| **in L**, **in R** | The inputs. If **in R** is connected when the recording starts, the recording is stereo. |
| **clear** | Empties the buffer. |

To load a file, drop it on the module or use **Load audio...** in the context
menu. If the file is longer than **Max length**, the module cuts it and the
display shows TRUNCATED. If the file has a different sample rate, the module
converts it. Full scale is 5 V.

After a recording or a load, the display shows ANALYZING and a percentage. One
minute of stereo audio needs approximately 1 s. During this time the old buffer
continues to play. Then the new buffer starts at the same position in the
region.

If the buffer is shorter than 0.17 s (8192 samples), the display shows TOO SHORT
and the module does not use it.

## The analysis

These controls have no CV. When you change one of the first three, the module
makes a new analysis, half a second after the last movement. They are sliders in
the context menu, in **Analysis**:

| control | function |
|---|---|
| **H length** | From 50 ms to 1 s, default 200 ms. How long a sound must keep its pitch to go into H. At high values, only the most stable notes stay in H. |
| **P length** | From 100 Hz to 4 kHz, default 500 Hz. How wide the frequencies of a sound must be to go into P. At high values, only the widest noise goes into P. |
| **Bias** | From -1 to +1. Below 0, more sound goes into H. Above 0, more sound goes into P. The effect is small. |
| **sens** | From 0 to 100%, default 50%. At low values, the module finds only the clear hits. At high values, it also finds the quiet hits. |
| **hold** | From 10 to 500 ms, default 60 ms. The minimum time between two hits. At high values, a group of fast hits is one hit. |
| **body** | From 10 to 200 ms, default 60 ms. The maximum length of a hit. BEAT copies this part without changes. A hit ends earlier if its noise goes down by 12 dB. |
| **quant** | From 0 to 100%. In BEAT, how much each hit moves to the grid. At 100%, all hits are on the grid. The cuts stay at the played hits. |
| **div** | The grid: 1 bar, 1/2, 1/4, 1/8, 1/16 (the default) or 1/32. It starts at the start of the buffer and follows the tempo that the module found. |
| **onset / grid** | Where the module cuts the buffer: at the hits, or on the grid. On the grid, **sens**, **hold** and **quant** have no effect. |

The trimpots and the switch do not start a new analysis. The module finds the
hits again in some milliseconds.

To keep the cuts, use **Analysis > Freeze slices** in the context menu. Then
**sens**, **hold**, **body**, **quant**, **div** and **onset / grid** have no
effect, and a new analysis of the same buffer also keeps the cuts. The display
shows SLICES FROZEN. A new recording or a new file gets new cuts.

The display shows the tempo and the number of beats in the buffer. The module
adjusts the tempo so that the buffer has a whole number of beats.

## Time

| control | function |
|---|---|
| **stretch** | From 1/8 to 32 times the initial length. The CV is 1 V/oct: +1 V makes the sound two times as long. The pitch does not change. If a **clock** is connected, refer to Clock. |
| **start**, **len** | The start and the length of the region, each with a CV. They are fractions of the buffer, or slots (refer to The region and how it plays). |
| **free / slots** | Selects fractions or slots for **start** and **len**. |
| **freeze** | Holds the sound at its position. The button stays on until you push it again. The jack is a gate. |
| **rev** | Plays in reverse. The button stays on until you push it again. A high gate at the jack changes the direction that the button sets. |
| **pos** | If connected, the voltage sets the position of the playhead. 0 V is the start of the region, and 10 V is its end. The speed and the direction of the voltage set the speed and the direction of the sound. **rev** has no effect. |

The jacks are mono. They use channel 1 of a polyphonic cable. H and P always play
the same moment of the buffer.

### The region and how it plays

**start** and **len** set the region. The switch sets how they operate:

- **free**: they are fractions of the buffer. With **start** at the minimum and
  **len** at the maximum, the region is the full buffer. The region stops at the
  end of the buffer. Its minimum length is 0.17 s. In BEAT, the start moves to
  the nearest cut.
- **slots**: they count slots. A **slot** is the part of the buffer between two
  cuts. **start** selects the first slot. **len** sets the number of slots. With
  **len** at 1, one slot plays.

When the region moves, the slots stay in the same positions. On **slots**, a new
**start** while the module plays starts the region again. A change of **len**, or
of **start** on **free**, does not start it again.

With the mouse on the display:

- Click on a slot to select it.
- Drag to select more slots.
- Click on the region that plays to start it again.

The mouse moves the knobs. Thus you can undo the change.

The CV adds to the knob. On **free**, 10 V is the full buffer. On **slots**,
select one of two functions in **Playback > START / LEN input, snapped**:

- **0..10 V across the slots**: 0 V is the slot of the knob, and 10 V is the last
  slot. Use it with a sequencer or an LFO.
- **1/12 V per slot**: each semitone is the next slot. Use it with a keyboard.

Example: set **len** to 1 and **play** to **once**. Send a sequence to **start**
and a trigger to **trig** at the same time. The module plays the slices of the
loop in a new order.

The **play** switch:

| position | function |
|---|---|
| **loop** | The region repeats. |
| **once** | The region plays one time after a trigger, and then stops. **Playback > One-shot end** selects what follows: Silence, or Hold (the last moment continues). |
| **pong** | The region plays to its end and back. In BEAT, the order of the pieces is reversed, but each piece plays forward. |

**trig** (the button or the jack) starts the region again from its start. In
reverse, it starts from its end. In **once**, it starts the sound. The light is on
while the region plays.

- In BEAT, a 2 ms crossfade prevents a click.
- In FREE, you hear the start half a PV window after the trigger (43 ms at the
  default of 4096, at 48 kHz).
- **Playback > TRIG input behaviour** selects Trigger or Gate. With Gate,
  **once** plays only while you hold the button or the gate is high.

### Change of slot (BEAT)

This setting selects when a new slot starts while a different slot plays. It is in
**Playback > Change of slot**:

| choice | function |
|---|---|
| **At once** | The new slot starts immediately. Use it to play the slots by hand. |
| **At the slice's end** | The default. The current piece ends, and then the new slot starts. |
| **At the region's end** | The full region ends first. |
| **On the next beat** | The new slot starts on the next beat of the **clock**. With no clock, or if the clock stopped, it starts at the end of the slice. |

While a slot waits, the display shows its outline. If you select more than one,
only the last one plays. While you drag with the mouse, nothing starts. To start
the slot that waits immediately, use **trig** or click on it.

Note: the slices between hits have different lengths. Thus a change at the end of
a slice can move the beat. To keep the beat, set the switch to **grid**, or use a
clock and **On the next beat**.

In **once**, a slot that waits starts only with the next trigger. With **freeze**
or **pos**, a change is immediate.

### Retrigger (BEAT)

This setting selects what occurs to the current sound when the region starts
again. It is in **Playback > Retrigger**:

- **Mode**:
  - **Choke** (the default): the current sound stops.
  - **Overlap**: the current sound continues below the new one, as a copy. There
    can be three copies. The module does not stretch or transpose the copies.
- **Voices full**, when the three copies play:
  - **Steal the oldest** (the default): the oldest copy stops in 2 ms.
  - **Ignore the new trigger**.
- **Overlap end**:
  - **at the slot's end**: a copy stops where its slot ends at the current
    stretch.
  - **when its tail ends**: a copy plays its full length.

### FREE

One playhead plays the two parts. In reverse, the notes of H become louder and
then stop. P plays in reverse grain by grain, as tape does.

Above 2x, each hit in P repeats quickly, and noisy sounds become grainy. Use BEAT
to prevent this.

With stretch at 1x and pitch at 0, **mix** is the initial recording, later by half
a PV window (43 ms at the default).

### BEAT

Set the switch to **beat**. The module cuts the buffer at each hit. Each piece is
a hit and its tail:

- **The hits move to the new tempo.** At 2x, a hit at 0.5 s plays at 1 s.
- **The hits do not change.** The module copies them sample by sample.
- **The tails fill the time** to the next hit.

The **tails** switch selects which tails the module stretches:

| position | what you hear |
|---|---|
| **h** | Only the tonal tails become longer. In a slow loop, a kick and a tom continue, but the hats and the snare stay short. |
| **h+p** | The two tails become longer. Each tail continues to the next hit. |
| **p** | Only the noisy tails become longer. |

A tail that does not stretch plays as recorded. In a slow loop, a silence follows
it. In a fast loop, the next hit stops it.

In BEAT:

- There is no delay. At 1x, the output is the same as the recording.
- **pitch** changes only the stretched tails.
- **rev** plays the pieces in reverse order. Each piece plays forward.
- **freeze** holds the current moment, hit or tail.
- **pos** moves through the new timeline.

At very high speeds, there is not sufficient time for each hit. Then the module
makes the hits shorter to keep the tempo.

If the buffer has no hits, it plays as one long tail, as in FREE.

## Clock

If you connect a clock, the region has the length of its beats at the tempo of the
clock. Example: a loop of 4 beats at 100 bpm, with a clock at 120 bpm, is 2 s long.

The module finds the number of beats automatically. You can also set it in
**Loop beats**. **stretch** becomes a multiplier: 1x (the default), 2x, 1/2x and
the other powers of two.

- The region starts on beat 1 after a **trig**.
- In **loop**, if the region is more than 5 ms early or late, the module corrects
  it at the next downbeat. In **once** and **pong**, it does not.
- If the clock stops, the module keeps the last tempo. To use the knob again,
  disconnect the cable.
- If the clock becomes slower than half of its speed, the new tempo starts at the
  second slow pulse.
- **Pulses per beat** is in the context menu: 1, 2, 4 or 24.

The clock operates in the two modes. Only BEAT keeps the hits on the beat.

## Pitch

| control | function |
|---|---|
| **pitch** | From -24 to +24 semitones, with a 1 V/oct CV. It changes the two parts. |

The pitch does not change the speed. The formants move with the pitch: one octave
up is thin, and one octave down is large and dark. In P, a pure tone does not go
exactly to the new pitch.

## Mix and outputs

| control / jack | function |
|---|---|
| **hrmn**, **perc** | The level of each part in **mix**, from 0 to 200%. The CV is from 0 V to 10 V (10 V adds 100%). |
| **hrmn**, **perc** outputs | Each part alone, L and R. The level knobs do not change them. |
| **mix** | The sum of the two parts, with their levels. |
| **pos** | The position in the region, from 0 V to 10 V. |
| **eoc** | A 1 ms trigger when the region repeats, changes direction or ends. |
| **hit** | A 1 ms trigger for each hit. |

If the buffer is mono, the L and R outputs are the same.

In FREE, the sound is later than the playhead by half a PV window. The **hit**,
**eoc** and **pos** outputs have the same delay, and thus they agree with the
sound. To get **pos** without this delay, set **Playback > POS output (FREE)** to
**With the head**. In BEAT, there is no delay.

## The menu

| item | function |
|---|---|
| **Load audio...** | Loads a file. |
| **Save buffer as...** | Saves the buffer as a 32-bit float WAV file. |
| **Export stems...** | Saves H and P without stretch, as `<name>_H.wav` and `<name>_P.wav`. |
| **Export stretched render...** | Saves one pass of the region with the positions of the knobs, as `<name>_render.wav`. It does not use the CV or freeze. With a clock, it uses the stretch at that moment. **Include stretched stems** also saves each part. |
| **Clear buffer** | The same function as the button. |
| **Max length** | 15, 30, 45 or 60 s, for the next recording or load. |
| **REC input** | Gate or Toggle. |
| **Normalize** | Makes the peak 5 V after a recording or a load. |
| **Analysis** | **H length**, **P length**, **Bias** and **Freeze slices**: refer to The analysis. **FFT size** 2048, 4096 or 8192: a large size divides the tones better, but the time is less clear. **Stereo mask**: Linked keeps the stereo image. Independent does not. |
| **Stretch engine**: **PV window** | 2048, 4096 or 8192. A large window is smoother at long stretches, but the hits are less clear. |
| **Stretch engine**: **PV phase** | Standard (the default). Phase locked: the partials are sharper, and up to 5 dB louder at high pitches. Random: at 32x and 8192, the sound becomes a cloud that does not move. |
| **Stretch engine**: **Stereo phase** | Linked keeps the stereo image. Independent lets it move. |
| **Stretch engine**: **OLA window** | 256, 512 or 1024, for P. A short window keeps the hits sharp, but the tails are grainy. |
| **Stretch engine**: **OLA jitter** | Off, Low or High. It moves the grains at random, and thus long stretches repeat less. At 1x and pitch 0, it has no effect. |
| **Stretch engine**: **OLA reverse grains** | For FREE. On: the grains play in reverse, as tape. Off: the order is reversed but each grain plays forward, and thus the hits stay clear. |
| **Stretch engine**: **Pitch quantize** | Moves the pitch to semitones. |
| **Playback** | **One-shot end**, **POS output (FREE)**, **TRIG input behaviour** and **START / LEN input, snapped**. Also **Retrigger (BEAT)** and **Change of slot (BEAT)**. Refer to Time, and to Mix and outputs. |
| **Clock** | **Pulses per beat**: 1, 2, 4 or 24. **Loop beats**: Auto, or 1 to 32. |

## Files and patches

The patch does not contain the audio. It contains the path of the file, and loads
the file again when you open the patch.

- A new recording is **UNSAVED**, and the display shows this. To keep it, use
  **Save buffer as...**. If you close the patch before you save, the recording is
  lost.
- If the module cannot find the file, the buffer is empty and the display shows
  FILE MISSING and the name. The patch keeps the path until you clear the buffer
  or load a different file.
- If you duplicate the module, the copy loads the same file. The copy does not
  get an unsaved recording.

## Memory and CPU

One minute of stereo audio at 48 kHz uses 69 MB. At 96 kHz, it uses two times
this quantity. During a new analysis, the module uses more memory for a short
time. Playback uses approximately 1% of one core at 48 kHz.

## References

- D. Fitzgerald, *Harmonic/Percussive Separation Using Median Filtering*,
  DAFx-10, 2010.
- J. Driedger, M. Mueller, S. Ewert, *Improving Time-Scale Modification of
  Music Signals Using Harmonic-Percussive Separation*, IEEE Signal
  Processing Letters 21(1), 2014.
- J. P. Bello et al., *A Tutorial on Onset Detection in Music Signals*, IEEE
  TSAP 13(5), 2005.
- J. Laroche, M. Dolson, *Improved Phase Vocoder Time-Scale Modification of
  Audio*, IEEE TSAP 7(3), 1999.
- P. Nasca, *Paul's Extreme Sound Stretch*.

BEAT follows a demonstration by teropa ("Stretching a drum loop, not its
hits", November 2026): hits at 1x on the scaled grid, the noisy part of the
tails by overlap-add and the tonal part by phase vocoder.
