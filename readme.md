# forsitan modulare

A collection of VCV Rack modules.

![forsitan-modulare build](https://github.com/gosub/forsitan-modulare/workflows/forsitan-modulare%20build/badge.svg)

![forsitan modulare](img/forsitan-modulare.png)

## Modules

| module | description |
|--------|-------------|
| [alea](doc/alea.md) | Add a random module to your rack |
| [interea](doc/interea.md) | Chord generator from a V/Oct input, with quality, voicing and inversion |
| [cumuli](doc/cumuli.md) | Accumulator with up/down gates and rates |
| [deinde](doc/deinde.md) | Quad cascading addressable attack-hold envelope |
| [pavo](doc/pavo.md) | Polyphonic stereo spreader (Splay UGen) |
| [limen](doc/limen.md) | TCP+JSON control interface for VCV Rack |
| [MMCCCXCIX](doc/mmcccxcix.md) | PT2399 delay chip emulation with feedback send/return loop |
| [scando](doc/scando.md) | Scanned-synthesis oscillator (vibrating mass-spring string, scanned into a wavetable) |
| [pellicula](doc/pellicula.md) | Exploded 8-voice drum sampler: a knob + CV per voice for sample, pitch, decay and level |
| [dræn](doc/draen.md) | Drone synthesizer: two banks of 37 drones (the dronecaster set and an original hyf set), played from hz + amp |
| [rete](doc/rete.md) | Feedback integrator network: 8 nodes in a random mixing matrix, self-oscillating chaos |
| [ululo](doc/ululo.md) | Feedback guitar: six comb strings against a saturating amp in a howling loop |
| [tabes](doc/tabes.md) | Disintegration looper: the tape loop degrades a little more on every pass |
| [lustro](doc/lustro.md) | Scanned filter: scando's mass-spring string plays the band gains of a 16-band resonant filterbank |
| [bulla](doc/bulla.md) | Inspired by Rob Hordijk's Blippoo Box: cross-modulating oscillators, runglers and a twin-peak filter |
| [perge](doc/perge.md) | Stereo dynamic sampler and multi-effect: dynamics-driven repeats, freeze, glitch and layered dimension (AC noises CONTINUA homage) |
| [vorax](doc/vorax.md) | Feedback drone synthesizer: a Karplus-Strong string self-excited by a feedback loop, with degrading tape echo (Audrey II port) |
| [textor](doc/textor.md) | One-knob loop weaver: two seconds of sound rewoven into ever-new loops (Fieldtone Weaver clone) |
| [imber](doc/imber.md) | Generative rain: 8 sample players on a 2D field where position is routing, everything synthesized from nothing (Haiku-inspired) |
| [sylla](doc/sylla.md) | Random sample generator/player: ever-new procedural samples from 27 selectable engines, in any root and scale (imber's little voice) |
| [guttur](doc/guttur.md) | Chaotic resonator drone: a Duffing oscillator coupled through two banks of 24 resonant filters (Gutter Synthesis port) |
| [vespae](doc/vespae.md) | Wasp filter: the EDP Wasp / Doepfer A-124, dirty because its state-variable core is built from CMOS inverters on one unipolar supply |
| [quadrare](doc/quadrare.md) | Walsh-Hadamard codec: sixteen sliders and thirty-two jacks onto the transform domain itself, with the lossy stages of a real codec |
| [vestigia](doc/vestigia.md) | Stereo memory effect: an endless tape loop under three memory modes, with fragments that degrade each time they return |
| [antrum](doc/antrum.md) | Feedback delay network reverb: a space that runs from a coffin to the heavens, every parameter voltage-controlled (Erbe-Verb clone) |
| [caligo](doc/caligo.md) | Greyhole: a long modulated echo inside a nested allpass diffuser, so every repeat comes back smeared further than the last, with the feedback loop broken out to jacks (Julian Parker's Greyhole) |
| [raucus](doc/raucus.md) | Big Muff Pi: four transistor stages, feedback diode clipping solved rather than limited, and the passive tone stack's notch where it belongs |
| [tundo](doc/tundo.md) | Parameterized digital drum voice: six additive oscillators, morphing waves, prime-series spread and an infinite folder (Basimilus Iteritas Alter clone) |
| [cartilago](doc/cartilago.md) | Gristleizer: one LFO into a FET attenuator that never quite closes, or into a swept filter; ticks like the hardware and ring-modulates at audio rate |
| [scrupea](doc/scrupea.md) | Sixteen oscillators into tuned feedback combs, each modulated by whichever of them you point it at; one knob decides whether it drones or shatters (inspired by Reaktor's Skrewell) |
| [viginti](doc/viginti.md) | MS-20 lowpass: the KORG35 Rev.2 circuit solved as the nonlinear system it is, so the resonance itself distorts and collapses with level |
| [gradus](doc/gradus.md) | Eight triggered steps into one CV: each row's knob steps the output up or down, or jumps it to plus or minus that value |
| [materiae](doc/materiae.md) | Percussion from two square waves and the relationship between them: logic operators, bidirectional feedback, a tuneable digital grid and a ringing filter for a body |
| [aether](doc/aether.md) | A faulty transmission line: a synchronous converter turns audio into a pulse train on one clock and a phase-locked loop recovers it on another, so the two clocks disagreeing is the sound |
| [vates](doc/vates.md) | Stereo sample player over banks it generates itself: modulate which sample plays and the rhythm falls out, with a reversing envelope, a filter and FX, an LFO and a 16-step pattern generator |
| [artifex](doc/artifex.md) | Nine stereo effects - delay, flanger, freezer, panner, crusher, slicer, pitcher, replayer, shifter - sharing one filtered feedback loop, with a stereo detune, an envelope follower, an LFO and the same 16-step pattern generator |
| [radix](doc/radix.md) | Chaotic 8-bit source on its own clock: where the modulator comes from, how it bends the accumulator and how the result is read, 150 programs on three stepped knobs with CV, on a label-free panel (in the family of the Radical22) |
| [olim](doc/olim.md) | Eight-head stereo delay over up to 150 s of memory: TIME places the last head, SPREAD crowds the rest toward now or then, nine lit sliders with a VCA each, feedback from sound on sound to a howl (Time Machine clone, VCA expander built in) |
| [nodi](doc/nodi.md) | Continuous-time sequencer: eight rising or falling thresholds on a moving voltage X pick one of eight stages, so the lower sliders place steps in time, map a melody onto an LFO or quantize a random voltage; a graphic VCO or waveshaper at audio rate (Discrete Map clone, A / B / C Expander built in) |
| [rubigo](doc/rubigo.md) | Digital percussion voice played by its own random sequencer: two generators decide which steps fire and what each one carries, and one knob locks what you hear into a loop and regenerates it piece by piece (Metal Fetishist clone) |
| [spira](doc/spira.md) | Looper of grains: short circles loop off the input while it plays on, and each turn can shrink or grow, speed up or slow down, fade, darken, pluck or swell, so a circle becomes a spiral; inward spirals end in a pitch |
| [venefica](doc/venefica.md) | A witch's instrument: an oscillator poured into a crushed PT2399 delay with filters inside its loop (Make Noise's Bruxa fed by the Strega Tones), an envelope normalled to every stage, and a scrying glass that shows a rune, a sigil or a seal of the Goetia for each state of the work |
| [libella](doc/libella.md) | pellicula's expander: a stereo mix with each voice's pan latched at the hit, spread like pavo when unpatched, plus a poly end-of-cycle trigger or gate and a poly decay envelope |
| [medulla](doc/medulla.md) | Records or loads up to a minute of audio and splits it into its tonal part and its noisy and percussive part, then plays the two back stretched, reversed or transposed, each through the engine that suits it; in BEAT mode the hits of a loop stay intact on the new tempo's grid and only the tails between them stretch, or ring out at their own length, with a clock to set the tempo, and the loop can be played back slice by slice |
| [fides](doc/fides.md) | Physically modelled piano: 88 keys as string states, a simulated hammer, dampers, the pedal with sympathetic resonance, a soundboard; no samples |
| [lusor](doc/lusor.md) | A generative pianist: it writes phrases for two hands in sixteen styles, from chorale to blues and from toccata to ambient drift, and plays them in eleven manners with timing, loudness and pedal as polyphonic pitch, gate and velocity for a piano or any other voice; you steer how it plays (density, energy, rubato, register, key), not which notes |
| [farrago](doc/farrago.md) | A hodgepodge of strange effects behind one set of knobs: wavecycle surgery after Wishart and CDP (repeat, omit, reverse, shuffle, reshape, fold into itself, bounce, hover as an oscillator), the wrong header after SoundHack (a sound encoded in one format and read as another), grains stacking at chord notes, the stereo pair as a point turned and folded, a delay read where the signal says, a loop found by listening for repeats, copies sliding in pitch packet by packet, spectral processes after CDP and SoundHack (accumulation, folding, arpeggios, self-similarity, learned filters, sieves, blur, stretching, bands rung in changes like church bells); MIX keeps dry and wet aligned whatever the engine's latency |
| [locus](doc/locus.md) | A field recording in a box: nineteen engines ported from Farnell's *Designing Sound* patches and seven scenes made of them, from rain on six surfaces, surf, wind, leaves, fire and thunder to birds, insects and frogs, traffic, trains, aircraft, footsteps, motors, machinery, fans and mains hum, every event placed in the stereo field |
| [adest](doc/adest.md) | Eight sine voices modulating one another through one shared bus, each with a delay in its send, into eight crossfed delay lines that each level themselves: nothing to play, a self-made drone or churn, or a reverb for your own audio (Paradox port, after the Reaktor ensemble h e i s h e r e) |

## Tools

| tool | description |
|------|-------------|
| [limen-tools](https://github.com/gosub/limen-tools) | limen clients (separate repo) - Go CLI and MCP server, plus a Python library; prebuilt binaries on releases |
| [tools/panel-editor/](tools/panel-editor/) | Browser-based drag-and-drop panel layout editor |

## Controlling Rack externally (limen)

The [limen](doc/limen.md) module runs a small TCP server speaking newline-delimited JSON, so external tools can drive Rack: list/add/remove modules and cables, get/set parameters, and control the window (fullscreen, zoom-to-fit, quit). It is built for **automation and scripting**, **LLM tools** that build patches programmatically, and **alternative interfaces**.

Quickstart:

1. Launch Rack straight into a controllable state with the bundled patch - it contains a single limen module with the server already enabled: `./Rack patches/limen.vcv`. (Or add a **limen** module to any patch and enable its server from the right-click menu.)
2. Talk to it with the [limen-cli client](https://github.com/gosub/limen-tools): `limen-cli hello` (or `list_modules`, `set 0 0 0.5`, …).
3. Or from anything that opens a socket: `echo '{"cmd":"hello"}' | nc localhost 7000`.

**Security:** the server binds loopback only (`127.0.0.1`) and has no authentication by design, so it is reachable only from your own machine. Do not expose the port to untrusted networks. See [doc/limen.md](doc/limen.md) for the full protocol and command reference.

## Changelog

See [CHANGELOG.md](CHANGELOG.md). Releases follow [RELEASING.md](RELEASING.md).

## About the names

Being Italian, giving the modules English names felt off, but Italian names would have been less accessible to most users. Latin seemed like a natural middle ground: familiar enough, international, and with a certain character.

| module | Latin meaning |
|--------|--------------|
| **alea** | dice, chance (as in *alea iacta est*, the die is cast) |
| **interea** | meanwhile, in the meantime |
| **cumuli** | heaps, piles (plural of *cumulus*) |
| **deinde** | then, next, afterwards |
| **pavo** | peacock (whose spreading tail mirrors the stereo spread) |
| **limen** | threshold, doorway |
| **MMCCCXCIX** | 2399 in Roman numerals - the PT2399 chip this module emulates |
| **scando** | I climb / I scan - *scandere* is also the Latin for scanning verse, the root of "scan" |
| **pellicula** | little skin, thin membrane (diminutive of *pellis*, skin/hide) - the drumhead, and an echo of "pico" (small) |
| **dræn** | *not Latin* - Old English for *bee*, the etymological root of "drone" (a port of the dronecaster norns instrument) |
| **rete** | net, network (the 8×8 feedback web at the module's heart) |
| **ululo** | I howl (guitar feedback, the Larsen effect as an instrument) |
| **tabes** | wasting away, decay, consumption (the tape loop dying pass by pass) |
| **lustro** | I traverse, I survey (the string surveyed into a filterbank; scando's sibling) |
| **bulla** | bubble, blip - also the amulet worn by Roman children (Hordijk's Blippoo Box) |
| **perge** | carry on!, keep going! (imperative of *pergere*) - a nod to the AC noises CONTINUA pedal it pays homage to, whose name is the Italian for the same exhortation |
| **vorax** | voracious, all-devouring - the ever-hungry feedback plant (Synthux Academy's Audrey II) |
| **textor** | weaver - reweaves two seconds of sound into ever-new cloth (the Fieldtone Weaver) |
| **imber** | rain shower, downpour (a generative rain of samples, inspired by Giorgio Sancristoforo's Haiku) |
| **sylla** | *almost Latin* - a clipped *syllaba*, syllable: haiku are counted in syllables, and sylla speaks one small sound at a time |
| **guttur** | throat - the guttural voice, punning on Tom Mudd's Gutter Synthesis it ports |
| **vespae** | of the wasp (genitive of *vespa*) - Chris Huggett's EDP Wasp filter |
| **quadrare** | *to square, to make fit*: Walsh functions are square waves, and the transform squares the signal into them |
| **vestigia** | traces, footprints - what sound leaves behind, recalled from an endless tape loop |
| **antrum** | cave, grotto - the resonant space, real or imagined (Tom Erbe's Erbe-Verb) |
| **caligo** | mist, gloom, murk - the grey fog an echo dissolves into (Julian Parker's Greyhole) |
| **raucus** | hoarse, harsh - the root of "raucous" (Electro-Harmonix's Big Muff Pi) |
| **tundo** | I beat, I pound - *tundere*, to strike repeatedly, whose repetition winks at the *iteritas* of the Basimilus Iteritas Alter it is built after |
| **cartilago** | gristle, cartilage - Roy Gwinn's Gristleizer, by way of Throbbing Gristle |
| **scrupea** | jagged, made of sharp stones (Virgil's *scrupea saxa*); the root *scrupus* is also the stone in the shoe. Chosen to sound like Skrewell, which it is after |
| **viginti** | twenty, for the MS-20 whose Rev. 2 lowpass this is (its diodes clip inside the resonance loop) |
| **gradus** | a step, a stair, a degree (the output climbs and falls in steps you set, and a jump row sends it straight to a given degree) |
| **materiae** | of matter, of raw material - *materia* is stuff, timber, the substance a thing is made from; here two of the simplest signals there are, and nothing else |
| **aether** | the upper air, the medium a signal was once thought to need in order to travel (this one travels badly) |
| **vates** | the bard, the poet-seer - the one who sings what he is given (after the Bastl Citadel Wave Bard) |
| **artifex** | the maker, the contriver - the craftsman who works a material rather than choosing from a catalogue (after the Bastl Citadel FX Wizard) |
| **radix** | root - what every sample grows from, one integer at a time; also the base of a number system, which is all this module has to work with |
| **olim** | once upon a time, and also someday - the same word points both ways, which is what eight heads over one memory do |
| **nodi** | knots, nodes - Hegel's nodal lines, where a quantity changing smoothly turns into a different quality; eight thresholds, eight such knots |
| **rubigo** | rust - the hardware's RUST / CORROSION switch, and a sound built on digital decay |
| **spira** | a coil, a spiral - circles off a line that change as they turn |
| **venefica** | a witch, literally a maker of potions - Strega and Bruxa both mean witch, and their manuals are written as alchemy |
| **libella** | a little balance (diminutive of *libra*), also a spirit level - weighing left against right |
| **medulla** | marrow, pith, the inmost part - the tonal core of a sound, taken out of its noisy rind |
| **fides** | the strings of a lyre, and trust - a piano made of its strings |
| **lusor** | a player, one who plays, at a game or on an instrument - it plays the piano, you say how |
| **farrago** | mixed fodder, a mash of grains for cattle; Juvenal calls his book of satires "nostri farrago libelli" - a hodgepodge of processes |
| **locus** | a place - as in *genius loci*, the spirit of a place; it makes the sound of one |
| **adest** | he is here, he is present - the answer to the questions the ensemble asks in its three stages: *who is*, *it? he is*, *here?* |

## Author

Giampaolo Guiducci <giampaolo.guiducci@gmail.com>

## License

[GPL-3.0-or-later](LICENSE)
