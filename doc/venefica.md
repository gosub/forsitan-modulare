# venefica

![venefica](../img/venefica.png)

**An oscillator poured into a crushed delay with filters inside its loop,
around a scrying glass. Make Noise's Bruxa, fed by the Strega Tones, made
into a witch's instrument.**

*venefica* is Latin for a witch, literally a maker of potions.

venefica is a clone of two instruments Make Noise designed with Alessandro
Cortini. **Bruxa** is a Eurorack module: the Time/Filter experiment, a
PT2399 delay line with filters in its feedback paths. **Strega** is a
desktop synthesizer built around an earlier version of the same experiment,
fed by its own oscillator, the Strega Tones. venefica is Bruxa's experiment
with Strega's Tones and Activation built in, an envelope of its own (the
**ritus**), and a glass in the middle that shows a symbol for the state of
the work. With nothing patched it plays by itself; patch **prima**, and it
is an effect.

Both manuals describe the circuit as alchemy, and neither instrument has a
published schematic. What the manuals say is followed; what they leave out
is inferred, and `doc/design/venefica.md` says which is which.

## The names

The panel speaks Latin. Every tooltip gives the plain name first.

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

The six stages of the work sit on a hexagram around the glass, in the order
the signal takes them: **sol** and **essentia** make the sound, **solve**
pours it into the delay, **circulatio** sets how much comes round again,
**separatio** and **terra** shape what comes round, and back to **sol**.
Each stage is a spoke out from the glass: a trimpot nearest the glass, the
knob, and a jack at the outer end. The trimpot is the jack's attenuverter,
and with the jack empty it reads the ritus (below). On **sol**'s spoke they
are **mercurius**.

Every other control orbits the work. **fluxus** and its jack sit between
**essentia** and **solve**, **luna** and **mora** in the gaps beside them.
**scala** and **prima** sit in the top corners, **prima**'s level trimpot
under its jack. In the lower gaps are two small systems: **ignis** with its
trimpot, its jack and **daemon** around it on the left, **coniunctio** with
its jack on the right.

Beneath the work, above the logo, is **invoca**: the button, ringed by its
satellites. Clockwise from the top: **hora**, **forma**, **chaos**, the
trigger jack at the bottom, **vis**, and **orbis**, a lit latch (lit:
looping; dark: once). The trimpots carry no labels; their tooltips name
them.

The outputs sit on two white triangles in the bottom corners, one jack
over two: **anima** over **ritus** and **umbra** on the left, **vox**
over **aura** and **omen** on the right. Every name on the panel is bent around what it names.

## Signal flow

The sound: the tones, or the input in their place, are poured into the
chip, read at three taps, filtered, and fed back; what comes round is
blended with what went in, filtered the same way.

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

What moves what, besides the knobs: the ritus, the two normals, and the
loop playing its own source.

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

A round glass in the middle shows one symbol at a time. It fades in when it
is summoned and dissolves when it is replaced.

The **family** follows **solve**, from the clean short end to the
avalanche of noise at the long end:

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

