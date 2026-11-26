// fides - per-key physical parameters.
//
// The spike's keyboard model: Chaigne and Askenfelt's measured values at C2,
// C4 and C7 (JASA 95(2), 1994, table I), interpolated in log over the key
// number, with the number of unison strings by register. The profiles will
// replace these with numbers fitted to an analysis of real pianos.
#pragma once
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

namespace fides {

struct KeyParams {
	int key = 60;          // MIDI note
	double f0 = 261.63;    // fundamental of the ideal string, Hz
	double L = 0.62;       // speaking length, m
	double Ms = 3.93e-3;   // string mass, kg
	double B = 3.77e-4;    // inharmonicity, f_n = n f0 sqrt(1 + B n^2)
	double b1 = 0.5;       // frequency-independent loss, 1/s
	double b3 = 6.25e-9;   // loss growing with omega^2, s
	double bridge = 0.6;   // extra loss per string when in phase at the bridge, 1/s, at 100 Hz
	double bridgeExp = 0.0; // and its slope: bridge * (f / 100)^-bridgeExp
	double bridgeShift = 0.1; // frequency shift of the in-phase mode, rad/s per string
	int strings = 3;       // unison strings
	double detuneCents = 0.1; // spread of the unison, cents (each string drawn in +-)
	// and per partial: each string's partials stray from the series by their
	// own amount (its stiffness and terminations differ a little from its
	// neighbours'), so the beats do not scale with n, which would phase
	double detuneHz = 0.3; // spread, Hz, drawn per string and partial
	double strikeSpread = 0.05; // relative spread of the force on each string
	double panDb = 0;      // spread of each partial's left-right level difference, dB
	// second polarization (0 polH = vertical only)
	double polH = 0.0;     // share of the hammer's force going sideways (off: unfitted)
	double hLoss = 0.2;    // horizontal bridge admittance relative to vertical
	double vhCouple = 0.1; // oblique bridge term, also what H puts on the board
	double hCents = 0.3;   // horizontal modes' offset from the vertical, cents
	// longitudinal modes (Bank and Sujbert 2005): driven by the square of the
	// transverse slope, they put the phantom partials and the bass's
	// longitudinal ring on the bridge
	double fL1 = 0;        // first longitudinal mode, Hz (0 = from the geometry)
	double longQ = 100;    // their quality factor
	double longGain = 1;   // share of the longitudinal force the board takes (0 = off)
	double longMaxHz = 10000; // modes and products above this are left out
	// hammer
	double Mh = 2.97e-3;   // mass, kg
	double K = 4.5e9;      // felt stiffness, N / m^p
	double p = 2.5;        // felt exponent
	double alpha = 0.0;    // felt hysteresis (Stulov), s
	double beta = 0.12;    // strike point as a fraction of L
	double gainDb = 0;     // level trim of the key's bridge force, from the profile
	double maxHz = 1e9;    // partials above this are not built (0.45 fs at most)
	// The strike's push on the bridge, below the fundamental, reaches the
	// board through a high-pass at this frequency: a treble string sits at
	// the stiff end of the bridge and moves the board's low modes little.
	double thumpHz = 0;
	// The knock: what the action and the case add to a strike, apart from
	// the strings (see knock.hpp). Level in dB, off below -100.
	double knockDb = -200;

