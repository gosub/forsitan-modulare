# locus

![locus](../img/locus.png)

**A field recording in a box: nineteen sounds of places and things, from rain and surf to birds, traffic and machines, and seven whole scenes made of them, synthesised, every event placed in the stereo field.**

*locus* is Latin for "place", as in *genius loci*, the spirit of a place.
The module makes the sound of somewhere, procedurally: no samples, no loops,
nothing that repeats. Each instance is one layer of a scene: rain on a tin
roof, a stream, wind in the wires, a fire, a field of crickets, a blackbird,
a street, a train going by, a fan in the corner. A scene is several
instances in the same patch, and nothing ties them together, so a fire can
burn in the rain or cicadas sing in a gale. The Scenes engine is the
shortcut: seven places already put together from the others in one
instance.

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
| **engine** (top left) | Picks one of twenty engines, in five families (the last, Scenes, is made of the others); the display shows it and its variant. The change fades the old engine out and the new one in over about 50 ms. |
| **VARIANT** (under engine) | What the engine sounds through: a surface, a place, a species, a machine. The knob is cut into as many parts as the engine has variants, and its name is the variant's; a change dips like an engine change. |
| **AMOUNT** (big knob, top middle) | The engine's main quantity: rain intensity, wind speed, the number of birds, traffic density, a motor's revs. Its name is under the knob, in yellow. |
| **P1-P4** | The engine's own controls, top right and the bottom row. Their names are drawn under the knobs and follow the engine, and the tooltips follow too. |
| trimpot + jack under each knob | CV added to the knob through the attenuverter: with the trimpot full right, 10 V sweeps the whole knob. |
| **level** | Output level, 0 dB at the default, +6 dB at the top. |
| **event** | A 1 ms trigger at every discrete event: a near raindrop, a crackle, a chirp or a song, a wave breaking, a footstep, a vehicle passing closest, a machine's strike, an engine cycle. Wind and Fan are continuous and send none. |
| **L**, **R** | The stereo output, about 0.5 V RMS at the default knobs, peaks well inside ±10 V. Sparse, peaky sounds (footsteps, a country road, clockwork) sit lower, down to 0.1 V, so their peaks stay in range. With R unpatched, L carries the mono sum. |

The display and the knob names are drawn by the module; in the module
browser they show Rain's.

## Context menu

- **Engine**: the full list, grouped by family.
- **Variant**: the list, which moves the VARIANT knob to the one picked.
- **Seed**: *Random at every load* gives a new performance each time the
  patch opens; *Fixed* plays the same patch the same way every time. *New
  seed now* draws another.
- **Quality**: Eco, Normal, High. How many voices an engine may hold at
  once (crackles, drops, birds, walkers, bubbles). Normal is fine for most
  scenes; Eco halves it, High doubles it.
- **Stereo width**: 0 to 100%.

## Engines

Every engine has AMOUNT and VARIANT. The table gives the four knobs
between them, in panel order, and the variants in VARIANT's order.

| Engine | AMOUNT | P1 | P2 | P3 | P4 | Variants |
| --- | --- | --- | --- | --- | --- | --- |
| Rain | intensity | drop | wash | patter | wind | Leaves, Metal roof, Asphalt, Glass, Puddles, Tent |
| Water | flow | size | rise | splash | width | Stream, Pour, Boiling, Drip |
| Surf | swell | period | break | foam | undertow | Sand, Pebbles, Rocks |
| Wind | speed | gusts | squall | whistle | obstacle | Open, Wires, Doorways, Warm |
| Foliage | wind | density | leaf | swell | gusts | Leaves, Grass, Pines |
| Fire | size | crackle | density | hiss | roar | Wood, Brush, Fireplace |
| Thunder | rate | power | rumble | crack | echo |  |
| Birds | count | activity | diversity | size | response | Robin, Blackbird, House sparrow, Cuckoo, Collared dove, Scops owl, Long-eared owl, Barn owl, Common gull, Crow, Tawny owl, Mix |
| Insects | count | temp | sync | pitch | pulse | Field cricket, Tree cricket, Grasshopper, Cicada |
| Buzz | count | wingbeat | erratic | fly-by | texture | Mosquito, Fly, Bee, Swarm |
| Frogs | count | activity | sync | pitch | response | Spring peeper, Green tree frog, American toad, Bullfrog, Chorus frog, Green frog, European tree frog, Common toad, Pond |
| Traffic | density | speed | mix | wet | lanes | Urban street, Ring road, Country road |
| Train | rate | speed | length | brakes | enclosure | Train, Tram, Metro |
| Aircraft | rate | altitude | speed | thrust | air | Jet, Propeller, Helicopter |
| Footsteps | people | pace | weight | irregular | roll | Dirt, Gravel, Wood, Grass, Snow, Puddles, Pavement, Sand, Wet pavement |
| Motor | rpm | load | cylinders | exhaust | rough | Generator, Idling car, Marine diesel, Two-stroke |
| Machinery | speed | load | poly | impact | rattle | Factory, Workshop, Pump, Clockwork, Press |
| Fan | speed | blades | turbul | duct | width | Fan, Air conditioner, Duct, Extractor |
| Electric | intensity | harmonics | buzz | unstable | crackle | Mains 50 Hz, Mains 60 Hz, Arcing, Transformer |
| Scenes | life | bed | events | wind | drift | Urban, Countryside, Summer night, Storm, Rainy city, Seaside, Forest |

