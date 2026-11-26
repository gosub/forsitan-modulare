// harmony.hpp - lusor's harmony layer: a chord for every place in the phrase
// where the style of writing lets one change. doc/design/lusor.md 4.2, 12.
//
// The chords are degrees, so the key is applied by whoever reads them. Which
// chords there are, how they follow each other and what a cadence is made of
// come from the style's Harmony (tables.hpp); the walk is the same for all:
// a first-order chain over the transition weights with three things on top:
//   - the cadence is written first, from the end: the last bar is the chord
//     the cadence lands on, the half bar before it the dominant (in a
//     harmony that has one), and the last free chord is weighted by how
//     readily it leads there;
//   - going straight back to the chord before last is discouraged, which is
//     the one piece of longer memory a hand-written table can carry (a
//     trained table would be of variable order, as the design says);
//   - the key mode is a weight on each chord's class, zero for anything
//     outside the scale in STRICT.
// The first bars are drawn from the phrase's material, the rest from the
// phrase itself, so an antecedent and its consequent open with the same
// chords and part ways towards their cadences.
//
// Two things only some harmonies have: a turnaround (the cadence bar's
// second half is a dominant leading into the next phrase), and a tonic
// pedal under a whole phrase.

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

// Units into chords with a start and a length.
inline void emitChords(const PhrasePlan& pl, const Writing& w, const int* ids, const int* inv, int N,
                       const ChordSpelling* sp, int pedal, std::vector<Chord>& out) {
    const int U = w.units;
    out.clear();
    for (int k = 0; k < N; ++k) {
        double on = pl.start + (double)((k / U) * pl.beatsPerBar) + w.unitOn[k % U];
        if (!out.empty() && out.back().id == ids[k] && out.back().bass == inv[k]) continue;
        Chord ch;
        ch.id = ids[k];
        ch.n = sp[ids[k]].n;
        for (int i = 0; i < 5; ++i) ch.semis[i] = sp[ids[k]].semis[i];
        ch.bass = inv[k];
        ch.pedal = pedal;
        ch.on = on;
        ch.dur = 0.0;
        if (!out.empty()) out.back().dur = on - out.back().on;
        out.push_back(ch);
    }
    if (!out.empty()) out.back().dur = pl.end() - out.back().on;
}

// FORM_LOOP: four chords, one a bar, the same four for every phrase of one
// material. A piece has two loops, one for its main idea and one for
// everything else. Outside STRICT one chord of a loop may be exchanged for
// its borrowed relative. Only the piece's last bar is moved: to the tonic.
inline void planLoop(const PhrasePlan& pl, const Params& p, const Writing& w, uint64_t seed,
                     const ChordSpelling* sp, int* ids) {
    Rng rng = stream(seed, L_HARMONY, 4242, 0);
    int a = rng.range(0, kSongLoopCount - 1);
    int b = (a + 1 + rng.range(0, kSongLoopCount - 2)) % kSongLoopCount;
    const int* loop = kSongLoops[p.scale == SCALE_MINOR ? 1 : 0][pl.material == 0 ? a : b];
    Rng own = stream(seed, L_HARMONY, (uint64_t)pl.material, 4243);
    double u = own.uniform();
    int at = own.range(0, 3);
    const int N = pl.bars * w.units;
    for (int k = 0; k < N; ++k) ids[k] = loop[(k / w.units) % 4];
    // The exchange: the dominant's place takes one, the subdominant's the other.
    if (u < 0.5 * classWeight(CC_BORROWED, p)) {
        for (int k = 0; k < N; ++k) {
            if ((k / w.units) % 4 != at) continue;
            if (ids[k] == S_V && sp[S_ALT_A].n > 0) ids[k] = S_ALT_A;
            else if (ids[k] == S_IV && sp[S_ALT_B].n > 0) ids[k] = S_ALT_B;
        }
    }
    if (pl.closing)
        for (int k = N - w.units; k < N; ++k) ids[k] = harmonyOf(w).tonic;
}

