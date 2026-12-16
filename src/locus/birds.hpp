// locus - Birds. A stub: silent until the engine is written.
#pragma once

#include "engine.hpp"
#include "gens.hpp"

namespace locus {

struct Birds : Engine {
    const char* name() const override { return "Birds"; }
    const char* family() const override { return "Animals"; }
    const char* amountLabel() const override { return "count"; }
    const char* paramLabel(int i) const override {
        static const char* l[4] = {"activity", "diversity", "size", "response"};
        return l[i];
    }
    int variantCount() const override { return 7; }
    const char* variantName(int v) const override {
        static const char* n[7] = {"Robin", "Blackbird", "House sparrow", "Cuckoo", "Collared dove", "Scops owl", "Mix"};
        return n[v];
    }

    int variant = 0;

    void reset(Context&, int var) override { variant = var; }
    void control(Context&, const Controls&) override {}
    void process(Context&, Bus&) override {}
};

} // namespace locus
