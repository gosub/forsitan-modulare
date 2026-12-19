// farrago - Bubbler: grains read out of a delay line, each at the pitch of
// a note of a chord, and written back into it, so the transpositions stack
// on every pass (ideas.md E4, after Tom Erbe's +bubbler~, written here from
// its description).
//
// Eight grain voices. A grain starts at a random place in the last second,
// lasts a time set by DENSITY, plays at the ratio of a random note of the
// variant's chord (just intonation) times ROOT, in an octave SPREAD may move
// it to, and backwards at SPREAD's chance. The grains are added up; that
// sum, through a resonant lowpass and an atan clip, goes back into the
// delay at FEEDBACK. HOLD stops the writing: the grains go on reading the
// second held.
#pragma once

#include "engine.hpp"
#include <vector>

namespace farrago {

struct Bubbler : Engine {
    enum { MAJOR, MINOR, FIFTHS, CLUSTER, HARMONICS, VARIANTS };
    static const int kVoices = 8;

    struct Grain {
        bool on = false;
        double pos = 0.0; // in the ring
        float rate = 1.f; // samples per sample, negative backwards
        int len = 0, at = 0;
    };

    std::vector<float> ring[2];
    int mask = 0;
    int64_t n = 0;
    float sr = 48000.f;
    Grain g[kVoices];
    float spawn = 0.f; // grains due
    // the feedback path's lowpass, a state-variable filter per channel
    float lp[2] = {0.f, 0.f}, bp[2] = {0.f, 0.f};
    float svfG = 0.2f, svfR = 0.5f;
    float fbL = 0.f, fbR = 0.f;

    float rootSemis = 0.f, feedback = 0.5f, rateHz = 20.f, spread = 0.5f;
    bool hold = false;

    const char* name() const override { return "Bubbler"; }
    const char* family() const override { return "Time"; }
    int variantCount() const override { return VARIANTS; }
    const char* variantName(int v) const override {
        static const char* names[VARIANTS] = {"Major", "Minor", "Fifths", "Cluster", "Harmonics"};
        return names[v];
    }
    const char* paramLabel(int i) const override {
        static const char* labels[4] = {"root", "feedback", "density", "spread"};
        return labels[i];
    }
    // ROOT: two octaves, the middle no transposition, 1 V/oct
    float pitchSpan(int i) const override { return i == 0 ? 2.f : 0.f; }
    // eight grains of about the input's level overlap by about four
    float trim() const override { return 0.6f; }

    void prepare(float s) override {
        sr = s;
        int size = nextPow2((int)(1.5f * s) + 2 * kBlock);
        mask = size - 1;
        for (int c = 0; c < 2; c++) ring[c].assign(size, 0.f);
        // the lowpass at 3 kHz, resonant (Q 2)
        svfG = std::tan(kPi * std::min(3000.f, 0.45f * s) / s);
        svfR = 1.f / (2.f * 2.f);
    }

    void reset(Context&) override {
        for (int c = 0; c < 2; c++) std::fill(ring[c].begin(), ring[c].end(), 0.f);
        n = 0;
        for (int v = 0; v < kVoices; v++) g[v].on = false;
        spawn = 0.f;
        lp[0] = lp[1] = bp[0] = bp[1] = 0.f;
        fbL = fbR = 0.f;
    }

    void control(Context&, const Controls& c) override {
        rootSemis = (c.p[0] - 0.5f) * 24.f;
        feedback = 0.95f * c.p[1];
        rateHz = expmap(c.p[2], 2.f, 80.f);
        spread = c.p[3];
        hold = c.hold;
    }

    float noteRatio(Rng& rng) const {
        static const float major[3] = {1.f, 1.25f, 1.5f};
        static const float minor[3] = {1.f, 1.2f, 1.5f};
        static const float fifths[3] = {1.f, 1.5f, 2.25f};
        static const float cluster[4] = {1.f, 16.f / 15.f, 9.f / 8.f, 1.2f};
        static const float harm[6] = {1.f, 2.f, 3.f, 4.f, 5.f, 6.f};
        switch (variant) {
            case MAJOR: return major[rng.below(3)];
            case MINOR: return minor[rng.below(3)];
            case FIFTHS: return fifths[rng.below(3)];
            case CLUSTER: return cluster[rng.below(4)];
            default: return harm[rng.below(6)] * 0.5f; // around the input's own pitch
        }
    }

    void start(Rng& rng) {
        int v = -1;
        for (int k = 0; k < kVoices; k++)
            if (!g[k].on) { v = k; break; }
        if (v < 0) return;
        Grain& q = g[v];
        float ratio = noteRatio(rng) * std::pow(2.f, rootSemis / 12.f);
        int oct = (int)std::lround(spread * 2.f * rng.bi()); // up to two octaves either way
        ratio *= std::pow(2.f, (float)oct);
        ratio = clampf(ratio, 0.125f, 8.f);
        bool back = rng.uni() < 0.5f * spread;
        // about four grains overlap
        q.len = std::max(64, std::min((int)(0.3f * sr), (int)(4.f * sr / rateHz)));
        // a fast grain reads at most 0.4 s of the ring, so all of it fits
        q.len = std::max(32, std::min(q.len, (int)(0.4f * sr / ratio)));
        // a read ahead of the writing must stay behind it to the end
        float lead = std::max(0.f, ratio - 1.f) * q.len;
        float back0 = back ? ratio * q.len : 0.f;
        float d = lead + back0 + 64.f + rng.uni() * 0.5f * sr;
        q.pos = (double)(n - (int64_t)d);
        q.rate = back ? -ratio : ratio;
        q.at = 0;
        q.on = true;
    }

    float read(int c, double pos) const {
        int64_t i = (int64_t)std::floor(pos);
        float f = (float)(pos - i);
        const std::vector<float>& r = ring[c];
        return r[i & mask] + (r[(i + 1) & mask] - r[i & mask]) * f;
    }

    float svf(int c, float x) {
        // a TPT state-variable lowpass (Zavalishin)
        float g1 = svfG;
        float hp = (x - (2.f * svfR + g1) * bp[c] - lp[c]) / (1.f + 2.f * svfR * g1 + g1 * g1);
        float b = g1 * hp + bp[c];
        float l = g1 * b + lp[c];
        bp[c] = g1 * hp + b;
        lp[c] = g1 * b + l;
        return l;
    }

    void process(Context& ctx, const float* inL, const float* inR, float* outL, float* outR) override {
        Rng& rng = *ctx.rng;
        for (int i = 0; i < kBlock; i++) {
            if (!hold) {
                ring[0][n & mask] = inL[i] + fbL;
                ring[1][n & mask] = inR[i] + fbR;
            }
            spawn += rateHz / sr;
            while (spawn >= 1.f) {
                spawn -= 1.f;
                start(rng);
            }
            float sl = 0.f, sr2 = 0.f;
            for (int v = 0; v < kVoices; v++) {
                Grain& q = g[v];
                if (!q.on) continue;
                float u = (q.at + 0.5f) / q.len;
                float w = 0.5f - 0.5f * std::cos(2.f * kPi * u);
                sl += w * read(0, q.pos);
                sr2 += w * read(1, q.pos);
                q.pos += q.rate;
                if (++q.at >= q.len) q.on = false;
            }
            outL[i] = sl;
            outR[i] = sr2;
            // back into the delay: filtered, then clipped by atan
            fbL = feedback * 0.6366f * std::atan(svf(0, sl));
            fbR = feedback * 0.6366f * std::atan(svf(1, sr2));
            n++;
        }
    }
};

} // namespace farrago
