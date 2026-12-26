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
// Rack, and test/medulla_probe measures it. The Rack side is split too:
// this file keeps the module's controls, process() and the panel; buffers,
// fileio, worker, display and menu .hpp hold the rest, included here only.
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

#include "medulla/buffers.hpp"
#include "medulla/fileio.hpp"


using namespace medulla;

struct Medulla : Module {
    enum ParamId {
        REC_PARAM, CLEAR_PARAM,
        MODE_PARAM, TAILS_PARAM, SENS_PARAM, HOLD_PARAM, BODY_PARAM,
        QUANT_PARAM, GRID_PARAM, SLICE_PARAM,
        STRETCH_PARAM, START_PARAM, LEN_PARAM,
        FREEZE_PARAM, REVERSE_PARAM, PITCH_PARAM, SNAP_PARAM, TRIG_PARAM, PLAY_PARAM,
        LEVEL_H_PARAM, LEVEL_P_PARAM,
        // the separation's own: sliders in the menu, not on the panel
        HLEN_PARAM, PLEN_PARAM, BIAS_PARAM,
        PARAMS_LEN
    };
    enum InputId {
        IN_L_INPUT, IN_R_INPUT, REC_INPUT, FREEZE_INPUT, REVERSE_INPUT,
        PITCH_INPUT, POS_INPUT, STRETCH_INPUT, START_INPUT, LEN_INPUT,
        CLOCK_INPUT, TRIG_INPUT, LEVEL_H_INPUT, LEVEL_P_INPUT,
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
    int pvPhase = PV_STANDARD;
    bool stereoPhaseLinked = true;
    int olaSize = 512;
    int olaJitter = JITTER_LOW;
    bool olaReverseGrains = true;
    bool pitchQuantize = false;
    bool oneShotHold = false;
    bool posAhead = false;      // FREE: POS out with the head, not delayed to the sound
    bool retrigOverlap = false; // BEAT Retrigger: Overlap (else Choke)
    bool retrigIgnore = false;  // Overlap, every voice busy: ignore the trigger (else steal the oldest)
    bool overlapTail = false;   // Overlap: a voice to its natural end (else its slot's end)
    std::atomic<bool> freezeSlices{false};   // the cuts stay as they are: SENS, HOLD, ... do nothing
    bool renderStems = false;
    int slotChange = SLOT_SLICE;   // BEAT: when a slot picked while another plays comes in
    int slotSelect = 0;         // START / LEN CV snapped: 0 = 0..10 V across the slots, 1 = 1/12 V a slot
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
    dsp::PulseGenerator eocPulse, hitPulse;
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
    std::atomic<float> headFrac{0.f};
    std::atomic<int> headDir{1};
    std::atomic<float> loopA{0.f}, loopB{1.f};   // the region, fractions of the buffer
    std::atomic<int> slotFirst{0};   // snapped: the region's first slot, from 1; 0 free
    std::atomic<int> slotSpan{0};    // snapped: how many slots
    std::atomic<int> slotTotal{0};
    std::atomic<float> waitA{-1.f}, waitB{0.f};   // slots picked and waiting, fractions; -1 none
    std::atomic<bool> picking{false};     // the display is being dragged over
    std::atomic<bool> clickTrig{false};   // a click on the region playing: start it again

