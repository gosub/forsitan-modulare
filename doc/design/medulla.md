# medulla - design doc

Name: **medulla** (Latin: marrow, pith, the inmost part). The module takes the tonal core of a sound out of its noisy rind.

Status: built 2026-11-13 on the `medulla` branch. The same day the residual component (R, MARGIN) and DELTA were removed: in testing R never produced anything useful, and diverging stretches for H and P were not wanted. The **BEAT** mode (section 8) took their place. The manual is `doc/medulla.md`, the engine `src/medulla/`, the measurements `test/medulla_probe` and `test/smoke_medulla`.

## 1. Summary

A VCV Rack module, offline in its analysis and realtime in its playback. It records (mono/stereo) or loads an audio file of up to 60 s and separates it into a harmonic component (H) and a percussive/noisy component (P) by median-filtering HPSS. Two playback modes:

- **FREE**: one head for both components, with time-stretch, direction and pitch: a phase vocoder for H, an overlap-add for P. Suits any material.
- **BEAT**: for rhythmic loops. The buffer is cut at every attack; the hits come out copied sample for sample, each on the position it belongs at in the new tempo, and only the tails between one hit and the next take up the stretch. For each component you choose whether its tail is stretched (H by the phase vocoder, P by the overlap-add) or rings out naturally and is cut by the next hit. A CLOCK input can set the tempo.

## 2. References

- Fitzgerald, D. (2010). *Harmonic/Percussive Separation Using Median Filtering*. DAFx-10.
- Driedger, J., Müller, M., Ewert, S. (2014). *Improving Time-Scale Modification of Music Signals Using Harmonic-Percussive Separation*. IEEE Signal Processing Letters 21(1).
- Driedger, J., Müller, M. (2016). *A Review of Time-Scale Modification of Music Signals*. Applied Sciences 6(2).
- Laroche, J., Dolson, M. (1999). *Improved Phase Vocoder Time-Scale Modification of Audio*. IEEE TSAP 7(3). (identity phase locking)
- Laroche, J., Dolson, M. (1999). *New Phase-Vocoder Techniques for Real-Time Pitch Shifting, Chorusing, Harmonizing, and Other Exotic Audio Modifications*. JAES 47(11). (pitch shift by moving peaks)
- Nasca, P. *Paul's Extreme Sound Stretch*. (phase randomisation)
- Bello, J. P. et al. (2005). *A Tutorial on Onset Detection in Music Signals*. IEEE TSAP 13(5). (spectral flux, adaptive threshold)

Inspirations: iZotope RX Deconstruct (gain per component), Bitwig Transient Split (analysis bias), FluCoMa HPSS, Tonecarver Blur and PaulXStretch (a buffer with a head and freeze). For BEAT: the demonstration "Stretching a drum loop, not its hits" (teropa, November 2026): hits at x1, tails stretched, the noisy part of the tails by overlap-add and the tonal part by phase vocoder, every hit on the scaled grid.

## 3. Flow

```
IN L/R ──REC──┐
FILE ──LOAD───┴─> original buffer ──(worker)── HPSS ──> H, P (original duration)
                                       └──── ATTACKS ──> hits, source bpm
                                                              │
   STRETCH, CLOCK, REVERSE, FREEZE, POS, START/LEN, MODE ──> head / BEAT cursor
                                                              │
                       PITCH, TAILS ──> PV(H)  OLA(P)  copy of the hits ──> outputs + MIX
```

The separation and the attacks do not depend on stretch, direction or pitch: they are computed once per buffer and per set of analysis parameters. Stretch, direction and pitch are realtime and can be modulated by CV.

## 4. States

| State | Description | Audio outputs |
|---|---|---|
| EMPTY | no buffer | silence |
| RECORDING | the buffer is being written | the last analysed buffer, if any, otherwise silence |
| LOADING | the worker is reading a file | as above |
| ANALYZING | HPSS and attacks in the worker | as above |
| READY | buffer, components and hits available | playback |

Transitions:
- REC start: EMPTY/READY → RECORDING.
- REC stop or the maximum length reached: RECORDING → ANALYZING.
- LOAD: any state but RECORDING → LOADING → ANALYZING. A LOAD during RECORDING is ignored.
- An analysis parameter changed in READY: 500 ms debounce, then ANALYZING. An analysis in progress is cancelled and restarted. If only the slicing changed (SENS, HOLD, BODY, QUANT, the onset/grid switch, the grid), only the hits are recomputed (a few ms), on the same components; with `Freeze slices` on (menu `Analysis`) they are not recomputed at all, and a new separation of the same buffer keeps the hits it had. A new buffer is always cut afresh.
- End of analysis: atomic swap of the buffers → READY. The heads keep their relative position (fraction of the loop).
- CLEAR: → EMPTY.

## 5. Architecture

### 5.1 Threads

