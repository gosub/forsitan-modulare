// form.hpp - lusor's top layer: periods of two phrases, their cadences,
// their texture and what material each one opens with.
// doc/design/lusor.md 4.1.
//
// A period is two phrases of the same length. Three kinds:
//   antecedent and consequent  the same opening twice, the first ending open
//                              (half or deceptive cadence), the second closed
//   statement and repeat       the same phrase twice, both closed
//   contrast and return        something new, ending open, then the main
//                              idea of the piece again
// The cadence is fixed here, before harmony or melody write a note, so both
// can aim at it. "The same opening" is carried by a material number: the
// layers below seed the first bars of a phrase from its material, not from
// its position in the piece, so equal materials begin alike.
//
// The doc groups phrases into periods without saying how many phrases one
// holds; two is the simplest reading and the one built here.

#pragma once

#include "rng.hpp"
#include "score.hpp"
#include "tables.hpp"

namespace lusor {

enum PeriodKind { PERIOD_ANTECEDENT = 0, PERIOD_REPEAT, PERIOD_CONTRAST };

struct Form {
    uint64_t seed;
    int period;       // next period to plan
    int phrase;       // next phrase number
    double beat;      // where the next phrase starts
    int barsLeft;     // bars still to fill, or -1 for a piece without an end
    PhrasePlan pending[3];
    int pendingCount, pendingPos;
    int groupBars;    // the shortest group of phrases the style in force plans at once

    Form() { reset(1); }

    void reset(uint64_t s) {
        seed = s;
        period = 0;
        phrase = 0;
        beat = 0.0;
        barsLeft = -1;
        pendingCount = pendingPos = 0;
        groupBars = 4;
    }

    // The piece is over when a length was asked for and no period fits in
    // what is left of it.
    bool finished() const {
        return pendingPos >= pendingCount && barsLeft >= 0 && barsLeft < groupBars;
    }

    // Forget the second phrase of the period if it has not been handed out:
    // the next phrase starts a new period. For a change of style of writing,
    // which may change the metre and cannot wait for the period to end.
    void dropPending() {
        if (pendingPos < pendingCount) {
            phrase -= pendingCount - pendingPos;
            pendingPos = pendingCount;
        }
    }

    PhrasePlan next(const Params& p, const Writing& w, int writing) {
        if (pendingPos >= pendingCount) planPeriod(p, w, writing);
        PhrasePlan pl = pending[pendingPos++];
        pl.start = beat;
        beat += pl.length();
        if (barsLeft >= 0) barsLeft -= pl.bars;
        return pl;
    }

private:
    int pickTexture(Rng& rng, const Params& p, const Writing& w, bool second, double temp) {
        double e = clamp01(p.energy);
        double tw[TEX_COUNT];
        tw[TEX_MELODY] = 3.0;
        tw[TEX_ARPEGGIO] = 1.5;
        tw[TEX_CHORDAL] = 0.5 + 2.0 * e;
        tw[TEX_REPETITION] = 0.6 + e;
        tw[TEX_REST] = 1.2 * (1.0 - e) * (1.0 - e);
        // The climax belongs to the second half of a period, never the first.
        tw[TEX_CLIMAX] = second ? 4.0 * (e > 0.3 ? e - 0.3 : 0.0) : 0.0;
        for (int i = 0; i < TEX_COUNT; ++i) tw[i] *= w.texW[i];
        int t = rng.pick(tw, TEX_COUNT, temp);
        return t < 0 ? TEX_MELODY : t;
    }