// FORM_BLUES: the twelve bars. Where this phrase stands in its chorus says
// which four it gets:
//   I  I  I  I     (the second bar on IV, half the time)
//   IV IV I  I
//   V  IV I  I-V   (the second half of the last bar leads into the next chorus)
// Outside STRICT the subdominant and the dominant are real dominant
// sevenths as often as KEY and CHROM allow, a diminished chord may lead
// from the subdominant home, and in minor the answer may open on the flat
// sixth.
inline void planBlues(const PhrasePlan& pl, const Params& p, const Writing& w, uint64_t seed,
                      const ChordSpelling* sp, int* ids) {
    Rng rng = stream(seed, L_HARMONY, 0x200000ull + (uint64_t)pl.period, 4300);
    const bool quick = rng.chance(0.5);
    const double dimDraw = rng.uniform(), sixDraw = rng.uniform();
    double draws[12];
    for (int i = 0; i < 12; ++i) draws[i] = rng.uniform();
    double real = 1.2 * classWeight(CC_BORROWED, p);
    if (real > 1.0) real = 1.0;
    static const int plain[3][4] = {{B_I, B_I, B_I, B_I}, {B_IV, B_IV, B_I, B_I}, {B_V, B_IV, B_I, B_I}};
    const int pos = pl.posInPeriod < 0 ? 0 : (pl.posInPeriod > 2 ? 2 : pl.posInPeriod);
    const int U = w.units;
    for (int k = 0; k < pl.bars * U; ++k) {
        const int b = (k / U) % 4;
        int id = plain[pos][b];
        if (pos == 0 && b == 1 && quick) id = B_IV;
        if (pos == 2 && b == 3 && !pl.closing && k % U >= (U + 1) / 2 && U > 1) id = B_V;
        const bool r = draws[4 * pos + b] < real;
        if (pos == 1 && b == 1 && dimDraw < 0.4 * real) id = B_DIM;
        else if (pos == 2 && b == 0 && sp[B_VI7].n > 0 && sixDraw < 0.5 * real) id = B_VI7;
        else if (pos == 2 && b == 1 && sp[B_VI7].n > 0 && sixDraw < 0.5 * real) id = B_V7;
        else if (id == B_IV && r) id = B_IV7;
        else if (id == B_V && r) id = B_V7;
        ids[k] = id;
    }
}

