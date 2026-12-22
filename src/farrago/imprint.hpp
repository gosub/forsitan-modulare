// farrago - Imprint: the sound filtered by spectra it has learned (ideas.md
// E2, after SoundHack's +morphfilter~ and +spectralgate~, written here from
// their documented behaviour).
//
// While HOLD is on the engine learns the input's average spectrum: into
// curve A when MORPH is below the middle, into B when above. The curves are
// kept as 64 bands from 20 Hz to 20 kHz, so they hold at any FFT size and
// sample rate, and they are saved with the patch.
//
//   Filter  the input takes the shape of the curve MORPH points to, between
//           A and B. DEPTH is bipolar: to the right the learned shape is
//           imprinted, to the left its opposite is (what was learned is
//           taken away); at the centre nothing changes. TILT adds a slope,
//           SMOOTH evens the curve out over neighbouring bands. Where the
//           curve falls on the sound's own peaks the output would come out
//           far louder than the input: it is brought down to the input's
//           level, slowly, and never up
//   Gate    the learned curve is a floor: what is under it by THRESHOLD is
//           turned down (DEPTH to the right) or is all that is kept (DEPTH
//           to the left); SMOOTH slows each band's gate
//
// A curve not learned yet is flat: Filter does nothing with it, and Gate
// takes it as a floor at -100 dB.
#pragma once

#include "spectral.hpp"

namespace farrago {

struct Imprint : Spectral {
    enum { FILTER, GATE, VARIANTS };
    static const int kBands = 64;

    float curve[2][kBands]; // dB, as learned
    bool learned[2] = {false, false};
    double sum[kBands];
    double pw[kBands]; // one frame's band powers
    int cnt[kBands];   // bins per band
    int frames = 0, target = 0;
    bool learning = false;

    LogBands bands;
    std::vector<float> gate;
    double powIn = 0.0, powOut = 0.0; // Filter: running powers, for the level
    float mixed[kBands];
    float morph = 0.f, depth = 0.f, p3 = 0.5f, p4 = 0.5f;
    bool hold = false;

    Imprint() { clearState(); }

    const char* name() const override { return "Imprint"; }
    int variantCount() const override { return VARIANTS; }
    const char* variantName(int v) const override {
        static const char* names[VARIANTS] = {"Filter", "Gate"};
        return names[v];
    }
    const char* paramLabel(int i) const override {
        static const char* filter[4] = {"morph", "depth", "tilt", "smooth"};
        static const char* gt[4] = {"morph", "depth", "threshold", "smooth"};
        return variant == FILTER ? filter[i] : gt[i];
    }

    int stateSize() const override { return 2 * (kBands + 1); }
    void saveState(float* out) const override {
        for (int c = 0; c < 2; c++) {
            out[c * (kBands + 1)] = learned[c] ? 1.f : 0.f;
            for (int b = 0; b < kBands; b++) out[c * (kBands + 1) + 1 + b] = curve[c][b];
        }
    }
    void loadState(const float* in, int count) override {
        if (count != stateSize()) return;
        for (int c = 0; c < 2; c++) {
            learned[c] = in[c * (kBands + 1)] > 0.5f;
            for (int b = 0; b < kBands; b++) {
                float v = in[c * (kBands + 1) + 1 + b];
                curve[c][b] = std::isfinite(v) ? clampf(v, -200.f, 100.f) : -100.f;
            }
        }
    }
    void clearState() override {
        for (int c = 0; c < 2; c++) {
            learned[c] = false;
            for (int b = 0; b < kBands; b++) curve[c][b] = -100.f;
        }
        learning = false;
    }

    void prepareSpectral(float) override {
        bands.prepare(kMaxN / 2 + 1);
        gate.assign(kMaxN / 2 + 1, 1.f);
    }

    void resetSpectral(Context&) override {
        bands.setup(kBands, n / 2 + 1, sr / n);
        std::fill(gate.begin(), gate.end(), 1.f);
        powIn = powOut = 0.0;
        learning = false;
    }

    void control(Context&, const Controls& c) override {
        morph = c.p[0];
        depth = (c.p[1] - 0.5f) * 2.f;
        p3 = c.p[2];
        p4 = c.p[3];
        hold = c.hold;
    }

