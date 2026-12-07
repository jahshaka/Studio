#!/bin/bash
# rtreflect.release_no_pop (REDS-C8, the lead's rulings 1, 4 and 15: spikes/reds-c8/RULINGS.md) — A REST's RELEASE DOES NOT
# POP, AND ITS RE-REST IS NO SLOWER THAN THE REST IT REPLACES.
# jahlab on photon-sealed (rtreflect.sky_invariant's room and view: the glossy panes, the pillars, the mirror, the lamp, in
# the closed shell), 960x540, one stillness window from the stop - TWO CASES, a session each: `base`, the room as built;
# `white`, the lamp at 100x and the mirror white (1,1,1): a brighter room whose rest needs a longer tail.
# THE MECHANISM: a reflection rest that ran while an input was still owed (the cards' readers' work, the gather not yet
# held) RELEASES on the frame it would hold: every texel resumes at once on the settled inputs (OgreRayQuery.cpp
# recordReflect, knobs2.z), so its held mean is a function of the scene and the eye, never of the inputs' path.
# THE LAWS, each case:
#   (1) NO POP (the owner's no-flicker law, on what is SHOWN): a still eye's picture never jumps - across the release and
#       the re-rest the shown picture moves by AT MOST ONE 8-bit CODE a frame on every pixel (the shown pixel's walk: the
#       composite held at rest and walked toward the live one, rq_reflect_walk.comp - after the composite, before the AA,
#       REDS-C8 ruling 17; jahWalkStep bounds the DISPLAYED colour, ruling 19 - rtreflect.slew_law holds the step; a real
#       change ends the walk at once - rtreflect.walk_real_change). Judged on the door's per-frame max change over
#       every measured pixel (all_max), from the release's frame to the view's hold after it.
#   (2) THE RE-REST IS NO SLOWER THAN THE REST (ruling 15): the frames from the release to the hold are at most the rest's
#       own frames at the release (refl_rest_frames there). The re-rest traces the same texels from v = 0 on inputs that
#       no longer move, at the same rates (its tail ramp restarted at the release, rq_reflect.comp's rampRestart), so it
#       needs no more frames than the rest that ran while they moved. Measured: base 147 against 226, white ~190 against
#       292; with the first rest's V kept (the ramp held at the tile's k) the white re-rest was still running at +415.
# THE PICTURE JUDGED IS THE ANTI-ALIASING's INPUT (the lead's ruling 7, as RLH1-S4's ruling 1: a row guards the law it
# names, never the AA after it): the world row `aaDesktop 0` (the desktop's AA method None, AA-PROFILES-1). SMAA's edge decision turns a <= 1-code input step at an edge into
# up to half the edge's contrast (8 codes on the mirror's reflected edges here: spikes/reds-c8/b/ARMS.md) - U.6's, declared
# in SPECS/OPEN_REDS.md ((finding) SMAA amplifies a small input step; rtreflect.still_after_stop.hold).
# ITS CONTROLS, each case: the window takes at least one release (the mechanism ran: a pass with no release proves
# nothing), and the view HOLDS after the last release inside the window (FRAMES below). RED ONCE: (1) the measuring arm
# reflect.heldOutputOff (neither held nor walked: the release shows the re-rest's picture at once); (2) the ramp's V kept
# at the release - both
# kept in spikes/reds-c8/red-once/.
# THE PANE CASE (its own row, rtreflect.release_no_pop.pane; the lead's ruling 23): the same room with a plain alpha-blended
# box (glTF BLEND, a = 0.25: the mover slid before the mirror) - a blended surface KEEPS the composite's alpha (only a
# particle or a billboard marks coverage, OgreParticles.cpp markCoverage), so the walk runs behind it and the release moves
# the mirror seen through it at most a code a frame: the same laws. RED ONCE: the pane's blendblock writing the alpha
# (the composite's alpha 0.8125 behind it: the walk skipped it, the release unwalked).
# usage: release_no_pop.sh <jahlab> <work dir> [pane] [<lab line>...]   (the lines go before each case's own)
set -u
LAB=${1:?jahlab}; WD=${2:?work dir}; shift 2
CASES="base white"
if [ "${1:-}" = pane ]; then CASES=pane; shift; fi
[ -n "${DISPLAY:-}" ] || { echo "FAIL: no DISPLAY (the rig's)"; exit 1; }
rm -rf "$WD"; mkdir -p "$WD"
V=-1.2,1.8,3.4,0,0.5,-3
# THE WINDOWS (measured, spikes/reds-c8/rerest/): base - the release ~320 frames after the stop, the hold ~150 after it;
# white - the release ~406, the hold ~190 after it; each + the rest's own length at the release as the law's room, + margin
fail=0
run_case() {   # <name> <frames> <lab line>...
    local name=$1 n=$2; shift 2
    { for l in "${PRE[@]}" "$@"; do printf '%s\n' "$l"; done
      printf 'row aaDesktop 0\nroutes gather reflection store\ncamera %s\nstillness teleport:%s/hold:12 %d out=rel\nquit\n' "$V" "$V" "$n"; } > "$WD/$name.lab"
    "$LAB" --headless --no-stdin --size 960x540 --data-root "$WD/$name" --env photon-sealed --script "$WD/$name.lab" > "$WD/$name.log" 2>&1
    local rc=$?
    grep -E '^LAB (ROUTES|END|FAILED|REFUSED)' "$WD/$name.log" | sed "s/^/  $name: /"
    [ $rc -eq 0 ] || { echo "FAIL: $name: jahlab exited $rc"; tail -5 "$WD/$name.log"; fail=$((fail + 1)); }
}
PRE=("$@")
for c in $CASES; do
    case $c in
        base)  run_case base 640 ;;
        white) run_case white 800 "lamp lamp intensity 800" "material mirror colour 1,1,1" ;;
        pane)  run_case pane 640 "material mover blend 0.25" "slide mover -3.0,1.1,-3.1 30" ;;
    esac
