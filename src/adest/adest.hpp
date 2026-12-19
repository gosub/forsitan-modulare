// adest.hpp - the engine of adest, free of Rack.
//
// A port of Paradox, the Alchemy Lab firmware by Hermetic Modular (MIT,
// github.com/awonak/paradox), which recreates the Reaktor ensemble
// "h e i s h e r e" by Lazyfish. Three stages, named as the ensemble names
// them:
//
//   who is   - six controls (A, P, >RM, >FM, M>, DEL), each a VaR and an RnD.
//              RnD spreads the eight voices around VaR through a hash of two
//              seeds per control; turning RnD to a new whole number draws new
//              seeds.
//   it?he is - eight sine voices coupled through one shared bus: every voice
//              sends its delayed, soft-clipped output to the bus (M>), and
//              takes it back as linear through-zero FM (>FM) and as ring
//              modulation (>RM). A per-voice delay of up to 3 s (DEL) sits in
//              the send.
//   here?    - eight left/right delay pairs, crossfed, exponentially spaced
//              by SIZE, skewed by ASYM, each through a one-pole high-pass and
//              low-pass, each levelled by its own envelope divider, summed,
//              at -21.5 dB into a cubic soft clipper.
//
// The arithmetic follows the firmware line for line, at the host's sample
// rate rather than its fixed 48 kHz: every frequency and time in it is
// computed from the rate, so only the aliasing of the wildest FM differs.
// Memory is not the engine's: the module allocates the lines and attaches
// them, so the audio thread never allocates.
//
// The original's notice:
//
//   Copyright (c) 2026 Hermetic Modular LLC
//
//   Permission is hereby granted, free of charge, to any person obtaining a
//   copy of this software and associated documentation files (the
//   "Software"), to deal in the Software without restriction, including
//   without limitation the rights to use, copy, modify, merge, publish,
//   distribute, sublicense, and/or sell copies of the Software, and to permit
//   persons to whom the Software is furnished to do so, subject to the
//   following conditions:
//
//   The above copyright notice and this permission notice shall be included
//   in all copies or substantial portions of the Software.
//
//   THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS
//   OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
//   MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN
//   NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM,
//   DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR
//   OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE
//   USE OR OTHER DEALINGS IN THE SOFTWARE.
#pragma once

#include <cmath>
#include <cstring>
#include <cstddef>
#include <cstdint>

