# medulla

![medulla](../img/medulla.png)

**Takes a recording apart into its tonal core and its noisy rind, each with
the stretch engine that suits it, and plays them back stretched, reversed or
transposed, with their own levels. In BEAT mode it stretches a drum loop
without stretching its hits, and slices it.**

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

- **FREE**: one playhead for both parts, at the stretch, direction and pitch
  you set. For anything.
- **BEAT**: for rhythmic loops. The buffer is cut at every attack. Each hit
  comes out exactly as recorded, sample for sample, and lands where it
  belongs in the new tempo; only the tails between the hits are stretched,
  and for each part you choose whether its tails stretch or ring out at
  their own length. A clock can set the tempo.

## The panel

| row | contents |
|---|---|
| top | the display: the buffer, H above the line in yellow, P below in blue, a tick for every hit found, the region playing, the head with its direction, and a status line with the tempo found. Click it to pick a slot, drag across it to pick a span |
| first | **rec** (button) and its **rec** jack, **clear**; the **free / beat** switch and the **tails** switch; the slices on trimpots (**sens**, **hold**, **body**, **quant**, **div**) and the **onset / grid** switch |
| second | **stretch**, the region's **start** and **len** and the **free / slots** switch, **freeze** and **rev**, **pitch**, **trig** (button), the **play** switch, the **hrmn** level trimpot with its CV |
| third | under each knob or button its CV or gate input; **pos** under **play**, the **perc** level trimpot with its CV |
| bottom | inputs **in L**, **in R** and **clock**, then the outputs **pos**, **eoc** and **hit**, **hrmn**, **perc** and **mix** as L / R pairs |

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
its place, the head keeping its place in the region.

A buffer shorter than 0.17 s (8192 samples) is refused: TOO SHORT.

## The analysis

These have no CV: each change means a new analysis, which starts half a
second after the control stops moving. The separation's own three are
sliders in the menu, under **Analysis**, since they are set once per sound
rather than played:

| control | function |
|---|---|
| **H length** | 50 ms to 1 s, default 200 ms: how long a sound must hold its pitch to count as tonal. Longer, and only the steadiest notes stay in H |
| **P length** | 100 Hz to 4 kHz, default 500 Hz: how wide a sound must spread across the spectrum to count as percussive. Wider, and only the broadest noise goes to P |
| **Bias** | -1 to +1: below 0 more goes to H, above 0 more to P. A gentle control: on a steady tone it moves a few percent |
| **sens** | 0 to 100%, default 50%: how sharp an attack must be to count as a hit. Low, only the clear hits; high, ghost notes too |
| **hold** | 10 to 500 ms, default 60 ms: after a hit, no other within this long. Up, a flam or a rattle counts as one hit |
| **body** | 10 to 200 ms, default 60 ms: the longest a hit lasts, the part BEAT copies before the tail takes over. A hit ends when its noisy part has fallen 12 dB, or at this length, whichever is first |
| **quant** | 0 to 100%: in BEAT, how far each hit is moved towards the grid. At 100% a loosely played loop plays tight; the hits are still cut where they were played |
| **div** | the grid: 1 bar, 1/2, 1/4, 1/8, 1/16 (default) or 1/32, counted from the buffer's start on the tempo found. **quant** pulls towards it, and **onset / grid** can cut on it |
| **onset / grid** | where the buffer is cut: at the hits found, or on the grid. On the grid **sens**, **hold** and **quant** do nothing |

H + P always add up to the original. The trimpots and the switch only find the
hits again, which takes a few milliseconds rather than a new separation.

**Analysis > Freeze slices** in the menu keeps the cuts as they are: **sens**,
**hold**, **body**, **quant**, **div** and **onset / grid** then do nothing,
and a new separation of the same buffer (the sliders) keeps them too, so a
sequence of slots stays put. A new recording or file is cut afresh. The
display says SLICES FROZEN; let go, the cuts follow the knobs again.

The display's status line shows the tempo found and the beats in the buffer
(the tempo is rounded so the buffer holds whole beats).

## Time

| control | function |
|---|---|
| **stretch** | 1/8x to 32x the original duration, with 1 V/oct CV: +1 V doubles the duration. Pitch does not change. With a **clock** patched, see below |
| **start**, **len** | where the region starts and how long it is, each with CV: as fractions of the buffer, or in slots with the switch on **slots** (see The region) |
| **free / slots** | **start** and **len** in fractions of the buffer, or snapped to the slots |
| **freeze** | holds the sound where it is. The button latches; the jack is a gate |
| **rev** | plays backwards. The button latches; the gate jack flips the button: with the button on, a high gate plays forwards |
| **pos** | patched, the playback stops moving by itself and sits where the voltage puts it, 0 V the start of the region, 10 V its end: scrubbing. How fast the voltage moves is the stretch, and which way it moves is the direction: **rev** has no effect while scrubbing |

