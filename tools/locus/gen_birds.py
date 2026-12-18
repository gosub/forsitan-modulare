#!/usr/bin/env python3
"""Write src/locus/birds_data.hpp, the species tables of locus Birds and Frogs.

    python3 tools/locus/gen_birds.py <path/to/animals.scm> [-o src/locus/birds_data.hpp]

Two inputs:

- animals.scm from the Snd source, Bill Schottstaedt's renderings of animal
  calls in CLM, built from sonograms. Snd's licence (COPYING in its source)
  is permissive: use, copy, modify and distribute for any purpose. Its path
  is given on the command line; nothing of it is kept in this repository
  but the numbers this script writes into the header.
- tools/locus/birds_eu.json, our own file: the species, how each note is
  wired, the phrases and the singing behaviour. Species without an
  animals.scm model are written there by hand.

What is read from animals.scm. Every animal there is its own small program,
so this script does not run Scheme. It reads each (define-animal ...) form
as an s-expression and collects its let bindings:

- (name (make-env '(x y ...) :duration d :scaler s :offset o :base b)):
  an envelope. Hz->radians is read as the identity, so the scaler and
  offset stay in Hz. x is renormalised to 0..1 over the note. A :base other
  than 1 makes CLM's exponential segments; those are resampled here into
  straight ones (8 per segment), with CLM's rule: y is normalised over the
  envelope's range, interpolated as log(1 + (base - 1) v) and mapped back.
- (name (make-pulsed-env '(x y ...) dur freq)): the shape of one pulse.
- (name (make-polywave f '(k a ...))), (make-oscil f), (make-rcos f ...),
  and the like: a carrier, its frequency and, for a polywave, its partials.
- (name (make-rand-interp rate amp)): a random line segment generator, read
  as a rate and an amount (Hz when wrapped in hz->radians).
- (name number-or-arithmetic): a numeric binding such as (dur 0.42) or
  (pitch 277), usable by the others.

Expressions understood: numbers (rationals too), symbols bound as above or
by the JSON's "args", pi, + - * /, list, quote, hz->radians,
seconds->samples (both as identity) and normalize-partials. How the pieces
combine into a sound is in the per-sample loop of each function; that is
read by eye and stated in the JSON (which envelope is the frequency, which
generator jitters it, where partials were folded).
"""

import argparse
import json
import math
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))

MAX_PARTIALS = 8


# ---------------------------------------------------------------- Scheme

class Sym(str):
    pass


def tokenize(text):
    # block comments #| ... |# (not nested in animals.scm)
    text = re.sub(r"#\|.*?\|#", " ", text, flags=re.S)
    toks = []
    i, n = 0, len(text)
    while i < n:
        c = text[i]
        if c.isspace():
            i += 1
        elif c == ";":
            while i < n and text[i] != "\n":
                i += 1
        elif c in "()":
            toks.append(c)
            i += 1
        elif c == "'":
            toks.append("'")
            i += 1
        elif c == '"':
            j = i + 1
            while j < n and text[j] != '"':
                j += 2 if text[j] == "\\" else 1
            toks.append(("str", text[i + 1:j]))
            i = j + 1
        else:
            j = i
            while j < n and not text[j].isspace() and text[j] not in "()';\"":
                j += 1
            toks.append(text[i:j])
            i = j
    return toks


def atom(t):
    if isinstance(t, tuple):
        return t[1]
    try:
        if "/" in t and not t.startswith("/") and t.count("/") == 1:
            a, b = t.split("/")
            return float(a) / float(b)
        return float(t)
    except ValueError:
        return Sym(t)


def parse(toks):
    out, stack = [], []
    cur = out
    quote_pending = []
    i = 0
    for t in toks:
        if t == "(":
            stack.append((cur, quote_pending))
            cur, quote_pending = [], []
        elif t == ")":
            done = cur
            cur, quote_pending = stack.pop()
            cur.append(done)
            _close_quotes(cur)
        elif t == "'":
            cur.append(Sym("'"))
        else:
            cur.append(atom(t))
            _close_quotes(cur)
    return out


