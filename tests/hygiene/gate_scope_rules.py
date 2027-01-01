#!/usr/bin/env python3
"""source.gate_scope_rules — THE SCOPING TOOL'S OWN GUARD (lane STUDIO-SMALL-A).

`scripts/gate-scope.py` decides which suites a lane runs, so a defect in it is
invisible by construction: the wrong answer is a SHORTER gate, and a shorter
gate passes. One such defect shipped and cost SQUARE-1 a green gate that tested
nothing (ledger §620 item 5):

    cd build-linux
    python3 ../scripts/gate-scope.py <range> --build . --run
        gate-scope: 1 touched path(s)
          src/services/vrworld.cpp
              -> tests/player; tests/ui; ... ; rule ^src/services/vrworld
        SCOPED tier: NOTHING to gate — every touched path is docs/scripts/data
        $ echo $?
        0

The mechanism: `--build .` was resolved against the REPO ROOT, `ctest
--show-only=json-v1` in an unconfigured directory prints an empty inventory and
exits 0 (measured), and `add()` keeps only names the inventory knows — so every
suite the rules had just chosen was filtered out, silently, and the tool
reported an empty gate as success while printing the rationale for sixteen test
directories it had decided to skip.

THE CASES, each a rule of the tool rather than a number:
  1. A CODE PATH SELECTS ROWS: src/services/vrworld.cpp selects the vr app rows (its area rule); no smoke row for a
     product path.
  2. `--build .` FROM INSIDE THE BUILD DIR MEANS THE BUILD DIR — the same selection as the absolute form.
  3. A DIRECTORY THAT IS NOT A BUILD DIR IS AN ERROR (exit 2, naming it), not an empty answer.
  4. THE HONEST EMPTY SELECTION SURVIVES: a docs-only change selects nothing and exits 0.
  5. A source file with no precise rule still reaches rows.
  8. The Atom rows ride the Atom media and HlmsAtom; a fork pin without a readable diff reaches every row by rule.
  10. A suite registered through a helper (jah_gpu_exclusive_test) belongs to the directory that CALLS the helper.
  11. THE SUBJECTS SELECT THEIR SUITES (the suites audit's S1/S2).
  15. A symlinked root is the same tree (with case 2: `--build .` through a fresh symlink).
  16-26. THE SUBSYSTEM TABLE (speed_cases below): a representative file per table line, the core by what changed (a
      Types.h field add, OgreEngine.cpp's frame loop vs vrHaptic, a comment), the fork by component, the picture set,
      the tools' rows for the tools' paths, a fallback that is never the whole inventory.
  27. A NEVER-COMPILED OBJECT (an on-demand target's, outside `all`) still reads its headers (never_compiled_case below).

Run: gate_scope_rules.py <source-dir> <build-dir>
"""

import json
import re
import os
import subprocess
import sys
import shutil
import tempfile
import threading

FAILURES = []


def run(args, cwd):
    p = subprocess.run([sys.executable] + args, cwd=cwd, capture_output=True, text=True)
    return p.returncode, p.stdout, p.stderr


def check(ok, what):
    print(("  ok: " if ok else "  FAIL: ") + what)
    if not ok:
        FAILURES.append(what)


