#!/usr/bin/env python3
"""Generate res/adest.svg: the standard panel over an alchemical tree.

The panel editor draws the title, the labels, the badges and the logo from
the @layout block in src/adest.cpp. This script adds, behind all of them,
a plate in the manner of the tree on the title page of Basil Valentine's
Azoth (1659), the figure the patch's three questions are hung on:

  - the ouroboros of the Chrysopoea of Cleopatra at the foot, the
    reverberation that feeds on itself; its controls sit round it
  - a trunk growing out of it, the bus the eight voices share, and a branch
    for each of the six channels of "who is", drawn through the channel's
    controls so they hang on it: the RnD trimpot and the CV jack along it,
    the VaR knob on a star at its tip
  - each star carries its planet's sign beside the channel's name: a the
    Moon, p Mercury, >rm Venus, >fm Mars, m> Jupiter, del Saturn (the
    planet of time, for the delay)
  - the Azoth's own sun and moon, traced, either side of the crown
  - the input's two jacks as roots reaching the trunk's foot, where MIX is
  - a scroll behind the title, leaves along the branches, a few sparks in
    the sky

The three figures are traced once by tools/panels/trace_plate.py
(adest_sun, adest_moon, adest_ouroboros) into tools/panels/adest_*.svg;
this script only reads them. The planets' signs are Noto Sans Symbols
outlines (OFL), read from res/venefica/heavens.svgs.

Everything is filled or stroked paths in absolute panel millimetres, a few
steps off the background so the plate never reads as a label. The art is
kept off the controls and the labels where it is not meant to sit under
them (leaves, sparks, signs), and check() measures the signs against every
element.

Usage (from the repo root, with the fonttools venv the editor uses):
    ~/dl/audio/fonttools-venv/bin/python tools/panels/gen_adest_panel.py
The panel editor runs it on Save (`svg=` on the @layout line).
"""

import importlib.util
import math
import os
import re
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
CPP = os.path.join(ROOT, 'src', 'adest.cpp')
SVG = os.path.join(ROOT, 'res', 'adest.svg')
FIG = os.path.join(ROOT, 'tools', 'panels', 'adest_{}.svg')
HEAVENS = os.path.join(ROOT, 'res', 'venefica', 'heavens.svgs')

INK = '#4a4029'          # the engraving
SHADE = '#3a3322'        # hatching, the second line of a stroke
PAPER = '#221f17'        # inside a star or the scroll, a step off #1a1a1a
SIGN = '#9a8650'         # the planets' signs

# The figures: centre and height in mm. The ouroboros is mirrored so its
# head is on the right, where the trunk leaves it.
SUN = (9.45, 15.5, 14.0)
MOON = (80.55, 28.0, 14.0)
OUROBOROS = (45.72, 100.0, 33.0)

# The trunk, bottom to top; the branches leave it at the height nearest
# their innermost control.
TRUNK = [(45.72, 85.0), (44.91, 72.0), (46.35, 56.0), (45.18, 40.0), (46.08, 27.0), (45.72, 19.0)]
CROWN = (45.72, 12.0, 2.7)  # the star over the tree: centre, radius
BOW = 1.6              # mm a branch sags between two controls

# Each channel: its three controls, its label and its planet's line in
# heavens.svgs (12 Sun, 13 Moon, 14 Mercury, 15 Venus, 17 Mars, 18 Jupiter,
# 19 Saturn).
CHANNELS = [
    ('A', 13), ('P', 14), ('RM', 15), ('FM', 17), ('M', 18), ('DEL', 19),
]
SIGN_MM = 3.4            # the sign's height
SIGN_GAP = 0.9           # between the label's end and the sign

STAR_OUT, STAR_IN, STAR_POINTS = 8.2, 5.6, 8


def load_figure(name):
    """The traced figure's path strings and the box of its points."""
    paths = re.findall(r'<path d="([^"]+)"', open(FIG.format(name)).read())
    xs, ys = [], []
    for d in paths:
        nums = [float(v) for v in re.findall(r'-?\d+\.?\d*', d)]
        xs += nums[0::2]
        ys += nums[1::2]
    return paths, (min(xs), min(ys), max(xs), max(ys))


