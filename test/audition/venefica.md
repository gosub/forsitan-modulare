# venefica audition

Rebuild and install before a session, then restart Rack. Then open an item:

```
make && HOME=/home/gg/dl/audio/rackhome/ make install
python3 tools/audition/audition.py venefica 1.1
python3 tools/audition/audition.py venefica --list
```

---

## 0. The bench

venefica is Bruxa's Time/Filter experiment (a one-bit PT2399 loop read at
three taps, separatio and terra inside it) fed by the Strega Tones, with an
envelope of its own (the ritus) and a scrying glass in the middle. Neither
instrument has a schematic, so much of it is inference
(`doc/design/venefica.md`); the question under every item is whether it
sounds like the hardware's demos, crusty, noisy, alive, and whether the
glass reads as part of the instrument.

The panel's names: sol/luna tonic, essentia tones, ignis activation, daemon
interference, solve time, circulatio decay, separatio filter, terra absorb,
coniunctio blend, prima in, vox out; the ritus is hora (length), forma
(shape), chaos, vis (height), orbis/semel (loop/once), invoca (trigger).

Two kinds of item: plain ones are tests, **Decide -** ones are open questions
of taste resting on numbers the harness prints.

Anything that yields a number is not here. `./test/smoke_venefica` checks
the defaults, silence, prima at unity, replacing the tones or summed with
them, the umbra normal, coniunctio's combo, the ritus normal, invoca, the
glass's state and casts, NaN and the lights. `./test/venefica_probe`
measures the delay (`time`, `noise`, `decay`, `filter`), the tones, the
control outputs, the ritus and the glass's chooser (`glass`).

```python
v = vcv.module("venefica")
out = vcv.module("Audio 2")
v["vox"] >> out["output 1"] + out["output 2"]
```

---

## 1. The glass

- [x] 1.1. Defaults: a rune in the glass, steady.
- [x] 1.2. Open the VCA: as solve sweeps from short to long the glass walks
      the families: signs and planets, the Behenian stars, alchemy, runes,
      the Icelandic staves, Theban, Enochian, then the seals of the Goetia
      in the avalanche. Each change fades through, no flicker.
      ```python
      v.set(solve_atv=1)
      vcv.modulate(v["solve"], rate=0.02, offset=False)   # +-5 V, the whole knob
      ```
- [x] 1.3. Turn essentia away and back to where it was: the symbol changes,
      then the first one returns.
- [x] 1.4. Press invoca a few times, a few seconds apart: each press casts
      a new symbol of the same family, and the ritus light flashes once. A
      press soon after a change may wait for the glass's hold: not a fault.
