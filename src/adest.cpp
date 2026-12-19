// adest - "he is here": eight sine voices coupled through one bus, into eight
// crossfed delay lines, each levelled on its own.
//
// A port of Paradox, the Alchemy Lab firmware by Hermetic Modular (MIT,
// github.com/awonak/paradox), itself a recreation of the Reaktor ensemble
// "h e i s h e r e" by Lazyfish. The engine is src/adest/adest.hpp; this file
// is the Rack side: the hardware's three pages laid out flat, its six CV jacks
// on the six VaR knobs, the seeds kept in the patch.
#include "forsitan.hpp"
#include "adest/adest.hpp"
#include "imber/imber_worker.hpp"

#include <atomic>
#include <cstdlib>
#include <memory>

namespace adest {

// The engine's lines, one block per kind: eight voices of 3 s for it?he is,
// eight of 10 s per side for here?. calloc, so pages are committed only as
// the write heads reach them.
struct Lines {
    float* it = nullptr;
    float* revL = nullptr;
    float* revR = nullptr;
    size_t itN = 0, revN = 0;
    Lines() {}
    Lines(const Lines&) = delete;
    Lines& operator=(const Lines&) = delete;
    ~Lines() { release(); }
    bool allocate(size_t itn, size_t revn) {
        release();
        it = (float*)std::calloc(itn * kVoices, sizeof(float));
        revL = (float*)std::calloc(revn * kVoices, sizeof(float));
        revR = (float*)std::calloc(revn * kVoices, sizeof(float));
        if (!it || !revL || !revR) { release(); return false; }
        itN = itn;
        revN = revn;
        return true;
    }
    void release() {
        std::free(it);
        std::free(revL);
        std::free(revR);
        it = revL = revR = nullptr;
        itN = revN = 0;
    }
    void swap(Lines& o) {
        std::swap(it, o.it);
        std::swap(revL, o.revL);
        std::swap(revR, o.revR);
        std::swap(itN, o.itN);
        std::swap(revN, o.revN);
    }
};

// Lines being replaced off the audio thread after a sample rate change: the
// worker frees the old ones before allocating, and nothing large is ever
// freed on the audio thread.
struct SwapJob {
    Lines old, fresh;
    float sr = 48000.f;
    std::atomic<bool> done{false};
    std::atomic<bool> failed{false};
};

static const int kControlDiv = 32;     // control rate, in samples
static const float kSwapFade = 0.005f; // s, around a swap of the lines

}  // namespace adest

struct Adest : Module {
    enum ParamId {
        A_PARAM,
        P_PARAM,
        RM_PARAM,
        FM_PARAM,
        M_PARAM,
        DEL_PARAM,
        A_RND_PARAM,
        P_RND_PARAM,
        RM_RND_PARAM,
        FM_RND_PARAM,
        M_RND_PARAM,
        DEL_RND_PARAM,
        SIZE_PARAM,
        ASYM_PARAM,
        DECAY_PARAM,
        MIX_PARAM,
        HP_PARAM,
        LP_PARAM,
        PARAMS_LEN
    };
    enum InputId {
        A_CV_INPUT,
        P_CV_INPUT,
        RM_CV_INPUT,
        FM_CV_INPUT,
        M_CV_INPUT,
        DEL_CV_INPUT,
        IN_L_INPUT,
        IN_R_INPUT,
        INPUTS_LEN
    };
    enum OutputId { OUT_L_OUTPUT, OUT_R_OUTPUT, OUTPUTS_LEN };
    enum LightId { BUS_LIGHT, LEVEL_L_LIGHT, LEVEL_R_LIGHT, LIGHTS_LEN };

    adest::Engine engine;
    adest::Lines live;
    std::shared_ptr<adest::SwapJob> job;
    bool allocFailed = false;
    float swapGain = 1.f;
    int controlCount = 0;
    float levelL = 0.f, levelR = 0.f;
    dsp::ClockDivider lightDivider;

