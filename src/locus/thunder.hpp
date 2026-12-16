// locus - Thunder, after Farnell chapter 40.
//
// Thunder is built in layers, each a cheap stand-in for one part of what a
// listener receives from a tortuous bolt, mixed with staggered starts:
//   clatter   the book's strike pattern (fig. 40.5): an accumulator grows by
//             a random 0..9.9 ms each step and is also the wait to the next
//             step, until it passes a limit; each step fires one of four
//             round-robin noise bursts through two wide bands (f and f/2,
//             f = 100..1300 Hz), bright and short at first, dull and long
//             (a fifth-power decay, 50 ms to 3 s) as the energy runs down
//   crack     only for near strikes: an N-wave (the shock's own shape,
//             fig. 40.3) and a short tearing run of sharp clicks, the
//             "incredibly loud and sharp bang" the book leaves as an exercise
//   rumble    the book's rumble signature (fig. 40.8): a slow noise drives a
//             phasor whose falling edges sample a second slow noise; the
//             held value is a slope, integrated into a wandering ramp whose
//             absolute value goes through a parabolic shaper, so the rumble
//             is a train of rounded pulses of random width; three of them,
//             rolled by a slow random swell (loud bangs between silences),
//             the image drifting along the bolt as the later parts arrive
//   after     the book's afterimage (fig. 40.9): noise gated by a lowpassed
//             noise gained by 80 and clipped, banded at 300 Hz, 200 ms late
//   deep      noise lowpassed at 80 Hz, overdriven, smoothed again, starting
//             a second in and swelling toward the end (fig. 40.10)
//   echoes    the box of delays (fig. 40.11): taps on one shared line, early
//             ones brighter and to one side, late ones duller and to the
//             other, run at about 16 kHz since nothing in them is higher
// Each strike draws a distance: near ones are loud, bright and crack, far
// ones are a low roll that lasts longer.
#pragma once

#include "engine.hpp"
#include "gens.hpp"

namespace locus {

struct Thunder : Engine {
    const char* name() const override { return "Thunder"; }
    const char* family() const override { return "Air and fire"; }
    const char* amountLabel() const override { return "rate"; }
    const char* paramLabel(int i) const override {
        static const char* l[4] = {"power", "rumble", "crack", "echo"};
        return l[i];
    }
    float trim() const override { return 1.1f; }

    // a smooth random value in -1..1: a new target every `seg` seconds,
    // eased between targets
    struct Slow {
        float a = 0.f, b = 0.f, t = 0.f;
        void reset(Rng& rng) { a = rng.bi(); b = rng.bi(); t = rng.uni(); }
        float tick(float dt, float seg, Rng& rng) {
            t += dt / seg;
            while (t >= 1.f) { t -= 1.f; a = b; b = rng.bi(); }
            float s = t * t * (3.f - 2.f * t);
            return a + (b - a) * s;
        }
    };

    // fig. 40.8, one rumble signature
    struct Roll {
        Slow rate, slope;
        float ph = 0.f, s = 0.f, pos = 0.f, smax = 40.f;
        float fph = 10.f, sl = 0.f;
        void reset(Rng& rng, float sm) {
            rate.reset(rng); slope.reset(rng);
            ph = rng.uni(); pos = rng.uni(); smax = sm;
            s = rng.bi() * sm;
            fph = 10.f; sl = 0.f;
        }
        void block(float dtb, Rng& rng) {
            fph = 6.f + 30.f * std::max(0.f, rate.tick(dtb, 0.25f, rng));
            sl = slope.tick(dtb, 0.09f, rng);
        }
        float step(float isr) {
            ph += fph * isr;
            if (ph >= 1.f) { ph -= 1.f; s = sl * smax; }
            pos += s * isr;
            if (pos > 1000.f) pos -= 1000.f;
            if (pos < -1000.f) pos += 1000.f;
            float a = std::fabs(pos);
            float f = a - (float)(int)a;
            return 4.f * f * (1.f - f) - 0.6667f;
        }
    };

    struct Clatter {
        bool on = false;
        PdBp a, b;
        Burst env;
        float amp = 0.f;
    };

