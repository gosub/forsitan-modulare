// locus - Electric, after Farnell chapter 39.
//
// What Farnell models is a high-voltage transformer with bad insulation:
// it hums, it arcs, and now and then it snaps.
//   hum      the mains (exactly 50 or 60 Hz, a double-precision phase) and
//            its harmonics, built additively by the sine recurrence so every
//            partial is an exact multiple at any sample rate. Induction
//            rectifies the vibration, so twice the mains leads; HARMONICS
//            tilts the series from a dull hum to a bright one. Two copies of
//            it, from two parts that slip in and out of phase (ch. 39: a
//            slowly shifting spectrum) sit at two places; UNSTABLE moves
//            the slip and Farnell's random LFO (lowpassed noise, squared)
//            on the level. BUZZ drives it into a clip, laminations
//            rattling.
//   arcing   Farnell's chirp impulses: a reversed phasor at twice the mains,
//            magnified by a slowly wandering factor so only its first part
//            survives, squared and swept through a cosine, a few cycles of
//            rising pitch per half cycle of the mains; switched by a random
//            gate and by the hum's own swell, then through a short comb
//            whose delay follows the LFO (BUZZ)
//   snaps    a quartic burst of noise and a sine swept from 7 kHz down,
//            through a four-band spark formant peaking at 720 Hz and a
//            gentle band at 2.5 kHz. They come as the hum swells past a
//            threshold (the relaxation cycle) and at random (CRACKLE); each
//            is an event
//   corona   along a line, noise that sizzles at the peaks of the voltage,
//            a Bed around the listener (the mains variants)
// Radio static is the same electricity heard through a receiver: band
// limited hiss with slow fading, crackles of distant lightning (sferics,
// their sizes spread by Farnell's bilinear exponential, the big ones are
// events), heterodyne whistles drifting where stations beat, and the mains
// hum breaking through.
#pragma once

#include "engine.hpp"
#include "gens.hpp"

namespace locus {

struct Electric : Engine {
    const char* name() const override { return "Electric"; }
    const char* family() const override { return "City and machines"; }
    const char* amountLabel() const override { return "intensity"; }
    const char* paramLabel(int i) const override {
        static const char* l[4] = {"harmonics", "buzz", "unstable", "crackle"};
        return l[i];
    }
    int variantCount() const override { return 5; }
    const char* variantName(int v) const override {
        static const char* n[5] = {"Mains 50 Hz", "Mains 60 Hz", "Neon", "Transformer", "Radio static"};
        return n[v];
    }
    float trim() const override {
        static const float t[5] = {0.2f, 0.2f, 0.18f, 0.172f, 0.82f};
        return t[variant];
    }

    struct Spec {
        float mains;
        float fund, even, odd;   // weights of the fundamental, the even and odd harmonics
        float slopeLo, slopeHi;  // spectral tilt at HARMONICS 1 and 0
        float drive;             // clip drive at BUZZ 0.5
        float arc;               // arcing level
        float snapRate;          // random snaps per second at CRACKLE 0.5
        float corona;
        float spread;            // how far apart the two parts stand
        float factor;
        float flicker;
    };
    static const Spec& spec(int v) {
        static const Spec s[5] = {
            {50.f, 0.35f, 1.f, 0.45f, 0.3f, 2.2f, 1.2f, 0.25f, 0.05f, 1.f, 0.35f, 1.3f, 0.f},
            {60.f, 0.35f, 1.f, 0.45f, 0.3f, 2.2f, 1.2f, 0.25f, 0.05f, 1.f, 0.35f, 1.3f, 0.f},
            // Neon: a sign's transformer, bright buzz, arcing, flicker
            {50.f, 0.15f, 1.f, 0.9f, 0.15f, 1.4f, 2.2f, 1.f, 0.12f, 0.f, 0.08f, 0.8f, 1.f},
            // Transformer: a substation, deep and even, very steady
            {50.f, 0.12f, 1.f, 0.15f, 0.6f, 2.6f, 1.0f, 0.06f, 0.03f, 0.f, 0.3f, 1.1f, 0.f},
            // Radio static: a receiver between stations
            {50.f, 0.5f, 1.f, 0.7f, 0.5f, 1.8f, 1.f, 0.f, 0.f, 0.f, 0.f, 0.9f, 0.f},
        };
        return s[v];
    }

