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
//                            pitch leaves the head alone
//   ./medulla_probe loops    PLAY: loop, ping-pong, one-shot, one-shot on the
//                            gate; at 1x the input again after a jump
//   ./medulla_probe sync     FREE: hit, eoc and pos in step with the sound,
//                            not ahead of it by the PV's latency
//   ./medulla_probe onsets   a synthetic drum loop: every attack found within
//                            2 ms, no false ones, the tempo within 1%, hits
//                            that end before the next attack
//   ./medulla_probe beat     BEAT on a drum loop: 1x is the input with no
//                            latency, every attack on the scaled grid, hits
//                            copied intact (with PITCH too), a natural tail
//                            silent after its length, seams without clicks,
//                            reverse plays the segments backwards, freeze
//   ./medulla_probe slices   HOLD merges a flam, the grid cuts where it should,
//                            QUANT puts a loose loop's hits on the grid (and
//                            halfway at 50%), slots from TRIG: one-shot,
//                            gate, thru, and a retrigger without a click
//   ./medulla_probe change   a slot picked while another plays: at the slice's
//                            end, the region's, the next beat; once, on time
//   ./medulla_probe clock    a 120 bpm clock on a 4-beat loop at 100 bpm:
//                            the loop lasts 2 s and stays locked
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
#include <functional>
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

static DrumLoop drumLoop(double bpm = 100., int bars = 2, unsigned seed = 9, double jitterMs = 0.) {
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
        if (jitterMs > 0. && t0 > 0) t0 += (long)std::lround(jitterMs * 0.001 * SR * u(rng));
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
    Hits hits;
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
        mat.onset = hits.onset.empty() ? nullptr : hits.onset.data();
        mat.hitLen = hits.length.empty() ? nullptr : hits.length.data();
        mat.target = hits.target.empty() ? nullptr : hits.target.data();
        mat.nHits = (long)hits.size();
    }
    // the hits, from the mid and P, as the worker finds them
    void findAttacks(const OnsetParams& prm = OnsetParams()) {
        std::vector<float> mid(n), pm(n);
        for (size_t i = 0; i < n; ++i) {
            mid[i] = channels > 1 ? 0.5f * (src[0][i] + src[1][i]) : src[0][i];
            pm[i] = channels > 1 ? 0.5f * (p[0][i] + p[1][i]) : p[0][i];
        }
        hits = findHits(mid, pm, SR, prm);
        view();
    }
};

