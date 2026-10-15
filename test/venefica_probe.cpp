// venefica_probe - measurement and audition harness for the venefica engine.
// It drives src/venefica/venefica.hpp directly and needs no Rack.
//
//   ./venefica_probe time      TIME's law, the floor CV cannot push it under
//                              (and the menu's lower one), and an impulse's three taps landing at 0.382,
//                              0.618 and 1 of the delay
//   ./venefica_probe noise     the chip's own noise floor across TIME: it must
//                              rise as the clock falls, steeply below noon
//   ./venefica_probe decay     the level per pass across DECAY: zero repeats
//                              the taps only, full holds and stays bounded
//   ./venefica_probe filter    FILTER and ABSORB on a steady loop: CCW passes
//                              almost nothing, ABSORB at zero passes the lows
//   ./venefica_probe tones     the TONES sweep: no step in level, the centroid
//                              rising from the triangle
//   ./venefica_probe cv        CV OUT centres itself, INTERFERENCE stays +-5 V
//   ./venefica_probe ritus     the envelope: HORA's cycle, FORMA's shapes, the
//                              one-shot, CHAOS's spread, and the normalling
//   ./venefica_probe glass     every family's files are there, the family
//                              across TIME, a setting's symbol kept and
//                              returned to, no flicker at a bin's edge,
//                              casts, the dwell
//   ./venefica_probe menu      the two menu options: tracking chip filters leave
//                              the short end alone and quiet the long end;
//                              terra parallel cannot make the loop run away
//   ./venefica_probe fuzz      random controls and CV: finite, under 10 V
//   ./venefica_probe cpu       ns per sample at the shortest TIME, and with
//                              the menu's short delays at their floor
//   ./venefica_probe wav <dir> scenes to listen to
//
// Every command but `cpu` and `wav` exits nonzero on a failed check.

#include "../src/venefica/venefica.hpp"
#include "../src/venefica/glass.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>
#include <vector>

using namespace venefica;

static const float SR = 48000.f;
static int failures = 0;

static void check(bool ok, const char* what) {
    if (!ok) {
        failures++;
        printf("  FAIL %s\n", what);
    }
}

static float dB(float x) { return 20.f * std::log10(std::max(x, 1e-9f)); }

// The experiment alone: no tones, all wet.
static Controls effectOnly() {
    Controls c;
    c.constant = 0.f;           // the tones shut
    c.ignisOnInput = false;     // and the input with them otherwise
    c.blend = 1.f;
    c.decay = 0.f;
    c.filter = 1.f;
    c.absorb = 0.f;
    return c;
}

static float rms(const std::vector<float>& v, size_t from = 0, size_t to = 0) {
    if (!to) to = v.size();
    double s = 0.0;
    for (size_t i = from; i < to; i++) s += double(v[i]) * v[i];
    return (float)std::sqrt(s / double(std::max<size_t>(1, to - from)));
}

// ------------------------------------------------------------------ time

static int cmdTime() {
    printf("TIME law\n");
    const float knobs[] = {0.f, 0.25f, 0.5f, 0.75f, 1.f};
    for (float k : knobs) {
        float s = timeSeconds(k);
        printf("  knob %.2f  %8.1f ms  bit rate %8.0f Hz\n", k, s * 1000.f, kRamBits / s);
    }
    check(std::fabs(timeSeconds(0.f) - kTimeShort) < 1e-5f, "CCW is the shortest");
    check(std::fabs(timeSeconds(1.f) - kTimeLong) < 1e-3f, "CW is the longest");
    check(std::fabs(timeKnob(timeSeconds(0.3f)) - 0.3f) < 1e-4f, "timeKnob inverts timeSeconds");

    {
        // everything pushing the clock up at once: it stops at the knob's end,
        // since the chip costs a tick per bit
        Engine e;
        e.setSampleRate(SR);
        Controls c = effectOnly();
        c.time = 0.f;
        c.timeFine = -1.f;
        c.timeAtv = -1.f;
        c.timeCv = 10.f;
        c.patched[DEST_TIME] = true;
        c.timeMod = 1.f;
        float shortest = 1e9f;
        for (int i = 0; i < 4800; i++) {
            c.timeModIn = 5.f * std::sin(i * 0.3f);
            c.timeModPatched = true;
            e.process(c, 0.f);
            shortest = std::min(shortest, e.probe.seconds);
        }
        printf("  every CV pushing short: %.1f ms\n", shortest * 1000.f);
        check(shortest >= kTimeShort - 1e-6f, "nothing pushes the delay below the knob's own end");
        // the menu's short delays: the same CV, down to the lower floor
        Engine s;
        s.setSampleRate(SR);
        c.shortDelays = true;
        float shorter = 1e9f;
        for (int i = 0; i < 4800; i++) {
            c.timeModIn = 5.f * std::sin(i * 0.3f);
            s.process(c, 0.f);
            shorter = std::min(shorter, s.probe.seconds);
        }
        printf("  with the short delays: %.1f ms\n", shorter * 1000.f);
        check(std::fabs(shorter - kTimeShortest) < 1e-6f, "the short delays reach their own floor, and no further");
    }
    printf("taps: an impulse at TIME 0.5\n");
    Engine e;
    e.setSampleRate(SR);
    Controls c = effectOnly();
    c.time = 0.5f;
    float T = timeSeconds(c.time);
    int n = (int)(1.2f * T * SR);
    std::vector<float> y(n);
    for (int i = 0; i < n; i++) {
        float in = (i < 48) ? 4.f : 0.f;   // a 1 ms pulse
        y[i] = e.process(c, in).out;
    }
    // the loudest point in each window around the expected tap
    const float shares[3] = {kTapShort, kTapMid, 1.f};
    for (float sh : shares) {
        int lo = (int)((sh - 0.08f) * T * SR), hi = (int)((sh + 0.08f) * T * SR);
        int at = lo;
        for (int i = lo; i < hi && i < n; i++)
            if (std::fabs(y[i]) > std::fabs(y[at])) at = i;
        float t = at / SR;
        printf("  tap %.3f  expected %7.1f ms  found %7.1f ms  peak %5.2f V\n", sh,
               sh * T * 1000.f, t * 1000.f, std::fabs(y[at]));
        check(std::fabs(t - sh * T) < 0.003f + 0.01f * T, "a tap lands where its share of the ring puts it");
        check(std::fabs(y[at]) > 0.2f, "a tap is heard");
    }
    return failures ? 1 : 0;
}

