// farrago - a hodgepodge of strange processes: wavecycle surgery, the wrong
// header, and (to come) spectral ones, each an engine behind the same four
// knobs, MIX and HOLD. The engines live in src/farrago/ and need no Rack;
// this file is the module. Design: doc/design/farrago.md.
#include "forsitan.hpp"
#include "farrago/core.hpp"

#include <atomic>
#include <cctype>

struct Farrago : Module {
    enum ParamId {
        ENGINE_PARAM,
        VARIANT_PARAM,
        MIX_PARAM,
        P1_PARAM,
        P2_PARAM,
        P3_PARAM,
        P4_PARAM,
        VARIANT_ATT_PARAM,
        MIX_ATT_PARAM,
        P1_ATT_PARAM,
        P2_ATT_PARAM,
        P3_ATT_PARAM,
        P4_ATT_PARAM,
        HOLD_PARAM,
        PARAMS_LEN
    };
    enum InputId {
        VARIANT_INPUT,
        MIX_INPUT,
        P1_INPUT,
        P2_INPUT,
        P3_INPUT,
        P4_INPUT,
        HOLD_INPUT,
        IN_L_INPUT,
        IN_R_INPUT,
        INPUTS_LEN
    };
    enum OutputId {
        OUT_L_OUTPUT,
        OUT_R_OUTPUT,
        OUTPUTS_LEN
    };
    enum LightId {
        HOLD_LIGHT,
        L_LIGHT,
        R_LIGHT,
        LIGHTS_LEN
    };

    farrago::Core core;
    // the engine the parameter names were last written for (UI thread)
    int labelledEngine = -1, labelledVariant = -1;
    std::atomic<bool> linked{false};
    std::atomic<bool> holdTrigger{false};
    std::atomic<int> fftSize{2048};

    // VARIANT's tooltip names the variant the knob points at; typing a
    // variant's name, or its number, sets it.
    struct VariantQuantity : ParamQuantity {
        const farrago::Engine* engine() {
            Farrago* m = reinterpret_cast<Farrago*>(module);
            return m ? m->core.engines[m->engineIndex()] : nullptr;
        }
        std::string getDisplayValueString() override {
            const farrago::Engine* en = engine();
            if (!en || !en->variantCount()) return "none";
            return en->variantName(variantAt(getValue(), en->variantCount()));
        }
        void setDisplayValueString(std::string s) override {
            const farrago::Engine* en = engine();
            if (!en || !en->variantCount()) return;
            int n = en->variantCount();
            for (int v = 0; v < n; v++) {
                if (string::lowercase(en->variantName(v)) == string::lowercase(s)) {
                    setValue((v + 0.5f) / n);
                    return;
                }
            }
            int k = std::atoi(s.c_str());
            if (k >= 1 && k <= n) setValue((k - 0.5f) / n);
        }
    };

    dsp::SchmittTrigger holdJack;
    float meterL = 0.f, meterR = 0.f;
    dsp::ClockDivider lightDivider;

