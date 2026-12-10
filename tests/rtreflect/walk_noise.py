"""rtreflect.walk_world's measures (PHOTON-7 stage 6; re-stated by TESTS-TRUE): THE LAW is the SEED-TWINS law below
(twin_frame: per pixel, at each walk frame, walk A (seed 0) against walk B (seed 7919) within their own published
standard errors), for the glossy and the mirror classes. PRINTED AS INFORMATION (no bar): per pair of a walk's frames,
per pixel, walk_m1.py's residual - this frame against the previous one reprojected through the gather's distance and the
two cameras, max channel - of A and B against the fully frozen walk's: rA = res(A) - res(frozen), rB = res(B) -
res(frozen); the NOISE MAP (rA - rB) / sqrt 2 and whole M1 (rA), each the mean over the pairs (M1's convention).
usage: walk_noise.py <dump root> <walk A> <walk B> <frozen>   (prints the measures; exit 1 on a missing dump)"""
import json
import math
import os
import sys

import numpy as np

root, A, B, F = sys.argv[1:5]
CLASSES = {'glossy': 3, 'mirror': 4}


def d(name):
    return os.path.join(root, 'dump-' + name)


cams, W, H, fov = {}, None, None, 45.0
cam_path = os.path.join(d(A), A + '-cams.txt')
if not os.path.exists(cam_path):
    print('FAIL: no camera list %s' % cam_path)
    sys.exit(1)
for line in open(cam_path):
    if line.startswith('#'):
        t = line.split('|')[1].split()
        W, H, fov = int(t[0]), int(t[1]), float(t[3])
        continue
    v = line.split()
    cams[int(v[0])] = (np.array(list(map(float, v[1:4]))), np.array(list(map(float, v[4:7]))))


def rgb(name, i):
    p = os.path.join(d(name), '%s-t%03d.rgb' % (name, i))
    return np.fromfile(p, dtype=np.uint8).reshape(H, W, 3).astype(np.float32) if os.path.exists(p) else None


def basis(e, t):
    f = t - e
    f = f / np.linalg.norm(f)
    r = np.cross(f, [0.0, 1.0, 0.0])
    r = r / np.linalg.norm(r)
    return f.astype(np.float32), r.astype(np.float32), np.cross(r, f).astype(np.float32)


tanY = math.tan(math.radians(fov) / 2.0)
tanX = tanY * W / H
ys, xs = np.mgrid[0:H, 0:W].astype(np.float32)
un = ((2.0 * (xs + 0.5) / W - 1.0) * tanX).astype(np.float32)
vn = ((1.0 - 2.0 * (ys + 0.5) / H) * tanY).astype(np.float32)
acc = {n: {'np99': [], 'nover': [], 'ap99': [], 'aover': []} for n in CLASSES}
pairs = 0
for i in sorted(cams):
    if i == 0 or (i - 1) not in cams:
        continue
    base = os.path.join(d(A), '%s-t%03d' % (A, i))
    gw, gh = map(int, open(base + '.gsize').read().split())
    dist = np.fromfile(base + '.dist', dtype=np.float32).reshape(gh, gw)
    flg = np.fromfile(base + '.flg', dtype=np.uint8).reshape(gh, gw)
    if (gw, gh) != (W, H):
        yy = np.arange(H) * gh // H
        xx = np.arange(W) * gw // W
        dist = dist[yy][:, xx]
        flg = flg[yy][:, xx]
    cls = np.fromfile(base + '.cls', dtype=np.uint8).reshape(H, W)
    want = (flg & 1).astype(bool) & (dist > 0) & np.isin(cls, list(CLASSES.values()))
    sel = np.nonzero(want)   # (only the judged classes' pixels are reprojected)
    e, t = cams[i]
    f, r, u = basis(e, t)
    e0, t0 = cams[i - 1]
    f0, r0, u0 = basis(e0, t0)
    dirs = f[None, :] + r[None, :] * un[sel][:, None] + u[None, :] * vn[sel][:, None]
    rel = dirs * dist[sel][:, None] + (e - e0).astype(np.float32)[None, :]
    z = rel @ f0
    with np.errstate(divide='ignore', invalid='ignore'):
        px = ((rel @ r0) / (z * tanX) + 1.0) * 0.5 * W - 0.5
        py = (1.0 - (rel @ u0) / (z * tanY)) * 0.5 * H - 0.5
    ok = (z > 1e-3) & (px >= 0) & (py >= 0) & (px <= W - 1.001) & (py <= H - 1.001)
    x0 = np.clip(np.floor(np.nan_to_num(px)), 0, W - 2).astype(np.int32)
    y0 = np.clip(np.floor(np.nan_to_num(py)), 0, H - 2).astype(np.int32)
    fx = np.clip(np.nan_to_num(px) - x0, 0, 1)[:, None].astype(np.float32)
    fy = np.clip(np.nan_to_num(py) - y0, 0, 1)[:, None].astype(np.float32)

    def res(name):
        a, b = rgb(name, i - 1), rgb(name, i)
        if a is None or b is None:
            print('FAIL: walk %s has no dump at frames %d/%d' % (name, i - 1, i))
            sys.exit(1)
        s = (a[y0, x0] * (1 - fx) * (1 - fy) + a[y0, x0 + 1] * fx * (1 - fy) + a[y0 + 1, x0] * (1 - fx) * fy +
             a[y0 + 1, x0 + 1] * fx * fy)
        return np.abs(b[sel] - s).max(axis=1)

    rf = res(F)
    rA = res(A) - rf
    rB = res(B) - rf
    pairs += 1
    for n, k in CLASSES.items():
        m = ok & (cls[sel] == k)
        if not m.any():
            continue
        nz = (rA - rB)[m] / math.sqrt(2.0)
        acc[n]['np99'].append(float(np.percentile(nz, 99)))
        acc[n]['nover'].append(float((nz > 1.0).mean()))
        acc[n]['ap99'].append(float(np.percentile(rA[m], 99)))
        acc[n]['aover'].append(float((rA[m] > 1.0).mean()))
