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
#include <cstring>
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
struct ConvStage {
	int B = 0, N = 0, K = 0;
	bool spread = false;
	std::vector<float> hr, hi;          // partition spectra, K x N
	std::vector<float> xr, xi;          // input spectra, a ring of K x N
	std::vector<float> in, out, next, ar, ai;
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

	// Taps [from, to) of h; block size b; spread = the part starts 2 b in
	// (from == 2 b), else one block in (from == b). phase staggers two
	// stages' heavy samples.
	void init(const std::vector<float>& h, int from, int to, int b, bool spread_, int phase = 0) {
		B = b; N = 2 * b; spread = spread_;
		to = std::min(to, (int)h.size());
		K = to > from ? (to - from + B - 1) / B : 0;
		cs.resize(N / 2); sn.resize(N / 2);
		for (int i = 0; i < N / 2; i++) { cs[i] = (float)std::cos(2 * M_PI * i / N); sn[i] = (float)std::sin(2 * M_PI * i / N); }
		hr.assign((size_t)K * N, 0.f); hi.assign((size_t)K * N, 0.f);
		for (int k = 0; k < K; k++) {
			float* r = &hr[(size_t)k * N];
			for (int i = 0; i < B; i++) {
				int t = from + k * B + i;
				r[i] = t < to ? h[t] : 0.f;
			}
			fft(r, &hi[(size_t)k * N], false);
		}
		xr.assign((size_t)K * N, 0.f); xi.assign((size_t)K * N, 0.f);
		in.assign(N, 0.f); out.assign(B, 0.f); next.assign(B, 0.f); ar.assign(N, 0.f); ai.assign(N, 0.f);
		pos = phase % B; ring = 0; done = K; cur = 0;
	}

	// partitions [done, upTo) of the block whose spectrum is at ring slot cur
	void accumulate(int upTo) {
		for (; done < upTo; done++) {
			int j = cur - done;
			if (j < 0) j += K;
			const float* ur = &xr[(size_t)j * N];
			const float* ui = &xi[(size_t)j * N];
			const float* vr = &hr[(size_t)done * N];
			const float* vi = &hi[(size_t)done * N];
			for (int i = 0; i < N; i++) {
				ar[i] += ur[i] * vr[i] - ui[i] * vi[i];
				ai[i] += ur[i] * vi[i] + ui[i] * vr[i];
			}
		}
	}

	void finish(std::vector<float>& dst) {
		accumulate(K);
		fft(ar.data(), ai.data(), true);
		for (int i = 0; i < B; i++) dst[i] = ar[B + i] * (1.f / N);
	}

	float process(float x) {
		if (K == 0) return 0;
		const float y = out[pos];
		in[B + pos] = x;
		if (spread) {
			// a share of the pending block's partitions, the inverse FFT on the last sample
			if (pos == B - 1) finish(next);
			else accumulate((int)((long)K * (pos + 1) / B));
		}
		if (++pos == B) {
			pos = 0;
			if (spread) out.swap(next);
			// spectrum of the last two blocks
			cur = ring;
			float* r = &xr[(size_t)ring * N];
			float* m = &xi[(size_t)ring * N];
			std::memcpy(r, in.data(), N * sizeof(float));
			std::memset(m, 0, N * sizeof(float));
			fft(r, m, false);
			std::memcpy(in.data(), &in[B], B * sizeof(float));
			std::fill(ar.begin(), ar.end(), 0.f);
			std::fill(ai.begin(), ai.end(), 0.f);
			done = 0;
			if (!spread) finish(out);
			if (++ring == K) ring = 0;
		}
		return y;
	}
};

struct Convolver {
	static const int kB = 128, kBig = 1024;
	std::vector<float> head;            // first kB taps, reversed
	std::vector<float> hist;            // last kB inputs, twice over
	ConvStage mid, tail;
	int pos = 0;

	void init(const std::vector<float>& h, int phase = 0) {
		head.assign(kB, 0.f);
		for (int i = 0; i < kB && i < (int)h.size(); i++) head[kB - 1 - i] = h[i];
		hist.assign(2 * kB, 0.f);
		mid.init(h, kB, 2 * kBig, kB, false, phase);
		tail.init(h, 2 * kBig, (int)h.size(), kBig, true, phase * 8);
		pos = 0;
	}

	float process(float x) {
		hist[pos] = hist[pos + kB] = x;
		const float* w = &hist[pos + 1];
		float y = 0;
		for (int i = 0; i < kB; i++) y += w[i] * head[i];
		if (++pos == kB) pos = 0;
		return y + mid.process(x) + tail.process(x);
	}
};

struct Piano {
	static const int kLow = 21, kKeys = 88;
	static const int kLayers = 24;      // hammer velocities simulated per key
	static const int kShots = 32;       // knocks and hisses sounding at once
	static const int kLastDamper = 88;  // keys above have none
	static constexpr double kGain = 0.02;

	double fs = 48000;
	std::vector<KeyParams> kp;
	std::vector<ModalKey> keys;
	std::vector<std::vector<float>> pulse;  // [key * kLayers + layer]
	double layerV[kLayers];
	BoardIR board, knock, hiss;
	bool hasKnock = false, hasHiss = false;
	Convolver convL, convR;
	double vRef = 1;

