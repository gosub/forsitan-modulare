// locus - Foliage: wind in leaves, a crackle texture (Farnell ch. 34)
// driven by an internal wind (ch. 41).
//
// The wind is the book's: a base speed, gusts as lowpassed noise growing on
// a square law of the base, and a slow swell, written into a history so
// every clump of foliage hears it through its own delay (the gust crosses
// the scene, ch. 41's flag, tree and wires) and through its own inertia
// (the book's "leaves take a while to build up their energy": springy
// branches keep shaking after the gust). Each clump then makes three layers:
//   rustle   the book's tree leaves (fig. 41.13): noise through a threshold
//            that falls as the wind rises, so a breeze lets through a few
//            spikes and a gust a dense hiss, rescaled so the sparse spikes
//            are as loud as the dense ones, between a highpass and a lowpass
//   grains   ch. 34's crackles: short bursts of band-passed noise under an
//            env^4, the decay and the band drawn together; they come in
//            bunches, when the clump's own slow noise wanders up, as the
//            fire's do
//   sigh     a broad band of noise rising with the square of the speed: the
//            whole crown moving, the pines' sough
// Dry leaves on the ground add skitters: a leaf tumbling a few metres, a run
// of ticks whose spacing stretches and whose image moves.
#pragma once

#include "engine.hpp"
#include "gens.hpp"

namespace locus {

struct Foliage : Engine {
    const char* name() const override { return "Foliage"; }
    const char* family() const override { return "Air and fire"; }
    const char* amountLabel() const override { return "wind"; }
    const char* paramLabel(int i) const override {
        static const char* l[4] = {"density", "leaf", "dry", "gusts"};
        return l[i];
    }
    int variantCount() const override { return 4; }
    const char* variantName(int v) const override {
        static const char* n[4] = {"Leaves", "Grass", "Pines", "Dry leaves"};
        return n[v];
    }
    float trim() const override {
        static const float t[4] = {2.45f, 2.6f, 1.55f, 3.f};
        return t[variant];
    }

    // what tells one kind of foliage from another
    struct Kind {
        float hp, lp;        // rustle band, Hz, before leaf size
        float maskGain, grainRate, grainGain, sighHz, sighQ, sighGain;
        float inertia;       // s
        float grainHz;       // grain centre, before leaf size
        float grainMs;       // grain decay, before leaf size
    };
    static const Kind& kind(int v) {
        static const Kind k[4] = {
            // leaves on a broadleaf tree
            {900.f, 5500.f, 1.f, 40.f, 0.3f, 900.f, 0.7f, 0.6f, 0.8f, 2500.f, 8.f},
            // a field of grass: fine, high, quick
            {2200.f, 9000.f, 0.8f, 15.f, 0.25f, 3200.f, 0.6f, 0.45f, 0.3f, 5000.f, 3.f},
            // pines: the sough carries it, needles hiss, twigs tick
            {3000.f, 10000.f, 0.45f, 8.f, 0.4f, 1300.f, 0.8f, 0.9f, 1.3f, 3500.f, 4.f},
            // dry leaves on the ground: no crown, scraping and skittering
            {1200.f, 8000.f, 1.6f, 25.f, 0.15f, 600.f, 0.7f, 0.08f, 0.25f, 3000.f, 5.f},
        };
        return k[v];
    }

    // the speed history, one entry per block: 2.7 s at 384 kHz
    static const int kHist = 32768;
    float hist[kHist];
    int hw = 0;
    float blockRate = 1500.f;
    float histAt(float seconds) const {
        int d = std::min(kHist - 1, (int)(seconds * blockRate));
        return hist[(hw - 1 - d) & (kHist - 1)];
    }

