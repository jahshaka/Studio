#!/usr/bin/env python3
"""source.no_ray_route - NO RAYS-OFF ROUTE IS REACHABLE FROM THE STUDIO (NO-RAY-CUT-1 stage 1; CODING_RULES § 1: the
minimum GPU has Vulkan ray query, no rays-off route is supported).

v1, the src/ half: no file under src/ names the deleted switches - the project's ray-tracing row and its verb
(`world.rayTracing`, `iris::RayTracingMode`, its file / command / world.get key `"rayTracing"`), the command-line latch (`--no-ray-query`), the viewport's machine-and-row
predicate (`sceneTracesRays`) - or the unlit backdrop (`skyLighting`, `EnvironmentSource::Black`), each removed
whole by the stage, so a hit is a way back to a second lighting method. Code, comments and strings alike: a stale text
pointing a user or a reader at a switch that is gone is the same defect. THE FILE's TWO KEYS (forward-only): the scene
reader, writer and exporter (src/io, src/export) neither read nor write `"rayTracing"` or `skyLighting`, so a scene
that carries them loads with them ignored and saves without them (the reader reads by key, never refuses an unknown
one; SceneReader links the library and is no CPU unit: tests/document/CMakeLists.txt records it).

v0, the tests/ half (NO-RAY-CUT-1 stage 0: the tests first, the engine API still exists): no file under tests/ turns
the rays off - `setRayTracing(` with any argument but a literal `true` or RayTracingMode::On / Auto (false, or an
arm's variable), `RayTracingMode::Off`, the device latch `NO_RAY_QUERY` - or SKIPS for want of rays: a `return 77`
(ctest's skip code) within kSkipWindow lines after a read of the ray answer (`rayQueryAvailable` / `rayTracing()`).
A row that needs rays FAILS by name through enginetest::requireRays. Exempt: this file, and testing_rules.py, whose
R16b and its fixtures match the same switch until the switch goes (stage 2).

A guard of a deletion: red on the stage's base, where every token had its readers. The control: the lint is fed
one hit of each token first and must red on each (a lint that matches nothing passes everything), and must not red on
the switch's no-ops (`setRayTracing(true)`, RayTracingMode::On) or on a skip that reads no ray answer.

Run: no_ray_route.py <source-dir>
"""
import os
import re
import sys

TOKENS = ["world.rayTracing", "iris::RayTracingMode", '"rayTracing"', "--no-ray-query", "sceneTracesRays",
          "skyLighting", "EnvironmentSource::Black"]
PATTERN = re.compile("|".join(re.escape(t) for t in TOKENS))
# v0 (tests/): the rays turned off, the device latch, a rays skip
TEST_PATTERN = re.compile(r"\bsetRayTracing\s*\(\s*(?!true\s*\)|RayTracingMode::(?:On|Auto)\b)[^)\s]"
                          r"|\bRayTracingMode::Off\b|NO_RAY_QUERY")
SKIP = re.compile(r"\breturn\s+77\b")
RAY_READ = re.compile(r"\brayQueryAvailable\s*\(|\brayTracing\s*\(\s*\)")
kSkipWindow = 8
TEST_EXEMPT = {"tests/hygiene/no_ray_route.py", "tests/hygiene/testing_rules.py"}
FAIL = []


def check(ok, what):
    print(("  ok: " if ok else "  FAIL: ") + what, flush=True)
    if not ok:
        FAIL.append(what)


def hits(files):
    """[(path, line number, token)] for every token on every line of `files` ({path: text})."""
    out = []
    for path in sorted(files):
        for n, line in enumerate(files[path].splitlines(), 1):
            for m in PATTERN.finditer(line):
                out.append((path, n, m.group(0)))
    return out


def test_hits(files):
    """[(path, line number, what)] of v0 over `files` ({path: text}): a rays-off switch or latch on a line, or a
    `return 77` within kSkipWindow lines after a ray read."""
    out = []
    for path in sorted(files):
        if path in TEST_EXEMPT:
            continue
        lines = files[path].splitlines()
        for n, line in enumerate(lines, 1):
            for m in TEST_PATTERN.finditer(line):
                out.append((path, n, m.group(0)))
            if SKIP.search(line) and any(RAY_READ.search(p) for p in lines[max(0, n - 1 - kSkipWindow):n - 1]):
                out.append((path, n, "a rays return 77"))
    return out


def sources(root, top, exts):
    files = {}
    for d, _, names in os.walk(os.path.join(root, top)):
        for name in names:
            if os.path.splitext(name)[1] in exts:
                p = os.path.join(d, name)
                with open(p, errors="replace") as f:
                    files[os.path.relpath(p, root)] = f.read()
    return files


def main(root):
    files = sources(root, "src", (".cpp", ".h", ".hpp", ".js", ".ui", ".in", ".txt", ".md"))
    check(len(files) > 100, "premise: the src/ tree is read (%d files)" % len(files))
    for t in TOKENS:
        fed = hits({"src/fed.cpp": "int a;\n// %s\n" % t})
        check(fed == [("src/fed.cpp", 2, t)], "the lint is fed one '%s' and reds on it" % t)
    found = hits(files)
    for path, n, t in found[:40]:
        print("    %s:%d: %s" % (path, n, t), flush=True)
    check(not found, "no src/ file names a rays-off switch or the backdrop (%d hits)" % len(found))

    tests = sources(root, "tests", (".cpp", ".h", ".hpp", ".js", ".in", ".txt", ".cmake", ".py", ".sh", ".lab"))
    check(len(tests) > 100, "premise: the tests/ tree is read (%d files)" % len(tests))
    for fed_text, what in (("e->setRayTracing(false);", "setRayTracing(f"),
                           ("e->setRayTracing(raysOn != 0);", "setRayTracing(r"),
                           ("s->setRayTracing(RayTracingMode::Off);", "setRayTracing(R"),
                           ("const RayTracingMode m = RayTracingMode::Off;", "RayTracingMode::Off"),
                           ('ENVIRONMENT "JAHSHAKA_NO_RAY_QUERY=1"', "NO_RAY_QUERY"),
                           ("if (!e->rayQueryAvailable()) {\n    std::printf(\"SKIP\\n\");\n    return 77;\n}",
                            "a rays return 77")):
        fed = test_hits({"tests/fed.cpp": fed_text + "\n"})
        check(len(fed) == 1 and fed[0][2] == what, "the tests/ lint is fed one '%s' and reds on it (%s)" % (what, fed))
    quiet = test_hits({"tests/fed.cpp": "e->setRayTracing(true);\ns->setRayTracing(RayTracingMode::On);\n"
                                        "s->setRayTracing(RayTracingMode::Auto);\nif (!monado) return 77;\n"})
    check(not quiet, "the tests/ lint is quiet on the no-ops and on a skip that reads no ray answer (%s)" % quiet)
    found = test_hits(tests)
    for path, n, t in found[:60]:
        print("    %s:%d: %s" % (path, n, t), flush=True)
    check(not found, "no tests/ file turns the rays off or skips for want of rays (%d hits)" % len(found))
    print("source.no_ray_route: %s" % ("FAILED (%d)" % len(FAIL) if FAIL else "PASSED"), flush=True)
    return 1 if FAIL else 0


if __name__ == "__main__":
    sys.exit(main(os.path.abspath(sys.argv[1])))
