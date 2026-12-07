#!/bin/bash
# rtreflect.nee_pair (REFLECT-ESTIMATOR-1 stage 0b) - THE REFLECTION's NEE + MIS HAS THE BRDF-ONLY ESTIMATOR's EXPECTATION.
# jahlab on photon-rough (its four rough metal strips 0.45 - 0.75 under the far wall's emitter panel), 480x270, Epic, the
# rays alone (reflect.screenOff 1; cutoff 100), the rest's 4,096-sample reference (reflect.restReference 1: raw samples
# averaged unfiltered, the view held past 4,096 rest frames), TWO sessions: reflect.nee 1 (shipped: the emitter table's
# NEE by the balance heuristic) and 0 (the BRDF-only estimator - the acceptance's reference, rq_reflect.comp's arm).
# THE LAW: both estimate the same lobe integral, so every strip's mean (the channels' mean, 8-bit codes) agrees within
# 4 x the two references' combined SE of the strip mean, sqrt( SE_on^2 + SE_off^2 ), each SE its reference's own pixel
# noise (a pixel against its four neighbours' mean: rough_spec.py's estimate) over sqrt( n ) - a strip's mean is n
# independent texel means; at 4 sigma a strip misreads by chance once in 16,000. (The display curve applied to each
# texel's 4,096-sample mean leaves a Jensen gap of f''/2 x its variance - about 0.01 code at 2 codes of pixel noise -
# under the bar.)
# RED (spikes/reflect-estimator-1/red-once/rtreflect.nee_pair.txt): the gate before 0b drew the NEE only on a VNDF draw
# that stayed above the surface, short by P_below x the NEE's share - the strips read darker with NEE on.
# CONTROL above zero: with NEE on the table's emitter is drawn and met (the status's NEE rays and their hits > 0); off, no
# NEE ray (the counter's negative control).
# usage: nee_pair.sh <jahlab> <work dir>
set -u
LAB=${1:?jahlab}; WD=${2:?work dir}
[ -n "${DISPLAY:-}" ] || { echo "FAIL: no DISPLAY (the rig's)"; exit 1; }
HERE=$(cd "$(dirname "$0")" && pwd)
rm -rf "$WD"; mkdir -p "$WD/data"
P="0,1.6,2.4,0,0,-3"; E="0,1.6,0.4,0,0,-3"
for run in on off; do
    v=1; [ "$run" = off ] && v=0
    geo=""
    # (the strips' masks: the geometry at the pose, once - rough_spec.sh's dump)
    [ "$run" = on ] && geo="camera $E
frames 30
stillness teleport:$P/hold:1 30 age=1 trail=1 dump=geo out=geo"
    cat > "$WD/$run.lab" <<EOF
$geo
routes gather reflection
row reflectionRoughnessCutoff 100
arm reflect.screenOff 1
arm reflect.restReference 1
arm reflect.nee $v
camera $P
frames 4300
shot ref-$run.png
status
quit
EOF
    sed -i '1i row aaDesktop 0' "$WD/$run.lab"   # the GI's own picture, before the AA (RLH1-S4 ruling 1; U.6's smoothed SMAA at rest is the AA's law, not this row's)
    "$LAB" --headless --no-stdin --size 480x270 --data-root "$WD/data" --env photon-rough --tier epic \
        --script "$WD/$run.lab" > "$WD/$run.log" 2>&1
    rc=$?
    [ $rc -eq 0 ] || { echo "FAIL: jahlab ($run) exited $rc"; grep -E 'LAB (REFUSED|FAILED)|ERROR' "$WD/$run.log" | head -5; tail -3 "$WD/$run.log"; exit 1; }
    grep -E '^LAB END' "$WD/$run.log" | cut -c1-120 | sed "s/^/  $run: /"
done
python3 -I "$HERE/nee_pair.py" "$WD"
rc=$?
rm -rf "$WD/data/stillness/dump-"*
echo "rtreflect.nee_pair: $([ $rc -eq 0 ] && echo PASSED || echo "FAILED (1)")"
exit $rc
