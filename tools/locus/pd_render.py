#!/usr/bin/env python3
"""Render one of Farnell's Designing Sound patches to a WAV, headless.

The patches are the reference for locus's engines (doc/design/locus.md):
each engine is a C++ re-implementation of a patch's signal flow, and this
renders the original so the two can be compared by ear and by measurement.
The patches are not in this repository and are not distributed with it;
they come from the book's code archive (MIT Press), whose path is given on
the command line.

What it does to a copy of the patch, in a temporary directory:
  - every dac~ becomes a capture object writing a 32-bit stereo WAV
    (mono dac~ is written to both channels);
  - every GUI control (hsl, vsl, tgl, bng, nbx, hradio, vradio) is given a
    receive name, c0, c1, ... in file order, so a script can move it;
  - a driver patch plays the script: lines of "<seconds> <control> <value>",
    or "<seconds> <control> bang", then stops the file and quits.

Pd runs with -batch: no sound card, as fast as the CPU allows, logical time
exact. Pd itself comes from nix:
  nix shell --extra-experimental-features 'nix-command flakes' \\
      nixpkgs#puredata --command python3 tools/locus/pd_render.py ...

  pd_render.py list  <book-dir> <patch.pd>          the controls and their ranges
  pd_render.py render <book-dir> <patch.pd> <out.wav> <seconds> [script]
script: a file, or "-" for stdin, or inline with ";" between events, e.g.
  "0 c0 0.2; 3 c0 0.8; 6 c0 0.1"
"""
import os
import re
import shutil
import subprocess
import sys
import tempfile

GUI = {
    # name: index of the receive-name field among the object's arguments
    "hsl": 7, "vsl": 7, "tgl": 3, "bng": 5, "nbx": 7,
    "hradio": 5, "vradio": 5, "hdl": 5, "vdl": 5,
}
RANGE = {"hsl": (2, 3), "vsl": (2, 3), "nbx": (2, 3)}


def statements(text):
    """Split a .pd file into statements, keeping escaped semicolons."""
    out, cur = [], []
    i = 0
    while i < len(text):
        c = text[i]
        if c == "\\" and i + 1 < len(text):
            cur.append(text[i:i + 2])
            i += 2
            continue
        if c == ";":
            out.append("".join(cur).strip())
            cur = []
        else:
            cur.append(c)
        i += 1
    if "".join(cur).strip():
        out.append("".join(cur).strip())
    return out


def rewrite(text):
    """Return the patched text and the list of controls."""
    controls = []
    res = []
    for st in statements(text):
        toks = st.split()
        if len(toks) >= 5 and toks[0] == "#X" and toks[1] == "obj":
            cls = toks[4]
            args = toks[5:]
            if cls == "dac~":
                toks = toks[:4] + ["capdacm~" if len(args) == 1 else "capdac~"]
            elif cls in GUI and len(args) > GUI[cls]:
                k = GUI[cls]
                name = "c%d" % len(controls)
                label = ""
                if len(args) > k + 1:
                    label = args[k + 1] if args[k + 1] != "empty" else ""
                lo, hi = (None, None)
                if cls in RANGE:
                    a, b = RANGE[cls]
                    try:
                        lo, hi = float(args[a]), float(args[b])
                    except ValueError:
                        pass
                controls.append((name, cls, label, lo, hi))
                args[k] = name
                toks = toks[:5] + args
        res.append(" ".join(toks))
    return ";\n".join(res) + ";\n", controls


CAPDAC = """#N canvas 0 0 300 200 10;
#X obj 10 10 inlet~;
#X obj 80 10 inlet~;
#X obj 10 120 writesf~ 2;
#X obj 160 10 r capdac;
#X connect 0 0 2 0;
#X connect 1 0 2 1;
#X connect 3 0 2 0;
"""
# a one-channel dac~ ("dac~ 1"): the same signal on both sides
CAPDACM = """#N canvas 0 0 300 200 10;
#X obj 10 10 inlet~;
#X obj 10 120 writesf~ 2;
#X obj 160 10 r capdac;
#X connect 0 0 1 0;
#X connect 0 0 1 1;
#X connect 2 0 1 0;
"""