struct Run {
    Engine* e;
    Controls c;
    explicit Run(const Bench& b) : e(new Engine()) {
        c.delayPos = false;   // POS as the head: the checks measure where it is (sync measures the delay)
        e->setSampleRate(SR);
        e->setMaterial(&b.mat, c);
    }
    ~Run() { delete e; }
    Out tick() {
        Out o = e->process(c);
        c.trig = false;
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
    for (int linked = 0; linked <= 1; ++linked)
    for (int jitter : { (int)JITTER_OFF, (int)JITTER_LOW, (int)JITTER_HIGH }) {
        Run run(b);
        run.c.pvPhase = mode;
        run.c.pvSize = size;
        run.c.stereoLinked = linked;
        run.c.olaJitter = jitter;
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
        snprintf(what, sizeof what, "%-8s N=%d %s jitter %d: MIX - input %.1f dB", modes[mode == PV_LOCKED],
                 size, linked ? "linked" : "indep ", jitter, db(eErr / eRef));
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

// A trigger sends the head back to the start at 1x: what follows must be the
// input again, not its bins with the phases of where the head came from.
static void checkJump() {
    size_t n = (size_t)(4.f * SR);
    Bench b;
    std::vector<float> x = mixture(n, 330.f, 2.f, 0.21f, 4.f, 0.3f, 21);
    b.direct(x, std::vector<float>(n, 0.f));
    Run run(b);
    run.c.pvPhase = PV_STANDARD;
    run.c.olaJitter = JITTER_OFF;
    const size_t at = (size_t)(1.37f * SR);
    double e = 0., d = 0.;
    for (size_t i = 0; i < at + (size_t)(2.f * SR); ++i) {
        run.c.trig = i == at;
        double y = run.tick().comp[0][0];
        if (i < at + (size_t)(0.5f * SR)) continue;
        long s = (long)(i - at) - run.e->pv.latency();
        // the trigger moves the head one sample after it is read
        double v = b.h[0][s - 1];
        e += v * v;
        d += (y - v) * (y - v);
    }
    char what[160];
    snprintf(what, sizeof what, "standard, 1x after a jump of the head: H - input %.1f dB", db(d / e));
    check(d / e < 1e-3, what);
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
            run.c.freeze = i > (size_t)(0.5f * SR);
            y[i] = run.tick().comp[0][0];
        }
        // level per 20 ms block over the frozen part
        size_t a = (size_t)(1.0f * SR), blk = (size_t)(0.02f * SR);
        double lo = 1e9, hi = 0., all = 0.;
        for (size_t i = a; i < len; ++i) all += (double)y[i] * y[i];
        double off = db(all / (len - a) / 12.5);   // against the sine's own power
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
        snprintf(what, sizeof what, "%s: level %.2f..%.2f V rms (%.2f dB), mean %+.2f dB of the input, worst jerk %.2fx a clean sine's, %.2f Hz",
                 mode == PV_STANDARD ? "standard" : mode == PV_LOCKED ? "locked  " : "random  ",
                 lo, hi, 20. * std::log10(hi / std::max(lo, 1e-9)), off, jerk, hz);
        // random phases make the level wander, and the jerk with it
        bool ok = jerk < 1.5 * (mode == PV_RANDOM ? hi / std::sqrt(12.5) : 1.) && std::fabs(off) < 1.5;
        if (mode != PV_RANDOM) ok = ok && 20. * std::log10(hi / lo) < 1.0 && std::fabs(hz - 440.) < 1.;
        check(ok, what);
    }
    return failures ? 1 : 0;
}

static int cmdSpeed() {
    printf("speed: the head at the stretch asked for\n");
    Bench b;
    b.direct(sine((size_t)(20.f * SR), 220.f, 3.f), sine((size_t)(20.f * SR), 1000.f, 1.f));
    for (float alpha : { 2.f, 0.5f }) {
        Run run(b);
        run.c.alpha = alpha;
        size_t len = (size_t)(2.f * SR);
        Out o0 = run.tick();
        Out o;
        for (size_t i = 1; i < len; ++i) o = run.tick();
        double sec = len / SR, loopSec = b.n / SR;
        double v = (o.posFrac - o0.posFrac) * loopSec / sec;
        char what[120];
        snprintf(what, sizeof what, "stretch %.1fx: the head at %.3fx speed", alpha, v);
        check(std::fabs(v - 1. / alpha) < 0.01, what);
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
    run.c.dir = -1;
    run.c.trig = true;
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
            r2.c.dir = d;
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
        run.c.rho = 2.f;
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
            snprintf(what, sizeof what, "         the head at 1x: moved %.4f of the loop in %.1f s", o.posFrac, len / SR);
            check(std::fabs(o.posFrac - (len - 1) / (double)n) < 1e-3, what);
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
        run.c.rho = rho;
        size_t len = (size_t)(2.f * SR);
        std::vector<float> yp(len);
        for (size_t i = 0; i < len; ++i) yp[i] = run.tick().comp[1][0];
        double cp = centroid(yp, (size_t)(0.5f * SR), (size_t)(1.5f * SR), 100., 8000.);
        char what[160];
        snprintf(what, sizeof what, "P %+.0f on a 1 kHz resonant noise: centroid %.0f Hz -> %.0f Hz, x%.3f (want x%.3f)",
                 semis, base, cp, cp / base, rho);
        check(std::fabs(cp / base / rho - 1.) < 0.05, what);
    }

    // +7
    Run run(b);
    run.c.rho = std::pow(2.f, 7.f / 12.f);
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
    snprintf(what, sizeof what, "+7: H at %.2f Hz (want %.2f)", fh, wantH);
    check(std::fabs(fh - wantH) < 1., what);
    double moved = std::fmod((double)(len - 1), (double)b.n) / b.n;
    snprintf(what, sizeof what, "the head unmoved by pitch: at %.4f of the loop (want %.4f)", o.posFrac, moved);
    check(std::fabs(o.posFrac - moved) < 1e-3, what);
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
        run.c.startFrac = 0.25f;
        run.c.lenFrac = 0.5f;
        run.c.trig = true;
        int eocs = 0;
        double lo = 1., hi = 0.;
        for (size_t i = 0; i < (size_t)(3.f * SR); ++i) {
            Out o = run.tick();
            eocs += o.eoc;
            lo = std::min(lo, (double)run.e->tr.pos / n);
            hi = std::max(hi, (double)run.e->tr.pos / n);
        }
        // a 1 s loop from its start: wraps at 1 s and 2 s, the third falls at 3 s
        snprintf(what, sizeof what, "loop 0.25..0.75, 3 s: %d wraps, head in %.3f..%.3f", eocs, lo, hi);
        check(eocs == 2 && lo >= 0.25 && hi < 0.75, what);
    }
    {
        Run run(b);
        run.c.play = PLAY_PINGPONG;
        run.c.startFrac = 0.25f;
        run.c.lenFrac = 0.5f;
        run.c.trig = true;
        int eocs = 0;
        double lo = 1., hi = 0., at125 = 0.;
        int dir125 = 0;
        for (size_t i = 0; i < (size_t)(3.f * SR); ++i) {
            Out o = run.tick();
            eocs += o.eoc;
            lo = std::min(lo, (double)run.e->tr.pos / n);
            hi = std::max(hi, (double)run.e->tr.pos / n);
            if (i == (size_t)(1.25f * SR)) {
                at125 = run.e->tr.pos / n;
                dir125 = run.e->tr.dir;
            }
        }
        // turns at 1 s and 2 s; a quarter second after the first turn it is
        // a quarter of the way back
        snprintf(what, sizeof what, "ping-pong, 3 s: %d turns, head in %.3f..%.3f, at 1.25 s %.4f going %+d",
                 eocs, lo, hi, at125, dir125);
        check(eocs == 2 && lo >= 0.25 && hi < 0.75 && std::fabs(at125 - 0.625) < 1e-3 && dir125 < 0, what);
    }
    for (int hold = 0; hold <= 1; ++hold) {
        Run run(b);
        run.c.play = PLAY_ONESHOT;
        run.c.oneShotHold = hold;
        int eocs = 0;
        double level = 0., waiting = 0.;
        size_t len = (size_t)(3.5f * SR), at = (size_t)(0.5f * SR);
        for (size_t i = 0; i < len; ++i) {
            run.c.trig = i == at;
            Out o = run.tick();
            eocs += o.eoc;
            if (i < at) waiting = std::max(waiting, (double)std::fabs(o.comp[0][0]));
            if (i > len - (size_t)(0.2f * SR)) level = std::max(level, (double)std::fabs(o.comp[0][0]));
        }
        snprintf(what, sizeof what, "one-shot %s: silent until the trigger (%.2g V), one end of cycle, then peak %.2f V",
                 hold ? "hold   " : "silence", waiting, level);
        check(waiting == 0. && eocs == 1 && (hold ? level > 1. : level == 0.), what);
    }
    {
        // a one-shot set to the gate plays while it is held
        Run run(b);
        run.c.play = PLAY_ONESHOT;
        run.c.gateMode = true;
        size_t at = 4800, held = (size_t)(0.3f * SR), len = (size_t)(1.f * SR);
        double during = 0., after = 0.;
        for (size_t i = 0; i < len; ++i) {
            run.c.trig = i == at;
            run.c.gate = i >= at && i < at + held;
            Out o = run.tick();
            double v = std::fabs(o.comp[0][0]);
            if (i > at + held / 2 && i < at + held) during = std::max(during, v);
            if (i > at + held + (size_t)(0.01f * SR)) after = std::max(after, v);
        }
        snprintf(what, sizeof what, "one-shot on the gate: %.2f V while held, %.2g V 10 ms after", during, after);
        check(during > 1. && after == 0., what);
    }
    {
        Run run(b);
        run.c.play = PLAY_ONESHOT;
        run.c.dir = -1;
        run.c.trig = true;
        Out o = run.tick();
        double start = run.e->tr.pos / n;
        for (size_t i = 0; i < (size_t)(2.5f * SR); ++i) o = run.tick();
        snprintf(what, sizeof what, "one-shot reverse: starts at %.3f, stops at %.3f", start, run.e->tr.pos / n);
        check(start > 0.999 && run.e->tr.pos == 0., what);
    }
    checkJump();
    return failures ? 1 : 0;
}

// ---------------------------------------------------------------- beat

static Bench drumBench(double bpm = 100., double jitterMs = 0., const OnsetParams& prm = OnsetParams()) {
    Bench b;
    DrumLoop d = drumLoop(bpm, 2, 9, jitterMs);
    b.channels = 1;
    b.n = d.x.size();
    b.src[0] = d.x;
    b.analyse();
    b.findAttacks(prm);
    return b;
}

// Run BEAT for `len` samples from a reset; MIX, H and P left, and the
// samples at which a hit was played.
struct BeatRun {
    std::vector<float> mix, h, p;
    std::vector<long> hitAt;
    std::vector<long> eocAt;
};
static BeatRun runBeat(const Bench& b, Controls c, size_t len) {
    Run run(b);
    run.c = c;
    run.c.mode = MODE_BEAT;
    run.c.trig = true;
    BeatRun r;
    r.mix.resize(len);
    r.h.resize(len);
    r.p.resize(len);
    for (size_t i = 0; i < len; ++i) {
        Out o = run.tick();
        r.h[i] = o.comp[COMP_H][0];
        r.p[i] = o.comp[COMP_P][0];
        r.mix[i] = r.h[i] + r.p[i];
        if (o.hit) r.hitAt.push_back((long)i);
        if (o.eoc) r.eocAt.push_back((long)i);
    }
    return r;
}