def place(name, cx, cy, h, mirror=False):
    """The figure scaled to height h, centred on (cx, cy)."""
    paths, (x0, y0, x1, y1) = load_figure(name)
    s = h / (y1 - y0)
    mx, my = (x0 + x1) / 2, (y0 + y1) / 2

    def tf(m):
        x, y = float(m.group(1)), float(m.group(2))
        x = cx + ((mx - x) if mirror else (x - mx)) * s
        return f'{x:.2f} {cy + (y - my) * s:.2f}'
    out = [re.sub(r'(-?\d+\.?\d*) (-?\d+\.?\d*)', tf, d) for d in paths]
    return [f'<path d="{d}" fill="{INK}"/>' for d in out]


def catmull(points, steps=14):
    """A Catmull-Rom curve through the points, sampled."""
    p = [points[0]] + list(points) + [points[-1]]
    out = []
    for i in range(1, len(p) - 2):
        p0, p1, p2, p3 = p[i - 1], p[i], p[i + 1], p[i + 2]
        for k in range(steps):
            t = k / steps
            t2, t3 = t * t, t * t * t
            out.append(tuple(0.5 * ((2 * p1[j]) + (-p0[j] + p2[j]) * t
                                    + (2 * p0[j] - 5 * p1[j] + 4 * p2[j] - p3[j]) * t2
                                    + (-p0[j] + 3 * p1[j] - 3 * p2[j] + p3[j]) * t3)
                             for j in range(2)))
    out.append(points[-1])
    return out


def normals(pts):
    out = []
    for i in range(len(pts)):
        a, b = pts[max(0, i - 1)], pts[min(len(pts) - 1, i + 1)]
        dx, dy = b[0] - a[0], b[1] - a[1]
        L = math.hypot(dx, dy) or 1.0
        out.append((-dy / L, dx / L))
    return out


def tapered(pts, w0, w1, colour=INK):
    """A stroke along pts whose width runs from w0 to w1, as one filled shape."""
    ns = normals(pts)
    n = len(pts) - 1
    left, right = [], []
    for i, ((x, y), (nx, ny)) in enumerate(zip(pts, ns)):
        w = (w0 + (w1 - w0) * i / n) / 2
        left.append((x + nx * w, y + ny * w))
        right.append((x - nx * w, y - ny * w))
    poly = left + right[::-1]
    d = 'M' + ' L'.join(f'{x:.2f} {y:.2f}' for x, y in poly) + ' Z'
    return f'<path d="{d}" fill="{colour}"/>'


def polyline(pts, colour, width):
    d = 'M' + ' L'.join(f'{x:.2f} {y:.2f}' for x, y in pts)
    return (f'<path d="{d}" fill="none" stroke="{colour}" stroke-width="{width}" '
            f'stroke-linecap="round" stroke-linejoin="round"/>')


def shade(pts, w0, w1, side=1.0):
    """The engraver's second line: a thin stroke along one side of a branch."""
    ns = normals(pts)
    n = len(pts) - 1
    out = []
    for i, ((x, y), (nx, ny)) in enumerate(zip(pts, ns)):
        w = (w0 + (w1 - w0) * i / n) / 2 + 0.45
        out.append((x + side * nx * w, y + side * ny * w))
    return polyline(out, SHADE, 0.22)


def leaf(x, y, ang, length, width):
    """An almond leaf from (x, y) pointing along ang, with its midrib."""
    ux, uy = math.cos(ang), math.sin(ang)
    vx, vy = -uy, ux
    tx, ty = x + ux * length, y + uy * length
    c1 = (x + ux * length * 0.5 + vx * width, y + uy * length * 0.5 + vy * width)
    c2 = (x + ux * length * 0.5 - vx * width, y + uy * length * 0.5 - vy * width)
    d = (f'M{x:.2f} {y:.2f} Q{c1[0]:.2f} {c1[1]:.2f} {tx:.2f} {ty:.2f} '
         f'Q{c2[0]:.2f} {c2[1]:.2f} {x:.2f} {y:.2f} Z')
    rib = polyline([(x, y), (x + ux * length * 0.8, y + uy * length * 0.8)], PAPER, 0.18)
    return [f'<path d="{d}" fill="{INK}"/>', rib]