def driver(out, seconds, events):
    lines = ["0 capdac open -bytes 4 %s" % out, "0 capdac start", "0 pd dsp 1"]
    lines += ["%g %s %s" % e for e in events]
    lines += ["%g capdac stop" % seconds, "%g pd quit" % (seconds + 0.01)]
    # qlist lines are "<ms since the previous line> <receiver> <message>"
    timed = []
    for ln in lines:
        t, rest = ln.split(" ", 1)
        timed.append((float(t), rest))
    timed.sort(key=lambda x: x[0])
    q, last = [], 0.0
    for t, rest in timed:
        q.append("%g %s;" % ((t - last) * 1000.0, rest))
        last = t
    return "\n".join(q) + "\n"


def parse_script(s):
    if s is None:
        return []
    if s == "-":
        s = sys.stdin.read()
    elif os.path.exists(s):
        s = open(s).read()
    ev = []
    for part in re.split(r"[;\n]", s):
        p = part.split()
        if len(p) >= 3:
            ev.append((float(p[0]), p[1], " ".join(p[2:])))
    return ev


def main():
    if len(sys.argv) < 4:
        print(__doc__)
        sys.exit(2)
    cmd, book, patch = sys.argv[1], sys.argv[2], sys.argv[3]
    src = os.path.join(book, patch)
    text, controls = rewrite(open(src, encoding="latin-1").read())
    if cmd == "list":
        for name, cls, label, lo, hi in controls:
            rng = "" if lo is None else " %g..%g" % (lo, hi)
            print("%-4s %-6s %s%s" % (name, cls, label, rng))
        return
    out = os.path.abspath(sys.argv[4])
    seconds = float(sys.argv[5])
    events = parse_script(sys.argv[6] if len(sys.argv) > 6 else None)
    tmp = tempfile.mkdtemp(prefix="pdr")
    try:
        pdir = os.path.dirname(src)
        work = os.path.join(tmp, "p")
        shutil.copytree(pdir, work, copy_function=shutil.copyfile)
        for root, dirs, files in os.walk(work):  # the archive is read-only
            os.chmod(root, 0o755)
            for f in files:
                os.chmod(os.path.join(root, f), 0o644)
        name = os.path.basename(src)
        open(os.path.join(work, name), "w", encoding="latin-1").write(text)
        open(os.path.join(work, "capdac~.pd"), "w").write(CAPDAC)
        open(os.path.join(work, "capdacm~.pd"), "w").write(CAPDACM)
        q = os.path.join(work, "drive.txt")
        open(q, "w").write(driver(out, seconds, events))
        drv = ("#N canvas 0 0 200 200 10;\n#X obj 10 10 loadbang;\n"
               "#X msg 10 40 read drive.txt \\, bang;\n#X obj 10 70 qlist;\n"
               "#X connect 0 0 1 0;\n#X connect 1 0 2 0;\n")
        open(os.path.join(work, "zz_drive.pd"), "w").write(drv)
        args = ["pd", "-nogui", "-batch", "-r", "48000", "-stderr",
                "-path", work]
        for extra in ("ABSTRACTIONS", "PD-COMMON"):
            if os.path.isdir(os.path.join(book, extra)):
                args += ["-path", os.path.join(book, extra)]
        args += ["-open", os.path.join(work, name),
                 "-open", os.path.join(work, "zz_drive.pd")]
        r = subprocess.run(args, cwd=work, capture_output=True, text=True,
                           timeout=600)
        err = [l for l in r.stderr.splitlines() if "error" in l.lower()
               or "couldn't create" in l]
        for l in err[:20]:
            print("pd:", l, file=sys.stderr)
        if not os.path.exists(out):
            print("no output written", file=sys.stderr)
            sys.exit(1)
        print(out)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == "__main__":
    main()