    static const int kClumps = 8, kGrains = 32, kSkitters = 6;
    struct Clump {
        float delay = 0.f, az = 0.f, fac = 1.f, hpHz = 1000.f;
        OnePole inert;       // block rate
        OnePole hp1, hp2, lp1, lp2, slow;
        Svf sigh;
        float v0 = 0.f, v1 = 0.f;  // local speed, ramped across the block
        float trig = 0.f;
        Spot spot;
    };
    struct Grain {
        bool on = false;
        float e = 0.f, dec = 0.f, amp = 0.f, att = 1.f, attInc = 1.f;
        PdBp band;
        Spot spot;
        float weight() const { return amp * e; }
    };
    struct Skitter {
        bool on = false;
        float left = 0.f, gap = 0.f, step = 0.03f, az = 0.f, daz = 0.f, amp = 0.f, fac = 1.f;
        float weight() const { return amp * left; }
    };
    Clump clump[kClumps];
    Pool<Grain, kGrains> grains;
    Pool<Skitter, kSkitters> skitters;
    int nClumps = 4;

    OnePole gustA, gustB, gustDc;
    Drift swell;
    int variant = 0;
    float wind = 0.5f, density = 0.5f, leaf = 0.5f, dry = 0.5f, gusts = 0.5f;
    float vNow = 0.f, vSlow = 0.f;
    bool gusting = false;
    float fs = 1.f;         // leaf size as a frequency scale
    float isr = 1.f / 48000.f, nk = 1.f;
    float skitT = 1.f;

    void reset(Context& ctx, int var) override {
        variant = var;
        float sr = ctx.sr;
        Rng& rng = *ctx.rng;
        isr = 1.f / sr;
        nk = std::sqrt(sr / 48000.f);
        blockRate = sr / kBlock;
        std::memset(hist, 0, sizeof(hist));
        hw = 0;
        gustA.setFreq(sr, 0.4f); gustB.setFreq(sr, 0.4f);
        gustDc.setFreq(blockRate, 0.05f);
        gustA.reset(); gustB.reset(); gustDc.reset();
        swell.set(blockRate, 3.f);
        swell.reset(0.5f);
        vNow = vSlow = 0.f;
        gusting = false;
        grains.clear();
        skitters.clear();
        for (int i = 0; i < kGrains; i++) { grains.v[i].band.reset(); grains.v[i].spot.reset(); }
        const Kind& k = kind(var);
        for (int i = 0; i < kClumps; i++) {
            Clump& c = clump[i];
            // stratified across the field and the delay, in a shuffled order
            float f = (i + rng.uni()) / kClumps;
            c.az = clampf(-0.9f + 1.8f * f, -1.f, 1.f);
            // the wind crosses from one side: the delay follows the place
            c.delay = 0.05f + 0.9f * f + rng.range(0.f, 0.15f);
            c.fac = var == 1 ? rng.range(0.4f, 1.3f) : rng.range(0.6f, 1.6f);
            c.inert.setFreq(blockRate, 1.f / (kTwoPi * k.inertia * rng.range(0.7f, 1.3f)));
            c.inert.reset();
            c.slow.setFreq(sr, 2.f); c.slow.reset();
            c.hp1.reset(); c.hp2.reset(); c.lp1.reset(); c.lp2.reset();
            c.sigh.reset();
            c.v0 = c.v1 = 0.f;
            c.trig = rng.uni() * 0.05f;
            c.spot.reset();
            c.spot.update(*ctx.space, c.az, c.fac, true);
        }
        // shuffle, so the first cap() clumps are spread at any quality
        for (int i = kClumps - 1; i > 0; i--) { int j = rng.below(i + 1); std::swap(clump[i].az, clump[j].az); std::swap(clump[i].delay, clump[j].delay); }
        skitT = rng.range(0.2f, 1.f);
    }

