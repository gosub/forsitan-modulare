#!/usr/bin/env python3
"""Generate res/locus.svg: the standard panel over a botanical plate.

The panel is the one the panel editor draws from the @layout block in
src/locus.cpp (title, labels, badges, logo). Behind all of it, just above
the background, is an oak branch with a gall, "Robur III", a woodcut from
Clusius's Rariorum stirpium per Hispanias observatarum historia (1576),
public domain, traced into tools/panels/locus_plate.svg by
tools/panels/gen_locus_plate.py. It is filled a few greys off the
background, so it reads as texture and never as a label.

Everything is plain filled paths in absolute coordinates, which NanoSVG
draws.

Usage (from the repo root, with the fonttools venv the editor uses):
    ~/dl/audio/fonttools-venv/bin/python tools/panels/gen_locus_panel.py
The panel editor runs it on Save (`svg=` on the @layout line). It only reads
the traced plate; rerun gen_locus_plate.py to change the plate itself.
"""

import importlib.util
import os
import re
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
CPP = os.path.join(ROOT, 'src', 'locus.cpp')
SVG = os.path.join(ROOT, 'res', 'locus.svg')
PLATE = os.path.join(ROOT, 'tools', 'panels', 'locus_plate.svg')
WIDTH, HEIGHT = 81.28, 128.5

INK = '#303030'         # the woodcut's lines, a few steps off #1a1a1a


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
    paths = re.findall(r'<path d="([^"]+)"/>', open(PLATE).read())
    group = (f'\n  <g id="plate" fill="{INK}">\n    '
             + '\n    '.join(f'<path d="{d}"/>' for d in paths) + '\n  </g>')
    svg = svg.replace(bg, bg + group, 1)
    with open(SVG, 'w') as f:
        f.write(svg)
    print(f'wrote {os.path.relpath(SVG, ROOT)} ({len(paths)} plate paths)')
    return 0


if __name__ == '__main__':
    sys.exit(main())
