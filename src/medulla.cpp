// medulla.cpp - VCV Rack 2 module
// medulla (Latin: "marrow, pith, the inmost part") takes the tonal core of a
// sound out of its noisy rind. It records or loads up to 60 s of audio,
// separates it offline into a harmonic part (H) and a percussive/noisy part
// (P), and plays the two back with stretch, direction and pitch: a phase
// vocoder for H, an overlap-add for P. In BEAT mode the buffer is cut at its
// attacks, the hits are copied intact onto the stretched grid, and only the
// tails between them are stretched, or left to ring out naturally.
//
// doc/design/medulla.md is the specification. The engine lives in
// src/medulla/ (hpss.hpp the analysis, engine.hpp the playback), free of
// Rack, and test/medulla_probe measures it.
//
// Threads: process() records, swaps buffers and plays; it never allocates,
// frees or locks. One worker thread per instance does everything else (load,
// analyse, save, export, resample) and is the only thread that frees a
// buffer: what the audio thread lets go of goes back to it through atomic
// slots. The display reads an overview the worker draws up under a mutex the
// audio thread never takes.

#include "forsitan.hpp"
#include "medulla/engine.hpp"
#include "position_switch.hpp"
#include "medulla/hpss.hpp"
#include "medulla/onsets.hpp"

#include <osdialog.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstring>
#include <deque>
#include <memory>
#include <mutex>
#include <thread>

// dr_libs (public domain / MIT-0), compiled here and nowhere else: see
// src/medulla/dr/SOURCES.md
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-variable"
#pragma GCC diagnostic ignored "-Wunused-but-set-variable"
#pragma GCC diagnostic ignored "-Wimplicit-fallthrough"
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#endif
#define DR_WAV_IMPLEMENTATION
#include "medulla/dr/dr_wav.h"
#define DR_FLAC_IMPLEMENTATION
#include "medulla/dr/dr_flac.h"
#define DR_MP3_IMPLEMENTATION
#include "medulla/dr/dr_mp3.h"
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

namespace medulla {

const float kVolts = 5.f;              // a full-scale file sample, in volts
const long kMinLength = PhaseVocoder::kMaxN;   // shorter buffers are refused
const float kDebounce = 0.5f;          // s, analysis knobs settle before a new analysis
const float kTruncatedShow = 4.f;      // s the TRUNCATED flag stays up
const float kEocPulse = 0.001f;        // s
const int kOverviewColumns = 512;

enum WorkerState { WS_IDLE = 0, WS_LOADING, WS_ANALYZING };
enum RecMode { REC_GATE = 0, REC_TOGGLE };

// The buffer as recorded or loaded, at its own sample rate.
struct Original {
    int channels = 0;
    float sampleRate = 48000.f;
    std::vector<float> ch[2];
    long length() const { return (long)ch[0].size(); }
};

// The two components of a buffer, shared by every analysis made from them:
// a change of SENS or HIT makes a new analysis with new hits and the same
// components, without copying them.
struct Components {
    std::vector<float> h[2], p[2];
};

// One analysis: what the engine plays. Built and freed by the worker only;
// the audio thread swaps pointers to it.
struct Analysis {
    std::shared_ptr<const Original> orig;
    std::shared_ptr<const Components> comps;
    Hits hits;
    Material mat;
    void view() {
        mat = Material();
        if (!orig || !comps) return;
        mat.channels = orig->channels;
        mat.length = orig->length();
        for (int c = 0; c < 2; ++c) {
            int cc = c < orig->channels ? c : 0;
            mat.comp[COMP_H][c] = comps->h[cc].data();
            mat.comp[COMP_P][c] = comps->p[cc].data();
        }
        mat.onset = hits.onset.empty() ? nullptr : hits.onset.data();
        mat.hitLen = hits.length.empty() ? nullptr : hits.length.data();
        mat.target = hits.target.empty() ? nullptr : hits.target.data();
        mat.nHits = (long)hits.size();
    }
};

// A recording buffer, allocated by the worker at the length REC may fill.
struct RecBuffer {
    std::vector<float> ch[2];
    int channels = 1;
    long capacity = 0;
    long written = 0;
    float sampleRate = 48000.f;
};

// What the display draws: per column of the buffer, the original's extent
// and the H and P peaks; the attacks as fractions of the buffer; the tempo.
struct Overview {
    int columns = 0;
    std::vector<float> lo, hi, h, p;
    std::vector<float> hits;
    std::vector<float> starts;   // where each slot starts
    double bpm = 0.;
    int beats = 0;
};

// A request from the UI thread that carries data.
struct Job {
    enum Kind { LOAD, SAVE, EXPORT_STEMS, EXPORT_RENDER } kind = LOAD;
    std::string path;
    bool fromPatch = false;
    // render
    Controls ctl;
    float level[COMP_COUNT] = { 1.f, 1.f };
    bool stems = false;
};

// ---------------------------------------------------------------- audio files

inline std::string lowerExt(const std::string& path) {
    std::string e = system::getExtension(path);
    for (char& c : e) c = (char)std::tolower((unsigned char)c);
    return e;
}

// Decode a WAV, FLAC or MP3 file: up to two channels, as floats in -1..1,
// at most maxSeconds of it (truncated says whether there was more).
inline bool decodeFile(const std::string& path, Original& out, float maxSeconds, bool& truncated) {
    unsigned int channels = 0, rate = 0;
    drwav_uint64 frames = 0;
    float* data = nullptr;
    int lib = 0;   // which library's free goes with the data
    std::string ext = lowerExt(path);
    if (ext == ".wav" || ext == ".wave")
        data = drwav_open_file_and_read_pcm_frames_f32(path.c_str(), &channels, &rate, &frames, nullptr);
    else if (ext == ".flac") {
        drflac_uint64 n = 0;
        data = drflac_open_file_and_read_pcm_frames_f32(path.c_str(), &channels, &rate, &n, nullptr);
        frames = n;
        lib = 1;
    }
    else if (ext == ".mp3") {
        drmp3_config cfg;
        drmp3_uint64 n = 0;
        data = drmp3_open_file_and_read_pcm_frames_f32(path.c_str(), &cfg, &n, nullptr);
        channels = cfg.channels;
        rate = cfg.sampleRate;
        frames = n;
        lib = 2;
    }
    auto release = [&]() {
        if (!data) return;
        if (lib == 1) drflac_free(data, nullptr);
        else if (lib == 2) drmp3_free(data, nullptr);
        else drwav_free(data, nullptr);
    };
    if (!data || channels == 0 || rate == 0 || frames == 0) {
        release();
        return false;
    }
    long n = (long)frames;
    long maxFrames = (long)(maxSeconds * rate);
    truncated = n > maxFrames;
    if (truncated) n = maxFrames;
    int keep = channels >= 2 ? 2 : 1;
    out.channels = keep;
    out.sampleRate = (float)rate;
    for (int c = 0; c < keep; ++c) {
        out.ch[c].resize(n);
        for (long i = 0; i < n; ++i) out.ch[c][i] = data[(size_t)i * channels + c];
    }
    release();
    return true;
}

// Resample every channel of o to rate, in place (speex, through Rack).
inline void resampleTo(Original& o, float rate) {
    if ((int)o.sampleRate == (int)rate || o.length() == 0) {
        o.sampleRate = rate;
        return;
    }
    for (int c = 0; c < o.channels; ++c) {
        dsp::SampleRateConverter<1> src;
        src.setQuality(8);
        src.setRates((int)o.sampleRate, (int)rate);
        const std::vector<float>& in = o.ch[c];
        long want = (long)std::llround((double)in.size() * rate / o.sampleRate);
        std::vector<float> out;
        out.reserve(want + 1024);
        int skip = src.st ? speex_resampler_get_output_latency(src.st) : 0;
        std::vector<float> tail(4096, 0.f);
        std::vector<float> chunk(16384);
        long pos = 0, fed = 0, zeros = (long)tail.size() * 4;
        while ((long)out.size() < want + skip) {
            const float* ip;
            int inN;
            if (pos < (long)in.size()) {
                ip = &in[pos];
                inN = (int)std::min<long>(4096, (long)in.size() - pos);
            }
            else if (fed < zeros) {
                ip = tail.data();
                inN = (int)tail.size();
            }
            else break;
            int outN = (int)chunk.size();
            int used = inN;
            src.process(ip, 1, &used, chunk.data(), 1, &outN);
            if (pos < (long)in.size()) pos += used;
            else fed += used;
            out.insert(out.end(), chunk.begin(), chunk.begin() + outN);
            if (used == 0 && outN == 0) break;
        }
        std::vector<float> fin(want, 0.f);
        for (long i = 0; i < want && i + skip < (long)out.size(); ++i) fin[i] = out[i + skip];
        o.ch[c].swap(fin);
    }
    o.sampleRate = rate;
}

// A stream of 32-bit float WAV frames, written as they come.
struct WavWriter {
    drwav wav;
    bool open = false;
    int channels = 1;
    std::vector<float> inter;
    bool begin(const std::string& path, int ch, float rate) {
        drwav_data_format f;
        f.container = drwav_container_riff;
        f.format = DR_WAVE_FORMAT_IEEE_FLOAT;
        f.channels = (drwav_uint32)ch;
        f.sampleRate = (drwav_uint32)rate;
        f.bitsPerSample = 32;
        channels = ch;
        open = drwav_init_file_write(&wav, path.c_str(), &f, nullptr);
        return open;
    }
    // frames of each channel, in volts
    void write(const float* const* data, long n) {
        inter.resize((size_t)n * channels);
        for (long i = 0; i < n; ++i)
            for (int c = 0; c < channels; ++c) inter[(size_t)i * channels + c] = data[c][i] / kVolts;
        drwav_write_pcm_frames(&wav, (drwav_uint64)n, inter.data());
    }
    void end() {
        if (open) drwav_uninit(&wav);
        open = false;
    }
    ~WavWriter() { end(); }
};

inline bool writeWav(const std::string& path, int channels, float rate,
                     const std::vector<float>* ch, long n) {
    WavWriter w;
    if (!w.begin(path, channels, rate)) return false;
    const float* d[2] = { ch[0].data(), channels > 1 ? ch[1].data() : ch[0].data() };
    w.write(d, n);
    w.end();
    return true;
}

} // namespace medulla

using namespace medulla;

struct Medulla : Module {
    enum ParamId {
        REC_PARAM, CLEAR_PARAM,
        MODE_PARAM, TAILS_PARAM, SENS_PARAM, HOLD_PARAM, HIT_PARAM,
        QUANT_PARAM, GRID_PARAM, SLICE_PARAM,
        STRETCH_PARAM, LOOP_START_PARAM, LOOP_END_PARAM,
        FREEZE_PARAM, REVERSE_PARAM, PITCH_PARAM, SLOT_PARAM, TRIG_PARAM, PLAY_PARAM,
        LEVEL_H_PARAM, LEVEL_P_PARAM,
        // the separation's own: sliders in the menu, not on the panel
        HLEN_PARAM, PLEN_PARAM, BIAS_PARAM,
        PARAMS_LEN
    };
    enum InputId {
        IN_L_INPUT, IN_R_INPUT, REC_INPUT, FREEZE_INPUT, REVERSE_INPUT,
        PITCH_INPUT, POS_INPUT, STRETCH_INPUT, LOOP_START_INPUT, LOOP_END_INPUT,
        CLOCK_INPUT, TRIG_INPUT, SLOT_INPUT, LEVEL_H_INPUT, LEVEL_P_INPUT,
        INPUTS_LEN
    };
    enum OutputId {
        H_L_OUTPUT, H_R_OUTPUT, P_L_OUTPUT, P_R_OUTPUT,
        MIX_L_OUTPUT, MIX_R_OUTPUT, POS_OUTPUT, EOC_OUTPUT, HIT_OUTPUT,
        OUTPUTS_LEN
    };
    enum LightId {
        REC_LIGHT, FREEZE_LIGHT, REVERSE_LIGHT, TRIG_LIGHT,
        LIGHTS_LEN
    };

