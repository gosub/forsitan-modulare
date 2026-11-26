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

// A pitch drawn from weighted candidates with a draw made elsewhere.
struct Pool {
    int n;
    int q[96];
    double w[96];
    Pool() : n(0) {}
    void add(int pitch, double weight) {
        if (n < 96 && weight > 0.0) {
            q[n] = pitch;
            w[n++] = weight;
        }
    }
    int draw(double u, int fallback) const {
        double sum = 0.0;
        for (int i = 0; i < n; ++i) sum += w[i];
        if (!(sum > 0.0)) return fallback;
        double acc = 0.0;
        for (int i = 0; i < n; ++i) {
            acc += w[i];
            if (u * sum < acc) return q[i];
        }
        return q[n - 1];
    }
};

// ---- drift ----------------------------------------------------------------------
//
// Twelve places a bar where a note of the right hand may fall (thirds of a
// beat, each moved a little off its place, so no pulse is heard), few of
// them taken. A note is long, a chord tone or one of five notes of the
// mode, and far from the one before. The left hand marks each new chord
// with a low note and now and then adds one above it. Some bars are empty.
inline void generateDrift(const PhrasePlan& pl, const Params& p, const Writing& w,
                          const std::vector<Chord>& chords, uint64_t seed, std::vector<Note>& out) {
    const int root = p.root;
    const int bpb = pl.beatsPerBar;
    const int split = handSplit(p);
    const int* key = keyScale(w, p);
    const double d = clamp01(p.density);
    const bool left = p.balance <= 0.92f, right = p.balance >= 0.08f;
    const int pentA = key[2] == 4 ? 3 : 1, pentB = key[2] == 4 ? 6 : 5;
    const int lo = split + 2, hi = split + 34 > 100 ? 100 : split + 34;
    const int slots = 3 * bpb;

    Rng mr = stream(seed, L_RIGHT, (uint64_t)pl.material, 5000);
    int centre = split + 14 + mr.range(-4, 6);
    int prev = centre;
    const double pNote = (0.4 + 3.0 * d) / 12.0;

    for (int b = 0; b < pl.bars && b < 8; ++b) {
        const double barStart = pl.start + (double)(b * bpb);
        const double room = pl.end() - barStart;
        Rng rng = barStream(seed, pl, b, 5100);
        const double uBar = rng.uniform(), uBass = rng.uniform(), uOver = rng.uniform();
        const double jBass = rng.uniform(), jOver = rng.uniform(), overDraw = rng.uniform();
        const Chord& c = chordAt(chords, barStart);
        const bool lastBar = b == pl.bars - 1;

        if (left) {
            const bool fresh = b == 0 || c.on >= barStart - 1e-9;
            int bass = nearestPitch(root + c.semis[0], 40 + registerShift(p), 28, split - 8);
            if (fresh || lastBar || uBass < 0.3 + 0.5 * d) {
                double dur = lastBar ? (double)bpb - (pl.closing ? 0.0 : 1.0) : std::min(room, 2.0 * bpb);
                put(out, barStart + (lastBar ? 0.0 : 0.1 * jBass), dur, bass, HAND_LEFT, ROLE_BASS);
            }
            if (!lastBar && uOver < 0.15 + 0.7 * d) {
                // The fifth above the bass, or the third an octave further up.
                int over = bass + floorMod(root + c.semis[2] - bass, 12);
                int tenth = bass + 12 + floorMod(root + c.semis[1] - bass, 12);
                if (overDraw < 0.4 && tenth < split) over = tenth;
                if (over >= split) over -= 12;
                if (over != bass) put(out, barStart + 2.0 + 0.2 * jOver, 2.0, over, HAND_LEFT, ROLE_INNER);
            }
        }
        if (!right) continue;

        if (lastBar) {
            // The phrase comes to rest on one note of its last chord.
            Pool pool;
            for (int q = lo; q <= centre + 5 && q <= hi; ++q)
                if (isChordTone(c, q, root)) pool.add(q, 1.0 / (1.0 + std::abs(q - (centre - 3))));
            int q = pool.draw(uBar, lo + 5);
            put(out, barStart, pl.closing ? (double)bpb : (double)bpb - 1.0, q, HAND_RIGHT, ROLE_MELODY, 0, true);
            continue;
        }

        for (int s = 0; s < slots; ++s) {
            const double u = rng.uniform(), jit = rng.bipolar(), pitchDraw = rng.uniform();
            const double durDraw = rng.uniform(), dyadDraw = rng.uniform();
            // An empty bar: nothing of the right hand at all.
            if (uBar < 0.3 * (1.0 - d)) continue;
            if (u >= pNote) continue;
            double t = barStart + (double)s / 3.0 + 0.1 * jit;
            if (t < pl.start) t = pl.start;
            const Chord& ch = chordAt(chords, t);
            int ls[7];
            localScale(ch, key, ls);
            Pool pool;
            for (int q = std::max(lo, centre - 12); q <= std::min(hi, centre + 12); ++q) {
                double x = 0.0;
                if (isChordTone(ch, q, root)) x = 3.0;
                else
                    for (int k = 0; k < 7; ++k)
                        if (k != pentA && k != pentB && floorMod(q - root, 12) == ls[k]) x = 1.0;
                int far = std::abs(q - prev);
                x *= far == 0 ? 0.1 : (far >= 5 ? 2.0 : 0.5);
                pool.add(q, x);
            }
            int q = pool.draw(pitchDraw, prev);
            double dur = 2.0 + 4.0 * durDraw;
            if (t + dur > pl.end()) dur = pl.end() - t;
            if (dur < 0.5) dur = 0.5;
            put(out, t, dur, q, HAND_RIGHT, ROLE_MELODY);
            if (dyadDraw < 0.2) {
                // A fifth above when the mode has it there, else the octave.
                int q2 = inScale(q + 7, ls, root) ? q + 7 : q + 12;
                if (q2 > hi) q2 = q - 12 >= lo ? q - 12 : q + 12;
                put(out, t, dur, q2, HAND_RIGHT, ROLE_FILL);
            }
            prev = q;
            centre += (int)((pitchDraw - 0.5) * 6.0);
            if (centre < split + 9) centre = split + 9;
            if (centre > split + 24) centre = split + 24;
        }
    }
}

