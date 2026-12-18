// locus - Scenes: whole places, each made of the other engines as layers,
// plus the few things a place needs that no engine has.
//
// A scene holds its own instances of the engines it uses (they are made once,
// with the scene, so nothing is allocated on the audio thread), resets them
// to their variants, hands each its own controls every block and mixes them
// at the scene's levels, each layer through its own engine's trim. A layer
// has a role, which says which of the scene's knobs moves it:
//   FORE   the life of the place (AMOUNT): how busy the main layers are
//   BED    the background, its level (P1)
//   EVENT  the rare things, how often they come (P2)
//   WIND   the weather, how strong the wind is (P3)
// and every layer's level wanders slowly by DRIFT (P4), so the place breathes
// over minutes; in Storm, DRIFT is also how far the storm comes and goes:
// rain and thunder swell and pass over several minutes.
//
// Added here, as no engine has them:
//   crossing   the acoustic signal of a pedestrian crossing: a short beep
//              about once a second while the light is red, a fast run of
//              them when it turns green
//   siren      an emergency vehicle passing, the two-tone siren (two notes a
//              fourth apart, each about 0.6 s), through the Doppler mover
//              Traffic and Aircraft use, now and then
//   woodpecker a drumming: fifteen to twenty knocks on a dead branch in under
//              a second, quickening a little and fading, from one tree, now
//              and then
// The scenes:
//   Urban         street traffic, people walking on the pavement, sparrows,
//                 a crossing, a siren now and then, a jet high over
//   Countryside   wind in the grass and in a tree some way off, cicadas, a
//                 few crickets, a bee passing now and then, a blackbird
//   Summer night  crickets near and far, a pond of frogs, a tawny owl, a
//                 warm breeze, a car on a far road now and then
//   Storm         rain on leaves, gusting wind through the trees, thunder
//   Rainy city    rain on the road, wet traffic, steps through puddles,
//                 gutters dripping
//   Seaside       waves on sand, gulls, the wind off the sea
//   Forest        leaves, many birds, a stream down the slope, a woodpecker
#pragma once

#include "engine.hpp"
#include "mover.hpp"
#include "rain.hpp"
#include "water.hpp"
#include "surf.hpp"
#include "wind.hpp"
#include "foliage.hpp"
#include "thunder.hpp"
#include "birds.hpp"
#include "insects.hpp"
#include "buzz.hpp"
#include "frogs.hpp"
#include "traffic.hpp"
#include "aircraft.hpp"
#include "footsteps.hpp"

namespace locus {

struct Scenes : Engine {
    const char* name() const override { return "Scenes"; }
    const char* family() const override { return "Scenes"; }
    const char* amountLabel() const override { return "life"; }
    const char* paramLabel(int i) const override {
        static const char* l[4] = {"bed", "events", "wind", "drift"};
        return l[i];
    }
    enum { URBAN, COUNTRY, NIGHT, STORM, RAINCITY, SEASIDE, FOREST, kScenes };
    int variantCount() const override { return kScenes; }
    const char* variantName(int v) const override {
        static const char* n[kScenes] = {"Urban", "Countryside", "Summer night", "Storm", "Rainy city", "Seaside", "Forest"};
        return n[v];
    }
    float trim() const override {
        static const float t[kScenes] = {0.78f, 1.4f, 1.1f, 0.6f, 1.3f, 0.47f, 1.6f};
        return t[variant];
    }

    enum Role { FORE, BED, EVENT, WIND };
    enum Who { RAIN, WATER, SURF, WINDE, FOLIAGE, THUNDER, BIRDS, INSECTS, INSECTS2, BUZZ, FROGS, TRAFFIC, AIRCRAFT, FOOTSTEPS, kWho };
    enum { kLayers = 6 };

    struct LayerDef {
        int who;
        const char* variant;   // by name, "" for none
        float amount, p[4];
        float gain;
        int role;
        float span;            // how far the role's knob moves AMOUNT
    };
    struct Layer {
        Engine* e = nullptr;
        LayerDef d;
        Walk drift;
        bool on = false;
    };

    Engine* inst[kWho];
    Layer layer[kLayers];
    int nLayers = 0;
    Bus tmp;
    int variant = URBAN;
    float life = 0.5f, bed = 0.5f, events = 0.5f, wind = 0.5f, drift = 0.5f;

