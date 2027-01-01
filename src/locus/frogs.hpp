// locus - Frogs, a chorus of callers from Bill Schottstaedt's animals.scm.
//
// Every call is his CLM rendering, built from sonograms, read by
// tools/locus/gen_birds.py into src/locus/birds_data.hpp. It is voiced by
// Andy Farnell's frog (the "frog" and "frog2" patches in the insects
// collection of Designing Sound, insectsall.pd), through the breakpoint
// voice of Birds in its frog form (see birds.hpp): a narrow one-sided pulse
// train, 1 / (1 + (42 wrap(phi))^2), at the call's pitch envelope, into
// three vcf~ formants (Q 60 at full level, Q 80 and Q 40 at 0.45, as in
// frog.pd) and hip~ 10. The vocal sac is the resonator: the formants sit on
// the call's three strongest partials at its mean pitch and stay there
// while the pulse rate moves, so the harmonics sweep through them, which is
// how Farnell's croak works. The rest of the call data drives it as before:
// the amplitude envelope, the pulse gate (the toad's trill), FM on the
// pulse rate (the peeper), random segments on pitch and level, and the
// bullfrog's formant band in place of its second formant.
//   Spring peeper    a rising whistle at 2.4-3 kHz, about once a second
//   Green tree frog  a nasal quonk, pulsed at its 277 Hz pitch
//   American toad    a long musical trill, 22 pulses a second for seconds
//   Bullfrog         the deep jug-o-rum, a few in a row, then a long pause
//   Chorus frog      the two-part ribbit
// and three European frogs, written in birds_eu.json (animals.scm has none)
// after recordings and voiced by the croak in birds.hpp, a tone in two bands
// shaken by uneven pulses:
//   Green frog       the pond's cra-cra: rough pulsed croaks in runs, each
//                    opened by a hard "k", and now and then the "k" alone
//   European tree frog  fast loud series of short raps
//   Common toad      a short clear quep, one a second, a few in a row
//   Pond             the three European frogs; Count adds them in turn
//
// Each frog is a call cycle (a phase): a call starts when it wraps. Frogs
// call in bouts and rest between them (Activity). Sync couples the cycles of
// frogs of one species through their mean field (Kuramoto, as Insects does):
// at 0.5 they are independent; above it they pull into step and call
// together; below it the coupling is repulsive and they spread out and take
// turns, the alternation real choruses of peepers and tree frogs show.
// Response is contagion: a call can wake a resting neighbour of its kind,
// who joins a moment later, so choruses swell and fade together.
#pragma once

#include "engine.hpp"
#include "gens.hpp"
#include "birds.hpp"

namespace locus {

struct Frogs : Engine {
    const char* name() const override { return "Frogs"; }
    const char* family() const override { return "Animals"; }
    const char* amountLabel() const override { return "count"; }
    const char* paramLabel(int i) const override {
        static const char* l[4] = {"activity", "sync", "pitch", "response"};
        return l[i];
    }
    enum { kVariants = birdsdata::kFrogCount + 1 };
    int variantCount() const override { return kVariants; }
    const char* variantName(int v) const override {
        return v < birdsdata::kFrogCount ? birdsdata::kSpecies[birdsdata::kFrogFirst + v].name : "Pond";
    }
    float trim() const override {
        static const float t[kVariants] = {5.6f, 4.39f, 6.4f, 6.17f, 10.2f, 0.42f, 0.85f, 3.0f, 0.67f};
        return t[variant];
    }

    enum { kMax = 32 };
    struct Frog {
        BirdsSinger s;
        float theta = 0.f;     // call cycle, 0..1
        float omega = 1.f;     // own rate relative to the species', fixed at birth
        float pitch = 1.f;     // own pitch, fixed at birth
    };
    Frog frog[kMax];
    const float* sine = BirdsSine::table();
    int variant = 0;
    int count = 8;
    float restMul = 1.f, boutMul = 1.f, rateMul = 1.f, coupling = 0.f, pitchMul = 1.f, response = 0.5f;
    // the mean field per species
    float meanC[birdsdata::SPECIES_COUNT], meanS[birdsdata::SPECIES_COUNT];
    // in step, frogs of a kind call the same phrase: what the last one began,
    // and how long ago
    int lastPh[birdsdata::SPECIES_COUNT];
    float lastAge[birdsdata::SPECIES_COUNT];

    bool pond() const { return variant == birdsdata::kFrogCount; }
    int speciesOf(int i) const {
        return pond() ? birdsdata::kPond[i % birdsdata::kPondCount] : birdsdata::kFrogFirst + variant;
    }
    // calls per second of a species: one call and the mean gap after it
    static float callRate(const birdsdata::Species& sp) {
        return 1.f / (sp.songDur + 0.5f * (sp.gapMin + sp.gapMax));
    }

    void reset(Context& ctx, int var) override {
        variant = var;
        Rng& rng = *ctx.rng;
        for (int i = 0; i < kMax; i++) {
            Frog& f = frog[i];
            f.s.reset();
            f.s.voice.frog = true;
            f.s.species = speciesOf(i);
            f.s.az = rng.bi();
            f.s.dist = rng.range(0.4f, 2.f);
            f.s.level = rng.range(0.5f, 1.f);
            f.s.thin = i == 0 ? 0.f : rng.uni();
            f.theta = rng.uni();
            f.omega = rng.range(0.9f, 1.1f);
            f.pitch = rng.range(0.95f, 1.05f);
            const birdsdata::Species& sp = birdsdata::kSpecies[f.s.species];
            // a pond at night: most are already calling
            if (i == 0 || rng.chance(0.7f)) {
                f.s.resting = false;
                f.s.boutLeft = 1 + rng.below(std::max(1, sp.boutMax));
            } else {
                f.s.timer = rng.range(1.f, 10.f);
            }
            f.s.phrase = sp.phraseAt;
            // and the first calls within a second, even a slow toad
            if (i == 0) f.theta = 1.f - std::min(0.9f, rng.range(0.2f, 1.f) * callRate(sp));
        }
        for (int k = 0; k < birdsdata::SPECIES_COUNT; k++) { meanC[k] = meanS[k] = 0.f; lastPh[k] = 0; lastAge[k] = 1e6f; }
    }

