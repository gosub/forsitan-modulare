# locus

![locus](../img/locus.png)

**A field recording in a box: rain, running water, wind, fire and insects, synthesised and placed at a distance.**

*locus* is Latin for "place", as in *genius loci*, the spirit of a place.
The module makes the sound of somewhere, procedurally: no samples, no loops,
nothing that repeats. Each instance is one layer of a scene: rain on a tin
roof, a stream, wind in the wires, a fire, a field of crickets. A scene is
several instances in the same patch, and nothing ties them together, so a
fire can burn in the rain or cicadas sing in a gale.

The engines follow Andy Farnell's *Designing Sound* (MIT Press, 2010): for
each sound, find what the ear listens for and build the cheapest model that
gives it, mostly from noise, filters, a few oscillators and well-shaped
control signals. They are plausible rather than exact, and sometimes a
little strange; that is intended.

```
 AMOUNT  P1-P4                       DISTANCE
    │      │                             │
    v      v                             v
 ┌─────────────────┐   events   ┌──────────────────┐
 │ behaviour       │──────────> │ each event placed │──> direct ──┐
 │ (when, where)   │            │ pan + ITD, level, │             │
 │ generators      │            │ air, send         │──> diffuser ┤
 │ (what it sounds)│──> beds ──>│ beds spread wide  │             │
 └─────────────────┘            └──────────────────┘             v
                                         width, level, DC block, limit ──> L R
```

## Controls

| Control | What it does |
| --- | --- |
| **engine** | Picks the engine; the display shows it and its variant. The change fades the old engine out and the new one in over about 50 ms. |
| **AMOUNT** (top left) | The engine's main quantity: rain intensity, water flow, wind speed, fire size, number of insects. Its name is under the knob. |
| **P1-P4** | The engine's own controls. Their names are drawn under the knobs and follow the engine, and the tooltips follow too. |
| **DISTANCE** (bottom right) | How far away the scene is, 2 m to 200 m. See *Distance*. |
| trimpot + jack under each knob | CV added to the knob through the attenuverter: with the trimpot full right, 10 V sweeps the whole knob. |
| **level** | Output level, 0 dB at the default, +6 dB at the top. |
| **event** | A 1 ms trigger at every discrete event: a near raindrop, a loud crackle or pop, a cricket's chirp, a pour starting, a strong gust. |
| **L**, **R** | The stereo output, about 0.5 V RMS at the default knobs, peaks well inside ±10 V. With R unpatched, L carries the mono sum. |

The display and the knob names are drawn by the module; in the module
browser they show Rain's.

## Context menu

- **Engine**: the full list, grouped by family.
- **Variant**: what the engine sounds through (a surface, a place, a
  species). Each engine remembers its own variant.
- **Seed**: *Random at every load* gives a new performance each time the
  patch opens; *Fixed* plays the same patch the same way every time. *New
  seed now* draws another.
- **Quality**: Eco, Normal, High. How many voices an engine may hold at
  once (crackles, drops, insects, bubbles). Normal is fine for most scenes;
  Eco halves it, High doubles it.
- **Stereo width**: 0 to 100%.
- **Diffuser**: on by default. See *Distance*.

## Engines

Every engine has AMOUNT and DISTANCE. The table gives the four knobs
between them, in panel order.

| Engine | AMOUNT | P1 | P2 | P3 | P4 | Variants |
| --- | --- | --- | --- | --- | --- | --- |
| Rain | intensity | drop | hard | patter | wind | Leaves, Metal roof, Asphalt, Glass, Puddles, Tent |
| Water | flow | turbul | bubble | splash | width | Stream, Pour, Boiling |
| Wind | speed | gusts | turbul | whistle | obstacle | Open, Wires, Cracks, Building edges |
| Fire | size | crackle | pop | hiss | roar | Wood, Brush, Fireplace |
| Chorus | count | temp | sync | pitch | pulse | Field cricket, Tree cricket, Grasshopper, Cicada |

### Rain

Rain is the same drop many times; the variety is in what it hits (Farnell
ch. 38). The far rain is a pink wash under a dense scatter of tiny clicks:
a drop on a hard surface is a short parabolic pressure pulse, heard as a
click whose pitch falls as it widens. The near rain is single drops placed
around you, each hitting the variant's surface: a highpassed click on
asphalt, a leaf's own little resonance, a shared ringing roof of metal, a
slack membrane for the tent, a bubble that rises in pitch as it dies for
puddles, and for glass the book's dispersive pane, two short delays
cross-fed through bands and ring modulators.

- **drop**: drop size. Small drops click high; big drops thud and come fewer.
- **hard**: 0 soft drops, the middle ordinary rain, up to hail at the top:
  narrower, louder hits that bounce, and no bubble in the puddles.
- **patter**: near single drops against the far wash.
- **wind**: a slow gust that leans on the density, and a breath of wind
  under it.

### Water

