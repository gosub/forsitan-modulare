// medulla/buffers.hpp - the module's buffers, the analysis it publishes and the worker's jobs
// Rack side: included once, by src/medulla.cpp.

#pragma once

namespace medulla {

const float kVolts = 5.f;              // a full-scale file sample, in volts
const long kMinLength = PhaseVocoder::kMaxN;   // shorter buffers are refused
const float kDebounce = 0.5f;          // s, analysis knobs settle before a new analysis
const float kTruncatedShow = 4.f;      // s the TRUNCATED flag stays up
const float kEocPulse = 0.001f;        // s
const int kOverviewColumns = 512;

enum WorkerState { WS_IDLE = 0, WS_LOADING, WS_ANALYZING };
enum RecMode { REC_GATE = 0, REC_TOGGLE };

// The buffer as recorded or loaded, at its own sample rate.
struct Original {
    int channels = 0;
    float sampleRate = 48000.f;
    std::vector<float> ch[2];
    long length() const { return (long)ch[0].size(); }
};

// The two components of a buffer, shared by every analysis made from them:
// a change of SENS or HIT makes a new analysis with new hits and the same
// components, without copying them.
struct Components {
    std::vector<float> h[2], p[2];
};

// One analysis: what the engine plays. Built and freed by the worker only;
// the audio thread swaps pointers to it.
struct Analysis {
    std::shared_ptr<const Original> orig;
    std::shared_ptr<const Components> comps;
    Hits hits;
    Material mat;
    void view() {
        mat = Material();
        if (!orig || !comps) return;
        mat.channels = orig->channels;
        mat.length = orig->length();
        for (int c = 0; c < 2; ++c) {
            int cc = c < orig->channels ? c : 0;
            mat.comp[COMP_H][c] = comps->h[cc].data();
            mat.comp[COMP_P][c] = comps->p[cc].data();
        }
        mat.onset = hits.onset.empty() ? nullptr : hits.onset.data();
        mat.hitLen = hits.length.empty() ? nullptr : hits.length.data();
        mat.target = hits.target.empty() ? nullptr : hits.target.data();
        mat.nHits = (long)hits.size();
    }
};

// A recording buffer, allocated by the worker at the length REC may fill.
struct RecBuffer {
    std::vector<float> ch[2];
    int channels = 1;
    long capacity = 0;
    long written = 0;
    float sampleRate = 48000.f;
};

// What the display draws: per column of the buffer, the original's extent
// and the H and P peaks; the attacks as fractions of the buffer; the tempo.
struct Overview {
    int columns = 0;
    std::vector<float> lo, hi, h, p;
    std::vector<float> hits;
    std::vector<float> starts;   // where each slot starts
    double bpm = 0.;
    int beats = 0;
};

// A request from the UI thread that carries data.
struct Job {
    enum Kind { LOAD, SAVE, EXPORT_STEMS, EXPORT_RENDER } kind = LOAD;
    std::string path;
    bool fromPatch = false;
    // render
    Controls ctl;
    float level[COMP_COUNT] = { 1.f, 1.f };
    bool stems = false;
};

} // namespace medulla