    Adest() {
        config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
        // who is, VaR: where the eight voices sit; turned past halfway it
        // folds back down
        configParam(A_PARAM, 0.f, 127.f, 44.f, "A: amplitude");
        configParam(P_PARAM, 0.f, 127.f, 46.f, "P: pitch");
        configParam(RM_PARAM, 0.f, 127.f, 1.f, ">RM: ring modulation from the bus");
        configParam(FM_PARAM, 0.f, 127.f, 0.f, ">FM: frequency modulation from the bus");
        configParam(M_PARAM, 0.f, 127.f, 19.f, "M>: send to the bus");
        configParam(DEL_PARAM, 0.f, 127.f, 34.f, "DEL: delay in the send");
        // who is, RnD: how far apart the voices are; a new value draws new
        // seeds for its row
        configParam(A_RND_PARAM, 0.f, 127.f, 83.f, "A RnD: voice spread (a new value rerolls)");
        configParam(P_RND_PARAM, 0.f, 127.f, 78.f, "P RnD: voice spread (a new value rerolls)");
        configParam(RM_RND_PARAM, 0.f, 127.f, 124.f, ">RM RnD: voice spread (a new value rerolls)");
        configParam(FM_RND_PARAM, 0.f, 127.f, 33.f, ">FM RnD: voice spread (a new value rerolls)");
        configParam(M_RND_PARAM, 0.f, 127.f, 23.f, "M> RnD: voice spread (a new value rerolls)");
        configParam(DEL_RND_PARAM, 0.f, 127.f, 91.f, "DEL RnD: voice spread (a new value rerolls)");
        for (int i = A_RND_PARAM; i <= DEL_RND_PARAM; i++) paramQuantities[i]->snapEnabled = true;
        // here?
        configParam(SIZE_PARAM, 0.f, 4.f, 3.4f, "Size");
        configParam(ASYM_PARAM, -4.f, 4.f, 3.f, "Asymmetry (+ left longer, - right)", " st");
        configParam(DECAY_PARAM, 0.f, 100.f, 46.f, "Decay");
        configParam(MIX_PARAM, 0.f, 1.f, 0.f, "Into the reverb: voices to inputs", "%", 0.f, 100.f);
        // a MIDI pitch on the knob, shown in Hz: 8.1758 * 2^(p / 12)
        configParam(HP_PARAM, 0.f, 127.f, 28.f, "High-pass", " Hz", 1.0594631f, 8.1757989f);
        configParam(LP_PARAM, 0.f, 130.f, 128.f, "Low-pass", " Hz", 1.0594631f, 8.1757989f);

        configInput(A_CV_INPUT, "A CV (+-5 V = half the knob)");
        configInput(P_CV_INPUT, "P CV (+-5 V = half the knob)");
        configInput(RM_CV_INPUT, ">RM CV (+-5 V = half the knob)");
        configInput(FM_CV_INPUT, ">FM CV (+-5 V = half the knob)");
        configInput(M_CV_INPUT, "M> CV (+-5 V = half the knob)");
        configInput(DEL_CV_INPUT, "DEL CV (+-5 V = half the knob)");
        configInput(IN_L_INPUT, "Left (into the reverb by MIX)");
        configInput(IN_R_INPUT, "Right (normalled to left)");
        configOutput(OUT_L_OUTPUT, "Left");
        configOutput(OUT_R_OUTPUT, "Right");
        configLight(BUS_LIGHT, "Bus level");
        configLight(LEVEL_L_LIGHT, "Left level");
        configLight(LEVEL_R_LIGHT, "Right level");
        lightDivider.setDivision(64);

        engine.rng = (uint32_t)(random::u32() | 1u);
        engine.setSampleRate(sampleRate());
        loadSnapshotSeeds(0);
        // the first lines are allocated here, on the UI thread; later ones
        // by maintainLines
        if (live.allocate(adest::itSamples(engine.sr), adest::revSamples(engine.sr)))
            engine.attach(live.it, live.itN, live.revL, live.revR, live.revN);
        else allocFailed = true;
        pushControls();
        engine.recompute(true);
    }

