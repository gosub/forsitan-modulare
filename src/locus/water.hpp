// locus - Water, built on Kees van den Doel's bubble model ("Physically
// based models for liquid sounds", ACM Transactions on Applied Perception
// 2(4), 2005), re-implemented from the paper. Farnell's water patches
// (Designing Sound, chapters 35-37) were ported first and sounded nothing
// like water; what is kept of them is the pour's rising cavity (pour1,
// fig. 37.3) and the drip as a sound of its own (dripfactory).
//
// The bubble. A bubble of radius r rings at the Minnaert frequency, which
// the paper takes as f0 = 3 / r (r in metres: 3 kHz at 1 mm), and dies away
// at d = 0.13 / r + 0.0072 r^-3/2 per second (viscous, thermal and radiation
// losses). As it rises toward the surface its pitch climbs, f(t) = f0 (1 +
// sigma t) with sigma = xi d; the paper finds xi near 0.1. Its impulse
// response is a sin(2 pi integral f) e^-dt, which here is a complex rotator:
// one rotation per sample for the pitch, a second, fixed one that turns the
// first for the climb, and the decay folded into the state. The radii of
// one source follow a power law between two bounds; the amplitude grows
// with the radius. Calibrated against field recordings of brooks, pours and
// drips (Wikimedia Commons, used for measurement only).
//
// Stream: a brook as a handful of riffles, each a place in the stream with
//   its own bubble size and its own gushes (a slow random walk on its rate),
//   so the bubbles come in clusters from several directions. A share of the
//   bubbles enters with a splash, a click of bright noise; past the middle
//   of FLOW a rush of filtered noise joins, the river under the gurgles.
// Pour: a jet into a vessel. The jet's noise and the bubbles it drags under
//   pass through the air column left above the water, a pipe closed at the
//   water (resonances at f, 3f, 5f, f = c / 4 L), which shortens as the
//   vessel fills, so the tone climbs. A few drips after the jet stops, a
//   pause, the next vessel somewhere else. FLOW is how fast it pours.
// Boiling: a pot from simmer to a rolling boil (FLOW is the heat). Tiny
//   bubbles collapsing at the bottom tick and hiss, strongest when the pot
//   starts to sing; big bubbles climb fast (a large xi) and burst at the
//   surface in clusters, over a low rumble that grows with the boil.
// Drip: drops from a few fixed points, each at its own steady rate with a
//   little jitter. A drop is the impact, a click and a thud, and most of
//   the time the plink: the bubble it traps, sharply rising.
#pragma once

#include "engine.hpp"

namespace locus {

struct Water : Engine {
    // the van den Doel bubble
    struct Bub {
        bool on = false;
        float zr = 0.f, zi = 0.f; // state: amplitude and phase
        float rr = 1.f, ri = 0.f; // rotation per sample: the pitch
        float qr = 1.f, qi = 0.f; // rotation of the rotation: the climb
        float g = 1.f;            // decay per sample
        float w = 0.f;            // what it is still worth
        int src = 0, wait = 0;
        float weight() const { return w; }
        // rMm the radius in mm, dMul a factor on the damping (a vapour
        // bubble condenses: it dies faster than air would); false if it
        // would ring above the band
        bool fire(float sr, float rMm, float xi, float amp, int s, int delay = 0, float dMul = 1.f) {
            float r = std::max(rMm, 0.05f) * 1e-3f;
            float f0 = 3.f / r;
            float fmax = 0.42f * sr;
            if (f0 > fmax) return false;
            float d = (0.13f / r + 0.0072f / (r * std::sqrt(r))) * dMul;
            float sigma = std::max(0.f, xi) * d;
            // the climb stops short of the band edge at the -80 dB point
            float t80 = 9.21f / d;
            if (f0 * (1.f + sigma * t80) > fmax) sigma = (fmax / f0 - 1.f) / t80;
            float w0 = kTwoPi * f0 / sr, dw = kTwoPi * f0 * sigma / (sr * sr);
            rr = std::cos(w0); ri = std::sin(w0);
            qr = std::cos(dw); qi = std::sin(dw);
            zr = amp; zi = 0.f;
            g = std::exp(-d / sr);
            w = amp;
            src = s; wait = delay;
            on = true;
            return true;
        }
        float step() {
            if (wait > 0) { wait--; return 0.f; }
            float nr = zr * rr - zi * ri, ni = zr * ri + zi * rr;
            zr = nr * g; zi = ni * g;
            float tr = rr * qr - ri * qi;
            ri = rr * qi + ri * qr; rr = tr;
            return zi;
        }
        // once a block: keep the rotation on the unit circle, end when quiet
        void tidy() {
            float m = 1.5f - 0.5f * (rr * rr + ri * ri);
            rr *= m; ri *= m;
            if (wait > 0) return;
            w = std::sqrt(zr * zr + zi * zi);
            if (w < 2e-5f) on = false;
        }
    };

