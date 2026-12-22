#!/usr/bin/env python3
"""tooling.runlog_facts - WHAT A RUN RECORD MUST SAY FOR A PRICE TO BE TRUSTED, AND WHAT gate_runlog.py REFUSES (a fake ctest's
verbose stream, no GPU, no build, a scratch HOME and run-log dir):
  (1) a ctest `--test-dir` (and `--test-dir=<d>`) is REFUSED by name, exit 2, nothing recorded (DEV_ERRORS 52: gate_runlog runs
      ctest inside --build; three holds were void);
  (2) two calls started together get two run ids, each carrying its pid (URGENT #209: two solo calls in one second shared
      20261122T115627-1c3544dd9, and the price reader read neither as solo);
  (3) `inframe` is the SUM of a row's engine RESULT lines `inframe-compiles <n>` (TEST-COST-1 stage A, the lead's call 12: a
      result, never a log line) - one printed past the 256-KB output cap too; Ogre's log lines (` - its shader COMPILED in the
      frame`, a warm PSO-only line) count NOTHING; a row of <build>/tests/test-cold-rows.txt is `coldRow` (DEV_ERRORS 49: six
      rows priced from half-cold runs); and THE COLD JUDGE (c): a TIMEOUT of a row NOT declared COLD whose run compiled in its
      frames is NO VERDICT (`compiled <n> shaders in its frames`), recorded so; inframe 0 is a red; a COLD row's in-frame
      compiles never make it one; the retry's (JAH_ROW_RETRY) TIMEOUT is a verdict only when its frames compiled nothing - one
      that compiled again is NO VERDICT, `still cold on its retry` (a TIMEOUT promotes nothing: a red is a result at a WARM input);
  (4) `load` is the box's 1-minute load over the row ($JAH_LOADAVG_FILE's 42.5 here) and `ncpu` our CPUs (the affinity);
  (5) the cap edge (gate_runlog.no_verdict) reads the box's price table, $JAH_ROW_PRICES: unset = no prices, the cap edge never
      fires; a fed table: a row priced at least CAP_EDGE of its cap is NO VERDICT at its TIMEOUT, a cheaper one a red;
  (6) a SESSION's verdicts (TEST-COST-1 B2): irisgl/tests/support/session.sh's own lines become one record per declared verdict
      (PASS, FAIL, CRASH begun-not-ended, NOTRUN behind, NOTRUN never begun, an undeclared one flagged; its span's LAW lines
      and its seconds), a session row read PASSED with a verdict that did not pass is FAIL, and session_end fails a declared
      verdict its script never reached; A RED OUTSIDE EVERY VERDICT is recorded on the row (a FAIL line between verdicts, a red
      exit no verdict explains);
  (7) THE ONE-BOOT SESSION RUNNER (irisgl/tests/support/session_run.py, the lead's rulings 2026-12-08): a verdict that HANGS past its
      cap is killed - TIMEOUT - and one that CRASHES is CRASH, and each time the process RESTARTS for the verdicts after it
      (each still gets its own result), the passed ones handed over (JAH_SESSION_PASSED) so a dependant still runs; its guard is
      twice the verdict's class budget (row_budget.class_budget: an engine fixture 20 s, its sanitizer twin 120 s).
usage: runlog_facts.py <the tree's scripts/gate_runlog.py> <the tree's irisgl/tests/support/session.sh>
       <the tree's irisgl/tests/support/session_run.py> (each named on the command line: the selector reaches the row from them)"""
import glob
import json
import os
import subprocess
import sys
import tempfile

runlog = os.path.abspath(sys.argv[1])
fails = []


def want(cond, what):
    print("  %s %s" % ("ok  " if cond else "FAIL", what), flush=True)
    if not cond:
        fails.append(what)


def records(runs):
    out = []
    for fn in glob.glob(os.path.join(runs, "*.jsonl")):
        out += [json.loads(l) for l in open(fn)]
    return out


