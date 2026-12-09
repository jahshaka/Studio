#!/bin/bash
# rtreflect.portal_lag (PORTAL-LAG-1; SPECS/team/architect/DECISION-walk-bar-1.md round 2 (1)) - THE SKY PORTAL TABLE
# LANDS ON A FRAME OF THE FRAMES' OWN, NEVER OF THE SCAN THREAD's PACE: the scan launched on frame f is adopted on frame
# f + K (OgreRayQuery.cpp kPortalScanCellsPerFrame), one that finished sooner waiting for it, one not done then waited for.
# jahlab on photon-area (the walk's env: its opening's portal launches about lab frame 44), Epic, 160x90, the camera of
# gi.walk_area's start, the status every frame from 30 to 70. Two sessions of one script:
#   early  the shipped scan (done in ~5-8 ms of the K frames' ~30 ms: before its frame);
#   late   reflect.portalScanDelay 400 (the test door: the scan's thread held 400 ms before its work - long after its frame).
# THE LAWS:
#   (S) THE SAME LANDING: every scan of the two sessions adopted on the SAME lab frame (the first frame whose status counts
#       it), and the portal table's words (each portal's centre, radius and radiance as their float bits) EQUAL there and
#       at the end.
#   (B) THE WAIT IS THE NEVER-CASE: the early session adopted scans > 0 with blocks = 0 (K's quarter-of-K-frames sizing).
# CONTROL above zero: the late session's blocks >= 1 (the delay reached the adoption frame and was waited for, counted).
# RED (spikes/portal-lag-1/red-once/rtreflect.portal_lag.txt): the scan adopted on the first frame it was found done (the
# fixed lag removed) - the late session's table lands hundreds of ms of frames after the early one's.
# usage: portal_lag.sh <jahlab> <work dir>
set -u
LAB=${1:?jahlab}; WD=${2:?work dir}
[ -n "${DISPLAY:-}" ] || { echo "FAIL: no DISPLAY (the rig's)"; exit 1; }
HERE=$(cd "$(dirname "$0")" && pwd)
rm -rf "$WD"; mkdir -p "$WD/data"
for run in early late; do
    {
        echo "row aaDesktop 0"
        echo "routes gather reflection store"   # (the reflection reads the table, the scan the store's escape shares)
        [ "$run" = late ] && echo "arm reflect.portalScanDelay 400"
        echo "camera 2,1.4,2.5,0,0,-1.5"
        echo "frames 30"
        for _ in $(seq 40); do printf 'frames 1\nstatus\n'; done
        echo "quit"
    } > "$WD/$run.lab"
    "$LAB" --headless --no-stdin --size 160x90 --data-root "$WD/data" --env photon-area --tier epic \
        --script "$WD/$run.lab" > "$WD/$run.log" 2>&1
    rc=$?
    [ $rc -eq 0 ] || { echo "FAIL: jahlab ($run) exited $rc"; grep -E 'LAB (REFUSED|FAILED)|ERROR' "$WD/$run.log" | head -5; tail -3 "$WD/$run.log"; exit 1; }
    grep -E '^LAB END' "$WD/$run.log" | cut -c1-120 | sed "s/^/  $run: /"
done
python3 -I "$HERE/portal_lag.py" "$WD/early.log" "$WD/late.log"
rc=$?
echo "rtreflect.portal_lag: $([ $rc -eq 0 ] && echo PASSED || echo "FAILED (1)")"
exit $rc
