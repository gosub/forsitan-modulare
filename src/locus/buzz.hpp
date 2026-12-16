// locus - Buzz, flying insects after Farnell chapter 50.
//
// The book's analysis of a fly's wing (Bennet-Clark and Ewing): a fast
// upstroke and a slower, pressure-making downstroke, heard as a sawtooth-like
// spectrum with the second harmonic the strongest. A steady wingbeat sounds
// nothing like a fly; what makes it one is the beat frequency wandering by up
// to 20% at a few hertz, both wings from one common source, the second wing
// a touch off the first so the two drift in and out of phase, and the insect
// moving about. So each insect here is:
//   wing     the stroke's spectrum built directly, ten harmonics summed by
//            the Chebyshev recurrence on one cosine (the book's fly table for
//            Fly, a thinner whine for Mosquito, a fuller hum for Bee), the
//            second wing a few harmonics a percent or so away; Texture tilts
//            the spectrum and roughens each stroke
//   warble   a smoothed random walk on the beat frequency, a few hertz
//   flight   a point that wanders round a resting place on a damped spring,
//            with darts (Erratic), and lands now and then (flies, bees) and
//            falls silent, taking off with the pitch rising into the beat
//   fly-by   now and then one leaves its place on a line that passes close
//            to the listener and settles on the far side: a moving source,
//            heard through a delay whose length follows the distance
//            (Doppler), a gain that rises steeply inside a metre and the Spot
//            following the azimuth; the event fires at the closest point
// Swarm is many bees round a cloud whose centre does the wandering and the
// passing, so the whole hum moves.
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
        static const float t[4] = {0.0588f, 0.0814f, 0.0676f, 0.062f};
        return t[variant];
    }
    enum { MOSQUITO, FLY, BEE, SWARM };

    static const int kMax = 24;
    static const int kHarm = 10;
    static const int kHarm2 = 5;     // the second wing's harmonics
    static const int kLine = 8192;   // the Doppler line, 170 ms at 48 kHz

    // sin(2 pi x), a parabola refined once: error about 0.001
    static float sinTurn(float x) {
        x -= (float)(int)x; // x >= 0 here
        float t = 2.f * x - 1.f;
        float y = 4.f * t * (1.f - std::fabs(t));
        y = 0.225f * (y * std::fabs(y) - y) + y;
        return -y;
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
        void update(Context& ctx, float x, float y, float z, bool jump) {
            float horiz = std::sqrt(x * x + y * y);
            float dist = std::max(0.12f, std::sqrt(horiz * horiz + z * z));
            float az = x / std::max(0.05f, horiz) * (horiz / (horiz + 0.15f));
            d0 = jump ? -1.f : d1;
            d1 = std::min(dist / 343.f * ctx.sr, (float)(kLine - 4));
            if (d0 < 0.f) d0 = d1;
            // inside a metre and a half the softened law of Space gives way
            // to something closer to the inverse law: the whine at the ear
            float near = std::min(6.f, 1.5f / std::min(1.5f, dist));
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
        float f0 = 220.f, level = 1.f, detune = 0.01f;
        float ph1 = 0.f, ph2 = 0.f;
        float warble = 0.f, warbleT = 0.f, warbleTimer = 0.f;
        float split = 0.f, splitT = 0.f, splitTimer = 1.f;
        float stroke = 1.f;
        Svf raspHp;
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
    float beatMul = 1.f, warbleDepth = 0.08f, rough = 0.1f, raspAmt = 0.3f;
    float passTimer = 5.f;
    float amps1[kHarm], amps2[kHarm2];
    bool eventDue = false;

    // per variant
    struct Kind {
        float beat;       // wingbeat at the knob's centre, Hz
        float spread;     // individual spread of the beat, fraction
        float warble;     // warble depth at Erratic 1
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
            {560.f, 0.06f, 0.10f, 0.7f, 0.12f, 1.2f, 3.5f, 0.6f, 30.f, 3.f, 2.0f, 0.8f},
            {210.f, 0.10f, 0.20f, 2.5f, 0.25f, 1.5f, 5.0f, 1.6f, 8.f, 4.f, 3.0f, 1.f},
            {235.f, 0.05f, 0.12f, 3.5f, 0.3f, 2.0f, 6.0f, 1.0f, 10.f, 3.f, 3.0f, 1.f},
            {240.f, 0.07f, 0.10f, 1.4f, 0.6f, 4.0f, 9.0f, 1.4f, 0.f, 0.f, 2.5f, 1.f},
        };
        return k[variant];
    }
    int maxCount() const {
        static const int m[4] = {6, 6, 10, 24};
        return m[variant];
    }

    void spectrum() {
        // the book's fly table (fig. 50.3), a thin whine, a full hum
        static const float base[3][kHarm] = {
            {1.f, 0.62f, 0.42f, 0.30f, 0.21f, 0.15f, 0.10f, 0.07f, 0.05f, 0.035f},
            {0.877f, 1.f, 0.503f, 0.2f, 0.216f, 0.066f, 0.044f, 0.039f, 0.029f, 0.013f},
            {1.f, 0.85f, 0.62f, 0.48f, 0.36f, 0.27f, 0.2f, 0.15f, 0.11f, 0.08f},
        };
        // signs keep the summed cosines from all peaking together
        static const float sign[kHarm] = {1.f, -1.f, -1.f, 1.f, 1.f, -1.f, 1.f, -1.f, -1.f, 1.f};
        const float* b = base[variant == MOSQUITO ? 0 : (variant == FLY ? 1 : 2)];
        float tilt = expmap(texture, 0.55f, 1.5f);
        float g = 1.f, e = 0.f;
        for (int k = 0; k < kHarm; k++) {
            amps1[k] = b[k] * g * sign[k];
            e += amps1[k] * amps1[k];
            g *= tilt;
        }
        float norm = 1.f / std::sqrt(e);
        for (int k = 0; k < kHarm; k++) amps1[k] *= norm;
        for (int k = 0; k < kHarm2; k++) amps2[k] = amps1[k] * 0.55f;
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
            a.detune = rng.range(0.006f, 0.02f) * (rng.chance(0.5f) ? 1.f : -1.f);
            a.ph1 = rng.uni(); a.ph2 = rng.uni();
            a.raspHp.reset();
            a.warbleTimer = rng.uni() * 0.1f;
            a.splitTimer = rng.expo(4.f);
        }
        place(rng, cax, cay, k.home0, k.home1);
        cx = cax; cy = cay; cvx = cvy = 0.f;
        cMoveTimer = rng.expo(10.f);
        cPassing = cPassed = false;
        passTimer = rng.range(1.f, 4.f);
        eventDue = false;
        spectrum();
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
        count = std::min(count, std::min(cap, kMax));
        float tex = c.p[3];
        bool texMoved = std::fabs(tex - texture) > 1e-4f;
        wing = c.p[0]; erratic = c.p[1]; flyby = c.p[2]; texture = tex;
        if (texMoved) spectrum();
        beatMul = expmap(wing, 0.6f, 1.65f);
        warbleDepth = k.warble * (0.1f + 0.9f * erratic);
        rough = 0.04f + 0.3f * texture;
        static const float rasp[4] = {0.25f, 0.6f, 0.5f, 0.4f};
        raspAmt = rasp[variant] * (0.15f + 1.7f * texture * texture);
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
            a.mover.update(ctx, a.x, a.y, a.z, wasSilent);

            // the warble: a smoothed random walk, a few hertz
            a.warbleTimer -= dt;
            if (a.warbleTimer <= 0.f) { a.warbleTimer = rng.expo(0.12f); a.warbleT = rng.bi(); }
            a.warble += (1.f - std::exp(-dt / 0.06f)) * (a.warbleT - a.warble);
            // a mosquito flips: one wing slows while the other speeds up
            a.splitTimer -= dt;
            if (a.splitTimer <= 0.f) {
                a.splitTimer = rng.expo(1.f / std::max(0.05f, erratic * (variant == MOSQUITO ? 1.2f : 0.4f)));
                a.splitT = erratic > 0.2f ? rng.bi() * 0.06f * erratic : 0.f;
            }
            a.splitT *= std::exp(-dt / 0.12f);
            a.split += (1.f - std::exp(-dt / 0.02f)) * (a.splitT - a.split);
        }
    }

    void process(Context& ctx, Bus& bus) override {
        float isr = 1.f / ctx.sr;
        Rng& rng = *ctx.rng;
        const Kind& k = kind();
        if (eventDue) { bus.event[0] = 1; eventDue = false; }
        // a swarm's bees are many and blurred: fewer harmonics each
        int nh1 = variant == SWARM ? 7 : kHarm, nh2 = variant == SWARM ? 3 : kHarm2;
        for (int i = 0; i < kMax; i++) {
            Insect& a = in[i];
            if (a.amp <= 0.f) continue;
            a.clean = false;
            // the beat rises a little with speed, falls when it lands
            float speed = std::sqrt(a.vx * a.vx + a.vy * a.vy);
            float effort = 1.f + 0.03f * std::min(2.f, speed / std::max(0.3f, k.speed));
            float f = a.f0 * beatMul * effort * a.lift * (1.f + warbleDepth * a.warble);
            float inc1 = f * isr;
            float inc2 = f * (1.f + a.detune + a.split) * isr;
            float lv = a.amp * a.level * k.level;
            float ra = raspAmt * lv;
            a.raspHp.set(ctx.sr, std::min(f * 5.f, 0.4f * ctx.sr), 0.6f);
            for (int n = 0; n < kBlock; n++) {
                a.ph1 += inc1;
                if (a.ph1 >= 1.f) { a.ph1 -= 1.f; a.stroke = 1.f + rough * rng.bi(); }
                a.ph2 += inc2;
                if (a.ph2 >= 1.f) a.ph2 -= 1.f;
                // Chebyshev: T_k(cos t) = cos(k t)
                float c = sinTurn(a.ph1 + 0.25f), c2 = 2.f * c;
                float t0 = 1.f, t1 = c, y = amps1[0] * c;
                for (int h = 1; h < nh1; h++) {
                    float t2 = c2 * t1 - t0;
                    y += amps1[h] * t2;
                    t0 = t1; t1 = t2;
                }
                float d = sinTurn(a.ph2 + 0.25f), d2 = 2.f * d;
                t0 = 1.f; t1 = d;
                float w = amps2[0] * d;
                for (int h = 1; h < nh2; h++) {
                    float t2 = d2 * t1 - t0;
                    w += amps2[h] * t2;
                    t0 = t1; t1 = t2;
                }
                // the rasp: a band-limited saw above the fifth harmonic, the
                // stroke's hard edge the ten harmonics leave out
                float saw = 2.f * a.ph1 - 1.f;
                if (a.ph1 < inc1) { float t = a.ph1 / inc1; saw -= t + t - t * t - 1.f; }
                else if (a.ph1 > 1.f - inc1) { float t = (a.ph1 - 1.f) / inc1; saw -= t * t + t + t + 1.f; }
                float r = a.raspHp.hp(saw);
                float out = (y * a.stroke + w) * lv + r * a.stroke * ra;
                if (variant == SWARM) a.mover.putStill(out, bus, n);
                else a.mover.put(out, bus, n);
            }
        }
    }
};

} // namespace locus
