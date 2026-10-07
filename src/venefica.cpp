// venefica.cpp - VCV Rack 2 module
// venefica (Latin: a witch, a maker of potions) is a clone of two Make Noise
// instruments designed with Alessandro Cortini: Bruxa's Time/Filter
// experiment, a PT2399 delay line with filters inside its feedback, fed by
// Strega's own oscillator, the Strega Tones, and its Activation. Around it,
// a witchcraft module: a scrying glass in the middle that shows a symbol for
// the state of the work, the six stages on a hexagon around the glass, and
// the ritus, an envelope normalled to every attenuverted CV.
//
// The engine lives in src/venefica/venefica.hpp, the glass's choices in
// src/venefica/glass.hpp, the symbols in res/venefica/ (made by
// tools/panels/gen_venefica_symbols.py). doc/design/venefica.md says what
// the manuals document and what is inference; test/venefica_probe measures.
//
// The panel speaks Latin; the enums use the panel's names so the audition
// and the panel say the same thing. The plain name is first in each tooltip.
//   sol, luna, scala         TONIC, FINE, V/OCT
//   essentia                 TONES (+ attenuverter and CV)
//   mercurius                TONIC MOD (a combo: the experiment into the
//                            pitch, or the depth of its jack once patched)
//   ignis, daemon            ACT (+ attenuverter and CV), INTERF
//   prima                    IN and its level (summed with the tones)
//   solve, mora, fluxus      TIME (+ attenuverter and CV), FINE, MOD (an
//                            attenuator and jack, normalled to umbra)
//   circulatio, separatio,   DECAY, FILTER, ABSORB (+ attenuverter and CV)
//   terra
//   coniunctio               BLEND (+ CV, a combo)
//   hora, forma, chaos, vis  the ritus: length, shape, instability, height
//   orbis / semel, invoca    loop / once, the trigger (button and jack)
//   anima, umbra, spiritus,  CORE, SUB, CV OUT, INTERFERENCE, the ritus,
//   omen, ritus, lapis       OUT

#include "forsitan.hpp"
#include "venefica/venefica.hpp"
#include "venefica/glass.hpp"

#include <atomic>
#include <map>

namespace {

const int kLightDivision = 32;
const float kFade = 0.3f;           // seconds a symbol takes to come and to go

// The glass: centre and radius in mm. tools/panels/gen_venefica_panel.py
// draws its rim at the same place and must agree.
const float kGlassX = 71.12f, kGlassY = 52.f, kGlassR = 16.f;

// A non-finite voltage reads as zero.
float finite(float v) { return std::isfinite(v) ? v : 0.f; }

uint64_t pack(const venefica::glass::Symbol& s) { return (uint64_t(s.family) << 32) | s.index; }
venefica::glass::Symbol unpack(uint64_t v) {
    venefica::glass::Symbol s;
    s.family = int(v >> 32);
    s.index = uint32_t(v);
    return s;
}

}  // namespace

struct Venefica : Module {
    enum ParamId {
        SOL_PARAM, LUNA_PARAM, ESSENTIA_PARAM, ESSENTIA_ATV_PARAM, MERCURIUS_PARAM,
        IGNIS_PARAM, DAEMON_PARAM, IGNIS_ATV_PARAM, PRIMA_PARAM,
        SOLVE_PARAM, MORA_PARAM, FLUXUS_PARAM, SOLVE_ATV_PARAM,
        CIRCULATIO_PARAM, CIRCULATIO_ATV_PARAM, SEPARATIO_PARAM, SEPARATIO_ATV_PARAM,
        TERRA_PARAM, TERRA_ATV_PARAM, CONIUNCTIO_PARAM,
        HORA_PARAM, FORMA_PARAM, CHAOS_PARAM, VIS_PARAM, ORBIS_PARAM, INVOCA_PARAM,
        PARAMS_LEN
    };
    enum InputId {
        SCALA_INPUT, ESSENTIA_INPUT, MERCURIUS_INPUT, IGNIS_INPUT, PRIMA_INPUT,
        FLUXUS_INPUT, SOLVE_INPUT, CIRCULATIO_INPUT, SEPARATIO_INPUT, TERRA_INPUT,
        CONIUNCTIO_INPUT, INVOCA_INPUT,
        INPUTS_LEN
    };
    enum OutputId {
        ANIMA_OUTPUT, UMBRA_OUTPUT, SPIRITUS_OUTPUT, OMEN_OUTPUT, RITUS_OUTPUT, LAPIS_OUTPUT,
        OUTPUTS_LEN
    };
    enum LightId {
        SPIRITUS_LIGHT, OMEN_LIGHT, INVOCA_LIGHT,
        LIGHTS_LEN
    };

