// locus - Thunder, a port of Andy Farnell's Pure Data patch `thunder4.pd`
// from Designing Sound (MIT Press, 2010), chapter 40, and the abstractions
// it uses: `strike-pattern.pd`, `strike-sound.pd`, `distance.pd`,
// `udly.pd`. The signal flow, the constants and the timings are the
// patch's; what is added is the scene: strikes come at random (the patch
// plays one per bang), several may overlap, each is placed somewhere.
//
// One strike, as `thunder4` plays it on `go`:
//   strike    (strike-pattern + four strike-sounds, x0.3, straight out) an
//             accumulator starts at 1 and grows by a random 0..9.9 each step;
//             it is also the wait in ms to the next step, until it reaches
//             100. Each step fires the next of four noise bursts (round
//             robin) at level v = (100 - acc) / 100: noise under a line from
//             1 to 0 over 200 (1.4 - v)^5 ms, through Pd's bp~ at
//             100 + 1200 v Hz and at half that, Q 3
//   rumble    (pd rumble, x0.3, into the distance) two noises lowpassed
//             twice at the density (a line 2000 -> 0 Hz over 9 s); the second,
//             rectified, times 3000, plus 1, is the rate of a phasor whose
//             wraps sample the first; the held values are integrated by
//             rpole~ 0.99, scaled by 0.04, rectified, and multiplied by a
//             parabola of themselves, highpassed at 100 Hz, under a 50 ms
//             rise and an 8 s fall
//   deep      (pd deep, x0.5, into the distance) noise lowpassed twice at
//             80 Hz, highpassed at 15, times 12, clipped, lowpassed twice
//             more at 80, under the square of a line that waits 1 s, rises
//             over 2 s and falls over 20 s
//   after     (pd afterimage, x0.9, straight out) 200 ms late: noise
//             lowpassed at 3 + 30 x (a line 1 -> 0 over 600 ms) Hz, times 80,
//             gating a second noise, clipped, bp~ 333 Hz Q 4, under a line
//             1 -> 0 over 6 s
//   distance  (distance.pd) the rumble and the deep through three lop~ at
//             50 + 6000 (1 - d) Hz, plus half of the same 2 + 3 d ms later,
//             d a line 0 -> 1 over 12 s: the strike recedes along the bolt
//   echoes    (pd box of delays, 24 udly) the distance output into one line
//             12 s long, read by 24 taps, each at a random delay D up to
//             12 s, gain g = (1 - D/12) x U(0.5, 1), through bp~ at
//             400 + 400 g Hz Q 2, panned by g. The box runs at about 16 kHz
//             (nothing in it is higher), and the taps are redrawn ("shake")
//             when a strike comes to a quiet sky.
// The tail is shorter than the patch's. There the rumble and the deep were
// louder 3 to 11 s after the strike than the strike itself, by up to 9 dB,
// where recorded thunder has fallen 7 to 18: so the deep is at 0.065 and falls
// over 9 s, the rumble at 0.1, the box is 6 s long, and the whole strike some
// two fifths shorter. BOOM is ours too: how hard a strike's volley and
// afterimage hit over its tail, one strike in three far harder.
//
// The patch's cpan inverts the left channel's gain (cos of a negative
// quarter turn); here both gains are positive, so the echoes do not cancel
// in mono.
//
// Pd's objects are reproduced with their own formulas: lop~ (coefficient
// 2 pi f / sr, clipped to 1), hip~ (with the 0.5 (1 + c) normalisation of
// Pd 0.44 on), rpole~, samphold~ (samples when the control falls), phasor~,
// clip~, bp~ (PdBp).
//
// Knobs: RATE is the mean wait between strikes (45 s .. 2 s). POWER scales
// the density line's start (1000 .. 4000 Hz, the patch's 2000 at the
// middle): a denser, brighter rumble. RUMBLE stretches every line of the
// strike (x0.3 .. x1.3: the density, the rumble's fall, the deep, the
// afterimage, the distance). CRACK is the strike sound's level (the
// patch's 0.3 at the middle). ECHO is the box's level (0 is the box
// switched off, the middle the patch with it on).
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
    float trim() const override { return 1.5f; }

    // Pd's lop~: y += c (x - y), c = 2 pi f / sr clipped to 0..1
    struct Lop {
        float y = 0.f, c = 0.f;
        void set(float sr, float hz) { c = clampf(hz * kTwoPi / sr, 0.f, 1.f); }
        float step(float x) { y += c * (x - y); return y; }
    };
    // Pd's hip~ (0.44 and later)
    struct Hip {
        float last = 0.f, c = 1.f, norm = 1.f;
        void set(float sr, float hz) {
            c = clampf(1.f - hz * kTwoPi / sr, 0.f, 1.f);
            norm = 0.5f * (1.f + c);
        }
        float step(float x) {
            float n = x + c * last;
            float y = norm * (n - last);
            last = n;
            return y;
        }
    };

    // one of strike-pattern's four strike-sounds
    struct Burst4 {
        float env = 0.f, dec = 0.f;
        PdBp a, b;
    };

    struct Strike {
        bool on = false;
        float t = 0.f;       // seconds since the strike
        float gain = 1.f, boom = 1.f, k = 1.f, dens0 = 2000.f;
        float az = 0.f, fac = 1.f;
        // strike-pattern
        bool pattern = false;
        float acc = 1.f, next = 0.f, level = 0.99f;
        int count = 0;
        Burst4 burst[4];
        // rumble
        Lop rl1, rl2, rl3, rl4;
        float ph = 0.f, lastPh = 0.f, held = 0.f, pole = 0.f;
        Hip rhip;
        // deep
        Lop dl1, dl2, dl3, dl4;
        Hip dhip;
        // afterimage
        Lop al;
        PdBp aband;
        // distance
        Lop xl1, xl2, xl3;
        Ring<2048> xr;
        // block-rate values, ramped across the block
        float eR0 = 0.f, eR1 = 0.f, eD0 = 0.f, eD1 = 0.f, eA0 = 0.f, eA1 = 0.f;
        float dist = 0.f, end = 30.f;
        Spot spot;
        float weight() const { return gain * std::max(0.f, 1.f - t / end); }
    };

    enum { kStrikes = 6, kTaps = 24, kEcho = 262144 };
    Pool<Strike, kStrikes> strikes;

    // the box of delays, at fsd = sr / ds
    float echoBuf[kEcho];
    int ew = 0, ds = 3, dcount = 0;
    float fsd = 16000.f, dacc = 0.f;
    OnePole preL1, preL2, upL1, upL2, upR1, upR2;
    float holdL = 0.f, holdR = 0.f;
    static constexpr float kBox = 6.f; // s
    struct Tap { int d = 0; float g = 0.f, gl = 0.f, gr = 0.f; PdBp bp; };
    Tap taps[kTaps];
    Bed bedEcho;

    float rate = 0.5f, power = 0.5f, rumble = 0.5f, crack = 0.5f, echo = 0.5f;
    float timer = 1.f;
    bool opening = true;  // the first strike after a reset is a strong one
    float isr = 1.f / 48000.f, sr = 48000.f;

    void shake(Rng& rng) {
        for (int i = 0; i < kTaps; i++) {
            Tap& tp = taps[i];
            // udly: random(12000 * 10000) / 10000 ms
            float D = rng.uni() * kBox;
            float g = (1.f - D / kBox) * (0.5f + 0.5f * rng.uni());
            tp.d = std::min(kEcho - 2, std::max(1, (int)(D * fsd)));
            tp.g = g;
            tp.bp.set(fsd, 400.f + 400.f * g, 2.f);
            tp.bp.reset();
            // cpan by g: 0 left .. 1 right
            tp.gl = std::cos(0.5f * kPi * g);
            tp.gr = std::sin(0.5f * kPi * g);
        }
    }

    void reset(Context& ctx, int) override {
        sr = ctx.sr;
        isr = 1.f / sr;
        Rng& rng = *ctx.rng;
        strikes.clear();
        for (int i = 0; i < kStrikes; i++) {
            Strike& s = strikes.v[i];
            s = Strike();
        }
        std::memset(echoBuf, 0, sizeof(echoBuf));
        ew = 0;
        ds = std::max(1, (int)std::ceil(sr / 16000.f));
        fsd = sr / ds;
        dcount = 0; dacc = 0.f;
        preL1.setFreq(sr, 0.3f * fsd); preL2.setFreq(sr, 0.3f * fsd);
        upL1.setFreq(sr, 3000.f); upL2.setFreq(sr, 3000.f);
        upR1.setFreq(sr, 3000.f); upR2.setFreq(sr, 3000.f);
        preL1.reset(); preL2.reset();
        upL1.reset(); upL2.reset(); upR1.reset(); upR2.reset();
        holdL = holdR = 0.f;
        bedEcho.reset();
        shake(rng);
        // the first strike comes soon: a scene should not open on a minute
        // of silence
        timer = rng.range(0.2f, 1.5f) / expmap(0.5f, 2.f, 45.f);
        opening = true;
    }

    void control(Context& ctx, const Controls& c) override {
        rate = c.amount;
        power = c.p[0];
        rumble = c.p[1];
        crack = c.p[2];
        echo = c.p[3];
        Space& sp = *ctx.space;
        bedEcho.update(sp, 1.4f, 1.f);
        for (int i = 0; i < kStrikes; i++) {
            Strike& s = strikes.v[i];
            if (!s.on) continue;
            float t = s.t, k = s.k;
            // the density line, 2000 -> 0 over 9 s
            float dens = s.dens0 * std::max(0.f, 1.f - t / (9.f * k));
            s.rl1.set(sr, dens); s.rl2.set(sr, dens); s.rl3.set(sr, dens); s.rl4.set(sr, dens);
            // rumble: vline 1 over 50 ms, then 0 over 8 s
            float eR = t < 0.05f ? t / 0.05f : std::max(0.f, 1.f - (t - 0.05f) / (8.f * k));
            // deep: 1 s wait, 2 s up, 9 s down (the patch's 20), squared
            float td = t - 1.f * k, eD = 0.f;
            if (td > 0.f) eD = td < 2.f * k ? td / (2.f * k) : std::max(0.f, 1.f - (td - 2.f * k) / (9.f * k));
            eD *= eD;
            // afterimage: 200 ms late, the lop's line 1 -> 0 over 600 ms, the
            // level 1 -> 0 over 6 s
            float ta = t - 0.2f, eA = 0.f;
            if (ta >= 0.f) {
                eA = std::max(0.f, 1.f - ta / (6.f * k));
                s.al.set(sr, 3.f + 30.f * std::max(0.f, 1.f - ta / (0.6f * k)));
            } else {
                s.al.set(sr, 3.f);
            }
            // distance: 0 -> 1 over 12 s
            float d = std::min(1.f, t / (12.f * k));
            float cut = 50.f + 6000.f * (1.f - d);
            s.xl1.set(sr, cut); s.xl2.set(sr, cut); s.xl3.set(sr, cut);
            s.dist = (2.f + 3.f * d) * 0.001f * sr;
            s.eR0 = s.eR1; s.eR1 = eR;
            s.eD0 = s.eD1; s.eD1 = eD;
            s.eA0 = s.eA1; s.eA1 = eA;
            s.spot.update(sp, s.az, s.fac);
        }
    }

    // strike-sound: v is the level the pattern paired with this step
    void fireBurst(Strike& s, float v) {
        Burst4& b = s.burst[s.count & 3];
        s.count++;
        float f = 100.f + 1200.f * v;
        b.a.set(sr, f, 3.f);
        b.b.set(sr, 0.5f * f, 3.f);
        float ms = std::pow(1.f - v + 0.4f, 5.f) * 200.f;
        b.env = 1.f;
        b.dec = 1.f / std::max(1.f, ms * 0.001f * sr);
    }

    void startStrike(Context& ctx, Bus& bus, int n) {
        Rng& rng = *ctx.rng;
        bool quiet = true;
        for (int i = 0; i < kStrikes; i++) if (strikes.v[i].on) quiet = false;
        if (quiet) shake(rng);
        Strike* s = strikes.grab(ctx.cap(kStrikes));
        *s = Strike();
        s->on = true;
        s->t = 0.f;
        s->gain = opening ? rng.range(0.9f, 1.f) : rng.range(0.6f, 1.f);
        opening = false;
        // one strike in three hits close: up to twice as hard, the tail the same
        s->boom = rng.chance(0.33f) ? rng.range(1.7f, 2.4f) : rng.range(0.8f, 1.3f);
        s->k = expmap(rumble, 0.3f, 1.3f) * rng.range(0.85f, 1.15f);
        s->dens0 = expmap(power, 1000.f, 4000.f) * rng.range(0.8f, 1.2f);
        s->az = rng.range(-0.8f, 0.8f);
        s->fac = rng.range(0.8f, 1.6f);
        s->end = s->k * 12.5f + 0.5f;
        // strike-pattern: the accumulator starts at 1, the first step 1 ms on
        s->pattern = true;
        s->acc = 1.f;
        s->level = 0.99f;
        s->next = 0.001f;
        s->count = 0;
        s->aband.set(sr, 333.f, 4.f);
        s->rhip.set(sr, 100.f);
        s->dl1.set(sr, 80.f); s->dl2.set(sr, 80.f); s->dl3.set(sr, 80.f); s->dl4.set(sr, 80.f);
        s->dhip.set(sr, 15.f);
        s->al.set(sr, 3.f);
        s->spot.reset();
        s->spot.update(*ctx.space, s->az, s->fac, true);
        bus.event[n] = 1;
    }

    void process(Context& ctx, Bus& bus) override {
        Rng& rng = *ctx.rng;
        float gStrike = 0.6f * crack;   // the patch's 0.3 at the middle
        float send = 2.f * echo;
        float invGap = 1.f / expmap(1.f - rate, 2.f, 45.f);

        for (int n = 0; n < kBlock; n++) {
            // the timer counts in mean gaps, so turning RATE up shortens
            // the wait already running
            timer -= isr * invGap;
            if (timer <= 0.f) {
                timer = rng.range(0.4f, 1.6f);
                if (rate > 0.001f) startStrike(ctx, bus, n);
            }
            float x = (n + 1) * (1.f / kBlock);
            float distSum = 0.f;
            for (int i = 0; i < kStrikes; i++) {
                Strike& s = strikes.v[i];
                if (!s.on) continue;
                // strike-pattern
                if (s.pattern && s.t >= s.next) {
                    fireBurst(s, s.level);
                    s.acc += 0.1f * (float)rng.below(100);
                    if (s.acc >= 100.f) s.pattern = false;
                    else {
                        s.level = (100.f - s.acc) / 100.f;
                        s.next += s.acc * 0.001f;
                    }
                }
                float ys = 0.f;
                for (int b = 0; b < 4; b++) {
                    Burst4& u = s.burst[b];
                    if (u.env <= 0.f) continue;
                    float w = rng.bi() * u.env;
                    ys += u.a.step(w) + u.b.step(w);
                    u.env -= u.dec;
                }
                // rumble
                float eR = s.eR0 + (s.eR1 - s.eR0) * x;
                float sig = s.rl2.step(s.rl1.step(rng.bi()));
                float rate1 = 1.f + 3000.f * std::max(0.f, s.rl4.step(s.rl3.step(rng.bi())));
                s.ph += rate1 * isr;
                s.ph -= std::floor(s.ph);
                if (s.ph < s.lastPh) s.held = sig;
                s.lastPh = s.ph;
                s.pole = s.held + 0.99f * s.pole;
                float a = std::fabs(0.04f * s.pole);
                float pa = (a - 0.5f);
                float yr = s.rhip.step(a * 0.5f * (1.f - 4.f * pa * pa)) * eR;
                // deep
                float eD = s.eD0 + (s.eD1 - s.eD0) * x;
                float dd = s.dhip.step(s.dl2.step(s.dl1.step(rng.bi())));
                dd = clampf(dd * 12.f, -1.f, 1.f);
                float yd = s.dl4.step(s.dl3.step(dd)) * eD;
                // afterimage
                float eA = s.eA0 + (s.eA1 - s.eA0) * x;
                float m = s.al.step(rng.bi()) * 80.f;
                float ya = s.aband.step(clampf(m * rng.bi(), -1.f, 1.f)) * eA * 0.9f;
                // distance
                float xin = yr * 0.1f + yd * 0.065f;
                float xd = s.xl3.step(s.xl2.step(s.xl1.step(xin)));
                s.xr.push(xd);
                float yx = xd + 0.5f * s.xr.read(s.dist);

                float out = ((ys * gStrike + ya) * s.boom + yx) * s.gain;
                s.spot.put(out, bus, n);
                distSum += yx * s.gain;

                s.t += isr;
                if (s.t > s.end && !s.pattern) s.on = false;
            }

            // the box of delays at its own rate
            dacc += preL2.lp(preL1.lp(distSum));
            if (++dcount >= ds) {
                float in = dacc / ds;
                dacc = 0.f;
                dcount = 0;
                echoBuf[ew] = in;
                float yl = 0.f, yr = 0.f;
                for (int i = 0; i < kTaps; i++) {
                    Tap& tp = taps[i];
                    float v = tp.bp.step(echoBuf[(ew - tp.d) & (kEcho - 1)]) * tp.g;
                    yl += v * tp.gl; yr += v * tp.gr;
                }
                ew = (ew + 1) & (kEcho - 1);
                holdL = yl * send; holdR = yr * send;
            }
            float el = upL2.lp(upL1.lp(holdL)), er = upR2.lp(upR1.lp(holdR));
            bedEcho.put(el, er, bus, n);
        }
    }
};

} // namespace locus
