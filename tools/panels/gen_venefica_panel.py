#!/usr/bin/env python3
"""Generate res/venefica.svg: the standard panel, an engraved hexagram, the
output arcs, and every label bent around what it names.

The panel editor draws the title and the logo from the @layout block in
src/venefica.cpp, which holds positions only. This script adds, from the
back forward:

  - the engraving, a few steps off the background so it never reads as a
    label: a circle through the six stages' knobs and the hexagram on it
    (Solomon's seal, the figure the Goetia's circle is drawn around), and a
    spoke from the glass out to each stage's jack
  - the glass's rim; the glass itself is drawn in code (VeneficaGlass) at
    the centre and radius named below, which src/venefica.cpp shares
  - the two output badges, white like the house badges, each a triangle
    round one jack over two, straight sides and its corners a little
    rounded, the names under the jacks
  - every other label, curved around its knob or jack at the angle LABELS
    gives, upright: over the top of an element the letters stand outward,
    under it they hang inward, so both read left to right
  - the circle of invoca's satellites, and its name over them

Every glyph is its own <path>: Rack's svgDraw guesses holes by counting
crossings against the other paths of a shape, and one glyph per shape keeps
the guess inside the glyph. The labels are not in the @layout block, so
panel_audit cannot see them; check() below measures them against every
element and the glass instead, and fails the run if one is too close.

Usage (from the repo root, with the fonttools venv the editor uses):
    ~/dl/audio/fonttools-venv/bin/python tools/panels/gen_venefica_panel.py
The panel editor runs it on Save (`svg=` on the @layout line).
"""

import importlib.util
import math
import os
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
CPP = os.path.join(ROOT, 'src', 'venefica.cpp')
SVG = os.path.join(ROOT, 'res', 'venefica.svg')

GLASS = (66.04, 52.0, 16.0)       # src/venefica.cpp's kGlassX, kGlassY, kGlassR
STAGES = ['SOL_PARAM', 'ESSENTIA_PARAM', 'SOLVE_PARAM', 'CIRCULATIO_PARAM', 'SEPARATIO_PARAM', 'TERRA_PARAM']
JACKS = ['MERCURIUS_INPUT', 'ESSENTIA_INPUT', 'SOLVE_INPUT', 'CIRCULATIO_INPUT', 'SEPARATIO_INPUT', 'TERRA_INPUT']

ENGRAVE = '#2c2c2c'
SPOKE = '#262626'
RIM = '#5a4c10'
INK = '#e5e5e5'                   # labels on the panel
ON_BADGE = '#1a1a1a'              # labels on the badges
BADGE = '#e4e4e4'                 # the house badge
ACCENT = '#ffd500'
CAP = 2.2                         # cap height, mm
GAP = 1.2                         # from an element's edge to its label

# The output badges: a triangle round one jack over two. The apex stands
# TRI_UP over the top jack, the base TRI_DOWN under the lower jacks' row,
# TRI_HALF either side of the centre; the corners are rounded by TRI_CORNER.
# The lit jacks' LEDs sit on the line out from the triangle's centre, so
# the badge is wide enough for an LED beside a lower jack.
OUTPUTS = [['ANIMA_OUTPUT', 'RITUS_OUTPUT', 'UMBRA_OUTPUT'], ['VOX_OUTPUT', 'AURA_OUTPUT', 'OMEN_OUTPUT']]
OUTPUT_NAMES = {'ANIMA_OUTPUT': 'anima', 'UMBRA_OUTPUT': 'umbra', 'RITUS_OUTPUT': 'ritus',
                'VOX_OUTPUT': 'vox', 'AURA_OUTPUT': 'aura', 'OMEN_OUTPUT': 'omen'}
TRI_UP, TRI_DOWN, TRI_HALF = 12.0, 9.5, 21.0
TRI_CORNER = 3.0
LABEL_DROP = 7.5                  # a jack's label baseline under its centre

