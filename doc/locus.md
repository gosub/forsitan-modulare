# locus

![locus](../img/locus.png)

**locus makes the sounds of places and things: rain, sea, birds, traffic, machines. It has nineteen engines and seven complete scenes. It calculates all sounds and puts each sound at its position in the stereo field.**

*locus* is Latin for "place", as in *genius loci*, the spirit of a place.

The module does not play samples or loops. It does not repeat itself. One
module is one layer of a place: rain on a metal roof, a stream, a fire, a
blackbird, a street, a train, a fan.

To make a complete place, use more than one module in the patch. The modules
do not control each other. Thus a fire can burn in the rain. As an
alternative, use the Scenes engine. It has seven places that are complete.

Most engines are ports of the Pure Data patches that Andy Farnell wrote for
*Designing Sound* (MIT Press, 2010). In this manual, "the book" is that book
and "the patch" is a patch from it. The module contains none of the code of
the patches. Where the book has no patch for a sound, the section of the
engine tells you the source.

The sounds are plausible, but they are not exact. Some are a little strange.
This is intended.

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

| Control | Function |
| --- | --- |
| **engine** (top left) | Selects one of twenty engines, in five families. The display shows the engine and the variant. When you change the engine, the old sound fades out and the new sound fades in, in approximately 50 ms. |
| **VARIANT** (below engine) | Selects the variant: a surface, a place, a species or a machine. The range of the knob has one part for each variant. The name of the knob is the name of the variant. |
| **AMOUNT** (large knob, top center) | Sets the primary quantity of the engine, for example the intensity of the rain or the number of birds. The yellow name below the knob changes with the engine. |
| **P1-P4** | The four controls of the engine, at the top right and in the bottom row. The names below the knobs and the tooltips change with the engine. |
| trimpot and jack below each knob | Add a CV to the knob. With the trimpot fully clockwise, 10 V moves the knob through its full range. |
| **level** | Sets the output level. The default is 0 dB. The maximum is +6 dB. |
| **event** | Sends a 1 ms trigger for each event: a near raindrop, a crackle, a song, a wave, a footstep, a vehicle at its nearest point, a blow of a machine, an engine cycle. Wind and Fan send no triggers. |
| **L**, **R** | The stereo output. The level is approximately 0.5 V RMS at the default positions, and the peaks stay below 10 V. Sounds with few, high peaks (footsteps, a country road) have a lower level, down to 0.1 V. If you connect only L, it gives the sum of the two channels. |

In the module browser, the display and the names show the Rain engine.

## Context menu

- **Engine**: selects the engine. The engines are in families.
- **Variant**: selects the variant and moves the VARIANT knob to it.
- **Seed**:
  - **Random at every load**: the performance is different each time you open
    the patch.
  - **Fixed**: the performance is the same each time you open the patch.
  - **New seed now**: starts a different performance.
- **Quality**: sets how many sounds an engine can play at the same time
  (crackles, drops, birds, persons, bubbles). Normal is sufficient for most
  patches. Eco gives half of this number, and High gives two times this
  number.
- **Stereo width**: 0 to 100%.

## Engines

Each engine has AMOUNT and VARIANT. The table gives the function of the
knobs. The variants are in the order of the VARIANT knob.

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

In the sections that follow, "the value of the patch" is the value that the
patch of the book has when you open it.

## Fluids



### Rain

Drops of different sizes fall on a surface. Each drop falls at its real
speed. Heavy rain has more drops and larger drops. The engine uses the
physics of rain, and recordings of rain were the reference.

- **Leaves**: each drop hits a different leaf. The sound is short and high.
  Water also collects on the leaves and falls again as large, dull drops.
- **Glass**: rain on a window, heard from the inside. Each near drop knocks
  on the glass, and the glass rings near 1 kHz. No two knocks are the same.
  The rain outside is dull.
- **Metal roof**: each drop makes a sharp tick. Then the metal rings for 0.1 s
  or more.
- **Asphalt**: each drop makes a hard tick and a splash. Small drops from the
  splash follow.
- **Puddles**: rain on water. Small drops make a high whistle. Some large
  drops make a "plink" that goes up in pitch.
- **Tent**: rain on cloth, heard from the inside. Each drop is a dull pat.

You hear the rain at three distances: near drops, farther drops, and the
sound of all the rain behind them (the wash).

