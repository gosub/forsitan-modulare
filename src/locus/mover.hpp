// locus - a moving source: Doppler, distance, the ground reflection and the
// pass-by geometry, shared by Traffic, Train and Aircraft; and the Pd
// building blocks and the car engine those three are made of.
//
// The listener stands at the origin, ears 1.6 m above the ground; x runs
// left to right in front of them, y away from them, z up. The owner sets the
// source's position and velocity every block and calls update(); put()
// takes the source's samples one at a time and writes them, placed, into the
// bus.
//
// Doppler is exact for a source moving in a straight line: the emission
// time is solved from |P - v u| = c u, so u is the travel time of what is
// heard now and P - v u where it came from (the retarded position, which
// every other cue here is taken from too). A fractional delay line carries
// the change of u, so near the listener the pitch sweep, the smearing of
// noise and the ground comb come out of the line itself. Its length is
// u less a constant (the closest the path ever comes, which nothing could
// hear sooner than), squashed softly past 75 ms so the line stays short;
// the part of the shift the squashed line no longer makes is handed back as
// `pitch`, a factor the owner multiplies its oscillator and filter
// frequencies by. Far away, where the shift is nearly constant, the source
// is retuned; close by, the line does it.
//
// Level is a capped, slightly softened inverse law, (ref / r)^0.85, about a
// reference distance the owner gives
// (Farnell ch. 48: a flyover is mostly level and absorption), air absorption
// two one-poles whose cutoff falls exponentially with distance over a length
// the owner gives, and the ground an image source 2 x 1.6 m below the
// listener's ears: the same line read again, a few ms later, darker and
// weaker. As a plane comes over, the path difference shrinks and grows and
// the comb sweeps up and down (Farnell's phasing on approach).
#pragma once

#include "engine.hpp"

namespace locus {

struct Mover {
    enum { kLine = 32768 };   // 0.17 s at 192 kHz
    float line[kLine];
    int w = 0;

    // set by the owner before update(): metres and metres per second
    float x = 0.f, y = 10.f, z = 0.f;
    float vx = 0.f, vy = 0.f, vz = 0.f;

    // what update() works out, for the owner's own use
    float dist = 10.f;     // heard (retarded) distance, m
    float hx = 0.f;        // heard position along x
    float az = 0.f;        // -1 left .. +1 right
    float cosFront = 0.f;  // 1: the source is coming straight at us, -1: going away
    float elev = 0.f;      // sine of the source's elevation seen from the ears
    float pitch = 1.f;     // the Doppler share the line does not make
    float doppler = 1.f;   // the whole Doppler factor, for reference
    bool crossed = false;  // the heard position crossed x = 0 in this block
    int crossAt = 0;       // the sample in the block where it did

    float offset = 0.f;    // seconds of travel the line does not carry
    float dLp = 0.f, dLn = 0.f, dRp = 0.f, dRn = 0.f;  // direct delays, samples
    float rfp = 0.f, rfn = 0.f;                        // the reflection's extra
    float gLp = 0.f, gLn = 0.f, gRp = 0.f, gRn = 0.f;
    float rgp = 0.f, rgn = 0.f;
    OnePole airA, airB, gndL, gndR;
    bool fresh = true;

    static float sound() { return 343.f; }
    // a cheap sinusoid of a phase in cycles, 0..1: -cos(2 pi ph) within 0.1%
    static float sine(float ph) {
        float x = ph < 0.5f ? ph * 4.f - 1.f : 3.f - ph * 4.f; // triangle -1..1
        float y = x * (2.f - std::fabs(x));                    // parabolic sine of x * pi / 2
        return y * (0.775f + 0.225f * std::fabs(y));
    }
    static float ears() { return 1.6f; }
    static float lineMax() { return 0.15f; }
    // the level law: inverse distance softened a little (as Space's is, more
    // gently), so a pass is dramatic without the far approach vanishing
    static float law(float ref, float r) { return std::min(2.5f, std::pow(ref / std::max(r, 1.f), 0.85f)); }

