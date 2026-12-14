// locus - Fire, after Farnell chapter 34.
//
// A fire is a volume, not a point: several independent fire generators
// (the book's "fire-all" uses four), each a shared noise feeding three
// layers that rise and fall together because they come from the same noise:
//   hiss     highpassed noise, amplitude-modulated by (10 lp1(n))^4: long
//            near-silences and loud bursts, gas escaping through cracks
//   crackle  short bursts of bandpassed noise under an env^4, the decay in
//            ms and the centre (1500 + 500 k Hz) drawn from the same number,
//            so longer crackles are higher; fired when the slow noise wanders
//            through a window, so they come in bunches
//   lapping  noise through a 30 Hz resonator at Q 5, gained, clipped and
//            DC-blocked: the flames' low flutter
// Each generator then goes through its own band (600, 1200, 2600 Hz, high).
// Pops, the rarer loud explosions of trapped gas, are added on top.
#pragma once

#include "engine.hpp"
#include "gens.hpp"

namespace locus {

struct Fire : Engine {
    const char* name() const override { return "Fire"; }
    const char* family() const override { return "Air and fire"; }
    const char* amountLabel() const override { return "size"; }
    const char* paramLabel(int i) const override {
        static const char* l[4] = {"crackle", "pop", "hiss", "roar"};
        return l[i];
    }
    int variantCount() const override { return 3; }
    const char* variantName(int v) const override {
        static const char* n[3] = {"Wood", "Brush", "Fireplace"};
        return n[v];
    }
    float trim() const override {
        static const float t[3] = {0.201f, 0.383f, 0.14f};
        return t[variant];
    }

    struct Crackle {
        bool on = false;
        float e = 0.f, dec = 0.f, amp = 0.f;
        PdBp band;
        Spot spot;
        float weight() const { return amp * e; }
    };
    struct Pop {
        bool on = false;
        float e = 0.f, dec = 0.f, amp = 0.f;
        PdBp body;
        Parabola click;
        Spot spot;
        float weight() const { return amp * e; }
    };
    static const int kGens = 4;
    struct Gen {
        OnePole hissHp, slow, lapHp1, lapHp2;
        PdBp lap, colour;
        bool colourIsHp = false;
        OnePole colourHp;
        float az = 0.f;
        float trig = 0.f;  // time to the next crackle opportunity
        float pan = 0.5f;
    };
    Gen gen[kGens];
    Pool<Crackle, 32> crackles;
    Pool<Pop, 6> pops;
    Bed bed;
    OnePole chimney;
    PdBp chimneyBand;

    int variant = 0;
    float size = 0.5f, crackle = 0.5f, pop = 0.3f, hiss = 0.5f, roar = 0.5f;
    int active = 2;
    float popTimer = 1.f;
    float crackleRate = 10.f;

    void reset(Context& ctx, int var) override {
        variant = var;
        float sr = ctx.sr;
        Rng& rng = *ctx.rng;
        crackles.clear();
        pops.clear();
        bed.reset();
        static const float bandHz[4] = {600.f, 1200.f, 2600.f, 1000.f};
        static const float bandQ[4] = {0.2f, 0.6f, 0.4f, 1.f};
        for (int i = 0; i < kGens; i++) {
            Gen& g = gen[i];
            g.hissHp.setFreq(sr, 1000.f); g.hissHp.reset();
            g.slow.setFreq(sr, 1.f); g.slow.reset();
            g.lap.set(sr, var == 2 ? 22.f : 30.f, 5.f); g.lap.reset();
            g.lapHp1.setFreq(sr, 25.f); g.lapHp1.reset();
            g.lapHp2.setFreq(sr, 25.f); g.lapHp2.reset();
            g.colourIsHp = i == 3;
            g.colour.set(sr, bandHz[i], bandQ[i]); g.colour.reset();
            g.colourHp.setFreq(sr, 1000.f); g.colourHp.reset();
            g.pan = (i + 0.5f) / kGens;
            g.trig = rng.uni() * 0.05f;
        }
        chimneyBand.set(sr, 110.f, 2.f);
        chimneyBand.reset();
        popTimer = rng.expo(2.f);
    }

    void control(Context& ctx, const Controls& c) override {
        size = c.amount;
        crackle = c.p[0];
        pop = c.p[1];
        hiss = c.p[2];
        roar = c.p[3];
        active = 1 + (int)(size * 3.99f);
        Space& sp = *ctx.space;
        // a bigger fire is wider and a little nearer in feel
        bed.update(sp, 1.f, 0.3f + 0.7f * size);
        crackleRate = expmap(crackle, 1.f, 60.f) * (variant == 1 ? 2.f : 1.f) * (0.4f + 0.6f * size);
    }

