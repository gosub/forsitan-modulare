// locus - Traffic: Andy Farnell's car engine (Designing Sound practical
// 22) driven past the kerb.
//
// A road seen from the kerb: vehicles come in along their lanes, pass and
// go, each one a moving source (mover.hpp: Doppler, level, air, the ground).
// What each vehicle sounds like:
//   engine  Farnell's patch, ENGINES/engine003.pd, re-implemented as
//           MvCarEngine in mover.hpp: the four-stroke engine with its fuel
//           jitter, three overtone exciters behind transmission delays, the
//           body's parabolic vibration and the warped circular waveguide of
//           the exhaust. The car is the patch as saved. The truck and the
//           motorbike are the same patch reset, as the book's conclusion
//           suggests ("modifying the number of cylinders could allow
//           motorbikes"): six cylinders, a longer, livelier pipe and harder
//           knocks for the diesel; two cylinders, a short pipe for the bike.
//           The patch's engine-speed slider is driven by the revs: a gear
//           model through the patch's own line~ glide (the book's inertia),
//           cruising, pulling away through the gears, or coasting.
// What is added, the scene, since no patch has it:
//   tyres   the book names them the second loudest source of a moving
//           vehicle but gives no patch: pink noise through a band near
//           1 kHz over a low road rumble, rising with speed^1.6; on a wet
//           road a high spray hiss and a swish join it (the WET knob).
//   bed     under the passing vehicles the further traffic, in proportion
//           to the density: a low roar, and on the ring road the tyre noise
//           of a whole carriageway.
// The horn and the air brakes of the earlier version are gone: no patch.
#pragma once

#include "engine.hpp"
#include "gens.hpp"
#include "mover.hpp"

namespace locus {

struct Traffic : Engine {
    const char* name() const override { return "Traffic"; }
    const char* family() const override { return "City and machines"; }
    const char* amountLabel() const override { return "density"; }
    const char* paramLabel(int i) const override {
        static const char* l[4] = {"speed", "mix", "wet", "lanes"};
        return l[i];
    }
    int variantCount() const override { return 3; }
    const char* variantName(int v) const override {
        static const char* n[3] = {"Urban street", "Ring road", "Country road"};
        return n[v];
    }
    float trim() const override {
        static const float t[3] = {1.1f, 0.72f, 0.9f};
        return t[variant];
    }
    enum { URBAN, RING, COUNTRY };
    enum { CAR, TRUCK, BIKE };
    enum { CRUISE, PULL, COAST };

    struct Vehicle {
        bool on = false;
        Mover mv;
        int type = CAR, mode = CRUISE, gear = 0;
        float dir = 1.f, end = 80.f, v = 10.f, vK = 1.f, rpmK = 1.f, age = 0.f;
        // the engine (engine003.pd)
        MvCarEngine eng;
        float rpm = 2000.f, rpmLo = 1500.f, rpmHi = 3000.f, load = 0.5f;
        float engK = 0.3f, tyreK = 0.5f;
        // the tyres
        Pink pink;
        Svf tyreBand, wetHi, wetSwish;
        OnePole rumble;
        float tyreG = 0.f, wetG = 0.f, engG = 0.f;
        float weight() const { return mv.weight(); }
    };
    enum { kMax = 10 };
    Pool<Vehicle, kMax> cars;

    Bed bed;
    Brown brL, brR;
    Pink pkL, pkR;
    OnePole bedLpL, bedLpR;
    Svf bedBandL, bedBandR;
    Drift swell;

    int variant = 0;
    float density = 0.5f, speed = 0.5f, mix = 0.5f, wet = 0.5f, lanes = 0.5f;
    float wetness = 0.f;
    float timer = 0.f;
    bool started = false;
    int platoon = 0;
    float platoonDir = 1.f;
    int platoonLane = 0;