namespace adest {

static const int kVoices = 8;
static const int kChannels = 6;

enum Channel { CH_A, CH_P, CH_RM, CH_FM, CH_M, CH_DEL };

static const float kItMaxMs = 3000.f;     // the it?he is delay, per voice
static const float kRevMaxMs = 10000.f;   // a here? line, per voice and side
static const float kMasterGain = 0.084139514f;  // -21.5 dB, fixed

// Sizes of the lines at a sample rate, with room for the interpolation.
inline size_t itSamples(float sr) { return (size_t)(kItMaxMs * 0.001f * sr) + 8; }
inline size_t revSamples(float sr) { return (size_t)(kRevMaxMs * 0.001f * sr) + 8; }

template <typename T>
inline T clampT(T x, T lo, T hi) { return x < lo ? lo : (x > hi ? hi : x); }

// MIDI pitch to Hz, or to ms where the ensemble uses it for a time.
inline double expF64(double pitch) { return 440.0 * std::pow(2.0, (pitch - 69.0) / 12.0); }
inline float expF32(float pitch) { return 440.f * std::pow(2.f, (pitch - 69.f) / 12.f); }
inline float expA32(float db) { return std::pow(10.f, db / 20.f); }

// Cubic soft clipper, flat at +-1.
inline float saturate(float x) {
    if (x >= 1.f) return 1.f;
    if (x <= -1.f) return -1.f;
    return x * (1.5f - 0.5f * x * x);
}

// One-pole TPT low-pass and high-pass.
inline float tptLp(float x, float& s, float g, float gDiv) {
    const float v = (x - s) * gDiv;
    const float y = g * v + s;
    s = y + g * v;
    return y;
}
inline float tptHp(float x, float& s, float g, float gDiv) {
    const float v = (x - s) * gDiv;
    const float lp = g * v + s;
    s = lp + g * v;
    return x - lp;
}

// A line of n samples written at w (the next slot to write), read `delay`
// samples behind the newest one with linear interpolation. Zero delay reads
// the sample just written.
inline float readLine(const float* buf, size_t n, size_t w, float delay) {
    float d = delay < 0.f ? 0.f : delay;
    const float maxD = (float)(n - 3);
    if (d > maxD) d = maxD;
    const size_t di = (size_t)d;
    const float frac = d - (float)di;
    size_t i1 = w + n - 1 - di;   // the newest sample is w - 1
    if (i1 >= n) i1 -= n;
    const size_t i0 = i1 == 0 ? n - 1 : i1 - 1;
    const float b = buf[i1], a = buf[i0];
    return b + frac * (a - b);
}

// One who is value for voice `clk`: the hash r in [0, RnD) of two exponential
// pitches, folded against 2 VaR into [0, 128]. RnD counts in whole numbers so
// that a knob between two of them does not rehash every control frame.
// The product of the two pitches depends on the voice and the seeds alone,
// so the engine keeps it (seedProduct) and hashes from it (whoIsFromProduct);
// whoIsVoice is the two together.
inline double seedProduct(int clk, uint8_t bs1, uint8_t bs2) {
    return expF64((double)(clk + bs1)) * expF64((double)(clk + bs2));
}
inline float whoIsFromProduct(double prod, float var, float rnd, float* outR = nullptr) {
    double r = 0.0;
    const long ri = clampT(std::lround(rnd), 0L, 127L);
    const double rngInt = (double)ri;
    if (rngInt > 0.0) {
        r = std::fmod(prod, rngInt);
        if (r < 0.0) r += rngInt;
    }
    if (outR) *outR = (float)r;
    const double delta = r - 2.0 * (double)var;
    const double err = delta - 256.0 * std::round(delta / 256.0);
    return (float)std::fabs(err);
}
inline float whoIsVoice(int clk, float var, float rnd, uint8_t bs1, uint8_t bs2,
                        float* outR = nullptr) {
    return whoIsFromProduct(seedProduct(clk, bs1, bs2), var, rnd, outR);
}

// The sixteen snapshots the firmware ships, in its own order: VaR, RnD and the
// two seeds of every who is control, then the here? settings.
struct ChannelSnap { uint8_t var, rnd, bs1, bs2; };
struct Snapshot {
    ChannelSnap ch[kChannels];   // A, P, >RM, >FM, M>, DEL
    float size, asym, decay, hp, lp;
};
static const int kNumSnapshots = 16;
static const Snapshot kSnapshots[kNumSnapshots] = {
    {{{44, 83, 117, 123}, {46, 78, 22, 75}, {1, 124, 110, 55}, {0, 33, 35, 82}, {19, 23, 28, 14}, {34, 91, 85, 107}}, 3.40f, 3.0f, 46.f, 28.f, 128.f},
    {{{18, 0, 36, 82}, {44, 121, 84, 106}, {68, 127, 14, 71}, {1, 0, 121, 60}, {24, 100, 8, 68}, {31, 68, 105, 116}}, 3.34f, 0.6f, 53.f, 9.f, 118.f},
    {{{64, 0, 11, 5}, {46, 65, 75, 38}, {0, 0, 51, 90}, {0, 19, 111, 56}, {0, 16, 88, 44}, {40, 102, 105, 52}}, 2.90f, 3.2f, 26.f, 25.f, 115.f},
    {{{39, 0, 36, 82}, {48, 121, 84, 106}, {117, 127, 14, 71}, {2, 0, 121, 60}, {18, 74, 97, 113}, {31, 68, 105, 116}}, 1.13f, -0.9f, 52.f, 0.f, 124.f},
    {{{56, 87, 49, 24}, {51, 58, 66, 33}, {0, 0, 66, 97}, {10, 48, 89, 108}, {9, 20, 82, 41}, {31, 52, 96, 48}}, 1.67f, -1.4f, 35.f, 32.f, 114.f},
    {{{56, 87, 49, 24}, {49, 77, 16, 8}, {0, 0, 66, 97}, {10, 48, 89, 108}, {9, 20, 82, 41}, {31, 52, 96, 48}}, 1.32f, 1.7f, 31.f, 38.f, 130.f},
    {{{65, 85, 29, 15}, {17, 21, 30, 15}, {0, 0, 22, 75}, {16, 16, 52, 90}, {12, 23, 28, 14}, {45, 94, 126, 63}}, 2.99f, -0.7f, 46.f, 61.f, 114.f},
    {{{64, 0, 11, 5}, {38, 65, 75, 38}, {0, 0, 51, 90}, {0, 19, 111, 56}, {0, 16, 88, 44}, {39, 102, 105, 52}}, 2.90f, 3.2f, 26.f, 25.f, 115.f},
    {{{29, 116, 20, 10}, {52, 96, 95, 48}, {62, 53, 8, 68}, {0, 0, 24, 76}, {18, 108, 38, 19}, {61, 54, 83, 105}}, 3.37f, -2.7f, 50.f, 0.f, 128.f},
    {{{34, 86, 31, 79}, {57, 123, 25, 77}, {25, 0, 1, 0}, {5, 0, 107, 54}, {42, 0, 38, 83}, {39, 125, 55, 28}}, 1.04f, -1.9f, 26.f, 24.f, 118.f},
    {{{58, 127, 82, 41}, {21, 46, 16, 72}, {0, 0, 1, 0}, {10, 46, 12, 70}, {12, 53, 107, 117}, {23, 0, 82, 105}}, 3.34f, 0.6f, 39.f, 27.f, 81.f},
    {{{29, 127, 82, 41}, {57, 97, 93, 110}, {0, 0, 1, 0}, {21, 46, 12, 70}, {12, 53, 107, 117}, {23, 10, 41, 20}}, 3.34f, 0.6f, 39.f, 43.f, 130.f},
    {{{36, 127, 82, 41}, {43, 104, 79, 103}, {0, 0, 1, 0}, {20, 45, 55, 92}, {12, 53, 107, 117}, {23, 10, 41, 20}}, 3.34f, 0.6f, 39.f, 48.f, 130.f},
    {{{65, 0, 36, 82}, {53, 109, 60, 94}, {94, 125, 30, 79}, {0, 0, 121, 60}, {57, 74, 97, 113}, {34, 73, 70, 99}}, 4.00f, -3.9f, 53.f, 0.f, 95.f},
    {{{8, 0, 36, 82}, {32, 109, 60, 94}, {0, 0, 78, 39}, {2, 18, 80, 40}, {35, 74, 97, 113}, {26, 0, 67, 97}}, 4.00f, -3.9f, 43.f, 0.f, 95.f},
    {{{53, 0, 36, 82}, {50, 67, 42, 21}, {46, 12, 91, 45}, {0, 0, 110, 55}, {24, 55, 77, 39}, {38, 20, 70, 99}}, 3.94f, 3.9f, 59.f, 17.f, 120.f},
};

// Everything the controls set, in the firmware's units.
struct Controls {
    float var[kChannels] = {44, 46, 1, 0, 19, 34};    // 0..127, CV included
    float rnd[kChannels] = {83, 78, 124, 33, 23, 91}; // 0..127
    float size = 3.40f;   // 0..4
    float asym = 3.0f;    // -4..4
    float decay = 46.f;   // 0..100
    float mix = 0.f;      // 0 = who is into the reverb, 1 = the inputs
    float hp = 28.f;      // 0..127, a MIDI pitch
    float lp = 128.f;     // 0..130, a MIDI pitch
};

struct Engine {
    float sr = 48000.f;
    float smooth = 0.002f;     // one-pole, 10 ms
    float peakRel = 0.f;       // the leveller's peak detector release
    float lvlLpG = 0.f, lvlLpGDiv = 1.f, lvlHpG = 0.f, lvlHpGDiv = 1.f;

