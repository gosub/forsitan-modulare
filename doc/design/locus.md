# locus - design doc

Status: design v0.1, 2026-12-14. Nothing built yet. Translated and revised
from the user's Italian draft ("Genius Loci", same date).

locus generates environmental sound procedurally: a field recording in a
box, with no samples and no loops. One module, a selectable engine, two
shared controls (AMOUNT and DISTANCE) plus six engine-specific ones, a stereo
output. Complex scenes come from several instances in the same patch.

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
Several engines here (Creak, Footsteps, Motor, Machinery) would have sat on
the same models.

Farnell's practicals take the opposite stance: analyse what the ear
attends to, then build the cheapest model that delivers it, mostly from noise,
filters, a few oscillators and well-shaped control signals. That is also a
better fit for layers meant to be mixed at a distance. So each engine starts
from the corresponding practical; SDT (`src/sdt/` on the tag is GPL-3 and
may be borrowed piecemeal), van den Doel, Selfridge, Reiss, Baldan and the
rest are consulted for ideas on a specific part, not followed as a whole.

The book's Pd patches are not copied; the models are reimplemented in C++
from the text and diagrams.

## The module's interface

The panel has an engine selector, eight knobs each with CV input and
attenuverter, a display and a stereo output. The width is whatever it takes:
it is not squeezed at the cost of legibility.

### Controls and I/O

| Element | Type | Notes |
| --- | --- | --- |
| Engine | encoder or stepped knob | Steps through the engines in family order; the change crossfades over about 50 ms, no click |
| AMOUNT | knob 0-1 | The engine's main quantity: intensity, density, number of individuals |
| P1-P6 | knobs 0-1 | Meaning depends on the engine; the name and unit in the tooltip (ParamQuantity) change with the engine |
| DISTANCE | knob 0-1 | Shared by every engine, see Spatialiser |
| CV x8 | inputs ±5 V | Added to the knob through a dedicated attenuverter |
| Level | knob | Output level, before the soft limiter |
| Display | text widget | Engine name, variant, the six short labels of P1-P6 |
| Out L / Out R | audio outputs | ±5 V nominal; with only L patched, L carries the mono sum |
| Event | trigger output | 1 ms pulse on every discrete event: a call, a drop, a passing car |

The panel's own labels are baked paths, so P1-P6 carry generic labels on the
panel; the display shows the engine's names beside them. Changing the
ParamQuantity labels on an engine change is all the tooltips need.

### Parameter conventions

- **AMOUNT is always the main quantity** of the engine.
- **DISTANCE is always distance**, so instances mix coherently.
- P1-P6 are specific to the engine. Every parameter maps through a
  perceptual curve, not a linear one, documented in the code.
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

### Persistence

The patch JSON stores engine, variant, seed mode and value, quality and
width. No audio buffers.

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
- **Continuous bed.** Non-event layers, decorrelated in stereo with two
  independent sources or an allpass network.
- **Output.** Sum, width in M/S, Level, DC blocker, soft limiter.

## Engine catalogue

20 engines in five families. Parameter names are provisional: they get
validated by listening to each engine's prototype. Every engine also has
AMOUNT (named in the table) and DISTANCE. Chapter numbers are Farnell's
practicals.

### Fluids

| Engine | AMOUNT | P1-P6 | Variant | Basis |
| --- | --- | --- | --- | --- |
| Rain | Intensity | Drop size, Hardness (water to hail), Patter (near impacts vs bed), Wind, Surface tone, Drip | Leaves, Metal roof, Asphalt, Glass, Puddles, Tent | Farnell 38; PhISEM particles, van den Doel bubbles |
| Water | Flow (drops to cascade) | Turbulence, Bubble size, Splash, Width, Depth, Gurgle | Stream, Pour, Boiling | Farnell 35, 36, 37; van den Doel |
| Surf | Swell | Period, Break, Foam, Undertow, Shingle, Spread | Sand, Pebbles, Rocks | Periodic wave envelopes over noise (Farnell 41 methods) + particles for the backwash (Farnell 38) |

### Air and fire

| Engine | AMOUNT | P1-P6 | Variant | Basis |
| --- | --- | --- | --- | --- |
| Wind | Speed | Gustiness, Turbulence, Whistle, Obstacle size, Howl, Squall | Open, Wires, Cracks, Building edges | Farnell 41; Selfridge's aeolian, cavity and edge tones for detail |
| Foliage | Wind | Density, Leaf size, Dryness, Gust coupling, Stiffness, Spread | Leaves, Grass, Pines, Dry leaves on the ground | A crackle texture (Farnell 34) driven by an internal wind (Farnell 41) |
| Fire | Size | Crackle, Pop, Hiss, Roar, Flicker, Embers | Wood, Brush, Fireplace | Farnell 34 |
| Thunder | Rate | Intensity, Rumble length, Crack, Echo, Roll, Ground | none | Farnell 40; Reiss and Fineberg for the signal-based variants |

### Structures

| Engine | AMOUNT | P1-P6 | Variant | Basis |
| --- | --- | --- | --- | --- |
| Creak | Activity | Tension, Size, Material (wood to metal), Damping, Groan, Ratchet | Floor, Door, Hull, Rope, Steel beam, Ice | Farnell 32; SDT friction as a reference only |

### Animals