    void fireCrackle(Context& ctx, Bus& bus, int n, float az, float strength) {
        Rng& rng = *ctx.rng;
        Crackle* c = crackles.grab(ctx.cap(32));
        // the book draws one integer k in 0..29: the decay is k ms and the
        // centre 1500 + 500 k Hz. Wood sits lower (the text: 100-1000 Hz
        // suits burning wood); brush is brighter and shorter.
        int k = 1 + rng.below(29);
        float ms = (float)k;
        float hz = 1500.f + 500.f * k;
        if (variant == 0) hz = 300.f + 120.f * k;
        if (variant == 2) { hz = 200.f + 80.f * k; ms *= 1.3f; }
        if (variant == 1) ms *= 0.6f;
        c->on = true;
        c->e = 1.f;
        c->dec = 1.f / std::max(1.f, ms * 0.001f * ctx.sr);
        c->amp = strength * rng.range(0.4f, 1.f);
        c->band.set(ctx.sr, hz, 1.f);
        c->band.reset();
        c->spot.reset();
        float spread = 0.2f + 0.7f * size;
        c->spot.update(*ctx.space, az * spread, rng.range(0.8f, 1.2f), true);
        if (c->amp > 0.7f) bus.event[n] = 1;
    }

    void process(Context& ctx, Bus& bus) override {
        float sr = ctx.sr;
        Rng& rng = *ctx.rng;
        float dt = 1.f / sr;
        // the levels of the three layers and of the whole fire
        float gHiss = 0.3f * hiss * 1.6f * (variant == 2 ? 0.6f : 1.f);
        float gLap = 0.6f * roar * 1.8f * (variant == 1 ? 0.5f : 1.f);
        float gCr = 0.2f * 4.f;
        float whole = 0.6f + 0.4f * size;

        for (int n = 0; n < kBlock; n++) {
            float sumL = 0.f, sumR = 0.f;
            for (int i = 0; i < active; i++) {
                Gen& g = gen[i];
                float noise = rng.bi();
                // hiss: highpassed noise under (10 lp1)^4
                float lp = g.slow.lp(noise);
                float m = lp * 10.f * 7.f; // the book tunes this by ear; scaled for this lowpass
                m = m * m; m = m * m;
                float h = g.hissHp.hp(noise) * std::min(m * 600.f * 0.002f, 4.f);
                // lapping: 30 Hz resonance, gained, clipped
                float l = g.lap.step(noise) * 100.f;
                l = g.lapHp1.hp(l);
                l = clampf(l, -0.9f, 0.9f);
                l = g.lapHp2.hp(l) * 0.6f;
                // crackles come when the slow noise wanders up: bunched
                g.trig -= dt;
                if (g.trig <= 0.f) {
                    float wander = std::fabs(lp) * 60.f;
                    g.trig = rng.expo(1.f / std::max(0.2f, crackleRate * (0.3f + 2.f * wander) / active));
                    if (crackle > 0.02f) fireCrackle(ctx, bus, n, 2.f * g.pan - 1.f, 0.6f + 0.4f * rng.uni());
                }
                float y = h * gHiss + l * gLap;
                y = g.colourIsHp ? g.colourHp.hp(y) : g.colour.step(y) * 1.5f;
                float p = g.pan;
                sumL += y * (1.f - p) * 1.4f;
                sumR += y * p * 1.4f;
            }
            if (variant == 2) {
                // the chimney: a low resonance under the flames
                float ch = chimneyBand.step(0.5f * (sumL + sumR)) * 0.8f;
                sumL += ch; sumR += ch;
            }
            bed.put(sumL * whole, sumR * whole, bus, n);

            for (int i = 0; i < crackles.size(); i++) {
                Crackle& c = crackles.v[i];
                if (!c.on) continue;
                float e2 = c.e * c.e;
                float y = c.band.step(rng.bi()) * e2 * e2 * c.amp * gCr * 3.f;
                c.e -= c.dec;
                if (c.e <= 0.f) c.on = false;
                c.spot.put(y, bus, n);
            }

            // pops: rare, loud, low; trapped gas forcing the fuel apart
            popTimer -= dt;
            if (popTimer <= 0.f) {
                popTimer = rng.expo(1.f / std::max(0.01f, expmap(pop, 0.02f, 3.f) * (0.5f + size)));
                if (pop > 0.02f) {
                    Pop* p = pops.grab(ctx.cap(6));
                    p->on = true;
                    p->e = 1.f;
                    p->dec = 1.f / (rng.range(0.03f, 0.09f) * sr);
                    p->amp = rng.range(0.6f, 1.f);
                    p->body.set(sr, rng.range(250.f, 900.f) * (variant == 2 ? 0.7f : 1.f), 2.f);
                    p->body.reset();
                    p->click.fire(sr, rng.range(0.0003f, 0.0012f), 1.f);
                    p->spot.reset();
                    p->spot.update(*ctx.space, rng.range(-0.6f, 0.6f) * (0.3f + 0.7f * size), 1.f, true);
                    bus.event[n] = 1;
                }
            }
            for (int i = 0; i < pops.size(); i++) {
                Pop& p = pops.v[i];
                if (!p.on) continue;
                float e2 = p.e * p.e;
                float y = (p.body.step(rng.bi()) * 6.f * e2 * e2 + p.click.step() * 0.8f) * p.amp;
                p.e -= p.dec;
                if (p.e <= 0.f && !p.click.live()) p.on = false;
                p.spot.put(y, bus, n);
            }
        }
    }
};

} // namespace locus
