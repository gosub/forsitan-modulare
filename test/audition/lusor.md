# lusor audition

Rebuild and install before a session, then restart Rack. Then open an item:

```
make && HOME=/home/gg/dl/audio/rackhome/ XDG_DATA_HOME=/home/gg/dl/audio/rackhome/.local/share make install
python3 tools/audition/audition.py lusor 1.1
python3 tools/audition/audition.py lusor --list
```

---

## 0. The bench

The text of this audition is in ASD-STE100 Simplified Technical English.

lusor plays fides: **v/oct**, **gate**, **vel** and **sust** go to the
piano, and the piano goes to the speakers. The scope shows the pedal on the
top trace and the end-of-phrase trigger on the bottom trace. When Rack
starts, fides needs approximately six seconds to build its piano. During
that time you hear no notes.

There are two types of item. A plain item is a test. A **Decide -** item is
a question of taste. The harness prints the numbers for it.

This audition does not measure numbers. `./test/lusor_probe measure` counts
what the engine writes, and `./test/smoke_lusor` checks the gates, the
clock, the channels, RESET and when a knob change is heard. The expectations
below were measured on the note stream before they were written.

```python
pl = vcv.module("lusor")
fd = vcv.module("fides")
out = vcv.module("Audio 2")
pl["voct", "gate", "vel"] >> fd["voct", "gate", "vel"]
fd["l", "r"] >> out["output 1", "output 2"]
scope = vcv.module("Scope", time=-3)
pl["sustain"] >> fd["sustain"] + scope["ch 1"]
pl["eop"] >> scope["ch 2"]
```

---

## 1. Someone playing

- [x] 1.1. Listen to four phrases. Each phrase ends on a chord that is held
      for approximately three beats. Then there is a short pause, and the
      next phrase starts. Note: the pedal keeps the chord ringing in the
      pause. Does a phrase end, or does it only stop?
- [x] 1.2. Listen to the two hands. The low notes and the high notes change
      chord at the same time. The high notes are louder than the low notes.
      Do the two hands sound like one player?
- [x] 1.3. **Decide -** listen for one minute. Does the music hold your
      attention? When does it start to sound like a machine?
- [x] 1.4. Listen for two phrases. Turn **play** to rigid. From the next bar
      line, the tempo does not bend, the loudness changes less, and the
      pedal stays up: the sound becomes dry and stiff. This is correct.
      Turn **play** back to singing: the music breathes again.

## 2. Steering

- [x] 2.1. You hear a slow tune with few notes. Turn **dens** fully
      clockwise. From the next bar line, the tune has approximately three
      times as many notes. The low hand plays only a little more.
      `pl.set(density=0)`
- [x] 2.2. Turn **energy** fully counterclockwise: from the next note, the
      music is soft and less bright. Turn **energy** fully clockwise: from
      the next note, the music is loud and hard. The loudness follows your
      hand note by note. It does not wait for a bar line.
- [x] 2.3. Turn **reg** fully counterclockwise. From the next bar line, both
      hands play one octave lower. Turn **reg** fully clockwise: both hands
      play one octave higher than at the start.
- [x] 2.4. Turn **bal** fully counterclockwise. The tune stops immediately
      and only the low hand plays, a little louder. Turn **bal** back to the
      center. The tune starts again at the next bar line.
- [x] 2.5. The tempo is steady. Turn **rubato** fully clockwise. From the
      next note, the tempo bends: each phrase starts a little slow, goes
      faster in the middle, and slows down into its last chord. Some notes
      move by almost half a second. Turn **rubato** to 0: the tempo is
      steady again.
      `pl.set(perform="Romantic", rubato=0)`
- [x] 2.6. Turn **artic** to 0. From the next note, every note is short and
      separate, and the pedal stays up. Turn **artic** fully clockwise: each
      note of the tune is held until the next note starts.

## 3. Styles of writing

- [x] 3.1. Four voices, like a hymn. A new chord comes on most beats.
      `pl.set(writing="Chorale")`
- [x] 3.2. Three beats in a bar: a low note, then a chord two times.
      `pl.set(writing="Waltz")`
- [x] 3.3. The eighth notes are long-short. The chords are rich. At times
      the low hand walks, one note on each beat.
      `pl.set(writing="Swing")`
- [x] 3.4. There is no tune. Each hand repeats a short figure, and the two
      figures shift against each other. The high figure gets one note
      longer every two bars, then shorter again.
      `pl.set(writing="Minimal")`
- [x] 3.5. The low hand jumps on every beat: a low note, a chord, a low
      note, a chord. The tune above it is jumpy and lightly long-short.
      `pl.set(writing="Stride")`
- [x] 3.6. A rolling figure in the low hand, long-short eighth notes, and a
      tune with gaps. The tune says a thing two times, then answers. The
      music goes round every twelve bars. Set the **key** switch up and
      turn **chrom** to 80%. From the next bar line, approximately half of
      the chords sound sharper, and some notes of the tune are from outside
      the key.
      `pl.set(writing="Blues")`
- [x] 3.7. The same four chords, round and round, one chord in each bar.
      The high hand repeats chords and the low hand plays octaves. The
      music does not come to rest. This is correct.
      `pl.set(writing="Song")`