| Engine | AMOUNT | P1-P6 | Variant | Basis |
| --- | --- | --- | --- | --- |
| Birds | Count | Activity, Diversity, Size spread, Response, Song length, Spread | Single species + Mix | Farnell 51; frequency and amplitude envelopes on sinusoids (CLM), see Birds |
| Chorus | Count | Temperature, Sync, Pitch, Pulse shape, Chirp, Spread | Field cricket, Tree cricket, Grasshopper, Cicada | Farnell 50; pulse trains, Sync with coupled oscillators (Kuramoto); Temperature moves rate and pitch together (Dolbear's law) |
| Buzz | Count | Wingbeat, Erratic, Fly-by, Texture, Hover, Landing | Mosquito, Fly, Bee, Swarm | Farnell 50; wingbeat oscillator + trajectories in the spatialiser |
| Frogs | Count | Activity, Sync, Pitch, Response, Call length, Spread | Species from animals.scm | animals.scm models (CLM) |

### City and machines

| Engine | AMOUNT | P1-P6 | Variant | Basis |
| --- | --- | --- | --- | --- |
| Traffic | Density | Speed, Mix (cars to trucks and motorbikes), Wet road, Lanes, Tyres, Flow (free to stop-and-go) | Urban street, Ring road, Country road | Farnell 45 per vehicle (engine + tyre on asphalt), Doppler |
| Train | Rate | Speed, Length, Brakes, Enclosure (open to tunnel), Joints, Squeal | Train, Tram, Metro | Rail-joint rhythm from speed and bogie pitch; Farnell 44 for the traction |
| Aircraft | Rate | Altitude, Speed, Thrust, Atmosphere, Blades, Path | Jet, Propeller, Helicopter | Farnell 47, 48: jet noise or rotor pulse train + propagation |
| Footsteps | People | Pace, Weight, Irregularity, Hardness, Scuff, Path | Asphalt, Gravel, Wood, Grass, Snow, Puddles | Farnell 49, including its crunchy surfaces |
| Motor | RPM | Load, Cylinders, Exhaust, Roughness, Misfire, Body | Generator, Idling car, Marine diesel, Two-stroke | Farnell 44, 45; Baldan and Doerfler-Wyse for ideas on the pulse train |
| Machinery | Speed | Load, Polyrhythm, Impact hardness, Rattle, Hum, Wear | Factory, Workshop, Pump, Clockwork, Press | Farnell 43, 44: rotating cycles with synchronised impacts |
| Fan | Speed | Blades, Turbulence, Duct resonance, Imbalance, Motor hum, Inertia | Fan, Air conditioner, Duct, Extractor | Farnell 46: blade-pass frequency + broadband noise + duct resonances |
| Electric | Intensity | Harmonics, Buzz, Instability, Crackle, Arc, Sizzle | Mains 50 Hz, Mains 60 Hz, Neon, Transformer, Radio static | Farnell 39: mains harmonics + magnetostriction + discharges |

### On hold

Chimes (generative), mammals (dogs, wolves; Farnell 52), crowd. Outside the
first development cycle.

## Birds: species and data

One song model serves every species: a species is a set of phrases, and each
phrase is a frequency envelope plus an amplitude envelope on a sinusoid, with
optional partials or noise. Species are data, not code.

### Sources

- **bird.scm** (Snd package, Bill Schottstaedt, around 1980). Note lists
  taken from the sonograms in the guide *Birds of North America* (1966).
  North American species only.
- **animals.scm** (Snd package). More accurate renderings of birds, frogs
  and insects, built from sonograms made with Snd.
- **European species**: our own transcription with the same technique. A
  sonogram of a recording, then frequency and amplitude breakpoints.

If Snd's licence turns out not to be compatible, its data is not imported:
the species we want are transcribed anew from recordings, as for the
European ones.

### Proposed European species

Six species, chosen for variety of gesture and feasibility with sinusoids:

| Species | Gesture |
| --- | --- |
| European robin | Long, variable melodic phrases |
| Blackbird | Articulated fluted phrases |
| House sparrow | Short, repetitive chirps |
| Cuckoo | Two notes, very recognisable |
| Collared dove | Three soft rhythmic notes |
| Scops owl | A single regular whistle, nocturnal |

Crow and gull need noisy or FM components: deferred.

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

- The Snd package's licence, for shipping data derived from bird.scm and
  animals.scm in a distributed plugin.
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
2. **Phase 1.** Wind, Rain, Water, Fire, Chorus: filtered noise, particles,
   bubbles, crackle, synchronisable populations.
3. **Phase 2.** Birds with its data pipeline, Frogs, Buzz, Foliage, Surf.
4. **Phase 3.** Traffic, Footsteps, Motor, Train, Aircraft: movement,
   Doppler, mechanical sources.
5. **Phase 4.** Creak, Machinery, Fan, Electric, Thunder.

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
    float p[6];     // P1-P6, engine specific
    float distance; // DISTANCE, mostly consumed by the spatialiser
};

struct Engine {
    virtual const char* name() const = 0;
    virtual const char* paramLabel(int i) const = 0;    // P1-P6, 0..5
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
  ITD, Doppler, Chorus synchrony measure.
- **Click tests**: engine change, variant change, fast sweeps on every
  parameter.
- **CPU benchmark**: per engine and Quality level.
- **Audition**: per engine, a comparison against reference recordings and
  notes on what sounds false.

## Open questions

- [ ] DISTANCE: a light internal diffuser (early reflections), or filter and
      level only, leaving reverb to external modules (antrum, caligo)?
- [ ] ITD only (under 1 ms), or also a precedence-effect early reflection
      (1-30 ms) tied to DISTANCE?
- [ ] Confirm the six European species.
- [ ] Snd licence (bird data): import, or transcribe our own.
- [ ] Panel width with eight knob/CV/attenuverter triangles, and a background
      illustration.

## References

- Andy Farnell, *Designing Sound*, MIT Press 2010. The primary source:
  practicals 32 (creaking), 34 (fire), 35 (bubbles), 36 (running water),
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
