// locus - Motor, after Farnell chapters 44 and 45.
//
// An engine is a firing clock and the places its pulses go. One phase runs
// at the firing rate (rpm / 60, halved for a four-stroke, times the
// cylinders); each firing is a smooth pressure pulse, a Hann bump whose
// width is a share of the firing period, narrower under load (ch. 45: a
// narrow pulse is harsh and rich, a wide one rounder). The cylinders are not
// identical: each has its own fixed strength, so the sound repeats once per
// engine cycle and not once per firing, the lumpy idle. A slow fuel stream
// (lowpassed noise read at each firing) scales the firings in turn, as a
// change in the mixture reaches the cylinders one after another; timing
// jitter and misfires come from ROUGH. The pulse then goes three ways:
//   exhaust  a circular waveguide (one delay line, damped feedback, a soft
//            clip in the loop) whose read point is warped by the pulse
//            itself, Farnell's trick for an overdriven pipe, then the
//            silencer, a lowpass; from the tailpipe's own Spot
//   block    two low modes, the dull thud of the block (ch. 45)
//   clatter  a short noise burst into three metal modes, the diesel knock
//            and valve tick, scaled per variant
// and the chassis or hull radiates bandpassed noise under the pulse
// envelope, on a Bed. The generator adds its alternator, a tone locked to
// the shaft (four poles: 1500 rpm is 50 Hz). Speed changes go through a
// slow inertia (ch. 45), heavier for the marine diesel. A misfire is an
// event; a misfire may leave fuel in the pipe that bangs on the next firing.
#pragma once

#include "engine.hpp"
#include "gens.hpp"

namespace locus {

struct Motor : Engine {
    const char* name() const override { return "Motor"; }
    const char* family() const override { return "City and machines"; }
    const char* amountLabel() const override { return "rpm"; }
    const char* paramLabel(int i) const override {
        static const char* l[4] = {"load", "cylinders", "exhaust", "rough"};
        return l[i];
    }
    int variantCount() const override { return 4; }
    const char* variantName(int v) const override {
        static const char* n[4] = {"Generator", "Idling car", "Marine diesel", "Two-stroke"};
        return n[v];
    }
    float trim() const override {
        static const float t[4] = {0.44f, 0.48f, 0.36f, 0.40f};
        return t[variant];
    }

    // per variant: rpm range (the knob is exponential), four-stroke or not,
    // the default cylinder count (index into kCyl), inertia, pipe length,
    // block mode, clatter, silencer, body band
    struct Spec {
        float rpmLo, rpmHi;
        bool fourStroke;
        int cylIdx;
        float inertia;     // s
        float pipeMs;      // waveguide loop, ms
        float pipeFb;      // feedback at exhaust 0.5
        float blockHz;
        float clatter;     // knock level
        float clatHz;      // lowest knock mode
        float mufflerHz;   // silencer at exhaust 0.5
        float bodyHz;      // chassis / hull band
        float bodyLevel;
        float exhLevel, blockLevel;
    };
    static const Spec& spec(int v) {
        static const Spec s[4] = {
            // Generator: a diesel set held near 1500 rpm by its governor
            {1100.f, 2000.f, true, 3, 0.9f, 7.5f, 0.55f, 62.f, 0.55f, 1700.f, 1400.f, 500.f, 0.5f, 0.9f, 1.0f},
            // Idling car: four-cylinder petrol, quiet valve tick, silenced
            {450.f, 1450.f, true, 3, 0.35f, 5.5f, 0.5f, 85.f, 0.12f, 4200.f, 700.f, 260.f, 0.8f, 1.1f, 0.8f},
            // Marine diesel: slow, six cylinders, long pipe, heavy knock
            {200.f, 1000.f, true, 5, 2.5f, 14.f, 0.6f, 42.f, 1.4f, 1200.f, 900.f, 180.f, 0.7f, 1.0f, 1.3f},
            // Two-stroke: one cylinder, a fast tuned expansion chamber
            {1300.f, 7500.f, false, 0, 0.2f, 3.2f, 0.72f, 140.f, 1.0f, 2600.f, 2600.f, 700.f, 0.6f, 1.2f, 0.5f},
        };
        return s[v];
    }
    static int cylCount(int i) {
        static const int k[8] = {1, 2, 3, 4, 5, 6, 8, 12};
        return k[std::min(std::max(i, 0), 7)];
    }

