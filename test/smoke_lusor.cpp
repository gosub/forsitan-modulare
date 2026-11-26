// smoke_lusor - offline sanity checks for the lusor module.
// See smoke_harness.hpp for the shared scaffolding and CSV format.
//
// What the engine writes is measured by lusor_probe. This is the module
// around it, doc/design/lusor.md 9: no gate left high after RESET, a stopped
// clock, a pulled clock cable or a change of style in the middle of a
// phrase; phrase ends on the clock's pulse to the sample; the same notes
// from the same seed; pitch and velocity in place before their gate; never
// more channels than declared; nothing allocated on the audio thread.
//
// Every test but the last steps the worker from process() (lusor::
// inlineWorker), so the result does not depend on how fast the machine is.
// The last runs the real worker thread against the wall clock.

#include "smoke_harness.hpp"
#include "../src/lusor.cpp"

#include <chrono>
#include <cstdlib>
#include <new>
#include <thread>
#include <vector>

static const char* MOD = "lusor";

// ---- counting what this thread allocates -------------------------------------
static thread_local bool countAllocs = false;
static thread_local long allocCount = 0;

void* operator new(std::size_t n) {
    if (countAllocs) ++allocCount;
    void* p = std::malloc(n ? n : 1);
    if (!p) throw std::bad_alloc();
    return p;
}
void* operator new[](std::size_t n) { return operator new(n); }
void operator delete(void* p) noexcept {
    if (countAllocs && p) ++allocCount;
    std::free(p);
}
void operator delete[](void* p) noexcept { operator delete(p); }
void operator delete(void* p, std::size_t) noexcept { operator delete(p); }
void operator delete[](void* p, std::size_t) noexcept { operator delete(p); }

// ---- watching the outputs ------------------------------------------------------
struct NoteOn {
    long frame;
    int ch;
    float pitch, vel;
    bool operator==(const NoteOn& o) const {
        return frame == o.frame && ch == o.ch && pitch == o.pitch && vel == o.vel;
    }
};

struct Watch {
    bool gate[16];
    float pitch[16], vel[16];
    long run[16];        // samples the gate has been high
    int settle[16];      // samples left to check the pitch holds after a rise
    float risePitch[16], riseVel[16];
    long noteOns = 0, lateValues = 0, moved = 0, zeroVel = 0, wrongChannels = 0, nans = 0;
    long longestRun = 0;
    int most = 0;        // most gates high at once
    long sustainEdges = 0, eops = 0;
    bool sustain = false, eop = false;
    std::vector<NoteOn> notes;
    std::vector<long> eopFrames;
    bool keep = false;

    Watch() {
        for (int c = 0; c < 16; ++c) {
            gate[c] = false;
            pitch[c] = vel[c] = 0.f;
            run[c] = 0;
            settle[c] = 0;
        }
    }

    void see(Lusor& m, long frame) {
        int n = m.outputs[Lusor::GATE_OUTPUT].getChannels();
        if (n != m.poly || m.outputs[Lusor::VOCT_OUTPUT].getChannels() != m.poly ||
            m.outputs[Lusor::VEL_OUTPUT].getChannels() != m.poly)
            ++wrongChannels;
        int high = 0;
        for (int c = 0; c < 16; ++c) {
            float g = m.outputs[Lusor::GATE_OUTPUT].getVoltage(c);
            float p = m.outputs[Lusor::VOCT_OUTPUT].getVoltage(c);
            float v = m.outputs[Lusor::VEL_OUTPUT].getVoltage(c);
            if (!std::isfinite(g) || !std::isfinite(p) || !std::isfinite(v)) ++nans;
            bool on = g > 5.f;
            if (on && c >= m.poly) ++wrongChannels;
            if (on) ++high;
            if (on && !gate[c]) {
                ++noteOns;
                // Pitch and velocity were there a sample before the gate.
                if (p != pitch[c] || v != vel[c]) ++lateValues;
                if (v <= 0.f) ++zeroVel;
                settle[c] = 2;
                risePitch[c] = p;
                riseVel[c] = v;
                if (keep) {
                    NoteOn e = {frame, c, p, v};
                    notes.push_back(e);
                }
            } else if (on && settle[c] > 0) {
                // ...and stay put for the two samples a voice may take to read them.
                if (p != risePitch[c] || v != riseVel[c]) ++moved;
                --settle[c];
            }
            run[c] = on ? run[c] + 1 : 0;
            if (run[c] > longestRun) longestRun = run[c];
            gate[c] = on;
            pitch[c] = p;
            vel[c] = v;
        }
        if (high > most) most = high;
        bool s = m.outputs[Lusor::SUSTAIN_OUTPUT].getVoltage() > 5.f;
        if (s != sustain) ++sustainEdges;
        sustain = s;
        bool e = m.outputs[Lusor::EOP_OUTPUT].getVoltage() > 5.f;
        if (e && !eop) {
            ++eops;
            eopFrames.push_back(frame);
        }
        eop = e;
    }