def star(x, y, r_out, r_in, n, rot):
    pts = []
    for k in range(2 * n):
        r = r_out if k % 2 == 0 else r_in
        a = rot + math.pi * k / n
        pts.append((x + r * math.cos(a), y + r * math.sin(a)))
    d = 'M' + ' L'.join(f'{px:.2f} {py:.2f}' for px, py in pts) + ' Z'
    return f'<path d="{d}" fill="{PAPER}" stroke="{INK}" stroke-width="0.45" stroke-linejoin="round"/>'


def spark(x, y, r):
    """A four-pointed spark, the engraver's star in an empty sky."""
    pts = []
    for k in range(8):
        rr = r if k % 2 == 0 else r * 0.22
        a = -math.pi / 2 + math.pi * k / 4
        pts.append((x + rr * math.cos(a), y + rr * math.sin(a)))
    d = 'M' + ' L'.join(f'{px:.2f} {py:.2f}' for px, py in pts) + ' Z'
    return f'<path d="{d}" fill="{INK}"/>'


def sign(line, x, y, h):
    """Planet sign `line` of heavens.svgs, its 100 px box centred on (x, y)."""
    doc = open(HEAVENS).read().splitlines()[line]
    d = re.search(r' d="([^"]+)"', doc).group(1)
    s = h / 100.0
    return (f'<path transform="translate({x - h / 2:.3f} {y - h / 2:.3f}) scale({s:.4f})" '
            f'fill="{SIGN}" d="{d}"/>')


def scroll(cx, cy, half, h):
    """A ribbon behind the title, its ends turned under."""
    x0, x1 = cx - half, cx + half
    top, bot = cy - h / 2, cy + h / 2
    sag = 0.8
    band = (f'M{x0:.2f} {top:.2f} Q{cx:.2f} {top + sag:.2f} {x1:.2f} {top:.2f} '
            f'L{x1:.2f} {bot:.2f} Q{cx:.2f} {bot + sag:.2f} {x0:.2f} {bot:.2f} Z')
    out = []
    # the turned ends, behind the band: a fold going down and out, forked
    for side in (-1, 1):
        xe = x1 if side > 0 else x0
        xo = xe + side * 6.0
        d = (f'M{xe:.2f} {top + 1.2:.2f} L{xo:.2f} {top + 1.6:.2f} '
             f'L{xo - side * 1.6:.2f} {cy + 1.2:.2f} L{xo:.2f} {bot + 1.6:.2f} '
             f'L{xe:.2f} {bot + 1.2:.2f} Z')
        out.append(f'<path d="{d}" fill="{PAPER}" stroke="{INK}" stroke-width="0.4" stroke-linejoin="round"/>')
        out.append(polyline([(xe, top), (xe - side * 0.0, bot + 1.2)], INK, 0.4))
    out.append(f'<path d="{band}" fill="{PAPER}" stroke="{INK}" stroke-width="0.45" stroke-linejoin="round"/>')
    return out


