#!/usr/bin/env python3
"""mirror_is_view.py <data root> - rtreflect.mirror_is_view's law (mirror_is_view.sh says the row and the session). The scene
and the cameras are flat_mirror.py's (jahlab's `flat-mirror`): its geometry - the panel's pixels, the mirrored view's analytic
labels - is read from there, never copied.

THE LAW, per pixel p of the panel (2 cm inside its edge) outside the EDGE BAND, at each roughness r of the panel:
    | A( p ) - F( p ) B( p' ) |  <=  max( 3 sqrt( sA^2 + sB^2 ) + 1, 1 % of the value )      (display codes)
  * A the real view, B the direct view from the mirrored camera, p' = p flipped in x (exact for a flat mirror); each the
    MEAN of its two holds (the lobe draw's seed 0 and 7919).
  * F THE MIRROR's OWN REFLECTANCE toward the eye: a metal's split DFG F0 A( mu, r ) + w B( mu, r ) - for a lobe much
    narrower than the panel's view (alpha <= 0.0025 here) the reflected direction's cosine equals the view's, and the
    directional albedo is the height-correlated Smith masking G2( mu, mu ) = 1 / ( 1 + 2 Lambda( mu ) ), Lambda( mu ) =
    ( sqrt( 1 + alpha^2 tan^2 ) - 1 ) / 2, times F0 (Schlick's F at F0 1 is 1 at every angle). The env's panel is base
    colour 1, metalness 1: F0 = 0.04 + 1 x ( 1 - 0.04 ) = 1, so F is 1 within 3e-6 at every roughness here - and the
    comparison may be made in display codes, where only a factor of exactly 1 commutes with the grade. A panel whose F
    is not within 0.2 % of 1 (half a code at 255) is refused: its law needs the linear shot (`hdr`), not the codes.
  * sA, sB THE STANDARD ERRORS OF THE TWO MEANS, per pixel: each held picture's estimator stopped within ITS BAR, max( one
    display code at its value, 1 % of its mean ) (jah_reflect_rest.glsl law 5: the shown pixel's), so the mean of two
    independent holds is within bar / sqrt( 2 ) - its variance floor bar^2 / 2, the bar's 1 % being 1 % / 2.4 of the code
    (the encode's slope: an sRGB code goes as L^(1/2.4)); and where a texel stopped OVER its bar (CAPPED at the rest's
    1,024 samples: the cap's residual, published as restCappedSe) the pair MEASURES it - ( X1 - X2 )^2 / 4 estimates the
    mean's variance, pooled over the 5 x 5 pixels of the same label about p (25 draws: a chi-square of ~25 degrees). s^2 =
    max( that, bar^2 / 2 ). (The direct view's matte room is the gather's, not re-drawn by the seed: its bar alone.)
  * + 1: the two pictures' 8-bit roundings, half a code each.
  * 1 % OF THE VALUE: the floor of a sampled estimate (CODING_RULES section 5) - 1 % / 2.4 of the code; under the 3 SE
    term at every code here, stated for the law's form.
  * THE EDGE BAND (the silhouette's width law): every pixel within 1 + ceil( 2 alpha / the pixel's angle ) px (Chebyshev)
    of an analytic edge of the mirrored view's geometry (flat_mirror.py labels: the checker's lines, the room's corners,
    the opening, the torus) - one trace texel for the trace's own resolution at an edge (flat_mirror.sh), plus the
    lobe's footprint: GGX's half-vector spreads ~alpha, the reflected direction 2 alpha, and a point t behind the mirror
    seen from d in front subtends 2 alpha t / ( d + t ) < 2 alpha at the eye. An edge in the mirror wider than the band
    puts its blur on pixels OUTSIDE it, where the per-pixel law reads it.
  THE COUNT: a 3-sigma test lets 0.27 % of pixels through by chance; the shown pixels are correlated over the spatial
  filter (at least a 2x2 box at Epic's full-rate trace), so the count's SE is taken over N / 4 clusters of 4: the bar is
  0.0027 N + 3 sqrt( 4 x 0.0027 N ). Over it at ANY roughness: FAIL.
"""
import importlib.util
import json
import math
import os
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
_spec = importlib.util.spec_from_file_location('flat_mirror', os.path.join(HERE, 'flat_mirror.py'))
fm = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(fm)

