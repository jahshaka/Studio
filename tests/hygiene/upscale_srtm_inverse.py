#!/usr/bin/env python3
# source.upscale_srtm_inverse (UPSCALER-U1F) - THE UPSCALE's RANGE INVERSE IS FINITE AT ITS POLE AND EXACT WHERE A TAP CAN
# REACH, evaluated on the shader's own text.
#
# WHAT: JahUpscale_cs.glsl takes its sharpen's taps into FSR 1's Simple Reversible Tone-Mapper range,
# jahCompress(c) = c / (1 + max3(c)), and back by jahExpand(c) = c / max(floor, 1 - max3(c)) (FsrSrtmF / FsrSrtmInvF).
# The inverse has a pole at max3(c') = 1, which no tap reaches (compress(65504) = 1 - 1.5e-5 in float32) but a rounding
# step of the sharpen can; so no GPU row can put a channel at exactly 1 and this row is the CPU case.
# HOW: the two functions' return expressions and the constants they read are taken from the shader file and evaluated
# here in IEEE float32, one rounding per operation (the shader's own arithmetic; GLSL's division is not required to be
# correctly rounded, so the bars below carry a few ulps).
# THE LAWS:
#   (1) THE POLE: c' = (1, 1, 1) and (1, 0.5, 0) expand to a FINITE value no larger than 1 / floor (65505), which step
#       2's hull clamp brings back inside [0, 65504].
#   (2) THE ROUND TRIP, EXACT TO float32 WHERE A TAP CAN REACH: for every value on a ladder from 0 to the half float's
#       65504 (grey and coloured), |expand(compress(c)) - c| <= 8 u (1 + m)^2 + 8 u c per channel, m = max3(c), u = 2^-24.
#       DERIVATION: compress rounds c' with a relative error of a few u, so its max m' = m / (1 + m) moves by at most
#       ~4 u; the inverse's derivative in m' is (1 + m)^2 (d/dm' of 1 / (1 - m') at m' = m / (1 + m)), so the absolute
#       error is at most ~4 u (1 + m)^2 per channel, plus the final division's own relative u; 8 u doubles both for
#       the division's ulps. At 65504 that is 8 x 2^-24 x 65505^2 = 2046, the float32 path's own uncertainty at the
#       top. A floor that binds where a tap reaches is far outside it: AMD's 1/32768 maps 65504 to 32767.5 (an error of
#       32736).
# THE CONTROL (above zero): the pole's output reads above zero (65505 at c' = 1), and the ladder has 14 cases.
# RED ONCE (spikes/upscaler-u1f/red-once/): the floor removed -> (1) red (+inf); AMD's 1/32768 floor -> (2) red at 40000, 50000
# and 65504 (65504 -> 32767.5).
import math
import re
import struct
import sys

NAME = 'source.upscale_srtm_inverse'


def f32(x):
    if math.isnan(x) or math.isinf(x):
        return x
    try:
        return struct.unpack('f', struct.pack('f', x))[0]
    except OverflowError:
        return math.copysign(math.inf, x)


class F:
    """An IEEE float32 scalar: every operation rounds once."""
    def __init__(self, v):
        self.v = f32(float(v.v if isinstance(v, F) else v))

    @staticmethod
    def _of(o):
        return o if isinstance(o, F) else F(o)

    def __add__(self, o): return F(self.v + F._of(o).v)
    def __radd__(self, o): return F(F._of(o).v + self.v)
    def __sub__(self, o): return F(self.v - F._of(o).v)
    def __rsub__(self, o): return F(F._of(o).v - self.v)
    def __mul__(self, o): return F(self.v * F._of(o).v)
    def __rmul__(self, o): return F(F._of(o).v * self.v)
    def __neg__(self): return F(-self.v)

    def __truediv__(self, o):
        return F(div(self.v, F._of(o).v))

    def __rtruediv__(self, o):
        return F(div(F._of(o).v, self.v))


