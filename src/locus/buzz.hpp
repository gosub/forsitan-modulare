// locus - Buzz, flying insects: Farnell's patches for the wings, the
// flight on top.
//
// The sound of each insect is a port of the signal flow of one of Andy
// Farnell's Pure Data patches for Designing Sound (MIT Press 2010, chapter 50
// and the insects collection that comes with it), with Pd's own objects
// reproduced where the sound depends on them (lop~, hip~ and bp~ by Pd's
// coefficient laws, phasor~, osc~ as a table cosine):
//   Fly       buzzing-housefly.pd, the book's figure 50.14: two flywing.pd
//             wings. One noise through two lop~ 4, * 700, + 220 Hz is the
//             beat of both (the book: modulating each wing separately sounds
//             completely wrong); a second noise through two lop~ 5 gives the
//             wing resonance 5 + 40 n and the second wing's offset 3 n Hz.
//             The wing (figure 50.13): a phasor bent into an asymmetric
//             triangle, 12 min(0.2 p, 1 - p) - 1; the upstroke is its
//             positive half to the fourth power, * 2; the downstroke its
//             negative half plus half of itself times cos(2 pi wrap(res x)),
//             the underdamped wobble; the sum through hip~ 700. Both wings
//             * 0.1.
//   Mosquito  "mosquito" from insectsall.pd: two phasor~ wings at 600 Hz plus
//             3000 * lop~ 0.2 and 2000 * lop~ 1 of one noise, the second wing
//             off the first by an osc~ whose frequency is that 2000 * lop~ 1;
//             each wing a pulse, phasor > 0.97, through bp~ 8000 Q12; * 0.02
//   Bee       "bee" from insectsall.pd: the mosquito's patch at 300 Hz plus
//             5000 * lop~ 0.2 and 2000 * lop~ 1, through bp~ 6000 Q12
//   Swarm     many bees round a cloud
// Knobs onto the patches' own numbers: Wingbeat scales the base beat (220,
// 600, 300 Hz) from 0.6 to 1.65 times; Erratic scales the noise depths
// (700, 40 and 3 for the fly; 3000 and 2000 for mosquito and bee) from a
// fifth to twice, and makes the flight darting; Texture is the fly's wing
// resonance (5 + 40 n, times 0.4 to 2.5) and the pulse width of the
// mosquito's and bee's wings (phasor > 0.97, 1.5% to 6%).
// The noise into the lop~ chains is scaled by sqrt(sr / 48000), so the
// wander is the patch's at 48 kHz at any rate. The patches' random on/off
// gate (noise through two lop~ 0.2, its sign) and their fixed pan are left
// to the flight below, which lands and places the insects.
// After recordings, where the patches were far too thin: the fly keeps its
// beat (hip~ 120, not 700, and 195 Hz) and is softened over 2.2 kHz; the bee
// and the swarm beat at 235-240 Hz and are mostly that beat and the next few
// partials, the patch's band at 6 kHz only a trace over them.
//
// What is ours, the flight: each insect wanders round a resting place on a
// damped spring, with darts (Erratic), lands now and then (flies, bees) and
// falls silent, taking off with the beat rising into its own; its beat
// rises a little with speed. Now and then one leaves its place on a line
// that passes close to the listener and settles on the far side: a moving
// source, heard through a delay whose length follows the distance
// (Doppler), a gain that rises steeply inside a metre and the Spot following
// the azimuth; the event fires at the closest point. Swarm is many bees round
// a cloud whose centre does the wandering and the passing.
#pragma once

#include "engine.hpp"
#include "gens.hpp"

namespace locus {

struct Buzz : Engine {
    const char* name() const override { return "Buzz"; }
    const char* family() const override { return "Animals"; }
    const char* amountLabel() const override { return "count"; }
    const char* paramLabel(int i) const override {
        static const char* l[4] = {"wingbeat", "erratic", "fly-by", "texture"};
        return l[i];
    }
    int variantCount() const override { return 4; }
    const char* variantName(int v) const override {
        static const char* n[4] = {"Mosquito", "Fly", "Bee", "Swarm"};
        return n[v];
    }
    float trim() const override {
        static const float t[4] = {29.4f, 2.0f, 1.6f, 1.3f};
        return t[variant];
    }
    enum { MOSQUITO, FLY, BEE, SWARM };

    enum { kMax = 24 };
    enum { kLine = 8192 };   // the Doppler line, 170 ms at 48 kHz

