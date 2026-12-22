#!/usr/bin/env python3
"""source.no_ray_route - NO RAYS-OFF ROUTE IS REACHABLE FROM THE STUDIO (NO-RAY-CUT-1 stage 1; CODING_RULES § 1: the
minimum GPU has Vulkan ray query, no rays-off route is supported).

v1, the src/ half: no file under src/ or irisgl/document names the deleted switches - the project's ray-tracing row and its verb
(`world.rayTracing`, `iris::RayTracingMode`, its file / command / world.get key `"rayTracing"`), the command-line latch (`--no-ray-query`), the viewport's machine-and-row
predicate (`sceneTracesRays`) - or the unlit backdrop (`skyLighting`, `EnvironmentSource::Black`), each removed
whole by the stage, so a hit is a way back to a second lighting method. Code, comments and strings alike: a stale text
pointing a user or a reader at a switch that is gone is the same defect. THE FILE's TWO KEYS (forward-only): the
scene's codec (irisgl/document/format, a CPU unit since SAVED-SCENE-FORMAT-1 stage 2: its round trip is
document.scene_roundtrip), the reader, writer and exporter (src/io, src/export) neither read nor write `"rayTracing"`
or `skyLighting`, so a scene that carries them loads with them ignored and saves without them (the codec reads by key,
never refuses an unknown one).

v0, the tests/ half (NO-RAY-CUT-1 stage 0; made whole at stage 2, the switch gone): no file under tests/ names the
deleted switches - `setRayTracing(` (any argument), `RayTracingMode`, the engine's switch read `rayTracing()`,
the device latch `NO_RAY_QUERY` - or SKIPS for want of rays: a `return 77` (ctest's skip code) within kSkipWindow
lines after a read of the ray answer (`rayQueryAvailable`). A row that needs rays FAILS by name through
enginetest::requireRays. Exempt: this file.

v2, the engine half (NO-RAY-CUT-1 stage 2: the engine's switches): no file under irisgl/engine or irisgl/mirror names
`setRayTracing`, `RayTracingMode`, `rayTracingResolvedFor`, `rayReflectionsWanted`, `JAHSHAKA_NO_RAY_QUERY` or the
fork's `msRayQueryAllowed`, and none carries the compile-out (a preprocessor line testing `JAH_RAY_QUERY`: the
configure refuses a build without the tier); the fork's Vulkan render system (irisgl/thirdparty/ogre-next/
RenderSystems/Vulkan) names no `msRayQueryAllowed` (ruling d: deleted, no always-true flag left behind).

v3, the producers (NO-RAY-CUT-1 stage 3): no file under irisgl/engine, irisgl/mirror or tests/ names a no-ray
producer, its route word or its fallback - the screen integrate (`screenIntegrate`, `ScreenIntegrate`,
`routeIntegrate`), the no-ray area visibility (`ScreenAreaVis`), the screen cone (`ScreenCone`,
`jah_screen_cone`, `jah_cone_hit`), the lamp march (`jah_lamp_voxels`, `jah_lamp_chain`, `lampVoxelsOf`,
`lampChainOf`), the raster march (`rasterMarch`, `SsrRayMarch`, `JahSsrResolve`, `JahSsrHistory_ps`), the sides'
voxel-ray fallback and its counters (`jah_vct_tlas`, `jahBounceRays`, `gJahRayHiddenTest`, `mSideRoute`,
`takeSideRouteChange`, `routeChanges`, `sideFallbacks`, `voxelSideFallbacks`), the cards' (`CardGatherResult::NoRays`,
`gatherByRays`), the environment's cone harness (`environmentCones`, `EnvironmentCone`) and the four arms
(`GiScreen`). The fork's Pbs media (irisgl/thirdparty/ogre-next/Samples/Media/Hlms/Pbs) names no
`jah_screen_cone`. Quiet on what stays: `ssrMarchPhase`, `SsrHistoryDepth`, `jah_ssr_march`, the gather's own
integrate (`rq_probe_integrate`, `integrateMs`).

v4, the texts (NO-RAY-CUT-1 stage 5): no file under irisgl/engine (its media included), irisgl/document, src/ or the
fork's Vulkan render system DESCRIBES a live no-ray route, tier or pose - the class, any case, in code, comment or
string: "no-ray" / "no-rays" followed by anything (a no-ray tier, route, integrate, specular, story, boot; --no-ray-query), "rays off", "without
rays": a text that tells a reader or a user (an error's sentence) the engine may run without rays is the same defect as
the switch it described (the final read's F2 widened the spec's four phrases to the class: the lead's ruling 3; the
document's scene.h joined the scan by ruling 7). Quiet on
the spec's own name (NO-RAY-CUT-1), on "no rays-off route" (a true sentence) and on "a device without ray query".

A guard of a deletion: red on the stage's base, where every token had its readers. The control: the lint is fed
one hit of each token first and must red on each (a lint that matches nothing passes everything), and must not red on
a skip that reads no ray answer, nor on the predicate that stays (`rayTracingResolved()`, `rayQueryAvailable()`) or a
`JAH_RAY_QUERY_OK` configure variable.

Run: no_ray_route.py <source-dir>
"""
import os
import re
import sys