Thunder has no variants.

Each section names the chapter of the book and the patches the engine
follows. A knob described as "the patch's value at the middle" plays the
patch as Farnell saved it with that knob at its default.

## Fluids

### Rain

Drops of real sizes, falling at their real speeds, onto a surface that
answers in its own way. The first version was Farnell's (ch. 38); this one
is built from the physics of rain and measured against field recordings.
Heavier rain has more drops and bigger ones.

- **Leaves**: each drop hits a leaf of its own, short and high. Water
  gathers above and falls again as fewer, bigger, duller drops.
- **Glass**: rain on a window, from inside. Each near drop knocks on the
  pane, which rings for a moment around 1 kHz, as in recordings of real
  windows; where the drop lands decides which of the pane's tones it wakes,
  so no two knocks are the same. The rain outside comes dull through the
  glass.
- **Metal roof**: a sharp tick where the drop lands, and the sheet ringing
  after it for a tenth of a second and more: the roof drums.
- **Asphalt**: a hard tick and a splash, then the splash's own droplets a
  moment later.
- **Puddles**: rain on water. Small drops trap a tiny bubble, a high
  whistle; big ones now and then trap a big bubble, whose pitch rises as it
  dies away: a "plink".
- **Tent**: from inside, the cloth gives: each drop is a dull pat, and heavy
  rain a drumming.

Rain is heard at three distances: near drops one by one, a denser and
quieter ring of drops further off, and a wash of everything beyond.

- **intensity**: how hard it rains, from a drizzle to a downpour.
- **drop**: drop size. Bigger drops land louder and duller.
- **wash**: the level of the wash, from nothing to a steady hiss behind the
  drops.
- **patter**: how many drops fall in the ring further off.
- **wind**: slow gusts that swell the drops and the wash together.

### Water

Built on van den Doel's model of a bubble ("Physically based models for
liquid sounds", 2005): a short tone, higher and briefer the smaller the
bubble, whose pitch climbs as it rises. Field recordings set the numbers.

- **Stream**: a brook. Bubbles come in gushes from several places, some
  with a small splash, over the rush of the water further off.
- **Pour**: water into a vessel. The jet and its bubbles sound through the
  air left above the water, so the tone climbs as it fills. It starts as a
  thin trickle and gathers its bubbles over a second. The jet breaks
  in a steady, uneven spray. Then a few drips, a pause, and the next vessel
  somewhere else.
- **Boiling**: a pan from a simmer to a rolling boil. Small bubbles
  simmer in the pan, which rings a little with them, and big ones burst in
  groups.
- **Drip**: drops from a few fixed points, each at its own pace. Most drops
  end in a "plink".

The knobs:

- **flow**: Stream, how much water; Pour, how fast it pours, so how long a
  vessel takes; Boiling, the heat; Drip, how many points drip and how fast.
- **size**: the size of the bubbles, bigger is deeper. In Pour, the size of
  the vessel.
- **rise**: how much the pitch of each bubble climbs.
- **splash**: the splashes, the spray and the rush against the bubbles.
- **width**: how far apart the sources are placed.