    // Pd's lop~: k = 2 pi f / sr, clipped to 0..1
    struct Lop {
        float y = 0.f, k = 0.f;
        void set(float sr, float hz) { k = clampf(hz * kTwoPi / sr, 0.f, 1.f); }
        float step(float x) { y += k * (x - y); return y; }
    };
    // Pd's hip~ (0.44 on): coef = 1 - 2 pi f / sr, output scaled by (1 + coef) / 2
    struct Hip {
        float last = 0.f, coef = 0.f, norm = 1.f;
        void set(float sr, float hz) { coef = clampf(1.f - hz * kTwoPi / sr, 0.f, 1.f); norm = 0.5f * (1.f + coef); }
        float step(float x) { float n = x + coef * last; float y = norm * (n - last); last = n; return y; }
    };
    // cos(2 pi x), as Pd's osc~ and cos~: a table read with interpolation
    enum { kCos = 2048 };
    static const float* cosTable() {
        static float t[kCos + 1];
        static bool done = false;
        if (!done) {
            for (int i = 0; i <= kCos; i++) t[i] = std::cos(kTwoPi * i / kCos);
            done = true;
        }
        return t;
    }
    static float cosT(const float* t, float x) {
        x -= std::floor(x);
        float f = x * kCos;
        int i = (int)f;
        f -= (float)i;
        i &= kCos - 1;
        return t[i] + (t[i + 1] - t[i]) * f;
    }
    // flywing.pd: one wing, phase p, resonance res
    static float flywing(const float* t, float p, float res) {
        float w = 12.f * std::min(0.2f * p, 1.f - p) - 1.f;
        float neg = std::min(w, 0.f), pos = std::max(w, 0.f);
        float x = res * neg;
        float up = pos * pos;
        return 0.5f * neg * cosT(t, x) + neg + 2.f * up * up;
    }

    // A moving source: a fractional delay whose length is the distance over
    // the speed of sound, so an approaching insect is compressed (higher)
    // and a receding one stretched, plus the near gain and the Spot. The
    // delay and gain are ramped across each block.
    struct BuzzMover {
        Ring<kLine> line;
        Spot spot;
        float d0 = 0.f, d1 = 0.f, g0 = 0.f, g1 = 0.f;
        void reset() { line.clear(); spot.reset(); d0 = d1 = g0 = g1 = 0.f; }
        void update(Context& ctx, float x, float y, float z, bool jump, bool fades) {
            float horiz = std::sqrt(x * x + y * y);
            float dist = std::max(0.12f, std::sqrt(horiz * horiz + z * z));
            float az = x / std::max(0.05f, horiz) * (horiz / (horiz + 0.15f));
            d0 = jump ? -1.f : d1;
            d1 = std::min(dist / 343.f * ctx.sr, (float)(kLine - 4));
            if (d0 < 0.f) d0 = d1;
            // inside a metre and a half the softened law of Space gives way
            // to something closer to the inverse law: the whine at the ear
            float near = std::min(6.f, 1.5f / std::min(1.5f, dist));
            // and across the room a single insect is soon faint
            if (fades && dist > 1.5f) near = 1.5f / dist;
            g0 = jump ? near : g1;
            g1 = near;
            spot.update(*ctx.space, az, dist / kNominal, jump);
        }
        void put(float x, Bus& bus, int n) {
            float t = (n + 1) * (1.f / kBlock);
            line.push(x);
            float y = line.read(d0 + (d1 - d0) * t) * (g0 + (g1 - g0) * t);
            spot.put(y, bus, n);
        }
        // a swarm bee, slow and never near: no Doppler
        void putStill(float x, Bus& bus, int n) {
            float t = (n + 1) * (1.f / kBlock);
            spot.put(x * (g0 + (g1 - g0) * t), bus, n);
        }
    };

