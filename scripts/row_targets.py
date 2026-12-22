#!/usr/bin/env python3
"""THE TARGETS A ROW NEEDS BUILT, AND WHETHER A BUILD's STAMP COVERS THEM (ENGINE-HEADERS-1 stage 0: BUILD BY REACH; CODING_RULES
§ 4 "WHICH BUILD": before a sub-step's commit the build is the targets the changed code's rows need).

A row's TARGETS (CMake target names) are read from ctest's own listing and build.ninja, never guessed:
  * every word of its command (or the path after `--opt=`) that is the artefact of a target of the build - its executable,
    a library it is handed - and, for an executable that LAUNCHES THE APP (compiled with JAHSHAKA_BINARY=<the app's path>), the
    app's target;
  * its property JAH_BUILD_TARGETS: target names, `all` (the row reads every binary of the default build), or `none` (its
    script runs nothing the build makes beyond its command line). A row whose command is NOT an artefact (a python, sh,
    bash or cmake script) and that declares nothing is UNDECLARED: it needs `all` (a script may run any binary of the build:
    it is never run against a binary the call did not build). source.on_demand_rows holds every CODE row declared;
  * the same, transitively, for the setup and cleanup rows of every fixture it requires (ctest runs them with it).
COVERED: a target named in the stamp's `targets=` (cmake/BuiltFrom.cmake: what is current at the stamp's state), or `all` there
and the target in the closure of the default build (its order-only inputs included: ninja builds them). A record whose row's
targets are not all covered is never its tip's (gate_runlog.py `built.uncovered`); the lead tools build exactly the targets of
the rows they run (util.build_rows, `spec.sh test --code`).

usage: row_targets.py <build dir> < rows (one a line)   -> JSON {"targets": [...], "rows": {row: [...]}, "undeclared": [...],
       "unknown": [...]} on stdout; exit 0, 2 when the build cannot be read.
       row_targets.py --ensure [--] <command...>        THE TARGETS OF WHAT THE COMMAND RUNS BUILT FIRST (ensure(): rig.sh
       run and warm-app-cache.sh call it before they take the card); exit 0 built or nothing to build, 2 a build failed."""
import json
import os
import pickle
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
_VERSION = 3


def _names(v):
    """A property's values: ctest's listing gives a list property as a list or as one `;`-joined string."""
    return [x for w in ([] if v is None else [v] if isinstance(v, str) else list(v)) for x in str(w).split(";") if x]


