// locus - Train: the rail-joint rhythm, rolling, traction, built from
// Andy Farnell's Designing Sound patches (the book has no train).
//
// Which patch each part is:
//   traction the DC motor of practical 21, MOTORS/motor2.pd: a phasor at the
//           rotor speed (here the wheels' revolutions through the gearing,
//           run backwards as the patch's -2000 does); rotor = d^4 x (rotor
//           level + brush level x bp~ 4000 noise); stator = 1/(1 + cos^2(4
//           pi d)) - 0.5; "tube" = hip~ 180 twice of cos(2 pi (d x osc~ 178 +
//           env)); levels as the patch is saved, all times the effort env.
//           In the whole train for the tram and the metro, in the
//           locomotive for the train, which is a diesel as often as not:
//   diesel  the car engine of practical 22 (ENGINES/engine003.pd, MvCarEngine
//           in mover.hpp), eight cylinders, slow, a longer and livelier pipe.
//   joints  the clock tick of practical 20 (CLOCK/mclick.pd, sqdec.pd):
//           noise through bp~ resonators at Q 30, each under a squared
//           linear decay after a 1 ms rise, summed x 3; here four bands for
//           a rail joint, the lowest at Q 4 for the wheel's thump. Rail
//           joints every 25 m (15 m for the tram) lie along the track by the
//           listener, still; every axle that crosses one strikes it, so the
//           rhythm comes out of the speed and the axle layout alone.
//   rolling the rolling can of ROLLING/rolling1.pd: "irregular-ground"
//           (rectified noise sampled and held at a rate the speed sets,
//           through rzero~ 0.99) and "regular-roll" (four wrapped multiples
//           of a phasor at the wheel's turn, through rzero~ 0.9), times
//           sqrt(0.1 speed), hip~ 200, into a bank of bp~ like its "tincan",
//           tuned to wheel and rail and less sharp (Q 20, no clip: a rail is
//           not a rattling can). As a line source from head to tail: its
//           level is the line integral of 1 / r^2 over the train, placed at
//           its nearest point, so Doppler is heard on the ends and not in
//           the middle.
//   roar    after recordings, over which the patch's rolling alone is a
//           thin rattle with silence in it: a broad noise falling gently
//           from the low mids, growing with the speed, in the same line
//           source. For the same reason the joints' bands are wider than the
//           clock's: a rail thuds and clanks, it does not ring at 3 kHz.
// What is not from a patch, kept because a knob or a variant needs it:
// the brake squeal (BRAKES: two narrow bp~ at a few kHz on a wandering
// pitch, and a grind), the tram's bell (its identity), and ENCLOSURE (a
// four-line feedback delay network over the whole output, and in a tunnel
// the gust of air pushed ahead of the train). The train's horn of the
// earlier version is gone: no patch has one.
#pragma once

#include "engine.hpp"
#include "gens.hpp"
#include "mover.hpp"

namespace locus {

struct Train : Engine {
    const char* name() const override { return "Train"; }
    const char* family() const override { return "City and machines"; }
    const char* amountLabel() const override { return "rate"; }
    const char* paramLabel(int i) const override {
        static const char* l[4] = {"speed", "length", "brakes", "enclosure"};
        return l[i];
    }
    int variantCount() const override { return 3; }
    const char* variantName(int v) const override {
        static const char* n[3] = {"Train", "Tram", "Metro"};
        return n[v];
    }
    float trim() const override {
        static const float t[3] = {1.4f, 3.7f, 1.4f};
        return t[variant];
    }
    enum { TRAIN, TRAM, METRO };

