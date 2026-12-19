// smoke_adest - offline checks for the adest module.
// See smoke_harness.hpp for the shared scaffolding and CSV format.
//
// The engine is the Paradox firmware's arithmetic; these check what the port
// adds or could break: sound at the defaults and from every snapshot, the
// bounds, the seeds (drawn by a hand on RnD, kept by a patch, never by a
// load), the CV law, the external input through MIX, and the sample rate
// change that swaps the lines.

#include "smoke_harness.hpp"
#include "../src/adest.cpp"

#include <chrono>
#include <thread>

static Stats run(Adest& m, long& frame, double seconds, int out = Adest::OUT_L_OUTPUT) {
    Stats s;
    const long n = (long)(seconds * SR);
    for (long i = 0; i < n; i++) {
        m.process(makeArgs(frame++));
        s.add(m.outputs[out].getVoltage());
    }
    return s;
}

static void setSnapshot(Adest& m, int k) {
    const adest::Snapshot& s = adest::kSnapshots[k];
    for (int c = 0; c < adest::kChannels; c++) {
        m.params[Adest::A_PARAM + c].setValue(s.ch[c].var);
        m.params[Adest::A_RND_PARAM + c].setValue(s.ch[c].rnd);
    }
    m.params[Adest::SIZE_PARAM].setValue(s.size);
    m.params[Adest::ASYM_PARAM].setValue(s.asym);
    m.params[Adest::DECAY_PARAM].setValue(s.decay);
    m.params[Adest::HP_PARAM].setValue(s.hp);
    m.params[Adest::LP_PARAM].setValue(s.lp);
    m.params[Adest::MIX_PARAM].setValue(0.f);
    m.loadSnapshotSeeds(k);
}

// The defaults are the first snapshot: it speaks, and stays inside the
// clipper's +-5 V.
static void testDefaults() {
    Adest m; long fr = 0;
    run(m, fr, 2.0);
    Stats l = run(m, fr, 3.0, Adest::OUT_L_OUTPUT);
    Stats r = run(m, fr, 3.0, Adest::OUT_R_OUTPUT);
    report("adest", "default_nans", l.nans + r.nans, l.nans + r.nans == 0);
    report("adest", "default_rms_l", l.rms(), l.rms() > 0.05);
    report("adest", "default_rms_r", r.rms(), r.rms() > 0.05);
    report("adest", "default_peak", std::max(l.peak, r.peak), std::max(l.peak, r.peak) <= 5.0001f);
}

// Every snapshot makes sound and none escapes the bounds.
static void testSnapshots() {
    int silent = 0, bad = 0;
    double minRms = 1e9;
    for (int k = 0; k < adest::kNumSnapshots; k++) {
        Adest m; long fr = 0;
        setSnapshot(m, k);
        run(m, fr, 2.0);
        Stats s = run(m, fr, 2.0);
        Stats t = run(m, fr, 0.5, Adest::OUT_R_OUTPUT);
        if (s.nans || t.nans || s.peak > 5.0001f || t.peak > 5.0001f) bad++;
        if (s.rms() < 0.02) silent++;
        minRms = std::min(minRms, s.rms());
    }
    report("adest", "snapshots_bounded", bad, bad == 0);
    report("adest", "snapshots_silent", silent, silent == 0);
    report("adest", "snapshots_min_rms", minRms, true);
}

// A whole-number move of an RnD knob draws new seeds for its row only; a move
// within the same whole number draws none.
static void testReroll() {
    Adest m; long fr = 0;
    run(m, fr, 0.01);
    uint8_t b1[adest::kChannels], b2[adest::kChannels];
    for (int c = 0; c < adest::kChannels; c++) { b1[c] = m.engine.bs1[c]; b2[c] = m.engine.bs2[c]; }

    m.params[Adest::P_RND_PARAM].setValue(78.3f);   // rounds to the same 78
    run(m, fr, 0.01);
    bool same = m.engine.bs1[adest::CH_P] == b1[adest::CH_P] && m.engine.bs2[adest::CH_P] == b2[adest::CH_P];
    report("adest", "reroll_none_within_integer", same ? 0 : 1, same);

    m.params[Adest::P_RND_PARAM].setValue(79.f);
    run(m, fr, 0.01);
    bool moved = m.engine.bs1[adest::CH_P] != b1[adest::CH_P] || m.engine.bs2[adest::CH_P] != b2[adest::CH_P];
    int others = 0;
    for (int c = 0; c < adest::kChannels; c++)
        if (c != adest::CH_P && (m.engine.bs1[c] != b1[c] || m.engine.bs2[c] != b2[c])) others++;
    report("adest", "reroll_on_new_integer", moved ? 1 : 0, moved);
    report("adest", "reroll_only_its_row", others, others == 0);

    // RnD to zero draws nothing: the row has no spread to seed
    uint8_t a1 = m.engine.bs1[adest::CH_A];
    m.params[Adest::A_RND_PARAM].setValue(0.f);
    run(m, fr, 0.01);
    report("adest", "reroll_not_at_zero", m.engine.bs1[adest::CH_A], m.engine.bs1[adest::CH_A] == a1);
}

