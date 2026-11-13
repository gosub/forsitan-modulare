# medulla

![medulla](../img/medulla.png)

**Takes a recording apart into its tonal core and its noisy rind, and plays
the two back at their own speed, direction and pitch. In BEAT mode it
stretches a drum loop without stretching its hits.**

*medulla* is Latin for "marrow, pith, the inmost part".

medulla records up to a minute of audio, or loads a WAV, FLAC or MP3 file,
and separates it into two parts that add back up to the original:

- **H**, harmonic: what holds still in pitch, the notes and their partials;
- **P**, percussive: what spreads across the spectrum, the hits, the breath,
  the noise.

The separation is done once per buffer, off the audio thread, by median
filtering of the spectrogram (Fitzgerald 2010). Everything after it is
realtime and takes CV. H is stretched by a phase vocoder and P by an
overlap-add, which keeps the hits sharp where a phase vocoder would smear
them (Driedger, Mueller and Ewert 2014).

There are two ways to play the buffer back:

- **FREE**: two playheads, one per part, at the stretch, direction and pitch
  you set. For anything.
- **BEAT**: for rhythmic loops. The buffer is cut at every attack. Each hit
  comes out exactly as recorded, sample for sample, and lands where it
  belongs in the new tempo; only the tails between the hits are stretched,
  and for each part you choose whether its tails stretch or ring out at
  their own length. A clock can set the tempo.

## The panel

| row | contents |
|---|---|
| top | the display: the buffer, H above the line in yellow, P below in blue, a tick for every hit found, the loop, the heads with their direction, and a status line with the tempo found |
| first | **in L**, **in R**, **rec** (button) and its **rec** jack, **clear**; the **free / beat** switch; the analysis on trimpots, the separation (**h len**, **p len**, **bias**) above the slices (**sens**, **hold**, **hit**, **quant**), and the **onset / grid** switch |
| second | **stretch**, loop **start** and **end**, **freeze** and **rev**, **pitch**, the **tails** switch, the **clock** and **trig** jacks, the levels **hrmn** and **perc** |
| third | under each knob or button its CV or gate input; **pos**, **reset** under **clock**, **slot** under **trig** |
| bottom | outputs **pos**, **eoc** and **hit**, then **hrmn**, **perc** and **mix** as L / R pairs |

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

## The analysis

These have no CV: each change means a new analysis, which starts half a
second after the knob stops moving.

| control | function |
|---|---|
| **h len** | 50 ms to 1 s, default 200 ms: how long a sound must hold its pitch to count as tonal. Longer, and only the steadiest notes stay in H |
| **p len** | 100 Hz to 4 kHz, default 500 Hz: how wide a sound must spread across the spectrum to count as percussive. Wider, and only the broadest noise goes to P |
| **bias** | -1 to +1: below 0 more goes to H, above 0 more to P. A gentle control: on a steady tone it moves a few percent |
| **sens** | 0 to 100%, default 50%: how sharp an attack must be to count as a hit. Low, only the clear hits; high, ghost notes too |
| **hold** | 10 to 500 ms, default 30 ms: after a hit, no other within this long. Up, a flam or a rattle counts as one hit |
| **hit** | 10 to 200 ms, default 60 ms: the longest a hit lasts. A hit ends when its noisy part has fallen 12 dB, or at this length, whichever is first |
| **quant** | 0 to 100%: in BEAT, how far each hit is moved towards the grid (below). At 100% a loosely played loop plays tight; the hits are still cut where they were played |
| **onset / grid** | where the buffer is cut: at the hits found, or on a fixed grid of the buffer's beats in steps (1/16 by default, **Slices > Grid** in the menu). On the grid **sens**, **hold** and **quant** do nothing |

H + P always add up to the original. **sens**, **hold**, **hit**, **quant** and
the switch only find the hits again, which takes a few milliseconds rather than
a new separation.

The display's status line shows the tempo found and the beats in the buffer
(the tempo is rounded so the buffer holds whole beats).

## Time

