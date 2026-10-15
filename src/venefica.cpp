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
//   prima                    IN and its level (in place of the tones, or summed with them: menu)
//   solve, mora, fluxus      TIME (+ attenuverter and CV), FINE, MOD (an
//                            attenuator and jack, normalled to umbra)
//   circulatio, separatio,   DECAY, FILTER, ABSORB (+ attenuverter and CV)
//   terra
//   coniunctio               BLEND (+ CV, a combo)
//   hora, forma, chaos, vis  the ritus: length, shape, instability, height
//   orbis / semel, invoca    loop / once, the trigger (button and jack)
//   anima, umbra, aura,  CORE, SUB, CV OUT, INTERFERENCE, the ritus,
//   omen, ritus, vox         OUT

#include "forsitan.hpp"
#include "venefica/venefica.hpp"
#include "venefica/glass.hpp"

#include <atomic>
#include <map>

namespace {

const int kLightDivision = 32;
const float kFade = 0.6f;           // seconds a symbol takes to come and to go

// The glass: centre and radius in mm. tools/panels/gen_venefica_panel.py
// draws its rim at the same place and must agree.
const float kGlassX = 66.04f, kGlassY = 52.f, kGlassR = 16.f;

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
        ANIMA_OUTPUT, UMBRA_OUTPUT, AURA_OUTPUT, OMEN_OUTPUT, RITUS_OUTPUT, VOX_OUTPUT,
        OUTPUTS_LEN
    };
    enum LightId {
        AURA_LIGHT, OMEN_LIGHT, INVOCA_LIGHT, ORBIS_LIGHT, VOX_LIGHT,
        LIGHTS_LEN
    };

    venefica::Engine engine;
    venefica::Controls ctl;
    venefica::glass::Chooser chooser;
    std::atomic<uint64_t> symbol{0};    // the glass's symbol, for the widget
    // what the glass breathes with: the experiment's level, 0..1, and how
    // busy omen has been, 0..1 (its switches per light update)
    std::atomic<float> glow{0.f}, omenBusy{0.f};
    float omenWas = 0.f;
    int omenFlips = 0;
    dsp::ClockDivider lightDivider;
    dsp::SchmittTrigger invocaIn;
    dsp::BooleanTrigger invocaButton;
    float cvPeak = 0.f, omenLevel = 0.f, ritusPeak = 0.f, voxPeak = 0.f;
    bool castPending = false;

    // the context menu
    bool absorbParallel = false;    // terra: in the loop (as built) or on the heard path only
    bool chipTracking = false;      // the chip's filters: fixed (PT2399) or following the clock
    bool shortDelays = false;       // CV may take the delay to 12.5 ms, under solve's own end
    bool inputReplaces = true;      // prima patched: in place of the tones, or mixed with them
    bool filterDry = true;          // the heard dry: as built, or filtered as a repeat is
    bool ignisOnInput = true;       // ignis the input's VCA too, or the tones' only
    bool daemonGate = false;        // daemon: echo peaks cut the source, or their envelope gates it

    Venefica() {
        config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
        // one literal line per control: tools/audition/modspec reads the
        // defaults from them
        configParam(SOL_PARAM, 0.f, 1.f, 0.49738333f, "Sol: tonic", " Hz", 500.f, 20.f);   // 440 Hz: ln 22 / ln 500
        configParam(LUNA_PARAM, -1.f, 1.f, 0.f, "Luna: tonic fine", " semitones", 0.f, 6.f);
        configParam(ESSENTIA_PARAM, 0.f, 1.f, 0.2f, "Essentia: tones (triangle, saw, pulse+sub, folded square)", "%", 0.f, 100.f);
        configParam(ESSENTIA_ATV_PARAM, -1.f, 1.f, 0.f, "Essentia CV (empty jack: the ritus)", "%", 0.f, 100.f);
        configParam(MERCURIUS_PARAM, 0.f, 1.f, 0.f, "Mercurius: tonic mod (the experiment into the pitch; patched, the jack's depth)", "%", 0.f, 100.f);
        configParam(IGNIS_PARAM, 0.f, 1.f, 0.5f, "Ignis: activation, the level of the tones (and of prima: menu)", "%", 0.f, 100.f);
        configParam(DAEMON_PARAM, 0.f, 1.f, 0.f, "Daemon: interference, the echoes cutting the source (cuts or gate: menu)", "%", 0.f, 100.f);
        configParam(IGNIS_ATV_PARAM, -1.f, 1.f, 0.f, "Ignis CV (empty jack: the ritus)", "%", 0.f, 100.f);
        configParam(PRIMA_PARAM, 0.f, 1.f, 0.5f, "Prima: input level (unity at noon, +12 dB at full)", "%", 0.f, 100.f);
        configParam(SOLVE_PARAM, 0.f, 1.f, 0.5f, "Solve: time (clockwise slower and longer)", " ms", 160.f, 25.f);
        configParam(MORA_PARAM, -1.f, 1.f, 0.f, "Mora: time fine", " oct", 0.f, 0.5f);
        configParam(FLUXUS_PARAM, 0.f, 1.f, 0.f, "Fluxus: time mod (normalled to umbra)", "%", 0.f, 100.f);
        configParam(SOLVE_ATV_PARAM, -1.f, 1.f, 0.f, "Solve CV (empty jack: the ritus)", "%", 0.f, 100.f);
        configParam(CIRCULATIO_PARAM, 0.f, 1.f, 0.5f, "Circulatio: decay (a handful of repeats to infinity)", "%", 0.f, 100.f);
        configParam(CIRCULATIO_ATV_PARAM, -1.f, 1.f, 0.f, "Circulatio CV (empty jack: the ritus)", "%", 0.f, 100.f);
        configParam(SEPARATIO_PARAM, 0.f, 1.f, 0.75f, "Separatio: filter", " Hz", 600.f, 30.f);
        configParam(SEPARATIO_ATV_PARAM, -1.f, 1.f, 0.f, "Separatio CV, 1 V/oct at full (empty jack: the ritus)", "%", 0.f, 100.f);
        configParam(TERRA_PARAM, 0.f, 1.f, 0.2f, "Terra: absorb, the lows taken into the earth", " Hz", 300.f, 10.f);
        configParam(TERRA_ATV_PARAM, -1.f, 1.f, 0.f, "Terra CV (empty jack: the ritus)", "%", 0.f, 100.f);
        configParam(CONIUNCTIO_PARAM, 0.f, 1.f, 0.7f, "Coniunctio: blend, dry to the experiment (patched, the CV's depth)", "%", 0.f, 100.f);
        configParam(HORA_PARAM, 0.f, 1.f, 0.7f, "Hora: the ritus's length", " s", 6000.f, 0.005f);   // 2.2 s
        configParam(FORMA_PARAM, -1.f, 1.f, 0.f, "Forma: the ritus's shape (strike, rise and fall, swell)", "%", 0.f, 100.f);
        configParam(CHAOS_PARAM, 0.f, 1.f, 0.f, "Chaos: instability, each cycle and each destination its own", "%", 0.f, 100.f);
        configParam(VIS_PARAM, 0.f, 1.f, 1.f, "Vis: the ritus's height", " V", 0.f, 8.f);
        configSwitch(ORBIS_PARAM, 0.f, 1.f, 0.f, "Orbis: loop (lit), or semel: once", {"Semel (once)", "Orbis (loop)"});
        configButton(INVOCA_PARAM, "Invoca: begin the ritus");

        configInput(SCALA_INPUT, "Scala: tonic V/oct");
        configInput(ESSENTIA_INPUT, "Essentia: tones CV (empty: the ritus)");
        configInput(MERCURIUS_INPUT, "Mercurius: tonic mod (AC coupled, 1 V/oct at full)");
        configInput(IGNIS_INPUT, "Ignis: activation CV, 5 V covers the knob (empty: the ritus)");
        configInput(PRIMA_INPUT, "Prima: signal (materia prima, replacing the tones, or summed with them: menu)");
        configInput(FLUXUS_INPUT, "Fluxus: time mod (AC coupled, normalled to umbra)");
        configInput(SOLVE_INPUT, "Solve: time CV, 10 V the whole knob (empty: the ritus)");
        configInput(CIRCULATIO_INPUT, "Circulatio: decay CV, 10 V the whole knob (empty: the ritus)");
        configInput(SEPARATIO_INPUT, "Separatio: filter CV (empty: the ritus)");
        configInput(TERRA_INPUT, "Terra: absorb CV (empty: the ritus)");
        configInput(CONIUNCTIO_INPUT, "Coniunctio: blend CV (0..5 V, scaled by the knob)");
        configInput(INVOCA_INPUT, "Invoca: trigger the ritus");
        configOutput(ANIMA_OUTPUT, "Anima: the tones' core (triangle)");
        configOutput(UMBRA_OUTPUT, "Umbra: sub (a third and a quarter of the tonic)");
        configOutput(AURA_OUTPUT, "Aura: the experiment's envelope, centred on 0 V");
        configOutput(OMEN_OUTPUT, "Omen: interference, the experiment's taps compared");
        configOutput(RITUS_OUTPUT, "Ritus: the envelope, 0..8 V");
        configOutput(VOX_OUTPUT, "Vox: out");
        configLight(AURA_LIGHT, "Aura");
        configLight(OMEN_LIGHT, "Omen");
        configLight(INVOCA_LIGHT, "The ritus");
        configLight(ORBIS_LIGHT, "Orbis: looping");
        configLight(VOX_LIGHT, "Vox level");
        configBypass(PRIMA_INPUT, VOX_OUTPUT);

        chooser.rng = random::u32() | 1u;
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
        chooser.rng = random::u32() | 1u;
        absorbParallel = false;
        chipTracking = false;
        shortDelays = false;
        inputReplaces = true;
        filterDry = true;
        ignisOnInput = true;
        daemonGate = false;
    }

    json_t* dataToJson() override {
        json_t* root = json_object();
        json_object_set_new(root, "absorbParallel", json_boolean(absorbParallel));
        json_object_set_new(root, "chipTracking", json_boolean(chipTracking));
        json_object_set_new(root, "shortDelays", json_boolean(shortDelays));
        json_object_set_new(root, "inputReplaces", json_boolean(inputReplaces));
        json_object_set_new(root, "filterDry", json_boolean(filterDry));
        json_object_set_new(root, "ignisOnInput", json_boolean(ignisOnInput));
        json_object_set_new(root, "daemonGate", json_boolean(daemonGate));
        return root;
    }

    void dataFromJson(json_t* root) override {
        json_t* j;
        absorbParallel = (j = json_object_get(root, "absorbParallel")) && json_boolean_value(j);
        chipTracking = (j = json_object_get(root, "chipTracking")) && json_boolean_value(j);
        shortDelays = (j = json_object_get(root, "shortDelays")) && json_boolean_value(j);
        // these three default on: a patch without the key takes the default
        inputReplaces = !(j = json_object_get(root, "inputReplaces")) || json_boolean_value(j);
        filterDry = !(j = json_object_get(root, "filterDry")) || json_boolean_value(j);
        ignisOnInput = !(j = json_object_get(root, "ignisOnInput")) || json_boolean_value(j);
        daemonGate = (j = json_object_get(root, "daemonGate")) && json_boolean_value(j);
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
        ctl.inputPatched = inputs[PRIMA_INPUT].isConnected();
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
        ctl.absorbParallel = absorbParallel;
        ctl.chipTracking = chipTracking;
        ctl.shortDelays = shortDelays;
        ctl.inputReplaces = inputReplaces;
        ctl.filterDry = filterDry;
        ctl.ignisOnInput = ignisOnInput;
        ctl.daemonGate = daemonGate;
    }

    void process(const ProcessArgs& args) override {
        readControls();
        bool trig = invocaIn.process(in(INVOCA_INPUT), 0.1f, 1.f);
        bool press = invocaButton.process(knob(INVOCA_PARAM) > 0.5f);
        ctl.invoca = trig || press;

        venefica::Output o = engine.process(ctl, in(PRIMA_INPUT));
        outputs[ANIMA_OUTPUT].setVoltage(o.core);
        outputs[UMBRA_OUTPUT].setVoltage(o.sub);
        outputs[AURA_OUTPUT].setVoltage(o.cv);
        outputs[OMEN_OUTPUT].setVoltage(o.interference);
        outputs[RITUS_OUTPUT].setVoltage(o.ritus);
        outputs[VOX_OUTPUT].setVoltage(clamp(o.out, -10.f, 10.f));

        castPending = castPending || o.cast;
        cvPeak = std::max(cvPeak, std::fabs(o.cv));
        omenLevel += o.interference > 0.f ? 1.f : 0.f;
        if ((o.interference > 0.f) != (omenWas > 0.f)) omenFlips++;
        omenWas = o.interference;
        ritusPeak = std::max(ritusPeak, o.ritus);
        voxPeak = std::max(voxPeak, std::fabs(o.out));
        if (lightDivider.process()) {
            float dt = args.sampleTime * kLightDivision;
            // the glass: the state at control rate, a cast if the ritus began
            const venefica::State& s = engine.state;
            const float dims[venefica::glass::kStateDims] = {s.tonic, s.tones, s.act, s.decay, s.filter, s.absorb};
            if (chooser.update(s.time, dims, castPending, dt)) symbol.store(pack(chooser.shown));
            castPending = false;
            glow.store(clamp(engine.env * 2.5f, 0.f, 1.f));
            omenBusy.store(clamp(omenFlips / 4.f, 0.f, 1.f));
            omenFlips = 0;

            lights[AURA_LIGHT].setBrightnessSmooth(cvPeak / 5.f, dt);
            lights[OMEN_LIGHT].setBrightnessSmooth(omenLevel / kLightDivision, dt);
            lights[INVOCA_LIGHT].setBrightnessSmooth(ritusPeak / venefica::kRitusVolts, dt);
            lights[ORBIS_LIGHT].setBrightness(ctl.loop ? 1.f : 0.f);
            lights[VOX_LIGHT].setBrightnessSmooth(voxPeak / 10.f, dt);
            cvPeak = 0.f;
            omenLevel = 0.f;
            ritusPeak = 0.f;
            voxPeak = 0.f;
        }
    }
};

