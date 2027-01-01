// locus - Footsteps, after Farnell chapter 49 (footsteps): a port of his
// Pure Data patch foot2.pd and its splitphase.pd, from the book's code
// archive.
//
// The patch separates the walker from the ground, and so does this:
//   splitphase  walkspeed through lop~ 1 sets a phasor~ at 3 (speed + 0.2)
//               Hz, one cycle a stride; each foot reads it half a cycle
//               apart and ramps 0..1 over the first 0.98 - speed of the
//               cycle (the contact), then rests: slow walkers have both
//               feet down for a while, fast ones a flight phase. A line~ of
//               500 ms brings a walker in and out
//   foot        the ground reaction force from the ramp X: three polycurves
//               P = -1.5 N (x^3 - x)(1 - x), for the heel over the first
//               third of X, the roll (the outer edge) from 1/8 to 7/8, the
//               ball over the last third, N = 3 x each slider; the heel and
//               ball sliders are set every 100 ms from the walker's
//               acceleration, ball = 0.5 + 1.7 (speed - lop~ 0.5 of it),
//               heel = 1 - ball
//   ground      the patch's textures, each driven by one foot's force g:
//     dirt      a thud, osc~ at 40 + 500 g^4 times g^4, over the crackle
//               of an osc~ at 70 + 4900 (g + 0.3) lop~ 80 noise through
//               hip~ 200 and a clip, at 0.04
//     gravel    the ratio of two lowpassed noises (lop~ 300 / lop~ 2000),
//               hip~ 400, squared, through vcf~ Q 3 swept by lop~ 50 noise
//               * 50000 + 1000 g, hip~ 200, * 2 g
//     wood      noise through bp~ 95/134/139/154 Q 90 under sqrt g and
//               bp~ 123 Q 20, 156/189 Q 90, 201 Q 70 under g^2
//     grass     a clipped osc~ at 30 + 600 g^4 under g^4, and lop~ 300 /
//               lop~ 2000 noise, hip~ 2500, to the fourth, through vcf~ Q 1
//               swept by lop~ 16 noise around 3400 Hz, hip~ 900, * 0.3 g
//     snow      lop~ 110 / lop~ 900 noise times lop~ 50 / lop~ 70 noise
//               times (17 lop~ 10 noise)^2 + 0.5, clipped, hip~ 300,
//               through vcf~ Q 0.5 at 700 + 9000 g, * 0.2 g
// Each foot has its own texture, as each has its own texturesource in the
// patch. The patch's menu also names concrete and metal but builds neither.
// Asphalt is replaced by the patch's dirt. Puddles is not in the patch: it
// walks on dirt, faint through the water, and adds a foot into shallow
// water (see splash()), since without it there is no water.
// Pavement is not in the patch either (its menu names concrete but builds
// nothing): hard soles on stone, where the ground gives nothing and the shoe
// is the sound. Modelled on recordings of shoes on concrete, which show
// every contact as a few milliseconds of damped ringing low in the
// spectrum, a "tock" with no noise tail, and 80-110 ms later the front of
// the sole landing, 5-10 dB down: a whole second tock for a flat sole, two
// or three tiny separate ticks for a heel. A flat sole also rolls onto the
// heel in two or three small contacts over 25 ms: one clean impact is what
// a clog sounds like. So a
// contact here is a short half-sine pulse (its width is the sole's
// hardness) into three damped modes per shoe, the heel's ticks short
// clicks. Each walker gets a shoe: rubber soles for half of them (a soft,
// wide pulse, a dull pat near 250 Hz and 1.2 kHz), leather for most of the rest (a
// darker tock near 420 Hz and 1.7 kHz), heels for about one in eight (modes near 1.1
// and 2.6 kHz, the narrowest pulse and a sharp click). The ordinary shoes
// follow the recordings' spectrum, which falls 10-20 dB from 250 Hz to
// 1-2 kHz. See shoe() and sole().
// Wet pavement is the same shoes on a street after rain, after recordings:
// with the heel a short smack of the film of water, then for a tenth of a
// second or so a thin sticky patter, some 15 dB under it, as the sole rolls
// on and peels off; about one step in ten finds a puddle. See film().
// Sand is the patch's snow texture made darker and softer: its crunch
// swept lower (300 to 3300 Hz rather than 700 to 9700) and its packing
// noise slower.
// Added, not in the patch: several walkers crossing the field, each on a
// straight line placed by a Spot that follows it; IRREGULAR, a little
// change of stride and force from step to step (the patch's phasor is
// exact); WEIGHT, a factor on the three sliders.
#pragma once

#include "engine.hpp"
#include "gens.hpp"
#include "liquid.hpp"

namespace locus {

struct Footsteps : Engine {
    const char* name() const override { return "Footsteps"; }
    const char* family() const override { return "City and machines"; }
    const char* amountLabel() const override { return "people"; }
    const char* paramLabel(int i) const override {
        static const char* l[4] = {"pace", "weight", "irregular", "roll"};
        return l[i];
    }
    int variantCount() const override { return 9; }
    const char* variantName(int v) const override {
        static const char* n[9] = {"Dirt", "Gravel", "Wood", "Grass", "Snow", "Puddles", "Pavement", "Sand", "Wet pavement"};
        return n[v];
    }
    float trim() const override {
        static const float t[9] = {1.65f, 0.72f, 0.75f, 2.1f, 1.25f, 0.78f, 0.22f, 1.5f, 0.22f};
        return t[variant];
    }
    enum { DIRT, GRAVEL, WOOD, GRASS, SNOW, PUDDLES, PAVEMENT, SAND, WETPAVE };
    bool hardGround() const { return variant == PAVEMENT || variant == WETPAVE; }