    // the lines: voice v owns [v * n, (v + 1) * n); null = not attached
    float* itBuf = nullptr;
    float* revBufL = nullptr;
    float* revBufR = nullptr;
    size_t itN = 0, revN = 0;

    // seeds, and the whole RnD values they were drawn at
    uint8_t bs1[kChannels] = {117, 22, 110, 35, 28, 85};
    uint8_t bs2[kChannels] = {123, 75, 55, 82, 14, 107};
    int prevRnd[kChannels] = {};
    bool syncRnd = true;       // take the next RnD values as they are
    uint32_t rng = 0x6D2B79F5u;
    bool reseeded[kChannels] = {};  // set on a draw, cleared by the reader

    Controls ctl;

    // What the last recompute was made from: when nothing of it has moved,
    // the next one would write the same targets, and is skipped. The seed
    // products are kept per control until its seeds change.
    Controls lastCtl;
    float lastSr = 0.f;
    bool seedsDirty = true;
    double prod[kChannels][kVoices] = {};
    bool prodValid[kChannels] = {};

    // who is, per voice: hash r for display, targets and smoothed values
    float hashR[kChannels][kVoices] = {};
    float fmT[kVoices] = {}, fmC[kVoices] = {};
    float freqT[kVoices] = {}, freqC[kVoices] = {};
    float gainT[kVoices] = {}, gainC[kVoices] = {};
    float rmT[kVoices] = {}, rmC[kVoices] = {};
    float mFmT[kVoices] = {}, mFmC[kVoices] = {};
    float mRmT[kVoices] = {}, mRmC[kVoices] = {};
    float itDlyT[kVoices] = {}, itDlyC[kVoices] = {};
    float phase[kVoices] = {};
    float ySat[kVoices] = {};
    size_t itW[kVoices] = {};

