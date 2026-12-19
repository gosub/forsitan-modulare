// locus - a field recording in a box. Procedural environments: one engine
// per synthesis mechanism (rain, running water, wind, fire, insects...),
// AMOUNT shared by all, four knobs of the engine's own, VARIANT for what the
// engine sounds through (a surface, a place, a species).
// The engines live in src/locus/ and need no Rack; this file is the module.
#include "forsitan.hpp"
#include "locus/core.hpp"

#include <atomic>
#include <cctype>

namespace {

// LEVEL: a square law, 0 dB at the default, +6 dB at the top. The display
// shows dB; typing a dB value sets it.
float levelGain(float v) { return 2.f * v * v; }
float levelKnob(float g) { return std::sqrt(std::max(0.f, g) * 0.5f); }

struct LevelQuantity : ParamQuantity {
    float getDisplayValue() override {
        float g = levelGain(getValue());
        if (g <= 1e-5f) return -100.f;
        // to a thousandth of a dB: the default's float error (sqrt(0.5)
        // squared and doubled is not exactly 1) would show as -5.2e-07;
        // + 0 turns the -0 that rounding leaves into 0
        return std::round(20.f * std::log10(g) * 1000.f) / 1000.f + 0.f;
    }
    void setDisplayValue(float db) override { setValue(levelKnob(std::pow(10.f, db / 20.f))); }
};

} // namespace

struct Locus : Module {
    enum ParamId {
        ENGINE_PARAM,
        AMOUNT_PARAM,
        P1_PARAM,
        P2_PARAM,
        P3_PARAM,
        P4_PARAM,
        VARIANT_PARAM,
        AMOUNT_ATT_PARAM,
        P1_ATT_PARAM,
        P2_ATT_PARAM,
        P3_ATT_PARAM,
        P4_ATT_PARAM,
        VARIANT_ATT_PARAM,
        LEVEL_PARAM,
        PARAMS_LEN
    };
    enum InputId {
        AMOUNT_INPUT,
        P1_INPUT,
        P2_INPUT,
        P3_INPUT,
        P4_INPUT,
        VARIANT_INPUT,
        INPUTS_LEN
    };
    enum OutputId {
        EVENT_OUTPUT,
        OUT_L_OUTPUT,
        OUT_R_OUTPUT,
        OUTPUTS_LEN
    };
    enum LightId {
        EVENT_LIGHT,
        L_LIGHT,
        R_LIGHT,
        LIGHTS_LEN
    };

    locus::Core core;
    bool fixedSeed = false;
    uint32_t seed = 1;
    int quality = 1;
    float width = 1.f;
    // the engine the parameter names were last written for (UI thread)
    int labelledEngine = -1;
    // a reseed asked for from the menu, done by process()
    std::atomic<bool> reseedRequest{false};

