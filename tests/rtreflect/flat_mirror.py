#!/usr/bin/env python3
"""flat_mirror.py <image|edges|sparkles|moving> <shots dir> [<shots dir B>] - rtreflect.flat_mirror's laws (flat_mirror.sh says
the rows, the fixture and the derivations). The scene is jahlab's `flat-mirror` (src/lab/envs/flat_mirror.cpp): its numbers
below are that env's, the camera the lab's look-at (vertical field 45 degrees, up +Y)."""
import math
import sys

import numpy as np
from PIL import Image

# THE ENV (src/lab/envs/flat_mirror.cpp, photon_room.cpp roomShell)
MZ, PX0, PX1, PY0, PY1 = -1.0, -1.2, 1.2, 0.2, 2.0         # the panel: z, x and y extents
EYE, TGT = (-0.6, 1.3, 1.6), (0.0, 1.0, MZ)                  # the real camera (stopFlatMirror)
MEYE = (EYE[0], EYE[1], 2.0 * MZ - EYE[2])                   # the MIRRORED camera (z -> 2 MZ - z); the target lies on the plane
ROOM, TOP, CHECK, FLOORY = 4.0, 8.0, 0.5, 0.001               # the room's inside half-width, height; the checker; its height
OPEN = (-0.5, 0.5, 3.5, 4.5)                                 # the +Z wall's opening: x and y extents
TC, TR, Tr = (1.3, 0.7, 0.2), 0.4, 0.12                      # the torus: centre, major and minor radii (its axis +z)
MARGIN = 0.02                                                # the panel's pixels 2 cm inside its edge
FOVY = 45.0


def load(path):
    return np.asarray(Image.open(path).convert('RGB')).astype(np.float64)


def rays(eye, W, H):
    e = np.array(eye, float)
    f = np.array(TGT, float) - e
    f /= np.linalg.norm(f)
    r = np.cross(f, [0.0, 1.0, 0.0])
    r /= np.linalg.norm(r)
    u = np.cross(r, f)
    ty = math.tan(math.radians(FOVY / 2.0))
    tx = ty * W / H
    ys, xs = np.mgrid[0:H, 0:W]
    xn = ((xs + 0.5) / (0.5 * W) - 1.0) * tx
    yn = (1.0 - (ys + 0.5) / (0.5 * H)) * ty
    return e, f[None, None, :] + r[None, None, :] * xn[..., None] + u[None, None, :] * yn[..., None]


def panel_mask(eye, W, H):
    """The real view's pixels on the panel (2 cm inside its edge)."""
    e, d = rays(eye, W, H)
    t = (MZ - e[2]) / d[..., 2]
    P = e + d * t[..., None]
    return (t > 0) & (P[..., 0] > PX0 + MARGIN) & (P[..., 0] < PX1 - MARGIN) & (P[..., 1] > PY0 + MARGIN) & \
        (P[..., 1] < PY1 - MARGIN)


def labels(W, H):
    """THE MIRRORED VIEW's GEOMETRY, analytic: per pixel what its centre ray meets first - the checker's light (1) or dark (2)
    square, a wall (3-6), the ceiling (7), the opening (8), the torus (9). The panel is culled for this camera (one-sided)."""
    e, d = rays(MEYE, W, H)
    best = np.full((H, W), np.inf)
    lab = np.zeros((H, W), np.int32)
    with np.errstate(divide='ignore', invalid='ignore'):
        for axis, value, code in ((1, FLOORY, 1), (1, TOP, 7), (0, -ROOM, 3), (0, ROOM, 4), (2, -ROOM, 5), (2, ROOM, 6)):
            t = (value - e[axis]) / d[..., axis]
            ok = np.isfinite(t) & (t > 1e-6) & (t < best)
            P = e + d * np.where(ok, t, 0.0)[..., None]
            for k in range(3):
                if k != axis:
                    ok &= np.abs(P[..., k] - (TOP / 2.0 if k == 1 else 0.0)) <= (TOP / 2.0 if k == 1 else ROOM)
            c = np.full((H, W), code)
            if code == 1:
                ix = np.floor((P[..., 0] + ROOM) / CHECK).astype(np.int64)
                iz = np.floor((P[..., 2] + ROOM) / CHECK).astype(np.int64)
                c = np.where((ix + iz) & 1, 2, 1)
            if code == 6:
                c = np.where((P[..., 0] > OPEN[0]) & (P[..., 0] < OPEN[1]) & (P[..., 1] > OPEN[2]) & (P[..., 1] < OPEN[3]), 8, 6)
            best = np.where(ok, t, best)
            lab = np.where(ok, c, lab)
    # the torus by marching its implicit form inside its bounding sphere (steps of 2 mm: under its 1-mm facet sag x 2,
    # far under a pixel's 10+ mm at the camera's 4 m)
    oc = e - np.array(TC)
    b = (d * oc).sum(-1) / (d * d).sum(-1)
    c2 = ((oc * oc).sum() - (TR + Tr) ** 2) / (d * d).sum(-1)
    disc = b * b - c2
    hitT = np.full((H, W), np.inf)
    cand = disc > 0
    t0 = np.where(cand, -b - np.sqrt(np.maximum(disc, 0)), 0.0)
    t1 = np.where(cand, -b + np.sqrt(np.maximum(disc, 0)), 0.0)
    steps = int(math.ceil(2.0 * (TR + Tr) / 0.002))
    for s in range(steps + 1):
        t = t0 + (t1 - t0) * s / steps
        P = oc + d * t[..., None]
        q = np.sqrt(P[..., 0] ** 2 + P[..., 1] ** 2) - TR
        inside = cand & (q * q + P[..., 2] ** 2 < Tr * Tr) & ~np.isfinite(hitT) & (t > 0)
        hitT = np.where(inside, t, hitT)
    lab = np.where(hitT < best, 9, lab)
    return lab


