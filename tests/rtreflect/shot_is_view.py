#!/usr/bin/env python3
"""rtreflect.shot_is_view's judge (MIRROR-M1; DECISION-flat-mirror-decode.md ADDENDUM 4 point 2). A = the settled
viewport's presented frame (helpers off), B = the settled SCENE-grade editor.screenshot of the same pose at the same size;
both the window's own display codes. usage: shot_is_view.py <A.png> <B.png> <shotview.json>
THE MIRROR's PIXELS: the viewport's own pick on a 4 px grid (shotview.json 'mirror'), each point its 4 x 4 cell, eroded one
cell (the panel's own silhouette and its AA left out: the law is the reflection's).
THE LAWS
 (0) THE SHOT IS A SETTLED PICTURE OF ITS OWN VIEW: the shot ended at rest (giAtRest) and its own reflection view HELD (the
     shot-view fold: reflectShotValid, reflectShotHeld) - the newborn view's stop passed, not the scene's other views'.
 (1) THE VALUE: two views of one pose estimate one radiance. At rest every texel of each stopped at its bar - SE at most
     max( 1 code, 1 % ) of the shown pixel (RayQueryStatus::reflectRestOpenFrame's law, jah_reflect_rest.glsl) - so per
     pixel and channel |A - B| <= 3 sqrt( SE_A^2 + SE_B^2 ) = 3 sqrt 2 max( 1 code, 1 % ). A 3-sigma bound is broken by
     0.27 % of pixels of an exact estimator and the capped texels' SE is over the bar by design (reflectRestCappedSe), so
     the law is the SHARE over it: at most 1 % of the mirror's pixels (the 1 % rule for a sampled estimate).
 (2) THE SHARPNESS a blur cannot pass: per row of the mirror, the VIEW's steepest reflected edge (a rise >= 30 codes of
     luma in a 17 px window about it); in that same window of EACH picture the edge's width = its rise / its steepest
     one-pixel step (a step spread over w pixels rises rise / w a pixel); an edge the shot lost there (under half the
     view's rise) counts the window's 17 px. A polished mirror's (roughness 0: a delta lobe) reflected edge is as wide as
     the pixel footprint and the AA make it in EITHER view, so the shot's median width <= the view's + 1 px (one pixel:
     two views' AA resolve one edge at most a pixel apart). A filter radius r or a prefiltered (probe) answer widens it
     by ~r px or loses it.
     ITS CONTROL: at least 20 such rows (else the pose shows no reflected edge and the term judges nothing).
RED-ONCE: ~/Developer/spikes/mirror-m1/red-once/rtreflect.shot_is_view.txt (the newborn view dropped from the arbiter's
readers: the shot leaves before its own reflection holds)."""
import json
import sys

import numpy as np
from PIL import Image


def load(p):
    return np.asarray(Image.open(p).convert("RGB"), dtype=np.float64)


A, B = load(sys.argv[1]), load(sys.argv[2])
meta = json.load(open(sys.argv[3]))
fails = []
print("sizes: view %dx%d, shot %dx%d; settle: view %d frames, shot %d frames (atRest %s); the shot's own reflection: "
      "fold %s, rest %d frames, held %s" % (A.shape[1], A.shape[0], B.shape[1], B.shape[0], meta["viewSettle"],
                                            meta["shotSettle"], meta["shotAtRest"], meta["shotValid"], meta["shotRest"],
                                            meta["shotHeld"]))
if A.shape != B.shape:
    print("FAIL: the sizes differ")
    sys.exit(1)
if not (meta["shotAtRest"] and meta["shotValid"] and meta["shotHeld"]):
    fails.append("(0) the shot did not end at rest with its OWN reflection view held")