    Farrago() {
        config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
        std::vector<std::string> engineNames;
        for (int i = 0; i < farrago::kEngineCount; i++) engineNames.push_back(core.engines[i]->name());
        // a literal range, so tools/audition/modspec.py can read it
        static_assert(farrago::kEngineCount == 20, "ENGINE's range is written out below");
        configSwitch(ENGINE_PARAM, 0.f, 19.f, 0.f, "Engine", engineNames);
        configParam<VariantQuantity>(VARIANT_PARAM, 0.f, 1.f, 0.f, "Variant");
        configParam(MIX_PARAM, 0.f, 1.f, 1.f, "Mix", "%", 0.f, 100.f);
        configParam(P1_PARAM, 0.f, 1.f, 0.5f, "P1", "%", 0.f, 100.f);
        configParam(P2_PARAM, 0.f, 1.f, 0.5f, "P2", "%", 0.f, 100.f);
        configParam(P3_PARAM, 0.f, 1.f, 0.5f, "P3", "%", 0.f, 100.f);
        configParam(P4_PARAM, 0.f, 1.f, 0.5f, "P4", "%", 0.f, 100.f);
        configParam(VARIANT_ATT_PARAM, -1.f, 1.f, 0.f, "Variant CV", "%", 0.f, 100.f);
        configParam(MIX_ATT_PARAM, -1.f, 1.f, 0.f, "Mix CV", "%", 0.f, 100.f);
        configParam(P1_ATT_PARAM, -1.f, 1.f, 0.f, "P1 CV", "%", 0.f, 100.f);
        configParam(P2_ATT_PARAM, -1.f, 1.f, 0.f, "P2 CV", "%", 0.f, 100.f);
        configParam(P3_ATT_PARAM, -1.f, 1.f, 0.f, "P3 CV", "%", 0.f, 100.f);
        configParam(P4_ATT_PARAM, -1.f, 1.f, 0.f, "P4 CV", "%", 0.f, 100.f);
        configButton(HOLD_PARAM, "Hold");
        configInput(VARIANT_INPUT, "Variant CV");
        configInput(MIX_INPUT, "Mix CV");
        configInput(P1_INPUT, "P1 CV");
        configInput(P2_INPUT, "P2 CV");
        configInput(P3_INPUT, "P3 CV");
        configInput(P4_INPUT, "P4 CV");
        configInput(HOLD_INPUT, "Hold");
        configInput(IN_L_INPUT, "Left");
        configInput(IN_R_INPUT, "Right (normalled to left)");
        configOutput(OUT_L_OUTPUT, "Left");
        configOutput(OUT_R_OUTPUT, "Right");
        configBypass(IN_L_INPUT, OUT_L_OUTPUT);
        configBypass(IN_R_INPUT, OUT_R_OUTPUT);
        paramQuantities[ENGINE_PARAM]->snapEnabled = true;
        lightDivider.setDivision(64);
        core.reseed(random::u32());
    }

    void onSampleRateChange(const SampleRateChangeEvent& e) override { core.setSampleRate(e.sampleRate); }

    void onReset(const ResetEvent& e) override {
        Module::onReset(e);
        linked = false;
        holdTrigger = false;
        fftSize = 2048;
        // what the engines learned goes too
        for (int i = 0; i < farrago::kEngineCount; i++) core.engines[i]->clearState();
        core.holdState = false;
    }

    int engineIndex() {
        return clamp((int)std::round(params[ENGINE_PARAM].getValue()), 0, farrago::kEngineCount - 1);
    }

    // VARIANT covers its whole travel whatever the engine's count: the
    // knob's range is cut into that many equal parts.
    static int variantAt(float v, int count) {
        return count > 0 ? clamp((int)(v * count), 0, count - 1) : 0;
    }
    int variantIndex() {
        int n = core.engines[engineIndex()]->variantCount();
        return variantAt(control(VARIANT_PARAM, VARIANT_ATT_PARAM, VARIANT_INPUT), n);
    }

    // A knob the engine calls a pitch spans `span` octaves, and its CV is
    // 1 V/oct at a full attenuverter, past the knob's ends if need be.
    float control(int param, int att, int input, float span = 0.f) {
        float v = params[param].getValue();
        if (inputs[input].isConnected()) {
            float cv = inputs[input].getVoltage();
            if (!std::isfinite(cv)) cv = 0.f;
            v += params[att].getValue() * cv / (span > 0.f ? span : 10.f);
        }
        return span > 0.f ? clamp(v, -10.f, 11.f) : clamp(v, 0.f, 1.f);
    }

