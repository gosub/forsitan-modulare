// locus - Birds, song from breakpoint tables voiced by Farnell's syrinx.
//
// The voice of every note is a port of Andy Farnell's avian syrinx model
// from Designing Sound (MIT Press 2010, chapter 51), the patches
// avian-syrinx-model.pd, vposc.pd and trachea.pd as bird2.pd wires them:
//   vposc      the pulse oscillator, 1 / (1 + (pw cos 2 pi f t)^2); its
//              pulses come twice a cycle, so it runs at half the pitch heard
//   bronchi    two vposc (b1, b2) at the bronchial pulse rates
//   ring       (b1 + b2) rm + b1 b2 (1 - rm), the crossfaded ring modulator
//   syrinx     vposc at base + mod * ring, width pw: the AM/FM source
//   trachea    two vcf~ in parallel (Pd's complex one-pole resonator,
//              reproduced with its gain law), centres tf1 and tf2, one Q
//   beak       the book's "final-stage attenuator and high pass": amp, then
//              a hip~ 100 (for a note without its first partial, the barn
//              owl's screech, twice, just under the lowest partial). The
//              pulses' DC (bird2 passes it) is taken off before the
//              trachea, exactly, by their known mean.
// Farnell says where the difficulty is: not the source but "the huge amount
// of control data needed to run it", and proposes breakpoint parameter
// lists. That is what the species are (src/locus/birds_data.hpp, written by
// tools/locus/gen_birds.py); a note's breakpoints drive the patch's eleven
// controls like this:
//   base       half the note's frequency envelope (fOff + fScale env, plus
//              the jitter segments and the per-pulse sweep), times pitch
//   mod, b1    the note's FM: b1 a vposc of width 1 at half the FM rate
//              (fmRate + fmRatio f), rm 1, mod 2 fmHz so the heard pitch
//              swings fmHz each way; base lowered by mod times b1's mean so
//              the note keeps its pitch. Without FM, mod 0 and the bronchi
//              rest. b2 is not driven by any note (the data has no second
//              pulse train for it)
//   pw         the partials' richness: the syrinx pulse has harmonics in a
//              geometric series of ratio r, and r is fitted to the share of
//              the weights above the first partial, r 0.1 to 0.61, pw 0.7 to
//              4 (the book's 1 to 4, a little lower for pure whistles; less
//              still for the robin and the blackbird, whose second harmonic
//              was measured 35-45 dB down, with tf2 on the pitch too); the
//              level is normalised by the series' AC RMS so the amplitude
//              envelope means the same at any pw
//   tf1, tf2   the two strongest partials, following the frequency envelope
//              (bird2's own formant tables move through the call); a note
//              with a tract band (barn owl, gull) puts tf2 on it, fixed
//   Q          the book's range 2 to 5: 4, or the note's tract Q, or 5
//              for a note without its first partial
//   amp        the amplitude envelope, the pulse gate and the roughness
//              segments, as the tracheal muscles
// Where a species comes from Bill Schottstaedt's animals.scm (house sparrow,
// long-eared owl, barn owl, common gull) the envelopes are his, taken from
// sonograms; the blackbird's are traced from a public domain recording and
// the robin's written to the figures of one (tools/locus/write_songs.py);
// the others (cuckoo, collared dove, scops owl) are written from published
// descriptions of the songs.
//
// The crow alone does not use the syrinx patch: a caw is no whistle but a
// rattle, and the patch made it a low clean reed. Its voice is ours, after
// an analysis of twelve recordings (see BirdsVoice::caw).
//
// Frogs (frogs.hpp) use the same machinery in Farnell's frog form, from the
// "frog" and "frog2" patches in the insects collection (insectsall.pd): a
// one-sided pulse 1 / (1 + (42 wrap(phi))^2) at the call's pitch into three
// vcf~ formants, Q 60 at full level and Q 80 and 40 at 0.45, hip~ 10. The
// formants sit on the three strongest partials at the note's mean pitch (an
// outer one only as strong as its partial, at most 0.45) and stay there
// while the pulse rate moves, so the harmonics sweep through them as in
// Farnell's croak.
//
// A phrase is a sequence of notes; a bout is a run of phrases with the
// species' gaps, then a rest. Per individual: a direction and a depth, a
// size (pitch and tempo, Size), a repertoire (Diversity). Per song: a
// stretch, per note a small pitch wobble, the next phrase by a Markov rule
// (repeat it, or another by weight). Response is countersinging: when a bird
// ends a phrase another may answer within a second. Mix draws its birds from
// a pool in the order Diversity adds species (garden birds first, then the
// gull and the owls).
#pragma once

