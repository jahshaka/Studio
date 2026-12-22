#!/usr/bin/env python3
"""source.no_box_paths - THE STUDIO REPO KNOWS NO BOX (CODING_RULES § 7, the owner and the lead 2026-11-21): no tracked file of
the Studio tree or of irisgl names the lead repo's box-local root (`~/Developer/local`, box data: BOX-LOCAL-1) - a box input
reaches a Studio tool as an argument or a JAH_* variable the lead's tools set (the box cache root: JAH_SHADER_CACHE_ROOT, URGENT #193's
fix), never a default path into the lead repo. A naming is LITERAL (`Developer/local`) or COMPOSED (`.../Developer}/local`,
the default of a variable spelled around the brace - rig.sh's form, which a literal grep misses).
THE RATCHET: tests/hygiene/box_paths_pending.txt names today's namings with their fix; it only SHRINKS - a naming it does not
list is RED, and a listed one that is gone is RED until the list drops it (stage 3 of BOX-SILO-1, items S1 and S2, removes them).
The vendored trees are not read. The self-test runs first: a literal and a composed naming red, a near miss counts nothing.
THE THIRD LAW, irisgl READS NOTHING OF THE APP: beside THE SECOND LAW below. A repo names nothing of what lies above it: not
Studio the box, not irisgl the app.
Run: no_box_paths.py <source root> [<build dir>]   (the build dir: the store census and the engine rows' registrations)
"""
import os
import re
import subprocess
import sys

NAMING = re.compile(r"Developer\}*/local\b")
VENDORED = ("irisgl/thirdparty/", "thirdparty/")
PENDING = "tests/hygiene/box_paths_pending.txt"


def namings(root):
    """[(path, line no, text)] of every tracked file of the Studio repo and irisgl that names the box root"""
    out = []
    for repo, prefix in ((root, ""), (os.path.join(root, "irisgl"), "irisgl/")):
        r = subprocess.run(["git", "-C", repo, "ls-files", "-z"], capture_output=True)
        if r.returncode:
            continue
        for rel in r.stdout.decode(errors="replace").split("\0"):
            path = prefix + rel
            if not rel or path.startswith(VENDORED) or path == PENDING or path == "tests/hygiene/no_box_paths.py":
                continue
            out += scan(path, os.path.join(repo, rel))
    return out


def scan(path, full):
    try:
        with open(full, "rb") as f:
            data = f.read()
    except OSError:
        return []
    if b"\0" in data[:4096]:
        return []
    return [(path, i + 1, line.strip()) for i, line in enumerate(data.decode(errors="replace").splitlines())
            if NAMING.search(line)]


def pending(root):
    """{path: why} of the ratchet's list (`<path>  <why>`, # comments)"""
    out = {}
    with open(os.path.join(root, PENDING)) as f:
        for line in f:
            line = line.strip()
            if line and not line.startswith("#"):
                p, _, why = line.partition(" ")
                out[p] = why.strip()
    return out


def self_test(tmp):
    bad = []
    cases = [("x/lit.sh", 'h="$HOME/Developer/local/lock"\n', 1), ("x/comp.sh", 'f="${R:-${L:-$u/Developer}/local}/CPUS"\n', 1),
             ("x/miss.sh", 'a="Developer/locale"; b="~/Developer/localhost"; c="Developer/locals"\n', 0)]
    for rel, text, want in cases:
        full = os.path.join(tmp, rel.replace("/", "_"))
        with open(full, "w") as f:
            f.write(text)
        got = len(scan(rel, full))
        if got != want:
            bad.append("%s %r counted %d, want %d" % (rel, text.strip(), got, want))
    return bad


# THE SECOND LAW (URGENT #193's own red, 2026-11-21): a row whose OWN script invokes scripts/warm-app-cache.sh declares its store
# (jah_no_warm_store: JAH_SHADER_CACHE_ROOT unset in its ENVIRONMENT_MODIFICATION, or its own value in ENVIRONMENT) - a toy that
# inherited the box's store from a lead tool published toy caches at the real key. fresh_home.sh and row-env.sh call it with
# --key only, which exits before any store (their lines are checked to say so).
KEY_ONLY = ("irisgl/tests/support/fresh_home.sh", "scripts/row-env.sh")
CALL = re.compile(r"warm-app-cache\.sh")


RUNS = re.compile(r"subprocess|Popen|check_output|[\"']bash[\"']")


def calls_warm(text, python=False):
    """a line that RUNS the script: in a shell file any code line naming it; in a python file only a line that also spawns a
    process (testing_rules.py READS the script's text - that is no call)"""
    return any(CALL.search(l) and (not python or RUNS.search(l)) for l in text.splitlines() if not l.lstrip().startswith("#"))


