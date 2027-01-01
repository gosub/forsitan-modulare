# farrago audition

Rebuild and install before a session, then restart Rack. Then open an item:

```
make && HOME=/home/gg/dl/audio/rackhome/ make install
python3 tools/audition/audition.py farrago 1.1
python3 tools/audition/audition.py farrago --list
```

---

## 0. The bench

The text of the items is in ASD-STE100 Simplified Technical English.

farrago has twenty engines behind one set of knobs. ENGINE selects an
engine, VARIANT selects a variant of it, and P1 to P4 do what the display
shows for that engine. MIX sets dry against wet. HOLD does a different thing
in each engine. The drum break plays into the module. Some items play short
notes in its place.

There are two types of item. A plain item is a test. A **Decide -** item is
a question of taste.

This audition does not measure numbers. `./test/smoke_farrago` checks the
defaults, the menus, what the patch saves (the learned curves too), NaN,
the normalled input and the CV scaling. `./test/farrago_probe measure`
checks each engine and variant: finite, seeded, MIX at 0 is the dry signal,
the level at the defaults, and one behaviour of each engine. `cpu` prints
the cost of each engine.

```python
f = vcv.module("farrago")
out = vcv.module("Audio 2")
f["out l", "out r"] >> out["output 1", "output 2"]

ENGINES = ["Wavesets", "Reform", "Fractal", "Splinter", "Hover", "Header",
           "Bubbler", "Plane", "Self FM", "Loop hunter", "Packets",
           "Accumulate", "Arpeggiate", "Deja vu", "Imprint", "Fold",
           "Sieve", "Blur", "Waver", "Ringing"]
VARIANTS = {"Wavesets": 4, "Reform": 4, "Fractal": 4, "Splinter": 3,
            "Hover": 2, "Header": 6, "Bubbler": 5, "Plane": 4, "Self FM": 3,
            "Packets": 4, "Accumulate": 4, "Arpeggiate": 5, "Imprint": 2,
            "Fold": 4, "Sieve": 4, "Blur": 2, "Waver": 4, "Ringing": 3}

def pick(engine, variant=0, **knobs):
    """The engine by name and the variant by its place in the menu, with
    every engine knob back at noon unless given."""
    n = VARIANTS.get(engine, 1)
    f.set(engine=ENGINES.index(engine), variant=(variant + 0.5) / n,
          p1=0.5, p2=0.5, p3=0.5, p4=0.5)
    if knobs:
        f.set(**knobs)

def drums():
    d = vcv.source("drums", loop=1, play=1)
    d["left", "right"] >> f["in l", "in r"]
    return d

def notes():
    """C, E flat, G and the C above: short saw plucks, about 0.1 s each, two
    a second, then two seconds of rest so what the engine leaves behind is
    heard on its own. Into IN L only: IN R is normalled to it."""
    seq = vcv.module("SEQ3", tempo=1, run=1, steps=8,
                     cv_1_step_1=0, cv_1_step_2=0.25, cv_1_step_3=0.5833,
                     cv_1_step_4=1, cv_2_step_1=10, cv_2_step_2=10,
                     cv_2_step_3=10, cv_2_step_4=10)
    gate = vcv.module("VCA-1")
    seq["trigger"] >> gate["channel"]
    seq["cv 2"] >> gate["cv"]
    env = vcv.module("ADSR", attack=0.1, decay=0.4, sustain=0.3, release=0.3)
    gate["channel"] >> env["gate"]
    osc = vcv.module("VCO")
    seq["cv 1"] >> osc["pitch"]
    amp = vcv.module("VCA-1")
    osc["saw"] >> amp["channel"]
    env["envelope"] >> amp["cv"]
    amp["channel"] >> f["in l"]
    f["in r"].unpatch()
    return seq

d = drums()
```

---

## 1. The module

