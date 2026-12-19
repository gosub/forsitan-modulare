#!/usr/bin/env python3
"""Trace a public-domain plate from Wikimedia Commons into panel art.

Each plate in PLATES names a file on Commons, the part of the scan to keep,
the grey that is ink, and where its trace goes. The script fetches the scan
once into a cache, refuses it unless Commons still marks it public domain,
crops it, paints over what is not the picture (a plate number), thresholds
it, traces it with potrace and writes the outlines in panel millimetres,
absolute M/C/L/Z (NanoSVG reads potrace's relative subpaths wrongly), sized
to the panel. Specks under a plate's `least` area are dropped: a dense
engraving is thinned so the controls stay readable over it, and NanoSVG
has fewer paths to fill.

The result is checked in, and the panel's own generator only reads it, so a
panel save fetches and traces nothing. Rerun this only to change a plate.

    ~/dl/audio/fonttools-venv/bin/python tools/panels/trace_plate.py farrago \\
        --potrace "nix shell --extra-experimental-features 'nix-command flakes' nixpkgs#potrace --command potrace"
"""

import argparse
import json
import os
import re
import shlex
import subprocess
import sys
import time
import urllib.parse
import urllib.request

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
UA = 'forsitan-panel-tools/1.0 (panel art generator)'
COMMONS = 'https://commons.wikimedia.org/w/api.php'
LICENCES = ('Public domain', 'No restrictions', 'CC0')

PLATES = {
    # Carolus Clusius, Rariorum alioquot stirpium per Hispanias observatarum
    # historia (Antwerp, Plantin, 1576), page 22, "Robur III": an oak branch
    # with a gall, a woodcut, scanned by the Biodiversity Heritage Library.
    'locus': dict(
        title=('File:Caroli Clusii Atrebat Rariorum alioquot stirpium per Hispanias '
               'observatarum historia (Page 22) BHL7813834.jpg'),
        credit=('Clusius, Rariorum stirpium per Hispanias observatarum historia (1576), p. 22,\n'
                '     "Robur III": public domain, via Wikimedia Commons / Biodiversity Heritage\n'
                '     Library'),
        cache='clusius-robur-iii.jpg',
        out='tools/panels/locus_plate.svg',
        width=81.28, height=128.5,
        scan_px=1000,
        crop=(0.16, 0.10, 0.95, 0.92),   # the branch, not the running head
        mask=[],
        threshold=55,
        turd=12,
        least=0.0,                       # an open woodcut: nothing to thin
        top=13.0, bottom=126.0,
    ),
    # J. C. Loudon, Arboretum et fruticetum britannicum (1844), fig. 1045: a
    # whole tree, weeping, from the Internet Archive's scan by way of Flickr,
    # "No restrictions" on Commons.
    'farrago': dict(
        title=('File:Arboretum et fruticetum britannicum, or - The trees and shrubs of Britain, '
               'native and foreign, hardy and half-hardy, pictorially and botanically delineated, '
               'and scientifically and popularly described (19131655473).jpg'),
        credit=('J. C. Loudon, Arboretum et fruticetum britannicum (1844), fig. 1045: '
                '"No restrictions", via Wikimedia Commons / Internet Archive'),
        cache='loudon-1045.jpg',
        out='tools/panels/farrago_plate.svg',
        width=81.28, height=128.5,
        scan_px=1200,                    # the scan's width to trace at
        crop=(0.0, 0.0, 1.0, 1.0),       # x0, y0, x1, y1 of the scan
        mask=[(0.10, 0.04, 0.25, 0.11)], # painted white: the figure number
        threshold=50,                    # % grey: the ink, not the paper
        turd=20,                         # potrace: specks under this many pixels go
        least=0.08,                      # mm^2: traced shapes smaller than this go
        top=11.0, bottom=118.0,          # mm: the trunk's foot just above the logo
    ),

    # The figures of adest's panel, each traced alone into a box of its own
    # (top 0) that tools/panels/gen_adest_panel.py moves into place. The sun
    # and the moon are from the woodcut on the title page of Basil Valentine,
    # Azoth, ou le moyen de faire l'or cache des philosophes (Paris, Moet,
    # 1659), where they flank the tree of the seven planets; the scan is
    # small, so it is enlarged before the threshold.
    'adest_sun': dict(
        title='File:Basile Valentin--Azoth--1659.jpg',
        credit=('Basil Valentine, Azoth (Paris, 1659), title page woodcut, the sun:\n'
                '     public domain, via Wikimedia Commons'),
        cache='azoth-1659.jpg',
        out='tools/panels/adest_sun.svg',
        width=22.0, height=22.0,
        scan_px=548,
        crop=(0.0, 0.412, 0.219, 0.559),
        mask=[],
        keep=(0.0985, 0.4906, 0.0967, 0.0682),  # the rays' own circle: no branch, no star
        threshold=55,
        turd=30,
        least=0.02,
        upscale=4,
        top=0.0, bottom=22.0,
    ),
    'adest_moon': dict(
        title='File:Basile Valentin--Azoth--1659.jpg',
        credit=('Basil Valentine, Azoth (Paris, 1659), title page woodcut, the moon:\n'
                '     public domain, via Wikimedia Commons'),
        cache='azoth-1659.jpg',
        out='tools/panels/adest_moon.svg',
        width=20.0, height=20.0,
        scan_px=548,
        crop=(0.7208, 0.4294, 0.9215, 0.5647),
        mask=[(0.738, 0.535, 0.813, 0.566)],  # the hat under the moon
        keep=(0.8212, 0.4971, 0.0849, 0.0524),  # the rays' outline: no branch
        threshold=55,
        turd=30,
        least=0.25,                      # specks of the hat left at the ellipse's edge
        upscale=4,
        top=0.0, bottom=20.0,
    ),
    # The ouroboros of the Chrysopoea of Cleopatra, after the copy in the
    # Codex Marcianus graecus 299 (10th/11th century), public domain; the
    # words inside it, "hen to pan", are painted out.
    'adest_ouroboros': dict(
        title='File:Chrysopoea of Cleopatra 1.png',
        credit=('The ouroboros of the Chrysopoea of Cleopatra (Codex Marcianus graecus 299):\n'
                '     public domain, via Wikimedia Commons'),
        cache='chrysopoea-ouroboros.png',
        out='tools/panels/adest_ouroboros.svg',
        width=40.0, height=36.0,
        scan_px=1817,
        crop=(0.0, 0.0, 1.0, 1.0),
        mask=[(0.29, 0.32, 0.68, 0.66)],
        threshold=50,
        turd=40,
        least=0.05,
        top=0.0, bottom=36.0,
    ),
}


