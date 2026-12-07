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
# lamp), 960x540, the AA's input judged (`row aaDesktop 0`, as rtreflect.release_no_pop: SMAA's edge amplification is U.6's).
# Judged on the MIRROR class (the stillness door: every mirror pixel is answered by the reflection, a metal of roughness 0).
# ONE CASE A ROW (one row per proof):
#   step       A LIGHT CHANGED MID-WALK SHOWS IN ITS FIRST FRAME AND IS NEVER WALKED UNTIL THE REST STOPS AGAIN: the lamp
#              at 4x its 8 (`atframe`: the line runs just before window frame K, so the step is the change K - 1 -> K), K
#              between the release and the hold (the walk carrying the release's re-rest). THE LAWS: (1) at frame K the
#              mirror moves by MORE than one code (the step's own size); (2) the walk is OFF (refl_walk 0) from K until the
#              rest has every texel stopped again (the read-back active count 0, a hold or a release - two frames of the
#              status's lag allowed). CONTROLS: the walk ran just before K; the rest stops again inside the window (a
#              window that never reopens proves (2) nothing).
#   particles  A PARTICLE EMITTER OVER THE MIRROR AT REST IS NEVER SMEARED AND THE RELEASE FIRES UNDER IT (rulings 17''
#              (b), 22'): a scene particle MARKS the pixels it covers in the composite's alpha (OgreParticles.cpp
#              markCoverage) and the walk shows those live; it moves no raster-change serial. `particles` before the
#              mirror, the clock running (`play on`), the view still, the bloom off (`row bloom 0`: it runs after the walk
#              and spreads the quads' glow over the mirror every frame - a post the walk never bounds, as the AA). The
#              floor panes keep their own roughness (0.1 and 0.3, under the reflection's ray cutoff,
#              PostFx::reflectionRoughnessCutoff 0.4: REFLECTION-ANSWERED, the walk's pixels) and the hybrid's screen
#              half is off (`arm reflect.screenOff 1`): a glossy pane's screen half reads the quads in the last frame's
#              picture, so its texels never stop within a row (measured: 373 still active at frame 1,500); the rays read
#              no particle. THE LAWS: on every walk frame the mirror moves by more than one code (the particles shown as
#              they move, never walked) and the release fires (refl_releases = 1 by the end). CONTROL: the walk RUNS
#              (refl_walk 1 with glossy pixels moving, CODING_RULES § 6). A SECOND SESSION MEASURES (ruling 22': named,
#              not judged) the release's step a cover leaves unwalked: the particles frozen (`atframe 450 play off`)
#              before the release, the mirror's largest change on the release frame - (1 - coverage) x the step under a
#              translucent quad (whole under an additive one), the rest walked.
#   clocked    A CLOCKED MATERIAL KEEPS THE WAIT (ruling 22': a reflected clocked material is a real change -
#              OgreScene::setShaderTime moves the serial every frame the clock runs): a pillar's maps scrolled
#              (`material pillar-1 scroll 0.2,0`, `play on`), the screen half off as above. THE LAWS: the walk never runs
#              (refl_walk 0) and the release waits (refl_releases 0). CONTROL: the rest stops inside the window (the
#              read-back active count 0: without the clock the walk would open there - the particles case's walk).
# RED ONCE (spikes/reds-c8/red-once/rtreflect.walk_real_change.*.txt): step - the walk left running across a real change
# and its window never closed; particles - the walk's coverage test removed; clocked - the clocked material's serial off.
# usage: walk_real_change.sh <jahlab> <work dir> step|particles|clocked [<lab line>...]   (the lines go before each session's own)
set -u
LAB=${1:?jahlab}; WD=${2:?work dir}; CASE=${3:?step, particles or clocked}; shift 3
[ -n "${DISPLAY:-}" ] || { echo "FAIL: no DISPLAY (the rig's)"; exit 1; }
rm -rf "$WD"; mkdir -p "$WD"
V=-1.2,1.8,3.4,0,0.5,-3
K=720   # the step's window frame: inside the release's walk (photon-7 0941b25b4: the rest stops at 693, the release 694)
CONTROL=()
case "$CASE" in
    step)      N=$((K + 420)); LINES=("atframe $K lamp lamp intensity 32") ;;
    particles) N=700; LINES=("arm reflect.screenOff 1" "row bloom 0" "particles 0,1.4,-3.5" "play on")
               CONTROL=("${LINES[@]}" "atframe 450 play off") ;;
    clocked)   N=700; LINES=("arm reflect.screenOff 1" "row bloom 0" "material pillar-1 scroll 0.2,0" "play on") ;;
    *) echo "FAIL: case '$CASE' (step | particles | clocked)"; exit 1 ;;