    venefica::Engine engine;
    venefica::Controls ctl;
    venefica::glass::Chooser chooser;
    std::atomic<uint64_t> symbol{0};    // the glass's symbol, for the widget
    dsp::ClockDivider lightDivider;
    dsp::SchmittTrigger invocaIn;
    dsp::BooleanTrigger invocaButton;
    float cvPeak = 0.f, omenLevel = 0.f, ritusPeak = 0.f;
    bool castPending = false;

    Venefica() {
        config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
        // one literal line per control: tools/audition/modspec reads the
        // defaults from them
        configParam(SOL_PARAM, 0.f, 1.f, 0.5f, "Sol: tonic", " Hz", 500.f, 20.f);
        configParam(LUNA_PARAM, -1.f, 1.f, 0.f, "Luna: tonic fine", " semitones", 0.f, 6.f);
        configParam(ESSENTIA_PARAM, 0.f, 1.f, 0.5f, "Essentia: tones (triangle, saw, pulse+sub, folded square)", "%", 0.f, 100.f);
        configParam(ESSENTIA_ATV_PARAM, -1.f, 1.f, 0.f, "Essentia CV (empty jack: the ritus)", "%", 0.f, 100.f);
        configParam(MERCURIUS_PARAM, 0.f, 1.f, 0.f, "Mercurius: tonic mod (the experiment into the pitch; patched, the jack's depth)", "%", 0.f, 100.f);
        configParam(IGNIS_PARAM, 0.f, 1.f, 0.5f, "Ignis: activation, the tones' level", "%", 0.f, 100.f);
        configParam(DAEMON_PARAM, 0.f, 1.f, 0.f, "Daemon: interference, the experiment into the tones' level", "%", 0.f, 100.f);
        configParam(IGNIS_ATV_PARAM, -1.f, 1.f, 0.f, "Ignis CV (empty jack: the ritus)", "%", 0.f, 100.f);
        configParam(PRIMA_PARAM, 0.f, 1.f, 0.5f, "Prima: input level (unity at noon, +12 dB at full)", "%", 0.f, 100.f);
        configParam(SOLVE_PARAM, 0.f, 1.f, 0.5f, "Solve: time (clockwise faster and shorter)", " ms", 0.00625f, 4000.f);
        configParam(MORA_PARAM, -1.f, 1.f, 0.f, "Mora: time fine", " oct", 0.f, 0.5f);
        configParam(FLUXUS_PARAM, 0.f, 1.f, 0.f, "Fluxus: time mod (normalled to umbra)", "%", 0.f, 100.f);
        configParam(SOLVE_ATV_PARAM, -1.f, 1.f, 0.f, "Solve CV (empty jack: the ritus)", "%", 0.f, 100.f);
        configParam(CIRCULATIO_PARAM, 0.f, 1.f, 0.5f, "Circulatio: decay (a handful of repeats to infinity)", "%", 0.f, 100.f);
        configParam(CIRCULATIO_ATV_PARAM, -1.f, 1.f, 0.f, "Circulatio CV (empty jack: the ritus)", "%", 0.f, 100.f);
        configParam(SEPARATIO_PARAM, 0.f, 1.f, 0.75f, "Separatio: filter", " Hz", 600.f, 30.f);
        configParam(SEPARATIO_ATV_PARAM, -1.f, 1.f, 0.f, "Separatio CV, 1 V/oct at full (empty jack: the ritus)", "%", 0.f, 100.f);
        configParam(TERRA_PARAM, 0.f, 1.f, 0.2f, "Terra: absorb, the lows taken into the earth", " Hz", 300.f, 10.f);
        configParam(TERRA_ATV_PARAM, -1.f, 1.f, 0.f, "Terra CV (empty jack: the ritus)", "%", 0.f, 100.f);
        configParam(CONIUNCTIO_PARAM, 0.f, 1.f, 0.5f, "Coniunctio: blend, dry to the experiment (patched, the CV's depth)", "%", 0.f, 100.f);
        configParam(HORA_PARAM, 0.f, 1.f, 0.7f, "Hora: the ritus's length", " s", 6000.f, 0.005f);   // 2.2 s
        configParam(FORMA_PARAM, -1.f, 1.f, 0.f, "Forma: the ritus's shape (strike, rise and fall, swell)", "%", 0.f, 100.f);
        configParam(CHAOS_PARAM, 0.f, 1.f, 0.f, "Chaos: instability, each cycle and each destination its own", "%", 0.f, 100.f);
        configParam(VIS_PARAM, 0.f, 1.f, 1.f, "Vis: the ritus's height", " V", 0.f, 8.f);
        configSwitch(ORBIS_PARAM, 0.f, 1.f, 1.f, "Orbis: loop, or semel: once", {"Semel (once)", "Orbis (loop)"});
        configButton(INVOCA_PARAM, "Invoca: begin the ritus");

        configInput(SCALA_INPUT, "Scala: tonic V/oct");
        configInput(ESSENTIA_INPUT, "Essentia: tones CV (empty: the ritus)");
        configInput(MERCURIUS_INPUT, "Mercurius: tonic mod (AC coupled, 1 V/oct at full)");
        configInput(IGNIS_INPUT, "Ignis: activation CV, 5 V covers the knob (empty: the ritus)");
        configInput(PRIMA_INPUT, "Prima: signal (materia prima, summed with the tones)");
        configInput(FLUXUS_INPUT, "Fluxus: time mod (AC coupled, normalled to umbra)");
        configInput(SOLVE_INPUT, "Solve: time CV, 10 V the whole knob (empty: the ritus)");
        configInput(CIRCULATIO_INPUT, "Circulatio: decay CV, 10 V the whole knob (empty: the ritus)");
        configInput(SEPARATIO_INPUT, "Separatio: filter CV (empty: the ritus)");
        configInput(TERRA_INPUT, "Terra: absorb CV (empty: the ritus)");
        configInput(CONIUNCTIO_INPUT, "Coniunctio: blend CV (0..5 V, scaled by the knob)");
        configInput(INVOCA_INPUT, "Invoca: trigger the ritus");
        configOutput(ANIMA_OUTPUT, "Anima: the tones' core (triangle)");
        configOutput(UMBRA_OUTPUT, "Umbra: sub (a third and a quarter of the tonic)");
        configOutput(SPIRITUS_OUTPUT, "Spiritus: the experiment's envelope, centred on 0 V");
        configOutput(OMEN_OUTPUT, "Omen: interference, the experiment's taps compared");
        configOutput(RITUS_OUTPUT, "Ritus: the envelope, 0..8 V");
        configOutput(LAPIS_OUTPUT, "Lapis: out");
        configLight(SPIRITUS_LIGHT, "Spiritus");
        configLight(OMEN_LIGHT, "Omen");
        configLight(INVOCA_LIGHT, "The ritus");
        configBypass(PRIMA_INPUT, LAPIS_OUTPUT);

        lightDivider.setDivision(kLightDivision);
        engine.setSampleRate(APP ? APP->engine->getSampleRate() : 48000.f);
    }