#include "engine.hpp"
#include "gens.hpp"
#include "birds_data.hpp"

namespace locus {

// A sine table read with linear interpolation, phase 0..1 (cos = phase + 0.25).
struct BirdsSine {
    enum { N = 2048 };
    static const float* table() {
        static float t[N + 1];
        static bool done = false;
        if (!done) {
            for (int i = 0; i <= N; i++) t[i] = std::sin(kTwoPi * i / N);
            done = true;
        }
        return t;
    }
    static float at(const float* t, float ph) {
        float x = ph * N;
        int i = (int)x;
        float f = x - (float)i;
        i &= N - 1;
        return t[i] + (t[i + 1] - t[i]) * f;
    }
};

// Pd's vcf~ band-pass outlet: a complex one-pole resonator, radius
// 1 - w / Q, input scaled by (2 - 2 / (Q + 2)) (1 - r). Coefficients are
// set by the caller at control rate.
struct BirdsVcf {
    float re = 0.f, im = 0.f, cr = 0.f, ci = 0.f, g = 0.f, qinv = 0.f, amp = 1.f;
    void setQ(float q) { qinv = q > 0.f ? 1.f / q : 0.f; amp = 2.f - 2.f / (q + 2.f); }
    void setFreq(float sr, float hz) {
        float w = std::max(0.f, hz) * kTwoPi / sr;
        float r = qinv > 0.f ? std::max(0.f, 1.f - w * qinv) : 0.f;
        cr = r * std::cos(w);
        ci = r * std::sin(w);
        g = amp * (1.f - r);
    }
    float step(float x) {
        float re2 = re;
        re = g * x + cr * re2 - ci * im;
        im = ci * re2 + cr * im;
        return re;
    }
    void reset() { re = im = 0.f; }
};

// Pd's hip~ (0.44 on): coef = 1 - 2 pi f / sr, output scaled by (1 + coef) / 2
struct BirdsHip {
    float last = 0.f, coef = 0.f, norm = 1.f;
    void set(float sr, float hz) { coef = clampf(1.f - hz * kTwoPi / sr, 0.f, 1.f); norm = 0.5f * (1.f + coef); }
    float step(float x) { float n = x + coef * last; float y = norm * (n - last); last = n; return y; }
    void reset() { last = 0.f; }
};

// One note playing: the breakpoints driving the syrinx (or the frog).
struct BirdsVoice {
    enum { kCtl = 16 };              // samples between filter updates
    const birdsdata::Note* n = nullptr;
    bool on = false;
    bool frog = false;               // Farnell's frog form, set by Frogs
    float t = 0.f, dt = 0.f;
    int iF = 0, iA = 0, iP = 0, iPF = 0;
    float syrPh = 0.f, bPh = 0.f, pulsePh = 0.f, pulseRate = 0.f;
    float jA = 0.f, jB = 0.f, jPh = 0.f; // jitter segment
    float rA = 0.f, rB = 0.f, rPh = 0.f; // roughness segment
    float pitch = 1.f, level = 1.f;
    float pw = 1.f, norm = 1.f, dcS = 0.f; // syrinx pulse width, its level, its mean
    float mod = 0.f, bMean = 0.f;    // bronchial FM
    float m1 = 1.f, m2 = 2.f, m3 = 3.f; // formants, as multiples of the pitch
    float fixed2 = 0.f;              // a fixed tract band, Hz (0: none)
    float fMean = 0.f;               // the note's mean pitch, for the frog
    float g2 = 0.45f, g3 = 0.45f;    // the frog's outer formants
    int ctl = 0;
    BirdsVcf tr1, tr2, tr3;
    BirdsHip beak, beak2;
    bool lowCut = false;             // the note has no first partial
    // the crow: no whistle but a rattle, see caw()
    bool crow = false;
    float cPh = 0.f, cE = 0.f, cN = 0.f, cDecE = 0.f, cDecN = 0.f, cP = 1.f, cA = 1.f, cR = 0.5f;
    Svf cF[4], cLp;
    float caw(float sr, Rng& rng, float f) {
        // A crow's two sides of the syrinx beat irregularly against each
        // other: a train of sharp pulses near 350 Hz, no two alike in length
        // or strength, each with its breath of noise, half tone and half
        // rasp. The tract leaves almost nothing under 1 kHz and rings in a
        // broad band at 1.6 kHz, another over it, and one near 6 kHz.
        cPh += f * cP / sr;
        if (cPh >= 1.f) {
            cPh -= 1.f;
            cP = clampf(1.f + 0.05f * cR * rng.gauss(), 0.75f, 1.3f);
            cA = rng.range(1.f - 0.8f * cR, 1.f);
            cE += cA; cN = cA;
        }
        float x = cE - 0.1f + 0.2f * rng.bi() * (0.2f + cN);
        cE *= cDecE; cN *= cDecN;
        float y = cLp.lp(cF[0].bpNorm(x) + 0.5f * cF[1].bpNorm(x) + 0.25f * cF[2].bpNorm(x)) + 0.35f * cF[3].bpNorm(x);
        y *= 2.5f;
        return y / (1.f + 0.6f * std::fabs(y)); // the rasp of a throat at full voice
    }