    int gatesHigh() const {
        int n = 0;
        for (int c = 0; c < 16; ++c)
            if (gate[c]) ++n;
        return n;
    }
};

static Lusor* fresh(int seed = 1) {
    Lusor* m = new Lusor;
    m->params[Lusor::SEED_PARAM].setValue((float)seed);
    m->params[Lusor::TEMPO_PARAM].setValue(120.f);
    // An output with no cable keeps no channel count: stand in for the cables.
    m->outputs[Lusor::VOCT_OUTPUT].channels = 1;
    m->outputs[Lusor::GATE_OUTPUT].channels = 1;
    m->outputs[Lusor::VEL_OUTPUT].channels = 1;
    return m;
}

static void run(Lusor& m, Watch& w, long& frame, long samples) {
    for (long i = 0; i < samples; ++i) {
        m.process(makeArgs(frame));
        w.see(m, frame);
        ++frame;
    }
}

// A clock on the CLOCK jack: a pulse every `period` samples, starting now.
struct Clock {
    long period, phase = 0;
    bool on = true;
    std::vector<long> pulses;
    explicit Clock(long p) : period(p) {}
    void drive(Lusor& m, long frame) {
        m.inputs[Lusor::CLOCK_INPUT].channels = 1;
        bool high = on && phase < 100;
        if (on && phase == 0) pulses.push_back(frame);
        m.inputs[Lusor::CLOCK_INPUT].setVoltage(high ? 10.f : 0.f);
        if (on) phase = (phase + 1) % period;
    }
};

static void runClocked(Lusor& m, Watch& w, Clock& c, long& frame, long samples) {
    for (long i = 0; i < samples; ++i) {
        c.drive(m, frame);
        m.process(makeArgs(frame));
        w.see(m, frame);
        ++frame;
    }
}

static const long kStuck = 8 * 48000;  // no note of these pieces lasts eight seconds