    // Storm: where the storm is in its passing, 0..1
    float arc = 0.f, arcRate = 0.004f;

    Scenes() {
        inst[RAIN] = new Rain; inst[WATER] = new Water; inst[SURF] = new Surf;
        inst[WINDE] = new Wind; inst[FOLIAGE] = new Foliage; inst[THUNDER] = new Thunder;
        inst[BIRDS] = new Birds; inst[INSECTS] = new Insects; inst[INSECTS2] = new Insects;
        inst[BUZZ] = new Buzz; inst[FROGS] = new Frogs; inst[TRAFFIC] = new Traffic;
        inst[AIRCRAFT] = new Aircraft; inst[FOOTSTEPS] = new Footsteps;
    }
    ~Scenes() override { for (int i = 0; i < kWho; i++) delete inst[i]; }

    static int def(int scene, const LayerDef** out) {
        #define L(...) LayerDef{__VA_ARGS__}
        static const LayerDef urban[] = {
            L(TRAFFIC, "Urban street", 0.45f, {0.5f, 0.5f, 0.f, 0.5f}, 0.8f, FORE, 0.6f),
            L(FOOTSTEPS, "Dirt", 0.5f, {0.45f, 0.45f, 0.5f, 0.5f}, 0.5f, FORE, 0.6f),
            L(BIRDS, "House sparrow", 0.25f, {0.5f, 0.5f, 0.5f, 0.5f}, 0.25f, BED, 0.f),
            L(AIRCRAFT, "Jet", 0.15f, {0.8f, 0.5f, 0.5f, 0.5f}, 0.35f, EVENT, 0.3f),
        };
        static const LayerDef country[] = {
            L(WINDE, "Open", 0.3f, {0.5f, 0.3f, 0.2f, 0.5f}, 0.45f, WIND, 0.5f),
            L(FOLIAGE, "Grass", 0.35f, {0.5f, 0.5f, 0.5f, 0.5f}, 0.3f, WIND, 0.5f),
            L(INSECTS, "Cicada", 0.4f, {0.6f, 0.5f, 0.5f, 0.5f}, 0.55f, FORE, 0.5f),
            L(INSECTS2, "Field cricket", 0.2f, {0.6f, 0.5f, 0.5f, 0.5f}, 0.3f, BED, 0.f),
            L(BUZZ, "Bee", 0.1f, {0.5f, 0.5f, 0.5f, 0.5f}, 0.5f, EVENT, 0.2f),
            L(BIRDS, "Blackbird", 0.12f, {0.5f, 0.5f, 0.5f, 0.5f}, 0.35f, FORE, 0.2f),
        };
        static const LayerDef night[] = {
            L(INSECTS, "Field cricket", 0.55f, {0.4f, 0.5f, 0.5f, 0.5f}, 0.55f, FORE, 0.5f),
            L(INSECTS2, "Tree cricket", 0.4f, {0.4f, 0.5f, 0.5f, 0.5f}, 0.35f, BED, 0.f),
            L(FROGS, "Pond", 0.35f, {0.5f, 0.5f, 0.5f, 0.5f}, 0.45f, FORE, 0.4f),
            L(BIRDS, "Tawny owl", 0.15f, {0.5f, 0.5f, 0.5f, 0.5f}, 0.4f, EVENT, 0.2f),
            L(WINDE, "Warm", 0.15f, {0.4f, 0.2f, 0.1f, 0.5f}, 0.3f, WIND, 0.4f),
            L(TRAFFIC, "Country road", 0.1f, {0.5f, 0.5f, 0.f, 0.5f}, 0.25f, EVENT, 0.15f),
        };
        static const LayerDef storm[] = {
            L(RAIN, "Leaves", 0.6f, {0.5f, 0.6f, 0.5f, 0.6f}, 0.8f, FORE, 0.4f),
            L(WINDE, "Open", 0.6f, {0.7f, 0.5f, 0.3f, 0.5f}, 0.55f, WIND, 0.4f),
            L(FOLIAGE, "Leaves", 0.6f, {0.6f, 0.5f, 0.5f, 0.7f}, 0.35f, WIND, 0.4f),
            L(THUNDER, "", 0.4f, {0.5f, 0.5f, 0.5f, 0.5f}, 0.8f, EVENT, 0.4f),
        };
        static const LayerDef raincity[] = {
            L(RAIN, "Asphalt", 0.5f, {0.5f, 0.5f, 0.5f, 0.3f}, 0.75f, BED, 0.f),
            L(TRAFFIC, "Urban street", 0.35f, {0.5f, 0.5f, 1.f, 0.5f}, 0.6f, FORE, 0.5f),
            L(FOOTSTEPS, "Puddles", 0.35f, {0.5f, 0.5f, 0.5f, 0.5f}, 0.4f, FORE, 0.5f),
            L(WATER, "Drip", 0.4f, {0.5f, 0.5f, 0.5f, 0.5f}, 0.35f, BED, 0.f),
        };
        static const LayerDef seaside[] = {
            L(SURF, "Sand", 0.5f, {0.5f, 0.5f, 0.5f, 0.5f}, 0.9f, FORE, 0.4f),
            L(BIRDS, "Common gull", 0.3f, {0.5f, 0.5f, 0.5f, 0.5f}, 0.35f, EVENT, 0.4f),
            L(WINDE, "Open", 0.35f, {0.5f, 0.3f, 0.2f, 0.5f}, 0.4f, WIND, 0.5f),
        };
        static const LayerDef forest[] = {
            L(FOLIAGE, "Leaves", 0.4f, {0.5f, 0.5f, 0.5f, 0.5f}, 0.45f, WIND, 0.5f),
            L(BIRDS, "Mix", 0.4f, {0.5f, 0.6f, 0.5f, 0.5f}, 0.55f, FORE, 0.5f),
            L(WATER, "Stream", 0.3f, {0.5f, 0.5f, 0.5f, 0.5f}, 0.22f, BED, 0.f),
            L(WINDE, "Open", 0.2f, {0.4f, 0.2f, 0.1f, 0.5f}, 0.3f, WIND, 0.4f),
        };
        #undef L
        static const LayerDef* all[kScenes] = {urban, country, night, storm, raincity, seaside, forest};
        static const int n[kScenes] = {4, 6, 6, 4, 4, 3, 4};
        *out = all[scene];
        return n[scene];
    }