class Ninja:
    """The build's target names (phony edges without a `/`), each one's inputs, and the closure of `all` - order-only inputs
    included (ninja builds them for `all`). Cached beside build.ninja on its mtime."""

    def __init__(self, build):
        self.build = os.path.realpath(build)
        self.target_of = {}     # artefact (realpath) -> target name
        self.targets = set()    # every target name
        self.default = set()    # target names inside the closure of `all`
        self.drives = {}        # artefact (realpath) -> the target of the app it SPAWNS (compiled with JAHSHAKA_BINARY=<its path>)

    @classmethod
    def load(cls, build):
        bn = os.path.join(build, "build.ninja")
        if not os.path.isfile(bn):
            return None
        key = (_VERSION, os.path.realpath(build), os.path.getmtime(bn))
        cache = os.path.join(build, ".row-targets.pickle")
        try:
            with open(cache, "rb") as f:
                k, n = pickle.load(f)
            if k == key:
                return n
        except Exception:
            pass
        n = cls(build)
        n._parse(bn)
        try:
            with open(cache + ".tmp", "wb") as f:
                pickle.dump((key, n), f, protocol=pickle.HIGHEST_PROTOCOL)
            os.replace(cache + ".tmp", cache)
        except OSError:
            pass
        return n

    def _abs(self, p):
        return os.path.normpath(p if os.path.isabs(p) else os.path.join(self.build, p))

    def _parse(self, path):
        sys.path.insert(0, HERE)
        from gate_graph import _find_unescaped, _split_ninja
        ins_of, phony, linked, spawns, cur = {}, {}, [], {}, None
        for line in open(path, errors="replace").read().replace("$\n", "").split("\n"):
            if line.startswith("  DEFINES") and cur and "JAHSHAKA_BINARY=" in line:
                m = re.search(r'JAHSHAKA_BINARY=\\?"?([^\s"\\]+)', line)
                if m:
                    spawns[cur] = m.group(1)          # an object of an executable that launches the app at this path
                continue
            if not line.startswith("build "):
                cur = None if line and not line.startswith(" ") else cur
                continue
            body = line[6:]
            c = _find_unescaped(body, ":")
            if c < 0:
                continue
            outs_s, rest = body[:c], body[c + 1:]
            bar = _find_unescaped(outs_s, "|")
            outs = _split_ninja(outs_s[:bar] if bar >= 0 else outs_s) + (_split_ninja(outs_s[bar + 1:]) if bar >= 0 else [])
            words = _split_ninja(rest)
            if not words:
                continue
            rule, ins = words[0], [w for w in words[1:] if w not in ("|", "||")]
            expl = words[1:words.index("|")] if "|" in words else words[1:words.index("||")] if "||" in words else words[1:]
            for o in outs:
                ins_of[o] = ins
            cur = outs[0] if outs and "_COMPILER" in rule else None
            if "_LINKER" in rule and outs:
                linked.append(outs[0])
            if rule == "phony" and len(outs) == 1 and "/" not in outs[0] and outs[0] != "all" \
                    and not outs[0].startswith("cmake_object_order_depends_target_"):
                phony[outs[0]] = expl
        seen, stack = set(), ["all"]
        while stack:
            for i in ins_of.get(stack.pop(), ()):
                if i not in seen:
                    seen.add(i)
                    stack.append(i)
        self.targets = set(phony)
        self.default = {t for t, ins in phony.items() if t in seen or (ins and all(i in seen for i in ins))}
        # an artefact's target: the phony edge naming it alone (`build Jahshaka: phony bin/Jahshaka`); of two names (a library's
        # target and its file name), the one without a dot
        for t in sorted(phony, key=lambda t: ("." in t, t)):
            ins = phony[t]
            if len(ins) == 1:
                self.target_of.setdefault(os.path.realpath(self._abs(ins[0])), t)
        # an artefact at the build's top whose path IS its target's name has no phony edge (CMake writes none): its link edge
        for o in linked:
            if "/" not in o and o not in phony:
                self.targets.add(o)
                self.target_of.setdefault(os.path.realpath(self._abs(o)), o)
                if o in seen:
                    self.default.add(o)
        # AN EXECUTABLE THAT LAUNCHES THE APP NEEDS THE APP BUILT (the final read's L1: nine test executables carry the app's
        # path, JAHSHAKA_BINARY, and none depends on its target - a row would pass against an app the call never built): each
        # link edge with an object compiled with that define needs the target whose artefact is the define's path
        for o in linked:
            for i in ins_of.get(o, ()):
                app = self.target_of.get(os.path.realpath(spawns[i])) if i in spawns else None
                if app:
                    self.drives[os.path.realpath(self._abs(o))] = app


def ctest_doc(build):
    sys.path.insert(0, HERE)
    import gate_graph
    raw, rc = gate_graph.ctest_inventory(build)
    if rc != 0:
        return None
    return json.loads(raw or "{}")