def ctest_rows(build):
    import json
    r = subprocess.run(["ctest", "--test-dir", build, "--show-only=json-v1"], capture_output=True, text=True)
    return json.loads(r.stdout or "{}").get("tests", []) if r.returncode == 0 else []


def store_rows(root, tests):
    """(undeclared rows, key-only breaches): rows whose own script (an argument under the tree) invokes warm-app-cache.sh with no
    JAH_SHADER_CACHE_ROOT in their environment; KEY_ONLY files whose invocation is not --key alone"""
    bad, rootp = [], os.path.realpath(root)
    for t in tests:
        props = {p["name"]: p["value"] for p in t.get("properties", [])}
        env = " ".join(props.get("ENVIRONMENT", []) + props.get("ENVIRONMENT_MODIFICATION", []))
        for a in t.get("command") or []:
            ap = os.path.realpath(a) if a.startswith("/") else ""
            if not ap.startswith(rootp + "/") or not os.path.isfile(ap):
                continue
            rel = os.path.relpath(ap, rootp)
            if rel in KEY_ONLY or rel == "tests/hygiene/no_box_paths.py" or not rel.endswith((".sh", ".py")):
                continue
            if calls_warm(open(ap, errors="replace").read(), rel.endswith(".py")) and "JAH_SHADER_CACHE_ROOT" not in env:
                bad.append("%s (%s)" % (t["name"], rel))
    breach = []
    for rel in KEY_ONLY:
        try:
            lines = [l for l in open(os.path.join(root, rel), errors="replace") if CALL.search(l) and not l.lstrip().startswith("#")]
        except OSError:
            continue
        text = "".join(open(os.path.join(root, rel), errors="replace"))
        if lines and "--key" not in text:
            breach.append(rel)
    return bad, breach


# THE THIRD LAW (WORKSPACE-CLEANUP 4B.6; the design's D1, D2, D7): THE ENGINE SIDE (every file of irisgl git does not ignore, a new one before its commit too, but its docs and
# vendored trees) READS NOTHING OF THE APP. Its ONE seam up is THE ROW HARNESS, Studio's scripts/: a CMake file names it by
# JAH_HARNESS_DIR in SEAM_CMAKE alone, a script finds it by walking up to scripts/display-guard.sh. Red, comments apart:
#   an #include that only Studio's root, src/ or tests/ answers; a `..` chain that climbs out of irisgl; CMAKE_SOURCE_DIR (the
#   configured top, Studio's); JAH_HARNESS_DIR anywhere else; the app's content, templates, samples or binary by path (APP_DATA);
#   and in ctest's listing an engine_suite row whose command or property names a path of the tree outside irisgl/, the build and
#   scripts/, or the app's own in the build (APP_DATA), or whose data set (JAH_DATA) is not the engine's.
# ITS LIMIT: a static scan of the texts, the registrations and the data sets, no trace of a row's file opens. NOT SEEN: a target
# named by a generator expression ($<TARGET_FILE:Jahshaka>) in a CMake file (its row's listing is read); a climb after a `cd`; a
# path joined from parts, in a script, C++ or python (dir + "/bin/" + name); any .js, .json or .txt file.
SEAM_CMAKE = "tests/cmake/rows.cmake"
# spelled "irisgl/..." by bytes the references are keyed on; its target forwards the name (tests/gi/CMakeLists.txt)
SPELLED = {("tests/gi/reference/lobe.h", "irisgl/lab/ggx_albedo.h")}
INCLUDE = re.compile(r'^\s*#\s*include\s*"([^"]+)"')
CLIMB = re.compile(r"(?:(\$\{?\w+\}?)[\"']?/)?((?:\.\./)*\.\.)(?![\w.])")
APP_DATA = re.compile(r"\bapp/(?:content|templates)\b|\bbin/(?:app|Jahshaka)\b|(?<![\w/])scenes/\w+\.zip\b")
ENGINE_DATA = re.compile(r"^(engine-media|engine-fixtures/[\w-]+|NONE)$")
CODE = (".cpp", ".cc", ".h", ".mm", ".c", ".inl")
SCRIPT = (".sh", ".py", ".cmake", "CMakeLists.txt")


