# adest

![adest](../img/adest.png)

**adest has eight sine voices that change each other through one shared bus.
The voices go into a reverb of eight pairs of delay lines. The module is a
port of Paradox, after the Reaktor ensemble "h e i s h e r e".**

*adest* is Latin for "he is here", "he is present". The ensemble, by Lazyfish,
has three stages. Their names are three parts of one sentence: **who is**,
**it? he is**, **here?**.

The module is a port of **Paradox**, the firmware of Hermetic Modular for
their Alchemy Lab module (MIT,
[github.com/awonak/paradox](https://github.com/awonak/paradox)). The sound
engine does the same calculations as the firmware. A test compares the two,
and they give the same samples for all factory snapshots (refer to
[Tests](#tests)). In the plugin, very small differences in the calculations
can occur. Because the patch feeds back into itself, the exact samples can
then become different. The sound stays the same.

The [notes of Manuel Odendahl](https://wesen.github.io/articles/he-is-here/)
describe the **here?** stage of the initial patch.

You do not play this module. It has no pitch input and no gate input. The
voices change each other until they make a drone or a texture. You can also
send your own audio into the reverb in place of the voices.

## The panel

The panel follows the title page of the *Azoth* of Basil Valentine (1659): a
tree of the planets between the sun and the moon. The tree grows from an
ouroboros, a serpent that bites its tail.

- **The six branches are who is.** Each branch is one control, with a planet:
  **a** the Moon, **p** Mercury, **>rm** Venus, **>fm** Mars, **m>** Jupiter,
  **del** Saturn. The VaR knob is on the star at the end of the branch. The
  **rnd** trimpot and the **cv** jack are along the branch. A CV from -5 V to
  +5 V moves the VaR knob by half of its range. The light of the bus is on the
  star of **m>**.
- **The trunk is the bus** of the eight voices. **mix** is on the trunk, above
  the serpent. The roots from **in L** and **in R** come to the trunk there.
- **The ouroboros is here?**, the reverb. **size** is in its center. **hp**,
  **asym**, **lp** and **decay** are around it.
- The **L** and **R** outputs are on the right, each with a level light.

The Alchemy Lab has six knobs and three pages. Here, all controls are on the
panel.

## who is: one value, eight voices

Each of the six controls has a knob and a trimpot, from 0 to 127.

- **VaR** (the knob) sets the value of the eight voices. The value goes up from
  0 to its maximum at 64. Then it goes down again until 127.
- **RnD** (the trimpot) sets how different the eight voices are. At 0, all
  voices have the same value.

For voice *v* (0 to 7), with `expf(p) = 440 * 2^((p - 69) / 12)`:

```
r     = fmod(expf(v + bs1) * expf(v + bs2), round(RnD))     0 when RnD is 0
value = |(r - 2 VaR) wrapped to [-128, 128]|                0..128
```

`bs1` and `bs2` are the two seeds of the control. The six values set these
quantities for each voice:

| control | what it sets | from the value *x* |
|---|---|---|
| **a** | the level | `x / 16` |
| **p** | the pitch | `expf(2x - 128)` Hz, from approximately 0.005 Hz to 13.3 kHz |
| **>rm** | how much the bus ring-modulates the voice | `x / 128`, 0 to 1 |
| **>fm** | how much the bus moves the frequency (linear through-zero FM) | `x` Hz for each unit of the bus |
| **m>** | the level that the voice sends to the bus | `x / 2` to the FM bus, `x / 128` to the RM bus |
| **del** | the delay of the voice before the bus | `expf(1.8x - 128)` ms, to a maximum of 3 s |

**When you turn an RnD trimpot to a new whole number, the control gets two new
seeds.** Thus each step gives a different set of eight voices.

Note: if you turn the trimpot back, or if you undo the movement, the old voices
do not come back.

- At 0, the control gets no new seeds.
- The patch and the presets save the seeds. When you open them, the voices are
  the same.
- **Reroll every seed** in the context menu gives new seeds to all six
  controls.

## it? he is: the bus

Each voice is a sine. Its output goes through its own delay (**del**) and a
soft clipper, and then to the bus at the level of **m>**. The bus goes back to
all voices in two ways:

- as FM: it moves the frequency of each voice (**>fm**)
- as ring modulation: it multiplies each voice (**>rm**).

With **m>** and **>fm** at low values, you hear eight sines. At higher values,
each voice changes all the others. The delays set how late the change comes.

The light on **m>** shows the level of the ring-modulation bus. It rises in
6 ms and falls in 55 ms, as in the firmware.

## here?: the reverb

There are eight pairs of delay lines. In each pair, the output of the left line
goes into the right line, and the output of the right line goes into the left
line. Each line has a high-pass filter, a low-pass filter and a delay.

- **size** (0 to 4): the length of the lines. Line *v* (0 to 7) is
  `expf((v + 2) size^2)` ms long, to a maximum of 10 s.
- **asym** (-4 to +4): makes the left lines different from the right lines. A
  positive value changes the left lines, and a negative value changes the right
  lines. The unit is a semitone in the same formula.
- **decay** (0 to 100): the feedback. For a line of *t* ms, the gain is
  `d / (d + t)`, with `d = 10^(decay / 20)`. Long lines have less feedback.
- **hp**, **lp**: the frequencies of the filters. The knobs show them in Hz.
- **mix**: what goes *into* the reverb. At 0, the voices. At 1, the inputs.

Note: **mix** is not a dry/wet control. The outputs always come from the
reverb.

Each line sets its own level. Thus all lines have almost the same level, and a
quiet voice is as loud in the reverb as a loud voice. The values of each line:

- a peak follower with a release of 1.77 s, through a low-pass at 82 Hz
- a division of the output of the line by this level
- a high-pass at 26 Hz.

Then the module adds the eight lines of each side, decreases the sum by
21.5 dB, and sends it through a soft clipper. The outputs are from -5 V to
+5 V.

The notes of Odendahl describe one level control after the sum. The firmware
has one for each line, and adest does the same.

The module uses the average of **in L** and **in R**. If you connect only
**in L**, it is used for the two channels. The full scale is 5 V.

## Presets

The module has the sixteen snapshots of the firmware, in the same order and
with the same seeds. The firmware gives them numbers. Here, each has the name
of an alchemist:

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

Each preset sets **mix** to 0. The defaults of the module are the first preset,
basilius.

## Differences from the hardware

- All knobs are on the panel. There are no pages, page colors or LED rings.
- There are no parameter locks. Use a sequencer or an LFO on the CV jacks.
- The 16 preset slots are Rack presets.
- The CV jacks move only the six VaR knobs, as on the hardware.
- The firmware operates at 48 kHz. adest operates at the sample rate of Rack.
  The sound is the same, but the aliasing of very high voices can be different.
- The module reads the controls every 32 samples and smooths them in 10 ms, as
  the firmware does.

## Memory and CPU

The delay lines use approximately 35 MB at 48 kHz and 141 MB at 192 kHz. When
you change the sample rate, the output fades out, the module makes new lines,
and the output fades in. If there is not sufficient memory, the module is
silent and the context menu shows a message. The CPU use is low.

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
