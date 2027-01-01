// locus - Aircraft: Andy Farnell's jet engine and helicopter patches
// (Designing Sound, practicals 24 and 25) flown across the sky.
//
// The sound sources are Farnell's patches re-implemented, constants and
// control laws as the patches are saved:
//   Jet         JETENGINE/jetengine1.pd. "burn": noise through bp~ 8000 Q 0.5,
//               a vcf~ at 150 s^2 Hz (Q 1), hip~ 120, x 120 into a hard clip,
//               then a vcf~ at 12000 s Hz (Q 0.6). "turbine": five osc~ at
//               3097, 4495, 5588, 7471, 11000 Hz times s, weighted 0.25, 0.25,
//               1, 0.4, 0.4, clipped at 0.9. burn + turbine / 2, lop~ 11000,
//               x 0.1. s is the patch's speed slider (0.1..1) through lop~ 0.2.
//   Helicopter  HELICOPTER/heli1.pd with mainrotor.pd, mdel.pd, vrdel.pd: the
//               piston engine (a 14 x^2 (1 - x) "shark fin" through 1/(1 + 49
//               x^2), noise-modulated, into four delays in a circle with a
//               cosine-shaped scattering junction), the main rotor (a metro-
//               timed asymmetric pulse, flat-level noise through a vcf~ the
//               pulse sweeps, three movable comb delays whose lengths the
//               pulse stretches: the blade slap), the tail rotor (a fixed-
//               width pulse and the swept noise of a vcf~), the gearbox (three
//               osc~ at 1.45, 2.81, 9.41 times engine x ratio), all summed into
//               a delay the blade pulse moves by 0.2 ms. The patch's own
//               distance filter is left out: the mover below does distance.
//   Propeller   no patch in the book. Built from the helicopter's own parts,
//               as the practical builds a powered rotor: its piston engine
//               (the chapter says it is a car engine, fig. 48.8) running at a
//               flat four's firing rate, and its "propeller-fan" subpatch (that
//               is the main rotor's name in mainrotor.pd) timed at the blade
//               passing rate, with less slap and more edge noise.
// What is added, the scene: aircraft cross on straight lines (mover.hpp:
// Doppler, level, air absorption, the ground reflection whose comb sweeps
// up and down, the book's "phasing on approach"); the patches' own controls
// are steered by where the aircraft is seen from. The jet's turbine is
// weighted forward and its burn behind; the helicopter's pulse symmetry
// moves with the view as the book describes (one end slap, the other
// whoosh, "at its mid-point ... directly below ... if the engine level is
// also increased"), with the dip in rotor and peak in engine overhead the
// book reports from recordings. AIR sets how much the atmosphere takes and
// the slow waxing and waning of a far source.
#pragma once

#include "engine.hpp"
#include "gens.hpp"
#include "mover.hpp"

namespace locus {

struct Aircraft : Engine {
    const char* name() const override { return "Aircraft"; }
    const char* family() const override { return "City and machines"; }
    const char* amountLabel() const override { return "rate"; }
    const char* paramLabel(int i) const override {
        static const char* l[4] = {"altitude", "speed", "thrust", "air"};
        return l[i];
    }
    int variantCount() const override { return 3; }
    const char* variantName(int v) const override {
        static const char* n[3] = {"Jet", "Propeller", "Helicopter"};
        return n[v];
    }
    float trim() const override {
        static const float t[3] = {0.178f, 0.83f, 0.33f};
        return t[variant];
    }
    enum { JET, PROP, HELI };

