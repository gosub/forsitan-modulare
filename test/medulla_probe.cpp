// medulla_probe - measurement harness for the medulla engine. It drives the
// headers in src/medulla/ directly and needs no Rack beyond pffft.
//
//   ./medulla_probe recon    H + P + R against the input, every mask mode,
//                            mono and stereo, margin 1 and above (< -80 dB)
//   ./medulla_probe split    a sine lands in H, a click train in P, noise
//                            spreads; margin > 1 fills R, BIAS moves energy
//   ./medulla_probe time     60 s stereo at 48 kHz, N_a 4096 (< 5 s)
//
// Every command exits nonzero on a failed check.

#include "../src/medulla/hpss.hpp"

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
    printf("recon: H + P + R against the input\n");
    size_t n = (size_t)(3.0f * SR) + 777;   // not a multiple of the hop
    std::vector<float> a = mixture(n, 330.f, 3.f, 0.25f, 4.f, 0.3f, 1);
    std::vector<float> b = mixture(n, 523.f, 2.f, 0.37f, 3.f, 0.5f, 2);
    const float* in[2] = { a.data(), b.data() };
    for (int channels = 1; channels <= 2; ++channels)
    for (int binary = 0; binary <= 1; ++binary)
    for (int linked = 0; linked <= 1; ++linked)
    for (float margin : { 1.f, 2.5f })
    for (int fftSize : { 2048, 4096, 8192 }) {
        if (channels == 1 && !linked) continue;
        HpssParams prm;
        prm.fftSize = fftSize;
        prm.binary = binary;
        prm.linked = linked;
        prm.margin = margin;
        prm.bias = 0.3f;
        std::vector<float> h[2], p[2], r[2];
        bool ok = hpss(in, channels, n, SR, prm, h, p, r);
        double worst = -400.;
        for (int c = 0; c < channels; ++c) {
            std::vector<float> d(n);
            for (size_t i = 0; i < n; ++i) d[i] = h[c][i] + p[c][i] + r[c][i] - in[c][i];
            worst = std::max(worst, db(energy(d) / energy(c ? b : a)));
        }
        char what[160];
        snprintf(what, sizeof what, "%s N=%d %s %s margin %.1f: error %.1f dB",
                 channels == 1 ? "mono  " : "stereo", fftSize,
                 binary ? "binary" : "soft  ", linked ? "linked" : "indep ",
                 margin, worst);
        check(ok && worst < -80., what);
        if (margin <= 1.f) check(energy(r[0]) == 0., "  margin 1: R is silence");
    }
    return failures ? 1 : 0;
}

// ---------------------------------------------------------------- split

static int cmdSplit() {
    printf("split: where each kind of signal lands\n");
    size_t n = (size_t)(4.f * SR);
    HpssParams prm;
    std::vector<float> h[1], p[1], r[1];

    std::vector<float> sine = mixture(n, 440.f, 5.f, 0.f, 0.f, 0.f, 3);
    const float* in[1] = { sine.data() };
    hpss(in, 1, n, SR, prm, h, p, r);
    double fh = energy(h[0]) / energy(sine);
    char what[160];
    snprintf(what, sizeof what, "sine 440 Hz: %.1f%% of the energy in H", 100. * fh);
    check(fh > 0.95, what);

    std::vector<float> clicks = mixture(n, 0.f, 0.f, 0.2f, 5.f, 0.f, 4);
    in[0] = clicks.data();
    hpss(in, 1, n, SR, prm, h, p, r);
    double fp = energy(p[0]) / energy(clicks);
    snprintf(what, sizeof what, "click train: %.1f%% of the energy in P", 100. * fp);
    check(fp > 0.8, what);

    std::vector<float> mix = mixture(n, 330.f, 3.f, 0.25f, 4.f, 0.3f, 5);
    in[0] = mix.data();
    prm.margin = 2.f;
    hpss(in, 1, n, SR, prm, h, p, r);
    double eh = energy(h[0]), ep = energy(p[0]), er = energy(r[0]), em = energy(mix);
    snprintf(what, sizeof what, "margin 2: H %.1f%%  P %.1f%%  R %.1f%%",
             100. * eh / em, 100. * ep / em, 100. * er / em);
    check(er > 0.001 * em, what);

    prm.margin = 1.f;
    double share[3];
    float biases[3] = { -1.f, 0.f, 1.f };
    for (int i = 0; i < 3; ++i) {
        prm.bias = biases[i];
        hpss(in, 1, n, SR, prm, h, p, r);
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
    cases[2].name = "independent, margin 2";
    cases[2].prm.linked = false;
    cases[2].prm.margin = 2.f;
    for (auto& cs : cases) {
        std::vector<float> h[2], p[2], r[2];
        auto t0 = std::chrono::steady_clock::now();
        hpss(in, 2, n, SR, cs.prm, h, p, r);
        double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        char what[160];
        snprintf(what, sizeof what, "%s: %.2f s", cs.name, s);
        check(s < 5.0, what);
    }
    return failures ? 1 : 0;
}

int main(int argc, char** argv) {
    std::string cmd = argc > 1 ? argv[1] : "";
    if (cmd == "recon") return cmdRecon();
    if (cmd == "split") return cmdSplit();
    if (cmd == "time") return cmdTime();
    fprintf(stderr, "usage: medulla_probe recon|split|time\n");
    return 2;
}
