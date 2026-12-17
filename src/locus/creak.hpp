// locus - Creak, after Farnell chapter 32 (creaking): a port of his
// Pure Data patch doorcreaker.pd and its dfbef.pd delay element, from the
// book's code archive.
//
// Each creaking place is the patch's door, voice for voice:
//   force      the patch's one slider, the force on the door, here moved by
//              a gesture (a door swung, a board trodden on, a timber worked
//              by the swell); `line` over 100 ms gives the mover its mass
//   stickslip  a metronome runs while the lagged force is over 0.3; its
//              period is 3 ms + 60 ms (1 - force) plus a random part up to
//              6 ms (1 - force), drawn at every tick for the next one. At
//              each tick the time since the last one, capped at 100 ms and
//              normalised, is square-rooted: n. A vline~ jumps to
//              sqrt(n + 0.1), falls to 0 in n milliseconds, and is squared
//   wood       the formant bank: bp~ at 62.5, 125, 250, 395, 560, 790 Hz,
//              Q 1, 1, 2, 2, 3, 3, plus 0.2 of the pulse straight through
//   panel      the square panel: eight dfbef delays in parallel (4.52, 5.06,
//              6.27, 8, 5.48, 7.14, 10.12, 16 ms, each fed back by 0.05),
//              summed into hip~ 125, and * 0.2 out
// The book: "for different sized doors, small floorboards, or different
// materials you should recalculate the resonator and formant
// characteristics", which is what the variants and SIZE, MATERIAL and
// DAMPING do; at their centres the Door is the patch's own numbers. The
// book also says metal grinding and other scraping needs "some adjustment
// of the impulsive/noise excitation", so Rope and Steel beam add noise to
// each slip, and that rope-like sounds need "more than one stick-slip
// source", so the Rope runs several places together.
// Added, not in the patch: the gestures that move the force; several
// places spread across the field; and for Ice only, the descending whistle
// a big slip sends across a sheet (high frequencies travel faster in a
// bending plate), since without it ice is just a low door.
#pragma once

#include "engine.hpp"
#include "gens.hpp"

namespace locus {

struct Creak : Engine {
    const char* name() const override { return "Creak"; }
    const char* family() const override { return "Structures"; }
    const char* amountLabel() const override { return "activity"; }
    const char* paramLabel(int i) const override {
        static const char* l[4] = {"tension", "size", "material", "damping"};
        return l[i];
    }
    int variantCount() const override { return 6; }
    const char* variantName(int v) const override {
        static const char* n[6] = {"Floor", "Door", "Hull", "Rope", "Steel beam", "Ice"};
        return n[v];
    }
    float trim() const override {
        static const float t[6] = {0.29f, 0.44f, 0.72f, 0.19f, 1.18f, 2.03f};
        return t[variant];
    }
    enum { FLOOR, DOOR, HULL, ROPE, BEAM, ICE };

    enum { kSrc = 6 };
    enum { kBands = 6 };
    enum { kTaps = 8 };
    enum { kTapLen = 4096 };
    enum { kChirps = 8 };

    // Pd's hip~ (0.44 on): a one-pole highpass with its gain normalisation.
    struct PdHip {
        float coef = 0.f, norm = 1.f, last = 0.f;
        void set(float sr, float hz) {
            coef = clampf(1.f - hz * kTwoPi / sr, 0.f, 1.f);
            norm = 0.5f * (1.f + coef);
        }
        float step(float x) {
            float n = x + coef * last;
            float y = norm * (n - last);
            last = n;
            return y;
        }
        void reset() { last = 0.f; }
    };

    // the patch's numbers, and what each variant recalculates
    struct Kind {
        float fund;      // the panel's fundamental, Hz (the door: 125)
        float qMul;      // the formants' Q, times the patch's
        float direct;    // pulse passed straight through (the patch: 0.2)
        float fb;        // panel feedback at DAMPING's centre (the patch: 0.05)
        float noise;     // share of noise in each slip
        int sources;     // places at High quality
        float spread;    // across the field, -1..1
        float push;      // how hard the gesture pushes at TENSION's centre
    };
    const Kind& kind() const {
        static const Kind k[6] = {
            {170.f, 1.f, 0.2f, 0.05f, 0.f, 6, 0.85f, 0.7f},   // floor: small boards
            {125.f, 1.f, 0.2f, 0.05f, 0.f, 2, 0.6f, 0.72f},   // door: the patch
            {55.f, 1.4f, 0.12f, 0.12f, 0.f, 6, 0.95f, 0.66f}, // hull: heavy timbers
            {300.f, 0.8f, 0.3f, 0.05f, 0.5f, 4, 0.7f, 0.8f},  // rope on a post
            {105.f, 2.5f, 0.15f, 0.3f, 0.25f, 4, 0.8f, 0.7f}, // steel: rings, grinds
            {42.f, 2.f, 0.1f, 0.2f, 0.f, 4, 0.95f, 0.66f},    // ice sheet
        };
        return k[variant];
    }