    // ---- MOTORS/motor2.pd ---------------------------------------------------
    struct TrMotor {
        // the sliders as saved
        float brushLvl = 0.3333f, rotorLvl = 0.7143f, statorLvl = 0.6349f, tubeRes = 0.127f, volume = 0.2381f;
        float ph = 0.f, tubePh = 0.f;
        PdBp brush;
        MvHip t1, t2;
        void init(float sr) {
            ph = tubePh = 0.f;
            brush.reset(); brush.set(sr, 4000.f, 1.f);
            t1.reset(); t1.set(sr, 180.f); t2.reset(); t2.set(sr, 180.f);
        }
        // f: the phasor in Hz (negative runs it down, as the patch does);
        // env: the motorenv value, 0..1
        float step(float white, float f, float env, float sr) {
            ph += f / sr;
            ph -= mvFloor(ph);
            float d2 = ph * ph;
            float rotor = d2 * d2 * (rotorLvl + brushLvl * brush.step(white));
            float c = mvCos(2.f * ph);
            float stator = (1.f / (1.f + c * c) - 0.5f) * statorLvl;
            tubePh += 178.f / sr;
            tubePh -= mvFloor(tubePh);
            float tube = t2.step(t1.step(mvCos(ph * mvCos(tubePh) + env)));
            return env * (rotor + stator + tube * tubeRes) * volume;
        }
    };

    // ---- CLOCK/mclick.pd: bands of noise under squared decays -------------
    enum { kAxles = 64, kJoints = 4, kBands = 4 };
    // the bands are wide, so the top one, with more noise in it, is held down
    static float jointG(int k) { static const float g[kBands] = {1.f, 0.8f, 0.55f, 0.3f}; return g[k]; }
    struct Joint {
        Spot spot;
        PdBp band[kBands];
        float t[kBands], len[kBands]; // sqdec: samples since the strike, its length
        float amp = 0.f;
        float x = 0.f;
        int next = 0;
        int live = 0; // samples left before it is silent again
        void strike(float sr, float a) {
            amp = a;
            for (int k = 0; k < kBands; k++) t[k] = 0.f;
            live = (int)(0.25f * sr);
        }
        // noise: through hip~ 200 as clocktick-test feeds mclick; raw: the
        // same before it, for the thump band
        float step(float noise, float raw, float sr) {
            float y = 0.f, rise = 0.001f * sr;
            for (int k = 0; k < kBands; k++) {
                float e;
                float tk = t[k]++;
                if (tk < rise) e = tk / rise;
                else e = std::max(0.f, 1.f - (tk - rise) / len[k]);
                y += band[k].step(k ? noise : raw) * e * e * jointG(k);
            }
            return y * 3.f * amp;
        }
    };
    struct Rake {
        bool on = false;
        float dir = 1.f, y = 10.f, head = 0.f, v = 10.f, v0 = 10.f, vEnd = 10.f, vK = 1.f, endK = 0.5f;
        float decel = 0.f, brakeAt = 0.f, brk = 0.f, length = 100.f, end = 300.f, age = 0.f;
        bool braking = false, diesel = false;
        int nAxles = 0;
        float axle[kAxles];
        Mover front, roll;
        Joint joint[kJoints];
        float ringScale = 1.f;
        MvHip jointHip; // clocktick-test: the noise through hip~ 200
        // traction
        TrMotor motor;
        float rotorHz = 0.f, load = 0.5f, gear = 5.f;
        // the diesel
        MvCarEngine engine;
        // rolling (rolling1.pd)
        float groundPh = 0.f, held = 0.f, heldPrev = 0.f, wheelPh = 0.f, rollPrev = 0.f;
        MvHip rollHip;
        PdBp rollRes[4];
        OnePole roarA, roarB, roarC; // the roar of steel on steel, under the patch's rolling
        float rollG = 0.f;
        // brakes
        PdBp squeal[2];
        float squealHz[2];
        Drift sqDrift, sqGate;
        Svf grind;
        float sqG = 0.f, grindG = 0.f;
        // the tram's bell
        Mode bell[3];
        float bellX = 1e9f;
        int bellStrikes = 0;
        Parabola bellHit;
        float weight() const { return std::max(front.weight(), roll.weight()); }
    };
    Rake rk[2];

    // the enclosure: a four-line FDN
    enum { kRev = 16384 };
    Ring<kRev> rev[4];
    OnePole revDamp[4];
    float revLen[4], revG[4];
    float wet = 0.f;
    Bed gustBed;
    Brown gustL, gustR;
    OnePole gustLpL, gustLpR;
    float gust = 0.f;

    int variant = 0;
    float rate = 0.5f, speed = 0.5f, length = 0.5f, brakes = 0.5f, enclosure = 0.5f;
    float timer = 0.f;
    bool started = false;

