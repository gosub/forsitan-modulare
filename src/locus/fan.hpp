// locus - Fan, after Farnell chapter 46.
//
// A fan is heard as a pulse at the blade-pass frequency (blades times the
// rotation) and the turbulence the blades leave behind. One rotor phase
// drives everything. The pulse is Farnell's 1 / (1 + k sin^2) shaper, a
// narrow positive bump once per blade; the blade noise is bandpassed noise
// modulated by the same pulse, its band swept up and down across each blade
// passage, the Doppler shift of the tip coming toward and going away from
// the listener (ch. 46). Fewer blades are louder and throb; more blades
// smooth into a hiss. No real rotor is balanced: each blade has its own
// weight and the whole turn wobbles once per revolution, so a subharmonic
// at the rotation rate sits under the blade tone; IMBALANCE scales that and
// brings episodes where the guard starts to tick once per turn (an event).
//
// The air the fan moves is a broadband bed around the listener, lowpassed
// lower for a slower fan, with TURBUL adding flutter and level. The
// placed sound can go through a duct: a delay line in damped feedback, the
// standing waves of a pipe of fixed length (DUCT is how live it is). An
// electric motor hums at twice the mains (magnetostriction, 100 Hz); the
// air conditioner adds its compressor, the extractor the whistle of its
// grille.
#pragma once

#include "engine.hpp"
#include "gens.hpp"

namespace locus {

struct Fan : Engine {
    const char* name() const override { return "Fan"; }
    const char* family() const override { return "City and machines"; }
    const char* amountLabel() const override { return "speed"; }
    const char* paramLabel(int i) const override {
        static const char* l[4] = {"blades", "turbul", "duct", "imbalance"};
        return l[i];
    }
    int variantCount() const override { return 4; }
    const char* variantName(int v) const override {
        static const char* n[4] = {"Fan", "Air conditioner", "Duct", "Extractor"};
        return n[v];
    }
    float trim() const override {
        static const float t[4] = {0.39f, 0.32f, 0.40f, 0.36f};
        return t[variant];
    }

    struct Spec {
        float rotLo, rotHi;   // rotation, Hz
        int bladeIdx;         // into kBlades
        float k;              // pulse narrowness
        float noiseHz;        // blade noise centre at the middle speed
        float noiseQ;
        float doppler;        // sweep depth, fraction of the centre
        float tonal, bladeNoise, air;
        float airHz;          // the bed's lowpass at the middle speed
        float ductMs, ductFb; // feedback at DUCT 0.5
        float ductLevel;
        float hum;            // the motor's 100 Hz
        float compressor;
        float whistle;
        float factor;         // how far the fan stands
    };
    static const Spec& spec(int v) {
        static const Spec s[4] = {
            // rot lo, hi, blades, k, noise Hz, Q, doppler, tonal, blade noise, air, air Hz,
            // duct ms, fb, level, hum, compressor, whistle, factor
            // Fan: a desk fan, five blades, on a stand nearby
            {9.f, 30.f, 3, 5.f, 700.f, 1.2f, 0.25f, 0.35f, 1.6f, 0.6f, 1800.f, 3.f, 0.12f, 0.6f, 0.04f, 0.f, 0.f, 0.7f},
            // Air conditioner: the outdoor unit, a slow three-bladed
            // propeller over a compressor
            {6.f, 17.f, 1, 4.f, 450.f, 0.9f, 0.2f, 0.37f, 2.4f, 0.8f, 1100.f, 6.f, 0.22f, 0.7f, 0.12f, 1.f, 0.f, 1.1f},
            // Duct: a fan somewhere up a ventilation duct, heard at the vent
            {14.f, 40.f, 6, 6.f, 900.f, 1.f, 0.15f, 0.21f, 1.f, 0.72f, 900.f, 17.f, 0.72f, 1.2f, 0.05f, 0.f, 0.f, 1.f},
            // Extractor: a small, fast kitchen extractor behind a grille
            {24.f, 62.f, 5, 6.f, 1600.f, 1.4f, 0.18f, 0.36f, 1.5f, 0.6f, 3000.f, 4.5f, 0.45f, 0.8f, 0.06f, 0.f, 0.16f, 0.8f},
        };
        return s[v];
    }
    static int bladeCount(int i) {
        static const int k[9] = {2, 3, 4, 5, 6, 7, 9, 11, 13};
        return k[std::min(std::max(i, 0), 8)];
    }

