// fides - the knock: what a strike sounds like apart from its strings.
//
// Under a treble note's fundamental a recording still has sound: the key
// meeting the keybed, the hammer's blow through the action and the frame, the
// case ringing. It rises to its loudest within some 15 ms, is strongest
// between a few hundred Hz and 1 kHz, and is 20 dB down after 150 ms. It
// grows with the hammer's velocity, and every key has its own level.
//
// It does not depend on the strings, so it is one stereo response for the
// whole instrument, synthesised as the board is (random modes under a
// measured level curve, here with measured ring times too: a prompt set that
// is gone in a quarter of a second and a weaker one that rings on), and a strike
// plays it once, scaled by the key's level and the hammer's velocity. That
// costs a sample player, not a filter.
#pragma once
#include <cstdio>

#include "board.hpp"

namespace fides {

// A knock table (res/fides/<name>_knock.txt): lines of Hz, level in dB, the
// prompt modes' seconds to -60 dB, the tail modes' seconds, and the tail's
// level against the prompt in dB.
inline bool loadKnock(const char* path, BoardParams& b) {
	FILE* f = std::fopen(path, "r");
	if (!f) return false;
	char line[256];
	b.curve.clear(); b.t60.clear(); b.t60b.clear(); b.mixb.clear();
	while (std::fgets(line, sizeof line, f)) {
		double hz, db, t, tb, mix;
		if (line[0] == '#' || std::sscanf(line, "%lf %lf %lf %lf %lf", &hz, &db, &t, &tb, &mix) != 5) continue;
		b.curve.push_back(std::make_pair(hz, db));
		b.t60.push_back(std::make_pair(hz, std::log(t)));
		b.t60b.push_back(std::make_pair(hz, std::log(tb)));
		b.mixb.push_back(std::make_pair(hz, mix));
	}
	std::fclose(f);
	if (b.curve.empty()) return false;
	b.fLow = b.curve.front().first;
	b.fHigh = b.curve.back().first;
	b.seconds = 1.5;
	b.modesPerHz = 0.2;
	b.direct = 0;
	b.stereoCorr = 0.5;
	b.seed = 11;
	return true;
}

// Above a note's fundamental the knock is under the tone and cannot be told
// from it in a recording, so there it is taken away: a strike plays the
// response through two one-pole low-passes at the fundamental (keys above
// 1 kHz play it whole). What is left under a bass note is a low thud.
inline double knockLowpassHz(const KeyParams& k) { return k.f0 < 1000 ? k.f0 : 0.0; }

// One strike's knock, added to l and r from sample 0.
inline void addKnock(const BoardIR& ir, const KeyParams& k, double hammerV, float* l, float* r, int len);

// The knock's amplitude for a strike: the key's level times the hammer's
// velocity (m/s).
static double kKnockRise = 0.004;  // seconds

inline double knockGain(const KeyParams& k, double hammerV) {
	return k.knockDb < -100 ? 0.0 : std::pow(10.0, k.knockDb / 20) * hammerV;
}

inline void addKnock(const BoardIR& ir, const KeyParams& k, double hammerV, float* l, float* r, int len) {
	const double g = knockGain(k, hammerV);
	if (g <= 0) return;
	const double fc = knockLowpassHz(k);
	const double a = fc > 0 ? 1 - std::exp(-2 * M_PI * fc / ir.fs) : 1.0;
	double l1 = 0, l2 = 0, r1 = 0, r2 = 0;
	// The knock comes up over a few ms, as the recording's does: all its
	// modes starting at once would put a spike on the strike.
	const int rise = (int)(kKnockRise * ir.fs);
	for (int i = 0; i < len && i < (int)ir.l.size(); i++) {
		l1 += a * (ir.l[i] - l1); l2 += a * (l1 - l2);
		r1 += a * (ir.r[i] - r1); r2 += a * (r1 - r2);
		const double e = i < rise ? g * (0.5 - 0.5 * std::cos(M_PI * i / rise)) : g;
		l[i] += (float)(e * l2);
		r[i] += (float)(e * r2);
	}
}

} // namespace fides
