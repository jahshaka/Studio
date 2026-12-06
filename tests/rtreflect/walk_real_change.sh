#!/bin/bash
# rtreflect.walk_real_change.step / .particles (REDS-C8, the lead's rulings 17 (i), 17'' (b) and 20 (a):
# spikes/reds-c8/RULINGS.md) — A REAL CHANGE IS NEVER LAGGED BY THE SHOWN PIXEL's WALK.
# THE MECHANISM (rq_reflect_walk.comp; OgreRayQuery.cpp recordReflect, THE REAL-CHANGE LIST and THE WALK's WINDOW): from
# the frame the view's rest has every texel stopped (the picture it would hold) the composite's pixels the reflection
# answers are held and walked at most one displayed code a frame toward the live composite - what changes a HELD picture
# (the release's re-rest, a refinement after the hold) reaches the screen without a pop; a REAL CHANGE ends the walk at
# once - the live picture shows in its first frame (what moves, moves) - and the walk stays OFF until the rest has
# stopped again: the convergence toward a changed truth shows at the estimator's own pace (ruling 20 (a)).
# jahlab on photon-sealed at rtreflect.sky_invariant's view (the glossy panes, the pillars, the mirror on the far wall, the
# lamp), 960x540, the AA's input judged (`row smaa -1`, as rtreflect.release_no_pop: SMAA's edge amplification is U.6's).
# Judged on the MIRROR class (the stillness door: every mirror pixel is answered by the reflection, a metal of roughness 0).
# ONE CASE A ROW (one row per proof):
#   step       A LIGHT CHANGED MID-WALK SHOWS IN ITS FIRST FRAME AND IS NEVER WALKED UNTIL THE REST STOPS AGAIN: the lamp
#              at 4x its 8 (`atframe`: the line runs just before window frame K, so the step is the change K - 1 -> K), K
#              between the release and the hold (the walk carrying the release's re-rest). THE LAWS: (1) at frame K the
#              mirror moves by MORE than one code (the step's own size); (2) the walk is OFF (refl_walk 0) from K until the
#              rest has every texel stopped again (the read-back active count 0, a hold or a release - two frames of the
#              status's lag allowed). CONTROLS: the walk ran just before K; the rest stops again inside the window (a
#              window that never reopens proves (2) nothing).
#   particles  A PARTICLE EMITTER OVER THE MIRROR AT REST IS NEVER SMEARED (ruling 17'' (b): a raster change no ray reads -
#              OgreScene::rasterChangeSerial): `particles` before the mirror, the clock running (`play on`), the view still,
#              the bloom off (`row bloom 0`: it runs after the walk and spreads the bright quads' glow over the mirror
#              every frame - measured 3-6 codes on ~20,000 mirror pixels a frame with the walk running: a post the walk
#              never bounds, as the AA), and the floor panes rough (roughness 1: past the reflection's gate) - a glossy
#              pane's screen-traced reflection sees the quads in the last frame's picture, so its texels never stop and the
#              walk's window never opens (measured: 2,860 texels still active at frame 600) - the serial would be unasked;
#              the mirror's own rays leave the screen toward the camera and read the rays alone. THE LAW: the walk never runs (refl_walk 0) and on every rest frame the mirror
#              moves by more than one code (the particles shown as they move). CONTROLS: the view rests on at least 50
#              frames AND its rest stops inside the window (the read-back active count 0) - the walk's window would open.
# RED ONCE (spikes/reds-c8/red-once/rtreflect.walk_real_change.*.txt): step - the walk left running across a real change
# and its window never closed; particles - the raster-change serial off.
# usage: walk_real_change.sh <jahlab> <work dir> step|particles [<lab line>...]   (the lines go before the case's own)
set -u
LAB=${1:?jahlab}; WD=${2:?work dir}; CASE=${3:?step or particles}; shift 3
[ -n "${DISPLAY:-}" ] || { echo "FAIL: no DISPLAY (the rig's)"; exit 1; }
rm -rf "$WD"; mkdir -p "$WD"
V=-1.2,1.8,3.4,0,0.5,-3
K=380   # the step's window frame: after the release (~312 frames after the stop) and before its hold (~457)
case "$CASE" in
    step)      N=$((K + 400)); LINES=("atframe $K lamp lamp intensity 32") ;;
    particles) N=600; LINES=("row bloom 0" "material pane-r0.1 roughness 1" "material pane-r0.3 roughness 1"
                             "particles 0,1.4,-3.5" "play on") ;;
    *) echo "FAIL: case '$CASE' (step | particles)"; exit 1 ;;
esac
{ for l in "$@" "${LINES[@]}"; do printf '%s\n' "$l"; done
  printf 'row smaa -1\nroutes gather reflection store\ncamera %s\nstillness teleport:%s/hold:12 %d out=rel\nquit\n' "$V" "$V" "$N"; } > "$WD/$CASE.lab"
