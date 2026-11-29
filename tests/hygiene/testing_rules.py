#!/usr/bin/env python3
"""source.testing_rules — THE TESTING RULES THAT CAN BE READ FROM THE TREE (MODULAR-GATE-1; T6;
PHOTON_ATOM_CONTRACT §7b "the rules are source.* lint suites").

A rule a lead enforces by reading diffs does not scale; a rule a lint enforces does. The rules that are facts of the
tree and the build's registration, each with its name in the failure line:

  R1 A MEASUREMENT IS LABELLED AND HOLDS THE CARD. Every row that measures time — a `<suite>.timing` twin, a
     `.benchmark`, a row whose environment arms JAHSHAKA_TIMING_BARS — runs through scripts/gpu-exclusive.sh and carries
     the label `measure` (it runs at the sprint's ship only, alone on the card); tests/CMakeLists.txt's configure check
     proves the list's members are registered through the lock, this the other direction.
  R2 EVERY GUARD IS PRICED. Every row but a `measure` or target row has a line in scripts/gate-times.txt (its seconds):
     source.row_budget holds each against its budget, and an unpriced row cannot be held.
  R4 NO RUN_SERIAL WITHOUT ITS VERDICT. A RUN_SERIAL setting in a tests CMakeLists carries ITS row's reason: a comment
     naming RUN_SERIAL in the row's own block, or a comment block naming RUN_SERIAL and the row, or the row is one of
     the lock's rows.
  R5 EVERY ROW HAS A SUBJECT THAT SELECTS IT. A compiled row is the build graph's. An app row must be reachable from a
     change to what it tests: its script calls an API module that has an api file, or its directory is named by an
     AREA_RULE. A lint or script row must run a file of the tree or sit in a directory a rule names.
  R6 A ROW THAT READS ANOTHER ROW'S RUN REQUIRES IT: a row that DEPENDS on another registered row also
     FIXTURES_REQUIRES a fixture that row SETS UP, so `-R <row>` runs the parent first in the same home. A fixture's
     CLEANUP row is not a reader: ctest lists every row that sets up or requires the fixture it cleans as its DEPENDS (its
     own ordering, after them all) - those are never flagged (URGENT #133, rtreflect.lag_law.clean).
  R7 A GPU ROW STATES THE FRAMES IT RENDERS: every row on the card's slots (JAH_CLASS) carries JAHSHAKA_TEST_FRAMES
     (read from the property); the rows without it are listed in tests/hygiene/frames_pending.txt — a row without
     FRAMES the list does not name is RED, and a listed row that states FRAMES (or is gone) is RED until the list drops
     it (the ratchet only tightens; `--trim-frames-pending` drops them).
  R8 NO ROW OVER ONE MINUTE (TEST-CUT-1). Every line of scripts/gate-times.txt — every priced row and pool arm, ship
     or not — is at most 60 s: CLAUDE.md Testing, the owner's LAW of 2026-10-20 ("every test is capped at 60 s"); a
     longer row is rebuilt to the fewest frames its law needs, or archived, never registered. THE CAP IS ON THE PRICE —
     the row's own SOLO time — never on a loaded run: under the ship's 8-wide load a row runs slower by contention alone,
     and `sprint.sh ship` PRINTS after its run every row whose loaded time went over 60 s beside its solo price
     (information for the lead, never a red; TOOLING-7 stage 2).
  R9 EVERY SHIP ROW IS PRICED (TEST-CUT-1). Every row labelled `ship` (THE SHIP SET, CLAUDE.md Testing) has a line in
     scripts/gate-times.txt: `sprint.sh ship` refuses an unpriced ship row before any row runs, so an unpriced one is a
     ship that cannot start.
  R10 ONE FIXTURE CONFIG (FIXTURE-CONFIG-1). No test source under tests/ constructs a
     `jahshaka::engine::EngineConfig` except tests/support/enginetesthelpers.h: every engine fixture takes its config
     from `enginetest::testEngineConfig(logFile, EngineOverrides)`, the one place the harness sets what every fixture
     shares (the BOOT lane's shader cache). Read from the source with comments and strings blanked: an EngineConfig
     temporary (`EngineConfig{}`, `EngineConfig()`, `new EngineConfig`), a variable default- or brace-constructed
     (`EngineConfig cfg;`, `EngineConfig cfg{...}`, `EngineConfig cfg = {...}`), or a write to a field only an
     EngineConfig has (pluginDir, hlmsMediaDir, shaderCacheDir, asyncShaderThreads, optimizeShadowMeshes, logSink,
     headless, logFile, vr.enabled) is RED. A variable or a return INITIALISED from a call (the helper, a suite's own
     wrapper of it) is not a construction. RED ON BASE b96b95c00: 814 sites in 196 files.
  R11 THE ENGINE'S RECORD IS THE FIXTURES' ALONE (ENGINE-UPGRADE-U3 stage 2). No file under src/ or irisgl/mirror
     includes jahshaka/engine/EngineInspect.h — the test door onto the engine's own record of what a host set; the host
     keeps what it set.
  R12 A ROW WITH A SCRATCH ROOT UNDER THE BUILD DIR DECLARES ITS WIPE (TOOLING-7 stage 1). Every row whose
     ENVIRONMENT sets JAHSHAKA_DATA_ROOT or HOME to a path under the build dir owns that root: its command is
     tests/support/fresh_home.sh wiping it (the in-row wipe, a one-script row's default), or it FIXTURES_REQUIRES a
     fixture whose setup row is fresh_home.sh wiping it (jah_fresh_home_fixture: the same root, or a home the root sits
     in, or one of its --reset dirs), or it carries the test property JAHSHAKA_TEST_KEEPS_HOME with its one-line reason
     (a row whose LAW is a later launch on the same root). WHY: a root kept across runs outlives a library schema change
     — the app's reset keeps the storages, the old AssetStore has no sidecar directory, the library is REFUSED (exit 4)
     — and three ship rows went red that way on main's long-lived build-linux (shadercache.app 67cefee33, api.contract
     cd0587fdc, app.engine_selftest_validation f4ad56a90) and green in a fresh ship tree. RED ON BASE f4ad56a90:
     scripting.e2e.editor_controls.timing.
  R13 AN APP ROW WITH ITS OWN DATA ROOT BOOTS WARM (URGENT #76 / #78 / #79 / #82's class, the lead 2026-10-27). Every row
     that boots the app (its command names the Jahshaka binary; jahlab and the fixtures are not app rows) and carries
     its OWN data root - `--data-root <dir>` in its command, or JAHSHAKA_DATA_ROOT / HOME in its ENVIRONMENT - takes the
     tree's shared warm app cache for it: its command is fresh_home.sh --warm of a home that root sits in, or it
     FIXTURES_REQUIRES a fixture whose setup is fresh_home.sh --warm of one (jah_fresh_home_fixture's WARM). WHY: a
     root of its own is a virgin shader cache - ~300 shaders, 30-50 s of every boot, never healed - and four sweeps
     in one day found twenty-four app rows at or past the 60 s cap that way. A row whose SUBJECT is the cold path says
     so with the test property JAHSHAKA_COLD_BY_SUBJECT TRUE (samples.cold_open.import / .open, scripting.e2e.sky_swap_transient).
     What ctest cannot see is not read: a root a row's own script makes (material.live_roundtrip's stages) is the
     script's, warmed there. A HEADLESS app row (`--headless` / `--dump-api-docs` on its command, or the test property
     JAHSHAKA_HEADLESS TRUE where its script runs the app) boots the NULL render system: no shader cache - it is exempt
     (TEST-STREAMLINE-1 1b: its WARM fixture was a warm-up dependency for nothing).
  R14 A WARM FIXTURE's CONSUMER PROMOTES ON GREEN (HARNESS-1, the lead's ruling 2026-10-29). Every row that
     FIXTURES_REQUIRES a fixture whose setup is fresh_home.sh --setup --warm <home> (jah_fresh_home_fixture's WARM) runs
     as fresh_home.sh --promote of THAT home (and the same --cache key; WARM_HOME on jah_gpu_row /
     jah_gpu_exclusive_test, ${JAH_WARM_CONSUMER} before an add_test command). WHY: a --setup home has no exit to judge,
     so the 33 such rows never promoted and rebuilt their own content on every run (log.engine: 146,859 bytes of
     pipelines a run); its green run promotes it now, through hard links.
  R15 THE SHIPPED SEED IS OFF IN THE HARNESS (URGENT #143, 2026-11-02). Every GPU row that boots the app's EngineHost
     (JAH_CLASS app, selftest, vr) carries a JAHSHAKA_SHADER_SEED entry in its ENVIRONMENT or ENVIRONMENT_MODIFICATION -
     `set:none` from the registration (tests/cmake/vram_rows.cmake), or the row's own (a seed row's `unset:`, printed) -
     and scripts/warm-app-cache.sh exports JAHSHAKA_SHADER_SEED=none. WHY: a tree's bin/shadercache-seed (the ship tree
     after its seed step) is served to every data root without a microcode layer, so every cold test home booted on the
     seed's SPIR-V, never the build's own compile; only shadercache.app opted out.
  R16 A GI OR REFLECTION ROW DECLARES THE ROUTE IT MEASURES (URGENT #146, 2026-11-02). Every gi.* / rtreflect.* engine row
     (JAH_CLASS engine: it renders) has a fixture that declares its measured view's route - enginetest::declareRoutes /
     requireRoutes (tests/support/enginetesthelpers.h: asserted on the first frame against the frame's own record, the
     view's chain and the pause) - or is listed in tests/hygiene/routes_pending.txt with its derived declaration (a
     ratchet: never a name its copy at the merge-base with main lacks; a listed row that declares now, or is gone, is
     stale). WHY: BISTRO-REST-1's gi.feedback_closed_box rows measured the SCREEN INTEGRATE of a Live offscreen view as
     "the gather", with GI paused, and their output never said it.
  R16b AN `integrate` DECLARATION NAMES A SCENE THAT DOES NOT TRACE (ROUTE-ROWS-1 stage 0, 2026-11-04). The screen
     integrate is the diffuse only where a scene does not trace (detail::chainGiRoutes, irisgl/engine/src/GiChainRules.h:
     one producer, every view of a ray scene gathers), so a row that declares `integrate` - in its fixture's code
     (Routes().integrate()) or in routes_pending.txt - has a binary that turns the rays off in code (setRayTracing with
     any argument but a literal `true` or RayTracingMode::On / Auto - false, or an arm's variable - or
     RayTracingMode::Off). WHY: the Live offscreen contract's GI meaning was deleted; an `integrate` row on a ray scene would
     measure a route no view runs (red at frame 1, or a false listed declaration).
  R17 A ROW OUT OF FAST LOSES NO LAW THERE (TEST-STREAMLINE-1 5b, 2026-11-03). A row labelled `long` (FAST drops it; a
     feature's end runs it when its diff reaches it, and LONG) is the `_asan` twin of a registered guard every pass runs,
     with the same argv but the binary's `_asan`, the same environment but the sanitizer's options and the same frames -
     one source's laws, so FAST runs them once (the plain twin) and the reached feature end and LONG add the sanitizer.
  R18 THE CARD-WIDTH-2 LIST NAMES REAL ROWS AT HALF THE CARD (the landing audit's F2, 2026-11-04). Every name in
     tests/support/card-width-2-rows.txt - read by the list's ONE parse rule (width2_rows: a line stripped of its whitespace
     is a row unless empty or starting with '#'; tests/cmake/vram_rows.cmake and the lead's lib/sprint.py width2 read it so)
     - is a row name, listed once, a registered row, not `measure`, and registered at HALF the card's slots (vram:4: the
     registration read it); and every row at half the card is in the list (nothing else halves).
  R19 A BASH SCRIPT RUNS UNDER BASH (URGENT #183, 2026-11-20). A row whose command hands a script to `sh` (or `dash`) - at any
     place in its argv: fresh_home.sh's `--` hands one on too - where that script's first line is a bash shebang, is RED: on
     Ubuntu `sh` is dash, and a bash-only construct ($'...', [[ ]], arrays, pipefail) in it fails or does something else
     there. Such a row is registered `COMMAND bash <script>`. WHY: rtreflect.sky_invariant.first/.hold never ran (dash broke
     its $'...', e806ae21a on photon-7-9a), and 47 rows ran a bash script under dash, each one bash-only line from a red.
  R20 A TEST SETS THE STREAMING PACE ONLY THROUGH enginetest::StreamingPace (SHADER-SYSTEM-1 7.0's final read, reader 25,
     2026-11-23). Engine::setFramePace holds a pace until it is set again and enginetest::frames never touches it; four rows
     set Streaming with "the engine resets it" and every later law of theirs ran Streaming unasked (gi.screen_bind's (4) and
     (6), gi.async_arm_cold's Complete-frame control). A test source (tests/**, its comments and strings blanked) that calls
     setFramePace(FramePace::Streaming) is RED; the guard (tests/support/enginetesthelpers.h) sets it and gives Complete back.
And tests/support/fresh_home.sh behaves (a green run wipes, a red run keeps its evidence, concurrent warm runs).

Run: testing_rules.py <source-dir> <build-dir>
"""
import glob
import importlib.util
import json
import os
import re
import subprocess
import sys

FAILURES = []


def check(ok, what):
    print(("  ok: " if ok else "  FAIL: ") + what)
    if not ok:
        FAILURES.append(what)


LOCK = "gpu-exclusive.sh"
MEASURE = "measure"


def measures(n, t):
    """A row that MEASURES: a `.timing` twin, a `.benchmark`, or one whose environment arms the
    timing bars (JAHSHAKA_TIMING_BARS=1, tests/support/timingbars.h). A fixture's setup row
    measures nothing; a soak (open.crash_soak) is a `measure` row for its minutes, not a bar."""
    if t.get("fixture_setup"): return False
    return (n.endswith((".timing", ".benchmark")) or ".timing." in n
            or any("JAHSHAKA_TIMING_BARS=1" in e for e in t.get("env", [])))


def r1_bad(inv):
    return sorted(n for n, t in inv.items() if measures(n, t)
                  and not (any(c.endswith(LOCK) for c in t["cmd"]) and MEASURE in t["labels"]))




def r2_bad(inv, priced):
    return sorted(n for n, t in inv.items() if MEASURE not in t["labels"] and n not in priced)


LIMIT = 60.0
SHIP = "ship"


def r8_bad(price):
    """R8: [(row, seconds)] of every priced line over 60 s (CLAUDE.md Testing: every test is capped at 60 s)."""
    return sorted((n, s) for n, s in price.items() if s > LIMIT)


def r9_bad(inv, priced):
    """R9: the ship rows (label `ship`) with no line in scripts/gate-times.txt — the ship refuses them."""
    return sorted(n for n, t in inv.items() if SHIP in t["labels"] and n not in priced)


def prices(path):
    out = {}
    for l in open(path, errors="replace"):
        p = l.split()
        if len(p) >= 2 and not l.startswith("#"):
            try:
                out[p[0]] = float(p[1])
            except ValueError:
                pass
    return out


