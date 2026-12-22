// fides - a physically modelled piano.
//
// The engine is in src/fides/: 88 keys as string states that sleep when
// silent, a hammer simulated per key and velocity when the instrument is
// built, dampers, the pedal, sympathetic resonance, and the soundboard as a
// convolution. This file is the Rack side: polyphonic V/oct, gate and
// velocity in, the pedal, two outputs.
//
// Building an instrument takes a few seconds (the hammers of 88 keys at 24
// velocities are simulated), so it happens on a worker thread, started with
// the module and woken at every change of sample rate. The audio thread
// only swaps pointers with it: it takes a finished instrument, hands the
// old one back, and never allocates or frees.
#include "forsitan.hpp"

#include <atomic>
#include <condition_variable>
#include <mutex>
#include <thread>

#include "fides/piano.hpp"

namespace {

// NOISE: linear up to the fitted level at noon (100%), then exponential to
// five times it (+14 dB) at the top. The fitted knock sits some 30 dB under
// the note in most of the range, so a linear 0 to 200% was barely heard; the
// upper half is there to exaggerate it. Five, not more: the top key struck as
// hard as it goes peaks at 8.3 V there (smoke_fides noise_top_bounded), and
// eight times reached the 12 V clamp.
const float kNoiseTop = 5.f;
float noiseGain(float v) { return v <= 1.f ? v : std::pow(kNoiseTop, v - 1.f); }
float noiseKnob(float g) {
    if (g <= 1.f) return std::max(0.f, g);
    return std::min(2.f, 1.f + std::log(g) / std::log(kNoiseTop));
}

struct NoiseQuantity : ParamQuantity {
    float getDisplayValue() override { return std::round(noiseGain(getValue()) * 1000.f) / 10.f; }
    void setDisplayValue(float pct) override { setValue(noiseKnob(pct / 100.f)); }
};

} // namespace

struct Fides : Module {
    enum ParamId {
        DYNAMICS_PARAM,
        NOISE_PARAM,
        RELEASE_PARAM,
        RESONANCE_PARAM,
        LEVEL_PARAM,
        PEDAL_PARAM,
        BRIGHT_PARAM,
        PARAMS_LEN
    };
    enum InputId {
        VOCT_INPUT,
        GATE_INPUT,
        VEL_INPUT,
        SUSTAIN_INPUT,
        INPUTS_LEN
    };
    enum OutputId {
        L_OUTPUT,
        R_OUTPUT,
        OUTPUTS_LEN
    };
    enum LightId {
        L_LIGHT,
        R_LIGHT,
        PEDAL_LIGHT,
        LIGHTS_LEN
    };

    // A forte note alone peaks near 1 in the engine's units and played music
    // near 10, an eight-note fortissimo chord near 20. At LEVEL 100% one unit
    // is this many volts: music peaks around 4 V and that chord stays under
    // the 12 V the outputs are held to.
    static constexpr float kVoltsPerUnit = 0.4f;

    // audio thread
    fides::Piano* piano = nullptr;
    bool gateHigh[16] = {};
    int keyOf[16] = {};        // the key a channel holds down, -1 for none
    int pendingKey[16] = {};
    float centsOf[16] = {};    // how far off its key's own pitch the channel plays it
    int settle[16] = {};
    static const int kSettle = 2;
    float pedalAmount = 0.f;
    bool pedalButton = false;
    int ctl = 0;
    float levelGain = 1.f, dynamics = 1.f;
    float lightL = 0.f, lightR = 0.f, wait = 0.f;

    // shared with the worker
    std::atomic<fides::Piano*> pending{nullptr};
    std::atomic<fides::Piano*> trash{nullptr};
    // Which hammer hardnesses the instrument in `pending` or in use has (bits):
    // the profile's own at once, the softer and harder ones as the worker
    // finishes them, so BRIGHTNESS reaches further as they arrive.
    std::atomic<int> hardMask{0};
    std::atomic<bool> stale{true};      // what the audio thread holds was built for another sample rate
    std::thread worker;
    std::mutex mutex;
    std::condition_variable wake;
    double wantRate = 0;
    bool quit = false;
    std::string dir;