    static int variantOf(const Engine* e, const char* name) {
        for (int v = 0; v < e->variantCount(); v++)
            if (!std::strcmp(e->variantName(v), name)) return v;
        return 0;
    }

    // ---- the crossing ----------------------------------------------------
    struct Crossing {
        bool green = false;
        float stateT = 0.f, stateLen = 30.f, beepT = 0.f;
        float env = 0.f, ph = 0.f;
        Svf tone;
        Spot spot;
    } cross;

    // ---- the siren -------------------------------------------------------
    struct Siren {
        bool on = false;
        float timer = 60.f, t = 0.f, end = 60.f, dir = 1.f, v = 14.f;
        float ph = 0.f, noteT = 0.f;
        int note = 0;
        float lp = 0.f;
        Mover mv;
    } siren;

    // ---- the woodpecker --------------------------------------------------
    struct Woodpecker {
        float timer = 20.f;
        int left = 0;
        float gap = 0.055f, next = 0.f, amp = 0.f;
        float zr[2] = {0.f, 0.f}, zi[2] = {0.f, 0.f}, rr[2] = {1.f, 1.f}, ri[2] = {0.f, 0.f}, g[2] = {0.f, 0.f};
        NoiseBurst click;
        Spot spot;
    } wood;

    void reset(Context& ctx, int v) override {
        variant = v;
        Rng& rng = *ctx.rng;
        float sr = ctx.sr;
        const LayerDef* d;
        nLayers = def(variant, &d);
        for (int i = 0; i < kLayers; i++) {
            Layer& L = layer[i];
            L.on = i < nLayers;
            if (!L.on) continue;
            L.d = d[i];
            L.e = inst[L.d.who];
            L.e->reset(ctx, L.d.variant[0] ? variantOf(L.e, L.d.variant) : 0);
            L.drift.x = rng.gauss() * 0.5f;
            L.drift.tau = rng.range(20.f, 40.f);
        }
        arc = rng.range(0.2f, 0.4f);
        // crossing
        cross.green = false;
        cross.stateT = 0.f;
        cross.stateLen = rng.range(10.f, 30.f);
        cross.beepT = rng.uni();
        cross.env = 0.f; cross.ph = 0.f;
        cross.tone.reset(); cross.tone.set(sr, 1000.f, 4.f);
        cross.spot.reset();
        cross.spot.update(*ctx.space, rng.range(0.3f, 0.6f), 1.2f, true);
        // siren
        siren.on = false;
        siren.timer = rng.range(20.f, 90.f);
        // woodpecker: its tree, the first drumming soon
        wood.timer = rng.range(3.f, 12.f);
        wood.left = 0;
        wood.click.e = 0.f; wood.click.tone.reset();
        for (int k = 0; k < 2; k++) wood.zr[k] = wood.zi[k] = 0.f;
        static const float wf[2] = {950.f, 1550.f}, wd[2] = {0.03f, 0.018f};
        float fk = rng.range(0.85f, 1.2f);
        for (int k = 0; k < 2; k++) {
            float w = kTwoPi * wf[k] * fk / sr;
            wood.rr[k] = std::cos(w); wood.ri[k] = std::sin(w);
            wood.g[k] = std::exp(-6.9f / (wd[k] * sr));
        }
        wood.spot.reset();
        wood.spot.update(*ctx.space, rng.range(-0.8f, 0.8f), rng.range(1.5f, 2.5f), true);
    }

