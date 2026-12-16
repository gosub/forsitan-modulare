// locus - Footsteps, after Farnell chapter 49.
//
// The book separates the walker from the ground. The walker is a control
// system: a step clock, two feet half a cycle apart whose contact overlaps
// while walking (both feet down for a while) and shrinks to a flight phase
// when running, and for each foot the ground reaction force (GRF) as three
// overlapping pulses, heel, outer edge and ball, each the book's polynomial
// 1.5 n x (1 - x)^2 (1 + x) with n = 3.333: quick to rise, slow to let go.
// Walking leans on the heel and the edge, running on the ball.
// The ground is a synthesiser driven by that force:
//   Asphalt  a short bright contact click and a small thud, grit grains
//            ground under the sole, a scrape as the toe leaves
//   Gravel   the book's crunch: grains whose density and pitch rise with
//            the force, each a tiny ringing stone
//   Wood     a hollow floor: the strike rings a few board modes; hard
//            soles clack
//   Grass    a dull earth thud under a swish of fine stems, dense and soft
//   Snow     compression: low crunching grains while the force rises, and
//            the cold-snow squeak, stick-slip pulses through a narrow band
//   Puddles  a splash at the strike (a band of noise, bubbles, drops that
//            fall back a moment later) and a smaller one as the foot lifts
// Every walker crosses the field on a straight line at its own distance,
// placed by a Spot that follows it, coming in and going out over a few
// metres. People sets how many walk at once.
#pragma once

#include "engine.hpp"
#include "gens.hpp"

namespace locus {

struct Footsteps : Engine {
    const char* name() const override { return "Footsteps"; }
    const char* family() const override { return "City and machines"; }
    const char* amountLabel() const override { return "people"; }
    const char* paramLabel(int i) const override {
        static const char* l[4] = {"pace", "weight", "irregular", "hard"};
        return l[i];
    }
    int variantCount() const override { return 6; }
    const char* variantName(int v) const override {
        static const char* n[6] = {"Asphalt", "Gravel", "Wood", "Grass", "Snow", "Puddles"};
        return n[v];
    }
    float trim() const override {
        static const float t[6] = {1.1f, 0.2f, 0.33f, 0.66f, 0.36f, 0.43f};
        return t[variant];
    }
    enum { ASPHALT, GRAVEL, WOOD, GRASS, SNOW, PUDDLES };

    enum { kWalkers = 8 };
    enum { kGrains = 24 };
    enum { kBody = 6 };
    enum { kBubbles = 6 };

    // the book's GRF pulse, peak about 1 at x = 0.39
    static float grfPulse(float x) {
        if (x <= 0.f || x >= 1.f) return 0.f;
        float u = 1.f - x;
        return 5.f * x * u * u * (1.f + x);
    }

    struct FootGrain {
        bool on = false;
        int life = 0;
        float kick = 0.f;
        Mode m;
        float weight() const { return (float)life; }
    };
    struct Foot {
        bool on = false;
        float x = 0.f, inc = 0.f;
        float wH = 1.f, wE = 0.7f, wB = 0.8f, amp = 1.f;
        bool ballDone = false;
    };
    struct Walker {
        bool walking = false;
        bool first = false;   // the first walk after a reset starts partway in
        float idle = 1.f;
        // the path: closest point (cx, cy), direction (dx, dy), s along it
        float cx = 0.f, cy = 4.f, dx = 1.f, dy = 0.f, s = 0.f, half = 10.f;
        float paceMul = 1.f, level = 1.f, hardOwn = 0.f;
        float stepTimer = 0.f, interval = 0.5f;
        int next = 0;
        Foot foot[2];
        float g = 0.f, gPrev = 0.f;
        // the ground's voice for this walker
        Mode body[kBody];
        int nBody = 0;
        Parabola click;
        float clPrev = 0.f, clScale = 1.f;
        float burst = 0.f, burstDec = 0.f;
        Svf burstBp, hissBp;
        OnePole soft;
        FootGrain grain[kGrains];
        float grainAcc = 0.f;
        // snow squeak
        float squeakTimer = 0.f, squeakE = 0.f;
        PdBp squeakBp;
        // puddles
        Bubble bub[kBubbles];
        float bubAt[kBubbles];
        float bubSize[kBubbles];
        float splashE = 0.f, splashDec = 0.f;
        Svf splashBp;
        Spot spot;
    };
    Walker w[kWalkers];
    int variant = ASPHALT;
    int slots = 2;
    float people = 0.5f, pace = 0.5f, weight = 0.5f, irregular = 0.5f, hard = 0.5f;
    float stepRate = 1.9f, run = 0.f, weightMul = 1.f;

