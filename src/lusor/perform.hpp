// perform.hpp - lusor's performance layer: the score's notes get a time, a
// loudness and a length, and the pedal its changes. doc/design/lusor.md 5
// and 7.2. No data behind it: these are rules in the manner of the KTH rule
// system (Friberg, Bresin, Sundberg 2006), each with a weight that a
// performance style sets and a control scales.
//
// Time. The phrase has a time map: performed beat = written beat + a smooth
// displacement that is exactly zero at the phrase's start, at the downbeat
// of its cadence and at its end. Between those anchors the tempo follows an
// arch (slow, faster through the middle, slow again) whose deviation
// averages to nothing, which is the only way to slow into a cadence and
// still land on it with the clock: get ahead first. The last phrase of a
// period leans the arch late, so most of the slowing falls just before the
// cadence (the final ritard). On top of the map come two small offsets that
// are not warps: the melody a few milliseconds ahead of the accompaniment,
// and the hand's own unevenness. Both are bounded to kMaxEarly of a beat, so
// the scheduler never needs more lookahead than that.
//
// Loudness is a sum of offsets on a level set by ENERGY; ENERGY also scales
// the offsets, so a quiet setting is flatter as well as softer.

#pragma once

#include "rng.hpp"
#include "score.hpp"
#include "tables.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