"$LAB" --headless --no-stdin --size 960x540 --data-root "$WD/$CASE" --env photon-sealed --script "$WD/$CASE.lab" > "$WD/$CASE.log" 2>&1
rc=$?
grep -E '^LAB (ROUTES|END|FAILED|REFUSED|ATFRAME|PARTICLES|PLAY)' "$WD/$CASE.log" | sed "s/^/  $CASE: /"
[ $rc -eq 0 ] || { echo "FAIL: $CASE: jahlab exited $rc"; tail -5 "$WD/$CASE.log"; }
python3 -I - "$WD" "$CASE" "$K" "$rc" <<'PY'
import csv, os, sys
wd, case, K, rc = sys.argv[1], sys.argv[2], int(sys.argv[3]), sys.argv[4]
fails = ["jahlab exited %s" % rc] if rc != "0" else []
def i(r, k):
    return int(float(r[k]))
rows = None
try:
    rows = [r for r in csv.DictReader(open(os.path.join(wd, case, "stillness", "rel.tsv")), delimiter='\t')
            if r['window'] in ('walk', 'teleport')]
except OSError as e:
    fails.append("the stillness door wrote no table (%s)" % e)
if rows is not None and (len(rows) < 2 or i(rows[1], 'mirror_px') == 0):   # (frame 0, the stop, is the baseline)
    fails.append("(control) no mirror pixel measured in the window")
    rows = None
def reopen(after):
    """the first frame after `after` the rest has every texel stopped (its read-back active count 0), holds or releases:
    the walk's window reopens there (OgreRayQuery.cpp THE WALK's WINDOW: rv.restAllStopped)"""
    return next((k for k in range(after + 1, len(rows)) if i(rows[k], 'refl_held') == 1 or
                 i(rows[k], 'refl_rest_active') == 0 or
                 i(rows[k], 'refl_releases') > i(rows[k - 1], 'refl_releases')), None)
if rows is not None and case == "step":
    at = rows[K]
    E = reopen(K)
    print("step: frame %d walk %d; frame %d walk %d, the mirror's largest change %d codes (the law: > 1); frames %d..%d "
          "mirror %s walk %s; the rest stopped again at %s" % (
              K - 1, i(rows[K - 1], 'refl_walk'), K, i(at, 'refl_walk'), i(at, 'mirror_max'), K - 3, K + 3,
              [i(rows[k], 'mirror_max') for k in range(K - 3, K + 4)], [i(rows[k], 'refl_walk') for k in range(K - 3, K + 4)],
              E), flush=True)
    if all(i(rows[k], 'refl_walk') != 1 for k in (K - 2, K - 1)):
        fails.append("(control) the walk was not running at frames %d..%d: the step is not mid-walk" % (K - 2, K - 1))
    if i(at, 'mirror_max') <= 1:
        fails.append("(1) a real change is lagged: the mirror moved %d code(s) on the light's frame %d (the law: > 1)"
                     % (i(at, 'mirror_max'), K))
    if E is None:
        fails.append("(control) the rest did not stop again in the %d frames after the step" % (len(rows) - 1 - K))
    else:
        walked = [k for k in range(K + 2, E - 2) if i(rows[k], 'refl_walk') != 0]
        print("step: (2) the walk off from %d to %d (the rest stopped again at %d): walked at %s" % (K + 2, E - 3, E, walked[:8]), flush=True)
        if walked:
            fails.append("(2) the walk ran before the rest stopped again, at frames %s: the convergence toward a changed "
                         "truth was slowed" % walked[:8])
if rows is not None and case == "particles":
    rest = [k for k in range(1, len(rows)) if i(rows[k], 'refl_rest_frames') > 0]
    walked = [k for k in rest if i(rows[k], 'refl_walk') != 0]
    smeared = [k for k in rest if i(rows[k], 'mirror_max') <= 1]
    E = reopen(1)
    print("particles: %d of %d frames at rest; the window would open at %s; the walk ran at %s; the mirror's change at rest "
          "min %s max %s codes" % (len(rest), len(rows) - 1, E, walked[:8],
                                   min((i(rows[k], 'mirror_max') for k in rest), default=None),
                                   max((i(rows[k], 'mirror_max') for k in rest), default=None)), flush=True)
    if len(rest) < 50:
        fails.append("(control) the view rested on %d of %d frames (at least 50)" % (len(rest), len(rows) - 1))
    if E is None:
        fails.append("(control) the rest never stopped in the window: the walk's window never opened")
    if walked:
        fails.append("the walk ran while particles played at frames %s (the raster change missed)" % walked[:8])
    if smeared:
        fails.append("the mirror moved at most one code at rest frames %s: the particles are smeared" % smeared[:8])
for f in fails:
    print("FAIL:", f, flush=True)
name = "rtreflect.walk_real_change.%s" % case
print("%s: %s" % (name, "FAILED (%d)" % len(fails) if fails else "PASSED"), flush=True)
sys.exit(1 if fails else 0)
PY
