#!/bin/bash
# gi.first_frames (FIRST-FRAMES-FIX; plan 1.6, GATHER-TRUTH-1 stage 9e) — TWO PROCESSES AT AN EQUAL INPUT DRAW EQUAL CODES FROM
# THE FIRST FRAME: jahlab twice on photon-sealed (photon-glass's fixture in the CLOSED shell; irisgl/lab/envs/photon_room.cpp),
# 960x540, rtreflect.sky_invariant's view and its first sky's schedule (`sky brightness 1.001` then `1.002`), the GI's
# route declared, then `frames 1` / `shot kN` for N = 1..8 from the first frame - the frames BEFORE the GI arm exists and the
# frames it is built in. THE LAW (CODING_RULES § 1-2: a fixed 1/60 s step, no wall clock; a frame's picture is a function of
# its input and its frame): every shot of the two processes compares EXACT (CODING_RULES § 6: exact codes), 0 px differ.
# Two PROCESSES, not two sessions of one: the boot's per-process state (the device's memory, the pipelines) is in the input.
# CONTROL (reads above zero): a third process at a deliberately different input - the camera 1 cm along x - must differ from
# the first at every k (the comparator sees a difference). THE BASE (Studio 0ff897273): frames 2-5 differed in 8-px blocks
# up to 27 codes - the hit list OVERFLOWED (every gather ray a decode record before the caches exist: 522,240 records a
# frame against 291,840) and which records it kept was the GPU's order of the appends; the fix: an overflowed frame shades
# no record (rq_hit_composite.comp; spikes/first-frames/fix/REPORT.md).
# usage: first_frames.sh <jahlab> <work dir>
set -u
LAB=${1:?jahlab}; WD=${2:?work dir}
[ -n "${DISPLAY:-}" ] || { echo "FAIL: no DISPLAY (the rig's)"; exit 1; }
rm -rf "$WD"; mkdir -p "$WD"
session() {   # <name> <camera>
    { printf 'row aaDesktop 0\nsky brightness 1.001\nsky brightness 1.002\nroutes gather reflection store\ncamera %s\n' "$2"
      for k in 1 2 3 4 5 6 7 8; do printf 'frames 1\nshot k%s\n' "$k"; done
      printf 'quit\n'; } > "$WD/$1.lab"
    "$LAB" --headless --no-stdin --size 960x540 --data-root "$WD/$1" --env photon-sealed --script "$WD/$1.lab" > "$WD/$1.log" 2>&1
    local rc=$?
    grep -E '^LAB (ROUTES|END|FAILED|REFUSED)' "$WD/$1.log" | sed "s/^/  $1: /"
    [ $rc -eq 0 ] || { echo "FAIL: jahlab ($1) exited $rc"; tail -5 "$WD/$1.log"; exit 1; }
}
session a -1.2,1.8,3.4,0,0.5,-3
session b -1.2,1.8,3.4,0,0.5,-3
session c -1.19,1.8,3.4,0,0.5,-3
python3 -I - "$WD" <<'PY'
import os, sys
from PIL import Image, ImageChops
wd = sys.argv[1]
fails = []
def img(s, k):
    p = os.path.join(wd, s, "shots", "k%d.png" % k)
    return Image.open(p).convert("RGB") if os.path.exists(p) else None
def diff(a, b):
    """(px that differ, the largest channel difference, px): exact codes, every channel"""
    r, g, bl = ImageChops.difference(a, b).split()
    h = ImageChops.lighter(ImageChops.lighter(r, g), bl).histogram()
    return sum(h[1:]), max([v for v in range(256) if h[v]] or [0]), sum(h)
for k in range(1, 9):
    a, b, c = img("a", k), img("b", k), img("c", k)
    if a is None or b is None or c is None or a.size != b.size or a.size != c.size:
        fails.append("k%d: a shot is missing or differs in size" % k); continue
    px, mx, tot = diff(a, b)
    cpx, cmx, _ = diff(a, c)
    print("k%d: equal inputs %d of %d px differ, max %d codes (the law: 0) | (control) the camera 1 cm aside %d px, max %d "
          "(must differ)" % (k, px, tot, mx, cpx, cmx), flush=True)
    if px:
        fails.append("k%d: two processes at an equal input differ on %d px, max %d codes" % (k, px, mx))
    if not cpx:
        fails.append("(control) k%d: the camera 1 cm aside reads no difference: the comparator proves nothing" % k)
for f in fails: print("FAIL:", f)
print("gi.first_frames: %s" % ("FAILED (%d)" % len(fails) if fails else "PASSED"))
sys.exit(1 if fails else 0)
PY
