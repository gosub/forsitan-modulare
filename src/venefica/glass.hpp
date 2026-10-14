// glass.hpp - venefica's scrying glass: which symbol it shows, and how a
// symbol's outline is filled. The symbols are in res/venefica/<family>.svgs,
// one SVG document a line (see tools/panels/gen_venefica_symbols.py). Free of Rack so the probe can
// test it; the widget in src/venefica.cpp only draws what this decides.
//
// The family follows TIME, from the clean short end to the avalanche. The
// symbol within it is a hash of the state (tonic, tones, activation, decay,
// filter, absorb as they reach the engine), each quantised with hysteresis,
// so a setting keeps its symbol and a return to it brings it back. Each
// start of the ritus casts a new one for the same state. A change is shown
// at most every kDwell seconds, so a sweep does not flicker.

#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>

namespace venefica {
namespace glass {

// Geomancy, the I Ching and sigils traced on planetary magic squares were
// families once, drawn in code; the user's review dropped all three (the
// geomantic dots read as braille, the sigils were a few thin lines) and
// brought in the Theban and Enochian alphabets, then Agrippa's Behenian stars
// and the Icelandic staves. Order: the stars beside the heavens, the staves
// beside the runes.
enum Family { HEAVENS, STARS, ALCHEMY, RUNES, STAVES, THEBAN, ENOCHIAN, GOETIA, FAMILIES };

constexpr int kFamilySize[FAMILIES] = {23, 15, 114, 21, 23, 24, 22, 72};
constexpr const char* kFamilyDir[FAMILIES] = {"heavens", "stars", "alchemy", "runes", "staves", "theban",
                                              "enochian", "goetia"};
constexpr const char* kFamilyName[FAMILIES] = {"the heavens", "the Behenian stars", "alchemy", "runes",
                                               "the Icelandic staves", "Theban", "Enochian", "the Goetia"};

// Where on TIME's travel (0 CCW, short .. 1 CW, long) each family ends: the
// heavens at the clean short end, the Behenian stars, alchemy, runes round
// the default (0.5 sits in the middle of them, not on an edge, where the
// glass would show one family or the next by the way it was reached), the
// staves, Theban, Enochian, and the Goetia in the avalanche (from near 3:00,
// 0.84).
constexpr float kFamilyTo[FAMILIES] = {0.16f, 0.29f, 0.42f, 0.57f, 0.66f, 0.75f, 0.84f, 1.f};   // by Family

// After each change the glass holds for a while before it shows the next:
// kDwell at least, and up to kHoldOctaves doublings of it, drawn log-uniform
// each time (0.3 to 3 s, the median 0.95 s). So it sometimes moves along
// with the sound and sometimes stays put. A change wanted during a hold is
// not lost: when the hold ends, the glass shows whatever is wanted then.
constexpr float kDwell = 0.3f;          // seconds between changes, at least
constexpr float kHoldOctaves = 3.321928f;   // log2(10): up to 3 s
constexpr float kHysteresis = 0.25f;    // of a bin, each way
constexpr int kStateDims = 6;
constexpr int kStateBins[kStateDims] = {12, 6, 4, 6, 6, 4};   // tonic, tones, act, decay, filter, absorb

// TIME's family, kept until TIME is kFamilyHyst past the family's edge.
constexpr float kFamilyHyst = 0.02f;
struct FamilyQuantiser {
    int family = -1;
    static int of(float t) {
        for (int f = 0; f < FAMILIES; f++)
            if (t <= kFamilyTo[f]) return f;
        return FAMILIES - 1;
    }
    int update(float t) {
        int f = of(t);
        if (family < 0 || f == family) family = f;
        else {
            float lo = family > 0 ? kFamilyTo[family - 1] : -1.f;
            float hi = family < FAMILIES - 1 ? kFamilyTo[family] : 2.f;
            if (t <= lo - kFamilyHyst || t > hi + kFamilyHyst) family = f;
        }
        return family;
    }
};

// A value's bin, kept until the value is a quarter of a bin past its edge.
struct Quantiser {
    int bin = -1;
    int update(float x, int bins) {
        x = std::fmin(std::fmax(x, 0.f), 1.f) * bins;
        int b = std::min(bins - 1, (int)x);
        if (bin < 0) bin = b;
        else if (x < bin - kHysteresis || x > bin + 1 + kHysteresis) bin = b;
        return bin;
    }
};

inline uint32_t mix(uint32_t h, uint32_t v) {
    h ^= v + 0x9e3779b9u + (h << 6) + (h >> 2);
    h ^= h >> 16;
    h *= 0x7feb352du;
    h ^= h >> 15;
    return h;
}

// What the glass shows: a family, and an index in it (for a sigil, a seed).
struct Symbol {
    int family = HEAVENS;
    uint32_t index = 0;
    bool operator==(const Symbol& o) const { return family == o.family && index == o.index; }
    bool operator!=(const Symbol& o) const { return !(*this == o); }
};

struct Chooser {
    FamilyQuantiser fam;
    Quantiser dims[kStateDims];
    uint32_t casts = 0;
    uint32_t key = 0;                   // the state's hash, before the casts
    Symbol shown, wanted;
    float sinceChange = 1e9f;
    float hold = kDwell;                // this hold's length, drawn at each change
    uint32_t rng = 0x6c8e9cf5u;
    bool any = false;