esac
session() {   # <name> <lab line>...
    local name=$1; shift
    { for l in "${PRE[@]}" "$@"; do printf '%s\n' "$l"; done
      printf 'row aaDesktop 0\nroutes gather reflection store\ncamera %s\nstillness teleport:%s/hold:12 %d out=rel\nquit\n' "$V" "$V" "$N"; } > "$WD/$name.lab"
    "$LAB" --headless --no-stdin --size 960x540 --data-root "$WD/$name" --env photon-sealed --script "$WD/$name.lab" > "$WD/$name.log" 2>&1
    local rc=$?
    grep -E '^LAB (ROUTES|END|FAILED|REFUSED|ATFRAME|PARTICLES|PLAY)' "$WD/$name.log" | sed "s/^/  $name: /"
    [ $rc -eq 0 ] || { echo "FAIL: $name: jahlab exited $rc"; tail -5 "$WD/$name.log"; }
    RCS="$RCS $rc"
}
PRE=("$@"); RCS=""
session "$CASE" "${LINES[@]}"
[ "$CASE" = particles ] && session frozen "${CONTROL[@]}"
python3 -I - "$WD" "$CASE" "$K" $RCS <<'PY'
import csv, os, sys
wd, case, K, rcs = sys.argv[1], sys.argv[2], int(sys.argv[3]), sys.argv[4:]
fails = ["jahlab exited %s" % rc for rc in rcs if rc != "0"]
def i(r, k):
    return int(float(r[k]))
def table(name):
    try:
        return [r for r in csv.DictReader(open(os.path.join(wd, name, "stillness", "rel.tsv")), delimiter='\t')
                if r['window'] in ('walk', 'teleport')]
    except OSError as e:
        fails.append("the stillness door wrote no table for %s (%s)" % (name, e))
        return None
rows = table(case)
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
    walks = [k for k in range(1, len(rows)) if i(rows[k], 'refl_walk') == 1]
    walking = [k for k in walks if i(rows[k], 'glossy_changed') > 0]
    smeared = [k for k in walks if i(rows[k], 'mirror_max') <= 1]
    rel = i(rows[-1], 'refl_releases')
    relAt = next((k for k in range(1, len(rows)) if i(rows[k], 'refl_releases') > i(rows[k - 1], 'refl_releases')), None)
    print("particles: %d of %d frames at rest; the walk ran on %d frames (from %s), the panes' pixels moving on %d; the "
          "mirror's change on walk frames min %s max %s codes; refl_releases %d (at %s)" % (
              len(rest), len(rows) - 1, len(walks), walks[:1], len(walking),
              min((i(rows[k], 'mirror_max') for k in walks), default=None),
              max((i(rows[k], 'mirror_max') for k in walks), default=None), rel, relAt), flush=True)
    if len(rest) < 50:
        fails.append("(control) the view rested on %d of %d frames (at least 50)" % (len(rest), len(rows) - 1))
    if not walking:
        fails.append("(control) the walk never ran on the panes: the case proves nothing")
    if smeared:
        fails.append("the mirror moved at most one code on walk frames %s: the particles are walked (smeared)"
                     % smeared[:8])
    if rel != 1:
        fails.append("the release fired %d time(s) under live particles (the law: 1)" % rel)
    fr = table("frozen")
    if fr is not None:
        fAt = next((k for k in range(1, len(fr)) if i(fr[k], 'refl_releases') > i(fr[k - 1], 'refl_releases')), None)
        after = list(range(fAt, len(fr))) if fAt else []
        worst = max(after, key=lambda k: i(fr[k], 'mirror_max'), default=None)
        print("particles: (measured, ruling 22') the release under FROZEN particles at frame %s: over its re-rest (%d "
              "frames) the mirror's largest one-frame change %s codes at frame %s (the step a cover leaves unwalked; the "
              "rest walked: <= 1), %s pixels changed there" % (
                  fAt, len(after), i(fr[worst], 'mirror_max') if worst else None, worst,
                  i(fr[worst], 'mirror_changed') if worst else None), flush=True)
if rows is not None and case == "clocked":
    rest = [k for k in range(1, len(rows)) if i(rows[k], 'refl_rest_frames') > 0]
    walks = [k for k in range(1, len(rows)) if i(rows[k], 'refl_walk') != 0]
    rel = i(rows[-1], 'refl_releases')
    E = reopen(1)
    print("clocked: %d of %d frames at rest; the rest stopped at %s; the walk ran at %s; refl_releases %d" % (
        len(rest), len(rows) - 1, E, walks[:8], rel), flush=True)
    if E is None:
        fails.append("(control) the rest never stopped in the window: the wait is not asked")
    if walks:
        fails.append("the walk ran under a clocked material at frames %s (a reflected clocked material is a real change)"
                     % walks[:8])
    if rel != 0:
        fails.append("the release fired %d time(s) under a clocked material (the named wait: 0)" % rel)
for f in fails:
    print("FAIL:", f, flush=True)
name = "rtreflect.walk_real_change.%s" % case
print("%s: %s" % (name, "FAILED (%d)" % len(fails) if fails else "PASSED"), flush=True)
sys.exit(1 if fails else 0)
PY
