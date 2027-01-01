// locus_probe - drives the locus core alone, no Rack.
//
//   locus_probe measure          the checks: every engine and variant at
//                                its defaults and at the corners is finite,
//                                audible, inside the jacks' swing; the same
//                                seed renders the same samples; an engine
//                                switch and a variant switch do not click;
//                                exits nonzero on a failure. `measure 0/4`
//                                does every fourth engine from the first, so
//                                parts can run side by side
//   locus_probe loudness [engine]  the A-weighted level of every engine and
//                                variant at its defaults (loudness.hpp)
//   locus_probe cpu              real-time share per engine and quality
//   locus_probe wav <dir> [s] [engine]  every engine (or one) and variant, defaults, to WAV
//   locus_probe sweep <dir> <engine> [s]
//                                one engine, each knob swept 0 -> 1 in turn
//   locus_probe one <out.wav> <engine> <variant> <amount> <p1> <p2> <p3> <p4> [s]
#include "../src/locus/core.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

using namespace locus;

static const float SR = 48000.f;
static int failures = 0;

static void check(const char* what, double value, bool pass) {
    printf("%-58s %12.5g  %s\n", what, value, pass ? "ok" : "FAIL");
    if (!pass) failures++;
}

static void writeWav(const std::string& path, const std::vector<float>& l, const std::vector<float>& r, float sr) {
    FILE* f = fopen(path.c_str(), "wb");
    if (!f) { perror(path.c_str()); return; }
    uint32_t n = (uint32_t)l.size();
    uint32_t dataBytes = n * 2 * 2;
    auto u32 = [&](uint32_t v) { fwrite(&v, 4, 1, f); };
    auto u16 = [&](uint16_t v) { fwrite(&v, 2, 1, f); };
    fwrite("RIFF", 1, 4, f); u32(36 + dataBytes); fwrite("WAVE", 1, 4, f);
    fwrite("fmt ", 1, 4, f); u32(16); u16(1); u16(2); u32((uint32_t)sr); u32((uint32_t)sr * 4); u16(4); u16(16);
    fwrite("data", 1, 4, f); u32(dataBytes);
    for (uint32_t i = 0; i < n; i++) {
        // +-10 V is full scale
        int16_t a = (int16_t)std::lround(clampf(l[i] / 10.f, -1.f, 1.f) * 32767.f);
        int16_t b = (int16_t)std::lround(clampf(r[i] / 10.f, -1.f, 1.f) * 32767.f);
        fwrite(&a, 2, 1, f); fwrite(&b, 2, 1, f);
    }
    fclose(f);
}

struct Render {
    std::vector<float> l, r;
    long events = 0;
    double peak = 0, sum2 = 0;
    long nonfinite = 0, n = 0;
    double rms() const { return n ? std::sqrt(sum2 / (2.0 * n)) : 0; }
};

static Render run(Core& core, const Controls& c, float seconds, bool keep = false) {
    Render out;
    long n = (long)(seconds * core.sr);
    if (keep) { out.l.reserve(n); out.r.reserve(n); }
    for (long i = 0; i < n; i++) {
        float l, r; bool ev;
        core.tick(c, l, r, ev);
        if (!std::isfinite(l) || !std::isfinite(r)) { out.nonfinite++; l = r = 0.f; }
        out.peak = std::max(out.peak, (double)std::max(std::fabs(l), std::fabs(r)));
        out.sum2 += (double)l * l + (double)r * r;
        out.events += ev;
        out.n++;
        if (keep) { out.l.push_back(l); out.r.push_back(r); }
    }
    return out;
}

static void start(Core& core, int engine, int variant, uint64_t seed = 7) {
    core.select(engine, variant);
    core.cur = core.want; core.curVariant = core.wantVariant;
    core.fade = core.shown = 1.f; core.fadingOut = false;
    core.reseed(seed);
}

