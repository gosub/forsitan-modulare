// glass.hpp - venefica's scrying glass: which symbol it shows, and the three
// families it draws itself (geomancy, the I Ching, sigils on a magic square).
// The other four are SVG files under res/venefica/ (see
// tools/panels/gen_venefica_symbols.py). Free of Rack so the probe can test
// it; the widget in src/venefica.cpp only draws what this decides.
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

enum Family { HEAVENS, ALCHEMY, RUNES, GEOMANCY, ICHING, SIGIL, GOETIA, FAMILIES };

constexpr int kFamilySize[FAMILIES] = {23, 116, 24, 16, 64, 0, 72};   // 0: any
constexpr const char* kFamilyDir[FAMILIES] = {"heavens", "alchemy", "runes", nullptr, nullptr, nullptr, "goetia"};
constexpr const char* kFamilyName[FAMILIES] = {"the heavens", "alchemy", "runes", "geomancy",
                                               "the I Ching", "a sigil", "the Goetia"};

constexpr float kDwell = 0.15f;         // seconds between changes, at least
constexpr float kHysteresis = 0.25f;    // of a bin, each way
constexpr int kStateDims = 6;
constexpr int kStateBins[kStateDims] = {12, 6, 4, 6, 6, 4};   // tonic, tones, act, decay, filter, absorb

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
    Quantiser fam, dims[kStateDims];
    uint32_t casts = 0;
    uint32_t key = 0;                   // the state's hash, before the casts
    Symbol shown, wanted;
    float sinceChange = 1e9f;
    bool any = false;

    // `time` and `dims` on their knobs' 0..1 travel. Returns true when the
    // shown symbol changed.
    bool update(float time, const float dims_[kStateDims], bool cast, float dt) {
        int f = FAMILIES - 1 - fam.update(time, FAMILIES);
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
        wanted.index = kFamilySize[f] ? h % (uint32_t)kFamilySize[f] : h;
        sinceChange += dt;
        if (!any || (wanted != shown && sinceChange >= kDwell)) {
            shown = wanted;
            sinceChange = 0.f;
            any = true;
            return true;
        }
        return false;
    }
};

// ---------------------------------------------------------------- drawings

struct Point {
    float x, y;
};

// What the code-drawn families are made of, in a unit glass: -1..1 both
// ways, y down. Lines are stroked, dots filled, bars filled rectangles.
struct Drawing {
    std::vector<std::vector<Point>> lines;
    std::vector<Point> dots;
    float dotRadius = 0.f;
    struct Bar { float x0, y0, x1, y1; };
    std::vector<Bar> bars;
    std::vector<Point> rings;           // small open circles (a sigil's start)
    float ringRadius = 0.f;
};

// A geomantic figure: four rows, each one dot (odd) or two (even), read
// from the top: bit k of the index is row k.
inline Drawing geomancy(uint32_t index) {
    Drawing d;
    d.dotRadius = 0.1f;
    for (int row = 0; row < 4; row++) {
        float y = -0.6f + 0.4f * row;
        if ((index >> row) & 1u) {
            d.dots.push_back({0.f, y});
        } else {
            d.dots.push_back({-0.24f, y});
            d.dots.push_back({0.24f, y});
        }
    }
    return d;
}

// A hexagram: six lines read from the bottom, bit k whole (1) or broken (0).
inline Drawing iching(uint32_t index) {
    Drawing d;
    const float w = 0.56f, gap = 0.1f, h = 0.05f;
    for (int line = 0; line < 6; line++) {
        float y = 0.55f - 0.22f * line;
        if ((index >> line) & 1u) {
            d.bars.push_back({-w, y - h, w, y + h});
        } else {
            d.bars.push_back({-w, y - h, -gap, y + h});
            d.bars.push_back({gap, y - h, w, y + h});
        }
    }
    return d;
}