    // here?, per voice and side
    float revDlyTL[kVoices] = {}, revDlyTR[kVoices] = {};
    float revDlyCL[kVoices] = {}, revDlyCR[kVoices] = {};
    float fbTL[kVoices] = {}, fbTR[kVoices] = {};
    float fbCL[kVoices] = {}, fbCR[kVoices] = {};
    size_t revWL[kVoices] = {}, revWR[kVoices] = {};
    float hpSL[kVoices] = {}, lpSL[kVoices] = {}, hpSR[kVoices] = {}, lpSR[kVoices] = {};
    float hpGT = 0.f, hpGC = 0.f, lpGT = 0.f, lpGC = 0.f;
    float peakL[kVoices] = {}, peakR[kVoices] = {};
    float lvlLpL[kVoices] = {}, lvlHpL[kVoices] = {}, lvlLpR[kVoices] = {}, lvlHpR[kVoices] = {};

    float mixT = 0.f, mixC = 0.f;
    float dryPrev = 0.f;

    // the shared bus, for a light: peak envelope 0..1
    float busEnv = 0.f, busBlockPeak = 0.f;
    int busBlockN = 0;
    float busLevel = 0.f;

    Engine() { setSampleRate(48000.f); reset(); }

    void setSampleRate(float rate) {
        sr = rate > 0.f ? rate : 48000.f;
        smooth = 1.f - std::exp(-1.f / (0.010f * sr));
        peakRel = 1.f / (1.77422f * sr);   // the ensemble's Rel = 65
        const float kPi = 3.14159265358979f;
        const float fc40 = std::fmin(0.49f * sr, expF32(40.f));
        lvlLpG = std::tan(kPi * fc40 / sr);
        lvlLpGDiv = 1.f / (1.f + lvlLpG);
        const float fc20 = std::fmin(0.49f * sr, expF32(20.f));
        lvlHpG = std::tan(kPi * fc20 / sr);
        lvlHpGDiv = 1.f / (1.f + lvlHpG);
        recompute(true);
    }

    // Lines of itSamples(sr) and revSamples(sr) per voice, zeroed; null to
    // detach (the engine then passes silence through the here? stage).
    void attach(float* it, size_t itn, float* revL, float* revR, size_t revn) {
        itBuf = it; itN = itn;
        revBufL = revL; revBufR = revR; revN = revn;
        for (int v = 0; v < kVoices; v++) { itW[v] = 0; revWL[v] = 0; revWR[v] = 0; }
    }
    bool attached() const { return itBuf && revBufL && revBufR && itN > 8 && revN > 8; }

    // Clears every state that rings, as at power-up.
    void reset() {
        for (int v = 0; v < kVoices; v++) {
            phase[v] = 0.f; ySat[v] = 0.f;
            hpSL[v] = lpSL[v] = hpSR[v] = lpSR[v] = 0.f;
            peakL[v] = peakR[v] = 1e-4f;
            lvlLpL[v] = lvlHpL[v] = lvlLpR[v] = lvlHpR[v] = 0.f;
        }
        dryPrev = 0.f;
        busEnv = busBlockPeak = busLevel = 0.f;
        busBlockN = 0;
    }

    uint8_t rollSeed() {
        uint32_t x = rng;
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        rng = x;
        return (uint8_t)(x & 0x7Fu);
    }