static int measure(int part, int parts) {
    Core core;
    core.setSampleRate(SR);
    char what[160];
    for (int e = part; e < kEngineCount; e += parts) {
        Engine* en = core.engines[e];
        int nv = std::max(1, en->variantCount());
        for (int v = 0; v < nv; v++) {
            const char* vn = en->variantCount() ? en->variantName(v) : "-";
            // defaults, then the four corners of AMOUNT and the P knobs
            for (int corner = 0; corner < 3; corner++) {
                Controls c;
                if (corner == 1) { c.amount = 1.f; for (float& p : c.p) p = 1.f; }
                if (corner == 2) { c.amount = 0.05f; for (float& p : c.p) p = 0.f; }
                start(core, e, v);
                Render r = run(core, c, 6.f);
                static const char* cn[3] = {"defaults", "all up", "all down"};
                snprintf(what, sizeof what, "%s/%s %s: finite", en->name(), vn, cn[corner]);
                check(what, r.nonfinite, r.nonfinite == 0);
                snprintf(what, sizeof what, "%s/%s %s: peak V under 10", en->name(), vn, cn[corner]);
                check(what, r.peak, r.peak < 10.f);
                if (corner == 0) {
                    snprintf(what, sizeof what, "%s/%s defaults: rms V audible (0.05..4)", en->name(), vn);
                    check(what, r.rms(), r.rms() > 0.05 && r.rms() < 4.0);
                }
            }
        }
    }

    // the same seed, the same samples: every engine and variant, each time
    // after a second of a different engine, so state a reset forgets shows
    for (int e = part; e < kEngineCount; e += parts) {
        int nv = std::max(1, core.engines[e]->variantCount());
        for (int v = 0; v < nv; v++) {
            std::vector<float> first;
            long diff = 0;
            for (int k = 0; k < 2; k++) {
                Controls other;
                other.amount = 0.9f;
                start(core, (e + 1 + k) % kEngineCount, 0, 3);
                run(core, other, 1.f);
                start(core, e, v, 42);
                Controls c;
                Render r = run(core, c, 2.f, true);
                if (k == 0) first = r.l;
                else for (size_t i = 0; i < first.size(); i++) diff += first[i] != r.l[i];
            }
            snprintf(what, sizeof what, "%s/%s: same seed, samples that differ", core.engines[e]->name(),
                     core.engines[e]->variantCount() ? core.engines[e]->variantName(v) : "-");
            check(what, diff, diff == 0);
        }
    }
    {
        Controls c;
        start(core, 0, 2, 99);
        Render a = run(core, c, 2.f, true);
        start(core, 0, 2, 100);
        Render d = run(core, c, 2.f, true);
        long same = 0;
        for (size_t i = 0; i < a.l.size(); i++) same += a.l[i] == d.l[i];
        check("another seed: samples identical (should be few)", same, same < (long)a.l.size() / 10);
    }

    // the limiter is for the odd peak, not a part of any sound: at the
    // defaults, with the level turned down 40 dB so it never acts, how many
    // half seconds would have gone over its 10 V
    for (int e = part; e < kEngineCount; e += parts)
        for (int v = 0; v < std::max(1, core.engines[e]->variantCount()); v++) {
            int over = 0, all = 0;
            double top = 0.;
            for (int seed = 1; seed <= 3; seed++) {
                Controls c;
                core.level = 0.01f;
                start(core, e, v, seed);
                run(core, c, 2.f);
                for (int i = 0; i < 40; i++, all++) {
                    double p = 100. * run(core, c, 0.5f).peak;
                    top = std::max(top, p);
                    over += p > 10.;
                }
            }
            core.level = 1.f;
            snprintf(what, sizeof what, "%s/%s: %% of half seconds over 10 V unlimited (top %.1f V)", core.engines[e]->name(),
                     core.engines[e]->variantCount() ? core.engines[e]->variantName(v) : "-", top);
            check(what, 100. * over / all, over * 20 <= all);
        }

    // SYNC: twelve field crickets keep their own time at the middle and
    // chirp as one at the top (the length of their mean phase, 0..1)
    for (int e = part; e < kEngineCount; e += parts) {
        Insects* in = dynamic_cast<Insects*>(core.engines[e]);
        if (!in) continue;
        double r[2];
        for (int k = 0; k < 2; k++) {
            Controls c;
            c.amount = 0.8f;
            if (k) c.p[1] = 1.f;
            r[k] = 0.;
            for (int seed = 1; seed <= 4; seed++) {
                start(core, e, 0, seed);
                run(core, c, 12.f);
                for (int i = 0; i < 20; i++) {
                    run(core, c, 0.4f);
                    r[k] += std::hypot(in->meanC, in->meanS) / 80.;
                }
            }
        }
        check("Insects/Field cricket: SYNC 0.5, in step", r[0], r[0] < 0.75);
        check("Insects/Field cricket: SYNC 1, in step", r[1], r[1] > 0.95);
    }

    // a gust crosses: the lag between the two sides' levels, 50 ms steps
    for (int e = part; e < kEngineCount; e += parts) {
        if (strcmp(core.engines[e]->name(), "Foliage") && strcmp(core.engines[e]->name(), "Wind")) continue;
        Controls c;
        start(core, e, 0, 1);
        run(core, c, 5.f);
        std::vector<double> a, b;
        for (int i = 0; i < 1200; i++) {
            Render r = run(core, c, 0.05f, true);
            double x = 1e-12, y = 1e-12;
            for (size_t k = 0; k < r.l.size(); k++) { x += r.l[k] * r.l[k]; y += r.r[k] * r.r[k]; }
            a.push_back(std::log(x)); b.push_back(std::log(y));
        }
        double best = -2.; int at = 0;
        for (int lag = -60; lag <= 60; lag++) {
            double sa = 0, sb = 0, aa = 0, bb = 0, ab = 0; int n = 0;
            for (int i = 60; i < 1140; i++, n++) {
                double x = a[i], y = b[i + lag];
                sa += x; sb += y; aa += x * x; bb += y * y; ab += x * y;
            }
            double cr = (ab - sa * sb / n) / std::sqrt((aa - sa * sa / n) * (bb - sb * sb / n));
            if (cr > best) { best = cr; at = lag; }
        }
        snprintf(what, sizeof what, "%s: a gust crosses, seconds from side to side", core.engines[e]->name());
        check(what, std::abs(at) * 0.05, std::abs(at) >= 5 && std::abs(at) <= 40);
    }

    // the thunder's tail dies away: the roar against the strike, over 150 Hz,
    // 8 strikes, the first after a reset, with the next far off
    for (int e = part; e < kEngineCount; e += parts) {
        if (strcmp(core.engines[e]->name(), "Thunder")) continue;
        double w[2] = {};
        for (uint64_t seed = 1; seed <= 8; seed++) {
            Controls c;
            c.amount = 0.01f;
            start(core, e, 0, seed);
            Render r = run(core, c, 14.f, true);
            size_t at = 0;
            while (at < r.l.size() && std::fabs(r.l[at]) + std::fabs(r.r[at]) < 0.05f) at++;
            double lp = 0., k = 2. * M_PI * 150. / SR;
            for (size_t i = at; i < r.l.size(); i++) {
                double x = 0.5 * (r.l[i] + r.r[i]);
                lp += k * (x - lp);
                double t = double(i - at) / SR;
                if (t < 2.) w[0] += (x - lp) * (x - lp) / 2.;
                else if (t >= 6. && t < 8.) w[1] += (x - lp) * (x - lp) / 2.;
            }
        }
        double db = 10. * std::log10(w[1] / w[0]);
        check("Thunder: 6-8 s after the strike, over 150 Hz, dB", db, db < -15. && db > -40.);
    }

    // GUSTS moves the leaves: how far the level goes in one second, 90 s
    for (int e = part; e < kEngineCount; e += parts) {
        if (strcmp(core.engines[e]->name(), "Foliage")) continue;
        for (int v = 0; v < core.engines[e]->variantCount(); v++) {
            double move[2], low[2];
            for (int k = 0; k < 2; k++) {
                Controls c;
                c.p[3] = (float)k;
                start(core, e, v, 1);
                run(core, c, 5.f);
                std::vector<double> lv, d;
                for (int i = 0; i < 360; i++) lv.push_back(20.0 * std::log10(run(core, c, 0.25f).rms() + 1e-9));
                for (size_t i = 4; i < lv.size(); i++) d.push_back(std::fabs(lv[i] - lv[i - 4]));
                std::sort(d.begin(), d.end());
                move[k] = d[d.size() * 9 / 10];
                low[k] = *std::min_element(lv.begin(), lv.end());
            }
            snprintf(what, sizeof what, "Foliage/%s: GUSTS 1 over 0, change in 1 s (p90), dB", core.engines[e]->variantName(v));
            check(what, move[1] - move[0], move[1] - move[0] > 3.0);
            snprintf(what, sizeof what, "Foliage/%s: GUSTS 1, the deepest lull, dBV", core.engines[e]->variantName(v));
            check(what, low[1], low[1] > -50.0);
        }
    }

    // the tunnel's push of air is a part of the train, not a flood of lows
    for (int e = part; e < kEngineCount; e += parts) {
        if (strcmp(core.engines[e]->name(), "Train")) continue;
        for (int v : {0, 2}) {
            double level[2];
            for (int k = 0; k < 2; k++) {
                Controls c;
                c.p[3] = k ? 0.9f : 0.f;
                start(core, e, v, 1);
                level[k] = run(core, c, 40.f).rms();
            }
            double db = 20.0 * std::log10(level[1] / level[0]);
            snprintf(what, sizeof what, "Train/%s: ENCLOSURE 0.9 over 0, dB", core.engines[e]->variantName(v));
            check(what, db, db > 2.0 && db < 14.0);
        }
    }

    // switches: the largest sample-to-sample step during the dip of an
    // engine change against the largest inside steady playing of both
    // engines (after the dip the new engine's own clicks are its sound)
    for (int e = part; e < kEngineCount; e += parts) {
        Controls c;
        int to = (e + 1) % kEngineCount;
        start(core, e, 0);
        Render steadyA = run(core, c, 1.f, true);
        core.select(to, 0);
        Render sw = run(core, c, 0.06f, true); // the dip: 25 ms out, 25 ms in
        Render steadyB = run(core, c, 1.f, true);
        auto maxStep = [](const Render& r) {
            double m = 0;
            for (size_t i = 1; i < r.l.size(); i++) m = std::max(m, (double)std::fabs(r.l[i] - r.l[i - 1]));
            return m;
        };
        double s = maxStep(sw), ref = std::max(maxStep(steadyA), maxStep(steadyB));
        snprintf(what, sizeof what, "switch %s -> %s: step / steady step", core.engines[e]->name(), core.engines[to]->name());
        check(what, s / std::max(1e-6, ref), s <= ref * 1.5 + 0.01);
    }

    // variant switches, as the VARIANT knob or its CV makes them: each
    // variant into the next, the largest step against steady playing
    for (int e = part; e < kEngineCount; e += parts) {
        int nv = core.engines[e]->variantCount();
        for (int v = 0; v + 1 < nv; v++) {
            Controls c;
            start(core, e, v);
            // long enough for a walker's first steps, which a splash or a
            // heel makes the loudest thing there is
            Render steadyA = run(core, c, 2.5f, true);
            core.select(e, v + 1);
            Render sw = run(core, c, 0.06f, true); // the dip: 25 ms out, 25 ms in
            Render steadyB = run(core, c, 2.5f, true);
            auto maxStep = [](const Render& r) {
                double m = 0;
                for (size_t i = 1; i < r.l.size(); i++) m = std::max(m, (double)std::fabs(r.l[i] - r.l[i - 1]));
                return m;
            };
            double st = maxStep(sw), ref = std::max(maxStep(steadyA), maxStep(steadyB));
            snprintf(what, sizeof what, "variant %s %s -> %s: step / steady step", core.engines[e]->name(),
                     core.engines[e]->variantName(v), core.engines[e]->variantName(v + 1));
            check(what, st / std::max(1e-6, ref), st <= ref * 1.5 + 0.01);
        }
    }
    printf("%s\n", failures ? "FAILED" : "all passed");
    return failures ? 1 : 0;
}

