#!/usr/bin/env python3
"""mirror_is_view.py <hit|no_loss|print> <session dir> - rtreflect.mirror_is_view's laws (mirror_is_view.sh says the row and
its two sessions). The scenes are jahlab's `flat-mirror` and `flat-mirror-texel` - the same geometry to the millimetre - and
the cameras' rays and the mirrored view's analytic labels are tests/rtreflect/flat_mirror.py's at each session's pose, never
copied.

A MATERIAL MIRROR's PICTURE IS F x THE DIRECT VIEW FROM THE MIRRORED CAMERA: the real view's pixel p sees what the mirrored
camera's p' (p flipped in x) sees directly through the culled panel. F is the panel's own reflectance toward the eye, a
metal's split DFG F0 G2( mu, mu ) for a lobe much narrower than the panel's view (G2 the height-correlated Smith masking
1 / ( 1 + 2 Lambda( mu ) ), Lambda( mu ) = ( sqrt( 1 + alpha^2 tan^2 ) - 1 ) / 2); the envs' panel is base colour 1,
metalness 1: F0 = 1, so F is 1 within 3e-6 at roughness 0.02 and the comparison may be made in display codes, where only a
factor of exactly 1 commutes with the grade (a panel whose F is not within 0.2 % of 1 is refused). That is what a user
compares. But the mirror's hit reads the SURFACE CACHE - a card: its texel, view-independent, its indirect one fixed set of
16 rays a texel - where the direct view shades its own pixel, so the store's own error is in the mirror and not in the
direct view. The row judges WHAT THE HIT READ ADDS to the store's answer, measured against the store's own answer C (the
same view with the arm reflect.decodeShare 0: the card at every hit), and PRINTS the store's own error and the glossy
hit's (DECISION-flat-mirror-decode.md ADDENDUM 5 (d); the lead's rulings of 2026-12-14). THE HIT READ (MIRROR-M2): where the
ray's footprint AND the hit material's own texel are under the card's texel, the hit is SHADED AT THE HIT - its own direct
light by its own shadow rays, its own kD - and keeps the card's indirect layer for the bounce.

`.hit` - PRINTED (the lead's ruling, 2026-12-14: a gain not shown is not judged). THE GAIN. Session 1, `flat-mirror` at a close pose (the eye (0.4,0.5,-0.4) looking at (0.75,0.34,-1); the
  reflected floor ~2 m along the path: a pixel ~6.7 mm there against a floor card texel of 1.56 cm), the panel at roughness
  0.02 (the Mirror Room's): in the mirror the polished torus's SHADOW on the matte floor (the lamp 6 m up), ~1,800 px, its
  edge ~340 px long. The direct view's lamp shadow is its Forward+ lamp's shadow RAY (a hard edge); the hit read's is its own
  shadow ray; the card's is its texel's mean (an edge ~2.5 px wide). Per pixel p of the FLOOR in the panel outside the edge
  band:
      | A( p ) - F B( p' ) - E( p ) |  <=  max( 3 sqrt( vA + vB + vE ) + 1, 1 % of the value )      (display codes)
  * A the real view (reflect.decodeShare 1, shipped), the MEAN of its two holds (the lobe draw's seed 0 and 7919); B the
    direct view (one hold).
  * E THE STORE's OWN ERROR, MEASURED IN THE ROW: the MEDIAN of C - F B over the 11 x 11 pixels of p's own label (the same
    square). The hit read keeps the card's INDIRECT layer, so where it is right A - F B is the store's bounce error - low-
    frequency by physics, smooth over a square: the median's - while the card's texel-wide shadow edge is a minority of the
    window (~2.5 px of 11) and is not in E. A hit read that is WRONG at the hit (its direct light, its kD, its unit: session
    2's pi) or ABSENT (the arm at 0: A is C, the texel-wide edge on the whole shadow's outline) is outside the law.
  * vA, vB the two pictures' variances per pixel: a held picture stopped within ITS BAR, max( one display code at its value,
    1 % of its mean = 1 % / 2.4 of the code - an sRGB code goes as L^(1/2.4) ) (jah_reflect_rest.glsl law 5: the shown
    pixel's), so one hold's variance floor is bar^2 and a mean of two holds' bar^2 / 2; where the pair differs by more (a
    texel CAPPED at the rest's sample cap) the pair MEASURES it: ( X1 - X2 )^2 / 4 is the mean's variance, pooled over the
    5 x 5 pixels of the same label. vE the median's: pi / 2 x ( bar_C^2 + bar_B^2 ) / n, n the window's pixels of the label.
  * + 1: the two pictures' 8-bit roundings, half a code each. 1 % OF THE VALUE: the floor of a sampled estimate (CODING_RULES
    section 5), stated for the law's form.
  * THE EDGE BAND (the silhouette's width law): every pixel within 1 + ceil( 2 alpha / the pixel's angle ) px (Chebyshev) of
    an analytic edge of the mirrored view's geometry (flat_mirror.py's labels: the checker's lines, the room's corners, the
    torus) - one trace texel for the trace's own resolution at an edge, plus the lobe's footprint (2 alpha at the eye at
    most). The shadow's edge is NOT a label edge: it is in the law.
  THE COUNT: a 3-sigma test lets 0.27 % of pixels through by chance; the shown pixels are correlated over the spatial filter
  (at least a 2x2 box at Epic's full-rate trace), so the count's SE is taken over N / 4 clusters of 4: the bar is
  0.0027 N + 3 sqrt( 4 x 0.0027 N ).
  MEASURED (spikes/mirror-m2/fixture/row1/, 2026-12-14): A 447 px over, C (the card alone) 477, the bar 109: the hit read
  does NOT separate from the card here - the floor is seen grazing, so a pixel's footprint ALONG the floor (~3 cm) is over
  the card's texel and the card already resolves the shadow's edge; both reds are the mirror's 1-px offset at the shadow's
  and the checker's edges (the direct view's edge one row above the mirror's: rtreflect.flat_mirror.edges' finding). So
  the line is printed with its numbers, and the hit shaded at the hit has no judged gain yet.
`.no_loss` - JUDGED (the row's one verdict): NO LOSS WHERE THE STORE IS THE FINER ANSWER. Session 2, `flat-mirror-texel` at its close pose (the eye
  (0,0.5,-0.4) looking at (0,0.3,-1)), roughness 0.02: its checker is ONE material whose map holds the squares; a ray
  shader's material is the voxel material POOL, every map at 64 x 64 a slice (12.5 cm a texel on this 8 m floor) where the
  card captured the full map at its 1.56 cm texel - so the card's kD is the finer and the hit read must leave it (its weight
  is the ramp of the coarser of the footprint and the pool's texel). Per pixel of the floor in the panel outside the band:
      | A( p ) - C( p ) |  <=  max( 3 sqrt( vA + vC ) + 1, 1 % of the value ),  vC = bar^2 (one hold)
  the count as above. (The pool's blur, the bound removed: every checker line ~8 px wide, 15.6 codes at 2-3 px from it.)
`.store` - PRINTED (a LAW line, never judged: SETTLE-D's finding). Session 1: | C - F B | over the walls and ceiling, as a
  share of the value - the 16-ray set's frozen error; its cause the set's directions shared by every texel of a plane
  (jah_gather_trip.glsl: jahRayCosineDir in jahConeBasisWorld), so the error is blocks of the scene's edges projected along 16
  fixed directions (spikes/mirror-m2/streaks/).
`.glossy` - PRINTED (a LAW line, never judged: the stream's finding). Session 1: | A - F B | over the polished torus - a
  second bounce (the torus's own lobe seen in the mirror) a view-independent store cannot hold.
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

F0 = 1.0                                                # the envs' panel: base colour 1, metalness 1
ROUGH = 0.02                                            # the panel's perceptual roughness in both sessions
P3 = 0.0027                                             # a two-sided 3-sigma test's chance share
POOL = 2                                                # the pair's pooled variance: 5 x 5
MED = 5                                                 # the store's error's median: 11 x 11
SHADOW = ((0.4, 0.5, -0.4), (0.75, 0.34, -1.0))         # session 1's pose (mirror_is_view.sh)
CLOSE = ((0.0, 0.5, -0.4), (0.0, 0.3, -1.0))            # session 2's pose (flat-mirror-texel's stop)


def pose(p):
    """flat_mirror.py's cameras at a pose: the real eye and target, the mirrored eye (z -> 2 MZ - z)"""
    fm.EYE, fm.TGT = p
    fm.MEYE = (fm.EYE[0], fm.EYE[1], 2.0 * fm.MZ - fm.EYE[2])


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