with tempfile.TemporaryDirectory(prefix="runlog-facts-") as tmp:
    filler = "".join("1: filler line %06d %s\n" % (i, "x" * 60) for i in range(4500))   # ~320 KB: past OUTPUT_CAP
    stream = os.path.join(tmp, "stream.txt")
    with open(stream, "w") as f:
        f.write("test 1\n    Start 1: fake.halfcold\n1: Test command: /bin/true\n1: Test timeout computed to be: 60\n"
                "1: Hlms: permutation 7 ('pbs', datablock 'm') built in the frame - its shader COMPILED in the frame (3.1 ms)\n"
                "1: inframe-compiles 1\n"
                + filler +
                "1: HlmsCompute: job 'Photon/Gather' parsed its template in the frame (12 ms)\n"
                "1: inframe-compiles 2\n"
                "1/4 Test #1: fake.halfcold ....................   Passed    1.23 sec\n"
                "test 2\n    Start 2: fake.warm\n2: Test command: /bin/true\n2: Test timeout computed to be: 60\n"
                "2: Hlms: permutation 7 ('pbs', datablock 'm') built in the frame from CACHED shader code - a PSO only\n"
                "2: Hlms: permutation 8 ('pbs', datablock 'n') built in the frame - its shader COMPILED in the frame (1 ms)\n"
                "2/4 Test #2: fake.warm ........................   Passed    0.50 sec\n"
                "test 3\n    Start 3: fake.cold\n3: Test command: /bin/true\n3: Test timeout computed to be: 60\n"
                "3: inframe-compiles 1\n"
                "3/4 Test #3: fake.cold ........................   Passed    0.70 sec\n"
                "test 4\n    Start 4: fake.warmslow\n4: Test command: /bin/true\n4: Test timeout computed to be: 60\n"
                "4: inframe-compiles 3\n"
                "4/4 Test #4: fake.warmslow ....................***Timeout  60.02 sec\n")
    fake = os.path.join(tmp, "fake-ctest")
    with open(fake, "w") as f:
        f.write("#!/bin/sh\ncat '%s'\n" % stream)
    os.chmod(fake, 0o755)
    os.makedirs(os.path.join(tmp, "tests"))
    with open(os.path.join(tmp, "tests", "test-cold-rows.txt"), "w") as f:
        f.write("fake.cold\t/x\t\tcmd\n")
    with open(os.path.join(tmp, "loadavg"), "w") as f:
        f.write("42.50 40.00 30.00 3/900 12345\n")

    def call(runs, *ctest):
        env = dict(os.environ, HOME=tmp, JAH_RUN_LOG_DIR=runs, JAH_LOADAVG_FILE=os.path.join(tmp, "loadavg"))
        return subprocess.Popen([sys.executable, runlog, "run", "--tier", "spec", "--lane", "tooling", "--build", tmp, "--",
                                 *ctest], cwd=tmp, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)

    # (1) --test-dir refused by name, nothing recorded
    for form in (["--test-dir", "build-linux"], ["--test-dir=build-linux"]):
        r1 = os.path.join(tmp, "runs-td")
        p = call(r1, fake, *form)
        out = p.communicate()[0]
        want(p.returncode == 2 and "REFUSED" in out and repr(form[0]) in out and "DEV_ERRORS 52" in out and not records(r1),
             "(1) %s is refused by name, exit 2, nothing recorded (rc %d: %s)" % (" ".join(form), p.returncode, out.strip()[:160]))

    # (2) two calls together: two run ids, each with its pid
    r2 = os.path.join(tmp, "runs-two")
    a, b = call(r2, fake), call(r2, fake)
    a.communicate(), b.communicate()
    ids = {r["run"] for r in records(r2)}
    want(len(ids) == 2 and {i.rsplit("-p", 1)[-1] for i in ids} == {str(a.pid), str(b.pid)},
         "(2) two calls started together: two run ids, each ending -p<its pid> (%s)" % sorted(ids))

    # (3) + (4) the price's facts on each record
    rec = {r["suite"]: r for r in records(r2) if r["run"].endswith("-p%d" % a.pid)}
    h, w, c = rec.get("fake.halfcold", {}), rec.get("fake.warm", {}), rec.get("fake.cold", {})
    want(h.get("inframe") == 3 and "coldRow" not in h,
         "(3) a half-cold row: inframe 3 - its two result lines summed (1, and 2 printed past the 256-KB cap), Ogre's log lines "
         "beside them counting nothing (%s)" % h.get("inframe"))
    want(w.get("inframe") == 0, "(3) a row with Ogre's log lines (a PSO-only one, a COMPILED one) and no result line: inframe 0 - "
         "a log line is never read (%s)" % w.get("inframe"))
    ws = rec.get("fake.warmslow", {})
    want(ws.get("verdict") == "TIMEOUT" and ws.get("inframe") == 3
         and str(ws.get("no_verdict", "")).startswith("compiled 3 shaders in its frames"),
         "(3c) a warm row that compiled 3 in its frames and TIMED OUT is recorded NO VERDICT, naming them (%s, %s)"
         % (ws.get("inframe"), ws.get("no_verdict")))
    want(c.get("inframe") == 1 and c.get("coldRow") is True,
         "(3) a row declared in tests/test-cold-rows.txt is coldRow (%s, %s)" % (c.get("inframe"), c.get("coldRow")))
    aff = len(os.sched_getaffinity(0))
    want(all(x.get("load") == 42.5 and x.get("ncpu") == aff for x in (h, w, c)),
         "(4) load 42.5 from the load file over each row, ncpu %d (our affinity) (%s)"
         % (aff, [(x.get("load"), x.get("ncpu")) for x in (h, w, c)]))

    # (5) THE CAP EDGE READS THE BOX's PRICE TABLE (TEST-COST-1 stage D, call 6): $JAH_ROW_PRICES - a row priced at least
    #     CAP_EDGE of its cap is no verdict when it TIMES OUT there; unset = no prices, the cap edge never fires
    import importlib.util
    spm = importlib.util.spec_from_file_location("gate_runlog_toy", runlog)
    grl = importlib.util.module_from_spec(spm)
    spm.loader.exec_module(grl)
    for k in ("JAH_ROW_COLD", "JAH_ROW_RETRY", "JAH_ROW_PRICES"):
        os.environ.pop(k, None)
    grl._PRICES.clear()
    want(grl.no_verdict("toy.edge", 60.0) is None and grl.prices() == {},
         "(5) no price table: a TIMEOUT at its cap is a verdict (the cap edge never fires) (%s)" % grl.no_verdict("toy.edge", 60.0))
    # (3c) THE COLD JUDGE (c): a warm row's in-frame compiles make its TIMEOUT no verdict; none - a red; a COLD row's - a red
    #      (its compiles are its subject: (a), the stamp, alone judges it); the retry's TIMEOUT is a verdict
    c3, c0, cc = (grl.no_verdict("toy.warm", 60.0, 3, False), grl.no_verdict("toy.warm", 60.0, 0, False),
                  grl.no_verdict("toy.cold", 60.0, 3, True))
    os.environ["JAH_ROW_RETRY"] = "1"
    cr, cr0 = grl.no_verdict("toy.warm", 60.0, 3, False), grl.no_verdict("toy.warm", 60.0, 0, False)
    os.environ.pop("JAH_ROW_RETRY")
    want(bool(c3) and c3.startswith("compiled 3 shaders in its frames") and c0 is None and cc is None
         and bool(cr) and cr.startswith("still cold on its retry: compiled 3 shaders") and cr0 is None,
         "(3c) a TIMEOUT: a warm row that compiled 3 in its frames is NO VERDICT; 0 compiles a red; a COLD row's 3 a red; the "
         "retry that compiled 3 AGAIN is NO VERDICT (still cold: a TIMEOUT promoted nothing); the retry that compiled 0 a red "
         "(%s; %s; %s; %s; %s)" % (c3, c0, cc, cr, cr0))
    table = os.path.join(tmp, "prices.txt")
    with open(table, "w") as fh:
        fh.write("# env toy\ntoy.edge 50.0 v run\ntoy.small 10.0 v run\n")
    os.environ["JAH_ROW_PRICES"] = table
    grl._PRICES.clear()
    edge, small = grl.no_verdict("toy.edge", 60.0), grl.no_verdict("toy.small", 60.0)
    want(bool(edge) and edge.startswith("cap edge: priced 50 s") and small is None,
         "(5) a table: a row priced 50 s timing out at its 60-s cap is NO VERDICT (cap edge), one priced 10 s is a red (%s; %s)"
         % (edge, small))

