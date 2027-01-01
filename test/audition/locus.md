# locus audition

Rebuild and install before a session, then restart Rack. Then open an item:

```
make && HOME=/home/gg/dl/audio/rackhome/ make install
python3 tools/audition/audition.py locus 1.1
python3 tools/audition/audition.py locus --list
```

---

## 0. The bench

The text of the items is in ASD-STE100 Simplified Technical English.

locus is one layer of a place: rain, water, wind, fire, insects. Each item
asks the same question: does it sound like the thing, and does it continue
to sound like it after one minute?

There are two types of item. A plain item is a test. A **Decide -** item is
a question of taste.

This audition does not measure numbers. `./test/locus_probe measure` does
these checks: each engine and variant at its defaults and at its corners is
finite, audible and in the swing of the jacks; the same seed gives the same
samples; a change of engine or variant does not click. `./test/smoke_locus`
checks the module: CV, NaN at the inputs, the mono sum, the event jack, the
CV of VARIANT, sample rates, a saved fixed seed. `./test/locus_probe wav
<dir>` writes each variant to a file.

Use headphones for all items. The position of each sound is half of the
test.

```python
l = vcv.module("locus")
out = vcv.module("Audio 2")
l["out_l", "out_r"] >> out["output 1", "output 2"]

# VARIANT cuts its travel into as many parts as the engine has variants:
# variant(rain=2) puts the knob in the middle of Rain's third
COUNT = dict(rain=6, water=4, surf=3, wind=4, foliage=3, fire=3,
             birds=12, insects=4, buzz=4, frogs=9, traffic=3, train=3,
             aircraft=3, footsteps=8, motor=4, machinery=5, fan=4,
             electric=4, scenes=7)
def variant(m=l, **kw):
    (engine, v), = kw.items()
    m.set(variant=(v + 0.5) / COUNT[engine])
```

---

## 1. Rain

```python
l.set(engine="Rain")
```

- [x] 1.1. You hear steady rain on a road. A soft wash fills the background,
      and single drops land near you, on the left and on the right. Turn
      **variant** slowly through its six positions: leaves, a metal roof, a
      road, a window, puddles, a tent. You can identify each surface without
      the name on the display.
      `variant(rain=2)`
- [x] 1.2. You hear rain on puddles. Some drops end in a short "plink" that
      goes up in pitch.
      `variant(rain=4)`
- [x] 1.3. You hear a loud, steady hiss of rain with drops in it. Turn
      **wash** to 0: the hiss stops. Only the single drops stay, with
      silence between them.
      `variant(rain=2); l.set(p2=1.0)`
- [x] 1.4. **Decide -** You hear dull rain from inside, behind a window. The
      near drops knock on the glass with a short ring. Does it sound
      like rain on a window, or is it too synthetic?
      `variant(rain=3)`

---

## 2. Water

```python
l.set(engine="Water")
```

- [x] 2.1. You hear a brook: many small gurgles that do not repeat. Turn
      **flow** to the maximum: the gurgles come much faster, and the brook
      becomes louder. Turn **flow** down to 0.1: only a few gurgles stay.
      `variant(water=0)`
- [x] 2.2. Water pours into a glass for approximately seven seconds. The
      tone goes up while the glass fills. Then there is a silence of some
      seconds, and the next glass fills. Note: the silence is correct.
      `variant(water=1)`
- [x] 2.3. You hear a pan of water on a stove, in one position. Bubbles pop
      in irregular bursts, with quieter moments between them. It does not
      sound like a stream.
      `variant(water=2)`

---

## 3. Wind

```python
l.set(engine="Wind")
```

- [x] 3.1. You hear wind that rushes. It becomes louder and quieter again
      approximately every ten seconds. Thin whistles go up in pitch when the
      wind becomes stronger, and down when it becomes weaker.
      `variant(wind=1)`
- [x] 3.2. You hear wind in the open. Use headphones, or sit between two
      speakers. A gust starts on one side, passes in front of you, and ends
      on the other side, in approximately one second.
      `variant(wind=0); l.set(p1=1.0)`
- [x] 3.3. Open the VCA fully. The wind speed goes slowly up and down, one
      time in approximately 30 seconds. When the speed is low, you hear no
      howls. When the speed is near the middle, low howls come and go. When
      the speed is high, the howls come only for short times.
      ```python
      variant(wind=2)
      vcv.modulate(l["amount"], rate=0.03)
      l.set(amount=0.1, amount_att=0.9)
      ```

