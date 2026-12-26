// engine.hpp - medulla's playback. FREE: one head for both components, a
// phase vocoder for H, an overlap-add for P, and the delay that lines them
// up. BEAT (beat.hpp): hits copied on the scaled grid, the same two engines
// on the tails.
//
// The engine reads a Material, the two components the analysis made, and
// never owns or frees it: the module swaps materials between samples and
// hands the old one back to its worker. Everything here is preallocated;
// process() neither allocates nor locks.
//
// The region played is START + LEN: fractions of the buffer, or (snapped to
// slots) a first slot and a number of them, the slots being the segments of
// the whole buffer, cut at its attacks or on the grid. A region past the
// buffer's end is cut short there. In BEAT a free START lands on the nearest
// cut, so the region starts on a slot.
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
    float alpha = 1.f;          // stretch, > 1 slower
    int dir = 1;                // +1 forward, -1 back
    bool freeze = false;
    float rho = 1.f;            // pitch factor
    bool snapSlots = false;     // the region in slots, not fractions
    float startFrac = 0.f, lenFrac = 1.f;   // free: fractions of the buffer
    long startSlot = 0, lenSlots = 1;       // snapped: the first slot (from 0), how many
    bool scrub = false;
    float scrubFrac = 0.f;
    bool trig = false;          // TRIG's rising edge: the region from its start
    bool gate = false;          // TRIG held
    bool gateMode = false;      // one-shot: plays while TRIG is held
    int play = PLAY_LOOP;
    bool oneShotHold = false;
    bool reverseGrains = true;
    bool delayPos = true;       // FREE: POS out in step with the sound (else with the head)
    // stretch engine, applied at each one's next hop
    int pvSize = 4096;
    int pvPhase = PV_STANDARD;
    bool stereoLinked = true;
    int olaSize = 512;
    int olaJitter = JITTER_LOW;
    // BEAT
    int mode = MODE_FREE;
    int tails = TAILS_BOTH;
    int slotChange = SLOT_NOW;  // a new slot while playing: at once, or when it waits for
    bool clockRuns = false;     // SLOT_BEAT: pulses are coming (without them, the slice's end)
    bool beatNow = false;       // SLOT_BEAT: a beat of the clock falls on this sample
    bool picking = false;       // the slots are still being dragged over: wait
    bool retrigOverlap = false; // a new start lets what plays go on as a copy voice
    bool retrigSteal = true;    // every voice busy: steal the oldest (else ignore the trigger)
    bool overlapTail = false;   // a voice plays its slot's natural length (else to its end at this stretch)
};

struct Out {
    float comp[COMP_COUNT][2] = { { 0.f, 0.f }, { 0.f, 0.f } };
    float posFrac = 0.f;
    bool eoc = false;
    bool hit = false;       // a hit was played (BEAT) or passed by the head (FREE)
    bool changed = false;   // a slot that waited has just started
    bool playing = false;   // not waiting for a trigger, not run out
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

// FREE's HIT, EOC and POS, delayed to come out with the sound they mark:
// the PV trails the head by its latency.
struct EventDelay {
    static const int kSize = 8192;   // > the largest PV latency, 4096
    static const int kMask = kSize - 1;
    unsigned char flags[kSize];      // 1 hit, 2 eoc
    float pos[kSize];
    int w = 0;
    EventDelay() { clear(); }
    void clear() {
        std::memset(flags, 0, sizeof flags);
        std::memset(pos, 0, sizeof pos);
        w = 0;
    }
    void process(bool& hit, bool& eoc, float& p, int delay, bool delayP) {
        flags[w] = (hit ? 1 : 0) | (eoc ? 2 : 0);
        pos[w] = p;
        int rd = (w - delay) & kMask;
        hit = flags[rd] & 1;
        eoc = flags[rd] & 2;
        if (delayP) p = pos[rd];
        w = (w + 1) & kMask;
    }
};

struct Engine {
    Transport tr;
    BeatPlayer beat;
    PhaseVocoder pv;
    GrainOla ola;              // P
    DelayLine delay;           // P
    EventDelay events;         // FREE's HIT, EOC and POS
    const Material* mat = nullptr;
    float sampleRate = 48000.f;
    float endGain = 1.f;        // one-shot Silence fade
    float fadeStep = 1.f / 240.f;
    int mode = MODE_FREE;       // the mode sounding
    float modeGain = 1.f;       // dips to switch modes without a click
    bool fresh = true;          // nothing played yet: start in the mode asked for
    bool idle = false;          // FREE one-shot: waiting for a trigger
    float idleGain = 1.f;
    BeatView slots;             // the whole buffer's segments: the slots
    long slotFirst = -1;        // snapped: the region's first slot; -1 free
    long slotLen = 0;           // snapped: how many slots
    long waitFirst = -1, waitLen = 0;   // slots picked and waiting to come in; -1 none
    bool changeJump = false;    // they come in now, from their start
    bool changing = false;      // the choke into them is on
    long regS = 0, regE = 0;    // the region, exact (BEAT plays it as is)

