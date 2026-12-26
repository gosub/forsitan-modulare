// smoke_medulla - offline checks for the medulla module. See smoke_harness.hpp
// for the shared scaffolding; test/medulla_probe measures the engine itself.
//
// The module's worker thread runs for real, so every wait here is on the
// wall clock: process() is driven in blocks while the worker loads, analyses
// or writes, until the state asked for arrives or a timeout passes.
//
// Checked: an empty module is silent; a recording stops when REC is pressed
// again, is analysed, plays back at its level and is marked unsaved; a
// recording under the minimum length is refused; the REC jack gates; BIAS
// moves energy from H to P after the debounce; Save writes a WAV and clears UNSAVED; a patch
// reloads its file, and one whose file is gone comes up empty with FILE
// MISSING; CLEAR empties; stems and a stretched render are written, the
// render one loop pass long; a file over Max length is truncated; a sample
// rate change resamples and reanalyses; a recording stops itself at Max
// length; NaN stays out. BEAT: a recording's attacks and tempo are found, HIT
// fires on every hit played, SENS redoes the hits without a new separation,
// and a clock sets how long the loop lasts. Slices: HOLD, QUANT and the grid
// switch redo only the hits, the grid cuts the loop evenly, TRIG plays the
// slot SLOT points at (both menu scalings) and then stays silent.

#include "smoke_harness.hpp"
#include "../src/medulla.cpp"

#include <chrono>
#include <thread>

static void connect(Module& m, int input, float v) {
    m.inputs[input].channels = 1;
    m.inputs[input].setVoltage(v);
}

struct Rig {
    Medulla m;
    long fr = 0;
    float sr = SR;
    Stats mix, h, p;

    Rig() {
        m.model = modelMedulla;
        // Rack's triggers start high: a press on the first sample is no edge
        for (int i = 0; i < 16; ++i) tick(0.f);
    }

    void tick(float in) {
        connect(m, Medulla::IN_L_INPUT, in);
        Module::ProcessArgs a = makeArgs(fr++);
        a.sampleRate = sr;
        a.sampleTime = 1.f / sr;
        m.process(a);
        mix.add(m.outputs[Medulla::MIX_L_OUTPUT].getVoltage());
        h.add(m.outputs[Medulla::H_L_OUTPUT].getVoltage());
        p.add(m.outputs[Medulla::P_L_OUTPUT].getVoltage());
    }
    template <typename F>
    void run(float seconds, F in) {
        for (long i = 0; i < (long)(seconds * sr); ++i) tick(in(fr));
    }
    void run(float seconds) { run(seconds, [](long) { return 0.f; }); }
    void resetStats() { mix = Stats(); h = Stats(); p = Stats(); }

    void press(int param) {
        m.params[param].setValue(1.f);
        tick(0.f);
        m.params[param].setValue(0.f);
        tick(0.f);
    }

