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
#include <cstring>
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

// Four floats at a time (GCC and clang vector extension: SSE on x86, NEON on
// ARM). The modes are laid out so that one vector holds four partials of one
// string, and the loop over partials is the vector loop.
typedef float v4 __attribute__((vector_size(16)));
// the same, read out of an array of floats
typedef float v4m __attribute__((vector_size(16), may_alias));
static inline v4 v4set(float x) { return (v4){x, x, x, x}; }

// The strings run up to this many samples at a time: a block of partials
// keeps its state in registers for the whole run, instead of being read from
// memory and written back at every sample.
static const int kBlock = 32;

// Working space of one run, shared by all the keys (nothing in it is kept).
struct Scratch {
	// n q_n of the partials that force the longitudinal modes, over the run:
	// q[(n - 1) * kBlock + i]
	std::vector<float> q;
	void reserve(int blocks) { if ((int)q.size() < blocks * 4 * kBlock) q.resize((size_t)blocks * 4 * kBlock); }
};

class ModalKey {
public:
	// Per string and polarization (lane w = q * S + s), per block of four
	// partials: pole, state, input gain (hammer projection and spread).
	struct Lane { std::vector<v4> pr, pi, zr, zi, gin; };
	std::vector<Lane> lanes;
	// bridge coupling per partial: vertical-vertical, vertical-horizontal,
	// horizontal-horizontal (complex, as c = p (sigma + i delta) dt)
	std::vector<v4> cvr, cvi, cxr, cxi, chr, chi;
	std::vector<v4> gout;       // output weight per partial
	// and its share to the left and the right channel (KeyParams::panDb)
	std::vector<v4> goutL, goutR;
	int S = 1, Q = 1, W = 1, P = 0;
	int B = 0;                  // blocks of four partials
	int active = 0;             // blocks still awake, from the bottom
	float hOut = 0;            // what the horizontal motion puts on the board
	double fs = 48000;
	// Sleep: the partials die from the top (the loss grows with frequency),
	// so every so often the top block awake is put to sleep if what it adds
	// to the bridge is this far under the loudest the key has been since it
	// was struck. A strike wakes every partial. 0 = never sleep.
	float sleepRel = 1e-5f;     // -100 dB
	float floorAbs = 0;         // partials under this bridge force sleep too (the instrument's masking floor)
	float peak = 0;
	int tick = 0;
	bool struck = false;
	// longitudinal modes: pole, state, and the forcing and output weights
	struct Long { float pr, pi, zr, zi, gin, gout; };
	std::vector<Long> longs;
	std::vector<v4> qw;         // transverse state to n q_n, per partial
	int PL = 0;                 // partials taking part in the products
	// one-pole high-pass on the output (KeyParams::thumpHz)
	float hpA = 0, hpXL = 0, hpYL = 0, hpXR = 0, hpYR = 0;

