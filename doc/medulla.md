# medulla

![medulla](../img/medulla.png)

**Takes a recording apart into its tonal core, its noisy rind and what is
neither, and plays the three back at their own speed, direction and pitch.**

*medulla* is Latin for "marrow, pith, the inmost part".

medulla records up to a minute of audio, or loads a WAV, FLAC or MP3 file,
and separates it into three parts that add back up to the original:

- **H**, harmonic: what holds still in pitch, the notes and their partials;
- **P**, percussive: what spreads across the spectrum, the hits, the breath,
  the noise;
- **R**, residual: what is clearly neither, if you ask for it (**margin**).

The separation is done once per buffer, off the audio thread, by median
filtering of the spectrogram (Fitzgerald 2010; the margin and the residual
from Driedger, Mueller and Disch 2014). Everything after it is realtime and
takes CV: each part has its own playhead, H is stretched by a phase vocoder
and P and R by an overlap-add, which keeps the hits sharp where a phase
vocoder would smear them (Driedger, Mueller and Ewert 2014).

What medulla adds is **delta**: the two stretches can come apart, one part
slower than the original and the other faster, so the body of a sound and its
grain drift out of step.

## The panel

| row | contents |
|---|---|
| top | the display: the buffer, H above the line in yellow, P below in blue, the loop, the three heads with their direction, and a status line |
| buffer | **in L**, **in R**, **rec** (button) and its **rec** jack, **clear**; then the analysis knobs **h len**, **p len**, **bias**, **margin** |
| time | **stretch**, **delta**, loop **start** and **end**, **freeze** and **rev** buttons, the **reset** jack; **pitch**; the three levels **h**, **p**, **r** |
| jacks | under each knob or button its CV or gate input; **pos** under **reset** |
| bottom | outputs **h**, **p**, **r** and **mix** as L / R pairs, then **pos** and **eoc** |

## Getting a sound in

| control | function |
|---|---|
| **rec** | starts and stops a recording; its light is on while recording. A recording always starts at the beginning of the buffer and stops by itself at **Max length** |
| **rec** jack | a gate (records while high) or a trigger that starts and stops, from the menu |
| **in L**, **in R** | the input. With **in R** patched when the recording starts, it is stereo |
| **clear** | empties the buffer |

Or drop a file on the module, or use **Load audio...** in the menu. A file
longer than **Max length** is cut, and the display says TRUNCATED; a file at
another sample rate is converted. Files are read as full scale = 5 V.

When a recording ends, or a file is in, the display shows ANALYZING with a
percentage. A minute of stereo takes about a second. Until the new analysis is
ready the old buffer, if there is one, keeps playing; then the new one takes
its place, the heads keeping their place in the loop.

A buffer shorter than 0.17 s (8192 samples) is refused: TOO SHORT.

## The separation

These four have no CV: each change means a new analysis, which starts half a
second after the knob stops moving.

| control | function |
|---|---|
| **h len** | 50 ms to 1 s, default 200 ms: how long a sound must hold its pitch to count as tonal. Longer, and only the steadiest notes stay in H |
| **p len** | 100 Hz to 4 kHz, default 500 Hz: how wide a sound must spread across the spectrum to count as percussive. Wider, and only the broadest noise goes to P |
| **bias** | -1 to +1: below 0 more goes to H, above 0 more to P |
| **margin** | 1 to 4. At 1 every bit of sound goes to H or to P, and R is silent. Above 1 a sound must be that much more tonal than noisy to count as H, or the other way round for P; what is neither goes to R |

H + P + R always add up to the original.

## Time

| control | function |
|---|---|
| **stretch** | 1/8x to 32x the original duration, with 1 V/oct CV: +1 V doubles the duration. Pitch does not change |
| **delta** | -4 to +4 octaves, with 1 V/oct CV. At +2 and stretch 1x, H plays at half speed and P at double; at -2 the other way round. Each part stops at 1/16x and 64x |
| **start**, **end** | the loop, as a fraction of the buffer, each with 0-10 V CV added. Start past end swaps them. The loop is at least 0.17 s |
| **freeze** | holds every head where it is: the sound goes on, from that instant. The button latches; the gate jack is polyphonic, channel 1 freezing H, 2 P and 3 R, and a mono cable all three |
| **rev** | plays backwards. The button latches; the gate jack is polyphonic like **freeze**, and flips the button: with the button on, a high gate plays that part forwards |
| **reset** | a trigger: every head back to the start of its direction |
| **pos** | patched, the heads stop moving by themselves and sit where the voltage puts them, 0 V the loop start, 10 V its end: scrubbing. Polyphonic like **freeze**. How fast the voltage moves is the stretch, and which way it moves is the direction: **rev** has no effect while scrubbing |

Playing H backwards plays each moment's spectrum backwards in time: notes
swell up and stop instead of sounding and decaying, though each note is
still a note. P and R are read backwards grain by grain, like a tape.

