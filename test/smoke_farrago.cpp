// smoke_farrago - offline sanity checks for the farrago module.
// See smoke_harness.hpp for the shared scaffolding and CSV format.
//
// The engines are measured by farrago_probe, which needs no Rack. These are
// the module's own checks: a patched input comes out changed, MIX at zero
// passes it through, right normalled to left, every engine and variant
// reached from the knobs, the CV path and its attenuverter, NaN at every
// input, HOLD from the button and the jack in both behaviours, a sample
// rate change, and the menu settings surviving a save.

#include "smoke_harness.hpp"
#include "../src/farrago.cpp"

#include <vector>

static void connect(Farrago& m, int input, float v) {
    m.inputs[input].channels = 1;
    m.inputs[input].setVoltage(v);
}

static void patchOutputs(Farrago& m) {
    m.outputs[Farrago::OUT_L_OUTPUT].channels = 1;
    m.outputs[Farrago::OUT_R_OUTPUT].channels = 1;
}

// Two sines a non-harmonic interval apart (so no two wavecycles are alike;
// a pure sine cut into whole cycles and repeated comes out unchanged) into IN L (and IN R, if `both`), for `seconds`.
static void run(Farrago& m, long& fr, float seconds, Stats* l = nullptr, Stats* r = nullptr,
                std::vector<float>* in = nullptr, std::vector<float>* out = nullptr, bool both = false) {
    for (long i = 0; i < (long)(seconds * SR); i++) {
        float t = 2.f * (float)M_PI * fr / SR;
        float x = 3.f * std::sin(220.f * t) + 2.f * std::sin(331.7f * t);
        connect(m, Farrago::IN_L_INPUT, x);
        if (both) connect(m, Farrago::IN_R_INPUT, -x);
        m.process(makeArgs(fr++));
        float ol = m.outputs[Farrago::OUT_L_OUTPUT].getVoltage();
        if (l) l->add(ol);
        if (r) r->add(m.outputs[Farrago::OUT_R_OUTPUT].getVoltage());
        if (in) in->push_back(x);
        if (out) out->push_back(ol);
    }
}

static Farrago* fresh(long& fr) {
    Farrago* m = new Farrago;
    fr = 0;
    m->onSampleRateChange({SR, 1.f / SR});
    patchOutputs(*m);
    return m;
}

static void testDefaults() {
    long fr;
    Farrago* m = fresh(fr);
    Stats l, r;
    std::vector<float> in, out;
    run(*m, fr, 2.f, &l, &r, &in, &out);
    int d = m->core.totalLatency();
    double diff = 0;
    for (size_t i = d; i < out.size(); i++) diff += std::fabs(out[i] - in[i - d]);
    diff /= out.size() - d;
    report("farrago", "defaults_finite", l.nans + r.nans, l.nans + r.nans == 0);
    report("farrago", "defaults_audible", l.rms(), l.rms() > 0.5 && l.peak < 10.f);
    report("farrago", "defaults_changes_input", diff, diff > 0.1);
    delete m;
}

// MIX at zero: the input, delayed by the latency, and R follows L when unpatched.
static void testDryAndNormal() {
    long fr;
    Farrago* m = fresh(fr);
    m->params[Farrago::MIX_PARAM].setValue(0.f);
    std::vector<float> in, out;
    Stats r;
    run(*m, fr, 1.f, nullptr, &r, &in, &out);
    int d = m->core.totalLatency();
    double worst = 0;
    for (size_t i = d; i < out.size(); i++) worst = std::max(worst, (double)std::fabs(out[i] - in[i - d]));
    report("farrago", "mix_zero_is_input", worst, worst < 1e-4);
    r = Stats(); // past the latency's silence
    run(*m, fr, 1.f, nullptr, &r);
    report("farrago", "right_normalled_to_left", r.rms(), std::fabs(r.rms() - 2.5495) < 0.05);
    delete m;
}

