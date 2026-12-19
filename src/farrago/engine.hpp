// farrago - the Engine interface and what every engine is handed.
//
// Audio inside the engines is scaled so that 1.0 is 5 V. Engines work in
// blocks of kBlock samples, stereo in and stereo out.
#pragma once

#include "dsp.hpp"

namespace farrago {

static const int kBlock = 32;

// The four engine knobs after CV, 0..1 each, and HOLD.
struct Controls {
    float p[4] = {0.5f, 0.5f, 0.5f, 0.5f};
    // HOLD as the engine should read it: high while held (Gate behaviour)
    // or toggled by each press (Trigger behaviour)
    bool hold = false;
    // a press arrived in this block: the button or a rising edge at the jack
    bool press = false;
};

struct Context {
    float sr = 48000.f;
    Rng* rng = nullptr;
    // wavecycle engines: cut both channels at the mid's zero crossings
    // (true) or each channel at its own (false)
    bool linked = false;
    // spectral engines: the FFT size, 1024, 2048 or 4096
    int fftSize = 2048;
};

struct Engine {
    int variant = 0;

    virtual ~Engine() {}
    virtual const char* name() const = 0;
    virtual const char* family() const = 0;
    // P1-P4, i in 0..3, for the current variant; "-" for a knob not used
    virtual const char* paramLabel(int i) const = 0;
    virtual int variantCount() const { return 0; }
    virtual const char* variantName(int) const { return ""; }
    // Output calibration: brings the wet signal near the input's level at
    // the default knobs, measured by farrago_probe.
    virtual float trim() const { return 1.f; }
    // Samples between the input and the wet output, at the rate prepare()
    // was given. The dry path is delayed by as much.
    virtual int latency() const { return 0; }
    // The most latency() can be at any setting, for the dry path's buffer.
    virtual int maxLatency() const { return latency(); }
    // Whether Context::fftSize matters to this engine: a change of it is
    // then an engine change, under the fade.
    virtual bool usesFftSize() const { return false; }
    // Octaves across the whole travel of knob i, for a knob that is a pitch
    // (0 for one that is not). Its CV is then 1 V/oct with the attenuverter
    // at full, and its value may leave 0..1.
    virtual float pitchSpan(int i) const { (void)i; return 0.f; }
    // Size buffers for this rate. The only place an engine may allocate;
    // not called on the audio thread's hot path.
    virtual void prepare(float sr) { (void)sr; }
    // Clear everything; the engine starts over.
    virtual void reset(Context& ctx) = 0;
    // A variant change is cheap and click-free unless the engine says
    // otherwise; it does not go through reset().
    virtual void setVariant(int v) { variant = v; }
    // Once per block, with the smoothed controls.
    virtual void control(Context& ctx, const Controls& c) = 0;
    // What the engine has learned that should outlive a reload, as floats
    // (Imprint's curves). reset() does not clear it; clearState() does.
    virtual int stateSize() const { return 0; }
    virtual void saveState(float* out) const { (void)out; }
    virtual void loadState(const float* in, int n) { (void)in; (void)n; }
    virtual void clearState() {}
    // One block.
    virtual void process(Context& ctx, const float* inL, const float* inR, float* outL, float* outR) = 0;
};

} // namespace farrago
