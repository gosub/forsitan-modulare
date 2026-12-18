// locus - Surf: waves on a shore, built from what a breaking wave is made
// of. A first version shaped noise with envelopes over Farnell's rain and
// water patches and did not sound like the sea; this one is built on the
// bubbles a wave traps (van den Doel's bubble, liquid.hpp) and the stones it
// drags, and calibrated against field recordings of waves on a shore, a
// pebble beach and rocks (Wikimedia Commons, used for measurement only).
//
// Most of the sound of surf is bubbles: a breaking wave traps air in clouds
// of them, each ringing at the Minnaert frequency of its radius. Deane and
// Stokes (Nature 418, 2002) measured their sizes under breaking waves: the
// count falls as r^-3/2 below about 1 mm and as r^-10/3 above, so small
// bubbles are many and big ones few. Too many ring at once to voice each, so
// a wave's crash is the loudest of them voiced over a noise band that
// stands for the rest of the cloud, grained by the bubbles' arrivals, with
// the low weight of the water under it.
//
// A shore is one event repeated with variation: a wave, laid out in time.
//   approach  a low swell rising as the face steepens, the lip's hiss
//   crash     builds as the break runs along the beach (over a second and
//             more for a spilling wave, a third of that for a plunging
//             one), holds while the front peels, then settles. The
//             cloud: voiced bubbles on the Deane-Stokes sizes over the
//             grained band; the front runs along the beach as it breaks (a
//             peeling wave), and a plunging break adds the thump of the air
//             pocket it traps
//   foam      the fizz: tiny bubbles bursting at the surface, ticks of noise
//             and the high rings of the smallest, thinning out
//   backwash  the water drawn back, well under the crash and inside the
//             wash, roughened as the sheet breaks into rivulets, over the
//             low slosh of the water's weight; by beach:
//             Sand     a sheet draining, a falling band of hiss, and the
//                      crackle of air leaving the sand
//             Pebbles  the drag: stones knocking stones, a click and a short
//                      ring each, hundreds a second, the rattle of shingle
//             Rocks    water draining from the gaps, streams of bubbles, and
//                      drips; the water thrown up falls back first
// Between the waves the sea never goes quiet. Recordings of surf, measured
// wave by wave (aligned on each crash and averaged), sink only 6 to 11 dB
// between crashes and keep the crash's colour while they do, centred near
// 2 kHz, and every band of them is grainy, the highs most of all: they are
// made of events, spray and bursting bubbles, not of hiss. So a wash runs
// under everything: a band with the crash's colour, broken into gouts, and
// a crackle of rounded clicks, rising with the breaks and lingering after.
// The crash carries its own crackle the same way. Under it all a far bed of
// low noise breathes with the waves. Wave size drifts slowly, so sets of
// bigger waves come and go.
#pragma once

#include "engine.hpp"
#include "gens.hpp"
#include "liquid.hpp"

namespace locus {

struct Surf : Engine {
    const char* name() const override { return "Surf"; }
    const char* family() const override { return "Fluids"; }
    const char* amountLabel() const override { return "swell"; }
    const char* paramLabel(int i) const override {
        static const char* l[4] = {"period", "break", "foam", "undertow"};
        return l[i];
    }
    int variantCount() const override { return 3; }
    const char* variantName(int v) const override {
        static const char* n[3] = {"Sand", "Pebbles", "Rocks"};
        return n[v];
    }
    float trim() const override {
        static const float t[3] = {1.2f, 1.3f, 1.1f};
        return t[variant];
    }
    enum { SAND, PEBBLES, ROCKS };

    // a short sound inside a wave: a fizz tick, a sand grain's crackle, a
    // stone knocking a stone. A burst of noise and at most one mode, panned.
    struct Tick {
        bool on = false;
        int wave = 0;
        NoiseBurst burst;
        Mode mode;
        bool ring = false;
        bool back = false; // part of the backwash: heard through its distance
        float pl = 0.7f, pr = 0.7f, prev = 0.f;
        int life = 0;
        float w = 0.f;
        float weight() const { return w * life; }
    };