    struct Insect {
        // flight, metres and m/s; the listener at the origin facing +y
        float x = 0.f, y = 3.f, z = 0.5f, vx = 0.f, vy = 0.f;
        float ax = 0.f, ay = 3.f;          // the resting place it hovers round
        float ox = 0.f, oy = 0.f;          // a swarm bee's place in the cloud
        float moveTimer = 0.f;             // to the next change of place
        bool passing = false, passed = false;
        float sx = 0.f, sy = 0.f, ex = 0.f, ey = 0.f, pt = 0.f, pdur = 1.f;
        float jx = 0.f, jy = 0.f;          // jitter round the pass line
        bool flying = true;
        float flyTimer = 1.f;
        float amp = 0.f, lift = 1.f;       // smoothed level and takeoff pitch
        bool clean = true;                 // the line holds nothing stale
        // sound
        float f0 = 220.f, level = 1.f;
        float ph1 = 0.f, ph2 = 0.f, det = 0.f;
        Lop la1, la2, lb1, lb2;  // fly: lop~ 4 x2, lop~ 5 x2; mosquito/bee: lop~ 0.2, lop~ 1
        Hip h1, h2;              // the wings' hip~ 700
        PdBp bp1, bp2;           // the wings' bp~
        Svf body;                // a bee's own weight of sound, low
        float air = 0.f, hp = 0.f;
        BuzzMover mover;
    };
    Insect in[kMax];

    // the swarm's cloud, which wanders and passes like an insect
    float cx = 0.f, cy = 6.f, cvx = 0.f, cvy = 0.f, cax = 0.f, cay = 6.f, cMoveTimer = 0.f;
    bool cPassing = false, cPassed = false;
    float csx = 0.f, csy = 0.f, cex = 0.f, cey = 0.f, cpt = 0.f, cpdur = 1.f;

    int variant = FLY;
    int count = 2;
    float wing = 0.5f, erratic = 0.5f, flyby = 0.5f, texture = 0.5f;
    float beatMul = 1.f, depthMul = 1.f, resMul = 1.f, thresh = 0.97f;
    const float* cs = cosTable();
    float passTimer = 5.f;
    bool eventDue = false;

    // per variant
    struct Kind {
        float beat;       // wingbeat at the knob's centre, Hz
        float spread;     // individual spread of the beat, fraction
        float speed;      // a fly-by's speed, m/s
        float near;       // closest pass at fly-by 1, m
        float home0, home1; // resting places, m
        float radius;     // how far it wanders round its place, m
        float flight, rest; // mean seconds aloft and landed (0: never lands)
        float spring;     // how tightly it keeps its place
        float level;
    };
    const Kind& kind() const {
        static const Kind k[4] = {
            {600.f, 0.06f, 0.7f, 0.12f, 1.2f, 3.5f, 0.6f, 30.f, 3.f, 2.0f, 0.8f},
            {195.f, 0.10f, 2.5f, 0.25f, 1.5f, 5.0f, 1.6f, 8.f, 4.f, 3.0f, 1.f},
            {235.f, 0.05f, 3.5f, 0.3f, 2.0f, 6.0f, 1.0f, 10.f, 3.f, 3.0f, 1.f},
            {240.f, 0.08f, 1.4f, 0.6f, 4.0f, 9.0f, 1.4f, 0.f, 0.f, 2.5f, 1.f},
        };
        return k[variant];
    }
    int maxCount() const {
        static const int m[4] = {6, 6, 10, 24};
        return m[variant];
    }

    void place(Rng& rng, float& px, float& py, float r0, float r1) {
        float a = rng.uni() * kTwoPi, r = rng.range(r0, r1);
        px = r * std::sin(a);
        py = r * std::cos(a);
    }

    void reset(Context& ctx, int var) override {
        variant = var;
        Rng& rng = *ctx.rng;
        const Kind& k = kind();
        for (int i = 0; i < kMax; i++) {
            Insect& a = in[i];
            a = Insect();
            a.mover.reset();
            place(rng, a.ax, a.ay, k.home0, k.home1);
            a.x = a.ax; a.y = a.ay;
            a.z = variant == MOSQUITO ? rng.range(0.05f, 0.4f) : rng.range(0.2f, 1.2f);
            a.ox = rng.bi() * 1.5f; a.oy = rng.bi() * 1.5f;
            a.moveTimer = rng.expo(8.f);
            a.flying = k.flight <= 0.f || rng.chance(0.8f);
            a.flyTimer = a.flying ? rng.expo(k.flight > 0.f ? k.flight : 1.f) + 1.f : rng.expo(k.rest);
            a.amp = 0.f;
            a.f0 = k.beat * (1.f + k.spread * rng.bi());
            a.level = rng.range(0.6f, 1.f);
            // the wings start together, as the patch's two phasors do
            a.ph1 = rng.uni(); a.ph2 = variant == FLY ? a.ph1 : rng.uni(); a.det = 0.f;
            float sr = ctx.sr;
            if (variant == FLY) {
                a.la1.set(sr, 4.f); a.la2.set(sr, 4.f); a.lb1.set(sr, 5.f); a.lb2.set(sr, 5.f);
            } else {
                a.la1.set(sr, 0.2f); a.lb1.set(sr, 1.f);
            }
            // the patch cuts at 700 Hz and leaves a fly without its beat
            float cut = variant == FLY ? 120.f : 700.f;
            a.h1.set(sr, cut); a.h2.set(sr, cut);
            float bf = variant == MOSQUITO ? 8000.f : 6000.f;
            a.bp1.set(sr, bf, 12.f); a.bp2.set(sr, bf, 12.f);
            a.body.set(sr, 520.f * std::sqrt(a.f0 / k.beat), 1.3f);
        }
        place(rng, cax, cay, k.home0, k.home1);
        cx = cax; cy = cay; cvx = cvy = 0.f;
        cMoveTimer = rng.expo(10.f);
        cPassing = cPassed = false;
        passTimer = rng.range(1.f, 4.f);
        eventDue = false;
    }