- [x] 1.5. Room lights down (the toolbar's brightness): the glass still
      glows, the panel goes dark around it.

## 2. The Tones

```python
v.set(coniunctio=0)   # dry: the tones alone
```

- [x] 2.1. Defaults: a soft tone at 440 Hz, a triangle leaning toward a
      saw, steady.
- [x] 2.2. Open the VCA: essentia sweeps its whole range, triangle, saw, a
      pulse narrowing over the octave-down square, then a jagged, folding
      square. The colour changes, the loudness does not.
      ```python
      v.set(essentia=0.5, essentia_atv=1)   # centred, so the sweep covers the knob
      vcv.modulate(v["essentia"], rate=0.05, offset=False)   # +-5 V, the whole knob
      ```
- [x] 2.3. Daemon up, half wet: the tone is chopped, crackling and dropping
      out at the echoes' peaks. Mercurius up instead: the pitch is pushed
      around by the echoes.
      `v.set(daemon=0.6, coniunctio=0.5)   # then daemon=0, mercurius=0.5`

## 3. The experiment

```python
v.set(coniunctio=1)   # wet: the experiment alone
```

- [x] 3.1. Defaults: one steady tone; a held tone comes back as itself, not
      a fault. Press invoca a few times: each pluck leaves a cloud of echoes,
      the three taps never settling into a rhythm.
      `v.set(ignis=0, ignis_atv=1, hora=0.3, forma=-1)   # a short strike`
- [x] 3.2. Open the VCA: solve sweeps slowly from 25 ms to 4 s and back.
      Short is clean and metallic, long is lo-fi, then gritty, then noise.
      The echoes bend in pitch while solve moves: not a fault, it is the
      chip's clock.
      ```python
      v.set(solve_atv=1)
      vcv.modulate(v["solve"], rate=0.03, offset=False)   # +-5 V, the whole knob
      ```
- [x] 3.3. Solve at 3:00: the avalanche. Noise swamps the tone, with a
      ticking, burbling clock under it.
      `v.set(solve=0.8333)   # 1.7 s`
- [x] 3.4. Circulatio near the hold point. After a few seconds turn ignis
      to zero: the cloud goes on, darkening slowly, for twenty seconds or
      more. Circulatio full: a howl grows at a few fixed pitches and stays,
      loud but never past the meter's top.
      `v.set(circulatio=0.87)   # then circulatio=1`
- [x] 3.5. Terra up, open the VCA: a resonant band sweeps up and down
      through the echoes. Separatio fully counterclockwise after: almost
      silent, a low murmur at most.
      ```python
      v.set(terra=0.6, circulatio=0.75, separatio=0.5, separatio_atv=1)
      vcv.modulate(v["separatio"], rate=0.05, offset=False)   # +-5 octaves round noon
      ```
- [x] 3.6. **Decide -** solve's range is 25 ms to 4 s, and the noise floor
      runs -50 dBFS at noon, -21 at three quarters of the knob, -14 at 3:00.
      Is the avalanche in the right place, and is noon too clean or too
      dirty?
      `v.set(solve=0.75)   # 1.1 s`

## 4. The ritus

```python
v.set(coniunctio=0.7, circulatio=0.6, orbis="Orbis (loop)")
```

- [x] 4.1. Separatio's trimpot up: the filter opens and closes with the
      ritus, once every 2.2 s, and the glass casts at every breath.
      `v.set(separatio_atv=0.5, separatio=0.4)`
- [x] 4.2. Forma fully left, then fully right, on the same: a strike that
      snaps open and closes slowly, then a swell that opens slowly and
      snaps shut.
      `v.set(separatio_atv=0.5, separatio=0.4, forma=-1)   # then forma=1`
- [x] 4.3. Chaos up, the trimpots of separatio, ignis and solve up: each
      breath has its own length and depth, and each stage wanders on its
      own, not in step with the others. Never the same twice.
      ```python
      v.set(chaos=0.6, separatio_atv=0.5, ignis_atv=0.3, solve_atv=0.1,
            separatio=0.4)
      ```
- [x] 4.4. Semel, hora short, separatio's trimpot up: silence until invoca;
      each press is one pluck of the filter.
      `v.set(orbis="Semel (once)", hora=0.35, forma=-1, separatio_atv=0.6, separatio=0.3)   # 0.1 s`
- [x] 4.5. Defaults, a fresh module: orbis is dark, the ritus light stays
      off and the glass holds one symbol until invoca is pressed.
      `v.set(orbis="Semel (once)")`

## 5. The control outputs

```python
d = vcv.source("drums", loop=1, play=1)
d["left"] >> v["prima"]
v.set(ignis=1, coniunctio=0.6)   # the input alone, at unity
```

- [x] 5.1. Wow & flutter: aura into solve. The echoes waver in pitch
      with the drums' dynamics, like tired tape; the delay does not drift
      off.
      ```python
      v["aura"] >> v["solve"]
      v.set(solve_atv=0.3, solve=0.6)
      ```
- [x] 5.2. Omen into terra: the loop is gated in bursts that follow the
      echoes, the high-pass slamming open and shut.
      ```python
      v["omen"] >> v["terra"]
      v.set(terra_atv=0.5, circulatio=0.7, coniunctio=1)
      ```
- [x] 5.3. **Decide -** Wind & wave, from the Bruxa manual: omen into prima,
      aura into separatio, nothing else. Is it a rushing, breaking noise
      that rises and falls? The probe counts 720 omen flips in 8 s on a
      moving patch and none on a steady drone: is that too lively, or too
      still?
      ```python
      v["omen"] >> v["prima"]
      v["aura"] >> v["separatio"]
      v.set(prima=1, solve=1, separatio_atv=1, coniunctio=1, circulatio=0.7)
      ```

## 6. As an effect

```python
d = vcv.source("drums", loop=1, play=1)
d["left"] >> v["prima"]
v.set(ignis=1, coniunctio=0.5)   # the input at unity
```

- [x] 6.1. The break with crushed echoes scattered around each hit, dirtier
      the longer they ring. Solve short, circulatio up: the drums ring with
      a metallic resonance at a few pitches, a comb more than an echo.
      `v.set(solve=0.1, circulatio=0.7)   # 40 ms; start from the defaults`
- [x] 6.2. **Decide -** the taps are at 1, 0.618 and 0.382 of solve, so the
      repeats smear rather than fall on a beat. Should they be rhythmic
      instead (1, 1/2, 1/4), or is the cloud right?
      `v.set(solve=0.6, circulatio=0.6)   # 0.5 s`

## 7. The menu

```python
d = vcv.source("drums", loop=1, play=1)
d["left"] >> v["prima"]
v.set(ignis=1, coniunctio=0.75, circulatio=0.8, separatio=0.6)
```

- [x] 7.1. Terra in the loop (the default), up past noon: the echoes narrow
      to a ringing pitch and take off on their own. Menu, Terra, Parallel:
      the echoes keep their shape and fade; terra only colours what is heard.
      `v.set(terra=0.6)   # then v.menu(absorbParallel=True)`
- [x] 7.2. Solve at 3:00, chip filters fixed (the default): the repeats hiss
      and crackle. Menu, Chip filters, Tracking: the same repeats darken and
      most of the hiss is gone. At short solve the two sound the same.
      `v.set(solve=0.8333)   # 1.7 s; then v.menu(chipTracking=True)`
- [x] 7.3. Solve fully counterclockwise, fluxus up: the repeats wobble, but
      only downward.
      Menu, Shortest delay, 12.5 ms: the wobble swings both ways and the
      sound moves more. The CPU meter rises by about half; not a fault.
      `v.set(solve=0, fluxus=0.7, ignis=0.5)   # then v.menu(shortDelays=True)`
- [x] 7.4. Ignis at noon: only the drums go round the loop, no tones. Menu,
      Prima when patched, Mixed with the tones: a drone joins them under the
      drums; anima plays either way.
      `v.set(ignis=0.5)   # then v.menu(inputReplaces=False)`
- [x] 7.5. Prima unpatched, essentia bright, coniunctio at noon: dry tones
      and echoes in one colour, and sweeping separatio moves both. Menu, Dry
      path, Unfiltered: the dry tones buzz over the echoes.
      ```python
      v["prima"].unpatch()
      v.set(ignis=0.5, essentia=0.6, coniunctio=0.5)   # then v.menu(filterDry=False)
      ```
- [x] 7.6. Ignis down, its trimpot full, orbis looping: the ritus strikes
      the drums, each one plucked out of silence and let ring in the loop.
      Menu, Ignis on prima, Tones only: the drums play steady again.
      `v.set(ignis=0, ignis_atv=1, orbis=1, hora=0.4)   # then v.menu(ignisOnInput=False)`
- [x] 7.7. Prima unpatched, daemon at 0.6, half wet: the tone chopped in
      short cuts at the echoes' peaks. Menu, Daemon, Gate: longer dropouts,
      about one a second, the tone coming back each time the echoes fade.
      ```python
      v["prima"].unpatch()
      v.set(ignis=0.5, daemon=0.6, coniunctio=0.5)   # then v.menu(daemonGate=True)
      ```