def speed_cases(source, build):
    """16-24 (TESTING-SPEED-A item 4-6; SPECS/TESTING_SPEED_SPEC.md §2 A4, A6, A7): THE SUBSYSTEM TABLE. RED ON THE BASE
    (0beeac4d3): no table, no picture set, no lane rows — OgreChain.cpp selected 415 rows (gi among them), OgreEngine.cpp
    any edit every row, OgreLod the whole engine family."""
    import copy
    import importlib.util
    spec = importlib.util.spec_from_file_location("gate_scope_t", os.path.join(source, "scripts", "gate-scope.py"))
    gs = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(gs)
    if not hasattr(gs, "ENGINE_SUBSYSTEMS"):
        check(False, "16. scripts/gate-scope.py carries THE SUBSYSTEM TABLE (ENGINE_SUBSYSTEMS)")
        return
    gs.bind_root(build)
    inv0 = gs.load_inventory(build)
    graph = gs.gate_graph.NinjaGraph.load(build)
    if graph is not None and graph.deps_objects == 0:
        graph = None
    fam = lambda n: {inv0[n]["dir"], n.split(".", 1)[0]}

    lints = {n for n in inv0 if n.startswith("source.") and not (inv0[n]["labels"] & gs.NEVER_SELECTED)}

    def sel(files, revs=None):
        """The selection of `files` WITHOUT the source.* lints, which ride every non-empty diff (TOOLING-2, lint_rows:
        asserted here once, below) — the cases read what the change itself reaches."""
        real = gs.Revs
        if revs is not None:
            gs.Revs = revs
        try:
            S = gs.select(files, "BASE..TIP" if revs is not None else None, build, graph=graph,
                          inv=copy.deepcopy(inv0), quiet_graph=True)
        finally:
            gs.Revs = real
        S.lints_selected = lints <= set(S.selected) if files else not (lints & set(S.selected))
        for n in lints:
            if not S.inv[n]["labels"] & {"hygiene", "tooling"} or n not in S.selected: continue
            if not str(S.selected[n]).startswith("a lint:"): continue      # a path that names the lint keeps it
            S.selected.pop(n, None)
        return S

    def of(S, f):
        return sorted(n for n in S.selected if f in fam(n))

    def strictly(S, f):
        """rows of family f by BOTH their directory and their name (cloud_2d.* live in tests/gi; the ray-traced
        reflection rows are named gi.rt_* in tests/rtreflect): a `never` check reads these"""
        return sorted(n for n in S.selected if inv0[n]["dir"] == f and n.split(".", 1)[0] == f)

    # 16. one representative file per line of the table: its rows, and NOT a gi row for a bloom file
    for path, want, never in (
            ("irisgl/engine/src/OgreChain.cpp", ["hdr", "ssr", "looks"], ["gi"]),
            ("irisgl/engine/media/Hlms/Jahshaka/JahDisplayEncode_ps.glsl", ["hdr"], ["gi"]),
            ("irisgl/engine/src/OgrePhotonView.cpp", ["gi"], ["hdr"]),
            ("irisgl/engine/src/OgreAtomPass.cpp", ["atom"], ["gi"]),
            ("irisgl/engine/src/OgreShadow.cpp", ["shadow", "lights"], ["gi", "hdr"]),
            ("irisgl/engine/src/OgreSky.cpp", ["sky"], ["gi", "hdr"]),
            ("irisgl/engine/src/OgreParticles.cpp", ["particles"], ["gi", "hdr"]),
            ("irisgl/engine/src/OgrePlanar.cpp", ["ssr", "mirror"], ["gi"]),
            ("irisgl/engine/src/OgreVrSession.cpp", ["vr"], ["gi", "hdr"]),
            ("irisgl/engine/src/OgreSkeleton.cpp", ["skeletal"], ["gi", "hdr"]),
            ("irisgl/engine/src/OgreDecals.cpp", ["looks"], ["gi"]),
            ("irisgl/engine/src/OgreGpuCull.cpp", ["atom", "scale"], ["gi", "hdr"]),
            ("irisgl/engine/src/OgreShaderCache.cpp", ["shadercache"], ["gi", "hdr"])):
        S = sel([path])
        got = {f: of(S, f) for f in want}
        bad = {f: [n for n in strictly(S, f) if not inv0[n].get("screenshot")][:3] for f in never
               if [n for n in strictly(S, f) if not inv0[n].get("screenshot")]}
        check(all(got.values()) and not bad and not S.fallback and not S.full_tier,
              "16. %s -> %s (%s), never %s (%s)" % (path, "+".join(want), {k: len(v) for k, v in got.items()},
                                                   "/".join(never), bad))
    check([p for p, _, _ in gs.ENGINE_SUBSYSTEMS if re.search(p, "media/Photon/Voxel/Voxelizer_cs.glsl")][:1]
          and gs.ENGINE_SUBSYSTEMS[[i for i, (p, _, _) in enumerate(gs.ENGINE_SUBSYSTEMS)
                                    if re.search(p, "media/Hlms/Jahshaka/JahVoxelGather_cs.glsl")][0]][1][0] == "gi",
          "16. the table is FIRST MATCH, specific -> generic: a GI shader in media/Hlms/Jahshaka is the gi line's")

    # 17. THE CORE, by what changed: a Types.h field ADDED and used by one engine TU -> that TU's subsystem only
    tpath, upath = "irisgl/engine/include/jahshaka/engine/PhotonStatus.h", "irisgl/engine/src/OgrePhotonView.cpp"
    ta = open(os.path.join(source, tpath), errors="replace").read()
    ua = open(os.path.join(source, upath), errors="replace").read()
    anchor = "struct GatherStatus {\n"
    tb = ta.replace(anchor, anchor + "    float tsaProbeField = 0.0f;\n", 1)
    ub = ua + "\nstatic float tsaProbeUse(const jahshaka::engine::GatherStatus &s) { return s.tsaProbeField; }\n"
    texts = {tpath: (ta, tb), upath: (ua, ub)}

    def fake(texts_):
        import tempfile

        class FakeRevs(gs.Revs):
            def __init__(self, rng):
                super().__init__(rng); self.base, self.tip = "BASE", "TIP"
            def pair(self, p): return ("BASE", "TIP")
            def texts(self, p):
                if p in texts_: return texts_[p]
                try: t = open(os.path.join(source, p), errors="replace").read()
                except OSError: t = ""
                return t, t
            def diff_u0(self, p):
                if p not in texts_: return ""
                a, b = texts_[p]
                with tempfile.TemporaryDirectory() as d:
                    open(os.path.join(d, "a"), "w").write(a); open(os.path.join(d, "b"), "w").write(b)
                    return subprocess.run(["git", "diff", "--no-index", "-U0", "a", "b"], cwd=d, capture_output=True,
                                          text=True).stdout
        return FakeRevs
    check(anchor in ta, "17. the anchor `struct GatherStatus {` is in PhotonStatus.h")
    S = sel([tpath, upath], revs=fake(texts))
    nonshot = [n for n in strictly(S, "vr") if not inv0[n].get("screenshot") and not inv0[n].get("picture_arms")]
    hdr_ = [n for n in strictly(S, "hdr") if not inv0[n].get("screenshot")]
    check(of(S, "gi") and not hdr_ and not nonshot and not S.fallback,
          "17. a PhotonStatus.h field ADDED and used by OgrePhotonView.cpp -> the users' subsystem (gi %d + the screenshot rows), "
          "no hdr row, no other vr row (%s)" % (len(of(S, "gi")), (hdr_ + nonshot)[:4]))
    # 18. OgreEngine.cpp by the ENCLOSING FUNCTION: a frame-loop edit -> every engine fixture + the picture set; a VR edit
    ep = "irisgl/engine/src/OgreEngine.cpp"
    ea = open(os.path.join(source, ep), errors="replace").read()
    fx = None
    # (the frame's BODY is runFrame since ENGINE-UPGRADE-U3 stage 1: renderOneFrame is one turn of the render loop)
    for fn, needle in (("runFrame", "bool OgreEngine::runFrame(FrameInput &record, bool any) {\n"),
                       ("vrHaptic", "bool OgreEngine::vrHaptic(int hand, float amplitude01, float seconds) {\n")):
        check(needle in ea, "18. %s is in OgreEngine.cpp" % fn)
        if needle not in ea:
            continue
        S = sel([ep], revs=fake({ep: (ea, ea.replace(needle, needle + "    (void)0x5a; // tsa\n", 1))}))
        if fn == "runFrame":
            fx = S
            pics = [n for n, t in inv0.items() if t.get("picture")]
            # (TEST-CUT-1: "every engine fixture" is the set, not a count — the cut left 205 rows of 860)
            check(set(S.engine_fixture_rows()) <= set(S.selected) and all(p in S.selected for p in pics) and of(S, "gi")
                  and of(S, "hdr"),
                  "18. an edit inside the frame body (runFrame) -> every engine fixture + the picture set + every rendering app "
                  "row (%d rows)" % len(S.selected))
        else:
            check(of(S, "vr") and not of(S, "gi") and not of(S, "hdr") and len(S.selected) < 120,
                  "18. an edit inside vrHaptic -> the vr rows only (%d rows, gi %d, hdr %d)"
                  % (len(S.selected), len(of(S, "gi")), len(of(S, "hdr"))))
    check(gs.gate_graph.enclosing_functions("bool X::init(int a) {\n  auto f = [&]() {\n    a++;\n  };\n}\n",
                                            "bool X::init(int a) {\n  auto f = [&]() {\n    a += 2;\n  };\n}\n",
                                            [(3, 1, 3, 1)]) == {"init": 2},
          "18. the walk steps OUT of a lambda to its member function, and `init` stays `init` (no generic-word filter)")
    # 18b. THE INVENTORY READS WHAT CTEST READS (ROUTE-ROWS-1, 2026-11-04: source.timeout_cap died copying a scratch
    # CTestTestfile a sibling row - tooling.width_pair - had made and deleted under the build while it walked): the top
    # CTestTestfile and its subdirs() chain only - a scratch build under the tree is never read, and a named subdir that
    # vanished is skipped, never a crash. FED THE VIOLATION: the old os.walk lists the scratch file.
    tdir = tempfile.mkdtemp(prefix="gsr-ctestfiles-")
    try:
        for rel, body in ((".", 'subdirs("a")\nsubdirs("gone")\n'), ("a", 'subdirs("b")\n'), ("a/b", ""),
                          ("a/scratch-x/clean", 'subdirs("y")\n')):
            os.makedirs(os.path.join(tdir, rel), exist_ok=True)
            open(os.path.join(tdir, rel, "CTestTestfile.cmake"), "w").write(body)
        got = [r for r, _, _ in gs.gate_graph.ctest_testfiles(tdir)]
        walked = sorted(os.path.relpath(dp, tdir) for dp, _, fs in os.walk(tdir) if "CTestTestfile.cmake" in fs)
        check(got == [".", "a", "a/b"] and "a/scratch-x/clean" in walked,
              "18b. the inventory's files are ctest's chain (%s), never a scratch build under the tree (the walk "
              "would read %s), and a vanished subdir is skipped" % (got, walked))
    finally:
        shutil.rmtree(tdir, ignore_errors=True)
    # 19. a comment-only edit selects nothing
    ca = open(os.path.join(source, "irisgl/engine/src/OgreChain.cpp"), errors="replace").read()
    S = sel(["irisgl/engine/src/OgreChain.cpp"], revs=fake({"irisgl/engine/src/OgreChain.cpp": (ca, ca + "\n// tsa\n")}))
    check(not S.selected, "19. a comment-only edit of an engine TU selects nothing (%s)" % sorted(S.selected)[:4])
    # 20. the fork BY COMPONENT
    def fork_tok(f):
        ls_ = gs.fork_lines(f)
        return ls_[0][1] if ls_ else None
    check(fork_tok("OgreMain/src/OgreLodStrategy.cpp") == ["engine", "atom", "scale"]
          and fork_tok("RenderSystems/Vulkan/src/OgreVulkanDevice.cpp") == ["*engine-fixtures"]
          and fork_tok("Docs/src/manual.md") == "none" and "*picture" in fork_tok("Components/Hlms/Pbs/src/OgreHlmsPbs.cpp")
          and fork_tok("Components/Atmosphere/src/OgreAtmosphere2Npr.cpp") == ["sky"] and fork_tok("weird/x") is None,
          "20. the fork by component: OgreLod -> engine/atom/scale, RenderSystem_Vulkan -> every engine fixture, Docs -> "
          "none, Hlms/Pbs -> the picture set, Atmosphere -> sky, an unnamed path -> the tier")
    S = sel([])
    S.expand(["*engine-fixtures"], [], "t")
    check(S.selected and all(S.inv[n]["kind"] == "compiled" for n in S.selected),
          "20. every engine fixture is the engine-linking compiled rows (%d, every one compiled)" % len(S.selected))
    # 21. THE PICTURE SET
    pics = sorted(n for n, t in inv0.items() if t.get("picture"))
    arms = sorted(n for n, t in inv0.items() if t.get("picture_arms"))
    check(any(p.startswith("hdr.") for p in pics) and any(inv0[p]["app"] for p in pics) and arms
          and not [p for p in pics if p.split(".")[0] in ("gi", "photon")]
          and not [p for p in pics if inv0[p]["labels"] & gs.NEVER_SELECTED],
          "21. the picture set: the hdr/ssr/looks/mirror fixtures + the screenshot app rows (%d) and arms (%d pools); no "
          "gi/photon row, no measure row" % (len(pics), len(arms)))
    # 22. the tools' rows for the tools' paths
    S = sel(["src/services/sceneeditservice.cpp"])
    hy = [n for n in S.selected if inv0[n]["labels"] & {"hygiene", "tooling"}]
    check(S.selected and not hy, "22. a product path (its rule names the hygiene dir) selects no hygiene/tooling row "
          "(%s)" % hy[:4])
    S = sel(["tests/CMakeLists.txt"])
    check("api.contract" in S.selected, "22. the test harness (tests/CMakeLists.txt) selects the smoke row")
    S = sel(["scripts/gate-scope.py"])
    check("source.testing_rules" in S.selected and "source.gate_scope_rules" in S.selected
          and not [n for n in S.selected if not inv0[n]["labels"] & {"hygiene", "tooling"}],
          "22. a tool path selects the tools' rows (hygiene/tooling) and nothing else")
    # 25. (fix round item 11) OgreScene.cpp / OgreView.cpp BY THE FUNCTION: every top-level function named in its map; a
    # mapped edit reaches its map's rows; an UNNAMED function reaches every engine fixture + the picture set, NOT the app rows
    for cp, m_ in gs.CORE_FUNCTION_MAPS.items():
        lines_ = gs.gate_graph.strip_cxx(open(os.path.join(source, cp), errors="replace").read())
        outer_ = set(gs.gate_graph._outer_scopes(lines_)) - {None}
        check(not (outer_ - set(m_)), "25. every top-level function of %s is named in its map (%d; unnamed: %s)"
              % (os.path.basename(cp), len(outer_), sorted(outer_ - set(m_))[:6]))
    vp = "irisgl/engine/src/OgreView.cpp"
    va = open(os.path.join(source, vp), errors="replace").read()
    nd = re.search(r"void OgreView::updateParticles\([^)]*\)[^{]*\{\n", va)
    if nd:
        S = sel([vp], revs=fake({vp: (va, va.replace(nd.group(0), nd.group(0) + "    (void)0x5a; // tsa\n", 1))}))
        check(of(S, "particles") and not of(S, "gi") and not of(S, "hdr") and len(S.selected) < 80,
              "25. an edit inside OgreView::updateParticles -> the particles rows only (%d rows)" % len(S.selected))
    tail_ = va + "\nstatic int tsaUnnamedThing() { return 0x5a; }\n"
    S = sel([vp], revs=fake({vp: (va, tail_)}))
    # (the rows whose law reads every Vulkan call - JAH_WHOLE_ENGINE, the validation pair - ride every engine code change)
    apps = [n for n in S.selected if inv0[n]["app"] and not inv0[n].get("picture") and not inv0[n].get("picture_arms")
            and not inv0[n].get("whole_engine")]
    pics = [n for n, t in inv0.items() if t.get("picture")]
    whole = [n for n, t in inv0.items() if t.get("whole_engine")]
    check(all(p in S.selected for p in pics) and set(S.engine_fixture_rows()) <= set(S.selected) and not apps
          and whole and set(whole) <= set(S.selected),
          "25. an UNNAMED function of OgreView.cpp -> every engine fixture + the picture set + the whole-engine rows %s "
          "(%d rows), no other app row (%s)" % (whole, len(S.selected), apps[:4]))
    # round 15: a function the map does not name is read by its NAME's keyword first (reflect-fix-1's readSsrHistoryHdr)
    S = sel([vp], revs=fake({vp: (va, va + "\nstatic int readSsrTsaHistory() { return 0x5a; }\n")}))
    fams_ = {n.split(".")[0] for n in S.selected}
    check(S.selected and "ssr" in fams_ and not fams_ & {"vr", "particles", "ui", "hdr"} and len(S.selected) < 100,
          "25. round 15: a NEW OgreView function named by a keyword (readSsrTsaHistory: 'Ssr') -> the reflection rows "
          "only, never every engine fixture (%d rows: %s)" % (len(S.selected), sorted(fams_)[:8]))
    # round 21: THE SCENE'S ONE LIGHT LIST (P1C-LIGHT-LIST) has its table line: the light rows, scale.lights (archived: archive/tests/scale), the GI and
    # Atom (its three consumers) — never "no rule, no symbol, no graph owner"
    S = sel(["irisgl/engine/src/SceneLightList.cpp"])
    fams_ = {n.split(".")[0] for n in S.selected}
    check({"lights", "gi", "atom"} <= fams_ and not S.fallback and not S.full_tier
          and not fams_ & {"vr", "ui", "particles"},
          "26. round 21: SceneLightList.cpp -> the light rows + gi + atom, no fallback (%d rows: %s)"
          % (len(S.selected), sorted(fams_)[:10]))
    # 26. (fix round items 3, 5) src/viewport/ reaches the picture set; a Jahshaka Hlms PIECE reaches Atom besides its
    # line; the fork's Hlms Pbs/Common lines reach Atom
    S = sel(["src/viewport/enginerenderdriver.cpp"])
    check(all(p in S.selected for p in pics), "26. src/viewport/ -> the whole picture set (%d of %d)"
          % (sum(p in S.selected for p in pics), len(pics)))
    S = sel(["irisgl/engine/media/Hlms/Jahshaka/JahFog_piece_vs_piece_ps.any"])
    check(of(S, "sky") and of(S, "atom"),
          "26. a Jahshaka Hlms piece (JahFog_piece_*) -> its line (sky) + atom (HlmsAtom compiles it)")
    check(all(t_ in (fork_tok(f_) or []) for f_ in ("Components/Hlms/Pbs/src/OgreHlmsPbs.cpp",
                                                    "Samples/Media/Hlms/Pbs/Any/Main/800.PixelShader_piece_ps.any")
              for t_ in ("atom", "engine.atom_")),
          "26. the fork's Hlms Pbs/Common lines reach atom + engine.atom_")
    # 4. the honest empty selection (docs only); 5. a source file with no precise rule still reaches rows
    S = sel(["docs/BUILDING_LINUX.md"])
    check(not S.selected and not S.fallback, "4. a docs-only change selects nothing but the lints (%s)" % sorted(S.selected)[:3])
    check(S.lints_selected and lints, "4. ...and every source.* lint rides it (%d: the lints ride every non-empty diff)"
          % len(lints))
    check(bool(sel(["src/io/scenereader.cpp"]).selected), "5. src/io/scenereader.cpp (no precise rule) still reaches rows")
    # 8. the Atom media and HlmsAtom reach the decode's own rows; the fork pin with no diff to read reaches every row
    for path in ("irisgl/engine/media/Hlms/Atom/Any/800.Atom_piece_ps.any", "irisgl/engine/src/HlmsAtom.cpp"):
        S = sel([path])
        check([n for n in S.selected if n.startswith(("engine.atom_", "atom."))], "8. %s reaches the Atom rows" % path)
    check(bool(sel(["irisgl/thirdparty/ogre-next"]).full_tier), "8. the fork pin with no diff to read reaches every row")
    # 10. a row registered through a helper (jah_gpu_row's add_test is in irisgl/tests/cmake/rows.cmake) is its CALL SITE's: a
    # change to a test source selects its own row
    S = sel(["irisgl/tests/gi/test_gi_rayquery.cpp"])
    check("gi.rayquery" in S.selected,
          "10. irisgl/tests/gi/test_gi_rayquery.cpp selects its own row gi.rayquery (%d rows)" % len(S.selected))
    # 11. THE SUBJECTS SELECT THEIR GUARDS (the suites audit's S1/S2)
    # (TEST-CUT-1: the archived guards left the tuples — OgreChain.cpp's engine.atom_*, meshbake.cpp's atom.cluster_* and
    # engine.lod_rule_parity (archived: archive/tests/engine), projectarchiver.cpp's archive.responsive (archived: archive/tests/archive); the archive's kept row is a `measure` row, which
    # the reach never selects)
    for path, rows in (("irisgl/engine/src/OgreChain.cpp", ("defaults.exposure_plane",)),
                       ("src/services/avatarassets.cpp", ("avatar.responsive",)),
                       ("src/modules/avatar/api/avatarapi.cpp", ("avatar.responsive",))):
        S = sel([path])
        for r in rows:
            check(r in inv0 and r in S.selected and not S.fallback, "11. %s selects %s" % (path, r))
    # 27. A SANITIZER TWIN RUNS ONLY IN THE STAGE-CLOSE FULL JOB (TEST-COST-1 stage C; its laws are its plain row's, R17): a
    # change to the twins' one source reaches the plain row, which is selected; its `long` twin is reached and NEVER
    # selected; FAST (the `ship` label) holds the plain row alone
    for src_, plain_ in (("irisgl/tests/ssr/test_ssr.cpp", "ssr.engine"), ("irisgl/tests/looks/test_looks.cpp", "looks.engine"),
                         ("irisgl/tests/distortion/test_distortion.cpp", "distortion.engine"),
                         ("tests/planar/test_planar.cpp", "engine.planar")):
        R = gs.reach([src_], None, build)
        twin_ = plain_ + "_asan"
        check(twin_ in inv0 and "long" in inv0[twin_]["labels"] and plain_ in R["rows"] and twin_ not in R["rows"]
              and twin_ in R["never_selected"] and "ship" in inv0[plain_]["labels"]
              and "ship" not in inv0[twin_]["labels"],
              "27. %s selects %s; its long twin %s is reached and never selected (the full job's); FAST holds %s alone "
              "(rows %d; never selected %s)" % (src_, plain_, twin_, plain_, len(R["rows"]), R["never_selected"][:4]))
    # 24. a fallback is its directory's subsystem, never the tier
    S = sel(["tests/gi/tsa_new_dir/input.bin"])
    gi_rows = [n for n, t in inv0.items() if t["dir"] == "gi"]
    check(not S.full_tier and set(S.selected) <= set(gi_rows) and S.selected,
          "24. a new tests/ data path selects ITS DIRECTORY's rows (%d of tests/gi), never the whole tier"
          % len(S.selected))
    S = sel(["newtopdir/tool.cpp"])
    check(S.fallback and not S.full_tier and not S.selected,
          "24. ...and a top-level path no directory rule owns selects nothing more (never the tier)")
    # 28. THE ENGINE's SCRIPT ROWS ARE SELECTED BY A RULE (SCRIPT-IN-ENGINE-1 S7): a src/script/ or jahengine/ change
    # selects script.* and EVERY ROW WHOSE COMMAND RUNS jahengine - read from the command line, never a list of names: a
    # script row registered tomorrow (here a synthetic one in another directory, named nothing like odd_size) is selected
    # the day it exists. RED on 6efb7d6c5's rule (it named rtreflect.odd_size by hand).
    scripted = [n for n, t in inv0.items() if any(os.path.basename(str(w)) == "jahengine" for w in t.get("cmd") or [])]
    if not scripted:
        check(False, "28. the build registers a jahengine row (rtreflect.odd_size) to model the rule on")
    else:
        inv1 = copy.deepcopy(inv0)
        probe = copy.deepcopy(inv0[scripted[0]])
        probe["dir"] = "lights"
        inv1["lights.zz_script_probe"] = probe
        S = gs.select(["irisgl/engine/src/script/commands_view.cpp"], None, build, graph=graph, inv=inv1, quiet_graph=True)
        want = set(scripted) | {"lights.zz_script_probe"} | {n for n in inv0 if n.startswith("script.")}
        stray = sorted(n for n in S.selected if inv1[n]["kind"] != "app" and n not in want
                       and not n.startswith("source.") and not (inv1[n]["labels"] & {"hygiene", "tooling"}))
        check(want <= set(S.selected) and not stray,
              "28. a src/script/ change selects script.* and every row whose command runs jahengine (%d, a new one "
              "included), nothing else of the engine (%s)" % (len(want), stray[:4]))


