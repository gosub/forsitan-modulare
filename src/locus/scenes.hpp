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
// A layer can sit further off than its engine would alone: each has a Space
// of its own whose depth multiplies every distance it places.
// And every layer's level wanders slowly by DRIFT (P4), so the place breathes
// over minutes; in Storm, DRIFT is also how far the storm comes and goes:
// rain and thunder swell and pass over several minutes.
//
// Added here, as no engine has them:
//   siren      an emergency vehicle going by now and then: Traffic's own
//              (Traffic::emergency), a car under a two-tone siren, faster
//              than the rest, from far off, with its street echo
//   woodpecker a drumming: fifteen to twenty knocks on a dead branch in under
//              a second, quickening a little and fading, from one tree, now
//              and then
// The scenes:
//   Urban         street traffic, people walking past on the pavement,
//                 sparrows, a siren now and then, a jet high over
//   Countryside   wind in the grass and in a tree some way off, cicadas, a
//                 few crickets, a bee passing now and then, a blackbird
//   Summer night  in the country: a campfire, crickets and further off tree
//                 crickets, a pond of frogs and a tawny owl some way off, a
//                 warm breeze
//   Storm         rain on leaves, gusting wind through the trees, thunder
//   Rainy city    rain on the road, wet traffic, steps on the wet pavement
//                 and now and then in a puddle, gutters dripping
//   Seaside       waves on sand, gulls, the wind off the sea, now and then
//                 someone walking on the sand well down the beach
//   Forest        leaves, many birds, a stream down the slope, a woodpecker
#pragma once

