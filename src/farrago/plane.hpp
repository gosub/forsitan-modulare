// farrago - Plane: L and R are the x and y of a point, as on a scope in XY
// mode, and the engine moves that point (an idea from roosvenster, taken as
// an idea only).
//
// On a mono input (R normalled to L, so the two are equal) the engine
// first makes a y from a copy shifted by a quarter period, through a pair
// of allpass chains with 90 degrees between them, so the point draws a
// circle. Then, in order:
//
//   SIDES   the point pushed out onto a polygon of that many sides (at the
//           minimum, none): a circle becomes a polygon
//   FOLD    the point driven out and folded back inside RADIUS: by its
//           distance from the centre (circle variants) or by each
//           coordinate (square variants)
//   RATE    the point turned round the centre (Rotate), or mirrored across
//           an axis that turns (Mirror), RATE turns a second, either way
//           from the middle of the knob. Turning a circle is a frequency
//           shift. HOLD stops the turning where it is.
//
// x goes to OUT L, y to OUT R.
#pragma once

#include "engine.hpp"

namespace farrago {

// Two allpass chains whose outputs stay 90 degrees apart over most of the
// audio band (Olli Niemitalo's coefficients, four second-order sections a
// path; the first path is a sample late).
struct Hilbert {
    struct Ap {
        float a = 0.f, x1 = 0.f, x2 = 0.f, y1 = 0.f, y2 = 0.f;
        float step(float x) {
            float y = a * (x + y2) - x2;
            x2 = x1; x1 = x;
            y2 = y1; y1 = y;
            return y;
        }
    };
    Ap p[4], q[4];
    float late = 0.f;
    Hilbert() {
        static const float ka[4] = {0.6923878f, 0.9360654322959f, 0.9882295226860f, 0.9987488452737f};
        static const float kb[4] = {0.4021921162426f, 0.8561710882420f, 0.9722909545651f, 0.9952884791278f};
        for (int i = 0; i < 4; i++) {
            p[i].a = ka[i] * ka[i];
            q[i].a = kb[i] * kb[i];
        }
    }
    void reset() {
        for (int i = 0; i < 4; i++) {
            p[i].x1 = p[i].x2 = p[i].y1 = p[i].y2 = 0.f;
            q[i].x1 = q[i].x2 = q[i].y1 = q[i].y2 = 0.f;
        }
        late = 0.f;
    }
    void step(float x, float& re, float& im) {
        float a = x, b = x;
        for (int i = 0; i < 4; i++) { a = p[i].step(a); b = q[i].step(b); }
        re = late;
        late = a;
        im = b;
    }
};

struct Plane : Engine {
    enum { ROTATE, MIRROR, ROTATE_SQUARE, MIRROR_SQUARE, VARIANTS };

    Hilbert hil;
    float sr = 48000.f;
    double angle = 0.0;
    float turnHz = 0.f, drive = 1.f, radius = 1.f;
    int sides = 0;
    bool hold = false;

    const char* name() const override { return "Plane"; }
    const char* family() const override { return "Time"; }
    int variantCount() const override { return VARIANTS; }
    const char* variantName(int v) const override {
        static const char* names[VARIANTS] = {"Rotate", "Mirror", "Rotate square", "Mirror square"};
        return names[v];
    }
    const char* paramLabel(int i) const override {
        static const char* labels[4] = {"rate", "sides", "fold", "radius"};
        return labels[i];
    }

    void prepare(float s) override { sr = s; }
    void reset(Context&) override {
        hil.reset();
        angle = 0.0;
    }

    void control(Context&, const Controls& c) override {
        // bipolar, still in the middle, up to 1 kHz either way
        float x = (c.p[0] - 0.5f) * 2.f;
        float a = std::fabs(x) < 0.04f ? 0.f : (std::fabs(x) - 0.04f) / 0.96f;
        turnHz = a <= 0.f ? 0.f : (x < 0.f ? -1.f : 1.f) * expmap(a, 0.01f, 1000.f);
        sides = c.p[1] < 0.05f ? 0 : 3 + (int)std::lround((c.p[1] - 0.05f) / 0.95f * 9.f);
        drive = expmap(c.p[2], 1.f, 8.f);
        radius = expmap(c.p[3], 0.1f, 2.f);
        hold = c.hold;
    }

    // a value folded back into -r..r, as many times as it takes
    static float foldInto(float v, float r) {
        float p = 4.f * r;
        float u = std::fmod(v + r, p);
        if (u < 0.f) u += p;
        return u < 2.f * r ? u - r : 3.f * r - u;
    }

    void process(Context&, const float* inL, const float* inR, float* outL, float* outR) override {
        // a normalled R is L exactly: then make the y
        bool mono = true;
        for (int i = 0; i < kBlock && mono; i++) mono = inL[i] == inR[i];
        float step = (float)(2.0 * M_PI * turnHz / sr);
        for (int i = 0; i < kBlock; i++) {
            float x, y;
            if (mono) hil.step(inL[i], x, y);
            else {
                float dummy, d2;
                hil.step(inL[i], dummy, d2); // keep its state moving
                x = inL[i];
                y = inR[i];
            }
            // SIDES: out onto the polygon through the point's direction
            if (sides >= 3) {
                float phi = std::atan2(y, x);
                float seg = 2.f * kPi / sides;
                float u = phi - seg * std::floor(phi / seg) - 0.5f * seg;
                float k = std::cos(0.5f * seg) / std::cos(u);
                x *= k;
                y *= k;
            }
            // FOLD
            x *= drive;
            y *= drive;
            if (variant == ROTATE || variant == MIRROR) {
                float r = std::sqrt(x * x + y * y);
                if (r > radius) {
                    float f = std::fabs(foldInto(r, radius));
                    x *= f / r;
                    y *= f / r;
                }
            } else {
                x = foldInto(x, radius);
                y = foldInto(y, radius);
            }
            // RATE
            float c = (float)std::cos(angle), s = (float)std::sin(angle);
            float ox, oy;
            if (variant == ROTATE || variant == ROTATE_SQUARE) {
                ox = x * c - y * s;
                oy = x * s + y * c;
            } else {
                // across the axis at `angle / 2`: twice the axis is the angle
                ox = x * c + y * s;
                oy = x * s - y * c;
            }
            if (!hold) {
                angle += step;
                if (angle > M_PI) angle -= 2.0 * M_PI;
                if (angle < -M_PI) angle += 2.0 * M_PI;
            }
            outL[i] = ox;
            outR[i] = oy;
        }
    }
};

} // namespace farrago
