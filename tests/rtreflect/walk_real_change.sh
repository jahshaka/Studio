#!/bin/bash
# rtreflect.walk_real_change (REDS-C8, the lead's rulings 17 (i) and 17'' (b): spikes/reds-c8/RULINGS.md) — A REAL CHANGE IS
# NEVER LAGGED BY THE SHOWN PIXEL's WALK.
# THE MECHANISM (rq_reflect_walk.comp; OgreRayQuery.cpp recordReflect, THE REAL-CHANGE LIST): at every rest frame the
# composite's pixels the reflection answers are held and walked at most one display code a frame toward the live
# composite - an estimate converging reaches the screen without a pop - and a REAL CHANGE ends the walk at once: the live
# picture shows in its first frame (what moves, moves). A walk left running across a real change would bound the change
# to one code a frame on every walked pixel (the mirror's here) - the lag this row guards.
# jahlab on photon-sealed at rtreflect.sky_invariant's view (the glossy panes, the pillars, the mirror on the far wall, the
# lamp), 960x540, the AA's input judged (`row smaa -1`, as rtreflect.release_no_pop: SMAA's edge amplification is U.6's).
# TWO CASES, a session each, judged on the MIRROR class (stillness door: the mirror's pixels, every one answered by the
# reflection - a metal of roughness 0 - so every one walked while the walk runs):
#   step       A LIGHT CHANGED MID-WALK SHOWS IN ITS FIRST FRAME (ruling 17 (i)): the lamp at 4x its 8 (`atframe`: the line
#              runs just before window frame K, so the step is the change K - 1 -> K). THE LAW: at frame K the mirror moves
#              by MORE than one code (the step's own size - a light's 4x on what the mirror reflects); its CONTROLS: the walk
#              ran at frame K - 1 (refl_walk 1) - the step lands mid-walk - and the real change ended it at K (refl_walk 0).
#   particles  A PARTICLE EMITTER OVER THE MIRROR AT REST IS NEVER SMEARED (ruling 17'' (b): a raster change no ray reads -
#              OgreScene::rasterChangeSerial): `particles` before the mirror, the clock running (`play on`), the view still,
#              the bloom off (`row bloom 0`: it runs after the walk and spreads the bright quads' glow over the mirror
#              every frame - measured 3-6 codes on ~20,000 mirror pixels a frame with the walk running: a post the walk
#              never bounds, as the AA).
#              THE LAW: on every window frame from 1 at the view's rest the mirror moves by more than one code (the
#              particles shown as they move) and the walk never runs (refl_walk 0); its CONTROL: the view rests while they
#              play (refl_rest_frames > 0 on at least 50 frames - a view that never rests proves nothing).
# RED ONCE (spikes/reds-c8/red-once/): step - the walk left running across a real change (the list ignored); particles -
# the raster-change serial off.
# usage: walk_real_change.sh <jahlab> <work dir> [<lab line>...]   (the lines go before both cases' own)
set -u
LAB=${1:?jahlab}; WD=${2:?work dir}; shift 2
[ -n "${DISPLAY:-}" ] || { echo "FAIL: no DISPLAY (the rig's)"; exit 1; }
rm -rf "$WD"; mkdir -p "$WD"
V=-1.2,1.8,3.4,0,0.5,-3
K=200         # the step's window frame: inside the rest (it begins ~95 frames after the stop; the release lands ~360 on)
fail=0
run_case() {   # <name> <frames> <lab line>...
    local name=$1 n=$2; shift 2
    { for l in "${PRE[@]}" "$@"; do printf '%s\n' "$l"; done
      printf 'row smaa -1\nroutes gather reflection store\ncamera %s\nstillness teleport:%s/hold:12 %d out=rel\nquit\n' "$V" "$V" "$n"; } > "$WD/$name.lab"
    "$LAB" --headless --no-stdin --size 960x540 --data-root "$WD/$name" --env photon-sealed --script "$WD/$name.lab" > "$WD/$name.log" 2>&1
    local rc=$?
    grep -E '^LAB (ROUTES|END|FAILED|REFUSED|ATFRAME|PARTICLES|PLAY)' "$WD/$name.log" | sed "s/^/  $name: /"
    [ $rc -eq 0 ] || { echo "FAIL: $name: jahlab exited $rc"; tail -5 "$WD/$name.log"; fail=$((fail + 1)); }
}
PRE=("$@")
run_case step $((K + 8)) "atframe $K lamp lamp intensity 32"
run_case particles 220 "row bloom 0" "particles 0,1.4,-3.5" "play on"
python3 -I - "$WD" "$fail" "$K" <<'PY'
import csv, os, sys
wd, K = sys.argv[1], int(sys.argv[3])
fails = ["%s jahlab run(s) failed" % sys.argv[2]] if sys.argv[2] != "0" else []
def i(r, k):
    return int(float(r[k]))
