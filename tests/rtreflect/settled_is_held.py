"""rtreflect.settled_is_held's laws (settled_is_held.sh says each): settled_is_held.py <still.tsv> <the AA's bound>."""
import csv
import sys

path, bound = sys.argv[1], int(sys.argv[2])
rows = [r for r in csv.DictReader(open(path), delimiter="\t") if r["window"] == "walk"]
fails = 0


def check(ok, what):
    global fails
    print(("PASS: " if ok else "FAIL: ") + what, flush=True)
    fails += 0 if ok else 1


def first_of_tail(col, value):
    """the first frame index from which `col` reads `value` to the window's end (-1: the last frame does not)"""
    k = len(rows)
    while k > 0 and rows[k - 1][col] == value:
        k -= 1
    return k if k < len(rows) else -1


# settled = the FIRST frame reading held: a stage that drops after it is a re-open the laws must see, never a later onset
settled = next((i for i, r in enumerate(rows) if r["settle_stage"] == "4"), -1)
drops = [int(r["frame"]) for r in rows[settled:] if r["settle_stage"] != "4"] if settled >= 0 else []
held = first_of_tail("refl_held", "1")
print("window %d frames; reflection held from frame %d; settled from frame %d (%s after the hold: the screen's share)"
      % (len(rows), held, settled, (settled - held) if settled >= 0 and held >= 0 else "n/a"), flush=True)
check(settled >= 0 and not drops, "(1) the scene settles inside the window and never leaves it (settled from frame %d; "
      "frames off it after: %s)" % (settled, drops[:8]))
if settled >= 0:
    tail = len(rows) - settled
    check(tail >= bound, "(2) %d frames follow the settled frame, at least the AA's bound %d" % (tail, bound))
    moved = [(int(r["frame"]), int(r["all_max"])) for r in rows[settled:] if int(r["all_max"]) > 0]
    check(not moved, "(3) 0 px move from the settled frame to the window's end (frames moving, max codes: %s)" % moved[:8])
    before = [int(r["all_max"]) for r in rows[:settled]]
    check(any(v > 0 for v in before), "CONTROL: a frame before the settle moves (largest %d codes)" % max(before or [0]))
sys.exit(1 if fails else 0)