    Fides() {
        config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
        configParam(DYNAMICS_PARAM, 0.f, 2.f, 1.f, "Dynamics", "%", 0.f, 100.f);
        configParam<NoiseQuantity>(NOISE_PARAM, 0.f, 2.f, 1.f, "Strike noise", "%");
        configParam(RELEASE_PARAM, -2.f, 2.f, 0.f, "Damper strength", "x", 2.f, 1.f);
        configParam(RESONANCE_PARAM, 0.f, 2.f, 1.f, "Sympathetic resonance", "%", 0.f, 100.f);
        configParam(LEVEL_PARAM, 0.f, 2.f, 1.f, "Level", "%", 0.f, 100.f);
        configParam(BRIGHT_PARAM, -1.f, 1.f, 0.f, "Brightness (hammer hardness)", "%", 0.f, 100.f);
        configSwitch(PEDAL_PARAM, 0.f, 1.f, 0.f, "Sustain pedal", {"Up", "Down"});
        configInput(VOCT_INPUT, "V/oct (polyphonic; between the keys retunes the strings)");
        configInput(GATE_INPUT, "Gate (polyphonic)");
        configInput(VEL_INPUT, "Velocity, 0 to 10 V (polyphonic)");
        configInput(SUSTAIN_INPUT, "Sustain pedal (gate, or 0 to 5 V for a half pedal)");
        configOutput(L_OUTPUT, "Left");
        configOutput(R_OUTPUT, "Right");
        // (the offline harness has no plugin: it runs beside the sources)
        dir = pluginInstance ? asset::plugin(pluginInstance, "res/fides") : std::string("../res/fides");
        worker = std::thread([this] { run(); });
    }

    ~Fides() {
        {
            std::lock_guard<std::mutex> lock(mutex);
            quit = true;
        }
        wake.notify_one();
        if (worker.joinable()) worker.join();
        delete piano;
        delete pending.load();
        delete trash.load();
    }

    // The worker: builds an instrument for each sample rate asked for, hands
    // it over, and frees whatever the audio thread hands back.
    void run() {
        for (;;) {
            double rate = 0;
            {
                std::unique_lock<std::mutex> lock(mutex);
                wake.wait_for(lock, std::chrono::milliseconds(200), [this] { return quit || wantRate > 0; });
                if (quit) return;
                rate = wantRate;
                wantRate = 0;
            }
            delete trash.exchange(nullptr);
            if (rate <= 0) continue;
            fides::Piano* p = new fides::Piano;
            if (!fides::loadPiano(*p, dir, "grand", rate)) {
                delete p;
                continue;
            }
            hardMask = 1 << fides::Piano::kHardMid;
            delete pending.exchange(p);
            // The softer and harder felts, nearest first. The instrument is
            // already out there playing: only this thread ever frees one, and
            // it is busy here, so p stays alive; each table is written before
            // its bit says so. A new sample rate or the end of the module
            // cuts this short.
            for (int h : {fides::Piano::kHardMid + 1, fides::Piano::kHardMid - 1, fides::Piano::kHardMid + 2, fides::Piano::kHardMid - 2}) {
                {
                    std::lock_guard<std::mutex> lock(mutex);
                    if (quit || wantRate > 0) break;
                }
                p->buildHardness(h);
                hardMask |= 1 << h;
            }
        }
    }

    // Let go of the key a channel holds, unless another channel holds it too.
    void release(fides::Piano& p, int c) {
        const int key = keyOf[c];
        keyOf[c] = -1;
        if (key < 0) return;
        for (int o = 0; o < 16; o++)
            if (o != c && gateHigh[o] && keyOf[o] == key) return;
        p.noteOff(key);
    }

    void onSampleRateChange(const SampleRateChangeEvent& e) override {
        stale = true;
        {
            std::lock_guard<std::mutex> lock(mutex);
            wantRate = e.sampleRate;
        }
        wake.notify_one();
    }

    void onReset(const ResetEvent& e) override {
        Module::onReset(e);
        resetKeys = true;
    }
    std::atomic<bool> resetKeys{false};

