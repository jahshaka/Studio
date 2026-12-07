#!/usr/bin/env python3
"""rig_rows.py -- ctest <args...>: A `rig.sh run` OF MANY ROWS PASSES THE CARD AT ITS ROW BOUNDARIES (URGENT #262, ruled by the
lead 2026-11-30: a hand ctest of many rows held the card for its whole run, so no short hold could pass it between rows, while
the lead's util.CardLock call passes them at its batch boundaries - CODING_RULES § 7, DOCS/RIG_RULES.md SHORT HOLDS PASS).
Run INSIDE the hold (rig.sh run wraps a command whose first word is ctest): the rows the ctest selects (`ctest -N`, its
selection options) are run in CHUNKS - ctest's own -j rows a chunk (1 without -j), never splitting the rows that share a
fixture (FIXTURES_SETUP / REQUIRED / CLEANUP: one setup, one run) - each `ctest <the args, -R dropped> -R '^(<rows>)$'`, and
between two chunks the hold's yield door (scripts/gpu-exclusive.sh --yield: a waiting short within the credits takes the card,
this call keeps its place). A running row is never cut. ONE ctest, unchanged, when there is one chunk, or when an option makes
the run one piece (an output file the chunks would overwrite, a dashboard, -I's indexes, --rerun-failed, -N, -U).
THE JUNIT RESULT IS PER CHUNK (BUILD-SERVER-1 S3: the build server's `card` job reads a ctest's verdict from its --output-junit;
as one piece it held the card for the whole run - URGENT #262 back): `--output-junit <f>` is no reason for one piece - chunk n
writes <f>.<n>, and after the last chunk their test cases are MERGED into <f> (one testsuite, its counts summed; a chunk that
wrote no file is said, its rows absent from <f> - a reader judges them not run); the chunk files are removed. A relative <f> is
the test directory's, as ctest's own.
exit: the first non-zero ctest rc (every chunk runs, as ctest runs every row, unless --stop-on-failure); 70: the door could not
take the card back (the hold's holder gone - the rest not run)."""
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import row_targets  # noqa: E402

ONE_PIECE = {"-O", "--output-log", "-T", "--test-action", "-D", "--dashboard", "-M", "--test-model", "-S",
             "-SP", "--script", "--script-new-process", "--rerun-failed", "-N", "--show-only", "-U", "--union", "-I",
             "--tests-information"}
REGEX = {"-R", "--tests-regex"}
META = set(".^$*+?()[]{}|\\")


def opt(a):
    return a.split("=", 1)[0] if a.startswith("--") else a


def parallel(args):
    """ctest's -j: the rows of one chunk (1 without it; CTEST_PARALLEL_LEVEL as ctest reads it); None: unreadable (one piece)."""
    j = os.environ.get("CTEST_PARALLEL_LEVEL") or "1"
    for i, a in enumerate(args):
        if a in ("-j", "--parallel"):
            j = args[i + 1] if i + 1 < len(args) and args[i + 1].isdigit() else None
        elif a.startswith("--parallel="):
            j = a.split("=", 1)[1]
        elif a.startswith("-j") and len(a) > 2:
            j = a[2:]
    return int(j) if j and j.isdigit() and int(j) > 0 else None


def chunks(rows, doc, j):
    """The rows in ctest's order, packed j a chunk; the rows sharing a fixture one group, never split."""
    props = {t["name"]: {p["name"]: p["value"] for p in t.get("properties", [])} for t in (doc or {}).get("tests", [])}
    group = {r: r for r in rows}
    def root(r):
        while group[r] != r:
            r = group[r]
        return r
    owner = {}
    for r in rows:
        p = props.get(r, {})
        for f in sum((row_targets._names(p.get(k)) for k in ("FIXTURES_SETUP", "FIXTURES_REQUIRED", "FIXTURES_CLEANUP")), []):
            if f in owner:
                group[root(r)] = root(owner[f])
            else:
                owner[f] = r
    groups, seen = [], {}
    for r in rows:
        k = root(r)
        if k not in seen:
            seen[k] = len(groups)
            groups.append([])
        groups[seen[k]].append(r)
    out = []
    for g in groups:
        if out and len(out[-1]) + len(g) <= j:
            out[-1] += g
        else:
            out.append(list(g))
    return out


