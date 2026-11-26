// harmony.hpp - lusor's harmony layer: a chord for every place in the phrase
// where the style of writing lets one change. doc/design/lusor.md 4.2.
//
// The chords are degrees, so the key is applied by whoever reads them. The
// walk is a first-order chain over kTrans with three things on top:
//   - the cadence is written first, from the end: the last bar is the chord
//     the cadence lands on, the half bar before it the dominant, and the
//     last free chord is weighted by how readily it leads there;
//   - going straight back to the chord before last is discouraged, which is
//     the one piece of longer memory a hand-written table can carry (a
//     trained table would be of variable order, as the design says);
//   - the key mode is a weight on each chord's class, zero for anything
//     outside the scale in STRICT.
// The first bars are drawn from the phrase's material, the rest from the
// phrase itself, so an antecedent and its consequent open with the same
// chords and part ways towards their cadences.

#pragma once

#include "rng.hpp"
#include "score.hpp"
#include "tables.hpp"

#include <vector>

namespace lusor {

// How much a chord of a given class is allowed in each key mode.
inline double classWeight(int cls, const Params& p) {
    if (cls == CC_DIATONIC) return 1.0;
    double c = clamp01(p.chromaticism);
    if (p.keyMode == KEY_STRICT) return 0.0;
    if (p.keyMode == KEY_HARMONIC) return cls == CC_SECONDARY ? 1.6 * c : 0.9 * c;
    return cls == CC_SECONDARY ? 0.4 + 1.6 * c : 0.4 + 1.4 * c;
}

inline void planHarmony(const PhrasePlan& pl, const Params& p, const Writing& w,
                        uint64_t seed, std::vector<Chord>& out) {
    const int U = w.units;
    const int N = pl.bars * U;
    int ids[64], inv[64];
    bool fixed[64];
    for (int i = 0; i < N; ++i) {
        ids[i] = -1;
        inv[i] = 0;
        fixed[i] = false;
    }

    Rng head = stream(seed, L_HARMONY, (uint64_t)pl.material, 0);
    Rng tail = stream(seed, L_HARMONY, 0x100000ull + (uint64_t)pl.index, 1);
    const double temp = temperatureOf(p.variation);

    // The cadence, from the end.
    int last = pl.cadence == CAD_HALF ? C_V : (pl.cadence == CAD_DECEPTIVE ? C_VI : C_I);
    for (int u = 0; u < U; ++u) {
        ids[N - U + u] = last;
        fixed[N - U + u] = true;
    }
    bool seventh = tail.chance(0.55);
    if (pl.cadence != CAD_HALF) {
        int first = N - 2 * U + U / 2;
        for (int k = first; k < N - U; ++k) {
            // With a chord on every beat the seventh arrives on the last one.
            bool lastUnit = k == N - U - 1;
            ids[k] = (seventh && (lastUnit || U <= 2)) ? C_V7 : C_V;
            fixed[k] = true;
        }
    }

    // The opening chord.
    {
        static const int offs[3] = {C_VI, C_IV, C_II};
        double ow[3] = {2, 2, 1};
        int o = head.pick(ow, 3, temp);
        ids[0] = (pl.offTonic && o >= 0) ? offs[o] : C_I;
        fixed[0] = true;
    }

    for (int k = 1; k < N; ++k) {
        if (fixed[k]) continue;
        Rng& rng = (k / U < pl.headBars) ? head : tail;
        int prev = ids[k - 1];
        int before = k >= 2 ? ids[k - 2] : -1;
        int target = (k + 1 < N && fixed[k + 1]) ? ids[k + 1] : -1;

        // Hold the chord, or move.
        bool barStart = (k % U) == 0;
        double holdP = barStart ? (pl.bars >= 4 ? 0.12 : 0.0) : w.holdProb;
        if (target >= 0 && (prev == target || kTrans[prev][target] <= 0.f)) holdP = 0.0;
        bool hold = rng.chance(holdP);

        double cw[C_COUNT];
        for (int c = 0; c < C_COUNT; ++c) {
            const ChordSpelling& sp = spelling(c, p.scale);
            double x = sp.n > 0 ? kTrans[prev][c] * classWeight(sp.cls, p) : 0.0;
            if (c == before) x *= 0.45;
            if (target >= 0) x *= kTrans[c][target];
            cw[c] = x;
        }
        int c = rng.pick(cw, C_COUNT, temp);
        bool invert = rng.chance(w.invProb);

        if (hold) {
            ids[k] = prev;
            inv[k] = inv[k - 1];
            continue;
        }
        // Nothing leads from here to the cadence: the subdominant always does.
        if (c < 0) c = (target >= 0 && kTrans[prev][target] > 0.f && prev != target) ? prev : C_IV;
        ids[k] = c;
        bool mayInvert = c == C_I || c == C_II || c == C_IV || c == C_V;
        // The diminished triad and the flat second go in first inversion, as
        // they are written.
        if (c == C_VII || c == C_FLAT_II) inv[k] = 1;
        else inv[k] = (invert && mayInvert) ? 1 : 0;
    }

    // Units into chords with a start and a length.
    out.clear();
    for (int k = 0; k < N; ++k) {
        double on = pl.start + (double)((k / U) * pl.beatsPerBar) + w.unitOn[k % U];
        if (!out.empty() && out.back().id == ids[k] && out.back().bass == inv[k]) continue;
        const ChordSpelling& sp = spelling(ids[k], p.scale);
        Chord ch;
        ch.id = ids[k];
        ch.n = sp.n;
        for (int i = 0; i < 4; ++i) ch.semis[i] = sp.semis[i];
        ch.bass = inv[k];
        ch.on = on;
        ch.dur = 0.0;
        if (!out.empty()) out.back().dur = on - out.back().on;
        out.push_back(ch);
    }
    if (!out.empty()) out.back().dur = pl.end() - out.back().on;
}

} // namespace lusor
