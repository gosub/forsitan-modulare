// fides - the instrument: 88 keys, their dampers and the pedal, the knock and
// the hiss of each strike, and the soundboard as a real-time convolution.
//
// Keys are states, not voices: each has its strings (ModalKey), asleep until
// struck and again once it has died away, so the cost follows what sounds.
// The hammer's force pulse is simulated when the instrument is built, for a
// few velocities per key, and a strike plays the two nearest, mixed.
#pragma once
#include <algorithm>
#include <cmath>
#include <complex>
#include <cstring>
#include <string>
#include <vector>

#include "board.hpp"
#include "hammer.hpp"
#include "knock.hpp"
#include "modal.hpp"
#include "params.hpp"

namespace fides {

// Convolution with a long response and no added delay, in three parts: the
// first 128 taps directly; taps 128 to 2048 in blocks of 128 through the FFT
// (uniform partitions, overlap-save), each block's result due exactly one
// block later since its part of the response starts at tap 128; the rest in
// blocks of 1024, whose part starts two blocks in, which leaves a whole
// block of time to do the work in: it is spread over those 1024 samples
// instead of falling on one.
//
// Left and right go together, each with a response of its own: they are the
// real and the imaginary part of one FFT, which costs what a single channel
// would. Their spectra are told apart after it (a real signal's is
// symmetrical), so half the bins are enough to multiply.
struct ConvStage {
	int B = 0, N = 0, K = 0;
	int M = 0;                          // bins kept, 0 to B
	bool spread = false;
	struct Spectra { std::vector<float> lr, li, rr, ri; };   // left and right, real and imaginary
	Spectra h, x;                       // the responses' partitions, and a ring of the input's: K x M
	Spectra acc;
	std::vector<float> inL, inR, outL, outR, nextL, nextR, wr, wi;
	std::vector<float> cs, sn;
	int pos = 0, ring = 0, done = 0, cur = 0;

	void fft(float* re, float* im, bool inverse) const {
		const int n = N;
		for (int i = 1, j = 0; i < n; i++) {
			int bit = n >> 1;
			for (; j & bit; bit >>= 1) j ^= bit;
			j ^= bit;
			if (i < j) { std::swap(re[i], re[j]); std::swap(im[i], im[j]); }
		}
		for (int len = 2; len <= n; len <<= 1) {
			const int step = n / len;
			for (int i = 0; i < n; i += len)
				for (int j = 0; j < len / 2; j++) {
					const float c = cs[j * step], s = inverse ? sn[j * step] : -sn[j * step];
					const int a = i + j, b = a + len / 2;
					const float vr = re[b] * c - im[b] * s, vi = re[b] * s + im[b] * c;
					re[b] = re[a] - vr; im[b] = im[a] - vi;
					re[a] += vr; im[a] += vi;
				}
		}
	}

	// The spectra of two real signals of N samples, one in wr and one in wi.
	void split(float* lr, float* li, float* rr, float* ri) {
		fft(wr.data(), wi.data(), false);
		for (int k = 0; k < M; k++) {
			const int j = (N - k) & (N - 1);
			lr[k] = 0.5f * (wr[k] + wr[j]); li[k] = 0.5f * (wi[k] - wi[j]);
			rr[k] = 0.5f * (wi[k] + wi[j]); ri[k] = 0.5f * (wr[j] - wr[k]);
		}
	}

	// Taps [from, to) of the two responses; block size b; spread = the part starts 2 b in
	// (from == 2 b), else one block in (from == b). phase staggers two
	// stages' heavy samples.
	void init(const std::vector<float>& hl, const std::vector<float>& hr, int from, int to, int b, bool spread_, int phase = 0) {
		B = b; N = 2 * b; M = B + 1; spread = spread_;
		to = std::min(to, (int)std::max(hl.size(), hr.size()));
		K = to > from ? (to - from + B - 1) / B : 0;
		cs.resize(N / 2); sn.resize(N / 2);
		for (int i = 0; i < N / 2; i++) { cs[i] = (float)std::cos(2 * M_PI * i / N); sn[i] = (float)std::sin(2 * M_PI * i / N); }
		for (Spectra* p : {&h, &x})
			for (std::vector<float>* v : {&p->lr, &p->li, &p->rr, &p->ri}) v->assign((size_t)K * M, 0.f);
		for (std::vector<float>* v : {&acc.lr, &acc.li, &acc.rr, &acc.ri}) v->assign(M, 0.f);
		for (std::vector<float>* v : {&inL, &inR, &wr, &wi}) v->assign(N, 0.f);
		for (std::vector<float>* v : {&outL, &outR, &nextL, &nextR}) v->assign(B, 0.f);
		for (int k = 0; k < K; k++) {
			for (int i = 0; i < N; i++) {
				const int t = from + k * B + i;
				wr[i] = i < B && t < to && t < (int)hl.size() ? hl[t] : 0.f;
				wi[i] = i < B && t < to && t < (int)hr.size() ? hr[t] : 0.f;
			}
			const size_t o = (size_t)k * M;
			split(&h.lr[o], &h.li[o], &h.rr[o], &h.ri[o]);
		}
		pos = phase % B; ring = 0; done = K; cur = 0;
	}

