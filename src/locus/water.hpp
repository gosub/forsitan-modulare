// locus - Water, a port of Andy Farnell's water patches from Designing Sound
// (MIT Press 2010): chapters 35 (Bubbles), 36 (Running Water) and 37
// (Pouring), from the book's Pure Data code archive (RUNNINGWATER/,
// POUREDLIQUIDS/, BUBBLES/). The signal flow is re-implemented here; the
// patches themselves are not copied.
//
// Stream: the waterflow patch (fig. 36.6), several of them as the book
//   suggests ("instantiate three or four"). A metro picks a bilinear
//   exponential random frequency, depth + 1600 x bilexp, which line~ reaches
//   in 2.689 ms; osc~ plays it at the square of the clipped, lop~ 10 rise of
//   that line, so only the upward sweeps sound, x0.3. FLOW is the metro
//   period (and how many run), TURBUL the 1600, DEPTH the centre frequency
//   (up is deeper), SOFT the slew ("a low value makes a much harder sound
//   that is more like drips"), WIDTH how far apart they are placed.
// Pour: pour1 (fig. 37.3), the 9 s gesture, glass after glass. Two waterflows
//   whose depth falls 900 -> 600 Hz as the level rises and whose metro runs
//   at 4 ms until the glass is full, then eases to 28 ms in 800 ms; the
//   bubble factory with the bubble size rising over the pour, x0.05; all
//   through openpipe, four bp~ Q 30 at f, 3f, 5f, 7f, f = 100 + 2000 x level;
//   times an amplitude line (up in 300 ms, down in 1.2 s) through lop~ 0.5.
//   FLOW sets the length of the pour (9 s at the middle). Our addition: the
//   pause between glasses and a new place for each.
// Boiling: the polyphonic bubble factory (fig. 35.12), wrapped "in a control
//   structure so that bursts of bubbles emerge", the chapter's exercise 2.
//   Every 20 ms a bubble with some chance, size + a random quarter; it lasts
//   90 ms x size, rises 2 kHz over its base 100 + 300 (1 - size), at the
//   eighth power of the falling ramp through lop~ 12, times size + 0.1. FLOW
//   sets the chance and how many factories run, TURBUL the bursts, DEPTH the
//   size, SOFT the size spread.
#pragma once

#include "engine.hpp"
#include "rain.hpp"

namespace locus {

struct Water : Engine {
    typedef Rain::PdLop PdLop;
    typedef Rain::PdBp PdBp;

    // bilexp: random 8192, the sign from its top bit, the magnitude
    // exp(9 m) / 23000 for m the rest over 4096
    static float bilexp(Rng& rng) {
        int r = rng.below(8192);
        float v = std::exp(9.f * (float)(r % 4096) / 4096.f) / 23000.f;
        return r > 4096 ? v : -v;
    }

    // waterflow rate depth
    struct Flow {
        float timer = 0.f, f = 800.f, target = 800.f, step = 0.f, ph = 0.f;
        int left = 0;
        PdLop env;
        // set per block: metro period ms, depth Hz, the 1600, slew ms
        float period = 6.f, depth = 800.f, spread = 1600.f, slew = 2.689f;
        float lastA = 0.f;
        void init(float sr, Rng& rng) {
            env.set(sr, 10.f); env.reset();
            f = target = depth;
            left = 0; step = 0.f;
            ph = rng.uni();
            // the metro's phase, from a fixed period so that it does not
            // depend on the controls before a reset
            period = 6.f;
            timer = rng.uni() * period;
            lastA = 0.f;
        }
        float tick(float sr, float ms, Rng& rng) {
            timer -= ms;
            if (timer <= 0.f) {
                timer += period;
                target = depth + spread * bilexp(rng);
                left = std::max(1, (int)(slew * 0.001f * sr));
                step = (target - f) / left;
            }
            float prev = f;
            if (left > 0) { f += step; left--; }
            // fexpr~ $x1 - $x1[-1], per sample at the 48 kHz of the reference
            float rise = clampf((f - prev) * sr / 48000.f, 0.f, 1.f);
            float a = env.step(rise) * 0.9f;
            a *= a;
            lastA = a;
            ph += f / sr;
            ph -= std::floor(ph);
            return std::cos(kTwoPi * ph) * a * 0.3f;
        }
    };

