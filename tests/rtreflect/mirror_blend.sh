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
# shipped - settled at the pose, then settled with the arm off (B): the base's Both/Rays pairing. THE CONTROL: R taken
# twice (the arm on, off for 8 frames, on again) agrees per mirror pixel within the estimator's own bound (below) - a
# reference that moved between its two takes is no reference (a camera cut's frame failed exactly this:
# spikes/photon-7-9a/mirror_blend/). The world is held (the arm gi.freeze 2: no GI cache works, the reflections run live)
# so nothing but the screen's share moves.
# EVERY TAKE IS A SETTLED PICTURE OF ITS ARM (the settle rebuild, sub-step A: SPECS/team/architect/DECISION-settle-rebuild.md;
# the bar re-stated by the lead's ruling, DECISION `bar`): the arm is in the reflection's rest key, so each toggle (and
# the pose's move) restarts the rest (v := 0), and the shown answer is THE ACCUMULATOR, seeded from the moving history H
# (the previous picture) and folding each rest sample with blend 1 / W(v), W(v) = max( N, 1 + v / 2 ) (jah_reflect_rest.glsl
# jahRestWindow; N the texel's moving count, at most kReflectMaxFrames 12, OgreRayQuery.cpp:289). THE SEED's WEIGHT after
# v rest samples is omega(v) = prod_{j < v} ( 1 - 1 / W(j) ) = ( 1 - 1 / N )^a x a ( a + 1 ) / ( v ( v + 1 ) ), a = 2 ( N - 1 ),
# for v >= a (engine.settle_window_law proves the forgetting); its worst over N <= 12 is N = 12: omega(39) 0.048,
# omega(95) 0.0082, omega(134) 0.0041. THE BOUND: the mirror is the centre ray, deterministic with the world held (no
# noise of its own: the samples' SE term is 0), so a take differs from the integral R_inf only by omega(v) x (H - R_inf);
# the two takes are seeded from different pictures (R after the pose's move or the B frames, R' after 8 frames of B), each
# within |screen - ray| < 60 codes of R_inf in this room (THE LAW's paragraph below), so |R - R'| <= omega(v) x 120 codes.
# A factor of 2 for the display curve (the seed's step is folded in the denoiser space, read in display codes - the curve's
# slope at the take may exceed its mean over the step) asks omega(v) x 120 <= 0.5 code: v >= 134 rest samples (the worst N).
# A converging texel takes at least one rest sample a frame and none stops before kReflectStopSamples = 300 samples, so
# each take waits on the PUBLISHED count `until reflect.restFrames >= 134`, bounded at 200 frames - never a fixed frame
# count, and never `rest`: giAtRest also waits on the gather's rest, which gi.freeze 2 holds at 0 (PhotonGi.cpp:1351). The
# control's bar per mirror pixel is then that bound (<= 0.5 code) floored at max( one display code, 1 % of the take's
# value ): |R - R'| <= max( 1, 0.01 x max( R, R' ) ) codes (the 1 % the settle law's relative floor, the design's law 5).
# (At the old 2N + 1 = 39 rest frames the seed still weighs 0.048: 4-6 mirror px of ~34,000 read over a code.)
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
# jahlab at 960x540; one session: a 60-frame prime, then per pose
# the reflection's settle under reflect.screenOff (R), 8 frames without, the settle under it again (the control R'),
# then the settle without (B).
# ONE SESSION, A VERDICT PER LAW (TEST-COST-1 B2; tests/support/session.sh): the jahlab session and the measure of its
# shots (no verdict of their own: the verdicts' shared product), then
#   routes    the declared routes {gather reflection store} judged ok by the lab (LAW routes_frame: the frame they matched)
#   control   R and R' agree per mirror pixel within max( one code, 1 % ) at every pose (LAW control_px: the mirror px apart, total; 0)
#   mirror    the mirror covers >= 20000 px at every pose - the fixture in view (LAW mirror_px_min)
#   share     >= 500 mirror px carry a screen share (|B - R| > 1 code) at every pose - the fade in view (LAW share_px_min)
#   seam      THE LAW (LAW seam_pairs: the seam pairs, total over the three poses; 0) - NOT RUN behind control, mirror or
#             share (a moved reference, a fixture out of view or no fade in view proves no absence of a seam)
# control, mirror and share are NOT RUN behind routes (a failed declaration ends the lab's run: no takes).
# usage: mirror_blend.sh <jahlab> <work dir>
set -u
LAB=${1:?jahlab}; WD=${2:?work dir}
[ -n "${DISPLAY:-}" ] || { echo "FAIL: no DISPLAY (the rig's)"; exit 1; }
rm -rf "$WD"; mkdir -p "$WD"
SETTLED='until reflect.restFrames >= 134 200'   # the seed's weight under half a code (the derivation above)
{
    echo 'routes gather reflection store'   # THE ROUTE (URGENT #177): judged on the first frame, the store by the 16th
    echo 'camera 1.5,3.0,1.0,0,0.8,-4'
    echo 'frames 60'
    echo 'arm gi.freeze 2'
    for x in 1.2 1.5 1.8; do
        echo "camera $x,3.0,1.0,0,0.8,-4"
        echo 'arm reflect.screenOff 1'; echo "$SETTLED"; echo "shot r$x"
        echo 'arm reflect.screenOff 0'; echo 'frames 8'
        echo 'arm reflect.screenOff 1'; echo "$SETTLED"; echo "shot q$x"
        echo 'arm reflect.screenOff 0'
        echo "$SETTLED"; echo "shot b$x"
    done
    echo 'quit'
} > "$WD/pan.lab"
sed -i '1i row aaDesktop 0' "$WD/pan.lab"   # the GI's own picture, before the AA (RLH1-S4 ruling 1; U.6's smoothed SMAA at rest is the AA's law, not this row's)
"$LAB" --headless --no-stdin --size 960x540 --data-root "$WD/data" --env photon-glass --script "$WD/pan.lab" \
    > "$WD/pan.log" 2>&1