done
python3 -I - "$WD" "$fail" $CASES <<'PY'
import csv, os, sys
wd = sys.argv[1]
fails = ["%s jahlab run(s) failed" % sys.argv[2]] if sys.argv[2] != "0" else []
cases = sys.argv[3:]
def i(r, k):
    return int(float(r[k]))
for case in cases:
    try:
        rows = [r for r in csv.DictReader(open(os.path.join(wd, case, "stillness", "rel.tsv")), delimiter='\t')
                if r['window'] in ('walk', 'teleport')]
    except OSError as e:
        fails.append("%s: the stillness door wrote no table (%s)" % (case, e))
        continue
    if not rows:
        fails.append("%s: the stillness door's table has no window of the stop" % case)
        continue
    rel = [k for k in range(1, len(rows)) if i(rows[k], 'refl_releases') > i(rows[k - 1], 'refl_releases')]
    held = [k for k in range(len(rows)) if i(rows[k], 'refl_held') == 1]
    print("%s: %d frames measured; releases at %s; the reflection held at %s" % (case, len(rows), rel, held[:1] + held[-1:]),
          flush=True)
    if not rel:
        fails.append("%s: (control) no release in the window: the mechanism did not run, the laws prove nothing" % case)
        continue
    after = next((k for k in held if k > rel[-1]), None)
    if after is None:
        fails.append("%s: (control) the view did not hold after the release at %d inside the %d frames" % (case, rel[-1], len(rows)))
    end = after if after is not None else len(rows) - 1
    span = [(k, i(rows[k], 'all_max')) for k in range(rel[0], end + 1)]
    worst = max(m for _, m in span)
    rest = i(rows[rel[-1] - 1], 'refl_rest_frames')
    print("%s: the release at frame %d after a rest of %d frames, the hold after it at %s (%s frames: the release's cost); "
          "before it %s codes" % (case, rel[-1], rest, after, None if after is None else after - rel[-1],
                                  [i(rows[k], 'all_max') for k in range(max(rel[0] - 3, 0), rel[0])]), flush=True)
    print("%s: (1) across the release and the re-rest: the largest one-frame change %d codes (the law: <= 1) at %s" % (
        case, worst, [k for k, m in span if m == worst][:8]), flush=True)
    if worst > 1:
        fails.append("%s: (1) a release does not pop: the shown picture moved %d codes in one frame (frames %s)"
                     % (case, worst, [k for k, m in span if m > 1][:8]))
    if after is not None:
        print("%s: (2) the re-rest %d frames against the rest's %d (the law: <=)" % (case, after - rel[-1], rest), flush=True)
        if after - rel[-1] > rest:
            fails.append("%s: (2) the re-rest is slower than the rest: %d frames against %d" % (case, after - rel[-1], rest))
    else:
        fails.append("%s: (2) the re-rest is slower than the rest: still running %d frames after the release (the rest's %d)"
                     % (case, len(rows) - 1 - rel[-1], rest))
for f in fails:
    print("FAIL:", f, flush=True)
print("rtreflect.release_no_pop%s: %s" % (".pane" if cases == ["pane"] else "", "FAILED (%d)" % len(fails) if fails else "PASSED"),
      flush=True)
sys.exit(1 if fails else 0)
PY