### Surf

Built from recordings of shores, read one wave at a time. A breaking wave is
millions of bubbles, too many to hear one: a dense noise in the shape of a
hill. A wave is a sequence: a low swell as the face rises, the crash, whose
breaking point runs along the beach, the fizz of the foam, then the water
going back. Under it all lies the far sea, which rises and falls with the
waves; sets of bigger waves come and go.

- **swell**: wave size: louder, longer and brighter.
- **period**: 3 to 18 s between waves, about 7 s at the middle.
- **break**: from a slow spilling wave to a plunging one that thumps.
- **foam**: how long and dense the fizz is.
- **undertow**: how long and loud the backwash is.

- **Sand**: the water draws back as a falling hiss over a thin crackle.
- **Pebbles**: a short, sharp crash, a breath, then a second, longer and
  quieter sound: the stones dragged down the beach, a dense, low clatter.
- **Rocks**: the wave climbs the rock and falls back in spray. The water
  runs off for a long time, with gurgles and drips, so it hardly ever stops.

On Sand and Pebbles there can be seconds of only the far sea between waves.
That is correct.

## Air and fire

### Wind

Farnell's wind patches (ch. 41), the full scene and the warm wind. Wind
has no sound of its own; it sounds where it meets things. One air speed is
made, a slow ten-second swell with gusts on top that grow with it and
squalls only when it is strong, and every source sounds it in its own way:
a rough band of noise for buildings, doorways that howl only within a
window of speeds, wires that whistle with a pitch following the speed, and
leaves whose rustle passes only when the wind is up. A gust travels: it
comes in on one side, passes and leaves on the other, in about five
seconds in a breeze and little more than one in a storm. The tone of the
wires is in proportion to the speed, as a real wire's is.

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
patches (ch. 41), under the same wind as Wind. Noise passes the leaves
only where it rises above a threshold that the wind lowers, so a breeze
lets through a few dry ticks and a gust a dense hiss. The leaves follow
the wind's swell slowly and its gusts at once. The
patch's leaves are one voice; a tree is four clumps of it across the
field, and a gust reaches them one after another.

- **wind**: the speed, the patch's value at the middle.
- **density**: how readily the noise gets through, sparse ticks to a full
  rustle.
- **leaf**: small and high to big and low.
- **swell**: how slowly the wind rises and falls: the patch's 10 s at
  the middle, 30 s to 3 s.
- **gusts**: sudden rises and drops on top of the swell: none at zero, the
  patch's at the middle, a blustery wind at the top.

Leaves is the wind patch's tree leaves; Grass the warm wind's finer, higher
leaves; Pines needles, which do not flutter but hum: a sough whose pitch
climbs as the wind rises.

### Fire

Farnell's fire (ch. 34), the full fire patch. A fire is a volume, not a
point: several generators side by side, each one noise feeding three parts
that rise and fall together because they come from the same noise.
Crackles are short bursts of bandpassed noise whose length and pitch come
from one random number, so the longer ones are higher; hissing is gas
escaping, long near silences and sudden loud bursts; lapping is the
flames' low flutter around 30 Hz. The patch runs four generators, each
through its own band. Its crackles are all equally strong; here most are
small ticks and a few are loud cracks.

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
patch plays it: the strike itself, a volley of noise bursts that grow lower,
quieter and longer as it runs; the rumble, noise sampled at a wandering rate
into a rolling roar that darkens over several seconds; a deep swell that
rises a second later and falls over nine; a rattling afterimage; the whole
receding along the bolt, duller as it goes; then echoes off the land for up
to 6 s, each from its own side. The tail is shorter and quieter than the
patch's, whose rumble outgrows its strike, as recorded thunder does not do.
One strike in three hits much harder than the others. The first strike after
a reset comes within a second or two, and it is a strong one.

- **rate**: from a strike every 45 s on average to one every 2 s; the gaps
  scatter.
- **power**: a denser, brighter rumble.
- **rumble**: stretches the whole strike, from 0.3 to 1.3 times its length.
- **crack**: the level of the strike's volley, the patch's at the middle.
- **echo**: how much the land answers; 0 switches the echoes off.

Thunder is mostly bass: it is thin on small speakers.

## Animals

### Birds