// ---- it plays, and RESET ---------------------------------------------------------
static void testPlaysAndReset() {
    Lusor* m = fresh();
    Watch w;
    long frame = 0;
    run(*m, w, frame, 20 * 48000);
    report(MOD, "internal_note_ons_20s", (double)w.noteOns, w.noteOns >= 60);
    report(MOD, "pitch_or_velocity_later_than_gate", (double)w.lateValues, w.lateValues == 0);
    report(MOD, "pitch_or_velocity_moved_within_2_samples", (double)w.moved, w.moved == 0);
    report(MOD, "zero_velocity_notes", (double)w.zeroVel, w.zeroVel == 0);
    report(MOD, "samples_with_wrong_channel_count", (double)w.wrongChannels, w.wrongChannels == 0);
    report(MOD, "most_gates_high_of_16", (double)w.most, w.most >= 2 && w.most <= 16);
    report(MOD, "non_finite_outputs", (double)w.nans, w.nans == 0);
    report(MOD, "sustain_pedal_changes", (double)w.sustainEdges, w.sustainEdges >= 4);
    report(MOD, "end_of_phrase_triggers", (double)w.eops, w.eops >= 1);

    // RESET with keys down: every gate and the pedal low on that very sample.
    long tries = 0;
    while (w.gatesHigh() < 2 && tries++ < 48000) run(*m, w, frame, 1);
    int before = w.gatesHigh();
    m->params[Lusor::RESET_PARAM].setValue(1.f);
    run(*m, w, frame, 1);
    report(MOD, "gates_high_before_reset", (double)before, before >= 2);
    report(MOD, "gates_high_on_the_reset_sample", (double)w.gatesHigh(), w.gatesHigh() == 0 && !w.sustain);
    m->params[Lusor::RESET_PARAM].setValue(0.f);
    long ons = w.noteOns;
    run(*m, w, frame, 5 * 48000);
    report(MOD, "note_ons_in_5s_after_reset", (double)(w.noteOns - ons), w.noteOns - ons >= 10);

    // The same from the RESET jack.
    tries = 0;
    while (w.gatesHigh() < 1 && tries++ < 48000) run(*m, w, frame, 1);
    m->inputs[Lusor::RESET_INPUT].channels = 1;
    m->inputs[Lusor::RESET_INPUT].setVoltage(10.f);
    run(*m, w, frame, 1);
    report(MOD, "gates_high_on_the_reset_jack_sample", (double)w.gatesHigh(), w.gatesHigh() == 0);
    m->inputs[Lusor::RESET_INPUT].setVoltage(0.f);

    // RUN off: silent at once, and silent for as long as it is off.
    run(*m, w, frame, 3 * 48000);
    m->params[Lusor::RUN_PARAM].setValue(0.f);
    run(*m, w, frame, 1);
    int afterStop = w.gatesHigh();
    ons = w.noteOns;
    run(*m, w, frame, 2 * 48000);
    report(MOD, "gates_high_with_run_off", (double)afterStop, afterStop == 0 && w.noteOns == ons);
    m->params[Lusor::RUN_PARAM].setValue(1.f);
    run(*m, w, frame, 3 * 48000);
    report(MOD, "note_ons_after_run_on_again", (double)(w.noteOns - ons), w.noteOns - ons >= 5);
    report(MOD, "longest_gate_seconds", w.longestRun / (double)SR, w.longestRun < kStuck);
    delete m;
}

// ---- a clock that stops, and a cable that is pulled ---------------------------------
static void testClockStopsAndCable() {
    Lusor* m = fresh();
    Watch w;
    Clock c(24000);  // 120 bpm, one pulse a beat
    long frame = 0;
    runClocked(*m, w, c, frame, 16 * 48000);
    report(MOD, "clocked_note_ons_16s", (double)w.noteOns, w.noteOns >= 40);

    // The clock stops while keys are down.
    long tries = 0;
    while ((w.gatesHigh() < 1 || c.phase < 200) && tries++ < 96000) runClocked(*m, w, c, frame, 1);
    int before = w.gatesHigh();
    c.on = false;
    // Two beats and a twentieth of a second is how long it waits for a pulse.
    runClocked(*m, w, c, frame, 2 * 24000 + 2400 + 16);
    int after = w.gatesHigh();
    long ons = w.noteOns;
    runClocked(*m, w, c, frame, 4 * 48000);
    report(MOD, "gates_high_when_the_clock_stopped", (double)before, before >= 1);
    report(MOD, "gates_high_after_two_missed_beats", (double)after,
           after == 0 && !w.sustain && w.gatesHigh() == 0 && w.noteOns == ons);
    c.on = true;
    c.phase = 0;
    runClocked(*m, w, c, frame, 8 * 48000);
    report(MOD, "note_ons_when_the_clock_returns", (double)(w.noteOns - ons), w.noteOns - ons >= 15);

    // The cable comes out: it plays on at its own tempo.
    tries = 0;
    while (w.gatesHigh() < 1 && tries++ < 96000) runClocked(*m, w, c, frame, 1);
    m->inputs[Lusor::CLOCK_INPUT].channels = 0;
    m->inputs[Lusor::CLOCK_INPUT].setVoltage(0.f);
    ons = w.noteOns;
    run(*m, w, frame, 12 * 48000);
    report(MOD, "note_ons_in_12s_after_cable_pulled", (double)(w.noteOns - ons), w.noteOns - ons >= 25);

    // The cable goes back in with no clock running: silence, not a held chord.
    tries = 0;
    while (w.gatesHigh() < 1 && tries++ < 96000) run(*m, w, frame, 1);
    c.on = false;
    runClocked(*m, w, c, frame, 2);
    report(MOD, "gates_high_with_a_dead_clock_patched", (double)w.gatesHigh(), w.gatesHigh() == 0);
    report(MOD, "longest_gate_seconds_clock_tests", w.longestRun / (double)SR, w.longestRun < kStuck);
    report(MOD, "late_values_clock_tests", (double)(w.lateValues + w.moved), w.lateValues + w.moved == 0);
    delete m;
}