	static void multiply(const float* ur, const float* ui, const float* vr, const float* vi, float* ar, float* ai, int n) {
		for (int i = 0; i < n; i++) {
			ar[i] += ur[i] * vr[i] - ui[i] * vi[i];
			ai[i] += ur[i] * vi[i] + ui[i] * vr[i];
		}
	}

	// partitions [done, upTo) of the block whose spectrum is at ring slot cur
	void accumulate(int upTo) {
		for (; done < upTo; done++) {
			int j = cur - done;
			if (j < 0) j += K;
			const size_t u = (size_t)j * M, v = (size_t)done * M;
			multiply(&x.lr[u], &x.li[u], &h.lr[v], &h.li[v], acc.lr.data(), acc.li.data(), M);
			multiply(&x.rr[u], &x.ri[u], &h.rr[v], &h.ri[v], acc.rr.data(), acc.ri.data(), M);
		}
	}

	void finish(std::vector<float>& l, std::vector<float>& r) {
		accumulate(K);
		// left + i right, over all the bins
		for (int k = 0; k < M; k++) {
			wr[k] = acc.lr[k] - acc.ri[k]; wi[k] = acc.li[k] + acc.rr[k];
			if (k > 0 && k < B) { wr[N - k] = acc.lr[k] + acc.ri[k]; wi[N - k] = acc.rr[k] - acc.li[k]; }
		}
		fft(wr.data(), wi.data(), true);
		for (int i = 0; i < B; i++) { l[i] = wr[B + i] * (1.f / N); r[i] = wi[B + i] * (1.f / N); }
	}

	// n samples of the two channels, added to yl and yr
	void process(const float* xl, const float* xr, int n, float* yl, float* yr) {
		if (K == 0) return;
		while (n > 0) {
			const int m = std::min(n, B - pos);
			for (int i = 0; i < m; i++) {
				yl[i] += outL[pos + i]; yr[i] += outR[pos + i];
				inL[B + pos + i] = xl[i]; inR[B + pos + i] = xr[i];
			}
			pos += m;
			// a share of the pending block's partitions, the inverse FFT at the end
			if (spread && pos < B) accumulate((int)((long)K * pos / B));
			if (pos == B) turn();
			xl += m; xr += m; yl += m; yr += m; n -= m;
		}
	}

	// The end of a block: the spectrum of the last two.
	void turn() {
		pos = 0;
		if (spread) {
			finish(nextL, nextR);
			outL.swap(nextL); outR.swap(nextR);
		}
		cur = ring;
		std::memcpy(wr.data(), inL.data(), N * sizeof(float));
		std::memcpy(wi.data(), inR.data(), N * sizeof(float));
		const size_t o = (size_t)ring * M;
		split(&x.lr[o], &x.li[o], &x.rr[o], &x.ri[o]);
		std::memcpy(inL.data(), &inL[B], B * sizeof(float));
		std::memcpy(inR.data(), &inR[B], B * sizeof(float));
		for (std::vector<float>* v : {&acc.lr, &acc.li, &acc.rr, &acc.ri}) std::fill(v->begin(), v->end(), 0.f);
		done = 0;
		if (!spread) finish(outL, outR);
		if (++ring == K) ring = 0;
	}
};

struct Convolver {
	static const int kB = 128, kBig = 1024;
	std::vector<float> headL, headR;    // first kB taps, reversed
	std::vector<float> histL, histR;    // last kB inputs, twice over
	ConvStage mid, tail;
	int pos = 0;
	// Once the input has been zero for longer than the response, and the
	// blocks on their way with it, all that is held here is zero: nothing is
	// computed until something comes in.
	int quiet = 0, rest = 0;            // samples of zeros so far, and how many are enough
	bool resting() const { return quiet >= rest; }

