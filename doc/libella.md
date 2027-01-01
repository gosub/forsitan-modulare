# libella

![libella](../img/libella.png)

**libella is an expander for pellicula. It gives a stereo mix of the eight
voices. Each voice gets its pan position when it is hit. Two more outputs give
the end and the envelope of each voice.**

*libella* is Latin for a small balance (from *libra*), and also for a spirit
level. The panel shows a small balance in place of the title.

Put the module **immediately to the right of a pellicula**. If there is no
pellicula on its left, all outputs stay at 0 V.

## Pan

Each voice goes to **L** and **R**. At the center, its level is -3 dB on each
side. Fully left, it has its full level on L and is silent on R. The **mix**
output of pellicula does not change.

A voice gets its position **when it is hit**, and keeps it until the next hit.
If you move the pan while a voice plays, the voice does not move. With a random
voltage on **pan**, each hit has a different position.

### spread

If **pan** is not connected, **spread** puts the voices at different positions.
At 0, all voices are at the center. At 100%, voice 1 is fully left, voice 8 is
fully right, and the other voices are at equal distances between them.

### pan

-5 V is left, 0 V is the center, and +5 V is right. **spread** sets the range:
at 50%, +5 V puts a voice halfway to the right.

- With a **mono** cable, the voltage sets the position of each voice when it is
  hit.
- With a **polyphonic** cable, channel 1 sets voice 1, channel 2 sets voice 2,
  and so on. A voice with no channel gets its position from **spread**.

Note: this is different from the inputs of pellicula, where a mono cable
controls only voice 1.

## eoc

This output has one channel for each voice. It sends a trigger when the voice
**ends**: at the end of the sample, or when its decay goes below -60 dB. If a
different voice of the same choke group stops a voice, that voice also ends.
If you hit a voice again while it plays, the trigger comes only at the end of
the last hit.

To get a **gate**, use **EOC output behaviour** in the context menu. The gate
is high while the voice plays.

## env

This output has one channel for each voice. It gives the decay envelope of the
voice: 10 V at the hit, and then down with the **decay** of pellicula. It is
0 V when the voice is silent. With decay at the maximum, it stays at 10 V until
the end of the sample. The **level** of the voice does not change it.

## The lights

The lights on **L** and **R** show the level of each side.

## Menu

- **EOC output behaviour**:
  - **Trigger** (the default): a pulse of 1 ms when a voice ends.
  - **Gate**: high while the voice plays.

## Timing

All outputs of libella are one sample later than the outputs of pellicula.
