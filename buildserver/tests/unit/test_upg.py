"""SERVER-UPG-1 - the build server's upgrades (the lead repo's SPECS/briefs/SERVER-UPG-1-build.md): fed inputs, temp dirs and toy
repos only (no tree, no box, no card, no clock). Run: python3 -I -B -m unittest discover -s buildserver/tests/unit"""
import atexit
import json
import os
import shutil
import subprocess
import sys
import tempfile
import unittest
from unittest import mock

sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "lib"))
import jobd  # noqa: E402   (first: it puts the lead repo's lib, JAH_LEAD_ROOT's, after its own)
import jobs  # noqa: E402
if not os.environ.get("JAH_LOCAL_ROOT"):   # (a toy local root: never the box's)
    _LOCAL = tempfile.mkdtemp(prefix="upg-local-")
    atexit.register(shutil.rmtree, _LOCAL, True)
    os.environ["JAH_LOCAL_ROOT"] = _LOCAL

# the first real use's record (job 20261207T220346.296117Z-2778501: RED on three declared atom rows alone)
ATOM = ["atom.cut_closed.multi_mesh", "atom.no_pop.corner", "atom.no_pop.every_tier"]
REC = {"id": "2026-12-07T230346+0100-2778537", "exit": 1, "reds": ATOM, "sreds": {r: "4c55d318f" for r in ATOM}}


class DeclaredRedsAreNotTheTestJobsRed(unittest.TestCase):
    """(1) a `test` job is NOT RED for rows DECLARED in lead main's committed SPECS/OPEN_REDS.md: it names them as declared; RED
    only for an undeclared red or a failed build"""

    def test_every_red_declared_passes_and_names_them(self):
        head, words = jobs.test_verdict(1, REC, declared=set(ATOM) | {"x.other"})
        self.assertEqual(head, "PASS")
        self.assertEqual([w.split(":")[0] for w in words], ATOM)
        self.assertTrue(all("DECLARED in lead main's committed SPECS/OPEN_REDS.md" in w for w in words), words)

    def test_one_undeclared_red_is_red(self):
        head, words = jobs.test_verdict(1, dict(REC, reds=ATOM + ["gi.mine"]), declared=set(ATOM))
        self.assertEqual(head, "RED")
        self.assertEqual(len([w for w in words if "DECLARED" in w]), 3)   # (the declared ones still named so)

    def test_a_failed_build_is_red_whatever_is_declared(self):
        self.assertEqual(jobs.test_verdict(1, dict(REC, build_failed=True), declared=set(ATOM))[0], "RED")

    def test_every_red_declared_and_a_row_with_no_verdict_is_no_verdict(self):
        head, words = jobs.test_verdict(1, dict(REC, no_verdict={"a.row": "TIMEOUT cold"}), declared=set(ATOM))
        self.assertTrue(head.startswith("NO VERDICT: exit 1, every red declared, and 1 row(s) with no verdict (a.row)"), head)
        # (a row NOT RUN behind a declared red is that red's: the job still passes)
        self.assertEqual(jobs.test_verdict(1, dict(REC, not_run={"b.row": [ATOM[0]]}), declared=set(ATOM))[0], "PASS")

    def test_not_judged_so_stays_red(self):
        # (control: a land step, a full slice - `declared` None - and an unreadable table keep every red the job's)
        self.assertEqual(jobs.test_verdict(1, REC)[0], "RED")
        self.assertEqual(jobs.test_verdict(1, REC, proof=True)[0], "RED")

    def test_the_service_judges_a_test_job_by_lead_mains_committed_table(self):
        S = tempfile.mkdtemp(prefix="upg-spool-")
        self.addCleanup(shutil.rmtree, S, True)
        jobd.ensure(S)
        svc = jobd.Service(S)
        self.addCleanup(os.close, svc.r)
        self.addCleanup(os.close, svc.w)
        calls = jobd.local.path("calls", "lane-x.jsonl", lead=jobd.LEAD)
        os.makedirs(os.path.dirname(calls), exist_ok=True)

        class Child:
            pid = 2778537

            def wait(self):
                return 1

        def spawn(job, cmd, log, cwd, out=None):
            job["child"] = {"since": "2026-12-07T230300+0100"}
            with open(calls, "w") as f:
                f.write(json.dumps(REC) + "\n")
            return Child()
        svc.spawn = spawn
        j = jobs.new_job("J1", "test", "/nonexistent-tree", {"studio": "s" * 40}, ["--code"], "toy", "at")
        with mock.patch.object(jobd, "declared_reds", return_value=set(ATOM)):
            head, body, rc = svc.call(j, os.path.join(S, "logs", "x.log"), "/nonexistent-tree", "LANE-X", ["--code"],
                                      judge_declared=True)
            self.assertEqual((head, rc), ("PASS", 1))
            self.assertEqual(len([b for b in body if "DECLARED" in b]), 3, body)
            # a full slice is not judged so: the stage's close reports every red
            self.assertEqual(svc.call(j, os.path.join(S, "logs", "x.log"), "/nonexistent-tree", "LANE-X", ["--code"])[0], "RED")
        with mock.patch.object(jobd, "declared_reds", return_value=None):   # (lead main unreadable: said, every red the job's)
            head, body, _ = svc.call(j, os.path.join(S, "logs", "x.log"), "/nonexistent-tree", "LANE-X", ["--code"],
                                     judge_declared=True)
            self.assertEqual(head, "RED")
            self.assertTrue(any(b.startswith("declared reds: lead main's committed") for b in body), body)

    def test_a_test_and_a_six_job_ask_for_the_declared_judgement(self):
        S = tempfile.mkdtemp(prefix="upg-spool-")
        self.addCleanup(shutil.rmtree, S, True)
        jobd.ensure(S)
        svc = jobd.Service(S)
        self.addCleanup(os.close, svc.r)
        self.addCleanup(os.close, svc.w)
        asked = []
        svc.call = lambda j, log, tree, spec, args, judge_declared=False: asked.append((j["kind"], judge_declared)) or ("PASS", [], 0)
        svc.build_phase = lambda *a: (None, [])
        svc.take = lambda *a: True
        tips = {"studio": "s" * 40}
        with mock.patch.object(jobd, "tips", return_value=tips), mock.patch.object(jobd, "canon", side_effect=lambda p: p), \
                mock.patch.object(jobd, "listed_specs", return_value=[{"spec": "LANE-X", "worktree": "/t"}]):
            for kind, args in (("test", ["--code"]), ("six", [])):
                svc.work(jobs.new_job("J" + kind, kind, "/t", tips, args, "toy", "at"), os.path.join(S, "logs", "x.log"))
        self.assertEqual(asked, [("test", True), ("six", True)])

    def test_declared_reds_reads_lead_mains_commit_never_the_working_copy(self):
        import reds
        L = tempfile.mkdtemp(prefix="upg-lead-")
        self.addCleanup(shutil.rmtree, L, True)
        env = dict(os.environ, GIT_AUTHOR_NAME="t", GIT_AUTHOR_EMAIL="t@t", GIT_COMMITTER_NAME="t", GIT_COMMITTER_EMAIL="t@t")

        def g(*a):
            subprocess.run(["git", "-C", L, *a], check=True, capture_output=True, env=env, stdin=subprocess.DEVNULL)

        def table(*rows):
            head = "| " + " | ".join(reds.COLUMNS) + " |\n|" + "---|" * len(reds.COLUMNS) + "\n"
            with open(os.path.join(L, "SPECS", "OPEN_REDS.md"), "w") as f:
                f.write("# toy\n\n" + head + "".join(f"| {r} | law | 1 | 2026-12-01 | RED B | 1.1 | fails |\n" for r in rows))
        g("init", "-q", "-b", "main")
        os.makedirs(os.path.join(L, "SPECS"))
        table(ATOM[0], ATOM[1])
        g("add", "-A")
        g("commit", "-q", "-m", "toy")
        table(ATOM[0], ATOM[1], ATOM[2])   # (the working copy declares a third: not committed, not read)
        with mock.patch.object(jobd, "LEAD", L):
            self.assertEqual(jobd.declared_reds(), {ATOM[0], ATOM[1]})
        E = tempfile.mkdtemp(prefix="upg-nolead-")
        self.addCleanup(shutil.rmtree, E, True)
        with mock.patch.object(jobd, "LEAD", E):   # (no lead main: None, never an empty set that would read as "none declared")
            self.assertIsNone(jobd.declared_reds())


