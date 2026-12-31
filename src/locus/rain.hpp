// locus - Rain: drops of real sizes falling at their real speeds onto a
// surface that answers in its own way. Farnell's rain patches (Designing
// Sound ch. 38) were ported first and their impacts did not sound like
// rain; this is built from the physics of rain and of what it hits, and
// calibrated against field recordings (rain on leaves, on a metal roof, on
// a tent, on canvas, in a garden: Wikimedia Commons, used for measurement
// only).
//
// The drops. Their diameters follow Marshall and Palmer's distribution,
// N(D) = N0 e^(-Lambda D) with Lambda = 4.1 R^-0.21 per mm for a rain rate R
// in mm/h, so heavier rain has more drops and bigger ones. A drop falls at
// its terminal speed, v = 9.65 - 10.3 e^(-0.6 D) m/s (Atlas, Srivastava and
// Sekhon), and lands with a pressure pulse as long as the drop takes to
// flatten, D / v (a third of a millisecond for a 2 mm drop), as loud as the
// square root of its energy, D^1.5 v. Three layers of drops, as rain is
// heard: the near ones, each heard as itself; a wider ring further off,
// quieter and denser (PATTER sets how many); and everything beyond, too
// many to tell apart, as a bed of noise shaped like the surface (WASH).
//
// The surfaces. Each impact is the pulse and a short burst of splash noise,
// then what the surface makes of it:
//   Leaves      every drop hits a leaf: three heavily damped modes, a leaf
//               of its own among thirty-two, high and short (a leaf rings
//               for a few ms, between 2.5 and 18 kHz). Water gathers on the
//               canopy and falls again as fewer, bigger drops onto lower
//               leaves, duller.
//   Metal roof  a sharp tick where the drop lands, and the sheet: a bank of
//               modes shared by every drop on its side of the roof, ringing
//               a tenth of a second and more, so a roof drums.
//   Asphalt     a hard tick and splash noise, then the splash's own
//               droplets landing a few ms later, and on the wet film now
//               and then a tiny high bubble.
//   Glass       from inside: the pane's modes, shared, around 1 kHz as in
//               recordings of rain on windows, each drop waking them by
//               where it lands, so no two knocks ring alike; and the rain
//               outside heard through the glass, dull.
//   Puddles     a drop into water, as van den Doel models it: drops of 0.8
//               to 1.1 mm trap a bubble almost every time (regular
//               entrainment, the high whistle near 13 kHz that marks rain on
//               water), drops over 2.2 mm sometimes trap a big one, the
//               rising plink; the rest only splash.
//   Tent        from inside: the fabric's low modes, shared and damped, so
//               every drop is a dull pat and heavy rain a drumming.
// WIND moves gusts over the rain: the rates and the bed swell together.
#pragma once

#include "engine.hpp"
#include "gens.hpp"
#include "liquid.hpp"

namespace locus {

struct Rain : Engine {
    // one drop's impact on a surface
    struct Hit {
        bool on = false;
        int zone = 0;
        int n = 0, len = 1;   // the pulse: one cycle of a sine over len samples
        float amp = 0.f;
        NoiseBurst splash;
        Mode mode[3];
        int nm = 0;
        float direct = 1.f;   // how much of the bare impact is heard
        int life = 0;         // samples left
        float w = 0.f, prev = 0.f;
        float weight() const { return w * life; }
        float step(Rng& rng) {
            float x = 0.f;
            if (n < len) { x = amp * std::sin(kTwoPi * (n + 0.5f) / len); n++; }
            x += splash.step(rng);
            float y = direct * x;
            // a two-pole mode passes too much near DC: it is driven by the
            // pulse's slope, as a surface radiates its velocity
            float dx = (x - prev) * 2.f;
            prev = x;
            for (int k = 0; k < nm; k++) y += mode[k].step(dx);
            if (--life <= 0) on = false;
            return y;
        }
    };
    // a splash droplet still in the air
    struct Later {
        bool on = false;
        int wait = 0, zone = 0;
        float amp = 0.f;
        float weight() const { return amp; }
    };
    // a place drops land, one Spot each
    struct Zone {
        Spot spot;
        float az = 0.f, dist = 1.f;
        float acc = 0.f;
    };