    // ------------------------------------------------ menu (doc/design 13)
    int maxSeconds = 60;
    int recMode = REC_GATE;
    bool normalize = false;
    int fftSizeAnalysis = 4096;
    bool stereoMaskLinked = true;
    int pvSize = 4096;
    int pvPhase = PV_LOCKED;
    bool stereoPhaseLinked = true;
    int olaSize = 512;
    int olaJitter = JITTER_LOW;
    bool olaReverseGrains = true;
    bool pitchQuantize = false;
    bool oneShotHold = false;
    bool renderStems = false;
    int slotSelect = 0;         // SLOT CV: 0 = 0..10 V across the slots, 1 = 1/12 V per slot
    bool trigGate = false;      // TRIG: a trigger, or (one-shot) a gate held to play
    int clockPpqn = 1;          // CLOCK pulses per beat
    int loopBeats = 0;          // beats in the loop under a clock; 0 = from the tempo found

    // ------------------------------------------------ audio thread
    medulla::Engine engine;
    Controls ctl;
    Analysis* active = nullptr;
    RecBuffer* rec = nullptr;
    bool recording = false;
    bool recWanted = false;
    bool recPending = false;    // a buffer has been asked for
    bool freezeLatch = false, reverseLatch = false;
    dsp::BooleanTrigger recButton, clearButton, freezeButton, reverseButton;
    dsp::SchmittTrigger recTrigger;
    bool recGateHigh = false;
    dsp::PulseGenerator eocPulse[COMP_COUNT], hitPulse;
    dsp::SchmittTrigger clockTrigger, trigTrigger;
    bool trigWasHigh = true;    // as a Schmitt trigger: high at the start is no edge
    bool playingNow = false;
    ClockFollower clock;
    bool sepDirty = false;      // the separation's knobs moved, not only SENS/HIT
    dsp::ClockDivider controlDivider, lightDivider;
    float analysisKey[12] = {};
    float debounce = -1.f;

    // ------------------------------------------------ shared with the worker
    std::atomic<Analysis*> incoming{nullptr};
    std::atomic<Analysis*> retired[4];
    std::atomic<RecBuffer*> recReady{nullptr};
    std::atomic<RecBuffer*> recDone{nullptr};
    std::atomic<bool> reqRecord{false};
    std::atomic<int> reqRecChannels{1};
    std::atomic<bool> reqClear{false};
    std::atomic<bool> reqAnalyze{false};
    std::atomic<bool> reqOnsets{false};
    std::atomic<float> clockAlphaNow{0.f};   // the stretch a clock gives, 0 without one
    std::atomic<bool> reqResample{false};
    std::atomic<bool> cancel{false};
    std::atomic<float> progress{0.f};
    std::atomic<int> workerState{WS_IDLE};
    std::atomic<bool> hasMaterial{false};
    std::atomic<bool> isRecording{false};
    std::atomic<float> engineRate{48000.f};
    std::atomic<float> recSeconds{0.f};

    // display: heads as fractions of the buffer, loop, directions
    std::atomic<float> headFrac[COMP_COUNT];
    std::atomic<int> headDir[COMP_COUNT];
    std::atomic<float> loopA{0.f}, loopB{1.f};
    std::atomic<int> slotIndex{0};   // 0 = the loop, n = slot n
    std::atomic<int> slotTotal{0};
    std::atomic<bool> clickTrig{false};   // a click on the slot playing: start it again

    // SLOT: the loop at the left, then one step per slot; the slots change
    // with the analysis, so the knob is a fraction and says which it picks
    struct SlotQuantity : ParamQuantity {
        int total() {
            Medulla* m = static_cast<Medulla*>(module);
            return m ? m->slotTotal.load() : 0;
        }
        std::string getDisplayValueString() override {
            int n = total();
            int i = Medulla::slotOf(getValue(), n);
            if (i == 0) return "loop";
            return string::f("%d of %d", i, n);
        }
        void setDisplayValueString(std::string s) override {
            int n = total();
            if (s == "loop" || s == "all") {
                setValue(0.f);
                return;
            }
            int i = std::atoi(s.c_str());
            setValue(Medulla::slotValue(clamp(i, 0, n), n));
        }
    };
    static int slotOf(float v, int n) {
        return clamp((int)std::floor(clamp(v, 0.f, 1.f) * (n + 1)), 0, n);
    }
    static float slotValue(int i, int n) {
        return i <= 0 ? 0.f : clamp((i + 0.5f) / (n + 1), 0.f, 1.f);
    }

    // ------------------------------------------------ worker
    std::thread worker;
    std::mutex jobMutex;
    std::condition_variable jobCv;
    std::deque<Job> jobs;
    bool stopping = false;
    std::shared_ptr<const Original> current;   // worker only
    Analysis* lastPublished = nullptr;          // worker only, freed by the worker only

    // under infoMutex: what the UI thread shows and saves
    std::mutex infoMutex;
    std::string filePath;
    bool unsaved = false;
    bool fileMissing = false;
    bool tooShort = false;
    bool loadFailed = false;
    double truncatedUntil = 0.;
    Overview overview;
    int overviewVersion = 0;

    Medulla() {
        config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
        // one literal line per control: tools/audition/modspec reads the
        // defaults from them
        configButton(REC_PARAM, "Record");
        configButton(CLEAR_PARAM, "Clear the buffer");
        configSwitch(MODE_PARAM, 0.f, 1.f, 0.f, "Mode", {"Free", "Beat"});
        configParam(HLEN_PARAM, 0.f, 1.f, 0.4628f, "H length", " ms", 20.f, 50.f);   // 200 ms
        configParam(PLEN_PARAM, 0.f, 1.f, 0.4363f, "P length", " Hz", 40.f, 100.f);   // 500 Hz
        configParam(BIAS_PARAM, -1.f, 1.f, 0.f, "Bias");
        configParam(SENS_PARAM, 0.f, 1.f, 0.5f, "Sensitivity (BEAT: how sharp an attack must be to count as a hit)", "%", 0.f, 100.f);
        configParam(HOLD_PARAM, 0.f, 1.f, 0.2808f, "Hold (no attack this soon after another)", " ms", 50.f, 10.f);   // 30 ms
        configParam(HIT_PARAM, 0.f, 1.f, 0.5981f, "Hit (BEAT: the longest a hit lasts)", " ms", 20.f, 10.f);   // 60 ms
        configParam(QUANT_PARAM, 0.f, 1.f, 0.f, "Quantize (BEAT: attacks played towards the grid)", "%", 0.f, 100.f);
        configSwitch(GRID_PARAM, 0.f, 5.f, 4.f, "Grid", {"1 bar", "1/2", "1/4", "1/8", "1/16", "1/32"});
        configSwitch(SLICE_PARAM, 0.f, 1.f, 0.f, "Slices", {"At the attacks", "On a grid"});
        configParam(STRETCH_PARAM, -3.f, 5.f, 0.f, "Stretch", "x", 2.f);
        configParam(LOOP_START_PARAM, 0.f, 1.f, 0.f, "Loop start", "%", 0.f, 100.f);
        configParam(LOOP_END_PARAM, 0.f, 1.f, 1.f, "Loop end", "%", 0.f, 100.f);
        configButton(FREEZE_PARAM, "Freeze (latching)");
        configButton(REVERSE_PARAM, "Reverse (latching)");
        configParam(PITCH_PARAM, -24.f, 24.f, 0.f, "Pitch", " semitones");
        configSwitch(TAILS_PARAM, 0.f, 2.f, 1.f, "Tails stretched (BEAT; the other rings out naturally)", {"P", "H and P", "H"});
        configParam<SlotQuantity>(SLOT_PARAM, 0.f, 1.f, 0.f, "Slot (left: the loop between START and END)");
        configButton(TRIG_PARAM, "Trigger (the region from its start)");
        configSwitch(PLAY_PARAM, 0.f, 2.f, 0.f, "Play", {"Loop", "One-shot (on a trigger)", "Ping-pong"});
        configParam(LEVEL_H_PARAM, 0.f, 2.f, 1.f, "Harmonic level", "%", 0.f, 100.f);
        configParam(LEVEL_P_PARAM, 0.f, 2.f, 1.f, "Percussive level", "%", 0.f, 100.f);

        configInput(IN_L_INPUT, "Left");
        configInput(IN_R_INPUT, "Right (patched when REC starts: a stereo recording)");
        configInput(REC_INPUT, "Record (gate or toggle, see the menu)");
        configInput(FREEZE_INPUT, "Freeze gate (poly: H, P)");
        configInput(REVERSE_INPUT, "Reverse gate (poly: H, P; flips the button)");
        configInput(PITCH_INPUT, "Pitch 1 V/oct (poly: H, P)");
        configInput(POS_INPUT, "Position 0..10 V (poly: H, P; patched = scrub)");
        configInput(STRETCH_INPUT, "Stretch 1 V/oct (+1 V doubles the duration)");
        configInput(LOOP_START_INPUT, "Loop start CV (0..10 V)");
        configInput(LOOP_END_INPUT, "Loop end CV (0..10 V)");
        configInput(TRIG_INPUT, "Trigger (the region from its start; one-shot: plays it, or while held, see the menu)");
        configInput(SLOT_INPUT, "Slot CV, added to the knob (0..10 V across them, or 1/12 V each: see the menu)");
        configInput(CLOCK_INPUT, "Clock (sets the stretch so the loop lasts its beats; pulses per beat in the menu)");
        configInput(LEVEL_H_INPUT, "Harmonic level CV (10 V = +100%)");
        configInput(LEVEL_P_INPUT, "Percussive level CV (10 V = +100%)");
        configOutput(H_L_OUTPUT, "Harmonic left");
        configOutput(H_R_OUTPUT, "Harmonic right");
        configOutput(P_L_OUTPUT, "Percussive left");
        configOutput(P_R_OUTPUT, "Percussive right");
        configOutput(MIX_L_OUTPUT, "Mix left");
        configOutput(MIX_R_OUTPUT, "Mix right");
        configOutput(POS_OUTPUT, "Position in the loop, 0..10 V (poly: H, P)");
        configOutput(EOC_OUTPUT, "End of cycle trigger (poly: H, P)");
        configOutput(HIT_OUTPUT, "A trigger at every hit played");
        configLight(REC_LIGHT, "Recording");
        configLight(FREEZE_LIGHT, "Freeze");
        configLight(REVERSE_LIGHT, "Reverse");
        configLight(TRIG_LIGHT, "Playing");

        for (int i = 0; i < 4; ++i) retired[i].store(nullptr);
        for (int k = 0; k < COMP_COUNT; ++k) {
            headFrac[k].store(0.f);
            headDir[k].store(1);
        }
        readAnalysisKey(analysisKey);
        controlDivider.setDivision(256);
        lightDivider.setDivision(64);
        float sr = APP && APP->engine ? APP->engine->getSampleRate() : 48000.f;
        engineRate.store(sr);
        engine.setSampleRate(sr);
        worker = std::thread([this]() { workerLoop(); });
    }