    void setSeeds(const uint8_t* s1, const uint8_t* s2) {
        for (int c = 0; c < kChannels; c++) {
            bs1[c] = s1[c] & 0x7F;
            bs2[c] = s2[c] & 0x7F;
            prodValid[c] = false;
        }
        seedsDirty = true;
        syncRnd = true;
    }

    // New seeds for one control, as turning its RnD does.
    void reroll(int c) {
        bs1[c] = rollSeed();
        bs2[c] = rollSeed();
        prodValid[c] = false;
        seedsDirty = true;
        reseeded[c] = true;
    }

    // Takes the controls, at control rate. A whole-number change of an RnD
    // draws new seeds for its control, unless syncRnd says the values came
    // from a patch or a preset rather than from a hand.
    void setControls(const Controls& c) {
        ctl = c;
        for (int ch = 0; ch < kChannels; ch++) {
            const int cur = (int)clampT(std::lround(c.rnd[ch]), 0L, 127L);
            if (syncRnd) { prevRnd[ch] = cur; continue; }
            if (cur != prevRnd[ch]) {
                prevRnd[ch] = cur;
                if (cur > 0) reroll(ch);
            }
        }
        syncRnd = false;
        recompute(false);
    }

    // The firmware's control-rate update: every per-voice target from the
    // controls and the seeds. `immediate` snaps the smoothed values too.
    void recompute(bool immediate) {
        if (!immediate && !seedsDirty && lastSr == sr &&
            std::memcmp(&lastCtl, &ctl, sizeof ctl) == 0)
            return;
        lastCtl = ctl;
        lastSr = sr;
        seedsDirty = false;
        for (int c = 0; c < kChannels; c++) {
            if (prodValid[c]) continue;
            for (int v = 0; v < kVoices; v++) prod[c][v] = seedProduct(v, bs1[c], bs2[c]);
            prodValid[c] = true;
        }
        for (int v = 0; v < kVoices; v++) {
            const float a = whoIsFromProduct(prod[CH_A][v], ctl.var[CH_A], ctl.rnd[CH_A], &hashR[CH_A][v]);
            const float p = whoIsFromProduct(prod[CH_P][v], ctl.var[CH_P], ctl.rnd[CH_P], &hashR[CH_P][v]);
            const float rm = whoIsFromProduct(prod[CH_RM][v], ctl.var[CH_RM], ctl.rnd[CH_RM], &hashR[CH_RM][v]);
            fmT[v] = whoIsFromProduct(prod[CH_FM][v], ctl.var[CH_FM], ctl.rnd[CH_FM], &hashR[CH_FM][v]);
            const float m = whoIsFromProduct(prod[CH_M][v], ctl.var[CH_M], ctl.rnd[CH_M], &hashR[CH_M][v]);
            const float del = whoIsFromProduct(prod[CH_DEL][v], ctl.var[CH_DEL], ctl.rnd[CH_DEL], &hashR[CH_DEL][v]);

            freqT[v] = expF32(2.f * p - 128.f);
            gainT[v] = a / 16.f;
            rmT[v] = clampT(rm / 128.f, 0.f, 1.f);
            mFmT[v] = m / 2.f;
            mRmT[v] = m / 128.f;
            const float dlyMs = std::fmin(kItMaxMs, expF32(1.8f * del - 128.f));
            itDlyT[v] = dlyMs * 0.001f * sr;
            if (immediate) {
                freqC[v] = freqT[v]; fmC[v] = fmT[v]; gainC[v] = gainT[v];
                rmC[v] = rmT[v]; mFmC[v] = mFmT[v]; mRmC[v] = mRmT[v];
                itDlyC[v] = itDlyT[v];
            }
        }

        // here?: Room, +tovoice, asymmetry, Reflections
        const float szSq = ctl.size * ctl.size;
        const float asymL = std::fmax(0.f, ctl.asym);
        const float asymR = std::fmax(0.f, -ctl.asym);
        const float decLin = expA32(ctl.decay);
        const float kPi = 3.14159265358979f;
        const float fcHp = clampT(expF32(ctl.hp), 0.01f, 0.49f * sr);
        hpGT = std::tan(kPi * fcHp / sr);
        const float fcLp = clampT(expF32(ctl.lp), 0.01f, 0.49f * sr);
        lpGT = std::tan(kPi * fcLp / sr);
        if (immediate) { hpGC = hpGT; lpGC = lpGT; }

        for (int v = 0; v < kVoices; v++) {
            const float base = (float)(v + 2) * szSq;
            const float tmL = std::fmin(kRevMaxMs, expF32(base + asymL));
            const float tmR = std::fmin(kRevMaxMs, expF32(base + asymR));
            revDlyTL[v] = tmL * 0.001f * sr;
            revDlyTR[v] = tmR * 0.001f * sr;
            fbTL[v] = decLin / (decLin + tmL);
            fbTR[v] = decLin / (decLin + tmR);
            if (immediate) {
                revDlyCL[v] = revDlyTL[v]; revDlyCR[v] = revDlyTR[v];
                fbCL[v] = fbTL[v]; fbCR[v] = fbTR[v];
            }
        }
        mixT = clampT(ctl.mix, 0.f, 1.f);
        if (immediate) mixC = mixT;
    }