TOKENS = ["world.rayTracing", "iris::RayTracingMode", '"rayTracing"', "--no-ray-query", "sceneTracesRays",
          "skyLighting", "EnvironmentSource::Black"]
PATTERN = re.compile("|".join(re.escape(t) for t in TOKENS))
# v0 (tests/): the deleted switches, the switch's read, the device latch, a rays skip
TEST_PATTERN = re.compile(r"\bsetRayTracing\s*\(|\bRayTracingMode\b|(?:->|\b)rayTracing\s*\(\s*\)"
                          r"|NO_RAY_QUERY")
SKIP = re.compile(r"\breturn\s+77\b")
RAY_READ = re.compile(r"\brayQueryAvailable\s*\(")
kSkipWindow = 8
TEST_EXEMPT = {"tests/hygiene/no_ray_route.py"}
# v2 (irisgl/engine, irisgl/mirror): the engine's switches, the fork's static, the compile-out
ENGINE_PATTERN = re.compile(r"\bsetRayTracing\b|\bRayTracingMode\b|\brayTracingResolvedFor\b|\brayReflectionsWanted\b"
                            r"|JAHSHAKA_NO_RAY_QUERY|\bmsRayQueryAllowed\b|^\s*#\s*(?:if|ifdef|ifndef|elif|else|endif)\b.*"
                            r"\bJAH_RAY_QUERY\b(?!_)")
FORK_PATTERN = re.compile(r"\bmsRayQueryAllowed\b")
# v3 (irisgl/engine, irisgl/mirror, tests/): the producers, their route words, the fallback and its counters
V3_TOKENS = ["screenIntegrate", "ScreenIntegrate", "routeIntegrate", "ScreenAreaVis", "ScreenCone",
             "jah_screen_cone", "jah_cone_hit", "jah_lamp_voxels", "jah_lamp_chain", "lampVoxelsOf", "lampChainOf",
             "rasterMarch", "SsrRayMarch", "JahSsrResolve", "JahSsrHistory_ps", "jah_vct_tlas", "jahBounceRays",
             "gJahRayHiddenTest", "mSideRoute", "takeSideRouteChange", "routeChanges", "sideFallbacks",
             "voxelSideFallbacks", "CardGatherResult::NoRays", "gatherByRays", "environmentCones",
             "EnvironmentCone", "GiScreen"]
V3_PATTERN = re.compile("|".join(re.escape(t) for t in V3_TOKENS))
V3_EXEMPT = TEST_EXEMPT
FORK_MEDIA_PATTERN = re.compile(r"\bjah_screen_cone\b")
# v4 (irisgl/engine with its media, irisgl/document, src/, the fork's Vulkan render system): the texts that describe a
# live no-ray route
V4_PATTERN = re.compile(r"no-rays?(?!-cut)|rays off|without rays", re.IGNORECASE)
# each fed text and the match it must red on (lower case)
V4_FED = [("the no-rays boot", "no-rays"), ("the NO-RAY SPECULAR", "no-ray"), ("at the no-ray tier", "no-ray"),
          ("the no-ray integrate's", "no-ray"), ("--no-ray-query", "no-ray"), ("a device with rays OFF", "rays off"),
          ("a chain without rays marches", "without rays")]
V4_TOPS = ("irisgl/engine", "irisgl/document", "src", "irisgl/lab", "irisgl/referee")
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


def pattern_hits(files, pattern):
    """[(path, line number, what)] of `pattern` on every line of `files` ({path: text})."""
    return [(path, n, m.group(0).strip()) for path in sorted(files)
            for n, line in enumerate(files[path].splitlines(), 1) for m in pattern.finditer(line)]


def sources(root, top, exts):
    files = {}
    for d, _, names in os.walk(os.path.join(root, top)):
        for name in names:
            if os.path.splitext(name)[1] in exts:
                p = os.path.join(d, name)
                with open(p, errors="replace") as f:
                    files[os.path.relpath(p, root)] = f.read()
    return files


# v1's trees: the Studio's and the document's, where the scene's codec lives (SAVED-SCENE-FORMAT-1 stage 2)
V1_TOPS = ("src", "irisgl/document", "irisgl/lab", "irisgl/referee")   # (lab, referee: read under src/ until 4B.4 moved them)


