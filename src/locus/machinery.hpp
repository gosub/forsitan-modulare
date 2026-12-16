// locus - Machinery, after Farnell chapters 43 and 44.
//
// A machine is a deterministic chain of events (ch. 43): one master shaft,
// and mechanisms geared to it, each turning at a rational ratio of the
// shaft and striking at fixed points of its own turn. Everything is driven
// by the same phase, so the strikes stay locked to one another and the
// rhythm repeats exactly; POLY brings in more mechanisms with ratios that
// grow less simple (1, 2, 3/2, 4/3, 5/4 ...), so the pattern goes from a
// pulse to a polyrhythm that takes many turns to come round.
//
// A strike is Farnell's metal click turned around: a noise burst under a
// fast decay (how fast is IMPACT: a hard strike is short and bright, a soft
// one long and dull) rings the mechanism's own modes, its body. Each strike
// may carry a microstructure of further clicks a few ms behind (ch. 43: a
// tick is dozens of small events, always the same), and a per-strike
// retuning, so one mechanism can tick and tock. RATTLE lets a loose part
// bounce after a strike, the gaps shrinking as a ball's do, and makes it
// chatter by itself as the machine shakes. Some mechanisms also breathe a
// band of noise over part of their turn: a pump's suction, a cutting tool,
// a press letting go of its air.
//
// Under it the driving motor of ch. 44: a phasor whose quartic decay
// gates bandpassed noise (the brushes) and a 1 / (1 + k cos^2) pulse train
// at four times the rotor (the stator), slowed and pushed harder by LOAD.
// Everything also feeds a housing, Farnell's box of two delays in partial
// feedback with a band in each path, heard as a Bed: the clock case, the
// pump house, the factory hall.
#pragma once

#include "engine.hpp"
#include "gens.hpp"

namespace locus {

struct Machinery : Engine {
    const char* name() const override { return "Machinery"; }
    const char* family() const override { return "City and machines"; }
    const char* amountLabel() const override { return "speed"; }
    const char* paramLabel(int i) const override {
        static const char* l[4] = {"load", "poly", "impact", "rattle"};
        return l[i];
    }
    int variantCount() const override { return 5; }
    const char* variantName(int v) const override {
        static const char* n[5] = {"Factory", "Workshop", "Pump", "Clockwork", "Press"};
        return n[v];
    }
    float trim() const override {
        static const float t[5] = {2.4f, 3.0f, 1.19f, 2.9f, 1.8f};
        return t[variant];
    }

    static const int kMechs = 6, kHits = 8, kSub = 3;

    // one strike point of a mechanism's turn
    struct Hit { float at, amp, fmul; };
    // the description of a mechanism
    struct MechDef {
        float ratio;
        int nHits;
        Hit hit[kHits];
        float f[3], dec[3], g[3];   // body modes
        float sub[kSub];            // microstructure: delays in ms, 0 = none
        float hard;                 // the strike's own hardness, 0..1
        float scrape, s0, s1, sHz, sQ; // breathing noise over [s0, s1) of the turn
        float az, factor;
        float level;
    };
    struct VarDef {
        float lo, hi;          // shaft rate range, Hz
        float motorRatio;      // the motor's rotor against the shaft
        float motorLevel;
        float housing[2];      // housing delays, ms
        float housingHz[2];
        float housingFb;
        float housingLevel;
        float rattleHz;        // the loose part's ring
        MechDef m[kMechs];
    };

