#!/usr/bin/env python3
"""session_run.py — THE RUNNER OF A ONE-BOOT SESSION FIXTURE (TEST-COST-1 B2, the lead's ruling 2026-12-08): an engine fixture
that runs a session's verdicts on ONE boot (tests/support/session.h prints their ARM lines) is run through this, so a verdict
that CRASHES or TIMES OUT never takes the verdicts after it with it:

  * the fixture runs as `<command...> <verdict>...` (the verdicts still to run, in their declared order) and its output is
    passed through line by line;
  * a verdict begun and not ended when the process dies is a CRASH (`ARM <row>.<v> CRASH <ms> <how it died>`); a verdict
    still running at its CAP is killed and is a TIMEOUT (`ARM <row>.<v> TIMEOUT <ms>`). THE CAP IS A GUARD, never a budget
    (the lead's ruling 2026-12-08): CAP_X_BUDGET x the verdict's class budget - the budget law's one definition,
    tests/hygiene/row_budget.py class_budget, for the row's --class (an engine fixture's verdict 10 s -> 20 s, its sanitizer
    twin's 60 s -> 120 s) - so a hang becomes that verdict's TIMEOUT (no verdict: re-run warm) and the session goes on; the
    budget itself is judged on the verdict's price (row_budget.over, call 9);
  * then the process is RESTARTED with the verdicts after that one, the verdicts that passed so far handed over in
    JAH_SESSION_PASSED (comma-separated short names: session.h reads it, so a dependant of a passed verdict still runs);
  * a process that ends with no verdict begun and unended is not restarted; if it ended red with no verdict of its own red to
    explain it, or killed by a signal (a fault before its first verdict, between two, or at teardown - after a restart too),
    the runner prints `FAIL: session_run: the process ended <how>
    outside every verdict` - a red of its own, never hidden behind a verdict (the run log records it as the row's
    `outside`), and what the process left unrun is the run log's NOTRUN.
The last line is `<row>: PASSED` or `<row>: FAILED (<n>)`; exit 0 only when every declared verdict printed PASS.
usage: session_run.py --row <row> --class <the row's CLASS> -- <command...> -- <verdict>...
"""
import argparse
import os
import re
import selectors
import signal
import subprocess
import sys
import time

sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "hygiene"))
import row_budget   # noqa: E402 (the budget law's one definition)

CAP_X_BUDGET = 2   # THE GUARD: a verdict is killed at twice its class budget (the docstring says why)

BEGIN = re.compile(r"^ARM-BEGIN (\S+)\s*$")
END = re.compile(r"^ARM (\S+) (PASS|FAIL|CRASH|TIMEOUT|NOTRUN)\b")


def say(line):
    sys.stdout.write(line + "\n")
    sys.stdout.flush()


def run_once(cmd, todo, row, cap, passed, result):
    """Run the fixture on `todo`; record each verdict's word in `result`; return the short name of the verdict that crashed
    or timed out (None: the process ended with no verdict begun and unended)."""
    env = dict(os.environ, JAH_SESSION_PASSED=",".join(passed))
    p = subprocess.Popen(cmd + todo, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, env=env, start_new_session=True)
    sel = selectors.DefaultSelector()
    sel.register(p.stdout, selectors.EVENT_READ)
    cur, t0, buf, killed, red = None, 0.0, b"", False, False   # red: a verdict of THIS process did not pass
    while True:
        wait = None if cur is None else max(0.0, cap - (time.monotonic() - t0))
        if cur is not None and wait == 0.0 and not killed:
            os.killpg(p.pid, signal.SIGKILL)
            killed = True
        ev = sel.select(timeout=wait if not killed else None)
        if not ev:
            continue
        chunk = os.read(p.stdout.fileno(), 65536)
        if not chunk:
            break
        buf += chunk
        while b"\n" in buf:
            raw, buf = buf.split(b"\n", 1)
            line = raw.decode(errors="replace")
            say(line)
            m = BEGIN.match(line)
            if m:
                cur, t0 = m.group(1), time.monotonic()
                continue
            m = END.match(line)
            if m:
                v = m.group(1)[len(row) + 1:]
                result[v] = m.group(2)
                if m.group(2) == "PASS":
                    passed.append(v)
                else:
                    red = True
                if m.group(1) == cur:
                    cur = None
    if buf:
        say(buf.decode(errors="replace"))
    rc = p.wait()
    if cur is None:
        # A FAULT OUTSIDE EVERY VERDICT (before the first, between two, at teardown) is a red of its own, never hidden behind
        # a verdict: a FAIL line outside every span (the run log records it as the row's `outside`) - a death by a signal
        # always, a red exit unless a verdict of this process did not pass (the fixture's own exit code says that verdict)
        if rc < 0 or (rc != 0 and not red):
            result[""] = "FAIL"
            say("FAIL: session_run: the process ended %s outside every verdict" % (("killed by signal %d" % -rc) if rc < 0
                                                                                   else ("exit %d" % rc)))
        return None
    v, ms = cur[len(row) + 1:], int((time.monotonic() - t0) * 1000)
    if killed:
        result[v] = "TIMEOUT"
        say("ARM %s TIMEOUT %d killed at the verdict's cap %gs" % (cur, ms, cap))
    else:
        result[v] = "CRASH"
        say("ARM %s CRASH %d %s" % (cur, ms, ("killed by signal %d" % -rc) if rc < 0 else ("exit %d" % rc)))
    return v


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--row", required=True)
    ap.add_argument("--class", dest="cls", required=True)
    ap.add_argument("--cap", type=float, help="the cap in seconds (a toy's; the rows take the guard from --class)")
    ap.add_argument("rest", nargs=argparse.REMAINDER)
    a = ap.parse_args()
    rest = a.rest[1:] if a.rest[:1] == ["--"] else a.rest
    if "--" not in rest:
        ap.error("give the command, then -- and the verdicts")
    i = rest.index("--")
    cmd, verdicts = rest[:i], rest[i + 1:]
    if not cmd or not verdicts:
        ap.error("give the command, then -- and the verdicts")
    cap = a.cap or CAP_X_BUDGET * row_budget.class_budget(a.row, {"JAH_CLASS": a.cls})
    passed, result, todo = [], {}, list(verdicts)
    while todo:
        stopped = run_once(cmd, todo, a.row, cap, passed, result)
        if stopped is None or stopped not in todo:
            break
        todo = todo[todo.index(stopped) + 1:]
        if todo:
            say("session_run: %s.%s %s - the session RESTARTS its process for %s" % (a.row, stopped, result[stopped],
                                                                                   ", ".join(todo)))
    bad = sum(1 for v in verdicts if result.get(v) != "PASS") + (1 if "" in result else 0)
    say("%s: %s" % (a.row, "PASSED" if bad == 0 else "FAILED (%d)" % bad))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
