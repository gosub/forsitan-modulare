// venefica.hpp - the engine of venefica: the Strega Tones, Activation, and
// the Time/Filter experiment of Make Noise's Bruxa.
//
// Neither instrument has a published schematic. doc/design/venefica.md says
// what is known (the manuals) and what is inferred; this file follows it.
// Per sample, in units where 1.0 is 5 V:
//
//   tones = TONES(triangle core) x ACTIVATION
//   dry   = IN x LEVEL (x ACTIVATION, menu) + tones
//   chip  = PT2399(dry + loop)                 one bit per RAM clock
//   tap_k = ABSORB_hp(FILTER_lp(tap k of 1, lp(0.618), hp(0.382)))
//   loop  = DECAY x (0.7, 0.2, 0.1) . tap      next sample
//   wet   = (0.5, 0.45, 0.45) . tap
//   out   = blend(dry, wet)             the dry heard filtered as a tap is (menu)
//   CV OUT = envelope of wet, self-centring; INTERFERENCE = comparator on wet
//
// The caller hands over knob positions and CV in volts; every law (TIME's
// clock, the cutoffs, DECAY's gain, the combo jacks) is here, so the probe
// plays the same laws as the module.

#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace venefica {

// ---------------------------------------------------------------- constants

constexpr float kPi = 3.14159265358979f;
constexpr float kFullScale = 5.f;          // volts at 1.0

// The chip.
constexpr int kRamBits = 44000;            // PT2399 RAM
constexpr float kTapMid = 0.618f;          // taps, as shares of the ring
constexpr float kTapShort = 0.382f;
// Full, mid, short. What is heard and what is fed back are weighted apart.
// The feedback weights sum to one, so DECAY is the loop gain's bound at any
// frequency: golden-ratio taps fall nearly in phase at Fibonacci multiples
// of 1 / delay (13, 21, 34 ...), and weights summing past one ring there
// long before DECAY is up. Most of the feedback is the full tap, so a repeat
// is an echo; the short taps seed the cloud around it. The output hears the
// three taps about equally, which is the multi-tap.
constexpr float kTapFeedback[3] = {0.7f, 0.2f, 0.1f};
constexpr float kTapOut[3] = {0.5f, 0.45f, 0.45f};
constexpr float kDacLevel = 0.7f;          // what a bit decodes to
constexpr float kDemodHz = 2200.f;         // the chip's demodulator pole
constexpr float kChipFilterHz = 7000.f;    // its input and output low-passes
// The menu's tracking chip filters: the low-passes, and the demodulator with
// them, close with the clock to this share of the bit rate, never above
// their fixed settings. A real PT2399 circuit does not do this (its filters
// are fixed resistors and capacitors, which is why it hisses at long
// delays); it is offered for long repeats that darken instead.
constexpr float kTrackShare = 0.08f;
constexpr float kChipDrive = 0.9f;         // the soft clip before the ADC
constexpr float kChipHeadroom = 0.8f;      // its ceiling, as a share of the DAC level
// Gain from the loop's input to a tap, for small signals: the clip's slope
// at zero, which the taps divide back out.
constexpr float kChipGain = kDacLevel * kChipHeadroom * kChipDrive;
constexpr float kTapLpHz = 3000.f;         // the mid tap's own tone
constexpr float kTapHpHz = 300.f;          // the short tap's

// TIME, as a delay: CCW short, CW long, exponential in the clock.
constexpr float kTimeShort = 0.025f;       // seconds, knob full CCW
constexpr float kTimeLong = 4.f;           // seconds, knob full CW
// The clamp with every CV added. Never shorter than the knob's own end: the
// chip costs a tick per bit, so a delay half as long is twice the CPU.
constexpr float kTimeMin = kTimeShort;
// The menu's short delays: CV, mora, fluxus and the ritus may take it down
// to this, as far as they did before the clamp. Twice the ticks at the
// floor, 1.5 times the module's CPU since the tick lost its branches.
constexpr float kTimeShortest = 0.0125f;
constexpr float kTimeMax = 8.f;
constexpr float kFineOct = 0.5f;           // TIME FINE, octaves of clock each way
constexpr float kTimeModOct = 1.f;         // TIME MOD at full, octaves per 5 V
constexpr float kTimeTau = 0.005f;         // knob smoothing, seconds
// The other knobs reach the loop through the same smoothing: Rack moves a
// knob in steps, and a step in a cutoff or a gain inside a feedback loop is
// a click on every pass.
constexpr float kKnobTau = 0.005f;

// FILTER and ABSORB.
constexpr float kFilterLo = 30.f, kFilterHi = 18000.f;
constexpr float kFilterQ = 0.8f;
constexpr float kAbsorbLo = 10.f, kAbsorbHi = 3000.f;
constexpr float kAbsorbQLo = 0.7f, kAbsorbQHi = 2.f;

// DECAY: loop gain kDecayMax x knob^kDecayLaw. The loop's own filters (the
// chip's two low-passes, the taps' tones) take a little every pass, so a
// gain of one holds nothing for good; at full the loop runs away into the
// chip's clip, and holds near 0.87 of the knob.
constexpr float kDecayMax = 1.15f;
constexpr float kDecayLaw = 0.7f;