static int cmdBeat() {
    printf("beat: a drum loop at 100 bpm\n");
    Bench b = drumBench();
    char what[200];
    printf("  %zu hits, tempo %.2f bpm, %d beats\n", b.hits.size(), b.hits.bpm, b.hits.beats);

    // 1x: the input itself, no latency
    for (int tails : { (int)TAILS_BOTH, (int)TAILS_H, (int)TAILS_P })
    for (int jitter : { (int)JITTER_OFF, (int)JITTER_LOW }) {
        Controls c;
        c.tails = tails;
        c.olaJitter = jitter;
        BeatRun r = runBeat(b, c, b.n - 2400);
        double e = 0., ref = 0.;
        for (size_t i = 0; i < r.mix.size(); ++i) {
            double dd = r.mix[i] - b.src[0][i];
            e += dd * dd;
            ref += (double)b.src[0][i] * b.src[0][i];
        }
        const char* tn[3] = { "P", "H+P", "H" };
        snprintf(what, sizeof what, "1x, tails %-3s jitter %d: MIX - input (no delay) %.1f dB", tn[tails], jitter, db(e / ref));
        check(db(e / ref) < -40., what);
    }

    // the grid, and the hits intact
    for (double alpha : { 0.75, 1.5, 2.0 }) {
        Controls c;
        c.alpha = (float)alpha;
        c.olaJitter = JITTER_OFF;
        size_t len = (size_t)(b.n * alpha);
        BeatRun r = runBeat(b, c, len);
        // the hit played at sample i begins the next sample: compare i + 1
        double worst = 0.;
        size_t matched = 0;
        for (size_t j = 0; j < b.hits.size(); ++j) {
            double want = b.hits.onset[j] * alpha;
            if (want >= len - 2) break;
            double best = 1e9;
            for (long t : r.hitAt) best = std::min(best, std::fabs((t + 1) - want));
            // the hit at the loop start is played on the reset, at 0
            if (b.hits.onset[j] == 0) best = 0.;
            worst = std::max(worst, best);
            matched++;
        }
        snprintf(what, sizeof what, "x%.2f: %zu attacks on the scaled grid, worst %.2f samples", alpha, matched, worst);
        check(matched == b.hits.size() && worst <= 1.0, what);

        if (alpha == 2.0) {
            // inside every hit the output is the input, sample for sample
            double e = 0., ref = 0.;
            for (size_t j = 0; j < b.hits.size(); ++j) {
                long t0 = b.hits.onset[j] * 2;
                long l = b.hits.length[j];
                for (long u = 0; u < l && t0 + u < (long)len; ++u) {
                    double dd = r.mix[t0 + u] - b.src[0][b.hits.onset[j] + u];
                    e += dd * dd;
                    ref += (double)b.src[0][b.hits.onset[j] + u] * b.src[0][b.hits.onset[j] + u];
                }
            }
            snprintf(what, sizeof what, "x2.00: inside the hits, output - input %.1f dB", db(e / ref));
            check(db(e / ref) < -60., what);

            // the same with PITCH +7: the hits are not transposed
            Controls cp = c;
            cp.rho = std::pow(2.f, 7.f / 12.f);
            BeatRun rp = runBeat(b, cp, len);
            double e2 = 0.;
            for (size_t j = 0; j < b.hits.size(); ++j) {
                long t0 = b.hits.onset[j] * 2;
                for (long u = 0; u < b.hits.length[j] && t0 + u < (long)len; ++u) {
                    double dd = rp.mix[t0 + u] - b.src[0][b.hits.onset[j] + u];
                    e2 += dd * dd;
                }
            }
            snprintf(what, sizeof what, "x2.00, PITCH +7: inside the hits, output - input %.1f dB", db(e2 / ref));
            check(db(e2 / ref) < -60., what);
        }
    }

    // natural P: after its own length, silence until the next hit's lead-in
    {
        Controls c;
        c.alpha = 2.f;
        c.tails = TAILS_H;
        size_t len = b.n * 2;
        BeatRun r = runBeat(b, c, len);
        double worst = 0.;
        long lead = (long)std::lround(kBeatLeadMs * 0.001 * SR);
        for (size_t j = 0; j + 1 < b.hits.size(); ++j) {
            long L = b.hits.onset[j + 1] - b.hits.onset[j];
            long t0 = b.hits.onset[j] * 2;
            for (long u = L; u < 2 * L - lead - 1; ++u) worst = std::max(worst, (double)std::fabs(r.p[t0 + u]));
        }
        snprintf(what, sizeof what, "x2, tails H: P after its natural length peaks at %.2g V", worst);
        check(worst < 1e-6, what);
    }

    // seams: no jump in the second difference beyond the loop's own
    {
        double own = 0.;
        for (size_t i = 2; i < b.n; ++i)
            own = std::max(own, (double)std::fabs(b.src[0][i] - 2.f * b.src[0][i - 1] + b.src[0][i - 2]));
        for (double alpha : { 0.75, 1.5 }) {
            Controls c;
            c.alpha = (float)alpha;
            BeatRun r = runBeat(b, c, (size_t)(b.n * alpha));
            double worst = 0.;
            for (size_t i = 2; i < r.mix.size(); ++i)
                worst = std::max(worst, (double)std::fabs(r.mix[i] - 2.f * r.mix[i - 1] + r.mix[i - 2]));
            snprintf(what, sizeof what, "x%.2f: worst second difference %.2fx the loop's own", alpha, worst / own);
            check(worst <= 2. * own, what);
        }
    }

    // reverse: the segments in descending order, each played forwards
    {
        Run run(b);
        run.c.mode = MODE_BEAT;
        run.c.dir = -1;
        run.c.trig = true;
        long prevK = -1, ups = 0, downs = 0;
        for (size_t i = 0; i < b.n; ++i) {
            run.tick();
            long k = run.e->beat.k;
            if (prevK >= 0 && k != prevK) {
                if (k < prevK) downs++;
                else ups++;
            }
            prevK = k;
        }
        snprintf(what, sizeof what, "reverse: %ld steps down the segments, %ld up (the wrap)", downs, ups);
        check(downs >= (long)b.hits.size() - 2 && ups <= 1, what);
    }

    // freeze inside a tail: steady, no clicks
    {
        Run run(b);
        run.c.mode = MODE_BEAT;
        run.c.trig = true;
        size_t len = (size_t)(3.f * SR);
        std::vector<float> y(len);
        size_t at = (size_t)(b.hits.onset[1] + b.hits.length[1] + 0.02 * SR);
        for (size_t i = 0; i < len; ++i) {
            run.c.freeze = i >= at;
            Out o = run.tick();
            y[i] = o.comp[0][0] + o.comp[1][0];
        }
        double own = 0., worst = 0.;
        for (size_t i = 2; i < b.n; ++i)
            own = std::max(own, (double)std::fabs(b.src[0][i] - 2.f * b.src[0][i - 1] + b.src[0][i - 2]));
        for (size_t i = at + 2; i < len; ++i)
            worst = std::max(worst, (double)std::fabs(y[i] - 2.f * y[i - 1] + y[i - 2]));
        double e = 0.;
        for (size_t i = len - (size_t)SR; i < len; ++i) e += (double)y[i] * y[i];
        snprintf(what, sizeof what, "freeze in a tail: sounding (%.2f V rms), worst second difference %.2fx the loop's",
                 std::sqrt(e / SR), worst / own);
        check(e > 0. && worst <= own, what);
    }
    return failures ? 1 : 0;
}