	struct Strike { int a = 0, b = 0, pos = -1, len = 0; float wb = 0; };
	std::vector<Strike> strikes;
	std::vector<char> down, damped;
	bool pedal = false;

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
		convL.init(board.l); convR.init(board.r, Convolver::kB / 2);
		kp.resize(kKeys); keys.resize(kKeys);
		pulse.assign((size_t)kKeys * kLayers, std::vector<float>());
		for (int i = 0; i < kLayers; i++)
			layerV[i] = kHammerVmin * std::pow(kHammerVmax / kHammerVmin, (double)i / (kLayers - 1));
		vRef = hammerVelocity(90);
		for (int i = 0; i < kKeys; i++) {
			kp[i] = prof.key(kLow + i);
			keys[i].build(kp[i], fs);
			for (int v = 0; v < kLayers; v++) pulse[(size_t)i * kLayers + v] = strike(kp[i], layerV[v], fs).force;
		}
		strikes.assign(kKeys, Strike());
		down.assign(kKeys, 0); damped.assign(kKeys, 0);
		// the instrument at rest: dampers down
		for (int i = 0; i < kKeys; i++) setDamper(i, true);
	}

	// Extra loss of a damped string, 1/s: the bass dampers take a third of a
	// second to stop their heavy strings, the treble ones a tenth.
	double damperLoss(int key) const {
		double t60 = 0.35 + (key - 21) * (0.09 - 0.35) / (kLastDamper - 21);
		return 6.9 / t60;
	}

	void setDamper(int i, bool on) {
		if (kLow + i > kLastDamper) on = false;
		if ((bool)damped[i] == on) return;
		damped[i] = on;
		keys[i].setDamper(on, damperLoss(kLow + i));
	}

	void noteOn(int key, double vel127) {
		int i = key - kLow;
		if (i < 0 || i >= kKeys) return;
		const double v = hammerVelocity(vel127);
		double x = std::log(v / kHammerVmin) / std::log(kHammerVmax / kHammerVmin) * (kLayers - 1);
		x = std::min(std::max(x, 0.0), (double)kLayers - 1);
		Strike& s = strikes[i];
		s.a = std::min((int)x, kLayers - 2); s.b = s.a + 1;
		s.wb = (float)(x - s.a);
		s.pos = 0;
		s.len = (int)std::max(pulse[(size_t)i * kLayers + s.a].size(), pulse[(size_t)i * kLayers + s.b].size());
		down[i] = 1;
		setDamper(i, false);
		if (hasKnock && kp[i].knockDb > -100) {
			Shot& q = shots[nextShot]; nextShot = (nextShot + 1) % kShots;
			q = Shot();
			q.l = knock.l.data(); q.r = knock.r.data(); q.len = (int)knock.l.size();
			q.g = (float)knockGain(kp[i], v);
			const double fc = knockLowpassHz(kp[i]);
			q.lp = fc > 0;
			q.a = (float)(fc > 0 ? 1 - std::exp(-2 * M_PI * fc / fs) : 1.0);
			q.rise = (int)(kKnockRise * fs);
		}
		if (hasHiss && kp[i].hissDb > -100) {
			Shot& q = shots[nextShot]; nextShot = (nextShot + 1) % kShots;
			q = Shot();
			q.l = hiss.l.data(); q.r = hiss.r.data(); q.len = (int)hiss.l.size();
			q.g = (float)(std::pow(10.0, kp[i].hissDb / 20) * vRef * std::pow(v / vRef, kHissExp));
		}
	}

	void noteOff(int key) {
		int i = key - kLow;
		if (i < 0 || i >= kKeys) return;
		down[i] = 0;
		if (!pedal) setDamper(i, true);
	}

	void setPedal(bool on) {
		pedal = on;
		for (int i = 0; i < kKeys; i++) setDamper(i, !(on || down[i]));
	}

	int awake() const {
		int n = 0;
		for (int i = 0; i < kKeys; i++) n += !keys[i].asleep();
		return n;
	}

	void process(float& outL, float& outR) {
		float bl = 0, br = 0;
		for (int i = 0; i < kKeys; i++) {
			Strike& s = strikes[i];
			float f = 0;
			if (s.pos >= 0) {
				const std::vector<float>& pa = pulse[(size_t)i * kLayers + s.a];
				const std::vector<float>& pb = pulse[(size_t)i * kLayers + s.b];
				f = (1 - s.wb) * (s.pos < (int)pa.size() ? pa[s.pos] : 0.f) + s.wb * (s.pos < (int)pb.size() ? pb[s.pos] : 0.f);
				if (++s.pos >= s.len) s.pos = -1;
			} else if (keys[i].asleep())
				continue;
			keys[i].process(f);
			bl += keys[i].outL; br += keys[i].outR;
		}
		float l = (float)kGain * convL.process(bl), r = (float)kGain * convR.process(br);
		for (Shot& q : shots) {
			if (!q.l || q.pos >= q.len) continue;
			float xl = q.l[q.pos], xr = q.r[q.pos];
			if (q.lp) {
				q.l1 += q.a * (xl - q.l1); q.l2 += q.a * (q.l1 - q.l2);
				q.r1 += q.a * (xr - q.r1); q.r2 += q.a * (q.r1 - q.r2);
				xl = q.l2; xr = q.r2;
			}
			float e = q.g;
			if (q.pos < q.rise) e *= 0.5f - 0.5f * (float)std::cos(M_PI * q.pos / q.rise);
			l += e * xl; r += e * xr;
			q.pos++;
		}
		outL = l; outR = r;
	}
};

} // namespace fides