    enum { kWalkers = 6 };
    enum { kBubbles = 32 };
    enum { kCos = 2048 };

    // Pd's cos~ / osc~ table, read with linear interpolation; x in cycles
    static const float* cosTable() {
        static float t[kCos + 1];
        static bool done = false;
        if (!done) {
            for (int i = 0; i <= kCos; i++) t[i] = std::cos(kTwoPi * (float)i / kCos);
            done = true;
        }
        return t;
    }
    static float pdCos(const float* t, float x) {
        x -= (float)(int)x;
        if (x < 0.f) x += 1.f;
        float f = x * kCos;
        int i = (int)f;
        if (i >= kCos) i = kCos - 1;
        float fr = f - (float)i;
        return t[i] + (t[i + 1] - t[i]) * fr;
    }
    // Pd's lop~: y += min(1, 2 pi f / sr) (x - y)
    struct PdLop {
        float c = 0.f, y = 0.f;
        void set(float sr, float hz) { c = clampf(hz * kTwoPi / sr, 0.f, 1.f); }
        float step(float x) { y += c * (x - y); return y; }
        void reset() { y = 0.f; }
    };
    // Pd's hip~ (0.44 on), with its gain normalisation
    struct PdHip {
        float coef = 0.f, norm = 1.f, last = 0.f;
        void set(float sr, float hz) {
            coef = clampf(1.f - hz * kTwoPi / sr, 0.f, 1.f);
            norm = 0.5f * (1.f + coef);
        }
        float step(float x) {
            float n = x + coef * last;
            float y = norm * (n - last);
            last = n;
            return y;
        }
        void reset() { last = 0.f; }
    };
    // Pd's vcf~: a complex one-pole resonator, r = 1 - w / Q, the real part
    struct PdVcf {
        float re = 0.f, im = 0.f, qinv = 1.f, amp = 1.f;
        void setQ(float q) {
            qinv = q > 0.f ? 1.f / q : 0.f;
            amp = 2.f - 2.f / (q + 2.f);
        }
        float step(const float* t, float x, float hz, float sr) {
            float cf = std::max(0.f, hz * kTwoPi / sr);
            float r = qinv > 0.f ? 1.f - cf * qinv : 0.f;
            if (r < 0.f) r = 0.f;
            float c = cf * (1.f / kTwoPi);
            float cr = r * pdCos(t, c), ci = r * pdCos(t, c - 0.25f);
            float re2 = re;
            re = amp * (1.f - r) * x + cr * re2 - ci * im;
            im = ci * re2 + cr * im;
            return re;
        }
        void reset() { re = im = 0.f; }
    };

    // one foot: its ramp's state and its texture's filters
    struct Foot {
        PdLop l[6];
        PdHip h[2];
        PdVcf vcf;
        PdBp bp[8];
        float ph1 = 0.f, ph2 = 0.f;   // osc~ phases
        float n1 = 1.f, n2 = 1.f, n3 = 1.f; // this step's slider factors
        bool down = false;
        void reset() {
            for (int i = 0; i < 6; i++) l[i].reset();
            h[0].reset(); h[1].reset();
            vcf.reset();
            for (int i = 0; i < 8; i++) bp[i].reset();
            ph1 = ph2 = 0.f;
            n1 = n2 = n3 = 1.f;
            down = false;
        }
    };
    struct Walker {
        bool walking = false;
        bool first = false;   // the first walk after a reset starts partway in
        float idle = 1.f;
        // the path: closest point (cx, cy), direction (dx, dy), s along it
        float cx = 0.f, cy = 4.f, dx = 1.f, dy = 0.f, s = 0.f, half = 10.f;
        // the stretch at each end over which the steps come up and die away
        float fade = 7.f;
        float edge() const { return clampf((half - std::fabs(s)) / fade, 0.f, 1.f); }
        float paceMul = 1.f, level = 1.f;
        // splitphase
        float lopWs = 0.f, ph = 0.f, active = 0.f, activeTarget = 0.f, rateMul = 1.f;
        // the heel / ball control: lop~ 0.5 of the speed, snapshot every 100 ms
        float lopAcc = 0.f, snapTimer = 0.f, ball = 0.5f;
        Foot foot[2];
        // puddles
        VdBubble bub[kBubbles];
        // the slap, the splash after it, the spray, the foot drawn out
        float slapE = 0.f, slapDec = 0.f;
        float splT = 1.f, splLen = 0.2f, splAmp = 0.f, gushAt = 0.4f, gush = 0.f;
        float spyAt = -1.f, spyT = 1.f, spyLen = 0.3f, spyAmp = 0.f;
        float outAt = -1.f, outT = 1.f, outLen = 0.15f, outAmp = 0.f;
        Walk lumpLow;
        float splDec = 0.03f, splBub = 0.f;
        int tick = 0;   // the filters that move are retuned every 16 samples
        OnePole slapHp, slapLp, splHp, splLp, spyHp, spyHp2, spyLp;
        Svf slapBp, outBp;
        // wet pavement: the film of water under the sole
        float smackE = 0.f, smackDec = 0.f;
        float filmT = 1.f, filmLen = 0.15f, filmAmp = 0.f, filmPeak = 0.5f;
        float grainE = 0.f, grainDec = 0.f;
        Svf smackBp, filmBp;
        OnePole smackLp, filmLp;
        int puddle = 0;   // steps left in the puddle it walked into
        // pavement: the shoe, its modes and the pulses that strike them
        int shoe = 0;
        float shoeK = 1.f;
        enum { kModes = 3, kTicks = 5 };
        float mRe[kModes], mIm[kModes], mCr[kModes], mCi[kModes], mG[kModes], mA[kModes];
        float pulseT = 1.f, pulseLen = 0.f, pulseAmp = 0.f, pulsePrev = 0.f;
        float clickE = 0.f, clickDec = 0.f;
        OnePole clickHp;
        float tickAt[kTicks], tickAmp[kTicks];
        Spot spot;
    };
    Walker w[kWalkers];
    int variant = DIRT;
    int slots = 2;
    float people = 0.5f, pace = 0.5f, weight = 0.5f, irregular = 0.5f, roll = 0.5f;
    // Scenes can send the walkers further off, a factor on their paths
    float farther = 1.f;
    float ws = 0.14f, weightMul = 1.f, rollSlider = 0.173f;