LABRC=$?
# THE MEASURE (the verdicts' shared product): per pose the control, the mirror, the screen share and the seam pairs, into
# measure.json; a missing shot is listed there, never judged here
python3 -I - "$WD/data/shots" "$WD/measure.json" <<'PY'
import json, math, os, sys
import numpy as np
from PIL import Image
shots, out = sys.argv[1], sys.argv[2]
W, H = 960, 540
TY = math.tan(math.radians(22.5)); TX = TY * W / H
missing = []
def lum(name):
    path = os.path.join(shots, name + '.png')
    if not os.path.exists(path):
        missing.append(name); return None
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
poses = []
for x in ('1.2', '1.5', '1.8'):
    B, R, Q = lum('b' + x), lum('r' + x), lum('q' + x)
    if B is None or R is None or Q is None: continue
    M = mirrorMask((float(x), 3.0, 1.0), (0.0, 0.8, -4.0))
    # THE CONTROL: R is the ray's alone only if no previous picture reached it - two different ones give one picture,
    # within the accumulator's seed bound (<= 0.5 code at the wait) floored at max( one code, 1 % of the value )
    ctl = int((M & (np.abs(R - Q) > np.maximum(1.0, 0.01 * np.maximum(R, Q)))).sum())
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
    seams, where = 0, []
    for ax in (0, 1):
        a = (slice(None), slice(0, -1)) if ax == 1 else (slice(0, -1), slice(None))
        b = (slice(None), slice(1, None)) if ax == 1 else (slice(1, None), slice(None))
        both = smooth[a] & smooth[b]
        lo = np.minimum(np.abs(E[a]), np.abs(E[b])); hi = np.maximum(np.abs(E[a]), np.abs(E[b]))
        pair = both & (lo <= 1.0) & (hi >= 12.0)
        seams += int(pair.sum())
        for py, px in np.argwhere(pair)[:8]:
            qy, qx = (py, px + 1) if ax == 1 else (py + 1, px)
            where.append('(%d,%d) E %.0f | (%d,%d) E %.0f' % (px, py, E[py, px], qx, qy, E[qy, qx]))
    poses.append({'x': x, 'control': ctl, 'mirror': int(M.sum()), 'share': band, 'seams': seams, 'where': where})
