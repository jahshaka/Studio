#!/usr/bin/env python3
"""price_claim.py <price dir> <pid> - THE PRICE CLAIM a NEW card hold waits for (MARK-CLAIM-1; the lead's rulings 18, 18', 19): the
lead tools' `spec.sh reprice` places it (scripts/lead/lib/load.py: <local>/load/price/<seq>-<pid>-<start>.json, FIFO; the oldest
live ticket is THE claim once its `state` is "claim"). While it stands no NEW build, job or card hold starts - the calls it found
running finish. scripts/gpu-exclusive.sh asks this before its ticket.
Exit 0: <pid> is a NEW asker under the standing claim - printed "<claim pid> <claim start> <lane> <rows>"; 3: no claim holds it
(no directory, no live placed claim, or <pid>'s lineage - itself and its ancestors, by pid AND start time - meets the claim's own
call or a call it found running); any other exit: the claim could not be judged (the caller refuses: fail closed)."""
import json
import os
import sys


def start_of(pid):
    """/proc/<pid>/stat field 22 (the start in clock ticks since boot), None when there is no such process."""
    try:
        s = open(f"/proc/{pid}/stat").read()
    except OSError:
        return None
    return int(s[s.rindex(")") + 2:].split()[19])


def parent_of(pid):
    try:
        s = open(f"/proc/{pid}/stat").read()
    except OSError:
        return None
    return int(s[s.rindex(")") + 2:].split()[1])


def lineage(pid):
    out, p = set(), int(pid)
    for _ in range(64):
        st = start_of(p)
        if st is None:
            break
        out.add((p, st))
        pp = parent_of(p)
        if not pp or pp <= 1:
            break
        p = pp
    return out


def claim(d):
    """THE claim: the oldest live ticket, when placed - or None."""
    live = []
    try:
        names = sorted(n for n in os.listdir(d) if n.endswith(".json"))
    except FileNotFoundError:
        return None
    for n in names:
        try:
            c = json.load(open(os.path.join(d, n)))
        except (OSError, ValueError):
            continue
        if start_of(int(c["pid"])) == c["start"]:
            live.append(c)
    live.sort(key=lambda c: int(c.get("seq") or 0))
    return live[0] if live and live[0].get("state") == "claim" else None


def main(argv):
    if len(argv) != 2:
        print("usage: price_claim.py <price dir> <pid>", file=sys.stderr)
        return 64
    c = claim(argv[0])
    if not c:
        return 3
    own = {(int(c["pid"]), c["start"])} | {(int(p), s) for p, s in c.get("running") or []}
    if lineage(int(argv[1])) & own:
        return 3
    print(f"{c['pid']} {c['start']} {c.get('lane')} {','.join(c.get('rows') or [])}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