    struct Source {
        // the gesture
        bool active = false;
        float t = 0.f, dur = 1.f, peak = 0.f, att = 0.1f, rel = 0.2f;
        float wob = 0.f, wobT = 0.f, wobTimer = 0.f;
        float force = 0.f, lag = 0.f, gain = 1.f;
        float phase = 0.f;              // hull and rope: place in the swell
        // stickslip
        bool running = false;
        float next = 0.f;               // samples to the next tick
        float period = 0.01f;           // ms, set at each tick for the next
        float since = 1.f;              // s since the last tick
        float quiet = 1.f;              // s since the last tick, for events
        float v = 0.f, slope = 0.f;     // the vline~
        float noiseAmt = 0.f;
        // the body
        PdBp band[kBands];
        float tapD[kTaps];
        float tapBuf[kTaps][kTapLen];
        int tapW = 0;
        PdHip hip;
        float idle = 1.f;               // s with nothing left ringing
        Spot spot;
        float az = 0.f, dist = 1.f;
    };
    struct Chirp {
        bool on = false;
        float ph = 0.f, f = 2000.f, fk = 1.f, fEnd = 200.f, e = 0.f, dec = 1.f, amp = 0.f, att = 0.f;
        Spot spot;
        float weight() const { return amp * e; }
    };
    Source src[kSrc];
    Pool<Chirp, kChirps> chirps;
    int variant = FLOOR;
    int nsrc = 2;
    float activity = 0.5f, tension = 0.5f, size = 0.5f, material = 0.5f, damping = 0.5f;
    float gestureTimer = 0.f;
    // floor: a walk across the room, board by board
    int walkLeft = 0, walkBoard = 0, walkDir = 1;
    float walkTimer = 0.f;
    float srNow = 48000.f;
    float lagK = 0.f;
    float direct = 0.2f, fb = 0.05f;
    bool fresh = true;
    static float gap(Rng& rng, float rate) { return (0.35f + 1.3f * rng.uni()) / rate; }
    float tunedSize = -1.f, tunedMat = -1.f, tunedDamp = -1.f;

    void tune(Context& ctx) {
        const Kind& k = kind();
        float sr = ctx.sr;
        // the patch's formants (62.5 is the subharmonic "for a little extra
        // weight", then the membrane 1 : 2 : 3.16 : 4.48 : 6.32) and its
        // panel's periods, both as multiples of the fundamental
        static const float fRatio[kBands] = {0.5f, 1.f, 2.f, 3.16f, 4.48f, 6.32f};
        static const float fQ[kBands] = {1.f, 1.f, 2.f, 2.f, 3.f, 3.f};
        static const float tapMs[kTaps] = {4.52f, 5.06f, 6.27f, 8.f, 5.48f, 7.14f, 10.12f, 16.f};
        float fund = k.fund * expmap(size, 1.6f, 0.62f);
        float qm = k.qMul * expmap(material, 0.6f, 1.6f);
        direct = k.direct * expmap(material, 0.35f, 2.8f);
        // DAMPING: the panel's feedback, the patch's value at the centre
        fb = clampf(k.fb * 9.f * std::pow(1.f - damping, 3.17f), 0.f, 0.6f);
        for (int s = 0; s < kSrc; s++) {
            Source& o = src[s];
            float own = 1.f + 0.06f * (float)((s * 7) % 5 - 2); // each place a little different
            for (int b = 0; b < kBands; b++) o.band[b].set(sr, fund * own * fRatio[b], fQ[b] * qm);
            for (int t = 0; t < kTaps; t++)
                o.tapD[t] = clampf(tapMs[t] * 0.001f * sr * 125.f / (fund * own), 1.f, (float)(kTapLen - 2));
            o.hip.set(sr, 125.f * fund / 125.f);
            o.noiseAmt = k.noise;
        }
        tunedSize = size; tunedMat = material; tunedDamp = damping;
    }