// The seeds travel with the patch, and loading one draws nothing even though
// its RnD values differ from the module's.
static void testSeedsInPatch() {
    Adest a; long fa = 0;
    a.params[Adest::DEL_RND_PARAM].setValue(12.f);
    run(a, fa, 0.01);   // draws new DEL seeds
    json_t* data = a.dataToJson();

    Adest b; long fb = 0;
    run(b, fb, 0.01);
    b.params[Adest::DEL_RND_PARAM].setValue(12.f);   // as a patch load sets it
    b.dataFromJson(data);
    run(b, fb, 0.01);
    int diff = 0;
    for (int c = 0; c < adest::kChannels; c++)
        if (a.engine.bs1[c] != b.engine.bs1[c] || a.engine.bs2[c] != b.engine.bs2[c]) diff++;
    json_decref(data);
    report("adest", "seeds_restored", diff, diff == 0);

    // and the two render the same
    double maxErr = 0.0;
    Adest c; long fc = 0;
    Adest d; long fd = 0;
    json_t* dj = c.dataToJson();
    d.dataFromJson(dj);
    json_decref(dj);
    for (long i = 0; i < (long)(0.5 * SR); i++) {
        c.process(makeArgs(fc++));
        d.process(makeArgs(fd++));
        maxErr = std::max(maxErr, (double)std::fabs(c.outputs[Adest::OUT_L_OUTPUT].getVoltage()
                                                   - d.outputs[Adest::OUT_L_OUTPUT].getVoltage()));
    }
    report("adest", "same_patch_same_sound", maxErr, maxErr < 1e-6);
}

// CV adds to VaR at +-5 V over half the knob, clamped to the knob's range.
static void testCv() {
    Adest m; long fr = 0;
    m.params[Adest::P_PARAM].setValue(40.f);
    m.inputs[Adest::P_CV_INPUT].channels = 1;
    m.inputs[Adest::P_CV_INPUT].setVoltage(2.f);
    run(m, fr, 0.01);
    report("adest", "cv_adds", m.engine.ctl.var[adest::CH_P],
           std::fabs(m.engine.ctl.var[adest::CH_P] - (40.f + 25.4f)) < 1e-3f);
    m.inputs[Adest::P_CV_INPUT].setVoltage(10.f);
    run(m, fr, 0.01);
    report("adest", "cv_clamps", m.engine.ctl.var[adest::CH_P], m.engine.ctl.var[adest::CH_P] == 127.f);
}

// MIX at 1 puts the inputs into the reverb in place of the voices: silence
// in, silence out (after the voices' tails ring away), and a sine in comes
// out.
static void testExternal() {
    Adest m; long fr = 0;
    m.params[Adest::MIX_PARAM].setValue(1.f);
    m.params[Adest::DECAY_PARAM].setValue(0.f);
    m.params[Adest::SIZE_PARAM].setValue(1.f);
    m.engine.recompute(true);
    run(m, fr, 1.0);
    Stats quiet = run(m, fr, 0.5);
    m.inputs[Adest::IN_L_INPUT].channels = 1;
    double ph = 0.0;
    Stats loud;
    for (long i = 0; i < (long)(1.0 * SR); i++) {
        m.inputs[Adest::IN_L_INPUT].setVoltage(5.f * (float)std::sin(ph));
        ph += 2.0 * M_PI * 220.0 / SR;
        m.process(makeArgs(fr++));
        if (i > SR / 2) loud.add(m.outputs[Adest::OUT_R_OUTPUT].getVoltage());
    }
    report("adest", "external_quiet_without_input", quiet.rms(), quiet.rms() < 0.05);
    report("adest", "external_sine_through", loud.rms(), loud.rms() > 0.3 && loud.nans == 0);
}

// A sample rate change swaps the lines through a worker and fades around it;
// the module keeps speaking afterwards at the new rate's line lengths.
static void testSampleRateSwap() {
    Adest m; long fr = 0;
    run(m, fr, 0.5);
    m.engine.setSampleRate(96000.f);
    Stats s;
    bool swapped = false;
    for (long i = 0; i < (long)(3.0 * SR) && !swapped; i++) {
        m.process(makeArgs(fr++));
        s.add(m.outputs[Adest::OUT_L_OUTPUT].getVoltage());
        swapped = m.live.itN == adest::itSamples(96000.f) && m.swapGain >= 1.f;
        if (!swapped && m.job) std::this_thread::sleep_for(std::chrono::microseconds(50));
    }
    report("adest", "sr_swap_done", swapped ? 1 : 0, swapped);
    Stats after = run(m, fr, 2.0);
    report("adest", "sr_swap_bounded", s.nans + after.nans, s.nans + after.nans == 0 && after.peak <= 5.0001f);
    report("adest", "sr_swap_speaks", after.rms(), after.rms() > 0.05);
}

// Nothing the knobs can reach makes a NaN or passes the bounds.
static void testFuzz() {
    Adest m; long fr = 0;
    int bad = 0;
    for (int round = 0; round < 40; round++) {
        for (int p = 0; p < Adest::PARAMS_LEN; p++) {
            ParamQuantity* q = m.paramQuantities[p];
            float v = q->minValue + random::uniform() * (q->maxValue - q->minValue);
            if (random::uniform() < 0.2f) v = random::uniform() < 0.5f ? q->minValue : q->maxValue;
            m.params[p].setValue(v);
        }
        Stats s = run(m, fr, 0.15);
        if (s.nans || s.peak > 5.0001f) bad++;
    }
    report("adest", "fuzz_bounded", bad, bad == 0);
}

SMOKE_MAIN(testDefaults, testSnapshots, testReroll, testSeedsInPatch, testCv,
           testExternal, testSampleRateSwap, testFuzz)