    static const int kPipe = 16384; // 32 ms at 384 kHz, longer than any loop
    Ring<kPipe> pipe;
    Spot blockSpot, tailSpot;
    Bed body;
    Mode blockM[2];
    ModeBank<3> clatM;
    OnePole excHp, pipeDamp, muffler, bodyEnv, fuelLp, fuelLp2, outHp;
    Svf bodyBandL, bodyBandR, fanBand;
    float cylGain[12];

    int variant = 0;
    float rpm = 800.f, rpmTarget = 800.f, rpmK = 0.f;
    float load = 0.5f, rough = 0.5f, exhaust = 0.5f;
    int nCyl = 4, cyl = 0;
    float firePh = 0.f, nextAt = 1.f;
    // the pulse in flight
    float px = 1.f, pinc = 0.f, pamp = 0.f;
    float clatEnv = 0.f, clatDec = 0.f;
    bool backfire = false;
    float fuel = 0.f;
    float altPh = 0.f;   // the alternator, in cycles
    float hunt = 0.f, huntPh = 0.f;
    // per block, from control()
    float pipeD = 300.f, fb = 0.5f, warp = 0.2f, drive = 1.f, width = 0.4f;
    float misfireP = 0.f, jitter = 0.f, bodyGain = 0.3f;
    float exhLevel = 1.f, blockLevel = 1.f;

    void reset(Context& ctx, int var) override {
        variant = var;
        float sr = ctx.sr;
        Rng& rng = *ctx.rng;
        const Spec& s = spec(var);
        pipe.clear();
        blockSpot.reset();
        tailSpot.reset();
        body.reset();
        for (int i = 0; i < 2; i++) blockM[i].reset();
        clatM.reset();
        excHp.reset(); pipeDamp.reset(); muffler.reset(); bodyEnv.reset();
        fuelLp.reset(); fuelLp2.reset(); outHp.reset();
        bodyBandL.reset(); bodyBandR.reset(); fanBand.reset();
        excHp.setFreq(sr, 18.f);
        outHp.setFreq(sr, 25.f);
        bodyEnv.setFreq(sr, 30.f);
        fuelLp.setFreq(sr, 20.f);
        fuelLp2.setFreq(sr, 20.f);
        // a low mode's gain at resonance is about 1 / sin(w): scale it out
        float bw = kTwoPi * s.blockHz / sr;
        blockM[0].set(sr, s.blockHz * rng.range(0.95f, 1.05f), 0.11f, bw);
        blockM[1].set(sr, s.blockHz * 2.37f * rng.range(0.95f, 1.05f), 0.06f, 0.5f * bw * 2.37f);
        static const float cr[3] = {1.f, 1.71f, 2.63f};
        for (int i = 0; i < 3; i++) clatM.m[i].set(sr, s.clatHz * cr[i] * rng.range(0.93f, 1.07f), 0.035f - 0.008f * i, 1.f);
        bodyBandL.set(sr, s.bodyHz, 0.9f);
        bodyBandR.set(sr, s.bodyHz * 1.07f, 0.9f);
        fanBand.set(sr, 900.f, 0.5f);
        // no two cylinders burn alike
        for (int i = 0; i < 12; i++) cylGain[i] = rng.range(-1.f, 1.f);
        rpm = rpmTarget = expmap(0.5f, s.rpmLo, s.rpmHi);
        rpmK = 1.f - std::exp(-1.f / (s.inertia * sr / kBlock));
        nCyl = cylCount(s.cylIdx);
        cyl = 0;
        firePh = rng.uni();
        nextAt = 1.f;
        px = 1.f; pamp = 0.f; pinc = 0.f;
        clatEnv = 0.f;
        clatDec = std::exp(-6.9f / (0.004f * sr));
        backfire = false;
        fuel = 0.f;
        altPh = 0.f;
        hunt = 0.f;
        huntPh = rng.uni();
        pipeD = s.pipeMs * 0.001f * sr;
        float az = rng.range(-0.35f, 0.35f);
        float side = rng.chance(0.5f) ? 1.f : -1.f;
        blockSpot.update(*ctx.space, az, 0.95f, true);
        tailSpot.update(*ctx.space, az + side * 0.25f, 1.05f, true);
        body.update(*ctx.space, 1.f, 0.6f);
        jump = true;
    }
    bool jump = true;

