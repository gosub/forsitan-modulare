#!/usr/bin/env python3
"""
modspec.py -- read a forsitan module's control surface out of its source.

An audition scene names knobs and jacks the way the panel does ("time",
"amt", "out l"). A patch file stores them as indices. Writing indices into
an audition would rot on the first change, because new params and ports are
*appended* to a shipped module's enum rather than inserted (see the
released-module port order rule in CLAUDE.md), so every index after the
insertion point would shift while the audition kept the old number and
silently set the wrong knob.

So the indices are read from src/<module>.cpp at build time: the enums give
the order, configParam/configSwitch give the range and the switch labels.
A name that does not exist raises, which is the point -- a typo in an
audition fails loudly instead of auditioning the wrong control.
"""
import os
import re

NUM = r'(-?[\d.]+)f?'


def _f(s):
    return float(s.rstrip('f'))


def _const(src, name):
    """The value of an integer constant, `static const int kNumVoices = 8;`."""
    if name.isdigit():
        return int(name)
    m = re.search(r'(?:constexpr|const)\s+(?:int|size_t|unsigned)\s+' + name + r'\s*=\s*(\d+)', src)
    if not m:
        raise ValueError('ENUMS count %r: no integer constant of that name' % name)
    return int(m.group(1))


def _enum(src, name, end):
    """The enum's ids in order as (index, NAME). ENUMS(NAME, N) takes N ids
    and names them NAME_1 .. NAME_N (TRIG_INPUT -> TRIG_1_INPUT), so the
    entries after it keep their real index."""
    m = re.search(r'enum\s+' + name + r'\s*\{(.*?)' + end, src, re.S)
    if not m:
        return []
    body = re.sub(r'//.*', '', m.group(1))
    out, i = [], 0      # (index, NAME, the ENUMS base or NAME)
    for t in re.finditer(r'ENUMS\(\s*([A-Z][A-Z0-9_]*)\s*,\s*(\w+)\s*\)|\b([A-Z][A-Z0-9_]*)\b', body):
        if t.group(1):
            base, n = t.group(1), _const(src, t.group(2))
            head, _, suffix = base.rpartition('_')
            for k in range(n):
                out.append((i, '%s_%d_%s' % (head, k + 1, suffix) if head else '%s_%d' % (base, k + 1), base))
                i += 1
        else:
            out.append((i, t.group(3), t.group(3)))
            i += 1
    return out


def _alias(name, suffix):
    """TIME_PARAM -> time, LFO_ATT_PARAM -> lfo_att, OUT_L_OUTPUT -> out_l."""
    return name[:-(len(suffix) + 1)].lower() if name.endswith('_' + suffix) else name.lower()


class Control:
    def __init__(self, index, name, lo=0.0, hi=1.0, default=0.0, label=None, choices=None):
        self.index, self.name = index, name
        self.lo, self.hi, self.default = lo, hi, default
        self.label, self.choices = label, choices or []
        self.known = False      # a config call was found for it

    def value(self, token):
        """Resolve one scene token to a raw param value. A switch or a
        snapped selector accepts its own label ('replayer', 'randomize'),
        anything accepts a number, and a percentage is written as such."""
        token = str(token).strip()
        low = token.lower()
        for i, c in enumerate(self.choices):
            if c.lower() == low:
                return float(self.lo + i)
        if low.endswith('%'):
            v = float(low[:-1]) / 100.0
            return self.lo + v * (self.hi - self.lo)
        try:
            v = float(low)
        except ValueError:
            raise KeyError("%s has no setting %r (choices: %s)"
                           % (self.name, token, ', '.join(self.choices) or 'a number'))
        if not (min(self.lo, self.hi) - 1e-6 <= v <= max(self.lo, self.hi) + 1e-6):
            raise ValueError("%s = %g is outside %g..%g" % (self.name, v, self.lo, self.hi))
        return v