    float sampleRate() const { return APP && APP->engine ? APP->engine->getSampleRate() : 48000.f; }

    void loadSnapshotSeeds(int s) {
        uint8_t s1[adest::kChannels], s2[adest::kChannels];
        for (int c = 0; c < adest::kChannels; c++) {
            s1[c] = adest::kSnapshots[s].ch[c].bs1;
            s2[c] = adest::kSnapshots[s].ch[c].bs2;
        }
        engine.setSeeds(s1, s2);
    }

    void onSampleRateChange() override {
        // the engine reads the lines it has, clamped to their length, until
        // the new ones arrive
        engine.setSampleRate(sampleRate());
    }

    void onReset() override {
        loadSnapshotSeeds(0);
        engine.reset();
    }

    // New seeds for every row, from the menu: drawn on the audio thread, which
    // is the one reading them.
    std::atomic<bool> rerollRequest{false};
    void rerollAll() { rerollRequest.store(true); }

    json_t* dataToJson() override {
        json_t* root = json_object();
        json_t* seeds = json_array();
        for (int c = 0; c < adest::kChannels; c++) {
            json_t* pair = json_array();
            json_array_append_new(pair, json_integer(engine.bs1[c]));
            json_array_append_new(pair, json_integer(engine.bs2[c]));
            json_array_append_new(seeds, pair);
        }
        json_object_set_new(root, "seeds", seeds);
        return root;
    }

    void dataFromJson(json_t* root) override {
        json_t* seeds = json_object_get(root, "seeds");
        if (!seeds || json_array_size(seeds) != (size_t)adest::kChannels) return;
        uint8_t s1[adest::kChannels], s2[adest::kChannels];
        for (int c = 0; c < adest::kChannels; c++) {
            json_t* pair = json_array_get(seeds, c);
            s1[c] = (uint8_t)(json_integer_value(json_array_get(pair, 0)) & 0x7F);
            s2[c] = (uint8_t)(json_integer_value(json_array_get(pair, 1)) & 0x7F);
        }
        // the RnD knobs were set from the same patch: they draw nothing
        engine.setSeeds(s1, s2);
    }

    // The controls, as the firmware's units: CV adds to VaR, +-5 V over half
    // the knob's travel, as the Alchemy Lab's CV matrix does.
    void pushControls() {
        adest::Controls c;
        for (int ch = 0; ch < adest::kChannels; ch++) {
            float v = params[A_PARAM + ch].getValue();
            if (inputs[A_CV_INPUT + ch].isConnected()) {
                float cv = inputs[A_CV_INPUT + ch].getVoltage();
                if (std::isfinite(cv)) v += cv * 0.1f * 127.f;
            }
            c.var[ch] = clamp(v, 0.f, 127.f);
            c.rnd[ch] = params[A_RND_PARAM + ch].getValue();
        }
        c.size = params[SIZE_PARAM].getValue();
        c.asym = params[ASYM_PARAM].getValue();
        c.decay = params[DECAY_PARAM].getValue();
        c.mix = params[MIX_PARAM].getValue();
        c.hp = params[HP_PARAM].getValue();
        c.lp = params[LP_PARAM].getValue();
        engine.setControls(c);
    }