def pulls(doc):
    """{row: {the rows ctest runs WITH it}}: the setup and cleanup rows of every fixture it requires, transitively."""
    props = {t["name"]: {p["name"]: p["value"] for p in t.get("properties", [])} for t in doc.get("tests", [])}
    by_fixture = {}
    for n, p in props.items():
        for f in _names(p.get("FIXTURES_SETUP")) + _names(p.get("FIXTURES_CLEANUP")):
            by_fixture.setdefault(f, set()).add(n)
    out = {}
    for n in props:
        seen, todo = set(), [n]
        while todo:
            for f in _names(props.get(todo.pop(), {}).get("FIXTURES_REQUIRED")):
                for m in by_fixture.get(f, ()):
                    if m != n and m not in seen:
                        seen.add(m)
                        todo.append(m)
        out[n] = seen
    return out


def own_targets(t, nj):
    """(targets, undeclared, unknown names) of ONE row's listing entry `t` - its command's artefacts and its declaration."""
    cmd = [str(c) for c in (t.get("command") or [])]
    props = {p["name"]: p["value"] for p in t.get("properties", [])}
    out = set()
    for w in cmd:
        w = w.split("=", 1)[1] if w.startswith("-") and "=" in w else w
        if os.path.isabs(w):
            tg = nj.target_of.get(os.path.realpath(w))
            if tg:
                out.add(tg)
                if os.path.realpath(w) in nj.drives:
                    out.add(nj.drives[os.path.realpath(w)])   # it launches the app: the app's target too
    declared = "JAH_BUILD_TARGETS" in props
    unknown = []
    for v in _names(props.get("JAH_BUILD_TARGETS")):
        if v == "none":
            continue
        if v != "all" and v not in nj.targets:
            unknown.append(v)
        out.add(v)
    undeclared = bool(cmd) and nj.target_of.get(os.path.realpath(cmd[0])) is None and not declared
    # A ROW WHOSE EXECUTABLE IS NOT BUILT YET has no command in ctest's listing (ctest drops the command of an add_test whose
    # executable it cannot find): its target cannot be read, so it needs the default build, which makes it (a row registered
    # and never built ran "Not Run" under a by-reach --code: engine.lobe_energy, 2026-11-29, spikes/m1b/tool-fault/).
    if undeclared or not cmd:
        out.add("all")
    return out, undeclared, unknown


def row_targets(build, rows, doc=None, nj=None):
    """{"targets": sorted union, "rows": {row: sorted}, "undeclared": [rows - their own or a pulled row's], "unknown":
    ["row: name" - a declared name that is no target of the build]} for `rows` (each with the rows ctest runs with it)."""
    nj = nj or Ninja.load(build)
    doc = doc if doc is not None else ctest_doc(build)
    if nj is None or doc is None:
        raise OSError(f"the build {build} cannot be read (build.ninja or ctest's listing)")
    by = {t["name"]: t for t in doc.get("tests", [])}
    pl = pulls(doc)
    res, und, unk, every = {}, set(), [], set()
    for r in rows:
        if r not in by:
            continue
        need = set()
        for m in [r, *sorted(pl.get(r, ()))]:
            tg, u, k = own_targets(by[m], nj)
            need |= tg
            if u:
                und.add(m)
            unk += [f"{m}: {x}" for x in k]
        res[r] = sorted(need)
        every |= need
    return {"targets": sorted(every), "rows": res, "undeclared": sorted(und), "unknown": sorted(set(unk))}


def uncovered(stamp_targets, needs, nj):
    """The targets of `needs` the stamp does not claim: a target is covered when the stamp names it, or names `all` and the
    target is in the default build's closure."""
    have = set(stamp_targets or ())
    return sorted(t for t in needs if t not in have and not ("all" in have and (t == "all" or t in nj.default)))


# (never --test-dir: every caller hands _ctest_rows the test dir already resolved and runs `ctest -N` IN it - passing a relative
# --test-dir again listed <dir>/<dir>, no rows, and `rig.sh run -- ctest --test-dir build-linux ...` built nothing and warmed
# nothing: RLH1-S3's card run measured a STALE jahlab, ~10 min of card, 2026-12-04)
CTEST_SELECT = {"-R", "--tests-regex", "-E", "--exclude-regex", "-L", "--label-regex", "-LE", "--label-exclude", "-I",
                "--tests-information", "-FA", "--fixture-exclude-any", "-FS", "--fixture-exclude-setup",
                "-FC", "--fixture-exclude-cleanup"}


