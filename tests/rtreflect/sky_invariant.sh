#!/bin/bash
# rtreflect.sky_invariant (PHOTON-7-9A, the lead's ruling R6 + (A)) — A SEALED ROOM IS THE SAME UNDER ANY SKY.
# jahlab on photon-sealed (photon-glass's fixture - the glossy panes, the pillars, the mirror, the still mover - in the
# CLOSED shell: roomShell without its opening, the lamp inside; irisgl/lab/envs/photon_room.cpp), 960x540, the walk's view.
# THE LAW (physics, CODING_RULES §1 L9: what blocks blocks): no light path joins the sky - nor the sun, which the walls
# block as well, and which the second sky's rayleigh dial recolours - to any inside surface but through 0.3 m of matte
# wall, so every inside pixel's INPUTS are the room and the lamp alone: two skies give equal codes up to the voxel
# store's band, which holds a state from the build's first frame (`first`, the build's frames) and at its rest (`hold`).
# The second sky: `sky brightness 4` (the sky's light x 4: its pixels, the Sky Light, reflections, the in-scatter) and
# `sky rayleigh 3` (its colour, and the sun's): any leak scales with either.
# It is the proof of the bound cube's open-share sites (spikes/photon-7-9a/cube-fallback/CUBE_LERP_SITES.txt (1) the
# roughness cutoff, (7) the blended passes): the cube may light only what the world's rays let through.
# TWO LAWS, TWO PARTS (one row per proof):
#   first  frames k1..k8 of a NEW scene's GI BUILD (the voxels building from nothing), counted from the build: k1 = the
#          frame its declared products (the store, the field, the cards) are first live - the frame its LAB ROUTES result
#          names. THE SAME SCHEDULE (GT-1 stage 7): the first GI arm waits for its sky's environment (a capture, an IBL
#          convolution or an SH ticket in flight: PhotonGi.cpp:3567-3576, bounded by kGiEnvWaitFrames 8,
#          PhotonComponent.h:1086; caller PhotonGi.cpp:4736), and a sky verb re-queues it - so EVERY session sets its sky
#          by verbs (the first sky: brightness 1.001 then 1.002, the scene's own within a thousandth), every build starts
#          on the same frame (the row refuses unequal ones: a schedule is not a sky), and the frames before it, which
#          carry into the build's first frames, are the same frames. EQUAL SKIES ARE EXACT (gi.first_frames: two processes
#          at an equal input draw equal codes from the first frame, FIRST-FRAMES-FIX). TWO SKIES differ by a few dozen
#          single pixels at one code (14..64 of 518,400 px, max 1, at k1..k8, FIRST-FRAMES-FIX 2026-12-10): the store
#          reaches its state from the build's first frame by its sky-facing OUTSIDE faces as well (INFERRED, the carrier
#          not read: the hold's own reason below), so THE BAR is the hold's - THE STORE's BAND, max <= floor(zg) + 1 at
#          every k from the band the two sessions publish after k16 (the derivation below). Every run PRINTS each k's px
#          and max (a tracked number: a worsening shows). AGAINST THE NOISE BAR IT REPLACES (a third session of the first
#          sky's lines, the two skies within 2.5 x its px and its max + 2): with equal skies exact that bar allows 0 px,
#          max 2, so the band bar (no px bound, max 3 at B 2.35) is LOOSER at today's numbers; against the noise that bar
#          measured before FIRST-FRAMES-FIX (4,651..16,507 px, max 10..18: a bar of 11,600..41,000 px, max 12..20) it is
#          stricter. ITS CONTROL: the same two skies in photon-glass (its 1 m opening lets the sky in) must DIFFER at k8 -
#          the lever reaches the picture.
#   hold   at the hold (`rest 1200 held`, the engine's own predicate: every reader held): WITHIN THE STORE's BAND (HISTORY-1
#          stage 4, the owner's word on ruling 1: the band law stands, no canonical rest). The two skies give every inside
#          surface the same inputs, but the voxel store reaches its rest by two histories (the outside faces see the sky):
#          at rest each half is within B store codes of its inputs' fixed point (FeedbackRestLaw.h, a code 1 % of the
#          value), so the two stores differ by at most 2B per half, a relative 2 B x 0.01; a pixel's radiance moves by at
#          most that share and its code by at most zg = 2 B x 0.01 x g (g = 58.6, the film-and-sRGB curve's largest log
#          slope, spikes/photon-7-9a/r5/slope.txt), + 1 for the two 8-bit roundings: THE BAR max <= floor(zg) + 1, B the
#          larger session's published band over its cascades (the lab's status "band": tests/support/store_band.py; ~8.3
#          codes at B 7.07). The measured max is PRINTED beside the bar.
# Each session declares its route (`routes gather reflection store`: the lab's view is StillPicture, GI on).
# usage: sky_invariant.sh <jahlab> <work dir> first|hold
set -u
LAB=${1:?jahlab}; WD=${2:?work dir}; PART=${3:?first or hold}
case "$PART" in first|hold) ;; *) echo "FAIL: the part is first or hold, not '$PART'"; exit 2 ;; esac
[ -n "${DISPLAY:-}" ] || { echo "FAIL: no DISPLAY (the rig's)"; exit 1; }
rm -rf "$WD"; mkdir -p "$WD"
V=-1.2,1.8,3.4,0,0.5,-3
SKY2='sky brightness 4
sky rayleigh 3'
session() {   # <name> <env> <sky lines or ''> <body>
    { [ -n "$3" ] && printf '%s\n' "$3"; printf 'routes gather reflection store\ncamera %s\n%s\nquit\n' "$V" "$4"; } > "$WD/$1.lab"
    sed -i '1i row aaDesktop 0' "$WD/$1.lab"   # the GI's own picture, before the AA (RLH1-S4 ruling 1; U.6's smoothed SMAA at rest is the AA's law, not this row's)
    "$LAB" --headless --no-stdin --size 960x540 --data-root "$WD/$1" --env "$2" --script "$WD/$1.lab" > "$WD/$1.log" 2>&1
    local rc=$?
    grep -E '^LAB (ROUTES|REST|END|FAILED|REFUSED)' "$WD/$1.log" | sed "s/^/  $1: /"
    [ $rc -eq 0 ] || { echo "FAIL: jahlab ($1) exited $rc"; tail -5 "$WD/$1.log"; exit 1; }
}
if [ "$PART" = first ]; then
    # 16 shots a session: the build's k1..k8 at a build that starts by the environment wait's bound (8 frames) + 1
    K=""; for k in 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16; do K="$K"$'frames 1\n'"shot k$k"$'\n'; done
    K="${K}status"   # (the store's published band: the bar)
    SKY1='sky brightness 1.001
