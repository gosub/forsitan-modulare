// locus - Aircraft, after Farnell chapters 46 (propellers), 47 (the jet)
// and 48 (the helicopter).
//
// Aircraft cross the sky on straight lines at an altitude, each a moving
// source (mover.hpp): Doppler, the long fall of the top end with distance,
// and the ground reflection, whose comb sweeps up as the plane comes over
// and down as it goes (the book's phasing on approach). What each sounds
// like also depends on where it is seen from:
//   Jet         the book's two models. A forced flame: noise through a fixed
//               middle band, a gentle filter over the bottom range against a
//               fixed highpass, then gain by the square of the thrust into a
//               hard clip and a lowpass that opens with the thrust, from a
//               low hiss to a ripping roar, with crackle at full power. And
//               the turbine: separate partials (fig. 47.3) that shift
//               linearly with the shaft speed, two engines beating. The
//               whine is thrown forward, so it leads the approach; the roar
//               peaks behind, about 140 degrees off the nose.
//   Propeller   a flat-four piston engine (chapter 45's firing pulses
//               through short-stack formants) driving a propeller: blade
//               pulses 1 / (1 + k x^2) with noise riding on them, through
//               the book's fast-blade trick, a short delay swung once a
//               revolution; loudest in the plane of the disc.
//   Helicopter  the main rotor as the book builds it: a skewed triangle bent
//               into a pulse, which ranges from a soft whoosh (symmetric) to
//               a slap (steep fall); the fall is what rings the blades'
//               modes (f, 2.6f, 5.9f near 130 Hz). Edge noise swept by the
//               pulse, a low throb, a tail rotor four to five times faster,
//               the gearbox whine (1.5, 2 and 10 times the engine) and the
//               downwash. Seen far off, near the rotor's plane, it chops;
//               about 30 degrees below the plane it slaps; underneath it is
//               downwash and engine; behind, the tail rotor.
// Air sets how much the atmosphere takes: absorption, and the slow waxing
// and waning of a distant source carried on moving air.
#pragma once

#include "engine.hpp"
#include "gens.hpp"
#include "mover.hpp"

namespace locus {

struct Aircraft : Engine {
    const char* name() const override { return "Aircraft"; }
    const char* family() const override { return "City and machines"; }
    const char* amountLabel() const override { return "rate"; }
    const char* paramLabel(int i) const override {
        static const char* l[4] = {"altitude", "speed", "thrust", "air"};
        return l[i];
    }
    int variantCount() const override { return 3; }
    const char* variantName(int v) const override {
        static const char* n[3] = {"Jet", "Propeller", "Helicopter"};
        return n[v];
    }
    float trim() const override {
        static const float t[3] = {0.47f, 1.5f, 0.27f};
        return t[variant];
    }
    enum { JET, PROP, HELI };

    struct Craft {
        bool on = false;
        Mover mv;
        float dir = 1.f, h = 1000.f, end = 3000.f, v = 100.f, age = 0.f, thrust = 0.5f, ref = 1.f;
        float hK = 1.f, vK = 1.f, thK = 0.f; // this one's own altitude, speed and thrust against the knobs
        Drift scint;
        // jet
        Svf jMid, jLow, jHigh, jOut;
        Brown brown;
        OnePole rumble;
        float ph[6], amp[6], hz[6];
        float beatPh = 0.f, beatHz = 1.f;
        float roarG = 0.f, whineG = 0.f, rumbleG = 0.f, crackP = 0.f;
        // propeller
        int blades = 2, idx = 0;
        float rpm = 2400.f, rpmK = 1.f, firePh = 0.f, fireAmp = 1.f, crankPh = 0.f, propPh = 0.f;
        float cylAmp[4];
        Svf form[3], propNoise;
        OnePole muffler;
        Ring<1024> chop;
        float chopD = 10.f, engG = 0.f, propG = 0.f;
        // helicopter
        float rotorPh = 0.f, fb = 11.f, skew = 0.6f, tailPh = 0.f, tailHz = 50.f, pPrev = 0.f;
        Mode blade[3];
        Svf edge, throb, tailBand, wash, hiss;
        OnePole slapHp;
        float gearPh[3], gearHz = 100.f;
        float chopG = 0.f, slapG = 0.f, tailG = 0.f, gearG = 0.f, washG = 0.f;
        float weight() const { return mv.weight(); }
    };
    static const int kMax = 4;
    Craft crafts[kMax];