- **Stream**: up to sixteen running-water sources across the field (ch. 36).
  Each is a sine that jumps in pitch at a rate and sounds only on the way
  up, a cavity closing behind a stone; together they are a brook. At high
  flow a noise bed comes in, the limit where the traces become a waterfall.
- **Pour**: glass after glass (ch. 37). The flow starts, the level rises,
  the bubbles get smaller and the air column above the water rises in
  pitch, and when the glass is full the pour stops; a pause, then the next.
  AMOUNT sets how fast a glass fills.
- **Boiling**: bubbles surfacing in bursts over a low rumble (ch. 35).

**turbul** spreads the pitches, **bubble** sets their size (lower for
bigger), **splash** hardens the sound toward drips and adds surfacing
bubbles, **width** spreads the sources across the field.

### Wind

Wind has no sound of its own; it sounds where it meets things (ch. 41). One
air speed (a base set by AMOUNT, gusts that grow on a square law, squalls
only near the top) is remembered, and every source reads it with its own
delay, so a gust reaches the wires a beat after the wall and the scene moves
together but not at once. Sources: a rough surface (bandpassed noise at
800 Hz), the swept bed, whistles (narrow bands at Q 60 whose pitch follows
the speed) and howls (doorways and corners, which sound only within a window
of speeds).

- **gusts**: how much the speed wanders, from steady to blustery.
- **turbul**: the bed's roughness and the squalls' depth.
- **whistle**: the level of the pitched sources.
- **obstacle**: their size: bigger obstacles whistle and howl lower.

The variants change what is there: Open (one whistle, one howl), Wires (four
singing wires), Cracks (thin high whistles), Building edges (a lower rough
surface, two howls).

### Fire

A fire is a volume, not a point (ch. 34): up to four generators side by
side, each a noise feeding three layers that rise and fall together because
they come from the same noise. Hiss is gas escaping, near-silence and loud
bursts; crackles are short bursts of bandpassed noise whose length and
pitch come from one number, so the longer ones are higher, arriving in
bunches; lapping is the flames' low flutter around 30 Hz. Pops, the rarer
loud bursts of trapped gas, sit on top.

- **size**: how many generators burn, how wide and how loud.
- **crackle**, **pop**, **hiss**, **roar**: each layer's amount.

Wood crackles lower, Brush faster and brighter with little lapping,
Fireplace darker, with a chimney's resonance under the flames.

### Chorus

Insects (ch. 50). Each animal is a call cycle driving a call: the field
cricket's chirp of seven pulses on a 4.5 kHz carrier that sags as the chirp
ends, the tree cricket's long pure trill, the grasshopper's buzzing noise
pulses, the cicada's two bands at 5.5 and 7.5 kHz shaped by a call that
changes now and then. Every animal rests from time to time.

- **count**: one to twenty-four animals (Quality caps it: 6 in Eco, 12 in
  Normal).
- **temp**: 10 to 35 °C. Insects call faster when warm (Dolbear's law): a
  quarter of the rate at 10 °C, half again at 35 °C, and slightly higher.
- **sync**: from every animal on its own clock to the whole field calling
  as one. The call phases are coupled through their mean (Kuramoto), so
  synchrony grows by itself past a threshold rather than being imposed.
- **pitch**: the carrier, 0.7 to 1.4 times.
- **pulse**: soft rounded pulses to sharp clicks.

## Distance

Every sound an engine makes is placed: an angle and a distance for each
event, a spread for the beds. The ear judges distance mostly from the
balance of direct to reflected sound, so DISTANCE moves four things at once:

- **level**: a softened inverse law, unity at 3 m, about -21 dB at 200 m
  (the true 1/r would be -36 dB, which leaves the far end of the knob
  unusable);
- **air**: a lowpass from 20 kHz near to about 3 kHz at 200 m;
- **reflections**: the share sent to the diffuser grows with distance;
- **image**: near sources are placed sharply, with an interaural time
  difference of up to 0.66 ms on the far channel as well as the pan; far
  ones narrow toward the middle.

The **diffuser** is the module's own space: a few early reflections
between 2 and 30 ms, each channel its own (the precedence window, so the
direct sound keeps its position and the reflections only add space), into a
short allpass diffusion, gone within about 300 ms. It makes space, not a
room. For a hall or a cave put a reverb after the module: it will sit better
on a signal that already carries its distance. Switch the diffuser off when
you want your reverb to do all of it; DISTANCE is then level and air alone.

## Notes

- The output runs 32 samples (0.7 ms at 48 kHz) behind the controls: the
  engines read their knobs once per block.
- With a fixed seed the output is the same, sample for sample, every time
  the patch opens; `test/locus_probe measure` checks it for every engine
  and variant.
- CPU at 48 kHz, Normal quality, AMOUNT at 80%: Rain 0.3%, Wind 0.3%, Fire
  0.5%, Chorus 0.7%, Water 1.0% of one core (`test/locus_probe cpu`).
- More engines are planned (birds, frogs, surf, traffic, trains, machines);
  `doc/design/locus.md` has the catalogue.