    // the European frogs, see croak()
    struct Croak {
        float f1, g1, q1;    // the low band, Hz, its level and its Q
        float f2, g2, q2;    // the high band
        float rise, fall;    // one pulse: seconds up, seconds down
        float floor;         // what still sounds between the pulses
        float uneven;        // how much the pulses differ
        float noise;         // breath against voice
        float snap;          // the hard "k" a croak opens with (0: none)
    };
    static const Croak& croakOf(int k) {
        static const Croak c[3] = {
            {590.f, 0.55f, 6.f, 1850.f, 1.f, 4.5f, 0.0025f, 0.0070f, 0.20f, 0.45f, 0.70f, 0.3f}, // green frog
            {1030.f, 0.40f, 9.f, 2080.f, 1.f, 9.f, 0.0012f, 0.0050f, 0.12f, 0.35f, 0.30f, 0.6f}, // tree frog
            {1130.f, 1.f, 12.f, 2260.f, 0.06f, 8.f, 0.0020f, 0.0045f, 0.18f, 0.20f, 0.03f, 0.f}, // common toad
        };
        return c[k - 1];
    }
    int croakKind = 0;               // 0: none; 1 green, 2 tree frog, 3 toad
    float kPh = 0.f, kE = 0.f, kT = 0.f, kA = 1.f, kUp = 0.f, kDown = 0.f, kRate = 0.f, kP = 1.f;
    float kSA = 1.f, kSUp = 0.f, kSDown = 0.f;
    float kS = 0.f, kST = 0.f;       // the snap: its level now, the seconds it still holds
    Svf kF[3], kLp;
    float croakStep(float sr, Rng& rng, float f) {
        // A frog's voice is a steady tone from the cords, shaken by the
        // cartilages: each pulse leaps up and dies away, and between two the
        // sac still rings. Two bands come out of it, the low one as plain to
        // hear as the high one, and no two pulses are equally strong.
        const Croak& c = croakOf(croakKind);
        kPh += kRate * kP / sr;
        if (kPh >= 1.f) {
            kPh -= 1.f;
            kP = clampf(1.f + 0.06f * rng.gauss(), 0.8f, 1.25f);
            kA = rng.range(1.f - c.uneven, 1.f);
            kT = kA;
        }
        // up to the pulse's height quickly, then away
        if (kT > 0.f) {
            kE += kUp * (1.15f * kT - kE);
            if (kE >= kT) kT = 0.f;
        } else {
            kE *= kDown;
        }
        cPh += f / sr;
        float x = 0.f;
        if (cPh >= 1.f) { cPh -= 1.f; x = sr / std::max(50.f, f); }
        x = x - 1.f + c.noise * 12.f * rng.bi();
        // The mouth of the croak: the throat bursts open, a few ms to full
        // voice, held a moment and let go, with a hiss over it in a band the
        // croak itself does not have.
        float hiss = 0.f;
        if (c.snap > 0.f) {
            if (kST > 0.f) { kST -= 1.f / sr; kS += kSUp * (kSA - kS); }
            else kS *= kSDown;
            hiss = kF[2].bpNorm(rng.bi() * kS);
        }
        x *= c.floor + (1.f - c.floor) * kE + c.snap * kS;
        return 0.35f * (kLp.lp(c.g1 * kF[0].bpNorm(x) + c.g2 * kF[1].bpNorm(x)) + 0.9f * c.snap * hiss);
    }

    void reset() {
        on = false;
        tr1.reset(); tr2.reset(); tr3.reset(); beak.reset(); beak2.reset();
        syrPh = bPh = pulsePh = 0.f;
        ctl = 0;
    }