The **symbol** within the family belongs to the state of the work:
**sol**, **essentia**, **ignis**, **circulatio**, **separatio** and
**terra** as they reach the sound, CV and ritus included. Keep a setting and
its symbol stays; leave it and come back, and the same symbol returns. Each
time the ritus begins a cycle it **casts**: a new symbol for the same state,
until the state moves. After each change the glass holds for a while, a
different while each time: often under a second, sometimes a few seconds
(0.3 to 3 s), so it sometimes moves with the sound and sometimes stays
put. It follows everything that moves the work, the ritus and CV
included, except **mercurius** and **fluxus**: they shake **sol** and
**solve** at audio rate (the loop's own output, and **umbra**), and the
glass would follow every shake. A change asked
for during a hold is not lost: when the hold ends the glass shows whatever
is wanted then. Each change crossfades over 0.6 s.

The glass is alive. The symbol breathes with the sound, its glow
following the experiment's level and flickering while **omen** is
switching. A faint halo surrounds its lines, and a new symbol condenses as the
old one dissolves.

The seals are the plates of the 1904 Mathers/Crowley *Goetia* (Decarabia's
from the 1916 De Laurence edition), from Wikimedia Commons, public domain.
The heavens, alchemy and runes are outlines of Noto Sans Symbols and Noto
Sans Runic, under the SIL Open Font License. The Theban letters are public
domain; the Enochian letters are traced from drawings by Лорд Алекс on
Wikimedia Commons, CC BY-SA 4.0. The Behenian stars are traced from
drawings on Wikimedia Commons after Agrippa, CC BY 4.0. The staves are
traced from drawings on Wikimedia Commons by Schwerdf (CC BY 3.0), Ræveðis
(CC0 and CC BY-SA 4.0) and others (public domain).
`res/venefica/SOURCES.md` credits every file.

## The Tones

A triangle-core oscillator. **sol** runs 20 Hz to 10 kHz, **luna** ±6
semitones, **scala** is 1 V per octave.

**essentia** morphs the shape across the knob:

| essentia | shape |
|----------|-------|
| 0 to 1/3 | triangle, skewing into a saw |
| 1/3 to 2/3 | a pulse plus the octave-down square; the pulse narrows from 50% to 10% as you turn |
| 2/3 to full | a folded triangle over a square, folding harder as you turn: a fat, jagged square |

Every shape is kept at the same level, so **essentia** changes the colour
and not the loudness.

**anima** is the triangle, 10 V peak to peak. **umbra** is the
sub-harmonics the tones do not use: squares at a third and a quarter of the
tonic, through a coupling capacitor, so at low pitches each edge is a spike
that decays. **umbra** is normalled to **fluxus**.

**mercurius** is a combo, as on Strega. With its jack empty, the trimpot
sets how much the experiment's own output moves the pitch, up to an octave
each way: the loop playing its own source. With a cable in, the trimpot is
that jack's depth, AC coupled, 1 V/oct at full.

## Activation and the input

**ignis** is a VCA on what goes in, the tones and **prima** alike, into the
experiment and into the dry path: at zero both are silent. Its trimpot and
jack add a CV, 5 V covering the knob, and with the jack empty the ritus
plays it, so the rite can strike or swell an input as it does the tones. At
the default, noon, the input goes in at half its level (-6 dB); turn
**ignis** full for unity. The menu's *Ignis on prima: Ignis on the tones
only* leaves the input at its own level, out of reach of ignis, its CV, the
ritus and daemon.

**daemon** lets the echoes cut the source: crackles, chopping, dropouts. By
default each echo peak past a threshold silences it for 3 ms, and each new
peak starts the cut again; turning **daemon** up lowers the threshold, so
the cuts come thicker, from a few at 0.3 to most of the time at full. The
menu's *Daemon: Gate* follows the echoes' loudness instead: when they grow
loud the source is shut until they fade to half that, so it drops out in
time with its own echoes, from about 0.5 on.

A cable in **prima** mutes the tones, and the experiment hears the input
alone; **anima** and **umbra** keep playing. With the menu's *Prima, when
patched: Mixed with the tones*, the input is summed with them instead. The trimpot beside it is the input's level: unity at noon,
+12 dB at full, so a line-level source can drive the chip's clipping.

## The experiment

**solve** is the length of the delay, clockwise longer: 25 ms fully
counterclockwise to 4 s fully clockwise (the hardware's TIME runs the other
way, as the rate the sound is poured in). The delay is a model of the PT2399
chip clocked one bit at a time, and the chip holds a fixed 44,000 bits: a
long delay is a slow clock and fewer bits per second of sound. From the
counterclockwise end to noon it is clean, then lo-fi. Around 3:00 the chip
falls apart into "an avalanche of noise", as both manuals promise. Moving
**solve** changes the clock under what is already stored, so it bends the
pitch of the echoes the way a tape speed change does.

The delay is read at three places: the full time, 0.618 of it and 0.382 of
it. The golden ratios keep the three repeats from settling into a rhythm, so
they smear into a cloud. What comes round again is mostly the full tap, so
a repeat is an echo with the shorter taps scattered around it.

- **mora** is half an octave of clock each way, clockwise longer.
- **fluxus** is an attenuator for its jack, AC coupled: at full, 5 V is an
  octave. With nothing patched it reads **umbra**, which at audio rate
  turns the echoes into noise and grit, and at low tonic into wow.
- **solve**'s trimpot and jack are a CV, 10 V the whole knob at full;
  positive lengthens the delay.

**circulatio** is the feedback, from a handful of repeats to infinity.
Near 0.87 the loop holds what is in it. Beyond that it runs away into the
chip's clipping and howls at the pitches where the three taps fall in
phase.

**separatio** is a low-pass inside the loop, 30 Hz to 18 kHz: fully
clockwise everything is passed on to be decayed, fully counterclockwise
almost nothing. Its CV is 1 V/oct at full. **terra** is a resonant
high-pass after it, 10 Hz to 3 kHz, its resonance rising as it rises: what
it takes from the bottom is "absorbed into the earth". At zero it does
nothing, which is Cortini's "full filter mode". Turn **terra** up and the
loop narrows to a band between the two, with a peak at the high-pass
corner: sweep **separatio** through it.

**coniunctio** is the mix, dry (the input and the tones) to the
experiment. It is a combo, as on Bruxa: with a cable in its jack, the knob
scales the CV, and 5 V is the knob's setting. **vox** is modular level,
softly limited to 10 V.

The dry that **coniunctio** blends is filtered as a repeat is: it goes
through the chip's 7 kHz low-passes and a copy of **separatio**, so the
blend is of two sounds of one colour, and **separatio** (its CV and the
ritus with it) darkens the dry as well. The loop still takes the dry
unfiltered. On Strega the dry is not filtered at all, and its harmonics sit
on top of the darkened echoes; the menu's *Dry path: Unfiltered (as built)*
does that.

## The ritus

An envelope of the module's own, and the hand that moves the work.

- **hora** is the length of one cycle, 5 ms to 30 s.
- **forma** is its shape: fully left a strike (an instant rise and a long
  fall), in the middle a straight rise and fall, fully right a swell (a
  long rise and an instant cut).
- **chaos** is instability. Each cycle draws its own length (up to an
  octave and a half either way), its own shape and its own height, and a
  random offset, up to 5 V, for each of the six stages it reaches.
- **vis** is its height, up to 8 V at **ritus**.
- **orbis** loops; **semel** runs once each time it is invoked. A fresh
  module starts in **semel**, so nothing moves until you invoke it.
- **invoca**, the button or a trigger at its jack, begins a cycle: once, it
  fires; looping, it starts the cycle over.

The ritus is **normalled** to the six spokes that have attenuverters:
**essentia**, **ignis**, **solve**, **circulatio**, **separatio** and
**terra**. With a spoke's jack empty, its trimpot is how much the ritus,
plus that stage's own chaos, moves the stage. All six trimpots start at
zero, so the ritus does nothing until asked. Each new cycle also casts a new
symbol in the glass.

## The control outputs

**aura** and **omen** are lit, the T/F activity window of the
hardware.

- **aura** is the experiment's envelope, ±5 V, centred on 0 V: a swell
  goes positive, a decay negative, a steady loop sits near zero. Because it
  centres itself it can go back into **solve** without walking the delay
  off to one end: that is the wow & flutter patch.
- **omen** compares the loudness of the full tap with the short tap's and
  switches, ±5 V, whenever the echoes move from one to the other, at
  rhythms the delay sets. A steady drone holds it still; anything moving
  sets it switching. Patch it into **terra** or **separatio** to gate the
  loop, or into **prima** for a sound of its own.
- **ritus** is the envelope, 0 to 8 V.

## Context menu

- **Terra**: *In the loop* (the default) puts **terra** inside the feedback,
  after **separatio**: it shapes what comes round, and its resonance builds
  pass after pass, so turned up past noon with **circulatio** high the loop
  rings and can take off on its own. *Parallel* takes it out of the loop:
  the repeats keep **separatio**'s shape, and **terra** shapes only what
  is heard, "presented for blending" as the manual puts it. Neither is known
  to be the hardware's; the manuals and reviews support both readings.
- **Chip filters**: *Fixed (PT2399)* (the default) is the real chip's
  behaviour: its filters are fixed, so the longer **solve** gets, the more
  of the modulator's hiss gets through. *Tracking the clock* closes the
  chip's own filters as the clock slows (to 0.08 of the bit rate, never
  above 7 kHz): long repeats darken instead of hissing. At 1.7 s the hiss
  falls from about -14 to -31 dBFS; up to about 0.5 s nothing changes. The
  hardware does not do this.