namespace lusor {

// No note is played earlier or later than this against the time map, beats.
const double kMaxEarly = 0.06;
// A note ends this long before the next one on the same key, beats (the
// module's scheduler turns it into the millisecond of section 7.4).
const double kRepeatGap = 0.02;
// Notes of a phrase that is not the last end this long before the phrase
// does, so nothing is still down when the next phrase strikes the same key.
const double kPhraseGap = 0.07;

// Swing: every beat is bent so that its midpoint, where the off-beat eighth
// is written, is played later. The beats themselves do not move, so the
// anchors of the time map (all on bar lines) are untouched and the phrase
// still meets the clock where it must.
inline double swingBeat(double t, double s) {
    double whole = std::floor(t);
    double f = t - whole;
    return whole + (f < 0.5 ? f * (s / 0.5) : s + (f - 0.5) * ((1.0 - s) / 0.5));
}

inline double warpBeat(const TimeMap& m, double t) {
    const double twoPi = 6.283185307179586;
    if (m.swing > 0.0) t = swingBeat(t, m.swing);
    if (t <= m.start) return t;
    if (t < m.cadence) {
        double L = m.cadence - m.start;
        double u = (t - m.start) / L;
        double u4 = u * u * u * u;
        return t + m.arch * L * std::sin(twoPi * u) / twoPi - m.ritard * L * u4 * (1.0 - u);
    }
    double L = m.end - m.cadence;
    double v = (t - m.cadence) / L;
    // The end of the piece has no next downbeat to meet: it just slows.
    if (m.closing) return t + m.tail * L * v * v;
    if (t >= m.end) return t;
    return t + m.tail * L * v * (1.0 - v);
}

inline TimeMap makeTimeMap(const PhrasePlan& pl, const Params& p, const Writing& w,
                           const Performer& st) {
    TimeMap m;
    m.swing = w.swing;
    m.start = pl.start;
    m.cadence = pl.cadenceBeat();
    m.end = pl.end();
    m.closing = pl.closing;
    double L = m.cadence - m.start;
    double rub = 2.0 * clamp01(p.rubato);
    // Tempo deviations as fractions, bounded twice: by how far the tempo may
    // move, and by how far a long phrase may be displaced from the clock
    // (a fifth of a beat for the arch, a quarter for the ritard), since a
    // deviation that averages to nothing still adds up over many beats.
    double arch = 0.12 * st.archTime * rub;
    double rit = pl.lastOfPeriod ? 0.22 * st.ritard * rub : 0.0;
    if (L > 0) {
        arch = std::min(arch, std::min(0.3, 0.2 * 6.283185307179586 / L));
        rit = std::min(rit, std::min(0.45, 0.25 / (0.082 * L)));
    } else {
        arch = rit = 0.0;
    }
    m.arch = arch;
    m.ritard = rit;
    m.tail = pl.closing ? std::min(0.6, 0.3 * st.ritard * rub) : 0.5 * rit;
    return m;
}

// Melodic charge after the KTH rule: how far a note is from the root of its
// chord on the circle of fifths. Indexed by semitones above the root.
inline double melodicCharge(int semisAboveRoot) {
    static const double c[12] = {0, 6.5, 2, 4.5, 4, 2.5, 6, 1, 5.5, 3, 3.5, 5};
    return c[floorMod(semisAboveRoot, 12)];
}

struct PerformState {
    bool pedalDown;
    PerformState() : pedalDown(false) {}
};

inline void perform(Phrase& ph, const Params& p, const Writing& w, const Performer& st,
                    bool figurePedal, uint64_t seed, PerformState& state) {
    const PhrasePlan& pl = ph.plan;
    ph.map = makeTimeMap(pl, p, w, st);
    ph.played.clear();
    ph.pedal.clear();

    Rng rng = stream(seed, L_PERFORM, (uint64_t)pl.index, 0);
    const double beatsPerMs = (double)p.bpm / 60000.0;
    const double e = clamp01(p.energy);
    const double bal = clamp01(p.balance);
    const int split = handSplit(p);
    const int bpb = pl.beatsPerBar;

    double artic = clamp01(p.articulation) + st.legato * (p.articulation > 0.02f ? 1.0 : 0.0);
    if (artic < 0.0) artic = 0.0;
    if (artic > 1.0) artic = 1.0;
    // Sounding fraction of a written length. The melody runs from clearly
    // detached through just short of joined to overlapping; the
    // accompaniment follows without the overlap.
    const double melFrac = artic <= 0.5 ? 0.35 + 1.2 * artic : 0.95 + 0.34 * (artic - 0.5);
    const double accFrac = artic <= 0.5 ? 0.45 + 1.0 * artic : 0.95;
    const double dry = 2.0 * (1.0 - clamp01(p.articulation));  // scales the gaps

    // The melody in time order, for what each note is followed by.
    std::vector<int> melody;
    for (size_t i = 0; i < ph.score.size(); ++i)
        if (ph.score[i].role == ROLE_MELODY) melody.push_back((int)i);
    std::sort(melody.begin(), melody.end(), [&ph](int a, int b) {
        return ph.score[(size_t)a].on < ph.score[(size_t)b].on;
    });
    std::vector<int> nextMel(ph.score.size(), -1);
    for (size_t k = 0; k + 1 < melody.size(); ++k) nextMel[(size_t)melody[k]] = melody[k + 1];

    double lastOff = pl.start;
    for (size_t i = 0; i < ph.score.size(); ++i) {
        const Note& n = ph.score[i];
        const bool mel = n.role == ROLE_MELODY;
        const bool right = n.hand == HAND_RIGHT;
        double jt = rng.bipolar();
        double jv = rng.bipolar();

        // ---- length
        double len;
        if (right) {
            bool joined = false;
            int leap = 0;
            if (mel && nextMel[i] >= 0) {
                const Note& nx = ph.score[(size_t)nextMel[i]];
                joined = nx.on - (n.on + n.dur) < 1e-6;
                leap = std::abs(nx.pitch - n.pitch);
            }
            double f = (joined || melFrac < 1.0) ? melFrac : 1.0;
            len = n.dur * f;
            // duration contrast: the short notes shorter
            if (n.dur <= 0.5) len *= 1.0 - 0.15 * st.durContrast;
            // punctuation: a breath after the group
            if (n.groupEnd) len -= st.punct * dry * std::min(0.25, 0.2 * n.dur);
            // leap articulation: a gap before a wide leap
            if (joined && leap >= 7) len -= st.leapGap * dry * 0.12;
        } else {
            len = n.dur * accFrac;
        }
        if (len < 0.08) len = 0.08;

        // ---- time
        double micro = st.jitterMs * beatsPerMs * jt * (mel ? 0.5 : 1.0);
        // melody lead: BALANCE towards the right hand brings it further out
        if (mel) micro -= st.leadMs * beatsPerMs * (0.5 + bal);
        if (micro < -kMaxEarly) micro = -kMaxEarly;
        if (micro > kMaxEarly) micro = kMaxEarly;

        Played q;
        q.nominal = n.on;
        q.on = warpBeat(ph.map, n.on) + micro;
        q.off = warpBeat(ph.map, n.on + len) + micro;
        if (!pl.closing && q.off > pl.end() - kPhraseGap) q.off = pl.end() - kPhraseGap;
        if (q.off < q.on + 0.04) q.off = q.on + 0.04;
        q.pitch = n.pitch;
        q.hand = n.hand;
        q.role = n.role;

        // ---- loudness
        double v = 38.0 + 54.0 * e + st.level;
        // phrase arch: louder into the middle, softer out of it
        double u = (n.on - pl.start) / pl.length();
        v += st.archDyn * (5.0 + 22.0 * e) * (std::sin(3.141592653589793 * u) - 0.64);
        // the bar: its first beat, its other beats, the notes between
        double pos = std::fmod(n.on - pl.start, (double)bpb);
        bool onBeat = std::fabs(pos - std::floor(pos + 0.5)) < 1e-6;
        bool strong = pos < 1e-6 || (bpb == 4 && std::fabs(pos - 2.0) < 1e-6);
        v += st.accent * (0.5 + e) * (strong ? 5.0 : (onBeat ? 1.0 : -3.0));
        // Swung eighths lean on the off-beat instead of away from it.
        if (ph.map.swing > 0.0 && !onBeat) v += st.accent * (0.5 + e) * 5.0;
        // the hands: melody on top, the inner notes of the left hand at the bottom
        static const double roleLevel[4] = {8.0, -2.0, -5.0, -10.0};
        v += roleLevel[n.role];
        v += (right ? 20.0 : -20.0) * (bal - 0.5);
        if (mel) {
            // melodic charge: notes far from the chord carry more weight
            const Chord& ch = chordAt(ph.chords, n.on);
            int rel = n.pitch - p.root - ch.semis[0];
            v += st.charge * (0.5 + e) * 0.8 * (melodicCharge(rel) - 2.0);
            // the higher, the louder
            v += 0.35 * (double)(n.pitch - (split + 13));
        }
        // duration contrast: the short notes softer
        if (n.dur <= 0.25) v -= 5.0 * st.durContrast;
        else if (n.dur <= 0.5) v -= 2.0 * st.durContrast;
        else if (n.dur >= 2.0) v += 2.0 * st.durContrast;
        if (pl.texture == TEX_CLIMAX) v += 9.0 * (0.5 + e);
        if (pl.texture == TEX_REST) v -= 7.0;
        // a cadence is arrived at, not struck
        if (n.on >= pl.cadenceBeat() - 1e-6 && pl.texture != TEX_CLIMAX) v -= 5.0;
        v += st.jitterVel * jv;
        int vel = (int)(v + 0.5);
        q.vel = vel < 8 ? 8 : (vel > 127 ? 127 : vel);

        ph.played.push_back(q);
        if (q.off > lastOff) lastOff = q.off;
    }

    // ---- a key struck again while it is still down lets go first
    {
        std::vector<int> order(ph.played.size());
        for (size_t i = 0; i < order.size(); ++i) order[i] = (int)i;
        std::stable_sort(order.begin(), order.end(), [&ph](int a, int b) {
            return ph.played[(size_t)a].on < ph.played[(size_t)b].on;
        });
        int down[128];
        for (int i = 0; i < 128; ++i) down[i] = -1;
        for (size_t k = 0; k < order.size(); ++k) {
            Played& cur = ph.played[(size_t)order[k]];
            if (cur.pitch < 0 || cur.pitch > 127) continue;
            int pi = down[cur.pitch];
            if (pi >= 0) {
                Played& prev = ph.played[(size_t)pi];
                if (prev.off > cur.on - kRepeatGap) {
                    prev.off = cur.on - kRepeatGap;
                    // Two hands on one key at one moment: the earlier note
                    // keeps a sliver and the later one sounds.
                    if (prev.off < prev.on + 0.005) prev.off = prev.on + 0.005;
                    if (cur.on < prev.off + 0.005) cur.on = prev.off + 0.005;
                    if (cur.off < cur.on + 0.02) cur.off = cur.on + 0.02;
                }
            }
            down[cur.pitch] = order[k];
        }
    }

    // ---- pedal: changed just after each new chord (lifted as the chord
    // sounds, down again a moment later), left alone in a dry style or a
    // detached touch.
    bool use = (st.pedal * (0.3 + 0.7 * w.pedal) >= 0.25 || (figurePedal && st.pedal > 0.f)) &&
               artic > 0.3 && pl.texture != TEX_REPETITION;
    const double up = 30.0 * beatsPerMs, dn = 110.0 * beatsPerMs;
    if (use) {
        for (size_t i = 0; i < ph.chords.size(); ++i) {
            double t = warpBeat(ph.map, ph.chords[i].on);
            if (state.pedalDown) {
                PedalEvent a = {t + up, false};
                ph.pedal.push_back(a);
            }
            PedalEvent b = {t + dn, true};
            ph.pedal.push_back(b);
            state.pedalDown = true;
        }
    } else if (state.pedalDown) {
        PedalEvent a = {pl.start + up, false};
        ph.pedal.push_back(a);
        state.pedalDown = false;
    }
    if (pl.closing && state.pedalDown) {
        PedalEvent a = {lastOff + 0.25, false};
        ph.pedal.push_back(a);
        state.pedalDown = false;
    }
}

} // namespace lusor