// The A curve from one-pole sections, exact enough below 10 kHz.
struct AWeight {
    double lp[6] = {0, 0, 0, 0, 0, 0};
    double step(double x) {
        static const double hz[6] = {20.6, 20.6, 107.7, 737.9, 12194., 12194.};
        for (int i = 0; i < 6; i++) {
            double k = 1. - std::exp(-2. * M_PI * hz[i] / SR);
            lp[i] += k * (x - lp[i]);
            x = i < 4 ? x - lp[i] : lp[i];
        }
        return x * 1.2589;
    }
};

static int findEngine(Core& core, const char* name);

static int loudness(const char* only) {
    Core core;
    core.setSampleRate(SR);
    double lo = 1e9, hi = -1e9;
    for (int e = only ? findEngine(core, only) : 0; e < kEngineCount && (!only || e == findEngine(core, only)); e++)
        for (int v = 0; v < std::max(1, core.engines[e]->variantCount()); v++) {
            Controls c;
            start(core, e, v, 1);
            run(core, c, 2.f);
            Render r = run(core, c, 25.f, true);
            AWeight a[2];
            double s = 0.;
            for (size_t i = 0; i < r.l.size(); i++) {
                double x = a[0].step(r.l[i]), y = a[1].step(r.r[i]);
                s += 0.5 * (x * x + y * y);
            }
            double db = 10. * std::log10(s / r.l.size() + 1e-12);
            lo = std::min(lo, db);
            hi = std::max(hi, db);
            printf("%6.1f dBV(A)  peak %5.2f V  %s/%s\n", db, r.peak, core.engines[e]->name(),
                   core.engines[e]->variantCount() ? core.engines[e]->variantName(v) : "-");
        }
    printf("from %.1f to %.1f dBV(A)\n", lo, hi);
    return 0;
}