    static float env(const birdsdata::Env& e, float x, int& i) {
        using namespace birdsdata;
        if (e.n == 0) return 1.f;
        const float* X = kX + e.at;
        const float* Y = kY + e.at;
        while (i < e.n - 2 && x > X[i + 1]) i++;
        float d = X[i + 1] - X[i];
        float f = d > 0.f ? clampf((x - X[i]) / d, 0.f, 1.f) : 1.f;
        return Y[i] + (Y[i + 1] - Y[i]) * f;
    }
    // the envelope's mean over the note, by its breakpoints
    static float envMean(const birdsdata::Env& e) {
        using namespace birdsdata;
        if (e.n == 0) return 1.f;
        if (e.n == 1) return kY[e.at];
        const float* X = kX + e.at;
        const float* Y = kY + e.at;
        float s = 0.f, w = 0.f;
        for (int k = 0; k + 1 < e.n; k++) {
            float d = X[k + 1] - X[k];
            s += d * 0.5f * (Y[k] + Y[k + 1]);
            w += d;
        }
        return w > 0.f ? s / w : Y[0];
    }

    void start(float sr, Rng& rng, const birdsdata::Note& note, float p, float lv, float stretch) {
        n = &note;
        on = true;
        t = 0.f;
        dt = 1.f / std::max(1.f, note.dur * stretch * sr);
        iF = iA = iP = iPF = 0;
        pulsePh = 0.f;
        // a pulse rate in the audio band is timbre and follows the pitch
        pulseRate = note.pulseRate > 100.f ? note.pulseRate * p : note.pulseRate / stretch;
        jA = rng.bi(); jB = rng.bi(); jPh = 0.f;
        rA = rng.bi(); rB = rng.bi(); rPh = 0.f;
        pitch = p;
        level = lv * note.gain;
        ctl = 0;
        fMean = note.fOff + (note.freq.n ? note.fScale * envMean(note.freq) : 0.f);
        if (note.pulseFreq.n) fMean += note.pulseFreqScale * envMean(note.pulseFreq);
        fMean *= p;
        // the strongest partials, for the formants
        int o[3] = {0, -1, -1};
        for (int k = 1; k < note.np; k++) {
            float wk = note.weight[k];
            if (wk > note.weight[o[0]]) { o[2] = o[1]; o[1] = o[0]; o[0] = k; }
            else if (o[1] < 0 || wk > note.weight[o[1]]) { o[2] = o[1]; o[1] = k; }
            else if (o[2] < 0 || wk > note.weight[o[2]]) o[2] = k;
        }
        m1 = note.np ? note.mult[o[0]] : 1.f;
        m2 = o[1] >= 0 ? note.mult[o[1]] : 2.f * m1;
        m3 = o[2] >= 0 ? note.mult[o[2]] : 3.f * m1;
        // frog.pd's outer formants are at 0.45; one the call's partials do
        // not have is left out, a weak one is as weak as its partial
        float w1 = note.np ? std::max(1e-6f, note.weight[o[0]]) : 1.f;
        g2 = o[1] >= 0 ? std::min(0.45f, note.weight[o[1]] / w1) : 0.f;
        g3 = o[2] >= 0 ? std::min(0.45f, note.weight[o[2]] / w1) : 0.f;
        if (note.tractMix > 0.f) g2 = 0.45f;
        fixed2 = note.tractMix > 0.f ? note.tractHz * std::sqrt(p) : 0.f;
        lowCut = false;
        if (croakKind) {
            const Croak& c = croakOf(croakKind);
            kF[0].reset(); kF[1].reset(); kF[2].reset(); kLp.reset();
            kF[2].set(sr, std::min(2.6f * c.f2 * p, 0.45f * sr), 2.5f);
            kSUp = 1.f - std::exp(-1.f / (0.0015f * sr));
            kSDown = std::exp(-1.f / ((croakKind == 1 ? 0.007f : 0.004f) * sr));
            kST = croakKind == 1 ? 0.022f : 0.006f;
            kS = 0.f; kSA = rng.range(0.7f, 1.f);
            kLp.set(sr, std::min(1.35f * c.f2 * p, 0.45f * sr), 0.8f);
            kF[0].set(sr, std::min(c.f1 * p, 0.45f * sr), c.q1);
            kF[1].set(sr, std::min(c.f2 * p, 0.45f * sr), c.q2);
            kUp = 1.f - std::exp(-2.f / (c.rise * sr));
            kDown = std::exp(-1.f / (c.fall * sr));
            kRate = note.pulseRate / stretch;
            kPh = 1.f; kE = kT = 0.f; kP = 1.f; cPh = rng.uni();
            beak.set(sr, 250.f);
            lowCut = false;
        } else if (frog) {
            // frog.pd: the unscaled formant is the Q 60 one, the two at 0.45
            // are Q 80 and Q 40
            tr1.setQ(60.f); tr2.setQ(80.f); tr3.setQ(40.f);
            float fm = std::max(20.f, std::fabs(fMean));
            tr1.setFreq(sr, std::min(m1 * fm, 0.45f * sr));
            tr2.setFreq(sr, fixed2 > 0.f ? fixed2 : std::min(m2 * fm, 0.45f * sr));
            tr3.setFreq(sr, std::min(m3 * fm, 0.45f * sr));
            beak.set(sr, 10.f);
            syrPh = 0.f; bPh = 0.f;
        } else {
            // pw from the partials: the share of the weights above the first
            float e1 = 0.f, eu = 0.f;
            for (int k = 0; k < note.np; k++) {
                float w2 = note.weight[k] * note.weight[k];
                if (note.mult[k] <= 1.01f) e1 += w2; else eu += w2;
            }
            float r = std::sqrt(eu / std::max(1e-9f, e1 + eu));
            // a whistle as good as pure (robin, blackbird): a pulse thinner
            // than the book's, and both formants on the pitch
            if (r < 0.03f) m2 = m1;
            else r = std::max(r, 0.1f);
            r = clampf(r, 0.005f, 0.61f);
            float a = 2.f * r / (1.f + r * r);
            pw = std::sqrt(2.f * a / (1.f - a));
            dcS = 1.f / std::sqrt(1.f + pw * pw);
            // the pulse's AC RMS: harmonics 2 C r^n, C = 1 / (sqrt(1 - a^2) (1 + pw^2 / 2))
            float C = 1.f / (std::sqrt(1.f - a * a) * (1.f + 0.5f * pw * pw));
            norm = std::sqrt(1.f - r * r) / (2.f * C * r * 1.41421356f);
            // the bronchus: vposc of width 1 swings 0.5..1, mean 1 / sqrt 2
            mod = note.fmHz > 0.f ? 2.f * note.fmHz * p : 0.f;
            bMean = 0.70710678f;
            // the beak's high pass; a note whose partials start above the
            // first (barn owl) gets it twice, just under its lowest partial,
            // as the syrinx pulse always carries the first
            float mlo = 1e9f;
            for (int k = 0; k < note.np; k++) mlo = std::min(mlo, note.mult[k]);
            lowCut = note.np > 0 && mlo > 1.4f;
            float cut = lowCut ? 0.9f * mlo * std::max(50.f, std::fabs(fMean)) : 100.f;
            // the trachea's Q: the book's 2 to 5, 4 or the note's tract Q;
            // the top of the range where the first partial must go
            float q = note.tractMix > 0.f ? clampf(note.tractQ, 2.f, 5.f) : 4.f;
            if (lowCut) q = 5.f;
            tr1.setQ(q); tr2.setQ(q);
            beak.set(sr, std::min(cut, 0.4f * sr));
            beak2.set(sr, std::min(cut, 0.4f * sr));
            syrPh = 0.f; bPh = 0.f;
            if (crow) {
                // a bigger bird has a longer tract, by less than its voice
                float q = std::sqrt(p) * rng.range(0.96f, 1.04f);
                cF[0].set(sr, 1620.f * q, 4.5f); cF[1].set(sr, 2450.f * q, 4.f);
                cF[2].set(sr, 1180.f * q, 3.f); cF[3].set(sr, 6000.f * q, 4.f);
                cLp.set(sr, 3000.f * q, 0.8f);
                for (Svf& s : cF) s.reset();
                cLp.reset();
                cR = rng.range(0.4f, 1.f); // one caw is cleaner, another all rasp
                cPh = 0.f; cE = cN = 0.f; cP = cA = 1.f;
                cDecE = std::exp(-1.f / (0.0002f * sr)); cDecN = std::exp(-1.f / (0.0008f * sr));
                beak.set(sr, 600.f); beak2.set(sr, 600.f);
                lowCut = true;
            }
        }
    }

