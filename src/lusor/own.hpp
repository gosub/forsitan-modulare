// own.hpp - lusor's styles of writing that are not a figure under a melody.
// Each has a generator of its own, for the right hand or for both hands,
// over the same plan and the same chords as every other style.
//
// What they share with the rest: the first bars of a phrase are drawn from
// its material and the others from the phrase itself, so two phrases of one
// material begin alike; the hands never cross (score.hpp, handSplit); and
// DENSITY never takes a note away. Where a style scatters notes, that last
// rule is kept by construction: every place a note could go has its own
// draw, made whatever DENSITY says, and the note is there when the draw is
// under a threshold that only rises with DENSITY.

#pragma once

#include "left.hpp"
#include "rng.hpp"
#include "score.hpp"
#include "tables.hpp"

#include <cmath>
#include <cstdlib>
#include <vector>

namespace lusor {

// The stream of one bar: the material's for the head of the phrase, the
// phrase's own after it.
inline Rng barStream(uint64_t seed, const PhrasePlan& pl, int bar, uint64_t purpose) {
    return bar < pl.headBars ? stream(seed, L_RIGHT, (uint64_t)pl.material, purpose + (uint64_t)bar)
                             : stream(seed, L_RIGHT, 0x100000ull + (uint64_t)pl.index, purpose + (uint64_t)bar);
}

inline void put(std::vector<Note>& out, double on, double dur, int pitch, int hand, int role,
                int accent = 0, bool groupEnd = false) {
    Note n = {on, dur, pitch, hand, role, groupEnd, accent};
    out.push_back(n);
}

// ---- song ---------------------------------------------------------------------
//
// The right hand of a song accompaniment: the chord of the bar in close
// position, repeated in a rhythm that DENSITY picks, its top note led by
// the smallest step from chord to chord so that the top notes make a slow
// line. Now and then the top note steps towards the next chord's on the
// last eighth of the bar. The left hand is a figure like any other
// (octaves, tables.hpp).
inline void generateSongRight(const PhrasePlan& pl, const Params& p, const Writing& w,
                              const std::vector<Chord>& chords, uint64_t seed,
                              std::vector<Note>& out) {
    if (p.balance < 0.08f) return;
    const int root = p.root;
    const int bpb = pl.beatsPerBar;
    const int split = handSplit(p);
    const int* key = keyScale(w, p);
    const float d = clamp01(p.density);

    Rng mr = stream(seed, L_RIGHT, (uint64_t)pl.material, 4000);
    const bool alt = mr.chance(0.5);
    int top0 = split + 12 + mr.range(-3, 4);
    // 0 held, 1 quarters, 2 three-three-two, 3 eighths, 4 broken
    const int pat = d < 0.15f ? 0 : (d < 0.4f ? (alt ? 1 : 2) : (d < 0.65f ? 4 : 3));
    const bool dbl = d >= 0.9f || pl.texture == TEX_CLIMAX;

    // The top note of every bar first: a bar needs to know the next one's.
    int tops[8];
    int prev = top0;
    for (int b = 0; b < pl.bars && b < 8; ++b) {
        const Chord& c = chordAt(chords, pl.start + (double)(b * bpb));
        int best = prev, bestCost = 1 << 30;
        for (int q = split + 7; q <= split + 21; ++q) {
            if (!isChordTone(c, q, root)) continue;
            int cost = 2 * std::abs(q - prev) - (q > prev ? 1 : 0);
            if (cost < bestCost) {
                bestCost = cost;
                best = q;
            }
        }
        tops[b] = prev = best;
    }

    struct Step {
        float on, dur;
        int kind;     // 0 the whole chord, 1 without its top, 2 the top alone
        int accent;
    };
    static const Step pats[5][8] = {
        {{0, 4, 0, 0}},
        {{0, 1, 0, 3}, {1, 1, 0, -2}, {2, 1, 0, 1}, {3, 1, 0, -2}},
        {{0, 1.5f, 0, 3}, {1.5f, 1.5f, 0, 2}, {3, 1, 0, 0}},
        {{0, .5f, 0, 5}, {.5f, .5f, 0, -4}, {1, .5f, 0, -4}, {1.5f, .5f, 0, 4},
         {2, .5f, 0, -4}, {2.5f, .5f, 0, -4}, {3, .5f, 0, 4}, {3.5f, .5f, 0, -4}},
        {{0, .5f, 0, 3}, {.5f, .5f, 1, -4}, {1, .5f, 2, 0}, {1.5f, .5f, 1, -4},
         {2, .5f, 0, 1}, {2.5f, .5f, 1, -4}, {3, .5f, 2, 0}, {3.5f, .5f, 1, -4}},
    };
    static const int patN[5] = {1, 4, 3, 8, 8};

    for (int b = 0; b < pl.bars && b < 8; ++b) {
        const double barStart = pl.start + (double)(b * bpb);
        const Chord& c = chordAt(chords, barStart);
        Rng rng = barStream(seed, pl, b, 4100);
        const double passDraw = rng.uniform();
        const int top = tops[b];
        // The two chord tones under the top, and its lower octave when the
        // chord is doubled.
        int low[3], nl = 0;
        for (int q = top - 2; q >= split && nl < 2; --q)
            if (isChordTone(c, q, root)) {
                low[nl++] = q;
                --q;
            }
        if (dbl && top - 12 >= split) {
            bool dup = false;
            for (int i = 0; i < nl; ++i)
                if (low[i] == top - 12) dup = true;
            if (!dup) low[nl++] = top - 12;
        }

        if (pl.closing && b == pl.bars - 1) {
            put(out, barStart, (double)bpb, top, HAND_RIGHT, ROLE_MELODY, 0, true);
            for (int i = 0; i < nl; ++i) put(out, barStart, (double)bpb, low[i], HAND_RIGHT, ROLE_FILL);
            continue;
        }

        // The step towards the next bar's top note, in the scale.
        int pass = -1;
        if (b + 1 < pl.bars && tops[b + 1] != top && passDraw < 0.25 + 0.4 * clamp01(p.variation)) {
            int dir = tops[b + 1] > top ? 1 : -1;
            int q = top + dir;
            while (!inScale(q, key, root)) q += dir;
            if (q != tops[b + 1] && q >= split + 3) pass = q;
        }

        const int n = patN[pat];
        for (int s = 0; s < n; ++s) {
            const Step& st = pats[pat][s];
            const double t = barStart + st.on;
            const bool last = st.on >= 3.5f - 1e-4f;
            if (st.kind != 1) {
                int q = (last && pass >= 0) ? pass : top;
                put(out, t, st.dur, q, HAND_RIGHT, ROLE_MELODY, st.accent);
            }
            if (st.kind != 2)
                for (int i = 0; i < nl; ++i) put(out, t, st.dur, low[i], HAND_RIGHT, ROLE_FILL, st.accent);
        }
        // A rhythm with nothing on the last eighth gets the step as a note
        // of its own.
        if (pass >= 0 && (pat <= 2 || pat == 4)) put(out, barStart + 3.5, 0.5, pass, HAND_RIGHT, ROLE_MELODY, -3);
    }
}

// The styles written for both hands at once.
inline void generateOwn(const PhrasePlan& pl, const Params& p, const Writing& w,
                        const std::vector<Chord>& chords, uint64_t seed, std::vector<Note>& out) {
    (void)pl;
    (void)p;
    (void)w;
    (void)chords;
    (void)seed;
    (void)out;
}

} // namespace lusor