def never_compiled_case(source):
    """27. A NEVER-COMPILED OBJECT STILL READS ITS HEADERS (ENGINE-HEADERS-1 stage 0): a toy ninja build (cc, deps = gcc) whose
    `all` builds one executable; a twin object of the same source and a lone object of its own source sit outside `all` (an
    on-demand target's: no deps record). A header each reads reaches their executables - the twin's by its plain copy's
    record, the lone one's by the compiler's `-M` (compile_commands.json), and a header the lone source starts to include
    after the first read reaches it too (the cached answer follows the source's mtime). Red before: x.h reached exe_plain
    alone and y.h nothing - the sanitizer rows of a fresh tree lost from every header's selection."""
    import importlib.util
    spec = importlib.util.spec_from_file_location("gate_graph_nc", os.path.join(source, "scripts", "gate_graph.py"))
    gg = importlib.util.module_from_spec(spec)
    sys.modules["gate_graph_nc"] = gg   # (the graph pickles its cache: its class must be importable by name)
    spec.loader.exec_module(gg)
    w = tempfile.mkdtemp(prefix="gate-graph-never-")
    try:
        src, b = os.path.join(w, "src"), os.path.join(w, "build")
        os.makedirs(src)
        os.makedirs(b)
        for f, t in (("x.h", "#define X 1\n"), ("y.h", "#define Y 1\n"), ("z.h", "#define Z 1\n"),
                     ("a.c", '#include "x.h"\nint main(void) { return X - 1; }\n'),
                     ("b.c", '#include "y.h"\nint main(void) { return Y - 1; }\n')):
            open(os.path.join(src, f), "w").write(t)
        objs = (("plain.dir/a.c.o", "a.c"), ("twin.dir/a.c.o", "a.c"), ("lone.dir/b.c.o", "b.c"))
        open(os.path.join(b, "build.ninja"), "w").write(
            "rule C_COMPILER__toy\n  command = cc -MD -MT $out -MF $out.d -c $in -o $out\n  depfile = $out.d\n  deps = gcc\n"
            "rule C_EXECUTABLE_LINKER__toy\n  command = cc $in -o $out\n"
            + "".join("build %s: C_COMPILER__toy %s/%s\n" % (o, src, s) for o, s in objs)
            + "build exe_plain: C_EXECUTABLE_LINKER__toy plain.dir/a.c.o\nbuild exe_twin: C_EXECUTABLE_LINKER__toy twin.dir/a.c.o\n"
            "build exe_lone: C_EXECUTABLE_LINKER__toy lone.dir/b.c.o\nbuild all: phony exe_plain\ndefault all\n")
        # (CMake writes `output` ABSOLUTE in the configuring spelling; the graph is read through ANOTHER spelling of the build
        # below - a symlink, as reach_test's private view and a symlinked root are - and must still find the command)
        json.dump([{"directory": b, "file": "%s/%s" % (src, s), "output": os.path.join(b, o),
                    "command": "cc -c %s/%s -o %s" % (src, s, o)} for o, s in objs], open(os.path.join(b, "compile_commands.json"), "w"))
        p = subprocess.run(["ninja", "-C", b], capture_output=True, text=True)
        if p.returncode != 0:
            check(False, "27. the toy build ran (ninja: %s)" % (p.stdout + p.stderr).strip()[-200:])
            return
        view = os.path.join(w, "view")
        os.symlink(b, view)
        g = gg.NinjaGraph.load(view)
        ex = lambda *n: {os.path.join(view, x) for x in n}   # noqa: E731
        rx, ry = set(g.reach(os.path.join(src, "x.h"))), set(g.reach(os.path.join(src, "y.h")))
        check(rx == ex("exe_plain", "exe_twin") and ry == ex("exe_lone")
              and not os.path.exists(os.path.join(b, "exe_twin")) and not os.path.exists(os.path.join(b, "lone.dir/b.c.o")),
              "27. a never-compiled object reads its headers: x.h reaches the twin's executable by its plain copy's record, "
              "y.h the lone object's by the compiler's -M, neither ever built (x.h %s, y.h %s; lent %s)"
              % (sorted(os.path.basename(e) for e in rx), sorted(os.path.basename(e) for e in ry), sorted(g.deps_lent.values())))
        import time
        time.sleep(0.05)
        open(os.path.join(src, "b.c"), "w").write('#include "y.h"\n#include "z.h"\nint main(void) { return Y - Z; }\n')
        os.utime(os.path.join(b, "build.ninja"))   # (the graph's own cache keys on build.ninja's mtime: a fresh parse)
        g2 = gg.NinjaGraph.load(view)
        rz = set(g2.reach(os.path.join(src, "z.h")))
        check(rz == ex("exe_lone"), "27. ...and a header the lone source starts to include reaches it at the next read (z.h %s)"
              % sorted(os.path.basename(e) for e in rz))
    finally:
        shutil.rmtree(w, ignore_errors=True)


