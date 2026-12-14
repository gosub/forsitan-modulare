// locus - the Engine interface and what every engine is handed.
#pragma once

#include "space.hpp"

namespace locus {

// The five continuous knobs after CV, 0..1 each. (VARIANT is a choice,
// handed to the core by select().)
struct Controls {
    float amount = 0.5f;  // AMOUNT, the engine's main quantity
    float p[4] = {0.5f, 0.5f, 0.5f, 0.5f}; // P1-P4, engine specific
};

struct Context {
    float sr = 48000.f;
    Rng* rng = nullptr;
    Space* space = nullptr;
    // Quality scales how many voices an engine may hold: 0.5 Eco, 1 Normal,
    // 2 High. Engines size their pools for High and use cap() of them.
    float quality = 1.f;
    int cap(int high) const { return std::max(1, (int)(high * quality * 0.5f)); }
};

// A fixed pool of voices. T needs `bool on` and `float weight() const`
// (how much the voice still matters: loudness, nearness). When the pool is
// full the weakest voice is taken.
template <typename T, int N>
struct Pool {
    T v[N];
    int size() const { return N; }
    T* grab(int cap) {
        cap = std::min(cap, N);
        int weakest = 0;
        float w = 1e30f;
        for (int i = 0; i < cap; i++) {
            if (!v[i].on) return &v[i];
            float x = v[i].weight();
            if (x < w) { w = x; weakest = i; }
        }
        return &v[weakest];
    }
    void clear() { for (int i = 0; i < N; i++) v[i].on = false; }
};

struct Engine {
    virtual ~Engine() {}
    virtual const char* name() const = 0;
    virtual const char* family() const = 0;
    virtual const char* amountLabel() const = 0;
    // P1-P4, i in 0..3; "-" for a knob the engine does not use
    virtual const char* paramLabel(int i) const = 0;
    virtual int variantCount() const { return 0; }
    virtual const char* variantName(int) const { return ""; }
    // Output calibration: brings this engine and variant to about 0.5 V
    // RMS at the default knobs, measured by locus_probe `wav`.
    virtual float trim() const { return 1.f; }
    // Silence everything and start over in this variant.
    virtual void reset(Context& ctx, int variant) = 0;
    // Once per block, with the smoothed controls.
    virtual void control(Context& ctx, const Controls& c) = 0;
    // Add one block into the bus.
    virtual void process(Context& ctx, Bus& bus) = 0;
};

} // namespace locus