// CV OUT and INTERFERENCE.
constexpr float kEnvAttack = 0.002f, kEnvRelease = 0.06f;   // seconds
constexpr float kEnvHpHz = 0.5f;
constexpr float kEnvGain = 10.f;           // CV OUT = 5 tanh(kEnvGain x env)
// INTERFERENCE compares the full tap's envelope with the short tap's: it
// flips as the echoes move between them, at rhythms the delay sets. The
// short tap is high-passed and always the quieter, so it is the difference's
// motion that is compared, through a high-pass, not its level.
constexpr float kTapEnvHz = 15.f;          // two poles on the rectified tap
constexpr float kInterfHpHz = 1.f;
// The comparator's hysteresis, each way: a share of the two envelopes' mean,
// so a quiet loop switches as readily as a loud one, and a floor under it.
constexpr float kInterfHyst = 0.02f;
constexpr float kInterfHystFloor = 1e-4f;
constexpr float kInterfSlewHz = 3000.f;    // its edges, rounded
// DAEMON: the experiment cuts its own source, two ways (the menu). Cuts:
// each echo peak past a threshold silences the source for kCutHold, and
// each new peak starts it again; daemon lowers the threshold, so the cuts
// come more often, and takes them to full depth by a quarter of its travel.
// Gate: an envelope on the echoes shuts the source when they grow loud and
// opens it once they fade to half that, so it drops out in time with the
// echoes; daemon lowers the level and deepens the cut, full by half way.
// (As first built, daemon added the wet audio to activation: the tone
// modulated by its own echo at its own pitch, a colour, never a dropout.)
constexpr float kCutHold = 0.003f;         // seconds
constexpr float kCutThrLo = 0.05f, kCutThrSpan = 0.65f;   // threshold = lo + span x (1 - daemon)
constexpr float kGateAttack = 0.002f, kGateRelease = 0.03f;   // seconds
constexpr float kGateHi = 0.35f, kGateHiSpan = 0.7f;     // shut above hi x (1 - span x daemon)
constexpr float kGateLoShare = 0.5f;       // open below this share of it

// The Tones.
constexpr int kOversample = 4;
constexpr float kTonicLo = 20.f, kTonicHi = 10000.f;
constexpr float kTonicFineSemis = 6.f;
constexpr float kTonicModOct = 1.f;        // TONIC MOD from the wet, octaves per 5 V at full
constexpr float kSubHpHz = 30.f;           // the coupling that makes SUB spiky
constexpr float kAcHz = 2.f;               // AC coupling on the MOD jacks
constexpr float kXfade = 0.3f;             // crossfade at the start of each TONES step

// The ritus: the internal envelope, normalled to the six attenuverted CVs.
constexpr float kRitusShort = 0.005f;      // HORA at zero, seconds a cycle
constexpr float kRitusLong = 30.f;         // HORA at full
constexpr float kRitusVolts = 8.f;         // VIS at full
constexpr float kRitusCurve = 3.f;         // FORMA at an end: the long segment's exponent is 1 + this
constexpr float kChaosOct = 1.5f;          // CHAOS at full: each cycle's length, octaves either way
constexpr float kChaosForma = 0.5f;        // its shape, either way
constexpr float kChaosHeight = 0.5f;       // its height, down by up to this share
constexpr float kChaosVolts = 5.f;         // each destination's own offset, either way
constexpr float kChaosGlide = 0.005f;      // the offsets move to their next value over this
constexpr int kDestinations = 6;           // TONES, ACT, TIME, DECAY, FILTER, ABSORB

// ------------------------------------------------------------------- laws

inline float clamp(float x, float lo, float hi) { return std::min(std::max(x, lo), hi); }

inline float smoothstep(float x) {
    x = clamp(x, 0.f, 1.f);
    return x * x * (3.f - 2.f * x);
}

// One pole coefficient for a corner frequency, per sample.
inline float poleHz(float hz, float sr) { return 1.f - std::exp(-2.f * kPi * hz / sr); }
inline float poleTau(float tau, float sr) { return 1.f - std::exp(-1.f / (tau * sr)); }

// TIME's knob (0 CCW .. 1 CW) as octaves of delay above the shortest.
inline float timeOctaves() { return std::log2(kTimeLong / kTimeShort); }
inline float timeSeconds(float knob) { return kTimeShort * std::exp2(knob * timeOctaves()); }
inline float timeKnob(float seconds) {
    return std::log2(std::max(seconds, 1e-6f) / kTimeShort) / timeOctaves();
}
// TIME CV and TIME UNITY: 10 V the whole knob.
inline float timeOctPerVolt() { return timeOctaves() / 10.f; }

inline float filterOctaves() { return std::log2(kFilterHi / kFilterLo); }
inline float filterHz(float knob) { return kFilterLo * std::exp2(knob * filterOctaves()); }
inline float filterKnob(float hz) { return std::log2(std::max(hz, 1e-3f) / kFilterLo) / filterOctaves(); }
inline float absorbHz(float a) { return kAbsorbLo * std::pow(kAbsorbHi / kAbsorbLo, a); }
inline float absorbQ(float a) { return kAbsorbQLo + (kAbsorbQHi - kAbsorbQLo) * a; }

inline float decayGain(float d) { return kDecayMax * std::pow(clamp(d, 0.f, 1.f), kDecayLaw); }

inline float horaSeconds(float k) { return kRitusShort * std::pow(kRitusLong / kRitusShort, k); }
inline float horaKnob(float s) { return std::log(s / kRitusShort) / std::log(kRitusLong / kRitusShort); }

// One cycle of the ritus at phase t (0..1) for a shape f (-1..1): left an
// instant rise and a long concave fall (a strike), centre a straight rise
// and fall, right a long convex swell and an instant cut. The long segment
// bends more the further f is from the centre.
inline float ritusShape(float t, float f) {
    f = clamp(f, -1.f, 1.f);
    float a = 0.5f * (1.f + f);                 // the rise's share of the cycle
    float k = 1.f + kRitusCurve * std::fabs(f);
    if (t < a) return std::pow(t / a, f > 0.f ? k : 1.f);
    float u = (t - a) / std::max(1e-6f, 1.f - a);
    return std::pow(clamp(1.f - u, 0.f, 1.f), f < 0.f ? k : 1.f);
}