static int cpu() {
    Core core;
    core.setSampleRate(SR);
    for (int q = 0; q < 3; q++) {
        core.quality = q;
        for (int e = 0; e < kEngineCount; e++) {
            Controls c;
            c.amount = 0.8f;
            start(core, e, 0);
            run(core, c, 0.5f);
            auto t0 = std::chrono::steady_clock::now();
            run(core, c, 10.f);
            double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
            static const char* qn[3] = {"eco", "normal", "high"};
            printf("%-8s %-8s %6.2f%% of real time\n", qn[q], core.engines[e]->name(), 100.0 * s / 10.0);
        }
    }
    return 0;
}

static int wav(const char* dir, float seconds, const char* only) {
    Core core;
    core.setSampleRate(SR);
    for (int e = 0; e < kEngineCount; e++) {
        Engine* en = core.engines[e];
        if (only && e != findEngine(core, only)) continue;
        int nv = std::max(1, en->variantCount());
        for (int v = 0; v < nv; v++) {
            Controls c;
            start(core, e, v);
            Render r = run(core, c, seconds, true);
            std::string vn = en->variantCount() ? en->variantName(v) : "";
            for (char& ch : vn) if (ch == ' ') ch = '_';
            std::string path = std::string(dir) + "/" + en->name() + (vn.empty() ? "" : "_" + vn) + ".wav";
            writeWav(path, r.l, r.r, SR);
            printf("%s  rms %.3f V  peak %.2f V  events %ld\n", path.c_str(), r.rms(), r.peak, r.events);
        }
    }
    return 0;
}

