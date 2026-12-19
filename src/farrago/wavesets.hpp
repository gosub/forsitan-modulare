// farrago - Wavesets: the signal cut at its zero crossings and the pieces
// repeated, left out, reversed or swapped.
//
// After Trevor Wishart's waveset distortion as CDP implements it offline
// (`distort repeat`, `omit`, `reverse`, `shuffle`; ideas.md SC1). A
// wavecycle is the stretch between two upward zero crossings; GROUP of them
// make a unit, and the variant decides what each unit becomes.
//
// Made real time with a fixed latency L = 2 * kMaxUnit. A unit is never
// longer than kMaxUnit (25 ms: a lower cycle, or a signal that does not
// cross, is cut there), so whenever a unit is about to start, its end and
// the next unit's end are already known, and the output keeps the input's
// time: what is heard at t comes from around t - L. Repeat is the one
// variant that falls behind; when its repeats are done it jumps to the unit
// under t - L, so it plays a unit K times and skips what passed meanwhile.
#pragma once

#include "engine.hpp"
#include <vector>

namespace farrago {

// Finds the unit starts in one signal.
struct Cutter {
    static const int kBounds = 4096; // power of two; a bound every >= 3 samples covers L
    struct Bound {
        int64_t pos;
        bool forced; // cut where the signal was not crossing: taper it
    };
    Bound b[kBounds];
    int64_t count = 0;
    int64_t lastBound = 0, cycleStart = 0, lastCross = -1;
    int cycles = 0;
    float prev = 0.f;
    int group = 1, minLen = 3, maxUnit = 1200;

    void reset() {
        count = 0;
        cycleStart = 0;
        prev = 0.f;
        push(0, true);
    }
    void push(int64_t pos, bool forced) {
        b[count & (kBounds - 1)] = Bound{pos, forced};
        count++;
        lastBound = pos;
        cycles = 0;
        lastCross = -1;
    }
    const Bound& at(int64_t i) const { return b[i & (kBounds - 1)]; }
    int64_t oldest() const { return count > kBounds ? count - kBounds : 0; }

    void step(int64_t n, float x) {
        bool up = prev < 0.f && x >= 0.f;
        prev = x;
        // a crossing closer than MIN LENGTH to the last one is noise riding
        // on the cycle, not a new cycle
        if (up && n - cycleStart >= minLen && n > lastBound) {
            cycleStart = n;
            cycles++;
            lastCross = n;
            if (cycles >= group) push(n, false);
        }
        if (n - lastBound >= maxUnit) {
            // too long: cut at the last crossing if the unit has one
            if (lastCross > lastBound) push(lastCross, false);
            else {
                push(n, true);
                cycleStart = n;
            }
        }
    }
};

struct Wavesets : Engine {
    enum { REPEAT, OMIT, REVERSE, SHUFFLE, VARIANTS };
    static const int kTaper = 24;

    // Plays units off the input rings, for one channel or both together.
    struct Reader {
        int nch = 1;
        int ch[2] = {0, 1};
        std::vector<float> unit[2];
        int len = 0, at = 0, repeatsLeft = 0;
        int64_t bi = 0; // the first bound the next search looks at
        Pattern pattern;
        void reset() {
            len = at = repeatsLeft = 0;
            bi = 0;
            pattern.reset();
        }
    };

    std::vector<float> ring[2];
    int mask = 0;
    int64_t n = 0;
    Cutter cut[2];
    Reader rd[2];
    int maxUnit = 1200, L = 2402;
    float sr = 48000.f;
    bool linkedNow = false;
    int group = 1, minLen = 3;
    float amount = 0.5f, randomness = 0.5f;
    bool hold = false;

    const char* name() const override { return "Wavesets"; }
    const char* family() const override { return "Wavecycle"; }
    int variantCount() const override { return VARIANTS; }
    const char* variantName(int v) const override {
        static const char* names[VARIANTS] = {"Repeat", "Omit", "Reverse", "Shuffle"};
        return names[v];
    }
    const char* paramLabel(int i) const override {
        static const char* amounts[VARIANTS] = {"repeats", "omit", "reverse", "swap"};
        switch (i) {
            case 0: return "group";
            case 1: return amounts[variant];
            case 2: return "random";
            default: return "min length";
        }
    }
    int latency() const override { return L; }

    void prepare(float s) override {
        sr = s;
        maxUnit = std::max(64, (int)(0.025f * s));
        L = 2 * maxUnit + 2;
        int size = nextPow2(L + 2 * maxUnit + 2 * kBlock + 16);
        mask = size - 1;
        for (int c = 0; c < 2; c++) {
            ring[c].assign(size, 0.f);
            rd[c].unit[0].assign(2 * maxUnit + 2, 0.f);
            rd[c].unit[1].assign(2 * maxUnit + 2, 0.f);
            cut[c].maxUnit = maxUnit;
        }
    }

    void reset(Context& ctx) override {
        for (int c = 0; c < 2; c++) {
            std::fill(ring[c].begin(), ring[c].end(), 0.f);
            cut[c].reset();
            rd[c].reset();
        }
        n = 0;
        linkedNow = ctx.linked;
        if (linkedNow) {
            rd[0].nch = 2;
            rd[0].ch[0] = 0;
            rd[0].ch[1] = 1;
        } else {
            for (int c = 0; c < 2; c++) {
                rd[c].nch = 1;
                rd[c].ch[0] = c;
            }
        }
    }

