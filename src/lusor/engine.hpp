// engine.hpp - lusor, the generative pianist, without Rack: one call writes
// and performs the next phrase. doc/design/lusor.md is the specification;
// this is step 1 of its build order, the engine with hand-written tables.
//
//   form.hpp      periods, phrases, cadences, textures      (4.1)
//   harmony.hpp   a chord per harmonic place, as degrees    (4.2)
//   left.hpp      figures on the chord                      (4.3)
//   right.hpp     melody and what goes under it             (4.4)
//   perform.hpp   time map, loudness, length, pedal         (5, 7.2)
//   rng.hpp       one stream per layer                      (4.5)
//   tables.hpp    everything hand-written                   (6.4)
//
// The unit of work is the phrase, not the bar: the cadence is planned when
// the phrase starts and the time map needs the whole phrase to be anchored
// at both ends. The controls are therefore read once a phrase. The module's
// worker (step 2) will call next() ahead of the playhead and hand the played
// notes to the scheduler; test/lusor_probe calls it in a loop and writes
// MIDI.
//
// Not here yet: CHORD in, changes of key, half pedalling, and everything in
// section 7 that belongs to the scheduler (the clock, retiming, gates).

#pragma once

#include "form.hpp"
#include "harmony.hpp"
#include "left.hpp"
#include "perform.hpp"
#include "right.hpp"
#include "rng.hpp"
#include "score.hpp"
#include "tables.hpp"

namespace lusor {

inline int writingIndex(const Params& p) {
    return p.writing < 0 ? 0 : (p.writing >= kWritingCount ? kWritingCount - 1 : p.writing);
}
inline int performerIndex(const Params& p) {
    return p.performer < 0 ? 0 : (p.performer >= kPerformerCount ? kPerformerCount - 1 : p.performer);
}

struct Engine {
    Params params;

    Engine() : seed_(1) {}

    void reset(uint64_t seed) {
        seed_ = seed;
        form_.reset(seed);
        left_ = LeftState();
        perf_ = PerformState();
    }

    // A piece of this many bars, ending on a full close. Without it the
    // engine goes on for as long as next() is called.
    void setLength(int bars) { form_.barsLeft = bars; }
    bool finished() const { return form_.finished(); }

    // Where the next phrase will start, in beats.
    double position() const { return form_.beat; }

    void next(Phrase& ph) {
        const Writing& w = kWritings[writingIndex(params)];
        const Performer& st = kPerformers[performerIndex(params)];
        ph.plan = form_.next(params, w);
        planHarmony(ph.plan, params, w, seed_, ph.chords);
        ph.score.clear();
        generateLeft(ph.plan, params, w, ph.chords, seed_, left_, ph.score);
        generateRight(ph.plan, params, w, ph.chords, seed_, ph.score);
        bool figurePedal = left_.figure >= 0 && kFigures[left_.figure].pedal;
        perform(ph, params, w, st, figurePedal, seed_, perf_);
    }

private:
    uint64_t seed_;
    Form form_;
    LeftState left_;
    PerformState perf_;
};

} // namespace lusor
