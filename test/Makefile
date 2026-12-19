# Offline test harnesses. They link against libRack from the SDK
# (RACK_DIR must be set, as for the plugin build itself).
RACK_DIR ?= ../../Rack-SDK

CXXFLAGS += -O2 -std=c++11 -I$(RACK_DIR)/include -I$(RACK_DIR)/dep/include
LDFLAGS += -L$(RACK_DIR) -lRack -Wl,-rpath,$(RACK_DIR)

# One smoke binary per module: `make -j` builds them in parallel and a change
# to one module only rebuilds its own harness.
SMOKE_MODULES = draen rete ululo tabes lustro bulla perge vorax textor imber sylla \
                guttur vespae quadrare vestigia antrum caligo raucus tundo \
                cartilago scrupea viginti gradus materiae aether vates artifex \
                radix olim nodi rubigo spira venefica libella \
                cumuli medulla fides lusor farrago locus adest
SMOKE_BINS = $(addprefix smoke_,$(SMOKE_MODULES))

# Cross-module harnesses, run by `check` alongside the per-module ones.
# smoke_oom drives imber and sylla against a render they cannot allocate.
# The invariant harnesses are property-based rather than per-point: they
# randomize and sweep the whole control space and assert invariants over it.
CROSS_BINS = smoke_oom caligo_invariants raucus_invariants tundo_invariants \
             cartilago_invariants scrupea_invariants viginti_invariants \
             vates_invariants

all: draen_sweep perge_render guttur_probe vespae_probe antrum_probe \
     caligo_probe raucus_probe tundo_probe cartilago_probe textor_probe \
     scrupea_probe viginti_probe materiae_probe materiae_presets materiae_random \
     aether_probe vates_probe artifex_probe radix_probe olim_probe nodi_probe \
     rubigo_probe spira_probe venefica_probe medulla_probe fides_probe \
     lusor_probe farrago_probe locus_probe $(SMOKE_BINS) $(CROSS_BINS)

# Every one of the 150 programs at the defaults: level, DC, centroid, CV OUT
# and the nearest other program, flagging silent and duplicate ones. It drives
# the engine header alone. `wav <dir>` and `tour <file>` are for listening.
radix_probe: radix_probe.cpp ../src/radix/radix.hpp
	$(CXX) $(CXXFLAGS) $< -o $@ $(LDFLAGS)

# The STEPS lock and its regeneration, SKIPS and the held step value, the
# clock (internal, external ratios, the return, RESET), the voice's decay
# times, PITCH, self-oscillation and RUST rate, and a fuzz over the controls.
# Drives the engine header alone; every command but `cpu` and `wav <dir>`
# exits nonzero on a failed check.
rubigo_probe: rubigo_probe.cpp ../src/rubigo/rubigo.hpp ../src/rubigo/reasoned.hpp
	$(CXX) $(CXXFLAGS) $< -o $@ $(LDFLAGS)

# TIME's law and the three taps, the chip's noise floor across TIME, the
# level per pass across DECAY, FILTER and ABSORB, the TONES sweep, CV OUT and
# INTERFERENCE, a fuzz, and `wav <dir>` to listen. Drives the engine header
# alone; every command but `cpu` and `wav` exits nonzero on a failed check.
venefica_probe: venefica_probe.cpp ../src/venefica/venefica.hpp ../src/venefica/glass.hpp
	$(CXX) $(CXXFLAGS) $< -o $@ $(LDFLAGS)