    void control(Context& ctx, const Controls& c) override {
        Rng& rng = *ctx.rng;
        float dt = kBlock / ctx.sr;
        life = c.amount; bed = c.p[0]; events = c.p[1]; wind = c.p[2]; drift = c.p[3];
        if (variant == STORM) {
            // the storm passes over several minutes, coming back round
            arcRate = expmap(drift, 1.f / 600.f, 1.f / 120.f);
            arc += arcRate * dt;
            if (arc >= 1.f) arc -= 1.f;
        }
        float storm = 0.5f - 0.5f * std::cos(kTwoPi * arc); // 0 at the edges, 1 overhead
        for (int i = 0; i < nLayers; i++) {
            Layer& L = layer[i];
            L.drift.step(rng, dt);
            Controls lc;
            lc.amount = L.d.amount;
            for (int k = 0; k < 4; k++) lc.p[k] = L.d.p[k];
            float knob = L.d.role == FORE ? life : L.d.role == EVENT ? events : L.d.role == WIND ? wind : 0.5f;
            lc.amount = clampf(lc.amount + (knob - 0.5f) * 2.f * L.d.span, 0.02f, 1.f);
            if (variant == STORM && L.d.role != WIND) lc.amount = clampf(lc.amount * (0.35f + 1.1f * storm), 0.02f, 1.f);
            if (variant == STORM && L.d.role == WIND) lc.amount = clampf(lc.amount * (0.7f + 0.5f * storm), 0.02f, 1.f);
            L.e->control(ctx, lc);
        }
        // the siren and the woodpecker: their own timers
        if (variant == URBAN) {
            if (!siren.on) {
                siren.timer -= dt;
                if (siren.timer <= 0.f) startSiren(ctx);
            }
            float g = 0.f;
            if (siren.on) {
                siren.t += dt;
                siren.mv.x += siren.mv.vx * dt;
                float edge = clampf((siren.end - std::fabs(siren.mv.x)) / 80.f, 0.f, 1.f);
                g = edge;
                if (siren.mv.x * siren.dir > siren.end) siren.on = false;
                siren.mv.update(ctx, 25.f, 600.f, g, 0.6f);
            }
            // the crossing: red, then green
            cross.stateT += dt;
            if (cross.stateT >= cross.stateLen) {
                cross.green = !cross.green;
                cross.stateT = 0.f;
                cross.stateLen = cross.green ? rng.range(12.f, 18.f) : rng.range(25.f, 40.f);
            }
        }
        if (variant == FOREST && wood.left <= 0) {
            wood.timer -= dt;
            if (wood.timer <= 0.f) {
                wood.left = 15 + rng.below(6);
                wood.gap = rng.range(0.05f, 0.062f);
                wood.next = 0.f;
                wood.amp = rng.range(0.6f, 1.f);
                wood.timer = rng.expo(expmap(events, 90.f, 12.f));
            }
        }
    }