def upward(root, rel, text):
    """[(line no, why)] of every line of irisgl's file <rel> that reaches the app"""
    out, irisgl = [], os.path.join(root, "irisgl")
    comment = "#" if rel.endswith(SCRIPT) else "//"
    depth = os.path.dirname(rel).count("/") + 1 if "/" in rel else 0
    for i, line in enumerate(text.splitlines(), 1):
        if line.lstrip().startswith((comment, "*")):
            continue
        code = line.split(" " + comment, 1)[0]
        m = INCLUDE.match(code) if rel.endswith(CODE) else None
        if m and (rel, m.group(1)) not in SPELLED:
            homes = [os.path.dirname(os.path.join(irisgl, rel)), irisgl]
            above = [root, os.path.join(root, "src"), os.path.join(root, "tests")]
            has = [d for d in homes + above if os.path.isfile(os.path.join(d, m.group(1)))]
            inside = [d for d in has if os.path.realpath(os.path.join(d, m.group(1))).startswith(os.path.realpath(irisgl) + "/")]
            if has and (not inside or has[0] == root):
                out.append((i, 'the include "%s" is answered by Studio alone' % m.group(1)))
        if rel.endswith(SCRIPT):
            for m in CLIMB.finditer(code):
                base = 0 if (m.group(1) or "").strip("${}").upper() in ("JAH_IRISGL_DIR", "IRISGL") else depth
                if m.group(2).count("..") > base:
                    out.append((i, "`%s` climbs out of irisgl" % m.group(0)))
            if "CMAKE_SOURCE_DIR" in code:
                out.append((i, "CMAKE_SOURCE_DIR is the configured top's root, Studio's"))
            if "JAH_HARNESS_DIR" in code and rel != SEAM_CMAKE:
                out.append((i, "JAH_HARNESS_DIR outside %s" % SEAM_CMAKE))
        m = APP_DATA.search(code)
        if m:
            out.append((i, "%s is the app's" % m.group(0)))
    return out


def upward_tree(root):
    """(files read, ["path:line why"])"""
    read, out, irisgl = 0, [], os.path.join(root, "irisgl")
    r = subprocess.run(["git", "-C", irisgl, "ls-files", "-z", "--cached", "--others", "--exclude-standard"], capture_output=True)
    for rel in r.stdout.decode(errors="replace").split("\0"):
        full = os.path.join(irisgl, rel)
        if rel.startswith(("thirdparty/", "docs/")) or not rel.endswith(CODE + SCRIPT) or not os.path.isfile(full):
            continue
        read += 1
        out += ["irisgl/%s:%d %s" % (rel, n, why) for n, why in upward(root, rel, open(full, errors="replace").read())]
    return read, out


def upward_rows(root, build, tests):
    """(engine rows read, ["row why"]) of ctest's listing"""
    paths = re.compile(re.escape(root) + r"/([^\s:;,\"'\\]*)")
    inside = ("irisgl/", "scripts/", os.path.relpath(build, root) + "/")
    read, out = 0, []
    for t in tests:
        props = {p["name"]: p["value"] for p in t.get("properties", [])}
        if "engine_suite" not in props.get("LABELS", []):
            continue
        read += 1
        for p in paths.findall(repr([t.get("command"), props])):
            if not (p + "/").startswith(inside) or APP_DATA.search(p):
                out.append("%s names %s" % (t["name"], p))
        data = props.get("JAH_DATA", [])
        out += ["%s reads the data set %s" % (t["name"], d)
                for d in (data.split(";") if isinstance(data, str) else data) if not ENGINE_DATA.match(d)]
    return read, out


