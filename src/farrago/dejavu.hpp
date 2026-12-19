// farrago - Deja vu: each frame replaced by the most similar louder frame
// of the last MEMORY seconds (ideas.md C4, after CDP's `selfsim`, written
// here from its documented behaviour). The sound dissolves into its own
// strongest moments.
//
// Every frame is described by its loudness and the shape of its spectrum
// over 24 bands of the mid. A frame finds, in memory, the frame whose shape
// is closest to its own (within SIMILARITY, in dB per band on average)
// among those louder than it by LOUDNESS; if there is one, it is heard
// instead. The frame after the last one taken counts as twice as close, so
// once a memory is found it tends to play on. A frame in memory is taken at
// most REUSE times. Silence (below -70 dB) is left alone.
//
// The memory keeps the audio and the descriptions only: a frame taken is
// analysed again from the audio, at its own place. HOLD stops the memory:
// no new frames come in, and none grows older.
#pragma once

#include "spectral.hpp"

namespace farrago {

struct DejaVu : Spectral {
    static const int kDesc = 24;
    static float memorySec() { return 20.f; }

    std::vector<float> ring[2];
    int64_t ringMask = 0;
    int64_t wpos = 0;              // samples written to memory
    int64_t blockW = 0, blockT = 0; // wpos and t when the block began

    // frames in memory
    int cap = 0;
    int64_t count = 0; // frames stored
    std::vector<int64_t> fEnd;
    std::vector<float> fLoud, fDesc;
    std::vector<int> fUses;
    int64_t prev = -1; // the frame taken last time, by count

    std::vector<int> bandOf;
    float desc[kDesc];
    float memSec = 5.f, tol = 6.f, margin = 3.f;
    int reuse = 8;
    bool unlimited = false, hold = false;

    const char* name() const override { return "Deja vu"; }
    const char* paramLabel(int i) const override {
        static const char* labels[4] = {"memory", "similarity", "reuse", "loudness"};
        return labels[i];
    }

    void prepareSpectral(float s) override {
        int64_t len = nextPow2((int)(memorySec() * s) + kMaxN * 2 + 4 * kBlock);
        ringMask = len - 1;
        for (int c = 0; c < 2; c++) ring[c].assign((size_t)len, 0.f);
        cap = (int)(memorySec() * s / 256.f) + 8;
        fEnd.assign(cap, 0);
        fLoud.assign(cap, 0.f);
        fDesc.assign((size_t)cap * kDesc, 0.f);
        fUses.assign(cap, 0);
        bandOf.assign(kMaxN / 2 + 1, -1);
    }

    void resetSpectral(Context&) override {
        // the audio need not be cleared: no frame points into it yet
        wpos = 0;
        count = 0;
        prev = -1;
        int bins = n / 2 + 1;
        float l = std::log(12000.f / 50.f);
        for (int k = 0; k < bins; k++) {
            float hz = k * sr / n;
            bandOf[k] = hz < 50.f || hz >= 12000.f ? -1 : std::min(kDesc - 1, (int)(kDesc * std::log(hz / 50.f) / l));
        }
    }

    void control(Context& ctx, const Controls& c) override {
        memSec = expmap(c.p[0], 0.5f, memorySec());
        tol = expmap(c.p[1], 1.f, 20.f);
        unlimited = c.p[2] >= 0.99f;
        reuse = 1 + (int)std::lround(c.p[2] * c.p[2] * 31.f);
        margin = -6.f + 18.f * c.p[3];
        hold = c.hold;
        (void)ctx;
    }

    void process(Context& ctx, const float* inL, const float* inR, float* outL, float* outR) override {
        blockW = wpos;
        blockT = t;
        if (!hold) {
            for (int i = 0; i < kBlock; i++) {
                ring[0][(wpos + i) & ringMask] = inL[i];
                ring[1][(wpos + i) & ringMask] = inR[i];
            }
        }
        Spectral::process(ctx, inL, inR, outL, outR);
        if (!hold) wpos += kBlock;
    }