    static const VarDef& def(int v) {
        // at, amp, fmul
        #define H(a, b, c) {a, b, c}
        #define NOH {0.f, 0.f, 1.f}
        static const VarDef d[5] = {
            // Factory: a hall of presses, conveyors and ratchets around a
            // low drive
            {0.6f, 4.f, 16.f, 0.06f, {37.f, 53.f}, {420.f, 310.f}, 0.5f, 0.35f, 3100.f, {
                {1.f, 2, {H(0.f, 1.f, 1.f), H(0.5f, 0.45f, 1.3f), NOH, NOH, NOH, NOH, NOH, NOH},
                 {170.f, 410.f, 1150.f}, {0.35f, 0.2f, 0.1f}, {1.f, 0.6f, 0.35f}, {6.f, 0.f, 0.f}, 0.4f,
                 0.f, 0.f, 0.f, 0.f, 1.f, -0.45f, 1.f, 1.f},
                {2.f, 1, {H(0.25f, 0.7f, 1.f), NOH, NOH, NOH, NOH, NOH, NOH, NOH},
                 {880.f, 2150.f, 3350.f}, {0.12f, 0.08f, 0.05f}, {1.f, 0.7f, 0.4f}, {3.f, 9.f, 0.f}, 0.7f,
                 0.25f, 0.f, 1.f, 1500.f, 0.8f, 0.45f, 1.1f, 0.6f},
                {1.5f, 2, {H(0.f, 0.6f, 1.f), H(0.08f, 0.3f, 1.1f), NOH, NOH, NOH, NOH, NOH, NOH},
                 {2450.f, 3720.f, 5150.f}, {0.07f, 0.05f, 0.04f}, {1.f, 0.8f, 0.5f}, {2.f, 0.f, 0.f}, 0.85f,
                 0.f, 0.f, 0.f, 0.f, 1.f, 0.1f, 1.3f, 0.5f},
                {4.f / 3.f, 1, {H(0.6f, 0.9f, 1.f), NOH, NOH, NOH, NOH, NOH, NOH, NOH},
                 {78.f, 165.f, 330.f}, {0.5f, 0.3f, 0.15f}, {1.f, 0.6f, 0.4f}, {11.f, 0.f, 0.f}, 0.3f,
                 0.f, 0.f, 0.f, 0.f, 1.f, -0.2f, 1.7f, 1.2f},
                {3.f, 3, {H(0.f, 0.4f, 1.f), H(0.333f, 0.35f, 1.f), H(0.667f, 0.4f, 1.05f), NOH, NOH, NOH, NOH, NOH},
                 {1480.f, 3080.f, 4420.f}, {0.06f, 0.05f, 0.03f}, {1.f, 0.6f, 0.5f}, {0.f, 0.f, 0.f}, 0.8f,
                 0.f, 0.f, 0.f, 0.f, 1.f, 0.75f, 1.4f, 0.45f},
                {5.f / 4.f, 2, {H(0.1f, 0.8f, 1.f), H(0.35f, 0.5f, 0.8f), NOH, NOH, NOH, NOH, NOH, NOH},
                 {310.f, 760.f, 1620.f}, {0.3f, 0.18f, 0.1f}, {1.f, 0.7f, 0.4f}, {4.f, 13.f, 0.f}, 0.5f,
                 0.f, 0.f, 0.f, 0.f, 1.f, -0.8f, 2.1f, 0.8f},
            }},
            // Workshop: a lathe and a drill press; the tool cuts on every
            // turn, a belt slaps, a gear chatters, the motor whines higher
            {0.8f, 6.f, 9.f, 0.055f, {11.f, 15.f}, {900.f, 650.f}, 0.4f, 0.25f, 4200.f, {
                {1.f, 1, {H(0.f, 0.5f, 1.f), NOH, NOH, NOH, NOH, NOH, NOH, NOH},
                 {140.f, 290.f, 620.f}, {0.15f, 0.1f, 0.06f}, {1.f, 0.6f, 0.3f}, {0.f, 0.f, 0.f}, 0.3f,
                 0.45f, 0.f, 1.f, 3200.f, 2.5f, -0.3f, 0.9f, 1.f},
                {7.f, 1, {H(0.f, 0.25f, 1.f), NOH, NOH, NOH, NOH, NOH, NOH, NOH},
                 {2900.f, 4300.f, 6100.f}, {0.04f, 0.03f, 0.02f}, {1.f, 0.6f, 0.4f}, {0.f, 0.f, 0.f}, 0.9f,
                 0.f, 0.f, 0.f, 0.f, 1.f, 0.3f, 1.f, 0.5f},
                {2.f, 1, {H(0.5f, 0.6f, 1.f), NOH, NOH, NOH, NOH, NOH, NOH, NOH},
                 {520.f, 1240.f, 2600.f}, {0.1f, 0.07f, 0.04f}, {1.f, 0.6f, 0.4f}, {2.5f, 0.f, 0.f}, 0.6f,
                 0.f, 0.f, 0.f, 0.f, 1.f, 0.6f, 1.1f, 0.7f},
                {3.f / 2.f, 2, {H(0.f, 0.7f, 1.f), H(0.12f, 0.4f, 1.2f), NOH, NOH, NOH, NOH, NOH, NOH},
                 {1100.f, 2650.f, 3900.f}, {0.12f, 0.08f, 0.05f}, {1.f, 0.7f, 0.4f}, {4.f, 0.f, 0.f}, 0.75f,
                 0.f, 0.f, 0.f, 0.f, 1.f, -0.7f, 1.3f, 0.7f},
                {1.f / 3.f, 1, {H(0.3f, 1.f, 1.f), NOH, NOH, NOH, NOH, NOH, NOH, NOH},
                 {230.f, 590.f, 1500.f}, {0.4f, 0.25f, 0.12f}, {1.f, 0.7f, 0.5f}, {7.f, 15.f, 0.f}, 0.55f,
                 0.f, 0.f, 0.f, 0.f, 1.f, 0.05f, 1.5f, 0.9f},
                {5.f / 3.f, 1, {H(0.75f, 0.5f, 1.f), NOH, NOH, NOH, NOH, NOH, NOH, NOH},
                 {1800.f, 2900.f, 4700.f}, {0.08f, 0.06f, 0.04f}, {1.f, 0.8f, 0.5f}, {1.5f, 0.f, 0.f}, 0.8f,
                 0.f, 0.f, 0.f, 0.f, 1.f, 0.85f, 1.6f, 0.5f},
            }},
            // Pump: a piston pump, suction and delivery each with a valve's
            // clack and a hydraulic knock; more pumps join slightly out of
            // step, as on a pumping station
            {0.4f, 2.5f, 24.f, 0.13f, {6.f, 8.5f}, {260.f, 190.f}, 0.55f, 0.4f, 2300.f, {
                {1.f, 3, {H(0.f, 0.9f, 1.f), H(0.03f, 0.5f, 3.2f), H(0.5f, 0.6f, 1.25f), NOH, NOH, NOH, NOH, NOH},
                 {58.f, 125.f, 640.f}, {0.25f, 0.15f, 0.06f}, {1.f, 0.7f, 0.5f}, {5.f, 0.f, 0.f}, 0.35f,
                 1.f, 0.02f, 0.48f, 380.f, 1.2f, -0.1f, 1.f, 1.f},
                {1.f, 3, {H(0.5f, 0.85f, 1.f), H(0.53f, 0.45f, 3.f), H(0.f, 0.55f, 1.3f), NOH, NOH, NOH, NOH, NOH},
                 {54.f, 118.f, 700.f}, {0.25f, 0.15f, 0.06f}, {1.f, 0.7f, 0.5f}, {5.5f, 0.f, 0.f}, 0.35f,
                 0.9f, 0.52f, 0.98f, 420.f, 1.2f, 0.25f, 1.15f, 0.8f},
                {0.93f, 2, {H(0.1f, 0.8f, 1.f), H(0.6f, 0.5f, 1.4f), NOH, NOH, NOH, NOH, NOH, NOH},
                 {62.f, 140.f, 560.f}, {0.25f, 0.15f, 0.06f}, {1.f, 0.7f, 0.5f}, {4.f, 0.f, 0.f}, 0.35f,
                 0.8f, 0.1f, 0.6f, 330.f, 1.2f, -0.6f, 1.6f, 0.8f},
                {1.12f, 2, {H(0.3f, 0.8f, 1.f), H(0.8f, 0.5f, 1.3f), NOH, NOH, NOH, NOH, NOH, NOH},
                 {50.f, 110.f, 760.f}, {0.25f, 0.15f, 0.06f}, {1.f, 0.7f, 0.5f}, {6.f, 0.f, 0.f}, 0.35f,
                 0.8f, 0.3f, 0.8f, 450.f, 1.2f, 0.65f, 1.8f, 0.7f},
                {4.f, 1, {H(0.2f, 0.4f, 1.f), NOH, NOH, NOH, NOH, NOH, NOH, NOH},
                 {1900.f, 2800.f, 4100.f}, {0.05f, 0.04f, 0.03f}, {1.f, 0.6f, 0.4f}, {0.f, 0.f, 0.f}, 0.8f,
                 0.f, 0.f, 0.f, 0.f, 1.f, 0.f, 1.f, 0.4f},
                {0.5f, 1, {H(0.75f, 0.9f, 1.f), NOH, NOH, NOH, NOH, NOH, NOH, NOH},
                 {85.f, 210.f, 520.f}, {0.6f, 0.4f, 0.2f}, {1.f, 0.6f, 0.4f}, {9.f, 0.f, 0.f}, 0.3f,
                 0.f, 0.f, 0.f, 0.f, 1.f, -0.35f, 2.2f, 0.9f},
            }},
            // Clockwork: a clock is an eight-beat cycle (ch. 43): the
            // escapement on every beat, alternating its two bright rings
            // (8 and 10 kHz scaled per clock), tick 1 on beats 1 and 5,
            // tick 2 on 3 and 7, the hand's clunk once a turn. POLY fills
            // the shop with more clocks, each its own size and rate.
            {2.f, 9.f, 0.f, 0.f, {1.1f, 1.45f}, {900.f, 690.f}, 0.3f, 0.6f, 6200.f, {
                {1.f / 8.f, 8, {H(0.f, 1.f, 0.6f), H(0.125f, 0.3f, 1.25f), H(0.25f, 0.8f, 0.45f), H(0.375f, 0.3f, 1.25f),
                                H(0.5f, 1.f, 0.6f), H(0.625f, 0.3f, 1.25f), H(0.75f, 0.8f, 0.45f), H(0.875f, 0.3f, 1.f)},
                 {8000.f, 5300.f, 3700.f}, {0.03f, 0.025f, 0.04f}, {0.7f, 1.f, 0.8f}, {1.8f, 4.2f, 7.f}, 0.9f,
                 0.f, 0.f, 0.f, 0.f, 1.f, -0.15f, 0.7f, 1.f},
                {1.f / 8.f * 0.75f, 6, {H(0.f, 1.f, 0.5f), H(0.167f, 0.35f, 1.f), H(0.333f, 0.35f, 1.2f), H(0.5f, 0.9f, 0.45f),
                                       H(0.667f, 0.35f, 1.f), H(0.833f, 0.35f, 1.2f), NOH, NOH},
                 {5200.f, 3300.f, 2100.f}, {0.05f, 0.04f, 0.07f}, {0.7f, 1.f, 0.8f}, {2.5f, 6.f, 9.f}, 0.85f,
                 0.f, 0.f, 0.f, 0.f, 1.f, 0.55f, 1.1f, 1.f},
                {1.f / 8.f * 1.6f, 4, {H(0.f, 1.f, 0.6f), H(0.25f, 0.4f, 1.15f), H(0.5f, 0.9f, 0.55f), H(0.75f, 0.4f, 1.15f),
                                      NOH, NOH, NOH, NOH},
                 {9500.f, 6400.f, 4600.f}, {0.02f, 0.02f, 0.03f}, {0.7f, 1.f, 0.8f}, {1.2f, 2.9f, 0.f}, 0.95f,
                 0.f, 0.f, 0.f, 0.f, 1.f, -0.6f, 1.2f, 0.8f},
                {1.f / 8.f * 0.5f, 4, {H(0.f, 1.f, 0.5f), H(0.25f, 0.5f, 1.f), H(0.5f, 0.9f, 0.6f), H(0.75f, 0.5f, 1.f),
                                      NOH, NOH, NOH, NOH},
                 {2600.f, 1700.f, 1100.f}, {0.12f, 0.1f, 0.15f}, {0.7f, 1.f, 0.9f}, {3.f, 8.f, 13.f}, 0.7f,
                 0.f, 0.f, 0.f, 0.f, 1.f, 0.2f, 1.5f, 1.f},
                {1.f / 8.f * 1.33f, 8, {H(0.f, 1.f, 0.6f), H(0.125f, 0.3f, 1.25f), H(0.25f, 0.8f, 0.45f), H(0.375f, 0.3f, 1.25f),
                                       H(0.5f, 1.f, 0.6f), H(0.625f, 0.3f, 1.25f), H(0.75f, 0.8f, 0.45f), H(0.875f, 0.3f, 1.f)},
                 {7100.f, 4700.f, 3200.f}, {0.03f, 0.03f, 0.05f}, {0.7f, 1.f, 0.8f}, {2.f, 5.f, 0.f}, 0.9f,
                 0.f, 0.f, 0.f, 0.f, 1.f, 0.85f, 1.4f, 0.8f},
                // the hand's clunk, once a second at the default rate
                {1.f / 4.5f, 1, {H(0.f, 1.f, 1.f), NOH, NOH, NOH, NOH, NOH, NOH, NOH},
                 {1250.f, 2300.f, 640.f}, {0.08f, 0.06f, 0.12f}, {1.f, 0.6f, 0.6f}, {0.f, 0.f, 0.f}, 0.5f,
                 0.f, 0.f, 0.f, 0.f, 1.f, -0.1f, 0.75f, 0.35f},
            }},
            // Press: a slow stamping press. The flywheel whirs, the ram
            // comes down (a deep thump, then the die ringing), the air lets
            // go, the clutch clacks; more presses down the hall
            {0.2f, 1.2f, 22.f, 0.075f, {29.f, 41.f}, {240.f, 180.f}, 0.55f, 0.45f, 2600.f, {
                {1.f, 2, {H(0.f, 1.f, 1.f), H(0.55f, 0.35f, 9.f), NOH, NOH, NOH, NOH, NOH, NOH},
                 {46.f, 104.f, 230.f}, {0.9f, 0.6f, 0.35f}, {1.f, 0.7f, 0.5f}, {7.f, 16.f, 0.f}, 0.35f,
                 0.18f, 0.06f, 0.32f, 2800.f, 0.7f, 0.f, 1.f, 1.3f},
                {1.f, 1, {H(0.008f, 0.5f, 1.f), NOH, NOH, NOH, NOH, NOH, NOH, NOH},
                 {640.f, 1630.f, 2810.f}, {0.6f, 0.45f, 0.3f}, {1.f, 0.7f, 0.6f}, {0.f, 0.f, 0.f}, 0.8f,
                 0.f, 0.f, 0.f, 0.f, 1.f, 0.15f, 1.f, 0.3f},
                {0.75f, 2, {H(0.3f, 1.f, 1.f), H(0.8f, 0.35f, 8.f), NOH, NOH, NOH, NOH, NOH, NOH},
                 {52.f, 118.f, 270.f}, {0.9f, 0.6f, 0.35f}, {1.f, 0.7f, 0.5f}, {6.f, 0.f, 0.f}, 0.35f,
                 0.15f, 0.36f, 0.6f, 2500.f, 0.7f, -0.55f, 1.7f, 1.1f},
                {1.25f, 2, {H(0.6f, 1.f, 1.f), H(0.1f, 0.35f, 8.5f), NOH, NOH, NOH, NOH, NOH, NOH},
                 {41.f, 96.f, 215.f}, {0.9f, 0.6f, 0.35f}, {1.f, 0.7f, 0.5f}, {8.f, 0.f, 0.f}, 0.35f,
                 0.15f, 0.66f, 0.9f, 3100.f, 0.7f, 0.6f, 2.f, 1.1f},
                {2.f, 1, {H(0.42f, 0.5f, 1.f), NOH, NOH, NOH, NOH, NOH, NOH, NOH},
                 {380.f, 920.f, 2100.f}, {0.25f, 0.15f, 0.1f}, {1.f, 0.7f, 0.4f}, {3.f, 0.f, 0.f}, 0.6f,
                 0.f, 0.f, 0.f, 0.f, 1.f, -0.85f, 1.4f, 0.6f},
                {2.f / 3.f, 1, {H(0.9f, 1.f, 1.f), NOH, NOH, NOH, NOH, NOH, NOH, NOH},
                 {36.f, 85.f, 190.f}, {1.1f, 0.7f, 0.4f}, {1.f, 0.7f, 0.5f}, {10.f, 0.f, 0.f}, 0.3f,
                 0.f, 0.f, 0.f, 0.f, 1.f, 0.35f, 2.4f, 1.f},
            }},
        };
        #undef H
        #undef NOH
        return d[v];
    }