    // a burst of noise: the splash a bubble enters with, a drop's impact
    struct Click {
        float e = 0.f, k = 0.f, amp = 0.f;
        OnePole tone;
        float hp = 0.f; // 0 lowpassed, 1 highpassed
        void fire(float sr, float ms, float a, float hz, bool high) {
            e = 1.f; k = std::exp(-1.f / (std::max(0.05f, ms) * 0.001f * sr));
            amp = a; tone.setFreq(sr, hz); hp = high ? 1.f : 0.f;
        }
        float step(Rng& rng) {
            if (e < 1e-4f) return 0.f;
            float n = rng.bi() * e * amp;
            e *= k;
            float lp = tone.lp(n);
            return hp > 0.5f ? n - lp : lp;
        }
    };

    // a slow random walk, mean 0, sd about 1, time constant tau seconds
    struct Walk {
        float x = 0.f, tau = 1.f;
        void step(Rng& rng, float dt) {
            float a = dt / tau;
            x += -x * a + std::sqrt(2.f * a) * rng.gauss();
        }
    };

    // a place bubbles come from
    struct Source {
        Spot spot;
        Click click, thud;
        Walk gush;
        float az = 0.f, dist = 1.f, bias = 1.f, rate = 1.f, timer = 0.f;
        float acc = 0.f;
        // drip: its period and its plink's radius
        float period = 1.f, plink = 2.f;
    };

    const char* name() const override { return "Water"; }
    const char* family() const override { return "Fluids"; }
    const char* amountLabel() const override { return "flow"; }
    const char* paramLabel(int i) const override {
        static const char* l[4] = {"size", "rise", "splash", "width"};
        return l[i];
    }
    int variantCount() const override { return 4; }
    const char* variantName(int v) const override {
        static const char* n[4] = {"Stream", "Pour", "Boiling", "Drip"};
        return n[v];
    }
    float trim() const override {
        static const float t[4] = {0.85f, 1.05f, 2.5f, 2.5f};
        return t[variant];
    }
    enum { STREAM, POUR, BOILING, DRIP };
    enum { kSrc = 8, kBub = 96 };

    Source src[kSrc];
    Pool<Bub, kBub> bubs;
    Bed bed;
    Pink pinkL, pinkR;
    Svf bedL, bedR, hissL, hissR;
    Walk bedWalk;

    // pour
    enum { GAP, POURING, TAIL };
    int stage = GAP;
    float stageT = 0.f, stageLen = 0.f;
    float vessel = 0.15f, level = 0.f, jetEnv = 0.f, jetTarget = 0.f;
    Walk flutter;
    Svf jetTone, cav[3];
    int tailLeft = 0;
    float tailT = 0.f;

    int variant = STREAM;
    float sr = 48000.f, isr = 1.f / 48000.f;
    float flow = 0.5f, sizeK = 1.f, riseK = 1.f, splash = 0.5f, width = 0.5f;
    int nSrc = 4;

    static float oct(float t, float span) { return std::exp2((t - 0.5f) * span); }

    // a radius from the power law r^-beta between lo and hi (mm)
    static float radius(Rng& rng, float lo, float hi, float beta) {
        float e = 1.f - beta;
        float a = std::pow(lo, e), b = std::pow(hi, e);
        return std::pow(a + rng.uni() * (b - a), 1.f / e);
    }

    Bub* spawn(Context& ctx, float rMm, float xi, float amp, int s, int delay = 0, float dMul = 1.f) {
        Bub* b = bubs.grab(ctx.cap(kBub));
        if (!b->fire(sr, rMm, xi, amp, s, delay, dMul)) b->on = false;
        return b;
    }

