#!/usr/bin/env python3
"""decode_emitter.py <shots dir> <data dir> - rtreflect.decode_emitter's law (decode_emitter.sh says the row and its fixture).
The scene is jahlab's `decode-emitter` (src/lab/envs/decode_emitter.cpp): its numbers below are that env's, the camera the
lab's look-at (vertical field 45 degrees, up +Y)."""
import json
import math
import sys

import numpy as np
from PIL import Image

# THE ENV (src/lab/envs/decode_emitter.cpp)
MZ = -1.0                                                # the mirror's plane
PX0, PX1, PY0, PY1 = -1.0, 1.0, 0.4, 1.8                 # the mirror's extents
EX, EY, EHX, EHY, EZ = 0.6, 1.2, 0.2, 0.15, -0.5         # the emitter: centre, half extents, its plane (facing -z)
EYE, TGT = (-0.3, 1.2, 0.6), (0.15, 1.2, MZ)            # the real camera (stopDecodeEmitter)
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


def emitter_in_mirror(W, H):
    """The real view's pixels whose centre ray meets the mirror and, reflected, the emitter - every 8-connected neighbour
    too (one pixel inside the image's edge: the trace's centre ray against the raster's coverage there is the trace's
    resolution, flat_mirror.sh's band)."""
    e, d = rays(EYE, W, H)
    t = (MZ - e[2]) / d[..., 2]
    P = e + d * t[..., None]
    onMirror = (t > 0) & (P[..., 0] > PX0) & (P[..., 0] < PX1) & (P[..., 1] > PY0) & (P[..., 1] < PY1)
    r = d.copy()
    r[..., 2] = -r[..., 2]   # reflected about z
    s = (EZ - P[..., 2]) / r[..., 2]
    Q = P + r * s[..., None]
    hit = onMirror & (s > 0) & (np.abs(Q[..., 0] - EX) < EHX) & (np.abs(Q[..., 1] - EY) < EHY)
    m = hit.copy()
    for dy in (-1, 0, 1):
        for dx in (-1, 0, 1):
            m &= np.roll(np.roll(hit, dy, 0), dx, 1)
    return m


def codes(a, b):
    return np.abs(a - b).max(axis=2)


def main():
    shots, data = sys.argv[1], sys.argv[2]
    A1, A2 = load(shots + '/real_a.png'), load(shots + '/real_b.png')
    B1, B2 = load(shots + '/mir_a.png')[:, ::-1, :], load(shots + '/mir_b.png')[:, ::-1, :]   # flipped in x
    H, W = A1.shape[:2]
    m = emitter_in_mirror(W, H)
    n = int(m.sum())
    fails = 0
    # THE ROUTE (the control that must read above zero): the hit list held records while the mirror traced - the emitter's
    # image is the decode's (decode_emitter.cpp: the footprint under half a card texel, chance 1)
    recs = []
    for name in ('trace_a', 'trace_b'):
        with open('%s/%s.json' % (data, name)) as f:
            h = json.load(f).get('hits', {})
        recs.append((int(h.get('records', 0)), int(h.get('dropped', 0))))
    print('THE ROUTE: hit-list records while the mirror traced %d / %d (dropped %d / %d: a full list drops a record as NO '
          'SAMPLE and grows - OgreView::sizeHitList - so the rest fills it): the decode answers the emitter\'s image' % (
              recs[0][0], recs[1][0], recs[0][1], recs[1][1]))
    if min(recs[0][0], recs[1][0]) < n:
        print('FAIL: the hit list held fewer records than the emitter\'s %d px in the mirror: the emitter\'s image is not '
              'the decode\'s' % n)
        fails += 1
    if n < 200:
        print('FAIL: %d emitter px in the mirror (< 200): the fixture moved' % n)
        return 1
    meanB = B1[m].mean()
    print('the emitter\'s image: N %d px; the mirrored view reads it at %.1f codes (mean), the mirror at %.1f' % (
        n, meanB, A1[m].mean()))
    if not (20.0 < meanB < 120.0):
        print('FAIL: the emitter reads %.1f codes in the mirrored view, outside (20, 120): twice its light would not show' %
              meanB)
        fails += 1
    # THE LAW: the image equals the mirrored view (F0 1: F 1 at every angle) within the same run's noise pair - the share
    # of px over 2 codes |A - B| (the mean of the two holds) at most the pair |(A1 - A2) + (B1 - B2)| / sqrt 2's share plus
    # 3 standard errors of the difference of two shares at N (flat_mirror.py law_image's form, unboxed: inside the image
    # the emitter is uniform, so no sub-pixel offset moves a code)
    d1, d2 = codes(A1, B1), codes(A2, B2)
    noise = np.abs((A1 - A2) + (B1 - B2)).max(axis=2) / math.sqrt(2.0)
    s_diff = 0.5 * ((d1[m] > 2).mean() + (d2[m] > 2).mean())
    p = max((noise[m] > 2).mean(), 1.0 / n)
    bar = p + 3.0 * math.sqrt(2.0 * p * (1.0 - p) / n)
    print('|A - B| over 2 codes %.3f %% (the two holds %.3f / %.3f %%, max %.1f); the noise pair %.3f %%; the bar %.3f %%' % (
        100 * s_diff, 100 * (d1[m] > 2).mean(), 100 * (d2[m] > 2).mean(), d1[m].max(), 100 * (noise[m] > 2).mean(),
        100 * bar))
    if s_diff > bar:
        print('FAIL: the decoded emitter in the mirror differs from the emitter seen by the mirrored camera beyond its '
              'noise: %.3f %% over 2 codes > %.3f %%' % (100 * s_diff, 100 * bar))
        fails += 1
    sys.stdout.flush()
    return 1 if fails else 0


if __name__ == '__main__':
    sys.exit(main())
