// smoke_locus - offline sanity checks for the locus module.
// See smoke_harness.hpp for the shared scaffolding and CSV format.
//
// The engines are measured by locus_probe, which needs no Rack. These are
// the module's own checks: sound out of the box, the CV path and its
// attenuverter, NaN at every input, the mono sum on L, the event jack, a
// sample rate change, the engine and variant knobs reaching the
// core, and a saved patch with a fixed seed playing the same samples again.

#include "smoke_harness.hpp"
#include "../src/locus.cpp"

#include <vector>

static void connect(Locus& m, int input, float v) {
    m.inputs[input].channels = 1;
    m.inputs[input].setVoltage(v);
}

static void patchOutputs(Locus& m, bool right = true) {
    m.outputs[Locus::OUT_L_OUTPUT].channels = 1;
    m.outputs[Locus::OUT_R_OUTPUT].channels = right ? 1 : 0;
    m.outputs[Locus::EVENT_OUTPUT].channels = 1;
}

static void run(Locus& m, long& fr, float seconds, Stats* l = nullptr, Stats* r = nullptr, int* events = nullptr) {
    bool prev = false;
    for (long i = 0; i < (long)(seconds * SR); i++) {
        m.process(makeArgs(fr++));
        if (l) l->add(m.outputs[Locus::OUT_L_OUTPUT].getVoltage());
        if (r) r->add(m.outputs[Locus::OUT_R_OUTPUT].getVoltage());
        bool hi = m.outputs[Locus::EVENT_OUTPUT].getVoltage() > 5.f;
        if (events && hi && !prev) (*events)++;
        prev = hi;
    }
}

static void testDefaults() {
    Locus m; long fr = 0;
    m.onSampleRateChange({SR, 1.f / SR});
    patchOutputs(m);
    Stats l, r;
    int ev = 0;
    run(m, fr, 6.f, &l, &r, &ev);
    report("locus", "defaults_nans", l.nans + r.nans, l.nans + r.nans == 0);
    report("locus", "defaults_rms_l", l.rms(), l.rms() > 0.05 && l.rms() < 4.0);
    report("locus", "defaults_peak", std::max(l.peak, r.peak), std::max(l.peak, r.peak) < 10.f);
    report("locus", "defaults_events", ev, ev > 0);
}

// Each engine from its knob, its last variant from the VARIANT knob at the top.
static void testEngines() {
    for (int e = 0; e < locus::kEngineCount; e++) {
        Locus m; long fr = 0;
        m.onSampleRateChange({SR, 1.f / SR});
        patchOutputs(m);
        m.params[Locus::ENGINE_PARAM].setValue((float)e);
        int nv = std::max(1, m.core.engines[e]->variantCount());
        m.params[Locus::VARIANT_PARAM].setValue(1.f);
        run(m, fr, 0.2f);
        Stats l;
        run(m, fr, 3.f, &l);
        char name[64];
        snprintf(name, sizeof name, "engine_%d_heard", e);
        report("locus", name, l.peak, m.core.cur == e && m.core.curVariant == nv - 1 && l.peak > 0.3f && l.nans == 0); // peak: sparse engines (footsteps, a country road) are heard as events
    }
}

// VARIANT's CV: the knob at zero, +10 V through a full attenuverter picks
// the engine's last variant, and Rain's six are spread over the travel.
static void testVariantCv() {
    Locus m; long fr = 0;
    m.onSampleRateChange({SR, 1.f / SR});
    patchOutputs(m);
    m.params[Locus::ENGINE_PARAM].setValue(0.f);
    m.params[Locus::VARIANT_PARAM].setValue(0.f);
    m.params[Locus::VARIANT_ATT_PARAM].setValue(1.f);
    m.inputs[Locus::VARIANT_INPUT].channels = 1;
    int seen = 0, last = -1, changes = 0;
    for (int k = 0; k <= 20; k++) {
        m.inputs[Locus::VARIANT_INPUT].setVoltage(k * 0.5f);
        run(m, fr, 0.1f);
        int v = m.core.curVariant;
        seen |= 1 << v;
        if (v != last) changes++;
        last = v;
    }
    report("locus", "variant_cv_spans", changes, seen == 0x3f && last == 5 && changes == 6);
}

// AMOUNT at zero, then full CV through a full attenuverter: louder.
static void testCv() {
    Locus m; long fr = 0;
    m.onSampleRateChange({SR, 1.f / SR});
    patchOutputs(m);
    m.params[Locus::ENGINE_PARAM].setValue(1.f); // water: its level follows AMOUNT steadily
    m.params[Locus::AMOUNT_PARAM].setValue(0.05f);
    run(m, fr, 0.5f);
    Stats quiet;
    run(m, fr, 6.f, &quiet);
    connect(m, Locus::AMOUNT_INPUT, 10.f);
    m.params[Locus::AMOUNT_ATT_PARAM].setValue(1.f);
    run(m, fr, 0.5f);
    Stats loud;
    run(m, fr, 6.f, &loud);
    report("locus", "cv_amount_louder", loud.rms() / std::max(1e-6, quiet.rms()), loud.rms() > 1.5 * quiet.rms());
    // the attenuverter at zero ignores the jack
    m.params[Locus::AMOUNT_ATT_PARAM].setValue(0.f);
    report("locus", "cv_att_zero", m.control(Locus::AMOUNT_PARAM, Locus::AMOUNT_ATT_PARAM, Locus::AMOUNT_INPUT),
           std::fabs(m.control(Locus::AMOUNT_PARAM, Locus::AMOUNT_ATT_PARAM, Locus::AMOUNT_INPUT) - 0.05f) < 1e-6f);
}