    // ---- jetengine1.pd ----------------------------------------------------
    struct AcJet {
        MvLop speed;
        PdBp pre;
        MvVcf v1, v2;
        MvHip hip;
        MvLop out;
        float ph[5];
        void init(float sr, float s0) {
            speed.set(sr, 0.2f); speed.y = s0;
            pre.reset(); pre.set(sr, 8000.f, 0.5f);
            v1.init(sr, 1.f); v2.init(sr, 0.6f);
            hip.reset(); hip.set(sr, 120.f);
            out.reset(); out.set(sr, 11000.f);
            for (int i = 0; i < 5; i++) ph[i] = 0.f;
        }
        // s: the speed slider, 0.1..1; gb, gt: the scene's weights on burn
        // and turbine (1, 1 is the patch)
        float step(float white, float s, float sr, float pitch, float gb, float gt) {
            float v = speed.step(s);
            float x = v1.bp(pre.step(white), v * v * 150.f * pitch);
            x = clampf(hip.step(x) * 120.f, -1.f, 1.f);
            float burn = v2.bp(x, v * 12000.f * pitch);
            static const float f[5] = {3097.f, 4495.f, 5588.f, 7471.f, 11000.f};
            static const float g[5] = {0.25f, 0.25f, 1.f, 0.4f, 0.4f};
            float t = 0.f, k = v * pitch / sr;
            for (int i = 0; i < 5; i++) {
                ph[i] += f[i] * k;
                ph[i] -= mvFloor(ph[i]);
                t += g[i] * mvCos(ph[i]);
            }
            t = clampf(t, -0.9f, 0.9f);
            return out.step(burn * gb + 0.5f * t * gt) * 0.1f;
        }
    };

    // ---- heli1.pd "pd engine": piston + exhaust waveguide -----------------
    struct AcPiston {
        MvLop speed;
        float ph = 0.f;
        PdBp grit, back;
        MvHip in30, j12, o1, o2;
        MvLop j200;
        MvDelay<1024> e1a, e2a, e1b, e2b;
        float d = 65.f; // every vd~ here has no delay inlet: one block + 1
        void init(float sr, float f0) {
            speed.set(sr, 0.6f); speed.y = f0;
            ph = 0.f;
            grit.reset(); grit.set(sr, 500.f, 5.f);
            back.reset(); back.set(sr, 100.f, 2.f);
            in30.reset(); in30.set(sr, 30.f);
            j12.reset(); j12.set(sr, 12.f);
            j200.reset(); j200.set(sr, 200.f);
            o1.reset(); o1.set(sr, 200.f); o2.reset(); o2.set(sr, 200.f);
            e1a.clear(); e2a.clear(); e1b.clear(); e2b.clear();
            d = 65.f * sr / 48000.f;
        }
        // f: the phasor in Hz (the patch: 1 + 90 x engine-speed)
        float step(float white, float f, float sr, float pitch) {
            ph += speed.step(f) * pitch / sr;
            ph -= mvFloor(ph);
            float p2 = ph * ph;
            float sh = 7.f * (14.f * p2 - 14.f * p2 * ph);
            float y = 1.f / (1.f + sh * sh);
            float n = clampf(grit.step(white) * 12.f, -0.5f, 0.5f) * 0.15f;
            float x = in30.step(y + y * n - 0.5f);
            // reads first: every line is at least a block long
            float a1 = e1a.vd(d), a2 = e2a.vd(d), b1 = e1b.vd(d), b2 = e2b.vd(d);
            // the scattering junction: x + sin(pi x / 4), both halves, x 0.17
            float js = 0.17f * (a1 + std::sin(0.7853982f * a1)) + 0.17f * (b1 + std::sin(0.7853982f * b1));
            float J = j12.step(j200.step(js));
            e1a.push(x + 0.6f * b2);
            e2a.push(a1 + J);
            e1b.push(back.step(a2));
            e2b.push(b1 + J);
            return o2.step(o1.step(b2));
        }
    };