sky brightness 1.002'
    session sealed1 photon-sealed "$SKY1" "$K"
    session sealed2 photon-sealed "$SKY2" "$K"
    session glass1 photon-glass "$SKY1" "$K"
    session glass2 photon-glass "$SKY2" "$K"
else
    H=$'rest 1200 held\nframes 2\nshot hold\nstatus'
    session sealed1 photon-sealed "" "$H"
    session sealed2 photon-sealed "$SKY2" "$H"
fi
python3 -I - "$WD" "$PART" "$(cd "$(dirname "$0")" && pwd)/../support" <<'PY'
import math, os, re, sys
wd, part = sys.argv[1], sys.argv[2]
sys.path.insert(0, sys.argv[3])
import store_band
fails = []
# THE BAR, both parts (the header's derivation): floor(zg) + 1, zg the display term of the band the two sessions publish
bar = 0
bands = [store_band.published_band(open(os.path.join(wd, s + ".log")).read()) for s in ("sealed1", "sealed2")]
bands = [b for b in bands if b is not None]
if len(bands) != 2:
    fails.append("(%s) the engine published no band in %d of the two sessions (the lab's status \"band\"): the law "
                 "cannot be judged" % (part, 2 - len(bands)))
else:
    zg = store_band.display_term(max(bands))
    bar = int(math.floor(zg)) + 1
    print("(%s) the store's band B %.5f q (the larger session's, over its cascades): the display term 2 x B x 0.01 x "
          "%.1f = %.2f codes, the bar floor(zg) + 1 = %d codes" % (part, max(bands), store_band.G_MAX, zg, bar))
def built(s):
    """the session's build frame: its routes verb's result (LAB ROUTES ... (frame N after the declaration) - ok)"""
    with open(os.path.join(wd, s + ".log"), errors="replace") as f:
        m = re.search(r"^LAB ROUTES .*\(frame (\d+) after the declaration\) - ok$", f.read(), re.M)
    return int(m.group(1)) if m else None
try:
    from PIL import Image
except ImportError:
    print("FAIL: PIL is missing"); sys.exit(1)
def img(s, n):
    p = os.path.join(wd, s, "shots", n + ".png")
    return Image.open(p).convert("RGB").tobytes() if os.path.exists(p) else None
def diff(a, b):
    d = [max(abs(a[i] - b[i]), abs(a[i + 1] - b[i + 1]), abs(a[i + 2] - b[i + 2])) for i in range(0, len(a), 3)]
    return sum(1 for v in d if v), max(d), len(d)
def pairs(s1, s2, ks):
    """[(the build's k, s1's shot, s2's shot)]: each session's shots counted from its build (part first), or the hold"""
    if part != "first":
        return [("hold", "hold", "hold")]
    r1, r2 = built(s1), built(s2)
    if r1 is None or r2 is None:
        fails.append("%s / %s: no routes result names the build's frame" % (s1, s2)); return []
    print("(%s) the build: %s at frame %d, %s at frame %d" % (part, s1, r1, s2, r2))
    if r1 != r2:
        fails.append("%s / %s: the builds start on frames %d / %d - the same schedule is the row's premise" % (s1, s2, r1, r2))
        return []
    return [("k%d" % k, "k%d" % (r1 + k - 1), "k%d" % (r2 + k - 1)) for k in ks]
for k, n1, n2 in pairs("sealed1", "sealed2", range(1, 9)):
    a, b = img("sealed1", n1), img("sealed2", n2)
    if a is None or b is None or len(a) != len(b):
        fails.append("the sealed room's %s shots (%s, %s) are missing or differ in size" % (k, n1, n2)); continue
    px, mx, tot = diff(a, b)
    print("(%s) the sealed room, two skies, %s (shots %s / %s): %d of %d px differ, max %d codes (the law: max <= %d; %d "
          "inside it)" % (part, k, n1, n2, px, tot, mx, bar, bar - mx))
    if mx > bar:
        fails.append("(%s) a sealed room's picture under any sky is within the store's band: %s max %d codes > %d"
                     % (part, k, mx, bar))
if part == "first":
    c = pairs("glass1", "glass2", [8])
    a, b = (img("glass1", c[0][1]), img("glass2", c[0][2])) if c else (None, None)
    if a is None or b is None or len(a) != len(b):
        fails.append("the control's k8 shots are missing")
    else:
        px, mx, tot = diff(a, b)
        print("(control) photon-glass (its 1 m opening), two skies, k8: %d of %d px differ, max %d codes (must differ)" % (px, tot, mx))
        if not px: fails.append("(control) the sky change does not reach photon-glass's picture: the lever proves nothing")
for f in fails: print("FAIL:", f)
print("rtreflect.sky_invariant.%s: %s" % (part, "FAIL" if fails else "PASS"))
sys.exit(1 if fails else 0)
PY
