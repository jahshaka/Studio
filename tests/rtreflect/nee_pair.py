"""rtreflect.nee_pair's analysis (REFLECT-ESTIMATOR-1 stage 0b; nee_pair.sh says the law).
usage: nee_pair.py <work dir>
"""
import glob, json, math, os, sys
import numpy as np
from PIL import Image

wd = sys.argv[1]
data = os.path.join(wd, 'data')
fails = 0
def check(ok, msg):
    global fails
    print(('  ok   ' if ok else '  FAIL ') + msg, flush=True)
    if not ok: fails += 1

# THE STRIPS' MASKS (rough_spec.py's): the geometry dump at the pose - each pixel's world point and its class (2 = rough);
# a strip is its rectangle on the floor, a hair inside its edges
dd = os.path.join(data, 'stillness', 'dump-geo')
base = sorted(glob.glob(os.path.join(dd, 'geo-t*.dist')))[-1][:-5]
gw, gh = map(int, open(base + '.gsize').read().split())
dist = np.fromfile(base + '.dist', dtype=np.float32).reshape(gh, gw)
cams, W, H, fov = {}, None, None, 45.0
for line in open(os.path.join(dd, 'geo-cams.txt')):
    if line.startswith('#'):
        t = line.split('|')[1].split(); W, H, fov = int(t[0]), int(t[1]), float(t[3]); continue
    v = line.split(); cams[int(v[0])] = (np.array(list(map(float, v[1:4]))), np.array(list(map(float, v[4:7]))))
cls = np.fromfile(base + '.cls', dtype=np.uint8).reshape(H, W)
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
rough = cls == 2
strips = []
for i in range(4):
    x0 = -1.2 + 0.6 * i
    strips.append(('strip %.2f' % (0.45 + 0.1 * i),
                   rough & (world[..., 0] > x0 + 0.02) & (world[..., 0] < x0 + 0.57) & (world[..., 1] < 0.05) &
                   (world[..., 2] > -3.5) & (world[..., 2] < 1.5)))

def img(name):
    return np.asarray(Image.open(os.path.join(data, 'shots', name)).convert('RGB')).astype(np.float64)
def status(run):
    for line in open(os.path.join(wd, '%s.log' % run), errors='replace'):
        if line.startswith('LAB STATUS '):
            return json.loads(line[len('LAB STATUS '):]).get('reflect', {})
    return {}
A, B = img('ref-on.png'), img('ref-off.png')
inner = rough & np.roll(rough, 1, 0) & np.roll(rough, -1, 0) & np.roll(rough, 1, 1) & np.roll(rough, -1, 1)
def sePx(R):
    # THE REFERENCE'S OWN NOISE: a pixel's deviation from its four neighbours' mean, SE_px = std(p - mean4) / sqrt(1 + 1/4)
    nb = (np.roll(R, 1, 0) + np.roll(R, -1, 0) + np.roll(R, 1, 1) + np.roll(R, -1, 1)) / 4.0
    return float(np.std((R - nb).mean(axis=2)[inner]) / math.sqrt(1.25))
sA, sB = sePx(A), sePx(B)
print('  the references (4,096 raw samples a texel, 480x270): pixel SE on %.2f / off %.2f codes' % (sA, sB), flush=True)
check(int(rough.sum()) > 2000, 'not vacuous: the rough class covers the strips (%d px)' % int(rough.sum()))
for name, m in strips:
    n = int(m.sum())
    a, b = float(A[m].mean()), float(B[m].mean())
    bar = 4.0 * math.sqrt((sA * sA + sB * sB) / max(n, 1))
    check(n > 300 and abs(a - b) <= bar,
          '%s (%d px): NEE + MIS %.3f against BRDF only %.3f codes, %+.3f within 4 SE %.3f' % (name, n, a, b, a - b, bar))
son, soff = status('on'), status('off')
check(son.get('neeRays', 0) > 0 and son.get('neeHits', 0) > 0,
      'CONTROL: NEE on draws the table\'s emitter and meets it (%s rays, %s hits; %s emitter(s))' %
      (son.get('neeRays'), son.get('neeHits'), son.get('emitters')))
check(soff.get('neeRays', -1) == 0, 'CONTROL: NEE off traces no NEE ray (%s)' % soff.get('neeRays'))
sys.exit(1 if fails else 0)
