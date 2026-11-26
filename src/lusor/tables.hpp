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
    int semis[4];  // from the tonic, root first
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
    FT8 = 64    // the top tone an octave up
};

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
};

enum FigureId {
    F_BROKEN_TRIAD = 0, F_BROKEN_OCT, F_BASS_CHORD, F_BLOCK_HALF, F_BLOCK_WHOLE,
    F_STRIDE, F_ROLLED, F_WIDE, F_DRONE, F_REPEAT, F_WALK, F_ARP_UP, F_CHORALE,
    F_WALTZ, F_WALTZ_WIDE, F_WALTZ_ARP, F_WALTZ_HELD,
    F_COUNT
};

//                                   melody arp  chord rep  rest climax
const Figure kFigures[F_COUNT] = {
    {"broken triad", 4, 8,
     {{0, .5f, FB}, {.5f, .5f, FT}, {1, .5f, FM}, {1.5f, .5f, FT},
      {2, .5f, FB}, {2.5f, .5f, FT}, {3, .5f, FM}, {3.5f, .5f, FT}},
     {1, .3f, 0, .3f, 0, .2f}, false},
    {"broken octaves", 4, 8,
     {{0, .5f, FB}, {.5f, .5f, FB8}, {1, .5f, FB}, {1.5f, .5f, FB8},
      {2, .5f, FB}, {2.5f, .5f, FB8}, {3, .5f, FB}, {3.5f, .5f, FB8}},
     {.4f, .2f, 0, .6f, 0, .8f}, false},
    {"bass and chord", 4, 4,
     {{0, 1, FB}, {1, 1, FM | FT}, {2, 1, FB}, {3, 1, FM | FT}},
     {1, 0, .4f, .3f, 0, .4f}, false},
    {"block chords", 4, 2,
     {{0, 2, FB | FM | FT}, {2, 2, FB | FM | FT}},
     {.5f, 0, 1, .2f, .3f, .6f}, false},
    {"held chord", 4, 1,
     {{0, 4, FB | FM | FT}},
     {.3f, 0, .7f, 0, 1, 0}, false},
    {"stride", 4, 4,
     {{0, 1, FLO}, {1, 1, FM | FT}, {2, 1, FB}, {3, 1, FM | FT}},
     {.6f, 0, .3f, .2f, 0, 1}, false},
    {"rolled arpeggio", 4, 8,
     {{0, .5f, FB}, {.5f, .5f, FT}, {1, .5f, FB8}, {1.5f, .5f, FM8},
      {2, .5f, FT8}, {2.5f, .5f, FM8}, {3, .5f, FB8}, {3.5f, .5f, FT}},
     {.5f, 1, 0, 0, 0, .6f}, true},
    {"wide broken chord", 4, 8,
     {{0, .5f, FB}, {.5f, .5f, FT}, {1, .5f, FM8}, {1.5f, .5f, FT},
      {2, .5f, FB}, {2.5f, .5f, FT}, {3, .5f, FM8}, {3.5f, .5f, FT}},
     {.8f, 1, 0, 0, 0, .2f}, true},
    {"drone", 4, 1,
     {{0, 4, FB | FT}},
     {.1f, 0, .2f, 0, 1, 0}, false},
    {"repeated chords", 4, 8,
     {{0, .5f, FB | FM | FT}, {.5f, .5f, FM | FT}, {1, .5f, FM | FT}, {1.5f, .5f, FM | FT},
      {2, .5f, FB | FM | FT}, {2.5f, .5f, FM | FT}, {3, .5f, FM | FT}, {3.5f, .5f, FM | FT}},
     {.3f, 0, .4f, 1, 0, .8f}, false},
    {"walking bass", 4, 4,
     {{0, 1, FB}, {1, 1, FM}, {2, 1, FT}, {3, 1, FM}},
     {.6f, 0, .3f, .2f, .3f, 0}, false},
    {"rising arpeggio", 4, 8,
     {{0, .5f, FB}, {.5f, .5f, FM}, {1, .5f, FT}, {1.5f, .5f, FB8},
      {2, .5f, FM8}, {2.5f, .5f, FB8}, {3, .5f, FT}, {3.5f, .5f, FM}},
     {.6f, 1, 0, 0, 0, .4f}, true},
    // Bass and tenor of a four-part setting: two voices on every beat.
    {"chorale", 4, 4,
     {{0, 1, FB | FT}, {1, 1, FB | FT}, {2, 1, FB | FT}, {3, 1, FB | FT}},
     {1, 0, 1, .3f, .5f, 1}, false},
    {"waltz", 3, 3,
     {{0, 1, FB}, {1, 1, FM | FT}, {2, 1, FM | FT}},
     {1, 0, .6f, .6f, 0, .6f}, false},
    {"wide waltz", 3, 3,
     {{0, 1, FLO}, {1, 1, FM | FT}, {2, 1, FM | FT}},
     {.6f, 0, .4f, .3f, 0, 1}, true},
    {"waltz arpeggio", 3, 6,
     {{0, .5f, FB}, {.5f, .5f, FT}, {1, .5f, FM8}, {1.5f, .5f, FT8},
      {2, .5f, FM8}, {2.5f, .5f, FT}},
     {.6f, 1, 0, 0, 0, .4f}, true},
    {"held waltz chord", 3, 1,
     {{0, 3, FB | FM | FT}},
     {.2f, 0, .6f, 0, 1, 0}, false},
};