def through_library_case(source):
    """28 (and 30, on its toy build). AN ARCHIVE MEMBER REACHED ONLY THROUGH A MIDDLE LIBRARY's CODE (NOQT-DOCUMENT-1 stage 6: libIrisGL over
    libIrisDocument, Bullet's archives in the latter): a toy build - archive libbt.a (bt_fn), libdoc.so (doc_fn calls bt_fn;
    libbt.a linked in), libgl.so (gl_fn calls doc_fn; links libdoc.so), and three executables linking all three: exe_through
    calls gl_fn alone (it runs bt_fn ONLY through libgl's code), exe_direct calls doc_fn, exe_none calls nothing of ours.
    A change of libbt.a's member reaches exe_through and exe_direct. Red before: exe_through was judged by its OWN references
    into libdoc only (none) and was not selected - a row not run."""
    import importlib.util
    spec = importlib.util.spec_from_file_location("gate_graph_tl", os.path.join(source, "scripts", "gate_graph.py"))
    gg = importlib.util.module_from_spec(spec)
    sys.modules["gate_graph_tl"] = gg   # (the graph pickles its cache: its class must be importable by name)
    spec.loader.exec_module(gg)
    w = tempfile.mkdtemp(prefix="gate-graph-through-")
    try:
        src, b = os.path.join(w, "src"), os.path.join(w, "build")
        os.makedirs(src)
        os.makedirs(b)
        files = {"bt.c": "int bt_fn(void) { return 7; }\n",
                 "doc.c": "int bt_fn(void);\nint doc_fn(void) { return bt_fn(); }\n",
                 "gl.c": "int doc_fn(void);\nint gl_fn(void) { return doc_fn(); }\n",
                 "through.c": "int gl_fn(void);\nint main(void) { return gl_fn() - 7; }\n",
                 "direct.c": "int doc_fn(void);\nint main(void) { return doc_fn() - 7; }\n",
                 "none.c": "int main(void) { return 0; }\n"}
        for f, t in files.items():
            open(os.path.join(src, f), "w").write(t)
        objs = [("%s.dir/%s.o" % (f[:-2], f), f) for f in sorted(files)]
        o = dict((s, ob) for ob, s in objs)
        libs = "libgl.so libdoc.so libbt.a"
        open(os.path.join(b, "build.ninja"), "w").write(
            "rule C_COMPILER__toy\n  command = cc -fPIC -MD -MT $out -MF $out.d -c $in -o $out\n  depfile = $out.d\n  deps = gcc\n"
            "rule C_STATIC_LIBRARY_LINKER__toy\n  command = rm -f $out && ar qc $out $in\n"
            "rule C_SHARED_LIBRARY_LINKER__toy\n  command = cc -shared $in -o $out\n"
            "rule C_EXECUTABLE_LINKER__toy\n  command = cc $in -o $out\n"
            + "".join("build %s: C_COMPILER__toy %s/%s\n" % (ob, src, s) for ob, s in objs)
            + "build libbt.a: C_STATIC_LIBRARY_LINKER__toy %s\n" % o["bt.c"]
            + "build libdoc.so: C_SHARED_LIBRARY_LINKER__toy %s libbt.a\n" % o["doc.c"]
            + "build libgl.so: C_SHARED_LIBRARY_LINKER__toy %s libdoc.so\n" % o["gl.c"]
            + "".join("build exe_%s: C_EXECUTABLE_LINKER__toy %s %s\n" % (n, o[n + ".c"], libs)
                      for n in ("through", "direct", "none"))
            + "build all: phony exe_through exe_direct exe_none\ndefault all\n")
        p = subprocess.run(["ninja", "-C", b], capture_output=True, text=True)
        if p.returncode != 0:
            check(False, "28. the toy build ran (ninja: %s)" % (p.stdout + p.stderr).strip()[-200:])
            return
        g = gg.NinjaGraph.load(b)
        reached = sorted(os.path.basename(e) for e in g.reach_objects(g.members(os.path.join(b, "libbt.a"))))
        check({"exe_through", "exe_direct"} <= set(reached),
              "28. an archive member reached ONLY through a middle library's code (exe -> libgl -> libdoc -> libbt.a's "
              "member) selects its executable, and the direct caller's (%s)" % reached)
        # 30. A COLD SYMBOL CACHE IS READ BY THE POOL (a fresh tree: about 2,000 `nm` one after the other, 45 s under a 60 s cap;
        # gate.selection 55.14 s): every `nm` of the walk runs on a worker, the answer the one the serial walk gives
        nm, real = [], subprocess.run

        def counted(a, **k):
            if a[0] == "nm": nm.append(threading.current_thread() is threading.main_thread())
            return real(a, **k)
        bt = os.path.join(b, "libbt.a")
        subprocess.run = counted
        try:
            g._load_syms(); g._memo, g._closure = {}, {}
            pooled = sorted(os.path.basename(e) for e in g.reach_objects(g.members(bt)))
            cold, serial = list(nm), gg.NinjaGraph.load(b)
            serial._nm_ahead = lambda *a, **k: None
            alone = sorted(os.path.basename(e) for e in serial.reach_objects(serial.members(bt)))
        finally:
            subprocess.run = real
        check(len(cold) > 0 and not any(cold) and len(nm) == 2 * len(cold) and all(nm[len(cold):]) and pooled == alone == reached,
              "30. a cold symbol cache is read by the pool (%d nm, %d on the main thread; the serial walk's %d), one answer"
              % (len(cold), sum(cold), len(nm) - len(cold)))
    finally:
        shutil.rmtree(w, ignore_errors=True)