    const char* name() const override { return "Rain"; }
    const char* family() const override { return "Fluids"; }
    const char* amountLabel() const override { return "intensity"; }
    const char* paramLabel(int i) const override {
        static const char* l[4] = {"drop", "wash", "patter", "wind"};
        return l[i];
    }
    int variantCount() const override { return 6; }
    const char* variantName(int v) const override {
        static const char* n[6] = {"Leaves", "Metal roof", "Asphalt", "Glass", "Puddles", "Tent"};
        return n[v];
    }
    float trim() const override {
        // between 0.3 V RMS at the defaults and the peaks with every knob up
        static const float t[6] = {4.2f, 5.2f, 3.6f, 5.f, 3.f, 3.9f};
        return t[variant];
    }
    enum { LEAVES, METAL, ASPHALT, GLASS, PUDDLES, TENT };
    enum { kZones = 8, kNear = 4, kHits = 64, kLater = 32, kBub = 32, kLeaves = 32, kSheet = 24 };

    Zone zone[kZones];
    Pool<Hit, kHits> hits;
    Pool<Later, kLater> later;
    Pool<VdBubble, kBub> bubs;
    // the shared surface: one bank of modes per side, each with its place
    Mode sheet[2][kSheet];
    int nSheet = 0;
    float sheetIn[2] = {0.f, 0.f}, sheetPrev[2] = {0.f, 0.f};
    // the pane takes each blow mode by mode
    float paneIn[2][kSheet], panePrev[2][kSheet];
    Spot sheetSpot[2];
    // the leaves: three modes each, fixed per seed
    float leafHz[kLeaves][3], leafDecay[kLeaves];
    // the bed
    Bed bed;
    Pink pinkL, pinkR;
    Svf bedHpL, bedHpR, bedLpL, bedLpR;
    float bedHp = 300.f, bedLp = 6000.f;
    Walk gust;

    int variant = LEAVES;
    float sr = 48000.f, isr = 1.f / 48000.f;
    float intensity = 0.5f, dropK = 1.f, wash = 0.5f, patter = 0.5f, wind = 0.5f;
    float nearT = 0.f, midT = 0.f, canopyT = 0.f;
    float lambda = 2.f;
    float level = 1.f; // heavier rain is louder, but not by as much as it has drops

    static float oct(float t, float span) { return std::exp2((t - 0.5f) * span); }
    // terminal speed of a drop of diameter d mm, m/s
    static float speed(float d) { return std::max(0.5f, 9.65f - 10.3f * std::exp(-0.6f * d)); }

