// smoke_medulla - offline checks for the medulla module. See smoke_harness.hpp
// for the shared scaffolding; test/medulla_probe measures the engine itself.
//
// The module's worker thread runs for real, so every wait here is on the
// wall clock: process() is driven in blocks while the worker loads, analyses
// or writes, until the state asked for arrives or a timeout passes.
//
// Checked: an empty module is silent; a recording stops when REC is pressed
// again, is analysed, plays back at its level and is marked unsaved; a
// recording under the minimum length is refused; the REC jack gates; MARGIN
// fills R after the debounce; Save writes a WAV and clears UNSAVED; a patch
// reloads its file, and one whose file is gone comes up empty with FILE
// MISSING; CLEAR empties; stems and a stretched render are written, the
// render one loop pass long; a file over Max length is truncated; a sample
// rate change resamples and reanalyses; a recording stops itself at Max
// length; NaN stays out.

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
    Stats mix, h, p, r;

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
        r.add(m.outputs[Medulla::R_L_OUTPUT].getVoltage());
    }
    template <typename F>
    void run(float seconds, F in) {
        for (long i = 0; i < (long)(seconds * sr); ++i) tick(in(fr));
    }
    void run(float seconds) { run(seconds, [](long) { return 0.f; }); }
    void resetStats() { mix = Stats(); h = Stats(); p = Stats(); r = Stats(); }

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
    report("medulla", "playback_r_silent_margin_1", rig.r.peak, rig.r.peak == 0.f);

    // MARGIN up: after the debounce a new analysis fills R
    rig.m.params[Medulla::MARGIN_PARAM].setValue(2.5f);
    rig.run(0.2f);
    bool notYet = rig.m.reqAnalyze.load() == false && rig.m.workerState.load() == WS_IDLE;
    rig.settle();
    rig.resetStats();
    rig.run(1.f);
    report("medulla", "margin_waits_for_debounce", notYet, notYet);
    // R is exactly silent at MARGIN 1; anything in it means a new analysis
    report("medulla", "margin_2_5_r_rms", rig.r.rms(), rig.r.rms() > 0.001);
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
    rig.m.params[Medulla::MARGIN_PARAM].setValue(2.f);
    record(rig, 1.f);
    rig.settle();
    const char* names[3] = { "smoke_medulla_x_H.wav", "smoke_medulla_x_P.wav", "smoke_medulla_x_R.wav" };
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
    std::remove("smoke_medulla_y_R_stretched.wav");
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

SMOKE_MAIN(testEmpty, testRecord, testTooShort, testGate, testSaveReload, testClear,
           testExports, testTruncate, testMaxLength, testNan)
