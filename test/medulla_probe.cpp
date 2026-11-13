// medulla_probe - measurement harness for the medulla engine. It drives the
// headers in src/medulla/ directly and needs no Rack beyond pffft.
//
//   ./medulla_probe recon    H + P against the input, mono and stereo, linked
//                            and independent, every FFT size (< -80 dB)
//   ./medulla_probe split    a sine lands in H, a click train in P, BIAS
//                            moves energy between them
//   ./medulla_probe time     60 s stereo at 48 kHz, N_a 4096 (< 5 s)
//   ./medulla_probe identity at 1x, pitch 0, MIX against the input delayed
//                            by the PV's latency (< -30 dB), per PV mode/size
//   ./medulla_probe freeze   a frozen sine: level steady, no periodic clicks
//   ./medulla_probe speed    STRETCH 2x and 1/2x: both heads at that speed
//   ./medulla_probe reverse  REVERSE at 1x: MIX's envelope is the input's
//                            reversed; flipping direction makes no click
//   ./medulla_probe pitch    +12 on a 440 Hz sine gives 880 Hz in H; P moves
//                            a resonant noise's centroid by the same ratio;
//                            per-component pitch leaves the heads alone
//   ./medulla_probe loops    loop modes: wrap, sync to H, one-shot end
//   ./medulla_probe onsets   a synthetic drum loop: every attack found within
//                            2 ms, no false ones, the tempo within 1%, hits
//                            that end before the next attack
//   ./medulla_probe fuzz     random controls and events: finite and bounded
//   ./medulla_probe cpu      ns per sample, stereo, per PV size
//
// Every command exits nonzero on a failed check.

#include "../src/medulla/engine.hpp"
#include "../src/medulla/hpss.hpp"
#include "../src/medulla/onsets.hpp"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>
#include <vector>

using namespace medulla;

static float SR = 48000.f;
static int failures = 0;

