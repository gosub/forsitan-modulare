// fides spike probe: renders single notes to WAV and prints what can be
// measured about them. Drives the engine headers alone.
//
//   fides_probe render --key 60 --vel 90 [--dur 4] [--out f.wav] [--dry 0]
//   fides_probe suite <dir>        C2..C7 x velocities 30 60 90 120
//   fides_probe hammer             contact time and peak force across keys
//   fides_probe cpu                time per sample of one key, by register
//
// Second polarization: --polh (0 = off) --hloss --vh --hcents.
// Unison: --detc (cents) --dethz (per partial) --spread (strike), --sbscale.
// Longitudinal modes: --longq --longgain (0 = off) --longscale.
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
	for (int i = 0; i < len; i++) {
		float f = i < (int)n.ham.force.size() ? n.ham.force[i] : 0.f;
		n.bridge[i] = mk.process(f);
		bl[i] = mk.outL; br[i] = mk.outR;
	}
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
					auto t0 = std::chrono::steady_clock::now();
					for (int i = 0; i < n; i++) acc += mk.process(i < (int)h.force.size() ? h.force[i] : 0.f);
					auto t1 = std::chrono::steady_clock::now();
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