    float weight() const { return on ? level * (1.f - t) : 0.f; }

    float tick(float sr, const float* sine, Rng& rng) {
        if (!on) return 0.f;
        const birdsdata::Note& N = *n;
        float isr = 1.f / sr;
        float f = N.fOff + (N.freq.n ? N.fScale * env(N.freq, t, iF) : 0.f);
        float gate = 1.f;
        if (!croakKind && pulseRate > 0.f && !(frog && N.pulseRate > 100.f)) {
            float x = pulsePh / N.pulseDuty;
            if (x < 1.f) {
                if (N.pulse.n) gate = env(N.pulse, x, iP);
                if (N.pulseFreq.n) f += N.pulseFreqScale * env(N.pulseFreq, x, iPF);
            } else {
                gate = 0.f;
            }
            pulsePh += pulseRate * isr;
            if (pulsePh >= 1.f) { pulsePh -= 1.f; iP = iPF = 0; }
        }
        f *= pitch;
        if (N.jitterHz > 0.f) {
            jPh += N.jitterRate * isr;
            if (jPh >= 1.f) { jPh -= (float)(int)jPh; jA = jB; jB = rng.bi(); }
            f += N.jitterHz * pitch * (jA + (jB - jA) * jPh);
        }
        float y;
        if (croakKind) y = croakStep(sr, rng, std::max(50.f, f));
        else if (crow) y = caw(sr, rng, std::max(50.f, f));
        else if (frog) {
            // frog.pd: 1 / (1 + (42 wrap(phi))^2), three formants, hip~ 10
            syrPh += std::max(0.f, f) * isr;
            if (N.fmHz > 0.f) {
                float b = BirdsSine::at(sine, bPh + 0.25f);
                bPh += (N.fmRatio * f + N.fmRate) * isr;
                bPh -= std::floor(bPh);
                syrPh += N.fmHz * pitch * b * isr;
            }
            syrPh -= std::floor(syrPh);
            float x = 42.f * syrPh;
            // less its mean, atan(42) / 42, so no DC reaches the level
            float pulse = 1.f / (1.f + x * x) - 0.03683f;
            y = tr1.step(pulse) + g2 * tr2.step(pulse) + g3 * tr3.step(pulse);
            y *= 2.2f;
        } else {
            // the bronchus, then the syrinx at base + mod * ring
            float base = 0.5f * f;
            if (mod > 0.f) {
                float c = BirdsSine::at(sine, bPh + 0.25f);
                float b1 = 1.f / (1.f + c * c);
                bPh += 0.5f * (N.fmRatio * f + N.fmRate * pitch) * isr;
                bPh -= std::floor(bPh);
                base += mod * (b1 - bMean);
            }
            if (ctl == 0) {
                // the trachea follows the note
                float fh = std::fabs(f);
                tr1.setFreq(sr, std::min(m1 * fh, 0.45f * sr));
                tr2.setFreq(sr, fixed2 > 0.f ? fixed2 : std::min(m2 * fh, 0.45f * sr));
            }
            syrPh += std::max(0.f, base) * isr;
            syrPh -= (float)(int)syrPh;
            float c = pw * BirdsSine::at(sine, syrPh + 0.25f);
            // less its mean, 1 / sqrt(1 + pw^2): no DC under the level
            float s = 1.f / (1.f + c * c) - dcS;
            y = (tr1.step(s) + tr2.step(s)) * norm * 0.5f;
        }
        if (++ctl >= kCtl) ctl = 0;
        float a = env(N.amp, t, iA) * gate * level;
        if (N.rough > 0.f) {
            rPh += N.roughRate * isr;
            if (rPh >= 1.f) { rPh -= (float)(int)rPh; rA = rB; rB = rng.bi(); }
            a *= 1.f - N.rough + N.rough * std::fabs(rA + (rB - rA) * rPh);
        }
        // the beak last: after the attenuator, so the level's movements do
        // not modulate the pulses' DC into the low end
        y = beak.step(y * a);
        if (lowCut) y = beak2.step(y);
        t += dt;
        if (t >= 1.f) on = false;
        return y;
    }
};

// One animal: a place, a size, a phrase being sung and the note in it.
struct BirdsSinger {
    BirdsVoice voice;
    Spot spot;
    int species = 0;
    float az = 0.f, dist = 1.f, level = 1.f;
    float size = 0.f;          // -1..1, fixed at birth
    float pick = 0.f;          // 0..1, fixed at birth: which species in a mix
    float thin = 0.f;          // 0..1, fixed at birth: sings if under its species' density
    int repOffset = 0;         // where its repertoire starts in the species' phrases
    // the phrase
    bool singing = false, pendingEvent = false;
    int phrase = 0, step = 0;
    float pt = 0.f, stretch = 1.f, pitch = 1.f;
    // the bout
    bool resting = true;
    int boutLeft = 0;
    float timer = 0.f;