def wrapper_case(source):
    """29. A WRAPPER IS NEVER THE ROW's SUBJECT (URGENT #258, USAGE-STATS-1 stage 1: `sh fresh_home.sh <home> -- <MCP driver>`
    was read with fresh_home.sh as its script, so the driver's verbs were never read and testing_rules R5 said "no subject"):
    the lock's and the fresh home's argv - either inside the other, with their own options - peel to the command after them;
    a fresh_home.sh with no `--` (a fixture's wipe) stays the row's own command."""
    import importlib.util
    spec = importlib.util.spec_from_file_location("gate_scope_w", os.path.join(source, "scripts", "gate-scope.py"))
    gs = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(gs)
    fh = "/t/irisgl/tests/support/fresh_home.sh"
    cases = [
        (["/usr/bin/sh", fh, "/b/homes/r", "--", "/b/bin/test_usage_mcp", "x"], ["/b/bin/test_usage_mcp", "x"]),
        (["sh", fh, "--warm", "--cache", "engine", "/b/homes/r", "--", "env", "A=1", "/b/bin/jahengine"],
         ["env", "A=1", "/b/bin/jahengine"]),
        (["/t/scripts/gpu-exclusive.sh", "--label", "l", "/bin/bash", fh, "/h", "--", "bash", "/t/tests/x/run.sh", "/b/bin/Jahshaka"],
         ["bash", "/t/tests/x/run.sh", "/b/bin/Jahshaka"]),
        ([fh, "/h", "--", "/t/scripts/gpu-exclusive.sh", "--run-timeout", "9", "/b/bin/test_x"], ["/b/bin/test_x"]),
        (["sh", fh, "--reset", "/h"], ["sh", fh, "--reset", "/h"]),
    ]
    got = [(c, getattr(gs, "row_subject", lambda x: None)(c)) for c, _ in cases]
    bad = [(c, g, w) for (c, g), (_, w) in zip(got, cases) if g != w]
    check(not bad, "29. a row's wrappers (gpu-exclusive.sh, fresh_home.sh ... --) peel to its subject; a wipe stays itself%s"
          % ("" if not bad else " - " + "; ".join("%s -> %s (want %s)" % (" ".join(c)[:60], g, w) for c, g, w in bad[:3])))