    Engine() {
        ola.seed(0x1234567u);
        beat.setSampleRate(sampleRate);
    }

    void setSampleRate(float sr) {
        sampleRate = sr;
        fadeStep = 1.f / std::max(1.f, 0.005f * sr);   // 5 ms
        beat.setSampleRate(sr);
    }

    // The clock's resync: the head back to the region's start unless it is
    // within tol samples of it already.
    void resync(double tol, const Controls& c) {
        if (mode == MODE_BEAT) {
            beat.resync(tol, c.alpha);
            return;
        }
        double st = tr.startOf(tr.dir);
        if (std::fabs(tr.pos - st) > tol) tr.pos = st;
        tr.ended = false;
    }

    // How many slots the buffer has (at least one once there is a buffer).
    long slotCount() const { return mat ? slots.count() : 0; }

    // The slot holding sample x of the buffer.
    long slotAt(double x) const {
        long n = slotCount(), lo = 0, hi = n - 1;
        while (lo < hi) {   // the last slot whose begin <= x
            long mid = (lo + hi + 1) / 2;
            if ((double)slots.seg(mid).begin <= x) lo = mid;
            else hi = mid - 1;
        }
        return lo;
    }

    // Whether a new slot waits for its moment: in BEAT, while the region
    // plays. TRIG takes it at once, and so do a freeze and a scrub, which
    // keep no time.
    bool waits(const Controls& c) const {
        return c.slotChange != SLOT_NOW && mode == MODE_BEAT && c.mode == MODE_BEAT && slotFirst >= 0 &&
               beat.playing() && !c.trig && !c.freeze && !c.scrub;
    }

    // The region from START + LEN (see the top of the file).
    void region(const Controls& c) {
        long n = slotCount();
        double L = (double)tr.length;
        waitFirst = -1;
        changeJump = false;
        if (c.snapSlots && n > 0) {
            long i = std::min(n - 1, std::max(0L, c.startSlot));
            long m = std::min(n - i, std::max(1L, c.lenSlots));
            if (waits(c) && (i != slotFirst || m != slotLen)) {
                bool come = false;
                if (!c.picking && !beat.pending) {
                    if (c.slotChange == SLOT_BEAT && c.clockRuns) come = c.beatNow;
                    else come = beat.endsNow(c.slotChange == SLOT_REGION, c.alpha, c.play);
                }
                if (come) {
                    // more or fewer slots from the same first one: the
                    // cursor plays on, if its slice is still in
                    changeJump = c.slotChange == SLOT_REGION || i != slotFirst || beat.k >= m;
                    changing = changeJump;
                }
                else {
                    waitFirst = i;
                    waitLen = m;
                    i = slotFirst;
                    m = slotLen;
                }
            }
            slotFirst = i;
            slotLen = m;
            regS = slots.seg(i).begin;
            regE = slots.seg(i + m - 1).end;
            tr.setRegion((double)regS, (double)regE, minLoop());
            return;
        }
        slotFirst = -1;
        slotLen = 0;
        double a = std::min(1., std::max(0., (double)c.startFrac)) * L;
        double b = std::min(L, a + std::min(1., std::max(0., (double)c.lenFrac)) * L);
        if (c.mode == MODE_BEAT && n > 0) {
            // the nearest cut: this slot's start or the next one's
            long k = slotAt(a);
            double s0 = (double)slots.seg(k).begin, s1 = (double)slots.seg(k).end;
            a = (k + 1 < n && s1 - a < a - s0) ? s1 : s0;
            if (b <= a) b = (double)slots.seg(slotAt(a)).end;
        }
        tr.setRegion(a, b, minLoop());
        regS = (long)std::floor(tr.s);
        regE = (long)std::floor(tr.e);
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
            pv.process(mat->source(COMP_H), x - npv + pv.size / 2 + i, c.rho, &l, &r);
        for (int i = 0; i < nola; ++i)
            ola.process(mat->source(COMP_P), x - nola + ola.size / 2 + i, c.rho, false, &l, &r);
    }

