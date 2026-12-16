// locus - Train: the rail-joint rhythm, rolling, traction, after Farnell
// chapter 44 for the motors.
//
// A train is long: what passes is a line of wheels, and the sounds that
// make it a train are where the wheels meet the rail.
//   joints  rail joints every 25 m (15 m for the tram) lie along the track
//           by the listener, still. Every axle that crosses one strikes it:
//           a short pulse into the rail's ring and a low thump, harder the
//           faster. The axles are laid out car by car (two bogies, two axles
//           each, the tram's one bogie a module), so the rhythm comes out of
//           the speed and the spacing alone: the close pair of a bogie, the
//           pair of pairs across a coupling, a car length's gap.
//   rolling the wheels on the rail as a line source from head to tail: its
//           level is the line integral of 1 / r^2 over the train's extent,
//           placed at the train's nearest point, which comes in with the
//           head, stands still in front of the listener while the train
//           goes by, and leaves with the tail, so Doppler is heard on the
//           ends and not in the middle. Pink noise in a band that climbs
//           with the speed, over a structure-borne rumble.
//   traction the book's DC motor: one phasor at the rotor speed (the wheels'
//           revolutions through the gearing), quartic clicks for the brushes,
//           a 1 / (1 + k x^2) pulse at four times the rotor for the stator
//           and the slot whine at 28 times; louder under load. Along the
//           whole train for the tram and the metro, in the locomotive for
//           the train, which is a diesel (firing pulses through low exhaust
//           formants) as often as not.
//   brakes  slowing over the pass, and squeal: two narrow resonances at a
//           few kHz on a wandering pitch, coming and going.
//   signals the train's horn on approach, the tram's bell.
// Enclosure goes from open ground (the ground reflection only) through a
// cutting to a tunnel: a four-line feedback delay network over the whole
// output, longer and darker as it closes in, and in the tunnel the gust of
// air pushed ahead of the train.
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
        static const float t[3] = {0.68f, 1.75f, 0.75f};
        return t[variant];
    }
    enum { TRAIN, TRAM, METRO };

    static const int kAxles = 64, kJoints = 4;
    struct Joint {
        Spot spot;
        Mode m[3];
        Mode thump;
        Parabola hit;
        float x = 0.f;
        int next = 0;
        int live = 0; // samples left before it is silent again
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
        // traction
        float rotorPh = 0.f, slotPh = 0.f, rotorHz = 0.f, load = 0.5f;
        Svf brush;
        // the diesel
        float firePh = 0.f, fireHz = 0.f, fireAmp = 1.f;
        Svf dForm[3];
        float dHz[3];
        OnePole dLp;
        // rolling
        Pink pink;
        Svf rollBand;
        OnePole rollLow;
        float rollG = 0.f, rollHz = 800.f;
        // brakes
        PdBp squeal[2];
        float squealHz[2];
        Drift sqDrift, sqGate;
        Svf grind;
        float sqG = 0.f, grindG = 0.f;
        // signals
        float hornX = 1e9f, hornLeft = 0.f, hornLen = 0.f, hornPh[3], hornHz[3];
        int blasts = 0;
        float hornGap = 0.f;
        OnePole hornLp;
        Mode bell[3];
        float bellX = 1e9f;
        int bellStrikes = 0;
        Parabola bellHit;
        float weight() const { return std::max(front.weight(), roll.weight()); }
    };
    Rake rk[2];

    // the enclosure: a four-line FDN
    static const int kRev = 16384;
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
        static const float rail[3][3] = {{620.f, 1580.f, 3300.f}, {430.f, 1150.f, 2500.f}, {700.f, 1750.f, 3900.f}};
        static const float ringT[3][3] = {{0.09f, 0.06f, 0.035f}, {0.04f, 0.03f, 0.02f}, {0.12f, 0.08f, 0.045f}};
        for (int j = 0; j < kJoints; j++) {
            Joint& J = t.joint[j];
            J.x = ph + (j - 1.5f) * pitch;
            J.next = 0;
            // joints already behind the head have had their axles
            while (J.next < t.nAxles && t.dir * (t.head - J.x) >= t.axle[J.next]) J.next++;
            for (int k = 0; k < 3; k++) {
                // gains even out what a 1 ms pulse leaves in each mode
                static const float g[3] = {0.7f, 2.4f, 6.f};
                J.m[k].set(sr, rail[variant][k] * t.ringScale * rng.range(0.95f, 1.05f), ringT[variant][k], g[k]);
                J.m[k].reset();
            }
            J.thump.set(sr, rng.range(70.f, 110.f), variant == TRAM ? 0.06f : 0.1f, 0.08f);
            J.thump.reset();
            J.hit = Parabola();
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
        t.rotorPh = rng.uni(); t.slotPh = 0.f; t.firePh = 0.f; t.fireAmp = 1.f;
        t.brush.reset(); t.brush.set(sr, 4000.f, 0.7f);
        static const float df[3] = {65.f, 210.f, 560.f};
        for (int k = 0; k < 3; k++) { t.dForm[k].reset(); t.dHz[k] = df[k] * rng.range(0.9f, 1.1f); }
        t.dLp.reset(); t.dLp.setFreq(sr, 700.f);
        t.load = 0.5f;
        // rolling
        t.pink = Pink();
        t.rollBand.reset(); t.rollLow.reset();
        t.rollLow.setFreq(sr, 140.f);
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
        t.hornX = 1e9f; t.blasts = 0; t.hornLeft = 0.f; t.hornGap = 0.f; t.hornLen = 1.f;
        for (int k = 0; k < 3; k++) { t.hornHz[k] = 300.f; t.hornPh[k] = 0.f; }
        t.hornLp.reset(); t.hornLp.setFreq(sr, 2200.f);
        t.bellX = 1e9f; t.bellStrikes = 0;
        t.bellHit = Parabola();
        if (variant == TRAIN && rng.chance(0.6f)) {
            t.hornX = -rng.range(60.f, 280.f);
            t.blasts = 1 + rng.below(2);
            float f0 = rng.range(270.f, 330.f);
            t.hornHz[0] = f0; t.hornHz[1] = f0 * 1.189f; t.hornHz[2] = f0 * 1.498f;
            for (int k = 0; k < 3; k++) t.hornPh[k] = rng.uni();
        }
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
                    J.live = (int)(0.5f * sr);
                    J.hit.fire(sr, rng.range(0.0005f, 0.0012f), std::pow(vr, 0.8f) * rng.range(0.6f, 1.f) * (variant == TRAM ? 0.5f : 1.f));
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

            // the motors: wheel revolutions through a 6:1 gear
            t.load = t.brk > 0.f ? 0.4f + 0.6f * t.brk : 0.45f;
            t.rotorHz = t.v / 2.8f * 6.f;
            float rollHz = (500.f + 35.f * t.v);
            t.rollBand.set(sr, rollHz * t.roll.pitch, 0.8f);
            static const float rollK[3] = {0.55f, 0.45f, 0.6f};
            t.rollG = rollK[variant] * std::pow(vr, 1.5f);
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
            static const float tractK[3] = {0.6f, 0.9f, 0.45f};
            float tractG = tractK[variant] * t.load * std::min(1.f, vr * 1.5f);
            if (t.diesel) {
                t.fireHz = lerpf(620.f, 900.f, speed) / 60.f * 8.f;
                for (int k = 0; k < 3; k++) t.dForm[k].set(sr, t.dHz[k] * t.front.pitch, 3.f);
            }
            float tracPitch = variant == TRAIN ? t.front.pitch : t.roll.pitch;
            float rotorInc = t.rotorHz * tracPitch / sr;
            float fireInc = t.fireHz * t.front.pitch / sr;

            // signals, by where the head is
            float hs = t.dir * t.head;
            if (t.blasts > 0 && hs > t.hornX && t.hornLeft <= 0.f && t.hornGap <= 0.f) {
                t.hornLeft = t.hornLen = t.blasts == 2 ? rng.range(1.2f, 2.2f) : rng.range(0.5f, 1.6f);
                t.blasts--;
                t.hornGap = t.hornLeft + rng.range(0.3f, 0.6f);
                t.hornX = hs;
            }
            if (t.hornGap > 0.f) t.hornGap -= dtB;
            if (t.bellStrikes > 0 && hs > t.bellX) {
                t.bellHit.fire(sr, 0.0006f, 1.f);
                t.bellStrikes--;
                t.bellX = hs + t.v * rng.range(0.25f, 0.4f);
            }
            float hornInc[3];
            for (int k = 0; k < 3; k++) hornInc[k] = t.hornHz[k] * t.front.pitch / sr;

            // in a tunnel, the air pushed ahead of the train
            if (variant != TRAM) {
                float ahead = t.dir * t.head;
                gustTarget += ahead < 0.f ? std::exp(ahead / 70.f) : std::exp(-t.dir * tail / 40.f) * 0.5f;
            }

            for (int n = 0; n < kBlock; n++) {
                float white = rng.bi();
                // joints, each into its own still place
                for (int j = 0; j < kJoints; j++) {
                    Joint& J = t.joint[j];
                    if (J.live <= 0) continue;
                    J.live--;
                    float h = J.hit.step();
                    float y = J.m[0].step(h) + J.m[1].step(h) * 0.8f + J.m[2].step(h) * 0.6f
                              + J.thump.step(h) + h * 0.3f;
                    J.spot.put(y, bus, n);
                }
                // rolling and brakes, from the nearest part of the train
                float pk = t.pink.step(white);
                float roll = (t.rollBand.bp(pk) * 1.3f + t.rollLow.lp(pk) * 0.9f) * t.rollG;
                if (t.sqG > 1e-4f)
                    roll += (t.squeal[0].step(white) + t.squeal[1].step(white) * 0.6f) * t.sqG * 6.f;
                if (t.grindG > 1e-4f) roll += t.grind.bp(white) * t.grindG;
                // traction
                t.rotorPh += rotorInc;
                if (t.rotorPh >= 1.f) t.rotorPh -= 1.f;
                float r1 = 1.f - t.rotorPh;
                r1 *= r1; r1 *= r1;
                float brushN = t.brush.bp(white);
                float q4 = t.rotorPh * 4.f;
                q4 = q4 - (float)(int)q4 - 0.5f;
                float stator = 1.f / (1.f + 60.f * q4 * q4);
                t.slotPh += rotorInc * 28.f;
                t.slotPh -= (float)(int)t.slotPh;
                float s2 = t.slotPh * 2.f;
                s2 -= (float)(int)s2;
                float whine = Mover::sine(t.slotPh) + 0.4f * Mover::sine(s2);
                float trac = (r1 * (brushN + 0.3f) * 0.25f + stator * 0.35f + whine * 0.3f) * tractG;
                float front = 0.f;
                if (t.diesel) {
                    t.firePh += fireInc;
                    if (t.firePh >= 1.f) { t.firePh -= 1.f; t.fireAmp = rng.range(0.75f, 1.f); }
                    float qq = t.firePh - 0.5f;
                    float p = (1.f / (1.f + 120.f * qq * qq) - 0.032f) * t.fireAmp * (1.f + 0.5f * white);
                    float ex = p * 0.2f + t.dForm[0].bpNorm(p) + t.dForm[1].bpNorm(p) * 0.7f + t.dForm[2].bpNorm(p) * 0.4f;
                    ex *= 2.5f;
                    front += t.dLp.lp(ex / (1.f + std::fabs(ex))) * 1.2f * std::min(1.f, 0.5f + vr);
                    trac *= 0.4f;
                }
                if (variant == TRAIN) front += trac; else roll += trac;
                // horn: three reeds, sawtooth-rich
                if (t.hornLeft > 0.f) {
                    t.hornLeft -= 1.f / sr;
                    float s = 0.f;
                    for (int k = 0; k < 3; k++) {
                        t.hornPh[k] += hornInc[k];
                        t.hornPh[k] -= (float)(int)t.hornPh[k];
                        s += t.hornPh[k] * 2.f - 1.f;
                    }
                    float env = std::min(1.f, std::min((t.hornLen - t.hornLeft) * 20.f, t.hornLeft * 12.f));
                    front += t.hornLp.lp(s) * env * 0.5f;
                } else {
                    front += t.hornLp.lp(0.f) * 0.5f;
                }
                if (variant == TRAM) {
                    float b = t.bellHit.step();
                    front += (t.bell[0].step(b) + t.bell[1].step(b) * 0.5f + t.bell[2].step(b) * 0.3f) * 1.2f;
                }
                t.roll.put(roll, bus, n);
                t.front.put(front, bus, n);
            }
        }

        // the gust and the enclosure
        float gTarget = std::min(1.f, gustTarget) * enclosure * enclosure * 0.8f;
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