    struct Strike {
        bool on = false;
        float t = 0.f;       // seconds since the strike
        float u = 0.5f;      // distance, 0 near .. 1 far
        float pw = 0.5f;     // energy
        float L = 8.f;       // rumble length, s
        float az0 = 0.f, az1 = 0.f, bright = 1.f, gain = 1.f;
        // the strike pattern
        bool pattern = false;
        float next = 0.f, acc = 1.f, limit = 100.f, t0 = 0.f, pPow = 1.f;
        int rr = 0, restrikes = 0;
        float restrikeAt = 0.f;
        Clatter cl[4];
        // the crack
        float nx = 1.f, ninc = 0.f, namp = 0.f;
        float tearLeft = 0.f, tearGap = 0.f, tearAmp = 0.f;
        Parabola tick;
        float tickSign = 1.f;
        // rumble
        Roll roll[3];
        Slow swell;
        OnePole rlp1, rlp2, rhp;
        // deep
        OnePole d1, d2, d3;
        // afterimage
        OnePole amod;
        PdBp aband;
        // envelopes at block rate, ramped across the block
        float eR0 = 0.f, eR1 = 0.f, eD0 = 0.f, eD1 = 0.f, eA0 = 0.f, eA1 = 0.f;
        float end = 10.f;
        Spot spotC, spotR;
        float weight() const { return gain * pw * std::exp(-t / std::max(0.5f, L)); }
    };

    static const int kStrikes = 6;
    Pool<Strike, kStrikes> strikes;

    // the shared echo line, decimated to fsd <= 16 kHz
    static const int kEcho = 65536;
    static const int kTaps = 16;
    float echoBuf[kEcho];
    int ew = 0, ds = 3, dcount = 0;
    float fsd = 16000.f, dacc = 0.f;
    OnePole preL;          // before decimation
    OnePole upL1, upL2, upR1, upR2; // after
    float holdL = 0.f, holdR = 0.f;
    struct Tap { int d = 0; float g = 0.f, gl = 0.f, gr = 0.f; Svf bp; };
    Tap taps[kTaps];
    int nTaps = 8;
    Bed bedEcho, bedDeep;

    float rate = 0.5f, power = 0.5f, rumble = 0.5f, crack = 0.5f, echo = 0.5f;
    float timer = 1.f;
    float nk = 1.f;  // noise level scale so bands do not thin out at high rates
    float isr = 1.f / 48000.f;

    void reset(Context& ctx, int) override {
        float sr = ctx.sr;
        Rng& rng = *ctx.rng;
        isr = 1.f / sr;
        nk = std::sqrt(sr / 48000.f);
        strikes.clear();
        for (int i = 0; i < kStrikes; i++) {
            Strike& s = strikes.v[i];
            s.spotC.reset(); s.spotR.reset();
            for (int k = 0; k < 4; k++) { s.cl[k].on = false; s.cl[k].a.reset(); s.cl[k].b.reset(); s.cl[k].env = Burst(); }
            s.rlp1.reset(); s.rlp2.reset(); s.rhp.reset();
            s.d1.reset(); s.d2.reset(); s.d3.reset();
            s.amod.reset(); s.aband.reset();
            s.tick = Parabola();
            s.eR0 = s.eR1 = s.eD0 = s.eD1 = s.eA0 = s.eA1 = 0.f;
        }
        std::memset(echoBuf, 0, sizeof(echoBuf));
        ew = 0;
        ds = std::max(1, (int)std::ceil(sr / 16000.f));
        fsd = sr / ds;
        dcount = 0; dacc = 0.f;
        preL.setFreq(sr, 0.3f * fsd); preL.reset();
        upL1.setFreq(sr, 3000.f); upL2.setFreq(sr, 3000.f);
        upR1.setFreq(sr, 3000.f); upR2.setFreq(sr, 3000.f);
        upL1.reset(); upL2.reset(); upR1.reset(); upR2.reset();
        holdL = holdR = 0.f;
        bedEcho.reset(); bedDeep.reset();

        // the landscape: stratified delays in a shuffled order, so the
        // first cap() taps are an even spread at any quality
        float fr[kTaps];
        for (int i = 0; i < kTaps; i++) fr[i] = (i + rng.uni()) / kTaps;
        for (int i = kTaps - 1; i > 0; i--) { int j = rng.below(i + 1); std::swap(fr[i], fr[j]); }
        float side = rng.chance(0.5f) ? 1.f : -1.f;
        for (int i = 0; i < kTaps; i++) {
            Tap& tp = taps[i];
            float f = fr[i];
            tp.d = std::min(kEcho - 2, (int)((0.12f + 3.3f * f) * fsd));
            tp.bp.set(fsd, expmap(1.f - f, 250.f, 2500.f), 0.9f);
            tp.bp.reset();
            tp.g = (1.f - 0.6f * f) * rng.range(0.5f, 1.f);
            float az = clampf(side * (-0.8f + 1.6f * f) + rng.range(-0.2f, 0.2f), -1.f, 1.f);
            float th = (az + 1.f) * 0.25f * kPi;
            tp.gl = std::cos(th); tp.gr = std::sin(th);
        }
        // the first strike comes soon: a scene should not open on a minute
        // of silence
        timer = rng.range(0.2f, 1.5f) / expmap(0.5f, 2.f, 45.f);
    }