    static const int kHarm = 48;
    float a[kHarm + 1];
    int nHarm = 40;
    double hPh = 0.0;
    float slip = 0.f, slipK = 0.f;
    Drift slipDrift, gateDrift, chirpDrift, flickDrift, fadeDrift;
    OnePole lfoA, lfoB, gateSlew;
    float lfo = 0.f;
    Spot spotA, spotB, arcSpot;
    Bed corona;
    OnePole coronaHp, coronaHpR;
    // the comb on the arcing
    static const int kComb = 16384;
    Ring<kComb> comb;
    OnePole combLp;
    float combD = 600.f;
    bool above = false;
    float refractory = 0.f;
    float snapTimer = 1.f;

    struct Snap {
        bool on = false;
        float x = 0.f, inc = 0.f, amp = 0.f, ph = 0.f;
        PdBp band[4];
        Svf soft;
        Spot spot;
        float weight() const { return on ? amp * (1.f - x) : 0.f; }
    };
    Pool<Snap, 4> snaps;

    // radio
    Svf radioBand, radioBand2;
    OnePole radioLp, radioHp;
    float sfericTimer = 0.f;
    struct Sferic {
        bool on = false;
        float env = 0.f, dec = 0.f;
        float weight() const { return env; }
    };
    Pool<Sferic, 8> sferics;
    static const int kWhistles = 3;
    float wPh[kWhistles], wHz[kWhistles], wBase[kWhistles], wAmp[kWhistles];
    Drift wDrift[kWhistles];
    float storm = 0.5f;

    int variant = 0;
    float intensity = 0.5f, harmonics = 0.5f, buzz = 0.5f, unstable = 0.5f, crackle = 0.5f;
    float level = 1.f, drive = 1.f, arcLevel = 0.f, flick = 1.f, flickTarget = 1.f;
    float fade = 1.f;

    void reset(Context& ctx, int var) override {
        variant = var;
        float sr = ctx.sr;
        Rng& rng = *ctx.rng;
        float br = sr / kBlock;
        hPh = 0.0;
        slip = 0.7f;
        slipDrift.set(br, 2.f); slipDrift.reset(0.5f);
        gateDrift.set(br, 0.05f); gateDrift.reset(0.f);
        chirpDrift.set(br, 1.5f); chirpDrift.reset(0.5f);
        flickDrift.set(br, 0.03f); flickDrift.reset(1.f);
        fadeDrift.set(br, 1.2f); fadeDrift.reset(0.7f);
        lfoA.reset(); lfoB.reset();
        lfoA.setFreq(sr, 2.f); lfoB.setFreq(sr, 2.f);
        gateSlew.reset();
        gateSlew.setFreq(sr, 40.f);
        lfo = 0.f;
        spotA.reset(); spotB.reset(); arcSpot.reset();
        corona.reset();
        coronaHp.reset(); coronaHpR.reset();
        coronaHp.setFreq(sr, 2500.f); coronaHpR.setFreq(sr, 2500.f);
        comb.clear();
        combLp.reset();
        combLp.setFreq(sr, 5000.f);
        above = false;
        refractory = 0.f;
        snapTimer = rng.expo(3.f);
        snaps.clear();
        for (int i = 0; i < 4; i++) { snaps.v[i].spot.reset(); snaps.v[i].soft.reset(); for (int k = 0; k < 4; k++) snaps.v[i].band[k].reset(); }
        radioBand.reset(); radioBand2.reset(); radioLp.reset(); radioHp.reset();
        radioBand.set(sr, 1300.f, 0.45f);
        radioBand2.set(sr, 2600.f, 0.8f);
        radioLp.setFreq(sr, 4500.f);
        radioHp.setFreq(sr, 180.f);
        sferics.clear();
        sfericTimer = rng.expo(0.1f);
        for (int i = 0; i < kWhistles; i++) {
            wPh[i] = 0.f;
            wBase[i] = rng.range(600.f, 3200.f);
            wHz[i] = wBase[i];
            wAmp[i] = rng.range(0.3f, 1.f);
            wDrift[i].set(br, 1.5f);
            wDrift[i].reset(0.5f);
        }
        storm = 0.5f;
        flick = flickTarget = 1.f;
        fade = 1.f;
        const Spec& s = spec(var);
        float az = rng.range(-0.3f, 0.3f);
        spotA.update(*ctx.space, az - s.spread, s.factor, true);
        spotB.update(*ctx.space, az + s.spread, s.factor * 1.1f, true);
        arcSpot.update(*ctx.space, az + rng.range(-0.1f, 0.1f), s.factor * 0.95f, true);
        corona.update(*ctx.space, 1.4f, 1.f);
        combD = 0.015f * sr;
        slipK = 0.f;
        harmonics = -1.f; // the weights are computed at the first control
    }