out = {'pairs': pairs}
for n in CLASSES:
    if not acc[n]['np99']:
        continue
    out[n] = {'noise_p99': float(np.mean(acc[n]['np99'])), 'noise_over1': float(np.mean(acc[n]['nover'])),
              'm1_p99': float(np.mean(acc[n]['ap99'])), 'm1_over1': float(np.mean(acc[n]['aover']))}


# THE SEED-TWINS LAW (TESTS-TRUE; the audit spikes/photon-audit/5-tests.md section 6, CODING_RULES § 5 "AN UNREALISTIC
# TEST IS CHANGED"): at each walk frame the two walks stand at the same pose in the same held world and differ only by the
# lobe draw's seed, so per pixel A and B are two INDEPENDENT estimates of one radiance, each with the standard error the
# engine PUBLISHES for its moving mean (the door's .rse, RayQueryStatus::reflectHistorySe, display codes - the lag law's
# SE_walk, rtreflect/lag_law.sh:10-15). A - B then has the SD sqrt(SE_A^2 + SE_B^2) and the law per pixel is
#     |A - B| <= 3 sqrt(SE_A^2 + SE_B^2) + 1
# (the +1 the two 8-bit pictures' rounding: |round(a) - round(b)| <= |a - b| + 1); an honest pair breaks it on ~0.27 % of
# the pixels by chance (the two-sided 3-sigma tail), so THE BAR is a breaking share <= 1 % of the class's pixels at each
# walk frame. A twin whose estimate is BIASED (its expectation not the other's) breaks it wherever the bias passes its
# noise. The old "share over one code <= 1 %" asked a ~12-sample moving estimate to carry no noise: deleted.
def twin_frame(i):
    """(per class: (pixels, breaking, median SE, p90 SE, worst |A - B|)) at walk frame i, or a FAIL string"""
    a, b = rgb(A, i), rgb(B, i)
    base_a, base_b = os.path.join(d(A), '%s-t%03d' % (A, i)), os.path.join(d(B), '%s-t%03d' % (B, i))
    for p in (base_a + '.cls', base_a + '.rse', base_a + '.rsize', base_b + '.rse', base_b + '.rsize'):
        if not os.path.exists(p):
            return 'walk frame %d: no %s' % (i, os.path.basename(p))
    if a is None or b is None:
        return 'walk frame %d: no picture' % i
    for p in (base_a, base_b):
        if open(p + '.rsize').read().split() != [str(W), str(H)]:
            return 'walk frame %d: the trace grid %s is not the picture\'s %dx%d' % (i, open(p + '.rsize').read().strip(), W, H)
    cls = np.fromfile(base_a + '.cls', dtype=np.uint8).reshape(H, W)
    sa = np.fromfile(base_a + '.rse', dtype=np.float32).reshape(H, W).astype(np.float64)
    sb = np.fromfile(base_b + '.rse', dtype=np.float32).reshape(H, W).astype(np.float64)
    diff = np.abs(a - b).max(axis=2)
    bound = 3.0 * np.sqrt(sa * sa + sb * sb) + 1.0
    res = {}
    for n, k in CLASSES.items():
        m = cls == k
        if not m.any():
            continue
        s = np.sqrt(0.5 * (sa * sa + sb * sb))[m]
        res[n] = (int(m.sum()), int((m & (diff > bound)).sum()), float(np.median(s)), float(np.percentile(s, 90)),
                  float(diff[m].max()))
    return res


twins = {n: [] for n in CLASSES}
for i in sorted(cams):
    r = twin_frame(i)
    if isinstance(r, str):
        out['twins_fail'] = r
        break
    for n, v in r.items():
        twins[n].append([i] + list(v))
for n in CLASSES:
    if twins[n]:
        out.setdefault(n, {})['twins'] = twins[n]   # [frame, px, breaking, SE median, SE p90, max |A - B|] a walk frame
print(json.dumps(out))