    void tuneFoot(float sr, Foot& f) {
        switch (variant) {
        case DIRT:
        case PUDDLES:
            f.l[0].set(sr, 80.f);
            f.h[0].set(sr, 200.f);
            break;
        case GRAVEL:
            f.l[0].set(sr, 300.f); f.l[1].set(sr, 2000.f); f.l[2].set(sr, 50.f);
            f.h[0].set(sr, 400.f); f.h[1].set(sr, 200.f);
            f.vcf.setQ(3.f);
            break;
        case WOOD: {
            static const float hz[8] = {95.f, 134.f, 139.f, 154.f, 123.f, 156.f, 189.f, 201.f};
            static const float q[8] = {90.f, 90.f, 90.f, 90.f, 20.f, 90.f, 90.f, 70.f};
            for (int i = 0; i < 8; i++) f.bp[i].set(sr, hz[i], q[i]);
            break;
        }
        case GRASS:
            f.l[0].set(sr, 16.f); f.l[1].set(sr, 300.f); f.l[2].set(sr, 2000.f);
            f.h[0].set(sr, 2500.f); f.h[1].set(sr, 900.f);
            f.vcf.setQ(1.f);
            break;
        case SNOW:
            f.l[0].set(sr, 110.f); f.l[1].set(sr, 900.f); f.l[2].set(sr, 50.f);
            f.l[3].set(sr, 70.f); f.l[4].set(sr, 10.f);
            f.h[0].set(sr, 300.f);
            f.vcf.setQ(0.5f);
            break;
        case SAND:
            f.l[0].set(sr, 80.f); f.l[1].set(sr, 600.f); f.l[2].set(sr, 30.f);
            f.l[3].set(sr, 45.f); f.l[4].set(sr, 6.f);
            f.h[0].set(sr, 150.f);
            f.vcf.setQ(0.5f);
            break;
        }
    }

    void reset(Context& ctx, int var) override {
        variant = var;
        Rng& rng = *ctx.rng;
        cosTable();
        for (int i = 0; i < kWalkers; i++) {
            Walker& a = w[i];
            a.walking = false;
            a.s = 0.f;
            a.lopWs = a.ph = a.active = a.activeTarget = 0.f;
            a.rateMul = 1.f;
            a.lopAcc = 0.f; a.snapTimer = 0.f; a.ball = 0.5f;
            for (int k = 0; k < 2; k++) { a.foot[k].reset(); tuneFoot(ctx.sr, a.foot[k]); }
            for (int k = 0; k < kBubbles; k++) a.bub[k].on = false;
            dryPuddle(a);
            clearShoe(a);
            a.spot.reset();
            // the first walker is on its way at once, the others follow
            a.idle = i == 0 ? rng.range(0.f, 0.3f) : rng.range(0.5f, 6.f);
            a.first = i == 0;
        }
    }

    void startWalk(Context& ctx, Walker& a) {
        Rng& rng = *ctx.rng;
        a.walking = true;
        // mostly across, some toward or away
        float th = rng.range(-0.6f, 0.6f) + (rng.chance(0.5f) ? kPi : 0.f);
        a.dx = std::cos(th); a.dy = std::sin(th);
        float d = (a.first ? rng.range(2.5f, 6.f) : rng.range(2.5f, 12.f)) * farther;
        a.cx = -a.dy * d; a.cy = a.dx * d;
        if (a.cy < 0.f) { a.cx = -a.cx; a.cy = -a.cy; } // in front, mostly
        // everyone has a pace of their own, on the whole stride rate: on the
        // slider alone it would all but vanish at a walk
        a.paceMul = rng.range(0.88f, 1.12f);
        // a walker comes from too far to be heard and goes as far again: some
        // six seconds at each end, whatever the pace, or the steps would
        // start from nowhere and stop as if the walker had
        float mps = 3.f * (ws + 0.2f) * a.paceMul * lerpf(1.3f, 1.9f, clampf(ws * 2.f, 0.f, 1.f));
        a.fade = clampf(6.f * mps, 6.f, 25.f);
        a.half = rng.range(5.f, 9.f) * std::sqrt(farther) + a.fade;
        a.s = -a.half;
        a.active = 0.f;
        // the first one partway in and already walking, so a layer never
        // starts silent
        if (a.first) { a.s = -a.half * rng.range(0.3f, 0.6f); a.first = false; a.active = 1.f; }
        a.activeTarget = 1.f;
        a.level = rng.range(0.7f, 1.15f);
        // splitphase: "bashphase" restarts the phasor as the walk starts
        a.ph = 0.f;
        a.lopWs = ws;
        a.lopAcc = a.lopWs;
        a.ball = 0.5f;
        a.rateMul = 1.f;
        for (int k = 0; k < 2; k++) { a.foot[k].reset(); tuneFoot(ctx.sr, a.foot[k]); }
        // pavement: a shoe for this walker
        {
            float u = rng.uni();
            // most people in rubber or leather soles, a few in heels
            a.shoe = u < 0.12f ? 0 : u < 0.5f ? 1 : 2;
            a.shoeK = rng.range(0.88f, 1.14f);
            clearShoe(a);
        }
        dryPuddle(a);
        a.spot.reset();
    }