    // the loudness (dB) and shape (dB per band, less the loudness) of the mid
    float describe(const Frame& fr) {
        double pw[kDesc] = {}, all = 0.0;
        int cnt[kDesc] = {};
        for (int k = 1; k < fr.bins - 1; k++) {
            double p = (double)fr.mag[2][k] * fr.mag[2][k];
            all += p;
            int b = bandOf[k];
            if (b >= 0) { pw[b] += p; cnt[b]++; }
        }
        float loud = 10.f * (float)std::log10(all / (fr.bins - 2) + 1e-30);
        for (int b = 0; b < kDesc; b++)
            desc[b] = (cnt[b] ? 10.f * (float)std::log10(pw[b] / cnt[b] + 1e-30) : -300.f) - loud;
        return loud;
    }

    // a remembered frame ending at e, analysed again into the output
    void recall(Frame& fr, int64_t e) {
        const float* w = window[sizeIdx].data();
        int bins = fr.bins;
        float scale = 4.f / n;
        float expect = 2.f * kPi * hop / n;
        float toBins = n / (2.f * kPi * hop);
        for (int c = 0; c < 2; c++) {
            for (int i = 0; i < n; i++) time[i] = ring[c][(e - n + i) & ringMask] * w[i];
            fft[sizeIdx].forward(time.p, spec.p);
            for (int i = 0; i < n; i++) time[i] = ring[c][(e - hop - n + i) & ringMask] * w[i];
            fft[sizeIdx].forward(time.p, back.p);
            for (int k = 1; k < bins - 1; k++) {
                float re = spec[2 * k], im = spec[2 * k + 1];
                float pr = back[2 * k], pi = back[2 * k + 1];
                fr.oMag[c][k] = std::sqrt(re * re + im * im) * scale;
                float d = std::atan2(im, re) - std::atan2(pi, pr);
                fr.oFr[c][k] = k + wrapPi(d - expect * k) * toBins;
                fr.own[k] = 0;
            }
            fr.oMag[c][0] = fr.oMag[c][bins - 1] = 0.f;
        }
    }

    void frame(Context& ctx, Frame& fr) override {
        float loud = describe(fr);
        int64_t now = blockW + (t - blockT); // this frame's end, in memory
        if (!hold && loud > -70.f) {
            int s = (int)(count % cap);
            fEnd[s] = now;
            fLoud[s] = loud;
            std::memcpy(&fDesc[(size_t)s * kDesc], desc, sizeof desc);
            fUses[s] = 0;
            count++;
        }
        fr.passThrough();
        if (loud <= -70.f) {
            prev = -1;
            return;
        }
        int64_t youngest = std::max((int64_t)n, (int64_t)(0.1f * ctx.sr));
        int64_t oldest = std::min((int64_t)(memSec * ctx.sr), ringMask - 2 * kMaxN);
        int64_t best = -1;
        float bestD = tol;
        int64_t from = std::max((int64_t)0, count - cap);
        for (int64_t j = count - 1; j >= from; j--) {
            int s = (int)(j % cap);
            int64_t age = (hold ? wpos : now) - fEnd[s];
            if (age < youngest) continue;
            if (age > oldest) break;
            if (fLoud[s] < loud + margin) continue;
            if (!unlimited && fUses[s] >= reuse) continue;
            const float* d = &fDesc[(size_t)s * kDesc];
            float dist = 0.f;
            for (int b = 0; b < kDesc; b++) dist += std::fabs(std::max(d[b], -120.f) - std::max(desc[b], -120.f));
            dist /= kDesc;
            if (j == prev + 1) dist *= 0.5f;
            if (dist < bestD) { bestD = dist; best = j; }
        }
        if (best < 0) {
            prev = -1;
            return;
        }
        int s = (int)(best % cap);
        fUses[s]++;
        prev = best;
        recall(fr, fEnd[s]);
    }
};

} // namespace farrago
