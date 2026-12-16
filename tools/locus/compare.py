#!/usr/bin/env python3
"""Compare a locus engine's render with the render of the Farnell patch it
re-implements (tools/locus/pd_render.py makes the reference).

Both files are read as WAV (16-bit, 32-bit float or int), mixed to mono and
brought to the same RMS, since the patch and the engine sit at different
levels; what is compared is the shape of the sound, not its loudness:
  - octave-band balance, 31.5 Hz to 16 kHz, in dB relative to the total
  - spectral centroid and its spread over time
  - the loudness envelope: crest factor, how much it moves (the standard
    deviation of 50 ms RMS in dB), and its modulation spectrum (which rates
    the loudness changes at: a rhythm shows as a peak)
  - with --png, the two spectrograms one above the other

Needs numpy, scipy (and matplotlib for --png), from a venv:
  ~/dl/audio/locus-venv/bin/python tools/locus/compare.py ref.wav ours.wav [--png out.png]
"""
import struct
import sys

import numpy as np


def read_wav(path):
    d = open(path, "rb").read()
    i, fmt, data = 12, None, None
    while i < len(d):
        cid = d[i:i + 4]
        n = struct.unpack("<I", d[i + 4:i + 8])[0]
        if cid == b"fmt ":
            tag, ch, sr, _, _, bits = struct.unpack("<HHIIHH", d[i + 8:i + 24])
            if tag == 0xFFFE:  # extensible: the real tag is in the subformat
                tag = struct.unpack("<H", d[i + 32:i + 34])[0]
            fmt = (tag, ch, sr, bits)
        elif cid == b"data":
            data = d[i + 8:i + 8 + n]
            break
        i += 8 + n + (n & 1)
    tag, ch, sr, bits = fmt
    if tag == 3:
        x = np.frombuffer(data, dtype="<f4" if bits == 32 else "<f8")
    elif bits == 16:
        x = np.frombuffer(data, dtype="<i2") / 32768.0
    elif bits == 32:
        x = np.frombuffer(data, dtype="<i4") / 2147483648.0
    else:
        raise SystemExit("unsupported WAV: %s" % (fmt,))
    x = x.reshape(-1, ch).astype(np.float64).mean(axis=1)
    return x, sr


def analyse(x, sr):
    from scipy import signal
    x = x / (np.sqrt(np.mean(x * x)) + 1e-12)
    f, p = signal.welch(x, sr, nperseg=8192)
    tot = p.sum()
    bands = []
    for c in 31.5 * 2.0 ** np.arange(10):
        m = (f >= c / np.sqrt(2)) & (f < c * np.sqrt(2))
        bands.append(10 * np.log10(p[m].sum() / tot + 1e-12))
    hop = int(0.05 * sr)
    n = len(x) // hop
    frames = x[: n * hop].reshape(n, hop)
    rms = np.sqrt(np.mean(frames ** 2, axis=1)) + 1e-9
    db = 20 * np.log10(rms)
    live = db > db.max() - 60
    spec = np.abs(np.fft.rfft(frames * np.hanning(hop), axis=1)) ** 2
    ff = np.fft.rfftfreq(hop, 1 / sr)
    cen = (spec * ff).sum(axis=1) / (spec.sum(axis=1) + 1e-12)
    env = rms - rms.mean()
    em = np.abs(np.fft.rfft(env)) ** 2
    ef = np.fft.rfftfreq(len(env), 0.05)
    keep = (ef > 0.1) & (ef < 10)
    peak = ef[keep][np.argmax(em[keep])] if keep.any() else 0
    return {
        "bands": bands,
        "centroid": float(np.median(cen[live])) if live.any() else 0.0,
        "centroid_spread": float(np.std(cen[live])) if live.any() else 0.0,
        "crest_db": float(20 * np.log10(np.max(np.abs(x)) + 1e-12)),
        "env_std_db": float(np.std(db[live])) if live.any() else 0.0,
        "silent_share": float(1 - live.mean()),
        "env_peak_hz": float(peak),
    }


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    png = None
    if "--png" in sys.argv:
        png = sys.argv[sys.argv.index("--png") + 1]
        args.remove(png)
    if len(args) != 2:
        print(__doc__)
        sys.exit(2)
    (a, sra), (b, srb) = read_wav(args[0]), read_wav(args[1])
    A, Bn = analyse(a, sra), analyse(b, srb)
    print("%-26s %10s %10s" % ("", "reference", "ours"))
    labels = ["31", "63", "125", "250", "500", "1k", "2k", "4k", "8k", "16k"]
    for k, lab in enumerate(labels):
        print("%-26s %10.1f %10.1f" % ("band %s Hz (dB of total)" % lab,
                                        A["bands"][k], Bn["bands"][k]))
    for key, lab in (("centroid", "centroid Hz"),
                     ("centroid_spread", "centroid spread Hz"),
                     ("crest_db", "crest dB over RMS"),
                     ("env_std_db", "loudness movement dB"),
                     ("silent_share", "share below -60 dB"),
                     ("env_peak_hz", "loudness moves at Hz")):
        print("%-26s %10.2f %10.2f" % (lab, A[key], Bn[key]))
    dist = float(np.sqrt(np.mean((np.array(A["bands"]) - np.array(Bn["bands"])) ** 2)))
    print("%-26s %10.2f" % ("band balance distance dB", dist))
    if png:
        import matplotlib
        matplotlib.use("Agg")
        import matplotlib.pyplot as plt
        fig, ax = plt.subplots(2, 1, figsize=(12, 7), sharex=True)
        for k, (x, sr, name) in enumerate(((a, sra, "reference"), (b, srb, "ours"))):
            ax[k].specgram(x, NFFT=2048, Fs=sr, noverlap=1536, cmap="magma",
                           vmin=-140)
            ax[k].set_ylim(0, min(16000, sr / 2))
            ax[k].set_title(name)
        fig.tight_layout()
        fig.savefig(png, dpi=80)
        print(png)


if __name__ == "__main__":
    main()
