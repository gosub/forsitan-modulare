#!/usr/bin/env python3
"""Generate res/venefica.svg: the standard panel over a faint hexagram.

The panel is the one the panel editor draws from the @layout block in
src/venefica.cpp (title, labels, badges, logo). Behind it, a few steps off
the background so it reads as an engraving and never as a label:

  - a circle through the six stages' knobs, and the hexagram on it: the two
    triangles joining alternate knobs (Solomon's seal, the figure the
    Goetia's ritual circle is drawn around)
  - a spoke from the glass out to each stage's CV jack, through its
    attenuverter and its knob
  - the glass's rim, a ring in the house yellow at low strength; the glass
    itself is drawn in code (VeneficaGlass), at the same centre and radius

Everything is plain stroked paths, which NanoSVG draws.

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

# the glass: src/venefica.cpp's kGlassX, kGlassY, kGlassR
GLASS = (71.12, 52.0, 16.0)
STAGES = ['SOL_PARAM', 'ESSENTIA_PARAM', 'SOLVE_PARAM', 'CIRCULATIO_PARAM', 'SEPARATIO_PARAM', 'TERRA_PARAM']
JACKS = ['MERCURIUS_INPUT', 'ESSENTIA_INPUT', 'SOLVE_INPUT', 'CIRCULATIO_INPUT', 'SEPARATIO_INPUT', 'TERRA_INPUT']

ENGRAVE = '#2c2c2c'      # the hexagram and its circle
SPOKE = '#262626'
RIM = '#5a4c10'          # the glass's rim: the accent, dimmed


def line(points, colour, width, closed=False):
    d = 'M' + ' L'.join(f'{x:.2f} {y:.2f}' for x, y in points) + (' Z' if closed else '')
    return (f'<path d="{d}" fill="none" stroke="{colour}" stroke-width="{width}" '
            f'stroke-linejoin="round" stroke-linecap="round"/>')


def circle(x, y, r, colour, width):
    return f'<circle cx="{x:.2f}" cy="{y:.2f}" r="{r:.2f}" fill="none" stroke="{colour}" stroke-width="{width}"/>'


def art(layout):
    pos = {e['id']: (e['x'], e['y']) for e in layout['elements']}
    gx, gy, gr = GLASS
    knobs = [pos[k] for k in STAGES]
    rk = sum(math.hypot(x - gx, y - gy) for x, y in knobs) / len(knobs)
    out = [circle(gx, gy, rk, ENGRAVE, 0.35)]
    out.append(line(knobs[0::2], ENGRAVE, 0.35, closed=True))
    out.append(line(knobs[1::2], ENGRAVE, 0.35, closed=True))
    for j in JACKS:
        x, y = pos[j]
        d = math.hypot(x - gx, y - gy)
        ux, uy = (x - gx) / d, (y - gy) / d
        out.append(line([(gx + ux * (gr + 1.0), gy + uy * (gr + 1.0)), (x, y)], SPOKE, 0.5))
    out.append(circle(gx, gy, gr + 0.6, RIM, 0.8))
    return out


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
    bg = f'<rect width="{layout["panel_w"]:g}" height="{layout["panel_h"]:g}" fill="#1a1a1a"/>'
    if bg not in svg:
        print('background rect not found')
        return 1
    group = '\n  <g id="hexagram">\n    ' + '\n    '.join(art(layout)) + '\n  </g>'
    svg = svg.replace(bg, bg + group, 1)
    with open(SVG, 'w') as f:
        f.write(svg)
    print(f'wrote {os.path.relpath(SVG, ROOT)}')
    return 0


if __name__ == '__main__':
    sys.exit(main())