// Every engine from its knob, its last variant from the VARIANT knob at the top.
static void testEngines() {
    for (int e = 0; e < farrago::kEngineCount; e++) {
        long fr;
        Farrago* m = fresh(fr);
        m->params[Farrago::ENGINE_PARAM].setValue((float)e);
        int nv = std::max(1, m->core.engines[e]->variantCount());
        m->params[Farrago::VARIANT_PARAM].setValue(1.f);
        run(*m, fr, 0.2f);
        Stats l;
        run(*m, fr, 1.f, &l);
        char name[64];
        snprintf(name, sizeof name, "engine_%d_heard", e);
        report("farrago", name, l.rms(),
               m->core.cur == e && m->core.engine()->variant == nv - 1 && l.rms() > 0.1 && l.nans == 0);
        delete m;
    }
}

// MIX at zero, then +10 V through a full attenuverter: the wet signal comes in.
static void testCv() {
    long fr;
    Farrago* m = fresh(fr);
    m->params[Farrago::MIX_PARAM].setValue(0.f);
    connect(*m, Farrago::MIX_INPUT, 10.f);
    report("farrago", "cv_att_zero_ignores_jack", m->control(Farrago::MIX_PARAM, Farrago::MIX_ATT_PARAM, Farrago::MIX_INPUT),
           m->control(Farrago::MIX_PARAM, Farrago::MIX_ATT_PARAM, Farrago::MIX_INPUT) == 0.f);
    m->params[Farrago::MIX_ATT_PARAM].setValue(1.f);
    report("farrago", "cv_full_opens_mix", m->control(Farrago::MIX_PARAM, Farrago::MIX_ATT_PARAM, Farrago::MIX_INPUT),
           m->control(Farrago::MIX_PARAM, Farrago::MIX_ATT_PARAM, Farrago::MIX_INPUT) == 1.f);
    delete m;
}

static void testNan() {
    long fr;
    Farrago* m = fresh(fr);
    const int ins[6] = {Farrago::VARIANT_INPUT, Farrago::MIX_INPUT, Farrago::P1_INPUT, Farrago::P2_INPUT,
                        Farrago::P3_INPUT, Farrago::P4_INPUT};
    const int atts[6] = {Farrago::VARIANT_ATT_PARAM, Farrago::MIX_ATT_PARAM, Farrago::P1_ATT_PARAM,
                         Farrago::P2_ATT_PARAM, Farrago::P3_ATT_PARAM, Farrago::P4_ATT_PARAM};
    Stats l;
    for (int e = 0; e < farrago::kEngineCount; e++) {
        m->params[Farrago::ENGINE_PARAM].setValue((float)e);
        for (int i = 0; i < 6; i++) {
            connect(*m, ins[i], NAN);
            m->params[atts[i]].setValue(1.f);
        }
        connect(*m, Farrago::HOLD_INPUT, NAN);
        run(*m, fr, 0.3f, &l);
        // NaN at the audio input itself
        for (int i = 0; i < 4800; i++) {
            connect(*m, Farrago::IN_L_INPUT, NAN);
            m->process(makeArgs(fr++));
            l.add(m->outputs[Farrago::OUT_L_OUTPUT].getVoltage());
        }
        for (int i = 0; i < 6; i++) connect(*m, ins[i], 0.f);
        connect(*m, Farrago::HOLD_INPUT, 0.f);
        run(*m, fr, 0.3f, &l);
    }
    report("farrago", "nan_inputs_outputs_finite", l.nans, l.nans == 0);
    delete m;
}