// The scrying glass: black, a faint warm glow at its heart, and one symbol
// at a time. It is drawn on the light layer, so it shines with the room
// lights down, and it is alive:
//   - the symbol breathes with the sound: its brightness follows the
//     experiment's level, and flickers while omen is switching
//   - a halo: the outline stroked twice, wide and faint, behind the fill
//   - a new symbol condenses, gathering in from a little larger and turned;
//     the old one dissolves, drifting outward and turning the other way
struct VeneficaGlass : TransparentWidget {
    Venefica* module = nullptr;
    venefica::glass::Symbol current, previous;
    bool haveCurrent = false, havePrevious = false;
    double changedAt = 0.0, lastFrame = -1.0;
    float glow = 0.f;                   // smoothed, 0..1
    std::map<uint64_t, venefica::glass::Outline> outlines;

    uint32_t rng = 0x1234567u;

    float uniform() {                   // 0..1
        rng ^= rng << 13;
        rng ^= rng >> 17;
        rng ^= rng << 5;
        return (rng >> 8) * (1.f / 16777216.f);
    }

    // A family's symbols: res/venefica/<family>.svgs, one SVG document a
    // line, read once for every glass.
    static const std::vector<std::string>& family(int f) {
        static std::vector<std::string> lines[venefica::glass::FAMILIES];
        static bool read[venefica::glass::FAMILIES] = {};
        if (!read[f]) {
            read[f] = true;
            // system::readFile, not a stream: it takes the UTF-8 path on Windows too
            std::vector<uint8_t> data;
            try {
                data = system::readFile(asset::plugin(pluginInstance,
                    string::f("res/venefica/%s.svgs", venefica::glass::kFamilyDir[f])));
            } catch (Exception& e) {
                WARN("venefica: %s", e.what());
            }
            std::string all(data.begin(), data.end());
            for (size_t at = 0; at < all.size();) {
                size_t end = all.find('\n', at);
                if (end == std::string::npos) end = all.size();
                if (end > at) lines[f].push_back(all.substr(at, end - at));
                at = end + 1;
            }
        }
        return lines[f];
    }

