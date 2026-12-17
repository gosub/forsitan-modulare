#!/usr/bin/env python3
"""Trace the botanical plate behind the locus panel into
tools/panels/locus_plate.svg.

The plate is an oak branch with a gall, "Robur III", a woodcut from Carolus
Clusius, Rariorum alioquot stirpium per Hispanias observatarum historia
(Antwerp, Plantin, 1576), page 22, scanned by the Biodiversity Heritage
Library and on Wikimedia Commons as a public-domain file. This script
fetches the scan once into a cache, refuses it unless Commons still marks it
public domain, crops away the running head, thresholds it and traces it with
potrace, then writes the outlines in panel millimetres, absolute M/C/L/Z
(NanoSVG reads potrace's relative subpaths wrongly), sized to the panel.

The result is checked in: tools/panels/gen_locus_panel.py, which the panel
editor runs on every save, only reads it, so a save fetches and traces
nothing. Rerun this only to change the plate.

    ~/dl/audio/fonttools-venv/bin/python tools/panels/gen_locus_plate.py \\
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
OUT = os.path.join(ROOT, 'tools', 'panels', 'locus_plate.svg')
UA = 'forsitan-panel-tools/1.0 (panel art generator)'
COMMONS = 'https://commons.wikimedia.org/w/api.php'
TITLE = ('File:Caroli Clusii Atrebat Rariorum alioquot stirpium per Hispanias '
         'observatarum historia (Page 22) BHL7813834.jpg')
LICENCES = ('Public domain', 'No restrictions', 'CC0')

WIDTH, HEIGHT = 81.28, 128.5
CROP = (0.16, 0.10, 0.95, 0.92)     # x0, y0, x1, y1 of the scan: the branch, not the running head
THRESHOLD = 55                      # % grey: the ink, not the paper or the print showing through
SCAN_PX = 1000                      # the scan's width to trace at: about 9 px a panel mm
TOP, BOTTOM = 13.0, 126.0           # mm: the branch stands between the title and the panel's foot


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
    """potrace's relative path, resolved to absolute M/C/L/Z through `tf`."""
    toks = re.findall(r'[MmCcLlZz]|-?[0-9.]+', d)
    out, i, cmd = [], 0, None
    cx = cy = sx = sy = 0.0

    def pt(x, y):
        X, Y = tf(x, y)
        return f'{X:.2f} {Y:.2f}'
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
            cmd = 'l' if rel else 'L'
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
    return ''.join(out)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--potrace', default='potrace', help='the potrace command (may be a nix shell wrapper)')
    ap.add_argument('--cache', default=os.path.expanduser('~/.cache/forsitan-locus'))
    a = ap.parse_args()
    os.makedirs(a.cache, exist_ok=True)

    page = list(api(dict(action='query', titles=TITLE, prop='imageinfo',
                         iiprop='url|extmetadata', iiurlwidth=SCAN_PX))['query']['pages'].values())[0]
    ii = page['imageinfo'][0]
    lic = ii['extmetadata'].get('LicenseShortName', {}).get('value', '?')
    if lic not in LICENCES:
        raise SystemExit(f'{TITLE} is "{lic}", not one of {LICENCES}')
    scan = fetch(ii.get('thumburl') or ii['url'], os.path.join(a.cache, 'clusius-robur-iii.jpg'))

    pbm = os.path.join(a.cache, 'plate.pbm')
    traced = os.path.join(a.cache, 'plate.svg')
    w, h = (int(v) for v in subprocess.run(['magick', 'identify', '-format', '%w %h', scan],
                                           capture_output=True, text=True, check=True).stdout.split())
    x0, y0, x1, y1 = CROP
    geo = f'{int((x1 - x0) * w)}x{int((y1 - y0) * h)}+{int(x0 * w)}+{int(y0 * h)}'
    subprocess.run(['magick', scan, '-crop', geo, '+repage', '-colorspace', 'gray', '-normalize',
                    '-threshold', f'{THRESHOLD}%', '-trim', '+repage', pbm], check=True)
    subprocess.run(shlex.split(a.potrace) + ['-s', '-t', '12', '-O', '1.2', '-a', '1.0', '-o', traced, pbm],
                   check=True)

    text = open(traced).read()
    vw, vh = (float(v) for v in re.search(r'viewBox="0 0 ([\d.]+) ([\d.]+)"', text).groups())
    tx, ty, kx, ky = (float(v) for v in re.search(
        r'<g transform="translate\(([^,]+),([^)]+)\) scale\(([^,]+),([^)]+)\)"', text).groups())
    s = min(WIDTH / vw, (BOTTOM - TOP) / vh)
    ox, oy = (WIDTH - vw * s) / 2, BOTTOM - vh * s

    def tf(x, y):
        return ox + s * (tx + kx * x), oy + s * (ty + ky * y)
    paths = [absolute(d, tf) for d in re.findall(r'<path d="([^"]+)"', text)]
    with open(OUT, 'w') as f:
        f.write('<!-- Clusius, Rariorum stirpium per Hispanias observatarum historia (1576), p. 22,\n'
                '     "Robur III": public domain, via Wikimedia Commons / Biodiversity Heritage\n'
                '     Library. Traced by tools/panels/gen_locus_plate.py, in panel mm. -->\n')
        f.write(f'<svg xmlns="http://www.w3.org/2000/svg" width="{WIDTH}mm" height="{HEIGHT}mm" '
                f'viewBox="0 0 {WIDTH} {HEIGHT}">\n')
        for d in paths:
            f.write(f'<path d="{d}"/>\n')
        f.write('</svg>\n')
    print(f'wrote {os.path.relpath(OUT, ROOT)}: {len(paths)} paths, {os.path.getsize(OUT) // 1024} KB '
          f'({lic})')
    return 0


if __name__ == '__main__':
    sys.exit(main())
