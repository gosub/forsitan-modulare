// farrago_probe - measurements of the farrago engines, driving the core
// headers alone (no Rack).
//
//   farrago_probe measure          every check below; exits nonzero on a failure
//   farrago_probe cpu              CPU per engine and variant, 48 kHz stereo
//   farrago_probe one <in.wav> <out.wav> <engine> <variant> <mix> <p1> <p2> <p3> <p4> [linked] [hold] [fft]
//                                  one setting over a file, to listen
//
// measure, for every engine and variant:
//   - MIX at zero is the input, delayed by the latency the core reports
//   - finite, and under 12 V, on a sine, noise, clicks, silence and a
//     full-scale square, with the knobs at both ends, the default and at
//     random, HOLD on and off
//   - the same seed and input give the same samples
// and for the engines themselves:
//   - Wavesets with nothing to do (no repeats, nothing omitted, reversed or
//     swapped) is the input delayed by its latency, per channel and linked
//   - Wavesets Reverse at full keeps the level of a sine
//   - Header's correct decode at full rate follows the input (SNR)
//   - switching engines fades: no jump larger than the signal's own steps
//   - the spectral core with nothing to do is the input, N + 32 samples
//     late, at each FFT size; changing the size fades like an engine change
//   - Fold Invert puts a sine where the band's mirror says
//   - Accumulate holds a sine after it stops, HOLD clears it, Semitones
//     snaps 450 Hz to 440 Hz, GLIDE at the top rises an octave in 0.25 s
//   - every engine at its defaults stays within 6 dB of the input's level

#include "../src/farrago/core.hpp"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cctype>
#include <cstring>
#include <string>
#include <vector>

using namespace farrago;

static int failures = 0;
static void check(const char* what, bool ok, double value) {
    printf("%-60s %12.6g  %s\n", what, value, ok ? "ok" : "FAIL");
    if (!ok) failures++;
}

static const float SR = 48000.f;

// An engine's place on the ENGINE knob, by its name, so the order can change.
static int engineNamed(const char* name) {
    static Core* c = new Core;
    for (int e = 0; e < kEngineCount; e++)
        if (!strcmp(c->engines[e]->name(), name)) return e;
    fprintf(stderr, "no engine %s\n", name);
    exit(2);
}
static const int kWavesets = engineNamed("Wavesets"), kHeader = engineNamed("Header");
static const int kAccumulate = engineNamed("Accumulate"), kFold = engineNamed("Fold");
static const int kReform = engineNamed("Reform"), kFractal = engineNamed("Fractal");
static const int kSplinter = engineNamed("Splinter"), kHover = engineNamed("Hover");
static const int kArpeggiate = engineNamed("Arpeggiate"), kDejaVu = engineNamed("Deja vu");
static const int kImprint = engineNamed("Imprint"), kSieve = engineNamed("Sieve");
static const int kBlur = engineNamed("Blur"), kWaver = engineNamed("Waver"), kRinging = engineNamed("Ringing");
static const int kBubbler = engineNamed("Bubbler"), kPlane = engineNamed("Plane");
static const int kSelfFm = engineNamed("Self FM"), kLoopHunter = engineNamed("Loop hunter");
static const int kPackets = engineNamed("Packets");

enum Signal { SINE, NOISE, CLICKS, SILENCE, SQUARE, SIGNALS };
static const char* kSignalNames[SIGNALS] = {"sine", "noise", "clicks", "silence", "square"};

struct Source {
    Signal kind;
    Rng rng;
    double ph = 0.0;
    long n = 0;
    explicit Source(Signal k, uint64_t seed = 7) : kind(k) { rng.seed(seed); }
    void next(float& l, float& r) {
        switch (kind) {
            case SINE:
                l = 5.f * (float)std::sin(ph);
                r = 5.f * (float)std::sin(ph * 1.5);
                ph += 2.0 * M_PI * 220.0 / SR;
                break;
            case NOISE: l = 5.f * rng.bi(); r = 5.f * rng.bi(); break;
            case CLICKS: l = r = (n % 4801 == 0) ? 10.f : 0.f; break;
            case SILENCE: l = r = 0.f; break;
            default: l = r = ((n / 109) & 1) ? 10.f : -10.f; break;
        }
        n++;
    }
};

struct Run {
    Core core;
    float knobs[5] = {0.5f, 0.5f, 0.5f, 0.5f, 1.f};
    bool hold = false;
    Run(int engine, int variant, bool linked = false, uint64_t seed = 1, int fft = 2048) {
        core.select(engine, variant);
        core.cur = core.want;
        core.ctx.linked = linked;
        core.setFftSize(fft);
        core.setSampleRate(SR);
        core.reseed(seed);
    }
    void tick(float l, float r, float& ol, float& orr) { core.tick(l, r, knobs, hold, ol, orr); }
};

// MIX at zero: the output is the input `delay` samples later.
static void checkDry(int e, int v) {
    Run run(e, v);
    run.knobs[4] = 0.f;
    Source src(NOISE);
    int d = run.core.totalLatency();
    std::vector<float> inL, inR;
    double worst = 0.0;
    for (long i = 0; i < (long)(SR * 0.5f); i++) {
        float l, r, ol, orr;
        src.next(l, r);
        inL.push_back(l);
        inR.push_back(r);
        run.tick(l, r, ol, orr);
        if (i >= d) {
            worst = std::max(worst, (double)std::fabs(ol - inL[i - d]));
            worst = std::max(worst, (double)std::fabs(orr - inR[i - d]));
        }
    }
    char name[128];
    snprintf(name, sizeof name, "%s/%s mix 0 is the input, %d late", run.core.engine()->name(),
             run.core.engine()->variantName(v), d);
    check(name, worst < 1e-5, worst);
}

static void checkSafe(int e, int v) {
    double peak = 0.0;
    long bad = 0;
    Rng pick;
    pick.seed(99);
    for (int setting = 0; setting < 6; setting++) {
        for (int s = 0; s < SIGNALS; s++) {
            Run run(e, v, setting & 1);
            for (int k = 0; k < 4; k++)
                run.knobs[k] = setting == 0 ? 0.f : setting == 1 ? 1.f : setting == 2 ? 0.5f : pick.uni();
            Source src((Signal)s);
            for (long i = 0; i < (long)(SR * 0.6f); i++) {
                run.hold = setting >= 3 && i > SR * 0.3f;
                float l, r, ol, orr;
                src.next(l, r);
                run.tick(l, r, ol, orr);
                if (!std::isfinite(ol) || !std::isfinite(orr)) bad++;
                else peak = std::max(peak, (double)std::max(std::fabs(ol), std::fabs(orr)));
            }
        }
    }
    Run run(e, v);
    char name[128];
    snprintf(name, sizeof name, "%s/%s finite, peak V", run.core.engine()->name(), run.core.engine()->variantName(v));
    check(name, bad == 0 && peak < 12.0, peak);
}