// ----------------------------------------------------------------- noise

// What the experiment puts out on its own, with silence in and no feedback:
// the modulator's idle noise, which is what falls in the band as the bit
// rate drops.
static float noiseFloor(float knob, float decay = 0.f) {
    Engine e;
    e.setSampleRate(SR);
    Controls c = effectOnly();
    c.time = knob;
    c.decay = decay;
    // a quiet sine keeps the modulator out of its idle pattern, as a signal does
    int n = (int)(SR * 3.f) + (int)(timeSeconds(knob) * SR);
    std::vector<float> y(n);
    for (int i = 0; i < n; i++) {
        float in = 0.05f * std::sin(2.f * kPi * 220.f * i / SR);
        y[i] = e.process(c, in).out;
    }
    // drop the dry-free first pass; what is left is the signal plus noise,
    // and the sine's share is known, so take the residual around it
    size_t from = (size_t)(timeSeconds(knob) * SR * 1.2f);
    // remove the 220 Hz by projecting it out over the window
    double sc = 0.0, cc = 0.0, ss = 0.0, cs = 0.0;
    for (size_t i = from; i < y.size(); i++) {
        double ph = 2.0 * 3.14159265358979 * 220.0 * i / SR;
        sc += y[i] * std::sin(ph);
        cs += y[i] * std::cos(ph);
        ss += std::sin(ph) * std::sin(ph);
        cc += std::cos(ph) * std::cos(ph);
    }
    double as = sc / ss, ac = cs / cc;
    double r = 0.0;
    for (size_t i = from; i < y.size(); i++) {
        double ph = 2.0 * 3.14159265358979 * 220.0 * i / SR;
        double d = y[i] - as * std::sin(ph) - ac * std::cos(ph);
        r += d * d;
    }
    return (float)std::sqrt(r / double(y.size() - from));
}

static int cmdNoise() {
    printf("noise floor across TIME (50 mV sine in, residual around it)\n");
    const float knobs[] = {0.f, 0.125f, 0.25f, 0.375f, 0.5f, 0.625f, 0.75f, 0.875f, 1.f};
    float prev = -200.f, at75 = 0.f, at50 = 0.f, at0 = 0.f;
    bool rising = true;
    for (float k : knobs) {
        float d = dB(noiseFloor(k) / kFullScale);
        printf("  knob %.3f  %7.1f ms  %6.1f dBFS\n", k, timeSeconds(k) * 1000.f, d);
        if (d < prev - 1.f) rising = false;
        prev = d;
        if (k == 0.75f) at75 = d;
        if (k == 0.5f) at50 = d;
        if (k == 0.f) at0 = d;
    }
    check(rising, "the floor rises as the clock falls");
    check(at75 - at50 > 6.f, "three quarters of the knob is well above noon");
    check(at75 - at0 > 20.f, "three quarters of the knob is far noisier than the shortest time");
    float fed = dB(noiseFloor(0.75f, 0.85f) / kFullScale);
    printf("  knob 0.750 with DECAY 0.85: %6.1f dBFS\n", fed);
    return failures ? 1 : 0;
}

// ----------------------------------------------------------------- decay

// The RMS of each pass of a burst, filter open. The taps smear a burst into
// a cloud within a few passes, so it is the energy per pass that says
// whether the loop holds, not a peak.
static std::vector<float> passes(float decay, int count, float knob = 0.25f) {
    Engine e;
    e.setSampleRate(SR);
    Controls c = effectOnly();
    c.time = knob;
    c.decay = decay;
    float T = timeSeconds(knob);
    int per = (int)(T * SR);
    std::vector<double> sums(count, 0.0);
    for (int i = 0; i < per * (count + 1); i++) {
        // a burst of a 440 Hz sine, 20 ms, so the chip's filters pass it
        float in = (i < (int)(0.02f * SR)) ? 3.f * std::sin(2.f * kPi * 440.f * i / SR) : 0.f;
        (void)0;
        float y = e.process(c, in).out;
        int pass = i / per - 1;
        if (pass >= 0 && pass < count) sums[pass] += double(y) * y;
    }
    std::vector<float> r(count);
    for (int k = 0; k < count; k++) r[k] = (float)std::sqrt(sums[k] / per);
    return r;
}

static int cmdDecay() {
    printf("level per pass (RMS, V), TIME 0.25, FILTER open, ABSORB 0\n");
    const float ds[] = {0.f, 0.25f, 0.5f, 0.75f, 1.f};
    for (float d : ds) {
        std::vector<float> p = passes(d, 12);
        printf("  DECAY %.2f  gain %.3f :", d, decayGain(d));
        for (float v : p) printf(" %5.2f", v);
        printf("\n");
        if (d == 0.f) check(p[2] < 0.1f * p[0], "DECAY 0 is gone after the taps");
        if (d == 1.f) {
            check(p[11] > 0.5f * p[0], "DECAY full holds");
            check(p[11] < 10.f, "and stays bounded");
        }
    }
    std::vector<float> longp = passes(1.f, 40, 0.1f);
    float mx = 0.f;
    for (float v : longp) mx = std::max(mx, v);
    printf("  DECAY 1, 40 passes at TIME 0.1: last %.2f V, loudest %.2f V\n", longp.back(), mx);
    check(mx < 10.f, "forty passes at full DECAY stay under 10 V");
    check(longp.back() > 0.3f, "and are still sounding");
    return failures ? 1 : 0;
}

// ---------------------------------------------------------------- filter