    // a line from (px, py) that grazes a circle of radius dmin round the
    // listener and goes on as far again; false if it is already too near
    static bool passLine(Rng& rng, float px, float py, float dmin, float& sx, float& sy, float& ex, float& ey) {
        float r0 = std::sqrt(px * px + py * py);
        if (r0 < dmin * 1.6f + 0.3f) return false;
        float phi = std::atan2(px, py);
        float al = std::acos(dmin / r0) * (rng.chance(0.5f) ? 1.f : -1.f);
        float cxp = dmin * std::sin(phi + al), cyp = dmin * std::cos(phi + al);
        sx = px; sy = py;
        ex = 2.f * cxp - px; ey = 2.f * cyp - py;
        return true;
    }

    // a damped spring toward a target with random pushes: the hover
    static void fly(Rng& rng, float dt, float k, float push, float& x, float& y, float& vx, float& vy, float tx, float ty) {
        float c = 2.f * std::sqrt(k) * 0.7f;
        vx += (k * (tx - x) - c * vx) * dt + push * rng.bi() * std::sqrt(dt);
        vy += (k * (ty - y) - c * vy) * dt + push * rng.bi() * std::sqrt(dt);
        x += vx * dt;
        y += vy * dt;
    }

    void control(Context& ctx, const Controls& c) override {
        Rng& rng = *ctx.rng;
        const Kind& k = kind();
        float dt = kBlock / ctx.sr;
        int cap = ctx.cap(variant == SWARM ? kMax : 12);
        int mc = maxCount();
        if (variant == SWARM) count = 2 + (int)(c.amount * (std::min(cap, mc) - 2) + 0.5f);
        else count = 1 + (int)(c.amount * c.amount * (mc - 1) + 0.5f);
        count = std::min<int>(count, std::min<int>(cap, kMax));
        wing = c.p[0]; erratic = c.p[1]; flyby = c.p[2]; texture = c.p[3];
        // 1 at the centre of each knob: the patches' own numbers
        beatMul = wing < 0.5f ? lerpf(0.6f, 1.f, wing * 2.f) : lerpf(1.f, 1.65f, wing * 2.f - 1.f);
        depthMul = erratic < 0.5f ? expmap(erratic * 2.f, 0.2f, 1.f) : expmap(erratic * 2.f - 1.f, 1.f, 2.f);
        resMul = texture < 0.5f ? expmap(texture * 2.f, 0.4f, 1.f) : expmap(texture * 2.f - 1.f, 1.f, 2.5f);
        thresh = 1.f - 0.03f * (texture < 0.5f ? expmap(texture * 2.f, 0.5f, 1.f) : expmap(texture * 2.f - 1.f, 1.f, 2.f));
        float push = (0.5f + 6.f * erratic) * k.radius;
        float dmin = expmap(flyby, 1.8f, k.near);

        // fly-bys
        passTimer -= dt;
        if (passTimer <= 0.f) {
            float rate = 0.6f * flyby * flyby;
            passTimer = rate > 1e-3f ? rng.expo(1.f / rate) : 1.f;
            if (rate > 1e-3f) {
                if (variant == SWARM) {
                    if (!cPassing && passLine(rng, cx, cy, dmin * 3.f, csx, csy, cex, cey)) {
                        cPassing = true; cPassed = false; cpt = 0.f;
                        cpdur = std::sqrt((cex - csx) * (cex - csx) + (cey - csy) * (cey - csy)) / k.speed;
                    }
                } else {
                    int start = rng.below(count);
                    for (int j = 0; j < count; j++) {
                        Insect& a = in[(start + j) % count];
                        if (!a.flying || a.passing) continue;
                        if (!passLine(rng, a.x, a.y, dmin * rng.range(0.7f, 1.3f), a.sx, a.sy, a.ex, a.ey)) continue;
                        a.passing = true; a.passed = false; a.pt = 0.f;
                        float len = std::sqrt((a.ex - a.sx) * (a.ex - a.sx) + (a.ey - a.sy) * (a.ey - a.sy));
                        a.pdur = len / (k.speed * rng.range(0.8f, 1.2f));
                        a.jx = a.jy = 0.f;
                        break;
                    }
                }
            }
        }

        // the swarm's cloud
        if (variant == SWARM) {
            if (cPassing) {
                cpt += dt / cpdur;
                float u = std::min(1.f, cpt);
                float nx = lerpf(csx, cex, u), ny = lerpf(csy, cey, u);
                cvx = (nx - cx) / dt; cvy = (ny - cy) / dt;
                cx = nx; cy = ny;
                if (!cPassed && cpt >= 0.5f) { cPassed = true; eventDue = true; }
                if (cpt >= 1.f) { cPassing = false; cax = cx; cay = cy; cMoveTimer = rng.expo(10.f); }
            } else {
                cMoveTimer -= dt;
                if (cMoveTimer <= 0.f) { place(rng, cax, cay, k.home0, k.home1); cMoveTimer = rng.expo(12.f); }
                fly(rng, dt, 0.15f, 0.3f, cx, cy, cvx, cvy, cax, cay);
            }
        }

        for (int i = 0; i < kMax; i++) {
            Insect& a = in[i];
            bool present = i < count;
            // landing and taking off
            if (k.flight > 0.f && !a.passing) {
                a.flyTimer -= dt;
                if (a.flyTimer <= 0.f && a.flying && present) {
                    // a lone flier stays up rather than leave the room silent
                    int up = 0;
                    for (int j = 0; j < count; j++) up += in[j].flying ? 1 : 0;
                    if (up <= 1) a.flyTimer = rng.expo(k.flight * 0.5f) + 1.f;
                }
                if (a.flyTimer <= 0.f) {
                    a.flying = !a.flying;
                    a.flyTimer = a.flying ? rng.expo(k.flight) + 1.f : rng.expo(k.rest) + 0.5f;
                    if (a.flying) a.lift = 0.78f;
                }
            }
            bool sounding = present && a.flying;
            if (!sounding && a.amp < 1e-4f) {
                // silent: keep its place and nothing else
                a.amp = 0.f;
                a.vx = a.vy = 0.f;
                a.passing = false;
                continue;
            }
            // back from silence: what the lines held is stale
            if (!a.clean && a.amp == 0.f) a.mover.reset();
            a.clean = true;
            float ka = sounding ? 1.f - std::exp(-dt / 0.06f) : 1.f - std::exp(-dt / 0.15f);
            bool wasSilent = a.amp == 0.f;
            a.amp += ka * ((sounding ? 1.f : 0.f) - a.amp);
            a.lift += (1.f - a.lift) * (1.f - std::exp(-dt / 0.25f));
            if (!a.flying) a.lift += (0.75f - a.lift) * (1.f - std::exp(-dt / 0.1f));

            if (a.flying) {
                if (a.passing) {
                    a.pt += dt / a.pdur;
                    float u = std::min(1.f, a.pt);
                    // a little wander round the line, less near the middle so
                    // the closest point is the one asked for
                    float wob = 0.15f + 0.85f * std::fabs(2.f * u - 1.f);
                    float jk = 1.f - std::exp(-dt / 0.3f);
                    a.jx += jk * (rng.bi() * erratic * k.radius - a.jx);
                    a.jy += jk * (rng.bi() * erratic * k.radius - a.jy);
                    float nx = lerpf(a.sx, a.ex, u) + a.jx * wob;
                    float ny = lerpf(a.sy, a.ey, u) + a.jy * wob;
                    a.vx = (nx - a.x) / dt; a.vy = (ny - a.y) / dt;
                    a.x = nx; a.y = ny;
                    if (!a.passed && a.pt >= 0.5f) { a.passed = true; eventDue = true; }
                    if (a.pt >= 1.f) {
                        a.passing = false;
                        a.ax = a.x; a.ay = a.y;
                        a.moveTimer = rng.expo(8.f);
                    }
                } else {
                    float tx = a.ax, ty = a.ay;
                    if (variant == SWARM) { tx = cx + a.ox; ty = cy + a.oy; }
                    else {
                        a.moveTimer -= dt;
                        if (a.moveTimer <= 0.f) {
                            place(rng, a.ax, a.ay, k.home0, k.home1);
                            a.moveTimer = rng.expo(8.f);
                        }
                    }
                    fly(rng, dt, k.spring, push, a.x, a.y, a.vx, a.vy, tx, ty);
                    // darts: a fly changes its mind
                    if (rng.chance(dt * erratic * (variant == FLY ? 2.5f : 0.8f))) {
                        a.vx += rng.bi() * 2.f * k.radius;
                        a.vy += rng.bi() * 2.f * k.radius;
                    }
                }
            }
            a.mover.update(ctx, a.x, a.y, a.z, wasSilent, variant == FLY || variant == BEE);

        }
    }