static void checkSeed(int e, int v) {
    std::vector<float> a, b;
    for (int pass = 0; pass < 2; pass++) {
        Run run(e, v, false, 1234);
        run.knobs[2] = 0.8f;
        Source src(NOISE, 5);
        std::vector<float>& out = pass ? b : a;
        for (long i = 0; i < (long)(SR * 0.5f); i++) {
            float l, r, ol, orr;
            src.next(l, r);
            run.tick(l, r, ol, orr);
            out.push_back(ol);
            out.push_back(orr);
        }
    }
    Run run(e, v);
    char name[128];
    snprintf(name, sizeof name, "%s/%s same seed, same samples", run.core.engine()->name(), run.core.engine()->variantName(v));
    check(name, a == b, a == b ? 0 : 1);
}

// Wavesets with nothing to do: the wet signal is the input, delayed.
static void checkWavesetsIdentity(int v, bool linked) {
    Run run(kWavesets, v, linked);
    run.knobs[1] = 0.f; // no repeats, nothing omitted, reversed or swapped
    run.knobs[2] = 0.f;
    Source src(SINE);
    int d = run.core.totalLatency();
    std::vector<float> inL, inR;
    double worst = 0.0;
    for (long i = 0; i < (long)(SR * 1.f); i++) {
        float l, r, ol, orr;
        src.next(l, r);
        inL.push_back(l);
        inR.push_back(r);
        run.tick(l, r, ol, orr);
        if (i > SR * 0.2f) {
            worst = std::max(worst, (double)std::fabs(ol - inL[i - d]));
            worst = std::max(worst, (double)std::fabs(orr - inR[i - d]));
        }
    }
    char name[128];
    snprintf(name, sizeof name, "Wavesets/%s at zero is the input (%s), worst V", run.core.engine()->variantName(v),
             linked ? "linked" : "per channel");
    check(name, worst < 0.02, worst);
}

static double rmsOf(Run& run, Signal s, float seconds) {
    Source src(s);
    double sum = 0.0;
    long n = 0;
    for (long i = 0; i < (long)(SR * seconds); i++) {
        float l, r, ol, orr;
        src.next(l, r);
        run.tick(l, r, ol, orr);
        if (i > SR * 0.2f) { sum += ol * ol; n++; }
    }
    return std::sqrt(sum / std::max(1L, n));
}

static void checkWavesetsReverse() {
    Run run(kWavesets, Wavesets::REVERSE);
    run.knobs[1] = 1.f;
    double r = rmsOf(run, SINE, 1.f);
    check("Wavesets/Reverse at full keeps a sine's level (V RMS, 3.54 in)", std::fabs(r - 3.54) < 0.35, r);
}

// Header's correct decode, at the full rate: the codec's own noise only.
static void checkHeaderRight(int v) {
    Run run(kHeader, v);
    run.knobs[0] = 1.f;  // full rate
    run.knobs[1] = 0.f;  // the correct decode
    run.knobs[2] = 0.f;  // no errors
    run.knobs[3] = 1.f;  // tone open
    Source src(SINE);
    int d = run.core.totalLatency();
    std::vector<float> in;
    double sig = 0.0, err = 0.0;
    for (long i = 0; i < (long)(SR * 1.f); i++) {
        float l, r, ol, orr;
        src.next(l, r);
        in.push_back(l);
        run.tick(l, r, ol, orr);
        if (i > SR * 0.3f) {
            // the tone filter at 20 kHz lags a sample at most: compare to the best of two
            float e0 = ol - in[i - d], e1 = ol - in[i - d - 1];
            float e = std::fabs(e0) < std::fabs(e1) ? e0 : e1;
            sig += in[i - d] * in[i - d];
            err += e * e;
        }
    }
    double snr = 10.0 * std::log10(sig / std::max(1e-12, err));
    char name[128];
    snprintf(name, sizeof name, "Header/%s correct decode SNR dB", run.core.engine()->variantName(v));
    // ADPCM tracks a 220 Hz sine closely, signed 8-bit is 8 bits, the G.711 codecs ~35 dB
    check(name, snr > 25.0, snr);
}

// Switching engine under a sine: the largest sample-to-sample step stays
// near the sine's own (5 V at 220 Hz steps at most 0.144 V).
static void checkSwitch() {
    Run run(kWavesets, 0);
    run.knobs[1] = 0.f;
    run.knobs[2] = 0.f;
    Source src(SINE);
    float prev = 0.f;
    double worst = 0.0;
    for (long i = 0; i < (long)(SR * 1.5f); i++) {
        if (i == (long)(SR * 0.5f)) run.core.select(kHeader, 0);
        if (i == (long)(SR * 1.0f)) run.core.select(kWavesets, 1);
        float l, r, ol, orr;
        src.next(l, r);
        run.tick(l, r, ol, orr);
        if (i > SR * 0.2f) worst = std::max(worst, (double)std::fabs(ol - prev));
        prev = ol;
    }
    check("engine switch: largest step, V", worst < 1.0, worst);
}

// --- the spectral engines ---

// The loudest frequency in x, scanned in 1 Hz steps by Goertzel.
static double peakHz(const std::vector<float>& x, double lo, double hi) {
    double best = 0.0, at = lo;
    for (double f = lo; f <= hi; f += 1.0) {
        double w = 2.0 * M_PI * f / SR, c = 2.0 * std::cos(w), s1 = 0.0, s2 = 0.0;
        for (float v : x) {
            double s0 = v + c * s1 - s2;
            s2 = s1;
            s1 = s0;
        }
        double p = s1 * s1 + s2 * s2 - c * s1 * s2;
        if (p > best) { best = p; at = f; }
    }
    return at;
}

static double rms(const std::vector<float>& x) {
    double s = 0.0;
    for (float v : x) s += (double)v * v;
    return x.empty() ? 0.0 : std::sqrt(s / x.size());
}

// Fold and Invert at P3 0 and no scatter move nothing: the input, delayed.
static void checkSpectralIdentity(int fft, int v) {
    Run run(kFold, v, false, 1, fft);
    run.knobs[2] = 0.f;
    run.knobs[3] = 0.f;
    Source src(NOISE);
    int d = run.core.totalLatency();
    std::vector<float> inL, inR;
    double worst = 0.0;
    for (long i = 0; i < (long)(SR * 0.6f); i++) {
        float l, r, ol, orr;
        src.next(l, r);
        inL.push_back(l);
        inR.push_back(r);
        run.tick(l, r, ol, orr);
        if (i >= d + fft) {
            worst = std::max(worst, (double)std::fabs(ol - inL[i - d]));
            worst = std::max(worst, (double)std::fabs(orr - inR[i - d]));
        }
    }
    char name[128];
    snprintf(name, sizeof name, "spectral core, N %d, %s with nothing to do: the input %d late, worst V", fft, v == Fold::FOLD ? "Fold" : "Invert", d);
    check(name, d == fft + kBlock && worst < 2e-3, worst);
}

