#!/bin/bash
# gi.sealed_store_sky (SKY-LEAK-1 stage 3, the lead's P9 D3; REDS-C6's store instrument as a row) — A SEALED ROOM's STORE IS
# THE SAME UNDER ANY SKY INSIDE THE ROOM: jahlab on photon-sealed (photon-glass's fixture in the CLOSED shell, 0.3 m matte
# walls; irisgl/lab/envs/photon_room.cpp), rtreflect.sky_invariant's view and its first sky's schedule (`sky brightness 1.001`
# then `1.002`, so every session's GI build starts on the same frame), `frames 12`, then the lab's `voxels <c> halves` -
# the level-0 HALF STORE of cascades 1-3 (each half (radiance x k, k), lit and gathered from its own faces) by WORLD cell
# over the room's box. THE LAW (CODING_RULES § 1, what blocks blocks): no path joins the sky to any surface inside the room
# but through 0.3 m of wall, so EVERY HALF OF EVERY CELL WHOSE CENTRE LIES INSIDE THE ROOM holds the same light under two
# skies (`sky brightness 4` + `sky rayleigh 3`); the shell's OUTER halves legitimately carry the sky. Judged per half
# (sealed_store_sky.py): a half MOVES WITH THE SKY when its radiance changes by more than 3 x the same-sky pair's change and
# more than 0.5 % (the store's first frames are not bit-deterministic: a third session repeats the first sky's lines; its
# pair measured +0.00 % on every half at REDS-C6, spikes/reds-c6/item1/storeread/). CONTROL: at least one half of a cell
# OUTSIDE the room must move (the lever reaches the store). THE BASE (Studio 05f642ab8): red on 25 halves of cascade 2,
# the +x halves at the room's two +x corners (x 3.75..4.22, z -4.22..-3.75 and 3.75..4.22) in bands of y, +449 %: wall-z0's
# end face buried in wall-x1's inner face, its stored point a position quantum PAST that face, so its distance "behind
# its own surface" found wall-x1's far face 0.3 m away and lifted its start out through the wall to the sky
# (rq_voxel_sides.comp jahSideOwnReach; spikes/sky-leak-1/d3/).
# usage: sealed_store_sky.sh <jahlab> <work dir>
set -u
LAB=${1:?jahlab}; WD=${2:?work dir}
[ -n "${DISPLAY:-}" ] || { echo "FAIL: no DISPLAY (the rig's)"; exit 1; }
rm -rf "$WD"; mkdir -p "$WD"
V=-1.2,1.8,3.4,0,0.5,-3
BOX=-4,0,-4,4,8,4
SKY1='sky brightness 1.001
sky brightness 1.002'
SKY2='sky brightness 4
sky rayleigh 3'
session() {   # <name> <sky lines>
    { printf '%s\nroutes gather reflection store\ncamera %s\nframes 12\n' "$2" "$V"
      for c in 1 2 3; do printf 'voxels %s halves c%s.bin %s\n' "$c" "$c" "$BOX"; done
      printf 'quit\n'; } > "$WD/$1.lab"
    "$LAB" --headless --no-stdin --size 960x540 --data-root "$WD/$1" --env photon-sealed --script "$WD/$1.lab" > "$WD/$1.log" 2>&1
    local rc=$?
    grep -E '^LAB (ROUTES|VOXELS|END|FAILED|REFUSED)' "$WD/$1.log" | sed "s/^/  $1: /"
    [ $rc -eq 0 ] || { echo "FAIL: jahlab ($1) exited $rc"; tail -5 "$WD/$1.log"; exit 1; }
}
session sky1 "$SKY1"
session sky1n "$SKY1"
session sky2 "$SKY2"
exec python3 -I "$(cd "$(dirname "$0")" && pwd)/sealed_store_sky.py" "$WD"