- **Shortest delay**: *25 ms, solve's end* (the default) stops every CV at
  the knob's own end. *12.5 ms, CV past solve* lets **mora**, **fluxus**,
  the ritus and CV take the delay down to 12.5 ms. With **solve** near fully
  counterclockwise and the delay modulated, the default flattens one side of
  the movement; this keeps it whole. It costs more CPU (see below).
- **Prima, when patched**: *Replaces the tones* (the default) mutes them
  while a cable is in **prima**, as Bruxa's input takes the place of its
  source; unpatched, the tones play as before. *Mixed with the tones* adds
  the input to them, as on Strega.
- **Ignis on prima**: *Ignis is prima's VCA too* (the default) sets the
  input's level by **ignis**, so its trimpot and CV, the ritus and
  **daemon** move the input as they move the tones; at noon that is half the
  input's level. *Ignis on the tones only* leaves the input at **prima**'s
  own level.
- **Daemon**: *Cuts* (the default) silences the source for 3 ms at each
  echo peak past a threshold that **daemon** lowers: short, frequent
  chopping that follows the echoes' peaks (about 14 cuts a second at 0.6).
  *Gate* shuts it while an envelope on the echoes is above a level that
  **daemon** lowers, and opens it when they fade to half that: slower
  dropouts, about one a second, that breathe with the loop.