    void weights(float sr) {
        const Spec& s = spec(variant);
        float slope = lerpf(s.slopeHi, s.slopeLo, harmonics);
        // partials up to 3.5 kHz and well under Nyquist, tapered at the top
        float top = std::min(3500.f + 4000.f * harmonics, 0.42f * sr);
        nHarm = std::min(kHarm, (int)(top / s.mains));
        float sum = 0.f;
        a[0] = 0.f;
        for (int k = 1; k <= kHarm; k++) {
            float w = 0.f;
            if (k <= nHarm) {
                float par = k == 1 ? s.fund : (k % 2 ? s.odd : s.even);
                // the series is counted from the 100 Hz line, which leads
                float kk = k == 1 ? 1.f : (float)k * 0.5f;
                w = par * std::pow(kk, -slope);
                float edge = (float)(nHarm - k) / std::max(1.f, nHarm * 0.25f);
                w *= clampf(edge, 0.f, 1.f);
            }
            a[k] = w;
            sum += w * w;
        }
        float norm = 1.f / std::sqrt(std::max(1e-9f, sum));
        for (int k = 1; k <= kHarm; k++) a[k] *= norm;
    }

    void control(Context& ctx, const Controls& c) override {
        const Spec& s = spec(variant);
        float sr = ctx.sr;
        Rng& rng = *ctx.rng;
        float br = sr / kBlock;
        intensity = c.amount;
        if (std::fabs(c.p[0] - harmonics) > 0.002f) { harmonics = c.p[0]; weights(sr); }
        buzz = c.p[1];
        unstable = c.p[2];
        crackle = c.p[3];
        level = expmap(intensity, 0.2f, 1.8f) / 0.6f;
        drive = s.drive * expmap(buzz, 0.3f, 3.3f);
        arcLevel = s.arc * buzz * 6.f * (0.3f + intensity);

        // the slip between the two parts: steady when stable, wandering
        // round when not
        float sd = slipDrift.tick(br, rng, 3.f - 2.5f * unstable);
        slip = 0.7f + unstable * 2.6f * (sd - 0.5f) * kPi;
        // a tube flickering: the level drops out now and then
        if (s.flicker > 0.f) {
            float fd = flickDrift.tick(br, rng, 0.25f);
            flickTarget = fd < 0.12f * unstable * s.flicker ? 0.15f : 1.f;
        }
        flick += (flickTarget - flick) * 0.5f;
        // the comb's delay follows the LFO
        combD = (0.012f + 0.012f * clampf(lfo, 0.f, 1.f)) * sr;

        if (variant == 4) {
            float fd = fadeDrift.tick(br, rng, 2.5f);
            fade = 1.f - unstable * 0.85f * (1.f - fd);
            storm = 0.2f + 1.6f * gateDrift.tick(br, rng, 3.f);
            for (int i = 0; i < kWhistles; i++) {
                float d = wDrift[i].tick(br, rng, 2.f);
                wHz[i] = wBase[i] * (1.f + 0.4f * unstable * (d - 0.5f));
            }
        }
    }

    void fireSnap(Context& ctx, Bus& bus, int n, float amp) {
        Rng& rng = *ctx.rng;
        float sr = ctx.sr;
        Snap* sn = snaps.grab(ctx.cap(4));
        sn->on = true;
        sn->x = 0.f;
        sn->inc = 1.f / (rng.range(0.12f, 0.2f) * sr);
        sn->amp = amp;
        sn->ph = 0.f;
        // the formant of a spark in a small metal box, shifted per spark
        static const float fr[4] = {0.5f, 1.f, 2.f, 4.f};
        float base = 720.f * rng.range(0.85f, 1.15f);
        for (int k = 0; k < 4; k++) { sn->band[k].reset(); sn->band[k].set(sr, base * fr[k], 6.f); }
        sn->soft.reset();
        sn->soft.set(sr, 2500.f, 0.7f);
        sn->spot.reset();
        const Spec& s = spec(variant);
        sn->spot.update(*ctx.space, rng.range(-0.5f, 0.5f), s.factor * rng.range(0.85f, 1.15f), true);
        bus.event[n] = 1;
    }