def api(params):
    q = urllib.parse.urlencode(dict(params, format='json'))
    req = urllib.request.Request(COMMONS + '?' + q, headers={'User-Agent': UA})
    return json.load(urllib.request.urlopen(req, timeout=60))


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


def absolute(d, tf):
    """potrace's relative path, resolved to absolute points through `tf`.

    Returns the subpaths, each a list of (command, [points])."""
    toks = re.findall(r'[MmCcLlZz]|-?[0-9.]+', d)
    out, i, cmd = [], 0, None
    cx = cy = sx = sy = 0.0
    while i < len(toks):
        t = toks[i]
        if t in 'MmCcLlZz':
            cmd = t
            i += 1
            if cmd in 'Zz':
                out[-1].append(('Z', []))
                cx, cy = sx, sy
                continue
        rel = cmd.islower()
        if cmd in 'Mm':
            x, y = float(toks[i]), float(toks[i + 1])
            i += 2
            cx, cy = (cx + x, cy + y) if rel else (x, y)
            sx, sy = cx, cy
            out.append([('M', [tf(cx, cy)])])
            cmd = 'l' if rel else 'L'
        elif cmd in 'Ll':
            x, y = float(toks[i]), float(toks[i + 1])
            i += 2
            cx, cy = (cx + x, cy + y) if rel else (x, y)
            out[-1].append(('L', [tf(cx, cy)]))
        elif cmd in 'Cc':
            v = [float(t) for t in toks[i:i + 6]]
            i += 6
            if rel:
                v = [v[0] + cx, v[1] + cy, v[2] + cx, v[3] + cy, v[4] + cx, v[5] + cy]
            out[-1].append(('C', [tf(v[0], v[1]), tf(v[2], v[3]), tf(v[4], v[5])]))
            cx, cy = v[4], v[5]
    return out


def area(sub):
    """The area a subpath's end points enclose (shoelace), in mm^2."""
    pts = [p[-1] for c, p in sub if p]
    return 0.5 * abs(sum(x0 * y1 - x1 * y0 for (x0, y0), (x1, y1) in zip(pts, pts[1:] + pts[:1])))


