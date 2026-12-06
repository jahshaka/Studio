#!/usr/bin/env python3
"""mark_live.py <mark> [<asker pid>] - THE CHECK MARK's ONE LIVENESS IN THE STUDIO TREE (MARK-STRICT-1; the lead's rulings 19, 19'):
the mark (<git dir>/jah-check.pid) is `<pid> <start ticks> <time>` (spec.py CheckMark, gpu-exclusive.sh, width_pair.py write it);
it is a LIVE CHECK only when its pid is alive AT the start it names - a reused pid, a dead one, an older two-field form are none
(the lead tools' calls.mark_live is the same rule). Its three Studio readers ask this one: gpu-exclusive.sh mark_take,
width_pair.py CheckMark, cmake/BuiltFrom.cmake.
Exit 0: a live check that is NOT the asker's own (no asker given: any live check) - printed "<pid> <time>"; 4: a live check that
IS the asker or one of its ancestors (the check this call runs inside) - printed the same; 3: no live check; any other exit:
the mark could not be judged (the caller refuses: fail closed)."""
import os
import sys


def start_of(pid):
    """/proc/<pid>/stat field 22 (start ticks since boot), None when there is no such process."""
    try:
        s = open(f"/proc/{pid}/stat").read()
    except OSError:
        return None
    return int(s[s.rindex(")") + 2:].split()[19])


def live(path):
    """(pid, time) of the live check the mark names, else None."""
    try:
        w = open(path).read().split(None, 2)
        pid, st = int(w[0]), int(w[1])
    except FileNotFoundError:
        return None
    except (ValueError, IndexError):
        return None   # (an older two-field form, or garbage: no live check)
    if pid <= 1 or start_of(pid) != st:
        return None
    return pid, (w[2].strip() if len(w) > 2 else "?")


def ancestors(pid):
    """{pid and every ancestor of it} (read from /proc: the asker's own chain)."""
    out, p = set(), int(pid)
    for _ in range(64):
        try:
            s = open(f"/proc/{p}/stat").read()
        except OSError:
            break
        out.add(p)
        pp = int(s[s.rindex(")") + 2:].split()[1])
        if pp <= 1:
            break
        p = pp
    return out


def main(argv):
    if len(argv) not in (1, 2):
        print("usage: mark_live.py <mark> [<asker pid>]", file=sys.stderr)
        return 64
    m = live(argv[0])
    if not m:
        return 3
    print(f"{m[0]} {m[1]}")
    return 4 if len(argv) == 2 and m[0] in ancestors(int(argv[1])) else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