    // One sample. `ext` is the external input, mono, in the firmware's +-1
    // scale; out are the two outputs, within +-1.
    void process(float ext, float& outL, float& outR) {
        if (!attached()) { outL = outR = 0.f; return; }
        const float k = smooth;
        mixC += k * (mixT - mixC);
        hpGC += k * (hpGT - hpGC);
        lpGC += k * (lpGT - lpGC);
        const float hpG = hpGC, hpGDiv = 1.f / (1.f + hpG);
        const float lpG = lpGC, lpGDiv = 1.f / (1.f + lpG);

        // Every stage below is a loop over the eight voices with nothing
        // carried from one voice to the next, so the compiler can run it
        // four voices at a time; the line and table reads stay one voice at
        // a time. Each voice's arithmetic is the same, in the same order, as
        // one voice at a time would do it, and the sums over voices keep
        // their order.

        // it?he is: the bus is last sample's delayed, clipped voices
        for (int v = 0; v < kVoices; v++) {
            mFmC[v] += k * (mFmT[v] - mFmC[v]);
            mRmC[v] += k * (mRmT[v] - mRmC[v]);
        }
        float busFm = 0.f, busRm = 0.f;
        for (int v = 0; v < kVoices; v++) {
            busFm += mFmC[v] * ySat[v];
            busRm += mRmC[v] * ySat[v];
        }
        const float absRm = std::fabs(busRm);
        if (absRm > busBlockPeak) busBlockPeak = absRm;

        float yVca[kVoices], pos[kVoices];
        for (int v = 0; v < kVoices; v++) {
            freqC[v] += k * (freqT[v] - freqC[v]);
            fmC[v] += k * (fmT[v] - fmC[v]);
            rmC[v] += k * (rmT[v] - rmC[v]);
            gainC[v] += k * (gainT[v] - gainC[v]);
            itDlyC[v] += k * (itDlyT[v] - itDlyC[v]);
            pos[v] = phase[v] * 4096.f;
        }
        float sinv[kVoices];
        for (int v = 0; v < kVoices; v++) sinv[v] = sinAt(pos[v]);
        for (int v = 0; v < kVoices; v++) {
            const float fInst = freqC[v] + fmC[v] * busFm;
            const float rm = rmC[v];
            const float aInst = (1.f - rm) + rm * busRm;
            const float yOsc = aInst * sinv[v];
            float next = phase[v] + fInst / sr;
            next -= std::floor(next);
            phase[v] = next;
            yVca[v] = gainC[v] * yOsc;
        }
        float drySum = 0.f;
        for (int v = 0; v < kVoices; v++) drySum += yVca[v];

        float itOut[kVoices];
        for (int v = 0; v < kVoices; v++) {
            float* buf = itBuf + (size_t)v * itN;
            size_t w = itW[v];
            buf[w] = yVca[v];
            if (++w >= itN) w = 0;
            itW[v] = w;
            itOut[v] = readLine(buf, itN, w, itDlyC[v]);
        }
        for (int v = 0; v < kVoices; v++) ySat[v] = saturate(itOut[v]);

        // what goes into the reverb: the voices of the last sample, or the
        // inputs, as the firmware crossfades them
        const float dryIn = (1.f - mixC) * dryPrev + mixC * ext;

        float fbL[kVoices], fbR[kVoices];
        for (int v = 0; v < kVoices; v++) {
            revDlyCL[v] += k * (revDlyTL[v] - revDlyCL[v]);
            revDlyCR[v] += k * (revDlyTR[v] - revDlyCR[v]);
            fbCL[v] += k * (fbTL[v] - fbCL[v]);
            fbCR[v] += k * (fbTR[v] - fbCR[v]);
        }
        for (int v = 0; v < kVoices; v++) {
            fbL[v] = readLine(revBufL + (size_t)v * revN, revN, revWL[v], revDlyCL[v]);
            fbR[v] = readLine(revBufR + (size_t)v * revN, revN, revWR[v], revDlyCR[v]);
        }
        float wL[kVoices], wR[kVoices];
        for (int v = 0; v < kVoices; v++) {
            // crossfed: the left line takes the right one's output
            const float inL = dryIn + fbCL[v] * fbR[v];
            const float inR = dryIn + fbCR[v] * fbL[v];
            wL[v] = tptLp(tptHp(inL, hpSL[v], hpG, hpGDiv), lpSL[v], lpG, lpGDiv);
            wR[v] = tptLp(tptHp(inR, hpSR[v], hpG, hpGDiv), lpSR[v], lpG, lpGDiv);
        }
        for (int v = 0; v < kVoices; v++) {
            const size_t wl = revWL[v], wr = revWR[v];
            revBufL[(size_t)v * revN + wl] = wL[v];
            revWL[v] = wl + 1 >= revN ? 0 : wl + 1;
            revBufR[(size_t)v * revN + wr] = wR[v];
            revWR[v] = wr + 1 >= revN ? 0 : wr + 1;
        }
        // the leveller: peak follower, low-passed, divided into the line's
        // output, the result high-passed
        float hL[kVoices], hR[kVoices];
        for (int v = 0; v < kVoices; v++) {
            const float aL = std::fabs(wL[v]);
            peakL[v] = aL > peakL[v] ? aL : peakL[v] + peakRel * (aL - peakL[v]);
            const float aR = std::fabs(wR[v]);
            peakR[v] = aR > peakR[v] ? aR : peakR[v] + peakRel * (aR - peakR[v]);
            const float envL = tptLp(peakL[v], lvlLpL[v], lvlLpG, lvlLpGDiv);
            const float envR = tptLp(peakR[v], lvlLpR[v], lvlLpG, lvlLpGDiv);
            const float uL = envL > 1e-7f ? wL[v] / envL : 0.f;
            const float uR = envR > 1e-7f ? wR[v] / envR : 0.f;
            hL[v] = tptHp(uL, lvlHpL[v], lvlHpG, lvlHpGDiv);
            hR[v] = tptHp(uR, lvlHpR[v], lvlHpG, lvlHpGDiv);
        }
        float sumL = 0.f, sumR = 0.f;
        for (int v = 0; v < kVoices; v++) {
            sumL += hL[v];
            sumR += hR[v];
        }
        dryPrev = drySum;

        outL = saturate(sumL * kMasterGain);
        outR = saturate(sumR * kMasterGain);

        // the bus light, as the firmware's per-block follower at 32 samples
        if (++busBlockN >= 32) {
            const float dt = (float)busBlockN / sr;
            const float atk = std::fmin(1.f, dt / 0.006f);
            const float rel = std::fmin(1.f, dt / 0.055f);
            busEnv += (busBlockPeak > busEnv ? atk : rel) * (busBlockPeak - busEnv);
            busLevel = busEnv > 1e-5f ? busEnv / (0.55f + busEnv) : 0.f;
            busBlockPeak = 0.f;
            busBlockN = 0;
        }
    }

    // The firmware reads a 4096-point table with linear interpolation. The
    // table is built once, the first time any engine needs it.
    struct SinTable {
        float t[4097];
        SinTable() {
            for (int i = 0; i <= 4096; i++)
                t[i] = std::sin(6.28318530717958647692f * (float)i / 4096.f);
        }
    };
    static float sinTurns(float ph) {
        static const SinTable table;
        const float pos = ph * 4096.f;
        const int i0 = (int)pos & 4095;
        const float frac = pos - std::floor(pos);
        return table.t[i0] + frac * (table.t[i0 + 1] - table.t[i0]);
    }
    // The same, from ph * 4096 already taken.
    static float sinAt(float pos) {
        static const SinTable table;
        const int i0 = (int)pos & 4095;
        const float frac = pos - std::floor(pos);
        return table.t[i0] + frac * (table.t[i0 + 1] - table.t[i0]);
    }
};

}  // namespace adest
