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

The engines are ports of Andy Farnell's Pure Data patches for *Designing
Sound* (MIT Press, 2010). For each sound his practical finds what the ear
listens for and builds the cheapest model that gives it, mostly from noise,
filters, a few oscillators and well-shaped control signals. Each engine
re-implements the signal flow of the patches, with their constants, and
puts a scene around it: several sources at once, placed in the field,
coming and going. Where the book has no patch for a sound, the engine is
built from the patches nearest to it, and its section says which. The
patches are Farnell's and are not distributed with the module; none of
their code is copied. The engines are plausible rather than exact, and
sometimes a little strange; that is intended.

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
| **event** | A 1 ms trigger at every discrete event: a near raindrop, a crackle, a chirp or a song, a wave breaking, a footstep, a vehicle passing closest, a machine's strike, an engine cycle. Wind and Fan are continuous and send none. |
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
| Rain | intensity | drop | wash | patter | wind | Leaves, Metal roof, Asphalt, Glass, Puddles, Tent |
| Water | flow | turbul | depth | soft | width | Stream, Pour, Boiling |
| Surf | swell | period | break | foam | undertow | Sand, Pebbles, Rocks |
| Wind | speed | gusts | squall | whistle | obstacle | Open, Wires, Doorways, Warm |
| Foliage | wind | density | leaf | dry | gusts | Leaves, Grass, Pines, Dry leaves |
| Fire | size | crackle | density | hiss | roar | Wood, Brush, Fireplace |
| Thunder | rate | power | rumble | crack | echo |  |
| Creak | activity | tension | size | material | damping | Floor, Door, Hull, Rope, Steel beam, Ice |
| Birds | count | activity | diversity | size | response | Robin, Blackbird, House sparrow, Cuckoo, Collared dove, Scops owl, Long-eared owl, Barn owl, Common gull, Mix |
| Insects | count | temp | sync | pitch | pulse | Field cricket, Tree cricket, Grasshopper, Cicada |
| Buzz | count | wingbeat | erratic | fly-by | texture | Mosquito, Fly, Bee, Swarm |
| Frogs | count | activity | sync | pitch | response | Spring peeper, Green tree frog, American toad, Bullfrog, Chorus frog, Pond |
| Traffic | density | speed | mix | wet | lanes | Urban street, Ring road, Country road |
| Train | rate | speed | length | brakes | enclosure | Train, Tram, Metro |
| Aircraft | rate | altitude | speed | thrust | air | Jet, Propeller, Helicopter |
| Footsteps | people | pace | weight | irregular | roll | Dirt, Gravel, Wood, Grass, Snow, Puddles |
| Motor | rpm | load | cylinders | exhaust | rough | Generator, Idling car, Marine diesel, Two-stroke |
| Machinery | speed | load | poly | impact | rattle | Factory, Workshop, Pump, Clockwork, Press |
| Fan | speed | blades | turbul | duct | width | Fan, Air conditioner, Duct, Extractor |
| Electric | intensity | harmonics | buzz | unstable | crackle | Mains 50 Hz, Mains 60 Hz, Arcing, Transformer |

Thunder has no variants.

Each section names the chapter of the book and the patches the engine
follows. A knob described as "the patch's value at the middle" plays the
patch as Farnell saved it with that knob at its default.

## Fluids

### Rain

Farnell's rain patches (ch. 38). Rain is the same drop many times; the
variety is in what it hits, so each surface is one of the book's drop
generators striking something:

- **Asphalt**: rain on a hard surface. Streams of short clicks at random
  moments, each a little parabolic pulse whose width sets its pitch, through
  a highpass.
- **Leaves**: rain on a leaf. A drop generator per bough, each in its own
  place, ticking through a highpass.
- **Glass**: rain on a window. Drops on the book's dispersive pane, two
  short delays feeding each other through narrow bands that are ring
  modulated and thrown back, which gives the pane its metallic shimmer. One
  pane left, one right.
- **Metal roof**: the same pane as a sheet of steel, as the book suggests
  for its rain on a tin roof: bigger, brighter, ringing longer.
- **Tent**: the pane as a slack plastic sheet, low and damped, struck by
  the longer pulse of a surface that gives.
- **Puddles**: rain on water. Each drop is a small bubble whose pitch rises
  as it dies away: a "plip".