    void control(Context& ctx, const Controls& c) override {
        wind = c.amount;
        density = c.p[0];
        leaf = c.p[1];
        dry = c.p[2];
        gusts = c.p[3];
        nClumps = std::min((int)kClumps, ctx.cap(kClumps));
        fs = expmap(leaf, 1.8f, 0.55f);
        float sr = ctx.sr;
        Space& sp = *ctx.space;
        const Kind& k = kind(variant);
        for (int i = 0; i < nClumps; i++) {
            Clump& cl = clump[i];
            cl.spot.update(sp, cl.az, cl.fac);
            cl.hpHz = k.hp * fs;
            cl.hp1.setFreq(sr, cl.hpHz); cl.hp2.setFreq(sr, cl.hpHz);
            // dry leaves are brighter and crisper
            float lp = std::min(0.45f * sr, k.lp * (0.55f + 0.9f * dry) * std::sqrt(fs));
            cl.lp1.setFreq(sr, lp); cl.lp2.setFreq(sr, lp);
            // the sigh's band follows the speed a little
            cl.sigh.set(sr, k.sighHz * std::sqrt(fs) * (0.8f + 0.5f * cl.v1), k.sighQ);
        }
    }

    void fireGrain(Context& ctx, float az, float fac, float strength) {
        Rng& rng = *ctx.rng;
        const Kind& k = kind(variant);
        Grain* g = grains.grab(ctx.cap(kGrains));
        // ch. 34: one number draws both, so longer grains are lower here
        // (a bigger leaf flexing), the other way from the fire's crackles
        float q = rng.uni();
        float hz = k.grainHz * fs * (0.5f + 1.2f * (1.f - q));
        float ms = k.grainMs / std::sqrt(fs) * (0.4f + 1.4f * q) * (1.3f - 0.6f * dry);
        g->on = true;
        g->e = 1.f;
        g->dec = 1.f / std::max(1.f, ms * 0.001f * ctx.sr);
        g->amp = strength * rng.range(0.3f, 1.f);
        // a green leaf flexes in, a dry one snaps
        g->att = 0.f;
        g->attInc = 1.f / std::max(1.f, (0.0015f - 0.0013f * dry) * ctx.sr);
        g->band.set(ctx.sr, hz, 1.f + 3.f * dry);
        g->band.reset();
        g->spot.reset();
        g->spot.update(*ctx.space, clampf(az + rng.range(-0.15f, 0.15f), -1.f, 1.f), fac * rng.range(0.85f, 1.15f), true);
    }