Every note is sung by Farnell's model of a bird's voice box (ch. 51, the
bird patches): two pulse oscillators for the bronchi through a ring
modulator into the syrinx, two resonances for the trachea, a beak. Farnell
says the hard part is not the voice but the control data, and proposes
breakpoint lists; that is what a species is: its notes as pitch and
loudness envelopes, its phrases, how it strings them into bouts and how
long it rests. The house sparrow, the two owls and the gull come from the
models in Bill Schottstaedt's `animals.scm` (the Snd package), taken from
sonograms and converted by `tools/locus/gen_birds.py`. The
blackbird's phrases are traced from a public domain recording ("Turdus
merula 2.ogg" on Wikimedia Commons), and its motifs also swap endings; the
robin is written to the registers, lengths and rates measured on a
recording (`tools/locus/write_songs.py`). The cuckoo, collared dove and
scops owl are written from descriptions of their songs, the tawny owl after
recordings (`tools/locus/birds_eu.json`). The crow has a voice of its own, after
recordings: a caw is half tone and half rasp, a rattle of uneven pulses in
a tract that rings near 1.6 and 6 kHz.

- **count**: one bird up to twelve (six in Eco, twenty-four in High), of
  which only the species' usual share sings at once (so the middle is two
  cuckoos, not seven).
- **activity**: long rests and short bouts up to nearly constant song.
- **diversity**: for one species, how many of its phrases each bird uses;
  for Mix, how many species take part, garden birds first.
- **size**: how much the birds differ: bigger ones lower and slower.
- **response**: how often another bird answers a song, a moment later.

### Insects

Farnell's insects (ch. 50 and the insect collection that comes with the
book), one patch per animal, but for the field cricket:

- **Field cricket**: *Gryllus campestris*, from published measurements of
  its song and not from the book: two to four chirps a second, each of four
  syllables, about thirty a second, at 4.7 kHz.
- **Tree cricket**: the collection's Japanese cricket, a 3 kHz tone
  warbling quickly in soft pulses, switching on and off at random.
- **Grasshopper**: a meadow grasshopper, after a recording of one. A phrase
  of some fourteen strokes of the legs on the wings, which grows and stops
  dead, then a silence of a few seconds. **pulse** sets how many strokes.
- **Cicada**: the book's cicada, two high bands of noise, ring modulated
  and pulsed, its call changing every few seconds between a fast rattle, a
  slower pulse and a long drone.

Ours is the population: each animal's call cycle is coupled to the others',
each rests now and then, each has its own small spread of rate and pitch
and its own place.