    static const int kDuct = 16384; // 42 ms at 384 kHz
    Ring<kDuct> duct;
    OnePole ductLp, ductHp;
    Svf bladeBand, whistleBand;
    Pink pinkL, pinkR;
    OnePole airL1, airL2, airR1, airR2, flutterLp, flutterLp2;
    Spot spot;
    Bed bed;
    Mode guard[2];
    float bladeDev[13];

    int variant = 0;
    float rot = 15.f, rotTarget = 15.f, rotK = 0.f, rotMid = 15.f;
    double rotPh = 0.0;
    float humPh = 0.f, compPh = 0.f;
    int nBlades = 5;
    float turbul = 0.5f, ductAmt = 0.5f, imbalance = 0.5f;
    float wobPh0 = 0.f;
    float fb = 0.2f, ductD = 100.f;
    float pMean = 0.4f, kNow = 5.f;
    float tonalGain = 0.f, airGain = 0.f;
    // imbalance episodes
    Drift wobble;
    bool rattling = false;
    float guardEnv = 0.f;
    float flutter = 0.f;
    bool jump = true;

    void reset(Context& ctx, int var) override {
        variant = var;
        float sr = ctx.sr;
        Rng& rng = *ctx.rng;
        const Spec& s = spec(var);
        duct.clear();
        ductLp.reset(); ductHp.reset();
        ductLp.setFreq(sr, 2500.f);
        ductHp.setFreq(sr, 30.f);
        bladeBand.reset(); whistleBand.reset();
        pinkL = Pink(); pinkR = Pink();
        airL1.reset(); airL2.reset(); airR1.reset(); airR2.reset();
        flutterLp.reset(); flutterLp2.reset();
        flutterLp.setFreq(sr, 4.f);
        flutterLp2.setFreq(sr, 4.f);
        spot.reset();
        bed.reset();
        guard[0].reset(); guard[1].reset();
        float gh = rng.range(2200.f, 3000.f);
        guard[0].set(sr, gh, 0.04f, 1.f);
        guard[1].set(sr, gh * rng.range(1.5f, 1.8f), 0.03f, 0.8f);
        // no two blades are alike
        for (int i = 0; i < 13; i++) bladeDev[i] = rng.bi();
        rotMid = expmap(0.5f, s.rotLo, s.rotHi);
        rot = rotTarget = rotMid;
        rotK = 1.f - std::exp(-1.f / (1.5f * sr / kBlock));
        rotPh = rng.uni();
        humPh = 0.f;
        compPh = rng.uni();
        nBlades = bladeCount(s.bladeIdx);
        wobPh0 = rng.uni();
        wobble.set(sr / kBlock, 0.6f);
        wobble.reset(0.f);
        rattling = false;
        guardEnv = 0.f;
        flutter = 0.f;
        ductD = s.ductMs * 0.001f * sr * rng.range(0.95f, 1.05f);
        spot.update(*ctx.space, rng.range(-0.4f, 0.4f), s.factor, true);
        bed.update(*ctx.space, 1.f, 0.9f);
        jump = true;
    }

    void control(Context& ctx, const Controls& c) override {
        const Spec& s = spec(variant);
        float sr = ctx.sr;
        int idx = s.bladeIdx + (int)std::floor((c.p[0] - 0.5f) * 6.f + 0.5f);
        nBlades = bladeCount(idx);
        turbul = c.p[1];
        ductAmt = c.p[2];
        imbalance = c.p[3];
        rotTarget = expmap(c.amount, s.rotLo, s.rotHi);
        if (jump) { rot = rotTarget; jump = false; }
        rot += rotK * (rotTarget - rot);

        kNow = s.k;
        pMean = 1.f / std::sqrt(1.f + kNow);
        // many blades are quieter (ch. 46)
        float sp = rot / rotMid;
        tonalGain = s.tonal * 2.2f / std::sqrt((float)nBlades) * sp;
        airGain = s.air * sp * sp * (0.5f + 1.2f * turbul);
        float airHz = clampf(s.airHz * sp, 200.f, 12000.f);
        airL1.setFreq(sr, airHz); airL2.setFreq(sr, airHz);
        airR1.setFreq(sr, airHz * 1.1f); airR2.setFreq(sr, airHz * 1.1f);
        fb = clampf(s.ductFb + 1.4f * (ductAmt - 0.5f), 0.f, 0.93f);
        whistleBand.set(sr, 2100.f * sp, 35.f);
        bed.update(*ctx.space, 1.f, 0.9f);

        // imbalance: a slow drift; above a threshold the guard ticks
        float w = wobble.tick(sr / kBlock, *ctx.rng, 4.f);
        float on = w * imbalance * 1.6f;
        if (!rattling && on > 0.7f) rattling = true;
        if (rattling && on < 0.55f) rattling = false;
    }