    void control(Context& ctx, const Controls& c) override {
        rate = c.amount;
        power = c.p[0];
        rumble = c.p[1];
        crack = c.p[2];
        echo = c.p[3];
        Space& sp = *ctx.space;
        Rng& rng = *ctx.rng;
        float dtb = kBlock * isr;
        nTaps = ctx.cap(kTaps);
        bedEcho.update(sp, 1.4f, 1.f);
        bedDeep.update(sp, 1.f, 0.3f);
        for (int i = 0; i < kStrikes; i++) {
            Strike& s = strikes.v[i];
            if (!s.on) continue;
            float t = s.t;
            // the image drifts along the bolt as its farther parts arrive
            float k = clampf(t / (0.6f * s.L), 0.f, 1.f);
            float fac = 0.6f + 1.2f * s.u;
            s.spotR.update(sp, lerpf(s.az0, s.az1, k), fac);
            s.spotC.update(sp, s.az0, fac);
            for (int r = 0; r < 3; r++) s.roll[r].block(dtb, rng);
            // rumble: rises over 0.3 s, -60 dB at L, rolled by a swell
            float sw = s.swell.tick(dtb, 0.45f, rng);
            float roll = clampf(0.5f + 0.8f * sw, 0.05f, 1.f);
            float left = std::max(0.f, 1.f - t / s.L);
            float eR = (1.f - std::exp(-t / 0.3f)) * left * left * roll * roll;
            // deep: from 1 s, swells to 0.6 L, then dies over 0.5 L
            float eD = 0.f;
            if (t > 1.f) {
                float x = (t - 1.f) / (0.6f * s.L);
                eD = x < 1.f ? x * x * (3.f - 2.f * x) : std::exp(-6.9f * (x - 1.f) * 0.6f / 0.5f);
            }
            float eA = t > 0.2f ? std::min(1.f, (t - 0.2f) / 0.05f) * std::exp(-6.9f * (t - 0.2f) / (0.6f * s.L)) : 0.f;
            s.eR0 = s.eR1; s.eR1 = eR;
            s.eD0 = s.eD1; s.eD1 = eD;
            s.eA0 = s.eA1; s.eA1 = eA;
        }
    }

    // one burst of the strike pattern, v = 1 (first, bright) .. 0 (spent)
    void fireClatter(Context& ctx, Strike& s, float v) {
        Clatter& c = s.cl[s.rr];
        s.rr = (s.rr + 1) & 3;
        float f1 = (100.f + 1200.f * v) * s.bright;
        c.a.set(ctx.sr, f1, 1.2f);
        c.b.set(ctx.sr, 0.5f * f1, 1.2f);
        float w = 1.f - v;
        float decay = 0.05f + 3.f * w * w * w * w * w;
        c.env.fire(ctx.sr, 0.002f, decay, 1.f);
        c.amp = (0.3f + 0.7f * v) * s.pPow;
        c.on = true;
    }

