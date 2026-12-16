// locus - a moving source: Doppler, distance, the ground reflection and the
// pass-by geometry, shared by Traffic, Train and Aircraft.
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
    static const int kLine = 32768;   // 0.17 s at 192 kHz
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

} // namespace locus
