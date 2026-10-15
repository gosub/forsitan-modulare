// smoke_venefica - offline sanity checks for the venefica module.
// See smoke_harness.hpp for the shared scaffolding and CSV format.
//
// The engine is measured by venefica_probe, which needs no Rack. These are
// the module's own checks: it plays by itself, it is silent with ignis down
// and nothing in, prima passes at unity and sums with the tones rather than
// replacing them, umbra is normalled to fluxus and a cable breaks it,
// coniunctio's combo, the ritus normalled to an empty jack, invoca's button
// and jack in one-shot, the glass moving with the state and the casts, NaN
// at every input, a sample rate change, and the lights.

#include "smoke_harness.hpp"
#include "../src/venefica.cpp"

#include <algorithm>
#include <dirent.h>
#include <string>
#include <vector>

static void connect(Venefica& m, int input, float v) {
    m.inputs[input].channels = 1;
    m.inputs[input].setVoltage(v);
}

static Stats run(Venefica& m, long& fr, long n, long skip = 0, float (*in)(long) = nullptr) {
    Stats s;
    for (long i = 0; i < n; i++) {
        if (in) m.inputs[Venefica::PRIMA_INPUT].setVoltage(in(fr));
        m.process(makeArgs(fr++));
        if (i >= skip) s.add(m.outputs[Venefica::VOX_OUTPUT].getVoltage());
    }
    return s;
}

static float sine220(long i) { return 2.f * std::sin(2.f * float(M_PI) * 220.f * i / SR); }
// For a check that sums with the tones: at the default 440 Hz their octave-down
// square is at 220 Hz, and a 220 Hz sine partly cancels it.
static float sine317(long i) { return 2.f * std::sin(2.f * float(M_PI) * 317.f * i / SR); }

// At the defaults the tones play into the experiment.
static void testDefaults() {
    Venefica m; long fr = 0;
    Stats s = run(m, fr, 48000 * 3, 48000);
    report("venefica", "defaults_nans", s.nans, s.nans == 0);
    report("venefica", "defaults_rms", s.rms(), s.rms() > 0.3);
    report("venefica", "defaults_peak", s.peak, s.peak <= 10.f);
}

// Tones down, nothing in: what is left is the chip's own floor.
static void testSilence() {
    Venefica m; long fr = 0;
    m.params[Venefica::IGNIS_PARAM].setValue(0.f);
    Stats s = run(m, fr, 48000 * 2, 48000);
    report("venefica", "silence_rms", s.rms(), s.rms() < 0.01);
}

// IN alone, all dry, LEVEL at noon and ignis full: unity. Ignis is the
// input's VCA: down, it closes the input, unless the menu has ignis on the
// tones only.
static float inputRms(float ignis, bool ignisOnInput) {
    Venefica m; long fr = 0;
    m.ignisOnInput = ignisOnInput;
    m.params[Venefica::IGNIS_PARAM].setValue(ignis);
    m.params[Venefica::CONIUNCTIO_PARAM].setValue(0.f);
    connect(m, Venefica::PRIMA_INPUT, 0.f);
    return run(m, fr, 48000, 24000, sine220).rms();
}

static void testInputUnity() {
    float want = 2.f / std::sqrt(2.f);
    float open = inputRms(1.f, true), half = inputRms(0.5f, true), shut = inputRms(0.f, true);
    float tonesOnly = inputRms(0.f, false);
    report("venefica", "input_unity_rms", open, std::fabs(open - want) < 0.02 * want);
    report("venefica", "ignis_half_halves_input", half / open, std::fabs(half / open - 0.5f) < 0.02f);
    report("venefica", "ignis_down_closes_input", shut, shut < 0.01f * want);
    report("venefica", "ignis_tones_only_leaves_input", tonesOnly, std::fabs(tonesOnly - want) < 0.02 * want);
}