# the real view's pairs (seed 0, seed 7919), the panel's perceptual roughness (alpha = r^2) and their status lines
ROUGH = (('r0_a', 'r0_b', 0.0, 1, 3), ('r002_a', 'r002_b', 0.02, 5, 4), ('r005_a', 'r005_b', 0.05, 6, 7))
F0 = 1.0                                                # the env's panel: base colour 1, metalness 1
P3 = 0.0027                                             # a two-sided 3-sigma test's chance share
POOL = 2                                                # the pooled SE's window: 5 x 5


def band(lab, k):
    """every pixel with a pixel of another label within Chebyshev distance k (and the frame's outer k rows / columns)"""
    b = np.zeros(lab.shape, bool)
    for dy in range(-k, k + 1):
        for dx in range(-k, k + 1):
            if dx or dy:
                b |= np.roll(np.roll(lab, dy, 0), dx, 1) != lab
    b[:k, :] = b[-k:, :] = True
    b[:, :k] = b[:, -k:] = True
    return b


def pooled(v, lab):
    """the mean of v over the 5 x 5 pixels of p's own label"""
    s = np.zeros(v.shape)
    n = np.zeros(v.shape)
    for dy in range(-POOL, POOL + 1):
        for dx in range(-POOL, POOL + 1):
            same = np.roll(np.roll(lab, dy, 0), dx, 1) == lab
            s += np.where(same, np.roll(np.roll(v, dy, 0), dx, 1), 0.0)
            n += same
    return s / np.maximum(n, 1.0)


def reflectance(alpha, W, H):
    """F( p ) = F0 G2( mu, mu ) per pixel of the real view (the docstring)"""
    e, d = fm.rays(fm.EYE, W, H)
    mu = np.abs(d[..., 2]) / np.linalg.norm(d, axis=-1)
    tan2 = (1.0 - mu * mu) / np.maximum(mu * mu, 1e-12)
    lam = 0.5 * (np.sqrt(1.0 + alpha * alpha * tan2) - 1.0)
    return F0 / (1.0 + 2.0 * lam)


def bar(code):
    """the stop's display bar at a code: max( 1 code, 1 % of the linear value = 1 % / 2.4 of the code )"""
    return np.maximum(1.0, code * (0.01 / 2.4))


def var_of_mean(x1, x2, lab, val):
    """the mean of two holds' variance per pixel: the pair's pooled ( X1 - X2 )^2 / 4, at least bar^2 / 2"""
    d = np.abs(x1 - x2).max(axis=2)
    return np.maximum(pooled(d * d / 4.0, lab), bar(val) ** 2 / 2.0)