    struct Wave {
        bool on = false;
        float t = 0.f, A = 0.5f;
        float tb = 1.f, ta = 0.1f, tp = 0.5f, td = 2.f, foamLen = 3.f, bwStart = 3.f, bwLen = 3.f, end = 10.f;
        float az0 = 0.f, az1 = 0.f, plunge = 0.5f;
        bool broke = false, sloshed = false;
        float sloshAt = 1.f;
        Brown brown;
        Pink pink;
        OnePole ap1, ap2, aph, body1, body2;
        Svf cloudL, cloudR, bwL, bwR;
        Mode thump;
        Parabola kick;
        float grain = 0.f, grainK = 0.99f;
        // the backwash, heard from behind the foam: darker and rougher
        OnePole bwLp1L, bwLp2L, bwLp1R, bwLp2R;
        Pink bwPink;
        OnePole bwBody1, bwBody2;
        float rough = 0.f, roughK = 0.99f;
        // the crash's own crackle: spray and bursting bubbles, events not noise
        OnePole sp1L, sp2L, sp1R, sp2R, spl1L, spl2L, spl1R, spl2R, cbL, cbR;
        float bwAcc = 0.f, bwAccL = 0.f, bwAccR = 0.f;
        // block envelopes, ramped: approach, crash, foam, backwash
        float e0[4] = {0.f, 0.f, 0.f, 0.f}, e1[4] = {0.f, 0.f, 0.f, 0.f};
        float cloudHz = 1500.f;
        float bubT = 0.f, tickT = 0.f, dripT = 0.f;
        float acc = 0.f, accL = 0.f, accR = 0.f;
        Spot spot;
        Bed bed;
        float weight() const { return A * (e1[0] + e1[1] + e1[2] + e1[3]); }
    };

    enum { kWaves = 6, kBub = 160, kTicks = 128 };
    Pool<Wave, kWaves> waves;
    Pool<VdBubble, kBub> bubs;
    Pool<Tick, kTicks> ticks;
    Pink seaL, seaR;
    OnePole sea1L, sea2L, sea1R, sea2R;
    Bed seaBed;
    Drift sets;
    float seaLevel = 0.f, seaLevel0 = 0.f;
    // the wash: the broken water that never quite stops, the foam of the
    // last waves and the breakers further along, with the crash's colour
    // and its crackle. Recordings of surf sink only 6 to 11 dB between
    // waves, and keep the spectrum of the break while they do.
    Pink washPL, washPR;
    OnePole wh1L, wh2L, wl1L, wl2L, wh1R, wh2R, wl1R, wl2R;
    OnePole ch1L, ch2L, ch1R, ch2R, cl1L, cl2L, cl1R, cl2R;
    Bed washBed;
    float washEnv = 0.f, washLevel = 0.f, washLevel0 = 0.f;
    float washGrainL = 0.f, washGrainR = 0.f, washGrainK = 0.99f;

    int variant = 0;
    float swell = 0.5f, period = 0.5f, brk = 0.5f, foam = 0.5f, under = 0.5f;
    float timer = 0.f, setNow = 0.5f, trickleT = 0.f;
    float sr = 48000.f, isr = 1.f / 48000.f;

    // a radius under a breaking wave, mm: Deane and Stokes's two slopes,
    // each side of 1 mm weighted by how many bubbles it holds
    static float cloudRadius(Rng& rng, float size) {
        if (rng.chance(0.8f)) return bubbleRadius(rng, 0.35f, 1.f, 1.5f) * size;
        return bubbleRadius(rng, 1.f, 6.f, 3.33f) * size;
    }