// By default patching IN mutes the tones; with the menu's Mixed it adds to
// them and does not replace them.
static void testInputSums() {
    Venefica a; long fa = 0;
    a.params[Venefica::CONIUNCTIO_PARAM].setValue(0.f);
    Stats tones = run(a, fa, 48000, 24000);
    Venefica r; long fr = 0;
    r.params[Venefica::CONIUNCTIO_PARAM].setValue(0.f);
    connect(r, Venefica::PRIMA_INPUT, 0.f);
    Stats replaced = run(r, fr, 48000, 24000);
    report("venefica", "patched_in_replaces_tones", replaced.rms() / tones.rms(), replaced.rms() < 0.01 * tones.rms());
    Venefica b; long fb = 0;
    b.inputReplaces = false;
    b.ignisOnInput = false;     // the input at its own level, not ignis's
    b.params[Venefica::CONIUNCTIO_PARAM].setValue(0.f);
    connect(b, Venefica::PRIMA_INPUT, 0.f);
    Stats both = run(b, fb, 48000, 24000, sine317);
    report("venefica", "input_sums_with_tones", both.rms() / tones.rms(), both.rms() > 1.1 * tones.rms());
    Venefica c; long fc = 0;
    c.inputReplaces = false;
    c.params[Venefica::CONIUNCTIO_PARAM].setValue(0.f);
    connect(c, Venefica::PRIMA_INPUT, 0.f);
    Stats silentIn = run(c, fc, 48000, 24000);
    report("venefica", "patched_silent_in_keeps_tones", silentIn.rms() / tones.rms(),
           std::fabs(silentIn.rms() / tones.rms() - 1.0) < 0.02);
}

// TIME MOD reads SUB with nothing patched; a cable at 0 V stops it.
static float delaySpread(bool patch) {
    Venefica m; long fr = 0;
    m.params[Venefica::SOL_PARAM].setValue(0.2f);
    m.params[Venefica::FLUXUS_PARAM].setValue(1.f);
    if (patch) connect(m, Venefica::FLUXUS_INPUT, 0.f);
    float lo = 1e9f, hi = 0.f;
    for (long i = 0; i < 48000; i++) {
        m.process(makeArgs(fr++));
        if (i < 24000) continue;
        lo = std::min(lo, m.engine.probe.seconds);
        hi = std::max(hi, m.engine.probe.seconds);
    }
    return hi / lo;
}

static void testTimeModNormal() {
    float free = delaySpread(false), patched = delaySpread(true);
    report("venefica", "time_mod_normalled_to_sub", free, free > 1.5f);
    report("venefica", "time_mod_cable_breaks_normal", patched, patched < 1.01f);
}

// BLEND patched at 0 V is all dry whatever the knob says.
static void testBlendCombo() {
    Venefica m; long fr = 0;
    m.params[Venefica::IGNIS_PARAM].setValue(1.f);
    m.params[Venefica::CONIUNCTIO_PARAM].setValue(1.f);
    connect(m, Venefica::CONIUNCTIO_INPUT, 0.f);
    connect(m, Venefica::PRIMA_INPUT, 0.f);
    Stats s = run(m, fr, 48000, 24000, sine220);
    float want = 2.f / std::sqrt(2.f);
    report("venefica", "blend_cv_zero_is_dry", s.rms(), std::fabs(s.rms() - want) < 0.02 * want);
}

// NaN at every input at once: the outputs stay finite.
static void testNan() {
    Venefica m; long fr = 0;
    for (int i = 0; i < Venefica::INPUTS_LEN; i++) connect(m, i, NAN);
    Stats s;
    for (long i = 0; i < 48000; i++) {
        m.process(makeArgs(fr++));
        for (int o = 0; o < Venefica::OUTPUTS_LEN; o++) s.add(m.outputs[o].getVoltage());
    }
    report("venefica", "nan_inputs_nans", s.nans, s.nans == 0);
}

// At 96 kHz with circulatio full, solve short and audio-rate CV into solve:
// finite and within the rails.
static void testSampleRate() {
    Venefica m; long fr = 0;
    Module::SampleRateChangeEvent e;
    e.sampleRate = 96000.f;
    e.sampleTime = 1.f / 96000.f;
    m.onSampleRateChange(e);
    m.params[Venefica::CIRCULATIO_PARAM].setValue(1.f);
    m.params[Venefica::SOLVE_PARAM].setValue(0.1f);
    m.params[Venefica::SOLVE_ATV_PARAM].setValue(1.f);
    m.inputs[Venefica::SOLVE_INPUT].channels = 1;
    Stats s;
    for (long i = 0; i < 96000 * 2; i++) {
        m.inputs[Venefica::SOLVE_INPUT].setVoltage(5.f * std::sin(i * 0.01f));
        m.process(makeArgs(fr++));
        s.add(m.outputs[Venefica::VOX_OUTPUT].getVoltage());
    }
    report("venefica", "sr96k_nans", s.nans, s.nans == 0);
    report("venefica", "sr96k_peak", s.peak, s.peak <= 10.f);
}

