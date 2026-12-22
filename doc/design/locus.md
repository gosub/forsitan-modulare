# locus - design doc

Status: design v0.2, 2026-12-14. Phases 0 and 1 built that day, phases 2
to 4 (all twenty engines) on 2026-12-16, on branch `locus`; every engine
rebuilt on 2026-12-17 as a port of Farnell's patches (see "As built");
audition pending. `doc/locus.md` is the manual; where the build departs
from this doc, the section "As built" at the end says how. Translated and
revised from the user's Italian draft ("Genius Loci", same date).

locus generates environmental sound procedurally: a field recording in a
box, with no samples and no loops. One module, a selectable engine, two
shared controls (AMOUNT and DISTANCE) plus four engine-specific ones, a
stereo output. Complex scenes come from several instances in the same patch.

## Goals and decisions

### Goals

- Generate believable natural, urban and industrial environments, entirely
  synthesised.
- Each instance produces one layer of sound; the scene comes from combining
  instances.
- Many parametric engines: a variant of a phenomenon (light rain, heavy
  rain, hail) is a parameter setting, not a new engine.
- Code organised in three reusable layers (generators, behaviour,
  spatialisation), so that adding an engine is cheap.

### Decisions taken

- **No bus shared between modules.** No master climate or time of day, no
  hidden CV. Every instance is independent: things that never meet in
  reality can be combined.
- **One engine per synthesis mechanism.** If two phenomena differ only in
  parameters, they are one engine.
- **Birds by species.** Species are presets of a single song model; a few,
  done well, not dozens.
- **Procedural, not sampled.** No audio file ships with the plugin.
- **Farnell first.** The primary source for every engine is Andy Farnell's
  *Designing Sound*. Its models are less rigorous than the physically
  informed ones, but they sound more interesting, and that is the test here.
  The papers and the Sound Design Toolkit stay as references for
  implementation ideas, not as the model to port. See "Why Farnell".
- **A single module** with all the engines, not one module per family.
- **Licences.** Code is ported only when its licence is compatible with the
  plugin's (GPL-3.0-or-later). When it is not, the code is written anew from
  the published description. The same holds for data (see Birds).

### Non-goals

- **Instrument-like generative engines** (wind chimes, dripping as a tonal
  sequencer, Geiger counter): out for now, to reconsider after the first
  release.
- **Human voice**: crowd, market, restaurant, cafe, playground are out.
  Synthetic babble costs a lot and gives little.
- **Household appliances as dedicated engines** (fridge, dishwasher): covered
  by Fan, Machinery and Electric.
- **Foley-library realism.** The aim is the plausible; a slightly uncanny
  character is acceptable.

## Why Farnell

The physically informed route was tried in August 2026: stridor, crepitus,
ruina and machina, built on a port of the Sound Design Toolkit, were finished
and rejected on the sound (`doc/experiments.md`, tag `exp/sdt-machina`). The
implementations were correct; the results were not worth listening to.
Several engines here (Footsteps, Motor, Machinery) would have sat on
the same models.

Farnell's practicals take the opposite stance: analyse what the ear
attends to, then build the cheapest model that delivers it, mostly from noise,
filters, a few oscillators and well-shaped control signals. That is also a
better fit for layers meant to be mixed at a distance. So each engine starts
from the corresponding practical; SDT (`src/sdt/` on the tag is GPL-3 and
may be borrowed piecemeal), van den Doel, Selfridge, Reiss, Baldan and the
rest are consulted for ideas on a specific part, not followed as a whole.

The engines were first written from the book's text and diagrams, and
drifted from what the book plays. They are now ports of the book's Pd
patches: the signal flow and the constants re-implemented in C++, checked
against the patches rendered headless (see "As built"). The patches carry
no licence, so they are not in the repo and none of their code is copied.

## The module's interface

The panel has an engine selector, six knobs each with CV input and
attenuverter, a display and a stereo output. The width is whatever it takes:
it is not squeezed at the cost of legibility.

### Controls and I/O