# the mirror mask
h, w = A.shape[0], A.shape[1]
cells = np.zeros(((h + 3) // 4, (w + 3) // 4), bool)
for x, y in meta["mirror"]:
    cells[y // 4, x // 4] = True
inner = cells.copy()
inner[1:, :] &= cells[:-1, :]
inner[:-1, :] &= cells[1:, :]
inner[:, 1:] &= cells[:, :-1]
inner[:, :-1] &= cells[:, 1:]
inner[0, :] = inner[-1, :] = False
inner[:, 0] = inner[:, -1] = False
mask = np.kron(inner, np.ones((4, 4), bool))[:h, :w]
n = int(mask.sum())
print("mirror: %d grid points, %d px inside it" % (len(meta["mirror"]), n))
if n < 2000:
    print("FAIL: the mirror covers %d px (< 2000): the harness's pose does not show it" % n)
    sys.exit(1)

# (1) THE VALUE
d = np.abs(A - B)[mask]
bound = 3.0 * np.sqrt(2.0) * np.maximum(1.0, 0.01 * np.maximum(A, B)[mask])
over = (d > bound).any(axis=1)
share = 100.0 * float(over.mean())
print("(1) value: mean |A-B| %.3f codes, mean (B-A) %+.3f, p99 %.1f, max %.0f; over 3 SE: %d px = %.3f %% (law <= 1 %%)" %
      (float(d.mean()), float((B - A)[mask].mean()), float(np.percentile(d, 99)), float(d.max()), int(over.sum()), share))
if share > 1.0:
    fails.append("(1) %.3f %% of the mirror's pixels differ by more than 3 SE (> 1 %%)" % share)
whole = np.abs(A - B)
print("    (the whole frame, printed: mean |A-B| %.3f, p99 %.1f)" % (float(whole.mean()), float(np.percentile(whole, 99))))

# (2) THE SHARPNESS
lum = np.array([0.2126, 0.7152, 0.0722])


YA, YB = A @ lum, B @ lum
HALF = 8                                       # the window about each edge: wider than any blur this row must see


def width(seg):
    """a step's width in a window: its rise (max - min) over its steepest one-pixel step; the whole window when flat"""
    c = float(seg.max() - seg.min())
    g = float(np.abs(np.diff(seg)).max())
    return c / g if g > 0.0 else float(seg.size)


wa, wb = [], []
for r in range(h):
    xs = np.nonzero(mask[r])[0]
    if xs.size < 4 * HALF:
        continue
    lo, hi = xs[0] + HALF, xs[-1] - HALF       # the edge's window inside the mirror
    if hi <= lo:
        continue
    steps = np.abs(np.diff(YA[r, lo - HALF:hi + HALF]))[HALF:HALF + hi - lo]
    # (a window wholly on the mirror: an object standing in front of it is not its reflection)
    inside = np.array([mask[r, x - HALF:x + HALF + 1].all() for x in range(lo, hi)])
    if not inside.any():
        continue
    x0 = lo + int(np.argmax(np.where(inside, steps, -1.0)))   # THE VIEW's steepest reflected edge in this row
    sa, sb = YA[r, x0 - HALF:x0 + HALF + 1], YB[r, x0 - HALF:x0 + HALF + 1]
    if float(sa.max() - sa.min()) < 30.0:
        continue
    wa.append(width(sa))
    # the shot's width AT THE SAME PLACE; an edge the shot lost (under half the view's rise there) is the window wide
    wb.append(width(sb) if float(sb.max() - sb.min()) >= 0.5 * float(sa.max() - sa.min()) else float(sb.size))
wa, wb = np.array(wa), np.array(wb)
ma = float(np.median(wa)) if wa.size else -1.0
mb = float(np.median(wb)) if wb.size else -1.0
print("(2) sharpness: %d rows with a reflected edge (control >= 20); its median width at the view's edges: view %.2f px, "
      "shot %.2f px (law: shot <= view + 1)" % (wa.size, ma, mb))
if wa.size < 20:
    fails.append("(2) the control: %d rows with a reflected edge in the view (< 20)" % wa.size)
elif mb > ma + 1.0:
    fails.append("(2) the shot's reflected edges are %.2f px wide against the view's %.2f (> + 1 px)" % (mb, ma))
for f in fails:
    print("FAIL: " + f)
sys.exit(1 if fails else 0)