// A sine at hz into both channels for `secs`, then `quiet` seconds of
// silence; the left output from `from` seconds on is returned.
static std::vector<float> runSine(Run& run, double hz, double secs, double quiet, double from, double press = -1.0) {
    std::vector<float> out;
    double ph = 0.0;
    long n = (long)(SR * (secs + quiet));
    for (long i = 0; i < n; i++) {
        float x = i < SR * secs ? 5.f * (float)std::sin(ph) : 0.f;
        ph += 2.0 * M_PI * hz / SR;
        run.hold = press >= 0.0 && i >= SR * press && i < SR * press + 64;
        float ol, orr;
        run.tick(x, x, ol, orr);
        if (i >= SR * from) out.push_back(ol);
    }
    return out;
}

static void checkFoldInvert() {
    Run run(kFold, Fold::INVERT);
    run.knobs[0] = 0.5f;   // low 200 Hz
    run.knobs[1] = 0.515f; // high 3000 Hz
    run.knobs[2] = 1.f;    // all the way
    run.knobs[3] = 0.f;    // no scatter
    std::vector<float> y = runSine(run, 1000.0, 1.0, 0.0, 0.5);
    Fold& f = *(Fold*)run.core.engine();
    double binHz = SR / 2048.0;
    double a = std::lround(expmap(0.5f, 20.f, 2000.f) / binHz), b = std::lround(expmap(0.515f, 400.f, 20000.f) / binHz);
    double want = (a + b) * binHz - 1000.0;
    double got = peakHz(y, want - 200.0, want + 200.0);
    (void)f;
    char name[128];
    snprintf(name, sizeof name, "Fold/Invert puts 1000 Hz at the mirror, %.0f Hz", want);
    check(name, std::fabs(got - want) < 5.0, got);
}

static void checkAccumulate() {
    {
        Run run(kAccumulate, Accumulate::FREE);
        run.knobs[0] = 1.f; // never decays
        std::vector<float> in = runSine(run, 500.0, 1.0, 1.5, 1.8);
        double held = rms(in);
        check("Accumulate holds a 3.54 V RMS sine 0.8 s after it stops (V RMS)", held > 1.5, held);
    }
    {
        Run run(kAccumulate, Accumulate::FREE);
        run.knobs[0] = 1.f;
        std::vector<float> in = runSine(run, 500.0, 1.0, 1.5, 2.0, 1.5);
        double held = rms(in);
        check("Accumulate: HOLD clears what is held (V RMS)", held < 1e-3, held);
    }
    {
        Run run(kAccumulate, Accumulate::SEMITONES);
        run.knobs[2] = 0.f; // C
        std::vector<float> y = runSine(run, 450.0, 1.0, 0.0, 0.5);
        double got = peakHz(y, 400.0, 500.0);
        check("Accumulate/Semitones snaps 450 Hz to 440 Hz", std::fabs(got - 440.0) < 2.0, got);
    }
    {
        Run run(kAccumulate, Accumulate::FREE);
        run.knobs[0] = 1.f;
        runSine(run, 300.0, 0.3, 0.0, 1.0);
        run.knobs[1] = 1.f; // 4 octaves a second up, once the sine has stopped
        std::vector<float> y = runSine(run, 300.0, 0.0, 1.0, 0.0);
        // 0.25 s apart, from 0.2 s after the sine stops
        long w = (long)(SR * 0.05f);
        std::vector<float> a(y.begin() + (long)(SR * 0.2f), y.begin() + (long)(SR * 0.2f) + w);
        std::vector<float> b(y.begin() + (long)(SR * 0.45f), y.begin() + (long)(SR * 0.45f) + w);
        double fa = peakHz(a, 100.0, 8000.0), fb = peakHz(b, 100.0, 8000.0);
        check("Accumulate GLIDE at the top: octaves risen in 0.25 s", std::fabs(std::log2(fb / fa) - 1.0) < 0.15,
              std::log2(fb / fa));
    }
}

// --- the wavecycle engines of phase 2 ---

// Settings that change nothing: the wet signal is the input, delayed.
static void checkIdentity(int e, int v, float p1, float p2, float p3, float p4, const char* what) {
    Run run(e, v);
    run.knobs[0] = p1; run.knobs[1] = p2; run.knobs[2] = p3; run.knobs[3] = p4;
    Source src(NOISE);
    int d = run.core.totalLatency();
    std::vector<float> inL, inR;
    double worst = 0.0;
    for (long i = 0; i < (long)(SR * 0.5f); i++) {
        float l, r, ol, orr;
        src.next(l, r);
        // noise through a gentle lowpass, so it has cycles to cut
        static float yl = 0.f, yr = 0.f;
        yl += 0.1f * (l - yl);
        yr += 0.1f * (r - yr);
        inL.push_back(yl);
        inR.push_back(yr);
        run.tick(yl, yr, ol, orr);
        if (i >= d + 4800) {
            worst = std::max(worst, (double)std::fabs(ol - inL[i - d]));
            worst = std::max(worst, (double)std::fabs(orr - inR[i - d]));
        }
    }
    char name[128];
    snprintf(name, sizeof name, "%s/%s %s: the input, worst V", run.core.engine()->name(),
             run.core.engine()->variantName(v), what);
    check(name, worst < 1e-4, worst);
}

// power at one frequency, by Goertzel
static double powerAt(const std::vector<float>& x, double f) {
    double w = 2.0 * M_PI * f / SR, c = 2.0 * std::cos(w), s1 = 0.0, s2 = 0.0;
    for (float v : x) {
        double s0 = v + c * s1 - s2;
        s2 = s1;
        s1 = s0;
    }
    return (s1 * s1 + s2 * s2 - c * s1 * s2) / ((double)x.size() * x.size());
}

