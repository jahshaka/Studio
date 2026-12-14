#!/usr/bin/env python3
"""source.abandon_line_pinned - THE ENGINE's ABANDON LINE REACHES THE COLD-ON RUNNER FROM EVERY COLD ROW (REDS-C3; URGENT #255's
class; WR1 lane R: by BEHAVIOUR, the rows found, never a list).

A cold prime that ends with a ray build in flight stores nothing for it: the engine's join-free exit prints ONE line on
its stdout (irisgl/engine/src/OgreRayQuery.cpp RayQueryTier::abandonAhead, `rayquery: the process end ABANDONED %u ...`)
and the cold-on runner (tests/support/warm_cold_rows.sh, its `gone=` grep over the row's output) stamps no such run PRIMED.
A cold row whose command IS the engine (a test exe, jahengine, the app) prints the line itself; a row whose command WRAPS
the engine (an interpreter running a script of ours, handed an executable of <build>/bin) must pass it through to its own
output, or the runner silently stamps a false PRIMED. THE LAWS:
  (1) abandonAhead prints exactly one stdout format with a `%u` count; its text before the count is THE PREFIX;
  (2) the runner's `gone=` grep, read as the regular expression it is, finds that line (the format with its count 6)
      anchored at the line's start, and the count it extracts is 6;
  (3) EVERY WRAPPER of <build>/tests/test-cold-rows.txt (the cold rows as the build registered them) is RUN with a FAKE
      ENGINE in the engine's place - it prints the engine's line with a count of its own per run (1, 2, ...) and exits 0 -
      in a scratch directory (its cwd, HOME, and every argument under <build> moved there), stdin /dev/null, bounded: the
      wrapper's output (stdout and stderr, as the runner's log holds them) carries, by the runner's own grep, the line of
      EVERY run the fake counted; and every wrapper SCRIPT has a row whose fake ran (a part whose engine runs need its
      fixture's real run - corrupt_layer.py's cases, on boot 0's cache - is said, its script held by its other rows).
CONTROLS (each before the tree is read): the engine's word reworded and the runner's grep reworded red (1)/(2); toy
wrappers - one that swallows its engine's output and one that passes only the first of its two runs - red (3), one that
passes every run is green; the census of a toy rows file finds exactly its one wrapper (a binary row and an `env`-wrapped
binary row are not); and the tree's census finds at least one wrapper (a law over nobody measures nothing).

Run: abandon_line_pinned.py <source-dir> <build-dir>
"""
import os
import re
import shutil
import subprocess
import sys
import tempfile

ROW = "source.abandon_line_pinned"
ENGINE = "irisgl/engine/src/OgreRayQuery.cpp"
RUNNER = "tests/support/warm_cold_rows.sh"
FPRINTF = re.compile(r'fprintf\(\s*stdout\s*,\s*"((?:[^"\\]|\\.)*)"')
GONE = re.compile(r"gone=\$\(grep -m1 -oE '([^']*)'")
INTERPRETERS = re.compile(r"^(bash|sh|python3?(\.\d+)?)$")
BOUND_S = 20
NOT_RUN = "(3) %s: the fake engine never ran"


def script_of(argv, at):
    """The wrapper's own script: the first argument before the engine's that names a .py or .sh file."""
    return next((os.path.basename(a) for a in argv[:at] if a.endswith((".py", ".sh"))), os.path.basename(argv[0]))


def the_line(texts):
    """(laws (1), (2)) -> (failures, the engine's format, the runner's pattern)"""
    engine = texts[ENGINE]
    at = engine.find("bool RayQueryTier::abandonAhead()")
    end = engine.find("\n}\n", at)
    formats = FPRINTF.findall(engine[at:end]) if at >= 0 and end > at else []
    if len(formats) != 1 or "%u" not in formats[0]:
        return ["(1) %s abandonAhead: %d stdout formats (%s) - one with a %%u count owed" % (ENGINE, len(formats), formats)], \
            None, None
    fmt = formats[0]
    if not fmt[:fmt.index("%")].rstrip(" "):
        return ["(1) %s abandonAhead: the format %r has no text before its count" % (ENGINE, fmt)], None, None
    line = fmt.replace("%u", "6").replace("\\n", "")
    greps = GONE.findall(texts[RUNNER])
    if len(greps) != 1:
        return ["(2) %s: %d `gone=` greps - one owed" % (RUNNER, len(greps))], fmt, None
    pat = greps[0]
    try:
        m = re.match(pat, line) if pat.startswith("^") else None
    except re.error as e:
        return ["(2) %s: the grep %r is no expression: %s" % (RUNNER, pat, e)], fmt, None
    count = re.search(r"[0-9]+$", m.group(0)) if m else None
    if not count or count.group(0) != "6":
        return ["(2) %s: the grep %r does not find the engine's line %r with its count 6" % (RUNNER, pat, line)], fmt, None
    return [], fmt, pat


