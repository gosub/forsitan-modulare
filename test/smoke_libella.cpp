// smoke_libella - offline checks for the libella expander and what pellicula
// hands it. See smoke_harness.hpp for the shared scaffolding.
//
// A pellicula and a libella are linked as Rack links them (libella on the
// right) and the message flipped after every frame, as the engine does.
// pellicula plays a synthetic kit of DC samples, so a voice's level is
// known exactly. Checked: alone, libella is silent; SPREAD at 0 centres
// every voice at -3 dB a side; unpatched, SPREAD fans voice 1 hard left and
// voice 8 hard right; PAN moves a voice and SPREAD scales it; a mono PAN
// moves every voice; a voice past a poly PAN's channels is fanned; pan is latched at the hit; EOC fires at the end
// of the sample, and earlier when the decay falls below -60 dB; a retrigger
// does not fire it and a choke does; the gate mode is high while the voice
// sounds; ENV is 10 V at the hit and falls; the menu survives a save.

#include "smoke_harness.hpp"
#include "../src/pellicula.cpp"
#include "../src/libella.cpp"

static const char* MOD = "libella";

static void flip(Module::Expander& e) {
    if (!e.messageFlipRequested) return;
    std::swap(e.producerMessage, e.consumerMessage);
    e.messageFlipRequested = false;
}

// a DC sample at 1.0 (5 V out of pellicula at full level), `seconds` long
static Sample dc(float seconds) {
    Sample s;
    s.sampleRate = SR;
    s.l.assign((size_t)(seconds * SR), 1.f);
    return s;
}

struct Rig {
    Pellicula p;
    Libella lb;
    long fr = 0;
    Rig() {
        p.model = modelPellicula;
        lb.model = modelLibella;
        p.rightExpander.module = &lb;
        lb.leftExpander.module = &p;
        p.crush12 = false;
        auto kit = std::make_shared<Kit>();
        for (int i = 0; i < 8; i++) kit->samples.push_back(dc(1.f));
        p.bank = kit;
        for (int v = 0; v < 8; v++)
            p.params[Pellicula::LEVEL_PARAM + v].setValue(1.f);
        step();
    }
    void step() {
        p.process(makeArgs(fr));
        lb.process(makeArgs(fr));
        flip(lb.leftExpander);
        fr++;
    }
    void run(float seconds) {
        for (long i = 0; i < (long)(seconds * SR); i++) step();
    }
    void hit(int v) {
        p.params[Pellicula::TRIG_PARAM + v].setValue(1.f);
        step();
        p.params[Pellicula::TRIG_PARAM + v].setValue(0.f);
        step();
    }
    float L() { return lb.outputs[Libella::L_OUTPUT].getVoltage(); }
    float R() { return lb.outputs[Libella::R_OUTPUT].getVoltage(); }
    float eoc(int v) { return lb.outputs[Libella::EOC_OUTPUT].getVoltage(v); }
    float env(int v) { return lb.outputs[Libella::ENV_OUTPUT].getVoltage(v); }
    void spread(float s) { lb.params[Libella::SPREAD_PARAM].setValue(s); }
    void pan(int channels, int v, float volts) {
        lb.inputs[Libella::PAN_INPUT].channels = channels;
        lb.inputs[Libella::PAN_INPUT].setVoltage(volts, v);
    }
    // seconds until voice v's EOC goes high, or -1 within `limit`
    float untilEoc(int v, float limit) {
        for (long i = 0; i < (long)(limit * SR); i++) {
            step();
            if (eoc(v) > 5.f) return i / SR;
        }
        return -1.f;
    }
};

static bool near(float a, float b, float tol = 1e-4f) { return std::fabs(a - b) <= tol; }

static void testAlone() {
    Libella lb;
    lb.model = modelLibella;
    float peak = 0.f;
    for (long i = 0; i < 1000; i++) {
        lb.process(makeArgs(i));
        peak = std::max(peak, std::fabs(lb.outputs[Libella::L_OUTPUT].getVoltage()));
        peak = std::max(peak, std::fabs(lb.outputs[Libella::ENV_OUTPUT].getVoltage(0)));
    }
    report(MOD, "alone_silent", peak, peak == 0.f);
}

static void testCentred() {
    Rig r;
    r.spread(0.f);
    r.hit(3);
    r.run(0.01f);
    float want = 5.f * std::sqrt(0.5f);
    report(MOD, "centred_L", r.L(), near(r.L(), want));
    report(MOD, "centred_R", r.R(), near(r.R(), want));
}

static void testFan() {
    Rig r;
    r.spread(1.f);
    r.hit(0);
    r.run(0.01f);
    report(MOD, "fan_voice1_left", r.R(), near(r.L(), 5.f) && near(r.R(), 0.f));
    Rig q;
    q.spread(1.f);
    q.hit(7);
    q.run(0.01f);
    report(MOD, "fan_voice8_right", q.L(), near(q.L(), 0.f) && near(q.R(), 5.f));
}