static int cmdSlices() {
    printf("slices\n");
    char what[200];

    // HOLD: pairs of clicks 15 ms apart, every half second
    {
        size_t n = (size_t)(4.f * SR);
        std::vector<float> x(n, 0.f);
        std::mt19937 rng(5);
        std::uniform_real_distribution<float> u(-1.f, 1.f);
        size_t pairs = 0;
        for (size_t t0 = 4800; t0 + 2000 < n; t0 += 24000, ++pairs)
            for (size_t off : { (size_t)0, (size_t)(0.015 * SR) })
                for (int j = 0; j < 400; ++j) x[t0 + off + j] += 4.f * std::exp(-j / 60.f) * u(rng);
        std::vector<float> h[1], p[1];
        const float* in[1] = { x.data() };
        hpss(in, 1, n, SR, HpssParams(), h, p);
        OnsetParams a, b;
        a.holdMs = 10.f;
        b.holdMs = 30.f;
        size_t na = findHits(x, p[0], SR, a).size(), nb = findHits(x, p[0], SR, b).size();
        snprintf(what, sizeof what, "flams 15 ms apart: HOLD 10 ms finds %zu, HOLD 30 ms finds %zu (%zu pairs)", na, nb, pairs);
        check(na == 2 * pairs && nb == pairs, what);
    }

    // the grid: 8 beats in sixteenths, 32 slices exactly
    {
        OnsetParams g;
        g.slice = SLICE_GRID;
        g.gridDiv = 4;
        Bench b = drumBench(100., 0., g);
        double step = b.n / 32.;
        double worst = 0.;
        for (size_t i = 0; i < b.hits.size(); ++i)
            worst = std::max(worst, std::fabs(b.hits.onset[i] - i * step));
        snprintf(what, sizeof what, "grid 1/16: %zu slices, worst %.1f samples off the grid", b.hits.size(), worst);
        check(b.hits.size() == 32 && worst <= 0.5, what);
    }

    // QUANT: a loose loop (+-8 ms) onto the grid, and halfway
    for (float q : { 1.f, 0.5f }) {
        OnsetParams prm;
        prm.quant = q;
        Bench b = drumBench(100., 8., prm);
        double step = b.n / 32.;
        double alpha = 1.5;
        Controls c;
        c.alpha = (float)alpha;
        BeatRun r = runBeat(b, c, (size_t)(b.n * alpha));
        double worst = 0.;
        int counted = 0;
        for (size_t j = 0; j < b.hits.size(); ++j) {
            double o = b.hits.onset[j];
            double want = (o + q * (std::round(o / step) * step - o)) * alpha;
            if (want < 1. || want >= r.mix.size() - 2) continue;
            double best = 1e9;
            for (long t : r.hitAt) best = std::min(best, std::fabs((t + 1) - want));
            worst = std::max(worst, best);
            counted++;
        }
        // and how far the hits sat from the grid before
        double loose = 0.;
        for (long o : b.hits.onset) loose = std::max(loose, std::fabs(o - std::round(o / step) * step));
        snprintf(what, sizeof what, "QUANT %.0f%%: %d hits within %.2f samples of their place (they were up to %.1f ms off)",
                 q * 100., counted, worst, (loose - 48.) * 1000. / SR);
        check(counted >= 20 && worst <= 1.0, what);
    }

    // slots: the region is the slot; over the whole buffer the drum loop's
    // slot 6 (index 5) is hit 5, since the buffer starts on a hit
    Bench b = drumBench();
    long chokeLen = (long)std::lround(kBeatChokeMs * 0.001 * SR);
    long o5 = b.hits.onset[5], L5 = b.hits.onset[6] - o5, h5 = b.hits.length[5];
    for (int play : { (int)PLAY_ONESHOT, -1, (int)PLAY_LOOP }) {
        Run run(b);
        run.c.mode = MODE_BEAT;
        run.c.play = play < 0 ? PLAY_ONESHOT : play;
        run.c.gateMode = play < 0;
        run.c.snapSlots = true;
        run.c.startSlot = 5;
        size_t len = (size_t)(1.5 * SR);
        std::vector<float> y(len);
        std::vector<long> hits;
        size_t at = 4800, gateLen = (size_t)(0.02 * SR);
        for (size_t i = 0; i < len; ++i) {
            run.c.trig = i == at;
            run.c.gate = i >= at && i < at + gateLen;
            Out o = run.tick();
            y[i] = o.comp[0][0] + o.comp[1][0];
            if (o.hit) hits.push_back((long)i);
        }
        // a loop is playing when the trigger comes: it crossfades first
        size_t from = at + (play == PLAY_LOOP ? chokeLen : 0);
        double before = 0.;
        for (size_t i = 0; i < at; ++i) before = std::max(before, (double)std::fabs(y[i]));
        double e = 0., ref = 0.;
        size_t hitEnd = std::min((size_t)h5, play < 0 ? gateLen : (size_t)h5);
        for (size_t u = 0; u + 1 < hitEnd; ++u) {
            double d = y[from + u] - b.src[0][o5 + u];
            e += d * d;
            ref += (double)b.src[0][o5 + u] * b.src[0][o5 + u];
        }
        if (play == PLAY_LOOP) {
            bool again = false;
            for (long t : hits) if (std::labs(t - (long)(from + L5)) <= 1) again = true;
            snprintf(what, sizeof what, "loop on slot 6: the trigger starts it %.0f ms later, the hit is the input (%.1f dB), it comes round after one slot",
                     (double)kBeatChokeMs, db(e / ref));
            check(db(e / ref) < -60. && again, what);
        }
        else {
            double after = 0.;
            size_t quiet = at + (play < 0 ? gateLen + (size_t)(0.006 * SR) : (size_t)L5);
            for (size_t i = quiet; i < len; ++i) after = std::max(after, (double)std::fabs(y[i]));
            snprintf(what, sizeof what, "%s on slot 6: silent before (%.2g V), the hit is the input (%.1f dB), silent after (%.2g V)",
                     play < 0 ? "one-shot on the gate" : "one-shot", before, db(e / ref), after);
            check(before == 0. && db(e / ref) < -60. && after < 1e-4, what);
        }
    }
    // START + LEN: snapped, slot 6 and 3 slots is hits 5..8; the last slot
    // and 4 is cut short at the buffer's end; free, in BEAT, a START just
    // short of hit 5 lands on it
    {
        Run run(b);
        long n = (long)b.n, m = (long)b.hits.size();
        run.c.snapSlots = true;
        run.c.startSlot = 5;
        run.c.lenSlots = 3;
        run.tick();
        bool three = run.e->regS == b.hits.onset[5] && run.e->regE == b.hits.onset[8];
        run.c.startSlot = m - 1;
        run.c.lenSlots = 4;
        run.tick();
        bool cut = run.e->regS == b.hits.onset[m - 1] && run.e->regE == n && run.e->slotLen == 1;
        Run beat(b);
        beat.c.mode = MODE_BEAT;
        beat.c.startFrac = (float)((b.hits.onset[5] - 100) / (double)n);
        beat.c.lenFrac = 0.25f;
        beat.tick();
        bool snapped = beat.e->regS == b.hits.onset[5];
        snprintf(what, sizeof what, "START + LEN: slots 6..8 are hits 5..8 (%s), the last slot and 4 ends at the buffer's end (%s), BEAT lands a free START on the nearest hit (%s)",
                 three ? "yes" : "no", cut ? "yes" : "no", snapped ? "yes" : "no");
        check(three && cut && snapped, what);
    }
    // FREE: the slot is the region (widened to one PV window if shorter)
    {
        Run run(b);
        run.c.snapSlots = true;
        run.c.startSlot = 5;
        run.c.trig = true;
        double lo = 1e18, hi = 0.;
        for (size_t i = 0; i < (size_t)(2. * SR); ++i) {
            run.tick();
            lo = std::min(lo, run.e->tr.pos);
            hi = std::max(hi, run.e->tr.pos);
        }
        long wide = std::max(L5, (long)PhaseVocoder::kMaxN);
        snprintf(what, sizeof what, "FREE on slot 6: the head stays in %.0f..%.0f (slot %ld..%ld, widened to %ld)",
                 lo, hi, o5, o5 + L5, wide);
        check(lo >= o5 - 1 && hi < o5 + wide, what);
    }
    // BEAT ping-pong: the segments in order, then back, each played forward
    {
        Controls c;
        c.play = PLAY_PINGPONG;
        size_t T = b.n;
        BeatRun r = runBeat(b, c, (size_t)(2.2 * T));
        long m = (long)b.hits.size();
        long lastLen = (long)T - b.hits.onset[m - 1];
        // turns at the end of the last segment, and again at the start of the first
        bool turns = r.eocAt.size() >= 2 && std::labs(r.eocAt[0] + 1 - (long)T) <= 1 &&
                     std::labs(r.eocAt[1] + 1 - (long)(2 * T - lastLen)) <= 1;
        // after the first turn, the hits come in reverse order: segment m-2
        // at T, then m-3 its length later
        long t1 = (long)T, t2 = t1 + (b.hits.onset[m - 1] - b.hits.onset[m - 2]);
        bool back1 = false, back2 = false;
        for (long t : r.hitAt) {
            if (std::labs(t + 1 - t1) <= 1) back1 = true;
            if (std::labs(t + 1 - t2) <= 1) back2 = true;
        }
        snprintf(what, sizeof what, "BEAT ping-pong: turns at the ends (%zu), hits back in reverse order", r.eocAt.size());
        check(turns && back1 && back2, what);
    }
    // a retrigger every 90 ms, cycling slots: no jump beyond the loop's own,
    // with Choke. With Overlap two sounds play at once, and their sum is
    // rougher than one: there the hand-overs (the 200 samples after each
    // trigger) must be no rougher than the rest.
    for (bool overlap : { false, true }) {
        Run run(b);
        run.c.mode = MODE_BEAT;
        run.c.play = PLAY_ONESHOT;
        run.c.retrigOverlap = overlap;
        size_t len = (size_t)(3. * SR);
        double own = 0., worst = 0., atTrig = 0., rest = 0.;
        size_t tick = (size_t)(0.09 * SR);
        for (size_t i = 2; i < b.n; ++i)
            own = std::max(own, (double)std::fabs(b.src[0][i] - 2.f * b.src[0][i - 1] + b.src[0][i - 2]));
        float y1 = 0.f, y2 = 0.f;
        for (size_t i = 0; i < len; ++i) {
            run.c.trig = (i % (size_t)(0.09 * SR)) == 100;
            run.c.snapSlots = true;
            run.c.startSlot = (long)((i / (size_t)(0.09 * SR)) * 7 % 20);
            Out o = run.tick();
            float y = o.comp[0][0] + o.comp[1][0];
            if (i >= 2) {
                double d2 = std::fabs(y - 2.f * y1 + y2);
                worst = std::max(worst, d2);
                if (i % tick >= 100 && i % tick < 300) atTrig = std::max(atTrig, d2);
                else rest = std::max(rest, d2);
            }
            y2 = y1;
            y1 = y;
        }
        if (!overlap) {
            snprintf(what, sizeof what, "retriggers every 90 ms, Choke: worst second difference %.2fx the loop's own", worst / own);
            check(worst <= own, what);
        }
        else {
            snprintf(what, sizeof what, "retriggers every 90 ms, Overlap: second difference %.2fx the loop's own at the triggers, %.2fx elsewhere",
                     atTrig / own, rest / own);
            check(atTrig <= std::max(own, rest), what);
        }
    }
    // Retrigger. A trigger 1000 samples into hit 9, at 1x: with Overlap
    // the output after the crossfade is the region from its start plus hit
    // 9 going on as recorded; with Choke the region alone.
    for (bool overlap : { true, false }) {
        Run run(b);
        run.c.mode = MODE_BEAT;
        run.c.retrigOverlap = overlap;
        long at = b.hits.onset[9] + 1000, cl = run.e->beat.chokeLen;
        long seg9End = b.hits.onset[10];
        size_t len = (size_t)(at + 4000);
        std::vector<float> y(len);
        for (size_t i = 0; i < len; ++i) {
            run.c.trig = (long)i == at;
            Out o = run.tick();
            y[i] = o.comp[0][0] + o.comp[1][0];
        }
        double e = 0., ref = 0.;
        // over the restarted hit, which is copied (its tail is the engines')
        for (long q = cl; q < cl + b.hits.length[0] && b.hits.onset[9] + 1000 + q < seg9End - 200; ++q) {
            double want = b.src[0][q - cl] + (overlap ? b.src[0][b.hits.onset[9] + 1000 + q] : 0.f);
            double d = y[at + q] - want;
            e += d * d;
            ref += want * want;
        }
        snprintf(what, sizeof what, "retrigger %s: after the crossfade, the start%s (%.1f dB)",
                 overlap ? "Overlap" : "Choke  ", overlap ? " plus the hit going on as recorded" : " alone", db(e / ref));
        check(db(e / ref) < -60., what);
    }
    // Overlap end at 1/2x: the voice stops where its slot would (half its
    // rest) or plays its natural rest
    for (bool tail : { false, true }) {
        Run run(b);
        run.c.mode = MODE_BEAT;
        run.c.alpha = 0.5f;
        run.c.retrigOverlap = true;
        run.c.overlapTail = tail;
        size_t at = 30000;
        double x0 = 0., rest = 0., end = 0.;
        for (size_t i = 0; i <= at + 2; ++i) {
            run.c.trig = i == at;
            BeatPlayer& p = run.e->beat;
            if (i == at) {
                x0 = p.source(p.k, p.u, 0.5);
                rest = p.outLen(p.k, 0.5) - p.u;   // what the slot has left at this stretch
            }
            run.tick();
        }
        for (const CopyVoice& v : run.e->beat.voices) if (v.on) end = v.end;
        long segEnd = *std::upper_bound(b.hits.onset.begin(), b.hits.onset.end(), (long)x0);
        double want = tail ? (double)segEnd : x0 + rest;
        snprintf(what, sizeof what, "Overlap end %s at 1/2x: the voice from %.0f ends at %.0f (want about %.0f)",
                 tail ? "tail" : "slot", x0, end, want);
        check(std::fabs(end - want) < 0.02 * (segEnd - x0) + 2., what);
    }
    // five triggers 30 ms apart with Overlap: Steal keeps three voices and
    // restarts every time, Ignore drops the two that find them busy
    for (bool steal : { true, false }) {
        Run run(b);
        run.c.mode = MODE_BEAT;
        run.c.retrigOverlap = true;
        run.c.retrigSteal = steal;
        size_t first = 20000, gap = (size_t)(0.03 * SR), len = first + 6 * gap;
        long cl = run.e->beat.chokeLen;
        int restarts = 0, most = 0;
        std::vector<long> trigs;
        for (size_t i = 0; i < len; ++i) {
            bool t = i >= first && (i - first) % gap == 0 && (i - first) / gap < 5;
            run.c.trig = t;
            if (t) trigs.push_back((long)i);
            Out o = run.tick();
            if (o.hit)
                for (long tt : trigs) if ((long)i == tt + cl) restarts++;
            most = std::max(most, run.e->beat.liveVoices());
        }
        snprintf(what, sizeof what, "five triggers, voices full: %s, %d restarts, at most %d copy voices",
                 steal ? "Steal " : "Ignore", restarts, most);
        check(restarts == (steal ? 5 : kBeatVoices) && most == kBeatVoices, what);
    }
    // a new slot while one plays, on a held tone cut every 2777 samples (so
    // every slot starts at another phase): copied (natural tails), the jump
    // is as smooth as the tone itself; through the stretch engines it is no
    // rougher than the slot's own seam as it loops. In BEAT and in FREE,
    // with H alone and P alone. A straight cut was 1200x.
    for (int mode : { (int)MODE_BEAT, (int)MODE_FREE })
    for (int comp : { (int)COMP_H, (int)COMP_P })
    for (bool natural : { true, false }) {
        if (mode == MODE_FREE && natural) continue;   // FREE has no tails
        Bench t;
        size_t n = (size_t)(4. * SR);
        std::vector<float> tone = sine(n, 220.f, 2.f), none(n, 0.f);
        if (comp == COMP_H) t.direct(tone, none);
        else t.direct(none, tone);
        for (long o = 0; o < (long)n; o += 2777) {
            t.hits.onset.push_back(o);
            t.hits.length.push_back(480);
            t.hits.target.push_back((double)o);
        }
        t.view();
        Run run(t);
        run.c.mode = mode;
        run.c.play = PLAY_LOOP;
        if (natural) run.c.tails = comp == COMP_H ? TAILS_P : TAILS_H;
        size_t len = (size_t)(3. * SR), every = (size_t)(0.137 * SR), settle = (size_t)(0.2 * SR);
        double own = 2. * std::pow(2. * M_PI * 220. / SR, 2.);   // the tone's own
        double jump = 0., loop = 0.;
        float y1 = 0.f, y2 = 0.f;
        for (size_t i = 0; i < len; ++i) {
            run.c.snapSlots = i >= settle;
            run.c.startSlot = (long)((i / every) * 7 % 40);
            Out o = run.tick();
            float y = o.comp[comp][0];
            if (i >= settle + 2) {
                // the jump: the choke and the new start's first samples
                double d2 = std::fabs(y - 2.f * y1 + y2);
                if ((i - settle) % every < 400) jump = std::max(jump, d2);
                else loop = std::max(loop, d2);
            }
            y2 = y1;
            y1 = y;
        }
        snprintf(what, sizeof what, "%s, %s%s: a new slot every 137 ms, second difference %.2fx the tone's own (%.2fx looping)",
                 mode == MODE_BEAT ? "BEAT" : "FREE", comp == COMP_H ? "H" : "P",
                 mode == MODE_FREE ? "" : natural ? ", natural" : ", stretched", jump / own, loop / own);
        check(natural || mode == MODE_FREE ? jump <= 3. * own : jump <= loop, what);
    }
    return failures ? 1 : 0;
}