	void init(const std::vector<float>& l, const std::vector<float>& r) {
		headL.assign(kB, 0.f); headR.assign(kB, 0.f);
		for (int i = 0; i < kB && i < (int)l.size(); i++) headL[kB - 1 - i] = l[i];
		for (int i = 0; i < kB && i < (int)r.size(); i++) headR[kB - 1 - i] = r[i];
		histL.assign(2 * kB, 0.f); histR.assign(2 * kB, 0.f);
		mid.init(l, r, kB, 2 * kBig, kB, false);
		// (half a block of the other stage apart, so their heavy samples never meet)
		tail.init(l, r, 2 * kBig, (int)std::max(l.size(), r.size()), kBig, true, kB / 2);
		pos = 0;
		quiet = 0; rest = (int)std::max(l.size(), r.size()) + 4 * kBig;
	}

	void process(const float* xl, const float* xr, int n, float* yl, float* yr) {
		bool any = false;
		for (int i = 0; i < n; i++) any |= xl[i] != 0 || xr[i] != 0;
		if (any) quiet = 0;
		else if (resting()) {
			std::fill(yl, yl + n, 0.f); std::fill(yr, yr + n, 0.f);
			return;
		} else
			quiet += n;
		for (int i = 0; i < n; i++) {
			histL[pos] = histL[pos + kB] = xl[i];
			histR[pos] = histR[pos + kB] = xr[i];
			const float* wl = &histL[pos + 1];
			const float* wr = &histR[pos + 1];
			float l = 0, r = 0;
			for (int t = 0; t < kB; t++) { l += wl[t] * headL[t]; r += wr[t] * headR[t]; }
			yl[i] = l; yr[i] = r;
			if (++pos == kB) pos = 0;
		}
		mid.process(xl, xr, n, yl, yr);
		tail.process(xl, xr, n, yl, yr);
	}
};

// Sympathetic resonance: strings that are free to move (damper up) are
// driven through the bridge by the ones that sound. It is the same coupling
// that ties the strings of one unison together (the bridge loss of
// params.hpp), taken across keys: a mode of a free key gets
//   2 sb dt / g  times the bridge force,
// g being what one unit of that mode puts on the bridge, and gives back S
// strings' worth of force, in step, decaying at the unison's in-phase rate.
// Free keys answer where a partial of theirs meets one that sounds, within
// a fraction of a Hz: the octave, the twelfth, the keys an octave below.
//
// Every free key has this stand-in, struck or not: a key that sounds answers
// the others as well, so its stand-in is driven by all the bridge force but
// its own strings'. (Muting the stand-in of a sounding key, as was done
// first, made its answer switch on the moment the key fell asleep.)
//
// One way only: what the stand-ins give is not fed back to the strings or to
// each other. Each is a few partials of one string's worth, so the whole
// keyboard with the pedal down costs about what one bass note does.
struct Sympathy {
	static const int kPartials = 12;   // of each free key: the bank is 87 keys wide with the pedal down
	static constexpr double kMaxCoupling = 0.5;   // 1/s
	struct Key {
		std::vector<v4> pr, pi, pr0, pi0, zr, zi, cin, gout;
		int nb = 0;
		bool open = false, live = false;
		const float* own = nullptr;   // what the key's own strings put on the bridge this run (null = asleep)
	};
	std::vector<Key> keys;
	double strength = 1;
	float peakIn = 0, winMax = 0;
	int tick = 0;
	bool idle = true;

