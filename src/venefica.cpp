// venefica.cpp - VCV Rack 2 module
// venefica (Latin: a witch, a maker of potions) is a clone of two Make Noise
// instruments designed with Alessandro Cortini: Bruxa's Time/Filter
// experiment, a PT2399 delay line with filters inside its feedback, fed by
// Strega's own oscillator, the Strega Tones, and its Activation. Substances
// are activated, dripped into time, filtered, absorbed into the earth, and
// what is left is blended back with what went in.
//
// The engine lives in src/venefica/venefica.hpp, is specified by
// doc/design/venefica.md (which says what the manuals document and what is
// inference), and is measured by test/venefica_probe.
//
// Controls:
//   Tones      : TONIC, FINE, V/OCT, TONES (+ attenuverter and CV), TONIC MOD
//                (a combo: the experiment's own audio into the pitch, or the
//                depth of its jack once patched)
//   Activation : CONSTANT, INTERF (the experiment's audio into the tones'
//                level), attenuverter and CV
//   Input      : IN, LEVEL (summed with the tones, never replacing them)
//   Time       : TIME (CW faster and shorter), FINE, MOD (attenuator and jack,
//                normalled to SUB), CV (attenuverter and jack), UNITY (10 V the
//                whole knob, no attenuator)
//   Loop       : DECAY (+ CV), FILTER and ABSORB (+ attenuverter and CV each)
//   Out        : BLEND (+ CV, a combo: patched, the knob scales it), OUT, CORE,
//                SUB, CV OUT and INTERFERENCE, each of the last two lit

#include "forsitan.hpp"
#include "venefica/venefica.hpp"

namespace {

const int kLightDivision = 32;

// A non-finite voltage reads as zero.
float finite(float v) { return std::isfinite(v) ? v : 0.f; }

}  // namespace

struct Venefica : Module {
    enum ParamId {
        TONIC_PARAM, FINE_PARAM, TONES_PARAM, TONES_ATV_PARAM, TONIC_MOD_PARAM,
        CONSTANT_PARAM, INTERF_PARAM, ACT_ATV_PARAM, LEVEL_PARAM,
        TIME_PARAM, TIME_FINE_PARAM, TIME_MOD_PARAM, TIME_ATV_PARAM,
        DECAY_PARAM, FILTER_PARAM, FILTER_ATV_PARAM, ABSORB_PARAM, ABSORB_ATV_PARAM,
        BLEND_PARAM,
        PARAMS_LEN
    };
    enum InputId {
        VOCT_INPUT, TONES_INPUT, TONIC_MOD_INPUT, ACT_INPUT, IN_INPUT,
        TIME_MOD_INPUT, TIME_INPUT, TIME_UNITY_INPUT, DECAY_INPUT,
        FILTER_INPUT, ABSORB_INPUT, BLEND_INPUT,
        INPUTS_LEN
    };
    enum OutputId {
        CORE_OUTPUT, SUB_OUTPUT, CV_OUTPUT, INTERF_OUTPUT, OUT_OUTPUT,
        OUTPUTS_LEN
    };
    enum LightId {
        CV_LIGHT, INTERF_LIGHT,
        LIGHTS_LEN
    };

    venefica::Engine engine;
    venefica::Controls ctl;
    dsp::ClockDivider lightDivider;
    float cvPeak = 0.f, interfLevel = 0.f;

