#!/bin/bash
# rtreflect.mirror_room_holds (the settle rebuild, sub-step C: the design's rtreflect.settle_bound on the Mirror Room's
# stand-in; SPECS/team/architect/DECISION-settle-rebuild.md law 5 and law 7) - A STILL MIRROR ROOM REACHES ITS SETTLED
# STATE WITHIN THE STOP's BOUND IN FRAMES: on jahlab's `mirror-hold` (a sealed grey box, a mirror panel, a mirror sphere, a
# rough gold torus, one point lamp: irisgl/lab/envs/mirror_hold.cpp) the eye still from frame 1, opened cold (the cards'
# readers and the gather owed at the rest's start). ONE SESSION, 960x540, Epic: `until reflect.restActive == 0` (the
# read-back count of converging texels: 0 = every texel stopped, the view holds), its status, a picture, 256 frames, its
# status, a picture; then the lobe draw's seed 7919 (reflect.seedOffset: a new rest on a disjoint sample sequence), the
# same wait, its status and a picture. THE LAWS (mirror_room_holds.py says each in full):
#   (1) THE BOUND: every texel has stopped at most kReflectRestCap + kFramesInFlight = 1,024 + 3 rest frames after the
#       view's stop windows opened (reflect.restOpenFrame): a texel settles or caps within 1,024 samples of its window's
#       open (law 5, jah_reflect_rest.glsl), a converging texel takes at least one sample a frame (its batch: the first
#       that needs a record ends it), and the active count is read back 3 frames late - for both rests.
#   (2) SETTLED IS HELD: 0 codes move in the 256 frames after the hold (the GI's own picture, before the AA: `row
#       aaDesktop 0`), and the view is still held then (nothing traced). ITS CONTROL: the same exact-code comparison sees
#       the two holds on disjoint sequences differ (px > 0).
#   (3) EVERY SETTLED TEXEL WITHIN ITS BAR - THE SHOWN PIXEL's (the design's addendum 1): its SE at its stop at most
#       max( one code, 1 % ) x sqrt( n_t ), n_t the trace texels the filter averages at least (reflect.restStoppedSe <= 1;
#       its control: > 0).
#   (4) EVERY CAPPED TEXEL's SE^2 WITHIN THE VARIANCE BOUND OF A VALUE IN [0, R) (the denoiser range): mu ( R - mu ) x 4 /
#       ( 3 x 1,024 ) (reflect.restCappedVar <= 1: over it is a broken fold or moment).
#   (5) PRINTED, NOT JUDGED (law 5: a capped texel is never hidden): the capped count, its share of the trace grid (480 x
#       270 = 129,600) and their largest SE over their bar (reflect.restCappedSe).
#   THE RED-ONCE: spikes/settle-c/red-once/rtreflect.mirror_room_holds.txt (the stop's bar x 10 - n_t x 100: (3) red).
# usage: mirror_room_holds.sh <jahlab> <work dir>
set -u
LAB=${1:?jahlab}; WD=${2:?work dir}
[ -n "${DISPLAY:-}" ] || { echo "FAIL: no DISPLAY (the rig's)"; exit 1; }
HERE=$(cd "$(dirname "$0")" && pwd)
rm -rf "$WD"; mkdir -p "$WD"
SLACK=$((1024 + 3))
# (the wait's own cap, a harness bound and no law: the stores' and the gather's settle plus the stop's bound)
CAP=$((1200 + SLACK))
{
    echo "routes gather reflection store"
    echo "row aaDesktop 0"
    echo "until reflect.restActive == 0 $CAP"
    echo "status s.jsonl"
    echo "shot a1"
    echo "frames 256"
    echo "status s.jsonl"
    echo "shot a2"
    echo "arm reflect.seedOffset 7919"
    echo "frames 1"
    echo "until reflect.restActive == 0 $CAP"
    echo "status s.jsonl"
    echo "shot b1"
    echo "quit"
} > "$WD/run.lab"
"$LAB" --headless --no-stdin --size 960x540 --data-root "$WD/data" --env mirror-hold --script "$WD/run.lab" > "$WD/run.log" 2>&1
rc=$?
grep -E '^LAB UNTIL' "$WD/run.log"
[ $rc -eq 0 ] || { echo "FAIL: jahlab exited $rc"; grep -E 'LAB (REFUSED|FAILED)|ERROR' "$WD/run.log" | head -5; tail -3 "$WD/run.log"; echo "rtreflect.mirror_room_holds: FAILED (1)"; exit 1; }
python3 -I "$HERE/mirror_room_holds.py" "$WD" "$SLACK" 129600
rc=$?
echo "rtreflect.mirror_room_holds: $([ $rc -eq 0 ] && echo PASSED || echo "FAILED (1)")"
exit $rc
