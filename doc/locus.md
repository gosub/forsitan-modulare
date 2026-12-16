# locus

![locus](../img/locus.png)

**A field recording in a box: twenty places and things, from rain and surf to birds, traffic and machines, synthesised, every event placed in the stereo field.**

*locus* is Latin for "place", as in *genius loci*, the spirit of a place.
The module makes the sound of somewhere, procedurally: no samples, no loops,
nothing that repeats. Each instance is one layer of a scene: rain on a tin
roof, a stream, wind in the wires, a fire, a field of crickets, a blackbird,
a street, a train going by, a fan in the corner. A scene is several
instances in the same patch, and nothing ties them together, so a fire can
burn in the rain or cicadas sing in a gale.

The engines follow Andy Farnell's *Designing Sound* (MIT Press, 2010): for
each sound, find what the ear listens for and build the cheapest model that
gives it, mostly from noise, filters, a few oscillators and well-shaped
control signals. They are plausible rather than exact, and sometimes a
little strange; that is intended.

```
 AMOUNT  P1-P4  VARIANT
    │      │       │
    v      v       v
 ┌─────────────────┐   events   ┌──────────────────────┐
 │ behaviour       │──────────> │ each event placed:   │
 │ (when, where)   │            │ pan + ITD, and depth │
 │ generators      │            │ (level, air, width)  │──┐
 │ (what it sounds)│──> beds ──>│ beds spread wide     │  │
 └─────────────────┘            └──────────────────────┘  v
                                width, level, DC block, limit ──> L R
```

## Controls

| Control | What it does |
| --- | --- |
| **engine** (top left) | Picks one of twenty engines, in five families; the display shows it and its variant. The change fades the old engine out and the new one in over about 50 ms. |
| **VARIANT** (under engine) | What the engine sounds through: a surface, a place, a species, a machine. The knob is cut into as many parts as the engine has variants, and its name is the variant's; a change dips like an engine change. |
| **AMOUNT** (big knob, top middle) | The engine's main quantity: rain intensity, wind speed, the number of birds, traffic density, a motor's revs. Its name is under the knob, in yellow. |
| **P1-P4** | The engine's own controls, top right and the bottom row. Their names are drawn under the knobs and follow the engine, and the tooltips follow too. |
| trimpot + jack under each knob | CV added to the knob through the attenuverter: with the trimpot full right, 10 V sweeps the whole knob. |
| **level** | Output level, 0 dB at the default, +6 dB at the top. |
| **event** | A 1 ms trigger at every discrete event: a near raindrop, a crackle, a chirp or a song, a wave breaking, a footstep, a vehicle passing closest, a machine's strike. |
| **L**, **R** | The stereo output, about 0.5 V RMS at the default knobs, peaks well inside ±10 V. Sparse, peaky sounds (footsteps, creaks, a country road, clockwork) sit lower, down to 0.2 V, so their peaks stay in range. With R unpatched, L carries the mono sum. |

The display and the knob names are drawn by the module; in the module
browser they show Rain's.

## Context menu

- **Engine**: the full list, grouped by family.
- **Variant**: the list, which moves the VARIANT knob to the one picked.
- **Seed**: *Random at every load* gives a new performance each time the
  patch opens; *Fixed* plays the same patch the same way every time. *New
  seed now* draws another.
- **Quality**: Eco, Normal, High. How many voices an engine may hold at
  once (crackles, drops, insects, bubbles). Normal is fine for most scenes;
  Eco halves it, High doubles it.
- **Stereo width**: 0 to 100%.

## Engines

Every engine has AMOUNT and VARIANT. The table gives the four knobs
between them, in panel order, and the variants in VARIANT's order.

