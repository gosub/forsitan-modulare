// locus - Thunder. A stub: silent until the engine is written.
#pragma once

#include "engine.hpp"
#include "gens.hpp"

namespace locus {

struct Thunder : Engine {
    const char* name() const override { return "Thunder"; }
    const char* family() const override { return "Air and fire"; }
    const char* amountLabel() const override { return "rate"; }
    const char* paramLabel(int i) const override {
        static const char* l[4] = {"power", "rumble", "crack", "echo"};
        return l[i];
    }

    int variant = 0;

    void reset(Context&, int var) override { variant = var; }
    void control(Context&, const Controls&) override {}
    void process(Context&, Bus&) override {}
};

} // namespace locus