	void init(const std::vector<KeyParams>& kp, const std::vector<ModalKey>& mk, double fs, double strength_) {
		strength = strength_;
		keys.assign(kp.size(), Key());
		const double dt = 1 / fs;
		for (size_t i = 0; i < kp.size(); i++) {
			const KeyParams& k = kp[i];
			Key& q = keys[i];
			int P = 0;
			for (int n = 1; n <= kPartials && n <= mk[i].P && k.partialHz(n) < 0.45 * fs; n++) P = n;
			q.nb = (P + 3) / 4;
			const v4 zero = v4set(0);
			for (std::vector<v4>* v : {&q.pr, &q.pi, &q.pr0, &q.pi0, &q.zr, &q.zi, &q.cin, &q.gout}) v->assign(q.nb, zero);
			for (int n = 1; n <= P; n++) {
				const int b = (n - 1) / 4, e = (n - 1) % 4;
				const double fn = k.partialHz(n), w = 2 * M_PI * fn;
				const double sb = k.bridgeLoss(fn);
				const double sig = (k.b1 + k.b3 * w * w) * (n == 1 ? k.f1Loss : 1.0) + k.strings * sb;
				const std::complex<double> p = std::exp(std::complex<double>(-sig * dt, w * dt));
				q.pr0[b][e] = (float)p.real(); q.pi0[b][e] = (float)p.imag();
				const double g = mk[i].gout[b][e];
				if (g != 0) {
					// The treble's fitted bridge loss (up to 20/s) stands for more
					// than the bridge: taken whole as coupling it made the top
					// strings, which have no dampers, sing at their own pitch
					// after every strike. The coupling is held to kMaxCoupling.
					q.cin[b][e] = (float)(strength * 2 * std::min(sb, kMaxCoupling) * dt / g);
					q.gout[b][e] = (float)(k.strings * g);
				}
			}
			q.pr = q.pr0; q.pi = q.pi0;
		}
	}

	// Out of idle: every free key is live again (idle had dropped them all).
	void wake() {
		if (!idle) return;
		idle = false;
		for (Key& q : keys) q.live = q.open;
	}

	// A key's damper: down, its modes die at the damper's rate and take no drive.
	void setOpen(int i, bool open, double damperSigma, double fs) {
		Key& q = keys[i];
		if (q.open == open) return;
		q.open = open;
		for (int b = 0; b < q.nb; b++) {
			v4 r = v4set(1);
			if (!open)
				for (int e = 0; e < 4; e++) r[e] = (float)std::exp(-damperSigma * 7 * ModalKey::damperRise(4 * b + e + 1) / fs);
			q.pr[b] = q.pr0[b] * r; q.pi[b] = q.pi0[b] * r;
		}
		if (open) { q.live = true; wake(); }
	}

	// n samples (at most kBlock): the sounding strings' bridge force in, the
	// free strings' out.
	void process(const float* x, int n, float* y) {
		std::fill(y, y + n, 0.f);
		float ax = 0;
		for (int i = 0; i < n; i++) ax = std::max(ax, std::fabs(x[i]));
		peakIn = std::max(peakIn, ax);
		if (idle) {
			if (ax <= 1e-5f * peakIn) return;
			wake();
		}
		v4 acc[kBlock];
		for (int i = 0; i < n; i++) acc[i] = v4set(0);
		static const float none[kBlock] = {};
		for (Key& q : keys) {
			if (!q.live) continue;
			// A key that sounds answers the others too: it is driven by all
			// the bridge force but its own (that part its strings already
			// hold, and fed back here it would ring at their own pitch).
			float d[kBlock];
			const float* drive = q.open ? x : none;
			if (q.open && q.own) {
				for (int i = 0; i < n; i++) d[i] = x[i] - q.own[i];
				drive = d;
			}
			if (q.nb == 3) ring<3>(q, drive, n, acc);
			else if (q.nb == 2) ring<2>(q, drive, n, acc);
			else if (q.nb == 1) ring<1>(q, drive, n, acc);
		}
		float ay = 0;
		for (int i = 0; i < n; i++) {
			y[i] = acc[i][0] + acc[i][1] + acc[i][2] + acc[i][3];
			ay = std::max(ay, std::fabs(y[i]));
		}
		winMax = std::max(winMax, std::max(ax, ay));
		if ((tick += n) >= 1024) {
			tick = 0;
			// everything quiet for a window: stop; damped keys that have died: drop
			if (winMax <= 1e-5f * peakIn) {
				idle = true;
				for (Key& q : keys) {
					q.live = false;
					for (int b = 0; b < q.nb; b++) q.zr[b] = q.zi[b] = v4set(0);
				}
				peakIn *= 0.5f;
			} else
				for (Key& q : keys)
					if (q.live && !q.open) {
						float e = 0;
						for (int b = 0; b < q.nb; b++) {
							const v4 t = (q.zr[b] * q.zr[b] + q.zi[b] * q.zi[b]) * q.gout[b] * q.gout[b];
							for (int j = 0; j < 4; j++) e = std::max(e, t[j]);
						}
						if (e <= 1e-10f * peakIn * peakIn) {
							q.live = false;
							for (int b = 0; b < q.nb; b++) q.zr[b] = q.zi[b] = v4set(0);
						}
					}
			winMax = 0;
		}
	}

