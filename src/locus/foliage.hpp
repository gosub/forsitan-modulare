// locus - Foliage. A stub: silent until the engine is written.
#pragma once

#include "engine.hpp"
#include "gens.hpp"

namespace locus {

struct Foliage : Engine {
    const char* name() const override { return "Foliage"; }
    const char* family() const override { return "Air and fire"; }
    const char* amountLabel() const override { return "wind"; }
    const char* paramLabel(int i) const override {
        static const char* l[4] = {"density", "leaf", "dry", "gusts"};
        return l[i];
    }
    int variantCount() const override { return 4; }
    const char* variantName(int v) const override {
        static const char* n[4] = {"Leaves", "Grass", "Pines", "Dry leaves"};
        return n[v];
    }

    int variant = 0;

    void reset(Context&, int var) override { variant = var; }
    void control(Context&, const Controls&) override {}
    void process(Context&, Bus&) override {}
};

} // namespace locus