// ---- styles and knobs changed in the middle of a phrase ------------------------------
static void testChangesMidPhrase() {
    Lusor* m = fresh(3);
    Watch w;
    long frame = 0;
    // Every style of writing and every performance style, in an order that
    // puts unlike ones next to each other (waltz, minimal, blues, drift, ...).
    static const int styles[16] = {3, 7, 14, 11, 5, 0, 12, 6, 13, 8, 10, 4, 15, 2, 9, 1};
    long fewest = 1 << 30;
    for (int k = 0; k < 16; ++k) {
        run(*m, w, frame, 3 * 48000 + 7001);  // never on a bar line
        m->params[Lusor::WRITING_PARAM].setValue((float)styles[k]);
        m->params[Lusor::DENSITY_PARAM].setValue(k % 2 ? 0.9f : 0.2f);
        m->params[Lusor::RUBATO_PARAM].setValue(k % 3 ? 1.f : 0.f);
        m->params[Lusor::PERFORM_PARAM].setValue((float)(k % lusor::kPerformerCount));
        m->params[Lusor::ROOT_PARAM].setValue((float)((k * 5) % 12));
        m->params[Lusor::SCALE_PARAM].setValue((float)(k % 2));
        m->params[Lusor::KEYMODE_PARAM].setValue((float)(k % 3));
        long ons = w.noteOns;
        run(*m, w, frame, 6 * 48000);
        if (w.noteOns - ons < fewest) fewest = w.noteOns - ons;
    }
    report(MOD, "fewest_note_ons_in_6s_after_a_change", (double)fewest, fewest >= 8);
    report(MOD, "longest_gate_seconds_through_changes", w.longestRun / (double)SR, w.longestRun < kStuck);
    report(MOD, "late_values_through_changes", (double)(w.lateValues + w.moved), w.lateValues + w.moved == 0);
    report(MOD, "wrong_channels_through_changes", (double)w.wrongChannels, w.wrongChannels == 0);
    m->params[Lusor::RESET_PARAM].setValue(1.f);
    run(*m, w, frame, 1);
    report(MOD, "gates_high_on_reset_after_changes", (double)w.gatesHigh(), w.gatesHigh() == 0);
    delete m;
}

// A knob is heard at the next bar line, not at the next phrase: with long
// phrases, raise DENSITY just after a phrase begins and count notes a beat.
static void testKnobLatency() {
    Lusor* m = fresh(5);
    m->params[Lusor::PHRASE_PARAM].setValue(1.f);
    m->params[Lusor::DENSITY_PARAM].setValue(0.f);
    Watch w;
    long frame = 0;
    // To the start of an eight-bar phrase (the worker is stepped from this
    // thread here, so its notes on the phrase under the playhead can be
    // read), then one beat into it.
    for (int tries = 0; tries < 40; ++tries) {
        long eops = w.eops;
        while (w.eops == eops && frame < 400L * 48000) run(*m, w, frame, 1);
        run(*m, w, frame, 64);
        if (m->made[0].valid && m->made[0].plan.bars == 8 && m->made[0].plan.start <= m->pos) break;
    }
    report(MOD, "an_eight_bar_phrase_began", (double)m->made[0].plan.bars, m->made[0].plan.bars == 8);
    run(*m, w, frame, 24000 - 64);
    long quiet = w.noteOns;
    run(*m, w, frame, 2 * 96000);  // two bars at the low setting
    double before = (w.noteOns - quiet) / 8.0;
    m->params[Lusor::DENSITY_PARAM].setValue(1.f);
    run(*m, w, frame, 96000);      // the rest of this bar: not yet
    long mark = w.noteOns;
    long eopsThen = w.eops;
    run(*m, w, frame, 2 * 96000);  // the two bars after the next bar line
    double after = (w.noteOns - mark) / 8.0;
    report(MOD, "notes_a_beat_before_density_up", before, before > 0.2);
    report(MOD, "notes_a_beat_from_the_next_bar_line", after, after >= before + 0.75);
    report(MOD, "phrase_ends_while_waiting", (double)(w.eops - eopsThen), w.eops == eopsThen);
    delete m;
}

