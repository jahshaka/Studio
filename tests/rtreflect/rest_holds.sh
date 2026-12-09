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
#       none paused) within THE DERIVED BOUND B of the rest's last restart R, computed in the run (the lead's L1 and the
#       peers' ruling of 2026-12-08: never a literal). THE DERIVATION (the stop law, RayQuery.h reflectRestNeedMax): every
#       texel stops at v <= V = ceil64(need_max) + 384 samples (at the checkpoint before its window opens it is out of its
#       share, so its need there - taken at every checkpoint the view decides at, the pass's running maximum - is over
#       that v; the window opens one checkpoint, 64 samples, on and it stops 300 samples - 320 at the checkpoints - past
#       that: the architect's DECISION-release ADDENDUM 2); a converging texel short of the view's checkpoint T
#       takes at least k >= 1 rest samples a frame (OgreRayQuery.cpp THE REST'S TAIL BUDGET: k_active = max(k, ...), k =
#       GiQualityFacts::reflectRestRays >= 1), so the slowest reaches T within 64 frames of T's last move, and T moves on
#       the frame after (the temporal pass's LAG / LIVE words, read by the next frame's trace: jah_reflect_check.glsl) - at
#       most 65 frames a checkpoint, V / 64 checkpoints; the view's hold is read back kReaderStaleFrames = 4 frames late
#       (ScreenProbeGather.h). So B = R + 65 x V / 64 + 4, R the window frame of the rest's LAST RESTART - the last
#       release, or the last rise of the converging count (a resumed region restarts its texels at v 0 and catches up to T
#       at k a frame, inside the same 65 a checkpoint), else the window's start. need_max from the session's own `status`
#       (RayQueryStatus::reflectRestNeedMax: the last pass's largest v_need). The window runs kShotHoldFrames = 1024 frames (the
#       still shot's own wait, src/bridge/stableoffscreenrender.h): a bound past it is no verdict on the bound - FAILED;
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
WINDOW=1024   # the window: kShotHoldFrames, the still shot's own wait (stableoffscreenrender.h)
N=$((WINDOW + 3))
printf 'material mover blend 0.25\nrow aaDesktop 0\nroutes gather reflection store\ncamera %s\nstillness teleport:%s/hold:12 %d out=rh\nstatus\nquit\n' \
    "$V" "$V" "$N" > "$WD/rh.lab"
"$LAB" --headless --no-stdin --size 960x540 --data-root "$WD/data" --env photon-sealed --script "$WD/rh.lab" > "$WD/rh.log" 2>&1
rc=$?
grep -E '^LAB (ROUTES|END|FAILED|REFUSED)' "$WD/rh.log" | sed 's/^/  /'
python3 -I - "$WD/data/stillness/rh.tsv" "$rc" "$WINDOW" "$WD/rh.log" <<'PY'
import csv, json, sys
path, rc, window, logp = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]), sys.argv[4]
fails = ["jahlab exited %d" % rc] if rc != 0 else []
need = None   # the session's `status` result (its stdout's LAB STATUS line): the rest's largest v_need
for line in open(logp, errors='replace'):
    if line.startswith('LAB STATUS '):
        need = json.loads(line[len('LAB STATUS '):]).get('reflect', {}).get('restNeedMax')
if need is None:
    fails.append("the session's status carries no reflect.restNeedMax")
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
    end = first if first is not None else len(rows)
    rises = [k for k in range(1, end) if i(rows[k], 'refl_rest_active') > max(i(rows[k - 1], 'refl_rest_active'), 0)]
    R = max([0] + [k for k in rel if k < end] + rises)
    V = (-(-int(need or 0) // 64)) * 64 + 384
    bound = R + (65 * V) // 64 + 4
    print("%d frames measured; the rest's first read-back active texels %s; releases at %s; the converging count rose "
          "last at %s; the hold at %s; need_max %s -> V %d samples; THE DERIVED BOUND B = %d + 65 x %d / 64 + 4 = %d "
          "(the window %d)" % (len(rows), active, rel, rises[-1] if rises else None, first, need, V, R, V, bound, window),
          flush=True)
    if not active > 0:
        fails.append("(control) no texel converging at the rest's first read-back: the rest proves no liveness")
    if need is not None and (first is None or first > bound):
        fails.append("(1) the view did not hold within its derived bound %d (held at %s%s)"
                     % (bound, first, "; the window ended first" if first is None and bound > window else ""))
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
