#!/usr/bin/env python3
"""Rewrite the Robin and the Blackbird of birds_eu.json from recordings.

    python tools/locus/write_songs.py <Turdus_merula_2 as a 48 kHz mono wav>

Needs numpy and scipy (a venv). Then run gen_birds.py.

Blackbird: the pitch and the loudness of a whole song are read off a public
domain recording (Wikimedia Commons, "Turdus merula 2.ogg", Southern Finland,
May 2007) and thinned into envelopes: the ridge of the spectrogram, followed
with a cost on every leap, cut where it falls silent. No audio is kept. A
blackbird joins the motifs it knows with other endings, so a phrase's first
half is also sung with the next ones' second half.

Robin: written here, to the figures measured on a recording under a licence
that does not suit copying from (its registers, lengths, rates and levels,
not its notes): two registers, 3-4.7 kHz and 7-8.7 kHz, in turn; high notes
held 200-400 ms or ticked every 90 ms; low ones 60-230 ms long that swing
8-15% some 25-45 times a second; phrases of about 2 s that start softly.
The second harmonic of both birds is 35-45 dB under the first.
"""
import json
import os
import random
import sys

import numpy as np
import scipy.io.wavfile as wavfile
from scipy import signal

JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "birds_eu.json")


def thin(x, y, eps):
    if len(x) < 3:
        return [0, len(x) - 1]
    d = np.abs(y - np.interp(x, [x[0], x[-1]], [y[0], y[-1]]))
    i = int(d.argmax())
    if d[i] < eps:
        return [0, len(x) - 1]
    return thin(x[:i + 1], y[:i + 1], eps) + [i + j for j in thin(x[i:], y[i:], eps)[1:]]


def ridge(x, sr, hop=96, win=480, lo=1300, hi=9000, reach=6, leap=14.0):
    x = signal.sosfiltfilt(signal.butter(4, [lo, hi + 500], "bp", fs=sr, output="sos"), x)
    fr, _, z = signal.stft(x, sr, nperseg=win, noverlap=win - hop, nfft=2048, boundary=None)
    p = 20 * np.log10(np.abs(z) + 1e-9)
    p -= p.max()
    a = np.searchsorted(fr, lo)
    q = np.clip(p[a:np.searchsorted(fr, hi)], -45, 0)
    m, n = q.shape
    score, back = q[:, 0].copy(), np.zeros((m, n), int)
    for i in range(1, n):
        val, arg = np.full(m, score.max() - leap), np.full(m, score.argmax())
        for d in range(-reach, reach + 1):
            s = np.full(m, -1e9)
            if d >= 0:
                s[d:] = score[:m - d]
            else:
                s[:d] = score[-d:]
            s = s - 0.25 * abs(d)
            up = s > val
            val[up], arg[up] = s[up], np.arange(m)[up] - d
        back[:, i] = arg
        score = val + q[:, i]
    k = np.zeros(n, int)
    k[-1] = score.argmax()
    for i in range(n - 1, 0, -1):
        k[i - 1] = back[k[i], i]
    k += a
    f = fr[k].astype(float)
    for i in range(n):
        l, c, r = p[k[i] - 1:k[i] + 2, i]
        if l - 2 * c + r < 0:
            f[i] += np.clip(0.5 * (l - r) / (l - 2 * c + r), -0.5, 0.5) * fr[1]
    return f, p[k, np.arange(n)], hop / sr


