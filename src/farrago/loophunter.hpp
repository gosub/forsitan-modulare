// farrago - Loop hunter: finds the stretch of the last seconds that the
// sound most nearly repeats, and loops it (an idea from lusjager, taken as
// an idea only).
//
// The hunt compares the envelope of the last SEARCH seconds (the level of
// every 64 samples of the mid) with itself at every lag between MIN and
// MAX LENGTH, by normalised correlation; the best lag, and the shortest one
// nearly as good (so a loop is one bar, not two), wins. The hunt is spread
// over many blocks, a few lags each, so it costs little at any moment; one
// takes about 0.75 s at most. The lag is then refined on the signal itself,
// to the sample, and the loop cut at upward zero crossings of the mid near
// its two ends.
//
// The loop plays on; each hunt that finds a stretch repeating better than
// the one playing, by a margin RESTLESS makes small, takes over at the end
// of the current pass, through a short crossfade. The score of the loop
// playing fades as it gets older, so a sound that moves on is followed.
// Until a first loop is found the engine is the input. HOLD keeps the loop
// playing: no hunt takes over.
#pragma once

#include "engine.hpp"
#include <vector>

namespace farrago {

struct LoopHunter : Engine {
    static const int kHop = 64;
    static float ringSec() { return 6.f; }
    static float maxLoopSec() { return 3.f; }

    std::vector<float> ring[2];
    int mask = 0;
    int64_t n = 0;
    float sr = 48000.f;

    // the envelope, one value per kHop samples
    std::vector<float> env;
    int emask = 0;
    int64_t en = 0;
    double acc = 0.0;
    int accN = 0;

    // the hunt in progress
    bool hunting = false;
    int lag = 0, lagMin = 0, lagMax = 0, win = 0;
    int64_t huntEnd = 0; // the envelope frame the hunt looks back from
    std::vector<float> score;

    // the loop
    std::vector<float> loop[2], next[2];
    int loopLen = 0, nextLen = 0, at = 0;
    bool playing = false, pending = false;
    float loopScore = 0.f, nextScore = 0.f;
    int fade = 240;
    // a change of loop, or the first one, fades over `fade` samples from
    // what was playing: the old loop (now in next[]) or the input
    int xf = 0, oldAt = 0;
    bool fromInput = false;

    float searchSec = 1.f, minSec = 0.2f, maxSec = 1.5f, restless = 0.5f;
    bool hold = false;

    const char* name() const override { return "Loop hunter"; }
    const char* family() const override { return "Time"; }
    const char* paramLabel(int i) const override {
        static const char* labels[4] = {"search", "min length", "max length", "restless"};
        return labels[i];
    }

    void prepare(float s) override {
        sr = s;
        int size = nextPow2((int)(ringSec() * s) + 2 * kBlock);
        mask = size - 1;
        for (int c = 0; c < 2; c++) {
            ring[c].assign(size, 0.f);
            loop[c].assign((size_t)(maxLoopSec() * s) + 4096, 0.f);
            next[c].assign((size_t)(maxLoopSec() * s) + 4096, 0.f);
        }
        int esize = nextPow2((int)(ringSec() * s / kHop) + 8);
        emask = esize - 1;
        env.assign(esize, 0.f);
        score.assign((size_t)(maxLoopSec() * s / kHop) + 8, 0.f);
        fade = std::max(16, (int)(0.005f * s));
    }

    void reset(Context&) override {
        for (int c = 0; c < 2; c++) std::fill(ring[c].begin(), ring[c].end(), 0.f);
        std::fill(env.begin(), env.end(), 0.f);
        n = en = 0;
        acc = 0.0;
        accN = 0;
        hunting = playing = pending = false;
        xf = 0;
        loopScore = nextScore = 0.f;
    }

    void control(Context&, const Controls& c) override {
        searchSec = expmap(c.p[0], 0.25f, 2.f);
        minSec = expmap(c.p[1], 0.05f, 1.f);
        maxSec = expmap(c.p[2], 0.2f, maxLoopSec());
        if (minSec > maxSec) std::swap(minSec, maxSec);
        restless = c.p[3];
        hold = c.hold;
    }

    float e(int64_t i) const { return env[i & emask]; }

    void startHunt() {
        lagMin = std::max(2, (int)(minSec * sr / kHop));
        lagMax = std::max(lagMin + 1, (int)(maxSec * sr / kHop));
        win = std::max(8, (int)(searchSec * sr / kHop));
        // enough envelope for the window at the longest lag
        if (en < (int64_t)(win + lagMax + 2)) return;
        huntEnd = en;
        lag = lagMin;
        hunting = true;
    }

