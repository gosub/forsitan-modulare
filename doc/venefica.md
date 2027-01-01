# venefica

![venefica](../img/venefica.png)

**venefica is an oscillator that goes into a lo-fi delay. The delay has
filters in its feedback loop. A round glass in the center shows a symbol for
the state of the sound. The module is a clone of the Make Noise Bruxa with
the Strega Tones.**

*venefica* is Latin for a witch, literally a maker of potions.

The module is a clone of two instruments that Make Noise designed with
Alessandro Cortini:

- **Bruxa**: a Eurorack module. It is a PT2399 delay line with filters in its
  feedback paths (the Time/Filter experiment).
- **Strega**: a desktop synthesizer with an earlier version of the same
  circuit and its own oscillator, the Strega Tones.

venefica has the delay of Bruxa, the oscillator of Strega, its own envelope
(the **ritus**) and the glass. With no cables, the module plays its own
oscillator. If you connect a signal to **prima**, the module is an effect.

There is no published schematic of the two instruments. The module follows
their manuals. Where the manuals give no data, the design is an inference.
`doc/design/venefica.md` tells you which parts are inferences.

## The names

The names on the panel are in Latin. Each tooltip gives the plain name first.

| panel | is | | panel | is |
|-------|----|-|-------|----|
| **sol** | tonic (coarse) | | **solve** | time ("dissolve") |
| **luna** | tonic fine | | **mora** | time fine (a pause) |
| **scala** | V/oct | | **fluxus** | time modulation |
| **essentia** | tones (the shape) | | **circulatio** | decay (repeated distillation) |
| **mercurius** | tonic modulation | | **separatio** | filter |
| **ignis** | activation (the level, a VCA) | | **terra** | absorb ("into the earth") |
| **daemon** | interference: the echoes cut the source | | **coniunctio** | blend |
| **prima** | input (*materia prima*) | | **vox** | output (the voice) |
| **anima** | the tones' core | | **aura** | CV out |
| **umbra** | sub | | **omen** | interference out |
| **ritus** | the envelope | | **hora, forma, chaos, vis** | its length, shape, instability, height |
| **orbis / semel** | loop / once | | **invoca** | begin the ritus |

## The panel

The six stages of the sound are at the points of a hexagram around the glass.
The signal goes through them in this order:

1. **sol** and **essentia** make the sound.
2. **solve** sets the delay time.
3. **circulatio** sets the feedback.
4. **separatio** and **terra** filter the sound that comes back.

Each stage has a trimpot near the glass, a knob, and a jack at the outer end.
The trimpot is the attenuverter of the jack. If the jack is empty, the
trimpot sets the level of the ritus (refer to The ritus). On **sol**, the
trimpot and the jack are **mercurius**.

The other controls are around the stages:

- **fluxus** and its jack are between **essentia** and **solve**. **luna** and
  **mora** are near them.
- **scala** and **prima** are in the top corners. The level trimpot of
  **prima** is below its jack.
- **ignis**, its trimpot, its jack and **daemon** are at the lower left.
- **coniunctio** and its jack are at the lower right.

The button **invoca** is above the logo. Around it, clockwise from the top,
are **hora**, **forma**, **chaos**, the trigger jack, **vis** and **orbis**.
**orbis** is a button with a light. When the light is on, the envelope
repeats. When the light is off, it plays one time. The trimpots have no
labels. Their tooltips give their names.

The outputs are on two white triangles in the bottom corners. On the left:
**anima**, **ritus** and **umbra**. On the right: **vox**, **aura** and
**omen**.

## Signal flow

The oscillator, or the input, goes into the delay chip. The module reads the
delay at three points (taps), filters the taps, and sends them back into the
delay. The output is a mix of this sound and of the dry sound.

```mermaid
flowchart TB
    PITCH["sol · luna · scala"] --> CORE["the Tones: triangle core"]
    CORE --> SHAPE["essentia: the shape"]
    SHAPE --> SUM(("+"))
    PRIMA["prima: the input × its level<br/>patched, it mutes the tones"] --> SUM
    SUM --> IGNIS["× ignis: activation, the VCA"]
    IGNIS --> FEED(("+"))
    FEED --> CHIP["PT2399, one bit per tick<br/>solve · mora: the clock, so the delay"]
    CHIP --> TAPS["three taps: 1 · 0.618 · 0.382"]
    TAPS --> FILT["each tap: separatio, low-pass, then terra, high-pass"]
    FILT -- "0.7 · 0.2 · 0.1" --> DECAY["× circulatio: decay"]
    DECAY --> FEED
    FILT -- "wet" --> BLEND["coniunctio: dry .. wet"]
    IGNIS -- "dry, through 7 kHz and separatio" --> BLEND
    BLEND --> VOX[["vox"]]
    CORE --> ANIMA[["anima"]]
    CORE --> UMBRA[["umbra"]]
    FILT --> AURA[["aura: the wet's envelope"]]
    FILT --> OMEN[["omen: full tap vs short tap"]]
```

