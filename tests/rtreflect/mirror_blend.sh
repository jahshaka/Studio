#!/bin/bash
# rtreflect.mirror_blend (PHOTON-7 stage 6, READ_B F2; RESTORED by PHOTON-7-9A: the hybrid's own blend) — THE MIRROR
# TAKES THE COIN'S EXPECTATION: NO SEAM WHERE THE SCREEN'S TRUST FADES. The reflection's lobe CENTRE ray (a mirror's
# whole sample, every frame) on THE HYBRID (the one shape, the owner's ruling: screen first, then rays) is answered by the
# screen trace where the screen vouches for it and by the ray where it does not; inside the fade (0 < vouch < 1) it
# takes BOTH, vouch x screen + (1 - vouch) x ray (rq_reflect.comp's (1)). The base took a FIXED coin of one half: the
# screen's answer whole where vouch > 1/2, the ray's whole elsewhere - a hard seam wherever the two disagree, that moved
# with the camera.
# THE RAY'S OWN PICTURE R WITH NO MODE (PHOTON-7-9A: the reflection has none): the test arm reflect.screenOff (the lead's
# ruling; latched per frame, set by no product frame) - the hybrid's screen half gives no answer, the ray's hits shaded as
# shipped - SETTLED at the pose, then the arm off and settled (B): the base's Both/Rays pairing. THE CONTROL: R taken twice
# (the arm on, off for 8 frames, on again) agrees within a code on the mirror - a reference that moved between its two
# takes is no reference (a camera cut's frame failed exactly this: spikes/photon-7-9a/mirror_blend/). The world is held (the
# arm gi.freeze 2: no GI cache works, the reflections run live) so nothing but the screen's share moves.
# EVERY SHOT IS A SETTLED PICTURE OF ITS ARM, taken on the engine's published rest (the lab's `rest`: GiStatus::giAtRest),
# never a fixed count of frames after a toggle: the arm is in the reflection's rest key (OgreRayQuery.cpp:8085, :8090-8101),
# so each toggle (and each camera move) restarts the rest, and a texel with a moving history then EASES from that history -
# the previous arm's picture - to its rest mean over 2N rest samples (jah_reflect_rest.glsl:62-85, jahRestAnswer), at least
# one a frame, so 2N rest frames bound it (OgreRayQuery.cpp:10291-10295, reflectRestPastHandOver; N = reflectRestLength of
# the window, 19 here: 38 frames). giAtRest holds only past that hand-over (PhotonGi.cpp:1341-1350): every mirror texel then
# shows its rest mean, a function of the pose and the arm alone - the picture this law is about (a take inside the hand-over
# mixes in the other arm's picture, and the control reads it: 1,149 / 794 / 631 px at 8 frames). THE BOUND: 120 frames a
# take (3x the 38-frame hand-over: the gather's own hand-over, N, runs inside it from the same stop); a rest not reached by
# then is `LAB REFUSED rest`, the row's named FAIL. The freeze holds the world AS IT STANDS (no card decision, capture or
# cascade work runs under it: PhotonGi.cpp:4280-4282, :9610-9614), so the world is primed TO ITS REST before it is frozen
# (`rest 600`: gi.walk_rough's rest came at 172-245 frames after a pose change, labsession.cpp:1040) - else a reader's
# owed work would never be served and no take could rest.
# THE LAW, read on the hybrid (B) against the ray's picture (R) at the same pose: the mirror is deterministic (the centre
# ray, no noise of its own), so the screen's share E = B - R is exactly 0 where the ray answers alone and
# vouch x (screen - ray) inside the fade. Its step between neighbouring pixels is then at most |screen - ray| x the
# fade's slope plus vouch x the step of (screen - ray): the fades are smoothsteps no narrower than a few dozen pixels
# here (the camera reversal's over 0.25..0.85 of the view-ray dot, the arrival's over 0.2, the frame edge's over 12 % of
# it), so a slope under 0.05 a pixel, and |screen - ray| in this room is under 60 codes - a step of under 3 codes from
# the fade. THE BAR: no pair of neighbouring mirror pixels (columns or rows), away from the ray picture's own edges
# (any step over 4 codes in a pixel or 8 across four, within 3 px: a reflected silhouette or material edge, where the
# screen's own same-surface acceptance is a binary
# test by design and the two answers disagree on where the silhouette lies) and 4 px off the mirror box's faces, whose
# E steps from <= 1 code on one side to >= 12 codes on the other - the whole screen-ray difference crossed in one
# pixel, the base's seam. 0 such pairs, at each of three
# poses of a slow pan (the camera 3 m up, 1.2 / 1.5 / 1.8 m to the side, looking down at photon-glass's mirror on the
# far wall: incidence near 28 degrees, where the camera-reversal fade crosses one half inside the mirror).
# THE BASE (the fixed coin, measured on this pan): red - the seam runs across the mirror's lower half at every pose.
# jahlab at 960x540; one session: the prime to the world's rest, then per pose reflect.screenOff on to its rest (R), 8
# frames without, on again to its rest (the control R'), then off to its rest (B).
# usage: mirror_blend.sh <jahlab> <work dir>
set -u
LAB=${1:?jahlab}; WD=${2:?work dir}
[ -n "${DISPLAY:-}" ] || { echo "FAIL: no DISPLAY (the rig's)"; exit 1; }
rm -rf "$WD"; mkdir -p "$WD"
{
    echo 'routes gather reflection store'   # THE ROUTE (URGENT #177): judged on the first frame, the store by the 16th
    echo 'camera 1.5,3.0,1.0,0,0.8,-4'
    echo 'rest 600'
    echo 'arm gi.freeze 2'
    for x in 1.2 1.5 1.8; do
        echo "camera $x,3.0,1.0,0,0.8,-4"
        echo 'arm reflect.screenOff 1'; echo 'rest 120'; echo "shot r$x"
        echo 'arm reflect.screenOff 0'; echo 'frames 8'
        echo 'arm reflect.screenOff 1'; echo 'rest 120'; echo "shot q$x"
        echo 'arm reflect.screenOff 0'
        echo 'rest 120'; echo "shot b$x"
    done
    echo 'quit'
} > "$WD/pan.lab"
sed -i '1i row aaDesktop 0' "$WD/pan.lab"   # the GI's own picture, before the AA (RLH1-S4 ruling 1; U.6's smoothed SMAA at rest is the AA's law, not this row's)
"$LAB" --headless --no-stdin --size 960x540 --data-root "$WD/data" --env photon-glass --script "$WD/pan.lab" \
    > "$WD/pan.log" 2>&1