    void reset(Context& ctx, int var) override {
        variant = var;
        sr = ctx.sr;
        isr = 1.f / sr;
        Rng& rng = *ctx.rng;
        hits.clear(); later.clear(); bubs.clear();
        for (int i = 0; i < kZones; i++) {
            Zone& z = zone[i];
            z.spot.reset();
            z.acc = 0.f;
            // near zones across the field, the ring further off in between
            float slot = i < kNear ? (i + 0.5f) / kNear : (i - kNear + 0.25f) / kNear;
            z.az = clampf(slot * 2.f - 1.f + rng.range(-0.1f, 0.1f), -0.95f, 0.95f);
            z.dist = i < kNear ? rng.range(0.35f, 0.7f) : rng.range(1.2f, 2.2f);
        }
        for (int k = 0; k < kLeaves; k++) {
            float base = expmap(rng.uni(), 2500.f, 10000.f);
            leafHz[k][0] = base;
            leafHz[k][1] = std::min(15000.f, base * rng.range(1.4f, 1.9f));
            leafHz[k][2] = std::min(18000.f, base * rng.range(2.2f, 3.1f));
            leafDecay[k] = rng.range(0.003f, 0.008f);
        }
        // the shared sheet: a roof, a pane, a tent's fabric
        nSheet = var == METAL ? kSheet : var == GLASS ? 20 : var == TENT ? 10 : 0;
        for (int s = 0; s < 2; s++) {
            for (int k = 0; k < kSheet; k++) {
                Mode& m = sheet[s][k];
                m.reset();
                float hz, dec, g;
                if (var == METAL) {
                    hz = expmap(rng.uni(), 350.f, 7500.f);
                    dec = 0.06f + 0.25f * std::sqrt(500.f / hz);
                    g = rng.range(0.3f, 1.f) * std::sqrt(1000.f / hz);
                } else if (var == GLASS) {
                    // one mode in each twentieth of the range, so that no
                    // seed leaves a hole or a cluster
                    hz = expmap((k + rng.uni()) / 20.f, 380.f, 4200.f);
                    dec = 0.14f * std::sqrt(1000.f / hz) * rng.range(0.7f, 1.3f);
                    // the slope that drives it rises with frequency: undone
                    // here, then a hill over 1 kHz
                    float o = std::log2(hz / 1300.f);
                    g = 24.f * (1000.f / hz) * std::exp(-0.3f * o * o) * rng.range(0.6f, 1.f);
                } else {
                    hz = expmap(rng.uni(), 300.f, 1600.f);
                    dec = rng.range(0.008f, 0.03f);
                    g = rng.range(0.4f, 1.f);
                }
                m.set(sr, hz, dec, g);
                paneIn[s][k] = 0.f; panePrev[s][k] = 0.f;
            }
            sheetIn[s] = 0.f; sheetPrev[s] = 0.f;
            sheetSpot[s].reset();
        }
        bed.reset();
        pinkL = Pink(); pinkR = Pink();
        bedHpL.reset(); bedHpR.reset(); bedLpL.reset(); bedLpR.reset();
        // the bed's shape per surface, from the recordings' long spectra
        static const float hp[6] = {200.f, 300.f, 300.f, 120.f, 1000.f, 350.f};
        static const float lp[6] = {8000.f, 5000.f, 6000.f, 1300.f, 9000.f, 1500.f};
        bedHp = hp[var]; bedLp = lp[var];
        gust.x = 0.f; gust.tau = 4.f;
        nearT = rng.uni() * 0.05f; midT = rng.uni() * 0.02f; canopyT = rng.uni() * 0.3f;
    }

    void control(Context& ctx, const Controls& c) override {
        intensity = c.amount;
        dropK = oct(c.p[0], 1.5f);
        wash = c.p[1];
        patter = c.p[2];
        wind = c.p[3];
        // rain rate, 0.5 (drizzle) to 80 mm/h (a downpour)
        float R = expmap(intensity, 0.5f, 80.f);
        lambda = 4.1f * std::pow(R, -0.21f) / dropK;
        level = expmap(intensity, 1.4f, 0.5f);
        Space& sp = *ctx.space;
        for (int i = 0; i < kZones; i++) zone[i].spot.update(sp, zone[i].az, zone[i].dist);
        sheetSpot[0].update(sp, -0.5f, 0.45f);
        sheetSpot[1].update(sp, 0.5f, 0.45f);
        bed.update(sp, 1.6f, 1.f);
        bedHpL.set(sr, bedHp, 0.6f); bedHpR.set(sr, bedHp, 0.6f);
        bedLpL.set(sr, bedLp, 0.6f); bedLpR.set(sr, bedLp, 0.6f);
    }

    // a diameter from Marshall-Palmer, mm
    float diameter(Rng& rng) const {
        float d = rng.expo(1.f / lambda);
        return clampf(d + 0.3f, 0.3f, 6.f);
    }

    Hit* newHit(Context& ctx, int z, int len, float amp, int nm, float direct) {
        Hit* h = hits.grab(ctx.cap(kHits));
        h->on = true;
        h->zone = z;
        h->n = 0;
        h->len = std::max(2, len);
        h->amp = amp;
        h->nm = nm;
        h->direct = direct;
        for (int m = 0; m < 3; m++) h->mode[m].reset();
        h->splash.e = 0.f;
        h->prev = 0.f;
        h->splash.tone.reset();
        h->w = amp;
        return h;
    }