    // where the near kerb is, how far along the road vehicles are heard
    float kerb() const { static const float k[3] = {2.5f, 14.f, 2.f}; return k[variant]; }
    float reach() const { static const float r[3] = {70.f, 170.f, 320.f}; return r[variant]; }
    int laneCount() const {
        int n = 1 + (int)(lanes * 3.99f);
        return variant == RING ? 2 * n : n;
    }
    // which way a lane runs: the ring road's near half one way, the far half
    // the other; elsewhere the lanes alternate
    float laneDir(int lane, int n) const {
        if (variant == RING) return lane < n / 2 ? 1.f : -1.f;
        return (lane & 1) ? -1.f : 1.f;
    }
    float baseSpeed() const {
        if (variant == URBAN) return expmap(speed, 5.f, 22.f);
        if (variant == RING) return expmap(speed, 15.f, 42.f);
        return expmap(speed, 9.f, 33.f);
    }
    // vehicles a minute
    float rate() const {
        if (variant == URBAN) return expmap(density, 1.5f, 70.f);
        if (variant == RING) return expmap(density, 4.f, 140.f);
        return expmap(density, 0.4f, 14.f);
    }

    void reset(Context& ctx, int var) override {
        variant = var;
        float sr = ctx.sr;
        for (int i = 0; i < kMax; i++) {
            cars.v[i].on = false;
            cars.v[i].mv.reset();
        }
        bed.reset();
        brL = Brown(); brR = Brown();
        pkL = Pink(); pkR = Pink();
        bedLpL.reset(); bedLpR.reset();
        bedLpL.setFreq(sr, 220.f); bedLpR.setFreq(sr, 220.f);
        bedBandL.reset(); bedBandR.reset();
        bedBandL.set(sr, 900.f, 0.6f); bedBandR.set(sr, 900.f, 0.6f);
        swell.set(sr / kBlock, 4.f);
        swell.reset(0.5f);
        platoon = 0;
        started = false;
    }

    // The first block after a reset, once control() has read the knobs:
    // something already on its way, near enough to be heard at once.
    void start(Context& ctx) {
        Rng& rng = *ctx.rng;
        started = true;
        timer = rng.range(1.f, 3.f);
        static const float first[3] = {35.f, 90.f, 35.f};
        int n = laneCount(), lane = rng.below(n);
        spawn(ctx, lane, laneDir(lane, n), first[variant]);
    }

    void control(Context& ctx, const Controls& c) override {
        density = c.amount;
        speed = c.p[0];
        mix = c.p[1];
        wet = c.p[2];
        lanes = c.p[3];
        float wt = clampf((wet - 0.3f) / 0.7f, 0.f, 1.f);
        wetness = wt * std::sqrt(wt);
        bed.update(*ctx.space, variant == RING ? 1.6f : 2.5f, 1.f);
    }

    // engine003.pd's engine-speed slider: 0..1 = 0..30 Hz of the
    // four-stroke cycle, which turns once in two revolutions
    static float engineSpeed(float rpm) { return rpm / 120.f / 30.f; }

    float cruiseRpm(const Vehicle& q) const {
        static const float lo[3] = {1700.f, 1200.f, 3500.f}, hi[3] = {2700.f, 1700.f, 6000.f};
        return lerpf(lo[q.type], hi[q.type], speed) * q.rpmK;
    }

    Vehicle* freeSlot(int cap) {
        cap = std::min<int>(cap, kMax);
        for (int i = 0; i < cap; i++)
            if (!cars.v[i].on) return &cars.v[i];
        return nullptr;
    }

