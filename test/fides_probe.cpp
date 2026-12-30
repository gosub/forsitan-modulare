// fides spike probe: renders single notes to WAV and prints what can be
// measured about them. Drives the engine headers alone.
//
//   fides_probe render --key 60 --vel 90 [--dur 4] [--out f.wav] [--dry 0]
//   fides_probe suite <dir>        C2..C7 x velocities 30 60 90 120
//   fides_probe hammer             contact time and peak force across keys
//   fides_probe cpu                time per sample of one key, by register
//   fides_probe piano check|phrase|cpu|midi <file.mid>   the 88-key instrument
//
// Second polarization: --polh (0 = off) --hloss --vh --hcents.
// Unison: --detc (cents) --dethz (per partial) --spread (strike), --sbscale.
// Longitudinal modes: --longq --longgain (0 = off) --longscale.
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <xmmintrin.h>
#include <pmmintrin.h>

#include "../src/fides/board.hpp"
#include "../src/fides/hammer.hpp"
#include "../src/fides/knock.hpp"
#include "../src/fides/modal.hpp"
#include "../src/fides/params.hpp"
#include "../src/fides/piano.hpp"

using namespace fides;

static const double kFs = 48000;
// One gain for every render, so velocity layers keep their levels.
static const double kGain = 0.02;

static void writeWav(const char* path, const std::vector<float>& l, const std::vector<float>& r,
                     int fs) {
	FILE* f = std::fopen(path, "wb");
	if (!f) { std::perror(path); std::exit(1); }
	uint32_t n = (uint32_t)l.size();
	uint32_t data = n * 2 * 4;
	auto u32 = [&](uint32_t v) { std::fwrite(&v, 4, 1, f); };
	auto u16 = [&](uint16_t v) { std::fwrite(&v, 2, 1, f); };
	std::fwrite("RIFF", 1, 4, f); u32(36 + data);
	std::fwrite("WAVEfmt ", 1, 8, f); u32(16); u16(3); u16(2); u32(fs); u32(fs * 8); u16(8); u16(32);
	std::fwrite("data", 1, 4, f); u32(data);
	for (uint32_t i = 0; i < n; i++) { std::fwrite(&l[i], 4, 1, f); std::fwrite(&r[i], 4, 1, f); }
	std::fclose(f);
}

struct Note {
	std::vector<float> bridge, l, r;
	HammerResult ham;
	int partials = 0, strings = 0;
};

static BoardParams gBoard;
static bool gBoardOn = true;

static const BoardIR& board() {
	static BoardIR ir = synthBoard(gBoard, kFs);
	return ir;
}

static BoardParams gKnock;
static bool gKnockOn = false;
static double gKnockDb = -1e9;   // --knock: every key's knock level, dB (default: the profile's)
static double gPan = -1;         // --pan: spread of the partials' left-right difference, dB
static double gThump = -1;       // --thump: the strings' high-pass, Hz (default: the key's)
static const BoardIR& knock() {
	static BoardIR ir = synthBoard(gKnock, kFs);
	return ir;
}

static Profile gProfile;
// Hammer overrides from the command line, for fitting: scale K, set p, scale
// Mh, and the velocity range in m/s.
static double gKScale = 1, gP = 0, gMhScale = 1, gVmin = kHammerVmin, gVmax = kHammerVmax, gAlpha = -1;
// Second polarization overrides (negative = keep the profile's).
static double gPolH = -1, gHLoss = -1, gVh = -1, gHCents = -1e9;
// Longitudinal overrides: Q, gain (0 = off), first mode as a factor.
static double gLongQ = -1, gLongGain = -1, gLongScale = 1;
// Unison: fixed spread in cents, per-partial spread in Hz, strike spread.
static double gDetC = -1, gDetHz = -1, gSpread = -1;
// --feltabs 1: --kscale and --p act on the Chaigne-Askenfelt felt, not the profile's.
static bool gFeltAbs = false;
static double gSbScale = 1;  // --sbscale: the bridge loss, scaled
static double gSleep = 1e-5; // --sleep: partials sleep this far under the key's peak (0 = never)
static double gMaxHz = 0;    // --maxhz: partials above this are not built (0 = the profile's)

static BoardIR gHiss;
static bool gHissOn = false;
static double gHissDb = -1e9;
static double hammerV(double vel) { return hammerVelocity(vel, gVmin, gVmax); }