static void checkReformFractal() {
    checkIdentity(kReform, Reform::PITCH, 0.5f, 0.5f, 0.f, 1.f, "transpose 0");
    checkIdentity(kReform, Reform::SHIFT, 0.5f, 0.f, 0.f, 1.f, "shift 0");
    checkIdentity(kReform, Reform::POWER, 0.5f, 0.5f, 0.f, 1.f, "power 1");
    checkIdentity(kReform, Reform::SHAPE, 0.5f, 0.5f, 0.f, 0.f, "share 0");
    checkIdentity(kFractal, Fractal::FRACTAL, 0.5f, 0.5f, 0.f, 1.f, "level 0");
    checkIdentity(kFractal, Fractal::AVERAGE, 0.5f, 0.f, 0.f, 1.f, "blend 0");
    {
        Run run(kReform, Reform::POWER);
        run.knobs[1] = 1.f; // power 4
        run.knobs[2] = 0.f;
        run.knobs[3] = 1.f;
        std::vector<float> y = runSine(run, 220.0, 1.0, 0.0, 0.5);
        double peak = 0.0;
        for (float v : y) peak = std::max(peak, (double)std::fabs(v));
        // sin^4 has RMS sqrt(35 / 128) = 0.523 of its peak
        check("Reform/Power at 4 thins a sine: RMS over peak (sine 0.71, sin^4 0.52)",
              std::fabs(rms(y) / peak - 0.523) < 0.03, rms(y) / peak);
    }
    {
        Run run(kFractal, Fractal::HARMONIC);
        run.knobs[0] = 0.f;  // one cycle a unit
        run.knobs[1] = 0.f;  // one harmonic added: the second
        run.knobs[2] = 1.f;  // at full level
        run.knobs[3] = 1.f;
        std::vector<float> y = runSine(run, 220.0, 1.0, 0.0, 0.5);
        double db = 10.0 * std::log10(powerAt(y, 440.0) / powerAt(y, 220.0));
        check("Fractal/Harmonic adds the second harmonic at its level, dB", std::fabs(db) < 3.0, db);
    }
}

// A 10 ms burst of noise at 0.1 s, then silence: where the echoes start.
static std::vector<double> splinterOnsets(int v, float gapKnob, bool press) {
    Run run(kSplinter, v);
    run.knobs[0] = 0.1f;  // 5 passes
    run.knobs[1] = gapKnob;
    run.knobs[2] = 0.4f;  // each pass 0.8 of the last
    run.knobs[3] = 1.f;   // no fall in level
    Rng rng;
    rng.seed(4);
    std::vector<double> on;
    bool loud = false;
    long quiet = 0;
    for (long i = 0; i < (long)(SR * 3.f); i++) {
        bool burst = i >= SR * 0.1f && i < SR * 0.11f;
        float x = burst ? 4.f * rng.bi() : 0.f;
        run.hold = press && i >= SR * 0.111f && i < SR * 0.112f;
        float ol, orr;
        run.tick(x, x, ol, orr);
        // the echo is what the output has beyond the input
        double t = (i - run.core.totalLatency()) / SR;
        if (std::fabs(ol) > 0.05f) {
            if (!loud && t > 0.115) on.push_back(t);
            loud = true;
            quiet = 0;
        } else if (++quiet > 96) {
            loud = false;
        }
    }
    return on;
}

static void checkSplinter() {
    // Attacks: the piece is the burst; the first echo comes GAP after it
    float knob = 0.5f; // GAP = sqrt(0.02) = 0.141 s
    double gap = expmap(knob, 0.02f, 1.f);
    std::vector<double> on = splinterOnsets(Splinter::ATTACKS, knob, false);
    double want[3] = {0.1 + gap, 0.1 + gap * 1.8, 0.1 + gap * (1.8 + 0.64)};
    double worst = on.size() >= 3 ? 0.0 : 1.0;
    if (getenv("FARRAGO_DEBUG")) for (double t : on) printf("  onset %.4f\n", t);
    for (int k = 0; k < 3 && k < (int)on.size(); k++) worst = std::max(worst, std::fabs(on[k] - want[k]));
    check("Splinter/Attacks: echoes at GAP, then 0.8 GAP, 0.64 GAP (worst s)", worst < 0.004 && on.size() == 5,
          worst);
    // Bounce, by the button: the piece is the last GAP, which holds the burst
    on = splinterOnsets(Splinter::BOUNCE, knob, true);
    check("Splinter/Bounce by HOLD: passes heard (5 set)", on.size() >= 1 && on.size() <= 5, (double)on.size());
    {
        // Splinter: the fourth pass is the piece squeezed into 0.8^3 of its length
        Run run(kSplinter, Splinter::SPLINTER);
        run.knobs[0] = 0.1f;
        run.knobs[1] = 0.5f;
        run.knobs[2] = 0.4f;
        run.knobs[3] = 1.f;
        std::vector<float> wet;
        double ph = 0.0;
        double pressAt = 0.5;
        for (long i = 0; i < (long)(SR * 2.f); i++) {
            float x = i < SR * pressAt ? 2.f * (float)std::sin(ph) : 0.f;
            ph += 2.0 * M_PI * 300.0 / SR;
            run.hold = i >= SR * pressAt && i < SR * pressAt + 64;
            float ol, orr;
            run.tick(x, x, ol, orr);
            wet.push_back(ol);
        }
        // passes start at 0, 1, 1.8, 2.44 GAP after the press; take the middle of the fourth
        double t0 = pressAt + gap * 2.44 + gap * 0.512 * 0.25 + run.core.totalLatency() / SR;
        long a = (long)(t0 * SR), n = (long)(gap * 0.512 * 0.5 * SR);
        std::vector<float> seg(wet.begin() + a, wet.begin() + a + n);
        double f = peakHz(seg, 300.0, 900.0);
        check("Splinter/Splinter: the fourth pass is 300 Hz / 0.8^3 = 586 Hz", std::fabs(f - 586.0) < 12.0, f);
    }
}

static void checkHover() {
    // frozen on noise, with nothing at random, every cycle reads the same
    // place: a steady pitch at FREQ
    for (int v = 0; v < Hover::VARIANTS; v++) {
        Run run(kHover, v);
        run.knobs[0] = (float)(std::log2(440.0 / 32.703) / 8.0);
        run.knobs[1] = 0.1f;
        run.knobs[2] = 0.f;
        run.knobs[3] = 0.f;
        Source src(NOISE);
        std::vector<float> y;
        for (long i = 0; i < (long)(SR * 1.5f); i++) {
            float l, r, ol, orr;
            src.next(l, r);
            run.hold = i > SR * 0.5f;
            run.tick(l, r, ol, orr);
            if (i > SR * 0.7f) y.push_back(ol);
        }
        double f = peakHz(y, 300.0, 600.0);
        char name[128];
        snprintf(name, sizeof name, "Hover/%s frozen on noise plays FREQ, 440 Hz", Hover::VARIANTS ? run.core.engine()->variantName(v) : "");
        check(name, std::fabs(f - 440.0) < 2.0, f);
    }
}

// --- the spectral engines of phase 3 ---

// Feed a run with a generator g(i, l, r) for `secs`; the left output from
// `from` seconds on, measured from the input (the latency taken off).
template <class G>
static std::vector<float> feed(Run& run, double secs, double from, G g) {
    std::vector<float> out;
    long d = run.core.totalLatency();
    for (long i = 0; i < (long)(SR * secs) + d; i++) {
        float l = 0.f, r = 0.f;
        g(i, l, r);
        float ol, orr;
        run.tick(l, r, ol, orr);
        if (i - d >= SR * from) out.push_back(ol);
    }
    return out;
}

