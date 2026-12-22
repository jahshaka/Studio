#!/bin/bash
# gi.card_edge_furnace (GATHER-TRUTH-1 stage 9f item 2; the lead's red "(finding) a card texel that straddles a contact edge
# stores no light") - A CARD's TEXEL AT A CONTACT EDGE HOLDS THE OPEN SURFACE's RADIANCE. jahlab on photon-furnace
# (irisgl/lab/envs/photon_room.cpp): a closed box of pure emitters (E) on one matte Lambert floor (rho), the walls standing on
# the floor with two contact edges placed inside a card texel - wall-x0's at x = -2 + 19.8 / 64 (the floor's texel open
# over a 0.2-texel sliver: f 0 at the quarter points), wall-z0's at z = -2 + 19.4 / 64 (open over 0.6: f 1/2). The card
# texel is 1/64 m (a 4 m face, two pages a side). Every direction above the floor sees an emitter, so its outgoing
# radiance is rho E everywhere: THE LAW (card_edge_furnace.py) - the floor's card at a point a ray hits (the lab's
# `cardat`: Scene::readCardAt, the texel the ray read picks, gi.card_read_parity; for a Lambert texel the read's answer
# IS the stored radiance, jah_card_view.glsl jahCardViewRadiance at Es 0) reads rho E within ONE CODE (1 % of it, the
# engine's display quantum: jah_card_view.glsl jahCardMoveReport) at 1 mm, 5 mm, 1, 1.5, 3 and 10 texels from each
# edge, rho the texel's own albedo and E the emitter wall's card. CONTROLS: at least one hit lies in a texel whose open
# fraction is under 1 (printed); the 10-texel hits read the law (the interior: off = another defect). The route
# declared (`routes`). THE SEALED CASE (the card-edge decision's addendum 2): one wall joined overlapped through the
# floor (its outer face flush with the floor's edge, the room shell's joint), a white sky of radiance 4 outside; every
# texel of the floor's top face (the lab's `cards <file> floor`) reads rho E within a code where it has open surface
# (the geometry's 218 x 218) and 0 where a wall covers it whole - a texel lit from outside reads neither.
# THE BASE (Studio e7f601eda): red at the edges - card_edge_furnace.py prints the numbers.
# usage: card_edge_furnace.sh <jahlab> <work dir>
set -u
LAB=${1:?jahlab}; WD=${2:?work dir}
[ -n "${DISPLAY:-}" ] || { echo "FAIL: no DISPLAY (the rig's)"; exit 1; }
rm -rf "$WD"; mkdir -p "$WD"
HERE=$(cd "$(dirname "$0")" && pwd)
{ echo "routes gather reflection cards"   # the route it measures, asserted on the next frame (R16)
  python3 -I "$HERE/card_edge_furnace.py" script; } > "$WD/furnace.lab" || { echo "FAIL: the script"; exit 1; }
"$LAB" --headless --no-stdin --size 960x540 --data-root "$WD/root" --env photon-furnace --script "$WD/furnace.lab" \
    > "$WD/furnace.log" 2>&1
rc=$?
grep -E '^LAB (ROUTES|REST|END|FAILED|REFUSED)' "$WD/furnace.log"
[ $rc -eq 0 ] || { echo "FAIL: jahlab exited $rc"; tail -5 "$WD/furnace.log"; exit 1; }
exec python3 -I "$HERE/card_edge_furnace.py" judge "$WD/furnace.log" "$WD/root/floor-cards.txt"
