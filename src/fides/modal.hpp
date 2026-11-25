// fides - a piano key as modal strings coupled at the bridge.
//
// Each partial of each unison string is a complex one-pole resonator (a
// decaying phasor) at f_n = n f0' sqrt(1 + B n^2), f0' the string's own
// detuned fundamental. The strings of one partial share the bridge: every
// sample each is pulled by the sum of all of them, through a complex
// coupling whose real part is the bridge's loss and whose imaginary part its
// frequency shift. That is Weinreich's coupled unison: the in-phase motion
// loses N times the bridge loss and decays fast (the prompt sound), the
// motions that cancel at the bridge keep only the string's own loss (the
// aftersound), and detuning mixes the two, which is the beating.
//
// Each string also moves in two polarizations, vertical (into the board) and
// horizontal. The bridge yields far less sideways, so horizontal modes lose
// little there and ring on; the hammer gives them a small share of its blow,
// and the bridge's oblique motion trades energy between the two. That is the
// second source of the two-stage decay, and the one a lone string has
// (Weinreich 1977; the polarizations of Bank's and qiano's piano models).
//
// Input: the hammer's force (N), projected on each mode by sin(n pi beta).
// Output: the force the strings put on the bridge, at the end away from the
// hammer: (-1)^n T n pi / L times each mode's displacement.
#pragma once
#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdint>
#include <vector>

#include "params.hpp"

namespace fides {

struct Rng {
	uint64_t s;
	explicit Rng(uint64_t seed) : s(seed * 2654435761ull + 0x9e3779b97f4a7c15ull) {}
	double uni() {  // [0, 1)
		s ^= s << 13; s ^= s >> 7; s ^= s << 17;
		return (s >> 11) * (1.0 / 9007199254740992.0);
	}
	double sym() { return 2 * uni() - 1; }
};

class ModalKey {
public:
	struct Mode {
		float pr, pi;      // pole
		float zr, zi;      // state
		float gin;         // input gain (hammer projection, per string spread)
	};
	// partial-major: for partial p, the S vertical modes, then (when there
	// are two polarizations) the S horizontal ones: mode[p * W + s], W = S * Q
	std::vector<Mode> modes;
	// bridge coupling per partial: vertical-vertical, vertical-horizontal,
	// horizontal-horizontal (complex, as c = p (sigma + i delta) dt)
	std::vector<float> cvr, cvi, cxr, cxi, chr, chi;
	std::vector<float> gout;    // output weight per partial
	int S = 1, Q = 1, W = 1, P = 0;
	float hOut = 0;            // what the horizontal motion puts on the board
	double fs = 48000;

