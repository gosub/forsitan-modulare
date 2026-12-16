// locus - Machinery. A stub: silent until the engine is written.
#pragma once

#include "engine.hpp"
#include "gens.hpp"

namespace locus {

struct Machinery : Engine {
    const char* name() const override { return "Machinery"; }
    const char* family() const override { return "City and machines"; }
    const char* amountLabel() const override { return "speed"; }
    const char* paramLabel(int i) const override {
        static const char* l[4] = {"load", "poly", "impact", "rattle"};
        return l[i];
    }
    int variantCount() const override { return 5; }
    const char* variantName(int v) const override {
        static const char* n[5] = {"Factory", "Workshop", "Pump", "Clockwork", "Press"};
        return n[v];
    }

    int variant = 0;

    void reset(Context&, int var) override { variant = var; }
    void control(Context&, const Controls&) override {}
    void process(Context&, Bus&) override {}
};

} // namespace locus