    // START and LEN: fractions of the buffer, or with SNAP on slots a slot
    // and a number of slots. The slots change with the analysis, so the
    // knobs stay fractions and say what they pick.
    struct RegionQuantity : ParamQuantity {
        bool len = false;
        Medulla* med() { return static_cast<Medulla*>(module); }
        bool snapped() { return med() && med()->params[SNAP_PARAM].getValue() > 0.5f; }
        int total() { return med() ? med()->slotTotal.load() : 0; }
        std::string getDisplayValueString() override {
            int n = total();
            if (!snapped() || n <= 0) return string::f("%.1f%%", 100.f * getValue());
            int i = Medulla::slotIndexOf(getValue(), n);
            if (len) return string::f("%d slot%s", i + 1, i == 0 ? "" : "s");
            return string::f("slot %d of %d", i + 1, n);
        }
        void setDisplayValueString(std::string s) override {
            int n = total();
            float v = (float)std::atof(s.c_str());
            if (!snapped() || n <= 0) setValue(clamp(v / 100.f, 0.f, 1.f));
            else setValue(Medulla::slotIndexValue(clamp((int)v - 1, 0, n - 1), n));
        }
    };
    // slots: the knob's fraction as a slot index, from 0, and back
    static int slotIndexOf(float v, int n) {
        return n <= 0 ? 0 : clamp((int)std::floor(clamp(v, 0.f, 1.f) * n), 0, n - 1);
    }
    static float slotIndexValue(int i, int n) {
        return n <= 0 ? 0.f : clamp((i + 0.5f) / n, 0.f, 1.f);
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
        configParam(HOLD_PARAM, 0.f, 1.f, 0.4580f, "Hold (no attack this soon after another)", " ms", 50.f, 10.f);   // 60 ms
        configParam(BODY_PARAM, 0.f, 1.f, 0.5981f, "Body (BEAT: the longest a hit lasts, copied before its tail)", " ms", 20.f, 10.f);   // 60 ms
        configParam(QUANT_PARAM, 0.f, 1.f, 0.f, "Quantize (BEAT: attacks played towards the grid)", "%", 0.f, 100.f);
        configSwitch(GRID_PARAM, 0.f, 5.f, 4.f, "Grid", {"1 bar", "1/2", "1/4", "1/8", "1/16", "1/32"});
        configSwitch(SLICE_PARAM, 0.f, 1.f, 0.f, "Slices", {"At the attacks", "On a grid"});
        configParam(STRETCH_PARAM, -3.f, 5.f, 0.f, "Stretch", "x", 2.f);
        configParam<RegionQuantity>(START_PARAM, 0.f, 1.f, 0.f, "Start (of the region)");
        configParam<RegionQuantity>(LEN_PARAM, 0.f, 1.f, 1.f, "Length (of the region)");
        static_cast<RegionQuantity*>(paramQuantities[LEN_PARAM])->len = true;
        configButton(FREEZE_PARAM, "Freeze (latching)");
        configButton(REVERSE_PARAM, "Reverse (latching)");
        configParam(PITCH_PARAM, -24.f, 24.f, 0.f, "Pitch", " semitones");
        configSwitch(TAILS_PARAM, 0.f, 2.f, 1.f, "Tails stretched (BEAT; the other rings out naturally)", {"P", "H and P", "H"});
        configSwitch(SNAP_PARAM, 0.f, 1.f, 0.f, "Snap START and LEN", {"Free", "To the slots"});
        configButton(TRIG_PARAM, "Trigger (the region from its start)");
        configSwitch(PLAY_PARAM, 0.f, 2.f, 0.f, "Play", {"Loop", "One-shot (on a trigger)", "Ping-pong"});
        configParam(LEVEL_H_PARAM, 0.f, 2.f, 1.f, "Harmonic level", "%", 0.f, 100.f);
        configParam(LEVEL_P_PARAM, 0.f, 2.f, 1.f, "Percussive level", "%", 0.f, 100.f);

        configInput(IN_L_INPUT, "Left");
        configInput(IN_R_INPUT, "Right (patched when REC starts: a stereo recording)");
        configInput(REC_INPUT, "Record (gate or toggle, see the menu)");
        configInput(FREEZE_INPUT, "Freeze gate");
        configInput(REVERSE_INPUT, "Reverse gate (flips the button)");
        configInput(PITCH_INPUT, "Pitch 1 V/oct");
        configInput(POS_INPUT, "Position 0..10 V (patched = scrub)");
        configInput(STRETCH_INPUT, "Stretch 1 V/oct (+1 V doubles the duration)");
        configInput(START_INPUT, "Start CV (0..10 V; snapped, see the menu)");
        configInput(LEN_INPUT, "Length CV (0..10 V; snapped, see the menu)");
        configInput(TRIG_INPUT, "Trigger (the region from its start; one-shot: plays it, or while held, see the menu)");
        configInput(CLOCK_INPUT, "Clock (sets the stretch so the loop lasts its beats; pulses per beat in the menu)");
        configInput(LEVEL_H_INPUT, "Harmonic level CV (10 V = +100%)");
        configInput(LEVEL_P_INPUT, "Percussive level CV (10 V = +100%)");
        configOutput(H_L_OUTPUT, "Harmonic left");
        configOutput(H_R_OUTPUT, "Harmonic right");
        configOutput(P_L_OUTPUT, "Percussive left");
        configOutput(P_R_OUTPUT, "Percussive right");
        configOutput(MIX_L_OUTPUT, "Mix left");
        configOutput(MIX_R_OUTPUT, "Mix right");
        configOutput(POS_OUTPUT, "Position in the region, 0..10 V");
        configOutput(EOC_OUTPUT, "End of cycle trigger");
        configOutput(HIT_OUTPUT, "A trigger at every hit played");
        configLight(REC_LIGHT, "Recording");
        configLight(FREEZE_LIGHT, "Freeze");
        configLight(REVERSE_LIGHT, "Reverse");
        configLight(TRIG_LIGHT, "Playing");

        for (int i = 0; i < 4; ++i) retired[i].store(nullptr);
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

    void pushJob(const Job& j);

    void requestLoad(const std::string& path, bool fromPatch = false);

    void requestClearFromUi();

    // ================================================================ worker

    void sweepRetired();

    void publish(Analysis* a);

    HpssParams analysisParams();

    OnsetParams onsetParams();

    void findAttacks(Analysis& a);

    void makeOverview(const Analysis& a);

    void clearOverview();

    bool analyseCurrent();

    void redoAttacks();

    bool adopt(std::shared_ptr<Original> o, const std::string& path, bool fromRecording);

    void doClear();

    void doLoad(const Job& j);

    void doSave(const Job& j);

    static std::string stemBase(const std::string& path);

    void doExportStems(const Job& j);

    void doExportRender(const Job& j);

    void finishRecording(RecBuffer* rb);

    void workerLoop();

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
        pvPhase = PV_STANDARD;
        stereoPhaseLinked = true;
        olaSize = 512;
        olaJitter = JITTER_LOW;
        olaReverseGrains = true;
        pitchQuantize = false;
        oneShotHold = false;
        posAhead = false;
        retrigOverlap = false;
        retrigIgnore = false;
        overlapTail = false;
        freezeSlices.store(false);
        renderStems = false;
        clockPpqn = 1;
        loopBeats = 0;
        slotSelect = 0;
        slotChange = SLOT_SLICE;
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
        json_object_set_new(root, "posOut", json_string(posAhead ? "head" : "sound"));
        json_object_set_new(root, "retrigger", json_string(retrigOverlap ? "overlap" : "choke"));
        json_object_set_new(root, "voicesFull", json_string(retrigIgnore ? "ignore" : "steal"));
        json_object_set_new(root, "overlapEnd", json_string(overlapTail ? "tail" : "slot"));
        json_object_set_new(root, "freezeSlices", json_boolean(freezeSlices.load()));
        json_object_set_new(root, "olaReverseGrains", json_boolean(olaReverseGrains));
        json_object_set_new(root, "pitchQuantize", json_boolean(pitchQuantize));
        json_object_set_new(root, "freezeLatch", json_boolean(freezeLatch));
        json_object_set_new(root, "reverseLatch", json_boolean(reverseLatch));
        json_object_set_new(root, "renderStems", json_boolean(renderStems));
        json_object_set_new(root, "clockPpqn", json_integer(clockPpqn));
        const char* changes[4] = { "now", "slice", "region", "beat" };
        json_object_set_new(root, "slotChange", json_string(changes[clamp(slotChange, 0, 3)]));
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
        pvPhase = strIs(j, "locked") ? PV_LOCKED : strIs(j, "random") ? PV_RANDOM : PV_STANDARD;
        stereoPhaseLinked = !strIs(json_object_get(root, "stereoPhase"), "independent");
        if ((j = json_object_get(root, "olaSize"))) {
            int v = (int)json_integer_value(j);
            olaSize = (v == 256 || v == 1024) ? v : 512;
        }
        j = json_object_get(root, "olaJitter");
        olaJitter = strIs(j, "off") ? JITTER_OFF : strIs(j, "high") ? JITTER_HIGH : JITTER_LOW;
        oneShotHold = strIs(json_object_get(root, "oneShotEnd"), "hold");
        posAhead = strIs(json_object_get(root, "posOut"), "head");
        retrigOverlap = strIs(json_object_get(root, "retrigger"), "overlap");
        retrigIgnore = strIs(json_object_get(root, "voicesFull"), "ignore");
        overlapTail = strIs(json_object_get(root, "overlapEnd"), "tail");
        freezeSlices.store((j = json_object_get(root, "freezeSlices")) && json_boolean_value(j));
        olaReverseGrains = !(j = json_object_get(root, "olaReverseGrains")) || json_boolean_value(j);
        pitchQuantize = (j = json_object_get(root, "pitchQuantize")) && json_boolean_value(j);
        freezeLatch = (j = json_object_get(root, "freezeLatch")) && json_boolean_value(j);
        reverseLatch = (j = json_object_get(root, "reverseLatch")) && json_boolean_value(j);
        renderStems = (j = json_object_get(root, "renderStems")) && json_boolean_value(j);
        j = json_object_get(root, "slotChange");
        slotChange = strIs(j, "now") ? SLOT_NOW : strIs(j, "region") ? SLOT_REGION : strIs(j, "beat") ? SLOT_BEAT : SLOT_SLICE;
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
        k[6] = params[BODY_PARAM].getValue();
        k[7] = params[HOLD_PARAM].getValue();
        k[8] = params[QUANT_PARAM].getValue();
        k[9] = params[SLICE_PARAM].getValue();
        k[10] = params[GRID_PARAM].getValue();
        k[11] = 0.f;
    }
    static const int kSeparationKeys = 5;