// The wet level of a steady sine, one pass, for FILTER and ABSORB.
static float wetLevel(float hz, float filter, float absorb) {
    Engine e;
    e.setSampleRate(SR);
    Controls c = effectOnly();
    c.time = 0.f;
    c.filter = filter;
    c.absorb = absorb;
    int n = (int)(SR * 0.6f);
    std::vector<float> y(n);
    for (int i = 0; i < n; i++) y[i] = e.process(c, 1.f * std::sin(2.f * kPi * hz * i / SR)).out;
    return rms(y, n / 2);
}

static int cmdFilter() {
    printf("wet level of a 1 V sine, one pass (dB re FILTER open, ABSORB 0)\n");
    const float freqs[] = {60.f, 250.f, 1000.f, 4000.f};
    for (float hz : freqs) {
        float ref = wetLevel(hz, 1.f, 0.f);
        printf("  %5.0f Hz  ref %5.2f V |", hz, ref);
        const float fs[] = {0.f, 0.25f, 0.5f, 0.75f};
        for (float f : fs) printf("  F%.2f %6.1f", f, dB(wetLevel(hz, f, 0.f) / ref));
        const float as[] = {0.25f, 0.5f, 0.75f, 1.f};
        for (float a : as) printf("  A%.2f %6.1f", a, dB(wetLevel(hz, 1.f, a) / ref));
        printf("\n");
        if (hz >= 250.f) check(dB(wetLevel(hz, 0.f, 0.f) / ref) < -30.f, "FILTER CCW passes almost nothing");
        if (hz == 60.f) check(dB(wetLevel(hz, 1.f, 1.f) / ref) < -30.f, "ABSORB full takes the lows");
    }
    // the peak at the high-pass corner: a band with both up
    float corner = absorbHz(0.6f);
    float peak = dB(wetLevel(corner, 1.f, 0.6f) / wetLevel(corner, 1.f, 0.f));
    printf("  ABSORB 0.6 at its own corner (%.0f Hz): %+5.1f dB\n", corner, peak);
    check(peak > 2.f, "ABSORB peaks at its corner");
    return failures ? 1 : 0;
}

// ----------------------------------------------------------------- tones

static float centroid(const std::vector<float>& y, float sr) {
    // a plain DFT over a window, bins to 12 kHz
    size_t n = std::min<size_t>(y.size(), 4096);
    double num = 0.0, den = 0.0;
    for (size_t k = 1; k < n / 2; k++) {
        float f = k * sr / n;
        if (f > 12000.f) break;
        double re = 0.0, im = 0.0;
        for (size_t i = 0; i < n; i++) {
            double w = 0.5 - 0.5 * std::cos(2.0 * 3.14159265358979 * i / n);
            double ph = 2.0 * 3.14159265358979 * k * i / n;
            re += w * y[i] * std::cos(ph);
            im -= w * y[i] * std::sin(ph);
        }
        double m = std::sqrt(re * re + im * im);
        num += m * f;
        den += m;
    }
    return den > 0.0 ? float(num / den) : 0.f;
}

static int cmdTones() {
    printf("TONES sweep at 110 Hz: level and centroid, dry only\n");
    float prevDb = 0.f, worst = 0.f, firstC = 0.f, maxC = 0.f;
    for (int s = 0; s <= 30; s++) {
        Engine e;
        e.setSampleRate(SR);
        Controls c;
        c.tonic = tonicKnob(110.f);
        c.tones = s / 30.f;
        c.constant = 1.f;
        c.blend = 0.f;
        int n = (int)(SR * 0.3f);
        std::vector<float> y(n);
        for (int i = 0; i < n; i++) y[i] = e.process(c, 0.f).out;
        std::vector<float> tail(y.begin() + n / 2, y.end());
        float r = dB(rms(tail) / kFullScale);
        float ce = centroid(tail, SR);
        if (s == 0) firstC = ce;
        maxC = std::max(maxC, ce);
        if (s % 3 == 0) printf("  TONES %.2f  %6.1f dBFS  centroid %6.0f Hz\n", c.tones, r, ce);
        if (s > 0) worst = std::max(worst, std::fabs(r - prevDb));
        prevDb = r;
    }
    printf("  largest level step between 1/30ths: %.2f dB\n", worst);
    check(worst < 2.f, "no step in level across TONES");
    check(maxC > 3.f * firstC, "the shapes brighten away from the triangle");
    return failures ? 1 : 0;
}

// -------------------------------------------------------------------- cv

static int cmdCv() {
    printf("CV OUT and INTERFERENCE on a moving patch (low TONIC, SUB into TIME MOD, 10 s)\n");
    Engine e;
    e.setSampleRate(SR);
    Controls c;
    c.tonic = 0.15f;
    c.timeMod = 0.2f;
    c.decay = 0.7f;
    int n = (int)(SR * 10.f);
    double mean = 0.0;
    float cvMax = 0.f, inMax = 0.f, inMin = 0.f;
    int flips = 0;
    float prevI = 0.f;
    int from = (int)(SR * 2.f);
    for (int i = 0; i < n; i++) {
        Output o = e.process(c, 0.f);
        if (i < from) continue;
        mean += o.cv;
        cvMax = std::max(cvMax, std::fabs(o.cv));
        inMax = std::max(inMax, o.interference);
        inMin = std::min(inMin, o.interference);
        if ((o.interference > 0.f) != (prevI > 0.f)) flips++;
        prevI = o.interference;
    }
    mean /= double(n - from);
    printf("  CV OUT mean %+.3f V, peak %.2f V\n", mean, cvMax);
    printf("  INTERFERENCE %+.2f .. %+.2f V, %d sign changes in 8 s\n", inMin, inMax, flips);
    check(flips > 8 && flips < 8 * 200, "INTERFERENCE switches, at a control rate");
    check(cvMax > 2.f, "CV OUT moves with the loop");
    check(std::fabs(mean) < 0.5, "CV OUT centres itself");
    check(cvMax <= 5.f, "CV OUT is within 5 V");
    check(inMax <= 5.f && inMin >= -5.f, "INTERFERENCE is within 5 V");
    check(inMax > 3.f && inMin < -3.f, "INTERFERENCE swings both ways");
    return failures ? 1 : 0;
}

// ----------------------------------------------------------------- ritus