// ---- pointillist ------------------------------------------------------------------
//
// Sixteen places a bar, few taken, each by one hand or the other. A note is
// anywhere in its hand's half of the keyboard but far from that hand's last
// one, short more often than not, and has a loudness of its own. One in
// four has a second note a seventh or a ninth away. The notes are those of
// the set SCALE picks; outside STRICT a note may ignore the set, as often
// as KEY and CHROM say.
inline void generatePoint(const PhrasePlan& pl, const Params& p, const Writing& w,
                          const std::vector<Chord>& chords, uint64_t seed, std::vector<Note>& out) {
    const int root = p.root;
    const int bpb = pl.beatsPerBar;
    const int split = handSplit(p);
    const int* key = keyScale(w, p);
    const double d = clamp01(p.density);
    const bool left = p.balance <= 0.92f, right = p.balance >= 0.08f;
    const double any = p.keyMode == KEY_STRICT ? 0.0
                       : (p.keyMode == KEY_HARMONIC ? 0.5 * clamp01(p.chromaticism)
                                                    : 0.4 + 0.6 * clamp01(p.chromaticism));
    const double pEv = (0.8 + 7.0 * d) / 16.0;
    const int rhHi = split + 36 > 100 ? 100 : split + 36;
    int prevL = split - 14, prevR = split + 14;

    for (int b = 0; b < pl.bars && b < 8; ++b) {
        const double barStart = pl.start + (double)(b * bpb);
        Rng rng = barStream(seed, pl, b, 6100);
        if (b == pl.bars - 1) {
            // The phrase ends on two held notes at the edges: the root of
            // its last chord low, a note of it high.
            const Chord& c = chordAt(chords, barStart);
            const double dur = pl.closing ? (double)bpb : (double)bpb - 1.0;
            if (left) put(out, barStart, dur, nearestPitch(root + c.semis[0], 34 + registerShift(p), 28, split - 1),
                          HAND_LEFT, ROLE_BASS, -8);
            if (right) put(out, barStart, dur, nearestPitch(root + c.semis[c.n - 1], split + 26, split, rhHi),
                           HAND_RIGHT, ROLE_MELODY, -8, true);
            continue;
        }
        for (int s = 0; s < 4 * bpb; ++s) {
            const double u = rng.uniform(), handDraw = rng.uniform(), pitchDraw = rng.uniform();
            const double anyDraw = rng.uniform(), durDraw = rng.uniform(), accDraw = rng.uniform();
            const double dyadDraw = rng.uniform(), dyadPitch = rng.uniform();
            if (u >= pEv) continue;
            const bool rh = handDraw < 0.5;
            if (rh ? !right : !left) continue;
            const int lo = rh ? split : 28, hi = rh ? rhHi : split - 1;
            int& prev = rh ? prevR : prevL;
            const bool free = anyDraw < any;
            Pool pool;
            for (int q = lo; q <= hi; ++q) {
                if (!free && !inScale(q, key, root)) continue;
                int far = std::abs(q - prev);
                pool.add(q, far >= 9 ? 4.0 : (far >= 5 ? 1.0 : 0.15));
            }
            const int q = pool.draw(pitchDraw, prev);
            const double t = barStart + 0.25 * s;
            double dur = durDraw < 0.65 ? 0.25 : (durDraw < 0.88 ? 1.0 : 2.0 + 2.0 * (durDraw - 0.88) / 0.12);
            if (t + dur > pl.end()) dur = pl.end() - t;
            static const int accents[5] = {-22, -12, 0, 12, 24};
            const int accent = accents[(int)(accDraw * 5.0) % 5];
            put(out, t, dur, q, rh ? HAND_RIGHT : HAND_LEFT, rh ? ROLE_MELODY : ROLE_BASS, accent);
            if (dyadDraw < 0.25) {
                // A seventh or a ninth above, or under when there is no room.
                int q2 = q + 9 + (int)(dyadPitch * 6.0);
                while (q2 <= hi && !free && !inScale(q2, key, root)) ++q2;
                if (q2 > hi) {
                    q2 = q - 9 - (int)(dyadPitch * 6.0);
                    while (q2 >= lo && !free && !inScale(q2, key, root)) --q2;
                }
                if (q2 >= lo && q2 <= hi)
                    put(out, t, dur, q2, rh ? HAND_RIGHT : HAND_LEFT, rh ? ROLE_FILL : ROLE_INNER, accent);
            }
            prev = q;
        }
    }
}

