// left.hpp - lusor's left hand: a figure, played on the chord of the moment.
// doc/design/lusor.md 4.3, 12.
//
// A chord is voiced as a bass and tones above it. The bass stays near the
// hand's place on the keyboard (REGISTER); what goes above depends on the
// style of writing:
//   close     two tones, wherever they move least from the chord before,
//             inside a tenth of the bass. All the voice leading there is,
//             and what keeps a broken-chord bass from jumping at every
//             change of harmony.
//   shell     third and seventh led the same way, the ninth on top: the
//             chord without its root and fifth, which the bass may or may
//             not supply.
//   stack     the chord's tones in the order they are stacked (fourths),
//             over the bass or over a pedal.
// A style may also ask for its upper tones to be placed in fixed order with
// no leading at all: then the shape slides in parallel, which is the point.
//
// A figure is a rhythm over those notes, kept for the phrase and now and
// then changed for a bar. Two figures are written by rule instead of from
// the table: a walking bass, and a cell that cycles against the bar line.
//
// The last bar of a phrase is not figured unless the style says otherwise:
// the hand lands on the cadence chord and holds it, so a phrase ends in the
// accompaniment too.

#pragma once

#include "rng.hpp"
#include "score.hpp"
#include "tables.hpp"

#include <cmath>
#include <cstdlib>
#include <vector>

