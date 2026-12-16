// locus - Footsteps. A stub: silent until the engine is written.
#pragma once

#include "engine.hpp"
#include "gens.hpp"

namespace locus {

struct Footsteps : Engine {
    const char* name() const override { return "Footsteps"; }
    const char* family() const override { return "City and machines"; }
    const char* amountLabel() const override { return "people"; }
    const char* paramLabel(int i) const override {
        static const char* l[4] = {"pace", "weight", "irregular", "hard"};
        return l[i];
    }
    int variantCount() const override { return 6; }
    const char* variantName(int v) const override {
        static const char* n[6] = {"Asphalt", "Gravel", "Wood", "Grass", "Snow", "Puddles"};
        return n[v];
    }

    int variant = 0;

    void reset(Context&, int var) override { variant = var; }
    void control(Context&, const Controls&) override {}
    void process(Context&, Bus&) override {}
};

} // namespace locus
