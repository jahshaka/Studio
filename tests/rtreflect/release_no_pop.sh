#!/bin/bash
# rtreflect.release_no_pop (REDS-C8, the lead's rulings 1 and 4: spikes/reds-c8/RULINGS.md) — A REST's RELEASE DOES NOT POP.
# jahlab on photon-sealed (rtreflect.sky_invariant's room and view: the glossy panes, the pillars, the mirror, the lamp, in
# the closed shell), 960x540, one stillness window from the stop.
# THE MECHANISM: a reflection rest that ran while an input was still owed (the cards' readers' work, the gather not yet
# held) RELEASES on the frame it would hold: every texel resumes at once on the settled inputs (OgreRayQuery.cpp
# recordReflect, knobs2.z), so its held mean is a function of the scene and the eye, never of the inputs' path.
# THE LAW (the owner's no-flicker law, on what is SHOWN): a still eye's picture never jumps - across the release and the
# re-rest the shown picture moves by AT MOST ONE 8-bit CODE a frame on every pixel (the held output: the filter shows what
# it showed at rest, walked a code a frame to the live answer, rq_reflect_filter.comp jahShow; refineSlew's one code a
# channel, exact at the 8-bit picture since a walked channel moves under one display code per frame). Judged on the door's
# per-frame max change over every measured pixel (all_max), from the release's frame to the view's hold after it.
# THE PICTURE JUDGED IS THE ANTI-ALIASING's INPUT (the lead's ruling 7, as RLH1-S4's ruling 1: a row guards the law it
# names, never the AA after it): the world row `smaa -1`. SMAA's edge decision turns a <= 1-code input step at an edge into
# up to half the edge's contrast (8 codes on the mirror's reflected edges here: spikes/reds-c8/b/ARMS.md) - U.6's, declared
# in SPECS/OPEN_REDS.md ((finding) SMAA amplifies a small input step; rtreflect.still_after_stop.hold).
# ITS CONTROLS: the window takes at least one release (the mechanism ran: a pass with no release proves nothing), and the
# view HOLDS after the last release inside the window (the walk and the re-rest end: the settle's bound, FRAMES below).
# The time from the release to that hold is printed (the release's cost, ruling 1). RED ONCE: the measuring arm
# reflect.heldOutputOff (the release shows the re-rest's answer at once) - its red kept in spikes/reds-c8/red-once/.
# usage: release_no_pop.sh <jahlab> <work dir> [<lab line>...]
set -u
LAB=${1:?jahlab}; WD=${2:?work dir}; shift 2
[ -n "${DISPLAY:-}" ] || { echo "FAIL: no DISPLAY (the rig's)"; exit 1; }
rm -rf "$WD"; mkdir -p "$WD"
V=-1.2,1.8,3.4,0,0.5,-3
# THE WINDOW: the release ~325 frames after the stop and the hold ~210 after it (spikes/reds-c8/hold/), + ~100 of margin
N=640
{ for l in "$@"; do printf '%s\n' "$l"; done
  printf 'row smaa -1\nroutes gather reflection store\ncamera %s\nstillness teleport:%s/hold:12 %d out=rel\nquit\n' "$V" "$V" "$N"; } > "$WD/rel.lab"
"$LAB" --headless --no-stdin --size 960x540 --data-root "$WD/rel" --env photon-sealed --script "$WD/rel.lab" > "$WD/rel.log" 2>&1
rc=$?
grep -E '^LAB (ROUTES|END|FAILED|REFUSED)' "$WD/rel.log" | sed "s/^/  rel: /"
[ $rc -eq 0 ] || { echo "FAIL: jahlab exited $rc"; tail -5 "$WD/rel.log"; echo "rtreflect.release_no_pop: FAILED (1)"; exit 1; }
python3 -I - "$WD/rel/stillness/rel.tsv" <<'PY'
import csv, sys
fails = []
try:
    rows = [r for r in csv.DictReader(open(sys.argv[1]), delimiter='\t') if r['window'] in ('walk', 'teleport')]
except OSError as e:
    rows = []
    fails.append("the stillness door wrote no table (%s)" % e)
def i(r, k):
    return int(float(r[k]))
if rows:
    rel = [k for k in range(1, len(rows)) if i(rows[k], 'refl_releases') > i(rows[k - 1], 'refl_releases')]
    held = [k for k in range(len(rows)) if i(rows[k], 'refl_held') == 1]
    print("%d frames measured; releases at %s; the reflection held at %s" % (len(rows), rel, held[:1] + held[-1:]), flush=True)
    if not rel:
        fails.append("(control) no release in the window: the mechanism did not run, the law proves nothing")
    else:
        after = next((k for k in held if k > rel[-1]), None)
        if after is None:
            fails.append("(control) the view did not hold after the release at %d inside the %d frames" % (rel[-1], len(rows)))
        end = after if after is not None else len(rows) - 1
        span = [(k, i(rows[k], 'all_max')) for k in range(rel[0], end + 1)]
        worst = max(m for _, m in span)
        print("the release at frame %d, the hold after it at %s (%s frames: the release's cost); before it %s codes" % (
            rel[0], after, None if after is None else after - rel[0],
            [i(rows[k], 'all_max') for k in range(max(rel[0] - 3, 0), rel[0])]), flush=True)
        print("across the release and the re-rest: the largest one-frame change %d codes (the law: <= 1) at %s" % (
            worst, [k for k, m in span if m == worst][:8]), flush=True)
        if worst > 1:
            fails.append("a release does not pop: the shown picture moved %d codes in one frame (frames %s)"
                         % (worst, [k for k, m in span if m > 1][:8]))
elif not fails:
    fails.append("the stillness door's table has no window of the stop")
for f in fails:
    print("FAIL:", f, flush=True)
print("rtreflect.release_no_pop: %s" % ("FAILED (%d)" % len(fails) if fails else "PASSED"), flush=True)
sys.exit(1 if fails else 0)
PY
