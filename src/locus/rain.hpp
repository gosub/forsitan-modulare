// locus - Rain, after Farnell chapter 38.
//
// Rain is the same drop many times; the variety is in what it hits. Three
// layers:
//   bed     the far rain: a pink wash (the book's "comfort noise") under a
//           dense Poisson texture of parabolic clicks, the book's cpulse:
//           a drop on a hard surface, its pitch set by the pulse's width
//   near    individually placed drops on the chosen surface, each a cpulse
//           exciting that surface: a highpass (asphalt), a leaf's own band
//           (leaves), a shared modal roof (metal), a low membrane (tent), a
//           drop into water whose pitch rises as it dies (puddles, the
//           book's fig. 38.7), or the book's dispersive glass pane, two
//           delays cross-fed through bands and ring modulators (glass)
//   wind    a slow gust that leans on the density, as the book suggests
// Hardness takes the drop from water toward hail: narrower, louder pulses
// that bounce, and no bubble in the puddles.
#pragma once

#include "engine.hpp"
#include "gens.hpp"

namespace locus {

// The book's glasswindow (fig. 38.5): two delay lines; each tap is scaled by
// the feedback gain and split into two band-passes whose outputs are ring-
// modulated by plate-mode oscillators and fed back into one line or the
// other. Every pass shifts the sidebands further: dispersion. A soft clip in
// the loop keeps it from running away, which the original does not have.
struct GlassPane {
    Ring<2048> a, b;
    PdBp bp[4];
    float ph[4] = {0.f, 0.f, 0.f, 0.f}, inc[4] = {0.f, 0.f, 0.f, 0.f};
    float da = 1.f, db = 1.f, fb = 0.61f;
    void init(float sr, float scale) {
        a.clear(); b.clear();
        static const float bpHz[4] = {2007.f, 1994.f, 1986.f, 1969.f};
        static const float modHz[4] = {254.f, 669.f, 443.f, 551.f};
        for (int i = 0; i < 4; i++) {
            bp[i].set(sr, bpHz[i] * scale, 2.3f);
            bp[i].reset();
            inc[i] = modHz[i] * scale / sr;
            ph[i] = 0.f;
        }
        da = std::min(2000.f, 0.0037f / scale * sr);
        db = std::min(2000.f, 0.0042f / scale * sr);
    }
    float step(float x) {
        float ta = a.read(da) * fb, tb = b.read(db) * fb;
        float o[4];
        for (int i = 0; i < 4; i++) {
            ph[i] += inc[i];
            ph[i] -= (float)(int)ph[i];
            o[i] = std::cos(kTwoPi * ph[i]);
        }
        float toB = bp[0].step(ta) * o[0] + bp[2].step(tb) * o[2];
        float toA = bp[1].step(ta) * o[1] + bp[3].step(tb) * o[3];
        a.push(softLimit(x + toA, 2.f));
        b.push(softLimit(x + toB, 2.f));
        return ta + tb;
    }
};

struct Rain : Engine {
    const char* name() const override { return "Rain"; }
    const char* family() const override { return "Fluids"; }
    const char* amountLabel() const override { return "intensity"; }
    const char* paramLabel(int i) const override {
        static const char* l[4] = {"drop", "hard", "patter", "wind"};
        return l[i];
    }
    int variantCount() const override { return 6; }
    const char* variantName(int v) const override {
        static const char* n[6] = {"Leaves", "Metal roof", "Asphalt", "Glass", "Puddles", "Tent"};
        return n[v];
    }
    float trim() const override {
        static const float t[6] = {0.721f, 1.47f, 1.67f, 1.69f, 1.63f, 0.0627f};
        return t[variant];
    }
    enum { LEAVES, METAL, ASPHALT, GLASS, PUDDLES, TENT };

    // the far texture: clicks with a random pan, no ITD, into the bed
    struct Tick {
        bool on = false;
        Parabola p;
        float pan = 0.5f;
        float weight() const { return p.amp * (1.f - p.x); }
    };
    // a near drop
    struct Drop {
        bool on = false;
        Parabola p;
        int bounces = 0;
        float bounceIn = 0.f, bounceAmp = 0.f, width = 0.f;
        PdBp leaf;
        WaterDrop splash;
        Spot spot;
        float weight() const { return p.amp + splash.weight(); }
    };
    Pool<Tick, 32> ticks;
    Pool<Drop, 24> drops;
    Bed bed;
    Pink pinkL, pinkR;
    Svf bedToneL, bedToneR;
    OnePole hpL, hpR, hp2L, hp2R;
    // shared surfaces: everything the near drops hit
    ModeBank<8> roof;
    ModeBank<5> membrane;
    GlassPane pane;
    Spot surfaceSpot;
    OnePole dropHp;
    Drift gust;
    Svf windBand;

