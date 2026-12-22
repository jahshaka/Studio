#!/usr/bin/env python3
"""row_boots.py <build> [--warm -- <command...>] - THE ROWS-TO-WARM-UPS LAW, ONE HOME BESIDE THE ROWS (URGENT #261, the lead's
ruling 2026-11-30: the law lived in the lead's spec.py alone, so a row run by hand through `rig.sh run` met a cold engine-off/on
or app-off/on cache - fresh_home.sh refused, and the agent ordered the warm-ups by hand: 16 sightings in two days, DEV 166).
The lead's spec.sh and this tree's rig.sh both ask HERE which warm-up boots rows need; neither keeps a copy.

THE LAW (each row from its registration, ctest's json-v1 listing): a row named in <build>/tests/test-cold-rows.txt needs
cold-on; a row of class app / selftest / vr the app pair (app-off, app-on); class engine the engine pair; no class: none, unless
its command seeds a home from a shared cache (fresh_home.sh --warm / --promote: the engine pair with `--cache engine`, else the
app pair); any other class both pairs. A row's JAH_BOOTS property adds the boots whose product it reads. A row needs the boots
of every row ctest runs WITH it (its fixtures' setups and cleanups, transitively). A row the listing does not name: both pairs,
never cold-on. Boots come in the warm-up's order.

  row_boots.py <build>            the rows on stdin (none: every registered row) -> one JSON line
                                  {"boots": [the boots they need] | null, "rows": {row: [its boots]}}; "boots" null = the
                                  listing cannot be read (then every boot is warmed). exit 0; 2 no listing.
  row_boots.py --warm -- <cmd>    INSIDE A HOLD (rig.sh run): the rows <cmd> runs (a `ctest` in it: its selection, ctest -N;
                                  a `row-env.sh <build> <row> --run`: that row), the boots they need warmed by the tree's own
                                  scripts/warm-app-cache.sh --only <boots> (cold-on narrowed by --cold-of to the cold rows
                                  the run reaches; warm: it says so and boots nothing; cold: it boots
                                  them now, nested in the hold, before any row) - then <cmd> is run. The cache root the rows
                                  read: JAH_SHADER_CACHE_ROOT when set, else the root the tree's warm-up recorded
                                  (<build>/tests/.shadercache-root, fresh_home.sh's own rule). A warm-up that fails or refuses:
                                  its exit, its one line to run, and no row run. It BUILDS NOTHING (JAH_BUILT_FIRST to the
                                  warm-up): its binaries were built by --build-first before the hold.
  row_boots.py --build-first -- <cmd>   BEFORE A LONG HOLD (rig.sh run; the lead's ruling 27 (b)): when the rows <cmd> runs
                                  need any boot (a command that names no row: --warm's both pairs), the warm-up's binaries
                                  (the app, jahlab) built under the box's place (row_targets.ensure) - never inside the
                                  card's hold. exit 0, 2 a build failed.
  row_boots.py --warm-only -- <cmd>   BEFORE A SHORT HOLD (rig.sh run --short): the same warm-up, then exit with its code -
                                  <cmd> not run. A short hold holds only its row (P1-NRC1-S5: a cold warm-up inside a --short 60
                                  hold held the card 111 s, an OVERRUN charged to its caller); the cold boots each take the
                                  card themselves, as warm-app-cache.sh does."""
import json
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import row_targets  # noqa: E402

BOOTS = ("app-off", "app-on", "engine-off", "engine-on", "cold-on")
APP_BOOTS, ENGINE_BOOTS = ("app-off", "app-on"), ("engine-off", "engine-on")


def cold_rows(build):
    """{row: its directory} of <build>/tests/test-cold-rows.txt (each primes its own cold cache)."""
    try:
        with open(os.path.join(build, "tests", "test-cold-rows.txt"), errors="replace") as f:
            return {ln.split("\t")[0]: (ln.rstrip("\n").split("\t") + [""])[1] for ln in f if ln.strip()}
    except OSError:
        return {}


def boots_app(bd, rows, doc, boots):
    """True when a warm-up of `boots` for `rows` boots the app: an app boot, or a cold row the engine's suite did not register
    (its directory is not under tests/irisgl: warm-app-cache.sh's own rule); the listing unread: yes."""
    if boots is None or any(b in APP_BOOTS for b in boots):
        return True
    cold = cold_rows(bd) if "cold-on" in boots else {}
    return any("/tests/irisgl/" not in cold[r] + "/" for r in (cold_of(bd, rows, doc) if cold else ()))


def cold_of(build, rows, doc):
    """The COLD rows a run of `rows` reaches - each row and every row ctest runs with it - sorted: the only ones its cold-on
    boot primes (REDS-C2: a hold of one row primed all 37, ~4 min of card)."""
    pulls = row_targets.pulls(doc)
    return sorted(set(cold_rows(build)) & (set(rows) | {m for r in rows for m in pulls.get(r, ())}))