# Labels curved around an element: id -> (text, centre angle in degrees,
# y down, 0 = right, 270 = up[, cap height]). "circulatio" is the one long
# word with a trimpot on one side and a jack on the other: at 2.2 mm it
# reaches one or the other wherever it is centred.
LABELS = {
    'SOL_PARAM': ('sol', 270),
    'ESSENTIA_PARAM': ('essentia', 330),
    'SOLVE_PARAM': ('solve', 210),
    'CIRCULATIO_PARAM': ('circulatio', 265, 2.0),
    'SEPARATIO_PARAM': ('separatio', 330),
    'TERRA_PARAM': ('terra', 210),
    'FLUXUS_PARAM': ('fluxus', 270),
    'LUNA_PARAM': ('luna', 270),
    'MORA_PARAM': ('mora', 270),
    'DAEMON_PARAM': ('daemon', 270),
    'IGNIS_PARAM': ('ignis', 90),
    'CONIUNCTIO_PARAM': ('coniunctio', 90),
    'SCALA_INPUT': ('scala', 90),
    'PRIMA_INPUT': ('prima', 90),
}
INVOCA = ('INVOCA_PARAM', 'invoca', 270, 10.0 + 4.01)   # around the whole circle of satellites


def radius_of(e):
    from_layout = e.get('radius', 0.0)
    return {'Trimpot': 3.03, 'PJ301MPort': 4.01, 'RoundBlackKnob': 4.8,
            'RoundBigBlackKnob': 7.62, 'VCVLightBezel': 3.6}.get(e['cpp_type'], from_layout)


class Font:
    def __init__(self, pe):
        from fontTools.ttLib import TTFont
        self.font = TTFont(pe._find_font())
        self.glyphs = self.font.getGlyphSet()
        self.cap = self.font['OS/2'].sCapHeight
        self.cmap = self.font.getBestCmap()

    def glyph(self, ch):
        return self.glyphs.get(self.cmap.get(ord(ch), ch), self.glyphs.get('.notdef'))

    def width(self, ch, sz=CAP):
        return self.glyph(ch).width * sz / self.cap

    def path(self, ch, m):
        """The glyph through the affine map m = (a, b, c, d, e, f), font units."""
        from fontTools.pens.svgPathPen import SVGPathPen
        from fontTools.pens.transformPen import TransformPen
        pen = SVGPathPen(self.glyphs)
        self.glyph(ch).draw(TransformPen(pen, m))
        return pen.getCommands()


def arc_text(font, text, cx, cy, r, phi, colour, sz=CAP, upright=None):
    """`text` around (cx, cy), its inner edge at r, centred on angle phi.

    Over the top (phi in the upper half) the letters stand outward and read
    with increasing angle; underneath they hang inward and read with
    decreasing angle, so either way they read left to right. Returns the
    paths and, for check(), each glyph's corners.
    """
    if upright is None:
        upright = math.sin(math.radians(phi)) < 0      # the upper half, y down
    total = sum(font.width(c, sz) for c in text)
    base = r if upright else r + sz                   # the baseline's radius
    s = sz / font.cap
    paths, boxes = [], []
    pos = -total / 2
    for ch in text:
        w = font.width(ch, sz)
        mid = pos + w / 2
        th = math.radians(phi) + (mid / base if upright else -mid / base)
        ux, uy = math.cos(th), math.sin(th)            # outward
        if upright:
            tx, ty = -uy, ux                           # increasing angle
            vx, vy = ux, uy                            # the glyph's up
        else:
            tx, ty = uy, -ux                           # decreasing angle
            vx, vy = -ux, -uy
        ox, oy = cx + base * ux - tx * w / 2, cy + base * uy - ty * w / 2
        # font units: x along t, y along v; the SVG's y is down, so v as is
        d = font.path(ch, (s * tx, s * ty, s * vx, s * vy, ox, oy))
        if d:
            paths.append(f'<path d="{d}" fill="{colour}"/>')
        for gx, gy in ((0, 0), (w, 0), (0, sz), (w, sz), (w / 2, sz / 2)):
            boxes.append((ox + tx * gx + vx * gy, oy + ty * gx + vy * gy))
        pos += w
    return paths, boxes