	void build(const KeyParams& k, double fs_, uint64_t seed = 1, double maxHz = 0) {
		fs = fs_;
		S = std::max(1, k.strings);
		Q = k.polH > 0 ? 2 : 1;
		W = S * Q;
		if (maxHz <= 0) maxHz = std::min(0.45 * fs, k.maxHz);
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
		P = 0;
		for (int n = 1; n < 400 && k.partialHz(n) <= maxHz; n++) P = n;
		B = (P + 3) / 4;
		const v4 zero = v4set(0);
		lanes.assign(W, Lane());
		for (Lane& l : lanes) {
			l.pr.assign(B, zero); l.pi.assign(B, zero); l.zr.assign(B, zero);
			l.zi.assign(B, zero); l.gin.assign(B, zero);
		}
		for (std::vector<v4>* v : {&cvr, &cvi, &cxr, &cxi, &chr, &chi, &gout, &goutL, &goutR}) v->assign(B, zero);
		Rng prng(seed * 31 + (uint64_t)k.key * 104729);
		for (int n = 1; n <= P; n++) {
			const int b = (n - 1) / 4, e = (n - 1) % 4;
			double fn = k.partialHz(n);
			double w = 2 * M_PI * fn;
			double sig = (k.b1 + k.b3 * w * w) * (n == 1 ? k.f1Loss : 1.0);
			double proj = std::sin(n * M_PI * k.beta);
			// modal mass rho L / 2; displacement = Im(z) / (m w)
			double m = 0.5 * rho * k.L;
			std::vector<double> stray(S);
			for (int s = 0; s < S; s++) stray[s] = S > 1 ? k.detuneHz * rng.sym() : 0.0;
			for (int q = 0; q < Q; q++)
				for (int s = 0; s < S; s++) {
					double cents = det[s] + (q ? k.hCents : 0);
					double ws = (w + 2 * M_PI * stray[s]) * std::pow(2.0, cents / 1200.0);
					std::complex<double> p = std::exp(std::complex<double>(-sig * dt, ws * dt));
					Lane& l = lanes[q * S + s];
					l.pr[b][e] = (float)p.real(); l.pi[b][e] = (float)p.imag();
					l.gin[b][e] = (float)(proj * (q ? hgain[s] : gain[s]) * dt);
				}
			// The bridge as a 2 x 2 admittance: the vertical one (loss and
			// shift), the horizontal a fraction hLoss of it, and the oblique
			// term vhCouple that lets each polarization drive the other.
			std::complex<double> p0 = std::exp(std::complex<double>(-sig * dt, w * dt));
			std::complex<double> yv(k.bridgeLoss(fn) * dt, -k.bridgeShift * dt);
			std::complex<double> cv = p0 * yv, cx = p0 * yv * k.vhCouple, ch = p0 * yv * k.hLoss;
			cvr[b][e] = (float)cv.real(); cvi[b][e] = (float)cv.imag();
			cxr[b][e] = (float)cx.real(); cxi[b][e] = (float)cx.imag();
			chr[b][e] = (float)ch.real(); chi[b][e] = (float)ch.imag();
			// The bridge is the far end from the hammer, so the slope there
			// carries cos(n pi): without it the modes sum to the force at the
			// hammer's end, and the push of the hammer reaches the board whole.
			double sign = (n & 1) ? -1.0 : 1.0;
			gout[b][e] = (float)(trim * sign * T * n * M_PI / k.L / (m * w));
			gout[b][e] *= (float)std::pow(10.0, k.eqDb(n) / 20);
			// Where a partial sits between the two microphones is its own
			// affair (the board's modes and the room's at that frequency):
			// a level difference drawn per partial, about gaussian.
			double pan = k.panDb * (prng.sym() + prng.sym() + prng.sym());
			// (the two channels' power together stays what it was)
			goutL[b][e] = gout[b][e] * (float)std::sqrt(2 / (1 + std::pow(10.0, -pan / 10)));
			goutR[b][e] = gout[b][e] * (float)std::sqrt(2 / (1 + std::pow(10.0, pan / 10)));
		}
		active = B;
		peak = 0; tick = 0; struck = false;
		hpA = k.thumpHz > 0 ? (float)std::exp(-2 * M_PI * k.thumpHz / fs) : 0.f;
		hpXL = hpYL = hpXR = hpYR = 0;
		buildLong(k, trim);
		keepOpen();
	}

	// Longitudinal mode j (wavenumber j pi / L) is forced by the products of
	// transverse modes whose wavenumbers sum or differ to j:
	//   F_j = -(EA j pi^3 / 8 L^2) [sum_{m+n=j} s_m s_n + 2 sum_m s_m s_{m+j}],
	// s_n = n q_n; its bridge force is EA (j pi / L) cos(j pi) xi_j. One way:
	// what the longitudinal motion does back to the transverse is left out.
	void buildLong(const KeyParams& k, double trim) {
		longs.clear();
		qw.assign(B, v4set(0));
		PL = 0;
		if (k.longGain <= 0) return;
		const double fL = k.longHz(), EA = k.EA(), L = k.L;
		const double rho = k.Ms / L, m = 0.5 * rho * L, dt = 1 / fs;
		for (int n = 1; n <= P; n++) {
			if (k.partialHz(n) > k.longMaxHz) break;
			// q_n is the unison's mean: Im(sum z) / (S m w)
			qw[(n - 1) / 4][(n - 1) % 4] = (float)(n / (S * m * 2 * M_PI * k.partialHz(n)));
			PL++;
		}
		for (int j = 1; j * fL < k.longMaxHz && j * fL < 0.45 * fs; j++) {
			double w = 2 * M_PI * j * fL;
			std::complex<double> p = std::exp(std::complex<double>(-w / (2 * k.longQ) * dt, w * dt));
			Long l;
			l.pr = (float)p.real(); l.pi = (float)p.imag();
			l.zr = l.zi = 0;
			l.gin = (float)(-EA * j * M_PI * M_PI * M_PI / (8 * L * L) * dt);
			// each of the S strings has its own; displacement Im(z) / (m w)
			double sign = (j & 1) ? -1.0 : 1.0;
			l.gout = (float)(trim * k.longGain * S * sign * EA * j * M_PI / L / (m * w));
			longs.push_back(l);
		}
	}