    void control(Context& ctx, const Controls& c) override {
        Rng& rng = *ctx.rng;
        float dt = kBlock / ctx.sr;
        people = c.amount; pace = c.p[0]; weight = c.p[1]; irregular = c.p[2]; roll = c.p[3];
        int cap = std::min<int>(kWalkers, ctx.cap(kWalkers));
        slots = std::min(cap, 1 + (int)(people * people * 5.f + 0.5f));
        // PACE is the patch's walkspeed slider, 0.057 at the centre (the
        // patch saves 0.14, two steps a second, which reads as hurried):
        // 1.2 steps a second at the bottom, 1.5 at the centre, a run at the top
        ws = expmap(pace, 0.005f, 0.653f);
        weightMul = expmap(weight, 0.62f, 1.6f);
        // ROLL is the patch's roll slider, its saved 0.173 at the centre
        rollSlider = 0.6f * std::pow(roll, 1.8f);
        float idleMean = expmap(people, 12.f, 1.f);
        for (int i = 0; i < kWalkers; i++) {
            Walker& a = w[i];
            for (int b = 0; b < kBubbles; b++) if (a.bub[b].on) a.bub[b].tidy();
            if (!a.walking) {
                if (i >= slots) continue;
                a.idle -= dt;
                if (a.idle <= 0.f) startWalk(ctx, a);
                else continue;
            }
            // metres per second from strides per second
            float speed = 3.f * (a.lopWs + 0.2f) * a.paceMul * a.rateMul * lerpf(1.3f, 1.9f, clampf(a.lopWs * 2.f, 0.f, 1.f));
            a.s += speed * dt;
            float x = a.cx + a.dx * a.s, y = a.cy + a.dy * a.s;
            float horiz = std::sqrt(x * x + y * y);
            float az = x / std::max(0.3f, horiz);
            a.spot.update(*ctx.space, az, std::max(0.15f, horiz) / kNominal);
            // far off the crunch loses its highs before it is gone
            float e = a.edge();
            if (e < 1.f) a.spot.air.setFreq(ctx.sr, 1800.f + 10000.f * e * e);
            if (a.s >= a.half) a.activeTarget = 0.f;
            if (a.activeTarget == 0.f && a.active <= 0.f) {
                a.walking = false;
                a.idle = rng.expo(idleMean) + 0.3f;
            }
            // the heel / ball balance: snapshot~ every 100 ms
            a.snapTimer -= dt;
            if (a.snapTimer <= 0.f) {
                a.snapTimer += 0.1f;
                a.ball = clampf(0.5f + 1.7f * (a.lopWs - a.lopAcc), 0.f, 1.f);
            }
        }
    }

    // the patch's polycurve
    static float poly(float x, float n) { return -1.5f * n * (x * x * x - x) * (1.f - x); }