static int cmdRitus() {
    printf("HORA: cycles counted over 20 s, CHAOS 0\n");
    const float horas[] = {0.1f, 0.4f, 0.6f};
    for (float h : horas) {
        Engine e;
        e.setSampleRate(SR);
        Controls c = effectOnly();
        c.hora = h;
        c.loop = true;
        int casts = 0;
        int n = (int)(SR * 20.f);
        for (int i = 0; i < n; i++) casts += e.process(c, 0.f).cast;
        float want = 20.f / horaSeconds(h);
        printf("  HORA %.2f (%7.3f s): %d casts, expected %.1f\n", h, horaSeconds(h), casts, want);
        check(std::fabs(casts - want) <= 1.f + 0.01f * want, "a looping ritus casts once per HORA");
    }

    printf("FORMA: where one cycle peaks, and its value a quarter in\n");
    const float formas[] = {-1.f, -0.5f, 0.f, 0.5f, 1.f};
    for (float fo : formas) {
        float peakAt = 0.f, peak = -1.f;
        for (int i = 0; i <= 1000; i++) {
            float y = ritusShape(i / 1000.f, fo);
            if (y > peak + 1e-6f) { peak = y; peakAt = i / 1000.f; }
        }
        float q = ritusShape(0.25f, fo);
        printf("  FORMA %+.1f: peak %.2f at %.3f, at 0.25 %.3f\n", fo, peak, peakAt, q);
        check(std::fabs(peak - 1.f) < 0.01f, "every shape reaches the top");
        check(std::fabs(peakAt - 0.5f * (1.f + fo)) < 0.01f, "the rise's share follows FORMA");
        if (fo == 0.f) check(std::fabs(q - 0.5f) < 0.01f, "the centre is a straight line");
    }
    check(ritusShape(0.5f, -1.f) < 0.2f, "a strike falls fast, concave");
    check(ritusShape(0.5f, 1.f) < 0.2f, "a swell rises slowly, convex");

    printf("once: idle until INVOCA, one cycle, then silent\n");
    {
        Engine e;
        e.setSampleRate(SR);
        Controls c = effectOnly();
        c.loop = false;
        c.hora = horaKnob(0.5f);
        float before = 0.f, during = 0.f, after = 0.f;
        int casts = 0;
        for (int i = 0; i < (int)(SR * 2.f); i++) {
            c.invoca = i == (int)(SR * 0.5f);
            Output o = e.process(c, 0.f);
            casts += o.cast;
            float t = i / SR;
            if (t < 0.5f) before = std::max(before, o.ritus);
            else if (t < 1.f) during = std::max(during, o.ritus);
            else after = std::max(after, o.ritus);
        }
        printf("  before %.2f V, during %.2f V, after %.2f V, %d casts\n", before, during, after, casts);
        check(before == 0.f && after < 0.05f, "a one-shot is silent outside its cycle");
        check(during > 7.9f, "and reaches VIS");
        check(casts == 1, "and casts once");
    }

    printf("CHAOS 1: cycle lengths and offsets, 400 cycles at HORA 0.1\n");
    {
        Ritus r;
        double s = 0.0, s2 = 0.0;
        float lo = 1e9f, hi = 0.f, off = 0.f;
        for (int i = 0; i < 400; i++) {
            r.draw(0.1f, 0.f, 1.f);
            double l = std::log2(r.seconds / horaSeconds(0.1f));
            s += l;
            s2 += l * l;
            lo = std::min(lo, (float)l);
            hi = std::max(hi, (float)l);
            off = std::max(off, std::fabs(r.offsetTarget[0]));
        }
        double sd = std::sqrt(s2 / 400 - (s / 400) * (s / 400));
        printf("  length: %+.2f .. %+.2f oct, sd %.2f oct; largest offset %.2f V\n", lo, hi, sd, off);
        check(sd > 0.5 && lo >= -kChaosOct - 1e-3f && hi <= kChaosOct + 1e-3f, "CHAOS spreads the length within its range");
        check(off > 4.f && off <= kChaosVolts, "and offsets each destination up to 5 V");
    }

    printf("normalling: TONES' attenuverter reads the ritus with its jack empty\n");
    for (int patched = 0; patched < 2; patched++) {
        Engine e;
        e.setSampleRate(SR);
        Controls c;
        c.tones = 0.f;
        c.tonesAtv = 1.f;
        c.hora = horaKnob(0.1f);
        c.loop = true;
        c.patched[DEST_TONES] = patched;
        float lo = 1.f, hi = 0.f;
        for (int i = 0; i < (int)(SR * 0.5f); i++) {
            e.process(c, 0.f);
            lo = std::min(lo, e.state.tones);
            hi = std::max(hi, e.state.tones);
        }
        printf("  %s: TONES %.2f .. %.2f\n", patched ? "patched at 0 V" : "empty", lo, hi);
        if (patched) check(hi - lo < 1e-4f, "a cable breaks the normal");
        else check(hi - lo > 0.7f, "the ritus moves TONES");
    }
    return failures ? 1 : 0;
}

// ----------------------------------------------------------------- glass