    void control(Context& ctx, const Controls& c) override {
        using namespace birdsdata;
        int cap = ctx.cap(kMax);
        count = std::min(cap, 1 + (int)(c.amount * c.amount * (kMax - 1) + 0.5f));
        restMul = expmap(c.p[0], 4.f, 0.25f);
        boutMul = expmap(c.p[0], 0.5f, 2.f);
        rateMul = expmap(c.p[0], 0.8f, 1.25f);
        // -1..1 around the middle, squared with its sign so the middle is wide
        float k = (c.p[1] - 0.5f) * 2.f;
        coupling = k * std::fabs(k) * 2.5f;
        float step = std::max(0.f, k); // how closely they keep to one another
        pitchMul = expmap(c.p[2], 0.7f, 1.4f);
        response = c.p[3];
        Space& sp = *ctx.space;
        float dt = kBlock / ctx.sr;
        Rng& rng = *ctx.rng;

        float sc[SPECIES_COUNT], ss[SPECIES_COUNT];
        int n[SPECIES_COUNT];
        for (int s = 0; s < SPECIES_COUNT; s++) { sc[s] = ss[s] = 0.f; n[s] = 0; }
        for (int i = 0; i < count; i++) {
            Frog& f = frog[i];
            if (f.s.resting) continue;
            sc[f.s.species] += std::cos(kTwoPi * f.theta);
            ss[f.s.species] += std::sin(kTwoPi * f.theta);
            n[f.s.species]++;
        }
        for (int s = 0; s < SPECIES_COUNT; s++) {
            lastAge[s] += dt;
            meanC[s] = n[s] ? sc[s] / n[s] : 0.f;
            meanS[s] = n[s] ? ss[s] / n[s] : 0.f;
        }

        for (int i = 0; i < kMax; i++) {
            Frog& f = frog[i];
            BirdsSinger& b = f.s;
            if (i >= count && !b.singing && !b.voice.on) continue;
            b.spot.update(sp, b.az, b.dist);
            if (i >= count) continue;
            const Species& S = kSpecies[b.species];
            if (b.thin >= S.density) { b.resting = true; continue; }
            // the call cycle, pulled by the others of its kind
            float base = callRate(S) * rateMul;
            float th = kTwoPi * f.theta;
            float pull = coupling * base * (meanS[b.species] * std::cos(th) - meanC[b.species] * std::sin(th));
            f.theta += std::max(0.f, base * (1.f + (f.omega - 1.f) * (1.f - 0.7f * step)) + pull) * dt;
            bool wrap = f.theta >= 1.f;
            if (wrap) f.theta -= (float)(int)f.theta;
            if (b.resting) {
                b.timer -= dt;
                if (b.timer <= 0.f) {
                    b.resting = false;
                    b.boutLeft = std::max(1, (int)(rng.range((float)S.boutMin, (float)S.boutMax + 1.f) * boutMul));
                }
                continue;
            }
            if (!wrap || b.singing) continue;
            // a call: the species' phrases drawn by weight
            int ph = 0;
            if (S.phraseN > 1) {
                float total = 0.f;
                for (int k = 0; k < S.phraseN; k++) total += kPhrases[S.phraseAt + k].weight;
                float u = rng.uni() * total;
                for (ph = 0; ph < S.phraseN - 1; ph++) {
                    u -= kPhrases[S.phraseAt + ph].weight;
                    if (u <= 0.f) break;
                }
            }
            if (step > 0.f && rng.chance(step) && lastAge[b.species] < 0.6f) ph = lastPh[b.species];
            lastPh[b.species] = ph;
            lastAge[b.species] = 0.f;
            b.begin(S.phraseAt + ph, 1.f + S.stretch * (1.f - 0.85f * step) * rng.bi(), f.pitch * pitchMul);
            b.pendingEvent = true;
            if (--b.boutLeft <= 0) {
                b.resting = true;
                b.timer = rng.expo(S.rest * restMul);
            }
            // contagion: a resting neighbour of the same kind joins in
            if (count > 1 && rng.chance(response * 0.5f)) {
                int j = rng.below(count);
                Frog& o = frog[j];
                if (j != i && o.s.resting && o.s.species == b.species && o.s.thin < S.density) {
                    o.s.resting = false;
                    o.s.boutLeft = std::max(1, (int)(rng.range((float)S.boutMin, (float)S.boutMax + 1.f) * boutMul));
                    // its next call a moment after this one
                    float d = rng.range(0.15f, 0.5f);
                    o.theta = 1.f - std::min(0.95f, d * callRate(S) * rateMul);
                }
            }
        }
    }

    void process(Context& ctx, Bus& bus) override {
        float sr = ctx.sr;
        Rng& rng = *ctx.rng;
        for (int i = 0; i < kMax; i++) {
            BirdsSinger& b = frog[i].s;
            if (b.pendingEvent) { bus.event[0] = 1; b.pendingEvent = false; }
            if (!b.singing && !b.voice.on) continue;
            float lv = b.level * birdsdata::kSpecies[b.species].level;
            for (int n = 0; n < kBlock; n++) {
                bool ended = false;
                float y = b.tick(sr, sine, rng, ended);
                b.spot.put(y * lv, bus, n);
            }
        }
    }
};

} // namespace locus
