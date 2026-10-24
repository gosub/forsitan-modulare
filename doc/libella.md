# libella

![libella](../img/libella.png)

**pellicula's expander: the eight voices in a stereo mix, each panned
where it was when it was hit, plus each voice's end and envelope as
polyphonic CV.**

*libella* is Latin for a little balance (the diminutive of *libra*), and
also a spirit level; the panel carries a small balance where the title
would be. Put it **directly to the right of a pellicula**: it does nothing
on its own, and every output stays at 0 V until a pellicula is on its
left.

## Pan

Every voice goes into **L** and **R** with an equal-power law: centred, it
sits at -3 dB on each side; hard left, at full level on L and nothing on R.
pellicula's own **mix** output is unchanged and still mono.

A voice's position is decided **at the hit** and held until the next one,
as pellicula holds its sample and decay. Moving the pan while a voice
rings does not sweep its tail; the next hit lands in the new place. With a
random source on **pan**, every hit lands somewhere new.

### spread

With **pan** unpatched, **spread** fans the voices across the field, as
pavo does: at 0 all eight sit in the centre, at 100% voice 1 is hard left,
voice 8 hard right and the others evenly between.

### pan

-5 V is left, +5 V right, 0 V the centre, and **spread** scales it: at
50%, +5 V puts a voice half way to the right.

A **mono** cable places every voice, each at the moment it is hit: a
random voltage here sends every hit somewhere new. A **polyphonic** cable
places voice 1 by channel 1, voice 2 by channel 2, and so on; a voice with
no channel on it (voices 3 to 8 under a two-channel cable, say) is fanned
by **spread** as if pan were unpatched. This is where libella parts from
pellicula's own poly jacks, where a mono cable drives only voice 1.

## eoc

A polyphonic trigger, one channel per voice, fired when the voice **ends**:
when its sample runs out, or when its decay has fallen below -60 dB,
whichever comes first. A voice cut by its choke group ends too; a voice
hit again while it still sounds does not end, and fires only when the new
hit is over.

From the menu, **EOC output behaviour** turns it into a **gate**: high
while the voice sounds, low once it ends.

## env

A polyphonic CV, one channel per voice: the voice's decay envelope, 10 V at
the hit and falling with pellicula's **decay**, 0 V when the voice is
silent. With decay at its maximum the envelope stays at 10 V until the
sample ends. It does not follow the voice's **level**.

## The lights

The lights on **L** and **R** show each side's level.

## Menu

- **EOC output behaviour**: **Trigger** (default), a 1 ms pulse when a
  voice ends, or **Gate**, high while it sounds.

## Timing

Rack passes an expander's message one frame late, so everything libella
puts out is one sample behind pellicula's own outputs.