    void control(Context& ctx, const Controls& c) override {
        if (ctx.linked != linkedNow) reset(ctx);
        group = 1 + (int)(c.p[0] * c.p[0] * 15.f + 0.5f);
        amount = c.p[1];
        randomness = c.p[2];
        minLen = std::max(3, (int)(expmap(c.p[3], 0.00006f, 0.01f) * sr));
        for (int k = 0; k < 2; k++) {
            cut[k].group = group;
            cut[k].minLen = minLen;
        }
        hold = c.hold;
    }

    void copy(Reader& r, int dst, int64_t from, int len, bool reverse) {
        for (int k = 0; k < r.nch; k++) {
            const float* src = ring[r.ch[k]].data();
            float* d = r.unit[k].data() + dst;
            if (reverse)
                for (int i = 0; i < len; i++) d[i] = src[(from + len - 1 - i) & mask];
            else
                for (int i = 0; i < len; i++) d[i] = src[(from + i) & mask];
        }
    }

    void taper(Reader& r, bool head, bool tail) {
        int t = std::min(kTaper, r.len / 4);
        if (t < 1) return;
        for (int k = 0; k < r.nch; k++) {
            float* d = r.unit[k].data();
            for (int i = 0; i < t; i++) {
                float g = (i + 0.5f) / t;
                if (head) d[i] *= g;
                if (tail) d[r.len - 1 - i] *= g;
            }
        }
    }

    // The next unit for output time t.
    void start(Context& ctx, Reader& r, const Cutter& c, int64_t t) {
        r.at = 0;
        if (hold && r.len > 0) return;            // HOLD: the same unit again
        if (r.repeatsLeft > 0) { r.repeatsLeft--; return; }
        int64_t p = t - L;
        if (r.bi < c.oldest()) r.bi = c.oldest();
        int64_t j = -1;
        // Every variant but Repeat keeps the input's time: the next unit is
        // the one after the last, so nothing is skipped and the lag never
        // changes. Repeat, and a reader that HOLD kept back, take the unit
        // under t - L instead.
        if (variant != REPEAT && r.bi < c.count && c.at(r.bi).pos <= p && p - c.at(r.bi).pos < maxUnit)
            j = r.bi;
        else
            for (int64_t k = r.bi; k < c.count && c.at(k).pos <= p; k++) j = k;
        if (p < 0 || j < 0 || j + 1 >= c.count) {
            // nothing cut there yet: one sample straight through
            for (int k = 0; k < r.nch; k++) r.unit[k][0] = p >= 0 ? ring[r.ch[k]][p & mask] : 0.f;
            r.len = 1;
            return;
        }
        int64_t s = c.at(j).pos, b = c.at(j + 1).pos;
        int len = (int)(b - s);
        bool head = c.at(j).forced, tail = c.at(j + 1).forced;
        Rng& rng = *ctx.rng;
        r.bi = j + 1;
        r.len = len;
        switch (variant) {
            case REPEAT: {
                int most = 1 + (int)(amount * 7.f + 0.5f);
                int k = rng.uni() < randomness ? 1 + rng.below(most) : most;
                r.repeatsLeft = k - 1;
                copy(r, 0, s, len, false);
                break;
            }
            case OMIT:
                if (r.pattern.next(rng, amount, randomness)) {
                    for (int k = 0; k < r.nch; k++) std::fill(r.unit[k].begin(), r.unit[k].begin() + len, 0.f);
                    head = tail = false;
                } else {
                    copy(r, 0, s, len, false);
                }
                break;
            case REVERSE:
                if (r.pattern.next(rng, amount, randomness)) {
                    copy(r, 0, s, len, true);
                    std::swap(head, tail);
                } else {
                    copy(r, 0, s, len, false);
                }
                break;
            default: // SHUFFLE: this unit and the next change places
                if (j + 2 < c.count && r.pattern.next(rng, amount, randomness)) {
                    int64_t e = c.at(j + 2).pos;
                    int len2 = (int)(e - b);
                    copy(r, 0, b, len2, false);
                    copy(r, len2, s, len, false);
                    r.len = len + len2;
                    head = tail = c.at(j + 1).forced;
                    r.bi = j + 2;
                } else {
                    copy(r, 0, s, len, false);
                }
                break;
        }
        taper(r, head, tail);
    }

    void read(Context& ctx, Reader& r, const Cutter& c, int64_t t, float* out) {
        if (r.at >= r.len) start(ctx, r, c, t);
        for (int k = 0; k < r.nch; k++) out[k] = r.unit[k][r.at];
        r.at++;
    }

    void process(Context& ctx, const float* inL, const float* inR, float* outL, float* outR) override {
        for (int i = 0; i < kBlock; i++) {
            ring[0][n & mask] = inL[i];
            ring[1][n & mask] = inR[i];
            float o[2];
            if (linkedNow) {
                cut[0].step(n, 0.5f * (inL[i] + inR[i]));
                read(ctx, rd[0], cut[0], n, o);
            } else {
                cut[0].step(n, inL[i]);
                cut[1].step(n, inR[i]);
                read(ctx, rd[0], cut[0], n, o);
                read(ctx, rd[1], cut[1], n, o + 1);
            }
            outL[i] = o[0];
            outR[i] = o[1];
            n++;
        }
    }
};

} // namespace farrago