    void onSampleRateChange(const SampleRateChangeEvent& e) override {
        engine.setSampleRate(e.sampleRate);
    }

    void onReset(const ResetEvent& e) override {
        Module::onReset(e);
        engine.reset();
        chooser = venefica::glass::Chooser();
    }

    float in(int id) { return finite(inputs[id].getVoltage()); }
    float knob(int id) { return params[id].getValue(); }

    void readControls() {
        ctl.tonic = knob(SOL_PARAM);
        ctl.fine = knob(LUNA_PARAM);
        ctl.tones = knob(ESSENTIA_PARAM);
        ctl.tonesAtv = knob(ESSENTIA_ATV_PARAM);
        ctl.tonicMod = knob(MERCURIUS_PARAM);
        ctl.voct = in(SCALA_INPUT);
        ctl.tonesCv = in(ESSENTIA_INPUT);
        ctl.tonicModPatched = inputs[MERCURIUS_INPUT].isConnected();
        ctl.tonicModIn = in(MERCURIUS_INPUT);
        ctl.constant = knob(IGNIS_PARAM);
        ctl.interf = knob(DAEMON_PARAM);
        ctl.actAtv = knob(IGNIS_ATV_PARAM);
        ctl.actCv = in(IGNIS_INPUT);
        ctl.level = knob(PRIMA_PARAM);
        ctl.time = knob(SOLVE_PARAM);
        ctl.timeFine = knob(MORA_PARAM);
        ctl.timeMod = knob(FLUXUS_PARAM);
        ctl.timeAtv = knob(SOLVE_ATV_PARAM);
        ctl.timeModPatched = inputs[FLUXUS_INPUT].isConnected();
        ctl.timeModIn = in(FLUXUS_INPUT);
        ctl.timeCv = in(SOLVE_INPUT);
        ctl.decay = knob(CIRCULATIO_PARAM);
        ctl.decayAtv = knob(CIRCULATIO_ATV_PARAM);
        ctl.decayCv = in(CIRCULATIO_INPUT);
        ctl.filter = knob(SEPARATIO_PARAM);
        ctl.filterAtv = knob(SEPARATIO_ATV_PARAM);
        ctl.filterCv = in(SEPARATIO_INPUT);
        ctl.absorb = knob(TERRA_PARAM);
        ctl.absorbAtv = knob(TERRA_ATV_PARAM);
        ctl.absorbCv = in(TERRA_INPUT);
        ctl.blend = knob(CONIUNCTIO_PARAM);
        ctl.blendPatched = inputs[CONIUNCTIO_INPUT].isConnected();
        ctl.blendCv = in(CONIUNCTIO_INPUT);
        const int jacks[venefica::kDestinations] = {ESSENTIA_INPUT, IGNIS_INPUT, SOLVE_INPUT,
                                                    CIRCULATIO_INPUT, SEPARATIO_INPUT, TERRA_INPUT};
        for (int k = 0; k < venefica::kDestinations; k++) ctl.patched[k] = inputs[jacks[k]].isConnected();
        ctl.hora = knob(HORA_PARAM);
        ctl.forma = knob(FORMA_PARAM);
        ctl.chaos = knob(CHAOS_PARAM);
        ctl.vis = knob(VIS_PARAM);
        ctl.loop = knob(ORBIS_PARAM) > 0.5f;
    }

