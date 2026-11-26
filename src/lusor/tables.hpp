// tables.hpp - lusor's hand-written tables (doc/design/lusor.md 6.4): the
// chord vocabulary and its transitions, the left hand's figures, the
// melody's rhythm cells, the styles of writing and the performance styles.
//
// None of this was counted from a corpus. The transitions are the functional
// progressions of a harmony textbook (tonic to anything, predominant to
// dominant, dominant home, a secondary dominant to its target), the figures
// are the stock accompaniments of keyboard writing, and the styles are
// named for the texture they give, never for a person.

#pragma once

#include "score.hpp"

namespace lusor {

// ---- harmony ---------------------------------------------------------------

// Degrees with quality. One list serves both scales: the minor column spells
// the chord that plays the same part there (iv for IV, the diminished ii for
// ii), so one transition table is enough.
enum ChordId {
    C_I = 0, C_II, C_III, C_IV, C_V, C_VI, C_VII, C_V7, C_II7,
    C_V_OF_V, C_V_OF_VI, C_V_OF_II, C_V_OF_IV,
    C_MIX_IV, C_FLAT_VI, C_FLAT_VII, C_FLAT_II,
    C_COUNT
};

// 0 = in the scale, 1 = a secondary dominant, 2 = borrowed from the other mode
enum ChordClass { CC_DIATONIC = 0, CC_SECONDARY, CC_BORROWED };

struct ChordSpelling {
    const char* name;
    int n;         // tones; 0 = this chord does not exist in this scale
    int semis[5];  // from the tonic, root first
    int cls;
};

struct ChordDef {
    ChordSpelling major, minor;
};

const ChordDef kChords[C_COUNT] = {
    {{"I", 3, {0, 4, 7, 0}, 0},      {"i", 3, {0, 3, 7, 0}, 0}},
    {{"ii", 3, {2, 5, 9, 0}, 0},     {"iio", 3, {2, 5, 8, 0}, 0}},
    // III of the harmonic minor is augmented; the plain major III needs the
    // lowered seventh, so in minor it counts as borrowed.
    {{"iii", 3, {4, 7, 11, 0}, 0},   {"III", 3, {3, 7, 10, 0}, 2}},
    {{"IV", 3, {5, 9, 0, 0}, 0},     {"iv", 3, {5, 8, 0, 0}, 0}},
    {{"V", 3, {7, 11, 2, 0}, 0},     {"V", 3, {7, 11, 2, 0}, 0}},
    {{"vi", 3, {9, 0, 4, 0}, 0},     {"VI", 3, {8, 0, 3, 0}, 0}},
    {{"viio", 3, {11, 2, 5, 0}, 0},  {"viio", 3, {11, 2, 5, 0}, 0}},
    {{"V7", 4, {7, 11, 2, 5}, 0},    {"V7", 4, {7, 11, 2, 5}, 0}},
    {{"ii7", 4, {2, 5, 9, 0}, 0},    {"ii7", 4, {2, 5, 8, 0}, 0}},
    {{"V/V", 4, {2, 6, 9, 0}, 1},    {"V/V", 4, {2, 6, 9, 0}, 1}},
    {{"V/vi", 4, {4, 8, 11, 2}, 1},  {"V/VI", 4, {3, 7, 10, 1}, 1}},
    {{"V/ii", 4, {9, 1, 4, 7}, 1},   {"-", 0, {0, 0, 0, 0}, 1}},
    {{"V/IV", 4, {0, 4, 7, 10}, 1},  {"V/iv", 4, {0, 4, 7, 10}, 1}},
    {{"iv", 3, {5, 8, 0, 0}, 2},     {"IV", 3, {5, 9, 0, 0}, 2}},
    {{"bVI", 3, {8, 0, 3, 0}, 2},    {"-", 0, {0, 0, 0, 0}, 2}},
    {{"bVII", 3, {10, 2, 5, 0}, 2},  {"VII", 3, {10, 2, 5, 0}, 2}},
    {{"bII", 3, {1, 5, 8, 0}, 2},    {"bII", 3, {1, 5, 8, 0}, 2}},
};

inline const ChordSpelling& spelling(int id, int scale) {
    return scale == SCALE_MINOR ? kChords[id].minor : kChords[id].major;
}

// kTrans[from][to]: how readily one chord follows another. Holding a chord is
// not in here (the harmony layer decides that from the style's harmonic
// rhythm), so the diagonal is zero.
const float kTrans[C_COUNT][C_COUNT] = {
    //        I    ii   iii  IV   V    vi   vii  V7   ii7  V/V  V/vi V/ii V/IV iv   bVI  bVII bII
    /*I   */ {0,   2,   1,   3,   3,   2.5f, .3f, 1,  1,   .6f, .6f, .5f, .6f, .4f, .4f, .4f, .2f},
    /*ii  */ {.5f, 0,   0,   .5f, 4,   0,   .7f, 3,   0,   .6f, 0,   0,   0,   0,   0,   0,   0},
    /*iii */ {.3f, 1,   0,   2.5f, 0,  3,   0,   0,   .5f, 0,   0,   .5f, 0,   0,   0,   0,   0},
    /*IV  */ {2.5f, 2,  0,   0,   3,   .4f, .6f, 2,   .8f, .7f, 0,   0,   0,   .5f, 0,   .3f, 0},
    /*V   */ {4,   0,   .3f, .3f, 0,   1.5f, 0,  1.5f, 0,  0,   .3f, 0,   0,   0,   0,   0,   0},
    /*vi  */ {.5f, 3,   .5f, 3,   1.5f, 0,  0,   .5f, 1.5f, .7f, 0,  .4f, 0,   0,   0,   0,   .3f},
    /*vii */ {4,   0,   .5f, 0,   0,   .7f, 0,   .5f, 0,   0,   0,   0,   0,   0,   0,   0,   0},
    /*V7  */ {5,   0,   0,   0,   0,   1.5f, 0,  0,   0,   0,   0,   0,   0,   0,   0,   0,   0},
    /*ii7 */ {0,   0,   0,   0,   3,   0,   .4f, 4,   0,   0,   0,   0,   0,   0,   0,   0,   0},
    /*V/V */ {0,   0,   0,   0,   4,   0,   0,   2.5f, 0,  0,   0,   0,   0,   0,   0,   0,   0},
    /*V/vi*/ {0,   0,   0,   1,   0,   5,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0},
    /*V/ii*/ {0,   4,   0,   0,   0,   0,   0,   0,   2,   0,   0,   0,   0,   0,   0,   0,   0},
    /*V/IV*/ {0,   .7f, 0,   5,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0},
    /*iv  */ {2.5f, 0,  0,   0,   2.5f, 0,  0,   1.5f, 0,  0,   0,   0,   0,   0,   0,   0,   0},
    /*bVI */ {1,   0,   0,   0,   2.5f, 0,  0,   0,   0,   0,   0,   0,   0,   1.5f, 0,  2,   0},
    /*bVII*/ {3,   0,   0,   1.5f, 1,  0,   0,   0,   0,   0,   0,   0,   0,   0,   .5f, 0,   0},
    /*bII */ {0,   0,   0,   0,   3,   0,   0,   3,   0,   0,   0,   0,   0,   0,   0,   0,   0},
};

// ---- harmony, per style ---------------------------------------------------------

// The table above is the common-practice one. A style of writing may bring
// its own instead: its chords, how they follow each other, and what a cadence
// is made of. Two kinds:
//   H_TABLE  the chords are spelled out, once per scale, as above
//   H_STACK  the chords are built on the seven degrees of the mode in force
//            by stacking every `stackStep`-th degree (2 = thirds, 3 =
//            fourths), so they are in the mode by construction and move in
//            parallel when the degree moves; a few more are the same shapes
//            shifted by semitones, which is what leaves the mode
enum HarmonyKind { H_TABLE = 0, H_STACK };

struct StackExtra {
    int deg;       // the diatonic chord it copies...
    int shift;     // ...moved by this many semitones
    int n;         // or, when not zero, these tones as they stand
    int semis[5];
};

struct Harmony {
    int kind;
    int count;
    const ChordDef* chords;   // H_TABLE
    const float* trans;       // count x count; H_STACK works its weights out
    // The cadence: where an authentic one lands, what stands before it, where
    // a half and a deceptive one land, and the chord that always leads on.
    int tonic, dominant, dominant7, deceptive, halfFinal, fallback;
    bool functional;          // false = no dominant before the last chord
    int offTonic[3];          // where a contrasting phrase may open
    float barHold;            // chance a chord carries over a bar line...
    int barHoldMinBars;       // ...in phrases at least this long
    unsigned invertMask;      // chords that may stand in first inversion
    unsigned firstInvMask;    // chords that always do
    int turnaround;           // the chord closing a cadence bar that leads on; -1 = none
    int altDominant[2];       // what may stand for the dominant outside STRICT; -1 = none
    float pedalProb;          // chance a phrase sits on a tonic pedal
    int stackStep, stackN;    // H_STACK
    int extraCount;
    StackExtra extras[4];
    const char* prefix;       // H_STACK chord names: prefix and degree
    int predominant;          // the chord always put before the dominant; -1 = whatever leads there
};

const Harmony kClassicalHarmony = {
    H_TABLE, C_COUNT, kChords, &kTrans[0][0],
    C_I, C_V, C_V7, C_VI, C_V, C_IV, true,
    {C_VI, C_IV, C_II}, 0.12f, 4,
    (1u << C_I) | (1u << C_II) | (1u << C_IV) | (1u << C_V),
    (1u << C_VII) | (1u << C_FLAT_II),
    -1, {-1, -1}, 0, 0, 0, 0, {{0, 0, 0, {0, 0, 0, 0, 0}}}, "", -1
};

// Jazz: sevenths and ninths on every degree, the motion of falling fifths
// (ii-V-I, iii-vi-ii-V), secondary dominants, and outside STRICT the tritone
// substitute and the altered dominant. The ninths are the ones the scale
// holds; the minor column is the harmonic minor, whose dominant carries the
// flat ninth by itself.
enum JazzChordId {
    J_I = 0, J_II, J_III, J_IV, J_V, J_VI, J_VII,
    J_VI7, J_II7, J_I7, J_III7, J_SUB_V, J_V_ALT, J_MIX_IV, J_FLAT_VII7,
    J_COUNT
};

const ChordDef kJazzChords[J_COUNT] = {
    {{"Imaj9", 5, {0, 4, 7, 11, 2}, 0},    {"im(maj9)", 5, {0, 3, 7, 11, 2}, 0}},
    {{"ii9", 5, {2, 5, 9, 0, 4}, 0},       {"iim7b5", 4, {2, 5, 8, 0, 0}, 0}},
    {{"iii7", 4, {4, 7, 11, 2, 0}, 0},     {"-", 0, {0, 0, 0, 0, 0}, 0}},
    {{"IVmaj9", 5, {5, 9, 0, 4, 7}, 0},    {"iv9", 5, {5, 8, 0, 3, 7}, 0}},
    {{"V9", 5, {7, 11, 2, 5, 9}, 0},       {"V7b9", 5, {7, 11, 2, 5, 8}, 0}},
    {{"vi9", 5, {9, 0, 4, 7, 11}, 0},      {"VImaj7", 4, {8, 0, 3, 7, 0}, 0}},
    {{"viim7b5", 4, {11, 2, 5, 9, 0}, 0},  {"viio7", 4, {11, 2, 5, 8, 0}, 0}},
    {{"VI7b9", 5, {9, 1, 4, 7, 10}, 1},    {"-", 0, {0, 0, 0, 0, 0}, 1}},
    {{"II9", 5, {2, 6, 9, 0, 4}, 1},       {"II7", 4, {2, 6, 9, 0, 0}, 1}},
    {{"I9", 5, {0, 4, 7, 10, 2}, 1},       {"I7b9", 5, {0, 4, 7, 10, 1}, 1}},
    {{"III7b9", 5, {4, 8, 11, 2, 5}, 1},   {"-", 0, {0, 0, 0, 0, 0}, 1}},
    // The tritone substitute: the dominant's third and seventh, on a root a
    // tritone away, falling a semitone to the tonic.
    {{"bII9", 5, {1, 5, 8, 11, 3}, 2},     {"bII9", 5, {1, 5, 8, 11, 3}, 2}},
    // The altered dominant: raised fifth, flat ninth.
    {{"V7alt", 5, {7, 11, 3, 5, 8}, 2},    {"V7alt", 5, {7, 11, 3, 5, 8}, 2}},
    {{"iv9", 5, {5, 8, 0, 3, 7}, 2},       {"-", 0, {0, 0, 0, 0, 0}, 2}},
    {{"bVII9", 5, {10, 2, 5, 8, 0}, 2},    {"bVII9", 5, {10, 2, 5, 8, 0}, 2}},
};

const float kJazzTrans[J_COUNT][J_COUNT] = {
    //         I    ii   iii  IV   V    vi   vii  VI7  II7  I7   III7 subV Valt iv   bVII7
    /*I    */ {0,   3,   1.5f, 2,  1,   3,   .3f, 1.5f, .6f, 1,  .4f, 0,   0,   .5f, .5f},
    /*ii   */ {0,   0,   .3f, 0,   6,   0,   0,   0,   .3f, 0,   0,   2,   2,   0,   0},
    /*iii  */ {0,   .5f, 0,   .8f, 0,   4,   0,   2.5f, 0,  0,   0,   0,   0,   0,   0},
    /*IV   */ {1.5f, 1,  2,   0,   2,   0,   1,   0,   0,   0,   0,   0,   0,   1.5f, 1.5f},
    /*V    */ {6,   0,   1,   0,   0,   1.5f, 0,  0,   0,   .7f, 0,   0,   0,   0,   0},
    /*vi   */ {0,   5,   0,   1,   .5f, 0,   0,   0,   2,   0,   0,   0,   0,   0,   0},
    /*vii  */ {1,   0,   2,   0,   0,   .5f, 0,   0,   0,   0,   4,   0,   0,   0,   0},
    /*VI7  */ {0,   6,   0,   0,   0,   0,   0,   0,   1.5f, 0,  0,   0,   0,   0,   0},
    /*II7  */ {0,   1.5f, 0,  0,   6,   0,   0,   0,   0,   0,   0,   1,   1,   0,   0},
    /*I7   */ {0,   0,   0,   6,   0,   0,   0,   0,   0,   0,   0,   0,   0,   1,   0},
    /*III7 */ {0,   0,   0,   0,   0,   6,   0,   1,   0,   0,   0,   0,   0,   0,   0},
    /*subV */ {6,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0},
    /*Valt */ {6,   0,   0,   0,   0,   1,   0,   0,   0,   0,   0,   0,   0,   0,   0},
    /*iv   */ {3,   0,   0,   0,   1,   0,   0,   0,   0,   0,   0,   0,   0,   0,   3},
    /*bVII7*/ {6,   0,   .5f, 0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0},
};

const Harmony kJazzHarmony = {
    H_TABLE, J_COUNT, kJazzChords, &kJazzTrans[0][0],
    J_I, J_V, J_V, J_VI, J_V, J_II, true,
    {J_II, J_VI, J_IV}, 0.1f, 4,
    0, 0,
    J_V, {J_SUB_V, J_V_ALT}, 0, 0, 0, 0, {{0, 0, 0, {0, 0, 0, 0, 0}}}, "", J_II
};

// Minimal: a handful of chords that share notes with their neighbours, each
// held for bars, and no dominant before the last chord of a phrase: the
// harmony drifts, it does not close.
enum PatternChordId { P_I = 0, P_VI, P_IV, P_III, P_II, P_V, P_FLAT_VI, P_FLAT_VII, P_COUNT };

const ChordDef kPatternChords[P_COUNT] = {
    {{"I", 3, {0, 4, 7, 0, 0}, 0},        {"i", 3, {0, 3, 7, 0, 0}, 0}},
    {{"vi7", 4, {9, 0, 4, 7, 0}, 0},      {"VImaj7", 4, {8, 0, 3, 7, 0}, 0}},
    {{"IVmaj7", 4, {5, 9, 0, 4, 0}, 0},   {"iv7", 4, {5, 8, 0, 3, 0}, 0}},
    {{"iii7", 4, {4, 7, 11, 2, 0}, 0},    {"IIImaj7", 4, {3, 7, 10, 2, 0}, 0}},
    {{"ii7", 4, {2, 5, 9, 0, 0}, 0},      {"VII", 3, {10, 2, 5, 0, 0}, 0}},
    {{"V", 3, {7, 11, 2, 0, 0}, 0},       {"v7", 4, {7, 10, 2, 5, 0}, 0}},
    {{"bVImaj7", 4, {8, 0, 3, 7, 0}, 2},  {"IV", 3, {5, 9, 0, 0, 0}, 2}},
    {{"bVII", 3, {10, 2, 5, 0, 0}, 2},    {"-", 0, {0, 0, 0, 0, 0}, 2}},
};

const float kPatternTrans[P_COUNT][P_COUNT] = {
    //        I    vi   IV   iii  ii   V    bVI  bVII
    /*I   */ {0,   3,   2,   2,   1,   1,   .6f, .6f},
    /*vi  */ {1.5f, 0,  3,   1,   1,   .5f, 0,   0},
    /*IV  */ {2,   1.5f, 0,  .5f, 2,   1,   0,   .5f},
    /*iii */ {.5f, 2,   2,   0,   .5f, 0,   0,   0},
    /*ii  */ {1,   .5f, 2,   .5f, 0,   1.5f, 0,  0},
    /*V   */ {1.5f, 2,  1,   .5f, 0,   0,   0,   0},
    /*bVI */ {2,   0,   0,   0,   0,   0,   0,   2},
    /*bVII*/ {3,   0,   1,   0,   0,   0,   0,   0},
};

const Harmony kPatternHarmony = {
    H_TABLE, P_COUNT, kPatternChords, &kPatternTrans[0][0],
    P_I, P_V, P_V, P_VI, P_IV, P_IV, false,
    {P_VI, P_III, P_II}, 0.7f, 2,
    0, 0,
    -1, {-1, -1}, 0, 0, 0, 0, {{0, 0, 0, {0, 0, 0, 0, 0}}}, "", -1
};

// Modal: chords of stacked fourths on the degrees of one mode, moving by
// step, often over a tonic pedal; outside STRICT the tonic chord may slip a
// semitone up or down and back. The cadence is the chord below the tonic
// rising to it.
const Harmony kQuartalHarmony = {
    H_STACK, 9, 0, 0,
    0, 6, 6, 5, 3, 1, true,
    {4, 2, 1}, 0.7f, 2,
    0, 0,
    -1, {-1, -1}, 0.65f, 3, 4, 2,
    {{0, 1, 0, {0, 0, 0, 0, 0}}, {0, -1, 0, {0, 0, 0, 0, 0}}}, "Q", -1
};

// Planing: ninth chords on the degrees of one mode, the same shape sliding
// by step. Outside STRICT the tonic's shape also appears a tone below, a
// minor third above and a major third below (exact parallels, out of the
// mode), and so does a whole-tone chord. No pedal point here: the shape is
// a tenth wide and would have to break to sit over a held bass.
const Harmony kPlaningHarmony = {
    H_STACK, 11, 0, 0,
    0, 6, 6, 5, 4, 1, true,
    {3, 5, 1}, 0.25f, 2,
    0, 0,
    -1, {-1, -1}, 0, 2, 5, 4,
    {{0, -2, 0, {0, 0, 0, 0, 0}}, {0, 3, 0, {0, 0, 0, 0, 0}}, {0, -4, 0, {0, 0, 0, 0, 0}},
     {0, 0, 5, {2, 6, 10, 0, 4}}}, "P", -1
};

// Pointillist: three-note stacks of fourths on the degrees of a set that has
// no tonic to lean on. They are there for the pedal and the form to hang
// on; the notes are scattered over them, not built from them.
const Harmony kPointHarmony = {
    H_STACK, 7, 0, 0,
    0, 6, 6, 5, 3, 1, false,
    {4, 2, 1}, 0.5f, 2,
    0, 0,
    -1, {-1, -1}, 0, 3, 3, 0,
    {{0, 0, 0, {0, 0, 0, 0, 0}}}, "Q", -1
};

// Blues: seventh chords on the first, fourth and fifth degrees. STRICT holds
// them to the mode (mixolydian for major, the natural minor), which costs
// the subdominant its seventh and the dominant its major third; outside
// STRICT the real ones come back, with the diminished chord that leads from
// the subdominant home and, in minor, the seventh chord on the flat sixth.
enum BluesChordId { B_I = 0, B_IV, B_V, B_IV7, B_V7, B_DIM, B_VI7, B_COUNT };

const ChordDef kBluesChords[B_COUNT] = {
    {{"I7", 4, {0, 4, 7, 10, 0}, 0},     {"i7", 4, {0, 3, 7, 10, 0}, 0}},
    {{"IV6", 4, {5, 9, 0, 2, 0}, 0},     {"iv7", 4, {5, 8, 0, 3, 0}, 0}},
    {{"v7", 4, {7, 10, 2, 5, 0}, 0},     {"v7", 4, {7, 10, 2, 5, 0}, 0}},
    {{"IV7", 4, {5, 9, 0, 3, 0}, 2},     {"IV7", 4, {5, 9, 0, 3, 0}, 2}},
    {{"V7", 4, {7, 11, 2, 5, 0}, 2},     {"V7", 4, {7, 11, 2, 5, 0}, 2}},
    {{"#IVo7", 4, {6, 9, 0, 3, 0}, 2},   {"#IVo7", 4, {6, 9, 0, 3, 0}, 2}},
    {{"-", 0, {0, 0, 0, 0, 0}, 2},       {"bVI7", 4, {8, 0, 3, 6, 0}, 2}},
};

const Harmony kBluesHarmony = {
    H_TABLE, B_COUNT, kBluesChords, 0,
    B_I, B_V, B_V, B_IV, B_I, B_IV, false,
    {B_IV, B_IV, B_V}, 0, 2,
    0, 0,
    -1, {-1, -1}, 0, 0, 0, 0, {{0, 0, 0, {0, 0, 0, 0, 0}}}, "", -1
};

// Song: triads of the major scale or the natural minor, in loops of four.
// The minor column is not the same degree: it is the chord that sits in the
// same place in the loops below.
enum SongChordId { S_I = 0, S_V, S_VI, S_IV, S_III, S_II, S_ALT_A, S_ALT_B, S_COUNT };

const ChordDef kSongChords[S_COUNT] = {
    {{"I", 3, {0, 4, 7, 0, 0}, 0},     {"i", 3, {0, 3, 7, 0, 0}, 0}},
    {{"V", 3, {7, 11, 2, 0, 0}, 0},    {"v", 3, {7, 10, 2, 0, 0}, 0}},
    {{"vi", 3, {9, 0, 4, 0, 0}, 0},    {"VI", 3, {8, 0, 3, 0, 0}, 0}},
    {{"IV", 3, {5, 9, 0, 0, 0}, 0},    {"iv", 3, {5, 8, 0, 0, 0}, 0}},
    {{"iii", 3, {4, 7, 11, 0, 0}, 0},  {"III", 3, {3, 7, 10, 0, 0}, 0}},
    {{"ii", 3, {2, 5, 9, 0, 0}, 0},    {"VII", 3, {10, 2, 5, 0, 0}, 0}},
    // What may stand in a loop outside STRICT: the flat seventh for the
    // dominant and the minor subdominant in major, the major dominant and
    // the major subdominant in minor.
    {{"bVII", 3, {10, 2, 5, 0, 0}, 2}, {"V", 3, {7, 11, 2, 0, 0}, 2}},
    {{"iv", 3, {5, 8, 0, 0, 0}, 2},    {"IV", 3, {5, 9, 0, 0, 0}, 2}},
};

const int kSongLoopCount = 6;
const int kSongLoops[2][kSongLoopCount][4] = {
    {{S_I, S_V, S_VI, S_IV}, {S_VI, S_IV, S_I, S_V}, {S_I, S_VI, S_IV, S_V},
     {S_I, S_IV, S_VI, S_V}, {S_I, S_III, S_IV, S_V}, {S_IV, S_I, S_V, S_VI}},
    {{S_I, S_VI, S_III, S_II}, {S_I, S_II, S_VI, S_II}, {S_I, S_IV, S_VI, S_V},
     {S_I, S_III, S_II, S_IV}, {S_VI, S_II, S_I, S_I}, {S_I, S_VI, S_IV, S_V}},
};

const Harmony kSongHarmony = {
    H_TABLE, S_COUNT, kSongChords, 0,
    S_I, S_V, S_V, S_VI, S_V, S_IV, false,
    {S_VI, S_IV, S_II}, 0, 2,
    0, 0,
    -1, {-1, -1}, 0, 0, 0, 0, {{0, 0, 0, {0, 0, 0, 0, 0}}}, "", -1
};

// The spelling of chord `id`, in the scale the style and SCALE put in force.
inline ChordSpelling harmonySpelling(const Harmony& h, int id, int scale, const int* mode) {
    if (h.kind == H_TABLE) return scale == SCALE_MINOR ? h.chords[id].minor : h.chords[id].major;
    static const char* names[2][11] = {
        {"Q1", "Q2", "Q3", "Q4", "Q5", "Q6", "Q7", "Q1 up", "Q1 down", "Qx", "Qy"},
        {"P1", "P2", "P3", "P4", "P5", "P6", "P7", "P1 -2", "P1 +3", "P1 -4", "Pwt"},
    };
    ChordSpelling sp;
    sp.name = names[h.prefix[0] == 'P' ? 1 : 0][id < 11 ? id : 10];
    sp.n = h.stackN;
    sp.cls = CC_DIATONIC;
    for (int j = 0; j < 5; ++j) sp.semis[j] = 0;
    int deg = id, shift = 0;
    if (id >= 7) {
        const StackExtra& e = h.extras[id - 7];
        sp.cls = CC_BORROWED;
        if (e.n > 0) {
            sp.n = e.n;
            for (int j = 0; j < e.n; ++j) sp.semis[j] = e.semis[j];
            return sp;
        }
        deg = e.deg;
        shift = e.shift;
    }
    for (int j = 0; j < h.stackN; ++j)
        sp.semis[j] = floorMod(mode[(deg + j * h.stackStep) % 7] + shift, 12);
    return sp;
}

// How readily chord b follows chord a.
inline double harmonyTrans(const Harmony& h, int a, int b) {
    if (h.kind == H_TABLE) return h.trans[a * h.count + b];
    if (a == b) return 0.0;
    if (a < 7 && b < 7) {
        // Diatonic stacks move by step, less by third, and lean home.
        int d = floorMod(b - a, 7);
        if (d > 3) d = 7 - d;
        double x = d == 1 ? 3.0 : (d == 2 ? 1.2 : 0.5);
        return b == h.tonic ? 1.5 * x : x;
    }
    if (b >= 7) return a >= 7 ? 1.5 : (a == h.tonic ? 1.0 : 0.6);
    return b == h.tonic ? 3.0 : 0.8;
}

// ---- left-hand figures -----------------------------------------------------

// Which notes of the voiced chord a step plays. The left hand voices a chord
// as a bass and two tones above it; a figure is a rhythm over those three,
// with octave doublings.
enum FigBits {
    FB = 1,     // the bass
    FM = 2,     // the middle tone
    FT = 4,     // the top tone
    FLO = 8,    // the bass an octave down
    FB8 = 16,   // the bass an octave up
    FM8 = 32,   // the middle tone an octave up
    FT8 = 64,   // the top tone an octave up
    FX = 128,   // the extension: the ninth, or the third tone of a stack
    FV = 256,   // the fifth above the bass
    FANT = 512, // not a note: this step plays the chord of the beat after it
    FVLO = 1024 // the fifth under the bass
};
const int kFigBits = 11;

// Figures written by rule instead of from their steps (left.hpp).
enum FigGen { GEN_NONE = 0, GEN_WALK, GEN_PATTERN, GEN_BOOGIE };

struct FigStep {
    float on, dur;  // beats within the bar
    int mask;
};

struct Figure {
    const char* name;
    int beats;            // the bar it is written for: 4 or 3
    int n;
    FigStep steps[10];
    float tex[TEX_COUNT]; // how well it suits each texture
    bool pedal;           // a figure that only holds together under the pedal
    int gen;              // FigGen
    bool low;             // starts lower on the keyboard, to make room for its top
};

enum FigureId {
    F_BROKEN_TRIAD = 0, F_BROKEN_OCT, F_BASS_CHORD, F_BLOCK_HALF, F_BLOCK_WHOLE,
    F_STRIDE, F_ROLLED, F_WIDE, F_DRONE, F_REPEAT, F_WALK, F_ARP_UP, F_CHORALE,
    F_WALTZ, F_WALTZ_WIDE, F_WALTZ_ARP, F_WALTZ_HELD,
    F_BALLAD, F_SHELLS, F_COMP, F_ROOT_COMP, F_WALK_BASS, F_TWO_FEEL,
    F_PEDAL_FOURTHS, F_FOURTHS_ARP, F_FOURTHS_SLOW,
    F_WASH, F_PARALLEL, F_WASH_SLOW, F_PATTERN,
    F_STRIDE_FIFTH, F_STRIDE_SLOW,
    F_OCT_HELD, F_OCT_332, F_OCT_PULSE, F_OCT_ARP,
    F_BOOGIE,
    F_COUNT
};

//                                   melody arp  chord rep  rest climax
const Figure kFigures[F_COUNT] = {
    {"broken triad", 4, 8,
     {{0, .5f, FB}, {.5f, .5f, FT}, {1, .5f, FM}, {1.5f, .5f, FT},
      {2, .5f, FB}, {2.5f, .5f, FT}, {3, .5f, FM}, {3.5f, .5f, FT}},
     {1, .3f, 0, .3f, 0, .2f}, false, GEN_NONE, false},
    {"broken octaves", 4, 8,
     {{0, .5f, FB}, {.5f, .5f, FB8}, {1, .5f, FB}, {1.5f, .5f, FB8},
      {2, .5f, FB}, {2.5f, .5f, FB8}, {3, .5f, FB}, {3.5f, .5f, FB8}},
     {.4f, .2f, 0, .6f, 0, .8f}, false, GEN_NONE, false},
    {"bass and chord", 4, 4,
     {{0, 1, FB}, {1, 1, FM | FT}, {2, 1, FB}, {3, 1, FM | FT}},
     {1, 0, .4f, .3f, 0, .4f}, false, GEN_NONE, false},
    {"block chords", 4, 2,
     {{0, 2, FB | FM | FT}, {2, 2, FB | FM | FT}},
     {.5f, 0, 1, .2f, .3f, .6f}, false, GEN_NONE, false},
    {"held chord", 4, 1,
     {{0, 4, FB | FM | FT}},
     {.3f, 0, .7f, 0, 1, 0}, false, GEN_NONE, false},
    {"stride", 4, 4,
     {{0, 1, FLO}, {1, 1, FM | FT}, {2, 1, FB}, {3, 1, FM | FT}},
     {.6f, 0, .3f, .2f, 0, 1}, false, GEN_NONE, false},
    {"rolled arpeggio", 4, 8,
     {{0, .5f, FB}, {.5f, .5f, FT}, {1, .5f, FB8}, {1.5f, .5f, FM8},
      {2, .5f, FT8}, {2.5f, .5f, FM8}, {3, .5f, FB8}, {3.5f, .5f, FT}},
     {.5f, 1, 0, 0, 0, .6f}, true, GEN_NONE, true},
    {"wide broken chord", 4, 8,
     {{0, .5f, FB}, {.5f, .5f, FT}, {1, .5f, FM8}, {1.5f, .5f, FT},
      {2, .5f, FB}, {2.5f, .5f, FT}, {3, .5f, FM8}, {3.5f, .5f, FT}},
     {.8f, 1, 0, 0, 0, .2f}, true, GEN_NONE, true},
    {"drone", 4, 1,
     {{0, 4, FB | FT}},
     {.1f, 0, .2f, 0, 1, 0}, false, GEN_NONE, false},
    {"repeated chords", 4, 8,
     {{0, .5f, FB | FM | FT}, {.5f, .5f, FM | FT}, {1, .5f, FM | FT}, {1.5f, .5f, FM | FT},
      {2, .5f, FB | FM | FT}, {2.5f, .5f, FM | FT}, {3, .5f, FM | FT}, {3.5f, .5f, FM | FT}},
     {.3f, 0, .4f, 1, 0, .8f}, false, GEN_NONE, false},
    {"walking bass", 4, 4,
     {{0, 1, FB}, {1, 1, FM}, {2, 1, FT}, {3, 1, FM}},
     {.6f, 0, .3f, .2f, .3f, 0}, false, GEN_NONE, false},
    {"rising arpeggio", 4, 8,
     {{0, .5f, FB}, {.5f, .5f, FM}, {1, .5f, FT}, {1.5f, .5f, FB8},
      {2, .5f, FM8}, {2.5f, .5f, FB8}, {3, .5f, FT}, {3.5f, .5f, FM}},
     {.6f, 1, 0, 0, 0, .4f}, true, GEN_NONE, true},
    // Bass and tenor of a four-part setting: two voices on every beat.
    {"chorale", 4, 4,
     {{0, 1, FB | FT}, {1, 1, FB | FT}, {2, 1, FB | FT}, {3, 1, FB | FT}},
     {1, 0, 1, .3f, .5f, 1}, false, GEN_NONE, false},
    {"waltz", 3, 3,
     {{0, 1, FB}, {1, 1, FM | FT}, {2, 1, FM | FT}},
     {1, 0, .6f, .6f, 0, .6f}, false, GEN_NONE, false},
    {"wide waltz", 3, 3,
     {{0, 1, FLO}, {1, 1, FM | FT}, {2, 1, FM | FT}},
     {.6f, 0, .4f, .3f, 0, 1}, true, GEN_NONE, true},
    {"waltz arpeggio", 3, 6,
     {{0, .5f, FB}, {.5f, .5f, FT}, {1, .5f, FM8}, {1.5f, .5f, FT8},
      {2, .5f, FM8}, {2.5f, .5f, FT}},
     {.6f, 1, 0, 0, 0, .4f}, true, GEN_NONE, true},
    {"held waltz chord", 3, 1,
     {{0, 3, FB | FM | FT}},
     {.2f, 0, .6f, 0, 1, 0}, false, GEN_NONE, false},
    // ---- jazz
    // Root, then the chord without it on the next beat, twice a bar.
    {"root and shell", 4, 4,
     {{0, 2, FB}, {1, 1, FM | FT | FX}, {2, 2, FB}, {3, 1, FM | FT | FX}},
     {1, .5f, .6f, .2f, .3f, .5f}, true, GEN_NONE, false},
    // Root with the seventh, then root with the third.
    {"shells", 4, 2,
     {{0, 2, FB | FT}, {2, 2, FB | FM}},
     {.6f, 0, .8f, 0, 1, .2f}, false, GEN_NONE, false},
    // Rootless chords on the first beat and on the "and" of two, and one
    // more an eighth before the next bar, already on its chord.
    {"comping", 4, 3,
     {{0, .75f, FM | FT | FX}, {1.5f, 1, FM | FT | FX}, {3.5f, .5f, FM | FT | FX | FANT}},
     {.8f, .3f, .6f, 1, 0, .8f}, false, GEN_NONE, false},
    {"root and comping", 4, 3,
     {{0, 1.5f, FB}, {1.5f, 1.5f, FM | FT | FX}, {3.5f, .5f, FM | FT | FX | FANT}},
     {1, .3f, .5f, .6f, .2f, .6f}, false, GEN_NONE, false},
    {"walking bass", 4, 0, {{0, 0, 0}},
     {1, .5f, .5f, .6f, 0, 1}, false, GEN_WALK, false},
    {"two-feel", 4, 2,
     {{0, 2, FB}, {2, 2, FV}},
     {.8f, .3f, .5f, .2f, 1, 0}, false, GEN_NONE, false},
    // ---- modal
    {"pedal and fourths", 4, 3,
     {{0, 4, FB}, {1, 1.5f, FM | FT | FX}, {2.5f, 1.5f, FM | FT | FX}},
     {1, .4f, 1, .6f, .5f, .8f}, true, GEN_NONE, true},
    {"fourths arpeggio", 4, 8,
     {{0, .5f, FB}, {.5f, .5f, FM}, {1, .5f, FT}, {1.5f, .5f, FX},
      {2, .5f, FT}, {2.5f, .5f, FM}, {3, .5f, FT}, {3.5f, .5f, FX}},
     {.8f, 1, 0, .4f, 0, .6f}, true, GEN_NONE, false},
    {"slow fourths", 4, 4,
     {{0, 1, FB}, {1, 1, FM}, {2, 1, FT}, {3, 1, FX}},
     {.8f, .8f, .2f, 0, 1, 0}, true, GEN_NONE, false},
    // ---- planing
    // Root, fifth, ninth, tenth and on up: an open chord spread over two
    // octaves and held by the pedal.
    {"open wash", 4, 8,
     {{0, .5f, FB}, {.5f, .5f, FV}, {1, .5f, FX}, {1.5f, .5f, FM8},
      {2, .5f, FT8}, {2.5f, .5f, FM8}, {3, .5f, FX}, {3.5f, .5f, FV}},
     {1, 1, 0, 0, 0, .6f}, true, GEN_NONE, true},
    {"parallel chords", 4, 2,
     {{0, 2, FB | FT | FX | FM8}, {2, 2, FB | FT | FX | FM8}},
     {.6f, 0, 1, .3f, .5f, 1}, true, GEN_NONE, true},
    {"slow wash", 4, 4,
     {{0, 1, FB}, {1, 1, FV}, {2, 1, FX}, {3, 1, FM8}},
     {.8f, .8f, .2f, 0, 1, 0}, true, GEN_NONE, true},
    // ---- minimal
    {"pattern", 4, 0, {{0, 0, 0}},
     {1, 1, 1, 1, 1, 1}, false, GEN_PATTERN, false},
    // ---- stride
    // The low bass, the chord, the fifth under the bass, the chord: the
    // hand leaps an octave and more on every beat.
    {"stride and fifth", 4, 4,
     {{0, 1, FLO}, {1, 1, FM | FT | FB8}, {2, 1, FVLO}, {3, 1, FM | FT | FB8}},
     {1, .3f, .6f, .6f, 0, 1}, false, GEN_NONE, false},
    {"slow stride", 4, 2,
     {{0, 2, FLO}, {2, 2, FM | FT | FB8}},
     {.6f, .3f, .5f, 0, 1, 0}, false, GEN_NONE, false},
    // ---- song: the bass in octaves
    {"held octave", 4, 1,
     {{0, 4, FLO | FB}},
     {.6f, .5f, .6f, .2f, 1, .3f}, true, GEN_NONE, false},
    // three, three and two eighths
    {"octaves, 3+3+2", 4, 3,
     {{0, 1.5f, FLO | FB}, {1.5f, 1.5f, FLO | FB}, {3, 1, FLO | FB}},
     {1, .5f, .8f, .8f, .2f, 1}, true, GEN_NONE, false},
    {"octave pulse", 4, 4,
     {{0, 1, FLO | FB}, {1, 1, FLO | FB}, {2, 1, FLO | FB}, {3, 1, FLO | FB}},
     {.6f, .2f, .8f, 1, 0, 1}, true, GEN_NONE, false},
    {"root, fifth, octave", 4, 8,
     {{0, .5f, FB}, {.5f, .5f, FV}, {1, .5f, FB8}, {1.5f, .5f, FV},
      {2, .5f, FB}, {2.5f, .5f, FV}, {3, .5f, FB8}, {3.5f, .5f, FV}},
     {1, 1, .3f, .3f, 0, .5f}, true, GEN_NONE, true},
    // ---- blues
    {"boogie", 4, 0, {{0, 0, 0}},
     {1, 1, 1, 1, 1, 1}, false, GEN_BOOGIE, true},
};

// Notes a beat, for matching a figure to DENSITY.
inline float figureRate(const Figure& f) {
    if (f.gen == GEN_WALK) return 1.f;
    if (f.gen == GEN_PATTERN || f.gen == GEN_BOOGIE) return 2.f;
    int notes = 0;
    for (int i = 0; i < f.n; ++i)
        for (int b = 0; b < kFigBits; ++b)
            if (b != 9 && (f.steps[i].mask & (1 << b))) ++notes;
    return (float)notes / (float)f.beats;
}

// ---- melody rhythm ---------------------------------------------------------

enum CellFlags { CELL_DOTTED = 1, CELL_FAST = 2, CELL_REST = 4, CELL_SYNC = 8 };

// A rhythm for half a bar of four, a whole bar of four, or a bar of three.
// A negative length is a rest.
struct Cell {
    int beats;
    int n;
    float d[8];
    float w;     // how common it is before the style and DENSITY weigh in
    int flags;
};

const Cell kCells[] = {
    // two beats
    {2, 1, {2}, 1.0f, 0},
    {2, 2, {1, 1}, 1.4f, 0},
    {2, 2, {1.5f, .5f}, 1.0f, CELL_DOTTED},
    {2, 3, {1, .5f, .5f}, 1.2f, 0},
    {2, 3, {.5f, .5f, 1}, 1.1f, 0},
    {2, 4, {.5f, .5f, .5f, .5f}, 1.2f, 0},
    {2, 3, {.75f, .25f, 1}, .6f, CELL_DOTTED | CELL_FAST},
    {2, 4, {-.5f, .5f, .5f, .5f}, .5f, CELL_REST},
    {2, 5, {.5f, .25f, .25f, .5f, .5f}, .7f, CELL_FAST},
    {2, 6, {.25f, .25f, .25f, .25f, .5f, .5f}, .6f, CELL_FAST},
    {2, 8, {.25f, .25f, .25f, .25f, .25f, .25f, .25f, .25f}, .5f, CELL_FAST},
    {2, 2, {-1, 1}, .3f, CELL_REST},
    // four beats
    {4, 1, {4}, .5f, 0},
    {4, 2, {3, 1}, .8f, CELL_DOTTED},
    {4, 3, {3, .5f, .5f}, .6f, CELL_DOTTED},
    {4, 4, {-1, 1, 1, 1}, .3f, CELL_REST},
    // three beats
    {3, 1, {3}, .6f, 0},
    {3, 2, {2, 1}, 1.3f, 0},
    {3, 3, {1, 1, 1}, 1.2f, 0},
    {3, 3, {1.5f, .5f, 1}, .9f, CELL_DOTTED},
    {3, 4, {1, .5f, .5f, 1}, 1.0f, 0},
    {3, 6, {.5f, .5f, .5f, .5f, .5f, .5f}, .8f, 0},
    {3, 3, {2, .5f, .5f}, 1.0f, 0},
    {3, 2, {1, 2}, .5f, 0},
    {3, 5, {.5f, .5f, .5f, .5f, 1}, .8f, 0},
    {3, 3, {-1, 1, 1}, .3f, CELL_REST},
    // syncopated, two beats: only the styles that ask for them (Writing::sync)
    {2, 5, {.25f, .5f, .25f, .5f, .5f}, 1.2f, CELL_SYNC},
    {2, 5, {.5f, .25f, .5f, .25f, .5f}, 1.0f, CELL_SYNC},
    {2, 3, {.75f, .75f, .5f}, 1.0f, CELL_SYNC},
    {2, 4, {.5f, .25f, .75f, .5f}, .8f, CELL_SYNC},
};
const int kCellCount = (int)(sizeof(kCells) / sizeof(kCells[0]));

// Who writes the notes of a style. Most are a left-hand figure and a melody
// (left.hpp, right.hpp); the others have a generator of their own (own.hpp),
// for the right hand or for both.
enum WritingGen { WG_NONE = 0, WG_SONG, WG_DRIFT, WG_POINT, WG_TOCCATA, WG_INVENTION };

// How the phrases of a style are grouped and how its harmony is planned.
//   FORM_PERIODS  periods of two phrases, each aimed at a cadence
//   FORM_LOOP     four chords, one a bar, round and round; nothing cadences
//                 until the piece ends
//   FORM_BLUES    choruses of twelve bars: three phrases of four, the first
//                 said twice and then answered, over the same chords every
//                 time round
enum FormKind { FORM_PERIODS = 0, FORM_LOOP, FORM_BLUES };

// How the left hand voices a chord (left.hpp).
enum VoicingKind { VOICE_CLOSE = 0, VOICE_SHELL, VOICE_STACK };

// ---- styles of writing -----------------------------------------------------

// What a trained table will replace (section 6.3): for now a style of
// writing is a metre, a harmonic rhythm, a choice of figures and a bias on
// the melody's rhythm, all over the one harmony table above.
struct Writing {
    const char* name;
    int beatsPerBar;
    int units;             // places in a bar where the chord may change
    float unitOn[4];       // their beats
    float holdProb;        // chance a chord carries over a change inside the bar
    float invProb;         // chance of a first inversion on an inner chord
    float figW[F_COUNT];
    float dotted, fast, rests;  // weights on the kinds of rhythm cell
    float rhRate;          // right-hand notes a beat at DENSITY 0.5
    float fill;            // chance a long melody note gets a chord tone under it
    float pedal;           // 0 = dry, 1 = pedalled throughout
    float texW[TEX_COUNT];
    float lenW[3];         // 2, 4 and 8 bars
    // Everything below is zero in the first four styles, which is how they
    // stay as they were.
    const Harmony* harmony; // its own harmony; null = the common-practice table
    int modes[2];           // ModeId for SCALE major and minor
    int voicing;            // Voicing kind for the left hand
    bool parallel;          // upper tones in fixed order: the shape slides, nothing is led
    bool figureThroughCadence;  // the figure runs on through the cadence bar
    float swing;            // where the off-beat eighth falls in the beat: 0 = straight
                            // (the same as 0.5), 0.667 = triplet swing
    float anticipate;       // chance a melody note due on a beat comes an eighth early
    float blue;             // chance a passing third, fifth or seventh is flattened (not in STRICT)
    float pent;             // how far the melody keeps to five notes of the mode
    bool pattern;           // the right hand is a repeating cell, not a melody (pattern.hpp)
    float sync;             // weight on the syncopated rhythm cells: 0 = never
    int gen;                // WritingGen: who writes the notes
    int form;               // FormKind
    float level;            // offset on the loudness, velocity units
};

inline const Harmony& harmonyOf(const Writing& w) {
    return w.harmony ? *w.harmony : kClassicalHarmony;
}

// The seven notes STRICT holds a style to: its mode for the SCALE setting.
inline const int* keyScale(const Writing& w, const Params& p) {
    int m = w.modes[p.scale == SCALE_MINOR ? 1 : 0];
    return m == MODE_DEFAULT ? scaleSteps(p.scale) : modeSteps(m);
}

inline ChordSpelling chordSpelling(const Writing& w, const Params& p, int id) {
    return harmonySpelling(harmonyOf(w), id, p.scale, keyScale(w, p));
}

const Writing kWritings[] = {
    // Four parts in even notes, a chord on every beat.
    {"chorale", 4, 4, {0, 1, 2, 3}, .3f, .35f,
     {0, 0, 0, .3f, .2f, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0},
     .3f, 0, 0, .85f, 1, .4f,
     {1, 0, 1, 0, .2f, .5f}, {.6f, 1, .3f},
     0, {0, 0}, VOICE_CLOSE, false, false, 0, 0, 0, 0, false, 0, WG_NONE, FORM_PERIODS, 0},
    // A tune over a broken-chord bass, two chords a bar at most.
    {"sonatina", 4, 2, {0, 2, 0, 0}, .7f, .25f,
     {1, .3f, .6f, .3f, .15f, 0, 0, 0, .1f, .3f, .3f, .4f, 0, 0, 0, 0, 0},
     .8f, .7f, .6f, 1.25f, .1f, .3f,
     {1, .4f, .3f, .5f, .3f, .6f}, {.5f, 1, .5f},
     0, {0, 0}, VOICE_CLOSE, false, false, 0, 0, 0, 0, false, 0, WG_NONE, FORM_PERIODS, 0},
    // A slow tune over wide rolled chords held by the pedal.
    {"nocturne", 4, 2, {0, 2, 0, 0}, .85f, .15f,
     {0, 0, 0, 0, .2f, .1f, 1, 1, .15f, 0, 0, .5f, 0, 0, 0, 0, 0},
     1, .3f, .4f, .9f, .15f, 1,
     {1, 1, .2f, .1f, .4f, .5f}, {.2f, 1, 1},
     0, {0, 0}, VOICE_CLOSE, false, false, 0, 0, 0, 0, false, 0, WG_NONE, FORM_PERIODS, 0},
    // Three in a bar: a bass, then the chord twice.
    {"waltz", 3, 2, {0, 2, 0, 0}, .92f, .15f,
     {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, .6f, .4f, .2f},
     .8f, .2f, .3f, 1.1f, .2f, .8f,
     {1, .5f, .3f, .2f, .3f, .6f}, {.3f, 1, .8f},
     0, {0, 0}, VOICE_CLOSE, false, false, 0, 0, 0, 0, false, 0, WG_NONE, FORM_PERIODS, 0},
    // ---- with a harmony of their own
    // figW, in the order of FigureId: the first seventeen are the figures of
    // the styles above, then root and shell, shells, comping, root and
    // comping, walking bass, two-feel, pedal and fourths, fourths arpeggio,
    // slow fourths, open wash, parallel chords, slow wash, pattern.
    //
    // A slow jazz tune: ninth chords in falling fifths, root then shell in
    // the left hand, a light swing, notes arriving early, the pedal down.
    {"ballad", 4, 2, {0, 2, 0, 0}, .5f, 0,
     {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
      1, .6f, 0, .2f, 0, .3f, 0, 0, 0, 0, 0, 0, 0},
     1, .4f, .8f, .85f, .35f, .9f,
     {1, .3f, .6f, 0, .4f, .4f}, {.2f, 1, .8f},
     &kJazzHarmony, {MODE_DEFAULT, MODE_DEFAULT}, VOICE_SHELL, false, true, .56f, .3f, .5f, 0, false, 0, WG_NONE, FORM_PERIODS, 0},
    // Medium swing: the same harmony moving faster, a walking bass or
    // rootless comping, triplet swing, more anticipation, no pedal.
    {"swing", 4, 2, {0, 2, 0, 0}, .3f, 0,
     {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
      0, .2f, .7f, .6f, 1, .4f, 0, 0, 0, 0, 0, 0, 0},
     .6f, .5f, 1.2f, 1.35f, .25f, 0,
     {1, 0, .5f, .4f, .2f, .6f}, {.3f, 1, .6f},
     &kJazzHarmony, {MODE_DEFAULT, MODE_DEFAULT}, VOICE_SHELL, false, true, .645f, .65f, .7f, 0, false, 0, WG_NONE, FORM_PERIODS, 0},
    // One mode for bars at a time: chords of fourths sliding by step, often
    // over a tonic pedal. Major is the mixolydian mode, minor the dorian.
    {"modal", 4, 1, {0, 0, 0, 0}, 0, 0,
     {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
      0, 0, 0, 0, 0, 0, 1, .6f, .5f, 0, 0, 0, 0},
     .8f, .3f, .8f, .95f, .3f, .7f,
     {1, .6f, .6f, .3f, .5f, .5f}, {.2f, 1, 1},
     &kQuartalHarmony, {MODE_MIXOLYDIAN, MODE_DORIAN}, VOICE_STACK, true, false, 0, .15f, 0, .4f, false, 0, WG_NONE, FORM_PERIODS, 0},
    // A cell in each hand, repeated; the right one grows and shrinks by a
    // note, the chords change every few bars and never cadence. Minor is the
    // natural minor.
    {"minimal", 4, 1, {0, 0, 0, 0}, 0, 0,
     {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
      0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1},
     0, 0, 0, 1, 0, .5f,
     {1, 0, 0, 0, 0, 0}, {0, 1, 1},
     &kPatternHarmony, {MODE_MAJOR, MODE_AEOLIAN}, VOICE_CLOSE, false, true, 0, 0, 0, 0, true, 0, WG_NONE, FORM_PERIODS, 0},
    // Ninth chords sliding in parallel under a five-note tune, spread wide
    // and held by the pedal. Major is the lydian mode, minor the natural
    // minor.
    {"impression", 4, 2, {0, 2, 0, 0}, .6f, 0,
     {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
      0, 0, 0, 0, 0, 0, 0, 0, 0, 1, .7f, .5f, 0},
     1, .3f, .6f, .85f, .4f, 1,
     {1, 1, .7f, 0, .5f, .4f}, {.2f, 1, 1},
     &kPlaningHarmony, {MODE_LYDIAN, MODE_AEOLIAN}, VOICE_SHELL, true, false, 0, .1f, 0, 1, false, 0, WG_NONE, FORM_PERIODS, 0},
    // ---- the second set
    // figW goes on: stride and fifth, slow stride.
    //
    // The left hand leaps between a low bass note and a chord on every
    // beat; over it a syncopated tune, lightly swung.
    {"stride", 4, 2, {0, 2, 0, 0}, .55f, 0,
     {0, 0, 0, 0, 0, .7f, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
      0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, .5f},
     .6f, .9f, .5f, 1.5f, .4f, .15f,
     {1, 0, .4f, .3f, .15f, .8f}, {.3f, 1, .6f},
     0, {0, 0}, VOICE_CLOSE, false, false, .6f, .3f, .3f, 0, false, 2.5f, WG_NONE, FORM_PERIODS, 0},
    // figW goes on: held octave, octaves 3+3+2, octave pulse, root fifth octave.
    //
    // Four chords round and round, one a bar: repeated chords in the right
    // hand, the bass in octaves. Nothing cadences until the piece ends.
    // Minor is the natural minor.
    {"song", 4, 1, {0, 0, 0, 0}, 0, 0,
     {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
      0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, .8f, .7f},
     0, 0, 0, 1, 0, .8f,
     {1, .4f, .6f, .4f, .2f, .6f}, {0, 1, 1},
     &kSongHarmony, {MODE_MAJOR, MODE_AEOLIAN}, VOICE_CLOSE, false, true, 0, 0, 0, 0, false, 0,
     WG_SONG, FORM_LOOP, 0},
    // No pulse to speak of: a few long notes far apart, a low note under
    // them when the chord changes, bars of nothing, the pedal down. Soft.
    // Minor is the natural minor.
    {"drift", 4, 1, {0, 0, 0, 0}, 0, 0,
     {0},
     0, 0, 0, 1, 0, 1,
     {1, 0, 0, 0, 1, 0}, {.2f, 1, 1},
     &kPatternHarmony, {MODE_MAJOR, MODE_AEOLIAN}, VOICE_CLOSE, false, false, 0, 0, 0, 0, false, 0,
     WG_DRIFT, FORM_PERIODS, -8},
    // Single notes far apart all over the keyboard, short ones and a few
    // held, each at its own loudness, with no tonal centre: SCALE picks one
    // of two sets (whole-tone and one note more, or octatonic) and KEY how
    // often a note leaves it.
    {"pointillist", 4, 1, {0, 0, 0, 0}, 0, 0,
     {0},
     0, 0, 0, 1, 0, .35f,
     {1, 0, 0, 0, .5f, .3f}, {.6f, 1, .5f},
     &kPointHarmony, {MODE_WHOLE, MODE_OCTATONIC}, VOICE_STACK, false, false, 0, 0, 0, 0, false, 0,
     WG_POINT, FORM_PERIODS, 0},
    // One unbroken line of fast notes passed from hand to hand: arpeggios
    // up and down the chord, runs, a moving note against a repeated one,
    // the hands in alternation. A full chord where the phrase ends.
    {"toccata", 4, 2, {0, 2, 0, 0}, .7f, .1f,
     {0},
     0, 0, 0, 1, 0, .15f,
     {1, 0, 0, 0, 0, .5f}, {.3f, 1, .8f},
     0, {0, 0}, VOICE_CLOSE, false, false, 0, 0, 0, 0, false, 0,
     WG_TOCCATA, FORM_PERIODS, 0},
    // figW goes on: boogie.
    //
    // Twelve bars round and round: a phrase, the same again over the
    // fourth, and an answer. A boogie figure in the left hand, triplet
    // swing, a tune on five notes with gaps in it, blue notes outside
    // STRICT. Major is the mixolydian mode, minor the natural minor.
    {"blues", 4, 2, {0, 2, 0, 0}, 0, 0,
     {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
      0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1},
     .6f, .7f, 1.6f, 1.25f, .15f, 0,
     {1, 0, .3f, .4f, .1f, .6f}, {0, 1, 0},
     &kBluesHarmony, {MODE_MIXOLYDIAN, MODE_AEOLIAN}, VOICE_SHELL, false, true, .66f, .5f, .9f, .7f, false, 1.2f,
     WG_NONE, FORM_BLUES, 0},
    // Two single lines. The right hand states a figure of one bar, the
    // left hand answers with it a bar later while the right goes on in
    // longer notes, and so on by turns, each statement a step away from
    // the last. No chords, no pedal.
    {"invention", 4, 2, {0, 2, 0, 0}, .6f, 0,
     {0},
     .5f, 1.2f, .3f, 1.4f, 0, 0,
     {1, 0, 0, 0, 0, 0}, {.5f, 1, .6f},
     0, {0, 0}, VOICE_CLOSE, false, false, 0, 0, 0, 0, false, 0,
     WG_INVENTION, FORM_PERIODS, 0},
};
const int kWritingCount = (int)(sizeof(kWritings) / sizeof(kWritings[0]));

// ---- performance styles ----------------------------------------------------

// A performance style is a set of weights on the rules of section 5. The
// controls scale them: RUBATO the timing rules, ENERGY the dynamic ones,
// ARTICULATION and BALANCE the rest.
struct Performer {
    const char* name;
    float archTime;     // phrase arch, tempo
    float archDyn;      // phrase arch, loudness
    float ritard;       // slowing into the last cadence of a period
    float durContrast;  // short notes shorter and softer
    float charge;       // melodic charge
    float punct;        // breath after a group
    float leapGap;      // gap before a leap
    float leadMs;       // melody ahead of the accompaniment
    float legato;       // offset on ARTICULATION
    float jitterMs;     // the hands' own unevenness, in time
    float jitterVel;    // and in loudness
    float pedal;        // 0 = none
    float accent;       // metric accent
    float level;        // offset on the overall loudness, velocity units
    // Zero in the first five styles.
    float pushMs;       // every note this far ahead of the beat (negative: behind it)
    float top;          // the melody brought out over what is under it, velocity units
    float bass;         // the bass brought out
    float rollMs;       // chords of three notes and more spread from the bottom up, this long a note
    float agogicMs;     // a wait before the notes that matter
    float ramp;         // loudness climbs through the phrase and drops away before its end
};

const Performer kPerformers[] = {
    //             archT archD rit  durC chrg punct leap lead legato jitMs jitV pedal accent level
    {"rigid",         0,  .2f, 0,   0,   .2f, 0,    0,   0,   0,     0,    0,   0,    .5f,   0,   0, 0, 0, 0, 0, 0},
    {"singing",      .5f, 1,   .6f, .6f, 1,   .7f,  .5f, 15,  .12f,  4,    2,   .7f,  .7f,   0,   0, 0, 0, 0, 0, 0},
    {"romantic",      1,  1.3f, 1.2f, .8f, 1.2f, 1, .7f, 25,  .18f,  6,    3,   1,    .5f,   2,   0, 0, 0, 0, 0, 0},
    {"nervous",      .5f, 1,   .2f, 1.2f, .8f, .5f, 1,   8,   -.25f, 12,   6,   .2f,  1.3f,  4,   0, 0, 0, 0, 0, 0},
    {"contemplative", .8f, .6f, 1.5f, .4f, .6f, 1.2f, .4f, 20, .1f,  5,    2,   1,    .3f,   -8,   0, 0, 0, 0, 0, 0},
    //             archT archD rit  durC chrg punct leap lead legato jitMs jitV pedal accent level  push top bass roll agog ramp
    // The tune sits behind the beat, soft-edged.
    {"laid back",    .3f, .8f, .5f, .5f, .8f, .8f,  .4f, -24, .1f,   5,    2,   .6f,  .4f,   -2,    -6, 0,  0,   0,   0,   0},
    // Ahead of the beat, the beats marked, the tempo held.
    {"driving",       0,  .6f, 0,   .8f, .6f, .3f,  .3f, 5,   -.05f, 2,    2,   .3f,  1.5f,  5,     10, 0,  2,   0,   0,   0},
    // Quiet, short and dry, the top voice brought out.
    {"light",        .3f, .6f, .3f, 1,   .6f, .6f,  .5f, 10,  -.18f, 3,    3,   0,    .4f,   -10,   0,  6,  -3,  0,   0,   0},
    // Loud, the bass brought out, chords rolled from the bottom, the pedal down.
    {"heavy",        .5f, 1,   1,   .3f, .8f, .5f,  .3f, 0,   .15f,  4,    2,   1,    1,     10,    -4, 0,  7,   22,  0,   0},
    // A small wait before the notes that matter.
    {"hesitant",     .7f, .7f, 1.2f, .5f, .8f, 1.3f, 1,  12,  .05f,  8,    3,   .7f,  .3f,   -3,    0,  0,  0,   0,   55,  0},
    // A long climb to the phrase's peak, then suddenly soft.
    {"dramatic",     .8f, .6f, 1.4f, .8f, 1.3f, .9f, .8f, 18, .12f,  5,    3,   .9f,  .8f,   3,     0,  3,  2,   0,   0,   1.1f},
};
const int kPerformerCount = (int)(sizeof(kPerformers) / sizeof(kPerformers[0]));

} // namespace lusor