    void reset(Context& ctx, int var) override {
        variant = var;
        Rng& rng = *ctx.rng;
        for (int i = 0; i < kWalkers; i++) {
            Walker& a = w[i];
            a = Walker();
            a.spot.reset();
            a.burstBp.reset(); a.hissBp.reset(); a.soft.reset();
            a.squeakBp.reset(); a.splashBp.reset();
            for (int b = 0; b < kBody; b++) a.body[b].reset();
            for (int k = 0; k < kGrains; k++) { a.grain[k].on = false; a.grain[k].m.reset(); }
            for (int k = 0; k < kBubbles; k++) { a.bub[k].on = false; a.bubAt[k] = -1.f; }
            // the first walker is on its way at once, the others follow
            a.idle = i == 0 ? rng.range(0.f, 0.3f) : rng.range(0.5f, 6.f);
            a.walking = false;
            a.first = i == 0;
        }
    }

    void startWalk(Context& ctx, Walker& a) {
        Rng& rng = *ctx.rng;
        float sr = ctx.sr;
        a.walking = true;
        // mostly across, some toward or away
        float th = rng.range(-0.6f, 0.6f) + (rng.chance(0.5f) ? kPi : 0.f);
        a.dx = std::cos(th); a.dy = std::sin(th);
        float d = a.first ? rng.range(2.5f, 6.f) : rng.range(2.5f, 12.f);
        a.cx = -a.dy * d; a.cy = a.dx * d;
        if (a.cy < 0.f) { a.cx = -a.cx; a.cy = -a.cy; } // in front, mostly
        a.half = rng.range(8.f, 15.f);
        a.s = -a.half;
        // past the fade-in, so a layer never starts silent
        if (a.first) { a.s = -a.half * rng.range(0.3f, 0.6f); a.first = false; }
        a.paceMul = rng.range(0.9f, 1.1f);
        a.level = rng.range(0.7f, 1.15f);
        a.hardOwn = rng.bi() * 0.25f;
        a.stepTimer = rng.range(0.f, 0.3f);
        a.next = rng.below(2);
        a.foot[0].on = a.foot[1].on = false;
        a.g = a.gPrev = 0.f;
        a.grainAcc = 0.f;
        // the ground under this walker, a little different each time
        float own = rng.range(0.9f, 1.1f);
        float body = weightMul > 0.f ? 1.f / std::sqrt(weightMul) : 1.f;
        static const float hz[6][kBody] = {
            {180.f, 420.f, 1100.f, 2900.f, 0.f, 0.f},
            {110.f, 260.f, 0.f, 0.f, 0.f, 0.f},
            {92.f, 178.f, 263.f, 410.f, 1250.f, 2800.f},
            {80.f, 150.f, 0.f, 0.f, 0.f, 0.f},
            {70.f, 140.f, 0.f, 0.f, 0.f, 0.f},
            {95.f, 210.f, 0.f, 0.f, 0.f, 0.f},
        };
        static const float dec[6][kBody] = {
            {0.025f, 0.015f, 0.008f, 0.005f, 0.f, 0.f},
            {0.03f, 0.02f, 0.f, 0.f, 0.f, 0.f},
            {0.14f, 0.11f, 0.08f, 0.06f, 0.025f, 0.012f},
            {0.03f, 0.02f, 0.f, 0.f, 0.f, 0.f},
            {0.03f, 0.02f, 0.f, 0.f, 0.f, 0.f},
            {0.03f, 0.02f, 0.f, 0.f, 0.f, 0.f},
        };
        static const float gain[6][kBody] = {
            {1.f, 0.7f, 0.5f, 0.35f, 0.f, 0.f},
            {1.f, 0.6f, 0.f, 0.f, 0.f, 0.f},
            {1.f, 0.8f, 0.7f, 0.5f, 0.45f, 0.3f},
            {1.f, 0.5f, 0.f, 0.f, 0.f, 0.f},
            {1.f, 0.5f, 0.f, 0.f, 0.f, 0.f},
            {1.f, 0.5f, 0.f, 0.f, 0.f, 0.f},
        };
        a.nBody = 0;
        for (int b = 0; b < kBody; b++) {
            if (hz[variant][b] <= 0.f) break;
            // a ring takes less from each strike the longer it lasts; the
            // decay's root gives some back
            a.body[b].set(sr, hz[variant][b] * own * body, dec[variant][b],
                          gain[variant][b] * std::sqrt(dec[variant][b] / 0.01f));
            a.body[b].reset();
            a.nBody++;
        }
        a.soft.reset();
        a.spot.reset();
    }