    float trackY(int t) const {
        static const float y[3] = {14.f, 4.f, 3.f};
        return y[variant] + 4.5f * t;
    }
    float reach() const { static const float r[3] = {500.f, 120.f, 220.f}; return r[variant]; }
    float baseSpeed() const {
        if (variant == TRAIN) return expmap(speed, 15.f, 55.f);
        if (variant == TRAM) return expmap(speed, 4.f, 15.f);
        return expmap(speed, 8.f, 24.f);
    }
    float perMinute() const {
        if (variant == TRAIN) return expmap(rate, 0.2f, 5.f);
        return expmap(rate, 0.3f, 6.f);
    }

    // the diesel's engine-speed (engine003.pd's slider: 0..1 = 0..30 Hz of
    // the four-stroke cycle), 600 to 900 rpm with the speed knob
    float dieselSpeed() const { return lerpf(600.f, 900.f, speed) / 120.f / 30.f; }

    void reset(Context& ctx, int var) override {
        variant = var;
        float sr = ctx.sr;
        for (int i = 0; i < 2; i++) {
            rk[i].on = false;
            rk[i].front.reset();
            rk[i].roll.reset();
        }
        for (int i = 0; i < 4; i++) { rev[i].clear(); revDamp[i].reset(); }
        gustBed.reset();
        gustL = Brown(); gustR = Brown();
        gustLpL.reset(); gustLpR.reset();
        gustLpL.setFreq(sr, 160.f); gustLpR.setFreq(sr, 160.f);
        gust = 0.f;
        started = false;
    }

    // The first block after a reset, once control() has read the knobs: a
    // train already near.
    void start(Context& ctx) {
        started = true;
        timer = ctx.rng->expo(60.f / perMinute()) + 8.f;
        static const float first[3] = {170.f, 30.f, 80.f};
        spawn(ctx, 0, first[variant]);
    }

    void control(Context& ctx, const Controls& c) override {
        rate = c.amount;
        speed = c.p[0];
        length = c.p[1];
        brakes = c.p[2];
        enclosure = c.p[3];
        float sr = ctx.sr;
        // the enclosure: decay and size grow as it closes in
        float e = enclosure;
        float rt = expmap(e, 0.25f, 3.5f);
        float size = 0.6f + 0.6f * e;
        static const float base[4] = {0.0231f, 0.0317f, 0.0413f, 0.0539f};
        for (int i = 0; i < 4; i++) {
            revLen[i] = std::min((float)(kRev - 4), base[i] * size * sr);
            revG[i] = std::pow(10.f, -3.f * base[i] * size / rt);
            revDamp[i].setFreq(sr, lerpf(7000.f, 1400.f, e));
        }
        wet = 0.9f * std::pow(e, 1.5f);
        gustBed.update(*ctx.space, 1.f, 1.f);
    }

