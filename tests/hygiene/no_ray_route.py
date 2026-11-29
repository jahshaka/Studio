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

A guard of a deletion: red on the stage's base, where every token had its readers. The control: the lint is fed
one hit of each token first and must red on each (a lint that matches nothing passes everything).

Run: no_ray_route.py <source-dir>
"""
import os
import re
import sys

TOKENS = ["world.rayTracing", "iris::RayTracingMode", '"rayTracing"', "--no-ray-query", "sceneTracesRays",
          "skyLighting", "EnvironmentSource::Black"]
PATTERN = re.compile("|".join(re.escape(t) for t in TOKENS))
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


def sources(root):
    files = {}
    top = os.path.join(root, "src")
    for d, _, names in os.walk(top):
        for name in names:
            if os.path.splitext(name)[1] in (".cpp", ".h", ".hpp", ".js", ".ui", ".in", ".txt", ".md"):
                p = os.path.join(d, name)
                with open(p, errors="replace") as f:
                    files[os.path.relpath(p, root)] = f.read()
    return files


def main(root):
    files = sources(root)
    check(len(files) > 100, "premise: the src/ tree is read (%d files)" % len(files))
    for t in TOKENS:
        fed = hits({"src/fed.cpp": "int a;\n// %s\n" % t})
        check(fed == [("src/fed.cpp", 2, t)], "the lint is fed one '%s' and reds on it" % t)
    found = hits(files)
    for path, n, t in found[:40]:
        print("    %s:%d: %s" % (path, n, t), flush=True)
    check(not found, "no src/ file names a rays-off switch or the backdrop (%d hits)" % len(found))
    print("source.no_ray_route: %s" % ("FAILED (%d)" % len(FAIL) if FAIL else "PASSED"), flush=True)
    return 1 if FAIL else 0


if __name__ == "__main__":
    sys.exit(main(os.path.abspath(sys.argv[1])))