class TheBuildObjectionAtTheDryRun(unittest.TestCase):
    """(2) the land job's dry-run: `done`'s MISSING whole-build record (the lead's kind `whole`, spec.done_product) is made by the
    job's own code-whole step - no refusal; a whole build that FAILED at the tip (kind `build`) stays the lane's CODE
    (FINAL-READ-4c55d318f.md point 1)"""
    MISSING = ["REFUSE", "whole", "no `spec.sh test TOY --code --whole` at the tip aaaaaaaaaaaa whose whole build passed - run it"]
    FAILED = ["REFUSE", "build", "the whole build FAILED at the tip aaaaaaaaaaaa (`spec.sh test TOY --code --whole`, call c-2) - fix"]

    def test_a_missing_whole_record_is_made_by_the_code_whole_step(self):
        self.assertEqual(jobs.STEP_MADE["whole"], "code-whole")
        self.assertEqual(jobs.refusals([self.MISSING, ["WARN", "done", "not done at the tip"]], True, "P", "/t"), [])
        self.assertEqual(jobs.land_turn("dry-run", 2, {"result": "x", "objections": [self.MISSING], "on_trunk": True}),
                         (None, [], None))

    def test_a_failed_whole_build_is_the_lanes_code(self):
        head, body, state = jobs.land_turn("dry-run", 2, {"result": "x", "objections": [self.MISSING, self.FAILED], "on_trunk": True})
        self.assertEqual(head, "REFUSED: CODE REFUSE build: " + self.FAILED[2])
        self.assertEqual((body, state), ([], None))


if __name__ == "__main__":
    unittest.main()
