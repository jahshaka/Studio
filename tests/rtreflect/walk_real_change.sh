#!/bin/bash
# rtreflect.walk_real_change.step (REDS-C8, the lead's ruling 17 (i): spikes/reds-c8/RULINGS.md; re-stated by the settle
# rebuild, sub-step A: SPECS/team/architect/DECISION-settle-rebuild.md section 4) — A REAL CHANGE SHOWS IN ITS FIRST FRAME.
# THE MECHANISM (jah_reflect_rest.glsl, rq_reflect_temporal.comp): the shown answer IS the reflection's accumulator - no
# held output, no walk of the displayed colour - and a light step moves the scene's serial, so every texel's rest restarts
# (v := 0: the window falls to the moving count, the step shows live at the moving rate).
# jahlab on photon-sealed at rtreflect.sky_invariant's view (the glossy panes, the pillars, the mirror on the far wall, the
# lamp), 960x540, the AA's input judged (`row aaDesktop 0`: SMAA's edge amplification is U.6's).
# Judged on the MIRROR class (the stillness door: every mirror pixel is answered by the reflection, a metal of roughness 0).
# THE LAW: the lamp at 4x its 8 (`atframe`: the line runs just before window frame K, so the step is the change K - 1 -> K)
# with the view at rest - at frame K the mirror moves by MORE than one code (the step's own size, never held back).
# CONTROL: the view is at rest when the light steps (the door's refl_rest_frames > 0 at K - 1): a step taken while moving
# proves nothing about a hold. The window runs on past K as before (its frame count is the row's price).
# RED ONCE (spikes/reds-c8/red-once/rtreflect.walk_real_change.step.txt): the walk left running across a real change.
# usage: walk_real_change.sh <jahlab> <work dir> [<lab line>...]   (the lines go before the session's own)
set -u
LAB=${1:?jahlab}; WD=${2:?work dir}; shift 2
[ -n "${DISPLAY:-}" ] || { echo "FAIL: no DISPLAY (the rig's)"; exit 1; }
rm -rf "$WD"; mkdir -p "$WD"
V=-1.2,1.8,3.4,0,0.5,-3
K=720   # the step's window frame: well inside the rest (photon-7 0941b25b4: the rest stops at 693)
N=$((K + 420))
{ for l in "$@" "atframe $K lamp lamp intensity 32"; do printf '%s\n' "$l"; done
  printf 'row aaDesktop 0\nroutes gather reflection store\ncamera %s\nstillness teleport:%s/hold:12 %d out=rel\nquit\n' "$V" "$V" "$N"; } > "$WD/step.lab"
"$LAB" --headless --no-stdin --size 960x540 --data-root "$WD/step" --env photon-sealed --script "$WD/step.lab" > "$WD/step.log" 2>&1
RC=$?
grep -E '^LAB (ROUTES|END|FAILED|REFUSED|ATFRAME)' "$WD/step.log" | sed "s/^/  step: /"
[ $RC -eq 0 ] || { echo "FAIL: step: jahlab exited $RC"; tail -5 "$WD/step.log"; }
python3 -I - "$WD" "$K" "$RC" <<'PY'
import csv, os, sys
wd, K, rc = sys.argv[1], int(sys.argv[2]), sys.argv[3]
fails = ["jahlab exited %s" % rc] if rc != "0" else []
def i(r, k):
    return int(float(r[k]))
try:
    rows = [r for r in csv.DictReader(open(os.path.join(wd, "step", "stillness", "rel.tsv")), delimiter='\t')
            if r['window'] in ('walk', 'teleport')]
except OSError as e:
    fails.append("the stillness door wrote no table (%s)" % e)
    rows = None
if rows is not None and (len(rows) <= K or i(rows[1], 'mirror_px') == 0):   # (frame 0, the stop, is the baseline)
    fails.append("(control) no mirror pixel measured in the window, or the window ends before frame %d" % K)
    rows = None
if rows is not None:
    at = rows[K]
    print("step: frames %d..%d mirror's largest change %s codes, rest frames %s; at frame %d %d codes (the law: > 1)" % (
        K - 3, K + 3, [i(rows[k], 'mirror_max') for k in range(K - 3, K + 4)],
        [i(rows[k], 'refl_rest_frames') for k in range(K - 3, K + 4)], K, i(at, 'mirror_max')), flush=True)
    if i(rows[K - 1], 'refl_rest_frames') <= 0:
        fails.append("(control) the view was not at rest at frame %d: the step is not taken at rest" % (K - 1))
    if i(at, 'mirror_max') <= 1:
        fails.append("a real change is lagged: the mirror moved %d code(s) on the light's frame %d (the law: > 1)"
                     % (i(at, 'mirror_max'), K))
for f in fails:
    print("FAIL:", f, flush=True)
print("rtreflect.walk_real_change.step: %s" % ("FAILED (%d)" % len(fails) if fails else "PASSED"), flush=True)
sys.exit(1 if fails else 0)
PY