    void process(Context& ctx, Bus& bus) override {
        float sr = ctx.sr;
        Rng& rng = *ctx.rng;
        const Spec& s = spec(variant);
        float sp = rot / rotMid;
        double inc = rot / sr;
        float N = (float)nBlades;
        float fc0 = s.noiseHz * sp;
        float humInc = 100.f / sr;
        float compInc = 48.3f / sr; // the compressor's induction motor, with slip
        float wobDepth = 0.45f * imbalance;
        float ductLevel = s.ductLevel * (0.4f + 1.2f * ductAmt);
        float guardDec = std::exp(-6.9f / (0.004f * sr));
        // lowpassed noise loses power as the rate rises
        float flutterScale = 40.f * std::sqrt(sr / 48000.f);

        for (int n = 0; n < kBlock; n++) {
            double prev = rotPh;
            rotPh += inc;
            if (rotPh >= 1.0) rotPh -= 1.0;
            float ph = (float)rotPh;
            // the guard ticks once a turn while the rotor wobbles
            if (rattling && prev < 0.3 && rotPh >= 0.3) {
                guardEnv = 0.6f + 0.4f * rng.uni();
                bus.event[n] = 1;
            }
            float bp = ph * N;
            int j = (int)bp;
            float pb = bp - (float)j;
            float sn = std::sin(kPi * pb);
            float pulse = 1.f / (1.f + kNow * sn * sn);
            float gj = 1.f + 0.6f * imbalance * bladeDev[j % 13];
            float wob = 1.f + wobDepth * std::sin(kTwoPi * (ph + wobPh0));
            float tonal = (pulse - pMean) * gj * wob * tonalGain;

            // the blade noise, its band swept across each passage
            float fc = fc0 * (1.f + s.doppler * std::cos(kTwoPi * pb));
            bladeBand.set(sr, fc, s.noiseQ);
            float white = rng.bi();
            float bn = bladeBand.bpNorm(white) * (0.3f + pulse * gj) * wob * s.bladeNoise * sp;

            // the motor and the extras
            float extra = 0.f;
            humPh += humInc;
            humPh -= (float)(int)humPh;
            extra += std::sin(kTwoPi * humPh) * s.hum;
            if (s.compressor > 0.f) {
                compPh += compInc;
                compPh -= (float)(int)compPh;
                float th = kTwoPi * compPh;
                float cp = std::sin(th) + 0.6f * std::sin(2.f * th + 0.5f) + 0.35f * std::sin(3.f * th) + 0.2f * std::sin(5.f * th);
                cp += white * 0.25f * (1.f + std::sin(th));
                extra += cp * 0.12f * s.compressor;
            }
            if (s.whistle > 0.f) extra += whistleBand.bp(white) * 0.6f * s.whistle * sp * (0.3f + turbul);
            float g = 0.f;
            if (guardEnv > 1e-4f) {
                float gx = rng.bi() * guardEnv;
                g = (guard[0].step(gx) + guard[1].step(gx)) * 1.5f;
                guardEnv *= guardDec;
            } else {
                g = guard[0].step(0.f) + guard[1].step(0.f);
            }

            // through the duct: standing waves in a pipe
            float x = tonal + bn;
            float dy = duct.read(ductD);
            duct.push(x + fb * ductLp.lp(dy));
            float placed = x * (1.f - 0.5f * fb) + ductHp.hp(dy) * ductLevel + extra + g * 0.4f;
            spot.put(placed, bus, n);

            // the moving air around the listener, with flutter
            flutter = flutterLp2.lp(flutterLp.lp(rng.bi())) * flutterScale;
            float fl = clampf(1.f + turbul * flutter, 0.2f, 2.5f);
            float al = airL2.lp(airL1.lp(pinkL.step(rng.bi()))) * airGain * fl;
            float ar = airR2.lp(airR1.lp(pinkR.step(rng.bi()))) * airGain * fl;
            bed.put(al, ar, bus, n);
        }
    }
};

} // namespace locus
