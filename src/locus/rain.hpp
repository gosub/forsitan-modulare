// locus - Rain, a port of Andy Farnell's rain patches from Designing Sound
// (MIT Press 2010, chapter 38, "Rain"; the book's Pure Data code archive,
// RAIN/). The signal flow of each patch is re-implemented here; the patches
// themselves are not copied.
//
// Every surface is one of the book's drop generators exciting what it hits:
//   Asphalt     rain1: three cpraingen Poisson click generators (a parabolic
//               pulse, cpulse, whose width sets its pitch and whose level is
//               the square root of its width), summed, x0.2, hip~ 900. The
//               book suggests 10 or 15 of them; INTENSITY sets how many.
//   Leaves      rain-on-leaf: the raindrops generator (Gaussian noise
//               through bp~ 50 Hz and lop~ 500 Hz driving an oscillator
//               around 40-120 Hz at 10x its square, thresholded at 0.35),
//               x0.5, two hip~ 500. One generator per bough, each placed.
//   Glass       rainwindow: raindrops 70 0.2, hip~ 9000, x10, into the
//               glasswindow dispersive lamina (two recirculating delays,
//               four bp~ whose outputs are ring modulated by the plate-mode
//               oscillators and thrown back). Two panes, left and right.
//   Metal roof  the same lamina with a steel sheet's settings, as the book
//               suggests for "thin steel or plastic laminas" and its rain on a
//               tin roof exercise: bigger, brighter, ringing longer.
//   Tent        the lamina as a slack plastic sheet, low and damped, struck
//               by the elongated pulse the book describes for a surface that
//               yields (the raindrops oscillator at half speed).
//   Puddles     rainonwater: raindrops 20 0.1 into threshold~, each crossing
//               a drop into water: one ramp e, the pitch F e^n read 3 ms late
//               so it rises as the level (1 - e)^4 falls, one random number
//               setting the duration, the exponent, F and the level.
// Over any surface, the book's general ambient rain:
//   WASH        the "comfort noise": pink noise, with a low band for the
//               rumble of drops on bigger things
//   PATTER      the drops abstraction (rain-rain-go-away): the fourth power
//               of thresholded noise through bp~ 7.7 Hz, hip~ 2000, the
//               filler between single drops and noise; INTENSITY lowers its
//               threshold
//   WIND        the book's control structure: the ambient wind drives the
//               density of the drops (as windywindow's wind drives the drop
//               filter's centre), here a slow gust on the drop rates.
// The Pd objects are reproduced as Pd computes them (lop~, hip~ with its
// normalisation, bp~ with its own cosine and gain, noise~); Water and Surf
// use them from here.
#pragma once

#include "engine.hpp"
#include "gens.hpp"

namespace locus {

struct Rain : Engine {
    // ---- Pd's objects ----------------------------------------------------