    void process(const ProcessArgs& args) override {
        core.select(engineIndex(), variantIndex());
        core.ctx.linked = linked;
        core.holdTrigger = holdTrigger;
        core.setFftSize(fftSize);

        const farrago::Engine* en = core.engines[engineIndex()];
        float k[5];
        k[0] = control(P1_PARAM, P1_ATT_PARAM, P1_INPUT, en->pitchSpan(0));
        k[1] = control(P2_PARAM, P2_ATT_PARAM, P2_INPUT, en->pitchSpan(1));
        k[2] = control(P3_PARAM, P3_ATT_PARAM, P3_INPUT, en->pitchSpan(2));
        k[3] = control(P4_PARAM, P4_ATT_PARAM, P4_INPUT, en->pitchSpan(3));
        k[4] = control(MIX_PARAM, MIX_ATT_PARAM, MIX_INPUT);
        holdJack.process(inputs[HOLD_INPUT].getVoltage(), 0.1f, 1.f);
        bool holdRaw = params[HOLD_PARAM].getValue() > 0.5f || holdJack.isHigh();

        // a NaN at the input would stay in the engines' buffers for good
        float inL = inputs[IN_L_INPUT].getVoltage();
        float inR = inputs[IN_R_INPUT].isConnected() ? inputs[IN_R_INPUT].getVoltage() : inL;
        if (!std::isfinite(inL)) inL = 0.f;
        if (!std::isfinite(inR)) inR = 0.f;

        float l, r;
        core.tick(inL, inR, k, holdRaw, l, r);
        outputs[OUT_L_OUTPUT].setVoltage(l);
        outputs[OUT_R_OUTPUT].setVoltage(r);

        meterL = std::max(std::fabs(l), meterL * 0.9995f);
        meterR = std::max(std::fabs(r), meterR * 0.9995f);
        if (lightDivider.process()) {
            lights[HOLD_LIGHT].setBrightness(core.holdState ? 1.f : 0.f);
            lights[L_LIGHT].setBrightness(clamp(meterL / 8.f, 0.f, 1.f));
            lights[R_LIGHT].setBrightness(clamp(meterR / 8.f, 0.f, 1.f));
        }
        (void)args;
    }

    json_t* dataToJson() override {
        json_t* root = json_object();
        json_object_set_new(root, "linked", json_boolean(linked));
        json_object_set_new(root, "holdTrigger", json_boolean(holdTrigger));
        json_object_set_new(root, "fftSize", json_integer(fftSize));
        // what the engines learned, by engine name
        json_t* state = json_object();
        for (int i = 0; i < farrago::kEngineCount; i++) {
            const farrago::Engine* en = core.engines[i];
            int size = en->stateSize();
            if (size <= 0) continue;
            std::vector<float> v(size);
            en->saveState(v.data());
            json_t* arr = json_array();
            for (float x : v) json_array_append_new(arr, json_real(x));
            json_object_set_new(state, en->name(), arr);
        }
        json_object_set_new(root, "state", state);
        return root;
    }

    void dataFromJson(json_t* root) override {
        json_t* j;
        if ((j = json_object_get(root, "linked"))) linked = json_boolean_value(j);
        if ((j = json_object_get(root, "holdTrigger"))) holdTrigger = json_boolean_value(j);
        if ((j = json_object_get(root, "fftSize"))) {
            int n = (int)json_integer_value(j);
            fftSize = n == 1024 || n == 4096 ? n : 2048;
        }
        if ((j = json_object_get(root, "state"))) {
            for (int i = 0; i < farrago::kEngineCount; i++) {
                farrago::Engine* en = core.engines[i];
                json_t* arr = json_object_get(j, en->name());
                if (!arr || !json_is_array(arr)) continue;
                std::vector<float> v;
                for (size_t k = 0; k < json_array_size(arr); k++) v.push_back((float)json_number_value(json_array_get(arr, k)));
                en->loadState(v.data(), (int)v.size());
            }
        }
    }
};