	// The longitudinal modes over n samples, from the N partials awake whose
	// n q_n the transverse loop has left in q; added to l and r. Four samples
	// go in one vector. The products with m + n = j come in equal pairs, so
	// half of them are taken, twice.
	void processLong(const float* q, int N, int n, float* l, float* r) {
		const int J = (int)longs.size(), V = (n + 3) / 4;
		for (int j = 1; j <= J; j++) {
			v4 f[kBlock / 4];
			int v = 0;
			for (; v + 4 <= V; v += 4) products<4>(q + 4 * v, j, N, f + v);
			for (; v < V; v++) products<1>(q + 4 * v, j, N, f + v);
			float force[kBlock];
			std::memcpy(force, f, V * sizeof(v4));
			Long& m = longs[j - 1];
			float zr = m.zr, zi = m.zi;
			for (int i = 0; i < n; i++) {
				const float o = m.gout * zi;
				l[i] += o; r[i] += o;
				const float t = m.pr * zr - m.pi * zi + m.gin * force[i];
				zi = m.pr * zi + m.pi * zr;
				zr = t;
			}
			m.zr = zr; m.zi = zi;
		}
	}

	// sum_{a+b=j} s_a s_b + 2 sum_a s_a s_{a+j} over N partials, for 4 K samples
	template <int K> static void products(const float* q, int j, int N, v4* f) {
		v4 acc[K];
		for (int k = 0; k < K; k++) acc[k] = v4set(0);
		auto add = [&](int a, int b) {   // partials counted from 1
			const v4m* x = (const v4m*)(q + (a - 1) * kBlock);
			const v4m* y = (const v4m*)(q + (b - 1) * kBlock);
			for (int k = 0; k < K; k++) acc[k] += x[k] * y[k];
		};
		for (int a = 1; a + j <= N; a++) add(a, a + j);
		for (int a = std::max(1, j - N); 2 * a < j; a++) add(a, j - a);
		for (int k = 0; k < K; k++) acc[k] += acc[k];
		if (j % 2 == 0 && j / 2 <= N) add(j / 2, j / 2);
		for (int k = 0; k < K; k++) f[k] = acc[k];
	}

	bool asleep() const { return active == 0; }

	// n samples (at most kBlock): the hammer's force in, or null for strings
	// left to ring; the bridge force out, per channel.
	void process(const float* force, int n, float* outL, float* outR, Scratch& scratch) {
		if (force) {
			if (!struck) peak = 0;  // a new strike sets the level sleep is judged against
			struck = true;
			active = B;
		} else
			struck = false;
		if (active == 0) {
			std::fill(outL, outL + n, 0.f); std::fill(outR, outR + n, 0.f);
			return;
		}
		v4 accL[kBlock], accR[kBlock];
		for (int i = 0; i < n; i++) accL[i] = accR[i] = v4set(0);
		// the partials that force the longitudinal modes come first
		const int nl = longs.empty() ? 0 : std::min(active, (PL + 3) / 4);
		if (nl) scratch.reserve(nl);
		float* q = scratch.q.data();
		if (force) strings<true>(force, n, nl, q, accL, accR);
		else strings<false>(nullptr, n, nl, q, accL, accR);
		for (int i = 0; i < n; i++) {
			outL[i] = accL[i][0] + accL[i][1] + accL[i][2] + accL[i][3];
			outR[i] = accR[i][0] + accR[i][1] + accR[i][2] + accR[i][3];
		}
		if (nl) processLong(q, std::min(PL, 4 * nl), n, outL, outR);
		for (int i = 0; i < n; i++) peak = std::max(peak, std::max(std::fabs(outL[i]), std::fabs(outR[i])));
		if (hpA > 0)
			for (int i = 0; i < n; i++) {
				const float l = outL[i], r = outR[i];
				hpYL = hpA * (hpYL + l - hpXL); hpXL = l; outL[i] = hpYL;
				hpYR = hpA * (hpYR + r - hpXR); hpXR = r; outR[i] = hpYR;
			}
		if (sleepRel > 0 && !struck && (tick += n) >= 64) { tick = 0; trySleep(); }
	}