    int variant = 0;
    float rate = 0.5f, altitude = 0.5f, speed = 0.5f, thrust = 0.5f, air = 0.5f;
    float timer = 0.f;
    bool started = false;

    // the default altitude of each kind, where the level is set
    float h0() const { static const float h[3] = {1285.f, 387.f, 212.f}; return h[variant]; }
    float height() const {
        if (variant == JET) return expmap(altitude, 150.f, 11000.f);
        if (variant == PROP) return expmap(altitude, 60.f, 2500.f);
        return expmap(altitude, 30.f, 1500.f);
    }
    float cruise() const {
        if (variant == JET) return expmap(speed, 70.f, 260.f);
        if (variant == PROP) return expmap(speed, 35.f, 90.f);
        return expmap(speed, 8.f, 80.f);
    }
    float perMinute() const { return expmap(rate, 0.08f, 3.f); }

    void reset(Context&, int var) override {
        variant = var;
        for (int i = 0; i < kMax; i++) {
            crafts[i].on = false;
            crafts[i].mv.reset();
        }
        started = false;
    }

    // The first block after a reset, once control() has read the knobs: one
    // already coming, some seconds from overhead.
    void start(Context& ctx) {
        Rng& rng = *ctx.rng;
        started = true;
        timer = rng.expo(60.f / perMinute()) + 10.f;
        float dir = rng.chance(0.5f) ? 1.f : -1.f;
        spawn(ctx, dir, std::max(cruise() * 9.f, 150.f));
    }

    void control(Context&, const Controls& c) override {
        rate = c.amount;
        altitude = c.p[0];
        speed = c.p[1];
        thrust = c.p[2];
        air = c.p[3];
    }

