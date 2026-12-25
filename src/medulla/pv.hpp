// pv.hpp - medulla's streaming phase vocoder, for the harmonic component.
//
// Every hop of Hs = N/4 output samples it reads two frames at the head,
// at p - Hs and at p (always in that order, whatever way the head runs), and
// from their phase difference the instantaneous frequency of each bin. The
// output phase advances by that frequency times Hs; the magnitude is the
// frame at p. The frame behind p rather than ahead of it is what makes 1x
// exact: when the head did move by Hs, the advance applied is the one the
// input made between the two frames, so the output phase is the input's, for
// noise as much as for tones. Measured forward, every hop would apply the
// next hop's advance, which scrambles anything not stationary (-20 dB).
// Because nothing assumes the head moved by any particular amount since the
// last hop, the same code serves any stretch, freeze (p still), reverse (p
// running back) and scrub (p wherever POS puts it).
//
// Phase modes (doc/design/medulla.md 7.6):
//   Standard      each bin propagates its own phase; after a jump of the head
//                 and at 1x it takes the source's
//   Phase locked  identity phase locking (Laroche and Dolson 1999): peaks
//                 propagate, the bins around a peak keep their analysed
//                 phase relation to it
//   Random        new random phases every frame (Paulstretch)
//
// Pitch (7.11) is done in the spectrum: locked mode moves each peak's region
// whole to round(rho * k_peak) and advances its phase at rho times the
// peak's frequency; the other modes move bin k to round(rho * k).
//
// Stereo linked: frequencies and phase propagation come from the mid, and
// each channel adds its own analysed phase offset from the mid, so the
// interaural phase differences survive.
//
// Latency: a frame centred on p is written starting at the current output
// sample, so the output trails the head by N/2 samples.
//
// No allocation after construction: buffers are sized for N = 8192, and the
// three FFT sizes are all set up in advance.

#pragma once

#include "fft.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>

namespace medulla {

enum PvPhase { PV_STANDARD = 0, PV_LOCKED, PV_RANDOM };

// A read-only view of one component's samples: one or two channels.
struct Source {
    const float* ch[2] = { nullptr, nullptr };
    int channels = 0;
    long length = 0;
    float at(int c, long n) const {
        if (n < 0 || n >= length) return 0.f;
        return ch[c < channels ? c : 0][n];
    }
};

inline float princarg(float x) {
    const float twoPi = 6.283185307179586f;
    return x - twoPi * std::floor((x + 3.14159265358979f) / twoPi);
}

struct Xorshift {
    uint32_t s = 0x9e3779b9u;
    uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float uniform() { return (next() >> 8) * (1.f / 16777216.f); }   // 0..1
};

struct PhaseVocoder {
    static const int kMaxN = 8192;
    static const int kMaxB = kMaxN / 2 + 1;
    static const int kAccSize = 2 * kMaxN;   // power of two
    static const int kAccMask = kAccSize - 1;

    // settings, read at each hop
    int size = 4096;
    int phaseMode = PV_STANDARD;
    bool linked = true;

    // state
    int N = 0, hop = 0, counter = 0;
    bool fresh = true;
    bool moved = false;      // lastMove is known
    long lastStart = 0, lastMove = 0;
    int readIdx = 0;
    Xorshift rng;

    RealFft fft2048, fft4096, fft8192;
    AlignedBuf win2048, win4096, win8192;
    AlignedBuf frame, specA[2], specB, out[2], time;
    float acc[2][kAccSize];
    float phPrev[2][kMaxB];          // the output phase per bin, per phase group
    float refARe[kMaxB], refAIm[kMaxB];   // the reference's frame at p
    float magR[kMaxB], phRA[kMaxB], omega[kMaxB], theta[kMaxB];
    float rotRe[kMaxB], rotIm[kMaxB];     // e^(i theta)
    int tgt[kMaxB];
    int peaks[kMaxB];
    float refRe[kMaxB], refIm[kMaxB];

    PhaseVocoder() {
        fft2048.init(2048);
        fft4096.init(4096);
        fft8192.init(8192);
        win2048.resize(2048); hann(win2048.p, 2048);
        win4096.resize(4096); hann(win4096.p, 4096);
        win8192.resize(8192); hann(win8192.p, 8192);
        frame.resize(kMaxN);
        specB.resize(kMaxN);
        time.resize(kMaxN);
        for (int c = 0; c < 2; ++c) {
            specA[c].resize(kMaxN);
            out[c].resize(kMaxN);
        }
        reset();
    }

    void reset() {
        std::memset(acc, 0, sizeof acc);
        std::memset(phPrev, 0, sizeof phPrev);
        counter = 0;
        readIdx = 0;
        fresh = true;
        moved = false;
        N = 0;
    }

    int latency() const { return (N ? N : size) / 2; }
    bool due() const { return counter == 0; }   // the next process() reads its position