    void startStrike(Context& ctx, Bus& bus, int n) {
        Rng& rng = *ctx.rng;
        Strike* s = strikes.grab(ctx.cap(kStrikes));
        s->on = true;
        s->t = 0.f;
        // crack brings strikes nearer
        s->u = std::pow(rng.uni(), expmap(1.f - crack, 0.4f, 2.5f));
        s->pw = clampf(power * rng.range(0.7f, 1.15f), 0.f, 1.f);
        s->L = expmap(rumble, 3.f, 20.f) * (0.7f + 0.6f * s->u) * rng.range(0.8f, 1.2f);
        s->az0 = rng.range(-0.8f, 0.8f);
        s->az1 = clampf(s->az0 + rng.range(-0.9f, 0.9f), -1.f, 1.f);
        s->bright = expmap(1.f - s->u, 0.45f, 1.6f);
        s->gain = (1.f - 0.7f * s->u) * (0.35f + 0.65f * s->pw);
        s->pattern = true;
        s->acc = 1.f;
        s->t0 = 0.f;
        s->next = 0.001f;
        s->limit = 60.f + 100.f * s->pw;
        s->pPow = 1.f;
        s->rr = 0;
        s->restrikes = rng.chance(0.25f + 0.5f * s->pw) ? 1 + rng.below(2) : 0;
        s->restrikeAt = rng.range(0.25f, 0.9f);
        for (int k = 0; k < 4; k++) { s->cl[k].on = false; s->cl[k].a.reset(); s->cl[k].b.reset(); }
        // the crack: near strikes only, sharper the nearer
        float near = clampf(1.f - s->u * 1.6f, 0.f, 1.f);
        s->namp = near * near * (0.4f + 1.2f * crack);
        s->nx = 0.f;
        s->ninc = 1.f / ((0.002f + 0.01f * s->u) * ctx.sr);
        s->tearLeft = near > 0.f ? rng.range(0.12f, 0.35f) * (0.5f + crack) : 0.f;
        s->tearGap = 0.f;
        s->tearAmp = s->namp * 0.7f;
        s->tick = Parabola();
        float sm = 150.f + 250.f * s->pw;
        for (int r = 0; r < 3; r++) s->roll[r].reset(rng, sm * (0.5f + 0.35f * r));
        s->swell.reset(rng);
        float rc = expmap(1.f - s->u, 200.f, 1200.f);
        s->rlp1.setFreq(ctx.sr, rc); s->rlp2.setFreq(ctx.sr, rc); s->rhp.setFreq(ctx.sr, 25.f);
        s->rlp1.reset(); s->rlp2.reset(); s->rhp.reset();
        s->d1.setFreq(ctx.sr, 80.f); s->d2.setFreq(ctx.sr, 80.f); s->d3.setFreq(ctx.sr, 160.f);
        s->d1.reset(); s->d2.reset(); s->d3.reset();
        s->amod.setFreq(ctx.sr, 30.f); s->amod.reset();
        s->aband.set(ctx.sr, 300.f * (0.8f + 0.4f * s->bright), 1.5f); s->aband.reset();
        s->eR0 = s->eR1 = s->eD0 = s->eD1 = s->eA0 = s->eA1 = 0.f;
        s->end = s->L * 1.3f + 1.5f;
        float fac = 0.6f + 1.2f * s->u;
        s->spotC.reset(); s->spotR.reset();
        s->spotC.update(*ctx.space, s->az0, fac, true);
        s->spotR.update(*ctx.space, s->az0, fac, true);
        bus.event[n] = 1;
    }

