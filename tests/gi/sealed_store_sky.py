"""sealed_store_sky.py <work dir> - gi.sealed_store_sky's judge (sealed_store_sky.sh says the law).
Reads each session's `voxels <c> halves` files (the lab's: one JSON header line - origin, cell, dims - then per cell, x
fastest, its six half lights then their six direct terms, RGBA float32; half q: axis q % 3, q / 3 == 0 the +a half), joins
the three sessions on the cell, and judges every half of every cell whose centre lies inside the room's interior."""
import array
import json
import os
import sys

wd = sys.argv[1]
HALF = ["+x", "+y", "+z", "-x", "-y", "-z"]
IN_LO, IN_HI = (-4.0, 0.0, -4.0), (4.0, 8.0, 4.0)
REL_MIN, NOISE_X = 0.005, 3.0


def load(session, c):
    with open(os.path.join(wd, session, "c%d.bin" % c), "rb") as f:
        hdr = json.loads(f.readline())
        vals = array.array("f")
        vals.frombytes(f.read())
    w, h, d = hdr["dims"]
    if len(vals) != w * h * d * 48:
        raise SystemExit("FAIL: %s cascade %d: %d floats for dims %s" % (session, c, len(vals), hdr["dims"]))
    return hdr, vals


def radiance(v, t):
    """the half's radiance (luminance of rgb / k); None where it holds no surface"""
    k = v[t + 3]
    if not (k > 0.0):
        return None
    return (0.2126 * v[t] + 0.7152 * v[t + 1] + 0.0722 * v[t + 2]) / k


fails = []
outside_moved = 0
for c in (1, 2, 3):
    h1, a = load("sky1", c)
    hn, n = load("sky1n", c)
    h2, b = load("sky2", c)
    if h1["dims"] != h2["dims"] or h1["dims"] != hn["dims"] or h1["origin"] != h2["origin"] or h1["origin"] != hn["origin"]:
        fails.append("cascade %d: the sessions' cell boxes differ (%s / %s / %s): the join needs one placement"
                     % (c, h1["origin"], hn["origin"], h2["origin"]))
        continue
    w, h, d = h1["dims"]
    o, cell = h1["origin"], h1["cell"]
    inside_halves = moved_in = 0
    worst = []
    for z in range(d):
        for y in range(h):
            for x in range(w):
                centre = (o[0] + (x + 0.5) * cell, o[1] + (y + 0.5) * cell, o[2] + (z + 0.5) * cell)
                inside = all(IN_LO[k] < centre[k] < IN_HI[k] for k in range(3))
                base = ((z * h + y) * w + x) * 48
                for q in range(6):
                    t = base + q * 4
                    l1 = radiance(a, t)
                    if l1 is None:
                        continue
                    l2, ln = radiance(b, t), radiance(n, t)
                    l2 = 0.0 if l2 is None else l2
                    ln = 0.0 if ln is None else ln
                    ref = max(l1, 1e-12)
                    ds, dn = abs(l2 - l1) / ref, abs(ln - l1) / ref
                    moved = ds > max(NOISE_X * dn, REL_MIN)
                    if inside:
                        inside_halves += 1
                        if moved:
                            moved_in += 1
                            worst.append((ds, centre, HALF[q], a[t + 3], l1, l2, dn))
                    elif moved:
                        outside_moved += 1
    worst.sort(key=lambda r: -r[0])
    print("(cascade %d) cell %.4f m: %d halves of cells inside the room, %d move with the sky" % (c, cell, inside_halves,
                                                                                                  moved_in))
    for r in worst[:10]:
        print("  MOVED cascade %d %s half of the cell centred %.3f,%.3f,%.3f: k %.3f, radiance %.5f -> %.5f (%+.1f %%, the "
              "same sky %+.2f %%)" % (c, r[2], r[1][0], r[1][1], r[1][2], r[3], r[4], r[5], 100.0 * r[0], 100.0 * r[6]))
    if moved_in:
        fails.append("cascade %d: %d halves inside the sealed room move with the sky (the first: the %s half at %.3f,%.3f,%.3f, "
                     "%+.1f %%)" % (c, moved_in, worst[0][2], worst[0][1][0], worst[0][1][1], worst[0][1][2],
                                    100.0 * worst[0][0]))
    if not inside_halves:
        fails.append("cascade %d: no half of a cell inside the room was read: the law judged nothing" % c)
print("(control) halves of cells outside the room that move with the sky: %d (must be > 0)" % outside_moved)
if not outside_moved:
    fails.append("(control) no half outside the room moves with the sky: the lever does not reach the store")
for f in fails:
    print("FAIL:", f)
print("gi.sealed_store_sky: %s" % ("FAIL" if fails else "PASS"), flush=True)
sys.exit(1 if fails else 0)