def _build_dir_of(path):
    """The build dir an artefact sits in: the nearest directory above it holding build.ninja, or None."""
    d = os.path.dirname(os.path.realpath(path))
    while d and d != "/":
        if os.path.isfile(os.path.join(d, "build.ninja")):
            return d
        d = os.path.dirname(d)
    return None


def _custom_target_of(bd, path):
    """The custom target whose JAH_ARTEFACT `path` is - a generated header, a stamp (<bd>/built_from_artefacts.txt:
    `<target>=<file>`; a group of many files and `all` name no one of them) - or None."""
    try:
        art = [ln.split("=", 1) for ln in open(os.path.join(bd, "built_from_artefacts.txt")).read().splitlines() if "=" in ln]
    except OSError:
        return None
    real, names = os.path.realpath(path), [n for n, _ in art]
    return next((n for n, f in art if n != "all" and names.count(n) == 1 and os.path.realpath(f) == real), None)


def _ctest_rows(bd, args):
    """The rows a ctest command line selects in build dir `bd` (its selection options only, read by `ctest -N`)."""
    sel, i = [], 0
    while i < len(args):
        a = args[i]
        if a in CTEST_SELECT and i + 1 < len(args):
            sel += [a, args[i + 1]]
            i += 2
            continue
        if "=" in a and a.split("=", 1)[0] in CTEST_SELECT:
            sel.append(a)
        i += 1
    p = subprocess.run(["ctest", "-N", *sel], cwd=bd, capture_output=True, text=True, errors="replace")
    return re.findall(r"^\s*Test\s+#\d+: (\S+)", p.stdout, re.M) if p.returncode == 0 else []


def slot():
    """this repo's build server client, buildserver/job.sh (its `build-run`: one ninja a build dir, the box's width - RULINGS 20),
    by its path from this file"""
    return os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "buildserver", "job.sh")