def text(sub):
    return ''.join(c + ' '.join(f'{x:.2f} {y:.2f}' for x, y in p) for c, p in sub)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('plate', choices=sorted(PLATES))
    ap.add_argument('--potrace', default='potrace', help='the potrace command (may be a nix shell wrapper)')
    ap.add_argument('--cache', default=os.path.expanduser('~/.cache/forsitan-plates'))
    a = ap.parse_args()
    P = PLATES[a.plate]
    os.makedirs(a.cache, exist_ok=True)

    page = list(api(dict(action='query', titles=P['title'], prop='imageinfo',
                         iiprop='url|extmetadata', iiurlwidth=P['scan_px']))['query']['pages'].values())[0]
    ii = page['imageinfo'][0]
    lic = ii['extmetadata'].get('LicenseShortName', {}).get('value', '?')
    if lic not in LICENCES:
        raise SystemExit(f'{P["title"]} is "{lic}", not one of {LICENCES}')
    scan = fetch(ii.get('thumburl') or ii['url'], os.path.join(a.cache, P['cache']))

    pbm = os.path.join(a.cache, a.plate + '.pbm')
    traced = os.path.join(a.cache, a.plate + '.svg')
    w, h = (int(v) for v in subprocess.run(['magick', 'identify', '-format', '%w %h', scan],
                                           capture_output=True, text=True, check=True).stdout.split())
    draw = []
    for mx0, my0, mx1, my1 in P['mask']:
        draw += ['-draw', f'rectangle {int(mx0 * w)},{int(my0 * h)} {int(mx1 * w)},{int(my1 * h)}']
    if P.get('keep'):
        # only what is inside the ellipse is kept: a figure joined to its
        # neighbours (a branch into the sun's rays) is cut where its own
        # outline ends, not along a rectangle through it
        cx, cy, rx, ry = P['keep']
        draw += ['(', '+clone', '-fill', 'white', '-colorize', '100', '-fill', 'black', '-draw',
                 f'ellipse {cx * w:.1f},{cy * h:.1f} {rx * w:.1f},{ry * h:.1f} 0,360', ')',
                 '-compose', 'lighten', '-composite']
    x0, y0, x1, y1 = P['crop']
    geo = f'{int((x1 - x0) * w)}x{int((y1 - y0) * h)}+{int(x0 * w)}+{int(y0 * h)}'
    subprocess.run(['magick', scan, '-fill', 'white'] + draw +
                   ['-crop', geo, '+repage', '-colorspace', 'gray', '-normalize'] +
                   (['-filter', 'Lanczos', '-resize', f'{100 * P["upscale"]}%'] if P.get('upscale') else []) +
                   ['-threshold', f'{P["threshold"]}%', '-trim', '+repage', pbm], check=True)
    subprocess.run(shlex.split(a.potrace) + ['-s', '-t', str(P['turd']), '-O', '1.2', '-a', '1.0',
                                             '-o', traced, pbm], check=True)

    src = open(traced).read()
    vw, vh = (float(v) for v in re.search(r'viewBox="0 0 ([\d.]+) ([\d.]+)"', src).groups())
    tx, ty, kx, ky = (float(v) for v in re.search(
        r'<g transform="translate\(([^,]+),([^)]+)\) scale\(([^,]+),([^)]+)\)"', src).groups())
    W, top, bottom = P['width'], P['top'], P['bottom']
    s = min(W / vw, (bottom - top) / vh)
    ox, oy = (W - vw * s) / 2, bottom - vh * s

    def tf(x, y):
        return ox + s * (tx + kx * x), oy + s * (ty + ky * y)

    # a path is an outline and the holes in it: drop the small outlines, and
    # a hole with them; a small hole inside a kept outline goes too (filled)
    paths, kept, dropped = [], 0, 0
    for d in re.findall(r'<path d="([^"]+)"', src):
        subs = absolute(d, tf)
        keep = [sub for sub in subs if area(sub) >= P['least']]
        dropped += len(subs) - len(keep)
        kept += len(keep)
        if keep:
            paths.append(''.join(text(sub) for sub in keep))
    out = os.path.join(ROOT, P['out'])
    with open(out, 'w') as f:
        f.write(f'<!-- {P["credit"]}.\n     Traced by tools/panels/trace_plate.py {a.plate}, in panel mm. -->\n')
        f.write(f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}mm" height="{P["height"]}mm" '
                f'viewBox="0 0 {W} {P["height"]}">\n')
        for d in paths:
            f.write(f'<path d="{d}"/>\n')
        f.write('</svg>\n')
    print(f'wrote {P["out"]}: {len(paths)} paths, {kept} shapes kept, {dropped} dropped, '
          f'{os.path.getsize(out) // 1024} KB ({lic})')
    return 0


if __name__ == '__main__':
    sys.exit(main())