    void process(const ProcessArgs& args) override {
        readControls();
        bool trig = invocaIn.process(in(INVOCA_INPUT), 0.1f, 1.f);
        bool press = invocaButton.process(knob(INVOCA_PARAM) > 0.5f);
        ctl.invoca = trig || press;

        venefica::Output o = engine.process(ctl, in(PRIMA_INPUT));
        outputs[ANIMA_OUTPUT].setVoltage(o.core);
        outputs[UMBRA_OUTPUT].setVoltage(o.sub);
        outputs[SPIRITUS_OUTPUT].setVoltage(o.cv);
        outputs[OMEN_OUTPUT].setVoltage(o.interference);
        outputs[RITUS_OUTPUT].setVoltage(o.ritus);
        outputs[LAPIS_OUTPUT].setVoltage(clamp(o.out, -10.f, 10.f));

        castPending = castPending || o.cast;
        cvPeak = std::max(cvPeak, std::fabs(o.cv));
        omenLevel += o.interference > 0.f ? 1.f : 0.f;
        ritusPeak = std::max(ritusPeak, o.ritus);
        if (lightDivider.process()) {
            float dt = args.sampleTime * kLightDivision;
            // the glass: the state at control rate, a cast if the ritus began
            const venefica::State& s = engine.state;
            const float dims[venefica::glass::kStateDims] = {s.tonic, s.tones, s.act, s.decay, s.filter, s.absorb};
            if (chooser.update(s.time, dims, castPending, dt)) symbol.store(pack(chooser.shown));
            castPending = false;

            lights[SPIRITUS_LIGHT].setBrightnessSmooth(cvPeak / 5.f, dt);
            lights[OMEN_LIGHT].setBrightnessSmooth(omenLevel / kLightDivision, dt);
            lights[INVOCA_LIGHT].setBrightnessSmooth(ritusPeak / venefica::kRitusVolts, dt);
            cvPeak = 0.f;
            omenLevel = 0.f;
            ritusPeak = 0.f;
        }
    }
};

// The scrying glass: black, a faint warm glow at its heart, and one symbol
// at a time, fading in as it is summoned and out as it is replaced. It is
// drawn on the light layer, so it shines with the room lights down.
struct VeneficaGlass : TransparentWidget {
    Venefica* module = nullptr;
    venefica::glass::Symbol current, previous;
    bool haveCurrent = false, havePrevious = false;
    double changedAt = 0.0;
    std::map<uint64_t, venefica::glass::Outline> outlines;

    // A file symbol's outline, read once through Rack's SVG cache and kept
    // with its holes marked.
    const venefica::glass::Outline& outlineFor(const venefica::glass::Symbol& s) {
        uint64_t key = pack(s);
        auto it = outlines.find(key);
        if (it != outlines.end()) return it->second;
        venefica::glass::Outline& o = outlines[key];
        std::shared_ptr<window::Svg> svg = window::Svg::load(asset::plugin(
            pluginInstance, string::f("res/venefica/%s/%03u.svg", venefica::glass::kFamilyDir[s.family], s.index)));
        if (svg && svg->handle) {
            for (NSVGshape* sh = svg->handle->shapes; sh; sh = sh->next)
                for (NSVGpath* p = sh->paths; p; p = p->next)
                    o.paths.emplace_back(p->pts, p->pts + 2 * p->npts);
            venefica::glass::markHoles(o);
        }
        return o;
    }