The jacks are mono: a polyphonic cable's channel 1 counts. H and P always play
the same moment of the buffer, through one head.

### The region and how it plays

What plays is the **region**, set by **start** and **len**:

- on **free**, they are fractions of the buffer: **start** full left and
  **len** full right is the whole buffer. A region running past the end is
  cut short there, and it is never shorter than 0.17 s. In BEAT the start
  lands on the nearest cut, so the region starts on a hit;
- on **slots**, they count slots. Each piece of the buffer between two cuts
  (the ticks on the display, or the grid) is a **slot**: **start** picks the
  first, from slot 1 at the left to the last at the right, and **len** how
  many, from 1 at the left to all of them at the right. **len** 1 plays one
  slot alone. Past the last slot the region is cut short.

The slots are cut over the whole buffer, so they stay where they are as the
region moves. On **slots** a new **start** while playing starts the region from it
(when, is below); **len**, or **start** on **free**, leaves the playback where
it is.

On the display a click picks the slot under it (**start** on it, **len** 1),
and a drag picks the slots it crosses; on **free** a click picks the slot's
span as fractions and a drag the stretch it covers. Both turn the knobs, so
they undo like a knob move. A click on the region already playing starts it
again, as **trig** does.

The CVs add to the knobs. On **free** 10 V is the whole buffer. On **slots**
they work one of two ways (**Playback > START / LEN input, snapped** in the
menu):

- **0..10 V across the slots**: 0 V is the knob's own slot, 10 V the last,
  handy from a sequencer or an LFO;
- **1/12 V per slot**: each semitone the next slot, handy from a keyboard.

A sequencer sending **start** with **len** at 1 and a trigger together, with
**play** on **once**, plays a sliced break back in any order.

The **play** switch says how the region plays:

| position | what it does |
|---|---|
| **loop** | round and round |
| **once** | waits for a trigger, plays the region once, and stops. **Playback > One-shot end** in the menu: Silence, or Hold (keeps sounding the last moment) |
| **pong** | to the end and back, again and again. In BEAT the pieces play in order and then in reverse order, each piece forwards |

**trig**, the button or its jack, starts the region again from its start (its
end, in reverse); in **once** it is what plays it. In BEAT what is sounding
crossfades over 2 ms into what leads up to the new start, so a slot picked
while another plays starts without a click. In FREE a start is heard half a
PV window after the trigger (43 ms at the default 4096 and 48 kHz): the phase
vocoder trails its head by that much. **Playback > TRIG input behaviour** in
the menu: Trigger, or Gate, where **once** plays only while the button or the
jack is held. The light on **trig** is on while the region is playing.

### Change of slot (BEAT)

When a new slot, or a new group of slots, comes in while another plays.
**Playback > Change of slot** in the menu:

| choice | what it does |
|---|---|
| **At once** | cuts what plays. For playing the slots by hand |
| **At the slice's end** | the default: the piece that plays ends, then the new ones start |
| **At the region's end** | the whole group that plays ends first |
| **On the next beat** | starts on the next beat of the **clock**. Without a clock, or with one that has stopped, it is **At the slice's end** |

While it waits, the new choice is an outline on the display. Only the last one
counts, and nothing comes in while the mouse button is still down, so a drag
over many slots makes one start. It is the same for the **start** and **len**
jacks. **trig**, or a click on the choice that waits, takes it at once.

Cut at the hits, the pieces are of different lengths: a change at a slice's
end makes no cut, but the beat can move. For slots that keep the beat, cut
on the **grid**, or use a clock and **On the next beat**.

On **once** a slot that waits does not start by itself at the end: it is there
for the next trigger. Frozen, or scrubbed with **pos**, a change is at once.

### Retrigger (BEAT)

A new start, from **trig** or a new slot, cuts what is playing by default.
**Playback > Retrigger** in the menu:

- **Mode**: **Choke** (the default), or **Overlap**: what is playing goes on
  while the region starts again, as a copy, as recorded. medulla has four
  voices: the one playing the region and three copies, so up to three earlier
  hits ring on under the new one. The copies are not stretched or
  transposed; the stretched tails stay with the region's own voice.
- **Voices full**, when the three copies are busy: **Steal the oldest** (the
  default; it fades out in 2 ms), or **Ignore the new trigger**.