| Element | Type | Notes |
| --- | --- | --- |
| Engine | encoder or stepped knob | Steps through the engines in family order; the change crossfades over about 50 ms, no click |
| AMOUNT | knob 0-1 | The engine's main quantity: intensity, density, number of individuals |
| P1-P4 | knobs 0-1 | Meaning depends on the engine; the name and unit in the tooltip (ParamQuantity) change with the engine |
| DISTANCE | knob 0-1 | Shared by every engine, see Spatialiser |
| CV x6 | inputs ±5 V | Added to the knob through a dedicated attenuverter |
| Level | knob | Output level, before the soft limiter |
| Display | text widget | Engine name, variant, the short labels of AMOUNT and P1-P4 |
| Out L / Out R | audio outputs | ±5 V nominal; with only L patched, L carries the mono sum |
| Event | trigger output | 1 ms pulse on every discrete event: a call, a drop, a passing car |

The panel's own labels are baked paths, so P1-P4 carry generic labels on the
panel; the display shows the engine's names beside them. Changing the
ParamQuantity labels on an engine change is all the tooltips need.

### Parameter conventions

- **AMOUNT is always the main quantity** of the engine.
- **DISTANCE is always distance**, so instances mix coherently.
- P1-P4 are specific to the engine. Every parameter maps through a
  perceptual curve, not a linear one, documented in the code.
- Four is a ceiling, not a quota. An engine that has only two things worth
  turning uses two, and the other knobs show `-`. A knob that does nothing
  audible is worse than a missing one.
- Discrete choices (species, surface, vehicle type) live in the context menu
  as **Variant**. Where a continuous morph between variants makes sense, it
  goes on a knob instead.

### Context menu

- Engine: the full list, grouped by family.
- Variant: depends on the engine; empty if it has none.
- Seed: random on every load, or fixed. With a fixed seed the same patch
  sounds the same every time it is opened.
- Quality: Eco, Normal, High. Caps the number of active voices and emitters.
- Stereo width: 0-100%.
- Diffuser: on (default) or off.

### Persistence

The patch JSON stores engine, variant, seed mode and value, quality and
width, diffuser. No audio buffers.

## DSP architecture

Every engine is behaviour on top of shared layers: generators, spatialiser,
output stage. Adding an engine means writing mostly the behaviour and
choosing the generators.

The behaviour decides when and where an event is born. The generator makes
the sound, the spatialiser places it, the output sums everything with the
continuous bed.

### Layers

- **Behaviour (per engine).** Decides when an event is born, which generator
  emits it and where. Tools: Poisson processes with rates from the
  parameters, compound Poisson for clusters, Markov chains for sequences,
  coupled oscillators for synchrony. Also runs the continuous bed.
- **Generators (shared).** Reusable DSP primitives: coloured noise and SVF
  filters, banks of modal resonators, Minnaert bubble, crackle, oscillator
  with breakpoint envelopes (birds), pulse train into resonators (engines),
  stick-slip friction.
- **Emitter.** A generator instantiated with position, velocity and
  lifetime. Preallocated pool; when it is full, the farthest or weakest
  emitter is sacrificed.
- **Spatialiser.** For each emitter: azimuth with constant-power pan plus an
  interaural time difference (a fractional delay of up to about 0.7 ms on the
  far channel), the Haas cue that makes position read on headphones and
  speakers alike; distance as a capped 1/r gain, a lowpass for air
  absorption and the direct/diffuse ratio; radial velocity as Doppler through
  the same fractional delay line. DISTANCE shifts the distance distribution
  of every emitter, and with it how sharp the image is: near emitters are
  placed precisely, far ones blur into the diffuse part.
- **Diffuser.** One per instance, fed by every emitter through a send that
  grows with its distance. A ground reflection and a few early reflections
  (a tapped delay, 1-30 ms: the precedence effect, so the direct sound keeps
  the position and the reflections only add space), into a short allpass
  diffusion. No tail: it decays within about 300 ms. See "Why an internal
  diffuser".
- **Continuous bed.** Non-event layers, decorrelated in stereo with two
  independent sources or an allpass network.
- **Output.** Sum, width in M/S, Level, DC blocker, soft limiter.

### Why an internal diffuser

Without one, DISTANCE can only make a source quieter and darker, and that
reads as a lowpass, not as far away. The ear judges distance mostly from the
ratio of direct to reflected sound and from the gap between them (Farnell
chapter 5, outdoor acoustics, and chapter 6, distance). Those cues have to
be per emitter and follow DISTANCE, so an external reverb after the module
cannot supply them: it receives the scene already mixed.

The diffuser makes space, not a room. Outdoors there is ground and little
else, so the reflections are few and the tail short; for a hall or a cave,
antrum or caligo go after the module, and they sit better on a signal that
already has its distance cues. A context-menu switch turns the diffuser off
for whoever wants their own reverb to do all of it, and then DISTANCE is
level and filter alone.

