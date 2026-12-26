// beat.hpp - medulla's BEAT playback: hits copied on the scaled grid, tails
// stretched or left natural. doc/design/medulla.md section 8 is the
// specification; test/medulla_probe `beat` measures it.
//
// The loop is cut at every attack it holds. A segment runs from one attack
// to the next; it opens with its hit (copied sample for sample) and goes on
// with its tail. At stretch alpha a segment of L source samples lasts
// L * alpha output samples, so every attack lands on the loop's grid scaled
// by alpha, and the tail takes up the difference: its source is laid out
// over what is left with the local factor (L * alpha - hit) / (L - hit).
//
// Playback is a cursor (segment k, output sample u within it). The player
// does not synthesise: each sample it says, per component, how much of a
// straight copy of the source to play and from where, how much of the
// stretch engine (the phase vocoder for H, the overlap-add for P), and where
// to feed each engine. Because the map is known ahead, the engines are fed
// the position the map will reach half a window later, which is exactly
// their latency: copies and engines meet on the same sample and nothing is
// delayed.
//
// Seams: a hit fades into its tail over 3 ms after the hit ends; the last
// 2 ms of every segment fade into a copy of what leads up to the next
// segment's start, so the next hit starts from its own pre-roll. A natural
// tail is a 1x copy that fades out over the 2 ms before the source reaches
// the next attack. Since H + P is the input, a copy of both is the input itself.

#pragma once

#include "material.hpp"

#include <algorithm>
#include <cmath>

namespace medulla {

enum PlayMode { MODE_FREE = 0, MODE_BEAT };
// When a new slot, picked while another plays, comes in
enum SlotChange { SLOT_NOW = 0, SLOT_SLICE, SLOT_REGION, SLOT_BEAT };
enum Tails { TAILS_P = 0, TAILS_BOTH, TAILS_H };   // which components' tails stretch
const float kBeatChokeMs = 2.f;    // a retrigger crossfades what plays into the new start

const float kBeatLeadMs = 2.f;     // into the next segment
const float kBeatHitFadeMs = 3.f;  // a hit into its tail
const float kBeatFreezeMs = 5.f;   // into and out of a freeze
const int kBeatVoices = 3;         // with Retrigger on Overlap: copies besides the cursor, 4 voices in all

// Catmull-Rom read of component c, channel ch, at a fractional position;
// zero outside the buffer. Exact on whole samples.
inline float beatRead(const Material& m, int c, int ch, double x) {
    const float* d = m.comp[c][ch < m.channels ? ch : 0];
    if (!d) return 0.f;
    long i = (long)std::floor(x);
    float t = (float)(x - i);
    auto at = [&](long n) { return (n >= 0 && n < m.length) ? d[n] : 0.f; };
    if (t == 0.f) return at(i);
    float y0 = at(i - 1), y1 = at(i), y2 = at(i + 1), y3 = at(i + 2);
    float a = -0.5f * y0 + 1.5f * y1 - 1.5f * y2 + 0.5f * y3;
    float b = y0 - 2.5f * y1 + 2.f * y2 - 0.5f * y3;
    float cc = -0.5f * y0 + 0.5f * y2;
    return ((a * t + b) * t + cc) * t + y1;
}

// The loop's segments over the hits: a view, nothing stored per segment.
// A segment is cut from the source at [begin, end) and plays over
// [tBegin, tEnd) of the timeline (both in source samples, before the
// stretch): the same span, unless QUANT moved the attacks.
struct BeatView {
    const long* on = nullptr;
    const long* len = nullptr;
    const double* tg = nullptr;
    long s = 0, e = 0;
    long j0 = 0, j1 = 0;     // the hits with s <= onset < e
    bool lead = true;        // a first segment from s to the first attack, with no hit

    struct Seg {
        long begin = 0, end = 0, hit = 0;
        double tBegin = 0., tEnd = 0.;
        bool onset = false;
    };

    double targetOf(long j) const {
        double t = tg ? tg[j] : (double)on[j];
        return std::min((double)e, std::max((double)s, t));
    }