| control | function |
|---|---|
| **stretch** | 1/8x to 32x the original duration, with 1 V/oct CV: +1 V doubles the duration. Pitch does not change. With a **clock** patched, see below |
| **start**, **end** | the loop, as a fraction of the buffer, each with 0-10 V CV added. Start past end swaps them. The loop is at least 0.17 s |
| **freeze** | holds the sound where it is. The button latches; the gate jack is polyphonic, channel 1 freezing H and 2 P, and a mono cable both |
| **rev** | plays backwards. The button latches; the gate jack is polyphonic like **freeze**, and flips the button: with the button on, a high gate plays that part forwards |
| **reset** | a trigger: back to the start of the loop (the end, in reverse) |
| **pos** | patched, the playback stops moving by itself and sits where the voltage puts it, 0 V the loop start, 10 V its end: scrubbing. Polyphonic like **freeze**. How fast the voltage moves is the stretch, and which way it moves is the direction: **rev** has no effect while scrubbing |

### FREE

Each part has its own head, so with the polyphonic jacks H and P can freeze,
reverse, scrub and transpose apart. Playing H backwards plays each moment's
spectrum backwards in time: notes swell up and stop instead of sounding and
decaying, though each note is still a note. P is read backwards grain by
grain, like a tape.

A stretched P repeats its hits: past 2x each attack is followed by a short
flutter, and noisy tails turn grainy. That is what BEAT is for.

At stretch 1x and pitch 0, **mix** is the original, delayed by half the PV
window (43 ms at the default 4096 and 48 kHz).

### BEAT

Set the switch to **beat**. The buffer is cut at every attack medulla found
(the ticks on the display), and each piece is a hit followed by its tail:

- **every hit lands on the grid of the new tempo**: at 2x, a hit half a second
  into the loop comes out at one second;
- **the hits are copied exactly**, sample for sample, at any stretch and any
  pitch;
- **the tails take up the stretch**, each to fill the time until the next hit.

The **tails** switch says which parts' tails are stretched:

| position | what you hear |
|---|---|
| **h** | the tonal tails stretch (H through the phase vocoder); the noisy ones keep their own length: slowed down, a kick and a tom ring on, the hats and the snare stay dry and there is air after them |
| **h+p** | both stretch: every hit followed by a tail that fills the time to the next |
| **p** | the noisy tails stretch (P through the overlap-add); the tonal ones keep their own length |

A tail that keeps its length plays as recorded and ends where it ended: slowed
down there is silence before the next hit, like a drummer playing the same
pattern slower; sped up, the next hit cuts it short.

In BEAT:

- nothing is delayed: at stretch 1x the output is the input itself;
- **pitch** transposes the stretched tails only; the hits, and the tails that
  keep their length, stay as recorded;
- **rev** plays the pieces in reverse order, each piece forwards: the rhythm
  backwards, not the sound;
- **freeze** holds the moment it is at, hit or tail;
- **pos** scrubs through the new timeline;
- one cursor plays both parts: on the polyphonic jacks, channel 1 counts.

Sped up a long way, the gaps between hits can get shorter than the hits
themselves; then the hits are cut short, with a fade, to keep the tempo.

A buffer with no attacks (a drone) plays in BEAT as one long tail, as in FREE.

### Slots

Each piece between two cuts is a **slot**. Patch **trig** and playback stops
and waits: every trigger plays the slot **slot** points at, at the current
stretch, pitch and tails. A new trigger cuts the slot playing with a 1 ms
fade. **Slices > SLOT input** in the menu says how the voltage picks a slot:

- **0..10 V across the slots**: the whole range spread over them, handy from
  a sequencer or an LFO;
- **1/12 V per slot**: 0 V is the first, each semitone the next, handy from
  a keyboard.

**Slices > TRIG plays** says what a trigger does: **One-shot** plays the slot
and stops, **Gate** plays while the gate is high (at most the slot), **Thru**
plays the slot and goes on into the next ones.

In FREE a trigger sends both heads to the start of the slot and they go on
from there.

## Clock