    void control(Context& ctx, const Controls& c) override {
        const Spec& s = spec(variant);
        float sr = ctx.sr;
        load = c.p[0];
        exhaust = c.p[2];
        rough = c.p[3];
        int idx = s.cylIdx + (int)std::floor((c.p[1] - 0.5f) * 8.f + 0.5f);
        nCyl = cylCount(idx);
        if (cyl >= nCyl) cyl = 0;

        // load drags the shaft down; a governed generator gives up less
        float sag = (variant == 0 ? 0.03f : 0.09f) * load;
        rpmTarget = expmap(c.amount, s.rpmLo, s.rpmHi) * (1.f - sag);
        if (jump) { rpm = rpmTarget; jump = false; }
        rpm += rpmK * (rpmTarget - rpm);
        // a governor hunting slowly about its speed, more as it gets rough
        huntPh += 0.35f * kBlock / sr;
        huntPh -= (float)(int)huntPh;
        hunt = (variant == 0 ? 0.012f : 0.006f) * rough * std::sin(kTwoPi * huntPh);

        // the pipe: open is louder, livelier and more warped
        fb = clampf(s.pipeFb + 0.35f * (exhaust - 0.5f), 0.1f, 0.88f);
        warp = 0.1f + 0.35f * exhaust;
        drive = 0.7f + 1.6f * load;
        muffler.setFreq(sr, s.mufflerHz * expmap(exhaust, 0.35f, 2.9f));
        pipeDamp.setFreq(sr, 1800.f + 3000.f * exhaust);
        exhLevel = s.exhLevel * (0.5f + exhaust);
        blockLevel = s.blockLevel;

        float fireHz = rpm / 60.f * (s.fourStroke ? 0.5f : 1.f) * nCyl;
        // pulse width as a share of the firing period: wider as the engine
        // speeds up, narrower and harder under load
        float share = clampf(0.28f + 0.35f * fireHz / 150.f, 0.25f, 0.75f) * (1.15f - 0.4f * load);
        width = clampf(share / std::max(1.f, fireHz), 0.0008f, 0.05f);
        // misfires: rare in a sound engine, common in a rough one; a
        // two-stroke at low revs skips firings ("four-stroking")
        misfireP = 0.002f + 0.09f * rough * rough * rough;
        if (variant == 3) misfireP += 0.06f * rough * (1.f - c.amount);
        jitter = 0.002f + 0.05f * rough * rough;
        bodyGain = s.bodyLevel * (0.5f + load);
        body.update(*ctx.space, 1.f, 0.6f);
    }

    static float sat(float x) {
        x = clampf(x, -3.f, 3.f);
        return x * (27.f + x * x) / (27.f + 9.f * x * x);
    }