    struct Mech {
        float phase = 0.f;
        float fScale = 1.f;        // this machine's size, drawn at reset
        Mode body[3];              // the part itself
        Mode aux[3];               // its other parts, retuned per strike
        float curMul = 0.f;        // the retuning aux has now
        bool toAux = false;
        float env = 0.f, envDec = 0.f, excAmp = 0.f;
        OnePole excLp;
        float subLeft[kSub];       // samples until each microstructure click
        float subAmp;
        // the loose part
        Mode loose[2];
        int bounces = 0;
        float bounceIn = 0.f, bounceGap = 0.f, bounceAmp = 0.f, looseEnv = 0.f;
        float chatter = 0.f;
        // the breathing noise
        Svf band;
        Spot spot;
    };
    Mech mech[kMechs];

    // the motor
    float mPh = 0.f;
    Svf brushBand;
    Spot motorSpot;
    OnePole motorLp;
    // the housing
    static const int kHouse = 32768; // 85 ms at 384 kHz
    Ring<kHouse> hA, hB;
    PdBp hBandA, hBandB;
    OnePole houseHp;
    Bed room;
    float houseIn = 0.f;

    int variant = 0;
    float shaftHz = 1.f, load = 0.5f, poly = 0.5f, impact = 0.5f, rattle = 0.5f;
    int active = 3;
    float dA = 100.f, dB = 100.f;
    float excDec = 0.f, excCut = 4000.f, excGain = 1.f;
    float hard = 0.5f;
    float motorHz = 25.f, motorGain = 0.f;
    float mechLevel[kMechs];
    float tunedImpact = -1.f;