    void control(Context& ctx, const Controls& c) override {
        Rng& rng = *ctx.rng;
        float dt = kBlock / ctx.sr;
        people = c.amount; pace = c.p[0]; weight = c.p[1]; irregular = c.p[2]; hard = c.p[3];
        int cap = std::min<int>(kWalkers, ctx.cap(kWalkers));
        slots = std::min(cap, 1 + (int)(people * people * 5.f + 0.5f));
        // steps a second: a stroll at the bottom, a run at the top
        stepRate = expmap(pace, 1.3f, 3.2f);
        float r = clampf((stepRate - 2.3f) / 0.6f, 0.f, 1.f);
        run = r * r * (3.f - 2.f * r);
        weightMul = expmap(weight, 0.55f, 1.8f);
        float idleMean = expmap(people, 12.f, 1.f);
        for (int i = 0; i < kWalkers; i++) {
            Walker& a = w[i];
            if (!a.walking) {
                if (i >= slots) continue;
                a.idle -= dt;
                if (a.idle <= 0.f) startWalk(ctx, a);
                else continue;
            }
            float speed = stepRate * a.paceMul * lerpf(0.72f, 1.2f, run);
            a.s += speed * dt;
            float x = a.cx + a.dx * a.s, y = a.cy + a.dy * a.s;
            float horiz = std::sqrt(x * x + y * y);
            float az = x / std::max(0.3f, horiz);
            a.spot.update(*ctx.space, az, std::max(0.15f, horiz) / kNominal);
            if (a.s >= a.half) {
                // off the far edge; finish the last step first
                if (!a.foot[0].on && !a.foot[1].on) {
                    a.walking = false;
                    a.idle = rng.expo(idleMean) + 0.3f;
                }
            }
        }
    }

    void grainFire(Context& ctx, Walker& a, float hz, float decay, float amp) {
        Rng& rng = *ctx.rng;
        int pick = 0, least = 1 << 30;
        for (int k = 0; k < kGrains; k++) {
            if (!a.grain[k].on) { pick = k; least = -1; break; }
            if (a.grain[k].life < least) { least = a.grain[k].life; pick = k; }
        }
        FootGrain& gr = a.grain[pick];
        gr.on = true;
        gr.life = (int)(decay * ctx.sr * 1.2f) + 4;
        gr.m.set(ctx.sr, hz, decay, 1.f);
        gr.m.reset();
        gr.kick = amp * (rng.chance(0.5f) ? 1.f : -1.f);
    }

