#!/bin/bash
# rtreflect.c2_pair (REFLECT-ESTIMATOR-1 stage 0c; the lead's calls E and 4) - THE HIT's OWN SPECULAR (C2) WITH ITS TWO
# PICKS HAS THE EXPECTATION OF ITS BRDF DRAW ALONE, AND THE SKY's PORTALS ARE PUBLISHED WHERE THE ROOM IS OPEN.
# jahlab on photon-glass (photon-room's shell with its 1 x 1 m opening in the +Z wall, the far wall's mirror), 480x270,
# Epic, the rays alone (reflect.screenOff 1; cutoff 100), both floor panes made ROUGH METAL (roughness 1: C2's lobe at a
# pane hit is wide and a large share of its draws leaves the surface), the camera high, looking down at the mirror, whose
# centre ray meets a pane steeply: C2 runs at the pane hit and its portal pick draws toward the opening. The sky at its
# brightest (10: the portal's part large against the references' noise) and THE LAMP ON (the env's own): the lamp's image
# in the mirror (a plate-like instance: the image table's geometric gate) is C2's other pick, so the pair holds BOTH picks
# (REFLECT-ESTIMATOR-1 stage 1: photon-glass's mirror is no planar reflector, and its BRDF draws answer the mirror's card).
# THE LAWS:
#   (p) THE PORTALS (call 4): photon-glass publishes at least one portal whose sphere holds the opening's centre
#       (0, 4, 4.15); photon-sealed (the same shell closed) publishes none - the zero arm.
#   (c) THE PAIR, IN RADIANCE (the lead's ruling 6): the rest's 4,096-sample reference (reflect.restReference) with
#       reflect.c2Picks 1 (shipped: the portal and image picks by the balance heuristic) and 0 (C2's BRDF draw alone - the
#       pair's reference), each read LINEAR (`hdr`: the scene's radiance before the grade, ref-<arm>.pfm), agree over THE
#       PANES SEEN IN THE MIRROR (c2_pair.py's mask) within 4 x the two references' combined SE of the mean. THE BAR'S
#       DERIVATION: both arms are unbiased estimators of ONE radiance, so their MEANS agree in radiance; their variances
#       differ (the BRDF draw alone is the noisier: stage 1, pixel SE 0.021 against 0.0013 with the lamp on), and the display
#       curve is concave, so E[ curve( X ) ] < curve( E[ X ] ) by more for the noisier arm (Jensen) - a gap in DISPLAY CODES
#       between two unbiased arms (stage 1 B1: +8.4 SE in codes, -0.30 SE in radiance) is no bias, and a codes law would
#       red on it. In radiance the gap of the two means is normal with the combined SE sqrt( sA^2 + sB^2 ) / sqrt( n )
#       (each pixel's SE from its own noise against its four neighbours' mean, / sqrt( 1.25 ); the pixels' noise
#       independent: 4,096 raw samples a texel, no filter), and 4 SE passes a true pair but 6e-5 of the time.
# CONTROLS above zero: at a pixel of the pane seen in the mirror, C2's portal part (the pick's c2hit portal.r) and its
# image part (c2 - BRDF - portal) > 0 in some frame with the picks on (the pick taken once the portal has landed, frame 300).
# RED (spikes/reflect-estimator-1/red-once/rtreflect.c2_pair.linear.txt): C2's return before its picks on a draw that left
# the surface - the picks' parts lost there, the shipped arm darker in radiance; and the codes form's false gap printed beside.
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
    sed -i '1i row aaDesktop 0' "$WD/$1.lab"   # the GI's own picture, before the AA (RLH1-S4 ruling 1; U.6's smoothed SMAA at rest is the AA's law, not this row's)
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
hdr
material pane-r0.3 roughness 1
material pane-r0.1 roughness 1
sky brightness 10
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