	// One key's N blocks of partials, side by side so that none waits for another.
	template <int N> static void ring(Key& q, const float* drive, int n, v4* acc) {
		v4 pr[N], pi[N], zr[N], zi[N], cin[N], g[N];
		for (int b = 0; b < N; b++) { pr[b] = q.pr[b]; pi[b] = q.pi[b]; zr[b] = q.zr[b]; zi[b] = q.zi[b]; cin[b] = q.cin[b]; g[b] = q.gout[b]; }
		for (int i = 0; i < n; i++) {
			const v4 d = v4set(drive[i]);
			v4 a = acc[i];
			for (int b = 0; b < N; b++) {
				const v4 r = pr[b] * zr[b] - pi[b] * zi[b] + cin[b] * d;
				zi[b] = pr[b] * zi[b] + pi[b] * zr[b];
				zr[b] = r;
				a += g[b] * zi[b];
			}
			acc[i] = a;
		}
		for (int b = 0; b < N; b++) { q.zr[b] = zr[b]; q.zi[b] = zi[b]; }
	}

	int live() const { int n = 0; for (const Key& q : keys) n += q.live; return n; }
};

// process() gives one sample at a time, kBlock samples late: the work is
// done a block at a time, when the block has been asked for. A strike, a
// damper or a retuning first renders what was asked for before it, so each
// falls on its own sample.
struct Piano {
	static const int kLow = 21, kKeys = 88;
	static const int kLayers = 24;      // hammer velocities simulated per key
	static const int kShots = 32;       // knocks and hisses sounding at once
	static const int kLastDamper = 88;  // keys above have none
	// A partial sleeps 80 dB under its key's last peak (the single-note probe
	// keeps the strings' own 100).
	static constexpr float kSleepRel = 1e-4f;
	static constexpr double kGain = 0.02;

	double fs = 48000;
	std::vector<KeyParams> kp;
	std::vector<ModalKey> keys;
	// Hammer pulses, [hardness][key * kLayers + layer]. The felt of the
	// profile is hardness kHardMid; the others are it made softer or harder
	// (its stiffness times 10^(step / 2): a tenth to ten times, which moves
	// the partials from about the eighth up by 10 dB and more and leaves the
	// low ones alone), built after the instrument is
	// already playable (buildHardness, not on the audio thread). A strike
	// mixes the two hardnesses nearest `brightness` among those built.
	static const int kHard = 5, kHardMid = 2;
	std::vector<std::vector<std::vector<float>>> pulse;
	double brightness = kHardMid;      // 0 .. kHard - 1
	int hardLo = kHardMid, hardHi = kHardMid;   // the range built so far (set by whoever knows)
	double layerV[kLayers];
	BoardIR board, knock, hiss;
	bool hasKnock = false, hasHiss = false;
	Convolver conv;
	double vRef = 1;

	struct Strike { const std::vector<float>* p[4] = {nullptr, nullptr, nullptr, nullptr}; float w[4] = {0, 0, 0, 0}; int pos = -1, len = 0; };
	std::vector<Strike> strikes;
	std::vector<char> down;
	std::vector<float> damper;   // each key's damper: 1 down, 0 up, between with the pedal part way
	float pedal = 0;             // 0 up .. 1 down
	Sympathy symp;
	double sympathy = 1;   // strength of the sympathetic resonance (1 = the bridge's own coupling, 0 = off)
	// A partial this far under what the whole instrument puts on the bridge
	// right now is not heard under it and may sleep (0 = only each key's own
	// threshold counts). The level is a peak that falls back in a third of a
	// second, so a tail is not put to sleep by one loud strike's instant.
	float maskRel = 3e-4f;   // -70 dB
	float level = 0;
	int maskTick = 0;
	Scratch scratch;
	float ownBuf[kKeys][kBlock];
	float outL[2][kBlock] = {}, outR[2][kBlock] = {};   // being played, being rendered
	int playing = 0, asked = 0, rendered = 0;           // which is which; samples of the block
	float levelDecay = 1;
	float noiseGain = 1;   // on the knock and the hiss of the strikes to come