    int variant = ASPHALT;
    float intensity = 0.5f, dsize = 0.5f, hard = 0.f, soft = 0.f, hardRaw = 0.5f, patter = 0.4f, wind = 0.3f;
    float tickTimer = 0.f, dropTimer = 0.f, g = 0.5f;
    float tickRate = 100.f, dropRate = 5.f, bedGain = 0.1f;

    void reset(Context& ctx, int var) override {
        variant = var;
        float sr = ctx.sr;
        Rng& rng = *ctx.rng;
        ticks.clear();
        drops.clear();
        bed.reset();
        bedToneL.reset(); bedToneR.reset();
        pinkL = Pink(); pinkR = Pink();
        hpL.setFreq(sr, 900.f); hpR.setFreq(sr, 900.f);
        hp2L.setFreq(sr, 500.f); hp2R.setFreq(sr, 500.f);
        hpL.reset(); hpR.reset(); hp2L.reset(); hp2R.reset();
        dropHp.setFreq(sr, var == ASPHALT ? 900.f : 300.f);
        dropHp.reset();
        // a metal roof: inharmonic modes, ringing a fraction of a second
        for (int i = 0; i < 8; i++) {
            float f = 320.f * std::pow(1.0f + i, 1.35f) * rng.range(0.93f, 1.07f);
            roof.m[i].set(sr, f, rng.range(0.15f, 0.5f), 1.f / (1.f + 0.3f * i));
            roof.m[i].reset();
        }
        // a tent: a slack membrane, low and short
        static const float tentHz[5] = {95.f, 151.f, 203.f, 248.f, 292.f};
        for (int i = 0; i < 5; i++) {
            membrane.m[i].set(sr, tentHz[i] * rng.range(0.9f, 1.1f), 0.09f, 1.f / (1.f + 0.4f * i));
            membrane.m[i].reset();
        }
        pane.init(sr, rng.range(0.92f, 1.08f));
        surfaceSpot.reset();
        gust.set(sr / kBlock, 2.5f);
        gust.reset(0.5f);
        g = 0.5f;
        windBand.reset();
        tickTimer = dropTimer = 0.f;
    }

    void control(Context& ctx, const Controls& c) override {
        intensity = c.amount;
        dsize = c.p[0];
        // HARD: 0 soft drops, 0.5 ordinary rain, 1 hail; hail starts past
        // the middle, softness below it
        hardRaw = c.p[1];
        hard = std::max(0.f, 2.f * hardRaw - 1.f);
        soft = std::max(0.f, 1.f - 2.f * hardRaw);
        patter = c.p[2];
        wind = c.p[3];
        float sr = ctx.sr;
        Space& sp = *ctx.space;
        g = gust.tick(sr / kBlock, *ctx.rng, 3.f);
        // the wind leans on the density, up to doubling it in a gust
        float lean = 1.f + wind * 1.6f * (g - 0.4f);
        tickRate = expmap(intensity, 15.f, 5000.f) * std::max(0.1f, lean) * (1.f - 0.4f * dsize);
        dropRate = expmap(intensity, 0.4f, 40.f) * expmap(patter, 0.15f, 2.5f) * std::max(0.1f, lean) * (1.f - 0.5f * dsize);
        bedGain = std::pow(intensity, 1.4f) * (1.1f - 0.7f * patter);
        // the far wash takes the surface's colour
        static const float toneHz[6] = {2200.f, 1400.f, 1800.f, 3200.f, 900.f, 700.f};
        bedToneL.set(sr, toneHz[variant] * (1.2f - 0.4f * dsize), 0.5f);
        bedToneR.set(sr, toneHz[variant] * (1.2f - 0.4f * dsize), 0.5f);
        windBand.set(sr, 350.f + 500.f * g, 0.9f);
        bed.update(sp, 1.6f, 1.f);
        surfaceSpot.update(sp, 0.f, 0.5f);
    }

    // the near drop's pulse width: small drops click high, big drops thud
    float dropWidth(Rng& rng) const {
        float w = expmap(dsize, 0.00012f, 0.0009f) * rng.range(0.7f, 1.4f);
        if (variant == LEAVES || variant == TENT) w *= 6.f; // a flexible surface stretches the pulse
        return w * (1.f - 0.6f * hard) * (1.f + 1.5f * soft);
    }