def _close_quotes(cur):
    # 'x -> (quote x)
    while len(cur) >= 2 and isinstance(cur[-2], Sym) and cur[-2] == "'":
        x = cur.pop()
        cur.pop()
        cur.append([Sym("quote"), x])


def walk(form, fn):
    if isinstance(form, list):
        fn(form)
        for f in form:
            walk(f, fn)


def animals(forms):
    """name -> {"bind": {sym: expr}} for every define-animal."""
    found = {}

    def visit(f):
        if f and f[0] == "define-animal" and isinstance(f[1], list):
            name = str(f[1][0])
            bind = {}

            def b(g):
                if len(g) == 2 and isinstance(g[0], Sym) and not isinstance(g[1], Sym):
                    if g[0] not in bind:
                        bind[str(g[0])] = g[1]

            for body in f[2:]:
                walk(body, b)
            found[name] = bind

    for f in forms:
        walk(f, visit)
    return found


class Ev:
    def __init__(self, bind, args):
        self.bind, self.args = bind, dict(args)
        self.args.setdefault("amp", 1.0)
        self.args.setdefault("amp1", 1.0)

    def __call__(self, e):
        if isinstance(e, float):
            return e
        if isinstance(e, Sym):
            if e in self.args:
                return float(self.args[e])
            if e == "pi":
                return math.pi
            if e in self.bind:
                return self(self.bind[e])
            raise ValueError("unbound symbol %s" % e)
        if isinstance(e, list):
            h = e[0]
            if h == "quote":
                return self.literal(e[1])
            a = [self(x) for x in e[1:]]
            if h in ("hz->radians", "seconds->samples"):
                return a[0]
            if h == "*":
                return math.prod(a)
            if h == "+":
                return sum(a)
            if h == "-":
                return -a[0] if len(a) == 1 else a[0] - sum(a[1:])
            if h == "/":
                return 1.0 / a[0] if len(a) == 1 else a[0] / math.prod(a[1:])
            if h == "list":
                return a
            if h == "normalize-partials":
                p = a[0]
                s = sum(abs(p[i + 1]) for i in range(0, len(p), 2))
                return [p[i] if i % 2 == 0 else p[i] / s for i in range(len(p))]
            raise ValueError("cannot evaluate (%s ...)" % h)
        raise ValueError("cannot evaluate %r" % (e,))

    def literal(self, x):
        if isinstance(x, list):
            return [self.literal(y) for y in x]
        return x

    def make(self, name):
        """A make-* binding as (kind, positional values, keyword values)."""
        e = self.bind.get(name)
        if not (isinstance(e, list) and isinstance(e[0], Sym) and e[0].startswith("make-")):
            raise ValueError("%s is not a make-* binding" % name)
        pos, kw = [], {}
        i = 1
        while i < len(e):
            x = e[i]
            if isinstance(x, Sym) and x.startswith(":"):
                kw[x[1:]] = self(e[i + 1])
                i += 2
            else:
                try:
                    pos.append(self(x))
                except ValueError:
                    pos.append(None)  # e.g. mus-chebyshev-second-kind
                i += 1
        return str(e[0]), pos, kw


# ---------------------------------------------------------------- envelopes

def norm_env(pts, base=1.0):
    """Flat x y list -> flat list with x on 0..1, exponential segments
    resampled into straight ones."""
    xs, ys = pts[0::2], pts[1::2]
    x0, x1 = xs[0], xs[-1]
    xs = [(x - x0) / (x1 - x0) for x in xs]
    if base == 1.0 or base <= 0.0:
        return [v for p in zip(xs, ys) for v in p]
    lo, hi = min(ys), max(ys)
    if hi == lo:
        return [v for p in zip(xs, ys) for v in p]
    def fwd(y):
        return math.log(1.0 + (base - 1.0) * (y - lo) / (hi - lo))
    def back(p):
        return lo + (hi - lo) * (math.exp(p) - 1.0) / (base - 1.0)
    out = [xs[0], ys[0]]
    for k in range(1, len(xs)):
        pa, pb = fwd(ys[k - 1]), fwd(ys[k])
        for s in range(1, 9):
            f = s / 8.0
            out += [xs[k - 1] + (xs[k] - xs[k - 1]) * f, back(pa + (pb - pa) * f)]
    return out