    // ---- mainrotor.pd "pd propeller-fan" ----------------------------------
    struct AcRotor {
        // the abstraction's six sliders, 0..1 as saved
        float period = 0.3016f, basef = 0.0159f, devf = 0.4921f, reson = 0.1905f;
        float shift = 0.1587f, symmetry = 0.3968f;
        float tick = 0.f;      // samples to the next metro bang
        float r = 0.f, rInc = 0.f; // the vline~ ramp
        bool ramp = false;
        MvVcf vcf;
        MvLop l34, l30, l35;
        MvDelay<32768> m34, m30, m35;
        float blade = 0.f;
        void init(float sr) {
            tick = 0.f; r = 0.f; ramp = false; blade = 0.f;
            vcf.init(sr, reson * 30.f);
            l34.reset(); l30.reset(); l35.reset();
            l34.set(sr, 400.f); l30.set(sr, 400.f); l35.set(sr, 400.f);
            m34.clear(); m30.clear(); m35.clear();
        }
        // periodMs: the metro period (the patch: 200 x period + 10 ms)
        float step(float white, float sr, float periodMs) {
            if (--tick <= 0.f) {
                float T = std::max(2.f, periodMs);
                tick += T * 0.001f * sr;
                r = 0.f; ramp = true;
                rInc = 1.f / (T / 3.f * 0.001f * sr); // "1 $1 0, 0 0 $1", $1 = T / 3
            }
            float rv = 0.f;
            if (ramp) {
                r += rInc;
                if (r >= 1.f) { r = 0.f; ramp = false; } else rv = r;
            }
            // asymmetrical-curve: min of the two slopes meeting at s,
            // amplitude-compensated, through the first quarter of a cosine
            float s = 0.2f + 0.6f * symmetry;
            float tri = std::min(rv * (1.f - s), s * (1.f - rv)) * (27.f * (s - 0.5f) * (s - 0.5f) + 3.f);
            blade = mvCos(0.25f * tri - 0.25f);
            // flatnoise: vcf~ with level made up for its frequency and Q
            float fq = blade * devf * 600.f + basef * 400.f;
            float q = reson * 30.f;
            vcf.setQ(q);
            float fix = std::log(std::sqrt(std::max(1e-3f, 5.f - fq * fq * 1.1e-7f)));
            float nz = vcf.bp(white, fq) * fix * (0.1f + std::sqrt(q) * 0.6f);
            // three movable combs (mdel): x + g vd(lop400(x), 25 ms + mod)
            float mod = blade * shift * 300.f;
            float x7 = blade * nz;
            l34.step(x7); m34.push(l34.y);
            float y34 = x7 + 0.7f * m34.vd((25.f + 0.9f * mod) * 0.001f * sr);
            float x4 = y34 * blade;
            l30.step(x4); m30.push(l30.y);
            float y30 = x4 + 0.7f * m30.vd((25.f + 1.1f * mod) * 0.001f * sr);
            l35.step(y30); m35.push(l35.y);
            float y35 = y30 + 0.5f * m35.vd((25.f + 1.2f * mod) * 0.001f * sr);
            return y30 + y34 + y35;
        }
    };

    // ---- heli1.pd "pd tail rotor" ----------------------------------------
    struct AcTail {
        float ph = 0.f;
        MvVcf vcf;
        void init(float sr) { ph = 0.f; vcf.init(sr, 6.f); }
        float step(float white, float f, float sr) {
            ph += f / sr;
            ph -= mvFloor(ph);
            float c = mvCos(ph);
            float p = 1.f / (1.f + 2.25f * c * c);
            return 0.1f * p + 0.3f * p * vcf.bp(white, 500.f * c + 100.f);
        }
    };

    struct Craft {
        bool on = false;
        Mover mv;
        float dir = 1.f, h = 1000.f, end = 3000.f, v = 100.f, age = 0.f, thrust = 0.5f, ref = 1.f;
        float hK = 1.f, vK = 1.f, thK = 0.f; // this one's own altitude, speed and thrust against the knobs
        Drift scint;
        AcJet jet;
        AcPiston piston;
        AcRotor rotor;
        AcTail tail;
        MvLop tailLop, bodyLop;
        OnePole washA, washB;    // the helicopter's air
        float wash = 0.f;
        MvDelay<8192> body; // vrdel: lop~ 3000, 25 ms + 0.2 x blade
        float gearPh[3];
        float engHz = 63.86f, rpmK = 1.f, rotorK = 1.f;
        int blades = 2;
        float weight() const { return mv.weight(); }
    };
    enum { kMax = 4 };
    Craft crafts[kMax];

