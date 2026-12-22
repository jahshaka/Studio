#!/usr/bin/env python3
"""gate.selection — THE SELECTOR'S REPLAY (lane MODULAR-GATE-1; TESTING_V2 T3).

scripts/gate-scope.py decides what a spec's test and merge run, so a defect in it is invisible by construction: the
wrong answer is a SHORTER gate, and a shorter gate passes. A reach a later run proves wrong is fixed in the selector and
added here. A seconds-long guard (TESTING-SIMPLE: six recorded diffs, within a CPU row's 10 s):

  * LANES: recorded diffs re-selected against THIS build's graph and inventory (tests/hygiene/gate_selection_cases.json):
    every named row must be in the selection; `whole_tier`: a fork diff this checkout cannot read reaches every row;
    `fork_reach`: a pin bump is selected by the fork diff's reach; `must_families`, `must_picture`, `none_of`,
    `no_whole_pool`: BLOOM-1's precision (the post chain reaches the picture set and no gi row); no case may fall back
    (`rows_at_tip_only`: a range's new registrations fall to their test directory here, never the whole inventory).
  * HUNKS: a real file with one edit applied IN MEMORY — each `must` set is what a past selector missed.
  * ARMS: a pool row is selected arm by arm where a script or an API module selects (a synthetic pool of two scripts).
  * GONE ROWS, TOOLING-ONLY DIFFS, IDENTIFIERS: the gone-row reader, a diff with no product path, the symbol reader.
The replay needs the recorded shas (Studio and irisgl) and a BUILT build dir (ninja's deps log); a missing sha or an
unbuilt dir is a failure, never a skip.
THE HASH ORDER is its own row, gate.selection_hash_order (`--hash-order`: seed_cases), SPLIT BY PROOF (ROW-BUDGET-3, the
lead's ruling 3): the two laws in one row cost 6.6 s warm on 28 CPUs, 9.6-10.8 s at a load of 3-5, and 16-56 s on a
cold graph cache, where nine processes did the same cold reads at once.

Run: gate_selection.py <source-dir> <build-dir>   |   gate_selection.py --hash-order <source-dir> <build-dir>
"""
import copy
import importlib.util
import json
import os
import re
import subprocess
import sys
import time

FAILURES = []


_INV_BLOB = {}


def fresh_inv(inv0):
    """A private copy of the inventory for one selection (select() classifies its rows in place): unpickled from one
    pickle of it — copy.deepcopy of the 830-row inventory cost ~0.08 s a selection, 2.5 s of this row's price."""
    import pickle
    k = id(inv0)
    if k not in _INV_BLOB:
        _INV_BLOB[k] = pickle.dumps(inv0, protocol=pickle.HIGHEST_PROTOCOL)
    return pickle.loads(_INV_BLOB[k])


def check(ok, what):
    print(("  ok: " if ok else "  FAIL: ") + what)
    if not ok:
        FAILURES.append(what)