    void reset(Context& ctx, int var) override {
        variant = var;
        sr = ctx.sr;
        isr = 1.f / sr;
        Rng& rng = *ctx.rng;
        waves.clear();
        bubs.clear();
        ticks.clear();
        for (int i = 0; i < kWaves; i++) { clearWave(waves.v[i]); waves.v[i].brown.setSampleRate(sr); }
        seaL = Pink(); seaR = Pink();
        sea1L.setFreq(sr, 2500.f); sea2L.setFreq(sr, 2500.f);
        sea1R.setFreq(sr, 2500.f); sea2R.setFreq(sr, 2500.f);
        sea1L.reset(); sea2L.reset(); sea1R.reset(); sea2R.reset();
        seaBed.reset();
        washPL = Pink(); washPR = Pink();
        OnePole* hp[] = {&wh1L, &wh2L, &wh1R, &wh2R};
        OnePole* lp[] = {&wl1L, &wl2L, &wl1R, &wl2R};
        OnePole* ck[] = {&ch1L, &ch2L, &ch1R, &ch2R};
        for (OnePole* f : hp) { f->setFreq(sr, 450.f); f->reset(); }
        for (OnePole* f : lp) { f->setFreq(sr, 3500.f); f->reset(); }
        for (OnePole* f : ck) { f->setFreq(sr, 3000.f); f->reset(); }
        OnePole* cl[] = {&cl1L, &cl2L, &cl1R, &cl2R};
        for (OnePole* f : cl) { f->setFreq(sr, 5000.f); f->reset(); }
        washBed.reset();
        washEnv = 0.f; washLevel = washLevel0 = 0.f;
        washGrainL = washGrainR = 0.f;
        washGrainK = std::exp(-1.f / (0.03f * sr));
        sets.set(sr / kBlock, 6.f);
        sets.reset(0.5f);
        seaLevel = seaLevel0 = 0.f;
        timer = rng.range(0.05f, 0.5f);
        trickleT = 0.f;
    }

    static void clearWave(Wave& w) {
        w.on = false;
        w.brown.reset(); w.pink = Pink();
        w.ap1.reset(); w.ap2.reset(); w.aph.reset(); w.body1.reset(); w.body2.reset();
        w.cloudL.reset(); w.cloudR.reset(); w.bwL.reset(); w.bwR.reset();
        w.thump.reset(); w.kick = Parabola();
        w.grain = 0.f;
        w.bwLp1L.reset(); w.bwLp2L.reset(); w.bwLp1R.reset(); w.bwLp2R.reset();
        w.bwPink = Pink(); w.bwBody1.reset(); w.bwBody2.reset();
        w.rough = 0.f;
        w.sp1L.reset(); w.sp2L.reset(); w.sp1R.reset(); w.sp2R.reset();
        w.spl1L.reset(); w.spl2L.reset(); w.spl1R.reset(); w.spl2R.reset();
        w.cbL.reset(); w.cbR.reset();
        w.bwAcc = w.bwAccL = w.bwAccR = 0.f;
        for (int k = 0; k < 4; k++) { w.e0[k] = w.e1[k] = 0.f; }
        w.acc = w.accL = w.accR = 0.f;
        w.spot.reset(); w.bed.reset();
    }