    void reset() {
        std::memset(line, 0, sizeof(line));
        w = 0;
        airA.reset(); airB.reset(); gndL.reset(); gndR.reset();
        dLp = dLn = dRp = dRn = rfp = rfn = 0.f;
        gLp = gLn = gRp = gRn = rgp = rgn = 0.f;
        pitch = doppler = 1.f;
        dist = 10.f; hx = 0.f; az = 0.f; cosFront = 0.f; elev = 0.f;
        crossed = false;
        crossAt = 0;
        fresh = true;
    }

    // A new pass along a path whose closest approach to the ears is `closest`
    // metres. Clears the line: the source starts from silence.
    void begin(float closest) {
        reset();
        offset = std::max(0.f, closest - 0.5f) / sound();
    }

    // Once per block. ref: the distance at which the level is 1. airLen: the
    // distance over which the air takes the top off (cutoff / e). gain: the
    // owner's own factor (directivity, fades). refl: the ground's reflection
    // coefficient. fixedGain >= 0 replaces the distance law.
    void update(const Context& ctx, float ref, float airLen, float gain, float refl, float fixedGain = -1.f) {
        const float c = sound();
        float sr = ctx.sr;
        float pv = x * vx + y * vy + z * vz;
        float p2 = x * x + y * y + z * z;
        float v2 = vx * vx + vy * vy + vz * vz;
        float a = c * c - std::min(v2, 0.8f * c * c);
        float u = (-pv + std::sqrt(std::max(0.f, pv * pv + a * p2))) / a;
        float rx = x - vx * u, ry = y - vy * u, rz = z - vz * u;
        float r = std::max(0.3f, std::sqrt(rx * rx + ry * ry + rz * rz));
        float nx = rx / r, ny = ry / r, nz = rz / r;
        float vn = vx * nx + vy * ny + vz * nz; // > 0 going away
        float du = vn / (c + vn);
        doppler = 1.f - du;

        // the line: u less the offset, squashed softly past lineMax / 2
        float m = lineMax();
        float e = std::max(0.f, u - offset) / m, sat, slope;
        if (u <= offset) { sat = 0.f; slope = 0.f; } // came lower than planned: pitch does it all
        else if (e < 0.5f) { sat = e; slope = 1.f; }
        else {
            float t = std::tanh((e - 0.5f) * 2.f);
            sat = 0.5f + 0.5f * t;
            slope = 1.f - t * t;
        }
        float dLine = m * sat;
        pitch = doppler / std::max(0.2f, 1.f - slope * du);

        float prevX = hx;
        hx = rx;
        dist = r;
        az = clampf(rx / r, -1.f, 1.f);
        elev = nz;
        float sp = std::sqrt(v2);
        cosFront = sp > 0.05f ? -(vx * nx + vy * ny + vz * nz) / sp : 0.f;
        crossed = false;
        if (!fresh && ((prevX < 0.f) != (rx < 0.f))) {
            crossed = true;
            float f = std::fabs(prevX) / std::max(1e-6f, std::fabs(prevX) + std::fabs(rx));
            crossAt = std::min(kBlock - 1, (int)(f * kBlock));
        }

        // placing: far images narrow; the late ear by up to 0.66 ms
        float narrow = az * (1.f - 0.5f * r / (r + 60.f));
        float itd = std::fabs(narrow) * 0.00066f;
        float th = (narrow + 1.f) * 0.25f * kPi;
        float g = fixedGain >= 0.f ? fixedGain : law(ref, r);
        g *= gain;
        dLn = (dLine + (narrow > 0.f ? itd : 0.f)) * sr;
        dRn = (dLine + (narrow < 0.f ? itd : 0.f)) * sr;
        gLn = g * std::cos(th);
        gRn = g * std::sin(th);

        // the ground: an image 2 x ears below the listener
        float iz = rz + 2.f * ears();
        float r2 = std::sqrt(rx * rx + ry * ry + iz * iz);
        rfn = (r2 - r) / c * sr;
        rgn = refl * r / std::max(r2, 0.3f);

        float cut = std::max(150.f, 20000.f * std::exp(-r / std::max(1.f, airLen)));
        airA.setFreq(sr, cut);
        airB.setFreq(sr, cut);
        gndL.setFreq(sr, std::min(cut, 4000.f));
        gndR.setFreq(sr, std::min(cut, 4000.f));

        if (fresh) {
            dLp = dLn; dRp = dRn; rfp = rfn;
            gLp = gLn; gRp = gRn; rgp = rgn;
            fresh = false;
        }
    }