inline float tonicHz(float knob) { return kTonicLo * std::pow(kTonicHi / kTonicLo, knob); }
inline float tonicKnob(float hz) { return std::log(hz / kTonicLo) / std::log(kTonicHi / kTonicLo); }

// LEVEL: (2k)^2, unity at noon, +12 dB at full.
inline float levelGain(float k) { return 4.f * k * k; }

// The output: linear to 6 V, then a tanh with a matching slope toward 10 V.
inline float softLimit(float v) {
    float a = std::fabs(v);
    if (a <= 6.f) return v;
    float y = 6.f + 4.f * std::tanh((a - 6.f) / 4.f);
    return v < 0.f ? -y : y;
}

// ---------------------------------------------------------------- filters

// Trapezoidal state-variable filter (Zavalishin), low and high outputs.
struct Svf {
    float ic1 = 0.f, ic2 = 0.f;
    float g = 0.f, k = 1.f, a1 = 0.f, a2 = 0.f, a3 = 0.f;
    void copyCoefficients(const Svf& o) {
        g = o.g; k = o.k; a1 = o.a1; a2 = o.a2; a3 = o.a3;
    }
    void set(float hz, float q, float sr) {
        g = std::tan(kPi * clamp(hz, 1.f, 0.45f * sr) / sr);
        k = 1.f / q;
        a1 = 1.f / (1.f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }
    // returns the low-pass; hp gets the high-pass
    float process(float x, float& hp) {
        float v3 = x - ic2;
        float v1 = a1 * ic1 + a2 * v3;
        float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.f * v1 - ic1;
        ic2 = 2.f * v2 - ic2;
        hp = x - k * v1 - v2;
        return v2;
    }
    void reset() { ic1 = ic2 = 0.f; }
};

// Direct form II transposed biquad low-pass.
struct Biquad {
    float b0 = 1.f, b1 = 0.f, b2 = 0.f, a1 = 0.f, a2 = 0.f, z1 = 0.f, z2 = 0.f;
    void lowpass(float hz, float q, float sr) {
        float w = 2.f * kPi * clamp(hz, 1.f, 0.49f * sr) / sr;
        float c = std::cos(w), alpha = std::sin(w) / (2.f * q);
        float n = 1.f / (1.f + alpha);
        b0 = 0.5f * (1.f - c) * n;
        b1 = (1.f - c) * n;
        b2 = b0;
        a1 = -2.f * c * n;
        a2 = (1.f - alpha) * n;
    }
    float process(float x) {
        float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void reset() { z1 = z2 = 0.f; }
};

// A one-pole glide that starts where it is first told to be.
struct Glide {
    float y = 0.f;
    bool set = false;
    float operator()(float x, float a) {
        if (!set) {
            y = x;
            set = true;
        }
        return y += a * (x - y);
    }
};

struct OnePole {
    float a = 1.f, y = 0.f;
    float lp(float x) { return y += a * (x - y); }
    float hp(float x) { return x - lp(x); }
};

// ----------------------------------------------------------------- the chip

// A PT2399 clocked one bit per RAM tick: second-order leaky delta-sigma into
// a ring of kRamBits bits, read at three places, each with its own one-pole
// demodulator. The clock is the delay: kRamBits / seconds bits a second.
struct Chip {
    bool tracking = false;              // the filters follow the clock (menu)
    float lastFc = -1.f;                // the low-passes are set for this
    std::vector<uint32_t> ram;
    int write = 0;                      // the oldest bit, next to be replaced
    int readMid = 0, readShort = 0;     // the two shorter taps, kept in step with it
    float i1 = 0.f, i2 = 0.f;
    float fb = -kDacLevel;              // the last bit, as the DAC puts it back
    float demod[3] = {};
    float smooth[3] = {};               // the output filter's first pole, per tick
    float prevIn = 0.f;
    double phase = 0.0;
    float sr = 48000.f;
    uint32_t rng = 0x9e3779b9u;
    float ditherPrev = 0.f;
    double lastRate = -1.0;             // the coefficients below are for this clock
    float alpha = 0.f, beta = 0.f;
    Biquad pre, postTap[3];             // the output low-pass, per tap
    OnePole prePole;

    Chip() {
        ram.assign((kRamBits + 31) / 32, 0u);
        reset();
    }

    void setSampleRate(float s) {
        sr = s;
        setLowpasses(kChipFilterHz);
        lastRate = -1.0;
    }

    void setLowpasses(float fc) {
        if (fc == lastFc) return;
        pre.lowpass(fc, 0.9f, sr);
        for (Biquad& b : postTap) b.lowpass(fc, 0.707f, sr);
        prePole.a = poleHz(fc, sr);
        lastFc = fc;
    }

    void setTracking(bool t) {
        if (t == tracking) return;
        tracking = t;
        lastRate = -1.0;                // work the filters out again
    }

    // An idle modulator writes ones and zeros in turn; a RAM of zeros would
    // decode to -kDacLevel and thump on the first pass.
    void reset() {
        std::fill(ram.begin(), ram.end(), 0x55555555u);
        write = 0;
        readMid = kRamBits - (int)std::lround(kTapMid * kRamBits);
        readShort = kRamBits - (int)std::lround(kTapShort * kRamBits);
        i1 = i2 = 0.f;
        fb = -kDacLevel;
        for (float& d : demod) d = 0.f;
        for (float& d : smooth) d = 0.f;
        prevIn = 0.f;
        phase = 0.0;
        ditherPrev = 0.f;
        lastRate = -1.0;
        lastFc = -1.f;
        pre.reset();
        for (Biquad& b : postTap) b.reset();
        prePole.y = 0.f;
    }