def r4_bad(name, text, gpu_rows):
    """A RUN_SERIAL setting's reason must belong to ITS row (the second Fable read, (b)): a comment
    naming RUN_SERIAL in the row's own block — the comment block right above the row's first
    registration line (add_test / a jah_*_test helper / set_tests_properties naming it) through
    the setting — or a comment block anywhere in the file that names RUN_SERIAL AND the row."""
    lines, bad = text.split("\n"), []
    comment = lambda l: l.split("#", 1)[1] if "#" in l else ""
    # contiguous comment blocks: (first, last, text)
    blocks, k = [], 0
    while k < len(lines):
        if lines[k].lstrip().startswith("#"):
            j = k
            while j + 1 < len(lines) and lines[j + 1].lstrip().startswith("#"): j += 1
            blocks.append((k, j, "\n".join(lines[k:j + 1]))); k = j + 1
        else:
            k += 1
    for k, line in enumerate(lines):
        code = line.split("#", 1)[0]
        if not re.search(r"\bRUN_SERIAL\s+(TRUE|ON|1|YES)\b", code): continue
        row = None          # the row this setting belongs to: the nearest set_tests_properties(<name>
        for j in range(k, max(-1, k - 12), -1):
            m = re.search(r"set_tests_properties\(\s*([\w.\-]+)", lines[j])
            if m: row = m.group(1); break
        if row in gpu_rows: continue
        reasoned = False
        if row:
            rx = re.compile(r"\b" + re.escape(row) + r"\b")
            first = next((j for j in range(len(lines)) if rx.search(lines[j].split("#", 1)[0])), k)
            start = first
            while start > 0 and lines[start - 1].lstrip().startswith("#"): start -= 1
            reasoned = any("RUN_SERIAL" in comment(l) for l in lines[start:k + 1])
            reasoned = reasoned or any("RUN_SERIAL" in t and rx.search(t) for _, _, t in blocks)
        if not reasoned:
            bad.append("%s:%d (%s)" % (name, k + 1, row))
    return bad


def r5_bad(inv, rule_dirs, api_mods, tracked, script_modules, harness_mods):
    bad = []
    for n, t in sorted(inv.items()):
        if t["kind"] == "compiled": continue       # its own sources select it (the build graph)
        scripts = ({t["script"]} if t["script"] else set()) | set(t.get("arms", {}).values())
        mods = set(harness_mods.get(n, ()))
        for s_ in scripts: mods |= script_modules(s_)
        if t["kind"] == "app":
            ok = bool(mods & api_mods) or t["dir"] in rule_dirs
        else:
            ok = any(os.path.normpath(f) in tracked for f in t["argv_files"] | scripts) or t["dir"] in rule_dirs
        if not ok: bad.append(n)
    return bad


def _list(v):
    return [v] if isinstance(v, str) else list(v or [])


def r6_bad(tests):
    """[`row (DEPENDS parent)`] for every row that DEPENDS on a registered row whose FIXTURES_SETUP it does not require.
    `tests`: ctest's json-v1 `tests` list."""
    props = {t["name"]: {p["name"]: p["value"] for p in t.get("properties", [])} for t in tests}
    bad = []
    for n, P in sorted(props.items()):
        req, cleans = set(_list(P.get("FIXTURES_REQUIRED"))), set(_list(P.get("FIXTURES_CLEANUP")))
        for d in _list(P.get("DEPENDS")):
            if d in props and cleans & (set(_list(props[d].get("FIXTURES_SETUP"))) | set(_list(props[d].get("FIXTURES_REQUIRED")))):
                continue   # ctest's own order for a cleanup row: after every row of the fixture it cleans
            if d in props and not (set(_list(props[d].get("FIXTURES_SETUP"))) & req):
                bad.append("%s (DEPENDS %s)" % (n, d))
    return bad


FRAMES_PROPERTY = "JAHSHAKA_TEST_FRAMES"


def _props(t):
    return {p["name"]: p["value"] for p in t.get("properties", [])}


def r7_bad(tests, pending):
    """(new, stale): `new` = GPU rows (jah_gpu_row's and jah_gpu_exclusive_test's: JAH_CLASS set, not a pool) without the
    FRAMES property that frames_pending.txt does not name; `stale` = listed rows that state FRAMES now or are not
    registered."""
    gpu = {t["name"]: _props(t) for t in tests
           if _props(t).get("JAH_CLASS") and not t["name"].startswith("pool.")}
    lacking = {n for n, P in gpu.items() if FRAMES_PROPERTY not in P}
    names = {t["name"] for t in tests}
    new = sorted(lacking - set(pending))
    stale = sorted(n for n in pending if n not in lacking or n not in names)
    return new, stale


def r7_grown(pending, base_pending):
    """THE RATCHET NEVER LOOSENS (fix round item 6): the names frames_pending.txt lists that its copy at the merge-base
    with main does not — a row added to the list is a NEW row without FRAMES (red), whatever the list says. `base_pending`
    None = no copy at the merge-base (the lane that writes the list): nothing to compare."""
    return [] if base_pending is None else sorted(set(pending) - set(base_pending))


def _base_pending(source, name="frames_pending.txt"):
    """tests/hygiene/<name> at `git merge-base HEAD ogre` (main; None when there is no merge-base or no copy)."""
    mb = subprocess.run(["git", "merge-base", "HEAD", "ogre"], cwd=source, capture_output=True, text=True).stdout.strip()
    if not mb:
        return None, None
    p = subprocess.run(["git", "show", f"{mb}:tests/hygiene/{name}"], cwd=source, capture_output=True,
                       text=True)
    if p.returncode != 0:
        return mb, None
    return mb, [x for x in (l.split("#", 1)[0].strip() for l in p.stdout.splitlines()) if x]


R10_HELPER = os.path.join("tests", "support", "enginetesthelpers.h")
R10_EXTS = (".cpp", ".cc", ".cxx", ".h", ".hpp")
_R10_BLANK = re.compile(r'R"([^(\s]*)\((?:.|\n)*?\)\1"|//[^\n]*|/\*(?:.|\n)*?\*/|"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\'')
_R10_TYPE = re.compile(r"(?<![\w])EngineConfig\b")
_R10_TEMP = re.compile(r"\s*[({]")
_R10_VAR = re.compile(r"\s*\w+\s*(;|\{|\[|,|=\s*\{)")
_R10_NEW = re.compile(r"\bnew\s+(?:\w+::)*$")
_R10_FIELD = re.compile(r"(?:\.|->)\s*(pluginDir|hlmsMediaDir|shaderCacheDir|asyncShaderThreads|optimizeShadowMeshes|logSink|"
                        r"headless|logFile|vr\s*\.\s*enabled)\s*=(?!=)")


def _r10_blank(text):
    """The source with every comment and string literal (raw strings too) blanked, newlines kept (line numbers hold)."""
    return _R10_BLANK.sub(lambda m: re.sub(r"[^\n]", " ", m.group(0)), text)


def r10_bad(files):
    """[file:line] of every EngineConfig built outside the helper. `files`: {relative path: text}."""
    bad = []
    for name, text in sorted(files.items()):
        if os.path.normpath(name) == R10_HELPER or not name.endswith(R10_EXTS):
            continue
        code = _r10_blank(text)
        hits = set()
        for m in _R10_TYPE.finditer(code):
            rest = code[m.end():m.end() + 200]
            if _R10_TEMP.match(rest) or _R10_VAR.match(rest) or _R10_NEW.search(code[max(0, m.start() - 40):m.start()]):
                hits.add(code.count("\n", 0, m.start()) + 1)
        for m in _R10_FIELD.finditer(code):
            hits.add(code.count("\n", 0, m.start()) + 1)
        bad += ["%s:%d" % (name, n) for n in sorted(hits)]
    return bad


def r10_files(source):
    """{path relative to the source: text} of every C++ source under tests/."""
    out = {}
    for root, _dirs, names in os.walk(os.path.join(source, "tests")):
        for n in names:
            if n.endswith(R10_EXTS):
                p = os.path.join(root, n)
                out[os.path.relpath(p, source)] = open(p, errors="replace").read()
    return out


ROOT_VARS = ("JAHSHAKA_DATA_ROOT", "HOME")
KEEPS_HOME = "JAHSHAKA_TEST_KEEPS_HOME"


FRESH_HOME = os.path.join(os.path.dirname(os.path.abspath(__file__)), os.pardir, "support", "fresh_home.sh")
_FH_FLAGS = None


def fresh_home_flags(text=None):
    """{flag: words it takes, itself included} - READ FROM tests/support/fresh_home.sh's own option loop (the arms of
    its `case "$1" in`: `--x) ...; shift N`), never a copy of it here (URGENT #149: --seed came in with #139 and this
    parser, not knowing it took a word, read `--seed` as the <home> - R12 red on the row #139 had just wiped right)."""
    global _FH_FLAGS
    if text is None and _FH_FLAGS is not None:
        return _FH_FLAGS
    src = text if text is not None else open(FRESH_HOME).read()
    loop = re.search(r'while \[ \$# -gt 0 \]; do\s*case "\$1" in(.*?)\n\s*esac\s*\n\s*done', src, re.S)
    out = {}
    for m in re.finditer(r'^\s*(--[a-z][a-z-]*)\)(.*?)(?=^\s*--[a-z-]*\)|^\s*\*\)|\Z)', loop.group(1) if loop else "",
                         re.S | re.M):
        n = re.search(r'\bshift(?:[ \t]+(\d+))?', m.group(2))
        out[m.group(1)] = int(n.group(1)) if n and n.group(1) else 1
    if text is None:
        _FH_FLAGS = out
    return out


def _fresh_home_wipes(cmd):
    """The paths a fresh_home.sh command wipes (its <home> and every --reset dir), or None when the command does not run
    fresh_home.sh. The script may sit behind a launcher (scripts/gpu-exclusive.sh, `sh`): its own arguments start after
    it and end at `--`. Its flags and the words each takes are the script's own (fresh_home_flags)."""
    at = next((i for i, c in enumerate(cmd) if os.path.basename(c) == "fresh_home.sh"), None)
    if at is None:
        return None
    flags = fresh_home_flags()
    out, args, i = [], cmd[at + 1:], 0
    while i < len(args) and args[i] != "--":
        a = args[i]
        if a in flags and a != "--reset":
            i += flags[a]
        elif a == "--reset":
            if i + 1 < len(args):
                out.append(args[i + 1])
            i += 2
        else:
            out.append(a)                                # <home>: the first positional; nothing after it is a flag
            break
    return out


def _under(path, top):
    path, top = os.path.realpath(path), os.path.realpath(top)
    return path == top or path.startswith(top.rstrip("/") + "/")


def r12_bad(tests, build):
    """[`row (VAR=root)`] for every row whose ENVIRONMENT points JAHSHAKA_DATA_ROOT or HOME under `build` without a wipe
    of that root it declares (its own fresh_home.sh command, a required fresh_home.sh fixture) or a stated keep
    (JAHSHAKA_TEST_KEEPS_HOME with a reason). `tests`: ctest's json-v1 `tests` list. Paths are compared real (the tree
    may be configured through the ~/Developer symlink: SYMLINK-ROOT-2)."""
    setups = {}
    for t in tests:
        w = _fresh_home_wipes(t.get("command") or [])
        for f in _list(_props(t).get("FIXTURES_SETUP")):
            if w:
                setups.setdefault(f, []).extend(w)
    bad = []
    for t in sorted(tests, key=lambda x: x["name"]):
        P = _props(t)
        roots = []
        for e in _list(P.get("ENVIRONMENT")):
            k, _, v = e.partition("=")
            if k in ROOT_VARS and v and _under(v, build):
                roots.append((k, v))
        if not roots or str(P.get(KEEPS_HOME, "")).strip():
            continue
        wipes = list(_fresh_home_wipes(t.get("command") or []) or [])
        for f in _list(P.get("FIXTURES_REQUIRED")):
            wipes += setups.get(f, [])
        for k, v in roots:
            if not any(_under(v, w) for w in wipes):
                bad.append("%s (%s=%s)" % (t["name"], k, os.path.relpath(os.path.realpath(v), os.path.realpath(build))))
    return bad


COLD_BY_SUBJECT = "JAHSHAKA_COLD_BY_SUBJECT"


def _fresh_home_warm(cmd):
    """The homes a fresh_home.sh command seeds WARM (its <home> and every --reset dir, when it carries --warm), or []."""
    at = next((i for i, c in enumerate(cmd) if os.path.basename(c) == "fresh_home.sh"), None)
    if at is None:
        return []
    args = cmd[at + 1:]
    args = args[:args.index("--")] if "--" in args else args
    return list(_fresh_home_wipes(cmd) or []) if "--warm" in args else []


def _app_boot(cmd):
    """True when a command boots the app: an element that IS the Jahshaka binary (a launcher or a script may sit in
    front of it, its path an argument)."""
    return any(os.path.basename(c) == "Jahshaka" for c in cmd)


def r13_bad(tests):
    """[`row (VAR=root)`] for every app row carrying its own data root (`--data-root` in its command, JAHSHAKA_DATA_ROOT
    or HOME in its ENVIRONMENT) that boots it cold: no fresh_home.sh --warm of a home holding it, in the row or in a
    fixture it requires, and no JAHSHAKA_COLD_BY_SUBJECT TRUE. `tests`: ctest's json-v1 `tests` list. A relative root
    is the row's WORKING_DIRECTORY's."""
    warm = {}
    for t in tests:
        w = _fresh_home_warm(t.get("command") or [])
        for f in _list(_props(t).get("FIXTURES_SETUP")):
            if w:
                warm.setdefault(f, []).extend(w)
    bad = []
    for t in sorted(tests, key=lambda x: x["name"]):
        cmd = t.get("command") or []
        P = _props(t)
        if not _app_boot(cmd) or str(P.get(COLD_BY_SUBJECT, "")).strip().upper() in ("TRUE", "ON", "1", "YES"):
            continue
        # A HEADLESS APP ROW (TEST-STREAMLINE-1 1b): `--headless` / `--dump-api-docs` is the NULL render system - no shader
        # cache, nothing to boot warm; visible on its command, or stated JAHSHAKA_HEADLESS TRUE where a script runs the app
        # (THE HEADLESS HOST, TEST-STREAMLINE-1 3a: `--headless --render-offscreen` boots VULKAN - a shader cache, warm or
        # cold - so it is no headless row here)
        if (any(c in ("--headless", "--dump-api-docs") for c in cmd) and "--render-offscreen" not in cmd) or \
                str(P.get("JAHSHAKA_HEADLESS", "")).strip().upper() in ("TRUE", "ON", "1", "YES"):
            continue
        wd = P.get("WORKING_DIRECTORY") or "/"
        roots = []
        for e in _list(P.get("ENVIRONMENT")):
            k, _, v = e.partition("=")
            if k in ROOT_VARS and v:
                roots.append((k, v))
        for i, c in enumerate(cmd):
            if c == "--data-root" and i + 1 < len(cmd):
                roots.append(("--data-root", cmd[i + 1]))
            elif c.startswith("--data-root="):
                roots.append(("--data-root", c.partition("=")[2]))
        if not roots:
            continue
        homes = list(_fresh_home_warm(cmd))
        for f in _list(P.get("FIXTURES_REQUIRED")):
            homes += warm.get(f, [])
        for k, v in roots:
            if not any(_under(os.path.join(wd, v), os.path.join(wd, h)) for h in homes):
                bad.append("%s (%s=%s)" % (t["name"], k, v))
    return bad


def _fresh_home_args(cmd):
    """fresh_home.sh's own arguments in a command (behind any launcher; up to `--`), or None without it."""
    at = next((i for i, c in enumerate(cmd) if os.path.basename(c) == "fresh_home.sh"), None)
    if at is None:
        return None
    args = cmd[at + 1:]
    return args[:args.index("--")] if "--" in args else args


def _home_and_key(args):
    """(<home>, --cache key) of fresh_home.sh's arguments: the first positional, the key '' when none."""
    key, i = "", 0
    while i < len(args):
        if args[i] == "--cache" and i + 1 < len(args):
            key, i = args[i + 1], i + 2
        elif args[i] in ("--rm", "--mkdir", "--reset"):
            i += 2
        elif args[i].startswith("--"):
            i += 1
        else:
            return args[i], key
    return None, key