    void spawn(Context& ctx, float dir, float startDist) {
        Craft* p = nullptr;
        int cap = ctx.cap(kMax);
        for (int i = 0; i < cap; i++) if (!crafts[i].on) { p = &crafts[i]; break; }
        if (!p) return;
        Rng& rng = *ctx.rng;
        float sr = ctx.sr;
        Craft& a = *p;
        a.on = true;
        a.age = 0.f;
        a.dir = dir;
        a.hK = rng.range(0.8f, 1.2f);
        a.vK = rng.range(0.85f, 1.15f);
        a.thK = rng.range(-0.08f, 0.08f);
        a.h = height() * a.hK;
        a.v = cruise() * a.vK;
        a.thrust = clampf(thrust + a.thK, 0.f, 1.f);
        float y = rng.range(0.f, 0.7f) * a.h + 20.f;
        float z = a.h - Mover::ears();
        static const float endK[3] = {3.5f, 5.f, 6.f};
        a.end = clampf(endK[variant] * a.h, 1000.f, 30000.f);
        if (startDist <= 0.f) startDist = a.end; // a new arrival, from the far end
        a.end = std::max(a.end, startDist * 1.2f);
        // level set at the default altitude; higher ones fall off softly
        a.ref = std::pow(h0(), 0.4f) * std::pow(a.h, 0.6f);
        a.mv.begin(std::sqrt(y * y + z * z));
        a.mv.x = -dir * startDist; a.mv.y = y; a.mv.z = z;
        a.mv.vx = dir * a.v; a.mv.vy = 0.f; a.mv.vz = 0.f;
        a.scint.set(sr / kBlock, 0.7f);
        a.scint.reset(0.5f);

        if (variant == JET) {
            a.jMid.reset(); a.jLow.reset(); a.jHigh.reset(); a.jOut.reset();
            a.jMid.set(sr, 2000.f, 0.35f);
            a.jHigh.set(sr, 120.f, 0.7f);
            a.brown = Brown();
            a.rumble.reset(); a.rumble.setFreq(sr, 90.f);
            // fig. 47.3's strongest partials, the 739 Hz one the loudest
            static const float f[6] = {448.f, 739.f, 1220.f, 1641.f, 2464.f, 5464.f};
            static const float g[6] = {0.25f, 1.f, 0.28f, 0.33f, 0.35f, 0.63f};
            float k = rng.range(0.9f, 1.1f);
            for (int i = 0; i < 6; i++) { a.hz[i] = f[i] * k; a.amp[i] = g[i]; a.ph[i] = rng.uni(); }
            a.beatPh = 0.f;
            a.beatHz = rng.range(0.4f, 1.5f);
        } else if (variant == PROP) {
            a.blades = rng.chance(0.6f) ? 2 : 3;
            a.rpmK = rng.range(0.96f, 1.04f);
            a.firePh = rng.uni(); a.crankPh = 0.f; a.propPh = rng.uni(); a.idx = 0; a.fireAmp = 1.f;
            for (int i = 0; i < 4; i++) a.cylAmp[i] = rng.range(0.75f, 1.f);
            static const float fm[3] = {180.f, 520.f, 1500.f};
            for (int i = 0; i < 3; i++) { a.form[i].reset(); a.form[i].set(sr, fm[i] * rng.range(0.9f, 1.1f), 3.f - i); }
            a.propNoise.reset(); a.propNoise.set(sr, 700.f, 1.f);
            a.muffler.reset(); a.muffler.setFreq(sr, 1800.f);
            a.chop.clear();
            a.chopD = 0.0004f * sr;
        } else {
            bool four = rng.chance(0.5f);
            a.fb = four ? rng.range(17.f, 21.f) : rng.range(10.f, 12.f);
            a.tailHz = a.fb * rng.range(4.f, 5.5f) * (four ? 0.6f : 1.f);
            a.rotorPh = rng.uni(); a.tailPh = 0.f; a.pPrev = 0.f;
            float f0 = rng.range(100.f, 170.f);
            static const float ratio[3] = {1.f, 2.6f, 5.9f};
            static const float dec[3] = {0.06f, 0.045f, 0.03f};
            static const float gain[3] = {1.f, 0.8f, 0.6f};
            for (int i = 0; i < 3; i++) { a.blade[i].set(sr, f0 * ratio[i], dec[i], gain[i]); a.blade[i].reset(); }
            a.edge.reset(); a.throb.reset(); a.tailBand.reset(); a.wash.reset(); a.hiss.reset();
            a.throb.set(sr, rng.range(55.f, 75.f), 1.5f);
            a.tailBand.set(sr, 250.f, 1.2f);
            a.wash.set(sr, 350.f, 0.5f);
            a.hiss.set(sr, 3000.f, 0.7f);
            a.slapHp.reset(); a.slapHp.setFreq(sr, 250.f);
            a.gearHz = rng.range(95.f, 125.f);
            for (int i = 0; i < 3; i++) a.gearPh[i] = rng.uni();
        }
    }