- **intensity**: from light rain to very heavy rain.
- **drop**: the size of the drops. Large drops are louder and duller.
- **wash**: the level of the wash. At zero, there is no wash.
- **patter**: the number of farther drops.
- **wind**: slow gusts that change the level of the drops and of the wash.

### Water

The engine makes water from bubbles. Each bubble is a short tone. A small
bubble has a high, short tone. The pitch goes up while the bubble rises. The
bubble model is from K. van den Doel, "Physically based models for liquid
sounds", 2005. Recordings gave the values.

- **Stream**: a small stream. Groups of bubbles come from different
  positions. Some have a small splash. You hear the rush of the water behind
  them.
- **Pour**: water goes into a container. The pitch goes up while the
  container fills. Then some drips fall, and there is a pause. The next
  container is at a different position.
- **Boiling**: water in a pan. Small bubbles make the pan ring. Large bubbles
  burst in groups.
- **Drip**: drops fall from some fixed points. Each point has its own rate.
  Most drops end with a "plink".

The knobs:

- **flow**: in Stream, the quantity of water. In Pour, the speed, and thus
  the time to fill a container. In Boiling, the heat. In Drip, the number of
  points and their rate.
- **size**: the size of the bubbles. Large bubbles have a low pitch. In Pour,
  the size of the container.
- **rise**: how much the pitch of each bubble goes up.
- **splash**: the level of the splashes and of the rush, compared with the
  bubbles.
- **width**: the distance between the sources in the stereo field.

### Surf

The engine makes waves on a shore. Recordings of shores were the reference.
Each wave has these parts:

1. a low swell
2. the crash, which moves along the beach
3. the fizz of the foam
4. the water that goes back (the backwash).

Behind the waves you hear the far sea. Its level changes with the waves.
Sometimes a group of larger waves comes.

- **swell**: the size of the waves. Large waves are louder, longer and
  brighter.
- **period**: the time between waves, from 3 s to 18 s. At the center, it is
  approximately 7 s.
- **break**: from a wave that breaks slowly to a wave that falls with a
  thump.
- **foam**: the length and the density of the fizz.
- **undertow**: the length and the level of the backwash.

The variants:

- **Sand**: the backwash is a hiss that goes down in pitch, with a light
  crackle.
- **Pebbles**: a short, sharp crash. After a short pause, the water pulls the
  stones down the beach, with a low, dense clatter.
- **Rocks**: the wave goes up the rock and falls back as spray. The water
  runs off for a long time, with gurgles and drips.

Note: in Sand and Pebbles, you can hear only the far sea for some seconds
between waves. This is correct.

## Air and fire



### Wind

The engine is a port of the wind patches (ch. 41). Wind has no sound of its
own. You hear it when it touches objects. The engine calculates one wind
speed, and all the objects follow it. The speed has a slow swell of 10 s,
gusts, and squalls. Squalls occur only when the wind is strong.

The objects are:

- buildings: a rough, wide noise
- doorways: a howl, only at some wind speeds
- wires: a whistle. Its pitch follows the wind speed
- leaves: a rustle, only in strong wind.

A gust moves from one side to the other side. This takes approximately 5 s in
light wind, and a little more than 1 s in a storm.

- **speed**: the wind speed. The center is the value of the patch. The
  maximum is two times this value.
- **gusts**: how much the gusts change the speed.
- **squall**: the strength of the squalls when the wind is strong.
- **whistle**: the level of the wires and the doorways. In Warm, the level of
  the high hiss.
- **obstacle**: the size of the objects. Large objects have a low pitch.

The variants:

- **Open**: buildings, doorways, wires and leaves.
- **Wires**: buildings and wires.
- **Doorways**: buildings and doorways.
- **Warm**: the warm wind of the book. A low roar, a band that opens when the
  wind becomes stronger, fine leaves and a soft, high hiss.

### Foliage

The book has no patch for foliage. This engine uses the leaves of the wind
patches (ch. 41), with the same wind as the Wind engine. Light wind gives
some dry ticks. A gust gives a dense hiss. Four groups of leaves are at
different positions, and a gust gets to them one after the other.

