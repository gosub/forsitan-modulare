// fides - the hammer-string contact, simulated by finite differences.
//
// A stiff, lossy string (Chaigne-Askenfelt 1994, in the form of Bilbao's
// "Numerical Sound Synthesis", ch. 7) struck by a felt hammer whose force
// is F = K [x^p + alpha d/dt(x^p)] while the felt is compressed (Stulov's
// hysteresis; alpha = 0 is the plain power law). The result is the force
// pulse the hammer puts into the string, sampled at the output rate: the
// runtime strings are driven by it, so the nonlinear part of the piano never
// runs per sample during playback.
//
// Not real-time code: it allocates, and takes a few milliseconds per strike.
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

#include "params.hpp"

namespace fides {

struct HammerResult {
	std::vector<float> force;  // N, at the output rate, from first contact
	double contactMs = 0;      // until the hammer last left the string
	double peakN = 0;
	int contacts = 0;          // separate contacts (treble hammers bounce)
};

// Windowed-sinc decimation by an integer factor.
inline std::vector<float> decimate(const std::vector<double>& x, int factor) {
	const int half = 16 * factor;
	std::vector<double> h(2 * half + 1);
	double fc = 0.45 / factor;  // of the high rate
	double sum = 0;
	for (int i = -half; i <= half; i++) {
		double t = i;
		double s = t == 0 ? 2 * fc : std::sin(2 * M_PI * fc * t) / (M_PI * t);
		double w = 0.42 + 0.5 * std::cos(M_PI * t / half) + 0.08 * std::cos(2 * M_PI * t / half);
		h[i + half] = s * w;
		sum += s * w;
	}
	for (double& v : h) v /= sum;
	std::vector<float> y;
	for (size_t n = 0; n < x.size(); n += factor) {
		double acc = 0;
		for (int i = -half; i <= half; i++) {
			long j = (long)n - i;
			if (j >= 0 && j < (long)x.size()) acc += h[i + half] * x[j];
		}
		y.push_back((float)acc);
	}
	return y;
}

// v0: hammer velocity in m/s (about 0.5 pp to 5 ff).
inline HammerResult strike(const KeyParams& k, double v0, double fsOut, int over = 8,
                           double maxMs = 25.0) {
	const double fs = fsOut * over;
	const double dt = 1.0 / fs;
	const double rho = k.Ms / k.L;
	const double T = k.T();
	const double c2 = T / rho;
	const double kappa2 = k.B / (M_PI * M_PI) * c2 * k.L * k.L;
	const double s0 = k.b1;
	// b3 omega^2 loss, mapped to the d/dt d2/dx2 term: sigma1 k^2 = b3 omega^2
	const double s1 = k.b3 * c2;
	// grid: the stability limit, then round down to whole intervals
	double a = c2 * dt * dt + 4 * s1 * dt;
	double hmin = std::sqrt(0.5 * (a + std::sqrt(a * a + 16 * kappa2 * dt * dt)));
	int N = std::max(8, (int)std::floor(k.L / hmin));
	const double h = k.L / N;

	const double l2 = c2 * dt * dt / (h * h);
	const double mu2 = kappa2 * dt * dt / (h * h * h * h);
	const double q = 2 * s1 * dt / (h * h);
	const double d0 = 1 + s0 * dt;

	std::vector<double> u(N + 1, 0.0), u1(N + 1, 0.0), u2(N + 1, 0.0);
	auto at = [&](const std::vector<double>& w, int i) -> double {
		// simply supported ends: u = 0 and u'' = 0, so the ghost points are odd
		if (i <= 0) return i == 0 ? 0.0 : -w[-i];
		if (i >= N) return i == N ? 0.0 : -w[2 * N - i];
		return w[i];
	};

	// strike point, spread over two grid points
	double xs = k.beta * N;
	int i0 = std::max(1, std::min(N - 2, (int)std::floor(xs)));
	double fr = xs - i0;
	double w0 = 1 - fr, w1 = fr;

	double eta = 0, eta1 = -v0 * dt;  // hammer position, at t and t - dt
	double prevComp = 0;
	std::vector<double> F;
	HammerResult res;
	bool inContact = false;
	int lastContact = 0;
	const int maxN = (int)(maxMs * 1e-3 * fs);
	for (int n = 0; n < maxN; n++) {
		double us = w0 * u1[i0] + w1 * u1[i0 + 1];
		double comp = eta - us;  // felt compression
		double f = 0;
		if (comp > 0) {
			double cp = std::pow(comp, k.p);
			double dcp = (cp - std::pow(std::max(prevComp, 0.0), k.p)) / dt;
			f = k.K * (cp + k.alpha * dcp);
			if (f < 0) f = 0;
			if (!inContact) res.contacts++;
			inContact = true;
			lastContact = n;
		} else {
			inContact = false;
		}
		prevComp = comp;
		F.push_back(f);
		res.peakN = std::max(res.peakN, f);

		// string update
		for (int i = 1; i < N; i++) {
			double lap1 = at(u1, i + 1) - 2 * u1[i] + at(u1, i - 1);
			double lap2 = at(u2, i + 1) - 2 * u2[i] + at(u2, i - 1);
			double bih = at(u1, i + 2) - 4 * at(u1, i + 1) + 6 * u1[i] - 4 * at(u1, i - 1) + at(u1, i - 2);
			double v = 2 * u1[i] - u2[i] * (1 - s0 * dt) + l2 * lap1 - mu2 * bih + q * (lap1 - lap2);
			u[i] = v / d0;
		}
		double fq = f * dt * dt / (rho * h) / d0;
		u[i0] += w0 * fq;
		u[i0 + 1] += w1 * fq;
		u[0] = u[N] = 0;
		std::swap(u2, u1);
		std::swap(u1, u);

		// hammer: M eta'' = -F
		double e = 2 * eta - eta1 - dt * dt * f / k.Mh;
		eta1 = eta;
		eta = e;

		// done once the hammer has left for good and is moving away
		if (!inContact && res.contacts > 0 && n - lastContact > (int)(3e-3 * fs) && eta < eta1)
			break;
	}
	res.contactMs = 1e3 * lastContact / fs;
	res.force = decimate(F, over);
	return res;
}

// MIDI velocity to hammer velocity, exponential in velocity. Askenfelt and
// Jansson measured about 0.5 m/s at pp to 5 m/s at ff; the range here was
// fitted with the felt against the Salamander velocity layers (see the
// analysis notes), and is the narrower 1.2 - 4.5 m/s.
static const double kHammerVmin = 1.2, kHammerVmax = 4.5;
inline double hammerVelocity(double vel127, double vmin = kHammerVmin, double vmax = kHammerVmax) {
	double t = std::max(1.0, std::min(127.0, vel127)) / 127.0;
	return vmin * std::pow(vmax / vmin, t);
}

} // namespace fides