    void build(const Material& m, long s_, long e_) {
        on = m.onset;
        len = m.hitLen;
        tg = m.target;
        s = s_;
        e = e_;
        if (!on || m.nHits <= 0) {
            j0 = j1 = 0;
            lead = true;
            return;
        }
        j0 = (long)(std::lower_bound(on, on + m.nHits, s) - on);
        j1 = (long)(std::lower_bound(on, on + m.nHits, e) - on);
        lead = j0 == j1 || on[j0] > s;
    }
    long count() const { return (j1 - j0) + (lead ? 1 : 0); }

    Seg seg(long k) const {
        Seg g;
        if (lead && k == 0) {
            g.begin = s;
            g.end = j0 < j1 ? on[j0] : e;
            g.tBegin = (double)s;
            g.tEnd = j0 < j1 ? targetOf(j0) : (double)e;
            return g;
        }
        long j = j0 + k - (lead ? 1 : 0);
        g.begin = on[j];
        g.end = j + 1 < j1 ? on[j + 1] : e;
        g.tBegin = targetOf(j);
        g.tEnd = j + 1 < j1 ? targetOf(j + 1) : (double)e;
        g.hit = std::min(len[j], g.end - g.begin);
        g.onset = true;
        return g;
    }

    // the segment holding timeline position x of the loop
    long locate(double x) const {
        long m = count();
        long lo = 0, hi = m - 1;
        while (lo < hi) {   // the last segment whose tBegin <= x
            long mid = (lo + hi + 1) / 2;
            if (seg(mid).tBegin <= x) lo = mid;
            else hi = mid - 1;
        }
        return lo;
    }
};

struct BeatInput {
    double alpha = 1.;
    int dir = 1;
    bool freeze = false;
    bool scrub = false;
    double scrubFrac = 0.;
    int play = PLAY_LOOP;
    bool oneShotHold = false;
    bool stretch[COMP_COUNT] = { true, true };
    long s = 0, e = 0;                // the region (the loop or a slot), samples
    long ahead[COMP_COUNT] = { 0, 0 };   // each engine's latency
    bool due[COMP_COUNT] = { true, true };  // the engine reads its feed this sample
    bool trig = false;          // start the region again (TRIG's rising edge)
    bool jump = false;          // the slot changed: start it, if playing
    bool gateMode = false;      // one-shot: plays while TRIG is held
    bool gate = false;          // TRIG is held
    // Retrigger: Choke (a new start cuts what plays) or Overlap (what plays
    // goes on as a copy voice); with every voice busy, steal the oldest or
    // ignore the trigger; a voice ends where its slot would at this stretch,
    // or (tailEnd) plays its slot's whole natural length
    bool overlap = false;
    bool steal = true;
    bool tailEnd = false;
};

// A copy voice: what was playing when a new start came, with Retrigger on
// Overlap, played on as recorded (no stretch, no pitch) to its end.
struct CopyVoice {
    bool on = false;
    bool dying = false;         // stolen: fading out
    double x = 0.;              // source position
    double end = 0.;            // where it stops
    long age = 0;               // samples since it began
    float in = 0.f, gain = 1.f; // the fade in (with the choke), the fade out when stolen
    long left = -1;             // stolen: samples of its fade left
};

struct BeatFrame {
    float copy[COMP_COUNT][2] = { { 0.f, 0.f }, { 0.f, 0.f } };
    float engine[COMP_COUNT] = { 0.f, 0.f };   // weight of each stretch engine
    double feed[COMP_COUNT] = { 0., 0. };      // where to feed it
    bool hit = false;       // a segment with an attack begins
    bool eoc = false;       // the region came round, turned, or ended
    bool jumped = false;    // the cursor jumped to the start: the engines start afresh
    bool playing = false;   // neither waiting for a trigger nor ended
    double frac = 0.;       // where the cursor is in the loop's output, 0..1
    int dir = 1;
};

struct BeatPlayer {
    BeatView view;
    long k = 0;
    double u = 0.;
    int dir = 1;
    int bounce = 1;             // ping-pong: -1 on the way back
    bool ended = false;         // one-shot: ran out
    bool primed = false;
    long lastS = -1, lastE = -1;
    const Material* lastMat = nullptr;
    float freezeMix = 0.f, endGain = 1.f;
    bool idle = false;          // one-shot: waiting for a trigger (or TRIG let go)
    bool pending = false;       // a start, once the choke has faded
    float choke = 1.f;
    long chokeLen = 96, chokeLeft = -1;   // samples of the choke, and those left
    long chokeTo = 0;           // where the new start is, read up to during the choke
    CopyVoice voices[kBeatVoices + 1];   // one more, for a voice fading out as it is stolen
    float sr = 48000.f;
    long lead = 96, hitFade = 144;
    float rampStep = 1.f / 240.f;