    // env4pow: a ramp that jumps to 1 and falls to 0 in `ms`; 1 - e^4 is the
    // pitch curve, e^4 (pour) or e^8 (the factory) the level
    struct Ramp {
        float e = 0.f, dec = 0.f;
        void fire(float sr, float ms) { e = 1.f; dec = ms > 0.f ? 1000.f / (ms * sr) : 1.f; }
        void step() { e = std::max(0.f, e - dec); }
    };

    // pour1's bubble: x the pitch number, y the velocity; 80 / (x + 0.4) ms,
    // 2000 (1 - e^4) + 800 base (1 + 2x) Hz, lop~ 120 of e^4 (y/3 + 0.6),
    // times 1.1 - x
    struct PourBubble {
        Ramp r;
        PdLop lop;
        float ph = 0.f, off = 0.f, vel = 0.6f, gain = 0.f;
        void init(float sr) { r.e = 0.f; r.dec = 0.f; lop.set(sr, 120.f); lop.reset(); ph = 0.f; gain = 0.f; off = 0.f; vel = 0.6f; }
        void fire(float sr, float x, float y, float base) {
            vel = y / 3.f + 0.6f;
            gain = 1.1f - x;
            off = base * 800.f * (1.f + 2.f * x);
            r.fire(sr, 80.f / (x + 0.4f));
        }
        float step(float isr) {
            float e2 = r.e * r.e, e4 = e2 * e2;
            ph += (2000.f * (1.f - e4) + off) * isr;
            ph -= std::floor(ph);
            float a = lop.step(e4 * vel) * gain;
            r.step();
            return std::cos(kTwoPi * ph) * a;
        }
    };

    // the bubble factory's bubble: s the size; 90 s ms, 2000 (1 - e^4) +
    // 100 + 300 (1 - s) Hz, lop~ 12 of e^8, times s + 0.1
    struct Bubble {
        bool on = false;
        Ramp r;
        PdLop lop;
        Spot spot;
        float ph = 0.f, base = 400.f, gain = 0.f;
        float weight() const { return lop.y * gain + r.e; }
        float step(float isr) {
            float e2 = r.e * r.e, e4 = e2 * e2;
            ph += (2000.f * (1.f - e4) + base) * isr;
            ph -= std::floor(ph);
            float a = lop.step(e4 * e4) * gain;
            r.step();
            if (r.e <= 0.f && a < 1e-5f) on = false;
            return std::cos(kTwoPi * ph) * a;
        }
    };

    const char* name() const override { return "Water"; }
    const char* family() const override { return "Fluids"; }
    const char* amountLabel() const override { return "flow"; }
    const char* paramLabel(int i) const override {
        static const char* l[4] = {"turbul", "depth", "soft", "width"};
        return l[i];
    }
    int variantCount() const override { return 3; }
    const char* variantName(int v) const override {
        static const char* n[3] = {"Stream", "Pour", "Boiling"};
        return n[v];
    }
    float trim() const override {
        static const float t[3] = {20.f, 33.f, 45.f};
        return t[variant];
    }
    enum { STREAM, POUR, BOILING };
    enum { kFlows = 16, kBubbles = 32, kFactories = 8 };

    struct Stream {
        Flow fl;
        Spot spot;
        float az = 0.f, dist = 1.f, rateMul = 1.f, depthMul = 1.f;
    };
    Stream st[kFlows];
    // pour
    Flow pf[2];
    PourBubble pb[4];
    int pbNext = 0;
    PdBp pipe[4];
    PdLop ampLop;
    Spot pourSpot;
    float pourT = 0.f, gesture = 9.f, gap = 0.f, rateLine = 0.f, ampLine = 0.f;
    float level = 0.f, bsize = 0.f, rateFrom = 0.f, rateTo = 0.f, rateT = 1.f;
    float metroT = 0.f, pipeHz = 100.f;
    int stage = 0; // 0 pouring, 1 after (amplitude falling), 2 gap
    // boiling
    Pool<Bubble, kBubbles> bubbles;
    float factT[kFactories];
    float burst = 1.f, burstT = 0.f;

    int variant = STREAM;
    float isr = 1.f / 48000.f;
    float flow = 0.5f, turb = 0.5f, depth = 0.5f, soft = 0.5f, width = 0.5f;
    int nFlows = 4, nFact = 2;
    float chance = 0.29f, size = 0.2f, sizeSpread = 0.25f;

    static float oct(float t, float span) { return std::exp2((t - 0.5f) * span); }