    int bitAt(int i) const { return (ram[(size_t)(i >> 5)] >> (i & 31)) & 1u; }
    // A bit as the DAC puts it out. A table, not `b ? +l : -l`: the bits are
    // close to random, and a branch on them is mispredicted half the time.
    static float level(int b) {
        static const float l[2] = {-kDacLevel, kDacLevel};
        return l[b];
    }

    float dither() {
        rng ^= rng << 13;
        rng ^= rng >> 17;
        rng ^= rng << 5;
        float u = float(int32_t(rng)) * (1.f / 2147483648.f);
        float d = (u - ditherPrev) * 0.01f;
        ditherPrev = u;
        return d;
    }

    // The textbook second-order loop (Candy), noise shaped by (1 - z^-1)^2,
    // so its in-band noise falls 15 dB per doubling of the bit rate: clean at
    // the short end, an avalanche once the bit rate nears the band.
    //
    // It is the costly part: up to 37 ticks a sample, each waiting on the
    // last. So no branch on the bit (the feedback is the sign of i2, copied
    // onto the DAC level), and the integrators' leak, which keeps a loop
    // driven past its range from winding up for good, is applied once a
    // sample in process() rather than here.
    void tick(float in) {
        i1 += (in + dither()) - fb;
        i2 += i1 - fb;
        fb = std::copysign(kDacLevel, i2);
        int bit = i2 >= 0.f;
        // the short and mid taps, then the oldest bit swapped for the newest
        int bs = bitAt(readShort), bm = bitAt(readMid);
        uint32_t& word = ram[(size_t)(write >> 5)];
        int sh = write & 31;
        int bl = (word >> sh) & 1u;
        word = (word & ~(1u << sh)) | (uint32_t(bit) << sh);
        if (++write == kRamBits) write = 0;
        if (++readMid == kRamBits) readMid = 0;
        if (++readShort == kRamBits) readShort = 0;
        demod[0] += alpha * (level(bl) - demod[0]);
        demod[1] += alpha * (level(bm) - demod[1]);
        demod[2] += alpha * (level(bs) - demod[2]);
        smooth[0] += beta * (demod[0] - smooth[0]);
        smooth[1] += beta * (demod[1] - smooth[1]);
        smooth[2] += beta * (demod[2] - smooth[2]);
    }

    // One sample in, three taps out (full, mid, short), each scaled back to
    // the loop's units. `seconds` is the delay at this sample.
    void process(float x, float seconds, float out[3]) {
        double rate = double(kRamBits) / double(seconds);
        double step = rate / double(sr);
        // The chip's output is analog: the demodulator and the first pole of
        // the output filter run at the bit rate, so the modulator's noise
        // above the sample rate is filtered before it is decimated, not
        // folded into the band. The poles are worked out again only when the
        // clock moves.
        if (rate != lastRate) {
            float fc = tracking ? std::min(kChipFilterHz, kTrackShare * float(rate)) : kChipFilterHz;
            setLowpasses(fc);
            alpha = 1.f - (float)std::exp(-2.0 * 3.14159265358979 * std::min(kDemodHz, fc) / rate);
            beta = 1.f - (float)std::exp(-2.0 * 3.14159265358979 * fc / rate);
            lastRate = rate;
        }
        float u = pre.process(x);
        u = prePole.lp(u);
        u = kDacLevel * kChipHeadroom * std::tanh(kChipDrive * u);
        float acc0 = 0.f, acc1 = 0.f, acc2 = 0.f;
        int n = 0;
        phase += step;
        if (phase >= 1.0) {
            // The input is interpolated across the sample: the first tick
            // falls at (step - phase + 1) / step of the way from the last
            // sample to this one, and each tick after it 1 / step further.
            float slope = float(1.0 / step) * (u - prevIn);
            float in = u - float(phase - 1.0) * slope;
            while (phase >= 1.0) {
                phase -= 1.0;
                tick(in);
                acc0 += smooth[0];
                acc1 += smooth[1];
                acc2 += smooth[2];
                in += slope;
                n++;
            }
            // the leak, 0.9999 a tick, for this sample's ticks at once
            float leak = 1.f - 1e-4f * float(n);
            i1 *= leak;
            i2 *= leak;
        }
        prevIn = u;
        if (n) {
            float k = 1.f / (float(n) * kChipGain);
            out[0] = acc0 * k;
            out[1] = acc1 * k;
            out[2] = acc2 * k;
        } else {
            for (int k = 0; k < 3; k++) out[k] = smooth[k] / kChipGain;
        }
    }
};

// ----------------------------------------------------------------- the Tones

// The triangle core and its shapes. `phase` is the core's, 0..1; `count`
// counts its cycles, for the dividers.
struct Tones {
    double phase = 0.0;
    uint32_t count = 0;
    Biquad dec1, dec2;                  // the 4x decimator, fourth order
    OnePole subHp;
    float sr = 48000.f;

    void setSampleRate(float s) {
        sr = s;
        float os = sr * kOversample;
        float fc = std::min(18000.f, 0.4f * sr);
        dec1.lowpass(fc, 0.5412f, os);
        dec2.lowpass(fc, 1.3066f, os);
        subHp.a = poleHz(kSubHpHz, sr);
    }

