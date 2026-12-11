"""mirror_room_holds.py <work dir> <slack> <trace texels> - rtreflect.mirror_room_holds' laws on one session's results
(mirror_room_holds.sh says the row, the scene and the derivation of the bound): s.jsonl (the lab's `status` at the first
hold, 256 frames after it, and at the seed's hold) and the pictures a1, a2 (the first hold and 256 frames later) and b1
(the hold on the lobe draw's disjoint seed)."""
import json
import sys

import numpy as np
from PIL import Image

wd, slack, texels = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
fails = []
st = [json.loads(l) for l in open(wd + "/data/s.jsonl") if l.strip()]
if len(st) != 3:
    print("FAIL: %d status lines (3 expected): the session ended early" % len(st), flush=True)
    sys.exit(1)
held_a, after_a, held_b = (s["reflect"] for s in st)

# (1) THE BOUND: the hold within kReflectRestCap + kFramesInFlight rest frames of the stop windows' open
for name, r in (("a", held_a), ("b", held_b)):
    opened, at = r["restOpenFrame"], r["restFrames"]
    print("(1) hold %s: every texel stopped at rest frame %d; the stop windows opened at rest frame %d; %d frames after "
          "it (the bound %d)" % (name, at, opened, at - opened, slack), flush=True)
    if opened <= 0:
        fails.append("(1) hold %s: the stop windows never opened (restOpenFrame %d)" % (name, opened))
    elif at - opened > slack:
        fails.append("(1) hold %s: %d frames after the windows opened, past the bound %d" % (name, at - opened, slack))


def load(name):
    return np.asarray(Image.open("%s/data/shots/%s.png" % (wd, name)).convert("RGB")).astype(np.int64)


# (2) SETTLED IS HELD
A1, A2, B1 = load("a1"), load("a2"), load("b1")
moved = int(np.count_nonzero(np.any(A1 != A2, axis=2)))
print("(2) px moved in the 256 frames after hold a: %d (the law: 0); held after them: %s" % (moved, after_a["held"]),
      flush=True)
if moved:
    fails.append("(2) %d px moved after the hold" % moved)
if not after_a["held"]:
    fails.append("(2) the view no longer held 256 frames after its hold")
seen = int(np.count_nonzero(np.any(A1 != B1, axis=2)))
print("(2) THE CONTROL: px differing between the holds on disjoint sequences: %d (must be > 0), the largest %d codes"
      % (seen, int(np.abs(A1 - B1).max())), flush=True)
if seen == 0:
    fails.append("(2) THE CONTROL: the comparison saw no px differ between two holds on disjoint sequences")

# (3) THE CAPPED TEXELS, counted and printed
ceiling = texels // 100
for name, r in (("a", held_a), ("b", held_b)):
    print("(3) hold %s: %d capped texels (the ceiling %d, 1 %% of %d); their largest SE over its bar %.3f"
          % (name, r["restCapped"], ceiling, texels, r["restCappedSe"]), flush=True)
    if r["restCapped"] < 0:
        fails.append("(3) hold %s: no capped count read for its rest" % name)
    elif r["restCapped"] > ceiling:
        fails.append("(3) hold %s: %d capped texels, over the ceiling %d" % (name, r["restCapped"], ceiling))
for f in fails:
    print("FAIL: " + f, flush=True)
sys.exit(1 if fails else 0)