def band_of(lab):
    """ONE TRACE TEXEL AT AN EDGE: every pixel with a neighbour (8-connected) of another label."""
    b = np.zeros(lab.shape, bool)
    for dy in (-1, 0, 1):
        for dx in (-1, 0, 1):
            if dx or dy:
                s = np.roll(np.roll(lab, dy, 0), dx, 1)
                b |= s != lab
    b[0, :] = b[-1, :] = True
    b[:, 0] = b[:, -1] = True
    return b


def box(x):
    """THE 2x2 BOX (RULINGS.md 1): the mean of each 2x2 block, sliding (one less row and column)."""
    return 0.25 * (x[:-1, :-1] + x[1:, :-1] + x[:-1, 1:] + x[1:, 1:])


def any2(m):
    return m[:-1, :-1] | m[1:, :-1] | m[:-1, 1:] | m[1:, 1:]


def codes(a, b):
    return np.abs(a - b).max(axis=2)


def held(shots):
    A1, A2 = load(shots + '/real_a.png'), load(shots + '/real_b.png')
    B1, B2 = load(shots + '/mir_a.png')[:, ::-1, :], load(shots + '/mir_b.png')[:, ::-1, :]   # flipped in x
    H, W = A1.shape[:2]
    lab = labels(W, H)[:, ::-1]
    return A1, A2, B1, B2, panel_mask(EYE, W, H), lab, band_of(lab)


def regions(lab):
    return (('the floor', (lab == 1) | (lab == 2)), ('the walls and ceiling', (lab >= 3) & (lab <= 8)), ('the torus', lab == 9))


def law_image(shots):
    A1, A2, B1, B2, M, lab, band = held(shots)
    a1, a2, b1, b2 = box(A1), box(A2), box(B1), box(B2)
    m = any2(M) & ~any2(~M) & ~any2(band)
    labb = lab[:-1, :-1]
    n = int(m.sum())
    if n < 1000:
        print('FAIL: %d mirror px outside the edge band (< 1,000): the fixture moved' % n)
        return 1
    d1, d2 = codes(a1, b1), codes(a2, b2)
    noise = np.abs((a1 - a2) + (b1 - b2)).max(axis=2) / math.sqrt(2.0)
    s_diff = 0.5 * ((d1[m] > 2).mean() + (d2[m] > 2).mean())
    p = max((noise[m] > 2).mean(), 1.0 / n)
    neff = n / 4.0
    bar = p + 3.0 * math.sqrt(2.0 * p * (1.0 - p) / neff)
    print('mirror px N %d (2x2 boxes inside the panel, outside one trace texel of an edge); |A - B| over 2 codes %.3f %% '
          '(the two holds: %.3f / %.3f %%); THE NOISE PAIR over 2 codes %.3f %% (A1-A2 %.3f %%, B1-B2 %.3f %%); the bar '
          '%.3f %% (the pair + 3 SE of two shares at N/4 independent boxes)' % (
              n, 100 * s_diff, 100 * (d1[m] > 2).mean(), 100 * (d2[m] > 2).mean(), 100 * (noise[m] > 2).mean(),
              100 * (codes(a1, a2)[m] > 2).mean(), 100 * (codes(b1, b2)[m] > 2).mean(), 100 * bar))
    for name, r in regions(labb):
        rm = m & r
        if rm.sum():
            print('  %s: %d px, |A - B| over 2 codes %.3f %% (mean %.2f, p99 %.1f, max %.1f), the noise pair %.3f %%' % (
                name, rm.sum(), 100 * (d1[rm] > 2).mean(), d1[rm].mean(), np.percentile(d1[rm], 99), d1[rm].max(),
                100 * (noise[rm] > 2).mean()))
    if s_diff > bar:
        print('FAIL: the mirror image differs from the mirrored view beyond its own noise: %.3f %% over 2 codes > %.3f %%' % (
            100 * s_diff, 100 * bar))
        return 1
    return 0


