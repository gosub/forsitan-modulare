// locus - Motor. A stub: silent until the engine is written.
#pragma once

#include "engine.hpp"
#include "gens.hpp"

namespace locus {

struct Motor : Engine {
    const char* name() const override { return "Motor"; }
    const char* family() const override { return "City and machines"; }
    const char* amountLabel() const override { return "rpm"; }
    const char* paramLabel(int i) const override {
        static const char* l[4] = {"load", "cylinders", "exhaust", "rough"};
        return l[i];
    }
    int variantCount() const override { return 4; }
    const char* variantName(int v) const override {
        static const char* n[4] = {"Generator", "Idling car", "Marine diesel", "Two-stroke"};
        return n[v];
    }

    int variant = 0;

    void reset(Context&, int var) override { variant = var; }
    void control(Context&, const Controls&) override {}
    void process(Context&, Bus&) override {}
};

} // namespace locus