	template <bool F> void strings(const float* force, int n, int nl, float* q, v4* accL, v4* accR) {
		for (int b = 0; b < active; b++) {
			v4 v[kBlock], h[kBlock];   // vertical, horizontal
			if (Q == 2) partials2<F>(b, force, n, v, h);
			else if (S == 1) partials<1, F>(b, force, n, v);
			else if (S == 2) partials<2, F>(b, force, n, v);
			else partials<3, F>(b, force, n, v);
			const v4 gl = goutL[b], gr = goutR[b];
			for (int i = 0; i < n; i++) { accL[i] += gl * v[i]; accR[i] += gr * v[i]; }
			if (Q == 2)
				for (int i = 0; i < n; i++) { const v4 t = v4set(hOut) * h[i]; accL[i] += gl * t; accR[i] += gr * t; }
			if (b < nl) {
				// n q_n, one partial after another
				float* d = q + 4 * b * kBlock;
				const v4 w = qw[b];
				for (int i = 0; i < n; i++) {
					const v4 t = w * v[i];
					for (int e = 0; e < 4; e++) d[e * kBlock + i] = t[e];
				}
			}
		}
	}

	// Four partials of a unison of N strings over n samples; v gets the sum
	// of the strings' states that drives the bridge.
	template <int N, bool F> void partials(int b, const float* force, int n, v4* v) {
		v4 pr[N], pi[N], zr[N], zi[N], gin[N];
		for (int w = 0; w < N; w++) {
			const Lane& l = lanes[w];
			pr[w] = l.pr[b]; pi[w] = l.pi[b]; zr[w] = l.zr[b]; zi[w] = l.zi[b]; gin[w] = l.gin[b];
		}
		const v4 cr = cvr[b], ci = cvi[b];
		for (int i = 0; i < n; i++) {
			v4 vr = zr[0], vi = zi[0];
			for (int w = 1; w < N; w++) { vr += zr[w]; vi += zi[w]; }
			const v4 kr = cr * vr - ci * vi;
			const v4 ki = cr * vi + ci * vr;
			for (int w = 0; w < N; w++) {
				v4 t = pr[w] * zr[w] - pi[w] * zi[w] - kr;
				if (F) t += gin[w] * v4set(force[i]);
				zi[w] = pr[w] * zi[w] + pi[w] * zr[w] - ki;
				zr[w] = t;
			}
			v[i] = vi;
		}
		for (int w = 0; w < N; w++) { lanes[w].zr[b] = zr[w]; lanes[w].zi[b] = zi[w]; }
	}

	// The same with the two polarizations: the pull on each is
	// c_vv V + c_vh H, and c_vh V + c_hh H.
	template <bool F> void partials2(int b, const float* force, int n, v4* v, v4* h) {
		for (int i = 0; i < n; i++) {
			v4 vr = v4set(0), vi = vr, hr = vr, hi = vr;
			for (int w = 0; w < S; w++) { vr += lanes[w].zr[b]; vi += lanes[w].zi[b]; }
			for (int w = S; w < W; w++) { hr += lanes[w].zr[b]; hi += lanes[w].zi[b]; }
			const v4 kvr = cvr[b] * vr - cvi[b] * vi + cxr[b] * hr - cxi[b] * hi;
			const v4 kvi = cvr[b] * vi + cvi[b] * vr + cxr[b] * hi + cxi[b] * hr;
			const v4 khr = cxr[b] * vr - cxi[b] * vi + chr[b] * hr - chi[b] * hi;
			const v4 khi = cxr[b] * vi + cxi[b] * vr + chr[b] * hi + chi[b] * hr;
			for (int w = 0; w < W; w++) {
				Lane& l = lanes[w];
				v4 zr = l.pr[b] * l.zr[b] - l.pi[b] * l.zi[b] - (w < S ? kvr : khr);
				if (F) zr += l.gin[b] * v4set(force[i]);
				l.zi[b] = l.pr[b] * l.zi[b] + l.pi[b] * l.zr[b] - (w < S ? kvi : khi);
				l.zr[b] = zr;
			}
			v[i] = vi; h[i] = hi;
		}
	}

	// Put the top block to sleep when all it holds is below the threshold.
	void trySleep() {
		// under the key's own peak by sleepRel, or under what the whole
		// instrument is sounding now by what floorAbs says: either is unheard
		const float thr = std::max(sleepRel * peak, floorAbs);
		while (active > 0) {
			const int b = active - 1;
			float top = 0;
			for (int w = 0; w < W; w++) {
				const v4 e = (lanes[w].zr[b] * lanes[w].zr[b] + lanes[w].zi[b] * lanes[w].zi[b])
				             * gout[b] * gout[b];
				for (int i = 0; i < 4; i++) top = std::max(top, e[i]);
			}
			if (top > thr * thr) break;
			for (int w = 0; w < W; w++) lanes[w].zr[b] = lanes[w].zi[b] = v4set(0);
			active--;
		}
		if (active == 0) {
			for (Long& l : longs) l.zr = l.zi = 0;
			hpXL = hpYL = hpXR = hpYR = 0;
		}
	}