    // lop~: y += k (x - y), k = 2 pi f / sr clipped to 0..1
    struct PdLop {
        float y = 0.f, k = 0.f;
        void set(float sr, float hz) { k = clampf(hz * kTwoPi / sr, 0.f, 1.f); }
        float step(float x) { y += k * (x - y); return y; }
        void reset() { y = 0.f; }
    };
    // hip~ (Pd 0.44 on): a one-pole/one-zero highpass, coef = 1 - 2 pi f / sr,
    // scaled so that the gain at Nyquist is one. Above sr / 2 pi the coefficient
    // clips to zero and it is half the first difference (hip~ 9000 at 48 kHz).
    struct PdHip {
        float last = 0.f, coef = 0.f, norm = 1.f;
        void set(float sr, float hz) {
            coef = clampf(1.f - hz * kTwoPi / sr, 0.f, 1.f);
            norm = 0.5f * (1.f + coef);
        }
        float step(float x) {
            if (coef >= 1.f) return x;
            float n = x + coef * last;
            float y = norm * (n - last);
            last = n;
            return y;
        }
        void reset() { last = 0.f; }
    };
    // bp~: pole radius 1 - w/q, Pd's truncated-series cosine (zero above a
    // quarter of the sample rate) and Pd's gain.
    struct PdBp {
        float c1 = 0.f, c2 = 0.f, g = 0.f, y1 = 0.f, y2 = 0.f;
        static float qcos(float f) {
            if (f < -0.5f * kPi || f > 0.5f * kPi) return 0.f;
            float g = f * f;
            return ((g * g * g * (-1.f / 720.f) + g * g * (1.f / 24.f)) - g * 0.5f) + 1.f;
        }
        void set(float sr, float hz, float q) {
            if (hz < 0.001f) hz = 10.f;
            float w = hz * kTwoPi / sr;
            float o = q < 0.001f ? 1.f : std::min(1.f, w / q);
            float r = 1.f - o;
            c1 = 2.f * qcos(w) * r;
            c2 = -r * r;
            g = 2.f * o * (o + r * w);
        }
        float step(float x) {
            float y = g * x + c1 * y1 + c2 * y2;
            y2 = y1; y1 = y;
            return y;
        }
        void reset() { y1 = y2 = 0.f; }
    };
    // gaussianoise 0.4: a Box-Muller transform of two noise~ sources, the first
    // folded to |u| * 0.4 + 0.6: sqrt(-2 ln u1) cos(2 pi u2).
    // The two functions are read from tables (linear interpolation): the
    // raindrops generators call it every sample and it was most of their cost.
    struct GaussTab {
        float rad[258], cs[1026];
        GaussTab() {
            for (int i = 0; i < 258; i++) {
                float x = std::min(1.f, i / 256.f);
                rad[i] = std::sqrt(-2.f * std::log(x * 0.4f + 0.6f));
            }
            for (int i = 0; i < 1026; i++) cs[i] = std::cos(kTwoPi * i / 1024.f);
        }
    };
    static float gauss(Rng& rng) {
        static const GaussTab t;
        float x = std::fabs(rng.bi()) * 256.f;
        int i = (int)x;
        float r = t.rad[i] + (t.rad[i + 1] - t.rad[i]) * (x - i);
        float y = rng.uni() * 1024.f; // cos is even: [0, 1) cycles as [-1, 1)
        int j = (int)y;
        return r * (t.cs[j] + (t.cs[j + 1] - t.cs[j]) * (y - j));
    }

    // raindrops f th: Gaussian noise -> bp~ f 0.4 -> lop~ 500 = n; a phasor
    // at 80 n + 40 Hz read as a sine, times 10 n^2; what passes the threshold
    // th, shifted back to zero, x0.5. `rate` scales the oscillator: below one
    // the pulses lengthen (a yielding surface, bigger drops).
    struct Raindrops {
        PdBp bp;
        PdLop lop;
        float ph = 0.f, th = 0.2f, rate = 1.f, f = 50.f, f0 = 50.f;
        void init(float sr, float hz, float thresh) {
            f = f0 = hz; th = thresh;
            bp.set(sr, hz, 0.4f); bp.reset();
            lop.set(sr, 500.f); lop.reset();
            ph = 0.f;
        }
        void retune(float sr, float hz) { if (hz != f) { f = hz; bp.set(sr, hz, 0.4f); } }
        float step(float isr, Rng& rng) {
            float n = lop.step(bp.step(gauss(rng)));
            ph += (80.f * n + 40.f) * rate * isr;
            ph -= std::floor(ph);
            float y = std::sin(kTwoPi * ph) * n * n * 10.f;
            return (std::max(y, th) - th) * 0.5f;
        }
    };

    // cpulse: vline~ 1 -> 0 over w ms, x = v - 0.5, (1 - 4 x^2) sqrt(w + 0.1)
    struct CPulse {
        float v = 0.f, dec = 0.f, amp = 0.f;
        void fire(float sr, float wms) {
            v = 1.f;
            dec = 1000.f / std::max(1.f, wms * sr);
            amp = std::sqrt(wms + 0.1f);
        }
        bool live() const { return v > 0.f; }
        float step() {
            if (v <= 0.f) return 0.f;
            float x = v - 0.5f;
            float y = (1.f - 4.f * x * x) * amp;
            v -= dec;
            return y;
        }
    };

    // cpraingen rate spread base: the next drop after
    // exp(2.718 + (random(clip(rate, 30, 90)) + 7) / 15) + 40 ms, its pulse
    // random(spread) / 100 + base ms wide
    struct CpRainGen {
        float timer = 0.f;
        int rate = 50, spread = 12;
        float base = 0.2f;
        float next(Rng& rng) const {
            int n = std::min(std::max(rate, 30), 90);
            return std::exp(2.718f + (rng.below(n) + 7.f) / 15.f) + 40.f;
        }
        float width(Rng& rng, float scale) const { return (rng.below(spread) / 100.f + base) * scale; }
    };