SEED_CLASSES = ("app", "selftest", "vr")


def r15_bad(tests):
    """(bad, own): `bad` = every GPU row booting the app's EngineHost (JAH_CLASS app / selftest / vr) with no
    JAHSHAKA_SHADER_SEED entry in its ENVIRONMENT or ENVIRONMENT_MODIFICATION (the tree's shipped seed served to its cold
    home); `own` = `row (entry)` for each that states one other than none (a seed row). `tests`: ctest's json-v1 list."""
    bad, own = [], []
    for t in sorted(tests, key=lambda x: x["name"]):
        p = _props(t)
        if p.get("JAH_CLASS") not in SEED_CLASSES:
            continue
        seeds = [e for e in _list(p.get("ENVIRONMENT")) + _list(p.get("ENVIRONMENT_MODIFICATION"))
                 if e.startswith("JAHSHAKA_SHADER_SEED=")]
        if not seeds:
            bad.append(t["name"])
        elif seeds[-1] not in ("JAHSHAKA_SHADER_SEED=set:none", "JAHSHAKA_SHADER_SEED=none"):
            own.append("%s (%s)" % (t["name"], seeds[-1]))
    return bad, own


WIDTH2_LIST = os.path.join("tests", "support", "card-width-2-rows.txt")
HALF_CARD = 4                          # tests/cmake/vram_rows.cmake: JAH_CARD_SLOTS 8 / 2
_ROW_NAME = re.compile(r"[A-Za-z0-9_.\-]+")


def width2_rows(text):
    """THE LIST's ONE PARSE RULE (tests/cmake/vram_rows.cmake's file(STRINGS) + TRANSFORM STRIP + FILTER, the lead's
    lib/sprint.py width2): a line stripped of its surrounding whitespace is a row unless it is empty or starts with '#'
    (CMake's file(STRINGS) drops the CR of a CRLF line; so does this)."""
    return [l.strip() for l in text.replace("\r", "").split("\n") if l.strip() and not l.strip().startswith("#")]


def _vram_slots(p):
    for g in p.get("RESOURCE_GROUPS") or []:
        for r in g.get("requirements", []) if isinstance(g, dict) else []:
            if r.get(".type") == "vram":
                return r.get("slots")
    return None


def r18_bad(listed, tests):
    """R18: [`row (why)`] - a listed name that is no row name, listed twice, unregistered, a `measure` row or not at
    HALF_CARD slots; and a registered row at HALF_CARD slots the list does not name. `tests`: ctest's json-v1 list."""
    by = {t["name"]: _props(t) for t in tests}
    bad, seen = [], set()
    for n in listed:
        if not _ROW_NAME.fullmatch(n):
            bad.append("%r (not a row name)" % n)
        elif n in seen:
            bad.append("%s (listed twice)" % n)
        elif n not in by:
            bad.append("%s (no such row registered)" % n)
        elif MEASURE in _list(by[n].get("LABELS")):
            bad.append("%s (a measure row: it holds the whole card)" % n)
        elif _vram_slots(by[n]) != HALF_CARD:
            bad.append("%s (vram:%s, not half the card: the registration did not read it)" % (n, _vram_slots(by[n])))
        seen.add(n)
    bad += ["%s (vram:%d, not in the list)" % (n, HALF_CARD) for n, p in sorted(by.items())
            if _vram_slots(p) == HALF_CARD and n not in seen]
    return bad


SHELLS_POSIX = ("sh", "dash")
_BASH_SHEBANG = re.compile(r"^#!\s*(?:\S*/)?(?:env\s+)?bash\b")


def _bash_script(path, first_line=None):
    """Is `path` a script whose shebang is bash? (`first_line`: the suites' synthetic input.)"""
    if first_line is None:
        try:
            with open(path, errors="replace") as f:
                first_line = f.readline()
        except OSError:
            return False
    return bool(_BASH_SHEBANG.match(first_line))


R20_STREAMING = re.compile(r"setFramePace\s*\(\s*(?:[\w:]*::)?FramePace::Streaming\s*\)")
R20_GUARD = "tests/support/enginetesthelpers.h"


def r20_bad(files):
    """R20: [path:line] of every setFramePace(FramePace::Streaming) in a test's CODE outside the guard's own header.
    `files`: {relative path: text}."""
    return ["%s:%d" % (f, t[:m.start()].count("\n") + 1) for f, t in sorted(files.items()) if f != R20_GUARD
            for m in R20_STREAMING.finditer(_r10_blank(t))]


def r19_bad(tests, first_line=None):
    """R19: [`row (script)`] - a row whose argv hands a bash-shebang script to sh / dash, anywhere in it (a `-c` string is
    no script). `first_line` (the suites'): {path: its first line} instead of the files."""
    bad = []
    for t in tests:
        cmd = [str(c) for c in t.get("command") or []]
        for i, c in enumerate(cmd[:-1]):
            if os.path.basename(c) in SHELLS_POSIX and not cmd[i + 1].startswith("-"):
                nxt = cmd[i + 1]
                if _bash_script(nxt, None if first_line is None else first_line.get(nxt, "")):
                    bad.append("%s (%s)" % (t["name"], nxt))
                    break
    return sorted(bad)


ROUTES_PENDING = os.path.join("tests", "hygiene", "routes_pending.txt")
ROUTE_WORDS = {"gather", "integrate", "reflection", "field", "cards", "store", "paused", "none"}
_ROUTES_CALL = re.compile(r"\b(declareRoutes|requireRoutes)\s*\(")
# THE LAB's DECLARATION (PHOTON-7-9A): a jahlab row's script writes a lab `routes <words>` line (the lab judges it against
# the frame's published record, src/lab/labsession.cpp judgeDeclaredRoutes) - at a line's start, after a quote or a
# whitespace, or after a written `\n` (a printf's line); its words from the routes' set
_ROUTE_ALT = "|".join(sorted(ROUTE_WORDS))
_LAB_ROUTES = re.compile(r"(?:^|[\s'\"]|\\n)routes\s+(?:%s)(?:[ \t]+(?:%s))*" % ((_ROUTE_ALT,) * 2), re.MULTILINE)
# THE ENGINE SCRIPT's DECLARATION (SCRIPT-IN-ENGINE-1, the final read's F2): a jahengine row's script calls
# engine.view.declareRoutes( - the ONE native command that asserts (judged by every frame the host draws, as requireRoutes;
# a pending one fails the verdict) - in its code, never a comment or a string. engine.view.routes( is a plain reader and
# declares nothing: a call that only reads or prints the route asserts nothing
_SCRIPT_ROUTES = re.compile(r"\bengine\.view\.declareRoutes\s*\(")


def _sh_blank(text):
    """A shell script's text with its comment lines (first non-blank character `#`) blanked."""
    return "\n".join("" if line.lstrip().startswith("#") else line for line in text.splitlines())


def routes_pending(text):
    """{row: [its views' declarations, each a set of route words]} of routes_pending.txt's text (`;` between views, a
    view's trailing `(name)` dropped, `#` to the end of a line a comment)."""
    out = {}
    for line in text.splitlines():
        line = line.split("#", 1)[0].strip()
        if not line:
            continue
        name, _, rest = line.partition(" ")
        out[name] = [set(re.sub(r"\([^)]*\)", " ", v).split()) for v in rest.split(";")]
    return out


def r16_fixture_sources(source):
    """{executable: [its C++ sources]} of every add_executable (and jahshaka_rt_reflect_test) under tests/."""
    out = {}
    for root, _dirs, names in os.walk(os.path.join(source, "tests")):
        if "CMakeLists.txt" not in names:
            continue
        txt = open(os.path.join(root, "CMakeLists.txt"), errors="replace").read()
        for m in re.finditer(r"add_executable\(\s*(\S+)\s+([^)]*)\)", txt):
            out[m.group(1)] = [os.path.join(root, w) for w in m.group(2).split() if w.endswith((".cpp", ".cc", ".cxx"))]
        for m in re.finditer(r"jahshaka_rt_reflect_test\(\s*(\S+)\s*\)", txt):
            out[m.group(1)] = [os.path.join(root, "test_rt_reflect.cpp")]
    return out


def r16_declares(sources):
    """declares(test) -> True when the row's fixture calls declareRoutes / requireRoutes outside a comment or string, or -
    a jahlab row - when a shell script its command names holds a lab `routes <words>` line outside a comment (the lab's
    declaration, PHOTON-7-9A), or - a jahengine row - when the .js script its command names calls
    engine.view.declareRoutes( outside a comment or string (SCRIPT-IN-ENGINE-1); False otherwise."""
    memo = {}

    def declares(t):
        cmd = [str(w) for w in t.get("command") or []]
        if any(os.path.basename(w) == "jahengine" for w in cmd):
            return any(_SCRIPT_ROUTES.search(_r10_blank(open(w, errors="replace").read()))
                       for w in cmd if w.endswith(".js") and os.path.isfile(w))
        if any(os.path.basename(w) == "jahlab" for w in cmd):
            return any(_LAB_ROUTES.search(_sh_blank(open(w, errors="replace").read()))
                       for w in cmd if w.endswith(".sh") and os.path.isfile(w))
        words = [os.path.basename(w) for w in cmd]
        exe = next((w for w in words if w in sources), None)
        if exe is None:
            return False
        if exe not in memo:
            memo[exe] = any(_ROUTES_CALL.search(_r10_blank(open(f, errors="replace").read()))
                            for f in sources[exe] if os.path.isfile(f))
        return memo[exe]
    return declares


def r16_bad(tests, declares, pending):
    """(new, stale, malformed): `new` = gi.* / rtreflect.* engine rows whose fixture declares no route and that
    routes_pending.txt does not list; `stale` = listed rows that declare now or are not registered; `malformed` = listed
    rows with a word outside ROUTE_WORDS or a view naming neither gather, integrate nor none."""
    rows = {t["name"]: t for t in tests if t["name"].startswith(("gi.", "rtreflect.")) and _props(t).get("JAH_CLASS") == "engine"}
    undeclared = {n for n, t in rows.items() if not declares(t)}
    new = sorted(undeclared - set(pending))
    stale = sorted(n for n in pending if n not in undeclared)
    malformed = sorted(n for n, views in pending.items()
                       if any(not v or v - ROUTE_WORDS or not v & {"gather", "integrate", "none"} for v in views))
    return new, stale, malformed


_INTEGRATE_CALL = re.compile(r"\.integrate\s*\(\s*\)")
# a rays-off switch: setRayTracing with any argument but a literal `true` or RayTracingMode::On / Auto (false, or a
# variable an arm sets - the cascades' rays loop, setRayTracing(raysOn != 0)), or the scene's RayTracingMode::Off
_RAYS_OFF = re.compile(r"\bsetRayTracing\s*\(\s*(?!true\s*\)|RayTracingMode::(?:On|Auto)\b)[^)\s]|\bRayTracingMode::Off\b")


def r16b_texts(sources):
    """{executable: its C++ sources' code, comments and strings blanked} for R16b (r16_fixture_sources' map)."""
    return {exe: "\n".join(_r10_blank(open(f, errors="replace").read()) for f in files if os.path.isfile(f))
            for exe, files in sources.items()}


def r16b_bad(tests, texts, pending):
    """[`row (where)`] of every gi.* / rtreflect.* engine row that declares `integrate` - in its binary's code
    (Routes().integrate()) or in routes_pending.txt - while that binary never turns the rays off (setRayTracing(false) /
    RayTracingMode::Off in its code): the integrate runs only where a scene does not trace. `texts`: r16b_texts."""
    bad = []
    for t in sorted(tests, key=lambda x: x["name"]):
        n = t["name"]
        if not n.startswith(("gi.", "rtreflect.")) or _props(t).get("JAH_CLASS") != "engine":
            continue
        exe = next((w for w in (os.path.basename(str(x)) for x in t.get("command") or []) if w in texts), None)
        if exe is None or _RAYS_OFF.search(texts[exe]):
            continue
        if _INTEGRATE_CALL.search(texts[exe]):
            bad.append("%s (%s declares integrate in code)" % (n, exe))
        elif any("integrate" in v for v in pending.get(n, [])):
            bad.append("%s (listed integrate)" % n)
    return bad


def r14_bad(tests):
    """[`row (why)`] for every consumer of a WARM fixture (its setup: fresh_home.sh --setup --warm <home>) whose command is
    not fresh_home.sh --promote of that home with the same --cache key. `tests`: ctest's json-v1 `tests` list."""
    warm = {}
    for t in tests:
        a = _fresh_home_args(t.get("command") or [])
        if a is not None and "--setup" in a and "--warm" in a:
            for f in _list(_props(t).get("FIXTURES_SETUP")):
                warm[f] = _home_and_key(a)
    bad = []
    for t in sorted(tests, key=lambda x: x["name"]):
        for f in _list(_props(t).get("FIXTURES_REQUIRED")):
            if f not in warm:
                continue
            home, key = warm[f]
            a = _fresh_home_args(t.get("command") or [])
            if a is None or "--promote" not in a:
                bad.append("%s (WARM fixture %s: not wrapped in fresh_home.sh --promote)" % (t["name"], f))
                continue
            h, k = _home_and_key(a)
            if h is None or os.path.realpath(h) != os.path.realpath(home) or k != key:
                bad.append("%s (WARM fixture %s: promotes %s%s, the fixture seeds %s%s)"
                           % (t["name"], f, h, " --cache " + k if k else "", home, " --cache " + key if key else ""))
    return bad


LONG = "long"
SANITIZER_ENV = ("ASAN_OPTIONS=", "LSAN_OPTIONS=", "UBSAN_OPTIONS=", "TSAN_OPTIONS=")


def target_sources(build):
    """{target: {source file}} from the build's compile_commands.json (an object's output path names its target's
    CMakeFiles/<target>.dir), or None when the build exports none."""
    try:
        cc = json.load(open(os.path.join(build, "compile_commands.json")))
    except (OSError, ValueError):
        return None
    out = {}
    for e in cc:
        m = re.search(r"CMakeFiles/([^/\s]+)\.dir/", e.get("output") or e.get("command") or "")
        if m:
            out.setdefault(m.group(1), set()).add(os.path.normpath(os.path.join(e.get("directory", ""), e["file"])))
    return out


def _binary_of(row, cmd):
    """The executable a row runs: the last argument that is a path to a file named like a target (no `=`, not the row's
    own home, which fresh_home.sh names after the row, not a script it hands a host: .sh, .py, and the .js an engine
    script row hands jahengine - SCRIPT-IN-ENGINE-1 2f, the first script twin, atom.component_asan)."""
    c = [a for a in cmd if "=" not in a and "/" in a and os.path.basename(a) != row and not a.endswith((".sh", ".py", ".js"))]
    return os.path.basename(c[-1]) if c else None


def _unguarded(cmd):
    """A row's argv without the on-demand guard `sh <...>/tests/support/on_demand.sh <build> <target>` before its binary."""
    i = next((k for k, a in enumerate(cmd) if a.endswith("/tests/support/on_demand.sh")), None)
    if i is None:
        return list(cmd)
    return list(cmd[:i - 1 if i and os.path.basename(cmd[i - 1]) == "sh" else i]) + list(cmd[i + 3:])   # (ctest lists /usr/bin/sh)


