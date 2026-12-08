#!/bin/bash
# rtreflect.flat_mirror (FLAT-MIRROR-1 stage 2; SPECS/FLAT_MIRROR_1_SPEC.md, the lead's rulings spikes/flat-mirror-1/RULINGS.md
# 1 and 3) — A FLAT MIRROR's IMAGE IS THE MIRRORED CAMERA's PICTURE: on jahlab's `flat-mirror` (a white roughness-0 metal
# panel, ONE-SIDED, at z -1; a 0.5 m checker floor; a polished torus in its view; photon-room's shell) the real camera
# (-0.6,1.3,1.6) looking at (0,1,-1) sees on the panel what the camera reflected about the panel's plane (-0.6,1.3,-3.6),
# looking at the same point, sees through the culled panel - flipped in x (a look-at camera with up +Y reflected about a
# plane of normal z reverses its right vector: the real pixel (i, j) is the mirrored view's (W - 1 - i, j); exact for a flat
# mirror, both views at the world's one manual exposure). The planar picture is never the bar (the spec's ruling 3).
# THE PICTURES (the setup part, `held`): ONE jahlab session at 480x270 (RULINGS.md 3: the law is resolution-free; at
# 960x540 the four holds need ~40 s of rest alone), Epic, both views HELD TWICE: real, mirrored, then the lobe draw's seed
# 7919 (reflect.seedOffset) and real, mirrored again - each `rest 6000 held` (the GI at rest AND every reader held, the
# engine's own predicate; 6000 its bound). Measured at photon-7 + stages 1-3 (spikes/flat-mirror-1/s123/m480): the real
# view holds in ~1,400 frames, the mirrored in ~2,880 - the mirrored view's traced texels are the polished torus seen
# DIRECTLY (3,535 at this size, the lobe's own variance: they stop at 400 to 27,097 samples at ~4 rest rays a frame; the
# last two from frame 2,291 to 2,891), the real view's the panel's centre rays (69,896, 89 left at 400 frames) - 8,561
# frames in all, ~26 s of session.
# THE COMPARISON GRID (flat_mirror.py): the mirrored picture flipped in x, the panel's pixels 2 cm inside its edge, and
# THE EDGE BAND - one trace texel (Epic traces every pixel: GiParams.h reflectTrace 2) about every edge of the scene's
# GEOMETRY as the mirrored camera sees it, computed ANALYTICALLY (the checker's lines x = 0.5 k and z = 0.5 k, the room's
# corners, the opening, the torus' silhouette - flat_mirror.py labels()): at an edge the traced centre ray and the
# raster's anti-aliased pixel differ by up to the edge's whole contrast, which is the trace's resolution, not a defect
# (the spec's floor: "one trace texel at an edge"). MEASURED: the floor's lines in the mirror sit 0.25-0.5 px off the
# mirrored view's in y (the best bilinear alignment dx 0, dy +0.25..0.5: mean 6.79 against 7.81 codes unshifted) - under
# one pixel, inside the band and the 2x2 box below. ITS CAUSE (FLAT-MIRROR-1 stage 5, spikes/flat-mirror-1/s5): the view
# rays' origin lift along the normal (jah_ray_origin.glsl jahViewDrawnBound, 2.2 footprints x the eye's distance)
# parallel-shifts the reflected line - dy -0.56 / -0.44 / -0.19 px by the floor's distance, -0.06 under the arm
# rays.originCut 0; .edges PRINTS it (flat_mirror.py best_dy), never gates it: its fix is stage 5b's (the architect's Q1).
# THE LAWS, one row a proof (flat_mirror.py says each in full):
#   image (rtreflect.flat_mirror.image; RULINGS.md 1): on 2x2-box-filtered pictures, the share of mirror px over 2 codes
#     |A - B| (the mean over the two holds) <= THE SAME RUN's NOISE PAIR's share over 2 codes, the map
#     |(A1 - A2) + (B1 - B2)| / sqrt 2 - the distribution of A1 - B1 when the two views agree in expectation (each term's
#     variance sigma_A^2 + sigma_B^2) - plus 3 standard errors of the difference of two shares at N/4 independent boxes.
#     The regions apart (information): the floor, the walls and ceiling, THE TORUS' IMAGE (stage 3's acceptance).
#   edges (.edges): the mirrored checker - the floor's px outside the band over 2 codes, no more than the same run's noise
#     pair shows there plus 3 sqrt(its count + 1) (a count of rare events: the pair's own over-2 px, Poisson): the blocks
#     of the store's texels at a hit are what breaks it (the spec's stage 5).
#   sparkles (.sparkles): at rest, held, every mirror px outside the band: the max |A - B| <= floor(0.57 + sqrt(2 ln N) s)
#     + 1, s = 1 code (still_after_stop.sh's LAW 1: each held texel's standard error under one code, the family-wise
#     extreme over N, one 8-bit rounding); the same law on the noise pair A1 - A2 printed beside it.
#   moving (.moving): its OWN sessions - the walk of stage 1 (from (-1.2,1.3,1.6) by 0.3 m per 30 frames to (-0.3,1.3,1.6),
#     the world held: gi.freeze 2) from `rest 3000 held`, twice, the lobe draw's seed 0 and 7919 set after the rest; at walk
#     frames 30, 60, 90 the twins' share over one code on the panel's px <= 1 % (the mirror's estimator is its centre ray:
#     what moves between the twins is the hit's own stochastic shading - the spec's stage 4). Both sessions boot on ONE
#     cache's bytes (a grown cache draws other variants: walk_world.sh).
# THE SPLIT (RULINGS.md 3): `held` SETS UP the fixture (its pictures in the work dir); image, edges and sparkles each
# REQUIRE it and only read (no jahlab); `clean` (no card) removes them after every part that ran. `moving` stands alone.
# usage: flat_mirror.sh <jahlab> <work dir> <held|image|edges|sparkles|moving|clean>
set -u
LAB=${1:?jahlab}; WD=${2:?work dir}; PART=${3:?part (held|image|edges|sparkles|moving|clean)}
HERE=$(cd "$(dirname "$0")" && pwd)
SHOTS=$WD/data/shots
if [ "$PART" = clean ]; then
    rm -rf "$WD/data" "$WD/held.lab" "$WD/held.log"
    echo "rtreflect.flat_mirror clean: the held pictures removed - PASS"
    exit 0