def line(points, colour, width, closed=False):
    d = 'M' + ' L'.join(f'{x:.2f} {y:.2f}' for x, y in points) + (' Z' if closed else '')
    return (f'<path d="{d}" fill="none" stroke="{colour}" stroke-width="{width}" '
            f'stroke-linejoin="round" stroke-linecap="round"/>')


def circle(x, y, r, colour, width):
    return f'<circle cx="{x:.2f}" cy="{y:.2f}" r="{r:.2f}" fill="none" stroke="{colour}" stroke-width="{width}"/>'


def polar(r, a):
    gx, gy, _ = GLASS
    t = math.radians(a)
    return gx + r * math.cos(t), gy + r * math.sin(t)


def triangle(ids, pos):
    """The badge's corners, before rounding: apex, base left, base right."""
    top, low = pos[ids[0]], pos[ids[1]]
    x0 = top['x']
    return [(x0, top['y'] - TRI_UP), (x0 - TRI_HALF, low['y'] + TRI_DOWN), (x0 + TRI_HALF, low['y'] + TRI_DOWN)]


def badge_shape(ids, pos):
    """The triangle shrunk by the corner radius, as (svg path, polygon): the
    path is filled and stroked at twice the corner radius with round joins,
    which rounds the corners and gives back the size."""
    corners = triangle(ids, pos)
    cx = sum(c[0] for c in corners) / 3
    cy = sum(c[1] for c in corners) / 3
    # each side moved in by the corner radius, and the new corners where the
    # moved sides meet: stroking that at twice the radius puts the sides back
    # where they were and rounds only the corners
    lines = []
    for i in range(3):
        (x1, y1), (x2, y2) = corners[i], corners[(i + 1) % 3]
        L = math.hypot(x2 - x1, y2 - y1)
        nx, ny = -(y2 - y1) / L, (x2 - x1) / L
        if (cx - x1) * nx + (cy - y1) * ny < 0:
            nx, ny = -nx, -ny
        lines.append(((x1 + nx * TRI_CORNER, y1 + ny * TRI_CORNER), (x2 - x1, y2 - y1)))
    inner = []
    for i in range(3):
        (p, u), (q, v) = lines[i - 1], lines[i]
        den = u[0] * v[1] - u[1] * v[0]
        t = ((q[0] - p[0]) * v[1] - (q[1] - p[1]) * v[0]) / den
        inner.append((p[0] + u[0] * t, p[1] + u[1] * t))
    d = 'M' + ' L'.join(f'{x:.3f} {y:.3f}' for x, y in inner) + ' Z'
    poly = []
    for i in range(3):
        p, q = inner[i], inner[(i + 1) % 3]
        poly += [(p[0] + (q[0] - p[0]) * k / 16, p[1] + (q[1] - p[1]) * k / 16) for k in range(16)]
    svg = (f'<path d="{d}" fill="{BADGE}" stroke="{BADGE}" stroke-width="{2 * TRI_CORNER}" '
           f'stroke-linejoin="round"/>')
    return svg, poly


def flat_text(font, text, x, baseline, colour, sz=CAP):
    """`text` centred on x, straight; the same paths and corners as arc_text."""
    total = sum(font.width(c, sz) for c in text)
    s = sz / font.cap
    paths, boxes = [], []
    cur = x - total / 2
    for ch in text:
        w = font.width(ch, sz)
        d = font.path(ch, (s, 0, 0, -s, cur, baseline))
        if d:
            paths.append(f'<path d="{d}" fill="{colour}"/>')
        for gx, gy in ((0, 0), (w, 0), (0, -sz), (w, -sz), (w / 2, -sz / 2)):
            boxes.append((cur + gx, baseline + gy))
        cur += w
    return paths, boxes