	double T() const { return (Ms / L) * (2 * L * f0) * (2 * L * f0); }
	double c() const { return 2 * L * f0; }
	double partialHz(int n) const { return n * f0 * std::sqrt(1 + B * n * n); }
	double bridgeLoss(double f) const { return bridge * std::pow(f / 100.0, -bridgeExp); }
	// Longitudinal wave speed sqrt(EA / mu): steel's 5050 m/s for a plain
	// string, slower for a wound one, whose winding adds mass but no
	// stiffness (0.64 puts C2's first mode at the 850 Hz its recording shows).
	double longHz() const {
		if (fL1 > 0) return fL1;
		double cL = 5050 * (key < 45 ? 0.64 : 1.0);
		return cL / (2 * L);
	}
	double EA() const {  // from mu (2 L fL1)^2
		double c = 2 * L * longHz();
		return Ms / L * c * c;
	}
};

namespace detail {

inline double lerpLog(double x, double x0, double x1, double y0, double y1) {
	double t = (x - x0) / (x1 - x0);
	return std::exp(std::log(y0) + t * (std::log(y1) - std::log(y0)));
}

inline double lerp(double x, double x0, double x1, double y0, double y1) {
	return y0 + (x - x0) / (x1 - x0) * (y1 - y0);
}

// One anchor of the keyboard model.
struct Anchor {
	int key;
	double L, Ms, eps, Mh, K, p, beta;
};

// Chaigne-Askenfelt table I, eps = B / pi^2.
static const Anchor kAnchors[3] = {
	{36, 1.90, 35.0e-3, 7.5e-6, 4.9e-3, 4.0e8, 2.3, 0.12},
	{60, 0.62, 3.93e-3, 3.82e-5, 2.97e-3, 4.5e9, 2.5, 0.12},
	{96, 0.09, 0.467e-3, 8.67e-4, 2.2e-3, 1.0e11, 3.0, 0.0625},
};

} // namespace detail

inline double keyHz(double key, double a4 = 440.0) {
	return a4 * std::pow(2.0, (key - 69.0) / 12.0);
}

// The grand of the spike: anchors at C2, C4 and C7, extrapolated outside.
inline KeyParams grandKey(int key) {
	using namespace detail;
	KeyParams k;
	k.key = key;
	k.f0 = keyHz(key);
	const Anchor& a = key < 60 ? kAnchors[0] : kAnchors[1];
	const Anchor& b = key < 60 ? kAnchors[1] : kAnchors[2];
	double x = key;
	k.L = lerpLog(x, a.key, b.key, a.L, b.L);
	k.Ms = lerpLog(x, a.key, b.key, a.Ms, b.Ms);
	double eps = lerpLog(x, a.key, b.key, a.eps, b.eps);
	k.B = eps * M_PI * M_PI;
	k.Mh = lerpLog(x, a.key, b.key, a.Mh, b.Mh);
	k.K = lerpLog(x, a.key, b.key, a.K, b.K);
	k.p = lerp(x, a.key, b.key, a.p, b.p);
	k.beta = lerp(x, a.key, b.key, a.beta, b.beta);
	if (k.beta < 0.05) k.beta = 0.05;
	if (k.beta > 0.15) k.beta = 0.15;
	// Wound single strings in the low bass, pairs above, triples from the tenor.
	k.strings = key < 32 ? 1 : key < 45 ? 2 : 3;
	// The wound strings' partials above 10 kHz are a hundred or more per key
	// and sit 80 dB under the note.
	if (key < 43) k.maxHz = 10000;
	k.thumpHz = std::min(0.4 * k.f0, 400.0);
	// How far apart the two microphones hear a partial: widest in the
	// middle, where the recording's partials sit up to 18 dB to one side;
	// little in the top octaves, where a note is a few partials and
	// spreading them would move the whole note off its knock.
	static const double pk[] = {21, 36, 48, 60, 72, 84, 108}, pv[] = {4, 4, 9, 10, 6, 2, 1};
	k.panDb = pv[6];
	for (int i = 1; i < 7; i++)
		if (key <= pk[i]) { k.panDb = lerp(x, pk[i - 1], pk[i], pv[i - 1], pv[i]); break; }
	return k;
}

} // namespace fides

namespace fides {

// Change the felt exponent keeping the force at 0.5 mm of compression the
// same, then scale the stiffness: how the profiles and the fitting tools
// state a felt relative to the Chaigne-Askenfelt hammer of the same key.
inline void setFelt(KeyParams& k, double p, double kscale) {
	if (p > 0) {
		k.K *= std::pow(5e-4, k.p - p);
		k.p = p;
	}
	k.K *= kscale;
}

// A profile table (res/fides/<name>.txt): one line per key with the
// parameters fitted to an analysis of a real piano. Lines start with the
// key; '#' lines are comments. Columns: key strings cents B b1 b3 sb g,
// then optionally kscale p (the felt, see setFelt), then optionally the
// key's level trim in dB (the balance across the keyboard, which the felt
// and the losses do not set), then optionally the longitudinal gain, then
// optionally the unison's per-partial detuning in Hz.
struct Profile {
	std::vector<KeyParams> keys;  // 21..108 when loaded

	bool load(const char* path) {
		FILE* f = std::fopen(path, "r");
		if (!f) return false;
		char line[512];
		keys.clear();
		while (std::fgets(line, sizeof line, f)) {
			if (line[0] == '#' || line[0] == '\n') continue;
			int key, strings;
			double cents, B, b1, b3, sb, g, ks = 1, fp = 0, gain = 0, lg = -1, dh = -1, kn = -200, th = -1;
			int got = std::sscanf(line, "%d %d %lf %lf %lf %lf %lf %lf %lf %lf %lf %lf %lf %lf %lf", &key,
			                      &strings, &cents, &B, &b1, &b3, &sb, &g, &ks, &fp, &gain, &lg, &dh, &kn, &th);
			if (got != 8 && got < 10)
				continue;
			KeyParams k = grandKey(key);
			k.strings = strings;
			k.f0 = keyHz(key) * std::pow(2.0, cents / 1200.0);
			k.B = B;
			k.b1 = b1;
			k.b3 = b3;
			k.bridge = sb;
			k.bridgeExp = g;
			setFelt(k, fp, ks);
			k.gainDb = gain;
			if (lg >= 0) k.longGain = lg;
			if (dh >= 0) k.detuneHz = dh;
			k.knockDb = kn;
			if (th >= 0) k.thumpHz = th;
			keys.push_back(k);
		}
		std::fclose(f);
		return keys.size() == 88;
	}

	KeyParams key(int k) const {
		if (keys.empty()) return grandKey(k);
		if (k < 21) k = 21;
		if (k > 108) k = 108;
		return keys[k - 21];
	}
};

} // namespace fides