    void process(Context& ctx, Bus& bus) override {
        Rng& rng = *ctx.rng;
        float sr = ctx.sr, isr = 1.f / sr;
        const float* ct = cosTable();
        float c1 = clampf(kTwoPi * 1.f / sr, 0.f, 1.f);   // lop~ 1
        float c05 = clampf(kTwoPi * 0.5f / sr, 0.f, 1.f); // lop~ 0.5
        float lineStep = 1.f / (0.5f * sr);              // line~ 500 ms
        for (int i = 0; i < kWalkers; i++) {
            Walker& a = w[i];
            if (!a.walking) continue;
            float wsW = ws;
            float edge = a.edge();
            float lv = a.level * edge * edge;
            float heel = 1.f - a.ball;
            for (int n = 0; n < kBlock; n++) {
                // splitphase
                a.lopWs += c1 * (wsW - a.lopWs);
                a.lopAcc += c05 * (wsW - a.lopAcc);
                if (a.active < a.activeTarget) a.active = std::min(a.activeTarget, a.active + lineStep);
                else if (a.active > a.activeTarget) a.active = std::max(a.activeTarget, a.active - lineStep);
                float before = a.ph;
                a.ph += 3.f * (a.lopWs + 0.2f) * a.paceMul * a.rateMul * isr;
                a.ph -= std::floor(a.ph);
                float cw = std::max(0.02f, 0.98f - a.lopWs);
                float out = 0.f;
                for (int k = 0; k < 2; k++) {
                    Foot& f = a.foot[k];
                    float p = k == 0 ? a.ph : a.ph + 0.5f;
                    float pb = k == 0 ? before : before + 0.5f;
                    p -= std::floor(p);
                    pb -= std::floor(pb);
                    // a new contact: this step's own force, an event
                    if (p < pb) {
                        float v = irregular * 0.3f;
                        f.n1 = 1.f + v * rng.bi();
                        f.n2 = 1.f + v * rng.bi();
                        f.n3 = 1.f + v * rng.bi();
                        if (k == 0) a.rateMul = 1.f + irregular * 0.08f * rng.bi();
                        if (a.active > 0.5f && lv > 0.1f) bus.event[n] = 1;
                        if (variant == PUDDLES && a.active > 0.1f) splash(ctx, a);
                        if (variant == PAVEMENT && a.active > 0.1f) shoe(ctx, a, 1.f, true);
                        if (variant == WETPAVE && a.active > 0.1f) {
                            // a puddle now and then, one step long or two
                            if (a.puddle > 0) a.puddle--;
                            else if (rng.chance(0.08f)) a.puddle = 1 + rng.below(2);
                            shoe(ctx, a, a.puddle > 0 ? 0.4f : 0.85f, true);
                            if (a.puddle > 0) splash(ctx, a);
                            else film(sr, rng, a);
                        }
                    }
                    float x = std::min(p, cw) / cw + 1e-5f;
                    x -= std::floor(x);
                    x *= a.active;
                    // foot
                    float X = clampf(x, 0.f, 0.75f) * 1.33333f;
                    float xh = clampf(X, 0.f, 0.33333f) * 3.f;
                    float xr = (clampf(X, 0.125f, 0.875f) - 0.125f) * 1.33333f;
                    float xb = (clampf(X, 0.666666f, 1.f) - 0.666666f) * 3.f;
                    float g = poly(xh, 3.f * heel * f.n1 * weightMul) + poly(xr, 3.f * rollSlider * f.n2 * weightMul) +
                              poly(xb, 3.f * a.ball * f.n3 * weightMul);
                    // gravel, grass and snow scale their output by g: a foot
                    // in the air (g near 0, the ramp resting) adds nothing
                    if (hardGround()) continue;
                    if (g < 1e-3f && (variant == PUDDLES || variant == GRAVEL || variant == GRASS || variant == SNOW || variant == SAND)) continue;
                    // in water the ground is heard through it, softer
                    out += texture(ct, f, g, sr, rng) * (variant == PUDDLES ? 0.08f : 1.f);
                }
                if (variant == PUDDLES) out += water(ctx, a, sr, rng);
                if (hardGround()) out += sole(ctx, a, sr, rng);
                if (variant == WETPAVE) out += 2.2f * water(ctx, a, sr, rng) + wet(a, sr, rng);
                a.spot.put(out * lv * 4.f, bus, n);
            }
        }
    }

    float texture(const float* ct, Foot& f, float g, float sr, Rng& rng) {
        switch (variant) {
        case DIRT:
        case PUDDLES: {
            float g4 = g * g; g4 *= g4;
            float fr1 = 70.f + 70.f * ((g + 0.3f) * 70.f * f.l[0].step(rng.bi()));
            f.ph1 += fr1 / sr; f.ph1 -= (float)(int)f.ph1; if (f.ph1 < 0.f) f.ph1 += 1.f;
            float crackle = clampf(f.h[0].step(pdCos(ct, f.ph1)), -1.f, 1.f) * 0.04f;
            f.ph2 += (40.f + 500.f * g4) / sr; f.ph2 -= (float)(int)f.ph2;
            return 0.5f * g4 * pdCos(ct, f.ph2) + crackle;
        }
        case GRAVEL: {
            float nz = rng.bi();
            float r = f.l[0].step(nz) / nonzero(f.l[1].step(nz));
            float s = f.h[0].step(r);
            s = clampf(s * s * 0.01f, -0.9f, 0.9f);
            float fc = clampf(f.l[2].step(rng.bi()) * 50000.f + g * 1000.f, 500.f, 10000.f);
            return f.h[1].step(f.vcf.step(ct, s, fc, sr)) * 2.f * g;
        }
        case WOOD: {
            float a = rng.bi(), b = rng.bi();
            float s1 = f.bp[0].step(a) + f.bp[1].step(a) + f.bp[2].step(a) + f.bp[3].step(a);
            float s2 = f.bp[4].step(b) + f.bp[5].step(b) + f.bp[6].step(b) + f.bp[7].step(b);
            return std::sqrt(std::max(0.f, g)) * 6.f * s1 * 0.5f + 2.f * g * g * 8.f * s2 * 0.6f;
        }
        case GRASS: {
            float g4 = g * g; g4 *= g4;
            f.ph1 += (30.f + 600.f * g4) / sr; f.ph1 -= (float)(int)f.ph1;
            float thud = clampf(pdCos(ct, f.ph1), 0.f, 0.5f) * g4 * 0.8f;
            float fc = clampf(f.l[0].step(rng.bi()) * 23800.f + 3400.f, 2000.f, 10000.f);
            float nz = rng.bi();
            float r = f.h[0].step(f.l[1].step(nz) / nonzero(f.l[2].step(nz)));
            r = r * r; r = r * r;
            r = clampf(r * 1e-5f, -0.9f, 0.9f);
            float y = f.h[1].step(f.vcf.step(ct, r, fc, sr)) * 0.3f;
            return thud + y * g;
        }
        case SNOW:
        case SAND: {
            float na = rng.bi(), nb = rng.bi();
            float a = f.l[0].step(na) / nonzero(f.l[1].step(na));
            float b = f.l[2].step(nb) / nonzero(f.l[3].step(nb));
            float c = f.l[4].step(nb) * 17.f;
            float s = clampf(a * b * (c * c + 0.5f), -1.f, 1.f);
            s = f.h[0].step(s);
            if (variant == SAND) return f.vcf.step(ct, s, g * 3000.f + 300.f, sr) * g * 0.25f;
            return f.vcf.step(ct, s, g * 9000.f + 700.f, sr) * g * 0.2f;
        }
        }
        return 0.f;
    }
    // Pd's /~ gives 0 for a 0 divisor; a lowpassed noise is never exactly 0
    // but can pass near it, and the clip~ after takes what comes
    static float nonzero(float x) {
        if (std::fabs(x) < 1e-12f) return x < 0.f ? -1e-12f : 1e-12f;
        return x;
    }