	// A one-shot player: the knock (through its low-pass, with its rise) or the hiss.
	struct Shot {
		const float* l = nullptr; const float* r = nullptr;
		int len = 0, pos = 0, rise = 0;
		float g = 0, a = 1, l1 = 0, l2 = 0, r1 = 0, r2 = 0;
		bool lp = false;
	};
	Shot shots[kShots];
	int nextShot = 0;

	// Build from a loaded profile and the three responses (knock and hiss may be empty).
	void init(const Profile& prof, const BoardIR& boardIr, const BoardIR* knockIr, const BoardIR* hissIr, double fs_) {
		fs = fs_;
		board = boardIr;
		hasKnock = knockIr && !knockIr->l.empty();
		hasHiss = hissIr && !hissIr->l.empty();
		if (hasKnock) knock = *knockIr;
		if (hasHiss) hiss = *hissIr;
		conv.init(board.l, board.r);
		kp.resize(kKeys); keys.resize(kKeys);
		pulse.assign(kHard, std::vector<std::vector<float>>((size_t)kKeys * kLayers));
		hardLo = hardHi = kHardMid;
		for (int i = 0; i < kLayers; i++)
			layerV[i] = kHammerVmin * std::pow(kHammerVmax / kHammerVmin, (double)i / (kLayers - 1));
		vRef = hammerVelocity(90);
		for (int i = 0; i < kKeys; i++) {
			kp[i] = prof.key(kLow + i);
			keys[i].build(kp[i], fs);
			keys[i].sleepRel = kSleepRel;
			scratch.reserve(keys[i].B);
			keys[i].active = 0;   // built awake; an instrument at rest has every string asleep
			for (int v = 0; v < kLayers; v++) pulse[kHardMid][(size_t)i * kLayers + v] = strike(kp[i], layerV[v], fs).force;
		}
		strikes.assign(kKeys, Strike());
		down.assign(kKeys, 0); damper.assign(kKeys, -1.f);
		symp.init(kp, keys, fs, 1.0);
		levelDecay = (float)std::exp(-1.0 / (0.33 * fs));
		// the instrument at rest: dampers down (the keys past the last damper are always free)
		for (int i = 0; i < kKeys; i++) symp.setOpen(i, kLow + i > kLastDamper, damperLoss(kLow + i), fs);
		// (the profile that owns the bridge table may not outlive this)
		for (KeyParams& k : kp) k.bridgeCurve = nullptr;
		for (int i = 0; i < kKeys; i++) setDamper(i, 1.f);
	}

	// The pulses of one more hardness. Slow, and it writes only that
	// hardness's table: the audio thread may play meanwhile as long as
	// hardLo..hardHi does not yet include it.
	void buildHardness(int h) {
		const double ks = std::pow(10.0, 0.5 * (h - kHardMid));
		for (int i = 0; i < kKeys; i++) {
			KeyParams k = kp[i];
			setFelt(k, 0, ks);
			for (int v = 0; v < kLayers; v++) pulse[h][(size_t)i * kLayers + v] = strike(k, layerV[v], fs).force;
		}
	}

	// The damper's loss on each string alone, 1/s (see ModalKey::setDamper),
	// set so that the residue of a released note decays as Salamander's
	// release samples do: about 50 dB/s up to the middle, 30 at the last
	// dampers.
	double damperScale = 1;
	double damperLoss(int key) const {
		return damperScale * (5.8 + (key - 21) * (3.5 - 5.8) / (kLastDamper - 21));
	}

	// A key's damper: 1 on the strings, 0 lifted, between when the pedal is
	// part way down (the felt still brushes them: a share of its loss).
	void setDamper(int i, float amount) {
		if (kLow + i > kLastDamper) amount = 0;
		if (damper[i] == amount) return;
		catchUp();
		damper[i] = amount;
		const double sigma = amount * damperLoss(kLow + i);
		keys[i].setDamper(sigma);
		symp.setOpen(i, amount < 0.3f, sigma, fs);
	}

	// What the pedal leaves of the dampers: a half pedal already frees most.
	float pedalDamper() const { return (1 - pedal) * (1 - pedal); }

