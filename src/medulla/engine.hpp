// engine.hpp - medulla's playback: three heads, a phase vocoder for H, an
// overlap-add for P and one for R, and the delay that lines them up.
//
// The engine reads a Material, the three components the analysis made, and
// never owns or frees it: the module swaps materials between samples and
// hands the old one back to its worker. Everything here is preallocated;
// process() neither allocates nor locks.
//
// Alignment (doc/design/medulla.md 7.8): the PV trails its head by N_pv / 2,
// an OLA by N_ola / 2, so P and R are delayed by the difference. At stretch
// 1x and pitch 0 the three outputs then sum to the input, N_pv / 2 late.

#pragma once

#include "heads.hpp"
#include "ola.hpp"
#include "pv.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace medulla {

struct Material {
    int channels = 0;
    long length = 0;
    const float* comp[COMP_COUNT][2] = { { nullptr, nullptr }, { nullptr, nullptr }, { nullptr, nullptr } };

    Source source(int k) const {
        Source s;
        s.channels = channels;
        s.length = length;
        s.ch[0] = comp[k][0];
        s.ch[1] = comp[k][1] ? comp[k][1] : comp[k][0];
        return s;
    }
};

struct Controls {
    float alpha[COMP_COUNT] = { 1.f, 1.f, 1.f };   // stretch, > 1 slower
    int dir[COMP_COUNT] = { 1, 1, 1 };              // +1 forward, -1 back
    bool freeze[COMP_COUNT] = { false, false, false };
    float rho[COMP_COUNT] = { 1.f, 1.f, 1.f };      // pitch factor
    float loopStart = 0.f, loopEnd = 1.f;           // fractions of the buffer
    bool scrub = false;
    float scrubFrac[COMP_COUNT] = { 0.f, 0.f, 0.f };
    bool reset = false;
    int loopMode = LOOP_INDEPENDENT;
    bool oneShotHold = false;
    bool reverseGrains = true;
    // stretch engine, applied at each one's next hop
    int pvSize = 4096;
    int pvPhase = PV_LOCKED;
    bool stereoLinked = true;
    int olaSize = 512;
    int olaJitter = JITTER_LOW;
};

struct Out {
    float comp[COMP_COUNT][2] = { { 0.f, 0.f }, { 0.f, 0.f }, { 0.f, 0.f } };
    float posFrac[COMP_COUNT] = { 0.f, 0.f, 0.f };
    bool eoc[COMP_COUNT] = { false, false, false };
};

struct DelayLine {
    static const int kSize = 8192;
    static const int kMask = kSize - 1;
    float buf[2][kSize];
    int w = 0;
    DelayLine() { clear(); }
    void clear() { std::memset(buf, 0, sizeof buf); w = 0; }
    void process(float& l, float& r, int delay) {
        buf[0][w] = l;
        buf[1][w] = r;
        int rd = (w - delay) & kMask;
        l = buf[0][rd];
        r = buf[1][rd];
        w = (w + 1) & kMask;
    }
};

struct Engine {
    Transport tr;
    PhaseVocoder pv;
    GrainOla ola[2];           // P, R
    DelayLine delay[2];        // P, R
    const Material* mat = nullptr;
    float sampleRate = 48000.f;
    float endGain[COMP_COUNT] = { 1.f, 1.f, 1.f };   // one-shot Silence fade
    float fadeStep = 1.f / 240.f;

    Engine() {
        ola[0].seed(0x1234567u);
        ola[1].seed(0x89abcdeu);
    }

    void setSampleRate(float sr) {
        sampleRate = sr;
        fadeStep = 1.f / std::max(1.f, 0.005f * sr);   // 5 ms
    }

    // the shortest loop: one PV frame at the largest size (doc/design 7.3)
    static long minLoop() { return PhaseVocoder::kMaxN; }

    // A new material (or none). Heads keep their place in the loop; the
    // synthesis state runs on, so the swap sounds like a splice, not a stop.
    void setMaterial(const Material* m, const Controls& c) {
        mat = m;
        tr.setLength(m ? m->length : 0, c.loopStart, c.loopEnd, minLoop());
    }

    void clear() {
        pv.reset();
        ola[0].reset();
        ola[1].reset();
        delay[0].clear();
        delay[1].clear();
    }

    Out process(const Controls& c) {
        Out o;
        if (!mat || mat->length <= 0) return o;

        tr.setLoop(c.loopStart, c.loopEnd, minLoop());
        HeadInput hi;
        for (int k = 0; k < COMP_COUNT; ++k) {
            hi.rate[k] = c.dir[k] / (double)std::max(1e-3f, c.alpha[k]);
            hi.freeze[k] = c.freeze[k];
            hi.scrubFrac[k] = c.scrubFrac[k];
        }
        hi.scrub = c.scrub;
        hi.reset = c.reset;
        hi.loopMode = c.loopMode;

        pv.size = c.pvSize;
        pv.phaseMode = c.pvPhase;
        pv.linked = c.stereoLinked;
        for (int j = 0; j < 2; ++j) {
            ola[j].size = c.olaSize;
            ola[j].jitter = c.olaJitter;
        }

        // H
        float l, r;
        pv.process(mat->source(COMP_H), tr.pos[COMP_H], c.rho[COMP_H], &l, &r);
        o.comp[COMP_H][0] = l;
        o.comp[COMP_H][1] = r;

        // P and R, delayed to meet H
        int d = std::max(0, pv.latency() - ola[0].latency());
        for (int j = 0; j < 2; ++j) {
            int k = COMP_P + j;
            bool rev = tr.dir[k] < 0 && c.reverseGrains;
            ola[j].process(mat->source(k), tr.pos[k], c.rho[k], rev, &l, &r);
            delay[j].process(l, r, d);
            o.comp[k][0] = l;
            o.comp[k][1] = r;
        }

        // the heads move after the frames are read, so a frame read now is
        // centred on where the head stood this sample: latency exactly N / 2
        tr.step(hi);

        // One-shot Silence: a head stopped at its end fades out (Hold keeps
        // sounding: the head is still, so its frames are a freeze)
        for (int k = 0; k < COMP_COUNT; ++k) {
            bool mute = c.loopMode == LOOP_ONESHOT && !c.oneShotHold && tr.ended[k];
            float target = mute ? 0.f : 1.f;
            if (endGain[k] < target) endGain[k] = std::min(target, endGain[k] + fadeStep);
            else if (endGain[k] > target) endGain[k] = std::max(target, endGain[k] - fadeStep);
            o.comp[k][0] *= endGain[k];
            o.comp[k][1] *= endGain[k];
            o.posFrac[k] = (float)tr.frac(k);
            o.eoc[k] = tr.eoc[k];
        }
        return o;
    }
};

} // namespace medulla