def table(case):
    try:
        rows = [r for r in csv.DictReader(open(os.path.join(wd, case, "stillness", "rel.tsv")), delimiter='\t')
                if r['window'] in ('walk', 'teleport')]
    except OSError as e:
        fails.append("%s: the stillness door wrote no table (%s)" % (case, e))
        return None
    if len(rows) < 2 or i(rows[1], 'mirror_px') == 0:   # (frame 0, the stop, is the window's baseline: no count)
        fails.append("%s: (control) no mirror pixel measured in the window" % case)
        return None
    return rows
rows = table("step")
if rows is not None and len(rows) > K:
    before, at = rows[K - 1], rows[K]
    print("step: frame %d walk %d rest %d; frame %d walk %d, the mirror's largest change %d codes (the law: > 1); "
          "frames %d..%d mirror %s walk %s" % (
              K - 1, i(before, 'refl_walk'), i(before, 'refl_rest_frames'), K, i(at, 'refl_walk'), i(at, 'mirror_max'),
              K - 3, K + 3, [i(rows[k], 'mirror_max') for k in range(K - 3, min(K + 4, len(rows)))],
              [i(rows[k], 'refl_walk') for k in range(K - 3, min(K + 4, len(rows)))]), flush=True)
    # (the status is the newest RECORDED frame's: a frame's row may carry the frame before's - the controls read a pair)
    if all(i(rows[k], 'refl_walk') != 1 for k in (K - 2, K - 1)):
        fails.append("step: (control) the walk was not running at frames %d..%d (refl_walk %s): the step is not mid-walk"
                     % (K - 2, K - 1, [i(rows[k], 'refl_walk') for k in (K - 2, K - 1)]))
    if all(i(rows[k], 'refl_walk') != 0 for k in (K, K + 1)):
        fails.append("step: (control) the light's change did not end the walk at frames %d..%d (refl_walk %s)"
                     % (K, K + 1, [i(rows[k], 'refl_walk') for k in (K, K + 1)]))
    if i(at, 'mirror_max') <= 1:
        fails.append("step: a real change is lagged: the mirror moved %d code(s) on the light's frame %d (the law: > 1)"
                     % (i(at, 'mirror_max'), K))
elif rows is not None:
    fails.append("step: the window holds %d frames, the step's frame is %d" % (len(rows), K))
rows = table("particles")
if rows is not None:
    rest = [k for k in range(1, len(rows)) if i(rows[k], 'refl_rest_frames') > 0]
    walked = [k for k in rest if i(rows[k], 'refl_walk') != 0]
    smeared = [k for k in rest if i(rows[k], 'mirror_max') <= 1]
    print("particles: %d of %d frames at rest; the walk ran at %s; the mirror's change at rest min %s max %s codes" % (
        len(rest), len(rows) - 1, walked[:8], min((i(rows[k], 'mirror_max') for k in rest), default=None),
        max((i(rows[k], 'mirror_max') for k in rest), default=None)), flush=True)
    if len(rest) < 50:
        fails.append("particles: (control) the view rested on %d of %d frames (at least 50): the case proves nothing"
                     % (len(rest), len(rows) - 1))
    if walked:
        fails.append("particles: the walk ran while particles played at frames %s (the raster change missed)" % walked[:8])
    if smeared:
        fails.append("particles: the mirror moved at most one code at rest frames %s: the particles are smeared" % smeared[:8])
for f in fails:
    print("FAIL:", f, flush=True)
print("rtreflect.walk_real_change: %s" % ("FAILED (%d)" % len(fails) if fails else "PASSED"), flush=True)
sys.exit(1 if fails else 0)
PY