This diagram shows what moves the controls: the ritus, the two connections
that are there when a jack is empty, and the loop that changes its own
source.

```mermaid
flowchart LR
    RITUS["the ritus<br/>hora · forma · chaos · vis"] -- "into each empty jack,<br/>scaled by its trimpot" --> SIX["essentia · ignis · solve<br/>circulatio · separatio · terra"]
    RITUS --> RITUSOUT[["ritus"]]
    UMBRA[["umbra"]] -- "fluxus, its jack empty" --> TIME["solve"]
    WET["the wet"] -- "mercurius" --> PITCH["sol"]
    WET -- "daemon: cuts or gate" --> LEVEL["ignis"]
    STATE["the state, ritus and CV included,<br/>without mercurius and fluxus"] --> GLASS(("the glass"))
```

## The glass

The glass shows one symbol at a time. A new symbol fades in while the old
symbol fades out, in 0.6 s.

**solve** selects the family of the symbol:

| solve | the glass draws from |
|-------|----------------------|
| shortest | the heavens: the twelve signs and the planets |
| | the Behenian stars: Agrippa's sigils of the fifteen fixed stars |
| | alchemy: 114 alchemical symbols |
| | runes: the Elder Futhark (21 of its 24) |
| | the Icelandic staves: 23 galdrastafir, Vegvísir and Ægishjálmur among them |
| | Theban, the witches' alphabet |
| | Enochian, Dee's angelic alphabet |
| longest | the Goetia: the 72 seals of the Lesser Key of Solomon |

The symbol in the family follows the state of **sol**, **essentia**,
**ignis**, **circulatio**, **separatio** and **terra**, with their CV and the
ritus. The same state always gives the same symbol.

When the ritus starts a new cycle, the glass shows a new symbol for the same
state. This symbol stays until the state changes.

After each change, the glass waits for a random time, from 0.3 s to 3 s. If
the state changes during this time, the glass shows the new symbol at the end
of the wait.

Note: **mercurius** and **fluxus** do not change the symbol. They can move at
audio rate, and the symbol would change too frequently.

The light of the symbol follows the level of the sound. It flickers when
**omen** changes.

Sources of the symbols:

- The seals are from the 1904 *Goetia* of Mathers and Crowley (the seal of
  Decarabia is from the 1916 De Laurence edition). Public domain.
- The heavens, alchemy and runes are from Noto Sans Symbols and Noto Sans
  Runic (SIL Open Font License).
- The Theban letters are in the public domain.
- The Enochian letters are traced from drawings by Лорд Алекс (CC BY-SA 4.0).
- The Behenian stars are traced from drawings after Agrippa (CC BY 4.0).
- The staves are traced from drawings by Schwerdf (CC BY 3.0), Ræveðis (CC0
  and CC BY-SA 4.0) and others (public domain).

The drawings are from Wikimedia Commons. `res/venefica/SOURCES.md` gives the
source of each file.

## The Tones

The oscillator makes a triangle wave. **sol** sets the pitch, from 20 Hz to
10 kHz. **luna** moves it by a maximum of 6 semitones up or down. **scala** is
the 1 V/oct input.

**essentia** changes the shape of the wave:

| essentia | shape |
|----------|-------|
| 0 to 1/3 | From a triangle to a saw. |
| 1/3 to 2/3 | A pulse and a square one octave down. The pulse becomes narrower, from 50% to 10%. |
| 2/3 to full | A folded triangle above a square. The folds increase when you turn the knob. |

All shapes have the same level.

**anima** gives the triangle, 10 V peak to peak. **umbra** gives two squares
below the pitch, at one third and one quarter of its frequency. If the jack of
**fluxus** is empty, **umbra** goes to **fluxus**.

**mercurius** has two functions:

- If its jack is empty, the trimpot sets how much the output of the delay
  moves the pitch, to a maximum of one octave up or down.
- If you connect a signal, the trimpot sets how much the signal moves the
  pitch. At the maximum, it is 1 V/oct. The input is AC coupled.

## Activation and the input

**ignis** sets the level of the oscillator and of **prima** before the delay
and in the dry path. At zero, the two are silent. At the center (the default),
the level of the input is half (-6 dB). For the full level, turn **ignis** to
the maximum. A CV of 5 V moves the knob through its full range. If the jack
is empty, the ritus moves **ignis**.

To keep the input at its own level, set **Ignis on prima** to **Ignis on the
tones only** in the context menu.

**daemon** lets the echoes stop the source. This gives crackles and dropouts.
It has two modes in the context menu:

- **Cuts** (the default): each loud peak of the echoes stops the source for
  3 ms. Turn **daemon** clockwise for more cuts. At 0.3 there are few. At the
  maximum, the source is off most of the time.
- **Gate**: when the echoes are loud, the source stops. It starts again when
  the echoes go down to half of that level. This mode has an effect from
  approximately 0.5.

When you connect a cable to **prima**, the oscillator stops and the delay gets
only the input. **anima** and **umbra** continue. To mix the input with the
oscillator, set **Prima, when patched** to **Mixed with the tones**.

The trimpot near **prima** sets the input level. At the center, there is no
change. At the maximum, it is +12 dB.

## The experiment

**solve** sets the delay time, from 25 ms (fully counterclockwise) to 4 s
(fully clockwise).

Note: the TIME knob of the hardware turns in the opposite direction.

The delay is a model of the PT2399 chip. The chip has a memory with a fixed
size. Thus a long delay has a lower quality:

- From the minimum to the center, the sound goes from clean to lo-fi.
- Near 3:00, the sound breaks into noise.

When you move **solve**, the pitch of the echoes changes, as on a tape
machine.

The module reads the delay at three times: the full time, 0.618 of it and
0.382 of it. The three repeats do not make a regular rhythm, and they join
into a cloud. Most of the feedback comes from the full time.

- **mora** makes a fine change of the delay time, half an octave up or down.
- **fluxus** sets the level of its jack, which moves the delay time. At the
  maximum, 5 V is one octave. The input is AC coupled. If the jack is empty,
  it gets **umbra**. At high pitches, **umbra** adds noise to the echoes. At
  low pitches, it moves their pitch slowly.
- The trimpot and the jack of **solve** are a CV input. With the trimpot at
  the maximum, 10 V moves the knob through its full range. A positive voltage
  makes the delay longer.

**circulatio** sets the feedback. At approximately 0.87, the loop keeps its
sound. Above this value, the sound becomes louder and distorts, and the loop
howls.

**separatio** is a low-pass filter in the loop, from 30 Hz to 18 kHz. At the
maximum, all frequencies pass. At the minimum, almost none pass. Its CV is
1 V/oct with the trimpot at the maximum.

**terra** is a high-pass filter after **separatio**, from 10 Hz to 3 kHz. Its
resonance increases when you turn it up. At zero, it has no effect. If you
turn **terra** up, only a band between the two filters stays. Turn
**separatio** to move through this band.

**coniunctio** mixes the dry sound and the delay. If you connect a CV, the knob
sets the level of the CV, and 5 V gives the position of the knob. **vox** is
the output. A soft limiter keeps it below 10 V.

The dry sound goes through the same filters as a repeat: the 7 kHz filter of
the chip and a copy of **separatio**. Thus the dry sound and the echoes have
the same color, and **separatio** makes the two darker. The sound that goes
into the loop does not go through these filters. To hear the dry sound without
filters, as on Strega, set **Dry path** to **Unfiltered (as built)**.

## The ritus

The ritus is an envelope that can move the six stages.

- **hora**: the length of one cycle, from 5 ms to 30 s.
- **forma**: the shape. Fully counterclockwise, a quick start and a long fall.
  At the center, an equal rise and fall. Fully clockwise, a long rise and a
  quick stop.
- **chaos**: makes each cycle different in length (to a maximum of 1.5 octaves
  more or less), shape and height. It also adds a random voltage, to a maximum
  of 5 V, to each of the six stages.
- **vis**: the height, to a maximum of 8 V at the **ritus** output.
- **orbis**: selects if the envelope repeats or plays one time (*semel*). In a
  new module it plays one time.
- **invoca**: the button or a trigger starts a cycle.

If the jack of a stage is empty, the ritus goes to that stage: **essentia**,
**ignis**, **solve**, **circulatio**, **separatio** and **terra**. The trimpot
of the stage sets how much. In a new module, all six trimpots are at zero, and
the ritus has no effect.

Each new cycle also shows a new symbol in the glass.

## The control outputs

**aura** and **omen** have lights.

- **aura**: the envelope of the delay sound, from -5 V to +5 V. It is positive
  when the sound becomes louder, and negative when it becomes quieter. With a
  constant sound, it is near 0 V. Connect it to **solve** for wow and flutter.
- **omen**: a gate, -5 V or +5 V. It compares the level of the full tap with
  the level of the short tap, and changes when the echoes move from one to the
  other. With a constant sound, it does not change. Connect it to **terra** or
  **separatio** to cut the loop, or to **prima** as a sound.
- **ritus**: the envelope, from 0 V to 8 V.

## Context menu

- **Terra**:
  - **In the loop** (the default): **terra** is in the feedback, after
    **separatio**. Its resonance increases at each repeat. With **terra** above
    the center and a high **circulatio**, the loop can oscillate.
  - **Parallel**: **terra** is not in the loop. It changes only the sound that
    you hear.

  Note: the manuals of the hardware do not say which is correct.
