// smoke_fides - offline sanity checks for the fides module.
// See smoke_harness.hpp for the shared scaffolding and CSV format.
//
// The engine has its own probe (fides_probe); these checks are the Rack
// side: the instrument arrives from the worker thread, gates strike and
// release keys, the pedal holds them, nothing sticks, and a change of
// sample rate brings a new instrument.

#include "smoke_harness.hpp"
#include "../src/fides.cpp"

#include <chrono>
#include <thread>

static const char* MOD = "fides";

// Ask for an instrument and wait for the worker to deliver it (seconds taken,
// or -1 after a minute).
static double build(Fides& m, long& frame, float rate) {
    Module::SampleRateChangeEvent e;
    e.sampleRate = rate;
    e.sampleTime = 1.f / rate;
    m.onSampleRateChange(e);
    auto t0 = std::chrono::steady_clock::now();
    for (;;) {
        m.process(makeArgs(frame++));
        if (m.piano && !m.stale) break;
        double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        if (s > 60) return -1;
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
}

struct Lvl { double rms = 0, peak = 0; long nans = 0; };

static Lvl run(Fides& m, long& frame, double seconds) {
    Lvl l;
    long n = (long)(seconds * SR);
    double sum = 0;
    for (long i = 0; i < n; i++) {
        m.process(makeArgs(frame++));
        float a = m.outputs[Fides::L_OUTPUT].getVoltage(), b = m.outputs[Fides::R_OUTPUT].getVoltage();
        if (!std::isfinite(a) || !std::isfinite(b)) l.nans++;
        sum += 0.5 * (a * a + b * b);
        l.peak = std::max(l.peak, (double)std::max(std::fabs(a), std::fabs(b)));
    }
    l.rms = std::sqrt(sum / n);
    return l;
}

static void gate(Fides& m, int ch, float volts, float voct = 0.f, float vel = 6.3f) {
    // (setChannels does nothing on a port with no cable: the count is set directly)
    int n = std::max(ch + 1, (int)m.inputs[Fides::GATE_INPUT].channels);
    m.inputs[Fides::GATE_INPUT].channels = n;
    m.inputs[Fides::VOCT_INPUT].channels = n;
    m.inputs[Fides::VEL_INPUT].channels = n;
    m.inputs[Fides::GATE_INPUT].setVoltage(volts, ch);
    m.inputs[Fides::VOCT_INPUT].setVoltage(voct, ch);
    m.inputs[Fides::VEL_INPUT].setVoltage(vel, ch);
}

static double db(double x) { return 20 * std::log10(x + 1e-12); }

static void testAll() {
    Fides m;
    long fr = 0;
    double took = build(m, fr, SR);
    report(MOD, "built_seconds", took, took > 0);
    if (took < 0) return;

    Lvl rest = run(m, fr, 0.2);
    report(MOD, "rest_silent", rest.peak, rest.peak == 0 && rest.nans == 0);

    // one key: struck, sounding, let go
    gate(m, 0, 10.f);
    Lvl on = run(m, fr, 0.5);
    report(MOD, "strike_alive", on.rms, on.rms > 0.02);
    report(MOD, "strike_bounded", on.peak, on.peak < 10.0 && on.nans == 0);
    gate(m, 0, 0.f);
    run(m, fr, 1.0);
    Lvl off = run(m, fr, 0.2);
    report(MOD, "release_db", db(off.rms) - db(on.rms), db(off.rms) - db(on.rms) < -30);

    // the pedal holds a key that was let go
    m.inputs[Fides::SUSTAIN_INPUT].channels = 1;
    m.inputs[Fides::SUSTAIN_INPUT].setVoltage(10.f);
    gate(m, 0, 10.f);
    Lvl p0 = run(m, fr, 0.3);
    gate(m, 0, 0.f);
    run(m, fr, 0.7);
    Lvl p1 = run(m, fr, 0.2);
    report(MOD, "pedal_holds_db", db(p1.rms) - db(p0.rms), db(p1.rms) - db(p0.rms) > -20);
    m.inputs[Fides::SUSTAIN_INPUT].setVoltage(0.f);
    run(m, fr, 4.0);
    Lvl q = run(m, fr, 0.2);
    report(MOD, "pedal_up_silent", q.rms, q.rms < 1e-3);

    // the pedal button holds a key as the gate does
    m.params[Fides::PEDAL_PARAM].setValue(1.f);
    run(m, fr, 0.01);
    gate(m, 0, 10.f);
    Lvl b0 = run(m, fr, 0.3);
    gate(m, 0, 0.f);
    run(m, fr, 0.7);
    Lvl b1 = run(m, fr, 0.2);
    report(MOD, "pedal_button_holds_db", db(b1.rms) - db(b0.rms), db(b1.rms) - db(b0.rms) > -20);
    m.params[Fides::PEDAL_PARAM].setValue(0.f);
    run(m, fr, 4.0);
    Lvl b2 = run(m, fr, 0.2);
    report(MOD, "pedal_button_up_silent", b2.rms, b2.rms < 1e-3);

    // half pedal: a released note is left between damped and held
    {
        double lv[3];
        const float volts[3] = {0.f, 2.75f, 10.f};
        for (int i = 0; i < 3; i++) {
            m.inputs[Fides::SUSTAIN_INPUT].setVoltage(volts[i]);
            gate(m, 0, 10.f);
            run(m, fr, 0.3);
            gate(m, 0, 0.f);
            run(m, fr, 0.3);
            lv[i] = db(run(m, fr, 0.2).rms);
            m.inputs[Fides::SUSTAIN_INPUT].setVoltage(0.f);
            run(m, fr, 4.0);
        }
        report(MOD, "half_pedal_between_db", lv[1] - lv[0], lv[1] > lv[0] + 6 && lv[1] < lv[2] - 1);
    }

    // velocity
    gate(m, 0, 10.f, 0.f, 2.f);
    Lvl soft = run(m, fr, 0.3);
    gate(m, 0, 0.f); run(m, fr, 3.0);
    gate(m, 0, 10.f, 0.f, 10.f);
    Lvl loud = run(m, fr, 0.3);
    gate(m, 0, 0.f); run(m, fr, 3.0);
    report(MOD, "velocity_db", db(loud.rms) - db(soft.rms), db(loud.rms) - db(soft.rms) > 6);

    // two channels on one key: letting one go does not let the key go (the
    // note's own decay over that second is about 20 dB; let go, it is 50 or more)
    gate(m, 0, 10.f, 1.f);
    gate(m, 1, 10.f, 1.f);
    Lvl two = run(m, fr, 0.3);
    gate(m, 0, 0.f, 1.f);
    run(m, fr, 0.7);
    Lvl one = run(m, fr, 0.2);
    report(MOD, "shared_key_holds_db", db(one.rms) - db(two.rms), db(one.rms) - db(two.rms) > -30);
    gate(m, 1, 0.f, 1.f);

    // a chord across the keyboard with the pedal, then reset: nothing sticks
    m.inputs[Fides::SUSTAIN_INPUT].setVoltage(10.f);
    for (int c = 0; c < 8; c++) gate(m, c, 10.f, -3.f + 0.75f * c, 9.f);
    Lvl chord = run(m, fr, 0.5);
    report(MOD, "chord_unclipped", chord.peak, chord.peak < 11.5 && chord.nans == 0);
    for (int c = 0; c < 8; c++) gate(m, c, 0.f, -3.f + 0.75f * c);
    m.inputs[Fides::SUSTAIN_INPUT].setVoltage(0.f);
    // (what onReset does; Module::onReset itself needs the engine, which the harness lacks)
    m.resetKeys = true;
    run(m, fr, 5.0);
    Lvl after = run(m, fr, 0.2);
    report(MOD, "reset_silent", after.rms, after.rms < 1e-3);

    // a pitch that lands a sample after its gate: the key struck is the new
    // pitch's, not the one the channel was on before
    {
        run(m, fr, 3.0);
        gate(m, 0, 0.f, 0.f);
        run(m, fr, 0.01);
        m.inputs[Fides::GATE_INPUT].setVoltage(10.f, 0);          // gate first, pitch still 0 V
        m.process(makeArgs(fr++));
        m.inputs[Fides::VOCT_INPUT].setVoltage(1.f, 0);           // then the pitch: an octave up
        run(m, fr, 0.05);
        bool right = !m.piano->keys[72 - 21].asleep(), wrong = !m.piano->keys[60 - 21].asleep();
        report(MOD, "late_pitch_right_key", right && !wrong, right && !wrong);
        // the channel is given another note while its gate stays high
        m.inputs[Fides::VOCT_INPUT].setVoltage(1.5f, 0);
        run(m, fr, 0.05);
        bool struck = !m.piano->keys[78 - 21].asleep();
        report(MOD, "held_gate_new_pitch_strikes", struck, struck);
        run(m, fr, 2.0);
        bool gone = m.piano->keys[72 - 21].asleep();
        report(MOD, "held_gate_old_key_released", gone, gone);
        gate(m, 0, 0.f, 1.5f);
        run(m, fr, 3.0);
    }

    // brightness: the softer and harder felts arrive in the background; then
    // the same strike is duller to the left and brighter to the right (the
    // share of the output's energy in its second difference)
    {
        auto t0 = std::chrono::steady_clock::now();
        while (m.hardMask.load() != 31 && std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() < 90) {
            m.process(makeArgs(fr++));
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
        }
        double took = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        report(MOD, "felts_built_seconds", took, m.hardMask.load() == 31);
        double tilt[3];
        const float knob[3] = {-1.f, 0.f, 1.f};
        for (int i = 0; i < 3; i++) {
            m.params[Fides::BRIGHT_PARAM].setValue(knob[i]);
            run(m, fr, 0.01);
            gate(m, 0, 10.f, 0.f, 8.f);
            double d2 = 0, e2 = 0;
            float p1 = 0, p2 = 0;
            for (int k = 0; k < 14400; k++) {
                m.process(makeArgs(fr++));
                float v = m.outputs[Fides::L_OUTPUT].getVoltage();
                float dd = v - 2 * p1 + p2;     // second difference: 12 dB an octave towards the top
                d2 += dd * dd; e2 += v * v; p2 = p1; p1 = v;
            }
            tilt[i] = 10 * std::log10(d2 / (e2 + 1e-20));
            gate(m, 0, 0.f);
            run(m, fr, 3.0);
        }
        m.params[Fides::BRIGHT_PARAM].setValue(0.f);
        report(MOD, "brightness_dull_db", tilt[0] - tilt[1], tilt[0] < tilt[1] - 2);
        report(MOD, "brightness_bright_db", tilt[2] - tilt[1], tilt[2] > tilt[1] + 2);
    }

    // a pitch between two keys retunes the nearest; a bend on a held key
    // retunes it and does not strike again
    {
        gate(m, 0, 10.f, 0.03f);                       // 36 cents over middle C
        run(m, fr, 0.05);
        double t0c = m.piano->keys[60 - 21].tuneCents;
        report(MOD, "between_keys_cents", t0c, std::fabs(t0c - 36.0) < 1.0);
        m.inputs[Fides::VOCT_INPUT].setVoltage(0.05f, 0);   // bend up to 60 cents: still the same key
        run(m, fr, 0.05);
        double t1c = m.piano->keys[60 - 21].tuneCents;
        bool other = !m.piano->keys[61 - 21].asleep();
        report(MOD, "bend_retunes_cents", t1c, std::fabs(t1c - 60.0) < 1.0 && !other);
        gate(m, 0, 0.f, 0.05f);
        run(m, fr, 3.0);
    }

    // NOISE at the top (eight times the fitted knock) on the top key, struck
    // as hard as it goes: louder than at noon, and still inside the rails
    {
        Lvl at[2];
        for (int k = 0; k < 2; k++) {
            m.params[Fides::NOISE_PARAM].setValue(k ? 2.f : 1.f);
            run(m, fr, 0.05);
            gate(m, 0, 10.f, 4.f, 10.f);               // C8
            at[k] = run(m, fr, 0.3);
            gate(m, 0, 0.f, 4.f, 10.f);
            run(m, fr, 2.0);
        }
        m.params[Fides::NOISE_PARAM].setValue(1.f);
        report(MOD, "noise_top_db", db(at[1].rms) - db(at[0].rms), db(at[1].rms) - db(at[0].rms) > 3);
        report(MOD, "noise_noon_peak", at[0].peak, true);
        report(MOD, "noise_top_bounded", at[1].peak, at[1].peak < 10.0 && at[1].nans == 0);
    }

    // out of range pitches clamp to the keyboard and do not crash
    gate(m, 0, 10.f, 9.f); run(m, fr, 0.05); gate(m, 0, 0.f, 9.f); run(m, fr, 0.05);
    gate(m, 0, 10.f, -9.f); Lvl low = run(m, fr, 0.2); gate(m, 0, 0.f, -9.f);
    report(MOD, "range_clamped", low.nans, low.nans == 0 && low.rms > 0);
    run(m, fr, 3.0);

    // another sample rate: silent while the new instrument is built, then it plays
    double again = build(m, fr, 44100.f);
    report(MOD, "rebuilt_seconds", again, again > 0);
    gate(m, 0, 10.f);
    Lvl re2 = run(m, fr, 0.3);
    report(MOD, "rebuilt_alive", re2.rms, re2.rms > 0.02 && re2.nans == 0);
    gate(m, 0, 0.f);
}

SMOKE_MAIN(testAll)