    static float sat(float x) {
        x = clampf(x, -3.f, 3.f);
        return x * (27.f + x * x) / (27.f + 9.f * x * x);
    }

    void process(Context& ctx, Bus& bus) override {
        if (variant == 4) processRadio(ctx, bus);
        else processMains(ctx, bus);
    }

    // twice the sum of a[k] sin(k th), by the recurrence
    float series(float th) const {
        float s1 = std::sin(th), c2 = 2.f * std::cos(th);
        float sm2 = 0.f, sm1 = s1;
        float y = a[1] * s1;
        for (int k = 2; k <= nHarm; k++) {
            float sk = c2 * sm1 - sm2;
            y += a[k] * sk;
            sm2 = sm1; sm1 = sk;
        }
        return y;
    }

    void processMains(Context& ctx, Bus& bus) {
        float sr = ctx.sr;
        Rng& rng = *ctx.rng;
        const Spec& s = spec(variant);
        double inc = (double)s.mains / sr;
        float dNorm = 1.f / sat(drive * 0.7f + 0.01f) * 0.7f;
        float snapP = s.snapRate * expmap(crackle, 0.05f, 20.f) * (0.3f + 1.4f * intensity);
        float gCorona = s.corona * 1.6f * (0.2f + 0.8f * crackle) * level;
        float br = sr / kBlock;
        // a substation is steadier than a sign or a line
        float wobble = variant == 3 ? 0.25f : 0.8f;
        // lowpassed noise loses power as the rate rises
        float lfoScale = 150.f * std::sqrt(sr / 48000.f);
        // the arcing's colour and its gate, once a block
        float mag = 3.f + 4.f * chirpDrift.tick(br, rng, 6.f);
        float gate = gateDrift.tick(br, rng, 0.35f);
        float gateOpen = gate > 0.55f - 0.3f * buzz ? 1.f : 0.f;

        for (int n = 0; n < kBlock; n++) {
            hPh += inc;
            if (hPh >= 1.0) hPh -= 1.0;
            float th = (float)(kTwoPi * hPh);
            // Farnell's random LFO: lowpassed noise, squared, boosted
            float l = lfoB.lp(lfoA.lp(rng.bi())) * lfoScale;
            lfo = std::min(2.5f, l * l);
            float swell = 1.f + unstable * wobble * (lfo - 0.5f);
            float h1 = series(th);
            float h2 = series(th + slip);
            float g = level * swell * flick;
            float y1 = sat(h1 * drive) * dNorm * g;
            float y2 = sat(h2 * drive) * dNorm * g;

            // the relaxation: as the hum swells the arcing opens, and past a
            // higher level a big spark goes
            refractory -= 1.f / sr;
            float sw = lfo * (0.5f + intensity);
            if (!above && sw > 1.2f && refractory <= 0.f) {
                above = true;
                if (crackle > 0.05f && rng.chance(0.3f + 0.6f * crackle)) {
                    fireSnap(ctx, bus, n, rng.range(0.5f, 1.f));
                    refractory = 0.4f;
                }
            }
            if (above && sw < 0.8f) above = false;
            snapTimer -= 1.f / sr;
            if (snapTimer <= 0.f) {
                snapTimer = rng.expo(1.f / std::max(0.01f, snapP));
                if (crackle > 0.02f) fireSnap(ctx, bus, n, rng.range(0.3f, 1.f));
            }

            // arcing: chirp impulses on a reversed phasor at twice the mains
            float arc = 0.f;
            if (arcLevel > 0.f) {
                float ph2 = 2.f * (float)hPh;
                ph2 -= (float)(int)ph2;
                float u = (1.f - ph2) * mag;
                if (u < 1.f) {
                    float q = 0.1f + u;
                    arc = std::cos(kTwoPi * 12.f * q * q) * (1.f - u);
                }
                float open = gateSlew.lp(gateOpen * clampf(0.3f + sw, 0.f, 1.5f));
                arc *= open * arcLevel;
            }
            float cy = comb.read(combD);
            comb.push(arc + 0.5f * combLp.lp(cy));
            arcSpot.put((arc + cy * 0.6f) * level * flick, bus, n);

            spotA.put(y1, bus, n);
            spotB.put(y2, bus, n);

            // corona along a line: sizzle at the voltage's peaks
            if (gCorona > 0.f) {
                float sv = std::sin(th);
                float pk = sv * sv; pk *= pk; pk *= pk;
                float cl = coronaHp.hp(rng.bi()) * pk * gCorona;
                float cr = coronaHpR.hp(rng.bi()) * pk * gCorona;
                corona.put(cl, cr, bus, n);
            }

            for (int i = 0; i < snaps.size(); i++) {
                Snap& sn = snaps.v[i];
                if (!sn.on) continue;
                float u = 1.f - sn.x;
                float u2 = u * u, u4 = u2 * u2;
                float noise = rng.bi() * u4 * u4;
                float f = 20.f + 7000.f * u2 * u;
                sn.ph += f / sr;
                sn.ph -= (float)(int)sn.ph;
                float x = noise + std::sin(kTwoPi * sn.ph) * u4 * 0.6f;
                float b = sn.band[0].step(x) * 0.5f + sn.band[1].step(x) + sn.band[2].step(x) * 0.6f + sn.band[3].step(x) * 0.35f;
                float yv = (b * 3.f + sn.soft.bpNorm(x) * 0.5f) * sn.amp * 4.5f;
                sn.x += sn.inc;
                if (sn.x >= 1.f) sn.on = false;
                sn.spot.put(yv, bus, n);
            }
        }
    }