static void checkRingingMethods() {
    // a method's plain course comes back to rounds after this many changes
    struct Case { int variant, bells; int course; const char* what; };
    Case cases[3] = {{Ringing::PLAIN_HUNT, 4, 8, "Plain Hunt on 4: rounds after 8 changes"},
                     {Ringing::PLAIN_BOB, 6, 60, "Plain Bob Minor: rounds after 60 changes"},
                     {Ringing::GRANDSIRE, 5, 30, "Grandsire Doubles: rounds after 30 changes"}};
    for (const Case& c : cases) {
        Ringing r;
        r.variant = c.variant;
        r.bells = c.bells;
        r.rounds();
        int back = 0;
        bool distinct = true;
        std::vector<std::vector<int>> seen;
        for (int i = 1; i <= 200 && !back; i++) {
            r.ring();
            std::vector<int> row(r.row, r.row + c.bells);
            for (const auto& s : seen) if (s == row) distinct = false;
            seen.push_back(row);
            bool rounds = true;
            for (int p = 0; p < c.bells; p++) rounds = rounds && r.row[p] == p;
            if (rounds) back = i;
        }
        check(c.what, back == c.course && distinct, back);
    }
}

static void checkArpeggiate() {
    // three sines, swept Up once in 2 s from a press: the low one is
    // touched first, the high one last
    Run run(kArpeggiate, Arpeggiate::UP);
    run.knobs[0] = (float)(std::log(0.5 / 0.05) / std::log(20.0 / 0.05)); // 0.5 sweeps a second
    run.knobs[1] = 0.2f;  // narrow
    run.knobs[2] = 0.f;   // no sustain to speak of
    run.knobs[3] = 0.5f;  // 177 Hz to 5.7 kHz
    const double hz[3] = {300.0, 1000.0, 3000.0};
    std::vector<float> y = feed(run, 2.5, 0.0, [&](long i, float& l, float& r) {
        double t = i / SR;
        l = 0.f;
        for (double f : hz) l += 1.5f * (float)std::sin(2.0 * M_PI * f * t);
        r = l;
        run.hold = i < 64;
    });
    double when[3];
    for (int k = 0; k < 3; k++) {
        double best = -1.0;
        for (long a = 0; a + 2400 < (long)y.size() && a < (long)(2.0 * SR); a += 1200) {
            std::vector<float> w(y.begin() + a, y.begin() + a + 2400);
            double p = powerAt(w, hz[k]);
            if (p > best) { best = p; when[k] = a / SR; }
        }
    }
    // an octave in log2(5657 / 177) = 5 is 0.4 s at 0.5 sweeps a second
    check("Arpeggiate/Up: 300 Hz, 1 kHz, 3 kHz touched in that order (s)", when[0] < when[1] && when[1] < when[2],
          when[2] - when[0]);
}

static void checkSieve() {
    // Keep loudest, one peak, full depth: 440 Hz stays, 1 kHz goes
    Run run(kSieve, Sieve::KEEP_LOUDEST);
    run.knobs[0] = 0.f;  // one
    run.knobs[1] = 1.f;  // every frame
    run.knobs[2] = 0.f;  // the peak bin and no more
    run.knobs[3] = 1.f;  // the rest to silence
    std::vector<float> y = feed(run, 1.0, 0.5, [](long i, float& l, float& r) {
        double t = i / SR;
        l = r = 3.f * (float)std::sin(2.0 * M_PI * 440.0 * t) + 0.75f * (float)std::sin(2.0 * M_PI * 1000.0 * t);
    });
    double db = 10.0 * std::log10(powerAt(y, 1000.0) / powerAt(y, 440.0));
    check("Sieve/Keep loudest: the quieter of two sines (-12 dB in), dB", db < -40.0, db);
}

static void checkBlur() {
    // HOLD keeps the pool: the sound goes on after the input stops
    Run run(kBlur, Blur::DRUNK);
    run.knobs[2] = 0.f; // split at 20 Hz: all of it blurs
    std::vector<float> y = feed(run, 2.0, 1.5, [&](long i, float& l, float& r) {
        l = r = i < SR * 1.f ? 3.f * (float)std::sin(2.0 * M_PI * 330.0 * i / SR) : 0.f;
        run.hold = i > SR * 0.8f;
    });
    check("Blur: HOLD plays the pool on after the input stops (V RMS)", rms(y) > 1.0, rms(y));
}

static void checkWaver() {
    // Warp, still: 1.6 kHz over a 100 Hz floor, bent by 3, lands at
    // 100 * 200^(x^3), x = ln 16 / ln 200
    Run run(kWaver, Waver::WARP);
    run.knobs[0] = 1.f;  // bend 3
    run.knobs[1] = 0.f;
    run.knobs[2] = (float)(std::log(100.0 / 20.0) / std::log(100.0)); // floor 100 Hz
    run.knobs[3] = 0.f;  // no wobble
    std::vector<float> y = feed(run, 1.0, 0.5, [](long i, float& l, float& r) {
        l = r = 3.f * (float)std::sin(2.0 * M_PI * 1600.0 * i / SR);
    });
    double top = std::min(20000.0, 0.45 * SR);
    double x = std::log(16.0) / std::log(top / 100.0);
    double want = 100.0 * std::pow(top / 100.0, x * x * x);
    double got = peakHz(y, 50.0, 1000.0);
    char name[128];
    snprintf(name, sizeof name, "Waver/Warp moves 1.6 kHz to %.0f Hz", want);
    check(name, std::fabs(got - want) < 4.0, got);
}

// The CV variants: SWING at 0 is the input; Warp CV at full swing is Warp
// at its full bend, still.
static void checkWaverCv() {
    checkIdentity(kWaver, Waver::WAVER_CV, 1.f, 0.f, 0.3f, 0.f, "swing 0");
    checkIdentity(kWaver, Waver::WARP_CV, 1.f, 0.f, 0.3f, 0.f, "swing 0");
    Run run(kWaver, Waver::WARP_CV);
    run.knobs[0] = 1.f;  // bend 3
    run.knobs[1] = 1.f;  // all the way
    run.knobs[2] = (float)(std::log(100.0 / 20.0) / std::log(100.0));
    run.knobs[3] = 0.f;  // no glide
    std::vector<float> y = feed(run, 1.0, 0.5, [](long i, float& l, float& r) {
        l = r = 3.f * (float)std::sin(2.0 * M_PI * 1600.0 * i / SR);
    });
    double top = std::min(20000.0, 0.45 * SR);
    double x = std::log(16.0) / std::log(top / 100.0);
    double want = 100.0 * std::pow(top / 100.0, x * x * x);
    double got = peakHz(y, 50.0, 1000.0);
    check("Waver/Warp CV at full swing is Warp at full bend (Hz)", std::fabs(got - want) < 4.0, got);
}

