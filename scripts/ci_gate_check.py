#!/usr/bin/env python3
"""ci_gate_check — THE SERVING: which rows of a build already have their answer (DOCS/PROCESS.md; TESTING-SIMPLE).

    scripts/ci_gate_check.py serve --build <dir> [--tip <sha>] (--rows <file>|- | --all) [--json]

A row is SERVED at the tip C when the newest record of the row at C — else at the nearest ancestor A of C that holds
one — PASSED, and:
  * its build was its tip's (BUILT_FROM clean and equal to the record's tip), irisgl at that tip's own pin;
  * its DECLARATION and DATA hashes equal the build's at C (a hash unknown on either side is never equal);
  * the fork pin at A equals C's, or the row does not reach the fork (the build graph);
  * the whole range A..C does not reach the row (gate-scope's selection: the graph, the symbols, the rules);
  * it is not a measuring row (label `measure`: a measurement is never served);
  * its record was taken in this ENVIRONMENT (WORKFLOW-STREAMLINE-1 5.3, gate_runlog.env_fingerprint; #167's driver one field):
    a CARD row (every row without the derived label `code`) at an equal whole fingerprint, a CPU row at an equal compiler and Qt.
A TIMEOUT marked `no_verdict` (cold, or at its cap edge: gate_runlog.no_verdict, WORKFLOW-STREAMLINE-1 5.2) is never served
red: it runs.
A row is SERVED-RED (URGENT #54: re-running a red at the same input is a quiet retry that could flip it green by chance)
when its newest record is a red RESULT (FAIL, TIMEOUT, CRASH; NOTRUN and NOADMIT are not results - but a NOTRUN BEHIND a
row it needs, gate_runlog's `behind`, stands as a red while those rows stay red there: URGENT #123) at THIS very tree (never
an ancestor's: the diff may have fixed it) with the build configuration, declaration, data and environment equal: it is in
neither "served" nor "run" but in "red" ({row: {from, run, verdict, failLine, seconds}}), reported RED with its record;
a deliberate re-run is spec.sh test's --rerun-red <row> --why <text>.
Every other row RUNS, with the reason. The serving decides nothing else: a red is the run's, read by the lead.
Exit 0; 2 when the build or the tip cannot be read.
"""
import argparse
import hashlib
import importlib.util
import json
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import gate_graph  # noqa: E402
import gate_runlog  # noqa: E402

CANDIDATES_MAX = 40          # the newest ancestors holding records that one serving reads (a selection each)


def load_gs():
    spec = importlib.util.spec_from_file_location("gate_scope", os.path.join(HERE, "gate-scope.py"))
    gs = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(gs)
    return gs


def _git(args, cwd):
    try:
        r = subprocess.run(["git"] + args, cwd=cwd, capture_output=True, text=True)
    except OSError:                  # a tree without irisgl (a toy)
        return ""
    return r.stdout.strip() if r.returncode == 0 else ""


def candidates(root, tip):
    """[(A, A's irisgl pin, A's fork pin)]: the tip and its ancestors that hold a record, newest first."""
    have, d = set(), gate_runlog.log_dir()
    rx = re.compile(r'"studio": "([0-9a-f]{40})"')
    if os.path.isdir(d):
        for f in os.listdir(d):
            if f.endswith(".jsonl"):
                with open(os.path.join(d, f), errors="replace") as fh:
                    have |= set(rx.findall(fh.read()))
    out = []
    for c in _git(["rev-list", "--topo-order", tip], root).split():
        if c in have:
            ig = _git(["rev-parse", f"{c}:irisgl"], root)
            fk = _git(["rev-parse", f"{ig}:thirdparty/ogre-next"], os.path.join(root, "irisgl")) if ig else ""
            out.append((c, ig, fk))
            if len(out) >= CANDIDATES_MAX:
                break
    return out