    // drops f q t a: noise~ -> bp~ f q -> clip~ 0 1 -> what passes t, shifted
    // to zero -> ^4 -> x a
    struct Drops {
        PdBp bp;
        float th = 0.16f, a = 3.f;
        void init(float sr, float f, float q) { bp.set(sr, f, q); bp.reset(); }
        float step(Rng& rng) {
            float x = clampf(bp.step(rng.bi()), 0.f, 1.f);
            x = std::max(x, th) - th;
            x *= x;
            return x * x * a;
        }
    };

    // glasswindow: two delays, a and b. Each tap, times the feedback gain, is
    // the output and feeds two bp~; each bp~ is ring modulated by its own
    // oscillator and thrown into one line or the other:
    //   a -> bp1 x osc5 -> b    a -> bp2 x osc6 -> a
    //   b -> bp3 x osc7 -> b    b -> bp4 x osc8 -> a
    // The throws reach the lines through catch~, one Pd block (64 samples)
    // later, which lengthens the loop.
    struct Lamina {
        Ring<2048> a, b;
        Ring<128> ca, cb;
        PdBp bp[4];
        float ph[4] = {0.f, 0.f, 0.f, 0.f}, inc[4] = {0.f, 0.f, 0.f, 0.f};
        int da = 178, db = 202;
        float fb = 0.61f;
        // bp Hz x4, osc Hz x4, delay a ms, delay b ms, feedback, Q
        void init(float sr, const float* p) {
            a.clear(); b.clear(); ca.clear(); cb.clear();
            for (int i = 0; i < 4; i++) {
                bp[i].set(sr, p[i], p[11]);
                bp[i].reset();
                inc[i] = p[4 + i] / sr;
                ph[i] = 0.f;
            }
            da = std::min(2000, std::max(1, (int)(0.5f + p[8] * 0.001f * sr)));
            db = std::min(2000, std::max(1, (int)(0.5f + p[9] * 0.001f * sr)));
            fb = p[10];
        }
        float step(float x) {
            float ta = a.tap(da - 1) * fb, tb = b.tap(db - 1) * fb;
            float o[4];
            for (int i = 0; i < 4; i++) {
                ph[i] += inc[i];
                ph[i] -= (float)(int)ph[i];
                o[i] = std::cos(kTwoPi * ph[i]);
            }
            float toB = bp[0].step(ta) * o[0] + bp[2].step(tb) * o[2];
            float toA = bp[1].step(ta) * o[1] + bp[3].step(tb) * o[3];
            float inA = ca.tap(63), inB = cb.tap(63);
            ca.push(toA); cb.push(toB);
            a.push(x + inA);
            b.push(x + inB);
            return ta + tb;
        }
    };

    // rainonwater's drop: vline~ 0 -> 1 over r/7 ms is e; the pitch is
    // (400 + r/5) e'^(2 + r/100), e' being e 3 ms late, through osc~ (a
    // cosine, its phase running on); the level lop~ 12 of (1 - e)^4, times
    // r/1000, then lop~ 1000 and x0.1.
    struct WaterDrop {
        bool on = false;
        float e = 1.f, inc = 0.f, F = 500.f, n = 4.f, amp = 0.f, ph = 0.f;
        Ring<512> lag;
        int lagN = 144;
        PdLop soft, top;
        float weight() const { return amp * (1.f - e) + soft.y; }
        void init(float sr) {
            on = false;
            e = 1.f; inc = 0.f; F = 500.f; n = 4.f; amp = 0.f;
            lag.clear();
            for (int i = 0; i < 512; i++) lag.push(1.f);
            lagN = std::min(500, (int)(0.003f * sr + 0.5f));
            soft.set(sr, 12.f); soft.reset();
            top.set(sr, 1000.f); top.reset();
            ph = 0.f;
        }
        void fire(float sr, float r, float pitch) {
            on = true;
            e = 0.f;
            float ms = r / 7.f;
            inc = ms > 0.f ? 1000.f / (ms * sr) : 1.f;
            F = (400.f + r / 5.f) * pitch;
            n = 2.f + r / 100.f;
            amp = r / 1000.f;
        }
        float step(float isr) {
            lag.push(e);
            float el = lag.tap(lagN);
            float f = el > 0.f ? F * std::pow(el, n) : 0.f;
            ph += f * isr;
            ph -= std::floor(ph);
            float u = 1.f - e;
            u *= u;
            float a = soft.step(u * u);
            float y = top.step(std::cos(kTwoPi * ph) * a * amp) * 0.1f;
            e = std::min(1.f, e + inc);
            if (e >= 1.f && a < 1e-5f && std::fabs(top.y) < 1e-6f) on = false;
            return y;
        }
    };

