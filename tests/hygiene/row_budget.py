#!/usr/bin/env python3
"""THE BUDGET LAW — A ROW IS A SECONDS-LONG GUARD (DOCS/PROCESS.md, Testing; TESTING-SIMPLE): its ONE definition.

ONE RULE: every kept guard — every registered row but a `measure` row — is held against its class's budget at its price: a
fixture or a CPU row 10 s, an app row (CLASS app|vr|selftest, a pool) 60 s, a sanitizer row (`*_asan`: a guard's instrumented
twin, URGENT #59) 60 s, a SESSION row (JAH_VERDICTS) 60 s with each verdict `<row>::<v>` at its own class's budget. A guard over its budget is rewritten to its budget, split (a pool by its arms), or labelled `measure`
(tests/CMakeLists.txt's JAH_MEASURE_ROWS: a guard of a named behaviour is never deleted for its price) — never excused.

THE JUDGE IS THE BUILD SERVER's PRICE STEP (TEST-COST-1 call 5): after every card job it works out this box's prices from the
run records and calls `over(tests, prices)` of THE TREE THE JOB RAN; a row over is a `WARN price:` line in a land job for a
row the lane added or changed, an `OVER` line otherwise - never a verdict: the budgets are judged at a stage's close. A price is box data, never a file of the tree.

source.row_budget_law runs `row_budget.py --self-test`: the rule fed violations (a law that cannot fail guards nothing); no
prices, no build.
"""
import sys

BUDGET = {"app": 60.0, "vr": 60.0, "selftest": 60.0}       # every other class (engine, a CPU row): 10 s
SANITIZER = 60.0   # a sanitizer row (`*_asan`, URGENT #59): the instrumented run of a guard, its own class
# A SESSION (TEST-COST-1 B2, call 9: irisgl/tests/support/session.sh; jah_gpu_row VERDICTS -> JAH_VERDICTS): the row 60 s, and EACH
# VERDICT held to the budget its proof's class gives a row (an engine fixture's 10 s, a jahlab session's 60 s) by its own
# price `<row>::<v>` (the server's price of the verdict record's own seconds) - "a fixture under its 10-s class budget" per proof
SESSION = 60.0
FAILURES = []


def check(ok, what):
    print(("  ok: " if ok else "  FAIL: ") + what)
    if not ok:
        FAILURES.append(what)


def unsets_display(props):
    """The row runs with no display (irisgl/tests/cmake/rows.cmake jah_no_display: DISPLAY=unset: in ENVIRONMENT_MODIFICATION) -
    a CPU row: a Vulkan engine cannot boot without one."""
    env = props.get("ENVIRONMENT_MODIFICATION") or []
    env = [env] if isinstance(env, str) else env
    return any(str(e).startswith("DISPLAY=unset:") for e in env)


def budget_of(name, props, cmd=()):
    """A SESSION row (JAH_VERDICTS) 60 s; every other row its class's (class_budget)."""
    return SESSION if props.get("JAH_VERDICTS") else class_budget(name, props, cmd)


def class_budget(name, props, cmd=()):
    """An app row: CLASS app|vr|selftest, a pool, or a row whose command starts the app (a harness or a headless app row
    registered by plain add_test) or a jahlab SESSION (PHOTON-7 stage 1: the lab's rows are CLASS engine - the boot
    declaration TIER/NEEDS is the Studio app's, a lab script sets its own tiers - but a session is an app process: Qt,
    the engine, a scene built and the whole chain); every other row 10 s. A jahlab row that runs with NO DISPLAY is not a
    session (PHOTON-7 stage 1's read F6: lab.envs_build's `--env-check` is CPU work) and keeps the 10 s."""
    if name.startswith("pool.") or any(str(c).endswith("/bin/Jahshaka") for c in cmd):
        return 60.0
    if name.endswith("_asan") or "_asan." in name:
        return SANITIZER
    if any(str(c).endswith("/jahlab") for c in cmd) and not unsets_display(props):
        return 60.0
    return BUDGET.get(props.get("JAH_CLASS") or "", 10.0)