static void testNan() {
    Locus m; long fr = 0;
    m.onSampleRateChange({SR, 1.f / SR});
    patchOutputs(m);
    const int ins[6] = {Locus::AMOUNT_INPUT, Locus::P1_INPUT, Locus::P2_INPUT, Locus::P3_INPUT,
                        Locus::P4_INPUT, Locus::VARIANT_INPUT};
    const int atts[6] = {Locus::AMOUNT_ATT_PARAM, Locus::P1_ATT_PARAM, Locus::P2_ATT_PARAM,
                         Locus::P3_ATT_PARAM, Locus::P4_ATT_PARAM, Locus::VARIANT_ATT_PARAM};
    Stats l;
    for (int e = 0; e < locus::kEngineCount; e++) {
        m.params[Locus::ENGINE_PARAM].setValue((float)e);
        for (int i = 0; i < 6; i++) {
            connect(m, ins[i], NAN);
            m.params[atts[i]].setValue(1.f);
        }
        run(m, fr, 0.5f, &l);
        for (int i = 0; i < 6; i++) connect(m, ins[i], 0.f);
        run(m, fr, 0.5f, &l);
    }
    report("locus", "nan_inputs_outputs_finite", l.nans, l.nans == 0);
}

// Right unpatched: L carries the mono sum; patched: L and R differ.
static void testMono() {
    Locus m; long fr = 0;
    m.onSampleRateChange({SR, 1.f / SR});
    m.params[Locus::ENGINE_PARAM].setValue(3.f); // wind, a wide bed
    patchOutputs(m, true);
    run(m, fr, 1.f);
    double diff = 0;
    for (int i = 0; i < 48000; i++) {
        m.process(makeArgs(fr++));
        diff += std::fabs(m.outputs[Locus::OUT_L_OUTPUT].getVoltage() - m.outputs[Locus::OUT_R_OUTPUT].getVoltage());
    }
    report("locus", "stereo_differs", diff / 48000, diff / 48000 > 1e-3);
    patchOutputs(m, false);
    Stats mono;
    run(m, fr, 1.f, &mono);
    report("locus", "mono_sum_finite_audible", mono.rms(), mono.nans == 0 && mono.rms() > 0.02);
}

static void testSampleRate() {
    Locus m; long fr = 0;
    patchOutputs(m);
    const float rates[3] = {44100.f, 96000.f, 192000.f};
    Stats l;
    for (float sr : rates) {
        m.onSampleRateChange({sr, 1.f / sr});
        for (int e = 0; e < locus::kEngineCount; e++) {
            m.params[Locus::ENGINE_PARAM].setValue((float)e);
            run(m, fr, 0.3f, &l);
        }
    }
    report("locus", "sample_rates_finite", l.nans, l.nans == 0 && l.peak < 10.f);
}

// A saved patch with a fixed seed plays the same samples when loaded again.
static void testFixedSeed() {
    Locus a; long fa = 0;
    a.onSampleRateChange({SR, 1.f / SR});
    patchOutputs(a);
    a.params[Locus::ENGINE_PARAM].setValue(5.f); // fire
    a.params[Locus::VARIANT_PARAM].setValue(0.5f); // Brush, the second of three
    a.fixedSeed = true;
    a.seed = 12345;
    a.quality = 2;
    json_t* saved = a.dataToJson();

    std::vector<float> first;
    for (int k = 0; k < 2; k++) {
        Locus b; long fb = 0;
        b.onSampleRateChange({SR, 1.f / SR});
        patchOutputs(b);
        b.params[Locus::ENGINE_PARAM].setValue(5.f);
        b.params[Locus::VARIANT_PARAM].setValue(0.5f); // Rack restores params itself
        b.dataFromJson(saved);
        std::vector<float> got;
        for (int i = 0; i < 48000; i++) {
            b.process(makeArgs(fb++));
            got.push_back(b.outputs[Locus::OUT_L_OUTPUT].getVoltage());
        }
        if (k == 0) {
            first = got;
            report("locus", "json_restores", b.core.curVariant + 10 * b.quality, b.core.curVariant == 1 && b.quality == 2 && b.fixedSeed && b.seed == 12345);
        } else {
            long diff = 0;
            for (size_t i = 0; i < got.size(); i++) diff += got[i] != first[i];
            report("locus", "fixed_seed_same_samples", diff, diff == 0);
        }
    }
    json_decref(saved);
}

SMOKE_MAIN(testDefaults, testEngines, testVariantCv, testCv, testNan, testMono, testSampleRate, testFixedSeed)
