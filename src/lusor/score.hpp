// score.hpp - what lusor's layers pass to each other: the controls, the plan
// of a phrase, chords, score notes (time in beats, no expression) and played
// notes (the same after the performance layer). doc/design/lusor.md 3.
//
// Pitches are MIDI note numbers and times are beats from the start of the
// piece. Nothing here knows the tempo except Params::bpm, which the
// performance layer needs to turn the few rules stated in milliseconds
// (melody lead, hand jitter, the pedal change) into beats.

#pragma once

#include <vector>

namespace lusor {

enum KeyMode { KEY_STRICT = 0, KEY_HARMONIC, KEY_FREE };
enum ScaleId { SCALE_MAJOR = 0, SCALE_MINOR, SCALE_COUNT };
enum Cadence { CAD_HALF = 0, CAD_AUTHENTIC, CAD_DECEPTIVE };
enum Texture {
    TEX_MELODY = 0,   // melody and accompaniment
    TEX_ARPEGGIO,     // rolled left hand, a slower melody over it
    TEX_CHORDAL,      // block chords in both hands
    TEX_REPETITION,   // repeated chords under a motif
    TEX_REST,         // thin: held bass, few notes
    TEX_CLIMAX,       // octave bass, chords in the right hand, loud
    TEX_COUNT
};
enum Hand { HAND_LEFT = 0, HAND_RIGHT };
enum Role { ROLE_MELODY = 0, ROLE_FILL, ROLE_BASS, ROLE_INNER };

// The controls of section 8, all 0..1 with 0.5 as the neutral setting unless
// said otherwise. The engine reads them at the start of each phrase.
struct Params {
    int root;            // tonic, pitch class 0..11
    int scale;           // ScaleId
    int keyMode;         // KeyMode
    int writing;         // style of writing, an index into kWritings
    int performer;       // performance style, an index into kPerformers
    float density;       // notes per beat, both hands
    float energy;        // loudness, dynamic range, chordal and climax textures
    float variation;     // sampling temperature, every layer
    float rubato;        // weight of the timing rules; 0 = on the grid
    float articulation;  // 0 staccato, 0.5 as written, 1 overlapping legato
    float registerPos;   // 0.5 = middle of the keyboard, +/- an octave
    float chromaticism;  // weight of what lies outside the scale (not in STRICT)
    float phraseLength;  // 0 = two-bar phrases, 1 = eight-bar phrases
    float balance;       // 0 = left hand alone, 1 = right hand alone
    float bpm;           // nominal tempo, for the rules stated in milliseconds

    Params()
        : root(0), scale(SCALE_MAJOR), keyMode(KEY_STRICT), writing(1), performer(1),
          density(0.5f), energy(0.5f), variation(0.5f), rubato(0.5f), articulation(0.5f),
          registerPos(0.5f), chromaticism(0.3f), phraseLength(0.5f), balance(0.5f),
          bpm(100.f) {}
};

// A chord as the hands see it: pitch classes relative to the tonic, the
// root first. `id` is the degree in the harmony table.
struct Chord {
    int id;
    int n;          // 3 to 5 tones: root, third, fifth, seventh, ninth, or a stack of fourths
    int semis[5];
    int bass;       // which tone is in the bass (0 = root position)
    int pedal;      // a pedal point: the bass stays on this pitch class whatever the chord; -1 = none
    double on, dur; // beats
};

struct PhrasePlan {
    int index;          // phrase number from the start of the piece
    int period;         // period number
    int posInPeriod;    // 0 or 1
    int bars;
    int beatsPerBar;
    int writing;        // the style of writing the phrase was planned in, and is written in
    double start;       // beats
    int cadence;        // Cadence, decided before a note is written
    int texture;        // Texture
    int material;       // phrases with the same material begin alike
    int headBars;       // how many bars the material covers; the rest is the phrase's own
    bool offTonic;      // a contrasting phrase may open away from the tonic
    bool lastOfPeriod;
    bool closing;       // the last phrase of the piece

