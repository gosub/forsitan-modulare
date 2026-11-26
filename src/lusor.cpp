// lusor.cpp - VCV Rack 2 module
// lusor (Latin: "a player") is a generative pianist: it writes phrases for
// two hands and plays them, with timing, loudness and pedal, as polyphonic
// pitch, gate and velocity for a piano or any other voice. The user steers
// how it plays, not what notes.
//
// The pianist itself is src/lusor/ (engine.hpp is the way in) and knows
// nothing of Rack. This file is the rest of doc/design/lusor.md: sections 3,
// 7 and 8.
//
//   worker thread      writes the phrase under the playhead and, one bar
//                      before it ends, the next one, into preallocated
//                      blocks. When a control moves it writes them again.
//   two queues         block numbers going to the audio thread, and coming
//                      back when it is done with them. Single writer, single
//                      reader, no lock; the audio thread never allocates.
//   scheduler          process(): keeps the position in beats from the
//                      clock (or its own tempo), strikes each note when the
//                      position reaches it, gives it a channel, and lets it
//                      go when its length is up.
//
// How soon a knob is heard. Three answers.
//   At once: what is only a matter of how a written note is played. A block
//   carries each note as the performance layer left it before the controls
//   were applied (where it is written, how long, how loud at no ENERGY and
//   what ENERGY adds), and the scheduler applies RUBATO, ARTICULATION,
//   ENERGY's loudness and BALANCE's loudness when it strikes the note.
//   At the next bar line: what changes which notes are written. The engine
//   works a phrase at a time, and a phrase can be eight bars, so the worker
//   writes the current phrase again from the same plan (same length,
//   cadence, chords drawn from the same streams) and the scheduler changes
//   over to the new version at the next bar line: notes written in bars
//   before it come from the old version, the rest from the new.
//   At the next phrase: what the plan fixes, the style of writing (it may
//   change the metre), the phrase length, the texture.
//
// The clock. Every time in a block is in beats, already bent by the phrase's
// time map, which is the clock itself at phrase boundaries (design 7.2). The
// scheduler only has to know what beat it is. With CLOCK patched each pulse
// is exactly a fraction of a beat, and between pulses the position runs at
// the tempo of the last eight intervals but never past the next pulse; so a
// phrase boundary falls on its pulse to the sample. Unpatched, TEMPO runs it.
//
// Controls:
//   Knobs  : STYLE, PLAY (performance style), ROOT (stepped); DENSITY,
//            ENERGY, VARY, REG, BAL; RUBATO, ARTIC, CHROM, PHRASE, TEMPO
//   Trim   : SEED
//   Switch : SCALE (major / minor), KEY (strict / harmonic / free)
//   Buttons: RUN (latch), RESET
//   In     : a jack under each knob and switch but SEED (CV adds to the
//            knob, 10 V its whole travel; ROOT and TEMPO are V/oct, SCALE
//            a gate); CLOCK, RESET, RUN
//   Out    : V/OCT, GATE, VEL (poly), SUST (pedal gate), EOP (end of phrase)
//   Menu   : clock resolution, polyphony

#include "forsitan.hpp"
#include "lusor/engine.hpp"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <thread>

namespace lusor {

// The offline harness sets this before it makes a module: the worker then
// has no thread of its own and is stepped from process(), so a test is
// repeatable however fast it runs.
static bool inlineWorker = false;

const int kMaxNotes = 1024;
const int kMaxPedal = 128;
const int kBlocks = 12;
const int kSlots = 6;
const float kFar = 1e9f;

// Times are beats from the start of the block's phrase: a float holds them
// to a fraction of a sample however long the piece has run.
struct NoteEv {
    float on;        // as the controls were when it was written: the order of the list
    float nominal;   // where it is written
    // lusor::Played's own fields of the same names (perform.hpp)
    float micro, dur, lenMul, lenGap, velBase, velSlope;
    uint8_t pitch;
    uint8_t right, joined;
};

struct PedalEv {
    float t;         // as written, as above
    float nominal, offs;
    uint8_t down;
    uint8_t plain;   // not on the time map: at `offs`
};

// One phrase as played, in arrays that never move.
struct Block {
    uint32_t epoch;    // which reset it belongs to
    int phrase;
    double start;      // beats
    float length;
    int beatsPerBar;
    int cadence;       // how the phrase ends (lusor::Cadence)
    bool pedalBefore;  // the pedal as the phrase found it
    TimeMap map;       // the scheduler sets RUBATO in it again as the knob moves
    float legato;      // the performance style's offset on ARTICULATION
    int nNotes, nPedal;
    NoteEv notes[kMaxNotes];   // by time
    PedalEv pedal[kMaxPedal];  // by time
};

// A queue of block numbers with one thread at each end.
struct Queue {
    static const uint32_t N = 32;
    std::atomic<uint32_t> head, tail;
    int buf[N];
    Queue() : head(0), tail(0) {}
    bool push(int v) {
        uint32_t t = tail.load(std::memory_order_relaxed);
        if (t - head.load(std::memory_order_acquire) >= N) return false;
        buf[t % N] = v;
        tail.store(t + 1, std::memory_order_release);
        return true;
    }
    bool pop(int& v) {
        uint32_t h = head.load(std::memory_order_relaxed);
        if (h == tail.load(std::memory_order_acquire)) return false;
        v = buf[h % N];
        head.store(h + 1, std::memory_order_release);
        return true;
    }
};

// A block being played: all of it, or the bars from `from` up to `to` when
// a rewrite took over or was taken over at a bar line.
struct Slot {
    int block;      // -1 = empty
    float from, to; // written beats within the phrase
    int note, ped;
    bool pedSync;   // the pedal is to be set as the new version has it at `from`
    bool pedAt;
    // When the next note and the next pedal change fall with RUBATO as it
    // is now, worked out once and kept until either moves on.
    int noteFor, pedFor;
    float noteOn, pedOn;
};

struct Channel {
    bool gate;
    int pending;      // samples until the gate rises; 0 = nothing waiting
    int pitch;
    float pitchV, velV;
    double off;       // beat at which the note ends
    int64_t onFrame, offFrame;
};

inline const char* modeName(int mode, int scale) {
    static const char* names[MODE_COUNT] = {"", "major", "minor", "dorian", "mixolydian", "lydian", "nat minor",
                                             "whole-tone", "octatonic"};
    if (mode == MODE_DEFAULT) return scale == SCALE_MINOR ? "minor" : "major";
    return names[mode];
}

} // namespace lusor

struct Lusor : Module {
    enum ParamId {
        WRITING_PARAM,
        PERFORM_PARAM,
        ROOT_PARAM,
        SCALE_PARAM,
        KEYMODE_PARAM,
        DENSITY_PARAM,
        ENERGY_PARAM,
        VARIATION_PARAM,
        REGISTER_PARAM,
        BALANCE_PARAM,
        RUBATO_PARAM,
        ARTIC_PARAM,
        CHROMA_PARAM,
        PHRASE_PARAM,
        TEMPO_PARAM,
        SEED_PARAM,
        RUN_PARAM,
        RESET_PARAM,
        PARAMS_LEN
    };
    enum InputId {
        DENSITY_INPUT,
        ENERGY_INPUT,
        VARIATION_INPUT,
        REGISTER_INPUT,
        CLOCK_INPUT,
        RESET_INPUT,
        RUN_INPUT,
        ROOT_INPUT,
        BALANCE_INPUT,
        RUBATO_INPUT,
        ARTIC_INPUT,
        CHROMA_INPUT,
        TEMPO_INPUT,
        WRITING_INPUT,
        PERFORM_INPUT,
        SCALE_INPUT,
        KEYMODE_INPUT,
        PHRASE_INPUT,
        INPUTS_LEN
    };
    enum OutputId { VOCT_OUTPUT, GATE_OUTPUT, VEL_OUTPUT, SUSTAIN_OUTPUT, EOP_OUTPUT, OUTPUTS_LEN };
    enum LightId { RUN_LIGHT, LIGHTS_LEN };

