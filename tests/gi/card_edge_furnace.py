#!/usr/bin/env python3
"""gi.card_edge_furnace's script and judge (card_edge_furnace.sh says the scene, the law and the controls).

  card_edge_furnace.py script                the lab script on stdout
  card_edge_furnace.py judge <log> <cards>   the verdict from the lab's LAB CARDAT lines and the floor's LAB TEXEL
                                             lines (the `cards` file); the last line `<row>: PASSED` or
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
# THE SEALED CASE (the card-edge decision's addendum 2): every texel of the floor's top face (256 x 256: the face 4 m,
# a texel 1/64 m) holds rho E or nothing. The walls cover the floor's rim; a texel with OPEN surface is one whose span
# meets the room's inside, x and z both in (EDGE, -EDGE): texels floor(19.8) = 19 .. 255 - 19 = 236 on x, floor(19.4) =
# 19 .. 236 on z, 218 x 218. Each of them has an open part of at least 0.2 texel (the x sliver), over the sample
# point's 1/16-texel inset, so its f > 0 and it reads rho E; every other texel is wholly under a wall (f 0) and reads 0.
# The sky outside is radiance 4 (photon_room.cpp buildFurnace): a texel lit from outside reads up to 4 rho, neither.
FACE_TEXELS = 256
FLOOR_FACE = "+y"
OPEN_X = FACE_TEXELS - 2 * int((EDGE_X + 2.0) / TEXEL)
OPEN_Z = FACE_TEXELS - 2 * int((EDGE_Z + 2.0) / TEXEL)
CARDS_FILE = "floor-cards.txt"          # the `cards` verb's file (the data root's), the floor's every texel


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
    lines.append("cards %s floor" % CARDS_FILE)
    lines.append("quit")
    print("\n".join(lines))
    return 0


CARDAT = re.compile(r"^LAB CARDAT card (-?\d+) texel \((\d+), (\d+)\) point \(([-\d.]+) ([-\d.]+) ([-\d.]+)\).*"
                    r"stored: radiance ([-\d.einf]+) .*\| open f ([-\d.]+), albedo ([-\d.]+)\s*$")


def judge_sealed(cards):
    """the sealed case: the floor's top face, texel by texel - rho E within a code (open) or 0 within a code (covered),
    the open count the geometry's; the number of failures"""
    lit = dark = 0
    other = []
    try:
        f = open(cards, encoding="utf-8", errors="replace")
    except OSError:
        print("  FAIL no `cards` file %s" % cards)
        return 1
    with f:
        for line in f:
            w = line.split()
            if len(w) != 9 or w[0] != "LAB" or w[1] != "TEXEL" or w[2] != FLOOR_FACE:
                continue
            rgb = [float(v) for v in w[6:9]]
            if all(abs(v - RHO_E_LAW) <= CODE * RHO_E_LAW for v in rgb):
                lit += 1
            elif all(abs(v) <= CODE * RHO_E_LAW for v in rgb):
                dark += 1
            else:
                other.append((max(rgb), int(w[3]), int(w[4]), int(w[5])))
    total = lit + dark + len(other)
    want_lit = OPEN_X * OPEN_Z
    print("  SEALED: the floor's %s face %d texels (%d expected): %d at rho E (%d expected: %d x %d open), %d at 0 "
          "(%d expected), %d neither" % (FLOOR_FACE, total, FACE_TEXELS * FACE_TEXELS, lit, want_lit, OPEN_X, OPEN_Z,
                                         dark, FACE_TEXELS * FACE_TEXELS - want_lit, len(other)))
    fails = 0
    if total != FACE_TEXELS * FACE_TEXELS:
        fails += 1
        print("  FAIL the floor's top face is not read whole")
    if other:
        fails += 1
        other.sort(reverse=True)
        print("  FAIL %d texel(s) hold neither rho E nor 0; the brightest %s (card, x, y): %.6f = %.3f rho E"
              % (len(other), other[0][1:], other[0][0], other[0][0] / RHO_E_LAW))
    if lit != want_lit:
        fails += 1
        print("  FAIL %d texels at rho E, the geometry's open texels %d" % (lit, want_lit))
    return fails


def judge(log, cards):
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
        dev = (L - RHO_E_LAW) / RHO_E_LAW
        ok = abs(L - RHO_E_LAW) <= CODE * RHO_E_LAW
        partial += 1 if fo < 1.0 else 0
        if name.endswith("10tx"):
            interior += 1 if ok else 0
        fails += 0 if ok else 1
        print("  %s %-14s at (%.5f, %.5f) texel (%u, %u) f %.4f: radiance %.6f against rho E %.6f (its rho %.6f) %+.3f %%"
              % ("ok  " if ok else "FAIL", name, p[0], p[2], tx, ty, fo, L, RHO_E_LAW, rho, 100.0 * dev))
    print("  CONTROL: %d hit(s) in a texel whose open fraction is under 1 (must be above 0)" % partial)
    print("  CONTROL: %d of 2 ten-texel hits at the law (the interior; must be 2)" % interior)
    if partial == 0:
        fails += 1
        print("  FAIL no hit in a straddling texel: the row tests no edge")
    if interior != 2:
        fails += 1
        print("  FAIL the interior is off: another defect")
    fails += judge_sealed(cards)
    print(("%s: PASSED" % ROW) if fails == 0 else ("%s: FAILED (%d)" % (ROW, fails)), flush=True)
    return 0 if fails == 0 else 1


if __name__ == "__main__":
    if len(sys.argv) >= 2 and sys.argv[1] == "script":
        sys.exit(script())
    if len(sys.argv) >= 4 and sys.argv[1] == "judge":
        sys.exit(judge(sys.argv[2], sys.argv[3]))
    print(__doc__)
    sys.exit(64)