    void reset(Context& ctx, int var) override {
        variant = var;
        Rng& rng = *ctx.rng;
        const Kind& k = kind();
        for (int s = 0; s < kSrc; s++) {
            Source& o = src[s];
            o.active = false; o.t = 0.f; o.dur = 1.f; o.peak = 0.f;
            o.wob = o.wobT = 0.f; o.force = o.lag = 0.f; o.gain = 1.f;
            o.running = false; o.next = 0.f; o.period = 0.01f; o.since = 1.f; o.quiet = 1.f;
            o.v = o.slope = 0.f;
            for (int b = 0; b < kBands; b++) o.band[b].reset();
            std::memset(o.tapBuf, 0, sizeof(o.tapBuf));
            o.tapW = 0;
            o.hip.reset();
            o.idle = 1.f;
            o.spot.reset();
            // places spread across the field in order, so a walk crosses it
            float u = k.sources > 1 ? (float)s / (k.sources - 1) : 0.5f;
            o.az = (2.f * u - 1.f) * k.spread + 0.1f * rng.bi();
            o.dist = rng.range(0.7f, 1.4f);
            o.phase = rng.uni();
            o.wobTimer = rng.uni() * 0.2f;
        }
        chirps.clear();
        for (int i = 0; i < kChirps; i++) chirps.v[i].spot.reset();
        gestureTimer = rng.range(0.2f, 1.f);
        walkLeft = 0; walkTimer = 0.f; walkBoard = 0; walkDir = 1;
        tunedSize = -1.f;
        fresh = true;
    }

    // start a gesture on a source: attack, hold, release in seconds
    void gesture(Source& o, float att, float hold, float rel, float peak, float gain = 1.f) {
        o.active = true;
        o.gain = gain;
        o.t = 0.f;
        o.att = std::max(0.005f, att);
        o.rel = std::max(0.005f, rel);
        o.dur = o.att + hold + o.rel;
        o.peak = peak;
    }

