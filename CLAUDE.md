# forsitan modulare - project notes for Claude

A collection of independent VCV Rack modules. Latin names, OCR-A typography,
yellow-on-dark panels.

## Versioning

**`RELEASING.md` is the authoritative release procedure** - follow it when
cutting a release. The essentials:

- **Minor version** (`2.x.0`): bump when adding a new module
- **Patch version** (`2.x.y`): bump for fixes and enhancements to existing modules
- Keep `plugin.json` `"version"` in sync with the git tag, and update
  `CHANGELOG.md`
- Every documentation URL in `plugin.json` (`manualUrl` at plugin level, one
  per module, and `changelogUrl`, 34 in all) points at the **version's tag**,
  never a branch: the library serves whatever the installed build declares, so
  a branch URL shows a 2.9.0 user the manual for today's master. Never
  hand-edit them, run:

  ```
  python3 tools/release/sync_version.py         # rewrite URLs to v<version>
  python3 tools/release/sync_version.py --check # verify, nonzero if stale
  ```

- **Release order**: bump `"version"`, update `CHANGELOG.md`, run
  `sync_version.py`, commit, then tag *that* commit and **push the tag**.
  Until the tag is pushed all 26 links 404. The tag only matters once a
  version is published; local development needs nothing.
- After publishing, post the update comment on
  [VCVRack/library#681](https://github.com/VCVRack/library/issues/681) - the
  library builds from source, so a tag alone does not ship anything.

## Documentation structure

- **Never write "reverse engineering"** (or reverse-engineered, decompiled,
  disassembled) anywhere in the repo: docs, comments, commits, changelog.
  Call the study of an original "analysis" ("an analysis of the firmware",
  "the design as analysed"). This holds for every future module. Nor do
  firmware memory addresses or struct offsets (`0x080b8c68`, `+0x1f0`) go in
  comments or field names: name a value for what it does.
- `readme.md` carries the plugin overview: the module table with one-line
  descriptions, the tools table, the "about the names" Latin glossary, and the
  license - no full module documentation.
- Each module's full documentation lives in `doc/<slug>.md` (lowercase, e.g.
  `doc/alea.md`, `doc/mmcccxcix.md`), linked from the readme table.
- **Manuals are written in ASD-STE100 Simplified Technical English** (see
  Auditions for the style), without a line saying so. `doc/farrago.md` and
  `doc/locus.md` are the models. Older manuals are in normal English.
- `doc/experiments.md` is the exception: modules that were built, auditioned
  and *not* kept. They live on `exp/<name>` tags rather than branches, and
  that file records what they were and why they were dropped. Add an entry
  there (and mark the `ideas.md` entry in place) whenever one is archived.
- Each module entry in `plugin.json` has a `manualUrl` pointing to
  `https://github.com/gosub/forsitan-modulare/blob/v<version>/doc/<slug>.md`
  (tagged, see Versioning; `tools/release/sync_version.py` maintains them).
- `plugin.json` module `description`s are **one-line summaries**, as the SDK
  asks (`Model.hpp`: "A one-line summary of the module's purpose"). Rack shows
  the field as the module-browser hover tooltip and does not wrap it, so a
  long one stretches off screen. Keep under ~100 characters; the readme table
  may run a little longer, and behaviour details belong in `doc/<slug>.md`.
- When adding a module, do all of: create `src/<name>.cpp`, declare the model
  in `src/forsitan.hpp`, register it in `src/forsitan.cpp`, add the panel
  `res/<name>.svg`, add the `plugin.json` entry (with `manualUrl`), create
  `doc/<slug>.md`, and add the readme table row.

## Auditions

Every new module gets an **audition**: `test/audition/<slug>.md`, the pass a
human does by ear and eye. It is the companion to `make check`, not a copy of
it, and the split between them is the whole discipline.

- **If it yields a number, it is not an audition item.** It belongs in
  `test/smoke_<slug>` or `test/<slug>_probe measure`. A figure measured by
  hand is measured once, against whatever the build was that afternoon, and is
  wrong by the next commit - artifex carried a hand-measured "8x" that was
  -78 dB by the time anyone re-ran it. Automating section 4-7 of that audition
  cut 39 items to 13 and grew the harness from 96 checks to 115.
- **Keep it short.** An audition nobody finishes tests nothing. Prefer a
  dozen items per module over fifty; if a behaviour needs more than a few
  lines, it is more than one item, so split it rather than lengthen it.
