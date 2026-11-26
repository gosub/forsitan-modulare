// left.hpp - lusor's left hand: a figure, played on the chord of the moment.
// doc/design/lusor.md 4.3.
//
// A chord is voiced as a bass and two tones above it. The bass stays near
// the hand's place on the keyboard (REGISTER) and the two tones go wherever
// they move least from the chord before, inside a tenth of the bass: that is
// all the voice leading there is, and it is what keeps a broken-chord bass
// from jumping at every change of harmony. A figure is then a rhythm over
// those three notes, kept for the phrase and now and then changed for a bar.
//
// The last bar of a phrase is not figured: the hand lands on the cadence
// chord and holds it, so a phrase ends in the accompaniment too.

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
    bool valid;
    Voicing() : bass(0), mid(0), top(0), valid(false) {}
};

inline Voicing voiceChord(const Chord& c, int root, int centre, const Voicing& prev) {
    Voicing v;
    v.valid = true;

    // The bass: its pitch class within reach of the centre, and of the last
    // bass when there is a choice.
    int bassPc = floorMod(root + c.semis[c.bass], 12);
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
    return v;
}

// What the left hand remembers from phrase to phrase.
struct LeftState {
    int figure;
    Voicing voicing;
    LeftState() : figure(-1) {}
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

inline void generateLeft(const PhrasePlan& pl, const Params& p, const Writing& w,
                         const std::vector<Chord>& chords, uint64_t seed, LeftState& st,
                         std::vector<Note>& out) {
    // BALANCE all the way right: this hand rests.
    if (p.balance > 0.92f) return;

    Rng rng = stream(seed, L_LEFT, (uint64_t)pl.material, (uint64_t)pl.texture);
    const double temp = temperatureOf(p.variation);
    const int bpb = pl.beatsPerBar;
    const int split = handSplit(p);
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
        const int centre = kFigures[f].pedal ? home - 5 : home;

        if (b == pl.bars - 1) {
            // The cadence chord, held. The closing chord of the piece gets
            // the whole bar and an octave in the bass.
            const Chord& c = chordAt(chords, barStart);
            v = voiceChord(c, p.root, centre, v);
            double dur = pl.closing ? (double)bpb : (double)bpb - 1.0;
            int pitches[4] = {v.bass, v.mid, v.top, v.bass - 12};
            int n = (heavy || pl.closing) ? 4 : 3;
            int used[4], nu = 0;
            for (int i = 0; i < n; ++i) {
                int q = pitches[i];
                while (q >= split) q -= 12;
                if (q < 28) q += 12;
                bool dup = false;
                for (int k = 0; k < nu; ++k)
                    if (used[k] == q) dup = true;
                if (dup) continue;
                used[nu++] = q;
                Note nt = {barStart, dur, q, HAND_LEFT, i == 0 || i == 3 ? ROLE_BASS : ROLE_INNER, false};
                out.push_back(nt);
            }
            continue;
        }

        const Figure& fig = kFigures[f];
        for (int s = 0; s < fig.n; ++s) {
            const FigStep& stp = fig.steps[s];
            double t = barStart + stp.on;
            const Chord& c = chordAt(chords, t);
            if (&c != voiced) {
                v = voiceChord(c, p.root, centre, v);
                voiced = &c;
            }
            int mask = stp.mask;
            if (heavy && (mask & FB)) mask |= FLO;
            static const int offs[7] = {0, 0, 0, -12, 12, 12, 12};
            int base[7] = {v.bass, v.mid, v.top, v.bass, v.bass, v.mid, v.top};
            int seen[7], ns = 0;
            for (int bit = 0; bit < 7; ++bit) {
                if (!(mask & (1 << bit))) continue;
                int q = base[bit] + offs[bit];
                while (q >= split) q -= 12;
                if (q < 28) q += 12;  // nothing below the low E: it only rumbles
                bool dup = false;
                for (int i = 0; i < ns; ++i)
                    if (seen[i] == q) dup = true;
                if (dup) continue;
                seen[ns++] = q;
                bool bass = bit == 0 || bit == 3 || bit == 4;
                Note nt = {t, stp.dur, q, HAND_LEFT, bass ? ROLE_BASS : ROLE_INNER, false};
                out.push_back(nt);
            }
        }
    }
    st.voicing = v;
}

} // namespace lusor