def r17_bad(tests, sources=None):
    """R17 (TEST-STREAMLINE-1 5b): [`row (why)`] for every row labelled `long` (FAST drops it; the feature end, when reached,
    and LONG run it) that is not the sanitizer TWIN of a guard every pass runs - its name <plain>_asan; <plain> registered and
    neither `long` nor `measure`; the same argv but the binary's `_asan`; the same environment but the sanitizer's options;
    the same frames; and (item 5, the 4-5 audit's residue) its binary BUILT FROM THE SAME SOURCES as the plain row's
    (`sources`: target_sources of the build - a twin target that compiles another file set carries other laws). Then the
    twin's laws are the plain row's and a pass that skips it loses no law."""
    by = {t["name"]: t for t in tests}
    bad = []
    for t in sorted(tests, key=lambda x: x["name"]):
        P = _props(t)
        if LONG not in _list(P.get("LABELS")):
            continue
        n = t["name"]
        if not n.endswith("_asan"):
            bad.append("%s (not a sanitizer twin: no _asan name)" % n)
            continue
        plain = by.get(n[:-len("_asan")])
        if plain is None:
            bad.append("%s (its plain twin %s is not registered)" % (n, n[:-len("_asan")]))
            continue
        Q = _props(plain)
        if {LONG, MEASURE} & set(_list(Q.get("LABELS"))):
            bad.append("%s (its plain twin %s does not run in every pass)" % (n, plain["name"]))
            continue
        # its own home is named by the row (homes/<row>: fresh_home.sh's per-row cache), its binary <exe>_asan; the on-demand
        # guard before its binary (`sh on_demand.sh <build> <target>`: ENGINE-HEADERS-1 stage 0) is how it is built, not a law
        strip = lambda a: (lambda a: a[:-len("_asan")] if a.endswith("_asan") else a)(a.replace(n, plain["name"]))
        if [strip(a) for a in _unguarded(t.get("command") or [])] != list(plain.get("command") or []):
            bad.append("%s (another argv than %s's)" % (n, plain["name"]))
        env = lambda X: sorted(e for e in _list(X.get("ENVIRONMENT")) if not e.startswith(SANITIZER_ENV))
        if env(P) != env(Q):
            bad.append("%s (another environment than %s's, the sanitizer's options apart)" % (n, plain["name"]))
        if P.get(FRAMES_PROPERTY) != Q.get(FRAMES_PROPERTY):
            bad.append("%s (other frames than %s's)" % (n, plain["name"]))
        if sources is not None:
            tb, pb = _binary_of(n, t.get("command") or []), _binary_of(plain["name"], plain.get("command") or [])
            ts, ps = sources.get(tb or ""), sources.get(pb or "")
            if not ts or not ps:
                bad.append("%s (its binary's sources unread: %s / %s not in compile_commands.json)" % (n, tb, pb))
            elif ts != ps:
                bad.append("%s (%s is built from other sources than %s: %s)" % (
                    n, tb, pb, sorted(os.path.basename(f) for f in ts ^ ps)[:4]))
    return bad