    // ---- the engine ------------------------------------------------------

    const char* name() const override { return "Rain"; }
    const char* family() const override { return "Fluids"; }
    const char* amountLabel() const override { return "intensity"; }
    const char* paramLabel(int i) const override {
        static const char* l[4] = {"drop", "wash", "patter", "wind"};
        return l[i];
    }
    int variantCount() const override { return 6; }
    const char* variantName(int v) const override {
        static const char* n[6] = {"Leaves", "Metal roof", "Asphalt", "Glass", "Puddles", "Tent"};
        return n[v];
    }
    float trim() const override {
        // the sparse surfaces are held back by their peaks (under 8 V)
        static const float t[6] = {32.f, 9.f, 15.f, 10.f, 22.f, 8.f};
        return t[variant];
    }
    enum { LEAVES, METAL, ASPHALT, GLASS, PUDDLES, TENT };
    enum { kGens = 16, kClicks = 24, kBoughs = 8, kPanes = 2 };

    // a cpulse on asphalt, placed, through its own hip~ 900 (the patch's
    // hip~ after the sum, moved before the placing)
    struct Click {
        bool on = false;
        CPulse p;
        PdHip hip;
        int tail = 0;
        Spot spot;
        float weight() const { return p.amp * (p.live() ? 1.f : 0.1f); }
    };
    // a raindrops generator in a fixed place (a bough, a puddle, a part of a
    // pane), with what it drives
    struct Source {
        Raindrops gen;
        PdHip h1, h2;
        Spot spot;
        float az = 0.f, dist = 1.f;
        // puddles: threshold~ 0.01, 1 ms dead time
        bool armed = true;
        int dead = 0;
        float lastY = 0.f;
        // puddles: the patch's one drop voice, retriggered as it is there
        WaterDrop drop;
    };

    CpRainGen gens[kGens];
    Pool<Click, kClicks> clicks;
    Source src[kBoughs];
    Lamina pane[kPanes];
    PdHip paneHip[kPanes];
    Bed paneBed;
    // the ambient layers
    Drops patL, patR;
    PdHip patHipL, patHipR;
    Pink pinkL, pinkR;
    PdBp rumble;
    Bed ambient;
    Drift gust;

    int variant = ASPHALT;
    float isr = 1.f / 48000.f;
    float intensity = 0.5f, drop = 0.5f, wash = 0.5f, patter = 0.5f, wind = 0.5f;
    float windF = 1.f, dropScale = 1.f, washG = 0.f, patG = 0.f, ambK = 1.f;
    int nGens = 3, nSrc = 2;
    float genFrac = 1.f, srcFrac = 1.f;

    // 2^((0.5 - t) * span): 1 at the middle of a knob
    static float oct(float t, float span) { return std::exp2((0.5f - t) * span); }

