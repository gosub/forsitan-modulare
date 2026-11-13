// engine.hpp - medulla's playback. FREE: two heads, a phase vocoder for H,
// an overlap-add for P, and the delay that lines them up. BEAT (beat.hpp):
// hits copied on the scaled grid, the same two engines on the tails.
//
// The engine reads a Material, the two components the analysis made, and
// never owns or frees it: the module swaps materials between samples and
// hands the old one back to its worker. Everything here is preallocated;
// process() neither allocates nor locks.
//
// Alignment (doc/design/medulla.md 7.8): the PV trails its head by N_pv / 2,
// an OLA by N_ola / 2, so P is delayed by the difference. At stretch 1x and
// pitch 0 the two outputs then sum to the input, N_pv / 2 late.

#pragma once

#include "beat.hpp"
#include "heads.hpp"
#include "material.hpp"
#include "ola.hpp"
#include "pv.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace medulla {

struct Controls {
    float alpha[COMP_COUNT] = { 1.f, 1.f };   // stretch, > 1 slower
    int dir[COMP_COUNT] = { 1, 1 };              // +1 forward, -1 back
    bool freeze[COMP_COUNT] = { false, false };
    float rho[COMP_COUNT] = { 1.f, 1.f };      // pitch factor
    float loopStart = 0.f, loopEnd = 1.f;           // fractions of the buffer
    bool scrub = false;
    float scrubFrac[COMP_COUNT] = { 0.f, 0.f };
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
    // BEAT
    int mode = MODE_FREE;
    int tails = TAILS_BOTH;
    // slots from TRIG
    bool slotMode = false;      // TRIG patched
    bool trig = false;          // its rising edge
    bool gate = false;          // TRIG high
    long slot = 0;
    int trigMode = TRIG_ONESHOT;
};

struct Out {
    float comp[COMP_COUNT][2] = { { 0.f, 0.f }, { 0.f, 0.f } };
    float posFrac[COMP_COUNT] = { 0.f, 0.f };
    bool eoc[COMP_COUNT] = { false, false };
    bool hit = false;       // a hit was played (BEAT) or passed by the H head (FREE)
    int mode = MODE_FREE;   // the mode sounding now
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
    BeatPlayer beat;
    PhaseVocoder pv;
    GrainOla ola;              // P
    DelayLine delay;           // P
    const Material* mat = nullptr;
    float sampleRate = 48000.f;
    float endGain[COMP_COUNT] = { 1.f, 1.f };   // one-shot Silence fade
    float fadeStep = 1.f / 240.f;
    int mode = MODE_FREE;       // the mode sounding
    float modeGain = 1.f;       // dips to switch modes without a click
    bool fresh = true;          // nothing played yet: start in the mode asked for

    Engine() {
        ola.seed(0x1234567u);
        beat.setSampleRate(sampleRate);
    }

    void setSampleRate(float sr) {
        sampleRate = sr;
        fadeStep = 1.f / std::max(1.f, 0.005f * sr);   // 5 ms
        beat.setSampleRate(sr);
    }

    // The clock's resync: every head back to the loop's start unless it is
    // within tol samples of it already.
    void resync(double tol, const Controls& c) {
        if (mode == MODE_BEAT) {
            beat.resync(tol, c.alpha[COMP_H]);
            return;
        }
        for (int k = 0; k < COMP_COUNT; ++k) {
            double st = tr.startOf(tr.dir[k]);
            if (std::fabs(tr.pos[k] - st) > tol) tr.pos[k] = st;
            tr.ended[k] = false;
        }
    }

