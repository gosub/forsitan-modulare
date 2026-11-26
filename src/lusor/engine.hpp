// engine.hpp - lusor, the generative pianist, without Rack: one call writes
// and performs the next phrase. doc/design/lusor.md is the specification;
// this is step 1 of its build order, the engine with hand-written tables.
//
//   form.hpp      periods, phrases, cadences, textures      (4.1)
//   harmony.hpp   a chord per harmonic place, as degrees    (4.2)
//   left.hpp      figures on the chord                      (4.3)
//   right.hpp     melody and what goes under it             (4.4)
//   own.hpp       the styles that are not figure and melody
//   perform.hpp   time map, loudness, length, pedal         (5, 7.2)
//   rng.hpp       one stream per layer                      (4.5)
//   tables.hpp    everything hand-written                   (6.4)
//
// The unit of work is the phrase, not the bar: the cadence is planned when
// the phrase starts and the time map needs the whole phrase to be anchored
// at both ends. next() plans a phrase and writes it; test/lusor_probe calls
// it in a loop and writes MIDI.
//
// A phrase can also be written again from its plan, with other controls:
// hands() before next() is the state to put back with setHands(), and
// render() then writes the same plan anew. The module's worker (src/lusor.cpp)
// does this when a knob moves, so the change is heard from the next bar line
// and not from the next phrase. What the plan fixes stays fixed: the
// phrase's length, cadence, texture, material and style of writing.
//
// Not here: CHORD in, changes of key inside a phrase, half pedalling. The
// clock, the gates and the channels are the module's scheduler.

#pragma once

#include "form.hpp"
#include "harmony.hpp"
#include "left.hpp"
#include "own.hpp"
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

    // What the hands carry from one phrase into the next.
    struct Hands {
        LeftState left;
        PerformState perf;
    };
    Hands hands() const {
        Hands h;
        h.left = left_;
        h.perf = perf_;
        return h;
    }
    void setHands(const Hands& h) {
        left_ = h.left;
        perf_ = h.perf;
    }

    // A change of style of writing takes hold at the next phrase, not at the
    // end of the period.
    void styleChanged() { form_.dropPending(); }

    void next(Phrase& ph) {
        int wi = writingIndex(params);
        render(form_.next(params, kWritings[wi], wi), ph);
    }

    // Write and perform a planned phrase with the controls as they are now.
    void render(const PhrasePlan& plan, Phrase& ph) {
        const Writing& w = kWritings[plan.writing];
        const Performer& st = kPerformers[performerIndex(params)];
        ph.plan = plan;
        planHarmony(ph.plan, params, w, seed_, ph.chords);
        ph.score.clear();
        if (w.gen == WG_NONE || w.gen == WG_SONG) {
            generateLeft(ph.plan, params, w, ph.chords, seed_, left_, ph.score);
            if (w.gen == WG_SONG) generateSongRight(ph.plan, params, w, ph.chords, seed_, ph.score);
            else generateRight(ph.plan, params, w, ph.chords, seed_, ph.score);
        } else {
            left_.figure = -1;
            generateOwn(ph.plan, params, w, ph.chords, seed_, ph.score);
        }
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