    void tune(Context& ctx, Mode* b, Mech& m, const MechDef& md, float mul) {
        // the modes ring longer for a hard strike, shorter for a dull one
        float dk = 0.6f + 0.9f * impact;
        for (int k = 0; k < 3; k++) {
            float hz = md.f[k] * m.fScale * mul;
            b[k].set(ctx.sr, hz, md.dec[k] * dk, md.g[k]);
        }
    }

    void reset(Context& ctx, int var) override {
        variant = var;
        float sr = ctx.sr;
        Rng& rng = *ctx.rng;
        const VarDef& vd = def(var);
        impact = 0.5f;
        tunedImpact = -1.f;
        for (int i = 0; i < kMechs; i++) {
            Mech& m = mech[i];
            const MechDef& md = vd.m[i];
            m.phase = rng.uni() * 0.02f;   // they start nearly together
            m.fScale = rng.range(0.93f, 1.07f);
            for (int k = 0; k < 3; k++) { m.body[k].reset(); m.aux[k].reset(); }
            m.curMul = 0.f;
            m.toAux = false;
            tune(ctx, m.body, m, md, 1.f);
            m.env = 0.f; m.envDec = 0.f; m.excAmp = 0.f;
            m.excLp.reset();
            for (int k = 0; k < kSub; k++) m.subLeft[k] = -1.f;
            m.subAmp = 0.f;
            for (int k = 0; k < 2; k++) m.loose[k].reset();
            float lh = vd.rattleHz * rng.range(0.8f, 1.25f);
            m.loose[0].set(sr, lh, 0.05f, 1.f);
            m.loose[1].set(sr, lh * rng.range(1.4f, 1.9f), 0.035f, 0.7f);
            m.bounces = 0; m.bounceIn = 0.f; m.bounceGap = 0.f; m.bounceAmp = 0.f; m.looseEnv = 0.f;
            m.chatter = rng.uni();
            m.band.reset();
            m.band.set(sr, std::max(50.f, md.sHz) * m.fScale, md.sQ);
            m.spot.reset();
            m.spot.update(*ctx.space, md.az + rng.range(-0.08f, 0.08f), md.factor * rng.range(0.9f, 1.1f), true);
            mechLevel[i] = 0.f;
        }
        mPh = rng.uni();
        brushBand.reset();
        brushBand.set(sr, 4000.f, 0.7f);
        motorSpot.reset();
        motorSpot.update(*ctx.space, rng.range(-0.2f, 0.2f), 1.1f, true);
        motorLp.reset();
        motorLp.setFreq(sr, 2500.f);
        hA.clear(); hB.clear();
        hBandA.reset(); hBandB.reset();
        hBandA.set(sr, vd.housingHz[0], 3.f);
        hBandB.set(sr, vd.housingHz[1], 3.f);
        houseHp.reset();
        houseHp.setFreq(sr, 40.f);
        room.reset();
        room.update(*ctx.space, 1.1f, 1.f);
        dA = vd.housing[0] * 0.001f * sr * rng.range(0.95f, 1.05f);
        dB = vd.housing[1] * 0.001f * sr * rng.range(0.95f, 1.05f);
        houseIn = 0.f;
    }

