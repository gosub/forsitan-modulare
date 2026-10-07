// smoke_venefica - offline sanity checks for the venefica module.
// See smoke_harness.hpp for the shared scaffolding and CSV format.
//
// The engine is measured by venefica_probe, which needs no Rack. These are
// the module's own checks: it plays by itself, it is silent with the tones
// down and nothing in, IN passes at unity and sums with the tones rather
// than replacing them, SUB is normalled to TIME MOD and a cable breaks it,
// BLEND's combo, NaN at every input, a sample rate change, and the lights.

#include "smoke_harness.hpp"
#include "../src/venefica.cpp"

static void connect(Venefica& m, int input, float v) {
    m.inputs[input].channels = 1;
    m.inputs[input].setVoltage(v);
}

static Stats run(Venefica& m, long& fr, long n, long skip = 0, float (*in)(long) = nullptr) {
    Stats s;
    for (long i = 0; i < n; i++) {
        if (in) m.inputs[Venefica::IN_INPUT].setVoltage(in(fr));
        m.process(makeArgs(fr++));
        if (i >= skip) s.add(m.outputs[Venefica::OUT_OUTPUT].getVoltage());
    }
    return s;
}

static float sine220(long i) { return 2.f * std::sin(2.f * float(M_PI) * 220.f * i / SR); }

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
    m.params[Venefica::CONSTANT_PARAM].setValue(0.f);
    Stats s = run(m, fr, 48000 * 2, 48000);
    report("venefica", "silence_rms", s.rms(), s.rms() < 0.01);
}

// IN alone, all dry, LEVEL at noon: unity.
static void testInputUnity() {
    Venefica m; long fr = 0;
    m.params[Venefica::CONSTANT_PARAM].setValue(0.f);
    m.params[Venefica::BLEND_PARAM].setValue(0.f);
    connect(m, Venefica::IN_INPUT, 0.f);
    Stats s = run(m, fr, 48000, 24000, sine220);
    float want = 2.f / std::sqrt(2.f);
    report("venefica", "input_unity_rms", s.rms(), std::fabs(s.rms() - want) < 0.02 * want);
}

// Patching IN adds to the tones; it does not replace them.
static void testInputSums() {
    Venefica a; long fa = 0;
    a.params[Venefica::BLEND_PARAM].setValue(0.f);
    Stats tones = run(a, fa, 48000, 24000);
    Venefica b; long fb = 0;
    b.params[Venefica::BLEND_PARAM].setValue(0.f);
    connect(b, Venefica::IN_INPUT, 0.f);
    Stats both = run(b, fb, 48000, 24000, sine220);
    report("venefica", "input_sums_with_tones", both.rms() / tones.rms(), both.rms() > 1.1 * tones.rms());
    Venefica c; long fc = 0;
    c.params[Venefica::BLEND_PARAM].setValue(0.f);
    connect(c, Venefica::IN_INPUT, 0.f);
    Stats silentIn = run(c, fc, 48000, 24000);
    report("venefica", "patched_silent_in_keeps_tones", silentIn.rms() / tones.rms(),
           std::fabs(silentIn.rms() / tones.rms() - 1.0) < 0.02);
}

// TIME MOD reads SUB with nothing patched; a cable at 0 V stops it.
static float delaySpread(bool patch) {
    Venefica m; long fr = 0;
    m.params[Venefica::TONIC_PARAM].setValue(0.2f);
    m.params[Venefica::TIME_MOD_PARAM].setValue(1.f);
    if (patch) connect(m, Venefica::TIME_MOD_INPUT, 0.f);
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
    m.params[Venefica::CONSTANT_PARAM].setValue(0.f);
    m.params[Venefica::BLEND_PARAM].setValue(1.f);
    connect(m, Venefica::BLEND_INPUT, 0.f);
    connect(m, Venefica::IN_INPUT, 0.f);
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

// At 96 kHz with DECAY full, TIME short and audio-rate TIME UNITY: finite
// and within the rails.
static void testSampleRate() {
    Venefica m; long fr = 0;
    Module::SampleRateChangeEvent e;
    e.sampleRate = 96000.f;
    e.sampleTime = 1.f / 96000.f;
    m.onSampleRateChange(e);
    m.params[Venefica::DECAY_PARAM].setValue(1.f);
    m.params[Venefica::TIME_PARAM].setValue(0.9f);
    m.inputs[Venefica::TIME_UNITY_INPUT].channels = 1;
    Stats s;
    for (long i = 0; i < 96000 * 2; i++) {
        m.inputs[Venefica::TIME_UNITY_INPUT].setVoltage(5.f * std::sin(i * 0.01f));
        m.process(makeArgs(fr++));
        s.add(m.outputs[Venefica::OUT_OUTPUT].getVoltage());
    }
    report("venefica", "sr96k_nans", s.nans, s.nans == 0);
    report("venefica", "sr96k_peak", s.peak, s.peak <= 10.f);
}

// The two lights stay in 0..1 and light on a moving patch.
static void testLights() {
    Venefica m; long fr = 0;
    m.params[Venefica::TONIC_PARAM].setValue(0.15f);
    m.params[Venefica::TIME_MOD_PARAM].setValue(0.2f);
    m.params[Venefica::DECAY_PARAM].setValue(0.7f);
    float cvMax = 0.f, inMax = 0.f, lo = 0.f, hi = 0.f;
    for (long i = 0; i < 48000 * 4; i++) {
        m.process(makeArgs(fr++));
        float a = m.lights[Venefica::CV_LIGHT].getBrightness();
        float b = m.lights[Venefica::INTERF_LIGHT].getBrightness();
        cvMax = std::max(cvMax, a);
        inMax = std::max(inMax, b);
        lo = std::min(lo, std::min(a, b));
        hi = std::max(hi, std::max(a, b));
    }
    report("venefica", "lights_in_range", hi, lo >= 0.f && hi <= 1.f);
    report("venefica", "cv_light_lit", cvMax, cvMax > 0.2f);
    report("venefica", "interf_light_lit", inMax, inMax > 0.2f);
}

SMOKE_MAIN(testDefaults, testSilence, testInputUnity, testInputSums, testTimeModNormal,
           testBlendCombo, testNan, testSampleRate, testLights)