    // 4-point Hermite at d samples behind the newest (d >= 1)
    float read(float d) const {
        d = clampf(d, 1.f, (float)(kLine - 4));
        int i = (int)d;
        float f = d - (float)i;
        float ym1 = line[(w - i) & (kLine - 1)];       // d - 1 (newer)
        float y0 = line[(w - 1 - i) & (kLine - 1)];
        float y1 = line[(w - 2 - i) & (kLine - 1)];
        float y2 = line[(w - 3 - i) & (kLine - 1)];
        float c1 = 0.5f * (y1 - ym1);
        float c2 = ym1 - 2.5f * y0 + 2.f * y1 - 0.5f * y2;
        float c3 = 0.5f * (y2 - ym1) + 1.5f * (y0 - y1);
        return ((c3 * f + c2) * f + c1) * f + y0;
    }

    // linear, for the reflection: a darkened copy needs no better
    float readLin(float d) const {
        d = clampf(d, 0.f, (float)(kLine - 2));
        int i = (int)d;
        float f = d - (float)i;
        float a = line[(w - 1 - i) & (kLine - 1)], b = line[(w - 2 - i) & (kLine - 1)];
        return a + (b - a) * f;
    }

    // Per sample, n the index in the block.
    void put(float s, Bus& b, int n) {
        line[w] = airB.lp(airA.lp(s));
        w = (w + 1) & (kLine - 1);
        float t = (n + 1) * (1.f / kBlock);
        float dl = dLp + (dLn - dLp) * t, dr = dRp + (dRn - dRp) * t;
        float gl = gLp + (gLn - gLp) * t, gr = gRp + (gRn - gRp) * t;
        float l = read(dl), r = read(dr);
        float rg = rgp + (rgn - rgp) * t;
        if (rg > 1e-4f) {
            float rf = rfp + (rfn - rfp) * t;
            l += rg * gndL.lp(readLin(dl + rf));
            r += rg * gndR.lp(readLin(dr + rf));
        }
        b.l[n] += gl * l;
        b.r[n] += gr * r;
        if (n == kBlock - 1) {
            dLp = dLn; dRp = dRn; rfp = rfn;
            gLp = gLn; gRp = gRn; rgp = rgn;
        }
    }