- **Overlap end**: a copy stops **at the slot's end**, where its piece would
  have ended at the current stretch (sped up, that is sooner than the
  recording), or **when its tail ends**, at the piece's own length.

### FREE

One head plays both parts through their engines. Playing H backwards plays each moment's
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

Sped up a long way, the gaps between hits can get shorter than the hits
themselves; then the hits are cut short, with a fade, to keep the tempo.

A buffer with no attacks (a drone) plays in BEAT as one long tail, as in FREE.

## Clock

Patch a clock into **clock** and the region lasts its beats at the clock's
tempo: a 4-beat loop recorded at 100 bpm under a 120 bpm clock lasts 2 s. The
beats come from the tempo medulla found (**Loop beats: Auto** in the menu) or
are set in the menu. **stretch** becomes a multiplier in powers of two: at 1x
(its default) the region lasts exactly its beats, at 2x twice as long, at 1/2x
half; in between it snaps to the nearest.

The region restarts on beat 1 after a **trig**, and on every downbeat after
that it is put back on time if it has drifted by more than 5 ms (with **play**
on **loop**: a one-shot or a ping-pong keeps its own time). The
clock can be as slow as you like, and if it stops the last tempo holds; take
the cable out to hand the stretch back to the knob. When the clock drops to
less than half its speed, the new tempo comes on the second slow pulse.
Pulses per beat are in the menu (1, 2, 4 or 24).

It works in both modes; BEAT is the one that keeps the hits on the clock's
grid.

## Pitch

| control | function |
|---|---|
| **pitch** | -24 to +24 semitones, with 1 V/oct CV, the same for both parts |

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
| **pos** | where the playback is in the region, 0-10 V |
| **eoc** | a 1 ms trigger when the playback wraps, turns round or reaches its end |
| **hit** | a 1 ms trigger at every hit played: in BEAT as each hit starts, in FREE as the head passes an attack |

In FREE the sound trails the head by half a PV window, and **hit**, **eoc** and
**pos** are delayed as much, so they come with what they mark. **Playback >
POS output (FREE)** in the menu: With the sound (the default), or With the head,
ahead of the sound, for driving another module's position without that
delay. In BEAT nothing is delayed.

## The menu

| item | function |
|---|---|
| **Load audio...**, **Save buffer as...** | load a file, or write the buffer as a 32-bit float WAV |
| **Export stems...** | H and P, unstretched, as `<name>_H.wav` and `<name>_P.wav` |
| **Export stretched render...** | one pass of the region at the knob settings, in the current mode (no CV, no freeze; with a clock, the stretch it gave at that moment), as `<name>_render.wav`; with **Include stretched stems**, each part too |
| **Clear buffer** | as the button |
| **Max length** | 15, 30, 45 or 60 s, for the next recording or load |
| **REC input** | Gate or Toggle |
| **Normalize** | after a recording or a load, raise the peak to 5 V |
| **Analysis** | the **H length**, **P length** and **Bias** sliders (see The analysis). **Freeze slices** keeps the cuts as they are. **FFT size** 2048 / 4096 / 8192: larger separates tones better and smears time more. **Stereo mask** Linked (from the mid; the stereo image stays put) or Independent |
| **Stretch engine** | **PV window** 2048 / 4096 / 8192: larger is smoother on long stretches, smeared on attacks. **PV phase**: Standard (default), Phase locked (sharper partials, and up to 5 dB louder when pitched up), Random (every frame new phases: at 32x and 8192, a still cloud). **Stereo phase** Linked keeps the stereo image, Independent lets it wander. **OLA window** 256 / 512 / 1024 for P: shorter keeps hits sharp and tails grainy. **OLA jitter** Off / Low / High: scatters the grains, breaking up repetition at long stretches and in freeze; at 1x and pitch 0 it does nothing, whatever the setting. **OLA reverse grains** (FREE): On, backwards like a tape; Off, the order runs backwards but each grain forwards, so the hits stay recognizable. **Pitch quantize** to semitones |
| **Playback** | **One-shot end**: Silence or Hold (keeps sounding the last moment). **Retrigger (BEAT)**: Mode Choke / Overlap, Voices full Steal the oldest / Ignore the new trigger, Overlap end at the slot's end / when its tail ends (see Retrigger). **Change of slot (BEAT)**: At once, At the slice's end (default), At the region's end, On the next beat. **POS output (FREE)**: With the sound or With the head. **TRIG input behaviour**: Trigger or Gate. **START / LEN input, snapped**: 0..10 V across the slots or 1/12 V per slot |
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