def inside(poly, x, y):
    c = False
    for i in range(len(poly)):
        (x1, y1), (x2, y2) = poly[i], poly[i - 1]
        if (y1 > y) != (y2 > y) and x < (x2 - x1) * (y - y1) / (y2 - y1) + x1:
            c = not c
    return c


def to_poly(poly, x, y):
    best = 1e9
    for i in range(len(poly)):
        (x1, y1), (x2, y2) = poly[i], poly[i - 1]
        dx, dy = x2 - x1, y2 - y1
        t = max(0.0, min(1.0, ((x - x1) * dx + (y - y1) * dy) / max(1e-9, dx * dx + dy * dy)))
        best = min(best, math.hypot(x - x1 - t * dx, y - y1 - t * dy))
    return best


def art(layout, font):
    W, H = layout['panel_w'], layout['panel_h']
    pos = {e['id']: e for e in layout['elements']}
    gx, gy, gr = GLASS
    back, front, boxes = [], [], []

    knobs = [(pos[k]['x'], pos[k]['y']) for k in STAGES]
    rk = sum(math.hypot(x - gx, y - gy) for x, y in knobs) / len(knobs)
    back.append(circle(gx, gy, rk, ENGRAVE, 0.35))
    back.append(line(knobs[0::2], ENGRAVE, 0.35, closed=True))
    back.append(line(knobs[1::2], ENGRAVE, 0.35, closed=True))
    for j in JACKS:
        x, y = pos[j]['x'], pos[j]['y']
        d = math.hypot(x - gx, y - gy)
        ux, uy = (x - gx) / d, (y - gy) / d
        back.append(line([(gx + ux * (gr + 1.0), gy + uy * (gr + 1.0)), (x, y)], SPOKE, 0.5))
    back.append(circle(gx, gy, gr + 0.6, RIM, 0.8))

    # invoca's circle of satellites
    ie = pos[INVOCA[0]]
    back.append(circle(ie['x'], ie['y'], 10.0, ENGRAVE, 0.35))

    # the output badges and their names, under each jack
    for ids in OUTPUTS:
        svg, _ = badge_shape(ids, pos)
        back.append(svg)
        for eid in ids:
            e = pos[eid]
            p, b = flat_text(font, OUTPUT_NAMES[eid], e['x'], e['y'] + LABEL_DROP, ON_BADGE)
            front += p
            boxes.append((OUTPUT_NAMES[eid], b))

    # the labels around their elements
    for eid, spec in LABELS.items():
        text, phi = spec[0], spec[1]
        sz = spec[2] if len(spec) > 2 else CAP
        e = pos[eid]
        p, b = arc_text(font, text, e['x'], e['y'], radius_of(e) + GAP, phi, INK, sz=sz)
        front += p
        boxes.append((text, b))
    p, b = arc_text(font, INVOCA[1], ie['x'], ie['y'], INVOCA[3] + GAP, INVOCA[2], INK)
    front += p
    boxes.append((INVOCA[1], b))
    return back, front, boxes