// HOLD: the button and the jack in Gate behaviour; a press toggles in Trigger.
static void testHold() {
    long fr;
    Farrago* m = fresh(fr);
    m->params[Farrago::HOLD_PARAM].setValue(1.f);
    run(*m, fr, 0.01f);
    bool button = m->core.holdState;
    m->params[Farrago::HOLD_PARAM].setValue(0.f);
    run(*m, fr, 0.01f);
    bool released = !m->core.holdState;
    connect(*m, Farrago::HOLD_INPUT, 10.f);
    run(*m, fr, 0.01f);
    bool jack = m->core.holdState;
    connect(*m, Farrago::HOLD_INPUT, 0.f);
    run(*m, fr, 0.01f);
    report("farrago", "hold_gate_button_and_jack", button + 2 * released + 4 * jack, button && released && jack && !m->core.holdState);

    m->holdTrigger = true;
    connect(*m, Farrago::HOLD_INPUT, 10.f);
    run(*m, fr, 0.01f);
    connect(*m, Farrago::HOLD_INPUT, 0.f);
    run(*m, fr, 0.01f);
    bool on = m->core.holdState;
    connect(*m, Farrago::HOLD_INPUT, 10.f);
    run(*m, fr, 0.01f);
    connect(*m, Farrago::HOLD_INPUT, 0.f);
    run(*m, fr, 0.01f);
    report("farrago", "hold_trigger_toggles", on + 2 * !m->core.holdState, on && !m->core.holdState);

    // Wavesets held: the output stays periodic with one unit's length while
    // the input moves on; it must at least stay finite and audible
    m->holdTrigger = false;
    connect(*m, Farrago::HOLD_INPUT, 10.f);
    Stats l;
    run(*m, fr, 1.f, &l);
    report("farrago", "hold_wavesets_audible", l.rms(), l.nans == 0 && l.rms() > 0.5);
    delete m;
}

static void testSampleRate() {
    long fr;
    Farrago* m = fresh(fr);
    const float rates[3] = {44100.f, 96000.f, 192000.f};
    Stats l;
    for (float sr : rates) {
        m->onSampleRateChange({sr, 1.f / sr});
        for (int e = 0; e < farrago::kEngineCount; e++) {
            m->params[Farrago::ENGINE_PARAM].setValue((float)e);
            run(*m, fr, 0.3f, &l);
        }
    }
    report("farrago", "sample_rates_finite", l.nans, l.nans == 0 && l.peak < 12.f);
    delete m;
}

// The menu settings survive a save, and Linked changes what is heard.
static void testJson() {
    long fr;
    Farrago* a = fresh(fr);
    a->linked = true;
    a->holdTrigger = true;
    a->fftSize = 4096;
    // a learned curve, as Imprint keeps it
    farrago::Engine* imA = nullptr;
    for (int e = 0; e < farrago::kEngineCount; e++)
        if (a->core.engines[e]->stateSize() > 0) imA = a->core.engines[e];
    std::vector<float> learned(imA ? imA->stateSize() : 0);
    // both curves marked learned (their first value), the rest a slope in dB
    for (size_t k = 0; k < learned.size(); k++) learned[k] = k % (learned.size() / 2) == 0 ? 1.f : -30.f + 0.25f * k;
    if (imA) imA->loadState(learned.data(), (int)learned.size());
    json_t* saved = a->dataToJson();
    Farrago* b = fresh(fr);
    b->dataFromJson(saved);
    report("farrago", "json_restores_menu", b->linked + 2 * b->holdTrigger + (b->fftSize == 4096 ? 4 : 0),
           b->linked && b->holdTrigger && b->fftSize == 4096);
    std::vector<float> back(learned.size());
    for (int e = 0; e < farrago::kEngineCount; e++)
        if (b->core.engines[e]->stateSize() > 0) b->core.engines[e]->saveState(back.data());
    report("farrago", "json_restores_learned", (double)learned.size(), imA && back == learned);
    json_decref(saved);
    delete a;
    delete b;

    // the same stereo input, per channel against linked: the two differ
    std::vector<float> outs[2];
    for (int k = 0; k < 2; k++) {
        Farrago* m = fresh(fr);
        m->linked = k == 1;
        m->core.reseed(1); // same seed: only the stereo mode differs
        m->params[Farrago::P3_PARAM].setValue(1.f); // random
        run(*m, fr, 1.f, nullptr, nullptr, nullptr, &outs[k], true);
        delete m;
    }
    double diff = 0;
    for (size_t i = 0; i < outs[0].size(); i++) diff += std::fabs(outs[0][i] - outs[1][i]);
    report("farrago", "linked_differs", diff / outs[0].size(), diff / outs[0].size() > 0.01);
}

SMOKE_MAIN(testDefaults, testDryAndNormal, testEngines, testCv, testNan, testHold, testSampleRate, testJson)
