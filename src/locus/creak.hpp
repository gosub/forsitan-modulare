// locus - Creak. A stub: silent until the engine is written.
#pragma once

#include "engine.hpp"
#include "gens.hpp"

namespace locus {

struct Creak : Engine {
    const char* name() const override { return "Creak"; }
    const char* family() const override { return "Structures"; }
    const char* amountLabel() const override { return "activity"; }
    const char* paramLabel(int i) const override {
        static const char* l[4] = {"tension", "size", "material", "damping"};
        return l[i];
    }
    int variantCount() const override { return 6; }
    const char* variantName(int v) const override {
        static const char* n[6] = {"Floor", "Door", "Hull", "Rope", "Steel beam", "Ice"};
        return n[v];
    }

    int variant = 0;

    void reset(Context&, int var) override { variant = var; }
    void control(Context&, const Controls&) override {}
    void process(Context&, Bus&) override {}
};

} // namespace locus
