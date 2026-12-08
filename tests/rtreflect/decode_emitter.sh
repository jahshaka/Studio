#!/bin/bash
# rtreflect.decode_emitter (FLAT-MIRROR-1 stage 5's first commit, item (g); spikes/flat-mirror-1/RULINGS.md 6; OPEN_REDS'
# finding "no row reaches a decode-answered emitter") — A DECODE-ANSWERED EMITTER's LIGHT IS THE EMITTER's: on jahlab's
# `decode-emitter` (a white roughness-0 metal panel, ONE-SIDED, at z -1; a pure emitter 0.5 m in front of it, facing it;
# photon-room's shell) the real camera (-0.3,1.2,0.6) looking at (0.15,1.2,-1) sees the emitter IN THE MIRROR at a footprint
# under half a card texel - FLAT-MIRROR-1 stage 5's decode share 1 (jah_decode_share.glsl): the hit list's DECODE shades it,
# its emission the decode's emission term (the record's delta with the NEE on, the decode's own emissive with it off:
# rq_reflect.comp, REFLECT-ESTIMATOR-1 ruling 11'). The camera reflected about the panel's plane (-0.3,1.2,-2.6) sees the
# emitter's FRONT through the culled panel, drawn by the raster - flipped in x (flat_mirror.sh says why), at the world's one
# manual exposure. A white metal at roughness 0 reflects it whole (F0 1), so THE LAW (closed form, decode_emitter.py): the
# emitter's pixels in the mirror (one pixel inside its image's edge) equal the mirrored view's within the same run's noise
# pair (both views held twice, the lobe draw's seed 0 and 7919: the share over 2 codes). THE ROUTE (the control that reads
# above zero): the hit list held at least the image's pixel count in records while the mirror traced (8 frames after the
# cut; a dropped record is printed: a full list grows); and the emitter reads between 20 and 120 codes (twice its light still under the display's top).
# usage: decode_emitter.sh <jahlab> <work dir>
set -u
LAB=${1:?jahlab}; WD=${2:?work dir}
HERE=$(cd "$(dirname "$0")" && pwd)
[ -n "${DISPLAY:-}" ] || { echo "FAIL: no DISPLAY (the rig's)"; exit 1; }
rm -rf "$WD"; mkdir -p "$WD"
R=-0.3,1.2,0.6,0.15,1.2,-1; M=-0.3,1.2,-2.6,0.15,1.2,-1
printf 'routes gather reflection store\ncamera %s\nframes 8\nstatus trace_a.json\nrest 6000 held\nshot real_a\ncamera %s\nrest 6000 held\nshot mir_a\narm reflect.seedOffset 7919\ncamera %s\nframes 8\nstatus trace_b.json\nrest 6000 held\nshot real_b\ncamera %s\nrest 6000 held\nshot mir_b\nquit\n' \
    "$R" "$M" "$R" "$M" > "$WD/emitter.lab"
"$LAB" --headless --no-stdin --size 480x270 --data-root "$WD/data" --env decode-emitter --script "$WD/emitter.lab" \
    > "$WD/emitter.log" 2>&1
rc=$?
grep -E '^LAB REST' "$WD/emitter.log" | sed "s/^/  /"
[ $rc -eq 0 ] || { echo "FAIL: jahlab exited $rc"; grep -E 'LAB (REFUSED|FAILED)|ERROR' "$WD/emitter.log" | head -5; exit 1; }
python3 -I "$HERE/decode_emitter.py" "$WD/data/shots" "$WD/data"
rc=$?
echo "rtreflect.decode_emitter: $([ $rc -eq 0 ] && echo PASS || echo FAIL)"
exit $rc