static int cmdGlass() {
    printf("the files: res/venefica/<family>.svgs, one SVG a line, as many as the code expects\n");
    for (int f = 0; f < glass::FAMILIES; f++) {
        char path[256];
        snprintf(path, sizeof path, "../res/venefica/%s.svgs", glass::kFamilyDir[f]);
        FILE* fp = fopen(path, "r");
        int n = 0, whole = 0;
        if (fp) {
            std::string line;
            for (int ch; (ch = fgetc(fp)) != EOF;) {
                if (ch != '\n') {
                    line += (char)ch;
                    continue;
                }
                if (line.empty()) continue;
                n++;
                // a whole document with a path in it
                if (line.rfind("<svg", 0) == 0 && line.find("<path") != std::string::npos &&
                    line.size() >= 6 && line.compare(line.size() - 6, 6, "</svg>") == 0)
                    whole++;
                line.clear();
            }
            fclose(fp);
        }
        printf("  %-12s %3d symbols, %3d expected\n", glass::kFamilyDir[f], n, glass::kFamilySize[f]);
        check(n == glass::kFamilySize[f], "every family has exactly its symbols");
        check(whole == n, "every line is a whole SVG with a path");
    }

    printf("the family across TIME\n");
    const float dims[glass::kStateDims] = {0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f};
    int prevFam = -1;
    bool ordered = true;
    for (int i = 0; i <= 20; i++) {
        glass::Chooser g;
        g.update(i / 20.f, dims, false, 0.f);
        if (i % 4 == 0) printf("  TIME %.2f: %s\n", i / 20.f, glass::kFamilyName[g.shown.family]);
        if (g.shown.family < prevFam) ordered = false;
        prevFam = g.shown.family;
    }
    check(ordered, "the families go from the heavens to the Goetia as TIME lengthens");

    printf("a setting keeps its symbol, and a return brings it back\n");
    {
        glass::Chooser g;
        g.update(0.6f, dims, false, 0.f);
        glass::Symbol first = g.shown;
        float other[glass::kStateDims] = {0.9f, 0.1f, 0.5f, 0.5f, 0.5f, 0.5f};
        for (int i = 0; i < 100; i++) g.update(0.6f, other, false, 0.1f);   // 10 s: past any hold
        glass::Symbol moved = g.shown;
        for (int i = 0; i < 100; i++) g.update(0.6f, dims, false, 0.1f);
        glass::Chooser fresh;
        fresh.update(0.6f, dims, false, 0.f);
        printf("  first %u, moved %u, back %u, a fresh chooser %u\n", first.index, moved.index,
               g.shown.index, fresh.shown.index);
        check(g.shown == first && fresh.shown == first, "the same state shows the same symbol");
        check(moved != first, "a different state shows another");
    }

    printf("no flicker at a bin's edge\n");
    {
        glass::Chooser g;
        float edge[glass::kStateDims] = {0.5f, 1.f / 3.f, 0.5f, 0.5f, 0.5f, 0.5f};   // TONES on a bin edge
        int changes = 0;
        std::mt19937 rng(3);
        std::uniform_real_distribution<float> jit(-0.01f, 0.01f);
        for (int i = 0; i < 2000; i++) {
            float d[glass::kStateDims];
            for (int k = 0; k < glass::kStateDims; k++) d[k] = edge[k] + jit(rng);
            changes += g.update(0.6f + jit(rng), d, false, 0.001f);
        }
        printf("  2000 updates with +-0.01 of noise on an edge: %d changes\n", changes);
        check(changes == 1, "hysteresis holds a symbol against noise");
    }

    printf("casts, and the dwell\n");
    {
        glass::Chooser g;
        g.update(0.6f, dims, false, 0.f);
        glass::Symbol a = g.shown;
        g.update(0.6f, dims, true, 10.f);   // 10 s: past any hold
        check(g.shown != a, "a cast shows a new symbol for the same state");
        float other[glass::kStateDims] = {0.9f, 0.1f, 0.5f, 0.5f, 0.5f, 0.5f};
        g.update(0.6f, other, false, 10.f);
        g.update(0.6f, dims, false, 10.f);
        check(g.shown == a, "moving away and back undoes the casts");
        int changes = 0;
        for (int i = 0; i < 1000; i++) changes += g.update(0.6f, dims, true, 0.001f);
        printf("  a cast every ms for 1 s: %d changes (dwell %.2f s)\n", changes, glass::kDwell);
        check(changes <= (int)(1.f / glass::kDwell) + 1, "no faster than the dwell");
    }

    printf("mercurius and fluxus at full: the tonic and time the glass reads stay put\n");
    {
        Engine e;
        e.setSampleRate(SR);
        Controls c;
        c.tonicMod = 1.f;
        c.timeMod = 1.f;
        c.decay = 0.8f;
        float tlo = 1.f, thi = 0.f, slo = 1.f, shi = 0.f;
        for (int i = 0; i < (int)(SR * 3.f); i++) {
            e.process(c, 0.f);
            if (i < (int)SR) continue;
            tlo = std::min(tlo, e.state.tonic);
            thi = std::max(thi, e.state.tonic);
            slo = std::min(slo, e.state.time);
            shi = std::max(shi, e.state.time);
        }
        printf("  tonic %.4f .. %.4f, time %.4f .. %.4f (of their travel)\n", tlo, thi, slo, shi);
        check(thi - tlo < 1e-4f && shi - slo < 1e-4f, "mercurius's and fluxus's audio-rate pushes do not move the glass");
    }

    printf("the holds: a cast every 10 ms for 10 minutes, the time between changes\n");
    {
        glass::Chooser g;
        g.update(0.6f, dims, false, 0.f);
        std::vector<float> holds;
        float since = 0.f;
        for (int i = 0; i < 60000; i++) {
            since += 0.01f;
            if (g.update(0.6f, dims, true, 0.01f)) {
                holds.push_back(since);
                since = 0.f;
            }
        }
        std::sort(holds.begin(), holds.end());
        size_t n = holds.size();
        int under1 = 0, over2 = 0;
        for (float h : holds) {
            under1 += h < 1.f;
            over2 += h > 2.f;
        }
        printf("  %zu changes: shortest %.2f s, median %.2f s, longest %.2f s; %d%% under 1 s, %d%% over 2 s\n", n,
               holds.front(), holds[n / 2], holds.back(), int(100 * under1 / n), int(100 * over2 / n));
        check(holds.front() >= glass::kDwell - 0.011f, "never sooner than the dwell");
        check(holds.back() <= glass::kDwell * std::exp2(glass::kHoldOctaves) + 0.011f, "never longer than the longest hold");
        check(under1 * 5 > (int)n && over2 * 10 > (int)n, "sometimes quick, sometimes a long stay");
    }
    return failures ? 1 : 0;
}

// ------------------------------------------------------------------ menu