- **Dry path**: *Filtered as a repeat* (the default) puts the heard dry
  through the chip's fixed 7 kHz low-passes and a copy of **separatio**, so
  it has the colour of the first repeat; **terra** stays on the experiment
  only. *Unfiltered (as built)* sends the tones and **prima** to
  **coniunctio** as they are. What goes into the loop is not changed
  either way.

All seven are saved with the patch.

## Patches

From the hardware's manuals, adapted.

- **The experiment.** Everything at noon. Sweep **solve** toward 3:00 for
  the avalanche, then turn **terra** up and sweep **separatio**.
- **Wow & flutter.** A sound into **prima**, **ignis** full, **aura**
  into **solve**'s jack, its trimpot a little off noon. Longer times are
  more like tape, and noisier.
- **Noise.** **omen** into **terra**'s jack, **coniunctio** fully wet.
- **Wind & wave.** **omen** into **prima**, **aura** into
  **separatio**'s jack, **coniunctio** and **prima**'s level full, **solve**
  fully clockwise to begin.
- **Echo-verb.** **solve** short of noon, **circulatio** around 0.7,
  **separatio** below noon: a dark tail that stays after the tones are
  gone (turn **ignis** down to hear it go).
- **A breathing rite.** **hora** at a few seconds, **forma** right of
  centre, **chaos** a little up, and the trimpots of **separatio** and
  **ignis** turned up: the work swells and settles on its own, each breath
  different, and the glass casts at every one.

## Presets

In the right-click menu, under Preset. The first eight are after patches in
the Patch Corner of Make Noise's Strega manual: read from its diagrams and
translated, the shape of each patch rather than a copy, with venefica's own
normals standing in for Strega's cables. The rest are venefica's own.
Every one moves on its own, with nothing patched: the ritus loops in all
of them, plucking the tones or moving the filter, the time or the level,
as Strega's agitation generator runs from power-on.

| preset | after | what it does |
|--------|-------|--------------|
| exordium | Welcome, Alessandro Cortini | a low pitched mass under a slow rite that opens the filter and swells the decay |
| unda | Movement, Alessandro Cortini | a droning mass pulsed by a looping strike on the filter, terra at zero |
| pulsus | Rhythm, Alessandro Cortini | low kick-like strikes and their echoes in a rhythm |
| anima mundi | Breathing, Alessandro Cortini | a slow rite on the delay time and the tones' level: a creature breathing |
| crypta | Echo-Verb, Pete | irregular notes into a dark tail |
| lassa | Wow and Flutter, Pete | plucked notes on worn tape: the repeats waver and age |
| strepitus | Noise patch, Walker | bursts of high tones thrown into the crunch |
| spelunca | Bat Cave, Jake | irregular high chirps in a cave whose size is **circulatio** |
| vigilia | | an effect: light plucks of its own, and whatever you patch into **prima** |
| diluvium | | deep in the avalanche, the chip's noise as the voice |
| nox | | long times with the chip's filters tracking: dark, clean repeats |
| campana | | the chip struck like a bell at a 30 ms delay |
| silentium | | terra parallel, circulatio near hold: an endless cloud |
| somnium | | a long rite with chaos: every breath different |
| chorus daemonum | | mercurius and daemon high: the loop playing its own source |

## Left out

Strega's Agitation generator (a looping AD) became the ritus. Its
Strength/CV1 envelope follower and its touch plates are left out: any Rack
follower does the first, and there is nothing to touch.

## CPU

About 1% of one core at 48 kHz at noon, and up to 3% at the shortest
**solve**, where the chip model runs 37 bit clocks per sample. CV, **mora**,
**fluxus** and the ritus can lengthen the delay but never shorten it past
**solve**'s own end, 25 ms, so the CPU stays bounded however it is patched.
With the menu's *12.5 ms* shortest delay they can, and held at 12.5 ms the
module takes about 4.5%.