    void control(Context& ctx, const Controls& c) override {
        Rng& rng = *ctx.rng;
        const Kind& k = kind();
        float dt = kBlock / ctx.sr;
        activity = c.amount;
        srNow = ctx.sr;
        tension = c.p[0]; size = c.p[1]; material = c.p[2]; damping = c.p[3];
        if (std::fabs(size - tunedSize) > 1e-3f || std::fabs(material - tunedMat) > 1e-3f ||
            std::fabs(damping - tunedDamp) > 1e-3f) tune(ctx);
        nsrc = std::min(k.sources, ctx.cap(k.sources * 2));
        nsrc = std::max(1, std::min<int>(nsrc, kSrc));
        // the patch's line~ of 100 ms, per sample: a restarted ramp toward a
        // target that moves every block is a lag of the same time
        lagK = 1.f - std::exp(-1.f / (0.1f * ctx.sr));
        // TENSION: how hard the mover is pushed, the slider's travel past
        // the patch's threshold of 0.3; at 1 the slips run at 3 ms, a squeal
        float push = clampf(k.push + (tension - 0.5f) * 0.6f, 0.f, 1.f);

        gestureTimer -= dt;
        switch (variant) {
        case FLOOR: {
            // someone crosses the room; not every board speaks
            if (walkLeft <= 0 && gestureTimer <= 0.f) {
                walkLeft = 3 + rng.below(6);
                walkDir = rng.chance(0.5f) ? 1 : -1;
                walkBoard = walkDir > 0 ? 0 : nsrc - 1;
                walkTimer = 0.f;
                gestureTimer = gap(rng, expmap(activity, 0.04f, 0.8f)) + 1.f;
            }
            if (walkLeft > 0) {
                walkTimer -= dt;
                if (walkTimer <= 0.f) {
                    walkTimer = rng.range(0.5f, 0.65f);
                    walkLeft--;
                    int b = std::min(std::max(walkBoard, 0), nsrc - 1);
                    if (rng.chance(0.5f + 0.5f * activity))
                        gesture(src[b], rng.range(0.1f, 0.2f), rng.range(0.15f, 0.3f), rng.range(0.25f, 0.45f),
                                push * rng.range(0.85f, 1.1f));
                    if (rng.chance(0.6f)) walkBoard += walkDir;
                    if (walkBoard < 0 || walkBoard >= nsrc) walkLeft = 0;
                }
            }
            break;
        }
        case DOOR:
            // a door swung and swung back, the hand pushing all the way
            if (gestureTimer <= 0.f) {
                Source& o = src[rng.below(nsrc)];
                if (!o.active) {
                    float d = rng.range(1.5f, 4.5f);
                    gesture(o, d * 0.2f, d * 0.6f, d * 0.2f, push * rng.range(0.85f, 1.1f));
                    gestureTimer = d + gap(rng, expmap(activity, 0.1f, 3.f));
                } else {
                    gestureTimer = 0.2f;
                }
            }
            break;
        case HULL:
        case ROPE: {
            // the swell (or the sway) works every place in turn
            float period = variant == HULL ? 7.f : 3.2f;
            for (int s = 0; s < nsrc; s++) {
                Source& o = src[s];
                float before = o.phase;
                o.phase += dt / period;
                if (o.phase >= 1.f) o.phase -= 1.f;
                // a new strain at each cycle's start; some cycles say nothing
                if (o.phase < before || fresh) {
                    float p = variant == HULL ? 0.15f + 0.6f * activity : 0.25f + 0.75f * activity;
                    o.peak = rng.chance(p) ? push * rng.range(0.85f, 1.15f) : 0.f;
                }
                float w = std::sin(kTwoPi * o.phase);
                if (variant == ROPE) w = std::fabs(w); // the load peaks at both ends of the swing
                float shape = std::max(0.f, w);
                o.force = o.peak * shape * shape;
                o.active = false;
            }
            fresh = false;
            break;
        }
        case BEAM:
        case ICE:
            if (gestureTimer <= 0.f) {
                gestureTimer = gap(rng, expmap(activity, 0.15f, 3.f)) + 0.1f;
                Source& o = src[rng.below(nsrc)];
                if (!o.active) {
                    if (rng.chance(0.5f)) {
                        // a pop: the stress lets go at once, a slip or two
                        gesture(o, 0.005f, 0.04f, 0.04f, push * rng.range(0.9f, 1.1f), rng.range(0.4f, 0.8f));
                        o.lag = o.peak;
                    } else {
                        // a groan: slow loading, slow ratchet
                        float d = rng.range(1.f, 3.f);
                        gesture(o, d * 0.4f, d * 0.3f, d * 0.3f, push * rng.range(0.85f, 1.05f));
                    }
                }
            }
            break;
        }

        for (int s = 0; s < nsrc; s++) {
            Source& o = src[s];
            // a hand is not steady
            o.wobTimer -= dt;
            if (o.wobTimer <= 0.f) { o.wobTimer = rng.expo(0.15f); o.wobT = rng.bi(); }
            o.wob += (1.f - std::exp(-dt / 0.08f)) * (o.wobT - o.wob);
            if (o.active) {
                o.t += dt;
                float f;
                if (o.t < o.att) f = o.t / o.att;
                else if (o.t < o.dur - o.rel) f = 1.f;
                else f = std::max(0.f, (o.dur - o.t) / o.rel);
                f = f * f * (3.f - 2.f * f);
                o.force = o.peak * f * (1.f + 0.08f * o.wob);
                if (o.t >= o.dur) { o.active = false; o.force = 0.f; }
            } else if (variant != HULL && variant != ROPE) {
                o.force = 0.f;
            }
            o.force = clampf(o.force, 0.f, 1.f); // the slider's range
            o.spot.update(*ctx.space, o.az, o.dist);
        }
    }

    void fireChirp(Context& ctx, const Source& o, float strength) {
        Rng& rng = *ctx.rng;
        Chirp* c = chirps.grab(ctx.cap(kChirps));
        float sr = ctx.sr;
        c->on = true;
        c->ph = 0.f;
        float big = 0.6f + 0.8f * size;
        c->f = rng.range(2500.f, 6000.f) / big;
        c->fEnd = rng.range(150.f, 450.f) / big;
        float dur = rng.range(0.08f, 0.35f) * big * (0.6f + 0.8f * material);
        c->fk = std::pow(c->fEnd / c->f, 1.f / (dur * sr));
        c->e = 0.f;
        c->att = 1.f / (0.002f * sr);
        c->dec = std::exp(-4.f / (dur * sr));
        c->amp = strength * rng.range(0.5f, 1.f);
        c->spot.reset();
        c->spot.update(*ctx.space, clampf(o.az + 0.3f * rng.bi(), -1.f, 1.f), o.dist * rng.range(1.f, 2.f), true);
    }