    // a drop lands in zone z at level `lvl` (1 near, less further off)
    void land(Context& ctx, Bus& bus, int n, int z, float lvl, float d) {
        Rng& rng = *ctx.rng;
        float v = speed(d);
        // the square root of the energy is D^1.5 v; heard, the spread is
        // narrower, D v
        float amp = 0.2f * d * v / 9.f * lvl * level;
        float tau = d * 1e-3f / v;
        Hit* h = newHit(ctx, z, (int)(tau * sr), amp, 0, 1.f);
        float life = 0.01f;
        switch (variant) {
        case LEAVES: {
            int k = rng.below(kLeaves);
            h->nm = 3;
            for (int m = 0; m < 3; m++)
                h->mode[m].set(sr, leafHz[k][m] * rng.range(0.97f, 1.03f), leafDecay[k], (m == 0 ? 1.4f : 0.8f) * rng.range(0.5f, 1.f));
            h->direct = 0.4f;
            h->splash.fire(sr, rng.range(0.5f, 1.5f), amp * 0.5f, 2500.f, true);
            life = leafDecay[k] * 1.5f + 0.004f;
        } break;
        case METAL: {
            h->nm = 1;
            h->mode[0].set(sr, rng.range(5000.f, 8000.f), 0.004f, 1.2f);
            h->direct = 0.3f;
            h->splash.fire(sr, rng.range(0.3f, 1.f), amp * 0.3f, 3000.f, true);
            life = 0.012f;
        } break;
        case ASPHALT: {
            h->direct = 0.6f;
            h->splash.fire(sr, rng.range(0.8f, 2.5f), amp * 0.9f, 1200.f, true);
            life = 0.01f;
            // the crown's droplets, landing a moment later
            int k = 1 + rng.below(3);
            for (int j = 0; j < k; j++) {
                Later* l = later.grab(ctx.cap(kLater));
                l->on = true;
                l->wait = (int)(rng.range(0.003f, 0.03f) * sr);
                l->zone = z;
                l->amp = amp * rng.range(0.1f, 0.3f);
            }
            if (rng.chance(0.15f)) {
                VdBubble* b = bubs.grab(ctx.cap(kBub));
                if (!b->fire(sr, rng.range(0.25f, 0.6f), 0.1f, amp * 0.5f, z)) b->on = false;
            }
        } break;
        case GLASS: {
            h->direct = 0.16f;
            h->splash.fire(sr, rng.range(0.3f, 0.8f), amp * 0.16f, 2000.f, true);
            life = 0.006f;
            // where the drop lands is how much of each mode it wakes
            if (z < kNear) {
                float* in = paneIn[zone[z].az > 0.f ? 1 : 0];
                for (int k = 0; k < nSheet; k++) in[k] += amp * rng.bi();
            }
        } break;
        case PUDDLES: {
            h->direct = 0.3f;
            h->splash.fire(sr, rng.range(0.5f, 1.5f), amp * 0.4f, 3000.f, false);
            life = 0.006f;
            float r = 0.f, xi = 0.1f, ba = amp;
            if (d >= 0.8f && d <= 1.1f) {
                // regular entrainment: nearly always, a small bubble
                if (rng.chance(0.9f)) { r = rng.range(0.21f, 0.27f); ba = amp * 1.2f; }
            } else if (d > 2.2f) {
                // irregular: now and then a big one, the plink
                if (rng.chance(0.35f)) { r = rng.range(0.8f, 2.8f); xi = rng.range(0.1f, 0.3f); ba = amp; }
            } else if (rng.chance(0.08f)) {
                r = rng.range(0.3f, 0.8f);
            }
            if (r > 0.f) {
                VdBubble* b = bubs.grab(ctx.cap(kBub));
                int delay = (int)(rng.range(0.002f, 0.012f) * sr);
                if (!b->fire(sr, r, xi, ba, z, delay)) b->on = false;
            }
        } break;
        case TENT: {
            // the fabric yields: the blow lasts several times longer
            h->len = std::max(2, (int)(tau * sr * rng.range(4.f, 8.f)));
            h->direct = 0.3f;
            h->splash.fire(sr, rng.range(2.f, 5.f), amp * 0.4f, 1200.f, false);
            life = 0.01f;
        } break;
        }
        h->life = (int)(life * sr) + h->len;
        // the shared sheet takes the blow on its side, near drops only
        if (nSheet && variant != GLASS && z < kNear) sheetIn[zone[z].az > 0.f ? 1 : 0] += amp * (variant == TENT ? 2.f : 1.f);
        if (lvl > 0.9f && d > 1.3f) bus.event[n] = 1;
    }