    void reset(Context& ctx, int var) override {
        variant = var;
        float sr = ctx.sr;
        isr = 1.f / sr;
        Rng& rng = *ctx.rng;
        // rain1's three generators, repeated
        static const int rates[3] = {50, 60, 70};
        static const float bases[3] = {0.15f, 0.2f, 0.4f};
        for (int i = 0; i < kGens; i++) {
            gens[i].rate = rates[i % 3];
            gens[i].spread = 12;
            gens[i].base = bases[i % 3];
            gens[i].timer = gens[i].next(rng) * 0.001f;
        }
        clicks.clear();
        for (int i = 0; i < kClicks; i++) { clicks.v[i].hip.set(sr, 900.f); clicks.v[i].hip.reset(); clicks.v[i].spot.reset(); }
        // the raindrops generators: the patch's arguments per surface
        float f = 50.f, th = 0.35f, rate = 1.f;
        switch (var) {
        case LEAVES: f = 50.f; th = 0.35f; break;
        case GLASS: f = 70.f; th = 0.2f; break;
        case METAL: f = 70.f; th = 0.2f; break;
        case TENT: f = 50.f; th = 0.2f; rate = 0.5f; break;
        case PUDDLES: f = 20.f; th = 0.1f; break;
        default: break;
        }
        for (int i = 0; i < kBoughs; i++) {
            Source& s = src[i];
            s.gen.init(sr, f * rng.range(0.9f, 1.1f), th);
            s.gen.rate = rate;
            s.h1.set(sr, 500.f); s.h2.set(sr, 500.f);
            s.h1.reset(); s.h2.reset();
            s.spot.reset();
            // spread the places across the field, not in creation order
            s.az = clampf(((i * 5) % kBoughs + 0.5f) / kBoughs * 2.f - 1.f + rng.range(-0.1f, 0.1f), -0.95f, 0.95f);
            s.dist = rng.range(0.6f, 1.5f);
            s.armed = true; s.dead = 0; s.lastY = 0.f;
            s.drop.init(sr);
        }
        // the laminas: rainwindow's arguments, and two of our own sheets
        static const float glass[12] = {2007, 1994, 1986, 1969, 254, 669, 443, 551, 3.7f, 4.2f, 0.61f, 2.3f};
        static const float metal[12] = {3130, 3071, 2988, 2903, 377, 1091, 731, 911, 5.3f, 6.1f, 0.85f, 4.f};
        static const float tent[12] = {452, 437, 421, 409, 61, 157, 103, 131, 9.3f, 11.1f, 0.45f, 1.5f};
        const float* lp = var == METAL ? metal : (var == TENT ? tent : glass);
        for (int k = 0; k < kPanes; k++) {
            float q[12];
            // the second pane a little larger than the first
            float s = k ? 0.94f : 1.f;
            for (int i = 0; i < 8; i++) q[i] = lp[i] * s;
            q[8] = lp[8] / s; q[9] = lp[9] / s; q[10] = lp[10]; q[11] = lp[11];
            pane[k].init(sr, q);
            paneHip[k].set(sr, var == TENT ? 200.f : 9000.f);
            paneHip[k].reset();
        }
        paneBed.reset();
        patL.init(sr, 7.7f, 0.013f); patR.init(sr, 7.7f, 0.013f);
        patHipL.set(sr, 2000.f); patHipR.set(sr, 2000.f);
        patHipL.reset(); patHipR.reset();
        pinkL = Pink(); pinkR = Pink();
        rumble.set(sr, 300.f, 0.6f); rumble.reset();
        ambient.reset();
        gust.set(sr / kBlock, 2.5f);
        gust.reset(0.3f);
    }

    void control(Context& ctx, const Controls& c) override {
        intensity = c.amount;
        drop = c.p[0];
        wash = c.p[1];
        patter = c.p[2];
        wind = c.p[3];
        float sr = ctx.sr;
        Space& sp = *ctx.space;
        float g = gust.tick(sr / kBlock, *ctx.rng, 3.f);
        // the wind leans on the density of the drops
        windF = 1.f + 2.5f * wind * wind * g;
        // bigger drops: wider pulses, a slower raindrops oscillator
        dropScale = oct(drop, 2.f);
        // INTENSITY: how many generators, one to eight (rain1 has three, about
        // the middle; the book suggests 10 or 15 for heavy rain, beyond the
        // voice budget)
        // counted in fractions, so the rain thickens smoothly: the last one
        // comes in by its fraction (a generator at that share of its rate,
        // a source at that share of its level)
        // (the top is the count at Normal quality; Eco caps it lower)
        float fg = std::min(expmap(intensity, 1.f, (float)(kGens / 2)), (float)ctx.cap(kGens));
        nGens = (int)std::ceil(fg - 1e-4f);
        genFrac = fg - (float)(nGens - 1);
        // a lamina's sources alternate between its two panes: never fewer
        // than one and a half, so both ring
        float lo = (variant == GLASS || variant == METAL || variant == TENT) ? 1.5f : 1.f;
        float fs = std::min(expmap(intensity, lo, (float)(kBoughs / 2)), std::max(lo, (float)ctx.cap(kBoughs)));
        nSrc = (int)std::ceil(fs - 1e-4f);
        srcFrac = fs - (float)(nSrc - 1);
        for (int i = 0; i < kBoughs; i++) {
            Source& s = src[i];
            s.gen.retune(sr, s.gen.f0 * windF);
            s.spot.update(sp, s.az, s.dist);
        }
        // the general ambience grows with the intensity
        float amb = expmap(intensity, 0.05f, 1.f);
        washG = wash * wash * wash * amb * 0.9f;
        // the patter grows with the intensity too, as it is at the middle
        patG = patter * patter * 2.f * std::sqrt(amb * 4.472f);
        float t = lerpf(0.16f, 0.06f, intensity);
        patL.th = patR.th = t;
        // the puddles carry much of their level in the drops' low thump
        ambK = (variant == PUDDLES ? 0.3f : 0.8f) / trim();
        paneBed.update(sp, 0.5f, 1.f);
        ambient.update(sp, 1.6f, 1.f);
    }

