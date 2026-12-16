// locus - Creak, after Farnell chapter 32 (creaking, stick-slip friction).
//
// The book's model: a mover pressed against a base by a force sticks until
// the force stored in the spring between it and whatever pushes it beats
// static friction, lurches forward, and sticks again. Each lurch is an
// impulse; the impulses excite whatever the two parts are fixed to, which
// acts as a formant filter and an amplifier. So each creaking place here is:
//   force     a gesture (a board trodden on, a door swung, a timber worked by
//             the swell, a rope swaying, a beam stressing) giving an applied
//             force 0..1, lagged by 100 ms so the mover has mass
//   stick-slip above the book's threshold of 0.3 a slip every 3 ms plus
//             60 ms times (1 - force), with a random part proportional to the
//             period; each slip's amplitude is the time since the last one,
//             capped at 100 ms, normalised, square-rooted twice, its decay
//             square-rooted once, and the pulse a squared falling line
//   body      eight modes in the ratios of the material (the book's door
//             membrane 1 : 1.58 : 2.24 : 2.92 : 2 : 2.55 : 3.16 over a 125 Hz
//             fundamental with its 62.5 Hz subharmonic for wood, a free bar's
//             for steel), some direct signal in parallel (the book's 0.2),
//             and a short feedback delay at the fundamental's period, the
//             book's delay-based resonator that gives the sound some life
// Ice adds the sheet's own voice: big slips send a descending whistle across
// it (high frequencies travel faster in a bending plate, so they arrive
// first), over a low booming body.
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
        static const float t[6] = {0.0986f, 0.25f, 0.034f, 0.7f, 0.25f, 0.105f};
        return t[variant];
    }
    enum { FLOOR, DOOR, HULL, ROPE, BEAM, ICE };

    static const int kSrc = 6;
    static const int kModes = 8;
    static const int kChirps = 8;

    struct Kind {
        float fund;          // body fundamental at the size knob's centre, Hz
        float ratio[kModes];
        float gain[kModes];
        float decay;         // the fundamental's decay at the centre, s
        float direct;        // dry pulse in parallel with the body
        float comb;          // feedback of the delay resonator
        float rate;          // stretches the slip period (bigger, slower movers)
        float jitter;        // random part of the slip period
        float pulse;         // the longest slip pulse, s
        float noise;         // share of noise in each slip (fibres, grit)
        int sources;         // creaking places at High quality
        float spread;        // across the field, -1..1
        float ceiling;       // where a place's loudest slips are rounded off
    };
    const Kind& kind() const {
        static const Kind k[6] = {
            // floor: boards, the door membrane a little lower, and the nails
            // squeaking in them higher up
            {95.f, {0.5f, 1.f, 1.58f, 2.24f, 2.92f, 6.3f, 10.1f, 16.4f},
             {0.3f, 0.8f, 0.8f, 0.7f, 0.6f, 0.8f, 0.7f, 0.5f}, 0.09f, 0.2f, 0.35f, 1.f, 0.6f, 0.002f, 0.15f, 6, 0.85f, 16.f},
            // door: the book's panel, and the hinge's small plate above it
            {125.f, {0.5f, 1.f, 1.58f, 2.24f, 2.92f, 7.4f, 11.8f, 19.1f},
             {0.3f, 0.8f, 0.8f, 0.7f, 0.6f, 0.9f, 0.8f, 0.6f}, 0.12f, 0.2f, 0.45f, 1.f, 0.4f, 0.0015f, 0.05f, 2, 0.6f, 6.f},
            // hull: heavy timbers, low and long, slow movers; a few joints
            // squeal over them
            {52.f, {1.f, 1.47f, 2.09f, 2.56f, 3.18f, 7.7f, 12.4f, 19.f},
             {1.f, 0.9f, 0.8f, 0.7f, 0.6f, 0.4f, 0.3f, 0.25f}, 0.28f, 0.12f, 0.55f, 1.7f, 0.5f, 0.004f, 0.1f, 6, 0.95f, 40.f},
            // rope: fibres grinding on a small post, quick and gritty
            {290.f, {1.f, 1.71f, 2.6f, 3.4f, 4.6f, 5.3f, 6.8f, 8.1f},
             {1.f, 0.8f, 0.7f, 0.6f, 0.5f, 0.45f, 0.4f, 0.35f}, 0.05f, 0.35f, 0.3f, 0.55f, 0.5f, 0.001f, 0.6f, 4, 0.7f, 2.f},
            // steel beam: a free bar, long rings, regular slips
            {105.f, {1.f, 2.756f, 5.404f, 8.933f, 13.34f, 18.64f, 1.5f, 3.9f},
             {1.f, 0.8f, 0.7f, 0.6f, 0.5f, 0.4f, 0.5f, 0.5f}, 1.4f, 0.1f, 0.75f, 1.2f, 0.12f, 0.001f, 0.05f, 4, 0.8f, 40.f},
            // ice: a sheet booming low
            {42.f, {1.f, 1.6f, 2.3f, 3.1f, 4.2f, 5.0f, 6.3f, 7.7f},
             {1.f, 0.8f, 0.7f, 0.6f, 0.5f, 0.45f, 0.4f, 0.35f}, 0.7f, 0.1f, 0.4f, 2.f, 0.5f, 0.003f, 0.2f, 4, 0.95f, 16.f},
        };
        return k[variant];
    }

    struct Source {
        // the gesture
        bool active = false;
        float t = 0.f, dur = 1.f, peak = 0.f, att = 0.1f, rel = 0.2f;
        float wob = 0.f, wobT = 0.f, wobTimer = 0.f;
        float force = 0.f, lag = 0.f, lagK = 0.f, gain = 1.f;
        float phase = 0.f;              // hull and rope: place in the swell
        // stick-slip
        float slipTimer = 0.f, since = 1.f, quiet = 1.f;
        float e = 0.f, dec = 0.f, amp = 0.f, prev = 0.f, dScale = 1.f;
        // the body
        Mode mode[kModes];
        float modeGain[kModes];
        Ring<4096> comb;
        float combD = 100.f, combFb = 0.4f;
        OnePole combLp, exLp;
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
    float swell = 0.f, swellRate = 0.14f;
    // floor: a walk across the room, board by board
    int walkLeft = 0, walkBoard = 0, walkDir = 1;
    float walkTimer = 0.f;
    float srNow = 48000.f;
    bool fresh = true;
    // the gap to the next gesture: about 1 / rate, less random than a
    // Poisson process so a door does not stay shut for half a minute
    static float gap(Rng& rng, float rate) { return (0.35f + 1.3f * rng.uni()) / rate; }
    float tunedSize = -1.f, tunedMat = -1.f, tunedDamp = -1.f;

    void tune(Context& ctx) {
        const Kind& k = kind();
        float sr = ctx.sr;
        float fund = k.fund * expmap(size, 1.7f, 0.58f);
        float dmul = expmap(material, 0.45f, 2.2f) * expmap(damping, 2.4f, 0.3f);
        for (int s = 0; s < kSrc; s++) {
            Source& o = src[s];
            // each place a little different
            float own = 1.f + 0.06f * (float)((s * 7) % 5 - 2);
            for (int m = 0; m < kModes; m++) {
                float hz = fund * own * k.ratio[m];
                float dec = k.decay * dmul / (1.f + 0.25f * m);
                if (hz > 0.4f * sr) { o.mode[m].set(sr, 100.f, 0.01f, 0.f); o.modeGain[m] = 0.f; continue; }
                o.mode[m].set(sr, hz, dec, 1.f);
                // a mode that rings longer takes less from each slip; give some
                // of it back so steel rings rather than ticks
                o.modeGain[m] = k.gain[m] * std::pow(dec / 0.1f, 0.7f);
            }
            o.combD = clampf(sr / (fund * own), 2.f, 4000.f);
            o.combFb = clampf(k.comb * (0.7f + 0.6f * material) * (1.2f - 0.6f * damping), 0.f, 0.93f);
            o.combLp.setFreq(sr, 1500.f + 6000.f * material);
            o.exLp.setFreq(sr, 1200.f + 9000.f * material);
        }
        tunedSize = size; tunedMat = material; tunedDamp = damping;
    }

    void reset(Context& ctx, int var) override {
        variant = var;
        Rng& rng = *ctx.rng;
        const Kind& k = kind();
        for (int s = 0; s < kSrc; s++) {
            Source& o = src[s];
            o = Source();
            for (int m = 0; m < kModes; m++) o.mode[m].reset();
            o.comb.clear();
            o.combLp.reset(); o.exLp.reset();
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
        swell = rng.uni();
        walkLeft = 0; walkTimer = 0.f; walkBoard = 0; walkDir = 1;
        tunedSize = -1.f;
        fresh = true;
    }

    // start a gesture on a source: attack, hold, release in seconds
    void gesture(Source& o, float att, float hold, float rel, float peak, float mass = 0.1f, float gain = 1.f) {
        o.active = true;
        o.gain = gain;
        o.lagK = 1.f - std::exp(-1.f / (mass * srNow));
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
        nsrc = std::min(k.sources, ctx.cap(k.sources * 2) );
        nsrc = std::max(1, std::min(nsrc, kSrc));
        // how hard the movers are pushed: past 1 the force saturates and
        // the slips run together into a squeal
        float push = lerpf(0.62f, 1.25f, tension);

        // gestures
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
                    if (rng.chance(0.4f + 0.5f * activity))
                        gesture(src[b], rng.range(0.08f, 0.2f), rng.range(0.1f, 0.3f), rng.range(0.2f, 0.45f),
                                push * rng.range(0.75f, 1.05f));
                    if (rng.chance(0.6f)) walkBoard += walkDir;
                    if (walkBoard < 0 || walkBoard >= nsrc) walkLeft = 0;
                }
            }
            break;
        }
        case DOOR:
            if (gestureTimer <= 0.f) {
                gestureTimer = gap(rng, expmap(activity, 0.06f, 1.f)) + 0.5f;
                Source& o = src[rng.below(nsrc)];
                if (!o.active) {
                    float d = rng.range(1.f, 3.5f);
                    // a slow swing creaks low and long, a quick one higher
                    gesture(o, d * 0.35f, d * 0.3f, d * 0.35f, push * rng.range(0.8f, 1.05f));
                }
            }
            break;
        case HULL:
        case ROPE: {
            // the swell (or the sway) works every place in turn
            float period = variant == HULL ? 7.f : 3.2f;
            swell += dt / period;
            if (swell >= 1.f) swell -= 1.f;
            for (int s = 0; s < nsrc; s++) {
                Source& o = src[s];
                float before = o.phase;
                o.phase += dt / period;
                if (o.phase >= 1.f) o.phase -= 1.f;
                // a new strain at each cycle's start (and on the first block);
                // some cycles say nothing
                if (o.phase < before || fresh) {
                    float p = variant == HULL ? 0.1f + 0.6f * activity : 0.25f + 0.75f * activity;
                    o.peak = rng.chance(p) ? push * rng.range(0.6f, 1.05f) : 0.f;
                }
                float w = std::sin(kTwoPi * o.phase);
                if (variant == ROPE) w = std::fabs(w); // the load peaks at both ends of the swing
                float shape = std::max(0.f, w);
                // the strain only tells near the top of the swell
                o.force = o.peak * shape * shape * shape;
                o.lagK = 1.f - std::exp(-1.f / (0.1f * ctx.sr));
                o.active = false;
            }
            fresh = false;
            break;
        }
        case BEAM:
        case ICE:
            if (gestureTimer <= 0.f) {
                gestureTimer = gap(rng, expmap(activity, 0.06f, 1.5f)) + 0.1f;
                Source& o = src[rng.below(nsrc)];
                if (!o.active) {
                    if (rng.chance(0.6f)) {
                        // a pop: the stress lets go at once, a slip or two
                        gesture(o, 0.005f, 0.01f, 0.04f, push * rng.range(0.6f, 0.9f), 0.004f, rng.range(0.25f, 0.6f));
                        o.since = 0.1f;
                    } else {
                        // a groan: slow loading, slow ratchet
                        float d = rng.range(1.f, 3.f);
                        gesture(o, d * 0.4f, d * 0.3f, d * 0.3f, push * rng.range(0.55f, 0.85f));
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
                o.force = o.peak * f * (1.f + 0.12f * o.wob);
                if (o.t >= o.dur) { o.active = false; o.force = 0.f; }
            } else if (variant != HULL && variant != ROPE) {
                o.force = 0.f;
            }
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
        const Kind& k = kind();
        float sr = ctx.sr, isr = 1.f / sr;
        float jitter = k.jitter * (1.3f - 0.8f * material);
        float pulseMax = k.pulse * (1.4f - 0.8f * material);
        for (int s = 0; s < nsrc; s++) {
            Source& o = src[s];
            if (o.force <= 0.f && o.lag < 1e-3f && o.e <= 0.f && o.prev == 0.f && o.quiet > 4.f * k.decay + 0.3f) {
                o.quiet += kBlock * isr;
                o.since += kBlock * isr;
                continue;
            }
            for (int n = 0; n < kBlock; n++) {
                o.lag += o.lagK * (o.force - o.lag); // the mover's mass
                float f = std::min(o.lag, 1.f);
                o.since += isr;
                o.quiet += isr;
                if (f > 0.3f) {
                    o.slipTimer -= isr;
                    if (o.slipTimer <= 0.f) {
                        float period = (0.003f + 0.06f * (1.f - f)) * k.rate;
                        o.slipTimer = period * (1.f + jitter * rng.uni());
                        float norm = std::min(o.since, 0.1f) / 0.1f;
                        float r = std::sqrt(norm);
                        o.amp = std::sqrt(r) * o.gain;
                        o.e = 1.f;
                        float len = std::max(2.f, r * pulseMax * sr);
                        o.dec = 1.f / len;
                        o.dScale = 0.5f * std::min(len, 0.002f * sr);
                        if (o.quiet > 0.25f) bus.event[n] = 1;
                        if (variant == ICE && norm > 0.6f && rng.chance(0.35f)) fireChirp(ctx, o, o.amp);
                        o.since = 0.f;
                        o.quiet = 0.f;
                    }
                } else {
                    o.slipTimer = 0.f;
                }
                // the slip is a lurch of velocity; what radiates is its
                // change, so the pulse is differentiated (no thump at the
                // slip rate, no DC)
                float p = 0.f;
                if (o.e > 0.f) {
                    p = o.e * o.e * o.amp;
                    o.e -= o.dec;
                    if (o.e < 0.f) o.e = 0.f;
                }
                float x = (p - o.prev) * o.dScale;
                o.prev = p;
                if (k.noise > 0.f) x = x * (1.f - k.noise) + p * k.noise * rng.bi() * 2.f;
                x = o.exLp.lp(x);
                float y = 0.f;
                for (int m = 0; m < kModes; m++) y += o.mode[m].step(x) * o.modeGain[m];
                float cb = o.combLp.lp(o.comb.read(o.combD));
                o.comb.push(x + y * 0.3f + cb * o.combFb);
                // the first slip after a rest is the loudest; round it off
                o.spot.put(softLimit((x * k.direct + y + cb * 0.6f) * 2.f, k.ceiling), bus, n);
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
                c.spot.put(std::sin(kTwoPi * c.ph) * c.e * c.amp * 0.5f, bus, n);
            }
            if (c.att <= 0.f && c.e < 1e-4f) c.on = false;
        }
    }
};

} // namespace locus