    void reset(Context& ctx, int var) override {
        variant = var;
        float sr = ctx.sr;
        isr = 1.f / sr;
        Rng& rng = *ctx.rng;
        // the reference: four waterflows at 6/9/5/11 ms and 800/650/1000/700 Hz
        static const float rm[4] = {6.f / 7.75f, 9.f / 7.75f, 5.f / 7.75f, 11.f / 7.75f};
        static const float dm[4] = {800.f / 787.5f, 650.f / 787.5f, 1000.f / 787.5f, 700.f / 787.5f};
        for (int i = 0; i < kFlows; i++) {
            Stream& s = st[i];
            s.rateMul = i < 4 ? rm[i] : rng.range(0.6f, 1.45f);
            s.depthMul = i < 4 ? dm[i] : rng.range(0.8f, 1.3f);
            s.az = clampf(((i * 5) % 8 + 0.5f) / 8.f * 2.f - 1.f + rng.range(-0.08f, 0.08f), -1.f, 1.f);
            s.dist = rng.range(0.7f, 1.4f);
            s.fl.depth = 800.f * s.depthMul;
            s.fl.init(sr, rng);
            s.spot.reset();
        }
        for (int k = 0; k < 2; k++) { pf[k].depth = 900.f; pf[k].init(sr, rng); }
        for (int k = 0; k < 4; k++) pb[k].init(sr);
        pbNext = 0;
        for (int k = 0; k < 4; k++) pipe[k].reset();
        ampLop.set(sr, 0.5f); ampLop.reset();
        pourSpot.reset();
        stage = 2; gap = 0.3f; pourT = 0.f;
        rateLine = 0.f; rateFrom = rateTo = 0.f; rateT = 1.f; ampLine = 0.f; level = 0.f; bsize = 0.f;
        metroT = 0.f;
        bubbles.clear();
        for (int i = 0; i < kBubbles; i++) { Bubble& b = bubbles.v[i]; b.lop.set(sr, 12.f); b.lop.reset(); b.spot.reset(); b.ph = 0.f; b.r.e = 0.f; }
        for (int i = 0; i < kFactories; i++) factT[i] = rng.uni() * 20.f;
        burst = 1.f; burstT = 0.f;
    }

    void control(Context& ctx, const Controls& c) override {
        flow = c.amount;
        turb = c.p[0];
        depth = c.p[1];
        soft = c.p[2];
        width = c.p[3];
        Space& sp = *ctx.space;
        float spread = 1600.f * oct(turb, 2.f);
        float slew = 2.689f * oct(soft, 3.f);
        float dScale = oct(1.f - depth, 2.f); // up is deeper
        if (variant == STREAM) {
            nFlows = std::min(ctx.cap(kFlows), std::max(1, (int)std::lround(expmap(flow, 1.5f, 11.f))));
            float period = expmap(1.f - flow, 3.f, 20.f);
            for (int i = 0; i < kFlows; i++) {
                Stream& s = st[i];
                s.fl.period = period * s.rateMul;
                s.fl.depth = 787.5f * s.depthMul * dScale;
                s.fl.spread = spread;
                s.fl.slew = slew;
                s.spot.update(sp, s.az * width, s.dist);
            }
        } else if (variant == POUR) {
            gesture = 9.f * oct(1.f - flow, 1.6f);
            for (int k = 0; k < 2; k++) { pf[k].spread = spread; pf[k].slew = slew; }
            dScaleP = dScale;
        } else {
            nFact = std::min(ctx.cap(kFactories), std::max(1, (int)std::lround(expmap(flow, 1.f, 6.f))));
            chance = clampf(0.29f * oct(flow, 2.f), 0.01f, 0.95f);
            size = 0.8f * depth * depth;
            sizeSpread = 0.25f * oct(soft, 2.f);
        }
    }
    float dScaleP = 1.f;

    void process(Context& ctx, Bus& bus) override {
        if (variant == STREAM) processStream(ctx, bus);
        else if (variant == POUR) processPour(ctx, bus);
        else processBoil(ctx, bus);
    }

    void processStream(Context& ctx, Bus& bus) {
        float sr = ctx.sr, ms = 1000.f * isr;
        Rng& rng = *ctx.rng;
        for (int n = 0; n < kBlock; n++) {
            for (int i = 0; i < nFlows; i++) {
                Stream& s = st[i];
                float prev = s.fl.lastA;
                float y = s.fl.tick(sr, ms, rng);
                if (s.fl.lastA > 0.1f && prev <= 0.1f) bus.event[n] = 1;
                s.spot.put(y, bus, n);
            }
        }
    }