    void startSiren(Context& ctx) {
        Rng& rng = *ctx.rng;
        siren.on = true;
        siren.t = 0.f;
        siren.dir = rng.chance(0.5f) ? 1.f : -1.f;
        siren.v = rng.range(12.f, 17.f);
        float y = rng.range(12.f, 40.f);
        siren.end = 450.f;
        siren.mv.begin(y);
        siren.mv.x = -siren.dir * siren.end; siren.mv.y = y; siren.mv.z = 1.f - Mover::ears();
        siren.mv.vx = siren.dir * siren.v; siren.mv.vy = 0.f; siren.mv.vz = 0.f;
        siren.note = 0; siren.noteT = 0.f; siren.ph = 0.f; siren.lp = 0.f;
        // the next one: EVENTS from about every five minutes to every forty seconds
        siren.timer = rng.expo(expmap(events, 300.f, 40.f));
    }

    void process(Context& ctx, Bus& bus) override {
        Rng& rng = *ctx.rng;
        float sr = ctx.sr, isr = 1.f / sr;
        float bedGain = expmap(bed, 0.25f, 2.f);
        for (int i = 0; i < nLayers; i++) {
            Layer& L = layer[i];
            tmp.clear();
            L.e->process(ctx, tmp);
            float g = L.d.gain * L.e->trim() * std::exp(drift * 0.6f * L.drift.x);
            if (L.d.role == BED) g *= bedGain;
            for (int n = 0; n < kBlock; n++) {
                bus.l[n] += tmp.l[n] * g;
                bus.r[n] += tmp.r[n] * g;
                if (L.d.role != BED && tmp.event[n]) bus.event[n] = 1;
            }
        }
        if (variant == URBAN) {
            // the crossing: a beep a second on red, eight a second on green
            float per = cross.green ? 0.125f : 1.f;
            for (int n = 0; n < kBlock; n++) {
                cross.beepT -= isr;
                if (cross.beepT <= 0.f) { cross.beepT += per; cross.env = 1.f; }
                cross.ph += 1000.f * isr; cross.ph -= (float)(int)cross.ph;
                float sq = cross.ph < 0.5f ? 1.f : -1.f;
                float y = cross.tone.bpNorm(sq) * cross.env * 0.05f;
                cross.env *= cross.green ? 0.9985f : 0.9992f;
                cross.spot.put(y, bus, n);
            }
            if (siren.on) {
                float pitch = siren.mv.pitch;
                for (int n = 0; n < kBlock; n++) {
                    siren.noteT += isr;
                    if (siren.noteT >= 0.6f) { siren.noteT -= 0.6f; siren.note ^= 1; }
                    float f = (siren.note ? 880.f : 660.f) * pitch;
                    siren.ph += f * isr; siren.ph -= (float)(int)siren.ph;
                    float p = siren.ph;
                    // a horn: a few odd harmonics, smoothed
                    float s = std::sin(kTwoPi * p) + 0.3f * std::sin(3.f * kTwoPi * p) + 0.12f * std::sin(5.f * kTwoPi * p);
                    siren.lp += 0.5f * (s - siren.lp);
                    siren.mv.put(siren.lp * 0.35f, bus, n);
                }
                if (siren.mv.crossed) bus.event[siren.mv.crossAt] = 1;
            }
        }
        if (variant == FOREST) {
            for (int n = 0; n < kBlock; n++) {
                if (wood.left > 0) {
                    wood.next -= isr;
                    if (wood.next <= 0.f) {
                        float a = wood.amp * (0.6f + 0.4f * wood.left / 18.f) * rng.range(0.85f, 1.f);
                        for (int k = 0; k < 2; k++) wood.zr[k] += (k ? 0.5f : 1.f) * a;
                        wood.click.fire(sr, 0.4f, 0.4f * a, 4000.f, false);
                        wood.left--;
                        wood.gap *= 0.985f; // quickening
                        wood.next += wood.gap;
                        if (wood.left == 0) bus.event[n] = 1;
                    }
                }
                float y = 0.f;
                for (int k = 0; k < 2; k++) {
                    float nr = (wood.zr[k] * wood.rr[k] - wood.zi[k] * wood.ri[k]) * wood.g[k];
                    float ni = (wood.zr[k] * wood.ri[k] + wood.zi[k] * wood.rr[k]) * wood.g[k];
                    wood.zr[k] = nr; wood.zi[k] = ni;
                    y += ni;
                }
                if (wood.click.e > 1e-4f) y += wood.click.step(rng);
                wood.spot.put(y * 0.5f, bus, n);
            }
        }
    }
};

} // namespace locus