# (6) A SESSION's VERDICTS (TEST-COST-1 B2): irisgl/tests/support/session.sh's own lines, through a fake ctest, to one record per
#     DECLARED verdict (JAH_VERDICTS, read from the build's inventory): printed PASS / FAIL -> PASS / FAIL; begun and never
#     ended -> CRASH; skipped behind a verdict -> NOTRUN behind it; never begun -> NOTRUN; printed and not declared ->
#     recorded and flagged; a session row ctest read PASSED with a verdict that did not pass -> FAIL (NOTRUN is never green);
#     and session_end fails a declared verdict its script never reached
session_sh = os.path.abspath(sys.argv[2])
with tempfile.TemporaryDirectory(prefix="runlog-session-") as tmp:
    def sh(body, env=None):
        p = subprocess.run(["bash", "-c", ". '%s' %s\n%s" % (session_sh, body[0], body[1])], capture_output=True, text=True,
                           env=dict(os.environ, **(env or {})))
        return p.returncode, p.stdout
    rc1, out1 = sh(("fake.session", "verdict_run a true\nverdict_run b false\nverdict_needs d b && verdict_run d true\n"
                    "verdict_begin e; echo 'LAW e.x 3 codes'; verdict_end e PASS\nverdict_begin c\nexit 9\n"))
    rc2, out2 = sh(("fake.green", "echo 'FAIL: a fault between two verdicts'\nverdict_run a true\nexit 0\n"))
    rc4, out4 = sh(("fake.tear", "verdict_run a true\nexit 3\n"))
    rc3, out3 = sh(("fake.s3", "verdict_run a true\nsession_end\n"), {"JAH_SESSION_VERDICTS": "a,z"})
    want(rc3 == 1 and "ARM fake.s3.z FAIL 0 declared and never reached" in out3 and out3.strip().splitlines()[-1] ==
         "fake.s3: FAILED (1)", "(6) session_end: a declared verdict its script never reached is a FAIL, the last line "
         "`<row>: FAILED (1)`, exit 1 (rc %d: %s)" % (rc3, out3.strip().splitlines()[-2:]))
    stream = "".join("test %d\n    Start %d: %s\n%d: Test command: /bin/true\n%d: Test timeout computed to be: 60\n%s"
                     "%d/2 Test #%d: %s ....................   %s    1.00 sec\n"
                     % (i, i, n, i, i, "".join("%d: %s\n" % (i, l) for l in o.splitlines()), i, i, n, st)
                     for i, n, o, st in ((1, "fake.session", out1, "***Failed"), (2, "fake.green", out2, "Passed"),
                                         (3, "fake.tear", out4, "***Failed")))
    with open(os.path.join(tmp, "stream.txt"), "w") as f:
        f.write(stream)
    fake = os.path.join(tmp, "fake-ctest")
    with open(fake, "w") as f:
        f.write("#!/bin/sh\ncat '%s'\n" % os.path.join(tmp, "stream.txt"))
    os.chmod(fake, 0o755)
    with open(os.path.join(tmp, "CTestTestfile.cmake"), "w") as f:   # the inventory the facts read (gate_graph.row_facts)
        f.write('add_test(fake.session "/bin/true")\nset_tests_properties(fake.session PROPERTIES JAH_VERDICTS "a;b;c;d;f")\n'
                'add_test(fake.green "/bin/true")\nset_tests_properties(fake.green PROPERTIES JAH_VERDICTS "a;g")\n'
                'add_test(fake.tear "/bin/true")\nset_tests_properties(fake.tear PROPERTIES JAH_VERDICTS "a")\n')
    runs = os.path.join(tmp, "runs")
    subprocess.run([sys.executable, runlog, "run", "--tier", "spec", "--lane", "tooling", "--build", tmp, "--", fake], cwd=tmp,
                   env=dict(os.environ, HOME=tmp, JAH_RUN_LOG_DIR=runs), stdout=subprocess.DEVNULL, stderr=subprocess.STDOUT)
    recs = records(runs)
    got = {r["arm"]: (r["verdict"], r.get("behind"), bool(r.get("undeclared")), r.get("session"))
           for r in recs if r.get("arm")}
    want(got == {"fake.session.a": ("PASS", None, False, True), "fake.session.b": ("FAIL", None, False, True),
                 "fake.session.c": ("CRASH", None, False, True),
                 "fake.session.d": ("NOTRUN", ["fake.session.b"], False, True),
                 "fake.session.f": ("NOTRUN", None, False, True), "fake.session.e": ("PASS", None, True, True),
                 "fake.green.a": ("PASS", None, False, True), "fake.green.g": ("NOTRUN", None, False, True),
                 "fake.tear.a": ("PASS", None, False, True)},
         "(6) a session's records: PASS, FAIL, begun-not-ended CRASH, NOTRUN behind b, never begun NOTRUN, an undeclared "
         "verdict flagged - each a `session` record by its full name (%s)" % sorted(got.items()))
    rows = {r["suite"]: r for r in recs if not r.get("arm")}
    s, g = rows.get("fake.session", {}), rows.get("fake.green", {})
    want(s.get("verdicts") == ["fake.session.%s" % v for v in "abcdf"] and s.get("undeclaredVerdicts") == ["fake.session.e"],
         "(6) the row record names its declared verdicts and the undeclared one (%s; %s)"
         % (s.get("verdicts"), s.get("undeclaredVerdicts")))
    ev = [r for r in recs if r.get("arm") == "fake.session.e"]
    a = [r for r in recs if r.get("arm") == "fake.session.a"]
    want(ev and (ev[0].get("laws") or {}).get("e.x", {}).get("value") == 3.0 and a and a[0].get("seconds") is not None
         and "laws" not in a[0], "(6) a verdict keeps the LAW lines of its own span and its own seconds (%s; %s)"
         % (ev and ev[0].get("laws"), a and a[0].get("seconds")))
    want(g.get("verdict") == "FAIL" and "fake.green.g" in (g.get("failLine") or ""),
         "(6) a session row ctest read PASSED whose declared verdict never ran is FAIL (%s: %s)"
         % (g.get("verdict"), g.get("failLine")))
    t = rows.get("fake.tear", {})
    want(g.get("outside") == {"verdict": "FAIL", "why": "FAIL: a fault between two verdicts"} and t.get("verdict") == "FAIL"
         and (t.get("outside") or {}).get("verdict") == "FAIL"
         and "outside every verdict" in (t.get("outside") or {}).get("why", "") and "outside" not in s,
         "(6) A RED OUTSIDE EVERY VERDICT IS RECORDED: a FAIL line before the first verdict (%r), a red exit no verdict explains "
         "(%r); a session whose reds are its verdicts' carries none (%r)" % (g.get("outside"), t.get("outside"), s.get("outside")))