    void spawn(Context& ctx, int track, float startDist) {
        Rake& t = rk[track];
        Rng& rng = *ctx.rng;
        float sr = ctx.sr;
        t.on = true;
        t.age = 0.f;
        t.dir = track == 0 ? 1.f : -1.f;
        t.y = trackY(track);
        t.end = reach();
        t.head = -t.dir * startDist;
        t.vK = rng.range(0.9f, 1.1f);
        t.v0 = t.v = baseSpeed() * t.vK;
        // the consist
        int cars;
        float carLen, gap;
        if (variant == TRAIN) { cars = 3 + (int)(length * 11.99f); carLen = 25.f; gap = 2.6f; }
        else if (variant == TRAM) { cars = 1 + (int)(length * 4.99f); carLen = 10.f; gap = 1.8f; }
        else { cars = 2 + (int)(length * 7.99f); carLen = 18.f; gap = 2.2f; }
        t.length = cars * carLen;
        t.nAxles = 0;
        for (int c = 0; c < cars && t.nAxles + 4 <= kAxles; c++) {
            float c0 = c * carLen;
            if (variant == TRAM) {
                float b = c0 + 0.5f * carLen;
                t.axle[t.nAxles++] = b - 0.5f * gap;
                t.axle[t.nAxles++] = b + 0.5f * gap;
            } else {
                float b1 = c0 + 0.16f * carLen, b2 = c0 + 0.84f * carLen;
                t.axle[t.nAxles++] = b1 - 0.5f * gap;
                t.axle[t.nAxles++] = b1 + 0.5f * gap;
                t.axle[t.nAxles++] = b2 - 0.5f * gap;
                t.axle[t.nAxles++] = b2 + 0.5f * gap;
            }
        }
        // the joints by the listener
        float pitch = variant == TRAM ? 15.f : 25.f;
        float ph = rng.range(-0.5f, 0.5f) * pitch;
        t.ringScale = rng.range(0.9f, 1.1f);
        // mclick's three bands (6543, 3245, 1356 Hz for the clock) at rail
        // pitches, and a fourth, low and broad, for the wheel's thump; the
        // decays in ms
        static const float rail[3][kBands] = {{90.f, 620.f, 1580.f, 3300.f}, {110.f, 430.f, 1150.f, 2500.f}, {95.f, 700.f, 1750.f, 3900.f}};
        static const float ringT[3][kBands] = {{90.f, 120.f, 70.f, 40.f}, {60.f, 60.f, 40.f, 25.f}, {90.f, 150.f, 90.f, 50.f}};
        t.jointHip.reset(); t.jointHip.set(sr, 200.f);
        for (int j = 0; j < kJoints; j++) {
            Joint& J = t.joint[j];
            J.x = ph + (j - 1.5f) * pitch;
            J.next = 0;
            // joints already behind the head have had their axles
            while (J.next < t.nAxles && t.dir * (t.head - J.x) >= t.axle[J.next]) J.next++;
            for (int k = 0; k < kBands; k++) {
                float hz = rail[variant][k] * (k ? t.ringScale * rng.range(0.95f, 1.05f) : rng.range(0.8f, 1.2f));
                J.band[k].reset();
                J.band[k].set(sr, hz, k ? 11.f : 3.f);
                J.len[k] = ringT[variant][k] * 0.001f * sr;
                J.t[k] = 1e9f;
            }
            J.live = 0;
            J.spot.reset();
            float r = std::sqrt(J.x * J.x + t.y * t.y);
            J.spot.update(*ctx.space, J.x / r, r / kNominal, true);
        }
        float z = 0.4f - Mover::ears();
        t.front.begin(std::sqrt(t.y * t.y + 1.f));
        t.roll.begin(std::sqrt(t.y * t.y + z * z));
        t.front.x = t.head; t.front.y = t.y; t.front.z = 2.5f - Mover::ears();
        t.roll.y = t.y; t.roll.z = z;

        // traction
        t.diesel = variant == TRAIN && rng.chance(0.55f);
        t.motor.init(sr);
        t.motor.ph = rng.uni();
        t.gear = variant == TRAM ? rng.range(5.5f, 7.f) : rng.range(3.5f, 5.f);
        if (t.diesel) {
            // a locomotive's diesel: eight cylinders, slow, a long live pipe,
            // harder knocks than the car's
            MvCarSet d;
            d.cyl = 8;
            d.l1 = rng.range(0.45f, 0.55f); d.l2 = rng.range(0.6f, 0.7f);
            d.w1 = rng.range(0.45f, 0.55f); d.w2 = rng.range(0.35f, 0.45f);
            d.fb = 0.45f; d.warp = 0.5f;
            d.otA[0] = 0.06f; d.otA[1] = 0.16f; d.otA[2] = 0.14f;
            t.engine.init(sr, d);
            t.engine.setSpeed(dieselSpeed(), true);
        }
        t.load = 0.5f;
        // rolling
        t.groundPh = rng.uni(); t.held = t.heldPrev = 0.f; t.wheelPh = rng.uni(); t.rollPrev = 0.f;
        t.rollHip.reset(); t.rollHip.set(sr, 200.f);
        {
            // wheel and rail, where tincan had 359 426 1748 3000
            static const float rf[4] = {380.f, 760.f, 1700.f, 3100.f};
            for (int k = 0; k < 4; k++) { t.rollRes[k].reset(); t.rollRes[k].set(sr, rf[k] * rng.range(0.92f, 1.08f), 20.f); }
        }
        t.roarA.reset(); t.roarB.reset(); t.roarC.reset();
        t.roarA.setFreq(sr, 260.f); t.roarB.setFreq(sr, 2400.f); t.roarC.setFreq(sr, 5000.f);
        // brakes: whether this one slows down, from where, and how much
        t.braking = rng.chance(variant == TRAIN ? 0.8f * brakes * brakes : std::min(1.f, 1.4f * brakes));
        t.brk = 0.f;
        t.brakeAt = rng.range(-0.6f, -0.1f) * t.end;
        t.endK = variant == TRAIN ? rng.range(0.3f, 0.6f) : rng.range(0.45f, 0.75f);
        t.vEnd = t.v0 * t.endK;
        t.decel = rng.range(0.5f, 1.1f);
        for (int k = 0; k < 2; k++) {
            t.squealHz[k] = rng.range(1800.f, 4500.f) * (k ? rng.range(1.4f, 1.6f) : 1.f);
            t.squeal[k].reset();
        }
        t.sqDrift.set(sr / kBlock, 0.4f); t.sqDrift.reset(rng.uni());
        t.sqGate.set(sr / kBlock, 0.15f); t.sqGate.reset(rng.uni());
        t.grind.reset(); t.grind.set(sr, 1400.f, 1.2f);
        // signals
        t.bellX = 1e9f; t.bellStrikes = 0;
        t.bellHit = Parabola();
        if (variant == TRAM) {
            float b0 = rng.range(1050.f, 1400.f);
            static const float ratio[3] = {1.f, 2.76f, 5.4f};
            static const float dec[3] = {1.4f, 0.8f, 0.4f};
            for (int k = 0; k < 3; k++) { t.bell[k].set(sr, b0 * ratio[k], dec[k], 1.f); t.bell[k].reset(); }
            if (rng.chance(0.5f)) { t.bellX = -rng.range(15.f, 60.f); t.bellStrikes = 2; }
        }
    }

