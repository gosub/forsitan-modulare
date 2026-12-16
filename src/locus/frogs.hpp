// locus - Frogs. A stub: silent until the engine is written.
#pragma once

#include "engine.hpp"
#include "gens.hpp"

namespace locus {

struct Frogs : Engine {
    const char* name() const override { return "Frogs"; }
    const char* family() const override { return "Animals"; }
    const char* amountLabel() const override { return "count"; }
    const char* paramLabel(int i) const override {
        static const char* l[4] = {"activity", "sync", "pitch", "response"};
        return l[i];
    }

    int variant = 0;

    void reset(Context&, int var) override { variant = var; }
    void control(Context&, const Controls&) override {}
    void process(Context&, Bus&) override {}
};

} // namespace locus