// FREE trails its head by the PV's latency, so the HIT, EOC and POS outputs
// are delayed by as much to come with what they mark. At 1x the output is the
// input N_pv / 2 late, so each hit must come at its attack + N_pv / 2.
static int cmdSync() {
    printf("sync: FREE at 1x on a drum loop\n");
    Bench b = drumBench();
    char what[200];
    for (int size : { 4096, 8192 })
    for (bool delayPos : { true, false }) {
        Run run(b);
        run.c.pvSize = size;
        run.c.delayPos = delayPos;
        long L = size / 2, n = (long)b.n;
        size_t len = (size_t)(n + n / 2);
        std::vector<long> hits, eocs;
        double posOff = 0.;
        for (size_t i = 0; i < len; ++i) {
            Out o = run.tick();
            if (o.hit) hits.push_back((long)i);
            if (o.eoc) eocs.push_back((long)i);
            // where pos says the sound is, against where it is
            if ((long)i > L + 100 && (long)i < n) {
                long want = delayPos ? (long)i - L : (long)i;
                double d = std::fabs((double)o.posFrac * n - (double)want);
                posOff = std::max(posOff, std::min(d, (double)n - d));   // round the loop
            }
        }
        // each attack heard at onset + L, the first time round and the
        // second: the nearest hit trigger to it. The attack at 0 is not
        // passed the first time (the head starts on it), only after the wrap.
        double worst = 0.;
        int counted = 0;
        std::vector<long> heard;
        for (long on : b.hits.onset) {
            if (on > 0) heard.push_back(on + L);
            heard.push_back(on + n + L);
        }
        for (long at : heard) {
            if (at >= (long)len) continue;
            double best = 1e9;
            for (long t : hits) best = std::min(best, (double)std::labs(t - at));
            worst = std::max(worst, best);
            counted++;
        }
        bool eocOk = !eocs.empty() && std::labs(eocs[0] - (n + L - 1)) <= 1;
        if (!delayPos) {
            snprintf(what, sizeof what, "PV %d, pos ahead (menu): hits %.0f samples off the sound, eoc at %ld (want %ld), pos %.1f samples off the head",
                     size, worst, eocs.empty() ? -1L : eocs[0], n + L - 1, posOff);
        }
        else {
            snprintf(what, sizeof what, "PV %d: %d hits within %.0f samples of the sound, eoc at %ld (want %ld), pos within %.1f samples of the sound",
                     size, counted, worst, eocs.empty() ? -1L : eocs[0], n + L - 1, posOff);
        }
        check(counted >= 20 && worst <= 1. && eocOk && posOff <= 2., what);
    }
    return failures ? 1 : 0;
}