    void control(Context& ctx, const Controls& c) override {
        const VarDef& vd = def(variant);
        float sr = ctx.sr;
        load = c.p[0];
        poly = c.p[1];
        impact = c.p[2];
        rattle = c.p[3];
        // load drags the shaft
        shaftHz = expmap(c.amount, vd.lo, vd.hi) * (1.f - 0.08f * load);
        active = 1 + (int)(poly * (kMechs - 1) + 0.5f);
        // the strike: a hard one is a short bright burst, a soft one longer
        // and dull
        float excT = expmap(1.f - impact, 0.00025f, 0.008f);
        excDec = std::exp(-6.9f / (excT * sr));
        // a mode takes in energy by the burst's length: keep the loudness
        excGain = std::min(2.5f, std::pow(0.0014f / excT, 0.7f));
        excCut = expmap(impact, 700.f, 16000.f);
        motorHz = shaftHz * vd.motorRatio;
        motorGain = vd.motorLevel * (0.4f + 1.2f * load);
        // mechanisms fade in and out as POLY crosses them
        for (int i = 0; i < kMechs; i++) {
            float t = clampf(poly * (kMechs - 1) + 1.f - i, 0.f, 1.f);
            mechLevel[i] = i == 0 ? 1.f : t;
            Mech& m = mech[i];
            m.excLp.setFreq(sr, excCut * (0.5f + vd.m[i].hard));
            m.spot.update(*ctx.space, vd.m[i].az, vd.m[i].factor);
        }
        room.update(*ctx.space, 1.1f, 1.f);
        if (std::fabs(impact - tunedImpact) > 0.01f) {
            tunedImpact = impact;
            for (int i = 0; i < kMechs; i++) {
                tune(ctx, mech[i].body, mech[i], vd.m[i], 1.f);
                if (mech[i].curMul > 0.f) tune(ctx, mech[i].aux, mech[i], vd.m[i], mech[i].curMul);
            }
        }
    }