    void clearShoe(Walker& a) {
        for (int k = 0; k < Walker::kModes; k++) { a.mRe[k] = a.mIm[k] = 0.f; a.mCr[k] = 1.f; a.mCi[k] = 0.f; a.mG[k] = 0.f; a.mA[k] = 0.f; }
        a.pulseT = 1.f; a.pulseLen = 0.f; a.pulseAmp = 0.f; a.pulsePrev = 0.f;
        a.clickE = 0.f; a.clickHp.reset();
        for (int k = 0; k < Walker::kTicks; k++) a.tickAt[k] = -1.f;
    }

    // Pavement only: tune the walker's modes for a contact (heel) or a tick
    // of the sole's front, and start the pulse that strikes them.
    void strike(float sr, Rng& rng, Walker& a, float amp, bool tick) {
        // per shoe: three modes (Hz, ms to -60 dB, gain), the pulse width
        static const float hz[3][3] = {{1100.f, 2600.f, 220.f}, {420.f, 1700.f, 150.f}, {250.f, 1200.f, 110.f}};
        static const float t60[3][3] = {{8.f, 4.f, 10.f}, {9.f, 3.f, 14.f}, {7.f, 3.f, 12.f}};
        static const float gn[3][3] = {{1.f, 0.5f, 0.4f}, {1.f, 0.45f, 0.8f}, {1.f, 0.4f, 0.9f}};
        static const float pw[3] = {0.15f, 0.45f, 1.2f};
        int sh = a.shoe;
        // the front of the sole: a click, no ringing to speak of
        static const float ck[3] = {0.4f, 0.1f, 0.05f};
        a.clickDec = std::exp(-1.f / ((tick ? 0.0004f : 0.0006f) * sr));
        a.clickHp.setFreq(sr, tick ? 1500.f : 700.f);
        // heels tick; a flat sole slaps down whole, a softer second tock
        if (tick && sh == 0) { a.clickE = ck[sh] * amp * 1.5f; return; }
        a.clickE = ck[sh] * amp;
        for (int k = 0; k < Walker::kModes; k++) {
            float f = hz[sh][k] * a.shoeK * rng.range(0.92f, 1.08f);
            float t = t60[sh][k] * 0.001f * rng.range(0.85f, 1.2f);
            float rad = std::exp(-6.9f / (t * sr));
            float w = kTwoPi * std::min(f, 0.45f * sr) / sr;
            a.mCr[k] = rad * std::cos(w); a.mCi[k] = rad * std::sin(w);
            a.mG[k] = gn[sh][k];
        }
        a.pulseLen = pw[sh] * 0.001f * rng.range(0.8f, 1.25f);
        a.pulseT = 0.f;
        a.pulseAmp = amp;
    }

    // A contact: the heel strikes now, the front of the sole lands in a few
    // ticks a tenth of a second later.
    void shoe(Context& ctx, Walker& a, float amt, bool) {
        Rng& rng = *ctx.rng;
        // a hard heel's short pulse drives its modes far harder than a soft
        // sole's: levelled so the three peak within a few dB of each other
        static const float lvl[3] = {0.35f, 0.6f, 0.7f};
        static const float tk[3] = {1.f, 0.5f, 0.25f};
        float wk = weightMul * rng.range(0.8f, 1.15f) * (1.f + irregular * 0.3f * rng.bi()) * amt;
        strike(ctx.sr, rng, a, lvl[a.shoe] * wk, false);
        float stride = 1.f / (3.f * (ws + 0.2f) * a.paceMul);
        float t = std::min(0.11f, stride * 0.15f) * rng.range(0.8f, 1.15f);
        int n = 1 + rng.below(Walker::kTicks);
        for (int k = 0; k < Walker::kTicks; k++) {
            a.tickAt[k] = k < n ? t + k * rng.range(0.008f, 0.025f) : -1.f;
            a.tickAmp[k] = lvl[a.shoe] * tk[a.shoe] * wk * rng.range(0.1f, 0.3f) * (0.5f + roll);
        }
        // a flat sole: the shoe rolls onto the heel in two or three small
        // contacts over the next 25 ms, then the front slaps down whole,
        // 5-10 dB under the heel
        if (a.shoe != 0) {
            for (int k = 0; k < Walker::kTicks; k++) a.tickAt[k] = -1.f;
            int m = 2 + rng.below(2);
            float at = 0.f;
            for (int k = 0; k < m; k++) {
                at += rng.range(0.004f, 0.011f);
                a.tickAt[k] = at;
                a.tickAmp[k] = lvl[a.shoe] * wk * rng.range(0.15f, 0.4f) * (1.f - 0.25f * k);
            }
            a.tickAt[m] = t;
            a.tickAmp[m] = lvl[a.shoe] * wk * rng.range(0.32f, 0.55f) * (0.5f + roll);
        }
    }