def records_by_tip(pins):
    """{sha: {row: [run records, oldest first]}} for every sha of `pins` ({sha: its irisgl pin}): a clean tree (the fork's
    unknown = dirty), a build of that tip, irisgl at its pin; row records only (a pool's arms ride on their row)."""
    out = {t: {} for t in pins}
    d = gate_runlog.log_dir()
    if not os.path.isdir(d):
        return out
    for f in sorted(os.listdir(d)):
        if not f.endswith(".jsonl"):
            continue
        for line in open(os.path.join(d, f), errors="replace"):
            try:
                r = json.loads(line)
            except ValueError:
                continue
            t = r.get("tip") or {}
            sha = t.get("studio")
            if sha not in out or r.get("kind") or r.get("arm") or t.get("studio_dirty") or t.get("irisgl_dirty") \
                    or t.get("fork_dirty") is not False or (t.get("built") or {}).get("fork_dirty") is not False:
                continue
            if gate_runlog.stale_build(t) or (pins[sha] and t.get("irisgl") != pins[sha]):
                continue
            if r.get("verdict") in ("NOADMIT", None) or r.get("verdict") == "NOTRUN" and not r.get("behind"):
                continue   # (a NOTRUN behind a red fixture is kept: URGENT #123, classify)
            out[sha].setdefault(r.get("suite"), []).append(r)
    for recs in out.values():
        for v in recs.values():
            v.sort(key=lambda r: str(r.get("ts")))
    return out


def fork_rows(build, graph, inv):
    """{row} that reach the fork by the graph (its executables, or the app for an app row, depend on ogre-next)."""
    if graph is None:
        return set(inv)
    fe = set()
    for n in list(graph.rev):
        if "/irisgl/thirdparty/ogre-next" in n:
            fe |= graph.reach(n)
    app = os.path.normpath(os.path.join(build, "bin", "Jahshaka"))
    return {n for n, t in inv.items() if (t.get("exes") or set()) & fe or (t.get("kind") == "app" and app in fe)}


def reach_key(build, a, tip):
    """THE KEY OF ONE ANCESTOR'S REACH (URGENT FIX LIST #57, the builder's half): what Reach.of(a) reads, hashed - the
    ancestor and the tip, the build's stamp (BUILT_FROM), its ctest inventory's files (path, mtime, size: the lead's own
    rule in spec.sh's reach cache), the selector's scripts (gate-scope.py, gate_graph.py, this file), and THE GRAPH's own
    inputs (build.ninja and .ninja_deps: path, mtime, size - PHOTON-7 stage 10-3: a build dir whose deps log had vanished
    answered from a blind graph, 249 rows where the rebuilt one answers 252, and that answer was served from the disk
    after the rebuild because nothing in the key moved). Any change of any of them is a new key; the range's commits are
    fixed by their two shas."""
    h = hashlib.sha256()
    h.update(f"{a}..{tip}\n".encode())
    for f in (os.path.join(build, "BUILT_FROM"), os.path.join(HERE, "gate-scope.py"), os.path.join(HERE, "gate_graph.py"),
              os.path.abspath(__file__)):
        try:
            with open(f, "rb") as fh:
                h.update(fh.read())
        except OSError:
            h.update(b"-")
    for f in (os.path.join(build, "build.ninja"), os.path.join(build, ".ninja_deps")):
        try:
            st = os.stat(f)
            h.update(f"graph {f}:{st.st_mtime_ns}:{st.st_size}\n".encode())
        except OSError:
            h.update(f"graph {f}: absent\n".encode())
    # (the inventory's files: EXACTLY the CTestTestfile.cmake files ctest reads - its subdirs() chain, never a glob of the build
    # dir, where a removed directory's stale file stays: CODING_RULES § 5, URGENT #166; ITEM 33)
    tf = gate_graph.ctest_testfiles(build)
    for rel, mt, sz in tf:
        h.update(f"{os.path.join(build, rel, 'CTestTestfile.cmake')}:{mt}:{sz}\n".encode())
    if not tf:
        h.update(b"-")
    return h.hexdigest()[:20]