| Engine | AMOUNT | P1 | P2 | P3 | P4 | Variants |
| --- | --- | --- | --- | --- | --- | --- |
| Rain | intensity | drop | hard | patter | wind | Leaves, Metal roof, Asphalt, Glass, Puddles, Tent |
| Water | flow | turbul | bubble | splash | width | Stream, Pour, Boiling |
| Surf | swell | period | break | foam | undertow | Sand, Pebbles, Rocks |
| Wind | speed | gusts | turbul | whistle | obstacle | Open, Wires, Cracks, Building edges |
| Foliage | wind | density | leaf | dry | gusts | Leaves, Grass, Pines, Dry leaves |
| Fire | size | crackle | pop | hiss | roar | Wood, Brush, Fireplace |
| Thunder | rate | power | rumble | crack | echo | none |
| Creak | activity | tension | size | material | damping | Floor, Door, Hull, Rope, Steel beam, Ice |
| Birds | count | activity | diversity | size | response | Robin, Blackbird, House sparrow, Cuckoo, Collared dove, Scops owl, Long-eared owl, Barn owl, Common gull, Mix |
| Chorus | count | temp | sync | pitch | pulse | Field cricket, Tree cricket, Grasshopper, Cicada |
| Buzz | count | wingbeat | erratic | fly-by | texture | Mosquito, Fly, Bee, Swarm |
| Frogs | count | activity | sync | pitch | response | Spring peeper, Green tree frog, American toad, Bullfrog, Chorus frog, Pond |
| Traffic | density | speed | mix | wet | lanes | Urban street, Ring road, Country road |
| Train | rate | speed | length | brakes | enclosure | Train, Tram, Metro |
| Aircraft | rate | altitude | speed | thrust | air | Jet, Propeller, Helicopter |
| Footsteps | people | pace | weight | irregular | hard | Asphalt, Gravel, Wood, Grass, Snow, Puddles |
| Motor | rpm | load | cylinders | exhaust | rough | Generator, Idling car, Marine diesel, Two-stroke |
| Machinery | speed | load | poly | impact | rattle | Factory, Workshop, Pump, Clockwork, Press |
| Fan | speed | blades | turbul | duct | imbalance | Fan, Air conditioner, Duct, Extractor |
| Electric | intensity | harmonics | buzz | unstable | crackle | Mains 50 Hz, Mains 60 Hz, Neon, Transformer, Radio static |

## Fluids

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

### Surf

A wave is a sequence of envelopes over noise (methods from ch. 36, 38 and
41): a low swell as the face rises and a hiss as its top spills, the crash
through a lowpass that opens and closes with it while the breaking point
runs along the beach, the fizz of foam thinning into separate pops, then
the backwash. Under it all the sea itself, a low bed that rises and falls
with the waves; sets of bigger waves come and go.

- **swell**: wave size: louder, longer and brighter.
- **period**: 3 to 18 s between waves, about 7 s at the middle.
- **break**: from a slow spilling wave to a sharp one that thumps.
- **foam**, **undertow**: how long and loud the fizz and the backwash are.

Sand draws back as a falling hiss; Pebbles as stones dragged down the
beach, each knock ringing at its own pitch; Rocks thumps harder, the water
falls back off the rocks and drains away gurgling. Between waves there are
seconds of only the sea: that is the sea, not a fault.

## Air and fire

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

### Foliage

Leaves in the wind (ch. 34's crackle driven by ch. 41's wind). One wind
speed is remembered and each clump of leaves reads it through its own
delay and its own inertia, so a gust crosses the tree and the leaves go on
shaking after it. Each clump is a rustle (Farnell's leaf mask, which opens
as the wind rises), small crackling grains, and a broad sigh for the whole
tree moving.

- **wind**: the base speed; **gusts**: how much it swells and drops.
- **density**: how full the rustle is.
- **leaf**: small and high to big and low.
- **dry**: green and soft to brittle, brighter and grainier.

Grass is high, fine and quick; Pines is mostly the sigh; Dry leaves scrape
on the ground and now and then one tumbles across the field.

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

### Thunder

Storms at a distance and overhead (ch. 40). Each strike draws its own
distance: a near one cracks and tears before the roll, a far one is only a
low, longer rumble. The strike is a short fierce burst, then the rumble
rolls in loud and quiet stretches while it drifts across the field,
followed by echoes off the land, early ones brighter on one side, late ones
duller on the other. No variants.

- **rate**: from a strike every 45 s on average to one every 2 s; the gaps
  scatter. The first one comes about a second after a reset.
- **power**: energy and length of the strike, depth of the rumble.
- **rumble**: the tail, 3 to 20 s.
- **crack**: brings strikes nearer and the crack louder.
- **echo**: how much the land answers.

Thunder is mostly bass: it is thin on small speakers.

## Structures

### Creak