// The noise floor as in cmdNoise, with the chip's filters fixed or tracking.
static float floorWith(float knob, bool tracking) {
    Engine e;
    e.setSampleRate(SR);
    Controls c = effectOnly();
    c.time = knob;
    c.chipTracking = tracking;
    int n = (int)(SR * 3.f) + (int)(timeSeconds(knob) * SR);
    size_t from = (size_t)(timeSeconds(knob) * SR * 1.2f);
    double r = 0.0;
    for (int i = 0; i < n; i++) {
        float y = e.process(c, 0.05f * std::sin(2.f * kPi * 220.f * i / SR)).out;
        // the 220 Hz goes through at about unity; what is left is the floor
        float d = y - 0.f;
        if ((size_t)i >= from) r += double(d) * d;
    }
    return (float)std::sqrt(r / double(n - from));
}

// The loop's RMS over the last 2 s of 6, after a burst, terra in the loop or
// parallel: does it ring on its own?
static float tailWith(float absorb, bool parallel) {
    Engine e;
    e.setSampleRate(SR);
    Controls c = effectOnly();
    c.time = 0.5f;
    c.decay = 0.8f;
    c.filter = 0.6f;
    c.absorb = absorb;
    c.absorbParallel = parallel;
    double r = 0.0;
    int n = (int)(SR * 6.f), from = (int)(SR * 4.f);
    for (int i = 0; i < n; i++) {
        float in = i < (int)(0.05f * SR) ? 3.f * std::sin(2.f * kPi * 330.f * i / SR) : 0.f;
        float y = e.process(c, in).out;
        if (i >= from) r += double(y) * y;
    }
    return (float)std::sqrt(r / double(n - from));
}

// The dry path's level and brightness (the RMS of the first difference over
// the RMS, as a frequency: a sine reads as its own pitch), a bright shape at
// 220 Hz, nothing fed back. blend 0 hears the dry alone, 1 the wet alone.
struct Colour { float rms, hz; };
static Colour dryColour(bool filtered, float separatio, float blend) {
    Engine e;
    e.setSampleRate(SR);
    Controls c;
    c.tonic = tonicKnob(220.f);
    c.tones = 0.6f;
    c.decay = 0.f;
    c.time = 0.f;
    c.filter = separatio;
    c.blend = blend;
    c.filterDry = filtered;
    double r = 0.0, d = 0.0;
    float prev = 0.f;
    int n = (int)(SR * 1.f);
    for (int i = 0; i < n; i++) {
        float o = e.process(c, 0.f).out;
        if (i >= n / 2) { r += o * o; d += (o - prev) * (o - prev); }
        prev = o;
    }
    return {(float)std::sqrt(r / (n - n / 2)), SR / (2.f * kPi) * (float)std::sqrt(d / r)};
}

// Daemon at the defaults, half wet: how much of the time the source is cut
// (ignis's level under 0.05 over 10 ms) and how often it drops out.
struct Cuts { float share, perSecond; };
static Cuts daemonCuts(float daemon, bool gate) {
    Engine e;
    e.setSampleRate(SR);
    Controls c;
    c.blend = 0.5f;
    c.interf = daemon;
    c.daemonGate = gate;
    int win = (int)(SR * 0.01f), n = (int)(SR * 10.f), wins = 0, cut = 0, drops = 0;
    double a = 0.0;
    bool was = false;
    for (int i = 0; i < n; i++) {
        e.process(c, 0.f);
        if (i < n / 2) continue;
        a += e.probe.act;
        if ((i + 1) % win == 0) {
            bool q = a / win < 0.05f;
            wins++;
            if (q) cut++;
            if (q && !was) drops++;
            was = q;
            a = 0.0;
        }
    }
    return {float(cut) / wins, drops / 5.f};
}

