# adest audition

Rebuild and install before a session, then restart Rack. Then open an item:

```
make && HOME=/home/gg/dl/audio/rackhome/ make install
python3 tools/audition/audition.py adest 1.1
python3 tools/audition/audition.py adest --list
```

---

## 0. The bench

The text of this audition is in ASD-STE100 Simplified Technical English.

adest makes sound without an input. Eight sine voices modulate each other
through a shared bus. Eight pairs of delay lines make the echoes.

There are two types of item. A plain item is a test. A **Decide -** item is
a question of taste. The harness prints the numbers for it.

This audition does not measure numbers. `./test/smoke_adest` does these
checks: each snapshot makes sound and stays in +-5 V; which rnd changes make
new seeds; the seeds after a patch save and load; the CV law; the inputs
through **mix**; a change of sample rate; random values. `./test/adest_probe`
compares the engine with the firmware, sample for sample.

```python
a = vcv.module("adest")
out = vcv.module("Audio 2")
a["out l", "out r"] >> out["output 1", "output 2"]

def drums():
    d = vcv.source("drums", loop=1, play=1)
    d["left", "right"] >> a["in l", "in r"]
    return d
```

---

## 1. who is

- [x] 1.1. You hear a cloud of tones. The cloud changes all the time and
      does not repeat exactly. Echoes come back after some seconds.
- [x] 1.2. You hear one steady sine tone and its echoes. Note: the eight
      voices have the same pitch, thus they sound as one voice.
      ```python
      a.set(a_rnd=0, p_rnd=0, rm_rnd=0, fm_rnd=0, m_rnd=0, del_rnd=0,
            m=0, fm=0, rm=0)
      ```
- [x] 1.3. Turn **p rnd** up slowly. It moves in steps. Each step gives a
      different chord. Turn **p rnd** back one step: the previous chord does
      not come back. Note: this is correct. Each new value of an rnd knob
      makes new seeds.
      `a.set(a_rnd=0, p_rnd=1, rm_rnd=0, fm_rnd=0, m_rnd=0, del_rnd=0, m=0, fm=0, rm=0)`
- [x] 1.4. You hear one low sine tone. Turn **p** slowly to the maximum.
      The pitch goes up until the knob is at the center. Then the pitch goes
      down again. Note: this is correct. A VaR knob gives its highest value
      at the center.
      `a.set(a_rnd=0, p_rnd=0, rm_rnd=0, fm_rnd=0, m_rnd=0, del_rnd=0, m=0, fm=0, rm=0, p=0)`
- [x] 1.5. The tones bend each other: you hear a growl or a chatter. The
      light on **m>** flickers with the sound. Turn **m>** to 0, then turn
      **m> rnd** to 0: the light goes off. Note: with only **m>** at 0, the
      light stays on. Turn **>fm** past one quarter: you hear noise. This is
      correct, a VaR knob gives its highest value at the center.
      `a.set(m=32, fm=24)`
- [x] 1.6. The tones bend each other, and the sound pulses approximately
      four times each second. Turn **del** slowly to 60: the pulses stop,
      and the sound becomes a hiss, almost noise. This is correct.
      `a.set(m=32, fm=24, **{"del": 16})`
- [x] 1.7. Turn **>rm** slowly to the center. The sound becomes more
      metallic and a little quieter. The pulses in the sound become more
      regular.
      `a.set(rm=0)`
- [x] 1.8. Turn the VCA level up. The pitch of all the voices goes up and
      down slowly. The intervals between the voices do not change.
      `vcv.modulate(a["p cv"], rate=0.05, offset=False)  # +-5 V`

---

## 2. here?

- [x] 2.1. You hear a short metallic ring. Turn **size** slowly to the
      maximum. The ring becomes longer and slower, and echoes come back
      after some seconds. Note: the voices play all the time, thus the
      echoes overlap. They are not clearly separate.
      `a.set(size=0)`
- [x] 2.2. Use headphones. The left output and the right output are the
      same (mono). This is correct. Turn **asym** slowly to 2: the sound
      becomes a little wider. Turn it to -2: the same. Note: the effect is
      small, and it does not grow past 2. This is correct.
      `a.set(asym=0, size=2)`
- [x] 2.3. Turn **lp** down: the echoes become darker. Turn **hp** up: the
      echoes become thinner. The output level stays approximately the same.
      Note: each delay line adjusts its own level.
      `a.set(lp=80, hp=60)`

---

## 3. Your audio

- [x] 3.1. You do not hear the voices. You hear the drums in the echoes.
      Each echo is approximately as loud as the echo before it.
      ```python
      drums()
      a.set(mix=1)
      ```
- [x] 3.2. You hear the drums and the voices in the echoes together.
      ```python
      drums()
      a.set(mix=0.5)
      ```

---

## 4. Seeds and presets

- [x] 4.1. From the preset menu, load the sixteen presets one after the
      other, **01_basilius** to **16_fulcanelli**. Each preset has a
      different sound. Load one preset two times: the sound is the same the
      two times.
- [x] 4.2. Save the patch. Close Rack and open it again. You hear the same
      voices as before, not new voices.
- [x] 4.3. In the context menu, select **Reroll every seed**. All the sound
      changes immediately. No knob moves.