    void process(Context& ctx, Bus& bus) override {
        Rng& rng = *ctx.rng;
        float dt = kBlock * isr;
        gust.step(rng, dt);
        float g = std::exp(wind * 1.2f * gust.x);
        // drops per second: near ones heard one by one, the ring further off
        // a roof or a tent is all near: the whole sheet is overhead
        float near = expmap(intensity, 3.f, 100.f) * g * (variant == TENT ? 4.f : variant == METAL ? 3.f : 1.f);
        float mid = near * expmap(patter, 1.f, 40.f);
        float canopy = variant == LEAVES ? near * 0.06f * intensity : 0.f;
        float bedLvl = wash * expmap(intensity, 0.05f, 0.4f) * std::sqrt(g) * level;
        for (int n = 0; n < kBlock; n++) {
            nearT -= isr;
            while (nearT <= 0.f) {
                nearT += rng.expo(1.f / std::max(0.01f, near));
                land(ctx, bus, n, rng.below(kNear), 1.f, diameter(rng));
            }
            midT -= isr;
            while (midT <= 0.f) {
                midT += rng.expo(1.f / std::max(0.01f, mid));
                land(ctx, bus, n, kNear + rng.below(kZones - kNear), 0.35f, diameter(rng));
            }
            if (canopy > 0.f) {
                canopyT -= isr;
                while (canopyT <= 0.f) {
                    canopyT += rng.expo(1.f / std::max(0.01f, canopy));
                    // a big gathered drop onto a lower leaf: duller, lower
                    float a = 0.12f * rng.range(0.6f, 1.f);
                    Hit* h = newHit(ctx, rng.below(kNear), (int)(rng.range(0.0006f, 0.001f) * sr), a, 2, 0.3f);
                    float f = expmap(rng.uni(), 350.f, 1200.f);
                    h->mode[0].set(sr, f, 0.015f, 1.2f);
                    h->mode[1].set(sr, f * rng.range(1.6f, 2.3f), 0.008f, 0.6f);
                    h->splash.fire(sr, 2.f, a * 0.3f, 800.f, false);
                    h->life = (int)(0.03f * sr);
                }
            }
            for (int i = 0; i < kLater; i++) {
                Later& l = later.v[i];
                if (!l.on || --l.wait > 0) continue;
                l.on = false;
                Hit* h = newHit(ctx, l.zone, 2, l.amp, 0, 1.f);
                h->splash.fire(sr, rng.range(0.2f, 0.6f), l.amp, 2500.f, true);
                h->life = (int)(0.003f * sr);
            }
            for (int i = 0; i < kHits; i++) {
                Hit& h = hits.v[i];
                if (h.on) zone[h.zone].acc += h.step(rng);
            }
            for (int i = 0; i < kBub; i++) {
                VdBubble& b = bubs.v[i];
                if (b.on) zone[b.src].acc += b.step();
            }
            for (int i = 0; i < kZones; i++) {
                Zone& z = zone[i];
                z.spot.put(z.acc, bus, n);
                z.acc = 0.f;
            }
            if (nSheet) {
                for (int s = 0; s < 2; s++) {
                    float x = (sheetIn[s] - sheetPrev[s]) * 2.f, y = 0.f;
                    sheetPrev[s] = sheetIn[s];
                    sheetIn[s] = 0.f;
                    if (variant == GLASS) {
                        for (int k = 0; k < nSheet; k++) {
                            y += sheet[s][k].step((paneIn[s][k] - panePrev[s][k]) * 2.f);
                            panePrev[s][k] = paneIn[s][k];
                            paneIn[s][k] = 0.f;
                        }
                    } else {
                        for (int k = 0; k < nSheet; k++) y += sheet[s][k].step(x);
                    }
                    sheetSpot[s].put(y * 0.6f, bus, n);
                }
            }
            if (bedLvl > 1e-5f) {
                float l = bedLpL.lp(bedHpL.hp(pinkL.step(rng.bi()))) * bedLvl;
                float r = bedLpR.lp(bedHpR.hp(pinkR.step(rng.bi()))) * bedLvl;
                bed.put(l, r, bus, n);
            }
        }
        for (int i = 0; i < kBub; i++) if (bubs.v[i].on) bubs.v[i].tidy();
    }
};

} // namespace locus
