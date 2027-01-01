# medulla audition

Rebuild and install before a session, then restart Rack. Then open an item:

```
make && HOME=/home/gg/dl/audio/rackhome/ make install
python3 tools/audition/audition.py medulla 1.1
python3 tools/audition/audition.py medulla --list
```

---

## 0. The bench

The text of the items is in ASD-STE100 Simplified Technical English.

medulla splits a recording into its tonal part (H) and its noisy and
percussive part (P), then plays the two back with their own stretch,
direction and pitch. The question under every item: do the parts
sound like the parts of the same sound, and does pulling them apart make
something worth hearing?

Two kinds of item: plain ones are tests, **Decide -** ones are open questions
of taste resting on numbers the harness prints.

Anything that yields a number is not here. `./test/medulla_probe recon`
checks that the two parts add back up to the input, `split` where a tone,
clicks and noise land, `time` the analysis time, `identity` that 1x plays the
input back, `freeze`, `speed`, `reverse`, `pitch` and `loops` the playback,
`cpu` the cost, `onsets` the hits found in a synthetic loop, `beat` the BEAT
timeline (1x is the input, the grid, hits intact, natural tails, seams) and
`slices` HOLD, the grid, QUANT, START and LEN on the slots, ping-pong and
Retrigger, `sync` that hit, eoc and pos come with the sound in FREE, `clock`
the clock.
`./test/smoke_medulla` checks recording, saving,
reloading, a missing file, clearing, the exports, truncation, a sample rate
change, the HIT output, the clock, PLAY, TRIG, START and LEN on the slots, and
Freeze slices on the module.

The two sources are a medulla with a file already loaded: `medulla piano` a
solo piano (tones and hammer attacks), `medulla drums` a drum break.

```python
m = vcv.source("medulla piano")
out = vcv.module("Audio 2")
m["mix l", "mix r"] >> out["output 1", "output 2"]
```

---

## 1. The split

- [x] 1.1. The display shows LOADING, then ANALYZING with a percentage, then
      READY and the name of the file. TRUNCATED shows for four seconds:
      the file is longer than one minute. Then you hear the piano as it was
      recorded, in a loop.
- [x] 1.2. You hear the piano almost as it was. The start of each note is a
      little softer. Note: this piece has soft attacks, thus H holds almost
      all of the sound.
      `m["h l", "h r"] >> out["output 1", "output 2"]`
- [x] 1.3. You hear a quiet knock at the start of each note, in the rhythm
      of the piece. The knocks are low and have a little of the pitch of
      the notes. Note: P is approximately 24 dB quieter than the piano.
      `m["p l", "p r"] >> out["output 1", "output 2"]`
- [x] 1.4. Open the context menu, then Analysis. Move **Bias** fully right.
      Half a second after the slider stops, the display shows ANALYZING.
      Then the knocks are approximately 7 dB louder, with more of the notes
      in them. Move **Bias** fully left: the knocks are approximately 10 dB
      quieter than at the center.
      `m["p l", "p r"] >> out["output 1", "output 2"]`

## 2. Time

- [x] 2.1. The piece plays four times slower. The pitch does not change.
      The notes hold without gaps.
      `m.set(stretch=2)   # 4x`
- [x] 2.2. Push **freeze**. One chord stays, steady, without pulses or
      clicks. Push **freeze** again: the piece continues from where it
      stopped.
      `m.set(stretch=1)   # 2x`
- [x] 2.3. Push **rev**. The piece plays backwards, like a tape played the
      wrong way: the notes swell up to a cut. Push **rev** a few times while
      the piece plays. You hear no click.
- [x] 2.4. The piano becomes a still cloud of its chords. The cloud changes
      slowly.
      ```python
      m.set(stretch=5)   # 32x
      m.menu(pvPhase="random", pvSize=8192)
      ```
- [x] 2.5. You hear H at 4x with PV phase on Standard. Open the context
      menu, then Stretch engine, then PV phase. Select Phase locked, then
      Standard again. Note: Standard is approximately 2 dB quieter, and its
      partials are less sharp. **Decide -** which keeps the chords cleaner?
      ```python
      m.set(stretch=2)   # 4x
      m.menu(pvPhase="standard")
      m["h l", "h r"] >> out["output 1", "output 2"]
      ```

## 3. Pitch

- [x] 3.1. The piece plays one octave higher at the same speed. The rhythm
      does not change. The sound is thin, like a toy piano. This is correct.
      `m.set(pitch=12)`