    void setSampleRate(float rate) {
        sr = rate;
        lead = std::max(1L, (long)std::lround(kBeatLeadMs * 0.001f * rate));
        hitFade = std::max(1L, (long)std::lround(kBeatHitFadeMs * 0.001f * rate));
        rampStep = 1.f / std::max(1.f, kBeatFreezeMs * 0.001f * rate);
        chokeLen = std::max(1L, (long)std::lround(kBeatChokeMs * 0.001f * rate));
    }

    double outLen(long kk, double alpha) const {
        BeatView::Seg g = view.seg(kk);
        return std::max(0., (g.tEnd - g.tBegin) * alpha);
    }

    // source position at output sample uu of segment kk
    double source(long kk, double uu, double alpha) const {
        BeatView::Seg g = view.seg(kk);
        double L = (double)(g.end - g.begin);
        double out = std::max(0., (g.tEnd - g.tBegin) * alpha);
        double h = g.onset ? std::min((double)g.hit, out) : 0.;
        double x;
        if (uu < h) x = g.begin + uu;
        else if (L - h <= 0. || out - h <= 0.) x = g.begin + h;
        else x = g.begin + h + (uu - h) * (L - h) / (out - h);
        return std::min(x, (double)g.end);
    }

    long next(long kk, int d) const {
        long m = view.count();
        if (m <= 0) return 0;
        long n = kk + d;
        if (n >= m) n = 0;
        if (n < 0) n = m - 1;
        return n;
    }
    long first(int d) const { return d >= 0 ? 0 : std::max(0L, view.count() - 1); }
    bool atLast(long kk, int d) const { return d >= 0 ? kk == view.count() - 1 : kk == 0; }

    // The segment after kk going way d, and the way after it: a ping-pong
    // turns round at the last one. false where a one-shot ends.
    bool follow(long kk, int d, int play, long& nk, int& nd) const {
        nd = d;
        if (atLast(kk, d)) {
            if (play == PLAY_ONESHOT) return false;
            if (play == PLAY_PINGPONG) nd = -d;
        }
        nk = next(kk, nd);
        return true;
    }

    // the source position `a` output samples ahead of the cursor
    double sourceAhead(double a, const BeatInput& in) const {
        long kk = k;
        int dd = dir;
        double uu = u + a;
        long m = view.count();
        for (long guard = 0; guard <= 2 * m + 1; ++guard) {
            double o = outLen(kk, in.alpha);
            if (uu < o) return source(kk, uu, in.alpha);
            long nk;
            int nd;
            if (!follow(kk, dd, in.play, nk, nd)) return source(kk, o, in.alpha);
            uu -= o;
            kk = nk;
            dd = nd;
        }
        return source(kk, 0., in.alpha);
    }

    double frac(double alpha) const {
        double total = (view.e - view.s) * alpha;
        if (total <= 0.) return 0.;
        BeatView::Seg g = view.seg(k);
        return std::min(1., std::max(0., ((g.tBegin - view.s) * alpha + u) / total));
    }

    // put the cursor at a fraction of the region
    void place(double f, double alpha) {
        f = std::min(1., std::max(0., f));
        double x = view.s + f * (view.e - view.s);
        k = view.locate(x);
        BeatView::Seg g = view.seg(k);
        u = std::max(0., (x - g.tBegin) * alpha);
    }

    void restart(int d) {
        k = first(d);
        u = 0.;
        ended = false;
    }

    void build(const Material& m, long s, long e) {
        view.build(m, s, e);
        lastS = s;
        lastE = e;
        lastMat = &m;
    }

    // Back to the region's start, unless the cursor is already within tol
    // output samples of it (the clock's resync).
    void resync(double tol, double alpha) {
        if (pending) return;   // a new start is on its way
        long s0 = first(dir);
        if (k == s0 && u < tol) return;
        if (atLast(k, dir) && outLen(k, alpha) - u < tol) return;
        restart(dir);
    }

    bool playing() const { return !idle && !ended; }