def wrappers(rows_text, build):
    """The cold rows that WRAP the engine: [(row, argv, engine arg index)] - the command's exe (past `env` and its
    assignments) an interpreter, and an argument an executable of <build>/bin."""
    out = []
    binp = os.path.join(build, "bin") + os.sep
    for raw in rows_text.splitlines():
        f = raw.split("\t")
        if len(f) < 4 or not f[0]:
            continue
        argv = f[3:]
        i = 0
        if os.path.basename(argv[0]) == "env":
            i = 1
            while i < len(argv) and ("=" in argv[i] or argv[i] == "-u" or (i > 0 and argv[i - 1] == "-u")):
                i += 1
        if i >= len(argv) or not INTERPRETERS.match(os.path.basename(argv[i])):
            continue
        eng = [j for j in range(i + 1, len(argv)) if argv[j].startswith(binp)]
        if eng:
            out.append((f[0], argv, eng[0]))
    return out


def fake_engine(d, fmt):
    """A fake engine in <d>: each run prints the engine's line with its own count (1, 2, ...) and exits 0 - on STDERR
    when run `--mcp`, as jahengine is: its fd 1 is the protocol's and the process's other stdout goes to stderr
    (irisgl/engine/jahengine/main.cpp, mcp::claimProtocolFd; mcp.engine_session lost its server's line there)."""
    cnt = os.path.join(d, "runs")
    open(cnt, "w").close()
    line = fmt.replace("\\n", "").replace("%u", "$n")
    exe = os.path.join(d, "fake-engine")
    with open(exe, "w") as f:
        f.write("#!/bin/sh\necho run >> '%s'\nn=$(wc -l < '%s' | tr -d ' ')\n"
                "case \" $* \" in *' --mcp '*) exec 1>&2 ;; esac\nprintf '%%s\\n' \"%s\"\nexit 0\n"
                % (cnt, cnt, line.replace('"', '\\"')))
    os.chmod(exe, 0o755)
    return exe, cnt


def echo_law(row, argv, at, build, fmt, pat):
    """(3) for one wrapper: its failures ([] when every run's line reached its output)."""
    d = tempfile.mkdtemp(prefix="abandon-")
    try:
        exe, cnt = fake_engine(d, fmt)
        work = os.path.join(d, "work")
        os.makedirs(work)
        cmd = []
        for j, a in enumerate(argv):
            if j == at:
                a = exe
            elif build and (a.startswith(build + os.sep) or ("=" in a and a.split("=", 1)[1].startswith(build + os.sep))):
                a = a.replace(build, os.path.join(d, "build"), 1)   # (a work dir, a HOME: the scratch's, never the build's)
            cmd.append(a)
        env = dict(os.environ, HOME=work, DISPLAY="jah-no-display")   # (a lab wrapper asks for one; the fake opens none)
        env.pop("JAHSHAKA_SHADER_CACHE_DIR", None)
        try:
            run = subprocess.run(cmd, cwd=work, env=env, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
                                 stderr=subprocess.STDOUT, timeout=BOUND_S)
            out = run.stdout.decode(errors="replace")
        except subprocess.TimeoutExpired:
            return ["(3) %s: its wrapper did not end within %d s with the fake engine" % (row, BOUND_S)]
        runs = len(open(cnt).read().splitlines())
        got = {int(m.group(0).rsplit(" ", 1)[-1]) for m in re.finditer(pat, out, re.M)}
        if runs == 0:
            return [NOT_RUN % row]
        lost = [n for n in range(1, runs + 1) if n not in got]
        if lost:
            return ["(3) %s: the engine's line of run(s) %s of %d is not on the wrapper's output - a cold prime that "
                    "abandoned its builds would be stamped PRIMED" % (row, ",".join(map(str, lost)), runs)]
        return []
    finally:
        shutil.rmtree(d, ignore_errors=True)


TOY_SWALLOW = "#!/bin/bash\n\"$1\" > /dev/null\necho done\n"
TOY_FIRST = "#!/bin/bash\n\"$1\"\n\"$1\" > /dev/null\n"
TOY_EVERY = "#!/bin/bash\nfor i in 1 2; do \"$1\" | grep '^rayquery'; done\n"


