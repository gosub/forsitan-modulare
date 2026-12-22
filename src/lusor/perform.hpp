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

// No note is played earlier than this against the time map, beats: it is as
// far as the scheduler has to look ahead.
const double kMaxEarly = 0.06;
// Nor later than this, however many rules hold it back.
const double kMaxLate = 0.2;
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

// RUBATO into a time map. Tempo deviations as fractions, bounded twice: by
// how far the tempo may move, and by how far a long phrase may be displaced
// from the clock (a fifth of a beat for the arch, a quarter for the ritard),
// since a deviation that averages to nothing still adds up over many beats.
// The bounds are met at the middle of the knob by the styles that bend the
// most; past it they widen, by half at the top, so the knob goes on acting.
// The anchors do not depend on RUBATO, so it can be set again while the
// phrase plays: the module does, and the knob is heard at once.
inline void setRubato(TimeMap& m, float rubato) {
    double rub = 2.0 * clamp01(rubato);
    double wide = rub > 1.0 ? 0.5 + 0.5 * rub : 1.0;
    m.arch = std::min(m.archFull * rub, m.archCap * wide);
    m.ritard = std::min(m.ritFull * rub, m.ritCap * wide);
    m.tail = m.closing ? std::min(0.6, m.tailFull * rub) : 0.5 * m.ritard;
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
    m.archFull = 0.12 * st.archTime;
    m.ritFull = pl.lastOfPeriod ? 0.22 * st.ritard : 0.0;
    m.tailFull = 0.3 * st.ritard;
    if (L > 0) {
        m.archCap = std::min(0.3, 0.2 * 6.283185307179586 / L);
        m.ritCap = std::min(0.45, 0.25 / (0.082 * L));
    } else {
        m.archCap = m.ritCap = 0.0;
    }
    setRubato(m, p.rubato);
    return m;
}

// ARTICULATION as the sounding fraction of a written length. The melody runs
// from clearly detached through just short of joined to overlapping; the
// accompaniment follows without the overlap. `dry` scales the gaps.
struct Touch {
    double artic, melFrac, accFrac, dry;
};

inline Touch touchOf(float articulation, float legato) {
    Touch t;
    double a = clamp01(articulation) + legato * (articulation > 0.02f ? 1.0 : 0.0);
    t.artic = a < 0.0 ? 0.0 : (a > 1.0 ? 1.0 : a);
    t.melFrac = t.artic <= 0.5 ? 0.35 + 1.2 * t.artic : 0.95 + 0.34 * (t.artic - 0.5);
    t.accFrac = t.artic <= 0.5 ? 0.45 + 1.0 * t.artic : 0.95;
    t.dry = 2.0 * (1.0 - clamp01(articulation));
    return t;
}

// When a note is struck, when it is let go and how hard it is struck, from
// what perform() left in it and the controls as they are now.
inline double playedOn(const Played& q, const TimeMap& m) { return warpBeat(m, q.nominal) + q.micro; }

inline double playedOff(const Played& q, const TimeMap& m, const Touch& t, double on) {
    double len;
    if (q.hand == HAND_RIGHT) {
        double f = (q.joined || t.melFrac < 1.0) ? t.melFrac : 1.0;
        len = q.dur * f * q.lenMul - q.lenGap * t.dry;
    } else {
        len = q.dur * t.accFrac;
    }
    if (len < 0.08) len = 0.08;
    double off = warpBeat(m, q.nominal + len) + q.micro;
    if (!m.closing && off > m.end - kPhraseGap) off = m.end - kPhraseGap;
    if (off < on + 0.04) off = on + 0.04;
    return off;
}