    static float finite(float v) { return std::isfinite(v) ? v : 0.f; }

    void readControls() {
        float s = params[STRETCH_PARAM].getValue() + finite(inputs[STRETCH_INPUT].getVoltage());
        float S = clamp(std::exp2(s), 1.f / 16.f, 64.f);
        ctl.alpha = S;

        // the gate and CV jacks are mono: a poly cable's channel 1 counts
        bool gate = finite(inputs[REVERSE_INPUT].getVoltage()) >= 1.f;
        ctl.dir = (reverseLatch != gate) ? -1 : 1;
        ctl.freeze = freezeLatch || finite(inputs[FREEZE_INPUT].getVoltage()) >= 1.f;
        float oct = params[PITCH_PARAM].getValue() / 12.f + finite(inputs[PITCH_INPUT].getVoltage());
        if (pitchQuantize) oct = std::round(oct * 12.f) / 12.f;
        ctl.rho = clamp(std::exp2(oct), 0.25f, 4.f);

        regionControls(ctl, true, (int)engine.slotCount());

        ctl.scrub = inputs[POS_INPUT].isConnected();
        if (ctl.scrub) ctl.scrubFrac = clamp(finite(inputs[POS_INPUT].getVoltage()) / 10.f, 0.f, 1.f);
        ctl.play = clamp((int)std::round(params[PLAY_PARAM].getValue()), 0, 2);
        ctl.oneShotHold = oneShotHold;
        ctl.delayPos = !posAhead;
        ctl.retrigOverlap = retrigOverlap;
        ctl.retrigSteal = !retrigIgnore;
        ctl.overlapTail = overlapTail;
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
        ctl.slotChange = slotChange;
        ctl.picking = picking.load();

    }