    void process(Context& ctx, Bus& bus) override {
        float sr = ctx.sr;
        Rng& rng = *ctx.rng;
        float dt = isr;
        float gClat = 2.2f * nk, gCrack = 1.2f, gRoll = 2.6f, gAfter = 4.f * nk;
        float gDeep = (0.3f + 0.7f * power) * 0.5f;
        float aGain = 80.f * std::sqrt(sr / 44100.f);
        float dGain = 60.f * std::sqrt(sr / 48000.f);
        float send = 3.f * echo * echo + 0.6f * echo;
        float fb = 0.35f * echo;
        float invGap = 1.f / expmap(1.f - rate, 2.f, 45.f);
        float tapNorm = 0.f;
        for (int i = 0; i < nTaps; i++) tapNorm += taps[i].g;
        tapNorm = 1.5f / std::max(0.1f, tapNorm);

        for (int n = 0; n < kBlock; n++) {
            // the timer counts in mean gaps, so turning RATE up shortens
            // the wait already running; a storm keeps a rough pace, the gaps
            // scatter around the mean but never leave a minute of nothing
            timer -= dt * invGap;
            if (timer <= 0.f) {
                timer = rng.range(0.4f, 1.6f);
                if (rate > 0.001f) startStrike(ctx, bus, n);
            }
            float x = (n + 1) * (1.f / kBlock);
            float sendSum = 0.f, deepSum = 0.f;
            for (int i = 0; i < kStrikes; i++) {
                Strike& s = strikes.v[i];
                if (!s.on) continue;
                // the strike pattern
                if (s.pattern) {
                    if (s.t - s.t0 >= s.next) {
                        fireClatter(ctx, s, clampf(1.f - s.acc / s.limit, 0.f, 1.f));
                        s.acc += rng.range(0.f, 9.9f);
                        s.next += s.acc * 0.001f;
                        if (s.acc >= s.limit) s.pattern = false;
                    }
                } else if (s.restrikes > 0 && s.t >= s.restrikeAt) {
                    // a return stroke down the same channel, weaker
                    s.restrikes--;
                    s.pattern = true;
                    s.pPow *= 0.6f;
                    s.acc = 1.f + rng.range(0.f, 20.f);
                    s.t0 = s.t;
                    s.next = 0.001f;
                    s.restrikeAt = s.t + rng.range(0.4f, 1.2f);
                    if (s.pPow * s.gain > 0.25f) bus.event[n] = 1;
                }
                float yc = 0.f;
                for (int k = 0; k < 4; k++) {
                    Clatter& c = s.cl[k];
                    if (!c.on) continue;
                    float w = rng.bi();
                    float e = c.env.step();
                    yc += (c.a.step(w) + c.b.step(w)) * e * c.amp;
                    if (c.env.done()) c.on = false;
                }
                yc *= gClat * s.gain;
                // the crack
                float yk = 0.f;
                if (s.nx < 1.f) { yk = (1.f - 2.f * s.nx) * s.namp; s.nx += s.ninc; }
                if (s.tearLeft > 0.f) {
                    s.tearLeft -= dt;
                    s.tearGap -= dt;
                    if (s.tearGap <= 0.f) {
                        s.tearGap = rng.expo(0.003f + 0.02f * (1.f - s.tearLeft / 0.4f));
                        s.tickSign = rng.chance(0.5f) ? 1.f : -1.f;
                        s.tick.fire(sr, rng.range(0.0002f, 0.0012f), s.tearAmp * rng.range(0.3f, 1.f));
                    }
                    s.tearAmp *= 1.f - 3.f * dt;
                }
                yk += s.tick.step() * s.tickSign;
                yk *= gCrack * s.gain;
                // the air itself saturates: the first bursts are rounded off
                s.spotC.put(softLimit(yc + yk, 1.1f), bus, n);

                // rumble and afterimage
                float eR = s.eR0 + (s.eR1 - s.eR0) * x;
                float eA = s.eA0 + (s.eA1 - s.eA0) * x;
                float eD = s.eD0 + (s.eD1 - s.eD0) * x;
                float yr = 0.f;
                if (eR > 1e-5f) {
                    for (int r = 0; r < 3; r++) yr += s.roll[r].step(isr);
                    // many N-waves at once: grit riding on the pulses
                    yr *= 1.f + 1.2f * rng.bi();
                    yr = s.rlp2.lp(s.rlp1.lp(yr));
                    yr = softLimit(s.rhp.hp(yr) * eR * gRoll * s.gain, 1.2f);
                }
                float ya = 0.f;
                if (eA > 1e-5f) {
                    float m = clampf(s.amod.lp(rng.bi()) * aGain, 0.f, 1.f);
                    ya = s.aband.step(rng.bi() * m) * eA * gAfter * s.gain * (0.3f + 0.7f * echo);
                }
                s.spotR.put(yr + ya * 0.4f, bus, n);
                // deep
                if (eD > 1e-5f) {
                    float d = s.d2.lp(s.d1.lp(rng.bi())) * dGain;
                    d = std::tanh(d * 1.5f);
                    deepSum += s.d3.lp(d) * eD * s.gain;
                }
                sendSum += (yc + yk * 0.5f) + yr * 0.7f + ya;

                s.t += dt;
                if (s.t > s.end && !s.pattern && s.restrikes == 0) s.on = false;
            }
            bedDeep.put(deepSum * gDeep * 0.35f, deepSum * gDeep * 0.35f, bus, n);

            // the echo line at its own rate
            dacc += preL.lp(sendSum);
            if (++dcount >= ds) {
                float in = dacc / ds;
                dacc = 0.f;
                dcount = 0;
                float yl = 0.f, yr = 0.f, mono = 0.f;
                for (int i = 0; i < nTaps; i++) {
                    Tap& tp = taps[i];
                    float v = tp.bp.bp(echoBuf[(ew - 1 - tp.d) & (kEcho - 1)]) * tp.g * tapNorm;
                    yl += v * tp.gl; yr += v * tp.gr; mono += v;
                }
                echoBuf[ew] = softLimit(in * send + mono * fb, 2.f);
                ew = (ew + 1) & (kEcho - 1);
                holdL = yl; holdR = yr;
            }
            float el = upL2.lp(upL1.lp(holdL)), er = upR2.lp(upR1.lp(holdR));
            bedEcho.put(el, er, bus, n);
        }
    }
};

} // namespace locus