    static float skewTri(float p, float rise) {
        return p < rise ? -1.f + 2.f * p / rise : 1.f - 2.f * (p - rise) / (1.f - rise);
    }
    // A triangle folded back at +-1, as many times as it takes.
    static float foldTri(float x) {
        float y = std::fmod(x + 1.f, 4.f);
        if (y < 0.f) y += 4.f;
        return y < 2.f ? y - 1.f : 3.f - y;
    }

    // A pulse of width w with its DC taken out and its RMS made one, so the
    // sweep changes the colour and not the level.
    // It is high at the end of the cycle, where the saw is, so the two are
    // correlated and the crossfade between them does not dip.
    static float pulse(float p, float w) {
        return ((p >= 1.f - w ? 1.f : -1.f) - (2.f * w - 1.f)) / (2.f * std::sqrt(w * (1.f - w)));
    }
    // pulse+sub: the octave-down square is uncorrelated with the pulse over
    // two cycles, so their mix has RMS sqrt(0.6^2 + 0.4^2)
    static float pulseSub(float p, float w, float sub2) {
        return (0.6f * pulse(p, w) + 0.4f * sub2) * (1.f / 0.7211f);
    }
    // Every shape is brought to the triangle's RMS, 1/sqrt(3). The saw and
    // the pulse+sub are correlated (both high late in the cycle), so they
    // crossfade linearly; the pulse+sub and the fold are close to
    // uncorrelated, and cross at equal power, where a linear fade would dip
    // 3 dB at its middle.
    float shape(float p, uint32_t cyc, float v) const {
        const float kTriRms = 0.57735f;
        float sub2 = ((cyc & 1u) ? 1.f : -1.f);
        if (v < 1.f) return skewTri(p, 0.5f + 0.47f * v);
        if (v < 2.f) {
            float saw = skewTri(p, 0.97f);
            float b = kTriRms * pulseSub(p, 0.5f - 0.4f * (v - 1.f), sub2);
            return saw + (b - saw) * smoothstep((v - 1.f) / kXfade);
        }
        float b = kTriRms * pulseSub(p, 0.1f, sub2);
        float g = 1.f + 4.f * (v - 2.f);
        // a folded triangle keeps the triangle's RMS at any gain; the square
        // under it is one
        float c = kTriRms * (0.6f * foldTri(g * skewTri(p, 0.5f)) * 1.7321f + 0.4f * (p >= 0.5f ? 1.f : -1.f))
                  * (1.f / 0.7211f);
        float x = 0.5f * kPi * smoothstep((v - 2.f) / kXfade);
        return b * std::cos(x) + c * std::sin(x);
    }

    // Advances one sample at hz; returns the shaped tone, and the core
    // triangle and SUB, all in units of 5 V.
    float process(float hz, float v, float& core, float& sub) {
        double inc = double(clamp(hz, 0.f, 0.45f * sr)) / (double(sr) * kOversample);
        float y = 0.f;
        for (int i = 0; i < kOversample; i++) {
            phase += inc;
            if (phase >= 1.0) {
                phase -= 1.0;
                count++;
            }
            y = dec2.process(dec1.process(shape((float)phase, count, v)));
        }
        float p = (float)phase;
        core = skewTri(p, 0.5f);
        float s3 = (float(count % 3u) + p) / 3.f < 0.5f ? 1.f : -1.f;
        float s4 = (float(count % 4u) + p) / 4.f < 0.5f ? 1.f : -1.f;
        sub = subHp.hp(0.6f * s3 + 0.4f * s4);
        return y;
    }

    void reset() {
        phase = 0.0;
        count = 0;
        dec1.reset();
        dec2.reset();
        subHp.y = 0.f;
    }
};

// ---------------------------------------------------------------- the ritus

// A looping or one-shot envelope. Each cycle draws its own length, shape and
// height from CHAOS, and an offset for each destination; the offsets glide
// to their new value so a cycle's start is not a step.
struct Ritus {
    float phase = 0.f;          // 0..1 through the cycle
    bool running = false;       // false: a one-shot that has ended, or not begun
    bool started = false;       // the first sample has been seen
    float seconds = 0.4f, forma = 0.f, height = 1.f;
    float offset[kDestinations] = {}, offsetTarget[kDestinations] = {};
    uint32_t rng = 0x2545f491u;
    float glideA = 0.f;

    float uniform() {           // -1..1
        rng ^= rng << 13;
        rng ^= rng >> 17;
        rng ^= rng << 5;
        return float(int32_t(rng)) * (1.f / 2147483648.f);
    }

    void draw(float hora, float forma0, float chaos) {
        seconds = clamp(horaSeconds(hora) * std::exp2(chaos * kChaosOct * uniform()), kRitusShort, 2.f * kRitusLong);
        forma = clamp(forma0 + chaos * kChaosForma * uniform(), -1.f, 1.f);
        height = 1.f - chaos * kChaosHeight * std::fabs(uniform());
        for (int k = 0; k < kDestinations; k++) offsetTarget[k] = chaos * kChaosVolts * uniform();
    }