def passed():
    """(count, seconds) of the short holds that passed this hold (its credit file, as util.CardLock.passed_me)."""
    f = (os.environ.get("JAH_GPU_YIELD") or "").split()
    if len(f) < 5:
        return 0, 0
    key = f[4][6:] if f[4].startswith("place:") else f"{f[1]}-{f[2]}"
    try:
        v = open(os.path.join((os.environ.get("JAH_GPU_LOCK") or "/tmp/jah-gpu.lock") + ".q", ".credit", key)).read().split()
        return int(v[2]) if len(v) > 2 else 0, int(v[1])
    except (OSError, ValueError, IndexError):
        return 0, 0


def main(argv):
    cmd = argv[1:] if argv[:1] == ["--"] else argv
    if not cmd or os.path.basename(cmd[0]) != "ctest":
        print(__doc__, file=sys.stderr)
        return 64
    args = cmd[1:]
    bd = os.getcwd()
    for i, a in enumerate(args):
        if a == "--test-dir" and i + 1 < len(args):
            bd = os.path.join(bd, args[i + 1])
        elif a.startswith("--test-dir="):
            bd = os.path.join(bd, a.split("=", 1)[1])
    j = parallel(args)
    whole = [opt(a) for a in args if opt(a) in ONE_PIECE]
    rows = [] if whole or j is None else row_targets._ctest_rows(bd, args)
    parts = chunks(rows, row_targets.ctest_doc(bd) if len(rows) > 1 else None, j) if rows else []
    if len(parts) < 2:
        sys.stdout.flush()
        os.execvp(cmd[0], cmd)
    base, skip, junit = [], False, None
    for k, a in enumerate(args):
        if skip:
            skip = False
            continue
        if a in REGEX or a == "--output-junit":
            skip = True
            junit = args[k + 1] if a == "--output-junit" and k + 1 < len(args) else junit
            continue
        if a.startswith("--output-junit="):
            junit = a.split("=", 1)[1]
            continue
        base.append(a)
    if junit is not None and not os.path.isabs(junit):
        junit = os.path.join(bd, junit)
    print(f"rig.sh: {len(rows)} rows in {len(parts)} chunk(s) of up to {j} (the shared fixtures kept together) - the card may "
          f"pass to a waiting short hold between them (URGENT #262)", flush=True)
    door = os.path.join(HERE, "gpu-exclusive.sh")
    held = ()   # the hold's fd 9 (the lock's open file description): the door's to release and take back - subprocess closes it
    try:
        os.fstat(9)
        held = (9,)
    except OSError:
        pass
    rc = 0
    stop = "--stop-on-failure" in args
    for i, part in enumerate(parts):
        if i:
            d = subprocess.run(["bash", door, "--yield"], pass_fds=held).returncode
            if d:
                print(f"rig.sh: the yield door ended {d} - {sum(len(p) for p in parts[i:])} row(s) not run", flush=True)
                merge_junit(junit, i)
                return d
        rx = "^(" + "|".join("".join("\\" + c if c in META else c for c in r) for r in part) + ")$"
        r = subprocess.run([cmd[0], *base, "-R", rx, *(["--output-junit", f"{junit}.{i + 1}"] if junit else [])]).returncode
        rc = rc or r
        if r and stop:
            break
    merge_junit(junit, len(parts))
    c, s = passed()
    print(f"rig.sh: passed by {c} short hold(s), {s} s (the fairness bound: 90 s + 15 % of this hold)", flush=True)
    return rc


def merge_junit(junit, n):
    """THE CHUNKS' JUNIT MERGED (the header): <junit>.1 .. <junit>.<n> into <junit> - the first file's testsuite, every later
    file's test cases appended, its counts summed; the chunk files removed. Nothing when there is no --output-junit."""
    import xml.etree.ElementTree as ET
    if not junit:
        return
    root, got = None, 0
    for k in range(1, n + 1):
        f = f"{junit}.{k}"
        try:
            r = ET.parse(f).getroot()
        except (OSError, ET.ParseError):
            print(f"rig.sh: chunk {k} wrote no junit ({f}) - its rows are absent from {junit}", flush=True)
            continue
        got += 1
        if root is None:
            root = r
        else:
            root.extend(r.findall("testcase"))
            for a in ("tests", "failures", "disabled", "skipped", "errors"):
                if a in r.attrib:
                    root.set(a, str(int(root.get(a) or 0) + int(r.get(a) or 0)))
            if "time" in r.attrib:
                root.set("time", f"{float(root.get('time') or 0) + float(r.get('time') or 0):g}")
        os.remove(f)
    if root is not None:
        ET.ElementTree(root).write(junit, encoding="utf-8", xml_declaration=True)
    print(f"rig.sh: the junit of {got} chunk(s) of {n} merged into {junit}", flush=True)


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
