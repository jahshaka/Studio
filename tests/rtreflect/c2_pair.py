"""rtreflect.c2_pair's analysis (REFLECT-ESTIMATOR-1 stage 0c; c2_pair.sh says the laws).
usage: c2_pair.py <work dir>
"""
import glob, json, math, os, re, sys
import numpy as np
from PIL import Image

wd = sys.argv[1]
data = os.path.join(wd, 'data')
fails = 0
def check(ok, msg):
    global fails
    print(('  ok   ' if ok else '  FAIL ') + msg, flush=True)
    if not ok: fails += 1
def reflect(run):
    for line in open(os.path.join(wd, '%s.log' % run), errors='replace'):
        if line.startswith('LAB STATUS '):
            return json.loads(line[len('LAB STATUS '):]).get('reflect', {})
    return {}

# (p) THE PORTALS: the opening's centre (x 0, y 4, the +Z wall's middle z 4.15) inside a published portal's sphere
OPEN = np.array([0.0, 4.0, 4.15])
glass, sealed = reflect('on'), reflect('sealed')
table = glass.get('portalTable', [])
holds = [p for p in table if np.linalg.norm(np.array(p[:3]) - OPEN) <= p[3]]
check(glass.get('portals', 0) >= 1 and len(holds) >= 1,
      '(p) photon-glass publishes a portal holding the opening\'s centre (%s portal(s): %s)' % (glass.get('portals'), table))
check(sealed.get('portals', -1) == 0, '(p) photon-sealed publishes no portal (%s)' % sealed.get('portals'))

# (c) THE PAIR over THE PANE SEEN IN THE MIRROR: the mirror's pixels (the geometry dump's class 4) whose mirror point lies
# under 1.2 m and right of x 0.3 - their centre rays fall to the floor on the roughened pane's side (x > 0.2), where C2
# runs at the pane hit (rough_spec.py's reconstruction of a pixel's world point from the dump)
dd = os.path.join(data, 'stillness', 'dump-geo')
base = sorted(glob.glob(os.path.join(dd, 'geo-t*.dist')))[-1][:-5]
gw, gh = map(int, open(base + '.gsize').read().split())
dist = np.fromfile(base + '.dist', dtype=np.float32).reshape(gh, gw)
cams, W, H, fov = {}, None, None, 45.0
for line in open(os.path.join(dd, 'geo-cams.txt')):
    if line.startswith('#'):
        t = line.split('|')[1].split(); W, H, fov = int(t[0]), int(t[1]), float(t[3]); continue
    v = line.split(); cams[int(v[0])] = (np.array(list(map(float, v[1:4]))), np.array(list(map(float, v[4:7]))))
if (gw, gh) != (W, H):
    yy = np.arange(H) * gh // H; xx = np.arange(W) * gw // W
    dist = dist[yy][:, xx]
e, t = cams[sorted(cams)[-1]]
f = (t - e) / np.linalg.norm(t - e)
r = np.cross(f, [0.0, 1.0, 0.0]); r /= np.linalg.norm(r)
u = np.cross(r, f)
tanY = math.tan(math.radians(fov) / 2.0); tanX = tanY * W / H
ys, xs = np.mgrid[0:H, 0:W].astype(np.float64)
un = (2.0 * (xs + 0.5) / W - 1.0) * tanX; vn = (1.0 - 2.0 * (ys + 0.5) / H) * tanY
world = e[None, None, :] + (f[None, None, :] + r[None, None, :] * un[..., None] + u[None, None, :] * vn[..., None]) * dist[..., None]
mirror = ((np.fromfile(base + '.cls', dtype=np.uint8).reshape(H, W) == 4) & (world[..., 1] < 1.2) &
          (np.abs(world[..., 0]) > 0.3))
def img(name):
    return np.asarray(Image.open(os.path.join(data, 'shots', name)).convert('RGB')).astype(np.float64)
A, B = img('ref-on.png'), img('ref-off.png')
inner = mirror & np.roll(mirror, 1, 0) & np.roll(mirror, -1, 0) & np.roll(mirror, 1, 1) & np.roll(mirror, -1, 1)
def sePx(R):
    nb = (np.roll(R, 1, 0) + np.roll(R, -1, 0) + np.roll(R, 1, 1) + np.roll(R, -1, 1)) / 4.0
    return float(np.std((R - nb).mean(axis=2)[inner]) / math.sqrt(1.25))
n = int(inner.sum())
sA, sB = sePx(A), sePx(B)
a, b = float(A[inner].mean()), float(B[inner].mean())
bar = 4.0 * math.sqrt((sA * sA + sB * sB) / max(n, 1))
print('  the references (4,096 raw samples a texel): pixel SE picks %.2f / BRDF alone %.2f codes' % (sA, sB), flush=True)
check(n > 500 and abs(a - b) <= bar,
      '(c) the pane in the mirror (%d px): C2 with its picks %.3f against its BRDF draw alone %.3f codes, %+.3f within 4 SE %.3f' %
      (n, a, b, a - b, bar))

# CONTROL: C2's portal part at the pick (the c2hit field's portal.r)
parts = []
for line in open(os.path.join(data, 'pick.txt')):
    m = re.search(r' c2hit (-?\d+) ([-\d.e]+) ([-\d.e]+) ([-\d.e]+)', line)
    if m: parts.append(float(m.group(4)))
check(any(p > 0.0 for p in parts), 'CONTROL: C2\'s portal part at the pick > 0 in some frame (%s)' %
      ', '.join('%.5f' % p for p in parts))
sys.exit(1 if fails else 0)