def blackbird(path):
    sr, x = wavfile.read(path)
    f, a, dt = ridge(x / 32768.0, sr)
    on = a > -30
    notes, phrases, last, i = {}, [], None, 0
    while i < len(on):
        if not on[i]:
            i += 1
            continue
        j = i
        while j < len(on) and on[j:j + 3].any():
            j += 1
        if (j - i) * dt >= 0.014:
            if last is None or (i - last) * dt > 1.0:
                phrases.append([])
            else:
                phrases[-1][-1][3] = round((i - last) * dt, 3)
            t, g = np.linspace(0, 1, j - i), 10 ** (a[i:j] / 20)
            h = signal.medfilt(f[i:j], 3)
            pk = g.max()
            name = "m%d_%d" % (len(phrases), len(phrases[-1]) + 1)
            fe, ae = [], [0, 0]
            for q in thin(t, np.log2(h), 0.025):
                fe += [round(float(t[q]), 3), int(round(h[q], -1))]
            for q in thin(t, g / pk, 0.07):
                ae += [round(0.02 + 0.96 * float(t[q]), 3), round(float(g[q] / pk), 2)]
            notes[name] = {"dur": round((j - i) * dt, 3), "freq": fe, "amp": ae + [1, 0]}
            phrases[-1].append([name, 1, round(float(pk), 3), 0])
            last = j
        i = j
    seqs = [{"seq": p} for p in phrases]
    cut = [len(p) // 2 for p in phrases]
    n = len(phrases)
    for k in range(n):
        for step in range(1, n):
            o = (k + step) % n
            head = [list(s) for s in phrases[k][:cut[k]]]
            seqs.append({"weight": 0.5, "seq": head + [list(s) for s in phrases[o][cut[o]:]]})
    return notes, seqs


def robin(seed=5):
    rng = random.Random(seed)
    notes = {}

    def put(kind, dur, freq, amp):
        name = "%s%d" % (kind, sum(k.startswith(kind) for k in notes) + 1)
        notes[name] = {"dur": round(dur, 3), "freq": freq, "amp": amp}

    def held(dur, f):
        # nearly level, with a small slow swing and a loudness that flutters
        fe, ae, n = [], [0, 0], max(4, int(dur / 0.03))
        for i in range(n + 1):
            t = i / n
            fe += [round(t, 3), int(f * (1 + 0.025 * rng.uniform(-1, 1) - 0.03 * t))]
            if 0 < i < n:
                ae += [round(t, 3), round(rng.uniform(0.45, 1), 2)]
        put("high", dur, fe, ae + [1, 0])

    def swing(dur, f0, f1, rate, depth):
        fe, ae = [], [0, 0]
        n = max(2, int(round(dur * rate * 2)))
        for i in range(n + 1):
            t = i / n
            s = depth * rng.uniform(0.6, 1.2) * (1 if i % 2 else -1)
            fe += [round(t, 3), int((f0 + (f1 - f0) * t) * (1 + s))]
            if i < n:
                ae += [round(t + 0.3 / n, 3), round(rng.uniform(0.7, 1), 2),
                       round(t + 0.85 / n, 3), round(rng.uniform(0.2, 0.6), 2)]
        put("swing", dur, fe, ae + [1, 0])

    for f in (8500, 7300, 7900, 8100, 7100):
        held(rng.uniform(0.2, 0.4), f)
    for f in (7300, 7900, 6900):
        put("tick", rng.uniform(0.02, 0.035), [0, int(f * 0.95), 0.4, int(f * 1.03), 1, int(f * 0.96)],
            [0, 0, 0.3, 1, 0.7, 0.8, 1, 0])
    for f0, f1 in ((4700, 4000), (3500, 3600), (4100, 3500), (3300, 4300), (4400, 3900), (3900, 4600),
                   (3600, 3000), (4500, 4400)):
        swing(rng.uniform(0.07, 0.23), f0, f1, rng.uniform(25, 45), rng.uniform(0.05, 0.12))
    for f0, f1 in ((4200, 2500), (5200, 3600), (4600, 3000)):
        put("fall", rng.uniform(0.04, 0.07), [0, f0, 0.5, int((f0 + f1) * 0.47), 1, f1], [0, 0, 0.2, 1, 0.7, 0.8, 1, 0])
    for f in (3500, 3050, 4050):
        # a leap onto a level note
        put("level", rng.uniform(0.12, 0.23), [0, int(f * 0.84), 0.12, int(f * 1.02), 0.6, f, 1, int(f * 1.03)],
            [0, 0, 0.1, 0.4, 0.2, 1, 0.55, 0.7, 0.75, 0.5, 1, 0])

    def some(kind):
        return rng.choice([k for k in notes if k.startswith(kind)])

    phrases = []
    for k in range(10):
        seq, length, high = [], 0.0, rng.random() < 0.6
        goal = rng.uniform(1.7, 2.6)
        while length < goal:
            r = rng.random()
            figure = []
            if high:
                if r < 0.45:
                    nm = some("tick")
                    figure = [(nm, rng.uniform(0.95, 1.05), 0.45, rng.uniform(0.05, 0.08)) for _ in range(rng.randint(3, 6))]
                else:
                    figure = [(some("high"), rng.uniform(0.96, 1.04), 0.45, 0.04) for _ in range(rng.randint(1, 2))]
            elif r < 0.3:
                nm, p = some("swing"), rng.uniform(0.93, 1.07)
                figure = [(nm, p * rng.uniform(0.98, 1.02), 0.7, 0.05) for _ in range(rng.randint(2, 4))]
            else:
                for _ in range(rng.randint(2, 4)):
                    figure.append((some(rng.choice(("swing", "swing", "level", "fall"))), rng.uniform(0.92, 1.08),
                                   rng.uniform(0.6, 1.0), rng.uniform(0.005, 0.06)))
            for nm, p, lv, gap in figure:
                soft = min(1.0, 0.25 + length / 0.8)
                seq.append([nm, round(p, 3), round(lv * soft, 2), round(gap, 3)])
                length += notes[nm]["dur"] + gap
            high = not high
        seq[-1][3] = 0
        phrases.append({"seq": seq})
    return notes, phrases


def main():
    lines = open(JSON).read().split("\n")
    data = json.loads("\n".join(lines))
    sp = {b["id"]: b for b in data["birds"]}
    b = sp["BLACKBIRD"]
    b["notes"], b["phrases"] = blackbird(sys.argv[1])
    b.update(source="traced by tools/locus/write_songs.py from a public domain recording, Turdus merula 2.ogg on "
                    "Wikimedia Commons: fluted motifs at 1.5-3 kHz, a quieter twitter after them, pauses of 3-6 s",
             partials=[[1, 1], [2, 0.012]], gap=[3.0, 5.8], stretch=0.05, wobble=0.01, level=1.88)
    r = sp["ROBIN"]
    r["notes"], r["phrases"] = robin()
    r.update(source="written by tools/locus/write_songs.py to figures measured on a recording: two registers in turn, "
                    "3-4.7 and 7-8.7 kHz, notes that swing 25-45 times a second, phrases of 2 s, pauses of 2-6 s",
             partials=[[1, 1], [2, 0.012]], gap=[2.5, 6.0], stretch=0.08, wobble=0.02, level=0.82)

    # the file's own style: a note, a phrase and a species' head on one line each
    def dump(v):
        return json.dumps(v, ensure_ascii=False)

    def block(s):
        out = ["    {", '      "id": %s, "density": %s, "name": %s,' % (dump(s["id"]), dump(s["density"]), dump(s["name"])),
               '      "source": %s,' % dump(s["source"]), '      "partials": %s,' % dump(s["partials"]), '      "notes": {']
        out.append(",\n".join("        %s: %s" % (dump(k), dump(v)) for k, v in s["notes"].items()))
        out += ["      },", '      "phrases": [']
        out.append(",\n".join("        %s" % dump(p) for p in s["phrases"]))
        rest = ["bout", "gap", "rest", "repeat", "stretch", "wobble", "level"]
        out += ["      ],", "      " + ", ".join("%s: %s" % (dump(k), dump(s[k])) for k in rest), "    }"]
        return "\n".join(out).split("\n")

    for s in (b, r):
        at = next(i for i, l in enumerate(lines) if l.startswith('      "id": "%s"' % s["id"])) - 1
        end = next(i for i in range(at, len(lines)) if lines[i].startswith("    }"))
        new = block(s)
        new[-1] = lines[end]
        lines[at:end + 1] = new
    json.loads("\n".join(lines))
    open(JSON, "w").write("\n".join(lines))


main()
