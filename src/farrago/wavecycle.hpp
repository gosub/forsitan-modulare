// farrago - what the unit-based wavecycle engines share: the signal cut at
// its upward zero crossings into units of GROUP cycles, and a reader that
// plays the units back, each one rebuilt by the engine.
//
// A wavecycle is the stretch between two upward zero crossings (CDP's
// pseudo-wavecycle); GROUP of them make a unit. Made real time with a fixed
// latency L = 2 * maxUnit. A unit is never longer than maxUnit (25 ms: a
// lower cycle, or a signal that does not cross, is cut there), so whenever
// a unit is about to start, its end and the next unit's end are already
// known, and the output keeps the input's time: what is heard at t comes
// from around t - L. An engine whose units do not keep their length
// (keepsTime() false) jumps, at the end of each, to the unit under t - L.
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

// The cycles inside a unit: starts[0] = 0, then each upward crossing at
// least minLen after the last; starts[count] = len. Returns count.
inline int findCycles(const float* x, int len, int minLen, int* starts, int most) {
    int c = 0;
    starts[c++] = 0;
    int last = 0;
    for (int i = 1; i < len && c < most; i++) {
        if (x[i - 1] < 0.f && x[i] >= 0.f && i - last >= minLen && len - i >= minLen) {
            starts[c++] = i;
            last = i;
        }
    }
    starts[c] = len;
    return c;
}

// The first downward crossing in x[0..len), or len / 2 when there is none.
inline int findDown(const float* x, int len) {
    for (int i = 1; i < len; i++)
        if (x[i - 1] >= 0.f && x[i] < 0.f) return i;
    return len / 2;
}

// x[0..len) read at a speed, wrapping, linear between samples.
inline float readWrapped(const float* x, int len, float pos) {
    pos = std::fmod(pos, (float)len);
    if (pos < 0.f) pos += len;
    int i = (int)pos;
    float f = pos - i;
    int j = i + 1 >= len ? 0 : i + 1;
    return x[i] + (x[j] - x[i]) * f;
}

struct UnitEngine : Engine {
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
    std::vector<float> scratch[2]; // a unit's worth, for the engines
    std::vector<int> starts;       // cycle starts inside a unit
    int maxUnit = 1200, L = 2402;
    float sr = 48000.f;
    bool linkedNow = false;
    bool hold = false;

    const char* family() const override { return "Wavecycle"; }
    int latency() const override { return L; }

    // the engine's part
    virtual bool keepsTime() const { return true; }
    // Fill r.unit[k][0..r.len) for the unit [c.at(j).pos, c.at(j + 1).pos),
    // r.len already set to its length. head and tail say whether the unit
    // was cut where the signal did not cross; the engine may clear them, or
    // swap them, or change r.len and r.bi.
    virtual void build(Context& ctx, Reader& r, const Cutter& c, int64_t j, bool& head, bool& tail) = 0;
    virtual void resetUnits(Context& ctx) { (void)ctx; }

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
            scratch[c].assign(2 * maxUnit + 2, 0.f);
            cut[c].maxUnit = maxUnit;
        }
        starts.assign(2 * maxUnit / 3 + 4, 0);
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
        resetUnits(ctx);
    }

    // Called from control(): the cut, and a change of linking.
    void setCut(Context& ctx, int group, int minLen) {
        if (ctx.linked != linkedNow) reset(ctx);
        for (int k = 0; k < 2; k++) {
            cut[k].group = group;
            cut[k].minLen = minLen;
        }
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

    // The signal the reader's cycles are found in: its one channel, or the
    // mid of its two, written to scratch[0].
    const float* guide(Reader& r) {
        if (r.nch == 1) return r.unit[0].data();
        for (int i = 0; i < r.len; i++) scratch[0][i] = 0.5f * (r.unit[0][i] + r.unit[1][i]);
        return scratch[0].data();
    }

    // The next unit for output time t.
    void start(Context& ctx, Reader& r, const Cutter& c, int64_t t) {
        r.at = 0;
        if (hold && r.len > 0) return;            // HOLD: the same unit again
        if (r.repeatsLeft > 0) { r.repeatsLeft--; return; }
        int64_t p = t - L;
        if (r.bi < c.oldest()) r.bi = c.oldest();
        int64_t j = -1;
        // An engine that keeps the input's time takes the unit after the
        // last, so nothing is skipped and the lag never changes. Others,
        // and a reader that HOLD kept back, take the unit under t - L.
        if (keepsTime() && r.bi < c.count && c.at(r.bi).pos <= p && p - c.at(r.bi).pos < maxUnit)
            j = r.bi;
        else
            for (int64_t k = r.bi; k < c.count && c.at(k).pos <= p; k++) j = k;
        if (p < 0 || j < 0 || j + 1 >= c.count) {
            // nothing cut there yet: one sample straight through
            for (int k = 0; k < r.nch; k++) r.unit[k][0] = p >= 0 ? ring[r.ch[k]][p & mask] : 0.f;
            r.len = 1;
            return;
        }
        bool head = c.at(j).forced, tail = c.at(j + 1).forced;
        r.bi = j + 1;
        r.len = (int)(c.at(j + 1).pos - c.at(j).pos);
        build(ctx, r, c, j, head, tail);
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