    void fireDrop(Context& ctx, Bus& bus, int n) {
        Rng& rng = *ctx.rng;
        Drop* d = drops.grab(ctx.cap(24));
        float sr = ctx.sr;
        d->on = true;
        d->width = dropWidth(rng);
        float a = rng.range(0.3f, 1.f) * (0.6f + 0.6f * dsize) * (1.f + 1.2f * hard);
        d->p.fire(sr, d->width, a);
        d->bounces = hard > 0.2f ? 1 + rng.below(1 + (int)(hard * 3.f)) : 0;
        d->bounceIn = rng.range(0.02f, 0.08f);
        d->bounceAmp = a * 0.45f;
        d->leaf.set(sr, rng.range(700.f, 3200.f), 3.f);
        d->leaf.reset();
        d->splash.on = false;
        if (variant == PUDDLES && hard < 0.9f) {
            // the book's drop into water: one number r draws the duration,
            // the exponent, the base pitch and the level
            float r = rng.uni();
            float base = (400.f + 200.f * r) * expmap(1.f - dsize, 0.7f, 1.6f);
            d->splash.fire(sr, 0.01f + r * 0.13f, base, 2.f + 10.f * r, (0.4f + 0.6f * r) * (1.f - hard));
        }
        d->spot.reset();
        d->spot.update(*ctx.space, rng.bi() * 0.95f, rng.range(0.25f, 0.7f), true);
        if (a > 0.5f) bus.event[n] = 1;
    }

    void process(Context& ctx, Bus& bus) override {
        float sr = ctx.sr;
        Rng& rng = *ctx.rng;
        float dt = 1.f / sr;
        float tickW = expmap(dsize, 0.00015f, 0.0004f) * (1.f - 0.5f * hard) * (1.f + soft);
        float tickA = 0.15f * (1.f + hard) * (1.f - 0.5f * soft);
        float windG = wind * wind * (0.3f + g) * 0.25f;

        for (int n = 0; n < kBlock; n++) {
            // the far texture
            tickTimer -= dt;
            while (tickTimer <= 0.f) {
                tickTimer += rng.expo(1.f / tickRate);
                Tick* t = ticks.grab(ctx.cap(32));
                t->on = true;
                // the book's cpulse is louder as it widens (sqrt(w))
                float w = tickW * rng.range(0.6f, 1.8f);
                t->p.fire(sr, w, tickA * std::sqrt(w / 0.0003f) * rng.range(0.3f, 1.f));
                t->pan = rng.uni();
            }
            float tl = 0.f, tr = 0.f;
            for (int i = 0; i < ticks.size(); i++) {
                Tick& t = ticks.v[i];
                if (!t.on) continue;
                float y = t.p.step();
                if (!t.p.live()) t.on = false;
                tl += y * (1.f - t.pan);
                tr += y * t.pan;
            }
            // the book's double highpass stands in for a few metres of air
            tl = hp2L.hp(hpL.hp(tl));
            tr = hp2R.hp(hpR.hp(tr));
            float wl = rng.bi(), wr = rng.bi();
            float pl = bedToneL.bp(pinkL.step(wl)) * 3.f, pr = bedToneR.bp(pinkR.step(wr)) * 3.f;
            float wn = windBand.bp(0.5f * (wl + wr)) * windG;
            bed.put(pl * bedGain + tl * 0.8f + wn, pr * bedGain + tr * 0.8f + wn, bus, n);

            // the near drops
            dropTimer -= dt;
            if (dropTimer <= 0.f) {
                dropTimer = rng.expo(1.f / std::max(0.05f, dropRate));
                fireDrop(ctx, bus, n);
            }
            float toSurface = 0.f;
            for (int i = 0; i < drops.size(); i++) {
                Drop& d = drops.v[i];
                if (!d.on) continue;
                float x = d.p.step();
                if (!d.p.live() && d.bounces > 0) {
                    d.bounceIn -= dt;
                    if (d.bounceIn <= 0.f) {
                        d.bounces--;
                        d.bounceIn = rng.range(0.02f, 0.07f);
                        d.p.fire(sr, d.width * 0.8f, d.bounceAmp);
                        d.bounceAmp *= 0.45f;
                    }
                }
                float y = 0.f;
                switch (variant) {
                case LEAVES: y = d.leaf.step(x) * 2.f + x * 0.3f; break;
                case ASPHALT: y = dropHp.hp(x) * 1.4f; break;
                case PUDDLES: y = d.splash.tick(sr) * 1.4f + x * 0.35f; break;
                default: y = x * 0.25f; toSurface += x * 0.5f; break;
                }
                d.spot.put(y * 0.5f, bus, n);
                if (!d.p.live() && d.bounces == 0 && !d.splash.on) d.on = false;
            }
            if (variant == METAL) surfaceSpot.put(roof.step(toSurface) * 2.5f, bus, n);
            else if (variant == TENT) surfaceSpot.put(membrane.step(toSurface) * 1.5f, bus, n);
            else if (variant == GLASS) surfaceSpot.put(pane.step(toSurface * 1.5f) * 1.2f, bus, n);
        }
    }
};

} // namespace locus