- **Chip filters**:
  - **Fixed (PT2399)** (the default): the filters do not change, as in the real
    chip. Long delays have more hiss.
  - **Tracking the clock**: the filters close when the delay becomes longer.
    Long repeats are darker and have less hiss. At 1.7 s, the hiss goes from
    approximately -14 dBFS to -31 dBFS. Below 0.5 s, there is no change. The
    hardware does not do this.
- **Shortest delay**:
  - **25 ms, solve's end** (the default): a CV cannot make the delay shorter
    than the minimum of **solve**.
  - **12.5 ms, CV past solve**: a CV can make the delay shorter, to 12.5 ms.
    Use this when **solve** is near its minimum and you modulate the delay. It
    uses more CPU.
- **Prima, when patched**:
  - **Replaces the tones** (the default): a cable in **prima** stops the
    oscillator, as on Bruxa.
  - **Mixed with the tones**: the input and the oscillator play together, as on
    Strega.
- **Ignis on prima**:
  - **Ignis is prima's VCA too** (the default): **ignis**, its CV, the ritus and
    **daemon** change the level of the input.
  - **Ignis on the tones only**: the input keeps its own level.
- **Daemon**:
  - **Cuts** (the default): short, frequent cuts, approximately 14 each second
    at 0.6.
  - **Gate**: slower dropouts, approximately one each second.
- **Dry path**:
  - **Filtered as a repeat** (the default): the dry sound goes through the
    filter of the chip and a copy of **separatio**. **terra** does not change
    it.
  - **Unfiltered (as built)**: the dry sound has no filters.

  The two settings do not change the sound that goes into the loop.

The patch saves all seven settings.

## Patches

These patches are from the manuals of the hardware, with changes.

- **The experiment.** Set all knobs to the center. Turn **solve** slowly to
  3:00 until the sound breaks into noise. Then turn **terra** up and move
  **separatio**.
- **Wow & flutter.** Connect a sound to **prima**. Turn **ignis** to the
  maximum. Connect **aura** to the jack of **solve**, and turn its trimpot a
  little from the center. A longer time sounds more like tape, and has more
  noise.
- **Noise.** Connect **omen** to the jack of **terra**. Turn **coniunctio** to
  the maximum.
- **Wind & wave.** Connect **omen** to **prima** and **aura** to the jack of
  **separatio**. Turn **coniunctio**, the level of **prima** and **solve** to
  the maximum.
- **Echo-verb.** Set **solve** below the center, **circulatio** to
  approximately 0.7 and **separatio** below the center. This gives a dark tail.
  Turn **ignis** down to hear the tail alone.
- **A breathing rite.** Set **hora** to some seconds, **forma** to the right of
  the center and **chaos** a little up. Turn up the trimpots of **separatio**
  and **ignis**. The sound becomes louder and quieter, and each cycle is
  different.

## Presets

The presets are in the context menu, in Preset. The first eight follow patches
in the Patch Corner of the Strega manual. They are not exact copies. The other
presets are new. All presets move with no cables, because the ritus repeats.

| preset | after | what you hear |
|--------|-------|---------------|
| exordium | Welcome, Alessandro Cortini | A low sound. A slow envelope opens the filter and makes the decay longer. |
| unda | Movement, Alessandro Cortini | A drone with a repeated pulse on the filter. **terra** is at zero. |
| pulsus | Rhythm, Alessandro Cortini | Low hits, as a kick drum, with echoes in a rhythm. |
| anima mundi | Breathing, Alessandro Cortini | A slow envelope on the delay time and on the level, as an animal that breathes. |
| crypta | Echo-Verb, Pete | Irregular notes with a dark tail. |
| lassa | Wow and Flutter, Pete | Short notes on old tape. The pitch of the repeats is not stable. |
| strepitus | Noise patch, Walker | Bursts of high tones with strong distortion. |
| spelunca | Bat Cave, Jake | Irregular high chirps in a cave. **circulatio** sets the size of the cave. |
| diluvium | | The noise of the chip at long delay times. |
| nox | | Long delay times with the chip filters on tracking: dark, clean repeats. |
| campana | | A sound as a bell, from a delay of 30 ms. |
| somnium | | A long envelope with chaos. Each cycle is different. |
| chorus daemonum | | **mercurius** and **daemon** at high values. The loop changes its own source. |

## Left out

- The Agitation generator of Strega is now the ritus.
- The envelope follower (Strength/CV1) is not in the module. Use a different
  Rack module.
- The touch plates are not in the module.

## CPU

The module uses approximately 1% of one core at 48 kHz with **solve** at the
center, and a maximum of 3% at the shortest delay. With **Shortest delay** set
to 12.5 ms, it can use 4.5%.