def simplify(pts):
    """Drop points whose neighbours already put them on a straight line."""
    xs, ys = pts[0::2], pts[1::2]
    keep = [0]
    for k in range(1, len(xs) - 1):
        a, b = keep[-1], k + 1
        if xs[b] == xs[a]:
            keep.append(k)
            continue
        y = ys[a] + (ys[b] - ys[a]) * (xs[k] - xs[a]) / (xs[b] - xs[a])
        span = max(1e-9, max(ys) - min(ys))
        if abs(y - ys[k]) > 1e-3 * span:
            keep.append(k)
    keep.append(len(xs) - 1)
    return [v for k in keep for v in (xs[k], ys[k])]


# ---------------------------------------------------------------- notes

class Note:
    def __init__(self):
        self.dur = 0.1
        self.freq = None      # flat list, x 0..1
        self.f_off = 0.0
        self.f_scale = 1.0
        self.amp = None
        self.gain = 1.0
        self.partials = [[1.0, 1.0]]
        self.jitter = [0.0, 0.0]   # rate, Hz
        self.rough = [0.0, 0.0]    # depth, rate
        self.fm = [0.0, 0.0, 0.0]  # ratio, Hz rate, Hz deviation
        self.pulse_rate = 0.0
        self.pulse_duty = 1.0
        self.pulse_env = None
        self.pulse_freq = None
        self.pulse_freq_scale = 0.0
        self.tract = [0.0, 1.0, 0.0]


def env_from(ev, spec, what):
    """A frequency-like envelope: (points, offset, scale). spec is a binding
    name or {"points": [...], "scale": s, "offset": o}."""
    if isinstance(spec, list):
        return norm_env(spec), 0.0, 1.0
    if isinstance(spec, dict):
        return norm_env(spec["points"]), spec.get("offset", 0.0), spec.get("scale", 1.0)
    kind, pos, kw = ev.make(spec)
    if kind == "make-pulsed-env":  # (make-pulsed-env env dur freq): the shape of one pulse
        return norm_env(pos[0]), 0.0, 1.0
    if kind != "make-env":
        raise ValueError("%s: %s is %s, not an envelope" % (what, spec, kind))
    return norm_env(pos[0], kw.get("base", 1.0)), kw.get("offset", 0.0), kw.get("scale", kw.get("scaler", 1.0))


def carrier(ev, name):
    kind, pos, kw = ev.make(name)
    f = pos[0] if pos and pos[0] is not None else 0.0
    parts = [[1.0, 1.0]]
    if kind == "make-polywave" and len(pos) > 1 and isinstance(pos[1], list):
        p = pos[1]
        parts = [[p[i], p[i + 1]] for i in range(0, len(p), 2)]
    return f, parts


def rand_interp(ev, name):
    kind, pos, kw = ev.make(name)
    if kind != "make-rand-interp":
        raise ValueError("%s is %s, not make-rand-interp" % (name, kind))
    return pos[0], (pos[1] if len(pos) > 1 else 1.0)