    void process(Context& ctx, Bus& bus) override {
        float sr = ctx.sr;
        Rng& rng = *ctx.rng;
        float dtB = kBlock / sr;
        int cap = std::min(2, ctx.cap(4));

        if (!started) start(ctx);
        timer -= dtB;
        if (timer <= 0.f) {
            int track = (cap > 1 && rng.chance(0.5f)) ? 1 : 0;
            if (rk[track].on) timer = 2.f;
            else {
                spawn(ctx, track, reach());
                timer = rng.expo(60.f / perMinute());
            }
        }

        float gustTarget = 0.f;
        for (int ti = 0; ti < 2; ti++) {
            Rake& t = rk[ti];
            if (!t.on) continue;
            if (ti >= cap) { t.on = false; continue; }
            t.age += dtB;
            // speed: the knob moves a running train too; braking from
            // brakeAt down toward vEnd
            float vTarget = baseSpeed() * t.vK;
            if (!t.braking || t.dir * t.head <= t.brakeAt) {
                t.v += (1.f - std::exp(-dtB / 2.f)) * (vTarget - t.v);
                t.v0 = t.v;
                t.vEnd = t.v0 * t.endK;
            }
            if (t.braking && t.dir * t.head > t.brakeAt && t.v > t.vEnd) {
                t.v = std::max(t.vEnd, t.v - t.decel * dtB);
                t.brk = std::min(1.f, t.brk + 2.f * dtB);
            } else {
                t.brk = std::max(0.f, t.brk - 1.5f * dtB);
            }
            t.head += t.dir * t.v * dtB;
            float tail = t.head - t.dir * t.length;
            if (t.dir * tail > t.end) { t.on = false; continue; }

            float vr = t.v / 20.f;
            // joints: every axle that has crossed one strikes it
            for (int j = 0; j < kJoints; j++) {
                Joint& J = t.joint[j];
                if (J.next < t.nAxles && t.dir * (t.head - J.x) >= t.axle[J.next]) {
                    J.next++;
                    J.strike(sr, std::pow(vr, 0.8f) * rng.range(0.6f, 1.f));
                }
            }

            // where the nearest part of the train is
            float lo = std::min(t.head, tail), hi = std::max(t.head, tail);
            float nx = clampf(0.f, lo, hi);
            bool moving = nx != 0.f;
            float d = std::sqrt(t.y * t.y + t.roll.z * t.roll.z);
            float I = (std::atan(hi / d) - std::atan(lo / d)) / d;
            float A = std::sqrt(std::max(0.f, I * d / kPi));
            t.roll.x = nx;
            t.roll.vx = moving ? t.dir * t.v : 0.f;
            t.front.x = t.head;
            t.front.vx = t.dir * t.v;

            float edgeH = clampf((t.end - std::fabs(t.head)) / (0.2f * t.end), 0.f, 1.f);
            float edgeT = clampf((t.end - std::fabs(tail)) / (0.2f * t.end), 0.f, 1.f);
            float fadeIn = std::min(1.f, t.age / 0.5f);
            float fadeR = std::max(edgeH, edgeT) * fadeIn;
            t.roll.update(ctx, 8.f, 3000.f, fadeR, 0.4f, A * Mover::law(8.f, d));
            t.front.update(ctx, 8.f, 3000.f, edgeH * fadeIn, 0.4f);
            if (t.front.crossed) bus.event[t.front.crossAt] = 1;

            // the motors: wheel revolutions through the gearing, the
            // phasor run down as motor2.pd's -2000 runs it
            t.load = t.brk > 0.f ? 0.4f + 0.6f * t.brk : 0.45f;
            float wheelHz = t.v / 2.89f; // 0.92 m wheels
            t.rotorHz = wheelHz * t.gear;
            // rolling1.pd's speed: up to about 5
            float u = t.v / 6.f;
            static const float rollK[3] = {1.f, 2.4f, 1.1f};
            t.rollG = rollK[variant] * std::sqrt(0.1f * u);
            static const float roarK[3] = {0.55f, 0.30f, 0.60f};
            float roarG = roarK[variant] * std::pow(vr, 1.1f);
            t.sqG = 0.f;
            if (t.brk > 0.f) {
                float sd = t.sqDrift.tick(sr / kBlock, rng, 0.8f);
                float gate = clampf((t.sqGate.tick(sr / kBlock, rng, 0.7f) - 0.3f) * 3.f, 0.f, 1.f);
                float slow = clampf(1.6f - t.v / t.v0, 0.f, 1.f);
                t.sqG = t.brk * gate * slow * brakes * (variant == TRAIN ? 0.35f : 0.7f);
                for (int k = 0; k < 2; k++)
                    t.squeal[k].set(sr, t.squealHz[k] * (1.f + 0.012f * (sd - 0.5f)) * t.roll.pitch, 350.f);
            }
            t.grindG = t.brk * 0.25f * vr;
            static const float tractK[3] = {1.f, 4.f, 0.9f};
            float env = clampf(t.load * std::min(1.f, vr * 1.5f), 0.f, 1.f);
            float tractG = tractK[variant];
            if (t.diesel) t.engine.setSpeed(dieselSpeed() * (0.85f + 0.3f * t.load));
            float tracPitch = variant == TRAIN ? t.front.pitch : t.roll.pitch;
            float rotorF = -t.rotorHz * tracPitch;
            float groundInc = 100.f * u * t.roll.pitch / sr, wheelInc = wheelHz * t.roll.pitch / sr;

            // the bell, by where the head is
            float hs = t.dir * t.head;
            if (t.bellStrikes > 0 && hs > t.bellX) {
                t.bellHit.fire(sr, 0.0006f, 1.f);
                t.bellStrikes--;
                t.bellX = hs + t.v * rng.range(0.25f, 0.4f);
            }

            // in a tunnel, the air pushed ahead of the train
            if (variant != TRAM) {
                float ahead = t.dir * t.head;
                gustTarget += ahead < 0.f ? std::exp(ahead / 70.f) : std::exp(-t.dir * tail / 40.f) * 0.5f;
            }

            for (int n = 0; n < kBlock; n++) {
                float white = rng.bi(), w2 = rng.bi(), w3 = rng.bi();
                // joints, each into its own still place
                float jn = t.jointHip.step(w2);
                for (int j = 0; j < kJoints; j++) {
                    Joint& J = t.joint[j];
                    if (J.live <= 0) continue;
                    J.live--;
                    J.spot.put(J.step(jn, w2, sr), bus, n);
                }
                // rolling (rolling1.pd): irregular ground, sampled and held
                // as a jittered phasor wraps, and the wheel's regular roll
                float trig = t.groundPh + 0.001f * w3;
                t.groundPh += groundInc;
                t.groundPh -= mvFloor(t.groundPh);
                float trig2 = t.groundPh + 0.001f * w3;
                if (trig2 < trig) t.held = std::max(white, 0.f);
                float ground = (t.held - 0.99f * t.heldPrev) * 0.05f * u;
                t.heldPrev = t.held;
                t.wheelPh += wheelInc;
                t.wheelPh -= mvFloor(t.wheelPh);
                float wp = t.wheelPh;
                float reg = mvWrap(wp * 2.f) * 0.1f + mvWrap(wp * 3.f) * 0.05f + mvWrap(wp * 4.2f) * 0.02f + mvWrap(wp * 5.6f) * 0.012f;
                float regz = reg - 0.9f * t.rollPrev;
                t.rollPrev = reg;
                float rx = t.rollHip.step((ground + regz) * t.rollG);
                float roll = (t.rollRes[0].step(rx) * 0.2f + t.rollRes[1].step(rx) * 0.3f
                              + t.rollRes[2].step(rx) * 0.3f + t.rollRes[3].step(rx) * 0.2f) * 60.f + rx * 2.f;
                // what a passing train mostly is: a broad roar, falling
                // gently from the low mids, level with the speed
                float rw = t.roarC.lp(t.roarB.lp(white));
                roll += (t.roarA.lp(rw) * 1.9f + rw * 0.36f) * roarG;
                if (t.sqG > 1e-4f)
                    roll += (t.squeal[0].step(white) + t.squeal[1].step(white) * 0.6f) * t.sqG * 6.f;
                if (t.grindG > 1e-4f) roll += t.grind.bp(white) * t.grindG;
                // traction (motor2.pd)
                float trac = t.motor.step(w2, rotorF, env, sr) * tractG;
                float front = 0.f;
                if (t.diesel) {
                    front += t.engine.step(w3, t.front.pitch) * 1.5f * std::min(1.f, 0.5f + vr);
                    trac *= 0.4f;
                }
                if (variant == TRAIN) front += trac; else roll += trac;
                if (variant == TRAM) {
                    float b = t.bellHit.step();
                    front += (t.bell[0].step(b) + t.bell[1].step(b) * 0.5f + t.bell[2].step(b) * 0.3f) * 1.2f;
                }
                t.roll.put(roll, bus, n);
                t.front.put(front, bus, n);
            }
        }

        // the gust and the enclosure
        float gTarget = std::min(1.f, gustTarget) * enclosure * enclosure * 0.2f;
        for (int n = 0; n < kBlock; n++) {
            gust += 0.0005f * (gTarget - gust);
            if (gust > 1e-4f) {
                float a = gustLpL.lp(gustL.step(rng.bi())) * gust, b = gustLpR.lp(gustR.step(rng.bi())) * gust;
                gustBed.put(a, b, bus, n);
            }
            if (wet > 1e-3f) {
                float in = 0.5f * (bus.l[n] + bus.r[n]);
                float o[4];
                for (int i = 0; i < 4; i++) o[i] = revDamp[i].lp(rev[i].read(revLen[i])) * revG[i];
                // Householder: x - 2/N sum
                float s = 0.5f * (o[0] + o[1] + o[2] + o[3]);
                for (int i = 0; i < 4; i++) rev[i].push(o[i] - s + in);
                bus.l[n] += (o[0] + o[2]) * wet * 0.7f;
                bus.r[n] += (o[1] + o[3]) * wet * 0.7f;
            } else {
                for (int i = 0; i < 4; i++) rev[i].push(0.f);
            }
        }
    }
};

} // namespace locus
