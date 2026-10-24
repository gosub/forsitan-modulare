// libella.cpp - VCV Rack 2 module
// libella (Latin: "little balance", also a spirit level) is pellicula's
// expander. Placed directly right of a pellicula it takes the eight voices
// and gives them a place in the stereo field, plus what each voice is doing:
//
//   - a stereo mix, each voice panned with an equal-power law
//   - pan is latched at every hit, like pellicula's sample and decay: a new
//     position for the next hit, never a sweep across a ringing tail
//   - PAN (+-5 V from left to right) is scaled by SPREAD. A mono cable
//     places every voice, each at its own hit; a poly one voice N by channel
//     N. A voice with no channel is fanned out instead, voice 1 on the left
//     to voice 8 on the right, SPREAD wide, as pavo does
//   - EOC (poly): a trigger when a voice ends, at the end of its sample or
//     when its decay has fallen below -60 dB, whichever comes first; a choke
//     ends it too, a retrigger does not. A gate while it sounds, from the menu
//   - ENV (poly): each voice's decay envelope, 10 V at the hit
//
// pellicula publishes its voices through src/pellicula_link.hpp; with no
// pellicula on the left every output is silent.
//
// Controls:
//   Knob  : SPREAD
//   In    : PAN (poly)
//   Out   : EOC (poly), ENV (poly), L, R
//   Light : L and R level

#include "forsitan.hpp"
#include "pellicula_link.hpp"

namespace {

const int kVoices = pellicula_link::kVoices;
// a voice is over when its envelope falls below this (-60 dB)
const float kEndEnv = 1e-3f;

}  // namespace

struct Libella : Module {
    enum ParamId { SPREAD_PARAM, PARAMS_LEN };
    enum InputId { PAN_INPUT, INPUTS_LEN };
    enum OutputId { L_OUTPUT, R_OUTPUT, EOC_OUTPUT, ENV_OUTPUT, OUTPUTS_LEN };
    enum LightId { L_LIGHT, R_LIGHT, LIGHTS_LEN };

    pellicula_link::Frame linkMsg[2];
    bool linked = false;          // pellicula on the left, as last seen
    uint32_t lastHits[kVoices] = {};
    bool sounding[kVoices] = {};
    float gainL[kVoices], gainR[kVoices];
    dsp::PulseGenerator eoc[kVoices];
    bool eocGate = false;         // EOC is a gate while the voice sounds
    float levelL = 0.f, levelR = 0.f;

    Libella() {
        config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
        configParam(SPREAD_PARAM, 0.f, 1.f, 0.5f, "Spread", "%", 0.f, 100.f);
        configInput(PAN_INPUT, "Pan (-5 V left, +5 V right; mono: every voice, poly: channel N -> voice N)");
        configOutput(L_OUTPUT, "Left");
        configOutput(R_OUTPUT, "Right");
        configOutput(EOC_OUTPUT, "End of each voice (poly)");
        configOutput(ENV_OUTPUT, "Decay envelope of each voice (poly)");
        configLight(L_LIGHT, "Left level");
        configLight(R_LIGHT, "Right level");
        leftExpander.producerMessage = &linkMsg[0];
        leftExpander.consumerMessage = &linkMsg[1];
        for (int v = 0; v < kVoices; v++)
            gainL[v] = gainR[v] = std::sqrt(0.5f);
    }

    // where voice v sits, -0.5 (left) to 0.5 (right), as of now
    float position(int v) {
        float spread = params[SPREAD_PARAM].getValue();
        Input& pan = inputs[PAN_INPUT];
        int n = pan.getChannels();
        // a mono cable places every voice, a poly one voice N by channel N
        if (n == 1 || v < n)
            return spread * clamp(pan.getPolyVoltage(v) / 10.f, -0.5f, 0.5f);
        return spread * ((float)v / (kVoices - 1) - 0.5f);
    }

    void process(const ProcessArgs& args) override {
        Module* left = leftExpander.module;
        bool now = left && left->model == modelPellicula;
        const pellicula_link::Frame& f = *(pellicula_link::Frame*)leftExpander.consumerMessage;
        // the first frame after linking only learns the hit counts
        if (now && !linked) {
            for (int v = 0; v < kVoices; v++) {
                lastHits[v] = f.hits[v];
                sounding[v] = false;
            }
        }
        linked = now;

        float l = 0.f, r = 0.f;
        for (int v = 0; v < kVoices; v++) {
            float out = 0.f, env = 0.f;
            bool on = false;
            if (linked) {
                if (f.hits[v] != lastHits[v]) {
                    lastHits[v] = f.hits[v];
                    float p = position(v);
                    gainL[v] = std::sqrt(0.5f - p);
                    gainR[v] = std::sqrt(0.5f + p);
                }
                out = f.out[v];
                env = f.env[v];
                on = f.active[v] && env >= kEndEnv;
            }
            if (sounding[v] && !on)
                eoc[v].trigger(1e-3f);
            sounding[v] = on;

            l += out * gainL[v];
            r += out * gainR[v];
            bool high = eocGate ? on : eoc[v].process(args.sampleTime);
            outputs[EOC_OUTPUT].setVoltage(high ? 10.f : 0.f, v);
            outputs[ENV_OUTPUT].setVoltage(10.f * env, v);
        }
        outputs[EOC_OUTPUT].setChannels(kVoices);
        outputs[ENV_OUTPUT].setChannels(kVoices);
        l = clamp(l, -10.f, 10.f);
        r = clamp(r, -10.f, 10.f);
        outputs[L_OUTPUT].setVoltage(l);
        outputs[R_OUTPUT].setVoltage(r);

        levelL += (std::fabs(l) * 0.2f - levelL) * 0.002f;
        levelR += (std::fabs(r) * 0.2f - levelR) * 0.002f;
        lights[L_LIGHT].setBrightness(clamp(levelL * 1.4f, 0.f, 1.f));
        lights[R_LIGHT].setBrightness(clamp(levelR * 1.4f, 0.f, 1.f));
    }