namespace {

const NVGcolor kFarragoYellow = nvgRGB(0xff, 0xd5, 0x00);
const NVGcolor kFarragoGrey = nvgRGB(0xe5, 0xe5, 0xe5);

std::shared_ptr<Font> farragoFont() {
    return APP->window->loadFont(asset::system("res/fonts/ShareTechMono-Regular.ttf"));
}

void farragoBox(const Widget::DrawArgs& args, Vec size) {
    nvgBeginPath(args.vg);
    nvgRoundedRect(args.vg, 0.f, 0.f, size.x, size.y, 2.f);
    nvgFillColor(args.vg, nvgRGB(0x11, 0x11, 0x11));
    nvgFill(args.vg);
    nvgStrokeColor(args.vg, nvgRGB(0x55, 0x55, 0x55));
    nvgStrokeWidth(args.vg, 0.8f);
    nvgStroke(args.vg);
}

// The engine and its variant, at the top.
struct FarragoDisplay : TransparentWidget {
    Farrago* module = nullptr;
    void draw(const DrawArgs& args) override { farragoBox(args, box.size); }
    void drawLayer(const DrawArgs& args, int layer) override {
        if (layer != 1) return;
        std::shared_ptr<Font> font = farragoFont();
        if (!font) return;
        std::string top = "Wavesets", bottom = "Repeat";
        if (module) {
            const farrago::Engine* en = module->core.engines[module->engineIndex()];
            top = en->name();
            bottom = en->variantCount() ? en->variantName(module->variantIndex()) : "";
        }
        nvgFontFaceId(args.vg, font->handle);
        nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
        nvgFontSize(args.vg, 14.f);
        nvgFillColor(args.vg, kFarragoYellow);
        nvgText(args.vg, box.size.x * 0.5f, box.size.y * 0.32f, top.c_str(), NULL);
        nvgFontSize(args.vg, 11.f);
        nvgFillColor(args.vg, kFarragoGrey);
        nvgText(args.vg, box.size.x * 0.5f, box.size.y * 0.72f, bottom.c_str(), NULL);
    }
};

// The name of one knob, which changes with the engine: MIX (k = 0),
// P1-P4 (1-4), VARIANT (5), which shows the variant's name.
struct FarragoLabel : TransparentWidget {
    Farrago* module = nullptr;
    int k = 0;
    void draw(const DrawArgs& args) override { farragoBox(args, box.size); }
    void drawLayer(const DrawArgs& args, int layer) override {
        if (layer != 1) return;
        std::shared_ptr<Font> font = farragoFont();
        if (!font) return;
        // the browser preview has no module: Wavesets's labels
        static const char* fallback[6] = {"mix", "group", "repeats", "random", "min length", "Repeat"};
        std::string t = fallback[k];
        if (module) {
            const farrago::Engine* en = module->core.engines[module->engineIndex()];
            if (k == 0) t = "mix";
            else if (k < 5) t = en->paramLabel(k - 1);
            else t = en->variantCount() ? en->variantName(module->variantIndex()) : "-";
        }
        nvgFontFaceId(args.vg, font->handle);
        nvgFontSize(args.vg, 10.f);
        float w = nvgTextBounds(args.vg, 0.f, 0.f, t.c_str(), NULL, NULL);
        float room = box.size.x - 4.f;
        if (w > room) nvgFontSize(args.vg, 10.f * room / w);
        nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
        nvgFillColor(args.vg, k == 0 || k == 5 ? kFarragoYellow : kFarragoGrey);
        nvgText(args.vg, box.size.x * 0.5f, box.size.y * 0.55f, t.c_str(), NULL);
    }
};

// VARIANT's names change with the engine, so its right-click menu lists them.
struct FarragoVariantKnob : RoundBlackKnob {
    void appendContextMenu(Menu* menu) override {
        Farrago* m = dynamic_cast<Farrago*>(module);
        if (!m) return;
        const farrago::Engine* en = m->core.engines[m->engineIndex()];
        int n = en->variantCount();
        if (!n) return;
        menu->addChild(new MenuSeparator);
        menu->addChild(createMenuLabel(std::string(en->name()) + " variants"));
        for (int v = 0; v < n; v++)
            menu->addChild(createCheckMenuItem(en->variantName(v), "",
                [=]() { return m->variantIndex() == v; },
                [=]() { m->params[Farrago::VARIANT_PARAM].setValue((v + 0.5f) / n); }));
    }
};

} // namespace

