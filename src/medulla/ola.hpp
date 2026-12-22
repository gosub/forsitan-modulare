// ola.hpp - medulla's overlap-add, for the percussive and residual components.
//
// Every hop of N/2 output samples one Hann grain of N samples is read around
// the head and added in; Hann at hop N/2 sums to exactly one. No FFT, no
// phase: noise and transients do not need any, and an OLA keeps attacks
// sharp where a phase vocoder would smear them.
//
// The grain is read centred on p plus a random jitter (7.7), over N * rho
// source samples resampled to N (cubic), which is the pitch shift (7.11):
// rho > 1 reads more source in the same time, higher and shorter. A reversed
// grain reads the same span backwards (7.10).
//
// The jitter is there to hide the repeats of a stretch. Where consecutive
// grains read the source end to end (1x and pitch 0, or a reversed grain on a
// head going back at 1x) there are none to hide and it would only smear the
// sound, so its range follows how far the head is from that, whole from a
// tenth of a hop on: at 1x the output is the input.
//
// Latency N/2, like the phase vocoder's: the grain centred on p is written
// starting at the current output sample.

#pragma once

#include "pv.hpp"   // Source, Xorshift

#include <algorithm>
#include <cmath>
#include <cstring>

namespace medulla {

enum OlaJitter { JITTER_OFF = 0, JITTER_LOW, JITTER_HIGH };

struct GrainOla {
    static const int kMaxN = 1024;
    static const int kAccSize = 2 * kMaxN;
    static const int kAccMask = kAccSize - 1;

    // settings, read at each hop
    int size = 512;
    int jitter = JITTER_LOW;

    int N = 0, hop = 0, counter = 0, readIdx = 0;
    double lastPos = 0., slip = 0.;   // the last grain's centre; 0..1 of the jitter in use
    bool started = false;
    Xorshift rng;
    float acc[2][kAccSize];
    float win256[256], win512[512], win1024[1024];

    GrainOla() {
        hann(win256, 256);
        hann(win512, 512);
        hann(win1024, 1024);
        reset();
    }

    void seed(uint32_t s) { rng.s = s ? s : 1u; }

    void reset() {
        std::memset(acc, 0, sizeof acc);
        counter = 0;
        readIdx = 0;
        N = 0;
        slip = 0.;
        started = false;
    }

    int latency() const { return (N ? N : size) / 2; }
    bool due() const { return counter == 0; }   // the next process() reads its position

    const float* winFor(int n) const { return n == 256 ? win256 : n == 1024 ? win1024 : win512; }

    static float cubic(const Source& src, int c, double x) {
        long i = (long)std::floor(x);
        float t = (float)(x - i);
        float y0 = src.at(c, i - 1), y1 = src.at(c, i), y2 = src.at(c, i + 1), y3 = src.at(c, i + 2);
        // Catmull-Rom
        float a = -0.5f * y0 + 1.5f * y1 - 1.5f * y2 + 0.5f * y3;
        float b = y0 - 2.5f * y1 + 2.f * y2 - 0.5f * y3;
        float cc = -0.5f * y0 + 0.5f * y2;
        return ((a * t + b) * t + cc) * t + y1;
    }

    void process(const Source& src, double pos, float rho, bool reverse,
                 float* outL, float* outR) {
        if (counter == 0) {
            if (N != size) {
                N = size;
                hop = N / 2;
            }
            if (src.length > 0) grain(src, pos, rho, reverse);
        }
        int i = readIdx;
        *outL = acc[0][i];
        *outR = acc[1][i];
        acc[0][i] = 0.f;
        acc[1][i] = 0.f;
        readIdx = (readIdx + 1) & kAccMask;
        if (++counter >= hop) counter = 0;
    }

    void grain(const Source& src, double pos, float rho, bool reverse) {
        const float* w = winFor(N);
        if (started) {
            double adv = pos - lastPos;
            // a loop's seam or a retrigger is a jump, not a speed
            if (std::fabs(adv) < 8. * hop) {
                double off = std::fabs(adv - (reverse ? -rho : rho) * hop) / hop;
                slip = off < 1e-3 ? 0. : std::min(1., 10. * off);
            }
        }
        lastPos = pos;
        started = true;
        double j = 0.;
        if (jitter != JITTER_OFF && slip > 0.) {
            double range = slip * (jitter == JITTER_HIGH ? N : N / 4.0);
            j = std::round((2.0 * rng.uniform() - 1.0) * range);
        }
        double centre = pos + j;
        double step = reverse ? -rho : rho;
        double x0 = centre - step * (N / 2);
        bool exact = rho == 1.f;
        const int chans = src.channels >= 2 ? 2 : 1;
        for (int c = 0; c < chans; ++c) {
            float* a = acc[c];
            if (exact) {
                long n0 = (long)std::floor(x0);
                long d = reverse ? -1 : 1;
                for (int i = 0; i < N; ++i)
                    a[(readIdx + i) & kAccMask] += src.at(c, n0 + d * i) * w[i];
            }
            else {
                for (int i = 0; i < N; ++i)
                    a[(readIdx + i) & kAccMask] += cubic(src, c, x0 + step * i) * w[i];
            }
        }
        if (chans == 1) {
            for (int i = 0; i < N; ++i) {
                int k = (readIdx + i) & kAccMask;
                acc[1][k] = acc[0][k];
            }
        }
    }
};

} // namespace medulla