    void learn(Frame& fr) {
        if (!learning) {
            learning = true;
            target = morph < 0.5f ? 0 : 1;
            frames = 0;
            for (int b = 0; b < kBands; b++) sum[b] = 0.0;
        }
        // the mean power of each band, over the frames held
        for (int b = 0; b < kBands; b++) { pw[b] = 0.0; cnt[b] = 0; }
        for (int k = 1; k < fr.bins - 1; k++) {
            float p = bands.place[k];
            if (p < 0.f) continue;
            int b = std::min(kBands - 1, (int)p);
            pw[b] += (double)fr.mag[2][k] * fr.mag[2][k];
            cnt[b]++;
        }
        frames++;
        for (int b = 0; b < kBands; b++) sum[b] += cnt[b] ? pw[b] / cnt[b] : 0.0;
        // a band too narrow to hold a bin takes its neighbour's
        for (int b = 0; b < kBands; b++) {
            double v = sum[b] / frames;
            curve[target][b] = v > 1e-20 ? 10.f * (float)std::log10(v) : -200.f;
        }
        for (int b = 1; b < kBands; b++)
            if (cnt[b] == 0 && cnt[b - 1] > 0) curve[target][b] = curve[target][b - 1];
        for (int b = kBands - 2; b >= 0; b--)
            if (cnt[b] == 0 && cnt[b + 1] > 0) curve[target][b] = curve[target][b + 1];
        learned[target] = true;
    }

    void frame(Context& ctx, Frame& fr) override {
        int bins = fr.bins;
        if (hold) learn(fr);
        else learning = false;
        fr.passThrough();

        // the curve MORPH points to; one not learned is flat
        const float floorDb = -100.f;
        float t = clampf(morph, 0.f, 1.f);
        for (int b = 0; b < kBands; b++) {
            float a = learned[0] ? curve[0][b] : (variant == FILTER ? 0.f : floorDb);
            float c = learned[1] ? curve[1][b] : (variant == FILTER ? 0.f : floorDb);
            if (variant == FILTER) {
                if (!learned[0]) a = learned[1] ? curve[1][b] : 0.f;
                if (!learned[1]) c = learned[0] ? curve[0][b] : 0.f;
            }
            mixed[b] = a + (c - a) * t;
        }

        if (variant == FILTER) {
            // SMOOTH: a moving average over up to 8 bands either side
            int w = (int)std::lround(p4 * 8.f);
            float sm[kBands];
            for (int b = 0; b < kBands; b++) {
                float s = 0.f;
                int c = 0;
                for (int j = std::max(0, b - w); j <= std::min(kBands - 1, b + w); j++) { s += mixed[j]; c++; }
                sm[b] = s / c;
            }
            // measured from the curve's mean over the bands within 60 dB of
            // its top, so the level holds
            float top = -1e9f;
            for (int b = 0; b < kBands; b++) top = std::max(top, sm[b]);
            float mean = 0.f;
            int c = 0;
            for (int b = 0; b < kBands; b++)
                if (sm[b] > top - 60.f) { mean += sm[b]; c++; }
            mean = c ? mean / c : 0.f;
            for (int b = 0; b < kBands; b++) mixed[b] = clampf(sm[b] - mean, -60.f, 24.f);
            float tilt = (p3 - 0.5f) * 12.f; // dB per octave about 1 kHz
            double before = 0.0, after = 0.0;
            for (int k = 1; k < bins - 1; k++) {
                float hz = std::max(20.f, k * fr.binHz);
                float db = depth * bands.at(mixed, k) + tilt * std::log2(hz / 1000.f);
                float g = dbToGain(clampf(db, -80.f, 24.f));
                for (int c = 0; c < 2; c++) {
                    before += (double)fr.oMag[c][k] * fr.oMag[c][k];
                    fr.oMag[c][k] *= g;
                    after += (double)fr.oMag[c][k] * fr.oMag[c][k];
                }
            }
            // half a second of both powers: the balance of the bands and the
            // sound's own dynamics are left alone
            double keep = std::exp(-fr.hop / (0.5 * ctx.sr));
            powIn = keep * powIn + before;
            powOut = keep * powOut + after;
            if (powOut > powIn && powOut > 1e-20) {
                float g = (float)std::sqrt(powIn / powOut);
                for (int k = 1; k < bins - 1; k++) {
                    fr.oMag[0][k] *= g;
                    fr.oMag[1][k] *= g;
                }
            }
        } else {
            float thr = -12.f + 36.f * p3;
            float coef = 1.f - std::exp(-1.f / std::max(0.5f, expmap(p4, 0.5f, 40.f)));
            float d = std::fabs(depth);
            for (int k = 1; k < bins - 1; k++) {
                float m = fr.mag[2][k];
                float db = m > 1e-12f ? 20.f * std::log10(m) : -240.f;
                bool under = db < bands.at(mixed, k) + thr;
                float g = depth >= 0.f ? (under ? 1.f - d : 1.f) : (under ? 1.f : 1.f - d);
                gate[k] += coef * (g - gate[k]);
                fr.oMag[0][k] *= gate[k];
                fr.oMag[1][k] *= gate[k];
            }
        }
    }
};

} // namespace farrago