    ~Medulla() {
        cancel.store(true);
        {
            std::lock_guard<std::mutex> lk(jobMutex);
            stopping = true;
        }
        jobCv.notify_all();
        if (worker.joinable()) worker.join();
        // the worker is gone: everything left is ours to free
        Analysis* a = incoming.exchange(nullptr);
        if (a && a != active) delete a;
        for (int i = 0; i < 4; ++i) {
            Analysis* r = retired[i].exchange(nullptr);
            if (r && r != active) delete r;
        }
        delete active;
        delete rec;
        delete recReady.exchange(nullptr);
        delete recDone.exchange(nullptr);
    }

    // ================================================================ requests

    void pushJob(const Job& j) {
        {
            std::lock_guard<std::mutex> lk(jobMutex);
            jobs.push_back(j);
        }
        jobCv.notify_all();
    }

    // LOAD from the UI thread; ignored while recording (doc/design 4)
    void requestLoad(const std::string& path, bool fromPatch = false) {
        if (isRecording.load()) return;
        cancel.store(true);
        Job j;
        j.kind = Job::LOAD;
        j.path = path;
        j.fromPatch = fromPatch;
        pushJob(j);
    }

    void requestClearFromUi() {
        cancel.store(true);
        reqClear.store(true);
        jobCv.notify_all();
    }

    // ================================================================ worker

    void sweepRetired() {
        for (int i = 0; i < 4; ++i) {
            Analysis* r = retired[i].exchange(nullptr);
            if (r) {
                if (r == lastPublished) lastPublished = nullptr;
                delete r;
            }
        }
    }

    void publish(Analysis* a) {
        sweepRetired();
        Analysis* prev = incoming.exchange(a);
        if (prev) {
            // never reached the audio thread
            if (prev == lastPublished) lastPublished = nullptr;
            delete prev;
        }
        lastPublished = a;
        hasMaterial.store(a && a->mat.length > 0);
    }

    HpssParams analysisParams() {
        HpssParams p;
        p.fftSize = fftSizeAnalysis;
        p.hLenMs = 50.f * std::pow(20.f, params[HLEN_PARAM].getValue());
        p.pLenHz = 100.f * std::pow(40.f, params[PLEN_PARAM].getValue());
        p.bias = params[BIAS_PARAM].getValue();
        p.linked = stereoMaskLinked;
        return p;
    }

    OnsetParams onsetParams() {
        OnsetParams o;
        o.sens = params[SENS_PARAM].getValue();
        o.hitMaxMs = 10.f * std::pow(20.f, params[HIT_PARAM].getValue());
        o.holdMs = 10.f * std::pow(50.f, params[HOLD_PARAM].getValue());
        o.slice = params[SLICE_PARAM].getValue() > 0.5f ? SLICE_GRID : SLICE_ONSETS;
        o.gridDiv = 0.25 * std::exp2(clamp(std::round(params[GRID_PARAM].getValue()), 0.f, 5.f));
        o.quant = params[QUANT_PARAM].getValue();
        return o;
    }

    // the hits of an analysis, from the mid of its original and of its P
    void findAttacks(Analysis& a) {
        const Original& o = *a.orig;
        long n = o.length();
        std::vector<float> mid(n), pm(n);
        for (long i = 0; i < n; ++i) {
            mid[i] = o.channels > 1 ? 0.5f * (o.ch[0][i] + o.ch[1][i]) : o.ch[0][i];
            pm[i] = o.channels > 1 ? 0.5f * (a.comps->p[0][i] + a.comps->p[1][i]) : a.comps->p[0][i];
        }
        a.hits = findHits(mid, pm, o.sampleRate, onsetParams());
    }

    void makeOverview(const Analysis& a) {
        Overview o;
        const Original& src = *a.orig;
        long n = src.length();
        int cols = kOverviewColumns;
        o.columns = cols;
        o.lo.assign(cols, 0.f);
        o.hi.assign(cols, 0.f);
        o.h.assign(cols, 0.f);
        o.p.assign(cols, 0.f);
        for (int x = 0; x < cols && n > 0; ++x) {
            long i0 = (long)((double)x / cols * n), i1 = std::max(i0 + 1, (long)((double)(x + 1) / cols * n));
            float lo = 0.f, hi = 0.f, hp = 0.f, pp = 0.f;
            for (long i = i0; i < i1 && i < n; ++i) {
                for (int c = 0; c < src.channels; ++c) {
                    float v = src.ch[c][i];
                    lo = std::min(lo, v);
                    hi = std::max(hi, v);
                    hp = std::max(hp, std::fabs(a.comps->h[c][i]));
                    pp = std::max(pp, std::fabs(a.comps->p[c][i]));
                }
            }
            o.lo[x] = lo;
            o.hi[x] = hi;
            o.h[x] = hp;
            o.p[x] = pp;
        }
        for (long on : a.hits.onset) o.hits.push_back(n > 0 ? (float)on / n : 0.f);
        // the slots, as the engine cuts the whole buffer (BeatView): a first
        // one before the first attack, unless that is at the start
        if (a.hits.onset.empty() || a.hits.onset[0] > 0) o.starts.push_back(0.f);
        o.starts.insert(o.starts.end(), o.hits.begin(), o.hits.end());
        std::lock_guard<std::mutex> lk(infoMutex);
        overview.lo.swap(o.lo);
        overview.hi.swap(o.hi);
        overview.h.swap(o.h);
        overview.p.swap(o.p);
        overview.hits.swap(o.hits);
        overview.starts.swap(o.starts);
        overview.bpm = a.hits.bpm;
        overview.beats = a.hits.beats;
        overview.columns = o.columns;
        overviewVersion++;
    }

    void clearOverview() {
        std::lock_guard<std::mutex> lk(infoMutex);
        overview = Overview();
        overviewVersion++;
    }

    // Analyse `current` and publish it. false if cancelled or failed.
    bool analyseCurrent() {
        if (!current || current->length() == 0) return false;
        workerState.store(WS_ANALYZING);
        progress.store(0.f);
        // a sample rate change since the buffer was made: resample first
        float rate = engineRate.load();
        if ((int)current->sampleRate != (int)rate) {
            std::shared_ptr<Original> o = std::make_shared<Original>(*current);
            resampleTo(*o, rate);
            current = o;
        }
        cancel.store(false);
        std::unique_ptr<Analysis> a(new Analysis());
        a->orig = current;
        std::shared_ptr<Components> comps = std::make_shared<Components>();
        HpssParams prm = analysisParams();
        const float* in[2] = { current->ch[0].data(), current->channels > 1 ? current->ch[1].data() : nullptr };
        bool ok = hpss(in, current->channels, (size_t)current->length(), current->sampleRate, prm,
                       comps->h, comps->p, &cancel, &progress);
        if (ok) {
            a->comps = comps;
            findAttacks(*a);
        }
        workerState.store(WS_IDLE);
        if (!ok) return false;
        a->view();
        makeOverview(*a);
        publish(a.release());
        return true;
    }

    // SENS or HIT moved: the same components, new hits.
    void redoAttacks() {
        Analysis* last = lastPublished;
        if (!last || !last->orig || !last->comps) return;
        std::unique_ptr<Analysis> a(new Analysis());
        a->orig = last->orig;
        a->comps = last->comps;
        findAttacks(*a);
        a->view();
        makeOverview(*a);
        publish(a.release());
    }

    // A new buffer from a recording or a file: checks, normalise, analyse.
    bool adopt(std::shared_ptr<Original> o, const std::string& path, bool fromRecording) {
        if (o->length() < kMinLength) {
            std::lock_guard<std::mutex> lk(infoMutex);
            tooShort = true;
            return false;
        }
        if (normalize) {
            float peak = 0.f;
            for (int c = 0; c < o->channels; ++c)
                for (float v : o->ch[c]) peak = std::max(peak, std::fabs(v));
            if (peak > 1e-6f) {
                float g = kVolts / peak;
                for (int c = 0; c < o->channels; ++c)
                    for (float& v : o->ch[c]) v *= g;
            }
        }
        current = o;
        {
            std::lock_guard<std::mutex> lk(infoMutex);
            filePath = path;
            unsaved = fromRecording;
            fileMissing = false;
            tooShort = false;
            loadFailed = false;
        }
        return analyseCurrent();
    }

    void doClear() {
        current.reset();
        std::unique_ptr<Analysis> empty(new Analysis());
        publish(empty.release());
        clearOverview();
        std::lock_guard<std::mutex> lk(infoMutex);
        filePath.clear();
        unsaved = false;
        fileMissing = false;
        tooShort = false;
        loadFailed = false;
    }

    void doLoad(const Job& j) {
        if (j.fromPatch && !system::exists(j.path)) {
            current.reset();
            std::unique_ptr<Analysis> empty(new Analysis());
            publish(empty.release());
            clearOverview();
            std::lock_guard<std::mutex> lk(infoMutex);
            filePath = j.path;   // kept until CLEAR or a new load
            fileMissing = true;
            unsaved = false;
            return;
        }
        workerState.store(WS_LOADING);
        std::shared_ptr<Original> o = std::make_shared<Original>();
        bool truncated = false;
        bool ok = decodeFile(j.path, *o, (float)maxSeconds, truncated);
        if (ok) {
            for (int c = 0; c < o->channels; ++c)
                for (float& v : o->ch[c]) v *= kVolts;
            resampleTo(*o, engineRate.load());
        }
        workerState.store(WS_IDLE);
        if (!ok) {
            std::lock_guard<std::mutex> lk(infoMutex);
            loadFailed = true;
            return;
        }
        if (truncated) {
            std::lock_guard<std::mutex> lk(infoMutex);
            truncatedUntil = system::getTime() + kTruncatedShow;
        }
        adopt(o, j.path, false);
    }

    void doSave(const Job& j) {
        if (!current) return;
        if (!writeWav(j.path, current->channels, current->sampleRate, current->ch, current->length())) {
            WARN("medulla: cannot write %s", j.path.c_str());
            return;
        }
        std::lock_guard<std::mutex> lk(infoMutex);
        filePath = j.path;
        unsaved = false;
        fileMissing = false;
    }

    static std::string stemBase(const std::string& path) {
        std::string ext = system::getExtension(path);
        return ext.empty() ? path : path.substr(0, path.size() - ext.size());
    }

    void doExportStems(const Job& j) {
        Analysis* a = lastPublished;
        if (!a || !a->orig || !a->comps) return;
        std::string base = stemBase(j.path);
        long n = a->mat.length;
        int ch = a->orig->channels;
        float rate = a->orig->sampleRate;
        writeWav(base + "_H.wav", ch, rate, a->comps->h, n);
        writeWav(base + "_P.wav", ch, rate, a->comps->p, n);
    }

