#!/usr/bin/env python3
"""Generate res/locus.svg: the standard panel over a tree drawn as a
botanical plate.

The panel is the one the panel editor draws from the @layout block in
src/locus.cpp (title, labels, badges, logo). Behind all of it, just above
the background, stands a tree in fine line work, in greys a few steps off
the background so it reads as texture and never as a label:

  - the trunk, flaring into roots at the foot, its bark hatched with short
    strokes along the grain
  - branches that split in two or three, each narrower and shorter than
    the last, every limb a tapered outline bent slightly as it grows
  - leaves at the twigs: ovate blades on a short stalk, each with a midrib
    and a few pairs of side veins, as a plate draws them

A fixed seed makes the same tree every time.

Everything is plain filled and stroked paths, which NanoSVG draws.

Usage (from the repo root, with the fonttools venv the editor uses):
    ~/dl/audio/fonttools-venv/bin/python tools/panels/gen_locus_panel.py
The panel editor runs it on Save (`svg=` on the @layout line).
"""

import importlib.util
import math
import os
import random
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
CPP = os.path.join(ROOT, 'src', 'locus.cpp')
SVG = os.path.join(ROOT, 'res', 'locus.svg')
WIDTH, HEIGHT = 81.28, 128.5

INK = '#303030'         # outlines: trunk, limbs, leaf edges
HATCH = '#272727'       # bark strokes, veins, roots
WOOD = '#1d1d1d'        # the fill inside a limb, one step off #1a1a1a
LEAF = '#1f1f1f'        # the fill inside a leaf

SEED = 7
BASE = (WIDTH / 2, 124.0)   # where the trunk meets the ground
TRUNK_LEN = 38.0            # mm, to the first fork
TRUNK_W = 7.0               # mm at the foot
DEPTH = 5                   # forks from the trunk to the twigs
TOP = 13.0                  # nothing grows above this (the title)


def pts(points):
    return ' '.join(f'{x:.2f} {y:.2f}' for x, y in points)