    void reset() {
        voice.reset(); spot.reset();
        singing = false; pendingEvent = false; resting = true; boutLeft = 0; timer = 0.f;
        phrase = step = 0; pt = 0.f;
    }
    void begin(int ph, float st, float p) {
        singing = true;
        phrase = ph; step = 0; pt = 0.f;
        stretch = st; pitch = p;
    }
    // One sample; returns the dry voice. Sets `ended` when the phrase is over.
    float tick(float sr, const float* sine, Rng& rng, bool& ended) {
        using namespace birdsdata;
        if (singing) {
            const Phrase& P = kPhrases[phrase];
            while (step < P.n && pt >= kSteps[P.at + step].t * stretch) {
                const Step& S = kSteps[P.at + step];
                const Species& sp = kSpecies[species];
                float p = pitch * S.pitch * (1.f + sp.wobble * rng.bi());
                voice.crow = species == CROW;
                voice.croakKind = species == POOLFROG ? 1 : species == HYLA ? 2 : species == COMMONTOAD ? 3 : 0;
                voice.start(sr, rng, kNotes[S.note], p, S.level, stretch);
                step++;
            }
            pt += 1.f / sr;
            if (step >= P.n && !voice.on) { singing = false; ended = true; }
        }
        return voice.tick(sr, sine, rng);
    }
};

struct Birds : Engine {
    const char* name() const override { return "Birds"; }
    const char* family() const override { return "Animals"; }
    const char* amountLabel() const override { return "count"; }
    const char* paramLabel(int i) const override {
        static const char* l[4] = {"activity", "diversity", "size", "response"};
        return l[i];
    }
    enum { kVariants = birdsdata::kBirdCount + 1 };
    int variantCount() const override { return kVariants; }
    const char* variantName(int v) const override {
        return v < birdsdata::kBirdCount ? birdsdata::kSpecies[v].name : "Mix";
    }
    float trim() const override {
        static const float t[kVariants] = {1.09f, 0.85f, 1.88f, 1.92f, 1.27f, 2.66f, 2.08f, 6.4f, 1.43f, 1.6f, 1.25f, 1.11f};
        return t[variant];
    }

