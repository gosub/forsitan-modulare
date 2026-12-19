// farrago - Packets: copies of the sound, offset in time, each sliding in
// pitch inside every packet (ideas.md C7, after CDP's `phasor`, written
// here from its documented behaviour). Wishart's own note: not to be
// compared with a standard phaser.
//
// STREAMS copies, the k-th OFFSET x k / (STREAMS - 1) late. Each copy is cut
// into packets, RATE a second, two to a copy overlapping by half, each
// under a Hann window; inside a packet the pitch slides by SHIFT semitones
// (0 to 12) and, by variant:
//
//   Arch       up to SHIFT and back, so every packet is a small swell
//   Dip        down to SHIFT and back
//   Ramp       from nothing up to SHIFT, then the next packet starts
//              again: a glide without end
//   Alternate  as Arch, the odd streams dipping instead
//
// The streams start their packets at staggered times, so they phase
// against each other.
#pragma once

#include "engine.hpp"
#include <vector>

namespace farrago {

struct Packets : Engine {
    enum { ARCH, DIP, RAMP, ALTERNATE, VARIANTS };
    static const int kStreams = 8;
    static float ringSec() { return 6.f; }

    struct Grain {
        bool on = false;
        double pos = 0.0; // where in the ring it reads
        int len = 0, at = 0;
        float shift = 0.f; // semitones at the top of the slide
    };

    std::vector<float> ring[2];
    int mask = 0;
    int64_t n = 0;
    float sr = 48000.f;
    Grain g[kStreams][2];
    double clock[kStreams]; // half packets gone by, per stream; < 0 before the first

    int streams = 4;
    float rateHz = 4.f, shiftSemis = 3.f, offsetSec = 0.1f;

    const char* name() const override { return "Packets"; }
    const char* family() const override { return "Time"; }
    int variantCount() const override { return VARIANTS; }
    const char* variantName(int v) const override {
        static const char* names[VARIANTS] = {"Arch", "Dip", "Ramp", "Alternate"};
        return names[v];
    }
    const char* paramLabel(int i) const override {
        static const char* labels[4] = {"streams", "rate", "shift", "offset"};
        return labels[i];
    }

    void prepare(float s) override {
        sr = s;
        int size = nextPow2((int)(ringSec() * s) + 2 * kBlock);
        mask = size - 1;
        for (int c = 0; c < 2; c++) ring[c].assign(size, 0.f);
    }

    void reset(Context&) override {
        for (int c = 0; c < 2; c++) std::fill(ring[c].begin(), ring[c].end(), 0.f);
        n = 0;
        for (int k = 0; k < kStreams; k++) {
            g[k][0].on = g[k][1].on = false;
            clock[k] = -1.0;
        }
    }

    void control(Context&, const Controls& c) override {
        streams = 2 + (int)std::lround(c.p[0] * (kStreams - 2));
        rateHz = expmap(c.p[1], 0.5f, 50.f);
        shiftSemis = 12.f * c.p[2] * c.p[2]; // 3 at the default
        offsetSec = 0.5f * c.p[3];
    }

    // the pitch, in semitones, at u = 0..1 through a packet
    float slide(float u, float top) const {
        if (variant == RAMP) return top * u;
        return top * std::sin(kPi * u);
    }

    void start(Grain& q, int k) {
        q.len = std::max(32, (int)(sr / rateHz));
        float top = shiftSemis;
        if (variant == DIP || (variant == ALTERNATE && (k & 1))) top = -top;
        q.shift = top;
        // a read going faster than the writing starts far enough back
        float lead = top > 0.f ? (std::pow(2.f, top / 12.f) - 1.f) * q.len : 0.f;
        float late = streams > 1 ? offsetSec * sr * k / (streams - 1) : 0.f;
        q.pos = (double)(n - (int64_t)(lead + late) - 2);
        q.at = 0;
        q.on = true;
    }

    float read(int c, double pos) const {
        int64_t i = (int64_t)std::floor(pos);
        float f = (float)(pos - i);
        const std::vector<float>& r = ring[c];
        return r[i & mask] + (r[(i + 1) & mask] - r[i & mask]) * f;
    }

    void process(Context&, const float* inL, const float* inR, float* outL, float* outR) override {
        // the streams are summed at about the input's level
        float norm = 1.f / std::sqrt((float)streams);
        for (int i = 0; i < kBlock; i++) {
            ring[0][n & mask] = inL[i];
            ring[1][n & mask] = inR[i];
            float sl = 0.f, sr2 = 0.f;
            for (int k = 0; k < streams; k++) {
                // two packets a period, half a packet apart; the streams'
                // clocks are staggered by k / STREAMS of a packet
                if (clock[k] < 0.0) {
                    clock[k] = (double)k / kStreams;
                    start(g[k][0], k);
                }
                double before = clock[k];
                clock[k] += 2.0 * rateHz / sr;
                if (std::floor(clock[k]) != std::floor(before)) start(g[k][(int64_t)std::floor(clock[k]) & 1], k);
                for (int h = 0; h < 2; h++) {
                    Grain& q = g[k][h];
                    if (!q.on) continue;
                    float u = (q.at + 0.5f) / q.len;
                    float w = 0.5f - 0.5f * std::cos(2.f * kPi * u);
                    sl += w * read(0, q.pos);
                    sr2 += w * read(1, q.pos);
                    q.pos += std::pow(2.f, slide(u, q.shift) / 12.f);
                    if (++q.at >= q.len) q.on = false;
                }
            }
            outL[i] = sl * norm;
            outR[i] = sr2 * norm;
            n++;
        }
    }
};

} // namespace farrago