class ModSpec:
    def __init__(self, slug, src):
        self.slug = slug
        self.params, self.inputs, self.outputs = {}, {}, {}

        self.groups = {}       # ENUMS base -> its controls, for a config in a loop
        for i, n, base in _enum(src, 'ParamId', 'PARAMS_LEN'):
            c = Control(i, n)
            self.params[_alias(n, 'PARAM')] = c
            self.groups.setdefault(base, []).append(c)
        for i, n, _ in _enum(src, 'InputId', 'INPUTS_LEN'):
            self.inputs[_alias(n, 'INPUT')] = i
        for i, n, _ in _enum(src, 'OutputId', 'OUTPUTS_LEN'):
            self.outputs[_alias(n, 'OUTPUT')] = i

        by_enum = {c.name: c for c in self.params.values()}

        # a config in a loop, `configParam(DECAY_PARAM + v, 0.f, 1.f, 1.f, ...)`,
        # sets every control of the ENUMS group when its numbers are literal;
        # one whose default is an expression stays unknown, and an unknown
        # default is left out of the patch so the module's own applies
        for m in re.finditer(r'configParam\w*(?:<\w+>)?\s*\(\s*([A-Z0-9_]+)\s*\+\s*\w+\s*,\s*' + NUM +
                             r'\s*,\s*' + NUM + r'\s*,\s*' + NUM + r'\s*,', src):
            for c in self.groups.get(m.group(1), []):
                c.lo, c.hi, c.default = _f(m.group(2)), _f(m.group(3)), _f(m.group(4))
                c.known = True
        for m in re.finditer(r'configButton\s*\(\s*([A-Z0-9_]+)\s*\+\s*\w+\s*,', src):
            for c in self.groups.get(m.group(1), []):
                c.lo, c.hi, c.default, c.known = 0.0, 1.0, 0.0, True

        # configParam<SomeQuantity>(...) is the same call with a display type
        for m in re.finditer(r'configParam\w*(?:<\w+>)?\s*\(\s*([A-Z0-9_]+)\s*,\s*' + NUM +
                             r'\s*,\s*' + NUM + r'\s*,\s*' + NUM +
                             r'\s*,\s*"([^"]*)"', src):
            c = by_enum.get(m.group(1))
            if c:
                c.lo, c.hi, c.default, c.label = _f(m.group(2)), _f(m.group(3)), _f(m.group(4)), m.group(5)
                c.known = True

        # configSwitch<SomeQuantity>(...) likewise
        for m in re.finditer(r'configSwitch(?:<\w+>)?\s*\(\s*([A-Z0-9_]+)\s*,\s*' + NUM +
                             r'\s*,\s*' + NUM + r'\s*,\s*' + NUM +
                             r'\s*,\s*"([^"]*)"\s*,\s*\{(.*?)\}', src, re.S):
            c = by_enum.get(m.group(1))
            if c:
                c.lo, c.hi, c.default, c.label = _f(m.group(2)), _f(m.group(3)), _f(m.group(4)), m.group(5)
                c.known = True
                c.choices = re.findall(r'"([^"]*)"', m.group(6))

        # configSwitch with its labels in a variable built at run time (farrago's
        # ENGINE, named by its engines): the range is literal, the labels are
        # not known here, so the bench sets it by number
        for m in re.finditer(r'configSwitch(?:<\w+>)?\s*\(\s*([A-Z0-9_]+)\s*,\s*' + NUM +
                             r'\s*,\s*' + NUM + r'\s*,\s*' + NUM +
                             r'\s*,\s*"([^"]*)"\s*,\s*[A-Za-z_]\w*\s*\)', src):
            c = by_enum.get(m.group(1))
            if c and not c.known:
                c.lo, c.hi, c.default, c.label = _f(m.group(2)), _f(m.group(3)), _f(m.group(4)), m.group(5)
                c.known = True

        for m in re.finditer(r'configButton\s*\(\s*([A-Z0-9_]+)\s*,\s*"([^"]*)"', src):
            c = by_enum.get(m.group(1))
            if c:
                c.lo, c.hi, c.default, c.label = 0.0, 1.0, 0.0, m.group(2)
                c.known = True

    def defaults(self):
        return {c.index: c.default for c in self.params.values() if c.known}

    def param(self, name):
        key = name.strip().lower().replace(' ', '_').replace('-', '_')
        if key not in self.params:
            raise KeyError("%s has no knob %r (has: %s)"
                           % (self.slug, name, ', '.join(sorted(self.params))))
        return self.params[key]

    def port(self, side, name):
        table = self.inputs if side == 'in' else self.outputs
        key = name.strip().lower().replace(' ', '_').replace('-', '_')
        if key not in table:
            raise KeyError("%s has no %s %r (has: %s)"
                           % (self.slug, side, name, ', '.join(sorted(table))))
        return table[key]


def load(slug, root=None):
    root = root or os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
    path = os.path.join(root, 'src', '%s.cpp' % slug)
    with open(path) as f:
        return ModSpec(slug, f.read())