    enum { kMax = 24 };
    BirdsSinger bird[kMax];
    const float* sine = BirdsSine::table();
    int variant = 0;
    int count = 6;
    int mixN = 5;
    float restMul = 1.f, boutMul = 1.f, diversity = 0.5f, sizeSpread = 0.5f, response = 0.5f;

    bool mix() const { return variant == birdsdata::kBirdCount; }
    int speciesOf(const BirdsSinger& b) const {
        return mix() ? birdsdata::kMix[std::min(mixN - 1, (int)(b.pick * mixN))] : variant;
    }
    // the size as pitch (bigger = lower) and tempo (bigger = slower)
    float pitchOf(const BirdsSinger& b) const { return std::pow(2.f, -b.size * sizeSpread / 12.f); }
    float tempoOf(const BirdsSinger& b) const { return std::pow(2.f, b.size * sizeSpread / 24.f); }
    int repertoire(const birdsdata::Species& sp) const {
        if (mix()) return sp.phraseN;
        return 1 + (int)(diversity * (sp.phraseN - 1) + 0.5f);
    }
    float repeatOf(const birdsdata::Species& sp) const {
        if (mix()) return sp.repeat;
        if (diversity < 0.5f) return lerpf(1.f, sp.repeat, diversity * 2.f);
        return lerpf(sp.repeat, sp.repeat * 0.3f, (diversity - 0.5f) * 2.f);
    }

    void reset(Context& ctx, int var) override {
        variant = var;
        Rng& rng = *ctx.rng;
        for (int i = 0; i < kMax; i++) {
            BirdsSinger& b = bird[i];
            b.reset();
            b.az = rng.bi();
            b.dist = rng.range(0.5f, 2.2f);
            b.level = rng.range(0.6f, 1.f);
            b.size = rng.bi();
            b.pick = rng.uni();
            b.thin = i == 0 ? 0.f : rng.uni();
            b.repOffset = rng.below(64);
            b.species = speciesOf(b);
            // the scene starts mid-morning: about half the birds are in a
            // bout and sing within their gap, the rest come in later
            // the first sings at once, so a low Count is never a silence
            if (i == 0 || rng.chance(0.5f)) {
                b.resting = false;
                b.boutLeft = 1 + rng.below(4);
                b.timer = i == 0 ? rng.range(0.2f, 1.f) : rng.range(0.f, 2.5f);
            } else {
                b.timer = rng.range(1.f, 12.f);
            }
            b.phrase = birdsdata::kSpecies[b.species].phraseAt + (b.repOffset % birdsdata::kSpecies[b.species].phraseN);
        }
    }