    void fireClick(Context& ctx, Bus& bus, int n, float wms) {
        Rng& rng = *ctx.rng;
        Click* c = clicks.grab(ctx.cap(kClicks));
        c->on = true;
        c->p.fire(ctx.sr, wms);
        c->hip.reset();
        c->tail = 64;
        c->spot.reset();
        c->spot.update(*ctx.space, rng.range(-0.95f, 0.95f), rng.range(0.7f, 1.4f), true);
        if (wms > 0.3f) bus.event[n] = 1;
    }


    void process(Context& ctx, Bus& bus) override {
        float sr = ctx.sr;
        Rng& rng = *ctx.rng;
        float ms = 1000.f * isr;
        for (int n = 0; n < kBlock; n++) {
            if (variant == ASPHALT) {
                for (int i = 0; i < nGens; i++) {
                    CpRainGen& g = gens[i];
                    g.timer -= ms * windF * (i == nGens - 1 ? genFrac : 1.f);
                    if (g.timer <= 0.f) {
                        g.timer += g.next(rng);
                        fireClick(ctx, bus, n, g.width(rng, dropScale));
                    }
                }
                for (int i = 0; i < kClicks; i++) {
                    Click& c = clicks.v[i];
                    if (!c.on) continue;
                    float y = c.hip.step(c.p.step() * 0.2f);
                    if (!c.p.live() && --c.tail <= 0) c.on = false;
                    c.spot.put(y, bus, n);
                }
            } else if (variant == LEAVES) {
                for (int i = 0; i < nSrc; i++) {
                    Source& s = src[i];
                    s.gen.rate = dropScale;
                    float y = s.gen.step(isr, rng);
                    if (y > 0.02f && s.lastY <= 0.02f) bus.event[n] = 1;
                    s.lastY = y;
                    float k = i == nSrc - 1 ? srcFrac : 1.f;
                    s.spot.put(s.h2.step(s.h1.step(y * 0.5f)) * k, bus, n);
                }
            } else if (variant == PUDDLES) {
                for (int i = 0; i < nSrc; i++) {
                    Source& s = src[i];
                    float y = s.gen.step(isr, rng);
                    if (s.armed) {
                        if (y >= 0.01f) {
                            s.armed = false;
                            s.dead = (int)(0.001f * sr);
                            float r = (float)rng.below(1000);
                            s.drop.fire(sr, r, dropScale);
                            if (r > 600.f) bus.event[n] = 1;
                        }
                    } else if (s.dead > 0) {
                        s.dead--;
                    } else if (y < 0.01f) {
                        s.armed = true;
                    }
                    s.spot.put(s.drop.step(isr) * (i == nSrc - 1 ? srcFrac : 1.f), bus, n);
                }
            } else {
                // a lamina: the sources alternate between the two panes
                float x[kPanes] = {0.f, 0.f};
                for (int i = 0; i < nSrc; i++) {
                    Source& s = src[i];
                    s.gen.rate = (variant == TENT ? 0.5f : 1.f) * dropScale;
                    float y = s.gen.step(isr, rng);
                    if (y > 0.08f && s.lastY <= 0.08f) bus.event[n] = 1;
                    s.lastY = y;
                    x[i & 1] += y * (i == nSrc - 1 ? srcFrac : 1.f);
                }
                // rainwindow's x10 after hip~ 9000; the tent's hip~ 200 lets
                // the whole elongated pulse through, so no gain
                float gIn = variant == TENT ? 1.f : 10.f;
                float l = pane[0].step(paneHip[0].step(x[0]) * gIn);
                float r = pane[1].step(paneHip[1].step(x[1]) * gIn);
                paneBed.put(l, r, bus, n);
            }

            // the general ambience
            float al = 0.f, ar = 0.f;
            if (patG > 0.f) {
                al += patHipL.step(patL.step(rng)) * patG;
                ar += patHipR.step(patR.step(rng)) * patG;
            }
            if (washG > 0.f) {
                float w = rng.bi();
                float rb = rumble.step(w) * 0.5f;
                al += (pinkL.step(rng.bi()) + rb) * washG;
                ar += (pinkR.step(rng.bi()) + rb) * washG;
            }
            // the ambience is set against the trimmed surface, the same for all
            ambient.put(al * ambK, ar * ambK, bus, n);
        }
    }
};

} // namespace locus