class Boxes:
    """Element and label boxes as panel_audit measures them (importing
    panel_audit would run it)."""
    RADIUS = {'RoundBlackKnob': 4.8, 'PJ301MPort': 4.01, 'Trimpot': 3.03, 'SmallLight': 1.0}

    def __init__(self, pe):
        from fontTools.ttLib import TTFont
        font = TTFont(pe._find_font())
        self.glyphs = font.getGlyphSet()
        self.cap = font['OS/2'].sCapHeight
        self.cmap = font.getBestCmap()

    def text_w(self, txt, sz):
        return sum(self.glyphs.get(self.cmap.get(ord(c), c), self.glyphs.get('.notdef')).width
                   for c in txt) * sz / self.cap

    def bbox(self, e):
        x, y = e['x'], e['y']
        if e['kind'] == 'label':
            cap = e.get('size', 2.2)
            w = self.text_w(e['label'], cap)
            desc = 0.7 * cap / 2.2 if any(c in 'gjpqy' for c in e['label']) else 0.0
            return (x - w / 2, y - cap, x + w / 2, y + desc)
        if e['kind'] == 'box':
            return (x - e['box_w'] / 2, y - e['box_h'] / 2, x + e['box_w'] / 2, y + e['box_h'] / 2)
        if e['kind'] == 'logo':
            return (x - 6.25, y - 2.75, x + 6.25, y + 2.75)
        r = 3.5 if e['kind'] == 'screw' else self.RADIUS.get(e['cpp_type'], e['radius'])
        return (x - r, y - r, x + r, y + r)


def clear_of(audit, layout, x, y, r, gap=0.8, skip=()):
    """Is a disc of radius r at (x, y) clear of every element and label?"""
    for e in layout['elements']:
        if e['id'] in skip or e['kind'] == 'box':
            continue
        x0, y0, x1, y1 = audit.bbox(e)
        px, py = min(max(x, x0), x1), min(max(y, y0), y1)
        if math.hypot(x - px, y - py) < r + gap:
            return False
    return True


def art(layout, audit):
    pos = {e['id']: e for e in layout['elements']}
    back, front, signs = [], [], []

    def at(eid):
        return (pos[eid]['x'], pos[eid]['y'])

    # the scroll behind the title
    back += scroll(layout['panel_w'] / 2, 5.2, 13.5, 6.2)

    # the sun and the moon
    back += place('sun', *SUN)
    back += place('moon', *MOON)

    # the trunk, out of the ouroboros, with its bark
    trunk = catmull(TRUNK, 10)
    back.append(tapered(trunk, 3.4, 1.2))
    back.append(shade(trunk, 3.4, 1.2, 1.0))
    back.append(shade(trunk, 3.4, 1.2, -1.0))
    # the crown: the trunk runs on to a point, a pair of leaves either side
    # and the star of the work over it, under the scroll
    tx, ty = TRUNK[-1]
    tip = catmull([(tx, ty + 0.5), (tx - 0.3, ty - 3.5), (tx + 0.1, CROWN[1] + CROWN[2])], 8)
    back.append(tapered(tip, 1.2, 0.15))
    for dy, ang, length in ((-0.5, 1.1, 4.0), (-3.6, 0.8, 2.9)):
        for side in (-1, 1):
            back += leaf(tx, ty + dy, -math.pi / 2 + side * ang, length, 1.15)
    back.append(star(CROWN[0], CROWN[1], CROWN[2], CROWN[2] * 0.45, 8, -math.pi / 2))

    # a branch per channel through its controls, out to the star: it
    # leaves the trunk a little under the innermost control and bows down
    # between the controls, as a branch does under its own weight
    tips = []
    for ch, line in CHANNELS:
        ids = [f'{ch}_RND_PARAM', f'{ch}_CV_INPUT', f'{ch}_PARAM']
        pts = sorted((at(i) for i in ids[:2]), key=lambda p: abs(p[0] - layout['panel_w'] / 2))
        tip = at(ids[2])
        ty = pts[0][1] + 4.0
        tx = min(trunk, key=lambda p: abs(p[1] - ty))[0]
        path = [(tx, ty)]
        for p in [*pts, tip]:
            q = path[-1]
            path.append(((q[0] + p[0]) / 2, (q[1] + p[1]) / 2 + BOW))
            path.append(p)
        curve = catmull(path, 8)
        side = 1.0 if tip[0] > layout['panel_w'] / 2 else -1.0
        back.append(tapered(curve, 1.7, 0.6))
        back.append(shade(curve, 1.7, 0.6, side))
        tips.append((ch, line, tip, curve))
        # leaves along the branch, one side then the other, pointing on
        # towards the tip; none where it would sit on a control or a label
        flip = 1
        for k in range(4, len(curve) - 4, 4):
            (x0, y0), (x1, y1) = curve[k - 1], curve[k + 1]
            ang = math.atan2(y1 - y0, x1 - x0) + flip * 0.75
            lx = curve[k][0] + math.cos(ang) * 2.4
            ly = curve[k][1] + math.sin(ang) * 2.4
            if clear_of(audit, layout, lx, ly, 2.3, gap=0.4):
                back += leaf(curve[k][0], curve[k][1], ang, 4.6, 1.5)
            flip = -flip

    # roots: the input's two jacks feed the trunk at its foot, where MIX is
    foot = TRUNK[0]
    for eid, lift in (('IN_L_INPUT', -2.0), ('IN_R_INPUT', 3.0)):
        x0, y0 = at(eid)
        mid = ((x0 + foot[0]) / 2, (y0 + foot[1]) / 2 + lift)
        root = catmull([(foot[0] - 0.6, foot[1] - 1.0), mid, (x0, y0)], 16)
        back.append(tapered(root, 1.6, 0.5))
        back.append(shade(root, 1.6, 0.5, 1.0))

    # the stars at the tips, turned a little each so no two match
    for i, (ch, line, (x, y), _) in enumerate(tips):
        back.append(star(x, y, STAR_OUT, STAR_IN, STAR_POINTS, -math.pi / 2 + 0.17 * i))

    # the ouroboros
    back += place('ouroboros', *OUROBOROS, mirror=True)

    # the signs, after each channel's label
    for ch, line, (x, y), _ in tips:
        lab = pos[f'LABEL_{ch}']
        x0, y0, x1, y1 = audit.bbox(lab)
        sx, sy = x1 + SIGN_GAP + SIGN_MM / 2, (y0 + min(y1, lab['y'])) / 2
        front.append(sign(line, sx, sy, SIGN_MM))
        signs.append((ch, sx, sy))

    # sparks in the empty sky
    for (x, y, r) in SPARKS:
        if clear_of(audit, layout, x, y, r, gap=1.0) and all(
                math.hypot(x - c[0], y - c[1]) > c[2] * 0.6 for c in (SUN, MOON)):
            back.append(spark(x, y, r))
    return back, front, signs