    void process(Context& ctx, Bus& bus) override {
        Rng& rng = *ctx.rng;
        float sr = ctx.sr, isr = 1.f / sr;
        float baseInterval = 1.f / stepRate;
        // the share of the step cycle a foot is down: past 1 both feet are
        // down together (walking), under 1 there is a flight (running)
        float contact = lerpf(1.25f, 0.62f, run);
        float wH = lerpf(1.f, 0.25f, run), wE = lerpf(0.75f, 0.45f, run), wB = lerpf(0.8f, 1.2f, run);
        float gw = weightMul * lerpf(1.f, 1.5f, run);
        for (int i = 0; i < kWalkers; i++) {
            Walker& a = w[i];
            if (!a.walking) continue;
            float hd = clampf(hard + a.hardOwn, 0.f, 1.f);
            // the walker comes in and goes out over the first and last metres
            float edge = clampf((a.half - std::fabs(a.s)) / 3.f, 0.f, 1.f);
            float lv = a.level * edge * edge;
            float clickW = expmap(hd, 0.003f, 0.00025f);
            a.soft.setFreq(sr, lerpf(1500.f, 12000.f, hd));
            float cutBurst = variant == WOOD ? lerpf(900.f, 3200.f, hd) : lerpf(1500.f, 4500.f, hd);
            a.burstBp.set(sr, cutBurst, 0.9f);
            a.hissBp.set(sr, variant == GRASS ? 4500.f : 3000.f, 0.6f);
            for (int n = 0; n < kBlock; n++) {
                // the step clock
                a.stepTimer -= isr;
                if (a.stepTimer <= 0.f && a.s < a.half) {
                    float jit = 1.f + irregular * 0.22f * rng.gauss() * 0.5f;
                    a.interval = baseInterval / a.paceMul * clampf(jit, 0.7f, 1.3f);
                    a.stepTimer += a.interval;
                    Foot& f = a.foot[a.next];
                    a.next ^= 1;
                    f.on = true;
                    f.x = 0.f;
                    f.inc = 1.f / std::max(1.f, contact * a.interval * sr);
                    float vary = 1.f + irregular * 0.35f * rng.bi();
                    f.amp = vary;
                    f.wH = wH * (1.f + irregular * 0.3f * rng.bi()) * lerpf(0.8f, 1.2f, hd);
                    f.wE = wE;
                    f.wB = wB * (1.f + irregular * 0.3f * rng.bi());
                    f.ballDone = false;
                    // the heel strike
                    float strike = f.wH * f.amp * gw * lv;
                    float cw = clickW * rng.range(0.8f, 1.25f);
                    a.click.fire(sr, cw, strike);
                    a.clScale = 0.25f * cw * sr;
                    a.burst = strike;
                    a.burstDec = std::exp(-6.9f / (lerpf(0.02f, 0.006f, hd) * sr));
                    if (variant == PUDDLES) {
                        a.splashE = strike;
                        a.splashDec = std::exp(-6.9f / (rng.range(0.08f, 0.16f) * sr));
                        a.splashBp.set(sr, rng.range(900.f, 2200.f), 0.8f);
                        // drops thrown up fall back over the next moment
                        int nb = 1 + rng.below(3);
                        for (int k = 0; k < nb && k < kBubbles; k++) {
                            a.bubAt[k] = rng.range(0.02f, 0.3f);
                            a.bubSize[k] = rng.range(0.05f, 0.4f);
                        }
                    }
                    if (lv > 0.05f) bus.event[n] = 1;
                }
                // the force under both feet
                float g = 0.f;
                for (int k = 0; k < 2; k++) {
                    Foot& f = a.foot[k];
                    if (!f.on) continue;
                    float x = f.x;
                    float fg = f.wH * grfPulse(x / 0.4f) + f.wE * grfPulse((x - 0.15f) / 0.5f) +
                               f.wB * grfPulse((x - 0.4f) / 0.6f);
                    g += fg * f.amp;
                    if (!f.ballDone && x >= 0.45f) {
                        f.ballDone = true;
                        // the ball comes down: a smaller tap
                        float tap = f.wB * f.amp * gw * lv * 0.3f;
                        a.click.fire(sr, clickW * 1.5f, tap);
                        a.clScale = 0.25f * clickW * 1.5f * sr;
                        if (variant == PUDDLES && rng.chance(0.6f)) {
                            for (int b = 0; b < kBubbles; b++)
                                if (a.bubAt[b] < 0.f && !a.bub[b].on) { a.bubAt[b] = rng.range(0.05f, 0.2f); a.bubSize[b] = rng.range(0.05f, 0.5f); break; }
                        }
                    }
                    f.x += f.inc;
                    if (f.x >= 1.f) {
                        f.on = false;
                        if (variant == PUDDLES) {
                            // the foot lifts out of the water
                            a.splashE += 0.4f * f.wB * gw * lv;
                            a.splashDec = std::exp(-6.9f / (0.07f * sr));
                        }
                    }
                }
                g *= gw * lv;
                float dg = (g - a.gPrev) * sr / std::max(1.f, stepRate * 2.f); // per half cycle
                a.gPrev = g;

                // the strike through the ground's body, and its contact noise
                float cl = a.soft.lp(a.click.step()); // soft soles round the strike off
                float noise = rng.bi();
                float bn = 0.f;
                if (a.burst > 1e-4f) {
                    bn = a.burstBp.bpNorm(noise) * a.burst;
                    a.burst *= a.burstDec;
                }
                // what rings the ground is the force's change: the pulse's
                // slope, bipolar, so a soft heel thuds and a hard one clicks
                float ex = (cl - a.clPrev) * a.clScale;
                a.clPrev = cl;
                float y = 0.f;
                for (int b = 0; b < a.nBody; b++) y += a.body[b].step(ex);
                static const float bodyLevel[6] = {0.15f, 0.2f, 0.7f, 0.3f, 0.25f, 0.25f};
                y *= bodyLevel[variant];
                float out = 0.f;
                switch (variant) {
                case ASPHALT: {
                    // grit under the sole, a scrape on the toe-off
                    a.grainAcc += g * 25.f * (0.5f + irregular) * isr;
                    while (a.grainAcc >= 1.f) {
                        a.grainAcc -= 1.f + rng.uni();
                        grainFire(ctx, a, rng.range(3000.f, 9000.f), 0.0008f, rng.range(0.1f, 0.3f));
                    }
                    float scrape = std::max(0.f, -dg - 0.3f) * (0.02f + 0.1f * irregular);
                    out = y + bn * 2.f * (0.4f + hd) + ex * 0.25f * hd + a.hissBp.bp(noise) * scrape;
                    break;
                }
                case GRAVEL: {
                    // the book's crunch: density and pitch follow the force;
                    // the stones shift mostly while it is still growing
                    float rate = (std::max(0.f, dg) * 1500.f + g * 120.f) * std::sqrt(weightMul);
                    a.grainAcc += rate * isr * (1.f + 0.6f * rng.bi());
                    while (a.grainAcc >= 1.f) {
                        a.grainAcc -= 1.f;
                        float hz = clampf(900.f + 3500.f * g * rng.range(0.4f, 1.6f), 500.f, 9000.f);
                        grainFire(ctx, a, hz, rng.range(0.0015f, 0.006f), rng.range(0.2f, 1.f) * (0.5f + std::fabs(dg)));
                    }
                    out = y + bn * 0.3f;
                    break;
                }
                case WOOD:
                    out = y + bn * (0.4f + 1.2f * hd) + ex * 0.3f * hd;
                    break;
                case GRASS: {
                    a.grainAcc += (std::max(0.f, dg) * 1800.f + g * 150.f) * isr;
                    while (a.grainAcc >= 1.f) {
                        a.grainAcc -= 1.f + rng.uni();
                        grainFire(ctx, a, rng.range(2500.f, 8000.f), 0.0007f, rng.range(0.05f, 0.25f));
                    }
                    float swish = a.hissBp.bp(noise) * (g * 0.03f + std::fabs(dg) * 0.25f);
                    out = y + swish + bn * 0.1f;
                    break;
                }
                case SNOW: {
                    // crunch while it packs down
                    float pack = std::max(0.f, dg);
                    a.grainAcc += (pack * 900.f + g * 25.f) * isr;
                    while (a.grainAcc >= 1.f) {
                        a.grainAcc -= 1.f;
                        grainFire(ctx, a, rng.range(400.f, 2600.f), rng.range(0.002f, 0.006f), rng.range(0.3f, 1.f));
                    }
                    // the squeak: stick-slip while the load is high
                    float sq = 0.f;
                    if (pack > 0.25f && g > 0.5f * gw) {
                        a.squeakTimer -= isr;
                        if (a.squeakTimer <= 0.f) {
                            a.squeakTimer = lerpf(0.009f, 0.003f, clampf(g / (gw * 1.2f), 0.f, 1.f)) * rng.range(0.85f, 1.3f);
                            a.squeakE = 1.f;
                            a.squeakBp.set(sr, rng.range(1000.f, 1400.f), 10.f);
                        }
                    }
                    if (a.squeakE > 1e-3f) {
                        sq = a.squeakBp.step(a.squeakE * noise) * 6.f;
                        a.squeakE *= 0.9f;
                    } else {
                        sq = a.squeakBp.step(0.f) * 6.f;
                    }
                    out = y + sq * 0.8f * g + bn * 0.08f;
                    break;
                }
                case PUDDLES: {
                    float sp = 0.f;
                    if (a.splashE > 1e-4f) {
                        sp = a.splashBp.bpNorm(noise) * a.splashE;
                        a.splashE *= a.splashDec;
                    }
                    float bb = 0.f;
                    for (int k = 0; k < kBubbles; k++) {
                        if (a.bubAt[k] >= 0.f) {
                            a.bubAt[k] -= isr;
                            if (a.bubAt[k] < 0.f) a.bub[k].fire(sr, a.bubSize[k], rng.range(0.1f, 0.3f) * lv * gw, rng.range(0.8f, 2.2f));
                        }
                        if (a.bub[k].on) bb += a.bub[k].tick(sr);
                    }
                    out = y + sp * 1.4f + bb + bn * 0.15f;
                    break;
                }
                }
                // the grains
                for (int k = 0; k < kGrains; k++) {
                    FootGrain& gr = a.grain[k];
                    if (!gr.on) continue;
                    out += gr.m.step(gr.kick) * lv * 3.f;
                    gr.kick = 0.f;
                    if (--gr.life <= 0) gr.on = false;
                }
                // the sharpest strikes rounded off, so a step a metre away
                // does not stand a whole street above the rest
                static const float ceiling[6] = {1.2f, 6.f, 4.f, 1.8f, 3.6f, 3.6f};
                a.spot.put(softLimit(out, ceiling[variant]), bus, n);
            }
        }
    }
};

} // namespace locus