def v1_hits(files):
    """hits() over the files of `files` ({path: text}) that lie under V1_TOPS."""
    return hits({p: t for p, t in files.items() if any(p.startswith(top + "/") for top in V1_TOPS)})


def main(root):
    files = {}
    for top in V1_TOPS:
        tree = sources(root, top, (".cpp", ".h", ".hpp", ".js", ".ui", ".in", ".txt", ".md"))
        check(len(tree) > {"src": 100, "irisgl/document": 20}.get(top, 0), "premise: the %s/ tree is read (%d files)"
              % (top, len(tree)))
        files.update(tree)
    for t in TOKENS:
        for fed_path in ("src/fed.cpp", "irisgl/document/format/fed.cpp"):
            fed = v1_hits({fed_path: "int a;\n// %s\n" % t})
            check(fed == [(fed_path, 2, t)], "the lint is fed one '%s' in %s and reds on it" % (t, fed_path))
    found = v1_hits(files)
    for path, n, t in found[:40]:
        print("    %s:%d: %s" % (path, n, t), flush=True)
    check(not found, "no src/ or irisgl/document file names a rays-off switch or the backdrop (%d hits)" % len(found))

    tests = {}
    for top in ("tests", "irisgl/tests"):   # Studio's suite and the engine's
        tree = sources(root, top, (".cpp", ".h", ".hpp", ".js", ".in", ".txt", ".cmake", ".py", ".sh", ".lab"))
        check(len(tree) > {"tests": 100}.get(top, 0), "premise: the %s/ tree is read (%d files)" % (top, len(tree)))
        tests.update(tree)
    for fed_text, what in (("e->setRayTracing(true);", "setRayTracing("),
                           ("const RayTracingMode m{};", "RayTracingMode"),
                           ("if (e->rayTracing()) {}", "->rayTracing()"),
                           ('ENVIRONMENT "JAHSHAKA_NO_RAY_QUERY=1"', "NO_RAY_QUERY"),
                           ("if (!e->rayQueryAvailable()) {\n    std::printf(\"SKIP\\n\");\n    return 77;\n}",
                            "a rays return 77")):
        fed = test_hits({"tests/fed.cpp": fed_text + "\n"})
        check(len(fed) == 1 and fed[0][2] == what, "the tests/ lint is fed one '%s' and reds on it (%s)" % (what, fed))
    quiet = test_hits({"tests/fed.cpp": "if (!s->rayTracingResolved()) {}\nif (!monado) return 77;\n"
                                        "if (!e->rayQueryAvailable()) return 1;\n"})
    check(not quiet, "the tests/ lint is quiet on the predicate that stays and on a skip that reads no ray answer (%s)"
          % quiet)
    found = test_hits(tests)
    for path, n, t in found[:60]:
        print("    %s:%d: %s" % (path, n, t), flush=True)
    check(not found, "no tests/ file names a deleted ray switch or skips for want of rays (%d hits)" % len(found))

    engine = {}
    for top in ("irisgl/engine", "irisgl/mirror"):
        engine.update(sources(root, top, (".cpp", ".h", ".hpp", ".txt", ".cmake", ".any", ".glsl", ".comp", ".md")))
    check(len(engine) > 100, "premise: irisgl/engine and irisgl/mirror are read (%d files)" % len(engine))
    for fed_text, what in (("virtual void setRayTracing(bool) = 0;", "setRayTracing"),
                           ("enum class RayTracingMode { Auto, Off, On };", "RayTracingMode"),
                           ("bool rayTracingResolvedFor(int) const;", "rayTracingResolvedFor"),
                           ("bool rayReflectionsWanted() const;", "rayReflectionsWanted"),
                           ('getenv("JAHSHAKA_NO_RAY_QUERY")', "JAHSHAKA_NO_RAY_QUERY"),
                           ("Ogre::VulkanDevice::msRayQueryAllowed = true;", "msRayQueryAllowed"),
                           ("#if JAH_RAY_QUERY", "#if JAH_RAY_QUERY"),
                           ("#else   // !JAH_RAY_QUERY", "#else   // !JAH_RAY_QUERY"),
                           ("#ifdef JAH_RAY_QUERY", "#ifdef JAH_RAY_QUERY")):
        fed = pattern_hits({"irisgl/engine/src/fed.cpp": fed_text + "\n"}, ENGINE_PATTERN)
        check(len(fed) == 1 and fed[0][2] == what, "the engine lint is fed one '%s' and reds on it (%s)" % (what, fed))
    quiet = pattern_hits({"irisgl/engine/src/fed.cpp": "bool rayTracingResolved() const override;\n"
                                                       "if (e->rayQueryAvailable()) {}\nif(JAH_RAY_QUERY_OK)\n"
                                                       "#if defined(__linux__)\n"}, ENGINE_PATTERN)
    check(not quiet, "the engine lint is quiet on the predicate that stays and on the configure variable (%s)" % quiet)
    found = pattern_hits(engine, ENGINE_PATTERN)
    for path, n, t in found[:40]:
        print("    %s:%d: %s" % (path, n, t), flush=True)
    check(not found, "no irisgl/engine or irisgl/mirror file names a deleted ray switch or the compile-out (%d hits)"
          % len(found))
    fork = sources(root, "irisgl/thirdparty/ogre-next/RenderSystems/Vulkan", (".cpp", ".h"))
    check(len(fork) > 20, "premise: the fork's Vulkan render system is read (%d files)" % len(fork))
    found = pattern_hits(fork, FORK_PATTERN)
    for path, n, t in found[:20]:
        print("    %s:%d: %s" % (path, n, t), flush=True)
    check(not found, "the fork's Vulkan render system names no msRayQueryAllowed (%d hits)" % len(found))

    for t in V3_TOKENS:
        fed = pattern_hits({"irisgl/engine/src/fed.cpp": "int a;\n// %s\n" % t}, V3_PATTERN)
        check(len(fed) == 1 and fed[0][2] == t, "the v3 lint is fed one '%s' and reds on it (%s)" % (t, fed))
    quiet = pattern_hits({"irisgl/engine/src/fed.cpp": "pp.screen[3] = chainD.ssrMarchPhase;\n"
                                                       "materialPass(\"Jahshaka/SsrHistoryDepth\");\n"
                                                       "#include \"jah_ssr_march.glsl\"\n"
                                                       "rq_probe_integrate.comp; st.integrateMs\n"}, V3_PATTERN)
    check(not quiet, "the v3 lint is quiet on what stays (%s)" % quiet)
    v3 = dict(engine)
    v3.update({p: t for p, t in tests.items() if p not in V3_EXEMPT})
    found = pattern_hits(v3, V3_PATTERN)
    for path, n, t in found[:60]:
        print("    %s:%d: %s" % (path, n, t), flush=True)
    check(not found, "no irisgl/engine, irisgl/mirror or tests/ file names a no-ray producer, its route word or its "
          "fallback (%d hits)" % len(found))
    pbs = sources(root, "irisgl/thirdparty/ogre-next/Samples/Media/Hlms/Pbs", (".any", ".glsl"))
    check(len(pbs) > 20, "premise: the fork's Pbs media is read (%d files)" % len(pbs))
    found = pattern_hits(pbs, FORK_MEDIA_PATTERN)
    for path, n, t in found[:20]:
        print("    %s:%d: %s" % (path, n, t), flush=True)
    check(not found, "the fork's Pbs media names no jah_screen_cone (%d hits)" % len(found))

    for text, want in V4_FED:
        fed = pattern_hits({"irisgl/engine/media/fed.any": "int a;\n// %s text\n" % text}, V4_PATTERN)
        check(len(fed) == 1 and fed[0][2].lower() == want, "the v4 lint is fed '%s' and reds on it (%s)" % (text, fed))
    quiet = pattern_hits({"irisgl/engine/src/fed.cpp": "// NO-RAY-CUT-1 stage 5; there is no rays-off route\n"
                                                       "// every scene's lamp rays cleared first\n"
                                                       "// a device without ray query is refused; rays or no rays\n"},
                         V4_PATTERN)
    check(not quiet, "the v4 lint is quiet on the spec's name and on what is not a no-ray route (%s)" % quiet)
    v4 = {p: t for p, t in list(engine.items()) + list(files.items()) + list(fork.items())
          if any(p.startswith(top + "/") for top in V4_TOPS) or p in fork}
    check(all(any(p.startswith(top) for p in v4) for top in ("irisgl/engine/media/", "irisgl/document/", "src/")),
          "premise: the v4 scan reads irisgl/engine's media, irisgl/document and src/ (%d files)" % len(v4))
    found = pattern_hits(v4, V4_PATTERN)
    for path, n, t in found[:60]:
        print("    %s:%d: %s" % (path, n, t), flush=True)
    check(not found, "no irisgl/engine (media included), irisgl/document, src/ or fork Vulkan render system file "
          "describes a live no-ray route, tier or pose (%d hits)" % len(found))
    print("source.no_ray_route: %s" % ("FAILED (%d)" % len(FAIL) if FAIL else "PASSED"), flush=True)
    return 1 if FAIL else 0


if __name__ == "__main__":
    sys.exit(main(os.path.abspath(sys.argv[1])))