- [x] 3.8. Long, soft notes, far apart: approximately one note each 1.5
      seconds. You cannot tap a beat to it. The pedal holds the notes.
      `pl.set(writing="Drift", tempo=60)`
- [x] 3.9. Single notes all over the keyboard. Some notes are very loud and
      some are very soft. There is no key. Does it sound like a tune that
      went wrong?
      `pl.set(writing="Pointillist")`
- [x] 3.10. One fast, continuous stream of notes. It runs up and down
      through the two hands. Each phrase ends on a full chord.
      `pl.set(writing="Toccata")`
- [x] 3.11. Two single lines and no chords. The high hand plays a short
      figure. One bar later, the low hand plays the same rhythm and moves
      the same way. Can you hear the low hand answer?
      `pl.set(writing="Invention")`
- [x] 3.12. **Decide -** turn **style** through all sixteen positions.
      Listen to at least one phrase of each: a new style starts at the next
      phrase. Which styles can you not tell apart? Which style does not
      sound like its name on the display?

## 4. Key

- [x] 4.1. Turn **root** to F#. Set the **scale** switch down. From the next
      bar line, the music is in a different key and in minor, in
      approximately the same register. The second line of the display
      shows "F# minor, strict".
- [x] 4.2. Set the **key** switch up. Turn **chrom** fully clockwise. From
      the next bar line, some chords and notes are from outside the key:
      approximately one chord in eight. Set the **key** switch down: from
      the next bar line, they stop.

## 5. Clock

A square wave goes to **clock**: two pulses each second.

```python
lfo = vcv.module("LFO", frequency=1)  # 2 Hz
lfo["square"] >> pl["clock"]
```

- [x] 5.1. The music plays at 120 beats each minute. Turn the LFO
      **frequency** up a little: the music plays faster. Turn the LFO
      **frequency** quickly fully counterclockwise. After approximately one
      second, all notes stop.
- [x] 5.2. Disconnect the cable from **clock**. The music continues at the
      speed of the **tempo** knob, a little slower. There is no gap and no
      note hangs.

## 6. Reset, seed, pedal and stop

- [x] 6.1. Press **rst**. The sound stops immediately, then the piece
      starts again from its first bar. Listen to the first phrase. Press
      **rst** again: you hear the same first phrase, with the same notes.
- [x] 6.2. Turn **seed** to 7. The piece starts again, with different
      chords and a different tune. Turn **seed** back to 1: the first piece
      starts again.
- [x] 6.3. Look at the scope. Shortly after most changes of chord, the top
      trace goes down for a moment and then up again: the pedal changes.
      The bottom trace shows one short pulse at the end of each phrase.
- [x] 6.4. Press **run** in the middle of a phrase. The music does not stop
      and the run light becomes dim. The phrase plays to its end, then the
      music stops. Press **run** again: the next phrase starts.
      `pl.menu(runOff=1)`
- [x] 6.5. Press **run** in the middle of a phrase. The run light becomes
      dim. If that phrase ends in the air, one more phrase plays. The music
      stops after a phrase that sounds finished, never more than one phrase
      later.
      `pl.menu(runOff=2)`

## 7. Ways of playing

A slow tune over full chords.

```python
pl.set(writing="Nocturne")
```

- [x] 7.1. The tune is a little late against the chords below it. It
      sounds relaxed. Turn **play** to singing. From the next bar line, the
      tune comes a little before the chords.
      `pl.set(perform="Laid back")`
- [x] 7.2. The music is loud and heavy. The low notes are strong. Each full
      chord is spread quickly from its lowest note up. Turn **play** to
      light. From the next bar line, the music is quiet, short and dry, the
      tune is clear above the other notes, and the pedal stays up.
      `pl.set(perform="Heavy")`
- [x] 7.3. **Decide -** there is a small wait before the long notes and the
      highest note of a phrase. Does it sound like a person who hesitates,
      or like a machine that stumbles?
      `pl.set(perform="Hesitant")`
- [x] 7.4. Each phrase gets louder to its highest point. Then it is
      suddenly soft.
      `pl.set(perform="Dramatic")`
- [x] 7.5. The music is steady and pushes forward. The beats are stressed.
      The tempo does not slow down at the end of a phrase.
      `pl.set(perform="Driving")`
- [x] 7.6. **Decide -** turn **play** through all eleven positions. Listen
      to at least two bars of each. Which two can you not tell apart?

## 8. From the patch

A slow triangle wave, from -5 V to +5 V, one cycle in ten seconds.

```python
slow = vcv.module("LFO", frequency=-3.3, offset=0)  # 0.1 Hz, +-5 V
```

- [x] 8.1. The style on the display changes in steps with the wave, up
      through several styles and back down. The music changes to the new
      style only when a phrase starts. No note hangs at the change.
      ```python
      slow.set(frequency=vcv.hz(1 / 120, "LFO"))  # one cycle in 2 minutes
      slow["triangle"] >> pl["writing"]
      ```
- [x] 8.2. The music goes faster and slower with the wave, smoothly,
      between approximately half and two times the speed.
      ```python
      att = vcv.module("8vert", **{"row 1 gain": 0.2})  # +-1 V: 50 to 200 bpm
      slow["triangle"] >> att["row 1"]
      att["row 1"] >> pl["tempo"]
      ```