class Plate:
    def __init__(self, rng):
        self.rng = rng
        self.fills = []     # limb bodies, drawn first
        self.wood = []      # limb flanks
        self.marks = []     # bark and veins
        self.leaves = []    # drawn last, over the wood

    # A limb from p along angle a (0 = up), bent by `bend` radians over its
    # length, tapering from w0 to w1: a closed outline, two edges of
    # quadratic curves, filled with wood and stroked in ink.
    @staticmethod
    def outline(x0, y0, a, length, w0, w1, bend):
        """The limb's two flanks, each a start, a control and an end point."""
        mid_a = a + bend * 0.5
        mx, my = x0 + 0.5 * length * math.sin(mid_a), y0 - 0.5 * length * math.cos(mid_a)
        end_a = a + bend
        x1, y1 = mx + 0.5 * length * math.sin(end_a), my - 0.5 * length * math.cos(end_a)
        wm = 0.5 * (w0 + w1)
        side = []
        for s in (-1, 1):
            side.append(((x0 + s * math.cos(a) * w0 / 2, y0 + s * math.sin(a) * w0 / 2),
                         (mx + s * math.cos(mid_a) * wm / 2, my + s * math.sin(mid_a) * wm / 2),
                         (x1 + s * math.cos(end_a) * w1 / 2, y1 + s * math.sin(end_a) * w1 / 2)))
        return side, (x1, y1), end_a

    # A limb from p along angle a (0 = up), bent by `bend` radians over its
    # length, tapering from w0 to w1. The fill starts a little inside the
    # parent so the fork reads as one piece; the flanks start at the fork,
    # and nothing is drawn across the limb at either end.
    def limb(self, p, a, length, w0, w1, bend, hatch):
        back = 0.6 * w0
        (L, R), _, _ = self.outline(p[0] - back * math.sin(a), p[1] + back * math.cos(a),
                                    a, length + back, w0, w1, bend)
        f = lambda q: f'{q[0]:.2f} {q[1]:.2f}'
        self.fills.append(f'<path d="M{f(L[0])} Q{f(L[1])} {f(L[2])} L{f(R[2])} Q{f(R[1])} {f(R[0])} Z" '
                          f'fill="{WOOD}"/>')
        (L, R), end, end_a = self.outline(p[0], p[1], a, length, w0, w1, bend)
        width = 0.35 if w0 > 1.2 else 0.22
        self.wood.append(f'<path d="M{f(L[0])} Q{f(L[1])} {f(L[2])} M{f(R[0])} Q{f(R[1])} {f(R[2])}" '
                         f'fill="none" stroke="{INK}" stroke-width="{width}" stroke-linecap="round"/>')
        if hatch and w0 > 1.4:
            self.bark(p, a, bend, length, w0, w1)
        return end, end_a

    # Bark: short strokes along the grain, staggered across the limb.
    def bark(self, p, a, bend, length, w0, w1):
        rng = self.rng
        x0, y0 = p
        n = int(length * w0 * 0.55)
        for _ in range(n):
            t = rng.random()
            ang = a + bend * t
            # walk the centre line to t (good enough for gentle bends)
            cx = x0 + length * t * math.sin(a + bend * t * 0.5)
            cy = y0 - length * t * math.cos(a + bend * t * 0.5)
            w = w0 + (w1 - w0) * t
            off = (rng.random() - 0.5) * w * 0.75
            sx, sy = cx + math.cos(ang) * off, cy + math.sin(ang) * off
            l = rng.uniform(0.6, 1.8)
            ex, ey = sx + l * math.sin(ang), sy - l * math.cos(ang)
            self.marks.append(f'<path d="M{sx:.2f} {sy:.2f} L{ex:.2f} {ey:.2f}" stroke="{HATCH}" '
                              f'stroke-width="0.18" stroke-linecap="round"/>')

    # An ovate leaf on a short stalk at p, pointing along angle a.
    def leaf(self, p, a, size):
        x0, y0 = p
        sa, ca = math.sin(a), -math.cos(a)  # unit vector along the leaf
        px, py = -ca, sa                      # across it
        stalk = size * 0.25
        bx, by = x0 + sa * stalk, y0 + ca * stalk          # blade base
        tx, ty = bx + sa * size, by + ca * size            # tip
        wide = size * 0.42
        # the widest point sits below the middle: ovate
        c1 = (bx + sa * size * 0.35 + px * wide, by + ca * size * 0.35 + py * wide)
        c2 = (bx + sa * size * 0.35 - px * wide, by + ca * size * 0.35 - py * wide)
        self.leaves.append(
            f'<path d="M{bx:.2f} {by:.2f} Q{c1[0]:.2f} {c1[1]:.2f} {tx:.2f} {ty:.2f} '
            f'Q{c2[0]:.2f} {c2[1]:.2f} {bx:.2f} {by:.2f} Z" fill="{LEAF}" stroke="{INK}" '
            f'stroke-width="0.2" stroke-linejoin="round"/>')
        veins = [f'M{x0:.2f} {y0:.2f} L{tx - sa * size * 0.08:.2f} {ty - ca * size * 0.08:.2f}']
        for k in (0.3, 0.5, 0.7):
            vx, vy = bx + sa * size * k, by + ca * size * k
            reach = wide * 0.55 * (1.15 - k)
            fwd = size * 0.14
            for s in (1, -1):
                veins.append(f'M{vx:.2f} {vy:.2f} L{vx + px * reach * s + sa * fwd:.2f} '
                             f'{vy + py * reach * s + ca * fwd:.2f}')
        self.leaves.append(f'<path d="{" ".join(veins)}" fill="none" stroke="{HATCH}" '
                           f'stroke-width="0.14" stroke-linecap="round"/>')

    def branch(self, p, a, length, w, depth):
        rng = self.rng
        bend = rng.uniform(-0.35, 0.35)
        w1 = max(0.25, w * 0.68)
        end, end_a = self.limb(p, a, length, w, w1, bend, hatch=True)
        if depth == 0 or end[1] < TOP + 4:
            # a twig: leaves along its last part and one at the tip
            for _ in range(rng.randint(2, 4)):
                t = rng.uniform(0.35, 0.95)
                ang = a + bend * t
                q = (p[0] + length * t * math.sin(a + bend * t * 0.5),
                     p[1] - length * t * math.cos(a + bend * t * 0.5))
                side = rng.choice((1, -1))
                self.leaf(q, ang + side * rng.uniform(0.6, 1.1), rng.uniform(3.0, 4.4))
            self.leaf(end, end_a + rng.uniform(-0.2, 0.2), rng.uniform(3.4, 4.6))
            return
        kids = 3 if depth >= 4 and rng.random() < 0.35 else 2
        spread = rng.uniform(0.42, 0.6)
        for i in range(kids):
            f = (i / (kids - 1) - 0.5) * 2 if kids > 1 else 0
            ang = end_a + f * spread + rng.uniform(-0.1, 0.1)
            # keep the crown inside the panel: lean limbs back from the edges
            if end[0] < 12:
                ang += 0.25
            if end[0] > WIDTH - 12:
                ang -= 0.25
            self.branch(end, ang, length * rng.uniform(0.72, 0.84), w1, depth - 1)

    def roots(self):
        rng = self.rng
        bx, by = BASE
        for s in (-1, 1):
            for k in range(3):
                x0 = bx + s * TRUNK_W * (0.2 + 0.12 * k)
                x1 = x0 + s * rng.uniform(4.0, 9.0)
                y1 = by + rng.uniform(1.0, 3.5)
                cx = x0 + s * 1.5
                self.marks.append(f'<path d="M{x0:.2f} {by - 1.5:.2f} Q{cx:.2f} {by:.2f} {x1:.2f} {y1:.2f}" '
                                  f'fill="none" stroke="{INK}" stroke-width="0.3" stroke-linecap="round"/>')
        # the ground: a broken line, as a plate sets its subject down
        x = 10.0
        while x < WIDTH - 10:
            l = rng.uniform(1.5, 4.0)
            self.marks.append(f'<path d="M{x:.2f} {by + 0.3:.2f} L{x + l:.2f} {by + 0.3:.2f}" '
                              f'stroke="{HATCH}" stroke-width="0.2" stroke-linecap="round"/>')
            x += l + rng.uniform(0.8, 2.0)

    def grow(self):
        self.roots()
        # the trunk, then the crown
        end, end_a = self.limb(BASE, 0.0, TRUNK_LEN, TRUNK_W, TRUNK_W * 0.62, 0.05, hatch=True)
        w = TRUNK_W * 0.62
        for i, ang in enumerate((-0.62, 0.02, 0.58)):
            self.branch(end, end_a + ang + self.rng.uniform(-0.08, 0.08),
                        24.0 * (0.85 if i == 1 else 1.0), w * (0.7 if i == 1 else 0.8), DEPTH - 1)

    def svg(self):
        return self.fills + self.wood + self.marks + self.leaves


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
    svg = open(SVG).read()
    bg = f'<rect width="{WIDTH}" height="{HEIGHT}" fill="#1a1a1a"/>'
    if bg not in svg:
        print('background rect not found')
        return 1
    plate = Plate(random.Random(SEED))
    plate.grow()
    group = '\n  <g id="tree">\n    ' + '\n    '.join(plate.svg()) + '\n  </g>'
    svg = svg.replace(bg, bg + group, 1)
    with open(SVG, 'w') as f:
        f.write(svg)
    print(f'wrote {os.path.relpath(SVG, ROOT)} ({len(plate.leaves) // 2} leaves)')
    return 0


if __name__ == '__main__':
    sys.exit(main())