def row_boots(build, doc=None):
    """{row: (boots...)} from the build's registration, or None when ctest cannot list it."""
    doc = doc if doc is not None else row_targets.ctest_doc(build)
    if doc is None:
        return None
    cold = cold_rows(build)
    out = {}
    for t in doc.get("tests", []):
        props = {p["name"]: p["value"] for p in t.get("properties", [])}
        cls, cmd = props.get("JAH_CLASS"), " ".join(t.get("command") or [])
        if t["name"] in cold:
            b = ("cold-on",)
        elif cls in ("app", "selftest", "vr"):
            b = APP_BOOTS
        elif cls == "engine":
            b = ENGINE_BOOTS
        elif cls is None:
            seeds = "fresh_home.sh" in cmd and re.search(r"\s--(warm|promote)\b", cmd)
            b = () if not seeds else ENGINE_BOOTS if re.search(r"--cache\s+engine\b", cmd) else APP_BOOTS
        else:
            b = APP_BOOTS + ENGINE_BOOTS
        # A ROW THAT READS A WARM-UP's PRODUCT NAMES THE BOOT (JAH_BOOTS, beside its class's): source.shaders_spirv_valid
        # validates the app-off boot's permutation dump and has no class (SHIP-CUT-2, 2026-11-03)
        jb = props.get("JAH_BOOTS")
        if jb:
            want = set(jb if isinstance(jb, list) else str(jb).split(";"))
            b = tuple(x for x in BOOTS if x in want or x in b)
        out[t["name"]] = b
    pulls = row_targets.pulls(doc)
    return {n: tuple(x for x in BOOTS if x in b or any(x in out.get(m, ()) for m in pulls.get(n, ()))) for n, b in out.items()}


def boots_for(rows, rb):
    """The boots `rows` need, in the warm-up's order: () none; None = every boot (`rb` None: the listing unread)."""
    if rb is None:
        return None
    need = set()
    for r in rows:
        need.update(rb.get(r, APP_BOOTS + ENGINE_BOOTS))   # a row the listing does not name: both pairs, never a cold row
    return tuple(b for b in BOOTS if b in need)


def rows_of(cmd, cwd):
    """(build dir, the rows `cmd` runs): a `ctest` in it (its --test-dir, its selection) or a `row-env.sh <build> <row>`."""
    words = [str(w) for w in cmd]
    for k, w in enumerate(words):
        base = os.path.basename(w)
        if base == "ctest":
            args, bd = words[k + 1:], cwd
            for j, a in enumerate(args):
                if a == "--test-dir" and j + 1 < len(args):
                    bd = os.path.join(cwd, args[j + 1])
                elif a.startswith("--test-dir="):
                    bd = os.path.join(cwd, a.split("=", 1)[1])
            return bd, row_targets._ctest_rows(bd, args)
        if base == "row-env.sh" and k + 2 < len(words) and "--run" in words[k + 3:]:   # (without --run it only prints)
            return os.path.join(cwd, words[k + 1]), [words[k + 2]]
    return None, []


def needs(cmd, cwd):
    """(build dir, rows, the ctest listing, the boots they need - () none, None the listing unread) of `cmd`'s rows"""
    bd, rows = rows_of(cmd, cwd)
    if not rows:
        return bd, rows, None, ()
    doc = row_targets.ctest_doc(bd)
    return bd, rows, doc, boots_for(rows, row_boots(bd, doc) if doc is not None else None)


def build_of(cmd, cwd):
    """THE BUILD A COMMAND THAT NAMES NO ROW BOOTS (a script: SERVER-UPG-7's final read, 43 of the spool's 172 card jobs): the
    first of its words that is a path inside a build the warm-up can boot (build.ninja above it and the app or jahlab in its
    bin/: a measuring script's jahlab), else this tree's own build-linux if it is one; None when neither (a toy or a foreign
    build: nothing to warm)."""
    def bootable(bd):
        return bool(bd) and any(os.path.exists(os.path.join(bd, "bin", e)) for e in ("Jahshaka", "jahlab"))
    for w in (str(x) for x in cmd):
        p = w if os.path.isabs(w) else os.path.join(cwd, w)
        bd = row_targets._build_dir_of(p) if os.path.exists(p) else None
        if bootable(bd):
            return bd
    own = os.path.join(os.path.dirname(HERE), "build-linux")
    return own if os.path.isfile(os.path.join(own, "build.ninja")) and bootable(own) else None