	void build(const KeyParams& k, double fs_, uint64_t seed = 1, double maxHz = 0) {
		fs = fs_;
		S = std::max(1, k.strings);
		Q = k.polH > 0 ? 2 : 1;
		W = S * Q;
		if (maxHz <= 0) maxHz = 0.45 * fs;
		Rng rng(seed + (uint64_t)k.key * 7919);
		std::vector<double> det(S), gain(S), hgain(S);
		for (int s = 0; s < S; s++) {
			det[s] = S == 1 ? 0 : k.detuneCents * (S == 2 ? (s ? 0.5 : -0.5) : (s - 1) * 1.0)
			                   + 0.3 * k.detuneCents * rng.sym();
			gain[s] = 1 + k.strikeSpread * rng.sym();
			// the hammer's oblique share differs from string to string
			hgain[s] = k.polH * (1 + 0.5 * rng.sym());
		}
		const double T = k.T();
		const double rho = k.Ms / k.L;
		const double dt = 1 / fs;
		const double trim = std::pow(10.0, k.gainDb / 20);
		hOut = (float)k.vhCouple;
		modes.clear(); gout.clear();
		cvr.clear(); cvi.clear(); cxr.clear(); cxi.clear(); chr.clear(); chi.clear();
		P = 0;
		for (int n = 1; n < 400; n++) {
			double fn = k.partialHz(n);
			if (fn > maxHz) break;
			double w = 2 * M_PI * fn;
			double sig = k.b1 + k.b3 * w * w;
			double proj = std::sin(n * M_PI * k.beta);
			// modal mass rho L / 2; displacement = Im(z) / (m w)
			double m = 0.5 * rho * k.L;
			for (int q = 0; q < Q; q++)
				for (int s = 0; s < S; s++) {
					double cents = det[s] + (q ? k.hCents : 0);
					double ws = w * std::pow(2.0, cents / 1200.0);
					std::complex<double> p = std::exp(std::complex<double>(-sig * dt, ws * dt));
					Mode md;
					md.pr = (float)p.real(); md.pi = (float)p.imag();
					md.zr = md.zi = 0;
					md.gin = (float)(proj * (q ? hgain[s] : gain[s]) * dt);
					modes.push_back(md);
				}
			// The bridge as a 2 x 2 admittance: the vertical one (loss and
			// shift), the horizontal a fraction hLoss of it, and the oblique
			// term vhCouple that lets each polarization drive the other.
			std::complex<double> p0 = std::exp(std::complex<double>(-sig * dt, w * dt));
			std::complex<double> yv(k.bridgeLoss(fn) * dt, -k.bridgeShift * dt);
			std::complex<double> cv = p0 * yv, cx = p0 * yv * k.vhCouple, ch = p0 * yv * k.hLoss;
			cvr.push_back((float)cv.real()); cvi.push_back((float)cv.imag());
			cxr.push_back((float)cx.real()); cxi.push_back((float)cx.imag());
			chr.push_back((float)ch.real()); chi.push_back((float)ch.imag());
			// The bridge is the far end from the hammer, so the slope there
			// carries cos(n pi): without it the modes sum to the force at the
			// hammer's end, and the push of the hammer reaches the board whole.
			double sign = (n & 1) ? -1.0 : 1.0;
			gout.push_back((float)(trim * sign * T * n * M_PI / k.L / (m * w)));
			P++;
		}
	}

	// One sample: hammer force in, bridge force out.
	float process(float force) {
		float out = 0;
		Mode* m = modes.data();
		for (int p = 0; p < P; p++, m += W) {
			float vr = 0, vi = 0, hr = 0, hi = 0;
			for (int s = 0; s < S; s++) { vr += m[s].zr; vi += m[s].zi; }
			for (int s = S; s < W; s++) { hr += m[s].zr; hi += m[s].zi; }
			// pull on each polarization: c_vv V + c_vh H, and c_vh V + c_hh H
			float kvr = cvr[p] * vr - cvi[p] * vi + cxr[p] * hr - cxi[p] * hi;
			float kvi = cvr[p] * vi + cvi[p] * vr + cxr[p] * hi + cxi[p] * hr;
			float khr = cxr[p] * vr - cxi[p] * vi + chr[p] * hr - chi[p] * hi;
			float khi = cxr[p] * vi + cxi[p] * vr + chr[p] * hi + chi[p] * hr;
			for (int s = 0; s < W; s++) {
				Mode& md = m[s];
				float ar = s < S ? kvr : khr, ai = s < S ? kvi : khi;
				float zr = md.pr * md.zr - md.pi * md.zi - ar + md.gin * force;
				float zi = md.pr * md.zi + md.pi * md.zr - ai;
				md.zr = zr; md.zi = zi;
			}
			out += gout[p] * (vi + hOut * hi);
		}
		return out;
	}

	// A damper: multiply every pole's radius, rising loss with frequency.
	void damp(double extraSigma0, double extraPerHz) {
		for (Mode& md : modes) {
			double f = std::atan2(md.pi, md.pr) * fs / (2 * M_PI);
			double r = std::exp(-(extraSigma0 + extraPerHz * f) / fs);
			md.pr *= (float)r; md.pi *= (float)r;
		}
	}
};

} // namespace fides