def the_rules_catch():
    """Each rule, fed one violation and its correction: a lint that cannot fail guards nothing."""
    print("the rules catch (synthetic inputs):")
    row = lambda cmd, **k: dict(dict(cmd=cmd, labels=set(), env=[], fixture_setup=False, kind="app",
                                     script=None, arms={}, argv_files=set(), dir="nowhere"), **k)
    check(r1_bad({"x.timing": row(["/b/x"])}) == ["x.timing"]
          and r1_bad({"x.timing": row(["/s/scripts/gpu-exclusive.sh", "/b/x"])}) == ["x.timing"]
          and not r1_bad({"x.timing": row(["/s/scripts/gpu-exclusive.sh", "/b/x"], labels={"measure"})})
          and r1_bad({"y": row(["/b/y"], env=["JAHSHAKA_TIMING_BARS=1"])}) == ["y"]
          and not r1_bad({"y.timing.fresh_home": row(["/b/y"], fixture_setup=True)}),
          "R1 flags a measuring row outside the lock or unlabelled, not a labelled one inside it or a fixture's setup")
    check(r2_bad({"m": row([], labels={"engine"})}, set()) == ["m"] and not r2_bad({"m": row([], labels={"engine"})}, {"m"})
          and not r2_bad({"q": row([], labels={"measure"})}, set()),
          "R2 flags an unpriced guard, never a measure row")
    check(r8_bad({"a": 60.0, "b": 60.01, "p::arm": 61.0}) == [("b", 60.01), ("p::arm", 61.0)] and not r8_bad({"a": 59.9}),
          "R8 flags every priced row or arm over 60 s, never one at 60 s")
    check(r9_bad({"s": row([], labels={"ship"}), "g": row([])}, set()) == ["s"]
          and not r9_bad({"s": row([], labels={"ship", "measure"})}, {"s"}),
          "R9 flags an unpriced ship row (a measure row of the set too), never an unpriced row outside the set")
    t18 = lambda n, slots, labels=(): {"name": n, "properties": [
        {"name": "LABELS", "value": list(labels)},
        {"name": "RESOURCE_GROUPS", "value": [{"requirements": [{".type": "vram", "slots": slots}]}]}]}
    ok18 = [t18("g.half", 4), t18("g.whole", 8)]
    check(width2_rows("# c\n\n g.half \r\n  # an indented comment\n") == ["g.half"]
          and not r18_bad(["g.half"], ok18)
          and r18_bad(["g.half", "g.gone"], ok18) == ["g.gone (no such row registered)"]
          and r18_bad(["g.half", "g.whole"], ok18) == ["g.whole (vram:8, not half the card: the registration did not read it)"]
          and r18_bad([], ok18) == ["g.half (vram:4, not in the list)"]
          and r18_bad(["g.half", "g.half"], ok18) == ["g.half (listed twice)"]
          and r18_bad(["g.half", "a b"], ok18) == ["'a b' (not a row name)"]
          and r18_bad(["g.m"], [t18("g.m", 4, ["measure"])]) == ["g.m (a measure row: it holds the whole card)"],
          "R18 reads the width-2 list by its one rule (an indented comment no row, an indented name a row) and flags a "
          "name that is no row, twice, unregistered, measure or not at half the card, and a half-card row not listed")
    fl = {"/s/b.sh": "#!/bin/bash\n", "/s/e.sh": "#!/usr/bin/env bash\n", "/s/p.sh": "#!/bin/sh\n", "/s/n.sh": ""}
    t19 = lambda n, *cmd: {"name": n, "command": list(cmd)}
    check(r19_bad([t19("a", "/usr/bin/sh", "/s/b.sh", "x"), t19("e", "sh", "/s/e.sh"),
                   t19("w", "sh", "/s/support/fresh_home.sh", "/h", "--", "dash", "/s/b.sh")], fl)
          == ["a (/s/b.sh)", "e (/s/e.sh)", "w (/s/b.sh)"]
          and not r19_bad([t19("ok", "bash", "/s/b.sh"), t19("p", "sh", "/s/p.sh"), t19("c", "sh", "-c", "/s/b.sh"),
                           t19("n", "sh", "/s/n.sh"), t19("x", "/s/b.sh")], fl),
          "R19 flags a bash-shebang script handed to sh or dash (at any place in the argv), never one under bash, a POSIX "
          "script under sh, a -c string or a script run by its own shebang")
    check(r20_bad({"tests/a.cpp": "x;\n    e->setFramePace(FramePace::Streaming);\n",
                   "tests/b.cpp": "// e->setFramePace(FramePace::Streaming);\nconst enginetest::StreamingPace s(e);\n"
                                  "e->setFramePace(FramePace::Complete);\n",
                   R20_GUARD: "engine->setFramePace(FramePace::Streaming);\n"}) == ["tests/a.cpp:2"],
          "R20 flags a test's setFramePace(FramePace::Streaming) in code, never one in a comment, the guard, a Complete "
          "or the guard's own header")
    bare = 'add_test(NAME a.b COMMAND x)\nset_tests_properties(a.b PROPERTIES\n    RUN_SERIAL TRUE)'
    other = '# RUN_SERIAL: x.y compiles shaders\nadd_test(NAME x.y COMMAND x)\n' + bare
    check(r4_bad("t", bare, set()) == ["t:3 (a.b)"] and not r4_bad("t", "# RUN_SERIAL: it compiles shaders\n" + bare, set())
          and not r4_bad("t", bare, {"a.b"}) and r4_bad("t", other, set()) == ["t:5 (a.b)"]
          and not r4_bad("t", "# RUN_SERIAL on a.b: it compiles shaders\n\n\n" + bare, set()),
          "R4 flags a RUN_SERIAL with no verdict of ITS OWN (its block's comment, one naming it, or the lock clears it; "
          "another row's reason does not)")
    check(r5_bad({"h": row(["/b/h"])}, set(), {"avatar"}, set(), lambda s: set(), {}) == ["h"]
          and not r5_bad({"h": row(["/b/h"])}, set(), {"avatar"}, set(), lambda s: set(), {"h": {"avatar"}}),
          "R5 flags an app row nothing selects (a harness's own verbs clear it)")
    T = lambda name, **p: {"name": name, "properties": [{"name": k, "value": v} for k, v in p.items()]}
    G = lambda name, **p: dict(T(name, JAH_CLASS="engine", **p), command=["/b/test_x"])
    new, stale = r7_bad([G("a"), G("b", JAHSHAKA_TEST_FRAMES="60"), T("c")], ["a"])
    new2, stale2 = r7_bad([G("a"), G("n")], ["a"])
    new3, stale3 = r7_bad([G("a", JAHSHAKA_TEST_FRAMES="0")], ["a", "gone"])
    X = lambda name, **p: dict(T(name, JAH_CLASS="app", **p), command=["/s/scripts/gpu-exclusive.sh", "--label", name, "--"])
    new4, _ = r7_bad([X("e"), X("f", JAHSHAKA_TEST_FRAMES="10")], [])
    check(new4 == ["e"] and r7_grown(["a", "b"], ["a"]) == ["b"] and not r7_grown(["a"], ["a", "c"])
          and not r7_grown(["a", "b"], None),
          "R7 covers jah_gpu_exclusive_test rows too (a gpu-exclusive.sh row without FRAMES is flagged), and the ratchet "
          "never loosens: a name the merge-base copy does not list is red (a shorter list is fine)")
    kept_, drop_ = trim_lines(["# head", "vr.session", "vr.session_undithered", "distortion.engine",
                               "distortion.engine_two"],
                              [G("vr.session", JAHSHAKA_TEST_FRAMES="90"), G("vr.session_undithered"),
                               G("distortion.engine"), G("distortion.engine_two", JAHSHAKA_TEST_FRAMES="4")])
    check(drop_ == {"vr.session", "distortion.engine_two"}
          and kept_ == ["# head", "vr.session_undithered", "distortion.engine"],
          "R7 the trim reads the DECLARED property by EXACT name: vr.session (declares FRAMES) goes, its prefix-sibling "
          "vr.session_undithered (does not) stays; distortion.engine stays, distortion.engine_two goes (%s)" % sorted(drop_))
    check(not new and not stale and new2 == ["n"] and not stale2 and not new3 and stale3 == ["a", "gone"],
          "R7 flags a GPU row without FRAMES that the ratchet does not list (a NEW row), and a listed row that states "
          "FRAMES or is gone (the ratchet tightens); a CPU row needs none")
    h = "tests/support/enginetesthelpers.h"
    check(r10_bad({"tests/a/x.cpp": "int f() {\n    EngineConfig cfg;\n    cfg.pluginDir = P;\n}"}) == ["tests/a/x.cpp:2", "tests/a/x.cpp:3"]
          and r10_bad({"tests/a/y.cpp": "auto c = jahshaka::engine::EngineConfig{};"}) == ["tests/a/y.cpp:1"]
          and r10_bad({"tests/a/n.cpp": "auto *c = new jahshaka::engine::EngineConfig;"}) == ["tests/a/n.cpp:1"]
          and r10_bad({"tests/a/z.cpp": "auto c = testEngineConfig(\"l\");\nc.headless = true;\nc.vr.enabled = true;"})
          == ["tests/a/z.cpp:2", "tests/a/z.cpp:3"]
          and not r10_bad({h: "EngineConfig cfg;\ncfg.pluginDir = P;"})
          and not r10_bad({"tests/a/w.cpp": "// EngineConfig cfg;\nconst char *s = \"EngineConfig c; c.logFile = x;\";\n"
                                            "EngineConfig testConfig() { return enginetest::testEngineConfig(\"l\"); }\n"
                                            "EngineConfig cfg = config(\"l\");\nconst auto cfg2 = enginetest::testEngineConfig("
                                            "\"l\", enginetest::EngineOverrides().headless());\nbool b = cfg.headless == true;"}),
          "R10 flags an EngineConfig built outside the helper (a default/brace variable, a temporary, a new, a field write), "
          "not the helper itself, a comment, a string, a wrapper of the helper or a read")
    C = lambda name, cmd, **p: dict(T(name, **p), command=cmd)
    fh = "/s/tests/support/fresh_home.sh"
    env = ["HOME=/b/tests/x/h", "JAHSHAKA_DATA_ROOT=/b/tests/x/h/.local/share/Jahshaka"]
    r12 = r12_bad([C("bare", ["/b/bin/Jahshaka"], ENVIRONMENT=env),
                   C("inrow", ["/s/scripts/gpu-exclusive.sh", "--label", "l", "sh", fh, "--warm", "/b/tests/x/h", "--",
                               "/b/bin/Jahshaka"], ENVIRONMENT=env),
                   C("h.setup", ["sh", fh, "--setup", "--warm", "--reset", "/b/tests/x/r", "/b/tests/x/h"],
                     FIXTURES_SETUP=["fx"]),
                   C("fixtured", ["/b/bin/Jahshaka"], ENVIRONMENT=env, FIXTURES_REQUIRED=["fx"]),
                   C("reset", ["/b/bin/Jahshaka"], ENVIRONMENT=["JAHSHAKA_DATA_ROOT=/b/tests/x/r/d"], FIXTURES_REQUIRED=["fx"]),
                   C("other", ["/b/bin/Jahshaka"], ENVIRONMENT=["HOME=/b/tests/x/g"], FIXTURES_REQUIRED=["fx"]),
                   C("kept", ["/b/bin/Jahshaka"], ENVIRONMENT=env, JAHSHAKA_TEST_KEEPS_HOME="the warm second launch"),
                   C("outside", ["/b/bin/Jahshaka"], ENVIRONMENT=["HOME=/tmp/x/y/z"]),
                   C("wrongroot", ["sh", fh, "--warm", "/b/tests/x/other", "--", "/b/bin/Jahshaka"], ENVIRONMENT=env[:1]),
                   C("s.setup", ["sh", fh, "--setup", "--seed", "/b/tests/x/seed/shadercache", "/b/tests/x/s"],
                     FIXTURES_SETUP=["sfx"]),
                   C("seeded", ["/b/bin/Jahshaka"], ENVIRONMENT=["HOME=/b/tests/x/s"], FIXTURES_REQUIRED=["sfx"])],
                  "/b")
    check(r12 == ["bare (HOME=tests/x/h)", "bare (JAHSHAKA_DATA_ROOT=tests/x/h/.local/share/Jahshaka)",
                  "other (HOME=tests/x/g)", "wrongroot (HOME=tests/x/h)"],
          "R12 flags a row whose scratch root under the build dir has no wipe (none, a fixture wiping another root, an "
          "in-row wipe of another home), never one wiped in-row, by its fixture (home or --reset), kept with a reason, "
          "or outside the build dir, nor one wiped by a fixture whose flag takes a word (--seed <dir>) (%s)" % r12)
    # the parser's flags are fresh_home.sh's own (URGENT #149): every arm of the script's option loop with the words it
    # shifts, a new arm read without a line here, and a flag's word never taken for the <home>
    fl = fresh_home_flags()
    syn = fresh_home_flags('while [ $# -gt 0 ]; do\n    case "$1" in\n        --a) a=1; shift ;;\n        --bb) b="$2"; '
                           'shift 2\n                 case "$b" in x) exit 2 ;; esac ;;\n        --c) c="$c\n$2"; shift 2 ;;\n'
                           '        --)  exit 2 ;;\n        *)   break ;;\n    esac\ndone\n')
    check(fl.get("--warm") == 1 and fl.get("--setup") == 1 and fl.get("--reset") == 2 and fl.get("--seed") == 2
          and fl.get("--cache") == 2 and "--" not in fl and syn == {"--a": 1, "--bb": 2, "--c": 2},
          "fresh_home's flags are READ from tests/support/fresh_home.sh's option loop (each arm and the words it shifts; a "
          "new arm known with no line here), never a copy (%s; a synthetic loop: %s)" % (sorted(fl.items()), syn))
    app = "/b/bin/Jahshaka"
    r13 = r13_bad([C("cold", [app, "--data-root", "/b/tests/x/d"]),
                   C("coldenv", ["bash", "/s/x.sh", app], ENVIRONMENT=["HOME=/b/tests/x/h"]),
                   C("inrow", ["sh", fh, "--warm", "/b/tests/x/h", "--", app, "--data-root", "/b/tests/x/h/d"]),
                   C("inrowcold", ["sh", fh, "/b/tests/x/h", "--", app, "--data-root", "/b/tests/x/h/d"]),
                   C("w.setup", ["sh", fh, "--setup", "--warm", "/b/tests/x/w"], FIXTURES_SETUP=["wfx"]),
                   C("c.setup", ["sh", fh, "--setup", "/b/tests/x/c"], FIXTURES_SETUP=["cfx"]),
                   C("fixtured", [app, "--data-root=/b/tests/x/w/d"], FIXTURES_REQUIRED=["wfx"]),
                   C("fixturedcold", [app], ENVIRONMENT=["JAHSHAKA_DATA_ROOT=/b/tests/x/c"], FIXTURES_REQUIRED=["cfx"]),
                   C("relative", [app, "--data-root", "d"], WORKING_DIRECTORY="/b/tests/x/w", FIXTURES_REQUIRED=["wfx"]),
                   C("subject", [app, "--data-root", "/b/tests/x/s"], JAHSHAKA_COLD_BY_SUBJECT="TRUE"),
                   C("fixture", ["/b/tests/gi/test_x"], ENVIRONMENT=["HOME=/b/tests/x/z"]),
                   C("lab", ["/b/bin/jahlab", "--data-root", "/b/tests/x/l"]),
                   C("shared", [app, "--script", "x.js"]),
                   C("headless", [app, "--headless", "--data-root", "/b/tests/x/hl"]),
                   C("hostcold", [app, "--headless", "--render-offscreen", "--data-root", "/b/tests/x/hc"]),
                   C("headless_script", ["bash", "/s/x.sh", app], ENVIRONMENT=["HOME=/b/tests/x/hs"], JAHSHAKA_HEADLESS="TRUE")])
    check(r13 == ["cold (--data-root=/b/tests/x/d)", "coldenv (HOME=/b/tests/x/h)",
                  "fixturedcold (JAHSHAKA_DATA_ROOT=/b/tests/x/c)", "hostcold (--data-root=/b/tests/x/hc)",
                  "inrowcold (--data-root=/b/tests/x/h/d)"],
          "R13 flags an app row booting its own data root cold (a bare root, an in-row or fixture wipe without --warm), "
          "never one warmed in-row or by its fixture (a relative root read from its WORKING_DIRECTORY), one cold by "
          "subject, a fixture, jahlab, a row on no root of its own or a HEADLESS app row (the NULL render system: --headless on "
          "its command, or JAHSHAKA_HEADLESS TRUE) - the headless HOST (--headless --render-offscreen: Vulkan) is flagged "
          "cold like any app row (%s)" % r13)
    r14 = r14_bad([C("w.setup", ["sh", fh, "--setup", "--warm", "/b/tests/x/w"], FIXTURES_SETUP=["wfx"]),
                   C("c.setup", ["sh", fh, "--setup", "/b/tests/x/c"], FIXTURES_SETUP=["cfx"]),
                   C("bare", [app, "--script", "x.js"], FIXTURES_REQUIRED=["wfx"]),
                   C("other", ["sh", fh, "--promote", "/b/tests/x/o", "--", app], FIXTURES_REQUIRED=["wfx"]),
                   C("keyed", ["sh", fh, "--promote", "--cache", "engine", "/b/tests/x/w", "--", app], FIXTURES_REQUIRED=["wfx"]),
                   C("wrapped", ["sh", fh, "--promote", "/b/tests/x/w", "--", "bash", "/s/x.sh", app], FIXTURES_REQUIRED=["wfx"]),
                   C("locked", ["/s/scripts/gpu-exclusive.sh", "--label", "l", "sh", fh, "--promote", "/b/tests/x/w/", "--", app],
                     FIXTURES_REQUIRED=["wfx"]),
                   C("coldfx", [app], FIXTURES_REQUIRED=["cfx"])])
    check([b.split(" ")[0] for b in r14] == ["bare", "keyed", "other"],
          "R14 flags a WARM fixture's consumer not wrapped in fresh_home.sh --promote, or promoting another home or another "
          "--cache key; never a wrapped one (behind the lock too) or a consumer of a cold fixture (%s)" % r14)
    seed = "JAHSHAKA_SHADER_SEED=set:none"
    r15, own15 = r15_bad([T("bare", JAH_CLASS="app", ENVIRONMENT_MODIFICATION=["JAHSHAKA_TEST_TIER=set:low"]),
                          T("off", JAH_CLASS="app", ENVIRONMENT_MODIFICATION=["JAHSHAKA_TEST_TIER=set:low", seed]),
                          T("st", JAH_CLASS="selftest"), T("vr", JAH_CLASS="vr", ENVIRONMENT=["JAHSHAKA_SHADER_SEED=none"]),
                          T("seeded", JAH_CLASS="app", ENVIRONMENT_MODIFICATION=["JAHSHAKA_SHADER_SEED=unset:"]),
                          T("eng", JAH_CLASS="engine"), T("cpu")])
    check(r15 == ["bare", "st"] and own15 == ["seeded (JAHSHAKA_SHADER_SEED=unset:)"],
          "R15 flags an app / selftest row booting with the shipped seed (no JAHSHAKA_SHADER_SEED entry), never one at none "
          "(ENVIRONMENT or _MODIFICATION), an engine or CPU row; a row stating its own (a seed row's unset:) is printed "
          "(%s %s)" % (r15, own15))
    A = lambda name, exe, labels, env=(), frames="81": dict(T(name, LABELS=labels, ENVIRONMENT=list(env),
                                                            JAHSHAKA_TEST_FRAMES=frames),
                                                       command=["sh", "fresh_home.sh", "/b/homes/" + name, "--", "/b/" + exe])
    asan = "ASAN_OPTIONS=detect_leaks=0"
    r17 = r17_bad([A("l.e", "test_l", ["engine"]), A("l.e_asan", "test_l_asan", ["engine", "long"], [asan]),
                   A("m.e", "test_m", ["engine"]), A("m.e_asan", "test_m_asan", ["engine", "long"], [asan, "X=1"]),
                   A("f.e", "test_f", ["engine"]), A("f.e_asan", "test_f_asan", ["engine", "long"], [asan], frames="9"),
                   A("a.e", "test_a", ["engine"]), A("a.e_asan", "test_a_asan --part 1", ["engine", "long"]),
                   A("q.e", "test_q", ["engine", "measure"]), A("q.e_asan", "test_q_asan", ["engine", "long"]),
                   A("o.e_asan", "test_o_asan", ["engine", "long"]), A("p.plain", "test_p", ["engine", "long"]),
                   A("k.e", "test_k", ["engine"]), A("k.e_asan", "test_k_asan", ["engine"])])
    src = {"test_l": {"/s/l.cpp"}, "test_l_asan": {"/s/l.cpp"}, "test_k": {"/s/k.cpp"}, "test_k_asan": {"/s/k.cpp"}}
    same = r17_bad([A("l.e", "test_l", ["engine"]), A("l.e_asan", "test_l_asan", ["engine", "long"], [asan])], src)
    G = dict(A("l.e_asan", "test_l_asan", ["engine", "long"], [asan]))
    G["command"] = G["command"][:4] + ["/usr/bin/sh", "/s/tests/support/on_demand.sh", "/b", "test_l_asan"] + G["command"][4:]
    guarded = r17_bad([A("l.e", "test_l", ["engine"]), G], src)
    G2 = dict(G, command=G["command"][:-1] + ["/b/test_l2_asan"])
    other_bin = r17_bad([A("l.e", "test_l", ["engine"]), G2])
    other = r17_bad([A("l.e", "test_l", ["engine"]), A("l.e_asan", "test_l_asan", ["engine", "long"], [asan])],
                    dict(src, test_l_asan={"/s/l.cpp", "/s/extra_law.cpp"}))
    unread = r17_bad([A("l.e", "test_l", ["engine"]), A("l.e_asan", "test_l_asan", ["engine", "long"], [asan])],
                     {"test_l": {"/s/l.cpp"}})
    check(not same and len(other) == 1 and "built from other sources" in other[0] and "extra_law.cpp" in other[0]
          and len(unread) == 1 and "sources unread" in unread[0],
          "R17 flags a twin whose _asan binary compiles other sources than its plain row's binary, or whose sources are "
          "unread, never the same file set (%s %s)" % (other, unread))
    # AN ENGINE SCRIPT's TWIN (SCRIPT-IN-ENGINE-1 2f): the binary is jahengine / jahengine_asan, never the .js both hand it
    J = lambda name, exe, labels, env=(): dict(A(name, exe, labels, list(env)),
                                              command=["/b/" + exe, "--script", "/s/tests/l/l.js", "--name", name])
    js_twin = r17_bad([J("l.j", "jahengine", ["engine"]), J("l.j_asan", "jahengine_asan", ["engine", "long"], [asan])],
                      {"jahengine": {"/s/main.cpp"}, "jahengine_asan": {"/s/main.cpp"}})
    js_other = r17_bad([J("l.j", "jahengine", ["engine"]), J("l.j_asan", "jahengine_asan", ["engine", "long"], [asan])],
                       {"jahengine": {"/s/main.cpp"}, "jahengine_asan": {"/s/main.cpp", "/s/extra_law.cpp"}})
    check(not js_twin and len(js_other) == 1 and "jahengine_asan is built from other sources than jahengine" in js_other[0],
          "R17 reads an engine script row's binary as its host (jahengine / jahengine_asan), never the .js both hand it, and "
          "still flags the host twin built from other sources (%s %s)" % (js_twin, js_other))
    check(not guarded and len(other_bin) == 1 and "another argv" in other_bin[0],
          "R17 reads a twin run through the on-demand guard (on_demand.sh <build> <target>) as the plain row's twin, and "
          "still flags a guarded twin running another binary (%s %s)" % (guarded, other_bin))
    check([b.split(" ")[0] for b in r17] == ["a.e_asan", "f.e_asan", "m.e_asan", "o.e_asan", "p.plain", "q.e_asan"],
          "R17 flags a `long` row that is not a sanitizer twin of an every-pass guard (no _asan name, no plain twin, the twin "
          "itself measure, another argv, environment or frames), never the exact twin or an unlabelled one (%s)" % r17)
    E = lambda name, exe: dict(T(name, JAH_CLASS="engine"), command=["sh", "/s/tests/support/fresh_home.sh", "--", "/b/" + exe])
    rows16 = [E("gi.decl", "test_decl"), E("gi.bare", "test_bare"), E("gi.listed", "test_bare"), E("rtreflect.lab", "jahlab"),
              E("gi.done", "test_decl"), T("gi.cpu"), E("other.x", "test_bare")]
    dec16 = lambda t: os.path.basename(t["command"][-1]) == "test_decl"
    p16 = routes_pending("gi.listed integrate store paused  # a Live view\nrtreflect.lab gather reflection\n"
                         "gi.done gather store\ngi.gone integrate\ngi.bad gather ; sideways (v2)\n")
    new16, stale16, bad16 = r16_bad(rows16, dec16, p16)
    check(new16 == ["gi.bare"] and stale16 == ["gi.bad", "gi.done", "gi.gone"] and bad16 == ["gi.bad"]
          and p16["gi.listed"] == [{"integrate", "store", "paused"}] and len(p16["gi.bad"]) == 2,
          "R16 flags a GI / reflection engine row whose fixture declares no route and that the ratchet does not list; a "
          "listed row that declares now or is gone is stale; a declaration of a word outside the routes, or a view naming "
          "no gather / integrate / none, is malformed; a CPU row and another subject are never read (%s %s %s)"
          % (new16, stale16, bad16))
    tx16b = {"test_rays_on": _r10_blank("declareRoutes(v, s, Routes().integrate().store());\n"
                                        "// e->setRayTracing(false);\nconst char *x = \"RayTracingMode::Off\";\n"),
             "test_rays_off": _r10_blank("e->setRayTracing(false);\ndeclareRoutes(v, s, Routes().integrate());\n"),
             "test_scene_off": _r10_blank("s->setRayTracing(RayTracingMode::Off);\n"),
             "test_gathers": _r10_blank("declareRoutes(v, s, Routes().gather().store());\n"),
             "test_arm_off": _r10_blank("e->setRayTracing(raysOn != 0);\ndeclareRoutes(v, s, Routes().integrate());\n"),
             "test_only_on": _r10_blank("e->setRayTracing(true);\ns->setRayTracing(RayTracingMode::On);\n"
                                        "declareRoutes(v, s, Routes().integrate());\n")}
    rows16b = [E("gi.code_on", "test_rays_on"), E("gi.code_off", "test_rays_off"), E("gi.listed_on", "test_gathers"),
               E("gi.listed_off", "test_scene_off"), E("gi.gathers", "test_gathers"), T("gi.cpu"),
               E("other.y", "test_rays_on"), E("gi.arm_off", "test_arm_off"), E("gi.only_on", "test_only_on")]
    p16b = routes_pending("gi.listed_on integrate store\ngi.listed_off integrate store paused\ngi.gathers gather\n")
    bad16b = r16b_bad(rows16b, tx16b, p16b)
    check([b.split(" ")[0] for b in bad16b] == ["gi.code_on", "gi.listed_on", "gi.only_on"],
          "R16b flags a row declaring integrate (in code or listed) on a binary that never turns the rays off - a rays-off "
          "switch in a comment or a string is none, setRayTracing(true) and RayTracingMode::On are none - never a rays-off "
          "binary's integrate (a literal false or an arm's variable), a gather row, a CPU row or another subject (%s)"
          % bad16b)
    # THE LAB's DECLARATION (PHOTON-7-9A): a jahlab row whose script writes a `routes` line declares; a commented one does
    # not (the old rule answered False for every jahlab row: RED there)
    import tempfile
    with tempfile.TemporaryDirectory() as td16:
        decl, cmt = os.path.join(td16, "decl.sh"), os.path.join(td16, "cmt.sh")
        open(decl, "w").write("#!/bin/bash\nprintf 'routes gather reflection store\\ncamera 0,1,2,0,0,0\\nquit\\n' > x.lab\n")
        open(cmt, "w").write("#!/bin/bash\n# routes gather reflection\nprintf 'camera 0,1,2,0,0,0\\nquit\\n' > x.lab\n")
        lab16 = lambda name, sh: dict(T(name, JAH_CLASS="engine"), command=["sh", sh, "/b/bin/jahlab", "/b/w"])
        d16 = r16_declares({})
        check(d16(lab16("rtreflect.lab_decl", decl)) and not d16(lab16("rtreflect.lab_cmt", cmt)),
              "R16 reads a jahlab row's declaration from its script's `routes` line, never from a shell comment")
        js, jscmt = os.path.join(td16, "decl.js"), os.path.join(td16, "cmt.js")
        jsread = os.path.join(td16, "read.js")
        open(js, "w").write("engine.view.declareRoutes(view, {gather: true, store: true});\nengine.frames(1);\n")
        open(jscmt, "w").write("// engine.view.declareRoutes(view, {gather: true})\n"
                               "const s = 'engine.view.declareRoutes(';\nengine.frames(1);\n")
        open(jsread, "w").write("engine.frames(1);\nconsole.log(JSON.stringify(engine.view.routes(view)));\n")
        eng16 = lambda name, f: dict(T(name, JAH_CLASS="engine"), command=["/b/bin/jahengine", "--script", f, "--test-doors"])
        check(d16(eng16("rtreflect.js_decl", js)) and not d16(eng16("rtreflect.js_cmt", jscmt))
              and not d16(eng16("rtreflect.js_read", jsread)),
              "R16 reads a jahengine row's declaration from its script's engine.view.declareRoutes( call - never from a "
              "comment or a string, and never from engine.view.routes( (a reader that asserts nothing)")
    blank = _r10_blank('// enginetest::declareRoutes(v, s, r)\nconst char *x = "requireRoutes(";\n')
    check(not _ROUTES_CALL.search(blank) and _ROUTES_CALL.search(_r10_blank("enginetest::declareRoutes (v, s, r);")),
          "R16 reads a fixture's declaration in its code, never in a comment or a string")
    check(r6_bad([T("a"), T("a.twin", DEPENDS=["a"], FIXTURES_REQUIRED=["home_a"])]) == ["a.twin (DEPENDS a)"]
          and not r6_bad([T("a", FIXTURES_SETUP=["run_a"]), T("a.twin", DEPENDS=["a"], FIXTURES_REQUIRED=["home_a", "run_a"])])
          and not r6_bad([T("w", FIXTURES_SETUP="home"), T("r", DEPENDS=["w"], FIXTURES_REQUIRED="home")])
          and not r6_bad([T("w", FIXTURES_SETUP=["fx"]), T("k", DEPENDS=["w"], FIXTURES_REQUIRED=["fx"]),
                          T("c", DEPENDS=["k", "w"], FIXTURES_CLEANUP=["fx"])])
          and r6_bad([T("w", FIXTURES_SETUP=["fx"]), T("o"), T("c", DEPENDS=["o", "w"], FIXTURES_CLEANUP=["fx"])])
          == ["c (DEPENDS o)"],
          "R6 flags a row that DEPENDS on a run it does not require (a fixture the run sets up clears it); a fixture's "
          "CLEANUP row is never flagged for the rows of the fixture it cleans (ctest's own order, #133), only for another")