def load_tool(source):
    path = os.path.join(source, "scripts", "gate-scope.py")
    spec = importlib.util.spec_from_file_location("gate_scope", path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def have(repo, sha):
    return subprocess.run(["git", "cat-file", "-e", sha + "^{commit}"], cwd=repo,
                          capture_output=True).returncode == 0


def identifier_cases(gg):
    print("identifiers (the symbol reader on fixed texts):")
    a = ("struct FogDesc {\n    float density = 0.01f; // metres\n    bool enabled = false;\n};\n"
         "inline float fogOpacity(const FogDesc &d, float metres) {\n    return d.density * metres;\n}\n"
         "void setFog(const FogDesc &desc,\n            int layer);\n")
    ids, n = gg.cxx_changed_identifiers(a, a.replace("// metres", "// in metres, per the sky"))
    check(n == 0 and not ids, "a comment-only hunk touches nothing (%s)" % sorted(ids))
    ids, _ = gg.cxx_changed_identifiers(a, a.replace("0.01f", "0.02f"))
    check(ids == {"FogDesc", "density"}, "a member's modified default selects the member and its struct (%s)" % sorted(ids))
    ids, _ = gg.cxx_changed_identifiers(a, a.replace("    bool enabled = false;\n",
                                                     "    bool enabled = false;\n    float heightFalloff = 1.0f;\n"))
    check(ids == {"heightFalloff"}, "an ADDED member selects itself only (%s)" % sorted(ids))
    ids, _ = gg.cxx_changed_identifiers(a, a.replace("d.density * metres", "d.density * metres * 0.5f"))
    check(ids == {"fogOpacity"}, "a body line selects its function (%s)" % sorted(ids))
    ids, _ = gg.cxx_changed_identifiers(a, a.replace("int layer);", "int layer, bool now);"))
    check(ids == {"setFog"}, "a parameter changed on a declaration's second line selects the function (%s)" % sorted(ids))


def arm_cases(gs, graph, build, inv0):
    """THE ARM IS THE UNIT (TESTING_V2 T2/T3): a pool row (`run_pool.py --pool <p> --arm <arm>
    <script> <budget> ...`, SUITE-POOL-1) is selected ARM BY ARM where a script or a module
    selects, and whole where a directory or a group does. Proved on a synthetic pool built from
    two real --script rows of this build, so the case holds before and after the pools land."""
    print("\narms (a synthetic pool of two real scripts):")
    world = [n for n, t in inv0.items() if t["app"] and t["script"] and not t["arms"]
             and t["script"].endswith(".js") and "world." in open(t["script"], errors="replace").read()]
    plain = [n for n, t in inv0.items() if t["app"] and t["script"] and not t["arms"] and t["script"].endswith(".js")
             and "world." not in open(t["script"], errors="replace").read()
             and "project." in open(t["script"], errors="replace").read()]
    check(bool(world) and bool(plain), "the build has a world-calling and a world-free --script row")
    if not (world and plain): return
    a_s, b_s = inv0[world[0]]["script"], inv0[plain[0]]["script"]
    inv = fresh_inv(inv0)
    inv["pool.synth"] = dict(copy.deepcopy(inv0[world[0]]), pool="synth", arms={"w": a_s, "p": b_s},
                             script=None, argv_files=set(), dir="synthpool", reldir="tests/synthpool",
                             cmd=["run_pool.py", "--pool", "synth", "--arm", "w", a_s, "30", "--arm", "p", b_s, "30"])
    S = gs.select(["src/scripting/modules/worldapi.cpp"], None, build, graph=graph, inv=inv, quiet_graph=True)
    sub = S.arm_subsets().get("pool.synth")
    check(sub == ["w"], "a changed world API selects the world-calling arm alone (%s)" % sub)
    rel = os.path.relpath(b_s, gs.ROOT)
    if not rel.startswith(".."):
        S = gs.select([rel], None, build, graph=graph, inv=copy.deepcopy(inv), quiet_graph=True)
        check(S.arm_subsets().get("pool.synth") == ["p"], "a touched arm script selects that arm (%s)"
              % S.arm_subsets().get("pool.synth"))
    # AN ARM IS ALSO ITS OWN SCRIPT's DIRECTORY's (TEST-COST-1 B1, its final read's BACK): a pool registered in one
    # directory whose arms' scripts live in tests/perf (a source script) and tests/thumbnails (a configured one): a
    # product path whose rule names `perf` / `thumbnails` reaches that arm, as it reached the row the arm was. RED
    # without the mapping: perfsampler.cpp and scenemirror.cpp reached neither (the pool's directory is neither).
    o_s = os.path.join(gs.ROOT, "tests", "perf", "offscreen_isolation.js")
    t_s = os.path.join(build, "tests", "thumbnails", "thumbnails_coverage.js")
    check(os.path.isfile(o_s) and os.path.isfile(t_s), "the two real arm scripts exist (%s, %s)" % (o_s, t_s))
    inv2 = fresh_inv(inv0)
    inv2["pool.synth2"] = dict(copy.deepcopy(inv0[world[0]]), pool="synth2", arms={"o": o_s, "t": t_s},
                               script=None, argv_files=set(), dir="synthpool", reldir="tests/synthpool",
                               cmd=["run_pool.py", "--pool", "synth2", "--arm", "o", o_s, "30", "--arm", "t", t_s, "30"])
    for path, arm in (("src/services/perfsampler.cpp", "o"), ("irisgl/mirror/scenemirror.cpp", "t")):
        S = gs.select([path], None, build, graph=graph, inv=copy.deepcopy(inv2), quiet_graph=True)
        got = "pool.synth2" in S.whole or arm in (S.arm_subsets().get("pool.synth2") or [])
        check(got, "%s reaches the arm whose script is in its rule's directory (%s; whole %s, arms %s)"
              % (path, arm, "pool.synth2" in S.whole, S.arm_subsets().get("pool.synth2")))


def gone_cases(gs, graph, build, inv0):
    """A ROW THAT IS GONE (SUITE-POOL-1): a registration hunk from before a row became a pool arm
    resolves to that ARM; one naming a suite or test target that exists nowhere any more resolves
    to NOTHING with a `retired:` reason — and neither rule may fire on a LIVE row or target."""
    print("\ngone rows (a row that became an arm; a retired one):")
    inv = fresh_inv(inv0)
    app_exe = gs.classify_rows(inv, graph, build)
    sel = gs.Selection(inv, graph, app_exe, gs.Revs(None))
    pools = [(n, a, s_) for n, t in inv.items() for a, s_ in t["arms"].items()]
    check(bool(pools), "the build registers pool arms")
    if not pools: return
    row, arm, scr = pools[0]
    toks = lambda text: set(re.findall(r"[A-Za-z0-9_.+\-/${}]+", text))
    # POSITIVE: a gone row whose registration ran an arm's script → that arm, by the command
    # itself and by a properties line whose registration sits in the same file
    reg = "NAME gone.suite_x COMMAND Jahshaka --script %s" % scr
    got = sel.gone_row("add_test", reg, toks(reg))
    check(got == ("arm", ["%s::%s" % (row, arm)]), "a gone row that ran an arm's script → the arm (%s)" % (got,))
    whole = "add_test(%s)\nset_tests_properties(gone.suite_x PROPERTIES TIMEOUT 9)\n" % reg
    got = sel.gone_row("set_tests_properties", "gone.suite_x PROPERTIES TIMEOUT 9", toks("gone.suite_x"), whole)
    check(got and got[0] == "arm", "...and its set_tests_properties line, through its registration (%s)" % (got,))
    # POSITIVE: a suite and a target that exist nowhere → retired, with the reason
    got = sel.gone_row("add_test", "NAME gone.suite_y COMMAND test_gone_y", toks("gone.suite_y test_gone_y"))
    check(got and got[0] == "retired" and "gone.suite_y" in got[1], "a suite that exists nowhere → retired (%s)" % (got,))
    got = sel.gone_row("add_test", "NAME app.create_loop COMMAND test_create_loop", toks("app.create_loop"))
    check(got and got[0] == "retired" and "open.responsive" in got[1],
          "app.create_loop → retired, naming what carries its check (%s)" % (got,))
    if graph is not None:
        got = sel.gone_row("add_executable", "test_gone_z test_gone_z.cpp", toks("test_gone_z"))
        check(got and got[0] == "retired", "a test target that exists nowhere → retired (%s)" % (got,))
    # NEGATIVE: a LIVE row is never an arm or retired, even when its script is also an arm's
    live = [n for n, t in inv.items() if t["script"] and not t["arms"] and any(
            os.path.basename(t["script"]) == os.path.basename(s_) for _, _, s_ in pools)]
    target = live[0] if live else next(n for n, t in inv.items() if not t["arms"])
    text = "NAME %s COMMAND Jahshaka --script %s" % (target, inv[target]["script"] or "x.js")
    check(sel.gone_row("add_test", text, toks(text)) is None,
          "a LIVE row (%s) is neither an arm nor retired, whatever script it runs" % target)
    # NEGATIVE: a live target is not retired
    if graph is not None:
        tgt = next(iter(sorted(t for t in graph.targets if t.startswith("test_"))), None)
        if tgt:
            check(sel.gone_row("set_target_properties", "%s PROPERTIES X Y" % tgt, toks(tgt)) is None,
                  "a LIVE test target (%s) is not retired" % tgt)


def replayed(gs, c):
    """A lane case's recorded paths as they are replayed: without those TEST-CUT-1 archived, and one that moved to the engine
    suite (WORKSPACE-CLEANUP 4B.5 (b)) at its home of today - at the old one it reads as a deleted file and falls to whatever
    rows its directory still holds."""
    at = lambda p_: os.path.isfile(os.path.join(gs.ROOT, p_))
    gone = set(c.get("archived_paths", ()))
    return ["irisgl/" + p_ if p_.startswith("tests/") and not at(p_) and at("irisgl/" + p_) else p_
            for p_ in gs.touched_paths(c["range"]) if p_ not in gone]


def hunk_cases(gs, graph, build, inv0, cases):
    """SIMULATED HUNKS (the Fable read's negative cases): a real file of the tree with one edit
    applied in memory — the selector reads the two texts and git's -U0 diff of them, the tree is
    never written. Each `must` set is what the change reaches and a past version of the selector
    missed."""
    import tempfile
    print("\nhunks (simulated edits of real files; the tree is never written):")
    for c in cases.get("hunks", []):
        path = c["file"]
        a = open(os.path.join(gs.ROOT, path), errors="replace").read()
        # A SHAPE THE TREE DOES NOT HOLD TODAY (TOOLING-6 item 10, TOOLING-5's read: a latent shape): a context put on BOTH
        # sides first — in the case's file, or in another build file (`file`) — so the case's edit is read beside it
        # exactly as it would be in a tree that had it; the tree is never written
        ctx = c.get("context")
        other = {}
        if ctx:
            cf = ctx.get("file", path)
            ct = a if cf == path else open(os.path.join(gs.ROOT, cf), errors="replace").read()
            check(ctx["old"] in ct, "%s: the context's anchor is still in %s" % (c["case"][:40], cf))
            if ctx["old"] not in ct: continue
            ct = ct.replace(ctx["old"], ctx["new"], 1)
            if cf == path: a = ct
            else: other[cf] = ct
        check(c["old"] in a, "%s: the recorded text is still in %s" % (c["case"][:40], path))
        if c["old"] not in a: continue
        b = a.replace(c["old"], c["new"], 1)

        class FakeRevs(gs.Revs):
            def __init__(self, rng):
                super().__init__(rng); self.base, self.tip = "BASE", "TIP"
            def pair(self, p): return ("BASE", "TIP")
            def texts(self, p):
                if p == path: return a, b
                if p in other: return other[p], other[p]
                try: t = open(os.path.join(gs.ROOT, p), errors="replace").read()
                except OSError: t = ""
                return t, t
            def diff_u0(self, p):
                if p != path: return ""
                with tempfile.TemporaryDirectory() as d:
                    open(os.path.join(d, "a"), "w").write(a); open(os.path.join(d, "b"), "w").write(b)
                    return subprocess.run(["git", "diff", "--no-index", "-U0", "a", "b"], cwd=d,
                                          capture_output=True, text=True).stdout
        real, real_files = gs.Revs, gs.Selection.tree_cmake_files
        gs.Revs = FakeRevs
        if other:
            def tree_files(self_, _real=real_files):
                # the tree's build files with the context's other file as the case holds it (on both sides)
                return [(f, other.get(f, t)) for f, t in _real(self_)]
            gs.Selection.tree_cmake_files = tree_files
        # A TOY COVERAGE MAP AT THE OLD SELECTOR's SWITCH (JAH_COVERAGE_MAP; no card): every row of the build mapped to an
        # unrelated function unless the case names it - `coverage_map`: {rows: {row: [[file, fn]] | "none"}, boots: {...}};
        # since the landing audit's F3 the selector reads no map, so a case with one proves the selection is the table's
        cm, cm_path = c.get("coverage_map"), None
        if cm is not None:
            rows_ = {r: [["irisgl/engine/src/unrelated.cpp", "unrelated"]] for r in inv0}
            for r, held in (cm.get("rows") or {}).items():
                if held == "none": rows_.pop(r, None)
                else: rows_[r] = held
            fd, cm_path = tempfile.mkstemp(suffix=".json")
            with os.fdopen(fd, "w") as fh:
                json.dump({"schema": 1, "tip": "TOYMAP", "rows": rows_, "boots": cm.get("boots") or {}}, fh)
        old_env = os.environ.get("JAH_COVERAGE_MAP")
        os.environ["JAH_COVERAGE_MAP"] = cm_path or os.path.join(tempfile.gettempdir(), "no-such-coverage-map.json")
        try:
            S = gs.select([path], "BASE..TIP", build, graph=graph, inv=fresh_inv(inv0), quiet_graph=True)
        finally:
            gs.Revs, gs.Selection.tree_cmake_files = real, real_files
            if old_env is None: os.environ.pop("JAH_COVERAGE_MAP", None)
            else: os.environ["JAH_COVERAGE_MAP"] = old_env
            if cm_path: os.remove(cm_path)
        check(not S.fallback, "%s: no fallback (%s)" % (c["case"][:60], S.fallback[:1]))
        # a hunk is read by what it names: never the whole inventory unless the case says so (TOOLING-2: a `must` list
        # passed by a whole-inventory reach proved nothing)
        if c.get("require_tier"):
            # a change the reader CANNOT resolve stays the whole tier with its reason (TOOLING-2's reader rounds: a fallback
            # to "its directory" reached nothing for irisgl/CMakeLists.txt; PARENT_SCOPE inside a function read as nothing)
            check(bool(S.full_tier), "%s: the WHOLE TIER, its reason printed (%s)" % (c["case"][:60], S.full_tier[:1]))
        else:
            check(not S.full_tier or c.get("whole_tier"), "%s: no whole-inventory reach (%s)" % (c["case"][:60], S.full_tier[:1]))
        miss = [m for m in c["must"] if m not in S.selected and not S.full_tier]
        check(not miss, "%s: selects %s (%d rows; missing %s)" % (c["case"][:60], c["must"], len(S.selected), miss))
        if c.get("why_has"):
            # what the reach was READ through, when the rows cannot tell (a reach the engine target already spans)
            why = " ".join(r for _, r in S.rationale)
            check(all(w in why for w in c["why_has"]), "%s: read through %s" % (c["case"][:60], c["why_has"]))
        extra = [m for m in c.get("must_not", []) if m in S.selected]
        check(not extra, "%s: does NOT select %s (%s)" % (c["case"][:60], c.get("must_not", []), extra))
        if "max_selected" in c:
            check(len(S.selected) <= c["max_selected"], "%s: at most %d rows (%d)" % (c["case"][:60], c["max_selected"], len(S.selected)))


def gg_data(gs):
    return gs.gate_graph.data_set_paths


def toy_dir(gs, d):
    """(dir, reldir) load_inventory gives a row registered at <d>/CMakeLists.txt through the engine suite's macro file: ctest's
    listing fed as a toy (one row, its backtrace the macro's frame then the directory's)."""
    files = [os.path.join(gs.ROOT, "irisgl/tests/cmake/rows.cmake"), os.path.join(gs.ROOT, d, "CMakeLists.txt")]
    toy = {"tests": [{"name": "toy.row", "command": ["/bin/true"], "backtrace": 0, "properties": []}],
           "backtraceGraph": {"files": files, "commands": ["add_test", "jah_gpu_row"],
                              "nodes": [{"file": 0, "line": 9, "command": 0, "parent": 1}, {"file": 1, "line": 3, "command": 1}]}}
    import tempfile
    held = gs.gate_graph.ctest_inventory
    gs.gate_graph.ctest_inventory = lambda *_a, **_k: (json.dumps(toy), 0)
    try:
        with tempfile.TemporaryDirectory(prefix="gate-selection-toy-") as b:
            open(os.path.join(b, "CTestTestfile.cmake"), "w").close()
            t = gs.load_inventory(b)["toy.row"]
    finally:
        gs.gate_graph.ctest_inventory = held
    return t["dir"], t["reldir"]


def tooling_cases(gs, graph, build, inv0):
    """TESTING_V3 §1.3.4 (TESTING-CLEANUP-2B item 1): A TOOLING-ONLY DIFF SELECTS NO PRODUCT ROW. A diff with no
    product path (gate-scope.py NON_PRODUCT is the list of the paths that are NOT; everything else is) selects the hygiene + tooling rows, the runner's own self-test and the rows whose declaration
    or command changed — never an app or compiled product row, never the smoke pair; ONE product path makes it a
    product diff and the selection is the whole union again.
    RED ON BASE (b0a3b1f3c): no such rule — a tooling script alone selected 9 product rows, a test source alone added
    the product smoke pair."""
    print("\ntooling-only diffs (TESTING_V3 §1.3.4):")
    def sel(files):
        return gs.select(files, None, build, graph=graph, inv=fresh_inv(inv0), quiet_graph=True)
    def product(S):
        return sorted(n for n in S.selected if S.inv[n]["kind"] in ("app", "compiled")
                      and not (S.inv[n]["labels"] & {"hygiene", "tooling"}))
    hyg = {n for n, t in inv0.items() if "hygiene" in t["labels"]}
    S = sel(["scripts/gate-scope.py"])
    check(S.tooling_only and not product(S) and hyg <= set(S.selected) and not S.fallback and not S.full_tier,
          "scripts/gate-scope.py alone is TOOLING-ONLY: the hygiene label (%d rows), no product row (%s)"
          % (len(hyg), product(S)[:6]))
    lints = {n for n in inv0 if n.startswith("source.") and not (inv0[n]["labels"] & gs.NEVER_SELECTED)}
    S = sel(["irisgl/tests/gi/test_gi_rayquery.cpp"])
    kept = {n for n in S.selected if not (inv0[n]["labels"] & gs.NEVER_SELECTED)}
    check(S.tooling_only and kept - lints == {"gi.rayquery"},
          "a test source alone selects its row and the lints, nothing else — no smoke pair, no other tooling row, its "
          "`long` twin never (%s)" % sorted(kept - lints)[:6])
    # THE LINTS RIDE EVERY DIFF (TOOLING-2): R2 and the row budget among them, for a one-line test change too
    check(lints and lints <= set(S.selected) and {"source.testing_rules", "source.row_budget_law"} <= set(S.selected),
          "a one-line test change selects every source.* lint (%d), source.testing_rules and source.row_budget_law among them"
          % len(lints))
    S = sel(["tests/meshbake/CMakeLists.txt", "scripts/gate_runlog.py"])
    mb = {n for n, t in inv0.items() if t["dir"] == "meshbake"}
    check(S.tooling_only and mb <= set(S.selected) and "api.contract" not in S.selected,
          "a test registration + a runner script: the declared rows (%d meshbake) + the hygiene label, no smoke pair"
          % len(mb))
    alone = set(sel(["src/services/vrworld.cpp"]).selected)
    S = sel(["scripts/gate-scope.py", "src/services/vrworld.cpp"])
    check(not S.tooling_only and alone <= set(S.selected) and "api.contract" not in alone
          and "vr.mirror_live" in S.selected and "source.gate_scope_rules" in S.selected
          and not any("hygiene" in S.inv[n]["labels"] for n in alone if not n.startswith("source.")),
          "ONE product path makes it a product diff: the union (vrworld.cpp's %d rows + the tool's hygiene/tooling rows); "
          "the product path alone selects no tools' row and no smoke pair (TESTING-SPEED-A item 5)" % len(alone))
    held = os.environ.pop("JAH_ROW_PRICES", None)   # (no price table: the harness pick below ties by name - its fed case follows)
    S = sel(["irisgl/tests/support/fresh_home.sh"])
    check("api.contract" in S.selected,
          "a change to the test harness (tests/support/) selects the smoke row (%s)" % sorted(S.selected)[:4])
    # A HARNESS-ONLY DIFF: ONE ROW PER CLASS THROUGH ITS SHARED HARNESS (TEST-STREAMLINE-1 1c; gate-scope.py SHARED_HARNESS).
    # RED ON BASE (8a8503057): fresh_home.sh alone reached 226 rows beyond the tools' own and the lints
    tools = {n for n, t in inv0.items() if t["labels"] & {"hygiene", "tooling"} or n.startswith("source.")}
    picks = getattr(S, "harness_picks", {})
    rest = sorted(set(S.selected) - tools - set(gs.ALWAYS_ON_CODE))
    check(S.tooling_only and picks and sorted(rest) == sorted(picks.values()) and len(picks) <= len(gs.HARNESS_CLASSES)
          and all(gs.harness_class(r, inv0[r], set()) == c or c in ("cold", "seed") for c, r in picks.items()),
          "a shared-harness path alone (irisgl/tests/support/fresh_home.sh): ONE row per class it reaches (%s), the tools' rows "
          "and the smoke row beside them, nothing else (%d other)" % (", ".join("%s %s" % kv for kv in sorted(picks.items())),
                                                                    len(set(rest) - set(picks.values()))))
    # ...AND THE PICK READS THE BOX's PRICE TABLE ($JAH_ROW_PRICES, TEST-COST-1 stage D): with none (above) every row ties by name;
    # a fed table pricing each of those picks 50 s and every other row 1 s moves them to a 1-s row (a class of one row keeps its own)
    import tempfile
    p0 = dict(picks)
    try:
        with tempfile.TemporaryDirectory(prefix="gate-selection-prices-") as tp:
            tab = os.path.join(tp, "prices.txt")
            with open(tab, "w") as fh:
                fh.write("# a toy table\n" + "".join("%s %s v run\n" % (n, 50.0 if n in p0.values() else 1.0) for n in inv0))
            os.environ["JAH_ROW_PRICES"] = tab
            p1 = dict(getattr(sel(["irisgl/tests/support/fresh_home.sh"]), "harness_picks", {}))
    finally:
        os.environ.pop("JAH_ROW_PRICES", None)
        if held is not None:
            os.environ["JAH_ROW_PRICES"] = held
    moved = sorted(c for c in p0 if p1.get(c) != p0[c])
    check(p0 and set(p1) == set(p0) and moved and all(p1[c] not in p0.values() for c in moved),
          "the harness pick reads $JAH_ROW_PRICES: with no table %d class picks by name; a table pricing them 50 s and every other "
          "row 1 s moves %d of them to a 1-s row (%s)"
          % (len(p0), len(moved), ", ".join("%s %s->%s" % (c, p0[c], p1.get(c)) for c in moved[:4])))
    # A LAW HELPER IS NOT PLUMBING (the stage-1 audit's finding 3; RED before it: rise_law.py collapsed to three picks): it
    # reaches every row that imports it - the wrappers that run it - never one row per class
    SL = sel(["irisgl/tests/support/rise_law.py"])
    law = {"gi.hold_after_stop", "gi.feedback_closed_box.up", "rtreflect.lamp_step_held", "rtreflect.still_after_stop.hold"}
    check(law <= set(SL.selected) and not getattr(SL, "harness_picks", None),
          "a LAW helper alone (irisgl/tests/support/rise_law.py): every row whose wrapper imports it (%s), no one-per-class collapse "
          "(missing %s)" % (len(set(SL.selected) - tools), sorted(law - set(SL.selected))))
    # THE ENGINE SUITE's TWIN PATHS (WORKSPACE-CLEANUP 4B.5; STEP-4B-DESIGN-4B.2 T1-T3): irisgl/tests/<d> is the subsystem <d>, its
    # support/ is harness, its fixtures resolve under it. RED ON BASE (6550d40e5): "irisgl/" read as product, no rule owned it.
    # (toy names: the selector reads the path, and a file neither suite holds is owned by its directory alone)
    SE = sel(["irisgl/tests/support/fresh_home.sh"])
    check(SE.tooling_only and "api.contract" in SE.selected and not SE.fallback
          and gs.SHARED_HARNESS.match("irisgl/tests/support/fresh_home.sh") and gs.LAW_HELPER.match("irisgl/tests/support/x.py"),
          "irisgl/tests/support/ is the harness, as its Studio twin (the smoke row selected; tooling-only %s)" % SE.tooling_only)
    gi = {n for n, t in inv0.items() if t["dir"] == "gi" and not (t["labels"] & gs.NEVER_SELECTED)}
    SG, ST = sel(["irisgl/tests/gi/toy_twin.txt"]), sel(["tests/gi/toy_twin.txt"])
    check(SG.tooling_only and gi and gi <= set(SG.selected) and set(SG.selected) == set(ST.selected),
          "a file of irisgl/tests/gi reaches that folder's rows (%d), as its Studio twin does" % len(gi))
    check(gg_data(gs)("engine-fixtures/gi", None) == (["irisgl/tests/gi/fixtures"], None)
          and gg_data(gs)("fixtures/gi", None) == (["tests/gi/fixtures"], None),
          "the declared set engine-fixtures/gi reads irisgl/tests/gi/fixtures")
    check(toy_dir(gs, "irisgl/tests/gi") == ("gi", "irisgl/tests/gi") and toy_dir(gs, "tests/gi") == ("gi", "tests/gi"),
          "a row registered under irisgl/tests/gi through the macro file is keyed to its own directory (%s)"
          % (toy_dir(gs, "irisgl/tests/gi"),))
    # THE ENGINE's VERSION HEADER ALONE (4B.3's final read): no source includes it, so its reach is the source lints
    SV = sel(["irisgl/engine/include/jahshaka/engine/Version.h"])
    past = sorted(n for n in SV.selected if not n.startswith("source.") and n not in gs.ALWAYS_ON_CODE)
    check({"source.engine_version", "source.engine_headers"} <= set(SV.selected) and not past and not SV.fallback,
          "Version.h alone selects the source lints and no engine row (%d past them: %s)" % (len(past), past[:4]))
    S2 = sel(["irisgl/tests/support/fresh_home.sh", "irisgl/tests/gi/test_gi_rayquery.cpp"])
    check("gi.rayquery" in S2.selected and set(getattr(S2, "harness_picks", {}).values()) <= set(S2.selected),
          "...with a row's OWN file beside it: that row selected as before (gi.rayquery), the classes' picks too")
    S3 = sel(["irisgl/tests/support/fresh_home.sh", "src/services/vrworld.cpp"])
    check(not S3.tooling_only and not getattr(S3, "harness_picks", None) and len(S3.selected) > len(S.selected) + 50,
          "...with ONE product path: today's reach, no collapse (%d rows)" % len(S3.selected))
    check(gs.product_paths(["irisgl/docs/OGRE_BUILD.md", "docs/TESTING.md", "scripts/x.py", "tests/hygiene/y.py",
                            "irisgl/README.md"]) == []
          and len(gs.product_paths(["irisgl/engine/src/OgreGi.cpp", "app/content/x.obj", "CMakeLists.txt",
                                    "irisgl/cmake/IncludeOgre.cmake", "scenes/Tornado.zip", "thirdparty/qlementine/x.h",
                                    "irisgl/thirdparty/ogre-next", ".gitmodules", "newtopdir/tool.cpp"])) == 9,
          "the rule fails CLOSED: the sources, content, vendored code, build files AND a new top-level directory "
          "nobody classified are product; docs, scripts and tests are not")


def main(source, build):
    if not os.path.isfile(os.path.join(build, "CTestTestfile.cmake")):
        print("gate_selection: %s is not a configured build dir" % build)
        return 2
    gs = load_tool(source)
    gg = gs.gate_graph
    identifier_cases(gg)

    graph = gg.NinjaGraph.load(build)
    check(graph is not None and graph.deps_objects > 0,
          "the build dir is BUILT (ninja's deps log holds %d objects): the replay needs the graph"
          % (graph.deps_objects if graph else 0))
    if FAILURES:
        return 1
    cases = json.load(open(os.path.join(source, "tests", "hygiene", "gate_selection_cases.json")))
    inv0 = gs.load_inventory(build)

    # every name a case asks for must be a row this build registers, or a pool's arm written
    # `<pool>.<arm>`: a suite that is renamed or becomes an arm is renamed in the cases file in
    # the same commit
    arm_rows = {f"{t['pool']}.{a}": r for r, t in inv0.items() for a in t["arms"]}
    for c in cases["lanes"]:
        for n in c.get("must", []) + c.get("env", []) + c.get("must_not", []):
            check(n in inv0 or n in arm_rows, "%s: %s is a registered suite or arm" % (c.get("lane") or c.get("case"), n))

    def chosen(S, n):
        """A row selected, or an arm whose pool is selected whole or with that arm."""
        if n in inv0: return n in S.selected
        r = arm_rows.get(n)
        if not r or r not in S.selected: return False
        sub = S.arm_subsets().get(r)
        return sub is None or n.split(".", 1)[1] in sub

    print("\nlanes (recorded diffs re-selected against this build):")
    print("  %-42s %9s  %s" % ("lane", "rows", "env reds selected"))
    table = []
    for c in cases["lanes"]:
        base, tip = c["range"].split("..")
        missing = [s for s in (base, tip) if not have(source, s)]
        for s in (base, tip):
            if s in missing: continue
            try:
                ig = subprocess.run(["git", "rev-parse", s + ":irisgl"], cwd=source, capture_output=True,
                                    text=True).stdout.strip()
                if ig and not have(os.path.join(source, "irisgl"), ig): missing.append("irisgl " + ig[:9])
            except OSError:
                pass
        if missing:
            check(False, "%s: the recorded shas are in this clone (missing %s — fetch d-build and irisgl's o3de)"
                  % (c["lane"], missing))
            continue
        t0 = time.time()
        # a recorded path TEST-CUT-1 archived (its owner is gone) is not replayed: it would fall to its directory
        paths = replayed(gs, c)
        S = gs.select(paths, c["range"], build, graph=graph, inv=fresh_inv(inv0), quiet_graph=True)
        # a replay's own new registrations fall to their test directory here (rows_at_tip_only): that is no tier
        whole = bool(S.full_tier or (S.fallback and not c.get("rows_at_tip_only")))
        sel = set(S.selected)
        # A FIXTURE SETUP is not a suite (a home wipe, ~10 ms; ctest pulls it in with the row that
        # requires it), so it is not a gating row either — PROJECT-NAMES-1 gave 50 project-creating
        # rows a fresh-home fixture, and counting those would move every max_rows by its wipes.
        gating = [n for n in sel if not inv0[n].get("fixture_setup")]
        env_hit = [e for e in c.get("env", []) if whole or chosen(S, e)]
        table.append((c["lane"], "TIER" if whole else len(gating)))
        print("  %-42s %9s  %d/%d   (%.1f s)" % (c["lane"][:42], "TIER" if whole else len(gating),
                                                     len(env_hit), len(c.get("env", [])), time.time() - t0))
        if c.get("rows_at_tip_only"):
            # a REPLAY against this build: the range's NEW rows are registered at its tip, not here — their registration
            # commands resolve to nothing in this build and fall to their test directory (never the tier), said
            check(all(f.startswith("tests/") for f in S.fallback),
                  "%s: only the range's new test registrations are unresolved here (%s)" % (c["lane"], S.fallback[:2]))
        else:
            check(not S.fallback, "%s: no fallback (%s)" % (c["lane"], S.fallback[:2]))
        if c.get("whole_tier"):
            # THE CASE'S PREMISE IS THIS CHECKOUT'S (a fork diff it CANNOT read): a clone that holds the rebased-away commit
            # reads it, and the selector's rule for a readable pin move is its component reach — asked as such, said
            fb = S.fork_bump or {}
            fork = os.path.join(source, "irisgl", "thirdparty", "ogre-next")
            readable = bool(fb.get("old") and fb.get("new")) and all(
                subprocess.run(["git", "-C", fork, "cat-file", "-e", x + "^{commit}"], capture_output=True).returncode == 0
                for x in (fb["old"], fb["new"]))
            if readable and not S.full_tier and fb.get("files") is not None:
                check(True, "%s: this checkout's fork clone READS the diff (%s..%s): selected by its component reach (the "
                      "case's tier rule is for a clone that cannot)" % (c["lane"], fb["old"][:9], fb["new"][:9]))
            else:
                check(bool(S.full_tier), "%s: the MERGE tier by rule (%s)" % (c["lane"], S.full_tier[:1]))
        if c.get("fork_reach"):
            # T2: a pin bump selects by the fork diff's reach, never the tier (that runs once, at the merge)
            check(bool(S.fork_bump) and not S.full_tier and (S.fork_bump or {}).get("files") is not None,
                  "%s: the fork pin selects by its diff's reach, not the tier (%s)"
                  % (c["lane"], S.full_tier[:1] or len((S.fork_bump or {}).get("files") or [])))
        for m in c.get("must", []):
            # A HYGIENE ROW IS THE LANE RUN'S (TESTING-SPEED-A item 5): a product change no longer selects the tools'
            # rows — the builder's self-audit runs the whole hygiene label at the lane's tip (records), so a lint red the
            # lane's gate once found is caught there, said
            if not (whole or chosen(S, m)) and m in inv0 and "hygiene" in inv0[m]["labels"]:
                print("  (%s: %s is a hygiene row — the self-audit's hygiene label runs it at the lane's tip)" % (c["lane"], m))
                continue
            check(whole or chosen(S, m), "%s: selects %s" % (c["lane"], m))
        # THE TESTING-SPEED-A REPLAYS: the families, the picture set, the rows that must NOT ride, no pool whole
        fam = lambda n: {inv0[n]["dir"], n.split(".", 1)[0]}
        for f_ in c.get("must_families", []):
            want = sorted(n for n in inv0 if f_ in fam(n) and not (inv0[n]["labels"] & (gs.NEVER_SELECTED
                          | {"hygiene", "tooling"})) and not inv0[n].get("fixture_setup"))
            miss = [n for n in want if n not in sel]
            check(bool(want) and not miss, "%s: selects every kept %s row (%d; missing %s)" % (c["lane"], f_, len(want),
                                                                                             miss[:5]))
        if c.get("must_picture"):
            pic = sorted(n for n, t in inv0.items() if t.get("picture"))
            arms = sorted("%s.%s" % (t["pool"], a) for n, t in inv0.items() for a in t.get("picture_arms") or ())
            miss = [n for n in pic if n not in sel] + [a for a in arms if not chosen(S, a)]
            check(bool(pic) and not miss, "%s: selects THE PICTURE SET (%d rows, %d screenshot arms; missing %s)"
                  % (c["lane"], len(pic), len(arms), miss[:5]))
        for f_ in c.get("none_of", []):
            bad = sorted(n for n in sel if f_ in fam(n))
            check(not bad, "%s: selects NO %s row (%s)" % (c["lane"], f_, bad[:6]))
        if c.get("no_whole_pool"):
            wp = sorted(n for n in sel if inv0[n].get("pool") and n not in S.arm_subsets())
            check(not wp, "%s: no pool selected WHOLE — only its screenshot arms (%s)" % (c["lane"], wp[:4]))
        if "max_rows" in c:
            check(not whole and len(gating) <= c["max_rows"],
                  "%s: stays at <= %d rows (%s)" % (c["lane"], c["max_rows"], "TIER" if whole else len(gating)))
        if "derived_max_rows" in c:
            # THE BAR DERIVED FROM THE GRAPH (TOOLING-6 item 2): a reach that IS an edge of the graph (every executable
            # that links <links>, and so the physics world) grows with every row registered on that edge — a literal
            # max_rows moved by hand four times in one night, a merge red each time (§2640). The bar is the recorded
            # selection moved by what the graph and the inventory say changed since: the rows that link the target and
            # the source.* lints (which ride every diff); the record itself is asserted ONCE here, at its own numbers.
            dm = c["derived_max_rows"]
            at = dm["at"]
            lib = graph.target_reach(dm["links"]) or set()
            classified = S.inv          # a row's executables and kind: the selector's own reading of them (classify_rows)
            linking = sorted(n for n in classified if not inv0[n].get("fixture_setup") and classified[n]["exes"] & lib)
            lints = [n for n in inv0 if n.startswith("source.") and not (inv0[n]["labels"] & gs.NEVER_SELECTED)]
            # ...and the gate.* rows, which ride a configure edge's diff like the lints (the vendored-patch rule selects
            # them without a link: gate.serve_red, URGENT #54, left the bar one short) - counted from the record's own
            # number of them (`gates`; a case without it counts none)
            gates = [n for n in inv0 if n.startswith("gate.") and not (inv0[n]["labels"] & gs.NEVER_SELECTED)]
            # ...and the tooling.* rows likewise (a tooling path's rule; TEST-STREAMLINE-1: five new ones left the bar one
            # short) - counted from the case's `tooling` (a case without it counts none)
            tools = [n for n in inv0 if n.startswith("tooling.") and not (inv0[n]["labels"] & gs.NEVER_SELECTED)]
            bar = at["rows"] + (len(linking) - at["linking"]) + (len(lints) - at["lints"]) + \
                (len(gates) - at.get("gates", len(gates))) + (len(tools) - at.get("tooling", len(tools)))
            check(bool(lib) and bool(linking), "%s: the graph names the executables that link %s (%d) and their rows (%d)"
                  % (c["lane"], dm["links"], len(lib), len(linking)))
            check(not whole and len(gating) <= bar,
                  "%s: stays at <= %d rows, the bar derived (recorded %d at %d linking rows + %d lints + %d gate rows + %d tooling "
                  "rows; now %d + %d + %d + %d) (%s)" % (c["lane"], bar, at["rows"], at["linking"], at["lints"],
                                                       at.get("gates", len(gates)), at.get("tooling", len(tools)), len(linking),
                                                       len(lints), len(gates), len(tools), "TIER" if whole else len(gating)))
            # THE EDGE ITSELF (a selector that drops it selects FEWER rows, and a bar alone passes that): every compiled
            # row on it is selected — the app rows ride the physics TUs' area rule by their modules, not the graph
            miss = [n for n in linking if classified[n]["kind"] != "app" and n not in sel]
            check(not miss, "%s: selects every compiled row that links %s (%d; missing %s)"
                  % (c["lane"], dm["links"], sum(1 for n in linking if classified[n]["kind"] != "app"), miss[:5]))

    tooling_cases(gs, graph, build, inv0)
    arm_cases(gs, graph, build, inv0)
    gone_cases(gs, graph, build, inv0)
    hunk_cases(gs, graph, build, inv0, cases)
    if FAILURES:
        print("gate.selection: FAILED (%d)" % len(FAILURES))
        return 1
    print("gate.selection: PASSED")
    return 0


SEEDS = range(8)


def lane_digest(source, build):
    """`--lane-digest`: every lane case's selection in THIS process (its string-hash order), one line a lane: the lane,
    the row count, a sha1 of the sorted rows - what seed_cases compares across processes."""
    import hashlib
    gs = load_tool(source)
    graph = gs.gate_graph.NinjaGraph.load(build)
    inv0 = gs.load_inventory(build)
    cases = json.load(open(os.path.join(source, "tests", "hygiene", "gate_selection_cases.json")))
    for c in cases["lanes"]:
        base, tip = c["range"].split("..")
        if not (have(source, base) and have(source, tip)):
            print("%s\tunreadable" % c["lane"]); continue
        paths = replayed(gs, c)
        S = gs.select(paths, c["range"], build, graph=graph, inv=fresh_inv(inv0), quiet_graph=True)
        rows = sorted(S.selected)
        print("%s\t%d\t%s" % (c["lane"], len(rows), hashlib.sha1("\n".join(rows).encode()).hexdigest()[:12]), flush=True)
    return 0


def seed_cases(source, build):
    """THE ANSWER DOES NOT MOVE WITH THE STRING-HASH ORDER (NOQT-DOCUMENT-1 stage 6, the audit's guard): every lane re-selected
    in SEPARATE processes under PYTHONHASHSEED 0..7 (Python orders every set and dict of str by a per-process hash) must give
    ONE answer per lane. Red before (spikes/noqt-document-1/s6/gate-selection/seeds-tip.txt): an order-dependent walk of the
    graph (gate_graph._reach_objects) selected BULLET-BATCHING-1's 365 rows under seeds 0, 3, 4 and 326 under 1, 2, 5 - one
    run of this row could pass by luck."""
    print("\nthe hash order (every lane under PYTHONHASHSEED %d..%d, separate processes):" % (SEEDS[0], SEEDS[-1]))
    procs = {s: subprocess.Popen([sys.executable, os.path.abspath(__file__), "--lane-digest", source, build],
                                 env=dict(os.environ, PYTHONHASHSEED=str(s)), stdout=subprocess.PIPE,
                                 stderr=subprocess.STDOUT, text=True) for s in SEEDS}
    outs = {s: p.communicate()[0] for s, p in procs.items()}
    bad_exit = sorted(s for s, p in procs.items() if p.returncode != 0)
    check(not bad_exit, "every seed's process ran (failed: %s %s)" % (bad_exit, outs[bad_exit[0]][-300:] if bad_exit else ""))
    if bad_exit:
        return
    lanes = {}
    for s, out in outs.items():
        for line in out.splitlines():
            if "\t" in line:
                lane, rest = line.split("\t", 1)
                lanes.setdefault(lane, {}).setdefault(rest, []).append(s)
    # THE CONTROL COUNTS LANES SELECTED, never a lane whose shas are not in the clone: an `unreadable` answer is the same under
    # every seed, so a clone missing every recorded sha passed having selected nothing (ROW-BUDGET-3's final read, F1)
    gone = sorted(lane for lane, answers in lanes.items() if "unreadable" in answers)
    readable = [lane for lane in lanes if lane not in gone]
    check(not gone, "every lane's recorded shas are in this clone (unreadable: %s - fetch d-build and irisgl's o3de)" % gone[:3])
    check(len(readable) > 0, "the seeds' processes selected %d lane(s) (the control: > 0)" % len(readable))
    for lane, answers in sorted((l, a) for l, a in lanes.items() if l in readable):
        check(len(answers) == 1, "%s: ONE answer under %d seeds (%s)" % (
            lane[:42], len(SEEDS), "; ".join("%s under seeds %s" % (a.replace("\t", " rows, sha "), sd)
                                              for a, sd in sorted(answers.items()))))


def hash_order(source, build):
    """`--hash-order`: the row gate.selection_hash_order - seed_cases alone, its verdict line."""
    if not os.path.isfile(os.path.join(build, "CTestTestfile.cmake")):
        print("gate_selection: %s is not a configured build dir" % build)
        return 2
    seed_cases(source, build)
    print("gate.selection_hash_order: %s" % ("FAILED (%d)" % len(FAILURES) if FAILURES else "PASSED"))
    return 1 if FAILURES else 0


if __name__ == "__main__":
    if len(sys.argv) == 4 and sys.argv[1] == "--lane-digest":
        sys.exit(lane_digest(os.path.abspath(sys.argv[2]), os.path.abspath(sys.argv[3])))
    if len(sys.argv) == 4 and sys.argv[1] == "--hash-order":
        sys.exit(hash_order(os.path.abspath(sys.argv[2]), os.path.abspath(sys.argv[3])))
    if len(sys.argv) < 3:
        print(__doc__)
        sys.exit(2)
    sys.exit(main(os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])))