static void applyOverrides(KeyParams& k) {
	if (gFeltAbs) {
		KeyParams base = grandKey(k.key);
		k.K = base.K; k.p = base.p;
	}
	setFelt(k, gP, gKScale);
	k.Mh *= gMhScale;
	if (gAlpha >= 0) k.alpha = gAlpha;
	if (gPolH >= 0) k.polH = gPolH;
	if (gHLoss >= 0) k.hLoss = gHLoss;
	if (gVh >= 0) k.vhCouple = gVh;
	if (gHCents > -1e8) k.hCents = gHCents;
	k.bridge *= gSbScale;
	if (gDetC >= 0) k.detuneCents = gDetC;
	if (gDetHz >= 0) k.detuneHz = gDetHz;
	if (gSpread >= 0) k.strikeSpread = gSpread;
	if (gLongQ > 0) k.longQ = gLongQ;
	if (gLongGain >= 0) k.longGain = gLongGain;
	if (gLongScale != 1) k.fL1 = k.longHz() * gLongScale;
	if (gMaxHz > 0) k.maxHz = gMaxHz;
	if (gKnockDb > -1e8) k.knockDb = gKnockDb;
	if (gThump >= 0) k.thumpHz = gThump;
	if (gPan >= 0) k.panDb = gPan;
}

// A key's strings alone: struck at the first sample, len samples.
static void ring(ModalKey& mk, const std::vector<float>& force, int len, float* l, float* r) {
	Scratch scratch;
	for (int i = 0; i < len; i += kBlock) {
		const int n = std::min(kBlock, len - i);
		float f[kBlock] = {};
		for (int j = 0; j < n && i + j < (int)force.size(); j++) f[j] = force[i + j];
		mk.process(i < (int)force.size() ? f : nullptr, n, l + i, r + i, scratch);
	}
}

static Note renderNote(int key, double vel, double dur, double dry) {
	KeyParams k = gProfile.key(key);
	applyOverrides(k);
	Note n;
	n.ham = strike(k, hammerV(vel), kFs);
	ModalKey mk;
	mk.build(k, kFs);
	mk.sleepRel = (float)gSleep;
	n.partials = mk.P;
	n.strings = mk.S;
	int len = (int)(dur * kFs);
	n.bridge.resize(len);
	std::vector<float> bl(len), br(len);
	ring(mk, n.ham.force, len, bl.data(), br.data());
	for (int i = 0; i < len; i++) n.bridge[i] = 0.5f * (bl[i] + br[i]);
	std::vector<float> l, r;
	if (gBoardOn) {
		l = convolve(bl, board().l);
		r = convolve(br, board().r);
		l.resize(len); r.resize(len);
	} else {
		// the bridge force alone, scaled to sit near the board's level
		l.assign(len, 0.f); r.assign(len, 0.f);
		for (int i = 0; i < len; i++) l[i] = r[i] = 0.05f * n.bridge[i];
	}
	n.l.resize(len); n.r.resize(len);
	for (int i = 0; i < len; i++) {
		n.l[i] = (float)(kGain * (l[i] + dry * n.bridge[i]));
		n.r[i] = (float)(kGain * (r[i] + dry * n.bridge[i]));
	}
	if (gKnockOn) addKnock(knock(), k, hammerV(vel), n.l.data(), n.r.data(), len);
	if (gHissOn) {
		if (gHissDb > -1e8) k.hissDb = gHissDb;
		addHiss(gHiss, k, hammerV(vel), hammerV(90), n.l.data(), n.r.data(), len);
	}
	// a short release fade, the probe has no dampers yet
	int fade = std::min(len, (int)(0.2 * kFs));
	for (int i = 0; i < fade; i++) {
		float g = (float)i / fade;
		n.l[len - 1 - i] *= g; n.r[len - 1 - i] *= g;
	}
	return n;
}

static double peakDb(const std::vector<float>& x) {
	float p = 0;
	for (float v : x) p = std::max(p, std::fabs(v));
	return 20 * std::log10(p + 1e-12);
}

static void report(int key, double vel, const Note& n) {
	std::printf("key %3d vel %3.0f  strings %d partials %3d  contact %.2f ms  contacts %d  "
	            "peak force %6.1f N  peak %6.1f dBFS\n",
	            key, vel, n.strings, n.partials, n.ham.contactMs, n.ham.contacts, n.ham.peakN,
	            std::max(peakDb(n.l), peakDb(n.r)));
}

static const char* arg(int argc, char** argv, const char* name, const char* def) {
	for (int i = 1; i + 1 < argc; i++)
		if (!std::strcmp(argv[i], name)) return argv[i + 1];
	return def;
}