    // One full pass of the H head over the loop, offline, at the knob values.
    void doExportRender(const Job& j) {
        Analysis* a = lastPublished;
        if (!a || !a->orig || a->mat.length <= 0) return;
        std::string base = stemBase(j.path);
        float rate = a->orig->sampleRate;
        int ch = a->orig->channels;
        std::unique_ptr<medulla::Engine> e(new medulla::Engine());
        e->setSampleRate(rate);
        Controls c = j.ctl;
        for (int k = 0; k < COMP_COUNT; ++k) c.freeze[k] = false;   // a frozen pass never ends
        c.scrub = false;
        c.trig = true;
        c.gateMode = false;
        e->setMaterial(&a->mat, c);
        e->region(c);
        long latency = c.pvSize / 2;
        long total = (long)std::ceil((e->regE - e->regS) * std::max(1.f / 16.f, c.alpha[COMP_H]));
        WavWriter mix, stems[COMP_COUNT];
        if (!mix.begin(base + "_render.wav", ch, rate)) return;
        const char* names[COMP_COUNT] = { "_H_stretched.wav", "_P_stretched.wav" };
        if (j.stems)
            for (int k = 0; k < COMP_COUNT; ++k)
                stems[k].begin(base + names[k], ch, rate);
        const long block = 4096;
        std::vector<float> buf[1 + COMP_COUNT][2];
        for (auto& b : buf) for (auto& v : b) v.resize(block);
        long done = -latency;
        cancel.store(false);
        while (done < total && !cancel.load()) {
            long n = 0;
            while (n < block && done < total) {
                Out o = e->process(c);
                c.trig = false;
                if (done >= 0) {
                    for (int cc = 0; cc < 2; ++cc) {
                        float m = 0.f;
                        for (int k = 0; k < COMP_COUNT; ++k) {
                            buf[1 + k][cc][n] = o.comp[k][cc];
                            m += j.level[k] * o.comp[k][cc];
                        }
                        buf[0][cc][n] = m;
                    }
                    n++;
                }
                done++;
            }
            const float* d[2] = { buf[0][0].data(), buf[0][1].data() };
            mix.write(d, n);
            for (int k = 0; k < COMP_COUNT; ++k) {
                if (!stems[k].open) continue;
                const float* s[2] = { buf[1 + k][0].data(), buf[1 + k][1].data() };
                stems[k].write(s, n);
            }
            progress.store((float)std::max(0L, done) / std::max(1L, total));
        }
    }

    void finishRecording(RecBuffer* rb) {
        std::unique_ptr<RecBuffer> hold(rb);
        if (rb->written <= 0) return;
        std::shared_ptr<Original> o = std::make_shared<Original>();
        o->channels = rb->channels;
        o->sampleRate = rb->sampleRate;
        for (int c = 0; c < rb->channels; ++c) {
            o->ch[c].assign(rb->ch[c].begin(), rb->ch[c].begin() + rb->written);
        }
        hold.reset();   // the 60 s buffer goes before the analysis needs memory
        adopt(o, "", true);
    }

    void workerLoop() {
        while (true) {
            {
                std::unique_lock<std::mutex> lk(jobMutex);
                jobCv.wait_for(lk, std::chrono::milliseconds(20),
                               [&]() { return stopping || !jobs.empty(); });
                if (stopping) break;
            }
            sweepRetired();
            try {
                if (reqRecord.exchange(false)) {
                    std::unique_ptr<RecBuffer> rb(new RecBuffer());
                    rb->channels = reqRecChannels.load();
                    rb->sampleRate = engineRate.load();
                    rb->capacity = (long)(maxSeconds * rb->sampleRate);
                    for (int c = 0; c < rb->channels; ++c) rb->ch[c].assign(rb->capacity, 0.f);
                    delete recReady.exchange(rb.release());
                    continue;
                }
                if (RecBuffer* rb = recDone.exchange(nullptr)) {
                    finishRecording(rb);
                    continue;
                }
                if (reqClear.exchange(false)) {
                    doClear();
                    continue;
                }
                Job j;
                bool have = false;
                {
                    std::lock_guard<std::mutex> lk(jobMutex);
                    if (!jobs.empty()) {
                        j = jobs.front();
                        jobs.pop_front();
                        have = true;
                    }
                }
                if (have) {
                    switch (j.kind) {
                        case Job::LOAD: doLoad(j); break;
                        case Job::SAVE: doSave(j); break;
                        case Job::EXPORT_STEMS: doExportStems(j); break;
                        case Job::EXPORT_RENDER: doExportRender(j); break;
                    }
                    continue;
                }
                if (reqResample.exchange(false) | reqAnalyze.exchange(false)) {
                    reqOnsets.store(false);   // a new analysis finds its own hits
                    analyseCurrent();
                    continue;
                }
                if (reqOnsets.exchange(false)) {
                    redoAttacks();
                    continue;
                }
            }
            catch (const std::bad_alloc&) {
                workerState.store(WS_IDLE);
                WARN("medulla: out of memory");
                std::lock_guard<std::mutex> lk(infoMutex);
                loadFailed = true;
            }
            catch (...) {
                workerState.store(WS_IDLE);
                WARN("medulla: worker job failed");
            }
        }
    }

    // ================================================================ module

    void onSampleRateChange(const SampleRateChangeEvent& e) override {
        engineRate.store(e.sampleRate);
        engine.setSampleRate(e.sampleRate);
        cancel.store(true);
        reqResample.store(true);
    }

    void onReset(const ResetEvent& e) override {
        Module::onReset(e);
        maxSeconds = 60;
        recMode = REC_GATE;
        normalize = false;
        fftSizeAnalysis = 4096;
        stereoMaskLinked = true;
        pvSize = 4096;
        pvPhase = PV_LOCKED;
        stereoPhaseLinked = true;
        olaSize = 512;
        olaJitter = JITTER_LOW;
        olaReverseGrains = true;
        pitchQuantize = false;
        oneShotHold = false;
        renderStems = false;
        clockPpqn = 1;
        loopBeats = 0;
        slotSelect = 0;
        trigGate = false;
        freezeLatch = false;
        reverseLatch = false;
    }

    json_t* dataToJson() override {
        json_t* root = json_object();
        {
            std::lock_guard<std::mutex> lk(infoMutex);
            // a recording nobody saved has no path, and is not kept (10.1)
            json_object_set_new(root, "filePath", json_string(filePath.c_str()));
        }
        json_object_set_new(root, "maxLength", json_integer(maxSeconds));
        json_object_set_new(root, "recInputMode", json_string(recMode == REC_TOGGLE ? "toggle" : "gate"));
        json_object_set_new(root, "normalize", json_boolean(normalize));
        json_object_set_new(root, "fftSizeAnalysis", json_integer(fftSizeAnalysis));
        json_object_set_new(root, "stereoMask", json_string(stereoMaskLinked ? "linked" : "independent"));
        json_object_set_new(root, "pvSize", json_integer(pvSize));
        const char* phases[3] = { "standard", "locked", "random" };
        json_object_set_new(root, "pvPhase", json_string(phases[clamp(pvPhase, 0, 2)]));
        json_object_set_new(root, "stereoPhase", json_string(stereoPhaseLinked ? "linked" : "independent"));
        json_object_set_new(root, "olaSize", json_integer(olaSize));
        const char* jit[3] = { "off", "low", "high" };
        json_object_set_new(root, "olaJitter", json_string(jit[clamp(olaJitter, 0, 2)]));
        json_object_set_new(root, "oneShotEnd", json_string(oneShotHold ? "hold" : "silence"));
        json_object_set_new(root, "olaReverseGrains", json_boolean(olaReverseGrains));
        json_object_set_new(root, "pitchQuantize", json_boolean(pitchQuantize));
        json_object_set_new(root, "freezeLatch", json_boolean(freezeLatch));
        json_object_set_new(root, "reverseLatch", json_boolean(reverseLatch));
        json_object_set_new(root, "renderStems", json_boolean(renderStems));
        json_object_set_new(root, "clockPpqn", json_integer(clockPpqn));
        json_object_set_new(root, "slotSelect", json_string(slotSelect == 1 ? "semitone" : "spread"));
        json_object_set_new(root, "trigInput", json_string(trigGate ? "gate" : "trigger"));
        json_object_set_new(root, "loopBeats", json_integer(loopBeats));
        return root;
    }

    static bool strIs(json_t* j, const char* s) {
        return j && json_is_string(j) && std::string(json_string_value(j)) == s;
    }

    void dataFromJson(json_t* root) override {
        json_t* j;
        if ((j = json_object_get(root, "maxLength"))) {
            int v = (int)json_integer_value(j);
            maxSeconds = (v == 15 || v == 30 || v == 45) ? v : 60;
        }
        recMode = strIs(json_object_get(root, "recInputMode"), "toggle") ? REC_TOGGLE : REC_GATE;
        normalize = (j = json_object_get(root, "normalize")) && json_boolean_value(j);
        if ((j = json_object_get(root, "fftSizeAnalysis"))) {
            int v = (int)json_integer_value(j);
            fftSizeAnalysis = (v == 2048 || v == 8192) ? v : 4096;
        }
        stereoMaskLinked = !strIs(json_object_get(root, "stereoMask"), "independent");
        if ((j = json_object_get(root, "pvSize"))) {
            int v = (int)json_integer_value(j);
            pvSize = (v == 2048 || v == 8192) ? v : 4096;
        }
        j = json_object_get(root, "pvPhase");
        pvPhase = strIs(j, "standard") ? PV_STANDARD : strIs(j, "random") ? PV_RANDOM : PV_LOCKED;
        stereoPhaseLinked = !strIs(json_object_get(root, "stereoPhase"), "independent");
        if ((j = json_object_get(root, "olaSize"))) {
            int v = (int)json_integer_value(j);
            olaSize = (v == 256 || v == 1024) ? v : 512;
        }
        j = json_object_get(root, "olaJitter");
        olaJitter = strIs(j, "off") ? JITTER_OFF : strIs(j, "high") ? JITTER_HIGH : JITTER_LOW;
        oneShotHold = strIs(json_object_get(root, "oneShotEnd"), "hold");
        olaReverseGrains = !(j = json_object_get(root, "olaReverseGrains")) || json_boolean_value(j);
        pitchQuantize = (j = json_object_get(root, "pitchQuantize")) && json_boolean_value(j);
        freezeLatch = (j = json_object_get(root, "freezeLatch")) && json_boolean_value(j);
        reverseLatch = (j = json_object_get(root, "reverseLatch")) && json_boolean_value(j);
        renderStems = (j = json_object_get(root, "renderStems")) && json_boolean_value(j);
        slotSelect = strIs(json_object_get(root, "slotSelect"), "semitone") ? 1 : 0;
        trigGate = strIs(json_object_get(root, "trigInput"), "gate");
        if ((j = json_object_get(root, "clockPpqn"))) {
            int v = (int)json_integer_value(j);
            clockPpqn = (v == 2 || v == 4 || v == 24) ? v : 1;
        }
        if ((j = json_object_get(root, "loopBeats"))) {
            int v = (int)json_integer_value(j);
            loopBeats = (v == 1 || v == 2 || v == 4 || v == 8 || v == 16 || v == 32) ? v : 0;
        }
        // set the analysis key now, so the first process() does not take the
        // loaded knobs for a change and analyse the file twice
        readAnalysisKey(analysisKey);
        j = json_object_get(root, "filePath");
        if (j && json_is_string(j) && json_string_length(j) > 0) requestLoad(json_string_value(j), true);
    }

    // ================================================================ audio

    // Everything a new analysis depends on, to spot a change.
    void readAnalysisKey(float* k) {
        k[0] = params[HLEN_PARAM].getValue();
        k[1] = params[PLEN_PARAM].getValue();
        k[2] = params[BIAS_PARAM].getValue();
        k[3] = (float)fftSizeAnalysis;
        k[4] = stereoMaskLinked ? 1.f : 0.f;
        // the attacks only: a change here redoes the hits, not the separation
        k[5] = params[SENS_PARAM].getValue();
        k[6] = params[HIT_PARAM].getValue();
        k[7] = params[HOLD_PARAM].getValue();
        k[8] = params[QUANT_PARAM].getValue();
        k[9] = params[SLICE_PARAM].getValue();
        k[10] = params[GRID_PARAM].getValue();
        k[11] = 0.f;
    }
    static const int kSeparationKeys = 5;

    static float finite(float v) { return std::isfinite(v) ? v : 0.f; }

    // poly input channel k, a mono cable feeding all three
    static float polyVoltage(Input& in, int k) {
        int n = in.getChannels();
        if (n <= 0) return 0.f;
        return finite(in.getVoltage(n == 1 ? 0 : std::min(k, n - 1)));
    }