    // A choke started now would end where the segment (or, `region`, the
    // region) does, so what comes in lands where the next segment would.
    // Never where a one-shot ends: nothing follows it.
    bool endsNow(bool region, double alpha, int play) const {
        bool last = atLast(k, dir);
        if (last ? play == PLAY_ONESHOT : region) return false;
        return std::ceil(outLen(k, alpha) - u) <= (double)chokeLen;
    }

    int liveVoices() const {
        int n = 0;
        for (const CopyVoice& v : voices) n += v.on && !v.dying;
        return n;
    }
    void clearVoices() {
        for (CopyVoice& v : voices) v.on = false;
    }
    void releaseVoices() {
        for (CopyVoice& v : voices) if (v.on) v.dying = true;
    }

    // What sounds now goes on as a copy voice from x, to end. With every
    // voice busy the oldest is stolen: it fades out in a slot of its own.
    void spawn(double x, double end) {
        if (liveVoices() >= kBeatVoices) {
            CopyVoice* old = nullptr;
            for (CopyVoice& v : voices)
                if (v.on && !v.dying && (!old || v.age > old->age)) old = &v;
            if (old) old->dying = true;
        }
        CopyVoice* slot = nullptr;
        for (CopyVoice& v : voices) if (!v.on) { slot = &v; break; }
        if (!slot)   // all busy, some dying: the quietest of those
            for (CopyVoice& v : voices)
                if (v.dying && (!slot || v.gain < slot->gain)) slot = &v;
        if (!slot) return;
        *slot = CopyVoice();
        slot->on = true;
        slot->x = x;
        slot->end = end;
    }

    // The voices, added into f.copy; `in` is how far the choke has gone
    // (they fade in as what they continue fades out).
    void playVoices(const Material& m, BeatFrame& f, float inGain) {
        for (CopyVoice& v : voices) {
            if (!v.on) continue;
            if (chokeLeft >= 0 && v.age < chokeLen) v.in = inGain;
            else v.in = 1.f;
            if (v.dying) {
                if (v.left < 0) v.left = lead;
                v.left = std::max(0L, v.left - 1);
                v.gain = smooth((double)v.left / (double)lead);
            }
            float g = v.in * v.gain * smooth((v.end - v.x) / (double)lead);
            for (int c = 0; c < COMP_COUNT; ++c)
                for (int ch = 0; ch < 2; ++ch) f.copy[c][ch] += g * beatRead(m, c, ch, v.x);
            v.x += 1.;
            v.age++;
            if (v.x >= v.end || (v.dying && v.gain <= 0.f)) v.on = false;
        }
    }

    // a fade over [0, 1], a raised cosine: a straight ramp leaves a kink at
    // either end, which on a held tone is a click
    static float smooth(double x) {
        x = std::min(1., std::max(0., x));
        return (float)(0.5 - 0.5 * std::cos(M_PI * x));
    }