fi
session() {   # <data root> <name> (the script is $WD/<name>.lab)
    "$LAB" --headless --no-stdin --size 480x270 --data-root "$1" --env flat-mirror --script "$WD/$2.lab" > "$WD/$2.log" 2>&1
    rc=$?
    grep -E '^LAB REST' "$WD/$2.log" | sed "s/^/  $2: /"
    [ $rc -eq 0 ] || { echo "FAIL: jahlab ($2) exited $rc"; grep -E 'LAB (REFUSED|FAILED)|ERROR' "$WD/$2.log" | head -5; exit 1; }
}
R=-0.6,1.3,1.6,0,1.0,-1; M=-0.6,1.3,-3.6,0,1.0,-1
case "$PART" in
held)
    [ -n "${DISPLAY:-}" ] || { echo "FAIL: no DISPLAY (the rig's)"; exit 1; }
    rm -rf "$WD"; mkdir -p "$WD"
    # THE ROUTE (URGENT #177): declared, judged on the session's first frame
    printf 'routes gather reflection store\ncamera %s\nrest 6000 held\nshot real_a\ncamera %s\nrest 6000 held\nshot mir_a\narm reflect.seedOffset 7919\ncamera %s\nrest 6000 held\nshot real_b\ncamera %s\nrest 6000 held\nshot mir_b\nquit\n' \
        "$R" "$M" "$R" "$M" > "$WD/held.lab"
    session "$WD/data" held
    rc=0
    for s in real_a mir_a real_b mir_b; do [ -f "$SHOTS/$s.png" ] || { echo "FAIL: the session wrote no $s.png"; rc=1; }; done
    echo "rtreflect.flat_mirror held: $([ $rc -eq 0 ] && echo PASS || echo FAIL)"
    exit $rc ;;
image|edges|sparkles)
    for s in real_a mir_a real_b mir_b; do
        [ -f "$SHOTS/$s.png" ] || { echo "FAIL: no $s.png in $SHOTS (rtreflect.flat_mirror.held writes it)"; exit 1; }
    done
    python3 -I "$HERE/flat_mirror.py" "$PART" "$SHOTS"
    rc=$?
    echo "rtreflect.flat_mirror.$PART: $([ $rc -eq 0 ] && echo PASS || echo FAIL)"
    exit $rc ;;
moving)
    [ -n "${DISPLAY:-}" ] || { echo "FAIL: no DISPLAY (the rig's)"; exit 1; }
    rm -rf "$WD"; mkdir -p "$WD"
    if [ -n "${JAHSHAKA_SHADER_CACHE_DIR:-}" ]; then rm -rf "$WD/cache.snap"; cp -a "$JAHSHAKA_SHADER_CACHE_DIR" "$WD/cache.snap"; fi
    for seed in 0 7919; do
        if [ $seed = 7919 ] && [ -d "$WD/cache.snap" ]; then
            rm -rf "$JAHSHAKA_SHADER_CACHE_DIR"; cp -a "$WD/cache.snap" "$JAHSHAKA_SHADER_CACHE_DIR"
        fi
        printf 'routes gather reflection store\ncamera -1.2,1.3,1.6,0,1.0,-1\nrest 3000 held\narm gi.freeze 2\narm reflect.seedOffset %d\nmove -0.9,1.3,1.6,0,1.0,-1 30\nshot w30\nmove -0.6,1.3,1.6,0,1.0,-1 30\nshot w60\nmove -0.3,1.3,1.6,0,1.0,-1 30\nshot w90\nquit\n' \
            "$seed" > "$WD/walk$seed.lab"
        session "$WD/walk$seed" walk$seed
    done
    rm -rf "$WD/cache.snap"
    python3 -I "$HERE/flat_mirror.py" moving "$WD/walk0/shots" "$WD/walk7919/shots"
    rc=$?
    echo "rtreflect.flat_mirror.moving: $([ $rc -eq 0 ] && echo PASS || echo FAIL)"
    exit $rc ;;
*) echo "FAIL: the part '$PART' (held|image|edges|sparkles|moving|clean)"; exit 1 ;;
esac