    void readControls() {
        float s = params[STRETCH_PARAM].getValue() + finite(inputs[STRETCH_INPUT].getVoltage());
        float S = clamp(std::exp2(s), 1.f / 16.f, 64.f);
        ctl.alpha[COMP_H] = ctl.alpha[COMP_P] = S;

        bool revPatched = inputs[REVERSE_INPUT].isConnected();
        bool frzPatched = inputs[FREEZE_INPUT].isConnected();
        bool pitchPatched = inputs[PITCH_INPUT].isConnected();
        float pitch = params[PITCH_PARAM].getValue() / 12.f;
        for (int k = 0; k < COMP_COUNT; ++k) {
            bool gate = revPatched && polyVoltage(inputs[REVERSE_INPUT], k) >= 1.f;
            ctl.dir[k] = (reverseLatch != gate) ? -1 : 1;
            bool fg = frzPatched && polyVoltage(inputs[FREEZE_INPUT], k) >= 1.f;
            ctl.freeze[k] = freezeLatch || fg;
            float oct = pitch + (pitchPatched ? polyVoltage(inputs[PITCH_INPUT], k) : 0.f);
            if (pitchQuantize) oct = std::round(oct * 12.f) / 12.f;
            ctl.rho[k] = clamp(std::exp2(oct), 0.25f, 4.f);
        }

        ctl.loopStart = clamp(params[LOOP_START_PARAM].getValue() + finite(inputs[LOOP_START_INPUT].getVoltage()) / 10.f, 0.f, 1.f);
        ctl.loopEnd = clamp(params[LOOP_END_PARAM].getValue() + finite(inputs[LOOP_END_INPUT].getVoltage()) / 10.f, 0.f, 1.f);

        ctl.scrub = inputs[POS_INPUT].isConnected();
        if (ctl.scrub) {
            for (int k = 0; k < COMP_COUNT; ++k) {
                ctl.scrubFrac[k] = clamp(polyVoltage(inputs[POS_INPUT], k) / 10.f, 0.f, 1.f);
            }
        }
        ctl.play = clamp((int)std::round(params[PLAY_PARAM].getValue()), 0, 2);
        ctl.oneShotHold = oneShotHold;
        ctl.reverseGrains = olaReverseGrains;
        ctl.pvSize = pvSize;
        ctl.pvPhase = pvPhase;
        ctl.stereoLinked = stereoPhaseLinked;
        ctl.olaSize = olaSize;
        ctl.olaJitter = olaJitter;
        ctl.mode = params[MODE_PARAM].getValue() > 0.5f ? MODE_BEAT : MODE_FREE;
        ctl.tails = clamp((int)std::round(params[TAILS_PARAM].getValue()), 0, 2);

        // TRIG: the button or the jack; its rising edge starts the region,
        // and a one-shot set to Gate plays while it is held
        trigTrigger.process(finite(inputs[TRIG_INPUT].getVoltage()), 0.1f, 1.f);
        bool high = trigTrigger.isHigh() || params[TRIG_PARAM].getValue() > 0.5f;
        ctl.trig = (high && !trigWasHigh) || clickTrig.exchange(false);
        trigWasHigh = high;
        ctl.gate = high;
        ctl.gateMode = trigGate;

        // SLOT: the knob, plus its CV; 0 is the loop, n slot n
        int n = (int)engine.slotCount();
        int idx = slotOf(params[SLOT_PARAM].getValue(), n);
        if (inputs[SLOT_INPUT].isConnected()) {
            float sv = finite(inputs[SLOT_INPUT].getVoltage());
            if (slotSelect == 1) idx = clamp(idx + (int)std::lround(sv * 12.f), 0, n);
            else idx = slotOf(params[SLOT_PARAM].getValue() + sv / 10.f, n);
        }
        ctl.slot = idx - 1;
    }

    void retire(Analysis* old) {
        if (!old) return;
        for (int i = 0; i < 4; ++i) {
            Analysis* expected = nullptr;
            if (retired[i].compare_exchange_strong(expected, old)) return;
        }
        // all four slots full means the worker has stalled; keeping the
        // buffer alive is better than freeing it here
    }

    void stopRecording(bool discard) {
        if (!rec) return;
        if (discard) rec->written = 0;
        // The slot is always empty here: the worker takes a finished buffer
        // within 20 ms, and the next recording needs a round trip through
        // the worker before it can finish. Were it ever full, the old buffer
        // would leak rather than be freed on this thread.
        recDone.store(rec);
        rec = nullptr;
        recording = false;
        isRecording.store(false);
    }

    void handleRecording(float inL, float inR) {
        // what REC asks for: the button toggles; the jack gates or toggles
        if (recButton.process(params[REC_PARAM].getValue() > 0.5f)) recWanted = !recWanted;
        bool rose = recTrigger.process(finite(inputs[REC_INPUT].getVoltage()), 0.1f, 1.f);
        bool high = recTrigger.isHigh();
        if (recMode == REC_TOGGLE) {
            if (rose) recWanted = !recWanted;
        }
        else {
            if (rose) recWanted = true;
            if (!high && recGateHigh) recWanted = false;
        }
        recGateHigh = high;

        if (recWanted && !recording && !recPending) {
            reqRecChannels.store(inputs[IN_R_INPUT].isConnected() ? 2 : 1);
            cancel.store(true);   // REC beats a load or an analysis in progress
            reqRecord.store(true);
            recPending = true;
        }
        if (recPending) {
            RecBuffer* rb = recReady.exchange(nullptr);
            if (rb) {
                recPending = false;
                rec = rb;
                rec->written = 0;
                if (recWanted) {
                    recording = true;
                    isRecording.store(true);
                }
                else {
                    stopRecording(true);   // released before the buffer came
                }
            }
        }
        if (recording) {
            if (!recWanted) {
                stopRecording(false);
            }
            else {
                rec->ch[0][rec->written] = inL;
                if (rec->channels > 1) rec->ch[1][rec->written] = inR;
                rec->written++;
                if (rec->written >= rec->capacity) {
                    stopRecording(false);
                    recWanted = false;   // stops by itself at the maximum
                }
            }
        }
    }

    void process(const ProcessArgs& args) override {
        // a new analysis, if the worker has one
        if (Analysis* a = incoming.exchange(nullptr, std::memory_order_acq_rel)) {
            Analysis* old = active;
            active = a;
            engine.setMaterial(a->mat.length > 0 ? &a->mat : nullptr, ctl);
            retire(old);
        }

        float inL = finite(inputs[IN_L_INPUT].getVoltage());
        float inR = inputs[IN_R_INPUT].isConnected() ? finite(inputs[IN_R_INPUT].getVoltage()) : inL;
        handleRecording(inL, inR);
        if (recording) recSeconds.store(rec->written * args.sampleTime);

        if (clearButton.process(params[CLEAR_PARAM].getValue() > 0.5f)) {
            if (recording || rec) stopRecording(true);
            recWanted = false;
            cancel.store(true);
            reqClear.store(true);
        }
        if (freezeButton.process(params[FREEZE_PARAM].getValue() > 0.5f)) freezeLatch = !freezeLatch;
        if (reverseButton.process(params[REVERSE_PARAM].getValue() > 0.5f)) reverseLatch = !reverseLatch;

        // analysis knobs: a new analysis once they have rested for 500 ms
        if (controlDivider.process()) {
            float key[12];
            readAnalysisKey(key);
            if (std::memcmp(key, analysisKey, sizeof key) != 0) {
                if (std::memcmp(key, analysisKey, sizeof(float) * kSeparationKeys) != 0) sepDirty = true;
                std::memcpy(analysisKey, key, sizeof key);
                debounce = kDebounce;
            }
            else if (debounce > 0.f) {
                debounce -= 256 * args.sampleTime;
                if (debounce <= 0.f && (hasMaterial.load() || workerState.load() == WS_ANALYZING)) {
                    if (sepDirty || workerState.load() == WS_ANALYZING) {
                        cancel.store(true);
                        reqAnalyze.store(true);
                    }
                    else {
                        reqOnsets.store(true);
                    }
                    sepDirty = false;
                }
            }
        }

        readControls();
        if (ctl.trig) clock.resetCount();

        // CLOCK: the loop lasts its beats at the clock's tempo, times the
        // STRETCH knob in powers of two; a loop starts on beat 1, 1 + n...
        bool pulse = false;
        if (inputs[CLOCK_INPUT].isConnected())
            pulse = clock.tick(clockTrigger.process(finite(inputs[CLOCK_INPUT].getVoltage()), 0.1f, 1.f),
                               args.sampleTime);
        float clockA = 0.f;
        double pulsesPerLoop = 0.;
        if (inputs[CLOCK_INPUT].isConnected() && clock.active() && engine.mat) {
            double loopSec = engine.tr.loopLength() * args.sampleTime;
            double bpm = active ? active->hits.bpm : 0.;
            int beats = loopBeats > 0 ? loopBeats : loopBeatsAt(bpm, loopSec);
            float st = params[STRETCH_PARAM].getValue() + finite(inputs[STRETCH_INPUT].getVoltage());
            double mult = std::exp2(std::round(st));
            clockA = clamp((float)clockAlpha(beats, clock.period() * clockPpqn, loopSec, mult), 1.f / 16.f, 64.f);
            ctl.alpha[COMP_H] = ctl.alpha[COMP_P] = clockA;
            pulsesPerLoop = beats * clockPpqn * mult;
        }
        clockAlphaNow.store(clockA);

        Out o = engine.process(ctl);
        if (pulse && pulsesPerLoop >= 1. && std::fabs(pulsesPerLoop - std::round(pulsesPerLoop)) < 1e-6) {
            long ppl = (long)std::round(pulsesPerLoop);
            // only a loop follows the clock's bar; a one-shot or a ping-pong
            // keeps its own time
            if ((clock.pulses - 1) % ppl == 0 && ctl.play == PLAY_LOOP)
                engine.resync(0.005 * args.sampleRate, ctl);
        }
        if (o.hit) hitPulse.trigger(kEocPulse);
        playingNow = o.playing;
        outputs[HIT_OUTPUT].setVoltage(hitPulse.process(args.sampleTime) ? 10.f : 0.f);

        float lv[COMP_COUNT];
        lv[COMP_H] = clamp(params[LEVEL_H_PARAM].getValue() + finite(inputs[LEVEL_H_INPUT].getVoltage()) / 10.f, 0.f, 2.f);
        lv[COMP_P] = clamp(params[LEVEL_P_PARAM].getValue() + finite(inputs[LEVEL_P_INPUT].getVoltage()) / 10.f, 0.f, 2.f);

        float mix[2] = { 0.f, 0.f };
        for (int k = 0; k < COMP_COUNT; ++k) {
            for (int c = 0; c < 2; ++c) {
                float v = finite(o.comp[k][c]);
                outputs[H_L_OUTPUT + 2 * k + c].setVoltage(clamp(v, -12.f, 12.f));
                mix[c] += lv[k] * v;
            }
        }
        outputs[MIX_L_OUTPUT].setVoltage(clamp(mix[0], -12.f, 12.f));
        outputs[MIX_R_OUTPUT].setVoltage(clamp(mix[1], -12.f, 12.f));

        bool playing = engine.mat != nullptr;
        outputs[POS_OUTPUT].setChannels(COMP_COUNT);
        outputs[EOC_OUTPUT].setChannels(COMP_COUNT);
        for (int k = 0; k < COMP_COUNT; ++k) {
            if (o.eoc[k]) eocPulse[k].trigger(kEocPulse);
            outputs[POS_OUTPUT].setVoltage(playing ? 10.f * o.posFrac[k] : 0.f, k);
            outputs[EOC_OUTPUT].setVoltage(eocPulse[k].process(args.sampleTime) ? 10.f : 0.f, k);
        }

        if (lightDivider.process()) {
            long len = engine.tr.length;
            for (int k = 0; k < COMP_COUNT; ++k) {
                headFrac[k].store(len > 0 ? (float)(engine.tr.pos[k] / len) : 0.f);
                headDir[k].store(engine.tr.dir[k]);
            }
            loopA.store(len > 0 ? (float)engine.regS / len : 0.f);
            loopB.store(len > 0 ? (float)engine.regE / len : 1.f);
            slotIndex.store((int)engine.slotNow + 1);
            slotTotal.store((int)engine.slotCount());
            // REC lit while recording, blinking while the buffer is on its way
            float recLight = recording ? 1.f : (recPending ? 0.4f : 0.f);
            lights[REC_LIGHT].setBrightness(recLight);
            lights[FREEZE_LIGHT].setBrightness(freezeLatch ? 1.f : 0.f);
            lights[REVERSE_LIGHT].setBrightness(reverseLatch ? 1.f : 0.f);
            lights[TRIG_LIGHT].setBrightness(playingNow && engine.mat ? 1.f : 0.f);
        }
    }