    void strike(Context& ctx, Mech& m, const MechDef& md, float amp, float mul) {
        Rng& rng = *ctx.rng;
        m.toAux = mul != 1.f;
        if (m.toAux && mul != m.curMul) { tune(ctx, m.aux, m, md, mul); m.curMul = mul; }
        m.env = 1.f;
        m.excAmp = amp * (0.85f + 0.3f * rng.uni()) * (0.6f + 0.8f * load) * excGain;
        float sr = ctx.sr;
        for (int k = 0; k < kSub; k++) m.subLeft[k] = md.sub[k] > 0.f ? md.sub[k] * 0.001f * sr * rng.range(0.97f, 1.03f) : -1.f;
        m.subAmp = m.excAmp;
        // a loose part jumps
        if (rattle > 0.02f && rng.chance(rattle * 0.9f)) {
            m.bounces = 2 + (int)(rattle * 6.f) + rng.below(3);
            m.bounceGap = rng.range(0.025f, 0.06f) * sr;
            m.bounceIn = m.bounceGap * rng.range(0.3f, 0.6f);
            m.bounceAmp = 0.5f * m.excAmp * rattle;
        }
    }

    void process(Context& ctx, Bus& bus) override {
        float sr = ctx.sr;
        Rng& rng = *ctx.rng;
        const VarDef& vd = def(variant);
        float inc = shaftHz / sr;
        float mInc = motorHz / sr;
        float looseDec = std::exp(-6.9f / (0.003f * sr));
        float houseFb = vd.housingFb;
        float hLevel = vd.housingLevel;
        // how much the machine shakes: the loose parts chatter by themselves
        float chatterRate = rattle * rattle * (3.f + 6.f * load) * std::min(4.f, shaftHz);

        for (int n = 0; n < kBlock; n++) {
            float houseSum = 0.f;
            for (int i = 0; i < active; i++) {
                Mech& m = mech[i];
                const MechDef& md = vd.m[i];
                float p0 = m.phase;
                float p1 = p0 + inc * md.ratio;
                bool wrap = p1 >= 1.f;
                if (wrap) p1 -= 1.f;
                for (int h = 0; h < md.nHits; h++) {
                    float a = md.hit[h].at;
                    bool crossed = wrap ? (a >= p0 || a < p1) : (a >= p0 && a < p1);
                    if (crossed) {
                        float amp = md.hit[h].amp * mechLevel[i];
                        strike(ctx, m, md, amp, md.hit[h].fmul);
                        if (amp > 0.3f) bus.event[n] = 1;
                    }
                }
                m.phase = p1;
                // the microstructure behind the last strike
                for (int k = 0; k < kSub; k++) {
                    if (m.subLeft[k] < 0.f) continue;
                    m.subLeft[k] -= 1.f;
                    if (m.subLeft[k] < 0.f) {
                        m.env = std::max(m.env, 0.6f - 0.15f * k);
                        m.excAmp = m.subAmp * (0.7f - 0.15f * k);
                    }
                }
                // the strike into the body
                float noise = rng.bi();
                float x = 0.f;
                if (m.env > 1e-4f) {
                    x = m.excLp.lp(noise) * m.env * m.excAmp;
                    m.env *= excDec;
                } else {
                    x = m.excLp.lp(0.f);
                }
                float xb = m.toAux ? 0.f : x, xa = m.toAux ? x : 0.f;
                float y = (m.body[0].step(xb) + m.body[1].step(xb) + m.body[2].step(xb)
                           + m.aux[0].step(xa) + m.aux[1].step(xa) + m.aux[2].step(xa)) * 3.f + x * 0.15f;

                // the loose part: bounces after a strike, chatter by itself
                if (m.bounces > 0) {
                    m.bounceIn -= 1.f;
                    if (m.bounceIn <= 0.f) {
                        m.looseEnv = m.bounceAmp;
                        m.bounceAmp *= rng.range(0.5f, 0.8f);
                        m.bounceGap *= rng.range(0.55f, 0.8f);
                        m.bounceIn = m.bounceGap;
                        m.bounces--;
                    }
                }
                m.chatter -= chatterRate / sr * mechLevel[i];
                if (m.chatter <= 0.f) {
                    m.chatter += rng.expo(1.f);
                    m.looseEnv = std::max(m.looseEnv, 0.15f * rattle * rng.uni());
                }
                if (m.looseEnv > 1e-4f) {
                    float lx = noise * m.looseEnv;
                    y += (m.loose[0].step(lx) + m.loose[1].step(lx)) * 2.f;
                    m.looseEnv *= looseDec;
                }

                // the breathing noise over part of the turn
                if (md.scrape > 0.f) {
                    float s = 0.f;
                    float ph = m.phase;
                    if (ph >= md.s0 && ph < md.s1) {
                        float u = (ph - md.s0) / (md.s1 - md.s0);
                        s = std::sin(kPi * u);
                        s *= s;
                    }
                    float sc = m.band.bpNorm(rng.bi()) * s * md.scrape * (0.5f + load);
                    y += sc * 0.5f;
                }
                y *= md.level;
                m.spot.put(y, bus, n);
                houseSum += y;
            }

            // the motor: brushes and stator (ch. 44)
            float motor = 0.f;
            if (motorGain > 0.f) {
                mPh += mInc;
                mPh -= (float)(int)mPh;
                float q = 1.f - mPh;
                q *= q; q *= q;
                float brush = q * (brushBand.bp(rng.bi()) * 0.6f + 0.25f);
                float cs = std::cos(kTwoPi * 2.f * mPh);
                float stator = 1.f / (1.f + 8.f * cs * cs) - 0.33f;
                motor = motorLp.lp(brush * 0.6f + stator) * motorGain;
                motorSpot.put(motor, bus, n);
            }

            // the housing: two delays in partial feedback, a band in each
            float in = houseHp.hp(houseSum + motor * 0.5f);
            float a = hA.read(dA), b = hB.read(dB);
            float fa = hBandA.step(a), fbb = hBandB.step(b);
            hA.push(in + houseFb * fbb);
            hB.push(in + houseFb * fa);
            room.put(fa * hLevel * 2.f, fbb * hLevel * 2.f, bus, n);
        }
    }
};

} // namespace locus
