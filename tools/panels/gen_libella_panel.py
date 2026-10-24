#!/usr/bin/env python3
"""Generate res/libella.svg: the standard panel with a balance for a title.

The panel is the one the panel editor draws from the @layout block in
src/libella.cpp (labels, badges, the upright logo). The block says
`notitle`: a 3HP panel has no room for the word, so its place under the
screws holds a small balance instead, drawn in thin lines in the title's
colour, its beam leaning with the left pan down.

Everything is plain stroked and filled paths, which NanoSVG draws.

Usage (from the repo root, with the fonttools venv the editor uses):
    ~/dl/audio/fonttools-venv/bin/python tools/panels/gen_libella_panel.py
The panel editor runs it on Save (`svg=` on the @layout line).
"""

import importlib.util
import math
import os
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
CPP = os.path.join(ROOT, 'src', 'libella.cpp')
SVG = os.path.join(ROOT, 'res', 'libella.svg')

INK = '#f9f9f9'         # the title colour
CX = 7.62               # mm: the panel's centre line
PIVOT_Y = 8.0           # mm: where the beam turns, under the screw band
BASE_Y = 12.2           # mm: the foot of the post
HALF_BEAM = 2.7         # mm
LEAN = math.radians(14) # the beam's tilt, left side down
STRING = 1.8            # mm: from a beam end down to its pan's rim
PAN = 1.3               # mm: half a pan's width
FOOT = 1.3              # mm: half the base's width


def art():
    st = f'stroke="{INK}" stroke-linecap="round" stroke-linejoin="round" fill="none"'
    dx, dy = HALF_BEAM * math.cos(LEAN), HALF_BEAM * math.sin(LEAN)
    ends = [(CX - dx, PIVOT_Y + dy), (CX + dx, PIVOT_Y - dy)]
    out = [
        f'<path d="M{CX:.2f} {PIVOT_Y:.2f} V{BASE_Y:.2f} M{CX - FOOT:.2f} {BASE_Y:.2f} '
        f'H{CX + FOOT:.2f}" {st} stroke-width="0.3"/>',
        f'<path d="M{ends[0][0]:.2f} {ends[0][1]:.2f} L{ends[1][0]:.2f} {ends[1][1]:.2f}" '
        f'{st} stroke-width="0.3"/>',
        f'<circle cx="{CX:.2f}" cy="{PIVOT_Y:.2f}" r="0.35" fill="{INK}"/>',
    ]
    # the pans hang straight down from the beam's ends, whatever its lean
    for x, y in ends:
        rim = y + STRING
        out.append(f'<path d="M{x - PAN + 0.1:.2f} {rim:.2f} L{x:.2f} {y:.2f} '
                   f'L{x + PAN - 0.1:.2f} {rim:.2f}" {st} stroke-width="0.15"/>')
        out.append(f'<path d="M{x - PAN:.2f} {rim:.2f} Q{x:.2f} {rim + 1.4:.2f} '
                   f'{x + PAN:.2f} {rim:.2f} Z" {st} stroke-width="0.25"/>')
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
    group = '  <g id="balance">\n    ' + '\n    '.join(art()) + '\n  </g>\n</svg>'
    svg = svg.replace('</svg>', group, 1)
    with open(SVG, 'w') as f:
        f.write(svg)
    print(f'wrote {os.path.relpath(SVG, ROOT)}')
    return 0


if __name__ == '__main__':
    sys.exit(main())