    int variant = 0;
    float rate = 0.5f, altitude = 0.5f, speed = 0.5f, thrust = 0.5f, air = 0.5f;
    float timer = 0.f;
    bool started = false;

    // the default altitude of each kind, where the level is set
    float h0() const { static const float h[3] = {1285.f, 387.f, 212.f}; return h[variant]; }
    float height() const {
        if (variant == JET) return expmap(altitude, 150.f, 11000.f);
        if (variant == PROP) return expmap(altitude, 60.f, 2500.f);
        return expmap(altitude, 30.f, 1500.f);
    }
    float cruise() const {
        if (variant == JET) return expmap(speed, 70.f, 260.f);
        if (variant == PROP) return expmap(speed, 35.f, 90.f);
        return expmap(speed, 8.f, 80.f);
    }
    float perMinute() const { return expmap(rate, 0.08f, 3.f); }

    void reset(Context&, int var) override {
        variant = var;
        for (int i = 0; i < kMax; i++) {
            crafts[i].on = false;
            crafts[i].mv.reset();
        }
        started = false;
    }

    // The first block after a reset, once control() has read the knobs: one
    // already coming, some seconds from overhead.
    void start(Context& ctx) {
        Rng& rng = *ctx.rng;
        started = true;
        timer = rng.expo(60.f / perMinute()) + 10.f;
        float dir = rng.chance(0.5f) ? 1.f : -1.f;
        spawn(ctx, dir, std::max(cruise() * 9.f, 150.f));
    }

    void control(Context&, const Controls& c) override {
        rate = c.amount;
        altitude = c.p[0];
        speed = c.p[1];
        thrust = c.p[2];
        air = c.p[3];
    }

    // the jet's speed slider for a thrust
    static float jetSpeed(float th) { return lerpf(0.25f, 1.f, th); }

    void spawn(Context& ctx, float dir, float startDist) {
        Craft* p = nullptr;
        int cap = ctx.cap(kMax);
        for (int i = 0; i < cap; i++) if (!crafts[i].on) { p = &crafts[i]; break; }
        if (!p) return;
        Rng& rng = *ctx.rng;
        float sr = ctx.sr;
        Craft& a = *p;
        a.on = true;
        a.age = 0.f;
        a.dir = dir;
        a.hK = rng.range(0.8f, 1.2f);
        a.vK = rng.range(0.85f, 1.15f);
        a.thK = rng.range(-0.08f, 0.08f);
        a.h = height() * a.hK;
        a.v = cruise() * a.vK;
        a.thrust = clampf(thrust + a.thK, 0.f, 1.f);
        float y = rng.range(0.f, 0.7f) * a.h + 20.f;
        float z = a.h - Mover::ears();
        static const float endK[3] = {3.5f, 5.f, 6.f};
        a.end = clampf(endK[variant] * a.h, 1000.f, 30000.f);
        if (startDist <= 0.f) startDist = a.end; // a new arrival, from the far end
        a.end = std::max(a.end, startDist * 1.2f);
        // level set at the default altitude; higher ones fall off softly
        a.ref = std::pow(h0(), 0.4f) * std::pow(a.h, 0.6f);
        a.mv.begin(std::sqrt(y * y + z * z));
        a.mv.x = -dir * startDist; a.mv.y = y; a.mv.z = z;
        a.mv.vx = dir * a.v; a.mv.vy = 0.f; a.mv.vz = 0.f;
        a.scint.set(sr / kBlock, 0.7f);
        a.scint.reset(0.5f);
        a.rpmK = rng.range(0.95f, 1.05f);
        a.rotorK = rng.range(0.92f, 1.08f);

        if (variant == JET) {
            a.jet.init(sr, jetSpeed(a.thrust));
        } else {
            a.bodyLop.reset(); a.bodyLop.set(sr, 3000.f);
            a.body.clear();
            a.rotor.init(sr);
            if (variant == PROP) {
                a.blades = rng.chance(0.6f) ? 2 : 3;
                a.engHz = lerpf(2000.f, 2700.f, a.thrust) * a.rpmK / 30.f; // a flat four: two firings a turn
                a.piston.init(sr, a.engHz);
                // a propeller: a steady blade, its noise higher and wider
                a.rotor.basef = 0.1f; a.rotor.devf = 0.5f; a.rotor.reson = 0.12f;
                a.rotor.shift = 0.03f; a.rotor.symmetry = 0.5f;
            } else {
                // heli1.pd as saved: engine-speed 0.698, tail 0.587 x 2, ratio 14;
                // mainrotor.pd as saved
                a.rotor.period = 0.3016f; a.rotor.basef = 0.0159f; a.rotor.devf = 0.4921f;
                a.rotor.reson = 0.1905f; a.rotor.shift = 0.1587f; a.rotor.symmetry = 0.3968f;
                a.engHz = (1.f + 90.f * 0.6984f) * a.rpmK;
                a.piston.init(sr, a.engHz);
                a.washA.reset(); a.washB.reset(); a.wash = 0.f; a.washA.setFreq(sr, 500.f); a.washB.setFreq(sr, 1900.f);
                a.tail.init(sr);
                a.tailLop.set(sr, 0.6f); a.tailLop.y = 2.f * 0.5873f;
                for (int i = 0; i < 3; i++) a.gearPh[i] = 0.f;
            }
        }
    }