class Reach:
    """The rows a range A..C reaches (gate-scope's selection on one graph and one inventory); None = every row.
    Each ancestor's answer is CACHED ON DISK (`disk`, the default: <build>/ci-reach/<reach_key>.json - URGENT FIX LIST
    #57: a master check's every call paid each ancestor's selection again at the same tip); the graph and the
    inventory are loaded only when an answer has to be computed."""

    def __init__(self, gs, build, tip, disk=True):
        import copy
        self.gs, self.build, self.tip, self.copy = gs, build, tip, copy
        self.disk = disk
        self._graph = self._inv0 = self._fork = None
        self.cache = {}
        self.hits = self.computed = 0

    def _load(self):
        if self._inv0 is None:
            import gate_graph
            self._graph = gate_graph.NinjaGraph.load(self.build)
            self._inv0 = self.gs.load_inventory(self.build)
            self.gs.classify_rows(self._inv0, self._graph, self.build)
            self._fork = fork_rows(self.build, self._graph, self._inv0)

    def labels_inv(self):
        """The ctest inventory alone (its labels): no graph, so a serving whose every answer is cached loads none."""
        if self._inv0 is not None:
            return self._inv0
        if getattr(self, "_labels", None) is None:
            self._labels = self.gs.load_inventory(self.build)
        return self._labels

    @property
    def graph(self):
        self._load()
        return self._graph

    @property
    def inv0(self):
        self._load()
        return self._inv0

    @property
    def fork(self):
        self._load()
        return self._fork

    def same_tree(self, a):
        """Is commit `a`'s tree this tip's (the same Studio tree, so the same irisgl pin and fork)?"""
        return a == self.tip or subprocess.run(["git", "diff", "--quiet", a, self.tip], cwd=self.gs.ROOT).returncode == 0

    def of(self, a):
        if a in self.cache:
            return self.cache[a]
        path = os.path.join(self.build, "ci-reach", reach_key(self.build, a, self.tip) + ".json") if self.disk else None
        if path:
            try:
                with open(path) as fh:
                    doc = json.load(fh)
                reach = None if doc.get("reach") is None else set(doc["reach"])
                self.cache[a] = reach
                self.hits += 1
                return reach
            except (OSError, ValueError):
                pass
        self.computed += 1
        reach = None
        if a == self.tip or subprocess.run(["git", "diff", "--quiet", a, self.tip], cwd=self.gs.ROOT).returncode == 0:
            reach = set()                          # the same tree: nothing reaches anything
        else:
            try:
                rng = f"{a}..{self.tip}"
                S = self.gs.select(self.gs.touched_paths(rng), rng, self.build, graph=self.graph,
                                   inv=self.copy.deepcopy(self.inv0), quiet_graph=True)
                if not S.full_tier:
                    reach = set(S.selected) | set(S.tools_dropped)
                    if S.fork_bump:
                        reach |= self.fork
            except SystemExit:
                reach = None
        self.cache[a] = reach
        if path:
            try:
                os.makedirs(os.path.dirname(path), exist_ok=True)
                tmp = path + ".tmp"
                with open(tmp, "w") as fh:
                    json.dump({"a": a, "tip": self.tip, "reach": None if reach is None else sorted(reach)}, fh)
                os.replace(tmp, path)
            except OSError:
                pass
        return reach


def env_differs(rec, fact, now):
    """Why a record was taken in ANOTHER ENVIRONMENT (None when equal) - WORKFLOW-STREAMLINE-1 5.3 (gate_runlog's fingerprint; URGENT
    #167's driver one field of it): a CARD row (every row without the derived label `code`) compares the whole fingerprint, a CPU
    row the compiler and Qt alone; the fields that moved are named (the driver among them). A record with no fingerprint (one
    written before it) is never equal."""
    card = gate_runlog.takes_card((fact or {}).get("labels"))
    key = "card" if card else "cpu"
    have = rec.get("env") or {}
    # AN UNREADABLE FIELD IS NEVER EQUAL (#167's law; the branch audit's B7): "?" on either side - "?" against "?" too - says
    # nothing about the two environments being one. A field the RECORD PREDATES (URGENT #188's `gpu`) is not unreadable: its
    # card hash differs, so it is another environment, and the moved line below names it ("not recorded -> <now>")
    ks = gate_runlog.ENV_FIELDS if card else gate_runlog.CPU_FIELDS
    hf, nf = have.get("fields") or {}, now.get("fields") or {}
    blind = [k for k in ks if hf.get(k) == "?" or nf.get(k, "?") == "?"]
    if have and blind:
        return (f"a {'card' if card else 'CPU'} row: its environment's {', '.join(sorted(set(blind)))} unreadable (on the record's side "
                "or now) - an unknown field is never equal")
    if have.get(key) and have.get(key) == now.get(key):
        return None
    moved = [f"the {k} {hf.get(k, 'not recorded')} -> {nf.get(k)}" for k in (gate_runlog.ENV_FIELDS if card else gate_runlog.CPU_FIELDS)
             if hf.get(k) != nf.get(k)]
    return (f"a {'card' if card else 'CPU'} row, its record taken in another environment: "
            + ("; ".join(moved) if have else "the record has no environment fingerprint"))