def best_dy(A, B, m):
    """THE MIRROR's VERTICAL OFFSET, PRINTED, NEVER A GATE (FLAT-MIRROR-1 stage 5; the architect's Q1 decision,
    spikes/peers/questions/q1-mirror-origin-lift/architect-1.md): the dy in [-1, 1] px (1/16 steps) whose bilinear shift of
    the mirrored view B best aligns it with the real view's mirror A over the floor px `m` (the mean |A - B| in codes). The
    view rays' origin lift along the normal (jah_ray_origin.glsl jahViewDrawnBound) parallel-shifts the reflected line:
    measured dy -0.56 / -0.44 / -0.19 px by distance at 480x270, -0.06 with the lift off (spikes/flat-mirror-1/s5); its fix
    is stage 5b's."""
    best = (None, 0.0)
    for k in range(-16, 17):
        dy = k / 16.0
        y0 = int(math.floor(dy))
        f = dy - y0
        Bs = (1.0 - f) * np.roll(B, -y0, 0) + f * np.roll(B, -(y0 + 1), 0)
        e = codes(A, Bs)[m].mean()
        if best[0] is None or e < best[0]:
            best = (e, dy)
    return best


def law_edges(shots):
    A1, A2, B1, B2, M, lab, band = held(shots)
    a1, a2, b1, b2 = box(A1), box(A2), box(B1), box(B2)
    labb = lab[:-1, :-1]
    floor = any2(M) & ~any2(~M) & ((labb == 1) | (labb == 2))
    m = floor & ~any2(band)
    if m.sum() < 1000:
        print('FAIL: %d floor px in the mirror outside the band (< 1,000): the fixture moved' % m.sum())
        return 1
    d1 = codes(a1, b1)
    noise = np.abs((a1 - a2) + (b1 - b2)).max(axis=2) / math.sqrt(2.0)
    over = m & (d1 > 2)
    k = int((m & (noise > 2)).sum())
    bar = k + 3.0 * math.sqrt(k + 1.0)
    inband = floor & any2(band)
    print('the mirrored checker: %d floor px outside one trace texel of its analytic edges, %d px over 2 codes (max %.1f); '
          'the bar: the noise pair\'s own %d + 3 sqrt(%d + 1) = %.1f; inside the band %d px, %d over 2 codes (information)' % (
              m.sum(), over.sum(), d1[m].max(), k, k, bar, inband.sum(), (inband & (d1 > 2)).sum()))
    fl = M & ((lab == 1) | (lab == 2))
    e0 = codes(A1, B1)[fl].mean()
    e, dy = best_dy(A1, B1, fl)
    print('the mirror\'s vertical offset (printed, no gate): the best dy %+.4f px over the floor\'s %d mirror px (mean %.2f '
          'codes, %.2f unshifted)' % (dy, fl.sum(), e, e0))
    if over.sum() > bar:
        ys, xs = np.nonzero(over)
        print('FAIL: %d floor px off the checker\'s edges by more than 2 codes, past their noise (the first at x %d y %d)' % (
            over.sum(), xs[0], ys[0]))
        return 1
    return 0


def law_sparkles(shots):
    A1, A2, B1, B2, M, lab, band = held(shots)
    m = M & ~band
    n = int(m.sum())
    if n < 1000:
        print('FAIL: %d mirror px outside the band (< 1,000): the fixture moved' % n)
        return 1
    d = codes(A1, B1)
    s = 1.0
    bound = int(math.floor(0.57 + math.sqrt(2.0 * math.log(n)) * s)) + 1
    over = m & (d > bound)
    print('at rest, held: N %d mirror px outside one trace texel of an edge; max |A - B| %d codes; LAW 1: floor(0.57 + '
          'sqrt(2 ln N) %.2f x s %.0f) + 1 = %d; px over it %d (the same law on the noise pair A1-A2: max %d)' % (
              n, d[m].max(), math.sqrt(2.0 * math.log(n)), s, bound, over.sum(), codes(A1, A2)[m].max()))
    for name, r in regions(lab):
        if (over & r).sum():
            print('  %s: %d px over' % (name, (over & r).sum()))
    if over.sum():
        ys, xs = np.nonzero(over)
        print('FAIL: %d mirror px past LAW 1 (the first at x %d y %d)' % (over.sum(), xs[0], ys[0]))
        return 1
    return 0


def law_moving(shotsA, shotsB):
    fails = 0
    for name, x in (('w30', -0.9), ('w60', -0.6), ('w90', -0.3)):
        a, b = load('%s/%s.png' % (shotsA, name)), load('%s/%s.png' % (shotsB, name))
        H, W = a.shape[:2]
        m = panel_mask((x, EYE[1], EYE[2]), W, H)
        d = codes(a, b)[m]
        share = (d > 1).mean()
        print('walk frame %s (eye x %.1f): mirror %d px, seed twins over one code %.2f %% (bar 1 %%), p99 %.1f, max %.1f' % (
            name[1:], x, m.sum(), 100 * share, np.percentile(d, 99), d.max()))
        if m.sum() < 1000 or share > 0.01:
            fails += 1
    if fails:
        print('FAIL: the moving mirror\'s seed twins differ by over one code on more than 1 %% at %d walk frame(s)' % fails)
    return 1 if fails else 0


def main():
    mode = sys.argv[1]
    if mode == 'moving':
        rc = law_moving(sys.argv[2], sys.argv[3])
    else:
        rc = {'image': law_image, 'edges': law_edges, 'sparkles': law_sparkles}[mode](sys.argv[2])
    sys.stdout.flush()
    sys.exit(rc)


if __name__ == '__main__':
    main()