- **count**: one animal to twelve (six in Eco, twenty-four in High).
- **temp**: 10 to 40 °C. Insects call faster when warm (Dolbear's law): a
  quarter of the patch's rate at 10 °C, the patch's at 25 °C, nearly
  twice at 40 °C, and the pitch rises a little with it.
- **sync**: from every animal on its own clock to the whole field calling
  as one. The call phases are coupled through their mean (Kuramoto), so
  synchrony grows by itself past a threshold rather than being imposed:
  below the middle each keeps its own time, near two thirds they lock.
- **pitch**: the carriers and bands, 0.7 to 1.4 times.
- **pulse**: soft rounded pulses to sharp clicks; in the field cricket, two
  to six syllables a chirp.

### Buzz

Farnell's flying insects (ch. 50 and the insect collection):

- **Fly**: the book's housefly, two wings, each a bent triangle wave with
  a sharp upstroke and a wobbling downstroke, both on one wandering beat
  (the book: modulating each wing separately sounds completely wrong).
- **Mosquito**: the collection's mosquito, two thin pulse trains at about
  600 Hz through a high band, one a little off the other.
- **Bee**: the same two wings lower, about 235 Hz, and heard mostly in that
  beat and the next few partials, as in recordings.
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

The first five are North American: their calls come from `animals.scm` (see
Birds), built from recordings. The European three, the green frog of the
cra-cra, the tree frog and the common toad, are written for locus after an
analysis of recordings, as animals.scm has none. They have a voice of their
own: a steady tone in two bands, a low one and a high one, shaken by quick
uneven pulses and ringing on between them. The green frog opens each croak
with a hard "k", and sometimes gives the "k" alone, a few in a row; the tree
frog's raps start with a lighter one. The North American ones are voiced by
the frog of Farnell's insect collection: a sharp pulse at the call's pitch
through three resonant formants, the vocal sac, which stay put while the
pulse rate moves, so the harmonics sweep through them as in Farnell's croak.
Each frog calls in bouts, rests, and sits at its own place in the pond.

- **count**: one frog to sixteen (eight in Eco, thirty-two in High).
- **activity**: rests, bout length and call rate.
- **sync**: the middle is every frog for itself; above it they fall into
  step and call together, the same phrase, below it they push apart and take
  turns, as real choruses of peepers and tree frogs do.
- **pitch**: 0.7 to 1.4 times.
- **response**: a call wakes a resting frog of the same kind, which joins in.

Pond is a European pond: green frogs, tree frogs and a few toads.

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
as if let through by lights. Scenes also sends an emergency vehicle down
the street now and then (see Scenes).

- **density**: how many go by.
- **speed**: how fast, live on the vehicles already passing.
- **mix**: cars only up to many trucks and motorbikes.
- **wet**: dry road to spray and swish.
- **lanes**: one lane to four, nearer and further.

### Train

The book has no train; Train is built from its patches. The clickety-clack
is the clock tick of ch. 43, tuned as a rail joint with a low thump for the
wheel: the joints lie by the track and every axle of every car strikes them
in turn, so the rhythm comes from the speed and the layout of the bogies.
The rolling is the rolling can of the book's rolling practical, uneven
ground and a regular roll at the wheel's turn, tuned to wheel and rail, over
the broad roar of steel on steel that recordings of trains mostly are; it is
heard along the whole train, so the Doppler shift is heard at its ends and
not in the middle. The traction is the electric motor of ch. 44 under every
car of a tram or a metro and in the train's locomotive, which as often as
not is a diesel instead, the car engine of ch. 45 as eight slow cylinders.
Not from a patch, kept because a knob or a variant needs it: the brake
squeal, the tram's bell, and the enclosure.

- **rate**: how often a train comes.
- **speed**: how fast.
- **length**: a few cars to a long train.
- **brakes**: how often and how hard a train slows as it passes.
- **enclosure**: open air to a cutting, a station, a tunnel, with the gust
  of air pushed ahead of a metro.

### Aircraft

Farnell's jet engine (ch. 47) and helicopter (ch. 48), flown across the sky.
The jet is a burning roar of filtered, clipped noise and a turbine whine of
five tones; the helicopter is a piston engine, the main rotor's blade slap,
the tail rotor and the gearbox, and under them, after recordings, the roar
of the air, which never stops and which each blade heaves up. The book has
no propeller plane: it is built from the helicopter's own parts, its piston
engine at a flat four's firing rate and its rotor timed at the propeller's
blades, with less slap and more edge noise. Each is loud in its own
direction: a jet's whine comes ahead of it and its roar behind; a rotor
slaps when it heads for you and whooshes as it goes, with the rotor dipping
and the engine peaking overhead, as the book reports from recordings. The
ground reflection sweeps a comb as it nears, the book's "phasing on
approach".

- **rate**: how often one comes.
- **altitude**: low over the roofs to high and far.
- **speed**, **thrust**: how fast and how hard it works.
- **air**: how much the air dulls the distant sound and makes it wax and
  wane.

### Footsteps

Farnell's walker (ch. 49). The patch separates the walker from the ground,
and so does this: a stride cycle sets each foot's contact, overlapping when
walking and with a flight between them when running; each contact is the
book's ground force, heel, the outer edge of the foot and ball; and the
surface turns that force into sound. Dirt is a thud over a crackle, Gravel's
crunch is filtered noise, Wood a few narrow board resonances, Grass a soft
thud and a high swish, Snow a packing crunch. Puddles is not in the patch:
after recordings of people in puddles, each step is a small splash: a slap
on the surface, then the water pushed aside and closing in, a crowd of small
bubbles, too many to hear one, under a thin hiss. A little water is drawn up
as the foot lifts. Spray that falls back in a fine patter comes now and then
at a stroll, with almost every step at a run. Pavement is not in the patch
either: hard soles on stone, where the shoe is the sound, modelled on
recordings of shoes on concrete. Each contact is a few milliseconds of
ringing low in the spectrum, a tock with no hiss after it, and a tenth of a
second later the front of the sole lands. A flat sole rolls onto the heel in
two or three small contacts and then slaps down whole, softer; a heel lands
in one sharp clack and the front follows in tiny ticks. Half the walkers
wear rubber soles (a dull pat), most of the rest leather (a darker tock),
about one in eight heels. Wet pavement is the same shoes on a street after
rain, after recordings: the heel smacks a thin film of water, and the sole
lets go of it in a faint sticky patter; about one step in ten lands in a
puddle. Sand is the patch's snow made darker and softer, a muffled crunch.
Added: several walkers crossing the field. Each comes up from too far to be
heard, passes, and dies away again, duller as the distance grows.

- **people**: one walker to three (one in Eco, six in High).
- **pace**: a slow stroll (about 1.2 steps a second) to a run, the weight
  moving from heel to ball; 1.5 steps a second at the centre. Each person
  walks up to 12% slower or faster than that.
- **weight**: light to heavy.
- **irregular**: an even gait to strides and steps that change from one to
  the next.
- **roll**: how much the outer edge of the foot sounds between heel and
  ball, the patch's value at the middle. In Puddles, a second rush of water
  as the sole rolls on; on Wet pavement, how much the film sticks.

### Motor

Farnell's car engine (ch. 45, the advanced engine patch), block for block:
four cylinders firing in turn, each a little different as the fuel supply
jitters; knocks and clanks from the transmission on every turn; the whole
engine shaking; all through an exhaust pipe that is stretched and squeezed
once a cycle. A change in revs glides over a quarter of a second, the
engine's inertia. The variants are the patch's own controls set differently:
a generator held near a steady speed, two cylinders and a short muffler; the
idling car, the patch as saved; a marine diesel, slow, with a long, live
pipe and heavy knocks; a two-stroke, one cylinder firing twice a cycle into
a short ringing chamber. Each firing also tears a little noise out of the
exhaust, no two as strong, most of all in the two-stroke. The event jack
fires at each engine cycle.

- **rpm**: the revs.
- **load**: sharper firing and harder knocks.
- **cylinders**: how many of the patch's four fire, one to four, the
  variant's own count at the middle.
- **exhaust**: how much the pipe is stretched and how long it rings, from
  muffled to open.
- **rough**: a sweet engine to a sick one, the fuel supply jittering.

### Machinery

Farnell's clock (ch. 43), and four machine rooms around his motor (ch. 44).

- **Clockwork** is the book's clock: the escapement's high double click at
  every step, two kinds of tick taking turns on every other step, the hand
  once in eight, all ringing a small case. **poly** fills a shop with
  clocks, each its own rate, pitch and case.
- **Factory**, **Workshop**, **Pump**, **Press** have no patch of their own.
  Each is a room of machines over the book's electric motor, and each
  machine is made of what it is heard as: blows that are mostly noise, a
  burst in four broad bands, often struck twice, with a little short ringing
  of plates bolted to a frame (only the hammered piece rings out), heavy
  thuds, compressed air let out, the whine of a hydraulic pump or a grinder.
  Factory is two stamping presses on their own cycles, a conveyor's rollers,
  air from the tooling and parts dropped in a steel bin; Workshop a hammer
  on steel in bursts of strokes, a grinder that bites and lets go, a drill
  press; Pump piston pumps, each stroke a thud, the valve knocking and water
  gurgling, with a relief valve and knocking pipes; Press a hydraulic press
  whose pump whines up as the ram loads, then the ram lands with a crash and
  the air goes out. Under the machines is the room's own roar, loudest in
  the factory.

The knobs act on the clocks, or on the machines:

- **speed**: Clockwork, the tick rate; the others, the motor and every
  machine's pace, half to twice.
- **load**: Clockwork, the size of the case, smaller and higher as it
  turns up; the others, the motor's brushes and hum, how hard the blows
  land, how far a grinder sinks as it bites.
- **poly**: one clock or machine to several.
- **impact**: Clockwork, how long every strike rings, from twice the
  patch's to half; the others, struck soft and dull to hard and bright,
  ringing half as long to twice.
- **rattle**: Clockwork, how much of each tick's burst of clicks sounds:
  one click at zero, the patch's pattern at the middle, more clicks
  filling in toward the top; the others, loose parts striking again after
  a blow, and the conveyor's rattle.

### Fan

Farnell's ventilation system (ch. 46): a pulse at each blade's passing over
noise it modulates, a motor turning faster than the fan, all through a pipe
of two delays feeding each other. Beside the pipe is the breath of the air
it moves, after recordings. The fan winds up and down slowly when **speed**
moves, as the patch's does. The variants are the patch's controls set
differently: the Fan is the patch as saved, two blades; the Air conditioner
a steady rush of air from a box, with a compressor's mains hum under it and
only a trace of its three slow blades, after recordings; the Duct a fan far
up a long duct, the pipe live; the Extractor small and fast behind a grille,
in a short housing. Fan sends no events.

- **speed**: the rotor.
- **blades**: how many, a few either side of the variant's own count.
- **turbul**: how loud the air's noise and its breath are.
- **duct**: how much the pipe rings, from open air to a resonant pipe.
- **width**: the beat of the blades, from a soft whirr to sharp narrow
  pulses.

### Electric

Farnell's hum and sparks (ch. 39). Mains 50 Hz and Mains 60 Hz are his
transformer with bad insulation: a buzzing hum at twice the mains whose tone
walks slowly round, flickering in level but never silent; sparks, a short
tear of noise over a chirp in each half cycle, no two alike, let through in
random bursts while the hum is strong; snaps when the hum swells too far;
all through a short ringing comb. Arcing is the sparks alone; Transformer
the hum alone, at 50 Hz.

- **intensity**: how often the sparks break through.
- **harmonics**: how much the comb rings, the patch's at the middle.
- **buzz**: how hard the hum flickers.
- **unstable**: how fast the hum's tone walks round, steady at zero.
- **crackle**: the level of the snaps.

## Scenes

### Scenes

A whole place in one instance, made of the other engines as layers, each a
full engine of its own at its own variant and settings, mixed at the
scene's levels, each at its own distance: a layer can be put further off
as a whole, quieter, darker and narrower, as the frogs and the owl are on a
summer night. Two things no engine has are added where a scene needs
them: an emergency vehicle going by and a woodpecker. The emergency vehicle
is one of Traffic's cars, engine and tyres, under a two-tone siren, faster
than the traffic: it starts some 450 m off, muffled by the air and heard
mostly through the echo of the street, the facades and a short reverberant
tail, and comes out of it as it nears, then drops in pitch as it passes.

| Scene | Layers |
| --- | --- |
| Urban | street traffic, people walking past on the pavement, sparrows, now and then an emergency vehicle with its siren and a jet high over |
| Countryside | wind in the grass and in the open, cicadas, a few crickets, a bee passing now and then, a blackbird |
| Summer night | in the country: a campfire close by, crickets some way off and tree crickets further still, a pond of frogs and a tawny owl well off, a warm breeze |
| Storm | rain on leaves, gusting wind through the trees, thunder; the storm comes, passes overhead and goes, over minutes |
| Rainy city | rain on the road, wet traffic, steps on the wet pavement and now and then in a puddle, gutters dripping |
| Seaside | waves on sand, gulls, the wind off the sea, now and then someone walking on the sand well down the beach |
| Forest | leaves, a mix of birds, a stream, a woodpecker drumming now and then |

The knobs move the layers by what they are to the place, not engine by
engine:

- **life**: how busy the place's main sounds are: the traffic and the
  walkers, the cicadas and the blackbird, the fire, the crickets and the
  frogs, the rain of the storm, the waves, the birds of the forest.
- **bed**: the level of the background layers: the sparrows, the far
  crickets, the rain and the gutters of the city, the stream.
- **events**: how often the rare things come: the siren and the jet, the
  bee, the owl, the gulls, the walkers on the beach, the thunder, the
  woodpecker.
- **wind**: how strong the wind and the leaves are.
- **drift**: how far each layer's level wanders over half a minute or so,
  steady at zero; in Storm also how quickly the storm passes, from about
  ten minutes to two.

**event** passes on the events of every layer but the background ones.

A scene costs about the sum of its engines, 2 to 3% of a core.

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
  Commons, traced by `tools/panels/trace_plate.py`.
