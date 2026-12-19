// adest_probe - adest's engine against the firmware it ports.
//
// Builds the Paradox firmware's own DSP file (github.com/awonak/paradox,
// MIT; not vendored here) beside src/adest/adest.hpp, gives both the same
// snapshot and the same input, and compares every output sample. The port
// claims to be the firmware's arithmetic, so the expected difference is 0.
//
//   git clone https://github.com/awonak/paradox /path/to/paradox
//   make adest_probe PARADOX_DIR=/path/to/paradox
//   ./adest_probe [seconds]
//
// Exits nonzero if any snapshot, at any MIX tried, differs at all.
#include "paradox_dsp.h"
#include "../src/adest/adest.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace pd = paradox_dsp;

static double compare(int snap, float mix, double seconds, double& refRms) {
    pd::Init(48000.f);
    const pd::FactorySnapshot& s = pd::kFactorySnapshots[snap];
    pd::ApplySnapshotSeeds(s);
    pd::ToneParams tp;
    tp.a_var = s.A.var; tp.p_var = s.P.var; tp.rm_var = s.RM.var;
    tp.fm_var = s.FM.var; tp.m_var = s.M.var; tp.del_var = s.DEL.var;
    tp.a_rnd = s.A.rnd; tp.p_rnd = s.P.rnd; tp.rm_rnd = s.RM.rnd;
    tp.fm_rnd = s.FM.rnd; tp.m_rnd = s.M.rnd; tp.del_rnd = s.DEL.rnd;
    pd::SetToneParams(tp);
    pd::ReverbParams rp;
    rp.size = s.size; rp.asym = s.asym; rp.decay = s.decay;
    rp.hp = s.hp; rp.lp = s.lp; rp.mix = mix;
    pd::SetReverbParams(rp);
    pd::UpdateControlRate(true);

    const float sr = 48000.f;
    std::vector<float> it(adest::itSamples(sr) * adest::kVoices);
    std::vector<float> rl(adest::revSamples(sr) * adest::kVoices);
    std::vector<float> rr(adest::revSamples(sr) * adest::kVoices);
    adest::Engine e;
    e.setSampleRate(sr);
    e.attach(it.data(), adest::itSamples(sr), rl.data(), rr.data(), adest::revSamples(sr));
    const adest::Snapshot& t = adest::kSnapshots[snap];
    uint8_t b1[adest::kChannels], b2[adest::kChannels];
    adest::Controls c;
    for (int k = 0; k < adest::kChannels; k++) {
        b1[k] = t.ch[k].bs1;
        b2[k] = t.ch[k].bs2;
        c.var[k] = t.ch[k].var;
        c.rnd[k] = t.ch[k].rnd;
    }
    e.setSeeds(b1, b2);
    c.size = t.size; c.asym = t.asym; c.decay = t.decay;
    c.hp = t.hp; c.lp = t.lp; c.mix = mix;
    e.setControls(c);
    e.recompute(true);

    const int B = 48;
    float inL[B], inR[B], oL[B], oR[B];
    const float* ins[2] = {inL, inR};
    float* outs[2] = {oL, oR};
    double maxErr = 0.0, sum2 = 0.0, ph = 0.0;
    long n = 0;
    const long blocks = (long)(seconds * sr) / B;
    for (long b = 0; b < blocks; b++) {
        for (int i = 0; i < B; i++) {
            inL[i] = inR[i] = 0.5f * (float)std::sin(ph);
            ph += 2.0 * M_PI * 330.0 / sr;
        }
        pd::Process(ins, outs, B);
        for (int i = 0; i < B; i++) {
            float l, r;
            e.process((inL[i] + inR[i]) * 0.5f, l, r);
            maxErr = std::max(maxErr, (double)std::max(std::fabs(l - oL[i]), std::fabs(r - oR[i])));
            sum2 += (double)oL[i] * oL[i];
            n++;
        }
    }
    refRms = n ? std::sqrt(sum2 / n) : 0.0;
    return maxErr;
}

int main(int argc, char** argv) {
    const double seconds = argc > 1 ? std::atof(argv[1]) : 20.0;
    const float mixes[] = {0.f, 0.5f, 1.f};
    int fails = 0;
    printf("snapshot,mix,max_abs_diff,firmware_rms\n");
    for (int k = 0; k < pd::kNumFactorySnapshots; k++)
        for (float mix : mixes) {
            double rms = 0.0;
            const double err = compare(k, mix, seconds, rms);
            printf("%d,%.1f,%g,%.4f\n", k + 1, mix, err, rms);
            if (err != 0.0) fails++;
        }
    printf("%s: %d of %d runs differ\n", fails ? "FAIL" : "PASS", fails,
           pd::kNumFactorySnapshots * 3);
    return fails ? 1 : 0;
}