- **wind**: the wind speed. The center is the value of the patch.
- **density**: from a small number of ticks to a full rustle.
- **leaf**: from small, high leaves to large, low leaves.
- **swell**: how slowly the wind changes, from 30 s (minimum) to 3 s
  (maximum). At the center, it is 10 s.
- **gusts**: quick changes of the wind. At zero, there are no gusts. The
  center is the value of the patch.

The variants:

- **Leaves**: the leaves of a tree.
- **Grass**: finer, higher leaves.
- **Pines**: pine needles. They hum, and the pitch goes up when the wind
  becomes stronger.

### Fire

The engine is a port of the fire patch (ch. 34). Some small fires burn side
by side. Each small fire has three sounds:

- crackles: short bursts of noise. Most are small ticks. Some are loud
- hissing: gas that comes out, with long silences and sudden bursts
- lapping: the low movement of the flames, near 30 Hz.

The three sounds of a small fire become louder and quieter together.

- **size**: the number of small fires, from one to seven. At the center,
  there are four. A large fire is also wider.
- **crackle**, **hiss**, **roar**: the level of the crackles, of the hissing
  and of the lapping. The center is the value of the patch.
- **density**: how frequently the crackles occur.

The variants:

- **Wood**: the patch without changes.
- **Brush**: sharper crackles, two times as frequent, with half of the
  lapping.
- **Fireplace**: half of the hiss, fewer crackles and more lapping.

### Thunder

The engine is a port of the thunder patch (ch. 40). It plays a storm.
Lightning strikes occur at random, each at its own position. Two strikes can
occur at the same time. Each strike has these parts:

1. a group of noise bursts. They become lower, quieter and longer
2. the rumble, which becomes darker for some seconds
3. a deep swell, which starts 1 s later and decreases for 9 s
4. echoes from the land, for a maximum of 6 s, from different sides.

One strike in three is much stronger than the others. The first strike comes
after one or two seconds, and it is strong.

- **rate**: the average time between strikes, from 45 s to 2 s.
- **power**: makes the rumble denser and brighter.
- **rumble**: the length of the strike, from 0.3 to 1.3 times its usual
  length.
- **crack**: the level of the first group of bursts. The center is the value
  of the patch.
- **echo**: the level of the echoes. At zero, there are no echoes.

Note: most of the sound of thunder is in the low frequencies. On small
speakers it is weak.

## Animals



### Birds

The engine uses the model of the voice of a bird from the book (ch. 51). Each
species has its own notes, phrases and rests.

Sources of the songs:

- House sparrow, Long-eared owl, Barn owl, Common gull: the models in
  `animals.scm` by Bill Schottstaedt (from the Snd package).
- Blackbird: a public domain recording, "Turdus merula 2.ogg" on Wikimedia
  Commons.
- Robin: measurements of a recording.
- Cuckoo, Collared dove, Scops owl: descriptions of their songs.
- Tawny owl: recordings.
- Crow: recordings. The crow has its own voice model, because its call is
  half tone and half noise.

The knobs:

- **count**: the number of birds, from one to twelve (six in Eco, twenty-four
  in High). Only some of them sing at the same time. The number that sings
  changes with the species: for example, few cuckoos but many sparrows.
- **activity**: from long rests and short songs to almost continuous songs.
- **diversity**: for one species, the number of phrases that each bird uses.
  For Mix, the number of species. The garden birds come first.
- **size**: how different the birds are. Large birds are lower and slower.
- **response**: how frequently a different bird answers a song.

### Insects

- **Field cricket**: *Gryllus campestris*, from published measurements. It
  makes two to four chirps each second. Each chirp has four syllables at
  4.7 kHz.
- **Tree cricket**: a 3 kHz tone in soft, quick pulses. It starts and stops
  at random.
- **Grasshopper**: a meadow grasshopper, from a recording. A phrase has
  approximately fourteen strokes. It becomes louder and stops suddenly. Then
  there is a silence of some seconds.
- **Cicada**: two high bands of noise with pulses. Every few seconds the call
  changes: a fast rattle, a slower pulse or a long drone.

The tree cricket and the cicada are ports from the book (ch. 50) and its
insect collection. Each animal has its own position, pitch and rate, and it
rests sometimes.

- **count**: the number of animals, from one to twelve (six in Eco,
  twenty-four in High).