    void drawSymbol(const DrawArgs& args, const venefica::glass::Symbol& s, float alpha) {
        if (alpha <= 0.f) return;
        NVGcontext* vg = args.vg;
        float r = box.size.x / 2.f;
        nvgSave(vg);
        nvgGlobalAlpha(vg, alpha);
        if (venefica::glass::kFamilyDir[s.family]) {
            const venefica::glass::Outline& o = outlineFor(s);
            // the symbols are 100 px squares fitted to a circle
            float scale = 2.f * r * 0.94f / 100.f;
            nvgTranslate(vg, r - 50.f * scale, r - 50.f * scale);
            nvgScale(vg, scale, scale);
            nvgBeginPath(vg);
            for (size_t k = 0; k < o.paths.size(); k++) {
                const std::vector<float>& p = o.paths[k];
                if (p.size() < 8) continue;
                nvgMoveTo(vg, p[0], p[1]);
                for (size_t i = 2; i + 5 < p.size(); i += 6)
                    nvgBezierTo(vg, p[i], p[i + 1], p[i + 2], p[i + 3], p[i + 4], p[i + 5]);
                nvgClosePath(vg);
                nvgPathWinding(vg, o.hole[k] ? NVG_HOLE : NVG_SOLID);
            }
            nvgFillColor(vg, nvgRGB(0xff, 0xd5, 0x00));
            nvgFill(vg);
        } else {
            venefica::glass::Drawing d = venefica::glass::draw(s);
            float u = r * 0.8f;
            NVGcolor ink = nvgRGB(0xff, 0xd5, 0x00);
            nvgTranslate(vg, r, r);
            nvgLineCap(vg, NVG_ROUND);
            nvgLineJoin(vg, NVG_ROUND);
            for (const auto& line : d.lines) {
                nvgBeginPath(vg);
                for (size_t i = 0; i < line.size(); i++) {
                    if (i == 0) nvgMoveTo(vg, line[i].x * u, line[i].y * u);
                    else nvgLineTo(vg, line[i].x * u, line[i].y * u);
                }
                nvgStrokeColor(vg, ink);
                nvgStrokeWidth(vg, 0.035f * u);
                nvgStroke(vg);
            }
            for (const auto& p : d.rings) {
                nvgBeginPath(vg);
                nvgCircle(vg, p.x * u, p.y * u, d.ringRadius * u);
                nvgStrokeColor(vg, ink);
                nvgStrokeWidth(vg, 0.035f * u);
                nvgStroke(vg);
            }
            for (const auto& p : d.dots) {
                nvgBeginPath(vg);
                nvgCircle(vg, p.x * u, p.y * u, d.dotRadius * u);
                nvgFillColor(vg, ink);
                nvgFill(vg);
            }
            for (const auto& b : d.bars) {
                nvgBeginPath(vg);
                nvgRect(vg, b.x0 * u, b.y0 * u, (b.x1 - b.x0) * u, (b.y1 - b.y0) * u);
                nvgFillColor(vg, ink);
                nvgFill(vg);
            }
        }
        nvgRestore(vg);
    }

    void draw(const DrawArgs& args) override {
        float r = box.size.x / 2.f;
        nvgBeginPath(args.vg);
        nvgCircle(args.vg, r, r, r);
        nvgFillColor(args.vg, nvgRGB(0x08, 0x08, 0x08));
        nvgFill(args.vg);
        TransparentWidget::draw(args);
    }

    void drawLayer(const DrawArgs& args, int layer) override {
        if (layer != 1) {
            TransparentWidget::drawLayer(args, layer);
            return;
        }
        float r = box.size.x / 2.f;
        double now = system::getTime();
        // the browser shows the first seal of the Goetia, Bael's
        venefica::glass::Symbol want;
        if (module) want = unpack(module->symbol.load());
        else want.family = venefica::glass::GOETIA;
        if (!haveCurrent || want != current) {
            if (haveCurrent) {
                previous = current;
                havePrevious = true;
            }
            current = want;
            haveCurrent = true;
            changedAt = module ? now : now - kFade;
        }
        float t = clamp(float(now - changedAt) / kFade, 0.f, 1.f);

        // a warm glow in the glass
        nvgBeginPath(args.vg);
        nvgCircle(args.vg, r, r, r);
        nvgFillPaint(args.vg, nvgRadialGradient(args.vg, r, r, 0.f, r, nvgRGBA(0x40, 0x30, 0x00, 0x60),
                                                nvgRGBA(0x00, 0x00, 0x00, 0x00)));
        nvgFill(args.vg);
        if (havePrevious && t < 1.f) drawSymbol(args, previous, 1.f - t);
        drawSymbol(args, current, t);
        TransparentWidget::drawLayer(args, layer);
    }
};