---

## 4. Fire

```python
l.set(engine="Fire")
```

- [x] 4.1. You hear a campfire. Crackles come in groups: many small ticks and
      a few loud cracks. A hiss comes and goes, and a low flutter of flames is
      under them. Turn **variant** to Brush: you hear more crackles, and they
      are sharper and brighter. Turn **variant** to Fireplace: you hear fewer
      crackles and less hiss. The low flutter is the main sound.
      `variant(fire=0)`
- [x] 4.2. **Decide -** You hear a campfire. Turn **crackle** slowly from
      the center to the maximum. Which position sounds most like a real
      fire? Is the center too weak?
      `variant(fire=0)`

---

## 5. Insects

```python
l.set(engine="Insects")
```

- [x] 5.1. You hear a field of crickets. Each cricket chirps at its own
      time, "cri-cri-cri", two or three times each second, and they are
      around you. Turn **sync** to the maximum: in a few
      seconds they chirp together, with silence between the chirps.
      `variant(insects=0); l.set(p2=0.0)`
- [x] 5.2. You hear a field of crickets. Turn **temp** to 0: the chirps
      become slow. Turn **temp** to the maximum: the chirps become fast, and
      their pitch goes up a little.
      `variant(insects=0)`
- [x] 5.3. You hear many crickets. Some are near and clear. Others are
      farther away and duller. They are on the left, on the right and
      between.
      `variant(insects=0); l.set(amount=0.9)`
- [x] 5.4. **Decide -** You hear cicadas. Turn **variant** to Grasshopper.
      Each grasshopper sings a short phrase, then stops for some seconds.
      This is correct. Do they sound like insects, or only like noise in
      pulses?
      `variant(insects=3)`

---

## 6. Three layers together

- [x] 6.1. You hear three instances of locus in one mix: rain on leaves, a
      fire and crickets. Listen for each of the three. The crackles of the
      fire come through the rain. The three sound like one place.
      ```python
      l.set(engine="Rain", p2=0.25)  # a quieter wash
      variant(rain=0)
      f = vcv.module("locus", engine="Fire", p1=1.0, level=1.0)  # +6 dB
      c = vcv.module("locus", engine="Insects", amount=0.3)
      ml = vcv.module("Mixer")
      mr = vcv.module("Mixer")
      (l["out_l"] + f["out_l"] + c["out_l"]) >> ml["channel 1", "channel 2", "channel 3"]
      (l["out_r"] + f["out_r"] + c["out_r"]) >> mr["channel 1", "channel 2", "channel 3"]
      ml["mix"] >> out["output 1"]
      mr["mix"] >> out["output 2"]
      ```

---

## 7. Sea, leaves, thunder

```python
l.set(engine="Surf")
```

- [x] 7.1. Waves break one after the other, every six to nine seconds. Each
      wave rises, crashes, fizzes out, and the water goes back. Between two
      waves you hear only the far sea for some seconds. This is correct.
      `variant(surf=0)`
- [x] 7.2. Waves break on pebbles. The crash is short. Approximately one
      second later, the water drags the stones down the beach: a dense, low
      clatter for some seconds, clearly quieter than the crash. Turn
      **variant** to Rocks: the wave hits the rocks, the spray falls, and
      the water runs off the rocks until the next wave.
      `variant(surf=1)`
- [x] 7.3. You hear leaves in the wind. Approximately every ten seconds the
      rustle becomes a loud hiss, then quiet again. Turn **swell** to 0: the
      change becomes slower (approximately 30 seconds) and larger. Turn
      **swell** to the maximum: the sound becomes almost steady.
      `l.set(engine="Foliage"); variant(foliage=0)`
- [x] 7.4. You hear leaves in the wind. The rustle rises and falls slowly.
      Turn **gusts** to the maximum: sudden gusts and short lulls come on
      top of the slow change.
      `l.set(engine="Foliage", p4=0); variant(foliage=0)`
- [x] 7.5. You hear pines in the wind: a soft, deep sigh. When the wind
      becomes stronger, the sigh becomes louder and higher.
      `l.set(engine="Foliage", p4=1.0); variant(foliage=2)`
