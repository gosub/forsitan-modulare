// locus - Fan. A stub: silent until the engine is written.
#pragma once

#include "engine.hpp"
#include "gens.hpp"

namespace locus {

struct Fan : Engine {
    const char* name() const override { return "Fan"; }
    const char* family() const override { return "City and machines"; }
    const char* amountLabel() const override { return "speed"; }
    const char* paramLabel(int i) const override {
        static const char* l[4] = {"blades", "turbul", "duct", "imbalance"};
        return l[i];
    }
    int variantCount() const override { return 4; }
    const char* variantName(int v) const override {
        static const char* n[4] = {"Fan", "Air conditioner", "Duct", "Extractor"};
        return n[v];
    }

    int variant = 0;

    void reset(Context&, int var) override { variant = var; }
    void control(Context&, const Controls&) override {}
    void process(Context&, Bus&) override {}
};

} // namespace locus