    RealFft& fftFor(int n) { return n == 2048 ? fft2048 : n == 8192 ? fft8192 : fft4096; }
    const float* winFor(int n) { return n == 2048 ? win2048.p : n == 8192 ? win8192.p : win4096.p; }

    // One output sample per channel. pos is the head; rho the pitch factor.
    void process(const Source& src, double pos, float rho, float* outL, float* outR) {
        if (counter == 0) {
            if (N != size) {
                N = size;
                hop = N / 4;
                fresh = true;
            }
            if (src.length > 0) synth(src, pos, rho);
        }
        int i = readIdx;
        *outL = acc[0][i];
        *outR = acc[1][i];
        acc[0][i] = 0.f;
        acc[1][i] = 0.f;
        readIdx = (readIdx + 1) & kAccMask;
        if (++counter >= hop) counter = 0;
    }

    // ---------------------------------------------------------------- one hop

    static void binOf(const float* s, int k, int N, float& re, float& im) {
        if (k == 0) { re = s[0]; im = 0.f; }
        else if (k == N / 2) { re = s[1]; im = 0.f; }
        else { re = s[2 * k]; im = s[2 * k + 1]; }
    }
    static void addBin(float* s, int k, int N, float re, float im) {
        if (k == 0) s[0] += re;
        else if (k == N / 2) s[1] += re;
        else { s[2 * k] += re; s[2 * k + 1] += im; }
    }

    void loadFrame(const Source& src, int c, long start, const float* w) {
        for (int i = 0; i < N; ++i) frame[i] = src.at(c, start + i) * w[i];
    }
    void loadMidFrame(const Source& src, long start, const float* w) {
        for (int i = 0; i < N; ++i)
            frame[i] = 0.5f * (src.at(0, start + i) + src.at(1, start + i)) * w[i];
    }

    void synth(const Source& src, double pos, float rho) {
        const int B = N / 2 + 1;
        const float* w = winFor(N);
        RealFft& fft = fftFor(N);
        const int chans = src.channels >= 2 ? 2 : 1;
        const long startA = (long)std::floor(pos) - N / 2;
        const long startB = startA - hop;   // the frame behind p
        const float twoPi = 6.283185307179586f;
        const float binW = twoPi / N;
        const bool groupLinked = linked && chans == 2;
        const bool own = ownPhases(startA, rho);

        // frames at p, per channel
        for (int c = 0; c < chans; ++c) {
            loadFrame(src, c, startA, w);
            fft.forward(frame.p, specA[c].p);
        }
        for (int c = 0; c < chans; ++c) out[c].zero();

        int groups = groupLinked ? 1 : chans;
        for (int g = 0; g < groups; ++g) {
            // the reference the phases are propagated on: the mid, or the channel
            for (int k = 0; k < B; ++k) {
                float re, im;
                binOf(specA[g].p, k, N, re, im);
                if (groupLinked) {
                    float br, bi;
                    binOf(specA[1].p, k, N, br, bi);
                    re = 0.5f * (re + br);
                    im = 0.5f * (im + bi);
                }
                refARe[k] = re;
                refAIm[k] = im;
                magR[k] = std::sqrt(re * re + im * im);
                phRA[k] = std::atan2(im, re);
            }
            if (groupLinked) loadMidFrame(src, startB, w);
            else loadFrame(src, g, startB, w);
            fft.forward(frame.p, specB.p);
            for (int k = 0; k < B; ++k) {
                float re, im;
                binOf(specB.p, k, N, re, im);
                float phB = std::atan2(im, re);
                float expect = binW * k * hop;
                omega[k] = binW * k + princarg(phRA[k] - phB - expect) / hop;
            }

            float* prev = phPrev[g];
            planPhases(B, rho, prev, own);
            for (int k = 0; k < B; ++k) {
                rotRe[k] = std::cos(theta[k]);
                rotIm[k] = std::sin(theta[k]);
            }

            // the reference's own output, for next hop's propagation
            for (int k = 0; k < B; ++k) { refRe[k] = 0.f; refIm[k] = 0.f; }
            for (int k = 0; k < B; ++k) {
                int j = tgt[k];
                if (j < 0) continue;
                refRe[j] += magR[k] * rotRe[k];
                refIm[j] += magR[k] * rotIm[k];
            }
            for (int j = 0; j < B; ++j)
                if (refRe[j] != 0.f || refIm[j] != 0.f) prev[j] = std::atan2(refIm[j], refRe[j]);

            if (!groupLinked) {
                // a channel on its own is its reference
                for (int j = 0; j < B; ++j) addBin(out[g].p, j, N, refRe[j], refIm[j]);
                continue;
            }
            // Linked: each channel keeps its magnitude and its analysed phase
            // offset from the mid: X_c * conj(X_mid) / |X_mid|, turned by the
            // planned phase. Where the mid cancels (L = -R) there is no
            // offset to keep, and the channel turns from its own phase.
            for (int c = 0; c < chans; ++c) {
                for (int k = 0; k < B; ++k) {
                    int j = tgt[k];
                    if (j < 0) continue;
                    float xr, xi;
                    binOf(specA[c].p, k, N, xr, xi);
                    float m = magR[k];
                    float ur, ui;
                    if (m > 1e-6f * (std::fabs(xr) + std::fabs(xi)) && m > 1e-20f) {
                        float inv = 1.f / m;
                        ur = (xr * refARe[k] + xi * refAIm[k]) * inv;
                        ui = (xi * refARe[k] - xr * refAIm[k]) * inv;
                    }
                    else {
                        ur = xr;
                        ui = xi;
                    }
                    addBin(out[c].p, j, N, ur * rotRe[k] - ui * rotIm[k], ur * rotIm[k] + ui * rotRe[k]);
                }
            }
        }
        // Random phases spread each frame evenly over its length and leave the
        // frames unrelated, so they add in power: 4 (3/8)^2 = 0.75^2 of it,
        // against 1.5^2 when the phases are kept, 6 dB down.
        const float makeup = phaseMode == PV_RANDOM && !fresh ? 2.f : 1.f;
        fresh = false;

        // back to time, windowed, into the accumulator. Hann analysis and
        // synthesis at hop N/4 overlap to 1.5; the inverse FFT is scaled by N.
        const float g = makeup / (1.5f * N);
        for (int c = 0; c < 2; ++c) {
            int sc = c < chans ? c : 0;
            fft.inverse(out[sc].p, time.p);
            float* a = acc[c];
            for (int i = 0; i < N; ++i)
                a[(readIdx + i) & kAccMask] += time[i] * w[i] * g;
        }
    }