def div(a, b):
    if b == 0.0:
        return math.nan if a == 0.0 else math.copysign(math.inf, a)
    return a / b


class V3:
    def __init__(self, x, y, z):
        self.x, self.y, self.z = F(x), F(y), F(z)

    def _map(self, op):
        return V3(op(self.x), op(self.y), op(self.z))

    def __truediv__(self, o): return self._map(lambda a: a / o)
    def __mul__(self, o): return self._map(lambda a: a * o)

    def values(self):
        return (self.x.v, self.y.v, self.z.v)


def glsl_max(a, b):
    a, b = F._of(a), F._of(b)
    return a if a.v >= b.v else b


def body(text, fn):
    m = re.search(r'vec3\s+' + fn + r'\s*\(\s*vec3\s+c\s*\)\s*\{\s*return\s+(.+?);\s*\}', text, re.S)
    if not m:
        raise SystemExit('FAIL %s: no "vec3 %s( vec3 c ) { return ...; }" in the shader\n%s: FAILED (1)' % (fn, fn, NAME))
    return m.group(1)


def constant(text, name):
    m = re.search(r'const\s+float\s+' + name + r'\s*=\s*(.+?);', text)
    return m.group(1) if m else None


def main():
    text = open(sys.argv[1]).read()
    scope = {'max': glsl_max, '__builtins__': {}}
    for name in ('c_halfMax', 'c_srtmFloor'):
        expr = constant(text, name)
        if expr is not None:
            scope[name] = F(eval(expr, dict(scope)))
    compress_expr, expand_expr = body(text, 'jahCompress'), body(text, 'jahExpand')

    def compress(c):
        return eval(compress_expr, dict(scope, c=c))

    def expand(c):
        return eval(expand_expr, dict(scope, c=c))

    bad = []
    u = 2.0 ** -24
    floor = scope['c_srtmFloor'].v if 'c_srtmFloor' in scope else None
    cap = 1.0 / floor if floor else math.inf
    pole_reads = []
    for c in ((1.0, 1.0, 1.0), (1.0, 0.5, 0.0)):
        out = expand(V3(*c)).values()
        pole_reads.append(max(out))
        if not all(math.isfinite(v) for v in out) or max(out) > cap * (1 + 8 * u):
            bad.append('(1) THE POLE: expand(%s) = %s - not finite or above 1 / floor (%s)' % (c, out, cap))
    ladder = [(v, v, v) for v in (0.0, 1e-3, 0.5, 1.0, 3.5, 100.0, 11750.0, 32767.0, 32769.0, 50000.0, 65504.0)]
    ladder += [(65504.0, 1.0, 0.0), (40000.0, 0.25, 7.0), (0.0, 0.0, 65504.0)]
    worst = 0.0
    for c in ladder:
        back = expand(compress(V3(*c))).values()
        m = max(c)
        for want, got in zip(c, back):
            bar = 8 * u * (1 + m) ** 2 + 8 * u * want
            err = abs(got - want) if math.isfinite(got) else math.inf
            worst = max(worst, err / bar if bar > 0 else (0.0 if err == 0 else math.inf))
            if not err <= bar:
                bad.append('(2) THE ROUND TRIP: %s -> %s, channel %s off by %s (bar %.4g)' % (c, back, want, err, bar))
                break
    if not (len(ladder) == 14 and min(pole_reads) > 0):
        bad.append('THE CONTROL: %d ladder cases (14), the pole read %s (above 0)' % (len(ladder), pole_reads))
    for b in bad:
        print('FAIL ' + b)
    print('%s: the pole reads %s (cap %.1f = 1 / floor); %d round-trip cases, the worst at %.3f of its bar' %
          (NAME, ', '.join('%.1f' % v for v in pole_reads), cap, len(ladder), worst), flush=True)
    print('%s: FAILED (%d)' % (NAME, len(bad)) if bad else '%s: PASSED' % NAME, flush=True)
    return 1 if bad else 0


sys.exit(main())