- **temp**: the temperature, from 10 °C to 40 °C. Warm insects call faster
  and a little higher. At 25 °C, the rate is the usual rate. At 10 °C, it is
  one quarter of this rate. At 40 °C, it is almost two times this rate.
- **sync**: how much the animals call together. Below the center, each animal
  keeps its own time. Near two thirds of the range, they start to call
  together.
- **pitch**: from 0.7 to 1.4 times the usual pitch.
- **pulse**: from soft pulses to sharp clicks. In Field cricket, two to six
  syllables in a chirp. In Grasshopper, the number of strokes.

### Buzz

Flying insects, from the book (ch. 50) and its insect collection.

- **Mosquito**: two thin tones near 600 Hz, a little out of tune.
- **Fly**: two wings with an irregular beat.
- **Bee**: as the fly, but lower, near 235 Hz.
- **Swarm**: many bees that move together as a cloud.

The insects fly around a point, land, stop, and fly again. Sometimes one
flies near your head, and its pitch goes down when it passes.

- **count**: the number of insects.
- **wingbeat**: the pitch, from 0.6 to 1.65 times the usual pitch.
- **erratic**: how irregular the beat and the flight are.
- **fly-by**: how frequently an insect passes near you, and how near.
- **texture**: for the fly, from smooth to rough. For the mosquito and the
  bee, from a thin buzz to a fuller sound.

### Frogs

Five frogs are North American. Their calls are from `animals.scm` (refer to
Birds), and their voice is the frog of the insect collection of the book.
Three frogs are European: Green frog, European tree frog and Common toad.
They have their own voice model, and recordings were the reference.

The green frog starts each croak with a hard "k". Sometimes it makes only the
"k", some times in a row. The tree frog starts each note with a softer "k".
Each frog has its own position. It calls for some time, and then it rests.

- **count**: the number of frogs, from one to sixteen (eight in Eco,
  thirty-two in High).
- **activity**: the length of the rests and of the calls, and the rate of the
  calls.
- **sync**: at the center, each frog calls independently. Above the center,
  the frogs call together, with the same phrase. Below the center, they call
  one after the other.
- **pitch**: from 0.7 to 1.4 times the usual pitch.
- **response**: how frequently a call makes a frog of the same species start
  to call.

The **Pond** variant has green frogs, tree frogs and some toads.

## City and machines

In Traffic, Train and Aircraft, the sources move. When a source passes, its
pitch goes down (the Doppler effect). A near source is louder and brighter
than a far source.

### Traffic

Each vehicle has the car engine of the book (ch. 45) and its tyres. A truck
has six cylinders, a long exhaust and hard knocks. A motorbike has two
cylinders and a short exhaust. Cars change gear when they accelerate. Behind
the vehicles that pass, you hear the far traffic. In Urban street, the cars
come in groups, as after traffic lights.

- **density**: the number of vehicles that pass.
- **speed**: the speed of the vehicles. It also changes the vehicles that
  pass at that time.
- **mix**: from only cars to many trucks and motorbikes.
- **wet**: from a dry road to a wet road, where the tyres hiss.
- **lanes**: from one lane to four lanes.

### Train

The book has no train. The engine uses parts of its patches: the clock
(ch. 43) for the rail joints, the rolling can for the wheels, and the electric
motor (ch. 44) or the car engine (ch. 45) for the locomotive. Each axle hits
each rail joint. Thus the rhythm follows the speed and the position of the
axles. You hear the wheels along the full length of the train. The brakes,
the bell of the tram and the enclosure are not from the book.

- **rate**: how frequently a train comes.
- **speed**: the speed of the train.
- **length**: from some cars to a long train.
- **brakes**: how frequently and how much a train brakes when it passes.
- **enclosure**: from open air to a cutting, a station and a tunnel. In
  Metro, a push of air comes before the train.

### Aircraft

- **Jet** (ch. 47): a roar of burning gas, and the whine of a turbine. You
  hear the whine first. The roar follows.
- **Helicopter** (ch. 48): an engine, the main rotor, the tail rotor and the
  gearbox. Below them is a roar of air that does not stop. The rotor slaps
  when the helicopter comes to you, and it is softer when the helicopter goes
  away.
- **Propeller**: the book has no propeller aircraft. The engine makes it from
  the parts of the helicopter.

The knobs:

- **rate**: how frequently an aircraft comes.
- **altitude**: from low above the roofs to high and far.
- **speed**: the speed of the aircraft.
- **thrust**: how hard the engine works.
- **air**: how much the air makes the far sound duller and less regular.

### Footsteps

The engine is a port of the walker of the book (ch. 49). Each step has the
force of the heel, of the side of the foot and of the ball of the foot. The
ground changes this force into sound. When a person walks, the two feet
touch the ground at the same time for a moment. When a person runs, they do
not.

Grounds from the patch:

- **Dirt**: a thud and a crackle.
- **Gravel**: a crunch.
- **Wood**: the resonance of boards.
- **Grass**: a soft thud and a high swish.
- **Snow**: a dense crunch.

Grounds that are not in the patch:

- **Puddles**: each step is a small splash with many small bubbles. A fast
  walker also makes spray.
- **Pavement**: hard soles on stone. You hear the heel, and 0.1 s later the
  front of the sole. Half of the persons have rubber soles (a dull sound).
  Most of the others have leather soles. Approximately one in eight has
  heels.
- **Sand**: as Snow, but darker and softer.
- **Wet pavement**: as Pavement, after rain. Each step has a light, wet
  sound. Approximately one step in ten is in a puddle.

The persons walk across the stereo field. They come from far away, pass, and
go away.

- **people**: the number of persons, from one to three (one in Eco, six in
  High).
- **pace**: from a slow walk (approximately 1.2 steps each second) to a run.
  At the center, 1.5 steps each second. The pace of each person is up to 12%
  slower or faster than this.
- **weight**: from light to heavy.
- **irregular**: how different each step is from the other steps.
- **roll**: the level of the side of the foot. The center is the value of the
  patch. In Puddles, it adds a second rush of water. In Wet pavement, it
  makes the sole stick more to the water.

### Motor

The engine is a port of the car engine of the book (ch. 45). It has four
cylinders, a transmission that knocks, and an exhaust pipe. When you change
the rpm, the engine gets to the new speed in 0.25 s. The **event** output
sends a trigger at each engine cycle.

- **Generator**: two cylinders, almost constant speed, a short muffler.
- **Idling car**: the patch without changes.
- **Marine diesel**: slow, with a long pipe and hard knocks.
- **Two-stroke**: one cylinder, two firings in each cycle, a short pipe.

The knobs:

- **rpm**: the speed of the engine.
- **load**: makes the sound sharper and the knocks harder.
- **cylinders**: how many cylinders fire, from one to four. The center is the
  usual number of the variant.
- **exhaust**: from a muffled pipe to an open pipe that rings.
- **rough**: from a regular engine to an engine that runs badly.

### Machinery

- **Factory**: two presses, a conveyor, compressed air, and parts that fall
  into a steel bin.
- **Workshop**: a hammer on steel, a grinder and a drill press.
- **Pump**: piston pumps, valves, water in the pipes, and pipes that knock.
- **Clockwork**: the clock of the book (ch. 43), with its ticks and its case.
  **poly** adds more clocks, each with its own rate and pitch.
- **Press**: a hydraulic press. The pump whines up, the press lands with a
  crash, and then air goes out.

Factory, Workshop, Pump and Press are not in the book. They use the electric
motor of the book (ch. 44) and the sounds of each machine. In these rooms, you
also hear the noise of the room. It is loudest in Factory.

The functions of the knobs are different for the clocks and for the machines:

| Knob | Clockwork | The other variants |
| --- | --- | --- |
| **speed** | The rate of the ticks. | The speed of the motor and of all machines, from half to two times. |
| **load** | The size of the case. Turn clockwise for a smaller, higher case. | The level of the motor, the force of the blows, and how much the grinder slows down. |
| **poly** | The number of clocks. | The number of machines. |
| **impact** | How long each tick rings, from two times to half of the value of the patch. | From soft, dull blows to hard, bright blows that ring longer. |
| **rattle** | The number of clicks in each tick. At zero, one click. At the center, the value of the patch. | Loose parts that hit again after a blow, and the rattle of the conveyor. |

### Fan

The engine is a port of the ventilation system of the book (ch. 46): the
blades, a motor and a pipe. It also has the sound of the air that moves, from
recordings. When you turn **speed**, the fan changes its speed slowly. Fan
sends no events.