    // a few lags of the hunt
    void huntStep() {
        int64_t endF = huntEnd;
        for (int k = 0; k < 4 && lag <= lagMax; k++, lag++) {
            double sa = 0, sb = 0, sab = 0, saa = 0, sbb = 0;
            for (int i = 0; i < win; i++) {
                double a = e(endF - 1 - i), b = e(endF - 1 - i - lag);
                sa += a; sb += b;
            }
            double ma = sa / win, mb = sb / win;
            for (int i = 0; i < win; i++) {
                double a = e(endF - 1 - i) - ma, b = e(endF - 1 - i - lag) - mb;
                sab += a * b; saa += a * a; sbb += b * b;
            }
            score[lag - lagMin] = saa > 1e-12 && sbb > 1e-12 ? (float)(sab / std::sqrt(saa * sbb)) : 0.f;
        }
        if (lag > lagMax) finishHunt();
    }

    // the mid, d samples before now
    float mid(int64_t i) const { return 0.5f * (ring[0][i & mask] + ring[1][i & mask]); }

    void finishHunt() {
        hunting = false;
        float best = -1.f;
        for (int l = lagMin; l <= lagMax; l++) best = std::max(best, score[l - lagMin]);
        if (best < 0.3f) return; // nothing repeats
        int pick = lagMin;
        for (int l = lagMin; l <= lagMax; l++)
            if (score[l - lagMin] >= 0.95f * best) { pick = l; break; }
        // to the sample: the signal against itself near pick * kHop
        int64_t now = n;
        int coarse = pick * kHop, span = 2048, bestLag = coarse;
        double bestC = -1e30;
        for (int d = -kHop; d <= kHop; d++) {
            int L = coarse + d;
            if (L < 64) continue;
            double c = 0;
            for (int i = 0; i < span; i += 2) c += (double)mid(now - 1 - i) * mid(now - 1 - i - L);
            if (c > bestC) { bestC = c; bestLag = L; }
        }
        // cut at an upward zero crossing near the end, the start a loop
        // length before it
        int64_t end = now - 1;
        for (int i = 1; i < 512; i++)
            if (mid(now - i - 1) < 0.f && mid(now - i) >= 0.f) { end = now - i; break; }
        int len = std::min(bestLag, (int)loop[0].size() - 1);
        int64_t start = end - len;
        nextLen = len;
        for (int c = 0; c < 2; c++)
            for (int i = 0; i < len; i++) next[c][i] = ring[c][(start + i) & mask];
        nextScore = best;
        pending = true;
    }

    void swapIn() {
        for (int c = 0; c < 2; c++) loop[c].swap(next[c]);
        loopLen = nextLen;
        loopScore = nextScore;
        at = 0;
        playing = true;
        pending = false;
    }

    void process(Context&, const float* inL, const float* inR, float* outL, float* outR) override {
        for (int i = 0; i < kBlock; i++) {
            ring[0][n & mask] = inL[i];
            ring[1][n & mask] = inR[i];
            float m = 0.5f * (inL[i] + inR[i]);
            acc += (double)m * m;
            if (++accN >= kHop) {
                env[en & emask] = (float)std::sqrt(acc / kHop);
                en++;
                acc = 0.0;
                accN = 0;
            }
            n++;

            if (!playing) {
                if (pending) {
                    swapIn();
                    xf = fade;
                    fromInput = true;
                } else {
                    outL[i] = inL[i];
                    outR[i] = inR[i];
                    continue;
                }
            }
            // the loop, its two ends crossfaded into each other
            float g = 1.f;
            int f = std::min(fade, loopLen / 4);
            float yl = loop[0][at], yr = loop[1][at];
            if (f > 0 && at >= loopLen - f) {
                // the end fades out under the start fading in
                float u = (float)(at - (loopLen - f)) / f;
                int j = at - (loopLen - f);
                yl = yl * (1.f - u) + loop[0][j] * u;
                yr = yr * (1.f - u) + loop[1][j] * u;
            }
            if (xf > 0) {
                float u = 1.f - (float)xf / fade;
                float ol = fromInput ? inL[i] : next[0][oldAt], orr = fromInput ? inR[i] : next[1][oldAt];
                yl = ol + (yl - ol) * u;
                yr = orr + (yr - orr) * u;
                xf--;
                oldAt++;
            }
            outL[i] = yl * g;
            outR[i] = yr * g;
            if (++at >= loopLen) {
                at = std::min(f, loopLen - 1);
                if (pending && !hold) {
                    // a better loop takes over at the end of a pass, the
                    // old one fading out from where it would have gone on
                    int prevLen = loopLen;
                    swapIn();
                    oldAt = std::min(f, prevLen - 1);
                    xf = std::min(fade, prevLen - oldAt - 1);
                    fromInput = false;
                }
            }
        }

        // the hunt goes on in the background, a few lags a block
        if (hunting) huntStep();
        else if (!pending || !playing) startHunt();
        // an older loop counts for less; a new one must beat it by a
        // margin that RESTLESS shrinks
        loopScore *= std::exp(-(float)kBlock / (sr * (0.5f + 20.f * (1.f - restless))));
        if (pending && playing && (hold || nextScore < loopScore + 0.2f * (1.f - restless))) pending = false;
    }
};

} // namespace farrago
