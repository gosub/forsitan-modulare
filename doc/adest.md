# adest

![adest](../img/adest.png)

**Eight sine voices coupled through one shared bus, into eight crossfed
delay lines that each level themselves: a port of Paradox, after the Reaktor
ensemble "h e i s h e r e".**

*adest* is Latin for "he is here", "he is present". The ensemble it comes
from, by Lazyfish, names its three stages as one sentence broken into
questions: **who is**, **it? he is**, **here?**. The module is a port of
**Paradox**, Hermetic Modular's firmware for their Alchemy Lab module (MIT,
[github.com/awonak/paradox](https://github.com/awonak/paradox)), which
recreates the ensemble. The DSP is the firmware's arithmetic, operation for
operation: `test/adest_probe` builds the firmware's own DSP file beside this
engine and finds no difference, to the bit, over every factory snapshot (see
[Tests](#tests)). The plugin itself is built with Rack's fast floating-point
flags, which may add a sum in another order; in a patch that feeds back on
itself that is enough to drift from the firmware's exact samples, never from
its sound. Manuel Odendahl's
[notes on the reverb](https://wesen.github.io/articles/he-is-here/) describe
the **here?** stage from the original patch.

Nothing is played: there is no pitch input and no gate. The voices modulate
one another through the bus until they settle into a drone, a churn or a
chatter, and the reverb gathers it. Patched audio can go into the reverb in
place of the voices.

## The panel

The panel is a plate after the title page of Basil Valentine's *Azoth*
(1659): a tree of the planets between the sun and the moon. It grows out of
an ouroboros, the serpent that eats its own tail.

- **The six branches are who is.** Each is one control of the Alchemy Lab,
  with its planet: **a** the Moon, **p** Mercury, **>rm** Venus, **>fm**
  Mars, **m>** Jupiter, **del** Saturn. The VaR knob sits on the star at the
  tip. Along the branch hang the **rnd** trimpot (how far apart the eight
  voices are on that control) and the **cv** jack (+-5 V moves the VaR knob
  by half its travel). The bus light is on **m>**'s star.
- **The trunk is the bus** the eight voices share. **mix** is on it, just
  above the serpent: the roots that come in from **in L** and **in R** reach
  the trunk there.
- **The ouroboros is here?**, the reverb that feeds on itself. **size** is
  inside it; **hp**, **asym**, **lp** and **decay** stand around it.
- **L** and **R** out are on the right, each with a level light.

The Alchemy Lab has six knobs and three pages (VaR, RnD, here?). Here every
page is on the panel at once.

## who is: one value, eight voices

Each of the six controls has a knob and a trimpot, both 0 to 127.

- **VaR** sets where the voices sit. The value used is a fold: it rises from
  0 to its peak with VaR at 64 and falls back as VaR goes on to 127.
- **RnD** sets how far apart the eight voices are. Each voice gets an offset
  from a hash of two exponential pitches, its own number plus one of two
  seeds, multiplied and taken modulo RnD. At 0 every voice has the same
  value.

Per voice *v* (0 to 7), with `expf(p) = 440 * 2^((p - 69) / 12)`:

```
r     = fmod(expf(v + bs1) * expf(v + bs2), round(RnD))     0 when RnD is 0
value = |(r - 2 VaR) wrapped to [-128, 128]|                0..128
```

The six values set, per voice:

| control | what it sets | from the value *x* |
|---|---|---|
| **a** | the voice's level | `x / 16` |
| **p** | the voice's pitch | `expf(2x - 128)` Hz, from about 0.005 Hz to 13.3 kHz |
| **>rm** | how much of the voice is ring-modulated by the bus | `x / 128`, 0 to 1 |
| **>fm** | linear through-zero FM depth from the bus | `x` Hz per unit of bus |
| **m>** | the voice's send to the bus | `x / 2` to the FM bus, `x / 128` to the RM bus |
| **del** | the delay in the voice's send | `expf(1.8x - 128)` ms, up to 3 s |

**Turning an RnD trimpot to a new whole number draws two new seeds for
its control.** The trimpot moves in whole numbers for that reason: every click is a new
arrangement of the eight voices. Setting it back does not bring the old one
back. RnD at 0 draws nothing. Loading a patch or a preset never draws: the
seeds are saved with the patch and come back with it. **Reroll every seed**
in the context menu draws new ones for all six controls at once. Undoing an
RnD move puts the trimpot back but draws again, so the voices do not come back
either.

## it? he is: the bus

Every voice is a sine read from a 4096-point table. Each one's output goes
into its own delay line (**del**), through a cubic soft clipper, and from
there to the bus, weighted by **m>**. The bus comes back to every voice two
ways: as FM, added to its frequency, and as ring modulation, blended in by
**>rm**. With **m>** and **>fm** low the voices are eight sines; raised, each
voice's delayed output bends all the others, and the delays decide how far
behind the bending comes.

The light on **m>** follows the ring-modulation bus, with the firmware's own
envelope (6 ms attack, 55 ms release).

## here?: the reverb

Eight pairs of delay lines, one pair per voice index. The left line of each
pair is fed from the right line's output and the other way round. In each:
the input plus the attenuated feedback, a one-pole high-pass (**hp**), a
one-pole low-pass (**lp**), the delay.

- **size** (0 to 4): line *v* (0 to 7) is `expf((v + 2) size^2)` ms long, so
  the lengths are spaced exponentially and grow with the square of the knob.
  Capped at 10 s.
- **asym** (-4 to +4): added to the pitch of the left lines when positive,
  of the right ones when negative, in semitones of that same `expf`.
- **decay** (0 to 100): the feedback gain of a line of length *t* ms is
  `d / (d + t)`, with `d = 10^(decay / 20)`: long lines feed back less.
- **hp**, **lp**: the corners as MIDI pitches (0 to 127 and 0 to 130),
  shown in Hz on the knobs.
- **mix**: what goes *into* the reverb, from the voices at 0 to the inputs
  at 1. It is not a dry/wet: the outputs always come from the reverb.

Every line then levels itself: a peak follower (release 1.77 s), low-passed
at 82 Hz, divided into the line's output, the result high-passed at 26 Hz.
Each line comes out near the same level whatever goes in, so a quiet voice
is as loud in the tail as a loud one. The sixteen are summed per side, taken
down 21.5 dB and through the cubic soft clipper. The outputs are +-5 V.

Odendahl's notes on the original patch describe one leveller after the sum.
The firmware levels each line; adest follows the firmware.

**in L** and **in R** are averaged into one signal (R is normalled to L)
and scaled so +-5 V is the firmware's full scale.

## Presets

The sixteen snapshots the firmware ships, in its order, seeds included.
The firmware numbers them; here each is named after an alchemist:

| # | preset | # | preset |
|---|---|---|---|
| 1 | basilius | 9 | philalethes |
| 2 | hermes | 10 | lullus |
| 3 | paracelsus | 11 | flamel |
| 4 | morienus | 12 | khunrath |
| 5 | geber | 13 | sendivogius |
| 6 | cleopatra | 14 | rhazes |
| 7 | zosimus | 15 | maier |
| 8 | kelley | 16 | fulcanelli |

Each sets **mix** to 0. The module's defaults are the first, basilius.

## Differences from the hardware

- No pages: every knob is on the panel. The Alchemy Lab's knob catching,
  page colours and LED rings have no counterpart.
- No parameter locks (B1 + knob, a recorded knob loop). A sequencer or LFO
  into the CV jacks does that job in Rack.
- The 16 flash preset slots are Rack presets.
- The CV jacks reach the six VaR knobs, as on the hardware, and nothing else.
- The firmware runs at 48 kHz. adest runs at the engine's rate; every time
  and frequency in it is computed from that rate, so the sound is the same
  except where the bus FM pushes a voice past half the sample rate, which
  aliases differently.
- Controls are read every 32 samples and smoothed over 10 ms, as the
  firmware's control loop does.

## Memory and CPU

The lines take 8 x (3 s + 2 x 10 s) of audio: about 35 MB at 48 kHz, 141 MB
at 192 kHz, allocated once and again by a worker thread when the sample rate
changes (the output fades out and back in around it). If the memory cannot
be had the module stays silent and says so in the context menu. CPU is low:
eight table sines and sixteen delay lines with two one-poles each.

## Tests

- `test/smoke_adest` (in `make check`): sound and bounds at the defaults and
  from every snapshot; a new whole number on RnD draws seeds for its control
  only, a fraction or 0 draws none; seeds survive a patch round trip and
  render identically; the CV law; **mix** passing the inputs; a sample rate
  change; a fuzz over every knob.
- `test/adest_probe` builds the Paradox firmware's `paradox_dsp.cpp` from a
  checkout (not vendored; a two-line libDaisy stub in `test/paradox_stub/`
  lets it compile) and compares every output sample of all sixteen
  snapshots, at **mix** 0, 0.5 and 1, against the engine. The expected
  difference is 0, and it is.

  ```
  git clone https://github.com/awonak/paradox /path/to/paradox
  cd test && make adest_probe PARADOX_DIR=/path/to/paradox && ./adest_probe
  ```

## Credits

- **h e i s h e r e**, the Reaktor ensemble, by Lazyfish.
- **Paradox**, the Alchemy Lab firmware that recreates it, Copyright (c) 2026
  Hermetic Modular LLC, MIT license. adest's engine and presets are a port of
  its DSP and snapshots.
- Manuel Odendahl, ["He is here"](https://wesen.github.io/articles/he-is-here/),
  on the reverb.
- The panel's sun and moon are traced from the title page woodcut of Basil
  Valentine, *Azoth* (Paris, 1659), and the ouroboros from the *Chrysopoea
  of Cleopatra* (Codex Marcianus graecus 299), both public domain, via
  Wikimedia Commons. The planets' signs are Noto Sans Symbols outlines
  (SIL Open Font License 1.1).