	// The key's damper, down or up. The felt presses on the strings of a
	// unison together, so what it stops best is what they do in step: an
	// extra loss on their sum (kDamperCommon times extraSigma for each string
	// of it), the same way the bridge takes from the sum. What the strings do
	// against each other, the unison's after-sound, it holds less well: every
	// string gets extraSigma (1/s) alone. So a released note falls fast and
	// leaves a thin residue of its own colour that takes a second to go, and
	// a single string, which has no after-sound, just stops. Higher partials
	// go faster. The open poles and coupling are kept aside to come back to.
	//
	// (A first model damped each partial by how much it moves under a felt a
	// fifth of the way along: the residue was then the fifth partial alone, a
	// whistle two octaves and a third over every released note.)
	std::vector<Lane> open;
	std::vector<v4> cvr0, cvi0;
	double damperSigma = 0;   // 0 = the damper is up; less than its full loss = part way (half pedal)
	static constexpr double kDamperCommon = 2.0;
	static double damperRise(int n) { return 1 + (n - 1) * 0.25; }
	void setDamper(double extraSigma) {
		if (extraSigma == damperSigma) return;
		damperSigma = extraSigma;
		apply();
	}

	// The key's tuning against its own pitch, in cents: every partial turns
	// a little faster or slower, stretch and all. For pitches between the
	// keys and for bends; the strings' other numbers stay the key's.
	double tuneCents = 0;
	std::vector<v4> rotR, rotI;
	void setTune(double cents) {
		if (cents == tuneCents) return;
		tuneCents = cents;
		const double r = std::pow(2.0, cents / 1200.0) - 1;
		for (int b = 0; b < B; b++)
			for (int e = 0; e < 4; e++) {
				const double d = angle[b][e] * r;
				rotR[b][e] = (float)std::cos(d); rotI[b][e] = (float)std::sin(d);
			}
		apply();
	}

	// The poles and the coupling as they stand: the open ones, turned by the
	// tuning, shrunk by the damper.
	std::vector<v4> angle;   // each partial's turn per sample when open
	void keepOpen() {
		open.resize(lanes.size());
		for (size_t w = 0; w < lanes.size(); w++) { open[w].pr = lanes[w].pr; open[w].pi = lanes[w].pi; }
		cvr0 = cvr; cvi0 = cvi;
		angle.assign(B, v4set(0));
		rotR.assign(B, v4set(1)); rotI.assign(B, v4set(0));
		for (int b = 0; b < B; b++)
			for (int e = 0; e < 4; e++) angle[b][e] = std::atan2(open[0].pi[b][e], open[0].pr[b][e]);
		damperSigma = 0; tuneCents = 0;
	}
	void apply() {
		const bool down = damperSigma > 0;
		for (int b = 0; b < B; b++) {
			v4 r = v4set(1), c = v4set(0);
			if (down)
				for (int e = 0; e < 4; e++) {
					const double x = damperSigma * damperRise(4 * b + e + 1) / fs;
					r[e] = (float)std::exp(-x);
					c[e] = (float)(kDamperCommon * x);
				}
			const v4 tr = rotR[b] * r, ti = rotI[b] * r;
			for (size_t w = 0; w < lanes.size(); w++) {
				lanes[w].pr[b] = open[w].pr[b] * tr - open[w].pi[b] * ti;
				lanes[w].pi[b] = open[w].pr[b] * ti + open[w].pi[b] * tr;
			}
			// the bridge's pull and the damper's common loss turn with the mode
			const v4 kr = cvr0[b] + open[0].pr[b] * c, ki = cvi0[b] + open[0].pi[b] * c;
			cvr[b] = kr * rotR[b] - ki * rotI[b];
			cvi[b] = kr * rotI[b] + ki * rotR[b];
		}
	}

	// A damper: multiply every pole's radius, rising loss with frequency.
	void damp(double extraSigma0, double extraPerHz) {
		for (Lane& l : lanes)
			for (int b = 0; b < B; b++)
				for (int e = 0; e < 4; e++) {
					double f = std::atan2(l.pi[b][e], l.pr[b][e]) * fs / (2 * M_PI);
					double r = std::exp(-(extraSigma0 + extraPerHz * f) / fs);
					l.pr[b][e] *= (float)r; l.pi[b][e] *= (float)r;
				}
	}
};

} // namespace fides