// ---- the clock: phrase ends on the pulse ---------------------------------------------
static void testClockDrift() {
    static const int ppqns[2] = {1, 4};
    for (int k = 0; k < 2; ++k) {
        Lusor* m = fresh(2);
        m->ppqn = ppqns[k];
        m->params[Lusor::PERFORM_PARAM].setValue(2.f);  // romantic
        m->params[Lusor::RUBATO_PARAM].setValue(1.f);
        m->params[Lusor::WRITING_PARAM].setValue(k ? 5.f : 1.f);  // swing at 4 pulses a beat
        Watch w;
        long period = 24000 / ppqns[k];
        Clock c(period);
        long frame = 0;
        runClocked(*m, w, c, frame, 30 * 48000);
        // then a slower clock, changed between two pulses
        while (c.phase != 0) runClocked(*m, w, c, frame, 1);
        c.period = 28800 / ppqns[k];
        runClocked(*m, w, c, frame, 30 * 48000);
        long worst = 0;
        for (size_t i = 0; i < w.eopFrames.size(); ++i) {
            long best = 1 << 30;
            for (size_t j = 0; j < c.pulses.size(); ++j) {
                long d = std::labs(w.eopFrames[i] - c.pulses[j]);
                if (d < best) best = d;
            }
            if (best > worst) worst = best;
        }
        report(MOD, k ? "phrase_ends_4ppqn" : "phrase_ends_1ppqn", (double)w.eopFrames.size(), w.eopFrames.size() >= 4);
        report(MOD, k ? "worst_drift_samples_4ppqn" : "worst_drift_samples_1ppqn", (double)worst, worst == 0);
        report(MOD, k ? "note_ons_4ppqn" : "note_ons_1ppqn", (double)w.noteOns, w.noteOns >= 100);
        delete m;
    }
}

// ---- the same seed --------------------------------------------------------------------
static std::vector<NoteOn> record(int seed, int style, bool clocked) {
    Lusor* m = fresh(seed);
    m->params[Lusor::WRITING_PARAM].setValue((float)style);
    Watch w;
    w.keep = true;
    long frame = 0;
    if (clocked) {
        Clock c(20000);
        runClocked(*m, w, c, frame, 15 * 48000);
    } else {
        run(*m, w, frame, 15 * 48000);
    }
    delete m;
    return w.notes;
}

static void testSameSeed() {
    std::vector<NoteOn> a = record(4, 1, false), b = record(4, 1, false), c = record(5, 1, false);
    report(MOD, "same_seed_notes_compared", (double)a.size(), a.size() >= 40 && a == b);
    report(MOD, "another_seed_differs", (double)c.size(), !(a == c));
    std::vector<NoteOn> d = record(4, 5, true), e = record(4, 5, true);
    report(MOD, "same_seed_clocked_notes_compared", (double)d.size(), d.size() >= 40 && d == e);
}

// ---- fewer channels ---------------------------------------------------------------------
static void testPolyphony() {
    Lusor* m = fresh();
    m->poly = 4;
    m->params[Lusor::WRITING_PARAM].setValue(0.f);  // chorale: four parts and overlaps
    m->params[Lusor::ARTIC_PARAM].setValue(1.f);
    m->params[Lusor::DENSITY_PARAM].setValue(1.f);
    Watch w;
    long frame = 0;
    run(*m, w, frame, 20 * 48000);
    report(MOD, "poly4_most_gates_high", (double)w.most, w.most <= 4 && w.most >= 3);
    report(MOD, "poly4_wrong_channels", (double)w.wrongChannels, w.wrongChannels == 0);
    report(MOD, "poly4_late_values", (double)(w.lateValues + w.moved), w.lateValues + w.moved == 0);
    report(MOD, "poly4_note_ons", (double)w.noteOns, w.noteOns >= 60);

    json_t* j = m->dataToJson();
    Lusor* n = fresh();
    n->ppqn = 24;
    json_t* j2 = n->dataToJson();
    m->dataFromJson(j2);
    n->dataFromJson(j);
    report(MOD, "patch_round_trip", (double)(n->poly * 100 + m->ppqn), n->poly == 4 && m->ppqn == 24);
    json_decref(j);
    json_decref(j2);
    delete m;
    delete n;
}