    void process(Context& ctx, Bus& bus) override {
        float sr = ctx.sr;
        Rng& rng = *ctx.rng;
        float dtB = kBlock / sr;

        if (!started) start(ctx);
        timer -= dtB;
        if (timer <= 0.f) {
            spawn(ctx, rng.chance(0.5f) ? 1.f : -1.f, 0.f);
            timer = rng.expo(60.f / perMinute());
        }

        float airLen = expmap(1.f - air, 400.f, 4000.f);
        int cap = ctx.cap(kMax);
        for (int ci = 0; ci < kMax; ci++) {
            Craft& a = crafts[ci];
            if (!a.on) continue;
            if (ci >= cap) { a.on = false; continue; }
            a.age += dtB;
            // the knobs steer the ones in the air too: a climb or a descent,
            // more or less speed and power, over a few seconds
            float k = 1.f - std::exp(-dtB / 2.f);
            a.h *= std::pow(height() * a.hK / a.h, k);
            a.v += k * (cruise() * a.vK - a.v);
            a.thrust += k * (clampf(thrust + a.thK, 0.f, 1.f) - a.thrust);
            a.ref = std::pow(h0(), 0.4f) * std::pow(a.h, 0.6f);
            a.mv.z = a.h - Mover::ears();
            a.mv.vx = a.dir * a.v;
            a.mv.x += a.mv.vx * dtB;
            if (a.mv.x * a.dir > a.end) { a.on = false; continue; }

            float edge = clampf((a.end - std::fabs(a.mv.x)) / (0.2f * a.end), 0.f, 1.f);
            float sc = a.scint.tick(sr / kBlock, rng, 2.f);
            float depth = 0.7f * air * a.mv.dist / (a.mv.dist + 800.f);
            float g = edge * std::min(1.f, a.age / 0.5f) * (1.f + depth * (sc - 0.5f) * 2.f);
            a.mv.update(ctx, a.ref, airLen, g, 0.7f);
            if (a.mv.crossed) bus.event[a.mv.crossAt] = 1;
            float pitch = a.mv.pitch;
            float cf = a.mv.cosFront;
            float th = a.thrust;

            if (variant == JET) {
                float theta = std::acos(clampf(cf, -1.f, 1.f));
                float rd = (theta - 2.44f) / 0.6f;
                a.roarG = (0.25f + 0.75f * std::exp(-rd * rd)) * (0.3f + 0.7f * th);
                float fwd = std::max(0.f, cf);
                a.whineG = (0.15f + 0.85f * fwd * fwd) * 0.12f * (0.5f + th);
                a.rumbleG = 0.5f * (0.5f + th) * (0.4f + 0.6f * std::exp(-rd * rd));
                a.jLow.set(sr, (200.f + 3000.f * th) * pitch, 0.5f);
                a.jOut.set(sr, (300.f + 12000.f * th) * pitch, 0.6f);
                a.crackP = th > 0.55f ? (th - 0.55f) * 300.f / sr : 0.f;
                float scale = (0.45f + 0.75f * th) * pitch;
                float inc[6];
                for (int i = 0; i < 6; i++) inc[i] = a.hz[i] * scale / sr;
                float bInc = a.beatHz / sr;
                float drive = 4.f + 100.f * th * th;
                for (int n = 0; n < kBlock; n++) {
                    float white = rng.bi();
                    float m = a.jHigh.hp(a.jLow.lp(a.jMid.bp(white)));
                    float d = clampf(m * drive, -1.f, 1.f);
                    if (a.crackP > 0.f && rng.uni() < a.crackP) d += (rng.chance(0.5f) ? 1.f : -1.f) * rng.range(1.f, 3.f) * (th - 0.4f);
                    float roar = a.jOut.lp(d) * a.roarG;
                    float rb = a.rumble.lp(a.brown.step(white)) * a.rumbleG;
                    float wh = 0.f;
                    for (int i = 0; i < 6; i++) {
                        a.ph[i] += inc[i];
                        a.ph[i] -= (float)(int)a.ph[i];
                        wh += Mover::sine(a.ph[i]) * a.amp[i];
                    }
                    a.beatPh += bInc;
                    a.beatPh -= (float)(int)a.beatPh;
                    wh = wh / (1.f + 0.3f * std::fabs(wh)) * (1.f + 0.3f * Mover::sine(a.beatPh));
                    a.mv.put(roar + rb + wh * a.whineG, bus, n);
                }
            } else if (variant == PROP) {
                a.rpm = lerpf(2000.f, 2700.f, th) * a.rpmK;
                float crank = a.rpm / 60.f * pitch;
                float fireInc = crank * 2.f / sr; // a flat four fires twice a revolution
                float crankInc = crank / sr;
                float propInc = crank * a.blades / sr;
                for (int i = 0; i < 3; i++) a.form[i].set(sr, (i == 0 ? 180.f : i == 1 ? 520.f : 1500.f) * pitch, 3.f - i);
                a.propNoise.set(sr, 700.f * pitch, 1.f);
                float sideways = 1.f - cf * cf;
                a.engG = 0.4f * (0.5f + th);
                a.propG = 0.5f * (0.4f + 0.6f * sideways) * (0.6f + 0.8f * th);
                const float wE = 4.f / (0.15f * 0.15f), bE = 1.f / (1.f + 0.25f * wE);
                const float wP = 4.f / (0.3f * 0.3f), bP = 1.f / (1.f + 0.25f * wP);
                for (int n = 0; n < kBlock; n++) {
                    float white = rng.bi();
                    a.firePh += fireInc;
                    if (a.firePh >= 1.f) {
                        a.firePh -= 1.f;
                        a.idx = (a.idx + 1) & 3;
                        a.fireAmp = a.cylAmp[a.idx] * (1.f + 0.08f * rng.gauss());
                    }
                    float q = a.firePh - 0.5f;
                    float pe = (1.f / (1.f + wE * q * q) - bE) * a.fireAmp * (1.f + 0.3f * white);
                    float ex = pe * 0.3f;
                    for (int i = 0; i < 3; i++) ex += a.form[i].bpNorm(pe) * (i == 0 ? 1.f : i == 1 ? 0.7f : 0.45f);
                    ex *= 3.f;
                    float eng = a.muffler.lp(ex / (1.f + std::fabs(ex))) * a.engG;
                    a.propPh += propInc;
                    if (a.propPh >= 1.f) a.propPh -= 1.f;
                    float pq = a.propPh - 0.5f;
                    float pp = 1.f / (1.f + wP * pq * pq) - bP;
                    float prop = pp * 0.8f + a.propNoise.bp(white) * pp * 1.2f;
                    // the fast-blade trick: a short delay swung once a revolution
                    a.chop.push(prop);
                    a.crankPh += crankInc;
                    if (a.crankPh >= 1.f) a.crankPh -= 1.f;
                    float pr = a.chop.read(a.chopD * (1.2f + Mover::sine(a.crankPh)));
                    a.mv.put(eng + pr * a.propG, bus, n);
                }
            } else {
                float al = std::asin(clampf(a.mv.elev, -1.f, 1.f)) * (180.f / kPi);
                float c = std::cos(al * kPi / 180.f);
                float sd = (al - 30.f) / 16.f;
                float below = std::max(0.f, (al - 40.f) / 50.f);
                float fwd = std::max(0.f, cf);
                a.skew = clampf(0.55f + 0.4f * fwd * (0.5f + th), 0.5f, 0.95f);
                a.chopG = (0.35f + 0.65f * c * c) * (0.6f + 0.6f * th);
                a.slapG = (0.15f + std::exp(-sd * sd)) * (0.3f + th) * (0.4f + 0.6f * fwd + 0.3f);
                a.tailG = 0.25f + 0.5f * std::max(0.f, -cf);
                a.gearG = 0.15f + 0.5f * below + 0.2f * std::max(0.f, -cf);
                a.washG = (0.1f + 0.9f * below * below) * th;
                // edge noise swept by the pulse, block by block
                a.edge.set(sr, (300.f + 900.f * a.pPrev) * pitch, 1.5f);
                float rInc = a.fb * pitch / sr, tInc = a.tailHz * pitch / sr;
                float s = a.skew;
                float gInc[3];
                static const float gr[3] = {1.5f, 2.f, 10.f};
                for (int i = 0; i < 3; i++) gInc[i] = a.gearHz * gr[i] * pitch / sr;
                for (int n = 0; n < kBlock; n++) {
                    float white = rng.bi();
                    a.rotorPh += rInc;
                    if (a.rotorPh >= 1.f) a.rotorPh -= 1.f;
                    float tri = a.rotorPh < s ? a.rotorPh / s : (1.f - a.rotorPh) / (1.f - s);
                    float t2 = tri * tri;
                    float p = t2 * t2 * tri;
                    a.pPrev = p;
                    float throb = a.throb.bpNorm(p) * 1.6f;
                    float ed = a.edge.bp(white) * p * 3.f;
                    float sl = a.slapHp.hp(p);
                    float ring = a.blade[0].step(sl) + a.blade[1].step(sl) + a.blade[2].step(sl);
                    float slap = sl * 2.f + ring * 3.f;
                    a.tailPh += tInc;
                    if (a.tailPh >= 1.f) a.tailPh -= 1.f;
                    float tq = a.tailPh - 0.5f;
                    float tp = 1.f / (1.f + 80.f * tq * tq) - 0.048f;
                    float tail = tp * 0.4f + a.tailBand.bp(white) * tp * 0.8f;
                    float gear = 0.f;
                    static const float ga[3] = {0.3f, 0.2f, 0.12f};
                    for (int i = 0; i < 3; i++) {
                        a.gearPh[i] += gInc[i] * (1.f + 0.01f * p);
                        a.gearPh[i] -= (float)(int)a.gearPh[i];
                        gear += Mover::sine(a.gearPh[i]) * ga[i];
                    }
                    gear += a.hiss.hp(white) * 0.08f;
                    float wash = a.wash.lp(white) * 0.6f;
                    float y = (throb + ed) * a.chopG + slap * a.slapG + tail * a.tailG + gear * a.gearG + wash * a.washG;
                    a.mv.put(y * 0.6f, bus, n);
                }
            }
        }
    }
};

} // namespace locus