static void checkPackets() {
    // Arch of 12 semitones, one stream's worth of packets at 2 a second on
    // a sine: the pitch reaches an octave up in the middle of a packet
    Run run(kPackets, Packets::ARCH);
    run.knobs[0] = 0.f;  // two streams
    run.knobs[1] = (float)(std::log(2.0 / 0.5) / std::log(100.0));
    run.knobs[2] = 1.f;  // 12 semitones
    run.knobs[3] = 0.f;  // no offset
    std::vector<float> y = feed(run, 3.0, 1.0, [](long i, float& l, float& r) {
        l = r = 3.f * (float)std::sin(2.0 * M_PI * 300.0 * i / SR);
    });
    double up = powerAt(y, 600.0), base = powerAt(y, 300.0), mid = powerAt(y, 424.0);
    check("Packets/Arch of 12: the slide reaches the octave (600 Hz over 300 Hz, dB)",
          up > 0.05 * base && mid > 0.05 * base, 10.0 * std::log10(up / base));
}

static void checkImprint() {
    // learn a low noise into A, then filter white noise through it: the
    // lows gain on the highs
    Run run(kImprint, Imprint::FILTER);
    run.knobs[0] = 0.f;  // A
    run.knobs[1] = 1.f;  // depth +1
    run.knobs[2] = 0.5f; // no tilt
    run.knobs[3] = 0.f;  // no smoothing
    Rng rng;
    rng.seed(11);
    float lp = 0.f;
    std::vector<float> y = feed(run, 3.0, 2.0, [&](long i, float& l, float& r) {
        float w = 3.f * rng.bi();
        lp += 0.02f * (w - lp);
        l = r = i < SR * 1.f ? 4.f * lp : w;
        run.hold = i < SR * 1.f;
    });
    double ratio = 10.0 * std::log10(powerAt(y, 200.0) / powerAt(y, 8000.0));
    check("Imprint/Filter: white noise after a low one was learned, 200 Hz over 8 kHz, dB", ratio > 20.0, ratio);
    // a sound through its own curve, tilted either way: never louder
    for (float tilt : {0.f, 0.5f, 1.f}) {
        run.knobs[2] = tilt;
        std::vector<float> in;
        std::vector<float> o = feed(run, 3.0, 1.0, [&](long i, float& l, float& r) {
            float w = 3.f * rng.bi();
            lp += 0.02f * (w - lp);
            l = r = 4.f * lp;
            if (i >= SR * 1.f) in.push_back(l);
        });
        double db = 20.0 * std::log10(rms(o) / rms(in));
        char name[128];
        snprintf(name, sizeof name, "Imprint/Filter: a sound through its own curve, tilt %.1f, output over input dB", tilt);
        check(name, db < 1.0 && db > -30.0, db);
    }
    // the curves survive a save
    Imprint& im = *(Imprint*)run.core.engines[kImprint];
    std::vector<float> st(im.stateSize());
    im.saveState(st.data());
    Imprint other;
    other.loadState(st.data(), (int)st.size());
    std::vector<float> st2(other.stateSize());
    other.saveState(st2.data());
    check("Imprint: the learned curves survive saveState / loadState", st == st2 && st[0] == 1.f, st[0]);
}

static void checkDejaVu() {
    // a loud passage, then the same passage quieter: the quiet one is
    // heard as the loud one was
    Run run(kDejaVu, 0);
    run.knobs[0] = 0.3f; // a few seconds of memory
    run.knobs[1] = 0.6f;
    run.knobs[2] = 1.f;  // reuse without limit
    run.knobs[3] = 0.5f; // 3 dB louder at least
    auto tone = [](long i) {
        double t = std::fmod(i / SR, 1.0);
        double f = 220.0 * std::pow(2.0, std::floor(t * 4.0) / 12.0);
        return (float)std::sin(2.0 * M_PI * f * t);
    };
    std::vector<float> y = feed(run, 2.0, 1.2, [&](long i, float& l, float& r) {
        l = r = (i < SR * 1.f ? 4.f : 1.f) * tone(i);
    });
    double db = 20.0 * std::log10(rms(y) / (1.0 / std::sqrt(2.0)));
    check("Deja vu: the quiet repeat (-12 dB) comes back louder, dB over its input", db > 6.0, db);
}

// --- the time engines of phase 4 ---

static void checkBubbler() {
    // Fifths, no spread, ROOT in the middle: a 220 Hz sine comes out at
    // 220, 330 and 495 Hz and nowhere else much
    Run run(kBubbler, Bubbler::FIFTHS);
    run.knobs[0] = 0.5f;
    run.knobs[1] = 0.f;  // no feedback
    run.knobs[3] = 0.f;  // no octaves, no reversal
    std::vector<float> y = feed(run, 2.0, 1.0, [](long i, float& l, float& r) {
        l = r = 3.f * (float)std::sin(2.0 * M_PI * 220.0 * i / SR);
    });
    double chord = powerAt(y, 220.0) + powerAt(y, 330.0) + powerAt(y, 495.0);
    double other = powerAt(y, 277.0) + powerAt(y, 415.0) + powerAt(y, 440.0);
    double db = 10.0 * std::log10(chord / std::max(1e-20, other));
    check("Bubbler/Fifths: 220, 330, 495 Hz over 277, 415, 440 Hz, dB", db > 20.0, db);
    // HOLD keeps the second held
    Run h(kBubbler, Bubbler::MAJOR);
    std::vector<float> z = feed(h, 2.0, 1.5, [&](long i, float& l, float& r) {
        l = r = i < SR * 1.f ? 3.f * (float)std::sin(2.0 * M_PI * 220.0 * i / SR) : 0.f;
        h.hold = i > SR * 0.9f;
    });
    check("Bubbler: HOLD reads on after the input stops (V RMS)", rms(z) > 0.3, rms(z));
}

static void checkPlane() {
    checkIdentity(kPlane, Plane::ROTATE, 0.5f, 0.f, 0.f, 1.f, "still, no sides, no fold");
    // a mono sine is a circle; turning it 100 times a second shifts it 100 Hz
    Run run(kPlane, Plane::ROTATE);
    float a = (float)(std::log(100.0 / 0.01) / std::log(1e5));
    run.knobs[0] = 0.5f + 0.5f * (0.04f + 0.96f * a);
    run.knobs[1] = 0.f;
    run.knobs[2] = 0.f;
    run.knobs[3] = 1.f;
    std::vector<float> y = feed(run, 1.0, 0.3, [](long i, float& l, float& r) {
        l = r = 3.f * (float)std::sin(2.0 * M_PI * 1000.0 * i / SR);
    });
    double up = powerAt(y, 1100.0), down = powerAt(y, 900.0), at = powerAt(y, 1000.0);
    double db = 10.0 * std::log10(std::max(up, down) / (std::min(up, down) + at + 1e-20));
    check("Plane/Rotate at 100 Hz shifts a mono sine by 100 Hz, one side over the rest, dB", db > 25.0, db);
}

