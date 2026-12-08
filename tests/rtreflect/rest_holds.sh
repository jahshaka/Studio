#!/bin/bash
# rtreflect.rest_holds (REFLECT-ESTIMATOR-1 stage 6; the lead's L1: THE CHECKPOINT CLOCK IS LIVE) — EVERY REST REACHES ITS
# STOP WITHIN ITS BOUND, AND THE HELD PICTURE HOLDS.
# jahlab on photon-sealed at rtreflect.sky_invariant's view (the glossy panes, the pillars, the mirror, the lamp, in the
# closed shell) with its mover made a plain alpha-blended pane (a = 0.25, rtreflect.release_no_pop.pane's) - a glossy
# floor's reflections, a blended pane before the mirror, a lamp - 960x540, one stillness window from the stop.
# THE MECHANISM (jah_reflect_check.glsl): every texel still converging folds up to the view's checkpoint T and pauses
# there; the filter measures the stop's share only when every one stands at T, the next frame's trace decides them all
# and T moves on. A texel that never reached T would hold every other texel paused for ever - the view would never hold.
# THE LAWS:
#   (1) LIVENESS: the view's reflection HOLDS (refl_held: the rest's active count read back zero - no texel converging,
#       none paused) within kShotHoldFrames = 1024 frames of the stop (src/bridge/stableoffscreenrender.h: the still
#       shot's own wait, the spec's bound), through any release the rest takes;
#   (2) THE HOLD HOLDS: the two frames after the hold show the same picture (all_max 0: no pixel moved a code).
# ITS CONTROL: the rest's first read-back counts texels still converging (the first refl_rest_active read, > 0 - the
# count reads -1 until a read-back of this rest lands) - a rest with nothing to converge proves no liveness.
# RED ONCE (spikes/reflect-estimator-1/red-once/rtreflect.rest_holds.txt): a FORCED VETO - jahCheckDecides() false, the
# clock never decides: every texel pauses at the first checkpoint and the view never holds.
# usage: rest_holds.sh <jahlab> <work dir>
set -u
LAB=${1:?jahlab}; WD=${2:?work dir}
[ -n "${DISPLAY:-}" ] || { echo "FAIL: no DISPLAY (the rig's)"; exit 1; }
rm -rf "$WD"; mkdir -p "$WD"
V=-1.2,1.8,3.4,0,0.5,-3
BOUND=1024   # kShotHoldFrames (stableoffscreenrender.h)
N=$((BOUND + 3))
printf 'material mover blend 0.25\nrow aaDesktop 0\nroutes gather reflection store\ncamera %s\nstillness teleport:%s/hold:12 %d out=rh\nquit\n' \
    "$V" "$V" "$N" > "$WD/rh.lab"
"$LAB" --headless --no-stdin --size 960x540 --data-root "$WD/data" --env photon-sealed --script "$WD/rh.lab" > "$WD/rh.log" 2>&1
rc=$?
grep -E '^LAB (ROUTES|END|FAILED|REFUSED)' "$WD/rh.log" | sed 's/^/  /'
python3 -I - "$WD/data/stillness/rh.tsv" "$rc" "$BOUND" <<'PY'
import csv, sys
path, rc, bound = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
fails = ["jahlab exited %d" % rc] if rc != 0 else []
def i(r, k):
    return int(float(r[k]))
try:
    rows = [r for r in csv.DictReader(open(path), delimiter='\t') if r['window'] in ('walk', 'teleport')]
except OSError as e:
    rows = []
    fails.append("the stillness door wrote no table (%s)" % e)
if rows:
    active = next((i(r, 'refl_rest_active') for r in rows if i(r, 'refl_rest_active') >= 0), -1)
    held = [k for k in range(len(rows)) if i(rows[k], 'refl_held') == 1]
    rel = [k for k in range(1, len(rows)) if i(rows[k], 'refl_releases') > i(rows[k - 1], 'refl_releases')] \
        if 'refl_releases' in rows[0] else []
    first = next((k for k in held if not rel or k > rel[-1]), None)
    print("%d frames measured; the rest's first read-back active texels %s; releases at %s; the hold at %s (the bound %d)"
          % (len(rows), active, rel, first, bound), flush=True)
    if not active > 0:
        fails.append("(control) no texel converging at the rest's first read-back: the rest proves no liveness")
    if first is None or first > bound:
        fails.append("(1) the view did not hold within %d frames of the stop (held at %s)" % (bound, first))
    elif first + 2 < len(rows):
        after = [i(rows[k], 'all_max') for k in (first + 1, first + 2)]
        print("(2) the two frames after the hold: the largest change %s codes (the law: 0)" % after, flush=True)
        if max(after) > 0:
            fails.append("(2) the held picture moved %s codes in the two frames after the hold" % after)
    else:
        fails.append("(2) the window ended before two frames after the hold")
elif not fails:
    fails.append("the stillness door's table has no window of the stop")
for f in fails:
    print("FAIL:", f, flush=True)
print("rtreflect.rest_holds: %s" % ("FAILED (%d)" % len(fails) if fails else "PASSED"), flush=True)
sys.exit(1 if fails else 0)
PY