    void fire(Context& ctx, Bus& bus, int n) {
        Rng& rng = *ctx.rng;
        const Spec& s = spec(variant);
        float amp = (1.f + 0.25f * rough * cylGain[cyl]) * (0.55f + 0.9f * load);
        // the mixture reaching this cylinder
        amp *= clampf(1.f + rough * 1.6f * fuel, 0.3f, 1.8f);
        bool mis = rng.chance(misfireP);
        if (mis) {
            amp *= 0.06f;
            bus.event[n] = 1;
            // unburnt fuel goes into the pipe and may go off there
            if (variant != 0 && rng.chance(0.25f + 0.5f * rough)) backfire = true;
        } else if (backfire) {
            amp *= 2.4f;
            backfire = false;
        }
        float w = width * (1.f + jitter * 4.f * rng.bi());
        px = 0.f;
        pinc = 1.f / std::max(4.f, w * ctx.sr);
        pamp = amp;
        clatEnv = std::min(3.f, clatEnv + amp * (0.6f + 0.8f * load) * rng.range(0.7f, 1.f));
        cyl = (cyl + 1) % nCyl;
        nextAt = 1.f + jitter * rng.gauss();
    }

    void process(Context& ctx, Bus& bus) override {
        float sr = ctx.sr;
        Rng& rng = *ctx.rng;
        const Spec& s = spec(variant);
        float r = rpm * (1.f + hunt);
        float fireInc = r / 60.f * (s.fourStroke ? 0.5f : 1.f) * nCyl / sr;
        // four poles: the alternator runs at rpm / 30
        float altInc = r / 30.f / sr;
        float gAlt = variant == 0 ? 0.05f + 0.08f * load : 0.f;
        float gFan = variant == 0 ? 0.25f : (variant == 2 ? 0.12f : 0.f);
        float gClat = 5.f;
        // lowpassed noise loses power as the rate rises
        float fuelScale = 12.f * std::sqrt(sr / 48000.f);

        for (int n = 0; n < kBlock; n++) {
            // the fuel stream, slow noise
            fuel = fuelLp2.lp(fuelLp.lp(rng.bi())) * fuelScale;
            firePh += fireInc;
            if (firePh >= nextAt) {
                firePh -= nextAt;
                fire(ctx, bus, n);
            }
            float e = 0.f;
            if (px < 1.f) {
                float sn = std::sin(kPi * px);
                e = pamp * sn * sn;
                px += pinc;
            }
            float noise = rng.bi();
            // combustion is not smooth: a little noise rides the pulse
            float ex = excHp.hp(e * (1.f + 0.35f * noise));

            // the exhaust: a warped circular waveguide with a soft clip
            float d = pipeD * (1.f + warp * e);
            float y = pipe.read(d);
            float v = ex * drive + fb * pipeDamp.lp(y);
            pipe.push(sat(v));
            float exh = muffler.lp(y * 0.8f + ex * 0.4f) * exhLevel;

            // the block's thud and the knock
            float blk = (blockM[0].step(ex) + blockM[1].step(ex)) * blockLevel * 1.4f;
            float clat = clatM.step(noise * clatEnv) * gClat * s.clatter;
            clatEnv *= clatDec;

            float alt = 0.f;
            if (gAlt > 0.f) {
                altPh += altInc;
                altPh -= (float)(int)altPh;
                float a = kTwoPi * altPh;
                alt = (std::sin(a) + 0.5f * std::sin(2.f * a) + 0.2f * std::sin(3.f * a) + 0.12f * std::sin(36.f * a)) * gAlt;
            }
            blockSpot.put(outHp.hp(blk + clat + alt), bus, n);
            tailSpot.put(exh, bus, n);

            // the chassis or hull, and a cooling fan, around the engine
            float env = bodyEnv.lp(e);
            float nl = rng.bi(), nr = rng.bi();
            float bl = bodyBandL.bp(nl) * (0.25f + 2.f * env) * bodyGain * 2.5f;
            float br = bodyBandR.bp(nr) * (0.25f + 2.f * env) * bodyGain * 2.5f;
            if (gFan > 0.f) {
                float f = fanBand.bp(nl - nr) * gFan;
                bl += f; br -= f;
            }
            body.put(bl, br, bus, n);
        }
    }
};

} // namespace locus