struct VeneficaWidget : ModuleWidget {
    VeneficaWidget(Venefica* module) {
        setModule(module);
        setPanel(createPanel(asset::plugin(pluginInstance, "res/venefica.svg")));

        VeneficaGlass* glass = createWidget<VeneficaGlass>(mm2px(Vec(kGlassX - kGlassR, kGlassY - kGlassR)));
        glass->box.size = mm2px(Vec(2.f * kGlassR, 2.f * kGlassR));
        glass->module = module;
        addChild(glass);

        // @layout:begin venefica 142.24 128.5 svg=tools/panels/gen_venefica_panel.py
// @elem SCREW_TL ScrewSilver 3.5 screw "" 0.0
// @elem SCREW_TR ScrewSilver 3.5 screw "" 0.0
// @elem SCREW_BL ScrewSilver 3.5 screw "" 0.0
// @elem SCREW_BR ScrewSilver 3.5 screw "" 0.0
// @elem SOL_PARAM RoundBigBlackKnob 7.62 param "" 0.0
// @elem MERCURIUS_PARAM Trimpot 3.03 param "" 0.0
// @elem MERCURIUS_INPUT PJ301MPort 4.01 input "" 0.0
// @elem LABEL_SOL label 0.0 label "sol" 0.0 34.62 63.50
// @elem ESSENTIA_PARAM RoundBigBlackKnob 7.62 param "" 0.0
// @elem ESSENTIA_ATV_PARAM Trimpot 3.03 param "" 0.0
// @elem ESSENTIA_INPUT PJ301MPort 4.01 input "" 0.0
// @elem LABEL_ESSENTIA label 0.0 label "essentia" 0.0 34.95 21.49
// @elem SOLVE_PARAM RoundBigBlackKnob 7.62 param "" 0.0
// @elem SOLVE_ATV_PARAM Trimpot 3.03 param "" 0.0
// @elem SOLVE_INPUT PJ301MPort 4.01 input "" 0.0
// @elem LABEL_SOLVE label 0.0 label "solve" 0.0 104.14 21.49
// @elem CIRCULATIO_PARAM RoundBigBlackKnob 7.62 param "" 0.0
// @elem CIRCULATIO_ATV_PARAM Trimpot 3.03 param "" 0.0
// @elem CIRCULATIO_INPUT PJ301MPort 4.01 input "" 0.0
// @elem LABEL_CIRCULATIO label 0.0 label "circulatio" 0.0 107.62 63.50
// @elem SEPARATIO_PARAM RoundBigBlackKnob 7.62 param "" 0.0
// @elem SEPARATIO_ATV_PARAM Trimpot 3.03 param "" 0.0
// @elem SEPARATIO_INPUT PJ301MPort 4.01 input "" 0.0
// @elem LABEL_SEPARATIO label 0.0 label "separatio" 0.0 108.34 84.71
// @elem TERRA_PARAM RoundBigBlackKnob 7.62 param "" 0.0
// @elem TERRA_ATV_PARAM Trimpot 3.03 param "" 0.0
// @elem TERRA_INPUT PJ301MPort 4.01 input "" 0.0
// @elem LABEL_TERRA label 0.0 label "terra" 0.0 38.10 84.71
// @elem LUNA_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem LABEL_LUNA label 0.0 label "luna" 0.0 28.00 41.50
// @elem MORA_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem LABEL_MORA label 0.0 label "mora" 0.0 114.24 41.50
// @elem FLUXUS_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem LABEL_FLUXUS label 0.0 label "fluxus" 0.0 71.12 29.50
// @elem DAEMON_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem LABEL_DAEMON label 0.0 label "daemon" 0.0 22.00 85.50
// @elem IGNIS_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem LABEL_IGNIS label 0.0 label "ignis" 0.0 71.12 92.50
// @elem IGNIS_ATV_PARAM Trimpot 3.03 param "" 0.0
// @elem IGNIS_INPUT PJ301MPort 4.01 input "" 0.0
// @elem HORA_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem LABEL_HORA label 0.0 label "hora" 0.0 133.24 22.50
// @elem FORMA_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem LABEL_FORMA label 0.0 label "forma" 0.0 133.24 39.00
// @elem CHAOS_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem LABEL_CHAOS label 0.0 label "chaos" 0.0 133.24 55.50
// @elem VIS_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem LABEL_VIS label 0.0 label "vis" 0.0 133.24 72.00
// @elem ORBIS_PARAM CKSS 2.3 param "" 0.0
// @elem LABEL_ORBIS label 0.0 label "orbis" 0.0 133.24 78.60
// @elem LABEL_SEMEL label 0.0 label "semel" 0.0 133.24 93.60
// @elem INVOCA_PARAM VCVLightBezel 3.6 param "" 0.0 light=INVOCA_LIGHT
// @elem SCALA_INPUT PJ301MPort 4.01 input "" 0.0
// @elem LABEL_SCALA label 0.0 label "scala" 0.0 13.00 111.50
// @elem PRIMA_PARAM Trimpot 3.03 param "" 0.0
// @elem PRIMA_INPUT PJ301MPort 4.01 input "" 0.0
// @elem LABEL_PRIMA label 0.0 label "prima" 0.0 28.50 111.50
// @elem FLUXUS_INPUT PJ301MPort 4.01 input "" 0.0
// @elem LABEL_FLUXUS_IN label 0.0 label "fluxus" 0.0 56.00 111.50
// @elem CONIUNCTIO_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem CONIUNCTIO_INPUT PJ301MPort 4.01 input "" 0.0
// @elem LABEL_CONIUNCTIO label 0.0 label "coniunctio" 0.0 96.00 112.50
// @elem INVOCA_INPUT PJ301MPort 4.01 input "" 0.0
// @elem LABEL_INVOCA label 0.0 label "invoca" 0.0 127.74 112.50
// @elem ANIMA_OUTPUT PJ301MPort 4.01 output "" 0.0
// @elem LABEL_ANIMA_OUT label 0.0 label "anima" 0.0 16.64 126.50
// @elem UMBRA_OUTPUT PJ301MPort 4.01 output "" 0.0
// @elem LABEL_UMBRA_OUT label 0.0 label "umbra" 0.0 29.64 126.50
// @elem RITUS_OUTPUT PJ301MPort 4.01 output "" 0.0
// @elem LABEL_RITUS_OUT label 0.0 label "ritus" 0.0 44.24 126.50
// @elem BOX_ANIMA panel_box 7.0 box "" 0.0 31.94 120.50 box=44.6x14
// @elem SPIRITUS_OUTPUT PJ301MPort 4.01 output "" 0.0
// @elem LABEL_SPIRITUS_OUT label 0.0 label "spiritus" 0.0 98.00 126.50
// @elem OMEN_OUTPUT PJ301MPort 4.01 output "" 0.0
// @elem LABEL_OMEN_OUT label 0.0 label "omen" 0.0 112.60 126.50
// @elem LAPIS_OUTPUT PJ301MPort 4.01 output "" 0.0
// @elem LABEL_LAPIS_OUT label 0.0 label "lapis" 0.0 125.60 126.50
// @elem BOX_SPIRITUS panel_box 7.0 box "" 0.0 110.30 120.50 box=44.6x14
// @elem SPIRITUS_LIGHT SmallLight 1.0 light "" 0.0
// @elem OMEN_LIGHT SmallLight 1.0 light "" 0.0
// @elem LOGO forsitan_logo 0.0 logo "" 0.0 71.12 122.50

        addChild(createWidget<ScrewSilver>(mm2px(Vec(2.54f, 0.00f)))); // SCREW_TL
        addChild(createWidget<ScrewSilver>(mm2px(Vec(134.62f, 0.00f)))); // SCREW_TR
        addChild(createWidget<ScrewSilver>(mm2px(Vec(2.54f, 123.42f)))); // SCREW_BL
        addChild(createWidget<ScrewSilver>(mm2px(Vec(134.62f, 123.42f)))); // SCREW_BR
        addParam(createParamCentered<RoundBigBlackKnob>(mm2px(Vec(34.62f, 52.00f)), module, Venefica::SOL_PARAM));
        addParam(createParamCentered<Trimpot>(mm2px(Vec(47.62f, 52.00f)), module, Venefica::MERCURIUS_PARAM));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(21.12f, 52.00f)), module, Venefica::MERCURIUS_INPUT));
        addParam(createParamCentered<RoundBigBlackKnob>(mm2px(Vec(52.87f, 20.39f)), module, Venefica::ESSENTIA_PARAM));
        addParam(createParamCentered<Trimpot>(mm2px(Vec(59.37f, 31.65f)), module, Venefica::ESSENTIA_ATV_PARAM));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(46.12f, 8.70f)), module, Venefica::ESSENTIA_INPUT));
        addParam(createParamCentered<RoundBigBlackKnob>(mm2px(Vec(89.37f, 20.39f)), module, Venefica::SOLVE_PARAM));
        addParam(createParamCentered<Trimpot>(mm2px(Vec(82.87f, 31.65f)), module, Venefica::SOLVE_ATV_PARAM));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(96.12f, 8.70f)), module, Venefica::SOLVE_INPUT));
        addParam(createParamCentered<RoundBigBlackKnob>(mm2px(Vec(107.62f, 52.00f)), module, Venefica::CIRCULATIO_PARAM));
        addParam(createParamCentered<Trimpot>(mm2px(Vec(94.62f, 52.00f)), module, Venefica::CIRCULATIO_ATV_PARAM));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(121.12f, 52.00f)), module, Venefica::CIRCULATIO_INPUT));
        addParam(createParamCentered<RoundBigBlackKnob>(mm2px(Vec(89.37f, 83.61f)), module, Venefica::SEPARATIO_PARAM));
        addParam(createParamCentered<Trimpot>(mm2px(Vec(82.87f, 72.35f)), module, Venefica::SEPARATIO_ATV_PARAM));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(96.12f, 95.30f)), module, Venefica::SEPARATIO_INPUT));
        addParam(createParamCentered<RoundBigBlackKnob>(mm2px(Vec(52.87f, 83.61f)), module, Venefica::TERRA_PARAM));
        addParam(createParamCentered<Trimpot>(mm2px(Vec(59.37f, 72.35f)), module, Venefica::TERRA_ATV_PARAM));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(46.12f, 95.30f)), module, Venefica::TERRA_INPUT));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(28.00f, 33.00f)), module, Venefica::LUNA_PARAM));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(114.24f, 33.00f)), module, Venefica::MORA_PARAM));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(71.12f, 21.00f)), module, Venefica::FLUXUS_PARAM));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(22.00f, 77.00f)), module, Venefica::DAEMON_PARAM));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(71.12f, 84.00f)), module, Venefica::IGNIS_PARAM));
        addParam(createParamCentered<Trimpot>(mm2px(Vec(66.12f, 99.00f)), module, Venefica::IGNIS_ATV_PARAM));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(75.62f, 99.00f)), module, Venefica::IGNIS_INPUT));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(133.24f, 14.00f)), module, Venefica::HORA_PARAM));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(133.24f, 30.50f)), module, Venefica::FORMA_PARAM));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(133.24f, 47.00f)), module, Venefica::CHAOS_PARAM));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(133.24f, 63.50f)), module, Venefica::VIS_PARAM));
        addParam(createParamCentered<CKSS>(mm2px(Vec(133.24f, 85.00f)), module, Venefica::ORBIS_PARAM));
        addParam(createLightParamCentered<VCVLightBezel<YellowLight>>(mm2px(Vec(122.24f, 104.00f)), module, Venefica::INVOCA_PARAM, Venefica::INVOCA_LIGHT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(13.00f, 104.00f)), module, Venefica::SCALA_INPUT));
        addParam(createParamCentered<Trimpot>(mm2px(Vec(24.00f, 104.00f)), module, Venefica::PRIMA_PARAM));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(33.00f, 104.00f)), module, Venefica::PRIMA_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(56.00f, 104.00f)), module, Venefica::FLUXUS_INPUT));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(86.00f, 104.00f)), module, Venefica::CONIUNCTIO_PARAM));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(106.00f, 104.00f)), module, Venefica::CONIUNCTIO_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(133.24f, 104.00f)), module, Venefica::INVOCA_INPUT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(16.64f, 118.50f)), module, Venefica::ANIMA_OUTPUT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(29.64f, 118.50f)), module, Venefica::UMBRA_OUTPUT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(44.24f, 118.50f)), module, Venefica::RITUS_OUTPUT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(98.00f, 118.50f)), module, Venefica::SPIRITUS_OUTPUT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(112.60f, 118.50f)), module, Venefica::OMEN_OUTPUT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(125.60f, 118.50f)), module, Venefica::LAPIS_OUTPUT));
        addChild(createLightCentered<SmallLight<GreenLight>>(mm2px(Vec(103.00f, 115.50f)), module, Venefica::SPIRITUS_LIGHT));
        addChild(createLightCentered<SmallLight<GreenLight>>(mm2px(Vec(117.60f, 115.50f)), module, Venefica::OMEN_LIGHT));
        // @layout:end
    }
};

Model* modelVenefica = createModel<Venefica, VeneficaWidget>("venefica");