static void checkSelfFm() {
    checkIdentity(kSelfFm, SelfFm::INPUT, 0.f, 0.5f, 1.f, 0.5f, "depth 0");
    Run run(kSelfFm, SelfFm::INPUT);
    run.knobs[0] = 1.f;
    run.knobs[2] = 1.f;
    std::vector<float> y = feed(run, 1.0, 0.3, [](long i, float& l, float& r) {
        l = r = 3.f * (float)std::sin(2.0 * M_PI * 220.0 * i / SR);
    });
    double share = powerAt(y, 220.0) / (0.5 * rms(y) * rms(y));
    check("Self FM at full depth spreads a sine: share left at 220 Hz", share < 0.7, share);
    // FEEDBACK rings; it does not mostly turn the sound up. On noise a moving
    // read and the loop's limiter lose some of what the loop adds
    for (int v = 0; v < SelfFm::VARIANTS; v++)
        for (float fb : {0.f, 0.75f, 1.f}) {
            Run r2(kSelfFm, v);
            r2.knobs[3] = fb;
            Rng rng;
            rng.seed(5);
            std::vector<float> in;
            std::vector<float> o = feed(r2, 4.0, 1.0, [&](long i, float& l, float& r) {
                l = r = 3.f * rng.bi();
                if (i >= SR * 1.f) in.push_back(l);
            });
            double db = 20.0 * std::log10(rms(o) / rms(in));
            char name[128];
            snprintf(name, sizeof name, "Self FM %s, FEEDBACK %.2f on noise: output over input dB", r2.core.engine()->variantName(v), fb);
            check(name, std::fabs(db) < 4.0, db);
        }
}

static void checkLoopHunter() {
    // a pattern that repeats every 0.5 s: the loop found is 0.5 s long, and
    // goes on when the input stops
    Run run(kLoopHunter, 0);
    run.knobs[0] = 0.5f; // search 0.7 s
    run.knobs[1] = (float)(std::log(0.3 / 0.05) / std::log(20.0));  // min 0.3 s
    run.knobs[2] = (float)(std::log(0.8 / 0.2) / std::log(15.0));   // max 0.8 s
    run.knobs[3] = 0.f;
    Rng rng;
    rng.seed(21);
    std::vector<float> pattern(24000);
    for (int i = 0; i < 24000; i++) {
        double t = i / SR;
        float env = (float)std::exp(-t * 12.0);
        pattern[i] = env * (2.f * rng.bi() + 2.f * (float)std::sin(2.0 * M_PI * (110.0 + 220.0 * (i > 12000)) * t));
    }
    std::vector<float> y = feed(run, 6.0, 5.0, [&](long i, float& l, float& r) {
        l = r = i < SR * 4.5f ? pattern[i % 24000] : 0.f;
    });
    LoopHunter& lh = *(LoopHunter*)run.core.engine();
    char name[128];
    snprintf(name, sizeof name, "Loop hunter finds the 0.5 s repeat (samples, 24000)");
    check(name, lh.playing && std::abs(lh.loopLen - 24000) < 64, lh.loopLen);
    check("Loop hunter plays the loop on after the input stops (V RMS)", rms(y) > 0.3, rms(y));
}

// FFT size changes under a sine, with MIX half way: dry and wet both move.
static void checkFftSwitch() {
    Run run(kFold, Fold::INVERT);
    run.knobs[2] = 0.f;
    run.knobs[3] = 0.f;
    run.knobs[4] = 0.5f;
    Source src(SINE);
    float prev = 0.f;
    double worst = 0.0;
    for (long i = 0; i < (long)(SR * 1.5f); i++) {
        if (i == (long)(SR * 0.5f)) run.core.setFftSize(4096);
        if (i == (long)(SR * 1.0f)) run.core.setFftSize(1024);
        float l, r, ol, orr;
        src.next(l, r);
        run.tick(l, r, ol, orr);
        if (i > SR * 0.2f) worst = std::max(worst, (double)std::fabs(ol - prev));
        prev = ol;
    }
    check("FFT size change: largest step, V", worst < 1.0 && run.core.totalLatency() == 1024 + kBlock, worst);
}

// Every engine and variant at its defaults, on a chord with a pulse of
// noise: the wet level against the input's, in dB.
static void checkLevels() {
    Core probe;
    for (int e = 0; e < kEngineCount; e++) {
        int nv = std::max(1, probe.engines[e]->variantCount());
        for (int v = 0; v < nv; v++) {
            Run run(e, v);
            Rng rng;
            rng.seed(3);
            std::vector<float> in, out;
            static const double hz[4] = {196.0, 247.0, 294.0, 392.0};
            long n = (long)(SR * 2.f);
            int d = run.core.totalLatency();
            for (long i = 0; i < n; i++) {
                double t = i / SR;
                float x = 0.f;
                for (int k = 0; k < 4; k++) x += 0.9f * (float)std::sin(2.0 * M_PI * hz[k] * t + k);
                float env = (float)std::exp(-8.0 * std::fmod(t, 0.25));
                x += 2.f * env * rng.bi();
                float ol, orr;
                run.tick(x, x, ol, orr);
                if (i > SR * 0.5f) { in.push_back(x); }
                if (i > SR * 0.5f + d) out.push_back(ol);
            }
            double db = 20.0 * std::log10(std::max(1e-9, rms(out)) / rms(in));
            char name[128];
            snprintf(name, sizeof name, "%s/%s level at the defaults, dB", run.core.engine()->name(),
                     run.core.engine()->variantName(v));
            check(name, std::fabs(db) < 6.0, db);
        }
    }
}

static int measure() {
    Core probe;
    for (int e = 0; e < kEngineCount; e++) {
        int nv = std::max(1, probe.engines[e]->variantCount());
        for (int v = 0; v < nv; v++) {
            checkDry(e, v);
            checkSafe(e, v);
            checkSeed(e, v);
        }
    }
    for (int v = 0; v < Wavesets::VARIANTS; v++) {
        checkWavesetsIdentity(v, false);
        checkWavesetsIdentity(v, true);
    }
    checkWavesetsReverse();
    for (int v = 0; v < Header::VARIANTS; v++) checkHeaderRight(v);
    checkSwitch();
    for (int fft = 1024; fft <= 4096; fft *= 2)
        for (int v : {(int)Fold::FOLD, (int)Fold::INVERT}) checkSpectralIdentity(fft, v);
    checkFftSwitch();
    checkFoldInvert();
    checkAccumulate();
    checkReformFractal();
    checkSplinter();
    checkHover();
    checkRingingMethods();
    checkArpeggiate();
    checkSieve();
    checkBlur();
    checkWaver();
    checkImprint();
    checkWaverCv();
    checkPackets();
    checkDejaVu();
    checkBubbler();
    checkPlane();
    checkSelfFm();
    checkLoopHunter();
    checkLevels();
    printf("%s\n", failures ? "FAILED" : "all passed");
    return failures ? 1 : 0;
}