    void processPour(Context& ctx, Bus& bus) {
        float sr = ctx.sr, ms = 1000.f * isr;
        Rng& rng = *ctx.rng;
        float dt = kBlock * isr;
        // the control lines, once per block
        pourT += dt;
        if (stage == 2 && pourT >= gap) {
            // fill-em-up
            stage = 0; pourT = 0.f;
            rateFrom = rateLine; rateTo = 0.f; rateT = 0.f;
            bus.event[0] = 1;
            pourSpot.reset();
            pourSpot.update(*ctx.space, rng.bi() * 0.6f * width, rng.range(0.6f, 1.f), true);
        }
        if (stage == 0) {
            level = std::min(1.f, pourT / gesture);
            bsize = level;
            ampLine = std::min(1.f, pourT / 0.3f);
            if (pourT >= gesture) {
                stage = 1; pourT = 0.f;
                rateFrom = rateLine; rateTo = 1.f; rateT = 0.f;
            }
        } else if (stage == 1) {
            ampLine = std::max(0.f, 1.f - pourT / 1.2f);
            if (pourT >= 1.2f + 2.f) { stage = 2; pourT = 0.f; gap = rng.range(1.f, 4.f); }
        }
        rateT = std::min(1.f, rateT + dt / 0.8f);
        rateLine = lerpf(rateFrom, rateTo, rateT);
        float period = rateLine * 24.f + 4.f;
        float pd = (600.f + 300.f * (1.f - level)) * dScaleP;
        for (int k = 0; k < 2; k++) { pf[k].period = period; pf[k].depth = pd; }
        // the cavity: line's 20 ms steps are finer than a block here
        pipeHz = level * 2000.f + 100.f;
        static const float h[4] = {1.f, 3.f, 5.f, 7.f};
        for (int k = 0; k < 4; k++) pipe[k].set(sr, pipeHz * h[k], 30.f);

        for (int n = 0; n < kBlock; n++) {
            // the bubble factory: every 20 ms, 30 in 100, round robin over four
            metroT -= ms;
            if (metroT <= 0.f) {
                metroT += 20.f;
                bool go = rng.below(100) > 70;
                float x = rng.below(1000) / 1000.f;
                int yi = rng.below(1000);
                if (go && yi != 0) {
                    pb[pbNext].fire(sr, x, yi / 1000.f, bsize);
                    pbNext = (pbNext + 1) & 3;
                }
            }
            float bub = 0.f;
            for (int k = 0; k < 4; k++) bub += pb[k].step(isr);
            float x = pf[0].tick(sr, ms, rng) + pf[1].tick(sr, ms, rng) + bub * 0.05f;
            float y = 0.f;
            for (int k = 0; k < 4; k++) y += pipe[k].step(x);
            pourSpot.put(y * ampLop.step(ampLine), bus, n);
        }
    }

    void processBoil(Context& ctx, Bus& bus) {
        float sr = ctx.sr, ms = 1000.f * isr;
        Rng& rng = *ctx.rng;
        float dt = kBlock * isr;
        // the bursts: on for a while, off for a while; TURBUL 0 is steady
        burstT -= dt;
        if (burstT <= 0.f) {
            bool on = burst < 0.5f || !rng.chance(turb);
            burst = on ? rng.range(0.6f, 1.6f) : 0.05f;
            burstT = on ? rng.range(0.3f, 2.5f) : rng.range(0.2f, 1.5f) * (0.3f + turb);
        }
        float p = clampf(chance * (turb > 0.f ? burst : 1.f), 0.f, 1.f);
        for (int n = 0; n < kBlock; n++) {
            for (int f = 0; f < nFact; f++) {
                factT[f] -= ms;
                if (factT[f] > 0.f) continue;
                factT[f] += 20.f;
                if (!rng.chance(p)) continue;
                float s = size + rng.below(1000) / 1000.f * sizeSpread;
                Bubble* b = bubbles.grab(ctx.cap(kBubbles));
                b->on = true;
                b->r.fire(sr, 90.f * s);
                b->base = 100.f + 300.f * (1.f - s);
                b->gain = s + 0.1f;
                b->spot.reset();
                b->spot.update(*ctx.space, rng.bi() * width, rng.range(0.6f, 1.4f), true);
                if (s > size + 0.8f * sizeSpread) bus.event[n] = 1;
            }
            for (int i = 0; i < kBubbles; i++) {
                Bubble& b = bubbles.v[i];
                if (!b.on) continue;
                b.spot.put(b.step(isr) * 0.1f, bus, n);
            }
        }
    }
};

} // namespace locus