    void process(Context& ctx, Bus& bus) override {
        Rng& rng = *ctx.rng;
        float sr = ctx.sr, isr = 1.f / sr;
        float msToS = 0.001f * sr;
        for (int s = 0; s < nsrc; s++) {
            Source& o = src[s];
            if (!o.running && o.force <= 0.f && o.lag < 0.3f && o.v <= 0.f && o.idle > 0.25f) {
                // nothing moving and the panel rung out
                o.lag += (1.f - std::pow(1.f - lagK, (float)kBlock)) * (o.force - o.lag);
                o.since += kBlock * isr;
                o.quiet += kBlock * isr;
                continue;
            }
            for (int n = 0; n < kBlock; n++) {
                o.lag += lagK * (o.force - o.lag);
                o.since += isr;
                o.quiet += isr;
                // [> 0.3] -> [change] -> [metro]: on, it bangs at once
                bool on = o.lag > 0.3f;
                if (on && !o.running) { o.running = true; o.next = 0.f; }
                if (!on) o.running = false;
                if (o.running) {
                    o.next -= 1.f;
                    if (o.next <= 0.f) {
                        float x = std::min(o.lag, 1.f);
                        float inv = 1.f - x;
                        // the next period: 3 + 60 (1 - x) ms plus a random
                        // part up to 6 (1 - x) ms
                        o.period = 3.f + 60.f * inv + rng.uni() * 6.f * inv;
                        o.next += o.period * msToS;
                        // [timer] -> [min 100] -> [/ 100] -> [sqrt]
                        float n2 = std::sqrt(std::min(o.since * 1000.f, 100.f) / 100.f);
                        float a = std::sqrt(n2 + 0.1f);
                        float len = std::max(1.f, n2 * msToS); // n2 ms
                        o.v = a * o.gain;
                        o.slope = o.v / len;
                        if (o.quiet > 0.25f) bus.event[n] = 1;
                        if (variant == ICE && n2 > 0.6f && rng.chance(0.35f)) fireChirp(ctx, o, a * o.gain);
                        o.since = 0.f;
                        o.quiet = 0.f;
                    }
                }
                // the vline~, squared
                float p = 0.f;
                if (o.v > 0.f) {
                    p = o.v * o.v;
                    o.v -= o.slope;
                    if (o.v < 0.f) o.v = 0.f;
                }
                if (o.noiseAmt > 0.f) p = p * (1.f - o.noiseAmt) + p * o.noiseAmt * 2.f * rng.bi();
                // the wood: formants and 0.2 direct
                float w = p * direct;
                for (int b = 0; b < kBands; b++) w += o.band[b].step(p);
                // the square panel: dfbef delays in parallel, then hip~ 125
                float y = 0.f;
                int wi = o.tapW;
                for (int t = 0; t < kTaps; t++) {
                    float d = o.tapD[t];
                    int i = (int)d;
                    float f = d - (float)i;
                    const float* buf = o.tapBuf[t];
                    float a0 = buf[(wi - i) & (kTapLen - 1)];
                    float a1 = buf[(wi - i - 1) & (kTapLen - 1)];
                    float r = a0 + (a1 - a0) * f;
                    o.tapBuf[t][wi] = w + fb * r;
                    y += r;
                }
                o.tapW = (wi + 1) & (kTapLen - 1);
                y = o.hip.step(y) * 0.2f;
                if (std::fabs(y) > 1e-5f || p > 0.f) o.idle = 0.f;
                else o.idle += isr;
                o.spot.put(y * 8.f, bus, n);
            }
        }
        for (int i = 0; i < chirps.size(); i++) {
            Chirp& c = chirps.v[i];
            if (!c.on) continue;
            for (int n = 0; n < kBlock; n++) {
                if (c.att > 0.f) {
                    c.e += c.att;
                    if (c.e >= 1.f) { c.e = 1.f; c.att = 0.f; }
                } else {
                    c.e *= c.dec;
                }
                c.ph += c.f * isr;
                c.ph -= (float)(int)c.ph;
                c.f = std::max(c.fEnd, c.f * c.fk);
                c.spot.put(std::sin(kTwoPi * c.ph) * c.e * c.amp * 0.3f, bus, n);
            }
            if (c.att <= 0.f && c.e < 1e-4f) c.on = false;
        }
    }
};

} // namespace locus