// Change of slot: slots 3-6 loop at 2x (or play once), and slot 10 is picked
// while slot 4 plays. Where it comes in, and how many times something starts.
static int cmdChange() {
    printf("change: a slot picked while another plays\n");
    Bench b = drumBench();
    const long choke = (long)std::lround(kBeatChokeMs * 0.001 * SR);
    const double alpha = 2.;
    char what[200];
    BeatView v;
    v.build(b.mat, 0, b.mat.length);
    auto dur = [&](long k) { BeatView::Seg g = v.seg(k); return (g.tEnd - g.tBegin) * alpha; };
    const double d2 = dur(2), d3 = dur(3), all = d2 + d3 + dur(4) + dur(5);
    const long pick = (long)(d2 + 0.4 * d3);
    const long beat = (long)(d2 + 0.7 * d3);   // the clock's beat, inside slot 4

    struct Result { long at; int changes; bool waited; double hitDb, d2max; bool ended; };
    double own = 0.;   // the sharpest the source itself gets, before a hit
    for (size_t j = 0; j < b.hits.size(); ++j)
        for (long i = std::max(2L, b.hits.onset[j] - choke); i <= b.hits.onset[j]; ++i)
            own = std::max(own, (double)std::fabs(b.src[0][i] - 2.f * b.src[0][i - 1] + b.src[0][i - 2]));
    std::vector<float> still;   // the same without a change, to compare the hand-over
    auto sharpest = [&](const std::vector<float>& y, long at) {
        double m = 0.;
        for (long i = at - choke - 4; i <= at; ++i)
            m = std::max(m, (double)std::fabs(y[i] - 2.f * y[i - 1] + y[i - 2]));
        return m;
    };
    // act: called before each tick, to turn the controls
    auto play = [&](Controls c, long toSlot, std::function<void(long, Controls&)> act) {
        Run run(b);
        run.c = c;
        run.c.mode = MODE_BEAT;
        run.c.alpha = (float)alpha;
        run.c.snapSlots = true;
        run.c.startSlot = 2;
        run.c.lenSlots = 4;
        Result r = { -1, 0, false, 0., 0., false };
        long len = (long)(all * 1.6);
        std::vector<float> y(len);
        for (long i = 0; i < len; ++i) {
            if (c.play == PLAY_ONESHOT) run.c.trig = i == 0;
            act(i, run.c);
            Out o = run.tick();
            y[i] = mixL(o);
            if (o.changed) { r.changes++; if (r.at < 0) r.at = i; }
            if (run.e->waitFirst >= 0) r.waited = true;
            if (!o.playing && i > pick) r.ended = true;
        }
        if (r.at >= 0) {
            BeatView::Seg g = v.seg(toSlot);
            double e = 0., ref = 0.;
            for (long u = 0; u < g.hit && r.at + u < len; ++u) {
                double s = b.src[0][g.begin + u], q = y[r.at + u] - s;
                e += q * q;
                ref += s * s;
            }
            r.hitDb = db(e / ref);
            // a click at the hand-over, up to the start
            r.d2max = sharpest(y, r.at) / std::max(own, sharpest(still, r.at));
        }
        if (still.empty()) still = y;
        return r;
    };
    play(Controls(), 9, [](long, Controls&) {});
    auto pickTen = [&](long i, Controls& c) { if (i >= pick) { c.startSlot = 9; c.lenSlots = 1; } };

    struct Case { const char* name; int mode; bool clock; double want; };
    const Case cases[] = {
        { "at the slice's end", SLOT_SLICE, false, d2 + d3 },
        { "at the region's end", SLOT_REGION, false, all },
        { "on the next beat", SLOT_BEAT, true, (double)(beat + choke) },
        { "on the next beat, no clock", SLOT_BEAT, false, d2 + d3 },
    };
    for (const Case& k : cases) {
        Controls c;
        c.slotChange = k.mode;
        c.clockRuns = k.clock;
        Result r = play(c, 9, [&](long i, Controls& q) { pickTen(i, q); q.beatNow = k.clock && i == beat; });
        snprintf(what, sizeof what, "%s: starts %+.1f samples from it, %d time, its hit is the input (%.1f dB), hand-over %.2fx what plays there without a change",
                 k.name, r.at - k.want, r.changes, r.hitDb, r.d2max);
        check(r.waited && r.changes == 1 && std::fabs(r.at - k.want) <= 3. && r.hitDb < -60. && r.d2max <= 1.2, what);
    }
    Controls c;
    c.slotChange = SLOT_SLICE;
    // dragged over many slots, back and forth: only the last comes in
    Result r = play(c, 9, [&](long i, Controls& q) {
        if (i < pick) return;
        long n = (i - pick) / 400;
        q.startSlot = n < 8 ? 6 + n * 5 % 7 : 9;
        q.lenSlots = 1;
    });
    snprintf(what, sizeof what, "eight picks before the slice ends: %d start, %+.1f samples from its end", r.changes, r.at - (d2 + d3));
    check(r.changes == 1 && std::fabs(r.at - (d2 + d3)) <= 3. && r.hitDb < -60., what);
    // held down past the slice's end: it waits for the one after
    r = play(c, 9, [&](long i, Controls& q) { pickTen(i, q); q.picking = i >= pick && i < (long)(d2 + d3 + 2000); });
    snprintf(what, sizeof what, "the mouse still down at the slice's end: comes in at the next one, %+.1f samples", r.at - (d2 + d3 + dur(4)));
    check(r.changes == 1 && std::fabs(r.at - (d2 + d3 + dur(4))) <= 3., what);
    // TRIG takes it at once
    r = play(c, 9, [&](long i, Controls& q) { pickTen(i, q); q.trig = i == pick + 500; });
    check(r.changes == 0, "a trigger takes the waiting slot at once, and nothing starts again after");
    // a one-shot on its last slice ends, and the new slot waits for TRIG
    c.play = PLAY_ONESHOT;
    c.slotChange = SLOT_REGION;
    r = play(c, 9, pickTen);
    check(r.changes == 0 && r.ended, "a one-shot ends, and the new slot does not start by itself");
    // more slots from the same first one: what plays is not started again
    {
        Run run(b);
        run.c.mode = MODE_BEAT;
        run.c.alpha = (float)alpha;
        run.c.snapSlots = true;
        run.c.startSlot = 2;
        run.c.lenSlots = 1;
        run.c.slotChange = SLOT_SLICE;
        std::vector<long> hits;
        for (long i = 0; i < (long)(all * 0.98); ++i) {
            if (i > (long)(0.5 * d2)) run.c.lenSlots = 4;
            if (run.tick().hit) hits.push_back(i);
        }
        double want[3] = { d2, d2 + d3, d2 + d3 + dur(4) };
        bool ok = hits.size() >= 3;
        for (size_t j = 0; ok && j < 3; ++j) ok = std::fabs(hits[hits.size() - 3 + j] - want[j]) <= 3.;
        check(ok, "one slot grown to four: the next three follow in time");
    }
    return failures ? 1 : 0;
}

