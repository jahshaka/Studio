#!/bin/bash
# rtreflect.mirror_is_view (MIRROR-M2; SPECS/team/architect/DECISION-flat-mirror-decode.md ADDENDUM 3 point 3, ADDENDUM 5 (d)
# and (e), the lead's rulings of 2026-12-14) - A MATERIAL MIRROR's PICTURE IS F x THE DIRECT VIEW FROM THE MIRRORED CAMERA;
# what the mirror's HIT READ adds to the store's own answer is judged against it (mirror_is_view.py derives every term).
# TWO jahlab SESSIONS, 480x270, Epic (the envs' tier), the panel at roughness 0.02 (the Mirror Room's), every picture
# `rest 6000 held` (the GI at rest AND every reader held: the engine's own predicate; 6000 its bound) and its `status` line;
# the real view's pair on the lobe draw's seed 0 and 7919 (reflect.seedOffset), then the card alone (reflect.decodeShare 0:
# the store's answer at every hit); a second hold at one pose follows a camera step away and back (`frames 2` at the other
# pose: the rest restarts; a seed or an arm alone may not):
#   1 `flat-mirror` (src/lab/envs/flat_mirror.cpp) at a close pose: the eye (0.4,0.5,-0.4) looking at (0.75,0.34,-1), the
#     mirrored eye (0.4,0.5,-1.6) - in the mirror the torus's lamp shadow on the matte floor: the direct view d, the real
#     view n_a / n_b, the card alone n_c. The PRINTED laws `.hit`, `.store` and `.glossy` (the lead's ruling, 2026-12-14).
#   2 `flat-mirror-texel` (src/lab/envs/flat_mirror_texel.cpp: the checker ONE material, its map) at its close pose: the
#     eye (0,0.5,-0.4) looking at (0,0.3,-1): the real view n_a / n_b, the card alone n_c. Verdict `no_loss`.
# TWO VERDICTS (tests/support/session.sh), each its own session's: `printed` - session 1 ran and printed its three laws (a
# crashed lab or a moved fixture fails it; no law of it is judged: the docstring of mirror_is_view.py says why); `no_loss` -
# THE JUDGED LAW.
# usage: mirror_is_view.sh <jahlab> <work dir>
set -u
LAB=${1:?jahlab}; WD=${2:?work dir}
HERE=$(cd "$(dirname "$0")" && pwd)
. "$HERE/../support/session.sh" rtreflect.mirror_is_view
[ -n "${DISPLAY:-}" ] || { echo "FAIL: no DISPLAY (the rig's)"; exit 1; }
rm -rf "$WD"; mkdir -p "$WD/shadow" "$WD/texel"
H='rest 6000 held'; S='status status.jsonl'; G='material mirror roughness 0.02'
R=0.4,0.5,-0.4,0.75,0.34,-1; M=0.4,0.5,-1.6,0.75,0.34,-1
# THE ROUTE (URGENT #177): declared, judged on the session's first frame
printf '%s\n' 'routes gather reflection store' "$G" \
    "camera $M" "$H" 'shot d' "$S" "camera $R" "$H" 'shot n_a' "$S" \
    'arm reflect.seedOffset 7919' "camera $M" 'frames 2' "camera $R" "$H" 'shot n_b' "$S" \
    'arm reflect.decodeShare 0' "camera $M" 'frames 2' "camera $R" "$H" 'shot n_c' "$S" \
    'quit' > "$WD/shadow/session.lab"
R=0,0.5,-0.4,0,0.3,-1; M=0,0.5,-1.6,0,0.3,-1
printf '%s\n' 'routes gather reflection store' "$G" \
    "camera $R" "$H" 'cards' 'shot n_a' "$S" \
    'arm reflect.seedOffset 7919' "camera $M" 'frames 2' "camera $R" "$H" 'shot n_b' "$S" \
    'arm reflect.decodeShare 0' "camera $M" 'frames 2' "camera $R" "$H" 'shot n_c' "$S" \
    'quit' > "$WD/texel/session.lab"
# session <dir> <env>: the lab run; its REST lines and the floor's cards quoted; 0 when the lab exited 0
session() {
    "$LAB" --headless --no-stdin --size 480x270 --data-root "$WD/$1/data" --env "$2" --script "$WD/$1/session.lab" \
        > "$WD/$1/session.log" 2>&1
    local r=$?
    grep -E '^LAB (REST|CARDS floor)' "$WD/$1/session.log" | sed "s/^/  $1: /"
    [ $r -eq 0 ] || { echo "FAIL: jahlab exited $r ($2)"; grep -E 'LAB (REFUSED|FAILED)|ERROR' "$WD/$1/session.log" | head -5; }
    return $r
}
verdict_begin printed
if session shadow flat-mirror && python3 -I "$HERE/mirror_is_view.py" print "$WD/shadow" &&
    python3 -I "$HERE/mirror_is_view.py" hit "$WD/shadow"; then verdict_end printed PASS; else verdict_end printed FAIL; fi
verdict_begin no_loss
if session texel flat-mirror-texel && python3 -I "$HERE/mirror_is_view.py" no_loss "$WD/texel"; then
    verdict_end no_loss PASS; else verdict_end no_loss FAIL; fi
session_end