static int cmdMenu() {
    printf("chip filters, fixed and tracking: the level with a 50 mV sine in, no feedback\n");
    const float knobs[] = {0.f, 0.5f, 0.75f, 0.8333f};
    for (float k : knobs) {
        float fx = floorWith(k, false), tr = floorWith(k, true);
        printf("  %7.1f ms: fixed %6.1f dBFS, tracking %6.1f dBFS\n", timeSeconds(k) * 1000.f,
               dB(fx / kFullScale), dB(tr / kFullScale));
        if (k == 0.f) check(std::fabs(dB(fx) - dB(tr)) < 0.1f, "tracking leaves the short end alone");
        if (k == 0.8333f) check(dB(fx) - dB(tr) > 6.f, "tracking quiets the long end");
    }
    printf("terra in the loop and parallel: what still rings 4 s after a burst\n");
    const float ab[] = {0.f, 0.3f, 0.55f, 0.8f};
    for (float a : ab) {
        float in = tailWith(a, false), par = tailWith(a, true);
        printf("  terra %.2f: in the loop %5.2f V, parallel %5.2f V\n", a, in, par);
        check(par < 0.5f, "parallel, terra cannot make the loop ring on its own");
    }
    check(tailWith(0.55f, false) > 1.f, "in the loop, terra's peak can (as built)");
    printf("prima, when patched: vox with a silent cable in prima, ignis at noon\n");
    const char* names[] = {"mixed, unpatched", "mixed, patched", "replaces, unpatched", "replaces, patched",
                           "ignis at zero"};
    float floor = 0.f;
    for (int k = 4; k >= 0; k--) {
        Engine e;
        Controls c;
        c.inputReplaces = k == 2 || k == 3;
        c.inputPatched = k == 1 || k == 3;
        if (k == 4) c.constant = 0.f;
        double r = 0.0;
        int n = (int)(SR * 2.f);
        for (int i = 0; i < n; i++) {
            float o = e.process(c, 0.f).out;
            if (i >= n / 2) r += o * o;
        }
        float rms = (float)std::sqrt(r / (n - n / 2));
        printf("  %-20s %6.1f dBFS\n", names[k], dB(rms / kFullScale));
        if (k == 4) floor = rms;     // the chip's own noise, nothing in it
        else if (k == 3) check(std::fabs(dB(rms) - dB(floor)) < 1.f, "replacing, only the chip's noise is left");
        else check(rms > 0.1f, "otherwise the tones play");
    }
    printf("dry path, a bright shape at 220 Hz: level and brightness, dry alone and wet alone\n");
    Colour wet = dryColour(false, 0.75f, 1.f);
    Colour raw = dryColour(false, 0.75f, 0.f), fil = dryColour(true, 0.75f, 0.f);
    printf("  wet                     %6.1f dBFS, %6.0f Hz\n", dB(wet.rms / kFullScale), wet.hz);
    printf("  dry, unfiltered         %6.1f dBFS, %6.0f Hz\n", dB(raw.rms / kFullScale), raw.hz);
    printf("  dry, filtered           %6.1f dBFS, %6.0f Hz\n", dB(fil.rms / kFullScale), fil.hz);
    check(std::fabs(std::log2(fil.hz / wet.hz)) < 0.5f * std::fabs(std::log2(raw.hz / wet.hz)),
          "filtered, the dry is nearer the wet's colour");
    Colour rawLow = dryColour(false, 0.3f, 0.f), filLow = dryColour(true, 0.3f, 0.f);
    printf("  separatio 0.3 (about 200 Hz): unfiltered %6.0f Hz, filtered %6.0f Hz\n", rawLow.hz, filLow.hz);
    check(std::fabs(dB(rawLow.rms) - dB(raw.rms)) < 0.1f && std::fabs(rawLow.hz - raw.hz) < 1.f,
          "unfiltered, separatio leaves the dry alone");
    check(filLow.hz < 0.5f * fil.hz, "filtered, separatio darkens the dry too");
    printf("ignis on prima: a sine in, ignis down, its trimpot full, the ritus looping; vox all dry\n");
    for (int on = 1; on >= 0; on--) {
        Engine e;
        e.setSampleRate(SR);
        Controls c;
        c.inputPatched = true;
        c.ignisOnInput = on;
        c.constant = 0.f;
        c.actAtv = 1.f;
        c.loop = true;
        c.hora = 0.4f;
        c.blend = 0.f;
        float lo = 1e9f, hi = 0.f;
        double r = 0.0;
        int win = (int)(SR * 0.02f), n = (int)(SR * 4.f);
        for (int i = 0; i < n; i++) {
            float o = e.process(c, 2.f * std::sin(2.f * kPi * 220.f * i / SR)).out;
            r += o * o;
            if ((i + 1) % win == 0) {
                float w = (float)std::sqrt(r / win);
                if (i > n / 4) { lo = std::min(lo, w); hi = std::max(hi, w); }
                r = 0.0;
            }
        }
        printf("  %-22s 20 ms RMS %5.2f .. %5.2f V\n", on ? "ignis is prima's VCA" : "tones only", lo, hi);
        if (on) check(hi > 0.5f && lo < 0.25f * hi, "the ritus opens and closes the input through ignis");
        else check(hi - lo < 0.05f * hi, "on the tones only, the input stays put");
    }
    printf("daemon, the defaults half wet: the share of 10 ms the source is cut, and dropouts a second\n");
    for (int gate = 0; gate < 2; gate++)
        for (float d : {0.f, 0.3f, 0.6f, 1.f}) {
            Cuts k = daemonCuts(d, gate);
            printf("  %-5s daemon %.1f: cut %5.1f%%, %5.1f dropouts/s\n", gate ? "gate" : "cuts", d, 100.f * k.share,
                   k.perSecond);
            if (d == 0.f) check(k.share == 0.f, "daemon at zero cuts nothing");
            if (d == 0.6f && !gate) check(k.perSecond > 5.f && k.share < 0.5f, "cuts: short and frequent");
            if (d == 0.6f && gate) check(k.perSecond > 0.3f && k.share < 0.95f, "gate: drops out and opens again");
        }
    return failures ? 1 : 0;
}

// ------------------------------------------------------------------ fuzz

static int cmdFuzz() {
    printf("fuzz: 200 random settings, 0.25 s each\n");
    std::mt19937 rng(7);
    std::uniform_real_distribution<float> u(0.f, 1.f), b(-1.f, 1.f), v(-10.f, 10.f);
    float worst = 0.f;
    bool finite = true;
    for (int k = 0; k < 200; k++) {
        Engine e;
        e.setSampleRate(k % 3 == 0 ? 96000.f : SR);
        Controls c;
        c.tonic = u(rng); c.fine = b(rng); c.tones = u(rng); c.tonesAtv = b(rng);
        c.tonicMod = u(rng); c.voct = b(rng) * 3.f; c.tonesCv = v(rng);
        c.tonicModIn = v(rng); c.tonicModPatched = u(rng) < 0.3f;
        c.constant = u(rng); c.interf = u(rng); c.actAtv = b(rng); c.actCv = v(rng);
        c.level = u(rng); c.time = u(rng); c.timeFine = b(rng); c.timeMod = u(rng);
        c.timeAtv = b(rng); c.timeCv = v(rng); c.decayAtv = b(rng);
        for (int d = 0; d < kDestinations; d++) c.patched[d] = u(rng) < 0.5f;
        c.hora = u(rng); c.forma = b(rng); c.chaos = u(rng); c.vis = u(rng); c.loop = u(rng) < 0.7f;
        c.absorbParallel = u(rng) < 0.5f;
        c.chipTracking = u(rng) < 0.5f;
        c.shortDelays = u(rng) < 0.5f;
        c.inputReplaces = u(rng) < 0.5f;
        c.inputPatched = u(rng) < 0.5f;
        c.filterDry = u(rng) < 0.5f;
        c.ignisOnInput = u(rng) < 0.5f;
        c.daemonGate = u(rng) < 0.5f;
        c.timeModIn = v(rng); c.timeModPatched = u(rng) < 0.3f;
        c.decay = u(rng); c.decayCv = v(rng); c.filter = u(rng); c.filterAtv = b(rng);
        c.filterCv = v(rng); c.absorb = u(rng); c.absorbAtv = b(rng); c.absorbCv = v(rng);
        c.blend = u(rng); c.blendCv = v(rng); c.blendPatched = u(rng) < 0.3f;
        int n = (int)(e.sr * 0.25f);
        for (int i = 0; i < n; i++) {
            // audio-rate CV on time, now and then
            if (k % 5 == 0) {
                c.patched[DEST_TIME] = true;
                c.timeAtv = 1.f;
                c.timeCv = 10.f * std::sin(i * 0.05f);
            }
            c.invoca = (i % 4800) == 0;
            Output o = e.process(c, 8.f * std::sin(i * 0.031f));
            float vals[5] = {o.out, o.core, o.sub, o.cv, o.interference};
            for (float x : vals) {
                if (!std::isfinite(x)) finite = false;
                worst = std::max(worst, std::fabs(x));
            }
        }
    }
    printf("  largest |output| %.2f V\n", worst);
    check(finite, "every output finite");
    check(worst <= 10.f, "every output within 10 V");
    return failures ? 1 : 0;
}

