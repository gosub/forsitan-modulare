// fides - the soundboard, shared by every string.
//
// The board is linear and the same for every key (to a first approximation:
// the bridge point moves along it), so it is one filter after the sum of all
// strings, not one per note. Here it is an impulse response synthesised from
// a modal model of a plate: modes at a density of one every few Hz, a loss
// factor that makes high modes ring for less time, amplitudes drawn at random
// under a mobility envelope, two pickup points for the two channels.
//
// The spike convolves offline by FFT; the module will need a partitioned
// convolver (or a modal bank run directly) on the audio thread.
#pragma once
#include <algorithm>
#include <cmath>
#include <complex>
#include <vector>

#include "modal.hpp"

namespace fides {

struct BoardParams {
	double seconds = 1.0;
	double fLow = 45, fHigh = 9000;
	double modesPerHz = 0.08;   // a large grand board: about one every 12 Hz
	double eta = 0.025;         // loss factor; T60 = 2.2 / (f eta)
	double etaHighHz = 2500;    // above this the loss factor rises
	double rolloffHz = 4000;    // the mobility envelope's corner (second order)
	double lowHz = 40;          // and its low corner
	double direct = 0.35;       // energy of the non-resonant path, relative to the modes
	// Radiation efficiency: below its coincidence frequency a plate radiates
	// poorly, so what reaches the air tilts up. A first-order high-pass at
	// radHz on the whole response (0 = off).
	double radHz = 1500;
	// A measured transfer (Hz, dB): when set, the response's smoothed
	// magnitude is reshaped to it, and rolloff, lowHz and radHz are not used.
	std::vector<std::pair<double, double>> curve;
	// Measured ring times (Hz, seconds to -60 dB): when set, each mode's
	// loss comes from here and eta is not used.
	std::vector<std::pair<double, double>> t60;
	// A second set of modes, every other one: its own ring times (log
	// seconds) and its level against the first set (dB).
	std::vector<std::pair<double, double>> t60b, mixb;
	// How alike the two pickups hear each mode (0 = drawn apart). Apart, a
	// partial that lands where they differ most sits far to one side while
	// the knock under it stays centred, and the two no longer sound as one.
	double stereoCorr = 0.8;
	// The response's rise, seconds (a raised cosine). Half a millisecond only
	// removes the click a sum of sines at random phase starts with; longer is
	// the build-up heard from a distance.
	double fadeIn = 0.0005;
	uint64_t seed = 3;
};

inline void fft(std::vector<std::complex<double>>& a, bool inverse);

struct BoardIR {
	std::vector<float> l, r;
	double fs;
};

// dB of a (Hz, dB) table at f, linear in log frequency, held at the ends.
inline double curveDb(const std::vector<std::pair<double, double>>& c, double f) {
	if (f <= c.front().first) return c.front().second;
	if (f >= c.back().first) return c.back().second;
	for (size_t i = 1; i < c.size(); i++)
		if (f < c[i].first) {
			double t = std::log(f / c[i - 1].first) / std::log(c[i].first / c[i - 1].first);
			return c[i - 1].second + t * (c[i].second - c[i - 1].second);
		}
	return c.back().second;
}

// Reshape both channels so their magnitude, smoothed over a sixth of an
// octave, follows the curve. The fine structure (the modes) stays.
inline void shapeToCurve(std::vector<double>& L, std::vector<double>& R,
                         const std::vector<std::pair<double, double>>& curve, double fs) {
	size_t n = 1;
	while (n < L.size() * 2) n <<= 1;
	for (std::vector<double>* v : {&L, &R}) {
		std::vector<std::complex<double>> X(n);
		for (size_t i = 0; i < v->size(); i++) X[i] = (*v)[i];
		fft(X, false);
		size_t half = n / 2;
		std::vector<double> pw(half + 1), cum(half + 2, 0.0);
		for (size_t k = 0; k <= half; k++) pw[k] = std::norm(X[k]);
		for (size_t k = 0; k <= half; k++) cum[k + 1] = cum[k] + pw[k];
		for (size_t k = 1; k <= half; k++) {
			double f = k * fs / n;
			double lo = f * std::pow(2.0, -1.0 / 12), hi = f * std::pow(2.0, 1.0 / 12);
			size_t a = std::max<size_t>(1, (size_t)(lo * n / fs)), z = std::min(half, (size_t)(hi * n / fs) + 1);
			double mean = (cum[z + 1] - cum[a]) / (double)(z + 1 - a);
			double g = std::pow(10.0, curveDb(curve, f) / 20) / std::sqrt(mean + 1e-30);
			X[k] *= g;
			if (k < half) X[n - k] = std::conj(X[k]);
		}
		X[0] = 0;
		fft(X, true);
		for (size_t i = 0; i < v->size(); i++) (*v)[i] = X[i].real();
	}
}

inline BoardIR synthBoard(const BoardParams& b, double fs) {
	BoardIR ir;
	ir.fs = fs;
	int n = (int)(b.seconds * fs);
	std::vector<double> L(n, 0.0), R(n, 0.0);
	Rng rng(b.seed);
	int count = (int)((b.fHigh - b.fLow) * b.modesPerHz);
	for (int m = 0; m < count; m++) {
		double f = b.fLow + (b.fHigh - b.fLow) * rng.uni();
		double eta = b.eta * (1 + std::pow(f / b.etaHighHz, 2));
		double sig = M_PI * f * eta;  // T60 = 6.9 / sig
		if (!b.t60.empty()) sig = 6.9 / std::exp(curveDb(b.t60, f));  // the table holds log seconds
		const bool second = !b.t60b.empty() && (m & 1);
		if (second) sig = 6.9 / std::exp(curveDb(b.t60b, f));
		double env = 1.0;
		if (b.curve.empty()) {
			env = 1.0 / std::sqrt(1 + std::pow(f / b.rolloffHz, 2));
			env *= 1.0 / std::sqrt(1 + std::pow(b.lowHz / f, 4));
		}
		// amplitudes per pickup: gaussian-ish draws, sign included
		double al = env * (rng.sym() + rng.sym() + rng.sym());
		double ar = env * (rng.sym() + rng.sym() + rng.sym());
		ar = b.stereoCorr * al + std::sqrt(1 - b.stereoCorr * b.stereoCorr) * ar;
		if (second) {
			double g = std::pow(10.0, curveDb(b.mixb, f) / 20);
			al *= g; ar *= g;
		}
		double ph = 2 * M_PI * rng.uni();
		double w = 2 * M_PI * f / fs;
		double decay = std::exp(-sig / fs);
		int len = std::min(n, (int)(9.0 / sig * fs) + 1);
		std::complex<double> z(std::cos(ph), std::sin(ph)), p = std::polar(decay, w);
		for (int i = 0; i < len; i++) {
			L[i] += al * z.imag();
			R[i] += ar * z.imag();
			z *= p;
		}
	}
	// a short fade-in removes the click a sum of sines at random phase starts with
	int fin = std::max(1, (int)(b.fadeIn * fs));
	double peak = 0;
	for (int i = 0; i < n; i++) {
		double g = i < fin ? (b.fadeIn > 0.001 ? 0.5 - 0.5 * std::cos(M_PI * i / fin) : (double)i / fin) : 1;
		L[i] *= g; R[i] *= g;
	}
	double el = 0, er = 0;
	for (int i = 0; i < n; i++) { el += L[i] * L[i]; er += R[i] * R[i]; }
	peak = std::sqrt(std::max(el, er));
	// The non-resonant part of the board's mobility: what lets a partial that
	// falls between two modes radiate anyway. A short smooth pulse, low-passed
	// at the rolloff, of the given energy relative to the modes.
	if (b.direct > 0) {
		int half = (int)(2 * fs / b.rolloffHz) + 1;
		std::vector<double> pulse(2 * half + 1);
		double e = 0;
		for (int i = -half; i <= half; i++) {
			double g = std::exp(-0.5 * std::pow(i * b.rolloffHz * 2 * M_PI / fs, 2));
			pulse[i + half] = g;
			e += g * g;
		}
		double a = std::sqrt(b.direct) * peak / std::sqrt(e);
		for (int i = 0; i <= 2 * half && i < n; i++) {
			L[i] += a * pulse[i];
			R[i] += a * pulse[i];
		}
		el = er = 0;
		for (int i = 0; i < n; i++) { el += L[i] * L[i]; er += R[i] * R[i]; }
		peak = std::sqrt(std::max(el, er));
	}
	// Fade the last quarter out: the low modes outlast the response, and a
	// hard cut there is a step that the shaping below (zero phase) would
	// smear backwards into a burst just before the end.
	auto fadeOut = [&](double share) {
		int nf = (int)(share * n);
		for (int i = 0; i < nf; i++) {
			double g = 0.5 - 0.5 * std::cos(M_PI * i / nf);
			L[n - 1 - i] *= g; R[n - 1 - i] *= g;
		}
	};
	fadeOut(0.25);
	if (!b.curve.empty()) {
		shapeToCurve(L, R, b.curve, fs);
		fadeOut(0.05);
		el = er = 0;
		for (int i = 0; i < n; i++) { el += L[i] * L[i]; er += R[i] * R[i]; }
		peak = std::sqrt(std::max(el, er));
	} else if (b.radHz > 0) {
		// bilinear one-pole high-pass
		double c = std::tan(M_PI * b.radHz / fs);
		double a0 = 1 / (1 + c), a1 = (1 - c) / (1 + c);
		for (std::vector<double>* v : {&L, &R}) {
			double x1 = 0, y1 = 0;
			for (int i = 0; i < n; i++) {
				double x = (*v)[i];
				double y = a0 * (x - x1) + a1 * y1;
				x1 = x; y1 = y;
				(*v)[i] = y;
			}
		}
		el = er = 0;
		for (int i = 0; i < n; i++) { el += L[i] * L[i]; er += R[i] * R[i]; }
		peak = std::sqrt(std::max(el, er));
	}
	ir.l.resize(n); ir.r.resize(n);
	for (int i = 0; i < n; i++) {
		ir.l[i] = (float)(L[i] / peak);
		ir.r[i] = (float)(R[i] / peak);
	}
	return ir;
}

// In-place radix-2 FFT, n a power of two.
inline void fft(std::vector<std::complex<double>>& a, bool inverse) {
	size_t n = a.size();
	for (size_t i = 1, j = 0; i < n; i++) {
		size_t bit = n >> 1;
		for (; j & bit; bit >>= 1) j ^= bit;
		j ^= bit;
		if (i < j) std::swap(a[i], a[j]);
	}
	for (size_t len = 2; len <= n; len <<= 1) {
		double ang = 2 * M_PI / len * (inverse ? 1 : -1);
		std::complex<double> wl(std::cos(ang), std::sin(ang));
		for (size_t i = 0; i < n; i += len) {
			std::complex<double> w(1);
			for (size_t j = 0; j < len / 2; j++) {
				std::complex<double> u = a[i + j], v = a[i + j + len / 2] * w;
				a[i + j] = u + v;
				a[i + j + len / 2] = u - v;
				w *= wl;
			}
		}
	}
	if (inverse)
		for (auto& v : a) v /= (double)n;
}

inline std::vector<float> convolve(const std::vector<float>& x, const std::vector<float>& h) {
	size_t m = x.size() + h.size() - 1, n = 1;
	while (n < m) n <<= 1;
	std::vector<std::complex<double>> A(n), H(n);
	for (size_t i = 0; i < x.size(); i++) A[i] = x[i];
	for (size_t i = 0; i < h.size(); i++) H[i] = h[i];
	fft(A, false);
	fft(H, false);
	for (size_t i = 0; i < n; i++) A[i] *= H[i];
	fft(A, true);
	std::vector<float> y(m);
	for (size_t i = 0; i < m; i++) y[i] = (float)A[i].real();
	return y;
}

} // namespace fides