Over any surface lies the book's ambient rain: a pink wash for the rain
further off, and a patter of near drops filling in between the single
drops and the wash.

- **intensity**: how many drop generators run, one to eight, thickening
  smoothly; the wash and the patter grow with it.
- **drop**: drop size. Small drops click high and quick; big ones thud and
  come slower.
- **wash**: the level of the wash, from nothing to a steady hiss behind the
  drops.
- **patter**: the level of the patter.
- **wind**: a slow gust that leans on how fast the drops come.

### Water

Farnell's running water (ch. 36), pouring (ch. 37) and bubbles (ch. 35).

- **Stream**: several running-water sources across the field, as the book
  suggests instancing three or four of them. Each is a sine that jumps to a
  random pitch at a steady rate and sounds only on the way up, a cavity
  closing behind a stone; together they are a brook.
- **Pour**: the book's pouring gesture, glass after glass. Two
  running-water sources and a stream of bubbles sound through the air
  column of the glass, four resonant bands whose pitch rises as it fills;
  when the glass is full the flow eases off. The pause between glasses and
  a new place for each are added.
- **Boiling**: the book's bubble factory, many bubbles at once, wrapped so
  that they come in bursts (the chapter's own exercise). Each bubble is a
  short rising chirp, the smaller ones higher.

The knobs mean a little different things per variant:

- **flow**: Stream, how fast the pitches jump and how many sources run;
  Pour, how long a glass takes, 9 s at the middle; Boiling, how many
  bubbles.
- **turbul**: Stream and Pour, how far the pitch jumps; Boiling, how much
  the bubbles bunch into bursts with quiet between.
- **depth**: Stream and Pour, lower as it turns up, deeper water; Boiling,
  the size of the bubbles.
- **soft**: Stream and Pour, how smoothly each jump slides: low is hard and
  drippy, high is smooth. Boiling, how much the bubble sizes vary.
- **width**: how far apart the sources are placed.

### Surf

The book has no surf patch. Surf is built from the patches a shore is made
of: the foam's crackle is the patter of the rain patches (ch. 38), thinning
as the foam ages; its popping bubbles are the bubble of ch. 35; the stones
of a shingle beach are the rain's parabolic click ringing short stone
modes; water draining from rocks is the running water of ch. 36 with drips.
The shape of each wave is envelopes over noise, the way the book shapes its
wind (ch. 41).

A wave is a sequence: a low swell as the face rises, the crash through a
lowpass that opens and closes with it while the breaking point runs along
the beach, the fizz of foam thinning into separate pops, then the backwash.
Under it all the sea itself, a low bed that rises and falls with the waves;
sets of bigger waves come and go.

- **swell**: wave size: louder, longer and brighter.
- **period**: 3 to 18 s between waves, about 7 s at the middle.
- **break**: from a slow spilling wave to a plunging one that thumps.
- **foam**: how long and dense the fizz is.
- **undertow**: how long and loud the backwash is.

Sand draws back as a falling hiss over a thin crackle; Pebbles as stones
dragged down the beach, each knock ringing at its own pitch; on Rocks the
water drains away gurgling out of the gaps. Between waves there are seconds
of only the sea: that is the sea, not a fault.

## Air and fire

### Wind

Farnell's wind patches (ch. 41), the full scene and the warm wind. Wind
has no sound of its own; it sounds where it meets things. One air speed is
made, a slow ten-second swell with gusts on top that grow with it and
squalls only when it is strong, and every source sounds it in its own way:
a rough band of noise for buildings, doorways that howl only within a
window of speeds, wires that whistle with a pitch following the speed, and
leaves whose rustle passes only when the wind is up. The patches mean each
obstacle to hear the speed a little later than the last, but Pd ignores
the delay they ask for, so in the patches every source hears the same
moment, and so it is here.

- **speed**: the swell, the patch's value at the middle, double at the
  top.
- **gusts**: how much the gusts move the speed, from steady to blustery.
- **squall**: how hard the squalls hit when the wind is strong.
- **whistle**: the level of the pitched sources (the wires, the doorways;
  the high hiss in Warm).
- **obstacle**: their size: bigger obstacles whistle and howl lower.

Open is the full scene, buildings, doorways, wires and leaves; Wires keeps
the buildings and the wires, Doorways the buildings and the doorways. Warm
is the book's warm wind: a low roar, a band that opens as the wind
strengthens, finer leaves and a soft high hiss.

### Foliage

The book has no foliage patch. Foliage is the leaves of Farnell's wind
patches (ch. 41), with the crackle of his fire (ch. 34) for dry leaves,
under the same wind as Wind. Noise passes the leaves only where it rises
above a threshold that the wind lowers, so a breeze lets through a few dry
ticks and a gust a dense hiss, and the leaves follow the wind slowly, so
they go on shaking after a gust has passed. The patch's leaves are one
voice; a tree is four clumps of it across the field.

- **wind**: the speed, the patch's value at the middle.
- **density**: how readily the noise gets through, sparse ticks to a full
  rustle.
- **leaf**: small and high to big and low.
- **dry**: the crackles of Dry leaves (the other variants have none).
- **gusts**: how much the wind swells and drops.

Leaves is the wind patch's tree leaves; Grass the warm wind's finer, higher
leaves; Pines the warm wind's high hiss over its fine leaves; Dry leaves
the tree leaves with crackles that come with the gusts.

### Fire

Farnell's fire (ch. 34), the full fire patch. A fire is a volume, not a
point: several generators side by side, each one noise feeding three parts
that rise and fall together because they come from the same noise.
Crackles are short bursts of bandpassed noise whose length and pitch come
from one random number, so the longer ones are higher; hissing is gas
escaping, long near silences and sudden loud bursts; lapping is the
flames' low flutter around 30 Hz. The patch runs four generators, each
through its own band.

- **size**: how many generators burn, one to seven, the patch's four at the
  middle; the extra ones are placed across a wider fire.
- **crackle**, **hiss**, **roar**: the level of the crackles, the hissing
  and the lapping, the patch's mix at the middle.
- **density**: how readily a crackle fires, sparse to busy.

Wood is the patch as it is. Brush crackles sharper and twice as readily,
with half the lapping; Fireplace has half the hiss, fewer crackles and more
lapping.

### Thunder

Farnell's thunder (ch. 40), played as a storm: strikes come at random, may
overlap, and each is placed somewhere across the field. One strike, as the
patch plays it: the strike itself, a volley of noise bursts that grow
lower, quieter and longer as it runs; the rumble, noise sampled at a
wandering rate into a rolling roar that darkens over several seconds; a
deep swell that rises a second later and falls over twenty; a rattling
afterimage; the whole receding along the bolt, duller as it goes; then
echoes off the land for up to 12 s, each from its own side. The first
strike after a reset comes within a second or two, and it is a strong one.

- **rate**: from a strike every 45 s on average to one every 2 s; the gaps
  scatter.
- **power**: a denser, brighter rumble.
- **rumble**: stretches the whole strike, from half to twice its length.
- **crack**: the level of the strike's volley, the patch's at the middle.
- **echo**: how much the land answers; 0 switches the echoes off.

Thunder is mostly bass: it is thin on small speakers.

## Structures

### Creak

Farnell's door creak (ch. 32). Stick and slip: while a force pushes, the
surfaces hold, then let go in a slip that is louder the longer they held,
again and again, faster the harder the push. Each slip strikes the body:
a bank of wooden formants and a square panel of short ringing delays. The
book says to recalculate the formants and the panel for other sizes and
materials, which is what the variants and the knobs do; the door at the
middle of every knob is the patch's own numbers. Added: the gestures that
move the force, and several creaking places across the field.

- **Floor**: someone crossing the room, board by board; not every board
  speaks.
- **Door**: the patch's door, swung and swung back by an unsteady hand.
- **Hull**: heavy timbers worked by a slow swell.
- **Rope**: several places at once, noise in every slip, the load peaking
  at both ends of the sway.
- **Steel beam**: rings longer, grinds; it pops, or groans under slow
  loading.
- **Ice**: low, pops and groans, and a big slip sends a falling whistle
  across the sheet (added: without it ice is a low door).

On every variant:

- **activity**: how often and how long it creaks.
- **tension**: how hard it is pushed, from a slow ratchet of separate
  clicks to a squeal.
- **size**: the body's pitch.
- **material**: soft and woody to sharp and clicky, the formants narrower
  and more of the bare slip heard.
- **damping**: how long the panel rings.

## Animals

### Birds

Every note is sung by Farnell's model of a bird's voice box (ch. 51, the
bird patches): two pulse oscillators for the bronchi through a ring
modulator into the syrinx, two resonances for the trachea, a beak.
Farnell says the hard part is not the voice but the control data, and
proposes breakpoint lists; that is what a species is: its notes as pitch
and loudness envelopes, its phrases, how it strings them into bouts and how
long it rests. The house sparrow, the two owls and the gull come from the
models in Bill Schottstaedt's `animals.scm` (the Snd package), taken from
sonograms and converted by `tools/locus/gen_birds.py`; the robin,
blackbird, cuckoo, collared dove and scops owl are written for locus from
descriptions of their songs (`tools/locus/birds_eu.json`).

- **count**: one bird up to twenty-four, of which only the species' usual
  share sings at once (so the middle is two cuckoos, not seven).
- **activity**: long rests and short bouts up to nearly constant song.
- **diversity**: for one species, how many of its phrases each bird uses;
  for Mix, how many species take part, garden birds first.
- **size**: how much the birds differ: bigger ones lower and slower.
- **response**: how often another bird answers a song, a moment later.

### Insects

Farnell's insects (ch. 50 and the insect collection that comes with the
book), one patch per animal:

- **Field cricket**: the book's cricket. One slow cycle is everything: a
  chirp of clicks on a 4.5 kHz carrier, then silence.
- **Tree cricket**: the collection's Japanese cricket, a 3 kHz tone
  warbling quickly in soft pulses, switching on and off at random.
- **Grasshopper**: the collection's rattler, a narrow band of noise in fast
  pulses swelling and fading every two seconds.
- **Cicada**: the book's cicada, two high bands of noise, ring modulated
  and pulsed, its call changing every few seconds between a fast rattle, a
  slower pulse and a long drone.

Ours is the population: each animal's call cycle is coupled to the others',
each rests now and then, each has its own small spread of rate and pitch
and its own place.

- **count**: one to twenty-four animals (Quality caps it: 6 in Eco, 12 in
  Normal).
- **temp**: 10 to 40 °C. Insects call faster when warm (Dolbear's law): a
  quarter of the patch's rate at 10 °C, the patch's at 25 °C, nearly
  twice at 40 °C, and the pitch rises a little with it.
- **sync**: from every animal on its own clock to the whole field calling
  as one. The call phases are coupled through their mean (Kuramoto), so
  synchrony grows by itself past a threshold rather than being imposed.
- **pitch**: the carriers and bands, 0.7 to 1.4 times.
- **pulse**: soft rounded pulses to sharp clicks.

### Buzz

Farnell's flying insects (ch. 50 and the insect collection):

- **Fly**: the book's housefly, two wings, each a bent triangle wave with
  a sharp upstroke and a wobbling downstroke, both on one wandering beat
  (the book: modulating each wing separately sounds completely wrong).
- **Mosquito**: the collection's mosquito, two thin pulse trains at about
  600 Hz through a high band, one a little off the other.
- **Bee**: the collection's bee, the same patch lower, about 300 Hz.
- **Swarm**: many bees round a cloud that does the wandering and the
  passing.

Ours is the flight: they wander round a resting place, dart, land and fall
silent, take off again with the beat rising; now and then one flies past
your head, with the pitch dropping as it goes (a Doppler shift, small at an
insect's speed).

- **count**: how many.
- **wingbeat**: the pitch, 0.6 to 1.65 times.
- **erratic**: how far the beat wanders, and darting flight.
- **fly-by**: how often one passes and how close.
- **texture**: for the fly, the wings' wobble, smooth to rough; for the
  mosquito and the bee, the width of the wing pulses, thin and buzzy to
  fuller.

### Frogs

Calls from `animals.scm` (see Birds), voiced by the frog of Farnell's
insect collection: a sharp pulse at the call's pitch through three resonant
formants, the vocal sac, which stay put while the pulse rate moves, so the
harmonics sweep through them as in Farnell's croak. Each frog calls in
bouts, rests, and sits at its own place in the pond.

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

Each vehicle runs Farnell's car engine (ch. 45, the advanced engine patch):
four cylinders with a jittering fuel supply, knocks and clanks from the
transmission, the whole engine shaking, through an exhaust pipe that
stretches and squeezes once a cycle. A car is the patch as saved; a truck
the same patch as a six-cylinder diesel with a longer pipe and harder
knocks; a motorbike two cylinders and a short pipe. The revs follow a gear
model: cars cruise, pull away through their gears or coast. The book names
tyres the second loudest source but gives no patch, so the tyres are added:
pink noise in a band near 1 kHz over a low road rumble, rising with speed,
and on a wet road a high spray and a swish. Under the passing vehicles the
further traffic, in proportion to the density. In town they come in groups,
as if let through by lights.

- **density**: how many go by.
- **speed**: how fast, live on the vehicles already passing.
- **mix**: cars only up to many trucks and motorbikes.
- **wet**: dry road to spray and swish.
- **lanes**: one lane to four, nearer and further.

### Train

The book has no train; Train is built from its patches. The clickety-clack
is the clock tick of ch. 43, tuned as a rail joint with a low thump for the
wheel: the joints lie by the track and every axle of every car strikes
them in turn, so the rhythm comes from the speed and the layout of the
bogies. The rolling is the rolling can of the book's rolling practical,
uneven ground and a regular roll at the wheel's turn, tuned to wheel and
rail and heard along the whole train, so the Doppler shift is heard at its
ends and not in the middle. The traction is the electric motor of ch. 44
under every car of a tram or a metro and in the train's locomotive, which
as often as not is a diesel instead, the car engine of ch. 45 as eight
slow cylinders. Not from a patch, kept because a knob or a variant needs
it: the brake squeal, the tram's bell, and the enclosure.

- **rate**: how often a train comes.
- **speed**: how fast.
- **length**: a few cars to a long train.
- **brakes**: how often and how hard a train slows as it passes.
- **enclosure**: open air to a cutting, a station, a tunnel, with the gust
  of air pushed ahead of a metro.

### Aircraft

Farnell's jet engine (ch. 47) and helicopter (ch. 48), flown across the
sky. The jet is a burning roar of filtered, clipped noise and a turbine
whine of five tones; the helicopter is a piston engine, the main rotor's
blade slap, the tail rotor and the gearbox. The book has no propeller
plane: it is built from the helicopter's own parts, its piston engine at a
flat four's firing rate and its rotor timed at the propeller's blades, with
less slap and more edge noise. Each is loud in its own direction: a jet's
whine comes ahead of it and its roar behind; a rotor slaps when it heads
for you and whooshes as it goes, with the rotor dipping and the engine
peaking overhead, as the book reports from recordings. The ground
reflection sweeps a comb as it nears, the book's "phasing on approach".

- **rate**: how often one comes.
- **altitude**: low over the roofs to high and far.
- **speed**, **thrust**: how fast and how hard it works.
- **air**: how much the air dulls the distant sound and makes it wax and
  wane.

### Footsteps

Farnell's walker (ch. 49). The patch separates the walker from the ground,
and so does this: a stride cycle sets each foot's contact, overlapping
when walking and with a flight between them when running; each contact is
the book's ground force, heel, the outer edge of the foot and ball; and the
surface turns that force into sound. Dirt is a thud over a crackle,
Gravel's crunch is filtered noise, Wood a few narrow board resonances,
Grass a soft thud and a high swish, Snow a packing crunch. Puddles is not in
the patch: it walks on dirt and adds a splash at each step, bubbles and
drops falling back. Added: several walkers crossing the field.

- **people**: one walker to six.
- **pace**: a stroll to a run, the weight moving from heel to ball.
- **weight**: light to heavy.
- **irregular**: an even gait to strides and steps that change from one to
  the next.
- **roll**: how much the outer edge of the foot sounds between heel and
  ball, the patch's value at the middle.

### Motor

Farnell's car engine (ch. 45, the advanced engine patch), block for block:
four cylinders firing in turn, each a little different as the fuel supply
jitters; knocks and clanks from the transmission on every turn; the whole
engine shaking; all through an exhaust pipe that is stretched and squeezed
once a cycle. A change in revs glides over a quarter of a second, the
engine's inertia. The variants are the patch's own controls set
differently: a generator held near a steady speed, two cylinders and a
short muffler; the idling car, the patch as saved; a marine diesel, slow,
with a long, live pipe and heavy knocks; a two-stroke, one cylinder firing
twice a cycle into a short ringing chamber. The event jack fires at each
engine cycle.

- **rpm**: the revs.
- **load**: sharper firing and harder knocks.
- **cylinders**: how many of the patch's four fire, one to four, the
  variant's own count at the middle.
- **exhaust**: how much the pipe is stretched and how long it rings, from
  muffled to open.
- **rough**: a sweet engine to a sick one, the fuel supply jittering.

### Machinery

Farnell's clocks (ch. 43) and motors (ch. 44).

- **Clockwork** is the book's clock: the escapement's high double click at
  every step, two kinds of tick taking turns on every other step, the hand
  once in eight, all ringing a small case. **poly** fills a shop with
  clocks, each its own rate, pitch and case.
- **Factory**, **Workshop**, **Pump**, **Press** have no patch of their
  own: they are the book's electric motor driving the clock's mechanisms.
  The motor turns a shaft; mechanisms geared to it at simple ratios strike
  at fixed points of their turn, so the rhythm is a polyrhythm that holds
  together. Each strike is the clock's tick tuned to the part, a heavy part
  low with long decays, and the case becomes the factory hall, the pump
  house or the press frame. Factory is stamps, conveyors and ratchets on a
  low drive; Workshop a lathe and a drill press on a fast small motor;
  Pump piston strokes with a valve clacking after each; Press slow
  stamping presses, a deep blow and the die's high one.

The knobs act on the clocks, or on the motor and its mechanisms:

- **speed**: Clockwork, the tick rate; the others, the motor.
- **load**: Clockwork, the size of the case, smaller and higher as it
  turns up; the others, the shaft drags, the motor's brushes hiss louder
  and its hum rings more.
- **poly**: one clock or mechanism to several.
- **impact**: soft to sharp: how long every strike rings, from twice the
  patch's to half.
- **rattle**: how much of each tick's burst of clicks sounds: one click at
  zero, the patch's pattern at the middle, more clicks filling in toward
  the top.

### Fan

Farnell's ventilation system (ch. 46): a pulse at each blade's passing over
noise it modulates, a motor turning faster than the fan, all through a
pipe of two delays feeding each other. The fan winds up and down slowly
when **speed** moves, as the patch's does. The variants are the patch's
controls set differently: the Fan is the patch as saved, two blades; the
Air conditioner a slow three-bladed propeller over a heavier motor, in a
box rather than a pipe; the Duct a fan far up a long duct, the pipe live;
the Extractor small and fast behind a grille, in a short housing. Fan sends
no events.

- **speed**: the rotor.
- **blades**: how many, a few either side of the variant's own count.
- **turbul**: how loud the air's noise is.
- **duct**: how much the pipe rings, from open air to a resonant pipe.
- **width**: the beat of the blades, from a soft whirr to sharp narrow
  pulses.

### Electric

Farnell's hum and sparks (ch. 39). Mains 50 Hz and Mains 60 Hz are his
transformer with bad insulation: a buzzing hum at twice the mains whose
tone walks slowly round, flickering in level; sparks, a short chirp at the
end of each cycle, let through in random bursts while the hum is strong;
snaps when the hum swells too far; all through a short ringing comb.
Arcing is the sparks alone; Transformer the hum alone, at 50 Hz.

- **intensity**: how often the sparks break through.
- **harmonics**: how much the comb rings, the patch's at the middle.
- **buzz**: how hard the hum flickers.
- **unstable**: how fast the hum's tone walks round, steady at zero.
- **crackle**: the level of the snaps.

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
- Only the selected engine runs: from 0.2% (Fan) to about 1.3% (Traffic)
  of one core at 48 kHz, Normal quality, AMOUNT at 80%
  (`test/locus_probe cpu`).
- The design and the sources of each engine are in `doc/design/locus.md`.
- The panel's background is "Robur III", an oak branch with a gall, a
  woodcut from Carolus Clusius, *Rariorum alioquot stirpium per Hispanias
  observatarum historia* (Antwerp, Plantin, 1576), p. 22, in the public
  domain; the scan is the Biodiversity Heritage Library's, via Wikimedia
  Commons, traced by `tools/panels/gen_locus_plate.py`.