SPARKS = [(24.3, 11, 1.3), (66.6, 11, 1.1), (5.4, 40, 1.0), (86.4, 44, 1.2), (27.9, 49, 0.9),
          (63.9, 56, 0.9), (6.3, 76, 1.1), (85.5, 73, 1.0), (56.7, 30, 0.8), (34.2, 34, 0.8)]


def check(layout, audit, signs):
    """Each sign against every element and label."""
    bad = 0
    W, H = layout['panel_w'], layout['panel_h']
    for ch, x, y in signs:
        r = SIGN_MM / 2
        if x - r < 0.3 or x + r > W - 0.3:
            print(f'  the sign of {ch} leaves the panel')
            bad += 1
        if not clear_of(audit, layout, x, y, r, gap=0.6, skip=(f'LABEL_{ch}',)):
            print(f'  the sign of {ch} is too close to something')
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
    audit = Boxes(pe)
    back, front, signs = art(layout, audit)
    svg = open(SVG).read()
    bg = f'<rect width="{layout["panel_w"]:g}" height="{layout["panel_h"]:g}" fill="#1a1a1a"/>'
    if bg not in svg or '</svg>' not in svg:
        print('background rect not found')
        return 1
    svg = svg.replace(bg, bg + '\n  <g id="plate">\n    ' + '\n    '.join(back) + '\n  </g>', 1)
    svg = svg.replace('</svg>', '  <g id="signs">\n    ' + '\n    '.join(front) + '\n  </g>\n</svg>')
    with open(SVG, 'w') as f:
        f.write(svg)
    bad = check(layout, audit, signs)
    print(f'wrote {os.path.relpath(SVG, ROOT)}: {bad} sign issue(s)')
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