    // START + LEN, from the knobs and (cv) their jacks. Snapped, a CV is
    // 0..10 V across the slots (0 V the first) or 1/12 V a slot, added to
    // the knob's own.
    void regionControls(Controls& c, bool cv, int n) {
        float sv = cv && inputs[START_INPUT].isConnected() ? finite(inputs[START_INPUT].getVoltage()) : 0.f;
        float lv = cv && inputs[LEN_INPUT].isConnected() ? finite(inputs[LEN_INPUT].getVoltage()) : 0.f;
        float sk = params[START_PARAM].getValue(), lk = params[LEN_PARAM].getValue();
        c.snapSlots = params[SNAP_PARAM].getValue() > 0.5f;
        c.startFrac = clamp(sk + sv / 10.f, 0.f, 1.f);
        c.lenFrac = clamp(lk + lv / 10.f, 0.f, 1.f);
        if (slotSelect == 1) {
            c.startSlot = clamp(slotIndexOf(sk, n) + (int)std::lround(sv * 12.f), 0, std::max(0, n - 1));
            c.lenSlots = clamp(slotIndexOf(lk, n) + 1 + (int)std::lround(lv * 12.f), 1, std::max(1, n));
        }
        else {
            c.startSlot = slotIndexOf(c.startFrac, n);
            c.lenSlots = slotIndexOf(c.lenFrac, n) + 1;
        }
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
                    else if (!freezeSlices.load()) {
                        reqOnsets.store(true);   // frozen, the slicing knobs do nothing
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
        else
            clock.unplug();
        float clockA = 0.f;
        double pulsesPerLoop = 0.;
        if (inputs[CLOCK_INPUT].isConnected() && clock.active() && engine.mat) {
            double loopSec = engine.tr.loopLength() * args.sampleTime;
            double bpm = active ? active->hits.bpm : 0.;
            int beats = loopBeats > 0 ? loopBeats : loopBeatsAt(bpm, loopSec);
            float st = params[STRETCH_PARAM].getValue() + finite(inputs[STRETCH_INPUT].getVoltage());
            double mult = std::exp2(std::round(st));
            clockA = clamp((float)clockAlpha(beats, clock.period() * clockPpqn, loopSec, mult), 1.f / 16.f, 64.f);
            ctl.alpha = clockA;
            pulsesPerLoop = beats * clockPpqn * mult;
        }
        clockAlphaNow.store(clockA);
        ctl.clockRuns = inputs[CLOCK_INPUT].isConnected() && clock.running();
        ctl.beatNow = pulse && (clock.pulses - 1) % clockPpqn == 0;

        Out o = engine.process(ctl);
        if (o.changed) clock.anchor();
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
        if (o.eoc) eocPulse.trigger(kEocPulse);
        outputs[POS_OUTPUT].setVoltage(playing ? 10.f * o.posFrac : 0.f);
        outputs[EOC_OUTPUT].setVoltage(eocPulse.process(args.sampleTime) ? 10.f : 0.f);

        if (lightDivider.process()) {
            long len = engine.tr.length;
            headFrac.store(len > 0 ? (float)(engine.tr.pos / len) : 0.f);
            headDir.store(engine.tr.dir);
            loopA.store(len > 0 ? (float)engine.regS / len : 0.f);
            loopB.store(len > 0 ? (float)engine.regE / len : 1.f);
            slotFirst.store((int)engine.slotFirst + 1);
            slotSpan.store((int)engine.slotLen);
            slotTotal.store((int)engine.slotCount());
            if (engine.waitFirst >= 0 && len > 0) {
                waitB.store((float)engine.slots.seg(engine.waitFirst + engine.waitLen - 1).end / len);
                waitA.store((float)engine.slots.seg(engine.waitFirst).begin / len);
            }
            else waitA.store(-1.f);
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
        c.alpha = ca > 0.f ? ca : S;
        c.mode = params[MODE_PARAM].getValue() > 0.5f ? MODE_BEAT : MODE_FREE;
        c.tails = clamp((int)std::round(params[TAILS_PARAM].getValue()), 0, 2);
        float oct = params[PITCH_PARAM].getValue() / 12.f;
        if (pitchQuantize) oct = std::round(oct * 12.f) / 12.f;
        c.dir = reverseLatch ? -1 : 1;
        c.rho = clamp(std::exp2(oct), 0.25f, 4.f);
        regionControls(c, false, slotTotal.load());   // UI thread: the count the audio thread published
        c.play = clamp((int)std::round(params[PLAY_PARAM].getValue()), 0, 2);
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

#include "medulla/worker.hpp"
#include "medulla/display.hpp"
#include "medulla/menu.hpp"

// ==================================================================== widget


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
// @elem BODY_PARAM Trimpot 3.03 param "" 0.0
// @elem LABEL_BODY label 0.0 label "body" 0.0 103.20 56.10 size=2
// @elem QUANT_PARAM Trimpot 3.03 param "" 0.0
// @elem LABEL_QUANT label 0.0 label "quant" 0.0 116.70 56.10 size=2
// @elem GRID_PARAM Trimpot 3.03 param "" 0.0
// @elem LABEL_GRID label 0.0 label "div" 0.0 130.20 56.10 size=2
// @elem SLICE_PARAM CKSS 2.3 param "" 0.0
// @elem LABEL_SLICE_GRID label 0.0 label "grid" 0.0 143.70 44.50 size=2
// @elem LABEL_ONSET label 0.0 label "onset" 0.0 143.70 57.50 size=2
// @elem STRETCH_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem LABEL_STRETCH label 0.0 label "stretch" 0.0 8.70 78.50 size=2
// @elem START_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem LABEL_START label 0.0 label "start" 0.0 22.20 78.50 size=2
// @elem LEN_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem LABEL_LEN label 0.0 label "len" 0.0 35.70 78.50
// @elem SNAP_PARAM CKSS 2.3 param "" 0.0
// @elem LABEL_SNAP_SLOTS label 0.0 label "slots" 0.0 49.20 64.50 size=2
// @elem LABEL_SNAP_FREE label 0.0 label "free" 0.0 49.20 77.50 size=2
// @elem FREEZE_PARAM VCVLightBezel 3.6 param "" 0.0 light=FREEZE_LIGHT
// @elem LABEL_FREEZE label 0.0 label "freeze" 0.0 62.70 77.00
// @elem REVERSE_PARAM VCVLightBezel 3.6 param "" 0.0 light=REVERSE_LIGHT
// @elem LABEL_REVERSE label 0.0 label "rev" 0.0 76.20 77.00
// @elem PITCH_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem LABEL_PITCH label 0.0 label "pitch" 0.0 89.70 78.50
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
// @elem START_INPUT PJ301MPort 4.01 input "" 0.0
// @elem LEN_INPUT PJ301MPort 4.01 input "" 0.0
// @elem FREEZE_INPUT PJ301MPort 4.01 input "" 0.0
// @elem REVERSE_INPUT PJ301MPort 4.01 input "" 0.0
// @elem PITCH_INPUT PJ301MPort 4.01 input "" 0.0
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
        addParam(createParamCentered<Trimpot>(mm2px(Vec(103.20f, 50.00f)), module, Medulla::BODY_PARAM));
        addParam(createParamCentered<Trimpot>(mm2px(Vec(116.70f, 50.00f)), module, Medulla::QUANT_PARAM));
        addParam(createParamCentered<Trimpot>(mm2px(Vec(130.20f, 50.00f)), module, Medulla::GRID_PARAM));
        addParam(createParamCentered<CKSS>(mm2px(Vec(143.70f, 50.00f)), module, Medulla::SLICE_PARAM));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(8.70f, 70.00f)), module, Medulla::STRETCH_PARAM));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(22.20f, 70.00f)), module, Medulla::START_PARAM));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(35.70f, 70.00f)), module, Medulla::LEN_PARAM));
        addParam(createParamCentered<CKSS>(mm2px(Vec(49.20f, 70.00f)), module, Medulla::SNAP_PARAM));
        addParam(createLightParamCentered<VCVLightBezel<YellowLight>>(mm2px(Vec(62.70f, 70.00f)), module, Medulla::FREEZE_PARAM, Medulla::FREEZE_LIGHT));
        addParam(createLightParamCentered<VCVLightBezel<YellowLight>>(mm2px(Vec(76.20f, 70.00f)), module, Medulla::REVERSE_PARAM, Medulla::REVERSE_LIGHT));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(89.70f, 70.00f)), module, Medulla::PITCH_PARAM));
        addParam(createLightParamCentered<VCVLightBezel<GreenLight>>(mm2px(Vec(103.20f, 70.00f)), module, Medulla::TRIG_PARAM, Medulla::TRIG_LIGHT));
        addParam(createParamCentered<CKSSThreePos>(mm2px(Vec(113.70f, 70.00f)), module, Medulla::PLAY_PARAM));
        addParam(createParamCentered<Trimpot>(mm2px(Vec(132.20f, 70.00f)), module, Medulla::LEVEL_H_PARAM));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(141.70f, 70.00f)), module, Medulla::LEVEL_H_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(8.70f, 87.00f)), module, Medulla::STRETCH_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(22.20f, 87.00f)), module, Medulla::START_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(35.70f, 87.00f)), module, Medulla::LEN_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(62.70f, 87.00f)), module, Medulla::FREEZE_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(76.20f, 87.00f)), module, Medulla::REVERSE_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(89.70f, 87.00f)), module, Medulla::PITCH_INPUT));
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


    void appendContextMenu(Menu* menu) override {
        Medulla* m = dynamic_cast<Medulla*>(module);
        if (m) appendMedullaMenu(menu, m);
    }
};

Model* modelMedulla = createModel<Medulla, MedullaWidget>("medulla");
