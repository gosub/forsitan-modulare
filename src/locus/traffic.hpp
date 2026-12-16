// locus - Traffic, after Farnell chapter 45.
//
// A road seen from the kerb: vehicles come in along their lanes, pass and
// go, each one a moving source (mover.hpp: Doppler, level, air, the ground).
// A vehicle is the book's list of sources cut down to what carries at a
// distance:
//   engine  one phasor at the firing rate (rpm / 60 x cylinders / 2); each
//           firing a 1 / (1 + w q^2) pulse, narrow at low revs and wider as
//           they rise (the book's way to keep a fast engine from turning
//           harsh), each cylinder its own strength and every firing a little
//           jitter, so the engine has the half-orders of a real one. The
//           pulses, roughened by combustion noise, ring three exhaust
//           formants and are overdriven and lowpassed as the pipe and the
//           silencer do. Revs follow a gear model through a lowpass (the
//           book's inertia): cruising, pulling away through the gears, or
//           coasting with the throttle shut.
//   tyres   pink noise through a band near 1 kHz over a low road rumble,
//           rising with speed^1.6; on a wet road a high spray hiss and a
//           swish join it.
//   extras  a horn now and then in town, a truck's air brakes when it slows.
// Cars, trucks (six-cylinder diesels, low and knocking) and motorbikes (two
// cylinders, high revs, a bright rasping pipe) in a proportion the mix knob
// sets. Under the passing vehicles a bed of the further traffic, in
// proportion to the density: a low roar, and on the ring road the tyre noise
// of a whole carriageway.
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
        // the engine
        int cyl = 4, idx = 0;
        float cylAmp[6];
        float rpm = 2000.f, rpmS = 2000.f, rpmLo = 1500.f, rpmHi = 3000.f, load = 0.5f;
        float phase = 0.f, phaseInc = 0.f, fireAmp = 1.f, w = 100.f, base = 0.f;
        float drive = 2.f, grit = 0.2f, engK = 0.3f, tyreK = 0.5f;
        float fm[3], fa[3];
        Svf form[3];
        OnePole muffler;
        float mufHz = 1000.f;
        // the tyres
        Pink pink;
        Svf tyreBand, wetHi, wetSwish;
        OnePole rumble;
        float tyreG = 0.f, wetG = 0.f, engG = 0.f;
        // the horn and the brakes
        float hornX = 1e9f, hornLeft = 0.f, hornGap = 0.f, hornPh1 = 0.f, hornPh2 = 0.f;
        float hornF1 = 400.f, hornF2 = 500.f;
        int beeps = 0;
        OnePole hornLp;
        float hissX = 1e9f, hiss = 0.f, hissDec = 0.f;
        Svf hissBand;
        float weight() const { return mv.weight(); }
    };
    static const int kMax = 10;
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
        static const float first[3] = {35.f, 90.f, 140.f};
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

    float cruiseRpm(const Vehicle& q) const {
        static const float lo[3] = {1700.f, 1200.f, 3500.f}, hi[3] = {2700.f, 1700.f, 6000.f};
        return lerpf(lo[q.type], hi[q.type], speed) * q.rpmK;
    }

    Vehicle* freeSlot(int cap) {
        cap = std::min(cap, kMax);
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

        // the engine, per type
        static const float fmCar[3] = {130.f, 420.f, 1150.f}, faCar[3] = {1.f, 0.7f, 0.35f};
        static const float fmTruck[3] = {75.f, 260.f, 720.f}, faTruck[3] = {1.f, 0.8f, 0.5f};
        static const float fmBike[3] = {180.f, 650.f, 1900.f}, faBike[3] = {0.8f, 1.f, 0.7f};
        const float* fm = q.type == TRUCK ? fmTruck : (q.type == BIKE ? fmBike : fmCar);
        const float* fa = q.type == TRUCK ? faTruck : (q.type == BIKE ? faBike : faCar);
        float tone = rng.range(0.85f, 1.18f);
        for (int k = 0; k < 3; k++) {
            q.fm[k] = fm[k] * tone * rng.range(0.93f, 1.07f);
            q.fa[k] = fa[k] * rng.range(0.8f, 1.2f);
            q.form[k].reset();
        }
        if (q.type == CAR) {
            q.cyl = 4; q.rpmLo = 1300.f; q.rpmHi = 3400.f;
            q.drive = 2.f; q.grit = 0.25f;
            q.engK = 0.32f; q.tyreK = 0.55f; q.mufHz = 900.f;
        } else if (q.type == TRUCK) {
            q.cyl = 6; q.rpmLo = 1000.f; q.rpmHi = 2000.f;
            q.drive = 3.f; q.grit = 0.8f;
            q.engK = 0.75f; q.tyreK = 0.9f; q.mufHz = 700.f;
        } else {
            q.cyl = 2; q.rpmLo = 2500.f; q.rpmHi = 8000.f;
            q.drive = 4.f; q.grit = 0.35f;
            q.engK = 0.6f; q.tyreK = 0.15f; q.mufHz = 2600.f;
        }
        q.rpmK = rng.range(0.9f, 1.1f);
        q.rpm = cruiseRpm(q);
        q.rpmS = q.rpm;
        for (int k = 0; k < 6; k++) q.cylAmp[k] = rng.range(0.75f, 1.f);
        if (q.type == BIKE) q.cylAmp[1] *= 0.6f;
        q.idx = 0; q.phase = rng.uni(); q.fireAmp = 1.f;
        q.muffler.reset();
        // how it is driven: in town some pull away and some coast
        float m = rng.uni();
        if (variant == URBAN) q.mode = m < 0.4f ? PULL : (m < 0.6f ? COAST : CRUISE);
        else if (variant == RING) q.mode = m < 0.1f ? PULL : CRUISE;
        else q.mode = m < 0.15f ? PULL : (m < 0.3f ? COAST : CRUISE);
        q.gear = 0;
        if (q.mode == PULL) q.rpm = q.rpmLo * rng.range(0.9f, 1.2f);
        // the tyres
        q.pink = Pink();
        q.tyreBand.reset(); q.wetHi.reset(); q.wetSwish.reset(); q.rumble.reset();
        q.tyreBand.set(sr, (q.type == TRUCK ? 700.f : 1000.f) * rng.range(0.85f, 1.15f), 0.9f);
        q.wetHi.set(sr, 3500.f, 0.6f);
        q.wetSwish.set(sr, 1600.f, 0.8f);
        q.rumble.setFreq(sr, q.type == TRUCK ? 120.f : 180.f);
        // a horn, now and then in town
        q.hornX = 1e9f; q.beeps = 0; q.hornLeft = 0.f; q.hornGap = 0.f; q.hornPh1 = q.hornPh2 = 0.f;
        q.hornLp.reset(); q.hornLp.setFreq(sr, 2500.f);
        if (variant == URBAN && rng.chance(0.035f)) {
            q.hornX = rng.range(-30.f, 5.f);
            q.beeps = 1 + rng.below(2);
            q.hornF1 = rng.range(380.f, 460.f);
            q.hornF2 = q.hornF1 * rng.range(1.2f, 1.27f);
        }
        q.hissX = 1e9f; q.hiss = 0.f;
        q.hissBand.reset(); q.hissBand.set(sr, 4000.f, 0.7f);
        if (q.type == TRUCK && q.mode == COAST && rng.chance(0.5f)) q.hissX = rng.range(-10.f, 20.f);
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
            q.rpmS += (1.f - std::exp(-dtB / 0.09f)) * (q.rpm - q.rpmS);
            float pitch = q.mv.pitch;
            float fire = q.rpmS / 60.f * q.cyl * 0.5f * pitch;
            float rn = clampf((q.rpmS - 700.f) / 6000.f, 0.f, 1.f);
            float frac = 0.09f + 0.22f * rn;
            q.w = 4.f / (frac * frac);
            q.base = 1.f / (1.f + 0.25f * q.w);
            q.phaseInc = fire / sr;
            for (int k = 0; k < 3; k++) q.form[k].set(sr, q.fm[k] * pitch * (0.8f + 0.4f * rn), 3.5f - k);
            q.muffler.setFreq(sr, q.mufHz * pitch * (0.7f + 0.6f * q.load));
            float vRel = q.v / 14.f;
            q.engG = q.engK * (0.35f + 0.65f * q.load) * (0.6f + 0.8f * rn) * (variant == URBAN ? 1.8f : 1.f);
            q.tyreG = q.tyreK * std::pow(vRel, 1.6f) * (1.f - 0.4f * wetness);
            q.wetG = wetness * std::pow(vRel, 1.3f) * (q.type == BIKE ? 0.4f : 1.f) * 1.4f;

            // horn and brakes are triggered where the vehicle is
            float xs = q.mv.x * q.dir;
            if (q.beeps > 0 && xs > q.hornX && q.hornLeft <= 0.f && q.hornGap <= 0.f) {
                q.hornLeft = rng.range(0.18f, 0.5f);
                q.beeps--;
                q.hornGap = q.hornLeft + rng.range(0.12f, 0.25f);
            }
            if (q.hornGap > 0.f) q.hornGap -= dtB;
            if (xs > q.hissX) {
                q.hissX = 1e9f;
                q.hiss = 1.f;
                q.hissDec = std::exp(-6.9f / (rng.range(0.5f, 0.9f) * sr));
            }

            // fade in from the far end, out at the other
            float edge = clampf((q.end - std::fabs(q.mv.x)) / (0.25f * q.end), 0.f, 1.f);
            float fade = edge * std::min(1.f, q.age / 0.3f);
            q.mv.update(ctx, 6.f, 2500.f, fade, 0.5f);
            if (q.mv.crossed) bus.event[q.mv.crossAt] = 1;

            float hInc1 = q.hornF1 * pitch / sr, hInc2 = q.hornF2 * pitch / sr;
            for (int n = 0; n < kBlock; n++) {
                float white = rng.bi();
                // engine
                q.phase += q.phaseInc;
                if (q.phase >= 1.f) {
                    q.phase -= 1.f;
                    q.idx = (q.idx + 1) % q.cyl;
                    q.fireAmp = q.cylAmp[q.idx] * (1.f + 0.12f * rng.gauss() * (0.5f + q.grit));
                }
                float qq = q.phase - 0.5f;
                float p = (1.f / (1.f + q.w * qq * qq) - q.base) * q.fireAmp;
                float exc = p * (1.f + q.grit * white);
                float ex = exc * 0.3f;
                for (int k = 0; k < 3; k++) ex += q.form[k].bpNorm(exc) * q.fa[k];
                ex *= q.drive;
                ex = ex / (1.f + std::fabs(ex));
                float eng = q.muffler.lp(ex) * q.engG;
                // tyres
                float pk = q.pink.step(white);
                float ty = (q.tyreBand.bp(pk) * 1.4f + q.rumble.lp(pk) * 0.8f) * q.tyreG;
                float wt = 0.f;
                if (q.wetG > 1e-4f) wt = (q.wetHi.hp(white) * 0.35f + q.wetSwish.bp(pk) * 0.8f) * q.wetG;
                // horn: two detuned buzzy tones
                float hn = 0.f;
                if (q.hornLeft > 0.f) {
                    q.hornLeft -= 1.f / sr;
                    q.hornPh1 += hInc1; q.hornPh1 -= (float)(int)q.hornPh1;
                    q.hornPh2 += hInc2; q.hornPh2 -= (float)(int)q.hornPh2;
                    float sq = (q.hornPh1 < 0.5f ? 1.f : -1.f) + (q.hornPh2 < 0.5f ? 0.8f : -0.8f);
                    hn = q.hornLp.lp(sq) * 0.45f * std::min(1.f, q.hornLeft * 200.f);
                } else if (q.hornLp.y != 0.f) {
                    hn = q.hornLp.lp(0.f) * 0.45f;
                    if (std::fabs(q.hornLp.y) < 1e-7f) q.hornLp.y = 0.f;
                }
                float hs = 0.f;
                if (q.hiss > 1e-4f) {
                    q.hiss *= q.hissDec;
                    hs = q.hissBand.bp(white) * q.hiss * 0.5f;
                }
                q.mv.put(eng + ty + wt + hn + hs, bus, n);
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