    Venefica() {
        config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
        // one literal line per control: tools/audition/modspec reads the
        // defaults from them
        configParam(TONIC_PARAM, 0.f, 1.f, 0.5f, "Tonic", " Hz", 500.f, 20.f);
        configParam(FINE_PARAM, -1.f, 1.f, 0.f, "Tonic fine", " semitones", 0.f, 6.f);
        configParam(TONES_PARAM, 0.f, 1.f, 0.5f, "Tones (triangle, saw, pulse+sub, folded square)", "%", 0.f, 100.f);
        configParam(TONES_ATV_PARAM, -1.f, 1.f, 0.f, "Tones CV attenuverter", "%", 0.f, 100.f);
        configParam(TONIC_MOD_PARAM, 0.f, 1.f, 0.f, "Tonic mod (the experiment into the pitch; patched, the jack's depth)", "%", 0.f, 100.f);
        configParam(CONSTANT_PARAM, 0.f, 1.f, 0.5f, "Activation constant (the tones' level)", "%", 0.f, 100.f);
        configParam(INTERF_PARAM, 0.f, 1.f, 0.f, "Activation interference (the experiment into the tones' level)", "%", 0.f, 100.f);
        configParam(ACT_ATV_PARAM, -1.f, 1.f, 0.f, "Activation CV attenuverter", "%", 0.f, 100.f);
        configParam(LEVEL_PARAM, 0.f, 1.f, 0.5f, "Input level (unity at noon, +12 dB at full)", "%", 0.f, 100.f);
        configParam(TIME_PARAM, 0.f, 1.f, 0.5f, "Time (clockwise faster and shorter)", " ms", 0.00625f, 4000.f);
        configParam(TIME_FINE_PARAM, -1.f, 1.f, 0.f, "Time fine", " oct", 0.f, 0.5f);
        configParam(TIME_MOD_PARAM, 0.f, 1.f, 0.f, "Time mod (normalled to SUB)", "%", 0.f, 100.f);
        configParam(TIME_ATV_PARAM, -1.f, 1.f, 0.f, "Time CV attenuverter", "%", 0.f, 100.f);
        configParam(DECAY_PARAM, 0.f, 1.f, 0.5f, "Decay (a handful of repeats to infinity)", "%", 0.f, 100.f);
        configParam(FILTER_PARAM, 0.f, 1.f, 0.75f, "Filter", " Hz", 600.f, 30.f);
        configParam(FILTER_ATV_PARAM, -1.f, 1.f, 0.f, "Filter CV attenuverter (1 V/oct at full)", "%", 0.f, 100.f);
        configParam(ABSORB_PARAM, 0.f, 1.f, 0.2f, "Absorb (the lows taken into the earth)", " Hz", 300.f, 10.f);
        configParam(ABSORB_ATV_PARAM, -1.f, 1.f, 0.f, "Absorb CV attenuverter", "%", 0.f, 100.f);
        configParam(BLEND_PARAM, 0.f, 1.f, 0.5f, "Blend (dry .. experiment; patched, the CV's depth)", "%", 0.f, 100.f);

        configInput(VOCT_INPUT, "Tonic V/oct");
        configInput(TONES_INPUT, "Tones CV");
        configInput(TONIC_MOD_INPUT, "Tonic mod (AC coupled, 1 V/oct at full)");
        configInput(ACT_INPUT, "Activation CV (5 V covers the knob)");
        configInput(IN_INPUT, "Signal (summed with the tones)");
        configInput(TIME_MOD_INPUT, "Time mod (AC coupled, normalled to SUB)");
        configInput(TIME_INPUT, "Time CV");
        configInput(TIME_UNITY_INPUT, "Time unity (10 V the whole knob, no attenuator)");
        configInput(DECAY_INPUT, "Decay CV (10 V the whole knob)");
        configInput(FILTER_INPUT, "Filter CV");
        configInput(ABSORB_INPUT, "Absorb CV");
        configInput(BLEND_INPUT, "Blend CV (0..5 V, scaled by the knob)");
        configOutput(CORE_OUTPUT, "Tones core (triangle)");
        configOutput(SUB_OUTPUT, "Sub (a third and a quarter of the tonic)");
        configOutput(CV_OUTPUT, "CV: the experiment's envelope, centred on 0 V");
        configOutput(INTERF_OUTPUT, "Interference: the experiment's taps compared");
        configOutput(OUT_OUTPUT, "Out");
        configLight(CV_LIGHT, "CV");
        configLight(INTERF_LIGHT, "Interference");
        configBypass(IN_INPUT, OUT_OUTPUT);

        lightDivider.setDivision(kLightDivision);
        engine.setSampleRate(APP ? APP->engine->getSampleRate() : 48000.f);
    }

    void onSampleRateChange(const SampleRateChangeEvent& e) override {
        engine.setSampleRate(e.sampleRate);
    }

    void onReset(const ResetEvent& e) override {
        Module::onReset(e);
        engine.reset();
    }

    float in(int id) { return finite(inputs[id].getVoltage()); }
    float knob(int id) { return params[id].getValue(); }

