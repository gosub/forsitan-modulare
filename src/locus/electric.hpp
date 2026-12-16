// locus - Electric. A stub: silent until the engine is written.
#pragma once

#include "engine.hpp"
#include "gens.hpp"

namespace locus {

struct Electric : Engine {
    const char* name() const override { return "Electric"; }
    const char* family() const override { return "City and machines"; }
    const char* amountLabel() const override { return "intensity"; }
    const char* paramLabel(int i) const override {
        static const char* l[4] = {"harmonics", "buzz", "unstable", "crackle"};
        return l[i];
    }
    int variantCount() const override { return 5; }
    const char* variantName(int v) const override {
        static const char* n[5] = {"Mains 50 Hz", "Mains 60 Hz", "Neon", "Transformer", "Radio static"};
        return n[v];
    }

    int variant = 0;

    void reset(Context&, int var) override { variant = var; }
    void control(Context&, const Controls&) override {}
    void process(Context&, Bus&) override {}
};

} // namespace locus