    // Advances one sample; returns 0..1 and sets `cast` on a cycle's start.
    float process(float hora, float forma0, float chaos, bool loop, bool trigger, float dt, bool& cast) {
        cast = false;
        // a looping ritus begins on the first sample; a one-shot waits
        if (!started) {
            started = true;
            trigger = trigger || loop;
        }
        if (trigger) {
            phase = 0.f;
            running = true;
            draw(hora, forma0, chaos);
            cast = true;
        } else if (running) {
            phase += dt / seconds;
            if (phase >= 1.f) {
                if (loop) {
                    phase -= std::floor(phase);
                    draw(hora, forma0, chaos);
                    cast = true;
                } else {
                    phase = 1.f;
                    running = false;
                }
            }
        } else if (loop) {
            // switched to loop after a one-shot ended
            running = true;
            phase = 0.f;
            draw(hora, forma0, chaos);
            cast = true;
        }
        for (int k = 0; k < kDestinations; k++) offset[k] += glideA * (offsetTarget[k] - offset[k]);
        return running ? height * ritusShape(phase, forma) : 0.f;
    }
};

// --------------------------------------------------------------- the engine

// Knob positions as the panel has them, CV in volts.
struct Controls {
    // the Tones
    float tonic = 0.49738333f;  // 0..1, 20 Hz .. 10 kHz; 440 Hz
    float fine = 0.f;           // -1..1, +-6 semitones
    float tones = 0.2f;         // 0..1 over the three shapes; the soft side
    float tonesAtv = 0.f;       // -1..1
    float tonicMod = 0.f;       // 0..1, the combo
    float voct = 0.f, tonesCv = 0.f, tonicModIn = 0.f;
    bool tonicModPatched = false;
    // Activation and the input
    float constant = 0.5f;      // 0..1
    float interf = 0.f;         // 0..1
    float actAtv = 0.f;         // -1..1
    float actCv = 0.f;
    float level = 0.5f;         // 0..1, unity at noon
    bool inputPatched = false;
    // the experiment
    float time = 0.5f;          // 0 CCW (short) .. 1 CW (long)
    float timeFine = 0.f;       // -1..1
    float timeMod = 0.f;        // 0..1
    float timeAtv = 0.f;        // -1..1
    float timeModIn = 0.f, timeCv = 0.f;
    bool timeModPatched = false;    // unpatched, TIME MOD reads SUB
    float decay = 0.5f, decayAtv = 0.f, decayCv = 0.f;
    float filter = 0.75f, filterAtv = 0.f, filterCv = 0.f;
    float absorb = 0.2f, absorbAtv = 0.f, absorbCv = 0.f;
    float blend = 0.7f, blendCv = 0.f;    // toward the experiment
    bool blendPatched = false;
    // The six attenuverted CVs, in this order: TONES, ACT, TIME, DECAY,
    // FILTER, ABSORB. A jack left empty reads the ritus.
    bool patched[kDestinations] = {};
    // the ritus
    float hora = 0.7f;          // 0..1, 5 ms .. 30 s; 2.2 s
    float forma = 0.f;          // -1..1
    float chaos = 0.f;          // 0..1
    float vis = 1.f;            // 0..1, 8 V at full
    bool loop = false;          // semel: once, until invoca
    bool invoca = false;        // a trigger, this sample
    // the context menu
    bool absorbParallel = false;    // terra on the heard path only, not in the loop
    bool chipTracking = false;      // the chip's filters follow the clock
    bool shortDelays = false;       // CV may take the delay under solve's end
    bool inputReplaces = true;      // a patched input mutes the tones
    bool filterDry = true;          // the heard dry through the chip's low-passes and separatio
    bool ignisOnInput = true;       // ignis (and all that moves it) the input's VCA too
    bool daemonGate = false;        // daemon: the echoes' peaks cut, or their envelope gates
};

enum Destination { DEST_TONES, DEST_ACT, DEST_TIME, DEST_DECAY, DEST_FILTER, DEST_ABSORB };

// Volts.
struct Output {
    float out = 0.f, core = 0.f, sub = 0.f, cv = 0.f, interference = 0.f, ritus = 0.f;
    bool cast = false;          // the ritus began a cycle
};

// What the probe wants to see inside.
struct Probe {
    float seconds = 0.f, filterHz = 0.f, absorbHz = 0.f, gain = 0.f, act = 0.f, wet = 0.f;
    float hz = 0.f;
};

// The state as it reaches the engine, CV and ritus included, each on its
// knob's own 0..1 travel: what the glass reads.
struct State {
    float tonic = 0.f, tones = 0.f, act = 0.f, time = 0.f, decay = 0.f, filter = 0.f, absorb = 0.f;
};

struct Engine {
    float sr = 48000.f;
    Chip chip;
    Tones tones;
    OnePole tapLp, tapHp;
    Svf filter[3], absorb[3];             // one pair per tap
    Biquad dryChip[2];                    // the menu's filtered dry: the chip's two low-passes
    Svf dryFilter;                        // and separatio
    OnePole tonicAc, timeAc;
    OnePole envHp, interfHp, interfSlew;
    float env = 0.f;
    float tapEnv[2][2] = {};            // the full tap's and the short tap's, two poles each
    float tapEnvA = 0.f;
    bool interfHigh = false;
    float envA = 0.f, envR = 0.f;
    float timeTauA = 0.f, knobA = 0.f;
    Glide gFilter, gAbsorb, gGain, gBlend, gLevel, gConstant, gTonesOn, gDryFiltered, gIgnisOnInput;
    float timeKnobSm = -1.f;            // smoothed TIME + FINE, octaves; <0 = unset
    float loop = 0.f;                   // DECAY x a, fed back next sample
    float interference = 0.f;           // last sample's, in volts
    float cutHold = 0.f, cutSamples = 0.f;  // daemon's cuts: samples left, and the hold
    float gateEnv = 0.f, gateA = 0.f, gateR = 0.f;
    bool gateShut = false;
    float wetPrev = 0.f;                // last sample's wet, in units of 5 V
    Ritus ritus;
    float cvIn[kDestinations] = {};     // what each attenuverter reads, volts
    Probe probe;
    State state;

    Engine() { setSampleRate(48000.f); }