Patch a clock into **clock** and the loop lasts its beats at the clock's
tempo: a 4-beat loop recorded at 100 bpm under a 120 bpm clock lasts 2 s. The
beats come from the tempo medulla found (**Loop beats: Auto** in the menu) or
are set in the menu. **stretch** becomes a multiplier in powers of two: at 1x
(its default) the loop lasts exactly its beats, at 2x twice as long, at 1/2x
half; in between it snaps to the nearest.

The loop restarts on beat 1 after a **reset**, and on every downbeat after
that it is put back on time if it has drifted by more than 5 ms. A clock that
stops for 2 s hands the stretch back to the knob. Pulses per beat are in the
menu (1, 2, 4 or 24).

It works in both modes; BEAT is the one that keeps the hits on the clock's
grid.

## Pitch

| control | function |
|---|---|
| **pitch** | -24 to +24 semitones, with 1 V/oct CV. Polyphonic like **freeze**: patch two channels to send each part its own transposition |

Pitch never changes speed, and nothing keeps the formants: an octave up is
thin and toy-like, an octave down is large and dark. H moves its partials;
P reads its grains faster or slower, which moves its spectrum up or down,
though a pure tone in P does not land exactly on the new pitch.

## Mix and outputs

| control / jack | function |
|---|---|
| **hrmn**, **perc** | the level of each part in **mix**, 0 to 200%, each with 0-10 V CV added (10 V = +100%) |
| **hrmn**, **perc** outputs | each part alone, L and R (the levels only set **mix**). A mono buffer comes out of both |
| **mix** | the two parts summed by the level knobs |
| **pos** | two channels: where the H and P heads are in the loop, 0-10 V |
| **eoc** | two channels: a 1 ms trigger when each head wraps or reaches its end |
| **hit** | a 1 ms trigger at every hit played: in BEAT as each hit starts (a triggered slot too), in FREE as the H head passes an attack |

## The menu

| item | function |
|---|---|
| **Load audio...**, **Save buffer as...** | load a file, or write the buffer as a 32-bit float WAV |
| **Export stems...** | H and P, unstretched, as `<name>_H.wav` and `<name>_P.wav` |
| **Export stretched render...** | one pass of the loop at the knob settings, in the current mode (no CV, no freeze; with a clock, the stretch it gave at that moment), as `<name>_render.wav`; with **Include stretched stems**, each part too |
| **Clear buffer** | as the button |
| **Max length** | 15, 30, 45 or 60 s, for the next recording or load |
| **REC input** | Gate or Toggle |
| **Normalize** | after a recording or a load, raise the peak to 5 V |
| **Analysis** | **FFT size** 2048 / 4096 / 8192: larger separates tones better and smears time more. **Stereo mask** Linked (from the mid; the stereo image stays put) or Independent |
| **Stretch engine** | **PV window** 2048 / 4096 / 8192: larger is smoother on long stretches, smeared on attacks. **PV phase**: Phase locked (default, the cleanest), Standard (phasier), Random (every frame new phases: at 32x and 8192, a still cloud). **Stereo phase** Linked keeps the stereo image, Independent lets it wander. **OLA window** 256 / 512 / 1024 for P: shorter keeps hits sharp and tails grainy. **OLA jitter** Off / Low / High: scatters the grains, breaking up repetition at long stretches and in freeze. **OLA reverse grains** (FREE): On, backwards like a tape; Off, the order runs backwards but each grain forwards, so the hits stay recognizable. **Pitch quantize** to semitones |
| **Playback** | **Loop mode**: Independent (each head wraps by itself), Sync to H (when H wraps, P starts over), One-shot (playback stops at the end). **One-shot end**: Silence or Hold (keeps sounding the last moment) |
| **Slices** | **Grid** 1/4, 1/8, 1/16 (default), 1/32: the grid **grid** cuts on and **quant** pulls towards. **SLOT input** and **TRIG plays**, see Slots |
| **Clock** | **Pulses per beat** 1 / 2 / 4 / 24. **Loop beats** Auto (from the tempo found) or 1 to 32 |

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
two parts make 69 MB, more for a moment while a new analysis is built, and
twice that at 96 kHz. Playback costs about 1% of a core at 48 kHz, in either
mode.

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