    // A symbol's outline, parsed once and kept with its holes marked.
    const venefica::glass::Outline& outlineFor(const venefica::glass::Symbol& s) {
        uint64_t key = pack(s);
        auto it = outlines.find(key);
        if (it != outlines.end()) return it->second;
        venefica::glass::Outline& o = outlines[key];
        const std::vector<std::string>& lines = family(s.family);
        if (s.index >= lines.size()) return o;
        auto svg = std::make_shared<window::Svg>();
        svg->loadString(lines[s.index]);
        if (svg->handle) {
            for (NSVGshape* sh = svg->handle->shapes; sh; sh = sh->next)
                for (NSVGpath* p = sh->paths; p; p = p->next)
                    o.paths.emplace_back(p->pts, p->pts + 2 * p->npts);
            venefica::glass::markHoles(o);
        }
        return o;
    }

    // One symbol at `alpha`, scaled about the centre by `grow` and turned by
    // `turn` degrees, with its halo.
    void drawSymbol(const DrawArgs& args, const venefica::glass::Symbol& s, float alpha, float grow, float turn) {
        if (alpha <= 0.f) return;
        NVGcontext* vg = args.vg;
        float r = box.size.x / 2.f;
        const venefica::glass::Outline& o = outlineFor(s);
        // the symbols are 100 px squares fitted to a circle
        float scale = 2.f * r * 0.94f / 100.f * grow;
        nvgSave(vg);
        nvgTranslate(vg, r, r);
        nvgRotate(vg, nvgDegToRad(turn));
        nvgScale(vg, scale, scale);
        nvgTranslate(vg, -50.f, -50.f);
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
        nvgLineJoin(vg, NVG_ROUND);
        nvgLineCap(vg, NVG_ROUND);
        // the halo: the outline stroked wide and faint, behind the fill
        nvgStrokeColor(vg, nvgRGBAf(1.f, 0.835f, 0.f, 0.07f * alpha));
        nvgStrokeWidth(vg, 7.f);
        nvgStroke(vg);
        nvgStrokeColor(vg, nvgRGBAf(1.f, 0.835f, 0.f, 0.14f * alpha));
        nvgStrokeWidth(vg, 3.2f);
        nvgStroke(vg);
        nvgFillColor(vg, nvgRGBAf(1.f, 0.835f, 0.f, alpha));
        nvgFill(vg);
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
        float dt = lastFrame < 0.0 ? 0.f : clamp(float(now - lastFrame), 0.f, 0.1f);
        lastFrame = now;

        // the browser shows the first seal of the Goetia, Bael's, lit
        venefica::glass::Symbol want;
        float level = 0.6f, busy = 0.f;
        if (module) {
            want = unpack(module->symbol.load());
            level = module->glow.load();
            busy = module->omenBusy.load();
        } else {
            want.family = venefica::glass::GOETIA;
        }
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
        float ease = t * t * (3.f - 2.f * t);

        // breathing: brightness follows the level, quickly up and slowly down,
        // and flickers while omen is switching
        glow += (level > glow ? 8.f : 1.5f) * dt * (level - glow);
        if (!module) glow = level;         // the browser's still picture
        float flicker = 1.f - 0.3f * busy * uniform();
        float bright = (0.4f + 0.6f * glow) * flicker;

        // the glass's own warmth, stronger as the work swells
        nvgBeginPath(args.vg);
        nvgCircle(args.vg, r, r, r);
        nvgFillPaint(args.vg, nvgRadialGradient(args.vg, r, r, 0.f, r,
                                                nvgRGBAf(0.25f, 0.19f, 0.f, 0.25f + 0.35f * glow),
                                                nvgRGBAf(0.f, 0.f, 0.f, 0.f)));
        nvgFill(args.vg);
        if (havePrevious && t < 1.f)
            drawSymbol(args, previous, (1.f - ease) * bright, 1.f + 0.15f * ease, 6.f * ease);
        drawSymbol(args, current, ease * bright, 1.f + 0.12f * (1.f - ease), -4.f * (1.f - ease));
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

        // @layout:begin venefica 132.08 128.5 svg=tools/panels/gen_venefica_panel.py
// @elem SCREW_TL ScrewSilver 3.5 screw "" 0.0
// @elem SCREW_TR ScrewSilver 3.5 screw "" 0.0
// @elem SCREW_BL ScrewSilver 3.5 screw "" 0.0
// @elem SCREW_BR ScrewSilver 3.5 screw "" 0.0
// @elem SOL_PARAM RoundBigBlackKnob 7.62 param "" 0.0
// @elem MERCURIUS_PARAM Trimpot 3.03 param "" 0.0
// @elem MERCURIUS_INPUT PJ301MPort 4.01 input "" 0.0
// @elem ESSENTIA_PARAM RoundBigBlackKnob 7.62 param "" 0.0
// @elem ESSENTIA_ATV_PARAM Trimpot 3.03 param "" 0.0
// @elem ESSENTIA_INPUT PJ301MPort 4.01 input "" 0.0
// @elem SOLVE_PARAM RoundBigBlackKnob 7.62 param "" 0.0
// @elem SOLVE_ATV_PARAM Trimpot 3.03 param "" 0.0
// @elem SOLVE_INPUT PJ301MPort 4.01 input "" 0.0
// @elem CIRCULATIO_PARAM RoundBigBlackKnob 7.62 param "" 0.0
// @elem CIRCULATIO_ATV_PARAM Trimpot 3.03 param "" 0.0
// @elem CIRCULATIO_INPUT PJ301MPort 4.01 input "" 0.0
// @elem SEPARATIO_PARAM RoundBigBlackKnob 7.62 param "" 0.0
// @elem SEPARATIO_ATV_PARAM Trimpot 3.03 param "" 0.0
// @elem SEPARATIO_INPUT PJ301MPort 4.01 input "" 0.0
// @elem TERRA_PARAM RoundBigBlackKnob 7.62 param "" 0.0
// @elem TERRA_ATV_PARAM Trimpot 3.03 param "" 0.0
// @elem TERRA_INPUT PJ301MPort 4.01 input "" 0.0
// @elem FLUXUS_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem FLUXUS_INPUT PJ301MPort 4.01 input "" 0.0
// @elem LUNA_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem MORA_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem SCALA_INPUT PJ301MPort 4.01 input "" 0.0
// @elem PRIMA_INPUT PJ301MPort 4.01 input "" 0.0
// @elem PRIMA_PARAM Trimpot 3.03 param "" 0.0
// @elem IGNIS_PARAM RoundBigBlackKnob 7.62 param "" 0.0
// @elem IGNIS_ATV_PARAM Trimpot 3.03 param "" 0.0
// @elem IGNIS_INPUT PJ301MPort 4.01 input "" 0.0
// @elem DAEMON_PARAM RoundBlackKnob 4.8 param "" 0.0
// @elem CONIUNCTIO_PARAM RoundBigBlackKnob 7.62 param "" 0.0
// @elem CONIUNCTIO_INPUT PJ301MPort 4.01 input "" 0.0
// @elem INVOCA_PARAM VCVLightBezel 3.6 param "" 0.0 light=INVOCA_LIGHT
// @elem HORA_PARAM Trimpot 3.03 param "" 0.0
// @elem FORMA_PARAM Trimpot 3.03 param "" 0.0
// @elem CHAOS_PARAM Trimpot 3.03 param "" 0.0
// @elem INVOCA_INPUT PJ301MPort 4.01 input "" 0.0
// @elem VIS_PARAM Trimpot 3.03 param "" 0.0
// @elem ORBIS_PARAM VCVLightLatch<MediumSimpleLight<YellowLight>> 3.05 param "" 0.0 light=ORBIS_LIGHT
// @elem ANIMA_OUTPUT PJ301MPort 4.01 output "" 0.0
// @elem RITUS_OUTPUT PJ301MPort 4.01 output "" 0.0
// @elem UMBRA_OUTPUT PJ301MPort 4.01 output "" 0.0
// @elem VOX_OUTPUT PJ301MPort 4.01 output "" 0.0
// @elem VOX_LIGHT SmallLight 1.0 light "" 0.0
// @elem AURA_OUTPUT PJ301MPort 4.01 output "" 0.0
// @elem AURA_LIGHT SmallLight 1.0 light "" 0.0
// @elem OMEN_OUTPUT PJ301MPort 4.01 output "" 0.0
// @elem OMEN_LIGHT SmallLight 1.0 light "" 0.0
// @elem LOGO forsitan_logo 0.0 logo "" 0.0 66.04 122.50

        addChild(createWidget<ScrewSilver>(mm2px(Vec(2.54f, 0.00f)))); // SCREW_TL
        addChild(createWidget<ScrewSilver>(mm2px(Vec(124.46f, 0.00f)))); // SCREW_TR
        addChild(createWidget<ScrewSilver>(mm2px(Vec(2.54f, 123.42f)))); // SCREW_BL
        addChild(createWidget<ScrewSilver>(mm2px(Vec(124.46f, 123.42f)))); // SCREW_BR
        addParam(createParamCentered<RoundBigBlackKnob>(mm2px(Vec(29.54f, 52.00f)), module, Venefica::SOL_PARAM));
        addParam(createParamCentered<Trimpot>(mm2px(Vec(42.54f, 52.00f)), module, Venefica::MERCURIUS_PARAM));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(16.04f, 52.00f)), module, Venefica::MERCURIUS_INPUT));
        addParam(createParamCentered<RoundBigBlackKnob>(mm2px(Vec(47.79f, 20.39f)), module, Venefica::ESSENTIA_PARAM));
        addParam(createParamCentered<Trimpot>(mm2px(Vec(54.29f, 31.65f)), module, Venefica::ESSENTIA_ATV_PARAM));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(41.04f, 8.70f)), module, Venefica::ESSENTIA_INPUT));
        addParam(createParamCentered<RoundBigBlackKnob>(mm2px(Vec(84.29f, 20.39f)), module, Venefica::SOLVE_PARAM));
        addParam(createParamCentered<Trimpot>(mm2px(Vec(77.79f, 31.65f)), module, Venefica::SOLVE_ATV_PARAM));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(91.04f, 8.70f)), module, Venefica::SOLVE_INPUT));
        addParam(createParamCentered<RoundBigBlackKnob>(mm2px(Vec(102.54f, 52.00f)), module, Venefica::CIRCULATIO_PARAM));
        addParam(createParamCentered<Trimpot>(mm2px(Vec(89.54f, 52.00f)), module, Venefica::CIRCULATIO_ATV_PARAM));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(116.04f, 52.00f)), module, Venefica::CIRCULATIO_INPUT));
        addParam(createParamCentered<RoundBigBlackKnob>(mm2px(Vec(84.29f, 83.61f)), module, Venefica::SEPARATIO_PARAM));
        addParam(createParamCentered<Trimpot>(mm2px(Vec(77.79f, 72.35f)), module, Venefica::SEPARATIO_ATV_PARAM));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(91.04f, 95.30f)), module, Venefica::SEPARATIO_INPUT));
        addParam(createParamCentered<RoundBigBlackKnob>(mm2px(Vec(47.79f, 83.61f)), module, Venefica::TERRA_PARAM));
        addParam(createParamCentered<Trimpot>(mm2px(Vec(54.29f, 72.35f)), module, Venefica::TERRA_ATV_PARAM));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(41.04f, 95.30f)), module, Venefica::TERRA_INPUT));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(66.04f, 19.00f)), module, Venefica::FLUXUS_PARAM));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(66.04f, 29.50f)), module, Venefica::FLUXUS_INPUT));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(26.20f, 29.00f)), module, Venefica::LUNA_PARAM));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(105.88f, 29.00f)), module, Venefica::MORA_PARAM));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(9.50f, 17.00f)), module, Venefica::SCALA_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(122.58f, 17.00f)), module, Venefica::PRIMA_INPUT));
        addParam(createParamCentered<Trimpot>(mm2px(Vec(122.58f, 29.50f)), module, Venefica::PRIMA_PARAM));
        addParam(createParamCentered<RoundBigBlackKnob>(mm2px(Vec(22.92f, 74.00f)), module, Venefica::IGNIS_PARAM));
        addParam(createParamCentered<Trimpot>(mm2px(Vec(10.80f, 81.00f)), module, Venefica::IGNIS_ATV_PARAM));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(35.04f, 67.00f)), module, Venefica::IGNIS_INPUT));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(10.80f, 67.00f)), module, Venefica::DAEMON_PARAM));
        addParam(createParamCentered<RoundBigBlackKnob>(mm2px(Vec(109.16f, 74.00f)), module, Venefica::CONIUNCTIO_PARAM));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(97.04f, 67.00f)), module, Venefica::CONIUNCTIO_INPUT));
        addParam(createLightParamCentered<VCVLightBezel<YellowLight>>(mm2px(Vec(66.04f, 101.00f)), module, Venefica::INVOCA_PARAM, Venefica::INVOCA_LIGHT));
        addParam(createParamCentered<Trimpot>(mm2px(Vec(66.04f, 91.00f)), module, Venefica::HORA_PARAM));
        addParam(createParamCentered<Trimpot>(mm2px(Vec(74.70f, 96.00f)), module, Venefica::FORMA_PARAM));
        addParam(createParamCentered<Trimpot>(mm2px(Vec(74.70f, 106.00f)), module, Venefica::CHAOS_PARAM));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(66.04f, 111.00f)), module, Venefica::INVOCA_INPUT));
        addParam(createParamCentered<Trimpot>(mm2px(Vec(57.38f, 106.00f)), module, Venefica::VIS_PARAM));
        addParam(createLightParamCentered<VCVLightLatch<MediumSimpleLight<YellowLight>>>(mm2px(Vec(57.38f, 96.00f)), module, Venefica::ORBIS_PARAM, Venefica::ORBIS_LIGHT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(22.00f, 98.50f)), module, Venefica::ANIMA_OUTPUT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(14.50f, 111.50f)), module, Venefica::RITUS_OUTPUT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(29.50f, 111.50f)), module, Venefica::UMBRA_OUTPUT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(110.08f, 98.50f)), module, Venefica::VOX_OUTPUT));
        addChild(createLightCentered<SmallLight<GreenLight>>(mm2px(Vec(110.08f, 92.67f)), module, Venefica::VOX_LIGHT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(102.58f, 111.50f)), module, Venefica::AURA_OUTPUT));
        addChild(createLightCentered<SmallLight<GreenLight>>(mm2px(Vec(96.95f, 113.00f)), module, Venefica::AURA_LIGHT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(117.58f, 111.50f)), module, Venefica::OMEN_OUTPUT));
        addChild(createLightCentered<SmallLight<GreenLight>>(mm2px(Vec(123.21f, 113.00f)), module, Venefica::OMEN_LIGHT));
        // @layout:end
    }

    void appendContextMenu(Menu* menu) override {
        Venefica* m = dynamic_cast<Venefica*>(module);
        if (!m) return;
        menu->addChild(new MenuSeparator);
        menu->addChild(createIndexSubmenuItem("Terra (absorb)", {"In the loop", "Parallel: what is heard only"},
            [=]() { return m->absorbParallel ? 1 : 0; },
            [=](int i) { m->absorbParallel = i == 1; }));
        menu->addChild(createIndexSubmenuItem("Chip filters", {"Fixed (PT2399)", "Tracking the clock"},
            [=]() { return m->chipTracking ? 1 : 0; },
            [=](int i) { m->chipTracking = i == 1; }));
        menu->addChild(createIndexSubmenuItem("Shortest delay", {"25 ms, solve's end", "12.5 ms, CV past solve (more CPU)"},
            [=]() { return m->shortDelays ? 1 : 0; },
            [=](int i) { m->shortDelays = i == 1; }));
        menu->addChild(createIndexSubmenuItem("Prima, when patched", {"Replaces the tones", "Mixed with the tones"},
            [=]() { return m->inputReplaces ? 0 : 1; },
            [=](int i) { m->inputReplaces = i == 0; }));
        menu->addChild(createIndexSubmenuItem("Ignis on prima", {"Ignis is prima's VCA too", "Ignis on the tones only"},
            [=]() { return m->ignisOnInput ? 0 : 1; },
            [=](int i) { m->ignisOnInput = i == 0; }));
        menu->addChild(createIndexSubmenuItem("Daemon", {"Cuts: each echo peak cuts the source for 3 ms", "Gate: loud echoes shut the source until they fade"},
            [=]() { return m->daemonGate ? 1 : 0; },
            [=](int i) { m->daemonGate = i == 1; }));
        menu->addChild(createIndexSubmenuItem("Dry path", {"Filtered as a repeat (7 kHz + separatio)", "Unfiltered (as built)"},
            [=]() { return m->filterDry ? 0 : 1; },
            [=](int i) { m->filterDry = i == 0; }));
    }
};

Model* modelVenefica = createModel<Venefica, VeneficaWidget>("venefica");