    // Keeps the lines the size the sample rate asks for: fade out, hand the
    // old lines to a worker that frees them and allocates the new, attach,
    // fade back in.
    void maintainLines(float sampleTime) {
        const float step = sampleTime / adest::kSwapFade;
        if (job) {
            if (!job->done.load(std::memory_order_acquire)) return;
            if (job->failed.load()) {
                allocFailed = true;
                WARN("adest: cannot allocate the delay lines");
            } else {
                live.swap(job->fresh);
                engine.attach(live.it, live.itN, live.revL, live.revR, live.revN);
                engine.reset();
                allocFailed = false;
            }
            job.reset();
        }
        const size_t itn = adest::itSamples(engine.sr), revn = adest::revSamples(engine.sr);
        const bool wanted = !allocFailed && (live.itN != itn || live.revN != revn);
        if (!wanted) {
            swapGain = std::min(swapGain + step, 1.f);
            return;
        }
        if (swapGain > 0.f) {
            swapGain = std::max(swapGain - step, 0.f);
            return;
        }
        std::shared_ptr<adest::SwapJob> j = std::make_shared<adest::SwapJob>();
        j->sr = engine.sr;
        engine.attach(nullptr, 0, nullptr, nullptr, 0);
        j->old.swap(live);
        auto work = [j]() {
            j->old.release();
            if (!j->fresh.allocate(adest::itSamples(j->sr), adest::revSamples(j->sr)))
                j->failed.store(true);
            j->done.store(true, std::memory_order_release);
        };
        if (!imber_worker::startDetached(work)) work();
        job = j;
    }

    void process(const ProcessArgs& args) override {
        maintainLines(args.sampleTime);
        if (rerollRequest.exchange(false)) {
            for (int c = 0; c < adest::kChannels; c++) engine.reroll(c);
            engine.recompute(false);
        }
        if (++controlCount >= adest::kControlDiv) {
            controlCount = 0;
            pushControls();
        }

        float inL = inputs[IN_L_INPUT].getVoltage();
        float inR = inputs[IN_R_INPUT].isConnected() ? inputs[IN_R_INPUT].getVoltage() : inL;
        float ext = (inL + inR) * 0.5f * 0.2f;   // +-5 V is the firmware's +-1
        if (!std::isfinite(ext)) ext = 0.f;

        float l, r;
        engine.process(ext, l, r);
        l *= 5.f * swapGain;
        r *= 5.f * swapGain;
        outputs[OUT_L_OUTPUT].setVoltage(l);
        outputs[OUT_R_OUTPUT].setVoltage(r);

        levelL = std::max(std::fabs(l), levelL * 0.9995f);
        levelR = std::max(std::fabs(r), levelR * 0.9995f);
        if (lightDivider.process()) {
            const float dt = args.sampleTime * lightDivider.getDivision();
            lights[BUS_LIGHT].setSmoothBrightness(engine.busLevel, dt);
            lights[LEVEL_L_LIGHT].setBrightness(levelL / 5.f);
            lights[LEVEL_R_LIGHT].setBrightness(levelR / 5.f);
        }
    }
};