    float nextHold() {
        rng ^= rng << 13;
        rng ^= rng >> 17;
        rng ^= rng << 5;
        float u = (rng >> 8) * (1.f / 16777216.f);
        return kDwell * std::exp2(kHoldOctaves * u);
    }

    // `time` and `dims` on their knobs' 0..1 travel. Returns true when the
    // shown symbol changed.
    bool update(float time, const float dims_[kStateDims], bool cast, float dt) {
        int f = fam.update(time);
        uint32_t h = mix(0x51ed270bu, (uint32_t)f);
        for (int k = 0; k < kStateDims; k++) h = mix(h, (uint32_t)dims[k].update(dims_[k], kStateBins[k]));
        // a cast lasts until the state moves: a new state starts from its own
        // symbol, so returning to a setting brings that symbol back
        if (h != key) {
            key = h;
            casts = 0;
        }
        if (cast) casts++;
        h = mix(h, casts);
        wanted.family = f;
        wanted.index = h % (uint32_t)kFamilySize[f];
        sinceChange += dt;
        if (!any || (wanted != shown && sinceChange >= hold)) {
            shown = wanted;
            sinceChange = 0.f;
            hold = nextHold();
            any = true;
            return true;
        }
        return false;
    }
};

// ---------------------------------------------------------------- outlines

struct Point {
    float x, y;
};

// An outline from an SVG, as cubic Bezier paths (x0 y0, then c1 c2 p per
// segment, nanosvg's layout), with each path marked solid or hole by how many
// of the others enclose it: an odd count is a hole. Rack's own svgDraw finds
// holes by counting crossings on a short segment it does not bound on the
// other path's side, and on the seals' concentric rings the count comes out
// wrong and the glass fills solid; this is the even-odd rule done properly.
struct Outline {
    std::vector<std::vector<float>> paths;
    std::vector<bool> hole;
};

// A path's points as a polygon: each Bezier sampled at a few steps.
inline std::vector<Point> polygon(const std::vector<float>& p, int steps = 6) {
    std::vector<Point> out;
    if (p.size() < 2) return out;
    out.push_back({p[0], p[1]});
    for (size_t i = 2; i + 5 < p.size(); i += 6) {
        float x0 = p[i - 2], y0 = p[i - 1];
        for (int k = 1; k <= steps; k++) {
            float t = float(k) / steps, u = 1.f - t;
            float a = u * u * u, b = 3.f * u * u * t, c = 3.f * u * t * t, d = t * t * t;
            out.push_back({a * x0 + b * p[i] + c * p[i + 2] + d * p[i + 4],
                           a * y0 + b * p[i + 1] + c * p[i + 3] + d * p[i + 5]});
        }
    }
    return out;
}

inline bool inside(const std::vector<Point>& poly, Point q) {
    bool in = false;
    for (size_t i = 0, j = poly.size() - 1; i < poly.size(); j = i++) {
        const Point& a = poly[i];
        const Point& b = poly[j];
        if ((a.y > q.y) != (b.y > q.y) && q.x < (b.x - a.x) * (q.y - a.y) / (b.y - a.y) + a.x) in = !in;
    }
    return in;
}

inline void markHoles(Outline& o) {
    std::vector<std::vector<Point>> polys;
    for (const auto& p : o.paths) polys.push_back(polygon(p));
    o.hole.assign(o.paths.size(), false);
    for (size_t i = 0; i < polys.size(); i++) {
        if (polys[i].empty()) continue;
        // a point just inside the path's first segment, not on any outline
        Point q = polys[i].size() > 1 ? Point{0.5f * (polys[i][0].x + polys[i][1].x),
                                              0.5f * (polys[i][0].y + polys[i][1].y)}
                                      : polys[i][0];
        int depth = 0;
        for (size_t j = 0; j < polys.size(); j++)
            if (j != i && polys[j].size() > 2 && inside(polys[j], q)) depth++;
        o.hole[i] = depth % 2 == 1;
    }
}

}  // namespace glass
}  // namespace venefica