    BeatFrame tick(const Material& m, const BeatInput& in) {
        BeatFrame f;
        if (m.length <= 0 || in.e <= in.s) return f;
        int d = in.dir >= 0 ? 1 : -1;
        if (!primed) {
            // the first sample: a one-shot waits for its trigger
            build(m, in.s, in.e);
            dir = d;
            bounce = 1;
            restart(dir);
            primed = true;
            if (in.play == PLAY_ONESHOT) {
                idle = true;
                endGain = 0.f;
            }
        }
        else if (&m != lastMat) {
            // a new analysis: the cursor keeps its place
            double keep = frac(in.alpha);
            build(m, in.s, in.e);
            place(keep, in.alpha);
        }
        else if ((in.s != lastS || in.e != lastE) && !pending) {
            if (in.jump && playing()) {
                pending = true;   // a new slot starts from its start
            }
            else {
                // the loop's ends moving: the cursor keeps its place, in its
                // segment while the start is the same and the segment is in
                double keep = frac(in.alpha);
                bool sameStart = in.s == lastS;
                build(m, in.s, in.e);
                if (!sameStart || k >= view.count()) place(keep, in.alpha);
            }
        }
        if (view.count() <= 0) return f;

        long kBefore = k;
        if (in.scrub) {
            place(in.scrubFrac, in.alpha);
            if (k != kBefore && view.seg(k).onset) f.hit = true;
        }
        if (in.play != PLAY_PINGPONG) bounce = 1;
        if (in.play != PLAY_ONESHOT) idle = ended = false;
        if (!in.scrub && !ended) dir = d * bounce;

        // TRIG: back to the start, crossfading over 2 ms if something sounds;
        // a one-shot set to follow the gate stops when TRIG is let go
        // with Overlap and every voice busy, Ignore drops the trigger
        bool full = in.overlap && !in.steal && liveVoices() >= kBeatVoices && playing() && endGain > 0.f;
        if (in.trig && !full) pending = true;
        if (pending && !in.scrub) {
            // nothing to fade where the cursor has not left the start
            bool atStart = k == first(d) && u == 0.;
            bool sounding = playing() && endGain > 0.f && !atStart;
            if (sounding && chokeLeft != 0) {
                if (chokeLeft < 0) {
                    chokeLeft = chokeLen;
                    // the new start: the first segment of the region as it is now
                    BeatView nv;
                    nv.build(m, in.s, in.e);
                    chokeTo = nv.count() > 0 ? nv.seg(d >= 0 ? 0 : nv.count() - 1).begin : in.s;
                    // Overlap: what plays goes on as a copy, to its slot's end
                    // at this stretch, or its natural end
                    if (in.overlap) {
                        BeatView::Seg g = view.seg(k);
                        double x = source(k, u, in.alpha);
                        double end = (double)g.end;
                        if (!in.tailEnd) end = std::min(end, x + std::max(0., outLen(k, in.alpha) - u));
                        if (end > x) spawn(x, end);
                    }
                }
                chokeLeft--;
                choke = smooth((double)chokeLeft / (double)chokeLen);
            }
            else {
                build(m, in.s, in.e);
                bounce = 1;
                dir = d;
                restart(dir);
                pending = false;
                idle = false;
                choke = 1.f;
                chokeLeft = -1;
                endGain = 1.f;
                f.jumped = true;
                f.hit = view.seg(k).onset;
            }
        }
        if (in.play == PLAY_ONESHOT && in.gateMode && !in.gate && !pending && !idle) {
            idle = true;
            releaseVoices();
        }

        // what sounds at (k, u)
        const double alpha = in.alpha;
        BeatView::Seg g = view.seg(k);
        double L = (double)(g.end - g.begin);
        double out = outLen(k, alpha);
        double hitEnd = g.onset ? std::min((double)g.hit, out) : 0.;
        // copy weight: whole through the hit, fading over hitFade after it
        float w = (float)std::min(1., std::max(0., 1. - (u - hitEnd) / hitFade));
        // the last `lead` samples hand over to a copy of what leads up to the
        // next segment's start (none past a one-shot's end)
        long nk = k;
        int nd = dir;
        bool hasNext = follow(k, dir, in.play, nk, nd);
        BeatView::Seg gn = view.seg(nk);
        // a one-shot that ends in silence fades over its last `lead` samples
        bool stops = !hasNext && !in.oneShotHold;
        float gEnd = (hasNext || stops) ? smooth((out - u) / lead) : 1.f;
        // a natural tail fades out as the source reaches the next attack; it
        // takes the lower of that and the segment's own end, so at 1x the
        // two are one fade and the hand-over to the next copy is exact
        float gNat = std::min(gEnd, smooth((L - u) / lead));

        for (int c = 0; c < COMP_COUNT; ++c) {
            bool st = in.stretch[c];
            for (int ch = 0; ch < 2; ++ch) {
                float cur = beatRead(m, c, ch, g.begin + u);
                float own = st ? w * cur * gEnd : gNat * cur;
                float nxt = (hasNext && gEnd < 1.f) ? beatRead(m, c, ch, gn.begin - (out - u)) : 0.f;
                f.copy[c][ch] = own + nxt * (1.f - gEnd);
            }
            f.engine[c] = st ? (1.f - w) * gEnd : 0.f;
        }

        // freeze, and a one-shot that ran out: held, through the engines
        bool hold = in.freeze || (ended && in.oneShotHold);
        float target = hold ? 1.f : 0.f;
        if (freezeMix < target) freezeMix = std::min(target, freezeMix + rampStep);
        else if (freezeMix > target) freezeMix = std::max(target, freezeMix - rampStep);
        float mute = ((ended && !in.oneShotHold) || idle) ? 0.f : 1.f;
        if (endGain < mute) endGain = std::min(mute, endGain + rampStep);
        else if (endGain > mute) endGain = std::max(mute, endGain - rampStep);
        double here = source(k, u, alpha);
        for (int c = 0; c < COMP_COUNT; ++c) {
            for (int ch = 0; ch < 2; ++ch) f.copy[c][ch] *= (1.f - freezeMix) * endGain * choke;
            f.engine[c] = (f.engine[c] * (1.f - freezeMix) + freezeMix) * endGain * choke;
            // the choke hands over to what leads up to the new start, as a
            // segment hands over to the next: the start lands on its own
            // lead-in, not on silence
            if (chokeLeft >= 0) {
                float x = (1.f - choke) * (1.f - freezeMix);
                for (int ch = 0; ch < 2; ++ch)
                    f.copy[c][ch] += x * beatRead(m, c, ch, (double)(chokeTo - chokeLeft - 1));
            }
            bool still = hold || in.scrub || freezeMix > 0.f;
            if (in.due[c]) f.feed[c] = still ? here : sourceAhead((double)in.ahead[c], in);
        }
        playVoices(m, f, 1.f - choke);
        f.frac = frac(alpha);
        f.dir = dir;

        // move on
        if (!in.freeze && !in.scrub && !ended && !idle) {
            u += 1.;
            long m_ = view.count();
            for (long guard = 0; guard <= m_ + 1; ++guard) {
                double o = outLen(k, alpha);
                if (u < o) break;
                if (atLast(k, dir)) f.eoc = true;
                long nk2;
                int nd2;
                if (!follow(k, dir, in.play, nk2, nd2)) {
                    ended = true;
                    if (!in.oneShotHold) endGain = 0.f;   // it has faded already
                    u = o;
                    break;
                }
                u -= o;
                k = nk2;
                dir = nd2;
                if (in.play == PLAY_PINGPONG) bounce = dir * d;
                if (view.seg(k).onset && !pending) f.hit = true;   // (a pending start brings its own)
            }
        }
        f.playing = playing();
        return f;
    }
};

// The CLOCK input: the period from the mean of the last four intervals, and
// a count of pulses since RESET. The tempo holds for as long as the cable is
// in, however slow the clock, and when it stops. An interval over twice the
// mean is a stop or a much slower clock, and only the next one tells which:
// it is left out, and the mean starts again from the next.
struct ClockFollower {
    double iv[4] = { 0., 0., 0., 0. };
    int n = 0, idx = 0;
    double since = -1.;      // since the last pulse; negative before the first
    bool restart = false;    // the next interval starts the mean again
    long pulses = 0;