    void readControls() {
        ctl.tonic = knob(TONIC_PARAM);
        ctl.fine = knob(FINE_PARAM);
        ctl.tones = knob(TONES_PARAM);
        ctl.tonesAtv = knob(TONES_ATV_PARAM);
        ctl.tonicMod = knob(TONIC_MOD_PARAM);
        ctl.voct = in(VOCT_INPUT);
        ctl.tonesCv = in(TONES_INPUT);
        ctl.tonicModPatched = inputs[TONIC_MOD_INPUT].isConnected();
        ctl.tonicModIn = in(TONIC_MOD_INPUT);
        ctl.constant = knob(CONSTANT_PARAM);
        ctl.interf = knob(INTERF_PARAM);
        ctl.actAtv = knob(ACT_ATV_PARAM);
        ctl.actCv = in(ACT_INPUT);
        ctl.level = knob(LEVEL_PARAM);
        ctl.time = knob(TIME_PARAM);
        ctl.timeFine = knob(TIME_FINE_PARAM);
        ctl.timeMod = knob(TIME_MOD_PARAM);
        ctl.timeAtv = knob(TIME_ATV_PARAM);
        ctl.timeModPatched = inputs[TIME_MOD_INPUT].isConnected();
        ctl.timeModIn = in(TIME_MOD_INPUT);
        ctl.timeCv = in(TIME_INPUT);
        ctl.timeUnity = in(TIME_UNITY_INPUT);
        ctl.decay = knob(DECAY_PARAM);
        ctl.decayCv = in(DECAY_INPUT);
        ctl.filter = knob(FILTER_PARAM);
        ctl.filterAtv = knob(FILTER_ATV_PARAM);
        ctl.filterCv = in(FILTER_INPUT);
        ctl.absorb = knob(ABSORB_PARAM);
        ctl.absorbAtv = knob(ABSORB_ATV_PARAM);
        ctl.absorbCv = in(ABSORB_INPUT);
        ctl.blend = knob(BLEND_PARAM);
        ctl.blendPatched = inputs[BLEND_INPUT].isConnected();
        ctl.blendCv = in(BLEND_INPUT);
    }

    void process(const ProcessArgs& args) override {
        readControls();
        venefica::Output o = engine.process(ctl, in(IN_INPUT));
        outputs[CORE_OUTPUT].setVoltage(o.core);
        outputs[SUB_OUTPUT].setVoltage(o.sub);
        outputs[CV_OUTPUT].setVoltage(o.cv);
        outputs[INTERF_OUTPUT].setVoltage(o.interference);
        outputs[OUT_OUTPUT].setVoltage(clamp(o.out, -10.f, 10.f));

        // the T/F activity window: CV OUT's size, INTERFERENCE's share high
        cvPeak = std::max(cvPeak, std::fabs(o.cv));
        interfLevel += o.interference > 0.f ? 1.f : 0.f;
        if (lightDivider.process()) {
            float dt = args.sampleTime * kLightDivision;
            lights[CV_LIGHT].setBrightnessSmooth(cvPeak / 5.f, dt);
            lights[INTERF_LIGHT].setBrightnessSmooth(interfLevel / kLightDivision, dt);
            cvPeak = 0.f;
            interfLevel = 0.f;
        }
    }
};

