#!/usr/bin/env python3
"""mirror_edge_true.py <shot png> - rtreflect.mirror_edge_true's law (mirror_edge_true.sh says the row and the fixture).

A MATERIAL MIRROR's REFLECTED EDGE SITS AT THE MIRRORED GEOMETRY's PROJECTION WITHIN ONE TRACE TEXEL (OLDWAYS-O7: the raster
planar mirror is gone; a mirror is its material and shows the traced reflection). A law of geometry, exact: on jahlab's
`flat-mirror` (src/lab/envs/flat_mirror.cpp) every pixel of the panel looks along the camera's ray, which the flat panel
(z = MZ, normal +z) reflects to (dx, dy, -dz); where that reflected ray meets the checker floor (y = FLOORY, |x|, |z| < 4, 0.5 m
squares, albedo 0.8 / 0.2 as two materials) the square's PARITY is a closed form. A pixel whose parity is the same at every
point within ONE TRACE TEXEL of its centre (Epic traces every pixel: GiParams.h reflectTrace 2, so one texel = one pixel; the
disk sampled on a 0.25 px grid) lies off every reflected edge by more than a texel, and must show its square's class: its
luminance on the light side of the midpoint between the two classes' medians (the albedo ratio is 4: a sampled estimate
within its own error cannot cross a midpoint that far away). ONE such pixel on the wrong side is an edge displaced by more
than a texel: the law is zero, a count of misplaced pixels.
EXCLUDED, each by its own geometry: pixels within one texel of the panel's own outline; reflected rays that leave the floor
(the walls, the ceiling: no checker), that meet it beyond the checker, and every pixel the torus (src/lab/envs/
flat_mirror.cpp: it stands between the camera and the panel) reaches by its bounding sphere along one of three segments:
the camera's ray to the panel (the torus seen directly), the reflected ray to the floor (the torus seen in the mirror), and
the floor point's ray to the room's point lamp (its SHADOW: a point light's shadow lies inside its occluder's bounding
sphere's cone; the row's first run, spikes/oldways-o7/edge-run2, read 126 "misplaced" pixels, every one a light square
darkened by that shadow below its tile's midpoint, at 1-6 px from the nearest analytic edge, the edges themselves true).
The panel casts no shadow in front of itself (the lamp at z 0 is in front of it). The class test is LOCAL: each 24 x 24 px
tile's midpoint from its own two classes' medians (a tile with fewer than 12 pixels of either class is not judged), so the
lamp's falloff and the GI's soft occlusion, which darken both classes of a tile alike, move the midpoint with them.
SENSITIVITY (the first run's picture rolled by whole pixels, judged by this law): x 1 px 0, x 2 px 258, y 1 px 660,
y 2 px 2373 misplaced - an edge more than one texel off its projection reads red.
CONTROL (the law reads something): at least 2,000 judged pixels and both classes in at least 20 tiles; the two classes'
medians differ by a factor of at least 2 (else the mirror shows no checker and the law is vacuous)."""
import math
import sys

import numpy as np
from PIL import Image

# THE ENV (src/lab/envs/flat_mirror.cpp; photon_room.cpp roomShell) and the camera (stopFlatMirror; the lab's look-at,
# vertical field 45 degrees, up +Y)
MZ, PX0, PX1, PY0, PY1 = -1.0, -1.2, 1.2, 0.2, 2.0
EYE, TGT = (-0.6, 1.3, 1.6), (0.0, 1.0, MZ)
CHECK, HALF, FLOORY = 0.5, 4.0, 0.001
TC, TRAD = np.array((1.3, 0.7, 0.2)), 0.4 + 0.12
LAMP = np.array((0.0, 6.0, 0.0))   # photon_room.cpp roomShell: the point lamp
FOVY = 45.0
TEXEL = 1.0          # px: Epic's trace texel (reflectTrace 2, one texel a pixel)
TILE, MINCLASS = 24, 12


def camera(W, H):
    e = np.array(EYE, float)
    f = np.array(TGT, float) - e
    f /= np.linalg.norm(f)
    r = np.cross(f, [0.0, 1.0, 0.0])
    r /= np.linalg.norm(r)
    u = np.cross(r, f)
    ty = math.tan(math.radians(FOVY / 2.0))
    return e, f, r, u, ty, ty * W / H


def _near(a, b):
    """Per row: the segment a -> b passes within the torus' bounding sphere (TC, TRAD)."""
    d = b - a
    ln = np.maximum(np.linalg.norm(d, axis=1), 1e-12)
    dn = d / ln[:, None]
    t = np.clip(np.sum((TC[None, :] - a) * dn, axis=1), 0.0, ln)
    return np.linalg.norm(a + dn * t[:, None] - TC[None, :], axis=1) < TRAD