    void spawn(Context& ctx) {
        Rng& rng = *ctx.rng;
        Wave* w = waves.grab(ctx.cap(kWaves));
        int wi = (int)(w - waves.v);
        // whatever of the old wave still rings goes with it
        for (int i = 0; i < kBub; i++) if (bubs.v[i].on && bubs.v[i].src % kWaves == wi) bubs.v[i].on = false;
        for (int i = 0; i < kTicks; i++) if (ticks.v[i].on && ticks.v[i].wave == wi) ticks.v[i].on = false;
        clearWave(*w);
        w->on = true;
        w->t = 0.f;
        // the set swell scales this wave around the knob
        float A = swell * (0.55f + 0.9f * setNow) * rng.range(0.75f, 1.15f);
        A = clampf(A, 0.03f, 1.3f);
        w->A = A;
        w->tb = (0.6f + 1.4f * A) * rng.range(0.8f, 1.2f);
        // break: 0 a slow spilling break, 1 a plunging one
        w->plunge = clampf(brk + rng.range(-0.15f, 0.15f), 0.f, 1.f);
        // the roar builds as the break runs along the beach: a spilling
        // wave over more than a second, a plunging one in a third of that;
        // it holds while the front peels, then settles over td
        w->ta = expmap(w->plunge, 1.6f, 0.35f) * rng.range(0.85f, 1.15f);
        w->tp = (0.3f + 1.2f * std::min(1.f, A)) * rng.range(0.7f, 1.3f);
        w->td = (1.2f + 2.5f * A) * (variant == SAND ? 1.3f : 1.f);
        w->foamLen = (1.5f + 5.f * foam) * (0.6f + 0.6f * A);
        float tcEnd = w->ta + w->tp;
        w->bwStart = w->tb + tcEnd + (0.6f + 1.5f * A) * rng.range(0.8f, 1.2f);
        w->bwLen = (1.2f + 4.f * under) * (0.6f + 0.6f * A) * rng.range(0.8f, 1.2f);
        w->end = std::max(w->tb + tcEnd + std::max(w->td * 2.f, w->foamLen), w->bwStart + w->bwLen) + 0.3f;
        float c = rng.range(-0.55f, 0.55f);
        float dir = rng.chance(0.5f) ? 1.f : -1.f;
        float run = 0.3f + 0.5f * A;
        w->az0 = clampf(c - 0.5f * run * dir, -1.f, 1.f);
        w->az1 = clampf(c + 0.5f * run * dir, -1.f, 1.f);
        w->broke = false;
        w->sloshed = variant != ROCKS;
        w->sloshAt = rng.range(0.35f, 0.7f);
        w->ap1.setFreq(sr, 250.f); w->ap2.setFreq(sr, 250.f); w->aph.setFreq(sr, 1800.f);
        w->body1.setFreq(sr, 350.f); w->body2.setFreq(sr, 350.f);
        float tf = variant == ROCKS ? rng.range(42.f, 65.f) : rng.range(60.f, 90.f);
        w->thump.set(sr, tf, variant == ROCKS ? 0.45f : 0.3f, 1.f);
        // a bigger wave's cloud is lower: bigger bubbles, more water
        w->cloudHz = rng.range(800.f, 1300.f) / std::sqrt(0.5f + A);
        w->grainK = std::exp(-1.f / (0.004f * sr));
        w->roughK = std::exp(-1.f / (0.025f * sr));
        float bwCut = variant == SAND ? 5000.f : variant == PEBBLES ? 9000.f : 5000.f;
        w->bwLp1L.setFreq(sr, bwCut); w->bwLp2L.setFreq(sr, bwCut);
        w->bwLp1R.setFreq(sr, bwCut * 1.1f); w->bwLp2R.setFreq(sr, bwCut * 1.1f);
        w->bwBody1.setFreq(sr, 300.f); w->bwBody2.setFreq(sr, 300.f);
        w->sp1L.setFreq(sr, 3000.f); w->sp2L.setFreq(sr, 3000.f);
        w->sp1R.setFreq(sr, 3000.f); w->sp2R.setFreq(sr, 3000.f);
        w->spl1L.setFreq(sr, 5000.f); w->spl2L.setFreq(sr, 5000.f);
        w->spl1R.setFreq(sr, 5000.f); w->spl2R.setFreq(sr, 5000.f);
        w->cbL.setFreq(sr, 3500.f); w->cbR.setFreq(sr, 3500.f);
        w->bubT = w->tickT = w->dripT = 0.f;
        float fac = 1.f + 0.3f * (1.f - std::min(1.f, A));
        w->spot.update(*ctx.space, w->az0, fac, true);
        w->bed.update(*ctx.space, fac, 0.8f);
    }