def over(tests, prices):
    """[(row, price, budget)] of the guards over their budgets. `tests`: ctest's json-v1 `tests`."""
    out = []
    for t in tests:
        p = {x["name"]: x["value"] for x in t.get("properties", [])}
        labels = p.get("LABELS") or []
        labels = [labels] if isinstance(labels, str) else labels
        if "measure" in labels:
            continue
        b = budget_of(t["name"], p, t.get("command") or ())
        if t["name"] in prices and prices[t["name"]] > b:
            out.append((t["name"], prices[t["name"]], b))
        vs = p.get("JAH_VERDICTS") or []
        for v in (vs.split(";") if isinstance(vs, str) else vs):   # a session's verdicts, each at its own class's budget
            vb, key = class_budget(t["name"], p, t.get("command") or ()), "%s::%s" % (t["name"], v)
            if key in prices and prices[key] > vb:
                out.append((key, prices[key], vb))
    return sorted(out, key=lambda x: -x[1])


def main():
    T = lambda n, cmd=(), **p: {"name": n, "command": list(cmd),
                                "properties": [{"name": k, "value": v} for k, v in p.items()]}
    lab = ("sh", "/t/gi/walk.sh", "/b/bin/jahlab", "/b/work")
    synth = [T("f.slow", JAH_CLASS="engine"), T("a.slow", JAH_CLASS="app"), T("a.ok", JAH_CLASS="app"),
             T("m.long", JAH_CLASS="engine", LABELS=["measure"]), T("pool.p", JAH_CLASS="app"), T("lint"),
             T("l.ok", lab, JAH_CLASS="engine"), T("l.slow", lab, JAH_CLASS="engine"),
             T("l.cpu", ("sh", "/t/lab/envs_build.sh", "/b/bin/jahlab"),
               ENVIRONMENT_MODIFICATION=["DISPLAY=unset:", "WAYLAND_DISPLAY=unset:"]),
             T("s.ok_asan", JAH_CLASS="engine"), T("s.slow_asan", JAH_CLASS="engine"), T("s_asan.part1", JAH_CLASS="engine"),
             T("x.fix", ("bash", "/t/hdr/drag_session.sh", "/b/bin/test_x"), JAH_CLASS="engine", JAH_VERDICTS="drag;rest"),
             T("x.lab", lab, JAH_CLASS="engine", JAH_VERDICTS=["walk", "k14"]),
             T("x.big", ("bash", "/t/x.sh"), JAH_CLASS="engine", JAH_VERDICTS="a;b")]
    got = [n for n, _, _ in over(synth, {"f.slow": 12, "a.slow": 61, "a.ok": 59, "m.long": 500, "pool.p": 59,
                                         "lint": 11, "l.ok": 40, "l.slow": 61, "l.cpu": 11, "s.ok_asan": 59,
                                         "s.slow_asan": 61, "s_asan.part1": 30,
                                         "x.fix": 21, "x.fix::drag": 12, "x.fix::rest": 9,
                                         "x.lab": 44, "x.lab::walk": 12, "x.lab::k14": 30, "x.big": 61, "x.big::a": 5})]
    print("the rule catches (synthetic):")
    check(sorted(got) == ["a.slow", "f.slow", "l.cpu", "l.slow", "lint", "s.slow_asan", "x.big", "x.fix::drag"],
          "a fixture over 10 s, an app row "
          "over 60 s, a jahlab session over 60 s, a CPU row over 10 s, a jahlab CPU row (no display) over 10 s and a "
          "sanitizer row over 60 s are red; an app row under 60 s, a jahlab session under 60 s, a pool under 60 s, a "
          "sanitizer row under 60 s (a part too) and a measure row are not; A SESSION (call 9): the row at 21 s within its "
          "60 s but its 12-s fixture verdict OVER its 10 s, a jahlab session's 12-s and 30-s verdicts within their 60 s, a "
          "session row over 60 s red (%s)" % got)
    print("source.row_budget_law: %s" % ("FAILED (%d)" % len(FAILURES) if FAILURES else "PASSED"))
    return 1 if FAILURES else 0


if __name__ == "__main__":
    if sys.argv[1:] != ["--self-test"]:
        print(__doc__)
        sys.exit(2)
    sys.exit(main())
