#!/usr/bin/env python3
"""Generate res/venefica/: the symbols venefica's glass draws.

Four families come from outside and are baked to SVG here; the fifth,
sigils, is drawn in code (src/venefica/glass.hpp).

  heavens   the twelve signs and eleven planets  Noto Sans Symbols (the Sun from
                                                 Noto Sans Symbols 2), OFL 1.1
  alchemy   the Unicode alchemical block, 116    Noto Sans Symbols, OFL 1.1
  runes     the Elder Futhark, 24                Noto Sans Runic, OFL 1.1
  theban    the Theban alphabet, 23 letters and  Wikimedia Commons, public
            the end-of-sentence mark             domain
  enochian  Dee's Enochian alphabet, 21 letters  Wikimedia Commons, CC BY-SA
            and Gon with its point               4.0 (the credit is written
                                                 into SOURCES.md)
  goetia    the 72 seals of the Goetia           Wikimedia Commons, public
                                                 domain (the 1904 Mathers/
                                                 Crowley edition; Decarabia
                                                 from the 1916 De Laurence)

The two alphabets' files carry guide lines, CSS classes and nested
transforms that NanoSVG reads unreliably, so they are rendered, thresholded
and traced with potrace like the seals, into the same clean outlines.

Every symbol is a 100 x 100 px viewBox, filled in the house yellow, centred
and fitted to a circle so the glass can draw any of them the same way.

Each family ships as one file, res/venefica/<family>.svgs: a whole SVG
document per line, line N + 1 holding symbol N, coordinates to 0.01 px.
The symbols are written one file each into a staging folder in the cache
first, which is where to look at them one by one.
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
# Cut on the user's review (2026-10-07): they read as Latin letters in the
# glass. Quintessence is "QE", crucible-4 a T; Gebo, Isaz and Ehwaz are X,
# I and M.
CUT = {0x1F700, 0x1F768, 0x16B7, 0x16C1, 0x16D6}
ALCHEMY = [c for c in range(0x1F700, 0x1F774) if c not in CUT]
FUTHARK = [c for c in (0x16A0, 0x16A2, 0x16A6, 0x16A8, 0x16B1, 0x16B2, 0x16B7, 0x16B9,
                       0x16BA, 0x16BE, 0x16C1, 0x16C3, 0x16C7, 0x16C8, 0x16C9, 0x16CA,
                       0x16CF, 0x16D2, 0x16D6, 0x16D7, 0x16DA, 0x16DC, 0x16DE, 0x16DF) if c not in CUT]
THEBAN = 'A B C D E F G H I K L M N O P Q R S T U X Y Z end-of-sentence'.split()
# Agrippa's sigils of the fifteen Behenian stars (1531 quarto), in his order
STARS = ['01 Caput Algol', '02 Pleiades', '03 Aldebaram', '04 Hircus', '05 Canis maior', '06 Canis minor',
         '07 Cor leonis', '08 Cauda ursae', '09 Ala corui', '10 Spica', '11 Alchameth', '12 Elpheia',
         '13 Cor Scorpii', '14 Vultur cadens', '15 Cauda capricorni']
# Icelandic magical staves (galdrastafir), as Wikipedia's list draws them, by
# name. Left out: Tóustefna and Feingur, whose drawings are mostly the
# manuscript's own handwriting and read as text in the glass.
STAVES = ['Að fá stúlku stencil by Ræveðis.svg', 'Aegishjalmr.svg', 'Icelandic Magical Stave angurgapi.svg',
          'Icelandic Magical Stave brynslustafir.svg', 'Draumstafir huld manuscript stencil by Ræveðis.svg',
          'Dreprún source Galdrabók stencil by Ræveðis.svg',
          'Icelandic Magical Stave gapaldur.svg', 'Icelandic Magical Stave ginfaxi.svg',
          'Icelandic Magical Stave holastafur.svg', 'Icelandic Magical Stave kaupaloki.svg',
          'Icelandic Magical Stave lasabrjotur.svg', 'Icelandic Magical Stave maladeilan.svg',
          'Nábrók Necropants stencil by Ræveðs.svg', 'Icelandic Magical Stave ottastafur.svg',
          'Icelandic Magical Stave rosahringurminni.svg', 'Icelandic Magical Stave smjorhnutur.svg',
          'Icelandic Magical Stave stafurgegngaldri.svg', 'Icelandic Magical Stave stafurtiladvekjauppdraug.svg',
          'Þjófastafur-2-by-raevedis.svg', 'Icelandic Magical Stave valdemar.svg',
          'Vatnahlífir - Lbs 2917 a 4to - SVG by Ræveðis.svg', 'Vegvisir.svg',
          'Veiðistafur traced from LBS 3902 4to by Ræveðis.svg']
STAVE_RADIUS = 44.0               # the staves fill the glass more than a letter does
ENOCHIAN = ['Un', 'Pa', 'Veh', 'Gal', 'Or', 'Graph', 'Ged', 'Na', 'Ur', 'Gon', 'Gon (with point)', 'Med',
            'Drux', 'Pal', 'Mals', 'Ger', 'Tal', 'Ceph', 'Van', 'Fam', 'Gisg', 'Don']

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
            time.sleep(1.0)            # Commons answers 429 to anything faster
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
    print(f'  {os.path.basename(outdir)}: {len(cps)}')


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


def pbm_of(src, pbm, density=None):
    """An image (PNG, or SVG rendered) as a thresholded bitmap for potrace."""
    cmd = ['magick']
    if density:
        cmd += ['-density', str(density)]
    cmd += [src, '-background', 'white', '-alpha', 'remove', '-colorspace', 'gray', '-threshold', '55%', pbm]
    subprocess.run(cmd, check=True)


def potrace_all(potrace, jobs):
    """potrace each (pbm, svg) pair, in one shell: entering a nix shell costs seconds."""
    script = ' && '.join(f'potrace -s -t 6 -O 0.6 -a 1.0 -o {shlex.quote(o)} {shlex.quote(i)}' for i, o in jobs)
    prog = shlex.split(potrace)
    if prog[-1] == 'potrace':      # a wrapper ending in the program: run the loop through it
        subprocess.run(prog[:-1] + ['sh', '-c', script], check=True)
    else:
        for i, o in jobs:
            subprocess.run(prog + ['-s', '-t', '6', '-O', '0.6', '-a', '1.0', '-o', o, i], check=True)


def write_traced(traced_svg, out_svg, fit_bbox, radius):
    """potrace's output, resolved to absolute paths in the 100 x 100 frame:
    either its page fitted to `radius` (a round seal), or the drawing's own
    bounding box fitted to a circle of `radius` (a letter)."""
    text = open(traced_svg).read()
    vb = [float(v) for v in re.search(r'viewBox="([^"]+)"', text).group(1).split()]
    tr = re.search(r'<g transform="translate\(([^,]+),([^)]+)\) scale\(([^,]+),([^)]+)\)"', text)
    tx, ty, kx, ky = (float(v) for v in tr.groups())
    paths = re.findall(r'<path d="([^"]+)"', text)
    if fit_bbox:
        pts = []
        for d in paths:
            absolute(d, lambda x, y: pts.append((tx + kx * x, ty + ky * y)) or (0, 0))
        x0 = min(p[0] for p in pts); x1 = max(p[0] for p in pts)
        y0 = min(p[1] for p in pts); y1 = max(p[1] for p in pts)
        s = 2.0 * radius / max(1e-6, ((x1 - x0) ** 2 + (y1 - y0) ** 2) ** 0.5)
        off = SIZE / 2 - s * (x0 + x1) / 2, SIZE / 2 - s * (y0 + y1) / 2
    else:
        s = 2.0 * radius / max(vb[2], vb[3])
        off = (SIZE - s * vb[2]) / 2, (SIZE - s * vb[3]) / 2

    def tf(x, y):
        return off[0] + s * (tx + kx * x), off[1] + s * (ty + ky * y)
    with open(out_svg, 'w') as f:
        f.write(f'<svg xmlns="http://www.w3.org/2000/svg" width="{SIZE:g}" height="{SIZE:g}" '
                f'viewBox="0 0 {SIZE:g} {SIZE:g}">\n<g fill="{COLOUR}">\n')
        for d in paths:
            f.write(f'<path d="{absolute(d, tf)}"/>\n')
        f.write('</g>\n</svg>\n')


def commons_files(titles):
    """title -> (url, licence, author) for each Commons file."""
    out = {}
    for i in range(0, len(titles), 40):
        r = api({'action': 'query', 'titles': '|'.join(titles[i:i + 40]), 'prop': 'imageinfo',
                 'iiprop': 'url|extmetadata'})
        norm = {n['to']: n['from'] for n in r['query'].get('normalized', [])}
        for p in r['query']['pages'].values():
            if 'imageinfo' not in p:
                raise SystemExit(f'not on Commons: {p["title"]}')
            ii = p['imageinfo'][0]
            meta = ii['extmetadata']
            author = ' '.join(re.sub(r'<[^>]+>', '', meta.get('Artist', {}).get('value', '')).split())
            out[norm.get(p['title'], p['title'])] = (ii['url'].split('?')[0],
                                                     meta.get('LicenseShortName', {}).get('value', ''), author)
    return out


def trace_alphabet(cache, potrace, outdir, titles, licences, prep=None, radius=GLYPH_RADIUS):
    """Fetch, render, trace and fit each letter; returns the credits."""
    os.makedirs(outdir, exist_ok=True)
    src = commons_files(titles)
    work = os.path.join(cache, os.path.basename(outdir))
    os.makedirs(work, exist_ok=True)
    jobs = []
    for k, t in enumerate(titles):
        url, lic, author = src[t]
        if lic not in licences:
            raise SystemExit(f'{t} is "{lic}", not one of {licences}')
        # cached by the file's own name, so a list that changes cannot
        # pick up another file's download
        slug = re.sub(r'[^A-Za-z0-9]+', '_', t[5:])
        raw = fetch(url, os.path.join(work, f'{slug}.svg'))
        if prep:
            clean = os.path.join(work, f'{k:03d}.clean.svg')
            with open(clean, 'w') as f:
                f.write(prep(open(raw).read()))
            raw = clean
        pbm = os.path.join(work, f'{k:03d}.pbm')
        pbm_of(raw, pbm, density=300)
        jobs.append((pbm, os.path.join(work, f'{k:03d}.traced.svg')))
    potrace_all(potrace, jobs)
    for k, (_, traced) in enumerate(jobs):
        write_traced(traced, os.path.join(outdir, f'{k:03d}.svg'), True, radius)
    print(f'  {os.path.basename(outdir)}: {len(titles)}')
    return [(t, src[t]) for t in titles]


def trace_seals(cache, potrace, outdir):
    os.makedirs(outdir, exist_ok=True)
    src = seal_sources(cache)
    sdir = os.path.join(cache, 'seals')
    os.makedirs(sdir, exist_ok=True)
    jobs = []
    for n, (title, url, lic) in sorted(src.items()):
        png = fetch(url, os.path.join(sdir, f'{n:02d}.png'))
        pbm = os.path.join(sdir, f'{n:02d}.pbm')
        pbm_of(png, pbm)
        jobs.append((pbm, os.path.join(sdir, f'{n:02d}.traced.svg')))
    potrace_all(potrace, jobs)
    for n, (_, traced) in zip(sorted(src), jobs):
        write_traced(traced, os.path.join(outdir, f'{n - 1:03d}.svg'), False, SEAL_RADIUS)
    print(f'  {os.path.basename(outdir)}: {len(jobs)}')
    return src


FAMILIES = ['heavens', 'stars', 'alchemy', 'runes', 'staves', 'theban', 'enochian', 'goetia']
NUMBER = re.compile(r'-?\d+\.\d+')


def pack(stage, out):
    """Each staged family folder into out/<family>.svgs, one SVG a line."""
    for fam in FAMILIES:
        d = os.path.join(stage, fam)
        lines = []
        for name in sorted(os.listdir(d)):
            text = open(os.path.join(d, name)).read()
            text = NUMBER.sub(lambda m: f'{float(m.group()):.2f}'.rstrip('0').rstrip('.'), text)
            lines.append(' '.join(text.split()).replace('> <', '><'))
        with open(os.path.join(out, f'{fam}.svgs'), 'w') as f:
            f.write('\n'.join(lines) + '\n')
        print(f'  {fam}.svgs: {len(lines)}')


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--cache', default=os.path.expanduser('~/.cache/forsitan-venefica'))
    ap.add_argument('--potrace', default='potrace')
    a = ap.parse_args()
    os.makedirs(a.cache, exist_ok=True)

    fonts = {k: TTFont(fetch(u, os.path.join(a.cache, os.path.basename(u)))) for k, u in FONTS.items()}
    STAGE = os.path.join(a.cache, 'staging')
    for d in (OUT, STAGE):
        if os.path.isdir(d):
            shutil.rmtree(d)
        os.makedirs(d)
    sym = [fonts['symbols'], fonts['symbols2']]
    bake_font_family(sym, HEAVENS, os.path.join(STAGE, 'heavens'))
    bake_font_family(sym, ALCHEMY, os.path.join(STAGE, 'alchemy'))
    bake_font_family([fonts['runic']], FUTHARK, os.path.join(STAGE, 'runes'))
    shutil.copy(fetch(OFL, os.path.join(a.cache, 'OFL.txt')), os.path.join(OUT, 'OFL.txt'))
    theban = trace_alphabet(a.cache, a.potrace, os.path.join(STAGE, 'theban'),
                            [f'File:Theban glyph {l}.svg' for l in THEBAN], {'Public domain'},
                            prep=lambda t: t.replace('style="fill:#59f', 'style="display:none;fill:#59f'))
    enochian = trace_alphabet(a.cache, a.potrace, os.path.join(STAGE, 'enochian'),
                              [f'File:Enochian - {l}.svg' for l in ENOCHIAN], {'CC BY-SA 4.0'})
    stars = trace_alphabet(a.cache, a.potrace, os.path.join(STAGE, 'stars'),
                           [f'File:Agrippa Behenian star {t}.svg' for t in STARS], {'CC BY 4.0'})
    staves = trace_alphabet(a.cache, a.potrace, os.path.join(STAGE, 'staves'), [f'File:{t}' for t in STAVES],
                            {'Public domain', 'CC0', 'CC BY 3.0', 'CC BY-SA 4.0'}, radius=STAVE_RADIUS)
    seals = trace_seals(a.cache, a.potrace, os.path.join(STAGE, 'goetia'))
    pack(STAGE, OUT)

    with open(os.path.join(OUT, 'SOURCES.md'), 'w') as f:
        f.write('# venefica symbols: sources\n\n'
                'Generated by `tools/panels/gen_venefica_symbols.py`; do not edit.\n\n'
                'Each `<family>.svgs` holds one SVG document a line; line N + 1 is symbol N.\n\n'
                '- `heavens`, `alchemy`: glyph outlines from Noto Sans Symbols and Noto Sans '
                'Symbols 2, and `runes` from Noto Sans Runic, Copyright 2022 The Noto Project Authors, licensed under the SIL '
                'Open Font License 1.1 (`OFL.txt`).\n'
                '- `theban`: the Theban alphabet, traced from the public-domain drawings on '
                'Wikimedia Commons (`Theban glyph X.svg`), letters in the order A B C D E F G H I K L M N '
                'O P Q R S T U X Y Z, then the end-of-sentence mark.\n'
                '- `enochian`: the Enochian alphabet, traced from drawings on Wikimedia Commons, '
                'licensed CC BY-SA 4.0 (https://creativecommons.org/licenses/by-sa/4.0/); the traced '
                'outlines are under the same licence:\n\n')
        for t, (url, lic, author) in enochian:
            f.write(f'  - [{t[5:]}](https://commons.wikimedia.org/wiki/{urllib.parse.quote(t.replace(" ", "_"))}) '
                    f'by {author or "unknown"} ({lic})\n')
        f.write('\n- `stars`: the sigils of the fifteen Behenian stars, after Agrippa\'s *De occulta '
                'philosophia* (1531), traced from drawings on Wikimedia Commons licensed CC BY 4.0 '
                '(https://creativecommons.org/licenses/by/4.0/):\n\n')
        for t, (url, lic, author) in stars:
            f.write(f'  - [{t[5:]}](https://commons.wikimedia.org/wiki/{urllib.parse.quote(t.replace(" ", "_"))}) '
                    f'by {author or "unknown"} ({lic})\n')
        f.write('\n- `staves`: Icelandic magical staves, traced from drawings on Wikimedia Commons under '
                'the licences given for each (CC BY 3.0: https://creativecommons.org/licenses/by/3.0/, '
                'CC BY-SA 4.0: https://creativecommons.org/licenses/by-sa/4.0/); a traced outline is under '
                'its source\'s licence:\n\n')
        for k, (t, (url, lic, author)) in enumerate(staves):
            f.write(f'  - {k:03d}: [{t[5:]}](https://commons.wikimedia.org/wiki/{urllib.parse.quote(t.replace(" ", "_"))}) '
                    f'by {author or "unknown"} ({lic})\n')
        f.write('\n- `goetia`: traced from the public-domain scans on Wikimedia Commons, '
                f'`{SEAL_CATEGORY}`, of the seals in *The Book of the Goetia of Solomon the King* '
                '(1904); symbol N is spirit N + 1:\n\n')
        for n, (title, url, lic) in sorted(seals.items()):
            f.write(f'  - {n:02d}: [{title[5:]}](https://commons.wikimedia.org/wiki/'
                    f'{urllib.parse.quote(title.replace(" ", "_"))}) ({lic})\n')
    print(f'wrote {os.path.relpath(OUT, ROOT)}')


if __name__ == '__main__':
    main()