static int cmdClock() {
    printf("clock: 120 bpm on a 4-beat loop at 100 bpm\n");
    Bench b = drumBench(100.);   // 8 beats
    Run run(b);
    run.c.mode = MODE_BEAT;
    run.c.lenFrac = 0.5f;        // the first bar: 4 beats, 2.4 s
    run.c.trig = true;
    ClockFollower clk;
    double loopSec = 0.5 * b.n / SR;
    int beats = loopBeatsAt(b.hits.bpm, loopSec);
    long period = (long)(0.5 * SR);   // 120 bpm, one pulse a beat
    std::vector<long> eocs;
    size_t len = (size_t)(20. * SR);
    for (size_t i = 0; i < len; ++i) {
        bool edge = (i % period) == 0;
        bool pulse = clk.tick(edge, 1. / SR);
        if (clk.active()) {
            float a = (float)clockAlpha(beats, clk.period(), loopSec, 1.);
            run.c.alpha = a;
        }
        // the first pulse after RESET is beat 1: a loop starts on 1, 5, 9...
        if (pulse && (clk.pulses - 1) % beats == 0) run.e->resync(0.005 * SR, run.c);
        Out o = run.tick();
        if (o.eoc) eocs.push_back((long)i);
    }
    char what[160];
    double worst = 0.;
    for (size_t j = 2; j < eocs.size(); ++j)
        worst = std::max(worst, std::fabs((eocs[j] - eocs[j - 1]) - 2.0 * SR));
    snprintf(what, sizeof what, "%d beats, %zu loops; each lasts 2.000 s within %.2f ms", beats,
             eocs.size(), worst * 1000. / SR);
    check(beats == 4 && eocs.size() >= 8 && worst <= 0.001 * SR, what);
    // locked: every loop starts on a clock pulse that is a multiple of 4 beats
    double off = 0.;
    for (size_t j = 2; j < eocs.size(); ++j) {
        long rem = (eocs[j] + 1) % (4 * period);   // the loop restarts the sample after its end
        off = std::max(off, (double)std::min(rem, 4 * period - rem));
    }
    snprintf(what, sizeof what, "every loop starts within %.2f ms of a bar of the clock", off * 1000. / SR);
    check(off <= 0.001 * SR, what);

    // slow, changing and stopped clocks: the period never lapses in between
    ClockFollower s;
    auto play = [&](double sec, int pulses, double& lo, double& hi) {
        lo = 1e9; hi = 0.;
        for (int p = 0; p < pulses; ++p)
            for (long i = 0; i < (long)(sec * 1000.); ++i) {
                s.tick(i == 0, 1e-3);
                if (p < 5) continue;   // a mean of four intervals settles
                double v = s.active() ? s.period() : 0.;
                lo = std::min(lo, v);
                hi = std::max(hi, v);
            }
    };
    for (double sec : { 0.5, 1.9, 2.5, 5., 20., 3., 0.25 }) {
        double lo, hi;
        play(sec, 8, lo, hi);
        snprintf(what, sizeof what, "a pulse every %5.2f s: the period reads %.3f to %.3f s", sec, lo, hi);
        check(std::fabs(lo - sec) < 0.002 && std::fabs(hi - sec) < 0.002, what);
    }
    for (long i = 0; i < 30000; ++i) s.tick(false, 1e-3);
    double held = s.period();
    bool on = s.active();
    s.tick(true, 1e-3);
    double back = s.period();
    snprintf(what, sizeof what, "stopped for 30 s: holds %.3f s, and %.3f s when it starts again", held, back);
    check(on && std::fabs(held - 0.25) < 0.002 && std::fabs(back - 0.25) < 0.002, what);
    s.unplug();
    check(!s.active(), "unplugged: no tempo");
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
    b.findAttacks();
    std::mt19937 rng(77);
    std::uniform_real_distribution<float> u(0.f, 1.f);
    Run run(b);
    double peak = 0.;
    bool finite = true;
    for (size_t i = 0; i < (size_t)(60.f * SR); ++i) {
        if (i % 4800 == 0) {
            Controls& c = run.c;
            c.alpha = std::pow(2.f, -4.f + 10.f * u(rng));
            c.dir = u(rng) < 0.3f ? -1 : 1;
            c.freeze = u(rng) < 0.1f;
            c.rho = std::pow(2.f, -2.f + 4.f * u(rng));
            c.scrubFrac = u(rng);
            c.startFrac = u(rng);
            c.lenFrac = u(rng);
            c.scrub = u(rng) < 0.15f;
            c.trig = u(rng) < 0.1f;
            c.gate = u(rng) < 0.5f;
            c.gateMode = u(rng) < 0.3f;
            c.snapSlots = u(rng) < 0.3f;
            c.startSlot = (long)(u(rng) * 40) - 5;
            c.lenSlots = (long)(u(rng) * 8) - 2;
            c.slotChange = (int)(u(rng) * 4) % 4;
            c.clockRuns = u(rng) < 0.5f;
            c.beatNow = u(rng) < 0.5f;
            c.picking = u(rng) < 0.1f;
            c.retrigOverlap = u(rng) < 0.5f;
            c.retrigSteal = u(rng) < 0.5f;
            c.overlapTail = u(rng) < 0.5f;
            c.play = (int)(u(rng) * 3) % 3;
            c.oneShotHold = u(rng) < 0.5f;
            c.reverseGrains = u(rng) < 0.5f;
            int pv[3] = { 2048, 4096, 8192 }, ola[3] = { 256, 512, 1024 };
            c.pvSize = pv[(int)(u(rng) * 3) % 3];
            c.pvPhase = (int)(u(rng) * 3) % 3;
            c.stereoLinked = u(rng) < 0.5f;
            c.olaSize = ola[(int)(u(rng) * 3) % 3];
            c.olaJitter = (int)(u(rng) * 3) % 3;
            c.mode = u(rng) < 0.5f ? MODE_BEAT : MODE_FREE;
            c.tails = (int)(u(rng) * 3) % 3;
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
        run.c.rho = 1.3f;
        run.c.alpha = 3.f;
        size_t len = (size_t)(10.f * SR);
        float sink = 0.f;
        auto t0 = std::chrono::steady_clock::now();
        for (size_t i = 0; i < len; ++i) sink += mixL(run.tick());
        double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        double ns = s * 1e9 / len;
        printf("  PV %d %s: %.0f ns/sample, %.2f%% of a core at 48 kHz%s\n", size,
               linked ? "linked" : "indep ", ns, ns * SR / 1e9 * 100., sink == 12345.f ? "!" : "");
    }
    b.findAttacks();
    {
        Run run(b);
        run.c.mode = MODE_BEAT;
        run.c.alpha = 1.7f;
        size_t len = (size_t)(10.f * SR);
        float sink = 0.f;
        auto t0 = std::chrono::steady_clock::now();
        for (size_t i = 0; i < len; ++i) sink += mixL(run.tick());
        double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        double ns = s * 1e9 / len;
        printf("  BEAT, PV 4096 linked, %zu hits: %.0f ns/sample, %.2f%% of a core at 48 kHz%s\n", b.hits.size(),
               ns, ns * SR / 1e9 * 100., sink == 12345.f ? "!" : "");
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
    if (cmd == "beat") return cmdBeat();
    if (cmd == "slices") return cmdSlices();
    if (cmd == "change") return cmdChange();
    if (cmd == "clock") return cmdClock();
    if (cmd == "sync") return cmdSync();
    if (cmd == "fuzz") return cmdFuzz();
    if (cmd == "cpu") return cmdCpu();
    fprintf(stderr, "usage: medulla_probe recon|split|time|identity|freeze|speed|reverse|pitch|loops|sync|onsets|beat|slices|change|clock|fuzz|cpu\n");
    return 2;
}