    void process(Context& ctx, Bus& bus) override {
        float isr = 1.f / ctx.sr;
        Rng& rng = *ctx.rng;
        const Kind& k = kind();
        if (eventDue) { bus.event[0] = 1; eventDue = false; }
        const float* t = cs;
        float nscale = std::sqrt(ctx.sr / 48000.f);
        float airK = 1.f - std::exp(-kTwoPi * 2200.f * isr), hpK = 1.f - std::exp(-kTwoPi * 110.f * isr), flyK = 1.f - std::exp(-kTwoPi * 2200.f * isr);
        for (int i = 0; i < kMax; i++) {
            Insect& a = in[i];
            if (a.amp <= 0.f) continue;
            a.clean = false;
            // the beat rises a little with speed, falls when it lands
            float speed = std::sqrt(a.vx * a.vx + a.vy * a.vy);
            float effort = 1.f + 0.03f * std::min(2.f, speed / std::max(0.3f, k.speed));
            float base = a.f0 * beatMul * effort * a.lift;
            float lv = a.amp * a.level * k.level;
            for (int n = 0; n < kBlock; n++) {
                float out;
                if (variant == FLY) {
                    // buzzing-housefly.pd
                    float na = a.la2.step(a.la1.step(rng.bi() * nscale));
                    float nb = a.lb2.step(a.lb1.step(rng.bi() * nscale));
                    float f = base + 700.f * depthMul * na * a.lift;
                    float res = (5.f + 40.f * depthMul * nb) * resMul;
                    a.ph1 += std::max(0.f, f) * isr; a.ph1 -= (float)(int)a.ph1;
                    a.ph2 += std::max(0.f, f + 3.f * depthMul * nb) * isr; a.ph2 -= (float)(int)a.ph2;
                    out = (a.h1.step(flywing(t, a.ph1, res)) + a.h2.step(flywing(t, a.ph2, res))) * 0.1f;
                    a.air += flyK * (out - a.air);
                    out = a.air;
                } else {
                    // mosquito / bee from insectsall.pd
                    float nz = rng.bi() * nscale;
                    float slow = a.la1.step(nz), mid = a.lb1.step(nz);
                    float f = base + ((variant == MOSQUITO ? 3000.f : 5000.f) * slow + 2000.f * mid) * depthMul * a.lift;
                    a.det += 2000.f * depthMul * mid * isr; a.det -= std::floor(a.det);
                    float f2 = f + cosT(t, a.det);
                    a.ph1 += std::max(0.f, f) * isr; a.ph1 -= (float)(int)a.ph1;
                    a.ph2 += std::max(0.f, f2) * isr; a.ph2 -= (float)(int)a.ph2;
                    float p1 = a.ph1 > thresh ? 1.f : 0.f, p2 = a.ph2 > thresh ? 1.f : 0.f;
                    out = (a.bp1.step(p1) + a.bp2.step(p2)) * 0.02f;
                    if (variant != MOSQUITO) {
                        // the patch keeps only a band at 6 kHz, which makes
                        // a thin whistle of a bee: what a bee is heard by is
                        // the beat itself and the next few partials, with a
                        // softer buzz over them and the patch's band on top
                        float x = (p1 + p2) * 0.5f;
                        a.air += airK * (x - a.air);
                        float low = a.body.lp(x) + 0.32f * a.air;
                        a.hp += hpK * (low - a.hp);
                        out = low - a.hp + out * 0.1f;
                    }
                }
                out *= lv;
                if (variant == SWARM) a.mover.putStill(out, bus, n);
                else a.mover.put(out, bus, n);
            }
        }
    }
};

} // namespace locus