    void processRadio(Context& ctx, Bus& bus) {
        float sr = ctx.sr;
        Rng& rng = *ctx.rng;
        const Spec& s = spec(variant);
        double inc = (double)s.mains / sr;
        float hiss = 0.5f * level;
        float rate = expmap(crackle, 2.f, 120.f) * storm * (0.4f + intensity);
        float gHum = buzz * buzz * 0.6f;
        float gWhistle = harmonics * harmonics * 0.25f;

        for (int n = 0; n < kBlock; n++) {
            hPh += inc;
            if (hPh >= 1.0) hPh -= 1.0;
            float th = (float)(kTwoPi * hPh);
            float white = rng.bi();
            float x = white * hiss * fade;

            // sferics: distant lightning, sizes from the bilinear exponential
            sfericTimer -= 1.f / sr;
            if (sfericTimer <= 0.f) {
                sfericTimer = rng.expo(1.f / std::max(0.1f, rate));
                Sferic* sf = sferics.grab(ctx.cap(8));
                sf->on = true;
                float m = std::fabs(bilexp(rng)) * 8.f;
                sf->env = m * (0.6f + intensity);
                sf->dec = std::exp(-6.9f / (rng.range(0.0005f, 0.004f) * (1.f + 8.f * m) * sr));
                if (m > 1.2f) bus.event[n] = 1;
            }
            for (int i = 0; i < sferics.size(); i++) {
                Sferic& sf = sferics.v[i];
                if (!sf.on) continue;
                x += rng.bi() * sf.env;
                sf.env *= sf.dec;
                if (sf.env < 1e-4f) sf.on = false;
            }

            // the mains breaking through: a hum, and the hiss buzzing at 100 Hz
            float sv = std::sin(th);
            x *= 1.f + buzz * 0.8f * (sv * sv - 0.5f);
            float hum = series(th) * gHum;

            // heterodyne whistles
            float w = 0.f;
            for (int i = 0; i < kWhistles; i++) {
                wPh[i] += wHz[i] / sr;
                wPh[i] -= (float)(int)wPh[i];
                w += std::sin(kTwoPi * wPh[i]) * wAmp[i];
            }
            w *= gWhistle * fade;

            // the receiver's band and its little speaker
            float y = radioBand.bpNorm(x) + 0.5f * radioBand2.bpNorm(x);
            y = radioLp.lp(radioHp.hp(y + w + hum));
            spotA.put(sat(y * 1.2f), bus, n);
        }
    }
};

} // namespace locus