def build_first(cmd, cwd):
    """THE WARM-UP's BUILD, BEFORE THE CARD's HOLD (the lead's ruling 27 (b), FINAL-READ-641a4a2b9.md R1: the warm-up rig.sh
    asks inside its hold built its binaries there - a build place asked, on a full box WAITED for, with the card held and idle):
    when the rows of `cmd` need any boot, what warm-app-cache.sh keys on (jahlab, the startup pass's generated id) and boots
    (jahlab, and the app when an app boot is due) is built here
    (row_targets.ensure, under the box's place), and the warm-up inside the hold is told so (JAH_BUILT_FIRST: it builds
    nothing). rc 0 built or nothing to build, 2 a build failed."""
    bd, rows, doc, boots = needs(cmd, cwd)
    if bd is None:   # (a command that names no row: warm()'s branch - it warms both pairs at build_of's build, so their
        # binaries are built HERE, never booted stale under JAH_BUILT_FIRST: SERVER-UPG-7's FINAL-READ-e0d94e83e)
        bd = build_of(cmd, cwd)
        boots = APP_BOOTS + ENGINE_BOOTS if bd else ()
    if boots == ():
        return 0
    names = (["Jahshaka"] if boots_app(bd, rows, doc, boots) else []) + ["jahlab"]
    exes = [e for e in (os.path.join(bd, "bin", n) for n in names) if os.path.exists(e)]
    if not exes:   # (none there: nothing of this build to check - the warm-up says what it lacks, as before)
        return 0
    ok, lines = row_targets.ensure(exes + [os.path.join(bd, "generated", "jah_startup_pass_id.h")], cwd)
    for ln in lines:
        print(f"rig.sh: the warm-up's binaries, before the hold - {ln}", flush=True)
    return 0 if ok else 2


def warm(cmd, cwd, where="inside this hold, before any row (URGENT #261; a cold boot runs now, nested in the hold)", built=False):
    """The warm-up the rows of `cmd` need, run before them (rc 0: warm now, or nothing to warm). `built`: its binaries were
    built before the hold (build_first) - the warm-up builds nothing."""
    bd, rows, doc, boots = needs(cmd, cwd)
    if bd is None:   # (a command that names no row - a script, no ctest, no row-env.sh: BOTH PAIRS, never cold-on, boots_for's
        # rule for a row it cannot name; fresh_home.sh --warm refuses a cache cold at the build's key - SERVER-UPG-7's final read)
        bd = build_of(cmd, cwd)
        if bd is None:
            print("rig.sh: the command names no row and no build - no warm-up asked", flush=True)
            return 0
        boots = APP_BOOTS + ENGINE_BOOTS
        print(f"rig.sh: the command names no row (no ctest, no row-env.sh): both boot pairs warmed for {bd}, no cold-on", flush=True)
    if boots == ():
        return 0
    # cold-on FOR THE COLD ROWS THIS RUN REACHES (--cold-of), never every cold row of the tree; the listing unread: every one
    narrow = ["--cold-of", ",".join(cold_of(bd, rows, doc))] if boots and "cold-on" in boots else []
    boots = boots or BOOTS
    env = dict(os.environ, **({"JAH_BUILT_FIRST": "1"} if built else {}))
    if "JAH_SHADER_CACHE_ROOT" not in env:
        try:
            with open(os.path.join(bd, "tests", ".shadercache-root"), errors="replace") as f:
                root = f.readline().strip()
        except OSError:
            root = ""
        if root:
            env["JAH_SHADER_CACHE_ROOT"] = root
    print(f"rig.sh: the rows to run ({len(rows)}) need the warm-up {', '.join(boots)} - asked {where}", flush=True)
    rc = subprocess.run([os.path.join(HERE, "warm-app-cache.sh"), bd, "--only", ",".join(boots)] + narrow, env=env,
                        cwd=cwd).returncode
    if rc:
        print(f"rig.sh: the warm-up ended {rc} (its line above) - no row run", flush=True)
    return rc


def main(argv):
    if argv[:1] == ["--warm-only"]:
        cmd = argv[2:] if argv[1:2] == ["--"] else argv[1:]
        if not cmd:
            print(__doc__, file=sys.stderr)
            return 64
        return warm(cmd, os.getcwd(), "BEFORE the short hold (its cold boots each take the card themselves)")
    if argv[:1] == ["--build-first"]:
        cmd = argv[2:] if argv[1:2] == ["--"] else argv[1:]
        if not cmd:
            print(__doc__, file=sys.stderr)
            return 64
        return build_first(cmd, os.getcwd())
    if argv[:1] == ["--warm"]:
        cmd = argv[2:] if argv[1:2] == ["--"] else argv[1:]
        if not cmd:
            print(__doc__, file=sys.stderr)
            return 64
        rc = warm(cmd, os.getcwd(), built=True)   # (rig.sh ran --build-first before the hold)
        if rc:
            return rc
        sys.stdout.flush()
        os.execvp(cmd[0], cmd)
    if len(argv) != 1:
        print(__doc__, file=sys.stderr)
        return 64
    rows = [ln.strip() for ln in sys.stdin if ln.strip()]
    rb = row_boots(argv[0])
    if rb is None:
        print(json.dumps({"boots": None, "rows": {}}))
        return 2
    print(json.dumps({"boots": list(boots_for(rows or list(rb), rb)), "rows": {r: list(rb.get(r, APP_BOOTS + ENGINE_BOOTS))
                                                                                 for r in (rows or rb)}}, sort_keys=True))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