    json_t* dataToJson() override {
        json_t* root = json_object();
        json_object_set_new(root, "eocGate", json_boolean(eocGate));
        return root;
    }

    void dataFromJson(json_t* root) override {
        if (json_t* g = json_object_get(root, "eocGate"))
            eocGate = json_boolean_value(g);
    }
};

struct LibellaWidget : ModuleWidget {
    LibellaWidget(Libella* module) {
        setModule(module);
        setPanel(createPanel(asset::plugin(pluginInstance, "res/libella.svg")));

// @layout:begin libella 15.24 128.5 notitle svg=tools/panels/gen_libella_panel.py
// @elem SCREW_TL ScrewSilver 3.5 screw "" 0.0
// @elem SCREW_TR ScrewSilver 3.5 screw "" 0.0
// @elem SCREW_BL ScrewSilver 3.5 screw "" 0.0
// @elem SCREW_BR ScrewSilver 3.5 screw "" 0.0
// @elem SPREAD_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem LABEL_SPREAD label 0.0 label "spread" 0.0 7.62 28.00
// @elem PAN_INPUT PJ301MPort 4.01 input "" 0.0
// @elem LABEL_PAN label 0.0 label "pan" 0.0 7.62 43.00
// @elem BOX_POLY panel_box 7.0 box "" 0.0 7.62 60.75 box=12x28.5
// @elem EOC_OUTPUT PJ301MPort 4.01 output "" 0.0
// @elem LABEL_EOC label 0.0 label "eoc" 0.0 7.62 58.50
// @elem ENV_OUTPUT PJ301MPort 4.01 output "" 0.0
// @elem LABEL_ENV label 0.0 label "env" 0.0 7.62 73.50
// @elem BOX_STEREO panel_box 7.0 box "" 0.0 7.62 92.25 box=12x29.5
// @elem L_OUTPUT PJ301MPort 4.01 output "" 0.0
// @elem LABEL_L label 0.0 label "L" 0.0 7.62 90.50
// @elem L_LIGHT SmallLight 1.0 light "" 0.0
// @elem R_OUTPUT PJ301MPort 4.01 output "" 0.0
// @elem LABEL_R label 0.0 label "R" 0.0 7.62 105.50
// @elem R_LIGHT SmallLight 1.0 light "" 0.0
// @elem LOGO forsitan_logo 0.0 logo "" 0.0 7.62 115.50 upright

        addChild(createWidget<ScrewSilver>(mm2px(Vec(0.00f, 0.00f)))); // SCREW_TL
        addChild(createWidget<ScrewSilver>(mm2px(Vec(10.16f, 0.00f)))); // SCREW_TR
        addChild(createWidget<ScrewSilver>(mm2px(Vec(0.00f, 123.42f)))); // SCREW_BL
        addChild(createWidget<ScrewSilver>(mm2px(Vec(10.16f, 123.42f)))); // SCREW_BR
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(7.62f, 19.50f)), module, Libella::SPREAD_PARAM));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(7.62f, 35.50f)), module, Libella::PAN_INPUT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(7.62f, 51.00f)), module, Libella::EOC_OUTPUT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(7.62f, 66.00f)), module, Libella::ENV_OUTPUT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(7.62f, 83.00f)), module, Libella::L_OUTPUT));
        addChild(createLightCentered<SmallLight<GreenLight>>(mm2px(Vec(12.12f, 79.00f)), module, Libella::L_LIGHT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(7.62f, 98.00f)), module, Libella::R_OUTPUT));
        addChild(createLightCentered<SmallLight<GreenLight>>(mm2px(Vec(12.12f, 94.00f)), module, Libella::R_LIGHT));
        // @layout:end
    }

    void appendContextMenu(Menu* menu) override {
        Libella* m = getModule<Libella>();
        if (!m) return;
        menu->addChild(new MenuSeparator);
        menu->addChild(createIndexSubmenuItem("EOC output behaviour", {"Trigger", "Gate"},
            [=]() { return m->eocGate ? 1 : 0; }, [=](size_t i) { m->eocGate = i == 1; }));
    }
};

Model* modelLibella = createModel<Libella, LibellaWidget>("libella");