    void process(Context& ctx, Bus& bus) override {
        float sr = ctx.sr;
        Rng& rng = *ctx.rng;
        float dt = isr;
        const Kind& k = kind(variant);

        // the wind, once per block (ch. 41's windspeed)
        float sw = swell.tick(blockRate, rng, 5.f);
        float base = wind * (0.85f + 0.9f * gusts * (sw - 0.5f));
        float gust = 0.f;
        for (int i = 0; i < kBlock; i++) gust = gustA.lp(gustB.lp(rng.bi()));
        gust = (gust - gustDc.lp(gust)) * 60.f * std::sqrt(sr / 48000.f);
        float g = (base + 0.5f) * (base + 0.5f) - 0.125f;
        float v = clampf(base + gust * g * gusts * 2.4f, 0.f, 1.f);
        hist[hw] = v;
        hw = (hw + 1) & (kHist - 1);
        vNow = v;
        vSlow += (v - vSlow) * (1.f / (2.f * blockRate));
        // a gust: the speed well above its recent mean
        float over = vNow - vSlow;
        if (!gusting && over > 0.16f && vNow > 0.15f) { gusting = true; bus.event[0] = 1; }
        if (gusting && over < 0.03f) gusting = false;

        // per clump: its delayed, sluggish speed
        for (int i = 0; i < nClumps; i++) {
            Clump& cl = clump[i];
            cl.v0 = cl.v1;
            cl.v1 = cl.inert.lp(histAt(cl.delay));
        }
        // skitters: dry leaves tumble when a gust passes over the ground
        if (variant == 3) {
            skitT -= kBlock * dt;
            if (skitT <= 0.f) {
                float drive = std::max(0.f, vNow - 0.15f) + 2.f * std::max(0.f, over);
                skitT = rng.expo(1.f / std::max(0.05f, drive * (1.f + 6.f * density)));
                if (drive > 0.02f) {
                    Skitter* s = skitters.grab(ctx.cap(kSkitters));
                    s->on = true;
                    s->left = rng.range(0.3f, 1.4f) * (0.5f + vNow);
                    s->gap = 0.f;
                    s->step = rng.range(0.015f, 0.05f);
                    s->az = rng.range(-0.9f, 0.9f);
                    s->daz = rng.range(-0.5f, 0.5f);
                    s->amp = clampf(0.4f + vNow, 0.3f, 1.2f);
                    s->fac = rng.range(0.5f, 1.4f);
                }
            }
        }

        float gMask = 1.6f * k.maskGain * nk;
        float gSigh = k.sighGain * 1.2f * nk;
        float gGrain = k.grainGain * (0.4f + 1.2f * dry) * 1.5f;
        // grains per second at full wind, density and dryness
        float gRate = k.grainRate * expmap(density, 0.15f, 4.f) * (0.4f + 1.2f * dry);
        float dens0 = expmap(density, 0.005f, 0.2f);

        for (int n = 0; n < kBlock; n++) {
            float x = (n + 1) * (1.f / kBlock);
            for (int i = 0; i < nClumps; i++) {
                Clump& cl = clump[i];
                float vl = cl.v0 + (cl.v1 - cl.v0) * x;
                // rustle: the threshold falls as the wind rises (fig. 41.13)
                float dens = dens0 * vl * vl * 1.5f + 1e-4f;
                dens = std::min(dens, 0.6f);
                float th = 1.f - dens;
                float a = rng.bi();
                float m = std::fabs(a) > th ? (a - (a > 0.f ? th : -th)) / dens : 0.f;
                float r = cl.lp2.lp(cl.lp1.lp(cl.hp2.hp(cl.hp1.hp(m))));
                // loudness grows with the wind, not with the density
                float y = r * gMask * (0.05f + vl * std::sqrt(vl)) * std::sqrt(std::sqrt(0.05f / std::max(0.003f, dens)));
                // sigh: the crown as one body
                float sh = cl.sigh.bp(rng.bi()) * vl * std::sqrt(vl) * gSigh;
                y += sh;
                cl.spot.put(y, bus, n);
                // grains, in bunches when the slow noise wanders up
                float wander = std::fabs(cl.slow.lp(rng.bi())) * 60.f;
                cl.trig -= dt;
                if (cl.trig <= 0.f) {
                    float rate = gRate * vl * vl * (0.3f + 2.f * wander) / nClumps * 4.f;
                    cl.trig = rng.expo(1.f / std::max(0.2f, rate));
                    if (rate > 0.3f && density > 0.01f) fireGrain(ctx, cl.az, cl.fac, 0.5f + 0.5f * vl);
                }
            }
            if (variant == 3) {
                for (int i = 0; i < skitters.size(); i++) {
                    Skitter& s = skitters.v[i];
                    if (!s.on) continue;
                    s.left -= dt;
                    s.gap -= dt;
                    if (s.gap <= 0.f) {
                        // a tick, the leaf's edge on the ground; the image moves
                        fireGrain(ctx, clampf(s.az, -1.f, 1.f), s.fac, s.amp);
                        s.az += s.daz * s.step;
                        s.step *= rng.range(1.f, 1.15f);
                        s.gap = s.step * rng.range(0.6f, 1.4f);
                    }
                    if (s.left <= 0.f) s.on = false;
                }
            }
            for (int i = 0; i < grains.size(); i++) {
                Grain& gr = grains.v[i];
                if (!gr.on) continue;
                float e2 = gr.e * gr.e;
                float y = gr.band.step(rng.bi()) * e2 * e2 * gr.amp * gGrain * gr.att * 4.f;
                gr.att = std::min(1.f, gr.att + gr.attInc);
                gr.e -= gr.dec;
                if (gr.e <= 0.f) gr.on = false;
                gr.spot.put(y, bus, n);
            }
        }
        // a gale is loud, but its crackles are rounded off before the jacks:
        // the ceiling sits at about 8.5 V after the trim
        float ceil = 1.7f / trim();
        for (int n = 0; n < kBlock; n++) {
            bus.l[n] = softLimit(bus.l[n], ceil);
            bus.r[n] = softLimit(bus.r[n], ceil);
        }
    }
};

} // namespace locus
