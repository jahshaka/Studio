#!/bin/bash
# rtreflect.mirror_is_view (MIRROR-M2 sub-step M0; SPECS/team/architect/DECISION-flat-mirror-decode.md ADDENDUM 3 point 3 and
# ADDENDUM 4 point 3: THE LAW M2 is held to) - A MATERIAL MIRROR's PICTURE IS THE DIRECT VIEW FROM THE MIRRORED CAMERA,
# times the mirror's own reflectance: on jahlab's `flat-mirror` (src/lab/envs/flat_mirror.cpp: a white metal panel, ONE-SIDED,
# at z -1; a 0.5 m checker floor; a polished torus; photon-room's shell and lamp) the real camera (-0.6,1.3,1.6) looking at
# (0,1,-1) sees on the panel F x what the camera reflected about the panel's plane (-0.6,1.3,-3.6), looking at the same
# point, sees DIRECTLY through the culled panel - flipped in x (flat_mirror.sh derives the flip), F the panel's own
# reflectance toward the eye (mirror_is_view.py derives it: 1 within 3e-6 for this panel, F0 1).
# ONE jahlab SESSION, 480x270, Epic (the env's tier), every picture `rest 6000 held` (the GI at rest AND every reader held:
# the engine's own predicate; 6000 its bound) and its `status` line: THE DIRECT VIEW (the mirrored camera) and the REAL
# view at the panel's roughness 0, then 0.02 (the Mirror Room's panel, the design's red case) and 0.05 (`material mirror
# roughness`) - EACH TWICE, on the lobe draw's seed 0 and 7919 (reflect.seedOffset): the pair is the per-pixel standard
# error's measurement (mirror_is_view.py). A second hold at one pose follows a camera step away and back (`frames 2` at
# the other pose: the rest restarts; a seed alone may not). The panel's roughness moves the room's light by the panel's lobe
# spread alone (its energy, F, is 1 within 3e-6 at every roughness here): the direct pair at roughness 0 serves the three.
# THE LAW, per pixel of the panel outside its EDGE BAND (mirror_is_view.py says each term): |A - F B| (the two seeds' means)
# within 3 standard errors of the two pictures' estimators, plus one code of the 8-bit roundings, floored at 1 % of the
# value; the band = 1 px + the lobe's footprint in pixels about every analytic edge of the mirrored view's geometry (the
# silhouette's width law: an edge wider than that shows OUTSIDE the band); over the law no more pixels than a 3-sigma test
# lets through by chance (0.27 % of N, plus 3 of its own SE).
# usage: mirror_is_view.sh <jahlab> <work dir>
set -u
LAB=${1:?jahlab}; WD=${2:?work dir}
HERE=$(cd "$(dirname "$0")" && pwd)
[ -n "${DISPLAY:-}" ] || { echo "FAIL: no DISPLAY (the rig's)"; exit 1; }
rm -rf "$WD"; mkdir -p "$WD"
R=-0.6,1.3,1.6,0,1.0,-1; M=-0.6,1.3,-3.6,0,1.0,-1
H='rest 6000 held'; S='status status.jsonl'
# THE ROUTE (URGENT #177): declared, judged on the session's first frame
printf '%s\n' 'routes gather reflection store' \
    "camera $M" "$H" 'shot d_a' "$S" "camera $R" "$H" 'shot r0_a' "$S" \
    'arm reflect.seedOffset 7919' "camera $M" "$H" 'shot d_b' "$S" "camera $R" "$H" 'shot r0_b' "$S" \
    'material mirror roughness 0.02' "$H" 'shot r002_b' "$S" \
    'arm reflect.seedOffset 0' "camera $M" 'frames 2' "camera $R" "$H" 'shot r002_a' "$S" \
    'material mirror roughness 0.05' "$H" 'shot r005_a' "$S" \
    'arm reflect.seedOffset 7919' "camera $M" 'frames 2' "camera $R" "$H" 'shot r005_b' "$S" \
    'quit' > "$WD/session.lab"
"$LAB" --headless --no-stdin --size 480x270 --data-root "$WD/data" --env flat-mirror --script "$WD/session.lab" > "$WD/session.log" 2>&1
rc=$?
grep -E '^LAB REST' "$WD/session.log" | sed "s/^/  /"
[ $rc -eq 0 ] || { echo "FAIL: jahlab exited $rc"; grep -E 'LAB (REFUSED|FAILED)|ERROR' "$WD/session.log" | head -5; exit 1; }
python3 -I "$HERE/mirror_is_view.py" "$WD/data"
rc=$?
echo "rtreflect.mirror_is_view: $([ $rc -eq 0 ] && echo PASS || echo FAIL)"
exit $rc
