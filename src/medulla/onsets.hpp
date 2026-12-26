// onsets.hpp - medulla's hits: where each attack starts, how long it lasts,
// and the tempo of the buffer. doc/design/medulla.md 6.5 is the
// specification; test/medulla_probe `onsets` measures it.
//
// Novelty is spectral flux on log-compressed magnitudes (Bello et al. 2005)
// on a short STFT, peaks above a moving median plus SENS's offset are
// attacks, and each is placed to the sample on the rise of the waveform's
// envelope, 1 ms early so a copied hit holds its whole front. A hit lasts
// until the percussive part has fallen 12 dB from its peak, within HIT.
// HOLD keeps a second attack from following too closely (flams, rattles).
// The cut can also be a fixed grid (the buffer's beats in steps), and the
// attacks can be pulled towards that grid by QUANT, which moves where each
// one plays, never where it is cut.
// The tempo comes from the autocorrelation of the novelty, and is rounded
// so the buffer holds a whole number of beats.
//
// Offline and Rack-free, run by the worker after the separation.

#pragma once

#include "fft.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

namespace medulla {

enum SliceMode { SLICE_ONSETS = 0, SLICE_GRID };

struct OnsetParams {
    float sens = 0.5f;          // SENS 0..1: more attacks towards 1
    float holdMs = 60.f;        // HOLD: no attack within this long of the last one
    float hitMaxMs = 60.f;      // HIT: the longest hit, ms
    int slice = SLICE_ONSETS;   // cut at the attacks, or on a grid
    double gridDiv = 4.;        // grid steps per beat (4 = sixteenths, 0.25 = a bar of 4/4)
    float quant = 0.f;          // QUANT 0..1: attacks moved towards the grid
};

struct Hits {
    std::vector<long> onset;    // sample of each attack (pre-roll included), ascending
    std::vector<long> length;   // samples of each hit
    // Where each attack goes on the playback timeline, in source samples (it
    // is scaled by the stretch like the rest): the attack itself, or moved
    // towards the grid by QUANT. Ascending, at least 1 ms apart.
    std::vector<double> target;
    double bpm = 0.;            // tempo of the whole buffer, 0 if none was found
    int beats = 0;              // beats in the whole buffer
    size_t size() const { return onset.size(); }
};

const float kOnsetPreRollMs = 1.f;
const float kHitMinMs = 10.f;
const float kHitGapMs = 2.f;      // a hit ends at least this long before the next

// The threshold offset over the moving median, from SENS.
inline float onsetDelta(float sens) {
    sens = std::min(1.f, std::max(0.f, sens));
    return 0.30f - 0.28f * sens;
}

// The novelty curve: spectral flux, one value per hop, normalised to 1.
inline void onsetNovelty(const std::vector<float>& x, int N, int hop, std::vector<float>& nov) {
    long n = (long)x.size();
    long T = n / hop + 1;
    nov.assign(T, 0.f);
    float peak = 0.f;
    for (float v : x) peak = std::max(peak, std::fabs(v));
    if (peak <= 0.f || T < 2) return;
    const float g = 100.f / peak;   // gamma on full scale
    RealFft fft(N);
    AlignedBuf win(N), frame(N), spec(N);
    hann(win.p, N);
    const int B = N / 2 + 1;
    std::vector<float> prev(B, 0.f), cur(B);
    for (long t = 0; t < T; ++t) {
        long start = t * hop - N / 2;
        for (int i = 0; i < N; ++i) {
            long k = start + i;
            frame[i] = (k >= 0 && k < n) ? x[(size_t)k] * win[i] : 0.f;
        }
        fft.forward(frame.p, spec.p);
        float flux = 0.f;
        for (int k = 0; k < B; ++k) {
            float re = k == 0 ? spec[0] : k == N / 2 ? spec[1] : spec[2 * k];
            float im = (k == 0 || k == N / 2) ? 0.f : spec[2 * k + 1];
            cur[k] = std::log1p(g * std::sqrt(re * re + im * im) / N);
            flux += std::max(0.f, cur[k] - prev[k]);   // frame 0 against silence
        }
        nov[t] = flux;
        prev.swap(cur);
    }
    // normalised on the frames after the first: frame 0 is measured against
    // silence and would dwarf the rest
    float m = T > 1 ? *std::max_element(nov.begin() + 1, nov.end()) : nov[0];
    if (m > 0.f)
        for (float& v : nov) v = std::min(1.f, v / m);
}

// |x| through a symmetric one-pole of time constant tau samples.
inline void onsetEnvelope(const std::vector<float>& x, float tau, std::vector<float>& env) {
    long n = (long)x.size();
    env.resize(n);
    float a = std::exp(-1.f / std::max(1.f, tau));
    float y = 0.f;
    for (long i = 0; i < n; ++i) {
        y = a * y + (1.f - a) * std::fabs(x[i]);
        env[i] = y;
    }
    y = 0.f;
    for (long i = n - 1; i >= 0; --i) {
        y = a * y + (1.f - a) * env[i];
        env[i] = y;
    }
}

// Attacks only (no lengths, no tempo): the part SENS changes.
// mid: the original's mid; nov: its novelty, from onsetNovelty with N and hop.
// N is the novelty's FFT size: flux peaks when the attack is a quarter window
// past the frame's centre, where the Hann window rises fastest.
inline void onsetPick(const std::vector<float>& mid, const std::vector<float>& nov, int N, int hop,
                      float sr, const OnsetParams& prm, std::vector<long>& out) {
    out.clear();
    long T = (long)nov.size();
    if (T < 3) return;
    const float delta = onsetDelta(prm.sens);
    const int medHalf = std::max(1, (int)std::lround(0.05f * sr / hop));
    const int minGap = std::max(1, (int)std::lround(prm.holdMs * 0.001f * sr / hop));

    // candidates: local maxima above median + delta
    std::vector<long> cand;
    std::vector<float> win;
    for (long t = 0; t + 1 < T; ++t) {
        float v = nov[t];
        if (!(v > (t > 0 ? nov[t - 1] : 0.f) && v >= nov[t + 1])) continue;
        long a = std::max(0L, t - medHalf), b = std::min(T, t + medHalf + 1);
        win.assign(nov.begin() + a, nov.begin() + b);
        std::nth_element(win.begin(), win.begin() + win.size() / 2, win.end());
        if (v > win[win.size() / 2] + delta) cand.push_back(t);
    }
    // the highest wins within the minimum gap
    std::vector<long> order(cand.size());
    for (size_t i = 0; i < cand.size(); ++i) order[i] = (long)i;
    std::sort(order.begin(), order.end(), [&](long p, long q) { return nov[cand[p]] > nov[cand[q]]; });
    std::vector<long> kept;
    for (long oi : order) {
        long t = cand[oi];
        bool clash = false;
        for (long k : kept)
            if (std::labs(k - t) < minGap) { clash = true; break; }
        if (!clash) kept.push_back(t);
    }
    std::sort(kept.begin(), kept.end());

    // To the sample: near the frame, the point where the energy of the next
    // millisecond most exceeds that of the last one. An abrupt attack peaks
    // there exactly, whatever tail of an earlier sound runs under it. The
    // energy is of the first difference: a low tone under the hit (a kick's
    // tail) would otherwise swing the ratio with its own phase.
    long n = (long)mid.size();
    const long w = std::max(4L, (long)std::lround(0.001f * sr));
    const long pre = (long)std::lround(kOnsetPreRollMs * 0.001f * sr);
    std::vector<double> cum(n + 1, 0.);
    for (long i = 0; i < n; ++i) {
        double dx = (double)mid[i] - (i > 0 ? mid[i - 1] : 0.f);
        cum[i + 1] = cum[i] + dx * dx;
    }
    auto energy = [&](long a, long b) {
        a = std::max(0L, a);
        b = std::min(n, b);
        return b > a ? cum[b] - cum[a] : 0.;
    };
    const double eps = 1e-9 * (cum[n] / std::max(1L, n)) * w + 1e-20;
    long last = -1;
    for (long t : kept) {
        long c = t * hop + N / 4;
        long a = std::max(0L, c - 4L * hop), b = std::min(n - 1, c + 4L * hop);
        long m = a;
        double best = -1e300;
        for (long i = a; i <= b; ++i) {
            double r = std::log((energy(i, i + w) + eps) / (energy(i - w, i) + eps));
            if (r > best) { best = r; m = i; }
        }
        long o = std::max(0L, m - pre);
        if (o <= last) continue;
        out.push_back(o);
        last = o;
    }
}

// Each hit's length, from the percussive part's envelope.
inline void onsetLengths(const std::vector<float>& perc, float sr, const OnsetParams& prm,
                         const std::vector<long>& onset, std::vector<long>& len) {
    long n = (long)perc.size();
    len.assign(onset.size(), 0);
    std::vector<float> env;
    onsetEnvelope(perc, 0.005f * sr, env);
    const long minLen = (long)std::lround(kHitMinMs * 0.001f * sr);
    const long maxLen = std::max(minLen, (long)std::lround(prm.hitMaxMs * 0.001f * sr));
    const long gap = (long)std::lround(kHitGapMs * 0.001f * sr);
    const long peakWin = (long)std::lround(0.020f * sr);
    const float drop = std::pow(10.f, -12.f / 20.f);
    for (size_t i = 0; i < onset.size(); ++i) {
        long o = onset[i];
        long lim = (i + 1 < onset.size()) ? onset[i + 1] - gap : n;
        lim = std::max(o + 1, std::min(lim, n));
        long pk = o;
        for (long k = o; k < std::min(lim, o + peakWin); ++k)
            if (env[k] > env[pk]) pk = k;
        long end = std::min(lim, o + maxLen);
        long k = pk;
        while (k < end && env[k] >= env[pk] * drop) ++k;
        long l = std::max(minLen, k - o);
        l = std::min(l, maxLen);
        l = std::min(l, lim - o);
        len[i] = std::max(1L, l);
    }
}

// Tempo from the novelty's autocorrelation, 60..180 bpm, with a mild
// preference for 120 so a loop is not read at half or double its tempo;
// then rounded so the buffer holds whole beats (a power of two if within
// 10%), and the bpm restated from that.
inline void onsetTempo(const std::vector<float>& nov, int hop, float sr, long length,
                       double& bpm, int& beats) {
    bpm = 0.;
    beats = 0;
    long T = (long)nov.size();
    double fps = sr / hop;
    long lagMin = (long)std::floor(fps * 60. / 180.), lagMax = (long)std::ceil(fps * 60. / 60.);
    if (T < lagMax * 2) return;
    double mean = 0.;
    for (float v : nov) mean += v;
    mean /= T;
    std::vector<double> ac(lagMax + 2, 0.);
    for (long lag = lagMin - 1; lag <= lagMax + 1; ++lag) {
        double s = 0.;
        for (long t = lag; t < T; ++t) s += (nov[t] - mean) * (nov[t - lag] - mean);
        ac[lag] = s / (T - lag);
    }
    long best = -1;
    double bestScore = 0.;
    for (long lag = lagMin; lag <= lagMax; ++lag) {
        if (!(ac[lag] > ac[lag - 1] && ac[lag] >= ac[lag + 1])) continue;
        double b = 60. * fps / lag;
        double w = std::exp(-0.5 * std::pow(std::log2(b / 120.) / 0.9, 2.));
        double score = ac[lag] * w;
        if (score > bestScore) { bestScore = score; best = lag; }
    }
    if (best < 0) return;
    double y0 = ac[best - 1], y1 = ac[best], y2 = ac[best + 1];
    double den = y0 - 2. * y1 + y2;
    double lag = best + (den != 0. ? 0.5 * (y0 - y2) / den : 0.);
    double raw = 60. * fps / lag;
    double dur = length / (double)sr;
    double exact = dur * raw / 60.;
    int b = std::max(1, (int)std::lround(exact));
    double p2 = std::pow(2., std::round(std::log2(std::max(1., exact))));
    if (std::fabs(p2 - exact) <= 0.1 * p2) b = (int)p2;
    beats = b;
    bpm = b * 60. / dur;
}

// Everything: attacks, lengths, tempo.
// The grid: the buffer's beats (four if no tempo was found) times gridDiv
// steps, from the buffer's start.
inline double gridStep(const Hits& h, long length, double gridDiv) {
    int beats = h.beats > 0 ? h.beats : 4;
    return (double)length / (beats * std::max(1. / 64., gridDiv));
}

// Each attack's place on the timeline: moved by quant towards the nearest
// grid line, kept in order and at least 1 ms after the one before.
inline void placeTargets(Hits& h, long length, float sr, const OnsetParams& prm) {
    h.target.resize(h.onset.size());
    double step = gridStep(h, length, prm.gridDiv);
    double q = std::min(1.f, std::max(0.f, prm.quant));
    double gap = 0.001 * sr;
    double last = -1e300;
    for (size_t i = 0; i < h.onset.size(); ++i) {
        double o = (double)h.onset[i];
        double g = std::round(o / step) * step;
        double t = o + q * (g - o);
        t = std::max(t, last + gap);
        t = std::min(std::max(t, 0.), (double)length - 1.);
        h.target[i] = t;
        last = t;
    }
}

// Everything: attacks (or grid lines), lengths, tempo, places.
inline Hits findHits(const std::vector<float>& mid, const std::vector<float>& perc, float sr,
                     const OnsetParams& prm) {
    Hits h;
    const int N = 1024, hop = 128;
    long n = (long)mid.size();
    std::vector<float> nov;
    onsetNovelty(mid, N, hop, nov);
    onsetTempo(nov, hop, sr, n, h.bpm, h.beats);
    if (prm.slice == SLICE_GRID) {
        // every grid line is a slice; its hit is whatever starts there
        double step = gridStep(h, n, prm.gridDiv);
        for (double x = 0.; x < n - 1; x += step) h.onset.push_back((long)std::lround(x));
        h.onset.erase(std::unique(h.onset.begin(), h.onset.end()), h.onset.end());
        onsetLengths(perc, sr, prm, h.onset, h.length);
        h.target.assign(h.onset.begin(), h.onset.end());
        return h;
    }
    onsetPick(mid, nov, N, hop, sr, prm, h.onset);
    onsetLengths(perc, sr, prm, h.onset, h.length);
    placeTargets(h, n, sr, prm);
    return h;
}

} // namespace medulla