A stretched P repeats its hits: past 2x each attack is followed by a short
flutter, and noisy tails turn grainy. That is the price of keeping the hits
sharp, and it is what the menu's OLA settings shape.

## Pitch

| control | function |
|---|---|
| **pitch** | -24 to +24 semitones, with 1 V/oct CV. Polyphonic like **freeze**: patch three channels to send each part its own transposition |

Pitch never changes speed, and nothing keeps the formants: an octave up is
thin and toy-like, an octave down is large and dark. H moves its partials;
P and R read their grains faster or slower, which moves their spectrum up or
down, though a pure tone in P does not land exactly on the new pitch.

## Mix and outputs

| control / jack | function |
|---|---|
| **h**, **p**, **r** | the level of each part in **mix**, 0 to 200%, each with 0-10 V CV added (10 V = +100%) |
| **h**, **p**, **r** outputs | each part alone, L and R, at its own level (the knobs only set **mix**). A mono buffer comes out of both |
| **mix** | the three parts summed by the level knobs |
| **pos** | three channels: where the H, P and R heads are in the loop, 0-10 V |
| **eoc** | three channels: a 1 ms trigger when each head wraps or reaches its end |

At stretch 1x, delta 0 and pitch 0, **mix** is the original, delayed by half
the PV window (43 ms at the default 4096 and 48 kHz).

## The menu

| item | function |
|---|---|
| **Load audio...**, **Save buffer as...** | load a file, or write the buffer as a 32-bit float WAV |
| **Export stems...** | H, P and R, unstretched, as `<name>_H.wav`, `<name>_P.wav` and `<name>_R.wav` (R only above margin 1) |
| **Export stretched render...** | one pass of the H head over the loop at the knob settings (no CV, no freeze), as `<name>_render.wav`; with **Include stretched stems**, each part too |
| **Clear buffer** | as the button |
| **Max length** | 15, 30, 45 or 60 s, for the next recording or load |
| **REC input** | Gate or Toggle |
| **Normalize** | after a recording or a load, raise the peak to 5 V |
| **Analysis** | **FFT size** 2048 / 4096 / 8192: larger separates tones better and smears time more. **Mask** Soft (default) or Binary: each bit of sound shared out between the parts, or given whole to one. **Stereo mask** Linked (from the mid; the stereo image stays put) or Independent |
| **Stretch engine** | **PV window** 2048 / 4096 / 8192: larger is smoother on long stretches, smeared on attacks. **PV phase**: Phase locked (default, the cleanest), Standard (phasier), Random (every frame new phases: at 32x and 8192, a still cloud). **Stereo phase** Linked keeps the stereo image, Independent lets it wander. **OLA window** 256 / 512 / 1024 for P and R: shorter keeps hits sharp and tails grainy. **OLA jitter** Off / Low / High: scatters the grains, breaking up repetition at long stretches and in freeze. **OLA reverse grains**: On, backwards like a tape; Off, the order runs backwards but each grain forwards, so the hits stay recognizable. **Pitch quantize** to semitones |
| **Playback** | **Loop mode**: Independent (each head wraps by itself), Sync to H (when H wraps, P and R start over), One-shot (each head stops at the end). **One-shot end**: Silence or Hold (keeps sounding the last moment). **R follows** P's stretch or H's. **Delta in scrub**: Ignore, or Offset P and R from H by delta x 5% of the loop |

## Files and patches

medulla never stores audio in the patch. A patch keeps the path of the file
the buffer came from, and loads it again when it opens.

- A recording is **UNSAVED** (the display says so) until you save it with
  **Save buffer as...**; from then on the patch remembers the saved file. An
  unsaved recording is gone when the patch is closed.
- If the file is missing when the patch opens, the buffer is empty and the
  display says FILE MISSING with the name; the path is kept until you clear
  or load something else.
- A duplicated module loads the same file. An unsaved recording is not
  copied.

## Memory and CPU

A minute of stereo at 48 kHz is about 23 MB a part: the original and the
three parts make 92 MB, more for a moment while a new analysis is built, and
twice that at 96 kHz. Playback costs about 1% of a core at 48 kHz.

## References

- D. Fitzgerald, *Harmonic/Percussive Separation Using Median Filtering*,
  DAFx-10, 2010.
- J. Driedger, M. Mueller, S. Disch, *Extending Harmonic-Percussive
  Separation of Audio Signals*, ISMIR 2014.
- J. Driedger, M. Mueller, S. Ewert, *Improving Time-Scale Modification of
  Music Signals Using Harmonic-Percussive Separation*, IEEE Signal
  Processing Letters 21(1), 2014.
- J. Laroche, M. Dolson, *Improved Phase Vocoder Time-Scale Modification of
  Audio*, IEEE TSAP 7(3), 1999.
- P. Nasca, *Paul's Extreme Sound Stretch*.