Stick and slip (ch. 32): a force builds, the surfaces hold, then let go in
a slip that is louder the longer they held, again and again, each slip
striking the body of whatever is creaking. Every variant has its own body
and its own gesture: someone walking across floorboards, a door swung by an
unsteady hand, a wooden hull working on the swell, a rope swaying under a
load, a steel beam that pops and groans, an ice sheet whose large cracks
send a falling whistle across it.

- **activity**: how often and how long it creaks.
- **tension**: a slow ratchet of separate clicks up to a squeal.
- **size**: the body's pitch.
- **material**: wood to metal: longer rings, more regular, brighter.
- **damping**: how quickly the body stops ringing.

## Animals

### Birds

Song as breakpoints (ch. 51): every song note is a few partials under a
pitch envelope and a loudness envelope, with a little wobble, sometimes a
fast pulse or a buzz. A species is data: its phrases, how it strings them
into bouts and how long it rests. The house sparrow, the two owls, the gull
and every frog come from the models in Bill Schottstaedt's `animals.scm`
(the Snd package), converted by `tools/locus/gen_birds.py`; the robin,
blackbird, cuckoo, collared dove and scops owl are written for locus from
descriptions of their songs (`tools/locus/birds_eu.json`).

- **count**: one bird up to twenty-four, of which only the species' usual
  share sings at once (so the middle is two cuckoos, not seven).
- **activity**: long rests and short bouts up to nearly constant song.
- **diversity**: for one species, how many of its phrases each bird uses;
  for Mix, how many species take part, garden birds first.
- **size**: how much the birds differ: bigger ones lower and slower.
- **response**: how often another bird answers a song, a moment later.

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

### Buzz