// ---- toccata ----------------------------------------------------------------------
//
// One line, a note on every sixteenth (every eighth at the lowest DENSITY),
// that belongs to whichever hand's side of the keyboard it is on. A bar has
// one of four shapes: an arpeggio of the chord up and back, a run of the
// scale up and back, a moving note against a repeated one, and the two
// hands in alternation. The line carries on from where the last bar left
// it. Higher DENSITY adds bass notes under it.

inline int chordToneFrom(const Chord& c, int q, int dir, int root) {
    for (int k = 1; k <= 12; ++k)
        if (isChordTone(c, q + dir * k, root)) return q + dir * k;
    return q;
}

inline int scaleToneFrom(const int* sc, int q, int dir, int root) {
    for (int k = 1; k <= 4; ++k)
        if (inScale(q + dir * k, sc, root)) return q + dir * k;
    return q;
}

inline int chordToneNear(const Chord& c, int q, int root) {
    for (int k = 0; k <= 6; ++k) {
        if (isChordTone(c, q + k, root)) return q + k;
        if (isChordTone(c, q - k, root)) return q - k;
    }
    return q;
}

inline void generateToccata(const PhrasePlan& pl, const Params& p, const Writing& w,
                            const std::vector<Chord>& chords, uint64_t seed, std::vector<Note>& out) {
    const int root = p.root;
    const int bpb = pl.beatsPerBar;
    const int split = handSplit(p);
    const int* key = keyScale(w, p);
    const double d = clamp01(p.density);
    const bool left = p.balance <= 0.92f, right = p.balance >= 0.08f;
    const double step = d < 0.2 ? 0.5 : 0.25;
    const int per = (int)((double)bpb / step + 0.5);
    const int lo = split - 17, hi = split + 24 > 100 ? 100 : split + 24;
    const int bassEvery = d >= 0.85 ? 1 : (d >= 0.6 ? 2 : 0);

    Rng mr = stream(seed, L_RIGHT, (uint64_t)pl.material, 7000);
    int cur = lo + 5 + mr.range(0, 6);

    struct Line {
        std::vector<Note>& out;
        int split;
        bool left, right;
        void at(double t, double dur, int q) {
            const bool rh = q >= split;
            if (rh ? !right : !left) return;
            put(out, t, dur, q, rh ? HAND_RIGHT : HAND_LEFT, ROLE_MELODY);
        }
    } line = {out, split, left, right};

    for (int b = 0; b < pl.bars && b < 8; ++b) {
        const double barStart = pl.start + (double)(b * bpb);
        Rng rng = barStream(seed, pl, b, 7100);
        const double shapeDraw = rng.uniform(), dirDraw = rng.uniform();
        const Chord& c0 = chordAt(chords, barStart);

        if (b == pl.bars - 1) {
            // The cadence: a chord in both hands.
            const double dur = pl.closing ? (double)bpb : (double)bpb - 1.0;
            int bass = nearestPitch(root + c0.semis[0], 36 + registerShift(p), 28, lo - 1);
            if (left) {
                put(out, barStart, dur, bass, HAND_LEFT, ROLE_BASS);
                put(out, barStart, dur, bass + 12 < split ? bass + 12 : bass + 7, HAND_LEFT, ROLE_BASS);
            }
            if (right) {
                int q = chordToneNear(c0, split + 14, root);
                put(out, barStart, dur, q, HAND_RIGHT, ROLE_MELODY, 0, true);
                for (int k = 0; k < 2; ++k) {
                    q = chordToneFrom(c0, q, -1, root);
                    if (q >= split) put(out, barStart, dur, q, HAND_RIGHT, ROLE_FILL);
                }
            }
            continue;
        }

        if (left && bassEvery > 0)
            for (int beat = 0; beat < bpb; beat += bassEvery) {
                const Chord& c = chordAt(chords, barStart + beat);
                put(out, barStart + beat, (double)bassEvery, nearestPitch(root + c.semis[0], 36 + registerShift(p), 28, lo - 1),
                    HAND_LEFT, ROLE_BASS);
            }

        const int shape = (int)(shapeDraw * 4.0) % 4;
        if (shape <= 1) {
            // Up and back: on the chord's tones, or on the scale's.
            int dir = cur < (lo + hi) / 2 ? 1 : -1;
            if (dirDraw < 0.25) dir = -dir;
            cur = chordToneNear(c0, cur, root);
            for (int s = 0; s < per; ++s) {
                const double t = barStart + s * step;
                line.at(t, step, cur);
                const Chord& c = chordAt(chords, t + step < pl.end() ? t + step : t);
                if (s == per / 2 - 1) dir = -dir;
                if (cur + 2 * dir > hi) dir = -1;
                if (cur + 2 * dir < lo) dir = 1;
                if (shape == 0) cur = chordToneFrom(c, cur, dir, root);
                else {
                    int ls[7];
                    localScale(c, key, ls);
                    cur = scaleToneFrom(ls, cur, dir, root);
                }
            }
        } else if (shape == 2) {
            // A moving note against a repeated one above it.
            int held = chordToneNear(c0, std::max(cur, split + 5), root);
            if (held > hi) held = chordToneFrom(c0, hi + 1, -1, root);
            int mover = held, dir = -1;
            for (int s = 0; s < per; ++s) {
                const double t = barStart + s * step;
                const Chord& c = chordAt(chords, t);
                int ls[7];
                localScale(c, key, ls);
                if (s % 2 == 0) {
                    if (s == per / 2) dir = 1;
                    mover = scaleToneFrom(ls, mover, dir, root);
                    if (mover >= held) mover = scaleToneFrom(ls, held, -1, root);
                    if (mover < lo) mover = scaleToneFrom(ls, lo, 1, root);
                    line.at(t, step, mover);
                } else {
                    if (!isChordTone(c, held, root)) held = chordToneNear(c, held, root);
                    line.at(t, step, held);
                }
            }
            cur = mover;
        } else {
            // The hands in alternation, each climbing its own chord.
            int l = chordToneNear(c0, lo + 4, root), r = chordToneNear(c0, split + 6, root);
            static const int turn[4] = {1, 1, -1, -1};
            for (int s = 0; s < per; ++s) {
                const double t = barStart + s * step;
                const Chord& c = chordAt(chords, t);
                int& q = (s % 2 == 0) ? l : r;
                if (!isChordTone(c, q, root)) q = chordToneNear(c, q, root);
                if (l >= split) l = chordToneFrom(c, split, -1, root);
                if (r < split) r = chordToneFrom(c, split - 1, 1, root);
                line.at(t, step, q);
                q = chordToneFrom(c, q, turn[(s / 2) % 4], root);
            }
            cur = r;
        }
        if (cur < lo) cur = lo;
        if (cur > hi) cur = hi;
    }
}

// The styles written for both hands at once.
inline void generateOwn(const PhrasePlan& pl, const Params& p, const Writing& w,
                        const std::vector<Chord>& chords, uint64_t seed, std::vector<Note>& out) {
    if (w.gen == WG_DRIFT) generateDrift(pl, p, w, chords, seed, out);
    if (w.gen == WG_POINT) generatePoint(pl, p, w, chords, seed, out);
    if (w.gen == WG_TOCCATA) generateToccata(pl, p, w, chords, seed, out);
}

} // namespace lusor