# fides spike: renders single notes to WAV (render, suite) from a profile in
# res/fides/, and prints hammer contact times and CPU per key. Drives the
# engine headers alone.
fides_probe: fides_probe.cpp $(wildcard ../src/fides/*.hpp)
	$(CXX) $(CXXFLAGS) $< -o $@ $(LDFLAGS)

# HPSS reconstruction (H + P + R = input) over every mask mode, where a sine,
# clicks and noise land, the 60 s stereo analysis time; then playback: 1x
# against the input, freeze, DELTA, reverse and its clicks, pitch, loop
# modes, a fuzz and `cpu`. Drives the headers alone; every command but `cpu`
# exits nonzero on a failed check.
medulla_probe: medulla_probe.cpp $(wildcard ../src/medulla/*.hpp)
	$(CXX) $(CXXFLAGS) $< -o $@ $(LDFLAGS)

# The generative pianist's engine: `gen` writes a MIDI file to listen to,
# `measure` counts what can be counted (key compliance in STRICT, range per
# hand, events per beat against DENSITY, velocity against ENERGY, timing
# against RUBATO, phrase lengths, drift from the clock at phrase boundaries,
# the same notes from the same seed, CPU). Drives the headers alone;
# `measure` exits nonzero on a failed check.
lusor_probe: lusor_probe.cpp $(wildcard ../src/lusor/*.hpp)
	$(CXX) $(CXXFLAGS) $< -o $@ $(LDFLAGS)

# The strange multi-effect's engines: `measure` checks every engine and
# variant (MIX at zero is the input, delayed by the reported latency; finite
# and under 12 V on five signals at the knobs' corners, HOLD on and off; the
# same seed giving the same samples), Wavesets with nothing to do passing the
# input through, Header's correct decode, and an engine switch without a
# jump; `cpu` per engine; `one ...` renders a file to listen. Drives the
# headers alone; `measure` exits nonzero on a failed check.
farrago_probe: farrago_probe.cpp $(wildcard ../src/farrago/*.hpp)
	$(CXX) $(CXXFLAGS) $< -o $@ $(LDFLAGS)

# The field-recording engines: `measure` checks every engine and variant at
# its defaults and corners (finite, audible, inside the swing), the same seed
# giving the same samples after any history, engine switches without a
# click, and DISTANCE lowering level and brightness; `cpu` per engine and
# quality; `wav <dir>`, `sweep <dir> <engine>` and `one ...` to listen.
# Drives the headers alone; `measure` exits nonzero on a failed check.
locus_probe: locus_probe.cpp $(wildcard ../src/locus/*.hpp)
	$(CXX) $(CXXFLAGS) $< -o $@ $(LDFLAGS)

# One circle's laps (each SPIRAL times the last, the converging one ending at
# the sum of its laps, TAPE's speed), FADE per first-lap length, the #22
# click measure over every lap mode, HOLD's loop, RATE and REACH, a fuzz, and
# `wav <in.wav> <dir>` to listen. Drives the engine header alone; every
# command but `cpu` and `wav` exits nonzero on a failed check.
spira_probe: spira_probe.cpp ../src/spira/spira.hpp
	$(CXX) $(CXXFLAGS) $< -o $@ $(LDFLAGS)

# Head positions, the loop's level per pass, the #22 click measure under
# TIME and SPREAD sweeps, and `wav <dir>` to listen. Drives the engine header
# alone; `heads`, `loop` and `clicks` exit nonzero on a failed check.
olim_probe: olim_probe.cpp ../src/olim/olim.hpp
	$(CXX) $(CXXFLAGS) $< -o $@ $(LDFLAGS)

# Stage activation times against a ramp, thresholds from lengths, EXT and a
# sixteen-step pair through one-sample cables, alias energy with the steps
# rounded and not, and the context menu's shapes. Drives the headers alone; every command but `cpu`
# and `wav <dir>` exits nonzero on a failed check.
nodi_probe: nodi_probe.cpp ../src/nodi/nodi.hpp ../src/nodi/shapes.hpp
	$(CXX) $(CXXFLAGS) $< -o $@ $(LDFLAGS)

# Measures and auditions the generated banks: every family of the four ported
# pages64 kit engines, the imber-derived tonal families, a whole six-bank set
# from one seed, and `wav <dir>` to write them out and listen.
vates_probe: vates_probe.cpp ../src/vates/kits.hpp ../src/vates/bank.hpp \
             ../src/imber/imber_gen.hpp ../src/imber/imber_dsp.hpp
	$(CXX) $(CXXFLAGS) $< -o $@ $(LDFLAGS)

# Drives the nine effects against one test signal: `sweep` compares them,
# `mode <n>` walks one across its knobs, `wav <dir>` writes them out to listen.
artifex_probe: artifex_probe.cpp ../src/artifex/core.hpp $(wildcard ../src/shared/*.hpp)
	$(CXX) $(CXXFLAGS) $< -o $@ $(LDFLAGS)

# Measurement and audition harness for the square-relation percussion voice.
# It drives the engine header alone and needs no Rack. `ops` is the one that
# earns its keep: the pairwise spectral distance between operators is what
# says whether the operator set is worth its knob positions.
materiae_probe: materiae_probe.cpp ../src/materiae_dsp.hpp
	$(CXX) $(CXXFLAGS) $< -o $@ $(LDFLAGS)

# Loads the factory presets back into a real module and measures them: audible,
# inside the swing, finite, and no two of them the same sound.
materiae_presets: materiae_presets.cpp smoke_harness.hpp ../src/materiae.cpp \
                  ../src/materiae_dsp.hpp
	$(CXX) $(CXXFLAGS) $< -o $@ $(LDFLAGS)

# What Ctrl-R actually gives you: how many uniform randomizations come out
# inaudible and which knobs are responsible, plus level against the GAIN knob.
materiae_random: materiae_random.cpp smoke_harness.hpp ../src/materiae.cpp \
                 ../src/materiae_dsp.hpp
	$(CXX) $(CXXFLAGS) $< -o $@ $(LDFLAGS)

draen_sweep: draen_sweep.cpp ../src/draen_ugens.hpp ../src/draen_engines.hpp ../src/draen_alt_engines.hpp
	$(CXX) $(CXXFLAGS) $< -o $@ $(LDFLAGS)

perge_render: perge_render.cpp ../src/perge.cpp
	$(CXX) $(CXXFLAGS) $< -o $@ $(LDFLAGS)

guttur_probe: guttur_probe.cpp smoke_harness.hpp ../src/guttur.cpp $(wildcard ../src/guttur/*.hpp)
	$(CXX) $(CXXFLAGS) $< -o $@ $(LDFLAGS)

# Measurement harness for the Wasp filter: response, Q vs cutoff, THD,
# self-oscillation. Built by `make all`, not run by `make check`.
vespae_probe: vespae_probe.cpp smoke_harness.hpp ../src/vespae.cpp $(wildcard ../src/guttur/*.hpp)
	$(CXX) $(CXXFLAGS) $< -o $@ $(LDFLAGS)

# Measurement harness for the reverb: RT60 vs decay/size/absorb, echo
# density, tail brightness, stereo correlation. Built by `make all`.
antrum_probe: antrum_probe.cpp smoke_harness.hpp ../src/antrum.cpp ../src/antrum_dsp.hpp
	$(CXX) $(CXXFLAGS) $< -o $@ $(LDFLAGS)

# Measurement harness for the echo: echo timing, decay per pass, diffusion
# density, stereo width vs. spin, drift excursion. Built by `make all`.
caligo_probe: caligo_probe.cpp smoke_harness.hpp ../src/caligo.cpp ../src/caligo_dsp.hpp
	$(CXX) $(CXXFLAGS) $< -o $@ $(LDFLAGS)

# Measurement harness for the fuzz: tone stack response against the published
# figures, diode table accuracy, gain structure. Built by `make all`.
raucus_probe: raucus_probe.cpp smoke_harness.hpp ../src/raucus.cpp ../src/raucus_dsp.hpp $(wildcard ../src/guttur/*.hpp)
	$(CXX) $(CXXFLAGS) $< -o $@ $(LDFLAGS)

# Measurement harness for the Gristleizer: LFO alias floors and the polyBLAMP
# scale they fix, the FET transfer curve. Built by `make all`.
cartilago_probe: cartilago_probe.cpp smoke_harness.hpp ../src/cartilago.cpp $(wildcard ../src/guttur/*.hpp)
	$(CXX) $(CXXFLAGS) $< -o $@ $(LDFLAGS)

# Measurement harness for the drum voice: level and decay against the knob,
# harm staging, spread ratios, fold energy, pitch tracking, per-mode survey and
# a CPU figure. `--wav <dir>` dumps the five target sounds instead.
tundo_probe: tundo_probe.cpp smoke_harness.hpp ../src/tundo.cpp ../src/tundo_dsp.hpp
	$(CXX) $(CXXFLAGS) $< -o $@ $(LDFLAGS)

# Measurement harness for the weaver: sample-to-sample discontinuities in
# the woven output, with the declick option on and off. Built by `make all`.
textor_probe: textor_probe.cpp smoke_harness.hpp ../src/textor.cpp
	$(CXX) $(CXXFLAGS) $< -o $@ $(LDFLAGS)

# Property-based harnesses. `--seed N` reproduces a run, `--long` sweeps 8x
# as many patches.
caligo_invariants: caligo_invariants.cpp smoke_harness.hpp ../src/caligo.cpp ../src/caligo_dsp.hpp
	$(CXX) $(CXXFLAGS) $< -o $@ $(LDFLAGS)

raucus_invariants: raucus_invariants.cpp smoke_harness.hpp ../src/raucus.cpp ../src/raucus_dsp.hpp $(wildcard ../src/guttur/*.hpp)
	$(CXX) $(CXXFLAGS) $< -o $@ $(LDFLAGS)

tundo_invariants: tundo_invariants.cpp smoke_harness.hpp ../src/tundo.cpp ../src/tundo_dsp.hpp
	$(CXX) $(CXXFLAGS) $< -o $@ $(LDFLAGS)

cartilago_invariants: cartilago_invariants.cpp smoke_harness.hpp ../src/cartilago.cpp $(wildcard ../src/guttur/*.hpp)
	$(CXX) $(CXXFLAGS) $< -o $@ $(LDFLAGS)

scrupea_invariants: scrupea_invariants.cpp smoke_harness.hpp ../src/scrupea.cpp ../src/scrupea_dsp.hpp
	$(CXX) $(CXXFLAGS) $< -o $@ $(LDFLAGS)

# What the output jack must never do, whatever is done to the module. It is
# the one harness that looks for a LATCH rather than for a NaN: process() ends
# in clamp(x, -10, 10) and rack::clamp is fmax(fmin(x, hi), lo), so a NaN
# leaves vates as exactly +10 V and every check that counts NaNs at the jack
# passes on a dead rail.
vates_invariants: vates_invariants.cpp smoke_harness.hpp ../src/vates.cpp \
                  $(wildcard ../src/shared/*.hpp) $(wildcard ../src/vates/*.hpp) \
                  ../src/sampler/kitloader.hpp
	$(CXX) $(CXXFLAGS) $< -o $@ $(LDFLAGS)

smoke_%: smoke_%.cpp smoke_harness.hpp ../src/%.cpp ../src/forsitan.hpp
	$(CXX) $(CXXFLAGS) $< -o $@ $(LDFLAGS)

# libella's harness links a pellicula beside it.
smoke_libella: ../src/pellicula.cpp ../src/pellicula_link.hpp
smoke_medulla: $(wildcard ../src/medulla/*.hpp)
smoke_fides: $(wildcard ../src/fides/*.hpp)

smoke_lusor: $(wildcard ../src/lusor/*.hpp)
smoke_farrago: $(wildcard ../src/farrago/*.hpp)

smoke_locus: $(wildcard ../src/locus/*.hpp)

# Not one module's harness: it exercises both users of src/imber/.
smoke_oom: smoke_oom.cpp smoke_harness.hpp ../src/imber.cpp ../src/sylla.cpp \
           $(wildcard ../src/imber/*.hpp)
	$(CXX) $(CXXFLAGS) $< -o $@ $(LDFLAGS)

# Header-only DSP libraries the modules pull in.
smoke_draen: ../src/draen_ugens.hpp ../src/draen_engines.hpp ../src/draen_alt_engines.hpp
smoke_lustro: ../src/scando_engine.hpp
smoke_imber smoke_sylla: $(wildcard ../src/imber/*.hpp)
# vespae, raucus and cartilago reuse guttur's vendored ChowDSP oversampler
smoke_guttur smoke_vespae smoke_raucus smoke_cartilago: $(wildcard ../src/guttur/*.hpp)
smoke_raucus: ../src/raucus_dsp.hpp
smoke_quadrare: ../src/quadrare_dsp.hpp
smoke_vates: $(wildcard ../src/shared/*.hpp) $(wildcard ../src/vates/*.hpp)
smoke_artifex: $(wildcard ../src/shared/*.hpp) $(wildcard ../src/artifex/*.hpp)
smoke_antrum: ../src/antrum_dsp.hpp
smoke_caligo: ../src/caligo_dsp.hpp
smoke_tundo: ../src/tundo_dsp.hpp
smoke_viginti: ../src/viginti_dsp.hpp
smoke_materiae: ../src/materiae_dsp.hpp
smoke_aether: ../src/aether_dsp.hpp $(wildcard ../src/guttur/*.hpp)
smoke_radix: ../src/radix/radix.hpp
smoke_olim: ../src/olim/olim.hpp ../src/imber/imber_worker.hpp
smoke_nodi: ../src/nodi/nodi.hpp ../src/nodi/shapes.hpp ../src/position_switch.hpp
smoke_rubigo: ../src/rubigo/rubigo.hpp ../src/rubigo/reasoned.hpp ../src/position_switch.hpp
smoke_spira: ../src/spira/spira.hpp ../src/imber/imber_worker.hpp ../src/position_switch.hpp
smoke_venefica: ../src/venefica/venefica.hpp ../src/venefica/glass.hpp
smoke_adest: ../src/adest/adest.hpp ../src/imber/imber_worker.hpp

# adest against the Paradox firmware it ports, sample for sample over all 16
# snapshots. Needs a checkout of github.com/awonak/paradox (MIT, not vendored)
# and is not in `all`: make adest_probe PARADOX_DIR=/path/to/paradox
adest_probe: adest_probe.cpp ../src/adest/adest.hpp paradox_stub/daisy_seed.h
	@test -n "$(PARADOX_DIR)" || { echo "set PARADOX_DIR to a paradox checkout"; exit 1; }
	$(CXX) -O2 -std=c++17 -Iparadox_stub -I$(PARADOX_DIR)/src $< $(PARADOX_DIR)/src/paradox_dsp.cpp -o $@

# Run every smoke test, printing one CSV header for the lot.
# Fails if any binary does.
# Measurement harness for the chaotic bank: levels per topology, what the
# macros do to level and brightness, a largest-Lyapunov estimate that says
# whether the bank is really chaotic, and CPU. Built by `make all`.
scrupea_probe: scrupea_probe.cpp smoke_harness.hpp ../src/scrupea.cpp ../src/scrupea_dsp.hpp
	$(CXX) $(CXXFLAGS) $< -o $@ $(LDFLAGS)

# Measurement harness for the KORG35 filter: the Lambert-W solver, the limits
# of the diode nonlinearity, the production scheme against the RK4 reference
# across sample rates, frequency response, level dependence, the
# self-oscillation threshold and CPU. Built by `make all`.
# Neither of the two viginti harnesses links Rack: the DSP header is free of
# Rack headers, so they build straight from it.
viginti_probe: viginti_probe.cpp ../src/viginti_dsp.hpp
	$(CXX) $(CXXFLAGS) $< -o $@

viginti_invariants: viginti_invariants.cpp ../src/viginti_dsp.hpp
	$(CXX) $(CXXFLAGS) $< -o $@

# Measurement harness for the transmission line: the converter's pulse rate
# law, the loop's lock and capture range per phase comparator, the ratio that
# the distortion is made of, bandwidth against TONE, the standalone
# oscillator, where the carrier folds the input, and CPU. Rack-free, like the
# two viginti harnesses.
aether_probe: aether_probe.cpp ../src/aether_dsp.hpp
	$(CXX) $(CXXFLAGS) $< -o $@

check: $(SMOKE_BINS) $(CROSS_BINS)
	@echo "module,check,value,pass"; \
	rc=0; \
	for t in $(SMOKE_BINS) $(CROSS_BINS); do ./$$t --no-header || rc=1; done; \
	exit $$rc

clean:
	rm -f draen_sweep perge_render guttur_probe vespae_probe antrum_probe \
	      caligo_probe raucus_probe tundo_probe cartilago_probe \
	      textor_probe scrupea_probe viginti_probe aether_probe nodi_probe \
	      rubigo_probe spira_probe venefica_probe medulla_probe \
	      lusor_probe locus_probe adest_probe $(SMOKE_BINS) $(CROSS_BINS)

.PHONY: all check clean