    // FREE: did the head pass an attack on its way from a to b?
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
        slotFirst = -1;   // the slots are new: nothing waits
        if (m) slots.build(*m, 0, m->length);
        tr.setLength(m ? m->length : 0, 0., 1., minLoop());
        if (m) region(c);
    }

    void clear() {
        pv.reset();
        ola.reset();
        delay.clear();
    }

    Out process(const Controls& c) {
        Out o;
        if (!mat || mat->length <= 0) return o;

        // a new first slot while playing starts the region from it; a free
        // START moving, or LEN, keeps the head where it is
        long slotBefore = slotFirst;
        region(c);
        bool jump = (slotFirst != slotBefore && slotFirst >= 0) || changeJump;
        HeadInput hi;
        hi.rate = c.dir / (double)std::max(1e-3f, c.alpha);
        hi.freeze = c.freeze;
        hi.scrubFrac = c.scrubFrac;
        hi.scrub = c.scrub;
        hi.play = c.play;

        pv.size = c.pvSize;
        pv.phaseMode = c.pvPhase;
        pv.linked = c.stereoLinked;
        ola.size = c.olaSize;
        ola.jitter = c.olaJitter;

        // a change of mode dips the output for 5 ms, and the new mode takes
        // up where the old one was in the region
        if (fresh) {
            mode = c.mode;
            fresh = false;
            // a one-shot waits for its trigger
            idle = c.play == PLAY_ONESHOT;
            idleGain = idle ? 0.f : 1.f;
            if (mode == MODE_BEAT) primeEngines(tr.startOf(c.dir), c);
        }
        if (c.mode != mode) {
            modeGain = std::max(0.f, modeGain - fadeStep);
            if (modeGain <= 0.f) {
                if (c.mode == MODE_BEAT) {
                    beat.primed = true;
                    beat.build(*mat, regS, regE);
                    beat.place(tr.frac(), c.alpha);
                    beat.idle = idle;
                    beat.ended = tr.ended;
                    beat.endGain = idle ? 0.f : 1.f;
                    primeEngines(beat.source(beat.k, beat.u, c.alpha), c);
                }
                else {
                    beat.clearVoices();
                    idle = beat.idle;
                    idleGain = idle ? 0.f : 1.f;
                    tr.pos = beat.source(beat.k, beat.u, c.alpha);
                    tr.ended = beat.ended;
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
            processBeat(c, jump, o);
            return o;
        }

        // FREE: a trigger, or a new slot while playing, sends the head to
        // the region's start; a one-shot following the gate stops when it
        // is let go
        if (c.play != PLAY_ONESHOT) idle = false;
        bool playingNow = !idle && !tr.ended;
        if (c.trig || (jump && playingNow)) {
            hi.reset = true;
            idle = false;
            o.hit = mat->onset && mat->nHits > 0 &&
                    std::binary_search(mat->onset, mat->onset + mat->nHits, regS);
        }
        if (c.play == PLAY_ONESHOT && c.gateMode && !c.gate && !c.trig) idle = true;
        if (idle) hi.freeze = true;

        // H
        float l, r;
        pv.process(mat->source(COMP_H), tr.pos, c.rho, &l, &r);
        o.comp[COMP_H][0] = l;
        o.comp[COMP_H][1] = r;

        // P, delayed to meet H
        int d = std::max(0, pv.latency() - ola.latency());
        bool rev = tr.dir < 0 && c.reverseGrains;
        ola.process(mat->source(COMP_P), tr.pos, c.rho, rev, &l, &r);
        delay.process(l, r, d);
        o.comp[COMP_P][0] = l;
        o.comp[COMP_P][1] = r;

        // the head moves after the frames are read, so a frame read now is
        // centred on where the head stood this sample: latency exactly N / 2
        double before = tr.pos;
        tr.step(hi);
        o.hit = o.hit || (!hi.freeze && !hi.reset && crossed(before, tr.pos, tr.dir));

        // waiting for a trigger is silent; a one-shot that ran out is silent
        // (Silence) or still sounds where it stopped (Hold: its frames are a
        // freeze)
        float ig = idle ? 0.f : 1.f;
        if (idleGain < ig) idleGain = std::min(ig, idleGain + fadeStep);
        else if (idleGain > ig) idleGain = std::max(ig, idleGain - fadeStep);
        bool mute = c.play == PLAY_ONESHOT && !c.oneShotHold && tr.ended;
        float target = mute ? 0.f : 1.f;
        if (endGain < target) endGain = std::min(target, endGain + fadeStep);
        else if (endGain > target) endGain = std::max(target, endGain - fadeStep);
        for (int k = 0; k < COMP_COUNT; ++k)
            for (int ch = 0; ch < 2; ++ch) o.comp[k][ch] *= endGain * idleGain * modeGain;
        o.posFrac = (float)tr.frac();
        o.eoc = tr.eoc;
        events.process(o.hit, o.eoc, o.posFrac, pv.latency(), c.delayPos);
        o.playing = !idle && !tr.ended;
        return o;
    }

    // BEAT: one cursor for both components. The head follows it, for whoever
    // reads it.
    void processBeat(const Controls& c, bool jump, Out& o) {
        BeatInput in;
        in.alpha = std::max(1e-3f, c.alpha);
        in.dir = c.dir;
        in.freeze = c.freeze;
        in.scrub = c.scrub;
        in.scrubFrac = c.scrubFrac;
        in.play = c.play;
        in.oneShotHold = c.oneShotHold;
        in.stretch[COMP_H] = c.tails != TAILS_P;
        in.stretch[COMP_P] = c.tails != TAILS_H;
        in.s = regS;
        in.e = regE;
        in.ahead[COMP_H] = pv.latency();
        in.ahead[COMP_P] = ola.latency();
        in.due[COMP_H] = pv.due();
        in.due[COMP_P] = ola.due();
        in.trig = c.trig;
        in.jump = jump;
        in.gateMode = c.gateMode;
        in.gate = c.gate;
        in.overlap = c.retrigOverlap;
        in.steal = c.retrigSteal;
        in.tailEnd = c.overlapTail;
        BeatFrame f = beat.tick(*mat, in);
        if (f.jumped) {
            o.changed = changing;
            changing = false;
            // the region starts afresh: the engines are primed on the source
            // leading up to it, and fed it from now
            primeEngines(beat.source(beat.k, 0., in.alpha), c);
            f.feed[COMP_H] = beat.sourceAhead((double)pv.latency(), in);
            f.feed[COMP_P] = beat.sourceAhead((double)ola.latency(), in);
        }
        idle = beat.idle;

        float eng[COMP_COUNT][2];
        pv.process(mat->source(COMP_H), f.feed[COMP_H], c.rho, &eng[COMP_H][0], &eng[COMP_H][1]);
        ola.process(mat->source(COMP_P), f.feed[COMP_P], c.rho, false, &eng[COMP_P][0], &eng[COMP_P][1]);
        for (int k = 0; k < COMP_COUNT; ++k)
            for (int ch = 0; ch < 2; ++ch)
                o.comp[k][ch] = (f.copy[k][ch] + f.engine[k] * eng[k][ch]) * modeGain;
        o.posFrac = (float)f.frac;
        o.eoc = f.eoc;
        tr.pos = beat.source(beat.k, beat.u, in.alpha);
        tr.dir = f.dir;
        tr.ended = beat.ended;
        o.hit = f.hit;
        o.playing = f.playing;
        // BEAT has no latency: the events go out now, and the delay is kept
        // fed with nothing, so none comes out twice on a switch back to FREE
        bool none = false, none2 = false;
        float p = o.posFrac;
        events.process(none, none2, p, pv.latency(), false);
    }
};

} // namespace medulla