int main(int argc, char** argv) {
	if (argc < 2) {
		std::fprintf(stderr, "usage: fides_probe render|suite|hammer|cpu ...\n");
		return 2;
	}
	std::string cmd = argv[1];
	const char* prof = arg(argc, argv, "--profile", "../res/fides/grand.txt");
	gKScale = std::atof(arg(argc, argv, "--kscale", "1"));
	gP = std::atof(arg(argc, argv, "--p", "0"));
	gMhScale = std::atof(arg(argc, argv, "--mhscale", "1"));
	gVmin = std::atof(arg(argc, argv, "--vmin", "0.8"));
	gVmax = std::atof(arg(argc, argv, "--vmax", "6"));
	gAlpha = std::atof(arg(argc, argv, "--alpha", "-1"));
	gPolH = std::atof(arg(argc, argv, "--polh", "-1"));
	gHLoss = std::atof(arg(argc, argv, "--hloss", "-1"));
	gVh = std::atof(arg(argc, argv, "--vh", "-1"));
	gHCents = std::atof(arg(argc, argv, "--hcents", "-1e9"));
	gSbScale = std::atof(arg(argc, argv, "--sbscale", "1"));
	gSleep = std::atof(arg(argc, argv, "--sleep", "1e-5"));
	gMaxHz = std::atof(arg(argc, argv, "--maxhz", "0"));
	gFeltAbs = std::atoi(arg(argc, argv, "--feltabs", "0")) != 0;
	gDetC = std::atof(arg(argc, argv, "--detc", "-1"));
	gDetHz = std::atof(arg(argc, argv, "--dethz", "-1"));
	gSpread = std::atof(arg(argc, argv, "--spread", "-1"));
	gLongQ = std::atof(arg(argc, argv, "--longq", "-1"));
	gLongGain = std::atof(arg(argc, argv, "--longgain", "-1"));
	gLongScale = std::atof(arg(argc, argv, "--longscale", "1"));
	gBoardOn = std::strcmp(arg(argc, argv, "--board", "on"), "off") != 0;
	gBoard.radHz = std::atof(arg(argc, argv, "--rad", "1500"));
	gBoard.rolloffHz = std::atof(arg(argc, argv, "--rolloff", "4000"));
	gBoard.direct = std::atof(arg(argc, argv, "--direct", "0.35"));
	gBoard.eta = std::atof(arg(argc, argv, "--eta", "0.025"));
	gBoard.stereoCorr = std::atof(arg(argc, argv, "--stcorr", "0.8"));
	gKnockDb = std::atof(arg(argc, argv, "--knock", "-1e9"));
	gThump = std::atof(arg(argc, argv, "--thump", "-1"));
	gPan = std::atof(arg(argc, argv, "--pan", "-1"));
	gKnockOn = loadKnock(arg(argc, argv, "--knockfile", "../res/fides/grand_knock.txt"), gKnock);
	kKnockRise = std::atof(arg(argc, argv, "--knockrise", "0.004"));
	kHissT60 = std::atof(arg(argc, argv, "--hisst60", "0.06"));
	kHissExp = std::atof(arg(argc, argv, "--hissexp", "2.2"));
	gHissDb = std::atof(arg(argc, argv, "--hiss", "-1e9"));
	gHissOn = synthHiss(arg(argc, argv, "--hissfile", "../res/fides/grand_hiss.txt"), kFs, gHiss);
	if (std::atof(arg(argc, argv, "--boardfade", "0")) > 0) gBoard.fadeIn = std::atof(arg(argc, argv, "--boardfade", "0"));
	const char* bf = arg(argc, argv, "--boardfile", "../res/fides/grand_board.txt");
	if (std::strcmp(bf, "none")) {
		FILE* f = std::fopen(bf, "r");
		if (!f) { std::fprintf(stderr, "cannot load %s\n", bf); return 1; }
		char line[256];
		double hz, db;
		while (std::fgets(line, sizeof line, f))
			if (line[0] != '#' && std::sscanf(line, "%lf %lf", &hz, &db) == 2)
				gBoard.curve.push_back(std::make_pair(hz, db));
		std::fclose(f);
	}
	const char* brf = arg(argc, argv, "--bridgefile", "../res/fides/grand_bridge.txt");
	if (std::strcmp(brf, "none")) gProfile.loadBridge(brf);
	if (std::strcmp(prof, "none") && !gProfile.load(prof)) {
		std::fprintf(stderr, "cannot load profile %s\n", prof);
		return 1;
	}
	const char* eqf = arg(argc, argv, "--eqfile", "../res/fides/grand_eq.txt");
	if (std::strcmp(eqf, "none")) gProfile.loadEq(eqf);
	if (cmd == "render") {
		int key = std::atoi(arg(argc, argv, "--key", "60"));
		double vel = std::atof(arg(argc, argv, "--vel", "90"));
		double dur = std::atof(arg(argc, argv, "--dur", "4"));
		double dry = std::atof(arg(argc, argv, "--dry", "0"));
		const char* out = arg(argc, argv, "--out", "fides.wav");
		Note n = renderNote(key, vel, dur, dry);
		report(key, vel, n);
		writeWav(out, n.l, n.r, (int)kFs);
		return 0;
	}
	if (cmd == "suite") {
		std::string dir = argc > 2 ? argv[2] : ".";
		int only = std::atoi(arg(argc, argv, "--key", "0"));
		const int keys[] = {36, 48, 60, 72, 84, 96};
		const char* names[] = {"C2", "C3", "C4", "C5", "C6", "C7"};
		const int vels[] = {30, 60, 90, 120};
		for (int i = 0; i < 6; i++)
			for (int v : vels) {
				if (only && keys[i] != only) continue;
				double dur = keys[i] < 60 ? 8 : keys[i] < 84 ? 6 : 4;
				Note n = renderNote(keys[i], v, dur, 0);
				report(keys[i], v, n);
				char path[512];
				std::snprintf(path, sizeof path, "%s/%s_v%03d.wav", dir.c_str(), names[i], v);
				writeWav(path, n.l, n.r, (int)kFs);
			}
		return 0;
	}
	if (cmd == "hammer") {
		for (int key = 21; key <= 108; key += 12)
			for (int v : {30, 60, 90, 120}) {
				KeyParams k = gProfile.key(key);
				applyOverrides(k);
				HammerResult h = strike(k, hammerV(v), kFs);
				std::printf("key %3d vel %3d  v0 %.2f m/s  contact %.2f ms  contacts %d  peak %.1f N\n",
				            key, v, hammerV(v), h.contactMs, h.contacts, h.peakN);
			}
		return 0;
	}
	if (cmd == "piano") {
		// The 88-key instrument: check it against the single-note renderer,
		// play a phrase, time it.
		_MM_SET_FLUSH_ZERO_MODE(_MM_FLUSH_ZERO_ON);
		_MM_SET_DENORMALS_ZERO_MODE(_MM_DENORMALS_ZERO_ON);
		std::string sub = argc > 2 ? argv[2] : "check";
		auto t0 = std::chrono::steady_clock::now();
		Piano pn;
		pn.sympathy = std::atof(arg(argc, argv, "--sympathy", "1"));
		pn.damperScale = std::atof(arg(argc, argv, "--damper", "1"));
		pn.init(gProfile, board(), gKnockOn ? &knock() : nullptr, gHissOn ? &gHiss : nullptr, kFs);
		double initS = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
		// the instrument's own thresholds unless asked otherwise; `check` compares
		// with the single-note renderer and so uses its threshold and no masking
		std::string sub0 = argc > 2 ? argv[2] : "check";
		if (sub0 == "check") { for (ModalKey& mk : pn.keys) mk.sleepRel = (float)gSleep; pn.maskRel = 0; }
		if (std::strcmp(arg(argc, argv, "--sleep", ""), "")) for (ModalKey& mk : pn.keys) mk.sleepRel = (float)gSleep;
		if (std::strcmp(arg(argc, argv, "--mask", ""), "")) pn.maskRel = (float)std::atof(arg(argc, argv, "--mask", "0"));
		auto dbdiff = [](const std::vector<float>& a, const std::vector<float>& b, int n) {
			double d = 0, m = 0;
			for (int i = 0; i < n; i++) { d = std::max(d, (double)std::fabs(a[i] - b[i])); m = std::max(m, (double)std::fabs(a[i])); }
			return 20 * std::log10(d / m + 1e-20);
		};
		if (sub == "check") {
			std::printf("built in %.1f s\n", initS);
			// 1. the convolver against the offline convolution, on noise
			Rng rng(5);
			std::vector<float> x[2], y[2];
			for (int q = 0; q < 2; q++) {
				x[q].resize(48000); y[q].resize(48000);
				for (float& v : x[q]) v = (float)rng.sym();
			}
			Convolver c; c.init(board().l, board().r);
			for (int i = 0; i < 48000;) {   // in runs of any length
				const int n = std::min(48000 - i, 1 + (int)(kBlock * rng.uni()));
				c.process(&x[0][i], &x[1][i], n, &y[0][i], &y[1][i]);
				i += n;
			}
			const double el = dbdiff(convolve(x[0], board().l), y[0], 48000), er = dbdiff(convolve(x[1], board().r), y[1], 48000);
			std::printf("convolver against offline: left %.0f dB, right %.0f dB%s\n", el, er, std::max(el, er) < -100 ? "" : "   FAIL");
			if (!(std::max(el, er) < -100)) return 1;
			// 2. one note against the single-note renderer: at a tabled velocity,
			// and between two (the pulse is then a mix of its neighbours)
			for (int key : {36, 60, 96})
				for (double layer : {6.0, 6.5}) {
					double v = kHammerVmin * std::pow(kHammerVmax / kHammerVmin, layer / (Piano::kLayers - 1));
					double vel = 127 * std::log(v / kHammerVmin) / std::log(kHammerVmax / kHammerVmin);
					Note n = renderNote(key, vel, 3, 0);
					Piano q = pn;
					q.sympathy = 0;   // the single-note renderer has no other strings to answer
					q.noteOn(key, vel);
					int len = 2 * 48000;
					std::vector<float> l(len), r(len);
					for (int i = 0; i < kBlock; i++) q.process(l[0], r[0]);   // the instrument's latency
					for (int i = 0; i < len; i++) q.process(l[i], r[i]);
					std::printf("key %3d velocity %5.1f (%s): %.0f dB\n", key, vel, layer == 6.0 ? "tabled" : "between two", dbdiff(n.l, l, len));
				}
			// 3. the damper: level 0.5 s after release against the same note held
			for (int key : {36, 60, 84}) {
				Piano a = pn, b = pn;
				a.noteOn(key, 90); b.noteOn(key, 90);
				double ea = 0, eb = 0;
				float l, r;
				for (int i = 0; i < 72000; i++) {
					if (i == 24000) b.noteOff(key);
					a.process(l, r); if (i >= 48000 - 2400 && i < 48000 + 2400) ea += l * l;
					b.process(l, r); if (i >= 48000 - 2400 && i < 48000 + 2400) eb += l * l;
				}
				std::printf("key %3d: half a second after release %.0f dB under the held note, %d keys awake\n", key, 10 * std::log10(ea / (eb + 1e-30)), b.awake());
			}
			// 6. tuning: a key struck so many cents off sounds that much off (the
			// fundamental's frequency from the phase advance of its DFT bin)
			for (double cents : {0.0, 37.0, -50.0, 100.0}) {
				Piano q = pn;
				q.sympathy = 0; q.noiseGain = 0;
				q.noteOn(60, 80, cents);
				std::vector<float> x(48000);
				float r;
				for (int i = 0; i < 48000; i++) q.process(x[i], r);
				const double f0 = q.kp[60 - 21].partialHz(1);
				double best = 0, bf = 0;
				for (double f = f0 * 0.93; f < f0 * 1.08; f *= 1.0001) {
					double a = 0, b = 0;
					for (int i = 4800; i < 48000; i++) { double w = 0.5 - 0.5 * std::cos(2 * M_PI * (i - 4800) / 43200.0); a += w * x[i] * std::cos(2 * M_PI * f * i / kFs); b += w * x[i] * std::sin(2 * M_PI * f * i / kFs); }
					if (a * a + b * b > best) { best = a * a + b * b; bf = f; }
				}
				std::printf("key 60 struck %+.0f cents: sounds %+.1f cents\n", cents, 1200 * std::log2(bf / f0));
			}
			// 7. the instrument renders in blocks: strikes, a half pedal, a bend
			// and a release anywhere in a block sound as they do on its edge
			{
				std::vector<float> first;
				double worst = -400;
				for (int shift : {0, 1, 13, 31}) {
					Piano q = pn;
					q.maskRel = 0;
					for (ModalKey& mk : q.keys) mk.sleepRel = 0;
					std::vector<float> x;
					float l, r;
					for (int i = 0; i < 24000 + shift + kBlock; i++) {
						const int at = i - shift;
						if (at == 0) { q.noteOn(48, 90); q.noteOn(60, 70); }
						if (at == 3207) q.setPedal(0.5f);
						if (at == 5009) q.tune(60, 30);
						if (at == 9001) q.noteOff(48);
						q.process(l, r);
						if (at >= kBlock) x.push_back(l);
					}
					if (shift == 0) first = x;
					else worst = std::max(worst, dbdiff(first, x, (int)first.size()));
				}
				std::printf("events inside a block against events on its edge: %.0f dB%s\n", worst, worst < -80 ? "" : "   FAIL");
				if (!(worst < -80)) return 1;
			}
			// 8. at rest the soundboard stops; a note after that is the note of
			// an instrument never played
			{
				Piano a = pn, b = pn;
				std::vector<float> la(24000), lb(24000);
				float l, r;
				a.noteOn(60, 90);
				int i = 0, rested = 0;
				for (; i < 20 * 48000 && !rested; i++) {
					if (i == 4800) a.noteOff(60);
					a.process(l, r);
					if (i > 9600 && a.conv.resting()) rested = i;
				}
				for (; i % kBlock || i < rested + 4800; i++) a.process(l, r);
				a.noteOn(64, 90); b.noteOn(64, 90);
				for (int j = 0; j < 24000; j++) { a.process(la[j], r); b.process(lb[j], r); }
				const double d = dbdiff(lb, la, 24000);
				std::printf("soundboard at rest %.1f s after a short note; the next against a first one: %.0f dB%s\n", rested / kFs, d, rested && d < -90 ? "" : "   FAIL");
				if (!rested || !(d < -90)) return 1;
			}
			// 5. the instrument as the module loads it, against this one
			{
				Piano a = pn, b;
				if (!loadPiano(b, "../res/fides", "grand", kFs)) { std::printf("loadPiano failed\n"); return 1; }
				for (ModalKey& mk : b.keys) mk.sleepRel = (float)gSleep;   // as this one, for the comparison
				b.maskRel = 0;
				a.noteOn(55, 80); b.noteOn(55, 80);
				std::vector<float> la(48000), lb(48000);
				float r;
				for (int i = 0; i < 48000; i++) { a.process(la[i], r); b.process(lb[i], r); }
				std::printf("loaded from files against built here: %.0f dB\n", dbdiff(la, lb, 48000));
			}
			// 4. sympathetic resonance: a key held silently, another struck and
			// let go after 0.3 s; what is left 0.7 to 1.2 s on, against the struck
			// note's own level while it sounded (0.05 to 0.3 s)
			struct T { int held, struck; };
			for (T c : {T{48, 60}, T{48, 67}, T{48, 61}, T{36, 60}, T{60, 48}, T{-1, 60}}) {
				Piano q = pn;
				if (c.held >= 0) q.silentOn(c.held); else q.setPedal(true);
				q.noteOn(c.struck, 100);
				double on = 0, left = 0;
				float l, r;
				std::vector<float> tail;
				for (int i = 0; i < 57600; i++) {
					if (i == 14400) q.noteOff(c.struck);
					q.process(l, r);
					if (i >= 2400 && i < 14400) on += l * l / 12000.0;
					if (i >= 33600) { left += l * l / 24000.0; tail.push_back(l); }
				}
				// the strongest frequency left
				double best = 0, bf = 0;
				for (double f = 50; f < 3000; f *= 1.002) {
					double a = 0, b = 0;
					for (size_t i = 0; i < tail.size(); i++) { a += tail[i] * std::cos(2 * M_PI * f * i / kFs); b += tail[i] * std::sin(2 * M_PI * f * i / kFs); }
					if (a * a + b * b > best) { best = a * a + b * b; bf = f; }
				}
				if (c.held >= 0) std::printf("key %d held silently, %d struck and released: %.0f dB under the struck note, strongest at %.0f Hz\n", c.held, c.struck, 10 * std::log10(on / (left + 1e-30)), bf);
				else std::printf("pedal down, %d struck and released: %.0f dB under the struck note, strongest at %.0f Hz, %d free keys ringing\n", c.struck, 10 * std::log10(on / (left + 1e-30)), bf, q.symp.live());
			}
			return 0;
		}
		// a phrase: a scale up two octaves, then chords with the pedal
		struct Ev { double t; int key; double vel; };  // vel 0 = release, key -1 = pedal (vel = on)
		std::vector<Ev> ev;
		double t = 0.2;
		if (sub == "release") {
			// one note held for a second and let go: for the dampers
			int key = std::atoi(arg(argc, argv, "--key", "60"));
			ev.push_back({0.0, key, std::atof(arg(argc, argv, "--vel", "90"))});
			ev.push_back({1.0, key, 0});
			t = 3;
			sub = "played";
		}
		if (sub == "midi") {
			// a standard MIDI file (format 0 or 1, ticks per quarter): notes and the sustain pedal
			FILE* f = std::fopen(argc > 3 ? argv[3] : "", "rb");
			if (!f) { std::fprintf(stderr, "usage: fides_probe piano midi <file.mid> --out <file.wav>\n"); return 1; }
			std::vector<unsigned char> d;
			for (int c; (c = std::fgetc(f)) != EOF;) d.push_back((unsigned char)c);
			std::fclose(f);
			auto be = [&](size_t at, int n) { unsigned v = 0; for (int i = 0; i < n; i++) v = (v << 8) | d[at + i]; return v; };
			if (d.size() < 14 || std::memcmp(d.data(), "MThd", 4)) { std::fprintf(stderr, "not a MIDI file\n"); return 1; }
			const int div = (int)be(12, 2);
			struct Raw { long tick; int kind, a, b; };  // kind 0 note, 1 pedal, 2 tempo (a = us per quarter)
			std::vector<Raw> raw;
			size_t at = 8 + be(4, 4);
			while (at + 8 <= d.size()) {
				const size_t len = be(at + 4, 4), end = at + 8 + len;
				if (!std::memcmp(&d[at], "MTrk", 4)) {
					size_t q = at + 8;
					long tick = 0;
					int status = 0;
					auto var = [&]() { unsigned v = 0; while (q < end) { unsigned char c = d[q++]; v = (v << 7) | (c & 0x7f); if (!(c & 0x80)) break; } return v; };
					while (q < end) {
						tick += var();
						if (d[q] & 0x80) status = d[q++];
						if (status == 0xff) {
							int type = d[q++];
							unsigned n = var();
							if (type == 0x51 && n == 3) raw.push_back({tick, 2, (int)be(q, 3), 0});
							q += n;
						} else if (status == 0xf0 || status == 0xf7) {
							q += var();
						} else {
							const int hi = status & 0xf0, a1 = d[q++];
							const int b1 = (hi == 0xc0 || hi == 0xd0) ? 0 : d[q++];
							if (hi == 0x90) raw.push_back({tick, 0, a1, b1});
							else if (hi == 0x80) raw.push_back({tick, 0, a1, 0});
							else if (hi == 0xb0 && a1 == 64) raw.push_back({tick, 1, b1 >= 64, 0});
						}
					}
				}
				at = end;
			}
			std::stable_sort(raw.begin(), raw.end(), [](const Raw& x, const Raw& y) { return x.tick < y.tick; });
			double sec = 0.2, usq = 500000;
			long last = 0;
			for (const Raw& r : raw) {
				sec += (r.tick - last) * usq / div * 1e-6;
				last = r.tick;
				if (r.kind == 2) usq = r.a;
				else if (r.kind == 1) ev.push_back({sec, -1, (double)r.a});
				else ev.push_back({sec, r.a, (double)r.b});
			}
			double maxS = std::atof(arg(argc, argv, "--seconds", "1e9"));
			t = std::min(sec + 4, maxS);
			sub = "played";
		}
		static const int scale[] = {0, 2, 4, 5, 7, 9, 11};
		if (sub == "played") {
		} else if (sub == "pedal") {
			// the pedal down throughout, three notes a second up and down the keyboard for half a minute
			ev.push_back({0.0, -1, 1});
			Rng rng(9);
			for (int i = 0; i < 90; i++) {
				int key = 36 + (int)(60 * rng.uni());
				ev.push_back({0.1 + i / 3.0, key, 60 + 50 * rng.uni()});
				ev.push_back({0.4 + i / 3.0, key, 0});
			}
			t = 30;
		} else if (sub == "cpu") {
			// ten notes held with the pedal, struck one after another
			ev.push_back({0.0, -1, 1});
			for (int i = 0; i < 10; i++) ev.push_back({0.1 + 0.05 * i, 36 + 5 * i, 100});
			t = 5;
		} else {
			for (int i = 0; i < 15; i++) {
				int key = 48 + 12 * (i / 7) + scale[i % 7];
				ev.push_back({t, key, 70.0 + 2 * i}); ev.push_back({t + 0.22, key, 0});
				t += 0.25;
			}
			t += 0.5;
			static const int chords[4][5] = {{36, 55, 60, 64, 72}, {41, 57, 60, 65, 72}, {43, 55, 59, 62, 74}, {36, 52, 55, 60, 72}};
			for (int c = 0; c < 4; c++) {
				ev.push_back({t - 0.02, -1, 0}); ev.push_back({t + 0.05, -1, 1});
				for (int j = 0; j < 5; j++) { ev.push_back({t + 0.012 * j, chords[c][j], j == 4 ? 95.0 : 75.0}); ev.push_back({t + 0.9, chords[c][j], 0}); }
				t += 1.2;
			}
			ev.push_back({t + 1.5, -1, 0});
			t += 3;
		}
		std::stable_sort(ev.begin(), ev.end(), [](const Ev& a, const Ev& b) { return a.t < b.t; });
		int len = (int)(t * kFs), maxAwake = 0;
		std::vector<float> l(len), r(len);
		size_t e = 0;
		auto t1 = std::chrono::steady_clock::now();
		double worst = 0, worstAt = 0;
		std::vector<double> blocks;
		for (int i = 0; i < len; i += 64) {
			auto b0 = std::chrono::steady_clock::now();
			for (int j = i; j < std::min(len, i + 64); j++) {
				while (e < ev.size() && ev[e].t * kFs <= j) {
					if (ev[e].key < 0) pn.setPedal(ev[e].vel > 0);
					else if (ev[e].vel > 0) pn.noteOn(ev[e].key, ev[e].vel);
					else pn.noteOff(ev[e].key);
					e++;
				}
				pn.process(l[j], r[j]);
			}
			double bt = std::chrono::duration<double>(std::chrono::steady_clock::now() - b0).count() / (64 / kFs);
			if (bt > worst) { worst = bt; worstAt = i / kFs; }
			blocks.push_back(bt);
			maxAwake = std::max(maxAwake, pn.awake());
			if (sub == "pedal" && i % (5 * 48000) < 64 && i > 0) std::printf("  at %2d s: %d keys awake, %d blocks of four partials\n", (int)(i / kFs), pn.awake(), pn.blocksAwake());
		}
		double el = std::chrono::duration<double>(std::chrono::steady_clock::now() - t1).count();
		std::sort(blocks.begin(), blocks.end());
		std::printf("%.1f s of sound in %.2f s: %.1f%% of a core; 64-sample blocks: 99.9th percentile %.0f%%, worst %.0f%% (at %.2f s); up to %d keys awake\n", t, el, 100 * el / t, 100 * blocks[(size_t)(0.999 * blocks.size())], 100 * worst, worstAt, maxAwake);
		const char* out = arg(argc, argv, "--out", "");
		if (out[0]) {
			// the engine's level is the single notes' (a forte note peaks near full
			// scale); played music needs room over that
			const float g = (float)std::pow(10.0, std::atof(arg(argc, argv, "--gain", "-24")) / 20);
			float pk = 0;
			for (int i = 0; i < len; i++) { l[i] *= g; r[i] *= g; pk = std::max(pk, std::max(std::fabs(l[i]), std::fabs(r[i]))); }
			std::printf("written at %s dB: peak %.1f dBFS\n", arg(argc, argv, "--gain", "-24"), 20 * std::log10(pk + 1e-20));
			writeWav(out, l, r, (int)kFs);
		}
		return 0;
	}
	if (cmd == "cpu") {
		// A forte strike, then: the cost of a sample with every partial awake
		// (the first 50 ms), and the mean over 1 and 5 s as partials go to sleep.
		_MM_SET_FLUSH_ZERO_MODE(_MM_FLUSH_ZERO_ON);
		_MM_SET_DENORMALS_ZERO_MODE(_MM_DENORMALS_ZERO_ON);
		double sum[3] = {0, 0, 0};
		for (int key : {28, 36, 48, 60, 72, 84, 96}) {
			KeyParams kp = gProfile.key(key);
			applyOverrides(kp);
			HammerResult h = strike(kp, hammerV(100), kFs);
			double us[3];
			int awake = 0;
			const double secs[3] = {0.05, 1, 5};
			float acc = 0;
			for (int t = 0; t < 3; t++) {
				int n = (int)(kFs * secs[t]), reps = t == 0 ? 40 : t == 1 ? 4 : 1;
				double best = 1e9;
				for (int r = 0; r < reps; r++) {
					ModalKey mk;
					mk.build(kp, kFs);
					mk.sleepRel = (float)gSleep;
					std::vector<float> bl(n), br(n);
					auto t0 = std::chrono::steady_clock::now();
					ring(mk, h.force, n, bl.data(), br.data());
					auto t1 = std::chrono::steady_clock::now();
					acc += bl[n / 2];
					best = std::min(best, std::chrono::duration<double, std::micro>(t1 - t0).count() / n);
					awake = mk.active * 4;
				}
				us[t] = best;
				sum[t] += best;
			}
			ModalKey mk;
			mk.build(kp, kFs);
			std::printf("key %3d  strings %d partials %3d (%3d awake at 5 s)  awake %.3f us/sample = %4.1f%%  "
			            "mean of 1 s %4.1f%%  of 5 s %4.1f%% of a core at 48k  (%g)\n",
			            key, mk.S, mk.P, std::min(awake, mk.P), us[0], us[0] * kFs / 1e4, us[1] * kFs / 1e4,
			            us[2] * kFs / 1e4, acc * 0);
		}
		std::printf("these seven keys together: awake %.1f%%, mean of 1 s %.1f%%, of 5 s %.1f%%\n",
		            sum[0] * kFs / 1e4, sum[1] * kFs / 1e4, sum[2] * kFs / 1e4);
		return 0;
	}
	std::fprintf(stderr, "unknown command %s\n", cmd.c_str());
	return 2;
}