    void process(const ProcessArgs& args) override {
        // a finished instrument, if the last one has been taken away
        if (pending.load(std::memory_order_relaxed) && !trash.load(std::memory_order_relaxed)) {
            if (fides::Piano* p = pending.exchange(nullptr)) {
                trash.store(piano);
                piano = p;
                stale = false;
                for (int c = 0; c < 16; c++) { gateHigh[c] = false; keyOf[c] = -1; settle[c] = 0; }
                pedalAmount = 0.f;
                ctl = 0;
            }
        }
        if (!piano || stale) {
            // being built: the two lights breathe
            wait += args.sampleTime;
            if (wait > 1.f) wait -= 1.f;
            const float b = 0.5f - 0.5f * std::cos(2.f * float(M_PI) * wait);
            lights[L_LIGHT].setBrightness(0.6f * b);
            lights[R_LIGHT].setBrightness(0.6f * (1.f - b));
            outputs[L_OUTPUT].setVoltage(0.f);
            outputs[R_OUTPUT].setVoltage(0.f);
            return;
        }
        fides::Piano& p = *piano;

        if (resetKeys.exchange(false)) {
            p.setPedal(false);
            for (int k = fides::Piano::kLow; k < fides::Piano::kLow + fides::Piano::kKeys; k++) p.noteOff(k);
            for (int c = 0; c < 16; c++) { gateHigh[c] = false; keyOf[c] = -1; settle[c] = 0; }
            pedalAmount = 0.f;
        }

        if ((ctl++ & 31) == 0) {
            dynamics = params[DYNAMICS_PARAM].getValue();
            // brightness, within the hardnesses that are ready (a run around the middle)
            {
                const int mask = hardMask.load(std::memory_order_relaxed);
                int lo = fides::Piano::kHardMid, hi = lo;
                while (lo > 0 && (mask >> (lo - 1) & 1)) lo--;
                while (hi < fides::Piano::kHard - 1 && (mask >> (hi + 1) & 1)) hi++;
                p.hardLo = lo; p.hardHi = hi;
                p.brightness = fides::Piano::kHardMid + 2.0 * params[BRIGHT_PARAM].getValue();
            }
            pedalButton = params[PEDAL_PARAM].getValue() > 0.5f;
            lights[PEDAL_LIGHT].setBrightness(pedalAmount);
            p.noiseGain = noiseGain(params[NOISE_PARAM].getValue());
            p.damperScale = std::pow(2.0, (double)params[RELEASE_PARAM].getValue());
            p.sympathy = params[RESONANCE_PARAM].getValue();
            levelGain = params[LEVEL_PARAM].getValue() * kVoltsPerUnit;
        }

        // The pedal: the button holds it fully down; the jack is read as a
        // voltage, up below half a volt and fully down from 5 V, so a gate
        // works and a slow voltage is a half pedal. In sixteen steps: each
        // step moves every damper, which is not work to do every sample.
        {
            const float v = inputs[SUSTAIN_INPUT].getVoltage();
            float amount = pedalButton ? 1.f : clamp((v - 0.5f) / 4.5f, 0.f, 1.f);
            amount = std::round(amount * 16.f) / 16.f;
            if (amount != pedalAmount) {
                pedalAmount = amount;
                p.setPedal(amount);
            }
        }

        // Keys. A gate going high strikes the key nearest its V/oct, going low
        // lets it go. Two things a polyphonic source does are allowed for:
        // - its pitch may land a sample after its gate, so the pitch is read
        //   kSettle samples after the gate rose, not on the rise;
        // - when it runs out of channels it puts a new note on one whose gate
        //   is still high (a MIDI to CV module rotating through its channels
        //   with the pedal held does this all the time): the gate never
        //   moves, only the pitch. A pitch that has moved to another key and
        //   stayed there for kSettle samples is a new strike, and the key it
        //   left is let go.
        const int channels = inputs[GATE_INPUT].getChannels();
        for (int c = 0; c < 16; c++) {
            const float g = c < channels ? inputs[GATE_INPUT].getVoltage(c) : 0.f;
            const bool high = gateHigh[c] ? g > 0.5f : g >= 1.f;
            if (high != gateHigh[c]) {
                gateHigh[c] = high;
                if (high) {
                    settle[c] = kSettle;
                    keyOf[c] = -1;
                } else {
                    release(p, c);
                    settle[c] = 0;
                }
                continue;
            }
            if (!high) continue;
            const float pitch = 60.f + 12.f * inputs[VOCT_INPUT].getPolyVoltage(c);
            int key = clamp((int)std::lround(pitch), fides::Piano::kLow, fides::Piano::kLow + fides::Piano::kKeys - 1);
            // A held key follows its pitch within three quarters of a semitone
            // (a bend, a vibrato, a pitch between the keys): its strings are
            // retuned, at the rate the knobs are read. Further than that is
            // another key.
            if (settle[c] == 0 && keyOf[c] >= 0 && std::fabs(pitch - keyOf[c]) < 0.75f) {
                if ((ctl & 31) == 1) {
                    const float cents = 100.f * (pitch - keyOf[c]);
                    if (std::fabs(cents - centsOf[c]) > 0.5f) {
                        centsOf[c] = cents;
                        p.tune(keyOf[c], cents);
                    }
                }
                continue;
            }
            if (settle[c] > 0) {
                // waiting for the pitch to be where it is going
                if (key != pendingKey[c]) { pendingKey[c] = key; if (keyOf[c] >= 0) settle[c] = kSettle; }
                if (--settle[c] > 0) continue;
            } else if (key != keyOf[c]) {
                pendingKey[c] = key;
                settle[c] = kSettle;
                continue;
            } else
                continue;
            if (key == keyOf[c]) continue;   // it came back to the key it was on
            release(p, c);
            // velocity: 0-10 V over the MIDI range, spread or narrowed about mezzo-forte by DYNAMICS
            const float in = inputs[VEL_INPUT].isConnected() ? inputs[VEL_INPUT].getPolyVoltage(c) : 6.3f;
            const float vel = clamp(80.f + (12.7f * clamp(in, 0.f, 10.f) - 80.f) * dynamics, 1.f, 127.f);
            keyOf[c] = key;
            centsOf[c] = clamp(100.f * (pitch - key), -75.f, 75.f);
            p.noteOn(key, vel, centsOf[c]);
        }

        float l = 0.f, r = 0.f;
        p.process(l, r);
        l *= levelGain; r *= levelGain;
        if (!std::isfinite(l) || !std::isfinite(r)) l = r = 0.f;
        outputs[L_OUTPUT].setVoltage(clamp(l, -12.f, 12.f));
        outputs[R_OUTPUT].setVoltage(clamp(r, -12.f, 12.f));

        lightL = std::max(std::fabs(l) * 0.2f, lightL * (1.f - 8.f * args.sampleTime));
        lightR = std::max(std::fabs(r) * 0.2f, lightR * (1.f - 8.f * args.sampleTime));
        lights[L_LIGHT].setBrightness(clamp(lightL, 0.f, 1.f));
        lights[R_LIGHT].setBrightness(clamp(lightR, 0.f, 1.f));
    }
};