def build_note(spec, sp, scm, label):
    n = Note()
    ev = None
    if "scm" in spec:
        if spec["scm"] not in scm:
            raise SystemExit("%s: no (define-animal (%s ...)) in animals.scm" % (label, spec["scm"]))
        ev = Ev(scm[spec["scm"]], sp.get("args", {}))
    def num(v):
        return ev(Sym(v)) if isinstance(v, str) else float(v)

    n.dur = num(spec["dur"])
    n.gain = spec.get("gain", 1.0)
    base = 0.0
    if "carrier" in spec:
        base, n.partials = carrier(ev, spec["carrier"])
    if "partials" in spec:
        n.partials = spec["partials"]
    elif "carrier" not in spec:
        n.partials = sp.get("partials", [[1, 1]])
    base += spec.get("base", 0.0)
    if "freq" in spec:
        n.freq, off, sc = env_from(ev, spec["freq"], label)
        n.f_off, n.f_scale = off + base, sc
    else:
        n.freq, n.f_off, n.f_scale = None, base, 0.0
    a, _, _ = env_from(ev, spec["amp"], label)
    peak = max(abs(y) for y in a[1::2])
    n.amp = [v / peak if i % 2 else v for i, v in enumerate(a)]
    j = spec.get("jitter")
    if isinstance(j, str):
        n.jitter = list(rand_interp(ev, j))
    elif j:
        n.jitter = [float(j[0]), float(j[1])]
    r = spec.get("rough")
    if isinstance(r, dict):
        rate, _ = rand_interp(ev, r["gen"])
        n.rough = [r["depth"], rate]
    elif r:
        n.rough = [float(r[0]), float(r[1])]
    if "fm" in spec:
        n.fm = [float(x) for x in spec["fm"]]
    p = spec.get("pulse")
    if p:
        n.pulse_rate = num(p["rate"])
        n.pulse_duty = float(p.get("duty", 1.0))
        e = p["env"]
        if isinstance(e, str):
            n.pulse_env, _, _ = env_from(ev, e, label)
            pk = max(abs(y) for y in n.pulse_env[1::2])
            n.pulse_env = [v / pk if i % 2 else v for i, v in enumerate(n.pulse_env)]
        else:
            n.pulse_env = norm_env(e)
        if "freq" in p:
            n.pulse_freq, off, n.pulse_freq_scale = env_from(ev, p["freq"], label)
    if "tract" in spec:
        n.tract = [float(x) for x in spec["tract"]]
    n.partials = [[float(k), float(w)] for k, w in n.partials][:MAX_PARTIALS]
    s = sum(abs(w) for _, w in n.partials)
    n.partials = [[k, w / s] for k, w in n.partials]
    return n


# ---------------------------------------------------------------- output

