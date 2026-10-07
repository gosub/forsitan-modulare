#!/usr/bin/env python3
"""Generate res/venefica/: the symbols venefica's glass draws.

Four families come from outside and are baked to SVG here; the other three
(geomancy, the I Ching, sigils) are drawn in code (src/venefica/glass.hpp).

  heavens/  the twelve signs and eleven planets  Noto Sans Symbols (the Sun from
                                                 Noto Sans Symbols 2), OFL 1.1
  alchemy/  the Unicode alchemical block, 116    Noto Sans Symbols, OFL 1.1
  runes/    the Elder Futhark, 24                Noto Sans Runic, OFL 1.1
  goetia/   the 72 seals of the Goetia           Wikimedia Commons, public
                                                 domain (the 1904 Mathers/
                                                 Crowley edition; Decarabia
                                                 from the 1916 De Laurence)

Every file is a 100 x 100 px viewBox, filled in the house yellow, centred
and fitted to a circle so the glass can draw any of them the same way.
Fonts and scans are fetched once into a cache; seals are traced with potrace
(not in the venv: pass --potrace, e.g. a nix shell command).

Usage (from the repo root, with the fonttools venv the panel editor uses):
    ~/dl/audio/fonttools-venv/bin/python tools/panels/gen_venefica_symbols.py \\
        --cache ~/.cache/forsitan-venefica \\
        --potrace "nix shell --extra-experimental-features 'nix-command flakes' nixpkgs#potrace --command potrace"
"""

import argparse
import json
import os
import re
import shlex
import shutil
import subprocess
import sys
import time
import urllib.parse
import urllib.request

from fontTools.pens.svgPathPen import SVGPathPen
from fontTools.pens.transformPen import TransformPen
from fontTools.pens.boundsPen import BoundsPen
from fontTools.ttLib import TTFont

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
OUT = os.path.join(ROOT, 'res', 'venefica')
UA = 'forsitan-modulare venefica symbol fetch (https://github.com/gosub/forsitan-modulare)'

COLOUR = '#ffd500'
SIZE = 100.0
GLYPH_RADIUS = 40.0     # a glyph's bounding box fits a circle this big
SEAL_RADIUS = 48.0      # the seals are round already and fill the glass

NOTO = 'https://github.com/notofonts/notofonts.github.io/raw/main/fonts/'
FONTS = {
    'symbols': NOTO + 'NotoSansSymbols/hinted/ttf/NotoSansSymbols-Regular.ttf',
    'symbols2': NOTO + 'NotoSansSymbols2/hinted/ttf/NotoSansSymbols2-Regular.ttf',
    'runic': NOTO + 'NotoSansRunic/hinted/ttf/NotoSansRunic-Regular.ttf',
}
OFL = 'https://raw.githubusercontent.com/notofonts/symbols/main/OFL.txt'

HEAVENS = list(range(0x2648, 0x2654)) + [0x2609, 0x263D] + list(range(0x263F, 0x2648))
ALCHEMY = list(range(0x1F700, 0x1F774))
FUTHARK = [0x16A0, 0x16A2, 0x16A6, 0x16A8, 0x16B1, 0x16B2, 0x16B7, 0x16B9,
           0x16BA, 0x16BE, 0x16C1, 0x16C3, 0x16C7, 0x16C8, 0x16C9, 0x16CA,
           0x16CF, 0x16D2, 0x16D6, 0x16D7, 0x16DA, 0x16DC, 0x16DE, 0x16DF]

COMMONS = 'https://commons.wikimedia.org/w/api.php'
SEAL_CATEGORY = 'Category:Ars_Goetia_sigils'


def fetch(url, path):
    if os.path.exists(path) and os.path.getsize(path) > 0:
        return path
    for attempt in range(6):
        try:
            req = urllib.request.Request(url, headers={'User-Agent': UA})
            data = urllib.request.urlopen(req, timeout=60).read()
            with open(path, 'wb') as f:
                f.write(data)
            return path
        except Exception as e:  # 429 from Commons, mostly: back off
            print(f'  retry {url}: {e}', file=sys.stderr)
            time.sleep(10 * (attempt + 1))
    raise SystemExit(f'cannot fetch {url}')


def api(params):
    q = urllib.parse.urlencode(dict(params, format='json'))
    req = urllib.request.Request(COMMONS + '?' + q, headers={'User-Agent': UA})
    return json.load(urllib.request.urlopen(req, timeout=60))


# ------------------------------------------------------------------ glyphs