struct FidesWidget : ModuleWidget {
    FidesWidget(Fides* module) {
        setModule(module);
        setPanel(createPanel(asset::plugin(pluginInstance, "res/fides.svg")));

// @layout:begin fides 40.64 128.5
// @elem SCREW_TL ScrewSilver 3.5 screw "" 0.0
// @elem SCREW_TR ScrewSilver 3.5 screw "" 0.0
// @elem SCREW_BL ScrewSilver 3.5 screw "" 0.0
// @elem SCREW_BR ScrewSilver 3.5 screw "" 0.0
// @elem BRIGHT_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem NOISE_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem DYNAMICS_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem RELEASE_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem RESONANCE_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem LEVEL_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem PEDAL_PARAM VCVLightLatch 3.05 param "" 0.0 light=PEDAL_LIGHT
// @elem VOCT_INPUT PJ301MPort 4.01 input "" 0.0
// @elem GATE_INPUT PJ301MPort 4.01 input "" 0.0
// @elem VEL_INPUT PJ301MPort 4.01 input "" 0.0
// @elem SUSTAIN_INPUT PJ301MPort 4.01 input "" 0.0
// @elem L_OUTPUT PJ301MPort 4.01 output "" 0.0
// @elem R_OUTPUT PJ301MPort 4.01 output "" 0.0
// @elem L_LIGHT SmallLight 1.0 light "" 0.0
// @elem R_LIGHT SmallLight 1.0 light "" 0.0
// @elem LABEL_BRIGHT label 0.0 label "bright" 0.0 11.50 29.00
// @elem LABEL_NOISE label 0.0 label "noise" 0.0 29.14 29.00
// @elem LABEL_DYNAMICS label 0.0 label "dynamics" 0.0 11.50 45.50
// @elem LABEL_RELEASE label 0.0 label "damp" 0.0 29.14 45.50
// @elem LABEL_RESONANCE label 0.0 label "resonance" 0.0 11.50 62.00
// @elem LABEL_LEVEL label 0.0 label "level" 0.0 29.14 62.00
// @elem LABEL_VOCT label 0.0 label "v/oct" 0.0 11.50 77.00
// @elem LABEL_GATE label 0.0 label "gate" 0.0 29.14 77.00
// @elem LABEL_VEL label 0.0 label "vel" 0.0 11.50 91.50
// @elem LABEL_SUSTAIN label 0.0 label "ped" 0.0 24.73 91.50
// @elem BOX_L panel_box 7.0 box "" 0.0 11.50 106.00
// @elem BOX_R panel_box 7.0 box "" 0.0 29.14 106.00
// @elem LABEL_L label 0.0 label "L" 0.0 11.50 111.50
// @elem LABEL_R label 0.0 label "R" 0.0 29.14 111.50
// @elem LOGO forsitan_logo 0.0 logo "" 0.0 20.32 122.50

        addChild(createWidget<ScrewSilver>(mm2px(Vec(2.54f, 0.00f)))); // SCREW_TL
        addChild(createWidget<ScrewSilver>(mm2px(Vec(33.02f, 0.00f)))); // SCREW_TR
        addChild(createWidget<ScrewSilver>(mm2px(Vec(2.54f, 123.42f)))); // SCREW_BL
        addChild(createWidget<ScrewSilver>(mm2px(Vec(33.02f, 123.42f)))); // SCREW_BR
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(11.50f, 20.50f)), module, Fides::BRIGHT_PARAM));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(29.14f, 20.50f)), module, Fides::NOISE_PARAM));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(11.50f, 37.00f)), module, Fides::DYNAMICS_PARAM));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(29.14f, 37.00f)), module, Fides::RELEASE_PARAM));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(11.50f, 53.50f)), module, Fides::RESONANCE_PARAM));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(29.14f, 53.50f)), module, Fides::LEVEL_PARAM));
        addParam(createLightParamCentered<VCVLightLatch<MediumSimpleLight<WhiteLight>>>(mm2px(Vec(20.32f, 84.00f)), module, Fides::PEDAL_PARAM, Fides::PEDAL_LIGHT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(11.50f, 69.50f)), module, Fides::VOCT_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(29.14f, 69.50f)), module, Fides::GATE_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(11.50f, 84.00f)), module, Fides::VEL_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(29.14f, 84.00f)), module, Fides::SUSTAIN_INPUT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(11.50f, 104.00f)), module, Fides::L_OUTPUT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(29.14f, 104.00f)), module, Fides::R_OUTPUT));
        addChild(createLightCentered<SmallLight<GreenLight>>(mm2px(Vec(16.50f, 101.00f)), module, Fides::L_LIGHT));
        addChild(createLightCentered<SmallLight<GreenLight>>(mm2px(Vec(34.14f, 101.00f)), module, Fides::R_LIGHT));
        // @layout:end
    }
};

Model* modelFides = createModel<Fides, FidesWidget>("fides");