// ---- the real worker thread, and the audio thread's allocations ------------------------
static void testThread() {
    lusor::inlineWorker = false;
    Lusor* m = fresh();
    m->params[Lusor::TEMPO_PARAM].setValue(200.f);
    Watch w;
    long frame = 0;
    long allocs = 0;
    auto t0 = std::chrono::steady_clock::now();
    // Four seconds of audio in ten-millisecond blocks, at the pace of a sound card.
    for (int block = 0; block < 400; ++block) {
        countAllocs = true;
        allocCount = 0;
        for (int i = 0; i < 480; ++i) {
            m->process(makeArgs(frame));
            ++frame;
        }
        countAllocs = false;
        allocs += allocCount;
        // watched outside the count: the watcher's own vector may grow
        for (int c = 0; c < 16; ++c) {
            bool on = m->outputs[Lusor::GATE_OUTPUT].getVoltage(c) > 5.f;
            if (on && !w.gate[c]) ++w.noteOns;
            w.gate[c] = on;
        }
        if (block == 200) {
            // a knob moved and a style changed while the thread is writing
            m->params[Lusor::DENSITY_PARAM].setValue(0.9f);
            m->params[Lusor::WRITING_PARAM].setValue(5.f);
        }
        std::this_thread::sleep_until(t0 + std::chrono::milliseconds(10 * (block + 1)));
    }
    report(MOD, "threaded_note_ons_seen_at_block_ends", (double)w.noteOns, w.noteOns >= 10);
    report(MOD, "allocations_on_the_audio_thread", (double)allocs, allocs == 0);
    m->params[Lusor::RESET_PARAM].setValue(1.f);
    m->process(makeArgs(frame++));
    int high = 0;
    for (int c = 0; c < 16; ++c)
        if (m->outputs[Lusor::GATE_OUTPUT].getVoltage(c) > 5.f) ++high;
    report(MOD, "threaded_gates_high_on_reset", (double)high, high == 0);
    delete m;  // joins the worker
    report(MOD, "worker_joined", 1, true);
    lusor::inlineWorker = true;
}

static void useInlineWorker() { lusor::inlineWorker = true; }