def upward_self_test(tmp):
    """each form red once on a toy tree, its near miss not"""
    root = os.path.join(tmp, "t")
    for f in ("src/app/qtstd.h", "irisgl/core/a.h", "irisgl/tests/gi/b.h"):
        os.makedirs(os.path.dirname(os.path.join(root, f)), exist_ok=True)
        open(os.path.join(root, f), "w").close()
    cases = [("tests/gi/x.cpp", '#include "app/qtstd.h"', 1), ("tests/gi/x.cpp", '#include "irisgl/core/a.h"', 1),
             ("tests/gi/x.cpp", '#include "core/a.h"', 0), ("tests/gi/x.cpp", '#include "b.h"', 0),
             ("tests/gi/x.cpp", 'load(dir + "/app/content/primitives/cube.obj");', 1), ("tests/gi/x.cpp", "// app/content", 0),
             ("tests/gi/x.sh", '"$BUILD/bin/Jahshaka" --version', 1), ("tests/gi/x.sh", '"$BUILD/bin/jahlab" "$H/Jahshaka"', 0),
             ("tests/gi/x.sh", '"$HERE/../../../scripts/a.sh"', 1), ("tests/gi/x.sh", '"$HERE/../../scripts/a.sh"', 0),
             ("tests/gi/CMakeLists.txt", "f(${JAH_IRISGL_DIR}/..)", 1), ("tests/gi/CMakeLists.txt", "f(${CMAKE_SOURCE_DIR}/x)", 1),
             ("tests/gi/CMakeLists.txt", "f(${JAH_HARNESS_DIR}/x)", 1), (SEAM_CMAKE, "f(${JAH_HARNESS_DIR}/x)", 0)]
    bad = ["%s %r: %d, want %d" % (rel, line, len(upward(root, rel, line)), want)
           for rel, line, want in cases if len(upward(root, rel, line)) != want]

    def row(command, data):
        return {"name": "r", "command": command, "properties": [{"name": "LABELS", "value": ["engine_suite"]},
                                                                {"name": "JAH_DATA", "value": data}]}
    for t, want in ((row([root + "/app/content/x"], ["engine-media"]), 1), (row([root + "/irisgl/x"], ["samples"]), 1),
                    (row([root + "/b/bin/Jahshaka"], ["engine-media"]), 1), (row([root + "/b/bin/app/x"], ["engine-media"]), 1),
                    (row([root + "/irisgl/x", root + "/b/bin/y", root + "/scripts/z"], ["engine-media"]), 0)):
        if len(upward_rows(root, root + "/b", [t])[1]) != want:
            bad.append("the registration %r: want %d" % (t, want))
    return bad


def main():
    root = sys.argv[1] if len(sys.argv) > 1 else "."
    import tempfile
    with tempfile.TemporaryDirectory(prefix="no-box-paths-") as tmp:
        bad = self_test(tmp) + upward_self_test(tmp)
    if bad:
        print("FAIL: the self-test: " + "; ".join(bad))
        return 1
    print("  ok   the self-test: a literal and a composed naming of the box root count, a near miss (locale, localhost) does not; "
          "each reading of the app by the engine side reds, its near miss does not")
    found = namings(root)
    listed = pending(root)
    files = sorted({p for p, _, _ in found})
    new = [x for x in found if x[0] not in listed]
    stale = sorted(p for p in listed if p not in files)
    for p in files:
        print("  %s %s%s" % ("listed" if p in listed else "NEW   ", p, ("  - " + listed[p]) if p in listed else ""))
    for p, n, t in new:
        print("  FAIL %s:%d names the lead repo's box root: %s" % (p, n, t[:140]))
    for p in stale:
        print("  FAIL %s is listed in %s but no longer names it - drop the line (the ratchet only shrinks)" % (p, PENDING))
    tests = ctest_rows(sys.argv[2]) if len(sys.argv) > 2 else []
    srows, breach = store_rows(root, tests)
    if len(sys.argv) > 2:
        if (not calls_warm('x=$(bash "$S/scripts/warm-app-cache.sh" "$B" --check)\n') or calls_warm("# warm-app-cache.sh in a comment\n")
                or not calls_warm('r = subprocess.run(["bash", "scripts/warm-app-cache.sh", b])\n', True)
                or calls_warm('w = open(os.path.join(s, "scripts", "warm-app-cache.sh")).read()\n', True)):
            print("FAIL: the store census's own self-test (a call counts; a comment, or a python read of its text, does not)")
            return 1
        print("  ok   the store census: every row whose own script runs warm-app-cache.sh declares its store (%d undeclared)" % len(srows))
    for r in srows:
        print("  FAIL %s drives scripts/warm-app-cache.sh with no JAH_SHADER_CACHE_ROOT of its own (jah_no_warm_store)" % r)
    for r in breach:
        print("  FAIL %s calls warm-app-cache.sh beyond --key (the store census exempts it as --key only)" % r)
    nfiles, up = upward_tree(root)
    nrows, urows = upward_rows(root, sys.argv[2], tests) if len(sys.argv) > 2 else (0, [])
    print("  the engine side: %d files of irisgl and %d engine_suite rows read (the control: above zero)" % (nfiles, nrows))
    up += urows + (["nothing was read"] if not nfiles or (len(sys.argv) > 2 and not nrows) else [])
    for x in up:
        print("  FAIL the engine side reads nothing of the app: %s" % x)
    ok = not new and not stale and not srows and not breach and not up
    print("source.no_box_paths: %s (%d file(s) name it, %d listed, %d new, %d stale; %d store row(s) undeclared; "
          "%d reading(s) of the app by the engine side)" %
          ("PASSED" if ok else "FAILED", len(files), len(listed), len(new), len(stale), len(srows), len(up)))
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