def window(v, lab, k):
    """the stack of v over the (2k+1)^2 pixels of p's own label (NaN elsewhere)"""
    out = []
    for dy in range(-k, k + 1):
        for dx in range(-k, k + 1):
            same = np.roll(np.roll(lab, dy, 0), dx, 1) == lab
            out.append(np.where(same, np.roll(np.roll(v, dy, 0), dx, 1), np.nan))
    return np.stack(out)


def bar(code):
    """the stop's display bar at a code: max( 1 code, 1 % of the linear value = 1 % / 2.4 of the code )"""
    return np.maximum(1.0, code * (0.01 / 2.4))


def var_of_mean(x1, x2, lab, val):
    """the mean of two holds' variance per pixel: the pair's pooled ( X1 - X2 )^2 / 4, at least bar^2 / 2"""
    d = np.abs(x1 - x2).max(axis=2)
    return np.maximum(np.nanmean(window(d * d / 4.0, lab, POOL), axis=0), bar(val) ** 2 / 2.0)


class Session:
    """a session's pictures at its pose: the panel's pixels, the labels, F, the floor outside the band"""
    def __init__(self, wd, p, names):
        pose(p)
        self.wd = wd
        self.img = {n: fm.load(os.path.join(wd, 'data', 'shots', n + '.png')) for n in names}
        H, W = self.img[names[0]].shape[:2]
        self.M = fm.panel_mask(fm.EYE, W, H)
        self.lab = fm.labels(W, H)[:, ::-1]
        alpha = ROUGH * ROUGH
        e, d = fm.rays(fm.EYE, W, H)
        mu = np.abs(d[..., 2]) / np.linalg.norm(d, axis=-1)
        tan2 = (1.0 - mu * mu) / np.maximum(mu * mu, 1e-12)
        self.F = F0 / (1.0 + 2.0 * 0.5 * (np.sqrt(1.0 + alpha * alpha * tan2) - 1.0))   # F0 G2( mu, mu )
        self.rad = 1 + int(math.ceil(2.0 * alpha / (2.0 * math.tan(math.radians(fm.FOVY / 2.0)) / H)))
        self.out = self.M & ~band(self.lab, self.rad)
        self.floor = self.out & ((self.lab == 1) | (self.lab == 2))

    def f_ok(self):
        if np.abs(self.F[self.M] - 1.0).max() > 0.002:
            print('FAIL: the panel\'s F %.4f..%.4f is not 1 within 0.2 %%: the law needs the linear shot' % (
                self.F[self.M].min(), self.F[self.M].max()))
            return False
        return True