// RUN off with the two finishing options. "Finish the current phrase": the
// playing goes on to the end of the phrase under the playhead and stops there.
// "Finish at the answering phrase": the same, and one phrase more when that
// phrase ended on a half cadence. Either way it stops by itself with no gate
// left high, and RUN on again takes up the next phrase.
static void testFinishPhrase() {
    for (int mode = 1; mode <= 2; ++mode) {
        int good = 0, played = 0, tries = 0, onePhrase = 0, twoPhrases = 0, clicks = 0;
        long longest = 0;
        for (int seed = 1; seed <= 8; ++seed) {
            Lusor* m = fresh(seed);
            m->runOff = mode;
            Watch w;
            long frame = 0;
            run(*m, w, frame, (long)(2.3 * 48000));          // somewhere inside the first phrase
            long ons = w.noteOns, eops = w.eops;
            m->params[Lusor::RUN_PARAM].setValue(0.f);
            run(*m, w, frame, 1);
            // sample by sample, noting when each gate rose: a gate that rose
            // just before the stop is a note of the next phrase cut off, a click
            long waited = 0, rose[16];
            bool was[16];
            for (int c = 0; c < 16; ++c) { rose[c] = -1000000; was[c] = m->outputs[Lusor::GATE_OUTPUT].getVoltage(c) >= 1.f; }
            long latestRise = -1000000;
            while (m->running && waited < 40L * 48000) {
                run(*m, w, frame, 1); ++waited;
                for (int c = 0; c < 16; ++c) {
                    bool g = m->outputs[Lusor::GATE_OUTPUT].getVoltage(c) >= 1.f;
                    if (g && !was[c]) rose[c] = waited;
                    was[c] = g;
                }
            }
            for (int c = 0; c < 16; ++c) latestRise = std::max(latestRise, rose[c]);
            if (waited - latestRise < 2400) ++clicks;        // a note struck in the last 50 ms before the stop
            ++tries;
            (void)ons;
            if (waited > 9600) ++played;                      // it went on, at least a fifth of a second
            const long ended = w.eops - eops;
            if (ended == 1) ++onePhrase;
            if (ended == 2) ++twoPhrases;
            bool ok = !m->running && w.gatesHigh() == 0 && (mode == 1 ? ended == 1 : ended == 1 || ended == 2);
            longest = std::max(longest, waited);
            long after = w.noteOns;
            run(*m, w, frame, 2 * 48000);
            if (w.noteOns != after) ok = false;               // anything struck after the stop is a fault
            m->params[Lusor::RUN_PARAM].setValue(1.f);
            run(*m, w, frame, 3 * 48000);
            if (w.noteOns - after < 3) ok = false;            // and it must take up again
            if (ok) ++good;
            delete m;
        }
        const char* tag = mode == 1 ? "current" : "answer";
        char name[96];
        snprintf(name, sizeof name, "finish_%s_played_on", tag);
        report(MOD, name, (double)played, played == tries);
        snprintf(name, sizeof name, "finish_%s_stopped_clean", tag);
        report(MOD, name, (double)good, good == tries);
        snprintf(name, sizeof name, "finish_%s_stops_two_phrases_on", tag);
        // the first phrase of a piece is a question more often than not: the
        // answering option must go on through some, the other through none
        report(MOD, name, (double)twoPhrases, mode == 1 ? twoPhrases == 0 : twoPhrases >= 1);
        snprintf(name, sizeof name, "finish_%s_notes_cut_by_the_stop", tag);
        report(MOD, name, (double)clicks, clicks == 0);
        snprintf(name, sizeof name, "finish_%s_longest_wait_seconds", tag);
        report(MOD, name, longest / 48000.0, longest < 40L * 48000);
    }
    // changing its mind: RUN on again before the end cancels the stop
    Lusor* m = fresh(1);
    m->runOff = 1;
    Watch w;
    long frame = 0;
    run(*m, w, frame, (long)(2.3 * 48000));
    m->params[Lusor::RUN_PARAM].setValue(0.f);
    run(*m, w, frame, 4800);
    m->params[Lusor::RUN_PARAM].setValue(1.f);
    long ons = w.noteOns;
    run(*m, w, frame, 30 * 48000);
    report(MOD, "finish_phrase_cancelled_by_run", (double)(w.noteOns - ons), m->running && w.noteOns - ons > 40);
    delete m;
}

// ---- what is heard at once ----------------------------------------------------------
// Two modules with one seed play the same piece. Just after a bar line one
// of them gets a control moved, and both run to just short of the next bar
// line: nothing has been written again yet, so whatever differs was applied
// by the scheduler as it struck each note.
struct Heard {
    double vel = 0, held = 0, right = 0;
    long ons = 0;
    std::vector<long> frames;
};

static Heard hearBar(int which, float value) {
    Lusor* m = fresh(5);
    Watch w;
    w.keep = true;
    long frame = 0;
    // The first bar of the piece: never a cadence bar, which is one held chord.
    while (std::fmod(m->pos, 4.0) > 0.2 || std::fmod(m->pos, 4.0) < 0.1) run(*m, w, frame, 1);
    if (which >= 0) m->params[which].setValue(value);
    Heard h;
    size_t first = w.notes.size();
    double bar = std::floor(m->pos / 4.0);
    while (m->pos < 4.0 * bar + 3.9) {
        run(*m, w, frame, 1);
        h.held += w.gatesHigh();
    }
    for (size_t i = first; i < w.notes.size(); ++i) {
        h.vel += w.notes[i].vel;
        if (w.notes[i].pitch >= 0.f) ++h.right;
        h.frames.push_back(w.notes[i].frame);
        ++h.ons;
    }
    delete m;
    return h;
}