- **Plain words over short ones.** Concise, but never at the expense of
  clarity: say what the listener will hear in everyday terms ("the pitch
  slides down an octave, two beats later back up", not "bending back and
  forth"). No internal names (onset, tap, contour, band-pass) unless the
  item explains them. If an item cannot say what to listen for, it is not
  ready.
- **Two lines per item: what to set, and what to expect** - including "this is
  not a fault" where a surprising behaviour is intended. No bug history, no
  DSP mechanism, no argument for the design. Concrete numbers to check against
  are welcome; explanations are not.
- **The section carries the setup, not the first item** - as code, in the
  section's own ```python block, with the items saying only what they change.
  Do not also describe it in prose: a **Start:** line beside a bench that
  builds the same thing is a second copy to keep in step, and the first to go
  quietly wrong. Where a number needs a human framing, comment the line it is
  on (`time=0.8333,  # +1.0x on the display`), so the note cannot drift from
  the value it explains.
- **Before deleting prose as duplicated, check the code reproduces it** - if it
  does not, the prose was the only copy. Deleting artifex's Start lines was
  safe nine times out of nine, but the same pass dropped a line in the bench
  section putting a scope on **out L**, and two items that say "watch the
  scope" then had none. A comment is not a substitute: it explains, it does
  not build.
- **Every item stands on its own.** The runner shows one item's text in
  Rack, without the file, and items are run on different days. So no item
  says "as 1.2", "from 1.5" or "see the note above": an item that needs a
  previous item's settings, actions or note repeats them in its own text
  (its code already rebuilds the bench).
- **Do not read back what the bench sets.** The code puts the knobs where
  they belong and the listener trusts it: "m> is at 32" is noise. An item
  starts from what is heard, then says what to turn and what changes.
- **Write the items in ASD-STE100 Simplified Technical English**: short
  sentences, one action each, imperative, plain approved words ("turn",
  "listen", "the sound becomes darker"), notes as "Note: ...". adest and
  fides were the first; an item the listener could not follow in the old
  style read at once in this one.
- **Every expectation is measured before the item is written, never during
  the audition.** Asking someone to listen for something nobody knows is
  audible wastes the pass: in adest and fides seven of thirty items were
  wrong or inaudible (a VaR knob at noon is its top, not its middle; a
  knob whose whole travel moved a sound 6 dB that sat 30 dB down; two
  levels compared across two Rack sessions). So, when writing an item,
  render its bench in a harness (`<slug>_probe`, `smoke_<slug>`, or a
  scratch program on the engine) and check that the change it describes
  is there and large enough to hear, in the direction it says. If it is
  not, fix the module or the item before anyone listens. Whether a change
  is audible is a measurement; only taste is left to the ear, and that is
  what **Decide -** items are for. A comparison is heard inside one item
  (soft then hard on the same note), not across two.
- Two kinds of item: plain ones, which are tests, and **Decide -** ones, open
  questions of taste resting on numbers the harness prints.
- `- [ ] N.N.N.` with 6-space continuation, wrapped at 80 columns. **Tick
  marks belong to the user**: anchor edits on the text without the checkbox,
  and never tick a box on their behalf.

### Running one

`tools/audition/audition.py` builds the item's bench as a patch and launches
Rack on it, with the item's text in a Notes module beside the rack:

```
python3 tools/audition/audition.py artifex --list
python3 tools/audition/audition.py artifex 3.8.6
python3 tools/audition/audition.py artifex 3.8.6 --dry-run   # print the patch
python3 tools/audition/audition.py artifex 3.8.6 --code      # print the bench
```

The bench is **Python, written in the audition itself**, beside the words it
belongs to, so the instruction and the setup cannot drift apart. Three levels
run in one namespace: the file's own ```python block is the bench every item
starts from, a section's block is what that mode sets up, and an item's code
is what it changes. An item's code is a one-line `code span` or an indented
```python fence.

```python
sine = vcv.module("VCO", freq=vcv.hz(220))
sine["sine"] >> fx["left"]
fx.set(fxmode="replayer", time=0.8333, amt="100%")
```

`tools/audition/vcv.py` is the whole surface:

- `vcv.module("VCO")` / `vcv.module("artifex")` - a bare name is matched
  against `src/*.cpp` and then against the model slugs in the portmap, so no
  list of other people's modules is kept here. Only a name that is not the
  slug needs saying, and there is one: Rack's browser calls
  `Core/AudioInterface2` "Audio 2".
- `a["port"] >> b["port"]` wires a jack to a jack; the left of `>>` is read as
  an output and the right as an input. `m["left", "right"]` is a group of that
  module's jacks and `p + q` gathers jacks from any modules, so `>>` takes a
  group on either side and wires N to N, or one to many:

  ```python
  fx["left", "right"] >> out["output 1", "output 2"]   # pairwise
  sine["sine"] >> fx["left"] + fx["right"]             # one to many
  ```

  Three into two raises. **Use `+`, not `&` or `|`**: those bind looser than
  `>>`, so `a >> b & c` means `(a >> b) & c` and never what it reads like, and
  `a >> b, c` is worse - it builds a tuple and drops the second cable
  silently. Both are refused with a message.
- **There is no module-to-module form** (`a >> b`): which jacks carry the audio
  is not something the library can know without a table of other people's
  modules, and a heuristic there guesses silently. An audition that repeats a
  wiring gives it a `def` in its own bench block instead.
- Patching an input that already has a cable **replaces** it, as dragging a
  cable into an occupied jack does, so an item can swap the sine for drums in
  one line. A module left with nothing patched to it is dropped from the rack.
- `m.set(amt="90%", fxmode="replayer")` sets knobs, `m.menu(filterDry=True)`
  sets context-menu state. Values take a number, a `"90%"`, or a
  `configSwitch` label.
- `vcv.module("libella", beside=pl)` makes an **expander**: it is laid out
  directly right of its host, where Rack links the two, and kept while the
  host is, though nothing is patched to it.
- `vcv.source("drums")` is a module declared in the local config - a sample
  player and its file.
- `p.unpatch()` pulls whatever is in an input out, for an item that is *about*
  an empty jack. Otherwise a module the audition stops using is dropped by
  itself: patching over a jack marks whatever fed it, and anything left
  feeding nothing goes. A module with an input and no output stays - that is
  a scope, or a second module under test, not litter.
- `vcv.hz(220)` is a frequency knob's value for a pitch, and
  `vcv.modulate(fx["free"], rate=0.05)` is an LFO through a **shut VCA** into
  a CV input. That last one is how a "sweep it slowly" item is written: a
  gesture by hand is neither repeatable nor describable, so the audition says
  "open the VCA" and the rate is written down.

**Nothing is addressed by index.** forsitan's own names come from
`src/<slug>.cpp` (`tools/audition/modspec.py` reads the enum for the index,
`configParam` for the range, `configSwitch` for the labels). Everyone else's
come from `tools/audition/portmap.json`, which `gen_portmap.py` records by
driving a real Rack through **limen** and asking `list_ports` / `list_params`:

```
python3 tools/audition/gen_portmap.py                       # the stock cast
python3 tools/audition/gen_portmap.py --add 4msCompany/BWAVP
```

Guessing an index is how you patch the wrong jack and then audition something
other than what the item says. The Fundamental VCO's frequency knob is param
**2**, and the VCA's audio input is port **2**; neither is the number you
would assume, and both were wrong here before the map was recorded. A name
that matches nothing, or matches two controls equally, raises.

Prefer **VCV Fundamental** for anything the bench needs around the module -
it ships with Rack, so the audition runs on any machine.

`test/audition/config.json` holds everything local to one machine - where Rack
is, the sound card, sample paths - and is **not tracked**. Copy
`config.example.json`. This is what keeps `~/dl/...` paths out of the repo
while still letting the runner launch anything.

**Any tool that starts Rack quits it through limen** (`{"cmd": "quit"}`) and
waits. Rack writes its autosave and settings on the way out, and these tools
run against the real user dir, so killing it damages the user's own state.

## Build

```
make                                      # build (RACK_DIR is set in .bashrc)
HOME=/home/gg/dl/audio/rackhome/ make install
cd ~/dl/audio/rack && HOME=/home/gg/dl/audio/rackhome/ ./Rack   # run Rack
```

- `make install` needs the fake `HOME` so Rack installs into
  `~/dl/audio/rackhome/.local/share/Rack2/plugins-lin-x64/` and the real home
  stays clean. Run Rack itself with the same fake `HOME` so it loads that plugin.
- Rack SDK is symlinked at `~/dl/audio/rack-sdk` → current SDK version.
- `make dist` packages `res/` and `LICENSE*` plus the built plugin.

## Module architecture

These are **independent modules** - there is no shared base class across
the collection. Each module is a self-contained `src/<name>.cpp`:

- `src/forsitan.hpp` declares `extern Model*` for each module.
- `src/forsitan.cpp` calls `p->addModel(...)` for each one in `init()`.
- `src/callback_button.hpp` is a small shared widget helper.

Expanders are pairs (pellicula + libella).

| slug | description | width |
|------|-------------|-------|
| alea | random module adder | 15.24mm (3HP) |
| interea | chord generator (quality, voicing, inversion, harmonize) | 50.8mm (10HP) |
| cumuli | accumulator with up/down gates and rates | 25.4mm (5HP) |
| deinde | quad cascading addressable attack-hold envelope | 40.64mm (8HP) |
| pavo | polyphonic stereo spreader (Splay Ugen) | 25.4mm (5HP) |
| limen | TCP+JSON Rack control interface | 15.24mm (3HP) |
| MMCCCXCIX | PT2399 delay chip emulation with feedback send/return | 50.8mm (10HP) |
| scando | scanned-synthesis oscillator (mass-spring string scanned into a wavetable) | 81.28mm (16HP) |
| pellicula | exploded 8-voice drum sampler (Pico DRUM engine; poly-normalled sample/pitch/decay/level matrix) | 111.76mm (22HP) |
| draen | drone synthesizer (two 37-engine banks: dronecaster ports + hyf originals; played from hz/amp, fading engine select, bank via context menu) | 40.64mm (8HP) |
| rete | feedback integrator network (8 leaky integrators, random 8×8 matrix, self-oscillating chaos) | 50.8mm (10HP) |
| ululo | feedback guitar (six comb strings + saturating amp in a howling loop, poly V/oct retuning) | 40.64mm (8HP) |
| tabes | disintegration looper (per-pass tape aging, overdub, splice restore, loop overlap, FX send/return) | 60.96mm (12HP) |
| lustro | scanned filter (scando string drives the band gains of a 16-band resonant filterbank) | 50.8mm (10HP) |
| bulla | inspired by Hordijk's Blippoo Box (two cross-modulating oscillators, two runglers, twin-peak filter) | 50.8mm (10HP) |
| perge | stereo dynamic sampler and multi-effect (dynamics-gated repeats, freeze, glitch/dimension, lofi/crush, reverb/smear, tilt filter; AC noises CONTINUA homage) | 101.6mm (20HP) |
| vorax | feedback drone synthesizer (Audrey II port: self-exciting Karplus-Strong loop, reverb, degrading tape echo) | 50.8mm (10HP) |
| textor | one-knob loop weaver (Fieldtone Weaver clone: 2s capture rewoven per knob move, 3 elements with gates) | 50.8mm (10HP) |
| imber | generative rain (Haiku-inspired: 8 players on a 2D field, drunk clocks, morphing clock/FX constellations, procedural sample bank with selectable root/scale) | 182.88mm (36HP) |
| sylla | random sample generator/player (imber's generator library as a standalone voice; 27 engines one per knob position, v1 legacy families in the menu; selectable root/scale) | 40.64mm (8HP) |
| guttur | chaotic resonator drone (Gutter Synthesis port: Duffing oscillator coupled through 2x24 resonant bandpass filters, 20 morphing factory banks) | 121.92mm (24HP) |
| vespae | Wasp filter (EDP Wasp / Doepfer A-124 emulation: CMOS-inverter SVF on a unipolar supply, simultaneous LP/BP/HP/notch + the A-124 LP-to-HP mix pot with CV, drive + supply-headroom grit, bias/hiss mod trimpots) | 60.96mm (12HP) |
| quadrare | patchable Walsh-Hadamard codec (16 sliders + 32 jacks onto the transform domain, size-zoomable window, keep/quant lossy stages, residual + per-coefficient component outs) | 162.56mm (32HP) |
| vestigia | stereo memory effect (endless tape loop, oblivion/remanence/sediment memory modes, block activity map + descriptor pool with integrity/wear, listen/breathe/dream recollection modes, similarity weighting, age degradation, modulated diffusion + crossfeed, protected feedback; all macro CV, MEMORY OUT, full context menu, 7 factory presets) | 132.08mm (26HP) |
| antrum | Erbe-Verb clone (4-line FDN, size 1-500ms, cyclic/ergodic/shimmer depth, absorb = diffusion+damping, reverse pre-delay, clock sync, energy CV out; 8 factory presets from the hardware manual) | 101.6mm (20HP) |
| caligo | Greyhole port (long modulated echo inside 3x4-deep nested allpass diffusers, 24 delay lines on prime lengths; spin = the rotator angle, drift, scatter, freeze, dissolve/tape, patchable feedback loop; 7 factory presets) | 121.92mm (24HP) |
| raucus | Big Muff Pi USA V3 (four transistor stages, feedback diode clipping solved into a table, tone stack as one biquad from a nodal analysis; added gain/bias trims, mids, diode menu, oversampling) | 50.8mm (10HP) |
| tundo | Basimilus Iteritas Alter clone (six tonal oscillators + noise, spread from harmonic to prime ratios, harm decay/amplitude staging, morph, infinite folder with pulse train; skin/liquid/metal, bass/alto/treble, per-knob attenuverter + CV, env out; engine on its own power-of-two clock through a ZOH) | 71.12mm (14HP) |
| cartilago | Gristleizer (one band-limited LFO of four shapes into a shunt-FET attenuator that never closes and ticks, or into a ZDF state-variable filter; depth past 100%, v/oct into the audio band for ring modulation, oversampled) | 60.96mm (12HP) |
| scrupea | chaotic bank inspired by Reaktor's Skrewell (8 voices of 2 levers, oscillator into a tuned feedback comb, all-to-all coupling chosen by the bars, 3 topologies, 64 bars in an edit area, 4 macros that map rather than offset) | 121.92mm (24HP) |
| gradus | stepped CV source, a discrete cumuli (8 rows of knob + add/jump switch + a plus and a minus trigger with buttons, into one running output; jumps beat adds and the last row in reading order wins; reset button + trig beats everything; clip knob for 0-10/±5/±10/none) | 60.96mm (12HP) |
| materiae | percussion from two square waves and the relation between them (5 crossfaded operators, A<->B feedback, GRID = the logic core rate as a knob, DIV as a subharmonic operand, resonant filter as the body, env 2 sweeping the operator; drone tap before the VCA, gain into a saturator) | 121.92mm (24HP) |
| aether | broken transmission line (Interstellar Radio: a synchronous V/F converter clocked by the carrier into a PLL clocked by the demodulator; three phase comparators, error comparator, both clocks in and out) | 71.12mm (14HP) |
| radix | chaotic 8-bit source (integer machine on its own clock; SRC x LAW x TABLE = 150 programs on stepped knobs with CV, BITS, GRIT, rungler CV out; label-free tilted panel with generated art, in the family of the Radical22) | 60.96mm (12HP) |
| olim | eight-head stereo delay (Time Machine clone: TIME/SPREAD/FEEDBACK, heads refade at 5 Hz, inverted loop normalised by the slider sum, nine lit sliders with the VCA expander built in, clock in power-of-two steps, Memory 20/60/150 s) | 121.92mm (24HP) |
| nodi | continuous-time sequencer (Discrete Map clone: eight RISE/OFF/FALL thresholds on X pick a stage, POS/LEN sliders, internal ramp normalled to X, crossings found inside the sample, polyBLEP steps with one sample of latency, poly X; A/B/C expander built in: group gates, threshold CV, sequential switch; setups, presets and transforms in the menu) | 121.92mm (24HP) |
| rubigo | digital percussion voice + generative sequencer (Metal Fetishist clone built from DaisySP blocks, knob laws measured against the hardware's Preset Book video: osc + noise/ext into LP/HP Svf, overdrive/decimator, clipping VCA, three AdEnv decays; SKIPS + STEP MOD random generators locked by STEPS, skipped steps hold the value; external clock ratios; effect / Mod assign menus; reasoned random from five archetypes, also on Ctrl-R) | 101.6mm (20HP) |
| spira | looper of grains (circles loop off the input line while it plays on; SPIRAL scales each lap, TAPE by speed or by cutting, FADE/TONE per first-lap length so inward spirals end in a pitch; laps are grains: SHAPE, SOFT, fwd/ping-pong/rev, JITTER; RATE/BIRTH + SKIPS (never the button), REACH, HOLD loops the last LINE s; 8 circles shown on an RGB ring over SPIRAL, brightness = level, colour = spiral; SPREAD a balance; MIX + circles LEVEL -12..+12 dB, output limited to 8 V or saturated (menu); TURN + V/oct outs, 8-channel poly, one per circle) | 132.08mm (26HP) |
| venefica | Bruxa + Strega Tones as a witchcraft module (triangle-core oscillator morphing tri/saw/pulse+sub/fold into a one-bit PT2399 model read at three golden-ratio taps, filter LP + absorb resonant HP per tap, decay to self-oscillation; the ritus, an envelope normalled to the six attenuverted CVs, with chaos; a round scrying glass drawn in code showing a symbol per quantised state: heavens/alchemy/runes from Noto (OFL), Behenian stars, Icelandic staves, Theban and Enochian traced from Commons (PD to CC BY-SA, credited in res/venefica/SOURCES.md), the 72 Goetia seals traced from public-domain scans, breathing with the sound, halo; Latin panel names, stages on a hexagram, controls orbiting it, outputs on bent badges, labels curved by tools/panels/gen_venefica_panel.py) | 132.08mm (26HP) |
| libella | pellicula's expander (stereo L/R, equal-power pan latched per hit: PAN scaled by SPREAD, mono = every voice, poly = channel N to voice N, unpatched voices fanned like pavo; poly EOC trigger/gate at sample end or decay below -60 dB; poly decay ENV; voices via src/pellicula_link.hpp; no title word, a balance drawn by tools/panels/gen_libella_panel.py) | 15.24mm (3HP) |
| medulla | HPSS stretch sampler (records or loads up to 60 s, wav/flac/mp3 via vendored dr_libs; median-filter HPSS into H/P on a worker thread, results swapped in through atomics, the worker the only thread that frees; playback: FREE: phase vocoder for H with frames at p - Hs and p so 1x is exact, grain OLA for P; BEAT: onsets (flux, sample-exact on the first difference's energy ratio, tempo in whole beats), hits copied on the scaled grid, tails stretched or natural per component, engines fed ahead by their latency so nothing is delayed; HOLD, onset/grid slicing, QUANT moves where hits play (not where they are cut); one head for H and P in both modes; the region is START + LEN, fractions or (SNAP) a first slot and a number of slots, cut over the whole buffer, picked by a click or a drag on the display too; PLAY loop/one-shot/ping-pong, TRIG button + jack (restart with a 2 ms crossfade into the new start's lead-in, plays a one-shot, Gate in the menu); BEAT Retrigger Choke or Overlap (three copy voices, steal or ignore); in FREE HIT/EOC/POS delayed by the PV latency to meet the sound; slicing on trimpots (BODY the hit length, DIV the grid), Freeze slices, H/P length and bias as menu sliders; CLOCK sets the stretch, HIT out; reverse, freeze, scrub, pitch, mono jacks; save/export stems/offline render; engine in src/medulla/, Rack side split into buffers/fileio/worker/display/menu headers, measured by test/medulla_probe) | 152.4mm (30HP) |
| fides | physically modelled piano, no samples (engine in src/fides/, Rack-free: 88 keys as sleeping modal string states, tabled hammer pulses per key mixed between neighbours, dampers, pedal with half pedal and sympathetic resonance, per-key knock and hiss, soundboard through a partitioned convolver; profiles fitted to recordings in res/fides/; a worker builds the piano per sample rate and swaps it in through atomics; V/oct exact, retuned at the strike; dynamics, brightness, noise, release, resonance, level; measured by test/fides_probe) | 40.64mm (8HP) |
| lusor | generative pianist (engine in src/lusor/, Rack-free: form > harmony per style of writing > left-hand figures / right-hand melody > performance rules with a time map anchored at phrase boundaries; sixteen styles of writing (nine of figure and melody; stride and blues on the same machinery; song, drift, pointillist, toccata and invention with generators of their own in own.hpp; song loops four chords and blues goes round twelve bars instead of cadencing), eleven performance styles; the module: a worker thread writes the phrase under the playhead and the next into preallocated blocks handed over by two lock-free queues and rewrites them from the same plan when a control moves, the scheduler changes over at the next bar line; external CLOCK at 1/2/4/24/48 PPQN or TEMPO, phrase ends on the pulse; poly V/OCT, GATE, VEL with pitch a sample before its gate and the longest-silent channel first, SUST pedal gate, EOP; a jack under every knob and switch but SEED (CV adds, 10 V the whole travel; ROOT and TEMPO V/oct, SCALE a gate); RUBATO, ARTIC and the loudness of ENERGY and BAL are applied by the scheduler as each note is struck, so they are heard at once; a display for style, performance and key; measured by test/lusor_probe and test/smoke_lusor) | 81.28mm (16HP) |
| farrago | strange multi-effect (engines in src/farrago/, Rack-free: ENGINE + VARIANT, MIX + four engine knobs, each with CV and attenuverter, HOLD button and gate; the dry path delayed by the engine's latency so MIX never combs; so far Wavesets (wavecycles cut at upward zero crossings, units of GROUP cycles at most 25 ms, repeated, omitted, reversed or swapped at a fixed 50 ms latency; per channel or linked from the menu; the cutting in wavecycle.hpp), Reform (each cycle reshaped, raised to a power, its negative halves moved on, or transposed inside its length), Fractal (miniature copies or harmonics of the unit laid over it, or its cycles averaged or replaced by the loudest), Splinter (a piece repeated shorter and quieter like a dropped ball, by HOLD or at attacks), Hover (an oscillator reading the buffer forward and back from a crossing, V/oct) and Header (encode in one format, decode as another: G.711 mu/A-law, byte swap, signed/unsigned, IMA ADPCM; the wrong path and the blend level-matched to the right one), and on a shared STFT (Hann, hop N/4, latency N from the FFT size menu; engines write magnitude and frequency per bin and keep the analysed phase where they move nothing) Accumulate (bands held until something louder arrives, DECAY, Shepard GLIDE, snap to semitones or a chord of ROOT at 1 V/oct) Fold (a band folded, inverted, shuffled in blocks or exaggerated; HOLD freezes), Arpeggiate (a band sweeping, or bins dealt into sets, with sustain; HOLD resets), Deja vu (each frame replaced by a louder similar one from 20 s of memory, analysed again from the audio), Imprint (HOLD learns curves A/B into 64 log bands saved with the patch via Engine::saveState; filter or gate), Sieve (loudest peaks or random blocks kept or dropped), Blur (drunk or weave walk among 2 s of frames above SPLIT), Waver (spectrum stretched to and fro, or warped, by its own swing or by CV) and Ringing (bands rung in changes by place notation: Plain Hunt, Plain Bob, Grandsire; HOLD rings rounds); the fade-in after a change waits for the new engine's latency; Bubbler (grains at chord notes stacking through a feedback delay), Plane (L/R as an XY point: polygon, fold, rotate or mirror; Hilbert pair on mono), Self FM (a delay read where the signal itself says) Loop hunter (envelope autocorrelation spread over blocks finds and loops the repeat) and Packets (CDP phasor: staggered copies, pitch sliding inside every packet); design doc/design/farrago.md, twenty engines; measured by test/farrago_probe) | 81.28mm (16HP) |
| locus | procedural field recording (engines in src/locus/, Rack-free, ports of Farnell's Designing Sound patches, compared against headless Pd renders by tools/locus/pd_render.py + compare.py: nineteen engines in four families, fluids (rain on six surfaces, water, surf), air and fire (wind, foliage, fire, thunder), animals (birds sung by Farnell's syrinx and frogs by his frog, call data from Snd's animals.scm via tools/locus/gen_birds.py plus our own species, insects with Kuramoto sync, buzz), city and machines (traffic, train, aircraft through a Doppler mover, footsteps, motor, machinery, fan, electric), and Scenes, seven places (urban, countryside, summer night, storm, rainy city, seaside, forest) made of the others as layers plus Traffic's emergency vehicle and a woodpecker; ENGINE + a small VARIANT under it, AMOUNT + four engine knobs, each with CV and attenuverter, knob names drawn in code and following the engine; every event placed with pan, ITD and a depth around a fixed nominal distance, no distance knob and no reverb; deterministic per seed, checked by test/locus_probe; panel over a traced woodcut, Clusius's oak branch of 1576, tools/panels/trace_plate.py locus + gen_locus_panel.py) | 81.28mm (16HP) |
| adest | coupled FM/RM voices into a self-levelling reverb (Paradox port, the Alchemy Lab firmware after Lazyfish's Reaktor ensemble h e i s h e r e; engine in src/adest/adest.hpp, bit-exact against the firmware's DSP file by test/adest_probe: 8 table sines, one bus, FM + RM + per-voice delay up to 3 s and soft clip; VaR/RnD per control, RnD a whole-number knob whose every new value draws two new seeds for its row, never on a patch or preset load, seeds in the patch; here? = 8 crossfed L/R line pairs, size^2 exponential spacing, asym, decay, one-pole HP/LP, per-line envelope divider; MIX chooses voices or the inputs into the reverb; lines reallocated by a worker on a sample rate change; the 16 firmware snapshots as presets; panel after the Azoth's tree of the planets by tools/panels/gen_adest_panel.py: a channel per branch, RnD trimpot and CV jack along it, VaR on the star at its tip with the planet's sign, the trunk the bus with MIX on it, inputs as roots, the reverb round a traced ouroboros, the Azoth's sun and moon traced either side) | 91.44mm (18HP) |

## limen module

`src/limen.cpp` is a control interface, not a sound module:

- TCP server on `localhost:7000` (default), newline-delimited JSON protocol.
- Started in `onAdd()`, stopped in `onRemove()` via `std::thread`.
- Port is configurable from the right-click context menu (7000/7001/7002/7777/8000).
- Green LED at y=64mm indicates listening state.
- Commands: `list_modules`, `get_module`, `get_module_info`, `list_params`,
  `set_param`, `list_cables`, and more - `hello` returns the full list.
- Client tools live in the separate repo
  [gosub/limen-tools](https://github.com/gosub/limen-tools), checked out at
  `~/box/prj/2026/limen-tools` (C `limen-cli.c` + Python `limen-cli.py`,
  binaries built by that repo's GitHub Actions).

## Panel structure

Panels are authored in Inkscape but must stay **NanoSVG-compatible** (Rack
renders with NanoSVG, which cannot draw `<text>` - titles and labels are
pre-baked `<path>` elements). Shared visual grammar:

- **Background** rect filling the panel (`#1a1a1a`).
- **Title**: module name in **OCR-A**, baked to SVG `<path>` (fill `#f9f9f9`),
  centered horizontally near the top, baseline at `3.5 + cap height`.
  **The title cap height is 3.2mm on every panel, whatever its width**
  (`TITLE_CAP_MM` in `tools/panel-editor/panel-editor.py`). Panel width is
  not a reason to shrink it; **lack of space is the only reason**, i.e. a
  panel whose topmost element or code-drawn display sits so high that a
  3.2mm title would crowd it. Override it per panel on the `@layout:begin`
  line:

  ```
  // @layout:begin imber 182.88 128.5 title=2.8
  ```

  Current overrides, both because something sits right under the title:
  `imber` (VON buttons at y=11, 1.25mm clear at 3.2mm) and `vestigia`
  (display band starting at y=9, 2.3mm clear). `pellicula` is generated by
  its own script (`tools/panels/gen_pellicula_panel.py`) and keeps its
  smaller title: its column headers start at y≈8.8.

  A title level with the screws has to fit *between* them, and on a narrow
  panel a long name does not: at 3.2mm "viginti" is 22.8mm wide against the
  16.4mm an 8HP panel leaves. The fix is not a smaller title but a lower one.
  `titley=` moves the baseline down, and a title whose top clears the screw
  band (y=6.1) is measured against the full panel width instead:

  ```
  // @layout:begin viginti 40.64 128.5 titley=10.0
  ```

  `viginti` is the one panel using it. A long name with no `titley` still
  shrinks automatically to clear the screw zones (only MMCCCXCIX does now,
  `title_metrics` in `panel-editor.py` handles both cases, and
  `panel_audit.py` reads the same function).
- **forsitan logo** at the bottom, centered horizontally (`width/2`,
  y=122.5mm - see bulla/vorax/textor): a rounded-rect "domino" with a
  divider line and four dots, stroked/filled in the accent yellow
  `#ffd500`. Never tuck it in a corner. On 2HP and 3HP panels it is rotated
  90°: `upright` on the logo's `@elem` line (libella).
- **Input labels**: plain OCR-A text, light grey (`#e5e5e5`).
- **Output labels**: OCR-A text in dark (`#1a1a1a`) sitting on a yellow
  (`#ffd500`) badge. A group badge can carry its name turned on its left
  edge, read from the bottom up: `upright` on the label's `@elem` line
  (medulla), which saves the row of names above the badges.
- **Indicator LEDs** drawn as dark circles (`fill #333333`, `stroke #555555`).
- **Screws** at the four standard VCV corners.
- Canonical sizes: panel height 128.5mm; widths are multiples of 1HP = 5.08mm
  (narrowest module is 15.24mm / 3HP).
- `res/palette.svg` holds the reference swatches.

## Panel design principles

When laying out a panel (by hand or generated), follow these rules:

- **Symmetry**: center single elements on the panel's vertical midline
  (`width/2`); place paired elements (L/R outputs, dual knobs) at equal
  offsets from it. Prefer mirrored left/right columns over ragged placement.
- **Balance**: distribute visual weight evenly left/right and top/bottom.
  Big knobs are heavy, jacks and labels light - offset a large control on one
  side with a group of smaller ones on the other. Don't crowd everything into
  the top half; keep roughly even vertical density, and don't leave dead
  bands taller than ~15mm unless intentional breathing room around the title
  or logo.
- **No overlap**: no two element bounding boxes may intersect - knobs, jacks,
  buttons, LEDs, labels, badges, title, logo, and the 4 screw zones
  (~8×8mm at each corner). Use real widget sizes, measured from the
  ComponentLibrary SVG viewBoxes (Rogan2P ≈ 12.7mm ⌀,
  RoundBlackKnob 9.6mm ⌀, RoundBigBlackKnob 15.24mm ⌀,
  RoundHugeBlackKnob 18.24mm ⌀, PJ301M jack 8.0mm ⌀, TL1105 5.2mm ⌀,
  SmallLight 2mm ⌀, CKSS switch ≈ 4×10mm) and keep ≥1.5mm clearance between
  edges, ≥1mm between a label and the element it names.
- **Label offsets**: place a label's baseline at a fixed offset below its
  control's center - jack +7.5mm, RoundBlackKnob +8.5mm,
  RoundBigBlackKnob +11.5mm, TL1105 button +7mm. A section label naming a
  group of controls sits *below* the group. OCR-A is wide: ~2.1mm advance
  per character at 2.2mm cap height.
- **Knob / CV / attenuverter triangle**: when a knob has both a CV input
  and a trimpot attenuverter, do not stack the two small elements in two
  rows under it. Put them side by side on **one** row below the knob -
  trimpot left of the knob's centre line, CV jack right of it - so knob,
  trimpot and jack form a triangle, with the knob's own label between them.
  Canonical offsets from the knob centre `(x, y)`, as first used on caligo:
  trimpot `(x − 5, …)`, jack `(x + 4.5, …)`. The row's `y` **follows the
  label, not the knob**: it sits far enough down that the trimpot's top edge
  clears the label baseline by ~4mm, which is `y + 18` under a
  `RoundBigBlackKnob` (label at +11.5) and `y + 15` under a `RoundBlackKnob`
  (label at +8.5). Using one offset for both knob sizes is the mistake to
  avoid - it makes the big-knob rows visibly tighter than the small-knob
  ones on the same panel. Tighten the horizontal spread when the column
  pitch is narrow (tundo runs `± 4.35` on a 17.4mm pitch), but keep ≥1.5mm
  between the trimpot and its own jack *and* between that jack and the next
  column's trimpot - with real radii those two gaps are what a narrow pitch
  runs out of first. Stack them vertically only when the panel genuinely has
  no room for the triangle. The row it replaces is free space: redistribute
  it over the whole panel rather than leaving one fat dead band, and check
  that the bands between control rows come out equal.
  Modules following this: caligo, antrum, tundo, guttur, scrupea.
- **LEDs**: never free-floating. An output-level LED sits 2mm inset from
  the top-right corner of its output badge (box center +5,−5 - see
  scando). A stereo output pair always gets one level LED per badge -
  both L and R, never just one of the two. An LED for a non-jack
  control sits at that control's top-right corner. Whatever it sits on,
  it must clear that element's edge by **≥0.5mm** (`panel_audit.py`
  enforces this; the canonical offsets are +5.00/−3.00 from a jack
  centre, which clears by 0.82, and the control's own corner otherwise).
- **Stereo output labels**: when the badge labels are just the channel
  letters, write them uppercase - `L` and `R`, not `l` / `r`.
- **Readability**: every jack and control gets a label; labels sit
  consistently (below jacks/knobs unless space forces otherwise), at ≥2.0mm
  cap height, never split across an element. Output badges must fully
  contain their text with ~1mm padding. Verify label widths with
  `tools/typography/measure_text.py` before placing.
- **Verification**: after any layout work run
  `~/dl/audio/fonttools-venv/bin/python tools/panel-editor/panel_audit.py src/<mod>.cpp`.
  It checks all of the above with true circle geometry and real OCR-A
  text widths, and exits nonzero on violations (no args = all @layout
  modules).
- **Alignment & grouping**: snap centers to a coarse grid (whole or half
  mm); align related elements on shared rows/columns. Group by function
  (control + its CV jack + label as one cluster) and separate groups with
  more space than within them. Signal flow reads top→bottom: title, then
  controls/inputs, outputs near the bottom, logo last.
- **Consistency**: repeat spacing rhythms (equal row pitch for jack rows),
  reuse the shared grammar above, and match the look of existing panels in
  `res/` before inventing a new arrangement.

## Color palette

| Role               | Value     |
|--------------------|-----------|
| Background         | `#1a1a1a` |
| Title text         | `#f9f9f9` |
| Input labels       | `#e5e5e5` |
| Accent (logo, badges) | `#ffd500` |
| Output label text (on badge) | `#1a1a1a` |

## Typography & SVG title generation

The panel font is **OCR-A** (`~/dl/audio/ocr-a/OCR-A Regular/OCR-A Regular.otf`;
source archive `~/dl/ocr-a-regular.zip`). It is not installed system-wide.

Two helpers live in `tools/typography/` (they need `fonttools` +
`booleanOperations`; use the venv at `~/dl/audio/fonttools-venv`, never a
global pip install):

- **`tools/typography/gen_title_paths.py`** - bakes text into NanoSVG-safe `<path>`
  elements. It runs a union boolean op per glyph so inner contours (holes)
  render correctly under NanoSVG's even-odd fill. Pass the OCR-A `.otf` as
  `--bold` and use `:bold` segments (forsitan is single-weight):

  ```
  ~/dl/audio/fonttools-venv/bin/python tools/typography/gen_title_paths.py \
      --bold "$HOME/dl/audio/ocr-a/OCR-A Regular/OCR-A Regular.otf" \
      --titles "alea:bold" \
      --panel-width 15.24 \
      --cap-height 2.5 \
      --baseline 11 \
      --color "#f9f9f9"
  ```

  `--panel-width` is used to center the output; for an output-label badge pass
  the badge width and wrap the result in a `<g transform="translate(badge_x,0)">`,
  with `--color "#1a1a1a"`.

- **`tools/typography/measure_text.py`** - reports advance width (mm) of strings at a given
  cap height, for laying out labels and sizing badges:

  ```
  ~/dl/audio/fonttools-venv/bin/python tools/typography/measure_text.py \
      --font "$HOME/dl/audio/ocr-a/OCR-A Regular/OCR-A Regular.otf" \
      --cap-height 2.5 alea limen
  ```

## Tools

- `tools/panel-editor/` - browser-based drag-and-drop panel layout editor
  (`panel-editor.py`). On save it regenerates the panel SVG, auto-finding the
  OCR-A font and a fonttools venv from the same candidate paths above.
- `tools/typography/` - `gen_title_paths.py`, `measure_text.py`; see
  Typography above.
- `tools/panels/` - `gen_radix_panel.py`, generates `res/radix.svg` (the
  label-free panel: branching art from a fixed seed, discs under the
  controls, read from the `@layout` block; its `svg=` header makes the panel
  editor rerun it on save), `gen_rubigo_panel.py`, the standard panel plus
  leaders from the destination switch to its three labels (same `svg=`
  hook), `gen_spira_panel.py`, the standard panel over a faint nautilus
  cross-section (a log spiral growing threefold per whorl, septa, siphuncle;
  its `svg=` header makes the editor rerun it on save),
  `gen_locus_panel.py`, the standard panel over Clusius's "Robur III"
  woodcut (1576, traced into `locus_plate.svg` by `trace_plate.py locus`;
  same `svg=` hook, it only reads the traced plate),
  `gen_libella_panel.py`, the standard panel with a small leaning balance
  in place of the title (`notitle`, same `svg=` hook),
  `gen_venefica_panel.py`, the standard panel over an engraved hexagram,
  the spokes and the glass's rim (same `svg=` hook; the glass itself is
  drawn in code at the centre both files name), `gen_venefica_symbols.py`,
  which writes `res/venefica/`, one `<family>.svgs` per family (an SVG
  document a line, line N + 1 = symbol N): Noto glyph outlines and the
  Goetia seals fetched from Wikimedia Commons and traced with potrace (pass
  `--potrace "nix shell --extra-experimental-features 'nix-command flakes'
  nixpkgs#potrace --command potrace"`; it checks every seal is public
  domain),
  `gen_farrago_panel.py`, the standard panel over a traced botanical plate
  (same `svg=` hook), `gen_adest_panel.py`, the standard panel over a tree
  of the planets drawn in code through the controls, with three traced
  figures placed on it (same `svg=` hook; it only reads
  `tools/panels/adest_{sun,moon,ouroboros}.svg` and the planets' signs in
  `res/venefica/heavens.svgs`), and `trace_plate.py <plate>`, which fetches a
  public-domain plate from Commons (licence checked), masks (rectangles
  painted out, or an ellipse kept), thresholds,
  potraces and thins it into `tools/panels/<plate>_plate.svg` (pass
  `--potrace` as for the symbols above; a plate with `upscale` is enlarged
  before the threshold, and adest's figures are each traced into a box of
  their own), and
  `gen_pellicula_panel.py`, generates `res/pellicula.svg`
  (background art for the matrix panel; widgets are placed in code).
- `tools/release/` - `sync_version.py`, repoints every `manualUrl` /
  `changelogUrl` in `plugin.json` at the current `"version"` tag and checks it
  against the newest `CHANGELOG.md` heading. `--check` is the tag-day gate;
  see `RELEASING.md`. Alongside it `check_tags.py` validates every module's
  `tags` against Rack's own list (cached in `rack_tags.txt`, `--fetch` to
  refresh): the library rejects unknown tags *after* you push the tag, which
  is an expensive way to find out. Plus two image generators, so nothing in `img/` is ever
  made by hand:

  - `gen_screenshots.py` - the per-module panel images:

    ```
    python3 tools/release/gen_screenshots.py            # every module
    python3 tools/release/gen_screenshots.py alea draen # only these
    ```

    It drives Rack's own `-t <zoom>` screenshot mode against a throwaway user
    dir holding this plugin alone (the built `plugin.so` straight out of the
    source tree), then scales each panel to 600px tall with ImageMagick. The
    crop is exact by construction. What it renders is the module-browser
    preview: knobs at their defaults and no engine behind the panel, so
    displays that draw live state come out empty.

  - `gen_collection.py` - `img/forsitan-modulare.png`, the whole lineup:

    ```
    python3 tools/release/gen_collection.py --dry-run   # print the layout only
    python3 tools/release/gen_collection.py             # lay out and capture
    ```

    It starts Rack on `patches/limen.vcv` against a throwaway user dir like
    the above (with the tips dialog and CPU meter turned off), adds every
    module through **limen**, measures each one's HP from the protocol,
    splits them into rows with a dynamic program that minimises the widest
    row, and moves them into place - the row count is whichever best matches
    the screen's aspect ratio (three rows of ~113 HP for the 338 HP of
    modules on a 1920x1200 screen). Then fullscreen, zoom to fit, and
    `grim`. **It needs limen protocol 2** (`move_module`), so the installed
    plugin must be built from a tree that has it.
- `tools/presets/` - `gen_presets.py` writes `presets/scrupea/*.vcvm`,
  `gen_gradus_presets.py` writes `presets/gradus/*.vcvm` (stated in volts,
  converted through the square-law knob), `gen_rubigo_presets.py` writes
  `presets/rubigo/*.vcvm`, `gen_spira_presets.py` writes `presets/spira/*.vcvm`
  (stated in seconds, ratios and Hz, converted through the knob laws), `gen_adest_presets.py` writes `presets/adest/*.vcvm` (the
  Paradox firmware's 16 snapshots, MIT, read from the table in
  `src/adest/adest.hpp`, seeds in the preset data) (the manual's recipes; none is a Preset Book
  setting, those are Body Synths' content), and
  `skrewell_to_scrupea.py` converts the snapshots in a Reaktor ensemble **the
  user supplies** into the same format. No snapshot data is checked in: the
  factory snapshots are Native Instruments' content, names included, so the
  converter ships and their presets do not. Ours are written from the
  *statistics* of the factory banks, which the generator documents.
  `test/scrupea_probe preset presets/scrupea/*.vcvm` measures them.
- `tools/patches/` - `gen_patches.py`, generates `patches/*.vcv`. A `.vcv` is a
  zstd-compressed tar of `./patch.json` + an empty `./modules/`. Currently
  builds `patches/limen.vcv` (one limen module, `serverEnabled` on) so
  `./Rack patches/limen.vcv` launches straight into a controllable state.
  Regenerate after edits: `python3 tools/patches/gen_patches.py` (needs `tar` + `zstd`).
