#!/usr/bin/env python3
"""mirror_room_holds.py <work dir> <release slack> <tail bound> - rtreflect.mirror_room_holds' laws on one session's results
(mirror_room_holds.sh says the row, the scene and the derivations of both bounds): early.jsonl (the lab's `status` after
each of the first frames), s.jsonl (at the first hold, 256 frames after it, at the seed's hold) and the pictures a1, a2
(the first hold and 256 frames later) and b1 (the hold on the lobe draw's disjoint seed)."""
import json
import math
import sys

import numpy as np
from PIL import Image

wd, slack, tail = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
fails = []
early = [json.loads(l) for l in open(wd + "/data/early.jsonl") if l.strip()]
st = [json.loads(l) for l in open(wd + "/data/s.jsonl") if l.strip()]
if len(st) != 3 or not early:
    print("FAIL: %d early and %d hold status lines (3 expected): the session ended early" % (len(early), len(st)))
    sys.exit(1)
held_a, after_a, held_b = (s["reflect"] for s in st)

# THE OWED INPUTS AND THE RELEASE, frame by frame: the first rest frame after the last one with the cards' readers owed,
# and the rest frame the release was first counted at
last_owed, release = None, None
for j in early:
    r = j["reflect"]
    if r["restFrames"] > 0 and j["gi"]["cards"]["readersHoldOwed"]:
        last_owed = r["restFrames"]
    if release is None and r["restReleases"] > 0:
        release = r["restFrames"]
free = (last_owed or 0) + 1
bound = free + slack
print("the rest's inputs owed to rest frame %s; free from rest frame %d; the release at rest frame %s (its bound %d = %d + "
      "2N + 300 + 8 + 3)" % (last_owed, free, release, bound, free))
# (1) ONE RELEASE AT MOST
print("(1) releases over the session: %d (the law: at most 1)" % held_b["restReleases"])
if held_b["restReleases"] > 1:
    fails.append("(1) %d releases" % held_b["restReleases"])
# (2) THE RELEASE WITHIN ITS COUNTED BOUND - none at all only when the rest never saw an input owed
if last_owed is not None:
    if release is None:
        fails.append("(2) the rest saw its inputs owed and did not release within the %d frames read (its bound rest frame %d)"
                     % (len(early), bound))
    elif release > bound:
        fails.append("(2) the release at rest frame %d, past its bound %d" % (release, bound))
# (3) THE HOLD WITHIN ITS COUNTED BOUND: the single tail from the release (or the rest's start) within `tail` rest frames
start = release if release is not None else 0
print("(3) the holds: rest frame %d (the bound %d = %d + %d) and, on seed 7919, rest frame %d (its bound %d)"
      % (held_a["restFrames"], start + tail, start, tail, held_b["restFrames"], tail))
for name, r, lim in (("a", held_a, start + tail), ("b", held_b, tail)):
    if not r["held"]:
        fails.append("(3) hold %s: the reflection not held at the session's rest" % name)
    elif r["restFrames"] > lim:
        fails.append("(3) hold %s at rest frame %d, past its bound %d" % (name, r["restFrames"], lim))


def load(name):
    return np.asarray(Image.open("%s/data/shots/%s.png" % (wd, name)).convert("RGB")).astype(np.int64)


A1, A2, B1 = load("a1"), load("a2"), load("b1")
# (4) THE HOLD IS STILL: 0 codes move in the 256 frames after it (exact codes, every channel)
moved = int(np.count_nonzero(np.any(A1 != A2, axis=2)))
print("(4) px moved in the 256 frames after hold a: %d (the law: 0)" % moved)
if moved:
    fails.append("(4) %d px moved after the hold" % moved)
# ...ITS CONTROL (a zero pass reads above zero once): the same exact-code comparison between the two holds on disjoint
# sequences sees their noise - px differing > 0
seen = int(np.count_nonzero(np.any(A1 != B1, axis=2)))
print("(4) THE CONTROL: px differing between the holds on disjoint sequences: %d (must be > 0)" % seen)
if seen == 0:
    fails.append("(4) THE CONTROL: the comparison saw no px differ between two holds on disjoint sequences")
# PRINTED, NOT JUDGED (the tail's own law is the open red's): the capped texels, the largest displayed SE, and the two holds
# on disjoint sequences (the mean squared luma difference, Rec. 709's weights on the codes: under 2 (1 + 1/12) codes^2
# were every pixel's displayed SE under one code)
w = np.array([0.2126, 0.7152, 0.0722])
d = (A1 * w).sum(axis=2) - (B1 * w).sum(axis=2)
print("PRINTED: capped texels at the holds %d / %d; the largest displayed SE %.3f / %.3f codes; the two holds: mean squared "
      "luma difference %.3f codes^2 (rms %.3f), px differing %d, the largest %d codes"
      % (held_a["restCapped"], held_b["restCapped"], held_a["restShownSeMax"], held_b["restShownSeMax"], float((d * d).mean()),
         math.sqrt(float((d * d).mean())), int(np.count_nonzero(np.any(A1 != B1, axis=2))), int(np.abs(A1 - B1).max())))
for f in fails:
    print("FAIL: " + f)
sys.exit(1 if fails else 0)