// The two lights stay in 0..1 and light on a moving patch.
static void testLights() {
    Venefica m; long fr = 0;
    m.params[Venefica::SOL_PARAM].setValue(0.15f);
    m.params[Venefica::FLUXUS_PARAM].setValue(0.2f);
    m.params[Venefica::CIRCULATIO_PARAM].setValue(0.7f);
    float cvMax = 0.f, inMax = 0.f, lo = 0.f, hi = 0.f;
    for (long i = 0; i < 48000 * 4; i++) {
        m.process(makeArgs(fr++));
        float a = m.lights[Venefica::AURA_LIGHT].getBrightness();
        float b = m.lights[Venefica::OMEN_LIGHT].getBrightness();
        cvMax = std::max(cvMax, a);
        inMax = std::max(inMax, b);
        lo = std::min(lo, std::min(a, b));
        hi = std::max(hi, std::max(a, b));
    }
    report("venefica", "lights_in_range", hi, lo >= 0.f && hi <= 1.f);
    report("venefica", "cv_light_lit", cvMax, cvMax > 0.2f);
    report("venefica", "interf_light_lit", inMax, inMax > 0.2f);
}

// An empty essentia jack reads the ritus through its attenuverter: the
// tones' state follows it; a cable at 0 V stops it.
static void testRitusNormal() {
    for (int patch = 0; patch < 2; patch++) {
        Venefica m; long fr = 0;
        m.params[Venefica::ESSENTIA_PARAM].setValue(0.f);
        m.params[Venefica::ESSENTIA_ATV_PARAM].setValue(1.f);
        m.params[Venefica::HORA_PARAM].setValue(venefica::horaKnob(0.1f));
        m.params[Venefica::ORBIS_PARAM].setValue(1.f);
        if (patch) connect(m, Venefica::ESSENTIA_INPUT, 0.f);
        float lo = 1.f, hi = 0.f, rmax = 0.f;
        for (long i = 0; i < 24000; i++) {
            m.process(makeArgs(fr++));
            lo = std::min(lo, m.engine.state.tones);
            hi = std::max(hi, m.engine.state.tones);
            rmax = std::max(rmax, m.outputs[Venefica::RITUS_OUTPUT].getVoltage());
        }
        if (patch) report("venefica", "ritus_cable_breaks_normal", hi - lo, hi - lo < 1e-4f);
        else {
            report("venefica", "ritus_moves_empty_jack", hi - lo, hi - lo > 0.7f);
            report("venefica", "ritus_out_reaches_vis", rmax, rmax > 7.9f);
        }
    }
}

// Semel: nothing until invoca, by the button or the jack; one cycle each.
static void testInvoca() {
    Venefica m; long fr = 0;
    m.params[Venefica::ORBIS_PARAM].setValue(0.f);
    m.params[Venefica::HORA_PARAM].setValue(venefica::horaKnob(0.1f));
    connect(m, Venefica::INVOCA_INPUT, 0.f);
    float idle = 0.f, button = 0.f, jack = 0.f;
    for (long i = 0; i < 48000; i++) {
        m.params[Venefica::INVOCA_PARAM].setValue(i >= 12000 && i < 12100 ? 1.f : 0.f);
        m.inputs[Venefica::INVOCA_INPUT].setVoltage(i >= 36000 && i < 36100 ? 10.f : 0.f);
        m.process(makeArgs(fr++));
        float v = m.outputs[Venefica::RITUS_OUTPUT].getVoltage();
        if (i < 12000) idle = std::max(idle, v);
        else if (i < 24000) button = std::max(button, v);
        else if (i >= 36000) jack = std::max(jack, v);
    }
    report("venefica", "semel_idle", idle, idle == 0.f);
    report("venefica", "invoca_button", button, button > 7.9f);
    report("venefica", "invoca_jack", jack, jack > 7.9f);
}

// The glass follows the state: a different solve shows another family, the
// casts of a looping ritus change the symbol, and a return to the first
// setting with the ritus stopped shows the first symbol again.
static void testGlass() {
    Venefica m; long fr = 0;
    m.params[Venefica::ORBIS_PARAM].setValue(0.f);     // no casts yet
    for (long i = 0; i < 4800; i++) m.process(makeArgs(fr++));
    uint64_t first = m.symbol.load();
    m.params[Venefica::SOLVE_PARAM].setValue(1.f);
    for (long i = 0; i < 48000 * 8; i++) m.process(makeArgs(fr++));   // past any hold
    uint64_t deep = m.symbol.load();
    report("venefica", "glass_goetia_at_long_solve", double(deep >> 32), (deep >> 32) == venefica::glass::GOETIA);
    m.params[Venefica::SOLVE_PARAM].setValue(0.5f);
    for (long i = 0; i < 48000 * 8; i++) m.process(makeArgs(fr++));   // past any hold
    report("venefica", "glass_returns_with_the_state", double(m.symbol.load() == first), m.symbol.load() == first);
    m.params[Venefica::ORBIS_PARAM].setValue(1.f);
    m.params[Venefica::HORA_PARAM].setValue(venefica::horaKnob(0.25f));
    int changes = 0;
    uint64_t last = m.symbol.load();
    for (long i = 0; i < 48000 * 20; i++) {
        m.process(makeArgs(fr++));
        if (m.symbol.load() != last) {
            changes++;
            last = m.symbol.load();
        }
    }
    report("venefica", "glass_casts_in_20_s", changes, changes >= 6 && changes <= 40);
}