    double length() const { return (double)(bars * beatsPerBar); }
    double end() const { return start + length(); }
    // The downbeat of the cadence's last chord: the last bar of the phrase.
    double cadenceBeat() const { return start + (double)((bars - 1) * beatsPerBar); }
};

// One note as written.
struct Note {
    double on, dur;   // beats
    int pitch;
    int hand;         // Hand
    int role;         // Role
    bool groupEnd;    // the last note of a melodic group: a breath follows
    int accent;       // its own offset on the loudness, velocity units
};

// One note as played. `nominal` is where the score had it, kept so the probe
// can measure how far the performance moved it.
struct Played {
    double on, off;   // beats, after the time map and the small deviations
    double nominal;
    int pitch;
    int vel;          // 1..127
    int hand;
    int role;
    // What `on`, `off` and `vel` were worked out from, so that whoever plays
    // the note can work them out again with RUBATO, ARTICULATION, ENERGY and
    // BALANCE as they stand when it is struck (perform.hpp: playedOn,
    // playedOff, playedVel).
    double micro;     // offset on the time map: the melody's lead, the hand's unevenness
    double dur;       // written length
    double lenMul;    // the short notes shorter
    double lenGap;    // beats a detached touch takes off: the breath, the gap before a leap
    bool joined;      // the melody goes straight on to its next note
    double velBase;   // velocity at ENERGY 0, BALANCE in the middle
    double velSlope;  // and what ENERGY 1 adds
};

// A change of pedal: at `nominal` on the time map, `offs` beats later.
struct PedalEvent {
    double t;
    bool down;
    double nominal, offs;
};

// The time map of one phrase (section 7.2): performed beat = beat + a smooth
// displacement that is zero at the phrase's start, at the downbeat of its
// cadence and at its end. `arch` and `ritard` are tempo deviations as
// fractions, already scaled by RUBATO and the performance style.
struct TimeMap {
    double start, cadence, end;
    double arch;
    double ritard;
    double tail;     // slowing inside the cadence bar
    bool closing;    // the piece ends here: the last bar need not come back
    double swing;    // where the off-beat eighth is played, as a fraction of the beat; 0 = as written
    // The three deviations at RUBATO 1 before their bounds, and the bounds:
    // setRubato() (perform.hpp) makes arch, ritard and tail from them.
    double archFull, archCap, ritFull, ritCap, tailFull;
};

struct Phrase {
    PhrasePlan plan;
    TimeMap map;
    std::vector<Chord> chords;
    std::vector<Note> score;
    std::vector<Played> played;
    std::vector<PedalEvent> pedal;
};

// ---- keys ---------------------------------------------------------------

inline int floorDiv(int a, int b) { return (a >= 0) ? a / b : -((-a + b - 1) / b); }
inline int floorMod(int a, int b) { return a - b * floorDiv(a, b); }

// The minor scale is the harmonic one: STRICT needs a single seven-note set
// to hold the notes to, and the one with the raised seventh is the one whose
// dominant is a dominant.
inline const int* scaleSteps(int scale) {
    static const int major[7] = {0, 2, 4, 5, 7, 9, 11};
    static const int minor[7] = {0, 2, 3, 5, 7, 8, 11};
    return scale == SCALE_MINOR ? minor : major;
}

// The other seven-note sets a style of writing may put in place of those two
// (tables.hpp, Writing::modes). Whatever the set, it is what STRICT holds
// every note to.
enum ModeId {
    MODE_DEFAULT = 0,     // major, or the harmonic minor
    MODE_MAJOR, MODE_HARMONIC_MINOR, MODE_DORIAN, MODE_MIXOLYDIAN, MODE_LYDIAN, MODE_AEOLIAN,
    // Two sets with no tonic to lean on: the whole-tone scale and one note
    // more, and seven notes of the scale of alternating semitones and tones.
    MODE_WHOLE, MODE_OCTATONIC,
    MODE_COUNT
};

inline const int* modeSteps(int mode) {
    static const int steps[MODE_COUNT][7] = {
        {0, 2, 4, 5, 7, 9, 11},
        {0, 2, 4, 5, 7, 9, 11},
        {0, 2, 3, 5, 7, 8, 11},
        {0, 2, 3, 5, 7, 9, 10},
        {0, 2, 4, 5, 7, 9, 10},
        {0, 2, 4, 6, 7, 9, 11},
        {0, 2, 3, 5, 7, 8, 10},
        {0, 2, 4, 6, 8, 10, 11},
        {0, 1, 3, 4, 6, 7, 9},
    };
    return steps[mode < 0 || mode >= MODE_COUNT ? 0 : mode];
}

// A melody moves on degree indices, not semitones: index 35 is the tonic
// nearest middle C, and each step is the next note of the scale in force.
inline int degreeToPitch(int d, const int* sc, int root) {
    return root + 12 * floorDiv(d, 7) + sc[floorMod(d, 7)];
}

inline bool inScale(int pitch, const int* sc, int root) {
    int pc = floorMod(pitch - root, 12);
    for (int i = 0; i < 7; ++i)
        if (sc[i] == pc) return true;
    return false;
}

inline bool chordHasPc(const Chord& c, int pcRelTonic) {
    for (int i = 0; i < c.n; ++i)
        if (c.semis[i] == pcRelTonic) return true;
    return false;
}

inline bool isChordTone(const Chord& c, int pitch, int root) {
    return chordHasPc(c, floorMod(pitch - root, 12));
}

// The scale a melody uses over a chord: the key's scale, with each chord tone
// that lies outside it put in place of the neighbour it alters. A raised
// third (the leading note of a secondary dominant) replaces the degree below
// it, anything else the degree above. Over a diatonic chord this is the key's
// own scale, which is why STRICT needs no filter on the melody.
inline void localScale(const Chord& c, const int* key, int out[7]) {
    for (int i = 0; i < 7; ++i) out[i] = key[i];
    for (int t = 0; t < c.n; ++t) {
        int pc = c.semis[t];
        bool found = false;
        for (int i = 0; i < 7; ++i)
            if (out[i] == pc) found = true;
        if (found) continue;
        bool raisedThird = floorMod(pc - c.semis[0], 12) == 4;
        int first = raisedThird ? pc - 1 : pc + 1;
        int second = raisedThird ? pc + 1 : pc - 1;
        int slot = -1;
        for (int pass = 0; pass < 2 && slot < 0; ++pass) {
            int want = floorMod(pass == 0 ? first : second, 12);
            for (int i = 0; i < 7; ++i)
                if (out[i] == want && !chordHasPc(c, want)) slot = i;
        }
        if (slot >= 0) out[slot] = pc;
    }
}

inline const Chord& chordAt(const std::vector<Chord>& chords, double beat) {
    size_t k = 0;
    for (size_t i = 0; i < chords.size(); ++i)
        if (chords[i].on <= beat + 1e-9) k = i;
    return chords[k];
}

// REGISTER as a shift in semitones, both hands together.
inline int registerShift(const Params& p) {
    float r = p.registerPos < 0.f ? 0.f : (p.registerPos > 1.f ? 1.f : p.registerPos);
    double s = (r - 0.5) * 24.0;
    return (int)(s >= 0 ? s + 0.5 : s - 0.5);
}

// The hands never cross: everything the right hand plays is at or above this
// pitch and everything the left hand plays is below it.
inline int handSplit(const Params& p) { return 60 + registerShift(p); }

inline float clamp01(float x) { return x < 0.f ? 0.f : (x > 1.f ? 1.f : x); }

} // namespace lusor