class Table:
    def __init__(self):
        self.x, self.y = [], []

    def add(self, pts):
        if pts is None:
            return (0, 0)
        pts = simplify(pts)
        at = len(self.x)
        self.x += pts[0::2]
        self.y += pts[1::2]
        return (at, len(pts) // 2)


def fl(v):
    s = "%.6g" % v
    if "e" not in s and "." not in s:
        s += ".0"
    return s + "f"


def env_at(n, t):
    """Value of a normalised flat envelope at t (for the metadata)."""
    xs, ys = n[0::2], n[1::2]
    for k in range(1, len(xs)):
        if t <= xs[k]:
            d = xs[k] - xs[k - 1]
            f = (t - xs[k - 1]) / d if d > 0 else 1.0
            return ys[k - 1] + (ys[k] - ys[k - 1]) * f
    return ys[-1]


def species_block(sp, scm, tab, notes_out, steps_out, phrases_out):
    note_ix = {}
    for name, spec in sp["notes"].items():
        n = build_note(spec, sp, scm, "%s/%s" % (sp["name"], name))
        note_ix[name] = len(notes_out)
        notes_out.append((n, tab.add(n.freq), tab.add(n.amp), tab.add(n.pulse_env), tab.add(n.pulse_freq),
                          "%s %s" % (sp["name"], name)))
    first_phrase = len(phrases_out)
    lo, hi, durs = 1e9, 0.0, []
    for ph in sp["phrases"]:
        at = len(steps_out)
        t = 0.0
        for nm, pitch, level, gap in ph["seq"]:
            if nm not in note_ix:
                raise SystemExit("%s: phrase uses unknown note %s" % (sp["name"], nm))
            n = notes_out[note_ix[nm]][0]
            steps_out.append((note_ix[nm], t, pitch, level))
            for s in range(33):
                f = (n.f_off + n.f_scale * (env_at(n.freq, s / 32.0) if n.freq else 0.0)) * pitch
                fmin = f * min(k for k, _ in n.partials)
                fmax = f * max(k for k, _ in n.partials)
                lo, hi = min(lo, fmin), max(hi, fmax)
            t += n.dur + gap
        t -= ph["seq"][-1][3]
        durs.append(t)
        phrases_out.append((at, len(ph["seq"]), t, float(ph.get("weight", 1.0))))
    return first_phrase, len(sp["phrases"]), lo, hi, sum(durs) / len(durs)


def generate(scm_path, json_path):
    with open(scm_path) as f:
        scm = animals(parse(tokenize(f.read())))
    with open(json_path) as f:
        data = json.load(f)

    tab = Table()
    notes, steps, phrases = [], [], []
    species = []
    for group in ("birds", "frogs"):
        for sp in data[group]:
            fp, np_, lo, hi, sd = species_block(sp, scm, tab, notes, steps, phrases)
            species.append((group, sp, fp, np_, lo, hi, sd))

    ids = [s[1]["id"] for s in species]
    L = []
    w = L.append
    w("// locus - species tables for Birds and Frogs. GENERATED by")
    w("// tools/locus/gen_birds.py from tools/locus/birds_eu.json and animals.scm;")
    w("// do not edit, rerun the script.")
    w("//")
    w("// Notes marked animals.scm below are taken from Bill Schottstaedt's")
    w("// animals.scm in the Snd package (Copyright 1996-2016 Bill Schottstaedt,")
    w("// permissive licence: use, copy, modify and distribute for any purpose).")
    w("// The others are written from published descriptions of the songs.")
    w("//")
    w("// Envelopes: x 0..1 over the note. Frequency = (off + scale * env) Hz;")
    w("// amplitude envelopes peak at 1. Partials are (multiple, weight), the")
    w("// weights summing to 1.")
    w("#pragma once")
    w("")
    w("namespace locus {")
    w("namespace birdsdata {")
    w("")
    w("static const int kMaxPartials = %d;" % MAX_PARTIALS)
    w("")
    w("struct Env { int at, n; }; // into kX / kY; n == 0: none")
    w("struct Note {")
    w("    float dur;")
    w("    Env freq; float fOff, fScale;")
    w("    Env amp; float gain;")
    w("    int np; float mult[kMaxPartials], weight[kMaxPartials];")
    w("    float jitterRate, jitterHz;      // random line segments on the frequency")
    w("    float rough, roughRate;          // random line segments on the level")
    w("    float fmRatio, fmRate, fmHz;     // modulator at ratio * f + rate, deviation")
    w("    float pulseRate, pulseDuty;      // a pulse train gating the note")
    w("    Env pulse; Env pulseFreq; float pulseFreqScale;")
    w("    float tractHz, tractQ, tractMix; // one resonance for the tract")
    w("};")
    w("struct Step { int note; float t, pitch, level; };")
    w("struct Phrase { int at, n; float dur, weight; };")
    w("struct Species {")
    w("    const char* name;")
    w("    const char* source;")
    w("    int phraseAt, phraseN;")
    w("    int boutMin, boutMax;   // phrases per bout")
    w("    float gapMin, gapMax;   // s between phrases in a bout")
    w("    float rest;             // mean s between bouts")
    w("    float repeat;           // chance the next phrase is the same")
    w("    float stretch, wobble;  // +- time scale per song, +- pitch per note")
    w("    float level;")
    w("    float density;          // the share of Count that sings")
    w("    float lo, hi;           // pitch range, Hz, partials included")
    w("    float songDur;          // mean phrase length, s")
    w("};")
    w("")
    w("enum {")
    for i, s in enumerate(ids):
        w("    %s = %d," % (s, i))
    w("    SPECIES_COUNT = %d" % len(ids))
    w("};")
    w("")

    def floats(name, vals):
        w("static const float %s[%d] = {" % (name, len(vals)))
        for k in range(0, len(vals), 8):
            w("    " + ", ".join(fl(v) for v in vals[k:k + 8]) + ",")
        w("};")

    floats("kX", tab.x)
    floats("kY", tab.y)
    w("")
    w("static const Note kNotes[%d] = {" % len(notes))
    for n, fe, ae, pe, pfe, label in notes:
        mult = [k for k, _ in n.partials] + [0.0] * (MAX_PARTIALS - len(n.partials))
        wt = [v for _, v in n.partials] + [0.0] * (MAX_PARTIALS - len(n.partials))
        w("    // %s" % label)
        w("    {%s, {%d, %d}, %s, %s, {%d, %d}, %s, %d," % (fl(n.dur), fe[0], fe[1], fl(n.f_off), fl(n.f_scale),
                                                        ae[0], ae[1], fl(n.gain), len(n.partials)))
        w("     {%s}," % ", ".join(fl(v) for v in mult))
        w("     {%s}," % ", ".join(fl(v) for v in wt))
        w("     %s, %s, %s, %s, %s, %s, %s, %s, %s, {%d, %d}, {%d, %d}, %s, %s, %s, %s}," % (
            fl(n.jitter[0]), fl(n.jitter[1]), fl(n.rough[0]), fl(n.rough[1]),
            fl(n.fm[0]), fl(n.fm[1]), fl(n.fm[2]), fl(n.pulse_rate), fl(n.pulse_duty),
            pe[0], pe[1], pfe[0], pfe[1], fl(n.pulse_freq_scale), fl(n.tract[0]), fl(n.tract[1]), fl(n.tract[2])))
    w("};")
    w("")
    w("static const Step kSteps[%d] = {" % len(steps))
    for s in steps:
        w("    {%d, %s, %s, %s}," % (s[0], fl(s[1]), fl(s[2]), fl(s[3])))
    w("};")
    w("")
    w("static const Phrase kPhrases[%d] = {" % len(phrases))
    for p in phrases:
        w("    {%d, %d, %s, %s}," % (p[0], p[1], fl(p[2]), fl(p[3])))
    w("};")
    w("")
    w("static const Species kSpecies[SPECIES_COUNT] = {")
    for group, sp, fp, np_, lo, hi, sd in species:
        src = sp["source"].replace("\\", "\\\\").replace('"', '\\"')
        w("    {\"%s\", \"%s\"," % (sp["name"], src))
        w("     %d, %d, %d, %d, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s}," % (
            fp, np_, sp["bout"][0], sp["bout"][1], fl(sp["gap"][0]), fl(sp["gap"][1]), fl(sp["rest"]),
            fl(sp["repeat"]), fl(sp["stretch"]), fl(sp["wobble"]), fl(sp["level"]), fl(sp.get("density", 1.0)),
            fl(lo), fl(hi), fl(sd)))
    w("};")
    w("")
    nb = len(data["birds"])
    w("static const int kBirdCount = %d;  // species 0..%d are birds, the rest frogs" % (nb, nb - 1))
    w("static const int kFrogFirst = %d;" % nb)
    w("static const int kFrogCount = %d;" % len(data["frogs"]))
    w("// Mix: the birds in the order Diversity adds them")
    w("static const int kMix[%d] = {%s};" % (len(data["mix"]), ", ".join(data["mix"])))
    w("// Pond: the frogs in the order Count adds them")
    w("static const int kPondCount = %d;" % len(data["pond"]))
    w("static const int kPond[%d] = {%s};" % (len(data["pond"]), ", ".join(data["pond"])))
    w("")
    w("} // namespace birdsdata")
    w("} // namespace locus")
    return "\n".join(L) + "\n"


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("animals", help="animals.scm from the Snd source")
    ap.add_argument("--species", default=os.path.join(HERE, "birds_eu.json"))
    ap.add_argument("-o", "--out", default=os.path.join(REPO, "src", "locus", "birds_data.hpp"))
    a = ap.parse_args()
    text = generate(a.animals, a.species)
    with open(a.out, "w") as f:
        f.write(text)
    print("wrote", a.out)


if __name__ == "__main__":
    main()