rc=$?
[ $rc -eq 0 ] || { echo "FAIL: jahlab exited $rc"; grep -E 'LAB (REFUSED|FAILED)|ERROR' "$WD/pan.log" | head; exit 1; }
grep -E '^LAB (REST|END)' "$WD/pan.log"   # the waits the takes took (the prime's, then R, R', B per pose)
python3 -I - "$WD/data/shots" <<'PY'
import math, os, sys
import numpy as np
from PIL import Image
shots = sys.argv[1]
W, H = 960, 540
TY = math.tan(math.radians(22.5)); TX = TY * W / H
fails = []
def lum(name):
    path = os.path.join(shots, name + '.png')
    if not os.path.exists(path):
        fails.append('%s: no shot' % name); return None
    return np.asarray(Image.open(path).convert('RGB')).astype(float) @ np.array([0.2126, 0.7152, 0.0722])
def mirrorMask(eye, tgt):
    # the mirror's front face (x -0.8 .. 0.8, y 0.4 .. 2.4, z -3.97), eroded 6 px: each pixel's ray against its plane
    eye = np.array(eye, float); f = np.array(tgt, float) - eye; f /= np.linalg.norm(f)
    r = np.cross(f, [0, 1, 0]); r /= np.linalg.norm(r); u = np.cross(r, f)
    ys, xs = np.mgrid[0:H, 0:W]
    xn = ((xs + 0.5) / (0.5 * W) - 1.0) * TX; yn = (1.0 - (ys + 0.5) / (0.5 * H)) * TY
    d = f[None, None, :] + r[None, None, :] * xn[..., None] + u[None, None, :] * yn[..., None]
    t = (-3.97 - eye[2]) / d[..., 2]
    P = eye + d * t[..., None]
    m = 0.06
    inside = (P[..., 0] > -0.8 + m) & (P[..., 0] < 0.8 - m) & (P[..., 1] > 0.4 + m) & (P[..., 1] < 2.4 - m)
    return erode(inside, 4)   # ...and 4 px off the box's side faces, which the front plane's test cannot see