    void setSampleRate(float s) {
        sr = s;
        chip.setSampleRate(sr);
        tones.setSampleRate(sr);
        tapLp.a = poleHz(kTapLpHz, sr);
        tapHp.a = poleHz(kTapHpHz, sr);
        tonicAc.a = poleHz(kAcHz, sr);
        timeAc.a = poleHz(kAcHz, sr);
        envHp.a = poleHz(kEnvHpHz, sr);
        interfSlew.a = poleHz(kInterfSlewHz, sr);
        interfHp.a = poleHz(kInterfHpHz, sr);
        tapEnvA = poleHz(kTapEnvHz, sr);
        envA = poleTau(kEnvAttack, sr);
        envR = poleTau(kEnvRelease, sr);
        timeTauA = poleTau(kTimeTau, sr);
        knobA = poleTau(kKnobTau, sr);
        cutSamples = kCutHold * sr;
        gateA = poleTau(kGateAttack, sr);
        gateR = poleTau(kGateRelease, sr);
        ritus.glideA = poleTau(kChaosGlide, sr);
        for (Biquad& b : dryChip) b.lowpass(kChipFilterHz, 0.707f, sr);
    }

    void reset() {
        chip.reset();
        tones.reset();
        tapLp.y = tapHp.y = 0.f;
        for (int k = 0; k < 3; k++) {
            filter[k].reset();
            absorb[k].reset();
        }
        tonicAc.y = timeAc.y = envHp.y = interfHp.y = interfSlew.y = 0.f;
        env = 0.f;
        for (auto& t : tapEnv) t[0] = t[1] = 0.f;
        interfHigh = false;
        timeKnobSm = -1.f;
        gFilter = gAbsorb = gGain = gBlend = gLevel = gConstant = gTonesOn = gDryFiltered = gIgnisOnInput = Glide();
        for (Biquad& b : dryChip) b.reset();
        dryFilter.reset();
        loop = 0.f;
        interference = 0.f;
        wetPrev = 0.f;
        cutHold = gateEnv = 0.f;
        gateShut = false;
        ritus.phase = 0.f;
        ritus.running = false;
        ritus.started = false;
        for (int k = 0; k < kDestinations; k++) ritus.offset[k] = ritus.offsetTarget[k] = 0.f;
    }

    // How much of the source daemon cuts this sample, 0..1, from last
    // sample's echoes. The gate's envelope runs either way, so a switch in
    // the menu finds it where the echoes are.
    float daemonCut(const Controls& c) {
        float d = c.interf, r = std::fabs(wetPrev);
        gateEnv += (r > gateEnv ? gateA : gateR) * (r - gateEnv);
        if (c.daemonGate) {
            float hi = kGateHi * (1.f - kGateHiSpan * d);
            if (gateEnv > hi) gateShut = true;
            else if (gateEnv < kGateLoShare * hi) gateShut = false;
            return gateShut ? std::min(1.f, 2.f * d) : 0.f;
        }
        if (d > 0.f && r > kCutThrLo + kCutThrSpan * (1.f - d)) cutHold = cutSamples;
        if (cutHold <= 0.f) return 0.f;
        cutHold -= 1.f;
        return std::min(1.f, 4.f * d);
    }

    // The delay this sample, from the knobs and the CV.
    float delaySeconds(const Controls& c, float subVolts) {
        float knob = c.time * timeOctaves() + c.timeFine * kFineOct;
        if (timeKnobSm < 0.f) timeKnobSm = knob;
        timeKnobSm += timeTauA * (knob - timeKnobSm);
        float modIn = c.timeModPatched ? c.timeModIn : subVolts;
        float mod = timeAc.hp(modIn);
        // fluxus keeps its sign from when solve ran the other way: umbra high
        // still shortens the delay
        float oct = timeKnobSm + c.timeAtv * cvIn[DEST_TIME] * timeOctPerVolt()
                    - c.timeMod * mod / kFullScale * kTimeModOct;
        // The glass leaves out fluxus, as it leaves out mercurius on the
        // pitch: normalled to umbra it shakes the time at audio rate, and the
        // family would change with every cycle of the sub. The ritus and CV
        // stay in, so the glass moves when they do.
        float set = timeKnobSm + c.timeAtv * cvIn[DEST_TIME] * timeOctPerVolt();
        state.time = clamp(set / timeOctaves(), 0.f, 1.f);
        return clamp(kTimeShort * std::exp2(oct), c.shortDelays ? kTimeShortest : kTimeMin, kTimeMax);
    }