static void check(bool ok, const char* what) {
    printf("  %s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) failures++;
}

static double energy(const std::vector<float>& x) {
    double e = 0.;
    for (float v : x) e += (double)v * v;
    return e;
}
static double db(double ratio) { return 10.0 * std::log10(std::max(ratio, 1e-30)); }

// a test signal: a sine, clicks and a little noise, in volts
static std::vector<float> mixture(size_t n, float sineHz, float sineAmp,
                                  float clickEvery, float clickAmp, float noiseAmp,
                                  unsigned seed) {
    std::vector<float> x(n, 0.f);
    std::mt19937 rng(seed);
    std::uniform_real_distribution<float> u(-1.f, 1.f);
    for (size_t i = 0; i < n; ++i) {
        x[i] = sineAmp * (float)std::sin(2.0 * M_PI * sineHz * i / SR) + noiseAmp * u(rng);
    }
    if (clickEvery > 0.f) {
        size_t step = (size_t)(clickEvery * SR);
        for (size_t i = step / 2; i < n; i += step)
            for (int j = 0; j < 32 && i + j < n; ++j)
                x[i + j] += clickAmp * std::exp(-j / 6.f) * u(rng);
    }
    return x;
}

// ---------------------------------------------------------------- recon

static int cmdRecon() {
    printf("recon: H + P against the input\n");
    size_t n = (size_t)(3.0f * SR) + 777;   // not a multiple of the hop
    std::vector<float> a = mixture(n, 330.f, 3.f, 0.25f, 4.f, 0.3f, 1);
    std::vector<float> b = mixture(n, 523.f, 2.f, 0.37f, 3.f, 0.5f, 2);
    const float* in[2] = { a.data(), b.data() };
    for (int channels = 1; channels <= 2; ++channels)
    for (int linked = 0; linked <= 1; ++linked)
    for (int fftSize : { 2048, 4096, 8192 }) {
        if (channels == 1 && !linked) continue;
        HpssParams prm;
        prm.fftSize = fftSize;
        prm.linked = linked;
        prm.bias = 0.3f;
        std::vector<float> h[2], p[2];
        bool ok = hpss(in, channels, n, SR, prm, h, p);
        double worst = -400.;
        for (int c = 0; c < channels; ++c) {
            std::vector<float> d(n);
            for (size_t i = 0; i < n; ++i) d[i] = h[c][i] + p[c][i] - in[c][i];
            worst = std::max(worst, db(energy(d) / energy(c ? b : a)));
        }
        char what[160];
        snprintf(what, sizeof what, "%s N=%d %s: error %.1f dB",
                 channels == 1 ? "mono  " : "stereo", fftSize,
                 linked ? "linked" : "indep ", worst);
        check(ok && worst < -80., what);
        // P is the input minus H, and the H share must not be trivial
        if (fftSize == 4096 && channels == 1)
            check(energy(h[0]) > 0.5 * energy(a) && energy(p[0]) > 0.001 * energy(a),
                  "  both parts carry something");
    }
    return failures ? 1 : 0;
}

// ---------------------------------------------------------------- split

static int cmdSplit() {
    printf("split: where each kind of signal lands\n");
    size_t n = (size_t)(4.f * SR);
    HpssParams prm;
    std::vector<float> h[1], p[1];

    std::vector<float> sine = mixture(n, 440.f, 5.f, 0.f, 0.f, 0.f, 3);
    const float* in[1] = { sine.data() };
    hpss(in, 1, n, SR, prm, h, p);
    double fh = energy(h[0]) / energy(sine);
    char what[160];
    snprintf(what, sizeof what, "sine 440 Hz: %.1f%% of the energy in H", 100. * fh);
    check(fh > 0.95, what);

    std::vector<float> clicks = mixture(n, 0.f, 0.f, 0.2f, 5.f, 0.f, 4);
    in[0] = clicks.data();
    hpss(in, 1, n, SR, prm, h, p);
    double fp = energy(p[0]) / energy(clicks);
    snprintf(what, sizeof what, "click train: %.1f%% of the energy in P", 100. * fp);
    check(fp > 0.8, what);

    std::vector<float> mix = mixture(n, 330.f, 3.f, 0.25f, 4.f, 0.3f, 5);
    in[0] = mix.data();
    double share[3];
    float biases[3] = { -1.f, 0.f, 1.f };
    for (int i = 0; i < 3; ++i) {
        prm.bias = biases[i];
        hpss(in, 1, n, SR, prm, h, p);
        share[i] = energy(p[0]) / (energy(h[0]) + energy(p[0]));
    }
    snprintf(what, sizeof what, "BIAS -1 / 0 / +1: P share %.1f%% / %.1f%% / %.1f%%",
             100. * share[0], 100. * share[1], 100. * share[2]);
    check(share[0] < share[1] && share[1] < share[2], what);
    return failures ? 1 : 0;
}

// ---------------------------------------------------------------- time

static int cmdTime() {
    printf("time: 60 s stereo at 48 kHz\n");
    size_t n = (size_t)(60.f * SR);
    std::vector<float> a = mixture(n, 330.f, 3.f, 0.25f, 4.f, 0.3f, 6);
    std::vector<float> b = mixture(n, 523.f, 2.f, 0.37f, 3.f, 0.5f, 7);
    const float* in[2] = { a.data(), b.data() };
    struct Case { const char* name; HpssParams prm; } cases[3];
    cases[0].name = "defaults (H 200 ms, P 500 Hz)";
    cases[1].name = "longest medians (H 1000 ms, P 4000 Hz)";
    cases[1].prm.hLenMs = 1000.f;
    cases[1].prm.pLenHz = 4000.f;
    cases[2].name = "independent stereo masks";
    cases[2].prm.linked = false;
    for (auto& cs : cases) {
        std::vector<float> h[2], p[2];
        auto t0 = std::chrono::steady_clock::now();
        hpss(in, 2, n, SR, cs.prm, h, p);
        double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        char what[160];
        snprintf(what, sizeof what, "%s: %.2f s", cs.name, s);
        check(s < 5.0, what);
    }
    return failures ? 1 : 0;
}

// ---------------------------------------------------------------- drums

// A synthetic drum loop on a 16th grid with known attacks: kicks with a long
// tonal tail, snares of noise and tone, hats of short noise, some quiet.
struct DrumLoop {
    std::vector<float> x;
    std::vector<long> truth;    // the sample each event starts on
    double bpm = 100.;
    int beats = 8;
};

static DrumLoop drumLoop(double bpm = 100., int bars = 2, unsigned seed = 9) {
    DrumLoop d;
    d.bpm = bpm;
    d.beats = 4 * bars;
    double step = 60. / bpm / 4. * SR;   // a sixteenth, samples
    long n = (long)std::llround(step * 16 * bars);
    d.x.assign(n, 0.f);
    std::mt19937 rng(seed);
    std::uniform_real_distribution<float> u(-1.f, 1.f);
    //                 0  1  2  3  4  5  6  7  8  9 10 11 12 13 14 15
    const char* kick = "x.....x.x..x....";
    const char* snr  = "....x.......x..x";
    const char* hat  = "x.x.x.xxx.x.x.x.";
    for (int bar = 0; bar < bars; ++bar)
    for (int k = 0; k < 16; ++k) {
        long t0 = (long)std::llround(step * (16 * bar + k));
        bool any = false;
        if (kick[k] == 'x') {
            any = true;
            double ph = 0.;
            for (long i = 0; i < (long)(0.45 * SR) && t0 + i < n; ++i) {
                double t = i / (double)SR;
                double f = 50. + 70. * std::exp(-t / 0.03);
                ph += 2. * M_PI * f / SR;
                float click = i < (long)(0.002 * SR) ? 2.f * u(rng) : 0.f;
                d.x[t0 + i] += 4.f * (float)(std::exp(-t / 0.18) * std::sin(ph)) + click;
            }
        }
        if (snr[k] == 'x') {
            any = true;
            float amp = (k == 15) ? 1.2f : 3.f;   // a quieter one
            for (long i = 0; i < (long)(0.25 * SR) && t0 + i < n; ++i) {
                double t = i / (double)SR;
                d.x[t0 + i] += amp * (float)(std::exp(-t / 0.05) * u(rng)
                                             + 0.6 * std::exp(-t / 0.08) * std::sin(2. * M_PI * 190. * t));
            }
        }
        if (hat[k] == 'x') {
            any = true;
            float amp = (k % 4 == 2) ? 0.6f : 1.f;
            float prev = 0.f;
            for (long i = 0; i < (long)(0.06 * SR) && t0 + i < n; ++i) {
                double t = i / (double)SR;
                float w = u(rng);
                d.x[t0 + i] += amp * (float)std::exp(-t / 0.012) * (w - prev);
                prev = w;
            }
        }
        if (any) d.truth.push_back(t0);
    }
    return d;
}

static int cmdOnsets() {
    printf("onsets: a synthetic drum loop\n");
    for (double bpm : { 100., 128., 87. }) {
        DrumLoop d = drumLoop(bpm);
        std::vector<float> h[1], p[1];
        const float* in[1] = { d.x.data() };
        hpss(in, 1, d.x.size(), SR, HpssParams(), h, p);
        Hits hits = findHits(d.x, p[0], SR, OnsetParams());
        long pre = (long)std::lround(kOnsetPreRollMs * 0.001 * SR);
        long tol = (long)std::lround(0.002 * SR);
        int found = 0, worst = 0;
        std::vector<bool> used(hits.size(), false);
        for (long t : d.truth) {
            long bestD = 1 << 30;
            size_t bi = 0;
            for (size_t i = 0; i < hits.size(); ++i) {
                long dd = std::labs(hits.onset[i] + pre - t);
                if (dd < bestD) { bestD = dd; bi = i; }
            }
            if (bestD <= tol && !used[bi]) { found++; used[bi] = true; worst = std::max(worst, (int)bestD); }
        }
        int extra = 0;
        for (bool b : used) extra += !b;
        char what[200];
        snprintf(what, sizeof what, "%.0f bpm: %d of %d attacks within 2 ms (worst %.2f ms), %d false",
                 bpm, found, (int)d.truth.size(), worst * 1000. / SR, extra);
        check(found == (int)d.truth.size() && extra == 0, what);
        snprintf(what, sizeof what, "%.0f bpm: tempo %.2f bpm, %d beats", bpm, hits.bpm, hits.beats);
        check(std::fabs(hits.bpm / bpm - 1.) < 0.01 && hits.beats == d.beats, what);
        bool ends = true;
        long shortest = 1 << 30, longest = 0;
        for (size_t i = 0; i < hits.size(); ++i) {
            if (i + 1 < hits.size() && hits.onset[i] + hits.length[i] > hits.onset[i + 1]) ends = false;
            shortest = std::min(shortest, hits.length[i]);
            longest = std::max(longest, hits.length[i]);
        }
        snprintf(what, sizeof what, "%.0f bpm: hits %.1f..%.1f ms, each before the next attack",
                 bpm, shortest * 1000. / SR, longest * 1000. / SR);
        check(ends && longest <= (long)(0.0601 * SR), what);
    }
    // SENS: fewer attacks at 0, at least as many at 1
    DrumLoop d = drumLoop(100.);
    std::vector<float> h[1], p[1];
    const float* in[1] = { d.x.data() };
    hpss(in, 1, d.x.size(), SR, HpssParams(), h, p);
    OnsetParams lo, hi;
    lo.sens = 0.f;
    hi.sens = 1.f;
    size_t nlo = findHits(d.x, p[0], SR, lo).size(), nhi = findHits(d.x, p[0], SR, hi).size();
    char what[120];
    snprintf(what, sizeof what, "SENS 0 / 0.5 / 1: %zu / %zu / %zu attacks", nlo, d.truth.size(), nhi);
    check(nlo < d.truth.size() && nhi >= d.truth.size(), what);
    return failures ? 1 : 0;
}

// ---------------------------------------------------------------- playback

// A buffer and its components, owned here, viewed by a Material.
struct Bench {
    int channels = 1;
    size_t n = 0;
    std::vector<float> src[2], h[2], p[2];
    Material mat;
    void analyse(const HpssParams& prm = HpssParams()) {
        const float* in[2] = { src[0].data(), channels > 1 ? src[1].data() : nullptr };
        hpss(in, channels, n, SR, prm, h, p);
        view();
    }
    // the components given directly, bypassing the analysis
    void direct(const std::vector<float>& hh, const std::vector<float>& pp) {
        n = hh.size();
        channels = 1;
        h[0] = hh; p[0] = pp;
        src[0].resize(n);
        for (size_t i = 0; i < n; ++i) src[0][i] = hh[i] + pp[i];
        view();
    }
    void view() {
        mat.channels = channels;
        mat.length = (long)n;
        for (int c = 0; c < 2; ++c) {
            int cc = c < channels ? c : 0;
            mat.comp[COMP_H][c] = h[cc].data();
            mat.comp[COMP_P][c] = p[cc].data();
        }
    }
};

struct Run {
    Engine* e;
    Controls c;
    explicit Run(const Bench& b) : e(new Engine()) {
        e->setSampleRate(SR);
        e->setMaterial(&b.mat, c);
    }
    ~Run() { delete e; }
    Out tick() {
        Out o = e->process(c);
        c.reset = false;
        return o;
    }
};

static float mixL(const Out& o) { return o.comp[0][0] + o.comp[1][0]; }

static std::vector<float> sine(size_t n, float hz, float amp) {
    std::vector<float> x(n);
    for (size_t i = 0; i < n; ++i) x[i] = amp * (float)std::sin(2.0 * M_PI * hz * i / SR);
    return x;
}

// frequency from upward zero crossings, interpolated, over x[a..b)
static double zcFreq(const std::vector<float>& x, size_t a, size_t b) {
    double first = -1., last = -1.;
    int count = 0;
    for (size_t i = a + 1; i < b; ++i) {
        if (x[i - 1] < 0.f && x[i] >= 0.f) {
            double t = (i - 1) + x[i - 1] / (double)(x[i - 1] - x[i]);
            if (first < 0.) first = t;
            else count++;
            last = t;
        }
    }
    return count > 0 ? count * SR / (last - first) : 0.;
}

// Noise through a two-pole resonator at hz: a pitched noise, for P and R.
static std::vector<float> bandNoise(size_t n, float hz, float amp, unsigned seed) {
    std::vector<float> x(n);
    std::mt19937 rng(seed);
    std::uniform_real_distribution<float> u(-1.f, 1.f);
    double r = 0.995, c = 2. * r * std::cos(2. * M_PI * hz / SR), y1 = 0., y2 = 0.;
    for (size_t i = 0; i < n; ++i) {
        double y = u(rng) + c * y1 - r * r * y2;
        y2 = y1; y1 = y;
        x[i] = (float)y;
    }
    double e = 0.;
    for (float v : x) e += (double)v * v;
    float g = amp / (float)std::sqrt(e / n);
    for (float& v : x) v *= g;
    return x;
}

// The power-weighted mean frequency of x[a..b) between lo and hi Hz.
static double centroid(const std::vector<float>& x, size_t a, size_t b, double lo, double hi) {
    size_t n = b - a;
    std::vector<double> w(n);
    for (size_t i = 0; i < n; ++i) w[i] = x[a + i] * (0.5 - 0.5 * std::cos(2. * M_PI * i / n));
    double num = 0., den = 0.;
    for (double f = lo; f <= hi; f += 10.) {
        double c = 2. * std::cos(2. * M_PI * f / SR), s1 = 0., s2 = 0.;
        for (size_t i = 0; i < n; ++i) { double s0 = w[i] + c * s1 - s2; s2 = s1; s1 = s0; }
        double p = s1 * s1 + s2 * s2 - c * s1 * s2;
        num += f * p;
        den += p;
    }
    return den > 0. ? num / den : 0.;
}

static int cmdIdentity() {
    printf("identity: MIX at 1x, pitch 0, against the delayed input\n");
    Bench b;
    b.channels = 2;
    b.n = (size_t)(4.f * SR);
    b.src[0] = mixture(b.n, 330.f, 3.f, 0.25f, 4.f, 0.3f, 11);
    b.src[1] = mixture(b.n, 494.f, 2.f, 0.31f, 3.f, 0.4f, 12);
    b.analyse();
    const char* modes[2] = { "standard", "locked" };
    for (int mode : { (int)PV_STANDARD, (int)PV_LOCKED })
    for (int size : { 2048, 4096, 8192 })
    for (int linked = 0; linked <= 1; ++linked) {
        Run run(b);
        run.c.pvPhase = mode;
        run.c.pvSize = size;
        run.c.stereoLinked = linked;
        run.c.olaJitter = JITTER_OFF;
        size_t len = (size_t)(3.f * SR);
        std::vector<float> outL(len), outR(len);
        for (size_t i = 0; i < len; ++i) {
            Out o = run.tick();
            outL[i] = mixL(o);
            outR[i] = o.comp[0][1] + o.comp[1][1];
        }
        int lat = size / 2;
        double eErr = 0., eRef = 0.;
        for (size_t i = size * 2; i < len; ++i) {
            for (int c = 0; c < 2; ++c) {
                float ref = b.src[c][i - lat];
                float d = (c ? outR[i] : outL[i]) - ref;
                eErr += (double)d * d;
                eRef += (double)ref * ref;
            }
        }
        char what[160];
        snprintf(what, sizeof what, "%-8s N=%d %s: MIX - input %.1f dB", modes[mode == PV_LOCKED],
                 size, linked ? "linked" : "indep ", db(eErr / eRef));
        check(db(eErr / eRef) < -30., what);
    }
    return failures ? 1 : 0;
}

// the largest second difference over x[a..b), against a clean sine's
static double worstJerk(const std::vector<float>& x, size_t a, size_t b) {
    double w = 0.;
    for (size_t i = a + 2; i < b; ++i)
        w = std::max(w, (double)std::fabs(x[i] - 2.f * x[i - 1] + x[i - 2]));
    return w;
}

static int cmdFreeze() {
    printf("freeze: a frozen sine\n");
    Bench b;
    b.direct(sine((size_t)(2.f * SR), 440.f, 5.f), std::vector<float>((size_t)(2.f * SR), 0.f));
    double clean = 5. * std::pow(2. * M_PI * 440. / SR, 2.);
    for (int mode : { (int)PV_STANDARD, (int)PV_LOCKED, (int)PV_RANDOM }) {
        Run run(b);
        run.c.pvPhase = mode;
        size_t len = (size_t)(4.f * SR);
        std::vector<float> y(len);
        for (size_t i = 0; i < len; ++i) {
            run.c.freeze[COMP_H] = i > (size_t)(0.5f * SR);
            y[i] = run.tick().comp[0][0];
        }
        // level per 20 ms block over the frozen part
        size_t a = (size_t)(1.0f * SR), blk = (size_t)(0.02f * SR);
        double lo = 1e9, hi = 0.;
        for (size_t i = a; i + blk <= len; i += blk) {
            double e = 0.;
            for (size_t j = 0; j < blk; ++j) e += (double)y[i + j] * y[i + j];
            e = std::sqrt(e / blk);
            lo = std::min(lo, e);
            hi = std::max(hi, e);
        }
        double jerk = worstJerk(y, a, len) / clean;
        double hz = zcFreq(y, a, len);
        char what[200];
        snprintf(what, sizeof what, "%s: level %.2f..%.2f V rms (%.2f dB), worst jerk %.2fx a clean sine's, %.2f Hz",
                 mode == PV_STANDARD ? "standard" : mode == PV_LOCKED ? "locked  " : "random  ",
                 lo, hi, 20. * std::log10(hi / std::max(lo, 1e-9)), jerk, hz);
        bool ok = jerk < 1.5;
        if (mode != PV_RANDOM) ok = ok && 20. * std::log10(hi / lo) < 1.0 && std::fabs(hz - 440.) < 1.;
        check(ok, what);
    }
    return failures ? 1 : 0;
}

static int cmdSpeed() {
    printf("speed: both heads at the stretch asked for\n");
    Bench b;
    b.direct(sine((size_t)(20.f * SR), 220.f, 3.f), sine((size_t)(20.f * SR), 1000.f, 1.f));
    for (float alpha : { 2.f, 0.5f }) {
        Run run(b);
        run.c.alpha[COMP_H] = run.c.alpha[COMP_P] = alpha;
        size_t len = (size_t)(2.f * SR);
        Out o0 = run.tick();
        Out o;
        for (size_t i = 1; i < len; ++i) o = run.tick();
        double sec = len / SR, loopSec = b.n / SR;
        double vh = (o.posFrac[0] - o0.posFrac[0]) * loopSec / sec;
        double vp = (o.posFrac[1] - o0.posFrac[1]) * loopSec / sec;
        char what[120];
        snprintf(what, sizeof what, "stretch %.1fx: H at %.3fx speed, P at %.3fx", alpha, vh, vp);
        check(std::fabs(vh - 1. / alpha) < 0.01 && std::fabs(vp - 1. / alpha) < 0.01, what);
    }
    return failures ? 1 : 0;
}

static std::vector<double> envelope(const std::vector<float>& x, size_t blk) {
    std::vector<double> e;
    for (size_t i = 0; i + blk <= x.size(); i += blk) {
        double s = 0.;
        for (size_t j = 0; j < blk; ++j) s += (double)x[i + j] * x[i + j];
        e.push_back(std::sqrt(s / blk));
    }
    return e;
}
static double correlation(const std::vector<double>& a, const std::vector<double>& b) {
    size_t n = std::min(a.size(), b.size());
    double ma = 0., mb = 0.;
    for (size_t i = 0; i < n; ++i) { ma += a[i]; mb += b[i]; }
    ma /= n; mb /= n;
    double sab = 0., saa = 0., sbb = 0.;
    for (size_t i = 0; i < n; ++i) {
        sab += (a[i] - ma) * (b[i] - mb);
        saa += (a[i] - ma) * (a[i] - ma);
        sbb += (b[i] - mb) * (b[i] - mb);
    }
    return sab / std::sqrt(saa * sbb + 1e-30);
}

static int cmdReverse() {
    printf("reverse: REVERSE at 1x\n");
    Bench b;
    b.n = (size_t)(3.f * SR);
    // a tone that swells and is cut, and hits: an envelope with a direction
    b.src[0].resize(b.n);
    std::vector<float> m = mixture(b.n, 0.f, 0.f, 0.4f, 5.f, 0.f, 21);
    for (size_t i = 0; i < b.n; ++i) {
        double t = std::fmod(i / SR, 1.0);
        b.src[0][i] = (float)(3.0 * t * std::sin(2.0 * M_PI * 330.0 * i / SR)) + m[i];
    }
    b.analyse();
    Run run(b);
    run.c.dir[0] = run.c.dir[1] = -1;
    run.c.reset = true;
    run.c.olaJitter = JITTER_OFF;
    std::vector<float> y(b.n);
    for (size_t i = 0; i < b.n; ++i) y[i] = mixL(run.tick());
    // output i plays the input at (n - i) + latency, roughly
    std::vector<float> want(b.n, 0.f);
    int lat = 2048;
    for (size_t i = 0; i < b.n; ++i) {
        long k = (long)b.n - 1 - (long)i + lat;
        if (k >= 0 && k < (long)b.n) want[i] = b.src[0][k];
    }
    size_t blk = (size_t)(0.01f * SR);
    double rho = correlation(envelope(y, blk), envelope(want, blk));
    char what[160];
    snprintf(what, sizeof what, "10 ms envelope against the input reversed: correlation %.3f", rho);
    check(rho > 0.9, what);

    // direction flips on a sine in every component: 0.35 s forward, 0.2 s
    // back, so the head makes headway and never meets the buffer's start
    Bench s;
    s.direct(sine((size_t)(4.f * SR), 220.f, 3.f), sine((size_t)(4.f * SR), 220.f, 2.f));
    for (int grains = 0; grains <= 1; ++grains) {
        Run r2(s);
        r2.c.reverseGrains = grains;
        r2.c.olaJitter = JITTER_OFF;
        size_t len = (size_t)(3.f * SR);
        std::vector<float> z(len);
        for (size_t i = 0; i < len; ++i) {
            int d = std::fmod(i / SR, 0.55) < 0.35 ? 1 : -1;
            for (int k = 0; k < COMP_COUNT; ++k) r2.c.dir[k] = d;
            z[i] = mixL(r2.tick());
        }
        double clean = 5. * std::pow(2. * M_PI * 220. / SR, 2.);
        double jerk = worstJerk(z, (size_t)(0.2f * SR), len) / clean;
        snprintf(what, sizeof what, "direction flips, reversed grains %s: worst jerk %.2fx a clean sine's",
                 grains ? "on " : "off", jerk);
        check(jerk < 2.0, what);
    }
    return failures ? 1 : 0;
}

static int cmdPitch() {
    printf("pitch\n");
    size_t n = (size_t)(4.f * SR);
    Bench b;
    b.direct(sine(n, 440.f, 4.f), sine(n, 440.f, 2.f));
    for (int mode : { (int)PV_STANDARD, (int)PV_LOCKED }) {
        Run run(b);
        run.c.pvPhase = mode;
        run.c.olaJitter = JITTER_OFF;
        for (int k = 0; k < COMP_COUNT; ++k) run.c.rho[k] = 2.f;
        size_t len = (size_t)(3.f * SR);
        std::vector<float> yh(len), yp(len);
        Out o;
        for (size_t i = 0; i < len; ++i) {
            o = run.tick();
            yh[i] = o.comp[0][0];
            yp[i] = o.comp[1][0];
        }
        double fh = zcFreq(yh, (size_t)(0.5f * SR), len);
        char what[160];
        snprintf(what, sizeof what, "%s: +12 on 440 Hz, H at %.2f Hz", mode == PV_LOCKED ? "locked  " : "standard", fh);
        check(std::fabs(fh - 880.) < 1., what);
        if (mode == PV_LOCKED) {
            snprintf(what, sizeof what, "         heads at 1x: H moved %.4f of the loop in %.1f s", o.posFrac[0], len / SR);
            check(std::fabs(o.posFrac[0] - (len - 1) / (double)n) < 1e-3, what);
        }
    }
    // P and R are noise and hits: what pitch moves there is the spectrum. A
    // resonant noise at 1 kHz, its centroid against the input's
    Bench nb;
    nb.direct(std::vector<float>(n, 0.f), bandNoise(n, 1000.f, 2.f, 51));
    double base = centroid(nb.p[0], (size_t)(0.5f * SR), (size_t)(1.5f * SR), 100., 8000.);
    for (float semis : { 12.f, -12.f, 7.f }) {
        Run run(nb);
        float rho = std::pow(2.f, semis / 12.f);
        for (int k = 0; k < COMP_COUNT; ++k) run.c.rho[k] = rho;
        size_t len = (size_t)(2.f * SR);
        std::vector<float> yp(len);
        for (size_t i = 0; i < len; ++i) yp[i] = run.tick().comp[1][0];
        double cp = centroid(yp, (size_t)(0.5f * SR), (size_t)(1.5f * SR), 100., 8000.);
        char what[160];
        snprintf(what, sizeof what, "P %+.0f on a 1 kHz resonant noise: centroid %.0f Hz -> %.0f Hz, x%.3f (want x%.3f)",
                 semis, base, cp, cp / base, rho);
        check(std::fabs(cp / base / rho - 1.) < 0.05, what);
    }

    // H +7, P -12
    Run run(b);
    run.c.rho[COMP_H] = std::pow(2.f, 7.f / 12.f);
    run.c.rho[COMP_P] = 0.5f;
    run.c.olaJitter = JITTER_OFF;
    size_t len = (size_t)(3.f * SR);
    std::vector<float> yh(len), yp(len);
    Out o;
    for (size_t i = 0; i < len; ++i) {
        o = run.tick();
        yh[i] = o.comp[0][0];
        yp[i] = o.comp[1][0];
    }
    double fh = zcFreq(yh, (size_t)(0.5f * SR), len);
    double wantH = 440. * std::pow(2., 7. / 12.);
    char what[160];
    snprintf(what, sizeof what, "H +7, P -12: H at %.2f Hz (want %.2f)", fh, wantH);
    check(std::fabs(fh - wantH) < 1., what);
    snprintf(what, sizeof what, "heads unmoved by pitch: H %.4f P %.4f", o.posFrac[0], o.posFrac[1]);
    check(std::fabs(o.posFrac[0] - o.posFrac[1]) < 1e-6, what);
    return failures ? 1 : 0;
}

static int cmdLoops() {
    printf("loops\n");
    Bench b;
    size_t n = (size_t)(2.f * SR);
    b.direct(sine(n, 220.f, 3.f), sine(n, 330.f, 1.f));
    char what[160];
    {
        Run run(b);
        run.c.loopStart = 0.25f;
        run.c.loopEnd = 0.75f;
        run.c.reset = true;
        int eocs = 0;
        double lo = 1., hi = 0.;
        for (size_t i = 0; i < (size_t)(3.f * SR); ++i) {
            Out o = run.tick();
            eocs += o.eoc[0];
            lo = std::min(lo, (double)run.e->tr.pos[0] / n);
            hi = std::max(hi, (double)run.e->tr.pos[0] / n);
        }
        // a 1 s loop from its start: wraps at 1 s and 2 s, the third falls at 3 s
        snprintf(what, sizeof what, "independent, loop 0.25..0.75, 3 s: %d wraps, head in %.3f..%.3f", eocs, lo, hi);
        check(eocs == 2 && lo >= 0.25 && hi < 0.75, what);
    }
    {
        Run run(b);
        run.c.loopMode = LOOP_SYNC_H;
        run.c.alpha[COMP_H] = 2.f;
        run.c.alpha[COMP_P] = 0.7f;
        run.c.reset = true;
        double pAtWrap = -1.;
        for (size_t i = 0; i < (size_t)(4.5f * SR); ++i) {
            Out o = run.tick();
            if (o.eoc[0]) pAtWrap = run.e->tr.pos[1];
        }
        snprintf(what, sizeof what, "sync to H: P back at the start when H wraps (at %.1f)", pAtWrap);
        check(pAtWrap == 0., what);
    }
    for (int hold = 0; hold <= 1; ++hold) {
        Run run(b);
        run.c.loopMode = LOOP_ONESHOT;
        run.c.oneShotHold = hold;
        run.c.reset = true;
        int eocs = 0;
        double level = 0.;
        size_t len = (size_t)(3.f * SR);
        for (size_t i = 0; i < len; ++i) {
            Out o = run.tick();
            eocs += o.eoc[0];
            if (i > len - (size_t)(0.2f * SR)) level = std::max(level, (double)std::fabs(o.comp[0][0]));
        }
        snprintf(what, sizeof what, "one-shot %s: one end of cycle, then peak %.2f V", hold ? "hold   " : "silence", level);
        check(eocs == 1 && (hold ? level > 1. : level == 0.), what);
    }
    {
        Run run(b);
        run.c.loopMode = LOOP_ONESHOT;
        for (int k = 0; k < COMP_COUNT; ++k) run.c.dir[k] = -1;
        run.c.reset = true;
        Out o = run.tick();
        double start = run.e->tr.pos[0] / n;
        for (size_t i = 0; i < (size_t)(2.5f * SR); ++i) o = run.tick();
        snprintf(what, sizeof what, "one-shot reverse: starts at %.3f, stops at %.3f", start, run.e->tr.pos[0] / n);
        check(start > 0.999 && run.e->tr.pos[0] == 0., what);
    }
    return failures ? 1 : 0;
}

static int cmdFuzz() {
    printf("fuzz: random controls\n");
    Bench b;
    b.channels = 2;
    b.n = (size_t)(3.f * SR);
    b.src[0] = mixture(b.n, 330.f, 3.f, 0.25f, 4.f, 0.3f, 31);
    b.src[1] = mixture(b.n, 494.f, 2.f, 0.31f, 3.f, 0.4f, 32);
    HpssParams prm;
    b.analyse(prm);
    std::mt19937 rng(77);
    std::uniform_real_distribution<float> u(0.f, 1.f);
    Run run(b);
    double peak = 0.;
    bool finite = true;
    for (size_t i = 0; i < (size_t)(60.f * SR); ++i) {
        if (i % 4800 == 0) {
            Controls& c = run.c;
            for (int k = 0; k < COMP_COUNT; ++k) {
                c.alpha[k] = std::pow(2.f, -4.f + 10.f * u(rng));
                c.dir[k] = u(rng) < 0.3f ? -1 : 1;
                c.freeze[k] = u(rng) < 0.1f;
                c.rho[k] = std::pow(2.f, -2.f + 4.f * u(rng));
                c.scrubFrac[k] = u(rng);
            }
            c.loopStart = u(rng);
            c.loopEnd = u(rng);
            c.scrub = u(rng) < 0.15f;
            c.reset = u(rng) < 0.1f;
            c.loopMode = (int)(u(rng) * 3) % 3;
            c.oneShotHold = u(rng) < 0.5f;
            c.reverseGrains = u(rng) < 0.5f;
            int pv[3] = { 2048, 4096, 8192 }, ola[3] = { 256, 512, 1024 };
            c.pvSize = pv[(int)(u(rng) * 3) % 3];
            c.pvPhase = (int)(u(rng) * 3) % 3;
            c.stereoLinked = u(rng) < 0.5f;
            c.olaSize = ola[(int)(u(rng) * 3) % 3];
            c.olaJitter = (int)(u(rng) * 3) % 3;
        }
        Out o = run.tick();
        for (int k = 0; k < COMP_COUNT; ++k)
            for (int ch = 0; ch < 2; ++ch) {
                float v = o.comp[k][ch];
                if (!std::isfinite(v)) finite = false;
                peak = std::max(peak, (double)std::fabs(v));
            }
    }
    char what[120];
    snprintf(what, sizeof what, "60 s: finite, peak %.2f V", peak);
    check(finite && peak < 30., what);
    return failures ? 1 : 0;
}

static int cmdCpu() {
    printf("cpu: stereo, ns per sample\n");
    Bench b;
    b.channels = 2;
    b.n = (size_t)(10.f * SR);
    b.src[0] = mixture(b.n, 330.f, 3.f, 0.25f, 4.f, 0.3f, 41);
    b.src[1] = mixture(b.n, 494.f, 2.f, 0.31f, 3.f, 0.4f, 42);
    HpssParams prm;
    b.analyse(prm);
    for (int size : { 2048, 4096, 8192 })
    for (int linked = 1; linked >= 0; --linked) {
        Run run(b);
        run.c.pvSize = size;
        run.c.stereoLinked = linked;
        run.c.rho[0] = 1.3f;
        run.c.alpha[0] = 3.f;
        size_t len = (size_t)(10.f * SR);
        float sink = 0.f;
        auto t0 = std::chrono::steady_clock::now();
        for (size_t i = 0; i < len; ++i) sink += mixL(run.tick());
        double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        double ns = s * 1e9 / len;
        printf("  PV %d %s: %.0f ns/sample, %.2f%% of a core at 48 kHz%s\n", size,
               linked ? "linked" : "indep ", ns, ns * SR / 1e9 * 100., sink == 12345.f ? "!" : "");
    }
    return 0;
}

int main(int argc, char** argv) {
    std::string cmd = argc > 1 ? argv[1] : "";
    if (cmd == "recon") return cmdRecon();
    if (cmd == "split") return cmdSplit();
    if (cmd == "time") return cmdTime();
    if (cmd == "identity") return cmdIdentity();
    if (cmd == "freeze") return cmdFreeze();
    if (cmd == "speed") return cmdSpeed();
    if (cmd == "reverse") return cmdReverse();
    if (cmd == "pitch") return cmdPitch();
    if (cmd == "loops") return cmdLoops();
    if (cmd == "onsets") return cmdOnsets();
    if (cmd == "fuzz") return cmdFuzz();
    if (cmd == "cpu") return cmdCpu();
    fprintf(stderr, "usage: medulla_probe recon|split|time|identity|freeze|speed|reverse|pitch|loops|onsets|fuzz|cpu\n");
    return 2;
}