static int findEngine(Core& core, const char* name) {
    for (int e = 0; e < kEngineCount; e++)
        if (!strcasecmp(core.engines[e]->name(), name)) return e;
    fprintf(stderr, "no engine %s\n", name);
    exit(2);
}

static int sweep(const char* dir, const char* name, float seconds) {
    Core core;
    core.setSampleRate(SR);
    int e = findEngine(core, name);
    Engine* en = core.engines[e];
    const char* labels[5] = {en->amountLabel(), en->paramLabel(0), en->paramLabel(1), en->paramLabel(2), en->paramLabel(3)};
    for (int k = 0; k < 5; k++) {
        start(core, e, 0);
        Controls c;
        std::vector<float> L, R;
        long n = (long)(seconds * SR);
        for (long i = 0; i < n; i++) {
            float t = (float)i / n;
            if (k == 0) c.amount = t; else c.p[k - 1] = t;
            float l, r; bool ev;
            core.tick(c, l, r, ev);
            L.push_back(l); R.push_back(r);
        }
        std::string path = std::string(dir) + "/" + en->name() + "_sweep_" + labels[k] + ".wav";
        writeWav(path, L, R, SR);
        printf("%s\n", path.c_str());
    }
    return 0;
}

int main(int argc, char** argv) {
    if (argc < 2) {
        fprintf(stderr, "usage: locus_probe measure | cpu | wav <dir> [s] [engine] | sweep <dir> <engine> [s] | one ...\n");
        return 2;
    }
    std::string cmd = argv[1];
    if (cmd == "measure") {
        int part = 0, parts = 1;
        if (argc > 2) sscanf(argv[2], "%d/%d", &part, &parts);
        return measure(part, std::max(1, parts));
    }
    if (cmd == "loudness") return loudness(argc > 2 ? argv[2] : nullptr);
    if (cmd == "cpu") return cpu();
    if (cmd == "wav" && argc >= 3) return wav(argv[2], argc > 3 ? (float)atof(argv[3]) : 20.f, argc > 4 ? argv[4] : nullptr);
    if (cmd == "sweep" && argc >= 4) return sweep(argv[2], argv[3], argc > 4 ? (float)atof(argv[4]) : 30.f);
    if (cmd == "one" && argc >= 10) {
        Core core;
        core.setSampleRate(SR);
        int e = findEngine(core, argv[3]);
        Controls c;
        c.amount = (float)atof(argv[5]);
        for (int k = 0; k < 4; k++) c.p[k] = (float)atof(argv[6 + k]);
        start(core, e, atoi(argv[4]));
        Render r = run(core, c, argc > 10 ? (float)atof(argv[10]) : 20.f, true);
        writeWav(argv[2], r.l, r.r, SR);
        printf("rms %.3f V  peak %.2f V  events %ld\n", r.rms(), r.peak, r.events);
        return 0;
    }
    fprintf(stderr, "bad arguments\n");
    return 2;
}