    void control(Context& ctx, const Controls& c) override {
        swell = c.amount;
        period = c.p[0];
        brk = c.p[1];
        foam = c.p[2];
        under = c.p[3];
        Space& sp = *ctx.space;
        Rng& rng = *ctx.rng;
        setNow = sets.tick(sr / kBlock, rng, 25.f);
        float sum = 0.f;
        for (int i = 0; i < kWaves; i++) {
            Wave& w = waves.v[i];
            if (!w.on) continue;
            float t = w.t;
            float A = w.A;
            float level = std::pow(std::min(1.f, A), 0.6f);
            // approach: swells as the face steepens, gone soon after the break
            float eA = 0.f;
            if (t < w.tb) { float x = t / w.tb; eA = x * x * x; }
            else eA = std::exp(-(t - w.tb) / 0.15f);
            // crash: attack ta from the break, then decay over td
            float eC = 0.f, tc = t - w.tb;
            if (tc > 0.f) {
                if (tc < w.ta) { float x = tc / w.ta; eC = x * x * (3.f - 2.f * x); }
                else if (tc < w.ta + w.tp) eC = 1.f - 0.15f * (tc - w.ta) / w.tp;
                else { float x = (tc - w.ta - w.tp) / w.td; eC = 0.85f * std::exp(-1.2f * x) * (1.f - std::min(1.f, 0.5f * x)); }
            }
            // foam: from just after the break, thinning over foamLen
            float eF = 0.f, tf = tc - 0.5f * w.ta;
            if (tf > 0.f) {
                float x = tf / w.foamLen;
                eF = x < 1.f ? std::min(1.f, tf / 0.2f) * (1.f - x) : 0.f;
            }
            // backwash: in over 0.4 s, out over its length
            float eB = 0.f, tw = t - w.bwStart;
            if (tw > 0.f && tw < w.bwLen) {
                float x = tw / w.bwLen;
                eB = std::min(1.f, tw / 0.4f) * (1.f - x) * (1.f - x * x);
            }
            float e[4] = {eA * 0.35f, eC, eF, eB};
            for (int k = 0; k < 4; k++) { w.e0[k] = w.e1[k]; w.e1[k] = e[k] * level; }
            // the cloud's band: higher as it breaks, falling as the big
            // bubbles outlast the small ones
            float hz = w.cloudHz * (0.6f + 0.8f * eC) * (0.8f + 0.4f * w.plunge);
            w.cloudL.set(sr, hz, 0.5f);
            w.cloudR.set(sr, hz * 1.08f, 0.5f);
            float bw = variant == PEBBLES ? 500.f + 1500.f * eB : 1200.f + 3500.f * eB;
            w.bwL.set(sr, bw, 0.7f);
            w.bwR.set(sr, bw * 1.07f, 0.7f);
            // the front runs along the beach while it breaks
            float k = clampf(tc / (w.ta + w.tp + 0.3f * w.td), 0.f, 1.f);
            w.spot.update(sp, lerpf(w.az0, w.az1, k), 1.f + 0.3f * (1.f - std::min(1.f, A)));
            sum += eC * level + 0.5f * eB * level;
        }
        seaLevel0 = seaLevel;
        seaLevel = (0.05f + 0.16f * swell) * (0.7f + 0.5f * std::min(1.f, sum));
        seaBed.update(sp, 2.f, 1.f);
        // the wash rises with the breaks in a second or two and lingers
        float blk = kBlock / sr;
        float tgt = std::min(1.2f, sum);
        washEnv += (tgt - washEnv) * (1.f - std::exp(-blk / (tgt > washEnv ? 1.2f : 5.f)));
        washLevel0 = washLevel;
        washLevel = std::sqrt(swell) * (0.5f + 0.6f * washEnv);
        washBed.update(sp, 1.4f, 1.f);
    }

    Tick* tick(Context& ctx, int wi, float ms, float amp, float hz, bool high) {
        Rng& rng = *ctx.rng;
        Tick* k = ticks.grab(ctx.cap(kTicks));
        k->on = true;
        k->wave = wi;
        k->burst.e = 0.f; k->burst.tone.reset();
        k->burst.fire(sr, ms, amp, hz, high);
        k->ring = false;
        k->back = false;
        k->mode.reset();
        k->prev = 0.f;
        float p = rng.uni();
        k->pl = std::cos(p * 0.5f * kPi); k->pr = std::sin(p * 0.5f * kPi);
        k->life = (int)((ms * 6.f + 1.f) * 0.001f * sr);
        k->w = amp;
        return k;
    }

    void bubble(Context& ctx, int wi, float r, float xi, float amp) {
        VdBubble* b = bubs.grab(ctx.cap(kBub));
        if (!b->fire(sr, r, xi, amp, wi)) b->on = false;
    }