    float sole(Context& ctx, Walker& a, float sr, Rng& rng) {
        float isr = 1.f / sr;
        for (int k = 0; k < Walker::kTicks; k++) {
            if (a.tickAt[k] < 0.f) continue;
            a.tickAt[k] -= isr;
            if (a.tickAt[k] < 0.f) strike(sr, rng, a, a.tickAmp[k], true);
        }
        // the pulse, a half sine; the modes are driven by its slope, so they
        // ring without a step of DC under them
        float x = 0.f;
        if (a.pulseT < a.pulseLen) {
            x = a.pulseAmp * std::sin(kPi * a.pulseT / a.pulseLen);
            a.pulseT += isr;
        }
        float d = (x - a.pulsePrev) * (0.15f / std::max(1e-5f, a.pulseLen * 1000.f) + 0.85f);
        a.pulsePrev = x;
        float y = 0.f;
        for (int k = 0; k < Walker::kModes; k++) {
            float re = a.mRe[k] * a.mCr[k] - a.mIm[k] * a.mCi[k] + d * a.mG[k];
            float im = a.mRe[k] * a.mCi[k] + a.mIm[k] * a.mCr[k];
            a.mRe[k] = re; a.mIm[k] = im;
            y += im;
        }
        if (a.clickE > 1e-5f) {
            y += a.clickHp.hp(rng.bi() * a.clickE) * 4.f;
            a.clickE *= a.clickDec;
        }
        return y * 2.f;
    }

    // Wet pavement only: a film of water, too thin to splash. The heel
    // smacks it; then, as the sole rolls on and lifts, it lets go in a patter
    // of tiny separate ticks, no two steps alike.
    void film(float sr, Rng& rng, Walker& a) {
        float wk = weightMul * rng.range(0.6f, 1.2f);
        a.smackE = 0.55f * wk;
        a.smackDec = std::exp(-1.f / (rng.range(0.004f, 0.011f) * sr));
        a.smackBp.set(sr, rng.range(700.f, 1300.f), 0.45f);
        a.smackLp.setFreq(sr, 4500.f);
        a.filmLp.setFreq(sr, 3500.f);
        a.filmT = 0.f;
        a.filmLen = rng.range(0.12f, 0.26f);
        a.filmPeak = rng.range(0.25f, 0.65f);
        a.filmAmp = wk * std::exp(0.45f * rng.gauss()) * (0.6f + 0.8f * roll);
        a.filmBp.set(sr, rng.range(1000.f, 2200.f), 0.5f);
    }
    float wet(Walker& a, float sr, Rng& rng) {
        float y = 0.f, isr = 1.f / sr;
        if (a.smackE > 1e-4f) {
            y += a.smackLp.lp(a.smackBp.bpNorm(rng.bi() * a.smackE)) * 2.f;
            a.smackE *= a.smackDec;
        }
        if (a.filmT < 1.f) {
            float u = a.filmT, d = (u - a.filmPeak) * 4.f;
            float e = std::min(1.f, u * 12.f) * (1.f - u) * (0.35f + 1.f / (1.f + d * d * d * d));
            if (rng.uni() < 260.f * e * isr) {
                a.grainE = std::max(a.grainE, std::exp(0.7f * rng.gauss() - 0.3f));
                a.grainDec = std::exp(-1.f / (rng.range(0.0004f, 0.0018f) * sr));
            }
            y += a.filmLp.lp(a.filmBp.bpNorm(rng.bi() * (a.grainE + 0.2f * e))) * a.filmAmp * 0.38f;
            a.grainE *= a.grainDec;
            a.filmT += isr / a.filmLen;
        }
        return y;
    }