def ensure(cmd, cwd, out=sys.stdout):
    """THE TARGETS OF WHAT A COMMAND RUNS, BUILT BEFORE IT RUNS (URGENT #248: a GPU fixture's row ran twice on a STALE
    test_gi_feedback_closed_box after `spec.sh test --code` - which builds the code rows' targets only - and a warm-up's
    jahlab was stale the same way): the rows a `ctest` in `cmd` selects (their targets, as row_targets) and every word of
    `cmd` that is an artefact of a build (an executable, or one handed to a script: its target, and the app it launches),
    built by `ninja` in their build dir (a current target costs ninja's no-op, ~0.1 s) UNDER THE BUILD SERVER's `build-run` (BUILD-PLACE-1;
    URGENT #66: two ninjas in one build dir lose its .ninja_deps; RULINGS 20): it waits while another ninja builds that dir, its
    width appended (slot()). (ok, lines); never refused for a command that runs nothing a build makes; REFUSED for a `ctest` in a
    build whose selected rows cannot be read, or a tree with no buildserver/job.sh."""
    want = {}   # build dir -> set of targets
    words = [str(w) for w in cmd]
    for k, w in enumerate(words):
        if os.path.basename(w) == "ctest":
            args = words[k + 1:]
            bd = cwd
            for j, a in enumerate(args):
                if a == "--test-dir" and j + 1 < len(args):
                    bd = os.path.join(cwd, args[j + 1])
                elif a.startswith("--test-dir="):
                    bd = os.path.join(cwd, a.split("=", 1)[1])
            if os.path.isfile(os.path.join(bd, "build.ninja")):
                rows = _ctest_rows(bd, args)
                if not rows:   # (a ctest whose rows cannot be read is never run on binaries nobody checked: REFUSED, named)
                    return False, [f"REFUSED (exit 2): the rows `ctest {' '.join(args)}` selects in {bd} cannot be read (ctest -N: "
                                   "none) - their targets are unchecked; nothing run"]
                want.setdefault(os.path.realpath(bd), set()).update(row_targets(bd, rows)["targets"])
            break
    # A RELATIVE PATH IS AN ARTEFACT TOO (LAB-PATHS-1, the lead's ruling 12; REDS-C8: `rig.sh run` of a relative direct binary path
    # ran it STALE - only absolute words were looked up): each word is resolved against the command's cwd; the program itself
    # (the first word) named by a path that resolves to nothing is REFUSED - it cannot be checked, so it is never run
    if words and "/" in words[0] and not os.path.exists(os.path.join(cwd, words[0])):
        return False, [f"REFUSED (exit 2): the program `{words[0]}` resolves to nothing from {cwd} - its build cannot be checked; "
                       "nothing run"]
    for w in words:
        w = w.split("=", 1)[1] if w.startswith("-") and "=" in w else w
        w = os.path.join(cwd, w) if w and not os.path.isabs(w) else w
        if not w:
            continue
        bd = _build_dir_of(w)   # (an artefact not made yet has its target all the same: it is built)
        nj = Ninja.load(bd) if bd else None
        tg = (nj.target_of.get(os.path.realpath(w)) or _custom_target_of(bd, w)) if nj else None
        if tg:
            want.setdefault(os.path.realpath(bd), set()).add(tg)
            if os.path.realpath(w) in nj.drives:
                want[os.path.realpath(bd)].add(nj.drives[os.path.realpath(w)])
    lines, ok = [], True
    if want and not os.path.isfile(slot()):
        return False, [f"REFUSED (exit 2): no build server client at {slot()} - every build of a tree runs through its build-run; "
                       "nothing built, nothing run"]
    tree = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    for bd, tg in sorted(want.items()):
        tg = sorted(tg)
        # (a pass that re-ran CMake may end with steps left - GATE_AND_RIG "A Debug build can stop silently after a CMake
        # re-run": another pass, three at most, as the lead tools' build does)
        worked = False
        for _ in range(3):
            p = subprocess.run(["bash", slot(), "build-run", tree, "--build", bd, "--", "nice", "-n", "19", "ionice", "-c", "3", "ninja", "-C",
                                bd, *tg], capture_output=True, text=True, errors="replace")
            worked = worked or "ninja: no work to do." not in p.stdout
            if p.returncode or not re.search(r"^\[\d+/\d+\] Re-running CMake", p.stdout, re.M):
                break
        tail = [l for l in (p.stdout + p.stderr).splitlines() if l.strip()][-6:]
        if p.returncode:
            ok = False
            lines.append(f"REFUSED (exit 2): the targets of what it runs did not build in {bd} ({', '.join(tg[:12])}): rc "
                         f"{p.returncode}" + "".join("\n  | " + l[:200] for l in tail))
        else:
            did = "REBUILT (they were stale)" if worked else "current"
            lines.append(f"the targets of what it runs ({len(tg)}: {', '.join(tg[:12])}{' ...' if len(tg) > 12 else ''}) "
                         f"built first: {did}")
    return ok, lines


if __name__ == "__main__":
    if len(sys.argv) > 2 and sys.argv[1] == "--ensure":
        a = sys.argv[2:]
        a = a[1:] if a[:1] == ["--"] else a
        ok, lines = ensure(a, os.getcwd())
        for l in lines:
            print(f"row_targets: {l}")
        sys.exit(0 if ok else 2)
    if len(sys.argv) != 2:
        print(__doc__)
        sys.exit(2)
    rows = [l.strip() for l in sys.stdin if l.strip()]
    try:
        print(json.dumps(row_targets(sys.argv[1], rows), sort_keys=True))
    except OSError as e:
        print(f"row_targets: {e}", file=sys.stderr)
        sys.exit(2)