- **Fan**: the patch without changes, with two blades.
- **Air conditioner**: a constant rush of air from a box, with the electric
  hum of a compressor below it.
- **Duct**: a fan far away in a long duct.
- **Extractor**: a small, fast fan behind a grille.

The knobs:

- **speed**: the speed of the fan.
- **blades**: the number of blades. The center is the usual number of the
  variant.
- **turbul**: the level of the noise of the air.
- **duct**: how much the pipe rings.
- **width**: from a soft whirr to short, sharp pulses.

### Electric

The engine is a port of the hum and sparks of the book (ch. 39).

- **Mains 50 Hz**, **Mains 60 Hz**: a transformer with bad insulation. The hum
  does not stop, and its tone changes slowly. There are bursts of sparks.
  When the hum becomes too strong, there is a snap.
- **Arcing**: only the sparks.
- **Transformer**: only the hum, at 50 Hz.

The knobs:

- **intensity**: how frequently the sparks occur.
- **harmonics**: how much the hum rings. The center is the value of the
  patch.
- **buzz**: how much the level of the hum changes.
- **unstable**: how fast the tone of the hum changes. At zero, it does not
  change.
- **crackle**: the level of the snaps.

## Scenes



### Scenes

Each scene is a complete place. It uses the other engines as layers, each
with its own settings, level and distance. Two sounds are only in the scenes:

- an emergency vehicle with a siren, in Urban. It starts 450 m away, and
  first you hear mostly its echo. It becomes clear when it comes near. Its
  pitch goes down when it passes
- a woodpecker, in Forest.

| Scene | Layers |
| --- | --- |
| Urban | Traffic, persons on the pavement, sparrows. Sometimes an emergency vehicle, or a jet high above. |
| Countryside | Wind in the grass, cicadas, some crickets, a blackbird. Sometimes a bee. |
| Summer night | A campfire near you. Farther away: crickets, a pond with frogs, a tawny owl. A light, warm wind. |
| Storm | Rain on leaves, wind in the trees, thunder. The storm comes, passes above you and goes away, in some minutes. |
| Rainy city | Rain on the road, wet traffic, drips from a gutter. Persons walk on the wet pavement, and sometimes through a puddle. |
| Seaside | Waves on sand, gulls, wind. Sometimes a person walks on the sand, far away. |
| Forest | Leaves, many birds, a stream. Sometimes a woodpecker. |

Each knob changes a group of layers:

- **life**: how active the primary sounds are: the traffic and the persons,
  the cicadas and the blackbird, the fire, the crickets and the frogs, the
  rain of the storm, the waves, the birds of the forest.
- **bed**: the level of the background: the sparrows, the far crickets, the
  rain and the gutter of the city, the stream.
- **events**: how frequently the rare sounds occur: the siren, the jet, the
  bee, the owl, the gulls, the person on the beach, the thunder, the
  woodpecker.
- **wind**: the strength of the wind and of the leaves.
- **drift**: how much the level of each layer changes, in approximately half
  a minute. At zero, it does not change. In Storm, it also sets the duration
  of the storm, from ten minutes to two minutes.

The **event** output sends the events of all the layers, but not of the
background.

A scene uses 2 to 3% of one CPU core.

## Placing

Each sound has a direction and a distance. The direction comes from the level
and from a time difference between the two channels, to a maximum of 0.66 ms.
Near sounds are louder, brighter and wider than far sounds. The background
sounds fill the stereo field.

The module has no control for the distance of the full layer, and it has no
reverb. To move a layer farther away, connect a low-pass gate and a reverb
after the module.

## Notes

- The output is 32 samples later than the controls (0.7 ms at 48 kHz).
- With a fixed seed, all the samples are the same each time you open the
  patch.
- Only the selected engine uses the CPU: from 0.2% (Fan) to 1.3% (Traffic) of
  one core at 48 kHz, with Quality at Normal and AMOUNT at 80%.
- For the design and the sources of each engine, refer to
  `doc/design/locus.md`.
- The background of the panel is "Robur III", an oak branch. It is a woodcut
  from Carolus Clusius, *Rariorum aliquot stirpium per Hispanias observatarum
  historia* (Antwerp, Plantin, 1576), p. 22. It is in the public domain. The
  scan is from the Biodiversity Heritage Library, through Wikimedia Commons.
  `tools/panels/trace_plate.py` traces it.