def fresh_home_behaves(source):
    """THE WIPE AFTER, RUN (fix round item 7): tests/support/fresh_home.sh on a toy build tree — green: the home gone, its
    cache promoted as the tree's one shared cache by THE THREE RULES (urgent #36: size decides nothing) - (1) a layer's
    key differs: replaced; (2) equal keys and the shared cache still the generation the home was seeded from: replaced;
    (3) equal keys and another home promoted since the seed: MERGED (the toy build's jahlab), the next run warm for
    both; a merge refused promotes nothing, said; red: the
    home moved to the evidence; TWELVE concurrent --warm runs linking and promoting: every run exits 0, no
    .shadercache-next.* is left, the shared cache is whole (one of the runs' caches, complete). A toy run writes its
    cache as the engine does - each file and the manifest by RENAME (a linked file is never written through)."""
    import shutil
    import tempfile
    import time
    fh = os.path.join(os.path.abspath(source), "tests", "support", "fresh_home.sh")
    # the cases run on the wipe's default: a caller's JAH_KEEP_HOME (a diagnosis run) never reaches them
    os.environ.pop("JAH_KEEP_HOME", None)
    t = tempfile.mkdtemp(prefix="fresh-home-test-")
    try:
        b = os.path.join(t, "deep", "build")
        os.makedirs(os.path.join(b, "tests", "x"))
        open(os.path.join(b, "CMakeCache.txt"), "w").close()
        # THE TOY's jahlab (rule 3's merge is the engine's: `jahlab --merge-shader-cache <into> <from>`, beside tests/): every
        # file <from>'s manifest names joins <into> by rename, the manifest names both; a <from> whose manifest holds a
        # `refuse` line is REFUSED (exit 1), <into> untouched
        os.makedirs(os.path.join(b, "bin"))
        with open(os.path.join(b, "bin", "jahlab"), "w") as f:
            f.write("#!/bin/sh\n[ \"$1\" = --merge-shader-cache ] || exit 2\n"
                    "grep -q '^refuse' \"$3/cache-manifest.txt\" && { echo \"jahlab: --merge-shader-cache REFUSED: $3: CORRUPT "
                    "(the toy's)\" >&2; exit 1; }\n"
                    "grep '^file ' \"$3/cache-manifest.txt\" | while read -r _ n _; do mkdir -p \"$(dirname \"$2/$n\")\" && "
                    "cp \"$3/$n\" \"$2/$n.tmp\" && mv \"$2/$n.tmp\" \"$2/$n\"; done\n"
                    "{ printf 'jahshaka-shader-cache 2\\nsaved 99\\n'; cat \"$2/cache-manifest.txt\" \"$3/cache-manifest.txt\" | "
                    "grep '^file ' | sort -u; } > \"$2/m.tmp\" && mv \"$2/m.tmp\" \"$2/cache-manifest.txt\"\n"
                    "echo \"jahlab: merged $3 into $2 (the toy's)\"\n")
        os.chmod(os.path.join(b, "bin", "jahlab"), 0o755)
        td = os.path.join(b, "tests")
        cache = ".local/share/Jahshaka/shadercache"
        home = os.path.join(td, "x", "home-a")
        saved = [0]

        # THE TOY's FILES ARE ONE GENERATION, AS THE ENGINE's ARE (URGENT #117): each file's bytes are its name's (so a
        # file kept from the shared cache has the bytes its manifest line says) and each manifest line carries the
        # engine's hash of them (tests/support/shadercache_check.py) - fresh_home promotes only such a cache
        ck_spec = importlib.util.spec_from_file_location(
            "shadercache_check", os.path.join(os.path.abspath(source), "tests", "support", "shadercache_check.py"))
        ck = importlib.util.module_from_spec(ck_spec)
        ck_spec.loader.exec_module(ck)
        body = lambda n: ((n + "\n") * (4096 // (len(n) + 1) + 1)).encode()[:4096]

        def put(h, files, keep=(), torn=()):
            """A toy run's cache write: each (name, layer key) file by rename, then the manifest (the files `keep`
            names - linked from the shared cache - listed beside them under their key) by rename. A name in `torn` is
            listed with another file's hash (a cache that is not one generation)."""
            saved[0] += 1
            d = "%s/%s" % (h, cache)
            sh = ["mkdir -p %s" % d]
            for n, _k in files:
                sh.append("mkdir -p $(dirname %s/%s) && yes %s | head -c 4096 > %s/%s.tmp && mv %s/%s.tmp %s/%s"
                          % (d, n, n, d, n, d, n, d, n))
            lines = ["jahshaka-shader-cache 2", "saved %d" % saved[0]] + \
                    ["file %s 4096 %s %s" % (n, ck.murmur_py(body(n + ".other" if n in torn else n)), k)
                     for n, k in list(keep) + list(files)]
            sh.append("printf '%s\\n' > %s/m.tmp && mv %s/m.tmp %s/cache-manifest.txt" % ("\\n".join(lines), d, d, d))
            return " && ".join(sh)
        sc = lambda *names: all(os.path.isfile(os.path.join(td, ".shadercache", n)) for n in names)
        r = subprocess.run(["sh", fh, "--warm", home, "--", "sh", "-c", put(home, [("a.bin", "K1")])],
                           capture_output=True, text=True)
        gone = lambda h: os.path.isdir(h) and os.listdir(h) == ["run"] and not os.listdir(os.path.join(h, "run"))
        check(r.returncode == 0 and gone(home) and sc("a.bin") and "there was no shared cache" in r.stderr,
              "fresh_home: a green run deletes its home (an empty <home>/run kept: a row's cwd) and PROMOTES its cache as the shared one (%d %s)"
              % (r.returncode, r.stderr[-120:]))
        # JAH_KEEP_HOME=1 (TOOLING-6 item 3): a DIAGNOSIS run keeps a GREEN run's home where it is and says so
        kh = os.path.join(td, "x", "home-keep")
        r = subprocess.run(["sh", fh, kh, "--", "sh", "-c", "echo 42 > %s/run/numbers.txt" % kh], capture_output=True,
                           text=True, env=dict(os.environ, JAH_KEEP_HOME="1"))
        check(r.returncode == 0 and os.path.isfile(os.path.join(kh, "run", "numbers.txt"))
              and ("the green run's home is kept: " + kh) in r.stderr,
              "fresh_home: JAH_KEEP_HOME=1 keeps a green run's home (its files read after the run) and prints its path (%d %s)"
              % (r.returncode, r.stderr[-160:]))
        r = subprocess.run(["sh", fh, kh, "--", "sh", "-c", "true"], capture_output=True)
        check(r.returncode == 0 and gone(kh), "fresh_home: ...and the next run without it wipes that home as always")
        r = subprocess.run(["sh", fh, home, "--", "sh", "-c", "touch %s/run/x.png; exit 3" % home], capture_output=True)
        check(r.returncode == 3 and gone(home)
              and os.path.isfile(os.path.join(td, ".evidence", "home-a", "run", "x.png")),
              "fresh_home: a red run keeps its exit code and MOVES its home to the evidence")
        # ROUND 5: A ROW'S WORKING DIRECTORY SURVIVES THE WIPE — a toy pool whose ctest WORKING_DIRECTORY is <home>/run
        ph = os.path.join(td, "x", "pool-home-toy")
        os.makedirs(os.path.join(ph, "run"))
        r = subprocess.run(["sh", fh, ph, "--", "sh", "-c", "pwd > %s/run/where; touch %s/run/lib.db" % (ph, ph)],
                           cwd=os.path.join(ph, "run"), capture_output=True, text=True)
        left = sorted(os.listdir(ph)) if os.path.isdir(ph) else None
        check(r.returncode == 0 and left == ["run"] and os.listdir(os.path.join(ph, "run")) == [],
              "fresh_home: a green pool's home is wiped AROUND its working directory — <home>/run re-created empty, the "
              "next ctest run can change into it (left %s)" % left)
        r = subprocess.run(["sh", fh, ph, "--", "sh", "-c", "exit 4"], cwd=os.path.join(ph, "run"), capture_output=True)
        check(r.returncode == 4 and os.path.isdir(os.path.join(ph, "run"))
              and os.path.isdir(os.path.join(td, ".evidence", "pool-home-toy")),
              "fresh_home: ...a red pool's home goes to the evidence and its working directory is re-created too")
        # A KEYED CACHE (ENGINE-UPGRADE-1): --cache <key> promotes into and links from .shadercache-<key>, never the
        # default one; a bad key is refused
        hk = os.path.join(td, "x", "home-k")
        wk = put(hk, [("k.bin", "K1")])
        r = subprocess.run(["sh", fh, "--warm", "--cache", "engine", hk, "--", "sh", "-c", wk], capture_output=True, text=True)
        rk = subprocess.run(["sh", fh, "--warm", "--cache", "engine", hk, "--", "sh", "-c",
                             "test -f %s/%s/k.bin && test ! -f %s/%s/a.bin" % (hk, cache, hk, cache)], capture_output=True)
        bad = subprocess.run(["sh", fh, "--warm", "--cache", "../x", hk], capture_output=True)
        check(r.returncode == 0 and os.path.isfile(os.path.join(td, ".shadercache-engine", "k.bin"))
              and not os.path.isfile(os.path.join(td, ".shadercache", "k.bin")) and rk.returncode == 0
              and bad.returncode == 2,
              "fresh_home: --cache <key> keeps its own shared cache (.shadercache-<key>: promoted there, linked from there, "
              "the default one untouched) and refuses a key outside [a-z0-9_] (%d %d %d)" % (r.returncode, rk.returncode, bad.returncode))
        # RULE (2), IN SEQUENCE: a home seeded from the shared cache holds it and adds its own - replaced, and the next
        # home links both (a warm load of the first's variants)
        h1, h2 = os.path.join(td, "x", "home-s1"), os.path.join(td, "x", "home-s2")
        r1 = subprocess.run(["sh", fh, "--warm", h1, "--", "sh", "-c", "test -f %s/%s/a.bin && %s"
                             % (h1, cache, put(h1, [("s1.bin", "K1")], keep=[("a.bin", "K1")]))], capture_output=True, text=True)
        r2 = subprocess.run(["sh", fh, "--warm", h2, "--", "sh", "-c", "test -f %s/%s/s1.bin && %s"
                             % (h2, cache, put(h2, [("s2.bin", "K1")], keep=[("a.bin", "K1"), ("s1.bin", "K1")]))],
                            capture_output=True, text=True)
        check(r1.returncode == 0 and r2.returncode == 0 and sc("a.bin", "s1.bin", "s2.bin"),
              "fresh_home: rule (2) - equal keys, the generation seeded: two homes in turn each REPLACE the shared cache, "
              "the second linked the first's variants (%d %d)" % (r1.returncode, r2.returncode))
        # A TORN CACHE IS NEVER PROMOTED (URGENT #117): a green run whose cache fails its own manifest (a file of other
        # bytes than its line's hash - the engine drops such a cache whole and boots cold) leaves the shared cache as it
        # was and says so; the next home still links the last good generation
        ht = os.path.join(td, "x", "home-torn")
        rt = subprocess.run(["sh", fh, "--warm", ht, "--", "sh", "-c", put(ht, [("t.bin", "K1")], keep=[("a.bin", "K1"),
                             ("s1.bin", "K1"), ("s2.bin", "K1")], torn=("t.bin",))], capture_output=True, text=True)
        good = ck.check(os.path.join(td, ".shadercache"))
        check(rt.returncode == 0 and not sc("t.bin") and sc("a.bin", "s1.bin", "s2.bin") and good[0] == 0
              and "NOT promoted - it fails its own manifest (t.bin: its hash" in rt.stderr,
              "fresh_home: a green run's TORN cache (a file of other bytes than its manifest's hash) is NOT promoted and "
              "says so; the shared cache stays the last good generation (%d %s; shared: %s)"
              % (rt.returncode, rt.stderr[-160:], good[1]))
        # THE PURE-PYTHON HASH IS NEVER SILENT (URGENT #132): with no engine library to load (JAH_OGRE_MAIN_LIB names none)
        # a green run's promotion check says so in ONE line on the row's output - the bytes, their cost, the cause - and
        # still judges the cache; and a home under a build whose CMakeCache.txt names no library (this toy's, a scratch's)
        # finds THIS TREE's library the way its configured build names it (when the tree is built)
        hn = os.path.join(td, "x", "home-nolib")
        rn = subprocess.run(["sh", fh, "--warm", hn, "--", "sh", "-c", put(hn, [("n.bin", "K1")], keep=[("a.bin", "K1"),
                             ("s1.bin", "K1"), ("s2.bin", "K1")])], capture_output=True, text=True,
                            env=dict(os.environ, JAH_OGRE_MAIN_LIB=os.path.join(t, "no-such-lib.so")))
        said = [l for l in rn.stderr.splitlines() if "THE ENGINE's LIBRARY NOT FOUND" in l]
        check(rn.returncode == 0 and len(said) == 1 and "MB in Python (~12 MB/s" in said[0]
              and ("JAH_OGRE_MAIN_LIB=%s is not a file" % os.path.join(t, "no-such-lib.so")) in said[0] and sc("n.bin"),
              "shadercache_check: no engine library -> the pure-Python hash said in ONE line on the row's output (the bytes, "
              "the cost, the cause), the cache still judged and promoted (%d %s)" % (rn.returncode, rn.stderr[-200:]))
        lib, how = ck.find_lib(os.path.join(td, ".shadercache"))
        built = ck._cmake_lib(os.path.join(ck.TREE, "build-linux", "CMakeCache.txt"))
        check(not built or (lib == built and "this script's tree" in how and "CMakeCache.txt" in how),
              "shadercache_check: under a CMakeCache.txt that names no library, the tree's own build-linux/CMakeCache.txt "
              "names it (%s via %s)" % (lib, how))
        # --seed (URGENT #139): a home seeded with a STARTUP SEED (a boot-and-quit cache) - its files linked in after the wipe,
        # NEVER promoted (a green run's grown cache leaves the shared one as it was); a missing seed refused (exit 1)
        sd_home = os.path.join(t, "seedmaker")
        subprocess.run(["sh", "-c", put(sd_home, [("seed.bin", "K1")])], capture_output=True)
        seed_dir = os.path.join(sd_home, cache)
        hs = os.path.join(td, "x", "home-seeded")
        before = sorted(os.listdir(os.path.join(td, ".shadercache")))
        rs = subprocess.run(["sh", fh, "--seed", seed_dir, hs, "--", "sh", "-c", "test -f %s/%s/seed.bin && %s"
                             % (hs, cache, put(hs, [("grown.bin", "K1")], keep=[("seed.bin", "K1")]))],
                            capture_output=True, text=True)
        rm = subprocess.run(["sh", fh, "--setup", "--seed", os.path.join(t, "no-such-seed"), hs], capture_output=True, text=True)
        check(rs.returncode == 0 and "seeded with the startup seed" in rs.stdout and not sc("grown.bin") and not sc("seed.bin")
              and sorted(os.listdir(os.path.join(td, ".shadercache"))) == before
              and rm.returncode == 1 and "the startup seed" in rm.stderr and "is missing" in rm.stderr,
              "fresh_home --seed: the startup seed linked into the wiped home, a green run's grown cache NEVER promoted (the "
              "shared cache as it was), a missing seed refused (exit 1) (%d %d %s %s)" % (rs.returncode, rm.returncode,
                                                                                    rs.stderr[-120:], rm.stderr[-120:]))
        # A COLD SHARED CACHE IS REFUSED IN A SECOND (URGENT #140): a toy build the key reads (an engine build id, the staged
        # media), the app stamps naming another key - a --warm home exits 1 at once naming the boot, never runs the command;
        # with JAH_WARM_CHECK=0 (the warm-up's own boots) it runs
        wb = os.path.join(t, "wk", "build"); wt = os.path.join(wb, "tests")
        for d in ("engine/generated", "bin/media/Hlms", "bin/media/Photon", "tests/x"):
            os.makedirs(os.path.join(wb, d), exist_ok=True)
        fk = os.path.join(t, "wk", "fork", "Components", "Hlms", "Pbs", "src")   # (the fork's Hlms implementation the cold key hashes)
        os.makedirs(fk, exist_ok=True)
        open(os.path.join(fk, "OgreHlmsPbs.cpp"), "w").write("pbs")
        open(os.path.join(wb, "CMakeCache.txt"), "w").write("CMAKE_BUILD_TYPE:STRING=Debug\nOGRE_NEXT_SOURCE:PATH=%s\n"
                                                            % os.path.join(t, "wk", "fork"))
        open(os.path.join(wb, "engine/generated/jahshaka_engine_build_id.h"), "w").write("#define JAHSHAKA_ENGINE_BUILD_ID \"1\"\n#define JAHSHAKA_SHADER_CACHE_CODE_ID \"1\"\n"
            # (the three compile-path ids a built header carries: the warm-up's key refuses a header without them, TE-WARM-C)
            "#define JAHSHAKA_COMPILE_PATH_MICROCODE_ID \"1\"\n#define JAHSHAKA_COMPILE_PATH_PREPROCESSOR_ID \"1\"\n"
            "#define JAHSHAKA_COMPILE_PATH_COMPUTE_ID \"1\"\n")
        for d in ("Hlms", "Photon"):
            open(os.path.join(wb, "bin/media", d, "a.txt"), "w").write(d)
        # (the key is the app's printed identity, WARM-SHARE-1 S2: the toy build's app prints one)
        open(os.path.join(wb, "bin", "Jahshaka"), "w").write("#!/bin/sh\necho 'layer.hlms 1'\necho 'identity pass=1|media=1'\n")
        os.chmod(os.path.join(wb, "bin", "Jahshaka"), 0o755)
        for st in (".shadercache.warm-key", ".shadercache.driver-key"):
            open(os.path.join(wt, st), "w").write("0000000000000000\n")
        wh, ran = os.path.join(wt, "x", "home-cold"), os.path.join(t, "wk", "ran")
        env = {k: v for k, v in os.environ.items() if k != "JAH_WARM_CHECK"}
        t0 = time.monotonic()
        rw = subprocess.run(["sh", fh, "--warm", wh, "--", "sh", "-c", "touch " + ran], capture_output=True, text=True, env=env)
        cold_s = time.monotonic() - t0
        rw0 = subprocess.run(["sh", fh, "--warm", wh, "--", "sh", "-c", "touch " + ran], capture_output=True, text=True,
                             env=dict(env, JAH_WARM_CHECK="0"))
        check(rw.returncode == 1 and "this build's app-off is not warmed (warmed at 0000000000000000" in rw.stderr
              and "spec.sh test" in rw.stderr and cold_s < 5.0 and rw0.returncode == 0 and os.path.exists(ran),
              "fresh_home --warm: a cold shared cache (the warm-up's stamp at another key) REFUSED in %.1f s naming the boot "
              "and the fix, the command never run; JAH_WARM_CHECK=0 (the warm-up's boots) runs it (%d %d %s)"
              % (cold_s, rw.returncode, rw0.returncode, rw.stderr[-160:]))
        # --promote (HARNESS-1): a WARM fixture's consumer - its setup seeds the home; a green consumer's grown cache is
        # promoted THROUGH HARD LINKS and the home keeps it whole; a red one promotes nothing and leaves the home as it is
        hp = os.path.join(td, "x", "home-fx")
        rs = subprocess.run(["sh", fh, "--setup", "--warm", hp], capture_output=True, text=True)
        rp = subprocess.run(["sh", fh, "--promote", hp, "--", "sh", "-c", "test -f %s/%s/s2.bin && %s"
                             % (hp, cache, put(hp, [("fx.bin", "K1")], keep=[("a.bin", "K1"), ("s1.bin", "K1"),
                                                                            ("s2.bin", "K1")]))],
                            capture_output=True, text=True)
        kept = os.path.isfile(os.path.join(hp, cache, "fx.bin")) and os.path.isfile(os.path.join(hp, cache, "cache-manifest.txt"))
        linked = sc("fx.bin") and os.stat(os.path.join(td, ".shadercache", "fx.bin")).st_nlink >= 2
        rr = subprocess.run(["sh", fh, "--promote", hp, "--", "sh", "-c", "%s; exit 5" % put(hp, [("red.bin", "K1")],
                             keep=[("fx.bin", "K1")])], capture_output=True, text=True)
        check(rs.returncode == 0 and rp.returncode == 0 and kept and linked and rr.returncode == 5 and not sc("red.bin")
              and os.path.isfile(os.path.join(hp, cache, "red.bin")),
              "fresh_home: --promote - a WARM fixture's green consumer PROMOTES its grown cache through hard links and "
              "its home keeps it whole; a red one keeps its exit code, promotes nothing, its home untouched (%d %d %d %s)"
              % (rs.returncode, rp.returncode, rr.returncode, rp.stderr[-120:]))
        # A RUN WITH VULKAN LAYERS OR GPU CHECKPOINTS ON NEVER PROMOTES (2026-11-20: a debug-layer run's cache was promoted):
        # a green --warm run under VK_INSTANCE_LAYERS, VK_LOADER_LAYERS_ENABLE or JAHSHAKA_GPU_CHECKPOINTS=1 adds its file and
        # exits 0 - the shared cache is NOT replaced, said; the same run without them promotes (RED ON BASE b40910344: promoted)
        lay = []
        for k, (var, val) in enumerate((("VK_INSTANCE_LAYERS", "VK_LAYER_KHRONOS_validation"),
                                        ("VK_LOADER_LAYERS_ENABLE", "*validation"), ("JAHSHAKA_GPU_CHECKPOINTS", "1"))):
            hl = os.path.join(td, "x", "home-layer%d" % k)
            rl = subprocess.run(["sh", fh, "--warm", hl, "--", "sh", "-c",
                                 put(hl, [("layer%d.bin" % k, "K1")], keep=[("a.bin", "K1")])],
                                capture_output=True, text=True, env=dict(os.environ, **{var: val}))
            lay.append((rl.returncode, sc("layer%d.bin" % k), "NOT promoted - the run had Vulkan layers or GPU checkpoints on" in rl.stderr))
        env0 = {k: v for k, v in os.environ.items() if k not in ("VK_INSTANCE_LAYERS", "VK_LOADER_LAYERS_ENABLE", "JAHSHAKA_GPU_CHECKPOINTS")}
        hl = os.path.join(td, "x", "home-layer-off")
        rl = subprocess.run(["sh", fh, "--warm", hl, "--", "sh", "-c", put(hl, [("nolayer.bin", "K1")], keep=[("a.bin", "K1")])],
                            capture_output=True, text=True, env=env0)
        check(lay == [(0, False, True)] * 3 and rl.returncode == 0 and sc("nolayer.bin"),
              "fresh_home: a green run with Vulkan layers or GPU checkpoints on (VK_INSTANCE_LAYERS, VK_LOADER_LAYERS_ENABLE, "
              "JAHSHAKA_GPU_CHECKPOINTS=1) NEVER promotes its cache (said); the same run without them does (%s %d)" % (lay, rl.returncode))
        # RULE (1): the keys differ (an engine rebuild) - the home's cache holds only what it compiled (its stale layers
        # dropped) and is SMALLER than the stale union: replaced all the same, and the next home links it
        hc = os.path.join(td, "x", "home-key")
        stale = "rm -f %s/%s/s1.bin %s/%s/s2.bin" % (hc, cache, hc, cache)
        r = subprocess.run(["sh", fh, "--warm", hc, "--", "sh", "-c", "%s && %s" % (stale, put(hc, [("a.bin", "K2")]))],
                           capture_output=True, text=True)
        hc2 = os.path.join(td, "x", "home-key2")
        r2 = subprocess.run(["sh", fh, "--warm", hc2, "--", "sh", "-c", "test -f %s/%s/a.bin && %s"
                             % (hc2, cache, put(hc2, [("b.bin", "K2")], keep=[("a.bin", "K2")]))], capture_output=True, text=True)
        check(r.returncode == 0 and "a layer's key differs" in r.stderr and r2.returncode == 0 and sc("a.bin", "b.bin")
              and not sc("s1.bin"),
              "fresh_home: rule (1) - a layer's key differs: the smaller fresh cache REPLACES the stale union (logged), "
              "and the next home is warm on it (%d %d %s)" % (r.returncode, r2.returncode, r.stderr[-120:]))
        # RULE (3), A PARALLEL PAIR: both seeded from one generation; the first promotes, the second (its run ending
        # after the first's promotion) is MERGED into it (logged, the merge's own line said); the next run links both
        p1, p2 = os.path.join(td, "x", "home-p1"), os.path.join(td, "x", "home-p2")
        go = os.path.join(td, "go")
        pa = subprocess.Popen(["sh", fh, "--warm", p1, "--", "sh", "-c", "while [ ! -e %s ]; do sleep 0.05; done; %s"
                               % (go, put(p1, [("p1.bin", "K2")], keep=[("a.bin", "K2"), ("b.bin", "K2")]))],
                              stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True)
        pb = subprocess.Popen(["sh", fh, "--warm", p2, "--", "sh", "-c",
                               "while [ ! -e %s ]; do sleep 0.05; done; while [ ! -e %s/.shadercache/p1.bin ]; do sleep 0.05; "
                               "done; %s" % (go, td, put(p2, [("p2.bin", "K2")], keep=[("a.bin", "K2"), ("b.bin", "K2")]))],
                              stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True)
        import time
        for _ in range(200):   # both homes seeded (their stamps written) before either run goes on
            if os.path.isfile(os.path.join(p1, ".shadercache-seed")) and os.path.isfile(os.path.join(p2, ".shadercache-seed")):
                break
            time.sleep(0.05)
        open(go, "w").close()
        ea, eb = pa.communicate(timeout=60)[1], pb.communicate(timeout=60)[1]
        p3 = os.path.join(td, "x", "home-p3")
        r3 = subprocess.run(["sh", fh, "--warm", p3, "--", "sh", "-c", "test -f %s/%s/p1.bin && test -f %s/%s/p2.bin"
                             % (p3, cache, p3, cache)], capture_output=True, text=True)
        check(pa.returncode == 0 and pb.returncode == 0 and "the shared cache MERGED with this home's" in eb
              and "jahlab: merged" in eb and "MERGED" not in ea and r3.returncode == 0
              and sc("a.bin", "b.bin", "p1.bin", "p2.bin") and ck.check(os.path.join(td, ".shadercache"))[0] == 0,
              "fresh_home: rule (3) - a parallel pair: the second MERGED into the first's promotion (logged with the "
              "merge's line), the shared cache one generation holding both, and the next run links both (%d %d %d %s)"
              % (pa.returncode, pb.returncode, r3.returncode, eb[-160:]))
        # ...A MERGE REFUSED PROMOTES NOTHING: a home whose run ends after another's promotion (a nested run, in its
        # command) and whose cache the merge refuses - green, the shared cache the other's generation, the reason said
        pr, pq = os.path.join(td, "x", "home-r"), os.path.join(td, "x", "home-q")
        with open(os.path.join(t, "inner.sh"), "w") as f:
            f.write(put(pq, [("q.bin", "K2")], keep=[("a.bin", "K2"), ("b.bin", "K2")]) + "\n")
        rr = subprocess.run(["sh", fh, "--warm", pr, "--", "sh", "-c", "sh %s --warm %s -- sh %s && %s && echo refuse >> "
                             "%s/%s/cache-manifest.txt" % (fh, pq, os.path.join(t, "inner.sh"),
                                                           put(pr, [("r.bin", "K2")], keep=[("a.bin", "K2"), ("b.bin", "K2")]),
                                                           pr, cache)],
                            capture_output=True, text=True)
        check(rr.returncode == 0 and "the shared cache NOT merged - jahlab: --merge-shader-cache REFUSED" in rr.stderr
              and sc("q.bin") and not sc("r.bin") and ck.check(os.path.join(td, ".shadercache"))[0] == 0
              and not [n for n in os.listdir(td) if n.startswith(".shadercache-next")],
              "fresh_home: rule (3) - a merge the engine REFUSES promotes nothing: the run green, the shared cache the "
              "other home's generation, the refusal said, no copy left (%d %s)" % (rr.returncode, rr.stderr[-200:]))
        procs = []
        for k in range(12):
            h = os.path.join(td, "x", "home-c%d" % k)
            cmd = ("test -f %s/%s/a.bin || exit 7; %s"
                   % (h, cache, put(h, [("d%d/f.bin" % k, "K2")], keep=[("a.bin", "K2"), ("b.bin", "K2")])))
            procs.append(subprocess.Popen(["sh", fh, "--warm", h, "--", "sh", "-c", cmd], stdout=subprocess.DEVNULL,
                                          stderr=subprocess.PIPE, text=True))
        rcs = [p_.wait() for p_ in procs]
        left = [n for n in os.listdir(td) if n.startswith(".shadercache-next")]
        whole = os.path.isfile(os.path.join(td, ".shadercache", "a.bin"))
        check(rcs == [0] * 12 and not left and whole,
              "fresh_home: 12 concurrent --warm runs promote and link under the cache lock — every run green (it saw the "
              "shared cache whole), no .shadercache-next.* orphan, the shared cache whole (%s, left %s)" % (rcs, left))
    finally:
        shutil.rmtree(t, ignore_errors=True)


def main(source, build):
    spec = importlib.util.spec_from_file_location("gate_scope", os.path.join(source, "scripts", "gate-scope.py"))
    gs = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(gs)
    the_rules_catch()
    fresh_home_behaves(source)
    print("the tree:")
    inv = gs.load_inventory(build)
    graph = gs.gate_graph.NinjaGraph.load(build)
    if graph is not None and graph.deps_objects == 0:
        graph = None
    gs.classify_rows(inv, graph, build)

    bad = r1_bad(inv)
    check(not bad, "R1 timing inside the lock: every measuring row runs through %s %s" % (LOCK, bad[:8]))

    priced = {l.split()[0] for l in open(os.path.join(source, "scripts", "gate-times.txt"), errors="replace")
              if l.strip() and not l.startswith("#")}
    bad = r2_bad(inv, priced)
    check(not bad, "R2 every guard is priced in scripts/gate-times.txt (%d unpriced: %s)" % (len(bad), bad[:8]))

    bad = r8_bad(prices(os.path.join(source, "scripts", "gate-times.txt")))
    check(not bad, "R8 no row over one minute: every line of scripts/gate-times.txt is at most 60 s (%d over: %s)"
          % (len(bad), ["%s %.1f" % x for x in bad[:8]]))
    bad = r9_bad(inv, priced)
    check(not bad, "R9 every ship row is priced in scripts/gate-times.txt (%d unpriced: %s)" % (len(bad), bad[:8]))

    files = subprocess.run(["git", "ls-files"], cwd=source, capture_output=True, text=True).stdout.split()
    gpu_rows = {n for n, t in inv.items() if any(c.endswith(LOCK) for c in t["cmd"])}
    bad = []
    for cm in glob.glob(os.path.join(source, "tests", "**", "CMakeLists.txt"), recursive=True):
        bad += r4_bad(os.path.relpath(cm, source), open(cm, errors="replace").read(), gpu_rows)
    check(not bad, "R4 no RUN_SERIAL without its verdict comment (or the GPU lock) %s" % bad[:8])

    rule_dirs = set()
    for pat_, dirs, modules in gs.AREA_RULES:
        rule_dirs |= {d for d in dirs if not d.startswith("*")}
    # THE SUBSYSTEM TABLE NAMES DIRECTORIES TOO (TESTING-SPEED-A item 4): the engine lines, OgreEngine.cpp's functions,
    # the core TUs' keywords and the fork's components select their tokens' rows
    for toks in ([t for _, t, _w in getattr(gs, "ENGINE_SUBSYSTEMS", [])] + list(getattr(gs, "OGRE_ENGINE_FUNCTIONS", {}).values())
                 + [t for m_ in getattr(gs, "CORE_FUNCTION_MAPS", {}).values() for t in m_.values()]
                 + [t for _, t in getattr(gs, "FORK_COMPONENTS", []) if t != "none"]):
        rule_dirs |= {d for d in toks if not d.startswith("*")}
    tracked = {os.path.normpath(os.path.join(source, f)) for f in files}
    harness = gs.Selection(inv, graph, os.path.join(build, "bin", "Jahshaka"), gs.Revs(None)).mods
    bad = r5_bad(inv, rule_dirs, gs.api_modules(), tracked, gs.script_modules, harness)
    check(not bad, "R5 every app/lint row has a subject that selects it (%d without: %s)" % (len(bad), bad[:10]))

    # FIX ROUND 3 F3: `fixture_setup` means a home WIPE; a real run that also sets up a fixture is `run_fixture` and stays
    # a gating row (R1, the estimate, max_rows). RED ON 9eb5343e2: the two threading parents read as wipes.
    if not hasattr(gs, "_is_wipe"):
        gs._is_wipe = lambda cmd: False                  # a base before F3: the checks below read red, not a crash
    check(gs._is_wipe(["sh", "/s/tests/support/fresh_home.sh", "--warm", "/h"]) and gs._is_wipe(["sh", "-c", "rm -rf /h"])
          and not gs._is_wipe(["/b/bin/Jahshaka", "--script", "x.js"])
          and not gs._is_wipe(["sh", "/s/tests/support/fresh_home.sh", "--promote", "/h", "--", "/b/bin/Jahshaka"]),
          "a fixture setup is a WIPE only when its command is fresh_home.sh / freshhome.cmake / sh -c rm -rf - never "
          "fresh_home.sh --promote (a WARM fixture's consumer: the row itself)")
    # the RUN fixtures (TEST-CUT-1: the threading parents this named were archived; the fixture chains of the cut —
    # a boot that hands its picture on, a stage that hands its library on — are the witnesses now)
    runfx = [n for n in ("samples.mirror_room_boots.boot1", "material.live_roundtrip.author") if n in inv]
    check(runfx and all(inv[n].get("run_fixture") and not inv[n].get("fixture_setup") for n in runfx)
          and not [n for n, t in inv.items() if t.get("fixture_setup") and t.get("app")],
          "the fixture chains' parents are RUN fixtures (gating rows), and no app row reads as a wipe (%s)" % runfx)
    raw, rc = gs.gate_graph.ctest_inventory(build)
    bad = r6_bad(json.loads(raw or "{}").get("tests", [])) if rc == 0 else ["ctest --show-only failed (%d)" % rc]
    check(not bad, "R6 a row that DEPENDS on another row's run requires a fixture that run sets up %s" % bad[:8])
    tests = json.loads(raw or "{}").get("tests", []) if rc == 0 else []
    pend_path = os.path.join(source, "tests", "hygiene", "frames_pending.txt")
    pending = [x.split("#", 1)[0].strip() for x in open(pend_path, errors="replace")] if os.path.isfile(pend_path) else None
    pending = [x for x in (pending or []) if x] if pending is not None else None
    if pending is None:
        check(False, "R7 tests/hygiene/frames_pending.txt exists (the FRAMES ratchet)")
    else:
        new, stale = r7_bad(tests, pending)
        check(not new and not stale, "R7 every GPU row (jah_gpu_row, jah_gpu_exclusive_test) states its FRAMES (%d "
              "pending in the ratchet; NEW without FRAMES: %s; listed but stating FRAMES or gone — drop them from "
              "frames_pending.txt: %s)" % (len(pending), new[:8], stale[:8]))
        mb, base_pending = _base_pending(source)
        grown = r7_grown(pending, base_pending)
        check(not grown, "R7 the ratchet never loosens: frames_pending.txt lists no name its copy at the merge-base with "
              "main (%s) does not (%s)" % ((mb or "none")[:9] if base_pending is not None else
                                             "no copy there: the lane that writes it", grown[:8]))
    bad = r10_bad(r10_files(source))
    check(not bad, "R10 one fixture config: no test source builds an EngineConfig outside %s (%d sites: %s)"
          % (R10_HELPER, len(bad), bad[:8]))
    bad = r12_bad(tests, build) if rc == 0 else ["ctest --show-only failed (%d)" % rc]
    check(not bad, "R12 every row with a scratch root under the build dir declares its wipe (fresh_home.sh in the row or "
          "a required fresh_home fixture of that root) or %s with its reason (%d without: %s)" % (KEEPS_HOME, len(bad), bad[:12]))
    bad = r13_bad(tests) if rc == 0 else ["ctest --show-only failed (%d)" % rc]
    check(not bad, "R13 every app row with its own data root boots warm (fresh_home.sh --warm in the row or a WARM "
          "fixture of a home holding it) or states %s TRUE (%d cold: %s)" % (COLD_BY_SUBJECT, len(bad), bad[:16]))
    bad = r14_bad(tests) if rc == 0 else ["ctest --show-only failed (%d)" % rc]
    check(not bad, "R14 every WARM fixture's consumer promotes on green (fresh_home.sh --promote of the fixture's home: "
          "WARM_HOME) (%d not: %s)" % (len(bad), bad[:12]))
    bad, own = r15_bad(tests) if rc == 0 else (["ctest --show-only failed (%d)" % rc], [])
    wsh = open(os.path.join(source, "scripts", "warm-app-cache.sh"), errors="replace").read()
    check(not bad and "\nexport JAHSHAKA_SHADER_SEED=none\n" in wsh,
          "R15 every app / selftest / vr GPU row boots with the shipped seed off (JAHSHAKA_SHADER_SEED=set:none, or its own: "
          "%s) and the warm-up's boots too (%d on the seed: %s)" % (own[:6] or "none", len(bad), bad[:12]))
    top = open(os.path.join(source, "CMakeLists.txt"), errors="replace").read()
    check(re.search(r"^set\(CMAKE_EXPORT_COMPILE_COMMANDS ON\)", top, re.M) is not None,
          "R17 its input: the top CMakeLists.txt sets CMAKE_EXPORT_COMPILE_COMMANDS ON, so every configure exports "
          "compile_commands.json (a tree configured as docs/BUILDING_LINUX.md says reds R17 otherwise)")
    srcs = target_sources(build)
    bad = (r17_bad(tests, srcs) if srcs is not None else ["compile_commands.json unread (R17 reads the twins' sources)"]) \
        if rc == 0 else ["ctest --show-only failed (%d)" % rc]
    longs = sorted(t["name"] for t in tests if LONG in _list(_props(t).get("LABELS"))) if rc == 0 else []
    check(not bad, "R17 every `long` row (out of FAST) is the sanitizer twin of a guard every pass runs - one argv, "
          "one environment, one frame count, one source set (%d long: %s; %d not: %s)" % (len(longs), longs, len(bad), bad[:12]))
    wl = os.path.join(source, WIDTH2_LIST)
    listed = width2_rows(open(wl, errors="replace").read()) if os.path.isfile(wl) else []
    bad = r18_bad(listed, tests) if rc == 0 else ["ctest --show-only failed (%d)" % rc]
    check(not bad, "R18 every row of %s is a registered, non-measure GPU row at half the card, and every half-card row "
          "is listed (%d listed; %d not: %s)" % (WIDTH2_LIST, len(listed), len(bad), bad[:12]))
    bad = r19_bad(tests) if rc == 0 else ["ctest --show-only failed (%d)" % rc]
    check(not bad, "R19 a bash script runs under bash: no row hands a bash-shebang script to sh / dash (registered COMMAND "
          "bash) (%d under sh: %s)" % (len(bad), bad[:12]))
    r20_files = {}
    for root, _, names in os.walk(os.path.join(source, "tests")):
        for n in names:
            if n.endswith((".cpp", ".h", ".hpp")):
                fp = os.path.join(root, n)
                r20_files[os.path.relpath(fp, source)] = open(fp, errors="replace").read()
    bad = r20_bad(r20_files)
    check(not bad, "R20 a test sets the Streaming pace only through enginetest::StreamingPace, which gives Complete back "
          "(%d by hand: %s)" % (len(bad), bad[:12]))
    rp = os.path.join(source, ROUTES_PENDING)
    if not os.path.isfile(rp):
        check(False, "R16 %s exists (the routes ratchet)" % ROUTES_PENDING)
    elif rc == 0:
        pend16 = routes_pending(open(rp, errors="replace").read())
        new, stale, malformed = r16_bad(tests, r16_declares(r16_fixture_sources(source)), pend16)
        check(not new and not stale and not malformed,
              "R16 every gi.* / rtreflect.* engine row declares its route in its fixture or the ratchet (%d listed; %d NEW "
              "without: %s; %d stale - drop them: %s; %d malformed: %s)" % (len(pend16), len(new), new[:24], len(stale),
                                                                           stale[:24], len(malformed), malformed[:24]))
        bad16b = r16b_bad(tests, r16b_texts(r16_fixture_sources(source)), pend16)
        check(not bad16b, "R16b every `integrate` declaration (code or listed) names a binary that turns the rays off - "
              "the integrate runs only where a scene does not trace (%d not: %s)" % (len(bad16b), bad16b[:24]))
        mb, base16 = _base_pending(source, "routes_pending.txt")
        grown = [] if base16 is None else sorted(set(pend16) - set(x.split()[0] for x in base16))
        check(not grown, "R16 the ratchet never loosens: routes_pending.txt lists no name its copy at the merge-base with "
              "main (%s) does not (%s)" % ((mb or "none")[:9] if base16 is not None else "no copy there: the lane that "
                                            "writes it", grown[:8]))
    inspect = []
    for root in ("src", os.path.join("irisgl", "mirror")):
        for dirpath, _dirs, names in os.walk(os.path.join(source, root)):
            for n in names:
                if n.endswith((".cpp", ".h")):
                    f = os.path.join(dirpath, n)
                    if "EngineInspect.h" in open(f, errors="replace").read():
                        inspect.append(os.path.relpath(f, source))
    check(not inspect, "R11 no host source includes jahshaka/engine/EngineInspect.h (the fixtures' door): %s" % inspect[:8])
    if FAILURES:
        print("source.testing_rules: FAILED (%d)" % len(FAILURES))
        return 1
    print("source.testing_rules: PASSED")
    return 0


def trim_lines(lines, tests):
    """(kept lines, dropped names): frames_pending.txt's lines minus every EXACT name r7_bad calls stale (declares
    FRAMES now, or is no row)."""
    names = [l.split("#", 1)[0].strip() for l in lines]
    _new, stale = r7_bad(tests, [n for n in names if n])
    drop = set(stale)
    return [l for l, n in zip(lines, names) if not (n and n in drop)], drop


def trim_frames_pending(source, build):
    """THE RATCHET TRIMMED BY WHAT IS DECLARED (the lead, B4's read): frames_pending.txt loses every name whose row now
    declares JAHSHAKA_TEST_FRAMES at the tip (ctest --show-only=json-v1) or is no longer registered — EXACT names, never a
    hand list or a prefix match (B4's hand list missed distortion.engine, engine.particles_pfx2, vr.session and vr.warmup:
    each a prefix of a sibling). Comments stay; nothing is ever added. Prints what it dropped; returns 0."""
    spec = importlib.util.spec_from_file_location("gs", os.path.join(source, "scripts", "gate-scope.py"))
    gs = importlib.util.module_from_spec(spec); spec.loader.exec_module(gs)
    raw, rc = gs.gate_graph.ctest_inventory(build)
    if rc != 0:
        print("trim: ctest --show-only failed (%d) — nothing written" % rc); return 1
    tests = json.loads(raw or "{}").get("tests", [])
    path = os.path.join(source, "tests", "hygiene", "frames_pending.txt")
    kept, drop = trim_lines(open(path, errors="replace").read().splitlines(), tests)
    open(path, "w").write("\n".join(kept) + "\n")
    print("trim: dropped %d name(s) that declare FRAMES or are gone: %s" % (len(drop), " ".join(sorted(drop))))
    return 0


if __name__ == "__main__":
    if sys.argv[1:2] == ["--trim-frames-pending"]:
        sys.exit(trim_frames_pending(os.path.abspath(sys.argv[2]), os.path.abspath(sys.argv[3])))
    if len(sys.argv) < 3:
        print(__doc__)
        sys.exit(2)
    sys.exit(main(os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])))