def reads_whole_tree(row, fact):
    """A lint (a `source.*` row, label lint or hygiene) reads the whole tree - its registrations, its inventory, every file - so
    the build graph's reach says nothing of its input: only a record of THIS very tree answers it, GREEN OR RED (URGENT #245:
    gate.selection's red at 7b08423ff was served after e74af8680 changed the CMake registrations it reads - the green side had
    this rule, the red side had not)."""
    labels = (fact or {}).get("labels") or ()
    return row.startswith("source.") or "lint" in labels or "hygiene" in labels


def why_not(rec, fact, row, reach, a_fork, tip_fork, cfg=None, env=None):
    """Why record `rec` at A cannot stand for the row at C (None when it can); `cfg`: the build's configuration."""
    if rec.get("verdict") != "PASS":
        return f"its newest record is {rec.get('verdict')} ({(rec.get('failLine') or '')[:120]})"
    if fact is None:
        return "the row is not in the build's ctest inventory"
    if reads_whole_tree(row, fact) and not reach.same_tree(rec["tip"]["studio"]):
        # a lint reads the whole tree, so only a record of THIS tree answers it (2026-10-14: seven unpriced rows passed R2 by a
        # served record of an older tree); at the same tree it is the same answer (URGENT FIX LIST #20)
        return "a lint reads the whole tree: served only by a record of this very tree"
    cw = gate_graph.config_why(rec.get("config"), cfg)   # (the differing term, named: never the build type when it is equal)
    if cw:
        return cw
    why = env_differs(rec, fact, env or {})
    if why:
        return why
    d = rec.get("declaration")
    d = d.get("hash") if isinstance(d, dict) else None
    if not d or d != (fact.get("declaration") or {}).get("hash"):
        return "its declaration changed (or is unknown)"
    if not rec.get("data_hash") or rec.get("data_hash") != fact.get("data_hash"):
        return "its data changed (or is unknown)"
    if a_fork != tip_fork and row in reach.fork:   # (the fork's rows read the graph: only when the pin moved)
        return "the fork pin moved and the row reaches the fork"
    r = reach.of(rec["tip"]["studio"])
    if r is None or row in r:
        return f"{rec['tip']['studio'][:9]}..{reach.tip[:9]} reaches it"
    return None


# THE RESULTS THAT ARE RED (URGENT #54): a verdict other than PASS that is a result. NOTRUN and NOADMIT are not results
# (records_by_tip drops them): a row that never ran has no answer to serve, red or green.
RED_RESULTS = ("FAIL", "TIMEOUT", "CRASH")