One diffuser per instance rather than per emitter keeps the cost flat: the
emitters cost a send each.

## Engine catalogue

20 engines in five families (the fifth, Scenes, added after the first build, is made of the others). Parameter names are provisional: they get
validated by listening to each engine's prototype, and an engine may drop
the ones that do nothing. Every engine also has AMOUNT (named in the table)
and DISTANCE. Chapter numbers are Farnell's
practicals.

### Fluids

| Engine | AMOUNT | P1-P4 | Variant | Basis |
| --- | --- | --- | --- | --- |
| Rain | Intensity | Drop size, Hardness (water to hail), Patter (near impacts vs bed), Wind | Leaves, Metal roof, Asphalt, Glass, Puddles, Tent | Farnell 38; PhISEM particles, van den Doel bubbles |
| Water | Flow (drops to cascade) | Turbulence, Bubble size, Splash, Width | Stream, Pour, Boiling | Farnell 35, 36, 37; van den Doel |
| Surf | Swell | Period, Break, Foam, Undertow | Sand, Pebbles, Rocks | Periodic wave envelopes over noise (Farnell 41 methods) + particles for the backwash (Farnell 38) |

### Air and fire

| Engine | AMOUNT | P1-P4 | Variant | Basis |
| --- | --- | --- | --- | --- |
| Wind | Speed | Gustiness, Turbulence, Whistle, Obstacle size | Open, Wires, Cracks, Building edges | Farnell 41; Selfridge's aeolian, cavity and edge tones for detail |
| Foliage | Wind | Density, Leaf size, Swell, Gust coupling | Leaves, Grass, Pines | The leaves of Farnell's wind patches (41) under their own wind |
| Fire | Size | Crackle, Pop, Hiss, Roar | Wood, Brush, Fireplace | Farnell 34 |
| Thunder | Rate | Intensity, Rumble length, Crack, Echo | none | Farnell 40; Reiss and Fineberg for the signal-based variants |

### Animals