# (7) THE ONE-BOOT SESSION RUNNER: a fake fixture (each verdict: hang, crash, or pass; the passed ones it was handed are its
#     own) run through irisgl/tests/support/session_run.py at a toy's cap of 2 s - the hang killed there
session_run = os.path.abspath(sys.argv[3])
with tempfile.TemporaryDirectory(prefix="runlog-sessionrun-") as tmp:
    fix = os.path.join(tmp, "fixture.sh")
    with open(fix, "w") as f:
        f.write('#!/bin/bash\nrow=$1; shift\necho "boot ($*) handed: ${JAH_SESSION_PASSED:-none}"\n'
                'for v in "$@"; do\n'
                '  case $v in need) [[ ",$JAH_SESSION_PASSED," == *,a,* ]] || { echo "ARM $row.$v NOTRUN 0 behind $row.a"; continue; } ;; esac\n'
                '  echo "ARM-BEGIN $row.$v"\n'
                '  case $v in hang) exec sleep 30 ;; crash) kill -SEGV $$ ;; esac\n'
                '  [ $v = bad ] && { echo "ARM $row.$v FAIL 1"; red=1; continue; }\n'
                '  echo "ARM $row.$v PASS 1"\n'
                '  JAH_SESSION_PASSED=${JAH_SESSION_PASSED:+$JAH_SESSION_PASSED,}$v\n'
                'done\n'
                '[[ " $* " == *" tear "* ]] && exit 7\nexit ${red:-0}\n')
    os.chmod(fix, 0o755)
    def runner(*verdicts):
        p = subprocess.run([sys.executable, "-I", session_run, "--row", "toy.s", "--class", "engine", "--cap", "2", "--",
                            fix, "toy.s", "--", *verdicts], capture_output=True, text=True, timeout=50)
        got = {}
        for l in p.stdout.splitlines():
            w = l.split()
            if len(w) >= 3 and w[0] == "ARM":
                got.setdefault(w[1][len("toy.s."):], w[2])
        return p.returncode, got, p.stdout
    rc, got, out = runner("hang", "a", "need")
    want(rc == 1 and got == {"hang": "TIMEOUT", "a": "PASS", "need": "PASS"} and out.count("boot (") == 2,
         "(7) a verdict that HANGS is killed at its cap (TIMEOUT) and the process restarts for the verdicts after it: "
         "each its own result (%s; %d boots)" % (got, out.count("boot (")))
    rc, got, out = runner("a", "crash", "need")
    want(rc == 1 and got == {"a": "PASS", "crash": "CRASH", "need": "PASS"} and "handed: a" in out
         and "killed by signal 11" in out,
         "(7) a verdict that CRASHES is CRASH (its signal named) and the restart hands the passed verdict over, so its "
         "dependant runs (%s)" % got)
    rc, got, out = runner("a", "need")
    want(rc == 0 and got == {"a": "PASS", "need": "PASS"} and out.count("boot (") == 1 and out.splitlines()[-1] == "toy.s: PASSED",
         "(7) a clean session is ONE boot and ends `<row>: PASSED` (%s)" % got)
    rc, got, out = runner("a", "bad", "need")
    want(rc == 1 and got == {"a": "PASS", "bad": "FAIL", "need": "PASS"} and "outside every verdict" not in out,
         "(7) a verdict's own FAIL explains its process's red exit: no fault outside every verdict is printed (%s)" % got)
    rc, got, out = runner("a", "crash", "tear")
    want(rc == 1 and got == {"a": "PASS", "crash": "CRASH", "tear": "PASS"}
         and "FAIL: session_run: the process ended exit 7 outside every verdict" in out,
         "(7) a TEARDOWN fault after a restart (every verdict ended, the process exits red) is a FAIL line outside every verdict, "
         "never hidden behind the crashed verdict (%s)" % got)
    # ...AND THE RUN LOG RECORDS IT ON THE ROW (INTERFACE.md 3b; the lead judge refuses a row carrying `outside`): that
    # session's output through gate_runlog - the crashed verdict CRASH, the restart's verdict PASS, the row's `outside` the
    # teardown's FAIL line, never hidden behind the declared CRASH
    with open(os.path.join(tmp, "stream.txt"), "w") as f:
        f.write("test 1\n    Start 1: toy.s\n1: Test command: /bin/true\n1: Test timeout computed to be: 60\n"
                + "".join("1: %s\n" % l for l in out.splitlines()) + "1/1 Test #1: toy.s ....................   ***Failed    1.00 sec\n")
    with open(os.path.join(tmp, "fake-ctest"), "w") as f:
        f.write("#!/bin/sh\ncat '%s'\n" % os.path.join(tmp, "stream.txt"))
    os.chmod(os.path.join(tmp, "fake-ctest"), 0o755)
    with open(os.path.join(tmp, "CTestTestfile.cmake"), "w") as f:
        f.write('add_test(toy.s "/bin/true")\nset_tests_properties(toy.s PROPERTIES JAH_VERDICTS "a;crash;tear")\n')
    runs = os.path.join(tmp, "runs")
    subprocess.run([sys.executable, runlog, "run", "--tier", "spec", "--lane", "tooling", "--build", tmp, "--",
                    os.path.join(tmp, "fake-ctest")], cwd=tmp, env=dict(os.environ, HOME=tmp, JAH_RUN_LOG_DIR=runs),
                   stdout=subprocess.DEVNULL, stderr=subprocess.STDOUT)
    recs = records(runs)
    row = next((r for r in recs if r.get("suite") == "toy.s" and not r.get("arm")), {})
    vs = {r["arm"]: r["verdict"] for r in recs if r.get("arm")}
    want(vs == {"toy.s.a": "PASS", "toy.s.crash": "CRASH", "toy.s.tear": "PASS"}
         and row.get("outside") == {"verdict": "FAIL", "why": "FAIL: session_run: the process ended exit 7 outside every verdict"},
         "(7) the run log: the crashed verdict CRASH, the restart's verdicts their own, and the TEARDOWN fault the row's "
         "`outside` - never hidden behind the declared CRASH (%s; %s)" % (vs, row.get("outside")))
    sys.path.insert(0, os.path.join(os.path.dirname(session_run), "..", "hygiene"))
    import importlib.util
    sp = importlib.util.spec_from_file_location("session_run_toy", session_run)
    sr = importlib.util.module_from_spec(sp)
    sp.loader.exec_module(sr)
    want(sr.CAP_X_BUDGET * sr.row_budget.class_budget("x.fix", {"JAH_CLASS": "engine"}) == 20.0
         and sr.CAP_X_BUDGET * sr.row_budget.class_budget("x.fix_asan", {"JAH_CLASS": "engine"}) == 120.0,
         "(7) the GUARD is twice the verdict's class budget (an engine fixture 20 s, its sanitizer twin 120 s)")
print("tooling.runlog_facts: %s" % ("FAIL" if fails else "PASS"))
sys.exit(1 if fails else 0)
