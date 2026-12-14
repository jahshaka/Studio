#!/bin/bash
# rtreflect.mirror_edge_true (OLDWAYS-O7; the lead's ruling (c) of 2026-12-14: the design's two-eyes row is the VR stage's,
# this is its DESKTOP law) — A MATERIAL MIRROR's REFLECTED EDGE SITS AT THE MIRRORED GEOMETRY's PROJECTION WITHIN ONE TRACE
# TEXEL. The raster planar mirror is gone: a mirror is its material and shows the traced reflection. On jahlab's
# `flat-mirror` (a white roughness-0 metal panel at z -1, a 0.5 m checker floor of two materials, the torus in its view) from
# flat_mirror's real camera (-0.6,1.3,1.6) looking at (0,1,-1), at Epic (one trace texel a pixel) and 480x270, the GI at
# rest (`rest`: GiStatus::giAtRest, its bound 2000); the AA's INPUT judged (`row aaDesktop 0`: an anti-aliased edge is the
# resolve's, not the trace's). mirror_edge_true.py computes every panel pixel's reflected floor square in closed form and
# counts the pixels lying more than one texel off every reflected edge that show the other square: 0 is the law (geometry
# is exact), with its control (the checker is really there: >= 2,000 judged pixels, a light/dark ratio >= 2).
# RED ONCE (spikes/oldways-o7/red-once/rtreflect.mirror_edge_true.txt): the lobe's centre ray reflected about a normal
# tilted by 0.02 (jah_reflect_draw.glsl jahReflectDraw, a scratch arm) - the reflected checker slides on the panel.
# usage: mirror_edge_true.sh <jahlab> <work dir>
set -u
LAB=${1:?jahlab}; WD=${2:?work dir}
HERE=$(cd "$(dirname "$0")" && pwd)
[ -n "${DISPLAY:-}" ] || { echo "FAIL: no DISPLAY (the rig's)"; exit 1; }
rm -rf "$WD"; mkdir -p "$WD"
# THE ROUTE (URGENT #177): declared, judged on the session's first frame
printf 'routes gather reflection field cards store\ntier epic\nrow aaDesktop 0\ncamera -0.6,1.3,1.6,0,1.0,-1\nrest 2000\nshot edge\nquit\n' > "$WD/edge.lab"
"$LAB" --headless --no-stdin --size 480x270 --data-root "$WD/data" --env flat-mirror --script "$WD/edge.lab" > "$WD/edge.log" 2>&1
rc=$?
grep -E '^LAB (REST|ROUTES)' "$WD/edge.log" | sed 's/^/  /'
if [ $rc -ne 0 ]; then
    echo "FAIL: jahlab exited $rc"; grep -E 'LAB (REFUSED|FAILED)|ERROR' "$WD/edge.log" | head -5
    echo "rtreflect.mirror_edge_true: FAILED (1)"; exit 1
fi
[ -f "$WD/data/shots/edge.png" ] || { echo "FAIL: the session wrote no edge.png"; echo "rtreflect.mirror_edge_true: FAILED (1)"; exit 1; }
python3 -I "$HERE/mirror_edge_true.py" "$WD/data/shots/edge.png"
rc=$?
[ $rc -eq 0 ] && rm -rf "$WD"   # a red keeps its picture and its log
[ $rc -eq 0 ] && echo "rtreflect.mirror_edge_true: PASSED" || echo "rtreflect.mirror_edge_true: FAILED (1)"
exit $rc