Flying insects (ch. 50): a wingbeat built from its harmonics (the book's
table for the fly) plus a rasp, two wings slightly apart, the pitch
wandering. They wander round a resting place, dart, land and fall silent,
take off again with the pitch rising; now and then one flies past your
head, with the pitch dropping as it goes (a Doppler shift, small at an
insect's speed). Swarm is a cloud of bees moving as one.

- **count**: how many.
- **wingbeat**: the pitch, 0.6 to 1.65 times.
- **erratic**: warble, darts, how far the two wings differ.
- **fly-by**: how often one passes and how close.
- **texture**: smooth hum to a rough rasp.

### Frogs

Calls from `animals.scm` (see Birds) on the same machinery: each frog calls
in bouts, rests, and sits at its own place in the pond.

- **count**: one frog to thirty-two.
- **activity**: rests, bout length and call rate.
- **sync**: the middle is every frog for itself; above it they fall into
  step and call together, below it they push apart and take turns, as real
  choruses of peepers and tree frogs do.
- **pitch**: 0.7 to 1.4 times.
- **response**: a call wakes a resting frog of the same kind, which joins in.

Pond mixes all five kinds.

## City and machines

Traffic, Train and Aircraft move. Each passing source is heard where it was
when the sound left it, with the pitch drop of a Doppler shift as it goes
by, the level and brightness of its distance, a reflection off the ground,
and its direction in the stereo field.

### Traffic

Vehicles one by one (ch. 45): an engine of firing pulses through an exhaust
and a silencer, tyres on the road rising with speed, and a bed of traffic
further off. Cars cruise, pull away through their gears or coast; trucks
are slow diesels with air brakes, motorbikes high and bright. In town they
come in groups, as if let through by lights, and someone sounds a horn.

- **density**: how many go by.
- **speed**: how fast, live on the vehicles already passing.
- **mix**: cars only up to many trucks and motorbikes.
- **wet**: dry road to spray and swish.
- **lanes**: one lane to several, nearer and further.

### Train

Rail joints and traction. The clickety-clack is not a loop: every axle of
every car strikes the joints by the track in turn, so the rhythm comes from
the speed and the layout of the bogies. Under it rolling noise, the
locomotive's motor (diesel or electric, after ch. 44), brakes that squeal,
a horn for the train, a bell for the tram.

- **rate**: how often a train comes.
- **speed**: how fast.
- **length**: a few cars to a long train.
- **brakes**: how often and how hard a train slows as it passes.
- **enclosure**: open air to a cutting, a station, a tunnel, with the gust
  of air pushed ahead of a metro.

### Aircraft

Jets (ch. 47), propeller planes and helicopters (ch. 48), each loud in its
own direction: a jet's whine comes ahead of it and its roar behind, a
propeller is loudest side-on, a rotor slaps when it is heading for you,
chops as it goes by and thunders with downwash overhead.

- **rate**: how often one comes.
- **altitude**: low over the roofs to high and far.
- **speed**, **thrust**: how fast and how hard it works.
- **air**: how much the air dulls and swells the distant sound.

### Footsteps

Walkers crossing in front of you (ch. 49). Each step is the book's ground
force, heel, edge of the foot and ball, overlapping when walking and with
a flight between them when running; the surface turns that force into
sound: a scuff and grit on asphalt, gravel's crunch, hollow boards, grass,
snow packing down with a squeak, splashes.

- **people**: one walker to six.
- **pace**: a stroll to a run, the weight moving from heel to ball.
- **weight**: light to heavy.
- **irregular**: an even gait to stumbles and scuffs.
- **hard**: soft soles to hard heels.

### Motor

A running engine (ch. 44, 45): a firing per cylinder, each a little
different, so it lumps at idle; the pulses ring an exhaust pipe and a
silencer, thud through the block and tick in the valves. A generator with
its alternator, an idling car, a marine diesel heavy on its own inertia, a
two-stroke that skips at low revs.

- **rpm**: the revs.
- **load**: works it harder: lower, deeper, rougher.
- **cylinders**: 1 to 12, starting at the variant's own count.
- **exhaust**: muffled to open pipe.
- **rough**: a sweet engine to a sick one, with misfires and the odd bang.

### Machinery

Mechanisms on one shaft (ch. 43, 44): each turns at a simple ratio to the
others and strikes at fixed points of its turn, each part ringing at its
own pitches, so the rhythm is a polyrhythm that holds together. A motor
drives them, the housing rings under them. Clockwork is the book's clock,
and fills a shop with clocks as the knob turns.

- **speed**: the shaft.
- **load**: drags it and hits harder.
- **poly**: one mechanism to six, the ratios less simple as they come in.
- **impact**: soft thumps to sharp bright strikes.
- **rattle**: loose parts that bounce and chatter.

### Fan

Blades through air (ch. 46): a pulse at each blade's passing, the noise of
each blade swept as it goes by, the moving air, a duct that colours it, the
motor's hum. The air conditioner adds its compressor, the extractor a
whistle in its grille.

- **speed**: the rotor.
- **blades**: 2 to 13; more blades, smoother and quieter.
- **turbul**: how much the air rushes and flutters.
- **duct**: from open air to a resonant pipe (clearest above 80%).
- **imbalance**: an even rotor to a wobbling one that ticks its guard.

### Electric

Hum and sparks (ch. 39). Mains hum exactly at 50 or 60 Hz and its
harmonics, slowly phasing and swelling; arcing that buzzes at twice the
mains; snaps when the hum swells too far. Neon flickers, a transformer
hums deep and even; Radio static is its own thing: hiss that fades,
crackles from distant lightning, whistles drifting, mains breaking through.

- **intensity**: level and activity.
- **harmonics**: a pure hum to a bright one (on Radio static, the whistles).
- **buzz**: how hard it is driven, and the arcing.
- **unstable**: steady to wavering, flickering, fading.
- **crackle**: how often it snaps.

## Placing

Every sound an engine makes is placed inside the layer: each event gets a
direction, a constant-power pan plus an interaural time difference of up to
0.66 ms on the far channel, and a depth. An engine scatters its emitters
around a nominal distance, and the nearer ones come out louder, brighter and
wider than the far ones, so a field of crickets has crickets close by and
crickets further off. The beds are spread across the field.

How far away the whole layer sits is left to the patch: a lowpass gate for
level and air, a reverb for the room. The module adds no reverb of its own,
so it takes yours without a second room under it.

## Notes

- The output runs 32 samples (0.7 ms at 48 kHz) behind the controls: the
  engines read their knobs once per block.
- With a fixed seed the output is the same, sample for sample, every time
  the patch opens; `test/locus_probe measure` checks it for every engine
  and variant.
- Only the selected engine runs: from 0.2% (Wind) to about 1% (Water,
  Electric) of one core at 48 kHz, Normal quality, AMOUNT at 80%
  (`test/locus_probe cpu`).
- The design and the sources of each engine are in `doc/design/locus.md`.
