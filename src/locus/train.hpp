// locus - Train. A stub: silent until the engine is written.
#pragma once

#include "engine.hpp"
#include "gens.hpp"

namespace locus {

struct Train : Engine {
    const char* name() const override { return "Train"; }
    const char* family() const override { return "City and machines"; }
    const char* amountLabel() const override { return "rate"; }
    const char* paramLabel(int i) const override {
        static const char* l[4] = {"speed", "length", "brakes", "enclosure"};
        return l[i];
    }
    int variantCount() const override { return 3; }
    const char* variantName(int v) const override {
        static const char* n[3] = {"Train", "Tram", "Metro"};
        return n[v];
    }

    int variant = 0;

    void reset(Context&, int var) override { variant = var; }
    void control(Context&, const Controls&) override {}
    void process(Context&, Bus&) override {}
};

} // namespace locus