namespace lusor {

struct Voicing {
    int bass, mid, top;
    int ext;     // the ninth, or the third tone of a stack
    int fifth;   // the chord's fifth above the bass (a pedal's own fifth)
    bool valid;
    Voicing() : bass(0), mid(0), top(0), ext(0), fifth(0), valid(false) {}
};

inline Voicing voiceChord(const Chord& c, int root, int centre, const Voicing& prev,
                          const Writing& w, const int* mode, int ceiling) {
    Voicing v;
    v.valid = true;

    // The bass: its pitch class within reach of the centre, and of the last
    // bass when there is a choice.
    int bassPc = floorMod(root + (c.pedal >= 0 ? c.pedal : c.semis[c.bass]), 12);
    int best = -1, bestCost = 1 << 30;
    for (int q = centre - 8; q <= centre + 8; ++q) {
        if (floorMod(q, 12) != bassPc) continue;
        int cost = 2 * std::abs(q - centre) + (prev.valid ? std::abs(q - prev.bass) : 0);
        if (cost < bestCost) {
            bestCost = cost;
            best = q;
        }
    }
    v.bass = best;
    // A shape that slides in parallel reaches a tenth and more above its
    // bass: the bass gives way an octave rather than fold the top under.
    if (w.parallel && w.voicing == VOICE_SHELL)
        while (v.bass + 17 > ceiling && v.bass - 12 >= 28) v.bass -= 12;

    // The fifth: of the pedal when there is one, else the chord's own (in a
    // stack, the tone above the root), so it is always a note of the mode.
    {
        int pc = c.pedal >= 0 ? root + mode[4] : root + c.semis[w.voicing == VOICE_STACK ? 1 : 2];
        v.fifth = v.bass + floorMod(pc - v.bass, 12);
        if (v.fifth == v.bass) v.fifth += 12;
    }

    if (w.voicing == VOICE_CLOSE) {
        // The two tones above. A seventh chord gives up its fifth.
        int pcs[2], k = 0;
        for (int i = 0; i < c.n && k < 2; ++i) {
            if (i == c.bass) continue;
            if (c.n == 4 && i == 2 && c.bass != 2) continue;
            pcs[k++] = floorMod(root + c.semis[i], 12);
        }
        if (k < 2) pcs[1] = pcs[0];
        int bestMid = 0, bestTop = 0;
        bestCost = 1 << 30;
        for (int order = 0; order < 2; ++order) {
            int a = pcs[order], b = pcs[1 - order];
            int x = v.bass + 3;
            while (floorMod(x, 12) != a) ++x;
            int y = x + 1;
            while (floorMod(y, 12) != b) ++y;
            int cost = prev.valid ? std::abs(x - prev.mid) + std::abs(y - prev.top) : (y - v.bass);
            if (y - v.bass > 16) cost += 100;
            if (cost < bestCost) {
                bestCost = cost;
                bestMid = x;
                bestTop = y;
            }
        }
        v.mid = bestMid;
        v.top = bestTop;
        v.ext = v.top;
        return v;
    }

    // Which three tones go above the bass.
    int pcs[3];
    if (w.voicing == VOICE_STACK) {
        // Over a pedal the whole stack from its root; otherwise the bass is
        // the root and the stack goes on above it.
        int first = c.pedal >= 0 ? 0 : 1;
        for (int k = 0; k < 3; ++k) {
            int i = first + k;
            if (i >= c.n) i = c.n - 1;
            pcs[k] = floorMod(root + c.semis[i], 12);
        }
    } else {
        pcs[0] = floorMod(root + c.semis[1], 12);
        pcs[1] = floorMod(root + c.semis[c.n >= 4 ? 3 : 2], 12);
        pcs[2] = floorMod(root + c.semis[c.n >= 5 ? 4 : 2], 12);
    }

    if (w.parallel || w.voicing == VOICE_STACK) {
        // In order, from a fixed place: the shape moves as a block.
        int x = c.pedal >= 0 ? centre + 4 : v.bass + 3;
        while (floorMod(x, 12) != pcs[0]) ++x;
        int y = x + 1;
        while (floorMod(y, 12) != pcs[1]) ++y;
        int z = y + 1;
        while (floorMod(z, 12) != pcs[2]) ++z;
        // The whole shape comes down an octave rather than lose its top to
        // the right hand's side of the keyboard.
        while (z >= ceiling && x - 12 > v.bass) {
            x -= 12;
            y -= 12;
            z -= 12;
        }
        v.mid = x;
        v.top = y;
        v.ext = z;
        return v;
    }

    // Shell: third and seventh in whichever order moves least, the ninth
    // (or the fifth, when the chord has no ninth) above them.
    int bestMid = 0, bestTop = 0;
    bestCost = 1 << 30;
    for (int order = 0; order < 2; ++order) {
        int a = pcs[order], b = pcs[1 - order];
        int x = v.bass + 3;
        while (floorMod(x, 12) != a) ++x;
        int y = x + 1;
        while (floorMod(y, 12) != b) ++y;
        int cost = prev.valid ? std::abs(x - prev.mid) + std::abs(y - prev.top) : (y - v.bass);
        if (y - v.bass > 16) cost += 100;
        if (cost < bestCost) {
            bestCost = cost;
            bestMid = x;
            bestTop = y;
        }
    }
    v.mid = bestMid;
    v.top = bestTop;
    int z = v.top + 1;
    while (floorMod(z, 12) != pcs[2]) ++z;
    v.ext = z;
    return v;
}

// What the left hand remembers from phrase to phrase.
struct LeftState {
    int figure;
    Voicing voicing;
    int walkPrev;   // the walking bass's last note, or -1
    int walkDir;
    LeftState() : figure(-1), walkPrev(-1), walkDir(1) {}
};

inline double leftRateTarget(const Params& p, const Writing& w, int texture) {
    double bal = 2.0 * (1.0 - clamp01(p.balance));
    if (bal > 1.3) bal = 1.3;
    double t = (0.4 + 2.6 * clamp01(p.density)) * bal;
    if (texture == TEX_REST) t *= 0.4;
    if (texture == TEX_CLIMAX) t *= 1.2;
    (void)w;
    return t;
}

inline int pickFigure(Rng& rng, const Params& p, const Writing& w, int texture, int keep,
                      double temp) {
    double fw[F_COUNT];
    double target = leftRateTarget(p, w, texture);
    bool any = false;
    for (int f = 0; f < F_COUNT; ++f) {
        const Figure& fig = kFigures[f];
        double x = fig.beats == w.beatsPerBar ? w.figW[f] : 0.0;
        // A style's figures all stay possible in every texture, only rarer:
        // otherwise a style with one figure would have none for some textures.
        x *= 0.04 + fig.tex[texture];
        double d = (figureRate(fig) - target) / 0.7;
        x *= std::exp(-0.5 * d * d);
        // A strong tendency to keep the figure already under the hand.
        if (f == keep) x *= 4.0;
        fw[f] = x;
        if (x > 0.0) any = true;
    }
    int f = rng.pick(fw, F_COUNT, temp);
    if (f < 0 || !any) {
        for (int i = 0; i < F_COUNT; ++i)
            if (kFigures[i].beats == w.beatsPerBar && w.figW[i] > 0.f) return i;
        return w.beatsPerBar == 3 ? F_WALTZ_HELD : F_BLOCK_WHOLE;
    }
    return f;
}

// The pitch of a pitch class nearest `near`, inside lo..hi.
inline int nearestPitch(int pc, int near, int lo, int hi) {
    int best = -1, bestCost = 1 << 30;
    for (int q = lo; q <= hi; ++q) {
        if (floorMod(q - pc, 12) != 0) continue;
        int cost = std::abs(q - near);
        if (cost < bestCost) {
            bestCost = cost;
            best = q;
        }
    }
    return best < 0 ? near : best;
}

// One bar of walking bass: a note on every beat. The root when a chord
// arrives, the note next to the coming root just before it arrives (a step
// of the scale in STRICT, as often a semitone outside it), and chord tones
// between, kept moving the way they were going.
inline void walkBar(const PhrasePlan& pl, const Params& p, const Writing& w,
                    const std::vector<Chord>& chords, Rng& rng, double barStart, int centre,
                    LeftState& st, std::vector<Note>& out) {
    const int* key = keyScale(w, p);
    const int split = handSplit(p);
    int lo = centre - 9, hi = centre + 10;
    if (lo < 28) lo = 28;
    if (hi > split - 1) hi = split - 1;
    const double chromP = p.keyMode == KEY_STRICT ? 0.0
                          : (p.keyMode == KEY_HARMONIC ? 0.7 : 1.0) * (0.3 + 0.7 * clamp01(p.chromaticism));
    for (int beat = 0; beat < pl.beatsPerBar; ++beat) {
        const double t = barStart + (double)beat;
        const Chord& c = chordAt(chords, t);
        const bool more = t + 1.0 < pl.end() - 1e-9;
        const Chord& next = more ? chordAt(chords, t + 1.0) : c;
        const bool arrives = beat == 0 || &chordAt(chords, t - 1.0) != &c;
        const bool leads = !arrives && more && (&next != &c || beat == pl.beatsPerBar - 1);
        int prev = st.walkPrev >= 0 ? st.walkPrev : centre;
        double side = rng.uniform(), chrom = rng.uniform(), tone = rng.uniform();
        int q;
        if (arrives) {
            q = nearestPitch(p.root + (c.pedal >= 0 ? c.pedal : c.semis[0]), prev, lo, hi);
        } else if (leads) {
            int target = nearestPitch(p.root + (next.pedal >= 0 ? next.pedal : next.semis[0]), prev, lo, hi);
            bool below = prev < target || (prev == target && side < 0.5);
            int ls[7];
            localScale(c, key, ls);
            q = target + (below ? -1 : 1);
            // Outside STRICT the semitone will often do; otherwise the next
            // note of the scale on that side, up to a minor third away.
            if (!(chrom < chromP))
                for (int k = 0; k < 2 && !inScale(q, ls, p.root); ++k) q += below ? -1 : 1;
        } else {
            // A chord tone within a fifth, not the note just played.
            int cand[16], n = 0;
            double cw[16];
            for (int x = prev - 7; x <= prev + 7 && n < 16; ++x) {
                if (x == prev || x < lo || x > hi || !isChordTone(c, x, p.root)) continue;
                cand[n] = x;
                cw[n] = 1.0 / (double)std::abs(x - prev);
                if ((x > prev) == (st.walkDir > 0)) cw[n] *= 2.5;
                ++n;
            }
            double sum = 0.0;
            for (int i = 0; i < n; ++i) sum += cw[i];
            q = prev;
            double acc = 0.0;
            for (int i = 0; i < n; ++i) {
                acc += cw[i];
                q = cand[i];
                if (tone * sum < acc) break;
            }
        }
        while (q >= split) q -= 12;
        if (q < 28) q += 12;
        if (q != prev) st.walkDir = q > prev ? 1 : -1;
        // Turn round at the edges of the hand's range.
        if (q >= hi - 2) st.walkDir = -1;
        if (q <= lo + 2) st.walkDir = 1;
        st.walkPrev = q;
        Note nt = {t, 1.0, q, HAND_LEFT, ROLE_BASS, false, 0};
        out.push_back(nt);
    }
}

// One bar of boogie. Four patterns, by DENSITY: root and fifth then root and
// sixth as two long strokes; a line of quarters up the chord to its sixth;
// the same line in eighths, on to the seventh and back; and the shuffle,
// root and fifth then root and sixth in pairs of eighths. The sixth and the
// seventh are the ones the mode has there when the key is STRICT.
inline void boogieBar(const PhrasePlan& pl, const Params& p, const Writing& w,
                      const std::vector<Chord>& chords, double barStart, int centre,
                      std::vector<Note>& out) {
    const int* key = keyScale(w, p);
    const int split = handSplit(p);
    const float d = clamp01(p.density);
    const int variant = d < 0.2f ? 0 : (d < 0.45f ? 1 : (d < 0.7f ? 2 : 3));
    const bool strict = p.keyMode == KEY_STRICT;
    const int steps = variant == 0 ? 2 : (variant == 1 ? pl.beatsPerBar : 2 * pl.beatsPerBar);
    const double len = variant == 0 ? 2.0 : (variant == 1 ? 1.0 : 0.5);
    for (int s = 0; s < steps; ++s) {
        const double t = barStart + s * len;
        const Chord& c = chordAt(chords, t);
        const int r = nearestPitch(p.root + c.semis[0], centre, 28, split - 13);
        const int third = r + floorMod(c.semis[1] - c.semis[0], 12);
        const int fifth = r + floorMod(c.semis[2] - c.semis[0], 12);
        int six = r + 9, sev = r + 10;
        if (strict && !inScale(six, key, p.root)) six = inScale(r + 10, key, p.root) ? r + 10 : (inScale(r + 8, key, p.root) ? r + 8 : fifth);
        if (strict && !inScale(sev, key, p.root)) sev = r + 12;
        if (variant == 0) {
            Note a = {t, len, r, HAND_LEFT, ROLE_BASS, false, 0};
            Note b = {t, len, s == 0 ? fifth : six, HAND_LEFT, ROLE_INNER, false, 0};
            out.push_back(a);
            out.push_back(b);
        } else if (variant == 3) {
            static const int upper[8] = {0, 0, 1, 1, 2, 2, 1, 1};
            int k = upper[s % 8];
            int top = k == 0 ? fifth : (k == 1 ? six : (p.energy > 0.6f ? sev : fifth));
            Note a = {t, len, r, HAND_LEFT, ROLE_BASS, false, 0};
            Note b = {t, len, top, HAND_LEFT, ROLE_INNER, false, 0};
            out.push_back(a);
            out.push_back(b);
        } else {
            static const int quarters[4] = {0, 1, 2, 3};
            static const int eighths[8] = {0, 1, 2, 3, 4, 3, 2, 1};
            int k = variant == 1 ? quarters[s % 4] : eighths[s % 8];
            int q = k == 0 ? r : (k == 1 ? third : (k == 2 ? fifth : (k == 3 ? six : sev)));
            Note a = {t, len, q, HAND_LEFT, ROLE_BASS, false, 0};
            out.push_back(a);
        }
    }
}

// The left hand's cell in the pattern style: a few of the voiced chord's
// notes in a fixed order, drawn once for the whole piece, cycled without
// regard for the bar line. Its length is 3, 5 or 6 notes, so against a bar
// of eight it comes round to the downbeat only every few bars.
struct PatternCell {
    int n;
    int slot[6];
};

inline PatternCell leftPatternCell(uint64_t seed) {
    Rng rng = stream(seed, L_LEFT, 7777, 0);
    static const int lens[3] = {3, 5, 6};
    PatternCell c;
    c.n = lens[rng.range(0, 2)];
    c.slot[0] = 0;
    int last = 0;
    for (int i = 1; i < 6; ++i) {
        int s = rng.range(1, 3);        // 1 = middle, 2 = top, 3 = the bass an octave up
        if (s == last) s = 1 + (s % 3);
        c.slot[i] = s;
        last = s;
    }
    return c;
}

// How long one note of the pattern is: DENSITY picks quarters, eighths or
// sixteenths, and moves the right hand to the faster value before the left.
inline double patternStep(const Params& p, int hand) {
    float d = clamp01(p.density);
    if (hand == HAND_RIGHT) return d < 0.15f ? 1.0 : (d < 0.65f ? 0.5 : 0.25);
    return d < 0.35f ? 1.0 : (d < 0.9f ? 0.5 : 0.25);
}

inline void generateLeft(const PhrasePlan& pl, const Params& p, const Writing& w,
                         const std::vector<Chord>& chords, uint64_t seed, LeftState& st,
                         std::vector<Note>& out) {
    // BALANCE all the way right: this hand rests.
    if (p.balance > 0.92f) return;

    Rng rng = stream(seed, L_LEFT, (uint64_t)pl.material, (uint64_t)pl.texture);
    const double temp = temperatureOf(p.variation);
    const int bpb = pl.beatsPerBar;
    const int split = handSplit(p);
    const int* mode = keyScale(w, p);
    // ENERGY takes the bass down: a loud page sits lower.
    const int home = 43 + registerShift(p) - (p.energy > 0.75f ? 3 : 0);
    const bool heavy = pl.texture == TEX_CLIMAX;

    int figure = pickFigure(rng, p, w, pl.texture, st.figure, temp);
    st.figure = figure;

    const Chord* voiced = 0;
    Voicing v = st.voicing;

    for (int b = 0; b < pl.bars; ++b) {
        double barStart = pl.start + (double)(b * bpb);
        bool swap = rng.chance(0.08);
        int alt = pickFigure(rng, p, w, pl.texture, -1, temp);
        int f = (swap && b > 0 && b < pl.bars - 1) ? alt : figure;

        // A figure that climbs an octave above its chord starts lower, or its
        // top would run into the right hand.
        const int centre = kFigures[f].low ? home - 5 : home;

        if (b == pl.bars - 1 && (!w.figureThroughCadence || pl.closing)) {
            // The cadence chord, held. The closing chord of the piece gets
            // the whole bar and an octave in the bass.
            const Chord& c = chordAt(chords, barStart);
            v = voiceChord(c, p.root, centre, v, w, mode, split);
            double dur = pl.closing ? (double)bpb : (double)bpb - 1.0;
            int pitches[5] = {v.bass, v.mid, v.top, v.bass - 12, v.ext};
            // A style whose chords slide in parallel holds the same open
            // shape it slides: root, seventh, ninth, tenth.
            if (w.parallel && w.voicing == VOICE_SHELL) pitches[1] = v.mid + 12;
            int n = (heavy || pl.closing) ? 4 : 3;
            int used[5], nu = 0;
            for (int i = 0; i < 5; ++i) {
                if (i == 3 && n < 4) continue;
                if (i == 4 && w.voicing == VOICE_CLOSE) continue;
                int q = pitches[i];
                while (q >= split) q -= 12;
                if (q < 28) q += 12;
                bool dup = false;
                for (int k = 0; k < nu; ++k)
                    if (used[k] == q) dup = true;
                if (dup) continue;
                used[nu++] = q;
                Note nt = {barStart, dur, q, HAND_LEFT, i == 0 || i == 3 ? ROLE_BASS : ROLE_INNER, false, 0};
                out.push_back(nt);
            }
            continue;
        }

        const Figure& fig = kFigures[f];
        if (fig.gen == GEN_WALK) {
            walkBar(pl, p, w, chords, rng, barStart, centre, st, out);
            continue;
        }
        if (fig.gen == GEN_BOOGIE) {
            boogieBar(pl, p, w, chords, barStart, centre, out);
            continue;
        }
        if (fig.gen == GEN_PATTERN) {
            const PatternCell cell = leftPatternCell(seed);
            const double step = patternStep(p, HAND_LEFT);
            const int count = (int)((double)bpb / step + 0.5);
            for (int s = 0; s < count; ++s) {
                double t = barStart + s * step;
                const Chord& c = chordAt(chords, t);
                if (&c != voiced) {
                    v = voiceChord(c, p.root, centre, v, w, mode, split);
                    voiced = &c;
                }
                long g = (long)(t / step + 0.5);
                int slot = cell.slot[g % cell.n];
                int q = slot == 0 ? v.bass : (slot == 1 ? v.mid : (slot == 2 ? v.top : v.bass + 12));
                while (q >= split) q -= 12;
                if (q < 28) q += 12;
                Note nt = {t, step, q, HAND_LEFT, slot == 0 ? ROLE_BASS : ROLE_INNER, false, 0};
                out.push_back(nt);
            }
            continue;
        }

        for (int s = 0; s < fig.n; ++s) {
            const FigStep& stp = fig.steps[s];
            double t = barStart + stp.on;
            // A step marked as an anticipation plays the chord of the beat
            // it leans into.
            const Chord& c = chordAt(chords, (stp.mask & FANT) ? t + 0.5 : t);
            if (&c != voiced) {
                v = voiceChord(c, p.root, centre, v, w, mode, split);
                voiced = &c;
            }
            int mask = stp.mask;
            if (heavy && (mask & FB)) mask |= FLO;
            static const int offs[kFigBits] = {0, 0, 0, -12, 12, 12, 12, 0, 0, 0, -12};
            int base[kFigBits] = {v.bass, v.mid, v.top, v.bass, v.bass, v.mid, v.top, v.ext, v.fifth, 0, v.fifth};
            int seen[kFigBits], ns = 0;
            for (int bit = 0; bit < kFigBits; ++bit) {
                if (bit == 9 || !(mask & (1 << bit))) continue;
                int q = base[bit] + offs[bit];
                while (q >= split) q -= 12;
                if (q < 28) q += 12;  // nothing below the low E: it only rumbles
                bool dup = false;
                for (int i = 0; i < ns; ++i)
                    if (seen[i] == q) dup = true;
                if (dup) continue;
                seen[ns++] = q;
                bool bass = bit == 0 || bit == 3 || bit == 4 || bit == 8 || bit == 10;
                Note nt = {t, stp.dur, q, HAND_LEFT, bass ? ROLE_BASS : ROLE_INNER, false, 0};
                out.push_back(nt);
            }
        }
    }
    st.voicing = v;
}

} // namespace lusor