    static const int kMaxPoly = 16;

    // ---- menu state
    int ppqn = 1;
    int poly = 16;
    // What RUN going off does: 0 stops at once; 1 lets the current phrase end
    // first; 2 does that and, when the phrase ends on a half cadence (a
    // question), plays its answer too, so the stop falls on a close, never
    // more than one phrase on.
    int runOff = 0;

    // ---- shared with the worker
    lusor::Block blocks[lusor::kBlocks];
    lusor::Queue ready;     // worker to audio: blocks to play
    lusor::Queue freed;     // audio to worker: blocks done with
    std::atomic<uint32_t> epochReq;   // 0 = nothing asked for yet
    std::atomic<int> seedShared;
    std::atomic<double> posShared;
    std::atomic<int> ctlInt[5];       // writing, performer, root, scale, key mode
    std::atomic<float> ctlFloat[10];  // the nine behaviour controls, then the tempo
    std::atomic<bool> stopWorker;
    std::thread worker;

    // ---- the worker's own (only workerStep touches these)
    lusor::Engine engine;
    lusor::Phrase scratch;
    uint32_t wEpoch = 0;
    int freeStack[lusor::kBlocks];
    int nFree = 0;
    struct Made {
        bool valid;
        lusor::PhrasePlan plan;
        lusor::Engine::Hands before;
        double end;
    };
    Made made[2];
    uint64_t lastHash = 0;
    int lastWriting = -1;
    int sinceRewrite = 0;
    std::vector<int> order;

    // ---- the scheduler's own (only process touches these)
    lusor::Slot slots[lusor::kSlots];
    lusor::Channel chans[kMaxPoly];
    uint32_t epoch = 0;
    bool started = false;
    double pos = 0.0;         // beats since the reset
    int curPhrase = 0;
    double curEnd = 1e300;    // where the phrase under the playhead ends, once known
    bool pedal = false;
    bool running = true;
    bool stopping = false;    // RUN is off and the phrase is being let end
    int stopAfter = -1;       // the phrase the stop falls at the end of
    int lastSeed = -1;
    int64_t frame = 0;
    int division = 0;
    float bpmNow = 100.f;
    float energyNow = 0.5f, balanceNow = 0.5f, articNow = 0.5f, rubatoNow = 0.5f;
    // the external clock
    bool clockHigh = false, resetHigh = false, resetButton = false;
    int lastPpqn = 1;
    int pulseIdx = -1;        // -1 = waiting for the first pulse
    double pulseBase = 0.0;
    int64_t sincePulse = 0;
    float intervals[8];
    int nIntervals = 0, intervalAt = 0;
    double meanInterval = 0.0;
    bool clockStopped = false;
    bool wasExternal = false;
    dsp::PulseGenerator eopPulse;

    // what the display shows; plain ints the UI thread may read a sample late
    int shownWriting = 1, shownPerformer = 1, shownRoot = 0, shownScale = 0, shownKeyMode = 0;