    // How much this source still matters (for a Pool).
    float weight() const { return std::max(gLn, gRn); }
};


// ---------------------------------------------------------------------------
// Pd's own objects, as Farnell's patches use them. Each reproduces the Pd
// vanilla code (d_filter.c, d_osc.c, d_delay.c) so the patches' constants mean
// what they meant there. Prefixed Mv: one translation unit holds every engine.

// floor without the libm call (|x| < 2^31)
inline float mvFloor(float x) { int i = (int)x; return (float)(i - (x < (float)i)); }
// a fast cos(2 pi ph) for a phase in cycles (any real), within 0.1%
inline float mvCos(float ph) {
    ph -= mvFloor(ph);
    return -Mover::sine(ph);
}
inline float mvWrap(float x) { return x - mvFloor(x); }

// lop~: y += k (x - y), k = 2 pi f / sr clipped to 0..1
struct MvLop {
    float y = 0.f, k = 1.f;
    void set(float sr, float hz) { k = clampf(kTwoPi * hz / sr, 0.f, 1.f); }
    float step(float x) { y += k * (x - y); return y; }
    void reset() { y = 0.f; }
};

// hip~ (Pd 0.44 on): w = x + c w', out = (1 + c) / 2 (w - w'), c = 1 - 2 pi f / sr
struct MvHip {
    float last = 0.f, c = 1.f, n = 1.f;
    void set(float sr, float hz) { c = clampf(1.f - kTwoPi * hz / sr, 0.f, 1.f); n = 0.5f * (1.f + c); }
    float step(float x) { float w = x + c * last; float o = n * (w - last); last = w; return o; }
    void reset() { last = 0.f; }
};

// vcf~: a complex one-pole at radius 1 - w / q; bp is its real part, lp the
// imaginary. The centre frequency is a signal, read every sample.
struct MvVcf {
    float re = 0.f, im = 0.f, qinv = 1.f, amp = 1.333f, isr = 1.f;
    void init(float sr, float q) { isr = 1.f / sr; setQ(q); reset(); }
    void setQ(float q) { qinv = q > 0.f ? 1.f / q : 0.f; amp = 2.f - 2.f / (q + 2.f); }
    float bp(float x, float hz) {
        float cyc = clampf(hz * isr, 0.f, 0.49f);
        float r = qinv > 0.f ? std::max(0.f, 1.f - kTwoPi * cyc * qinv) : 0.f;
        float cr = r * mvCos(cyc), ci = r * mvCos(cyc - 0.25f);
        float re2 = re;
        re = amp * (1.f - r) * x + cr * re2 - ci * im;
        im = ci * re2 + cr * im;
        return re;
    }
    void reset() { re = im = 0.f; }
};

// delwrite~ / vd~: a ring read at a fractional delay with Pd's four-point
// interpolation. N is a power of two. Delays are in samples, at least one.
template <int N>
struct MvDelay {
    float buf[N];
    int w = 0;
    MvDelay() { clear(); }
    void clear() { std::memset(buf, 0, sizeof(buf)); w = 0; }
    void push(float x) { buf[w] = x; w = (w + 1) & (N - 1); }
    float vd(float d) const {
        d = clampf(d, 1.f, (float)(N - 4));
        int i = (int)d;
        float f = d - (float)i;
        float a = buf[(w - i) & (N - 1)];      // one newer
        float b = buf[(w - 1 - i) & (N - 1)];
        float c = buf[(w - 2 - i) & (N - 1)];
        float e = buf[(w - 3 - i) & (N - 1)];
        float cb = c - b;
        return b + f * (cb - 0.1666667f * (1.f - f) * ((e - a - 3.f * cb) * f + (e + 2.f * a - 3.f * b)));
    }
};

// ---------------------------------------------------------------------------
// The car engine of Designing Sound practical 22 (fig. 45.8, ENGINES/
// engine003.pd), Farnell's patch re-implemented: the four-stroke engine
// (four-stroke-engine.pd) with its jitter, three overtone exciters behind
// transmission delays, the parabolic body vibration, and the "spacewarping
// nonlinear waveguide exhaust": four delays in a circle whose lengths swing
// in anti-phase once a cycle, so the pipe frequency-modulates what runs
// round it. The 23 sliders are the fields of MvCarSet; their defaults are
// the values the patch is saved with. Generalised to N cylinders (the
// book's conclusion: "modifying the number of cylinders could allow
// motorbikes"), cylinder k at phase offset (N - 1 - k) / N, its fuel jitter
// 5 (k + 1) ms late, as the four of the patch.
//
// What the patch renders and the book does not say: vd~ ignores a creation
// argument, so the four "vd~ b 5..20" width jitters all read the line one
// block late (here: at once); the delread~ phase jitters are 5 ms apart as
// written. The transmission delays of the phasor (300 ms delwrite~ td) are
// taken as the phase f * t back, exact while the speed holds and within the
// line~ glide otherwise.
struct MvCarSet {
    int cyl = 4;
    float mixCyl = 0.8425f, mixPara = 0.9291f;
    float td[3] = {0.1260f, 0.1969f, 0.3858f}; // x 100 ms
    float paraDelay = 0.1417f, warpDelay = 0.3386f, warp = 0.6299f;
    float fb = 0.3228f, l1 = 0.2992f, l2 = 0.6220f, w1 = 0.3780f, w2 = 0.2756f;
    // overtones 1-3: phase, freq, amp
    float otP[3] = {0.6457f, 0.2677f, 0.7323f};
    float otF[3] = {0.2756f, 0.4094f, 0.3701f};
    float otA[3] = {0.0315f, 0.1102f, 0.0945f};
};

struct MvCarEngine {
    enum { kWg = 4096, kJit = 128, kCyl = 8 }; // kWg: 170 ms at the core rate
    MvCarSet set;
    float sr = 48000.f;
    float ph = 0.f;
    float f = 0.f, fTarget = 0.f, fStep = 0.f; int fLeft = 0; // line~ 250 ms
    float width = 2.f, wTarget = 2.f, wStep = 0.f; int wLeft = 0;
    MvLop jl1, jl2, warpLop;
    MvHip cylHip, wgIn, out1, out2;
    // the phase jitter, lowpassed at 20 Hz twice, is kept at block rate:
    // one value a block, read 5 (k + 1) ms late
    float jitRing[kJit];
    int jitW = 0, jitN = 0;
    float jitV[kCyl];
    float tOt[3], tPara = 0.f, tWarp = 0.f, tEnv = 0.f, otK[3], minD = 1.f;
    MvDelay<kWg> e1a, e2a, e1b, e2b;
    float fb1 = 0.f, fb2 = 0.f;
    float jitD[kCyl];