    // drive process() until the worker is idle with nothing queued and its
    // last result taken by the audio thread; false on timeout
    bool settle(float timeout = 10.f) {
        auto t0 = std::chrono::steady_clock::now();
        int quiet = 0;
        while (std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() < timeout) {
            for (int i = 0; i < 480; ++i) tick(0.f);
            bool queued;
            {
                std::lock_guard<std::mutex> lk(m.jobMutex);
                queued = !m.jobs.empty();
            }
            bool idle = m.workerState.load() == WS_IDLE && !queued && !m.incoming.load() &&
                        !m.reqAnalyze.load() && !m.reqResample.load() && !m.reqClear.load() &&
                        !m.recDone.load() && m.debounce <= 0.f;
            quiet = idle ? quiet + 1 : 0;
            if (quiet >= 5) return true;   // 50 ms of nothing
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        return false;
    }

    long length() { return m.active ? m.active->mat.length : 0; }
    bool flag(bool Medulla::*f) {
        std::lock_guard<std::mutex> lk(m.infoMutex);
        return m.*f;
    }
    std::string path() {
        std::lock_guard<std::mutex> lk(m.infoMutex);
        return m.filePath;
    }
};

// a tone with hits: something for H and something for P
static float material(long i) {
    double t = i / (double)SR;
    double s = 3.0 * std::sin(2.0 * M_PI * 220.0 * t);
    double ph = std::fmod(t, 0.25);
    double hit = ph < 0.01 ? 4.0 * std::exp(-ph * 400.0) * std::sin(2.0 * M_PI * 3100.0 * t + 17.0 * ph) : 0.0;
    return (float)(s + hit);
}

// REC, `seconds` of material, and REC again unless `stop` is false (a
// recording that stops itself must not be pressed again: that would start a
// new one, which cancels the first one's analysis)
static void record(Rig& rig, float seconds, bool stop = true) {
    rig.press(Medulla::REC_PARAM);
    // the buffer arrives from the worker within a few blocks
    for (int i = 0; i < 100 && !rig.m.recording; ++i) {
        for (int j = 0; j < 480; ++j) rig.tick(0.f);
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    rig.run(seconds, material);
    if (stop) rig.press(Medulla::REC_PARAM);
}

static void testEmpty() {
    Rig rig;
    rig.run(0.5f, material);
    report("medulla", "empty_silent_peak", rig.mix.peak, rig.mix.peak == 0.f && rig.mix.nans == 0);
}

static void testRecord() {
    Rig rig;
    record(rig, 2.f);
    bool settled = rig.settle();
    double secs = rig.length() / (double)SR;
    report("medulla", "record_2s_length_s", secs, settled && std::fabs(secs - 2.0) < 0.05);
    report("medulla", "record_unsaved", rig.flag(&Medulla::unsaved), rig.flag(&Medulla::unsaved));
    rig.resetStats();
    rig.run(2.f);
    double ratio = rig.mix.rms() / (3.0 / std::sqrt(2.0));
    report("medulla", "playback_mix_rms_over_tone", ratio, rig.mix.nans == 0 && ratio > 0.8 && ratio < 1.3);
    report("medulla", "playback_h_rms", rig.h.rms(), rig.h.rms() > 1.5);
    auto pEnergy = [&]() {
        double e = 0.;
        if (rig.m.active && rig.m.active->comps)
            for (float v : rig.m.active->comps->p[0]) e += (double)v * v;
        return e;
    };
    double p0 = pEnergy();
    const Components* c0 = rig.m.active ? rig.m.active->comps.get() : nullptr;

    // BIAS full right: after the debounce a new separation moves energy to
    // P. (Measured on the analysis, not at the output: a window of output
    // sees a different part of the loop each time.)
    rig.m.params[Medulla::BIAS_PARAM].setValue(1.f);
    rig.run(0.2f);
    bool notYet = rig.m.reqAnalyze.load() == false && rig.m.workerState.load() == WS_IDLE;
    rig.settle();
    bool fresh = rig.m.active && rig.m.active->comps.get() != c0;
    report("medulla", "bias_waits_for_debounce", notYet, notYet);
    // BIAS is a gentle control on a steady tone: P grows by some percent
    report("medulla", "bias_1_p_energy_over_bias_0", pEnergy() / p0, fresh && pEnergy() > 1.01 * p0);
}

static void testTooShort() {
    Rig rig;
    record(rig, 0.05f);
    rig.settle();
    bool ts = rig.flag(&Medulla::tooShort);
    report("medulla", "short_recording_refused", ts, ts && !rig.m.hasMaterial.load());
}

static void testGate() {
    Rig rig;
    connect(rig.m, Medulla::REC_INPUT, 10.f);
    for (int i = 0; i < 100 && !rig.m.recording; ++i) {
        rig.tick(0.f);
        if (i % 10 == 9) std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    long before = rig.fr;
    for (long i = 0; i < (long)(1.0f * SR); ++i) {
        connect(rig.m, Medulla::REC_INPUT, 10.f);
        rig.tick(material(i));
    }
    connect(rig.m, Medulla::REC_INPUT, 0.f);
    rig.tick(0.f);
    (void)before;
    bool stopped = !rig.m.recording;
    rig.settle();
    double secs = rig.length() / (double)SR;
    report("medulla", "rec_gate_length_s", secs, stopped && std::fabs(secs - 1.0) < 0.05);
}

static void testSaveReload() {
    const char* path = "smoke_medulla_buffer.wav";
    std::remove(path);
    Rig rig;
    record(rig, 1.5f);
    rig.settle();
    Job j;
    j.kind = Job::SAVE;
    j.path = path;
    rig.m.pushJob(j);
    rig.settle();
    bool exists = system::exists(path);
    report("medulla", "save_writes_wav", exists, exists && rig.path() == path && !rig.flag(&Medulla::unsaved));

    json_t* root = rig.m.dataToJson();
    Rig again;
    again.m.dataFromJson(root);
    bool settled = again.settle();
    long n0 = rig.length(), n1 = again.length();
    report("medulla", "reload_same_length", (double)n1, settled && n1 == n0 && n1 > 0);
    again.resetStats();
    again.run(1.f);
    report("medulla", "reload_plays", again.mix.rms(), again.mix.rms() > 1.0);
    json_decref(root);

    // the file gone: empty, FILE MISSING, path kept
    std::remove(path);
    root = rig.m.dataToJson();
    Rig missing;
    missing.m.dataFromJson(root);
    missing.settle();
    bool fm = missing.flag(&Medulla::fileMissing);
    report("medulla", "missing_file_empty", fm, fm && !missing.m.hasMaterial.load() && missing.path() == path);
    json_decref(root);
    // and an unsaved recording is not kept by the patch
    Rig unsaved;
    record(unsaved, 1.f);
    unsaved.settle();
    root = unsaved.m.dataToJson();
    const char* fp = json_string_value(json_object_get(root, "filePath"));
    report("medulla", "unsaved_recording_no_path", fp && !*fp, fp && !*fp);
    json_decref(root);
}

static void testClear() {
    Rig rig;
    record(rig, 1.f);
    rig.settle();
    rig.press(Medulla::CLEAR_PARAM);
    rig.settle();
    rig.resetStats();
    rig.run(0.5f);
    report("medulla", "clear_silent", rig.mix.peak, !rig.m.hasMaterial.load() && rig.mix.peak == 0.f);
}

static long wavFrames(const char* path, int* channels = nullptr) {
    unsigned int ch = 0, rate = 0;
    drwav_uint64 n = 0;
    float* d = drwav_open_file_and_read_pcm_frames_f32(path, &ch, &rate, &n, nullptr);
    if (!d) return -1;
    drwav_free(d, nullptr);
    if (channels) *channels = (int)ch;
    return (long)n;
}

static void testExports() {
    Rig rig;
    record(rig, 1.f);
    rig.settle();
    const char* names[2] = { "smoke_medulla_x_H.wav", "smoke_medulla_x_P.wav" };
    for (auto n : names) std::remove(n);
    Job j;
    j.kind = Job::EXPORT_STEMS;
    j.path = "smoke_medulla_x.wav";
    rig.m.pushJob(j);
    rig.settle();
    bool all = true;
    for (auto n : names) all = all && wavFrames(n) == rig.length();
    report("medulla", "stems_written", all, all);

    std::remove("smoke_medulla_y_render.wav");
    std::remove("smoke_medulla_y_H_stretched.wav");
    rig.m.params[Medulla::STRETCH_PARAM].setValue(1.f);   // 2x
    Job k;
    k.kind = Job::EXPORT_RENDER;
    k.path = "smoke_medulla_y.wav";
    k.ctl = rig.m.knobControls(k.level);
    k.stems = true;
    rig.m.pushJob(k);
    rig.settle(30.f);
    long n = wavFrames("smoke_medulla_y_render.wav");
    double ratio = n / (double)rig.length();
    report("medulla", "render_one_pass_at_2x", ratio, std::fabs(ratio - 2.0) < 0.01);
    report("medulla", "render_stems", wavFrames("smoke_medulla_y_H_stretched.wav") == n,
           wavFrames("smoke_medulla_y_H_stretched.wav") == n);
    for (auto n2 : names) std::remove(n2);
    std::remove("smoke_medulla_y_render.wav");
    std::remove("smoke_medulla_y_H_stretched.wav");
    std::remove("smoke_medulla_y_P_stretched.wav");
}

static void testTruncate() {
    // a 20 s stereo file at 44.1 kHz into a 15 s module running at 48 kHz
    const char* path = "smoke_medulla_long.wav";
    {
        Original o;
        o.channels = 2;
        o.sampleRate = 44100.f;
        long n = 20 * 44100;
        for (int c = 0; c < 2; ++c) {
            o.ch[c].resize(n);
            for (long i = 0; i < n; ++i) o.ch[c][i] = 2.f * (float)std::sin(2.0 * M_PI * (330.0 + 110 * c) * i / 44100.0);
        }
        writeWav(path, 2, 44100.f, o.ch, n);
    }
    Rig rig;
    rig.m.maxSeconds = 15;
    rig.m.requestLoad(path);
    rig.settle(30.f);
    double secs = rig.length() / (double)SR;
    bool trunc;
    {
        std::lock_guard<std::mutex> lk(rig.m.infoMutex);
        trunc = rig.m.truncatedUntil > 0.;
    }
    report("medulla", "load_truncated_to_15s", secs, trunc && std::fabs(secs - 15.0) < 0.01);
    report("medulla", "load_stereo", rig.m.active ? rig.m.active->mat.channels : 0,
           rig.m.active && rig.m.active->mat.channels == 2);

    // a sample rate change: resampled and analysed again
    Module::SampleRateChangeEvent e;
    e.sampleRate = 96000.f;
    e.sampleTime = 1.f / 96000.f;
    rig.m.onSampleRateChange(e);
    rig.sr = 96000.f;
    rig.settle(30.f);
    double secs2 = rig.length() / 96000.0;
    report("medulla", "sample_rate_change_length_s", secs2, std::fabs(secs2 - 15.0) < 0.01);
    rig.resetStats();
    rig.run(0.5f);
    report("medulla", "sample_rate_change_plays", rig.mix.rms(), rig.mix.nans == 0 && rig.mix.rms() > 0.5);
    std::remove(path);
}

static void testMaxLength() {
    Rig rig;
    rig.m.maxSeconds = 15;
    record(rig, 16.f, false);
    bool stopped = !rig.m.recording;
    rig.settle(30.f);
    double secs = rig.length() / (double)SR;
    report("medulla", "rec_stops_at_max_s", secs, stopped && std::fabs(secs - 15.0) < 0.01);
}

static void testNan() {
    Rig rig;
    record(rig, 1.f);
    rig.settle();
    rig.m.inputs[Medulla::STRETCH_INPUT].channels = 1;
    rig.m.inputs[Medulla::STRETCH_INPUT].setVoltage(NAN);
    rig.m.inputs[Medulla::PITCH_INPUT].channels = 1;
    rig.m.inputs[Medulla::PITCH_INPUT].setVoltage(NAN);
    rig.m.inputs[Medulla::POS_INPUT].channels = 3;
    for (int c = 0; c < 3; ++c) rig.m.inputs[Medulla::POS_INPUT].setVoltage(NAN, c);
    rig.resetStats();
    rig.run(1.f, [](long) { return NAN; });
    report("medulla", "nan_inputs_finite", rig.mix.nans, rig.mix.nans == 0);
}

static long risingEdges(Rig& rig, int output, float seconds) {
    long n = 0;
    bool high = false;
    for (long i = 0; i < (long)(seconds * rig.sr); ++i) {
        rig.tick(0.f);
        bool h = rig.m.outputs[output].getVoltage() > 5.f;
        if (h && !high) n++;
        high = h;
    }
    return n;
}

static void testBeat() {
    Rig rig;
    record(rig, 2.f);   // a tone with a hit every 0.25 s
    rig.settle();
    size_t hits = rig.m.active ? rig.m.active->hits.size() : 0;
    double bpm = rig.m.active ? rig.m.active->hits.bpm : 0.;
    // eight hits, a ninth at the far end, and the recording's own start
    report("medulla", "beat_hits_found", (double)hits, hits >= 8 && hits <= 10);
    report("medulla", "beat_tempo_bpm", bpm, bpm > 0.);

    rig.m.params[Medulla::MODE_PARAM].setValue(1.f);
    rig.run(0.1f);
    long n = risingEdges(rig, Medulla::HIT_OUTPUT, 2.f);
    report("medulla", "beat_hit_out_per_loop", (double)n, n >= (long)hits - 1 && n <= (long)hits + 1);
    rig.resetStats();
    rig.run(1.f);
    report("medulla", "beat_plays", rig.mix.rms(), rig.mix.nans == 0 && rig.mix.rms() > 1.0);

    // SENS: new hits from the same components, no new separation
    const Components* before = rig.m.active ? rig.m.active->comps.get() : nullptr;
    const Analysis* oldA = rig.m.active;
    rig.m.params[Medulla::SENS_PARAM].setValue(0.f);
    rig.settle();
    bool fast = rig.m.active && rig.m.active != oldA && rig.m.active->comps.get() == before;
    report("medulla", "sens_redoes_hits_only", fast, fast);

    // HIT in FREE: the H head passing the attacks
    rig.m.params[Medulla::MODE_PARAM].setValue(0.f);
    rig.m.params[Medulla::SENS_PARAM].setValue(0.5f);
    rig.settle();
    rig.run(0.1f);
    long nf = risingEdges(rig, Medulla::HIT_OUTPUT, 2.f);
    report("medulla", "free_hit_out_per_loop", (double)nf, nf >= (long)hits - 1 && nf <= (long)hits + 1);
}

static void testClock() {
    Rig rig;
    record(rig, 2.f);
    rig.settle();
    rig.m.params[Medulla::MODE_PARAM].setValue(1.f);
    double bpm = rig.m.active ? rig.m.active->hits.bpm : 0.;
    int beats = loopBeatsAt(bpm, 2.0);
    // a 150 bpm clock, one pulse a beat: the loop lasts beats * 0.4 s
    long period = (long)(0.4 * SR);
    std::vector<long> eocs;
    bool high = false;
    for (long i = 0; i < (long)(12.0 * SR); ++i) {
        connect(rig.m, Medulla::CLOCK_INPUT, (i % period) < 48 ? 10.f : 0.f);
        rig.tick(0.f);
        bool h = rig.m.outputs[Medulla::EOC_OUTPUT].getVoltage(0) > 5.f;
        if (h && !high) eocs.push_back(i);
        high = h;
    }
    double want = beats * 0.4 * SR, worst = 0.;
    for (size_t j = 2; j < eocs.size(); ++j) worst = std::max(worst, std::fabs((eocs[j] - eocs[j - 1]) - want));
    report("medulla", "clock_loop_length_error_ms", worst * 1000. / SR,
           eocs.size() >= 4 && worst <= 0.002 * SR);

    // a pulse every 3 s: the stretch stays the clock's between the pulses,
    // stays when the clock stops, and goes when the cable comes out
    period = (long)(3.0 * SR);
    float lo = 1e9f, hi = 0.f;
    for (long i = 0; i < 6 * period; ++i) {
        connect(rig.m, Medulla::CLOCK_INPUT, i < 5 * period && (i % period) < 48 ? 10.f : 0.f);
        rig.tick(0.f);
        if (i < 3 * period) continue;
        float a = rig.m.clockAlphaNow.load();
        lo = std::min(lo, a);
        hi = std::max(hi, a);
    }
    double alpha = beats * 3.0 / 2.0;
    report("medulla", "clock_slow_stretch_holds", lo, std::fabs(lo - alpha) < 0.01 * alpha && std::fabs(hi - alpha) < 0.01 * alpha);
    rig.m.inputs[Medulla::CLOCK_INPUT].channels = 0;
    rig.tick(0.f);
    report("medulla", "clock_unplugged_lets_go", rig.m.clockAlphaNow.load(), rig.m.clockAlphaNow.load() == 0.f);

    // On the next beat: a slot picked between two pulses starts on the second
    rig.m.slotChange = SLOT_BEAT;
    rig.m.params[Medulla::SNAP_PARAM].setValue(1.f);
    rig.m.params[Medulla::START_PARAM].setValue(0.f);
    rig.m.params[Medulla::LEN_PARAM].setValue(1.f);
    period = (long)(0.4 * SR);
    long came = -1;
    bool waited = false;
    for (long i = 0; i < 12 * period; ++i) {
        connect(rig.m, Medulla::CLOCK_INPUT, (i % period) < 48 ? 10.f : 0.f);
        if (i == 8 * period + period / 2) {
            rig.m.params[Medulla::START_PARAM].setValue(0.5f);
            rig.m.params[Medulla::LEN_PARAM].setValue(0.f);
        }
        long before = rig.m.engine.slotFirst;
        rig.tick(0.f);
        if (rig.m.engine.waitFirst >= 0) waited = true;
        if (rig.m.engine.slotFirst != before) came = i;
    }
    report("medulla", "slot_change_on_the_beat", (double)(came - 9 * period), waited && std::labs(came - 9 * period) <= 1);
    json_t* j = rig.m.dataToJson();
    Rig other;
    json_object_del(j, "filePath");
    other.m.dataFromJson(j);
    report("medulla", "slot_change_saved", other.m.slotChange, other.m.slotChange == SLOT_BEAT);
    json_decref(j);
}

static void testSlices() {
    Rig rig;
    record(rig, 2.f);
    rig.settle();
    rig.m.params[Medulla::MODE_PARAM].setValue(1.f);
    const Components* c0 = rig.m.active ? rig.m.active->comps.get() : nullptr;

    // HOLD, QUANT and the grid: new hits, the same components
    rig.m.params[Medulla::HOLD_PARAM].setValue(0.6f);
    rig.m.params[Medulla::QUANT_PARAM].setValue(1.f);
    rig.settle();
    bool same = rig.m.active && rig.m.active->comps.get() == c0;
    rig.m.params[Medulla::SLICE_PARAM].setValue(1.f);   // grid, 1/16 by default
    rig.settle();
    same = same && rig.m.active && rig.m.active->comps.get() == c0;
    report("medulla", "slices_redo_hits_only", same, same);
    const Hits& h = rig.m.active->hits;
    int beats = h.beats > 0 ? h.beats : 4;
    report("medulla", "grid_slices", (double)h.size(), (int)h.size() == beats * 4);

    // PLAY one-shot on a slot: silent until the trigger, the slot, silent again
    rig.m.params[Medulla::PLAY_PARAM].setValue(1.f);
    rig.m.inputs[Medulla::TRIG_INPUT].channels = 1;
    rig.m.inputs[Medulla::START_INPUT].channels = 1;
    connect(rig.m, Medulla::TRIG_INPUT, 0.f);
    // snapped, one slot long: slot 4 by 1/12 V a slot, the START knob on slot 1
    rig.m.params[Medulla::SNAP_PARAM].setValue(1.f);
    rig.m.slotChange = SLOT_NOW;   // what START and LEN pick, not when it comes in
    rig.m.params[Medulla::LEN_PARAM].setValue(0.f);
    rig.m.slotSelect = 1;
    connect(rig.m, Medulla::START_INPUT, 3.f / 12.f);
    // switched to one-shot while playing, the region plays out, then waits
    rig.run(0.5f);
    long n = (long)h.size();
    long slotLen = (long)(rig.m.active->mat.length / n);
    long picked = rig.m.engine.slotFirst + 1;
    rig.resetStats();
    rig.run(0.2f);
    double before = rig.mix.peak;
    connect(rig.m, Medulla::TRIG_INPUT, 10.f);
    rig.tick(0.f);
    connect(rig.m, Medulla::TRIG_INPUT, 0.f);
    rig.resetStats();
    for (long i = 0; i < slotLen / 2; ++i) rig.tick(0.f);
    double during = rig.mix.rms();
    bool lit = rig.m.lights[Medulla::TRIG_LIGHT].getBrightness() > 0.5f;
    rig.run(0.05f + (float)slotLen / SR);
    rig.resetStats();
    rig.run(0.1f);
    double after = rig.mix.peak;
    bool unlit = rig.m.lights[Medulla::TRIG_LIGHT].getBrightness() < 0.5f;
    report("medulla", "oneshot_silent_before", before, before == 0.f);
    report("medulla", "start_semitone_3_is_slot_4", (double)picked, picked == 4 && rig.m.engine.slotLen == 1);
    report("medulla", "trig_plays_the_slot_rms", during, during > 0.3);
    report("medulla", "trig_light_while_playing", lit && unlit, lit && unlit);
    report("medulla", "oneshot_silent_after", after, after == 0.f);
    // the button does what the jack does
    rig.m.params[Medulla::TRIG_PARAM].setValue(1.f);
    rig.tick(0.f);
    rig.m.params[Medulla::TRIG_PARAM].setValue(0.f);
    rig.resetStats();
    for (long i = 0; i < slotLen / 2; ++i) rig.tick(0.f);
    report("medulla", "trig_button_plays_rms", rig.mix.rms(), rig.mix.rms() > 0.3);
    // START by 0..10 V across the slots: 0 V is slot 1, 5 V the middle one
    rig.m.slotSelect = 0;
    connect(rig.m, Medulla::START_INPUT, 0.f);
    rig.tick(0.f);
    bool first = rig.m.engine.slotFirst == 0;
    connect(rig.m, Medulla::START_INPUT, 5.f);
    rig.tick(0.f);
    long mid = (long)std::floor(0.5 * n);
    report("medulla", "start_spread_0V_first_5V_middle", (double)(rig.m.engine.slotFirst + 1),
           first && rig.m.engine.slotFirst == mid);
    // the knobs alone, as a click or a drag on the display sets them: slot 4,
    // then slots 4 and 5
    rig.m.inputs[Medulla::START_INPUT].channels = 0;
    rig.m.params[Medulla::START_PARAM].setValue(Medulla::slotIndexValue(3, (int)n));
    rig.tick(0.f);
    const std::vector<long>& on = rig.m.active->hits.onset;
    bool one = rig.m.engine.slotFirst == 3 && rig.m.engine.regS == on[3] && rig.m.engine.regE == on[4];
    rig.m.params[Medulla::LEN_PARAM].setValue(Medulla::slotIndexValue(1, (int)n));
    rig.tick(0.f);
    bool two = rig.m.engine.slotLen == 2 && rig.m.engine.regS == on[3] && rig.m.engine.regE == on[5];
    report("medulla", "start_len_knobs_slot_4_then_4_5", (double)rig.m.engine.slotLen, one && two);
    // SNAP off, START full left and LEN full right: the whole buffer
    rig.m.params[Medulla::SNAP_PARAM].setValue(0.f);
    rig.m.params[Medulla::START_PARAM].setValue(0.f);
    rig.m.params[Medulla::LEN_PARAM].setValue(1.f);
    rig.tick(0.f);
    report("medulla", "free_full_is_the_buffer", (double)rig.m.engine.regE,
           rig.m.engine.slotFirst == -1 && rig.m.engine.regS == 0 && rig.m.engine.regE == rig.m.active->mat.length);
}

// Freeze slices: the grid on, frozen; then DIV, and a new separation (H
// length), leave the cuts alone; let go, DIV takes effect
static void testFreezeSlices() {
    Rig rig;
    record(rig, 2.f);
    rig.settle();
    rig.m.params[Medulla::SLICE_PARAM].setValue(1.f);   // grid, 1/16
    rig.settle();
    size_t n16 = rig.m.active->hits.size();
    rig.m.freezeSlices.store(true);
    rig.m.params[Medulla::GRID_PARAM].setValue(3.f);   // 1/8
    rig.settle();
    size_t afterDiv = rig.m.active->hits.size();
    const Components* c0 = rig.m.active->comps.get();
    rig.m.params[Medulla::HLEN_PARAM].setValue(0.7f);
    rig.settle();
    bool separated = rig.m.active->comps.get() != c0;
    size_t afterSep = rig.m.active->hits.size();
    rig.m.freezeSlices.store(false);
    rig.m.reqOnsets.store(true);   // as the menu does
    rig.settle();
    size_t free8 = rig.m.active->hits.size();
    report("medulla", "freeze_slices_hold_through_div_and_separation", (double)afterSep,
           afterDiv == n16 && separated && afterSep == n16);
    report("medulla", "freeze_slices_let_go", (double)free8, free8 * 2 == n16);
}

SMOKE_MAIN(testEmpty, testRecord, testTooShort, testGate, testSaveReload, testClear,
           testExports, testTruncate, testMaxLength, testNan, testBeat, testClock, testSlices, testFreezeSlices)