def main():
    root = sys.argv[1]
    shots = os.path.join(root, 'shots')
    try:
        with open(os.path.join(root, 'status.jsonl')) as f:
            st = [json.loads(line) for line in f if line.strip()]
    except (OSError, ValueError) as ex:
        print('FAIL: the session\'s status lines: %s' % ex)
        return 1
    if len(st) != 8:
        print('FAIL: %d status lines (8: the direct view and the three roughnesses, two seeds each)' % len(st))
        return 1

    def published(s):
        r = s.get('reflect', {})
        return 'stopped %.3f, capped %.3f' % (float(r.get('restStoppedSe', 0.0)), float(r.get('restCappedSe', 0.0)))
    B1 = fm.load(os.path.join(shots, 'd_a.png'))[:, ::-1, :]
    B2 = fm.load(os.path.join(shots, 'd_b.png'))[:, ::-1, :]
    H, W = B1.shape[:2]
    Bm = 0.5 * (B1 + B2)
    M = fm.panel_mask(fm.EYE, W, H)
    lab = fm.labels(W, H)[:, ::-1]
    pixAngle = 2.0 * math.tan(math.radians(fm.FOVY / 2.0)) / H
    print('the direct view: the reflection\'s published SE over its bar %s / %s; its seed pair max %d codes on the panel' % (
        published(st[0]), published(st[2]), int(np.abs(B1 - B2).max(axis=2)[M].max())))
    fails = 0
    for a1, a2, r, k1, k2 in ROUGH:
        A1 = fm.load(os.path.join(shots, a1 + '.png'))
        A2 = fm.load(os.path.join(shots, a2 + '.png'))
        Am = 0.5 * (A1 + A2)
        alpha = r * r
        F = reflectance(alpha, W, H)
        if np.abs(F[M] - 1.0).max() > 0.002:
            print('FAIL: roughness %.2f: the panel\'s F %.4f..%.4f is not 1 within 0.2 %%: the law needs the linear shot' % (
                r, F[M].min(), F[M].max()))
            return 1
        rad = 1 + int(math.ceil(2.0 * alpha / pixAngle))
        m = M & ~band(lab, rad)
        n = int(m.sum())
        if n < 1000:
            print('FAIL: roughness %.2f: %d panel px outside the band (< 1,000): the fixture moved' % (r, n))
            return 1
        val = np.maximum(Am, Bm).max(axis=2)
        d = np.abs(Am - F[..., None] * Bm).max(axis=2)
        vA, vB = var_of_mean(A1, A2, lab, val), var_of_mean(B1, B2, lab, val)
        tol = np.maximum(3.0 * np.sqrt(vA + vB) + 1.0, val * (0.01 / 2.4))
        over = m & (d > tol)
        allowed = P3 * n + 3.0 * math.sqrt(4.0 * P3 * n)
        print('roughness %.2f (alpha %.4f): N %d panel px outside a %d-px band; F %.6f..%.6f; published SE over its bar %s '
              '/ %s; the tolerance %.2f..%.2f codes (median %.2f); |A - F B| mean %.2f, p99 %.1f, max %.1f; over the law '
              '%d px (%.3f %%), the bar %.1f' % (
                  r, alpha, n, rad, F[M].min(), F[M].max(), published(st[k1]), published(st[k2]), tol[m].min(), tol[m].max(),
                  np.median(tol[m]), d[m].mean(), np.percentile(d[m], 99), d[m].max(), int(over.sum()),
                  100.0 * over.sum() / n, allowed))
        for rname, reg in fm.regions(lab):
            rm = m & reg
            if rm.sum():
                print('  %s: %d px, over %d, |A - F B| mean %.2f, p99 %.1f, max %.1f; the tolerance median %.2f' % (
                    rname, rm.sum(), int((over & reg).sum()), d[rm].mean(), np.percentile(d[rm], 99), d[rm].max(),
                    np.median(tol[rm])))
        # (the error map beside the pictures, for a reader: the excess over the tolerance, x 8, red; the panel grey)
        emap = np.where(m, 48.0, 0.0)[..., None] * np.ones(3)
        emap[..., 0] = np.where(m, np.clip(48.0 + 8.0 * np.maximum(d - tol, 0.0), 0.0, 255.0), 0.0)
        fm.Image.fromarray(emap.astype(np.uint8)).save(os.path.join(root, 'errmap_%s.png' % a1[:-2]))
        if over.sum() > allowed:
            ys, xs = np.nonzero(over)
            print('FAIL: roughness %.2f: %d panel px differ from F x the direct view past 3 SE (the bar %.1f; the first at '
                  'x %d y %d)' % (r, int(over.sum()), allowed, xs[0], ys[0]))
            fails += 1
    sys.stdout.flush()
    return 1 if fails else 0


if __name__ == '__main__':
    sys.exit(main())