- **Audio thread** (`process()`): recording, heads, PV, OLA, copying the hits, mix. No allocation, no blocking lock, no I/O.
- **Worker thread** (one per instance, started in the constructor, stopped in the destructor): jobs `LOAD`, `ANALYZE`, `ONSETS`, `SAVE`, `EXPORT_STEMS`, `EXPORT_RENDER`, `RESAMPLE`. Every job checks an atomic cancellation flag.
- **Publishing results**: the worker builds an immutable `Analysis { original, H, P, hits, bpm, channels, length, sampleRate }` and publishes it through an atomic pointer. The audio thread reads it at the start of each block. The previous one is not freed by the audio thread: it goes back to the worker through atomic slots; the worker is the only thread that frees memory.
- **Recording buffer**: allocated by the worker on request at the current maximum length; the RECORDING state starts only once the buffer is ready.

### 5.2 Internal format

- `float` samples, in volts (±5 V nominal). A loaded file is scaled from ±1.0 to ±5 V; saving does the inverse.
- Mono or stereo. The channel count is fixed when the recording starts (IN R patched = stereo) or by the file (channels beyond the second are ignored).
- Sample rate: the Rack engine's. Files at another rate are converted on loading (speex, through `dsp::SampleRateConverter`).

## 6. Analysis

### 6.1 HPSS

For each channel (or on the mid, see 6.4):

1. STFT: Hann window, size N_a (menu, default 4096), hop N_a/4.
2. Magnitude spectrogram |X|.
3. **Harmonic estimate** H̃: median filter along time, length `H LEN` converted to frames (`round(ms·sr/1000/hop)`, forced odd, at least 3).
4. **Percussive estimate** P̃: median filter along frequency, length `P LEN` converted to bins (`round(Hz·N_a/sr)`, forced odd, at least 3).
5. **Bias**: P̃ ← P̃ · 4^BIAS. BIAS > 0 moves the classification towards P, BIAS < 0 towards H. On a steady tone the effect is slight (measured: P grows by a few percent at BIAS +1).
6. **Mask**, soft: `M_H = H̃² / (H̃² + P̃²)`.
7. H = ISTFT of `M_H · X` (overlap-add, divided sample by sample by the summed squared window); **P = original − H** in time.

Property: H + P = original by construction (measured −193 dB).

### 6.2 Costs

60 s stereo at 48 kHz, N_a = 4096: about 2800 frames per channel. The median filter dominates; a sorted moving window (the outgoing value is overwritten by the incoming one, which is then moved to its place). Measured: 0.8 s at the defaults, 2.3 s with the longest medians. Target: < 5 s.

### 6.3 Progress, and parameters without CV

The worker updates a `std::atomic<float> progress` (0..1) that the display reads. H LEN, P LEN, BIAS, SENS, HOLD, BODY, QUANT, DIV, the onset/grid switch and the menu's analysis options have no CV inputs: every change needs an offline analysis (of the hits only, for the slicing ones). The slicing ones are trimpots; H LEN, P LEN and BIAS, set once per sound, are sliders in the menu's `Analysis`.

### 6.4 Stereo

Menu `Stereo mask`:
- **Linked (mid)** (default): H̃ and P̃ computed on |X_L + X_R|/2; the same mask applied to L and R. Keeps the stereo image from wandering.
- **Independent**: a mask per channel.

### 6.5 Attacks (for BEAT)

Computed after the HPSS, on the mid of the original and on the P component.