    void spawn(Context& ctx, int lane, float dir, float startDist) {
        Vehicle* p = freeSlot(ctx.cap(kMax));
        if (!p) return;
        Rng& rng = *ctx.rng;
        float sr = ctx.sr;
        Vehicle& q = *p;
        q.on = true;
        q.age = 0.f;
        q.dir = dir;
        q.end = reach();
        // what it is
        float pt = 0.4f * std::pow(mix, 1.7f), pb = 0.3f * std::pow(mix, 1.9f);
        if (variant == RING) { pt *= 1.4f; pb *= 0.6f; }
        if (variant == URBAN) pb *= 1.5f;
        float r = rng.uni();
        q.type = r < pt ? TRUCK : (r < pt + pb ? BIKE : CAR);
        q.vK = rng.range(0.85f, 1.15f) * (q.type == TRUCK ? 0.85f : 1.f);
        q.v = baseSpeed() * q.vK;
        float y = kerb() + 1.75f + 3.5f * lane;
        float h = q.type == TRUCK ? 0.9f : 0.5f;
        q.mv.begin(std::sqrt(y * y + (h - Mover::ears()) * (h - Mover::ears())));
        q.mv.x = -dir * startDist;
        q.mv.y = y;
        q.mv.z = h - Mover::ears();
        q.mv.vx = dir * q.v; q.mv.vy = 0.f; q.mv.vz = 0.f;

        // the engine, per type: engine003.pd as saved for the car
        MvCarSet set;
        if (q.type == CAR) {
            q.rpmLo = 1300.f; q.rpmHi = 3400.f;
            q.engK = 1.f; q.tyreK = 0.55f;
        } else if (q.type == TRUCK) {
            set.cyl = 6;
            set.l1 = 0.45f; set.l2 = 0.7f; set.w1 = 0.55f; set.w2 = 0.4f;
            set.fb = 0.42f; set.warp = 0.8f;
            set.otA[0] = 0.06f; set.otA[1] = 0.17f; set.otA[2] = 0.15f;
            q.rpmLo = 1000.f; q.rpmHi = 2000.f;
            q.engK = 1.6f; q.tyreK = 0.9f;
        } else {
            set.cyl = 2;
            set.l1 = 0.12f; set.l2 = 0.25f; set.w1 = 0.16f; set.w2 = 0.12f;
            set.fb = 0.3f; set.warp = 0.7f;
            q.rpmLo = 2500.f; q.rpmHi = 8000.f;
            q.engK = 1.4f; q.tyreK = 0.15f;
        }
        // no two alike: the pipe and the knocks moved a little
        set.l1 *= rng.range(0.85f, 1.15f); set.l2 = std::min(0.7f, set.l2 * rng.range(0.85f, 1.15f));
        set.w1 *= rng.range(0.85f, 1.15f); set.w2 *= rng.range(0.85f, 1.15f);
        for (int k = 0; k < 3; k++) set.otP[k] = clampf(set.otP[k] + rng.range(-0.1f, 0.1f), 0.05f, 0.95f);
        q.eng.init(sr, set);
        q.rpmK = rng.range(0.9f, 1.1f);
        q.rpm = cruiseRpm(q);
        // how it is driven: in town some pull away and some coast
        float m = rng.uni();
        if (variant == URBAN) q.mode = m < 0.4f ? PULL : (m < 0.6f ? COAST : CRUISE);
        else if (variant == RING) q.mode = m < 0.1f ? PULL : CRUISE;
        else q.mode = m < 0.15f ? PULL : (m < 0.3f ? COAST : CRUISE);
        q.gear = 0;
        if (q.mode == PULL) q.rpm = q.rpmLo * rng.range(0.9f, 1.2f);
        q.eng.setSpeed(engineSpeed(q.rpm), true);
        // the tyres
        q.pink = Pink();
        q.tyreBand.reset(); q.wetHi.reset(); q.wetSwish.reset(); q.rumble.reset();
        q.tyreBand.set(sr, (q.type == TRUCK ? 700.f : 1000.f) * rng.range(0.85f, 1.15f), 0.9f);
        q.wetHi.set(sr, 3500.f, 0.6f);
        q.wetSwish.set(sr, 1600.f, 0.8f);
        q.rumble.setFreq(sr, q.type == TRUCK ? 120.f : 180.f);
    }

    void schedule(Context& ctx) {
        Rng& rng = *ctx.rng;
        int n = laneCount();
        float perMin = rate();
        if (variant == URBAN) {
            // traffic lights let vehicles through in platoons
            if (platoon <= 0) {
                platoon = 1 + rng.below(4);
                platoonLane = rng.below(n);
                platoonDir = laneDir(platoonLane, n);
            }
            spawn(ctx, platoonLane, platoonDir, reach());
            platoon--;
            timer = platoon > 0 ? rng.range(0.9f, 2.2f) : rng.expo(60.f / perMin * 2.5f);
        } else {
            int lane = rng.below(n);
            spawn(ctx, lane, laneDir(lane, n), reach());
            timer = rng.expo(60.f / perMin);
        }
    }