    void reset(Context& ctx, int var) override {
        variant = var;
        sr = ctx.sr;
        isr = 1.f / sr;
        Rng& rng = *ctx.rng;
        bubs.clear();
        for (int i = 0; i < kSrc; i++) {
            Source& s = src[i];
            s.spot.reset();
            s.click.e = 0.f; s.click.tone.reset();
            s.thud.e = 0.f; s.thud.tone.reset();
            // spread over the field in an order that fills it evenly
            s.az = clampf(((i * 5) % 8 + 0.5f) / 8.f * 2.f - 1.f + rng.range(-0.08f, 0.08f), -1.f, 1.f);
            s.dist = rng.range(0.7f, 1.4f);
            s.bias = expmap(rng.uni(), 0.6f, 1.6f);
            s.rate = expmap(rng.uni(), 0.5f, 2.f);
            s.gush.x = rng.gauss(); s.gush.tau = rng.range(0.3f, 1.5f);
            s.timer = rng.uni() * 0.05f;
            s.acc = 0.f;
            s.period = expmap(rng.uni(), 0.6f, 3.5f);
            s.plink = expmap(rng.uni(), 1.2f, 3.2f);
            if (var == DRIP) s.timer = rng.uni() * s.period;
        }
        bed.reset();
        pinkL = Pink(); pinkR = Pink();
        bedL.reset(); bedR.reset(); hissL.reset(); hissR.reset();
        bedWalk.x = 0.f; bedWalk.tau = 2.f;
        stage = GAP; stageT = 0.f; stageLen = 0.3f;
        level = 0.f; jetEnv = 0.f; jetTarget = 0.f;
        flutter.x = 0.f; flutter.tau = 0.02f;
        jetTone.reset();
        for (int k = 0; k < 3; k++) cav[k].reset();
        tailLeft = 0; tailT = 0.f;
    }

    void control(Context& ctx, const Controls& c) override {
        flow = c.amount;
        sizeK = oct(c.p[0], 2.f);   // up is bigger, deeper
        riseK = oct(c.p[1], 4.f);
        splash = c.p[2];
        width = c.p[3];
        Space& sp = *ctx.space;
        if (variant == STREAM) nSrc = std::min(ctx.cap(kSrc), std::max(2, (int)std::lround(expmap(flow, 2.f, 8.f))));
        else if (variant == BOILING) nSrc = std::min(ctx.cap(kSrc), 4);
        else if (variant == DRIP) nSrc = std::min(ctx.cap(kSrc), std::max(1, (int)std::lround(expmap(flow, 1.f, 6.f))));
        else nSrc = 1;
        // a pot is narrower than a stream
        float wz = variant == BOILING ? 0.35f * width : width;
        if (variant != POUR)
            for (int i = 0; i < kSrc; i++) src[i].spot.update(sp, src[i].az * wz, src[i].dist);
        bed.update(sp, 1.f, width);
    }

    void process(Context& ctx, Bus& bus) override {
        float dt = kBlock * isr;
        Rng& rng = *ctx.rng;
        for (int i = 0; i < kSrc; i++) src[i].gush.step(rng, dt);
        bedWalk.step(rng, dt);
        if (variant == STREAM) processStream(ctx, bus);
        else if (variant == POUR) processPour(ctx, bus);
        else if (variant == BOILING) processBoil(ctx, bus);
        else processDrip(ctx, bus);
        for (int i = 0; i < kBub; i++) if (bubs.v[i].on) bubs.v[i].tidy();
    }

    // sum the bubbles into their sources, one sample
    void gather() {
        for (int i = 0; i < kBub; i++) {
            Bub& b = bubs.v[i];
            if (b.on) src[b.src].acc += b.step();
        }
    }

    void processStream(Context& ctx, Bus& bus) {
        Rng& rng = *ctx.rng;
        float total = expmap(flow, 30.f, 2500.f);
        float xi = 0.1f * riseK;
        float lo = 0.9f * sizeK, hi = 6.f * sizeK;
        float pSplash = 0.6f * splash;
        float rates[kSrc];
        for (int i = 0; i < nSrc; i++)
            rates[i] = total / nSrc * src[i].rate * std::exp(0.3f * src[i].gush.x);
        // the river under the gurgles
        // the rest of the stream, further off: always there, louder with
        // the flow
        float rush = 1.2f * (0.4f + splash) * expmap(flow, 0.15f, 1.5f) * std::exp(0.3f * bedWalk.x);
        bedL.set(sr, 900.f / std::sqrt(sizeK), 0.5f);
        bedR.set(sr, 900.f / std::sqrt(sizeK), 0.5f);
        for (int n = 0; n < kBlock; n++) {
            for (int i = 0; i < nSrc; i++) {
                Source& s = src[i];
                s.timer -= isr;
                while (s.timer <= 0.f) {
                    s.timer += rng.expo(1.f / std::max(0.1f, rates[i]));
                    float r = radius(rng, lo, hi, 2.f) * s.bias;
                    float amp = 0.15f * std::sqrt(r) * std::exp(0.3f * rng.gauss());
                    spawn(ctx, r, xi * std::exp(0.4f * rng.gauss()), amp, i);
                    if (rng.chance(pSplash)) s.click.fire(sr, rng.range(0.2f, 0.8f), 0.3f * std::exp(0.5f * rng.gauss()), 4500.f, true);
                    if (r > 4.5f * sizeK) bus.event[n] = 1;
                }
            }
            gather();
            for (int i = 0; i < nSrc; i++) {
                Source& s = src[i];
                s.spot.put(s.acc + s.click.step(rng), bus, n);
                s.acc = 0.f;
            }
            if (rush > 1e-5f)
                bed.put(bedL.bp(pinkL.step(rng.bi())) * rush, bedR.bp(pinkR.step(rng.bi())) * rush, bus, n);
        }
    }