def glyph_svg(fonts, cp):
    font = next((f for f in fonts if cp in f.getBestCmap()), None)
    if font is None:
        raise SystemExit(f'U+{cp:04X} in none of the fonts')
    gs = font.getGlyphSet()
    name = font.getBestCmap()[cp]
    bp = BoundsPen(gs)
    gs[name].draw(bp)
    x0, y0, x1, y1 = bp.bounds
    w, h = x1 - x0, y1 - y0
    s = 2.0 * GLYPH_RADIUS / max(1e-6, (w * w + h * h) ** 0.5)
    cx, cy = (x0 + x1) / 2, (y0 + y1) / 2
    pen = SVGPathPen(gs)
    # font units, y up -> the viewBox, y down, centred
    tp = TransformPen(pen, (s, 0, 0, -s, SIZE / 2 - s * cx, SIZE / 2 + s * cy))
    gs[name].draw(tp)
    return pen.getCommands()


def write_svg(path, d, fill_rule='nonzero'):
    with open(path, 'w') as f:
        f.write(f'<svg xmlns="http://www.w3.org/2000/svg" width="{SIZE:g}" height="{SIZE:g}" '
                f'viewBox="0 0 {SIZE:g} {SIZE:g}">\n'
                f'<path fill="{COLOUR}" fill-rule="{fill_rule}" d="{d}"/>\n</svg>\n')


def bake_font_family(fonts, cps, outdir):
    os.makedirs(outdir, exist_ok=True)
    for i, cp in enumerate(cps):
        write_svg(os.path.join(outdir, f'{i:03d}.svg'), glyph_svg(fonts, cp))
    print(f'  {os.path.relpath(outdir, ROOT)}: {len(cps)}')


# ------------------------------------------------------------------- seals

def seal_sources(cache):
    """The 72 numbered seal files: number -> (title, url, licence)."""
    d = api({'action': 'query', 'list': 'categorymembers', 'cmtitle': SEAL_CATEGORY,
             'cmtype': 'file', 'cmlimit': 500})
    titles = [m['title'] for m in d['query']['categorymembers']]
    pick = {}
    for t in titles:
        m = re.match(r'File:(\d\d)-.* seal(\d\d)?\.png$', t) or re.match(r'File:(\d\d)-Malphas\.png$', t)
        if m and (m.lastindex == 1 or m.group(2) in (None, '01')):
            pick.setdefault(int(m.group(1)), t)
    if 69 not in pick and 'File:Decarabia seal.png' in titles:
        pick[69] = 'File:Decarabia seal.png'
    missing = [n for n in range(1, 73) if n not in pick]
    if missing:
        raise SystemExit(f'seals missing from Commons: {missing}')
    out = {}
    names = [pick[n] for n in range(1, 73)]
    for i in range(0, 72, 40):
        r = api({'action': 'query', 'titles': '|'.join(names[i:i + 40]), 'prop': 'imageinfo',
                 'iiprop': 'url|extmetadata'})
        for p in r['query']['pages'].values():
            ii = p['imageinfo'][0]
            lic = ii['extmetadata'].get('LicenseShortName', {}).get('value', '')
            out[p['title']] = (ii['url'].split('?')[0], lic)
    res = {}
    for n in range(1, 73):
        url, lic = out[pick[n]]
        if lic != 'Public domain':
            raise SystemExit(f'{pick[n]} is "{lic}", not public domain')
        res[n] = (pick[n], url, lic)
    return res


def absolute(d, tf):
    """potrace's relative path, resolved to absolute M/C/L/Z through `tf`.

    potrace writes `m`, `c` and `l` relative, with each subpath after a `z`
    starting relative to the previous subpath's start, as the SVG spec says.
    NanoSVG does not read it so, and every hole lands in the wrong place;
    absolute coordinates leave nothing to read."""
    toks = re.findall(r'[MmCcLlZz]|-?[0-9.]+', d)
    out, i, cmd = [], 0, None
    cx = cy = sx = sy = 0.0

    def pt(x, y):
        X, Y = tf(x, y)
        return f'{X:.3f} {Y:.3f}'
    while i < len(toks):
        t = toks[i]
        if t in 'MmCcLlZz':
            cmd = t
            i += 1
            if cmd in 'Zz':
                out.append('Z')
                cx, cy = sx, sy
                continue
        rel = cmd.islower()
        if cmd in 'Mm':
            x, y = float(toks[i]), float(toks[i + 1])
            i += 2
            cx, cy = (cx + x, cy + y) if rel else (x, y)
            sx, sy = cx, cy
            out.append('M' + pt(cx, cy))
            cmd = 'l' if rel else 'L'      # further pairs are lines
        elif cmd in 'Ll':
            x, y = float(toks[i]), float(toks[i + 1])
            i += 2
            cx, cy = (cx + x, cy + y) if rel else (x, y)
            out.append('L' + pt(cx, cy))
        elif cmd in 'Cc':
            v = [float(t) for t in toks[i:i + 6]]
            i += 6
            if rel:
                v = [v[0] + cx, v[1] + cy, v[2] + cx, v[3] + cy, v[4] + cx, v[5] + cy]
            out.append('C' + pt(v[0], v[1]) + ' ' + pt(v[2], v[3]) + ' ' + pt(v[4], v[5]))
            cx, cy = v[4], v[5]
    return ' '.join(out)


