# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](http://keepachangelog.com/)
and this project adheres to [Semantic Versioning](http://semver.org/).

## [2.18.0] - 2027-01-01
### Added
  - **venefica**, an oscillator into a PT2399 delay with filters inside its
    loop, after Make Noise's Bruxa and the Strega Tones, with an envelope
    that reaches every stage and a glass that shows a symbol for the state
    of the sound.
  - **libella**, pellicula's expander: a stereo mix with each voice panned
    where it was at the hit, and a poly end-of-cycle and envelope.
  - **medulla**, a sampler that takes a recording apart into its tonal and
    its noisy part and stretches each with the engine that suits it; in BEAT
    mode it stretches a drum loop without stretching its hits, and slices it.
  - **fides**, a physically modelled piano: 88 keys, hammers, dampers, pedal
    and soundboard, no samples.
  - **lusor**, a generative pianist: it writes phrases for two hands in
    sixteen styles and plays them in eleven manners, as poly V/oct, gate,
    velocity and a pedal gate.
  - **farrago**, a stereo effect with twenty engines: wavecycle surgery,
    wrong codecs, chord grains, frequency shifting, a loop hunter and nine
    spectral processes.
  - **locus**, procedural field recording: nineteen engines from rain and
    surf to birds, traffic and machines, and seven whole scenes, after Andy
    Farnell's *Designing Sound*.
  - **adest**, eight sine voices coupled through one bus into a reverb that
    levels itself: a port of Paradox, the Alchemy Lab firmware, after
    Lazyfish's Reaktor ensemble "h e i s h e r e".
  - **textor**: **Root pitch: octaves only** in the menu, so the fragments of
    root mode stay in the key of what was played.
  - **tabes**: **Monitor overdub at dub lvl** in the menu.
### Changed
  - **tabes**: while overdubbing, the input is heard at **dub lvl**, as loud
    as the layer being written. Patches saved before keep the full level.
### Fixed
  - **cumuli** could stand still at its slowest rates.

## [2.17.4] - 2026-11-09
### Added
  - **limen**: `get_param` and `set_param` take a param's name, as
    `list_params` shows it, as well as its index
    ([#15](https://github.com/gosub/forsitan-modulare/issues/15)). A name is
    matched exactly, then ignoring case; one that several params share is
    an error listing their indices.
### Changed
  - **limen**: `set_param` clamps the value to the param's range and rounds
    it on a stepped control, as a knob turned by hand would be, and replies
    with the param after the change instead of `null`.
  - The `Hardware clone` tag is gone from every module: these are
    emulations with their own panels, not official clones, and the VCV
    Library keeps that tag for those.
### Fixed
  - **MMCCCXCIX**, **tabes**, **lustro**, **ululo** and **pavo** went silent
    when bypassed; they now pass their audio through
    ([#8](https://github.com/gosub/forsitan-modulare/issues/8)).
  - The limen documentation described clients that no longer exist and an
    Emacs mode that was never built
    ([#10](https://github.com/gosub/forsitan-modulare/issues/10)).

## [2.17.3] - 2026-11-04
### Fixed
  - **limen**: `add_cable` to a port its module declares but has no jack
    for on the panel (NYSTHI Programmer's input 19) crashed Rack
    ([#25](https://github.com/gosub/forsitan-modulare/issues/25)). It is
    now an error, `input port has no jack on the panel` or `output port
    has no jack on the panel`, and no cable is made. More generally, an
    exception in any limen command is now an `internal error` reply
    instead of a crash.

## [2.17.2] - 2026-11-01
### Fixed
  - **alea** could crash Rack and drop modules on top of each other. In
    Rack's default squeeze mode, placing a module first puts back the
    module positions saved at the last drag, and alea did not save them
    first, as Rack's browser does. Modules moved since then jumped back
    over others, and a module deleted since then had a position written
    into freed memory, which crashed Rack on a later draw, most often with
    "Even odds per brand". Each draw is now also one undo step, the moves
    included.
  - **limen**: `add_module` and `move_module` with mode `squeeze` had the
    same fault.

## [2.17.1] - 2026-11-01
### Fixed
  - **limen**: `add_cable` made cables with no colour, so Rack drew the
    plugs and an invisible cable
    ([#24](https://github.com/gosub/forsitan-modulare/issues/24)). They now
    take the next colour in Rack's rotation, as a dragged cable does.
### Added
  - **limen**: `add_cable` takes an optional `color`, `"#rrggbb"` or
    `"#rrggbbaa"`, so a client can follow a patch's cable colours.

## [2.17.0] - 2026-10-04
### Added
  - **radix**, a 12 HP chaotic 8-bit source in the family of the Radical22.
    An integer machine runs on its own clock, and three stepped knobs with
    CV choose where its modulator comes from, how it bends the accumulator
    and how the result is read: 150 programs. **bits** and **grit** shape
    the output, and a rungler CV comes out beside it. The panel carries no
    labels, only generated branching art; the manual names every control.
  - **olim**, a 24 HP eight-head stereo delay after the Time Machine, over
    up to 150 s of memory (Memory 20, 60 or 150 s). **time** places the
    last head and **spread** crowds the others toward now or toward then.
    Nine lit sliders set each head's level and the dry, each with its own
    VCA input, the expander built in. Feedback runs inverted and is
    normalised by the sum of the sliders, so it goes from sound on sound to
    a howl. A clock sets the time in power-of-two steps. The output is held
    at 5 V by a soft look-ahead limiter, with the hardware's instant one in
    the context menu, and plugging or pulling an input cable fades over 5 ms
    so the heads have no click to repeat.
  - **nodi**, a 24 HP continuous-time sequencer after the Discrete Map.
    Eight thresholds on a moving voltage X, each rising, off or falling,
    pick one of eight stages, so the sliders place steps in time, map a
    melody onto an LFO or quantize a random voltage. X is normalled to an
    internal ramp. Crossings are found inside the sample and the steps are
    band-limited, so at audio rate it is a graphic oscillator or
    waveshaper. The A / B / C expander is built in: group gates, threshold
    CV and a sequential switch. Setups, presets and transforms are in the
    context menu.
  - **rubigo**, a 20 HP digital percussion voice played by its own random
    sequencer, after the Metal Fetishist, built from DaisySP blocks with
    knob laws measured against the hardware. An oscillator and noise go
    through a lowpass or highpass filter, an overdrive or decimator and a
    clipping VCA. Two generators decide which steps fire and what each one
    carries, and **steps** locks what you hear into a loop and regenerates
    it a piece at a time. External clock ratios, and a reasoned random
    patch on Ctrl-R.
  - **spira**, a 26 HP looper of grains. Short circles loop off the input
    while it plays on, and each lap can shrink or grow, speed up or slow
    down, fade, darken, pluck or swell, so a circle becomes a spiral; an
    inward one ends in a pitch. Laps are grains, with shape, softness and
    direction. Eight circles show on a ring of lights, and each has a voice
    on the 8-channel **turn** and **v/oct** outputs. The output is limited
    to 8 V, or saturated, from the context menu.
  - **vates** and **artifex** can stop with an external clock: **Stop when
    the external clock stops**, in the context menu, off by default. With a
    cable in **clk** the internal clock never runs, so stopping the clock
    stops the module, and the delay keeps its tempo through the stop.
    Pulling the cable gives the tempo knob back. Asked for on the forum.

### Fixed
  - **caligo**, **materiae** and **quadrare** knobs whose value shows a unit
    or a name did not read a typed value back: the number set the raw knob
    position and clamped, and the text the field opened with could not be
    entered. They now take a number in the knob's own units, or a name where
    the knob has names; caligo's **time** no longer prints its unit twice.

## [2.16.3] - 2026-09-25
### Fixed
  - **vates** clicked on the delay side of **fx**, and the feedback kept the
    click for good ([#22](https://github.com/gosub/forsitan-modulare/issues/22)).
    Three causes. The two halves of the knob ran only while it was on their
    side, so crossing the centre switched the chorus's saturation in and out
    in one sample, and a return to the delay replayed its last visit spliced
    onto the new audio. The knob and its CV were not smoothed. And the delay
    took its time from the last clock interval, so a swung or irregular clock
    moved the read head on every step. Now both lines are always written,
    each effect fades to nothing at the centre, the knob is smoothed, and the
    delay follows the tempo - the mean of the last eight intervals - gliding
    through small changes and crossfading through large ones. Reported by a
    user.
  - **artifex** had the same kinds of click. Amount and feedback were not
    smoothed, so a knob drag or a stepped CV clicked in every mode with a wet
    path, and in the delay and flanger the click went into the loop. A mode
    change replaced one mode's output with another's in a sample; it is now
    a 10 ms crossfade through the dry signal. Coming back to a mode replayed
    what its line held from before. The freezer clicked once a lap with
    nothing moving, because its loop wrapped with no fade; the wrap is now a
    splice into the audio that led up to the loop, and a new loop length
    crossfades rather than moving the playhead. The delay's sync and the
    freezer's length follow the averaged tempo, as vates' delay does.
  - **artifex**'s freezer grew without bound with the feedback up, climbing
    into the limiter and staying there. It now decays what it holds as it
    adds, and saturates, as the hardware's does.
  - **artifex**'s freezer, re-entered after a freeze, played a four-sample
    loop of the previous visit's capture - an 11 kHz buzz - until it had
    caught a new one. It passes the input through while it fills, as the
    hardware does.

### Changed
  - **vates** and **artifex** move to the ranges of the hardware they come
    from, checked against its open firmware. vates: the **fx** delay is a
    dotted eighth (it was four times too long), the chorus is ten times as
    deep with a rate that falls from 2 Hz to 0.1 as the knob rises, and two
    hits closer than 20 ms are one. artifex: the flanger reaches 50 Hz, the
    panner 10 kHz, the crusher goes down to 7.5 Hz, the freezer's left half
    divides a beat rather than a bar, the pitcher reaches two octaves and a
    bit, the shifter goes up two, and the delay's amount adds repeats before
    it takes the dry away. Both: the pattern **cv** is a rungler, and the
    synced LFO has fifteen divisions reaching sixteen bars.
  - Every one of those changes how a saved patch sounds, so both modules
    have a **Ranges** setting in the context menu, hardware or 2.16.2. A
    patch saved before 2.16.3 opens on 2.16.2 and sounds as it did; a new
    module starts on hardware. The fixes above apply either way.
  - **alea** draws from a pool built at the moment of the click, and skips
    the models their makers have hidden. Its context menu can exclude seven
    tags (Blank, Expander, External and MIDI are excluded by default) and
    give every brand even odds, whatever the size of its library.
  - The **fx** section of vates skips the reads of whichever side is off,
    which takes back most of what running both sides at once costs: 0.56 to
    0.79% of a core, against 0.34 to 0.59% in 2.16.2.

## [2.16.2] - 2026-09-16
### Fixed
  - **vates** could leave one audio output sitting at a solid 10 V while the
    other played normally. A single non-finite sample reaching a delay line
    that feeds itself never leaves it: it is read back, the feedback write
    turns that read into another one further on, and within a few seconds
    every slot in the buffer holds one. The chorus half of the **fx** knob
    runs its two lines independently, so one channel can fail while the other
    is fine; the delay half cross-feeds and would have taken both. It
    presented as a clean DC rather than as a noise because `clamp(x, -10, 10)`
    is `fmax(fmin(x, hi), lo)`, and `fmin(NaN, 10)` is 10.

    A 32-bit float WAV is the way in. It is the one sample format that can
    spell NaN and infinity, and nothing on the way in looked at what the bytes
    meant, so a bad render or a truncated export arrived in the voice exactly
    as it was written. Generated banks were never affected: only a user kit
    containing such a file, and only then with **fx** past centre. Moving the
    knob silenced it, which is why it looked unreproducible; nothing short of
    a sample-rate change or a patch reload actually cleared it.

    Fixed in three places. A delay line no longer stores a non-finite sample,
    which ends the whole class for vates and **artifex** at once. The WAV
    loader sanitises 32-bit float data as it reads it, which covers
    **pellicula** too, since it shares that loader. And vates' audio jacks
    fall silent on a non-finite sample rather than presenting it as full-scale
    DC. Reported by a user on the VCV Rack forum.

### Changed
  - **vates** has an invariants harness, `test/vates_invariants`. The existing
    checks counted non-finite samples at the output jack, which is downstream
    of the clamp that hides them, and passed a peak test that a dead rail also
    passes - so no test we owned could have caught the above. This one asserts
    what the jack must never do instead: over randomized knobs, CV and
    gestures, no channel may rest on a rail or hold one value, and a NaN poked
    into any piece of self-feeding state must be gone six seconds later.

## [2.16.1] - 2026-09-09
### Fixed
  - **dræn** taking Rack down when a preset moved it to the other
    engine bank. The engines are built when the module is, but an engine
    only allocates its delay lines when it is first selected, so only the
    one that is playing has ever been initialised. Loading a preset set
    the bank immediately while leaving the engine index alone, which
    pointed the audio thread at the engine of that index in the other
    bank: one nobody had built, whose delay lines are an empty buffer and
    a null pointer. Half the engines crash on the first sample read that
    way. The bank now moves where the engine index does, on the next
    audio frame, which initialises the engine before it renders and fades
    it in from silence, as adding the module does. Patches were never
    affected: only a preset applied to a module already making sound.
    Reported by alexgamma as
    [#21](https://github.com/gosub/forsitan-modulare/issues/21).

### Changed
  - **dræn** has a smoke harness, `test/smoke_draen`. `draen_sweep`
    measured the engines and nothing covered the module around them,
    which is where the bug above lived. Its centre is a bank-crossing
    preset applied at all 37 indices; around that, every engine of both
    banks renders from cold, and presets applied inside their own fades
    stay finite.

## [2.16.0] - 2026-08-31
### Added
  - **vates**, a 26 HP stereo sample player, after Bastl Instruments' Citadel
    Wave Bard. Its idea is that you do not draw a rhythm: you modulate which
    sample plays and let the rhythm fall out. **sample mod** in **play** mode
    fires a hit the moment modulation crosses into a new sample, so an LFO into
    it *is* the sequence; in **cue** mode the same modulation only aims, and
    **trig** decides when. Modulation wraps, so a slow ramp is a part, while
    the knob itself spans its bank end to end and never fires: a hand on a
    control is browsing. Two buttons step the bank, as on the hardware, and
    right-clicking either display lists what is there - banks, or the samples
    of the current bank by name - and jumps to it.

    **length** is one knob for the envelope and the playback direction:
    centre is the shortest hit, right lengthens the decay, and left lengthens
    the *attack* and plays the sample backwards. It latches at the trigger, so
    modulation flips the direction between hits and never inside one, and a
    reversed swell refuses to be retriggered while it is still rising. A menu
    option keeps the forward envelope on both sides of centre and reverses
    only the sample, for backwards hits that stay percussive. Two
    pitch inputs, because they are two jobs: **free** bends continuously,
    **note** is quantized to the root and scale and only updates on a trigger.

    vates ships no audio files and still boots making sound: six banks of
    eight samples are synthesized from a seed saved with the patch - drums,
    struck objects, grains, micro-sounds, tones and air - one sample of each
    kind the generator knows, so a knob position always means the same role.
    The four percussive banks come from the kit engines of the author's
    pages64 plugin, the two tonal ones from imber's generators, all rendered
    at C so the quantizer is honest. Your own kits follow the generated ones,
    read from the kits folder pellicula already uses, cut into banks of eight
    like the generated ones - which is the hardware's organisation and also
    what keeps play-mode density from growing with the size of a kit.

    Underneath sits the hardware's semi-autonomous half: a 16-step pattern
    generator with **gate** and **cv** outputs, 32 built-in rhythms on a knob
    (with a CV input of its own) in place of the original's web editor, and the two three-position switches
    that randomize or invert the step the sequence is on - and write it back,
    so a flick changes the pattern for good. Each switch is normalled to a
    jack that does the same job from a voltage: above +1 V randomizes, below
    −1 V inverts, so a gate resting at 0 V leaves the pattern alone (the
    hardware's own 0–5 V window, where 0 V inverts, is a menu option).

    Plus an LFO with triangle, saw and pulse outputs and a **pwm** trimpot
    that skews the triangle - the pulse is high exactly while the triangle
    rises, so one control sets both the shape and the duty cycle - phase-locked
    to the clock when synced rather than merely running at a synced rate - so at
    sixteen steps a cycle its saw *is* the position in the bar, and patched
    into **sample** at full attenuverter it sweeps a whole bank once a bar,
    since ten volts is one bank. It is patch-programmable through its own
    rate input as on the hardware, and there is an
    internal clock that hands over to **clk in** and takes the tempo back two
    seconds after it stops, a DJ filter - four poles, 24 dB per octave, a
    lowpass closing to 30 Hz on one side of centre and a highpass opening to
    14 kHz on the other, so either end of the sweep takes the sample away
    rather than muffling it - and an **fx** knob that crosses a
    tempo-synced delay - three eighths of a note, with the right channel a
    plain beat against it for a 3:2 cross rhythm - into a chorus and then a
    flanger, the swept delay shortening from 8 ms to 1.5 ms as the feedback
    and the soft clipping climb. The delay's own feedback reaches a ten-second
    tail at the end of the travel, saturating rather than clipping.

    The hardware's SHIFT and BANK layers, which give every knob two or three
    jobs, are unpacked into real controls: holding one thing while turning
    another is a gesture a mouse does badly. MIDI, the headphone output, the
    audio input and the sample-loader web app are gone - Rack has all of them
    already.

  - **artifex**, a 28 HP stereo multi-effect, after Bastl Instruments' Citadel
    FX Wizard - the other face of the hardware vates comes from, and it shares
    that module's whole lower half: the same tempo generator, the same 32
    rhythms, the same pattern generator with its two editing switches and the
    same phase-locked LFO with its pwm trimpot, because on the hardware they
    are one board.

    Nine modes sit inside one filtered feedback loop, and the three knobs
    above them keep their meaning across all nine: **time** is always the
    mode's rate, **feedback** is the module's own output coming back through
    the **filter** - a lowpass on one side of centre, a highpass on the other,
    inside the loop and nowhere else - and **amount** is how much effect you
    get, with fully left the dry signal in every mode. **stereo** detunes the
    mode against itself between the channels, which is where the image comes
    from.

    The modes are a stereo **delay** that snaps to a clock at the **trig**
    input, division by division, and says which one it picked; a **flanger**
    from chorus to pitch modulation; a **freezer** that catches a chunk on a
    trigger, on arriving in the mode, or on amount leaving zero, rhythmic to
    the left of the knob and tonal to the right; a **panner** that runs up
    into stereo ring modulation and reverses on a trigger; a **crusher**
    whose top half XORs the sample with a shift of itself; a **slicer** that
    chops with the same 32 rhythms and takes a different one per channel;
    a **pitcher** that shifts up by sweeping a tap with a ramp, transient
    duplication included; a **replayer** tape loop that runs backwards below
    the centre and locks at full amount; and a **shifter** that crossfades two
    taps, so feedback with a small interval walks the tail away in pitch.

    **time** takes two modulation inputs through one attenuverter: **free** is
    continuous, **step** is sampled and held on the clock, so patching the
    pattern **cv** there moves the effect on the beat. **fx mode** has a CV
    input where ten volts covers all nine and wraps, and changes from it wait
    for the next step of the clock, as on the hardware. There is an input gain
    to +12 dB, because the feedback tone depends on how hard it is driven, an
    envelope follower on the input for ducking, and a context menu for the
    buffer length (1.15 s as on the hardware, or longer), the safety limiter
    in the loop, mono summing and clock behaviour.

    MIDI in both its forms, the headphone output, tap tempo, the advanced
    settings mode and the memory reset are gone: they exist to work around a
    panel with two buttons.

  - **aether**, a 14 HP broken transmission line, after Schlappi Engineering's
    Interstellar Radio. Audio goes into a synchronous charge-balance
    voltage-to-frequency converter clocked by **carrier** and leaves as a pulse
    train; a phase-locked loop with a converter of its own, clocked by
    **demod**, gets it back. Both blocks are textbook, so the module is one
    equation: at lock the output is `R*(1 + v_in) - 1` with
    `R = f_carrier/f_demod`. Matched clocks return the signal, a faster
    demodulator scales it down, and a slower one asks the loop for a control
    voltage past its rails so it never locks and the output collapses - which
    is exactly what the hardware's manual describes.

    **type** switches the phase comparator between the three classic ones:
    exclusive-or (always outputs, locks to harmonics), phase-frequency detector
    (locks widest, rails into silence when it loses lock) and an RS latch
    (false-locks at simple ratios). **tone** is one pole sitting in the loop
    *and* on the output, so it sets tracking as much as brightness, and
    **error** is a comparator across input and output - the ring-modulator
    output, thresholded into a wet/dry of square waves.

    **tone** is also the one control here with CV over whether the receiver
    can follow, rather than over what it is following: the clock **cv** inputs
    move the two rates, this one moves the bandwidth that decides whether the
    loop can hold on to them, so a slow sweep walks the module in and out of
    lock - on the exclusive-or, between a signal and silence. Its jack sits in
    the top row beside the knob with the trimpot under it, an attenuverter
    starting shut, and the CV is 1 V/oct held to the knob's own span. The
    hardware has no such input.

    The normalling is the circuit's: nothing in **in** makes that jack a +5 V
    bias and the module a broken-radio oscillator, and nothing in a **cv**
    input feeds it the signal instead, turning those attenuators into
    audio-rate FM depth. Either **clk** input replaces its side's converter
    clock without silencing the clock output beside it.

    Both signal outputs are a dry/wet against the **in** jack, so the module can
    sit in an effect send with nothing beside it. The bottom row is that mix,
    read across: **cv**, trimmer, **out**, **error**, trimmer, **cv**, each
    trimmer sharing one **mix** label with its jack. Neither
    has an attenuverter - unpatched the trimmer is the amount, and patched it
    is the attenuator for the **cv** jack beside it, so 0-10 V sweeps dry to
    wet from wherever the hand left it. Both start fully wet, which is where
    the hardware, having no such control, always is.

    Clock ticks are scheduled in continuous time and the loop filter is
    integrated between them, so the aliasing is the modelled carrier's and not
    the host's: the same patch measures the same from 88.2 kHz to 384 kHz.
    Oversampling (1x to 16x, 4x default) only filters the outputs. About 1.2 %
    of a core.

### Changed
  - **vorax** gains a **body** CV input, bottom left beside the outputs, on a
    request from a user who found the knob to be where the module's most
    interesting textures live and had no way to modulate it. A volt moves the
    knob a tenth of a turn, so 0-10 V spans it and the CV rides the same
    square-law curve the hand does. The jack is appended after the existing
    inputs, so patches saved with earlier versions keep their cables.

    By default it is as slow as the hand is. The hardware smooths the body
    delay twice over - a 1 s t60 on the parameter and a 0.2 s time constant on
    the delay length itself - so modulation under half a hertz arrives nearly
    whole, half of it survives at 1 Hz and none of it at 5 Hz. **Fast body CV**
    in the right-click menu, off by default, drops both to about a millisecond
    and computes the delay length every sample rather than every sixteenth,
    while a cable is in that jack: full depth to 50 Hz and two thirds of it at
    200 Hz. That is a different sound rather than a faster control - an LFO
    that used to bend the drone like tape wow now frequency-modulates the loop
    and throws sidebands off it. Pull the cable and the glide comes back.

## [2.15.0] - 2026-08-18
### Fixed
  - **materiae**'s file-local helper types are in an anonymous namespace, where
    they should have been all along. `TimeQuantity` collided with caligo's:
    MinGW refused to link the Windows build, and ELF had been merging the two
    silently, so on Linux materiae's attack and decay tooltips were running
    caligo's implementation. `tools/release/check_symbols.py` now reads the
    object files and fails on any name two modules both define.

### Added
  - **materiae**, a 24 HP percussion voice built from two square waves and
    nothing else. Both oscillators are naive squares; all of the complexity is
    relational. **ratio** sets how the two sit against each other over nineteen
    steps - the just ratios, a 1% detune, and four irrationals whose pulse
    pattern never repeats - **xmod** and **tilt** run the pair from independent
    through one-way modulation into hard two-way feedback, and **relation**
    picks which operator reads them.

    Five operators, crossfaded rather than switched: **and**, **sum**, **ring**,
    a set/reset **flip** whose duty cycle is the phase difference between the
    oscillators, and a shift-register **noise**. The list is short on purpose.
    For bipolar squares `A x B` is exactly `-(A xor B)`, `|A - B|` is the same
    again, `A - B` has the same spectrum as `A + B`, and min and max differ only
    by a DC term the output blocker removes - so ring, XOR, absolute
    difference, subtraction and OR earn no knob positions of their own, and the
    room that was left is in operators that read edges rather than levels.

    Because **relation** crossfades it is continuous, and env 2 can sweep it:
    the operator itself changes over the length of a hit.

    **div** divides osc A wherever A is read as a source - into the operator as
    well as into the modulation cell - so a divided A against an undivided B is
    a different relationship rather than the same one an octave down.

    **grid** sets the rate the logic core runs at, from 4x the host rate down
    to 250 Hz. Squares and logic cannot be band limited, so rather than hide
    that, the digital character is a knob: turned down the relationship is
    quantized onto a coarse time grid and the displaced edges fold; turned up
    the same patch is clean.

    Three outputs. **out** is the voice; **drone** is the same signal tapped
    before the amplitude envelope, which turns the module into a continuous
    voice whose every control is a timbre control; **env** is env 2. **gain**
    drives an output saturator from 0 to +24 dB, so the top of the knob stops
    making the voice louder and starts making it dirtier.

    The filter is the body rather than a tone control - wound up it rings for
    seconds and a trigger pings it, so the square is the exciter and the filter
    supplies the weight that squares do not have. Two envelopes: env 1 on
    amplitude, env 2 on pitch, relation and cutoff through bipolar trimpots.
    Twelve factory presets, and the bank is a tour of the module rather than a
    drum kit: **kick** and **click** are sounds, and the other ten each sit on
    one mechanism with everything else near neutral - precession (an irrational
    ratio never repeating), eclipse (pulse-width overlap into AND), moire (the
    latch reading phase difference), lattice (the coarse grid), undertow (a
    divided operand), ouroboros (full two-way feedback), transit (env 2 moving
    the operator itself), chatter (the shift register), vigil (the drone
    output) and slag (gain up, grid down). Settings for the kit the bank no
    longer carries - tom, snare, hat, cymbal, bell, digital percussion, sub -
    are in doc/materiae.md.

    The output saturator is antialiased, and Ctrl-R aims the filter at the
    fundamental instead of randomizing it over its own range.

    A trigger arriving on a sounding voice is deferred: the output fades down,
    everything resets where it cannot be heard, and it fades back up, so a
    retrigger during the decay does not click.

    Hits are repeatable by default (both oscillators reset phase on trigger,
    because with edge-reading operators the pattern is a function of the phase
    offset); free-running is in the menu. Velocity comes from trigger height,
    and an idle voice costs no CPU.

  - **gradus**, a 12 HP stepped CV source: a discrete **cumuli**. Eight rows,
    each one a value knob, an add/jump switch and two triggers, all driving a
    single running output. Where cumuli ramps for as long as a gate is open,
    gradus moves only on an edge and only by the amount dialled in, so the
    output walks a lattice of values you chose rather than sliding between
    them. A held gate is one step, not a stream of them.

    Every row has a **+** and a **-** side, each a button beside a trigger
    input, so one knob is four moves: under **add** the sides step the output
    up and down by the knob, under **jump** they send it straight to plus or
    minus the knob. A knob at 1V is up a volt, down a volt, snap to +1V and
    snap to -1V.

    What happens when several triggers land in the same sample is the whole
    design. A jump beats every add in that sample, discarding the relative
    moves rather than landing beside them, since the row names an absolute
    value. Among simultaneous jumps the last in reading order wins, rows top
    to bottom and a row's plus side before its minus, so the panel reads as a
    priority order. With no jump in the sample, every add is applied signs and
    all, which makes the rows a small adder: fire 2, 3 and 7 together and the
    output moves by their sum.

    The step knobs are square-law: both stops are exact, 0V and 10V, but the
    sweep is stretched at the bottom where the useful values live, so a volt
    sits a third of the way round rather than a tenth and a semitone can be
    dialled by hand at all. They start as a ladder from fine to coarse, 0.05V
    at the top through to 5V at the bottom, every switch on add, which makes
    a fresh gradus a general-purpose nudger rather than eight copies of one
    row.

    Six factory presets, each a use case: **scale** and **arpeggio** address
    notes by trigger, **transpose** mixes relative intervals with absolute
    octaves, **binary** makes the eight rows powers of two that sum to 10V so
    that eight gates in one sample are an eight-bit number, **drift** is a
    drunk walk between two rails, and **fader** is the module played by hand.

    Two controls sit under the rows. **reset**, a button and a trigger input,
    sends the output to 0V; it is read after every row, so it beats whatever
    else lands in its sample, and it exists so that going home does not cost
    a whole row. **clip** is the output's range: **0 to 10 V**, **±5 V**,
    **±10 V** or **no clip**. ±10V is the default, since there every jump
    target is reachable and the knob's number is the output's number, with no
    arithmetic in between. Narrowing the setting pulls the current value in at
    once. **no clip** has no rails at all, for using gradus as an accumulator
    whose numbers matter more than its volts. The output value is saved with
    the patch.

## [2.14.0] - 2026-08-14
### Added
  - **caligo**, a 24 HP port of **Greyhole**, Julian Parker's 2013 algorithm
    from the DEIND project (named after the Eventide effect of a similar
    name). Greyhole is filed under "reverb" and that is the wrong shelf: it
    is a long modulated echo with a dense allpass diffusion network sitting
    in the *forward* path of its feedback loop, so each pass is scattered by
    the whole network again and every repeat comes back smeared further than
    the last. Three cascaded four-deep nested allpass stages, 24 fractional
    delay lines on prime lengths indexed by size, with the diffusion
    coefficient alternating sign across the stages.

    The engine is written from the published algorithm rather than translated
    from either upstream, and is verified against a Faust build of
    `re.greyhole`: with the test impulse placed after the reference's own
    parameter smoothers settle, the first diffuser pass is sample-identical,
    and over four seconds of tail across four parameter sets the RMS envelope
    and the spectral tilt both track the reference within 0.6 dB.

    Ten knobs, each with its own attenuverter and CV input: **time**,
    **size**, **diff**, **feedback**, **damp**, **mod**, **rate**, **mix**,
    plus two the original does not have. **spin** is Greyhole's own
    channel-rotator angle, hardcoded to pi/2 upstream, brought out to a knob:
    full CCW gives two independent mono echoes, full CW the original's hard
    interleave at every one of the twelve levels. **drift** walks **size**
    with a slow bounded random walk, so the whole scattering pattern wanders.
    **frz** freezes the loop and **sct** reseeds the scattering constants,
    both with a gate/trigger input, and the seed is saved in the patch.

    The feedback loop comes out to **snd l/r** and **rtn l/r**, normalled
    through when unpatched: whatever is patched in there colours every repeat
    and compounds pass by pass.

    One departure is not optional. The diffuser's fractional delay is Hermite
    rather than the original's first-order allpass, because the allpass
    version crackles whenever a length moves: it takes an integer tap and a
    coefficient from the remainder, so each time a glide crosses an integer
    the tap steps, the coefficient jumps, and the filter's state belongs to
    the tap it just left. That is audible in the reference too - sweeping size
    0.8 to 2.0 at 0.1 Hz with a 200 Hz sine in, a Faust build of `re.greyhole`
    puts 25 dB more energy above 5 kHz than the same thing standing still.
    Hermite is exact at integer delays, which is where these lengths rest, so
    at rest it is bit-identical to the original, and while size moves it is
    66 dB quieter above 5 kHz.

    The remaining departures are off by default or neutral at the original's
    settings, so the **greyhole** preset is the reference algorithm: the
    delay reaches 16 s instead of a Faust buffer's 1.486 s and has an
    optional pitch-bending tape mode; the prime delay lengths are rescaled by
    SR/44100 so the diffuser keeps its duration across sample rates (measured
    at 70.56-70.57 ms of diffuser latency at 44.1, 48, 96 and 192 kHz, where
    a naive port halves it between 48 and 96); the loop gains a soft
    saturator, bit-exact below +/-5 V, and a DC blocker, so feedback past
    unity is bounded rather than undefined; and the dissolve crossfade scales
    with the delay time. Seven factory presets. Clock sync on antrum's ratio
    table. ~1.3% of one core.

  - **raucus**, a 10 HP model of the four-transistor **Big Muff Pi**, the
    USA V3 of 1976-77: a 16.7 dB input booster, two common-emitter stages at
    23 and 25 dB clipped by antiparallel silicon diodes in their
    collector-base feedback, the passive two-branch tone network, and a 13 dB
    recovery stage to make back what that network takes. Circuit values and
    stage figures follow ElectroSmash's analysis of the USA V3. Polyphonic,
    one pedal per channel, with the DSP core in `raucus_dsp.hpp` and no
    Rack in it.

    Two parts are solved rather than approximated, and both are audible.

    The tone stack is the whole loaded passive network as a single biquad
    from a nodal analysis: the 39k/10n bass leg, the 3.9n/22k treble leg, the
    100k pot between them, the driving stage's 15k source impedance and the
    volume pot's 100k load. The usual shortcut, a lowpass and a highpass
    mixed by the knob, cannot move the notch, and moving is what this network
    does: 1111 Hz with the pot centred, 276 Hz at full treble. Into an ideal
    source and a light load the same expression gives 7.4 dB insertion loss
    and -14.2 dB at 1042 Hz, against the published 7 dB and -13.5 dB at
    1 kHz.

    The clipper is the exact static solution of `v + Rf*Id(v) = w`. The 1 uF
    cap in series with each diode pair is a DC block and nothing more, its
    corner across 470k being a third of a hertz, so the stage is memoryless
    and the curve solves once into a table instead of being Newton-iterated
    per sample: 4096 points on a companded sqrt index, within 0.01 mV of a
    bisection solve, costing a sqrt and a lerp at run time. The shape is the
    point. 0.18 V out at 0.25 V in, 0.29 V at 1 V, 0.35 V at 3 V: it keeps
    compressing instead of flattening, which is where the sustain comes from.

    Added, and marked as such on the panel and in the manual: an input
    **gain** trim, because Rack's nominal +/-5 V is some 25 dB hotter than
    the pickup this was voiced for and a fuzz whose character is *where* its
    gain structure lands should not be fed that silently; a **bias** trim for
    the starved, gated, lopsided sound; a **mids** control, the tone-bypass
    mod, filling the scoop rather than denting it; CV on the three real
    controls; a diode menu (silicon 1N4148, germanium, LED, lifted); 1x to
    16x oversampling, default 4x. No historical-revision presets: the
    variants differ within a single named era, and this model cannot honestly
    claim one.

  - **tundo**, a parameterized digital drum voice built after the Noise
    Engineering Basimilus Iteritas Alter, from Noise Engineering's own
    published manuals. Six tonal oscillators plus a noise oscillator are
    stacked into a modal spectrum, summed, folded and re-enveloped.
    **spread** interpolates the partial ratios from the harmonic series to
    the prime series; **harm** fades in a second tone and then extends
    first the decays and then the amplitudes of the other four, so the
    spectrum collapses towards the fundamental as the hit dies;
    **morph** runs sine to triangle to saw to square; **fold** is the
    threshold-reflection folder with amplitude compensation, and its top
    quarter mixes in a pulse train fired at every peak and trough.
    Skin, Liquid and Metal modes, a Bass/Alto/Treble range switch, both
    taking CV that overrides the switch, and an envelope output.
    Every knob has its own attenuverter and CV input.

    The engine renders on its own clock at a power-of-two multiple of the
    fundamental and the host sees it through a zero-order hold, so its
    alias images land on harmonics of the note rather than smearing: that
    tuned grit is the sound being cloned. The context menu offers a clean
    4x oversampled PolyBLEP path instead, along with 16-bit output
    quantization, an extended spread law reaching down to a detuned
    unison, free-run at full decay, the Liquid pitch depth and the output
    swing. 14HP.

  - **cartilago**, a 12 HP modulator in the manner of the **Gristleizer**,
    Roy Gwinn's 1975 Electronics Today International design, by way of the
    Chris Carter modifications that made it a Throbbing Gristle sound. One
    LFO of four shapes, with **shape** sliding the triangle's peak from a
    falling ramp to a rising one and setting the pulse's duty, driving
    either a FET attenuator or a resonant filter.

    The attenuator is a JFET in a shunt divider rather than a multiplier,
    and everything interesting follows from that. It never closes: gain
    bottoms out around -26 dB, so the troughs of a tremolo keep a thin dirty
    signal alive. It distorts most in the middle of the sweep, where the
    channel is both conducting and seeing a real drain swing, measured at
    -23 dB of second harmonic there against -37 dB shut. And it ticks,
    because gate-drain capacitance injects the control edge into the audio
    path: on the pulse setting with nothing patched in, the module clicks in
    time. All three are kept; the tick can be turned off in the menu.

    **depth** runs to 125 % so the control flattens against its ends, and
    **v/oct** takes the LFO into the audio band, where the attenuator
    becomes a ragged ring modulator. That is the case a naive build fails,
    so the shapes are polyBLEP/polyBLAMP band-limited and the signal path
    oversampled, 2x by default: at a 1.2 kHz LFO that is -22 dB of alias
    energy raw against -36 dB band-limited and oversampled. The filter mode
    is a ZDF state-variable, bandpass by default and lowpass from the menu,
    swept 45 Hz to 3.8 kHz by the same control, whose saturator doubles as
    the resonance limiter and follows the **drive** knob. Polyphonic: one
    attenuator and one filter per channel, one LFO for all of them, as it is
    one modulator in one box.

  - **scrupea**, a 24 HP chaotic bank taking its architecture and its interface
    from **Skrewell**, the sound generator in the REAKTOR factory library.
    Not a port and not for want of trying by other people: Skrewell's chaos
    lives inside REAKTOR's built-in filters, which cannot be opened, and every
    attempt to rebuild it in Max/gen~ or Pd has run aground on exactly that.

    What *is* here is read out of the ensemble file. Reaktor's `.ens` turned
    out to be legible: records are `[`, a length-prefixed class name, a
    payload, `]`, with the instance name at the end and the parent/child
    structure implied by order; connections are stored as an output's fan-out
    inside the `KOutPort` records; and a knob keeps its **Min and Max as
    float32 in its own payload**. So the signal flow, the mapping laws and
    every numeric range in this module are the original's, not a guess.

    Eight voices of two levers each, sixteen loops in all. A lever is an
    oscillator into a feedback comb with a normalizer in it, and the loop
    order is the ensemble's: the delay comes *before* the normalizer, and the
    normalizer's output is both what the lever puts out and what feeds back,
    so the oscillator is never heard directly. The delay time is set as a
    **pitch** and taken as `1000 / f`, so every loop is a comb tuned to a
    note. Left is the first lever of every voice and right the second, which
    is what the ensemble's tone generators put on their `L` and `R`. There is
    no gate and no pitch input; like the original it simply runs.

    Three topologies, differing in what the filter is and where: a multimode
    2-pole in front of the summer, a 2-pole HP into a 2-pole LP inside the
    loop, or none at all with a parabolic oscillator instead of the pulse.
    The three share one set of eight bars and read two of them differently --
    `F fm A am cut lbh DEL FB`, `F fm A am hp lp DEL FB`, and six for the one
    with no filter, which is precisely carloskleiber's "8 (or 6) parameters of
    8 oscillators". In the bandpass mapping the HP corner is the LP corner
    multiplied by the second bar, so the band can never close.

    Every voice has its own value for each of eight functions, 64 in all,
    edited as eight bars with Skrewell's three mouse behaviours: **draw** sets
    a bar, **wrap** shifts all eight and mirrors them back at the ends, and
    **rand** sends each bar off towards a destination of its own, travelling
    as far as you move the mouse and picking a new destination whenever it
    arrives. Beside it is a Lissajous of the output, as on the original panel.

    The **fm** and **am** bars are not depths, they are selector positions:
    inside `crossvoice` eight From Voice modules feed the channel inputs of a
    Selector and those two bars drive its Pos, so a bar picks **which voice
    modulates this one**. Sixteen bars therefore draw the bank's coupling
    topology, and depth is global, on flow.

    The FM law is the one thing the graph contradicted the forums about. The
    `P` input of every oscillator is pinned to a constant -300, which does
    mean the frequency arrives entirely through the linear `F` input -- but
    `F` is then multiplied by an Exp fed from a Selector between `Log(1/fm)`
    and `Log(fm)`. The reciprocal and the logarithms cancel, so the law is
    `freq = F * fm^m`: a frequency **ratio**, geometric and symmetric, with
    `fm` running 1 to 16 because those are the Min and Max of the FM knob. At
    1 there is no modulation at all. AM is `A * (1 + am * M)` with `am` up to
    5, so past 1 it inverts into ring modulation.

    The four macro knobs do not offset the bars, they **map** them, and the
    curve is the ensemble's `shaper`: a Selector over `v^4`, `v` and the
    fourth root of `v`. Centre is the identity, hard left crushes the bank so
    only the tallest bars survive, hard right lifts the whole thing. The knobs
    run 0 to 1, as they do in the original.

    **flow** is the Pos of exactly five Selectors, each crossfading a pair of
    knobs, and the five pairs are FM 1-16, AM 0-5, resonance 0-1, a smoothing
    multiplier 1-20 and the normalizer's floor 1-0.01. So its left stop is
    eight plain oscillators through resonant filters into tuned combs and its
    right stop is four octaves of FM with ring modulation on top. Measured as
    a largest-Lyapunov estimate over the whole state space there is a clean
    bifurcation at that left stop: 0.5/s at flow 0, rising monotonically to
    67/s (loop), 27/s (pre) and 24/s (bare) at flow 1. Resonance falls as flow
    rises, which is the thing the Max porter found and could not explain --
    "the resonance parameter in a 2-pole filter being turned down… a pretty
    surprising behavior" -- and is reasonable in a feedback loop: high Q hands
    the loop gain one narrow band and it rings there, open it out and the loop
    has broadband gain for the saturator to fold.

    The normalizer is read whole: Peak Detector (rectify, zero attack) into a
    Clipper holding the envelope at or above **nrm**, into a one-pole, and the
    signal divided by the result. A real normalizer rather than the limiter
    earlier drafts carried, with the Clipper's floor as what stops it
    flattening everything. Both its times, and both control glides, come out
    of the `smooth` macro as functions of the lever's **own** delay time: the
    release is `DEL * smt` and the smoother `1000 / (DEL * smt)` hertz, so a
    long loop gets a slow normalizer and a short one a fast one. It also
    bounds every lever to 1 by construction, which is why the feedback bar can
    reach exactly unity and needs no limiter behind it. REAKTOR's oscillators
    are themselves anti-aliased, so these are too, and whatever aliasing the
    original has comes from its FM sidebands rather than its edges.

    **Nothing is in the engine that is not in the ensemble.** Several things
    that measured well were taken out again for that reason: a chaotically
    clocked two-state switch on the filters, a raw-oscillator option, a bit
    crush, menu switches for the lever pairs and the crossvoice, a tritone
    detune on the second lever, an equal-power pan across the voices, a
    feedback bar reaching 102%, a global inertia on flow, and an output
    saturator. The context menu is one item and that item is in the original.
    What is left that the file does not give up is the filter itself (a
    saturating SVF standing in for the closed Multi 2-Pole), the delay's
    interpolation, and -- the honest one -- **where inside each range the
    original's knobs sat**, since the snapshots are packed and did not decode.
    Those settings are collected as `SET_` constants in one place.

    The Lissajous is the panel's **X/Y pad** as well as its display, which is
    what it is in the original: a Reaktor XY element emits MX/MY, two one-poles
    smooth them, and they become `scX`/`scY`, the positions of two Selectors
    choosing which lever of the running tone generator drives each axis. Every
    tone generator carries X and Y outputs alongside L and R for exactly this.
    Drag the display to move them, double-click to put them back to L and R.
    It plots points and not lines, as the original does: joining consecutive
    samples draws an outline, scattering them draws where the signal spends
    its time, which is where Skrewell's squares, curves and little curls come
    from. Phosphor on top -- a quarter second of dots in twelve age bands,
    each drawn twice for a bloom and a grain, dim amber at the tail through to
    near-white at the head.

    The jacks are the deliberate exception, since Skrewell has none: an audio
    input into all sixteen loops, an attenuverter and CV per macro, a chaos CV
    out, and a rand trigger. The output stage is the ensemble's dB fader,
    -36 to +18 dB, defaulting three quarters up.

    **1.4 % of a core at 48 kHz**, after the inner loop was made to run four
    levers at a time. It was 2.7 %, and the route down is worth recording
    because everything tried first was null: the engine is throughput-bound
    rather than latency-bound (two engines cost 2.07x one), so swapping the
    saturator's divide for a polynomial made it *slower* -- a divide is one uop
    and the polynomial four -- and a cheaper exp2, smaller delay buffers and a
    reciprocal in polyBLEP all measured as noise. The sixteen levers only read
    each other through the previous sample, and the two levers of a voice share
    every control value including the delay time, so a group of four lanes is
    two voices with left on lanes 0 and 2 and right on 1 and 3. RMS, centroid
    and the whole Lyapunov ladder land within a percent of the scalar version.

  - **viginti**, an 8 HP model of the **KORG35 Rev. 2** lowpass, the OTA-based
    filter of the later MS-20 revisions. Not a filter with a waveshaper after
    it: the circuit's three series diodes sit inside the resonance feedback
    loop, so it is the resonance that distorts, and the whole character of the
    thing is that it is a different filter at every level.

    The model is the published one, from Danish, Bilbao and Ducceschi,
    "Applications of Port Hamiltonian Methods to Non-Iterative Stable
    Simulations of the KORG35 and MOOG 4-Pole VCF" (DAFx20in21, section 3.1):
    a two-state nonlinear system in normalised capacitor voltages with the
    diode branch solved in closed form through the Lambert W function. The
    paper leaves the circuit parameters as symbols, so they come from its own
    reference for the hardware, Stinchcombe's 2006 study of the MS-10 and
    MS-20 filters: the feedback amplifier is 1 + 10k/3.3k = 4.03, the
    resonance pot divides by at most 10/(8.2+10), and the diode string is
    1N4148s. Those give the circuit's resonance parameter a hard ceiling of
    2.21 against a self-oscillation threshold of 2.0005, which is why the real
    thing only sings at the very top of its peak knob. Nothing was tuned by
    ear.

    Two integrators, and they are checked against each other: the real-time
    path is the paper's non-iterative discrete-gradient scheme with the 2x2
    solve written out in scalars, and beside it sits an RK4 integration of the
    same continuous equations whose only job is to be the oracle.
    `test/viginti_invariants` holds the production scheme to 4.1e-3 normalised
    RMS of the reference at 44.1 kHz and requires the error to fall with the
    sample rate; it also checks the Lambert-W identity over 24 decades, the
    small-signal and asymptotic limits of the diode function, and that the
    2x2 determinant stays above 0.99 over the knob's range. Cross-checked
    once more against the paper authors' own published renders: 0.9994
    correlation in the linear regime and 0.9987 in the nonlinear one.

    The level dependence, measured at the cutoff with the resonance a little
    past noon: peak gain x9.95 at 5 mV in, x4.95 at 0.5 V, x1.30 at 5 V. The
    peak falls by twelve times across the range a modular signal covers, which
    is what **drive** is for. Past that the diodes are fully on, the feedback
    amplifier is back to unity gain and the distortion falls again, so the
    dirt lives in the middle of the knob rather than at the end of it.

    The resonance knob is exponential in Q rather than linear in the circuit
    parameter, 0.5 to 50 over its first 85 % and self-oscillating over the
    rest, all in one mapping function that the DSP never sees. Self
    oscillation needs a noise floor to start from, since the ideal model at
    rest sits exactly at zero forever; it gets 8 uV, less than the real
    circuit has. Polyphonic, one filter state per channel. Oversampling
    1x to 16x, default 2x, which is where the alias floor stops improving
    (-40 dB at 1x, -73 dB at 2x, nothing measurable beyond). 1.3 % of a core
    at 48 kHz for one channel at the default.

    The MS-20's highpass is a different circuit and is not modelled.

### Changed
  - Panel layouts on seven modules. Nothing about the sound, the parameters
    or the patch format changes, but jacks move, so a saved patch reopens
    with its cables in different places on these panels.

    **vestigia** and **guttur** had their main outputs buried mid-row:
    vestigia's L/R sat ahead of mem/evt/env/chaos, and guttur's reset input
    sat past duff and out. Both pairs now finish their row on the right.
    guttur's reset button gains its own jack beside it on the control row,
    and level and the audio input move to the left of the panel.
    **perge**'s stereo out swaps places with the freeze and tilt buttons for
    the same reason, and its badges read `L` / `R` like everywhere else.
    **sylla**'s trig jack joins the play button on one row under a single
    label, which recentres gen and spd on the panel midline.

    **antrum**, **tundo**, **guttur** and **scrupea** now lay a knob's
    attenuverter and CV jack side by side on one row under it, the way
    caligo already did, instead of stacking them in two rows: knob, trimpot
    and jack read as one triangle rather than a column of three. The row
    that frees up is spread back over the panel, so the control rows sit
    further apart and the bands between them come out even.

### Fixed
  - **sylla**'s GEN light answering almost none of the presses it acted on.
    A sample renders in 0.01 to 15 ms and the light was on for exactly as
    long as the render, so every one of the 27 engines finished inside a
    single 60 Hz video frame and the interface usually looked after the
    light was already back off. It now stays lit for 120 ms, from wherever
    a render starts, so a press blinks once and a run of them reads as a
    steady busy.
  - **antrum**'s speed LED, and **perge**'s capt and clock LEDs, sitting
    hard against the controls they belong to: 0.28mm off the knob and
    0.22mm off the jacks, close enough to read as touching. All three now
    use the offsets the rest of the collection uses. `panel_audit.py` asks
    every LED for half a millimetre of clearance now, rather than merely
    no overlap, so this cannot pass unnoticed again.
  - **sylla** dropping a GEN that arrived while the worker was still
    rendering the previous sample. Since a render is milliseconds long this
    only bit a fast clock into GEN IN, where it silently ate triggers. The
    last one is now held and started as soon as the worker is free: late
    rather than lost.
  - **textor** clicking, in both texture and rhythm mode. The loom had four
    places where a sample value could step. Every fragment that runs past
    the end of the two-second cloth wraps to the other end, where the
    waveform is unrelated, and since fragments are long and start anywhere
    most of them wrap: that one clicked several times a second, all the
    time. The other three are occasional: a voice stolen mid-note when all
    sixteen are busy, a fresh capture replacing (or RESET erasing) the
    cloth under sounding voices, and the delay tap moving to a new time or
    a new element on a reroll - that last one clicking a whole delay time
    *after* the reroll, because the step went into the delay line and came
    back out. Each now gets a short fade instead of a step, under a
    **Declick** context-menu option that defaults on: the cloth ends fade
    as they are read (the window widening with playback rate, so the seam
    always takes the same few ms whatever the pitch), the loom steals the
    quietest voice rather than the oldest, cloth changes wait ~12 ms for
    what is sounding to fade out, and the delay bus fades both what it
    reads and what it writes across a tap change. Measured with the new
    `test/textor_probe`, which highpasses the output at 8 kHz where nothing
    the engine plays belongs: the loudest transient drops from 0.87 V to
    0.013 V and the count of audible ones from 5.6 per second to none, in
    every scenario. Turning the option off restores the old behavior
    exactly.

## [2.13.3] - 2026-08-05
### Fixed
  - **imber** crashing Rack while it generates its sample bank, on Linux,
    which 2.13.2 addressed only in part. A thread running at realtime
    priority may burn only so much CPU between blocking system calls, and
    the kernel enforces that with a signal that kills the process without
    printing anything: no error, no stack trace, a log that stops
    mid-line. The reporter's desktop session sets the allowance to 200 ms
    and a bank costs around 390 ms of solid CPU, so it never finished.
    2.13.2 stopped the render inheriting the audio thread's realtime
    priority, which is the right fix and remains in place; this release
    adds the belt to those braces. The render now pauses briefly between
    buffers, which restarts the kernel's count and leaves about 2 ms of
    realtime CPU against that 200 ms allowance however the thread came
    up. A whole bank takes the same time it always did.
  - **imber** and **sylla** no longer take Rack down when a render cannot
    be allocated. Both start their worker from the audio thread, and both
    let a failure to allocate memory or to start a thread escape as an
    exception, which terminates the host rather than the module. A
    refused render now leaves whatever was already playing alone, says so
    in the log, and waits to be asked again rather than retrying on the
    next sample.
  - **imber** drew its clock and FX markers from uninitialized memory
    until the engine had run a frame, so they scattered at random for an
    instant when the module was added, and stayed scattered for as long
    as the engine was stopped.

## [2.13.2] - 2026-08-05
### Fixed
  - **imber** could take Rack down with it while it generated its sample
    bank, on Linux, both when the module was added from the browser and on
    every reseed. Nothing was wrong with the render: imber and **sylla**
    start their worker from `process()`, which is the audio callback
    thread, and that thread is realtime under JACK or PipeWire. A new
    thread inherits the scheduling policy of the thread that created it,
    so the worker came up realtime too and then computed for hundreds of
    milliseconds without ever blocking, which is exactly what the
    realtime-time limit those audio stacks install exists to stop: the
    kernel answers an overrun by killing the process. A full bank is 192
    buffers and around 50 MB, well past the usual 200 ms allowance, while
    sylla's single buffer stayed under it and so appeared to work. Both
    modules now ask for ordinary priority for their worker instead of
    inheriting. The render is the same work at the same speed, and it can
    no longer be killed by, or starve, the audio thread. Reported by
    jakulley on the [VCV community
    forum](https://community.vcvrack.com/t/forsitan-modulare-imber-causing-crashes/26023).

## [2.13.1] - 2026-07-30
### Added
  - **limen** speaks **protocol version 2**. A client could add twenty
    modules but not say where any of them went, so a generated patch landed
    in a pile: `list_modules` and `get_module` now report each module's
    `pos` in Rack grid coordinates and its `hp` width, `add_module` takes an
    optional `x`/`y`, and `move_module` moves one that already exists. Both
    placements take a `mode` for collisions (*nearest*, the default, which
    never disturbs anything else; *force*; *squeeze*; or *strict*, which
    refuses rather than landing somewhere else) and report the position
    actually reached. `save_patch` and `save_patch_as` keep the result,
    which until now needed the user to reach for Rack's file menu; loading
    deliberately has no command, since it would replace the limen module
    mid-request. `batch` runs an array of ordinary requests and returns
    their replies in order, instead of a round trip per module, per cable
    and per parameter, with `count`/`failed`/`stopped` saying how far it
    got. Clients accept a protocol *range*, so tools built for 2 still
    drive an older Rack, where the new commands simply answer *unknown
    cmd*.
  - Every module's manual page opens with a picture of its panel. Eight of
    the twenty-five had one; the rest never did.
  - `tools/release/gen_screenshots.py` and `tools/release/gen_collection.py`
    generate everything in `img/`, so no image is made by hand any more.
    The panel shots come from Rack's own renderer against a throwaway user
    dir holding this plugin alone, cropped exactly by construction; the
    collection shot arranges all 25 panels through limen, choosing the row
    split that best fills the screen, then zooms to fit and grabs it.

### Changed
  - **bulla** is described as *inspired by* Rob Hordijk's Blippoo Box
    rather than as being it. The module reimplements from scratch the
    structure Hordijk published, by way of olaf's SuperCollider realization;
    the old wording claimed more than that. The manual is also corrected on
    three counts, reported by Dave Benham: it said there was no V/oct here
    while listing four 1V/oct inputs (they exist, and they are an addition
    of this module, since the Blippoo Box has no inputs at all), it called
    the runglers 8-step shift registers when only the three newest bits ever
    reach the DAC, and it never said the **rung** jack carries both runglers
    summed. A new *differences from the Blippoo Box* section lists these and
    the digital shortcuts, so nobody has to read the source to find out what
    is and is not faithful.

## [2.13.0] - 2026-07-27
### Added
  - **antrum**, a new module: a feedback delay network reverb built after
    the Make Noise / SoundHack Erbe-Verb, from Tom Erbe's ICMC 2015 paper
    *Building the Erbe-Verb: Extending the Feedback Delay Network Reverb
    for Modular Synthesizer Use* and the hardware's manual, with the block
    layout of davemollen's GPL-3.0 dm-Reverb. Four delay lines whose times
    are mutually prime and scale together from one **size** control, from
    1 to 500 ms - a coffin to the heavens without ever changing algorithm,
    so sweeping it is a mass of coordinated doppler shifts: walls moving
    when slow, percussive when fast, FM at audio rate. Around the loop sit
    a unitary Hadamard matrix, an allpass diffuser and a one-pole
    absorption filter per branch, and a 3rd-degree Chebyshev fold driven
    by the network's own energy, so **decay** can reach 120% and sustain
    forever while the saturation and the absorption filters decide what
    "forever" sounds like. **absorb** folds diffusion and damping into one
    knob as the hardware does - diffusion over the first third, then the
    filters closing. **depth** is bipolar over modulation *type*: cyclic
    multiphase sine vibrato counter-clockwise, ergodic grain clouds
    scattering the room dimensions clockwise, and octave-up shimmer
    folded into the last stretch (unlinkable from the context menu). A
    **pre-delay** of 7 to 500 ms plays forwards or backwards, latched by
    button or momentarily by gate, and a **clk** input snaps pre-delay and
    modulation speed to ratios of the patch tempo. An analog tilt filter
    model shapes the output after the loop, and the network's own energy
    leaves as a 0-10 V CV, ready to be patched back into decay or size.
    Every one of the eight knobs has its own attenuverter and CV input.
    Eight factory presets transcribe the manual's *Emulating typical
    reverb rooms* table: coffin, room, plate, hall, heaven, ambient,
    reverse and shimmer.
  - **draen**: right-click the engine display to pick an engine by name.
    37 detents per bank is a lot of turning when you already know which
    drone you want; the list shows the current bank with the active engine
    ticked, and the bank switch rides at the top of the same menu. The
    same list is an **Engine** submenu on the panel's own menu, matching
    how sylla does it.

### Fixed
  - **Panel titles** are one size again. The title cap height was chosen
    by panel width, 3.2mm up to 90mm and 2.8mm above it, which left perge,
    guttur and quadrare wearing a smaller title than their narrower
    siblings for no reason visible on the panel. Every panel now uses
    3.2mm, and a panel that genuinely has no room says so on its own
    layout line: imber, whose buttons sit 1.25mm under the title, and
    vestigia, whose display band starts at y=9.

## [2.12.1] - 2026-07-25
### Added
  - **sylla**: the knob now selects the **engine**, one generator per
    position, and is renamed from *family* to match. It used to select a
    family and roll one of its members at every render, so the knob did not
    determine the sound: liking what you just heard and pressing GEN for
    another take on it usually moved you to a different engine instead. Now
    GEN only changes the seed. 27 engines with a weighted *random* as the
    last stop, grouped and named by family (*drone, pad, air, bell, pluck,
    phrase, dust, broken, micro*) and ordered bed to point, so the knob is
    still a gesture; the same list is in the context menu for when 28
    detents is more than you want to count through.
  - **sylla**: the generators are regrouped along with it. *ambient* is
    gone, having been a level and a register rather than an excitation,
    which is why it sounded like a blend of its neighbours: its tape pad
    *was* the pad generator with wow instead of static detune, its wash
    *was* filtered-noise drone over a quiet chord bed, its chime *was* the
    bell routine an octave up at half the level. The *fragment* grab bag of
    six unrelated recipes splits across pluck, phrase and dust; *glitch* and
    *skip* join as *broken*; *karplus* is named for what it sounds like
    rather than for who invented the algorithm. The two sustained groups
    now divide by excitation rather than register, *drone* oscillator-fed
    and *air* noise-fed, which is why comb-fed noise sits in air: measured
    spectral flatness put it at 0.11 with ~650 partials, against four drone
    siblings at 1e-5 with five to ten.
  - **sylla**: three new engines for the gaps that exposed. A sustained
    **vowel drone** (a glottal pulse train through three formants morphing
    between two vowels) joins *air*; a noise-excited **struck body** (metal
    and wood mode sets, gritty attack, short dry ring) joins *bell*, where
    every other strike was a clean additive sine tail; and a
    **stretched-partial stack** joins *drone*, carrying eight to fourteen
    partials at a shallow tilt, detuned off the integer series so the stack
    beats against itself. The four older drone generators all fall off as
    1/h squared over three to six harmonics and read as near-sines, with 2
    to 7% of their power above the fundamental against the new one's 35%.
  - **sylla**: **Random pool** in the context menu picks which engines the
    *random* position may land on, all of them by default. The two
    self-finishing one-shots are not listed, staying out of the roll as they
    stay out of imber's bank, and disabling everything falls back to the
    full pool rather than rendering silence. The pool feeds the seed, so
    changing it re-renders the current sample only when the knob is on
    *random*. v1's random is untouched: it derives its family from the seed
    exactly as it always did.
  - **sylla**: **Generator selection** in the context menu switches back to
    the v1 family knob of 2.9, where each of ten positions rolls a member.
    Patches saved before this load on it automatically and sound exactly as
    they always did, since a patch stores only a seed and reproduces solely
    under the selection that rendered it.
  - **sylla** and **imber**: selectable **root** and **scale** in the
    context menu, from the same fifteen scales the pages64 modules use.
    Pitch was hardcoded to minor pentatonic on D, so two syllas could never
    sit in different keys and a patch was locked to D minor forever. Chord
    voices follow the scale (m7 on the minor modes, maj7 on major and
    lydian, dominant 7th on mixolydian and hijaz, minor-major 7th on
    harmonic minor). The default reproduces the old hardcoded tuning
    exactly, so every saved seed still comes back as itself. On sylla,
    changing any generator setting re-renders the current seed, so what you
    hear is what a reload brings back; on imber it rebuilds all 192 buffers
    from the same seed, the old bank playing until the new one lands. The
    tuning is a setting rather than rolled material, so on imber it
    survives *Ephemeral*.
### Changed
  - Every documentation URL in `plugin.json` now points at the release's
    **tag** instead of the `master-v2` branch: the plugin `manualUrl`, all
    24 module `manualUrl`s and `changelogUrl`, 26 in all. Rack's library
    serves whatever URLs the installed build declares, so a branch link
    showed someone running an older version the manual for whatever was on
    master that day, describing controls their build did not have.
    `tools/release/sync_version.py` rewrites all 26 from the `"version"`
    field and checks them against the newest `CHANGELOG.md` heading, so they
    are never hand-maintained.
  - Module descriptions in `plugin.json` are one-line summaries again, as
    the SDK asks for. Rack shows this field as the hover tooltip in the
    module browser and does not wrap it, so the longest ones (up to 509
    characters, three sentences of feature list) stretched across the
    screen and could not be read. Longest is now 110 characters, mean 82,
    down from 509 and 182. Feature enumerations, jack lists and narrow
    asides went; what each module *is*, and whose design it ports or
    clones, stayed.
  - **Releasing** is documented in `RELEASING.md`, replacing the stale
    `checklist.md`, and quadrare's design notes moved from a working
    document in the repo root into `doc/quadrare.md`.
### Fixed
  - **sylla**: looping no longer puts a hole in the sound once per lap.
    The playhead jumped from the window end back to the buffer start,
    landing in the 25 ms fade every generated buffer carries at both ends,
    which dropped the output to 0.2-1% of its level at every wrap: an
    audible throb, worst on exactly the sustained material you would want
    to loop. Loops now run their laps past the buffer's fade-in and
    crossfade the head back in under the tail with equal-power gains, the
    way imber's read heads already did. One-shot playback still keeps both
    buffer fades, where they are the sample's own attack and release.

## [2.12.0] - 2026-07-23
### Added
  - **vestigia**, a new module: a stereo memory effect built from the
    *Vestigium* design document. An endless tape loop is continuously
    rewritten under one of three memory modes - **oblivion** (the
    present replaces the past), **remanence** (it rewrites but leaves a
    30% trace) and **sediment** (it accumulates through soft saturation
    and a DC blocker). A parallel block-based activity map, with
    hysteretic per-block gating, tracks where meaningful sound actually
    lives, so the recollection engine only ever recalls regions
    containing audio, never silence. Three recollection modes decide
    *when* fragments return: **listen** (event-centered, transient
    triggered, recent), **breathe** (rate follows the input envelope
    and density) and **dream** (recall rises as the input falls quiet,
    older and reversed and longer). Two playback heads replay the
    stored audio (up to four in High quality); each memory deteriorates
    a little more every time it returns. Macro controls for memory
    horizon, recall rate, age (band/rate/bit/jitter degradation), smear
    (all-pass diffusion), forget (memory persistence - integrity decay
    and recall wear) and temper (instability, which also scatters the
    recall timing), plus per-recollection direction and a **harmony**
    control that pitch-quantizes recalled fragments from consonant
    (unison and octaves, locked in tune with the source) through fifths
    and thirds up to a fully inharmonic detune, and equal-power mix and
    output. Playback is anti-click throughout: pitch is quantized rather
    than freely detuned, heads are never stolen mid-note, dropouts and
    fades ramp, the nearest-neighbour interpolation only appears at high
    age, and recall stays a guard band behind the write head. CV for
    all ten continuous controls (macros, direction, mix, output,
    harmony); freeze, event and clear with their
    gate/trigger inputs; event, envelope and chaos outputs; and a linear
    tape display of stored energy, the write head and recall flashes.
    The feedback path is bounded by soft saturation, DC blocking and
    non-finite guards. Beyond the MVP it implements the design
    document's later-version features: a memory-descriptor pool with
    per-region integrity (decaying as the write head passes back over a
    region) and wear-per-recollection (each replay adds permanent
    degradation), sonic-similarity weighting in breathe mode, Hermite
    interpolation that morphs toward nearest-neighbour with age,
    dropouts at high age, a modulated all-pass diffusion network with
    stereo crossfeed, cross-fed feedback, and event-centred / region /
    sub-region selection with mode-dependent pre/post-roll padding.
    Every continuous control has CV, and a MEMORY OUT taps the recalled
    signal pre-smear. A **src** switch chooses what the recall engine
    listens to (dry / mix / wet - wet is self-triggering), and an **fb**
    trimpot feeds the wet output back into the record path up into
    bounded self-oscillation. The full context menu is present: quality (Eco/Standard/
    High descriptor pool), buffer size (4/8/16/32 s), remanence
    retention, sediment input amount and character (soft/tape/fold),
    freeze behaviour, mono output, random seed with reseed, chaos-out
    stepped/bipolar, safety toggles, and bypass/patch memory options.
    The audio buffer is saved with the patch only when opted in;
    otherwise just the seed persists, keeping behaviour reproducible.
    Ships the seven factory presets from the document. 26 HP.

## [2.11.0] - 2026-07-23
### Added
  - **quadrare**, a new module: a Walsh-Hadamard codec with the
    transform domain brought out on jacks. Audio is cut into
    non-overlapping blocks, transformed into Walsh coefficients,
    handed to you, and transformed back; left alone the round trip is
    transparent to float precision and **res** sits at zero. Walsh
    functions are square waves, so a coefficient describes the sign
    structure of a short block rather than a frequency band, and the
    reconstruction is stacked squares rather than sinusoids: expect
    blockiness and grit, not a smooth EQ.
    Sixteen bipolar sliders own the lowest sixteen coefficients
    outright, one each, and **size** decides how far into the low end
    that window reaches: the whole spectrum at 16 samples per block,
    down to 0-750 Hz at 512, with 0-1500 Hz at 93.8 Hz per slider in
    the middle. Because only sixteen coefficients are ever exposed,
    every **coeff out** and **coeff in** jack is mono at every size.
    Patch one straight into the other and nothing changes, exactly;
    put a slew, a sample and hold or another quadrare in between and
    you are processing the transform domain itself. Driving **coeff
    in** with no audio at all turns the inverse transform into a Walsh
    oscillator. The **above** switch passes or mutes everything
    outside the window, which is either transparency or a lowpass at
    the window edge. **keep** retains only the largest coefficients
    and **quant** coarsens them onto a grid: the two lossy stages of a
    real transform codec, both acting on the whole block, and
    together the module at its most destroyed. **comp** breaks the
    output into its sixteen contributions as audio, **res** carries
    what was thrown away, and a row of buttons under the columns steps
    each slider through +1, 0 and -1, because on a bipolar slider the
    mute position is in the middle of the travel where a hand cannot
    find it.
    The module runs two blocks behind rather than one. Rack copies
    cable voltages once per frame and steps modules in arbitrary
    order, so a **coeff out** patched back to **coeff in** is a
    feedback cable and cannot return a block's coefficients within
    that same block; waiting a full block is what keeps the insert
    exact.

### Fixed
  - **MMCCCXCIX**: the forsitan logo was 0.06 mm off the panel's
    centreline, and the **out** badge 0.2 mm off from the jack and
    label it contains. Both are now where the panel grammar says, which
    also opens the logo-to-badge gap from 1.43 mm to 1.69 mm
  - **scando**: the **out** badge sat 0.04 mm too close to the
    bottom-right screw. The jack could not move - it is aligned with
    the four CV inputs on its row - so the badge and its label went up
    0.35 mm together, which keeps the 1 mm text padding and leaves
    ~1.1 mm to both the screw and the jack above
  - **perge**: the **mode** label sat 0.3 mm below its switch against
    a 1 mm minimum. The panel audit had been modelling a 4x10 mm slide
    switch as a radius-2.3 circle and could not see it; it now carries
    true rectangular bounds for switches and sliders, which is what
    turned this up

## [2.10.0] - 2026-07-23
### Added
  - **vespae**, a new module: the Wasp filter - the state-variable
    filter Chris Huggett designed for the 1978 EDP Wasp, in its
    Doepfer A-124 form. Built from CD4069 CMOS inverters instead of
    op-amps and run from a single unipolar supply, both to save money,
    and dirty for exactly those reasons: the inverters clip
    asymmetrically about a switching threshold that is not quite
    mid-supply, the OTAs saturate and drag the cutoff down with the
    signal, and a diode pair across the resonance network clamps the
    feedback once it gets loud. **lp**, **bp**, **hp** and **notch**
    come out simultaneously, and a fifth output **mix** is the
    A-124's own: a passive pot crossfading the lowpass and highpass
    nodes, with a CV input as on the A-124-2. It is not just a fader
    between two sounds - blending a lowpass and a highpass always
    leaves a null, and it slides from above the cutoff, through it at
    the centre, to below it, which is the manual's "asymmetrical /
    symmetrical / asymmetrical notch". An LFO on the mix CV is a
    passable phaser, and one you can move the cutoff under.
    **drive** is the Wasp's own level pot (unity at noon, where a
    ±5 V signal sits right at the rails);
    **grit** is the supply headroom, morphing between the soft
    tanh-dominated compression of a roomy rail and the hard slam of a
    mean one, and deciding how long the diode clamp lets the resonance
    run. The circuit's quirks are kept, not smoothed: maximum Q falls
    as the filter opens (≈ 10.3 at 640 Hz, ≈ 3.9 at 10 kHz), the
    resonance path is a frequency-dependent shelf rather than a plain
    gain, and the mix null smears from −70 dB to −10 dB as you drive
    it. Self-oscillation is a deliberate addition: the A-124 manual
    is explicit that the hardware cannot do it, but the last tenth of
    the **res** travel cancels the residual damping so this one sings,
    tracking 1 V/oct and drifting flat as it gets loud.
    Two trimpots are mods rather than emulation: **bias** walks the
    CD4069's switching point further off mid-supply so the two halves
    of the wave clip at different levels and the rasp turns
    even-harmonic (even/odd harmonic ratio 0.07 → 2.7 driven hard,
    with the level moving under 2 %), and **hiss** raises the inverter
    noise inside the loop, which does nothing to a loud signal but
    wanders the operating point of a loop that is close to oscillating
    (non-harmonic energy 0.4 % → 7.7 % just short of
    self-oscillation). They act in opposite regimes on purpose.
    Oversampling 1×–16× in the context menu, default 2×, about 1 % of
    one core. Topology, component values and nonlinearity shapes from
    Köper, Holters, Esqueda and Parker, "A Virtual Analog Model of the
    EDP Wasp VCF" (DAFx-22); see doc/vespae.md for what is modelled,
    simplified and deliberately changed
  - **tabes**: **dub**, an overdub button and gate with a **lvl**
    trimpot. The live input is added at the write head, so layers can
    be built up over the loop while the whole stack keeps decaying.
    The dub is laid down clean and only starts dulling on the passes
    that follow; it is added before the tape's saturation bound, so
    stacked layers compress into the ceiling instead of clipping.
    As on real tape, recording also partly erases what is already
    there, and the amount is the record level itself rather than a
    separate control: **lvl** low is gentle sound-on-sound, noon is
    the classic self-limiting balance, full is a punch-in replace,
    zero is rehearse. Punch in and out ride a ~10 ms ramp so no step
    is baked into the tape, and the input is monitored while dubbing
    in the default monitor mode. Inert while recording and on blank
    tape. **splice** is unchanged and still restores the original
    take, so it discards every dub along with the wear

## [2.9.0] - 2026-07-20
### Added
  - **vorax**, a new module: feedback drone synthesizer, a port of
    Synthux Academy's Audrey II (MIT firmware by Nick Donadson /
    Infrasonic Audio) - a Karplus-Strong string fed inaudible white
    noise self-excites inside a feedback loop of overdrive, LPF/HPF,
    ReverbSc reverb and a 1–100 ms "body" delay (right channel offset
    4 samples for stereo width); a tape-style echo outside the loop
    (50 ms–5 s, each repeat bandpassed and soft-clipped, feedback to
    1.5) with a half-time doppler switch; audio input into the loop,
    CV over pitch (V/oct), feedback gain, LPF cutoff and echo time
  - **textor**, a new module: one-knob loop weaver, a behavioral clone
    of the Fieldtone Weaver Modular, its engine tuned against signal
    analysis of published demos - captures two seconds of audio and
    weaves it into a loop of three elements (warp/weft/fleck, level
    knobs and gate outputs each): periodic clock-divider-like strands
    with per-roll random tempo (~45–300 ms steps) and loop span, soft
    asymmetric fragment envelopes, semitone-quantized pitch (random or
    sympathetic-root, panel switch), a nearly mono field with slow
    spatial drift, per-repeat jitter/mutation so loops evolve (menu:
    frozen / slow / fast, default slow), and on
    most rolls (about two in three) one element carrying decaying
    delay repeats; every movement
    of the weave knob weaves a new loop (reset and record zones at the
    knob's start, no undo), a capture landing on a silent loom starts
    playing by itself, the weave input rerolls on any CV change, a
    clock input paces the steps, and the hardware's
    restart-on-every-reroll knob-sweep behavior is a context-menu
    option (off by default); texture/rhythm switch re-renders the same
    weave; the sample is deliberately not saved with the patch, only
    the weave's seed
  - **imber**, a new module: generative rain, inspired by Giorgio
    Sancristoforo's Haiku (architecture, timing model, effect designs
    and voice behavior reconstructed by analysis of the original; sound
    material tuned by ear, procedurally generated at seed time by a
    worker thread, never loaded from disk) - 8 looping sample players
    on a 2D field where position is routing: a player sounds only when
    a clock is within REACH (5 divisions 2n–32n, all drunk-jittered,
    the bound division sets how fast its loop window churns) and picks
    up every effect within reach (rev/lpf/hpf/bpf/bit/dly/grn/rvb, in
    Haiku's fixed order); clocks and FX live in two morphable rolled
    constellations (reroll/nudge buttons + triggers, stratified
    placement); aligned players couple (sync read heads / sync loop
    windows / diagonal jump swaps, COUPLE macro); per-player X/Y/CHG
    knobs + ½/1/2 speed and division-colored activity LED, poly X/Y CV
    (channel N → player N); skip voice (CD-skip material on the 8th
    grid) and micro voice (tiny one-shots, INSTAB macro for the
    change/variability/division-drift trio); master chain of tube
    warmth → bitcrush → gated noise inject → tape wow/flutter/age →
    soft limiter at −1 dBFS; RND (constellations + all faders except
    VOL), RESEED (new 64+64+64 bank in the background), CLR; five
    jittered gate outs, skip/micro outs, field display with bank
    progress; bank seed + constellations saved with the patch unless
    the Ephemeral menu option is on
  - **sylla**, a new module: random sample generator and player, the
    standalone voice of imber's generator library - FAMILY snap knob
    (drone, pad, fragment, bell, ambient, glitch, karplus, skip,
    micro), GEN button/trigger renders a brand new sample in a worker
    thread (busy LED, the old sample keeps playing), SPEED 0.1–2×
    with 1 V/oct CV, LEN play window, loop/one-shot and trig/gate
    modes, free-running loop when unpatched, EOC trigger out; only
    the seed is saved, a reload regenerates the identical sound
  - **guttur**, a new module: chaotic resonator drone, a port of Tom
    Mudd's Gutter Synthesis (GPL-3, also drawing on the SuperCollider
    port by Mads Kjeldgaard and Scott Carver, whose oversampling
    classes are Jatin Chowdhury's from ChowDSP-VCV) - a forced damped
    Duffing oscillator whose forcing loop runs *through* two banks of
    24 resonant bandpass biquads, so oscillator and resonators are one
    coupled chaotic system; the historic quirks are kept faithfully
    (Q indexed per filter in the biquad normalization but per bank in
    the gain terms, one Q array shared between banks, the chaos
    "lowpass" that is really a differencing step, the output tapped
    from the filter sum before the distortion), while the SC port's
    fasttan mistuning (a factor of pi) and the atan-approx 0/0 at zero
    are not; five chaos knobs (drive/tone/damp/rate/smooth) with
    attenuverted CV, resonator macros over the 20 factory banks from
    the original Max patch (per-bank select with glided morphing,
    pitch with 1 V/oct, master Q, seeded per-filter spread scatter
    saved with the patch and re-rolled by Randomize, bank gains,
    level), runtime-switchable distortion (five types, oversampled,
    1x-16x menu), filters-off raw-Duffing mode, reset button/trigger
    that re-ignites the chaos, audio input that replaces the internal
    sine forcing when patched, and a DUFF output carrying the raw
    chaotic state as a modulation source

## [2.8.0] - 2026-07-16
### Added
  - **perge**, a new module: stereo dynamic sampler and multi-effect,
    a from-scratch homage to the AC noises / BunkerNoise CONTINUA pedal -
    threshold-gated capture with sensitivity, attack and release shaping
    the dynamics-driven repeats (plus a capture gate forcing captures by
    hand); tempo knob (CV addable) or external clock
    (with multiplier menu); random per-repeat octave/fifth pitch shifts; sustain
    with a freeze zone (plus freeze button/gate); bipolar glitch/dimension
    (tempo accelerations vs. up to three layered samples), lofi/crush,
    reverb/smear (with decay) and LP/HP tilt filter; stereo spread;
    standard/reverse/tail repeats modes (panel switch); a grain-cap menu (on by default)
    that keeps each repeat to one tempo interval, or off to replay whole
    captured notes; an in-fx knob routing dry signal into the FX
    section; momentary tilt warble (button/gate); the tempo grid resyncs
    on each new capture, to the note end (default: the first repeat lands
    one interval after the note) or the note start, or off (menu)

## [2.7.6] - 2026-07-15
### Fixed
  - tabes: **eoc** and **ramp** now follow the audible head chain instead of
    the write head. With **overlap** up, a new head starts every
    loop − overlap samples, so the heard repeat is shorter than the tape
    rotation; eoc fires at each heard restart and ramp cycles once per
    repeat, instead of drifting against the audio. At overlap 0 nothing
    changes. **age** still steps once per full tape rotation (the aging
    pass), so that clock is not lost.
  - tabes: pressing **rec** with **overlap** up no longer clicks. The
    playback→monitor crossfade snapshot now retraces the overlap head chain
    (both heads, equal-power blend) the same way splice does, instead of
    reading from the write head's position.

## [2.7.5] - 2026-07-15
### Added
  - ululo gains CV inputs for **dist**, **decay** and **tone** (0.1/V, full
    knob sweep over 10V, added to the knob and clamped). dist CV moves the
    player in front of the amp with a doppler-like smear, decay CV palm-mutes
    or frees the strings, tone CV is a wah. The three jacks form a second CV
    row on the same 8HP panel (knob rows tightened to fit); the new inputs
    are appended after the existing ones, so saved patches keep their cables.
    drive stays knob-only: inside the self-limiting loop it mostly changes
    loudness, and in the metaphor it's an amp knob you set once.

## [2.7.4] - 2026-07-15
### Added
  - tabes grows to 12HP and gains four things: a **loop overlap** control -
    two play heads take turns playing the loop straight through, each new one
    starting *overlap* before the last ends and crossfading (equal power) where
    they meet, so at zero they play back to back and at the max the next repeat
    begins when the current head is halfway (the tape still ages underneath);
    an **FX send/return** whose returned signal is re-recorded onto the tape
    and so compounds pass over pass (a reverb blooms, a shifter spirals),
    bounded so a hot effect saturates into a drone instead of exploding, with a
    **send** mix knob (default 50%) + CV; a **ramp** output giving the play head
    as a loop-locked 0–10V saw (a phasor synced to eoc, clean of wow); and a
    **wow CV** input to match the existing decay CV. New I/O is appended, so
    existing tabes patches keep their mapping. The FX loop only engages when
    both **send** and **return** are patched, so a stray return can't overwrite
    the tape.
### Fixed
  - tabes: splicing no longer clicks. Restoring the pristine tape is a source
    switch (the aged read jumps to the fresh one in level and timbre), and the
    old ~2 ms additive bridge only cancelled the amplitude step, leaving a
    slope/timbre transient that could also be clipped by the output clamp. It
    now crossfades over ~10 ms between a snapshot of the aged output and the
    restored pristine tape, the same technique used for the record seam.

## [2.7.3] - 2026-07-14
### Added
  - tabes is now polyphonic: the audio in/out carry a poly cable, so a
    2-channel signal records and plays back as a coherent stereo tape (up to
    16 tracks). One shared transport drives every track - same wow/flutter,
    dropouts, seam and rec crossfade - so stereo stays phase-locked in a way
    two mono tabes never could. The tape width is fixed when you record it
    (from the input's channel count) and the output follows it; hiss is
    independent per track. AGE and EOC stay monophonic.

## [2.7.2] - 2026-07-14
### Changed
  - tabes: the default monitor mode also passes the input through while the
    tape is empty (before the first recording, after "Clear loop", after a
    too-short recording), so the module is never a dead end in a chain; the
    menu entry is now called "While recording or empty"
### Fixed
  - tabes: pressing rec no longer thumps. The monitor/playback handoff is now
    a ~10 ms crossfade rather than a step: rec-start reads the loop's
    continuation from a snapshot (recording is overwriting the tape) and fades
    it under the input monitor; rec-stop fades the monitor into the loop. The
    old additive bridge cancelled the click but left a low-frequency pulse at
    each press (worst near a couple of volts against a half-volt signal); the
    crossfade stays near the signal's own baseline. Splice keeps the bridge.

## [2.7.1] - 2026-07-14
### Fixed
  - **tabes** is now clickless: stopping a recording crossfades the loop's
    head with the live input over the first ~10 ms of playback, so the seam
    no longer clicks when the end of the recording doesn't align with the
    beginning (the pristine copy gets the same treatment, so splice stays
    clean too); abrupt output source switches (record start, record stop
    with muted monitoring, splice on aged tape) are bridged with a short
    declick ramp

## [2.7.0] - 2026-07-11
### Added
  - **rete**, a new module: feedback integrator network (after Nathan Ho's
    topology) - eight leaky integrators into a fixed random 8×8 mixing
    matrix, DC-blocking highpasses and clippers in a one-sample feedback
    loop; per-node gain knobs + CVs, leak and matrix-drive controls, excite
    input, matrix re-roll button/trigger with the seed saved in the patch,
    stereo spread and 8-channel poly outputs
  - **ululo**, a new module: feedback guitar (after Nathaniel Virgo's
    "Guitar feedback emulation") - an amp-distance delay feeds six
    comb-filter strings, tone/highpass filters and a saturating amp stage
    close the howling loop; strings retunable by polyphonic V/oct (chords
    repeat an octave up on spare strings), whammy bend, external audio in
  - **tabes**, a new module: disintegration looper - the write head
    re-records a slightly worse copy on every pass (HF loss, saturation,
    level sag, hiss, age-dependent dropouts, wow/flutter); splice restores
    the kept pristine recording; AGE CV and EOC trigger outputs; input
    monitoring follows recording by default (menu: While recording /
    Always / Never)
  - **lustro**, a new module: scanned filter - scando's mass-spring string
    drives the band gains of a 16-band resonant filterbank processing
    external audio; pluck or drive the string and the spectrum moves with
    the physics
  - **bulla**, a new module: Rob Hordijk's Blippoo Box - two
    cross-modulating triangle oscillators, two runglers (shift registers
    with 3-bit DACs) and a twin-peak filter on the oscillators' comparator;
    rungler CV output, 1V/oct CVs for oscillators and filter peaks
  - test: `new_modules_smoke`, an offline harness driving all five new
    modules through process() and checking NaNs, levels, self-oscillation,
    loop decay/splice and pluck response
  - scando, lustro: EXCITE buttons on the panel - a manual hammer hit,
    same as a trigger on the exc jack
  - tools: `panel-editor/panel_audit.py`, a clearance/overlap checker for
    @layout panels (true widget sizes, circle geometry, real OCR-A widths)
### Changed
  - panel polish across the collection: consistent label offsets (jack
    +7.5mm, knob +8.5mm, big knob +11.5mm, button +7mm), output-level LEDs
    at the top-right corner of their output badge (one per badge on stereo
    pairs), corrected widget sizes in the panel editor, label nudges on
    scando/MMCCCXCIX/dræn, and pellicula's left-gutter text placement plus
    a badge-grey output bar

## [2.6.16] - 2026-07-10
### Added
  - test: `draen_sweep`, an offline octave sweep (27.5 Hz → 3.52 kHz) of both
    dræn engine banks reporting per-channel DC, AC RMS, peak and NaN counts
  - MMCCCXCIX: delta-sigma oversampling selectable from the context menu
    (1×/2×/4×/8×/16×, saved with the patch); the new default 8× sounds
    identical to the previous hardcoded 16× at half the CPU
### Changed
  - MMCCCXCIX: the delta-sigma loop and parameter handling were optimized
    (dead demod pole removed, cheaper TPDF dither, single-pass RAM bit
    exchange, coefficient math only runs while a knob/CV moves); combined
    with the 8× default the module's CPU use drops to roughly a third
### Fixed
  - dræn: a MinBLEP discontinuity landing within float rounding of a sample
    boundary read past the impulse table and permanently NaN'd the voice
    (the thx engine reliably died above ~1.7 kHz)
  - dræn: DC offsets in twelve dronecaster-bank engines (sunno reached -0.85
    at 27.5 Hz) removed with output DC blockers, leaving the SynthDef-faithful
    interiors untouched
  - dræn: the band-limited saw leaked DC proportional to its frequency (a
    minBLEP residual artifact), audible as offset on saw-heavy engines in
    both banks (wall, anthem, supersaw)
  - dræn: DC offsets across the hyf bank - feedback loops (mirror, wire,
    quill, rain, pulsework, hive), tracking lowpasses over noise (turbine,
    ember), waveshaping and near-zero PM sidebands (root, sputter, aster)
    now go through DC blockers; existing blockers relaxed to a 7.6 Hz cutoff
    so 27.5 Hz fundamentals keep their level
  - dræn: hyf engine levels no longer swing with pitch - engines whose
    loudness genuinely depends on hz (choir, breath, bowl, gong, tide, rain,
    mirror, pulsework, frost) get an octave-table makeup gain interpolated
    in log2(hz); quill's gain doubled (its old level was mostly the drift)

## [2.6.15] - 2026-07-09
### Added
  - limen: `get_module_info` protocol command - the metadata Rack shows in a
    module's right-click Info menu: model description, tags and links, plus
    the owning plugin's brand, version, license, author and URLs
### Changed
  - tools: the limen CLI clients (former `tools/cli/`) moved to their own
    repository, [gosub/limen-tools](https://github.com/gosub/limen-tools),
    renamed `limen` → `limen-cli`, with a new `info` command, Windows
    support, and CI-built binaries for Linux/Windows/macOS on its releases
  - tools: loose scripts organized into `typography/`, `panels/` and
    `patches/` subdirectories

## [2.6.14] - 2026-07-09
### Added
  - cumuli: super-slow mode in the right-click menu - both rates 100x slower
    (0.0001 V/s to 1 V/s, center default 0.01 V/s), knob tooltips rescale,
    saved with the patch
### Fixed
  - dræn: loading a patch with a saved engine now fades that engine in from
    silence, instead of playing engine 0 first and fading out of it

## [2.6.13] - 2026-07-09
### Added
  - dræn: a second engine bank - **hyf** (Old English for *hive*), 37 original
    drone instruments built on the same UGEN layer, selectable from the
    right-click "Engine bank" menu and saved with the patch; switching banks
    fades like an engine change
  - the hyf roster deliberately covers ground the dronecaster set doesn't:
    binaural beating (beam), Shepard tones (shepard), CZ phase distortion
    (phase), wavefolding (fold, corona), formant/vowel drones (choir, breath,
    eclipse), octave-up shimmer feedback (halo), bowed and plucked strings
    (wire, quill, rain), singing bowls and gongs (bowl, gong), and
    environmental textures (tide, ember, veldt, frost, turbine)
  - all 37 verified: level-matched to the first bank, no NaNs, feedback
    engines stable over 60 s at 40/440 Hz; the whole bank is light on CPU
    (every engine ≤ 1.4% of real time at 48 kHz)

## [2.6.12] - 2026-07-09
### Changed
  - dræn: DSP optimization pass, ~26% less CPU overall and the heaviest engine
    (hecker) cut from 8.8% to 2.7% of real time - filter and lag coefficients
    (biquad, Ringz, MoogFF, SVF, BAllPass, Lag/LagUD, Amplitude) now refresh on
    16-sample blocks instead of every sample (SC itself uses 64-sample control
    blocks, so this is finer-grained than the original), Env.perc advances its
    exponential shape incrementally, and hecker's pow/trig control mappings are
    evaluated at the same block rate
  - verified against the pre-optimization build: per-engine RMS unchanged
    within ±0.2%, all feedback engines stable over 60 s at 40/440 Hz

## [2.6.11] - 2026-07-09
### Added
  - dræn: the last four dronecaster engines, all @zebra - **unmemqua** (28-partial
    Klank torn by breathing filters), **uneablin** (cross-delayed PM sine ring
    with waveshape morphing), **unwealne** (wandering pulses octave-shifted
    through a 13-ratio bank), and **unreanth** (buffer-sequenced sine fades over
    ring-mod saws and a long pitch-smeared feedback delay) - **completing the
    full 37-engine dronecaster roster**
  - draen_ugens.hpp gains PitchShift (two-tap granular shifter), LagUD, and the
    distort / InsideOut / DiodeRingMod waveshapers; Ringz gains an SC-exact
    un-normalized mode (long partials ring louder, as in SC's Klank)

## [2.6.10] - 2026-07-09
### Added
  - dræn: two more dronecaster engines - **takita** (@sixolet, a self-clocked
    flip-flop drum language of resonant filtered clicks) and **twin pks**
    (oscillator-free tape-noise horror: compressed, band-passed, wow/fluttered,
    saturated and bit-crushed)
  - draen_ugens.hpp gains Phasor (resettable ramp) and Decimator (sample-rate /
    bit-depth reducer)

## [2.6.9] - 2026-07-09
### Added
  - dræn: three more dronecaster engines - **sunno** (Karplus-Strong doom
    guitars through crossover distortion and cascaded tanh stages), **nautilus**
    (@taubaland, Lorenz-driven sine-grain clouds), and **drumm**
    (@infinitedigits, crossfading bass/melodic layers in pumping Freeverb)
  - draen_ugens.hpp gains Pluck (Karplus-Strong), LorenzL (sub-stepped Euler with
    divergence guard), FBSineN, a high-shelf biquad, and crossover-distortion and
    sine-shaper waveshapers

## [2.6.8] - 2026-07-08
### Added
  - dræn: three more dronecaster engines - **eno** (@infinitedigits, Music for
    Airports: chorused chord saws, a Klank, and a comb-string "piano" walking
    Eno's note rows), **belong** (@infinitedigits, saws overdubbing a 16-beat
    tape loop, with a kick gated behind amp > 0.7), and **ruins** (@rplktr &
    @sixolet, self-clocked metallic FM hits in a long wow-and-flutter wash)
  - draen_ugens.hpp gains Decay2, Compander, a peaking-EQ and resonant-highpass
    biquad, and a GVerb approximation (8 damped combs, odd/even split to stereo)

## [2.6.7] - 2026-07-08
### Added
  - dræn: three more dronecaster engines - **gristle** (@infinitedigits, octave
    triangle-saws through a Greyhole cloud), **grove** (@sixolet, five self-gating
    pulsar-synthesis voices washed through Greyhole), and **shields**
    (@infinitedigits, double-combed saw pairs re-pitched off a slipping tape loop)
  - draen_ugens.hpp gains VarSaw, SetResetFF, Trig1, a curved Env.perc generator,
    a peak Limiter, the CombN-bank reverb block several engines share, and an
    approximation of Julian Parker's **Greyhole** (modulated allpass diffusers in
    a damped cross-fed stereo delay loop)

## [2.6.6] - 2026-07-08
### Added
  - dræn: four more dronecaster engines - **mt. zion** (@license, five S&H-wandering
    pulse harmonics), **mika** (@infinitedigits, allpass-retimed sine pings over a
    pulse+noise bass), **fieldsteel** (after Eli Fieldsteel's Tutorial 15, demand-
    picked band-passed saws with a resonant "marimba"), and **malone**
    (@infinitedigits, eight organ voices stepping a demand-sequenced chord table)
  - draen_ugens.hpp gains the demand-rate layer - Dseq, Drand, Dxrand and Dbrown
    generators polled on trigger edges - plus TExpRand, TDelay, CoinGate, an
    interpolated AllpassC and a midiratio helper

## [2.6.5] - 2026-07-08
### Added
  - dræn: two more dronecaster engines - **toshiya** (@infinitedigits, interval-
    jumping sines with a Klank resonator bank) and **magicicada** (@sixolet, a
    no-input-mixer feedback drone with crossfading delay banks)
  - draen_ugens.hpp gains Ringz (the resonator behind Klank), BrownNoise, a
    second-order BAllPass, a TPT state-variable filter (SVF), and an N-element
    SelectX crossfade

## [2.6.4] - 2026-07-08
### Added
  - dræn: three more dronecaster engines - **unrelacc** (@zebra, six Hénon-map
    chaotic oscillators in intervals), **dreamcrusher** (@infinitedigits, a
    no-input-mixer feedback drone), and **rehberg** (@infinitedigits, folded and
    DFM1-filtered tape-warble pulses drenched in Freeverb)
  - draen_ugens.hpp gains a faithful port of Jezar's public-domain **Freeverb**
    (8 damped combs → 4 allpasses per channel), plus HenonC, LFSaw, fold,
    Changed, Amplitude, OnePole, Balance2 and a DFM1 filter approximation

## [2.6.3] - 2026-07-08
### Added
  - dræn: four more dronecaster engines - **starlids** (@infinitedigits, PWM sub
    + 12 interval-stepping saws through a Moog ladder), **mt. lion** (@license,
    9 comb-resonated pulse voices driven by sample-and-held noise), **apparatus**
    (Josue Arias, clipped-triangle generators with mains hum and a crackle bed),
    and **eliane** (@sixolet, 7 sines phase-modulating in a feedback ring - an
    Éliane Radigue homage)
  - draen_ugens.hpp gains CombN, LFPulse, LFPar, Dust2, Crackle, and softclip /
    Rotate2 helpers; SC LocalIn/LocalOut is modelled as a one-sample feedback bus
### Fixed
  - draen_ugens.hpp: the per-voice RNG now avalanche-hashes its seed, so nearby
    seeds (s, s+7, …) decorrelate - xorshift alone gave correlated first outputs,
    which could e.g. clip all of Eliane's amplitude gates to zero (silence)
  - draen_ugens.hpp: combFeedback now handles negative decay times (negative
    feedback of equal magnitude), matching SC's comb behaviour

## [2.6.2] - 2026-07-08
### Added
  - dræn: two more dronecaster engines, both @infinitedigits - **coil**
    (12 Dust-triggered feedback-sine/noise voices through a long reverb) and
    **sachiko** (4 DPW-pulse voices modulated by slow triangle banks, into a
    global Moog ladder and reverb)
  - draen_ugens.hpp gains a reusable delay-line layer: interpolated delay lines,
    CombL/CombC feedback combs, Schroeder AllpassN, and a shared SchroederReverb
    (DelayN → 7×CombL → 4×AllpassN) - the reverb block copied across many
    dronecaster SynthDefs, now built once
  - draen_ugens.hpp also gains Impulse, Trig, TChoose, SinOscFB, a breakpoint
    EnvGen, an ASR attack env, a Moog ladder (MoogFF) and LeakDC
  - dræn: engine init now receives the sample rate, so delay-based engines size
    their buffers correctly and rebuild on sample-rate changes

## [2.6.1] - 2026-07-07
### Added
  - dræn: three more engines ported from dronecaster - **harm's way**
    (@moonblind, 16 amplitude-modulated harmonics), **thx** (@infinitedigits,
    the THX Deep Note sweep, with amp as the sweep position), and **hecker**
    (@infinitedigits, stereo banks of filtered white/pink noise)
  - dræn: per-engine makeup gain so engines are loudness-matched and switching
    between them no longer jumps levels
  - draen_ugens.hpp gains LFNoise2, WhiteNoise, PinkNoise, Dust, Latch, Lag
    (VarLag), BLowPass, and the Pan2 / SelectX / linexp / linlin / midicps
    helpers needed by the new engines

## [2.6.0] - 2026-07-07
### Added
  - dræn: drone synthesizer, a port of the dronecaster norns instrument
    (github.com/northern-information/dronecaster, GPL-3.0). A bank of drone
    engines is played from two controls, fundamental (hz) and level (amp), with
    a third selecting the engine; switching fades the current engine down and
    the next one up, mirroring dronecaster's SynthSocket
  - dræn: hz knob + CV (right-click switches the CV input between 1V/oct and
    linear 100 Hz/V), amp knob + CV, and an engine knob + CV with a runtime
    display of the selected engine's name
  - dræn: fade time selectable from the context menu (0.25 s .. 8 s)
  - dræn: initial engine roster - sine, square, triangle, supersaw - ported
    faithfully from the original SynthDefs, with author credits preserved
  - a reusable SuperCollider-UGEN DSP layer (src/draen_ugens.hpp) underpins the
    engines: SinOsc, LFTri, band-limited Saw/Pulse (via Rack's MinBLEP), the
    SC second-order filters over Rack's biquad, LFNoise0/1 and Splay - a
    vocabulary for future SC-to-C++ ports

## [2.5.1] - 2026-07-07
### Added
  - pellicula: "Shift all samples +8 / -8" context-menu actions advance or rewind
    every voice's sample selection by 8, wrapping at 64 - from the default 1-8 each
    click steps the whole module to the next contiguous bank, to audition a 64-sample
    kit eight sounds at a time

## [2.5.0] - 2026-07-07
### Added
  - pellicula: "exploded" 8-voice one-shot drum sampler in the spirit of the Erica
    Synths Pico DRUM sample-player engine, rebuilt clean-room from the published
    manual (12-bit / 44.1 kHz character, pitch, decay and level per voice)
  - pellicula: full control matrix - every voice has a knob and a CV input for
    sample-select, pitch, decay and level, plus a manual trig button and a trig input
  - pellicula: poly normalling - each input row has a poly jack (channel N drives
    voice N) alongside 8 mono jacks; a patched mono jack overrides its voice
  - pellicula: sample-select is 1V/oct semitone-quantized (0 V = the knob's sample)
  - pellicula: no samples are bundled - a global "kits folder" is set from the context
    menu, and each immediate subfolder is a selectable kit of up to 64 .wav files
    (mono/stereo, 8/16/24/32-bit int or float, any rate) ordered by filename; kits load
    on a background thread and swap in glitch-free, and the choice is saved with the patch
  - pellicula: per-voice outputs, an 8-channel poly output and a summed mix output
  - pellicula: per-voice choke groups and a 12-bit-playback toggle in the context menu
  - pellicula: 22HP matrix panel generated by tools/gen_pellicula_panel.py
### Fixed
  - panel-editor: resolve label characters through the font cmap so digits and
    punctuation bake correctly (previously only glyphs named by their character,
    i.e. letters, rendered)

## [2.4.0] - 2026-06-14
### Added
  - scando: scanned-synthesis oscillator (Verplank / Mathews / Shaw technique) - a
    fixed-end mass-spring string (the non-circular topology of Csound's scansyn /
    Qu-Bit Scanned) forms a slowly-evolving wavetable scanned at audio rate for a
    pitched, organically-shifting tone
  - scando: Mass, Stiffness, Damping, Centering and Hammer-shape controls reshape the
    string dynamics; Shape morphs the hammer between sine, saw, noise and dual-pulse
  - scando: Strength control drives the string continuously with the hammer shape for
    a self-sustaining tone; Update Rate sets the string's physics rate (~500 Hz–8 kHz)
  - scando: Fine tune (±7 semitones); Inject audio input with an In-Level attenuator
  - scando: EXCITE trigger hammers the string to the current shape (a pluck)
  - scando: 1V/oct pitch input and CV inputs for mass, stiffness, damping, centering,
    shape, strength and rate
  - scando: audio output with a self-levelling limiter, level LED, 16HP panel

## [2.3.1] - 2026-06-14
### Added
  - limen: `hello` command - protocol version and capability discovery
  - limen: `get_param` command - read back a single parameter's value and metadata
  - limen: window/view commands `set_fullscreen`, `zoom_to_modules`, and `quit`, for scripting patch screenshots
  - cli: Python limen client (`tools/cli/limen.py`) alongside the C client
  - cli: subcommands for the new protocol commands (`hello`, `param`, `fullscreen`, `zoom`, `quit`)
  - tools: `gen_patches.py` and a minimal `patches/limen.vcv` that launches Rack straight into a server-enabled, controllable state
  - tools: `gen_title_paths.py` and `measure_text.py` for generating OCR-A panel titles
  - docs: README section on controlling Rack externally via limen, including the loopback-only security model

### Fixed
  - alea: guard against undefined behaviour when no modules are available

### Changed
  - tools: reorganised `tools/` into `cli/` and `panel-editor/`, with a panel-editor README

## [2.3.0] - 2026-05-09
### Added
  - MMCCCXCIX: PT2399 delay chip emulation with feedback send/return loop
  - MMCCCXCIX: CV inputs for all parameters (time, feedback, mix, brightness, fb loop mix)
  - MMCCCXCIX: external feedback send/return loop with normalled bypass and blend control
  - MMCCCXCIX: soft compressor on wet output to limit self-oscillation amplitude
  - tools: panel-editor.py - browser-based drag-and-drop panel layout editor

## [2.2.1] - 2026-03-14
### Added
  - limen: `list_ports` command to query input/output port names by module id
  - limen: `list_models` command to enumerate available models (optional plugin filter)
  - limen: module filter and verbose mode (`outputModuleName`, `outputPortName`, etc.) for `list_cables`
  - cli: cable id prefix resolution for `disconnect`
  - docs: per-module documentation pages in `doc/`
  - docs: Latin naming section and About page in readme

## [2.2.0] - 2026-03-08
### Added
  - limen: TCP + JSON control interface for controlling VCV Rack from external tools
  - limen: right-click menu to enable/disable server and select TCP port
  - cli: limen command-line client (list modules/plugins, add/remove modules, connect/disconnect cables)

### Fixed
  - limen: Windows (win-x64) build compatibility via Winsock2 shim

## [2.1.0] - 2023-01-10
### Added
  - cumuli: reset input gate and button
  - cumuli: up and down buttons
  - cumuli: monopolar/bipolar selector

## [2.0.2] - 2023-01-01
### Fixed
  - cumuli: corrected z-order of output white outline

### Changed
  - forsitan: updated github action build script (arm64 support)

## [2.0.1] - 2022-02-07
### Added
  - readme: screenshots of v2.0
  - interea: bypass behaviour
  - interea, cumuli, deinde, pavo: labels to lights, inputs, outputs

## [2.0.0] - 2022-01-30
### Changed
 - forsitan: recompiled the plugin with Rack SDK v2.0.x

### Fixed
 - alea: modified module spawn code to compile with Rack v2.0.x

## [1.4.2] - 2021-05-16
### Changed
- alea: simplified panel svg code
- cumuli: simplified panel svg code
- deinde: simplified panel svg code
- pavo: simplified panel svg code

### Fixed
- plugin.json: corrected the link to the CHANGELOG on github
- changelog: fixed sub-headers indentation

## [1.4.1] - 2021-05-13
### Fixed
- interea: the selection of the chord quality when the harmonic option
is on is now based on the V/Octave input only, using thus the frequency
knob as the root note of the scale.