- [x] 3.2. The knocks are one octave lower and duller. They stay in time
      with the notes. Note: P is approximately 24 dB quieter than the piano.
      ```python
      m.set(pitch=-12)
      m["p l", "p r"] >> out["output 1", "output 2"]
      ```

## 4. Drums

```python
m = vcv.source("medulla drums")
m["mix l", "mix r"] >> out["output 1", "output 2"]
```

- [x] 4.1. The drums are darker and softer. The low sound of the kick and
      the body of the snare stay. The sharp start of each hit is weaker,
      but it does not go away. This is correct.
      `m["h l", "h r"] >> out["output 1", "output 2"]`
- [x] 4.2. You hear P at 2x. Each hit sounds two times, like a flam: the
      second hit comes approximately 8 ms after the first. This is correct.
      Open the context menu, then Stretch engine, then OLA window. Select
      256: each hit sounds one time. Select 1024: each hit sounds two
      times, approximately 10 ms apart. **Decide -** which window is the
      best for drums?
      ```python
      m.set(stretch=1)   # 2x
      m["p l", "p r"] >> out["output 1", "output 2"]
      ```

## 5. Beat

```python
m = vcv.source("medulla drums")
m["mix l", "mix r"] >> out["output 1", "output 2"]
m.set(mode="Beat")
```

- [x] 5.1. You hear the break as it was recorded, with no delay. The
      display has a white tick at each hit and shows 137.7 bpm, 16 beats.
- [x] 5.2. The break plays at half the tempo. Each hit is as sharp as in
      the recording and comes on the beat. The sound of each hit fills the
      space to the next hit. Set the mode switch to **free**: each hit
      sounds two times, like a flam. Set it back to **beat**: each hit
      sounds one time.
      `m.set(stretch=1)   # 2x`
- [x] 5.3. **tails** is on **h**. After each hit, the noise of the cymbal
      and the snare stops. The kick and the body of the snare ring on into
      the gap.
      Set **tails** to **p**: the ring of the drums stops at its natural
      length. A hiss fills the gaps. The gaps are 2 to 3 dB
      quieter.
      `m.set(stretch=1, tails="H")`
- [x] 5.4. The break plays at twice the tempo. Each hit stays whole, and
      the pitch does not go up. The next hit cuts the sound of each hit.
      This is correct.
      `m.set(stretch=-1)   # 1/2x`
- [x] 5.5. Push **rev**. The hits play in the opposite order, but each hit
      plays forwards. Thus the rhythm goes backwards, but the drums do not
      sound reversed.
      `m.set(stretch=0)`
- [x] 5.6. The sound between the hits is one octave lower. The hits stay
      at their pitch.
      `m.set(stretch=1, pitch=-12)`
- [x] 5.7. The break follows the LFO at 120 bpm, a little slower than the
      recording. Turn the frequency knob of the LFO. The tempo of the break
      changes, and the hits stay whole.
      Turn the knob down, to less than 0.5 Hz. After two or three pulses,
      the break becomes very slow. It stays slow between the pulses.
      ```python
      lfo = vcv.module("LFO")   # 2 Hz: a beat every half second
      lfo["square"] >> m["clock"]
      ```
- [x] 5.8. **Decide -** turn **sens** to 20%, 50% and 80%. The module finds
      32, 38 and 59 hits, and the display shows a tick for each. Which
      setting finds the hits that you hear as hits, and no more?
      `m.set(stretch=1, sens="20%")   # 2x`
- [x] 5.9. **Decide -** at 4x, **body** is 30 ms. Each hit rings longer:
      from 60 to 210 ms after the hit, the sound is 1 to 3 dB louder than
      at 60 ms. Set **body** to 60 ms. Note: 120 ms sounds almost the same
      as 60 ms, because most hits in this break are shorter than 85 ms. How
      much of each hit must stay at its own speed?
      `m.set(stretch=2, body=0.3667)   # 4x; 30 ms, 0.5981 is 60 ms`
- [x] 5.10. The hits move to the grid of sixteenth notes. Some hits move by
      approximately 90 ms. The groove changes. This is correct. Turn
      **quant** to 0: after half a second, the groove of the recording
      comes back.
      `m.set(stretch=1, quant="100%")   # 2x`
- [x] 5.11. The display shows 64 ticks at equal distances: the break is cut
      at each sixteenth note. Each hit comes a little early, by up to 45 ms.
      Set **slices** to **onset**: the hits go back to their places.
      `m.set(stretch=1, slice="On a grid")   # 2x`