- [x] 7.6. Thunder strikes approximately every ten seconds. Each strike
      starts with sharp bangs, then a long rumble. Turn **crack** to 0: the
      next strikes have no bangs. You hear only the rumble.
      `l.set(engine="Thunder", p3=0.9)`

---

## 8. Steps

```python
l.set(engine="Footsteps")
```

- [x] 8.1. People walk on gravel in front of you. Each person goes from one
      side to the other side. Each step is a crunch. The first steps come
      up slowly from far away, and the last steps become quieter until you
      do not hear them.
      `variant(footsteps=1)`
- [x] 8.2. People run on snow. The steps are quick. Each step is a soft
      crunch of snow.
      `variant(footsteps=4); l.set(p1=0.9)`
- [x] 8.3. People walk through puddles. Each step is a small splash, not
      a drop. Some steps also throw up spray, a fine patter after the
      splash. Turn **pace** up until the people run: the splashes become
      stronger, and almost every step throws up spray.
      `variant(footsteps=5)`
- [x] 8.4. People walk on a stone pavement. Each step is a heel, then the
      sole. Some walkers click in heels, some tock in leather shoes, some
      pat softly in trainers.
      `variant(footsteps=6)`

---

## 9. Birds and frogs

```python
l.set(engine="Birds")
```

- [x] 9.1. Cuckoos sing the call of two notes that go down. One or two
      birds call, and sometimes one answers the other. Note: a long silence
      between two series of calls is correct.
      `variant(birds=3)`
- [x] 9.2. **Decide -** You hear robins. Turn **variant** to Blackbird. The
      notes come from measured recordings. Do they sound like these birds, or
      only like "a bird"?
      `variant(birds=0)`
- [x] 9.3. You hear only robins. Turn **diversity** slowly to the maximum.
      More types of bird come in: sparrows and doves, then a gull and a
      crow. Each bird is in its own position.
      `variant(birds=11); l.set(amount=0.9, p2=0.0)`
- [x] 9.4. Crows call: some harsh caws in a series, then a silence for some
      seconds.
      `variant(birds=9)`
- [x] 9.5. A tawny owl calls: a long hoot, a pause of some seconds, a short
      "hu", and a second long hoot that trembles: its pitch drops and
      rises again quickly, but the note does not stop. Note: there are long
      silences between calls. This is correct.
      `variant(birds=10)`
- [x] 9.6. You hear a group of green frogs. They call together, and they
      are silent together. Turn **sync** to 0: they call one after the
      other, and there is almost no silence.
      `l.set(engine="Frogs", p2=1.0); variant(frogs=5)`
- [x] 9.7. **Decide -** You hear green frogs. Turn **variant** to European
      tree frog. Do they sound like the "cra-cra" of a pond and like the
      fast, dry series of the tree frog?
      `l.set(engine="Frogs", p2=0.5); variant(frogs=5)`

---

## 10. Insects in flight

```python
l.set(engine="Buzz")
```

- [x] 10.1. Two or three flies move around the room. Sometimes one lands
      and stops, then it flies again. Sometimes one flies near your head.
      Note: one fly always stays in the air. This is correct.
      `variant(buzz=1)`
- [x] 10.2. **Decide -** You hear a swarm. Does it sound like a cloud of
      bees, or like a pad?
      `variant(buzz=3)`

---

## 11. Things that go past

```python
l.set(engine="Traffic")
```

- [x] 11.1. Cars pass in groups, as after traffic lights, with quieter
      times between. Each car goes from one side to the other side, and its
      pitch goes down when it passes.
      `variant(traffic=0)`
- [x] 11.2. You hear a street after rain: the tyres hiss. Turn **wet** to 0:
      the hiss stops. The cars stay.
      `variant(traffic=0); l.set(p3=0.9)`
- [x] 11.3. A long train passes slowly. The wheels click on the rail joints
      in a slow rhythm. While the train passes, turn **speed** slowly to
      the maximum: the clicks come faster, and the train goes away sooner.
      `l.set(engine="Train", amount=1.0, p1=0.0, p2=1.0); variant(train=0)`
- [x] 11.4. A metro train passes in a tunnel. A strong, low push of air
      comes before it. Turn **enclosure** to 0: the train becomes quieter
      and thinner, and the push of air stops.
      `l.set(engine="Train", p4=0.9); variant(train=2)`