	// Strike a key. cents retunes its strings against the key's own pitch
	// (see ModalKey::setTune); tune() does the same to a key already sounding.
	void noteOn(int key, double vel127, double cents = 0) {
		int i = key - kLow;
		if (i < 0 || i >= kKeys) return;
		catchUp();
		keys[i].setTune(cents);
		const double v = hammerVelocity(vel127);
		double x = std::log(v / kHammerVmin) / std::log(kHammerVmax / kHammerVmin) * (kLayers - 1);
		x = std::min(std::max(x, 0.0), (double)kLayers - 1);
		Strike& s = strikes[i];
		const int la = std::min((int)x, kLayers - 2);
		const float wl = (float)(x - la);
		const double hb = std::min(std::max(brightness, (double)hardLo), (double)hardHi);
		const int ha = std::min((int)hb, std::max(hardLo, hardHi - 1));
		const float wh = hardHi > hardLo ? (float)(hb - ha) : 0.f;
		const int hb1 = std::min(ha + 1, hardHi);
		s.p[0] = &pulse[ha][(size_t)i * kLayers + la];      s.w[0] = (1 - wh) * (1 - wl);
		s.p[1] = &pulse[ha][(size_t)i * kLayers + la + 1];  s.w[1] = (1 - wh) * wl;
		s.p[2] = &pulse[hb1][(size_t)i * kLayers + la];     s.w[2] = wh * (1 - wl);
		s.p[3] = &pulse[hb1][(size_t)i * kLayers + la + 1]; s.w[3] = wh * wl;
		s.pos = 0;
		s.len = 0;
		for (int j = 0; j < 4; j++) s.len = std::max(s.len, (int)s.p[j]->size());
		down[i] = 1;
		setDamper(i, 0.f);
		if (hasKnock && kp[i].knockDb > -100) {
			Shot& q = shots[nextShot]; nextShot = (nextShot + 1) % kShots;
			q = Shot();
			q.l = knock.l.data(); q.r = knock.r.data(); q.len = (int)knock.l.size();
			q.g = noiseGain * (float)knockGain(kp[i], v);
			const double fc = knockLowpassHz(kp[i]);
			q.lp = fc > 0;
			q.a = (float)(fc > 0 ? 1 - std::exp(-2 * M_PI * fc / fs) : 1.0);
			q.rise = (int)(kKnockRise * fs);
		}
		if (hasHiss && kp[i].hissDb > -100) {
			Shot& q = shots[nextShot]; nextShot = (nextShot + 1) % kShots;
			q = Shot();
			q.l = hiss.l.data(); q.r = hiss.r.data(); q.len = (int)hiss.l.size();
			q.g = noiseGain * (float)(std::pow(10.0, kp[i].hissDb / 20) * vRef * std::pow(v / vRef, kHissExp));
		}
	}

	void tune(int key, double cents) {
		int i = key - kLow;
		if (i < 0 || i >= kKeys) return;
		catchUp();
		keys[i].setTune(cents);
	}

	// The key pressed so slowly that the hammer does not reach the strings:
	// the damper lifts and the strings are free to answer the others.
	void silentOn(int key) {
		int i = key - kLow;
		if (i < 0 || i >= kKeys) return;
		down[i] = 1;
		setDamper(i, 0.f);
	}

	void noteOff(int key) {
		int i = key - kLow;
		if (i < 0 || i >= kKeys) return;
		down[i] = 0;
		setDamper(i, pedalDamper());
	}

	// The pedal, 0 (up) to 1 (down); part way is a half pedal.
	void setPedal(float amount) {
		pedal = std::min(std::max(amount, 0.f), 1.f);
		const float d = pedalDamper();
		for (int i = 0; i < kKeys; i++) setDamper(i, down[i] ? 0.f : d);
	}
	void setPedal(bool on) { setPedal(on ? 1.f : 0.f); }

	// How much is being computed: blocks of four partials, over all strings awake.
	int blocksAwake() const {
		int n = 0;
		for (int i = 0; i < kKeys; i++) n += keys[i].active * keys[i].W;
		return n;
	}

	int awake() const {
		int n = 0;
		for (int i = 0; i < kKeys; i++) n += !keys[i].asleep();
		return n;
	}

	void process(float& l, float& r) {
		l = outL[playing][asked]; r = outR[playing][asked];
		if (++asked == kBlock) {
			catchUp();
			playing ^= 1;
			asked = rendered = 0;
		}
	}

	// Render the samples asked for and not yet done.
	void catchUp() {
		if (rendered == asked) return;
		render(outL[playing ^ 1] + rendered, outR[playing ^ 1] + rendered, asked - rendered);
		rendered = asked;
	}