with open(out, 'w') as f:
    json.dump({'poses': poses, 'missing': missing}, f)
PY
judge() {   # <verdict>: its law, from the lab's log (routes) or measure.json (the others) - its LAW line, a FAIL line per breach
    python3 -I - "$1" "$WD/pan.log" "$WD/measure.json" "$LABRC" <<'PY'
import json, os, re, sys
v, log, meas, labrc = sys.argv[1], sys.argv[2], sys.argv[3], int(sys.argv[4])
text = open(log, errors='replace').read() if os.path.exists(log) else ''
lab = [l for l in text.splitlines() if re.search(r'LAB (REFUSED|FAILED)|ERROR', l)][:10]
if v == 'routes':
    m = re.search(r'^LAB ROUTES declared .* \(frame (\d+) after the declaration\) - ok$', text, re.M)
    if not m:
        print('FAIL: the declared routes were never judged ok (jahlab exited %d)' % labrc)
        for l in lab: print('  ' + l)
        sys.exit(1)
    print(m.group(0))
    print('LAW routes_frame %s frames' % m.group(1))
    sys.exit(0)
if labrc != 0:
    print('FAIL: jahlab exited %d - the session has no settled takes' % labrc)
    for l in lab: print('  ' + l)
    sys.exit(1)
try:
    M = json.load(open(meas))
except (OSError, ValueError) as e:
    print('FAIL: no measure of the shots (%s)' % e); sys.exit(1)
if M['missing']:
    print('FAIL: no shot %s' % ', '.join(M['missing'])); sys.exit(1)
P = M['poses']
fails = []
if v == 'control':
    for p in P:
        print("pose x %s: the two takes of R differ by more than max( one code, 1 %% ) on %d of the mirror's px (the control: 0)"
              % (p['x'], p['control']))
        if p['control']: fails.append('pose x %s: the two takes of R differ on %d mirror px - the reference moved'
                                      % (p['x'], p['control']))
    print('LAW control_px %d px <= 0' % sum(p['control'] for p in P))
elif v == 'mirror':
    for p in P:
        print('pose x %s: the mirror covers %d px' % (p['x'], p['mirror']))
        if p['mirror'] < 20000: fails.append('pose x %s: the mirror covers %d px (< 20000): the fixture moved'
                                             % (p['x'], p['mirror']))
    print('LAW mirror_px_min %d px >= 20000' % min(p['mirror'] for p in P))
elif v == 'share':
    for p in P:
        print('pose x %s: %d mirror px carry a screen share (|B - R| > 1 code)' % (p['x'], p['share']))
        if p['share'] < 500: fails.append('pose x %s: only %d mirror px carry a screen share - the fade is not in view'
                                          % (p['x'], p['share']))
    print('LAW share_px_min %d px >= 500' % min(p['share'] for p in P))
elif v == 'seam':
    for p in P:
        print('pose x %s: neighbour pairs whose screen share steps from <= 1 to >= 12 codes (a seam): %d%s'
              % (p['x'], p['seams'], ''.join('\n    ' + w for w in p['where'])))
    total = sum(p['seams'] for p in P)
    print('LAW seam_pairs %d pairs <= 0' % total)
    if total: fails.append('%d seam pairs: the mirror takes the screen or the ray whole across the fade' % total)
else:
    fails.append("judge: no verdict '%s'" % v)
for f in fails: print('FAIL: ' + f)
sys.exit(1 if fails else 0)
PY
}
. "$(dirname "$0")/../support/session.sh" rtreflect.mirror_blend
verdict_run routes judge routes
for v in control mirror share; do verdict_needs $v routes && verdict_run $v judge $v; done
verdict_needs seam control mirror share && verdict_run seam judge seam
session_end