def check(layout, boxes):
    """Each label's glyph corners against every element and the glass."""
    W, H = layout['panel_w'], layout['panel_h']
    gx, gy, gr = GLASS
    els = [e for e in layout['elements'] if e['kind'] not in ('label', 'box')]
    bad = 0
    for name, pts in boxes:
        for x, y in pts:
            if x < 0.3 or y < 0.3 or x > W - 0.3 or y > H - 0.3:
                print(f'  {name}: off the panel at ({x:.1f}, {y:.1f})')
                bad += 1
                break
        if math.hypot(sum(p[0] for p in pts) / len(pts) - gx, sum(p[1] for p in pts) / len(pts) - gy) < gr + 2:
            print(f'  {name}: on the glass')
            bad += 1
        for e in els:
            if e['kind'] == 'logo':
                near = any(abs(x - e['x']) < 6.25 + 1.0 and abs(y - e['y']) < 2.75 + 1.0 for x, y in pts)
            else:
                rr = 3.5 if e['kind'] == 'screw' else radius_of(e)
                near = any(math.hypot(x - e['x'], y - e['y']) < rr + 0.9 for x, y in pts)
            if near:
                print(f'  {name}: too close to {e["id"]}')
                bad += 1
    # the badges against everything that is not theirs, and inside the panel
    pos = {e['id']: e for e in layout['elements']}
    for ids in OUTPUTS:
        _, poly = badge_shape(ids, pos)
        lights = {'AURA_LIGHT', 'OMEN_LIGHT', 'VOX_LIGHT'}
        own = set(ids) | lights
        for e in els:
            if e['id'] in own:
                continue
            rr = 3.5 if e['kind'] == 'screw' else (6.25 if e['kind'] == 'logo' else radius_of(e))
            gap = -1.0 if inside(poly, e['x'], e['y']) else to_poly(poly, e['x'], e['y']) - TRI_CORNER
            if gap < rr + 1.0:
                print(f'  the badge of {ids[0]} is too close to {e["id"]}')
                bad += 1
        for eid in ids + [l for l in lights if l in pos]:
            e = pos[eid]
            if eid in lights and not inside(poly, e['x'], e['y']) and to_poly(poly, e['x'], e['y']) > TRI_CORNER + 3.0:
                continue                      # the other badge's light
            need = 4.01 + 1.0 if eid in ids else 1.0 + 0.5
            # the badge is the shrunk triangle grown back by the corner radius:
            # how far inside its edge the centre is
            d = to_poly(poly, e['x'], e['y'])
            margin = d + TRI_CORNER if inside(poly, e['x'], e['y']) else TRI_CORNER - d
            if margin < need:
                print(f'  {eid} is not well inside its badge')
                bad += 1
        for x, y in poly:
            if x - TRI_CORNER < 0.3 or y - TRI_CORNER < 0.3 or x + TRI_CORNER > W - 0.3 or y + TRI_CORNER > H - 0.3:
                print(f'  the badge of {ids[0]} leaves the panel')
                bad += 1
                break
    for i in range(len(boxes)):
        for j in range(i + 1, len(boxes)):
            a, b = boxes[i][1], boxes[j][1]
            if min(math.hypot(p[0] - q[0], p[1] - q[1]) for p in a for q in b) < 1.0:
                print(f'  {boxes[i][0]} and {boxes[j][0]} touch')
                bad += 1
    return bad


def main():
    spec = importlib.util.spec_from_file_location(
        'panel_editor', os.path.join(ROOT, 'tools', 'panel-editor', 'panel-editor.py'))
    pe = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(pe)
    layout = pe.parse_cpp(CPP)
    if not layout:
        print(f'no @layout block in {CPP}')
        return 1
    layout['svg_gen'] = None          # draw the standard panel, not this again
    if not pe.regen_svg(layout, SVG) and not os.path.exists(SVG):
        return 1
    font = Font(pe)
    back, front, boxes = art(layout, font)
    svg = open(SVG).read()
    bg = f'<rect width="{layout["panel_w"]:g}" height="{layout["panel_h"]:g}" fill="#1a1a1a"/>'
    if bg not in svg or '</svg>' not in svg:
        print('background rect not found')
        return 1
    svg = svg.replace(bg, bg + '\n  <g id="engraving">\n    ' + '\n    '.join(back) + '\n  </g>', 1)
    svg = svg.replace('</svg>', '  <g id="labels">\n    ' + '\n    '.join(front) + '\n  </g>\n</svg>')
    with open(SVG, 'w') as f:
        f.write(svg)
    bad = check(layout, boxes)
    print(f'wrote {os.path.relpath(SVG, ROOT)}: {bad} label issue(s)')
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