// ------------------------------------------------------------------- cpu

static int cmdCpu() {
    const float knobs[] = {0.f, 0.5f, 1.f};
    for (float k : knobs) {
        Engine e;
        e.setSampleRate(SR);
        Controls c;
        c.time = k;
        int n = (int)SR * 4;
        volatile float sink = 0.f;
        auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < n; i++) sink = sink + e.process(c, 0.f).out;
        auto t1 = std::chrono::steady_clock::now();
        double ns = std::chrono::duration<double, std::nano>(t1 - t0).count() / n;
        printf("  TIME %.2f (%6.1f ms): %6.1f ns/sample, %.2f%% of one core at 48 kHz\n", k,
               timeSeconds(k) * 1000.f, ns, ns * SR / 1e7);
    }
    {
        // the menu's short delays, CV holding the delay at their floor
        Engine e;
        e.setSampleRate(SR);
        Controls c;
        c.time = 0.f;
        c.shortDelays = true;
        c.patched[DEST_TIME] = true;
        c.timeAtv = -1.f;
        c.timeCv = 10.f;
        int n = (int)SR * 4;
        volatile float sink = 0.f;
        auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < n; i++) sink = sink + e.process(c, 0.f).out;
        auto t1 = std::chrono::steady_clock::now();
        double ns = std::chrono::duration<double, std::nano>(t1 - t0).count() / n;
        printf("  short delays (%6.1f ms): %6.1f ns/sample, %.2f%% of one core at 48 kHz\n",
               kTimeShortest * 1000.f, ns, ns * SR / 1e7);
    }
    return 0;
}

// ------------------------------------------------------------------- wav

static void writeWav(const std::string& path, const std::vector<float>& y) {
    FILE* f = fopen(path.c_str(), "wb");
    if (!f) return;
    uint32_t n = (uint32_t)y.size(), sr = (uint32_t)SR, bytes = n * 2;
    fwrite("RIFF", 1, 4, f);
    uint32_t sz = 36 + bytes;
    fwrite(&sz, 4, 1, f);
    fwrite("WAVEfmt ", 1, 8, f);
    uint32_t fmtLen = 16, byteRate = sr * 2;
    uint16_t fmt = 1, ch = 1, align = 2, bits = 16;
    fwrite(&fmtLen, 4, 1, f); fwrite(&fmt, 2, 1, f); fwrite(&ch, 2, 1, f);
    fwrite(&sr, 4, 1, f); fwrite(&byteRate, 4, 1, f); fwrite(&align, 2, 1, f); fwrite(&bits, 2, 1, f);
    fwrite("data", 1, 4, f);
    fwrite(&bytes, 4, 1, f);
    for (float v : y) {
        int16_t s = (int16_t)clamp(v / 10.f * 32767.f, -32767.f, 32767.f);
        fwrite(&s, 2, 1, f);
    }
    fclose(f);
}

static int cmdWav(const std::string& dir) {
    struct Scene {
        const char* name;
        void (*set)(Controls&, float t);
    };
    const Scene scenes[] = {
        {"defaults", [](Controls&, float) {}},
        {"time_sweep", [](Controls& c, float t) { c.time = t / 20.f; c.blend = 1.f; }},
        {"tones_sweep", [](Controls& c, float t) { c.tones = t / 20.f; c.blend = 0.f; }},
        {"absorb_filter", [](Controls& c, float t) {
             c.absorb = 0.6f; c.decay = 0.8f; c.filter = 0.4f + 0.5f * (0.5f + 0.5f * std::sin(t * 0.6f));
         }},
        {"avalanche", [](Controls& c, float t) { c.time = 0.75f; c.decay = 0.7f; c.blend = 1.f; c.tonic = 0.3f + 0.02f * t; }},
        {"interference", [](Controls& c, float) { c.interf = 0.7f; c.tonicMod = 0.4f; c.decay = 0.7f; }},
        {"infinity", [](Controls& c, float t) { c.decay = 1.f; c.constant = t < 3.f ? 0.5f : 0.f; c.blend = 1.f; }},
    };
    for (const Scene& s : scenes) {
        Engine e;
        e.setSampleRate(SR);
        int n = (int)(SR * 20.f);
        std::vector<float> y(n);
        for (int i = 0; i < n; i++) {
            Controls c;
            s.set(c, i / SR);
            y[i] = e.process(c, 0.f).out;
        }
        writeWav(dir + "/" + s.name + ".wav", y);
        printf("  %s/%s.wav\n", dir.c_str(), s.name);
    }
    return 0;
}

int main(int argc, char** argv) {
    std::string cmd = argc > 1 ? argv[1] : "";
    if (cmd == "time") return cmdTime();
    if (cmd == "noise") return cmdNoise();
    if (cmd == "decay") return cmdDecay();
    if (cmd == "filter") return cmdFilter();
    if (cmd == "tones") return cmdTones();
    if (cmd == "cv") return cmdCv();
    if (cmd == "ritus") return cmdRitus();
    if (cmd == "glass") return cmdGlass();
    if (cmd == "menu") return cmdMenu();
    if (cmd == "fuzz") return cmdFuzz();
    if (cmd == "cpu") return cmdCpu();
    if (cmd == "wav" && argc > 2) return cmdWav(argv[2]);
    fprintf(stderr, "usage: venefica_probe time|noise|decay|filter|tones|cv|ritus|glass|menu|fuzz|cpu|wav <dir>\n");
    return 2;
}