def red_stands(rec, fact, reach, cfg, env=None):
    """Why the red record `rec` does NOT stand at this tip (None when it does: SERVED-RED). URGENT #54: re-running a red at
    the same input is a quiet retry that could flip it green by chance, so a red recorded at THIS tree - or at an ancestor
    whose diff since does not reach the row (TEST-STREAMLINE-1) - with the same build configuration, declaration and data, is
    reported with its record and
    not run again (a deliberate re-run is spec.sh test's --rerun-red <row> --why <text>)."""
    if rec.get("verdict") not in RED_RESULTS:
        return f"its verdict {rec.get('verdict')} is not a red result"
    if rec.get("no_verdict"):   # WORKFLOW-STREAMLINE-1 5.2 (gate_runlog.no_verdict): a TIMEOUT cold or at its cap edge answers nothing
        return f"NO VERDICT ({rec['no_verdict']}): it runs again, warm"
    if fact is None:
        return "the row is not in the build's ctest inventory"
    if reads_whole_tree(rec.get("suite") or "", fact) and not reach.same_tree(rec["tip"]["studio"]):
        return "a red of an ancestor's tree, and a lint reads the whole tree: its red stands only at this very tree"
    if not reach.same_tree(rec["tip"]["studio"]):
        # AN ANCESTOR's RED STANDS WHERE THE DIFF SINCE DOES NOT REACH THE ROW (TEST-STREAMLINE-1, the stage-1 audit's finding 2;
        # the lead's ruling: a red at an UNCHANGED input is served red - re-running it is a retry for green, CODING_RULES §1).
        # It ran again at every later tip before ("the diff may have fixed it") - a comment-only commit re-ran lab.monitor
        r = reach.of(rec["tip"]["studio"])
        if r is None or rec.get("suite") in r:
            return f"a red of an ancestor's tree, and {rec['tip']['studio'][:9]}..{reach.tip[:9]} reaches it (the fix may be in it)"
    cw = gate_graph.config_why(rec.get("config"), cfg)
    if cw:
        return cw
    why = env_differs(rec, fact, env or {})
    if why:
        return why
    d = rec.get("declaration")
    d = d.get("hash") if isinstance(d, dict) else None
    if not d or d != (fact.get("declaration") or {}).get("hash"):
        return "its declaration changed (or is unknown)"
    if not rec.get("data_hash") or rec.get("data_hash") != fact.get("data_hash"):
        return "its data changed (or is unknown)"
    return None


def behind_stands(rec, fact, reach, cfg, at, env=None):
    """Why the NOT-RUN-behind record `rec` does NOT stand (None when it does: SERVED-RED). URGENT #123: a row ctest did
    not run because a row it needs went red (gate_runlog's `behind`) has no answer of its own, and running its call again
    runs nothing while that row stays red - 8B's plan listed such a part seven times. So it stands as a red, NOT RUN behind
    its fixture, while (a) it was recorded at THIS tree with the same configuration, declaration and data (a new tip
    starts clean), and (b) every row it waited on is red at that same commit still (`at`: {row: [records]} there, the
    newest last: a fixture re-run green frees it)."""
    if not reach.same_tree(rec["tip"]["studio"]):
        return "a not-run of an ancestor's tree"
    why = red_stands(dict(rec, verdict="FAIL"), fact, reach, cfg, env)
    if why:
        return why
    for f in rec.get("behind") or ():
        fr = (at.get(f) or [None])[-1]
        if not fr or fr.get("verdict") not in RED_RESULTS and not (fr.get("verdict") == "NOTRUN" and fr.get("behind")):
            return f"the row it waited on, {f}, is no longer red at this tree"
    return None


def classify(rec, fact, row, reach, a_fork, tip_fork, cfg, at=None, env=None):
    """("served", None) | ("red", None) | ("run", why) for the row's newest record `rec` at the tip (`at`: every row's
    records at the commit `rec` is from - read for a NOT RUN behind its fixture)."""
    if rec.get("verdict") == "NOTRUN" and rec.get("behind"):
        why = behind_stands(rec, fact, reach, cfg, at or {}, env)
        return ("red", None) if why is None else ("run", f"NOT RUN behind {', '.join(rec['behind'])}; {why}")
    if rec.get("verdict") in RED_RESULTS:
        why = red_stands(rec, fact, reach, cfg, env)
        return ("red", None) if why is None else ("run", why if "ancestor" in why or why.startswith("NO VERDICT") else
                                                  f"its newest record is {rec.get('verdict')} ({(rec.get('failLine') or '')[:120]}); {why}")
    why = why_not(rec, fact, row, reach, a_fork, tip_fork, cfg, env)
    return ("run", why) if why else ("served", None)