struct VeneficaWidget : ModuleWidget {
    VeneficaWidget(Venefica* module) {
        setModule(module);
        setPanel(createPanel(asset::plugin(pluginInstance, "res/venefica.svg")));

        // @layout:begin venefica 121.92 128.5
// @elem SCREW_TL ScrewSilver 3.5 screw "" 0.0
// @elem SCREW_TR ScrewSilver 3.5 screw "" 0.0
// @elem SCREW_BL ScrewSilver 3.5 screw "" 0.0
// @elem SCREW_BR ScrewSilver 3.5 screw "" 0.0
// @elem TONIC_PARAM RoundBigBlackKnob 7.62 param "" 0.0
// @elem LABEL_TONIC label 0.0 label "tonic" 0.0 10.50 33.50
// @elem TONIC_MOD_PARAM Trimpot 3.03 param "" 0.0
// @elem TONIC_MOD_INPUT PJ301MPort 4.01 input "" 0.0
// @elem TONES_PARAM RoundBigBlackKnob 7.62 param "" 0.0
// @elem LABEL_TONES label 0.0 label "tones" 0.0 30.50 33.50
// @elem TONES_ATV_PARAM Trimpot 3.03 param "" 0.0
// @elem TONES_INPUT PJ301MPort 4.01 input "" 0.0
// @elem TIME_PARAM RoundBigBlackKnob 7.62 param "" 0.0
// @elem LABEL_TIME label 0.0 label "time" 0.0 50.50 33.50
// @elem TIME_ATV_PARAM Trimpot 3.03 param "" 0.0
// @elem TIME_INPUT PJ301MPort 4.01 input "" 0.0
// @elem DECAY_PARAM RoundBigBlackKnob 7.62 param "" 0.0
// @elem LABEL_DECAY label 0.0 label "decay" 0.0 71.50 33.50
// @elem DECAY_INPUT PJ301MPort 4.01 input "" 0.0
// @elem FILTER_PARAM RoundBigBlackKnob 7.62 param "" 0.0
// @elem LABEL_FILTER label 0.0 label "filter" 0.0 91.50 33.50
// @elem FILTER_ATV_PARAM Trimpot 3.03 param "" 0.0
// @elem FILTER_INPUT PJ301MPort 4.01 input "" 0.0
// @elem ABSORB_PARAM RoundBigBlackKnob 7.62 param "" 0.0
// @elem LABEL_ABSORB label 0.0 label "absorb" 0.0 111.50 33.50
// @elem ABSORB_ATV_PARAM Trimpot 3.03 param "" 0.0
// @elem ABSORB_INPUT PJ301MPort 4.01 input "" 0.0
// @elem FINE_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem LABEL_FINE label 0.0 label "fine" 0.0 10.50 66.50
// @elem CONSTANT_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem LABEL_CONSTANT label 0.0 label "act" 0.0 30.50 66.50
// @elem INTERF_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem LABEL_INTERF label 0.0 label "interf" 0.0 50.50 66.50
// @elem TIME_MOD_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem LABEL_TIME_MOD label 0.0 label "t.mod" 0.0 71.50 66.50
// @elem TIME_FINE_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem LABEL_TIME_FINE label 0.0 label "t.fine" 0.0 91.50 66.50
// @elem BLEND_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem LABEL_BLEND label 0.0 label "blend" 0.0 111.50 66.50
// @elem VOCT_INPUT PJ301MPort 4.01 input "" 0.0
// @elem LABEL_VOCT label 0.0 label "v/oct" 0.0 10.50 80.50
// @elem ACT_ATV_PARAM Trimpot 3.03 param "" 0.0
// @elem ACT_INPUT PJ301MPort 4.01 input "" 0.0
// @elem TIME_MOD_INPUT PJ301MPort 4.01 input "" 0.0
// @elem BLEND_INPUT PJ301MPort 4.01 input "" 0.0
// @elem LEVEL_PARAM Trimpot 3.03 param "" 0.0
// @elem IN_INPUT PJ301MPort 4.01 input "" 0.0
// @elem LABEL_IN label 0.0 label "in" 0.0 10.75 105.50
// @elem CORE_OUTPUT PJ301MPort 4.01 output "" 0.0
// @elem SUB_OUTPUT PJ301MPort 4.01 output "" 0.0
// @elem BOX_TONES panel_box 7.0 box "" 0.0 37.50 100.00 box=26x14
// @elem LABEL_CORE label 0.0 label "core" 0.0 31.00 106.00
// @elem LABEL_SUB label 0.0 label "sub" 0.0 44.00 106.00
// @elem OUT_OUTPUT PJ301MPort 4.01 output "" 0.0
// @elem BOX_OUT panel_box 7.0 box "" 0.0 60.96 100.00
// @elem LABEL_OUT label 0.0 label "out" 0.0 60.96 106.00
// @elem CV_OUTPUT PJ301MPort 4.01 output "" 0.0
// @elem INTERF_OUTPUT PJ301MPort 4.01 output "" 0.0
// @elem BOX_CV panel_box 7.0 box "" 0.0 84.42 100.00 box=26x14
// @elem LABEL_CV label 0.0 label "cv" 0.0 77.92 106.00
// @elem LABEL_INTERF_OUT label 0.0 label "int" 0.0 90.92 106.00
// @elem CV_LIGHT SmallLight 1.0 light "" 0.0
// @elem INTERF_LIGHT SmallLight 1.0 light "" 0.0
// @elem TIME_UNITY_INPUT PJ301MPort 4.01 input "" 0.0
// @elem LABEL_UNITY label 0.0 label "unity" 0.0 111.50 105.50
// @elem LOGO forsitan_logo 0.0 logo "" 0.0 60.96 122.50

        addChild(createWidget<ScrewSilver>(mm2px(Vec(2.54f, 0.00f)))); // SCREW_TL
        addChild(createWidget<ScrewSilver>(mm2px(Vec(114.30f, 0.00f)))); // SCREW_TR
        addChild(createWidget<ScrewSilver>(mm2px(Vec(2.54f, 123.42f)))); // SCREW_BL
        addChild(createWidget<ScrewSilver>(mm2px(Vec(114.30f, 123.42f)))); // SCREW_BR
        addParam(createParamCentered<RoundBigBlackKnob>(mm2px(Vec(10.50f, 22.00f)), module, Venefica::TONIC_PARAM));
        addParam(createParamCentered<Trimpot>(mm2px(Vec(5.50f, 40.00f)), module, Venefica::TONIC_MOD_PARAM));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(15.00f, 40.00f)), module, Venefica::TONIC_MOD_INPUT));
        addParam(createParamCentered<RoundBigBlackKnob>(mm2px(Vec(30.50f, 22.00f)), module, Venefica::TONES_PARAM));
        addParam(createParamCentered<Trimpot>(mm2px(Vec(25.50f, 40.00f)), module, Venefica::TONES_ATV_PARAM));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(35.00f, 40.00f)), module, Venefica::TONES_INPUT));
        addParam(createParamCentered<RoundBigBlackKnob>(mm2px(Vec(50.50f, 22.00f)), module, Venefica::TIME_PARAM));
        addParam(createParamCentered<Trimpot>(mm2px(Vec(45.50f, 40.00f)), module, Venefica::TIME_ATV_PARAM));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(55.00f, 40.00f)), module, Venefica::TIME_INPUT));
        addParam(createParamCentered<RoundBigBlackKnob>(mm2px(Vec(71.50f, 22.00f)), module, Venefica::DECAY_PARAM));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(71.50f, 40.00f)), module, Venefica::DECAY_INPUT));
        addParam(createParamCentered<RoundBigBlackKnob>(mm2px(Vec(91.50f, 22.00f)), module, Venefica::FILTER_PARAM));
        addParam(createParamCentered<Trimpot>(mm2px(Vec(86.50f, 40.00f)), module, Venefica::FILTER_ATV_PARAM));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(96.00f, 40.00f)), module, Venefica::FILTER_INPUT));
        addParam(createParamCentered<RoundBigBlackKnob>(mm2px(Vec(111.50f, 22.00f)), module, Venefica::ABSORB_PARAM));
        addParam(createParamCentered<Trimpot>(mm2px(Vec(106.50f, 40.00f)), module, Venefica::ABSORB_ATV_PARAM));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(116.00f, 40.00f)), module, Venefica::ABSORB_INPUT));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(10.50f, 58.00f)), module, Venefica::FINE_PARAM));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(30.50f, 58.00f)), module, Venefica::CONSTANT_PARAM));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(50.50f, 58.00f)), module, Venefica::INTERF_PARAM));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(71.50f, 58.00f)), module, Venefica::TIME_MOD_PARAM));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(91.50f, 58.00f)), module, Venefica::TIME_FINE_PARAM));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(111.50f, 58.00f)), module, Venefica::BLEND_PARAM));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(10.50f, 73.00f)), module, Venefica::VOCT_INPUT));
        addParam(createParamCentered<Trimpot>(mm2px(Vec(25.50f, 73.00f)), module, Venefica::ACT_ATV_PARAM));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(35.00f, 73.00f)), module, Venefica::ACT_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(71.50f, 73.00f)), module, Venefica::TIME_MOD_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(111.50f, 73.00f)), module, Venefica::BLEND_INPUT));
        addParam(createParamCentered<Trimpot>(mm2px(Vec(6.00f, 98.00f)), module, Venefica::LEVEL_PARAM));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(15.50f, 98.00f)), module, Venefica::IN_INPUT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(31.00f, 98.00f)), module, Venefica::CORE_OUTPUT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(44.00f, 98.00f)), module, Venefica::SUB_OUTPUT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(60.96f, 98.00f)), module, Venefica::OUT_OUTPUT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(77.92f, 98.00f)), module, Venefica::CV_OUTPUT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(90.92f, 98.00f)), module, Venefica::INTERF_OUTPUT));
        addChild(createLightCentered<SmallLight<GreenLight>>(mm2px(Vec(82.92f, 95.00f)), module, Venefica::CV_LIGHT));
        addChild(createLightCentered<SmallLight<GreenLight>>(mm2px(Vec(95.92f, 95.00f)), module, Venefica::INTERF_LIGHT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(111.50f, 98.00f)), module, Venefica::TIME_UNITY_INPUT));
        // @layout:end
    }
};

Model* modelVenefica = createModel<Venefica, VeneficaWidget>("venefica");