inline void planHarmony(const PhrasePlan& pl, const Params& p, const Writing& w,
                        uint64_t seed, std::vector<Chord>& out) {
    const Harmony& h = harmonyOf(w);
    const int* mode = keyScale(w, p);
    const int U = w.units;
    const int N = pl.bars * U;
    int ids[64], inv[64];
    bool fixed[64];
    for (int i = 0; i < N; ++i) {
        ids[i] = -1;
        inv[i] = 0;
        fixed[i] = false;
    }

    ChordSpelling sp[24];
    for (int c = 0; c < h.count; ++c) sp[c] = harmonySpelling(h, c, p.scale, mode);

    if (w.form == FORM_BLUES) {
        planBlues(pl, p, w, seed, sp, ids);
        emitChords(pl, w, ids, inv, N, sp, -1, out);
        return;
    }
    if (w.form == FORM_LOOP) {
        planLoop(pl, p, w, seed, sp, ids);
        emitChords(pl, w, ids, inv, N, sp, -1, out);
        return;
    }

    Rng head = stream(seed, L_HARMONY, (uint64_t)pl.material, 0);
    Rng tail = stream(seed, L_HARMONY, 0x100000ull + (uint64_t)pl.index, 1);
    const double temp = temperatureOf(p.variation);

    // The cadence, from the end.
    int last = pl.cadence == CAD_HALF ? h.halfFinal : (pl.cadence == CAD_DECEPTIVE ? h.deceptive : h.tonic);
    for (int u = 0; u < U; ++u) {
        ids[N - U + u] = last;
        fixed[N - U + u] = true;
    }
    bool seventh = tail.chance(0.55);
    // Outside STRICT a harmony may put another chord where the dominant
    // stands: the tritone substitute, the altered dominant.
    int dom = h.dominant, dom7 = h.dominant7, turn = h.turnaround;
    if (h.altDominant[0] >= 0) {
        double a = tail.uniform(), b = tail.uniform();
        for (int k = 0; k < 2; ++k) {
            int alt = h.altDominant[k];
            double share = 0.3 * classWeight(sp[alt].cls, p);
            if (share > 0.4) share = 0.4;
            if (a >= k * 0.4 && a < k * 0.4 + share) dom = dom7 = alt;
            if (b >= k * 0.4 && b < k * 0.4 + share) turn = alt;
        }
    }
    if (pl.cadence != CAD_HALF && h.functional) {
        int first = N - 2 * U + U / 2;
        for (int k = first; k < N - U; ++k) {
            // With a chord on every beat the seventh arrives on the last one.
            bool lastUnit = k == N - U - 1;
            ids[k] = (seventh && (lastUnit || U <= 2)) ? dom7 : dom;
            fixed[k] = true;
        }
    }
    // A harmony that always prepares its dominant (ii before V) gets that
    // chord in the place before it, when the phrase has the room.
    if (h.predominant >= 0) {
        int at = pl.cadence == CAD_HALF ? N - U - 1 : N - 2 * U + U / 2 - 1;
        if (at >= 1 && !fixed[at]) {
            ids[at] = h.predominant;
            fixed[at] = true;
        }
    }
    // The turnaround: the phrase has landed, and the second half of its last
    // bar already leads into the next one. Not at the end of the piece, and
    // not after a half cadence, which is on the dominant as it is.
    if (turn >= 0 && U >= 2 && !pl.closing && pl.cadence != CAD_HALF)
        for (int k = N - U + U / 2; k < N; ++k) ids[k] = turn;

    // The opening chord.
    {
        double ow[3] = {2, 2, 1};
        int o = head.pick(ow, 3, temp);
        ids[0] = (pl.offTonic && o >= 0) ? h.offTonic[o] : h.tonic;
        fixed[0] = true;
    }

    // One chord a bar and two bars: the opening would stand right before the
    // chord the cadence lands on. If they are the same chord nothing would
    // move at all, so the phrase opens on the chord that leads there.
    if (N - U - 1 == 0 && ids[0] == last) ids[0] = h.fallback != last ? h.fallback : h.dominant;

    for (int k = 1; k < N; ++k) {
        if (fixed[k]) continue;
        Rng& rng = (k / U < pl.headBars) ? head : tail;
        int prev = ids[k - 1];
        int before = k >= 2 ? ids[k - 2] : -1;
        int target = (k + 1 < N && fixed[k + 1]) ? ids[k + 1] : -1;

        // Hold the chord, or move.
        bool barStart = (k % U) == 0;
        double holdP = barStart ? (pl.bars >= h.barHoldMinBars ? h.barHold : 0.0) : w.holdProb;
        if (target >= 0 && (prev == target || harmonyTrans(h, prev, target) <= 0.0)) holdP = 0.0;
        bool hold = rng.chance(holdP);

        double cw[24];
        for (int c = 0; c < h.count; ++c) {
            double x = sp[c].n > 0 ? harmonyTrans(h, prev, c) * classWeight(sp[c].cls, p) : 0.0;
            if (c == before) x *= 0.45;
            if (target >= 0) x *= harmonyTrans(h, c, target);
            cw[c] = x;
        }
        int c = rng.pick(cw, h.count, temp);
        bool invert = rng.chance(w.invProb);

        if (hold) {
            ids[k] = prev;
            inv[k] = inv[k - 1];
            continue;
        }
        // Nothing leads from here to the cadence: the harmony's fallback
        // (the subdominant, in the common-practice table) always does.
        if (c < 0)
            c = (target >= 0 && harmonyTrans(h, prev, target) > 0.0 && prev != target) ? prev : h.fallback;
        ids[k] = c;
        bool mayInvert = (h.invertMask >> c) & 1u;
        // The diminished triad and the flat second go in first inversion, as
        // they are written.
        if ((h.firstInvMask >> c) & 1u) inv[k] = 1;
        else inv[k] = (invert && mayInvert) ? 1 : 0;
    }

    // A pedal point: the whole phrase over the tonic in the bass.
    int pedal = -1;
    if (h.pedalProb > 0.f && head.chance(h.pedalProb)) pedal = 0;

    emitChords(pl, w, ids, inv, N, sp, pedal, out);
}

} // namespace lusor
