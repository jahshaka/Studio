#!/usr/bin/env python3
"""gi.card_edge_furnace's script and judge (card_edge_furnace.sh says the scene, the law and the controls).

  card_edge_furnace.py script        the lab script on stdout
  card_edge_furnace.py judge <log>   the verdict from the lab's LAB CARDAT lines; the last line `<row>: PASSED` or
                                     `<row>: FAILED (<n>)`, exit 1 on a failure
"""
import re
import sys

ROW = "gi.card_edge_furnace"
TEXEL = 1.0 / 64.0                      # the floor's card texel (a 4 m face: two 128-texel pages a side)
EDGE_X = -2.0 + 19.8 / 64.0             # wall-x0's inner face (photon_room.cpp kFurnaceEdgeX): a 0.2-texel sliver open
EDGE_Z = -2.0 + 19.4 / 64.0             # wall-z0's (kFurnaceEdgeZ): 0.6 of the texel open
# the distances from each edge (the brief's: 1 mm, 5 mm, 1, 1.5, 3 and 10 texels)
DIST = [("1mm", 0.001), ("5mm", 0.005), ("1tx", TEXEL), ("1.5tx", 1.5 * TEXEL), ("3tx", 3.0 * TEXEL),
        ("10tx", 10.0 * TEXEL)]
LINE_AT = -0.5                          # each line's other coordinate: off the pages' seam (0) and the other edges
EMITTER = (-0.5, 1.7, EDGE_Z)           # wall-z0's inner face: the emitters' E
CODE = 0.01                             # one code: 1 % of the value (jah_card_view.glsl jahCardMoveReport)
# THE CLOSED FORM, never the engine's own numbers: the emitters' E is 1 (photon_room.cpp buildFurnace: pureEmitter(1)), the
# floor's rho its material's sRGB code 188 by core/color.h's decode, ((188 / 255 + 0.055) / 1.055)^2.4 = 0.502886, so rho E = 0.502886.
E_LAW = 1.0
RHO_E_LAW = ((188.0 / 255.0 + 0.055) / 1.055) ** 2.4 * E_LAW
REST_CAP = 600                          # the settle's bound (frames)


def points():
    out = []
    for name, d in DIST:
        out.append(("x-edge " + name, (EDGE_X + d, 0.0, LINE_AT), (0, 1, 0)))
    for name, d in DIST:
        out.append(("z-edge " + name, (LINE_AT, 0.0, EDGE_Z + d), (0, 1, 0)))
    return out


def fmt(v):
    return ",".join("%.6f" % c for c in v)


def script():
    lines = ["arm cards.force 1", "envcam 0", "rest %d" % REST_CAP]
    lines.append("cardat %s 0,0,1" % fmt(EMITTER))
    for _, p, n in points():
        lines.append("cardat %s %s" % (fmt(p), fmt(n)))
    lines.append("quit")
    print("\n".join(lines))
    return 0


CARDAT = re.compile(r"^LAB CARDAT card (-?\d+) texel \((\d+), (\d+)\) point \(([-\d.]+) ([-\d.]+) ([-\d.]+)\).*"
                    r"stored: radiance ([-\d.einf]+) .*\| open f ([-\d.]+), albedo ([-\d.]+)\s*$")


def judge(log):
    reads = []
    rest = None
    with open(log, encoding="utf-8", errors="replace") as f:
        for line in f:
            m = CARDAT.match(line)
            if m:
                reads.append((int(m.group(2)), int(m.group(3)), float(m.group(7)), float(m.group(8)),
                              float(m.group(9))))
            elif line.startswith("LAB REST"):
                rest = line.strip()
    pts = points()
    fails = 0
    if len(reads) != len(pts) + 1:
        print("  FAIL %d LAB CARDAT lines, %d expected" % (len(reads), len(pts) + 1))
        print("%s: FAILED (1)" % ROW, flush=True)
        return 1
    print("  %s" % (rest or "LAB REST: none printed"))
    E = reads[0][2]
    print("  the emitter (wall-z0's inner face): E %.6f against the closed form %.6f" % (E, E_LAW))
    if abs(E - E_LAW) > CODE * E_LAW:
        fails += 1
        print("  FAIL the emitters' E is off the closed form by more than one code")
    print("  the floor's rho E by the closed form: %.6f (each hit's rho E within one code of it)" % RHO_E_LAW)
    partial = 0
    interior = 0
    for (name, p, _), (tx, ty, L, fo, rho) in zip(pts, reads[1:]):
        law = rho * E
        dev = (L - law) / law if law > 0.0 else float("inf")
        ok = abs(L - law) <= CODE * law and abs(law - RHO_E_LAW) <= CODE * RHO_E_LAW
        partial += 1 if fo < 1.0 else 0
        if name.endswith("10tx"):
            interior += 1 if ok else 0
        fails += 0 if ok else 1
        print("  %s %-14s at (%.5f, %.5f) texel (%u, %u) f %.4f: radiance %.6f against rho E %.6f (rho %.6f) %+.3f %%"
              % ("ok  " if ok else "FAIL", name, p[0], p[2], tx, ty, fo, L, law, rho, 100.0 * dev))
    print("  CONTROL: %d hit(s) in a texel whose open fraction is under 1 (must be above 0)" % partial)
    print("  CONTROL: %d of 2 ten-texel hits at the law (the interior; must be 2)" % interior)
    if partial == 0:
        fails += 1
        print("  FAIL no hit in a straddling texel: the row tests no edge")
    if interior != 2:
        fails += 1
        print("  FAIL the interior is off: another defect")
    print(("%s: PASSED" % ROW) if fails == 0 else ("%s: FAILED (%d)" % (ROW, fails)), flush=True)
    return 0 if fails == 0 else 1


if __name__ == "__main__":
    if len(sys.argv) >= 2 and sys.argv[1] == "script":
        sys.exit(script())
    if len(sys.argv) >= 3 and sys.argv[1] == "judge":
        sys.exit(judge(sys.argv[2]))
    print(__doc__)
    sys.exit(64)