def main(source, build):
    tool = os.path.join(source, "scripts", "gate-scope.py")
    if not os.path.isfile(os.path.join(build, "CTestTestfile.cmake")):
        print("gate_scope_rules: %s is not a configured build dir" % build)
        return 2
    rows_of = lambda out: set((json.loads(out) if out.strip().startswith("{") else {}).get("rows", []))
    # 1. a code path selects rows, the ones its rule names, and NOT a compiled row whose executable lacks the file
    code, out, err = run([tool, "--files", "src/services/vrworld.cpp", "--build", build, "--json"], source)
    r1 = rows_of(out)
    check(code == 0 and "vr.mirror_live" in r1, "1. a code path selects its rule's rows (vr.mirror_live; exit %d)" % code)
    check("api.contract" not in r1, "1. ...and no smoke row")
    # 2. THE TRAP: `--build .` from inside the build dir is the same answer; 15. so is a symlinked root
    link = tempfile.mkdtemp(prefix="gate-scope-link-")
    try:
        os.symlink(os.path.realpath(source), os.path.join(link, "tree"))
        os.symlink(os.path.realpath(build), os.path.join(link, "build"))
        code, out, err = run([os.path.join(link, "tree", "scripts", "gate-scope.py"), "--files", "src/services/vrworld.cpp",
                              "--build", ".", "--json"], os.path.join(link, "build"))
        r2 = rows_of(out)
        ok2 = code == 0 and r2 == r1 and "not in the build graph" not in out + err
        # NAME THE CONDITION THAT FAILED (2026-10-20: this case went red once in an 8-wide run on main's build-linux and
        # green by hand both ways; the message alone could not say whether the exit, the row set or the graph lookup
        # differed): the exit code, the rows only one side selected, and the first graph complaint.
        detail = "" if ok2 else " [exit %d; only-abs %s; only-link %s; %s]" % (
            code, sorted(r1 - r2)[:6], sorted(r2 - r1)[:6],
            next((l.strip()[:160] for l in (out + err).splitlines() if "not in the build graph" in l), "no graph complaint"))
        check(ok2, "2/15. `--build .` from inside the build dir, through a symlinked root, selects the same %d rows%s"
              % (len(r1), detail))
    finally:
        shutil.rmtree(link, ignore_errors=True)
    # 3. a directory that registers no row is an ERROR, never an empty answer
    with tempfile.TemporaryDirectory() as empty:
        code, out, err = run([tool, "--files", "src/services/vrworld.cpp", "--build", empty], source)
        check(code == 2 and "registers no ctest suite" in err, "3. an unconfigured --build dir exits 2 and says so (%d)" % code)
    speed_cases(source, build)
    never_compiled_case(source)
    through_library_case(source)
    wrapper_case(source)
    if FAILURES:
        print("source.gate_scope_rules: FAILED (%d)" % len(FAILURES))
        return 1
    print("source.gate_scope_rules: PASSED")
    return 0


if __name__ == "__main__":
    # every check line as it happens (DOOR-HYGIENE-1): under ctest stdout is a pipe, block-buffered — a row killed at its
    # TIMEOUT printed NOTHING of the checks it had passed (VOXEL-READOUT-1's self-audit, 2026-10-12)
    sys.stdout.reconfigure(line_buffering=True)
    if len(sys.argv) < 3:
        print(__doc__)
        sys.exit(2)
    sys.exit(main(os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])))