    Lusor() {
        config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
        configSwitch(WRITING_PARAM, 0.f, 15.f, 1.f, "Style of writing",
                     {"Chorale", "Sonatina", "Nocturne", "Waltz", "Ballad", "Swing", "Modal", "Minimal", "Impression",
                      "Stride", "Song", "Drift", "Pointillist", "Toccata", "Blues", "Invention"});
        configSwitch(PERFORM_PARAM, 0.f, 10.f, 1.f, "Performance style",
                     {"Rigid", "Singing", "Romantic", "Nervous", "Contemplative", "Laid back", "Driving",
                      "Light", "Heavy", "Hesitant", "Dramatic"});
        configSwitch(ROOT_PARAM, 0.f, 11.f, 0.f, "Root",
                     {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"});
        configSwitch(SCALE_PARAM, 0.f, 1.f, 1.f, "Scale", {"Minor", "Major"});
        configSwitch(KEYMODE_PARAM, 0.f, 2.f, 0.f, "Key mode", {"Strict", "Harmonic", "Free"});
        configParam(DENSITY_PARAM, 0.f, 1.f, 0.5f, "Density", "%", 0.f, 100.f);
        configParam(ENERGY_PARAM, 0.f, 1.f, 0.5f, "Energy", "%", 0.f, 100.f);
        configParam(VARIATION_PARAM, 0.f, 1.f, 0.5f, "Variation", "%", 0.f, 100.f);
        configParam(REGISTER_PARAM, 0.f, 1.f, 0.5f, "Register", " semitones", 0.f, 24.f, -12.f);
        configParam(BALANCE_PARAM, 0.f, 1.f, 0.5f, "Balance (left hand to right hand)", "%", 0.f, 100.f);
        configParam(RUBATO_PARAM, 0.f, 1.f, 0.5f, "Rubato", "%", 0.f, 100.f);
        configParam(ARTIC_PARAM, 0.f, 1.f, 0.5f, "Articulation (staccato to legato)", "%", 0.f, 100.f);
        configParam(CHROMA_PARAM, 0.f, 1.f, 0.3f, "Chromaticism", "%", 0.f, 100.f);
        configParam(PHRASE_PARAM, 0.f, 1.f, 0.5f, "Phrase length", "%", 0.f, 100.f);
        configParam(TEMPO_PARAM, 30.f, 240.f, 100.f, "Tempo", " bpm");
        configParam(SEED_PARAM, 1.f, 99.f, 1.f, "Seed");
        paramQuantities[SEED_PARAM]->snapEnabled = true;
        configSwitch(RUN_PARAM, 0.f, 1.f, 1.f, "Run", {"Stopped", "Running"});
        configButton(RESET_PARAM, "Reset");

        configInput(DENSITY_INPUT, "Density CV");
        configInput(ENERGY_INPUT, "Energy CV");
        configInput(VARIATION_INPUT, "Variation CV");
        configInput(REGISTER_INPUT, "Register CV");
        configInput(CLOCK_INPUT, "Clock");
        configInput(RESET_INPUT, "Reset");
        configInput(RUN_INPUT, "Run gate");
        configInput(ROOT_INPUT, "Root (V/oct, nearest semitone)");
        configInput(BALANCE_INPUT, "Balance CV");
        configInput(RUBATO_INPUT, "Rubato CV");
        configInput(ARTIC_INPUT, "Articulation CV");
        configInput(CHROMA_INPUT, "Chromaticism CV");
        configInput(TEMPO_INPUT, "Tempo (V/oct around the knob)");
        configInput(WRITING_INPUT, "Style of writing CV (10 V is the whole knob)");
        configInput(PERFORM_INPUT, "Performance style CV (10 V is the whole knob)");
        configInput(SCALE_INPUT, "Scale gate (high gives the other scale)");
        configInput(KEYMODE_INPUT, "Key mode CV (5 V a step)");
        configInput(PHRASE_INPUT, "Phrase length CV");
        configOutput(VOCT_OUTPUT, "V/oct (polyphonic)");
        configOutput(GATE_OUTPUT, "Gate (polyphonic)");
        configOutput(VEL_OUTPUT, "Velocity (polyphonic, 0 to 10 V)");
        configOutput(SUSTAIN_OUTPUT, "Sustain pedal gate");
        configOutput(EOP_OUTPUT, "End of phrase trigger");

        epochReq.store(0);
        seedShared.store(1);
        posShared.store(0.0);
        for (int i = 0; i < 5; ++i) ctlInt[i].store(0);
        for (int i = 0; i < 10; ++i) ctlFloat[i].store(0.5f);
        stopWorker.store(false);
        for (int i = 0; i < lusor::kBlocks; ++i) freeStack[nFree++] = i;
        made[0].valid = made[1].valid = false;
        for (int i = 0; i < lusor::kSlots; ++i) slots[i].block = -1;
        for (int c = 0; c < kMaxPoly; ++c) {
            chans[c].gate = false;
            chans[c].pending = 0;
            chans[c].pitch = -1;
            chans[c].pitchV = chans[c].velV = 0.f;
            chans[c].off = 0.0;
            chans[c].onFrame = chans[c].offFrame = 0;
        }
        scratch.score.reserve(lusor::kMaxNotes);
        scratch.played.reserve(lusor::kMaxNotes);
        order.reserve(lusor::kMaxNotes);

        // Started here, on the thread that builds the module, never from
        // process(): a thread made on the audio thread inherits its
        // real-time priority.
        if (!lusor::inlineWorker) {
            worker = std::thread([this]() {
                while (!stopWorker.load(std::memory_order_relaxed)) {
                    workerStep();
                    std::this_thread::sleep_for(std::chrono::milliseconds(2));
                }
            });
        }
    }

    ~Lusor() {
        stopWorker.store(true);
        if (worker.joinable()) worker.join();
    }

    // ======================================================================
    // the worker
    // ======================================================================

    lusor::Params readControls() {
        lusor::Params p;
        p.writing = ctlInt[0].load(std::memory_order_relaxed);
        p.performer = ctlInt[1].load(std::memory_order_relaxed);
        p.root = ctlInt[2].load(std::memory_order_relaxed);
        p.scale = ctlInt[3].load(std::memory_order_relaxed);
        p.keyMode = ctlInt[4].load(std::memory_order_relaxed);
        p.density = ctlFloat[0].load(std::memory_order_relaxed);
        p.energy = ctlFloat[1].load(std::memory_order_relaxed);
        p.variation = ctlFloat[2].load(std::memory_order_relaxed);
        p.registerPos = ctlFloat[3].load(std::memory_order_relaxed);
        p.balance = ctlFloat[4].load(std::memory_order_relaxed);
        p.rubato = ctlFloat[5].load(std::memory_order_relaxed);
        p.articulation = ctlFloat[6].load(std::memory_order_relaxed);
        p.chromaticism = ctlFloat[7].load(std::memory_order_relaxed);
        p.phraseLength = ctlFloat[8].load(std::memory_order_relaxed);
        p.bpm = ctlFloat[9].load(std::memory_order_relaxed);
        return p;
    }

    // The controls as one number, coarse enough that a knob at rest or a
    // noisy cable does not look like a change. The tempo is left out: an
    // external clock's estimate never stops moving a little, and the rules
    // that read it (melody lead, pedal change) can wait for the next phrase.
    // RUBATO is left out because the scheduler applies all of it. ENERGY,
    // BALANCE and ARTICULATION are heard at once in how notes are played, so
    // what they change in the writing (chord tones under the melody, a hand
    // resting, the pedal) is followed in steps of a twentieth, and a CV that
    // never rests does not have the phrase written again every few
    // milliseconds; the thresholds the writing has are followed exactly.
    static uint64_t hashControls(const lusor::Params& p) {
        uint64_t h = 1469598103934665603ull;
        int v[17] = {p.writing, p.performer, p.root, p.scale, p.keyMode,
                     (int)(p.density * 100.f + 0.5f), (int)(p.energy * 20.f + 0.5f),
                     (int)(p.variation * 100.f + 0.5f), (int)(p.registerPos * 100.f + 0.5f),
                     (int)(p.balance * 20.f + 0.5f),
                     (int)(p.articulation * 20.f + 0.5f), (int)(p.chromaticism * 100.f + 0.5f),
                     (int)(p.phraseLength * 100.f + 0.5f),
                     p.energy > 0.75f, p.balance < 0.08f, p.balance > 0.92f, p.articulation > 0.02f};
        for (int i = 0; i < 17; ++i) h = (h ^ (uint64_t)(uint32_t)v[i]) * 1099511628211ull;
        return h;
    }

    // scratch into a block, on its way to the scheduler
    void publish(bool pedalBefore) {
        int b = freeStack[--nFree];
        lusor::Block& k = blocks[b];
        const lusor::Phrase& ph = scratch;
        k.epoch = wEpoch;
        k.phrase = ph.plan.index;
        k.start = ph.plan.start;
        k.length = (float)ph.plan.length();
        k.beatsPerBar = ph.plan.beatsPerBar;
        k.cadence = ph.plan.cadence;
        k.pedalBefore = pedalBefore;
        k.map = ph.map;
        k.legato = lusor::kPerformers[lusor::performerIndex(engine.params)].legato;

        order.resize(ph.played.size());
        for (size_t i = 0; i < order.size(); ++i) order[i] = (int)i;
        std::stable_sort(order.begin(), order.end(), [&ph](int a, int c) {
            return ph.played[(size_t)a].on < ph.played[(size_t)c].on;
        });
        k.nNotes = 0;
        for (size_t i = 0; i < order.size() && k.nNotes < lusor::kMaxNotes; ++i) {
            const lusor::Played& q = ph.played[(size_t)order[i]];
            lusor::NoteEv& e = k.notes[k.nNotes++];
            e.on = (float)(q.on - k.start);
            e.nominal = (float)(q.nominal - k.start);
            e.micro = (float)q.micro;
            e.dur = (float)q.dur;
            e.lenMul = (float)q.lenMul;
            e.lenGap = (float)q.lenGap;
            e.velBase = (float)q.velBase;
            e.velSlope = (float)q.velSlope;
            e.pitch = (uint8_t)clamp(q.pitch, 0, 127);
            e.right = q.hand == lusor::HAND_RIGHT ? 1 : 0;
            e.joined = q.joined ? 1 : 0;
        }
        k.nPedal = 0;
        for (size_t i = 0; i < ph.pedal.size() && k.nPedal < lusor::kMaxPedal; ++i) {
            lusor::PedalEv& e = k.pedal[k.nPedal++];
            const lusor::PedalEvent& pe = ph.pedal[i];
            e.t = (float)(pe.t - k.start);
            e.plain = pe.nominal < 0.0 ? 1 : 0;
            e.nominal = e.plain ? 0.f : (float)(pe.nominal - k.start);
            e.offs = e.plain ? e.t : (float)pe.offs;
            e.down = pe.down ? 1 : 0;
        }
        ready.push(b);
    }

    void workerStep() {
        int b;
        while (freed.pop(b))
            if (nFree < lusor::kBlocks) freeStack[nFree++] = b;
        uint32_t e = epochReq.load(std::memory_order_acquire);
        if (e == 0) return;
        lusor::Params p = readControls();
        if (e != wEpoch) {
            wEpoch = e;
            engine.params = p;
            engine.reset((uint64_t)seedShared.load());
            made[0].valid = made[1].valid = false;
            lastHash = hashControls(p);
            lastWriting = p.writing;
            sinceRewrite = 0;
        }
        const double at = posShared.load(std::memory_order_relaxed);

        // The phrase behind the playhead is finished with.
        if (made[0].valid && made[1].valid && at >= made[0].end) {
            made[0] = made[1];
            made[1].valid = false;
        }
        if (p.writing != lastWriting) {
            engine.styleChanged();
            lastWriting = p.writing;
        }
        engine.params = p;

        // Write ahead: the first phrase at once, each next one a bar before
        // the last ends. Not earlier, so a change of style or phrase length
        // has the whole phrase to arrive in.
        for (int i = 0; i < 2; ++i) {
            if (made[i].valid) continue;
            if (i == 1 && at < made[0].end - (double)made[0].plan.beatsPerBar) break;
            if (nFree < 1) break;
            made[i].before = engine.hands();
            engine.next(scratch);
            made[i].plan = scratch.plan;
            made[i].end = scratch.plan.end();
            made[i].valid = true;
            publish(made[i].before.perf.pedalDown);
            if (i == 0) break;
        }

        // A control moved: write what is not yet played again, from the same
        // plans. Not more often than every so many steps, so a turning knob
        // does not flood the queue.
        ++sinceRewrite;
        uint64_t h = hashControls(p);
        if (h != lastHash && sinceRewrite >= 25 && made[0].valid) {
            int need = (made[0].end > at ? 1 : 0) + (made[1].valid ? 1 : 0);
            if (nFree >= need) {
                engine.setHands(made[0].before);
                for (int i = 0; i < 2; ++i) {
                    if (!made[i].valid) continue;
                    if (i == 1) made[1].before = engine.hands();
                    engine.render(made[i].plan, scratch);
                    if (made[i].end > at) publish(made[i].before.perf.pedalDown);
                }
                lastHash = h;
                sinceRewrite = 0;
            }
        }
    }

    // ======================================================================
    // the scheduler
    // ======================================================================

    void releaseBlock(int b) { freed.push(b); }

    void dropSlot(lusor::Slot& s) {
        if (s.block >= 0) releaseBlock(s.block);
        s.block = -1;
    }

    void allOff() {
        for (int c = 0; c < kMaxPoly; ++c) {
            if (chans[c].gate || chans[c].pending > 0) chans[c].offFrame = frame;
            chans[c].gate = false;
            chans[c].pending = 0;
        }
        pedal = false;
    }

    void writeControls(float sampleRate) {
        (void)sampleRate;
        // The stepped ones: 10 V on a jack is the knob's whole travel, so a
        // step is 10 V over one less than the number of positions.
        int writing = clamp((int)std::round(params[WRITING_PARAM].getValue() +
                                            inputs[WRITING_INPUT].getVoltage() * 0.1f * (lusor::kWritingCount - 1)),
                            0, lusor::kWritingCount - 1);
        int performer = clamp((int)std::round(params[PERFORM_PARAM].getValue() +
                                              inputs[PERFORM_INPUT].getVoltage() * 0.1f * (lusor::kPerformerCount - 1)),
                              0, lusor::kPerformerCount - 1);
        int root = (int)std::round(params[ROOT_PARAM].getValue()) +
                   (int)std::round(inputs[ROOT_INPUT].getVoltage() * 12.f);
        root = ((root % 12) + 12) % 12;
        // A gate on SCALE gives the scale the switch does not.
        bool major = params[SCALE_PARAM].getValue() > 0.5f;
        if (inputs[SCALE_INPUT].getVoltage() >= 1.f) major = !major;
        int scale = major ? lusor::SCALE_MAJOR : lusor::SCALE_MINOR;
        int keyMode = clamp((int)std::round(params[KEYMODE_PARAM].getValue() +
                                            inputs[KEYMODE_INPUT].getVoltage() * 0.2f), 0, 2);
        ctlInt[0].store(writing, std::memory_order_relaxed);
        ctlInt[1].store(performer, std::memory_order_relaxed);
        ctlInt[2].store(root, std::memory_order_relaxed);
        ctlInt[3].store(scale, std::memory_order_relaxed);
        ctlInt[4].store(keyMode, std::memory_order_relaxed);
        shownWriting = writing;
        shownPerformer = performer;
        shownRoot = root;
        shownScale = scale;
        shownKeyMode = keyMode;
        // A CV adds to its knob: 10 V is the knob's whole travel.
        ctlFloat[0].store(clamp(params[DENSITY_PARAM].getValue() + inputs[DENSITY_INPUT].getVoltage() * 0.1f, 0.f, 1.f), std::memory_order_relaxed);
        ctlFloat[1].store(clamp(params[ENERGY_PARAM].getValue() + inputs[ENERGY_INPUT].getVoltage() * 0.1f, 0.f, 1.f), std::memory_order_relaxed);
        ctlFloat[2].store(clamp(params[VARIATION_PARAM].getValue() + inputs[VARIATION_INPUT].getVoltage() * 0.1f, 0.f, 1.f), std::memory_order_relaxed);
        ctlFloat[3].store(clamp(params[REGISTER_PARAM].getValue() + inputs[REGISTER_INPUT].getVoltage() * 0.1f, 0.f, 1.f), std::memory_order_relaxed);
        ctlFloat[4].store(clamp(params[BALANCE_PARAM].getValue() + inputs[BALANCE_INPUT].getVoltage() * 0.1f, 0.f, 1.f), std::memory_order_relaxed);
        ctlFloat[5].store(clamp(params[RUBATO_PARAM].getValue() + inputs[RUBATO_INPUT].getVoltage() * 0.1f, 0.f, 1.f), std::memory_order_relaxed);
        ctlFloat[6].store(clamp(params[ARTIC_PARAM].getValue() + inputs[ARTIC_INPUT].getVoltage() * 0.1f, 0.f, 1.f), std::memory_order_relaxed);
        ctlFloat[7].store(clamp(params[CHROMA_PARAM].getValue() + inputs[CHROMA_INPUT].getVoltage() * 0.1f, 0.f, 1.f), std::memory_order_relaxed);
        ctlFloat[8].store(clamp(params[PHRASE_PARAM].getValue() + inputs[PHRASE_INPUT].getVoltage() * 0.1f, 0.f, 1.f), std::memory_order_relaxed);
        ctlFloat[9].store(bpmNow, std::memory_order_relaxed);
        posShared.store(pos, std::memory_order_relaxed);
        // The four the scheduler applies itself, as each note is struck.
        energyNow = ctlFloat[1].load(std::memory_order_relaxed);
        balanceNow = ctlFloat[4].load(std::memory_order_relaxed);
        articNow = ctlFloat[6].load(std::memory_order_relaxed);
        float rub = ctlFloat[5].load(std::memory_order_relaxed);
        if (rub != rubatoNow) {
            rubatoNow = rub;
            for (int i = 0; i < lusor::kSlots; ++i) {
                if (slots[i].block < 0) continue;
                lusor::setRubato(blocks[slots[i].block].map, rubatoNow);
                slots[i].noteFor = slots[i].pedFor = -1;
            }
        }
    }

    // Everything stops and the piece starts over from the seed. Every gate
    // is low and the pedal up from this sample on.
    void doReset(float sampleRate) {
        allOff();
        for (int i = 0; i < lusor::kSlots; ++i) dropSlot(slots[i]);
        pos = 0.0;
        curPhrase = 0;
        curEnd = 1e300;
        pulseIdx = -1;
        nIntervals = intervalAt = 0;
        meanInterval = 0.0;
        clockStopped = false;
        sincePulse = 0;
        eopPulse.reset();
        writeControls(sampleRate);
        seedShared.store(lastSeed);
        ++epoch;
        if (epoch == 0) epoch = 1;
        epochReq.store(epoch, std::memory_order_release);
    }

    // A new block from the worker: the first version of a phrase, or a
    // rewrite of one that is waiting or playing.
    void takeBlock(int b) {
        lusor::Block& k = blocks[b];
        if (k.epoch != epoch || k.phrase < curPhrase) {
            releaseBlock(b);
            return;
        }
        lusor::Slot* old = nullptr;
        lusor::Slot* empty = nullptr;
        for (int i = 0; i < lusor::kSlots; ++i) {
            lusor::Slot& s = slots[i];
            if (s.block < 0) {
                if (!empty) empty = &s;
            } else if (blocks[s.block].phrase == k.phrase && s.to >= lusor::kFar) {
                old = &s;
            }
        }
        float from = -lusor::kFar;
        if (old) {
            double rel = pos - k.start;
            if (rel >= -0.1) {
                // Playing already: the new version takes over at the next
                // bar line that is at least a quarter of a beat away.
                from = (float)((std::floor((rel + 0.25) / k.beatsPerBar) + 1.0) * k.beatsPerBar);
                if (from >= k.length - 1e-3f) {
                    releaseBlock(b);
                    return;
                }
            }
            if (old->from >= from) {
                // The old version had not started either: it is not needed.
                dropSlot(*old);
                empty = old;
            } else if (empty) {
                old->to = from;
            }
        }
        if (!empty) {
            releaseBlock(b);
            return;
        }
        lusor::Slot& s = *empty;
        s.block = b;
        s.from = from;
        s.to = lusor::kFar;
        s.note = 0;
        s.ped = 0;
        s.pedSync = false;
        s.noteFor = s.pedFor = -1;
        lusor::setRubato(k.map, rubatoNow);
        if (from > -lusor::kFar) {
            // Where the pedal stands in the new version at the changeover.
            bool down = k.pedalBefore;
            while (s.ped < k.nPedal && k.pedal[s.ped].t < from) down = k.pedal[s.ped++].down != 0;
            s.pedAt = down;
            s.pedSync = true;
        }
        if (k.phrase == curPhrase) curEnd = k.start + (double)k.length;
    }

    // Strike a note: a channel, its pitch and velocity now, its gate a
    // sample later, or a millisecond later if that channel's gate was high
    // within the last millisecond, so whatever is listening sees it fall.
    void noteOn(int pitch, int vel, double off, int gap) {
        int ch = -1;
        // The same key again goes to the channel that holds it.
        for (int c = 0; c < poly; ++c)
            if (chans[c].pitch == pitch && (chans[c].gate || chans[c].pending > 0)) ch = c;
        if (ch < 0) {
            // A free channel, the one that has been silent longest, so a
            // voice's release is cut as late as possible.
            int64_t oldest = INT64_MAX;
            for (int c = 0; c < poly; ++c) {
                if (chans[c].gate || chans[c].pending > 0) continue;
                if (chans[c].offFrame < oldest) {
                    oldest = chans[c].offFrame;
                    ch = c;
                }
            }
        }
        if (ch < 0) {
            // None free: the note that has been down longest gives way.
            int64_t oldest = INT64_MAX;
            for (int c = 0; c < poly; ++c)
                if (chans[c].onFrame < oldest) {
                    oldest = chans[c].onFrame;
                    ch = c;
                }
        }
        lusor::Channel& c = chans[ch];
        int wait = 1;
        if (c.gate || c.pending > 0) {
            c.gate = false;
            c.offFrame = frame;
            wait = gap;
        } else if (frame - c.offFrame < gap) {
            wait = gap - (int)(frame - c.offFrame);
        }
        c.pending = wait < 1 ? 1 : wait;
        c.pitch = pitch;
        c.pitchV = (float)(pitch - 60) / 12.f;
        c.velV = (float)vel * (10.f / 127.f);
        c.off = off;
    }

    void process(const ProcessArgs& args) override {
        ++frame;
        const int gap = std::max(2, (int)(args.sampleRate * 0.001f));

        // ---- buttons, jacks, seed
        int seed = clamp((int)std::round(params[SEED_PARAM].getValue()), 1, 99);
        bool rb = params[RESET_PARAM].getValue() > 0.5f;
        bool rh = inputs[RESET_INPUT].getVoltage() >= 1.f;
        bool reset = (rb && !resetButton) || (rh && !resetHigh) || seed != lastSeed || !started;
        resetButton = rb;
        resetHigh = rh;
        // TEMPO's jack is 1 V/oct around the knob: +1 V is twice as fast.
        bpmNow = params[TEMPO_PARAM].getValue();
        if (inputs[TEMPO_INPUT].isConnected())
            bpmNow = clamp(bpmNow * dsp::exp2_taylor5(clamp(inputs[TEMPO_INPUT].getVoltage(), -5.f, 5.f)), 10.f, 600.f);
        const bool external = inputs[CLOCK_INPUT].isConnected();
        if (external && meanInterval > 0.0)
            bpmNow = clamp((float)(60.0 * args.sampleRate / (meanInterval * ppqn)), 10.f, 600.f);
        if (reset) {
            lastSeed = seed;
            started = true;
            doReset(args.sampleRate);
        }
        bool run = inputs[RUN_INPUT].isConnected() ? inputs[RUN_INPUT].getVoltage() >= 1.f
                                                   : params[RUN_PARAM].getValue() > 0.5f;
        if (run) {
            running = true;
            stopping = false;
        } else if (running && !stopping) {
            if (runOff != 0 && curEnd < 1e299) {
                // Which phrase is the last: the one under way, or the one after
                // it when this one ends on a question and the option says so.
                stopping = true;
                stopAfter = curPhrase;
                if (runOff == 2)
                    for (int i = 0; i < lusor::kSlots; ++i)
                        if (slots[i].block >= 0 && blocks[slots[i].block].phrase == curPhrase
                            && blocks[slots[i].block].cadence == lusor::CAD_HALF)
                            stopAfter = curPhrase + 1;
            } else {
                allOff();
                running = false;
            }
        }

        if (++division >= 16) {
            division = 0;
            writeControls(args.sampleRate);
            if (lusor::inlineWorker) workerStep();
            lights[RUN_LIGHT].setBrightness(!running ? 0.f : stopping ? 0.3f : 1.f);
        }

        // ---- blocks from the worker
        int b;
        while (ready.pop(b)) takeBlock(b);

        // ---- what beat it is
        bool haveFirst = curPhrase > 0 || curEnd < 1e299;
        if (external != wasExternal || ppqn != lastPpqn) {
            // The cable went in or came out, or the pulses mean something
            // else now: the position carries on, and a clock just patched
            // counts from its first pulse. Until that pulse nothing sounds,
            // so nothing is left down either.
            if (external) allOff();
            pulseIdx = -1;
            nIntervals = intervalAt = 0;
            meanInterval = 0.0;
            clockStopped = false;
            wasExternal = external;
            lastPpqn = ppqn;
        }
        if (external) {
            bool high = inputs[CLOCK_INPUT].getVoltage() >= (clockHigh ? 0.5f : 1.f);
            bool edge = high && !clockHigh;
            clockHigh = high;
            ++sincePulse;
            if (edge && running && haveFirst) {
                if (pulseIdx < 0) {
                    // The first pulse is the next place on the pulse grid.
                    pulseBase = std::ceil(pos * ppqn - 1e-6) / ppqn;
                    pulseIdx = 0;
                } else if (clockStopped) {
                    // The clock is back: the pause is not a tempo.
                    nIntervals = intervalAt = 0;
                    meanInterval = 0.0;
                    ++pulseIdx;
                } else {
                    intervals[intervalAt] = (float)sincePulse;
                    intervalAt = (intervalAt + 1) % 8;
                    if (nIntervals < 8) ++nIntervals;
                    double sum = 0.0;
                    for (int i = 0; i < nIntervals; ++i) sum += intervals[i];
                    meanInterval = sum / nIntervals;
                    ++pulseIdx;
                }
                pos = pulseBase + (double)pulseIdx / ppqn;
                sincePulse = 0;
                clockStopped = false;
            } else if (running && pulseIdx >= 0 && !clockStopped) {
                // Between pulses: at the tempo of the last intervals, and
                // never as far as the next pulse, which only the pulse may
                // reach. That is what puts a phrase boundary on its pulse.
                double inc = meanInterval > 0.0 ? 1.0 / (meanInterval * ppqn)
                                                : (double)bpmNow / (60.0 * args.sampleRate);
                double limit = pulseBase + (double)(pulseIdx + 1) / ppqn - 1e-9;
                pos = std::min(pos + inc, limit);
                // No pulse for twice as long as the last one took: the clock
                // has stopped, and no key stays down waiting for it.
                double patience = meanInterval > 0.0 ? 2.0 * meanInterval + 0.05 * args.sampleRate
                                                     : 2.0 * args.sampleRate;
                if ((double)sincePulse > patience) {
                    clockStopped = true;
                    allOff();
                }
            }
        } else if (running && haveFirst) {
            pos += (double)bpmNow / (60.0 * args.sampleRate);
        }

        // ---- gates. Before the notes of this sample are struck, so a note
        // struck now has its pitch and velocity on the jacks one sample
        // before its gate.
        for (int c = 0; c < kMaxPoly; ++c) {
            lusor::Channel& ch = chans[c];
            if (ch.pending > 0) {
                if (--ch.pending == 0) {
                    ch.gate = true;
                    ch.onFrame = frame;
                }
            } else if (ch.gate && pos >= ch.off && frame - ch.onFrame >= gap) {
                ch.gate = false;
                ch.offFrame = frame;
            }
        }

        // ---- play what the position has reached
        const bool sounding = running && !(external && (pulseIdx < 0 || clockStopped));
        if (sounding) {
            for (int i = 0; i < lusor::kSlots; ++i) {
                lusor::Slot& s = slots[i];
                if (s.block < 0) continue;
                const lusor::Block& k = blocks[s.block];
                // Past the phrase the stop falls after, nothing is struck: a
                // melody note may lead its phrase by a few hundredths of a
                // beat, and would sound as a click cut off by the stop.
                if (stopping && k.phrase > stopAfter) continue;
                const double rel = pos - k.start;
                if (s.pedSync && rel >= s.from) {
                    pedal = s.pedAt;
                    s.pedSync = false;
                }
                while (s.note < k.nNotes) {
                    const lusor::NoteEv& e = k.notes[s.note];
                    lusor::Played q;
                    q.nominal = k.start + (double)e.nominal;
                    q.micro = e.micro;
                    if (s.noteFor != s.note) {
                        s.noteOn = (float)(lusor::playedOn(q, k.map) - k.start);
                        s.noteFor = s.note;
                    }
                    if (s.noteOn > rel) break;
                    ++s.note;
                    // Its bar belongs to this version, and it is not so late
                    // that striking it now would be a mistake.
                    if (e.nominal < s.from || e.nominal >= s.to || s.noteOn < rel - 0.25) continue;
                    // BALANCE all the way over rests a hand from this note
                    // on; the worker stops writing it at the next bar line.
                    if (e.right ? balanceNow < 0.08f : balanceNow > 0.92f) continue;
                    q.hand = e.right ? lusor::HAND_RIGHT : lusor::HAND_LEFT;
                    q.dur = e.dur;
                    q.lenMul = e.lenMul;
                    q.lenGap = e.lenGap;
                    q.joined = e.joined != 0;
                    q.velBase = e.velBase;
                    q.velSlope = e.velSlope;
                    const double on = k.start + (double)s.noteOn;
                    const double off = lusor::playedOff(q, k.map, lusor::touchOf(articNow, k.legato), on);
                    noteOn(e.pitch, lusor::playedVel(q, energyNow, balanceNow), off, gap);
                }
                while (s.ped < k.nPedal) {
                    const lusor::PedalEv& e = k.pedal[s.ped];
                    if (s.pedFor != s.ped) {
                        s.pedOn = e.plain ? e.offs
                                          : (float)(lusor::warpBeat(k.map, k.start + (double)e.nominal) - k.start) + e.offs;
                        s.pedFor = s.ped;
                    }
                    if (s.pedOn > rel) break;
                    ++s.ped;
                    if (e.t < s.to) pedal = e.down != 0;
                }
                if (rel >= (double)std::min(k.length, s.to) + 1.0) dropSlot(s);
            }
            if (pos >= curEnd) {
                eopPulse.trigger(1e-3f);
                if (stopping && curPhrase >= stopAfter) {
                    stopping = false;
                    running = false;
                    allOff();
                }
                ++curPhrase;
                curEnd = 1e300;
                for (int i = 0; i < lusor::kSlots; ++i)
                    if (slots[i].block >= 0 && blocks[slots[i].block].phrase == curPhrase)
                        curEnd = blocks[slots[i].block].start + (double)blocks[slots[i].block].length;
            }
        }

        outputs[VOCT_OUTPUT].setChannels(poly);
        outputs[GATE_OUTPUT].setChannels(poly);
        outputs[VEL_OUTPUT].setChannels(poly);
        for (int c = 0; c < poly; ++c) {
            outputs[VOCT_OUTPUT].setVoltage(chans[c].pitchV, c);
            outputs[VEL_OUTPUT].setVoltage(chans[c].velV, c);
            outputs[GATE_OUTPUT].setVoltage(chans[c].gate ? 10.f : 0.f, c);
        }
        outputs[SUSTAIN_OUTPUT].setVoltage(pedal ? 10.f : 0.f);
        outputs[EOP_OUTPUT].setVoltage(eopPulse.process(args.sampleTime) ? 10.f : 0.f);
    }

    void onReset() override {
        ppqn = 1;
        poly = 16;
        runOff = 0;
        started = false;
    }

    json_t* dataToJson() override {
        json_t* root = json_object();
        json_object_set_new(root, "ppqn", json_integer(ppqn));
        json_object_set_new(root, "poly", json_integer(poly));
        json_object_set_new(root, "runOff", json_integer(runOff));
        return root;
    }

    void dataFromJson(json_t* root) override {
        json_t* j = json_object_get(root, "ppqn");
        if (j) {
            int v = (int)json_integer_value(j);
            if (v == 1 || v == 2 || v == 4 || v == 24 || v == 48) ppqn = v;
        }
        j = json_object_get(root, "poly");
        if (j) poly = clamp((int)json_integer_value(j), 1, kMaxPoly);
        j = json_object_get(root, "runOff");
        if (j) runOff = clamp((int)json_integer_value(j), 0, 2);
    }
};

// The style of writing, how it is played and the key, in words: the three
// stepped knobs have no scale printed round them.
struct LusorDisplay : TransparentWidget {
    Lusor* module = nullptr;

    void draw(const DrawArgs& args) override {
        nvgBeginPath(args.vg);
        nvgRoundedRect(args.vg, 0.f, 0.f, box.size.x, box.size.y, 2.f);
        nvgFillColor(args.vg, nvgRGB(0x11, 0x11, 0x11));
        nvgFill(args.vg);
        nvgStrokeColor(args.vg, nvgRGB(0x55, 0x55, 0x55));
        nvgStrokeWidth(args.vg, 0.8f);
        nvgStroke(args.vg);
    }

    void drawLayer(const DrawArgs& args, int layer) override {
        if (layer != 1) return;
        std::shared_ptr<Font> font = APP->window->loadFont(asset::system("res/fonts/ShareTechMono-Regular.ttf"));
        if (!font) return;
        int wi = module ? module->shownWriting : 1;
        int pi = module ? module->shownPerformer : 1;
        int root = module ? module->shownRoot : 0;
        int scale = module ? module->shownScale : lusor::SCALE_MAJOR;
        int km = module ? module->shownKeyMode : 0;
        static const char* notes[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
        static const char* modes[3] = {"strict", "harmonic", "free"};
        const lusor::Writing& w = lusor::kWritings[wi];
        std::string top = std::string(w.name) + " / " + lusor::kPerformers[pi].name;
        std::string bottom = std::string(notes[root]) + " " +
                             lusor::modeName(w.modes[scale == lusor::SCALE_MINOR ? 1 : 0], scale) + ", " + modes[km];
        nvgFontFaceId(args.vg, font->handle);
        nvgFontSize(args.vg, 11.f);
        nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
        nvgFillColor(args.vg, nvgRGB(0xff, 0xd5, 0x00));
        nvgText(args.vg, box.size.x * 0.5f, box.size.y * 0.30f, top.c_str(), NULL);
        nvgFillColor(args.vg, nvgRGB(0xe5, 0xe5, 0xe5));
        nvgText(args.vg, box.size.x * 0.5f, box.size.y * 0.72f, bottom.c_str(), NULL);
    }
};

struct LusorWidget : ModuleWidget {
    LusorWidget(Lusor* module) {
        setModule(module);
        setPanel(createPanel(asset::plugin(pluginInstance, "res/lusor.svg")));

        // The display is drawn in code and the panel audit cannot see it:
        // it takes the band from y = 9.5 to 18.5 mm, between the screws.
        LusorDisplay* display = new LusorDisplay;
        display->module = module;
        display->box.pos = mm2px(Vec(9.f, 9.5f));
        display->box.size = mm2px(Vec(63.28f, 9.f));
        addChild(display);

// @layout:begin lusor 81.28 128.5
// @elem SCREW_TL ScrewSilver 3.5 screw "" 0.0
// @elem SCREW_TR ScrewSilver 3.5 screw "" 0.0
// @elem SCREW_BL ScrewSilver 3.5 screw "" 0.0
// @elem SCREW_BR ScrewSilver 3.5 screw "" 0.0
// @elem WRITING_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem WRITING_INPUT PJ301MPort 4.01 input "" 0.0
// @elem PERFORM_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem PERFORM_INPUT PJ301MPort 4.01 input "" 0.0
// @elem ROOT_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem ROOT_INPUT PJ301MPort 4.01 input "" 0.0
// @elem SCALE_PARAM CKSS 2.3 param "" 0.0
// @elem SCALE_INPUT PJ301MPort 4.01 input "" 0.0
// @elem KEYMODE_PARAM CKSSThree 2.3 param "" 0.0
// @elem KEYMODE_INPUT PJ301MPort 4.01 input "" 0.0
// @elem PHRASE_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem PHRASE_INPUT PJ301MPort 4.01 input "" 0.0
// @elem DENSITY_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem DENSITY_INPUT PJ301MPort 4.01 input "" 0.0
// @elem ENERGY_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem ENERGY_INPUT PJ301MPort 4.01 input "" 0.0
// @elem VARIATION_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem VARIATION_INPUT PJ301MPort 4.01 input "" 0.0
// @elem REGISTER_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem REGISTER_INPUT PJ301MPort 4.01 input "" 0.0
// @elem BALANCE_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem BALANCE_INPUT PJ301MPort 4.01 input "" 0.0
// @elem TEMPO_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem TEMPO_INPUT PJ301MPort 4.01 input "" 0.0
// @elem RUBATO_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem RUBATO_INPUT PJ301MPort 4.01 input "" 0.0
// @elem ARTIC_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem ARTIC_INPUT PJ301MPort 4.01 input "" 0.0
// @elem CHROMA_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem CHROMA_INPUT PJ301MPort 4.01 input "" 0.0
// @elem SEED_PARAM Trimpot 3.03 param "" 0.0
// @elem RUN_PARAM VCVLightLatch 3.05 param "" 0.0 light=RUN_LIGHT
// @elem RESET_PARAM TL1105 2.6 param "" 0.0
// @elem CLOCK_INPUT PJ301MPort 4.01 input "" 0.0
// @elem RUN_INPUT PJ301MPort 4.01 input "" 0.0
// @elem RESET_INPUT PJ301MPort 4.01 input "" 0.0
// @elem VOCT_OUTPUT PJ301MPort 4.01 output "" 0.0
// @elem GATE_OUTPUT PJ301MPort 4.01 output "" 0.0
// @elem VEL_OUTPUT PJ301MPort 4.01 output "" 0.0
// @elem SUSTAIN_OUTPUT PJ301MPort 4.01 output "" 0.0
// @elem EOP_OUTPUT PJ301MPort 4.01 output "" 0.0
// @elem LABEL_WRITING label 0.0 label "style" 0.0 9.64 33.50 size=2
// @elem LABEL_PERFORM label 0.0 label "play" 0.0 22.04 33.50 size=2
// @elem LABEL_ROOT label 0.0 label "root" 0.0 34.44 33.50 size=2
// @elem LABEL_SCALE label 0.0 label "scale" 0.0 46.84 33.50 size=2
// @elem LABEL_KEYMODE label 0.0 label "key" 0.0 59.24 33.50 size=2
// @elem LABEL_PHRASE label 0.0 label "phrase" 0.0 71.64 33.50 size=2
// @elem LABEL_DENSITY label 0.0 label "dens" 0.0 9.64 59.00 size=2
// @elem LABEL_ENERGY label 0.0 label "energy" 0.0 22.04 59.00 size=2
// @elem LABEL_VARIATION label 0.0 label "vary" 0.0 34.44 59.00 size=2
// @elem LABEL_REGISTER label 0.0 label "reg" 0.0 46.84 59.00 size=2
// @elem LABEL_BALANCE label 0.0 label "bal" 0.0 59.24 59.00 size=2
// @elem LABEL_TEMPO label 0.0 label "tempo" 0.0 71.64 59.00 size=2
// @elem LABEL_RUBATO label 0.0 label "rubato" 0.0 9.64 84.50 size=2
// @elem LABEL_ARTIC label 0.0 label "artic" 0.0 22.04 84.50 size=2
// @elem LABEL_CHROMA label 0.0 label "chrom" 0.0 34.44 84.50 size=2
// @elem LABEL_SEED label 0.0 label "seed" 0.0 46.84 84.50 size=2
// @elem LABEL_RUN label 0.0 label "run" 0.0 59.24 84.50 size=2
// @elem LABEL_RESET label 0.0 label "rst" 0.0 71.64 84.50 size=2
// @elem LABEL_CLOCKIN label 0.0 label "clock" 0.0 46.84 98.00 size=2
// @elem BOX_OUT panel_box 7.0 box "" 0.0 40.64 107.00 box=63x14
// @elem LABEL_VOCT label 0.0 label "v/oct" 0.0 15.84 112.50 size=2
// @elem LABEL_GATE label 0.0 label "gate" 0.0 28.24 112.50 size=2
// @elem LABEL_VEL label 0.0 label "vel" 0.0 40.64 112.50 size=2
// @elem LABEL_SUSTAIN label 0.0 label "sust" 0.0 53.04 112.50 size=2
// @elem LABEL_EOP label 0.0 label "eop" 0.0 65.44 112.50 size=2
// @elem LOGO forsitan_logo 0.0 logo "" 0.0 40.64 122.50

        addChild(createWidget<ScrewSilver>(mm2px(Vec(2.54f, 0.00f)))); // SCREW_TL
        addChild(createWidget<ScrewSilver>(mm2px(Vec(73.66f, 0.00f)))); // SCREW_TR
        addChild(createWidget<ScrewSilver>(mm2px(Vec(2.54f, 123.42f)))); // SCREW_BL
        addChild(createWidget<ScrewSilver>(mm2px(Vec(73.66f, 123.42f)))); // SCREW_BR
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(9.64f, 25.00f)), module, Lusor::WRITING_PARAM));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(9.64f, 39.50f)), module, Lusor::WRITING_INPUT));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(22.04f, 25.00f)), module, Lusor::PERFORM_PARAM));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(22.04f, 39.50f)), module, Lusor::PERFORM_INPUT));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(34.44f, 25.00f)), module, Lusor::ROOT_PARAM));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(34.44f, 39.50f)), module, Lusor::ROOT_INPUT));
        addParam(createParamCentered<CKSS>(mm2px(Vec(46.84f, 25.00f)), module, Lusor::SCALE_PARAM));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(46.84f, 39.50f)), module, Lusor::SCALE_INPUT));
        addParam(createParamCentered<CKSSThree>(mm2px(Vec(59.24f, 25.00f)), module, Lusor::KEYMODE_PARAM));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(59.24f, 39.50f)), module, Lusor::KEYMODE_INPUT));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(71.64f, 25.00f)), module, Lusor::PHRASE_PARAM));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(71.64f, 39.50f)), module, Lusor::PHRASE_INPUT));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(9.64f, 50.50f)), module, Lusor::DENSITY_PARAM));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(9.64f, 65.00f)), module, Lusor::DENSITY_INPUT));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(22.04f, 50.50f)), module, Lusor::ENERGY_PARAM));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(22.04f, 65.00f)), module, Lusor::ENERGY_INPUT));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(34.44f, 50.50f)), module, Lusor::VARIATION_PARAM));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(34.44f, 65.00f)), module, Lusor::VARIATION_INPUT));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(46.84f, 50.50f)), module, Lusor::REGISTER_PARAM));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(46.84f, 65.00f)), module, Lusor::REGISTER_INPUT));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(59.24f, 50.50f)), module, Lusor::BALANCE_PARAM));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(59.24f, 65.00f)), module, Lusor::BALANCE_INPUT));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(71.64f, 50.50f)), module, Lusor::TEMPO_PARAM));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(71.64f, 65.00f)), module, Lusor::TEMPO_INPUT));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(9.64f, 76.00f)), module, Lusor::RUBATO_PARAM));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(9.64f, 90.50f)), module, Lusor::RUBATO_INPUT));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(22.04f, 76.00f)), module, Lusor::ARTIC_PARAM));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(22.04f, 90.50f)), module, Lusor::ARTIC_INPUT));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(34.44f, 76.00f)), module, Lusor::CHROMA_PARAM));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(34.44f, 90.50f)), module, Lusor::CHROMA_INPUT));
        addParam(createParamCentered<Trimpot>(mm2px(Vec(46.84f, 76.00f)), module, Lusor::SEED_PARAM));
        addParam(createLightParamCentered<VCVLightLatch<MediumSimpleLight<WhiteLight>>>(mm2px(Vec(59.24f, 76.00f)), module, Lusor::RUN_PARAM, Lusor::RUN_LIGHT));
        addParam(createParamCentered<TL1105>(mm2px(Vec(71.64f, 76.00f)), module, Lusor::RESET_PARAM));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(46.84f, 90.50f)), module, Lusor::CLOCK_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(59.24f, 90.50f)), module, Lusor::RUN_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(71.64f, 90.50f)), module, Lusor::RESET_INPUT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(15.84f, 105.00f)), module, Lusor::VOCT_OUTPUT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(28.24f, 105.00f)), module, Lusor::GATE_OUTPUT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(40.64f, 105.00f)), module, Lusor::VEL_OUTPUT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(53.04f, 105.00f)), module, Lusor::SUSTAIN_OUTPUT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(65.44f, 105.00f)), module, Lusor::EOP_OUTPUT));
        // @layout:end
    }

    void appendContextMenu(Menu* menu) override {
        Lusor* m = dynamic_cast<Lusor*>(module);
        if (!m) return;
        menu->addChild(new MenuSeparator);
        static const int ppqns[5] = {1, 2, 4, 24, 48};
        menu->addChild(createIndexSubmenuItem("Clock input",
            {"1 pulse a beat", "2 pulses a beat", "4 pulses a beat", "24 pulses a beat", "48 pulses a beat"},
            [m]() {
                for (int i = 0; i < 5; ++i)
                    if (ppqns[i] == m->ppqn) return i;
                return 0;
            },
            [m](int i) { m->ppqn = ppqns[i]; }));
        static const int polys[4] = {4, 8, 12, 16};
        menu->addChild(createIndexSubmenuItem("Polyphony",
            {"4 channels", "8 channels", "12 channels", "16 channels"},
            [m]() {
                for (int i = 0; i < 4; ++i)
                    if (polys[i] == m->poly) return i;
                return 3;
            },
            [m](int i) { m->poly = polys[i]; }));
        menu->addChild(createIndexSubmenuItem("When run goes off",
            {"Stop at once", "Finish the current phrase", "Finish at the answering phrase"},
            [m]() { return m->runOff; },
            [m](int i) { m->runOff = i; }));
    }
};

Model* modelLusor = createModel<Lusor, LusorWidget>("lusor");