    // FORM_BLUES: a chorus of twelve bars. Three phrases of four: a
    // statement, the statement again (the chords under it are what change),
    // and an answer that closes.
    void planChorus(const Params& p, const Writing& w, int writing) {
        Rng rng = stream(seed, L_FORM, (uint64_t)period, 0);
        double temp = temperatureOf(p.variation);
        groupBars = 12;
        bool closing = barsLeft >= 0 && barsLeft - 12 < 12;
        bool reuseMain = rng.chance(0.35);
        int texA = pickTexture(rng, p, w, false, temp);
        bool keepTex = rng.chance(0.5);
        int texB = pickTexture(rng, p, w, true, temp);
        if (keepTex) texB = texA;
        if (closing && (texB == TEX_REST || texB == TEX_REPETITION)) texB = TEX_MELODY;
        int mat = (period == 0 || closing || reuseMain) ? 0 : period + 1;
        for (int i = 0; i < 3; ++i) {
            PhrasePlan& q = pending[i];
            q.index = phrase++;
            q.period = period;
            q.posInPeriod = i;
            q.bars = 4;
            q.beatsPerBar = w.beatsPerBar;
            q.writing = writing;
            q.start = 0.0;
            q.cadence = i == 2 ? CAD_AUTHENTIC : CAD_HALF;
            q.texture = i == 2 ? texB : texA;
            q.material = i == 2 ? 100000 + period : mat;
            q.headBars = 2;
            q.offTonic = false;
            q.lastOfPeriod = i == 2;
            q.closing = closing && i == 2;
        }
        pendingCount = 3;
        pendingPos = 0;
        ++period;
    }

    void planPeriod(const Params& p, const Writing& w, int writing) {
        if (w.form == FORM_BLUES) {
            planChorus(p, w, writing);
            return;
        }
        groupBars = 4;
        Rng rng = stream(seed, L_FORM, (uint64_t)period, 0);
        double temp = temperatureOf(p.variation);

        // Phrase length: PHRASE LENGTH leans the choice among 2, 4 and 8 bars.
        static const int lens[3] = {2, 4, 8};
        double pl = clamp01(p.phraseLength);
        double lw[3];
        lw[0] = (1.0 - pl) * (1.0 - pl) * w.lenW[0];
        lw[1] = (2.0 * pl * (1.0 - pl) + 0.25) * w.lenW[1];
        lw[2] = pl * pl * w.lenW[2];
        if (barsLeft >= 0)
            for (int i = 0; i < 3; ++i)
                if (2 * lens[i] > barsLeft) lw[i] = 0.0;
        int li = rng.pick(lw, 3, temp);
        if (li < 0) li = 0;
        int bars = lens[li];
        bool closing = barsLeft >= 0 && barsLeft - 2 * bars < 4;

        // The kind of period. The first states the main idea; the last
        // returns to it and closes.
        double kw[3] = {3.0, 1.5, period == 0 ? 0.0 : 2.5};
        int kind = rng.pick(kw, 3, temp);
        bool reuseMain = rng.chance(0.35);
        bool deceptive = rng.chance(0.2);
        bool offTonic = rng.chance(0.6);
        if (period == 0 || closing) kind = PERIOD_ANTECEDENT;

        int fresh = period + 1;  // material 0 is the main idea
        int matA, matB;
        int cadA, cadB = CAD_AUTHENTIC;
        bool offA = false;
        if (kind == PERIOD_ANTECEDENT) {
            matA = matB = (period == 0 || closing || reuseMain) ? 0 : fresh;
            cadA = deceptive ? CAD_DECEPTIVE : CAD_HALF;
        } else if (kind == PERIOD_REPEAT) {
            matA = matB = fresh;
            cadA = CAD_AUTHENTIC;
        } else {
            matA = fresh;
            matB = 0;
            cadA = CAD_HALF;
            offA = offTonic;
        }

        int texA = pickTexture(rng, p, w, false, temp);
        bool keepTex = rng.chance(0.5);
        int texB = pickTexture(rng, p, w, true, temp);
        if (keepTex || kind == PERIOD_REPEAT) texB = texA;
        // The piece ends plainly, not on its loudest or its thinnest page.
        if (closing && (texB == TEX_REST || texB == TEX_REPETITION)) texB = TEX_MELODY;

        for (int i = 0; i < 2; ++i) {
            PhrasePlan& q = pending[i];
            q.index = phrase++;
            q.period = period;
            q.posInPeriod = i;
            q.bars = bars;
            q.beatsPerBar = w.beatsPerBar;
            q.writing = writing;
            q.start = 0.0;
            q.cadence = i == 0 ? cadA : cadB;
            q.texture = i == 0 ? texA : texB;
            q.material = i == 0 ? matA : matB;
            // The material covers the first half; a two-bar phrase keeps
            // one bar of it and one of its own.
            q.headBars = bars / 2;
            q.offTonic = i == 0 && offA;
            q.lastOfPeriod = i == 1;
            q.closing = closing && i == 1;
        }
        pendingCount = 2;
        pendingPos = 0;
        ++period;
    }
};

} // namespace lusor