def serve(build, tip, rows):
    """({row: {from, record}}, {row: why}, {row: the red record}) for `rows` at `tip` over `build`: served (a PASS that
    answers the row), to run (with why), SERVED-RED (a red result at this very tree and inputs: neither served nor run)."""
    gs = load_gs()
    build = gs.resolve_build(build)
    reach = Reach(gs, build, tip)
    facts, cfg, _ = gate_runlog.row_facts(build)
    if cfg:   # the flags half, read once: config_equal proves a record's flags from its own hash (URGENT #154)
        cfg = dict(cfg, keys=gate_graph.config_keys(build))
    cands = candidates(gs.ROOT, tip)
    got = records_by_tip({c: ig for c, ig, _ in cands})
    tip_fork = next((fk for c, _, fk in cands if c == tip), None) or \
        _git(["rev-parse", f"{_git(['rev-parse', f'{tip}:irisgl'], gs.ROOT)}:thirdparty/ogre-next"],
             os.path.join(gs.ROOT, "irisgl"))
    env = gate_runlog.env_fingerprint(build)   # 5.3: the environment of now, the build's compiler and Qt
    served, run, red = {}, {}, {}
    for row in rows:
        labels = set((reach.labels_inv().get(row) or {}).get("labels") or ())
        if labels & gate_runlog.MEASURING:
            run[row] = "a measurement is never served"
            continue
        hit = next(((c, fk) for c, _, fk in cands if got[c].get(row)), None)
        if not hit:
            run[row] = "no record of it at the tip or an ancestor"
            continue
        rec = got[hit[0]][row][-1]
        kind, why = classify(rec, facts.get(row), row, reach, hit[1], tip_fork, cfg, got[hit[0]], env)
        if kind == "run":
            run[row] = f"{hit[0][:9]}: {why}"
        elif kind == "red":
            red[row] = {"from": hit[0], "run": rec.get("run"), "verdict": rec.get("verdict"),
                        "failLine": rec.get("failLine"), "seconds": rec.get("seconds")}
            if rec.get("behind"):
                red[row]["behind"] = rec["behind"]
        else:
            served[row] = {"from": hit[0], "run": rec.get("run"), "tier": rec.get("tier"), "seconds": rec.get("seconds")}
    return served, run, red


def main():
    ap = argparse.ArgumentParser()
    sub = ap.add_subparsers(dest="cmd", required=True)
    s = sub.add_parser("serve", help="which rows a record answers at the tip, and why the others run")
    s.add_argument("--build", required=True)
    s.add_argument("--tip", default=None)
    s.add_argument("--rows", default=None, help="a file of row names, one per line ('-' = stdin)")
    s.add_argument("--all", action="store_true", help="every row of the build")
    s.add_argument("--json", action="store_true")
    a = ap.parse_args()
    gs = load_gs()
    build = gs.resolve_build(a.build)
    tip = _git(["rev-parse", a.tip or "HEAD"], gs.ROOT)
    if not tip:
        print(f"ci_gate_check: cannot resolve the tip {a.tip or 'HEAD'} in {gs.ROOT}", file=sys.stderr)
        return 2
    if a.all:
        rows = sorted(gs.load_inventory(build))
    elif a.rows:
        rows = [l.strip() for l in (sys.stdin if a.rows == "-" else open(a.rows)) if l.strip()]
    else:
        ap.error("give --rows <file> or --all")
    served, run, red = serve(build, tip, rows)
    if a.json:
        print(json.dumps({"tip": tip, "served": served, "run": run, "red": red}, sort_keys=True))
    else:
        for r, v in sorted(served.items()):
            print(f"SERVED {r}  from {v['from'][:9]} ({v.get('tier')}, {v.get('run')})")
        for r, v in sorted(red.items()):
            print(f"RED    {r}  from {v['from'][:9]} ({v.get('verdict')}, {v.get('run')}): {(v.get('failLine') or '')[:120]}")
        for r, why in sorted(run.items()):
            print(f"RUN    {r}  {why}")
        print(f"{len(served)} served, {len(red)} served-red, {len(run)} to run, at {tip[:9]}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
