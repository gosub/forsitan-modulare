// smoke_cumuli - offline checks for the cumuli module.
// See smoke_harness.hpp for the shared scaffolding and CSV format.
//
// cumuli adds rate / sample rate to its accumulator every sample. At the
// slowest rates that step is a few nanovolts, below what a float can add to
// a value of a few volts: the output stood still (bipolar from its reset
// value of 5 V, and anywhere above a few tenths of a volt in super-slow).
// These checks measure how far the output moves in 10 s at those rates.

#include "smoke_harness.hpp"
#include "../src/cumuli.cpp"

static const char* MOD = "cumuli";

// rise for `seconds` at the rate knob's `knob` (log10 V/s), from `from`
// volts of the accumulator; how far the output moved
static double rise(bool bipolar, bool superSlow, float knob, float from, float seconds) {
    Cumuli m;
    m.setSuperSlow(superSlow);
    m.params[Cumuli::BIPOLAR_PARAM].setValue(bipolar ? 1.f : 0.f);
    m.params[Cumuli::UPRATE_PARAM].setValue(knob);
    long frame = 0;
    m.process(makeArgs(frame++));
    m.accumulator = from;
    m.process(makeArgs(frame++));
    float start = m.outputs[Cumuli::OUT_OUTPUT].getVoltage();
    m.params[Cumuli::UPGATE_PARAM].setValue(1.f);
    long n = (long)(seconds * SR);
    for (long i = 0; i < n; ++i) m.process(makeArgs(frame++));
    return m.outputs[Cumuli::OUT_OUTPUT].getVoltage() - start;
}

static void check(const char* name, double moved, double want) {
    report(MOD, name, moved, std::fabs(moved - want) <= 0.01 * want);
}

static void testSlowRates() {
    // the slowest normal rate, 0.01 V/s, bipolar from the reset (0 V out)
    check("bipolar_0.01Vps_from_reset_10s", rise(true, false, -2.f, 5.f, 10.f), 0.1);
    // unipolar high up, 0.02 V/s from 8 V
    check("unipolar_0.02Vps_from_8V_10s", rise(false, false, std::log10(0.02f), 8.f, 10.f), 0.2);
    // super-slow, 0.0001 V/s, from 5 V
    check("superslow_0.0001Vps_from_5V_10s", rise(false, true, -2.f, 5.f, 10.f), 0.001);
    // and an ordinary rate, 1 V/s from 0 for 1 s
    check("unipolar_1Vps_from_0_1s", rise(false, false, 0.f, 0.f, 1.f), 1.0);
}

SMOKE_MAIN(testSlowRates)