    // The core runs at the host rate over `decim`, 22-24 kHz (it has
    // nothing above 12 kHz worth the CPU: -48 dB in the patch's own render),
    // read back by linear interpolation, one core sample late.
    int decim = 1, phaseD = 0;
    float yPrev = 0.f, yCur = 0.f;
    void init(float rate, const MvCarSet& s) {
        decim = std::max(1, (int)(rate / 24000.f + 0.5f));
        sr = rate / decim; set = s;
        set.cyl = std::max(1, std::min((int)kCyl, set.cyl));
        jl1.set(sr, 20.f); jl2.set(sr, 20.f); warpLop.set(sr, 0.2f);
        cylHip.set(sr, 2.f); wgIn.set(sr, 30.f); out1.set(sr, 200.f); out2.set(sr, 200.f);
        // in blocks of kBlock samples
        for (int k = 0; k < kCyl; k++) jitD[k] = std::min((float)(kJit - 4), 0.005f * (k + 1) * sr / kBlock);
        minD = 64.f * sr / 48000.f;
        for (int i = 0; i < 3; i++) {
            tOt[i] = ms(100.f * set.td[i]) / sr;
            otK[i] = 12.f * set.otP[i] * set.otF[i] / std::max(1e-3f, 1.f - set.otP[i]);
        }
        tPara = ms(100.f * set.paraDelay) / sr;
        tWarp = ms(100.f * set.warpDelay) / sr;
        tEnv = tOt[1] + 64.f / 48000.f;
        reset();
    }
    void reset() {
        ph = 0.f; f = fTarget = 0.f; fLeft = wLeft = 0; width = wTarget = 5.f;
        jl1.reset(); jl2.reset(); warpLop.reset();
        cylHip.reset(); wgIn.reset(); out1.reset(); out2.reset();
        std::memset(jitRing, 0, sizeof(jitRing)); jitW = 0; jitN = 0;
        for (int k = 0; k < kCyl; k++) jitV[k] = 0.f;
        e1a.clear(); e2a.clear(); e1b.clear(); e2b.clear();
        fb1 = fb2 = 0.f;
        phaseD = 0; yPrev = yCur = 0.f;
    }
    // The patch's engine-speed slider, 0..1 = 0..30 Hz of the phasor (one
    // turn = the four strokes, N pulses); larger values run faster than
    // the slider went. jump: start there without the glide.
    float speed = 0.f;
    void setSpeed(float s, bool jump = false) {
        speed = std::max(0.f, s);
        float ft = 30.f * speed;
        float wt = 2.f + 3.f * (1.f - std::min(1.f, speed));
        if (jump) { f = fTarget = ft; width = wTarget = wt; fLeft = wLeft = 0; warpLop.y = speed * set.warp; return; }
        int n = std::max(1, (int)(0.25f * sr));
        if (ft != fTarget) { fTarget = ft; fLeft = n; fStep = (ft - f) / n; }
        if (wt != wTarget) { wTarget = wt; wLeft = n; wStep = (wt - width) / n; }
    }
    // ms to samples, never under one block as vd~ reads
    float ms(float t) const { return std::max(t * 0.001f * sr, minD); }