    // Puddles only, not in the patch: a foot into shallow water, after nine
    // recordings (Freesound, CC0, measurement only). Every step is a small
    // splash: a slap on the surface, then the water pushed aside and closing
    // in again, which thins fast at first and is gone in a third of a second
    // or so. What makes it wet is bubbles: a crowd of short soft notes of
    // all sizes (van den Doel's, as Water has them), too many to hear one,
    // under a smooth thin hiss. The same shape in noise alone is a step in
    // sand or snow. Spray thrown up and falling back is a second thing,
    // which a stroll seldom does and a run nearly always. Lifting the foot
    // draws a little water after it.
    static void dryPuddle(Walker& a) {
        for (int k = 0; k < kBubbles; k++) a.bub[k].on = false;
        a.slapE = 0.f;
        a.splT = a.spyT = a.outT = 1.f;
        a.spyAt = a.outAt = -1.f;
        a.lumpLow.x = 0.f;
        a.slapLp.reset(); a.splHp.reset(); a.splLp.reset();
        a.spyHp.reset(); a.spyHp2.reset(); a.spyLp.reset();
        a.slapBp.reset(); a.outBp.reset();
        a.smackE = a.grainE = 0.f; a.filmT = 1.f; a.puddle = 0;
        a.smackBp.reset(); a.filmBp.reset(); a.smackLp.reset(); a.filmLp.reset();
    }
    void splash(Context& ctx, Walker& a) {
        Rng& rng = *ctx.rng;
        float sr = ctx.sr;
        // how hard the foot goes in: 0 at a stroll, 1 at a run
        float rate = 6.f * (ws + 0.2f) * a.paceMul;
        float v = clampf((rate - 1.2f) / 2.4f, 0.f, 1.f);
        // no two steps find the same depth of water
        float wk = weightMul * lerpf(0.85f, 1.2f, v) * std::exp(0.22f * rng.gauss());
        wk = std::min(wk, 2.f);
        a.slapE = 0.5f * wk;
        a.slapDec = std::exp(-6.9f / (rng.range(0.015f, 0.03f) * sr));
        a.slapBp.set(sr, rng.range(600.f, 1100.f), 0.5f);
        a.slapLp.setFreq(sr, 5000.f);
        a.splT = 0.f;
        a.splLen = rng.range(0.32f, 0.55f) * lerpf(1.f, 0.65f, v);
        a.splDec = rng.range(0.025f, 0.045f);
        a.splAmp = wk;
        a.splBub = rng.range(700.f, 1100.f);
        // the sole rolling on pushes a second rush: hardly any in water this
        // shallow, unless ROLL asks for it
        a.gushAt = rng.range(0.25f, 0.6f);
        a.gush = rng.range(0.f, 1.2f) * rollSlider;
        a.splHp.setFreq(sr, 1500.f);
        a.splLp.setFreq(sr, 8000.f);
        a.lumpLow.tau = 0.025f;
        if (rng.chance(0.06f + 0.9f * std::pow(v, 0.7f))) {
            a.spyAt = rng.range(0.05f, 0.1f);
            a.spyLen = rng.range(0.25f, 0.45f);
            a.spyAmp = wk * rng.range(0.5f, 1.f) * lerpf(0.5f, 1.f, v);
            a.spyHp.setFreq(sr, 2500.f); a.spyHp2.setFreq(sr, 2500.f);
            a.spyLp.setFreq(sr, 8000.f);
        }
        // the foot lifts some way into the step
        a.outAt = rng.range(0.9f, 1.15f) / rate;
        a.outLen = rng.range(0.1f, 0.2f);
        a.outAmp = 0.5f * wk * rng.range(0.4f, 1.f);
    }
    // one of the crowd: small, and gone in a few milliseconds, as in water
    // this shallow; a big one would gurgle
    void splashBubble(Walker& a, float sr, Rng& rng, float amp, float big) {
        for (int b = 0; b < kBubbles; b++) {
            if (a.bub[b].on) continue;
            float r = bubbleRadius(rng, 0.5f, big, 1.2f);
            a.bub[b].fire(sr, r, rng.range(0.f, 0.06f), amp * std::exp(0.5f * rng.gauss()), 0, 0, 2.f);
            return;
        }
    }
    float water(Context& ctx, Walker& a, float sr, Rng& rng) {
        (void)ctx;
        float y = 0.f;
        float isr = 1.f / sr;
        bool tune = (a.tick++ & 15) == 0;
        if (a.slapE > 1e-4f) {
            y += a.slapLp.lp(a.slapBp.bp(rng.bi())) * a.slapE;
            a.slapE *= a.slapDec;
        }
        if (a.splT < 1.f) {
            float u = a.splT, t = u * a.splLen;
            a.lumpLow.step(rng, isr);
            float k = (u - a.gushAt) * 7.f;
            // most of it with the slap, gone in a few hundredths; what stays
            // is the water closing in, well under it
            float e = std::min(1.f, 0.4f + t / 0.01f) * (1.f - u) * (std::exp(-t / a.splDec) + 0.22f * (1.f - u) * (1.f - u) + a.gush / (1.f + k * k * k * k));
            float m = std::exp(0.4f * a.lumpLow.x);
            if (rng.uni() < a.splBub * (0.25f + 0.75f * e) * m * isr) splashBubble(a, sr, rng, 0.12f * a.splAmp * e, 3.5f);
            // the sheet of water: a thin hiss, with no grain of its own
            y += a.splLp.lp(a.splHp.hp(rng.bi())) * e * a.splAmp * 0.28f;
            a.splT += isr / a.splLen;
        }
        if (a.spyAt >= 0.f) {
            a.spyAt -= isr;
            if (a.spyAt < 0.f) a.spyT = 0.f;
        }
        if (a.spyT < 1.f) {
            // droplets, hundreds of them: a fine patter, not a count of drops
            float u = a.spyT, e = std::min(1.f, u / 0.2f) * (1.f - u);
            float d = rng.uni() < 2500.f * e * isr ? rng.bi() * std::exp(0.5f * rng.gauss()) : 0.f;
            y += a.spyLp.lp(a.spyHp2.hp(a.spyHp.hp(d))) * e * a.spyAmp * 0.7f;
            if (rng.uni() < 120.f * e * isr) splashBubble(a, sr, rng, 0.5f * 0.12f * a.spyAmp * e, 2.f);
            a.spyT += isr / a.spyLen;
        }
        if (a.outAt >= 0.f) {
            a.outAt -= isr;
            if (a.outAt < 0.f) a.outT = 0.f;
        }
        if (a.outT < 1.f) {
            float u = a.outT, e = std::sin(kPi * u);
            if (tune || u <= 0.f) a.outBp.set(sr, 900.f + 900.f * u, 0.7f);
            y += a.outBp.bp(rng.bi()) * e * e * a.outAmp * 0.06f;
            if (rng.uni() < 220.f * e * isr) splashBubble(a, sr, rng, 0.5f * 0.12f * a.outAmp * e, 3.5f);
            a.outT += isr / a.outLen;
        }
        for (int b = 0; b < kBubbles; b++)
            if (a.bub[b].on) y += a.bub[b].step();
        return softLimit(y, 0.42f); // a heavy foot in a deep one must not spike
    }
};

} // namespace locus