| Engine | AMOUNT | P1-P4 | Variant | Basis |
| --- | --- | --- | --- | --- |
| Birds | Count | Activity, Diversity, Size spread, Response | Single species + Mix | Farnell 51; frequency and amplitude envelopes on sinusoids (CLM), see Birds |
| Insects | Count | Temperature, Sync, Pitch, Pulse shape | Field cricket, Tree cricket, Grasshopper, Cicada | Farnell 50; pulse trains, Sync with coupled oscillators (Kuramoto); Temperature moves rate and pitch together (Dolbear's law) |
| Buzz | Count | Wingbeat, Erratic, Fly-by, Texture | Mosquito, Fly, Bee, Swarm | Farnell 50; wingbeat oscillator + trajectories in the spatialiser |
| Frogs | Count | Activity, Sync, Pitch, Response | Species from animals.scm, three European ones written from descriptions, a European pond | animals.scm models (CLM) |

### City and machines

| Engine | AMOUNT | P1-P4 | Variant | Basis |
| --- | --- | --- | --- | --- |
| Traffic | Density | Speed, Mix (cars to trucks and motorbikes), Wet road, Lanes | Urban street, Ring road, Country road | Farnell 45 per vehicle (engine + tyre on asphalt), Doppler |
| Train | Rate | Speed, Length, Brakes, Enclosure (open to tunnel) | Train, Tram, Metro | Rail-joint rhythm from speed and bogie pitch; Farnell 44 for the traction |
| Aircraft | Rate | Altitude, Speed, Thrust, Atmosphere | Jet, Propeller, Helicopter | Farnell 47, 48: jet noise or rotor pulse train + propagation |
| Footsteps | People | Pace, Weight, Irregularity, Hardness | Asphalt, Gravel, Wood, Grass, Snow, Puddles, Pavement, Sand | Farnell 49, including its crunchy surfaces; Pavement's hard soles are our own |
| Motor | RPM | Load, Cylinders, Exhaust, Roughness | Generator, Idling car, Marine diesel, Two-stroke | Farnell 44, 45; Baldan and Doerfler-Wyse for ideas on the pulse train |
| Machinery | Speed | Load, Poly, Impact hardness, Rattle | Factory, Workshop, Pump, Clockwork, Press | Farnell 43 (Clockwork); the rooms are machines of modal steel, thuds, air and whine over Farnell 44's motor |
| Fan | Speed | Blades, Turbulence, Duct resonance, Imbalance | Fan, Air conditioner, Duct, Extractor | Farnell 46: blade-pass frequency + broadband noise + duct resonances |
| Electric | Intensity | Harmonics, Buzz, Instability, Crackle | Mains 50 Hz, Mains 60 Hz, Neon, Transformer, Radio static | Farnell 39: mains harmonics + magnetostriction + discharges |

### Scenes

| Engine | AMOUNT | P1-P4 | Variant | Basis |
| --- | --- | --- | --- | --- |
| Scenes | Life | Bed, Events, Wind, Drift | Urban, Countryside, Summer night, Storm, Rainy city, Seaside, Forest | The other engines as layers; Traffic's emergency vehicle (a two-tone siren with a street echo) and a woodpecker of two damped modes added |

### On hold

Chimes (generative), mammals (dogs, wolves; Farnell 52), crowd. Outside the
first development cycle.

## Birds: species and data

One song model serves every species: a species is a set of phrases, and each
phrase is a frequency envelope plus an amplitude envelope on a sinusoid, with
optional partials or noise. Species are data, not code. (As built, the
envelopes drive Farnell's syrinx instead of sinusoids; see "As built".)

### Sources

- **bird.scm** (Snd package, Bill Schottstaedt, around 1980). Note lists
  taken from the sonograms in the guide *Birds of North America* (1966).
  North American species only.
- **animals.scm** (Snd package). More accurate renderings of birds, frogs
  and insects, built from sonograms made with Snd.
- **European species**: our own transcription with the same technique. A
  sonogram of a recording, then frequency and amplitude breakpoints.

Snd's licence (`COPYING` in the Snd source) is permissive, in the Tcl
style: use, copy, modify and distribute for any purpose, no notice
required. It is compatible with GPL-3, so bird.scm and animals.scm data can
be imported. Credit Schottstaedt in the doc and in the generated headers
anyway.

### European species

Six species, confirmed 2026-12-14, chosen for variety of gesture and
feasibility with sinusoids:

| Species | Gesture |
| --- | --- |
| European robin | Long, variable melodic phrases |
| Blackbird | Articulated fluted phrases |
| House sparrow | Short, repetitive chirps (already in animals.scm, no transcription needed) |
| Cuckoo | Two notes, very recognisable |
| Collared dove | Three soft rhythmic notes |
| Scops owl | A single regular whistle, nocturnal |

Crow needs noisy or FM components: deferred. animals.scm also has a few
species found in Europe that come for free: Barn owl, Long-eared owl and
Common gull, worth adding to a night or a coast pool.

### Data pipeline

1. An offline script in `tools/` reads bird.scm and animals.scm and writes
   C++ headers with the breakpoint tables. No porting by hand.
2. Our own species live in a text file in the repo (JSON or CSV, one phrase
   per block), converted by the same script.
3. Every species carries metadata: name, data provenance, pitch range,
   average song duration, typical interval between songs.

### Generative variation

- Per individual: transposition and time scale fixed at birth (Size spread).
- Per song: jitter on the breakpoints, ±10% stretch, phrase choice through a
  Markov chain for species with a repertoire.
- Response: after a song, other individuals answer with controlled
  probability and delay.
- Mix: Diversity picks how many species of the pool take part; Count spreads
  the individuals among them.

### To check before importing

- The licence of every recording used for the European species (xeno-canto,
  for instance, licenses each recording separately under Creative Commons;
  prefer CC BY or CC0, many are CC BY-NC).

## Phases, technical constraints, tests

Development starts from the shared infrastructure and then adds engines in
groups. Each group introduces a DSP technique the later ones use. Engines are
small, so a group is built together.

### Phases

1. **Phase 0, infrastructure.** Module shell, Engine interface, event
   scheduler, emitter pool, spatialiser, offline render harness, CPU
   benchmark.
2. **Phase 1.** Wind, Rain, Water, Fire, Insects: filtered noise, particles,
   bubbles, crackle, synchronisable populations.
3. **Phase 2.** Birds with its data pipeline, Frogs, Buzz, Foliage, Surf.
4. **Phase 3.** Traffic, Footsteps, Motor, Train, Aircraft: movement,
   Doppler, mechanical sources.
5. **Phase 4.** Machinery, Fan, Electric, Thunder.

### Engine interface (sketch)

```cpp
struct EngineContext {
    float sampleRate;
    Rng* rng;              // the instance's PRNG, seeded
    EmitterPool* emitters; // preallocated
    Spatializer* space;
    EventOut* events;      // output triggers
};

struct Controls {
    float amount;   // AMOUNT, the main quantity
    float p[4];     // P1-P4, engine specific
    float distance; // DISTANCE, mostly consumed by the spatialiser
};

struct Engine {
    virtual const char* name() const = 0;
    virtual const char* paramLabel(int i) const = 0;    // P1-P4, 0..3; "-" if unused
    virtual const char* amountLabel() const = 0;        // e.g. "Intensity"
    virtual int variantCount() const { return 0; }
    virtual const char* variantName(int v) const { return ""; }
    virtual void reset(EngineContext& ctx, int variant) = 0;
    virtual void control(EngineContext& ctx, const Controls& c) = 0; // control rate
    virtual void process(EngineContext& ctx, float* outL, float* outR, int frames) = 0;
    virtual ~Engine() {}
};
```

The labels live in the engine, not in ParamQuantity, so the offline harness
can read them without Rack.

### Technical constraints

- **No allocation on the audio thread.** Emitters, voices and buffers are
  preallocated; the voice cap depends on Quality.
- **Sample-rate independent** from 44.1 to 192 kHz. Coefficients recomputed
  on every change.
- **Two rates.** Scheduler and parameter reads at control rate (blocks of 32
  samples); synthesis at audio rate. Smoothing on every parameter.
- **Deterministic randomness.** Our own PRNG (PCG or xoshiro), one instance
  per module, never `std::rand`. Same seed, same output.
- **Signal hygiene.** DC blocker on the output, soft limiter after Level.
  (Rack already sets FTZ/DAZ, so denormals need nothing.)
- **Indicative CPU budget.** One instance in Normal at 48 kHz should weigh
  what a complex oscillator does, not what a reverb does. The exact
  threshold is set after the Phase 0 benchmark.

### Tests

- **Offline harness**: an executable renders N seconds for each engine,
  variant and parameter grid to WAV, for listening.
- **Regression**: with a fixed seed the output is bit-identical; render
  hashes are compared.
- **Unit tests**: mean event rate against the parameter value, panning law,
  ITD, Doppler, Insects synchrony measure.
- **Click tests**: engine change, variant change, fast sweeps on every
  parameter.
- **CPU benchmark**: per engine and Quality level.
- **Audition**: per engine, a comparison against reference recordings and
  notes on what sounds false.

## Open questions

- [ ] Panel width and layout: six knob/CV/attenuverter triangles, the
      engine selector and the display.

The panel's background is a botanical plate: "Robur III", an oak branch
with a gall, a woodcut from Carolus Clusius, *Rariorum alioquot stirpium
per Hispanias observatarum historia* (Antwerp, Plantin, 1576), p. 22,
public domain, scanned by the Biodiversity Heritage Library and taken from
Wikimedia Commons. It is filled a few grey steps off the background, so it
reads as texture and never as a label. `tools/panels/trace_plate.py locus`
fetches the scan, checks it is still public domain and traces it with
potrace into `tools/panels/locus_plate.svg`; `tools/panels/gen_locus_panel.py`
(the same `svg=` hook as spira's nautilus) lays it under the panel. A
procedural tree came first; the user preferred a traced print.

Settled 2026-12-14: four specific parameters, not six; the internal
diffuser (early reflections, no tail, switchable); ITD on the emitters and
the precedence effect in the diffuser's early reflections; the six European
species; Snd's licence is compatible.

## As built

- **No DISTANCE, no diffuser.** Removed after the first listen: DISTANCE
  did little that a lowpass gate and a reverb after the module cannot. The
  placing inside a layer stays (pan, ITD, each emitter's depth around a
  fixed nominal distance of 8 m), and VARIANT took the knob, with CV and
  attenuverter, its travel cut into as many parts as the engine has
  variants. The sections above on distance and the diffuser are the
  design as first drawn.
- **The switch is a dip, not a crossfade.** On an engine or variant change
  the engine fades out over 25 ms, is reset, and fades in over 25 ms. One
  engine runs at a time, so the CPU stays flat; for ambiences the dip is
  not heard as one.
- **Movers have their own spatialiser.** `src/locus/mover.hpp` solves the
  travel time on a straight path per block, makes the Doppler sweep with a
  delay line near the listener and hands the rest to the source as a pitch
  ratio far away; it adds a read per ear and a ground reflection. Traffic,
  Train and Aircraft use it; Buzz has a smaller one of its own.
- **The panel**: ENGINE with a small VARIANT knob under it on the left;
  AMOUNT and P1-P4 on big knobs in the other five places.
- **Birds** has twelve variants: the six European species, then the
  long-eared owl, barn owl and common gull from animals.scm, then the crow
  (animals.scm's American crow, whose caw is close to ours) and the tawny
  owl (written from descriptions), then Mix. The species not
  in animals.scm are written from descriptions of their songs, not
  transcribed from recordings, so no recording licence is involved.
  **Frogs** has five animals.scm species (North American), three European
  ones written from descriptions, and a European pond.
- **Sparse engines sit lower.** Footsteps, country roads, trams and
  clockwork are trimmed by their peaks, down to about 0.2 V RMS at the
  defaults, rather than to 0.5 V.
- **Output calibration**: each engine and variant carries a trim to about
  0.5 V RMS at the default knobs (`Engine::trim()`), measured with
  `locus_probe wav`. Rain's surfaces are peakier and sit lower, so their
  peaks stay under about 6 V.
- **Loudness.** RMS is not loudness: low engines (fans, motors, fires)
  came out some 25 dB under the insects and birds to the ear. On top of
  the trims `loudness.hpp` takes back half of each engine's distance from
  -10 dBV A-weighted, within what its peaks allow. Scenes uses the trims
  alone.
- **The engines are ports of Farnell's patches.** The first build
  followed the book's text and diagrams and drifted from what the book
  plays; on 2026-12-17 every engine was rebuilt from the signal flow of the
  patches in the book's code archive, constants and control laws as the
  patches are saved, with Pd's own objects (lop~, hip~, bp~, vcf~, rzero~,
  vd~) reproduced by Pd's formulas. Each was compared with the patch
  rendered headless: `tools/locus/pd_render.py` runs Pd in batch mode on a
  copy of a patch, its sliders driven by a script, and
  `tools/locus/compare.py` sets the two renders side by side (octave bands,
  centroid, the loudness envelope and its modulation spectrum,
  spectrograms). The patches carry no licence, so they are not in the
  repo; the tools take the archive's path on the command line. Each engine
  header names the patches it follows and what is added: what the patches
  do not have is the scene (several sources, placing, behaviour over time)
  and the module's knobs mapped onto the patches' own controls.
- **Where the book has no patch**: Surf is built from the rain, bubble and
  running-water patches under the wind chapter's envelope shaping; Foliage
  from the wind patches' leaves and the fire's crackle; Train from the
  clock tick (rail joints), the rolling patch, the electric motor and the
  car engine; the propeller from the helicopter's engine and rotor;
  Machinery's Factory, Workshop, Pump and Press from the electric motor
  driving the clock's ticks (since rebuilt: they sounded like clocks; see
  below).
- **Birds and Frogs** keep the breakpoint data (animals.scm and our own
  species) but no longer voice it on sinusoids: every bird note is sung by
  Farnell's syrinx model (the bird patches of ch. 51), and every frog call
  by the frog of his insect collection, a sharp pulse into three resonant
  formants.
- **Dropped with the rebuild**, as no patch has them: Rain's hail, bounces
  and audible wind band; Wind's per-source delay of the speed (since
  brought back, see below); Thunder's N-wave crack and tearing; Machinery's
  modal parts, loose-part rattle and breathing pump and press; Traffic's
  horn and air brakes; Train's horn; Aircraft's added rumble, crackle and
  beating; Buzz's harmonic wingbeat, rasp and warble; Foliage's sigh,
  grains and skitters; Fire's separate pops; Electric's Radio static
  (four variants now, Neon renamed Arcing as it is the sparks patch). Kept
  although no patch has them, because a knob or a variant needs them:
  Train's brake squeal, tram bell and enclosure, the tyres in Traffic, the
  splash of Footsteps' Puddles.
- **Knobs renamed** to what they now do: Rain hard is wash (the ambient
  wash level); Water bubble and splash are depth and soft; Wind turbul is
  squall, and its variants Cracks and Building edges are Doorways and
  Warm; Fire pop is density (how readily a crackle fires); Footsteps hard
  is roll and Asphalt is Dirt, the patch's own surface; Fan imbalance is
  width (the blade pulses' width). Machinery's rattle now sets how much of
  each tick's burst sounds. Insects temp spans 10 to 40 °C, the patches'
  rates at 25 °C.
- **Likeness comes before the patch** (2026-12-22). Where a patch is
  measurably unlike the thing, the thing wins. The field cricket has the
  chirp of *Gryllus campestris* ([published
  figures](https://pmc.ncbi.nlm.nih.gov/articles/PMC3971155)) in place of
  the book's eleven pulses at 118 Hz; a gust crosses the field in Wind and
  Foliage, as the patches ask and Pd does not do; wires and pine needles
  sound at 0.2 x speed / thickness; a fire's crackles have energies on a
  power law, as [wood under load
  does](https://arxiv.org/abs/1506.04563), an analogy and not a
  measurement of a fire. Insects' SYNC, which locked the field by a fifth
  of its travel, now locks near two thirds.
- **Determinism** holds after any history: `locus_probe measure` plays a
  second of a different engine before each seeded run, which is what found
  the state that resets forgot.

## References

- Andy Farnell, *Designing Sound*, MIT Press 2010. The primary source:
  practicals 34 (fire), 35 (bubbles), 36 (running water),
  37 (pouring), 38 (rain), 39 (electricity), 40 (thunder), 41 (wind),
  43 (clocks), 44 (motors), 45 (cars), 46 (fans), 47 (jet engine),
  48 (helicopter), 49 (footsteps), 50 (insects), 51 (birds); chapter 6 for
  localisation (ITD, distance).
- [Sound Design Toolkit](https://iris.unipa.it/handle/10447/242833)
  (Baldan, Delle Monache, Rocchesso, IUAV). Physically informed models in C,
  organised by perceptual taxonomy. Reference only, see "Why Farnell".
- [Menexopoulos, Pestana, Reiss, "The State of the Art in Procedural
  Audio"](https://www.eecs.qmul.ac.uk/~josh/documents/2023/Procedural%20audio%20review.pdf),
  JAES 2023. Survey and classification of the sounds treated procedurally.
- [Selfridge et al., "Creating Real-Time Aeroacoustic Sound Effects Using
  Physically Informed Models"](https://napier-repository.worktribe.com/output/2871069/creating-real-time-aeroacoustic-sound-effects-using-physically-informed-models),
  JAES 2018. Aeolian, cavity and edge tones for Wind.
- [Selfridge et al., "Real-time physical model of an Aeolian
  harp"](https://napier-repository.worktribe.com/output/3010509/real-time-physical-model-of-an-aeolian-harp),
  ICSV 2017.
- [Kees van den Doel, "Physically based models for liquid
  sounds"](https://www.cs.ubc.ca/~kevinlb/LCI/03/vandendoel-040312.html),
  ACM TAP 2005. Water and Rain.
- [Reiss, Tez, Selfridge, "A comparative perceptual evaluation of thunder
  synthesis techniques"](https://aes.org/publications/elibrary-page/?id=21185),
  AES 2021.
- [Fineberg, Walters, Reiss, "Advances in Thunder Sound
  Synthesis"](https://arxiv.org/pdf/2204.08026.pdf), AES 2022.
- [Baldan et al., "Physically informed car engine sound synthesis for virtual
  and augmented environments"](https://core.ac.uk/download/53578982.pdf),
  2015. Ideas for Motor and Traffic.
- [Doerfler, Wyse, "Physics-Informed Neural Engine Sound Modeling with
  Differentiable Pulse-Train Synthesis"](https://arxiv.org/abs/2603.09391),
  2026. Pulse train and resonators, a reference for Motor.
- [Schottstaedt on
  bird.scm](https://cm-mail.stanford.edu/pipermail/cmdist/2011-November/006425.html)
  and [the Snd documentation
  (animals.scm)](https://browse.dgit.debian.org/snd.git/plain/sndscm.html).
- ["Dynamic Multi-Species Bird Soundscape Generation with Acoustic Patterning
  and 3D Spatialization"](https://arxiv.org/html/2511.19275v1), arXiv 2025.
  A reference for the population layer of Birds.
- Perry Cook, PhISEM (in STK, class Shakers). Stochastic particles for rain
  and gravel.
