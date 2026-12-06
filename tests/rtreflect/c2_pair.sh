#!/bin/bash
# rtreflect.c2_pair (REFLECT-ESTIMATOR-1 stage 0c; the lead's calls E and 4) - THE HIT's OWN SPECULAR (C2) WITH ITS TWO
# PICKS HAS THE EXPECTATION OF ITS BRDF DRAW ALONE, AND THE SKY's PORTALS ARE PUBLISHED WHERE THE ROOM IS OPEN.
# jahlab on photon-glass (photon-room's shell with its 1 x 1 m opening in the +Z wall, the far wall's mirror), 480x270,
# Epic, the rays alone (reflect.screenOff 1; cutoff 100), both floor panes made ROUGH METAL (roughness 1: C2's lobe at a
# pane hit is wide and a large share of its draws leaves the surface), the camera high, looking down at the mirror, whose
# centre ray meets a pane steeply: C2 runs at the pane hit and its portal pick draws toward the opening. The sky at its
# brightest (10: the portal's part large against the references' noise) and THE LAMP OFF: the lamp's image in the planar
# mirror is C2's other pick, and a BRDF draw that meets a planar mirror answers none (jah_rq_hit_radiance.glsl: the
# store does not hold it) - the two strategies do not estimate the same quantity there (a finding of this stage, to the
# lead), so the image's component is kept out of this law: the pair here is the PORTALS' alone.
# THE LAWS:
#   (p) THE PORTALS (call 4): photon-glass publishes at least one portal whose sphere holds the opening's centre
#       (0, 4, 4.15); photon-sealed (the same shell closed) publishes none - the zero arm.
#   (c) THE PAIR: the rest's 4,096-sample reference (reflect.restReference) with reflect.c2Picks 1 (shipped: the portal
#       pick by the balance heuristic) and 0 (C2's BRDF draw alone - the pair's reference) agree over THE PANES SEEN IN
#       THE MIRROR (c2_pair.py's mask) within 4 x the two references' combined SE of the mean (nee_pair.sh's estimate).
# CONTROL above zero: at a pixel of the pane seen in the mirror, C2's portal part (the pick's c2hit portal.r) > 0 in some
# frame with the picks on (the pick taken once the portal has landed, frame 300).
# RED (spikes/reflect-estimator-1/red-once/rtreflect.c2_pair.txt): C2's return before its picks on a draw that left the
# surface - the picks' parts lost there, the shipped arm darker.
# THE FRAMES: the arms are set from the first frame and the portal lands about frame 250 (a new hit table breaks the
# rest once), so a session's 4,400 frames hold more than 4,096 rest frames after it. Three sessions, about 9,100 frames.
# usage: c2_pair.sh <jahlab> <work dir>
set -u
LAB=${1:?jahlab}; WD=${2:?work dir}
[ -n "${DISPLAY:-}" ] || { echo "FAIL: no DISPLAY (the rig's)"; exit 1; }
HERE=$(cd "$(dirname "$0")" && pwd)
rm -rf "$WD"; mkdir -p "$WD/data"
P="0.3,3.0,0.8,0.3,0.8,-4"
session() {   # name env size
    "$LAB" --headless --no-stdin --size "$3" --data-root "$WD/data" --env "$2" --tier epic --script "$WD/$1.lab" \
        > "$WD/$1.log" 2>&1
    local rc=$?
    [ $rc -eq 0 ] || { echo "FAIL: jahlab ($1) exited $rc"; grep -E 'LAB (REFUSED|FAILED)|ERROR' "$WD/$1.log" | head -5; tail -3 "$WD/$1.log"; exit 1; }
    grep -E '^LAB END' "$WD/$1.log" | cut -c1-120 | sed "s/^/  $1: /"
}
printf 'routes gather reflection\ncamera %s\nframes 300\nstatus\nquit\n' "$P" > "$WD/sealed.lab"
session sealed photon-sealed 160x90
for run in on off; do
    v=1; [ "$run" = off ] && v=0
    mid="frames 4400"
    # (the mirror's mask - the geometry at the pose - and the control's pick, once)
    [ "$run" = on ] && mid="stillness teleport:$P/hold:1 30 age=1 trail=1 dump=geo out=geo
frames 270
pick 252 146 8 pick.txt
frames 4100"
    cat > "$WD/$run.lab" <<EOF
material pane-r0.3 roughness 1
material pane-r0.1 roughness 1
sky brightness 10
lamp lamp intensity 0
routes gather reflection
row reflectionRoughnessCutoff 100
arm reflect.screenOff 1
arm reflect.restReference 1
arm reflect.c2Picks $v
camera $P
$mid
shot ref-$run.png
status
quit
EOF
    session "$run" photon-glass 480x270
done
python3 -I "$HERE/c2_pair.py" "$WD"
rc=$?
rm -rf "$WD/data/stillness/dump-"*
echo "rtreflect.c2_pair: $([ $rc -eq 0 ] && echo PASSED || echo "FAILED (1)")"
exit $rc