def judge(name, s, d, tol, m, extra, judged=True):
    n = int(m.sum())
    over = m & (d > tol)
    allowed = P3 * n + 3.0 * math.sqrt(4.0 * P3 * n)
    print('LAW mirror_is_view.%s%s: N %d floor px outside a %d-px band; the tolerance median %.2f codes; the excess mean %.2f, '
          'p99 %.1f, max %.1f codes; over the law %d px (%.3f %%), the bar %.1f%s' % (
              name, '' if judged else ' (printed, never judged: the lead\'s ruling)', n, s.rad, np.median(tol[m]), d[m].mean(),
              np.percentile(d[m], 99), d[m].max(), int(over.sum()),
              100.0 * over.sum() / n, allowed, extra), flush=True)
    emap = np.where(s.M, 48.0, 0.0)[..., None] * np.ones(3)
    emap[..., 0] = np.where(m, np.clip(48.0 + 8.0 * np.maximum(d - tol, 0.0), 0.0, 255.0), emap[..., 0])
    fm.Image.fromarray(emap.astype(np.uint8)).save(os.path.join(s.wd, 'errmap_%s.png' % name))
    if judged and over.sum() > allowed:
        ys, xs = np.nonzero(over)
        print('FAIL: %s: %d floor px past the law (the bar %.1f; the first at x %d y %d)' % (
            name, int(over.sum()), allowed, xs[0], ys[0]), flush=True)
        return 1
    return 0


def law_hit(wd):
    s = Session(wd, SHADOW, ('d', 'n_a', 'n_b', 'n_c'))
    if not s.f_ok():
        return 1
    B = s.img['d'][:, ::-1, :]
    A1, A2, C = s.img['n_a'], s.img['n_b'], s.img['n_c']
    if s.floor.sum() < 5000:
        print('FAIL: %d floor px of the panel outside the band (< 5,000): the fixture moved' % s.floor.sum())
        return 1
    Am = 0.5 * (A1 + A2)
    FB = s.F[..., None] * B
    val = np.maximum(Am, B).max(axis=2)
    win = window((C - FB).mean(axis=2), s.lab, MED)   # (the floor is grey: its channels' mean)
    E = np.nanmedian(win, axis=0)
    vE = 0.5 * math.pi * 2.0 * bar(val) ** 2 / np.maximum(np.sum(np.isfinite(win), axis=0), 1)
    tol = np.maximum(3.0 * np.sqrt(var_of_mean(A1, A2, s.lab, val) + bar(val) ** 2 + vE) + 1.0, val * (0.01 / 2.4))
    d = np.abs(Am - FB - E[..., None]).max(axis=2)
    dC = np.abs(C - FB - E[..., None]).max(axis=2)
    extra = '; the store\'s error E mean %+.2f, |E| p99 %.1f codes; the card alone (C) over the same law %d px' % (
        E[s.floor].mean(), np.percentile(np.abs(E[s.floor]), 99), int((s.floor & (dC > tol)).sum()))
    return judge('hit', s, d, tol, s.floor, extra, judged=False)