    void startPour(Context& ctx) {
        Rng& rng = *ctx.rng;
        stage = POURING; stageT = 0.f;
        stageLen = expmap(1.f - flow, 3.f, 14.f) * rng.range(0.8f, 1.2f);
        // the vessel: the height of its air column, a glass to a jug
        vessel = 0.22f * sizeK * rng.range(0.85f, 1.15f);
        level = 0.f;
        jetTarget = 1.f;
        Source& s = src[0];
        s.spot.reset();
        s.spot.update(*ctx.space, rng.bi() * 0.6f * width, rng.range(0.6f, 1.f), true);
        // the jet hitting the empty bottom
        s.thud.fire(sr, 25.f, 0.5f, 600.f, false);
    }

    void processPour(Context& ctx, Bus& bus) {
        Rng& rng = *ctx.rng;
        float dt = kBlock * isr;
        stageT += dt;
        if (stage == GAP && stageT >= stageLen) { startPour(ctx); bus.event[0] = 1; }
        else if (stage == POURING) {
            level = std::min(0.85f, 0.85f * stageT / stageLen);
            if (stageT >= stageLen) {
                stage = TAIL; stageT = 0.f; jetTarget = 0.f;
                tailLeft = 2 + rng.below(3); tailT = rng.range(0.15f, 0.3f);
            }
        } else if (stage == TAIL) {
            tailT -= dt;
            if (tailLeft > 0 && tailT <= 0.f) {
                // a drip off the lip of whatever poured
                float r = rng.range(1.5f, 3.f);
                spawn(ctx, r, 0.5f * riseK, 0.35f, 0, (int)(rng.range(0.001f, 0.003f) * sr));
                src[0].click.fire(sr, rng.range(0.5f, 1.2f), 0.25f * (0.3f + splash), 2000.f, true);
                tailLeft--;
                tailT = rng.range(0.25f, 0.8f) * (3 - tailLeft);
            }
            if (tailLeft == 0 && tailT <= -1.f) { stage = GAP; stageT = 0.f; stageLen = rng.range(1.5f, 4.f); }
        }
        // the cavity: a pipe closed at the water, open at the rim
        float air = vessel * (1.f - level) + 0.045f;
        float f1 = 343.f / (4.f * air);
        static const float q[3] = {5.f, 7.f, 9.f}, gk[3] = {1.f, 0.45f, 0.2f};
        for (int k = 0; k < 3; k++) cav[k].set(sr, f1 * (2 * k + 1), q[k]);
        jetTone.set(sr, 1200.f, 0.6f);
        float rate = jetTarget > 0.5f ? expmap(flow, 120.f, 700.f) : 0.f;
        float xi = 0.15f * riseK;
        float jetLvl = 0.08f * (0.25f + 1.5f * splash);
        flutter.step(rng, dt);
        Source& s = src[0];
        for (int n = 0; n < kBlock; n++) {
            jetEnv += (jetTarget - jetEnv) * (jetTarget > jetEnv ? 0.0015f : 0.0004f) * 48000.f * isr;
            if (rate > 0.f) {
                s.timer -= isr;
                while (s.timer <= 0.f) {
                    s.timer += rng.expo(1.f / rate);
                    float r = radius(rng, 1.f, 12.f, 1.5f);
                    spawn(ctx, r, xi * std::exp(0.4f * rng.gauss()), 0.06f * std::sqrt(r) * jetEnv * std::exp(0.4f * rng.gauss()), 0);
                    // the jet breaking on the surface
                    if (rng.chance(0.25f * splash)) s.click.fire(sr, rng.range(0.2f, 0.8f), 0.3f * jetEnv * std::exp(0.5f * rng.gauss()), 3500.f, true);
                }
            }
            gather();
            float jet = jetTone.lp(rng.bi()) * jetEnv * jetLvl * clampf(1.f + 0.5f * flutter.x, 0.2f, 2.f);
            float x = s.acc + jet + s.thud.step(rng);
            s.acc = 0.f;
            float y = 0.3f * x;
            for (int k = 0; k < 3; k++) y += gk[k] * cav[k].bpNorm(x);
            // the drips after the jet ring in the vessel too
            s.spot.put(y + s.click.step(rng), bus, n);
        }
    }