static int cpu() {
    Core probe;
    for (int e = 0; e < kEngineCount; e++) {
        int nv = std::max(1, probe.engines[e]->variantCount());
        for (int v = 0; v < nv; v++) {
            Run run(e, v);
            Source src(NOISE);
            const long n = (long)(SR * 10.f);
            std::vector<float> in(2 * n);
            for (long i = 0; i < n; i++) src.next(in[2 * i], in[2 * i + 1]);
            float sink = 0.f;
            auto t0 = std::chrono::steady_clock::now();
            for (long i = 0; i < n; i++) {
                float ol, orr;
                run.tick(in[2 * i], in[2 * i + 1], ol, orr);
                sink += ol;
            }
            double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
            printf("%-10s %-20s %6.2f%% of one core%s\n", run.core.engine()->name(), run.core.engine()->variantName(v),
                   100.0 * s / 10.0, sink == 1.234f ? " " : "");
        }
    }
    return 0;
}

// --- WAV in and out, enough for listening ---

static bool readWav(const char* path, std::vector<float>& l, std::vector<float>& r, int& rate) {
    FILE* f = fopen(path, "rb");
    if (!f) return false;
    std::vector<unsigned char> d;
    unsigned char buf[65536];
    size_t got;
    while ((got = fread(buf, 1, sizeof buf, f)) > 0) d.insert(d.end(), buf, buf + got);
    fclose(f);
    if (d.size() < 44 || memcmp(d.data(), "RIFF", 4) || memcmp(d.data() + 8, "WAVE", 4)) return false;
    int fmt = 0, ch = 0, bits = 0;
    size_t p = 12;
    while (p + 8 <= d.size()) {
        uint32_t len;
        memcpy(&len, d.data() + p + 4, 4);
        const unsigned char* c = d.data() + p + 8;
        if (!memcmp(d.data() + p, "fmt ", 4)) {
            uint16_t f16;
            memcpy(&f16, c, 2); fmt = f16;
            memcpy(&f16, c + 2, 2); ch = f16;
            uint32_t sr32;
            memcpy(&sr32, c + 4, 4); rate = (int)sr32;
            memcpy(&f16, c + 14, 2); bits = f16;
            if (fmt == 0xfffe) { memcpy(&f16, c + 24, 2); fmt = f16; }
        } else if (!memcmp(d.data() + p, "data", 4)) {
            int bytes = bits / 8;
            size_t frames = std::min((size_t)len, d.size() - p - 8) / (bytes * ch);
            for (size_t i = 0; i < frames; i++) {
                float s[2] = {0.f, 0.f};
                for (int k = 0; k < std::min(ch, 2); k++) {
                    const unsigned char* x = c + (i * ch + k) * bytes;
                    if (fmt == 3 && bits == 32) memcpy(&s[k], x, 4);
                    else if (bits == 16) { int16_t v; memcpy(&v, x, 2); s[k] = v / 32768.f; }
                    else if (bits == 24) { int v = (x[0] << 8) | (x[1] << 16) | (x[2] << 24); s[k] = (v >> 8) / 8388608.f; }
                    else if (bits == 32) { int32_t v; memcpy(&v, x, 4); s[k] = v / 2147483648.f; }
                }
                if (ch == 1) s[1] = s[0];
                l.push_back(s[0]);
                r.push_back(s[1]);
            }
            return true;
        }
        p += 8 + len + (len & 1);
    }
    return false;
}

static void writeWav(const char* path, const std::vector<float>& l, const std::vector<float>& r, int rate) {
    FILE* f = fopen(path, "wb");
    if (!f) return;
    uint32_t n = (uint32_t)l.size(), data = n * 2 * 4, riff = 36 + data, fmtLen = 16, sr = rate, br = rate * 8;
    uint16_t fmt = 3, ch = 2, align = 8, bits = 32;
    fwrite("RIFF", 1, 4, f); fwrite(&riff, 4, 1, f); fwrite("WAVE", 1, 4, f);
    fwrite("fmt ", 1, 4, f); fwrite(&fmtLen, 4, 1, f); fwrite(&fmt, 2, 1, f); fwrite(&ch, 2, 1, f);
    fwrite(&sr, 4, 1, f); fwrite(&br, 4, 1, f); fwrite(&align, 2, 1, f); fwrite(&bits, 2, 1, f);
    fwrite("data", 1, 4, f); fwrite(&data, 4, 1, f);
    for (uint32_t i = 0; i < n; i++) { fwrite(&l[i], 4, 1, f); fwrite(&r[i], 4, 1, f); }
    fclose(f);
}

static int one(int argc, char** argv) {
    if (argc < 11) {
        fprintf(stderr, "one <in.wav> <out.wav> <engine> <variant> <mix> <p1> <p2> <p3> <p4> [linked] [hold] [fft]\n");
        return 2;
    }
    std::vector<float> l, r;
    int rate = 48000;
    if (!readWav(argv[2], l, r, rate)) { fprintf(stderr, "cannot read %s\n", argv[2]); return 2; }
    Core core;
    core.select(isdigit((unsigned char)argv[4][0]) ? atoi(argv[4]) : engineNamed(argv[4]), atoi(argv[5]));
    core.cur = core.want;
    core.ctx.linked = argc > 11 && atoi(argv[11]);
    if (argc > 13) core.setFftSize(atoi(argv[13]));
    core.setSampleRate((float)rate);
    core.reseed(1);
    float k[5] = {(float)atof(argv[7]), (float)atof(argv[8]), (float)atof(argv[9]), (float)atof(argv[10]),
                  (float)atof(argv[6])};
    bool hold = argc > 12 && atoi(argv[12]);
    std::vector<float> ol, orr;
    // input at 5 V for full scale, output back to full scale; a tail to let it ring out
    size_t tail = (size_t)(core.totalLatency() + rate);
    for (size_t i = 0; i < l.size() + tail; i++) {
        float a = i < l.size() ? l[i] * 5.f : 0.f, b = i < l.size() ? r[i] * 5.f : 0.f;
        float x, y;
        core.tick(a, b, k, hold, x, y);
        ol.push_back(x / 5.f);
        orr.push_back(y / 5.f);
    }
    writeWav(argv[3], ol, orr, rate);
    printf("%s / %s -> %s\n", core.engine()->name(), core.engine()->variantName(core.engine()->variant), argv[3]);
    return 0;
}

int main(int argc, char** argv) {
    std::string cmd = argc > 1 ? argv[1] : "measure";
    if (cmd == "measure") return measure();
    if (cmd == "cpu") return cpu();
    if (cmd == "one") return one(argc, argv);
    fprintf(stderr, "farrago_probe measure | cpu | one ...\n");
    return 2;
}