inline int playedVel(const Played& q, float energy, float balance) {
    double v = q.velBase + q.velSlope * clamp01(energy) +
               (q.hand == HAND_RIGHT ? 20.0 : -20.0) * (clamp01(balance) - 0.5);
    int vel = (int)(v + 0.5);
    return vel < 8 ? 8 : (vel > 127 ? 127 : vel);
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
    const double bal = clamp01(p.balance);
    const int split = handSplit(p);
    const int bpb = pl.beatsPerBar;

    const Touch touch = touchOf(p.articulation, st.legato);
    const double artic = touch.artic;

    // The melody in time order, for what each note is followed by.
    std::vector<int> melody;
    for (size_t i = 0; i < ph.score.size(); ++i)
        if (ph.score[i].role == ROLE_MELODY) melody.push_back((int)i);
    std::sort(melody.begin(), melody.end(), [&ph](int a, int b) {
        return ph.score[(size_t)a].on < ph.score[(size_t)b].on;
    });
    std::vector<int> nextMel(ph.score.size(), -1);
    for (size_t k = 0; k + 1 < melody.size(); ++k) nextMel[(size_t)melody[k]] = melody[k + 1];

    // Notes struck together, from the bottom up, both hands as one chord:
    // `rank` is a note's place in its chord and `chordOf` the chord's size.
    // And `wait`, for the styles that hold back before a note that matters:
    // a melody note of two beats or more on a strong beat, one reached by a leap, the
    // phrase's highest. Everything struck with it waits too.
    std::vector<int> rank(ph.score.size(), 0), chordOf(ph.score.size(), 1);
    std::vector<double> wait(ph.score.size(), 0.0);
    if (st.rollMs > 0.f || st.agogicMs > 0.f) {
        std::vector<int> byTime(ph.score.size());
        for (size_t i = 0; i < byTime.size(); ++i) byTime[i] = (int)i;
        std::stable_sort(byTime.begin(), byTime.end(), [&ph](int a, int b) {
            const Note& x = ph.score[(size_t)a];
            const Note& y = ph.score[(size_t)b];
            return x.on < y.on - 1e-9 || (x.on < y.on + 1e-9 && x.pitch < y.pitch);
        });
        int highest = -1;
        for (size_t k = 0; k < melody.size(); ++k)
            if (highest < 0 || ph.score[(size_t)melody[k]].pitch > ph.score[(size_t)highest].pitch)
                highest = melody[k];
        std::vector<double> matter(ph.score.size(), 0.0);
        for (size_t k = 0; k < melody.size(); ++k) {
            const Note& n = ph.score[(size_t)melody[k]];
            double pos = std::fmod(n.on - pl.start, (double)bpb);
            bool strong = pos < 1e-6 || (bpb == 4 && std::fabs(pos - 2.0) < 1e-6);
            int leap = k > 0 ? std::abs(n.pitch - ph.score[(size_t)melody[k - 1]].pitch) : 0;
            double m = 0.0;
            if (strong && n.dur >= 2.0) m = 0.7;
            if (leap >= 5) m = 0.8;
            if (melody[k] == highest) m = 1.0;
            // Not the phrase's first note: there is nothing to wait after.
            if (n.on < pl.start + 1e-6) m = 0.0;
            matter[(size_t)melody[k]] = m;
        }
        for (size_t a = 0; a < byTime.size();) {
            size_t b = a;
            double m = 0.0;
            while (b < byTime.size() &&
                   ph.score[(size_t)byTime[b]].on < ph.score[(size_t)byTime[a]].on + 1e-9) {
                if (matter[(size_t)byTime[b]] > m) m = matter[(size_t)byTime[b]];
                ++b;
            }
            for (size_t k = a; k < b; ++k) {
                rank[(size_t)byTime[k]] = (int)(k - a);
                chordOf[(size_t)byTime[k]] = (int)(b - a);
                wait[(size_t)byTime[k]] = m;
            }
            a = b;
        }
    }

    double lastOff = pl.start;
    for (size_t i = 0; i < ph.score.size(); ++i) {
        const Note& n = ph.score[i];
        const bool mel = n.role == ROLE_MELODY;
        const bool right = n.hand == HAND_RIGHT;
        double jt = rng.bipolar();
        double jv = rng.bipolar();

        Played q;
        q.nominal = n.on;
        q.pitch = n.pitch;
        q.hand = n.hand;
        q.role = n.role;

        // ---- length
        q.dur = n.dur;
        q.lenMul = 1.0;
        q.lenGap = 0.0;
        q.joined = false;
        if (right) {
            int leap = 0;
            if (mel && nextMel[i] >= 0) {
                const Note& nx = ph.score[(size_t)nextMel[i]];
                q.joined = nx.on - (n.on + n.dur) < 1e-6;
                leap = std::abs(nx.pitch - n.pitch);
            }
            // duration contrast: the short notes shorter
            if (n.dur <= 0.5) q.lenMul = 1.0 - 0.15 * st.durContrast;
            // punctuation: a breath after the group
            if (n.groupEnd) q.lenGap += st.punct * std::min(0.25, 0.2 * n.dur);
            // leap articulation: a gap before a wide leap
            if (q.joined && leap >= 7) q.lenGap += st.leapGap * 0.12;
        }

        // ---- time
        double micro = st.jitterMs * beatsPerMs * jt * (mel ? 0.5 : 1.0);
        // melody lead: BALANCE towards the right hand brings it further out
        if (mel) micro -= st.leadMs * beatsPerMs * (0.5 + bal);
        // ahead of the beat or behind it, all of it
        micro -= st.pushMs * beatsPerMs;
        // a rolled chord: each note a little after the one below it
        if (chordOf[i] >= 3) micro += std::min(4, rank[i]) * st.rollMs * beatsPerMs;
        // the wait before a note that matters
        micro += wait[i] * st.agogicMs * beatsPerMs;
        if (micro < -kMaxEarly) micro = -kMaxEarly;
        if (micro > kMaxLate) micro = kMaxLate;
        q.micro = micro;
        q.on = playedOn(q, ph.map);
        q.off = playedOff(q, ph.map, touch, q.on);

        // ---- loudness: vb at ENERGY 0, vs what ENERGY 1 adds. ENERGY sets
        // the level and scales the offsets, so a quiet setting is flatter
        // as well as softer.
        double vb = 38.0 + st.level, vs = 54.0;
        // phrase arch: louder into the middle, softer out of it
        double u = (n.on - pl.start) / pl.length();
        double shape = st.archDyn * (std::sin(3.141592653589793 * u) - 0.64);
        // the long climb, and the drop after the peak
        shape += st.ramp * (u < 0.72 ? 1.2 * u / 0.72 - 0.5 : -0.9);
        vb += 5.0 * shape;
        vs += 22.0 * shape;
        // the bar: its first beat, its other beats, the notes between
        double pos = std::fmod(n.on - pl.start, (double)bpb);
        bool onBeat = std::fabs(pos - std::floor(pos + 0.5)) < 1e-6;
        bool strong = pos < 1e-6 || (bpb == 4 && std::fabs(pos - 2.0) < 1e-6);
        double metre = st.accent * (strong ? 5.0 : (onBeat ? 1.0 : -3.0));
        // Swung eighths lean on the off-beat instead of away from it.
        if (ph.map.swing > 0.0 && !onBeat) metre += st.accent * 5.0;
        vb += 0.5 * metre;
        vs += metre;
        // the hands: melody on top, the inner notes of the left hand at the bottom
        static const double roleLevel[4] = {8.0, -2.0, -5.0, -10.0};
        vb += roleLevel[n.role];
        vb += mel ? st.top : (n.role == ROLE_BASS ? st.bass : -0.5 * st.top);
        if (mel) {
            // melodic charge: notes far from the chord carry more weight
            const Chord& ch = chordAt(ph.chords, n.on);
            int rel = n.pitch - p.root - ch.semis[0];
            double charge = st.charge * 0.8 * (melodicCharge(rel) - 2.0);
            vb += 0.5 * charge;
            vs += charge;
            // the higher, the louder
            vb += 0.35 * (double)(n.pitch - (split + 13));
        }
        // duration contrast: the short notes softer
        if (n.dur <= 0.25) vb -= 5.0 * st.durContrast;
        else if (n.dur <= 0.5) vb -= 2.0 * st.durContrast;
        else if (n.dur >= 2.0) vb += 2.0 * st.durContrast;
        if (pl.texture == TEX_CLIMAX) {
            vb += 4.5;
            vs += 9.0;
        }
        if (pl.texture == TEX_REST) vb -= 7.0;
        // a cadence is arrived at, not struck
        if (n.on >= pl.cadenceBeat() - 1e-6 && pl.texture != TEX_CLIMAX) vb -= 5.0;
        vb += st.jitterVel * jv;
        vb += w.level + n.accent;
        q.velBase = vb;
        q.velSlope = vs;
        q.vel = playedVel(q, p.energy, p.balance);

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
                PedalEvent a = {t + up, false, ph.chords[i].on, up};
                ph.pedal.push_back(a);
            }
            PedalEvent b = {t + dn, true, ph.chords[i].on, dn};
            ph.pedal.push_back(b);
            state.pedalDown = true;
        }
    } else if (state.pedalDown) {
        PedalEvent a = {pl.start + up, false, pl.start, up};
        ph.pedal.push_back(a);
        state.pedalDown = false;
    }
    if (pl.closing && state.pedalDown) {
        // Not on the time map: a quarter of a beat after the last key is up.
        PedalEvent a = {lastOff + 0.25, false, -1.0, lastOff + 0.25};
        ph.pedal.push_back(a);
        state.pedalDown = false;
    }
}

} // namespace lusor