    void processBoil(Context& ctx, Bus& bus) {
        Rng& rng = *ctx.rng;
        float h = flow;
        // ticks: tiny bubbles collapsing, strongest as the pot starts to sing
        float tickRate = expmap(h, 15.f, 500.f) * (1.f - 0.55f * h * h);
        // the big ones, bursting at the surface
        float burstRate = expmap(h, 1.f, 600.f) * h;
        float xiBig = 0.25f * riseK;
        float rumble = 0.12f * h * h * std::exp(0.5f * bedWalk.x);
        // the pot singing before the boil, gone once it rolls
        float hiss = 0.25f * h * (1.f - h) * (1.f - h) * std::exp(0.3f * bedWalk.x);
        hissL.set(sr, 3500.f, 0.7f);
        hissR.set(sr, 3500.f, 0.7f);
        float rates[kSrc];
        for (int i = 0; i < nSrc; i++) rates[i] = burstRate / nSrc * src[i].rate * std::exp(1.1f * src[i].gush.x);
        bedL.set(sr, 160.f / sizeK, 0.7f);
        bedR.set(sr, 160.f / sizeK, 0.7f);
        for (int n = 0; n < kBlock; n++) {
            for (int i = 0; i < nSrc; i++) {
                Source& s = src[i];
                // the ticks, on a clock of their own
                if (rng.uni() < tickRate / nSrc * isr) {
                    s.click.fire(sr, rng.range(0.1f, 0.35f), 0.08f * rng.range(0.3f, 1.f), 3000.f, true);
                }
                s.timer -= isr;
                while (s.timer <= 0.f) {
                    s.timer += rng.expo(1.f / std::max(0.05f, rates[i]));
                    float r = radius(rng, 1.f, 6.f, 1.6f) * sizeK;
                    float amp = 0.12f * std::sqrt(r) * std::exp(0.4f * rng.gauss());
                    spawn(ctx, r, xiBig * std::exp(0.3f * rng.gauss()), amp, i, 0, 3.f);
                    if (rng.chance(0.2f + 0.7f * splash))
                        s.thud.fire(sr, rng.range(2.f, 6.f), amp * (0.4f + splash), 2500.f, false);
                    if (r > 4.f * sizeK) bus.event[n] = 1;
                }
            }
            gather();
            for (int i = 0; i < nSrc; i++) {
                Source& s = src[i];
                s.spot.put(s.acc + s.click.step(rng) + s.thud.step(rng), bus, n);
                s.acc = 0.f;
            }
            float wl = pinkL.step(rng.bi()), wr = pinkR.step(rng.bi());
            bed.put(bedL.lp(wl) * rumble + hissL.bp(wl) * hiss, bedR.lp(wr) * rumble + hissR.bp(wr) * hiss, bus, n);
        }
    }

    void processDrip(Context& ctx, Bus& bus) {
        Rng& rng = *ctx.rng;
        float speed = oct(flow, 3.f);
        float xi = 0.2f * riseK;
        for (int n = 0; n < kBlock; n++) {
            for (int i = 0; i < nSrc; i++) {
                Source& s = src[i];
                s.timer -= isr;
                if (s.timer > 0.f) continue;
                s.timer += s.period / speed * std::max(0.3f, 1.f + 0.08f * rng.gauss());
                float a = std::exp(0.25f * rng.gauss());
                s.click.fire(sr, rng.range(0.25f, 0.7f), 0.3f * a * (0.2f + 1.6f * splash), 2500.f, true);
                s.thud.fire(sr, rng.range(4.f, 8.f), 0.1f * a * (0.3f + splash), 350.f, false);
                if (rng.chance(0.8f)) {
                    float r = s.plink * sizeK * (1.f + 0.05f * rng.gauss());
                    spawn(ctx, r, xi * std::exp(0.2f * rng.gauss()), 0.3f * a, i,
                          (int)(rng.range(0.002f, 0.006f) * sr));
                }
                bus.event[n] = 1;
            }
            gather();
            for (int i = 0; i < nSrc; i++) {
                Source& s = src[i];
                s.spot.put(s.acc + s.click.step(rng) + s.thud.step(rng), bus, n);
                s.acc = 0.f;
            }
        }
    }
};

} // namespace locus