    // BEAT has no latency to hide an engine that has just started: its
    // overlap-add is only complete a window in. So both engines run a window
    // silently first, on the source leading up to x, and their first
    // audible frame lands complete.
    void primeEngines(double x, const Controls& c) {
        pv.reset();
        ola.reset();
        pv.size = c.pvSize;
        ola.size = c.olaSize;
        float l, r;
        int npv = pv.size, nola = ola.size;
        for (int i = 0; i < npv; ++i)
            pv.process(mat->source(COMP_H), x - npv + pv.size / 2 + i, c.rho[COMP_H], &l, &r);
        for (int i = 0; i < nola; ++i)
            ola.process(mat->source(COMP_P), x - nola + ola.size / 2 + i, c.rho[COMP_P], false, &l, &r);
    }

    // FREE: did the H head pass an attack on its way from a to b?
    bool crossed(double a, double b, int d) const {
        if (!mat || !mat->onset || mat->nHits <= 0) return false;
        const long* o = mat->onset;
        const long n = mat->nHits;
        auto count = [&](double lo, double hi) {   // attacks in (lo, hi]
            if (hi <= lo) return 0L;
            long i0 = (long)(std::upper_bound(o, o + n, (long)std::floor(lo)) - o);
            long i1 = (long)(std::upper_bound(o, o + n, (long)std::floor(hi)) - o);
            return i1 - i0;
        };
        if (d >= 0) return b >= a ? count(a, b) > 0 : (count(a, tr.e) + count(tr.s - 1, b)) > 0;
        return b <= a ? count(b - 1, a - 1) > 0 : (count(tr.s - 1, a - 1) + count(b - 1, tr.e)) > 0;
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
        ola.reset();
        delay.clear();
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
        ola.size = c.olaSize;
        ola.jitter = c.olaJitter;

        // a change of mode dips the output for 5 ms, and the new mode takes
        // up where the old one was in the loop
        if (fresh) {
            mode = c.mode;
            fresh = false;
            if (mode == MODE_BEAT) primeEngines(tr.startOf(c.dir[COMP_H]), c);
        }
        if (c.mode != mode) {
            modeGain = std::max(0.f, modeGain - fadeStep);
            if (modeGain <= 0.f) {
                if (c.mode == MODE_BEAT) {
                    beat.primed = true;
                    beat.lastMat = nullptr;   // rebuilds, placed at the H head
                    beat.view.build(*mat, (long)tr.s, (long)tr.e);
                    beat.place(tr.frac(COMP_H), c.alpha[COMP_H]);
                    beat.lastMat = mat;
                    beat.lastS = (long)tr.s;
                    beat.lastE = (long)tr.e;
                    primeEngines(beat.source(beat.k, beat.u, c.alpha[COMP_H]), c);
                }
                else {
                    double x = beat.source(beat.k, beat.u, c.alpha[COMP_H]);
                    for (int k = 0; k < COMP_COUNT; ++k) tr.pos[k] = x;
                }
                delay.clear();
                mode = c.mode;
            }
        }
        else if (modeGain < 1.f) {
            modeGain = std::min(1.f, modeGain + fadeStep);
        }
        o.mode = mode;
        if (mode == MODE_BEAT) {
            processBeat(c, hi, o);
            return o;
        }
        // FREE: a trigger sends both heads to the start of the slot asked for
        if (c.slotMode && c.trig) {
            beat.view.build(*mat, (long)std::floor(tr.s), (long)std::floor(tr.e));
            long m = beat.view.count();
            long k = std::min(std::max(0L, c.slot), m - 1);
            double x = (double)beat.view.seg(k).begin;
            for (int j = 0; j < COMP_COUNT; ++j) {
                tr.pos[j] = x;
                tr.ended[j] = false;
            }
            o.hit = beat.view.seg(k).onset;
        }

        // H
        float l, r;
        pv.process(mat->source(COMP_H), tr.pos[COMP_H], c.rho[COMP_H], &l, &r);
        o.comp[COMP_H][0] = l;
        o.comp[COMP_H][1] = r;

        // P, delayed to meet H
        int d = std::max(0, pv.latency() - ola.latency());
        bool rev = tr.dir[COMP_P] < 0 && c.reverseGrains;
        ola.process(mat->source(COMP_P), tr.pos[COMP_P], c.rho[COMP_P], rev, &l, &r);
        delay.process(l, r, d);
        o.comp[COMP_P][0] = l;
        o.comp[COMP_P][1] = r;

        // the heads move after the frames are read, so a frame read now is
        // centred on where the head stood this sample: latency exactly N / 2
        double hBefore = tr.pos[COMP_H];
        tr.step(hi);
        o.hit = o.hit || (!hi.freeze[COMP_H] && crossed(hBefore, tr.pos[COMP_H], tr.dir[COMP_H]));

        // One-shot Silence: a head stopped at its end fades out (Hold keeps
        // sounding: the head is still, so its frames are a freeze)
        for (int k = 0; k < COMP_COUNT; ++k) {
            bool mute = c.loopMode == LOOP_ONESHOT && !c.oneShotHold && tr.ended[k];
            float target = mute ? 0.f : 1.f;
            if (endGain[k] < target) endGain[k] = std::min(target, endGain[k] + fadeStep);
            else if (endGain[k] > target) endGain[k] = std::max(target, endGain[k] - fadeStep);
            o.comp[k][0] *= endGain[k] * modeGain;
            o.comp[k][1] *= endGain[k] * modeGain;
            o.posFrac[k] = (float)tr.frac(k);
            o.eoc[k] = tr.eoc[k];
        }
        return o;
    }