    // VARIANT's tooltip names the variant the knob points at; typing a
    // variant's name, or its number, sets it.
    struct VariantQuantity : ParamQuantity {
        const locus::Engine* engine() {
            Locus* m = reinterpret_cast<Locus*>(module);
            return m ? m->core.engines[m->engineIndex()] : nullptr;
        }
        std::string getDisplayValueString() override {
            const locus::Engine* en = engine();
            if (!en || !en->variantCount()) return "none";
            return en->variantName(variantAt(getValue(), en->variantCount()));
        }
        void setDisplayValueString(std::string s) override {
            const locus::Engine* en = engine();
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

    dsp::PulseGenerator eventPulse;
    float meterL = 0.f, meterR = 0.f;
    dsp::ClockDivider lightDivider;

    Locus() {
        config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
        configSwitch(ENGINE_PARAM, 0.f, 19.f, 0.f, "Engine", {"Rain", "Water", "Surf", "Wind", "Foliage", "Fire", "Thunder", "Birds", "Insects", "Buzz", "Frogs", "Traffic", "Train", "Aircraft", "Footsteps", "Motor", "Machinery", "Fan", "Electric", "Scenes"});
        configParam(AMOUNT_PARAM, 0.f, 1.f, 0.5f, "Amount", "%", 0.f, 100.f);
        configParam(P1_PARAM, 0.f, 1.f, 0.5f, "P1", "%", 0.f, 100.f);
        configParam(P2_PARAM, 0.f, 1.f, 0.5f, "P2", "%", 0.f, 100.f);
        configParam(P3_PARAM, 0.f, 1.f, 0.5f, "P3", "%", 0.f, 100.f);
        configParam(P4_PARAM, 0.f, 1.f, 0.5f, "P4", "%", 0.f, 100.f);
        configParam<VariantQuantity>(VARIANT_PARAM, 0.f, 1.f, 0.f, "Variant");
        configParam(AMOUNT_ATT_PARAM, -1.f, 1.f, 0.f, "Amount CV", "%", 0.f, 100.f);
        configParam(P1_ATT_PARAM, -1.f, 1.f, 0.f, "P1 CV", "%", 0.f, 100.f);
        configParam(P2_ATT_PARAM, -1.f, 1.f, 0.f, "P2 CV", "%", 0.f, 100.f);
        configParam(P3_ATT_PARAM, -1.f, 1.f, 0.f, "P3 CV", "%", 0.f, 100.f);
        configParam(P4_ATT_PARAM, -1.f, 1.f, 0.f, "P4 CV", "%", 0.f, 100.f);
        configParam(VARIANT_ATT_PARAM, -1.f, 1.f, 0.f, "Variant CV", "%", 0.f, 100.f);
        configParam<LevelQuantity>(LEVEL_PARAM, 0.f, 1.f, 0.70710678f, "Level", " dB");
        configInput(AMOUNT_INPUT, "Amount CV");
        configInput(P1_INPUT, "P1 CV");
        configInput(P2_INPUT, "P2 CV");
        configInput(P3_INPUT, "P3 CV");
        configInput(P4_INPUT, "P4 CV");
        configInput(VARIANT_INPUT, "Variant CV");
        configOutput(EVENT_OUTPUT, "Event trigger");
        configOutput(OUT_L_OUTPUT, "Left (mono sum when right is unpatched)");
        configOutput(OUT_R_OUTPUT, "Right");
        paramQuantities[ENGINE_PARAM]->snapEnabled = true;
        lightDivider.setDivision(64);
        seed = random::u32();
        core.reseed(seed);
    }

    void onSampleRateChange(const SampleRateChangeEvent& e) override { core.setSampleRate(e.sampleRate); }

    void onReset(const ResetEvent& e) override {
        Module::onReset(e);
        fixedSeed = false;
        quality = 1;
        width = 1.f;
    }

    // Applied on load and when the seed changes from the menu. A fixed seed
    // plays the same patch the same way every time it is opened.
    void applySeed() {
        if (!fixedSeed) seed = random::u32();
        core.reseed(seed);
    }

    int engineIndex() {
        return clamp((int)std::round(params[ENGINE_PARAM].getValue()), 0, locus::kEngineCount - 1);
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

    float control(int param, int att, int input) {
        float v = params[param].getValue();
        if (inputs[input].isConnected()) v += params[att].getValue() * inputs[input].getVoltage() / 10.f;
        return clamp(v, 0.f, 1.f);
    }

    void process(const ProcessArgs& args) override {
        if (reseedRequest.exchange(false)) core.reseed(seed);
        int e = engineIndex();
        core.select(e, variantIndex());
        core.quality = quality;
        core.width = width;
        core.level = levelGain(params[LEVEL_PARAM].getValue());

        locus::Controls c;
        c.amount = control(AMOUNT_PARAM, AMOUNT_ATT_PARAM, AMOUNT_INPUT);
        c.p[0] = control(P1_PARAM, P1_ATT_PARAM, P1_INPUT);
        c.p[1] = control(P2_PARAM, P2_ATT_PARAM, P2_INPUT);
        c.p[2] = control(P3_PARAM, P3_ATT_PARAM, P3_INPUT);
        c.p[3] = control(P4_PARAM, P4_ATT_PARAM, P4_INPUT);

        float l, r;
        bool ev;
        core.tick(c, l, r, ev);
        if (!outputs[OUT_R_OUTPUT].isConnected()) l = 0.5f * (l + r);
        outputs[OUT_L_OUTPUT].setVoltage(l);
        outputs[OUT_R_OUTPUT].setVoltage(r);
        if (ev) eventPulse.trigger(1e-3f);
        bool pulse = eventPulse.process(args.sampleTime);
        outputs[EVENT_OUTPUT].setVoltage(pulse ? 10.f : 0.f);

        meterL = std::max(std::fabs(l), meterL * 0.9995f);
        meterR = std::max(std::fabs(r), meterR * 0.9995f);
        if (lightDivider.process()) {
            float dt = args.sampleTime * lightDivider.getDivision();
            lights[EVENT_LIGHT].setBrightnessSmooth(pulse ? 1.f : 0.f, dt * 4.f);
            lights[L_LIGHT].setBrightness(clamp(meterL / 8.f, 0.f, 1.f));
            lights[R_LIGHT].setBrightness(clamp(meterR / 8.f, 0.f, 1.f));
        }
    }

    json_t* dataToJson() override {
        json_t* root = json_object();
        json_object_set_new(root, "fixedSeed", json_boolean(fixedSeed));
        json_object_set_new(root, "seed", json_integer(seed));
        json_object_set_new(root, "quality", json_integer(quality));
        json_object_set_new(root, "width", json_real(width));
        return root;
    }

    void dataFromJson(json_t* root) override {
        json_t* j;
        if ((j = json_object_get(root, "fixedSeed"))) fixedSeed = json_boolean_value(j);
        if ((j = json_object_get(root, "seed"))) seed = (uint32_t)json_integer_value(j);
        if ((j = json_object_get(root, "quality"))) quality = clamp((int)json_integer_value(j), 0, 2);
        if ((j = json_object_get(root, "width"))) width = clamp((float)json_number_value(j), 0.f, 1.f);
        // the engine and variant are known now; start from the saved seed
        core.select(engineIndex(), variantIndex());
        core.cur = core.want;
        core.curVariant = core.wantVariant;
        applySeed();
    }
};

namespace {

const NVGcolor kYellow = nvgRGB(0xff, 0xd5, 0x00);
const NVGcolor kGrey = nvgRGB(0xe5, 0xe5, 0xe5);

std::shared_ptr<Font> displayFont() {
    return APP->window->loadFont(asset::system("res/fonts/ShareTechMono-Regular.ttf"));
}

void displayBox(const Widget::DrawArgs& args, Vec size) {
    nvgBeginPath(args.vg);
    nvgRoundedRect(args.vg, 0.f, 0.f, size.x, size.y, 2.f);
    nvgFillColor(args.vg, nvgRGB(0x11, 0x11, 0x11));
    nvgFill(args.vg);
    nvgStrokeColor(args.vg, nvgRGB(0x55, 0x55, 0x55));
    nvgStrokeWidth(args.vg, 0.8f);
    nvgStroke(args.vg);
}

// The engine and its variant, at the top.
struct LocusDisplay : TransparentWidget {
    Locus* module = nullptr;
    void draw(const DrawArgs& args) override { displayBox(args, box.size); }
    void drawLayer(const DrawArgs& args, int layer) override {
        if (layer != 1) return;
        std::shared_ptr<Font> font = displayFont();
        if (!font) return;
        std::string top = "Rain", bottom = "Leaves";
        if (module) {
            int e = module->engineIndex();
            const locus::Engine* en = module->core.engines[e];
            top = en->name();
            bottom = en->variantCount() ? en->variantName(module->variantIndex()) : "";
        }
        nvgFontFaceId(args.vg, font->handle);
        nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
        nvgFontSize(args.vg, 14.f);
        nvgFillColor(args.vg, kYellow);
        nvgText(args.vg, box.size.x * 0.5f, box.size.y * 0.32f, top.c_str(), NULL);
        nvgFontSize(args.vg, 11.f);
        nvgFillColor(args.vg, kGrey);
        nvgText(args.vg, box.size.x * 0.5f, box.size.y * 0.72f, bottom.c_str(), NULL);
    }
};

// The name of one knob, which changes with the engine: AMOUNT (k = 0),
// P1-P4 (1-4), VARIANT (5), which shows the variant's name.
struct KnobLabel : TransparentWidget {
    Locus* module = nullptr;
    int k = 0;
    void draw(const DrawArgs& args) override { displayBox(args, box.size); }
    void drawLayer(const DrawArgs& args, int layer) override {
        if (layer != 1) return;
        std::shared_ptr<Font> font = displayFont();
        if (!font) return;
        // the browser preview has no module: Rain's labels, as src/locus/rain.hpp names them
        static const char* fallback[6] = {"intensity", "drop", "wash", "patter", "wind", "Leaves"};
        std::string t = fallback[k];
        if (module) {
            const locus::Engine* en = module->core.engines[module->engineIndex()];
            if (k == 0) t = en->amountLabel();
            else if (k < 5) t = en->paramLabel(k - 1);
            else t = en->variantCount() ? en->variantName(module->variantIndex()) : "-";
        }
        nvgFontFaceId(args.vg, font->handle);
        // shrink a long name (a variant like "Air conditioner") to the strip
        nvgFontSize(args.vg, 10.f);
        float w = nvgTextBounds(args.vg, 0.f, 0.f, t.c_str(), NULL, NULL);
        float room = box.size.x - 4.f;
        if (w > room) nvgFontSize(args.vg, 10.f * room / w);
        nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
        nvgFillColor(args.vg, k == 0 || k == 5 ? kYellow : kGrey);
        nvgText(args.vg, box.size.x * 0.5f, box.size.y * 0.55f, t.c_str(), NULL);
    }
};

} // namespace

// VARIANT's names change with the engine, so its right-click menu lists
// them: one click picks a variant, no name has to be known to type it.
struct VariantKnob : RoundBlackKnob {
    void appendContextMenu(Menu* menu) override {
        Locus* m = dynamic_cast<Locus*>(module);
        if (!m) return;
        const locus::Engine* en = m->core.engines[m->engineIndex()];
        int n = en->variantCount();
        if (!n) return;
        menu->addChild(new MenuSeparator);
        menu->addChild(createMenuLabel(std::string(en->name()) + " variants"));
        for (int v = 0; v < n; v++)
            menu->addChild(createCheckMenuItem(en->variantName(v), "",
                [=]() { return m->variantIndex() == v; },
                [=]() { m->params[Locus::VARIANT_PARAM].setValue((v + 0.5f) / n); }));
    }
};

struct LocusWidget : ModuleWidget {
    LocusWidget(Locus* module) {
        setModule(module);
        setPanel(createPanel(asset::plugin(pluginInstance, "res/locus.svg")));

        // Drawn in code, so the panel audit cannot see them: the display
        // takes x 24.5..76.5, y 12.85..25.85 mm, centred on ENGINE and
        // its label; the six knob names sit in strips
        // 3.6 mm tall centred 10.7 mm below each knob's centre. VARIANT
        // (k 5) takes the first slot, under ENGINE; AMOUNT and P1-P4 the
        // other five.
        LocusDisplay* display = new LocusDisplay;
        display->module = module;
        display->box.pos = mm2px(Vec(24.5f, 12.85f));
        display->box.size = mm2px(Vec(52.f, 13.f));
        addChild(display);
        static const float kx[3] = {16.5f, 40.64f, 64.78f};
        static const float ky[2] = {42.f, 77.f};
        for (int k = 0; k < 6; k++) {
            int slot = (k + 1) % 6;
            KnobLabel* l = new KnobLabel;
            l->module = module;
            l->k = k;
            l->box.pos = mm2px(Vec(kx[slot % 3] - 10.f, ky[slot / 3] + 8.9f));
            l->box.size = mm2px(Vec(20.f, 3.6f));
            addChild(l);
        }

// @layout:begin locus 81.28 128.5 svg=tools/panels/gen_locus_panel.py
// @elem SCREW_TL ScrewSilver 3.5 screw "" 0.0
// @elem SCREW_TR ScrewSilver 3.5 screw "" 0.0
// @elem SCREW_BL ScrewSilver 3.5 screw "" 0.0
// @elem SCREW_BR ScrewSilver 3.5 screw "" 0.0
// @elem ENGINE_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem AMOUNT_PARAM RoundBigBlackKnob 7.62 param "" 0.0
// @elem P1_PARAM RoundBigBlackKnob 7.62 param "" 0.0
// @elem P2_PARAM RoundBigBlackKnob 7.62 param "" 0.0
// @elem P3_PARAM RoundBigBlackKnob 7.62 param "" 0.0
// @elem P4_PARAM RoundBigBlackKnob 7.62 param "" 0.0
// @elem VARIANT_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem AMOUNT_ATT_PARAM Trimpot 3.03 param "" 0.0
// @elem P1_ATT_PARAM Trimpot 3.03 param "" 0.0
// @elem P2_ATT_PARAM Trimpot 3.03 param "" 0.0
// @elem P3_ATT_PARAM Trimpot 3.03 param "" 0.0
// @elem P4_ATT_PARAM Trimpot 3.03 param "" 0.0
// @elem VARIANT_ATT_PARAM Trimpot 3.03 param "" 0.0
// @elem AMOUNT_INPUT PJ301MPort 4.01 input "" 0.0
// @elem P1_INPUT PJ301MPort 4.01 input "" 0.0
// @elem P2_INPUT PJ301MPort 4.01 input "" 0.0
// @elem P3_INPUT PJ301MPort 4.01 input "" 0.0
// @elem P4_INPUT PJ301MPort 4.01 input "" 0.0
// @elem VARIANT_INPUT PJ301MPort 4.01 input "" 0.0
// @elem LEVEL_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem EVENT_OUTPUT PJ301MPort 4.01 output "" 0.0
// @elem OUT_L_OUTPUT PJ301MPort 4.01 output "" 0.0
// @elem OUT_R_OUTPUT PJ301MPort 4.01 output "" 0.0
// @elem EVENT_LIGHT SmallLight 1.0 light "" 0.0
// @elem L_LIGHT SmallLight 1.0 light "" 0.0
// @elem R_LIGHT SmallLight 1.0 light "" 0.0
// @elem LABEL_ENGINE label 0.0 label "engine" 0.0 16.50 26.00
// @elem LABEL_LEVEL label 0.0 label "level" 0.0 14.00 115.50
// @elem BOX_EVENT panel_box 7.0 box "" 0.0 33.00 109.00
// @elem BOX_L panel_box 7.0 box "" 0.0 52.00 109.00
// @elem BOX_R panel_box 7.0 box "" 0.0 67.50 109.00
// @elem LABEL_EVENT label 0.0 label "event" 0.0 33.00 114.50
// @elem LABEL_L label 0.0 label "L" 0.0 52.00 114.50
// @elem LABEL_R label 0.0 label "R" 0.0 67.50 114.50
// @elem LOGO forsitan_logo 0.0 logo "" 0.0 40.64 122.50
        addChild(createWidget<ScrewSilver>(mm2px(Vec(2.54f, 0.00f)))); // SCREW_TL
        addChild(createWidget<ScrewSilver>(mm2px(Vec(73.66f, 0.00f)))); // SCREW_TR
        addChild(createWidget<ScrewSilver>(mm2px(Vec(2.54f, 123.42f)))); // SCREW_BL
        addChild(createWidget<ScrewSilver>(mm2px(Vec(73.66f, 123.42f)))); // SCREW_BR
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(16.50f, 17.50f)), module, Locus::ENGINE_PARAM));
        addParam(createParamCentered<RoundBigBlackKnob>(mm2px(Vec(40.64f, 42.00f)), module, Locus::AMOUNT_PARAM));
        addParam(createParamCentered<RoundBigBlackKnob>(mm2px(Vec(64.78f, 42.00f)), module, Locus::P1_PARAM));
        addParam(createParamCentered<RoundBigBlackKnob>(mm2px(Vec(16.50f, 77.00f)), module, Locus::P2_PARAM));
        addParam(createParamCentered<RoundBigBlackKnob>(mm2px(Vec(40.64f, 77.00f)), module, Locus::P3_PARAM));
        addParam(createParamCentered<RoundBigBlackKnob>(mm2px(Vec(64.78f, 77.00f)), module, Locus::P4_PARAM));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(16.50f, 42.00f)), module, Locus::VARIANT_PARAM));
        addParam(createParamCentered<Trimpot>(mm2px(Vec(35.64f, 60.00f)), module, Locus::AMOUNT_ATT_PARAM));
        addParam(createParamCentered<Trimpot>(mm2px(Vec(59.78f, 60.00f)), module, Locus::P1_ATT_PARAM));
        addParam(createParamCentered<Trimpot>(mm2px(Vec(11.50f, 95.00f)), module, Locus::P2_ATT_PARAM));
        addParam(createParamCentered<Trimpot>(mm2px(Vec(35.64f, 95.00f)), module, Locus::P3_ATT_PARAM));
        addParam(createParamCentered<Trimpot>(mm2px(Vec(59.78f, 95.00f)), module, Locus::P4_ATT_PARAM));
        addParam(createParamCentered<Trimpot>(mm2px(Vec(11.50f, 60.00f)), module, Locus::VARIANT_ATT_PARAM));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(45.14f, 60.00f)), module, Locus::AMOUNT_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(69.28f, 60.00f)), module, Locus::P1_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(21.00f, 95.00f)), module, Locus::P2_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(45.14f, 95.00f)), module, Locus::P3_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(69.28f, 95.00f)), module, Locus::P4_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(21.00f, 60.00f)), module, Locus::VARIANT_INPUT));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(14.00f, 107.00f)), module, Locus::LEVEL_PARAM));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(33.00f, 107.00f)), module, Locus::EVENT_OUTPUT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(52.00f, 107.00f)), module, Locus::OUT_L_OUTPUT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(67.50f, 107.00f)), module, Locus::OUT_R_OUTPUT));
        addChild(createLightCentered<SmallLight<YellowLight>>(mm2px(Vec(38.00f, 104.00f)), module, Locus::EVENT_LIGHT));
        addChild(createLightCentered<SmallLight<GreenLight>>(mm2px(Vec(57.00f, 104.00f)), module, Locus::L_LIGHT));
        addChild(createLightCentered<SmallLight<GreenLight>>(mm2px(Vec(72.50f, 104.00f)), module, Locus::R_LIGHT));
        // @layout:end

        // the layout places a stock knob; VARIANT's own takes its place
        if (ParamWidget* stock = getParam(Locus::VARIANT_PARAM)) {
            Vec c = stock->box.getCenter();
            removeChild(stock);
            delete stock;
            addParam(createParamCentered<VariantKnob>(c, module, Locus::VARIANT_PARAM));
        }
    }

    // The P knobs' names follow the engine. ParamQuantity names are
    // strings, so they are written here, on the UI thread, not in process().
    void step() override {
        ModuleWidget::step();
        Locus* m = dynamic_cast<Locus*>(module);
        if (!m) return;
        int e = m->engineIndex();
        if (e == m->labelledEngine) return;
        m->labelledEngine = e;
        const locus::Engine* en = m->core.engines[e];
        auto cap = [](std::string s) {
            if (!s.empty()) s[0] = (char)std::toupper((unsigned char)s[0]);
            return s;
        };
        const int ids[4] = {Locus::P1_PARAM, Locus::P2_PARAM, Locus::P3_PARAM, Locus::P4_PARAM};
        const int atts[4] = {Locus::P1_ATT_PARAM, Locus::P2_ATT_PARAM, Locus::P3_ATT_PARAM, Locus::P4_ATT_PARAM};
        const int ins[4] = {Locus::P1_INPUT, Locus::P2_INPUT, Locus::P3_INPUT, Locus::P4_INPUT};
        m->paramQuantities[Locus::AMOUNT_PARAM]->name = "Amount: " + cap(en->amountLabel());
        for (int i = 0; i < 4; i++) {
            std::string n = cap(en->paramLabel(i));
            m->paramQuantities[ids[i]]->name = n;
            m->paramQuantities[atts[i]]->name = n + " CV";
            m->inputInfos[ins[i]]->name = n + " CV";
        }
    }

    void appendContextMenu(Menu* menu) override {
        Locus* m = dynamic_cast<Locus*>(module);
        if (!m) return;
        menu->addChild(new MenuSeparator);

        // engines, grouped by family
        menu->addChild(createSubmenuItem("Engine", m->core.engines[m->engineIndex()]->name(), [=](Menu* sub) {
            const char* family = "";
            for (int i = 0; i < locus::kEngineCount; i++) {
                const locus::Engine* en = m->core.engines[i];
                if (std::strcmp(en->family(), family)) {
                    family = en->family();
                    sub->addChild(createMenuLabel(family));
                }
                sub->addChild(createCheckMenuItem(en->name(), "",
                    [=]() { return m->engineIndex() == i; },
                    [=]() { m->params[Locus::ENGINE_PARAM].setValue((float)i); }));
            }
        }));

        int e = m->engineIndex();
        const locus::Engine* en = m->core.engines[e];
        if (en->variantCount()) {
            int n = en->variantCount();
            menu->addChild(createSubmenuItem("Variant", en->variantName(m->variantIndex()), [=](Menu* sub) {
                for (int v = 0; v < n; v++)
                    sub->addChild(createCheckMenuItem(en->variantName(v), "",
                        [=]() { return m->variantIndex() == v; },
                        [=]() { m->params[Locus::VARIANT_PARAM].setValue((v + 0.5f) / n); }));
            }));
        }

        menu->addChild(createSubmenuItem("Seed", m->fixedSeed ? string::f("fixed %u", m->seed) : "random at load", [=](Menu* sub) {
            sub->addChild(createCheckMenuItem("Random at every load", "",
                [=]() { return !m->fixedSeed; }, [=]() { m->fixedSeed = false; }));
            sub->addChild(createCheckMenuItem("Fixed: the patch sounds the same each time", "",
                [=]() { return m->fixedSeed; }, [=]() { m->fixedSeed = true; }));
            sub->addChild(createMenuItem("New seed now", "", [=]() {
                m->seed = random::u32();
                m->reseedRequest = true;
            }));
        }));
        menu->addChild(createIndexPtrSubmenuItem("Quality", {"Eco", "Normal", "High"}, &m->quality));
        menu->addChild(createSubmenuItem("Stereo width", string::f("%d%%", (int)std::round(m->width * 100.f)), [=](Menu* sub) {
            static const int w[5] = {0, 25, 50, 75, 100};
            for (int i = 0; i < 5; i++)
                sub->addChild(createCheckMenuItem(string::f("%d%%", w[i]), "",
                    [=]() { return (int)std::round(m->width * 100.f) == w[i]; },
                    [=]() { m->width = w[i] / 100.f; }));
        }));
    }
};

Model* modelLocus = createModel<Locus, LocusWidget>("locus");