    // Controls at the knob values, for an offline render (no CV).
    Controls knobControls(float* level) {
        Controls c;
        float S = clamp(std::exp2(params[STRETCH_PARAM].getValue()), 1.f / 16.f, 64.f);
        float ca = clockAlphaNow.load();   // a clock's stretch at the moment of asking
        c.alpha[COMP_H] = c.alpha[COMP_P] = ca > 0.f ? ca : S;
        c.mode = params[MODE_PARAM].getValue() > 0.5f ? MODE_BEAT : MODE_FREE;
        c.tails = clamp((int)std::round(params[TAILS_PARAM].getValue()), 0, 2);
        float oct = params[PITCH_PARAM].getValue() / 12.f;
        if (pitchQuantize) oct = std::round(oct * 12.f) / 12.f;
        for (int k = 0; k < COMP_COUNT; ++k) {
            c.dir[k] = reverseLatch ? -1 : 1;
            c.rho[k] = clamp(std::exp2(oct), 0.25f, 4.f);
        }
        c.loopStart = params[LOOP_START_PARAM].getValue();
        c.loopEnd = params[LOOP_END_PARAM].getValue();
        c.play = clamp((int)std::round(params[PLAY_PARAM].getValue()), 0, 2);
        c.slot = slotOf(params[SLOT_PARAM].getValue(), slotTotal.load()) - 1;
        c.oneShotHold = oneShotHold;
        c.reverseGrains = olaReverseGrains;
        c.pvSize = pvSize;
        c.pvPhase = pvPhase;
        c.stereoLinked = stereoPhaseLinked;
        c.olaSize = olaSize;
        c.olaJitter = olaJitter;
        level[COMP_H] = params[LEVEL_H_PARAM].getValue();
        level[COMP_P] = params[LEVEL_P_PARAM].getValue();
        return c;
    }
};

// ==================================================================== display

struct MedullaDisplay : TransparentWidget {
    Medulla* module = nullptr;
    Overview ov;
    int seen = -1;

    void drawLayer(const DrawArgs& args, int layer) override {
        if (layer != 1) {
            TransparentWidget::drawLayer(args, layer);
            return;
        }
        NVGcontext* vg = args.vg;
        const float W = box.size.x, H = box.size.y;
        const float textH = 9.f;
        const float waveTop = 2.f, waveH = H - textH - 4.f;
        const NVGcolor yellow = nvgRGB(0xff, 0xd5, 0x00);
        const NVGcolor colH = nvgRGB(0xff, 0xd5, 0x00);
        const NVGcolor colP = nvgRGB(0x4f, 0xc3, 0xf7);
        const NVGcolor colWarn = nvgRGB(0xe0, 0x70, 0x50);
        const NVGcolor grey = nvgRGB(0x80, 0x80, 0x80);

        std::shared_ptr<window::Font> font = APP->window->loadFont(asset::system("res/fonts/ShareTechMono-Regular.ttf"));

        std::string status, name, flags;
        if (!module) {
            status = "medulla";
        }
        else {
            {
                std::lock_guard<std::mutex> lk(module->infoMutex);
                if (module->overviewVersion != seen) {
                    ov = module->overview;
                    seen = module->overviewVersion;
                }
                name = system::getFilename(module->filePath);
                if (module->unsaved) flags += " UNSAVED";
                if (system::getTime() < module->truncatedUntil) flags += " TRUNCATED";
                if (module->fileMissing) flags += " FILE MISSING";
                if (module->tooShort) flags += " TOO SHORT";
                if (module->loadFailed) flags += " LOAD FAILED";
            }
            int ws = module->workerState.load();
            if (module->isRecording.load())
                status = string::f("REC %.1f s", module->recSeconds.load());
            else if (ws == WS_LOADING)
                status = "LOADING";
            else if (ws == WS_ANALYZING)
                status = string::f("ANALYZING %d%%", (int)(100.f * module->progress.load()));
            else if (module->hasMaterial.load())
                status = "READY";
            else
                status = "EMPTY";
            if (module->params[Medulla::MODE_PARAM].getValue() > 0.5f) status += "  BEAT";
            int si = module->slotIndex.load();
            if (si > 0 && module->hasMaterial.load())
                status += string::f("  SLOT %d/%d", si, module->slotTotal.load());
            if (ov.bpm > 0. && module->hasMaterial.load())
                status += string::f("  %.1f bpm, %d beats", ov.bpm, ov.beats);
        }

        // the buffer: original extent in grey, H and P peaks over it
        bool wave = module && ov.columns > 0 && module->hasMaterial.load();
        float mid = waveTop + waveH * 0.5f, half = waveH * 0.5f;
        if (wave) {
            float scale = 0.f;
            for (int x = 0; x < ov.columns; ++x) scale = std::max(scale, std::max(-ov.lo[x], ov.hi[x]));
            scale = scale > 1e-6f ? half / scale : 0.f;
            float colW = W / ov.columns;

            // the region: the loop, or the slot chosen, brighter
            float la = module->loopA.load() * W, lb = module->loopB.load() * W;
            bool slot = module->slotIndex.load() > 0;
            nvgBeginPath(vg);
            nvgRect(vg, la, waveTop, std::max(1.f, lb - la), waveH);
            nvgFillColor(vg, nvgRGBA(0xff, 0xd5, 0x00, slot ? 0x30 : 0x18));
            nvgFill(vg);

            nvgBeginPath(vg);
            for (int x = 0; x < ov.columns; ++x)
                nvgRect(vg, x * colW, mid - ov.hi[x] * scale, colW, std::max(0.5f, (ov.hi[x] - ov.lo[x]) * scale));
            nvgFillColor(vg, nvgRGBA(0x80, 0x80, 0x80, 0x90));
            nvgFill(vg);
            // H above the line, P below, as envelopes
            const NVGcolor cols[2] = { colH, colP };
            const std::vector<float>* env[2] = { &ov.h, &ov.p };
            for (int j = 0; j < 2; ++j) {
                nvgBeginPath(vg);
                for (int x = 0; x < ov.columns; ++x) {
                    float y = mid + (j == 0 ? -1.f : 1.f) * (*env[j])[x] * scale;
                    if (x == 0) nvgMoveTo(vg, 0.f, y);
                    else nvgLineTo(vg, (x + 0.5f) * colW, y);
                }
                nvgStrokeColor(vg, cols[j]);
                nvgStrokeWidth(vg, 0.8f);
                nvgStroke(vg);
            }
            // the attacks: a tick each along the bottom, bright in BEAT
            bool beatMode = module->params[Medulla::MODE_PARAM].getValue() > 0.5f;
            nvgBeginPath(vg);
            for (float hf : ov.hits) {
                float x = hf * W;
                nvgMoveTo(vg, x, waveTop + waveH);
                nvgLineTo(vg, x, waveTop + waveH - 4.f);
            }
            nvgStrokeColor(vg, beatMode ? nvgRGB(0xf9, 0xf9, 0xf9) : nvgRGBA(0xf9, 0xf9, 0xf9, 0x50));
            nvgStrokeWidth(vg, 0.6f);
            nvgStroke(vg);
            // the heads, each with an arrow for its direction (one in BEAT,
            // where both parts share a cursor)
            const NVGcolor heads[COMP_COUNT] = { colH, colP };
            for (int k = 0; k < (beatMode ? 1 : COMP_COUNT); ++k) {
                float x = module->headFrac[k].load() * W;
                int d = module->headDir[k].load();
                nvgBeginPath(vg);
                nvgMoveTo(vg, x, waveTop);
                nvgLineTo(vg, x, waveTop + waveH);
                nvgStrokeColor(vg, heads[k]);
                nvgStrokeWidth(vg, 1.f);
                nvgStroke(vg);
                float ay = waveTop + 3.f + 4.f * k;
                nvgBeginPath(vg);
                nvgMoveTo(vg, x + d * 4.f, ay);
                nvgLineTo(vg, x, ay - 2.f);
                nvgLineTo(vg, x, ay + 2.f);
                nvgClosePath(vg);
                nvgFillColor(vg, heads[k]);
                nvgFill(vg);
            }
        }
        else {
            nvgBeginPath(vg);
            nvgMoveTo(vg, 0.f, mid);
            nvgLineTo(vg, W, mid);
            nvgStrokeColor(vg, nvgRGBA(0x80, 0x80, 0x80, 0x60));
            nvgStrokeWidth(vg, 0.5f);
            nvgStroke(vg);
        }

        // status line
        if (font) {
            nvgFontFaceId(vg, font->handle);
            nvgFontSize(vg, 9.f);
            float y = H - 2.f;
            nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_BASELINE);
            nvgFillColor(vg, yellow);
            float x = nvgText(vg, 2.f, y, status.c_str(), NULL);
            if (!flags.empty()) {
                nvgFillColor(vg, colWarn);
                nvgText(vg, x, y, flags.c_str(), NULL);
            }
            nvgTextAlign(vg, NVG_ALIGN_RIGHT | NVG_ALIGN_BASELINE);
            nvgFillColor(vg, grey);
            nvgText(vg, W - 2.f, y, name.c_str(), NULL);
        }
        TransparentWidget::drawLayer(args, layer);
    }

    // A click picks the slot under it as the region; it turns the SLOT
    // knob, so it can be undone like any knob. A click on the slot already
    // picked starts it again, as TRIG does; the knob full left is the loop.
    void onButton(const ButtonEvent& e) override {
        if (!module || e.action != GLFW_PRESS || e.button != GLFW_MOUSE_BUTTON_LEFT) return;
        if (!module->hasMaterial.load() || ov.starts.empty() || box.size.x <= 0.f) return;
        float x = clamp(e.pos.x / box.size.x, 0.f, 1.f);
        int n = (int)ov.starts.size();
        int k = (int)(std::upper_bound(ov.starts.begin(), ov.starts.end(), x) - ov.starts.begin());
        k = clamp(k, 1, n);   // slot k, counted from 1
        ParamQuantity* pq = module->paramQuantities[Medulla::SLOT_PARAM];
        float old = pq->getValue();
        if (module->slotIndex.load() == k) {
            module->clickTrig.store(true);
            e.consume(this);
            return;
        }
        float v = Medulla::slotValue(k, n);
        pq->setValue(v);
        history::ParamChange* h = new history::ParamChange;
        h->name = "pick slot";
        h->moduleId = module->id;
        h->paramId = Medulla::SLOT_PARAM;
        h->oldValue = old;
        h->newValue = v;
        APP->history->push(h);
        e.consume(this);
    }

    void draw(const DrawArgs& args) override {
        nvgBeginPath(args.vg);
        nvgRoundedRect(args.vg, 0.f, 0.f, box.size.x, box.size.y, 2.f);
        nvgFillColor(args.vg, nvgRGB(0x11, 0x11, 0x11));
        nvgFill(args.vg);
        nvgStrokeColor(args.vg, nvgRGB(0x55, 0x55, 0x55));
        nvgStrokeWidth(args.vg, 0.8f);
        nvgStroke(args.vg);
    }
};

