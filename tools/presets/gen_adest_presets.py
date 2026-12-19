#!/usr/bin/env python3
"""Write adest's factory presets.

    python3 tools/presets/gen_adest_presets.py

The sixteen snapshots the Paradox firmware ships (MIT), read from the table in
src/adest/adest.hpp so they are written down once. A preset is every knob plus
the twelve seeds: the seeds are what make a snapshot sound as it does, and
they go in the preset's data, where loading it draws no new ones. MIX is left
at 0 (the voices into the reverb), as the firmware leaves it alone on a load.

The firmware numbers its snapshots; here each is named after an alchemist,
in the Latin form they wrote under or are cited by, matched loosely to the
sound (see NAMES).
"""
import json
import os
import re

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, '..', '..'))
HEADER = os.path.join(ROOT, 'src', 'adest', 'adest.hpp')
OUT = os.path.join(ROOT, 'presets', 'adest')

# param ids, from src/adest.cpp
VAR0, RND0 = 0, 6
SIZE, ASYM, DECAY, MIX, HP, LP = 12, 13, 14, 15, 16, 17

# In the firmware's order; the first is the module's default.
NAMES = [
    'basilius',     # Basilius Valentinus, whose Azoth the panel is after
    'hermes',       # Hermes Trismegistus
    'paracelsus',
    'morienus',     # Morienus, the hermit who taught Khalid ibn Yazid
    'geber',        # Jabir ibn Hayyan
    'cleopatra',    # of the Chrysopoea, whose ouroboros is on the panel
    'zosimus',      # Zosimos of Panopolis
    'kelley',       # Edward Kelley
    'philalethes',  # Eirenaeus Philalethes
    'lullus',       # Ramon Llull, or the alchemist who wrote as him
    'flamel',       # Nicolas Flamel
    'khunrath',     # Heinrich Khunrath
    'sendivogius',  # Michael Sendivogius
    'rhazes',       # Abu Bakr al-Razi
    'maier',        # Michael Maier, Atalanta fugiens: alchemy set as fugues
    'fulcanelli',
]


def snapshots():
    text = open(HEADER).read()
    body = text[text.index('kSnapshots[kNumSnapshots] = {'):]
    body = body[:body.index('};')]
    rows = re.findall(r'\{\{(.*?\})\},\s*([-\d.f,\s]+)\}', body)
    out = []
    for chans, rest in rows:
        ch = [tuple(int(x) for x in c.split(','))
              for c in re.findall(r'\{([\d,\s]+)\}', chans)]
        nums = [float(x.strip().rstrip('f')) for x in rest.split(',') if x.strip()]
        assert len(ch) == 6 and len(nums) == 5, (chans, rest)
        out.append((ch, nums))
    assert len(out) == 16 == len(NAMES), len(out)
    return out


def main():
    version = json.load(open(os.path.join(ROOT, 'plugin.json')))['version']
    os.makedirs(OUT, exist_ok=True)
    for old in os.listdir(OUT):
        if old.endswith('.vcvm'):
            os.remove(os.path.join(OUT, old))
    for i, (ch, (size, asym, decay, hp, lp)) in enumerate(snapshots()):
        values = {}
        for c, (var, rnd, _, _) in enumerate(ch):
            values[VAR0 + c] = var
            values[RND0 + c] = rnd
        values.update({SIZE: size, ASYM: asym, DECAY: decay, MIX: 0.0, HP: hp, LP: lp})
        preset = {
            'plugin': 'forsitan',
            'model': 'adest',
            'version': version,
            'params': [{'value': float(values[k]), 'id': k} for k in sorted(values)],
            'data': {'seeds': [[bs1, bs2] for (_, _, bs1, bs2) in ch]},
        }
        path = os.path.join(OUT, '%02d_%s.vcvm' % (i + 1, NAMES[i]))
        with open(path, 'w') as f:
            json.dump(preset, f, indent=2)
            f.write('\n')
    print('wrote 16 presets to', os.path.relpath(OUT, ROOT))


if __name__ == '__main__':
    main()