    void process(Context& ctx, Bus& bus) override {
        Rng& rng = *ctx.rng;
        float dt = isr;
        for (int n = 0; n < kBlock; n++) {
            timer -= dt;
            if (timer <= 0.f) {
                float per = expmap(period, 3.f, 18.f);
                timer = per * rng.range(0.7f, 1.3f);
                if (swell > 0.001f) spawn(ctx);
            }
            float x = (n + 1) * (1.f / kBlock);
            for (int i = 0; i < kWaves; i++) {
                Wave& w = waves.v[i];
                if (!w.on) continue;
                float e[4];
                for (int k = 0; k < 4; k++) e[k] = w.e0[k] + (w.e1[k] - w.e0[k]) * x;
                float mono = 0.f, wl = 0.f, wr = 0.f;
                if (e[0] > 1e-5f) {
                    // the face rising, and the hiss of its lip feathering just before it goes
                    mono += w.ap2.lp(w.ap1.lp(w.brown.step(rng.bi()))) * e[0] * 0.8f;
                    mono += w.aph.hp(rng.bi()) * e[0] * e[0] * 0.8f;
                }
                if (!w.broke && w.t >= w.tb) {
                    w.broke = true;
                    // the air pocket: a plunging break thumps, a spilling one barely
                    float kk = w.plunge * w.plunge * (variant == SAND ? 0.4f : 0.7f);
                    w.kick.fire(sr, 0.012f, kk * std::min(1.f, w.A));
                    if (w.A > 0.25f) bus.event[n] = 1;
                }
                if (!w.sloshed && w.t >= w.tb + 0.6f * w.ta + w.sloshAt) {
                    // rocks: the water thrown up falls back
                    w.sloshed = true;
                    w.kick.fire(sr, 0.02f, 0.3f * std::min(1.f, w.A));
                }
                if (e[1] > 1e-5f) {
                    // the voiced bubbles of the cloud, loudest first
                    w.bubT -= dt;
                    float rate = 2500.f * e[1];
                    while (w.bubT <= 0.f) {
                        w.bubT += rng.expo(1.f / std::max(1.f, rate));
                        float r = cloudRadius(rng, 1.4f + 1.f * std::min(1.f, w.A));
                        bubble(ctx, i, r, 0.1f * std::exp(0.4f * rng.gauss()), 0.06f * std::sqrt(std::sqrt(r)) * std::exp(0.35f * rng.gauss()));
                        // and the spray falling back: a splash per few bubbles
                        if (rng.chance(0.3f)) tick(ctx, i, rng.range(0.2f, 1.f), 0.1f * std::exp(0.6f * rng.gauss()), 1500.f, true);
                    }
                    // the rest of the cloud: a band grained by arrivals
                    if (rng.uni() < 2500.f * dt) w.grain += rng.uni();
                    w.grain *= w.grainK;
                    float gr = 0.6f + 0.5f * std::min(1.2f, w.grain);
                    float bl = w.cbL.lp(w.cloudL.bp(rng.bi())) * gr, br = w.cbR.lp(w.cloudR.bp(rng.bi())) * gr;
                    float lo = w.body2.lp(w.body1.lp(w.pink.step(rng.bi()))) * 1.2f;
                    float cr = e[1] * (1.f + 0.6f * w.plunge);
                    wl += (bl * 0.8f + lo * 0.25f) * cr;
                    wr += (br * 0.8f + lo * 0.25f) * cr;
                    // the crackle: thousands of clicks a second, uneven
                    float dl = 0.f, dr = 0.f;
                    if (rng.uni() < 1500.f * e[1] * dt) dl = rng.bi() * std::exp(0.8f * rng.gauss());
                    if (rng.uni() < 1500.f * e[1] * dt) dr = rng.bi() * std::exp(0.8f * rng.gauss());
                    wl += w.spl2L.lp(w.spl1L.lp(w.sp2L.hp(w.sp1L.hp(dl)))) * 4.f * std::sqrt(e[1]);
                    wr += w.spl2R.lp(w.spl1R.lp(w.sp2R.hp(w.sp1R.hp(dr)))) * 4.f * std::sqrt(e[1]);
                }
                mono += w.thump.step(w.kick.step()) * 0.5f;
                if (e[2] > 1e-5f) {
                    // the fizz: bursting bubbles, ticks and the smallest rings
                    float fz = foam * e[2];
                    w.tickT -= dt;
                    while (w.tickT <= 0.f) {
                        w.tickT += rng.expo(1.f / std::max(1.f, 1500.f * fz));
                        tick(ctx, i, rng.range(0.08f, 0.3f), 0.12f * std::exp(0.5f * rng.gauss()), 3500.f, true);
                        if (rng.chance(0.25f)) bubble(ctx, i, rng.range(0.25f, 0.6f), 0.1f, 0.02f);
                    }
                }
                if (e[3] > 1e-5f) {
                    // the backwash sits behind the foam and under the next
                    // wave: softer than the crash, rough, never clean
                    float u = 1.4f * e[3] * (0.3f + 1.4f * under);
                    w.dripT -= dt;
                    // roughness: the drained sheet breaks into rivulets
                    if (rng.uni() < 120.f * dt) w.rough += rng.uni();
                    w.rough *= w.roughK;
                    float rg = 0.35f + std::min(1.2f, w.rough);
                    // the water's own weight moving, low and broad
                    float slosh = w.bwBody2.lp(w.bwBody1.lp(w.bwPink.step(rng.bi()))) * u * 0.5f;
                    w.bwAccL += slosh; w.bwAccR += slosh;
                    if (variant == SAND) {
                        // the falling hiss, and air crackling out of the sand
                        w.bwAccL += w.bwL.bp(rng.bi()) * u * 0.35f * rg;
                        w.bwAccR += w.bwR.bp(rng.bi()) * u * 0.35f * rg;
                        while (w.dripT <= 0.f) {
                            w.dripT += rng.expo(1.f / std::max(1.f, 1500.f * e[3]));
                            Tick* k = tick(ctx, i, rng.range(0.05f, 0.15f), 0.03f * u * rg * std::exp(0.6f * rng.gauss()), 3000.f, true);
                            k->back = true;
                        }
                    } else if (variant == PEBBLES) {
                        // stones knocking stones, densest mid-drag: many and
                        // small, a rattle rather than clicks
                        float rate = (2500.f + 5000.f * under) * e[3] / std::max(0.2f, std::min(1.f, w.A));
                        while (w.dripT <= 0.f) {
                            w.dripT += rng.expo(1.f / std::max(1.f, rate));
                            Tick* k = tick(ctx, i, rng.range(0.05f, 0.2f), 0.35f * u * rg * std::exp(0.7f * rng.gauss()), 2000.f, true);
                            k->ring = true;
                            k->back = true;
                            float dec = rng.range(0.003f, 0.01f);
                            k->mode.set(sr, expmap(rng.uni(), 1500.f, 7000.f), dec, 1.5f);
                            k->life = (int)((dec * 1.3f + 0.001f) * sr);
                        }
                        w.bwAccL += w.bwL.bp(rng.bi()) * u * 0.18f * rg;
                        w.bwAccR += w.bwR.bp(rng.bi()) * u * 0.18f * rg;
                    } else {
                        // the gaps draining: streams of bubbles, and drips
                        while (w.dripT <= 0.f) {
                            w.dripT += rng.expo(1.f / std::max(1.f, 350.f * e[3]));
                            float r = bubbleRadius(rng, 0.8f, 5.f, 1.8f);
                            bubble(ctx, i + kWaves, r, 0.15f * std::exp(0.4f * rng.gauss()), 0.045f * std::sqrt(r) * std::min(1.f, u * 2.f) * rg);
                            if (rng.chance(0.04f)) {
                                bubble(ctx, i + kWaves, rng.range(1.5f, 3.f), 0.25f, 0.05f);
                                Tick* k = tick(ctx, i, rng.range(0.3f, 0.8f), 0.035f, 2500.f, true);
                                k->back = true;
                            }
                        }
                        w.bwAccL += w.bwL.bp(rng.bi()) * u * 0.12f * rg;
                        w.bwAccR += w.bwR.bp(rng.bi()) * u * 0.12f * rg;
                    }
                }
                w.acc += mono;
                w.accL += wl; w.accR += wr;
                w.t += dt;
                if (w.t > w.end && !w.kick.live()) w.on = false;
            }
            for (int i = 0; i < kBub; i++) {
                VdBubble& b = bubs.v[i];
                if (!b.on) continue;
                if (b.src < kWaves) waves.v[b.src].acc += b.step();
                else waves.v[b.src - kWaves].bwAcc += b.step();
            }
            for (int i = 0; i < kTicks; i++) {
                Tick& k = ticks.v[i];
                if (!k.on) continue;
                float y = k.burst.step(rng);
                if (k.ring) {
                    // the stone rings from the blow's slope (no DC into a two-pole)
                    float d = (y - k.prev) * 2.f;
                    k.prev = y;
                    y = 0.4f * y + k.mode.step(d);
                }
                Wave& w = waves.v[k.wave];
                if (k.back) { w.bwAccL += y * k.pl; w.bwAccR += y * k.pr; }
                else { w.accL += y * k.pl; w.accR += y * k.pr; }
                if (--k.life <= 0) k.on = false;
            }
            for (int i = 0; i < kWaves; i++) {
                Wave& w = waves.v[i];
                // a wave keeps its places until whatever it started has rung out
                w.accL += w.bwLp2L.lp(w.bwLp1L.lp(w.bwAccL + 0.7f * w.bwAcc));
                w.accR += w.bwLp2R.lp(w.bwLp1R.lp(w.bwAccR + 0.7f * w.bwAcc));
                w.bwAcc = w.bwAccL = w.bwAccR = 0.f;
                w.spot.put(softLimit(w.acc, 1.3f), bus, n);
                w.bed.put(softLimit(w.accL, 1.2f), softLimit(w.accR, 1.2f), bus, n);
                w.acc = w.accL = w.accR = 0.f;
            }
            if (variant == ROCKS && swell > 0.001f) {
                // between the waves the rocks never quite stop draining
                trickleT -= dt;
                while (trickleT <= 0.f) {
                    trickleT += rng.expo(1.f / (15.f + 40.f * swell));
                    int wi = rng.below(kWaves);
                    if (!waves.v[wi].on) continue;
                    float r = bubbleRadius(rng, 1.f, 4.f, 1.8f);
                    bubble(ctx, wi + kWaves, r, 0.15f, 0.03f * std::sqrt(r));
                }
            }
            float sl = seaLevel0 + (seaLevel - seaLevel0) * x;
            float a = sea2L.lp(sea1L.lp(seaL.step(rng.bi()))) * 0.75f * sl;
            float b = sea2R.lp(sea1R.lp(seaR.step(rng.bi()))) * 0.75f * sl;
            seaBed.put(a, b, bus, n);
            // the wash: a band with the crash's colour, and its crackle
            float wv = washLevel0 + (washLevel - washLevel0) * x;
            if (wv > 1e-5f) {
                // grained: broken water arrives in gouts, not as a steady hiss
                if (rng.uni() < 40.f * dt) washGrainL += rng.uni();
                if (rng.uni() < 40.f * dt) washGrainR += rng.uni();
                washGrainL *= washGrainK; washGrainR *= washGrainK;
                float gl = 0.3f + std::min(1.5f, 1.5f * washGrainL), gr = 0.3f + std::min(1.5f, 1.5f * washGrainR);
                float nl = wl2L.lp(wl1L.lp(wh2L.hp(wh1L.hp(washPL.step(rng.bi()))))) * gl;
                float nr = wl2R.lp(wl1R.lp(wh2R.hp(wh1R.hp(washPR.step(rng.bi()))))) * gr;
                float dl = 0.f, dr = 0.f;
                float cr = 1000.f * wv * dt;
                if (rng.uni() < cr) dl = rng.bi() * std::exp(0.8f * rng.gauss());
                if (rng.uni() < cr) dr = rng.bi() * std::exp(0.8f * rng.gauss());
                nl = nl * 0.5f + cl2L.lp(cl1L.lp(ch2L.hp(ch1L.hp(dl)))) * 2.2f;
                nr = nr * 0.5f + cl2R.lp(cl1R.lp(ch2R.hp(ch1R.hp(dr)))) * 2.2f;
                washBed.put(nl * wv, nr * wv, bus, n);
            }
        }
        for (int i = 0; i < kBub; i++) if (bubs.v[i].on) bubs.v[i].tidy();
    }
};

} // namespace locus