    Output process(const Controls& c, float inVolts) {
        Output o;

        // the ritus, and what each attenuverted CV reads
        float r = ritus.process(c.hora, c.forma, c.chaos, c.loop, c.invoca, 1.f / sr, o.cast);
        o.ritus = kRitusVolts * clamp(c.vis, 0.f, 1.f) * r;
        const float jack[kDestinations] = {c.tonesCv, c.actCv, c.timeCv, c.decayCv, c.filterCv, c.absorbCv};
        for (int k = 0; k < kDestinations; k++)
            cvIn[k] = c.patched[k] ? jack[k] : o.ritus + ritus.offset[k];

        // the Tones
        // Strega's two Interference knobs are fed by the experiment's own
        // audio, last sample's wet: the loop modulating its source at audio
        // rate is the crackle and the dropouts. The INTERFERENCE jack is a
        // different, slower signal, for patching.
        float acIn = tonicAc.hp(c.tonicModPatched ? c.tonicModIn : 0.f);
        float fm = c.tonicModPatched ? c.tonicMod * acIn
                                     : c.tonicMod * kTonicModOct * wetPrev;
        float hz = tonicHz(c.tonic) * std::exp2(c.fine * kTonicFineSemis / 12.f + c.voct + fm);
        float te = clamp(c.tones + c.tonesAtv * cvIn[DEST_TONES] / 10.f, 0.f, 1.f);
        float v = 3.f * te;
        float core, sub;
        float tone = tones.process(hz, v, core, sub);
        o.core = kFullScale * core;
        o.sub = kFullScale * sub;

        // Activation, the input, the dry path
        float actSet = gConstant(c.constant, knobA) + c.actAtv * cvIn[DEST_ACT] / kFullScale;
        float act = clamp(actSet, 0.f, 1.f) * (1.f - daemonCut(c));
        // The menu's "replaces": a patched input mutes the tones, faded as a
        // knob is, so the experiment hears the input alone.
        float tonesOn = gTonesOn(c.inputReplaces && c.inputPatched ? 0.f : 1.f, knobA);
        // The menu's ignis on prima: activation is the input's VCA as well as
        // the tones', so its CV, the ritus and daemon move the input too.
        float inGain = 1.f + gIgnisOnInput(c.ignisOnInput ? 1.f : 0.f, knobA) * (act - 1.f);
        float dry = inVolts / kFullScale * levelGain(gLevel(c.level, knobA)) * inGain + tone * act * tonesOn;

        // the chip and its taps
        float seconds = delaySeconds(c, o.sub);
        float tap[3];
        chip.setTracking(c.chipTracking);
        chip.process(dry + loop, seconds, tap);
        tap[1] = tapLp.lp(tap[1]);
        tap[2] = tapHp.hp(tap[2]);

        // FILTER, then ABSORB
        float f = clamp(gFilter(c.filter * filterOctaves(), knobA) + c.filterAtv * cvIn[DEST_FILTER], -2.f,
                        filterOctaves() + 2.f);
        float fHz = kFilterLo * std::exp2(f);
        float ab = clamp(gAbsorb(c.absorb, knobA) + c.absorbAtv * cvIn[DEST_ABSORB] / 10.f, 0.f, 1.f);
        float aHz = absorbHz(ab);
        filter[0].set(fHz, kFilterQ, sr);
        absorb[0].set(aHz, absorbQ(ab), sr);
        float fb = 0.f, wet = 0.f;
        for (int k = 0; k < 3; k++) {
            if (k) {
                filter[k].copyCoefficients(filter[0]);
                absorb[k].copyCoefficients(absorb[0]);
            }
            float unusedHp, a;
            float lp = filter[k].process(chip.postTap[k].process(tap[k]), unusedHp);
            absorb[k].process(lp, a);
            if (k != 1) {
                float* e = tapEnv[k ? 1 : 0];
                e[0] += tapEnvA * (std::fabs(a) - e[0]);
                e[1] += tapEnvA * (e[0] - e[1]);
            }
            // In the loop (as built) terra shapes what comes round, and its
            // resonance can build pass after pass; parallel, the loop takes
            // separatio's output and terra shapes only what is heard (the
            // manual's "presented for blending").
            fb += kTapFeedback[k] * (c.absorbParallel ? lp : a);
            wet += kTapOut[k] * a;
        }

        // DECAY
        float de = clamp(gGain(c.decay, knobA) + c.decayAtv * cvIn[DEST_DECAY] / 10.f, 0.f, 1.f);
        float g = decayGain(de);
        loop = g * fb;

        // CV OUT and INTERFERENCE
        float rect = std::fabs(wet);
        env += (rect > env ? envA : envR) * (rect - env);
        o.cv = kFullScale * std::tanh(kEnvGain * envHp.hp(env));
        float d = interfHp.hp(tapEnv[0][1] - tapEnv[1][1]);
        float h = std::max(kInterfHystFloor, kInterfHyst * 0.5f * (tapEnv[0][1] + tapEnv[1][1]));
        if (interfHigh ? d < -h : d > h) interfHigh = !interfHigh;
        interference = kFullScale * interfSlew.lp(interfHigh ? 1.f : -1.f);
        o.interference = interference;
        wetPrev = wet;

        // BLEND
        float bk = gBlend(c.blend, knobA);
        float b = c.blendPatched ? bk * clamp(c.blendCv / kFullScale, 0.f, 1.f) : bk;
        // The menu's filtered dry: what is heard of the dry path goes through
        // what the first repeat does, the chip's fixed low-passes going in and
        // coming out and separatio, so coniunctio blends two sounds of one
        // colour. The loop still takes the dry as it is. The filters always
        // run, and the switch fades, so it does not click.
        dryFilter.copyCoefficients(filter[0]);
        float unusedDryHp;
        float dryLp = dryFilter.process(dryChip[1].process(dryChip[0].process(dry)), unusedDryHp);
        float heard = dry + gDryFiltered(c.filterDry ? 1.f : 0.f, knobA) * (dryLp - dry);
        o.out = softLimit(kFullScale * (heard + b * (wet - heard)));

        probe.seconds = seconds;
        probe.filterHz = fHz;
        probe.absorbHz = aHz;
        probe.gain = g;
        probe.act = act;
        probe.wet = wet;
        probe.hz = hz;
        // the pitch as set, without mercurius: it moves the pitch at audio
        // rate with the loop's own output, and the glass would follow it
        float setHz = tonicHz(c.tonic) * std::exp2(c.fine * kTonicFineSemis / 12.f + c.voct);
        state.tonic = clamp(tonicKnob(setHz), 0.f, 1.f);
        state.tones = te;
        state.act = clamp(actSet, 0.f, 1.f);
        state.decay = de;
        state.filter = clamp(f / filterOctaves(), 0.f, 1.f);
        state.absorb = ab;
        return o;
    }
};

}  // namespace venefica