	void render(float* oL, float* oR, int n) {
		float bl[kBlock] = {}, br[kBlock] = {};
		for (int i = 0; i < kKeys; i++) {
			Strike& s = strikes[i];
			symp.keys[i].own = nullptr;
			if (s.pos < 0 && keys[i].asleep()) continue;
			float force[kBlock] = {};
			bool pushed = false;
			if (s.pos >= 0) {
				for (int j = 0; j < 4; j++) {
					if (s.w[j] == 0) continue;
					const int m = std::min(n, (int)s.p[j]->size() - s.pos);
					for (int t = 0; t < m; t++) force[t] += s.w[j] * (*s.p[j])[s.pos + t];
				}
				if ((s.pos += n) >= s.len) s.pos = -1;
				for (int t = 0; t < n; t++) pushed |= force[t] != 0;
			}
			float l[kBlock], r[kBlock];
			keys[i].process(pushed ? force : nullptr, n, l, r, scratch);
			float* own = ownBuf[i];
			for (int t = 0; t < n; t++) { bl[t] += l[t]; br[t] += r[t]; own[t] = 0.5f * (l[t] + r[t]); }
			symp.keys[i].own = own;
		}
		for (int t = 0; t < n; t++) level = std::max(std::max(std::fabs(bl[t]), std::fabs(br[t])), level * levelDecay);
		if ((maskTick += n) >= 64) {
			maskTick = 0;
			const float fl = maskRel * level;
			for (int i = 0; i < kKeys; i++) keys[i].floorAbs = fl;
		}
		if (sympathy > 0) {
			float x[kBlock], y[kBlock];
			for (int t = 0; t < n; t++) x[t] = 0.5f * (bl[t] + br[t]);
			symp.process(x, n, y);
			for (int t = 0; t < n; t++) { bl[t] += (float)sympathy * y[t]; br[t] += (float)sympathy * y[t]; }
		}
		conv.process(bl, br, n, oL, oR);
		for (int t = 0; t < n; t++) { oL[t] *= (float)kGain; oR[t] *= (float)kGain; }
		for (Shot& q : shots) {
			if (!q.l || q.pos >= q.len) continue;
			const int m = std::min(n, q.len - q.pos);
			for (int t = 0; t < m; t++, q.pos++) {
				float xl = q.l[q.pos], xr = q.r[q.pos];
				if (q.lp) {
					q.l1 += q.a * (xl - q.l1); q.l2 += q.a * (q.l1 - q.l2);
					q.r1 += q.a * (xr - q.r1); q.r2 += q.a * (q.r1 - q.r2);
					xl = q.l2; xr = q.r2;
				}
				float e = q.g;
				if (q.pos < q.rise) e *= 0.5f - 0.5f * (float)std::cos(M_PI * q.pos / q.rise);
				oL[t] += e * xl; oR[t] += e * xr;
			}
		}
	}
};

// An instrument from its files: <dir>/<name>.txt (the profile) and beside it
// <name>_board.txt, and where present _bridge, _eq, _knock, _hiss. Slow (the
// hammers of 88 keys are simulated): not for the audio thread.
inline bool loadPiano(Piano& p, const std::string& dir, const std::string& name, double fs) {
	const std::string base = dir + "/" + name;
	Profile prof;
	prof.loadBridge((base + "_bridge.txt").c_str());
	if (!prof.load((base + ".txt").c_str())) return false;
	prof.loadEq((base + "_eq.txt").c_str());
	BoardParams bp;
	FILE* f = std::fopen((base + "_board.txt").c_str(), "r");
	if (!f) return false;
	char line[256];
	double hz, db;
	while (std::fgets(line, sizeof line, f))
		if (line[0] != '#' && std::sscanf(line, "%lf %lf", &hz, &db) == 2) bp.curve.push_back(std::make_pair(hz, db));
	std::fclose(f);
	const BoardIR board = synthBoard(bp, fs);
	BoardParams kn;
	BoardIR knock, hiss;
	const bool hasKnock = loadKnock((base + "_knock.txt").c_str(), kn);
	if (hasKnock) knock = synthBoard(kn, fs);
	const bool hasHiss = synthHiss((base + "_hiss.txt").c_str(), fs, hiss);
	p.init(prof, board, hasKnock ? &knock : nullptr, hasHiss ? &hiss : nullptr, fs);
	// the first samples touch every buffer: do that here, not in the first block heard
	float l, r;
	for (int i = 0; i < 4096; i++) p.process(l, r);
	return true;
}

} // namespace fides