static void testAtOnce() {
    Heard base = hearBar(-1, 0.f);
    report(MOD, "at_once_notes_in_the_bar", (double)base.ons, base.ons >= 6 && base.right > 0);
    Heard loud = hearBar(Lusor::ENERGY_PARAM, 1.f);
    report(MOD, "at_once_energy_up_volts_a_note", loud.vel / loud.ons - base.vel / base.ons,
           loud.ons == base.ons && loud.vel / loud.ons > base.vel / base.ons + 1.f);
    Heard shortN = hearBar(Lusor::ARTIC_PARAM, 0.f);
    report(MOD, "at_once_staccato_gate_time_ratio", shortN.held / base.held,
           shortN.ons == base.ons && shortN.held < 0.7 * base.held);
    Heard left = hearBar(Lusor::BALANCE_PARAM, 0.f);
    report(MOD, "at_once_balance_left_right_hand_notes", left.right, left.right == 0 && left.ons > 0);
    Heard bent = hearBar(Lusor::RUBATO_PARAM, 1.f);
    long moved = 0;
    for (size_t i = 0; i < bent.frames.size() && i < base.frames.size(); ++i)
        if (std::labs(bent.frames[i] - base.frames[i]) > 48) ++moved;
    report(MOD, "at_once_rubato_notes_moved", (double)moved, bent.ons == base.ons && moved >= bent.ons / 2);
}

// ---- the jacks under the knobs ------------------------------------------------------
static void plug(Lusor& m, int input, float volts) {
    m.inputs[input].channels = 1;
    m.inputs[input].setVoltage(volts);
}

static void testJacks() {
    Lusor* m = fresh(2);
    Watch w;
    long frame = 0;
    run(*m, w, frame, 64);
    // the stepped ones: 10 V is the whole knob, from wherever the knob is
    m->params[Lusor::WRITING_PARAM].setValue(0.f);
    plug(*m, Lusor::WRITING_INPUT, 10.f);
    plug(*m, Lusor::PERFORM_INPUT, 10.f);
    plug(*m, Lusor::KEYMODE_INPUT, 5.f);
    plug(*m, Lusor::SCALE_INPUT, 10.f);
    run(*m, w, frame, 64);
    report(MOD, "style_cv_10v_reaches_the_last_style", (double)m->shownWriting, m->shownWriting == lusor::kWritingCount - 1);
    report(MOD, "play_cv_10v_reaches_the_last_mode", (double)m->shownPerformer, m->shownPerformer == lusor::kPerformerCount - 1);
    report(MOD, "key_cv_5v_is_one_step", (double)m->shownKeyMode, m->shownKeyMode == 1);
    report(MOD, "scale_gate_gives_the_other_scale", (double)m->shownScale, m->shownScale == lusor::SCALE_MINOR);
    plug(*m, Lusor::WRITING_INPUT, 10.f / (lusor::kWritingCount - 1) * 3.f);
    run(*m, w, frame, 64);
    report(MOD, "style_cv_three_steps", (double)m->shownWriting, m->shownWriting == 3);
    // the continuous ones add to their knob, a tenth of its travel a volt
    static const int jacks[5] = {Lusor::BALANCE_INPUT, Lusor::RUBATO_INPUT, Lusor::ARTIC_INPUT,
                                 Lusor::CHROMA_INPUT, Lusor::PHRASE_INPUT};
    static const int knobs[5] = {Lusor::BALANCE_PARAM, Lusor::RUBATO_PARAM, Lusor::ARTIC_PARAM,
                                 Lusor::CHROMA_PARAM, Lusor::PHRASE_PARAM};
    int right = 0;
    for (int i = 0; i < 5; ++i) {
        m->params[knobs[i]].setValue(0.5f);
        plug(*m, jacks[i], -2.f);
    }
    run(*m, w, frame, 64);
    for (int i = 0; i < 5; ++i)
        if (std::fabs(m->ctlFloat[4 + i].load() - 0.3f) < 1e-5f) ++right;
    report(MOD, "cv_minus_2v_takes_a_fifth_off_five_knobs", (double)right, right == 5);
    // tempo: a volt is an octave
    plug(*m, Lusor::TEMPO_INPUT, 1.f);
    run(*m, w, frame, 64);
    report(MOD, "tempo_cv_1v_doubles_120_bpm", (double)m->bpmNow, std::fabs(m->bpmNow - 240.f) < 0.5f);
    double from = m->pos;
    run(*m, w, frame, 48000);
    report(MOD, "beats_in_a_second_at_240", m->pos - from, std::fabs(m->pos - from - 4.0) < 0.02);
    delete m;
}

SMOKE_MAIN(useInlineWorker, testFinishPhrase, testAtOnce, testJacks, testPlaysAndReset, testClockStopsAndCable, testChangesMidPhrase, testKnobLatency,
           testClockDrift, testSameSeed, testPolyphony, testThread)