- [x] 1.1. Turn MIX to 0. You hear the break without change. Turn MIX
      slowly to the maximum. The break becomes brighter and harsher. At no
      position of MIX does the sound become hollow or phasey.
      `pick("Self FM", 0, p1=0.6); f.set(mix=0)`
- [x] 1.2. Turn ENGINE slowly through the twenty engines. At each change,
      the sound drops for a short time and the new engine fades in. You hear
      no click. Note: Hover is silent for approximately one second after
      the change. Accumulate is approximately 8 dB louder than the break,
      Arpeggiate approximately 9 dB quieter. This is correct.
- [x] 1.3. You hear a noisy tone that changes with the drums. Push and hold
      HOLD: the tone becomes steady. Release HOLD: the tone changes with the
      drums again.
      `pick("Hover", p3=0.0, p4=0.0)`
- [x] 1.4. You hear a noisy tone that changes with the drums. Push HOLD one
      time and release it: the tone becomes steady. Push HOLD again: the
      tone changes with the drums again.
      `pick("Hover", p3=0.0, p4=0.0); f.menu(holdTrigger=True)`
- [x] 1.5. In the context menu, set **FFT size** to 1024: the hits are
      sharp. Set **FFT size** to 4096: the hits are softer, each hit starts
      with a short swell. At each change, the sound drops for a short time.
      You hear no click.
      `pick("Ringing")`
- [x] 1.6. **Decide -** You hear the break wide, in the two speakers. In the
      context menu, set **Wavecycle stereo** to Linked: the break is in the
      center. Set it back to Per channel. Which one must be the default?
      `pick("Wavesets", 3)`

---

## 2. Wavecycle engines

These engines cut the sound at the points where it crosses zero going up.
Then they change the pieces between these points.

- [x] 2.1. The hits are drawn out into short buzzing tones. Turn P2 to 0:
      you hear the break without change. Turn P2 to the maximum: the buzz
      becomes longer and stronger.
      `pick("Wavesets", 0)`
- [x] 2.2. Turn P2 to the maximum: the notes become thin, bright and
      quieter. Turn P2 to 0: the notes become louder and fuller, like a
      square wave.
      ```python
      notes()
      pick("Reform", 1, p4=1.0)
      ```
- [x] 2.3. Each note has a bright, fizzy top. Turn MIX to 0: you hear plain
      saw notes. Turn MIX back to the maximum. Turn VARIANT to Harmonic: the
      notes are also brighter. Note: the difference between the two
      variants is small.
      ```python
      notes()
      pick("Fractal", 0, p2=1.0, p3=1.0, p4=1.0)
      ```
- [x] 2.4. After each note, you hear the note again and again. Each repeat
      comes sooner and is quieter, as a ball that falls on a table.
      ```python
      notes()
      pick("Splinter", 2)
      ```
- [x] 2.5. You hear a noisy buzz in the middle range. Turn P1 down: the
      buzz goes down. Turn P1 up: the buzz goes up. Note: on drums the buzz
      is not a clear note. This is correct.
      `pick("Hover")`

---

## 3. Time engines

- [x] 3.1. Turn VARIANT through the six variants. In the first two
      variants, the break is rough. These two sound almost the same. This
      is correct. In the other four variants, noise fills the gaps between
      the hits. All six are approximately as loud as the break.
      `pick("Header", 0, p2=1.0, p4=1.0)`
- [x] 3.2. You hear a cloud of short grains of each note, and of the notes
      a fifth and a ninth above. Turn P2 to the maximum: the cloud does not
      stop in the rests between the notes.
      ```python
      notes()
      pick("Bubbler", 2)
      ```
- [x] 3.3. You hear the notes, a little brighter. Turn P1 slowly to the
      maximum. Before the 3 o'clock position, the notes stay almost in tune.
      After it, the notes go out of tune and sound metallic.
      ```python
      notes()
      pick("Plane", 0)
      ```