    void control(Context& ctx, const Controls& c) override {
        using namespace birdsdata;
        int cap = ctx.cap(kMax);
        count = std::min(cap, 1 + (int)(c.amount * c.amount * (kMax - 1) + 0.5f));
        // activity: the rests between bouts from 4x to a quarter, bouts
        // from half to twice as long
        restMul = expmap(c.p[0], 4.f, 0.25f);
        boutMul = expmap(c.p[0], 0.5f, 2.f);
        diversity = c.p[1];
        mixN = 1 + (int)(diversity * 8.f + 0.5f);
        // size: +-(6 st * size^2) of pitch, half that in tempo
        sizeSpread = 6.f * c.p[2] * c.p[2];
        response = c.p[3];
        Space& sp = *ctx.space;
        float dt = kBlock / ctx.sr;
        Rng& rng = *ctx.rng;
        for (int i = 0; i < kMax; i++) {
            BirdsSinger& b = bird[i];
            // one dropped by Count finishes its phrase, then falls silent
            if (i >= count && !b.singing && !b.voice.on) continue;
            b.spot.update(sp, b.az, b.dist);
            if (b.singing || i >= count) continue;
            b.species = speciesOf(b);
            // a few cuckoos, a crowd of sparrows
            if (b.thin >= kSpecies[b.species].density) { b.resting = true; continue; }
            b.timer -= dt;
            if (b.timer > 0.f) continue;
            const Species& S = kSpecies[b.species];
            if (b.resting) {
                b.resting = false;
                float n = rng.range((float)S.boutMin, (float)S.boutMax + 1.f) * boutMul;
                b.boutLeft = std::max(1, (int)n);
            }
            // the next phrase: the same again, or another of its repertoire
            int rep = repertoire(S);
            int cur = b.phrase - S.phraseAt;
            if (cur < 0 || cur >= S.phraseN) cur = b.repOffset % S.phraseN;
            if (rep > 1 && !rng.chance(repeatOf(S))) {
                float total = 0.f;
                for (int k = 0; k < rep; k++) {
                    int ph = (b.repOffset + k) % S.phraseN;
                    if (ph != cur) total += kPhrases[S.phraseAt + ph].weight;
                }
                float u = rng.uni() * total;
                for (int k = 0; k < rep; k++) {
                    int ph = (b.repOffset + k) % S.phraseN;
                    if (ph == cur) continue;
                    u -= kPhrases[S.phraseAt + ph].weight;
                    if (u <= 0.f) { cur = ph; break; }
                }
            } else if (rep == 1) {
                cur = b.repOffset % S.phraseN;
            }
            float st = tempoOf(b) * (1.f + S.stretch * rng.bi());
            b.begin(S.phraseAt + cur, st, pitchOf(b));
            b.pendingEvent = true;
        }
    }

    void afterPhrase(Context& ctx, int i) {
        using namespace birdsdata;
        Rng& rng = *ctx.rng;
        BirdsSinger& b = bird[i];
        const Species& S = kSpecies[b.species];
        b.boutLeft--;
        if (b.boutLeft > 0) {
            b.timer = rng.range(S.gapMin, S.gapMax) * tempoOf(b);
        } else {
            b.resting = true;
            b.timer = rng.expo(S.rest * restMul);
        }
        // countersinging: another bird, of the same kind if one is near,
        // answers within a second
        if (count > 1 && rng.chance(response * 0.7f)) {
            int j = -1;
            for (int k = 0; k < 4; k++) {
                int c = rng.below(count);
                if (c == i || bird[c].singing) continue;
                j = c;
                if (bird[c].species == b.species) break;
            }
            if (j >= 0) {
                BirdsSinger& o = bird[j];
                float d = rng.range(0.3f, 1.2f);
                if (o.resting || o.timer > d) {
                    if (o.resting) { o.resting = false; o.boutLeft = 1 + rng.below(3); }
                    o.timer = d;
                }
            }
        }
    }

    void process(Context& ctx, Bus& bus) override {
        float sr = ctx.sr;
        Rng& rng = *ctx.rng;
        for (int i = 0; i < kMax; i++) {
            BirdsSinger& b = bird[i];
            if (b.pendingEvent) { bus.event[0] = 1; b.pendingEvent = false; }
            if (!b.singing && !b.voice.on) continue;
            float lv = b.level * birdsdata::kSpecies[b.species].level;
            for (int n = 0; n < kBlock; n++) {
                bool ended = false;
                float y = b.tick(sr, sine, rng, ended);
                b.spot.put(y * lv, bus, n);
                if (ended) afterPhrase(ctx, i);
            }
        }
    }
};

} // namespace locus