def controls(texts, fmt, pat):
    """[(what, reds?)] - each must red but the one named green."""
    said = []
    for what, fed in [("the engine's word reworded", {ENGINE: texts[ENGINE].replace("end ABANDONED", "end LEFT")}),
                      ("the runner's grep reworded", {RUNNER: texts[RUNNER].replace("end ABANDONED", "end LEFT")})]:
        said.append((what, bool(the_line({**texts, **fed})[0]), True))
    d = tempfile.mkdtemp(prefix="abandon-toys-")
    try:
        b = os.path.join(d, "build")
        os.makedirs(os.path.join(b, "bin"))
        rows = []
        for name, body in [("swallow", TOY_SWALLOW), ("first", TOY_FIRST), ("every", TOY_EVERY)]:
            p = os.path.join(d, name + ".sh")
            with open(p, "w") as f:
                f.write(body)
            rows.append("toy.%s\t%s\t\tbash\t%s\t%s/bin/jahengine" % (name, d, p, b))
        census = wrappers("\n".join(rows + ["toy.binary\t%s\t\t%s/tests/test_x\targ" % (d, b),
                                            "toy.env\t%s\t\tenv\tHOME=%s/h\t%s/bin/Jahshaka\t--script\tx.js" % (d, b, b)]), b)
        said.append(("the census of a toy rows file finds its three wrappers and not the binary rows (%s)"
                     % [c[0] for c in census], [c[0] for c in census] != ["toy.swallow", "toy.first", "toy.every"], False))
        for row, argv, at in census:
            reds = bool(echo_law(row, argv, at, b, fmt, pat))
            said.append(("a toy wrapper %s" % {"toy.swallow": "that swallows its engine's output",
                                               "toy.first": "that passes only the first of its two runs",
                                               "toy.every": "that passes every run (green)"}[row], reds, row != "toy.every"))
    finally:
        shutil.rmtree(d, ignore_errors=True)
    return said


def main():
    if len(sys.argv) != 3:
        print(__doc__.strip().splitlines()[-1], flush=True)
        print(ROW + ": FAILED (1)", flush=True)
        return 1
    src, build = sys.argv[1], os.path.abspath(sys.argv[2])   # (the build's own spelling: its rows file is written in it)
    texts = {}
    for p in [ENGINE, RUNNER]:
        with open(os.path.join(src, p), errors="replace") as f:
            texts[p] = f.read()
    failures = 0
    fails, fmt, pat = the_line(texts)
    if fails:
        for f in fails:
            print("FAIL: " + f, flush=True)
        print(ROW + ": FAILED (%d)" % len(fails), flush=True)
        return 1
    for what, reds, want in controls(texts, fmt, pat):
        good = reds == want
        print(("ok:   " if good else "FAIL: ") + "CONTROL: %s %s" % (what, "reds" if reds else "is green"), flush=True)
        failures += 0 if good else 1
    with open(os.path.join(build, "tests", "test-cold-rows.txt"), errors="replace") as f:
        rows_text = f.read()
    found = wrappers(rows_text, build)
    if not found:
        print("FAIL: CONTROL: the census of %s/tests/test-cold-rows.txt found no wrapper - the law measured nobody" % build,
              flush=True)
        failures += 1
    reached = {}   # script -> the rows whose fake engine ran
    for row, argv, at in found:
        script = script_of(argv, at)
        reached.setdefault(script, [])
        fl = echo_law(row, argv, at, build, fmt, pat)
        if fl == [NOT_RUN % row]:
            print("info: %s: its fake engine never ran - a part whose engine runs need its fixture's real run (the "
                  "script is held by its other rows)" % row, flush=True)
            continue
        reached[script].append(row)
        for f in fl:
            print("FAIL: " + f, flush=True)
        if not fl:
            print("ok:   %s passes the engine's line of every run through (%s)" % (row, script), flush=True)
        failures += len(fl)
    for script, rows in sorted(reached.items()):
        if not rows:
            print("FAIL: (3) %s: no cold row of it ran the fake engine - its pass-through is unproven" % script, flush=True)
            failures += 1
    if not failures:
        print("ok:   the engine's line, the runner's grep and the %d cold rows that wrap the engine agree by behaviour"
              % len(found), flush=True)
    print(ROW + ": " + ("FAILED (%d)" % failures if failures else "PASSED"), flush=True)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