#include "engine.hpp"
#include "mover.hpp"
#include "rain.hpp"
#include "water.hpp"
#include "surf.hpp"
#include "wind.hpp"
#include "foliage.hpp"
#include "fire.hpp"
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
        static const float t[kScenes] = {0.9f, 1.4f, 1.75f, 0.72f, 1.3f, 0.85f, 1.6f};
        return t[variant];
    }

    enum Role { FORE, BED, EVENT, WIND };
    enum Who { RAIN, WATER, SURF, WINDE, FOLIAGE, THUNDER, BIRDS, INSECTS, INSECTS2, BUZZ, FROGS, TRAFFIC, AIRCRAFT, FOOTSTEPS, FIRE, kWho };
    enum { kLayers = 7 };

    struct LayerDef {
        int who;
        const char* variant;   // by name, "" for none
        float amount, p[4];
        float gain;
        int role;
        float span;            // how far the role's knob moves AMOUNT
        float depth;           // how much further off than the engine on its own (0 = 1)
    };
    struct Layer {
        Engine* e = nullptr;
        LayerDef d;
        Walk drift;
        Space sp;              // the layer's own space: its depth
        bool on = false;
    };
    // run an engine call with the layer's own space
    struct UseSpace {
        Context& c; Space* old;
        UseSpace(Context& ctx, Layer& L) : c(ctx), old(ctx.space) {
            L.sp.sr = old->sr;
            c.space = &L.sp;
        }
        ~UseSpace() { c.space = old; }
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
        inst[FIRE] = new Fire;
    }
    ~Scenes() override { for (int i = 0; i < kWho; i++) delete inst[i]; }

    static int def(int scene, const LayerDef** out) {
        #define L(...) LayerDef{__VA_ARGS__}
        static const LayerDef urban[] = {
            L(TRAFFIC, "Urban street", 0.45f, {0.5f, 0.5f, 0.f, 0.5f}, 0.8f, FORE, 0.6f, 0.f),
            L(FOOTSTEPS, "Pavement", 0.5f, {0.6f, 0.45f, 0.4f, 0.4f}, 0.35f, FORE, 0.6f, 1.6f),
            L(BIRDS, "House sparrow", 0.25f, {0.5f, 0.5f, 0.5f, 0.5f}, 0.25f, BED, 0.f, 0.f),
            L(AIRCRAFT, "Jet", 0.15f, {0.8f, 0.5f, 0.5f, 0.5f}, 0.35f, EVENT, 0.3f, 0.f),
        };
        static const LayerDef country[] = {
            L(WINDE, "Open", 0.3f, {0.5f, 0.3f, 0.2f, 0.5f}, 0.45f, WIND, 0.5f, 0.f),
            L(FOLIAGE, "Grass", 0.35f, {0.5f, 0.5f, 0.5f, 0.5f}, 0.3f, WIND, 0.5f, 0.f),
            L(INSECTS, "Cicada", 0.4f, {0.6f, 0.5f, 0.5f, 0.5f}, 0.55f, FORE, 0.5f, 0.f),
            L(INSECTS2, "Field cricket", 0.2f, {0.6f, 0.5f, 0.5f, 0.5f}, 0.25f, BED, 0.f, 0.f),
            L(BUZZ, "Bee", 0.1f, {0.5f, 0.5f, 0.5f, 0.5f}, 0.5f, EVENT, 0.2f, 0.f),
            L(BIRDS, "Blackbird", 0.12f, {0.5f, 0.5f, 0.5f, 0.5f}, 0.35f, FORE, 0.2f, 0.f),
        };
        static const LayerDef night[] = {
            L(FIRE, "Wood", 0.3f, {0.5f, 0.5f, 0.5f, 0.5f}, 0.5f, FORE, 0.15f, 0.f),
            L(INSECTS, "Field cricket", 0.55f, {0.4f, 0.5f, 0.5f, 0.5f}, 0.4f, FORE, 0.5f, 2.5f),
            L(INSECTS2, "Tree cricket", 0.4f, {0.4f, 0.5f, 0.5f, 0.5f}, 0.35f, BED, 0.f, 4.f),
            L(FROGS, "Pond", 0.35f, {0.5f, 0.5f, 0.5f, 0.5f}, 0.33f, FORE, 0.4f, 4.f),
            L(BIRDS, "Tawny owl", 0.15f, {0.5f, 0.5f, 0.5f, 0.5f}, 0.4f, EVENT, 0.2f, 4.f),
            L(WINDE, "Warm", 0.15f, {0.4f, 0.2f, 0.1f, 0.5f}, 0.3f, WIND, 0.4f, 0.f),
        };
        static const LayerDef storm[] = {
            L(RAIN, "Leaves", 0.6f, {0.5f, 0.6f, 0.5f, 0.6f}, 0.8f, FORE, 0.4f, 0.f),
            L(WINDE, "Open", 0.6f, {0.7f, 0.5f, 0.3f, 0.5f}, 0.55f, WIND, 0.4f, 0.f),
            L(FOLIAGE, "Leaves", 0.6f, {0.6f, 0.5f, 0.5f, 0.7f}, 0.35f, WIND, 0.4f, 0.f),
            L(THUNDER, "", 0.4f, {0.5f, 0.5f, 0.5f, 0.5f}, 0.53f, EVENT, 0.4f, 0.f),
        };
        static const LayerDef raincity[] = {
            L(RAIN, "Asphalt", 0.5f, {0.5f, 0.5f, 0.5f, 0.3f}, 0.75f, BED, 0.f, 0.f),
            L(TRAFFIC, "Urban street", 0.35f, {0.5f, 0.5f, 1.f, 0.5f}, 0.33f, FORE, 0.5f, 0.f),
            L(FOOTSTEPS, "Wet pavement", 0.35f, {0.5f, 0.5f, 0.5f, 0.5f}, 0.3f, FORE, 0.5f, 0.f),
            L(WATER, "Drip", 0.4f, {0.5f, 0.5f, 0.5f, 0.5f}, 0.35f, BED, 0.f, 0.f),
        };
        static const LayerDef seaside[] = {
            L(SURF, "Sand", 0.5f, {0.5f, 0.5f, 0.5f, 0.5f}, 0.9f, FORE, 0.4f, 0.f),
            L(BIRDS, "Common gull", 0.3f, {0.5f, 0.5f, 0.5f, 0.5f}, 0.35f, EVENT, 0.4f, 0.f),
            L(WINDE, "Open", 0.35f, {0.5f, 0.3f, 0.2f, 0.5f}, 0.4f, WIND, 0.5f, 0.f),
            L(FOOTSTEPS, "Sand", 0.04f, {0.4f, 0.5f, 0.5f, 0.5f}, 0.45f, EVENT, 0.1f, 3.f),
        };
        static const LayerDef forest[] = {
            L(FOLIAGE, "Leaves", 0.4f, {0.5f, 0.5f, 0.5f, 0.5f}, 0.45f, WIND, 0.5f, 0.f),
            L(BIRDS, "Mix", 0.4f, {0.5f, 0.6f, 0.5f, 0.5f}, 0.55f, FORE, 0.5f, 0.f),
            L(WATER, "Stream", 0.3f, {0.5f, 0.5f, 0.5f, 0.5f}, 0.22f, BED, 0.f, 0.f),
            L(WINDE, "Open", 0.2f, {0.4f, 0.2f, 0.1f, 0.5f}, 0.3f, WIND, 0.4f, 0.f),
        };
        #undef L
        static const LayerDef* all[kScenes] = {urban, country, night, storm, raincity, seaside, forest};
        static const int n[kScenes] = {4, 6, 6, 4, 4, 4, 4};
        *out = all[scene];
        return n[scene];
    }

    static int variantOf(const Engine* e, const char* name) {
        for (int v = 0; v < e->variantCount(); v++)
            if (!std::strcmp(e->variantName(v), name)) return v;
        return 0;
    }

    // ---- the siren: when the next emergency vehicle is sent ------------
    float sirenTimer = 60.f;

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
            L.sp.depth = L.d.depth > 0.f ? L.d.depth : 1.f;
            UseSpace us(ctx, L);
            L.e->reset(ctx, L.d.variant[0] ? variantOf(L.e, L.d.variant) : 0);
            L.drift.x = rng.gauss() * 0.5f;
            L.drift.tau = rng.range(20.f, 40.f);
        }
        arc = rng.range(0.2f, 0.4f);
        // the first siren within a minute or two
        sirenTimer = rng.range(20.f, 90.f);
        // Summer night: the road is far across the fields
        // Seaside: someone walking on the sand, well down the beach
        static_cast<Footsteps*>(inst[FOOTSTEPS])->farther = variant == SEASIDE ? 3.f : 1.f;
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
            UseSpace us(ctx, L);
            L.e->control(ctx, lc);
        }
        // the siren and the woodpecker: their own timers
        if (variant == URBAN) {
            sirenTimer -= dt;
            if (sirenTimer <= 0.f) {
                static_cast<Traffic*>(inst[TRAFFIC])->emergency(ctx);
                // the next: EVENTS from about every five minutes to every
                // forty seconds
                sirenTimer = 40.f + rng.expo(expmap(events, 260.f, 20.f));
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

    void process(Context& ctx, Bus& bus) override {
        Rng& rng = *ctx.rng;
        float sr = ctx.sr, isr = 1.f / sr;
        float bedGain = expmap(bed, 0.25f, 2.f);
        for (int i = 0; i < nLayers; i++) {
            Layer& L = layer[i];
            tmp.clear();
            {
                UseSpace us(ctx, L);
                L.e->process(ctx, tmp);
            }
            float g = L.d.gain * L.e->trim() * std::exp(drift * 0.6f * L.drift.x);
            if (L.d.role == BED) g *= bedGain;
            for (int n = 0; n < kBlock; n++) {
                bus.l[n] += tmp.l[n] * g;
                bus.r[n] += tmp.r[n] * g;
                if (L.d.role != BED && tmp.event[n]) bus.event[n] = 1;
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