    void process(Context& ctx, Bus& bus) override {
        float sr = ctx.sr;
        Rng& rng = *ctx.rng;
        float dtB = kBlock / sr;

        if (!started) start(ctx);
        timer -= dtB;
        if (timer <= 0.f) schedule(ctx);

        int cap = ctx.cap(kMax);
        for (int i = 0; i < kMax; i++) {
            Vehicle& q = cars.v[i];
            if (!q.on) continue;
            if (i >= cap) { q.on = false; continue; }
            q.age += dtB;
            // the speed knob moves the traffic already on the road
            q.v += (1.f - std::exp(-dtB / 1.5f)) * (baseSpeed() * q.vK - q.v);
            q.mv.vx = q.dir * q.v;
            q.mv.x += q.mv.vx * dtB;
            if (q.mv.x * q.dir > q.end) { q.on = false; continue; }

            // revs and load
            if (q.mode == PULL) {
                // each gear longer than the last, then it settles
                q.rpm += (q.rpmHi - q.rpmLo) * 0.45f / (1.f + 0.7f * q.gear) * dtB;
                q.load = 1.f;
                if (q.rpm > q.rpmHi) {
                    q.rpm = q.rpmLo * 1.15f; // a gear change
                    if (++q.gear >= 4) q.mode = CRUISE;
                }
            } else if (q.mode == COAST) {
                q.rpm = std::max(q.rpmLo * 0.8f, q.rpm - 250.f * dtB);
                q.load = 0.25f;
            } else {
                q.load = 0.55f;
                q.rpm = cruiseRpm(q);
            }
            // the revs into the patch's speed slider; its line~ glides
            q.eng.setSpeed(engineSpeed(q.rpm));
            float pitch = q.mv.pitch;
            float rn = clampf((q.rpm - 700.f) / 6000.f, 0.f, 1.f);
            float vRel = q.v / 14.f;
            q.engG = q.engK * (0.35f + 0.65f * q.load) * (0.6f + 0.8f * rn) * (variant == URBAN ? 1.8f : 1.f) * 0.5f;
            q.tyreG = q.tyreK * std::pow(vRel, 1.6f) * (1.f - 0.4f * wetness);
            q.wetG = wetness * std::pow(vRel, 1.3f) * (q.type == BIKE ? 0.4f : 1.f) * 1.4f;

            // fade in from the far end, out at the other
            float edge = clampf((q.end - std::fabs(q.mv.x)) / (0.25f * q.end), 0.f, 1.f);
            float fade = edge * std::min(1.f, q.age / 0.3f);
            q.mv.update(ctx, 6.f, 2500.f, fade, 0.5f);
            if (q.mv.crossed) bus.event[q.mv.crossAt] = 1;

            for (int n = 0; n < kBlock; n++) {
                float white = rng.bi();
                float eng = q.eng.step(rng.bi(), pitch) * q.engG;
                // tyres
                float pk = q.pink.step(white);
                float ty = (q.tyreBand.bp(pk) * 1.4f + q.rumble.lp(pk) * 0.8f) * q.tyreG;
                float wt = 0.f;
                if (q.wetG > 1e-4f) wt = (q.wetHi.hp(white) * 0.35f + q.wetSwish.bp(pk) * 0.8f) * q.wetG;
                q.mv.put(eng + ty + wt, bus, n);
            }
        }

        // the further traffic
        float sw = swell.tick(sr / kBlock, rng, 5.f);
        float dn = std::pow(density, 1.3f);
        static const float bedLow[3] = {0.2f, 0.5f, 0.06f}, bedTyre[3] = {0.12f, 0.45f, 0.02f};
        float gl = bedLow[variant] * dn * (0.7f + 0.6f * sw);
        float gt = bedTyre[variant] * dn * (0.7f + 0.6f * sw) * (0.6f + 0.8f * speed) * (1.f + wetness);
        for (int n = 0; n < kBlock; n++) {
            float a = rng.bi(), b = rng.bi();
            float l = bedLpL.lp(brL.step(a)) * gl + bedBandL.bp(pkL.step(a)) * gt;
            float r = bedLpR.lp(brR.step(b)) * gl + bedBandR.bp(pkR.step(b)) * gt;
            bed.put(l, r, bus, n);
        }
    }
};

} // namespace locus