    // true on a pulse
    bool tick(bool edge, double dt) {
        if (since >= 0.) since += dt;
        if (!edge) return false;
        if (since > 1e-4) {
            if (n > 0 && !restart && since > 2. * period()) {
                restart = true;
            }
            else {
                if (restart || (n > 0 && since < 0.5 * period())) n = idx = 0;
                restart = false;
                iv[idx] = since;
                idx = (idx + 1) & 3;
                n = std::min(n + 1, 4);
            }
        }
        since = 0.;
        pulses++;
        return true;
    }
    bool active() const { return n > 0; }
    // the cable is out: the tempo goes, the count stays
    void unplug() {
        n = idx = 0;
        since = -1.;
        restart = false;
    }
    double period() const {
        if (n == 0) return 0.;
        double s = 0.;
        for (int i = 0; i < n; ++i) s += iv[i];
        return s / n;
    }
    void resetCount() { pulses = 0; }
    // the region has just started: the nearest pulse is its beat 1
    void anchor() { pulses = since >= 0. && since < 0.5 * period() ? 1 : 0; }
    // pulses are coming, not a clock that has stopped
    bool running() const { return active() && since <= 2. * period(); }
};

// The stretch a clock asks for: the loop's beats at the clock's tempo, times
// a power of two. beatSec is one beat (the period times the pulses per beat).
inline double clockAlpha(int loopBeats, double beatSec, double loopSec, double mult) {
    if (loopSec <= 0. || beatSec <= 0.) return 1.;
    return std::max(1, loopBeats) * beatSec / loopSec * mult;
}

// The beats in a loop of loopSec at the buffer's tempo (at least one).
inline int loopBeatsAt(double bpm, double loopSec) {
    if (bpm <= 0.) return 4;
    return std::max(1, (int)std::lround(loopSec * bpm / 60.));
}

} // namespace medulla