def law_no_loss(wd):
    s = Session(wd, CLOSE, ('n_a', 'n_b', 'n_c'))
    if not s.f_ok():
        return 1
    A1, A2, C = s.img['n_a'], s.img['n_b'], s.img['n_c']
    if s.floor.sum() < 5000:
        print('FAIL: %d floor px of the panel outside the band (< 5,000): the fixture moved' % s.floor.sum())
        return 1
    Am = 0.5 * (A1 + A2)
    val = np.maximum(Am, C).max(axis=2)
    tol = np.maximum(3.0 * np.sqrt(var_of_mean(A1, A2, s.lab, val) + bar(val) ** 2) + 1.0, val * (0.01 / 2.4))
    return judge('no_loss', s, np.abs(Am - C).max(axis=2), tol, s.floor, '')


def law_print(wd):
    """`.store` and `.glossy`: printed with their numbers (the docstring), never judged"""
    s = Session(wd, SHADOW, ('d', 'n_a', 'n_b', 'n_c'))
    B = s.F[..., None] * s.img['d'][:, ::-1, :]
    walls = s.out & (s.lab >= 3) & (s.lab <= 8)
    torus = s.out & (s.lab == 9)
    if walls.sum() < 1000 or torus.sum() < 500:
        print('FAIL: the walls %d px / the torus %d px (< 1,000 / 500): the fixture moved' % (walls.sum(), torus.sum()))
        return 1
    C = s.img['n_c']
    dC = np.abs(C - B).max(axis=2)
    rel = dC * 2.4 / np.maximum(np.maximum(C, B).max(axis=2), 1.0)   # (a code step's share of the linear value)
    print('LAW mirror_is_view.store (printed, never judged: SETTLE-D\'s finding): the card alone against the direct view '
          'over the walls and ceiling: %d px; |C - F B| mean %.2f codes, p99 %.1f; as a share of the linear value mean %.1f '
          '%%, p99 %.1f %% (the store\'s law: 1 %%)' % (walls.sum(), dC[walls].mean(), np.percentile(dC[walls], 99),
                                                       100.0 * rel[walls].mean(), 100.0 * np.percentile(rel[walls], 99)),
          flush=True)
    A1, A2 = s.img['n_a'], s.img['n_b']
    Am = 0.5 * (A1 + A2)
    d = np.abs(Am - B).max(axis=2)
    val = np.maximum(Am, B).max(axis=2)
    tol = np.maximum(3.0 * np.sqrt(var_of_mean(A1, A2, s.lab, val) + bar(val) ** 2) + 1.0, val * (0.01 / 2.4))
    print('LAW mirror_is_view.glossy (printed, never judged: the stream\'s finding, a glossy hit seen in a mirror): the '
          'polished torus: %d px; over the per-pixel law %d px; |A - F B| mean %.2f codes, p99 %.1f' % (
              torus.sum(), int((torus & (d > tol)).sum()), d[torus].mean(), np.percentile(d[torus], 99)), flush=True)
    return 0


def main():
    verb, wd = sys.argv[1], sys.argv[2]
    want = {'hit': 4, 'print': 4, 'no_loss': 3}.get(verb)
    if want is None:
        print('FAIL: verb %s (hit, no_loss, print)' % verb)
        return 1
    try:
        with open(os.path.join(wd, 'data', 'status.jsonl')) as f:
            st = [json.loads(line) for line in f if line.strip()]
    except (OSError, ValueError) as ex:
        print('FAIL: the session\'s status lines: %s' % ex)
        return 1
    if len(st) != want:
        print('FAIL: %d status lines (%d: one a picture)' % (len(st), want))
        return 1
    return {'hit': law_hit, 'no_loss': law_no_loss, 'print': law_print}[verb](wd)


if __name__ == '__main__':
    sys.exit(main())