// Notes a beat, for matching a figure to DENSITY.
inline float figureRate(const Figure& f) {
    int notes = 0;
    for (int i = 0; i < f.n; ++i)
        for (int b = 0; b < 7; ++b)
            if (f.steps[i].mask & (1 << b)) ++notes;
    return (float)notes / (float)f.beats;
}

// ---- melody rhythm ---------------------------------------------------------

enum CellFlags { CELL_DOTTED = 1, CELL_FAST = 2, CELL_REST = 4 };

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
};
const int kCellCount = (int)(sizeof(kCells) / sizeof(kCells[0]));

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
};

const Writing kWritings[] = {
    // Four parts in even notes, a chord on every beat.
    {"chorale", 4, 4, {0, 1, 2, 3}, .3f, .35f,
     {0, 0, 0, .3f, .2f, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0},
     .3f, 0, 0, .85f, 1, .4f,
     {1, 0, 1, 0, .2f, .5f}, {.6f, 1, .3f}},
    // A tune over a broken-chord bass, two chords a bar at most.
    {"sonatina", 4, 2, {0, 2, 0, 0}, .7f, .25f,
     {1, .3f, .6f, .3f, .15f, 0, 0, 0, .1f, .3f, .3f, .4f, 0, 0, 0, 0, 0},
     .8f, .7f, .6f, 1.25f, .1f, .3f,
     {1, .4f, .3f, .5f, .3f, .6f}, {.5f, 1, .5f}},
    // A slow tune over wide rolled chords held by the pedal.
    {"nocturne", 4, 2, {0, 2, 0, 0}, .85f, .15f,
     {0, 0, 0, 0, .2f, .1f, 1, 1, .15f, 0, 0, .5f, 0, 0, 0, 0, 0},
     1, .3f, .4f, .9f, .15f, 1,
     {1, 1, .2f, .1f, .4f, .5f}, {.2f, 1, 1}},
    // Three in a bar: a bass, then the chord twice.
    {"waltz", 3, 2, {0, 2, 0, 0}, .92f, .15f,
     {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, .6f, .4f, .2f},
     .8f, .2f, .3f, 1.1f, .2f, .8f,
     {1, .5f, .3f, .2f, .3f, .6f}, {.3f, 1, .8f}},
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
};

const Performer kPerformers[] = {
    //             archT archD rit  durC chrg punct leap lead legato jitMs jitV pedal accent level
    {"rigid",         0,  .2f, 0,   0,   .2f, 0,    0,   0,   0,     0,    0,   0,    .5f,   0},
    {"singing",      .5f, 1,   .6f, .6f, 1,   .7f,  .5f, 15,  .12f,  4,    2,   .7f,  .7f,   0},
    {"romantic",      1,  1.3f, 1.2f, .8f, 1.2f, 1, .7f, 25,  .18f,  6,    3,   1,    .5f,   2},
    {"nervous",      .5f, 1,   .2f, 1.2f, .8f, .5f, 1,   8,   -.25f, 12,   6,   .2f,  1.3f,  4},
    {"contemplative", .8f, .6f, 1.5f, .4f, .6f, 1.2f, .4f, 20, .1f,  5,    2,   1,    .3f,   -8},
};
const int kPerformerCount = (int)(sizeof(kPerformers) / sizeof(kPerformers[0]));

} // namespace lusor