// A magic square of order n (3..9): every row, column and both diagonals sum
// to n (n^2 + 1) / 2. The standard constructions: the Siamese method for odd
// orders, the complement rule for orders divisible by four, Strachey's for
// six. They are not Agrippa's own tables, but they are the same squares up
// to symmetry for 3 and equally magic for the rest.
inline std::vector<int> magicSquare(int n) {
    std::vector<int> m(n * n, 0);
    if (n % 2 == 1) {
        int i = 0, j = n / 2;
        for (int v = 1; v <= n * n; v++) {
            m[i * n + j] = v;
            int ni = (i - 1 + n) % n, nj = (j + 1) % n;
            if (m[ni * n + nj]) {
                ni = (i + 1) % n;
                nj = j;
            }
            i = ni;
            j = nj;
        }
    } else if (n % 4 == 0) {
        for (int i = 0; i < n; i++)
            for (int j = 0; j < n; j++) {
                int v = i * n + j + 1;
                bool flip = (i % 4 == j % 4) || ((i % 4) + (j % 4) == 3);
                m[i * n + j] = flip ? n * n + 1 - v : v;
            }
    } else {
        // Strachey: four odd squares of order h, offset by 0, 2h^2, 3h^2, h^2
        int h = n / 2, k = (n - 2) / 4;
        std::vector<int> a = magicSquare(h);
        const int off[4] = {0, 2 * h * h, 3 * h * h, h * h};   // TL, TR, BL, BR
        for (int i = 0; i < h; i++)
            for (int j = 0; j < h; j++) {
                m[i * n + j] = a[i * h + j] + off[0];
                m[i * n + j + h] = a[i * h + j] + off[1];
                m[(i + h) * n + j] = a[i * h + j] + off[2];
                m[(i + h) * n + j + h] = a[i * h + j] + off[3];
            }
        for (int i = 0; i < h; i++) {
            // the left k columns trade between top and bottom, shifted one
            // to the right on the middle row
            for (int c = 0; c < k; c++) {
                int j = (i == h / 2) ? c + 1 : c;
                std::swap(m[i * n + j], m[(i + h) * n + j]);
            }
            // and the right k - 1 columns
            for (int c = 0; c < k - 1; c++) {
                int j = n - 1 - c;
                std::swap(m[i * n + j], m[(i + h) * n + j]);
            }
        }
    }
    return m;
}

// A sigil: a "name" of four to seven numbers, drawn from the seed, traced
// through their cells on the planetary square the seed picks (Saturn, 3x3,
// to the Moon, 9x9), a small circle at the start and a bar across the end.
inline Drawing sigil(uint32_t seed, int* order = nullptr) {
    Drawing d;
    uint32_t h = mix(seed, 0xa5a5a5a5u);
    int n = 3 + (int)(h % 7u);
    if (order) *order = n;
    std::vector<int> sq = magicSquare(n);
    std::vector<int> where(n * n + 1);
    for (int c = 0; c < n * n; c++) where[sq[c]] = c;
    int letters = 4 + (int)((h >> 8) % 4u);
    std::vector<Point> path;
    int prev = -1;
    for (int l = 0; l < letters; l++) {
        h = mix(h, (uint32_t)l);
        int v = 1 + (int)(h % (uint32_t)(n * n));
        if (v == prev) v = v % (n * n) + 1;
        prev = v;
        int c = where[v];
        float span = 1.2f, cell = span / n;
        path.push_back({-span / 2 + cell * (c % n + 0.5f), -span / 2 + cell * (c / n + 0.5f)});
    }
    d.lines.push_back(path);
    d.ringRadius = 0.06f;
    d.rings.push_back(path.front());
    // the bar: across the last segment, at its end
    Point a = path[path.size() - 2], b = path.back();
    float dx = b.x - a.x, dy = b.y - a.y, len = std::sqrt(dx * dx + dy * dy);
    if (len < 1e-6f) {
        dx = 1.f;
        dy = 0.f;
        len = 1.f;
    }
    float px = -dy / len * 0.1f, py = dx / len * 0.1f;
    d.lines.push_back({{b.x - px, b.y - py}, {b.x + px, b.y + py}});
    return d;
}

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

inline Drawing draw(const Symbol& s) {
    switch (s.family) {
        case GEOMANCY: return geomancy(s.index);
        case ICHING: return iching(s.index);
        case SIGIL: return sigil(s.index);
        default: return Drawing();
    }
}

}  // namespace glass
}  // namespace venefica