struct FarragoWidget : ModuleWidget {
    FarragoWidget(Farrago* module) {
        setModule(module);
        setPanel(createPanel(asset::plugin(pluginInstance, "res/farrago.svg")));

        // Drawn in code, so the panel audit cannot see them: the display
        // takes x 24.5..76.5, y 12.85..25.85 mm, centred on ENGINE and
        // its label; the six knob names sit in strips
        // 3.6 mm tall centred 10.7 mm below each knob's centre. VARIANT
        // (k 5) takes the first slot, under ENGINE; MIX and P1-P4 the
        // other five.
        FarragoDisplay* display = new FarragoDisplay;
        display->module = module;
        display->box.pos = mm2px(Vec(24.5f, 12.85f));
        display->box.size = mm2px(Vec(52.f, 13.f));
        addChild(display);
        static const float kx[3] = {16.5f, 40.64f, 64.78f};
        static const float ky[2] = {42.f, 77.f};
        for (int k = 0; k < 6; k++) {
            int slot = (k + 1) % 6;
            FarragoLabel* l = new FarragoLabel;
            l->module = module;
            l->k = k;
            l->box.pos = mm2px(Vec(kx[slot % 3] - 10.f, ky[slot / 3] + 8.9f));
            l->box.size = mm2px(Vec(20.f, 3.6f));
            addChild(l);
        }

// @layout:begin farrago 81.28 128.5 svg=tools/panels/gen_farrago_panel.py
// @elem SCREW_TL ScrewSilver 3.5 screw "" 0.0
// @elem SCREW_TR ScrewSilver 3.5 screw "" 0.0
// @elem SCREW_BL ScrewSilver 3.5 screw "" 0.0
// @elem SCREW_BR ScrewSilver 3.5 screw "" 0.0
// @elem ENGINE_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem VARIANT_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem MIX_PARAM RoundBigBlackKnob 7.62 param "" 0.0
// @elem P1_PARAM RoundBigBlackKnob 7.62 param "" 0.0
// @elem P2_PARAM RoundBigBlackKnob 7.62 param "" 0.0
// @elem P3_PARAM RoundBigBlackKnob 7.62 param "" 0.0
// @elem P4_PARAM RoundBigBlackKnob 7.62 param "" 0.0
// @elem VARIANT_ATT_PARAM Trimpot 3.03 param "" 0.0
// @elem MIX_ATT_PARAM Trimpot 3.03 param "" 0.0
// @elem P1_ATT_PARAM Trimpot 3.03 param "" 0.0
// @elem P2_ATT_PARAM Trimpot 3.03 param "" 0.0
// @elem P3_ATT_PARAM Trimpot 3.03 param "" 0.0
// @elem P4_ATT_PARAM Trimpot 3.03 param "" 0.0
// @elem HOLD_PARAM VCVLightBezel 3.6 param "" 0.0 light=HOLD_LIGHT
// @elem VARIANT_INPUT PJ301MPort 4.01 input "" 0.0
// @elem MIX_INPUT PJ301MPort 4.01 input "" 0.0
// @elem P1_INPUT PJ301MPort 4.01 input "" 0.0
// @elem P2_INPUT PJ301MPort 4.01 input "" 0.0
// @elem P3_INPUT PJ301MPort 4.01 input "" 0.0
// @elem P4_INPUT PJ301MPort 4.01 input "" 0.0
// @elem HOLD_INPUT PJ301MPort 4.01 input "" 0.0
// @elem IN_L_INPUT PJ301MPort 4.01 input "" 0.0
// @elem IN_R_INPUT PJ301MPort 4.01 input "" 0.0
// @elem OUT_L_OUTPUT PJ301MPort 4.01 output "" 0.0
// @elem OUT_R_OUTPUT PJ301MPort 4.01 output "" 0.0
// @elem L_LIGHT SmallLight 1.0 light "" 0.0
// @elem R_LIGHT SmallLight 1.0 light "" 0.0
// @elem LABEL_ENGINE label 0.0 label "engine" 0.0 16.50 26.00
// @elem LABEL_INL label 0.0 label "in L" 0.0 7.50 114.50
// @elem LABEL_INR label 0.0 label "in R" 0.0 18.50 114.50
// @elem LABEL_HOLD label 0.0 label "hold" 0.0 35.25 114.50
// @elem BOX_L panel_box 7.0 box "" 0.0 54.50 109.00
// @elem BOX_R panel_box 7.0 box "" 0.0 70.00 109.00
// @elem LABEL_L label 0.0 label "L" 0.0 54.50 114.50
// @elem LABEL_R label 0.0 label "R" 0.0 70.00 114.50
// @elem LOGO forsitan_logo 0.0 logo "" 0.0 40.64 122.50
        addChild(createWidget<ScrewSilver>(mm2px(Vec(2.54f, 0.00f)))); // SCREW_TL
        addChild(createWidget<ScrewSilver>(mm2px(Vec(73.66f, 0.00f)))); // SCREW_TR
        addChild(createWidget<ScrewSilver>(mm2px(Vec(2.54f, 123.42f)))); // SCREW_BL
        addChild(createWidget<ScrewSilver>(mm2px(Vec(73.66f, 123.42f)))); // SCREW_BR
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(16.50f, 17.50f)), module, Farrago::ENGINE_PARAM));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(16.50f, 42.00f)), module, Farrago::VARIANT_PARAM));
        addParam(createParamCentered<RoundBigBlackKnob>(mm2px(Vec(40.64f, 42.00f)), module, Farrago::MIX_PARAM));
        addParam(createParamCentered<RoundBigBlackKnob>(mm2px(Vec(64.78f, 42.00f)), module, Farrago::P1_PARAM));
        addParam(createParamCentered<RoundBigBlackKnob>(mm2px(Vec(16.50f, 77.00f)), module, Farrago::P2_PARAM));
        addParam(createParamCentered<RoundBigBlackKnob>(mm2px(Vec(40.64f, 77.00f)), module, Farrago::P3_PARAM));
        addParam(createParamCentered<RoundBigBlackKnob>(mm2px(Vec(64.78f, 77.00f)), module, Farrago::P4_PARAM));
        addParam(createParamCentered<Trimpot>(mm2px(Vec(11.50f, 60.00f)), module, Farrago::VARIANT_ATT_PARAM));
        addParam(createParamCentered<Trimpot>(mm2px(Vec(35.64f, 60.00f)), module, Farrago::MIX_ATT_PARAM));
        addParam(createParamCentered<Trimpot>(mm2px(Vec(59.78f, 60.00f)), module, Farrago::P1_ATT_PARAM));
        addParam(createParamCentered<Trimpot>(mm2px(Vec(11.50f, 95.00f)), module, Farrago::P2_ATT_PARAM));
        addParam(createParamCentered<Trimpot>(mm2px(Vec(35.64f, 95.00f)), module, Farrago::P3_ATT_PARAM));
        addParam(createParamCentered<Trimpot>(mm2px(Vec(59.78f, 95.00f)), module, Farrago::P4_ATT_PARAM));
        addParam(createLightParamCentered<VCVLightBezel<YellowLight>>(mm2px(Vec(40.00f, 107.00f)), module, Farrago::HOLD_PARAM, Farrago::HOLD_LIGHT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(21.00f, 60.00f)), module, Farrago::VARIANT_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(45.14f, 60.00f)), module, Farrago::MIX_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(69.28f, 60.00f)), module, Farrago::P1_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(21.00f, 95.00f)), module, Farrago::P2_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(45.14f, 95.00f)), module, Farrago::P3_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(69.28f, 95.00f)), module, Farrago::P4_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(30.50f, 107.00f)), module, Farrago::HOLD_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(7.50f, 107.00f)), module, Farrago::IN_L_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(18.50f, 107.00f)), module, Farrago::IN_R_INPUT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(54.50f, 107.00f)), module, Farrago::OUT_L_OUTPUT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(70.00f, 107.00f)), module, Farrago::OUT_R_OUTPUT));
        addChild(createLightCentered<SmallLight<GreenLight>>(mm2px(Vec(59.50f, 104.00f)), module, Farrago::L_LIGHT));
        addChild(createLightCentered<SmallLight<GreenLight>>(mm2px(Vec(75.00f, 104.00f)), module, Farrago::R_LIGHT));
        // @layout:end

        // the layout places a stock knob; VARIANT's own takes its place
        if (ParamWidget* stock = getParam(Farrago::VARIANT_PARAM)) {
            Vec c = stock->box.getCenter();
            removeChild(stock);
            delete stock;
            addParam(createParamCentered<FarragoVariantKnob>(c, module, Farrago::VARIANT_PARAM));
        }
    }

    // The P knobs' names follow the engine and its variant. ParamQuantity
    // names are strings, so they are written here, on the UI thread.
    void step() override {
        ModuleWidget::step();
        Farrago* m = dynamic_cast<Farrago*>(module);
        if (!m) return;
        int e = m->engineIndex(), v = m->variantIndex();
        if (e == m->labelledEngine && v == m->labelledVariant) return;
        m->labelledEngine = e;
        m->labelledVariant = v;
        const farrago::Engine* en = m->core.engines[e];
        auto cap = [](std::string s) {
            if (!s.empty()) s[0] = (char)std::toupper((unsigned char)s[0]);
            return s;
        };
        const int ids[4] = {Farrago::P1_PARAM, Farrago::P2_PARAM, Farrago::P3_PARAM, Farrago::P4_PARAM};
        const int atts[4] = {Farrago::P1_ATT_PARAM, Farrago::P2_ATT_PARAM, Farrago::P3_ATT_PARAM, Farrago::P4_ATT_PARAM};
        const int ins[4] = {Farrago::P1_INPUT, Farrago::P2_INPUT, Farrago::P3_INPUT, Farrago::P4_INPUT};
        for (int i = 0; i < 4; i++) {
            std::string n = cap(en->paramLabel(i));
            m->paramQuantities[ids[i]]->name = n;
            m->paramQuantities[atts[i]]->name = n + " CV";
            m->inputInfos[ins[i]]->name = n + " CV";
        }
    }

    void appendContextMenu(Menu* menu) override {
        Farrago* m = dynamic_cast<Farrago*>(module);
        if (!m) return;
        menu->addChild(new MenuSeparator);

        // engines, grouped by family
        menu->addChild(createSubmenuItem("Engine", m->core.engines[m->engineIndex()]->name(), [=](Menu* sub) {
            const char* family = "";
            for (int i = 0; i < farrago::kEngineCount; i++) {
                const farrago::Engine* en = m->core.engines[i];
                if (std::strcmp(en->family(), family)) {
                    family = en->family();
                    sub->addChild(createMenuLabel(family));
                }
                sub->addChild(createCheckMenuItem(en->name(), "",
                    [=]() { return m->engineIndex() == i; },
                    [=]() { m->params[Farrago::ENGINE_PARAM].setValue((float)i); }));
            }
        }));

        const farrago::Engine* en = m->core.engines[m->engineIndex()];
        if (en->variantCount()) {
            int n = en->variantCount();
            menu->addChild(createSubmenuItem("Variant", en->variantName(m->variantIndex()), [=](Menu* sub) {
                for (int v = 0; v < n; v++)
                    sub->addChild(createCheckMenuItem(en->variantName(v), "",
                        [=]() { return m->variantIndex() == v; },
                        [=]() { m->params[Farrago::VARIANT_PARAM].setValue((v + 0.5f) / n); }));
            }));
        }

        menu->addChild(createSubmenuItem("FFT size", string::f("%d", (int)m->fftSize), [=](Menu* sub) {
            static const int sizes[3] = {1024, 2048, 4096};
            static const char* notes[3] = {"1024: sharper in time", "2048", "4096: sharper in pitch"};
            for (int i = 0; i < 3; i++) {
                int n = sizes[i];
                sub->addChild(createCheckMenuItem(notes[i], "",
                    [=]() { return m->fftSize == n; }, [=]() { m->fftSize = n; }));
            }
        }));
        menu->addChild(createSubmenuItem("Wavecycle stereo", m->linked ? "Linked" : "Per channel", [=](Menu* sub) {
            sub->addChild(createCheckMenuItem("Per channel: each side cut at its own crossings", "",
                [=]() { return !m->linked; }, [=]() { m->linked = false; }));
            sub->addChild(createCheckMenuItem("Linked: both sides cut where the mid crosses", "",
                [=]() { return (bool)m->linked; }, [=]() { m->linked = true; }));
        }));
        menu->addChild(createSubmenuItem("Hold input behaviour", m->holdTrigger ? "Trigger" : "Gate", [=](Menu* sub) {
            sub->addChild(createCheckMenuItem("Gate: held while high", "",
                [=]() { return !m->holdTrigger; }, [=]() { m->holdTrigger = false; }));
            sub->addChild(createCheckMenuItem("Trigger: each press turns it on or off", "",
                [=]() { return (bool)m->holdTrigger; }, [=]() { m->holdTrigger = true; }));
        }));
    }
};

Model* modelFarrago = createModel<Farrago, FarragoWidget>("farrago");