// The seven menu options are saved with the patch and read back; a patch
// without the keys loads the defaults. (Initialize is not tried here: Rack's
// own Module::onReset resets the knobs through ParamQuantity, which crashes
// without a running Rack.)
static void testMenu() {
    Venefica a;
    a.absorbParallel = true;
    a.chipTracking = true;
    a.shortDelays = true;
    a.inputReplaces = false;    // these three default on
    a.filterDry = false;
    a.ignisOnInput = false;
    a.daemonGate = true;
    json_t* j = a.dataToJson();
    Venefica b;
    b.dataFromJson(j);
    json_decref(j);
    bool all = b.absorbParallel && b.chipTracking && b.shortDelays && !b.inputReplaces && !b.filterDry && !b.ignisOnInput && b.daemonGate;
    report("venefica", "menu_saved_and_read", all, all);
    Venefica c;
    json_t* empty = json_object();
    c.dataFromJson(empty);
    json_decref(empty);
    bool none = !c.absorbParallel && !c.chipTracking && !c.shortDelays && c.inputReplaces && c.filterDry && c.ignisOnInput && !c.daemonGate;
    report("venefica", "menu_defaults_without_keys", none, none);
}

// Every factory preset loads and plays 10 s, with invoca pressed at 0.5 s
// (for the one-shot ones) and a 220 Hz sine into prima for those that mix
// it with their tones (a preset left to replace them would play the sine
// alone): finite, within the rails, and heard.
static void testPresets() {
    const std::string dir = "../presets/venefica/";
    std::vector<std::string> files;
    if (DIR* d = opendir(dir.c_str())) {
        while (dirent* e = readdir(d)) {
            std::string n = e->d_name;
            if (n.size() > 5 && n.substr(n.size() - 5) == ".vcvm") files.push_back(n);
        }
        closedir(d);
    }
    std::sort(files.begin(), files.end());
    int bad = 0;
    for (const std::string& f : files) {
        json_t* root = json_load_file((dir + f).c_str(), 0, nullptr);
        if (!root) { bad++; continue; }
        Venefica m; long fr = 0;
        json_t* ps = json_object_get(root, "params");
        for (size_t i = 0; i < json_array_size(ps); i++) {
            json_t* p = json_array_get(ps, i);
            int id = (int)json_integer_value(json_object_get(p, "id"));
            if (id >= 0 && id < Venefica::PARAMS_LEN)
                m.params[id].setValue((float)json_number_value(json_object_get(p, "value")));
        }
        m.dataFromJson(json_object_get(root, "data"));
        json_decref(root);
        bool mixes = !m.inputReplaces;
        if (mixes) connect(m, Venefica::PRIMA_INPUT, 0.f);
        Stats s;
        for (long i = 0; i < (long)(10.f * SR); i++) {
            if (mixes) m.inputs[Venefica::PRIMA_INPUT].setVoltage(sine220(fr));
            m.params[Venefica::INVOCA_PARAM].setValue(i >= 24000 && i < 24100 ? 1.f : 0.f);
            m.process(makeArgs(fr++));
            s.add(m.outputs[Venefica::VOX_OUTPUT].getVoltage());
        }
        printf("# %-24s rms %.2f V, peak %.2f V\n", f.c_str(), s.rms(), s.peak);
        if (s.nans || s.peak > 10.f || s.rms() < 0.05) bad++;
    }
    report("venefica", "presets_found", files.size(), files.size() == 15);
    report("venefica", "presets_run", bad, bad == 0);
}

SMOKE_MAIN(testDefaults, testSilence, testInputUnity, testInputSums, testTimeModNormal,
           testBlendCombo, testRitusNormal, testInvoca, testGlass, testMenu, testPresets, testNan, testSampleRate, testLights)