1. **Novelty function**: STFT, Hann 1024, hop 128 (2.7 ms at 48 kHz). Spectral flux on compressed magnitudes, `Σ_k max(0, log(1 + 100|X_t|) − log(1 + 100|X_{t−1}|))`, normalised to its maximum (taken over the frames after the first: frame 0 is measured against silence and would dwarf the rest).
2. **Adaptive threshold**: moving median of the novelty over ±50 ms plus an offset δ. SENS (0..1, default 0.5) maps δ from 0.30 (few hits, only the sharp ones) to 0.02 (ghost notes too).
3. **Peaks**: local maxima above the threshold, at least HOLD apart (10..500 ms, default 30 ms; the higher one wins). HOLD merges flams and rattles into one hit.
4. **Position to the sample**: within ±4 hops of the point a quarter window after the peak's frame (where the Hann window rises fastest, so where the flux peaks for an attack), the point where the energy of the next millisecond most exceeds that of the last one, measured on the signal's first difference (on the raw signal a low tone under the hit, a kick's tail, swings the ratio with its own phase). The attack is moved 1 ms earlier (pre-roll) so the copied hit holds its whole front.
5. **Hit length**: from the attack until the envelope of P (smoothed 5 ms) falls 12 dB below its local peak; at least 10 ms, at most BODY (10..200 ms, default 60 ms), never past the next attack minus 2 ms.
6. **Source bpm**: from the autocorrelation of the novelty function over the whole buffer, peak between 60 and 180 bpm with a mild preference for 120, refined by parabolic interpolation. It gives the buffer's beat count, `beats = round(duration · bpm / 60)`, rounded to the nearest power of 2 if within 10%, and the bpm is restated from it. The display shows it.

7. **Grid** (the onset/grid switch on grid): the buffer is cut on its beats (6) in steps of DIV (1 bar of four beats, 1/2, 1/4, 1/8, 1/16 default, 1/32), from its start; each grid line is a slice whose hit is whatever starts there (its length as in 5). SENS, HOLD and QUANT play no part.
8. **Quantization** (QUANT, 0..1, on onsets): each hit keeps where it is cut, but its place on the timeline, its **target**, moves from the attack towards the nearest grid line by QUANT: `t = o + QUANT · (grid(o) − o)`. Targets stay in order, at least 1 ms apart. At 1 a loosely played loop plays on the grid; at 0 the targets are the attacks.

Cost: one small STFT and a few linear scans, a few ms for a minute.

## 7. FREE playback

### 7.1 Heads

One head, `pos` (in samples, `double`), read by both engines, so H and P always play the same moment. On every output sample it moves by `d/α`, where α is the stretch factor (α > 1 = slower) and d ∈ {+1, −1} the direction (7.8). (Two heads, one per component, driven apart by polyphonic jacks, were dropped: they made a second set of meanings for every poly jack and a second arrow on the display, for little use.)

### 7.2 Stretch

- `S` = STRETCH (knob + CV) in octaves: `log2(S) = knob + V_stretch` (1 V = twice the duration). Clamped to [1/16, 64].
- With CLOCK patched, S comes from the clock (9).

### 7.3 The region, PLAY and TRIG

- The **region** is what plays: START + LEN, as fractions of the buffer or, with SNAP on `slots`, a first slot and a number of slots (8.7). Every control means something in every setting: there is no second way of naming the region that leaves the first idle.
- SNAP on `free`: START and LEN are fractions 0..1 of the buffer's duration, with CV (0..10 V → 0..1, added to the knob); the region is [START, START + LEN), cut short at the buffer's end. In BEAT, START lands on the nearest cut (a slot's start). Shortest region in FREE: one PV window at the largest size (8192 samples); a shorter one is widened from its start.
- PLAY, a 3-position switch:
  - **Loop** (default): the head wraps.
  - **One-shot**: waits for TRIG, plays the region once; the head stops at its end. What happens at the end, from the menu `One-shot end`: **Silence** (default) or **Hold** (freeze on the last frame). A stopped head waits for the next trigger.
  - **Ping-pong**: the head turns round at either end, reflected so that no sample is skipped.
- TRIG (button and jack, ORed): its rising edge sends the head to the start of its direction. In BEAT what sounds crossfades over 2 ms (a raised cosine) into the source leading up to the new start, as one segment hands over to the next; in FREE the PV and OLA take the jump as they are, and the new start is heard N_pv/2 after the trigger (the engines trail the head, 7.8; 43 ms at 4096 and 48 kHz). Starting a FREE region on time would mean copying its first N_pv/2 samples while the PV fills; left as it is, since FREE is the textural mode. Menu `TRIG input behaviour`: **Trigger** (default) or **Gate**, where a one-shot plays only while TRIG is held (a 5 ms fade on release).
- The PLAY switch replaced a `Loop mode` menu with Independent and Sync to H. Those only differed when two heads ran at different directions or freezes from the polyphonic jacks; a ping-pong was the more useful third position.

### 7.4 Freeze

FREEZE input (a gate; a poly cable's channel 1), ORed with the FREEZE button (latching). Frozen, the head does not move; the engines keep synthesising from the same position.

### 7.5 Scrub (POS)

With the POS input patched the head stops moving by itself: the position is `s + V/10 · (e − s)` over the region [s, e). The effective stretch is how fast POS changes, the direction which way; REVERSE has no effect while scrubbing.

### 7.6 Phase vocoder (H)

Streaming, at variable speed, robust to freeze and scrub.

- Hann window N_pv (menu, default 4096), synthesis hop Hs = N_pv/4.
- At each synthesis hop, with the head at position p:
  1. analysis of two frames of the source: at p − Hs and at p;
  2. instantaneous frequency per bin from the phase difference between the two frames (unwrapped against the bin's own frequency);
  3. output phase: `φ_out += ω · Hs`;
  4. magnitude: that of the frame at p;
  5. pitch shift in the spectral domain, if ρ ≠ 1 (7.9);
  6. IFFT, synthesis window, overlap-add with normalisation.
- Why the frame behind p and not ahead of it: at 1x the head moves exactly Hs, so the phase advance applied is the one the input made between the two frames, and the output phase is the input's, for noise as much as for tones. With the frame at p + Hs every hop applies the next hop's advance: on steady tones nothing changes, but the non-stationary content of H gets scrambled (measured: MIX − input at −20 dB instead of −65 dB).
- Menu `PV phase`: **Standard** (default, chosen by ear; propagation per bin; after a jump of the head, and at 1x with no pitch shift, the phases are the source's own, or neighbouring bins would cancel from the jump on: up to 7 dB in BEAT), **Phase locked** (Laroche-Dolson identity phase locking: the bins in a peak's region keep their original phase relation to the peak), **Random** (random phases every frame, Paulstretch; meant for α > 8 with N_pv = 8192).
- Menu `Stereo phase`: **Linked** (default; propagation on the mid, each channel keeping its own phase offset from the mid) or **Independent**.
- FFT: pffft (the library behind `dsp::RealFFT`).

### 7.7 Overlap-add (P)

- Hann window N_ola (menu, default 512), synthesis hop N_ola/2.
- At each hop: read the source segment centred on p (with jitter), `N_ola · ρ` long, resampled to N_ola samples (Catmull-Rom; at ρ = 1 a straight copy), windowed, overlap-added. Resampling the grain is the pitch shift.
- Menu `OLA jitter`: **Off**, **Low** (±N_ola/4, default), **High** (±N_ola).
- Note: at α > 2 the OLA repeats transients (flams) and turns noisy tails grainy. It is expected, and it is what BEAT avoids.
- Note: grains meet at arbitrary phases, so a pure sine in P does not come out at the transposed frequency (at ρ = 2, 440 Hz comes out at about 815 Hz). On noise and transients the spectrum moves by the factor ρ (checked on the spectral centroid).

### 7.8 Alignment, direction

- Each frame (PV) or grain (OLA) is centred on the head and written starting at the current output sample: latency N_pv/2 and N_ola/2. P is delayed by `(N_pv − N_ola)/2` so that at 1x MIX ≈ the original delayed by N_pv/2.
- HIT, EOC and POS out are delayed by N_pv/2 too, so they come with the sound they mark (before, they led it by 43 ms). Menu `POS output (FREE)`: **With the sound** (default) or **With the head**, for driving another module's position without the delay. BEAT has no latency and delays nothing.
- REVERSE: a latching button and a gate input, XORed. A change of direction is immediate, with no reset of phase or overlap-add. In reverse the magnitudes of H follow the head backwards (slow attacks, abrupt endings); for P, menu `OLA reverse grains`: **On** (default, tape reversed) or **Off** (the sequence backwards, the grains forwards).

### 7.9 Pitch shift

- PITCH knob: −24..+24 semitones. PITCH input, 1 V/oct. `ρ = 2^(PITCH/12 + V)`, clamped to [1/4, 4], the same for both components. Menu `Pitch quantize`: **Off** / **Semitones**.
- H: with Phase locked, peak shifting (each peak region moved whole to `round(ρ · k_peak)`, its phase advanced at ρ times the peak's frequency); with Standard and Random, bin scaling.
- P: resampling the grain.
- No formant preservation.

### 7.10 Costs

PV stereo linked: 3 FFT + 2 IFFT per hop. Measured: 0.8% of a core at 48 kHz (linked), 1.3% (independent).

## 8. BEAT playback

MODE switch on the panel: **FREE** / **BEAT**. While the hits are not yet computed, or on a buffer with no attacks, BEAT behaves as FREE.

### 8.1 The time map

The loop [s, e) is divided into segments by the hits it holds: the boundaries are s, every attack o_i in (s, e), and e. A segment that starts on an attack has a **hit** (length h_i, 6.5) followed by its **tail**; the first segment, if s is not an attack, is all tail.

Each segment has a source span `[o_i, o_{i+1})` and a timeline span `[t_i, t_{i+1})`, from the targets (6.5; the same as the source without QUANT). With factor α the segment lasts `(t_{i+1} − t_i) · α` at the output: every attack falls exactly on `s + (t_i − s) · α`, the scaled grid, and the groove is kept, or straightened by QUANT. With `L_i = o_{i+1} − o_i` the source length and `D_i = (t_{i+1} − t_i) · α` the output length, inside the segment:

- **hit**: the first `min(h_i, D_i − 2 ms)` output samples are the hit copied sample for sample (`source = o_i + u`, with u the output sample counted from the start of the segment);
- **tail**: the rest. The source tail `[o_i + h_i, o_i + L_i)` fills the remaining output with the local factor `d_i = (D_i − h_i) / (L_i − h_i)`.

If α is so small that the segment's output is shorter than its hit, the hit is cut with a 2 ms fade: the speed asked for wins over keeping the hit whole.

### 8.2 The cursor

The playback state is a cursor (segment i, sample u). Every sample u += 1; when u reaches `D_i` (recomputed every sample, so STRETCH and CLOCK can be modulated) it moves to the next segment. The current source position `p(i, u)` comes from the map. The region closes as PLAY says: Loop goes back to the first segment, One-shot stops on the last (fading out over its last 2 ms, or holding), Ping-pong turns round there and plays the segments back in reverse order, each segment forwards.

### 8.3 The tails: Stretch or Natural

Three-position TAILS switch: **H**, **H+P** (default), **P**: which components have their tails stretched. The others ring out **naturally**.

- **Stretch**: the component follows the map; H in the phase vocoder at position `p(i, u)`, P in the overlap-add at the same position. This is "hits intact, tails stretched".
- **Natural**: the component is copied at 1x from `o_i + u`: the tail lasts as long as in the original. Slowed down, there is silence after the tail until the next hit, like a drummer playing slower; sped up, the tail is cut by the next hit. Either way the copy fades out over the 2 ms before the source reaches `o_{i+1}`, so the start of the next hit is not heard twice. Its gain is the lower of that fade and the segment's own end fade, so at 1x the two are one and the hand-over to the next hit is exact.

Example: TAILS on H with a drum loop slowed down: the ring of the toms and the kick lengthens, the hats and the snare stay dry.

### 8.4 Seams and latency

- During a hit the output is the copy of H and P (`level_H · H + level_P · P`, which at unit levels is the original). The PV and the OLA keep synthesising all the time, during the hit too, so that entering the tail their phases and overlap-add are already up to speed.
- The hand-over hit → tail is a 3 ms crossfade starting at `h_i`; tail → next hit a 2 ms one ending at the attack (which already has 1 ms of pre-roll), shaped as a raised cosine: a straight ramp leaves a kink at either end, which a slot looping on a held tone makes a click. Since H + P = original, and the PV and OLA up to speed reproduce the current position, the seam cannot be heard.
- **Zero latency**: the map is known ahead, so the PV is fed the position the map will give N_pv/2 samples later and the OLA the one N_ola/2 later. Their outputs then land on the right sample, and the copied hits and the tails line up without delaying anything. If STRETCH or CLOCK change, the prediction is off by a little for half a frame: an error of position, not a click.
- **Priming**: with no latency to hide behind, an engine that has just started would play an incomplete overlap for its first window. So on start and on switching into BEAT both engines run silently for one window on the source leading up to the start, and their first audible frame is complete.

### 8.5 The other controls in BEAT

- **REVERSE**: the segments are played in reverse order, each segment forwards (hit, then tail). It reverses the rhythm, not the sound.
- **FREEZE**: the cursor stops. Inside a stretched tail the PV and OLA hold that point; inside a hit or a natural tail the output goes over in 5 ms to the PV and OLA at the current position, and back to the copy on release.
- **POS**: scrubbing through the map: the voltage gives a fraction of the region's output, and from it the segment and u.
- **PITCH**: only on the stretched tails (H in the PV, P in the OLA). The hits and the natural tails stay as they are.
- **TRIG**: the cursor to the first segment (the last in reverse), after a 2 ms crossfade if something sounds: the old output fades out as the source leading up to the new start fades in, so the start lands on its own lead-in and not on silence (a straight cut on a held tone is a step; measured, 1200x the tone's own second difference, now below the loop's own seam); the engines are primed on the new start (8.4) so a stretched tail starts complete.
- **Retrigger** (menu `Playback > Retrigger (BEAT)`): **Choke** (default) as above, or **Overlap**: at the start of the crossfade, what plays becomes a copy voice reading the source on from where the cursor was (`source(k, u)`), as recorded (neither stretched nor transposed), fading in as the cursor's output fades out. Three copy voices besides the cursor, four in all. `Overlap end`: **at the slot's end** (the voice stops after the output samples its segment had left at this stretch, `outLen(k) − u`, or at the segment's source end if sooner) or **when its tail ends** (at the segment's source end, its natural length). `Voices full`: **Steal the oldest** (default; it fades out over 2 ms in a fourth slot) or **Ignore the new trigger** (a new slot from START still moves the region). A one-shot on the gate releases its voices when TRIG is let go; leaving BEAT clears them.
- **Change of slot** (menu `Playback`): a new slot or group picked while another plays comes in **at once**, **at the slice's end** (default), **at the region's end** or **on the next beat** of the clock (with no pulses for two periods, the slice's end). The engine keeps the old region and starts the choke 2 ms before the boundary, so the new start lands on the sample where the next segment would have (checked by `medulla_probe change`); on the beat it is 2 ms after the pulse, as after TRIG. Only the last pick counts, none while the display is being dragged over. Same first slot and another length: the cursor plays on if its segment is still in the region. TRIG, FREEZE and POS take it at once. A one-shot that ends takes it without starting it. Under a clock the pulse nearest to the start becomes beat 1.
- **EOC**: at every turn of the region (a wrap, a ping-pong's turn, a one-shot's end).
- **POS out**: the fraction of the region's output.

### 8.6 The HIT output

A 1 ms trigger at every hit played: in BEAT at the start of every segment that begins on an attack; in FREE when the H head passes an attack. Useful to play something else on the loop's hits.

### 8.7 Slots

The whole buffer, cut as in 6.5 (at the attacks, or on the grid), is a row of **slots**, the first starting at the buffer's start (before the first attack, if that is not at 0). The slots are cut over the whole buffer, so a slot never depends on the region.

- With SNAP on `slots`, START picks the first slot of the region and LEN how many: START's 0..1 is split in n equal steps (`floor(v · n)`, slot 1 at the left), LEN's too (1 slot at the left, n at the right). The region runs from the first slot's start to the last one's end, cut short past the last slot. The number of slots changes with the analysis, so the knobs' values are fractions and their tooltips say what they pick ("slot 3 of 16", "2 slots").
- The CVs, by the menu `START / LEN input, snapped`: **0..10 V across the slots** (default; added to the knob as `V/10`, so 0 V is the knob's own slot and slot 1 with the knob full left) or **1/12 V per slot** (`round(V · 12)` steps added to the knob's step). Clamped to the slots there are. The loop is no longer inside the CV's range: before, the SLOT knob's first step was "the loop", so a sequencer's 0 V played the whole buffer.
- **Click on the display**: picks the slot under the pointer (START on it, LEN one slot; with SNAP on `free`, its span as fractions); a **drag** picks the slots it crosses (with `free`, the stretch it covers). It turns the knobs, undone as one action. A click on the region already playing starts it again, as TRIG does.
- With SNAP on `slots`, a new first slot while playing starts the region from it, as a trigger does; while a one-shot waits, it only sets the region. LEN, or START on `free`, leaves the cursor where it is in the region.
- The region plays at the current stretch, pitch and TAILS. HIT fires as a slot starts.
- This replaced a SLOT knob that picked one slot as the region while START and END sat idle, and whose first step was the loop: two controls for one thing, one of them always dead.

## 9. CLOCK

CLOCK input, in both modes. Menu `Clock` for the pulses per beat: **1** (default), **2**, **4**, **24**.

- The period T is the mean of the last 4 intervals between rising edges. The tempo holds while the cable is in, for a clock of any slowness and for one that stops; the stretch goes back to the knob when the cable comes out. An interval over twice the mean (a stop, or a much slower clock) is left out and the mean starts again from the next; one under half of it starts the mean again at once.
- With the clock active, `α = beats_loop · T_beat / loop_duration · 2^round(STRETCH + V_stretch)`, where `beats_loop` is the loop's beat count from the source bpm (6.5), or from the menu `Loop beats`: **Auto** (default), 1, 2, 4, 8, 16, 32. The STRETCH knob becomes a multiplier in steps of x2: at 1x the loop lasts exactly its beats at the clock's tempo.
- Phase lock: the module counts the clock's beats from TRIG; the first pulse is beat 1. Only with PLAY on Loop: a one-shot or a ping-pong keeps its own time. At every expected turn of the loop (every `beats_loop · multiplier` beats, starting from beat 1) the cursor, unless it is already within 5 ms of the loop's start, is put back there. Between one turn and the next it runs free on the measured period.

## 10. Mix and outputs

- LEVEL H, LEVEL P: 0..2 (0..+6 dB), default 1. CV 0..10 V added (10 V = +1).
- MIX L/R = Σ level_k · component_k. In BEAT the copied hits are weighted per component too.
- The H and P outputs each carry their whole component (hit and tail) at unit level.
- With a mono buffer, the R (right) outputs repeat the left ones.
- POS, EOC and HIT are single channels (one head).

## 11. Recording

- REC button (toggle) and REC input. Menu `REC input`: **Gate** (default: records while the gate is high) or **Toggle**.
- A recording always starts at the beginning of the buffer and stops by itself at the maximum length.
- Channels: stereo if IN R is patched when it starts, otherwise mono.
- At the end of a recording: the buffer is marked **unsaved**, and analysed at once.
- Menu `Normalize`: **Off** (default) / **On**: peak to ±5 V after a recording or a load.

## 12. Files and persistence

### 12.1 The rule

Audio is never saved with the patch. The patch keeps only the path of the file the buffer belongs to.

- A buffer from a file: path saved, reloaded when the patch opens.
- An unsaved recording: lost when the patch closes; the display shows **UNSAVED**.
- `Save buffer as...`: the saved file becomes the buffer's path.

### 12.2 Loading

- Drag and drop on the module, and the menu's `Load audio...`. Formats: WAV, FLAC, MP3 (dr_wav, dr_flac, dr_mp3 in `src/medulla/dr/`).
- A file longer than the maximum length: cut, the display shows **TRUNCATED** for a few seconds.
- A file missing when the patch opens: EMPTY, **FILE MISSING** and the name; the path stays until CLEAR or a new load.

### 12.3 Saving and export

- `Save buffer as...`: the original, 32-bit float WAV.
- `Export stems...`: H and P unstretched, `<name>_H.wav` and `<name>_P.wav`.
- `Export stretched render...`: an offline render of one turn of the loop at the knob values (no CV, no freeze, in the current mode), `<name>_render.wav`, plus the stretched stems with `Include stretched stems`. With CLOCK patched it uses the stretch the clock gave at the moment of the request.

### 12.4 Patch JSON

```json
{
  "filePath": "/path/file.wav",
  "maxLength": 60,
  "recInputMode": "gate",
  "normalize": false,
  "fftSizeAnalysis": 4096,
  "stereoMask": "linked",
  "pvSize": 4096,
  "pvPhase": "standard",
  "stereoPhase": "linked",
  "olaSize": 512,
  "olaJitter": "low",
  "olaReverseGrains": true,
  "pitchQuantize": false,
  "oneShotEnd": "silence",
  "posOut": "sound",
  "retrigger": "choke",
  "voicesFull": "steal",
  "overlapEnd": "slot",
  "freezeSlices": false,
  "clockPpqn": 1,
  "loopBeats": 0,
  "slotSelect": "spread",
  "slotChange": "slice",
  "trigInput": "trigger",
  "freezeLatch": false,
  "reverseLatch": false,
  "renderStems": false
}
```

`loopBeats` 0 = Auto. `slotSelect` (START / LEN snapped) is `spread` or `semitone`, `slotChange` `now`, `slice`, `region` or `beat`, `trigInput` `trigger` or `gate`, `posOut` `sound` or `head`, `retrigger` `choke` or `overlap`, `voicesFull` `steal` or `ignore`, `overlapEnd` `slot` or `tail`. MODE, PLAY, TAILS, DIV, SNAP, the onset/grid switch and the menu sliders (H LEN, P LEN, BIAS) are parameters, saved by Rack.

## 13. Memory and limits

- Menu `Max length`: 15, 30, 45, 60 s (default 60), for the next recording or load.
- At 60 s, stereo, 48 kHz: about 23 MB per buffer; original + H + P ≈ 69 MB, plus a recording buffer and, during a new analysis, a second `Analysis`. The H and P components are shared between analyses that differ only in their hits. The hit list is negligible (a minute at 16 hits a second: under a thousand).
- A change of the engine's sample rate: RESAMPLE of the original, then a new analysis.

## 14. Panel

30HP, an 11-column grid at a 13.5 mm pitch.

| Row | Contents |
|---|---|
| display | waveform, H and P overlaid, hit markers, the region (brighter snapped to slots), the head; state, source bpm and beats, the slots of the region, SLICES FROZEN, file name. A click picks a slot, a drag a span |
| 1 | REC (button) and REC (jack), CLEAR · MODE (free / beat) · TAILS (h / h+p / p, its labels beside it) · on trimpots SENS, HOLD, BODY, QUANT, DIV · the onset / grid switch |
| 2 | STRETCH, START, LEN, SNAP (free / slots), FREEZE, REV, PITCH, TRIG (button with LED) · PLAY (pong / once / loop, its labels beside it) · the HRMN level trimpot and its CV |
| 3 | the CVs under their knobs (none under SNAP), the gates under FREEZE, REV and TRIG, POS under PLAY · the PERC level trimpot and its CV |
| last | IN L, IN R, CLOCK · outputs POS, EOC, HIT · HRMN L/R · PERC L/R · MIX L/R, each pair's badge named on its left edge, upright |

The slicing controls are trimpots with 2.0 mm labels (the smallest the panel rules allow): they are set once per buffer, and take half the room of a knob. The levels are trimpots with their CV beside them, one label for the pair.

| Control | Type | Range | Default | CV |
|---|---|---|---|---|
| REC | button with LED | | | REC |
| CLEAR | button | | | no |
| MODE | 2-position switch | Free / Beat | Free | no |
| H LEN | menu slider | 50..1000 ms | 200 ms | no |
| P LEN | menu slider | 100..4000 Hz | 500 Hz | no |
| BIAS | menu slider | −1..+1 | 0 | no |
| SENS | trimpot | 0..1 | 0.5 | no |
| HOLD | trimpot | 10..500 ms | 60 ms | no |
| BODY | trimpot | 10..200 ms | 60 ms | no |
| QUANT | trimpot | 0..1 | 0 | no |
| DIV | trimpot, 6 steps | 1 bar, 1/2, 1/4, 1/8, 1/16, 1/32 | 1/16 | no |
| onset / grid | 2-position switch | Onset / Grid | Onset | no |
| STRETCH | knob, log | 1/8x..32x | 1x | yes, 1 V/oct |
| START | knob | 0..1, or slot 1..n | 0 | yes |
| LEN | knob | 0..1, or 1..n slots | 1 | yes |
| SNAP | 2-position switch | Free / Slots | Free | no |
| FREEZE | latching button with LED | | off | FREEZE |
| REVERSE | latching button with LED | | off | REVERSE |
| PITCH | knob | −24..+24 st | 0 | yes, 1 V/oct |
| TAILS | 3-position switch | H / H+P / P | H+P | no |
| TRIG | button with LED (lit while playing) | | | TRIG |
| PLAY | 3-position switch | Loop / One-shot / Ping-pong | Loop | no |
| LEVEL H, LEVEL P | trimpot | 0..2 | 1 | yes |

Inputs: IN L, IN R, REC, FREEZE, REVERSE, PITCH, POS, STRETCH, START, LEN, CLOCK, TRIG, LEVEL H, LEVEL P, all mono (a poly cable's channel 1). Outputs: POS, EOC, HIT, H L/R, P L/R, MIX L/R.

## 15. Context menu

```
Load audio...
Save buffer as...
Export stems...
Export stretched render...
  └ Include stretched stems  [on/off]
Clear buffer
───
Max length            15 s / 30 s / 45 s / 60 s
REC input             Gate / Toggle
Normalize             Off / On
───
Analysis
  H length            [slider]
  P length            [slider]
  Bias                [slider]
  Freeze slices       [on/off]
  FFT size            2048 / 4096 / 8192
  Stereo mask         Linked (mid) / Independent
Stretch engine
  PV window           2048 / 4096 / 8192
  PV phase            Standard / Phase locked / Random
  Stereo phase        Linked / Independent
  OLA window          256 / 512 / 1024
  OLA jitter          Off / Low / High
  OLA reverse grains  On / Off
  Pitch quantize      Off / Semitones
Playback
  One-shot end        Silence / Hold
  Retrigger (BEAT)
    Mode              Choke / Overlap (4 voices)
    Voices full       Steal the oldest / Ignore the new trigger
    Overlap end       At the slot's end / When its tail ends
  Change of slot (BEAT)  At once / At the slice's end / At the region's end / On the next beat
  POS output (FREE)   With the sound / With the head
  TRIG input behaviour  Trigger / Gate
  START / LEN input, snapped  0..10 V across the slots / 1/12 V per slot
Clock
  Pulses per beat     1 / 2 / 4 / 24
  Loop beats          Auto / 1 / 2 / 4 / 8 / 16 / 32
```

## 16. Edge cases

- REC with a READY buffer: playback goes on with the previous buffer until the new analysis ends.
- REC during LOADING or ANALYZING: the analysis is cancelled, the recording starts.
- LOAD during RECORDING: ignored.
- A buffer shorter than 8192 samples: refused, **TOO SHORT**.
- BEAT on a buffer with no attacks (a drone): a single segment that is all tail, that is FREE.
- BEAT with the loop cutting a hit in half: the first segment is all tail; the cut hit is heard as a stretched tail.
- The module removed during a job: the destructor sets the cancellation and joins the worker.

## 17. Acceptance criteria

1. FREE, S = 1x, pitch 0: MIX − the delayed original < −30 dB (measured −64..−72 dB).
2. H + P = original (< −80 dB).
3. No allocation and no blocking lock in `process()`.
4. Analysis of 60 s stereo at 48 kHz in < 5 s.
5. Freeze on H without periodic clicks.
6. REVERSE at 1x with `OLA reverse grains` On: the envelope of the original reversed.
7. A change of direction without a click.
8. PITCH +12 on a 440 Hz sine: H at 880 Hz (±1 Hz), duration unchanged; on P the spectral centroid of a resonant noise multiplied by ρ (±5%).
9. Save and reopen: READY with the same parameters; an unsaved recording: EMPTY; a missing file: EMPTY with FILE MISSING.
10. A sample rate change during playback: a new analysis, no crash.
11. **Attacks**: on a synthetic loop of known hits (with tonal and noisy tails), every attack found within 2 ms of the true one, no false positives at the default SENS; source bpm within 1%.
12. **BEAT, grid**: at α = 0.75, 1.5 and 2, every hit at the output falls within 1 sample of `s + (o_i − s)·α`.
13. **BEAT, intact hits**: inside every hit the output matches the original at zero delay (error < −60 dB over the hit, fades excluded).
14. **BEAT, at 1x**: MIX matches the original (< −40 dB), with no latency.
15. **BEAT, Natural**: with TAILS on H and α = 2, P after its natural tail is silent until the next hit.
16. **BEAT, seams**: no click at the hit/tail joins on a test loop (the second difference within 2x that of the material).
17. **CLOCK**: with a 120 bpm clock and a 4-beat loop at 100 bpm, the loop lasts 2.000 s (±1 ms) and locks back on at every turn.
18. **HOLD**: pairs of hits 15 ms apart count as two at HOLD 10 ms and as one at HOLD 30 ms.
19. **Grid**: 8 beats in sixteenths cut into 32 slots exactly on the grid.
20. **QUANT**: on a loop played ±8 ms loose, at 100% every hit plays within 1 sample of its grid line (scaled by α); at 50% halfway.
21. **Slots**: on a slot, one-shot and one-shot on the gate are silent before the trigger, play the slot's hit as the input (< −60 dB), then are silent (after the slot, after the gate); a loop on a slot restarts 2 ms after the trigger and comes round after one slot. In FREE the head stays in the slot. Retriggers every 90 ms cycling slots: no second difference beyond the loop's own. A new slot every 137 ms on a held tone cut at every phase: copied, within 3x the tone's own second difference; through the engines, no rougher than the slot's own seam as it loops.
22. **PLAY**: Ping-pong turns at both ends of the region, in FREE (the head a quarter of the way back a quarter of a pass after the turn) and in BEAT (the segments back in reverse order); One-shot is silent until its trigger.
23. **Sync** (FREE, 1x): every HIT within 1 sample of its attack in the output, EOC at the wrap heard (n + N_pv/2), POS within 1 sample of the sound; with `POS output` on the head, POS within a sample of the head. At PV 4096 and 8192.
24. **START + LEN**: snapped, slots 6..8 are hits 5..8; the last slot and four is cut at the buffer's end; in BEAT a free START just short of a hit lands on it. Smoke: START by 1/12 V (+3 = slot 4), by 0..10 V (0 V slot 1, 5 V the middle), the knobs (slot 4, then slots 4-5), free full range = the buffer.
25. **Retrigger**: at 1x a trigger inside a hit: with Overlap the output after the crossfade is the restarted region plus that hit as recorded (< −60 dB), with Choke the region alone; at 1/2x a voice ends at its slot's end (Overlap end slot) or its segment's end (tail); five triggers 30 ms apart: Steal restarts five times with three copies at most, Ignore three; retriggers every 90 ms with Overlap no rougher at the triggers than elsewhere.
26. **Freeze slices**: frozen, DIV and a new separation leave the hits as they were; let go, DIV takes effect.

## 18. Open questions

- Formant preservation in the pitch shift of H.
- Warp markers to drag by hand on the display (Ableton's warp markers), to move a hit's target freely; QUANT covers the common case for now. They need a display that zooms horizontally (at 140 mm for 60 s a millimetre is 0.4 s), and markers saved with the patch and tied to the file.
- Filling slowed-down natural tails by looping them (forward or back and forth) and a fade per slice, after Ableton's Beats mode.
- In BEAT, pitch on the hits too (by resampling them), as an option.