    // Whether Standard takes this frame's phases from the source instead of
    // propagating them. Propagated per bin, the phases left by a jump of the
    // head (a loop's turn, a hit in BEAT, a new material) keep the relation
    // they had where it came from, and neighbouring bins cancel from then on,
    // at 1x too. So: after a jump, and where the head moves as the output
    // does, when the source's phases are the right ones.
    bool ownPhases(long start, float rho) {
        if (fresh) moved = false;
        long move = start - lastStart;
        bool jump = !fresh && moved && std::labs(move - lastMove) > hop;
        moved = !fresh && !jump;
        lastMove = move;
        lastStart = start;
        return jump || (!fresh && move == hop && rho == 1.f);
    }

    // theta[k] and tgt[k] for every source bin, from magR/phRA/omega
    void planPhases(int B, float rho, float* prev, bool own) {
        const int last = B - 1;
        auto target = [&](int k) {
            int j = (int)std::lround(k * rho);
            return (j >= 0 && j <= last) ? j : -1;
        };
        if (fresh || (own && phaseMode == PV_STANDARD)) {
            for (int k = 0; k < B; ++k) {
                tgt[k] = target(k);
                theta[k] = phRA[k];
            }
            return;
        }
        if (phaseMode == PV_RANDOM) {
            const float twoPi = 6.283185307179586f;
            for (int k = 0; k < B; ++k) {
                tgt[k] = target(k);
                theta[k] = twoPi * rng.uniform();
            }
            return;
        }
        if (phaseMode == PV_STANDARD) {
            for (int k = 0; k < B; ++k) {
                int j = target(k);
                tgt[k] = j;
                theta[k] = j < 0 ? 0.f : prev[j] + rho * omega[k] * hop;
            }
            return;
        }
        // phase locked: peaks are bins above their two neighbours each side
        int np = 0;
        for (int k = 2; k < B - 2; ++k) {
            float m = magR[k];
            if (m > magR[k - 1] && m >= magR[k + 1] && m > magR[k - 2] && m >= magR[k + 2])
                peaks[np++] = k;
        }
        if (np == 0) {
            // nothing to lock to: propagate per bin
            for (int k = 0; k < B; ++k) {
                int j = target(k);
                tgt[k] = j;
                theta[k] = j < 0 ? 0.f : prev[j] + rho * omega[k] * hop;
            }
            return;
        }
        // regions end at the lowest bin between two peaks
        int lo = 0;
        for (int i = 0; i < np; ++i) {
            int kp = peaks[i];
            int hi;
            if (i + 1 < np) {
                int kn = peaks[i + 1];
                hi = kp;
                for (int k = kp + 1; k < kn; ++k)
                    if (magR[k] < magR[hi]) hi = k;
                if (hi == kp) hi = (kp + kn) / 2;
            }
            else {
                hi = B - 1;
            }
            int jp = (int)std::lround(kp * rho);
            int shift = jp - kp;
            float thPeak = (jp >= 0 && jp <= last) ? prev[jp] + rho * omega[kp] * hop : 0.f;
            for (int k = lo; k <= hi; ++k) {
                int j = k + shift;
                tgt[k] = (j >= 0 && j <= last) ? j : -1;
                theta[k] = thPeak + phRA[k] - phRA[kp];
            }
            lo = hi + 1;
        }
    }
};

} // namespace medulla
