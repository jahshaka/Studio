#!/usr/bin/env python3
"""editor.shot_no_wait's judge. usage: shot_no_wait.py <later.png> <later.json> <now.png> <now.json>
THE LAWS
 (i) NO FRAME INSIDE THE CALL, exact: the frames the engine began between the ask and the delivery are the driver's ticks.
 (ii) THE EDITOR GOES ON, exact: every one of those ticks presented a frame of the editor's own view; at least the frames
      the picture waited for.
 (iii) THE PICTURE IS THE CONVERGED ONE: both forms end converged, and the delivered picture agrees with the one drawn
      inside the call. The plain grade is linear, so a pixel's error is its published share of it: SE = value x hypot(the
      diffuse mean's, 0.22 x the rough lobe's). 0.22: every surface is the grey 0.456 at F0 0.04 and roughness 1, whose lobe
      returns at most 0.1 of the light (its directional albedo at a grazing view), 0.1 / 0.456 of the diffuse light. THE FAMILY FORM: the 99th percentile
      of (|a - b| - 1 code) / sqrt(SE_a^2 + SE_b^2) is at most 3. THE MEAN TEST: |mean(a - b)| is at most 3 times its own
      error, the 8 x 8 blocks' means taken as the independent values (the pixels share samples), + 0.5 code of rounding.
RED-ONCE: ~/Developer/spikes/photon-rewrite/red-once/p5-c5-shot.txt (the live verb given the form that draws inside the call)."""
import json
import sys

import numpy as np
from PIL import Image

a, b = (np.asarray(Image.open(p).convert("RGB"), dtype=np.float64) for p in (sys.argv[1], sys.argv[3]))
later, now = (json.load(open(p)) for p in (sys.argv[2], sys.argv[4]))
fails = []
print("later:", later)
print("now:  ", now)


def law(ok, text):
    print(("ok: " if ok else "FAIL: ") + text)
    if not ok:
        fails.append(text)


law(later["live"] and not now["live"], "the two runs are the two forms")
law(later["begun"] == later["rendered"], "(i) %d frames begun, %d of them the driver's ticks" % (later["begun"], later["rendered"]))
law(later["presented"] == later["rendered"] >= later["frames"] >= 2,
    "(ii) %d ticks, %d presented by the editor's view, the picture waited %d" % (later["rendered"], later["presented"], later["frames"]))
law(later["converged"] and now["converged"], "(iii) both pictures converged (%s, %s)" % (later["converged"], now["converged"]))
law(a.mean() > 10.0, "the picture is lit: its mean is %.1f codes" % a.mean())
sa, sb = (float(np.hypot(j["se"][0], 0.22 * j["se"][2])) if min(j["se"][0], j["se"][2]) > 0 else 0.0 for j in (later, now))
law(sa > 0.0 and sb > 0.0, "both errors are published (%.4f, %.4f of the light)" % (sa, sb))
d = a - b
s = np.maximum(np.hypot(sa * a, sb * b), 1e-3)
q = float(np.percentile((np.abs(d) - 1.0) / s, 99))
law(q <= 3.0, "(iii) the 99th percentile of |a - b| less a code is %.3f of its error (at most 3); the largest difference %.0f codes" % (q, np.abs(d).max()))
blocks = d.reshape(d.shape[0] // 8, 8, d.shape[1] // 8, 8, 3).mean(axis=(1, 3))
bar = 3.0 * blocks.std() / np.sqrt(blocks[..., 0].size) + 0.5
law(abs(d.mean()) <= bar, "(iii) the mean difference is %.4f codes (at most %.4f)" % (d.mean(), bar))
print("editor.shot_no_wait: %s" % ("PASSED" if not fails else "FAILED (%d)" % len(fails)))
sys.exit(1 if fails else 0)