- [x] 5.12. **Decide -** **hold** is 15 ms. The module finds 41 hits. Three
      soft notes, 11 to 22 ms after a hit, play as hits of their own: they
      are up to 4 dB louder and sharper. They are at approximately 7%, 72%
      and 82% of the display. Set **hold** to 60 ms: the module finds 37
      hits. Must these soft notes be hits of their own?
      `m.set(stretch=1, hold=0.1036)   # 2x; 15 ms, 0.4580 is 60 ms`

## 6. Slots and PLAY

```python
m = vcv.source("medulla drums")
m["mix l", "mix r"] >> out["output 1", "output 2"]
m.set(mode="Beat", snap="To the slots", len=0)   # one slot long
```

- [x] 6.1. Click a slot on the display. That part of the break plays in a
      loop. The slot is brighter on the display, and **start** turns to it.
      Click the slot again: it starts again from its beginning. Click from
      slot to slot while it plays. You hear no click.
- [x] 6.2. Drag across four slots on the display. The four slots play
      together in a loop, and **len** shows 4 slots. Turn **start**: the
      four slots move along the break.
- [x] 6.3. The break plays to its end. Then its parts play in the opposite
      order, each part forwards. Then the break plays forwards again.
      `m.set(play="Ping-pong", start=0, len=1)`
- [x] 6.4. You hear nothing. Push **trig**: the slot plays one time, then
      you hear nothing. The **trig** light is on while the slot plays.
      `m.set(play="One-shot (on a trigger)")`
- [x] 6.5. The break plays slot by slot, four slots each second. The slots
      move from the start to the end of the break every four seconds, with
      some slots skipped. Each slot plays one time and stops, thus there
      are gaps after the short slots. Open the context menu, then Playback,
      then TRIG input behaviour. Select Gate: each slot stops at the middle
      of each tick. The hits are short and dry.
      ```python
      m.set(play="One-shot (on a trigger)")
      trig = vcv.module("LFO", freq=vcv.hz(4, model="Fundamental/LFO"))   # 4 Hz
      pick = vcv.module("LFO", freq=vcv.hz(0.25, model="Fundamental/LFO"))   # 0.25 Hz
      trig["square"] >> m["trig"]
      pick["sawtooth"] >> m["start"]
      ```
- [x] 6.6. The break plays slot by slot, twelve slots each second. Each hit
      continues under the next hit. Open the context menu, then Playback,
      then Retrigger (BEAT), then Mode. Select Choke: each hit stops at the
      next hit. The sound is drier and 1 to 2 dB quieter.
      ```python
      m.set(play="One-shot (on a trigger)")
      m.menu(retrigger="overlap")
      trig = vcv.module("LFO", freq=vcv.hz(12, model="Fundamental/LFO"))   # 12 Hz
      pick = vcv.module("LFO", freq=vcv.hz(0.25, model="Fundamental/LFO"))   # 0.25 Hz
      trig["square"] >> m["trig"]
      pick["sawtooth"] >> m["start"]
      ```
- [x] 6.7. Open the context menu, then Analysis. Select Freeze slices. Turn
      **sens**. The ticks on the display do not move, and the display shows
      SLICES FROZEN. Select Freeze slices again: the ticks follow **sens**.
      `m.set(play="Loop")`
- [x] 6.8. Four slots play in a loop, at half the tempo. Click a slot far
      from them. The new slot shows an outline. The piece that plays goes
      on to its end, then the new slot starts. Drag across four other
      slots. They start one time, after you release the mouse button.
      Open the context menu, then Playback, then Change of slot. Select At
      the region's end: all the slots that play end before the new ones
      start. Select At once: a new slot starts immediately.
      `m.set(stretch=1, len=0.095)   # 2x; 4 slots`

## 7. Recording

```python
m = vcv.module("medulla")
m["mix l", "mix r"] >> out["output 1", "output 2"]
vco = vcv.module("VCO", freq=vcv.hz(220))
vco["saw"] >> m["in l"]
```

- [x] 7.1. Push **rec**, wait three seconds, push **rec** again. While it
      records, the display counts the seconds. Then it shows ANALYZING,
      then READY and UNSAVED. You hear the saw in a loop.
- [x] 7.2. Push **rec**, wait three seconds, push **rec** again. You hear
      the saw in a loop. Push **clear**. You hear nothing, and the display
      shows EMPTY.