def trace_seals(cache, potrace, outdir):
    os.makedirs(outdir, exist_ok=True)
    src = seal_sources(cache)
    sdir = os.path.join(cache, 'seals')
    os.makedirs(sdir, exist_ok=True)
    pbms = []
    for n, (title, url, lic) in sorted(src.items()):
        png = fetch(url, os.path.join(sdir, f'{n:02d}.png'))
        time.sleep(1.0)
        pbm = os.path.join(sdir, f'{n:02d}.pbm')
        subprocess.run(['magick', png, '-background', 'white', '-alpha', 'remove', '-colorspace',
                        'gray', '-threshold', '55%', pbm], check=True)
        pbms.append((n, pbm))
    # one potrace run for all of them: a nix shell costs seconds to enter
    traced = os.path.join(sdir, 'traced')
    os.makedirs(traced, exist_ok=True)
    cmd = shlex.split(potrace) + ['-s', '-t', '6', '-O', '0.6', '-a', '1.0']
    for n, pbm in pbms:
        subprocess.run(cmd + ['-o', os.path.join(traced, f'{n:02d}.svg'), pbm], check=True)
    for n, _ in pbms:
        text = open(os.path.join(traced, f'{n:02d}.svg')).read()
        vb = [float(v) for v in re.search(r'viewBox="([^"]+)"', text).group(1).split()]
        tr = re.search(r'<g transform="translate\(([^,]+),([^)]+)\) scale\(([^,]+),([^)]+)\)"', text)
        tx, ty, kx, ky = (float(v) for v in tr.groups())
        paths = re.findall(r'<path d="([^"]+)"', text)
        s = 2.0 * SEAL_RADIUS / max(vb[2], vb[3])
        off = (SIZE - s * vb[2]) / 2, (SIZE - s * vb[3]) / 2

        def tf(x, y):
            return off[0] + s * (tx + kx * x), off[1] + s * (ty + ky * y)
        with open(os.path.join(outdir, f'{n - 1:03d}.svg'), 'w') as f:
            f.write(f'<svg xmlns="http://www.w3.org/2000/svg" width="{SIZE:g}" height="{SIZE:g}" '
                    f'viewBox="0 0 {SIZE:g} {SIZE:g}">\n<g fill="{COLOUR}">\n')
            for d in paths:
                f.write(f'<path d="{absolute(d, tf)}"/>\n')
            f.write('</g>\n</svg>\n')
    print(f'  {os.path.relpath(outdir, ROOT)}: {len(pbms)}')
    return src


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--cache', default=os.path.expanduser('~/.cache/forsitan-venefica'))
    ap.add_argument('--potrace', default='potrace')
    a = ap.parse_args()
    os.makedirs(a.cache, exist_ok=True)

    fonts = {k: TTFont(fetch(u, os.path.join(a.cache, os.path.basename(u)))) for k, u in FONTS.items()}
    if os.path.isdir(OUT):
        shutil.rmtree(OUT)
    os.makedirs(OUT)
    sym = [fonts['symbols'], fonts['symbols2']]
    bake_font_family(sym, HEAVENS, os.path.join(OUT, 'heavens'))
    bake_font_family(sym, ALCHEMY, os.path.join(OUT, 'alchemy'))
    bake_font_family([fonts['runic']], FUTHARK, os.path.join(OUT, 'runes'))
    shutil.copy(fetch(OFL, os.path.join(a.cache, 'OFL.txt')), os.path.join(OUT, 'OFL.txt'))
    seals = trace_seals(a.cache, a.potrace, os.path.join(OUT, 'goetia'))

    with open(os.path.join(OUT, 'SOURCES.md'), 'w') as f:
        f.write('# venefica symbols: sources\n\n'
                'Generated by `tools/panels/gen_venefica_symbols.py`; do not edit.\n\n'
                '- `heavens/`, `alchemy/`: glyph outlines from Noto Sans Symbols and Noto Sans '
                'Symbols 2, and `runes/` from Noto Sans Runic, Copyright 2022 The Noto Project Authors, licensed under the SIL '
                'Open Font License 1.1 (`OFL.txt`).\n'
                '- `goetia/`: traced from the public-domain scans on Wikimedia Commons, '
                f'`{SEAL_CATEGORY}`, of the seals in *The Book of the Goetia of Solomon the King* '
                '(1904); file `NNN.svg` is spirit NNN + 1:\n\n')
        for n, (title, url, lic) in sorted(seals.items()):
            f.write(f'  - {n:02d}: [{title[5:]}](https://commons.wikimedia.org/wiki/'
                    f'{urllib.parse.quote(title.replace(" ", "_"))}) ({lic})\n')
    print(f'wrote {os.path.relpath(OUT, ROOT)}')


if __name__ == '__main__':
    main()