struct AdestWidget : ModuleWidget {
    AdestWidget(Adest* module) {
        setModule(module);
        setPanel(createPanel(asset::plugin(pluginInstance, "res/adest.svg")));

// @layout:begin adest 101.6 128.5 svg=tools/panels/gen_adest_panel.py
// @elem SCREW_TL ScrewSilver 3.5 screw "" 0.0
// @elem SCREW_TR ScrewSilver 3.5 screw "" 0.0
// @elem SCREW_BL ScrewSilver 3.5 screw "" 0.0
// @elem SCREW_BR ScrewSilver 3.5 screw "" 0.0
// @elem A_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem P_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem RM_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem FM_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem M_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem DEL_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem A_RND_PARAM Trimpot 3.03 param "" 0.0
// @elem P_RND_PARAM Trimpot 3.03 param "" 0.0
// @elem RM_RND_PARAM Trimpot 3.03 param "" 0.0
// @elem FM_RND_PARAM Trimpot 3.03 param "" 0.0
// @elem M_RND_PARAM Trimpot 3.03 param "" 0.0
// @elem DEL_RND_PARAM Trimpot 3.03 param "" 0.0
// @elem A_CV_INPUT PJ301MPort 4.01 input "" 0.0
// @elem P_CV_INPUT PJ301MPort 4.01 input "" 0.0
// @elem RM_CV_INPUT PJ301MPort 4.01 input "" 0.0
// @elem FM_CV_INPUT PJ301MPort 4.01 input "" 0.0
// @elem M_CV_INPUT PJ301MPort 4.01 input "" 0.0
// @elem DEL_CV_INPUT PJ301MPort 4.01 input "" 0.0
// @elem SIZE_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem ASYM_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem DECAY_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem MIX_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem HP_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem LP_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem IN_L_INPUT PJ301MPort 4.01 input "" 0.0
// @elem IN_R_INPUT PJ301MPort 4.01 input "" 0.0
// @elem OUT_L_OUTPUT PJ301MPort 4.01 output "" 0.0
// @elem OUT_R_OUTPUT PJ301MPort 4.01 output "" 0.0
// @elem BUS_LIGHT SmallLight 1.0 light "" 0.0
// @elem LEVEL_L_LIGHT SmallLight 1.0 light "" 0.0
// @elem LEVEL_R_LIGHT SmallLight 1.0 light "" 0.0
// @elem LABEL_A label 0.0 label "a" 0.0 77.00 20.50
// @elem LABEL_P label 0.0 label "p" 0.0 86.00 55.50
// @elem LABEL_RM label 0.0 label ">rm" 0.0 87.00 75.50
// @elem LABEL_FM label 0.0 label ">fm" 0.0 17.00 42.50
// @elem LABEL_M label 0.0 label "m>" 0.0 27.00 22.00
// @elem LABEL_DEL label 0.0 label "del" 0.0 15.00 63.50
// @elem LABEL_A_RND label 0.0 label "rnd" 0.0 59.00 31.50
// @elem LABEL_P_RND label 0.0 label "rnd" 0.0 61.00 48.50
// @elem LABEL_RM_RND label 0.0 label "rnd" 0.0 62.00 65.50
// @elem LABEL_FM_RND label 0.0 label "rnd" 0.0 41.00 50.50
// @elem LABEL_M_RND label 0.0 label "rnd" 0.0 45.50 36.00
// @elem LABEL_DEL_RND label 0.0 label "rnd" 0.0 40.00 68.50
// @elem LABEL_A_CV label 0.0 label "cv" 0.0 67.00 28.50
// @elem LABEL_P_CV label 0.0 label "cv" 0.0 72.00 46.50
// @elem LABEL_RM_CV label 0.0 label "cv" 0.0 74.00 64.50
// @elem LABEL_FM_CV label 0.0 label "cv" 0.0 31.00 46.50
// @elem LABEL_M_CV label 0.0 label "cv" 0.0 39.50 26.50
// @elem LABEL_DEL_CV label 0.0 label "cv" 0.0 29.00 65.50
// @elem LABEL_SIZE label 0.0 label "size" 0.0 50.80 104.50
// @elem LABEL_ASYM label 0.0 label "asym" 0.0 29.50 121.00
// @elem LABEL_DECAY label 0.0 label "decay" 0.0 72.00 121.00
// @elem LABEL_MIX label 0.0 label "mix" 0.0 50.80 80.50
// @elem LABEL_HP label 0.0 label "hp" 0.0 29.50 105.50
// @elem LABEL_LP label 0.0 label "lp" 0.0 72.00 105.50
// @elem LABEL_IN_L label 0.0 label "in L" 0.0 11.00 85.50
// @elem LABEL_IN_R label 0.0 label "in R" 0.0 11.00 100.50
// @elem LABEL_OUT_L label 0.0 label "L" 0.0 90.50 99.50
// @elem LABEL_OUT_R label 0.0 label "R" 0.0 90.50 116.50
// @elem BOX_OUT_L panel_box 7.0 box "" 0.0 90.50 94.00
// @elem BOX_OUT_R panel_box 7.0 box "" 0.0 90.50 111.00
// @elem LOGO forsitan_logo 0.0 logo "" 0.0 50.80 122.50

        addChild(createWidget<ScrewSilver>(mm2px(Vec(2.54f, 0.00f)))); // SCREW_TL
        addChild(createWidget<ScrewSilver>(mm2px(Vec(93.98f, 0.00f)))); // SCREW_TR
        addChild(createWidget<ScrewSilver>(mm2px(Vec(2.54f, 123.42f)))); // SCREW_BL
        addChild(createWidget<ScrewSilver>(mm2px(Vec(93.98f, 123.42f)))); // SCREW_BR
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(77.00f, 12.00f)), module, Adest::A_PARAM));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(86.00f, 47.00f)), module, Adest::P_PARAM));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(87.00f, 67.00f)), module, Adest::RM_PARAM));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(17.00f, 34.00f)), module, Adest::FM_PARAM));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(27.00f, 13.50f)), module, Adest::M_PARAM));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(15.00f, 55.00f)), module, Adest::DEL_PARAM));
        addParam(createParamCentered<Trimpot>(mm2px(Vec(59.00f, 25.00f)), module, Adest::A_RND_PARAM));
        addParam(createParamCentered<Trimpot>(mm2px(Vec(61.00f, 42.00f)), module, Adest::P_RND_PARAM));
        addParam(createParamCentered<Trimpot>(mm2px(Vec(62.00f, 59.00f)), module, Adest::RM_RND_PARAM));
        addParam(createParamCentered<Trimpot>(mm2px(Vec(41.00f, 44.00f)), module, Adest::FM_RND_PARAM));
        addParam(createParamCentered<Trimpot>(mm2px(Vec(45.50f, 29.50f)), module, Adest::M_RND_PARAM));
        addParam(createParamCentered<Trimpot>(mm2px(Vec(40.00f, 62.00f)), module, Adest::DEL_RND_PARAM));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(67.00f, 21.00f)), module, Adest::A_CV_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(72.00f, 39.00f)), module, Adest::P_CV_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(74.00f, 57.00f)), module, Adest::RM_CV_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(31.00f, 39.00f)), module, Adest::FM_CV_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(39.50f, 19.00f)), module, Adest::M_CV_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(29.00f, 58.00f)), module, Adest::DEL_CV_INPUT));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(50.80f, 96.00f)), module, Adest::SIZE_PARAM));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(29.50f, 112.50f)), module, Adest::ASYM_PARAM));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(72.00f, 112.50f)), module, Adest::DECAY_PARAM));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(50.80f, 72.00f)), module, Adest::MIX_PARAM));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(29.50f, 97.00f)), module, Adest::HP_PARAM));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(72.00f, 97.00f)), module, Adest::LP_PARAM));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(11.00f, 78.00f)), module, Adest::IN_L_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(11.00f, 93.00f)), module, Adest::IN_R_INPUT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(90.50f, 92.00f)), module, Adest::OUT_L_OUTPUT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(90.50f, 109.00f)), module, Adest::OUT_R_OUTPUT));
        addChild(createLightCentered<SmallLight<GreenLight>>(mm2px(Vec(31.60f, 8.90f)), module, Adest::BUS_LIGHT));
        addChild(createLightCentered<SmallLight<GreenLight>>(mm2px(Vec(95.50f, 89.00f)), module, Adest::LEVEL_L_LIGHT));
        addChild(createLightCentered<SmallLight<GreenLight>>(mm2px(Vec(95.50f, 106.00f)), module, Adest::LEVEL_R_LIGHT));
        // @layout:end
    }

    void appendContextMenu(Menu* menu) override {
        Adest* m = getModule<Adest>();
        if (!m) return;
        menu->addChild(new MenuSeparator);
        menu->addChild(createMenuItem("Reroll every seed", "",
                                      [=]() { m->rerollAll(); }));
        if (m->allocFailed)
            menu->addChild(createMenuLabel("Not enough memory for the delay lines: silent"));
    }
};

Model* modelAdest = createModel<Adest, AdestWidget>("adest");