    void process(Context& ctx, Bus& bus) override {
        float sr = ctx.sr;
        Rng& rng = *ctx.rng;
        float dtB = kBlock / sr;

        if (!started) start(ctx);
        timer -= dtB;
        if (timer <= 0.f) {
            spawn(ctx, rng.chance(0.5f) ? 1.f : -1.f, 0.f);
            timer = rng.expo(60.f / perMinute());
        }

        float airLen = expmap(1.f - air, 400.f, 4000.f);
        int cap = ctx.cap(kMax);
        for (int ci = 0; ci < kMax; ci++) {
            Craft& a = crafts[ci];
            if (!a.on) continue;
            if (ci >= cap) { a.on = false; continue; }
            a.age += dtB;
            // the knobs steer the ones in the air too: a climb or a descent,
            // more or less speed and power, over a few seconds
            float k = 1.f - std::exp(-dtB / 2.f);
            a.h *= std::pow(height() * a.hK / a.h, k);
            a.v += k * (cruise() * a.vK - a.v);
            a.thrust += k * (clampf(thrust + a.thK, 0.f, 1.f) - a.thrust);
            a.ref = std::pow(h0(), 0.4f) * std::pow(a.h, 0.6f);
            a.mv.z = a.h - Mover::ears();
            a.mv.vx = a.dir * a.v;
            a.mv.x += a.mv.vx * dtB;
            if (a.mv.x * a.dir > a.end) { a.on = false; continue; }

            float edge = clampf((a.end - std::fabs(a.mv.x)) / (0.2f * a.end), 0.f, 1.f);
            float sc = a.scint.tick(sr / kBlock, rng, 2.f);
            float depth = 0.7f * air * a.mv.dist / (a.mv.dist + 800.f);
            float g = edge * std::min(1.f, a.age / 0.5f) * (1.f + depth * (sc - 0.5f) * 2.f);
            a.mv.update(ctx, a.ref, airLen, g, 0.7f);
            if (a.mv.crossed) bus.event[a.mv.crossAt] = 1;
            float pitch = a.mv.pitch;
            float cf = a.mv.cosFront;
            float th = a.thrust;

            if (variant == JET) {
                // the turbine thrown forward, the burn peaking behind
                // (about 140 degrees off the nose)
                float theta = std::acos(clampf(cf, -1.f, 1.f));
                float rd = (theta - 2.44f) / 0.6f;
                float gb = 0.45f + 0.75f * std::exp(-rd * rd);
                float fwd = std::max(0.f, cf);
                float gt = 0.3f + 1.2f * fwd * fwd;
                float s = jetSpeed(th);
                for (int n = 0; n < kBlock; n++)
                    a.mv.put(a.jet.step(rng.bi(), s, sr, pitch, gb, gt) * 10.f, bus, n);
            } else if (variant == PROP) {
                a.engHz = lerpf(2000.f, 2700.f, th) * a.rpmK / 30.f;
                float periodMs = 1000.f / (a.engHz * 0.5f * a.blades) / pitch;
                float sideways = 1.f - cf * cf;
                float gE = 0.6f * (0.6f + 0.6f * th);
                float gR = (0.5f + 0.7f * sideways) * (0.6f + 0.8f * th);
                for (int n = 0; n < kBlock; n++) {
                    float w1 = rng.bi(), w2 = rng.bi();
                    float eng = a.piston.step(w1, a.engHz, sr, pitch);
                    float rot = a.rotor.step(w2, sr, periodMs);
                    float x = a.bodyLop.step(eng * gE + rot * gR);
                    a.body.push(x);
                    float y = a.body.vd((25.f + 0.2f * a.rotor.blade) * 0.001f * sr);
                    a.mv.put(y * 4.f, bus, n);
                }
            } else {
                // the view steers the patch's own controls
                float el = clampf(a.mv.elev, -1.f, 1.f);
                float below = clampf((el - 0.5f) / 0.5f, 0.f, 1.f); // high overhead
                float b2 = below * below;
                float sym = clampf(0.4f + 0.3f * cf, 0.05f, 0.95f);
                a.rotor.symmetry = lerpf(sym, 0.5f, b2);
                a.rotor.shift = lerpf(0.08f, 0.3f, th);
                float engMix = 0.15f * (1.f + 2.f * b2) * (0.8f + 0.4f * th);
                float rotMix = (1.f - 0.5f * b2) * (0.7f + 0.6f * th);
                float tailMix = 0.4444f * (1.f + 0.6f * std::max(0.f, -cf));
                float washG = 0.85f * (0.6f + 0.8f * th), washK = 1.f - std::exp(-1.f / (0.004f * sr));
                float gearMix = 0.1587f * 0.05f * (1.f + 2.f * b2);
                float periodMs = (200.f * a.rotor.period + 10.f) * a.rotorK / pitch;
                float eHz = a.engHz;
                float gInc[3];
                static const float gr[3] = {1.45f, 2.81f, 9.41f}, ga[3] = {0.2f, 0.33f, 0.14f};
                for (int i = 0; i < 3; i++) gInc[i] = eHz * 14.f * gr[i] * pitch / sr;
                for (int n = 0; n < kBlock; n++) {
                    float w1 = rng.bi(), w2 = rng.bi(), w3 = rng.bi();
                    float eng = a.piston.step(w1, eHz, sr, pitch);
                    float rot = a.rotor.step(w2, sr, periodMs);
                    float tl = a.tail.step(w3, eHz * a.tailLop.step(2.f * 0.5873f) * pitch, sr);
                    float gear = 0.f;
                    for (int i = 0; i < 3; i++) {
                        a.gearPh[i] += gInc[i];
                        a.gearPh[i] -= mvFloor(a.gearPh[i]);
                        gear += ga[i] * mvCos(a.gearPh[i]);
                    }
                    // the blades do not chop silence: the air they throw down
                    // and the turbine roar all the time, and each blade
                    // heaves that roar up
                    float bl = std::max(0.f, a.rotor.blade);
                    a.wash += washK * (bl * bl - a.wash);
                    float aw = a.washB.lp(w3);
                    float air_ = (a.washA.lp(aw) * 1.5f + aw * 0.5f) * (0.22f + 1.2f * a.wash) * washG;
                    float x = a.bodyLop.step(eng * engMix + rot * rotMix + tl * tailMix + gear * gearMix + air_);
                    a.body.push(x);
                    float y = a.body.vd((25.f + 0.2f * a.rotor.blade) * 0.001f * sr);
                    a.mv.put(y * 4.f, bus, n);
                }
            }
        }
    }
};

} // namespace locus