    // At the host rate. pitch: the Doppler factor, applied to the phasor.
    float step(float white, float pitch = 1.f) {
        if (phaseD == 0) { yPrev = yCur; yCur = core(white, pitch); }
        float t = (float)(phaseD + 1) / (float)decim;
        if (++phaseD >= decim) phaseD = 0;
        return yPrev + (yCur - yPrev) * t;
    }
    // One sample at the core's rate.
    float core(float white, float pitch) {
        if (fLeft > 0) { f += fStep; if (--fLeft == 0) f = fTarget; }
        if (wLeft > 0) { width += wStep; if (--wLeft == 0) width = wTarget; }
        float fr = f * pitch;
        ph += fr / sr;
        ph -= mvFloor(ph);
        // the fuel stream: noise twice lowpassed at 20 Hz, x 0.5 into the
        // firing phase (5 ms per cylinder later), x 10 into the pulse width
        float n = jl2.step(jl1.step(white));
        int N = set.cyl;
        if (--jitN <= 0) {
            jitN = kBlock;
            jitRing[jitW] = 0.5f * n;
            jitW = (jitW + 1) & (kJit - 1);
            for (int k = 0; k < N; k++) {
                float d = jitD[k];
                int i = (int)d;
                float fr = d - (float)i;
                float a = jitRing[(jitW - 1 - i) & (kJit - 1)], b = jitRing[(jitW - 2 - i) & (kJit - 1)];
                jitV[k] = a + (b - a) * fr - (float)(N - 1 - k) / (float)N;
            }
        }
        float wj = width + 10.f * n;
        float cyl = 0.f;
        for (int k = 0; k < N; k++) {
            float x = mvCos(ph + jitV[k]) * wj;
            cyl += 1.f / (1.f + x * x);
        }
        float yc = cylHip.step(cyl * set.mixCyl);

        // the transmission delays: the phasor as it was t ago
        float t1 = tOt[0], t2 = tOt[1], t3 = tOt[2], tp = tPara, tw = tWarp;
        float d1 = mvWrap(16.f * mvWrap(ph - fr * t2)); // overtone 1 drive, inlet b
        float d2 = mvWrap(8.f * mvWrap(ph - fr * t1));  // overtone 2, inlet c
        float d3 = mvWrap(4.f * mvWrap(ph - fr * t3));  // overtone 3, inlet d
        // overtone 1 takes its envelope through s~ / r~, a block late
        float d1e = mvWrap(16.f * mvWrap(ph - fr * tEnv));
        float b = overtone(d1, 0, d1e), c = overtone(d2, 1, d2), d = overtone(d3, 2, d3);
        float xp = mvWrap(ph - fr * tp) - 0.5f;
        float a = 3.f * (1.f - 4.f * xp * xp) * set.mixPara;
        float wv = warpLop.step(speed * set.warp);
        float fc = mvCos(ph - fr * tw);
        float fm1 = (1.f - fc) * wv + 0.5f, fm2 = fc * wv + 0.5f;

        // the warped circle: e1a -> e2a -> e1b -> e2b -> back into e1a
        e1a.push(wgIn.step(a) + set.fb * fb2);
        float o1a = e1a.vd(ms(40.f * set.w2 * fm2));
        float s17 = o1a + b;
        e2a.push(s17);
        float o2a = e2a.vd(ms(40.f * set.l1 * fm1));
        e1b.push(o2a + c);
        float o1b = e1b.vd(ms(40.f * set.w1 * fm1));
        float s20 = o1b + d;
        e2b.push(s20);
        float o2b = e2b.vd(ms(40.f * set.l2 * fm2));
        fb2 = o2b;
        float wg = out2.step(out1.step(o2a + o2b + s17 + s20));
        return 0.5f * (yc + wg);
    }
    // pd overtone: the drive split at p, renormalised, stretched by 12 p f,
    // wrapped into parabolic bumps under the falling drive
    float overtone(float dr, int i, float env) const {
        float p = set.otP[i];
        float m = (std::max(dr, p) - p) * otK[i];
        float u = mvWrap(m) - 0.5f;
        float par = 0.5f * (1.f - 4.f * u * u);
        return par * (1.f - env) * 12.f * set.otA[i];
    }
};

} // namespace locus