def classify(px, py, W, H):
    """For sub-pixel positions (px, py) (pixel units, centre of pixel i at i + 0.5): 1 light / 0 dark square seen in the
    mirror, -1 off the floor's checker or not on the panel or near the torus, as arrays of px's shape."""
    e, f, r, u, ty, tx = camera(W, H)
    xn = (px / (0.5 * W) - 1.0) * tx
    yn = (1.0 - py / (0.5 * H)) * ty
    d = f[None, :] * np.ones((xn.size, 1)) + np.outer(xn.ravel(), r) + np.outer(yn.ravel(), u)
    out = np.full(xn.size, -1, dtype=np.int8)
    t = (MZ - e[2]) / d[:, 2]
    hit = e[None, :] + d * t[:, None]
    on = (t > 0) & (hit[:, 0] > PX0) & (hit[:, 0] < PX1) & (hit[:, 1] > PY0) & (hit[:, 1] < PY1)
    rd = d.copy()
    rd[:, 2] = -rd[:, 2]                                       # the flat panel's reflection (normal z)
    s = (FLOORY - hit[:, 1]) / rd[:, 1]
    fl = hit + rd * s[:, None]
    floor = on & (rd[:, 1] < 0) & (np.abs(fl[:, 0]) < HALF) & (np.abs(fl[:, 2]) < HALF)
    # THE TORUS, each of its three ways into a panel pixel, by its bounding sphere along a segment: seen DIRECTLY in front of
    # the panel (eye -> hit), seen IN the mirror (hit -> the floor point), and its SHADOW on the floor point (the floor point
    # -> the room's point lamp: the shadow of a point light lies inside its occluder's bounding sphere's cone)
    near = _near(np.broadcast_to(e, hit.shape), hit) | _near(hit, fl) | _near(fl, np.broadcast_to(LAMP, fl.shape))
    ok = floor & ~near
    par = (np.floor(fl[:, 0] / CHECK).astype(np.int64) + np.floor(fl[:, 2] / CHECK).astype(np.int64)) & 1
    # the env's squares: (ix + iz) odd = dark, ix from -HALF; HALF / CHECK is even, so the parity of the absolute index
    out[ok] = np.where(par[ok] == 1, 0, 1)
    return out.reshape(px.shape)


def main():
    img = np.asarray(Image.open(sys.argv[1]).convert('RGB')).astype(np.float64)
    H, W, _ = img.shape
    lum = img @ np.array([0.2126, 0.7152, 0.0722])
    ys, xs = np.mgrid[0:H, 0:W]
    centre = classify(xs + 0.5, ys + 0.5, W, H)
    same = centre >= 0
    steps = np.arange(-TEXEL, TEXEL + 1e-9, 0.25)
    for oy in steps:
        for ox in steps:
            if ox * ox + oy * oy > TEXEL * TEXEL + 1e-9:
                continue
            same &= classify(xs + 0.5 + ox, ys + 0.5 + oy, W, H) == centre
    judged = wrong = tiles = 0
    ratios = []
    worst = []
    for ty0 in range(0, H, TILE):
        for tx0 in range(0, W, TILE):
            sl = (slice(ty0, ty0 + TILE), slice(tx0, tx0 + TILE))
            m, c, L = same[sl], centre[sl], lum[sl]
            light, dark = L[m & (c == 1)], L[m & (c == 0)]
            if light.size < MINCLASS or dark.size < MINCLASS:
                continue
            ml, md = float(np.median(light)), float(np.median(dark))
            mid = 0.5 * (ml + md)
            tiles += 1
            ratios.append((ml + 0.5) / (md + 0.5))
            bad = (m & (c == 1) & (L <= mid)) | (m & (c == 0) & (L > mid))
            judged += int(light.size + dark.size)
            n = int(bad.sum())
            wrong += n
            if n:
                yy, xx = np.nonzero(bad)
                worst += [(int(tx0 + xx[k]), int(ty0 + yy[k]), int(c[yy[k], xx[k]]), round(float(L[yy[k], xx[k]]), 1),
                           round(mid, 1)) for k in range(min(n, 3))]
    ratio = float(np.median(ratios)) if ratios else 0.0
    print("mirror_edge_true: %dx%d, %d pixels judged in %d tiles (both classes), the light/dark median ratio %.2f, "
          "MISPLACED %d (off an analytic edge by more than one trace texel, on the wrong side of the tile's midpoint)"
          % (W, H, judged, tiles, ratio, wrong))
    for w in worst[:12]:
        print("  misplaced px (%d, %d): predicted %s, luminance %s against the midpoint %s"
              % (w[0], w[1], "light" if w[2] else "dark", w[3], w[4]))
    ok = True
    if judged < 2000 or tiles < 20 or ratio < 2.0:
        print("FAIL: THE CONTROL: %d judged (>= 2000), %d tiles (>= 20), ratio %.2f (>= 2) - the mirror shows no checker"
              % (judged, tiles, ratio))
        ok = False
    if wrong:
        print("FAIL: %d pixel(s) show the other square: a reflected edge more than one trace texel off its projection" % wrong)
        ok = False
    sys.stdout.flush()
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