- [x] 11.5. **Decide -** A helicopter comes near and passes. Do you hear
      the slap of the rotor when it comes to you, and the chop when it
      passes? Or is it only a throb?
      `l.set(engine="Aircraft", amount=0.8); variant(aircraft=2)`

---

## 12. Machines and current

```python
l.set(engine="Motor")
```

- [x] 12.1. A car engine runs slowly, a little unevenly. Turn **load** to
      the maximum: the engine becomes louder and harsher. Turn **load** to
      0: it becomes soft and dull.
      `variant(motor=1)`
- [x] 12.2. A moped engine runs fast with a buzzing rasp. Turn **rpm** to
      the maximum: the pitch goes up, and the sound becomes louder.
      `variant(motor=3); l.set(amount=0.8)`
- [x] 12.3. You hear a hall of machines: hard, short blows of metal, often
      two or three together, and air that is let out. The blows have no
      musical pitch. Turn **variant** to Press: a pump whines up, the ram
      lands with a heavy crash, and then air goes out.
      `l.set(engine="Machinery"); variant(machinery=0)`
- [x] 12.4. You hear a workshop: a hammer on steel in bursts, a grinder
      that bites and stops, a drill press. Turn **poly** to 0: fewer
      machines work, and the room becomes quieter.
      `l.set(engine="Machinery", p2=0.9); variant(machinery=1)`
- [x] 12.5. **Decide -** You hear the press. Turn **variant** to Clockwork,
      then to Workshop. The press is much quieter than the clockwork and
      the workshop, approximately 12 dB to the ear. Keep this difference,
      or make the press and the factory louder?
      `l.set(engine="Machinery"); variant(machinery=4)`
- [x] 12.6. A fan makes a low, steady whirr. Turn **variant** to Air
      conditioner: the sound becomes louder, a steady rush of air with a
      soft electric hum below it. It does not sound like an engine.
      `l.set(engine="Fan"); variant(fan=0)`
- [x] 12.7. You hear a hum that buzzes and does not stop. Its tone changes
      slowly. Sometimes there are sparks, and sometimes a snap. Turn **variant** to Arcing: you
      hear bursts of crackling sparks, with silences between them.
      `l.set(engine="Electric"); variant(electric=0)`

---

## 13. Scenes

```python
l.set(engine="Scenes")
```

- [x] 13.1. You hear a street: cars, sparrows, and sometimes steps on the
      pavement when the cars are quiet. In the first one or two minutes an
      ambulance comes. First you hear a far, dull siren with an echo from
      the buildings. Then the siren becomes clearer and louder, with its
      engine under it. Its pitch goes down when it passes, then it goes
      away.
      `variant(scenes=0); l.set(p2=1.0)`
- [x] 13.2. You hear cicadas, and grass in the wind. Sometimes a blackbird
      sings, a few crickets chirp, and a bee flies past.
      `variant(scenes=1)`
- [x] 13.3. You hear a campfire near you. Crickets, frogs in a pond and
      sometimes a tawny owl are farther away, in the dark. You hear no cars.
      `variant(scenes=2)`
- [x] 13.4. Listen for two minutes. The rain becomes heavier, with many
      large drops near you, and the thunder comes more often. Then the rain
      becomes lighter, and the thunder comes less often. Note: the change is
      slow, and the level changes only a little. This is correct.
      `variant(scenes=3); l.set(p4=1.0)`
- [x] 13.5. You hear rain on a road, tyres on the wet road, and people who
      walk on the wet pavement. Most steps are short, hard and a little
      wet. Only some steps splash in a puddle. Sometimes a gutter drips,
      quietly.
      `variant(scenes=4)`
- [x] 13.6. You hear waves on sand, gulls and wind. Sometimes a person
      walks on the sand, far down the beach. The steps are faint.
      `variant(scenes=5); l.set(p2=0.9)`
- [x] 13.7. You hear leaves, birds and a stream. Sometimes a woodpecker
      drums: a fast series of knocks on dry wood, in less than one second.
      Wait up to one minute for it.
      `variant(scenes=6); l.set(p2=0.9)`
- [x] 13.8. **Decide -** Does each scene sound like one place, or like
      layers on top of each other? Which layer shows it? Turn **variant**
      through the seven scenes.
      `variant(scenes=0)`