static void testPanCv() {
    Rig r;
    r.spread(1.f);
    r.pan(8, 2, 5.f);
    r.hit(2);
    r.run(0.01f);
    report(MOD, "pan_hard_right", r.L(), near(r.L(), 0.f) && near(r.R(), 5.f));
    Rig q;
    q.spread(0.5f);
    q.pan(8, 2, 5.f);
    q.hit(2);
    q.run(0.01f);
    // half the spread: a quarter of the way right of centre
    report(MOD, "pan_scaled_by_spread", q.R() / 5.f,
           near(q.L(), 5.f * std::sqrt(0.25f)) && near(q.R(), 5.f * std::sqrt(0.75f)));
    // two channels: voice 8 has none, so it is fanned
    Rig f;
    f.spread(1.f);
    f.pan(2, 0, -5.f);
    f.hit(7);
    f.run(0.01f);
    report(MOD, "pan_past_channels_fanned", f.L(), near(f.L(), 0.f) && near(f.R(), 5.f));
    // one channel: every voice follows it
    Rig m;
    m.spread(1.f);
    m.pan(1, 0, -5.f);
    m.hit(7);
    m.run(0.01f);
    report(MOD, "pan_mono_every_voice", m.R(), near(m.L(), 5.f) && near(m.R(), 0.f));
}

static void testLatch() {
    Rig r;
    r.spread(1.f);
    r.pan(8, 0, -5.f);
    r.hit(0);
    r.run(0.01f);
    r.pan(8, 0, 5.f);
    r.run(0.01f);
    report(MOD, "latch_holds_tail", r.R(), near(r.L(), 5.f) && near(r.R(), 0.f));
    r.hit(0);
    r.run(0.01f);
    report(MOD, "latch_next_hit_moves", r.L(), near(r.L(), 0.f) && near(r.R(), 5.f));
}

static void testEoc() {
    Rig r;
    r.hit(0);
    float t = r.untilEoc(0, 2.f);
    // the 1 s sample, less the two frames of the hit
    report(MOD, "eoc_at_sample_end_s", t, t > 0.99f && t < 1.0f);
    float width = 0.f;
    while (r.eoc(0) > 5.f) { r.step(); width += 1.f / SR; }
    report(MOD, "eoc_trigger_ms", width * 1000.f, width > 0.0009f && width < 0.0012f);

    Rig d;
    // tau = 5 ms * 1000^0.3 = 39.7 ms; -60 dB after 6.91 tau = 274 ms
    d.p.params[Pellicula::DECAY_PARAM].setValue(0.3f);
    d.hit(0);
    t = d.untilEoc(0, 2.f);
    report(MOD, "eoc_at_decay_floor_s", t, t > 0.26f && t < 0.285f);

    Rig q;
    q.hit(0);
    q.run(0.6f);
    q.hit(0);
    t = q.untilEoc(0, 0.6f);
    report(MOD, "eoc_not_on_retrigger", t, t < 0.f);
    t = q.untilEoc(0, 0.5f);
    report(MOD, "eoc_after_retrigger_s", t, t > 0.39f && t < 0.41f);

    Rig c;
    c.p.chokeGroup[0] = c.p.chokeGroup[1] = 1;
    c.hit(0);
    c.run(0.1f);
    c.hit(1);
    report(MOD, "eoc_on_choke", c.eoc(0), c.eoc(0) > 5.f || c.untilEoc(0, 0.01f) >= 0.f);
}

static void testGate() {
    Rig r;
    r.lb.eocGate = true;
    float before = r.eoc(0);
    r.hit(0);
    r.run(0.5f);
    float during = r.eoc(0);
    r.run(0.6f);
    float after = r.eoc(0);
    report(MOD, "gate_follows_voice", during,
           before == 0.f && during == 10.f && after == 0.f);
}

static void testEnv() {
    Rig r;
    // a cable in each, or Rack keeps the jack at 0 channels
    r.lb.outputs[Libella::EOC_OUTPUT].channels = 1;
    r.lb.outputs[Libella::ENV_OUTPUT].channels = 1;
    r.p.params[Pellicula::DECAY_PARAM].setValue(0.3f);
    r.hit(0);
    float first = r.env(0);
    r.run(0.04f);
    float later = r.env(0);
    report(MOD, "env_10v_at_hit", first, first > 9.9f);
    report(MOD, "env_falls", later, later < first * 0.4f && later > 0.f);
    report(MOD, "poly_channels", r.lb.outputs[Libella::EOC_OUTPUT].getChannels(),
           r.lb.outputs[Libella::EOC_OUTPUT].getChannels() == 8
           && r.lb.outputs[Libella::ENV_OUTPUT].getChannels() == 8);
}

static void testJson() {
    Libella a, b;
    a.eocGate = true;
    json_t* j = a.dataToJson();
    b.dataFromJson(j);
    json_decref(j);
    report(MOD, "json_eoc_gate", b.eocGate, b.eocGate);
}

SMOKE_MAIN(testAlone, testCentred, testFan, testPanCv, testLatch, testEoc,
           testGate, testEnv, testJson)