- [x] 3.4. The notes are louder and have a hard buzz. Turn P4 down: the
      buzz becomes quieter and harsher. Turn P4 up: the buzz becomes louder
      and smoother.
      ```python
      notes()
      pick("Plane", 2, p2=0.1556, p3=0.7)  # 4 sides
      ```
- [x] 3.5. You hear the break without change. Turn P1 slowly to the
      maximum. The break becomes brighter and rougher, and the hits get a
      harsh, hissy top.
      `pick("Self FM", 0, p1=0.0)`
- [x] 3.6. You hear the break, bright and harsh. Turn P4 slowly to the
      maximum. A harsh ring fills the gaps between the hits. The loudness
      stays almost the same.
      `pick("Self FM", 1, p1=0.6)`
- [x] 3.7. After one or two seconds, a part of the break, less than one
      second long, repeats as a loop. Push the play button of the drum
      player to stop it: the loop continues. Push it again: after some
      seconds, a new loop starts. You hear no click at the joins.
      `pick("Loop hunter")`
- [x] 3.8. After each note, you hear copies of the note, one after the
      other. The pitch of each copy goes up, up to one octave, and comes a
      part of the way down. Turn VARIANT to Ramp: the pitch of the copies
      only goes up, again and again.
      ```python
      notes()
      pick("Packets", 0, p3=1.0)
      ```

---

## 4. Spectral engines

These engines cut the sound into many narrow frequency bands. Then they
change the bands.

- [x] 4.1. You hear the break with a ringing wash behind it. The wash is
      louder than the break. Push the play button of the drum player to stop
      it: the wash rings on and fades out in approximately three seconds.
      Start the drums. Stop them again, and push HOLD at once: the wash
      stops immediately.
      `pick("Accumulate", 0)`
- [x] 4.2. You hear the break with a ringing wash behind it. The wash is in
      tune: it plays notes on the semitones. Turn VARIANT to Free: the wash
      is not in tune.
      `pick("Accumulate", 1)`
- [x] 4.3. A narrow band of the break moves up from low to high,
      approximately one time each second, again and again.
      `pick("Arpeggiate", 0)`
- [x] 4.4. Approximately three times each second, a louder hit from the
      last seconds plays in place of the hit that you expect.
      `pick("Deja vu", 0, p4=1.0)`
- [x] 4.5. Push and hold HOLD for two seconds, then release it. Turn P2 to
      the maximum: the break becomes much darker and boomier. Turn P2 to 0:
      the break becomes thin and bright.
      `pick("Imprint", 0, p1=0.0)  # MORPH on curve A`
- [x] 4.6. The body of the drums sounds hollow and out of tune. The low
      thump and the cymbals do not change. Push and hold HOLD: the sound
      becomes one steady chord. Release HOLD: the drums come back.
      `pick("Fold", 0)`
- [x] 4.7. You hear only some thin whistling tones from the break. Turn P1
      up: there are more tones, and the break comes back.
      `pick("Sieve", 0, p1=0.15, p4=1.0)`
- [x] 4.8. The low part of the break stays in time. The high part moves at
      random in time: the hi-hats are loose and smeared.
      `pick("Blur", 0)`
- [x] 4.9. For approximately one second, the drums become brighter. Then
      for approximately one second, they are normal. This occurs again and
      again.
      `pick("Waver", 0, p1=0.45)`
- [x] 4.10. You hear the break without change. Open the VCA: the drums
      become brighter and then normal again, slowly, with the LFO. Close the
      VCA: the drums are normal again.
      ```python
      pick("Waver", 2, p1=0.45, p2=0.0, p4=0.2)
      vcv.modulate(f["p2"], rate=0.3, offset=True)
      f.set(p2_att=1.0)
      ```
- [x] 4.11. The color of the break changes two times each second, in a
      fixed pattern, as church bells that change their order. Push HOLD:
      for a short time the break is normal. Then the changes start again.
      `pick("Ringing", 0, p4=1.0)`