    // BEAT: one cursor for both components; channel 1 of the poly controls
    // (direction, freeze, scrub) drives it. The heads follow it, for
    // whoever reads them.
    void processBeat(const Controls& c, const HeadInput& hi, Out& o) {
        BeatInput in;
        in.alpha = std::max(1e-3f, c.alpha[COMP_H]);
        in.dir = c.dir[COMP_H];
        in.freeze = c.freeze[COMP_H];
        in.scrub = c.scrub;
        in.scrubFrac = c.scrubFrac[COMP_H];
        in.reset = c.reset;
        in.loopMode = c.loopMode;
        in.oneShotHold = c.oneShotHold;
        in.stretch[COMP_H] = c.tails != TAILS_P;
        in.stretch[COMP_P] = c.tails != TAILS_H;
        in.s = (long)std::floor(tr.s);
        in.e = (long)std::floor(tr.e);
        in.ahead[COMP_H] = pv.latency();
        in.ahead[COMP_P] = ola.latency();
        in.due[COMP_H] = pv.due();
        in.due[COMP_P] = ola.due();
        in.slotMode = c.slotMode;
        in.trig = c.trig;
        in.gate = c.gate;
        in.slot = c.slot;
        in.trigMode = c.trigMode;
        BeatFrame f = beat.tick(*mat, in);
        if (f.jumped) {
            // a slot starts afresh: the engines are primed on the source
            // leading up to it, and fed it from now
            primeEngines(beat.source(beat.k, 0., in.alpha), c);
            f.feed[COMP_H] = beat.sourceAhead((double)pv.latency(), in);
            f.feed[COMP_P] = beat.sourceAhead((double)ola.latency(), in);
        }

        float eng[COMP_COUNT][2];
        pv.process(mat->source(COMP_H), f.feed[COMP_H], c.rho[COMP_H], &eng[COMP_H][0], &eng[COMP_H][1]);
        ola.process(mat->source(COMP_P), f.feed[COMP_P], c.rho[COMP_P], false, &eng[COMP_P][0], &eng[COMP_P][1]);
        for (int k = 0; k < COMP_COUNT; ++k) {
            for (int ch = 0; ch < 2; ++ch)
                o.comp[k][ch] = (f.copy[k][ch] + f.engine[k] * eng[k][ch]) * modeGain;
            o.posFrac[k] = (float)f.frac;
            o.eoc[k] = f.eoc;
            tr.pos[k] = beat.source(beat.k, beat.u, in.alpha);
            tr.dir[k] = f.dir;
        }
        o.hit = f.hit;
        (void)hi;
    }
};

} // namespace medulla