// ==================================================================== widget

// A parameter as a slider in the context menu.
struct MedullaSlider : ui::Slider {
    explicit MedullaSlider(Quantity* q) {
        quantity = q;
        box.size.x = 220.f;
    }
};

struct MedullaWidget : ModuleWidget {
    MedullaWidget(Medulla* module) {
        setModule(module);
        setPanel(createPanel(asset::plugin(pluginInstance, "res/medulla.svg")));

        MedullaDisplay* display = new MedullaDisplay();
        display->module = module;
        display->box.pos = mm2px(Vec(6.f, 10.f));
        display->box.size = mm2px(Vec(140.4f, 28.f));
        addChild(display);

        // @layout:begin medulla 152.40 128.5
// @elem SCREW_TL ScrewSilver 3.5 screw "" 0.0
// @elem SCREW_TR ScrewSilver 3.5 screw "" 0.0
// @elem SCREW_BL ScrewSilver 3.5 screw "" 0.0
// @elem SCREW_BR ScrewSilver 3.5 screw "" 0.0
// @elem REC_PARAM VCVLightBezel 3.6 param "" 0.0 light=REC_LIGHT
// @elem LABEL_REC label 0.0 label "rec" 0.0 8.70 57.00
// @elem REC_INPUT PJ301MPort 4.01 input "" 0.0
// @elem LABEL_REC_IN label 0.0 label "rec" 0.0 22.20 57.50
// @elem CLEAR_PARAM TL1105 2.6 param "" 0.0
// @elem LABEL_CLEAR label 0.0 label "clear" 0.0 35.70 57.00
// @elem MODE_PARAM CKSS 2.3 param "" 0.0
// @elem LABEL_BEAT label 0.0 label "beat" 0.0 49.20 44.50
// @elem LABEL_FREE label 0.0 label "free" 0.0 49.20 57.50
// @elem TAILS_PARAM CKSSThreePos 2.3 param "" 0.0
// @elem LABEL_TAILS_H label 0.0 label "h" 0.0 63.93 46.20 size=2
// @elem LABEL_TAILS_HP label 0.0 label "h+p" 0.0 65.83 50.40 size=2
// @elem LABEL_TAILS_P label 0.0 label "p" 0.0 63.93 54.60 size=2
// @elem LABEL_TAILS label 0.0 label "tails" 0.0 62.70 58.50 size=2
// @elem SENS_PARAM Trimpot 3.03 param "" 0.0
// @elem LABEL_SENS label 0.0 label "sens" 0.0 76.20 56.10 size=2
// @elem HOLD_PARAM Trimpot 3.03 param "" 0.0
// @elem LABEL_HOLD label 0.0 label "hold" 0.0 89.70 56.10 size=2
// @elem HIT_PARAM Trimpot 3.03 param "" 0.0
// @elem LABEL_HIT label 0.0 label "hit" 0.0 103.20 56.10 size=2
// @elem QUANT_PARAM Trimpot 3.03 param "" 0.0
// @elem LABEL_QUANT label 0.0 label "quant" 0.0 116.70 56.10 size=2
// @elem GRID_PARAM Trimpot 3.03 param "" 0.0
// @elem LABEL_GRID label 0.0 label "div" 0.0 130.20 56.10 size=2
// @elem SLICE_PARAM CKSS 2.3 param "" 0.0
// @elem LABEL_SLICE_GRID label 0.0 label "grid" 0.0 143.70 44.50 size=2
// @elem LABEL_ONSET label 0.0 label "onset" 0.0 143.70 57.50 size=2
// @elem STRETCH_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem LABEL_STRETCH label 0.0 label "stretch" 0.0 8.70 78.50 size=2
// @elem LOOP_START_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem LABEL_START label 0.0 label "start" 0.0 22.20 78.50 size=2
// @elem LOOP_END_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem LABEL_END label 0.0 label "end" 0.0 35.70 78.50
// @elem FREEZE_PARAM VCVLightBezel 3.6 param "" 0.0 light=FREEZE_LIGHT
// @elem LABEL_FREEZE label 0.0 label "freeze" 0.0 49.20 77.00
// @elem REVERSE_PARAM VCVLightBezel 3.6 param "" 0.0 light=REVERSE_LIGHT
// @elem LABEL_REVERSE label 0.0 label "rev" 0.0 62.70 77.00
// @elem PITCH_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem LABEL_PITCH label 0.0 label "pitch" 0.0 76.20 78.50
// @elem SLOT_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem LABEL_SLOT label 0.0 label "slot" 0.0 89.70 78.50
// @elem TRIG_PARAM VCVLightBezel 3.6 param "" 0.0 light=TRIG_LIGHT
// @elem LABEL_TRIG label 0.0 label "trig" 0.0 103.20 77.00
// @elem PLAY_PARAM CKSSThreePos 2.3 param "" 0.0
// @elem LABEL_PLAY_PONG label 0.0 label "pong" 0.0 120.79 66.20 size=2
// @elem LABEL_PLAY_ONCE label 0.0 label "once" 0.0 120.79 70.40 size=2
// @elem LABEL_PLAY_LOOP label 0.0 label "loop" 0.0 120.79 74.60 size=2
// @elem LABEL_PLAY label 0.0 label "play" 0.0 116.70 78.50 size=2
// @elem LEVEL_H_PARAM Trimpot 3.03 param "" 0.0
// @elem LEVEL_H_INPUT PJ301MPort 4.01 input "" 0.0
// @elem LABEL_LEVEL_H label 0.0 label "hrmn" 0.0 136.95 77.50
// @elem STRETCH_INPUT PJ301MPort 4.01 input "" 0.0
// @elem LOOP_START_INPUT PJ301MPort 4.01 input "" 0.0
// @elem LOOP_END_INPUT PJ301MPort 4.01 input "" 0.0
// @elem FREEZE_INPUT PJ301MPort 4.01 input "" 0.0
// @elem REVERSE_INPUT PJ301MPort 4.01 input "" 0.0
// @elem PITCH_INPUT PJ301MPort 4.01 input "" 0.0
// @elem SLOT_INPUT PJ301MPort 4.01 input "" 0.0
// @elem TRIG_INPUT PJ301MPort 4.01 input "" 0.0
// @elem POS_INPUT PJ301MPort 4.01 input "" 0.0
// @elem LABEL_POS_IN label 0.0 label "pos" 0.0 116.70 94.50
// @elem LEVEL_P_PARAM Trimpot 3.03 param "" 0.0
// @elem LEVEL_P_INPUT PJ301MPort 4.01 input "" 0.0
// @elem LABEL_LEVEL_P label 0.0 label "perc" 0.0 136.95 94.50
// @elem IN_L_INPUT PJ301MPort 4.01 input "" 0.0
// @elem LABEL_IN_L label 0.0 label "in L" 0.0 9.92 116.50 size=2
// @elem IN_R_INPUT PJ301MPort 4.01 input "" 0.0
// @elem LABEL_IN_R label 0.0 label "in R" 0.0 20.42 116.50 size=2
// @elem CLOCK_INPUT PJ301MPort 4.01 input "" 0.0
// @elem LABEL_CLOCK label 0.0 label "clock" 0.0 30.92 116.50 size=2
// @elem POS_OUTPUT PJ301MPort 4.01 output "" 0.0
// @elem LABEL_POS_OUT_B label 0.0 label "pos" 0.0 42.67 117.00
// @elem EOC_OUTPUT PJ301MPort 4.01 output "" 0.0
// @elem LABEL_EOC_OUT_B label 0.0 label "eoc" 0.0 53.17 117.00
// @elem HIT_OUTPUT PJ301MPort 4.01 output "" 0.0
// @elem LABEL_HIT_OUT_B label 0.0 label "hit" 0.0 63.67 117.00
// @elem BOX_CV_OUT panel_box 7.0 box "" 0.0 53.17 111.00 box=31.5x14
// @elem H_L_OUTPUT PJ301MPort 4.01 output "" 0.0
// @elem H_R_OUTPUT PJ301MPort 4.01 output "" 0.0
// @elem BOX_H_OUT panel_box 7.0 box "" 0.0 82.65 111.00 box=24.25x14
// @elem LABEL_H_OUT label 0.0 label "hrmn" 0.0 73.32 111.00 size=2 upright
// @elem LABEL_HL label 0.0 label "L" 0.0 79.02 117.00
// @elem LABEL_HR label 0.0 label "R" 0.0 89.52 117.00
// @elem P_L_OUTPUT PJ301MPort 4.01 output "" 0.0
// @elem P_R_OUTPUT PJ301MPort 4.01 output "" 0.0
// @elem BOX_P_OUT panel_box 7.0 box "" 0.0 108.50 111.00 box=24.25x14
// @elem LABEL_P_OUT label 0.0 label "perc" 0.0 99.17 111.00 size=2 upright
// @elem LABEL_PL label 0.0 label "L" 0.0 104.87 117.00
// @elem LABEL_PR label 0.0 label "R" 0.0 115.37 117.00
// @elem MIX_L_OUTPUT PJ301MPort 4.01 output "" 0.0
// @elem MIX_R_OUTPUT PJ301MPort 4.01 output "" 0.0
// @elem BOX_MIX_OUT panel_box 7.0 box "" 0.0 134.35 111.00 box=24.25x14
// @elem LABEL_MIX_OUT label 0.0 label "mix" 0.0 125.02 111.00 size=2 upright
// @elem LABEL_MIXL label 0.0 label "L" 0.0 130.72 117.00
// @elem LABEL_MIXR label 0.0 label "R" 0.0 141.22 117.00
// @elem LOGO forsitan_logo 0.0 logo "" 0.0 76.20 122.50

        addChild(createWidget<ScrewSilver>(mm2px(Vec(2.54f, 0.00f)))); // SCREW_TL
        addChild(createWidget<ScrewSilver>(mm2px(Vec(144.78f, 0.00f)))); // SCREW_TR
        addChild(createWidget<ScrewSilver>(mm2px(Vec(2.54f, 123.42f)))); // SCREW_BL
        addChild(createWidget<ScrewSilver>(mm2px(Vec(144.78f, 123.42f)))); // SCREW_BR
        addParam(createLightParamCentered<VCVLightBezel<RedLight>>(mm2px(Vec(8.70f, 50.00f)), module, Medulla::REC_PARAM, Medulla::REC_LIGHT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(22.20f, 50.00f)), module, Medulla::REC_INPUT));
        addParam(createParamCentered<TL1105>(mm2px(Vec(35.70f, 50.00f)), module, Medulla::CLEAR_PARAM));
        addParam(createParamCentered<CKSS>(mm2px(Vec(49.20f, 50.00f)), module, Medulla::MODE_PARAM));
        addParam(createParamCentered<CKSSThreePos>(mm2px(Vec(59.70f, 50.00f)), module, Medulla::TAILS_PARAM));
        addParam(createParamCentered<Trimpot>(mm2px(Vec(76.20f, 50.00f)), module, Medulla::SENS_PARAM));
        addParam(createParamCentered<Trimpot>(mm2px(Vec(89.70f, 50.00f)), module, Medulla::HOLD_PARAM));
        addParam(createParamCentered<Trimpot>(mm2px(Vec(103.20f, 50.00f)), module, Medulla::HIT_PARAM));
        addParam(createParamCentered<Trimpot>(mm2px(Vec(116.70f, 50.00f)), module, Medulla::QUANT_PARAM));
        addParam(createParamCentered<Trimpot>(mm2px(Vec(130.20f, 50.00f)), module, Medulla::GRID_PARAM));
        addParam(createParamCentered<CKSS>(mm2px(Vec(143.70f, 50.00f)), module, Medulla::SLICE_PARAM));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(8.70f, 70.00f)), module, Medulla::STRETCH_PARAM));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(22.20f, 70.00f)), module, Medulla::LOOP_START_PARAM));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(35.70f, 70.00f)), module, Medulla::LOOP_END_PARAM));
        addParam(createLightParamCentered<VCVLightBezel<YellowLight>>(mm2px(Vec(49.20f, 70.00f)), module, Medulla::FREEZE_PARAM, Medulla::FREEZE_LIGHT));
        addParam(createLightParamCentered<VCVLightBezel<YellowLight>>(mm2px(Vec(62.70f, 70.00f)), module, Medulla::REVERSE_PARAM, Medulla::REVERSE_LIGHT));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(76.20f, 70.00f)), module, Medulla::PITCH_PARAM));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(89.70f, 70.00f)), module, Medulla::SLOT_PARAM));
        addParam(createLightParamCentered<VCVLightBezel<GreenLight>>(mm2px(Vec(103.20f, 70.00f)), module, Medulla::TRIG_PARAM, Medulla::TRIG_LIGHT));
        addParam(createParamCentered<CKSSThreePos>(mm2px(Vec(113.70f, 70.00f)), module, Medulla::PLAY_PARAM));
        addParam(createParamCentered<Trimpot>(mm2px(Vec(132.20f, 70.00f)), module, Medulla::LEVEL_H_PARAM));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(141.70f, 70.00f)), module, Medulla::LEVEL_H_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(8.70f, 87.00f)), module, Medulla::STRETCH_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(22.20f, 87.00f)), module, Medulla::LOOP_START_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(35.70f, 87.00f)), module, Medulla::LOOP_END_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(49.20f, 87.00f)), module, Medulla::FREEZE_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(62.70f, 87.00f)), module, Medulla::REVERSE_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(76.20f, 87.00f)), module, Medulla::PITCH_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(89.70f, 87.00f)), module, Medulla::SLOT_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(103.20f, 87.00f)), module, Medulla::TRIG_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(116.70f, 87.00f)), module, Medulla::POS_INPUT));
        addParam(createParamCentered<Trimpot>(mm2px(Vec(132.20f, 87.00f)), module, Medulla::LEVEL_P_PARAM));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(141.70f, 87.00f)), module, Medulla::LEVEL_P_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(9.92f, 109.00f)), module, Medulla::IN_L_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(20.42f, 109.00f)), module, Medulla::IN_R_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(30.92f, 109.00f)), module, Medulla::CLOCK_INPUT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(42.67f, 109.00f)), module, Medulla::POS_OUTPUT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(53.17f, 109.00f)), module, Medulla::EOC_OUTPUT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(63.67f, 109.00f)), module, Medulla::HIT_OUTPUT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(79.02f, 109.00f)), module, Medulla::H_L_OUTPUT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(89.52f, 109.00f)), module, Medulla::H_R_OUTPUT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(104.87f, 109.00f)), module, Medulla::P_L_OUTPUT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(115.37f, 109.00f)), module, Medulla::P_R_OUTPUT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(130.72f, 109.00f)), module, Medulla::MIX_L_OUTPUT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(141.22f, 109.00f)), module, Medulla::MIX_R_OUTPUT));
        // @layout:end
    }

    void onPathDrop(const PathDropEvent& e) override {
        Medulla* m = dynamic_cast<Medulla*>(module);
        if (!m || e.paths.empty()) return;
        m->requestLoad(e.paths[0]);
    }

    static std::string chooseFile(osdialog_file_action action, const std::string& dir, const char* name,
                                  const char* filters) {
        osdialog_filters* f = osdialog_filters_parse(filters);
        char* p = osdialog_file(action, dir.empty() ? NULL : dir.c_str(), name, f);
        osdialog_filters_free(f);
        if (!p) return "";
        std::string s(p);
        std::free(p);
        return s;
    }

    void appendContextMenu(Menu* menu) override {
        Medulla* m = dynamic_cast<Medulla*>(module);
        if (!m) return;
        std::string dir, base;
        {
            std::lock_guard<std::mutex> lk(m->infoMutex);
            dir = system::getDirectory(m->filePath);
            base = system::getStem(m->filePath);
        }
        if (base.empty()) base = "medulla";

        menu->addChild(new MenuSeparator);
        menu->addChild(createMenuItem("Load audio...", "", [=]() {
            std::string p = chooseFile(OSDIALOG_OPEN, dir, NULL, "Audio:wav,flac,mp3");
            if (!p.empty()) m->requestLoad(p);
        }));
        menu->addChild(createMenuItem("Save buffer as...", "", [=]() {
            std::string p = chooseFile(OSDIALOG_SAVE, dir, (base + ".wav").c_str(), "WAV:wav");
            if (p.empty()) return;
            if (system::getExtension(p).empty()) p += ".wav";
            Job j;
            j.kind = Job::SAVE;
            j.path = p;
            m->pushJob(j);
        }));
        menu->addChild(createMenuItem("Export stems...", "", [=]() {
            std::string p = chooseFile(OSDIALOG_SAVE, dir, (base + ".wav").c_str(), "WAV:wav");
            if (p.empty()) return;
            Job j;
            j.kind = Job::EXPORT_STEMS;
            j.path = p;
            m->pushJob(j);
        }));
        menu->addChild(createMenuItem("Export stretched render...", "", [=]() {
            std::string p = chooseFile(OSDIALOG_SAVE, dir, (base + ".wav").c_str(), "WAV:wav");
            if (p.empty()) return;
            Job j;
            j.kind = Job::EXPORT_RENDER;
            j.path = p;
            j.ctl = m->knobControls(j.level);
            j.stems = m->renderStems;
            m->pushJob(j);
        }));
        menu->addChild(createBoolPtrMenuItem("Include stretched stems", "", &m->renderStems));
        menu->addChild(createMenuItem("Clear buffer", "", [=]() { m->requestClearFromUi(); }));

        menu->addChild(new MenuSeparator);
        menu->addChild(createIndexSubmenuItem("Max length", {"15 s", "30 s", "45 s", "60 s"},
            [=]() { return m->maxSeconds / 15 - 1; },
            [=](int i) { m->maxSeconds = 15 * (i + 1); }));
        menu->addChild(createIndexSubmenuItem("REC input", {"Gate", "Toggle"},
            [=]() { return m->recMode; },
            [=](int i) { m->recMode = i; }));
        menu->addChild(createIndexSubmenuItem("Normalize", {"Off", "On"},
            [=]() { return m->normalize ? 1 : 0; },
            [=](int i) { m->normalize = i == 1; }));

        menu->addChild(new MenuSeparator);
        menu->addChild(createSubmenuItem("Analysis", "", [=](Menu* sub) {
            // the separation's knobs: each move analyses the buffer again
            for (int id : { Medulla::HLEN_PARAM, Medulla::PLEN_PARAM, Medulla::BIAS_PARAM })
                sub->addChild(new MedullaSlider(m->paramQuantities[id]));
            sub->addChild(createIndexSubmenuItem("FFT size", {"2048", "4096", "8192"},
                [=]() { return m->fftSizeAnalysis == 2048 ? 0 : m->fftSizeAnalysis == 8192 ? 2 : 1; },
                [=](int i) { m->fftSizeAnalysis = 2048 << i; }));
            sub->addChild(createIndexSubmenuItem("Stereo mask", {"Linked (mid)", "Independent"},
                [=]() { return m->stereoMaskLinked ? 0 : 1; },
                [=](int i) { m->stereoMaskLinked = i == 0; }));
        }));
        menu->addChild(createSubmenuItem("Stretch engine", "", [=](Menu* sub) {
            sub->addChild(createIndexSubmenuItem("PV window", {"2048", "4096", "8192"},
                [=]() { return m->pvSize == 2048 ? 0 : m->pvSize == 8192 ? 2 : 1; },
                [=](int i) { m->pvSize = 2048 << i; }));
            sub->addChild(createIndexSubmenuItem("PV phase", {"Standard", "Phase locked", "Random"},
                [=]() { return m->pvPhase; },
                [=](int i) { m->pvPhase = i; }));
            sub->addChild(createIndexSubmenuItem("Stereo phase", {"Linked", "Independent"},
                [=]() { return m->stereoPhaseLinked ? 0 : 1; },
                [=](int i) { m->stereoPhaseLinked = i == 0; }));
            sub->addChild(createIndexSubmenuItem("OLA window", {"256", "512", "1024"},
                [=]() { return m->olaSize == 256 ? 0 : m->olaSize == 1024 ? 2 : 1; },
                [=](int i) { m->olaSize = 256 << i; }));
            sub->addChild(createIndexSubmenuItem("OLA jitter", {"Off", "Low", "High"},
                [=]() { return m->olaJitter; },
                [=](int i) { m->olaJitter = i; }));
            sub->addChild(createIndexSubmenuItem("OLA reverse grains", {"On", "Off"},
                [=]() { return m->olaReverseGrains ? 0 : 1; },
                [=](int i) { m->olaReverseGrains = i == 0; }));
            sub->addChild(createIndexSubmenuItem("Pitch quantize", {"Off", "Semitones"},
                [=]() { return m->pitchQuantize ? 1 : 0; },
                [=](int i) { m->pitchQuantize = i == 1; }));
        }));
        menu->addChild(createSubmenuItem("Playback", "", [=](Menu* sub) {
            sub->addChild(createIndexSubmenuItem("One-shot end", {"Silence", "Hold"},
                [=]() { return m->oneShotHold ? 1 : 0; },
                [=](int i) { m->oneShotHold = i == 1; }));
            sub->addChild(createIndexSubmenuItem("TRIG input behaviour", {"Trigger", "Gate (one-shot plays while held)"},
                [=]() { return m->trigGate ? 1 : 0; },
                [=](int i) { m->trigGate = i == 1; }));
            sub->addChild(createIndexSubmenuItem("SLOT input", {"0..10 V across the slots", "1/12 V per slot"},
                [=]() { return m->slotSelect; },
                [=](int i) { m->slotSelect = i; }));
        }));
        menu->addChild(createSubmenuItem("Clock", "", [=](Menu* sub) {
            static const int ppqn[4] = { 1, 2, 4, 24 };
            sub->addChild(createIndexSubmenuItem("Pulses per beat", {"1", "2", "4", "24"},
                [=]() { for (int i = 0; i < 4; ++i) if (m->clockPpqn == ppqn[i]) return i; return 0; },
                [=](int i) { m->clockPpqn = ppqn[i]; }));
            sub->addChild(createIndexSubmenuItem("Loop beats", {"Auto (from the tempo found)", "1", "2", "4", "8", "16", "32"},
                [=]() { return m->loopBeats <= 0 ? 0 : 1 + (int)std::lround(std::log2((double)m->loopBeats)); },
                [=](int i) { m->loopBeats = i == 0 ? 0 : 1 << (i - 1); }));
        }));
    }
};

Model* modelMedulla = createModel<Medulla, MedullaWidget>("medulla");