def erode(mask, k):
    out = mask.copy()
    for dy in range(-k, k + 1):
        for dx in range(-k, k + 1):
            out &= np.roll(np.roll(mask, dy, 0), dx, 1)
    return out
def dilate(mask, k):
    out = mask.copy()
    for dy in range(-k, k + 1):
        for dx in range(-k, k + 1):
            out |= np.roll(np.roll(mask, dy, 0), dx, 1)
    return out
total = 0
for x in ('1.2', '1.5', '1.8'):
    B, R, Q = lum('b' + x), lum('r' + x), lum('q' + x)
    if B is None or R is None or Q is None: continue
    M = mirrorMask((float(x), 3.0, 1.0), (0.0, 0.8, -4.0))
    # THE CONTROL: R is the ray's alone only if no previous picture reached it - two different ones give one picture
    ctl = int((M & (np.abs(R - Q) > 1.0)).sum())
    print('pose x %s: the two takes of R differ by more than a code on %d of the mirror\'s px (the control: 0)' % (x, ctl))
    if ctl: fails.append('pose x %s: the two takes of R differ on %d mirror px - the reference moved' % (x, ctl))
    E = B - R
    band = int((M & (np.abs(E) > 1.0)).sum())
    # THE RAY PICTURE'S EDGES, 3 px around (a reflected silhouette): there the screen's own same-surface acceptance is
    # a binary test by design - the stochastic texels share it - and the screen and the ray disagree on where the
    # silhouette lies (that disagreement is the screen - ray difference itself), so a step there is not the coin's
    # (a step over 4 codes in one pixel, or over 8 across four: a SOFT edge - the ray answers a reflected material edge
    # from the hit's card, softer than the screen's picture of it)
    edgeR = np.zeros_like(M)
    edgeR[:, :-1] |= np.abs(R[:, 1:] - R[:, :-1]) > 4.0
    edgeR[:-1, :] |= np.abs(R[1:, :] - R[:-1, :]) > 4.0
    edgeR[:, 2:-2] |= np.abs(R[:, 4:] - R[:, :-4]) > 8.0
    edgeR[2:-2, :] |= np.abs(R[4:, :] - R[:-4, :]) > 8.0
    smooth = M & ~dilate(edgeR, 3)
    seams = 0
    for ax in (0, 1):
        a = (slice(None), slice(0, -1)) if ax == 1 else (slice(0, -1), slice(None))
        b = (slice(None), slice(1, None)) if ax == 1 else (slice(1, None), slice(None))
        both = smooth[a] & smooth[b]
        lo = np.minimum(np.abs(E[a]), np.abs(E[b])); hi = np.maximum(np.abs(E[a]), np.abs(E[b]))
        seams += int((both & (lo <= 1.0) & (hi >= 12.0)).sum())
    print('pose x %s: the mirror %d px, %d of them carrying a screen share (|B - R| > 1 code); neighbour pairs whose '
          'screen share steps from <= 1 to >= 12 codes (a seam): %d' % (x, int(M.sum()), band, seams))
    if M.sum() < 20000: fails.append('pose x %s: the mirror covers %d px (< 20000): the fixture moved' % (x, int(M.sum())))
    if band < 500: fails.append('pose x %s: only %d mirror px carry a screen share - the fade is not in view' % (x, band))
    total += seams
if total: fails.append('%d seam pairs: the mirror takes the screen or the ray whole across the fade' % total)
for f in fails: print('FAIL: ' + f)
print('rtreflect.mirror_blend: %s' % ('FAIL' if fails else 'PASS'))
sys.exit(1 if fails else 0)
PY
exit $?
