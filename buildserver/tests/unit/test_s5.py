"""BUILD-SERVER-1 STAGE 5, the server's half (moved from the lead repo's tests/unit/test_s5.py and test_s5_merges.py at stage 2b):
the fork builds of item 1, the step-in-flight write of item 2, `job.sh report --landings | revert` - fed inputs and temp dirs only
(no tree, no box, no card, no clock). Run: python3 -I -m unittest discover -s buildserver/tests/unit"""
import atexit
import json
import os
import shutil
import sys
import tempfile
import unittest
from unittest import mock

sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "lib"))
import jobd  # noqa: E402   (first: it puts the lead repo's lib, JAH_LEAD_ROOT's, after its own)
import jobs  # noqa: E402
import local  # noqa: E402
if not os.environ.get("JAH_LOCAL_ROOT"):   # (a toy local root before spec.py is imported: never the box's)
    _LOCAL = tempfile.mkdtemp(prefix="s5-local-")
    atexit.register(shutil.rmtree, _LOCAL, True)
    os.environ["JAH_LOCAL_ROOT"] = _LOCAL
    with open(os.path.join(_LOCAL, "box.md"), "w") as _f:
        _f.write("# The box toy (a toy)\n## Answered by hand\n" + "".join(f"- {k}: a toy\n" for k in local.hand_fields()))
import spec  # noqa: E402


class LandStepInFlight(unittest.TestCase):
    def test_the_step_in_flight_is_on_disk_before_its_child_starts(self):
        # (2) a land step's child reads its own job's running/ record (queue.job_landing): the step it runs is named there BEFORE
        # the child is spawned - spawn() writes the record only after Popen returns (FINAL-READ-S4.md point (3): a race by timing)
        S = tempfile.mkdtemp(prefix="s5-spool-")
        self.addCleanup(shutil.rmtree, S, True)
        jobd.ensure(S)
        svc = jobd.Service(S)
        self.addCleanup(os.close, svc.r)
        self.addCleanup(os.close, svc.w)
        j = jobs.new_job(jobs.job_id("20261207T130001.000000Z", 201), "land", "/t", {"studio": "s" * 40}, [], "toy", "at")
        seen = []

        class Child:
            def wait(self):
                return 1

        def spawn(job, cmd, log, cwd, out=None):
            with open(os.path.join(S, "running", job["id"] + ".json")) as f:
                seen.append((cmd[1], json.load(f)["landing"]["step"]))
            return Child()
        svc.spawn = spawn
        svc.land(j, os.path.join(S, "logs", "x.log"), "/t", "LANE-X")
        self.assertEqual(seen[:1], [("land-step", "dry-run")])


class ForkStep(unittest.TestCase):
    """(1) THE FORK BUILDS STILL OUTSIDE THE BUILD WORKER (FINAL-READ-S4.md point (4)): the build job's FORK step, and the door
    that says whether a rebase runs inside the land job (the hand's path through the build job: the lead repo's test_s5.py)"""

    def test_a_build_job_has_a_fork_step_alone(self):
        tips = {"studio": "s" * 40}
        self.assertIsNone(jobs.build_targets(["--fork"]))
        self.assertEqual(jobs.new_job("J1", "build", "/t", tips, ["--fork"], "toy", "at")["args"], ["--fork"])
        for bad in (["--fork", "--targets", "x"], ["--targets", "x", "--fork"]):
            with self.assertRaises(ValueError):
                jobs.new_job("J2", "build", "/t", tips, bad, "toy", "at")
        self.assertEqual(jobs.build_steps(False, fork=True), ["fork"])
        self.assertEqual(jobs.build_turn("fork", 0, False, fork=True), (None, None))
        self.assertEqual(jobs.build_turn("fork", 1, False, fork=True), (None, "RED"))
        self.assertEqual(jobs.build_turn("fork", 137, False, fork=True), (None, "NO VERDICT: the fork build exit 137"))
        # the phase runs build-ogre.sh in <tree>/irisgl, its stdout to <tree>/build-ogre.log, and nothing else
        S = tempfile.mkdtemp(prefix="s5-spool-")
        self.addCleanup(shutil.rmtree, S, True)
        jobd.ensure(S)
        svc = jobd.Service(S)
        self.addCleanup(os.close, svc.r)
        self.addCleanup(os.close, svc.w)
        ran = []

        class Child:
            def wait(self):
                return 0

        def spawn(job, cmd, log, cwd, out=None):
            ran.append((cmd[-1], cwd, out))
            return Child()
        svc.spawn = spawn
        j = jobs.new_job("J3", "build", "/t", tips, ["--fork"], "toy", "at")
        head, body = svc.build_phase(j, os.path.join(S, "logs", "x.log"), "/t", False)
        self.assertEqual((head, ran), (None, [("/t/irisgl/scripts/build-ogre.sh", "/t/irisgl", "/t/build-ogre.log")]))

    def test_a_tree_with_no_build_dir_is_configured_first_by_the_same_job(self):
        # a new tree's fork install and its configure were run by hand before the server's build (CLAUDE.md rule 6)
        S, T = tempfile.mkdtemp(prefix="s5-spool-"), tempfile.mkdtemp(prefix="s5-new-")
        self.addCleanup(shutil.rmtree, S, True)
        self.addCleanup(shutil.rmtree, T, True)
        jobd.ensure(S)
        svc = jobd.Service(S)
        self.addCleanup(os.close, svc.r)
        self.addCleanup(os.close, svc.w)
        tips = {"studio": "s" * 40}

        def phase(rcs=None, args=()):
            ran = []

            def spawn(job, cmd, log, cwd, out=None):
                name = next(n for w, n in (("build-ogre.sh", "fork"), ("--configure", "configure"), ("build-child", "build"),
                                           ("index", "index")) if any(c.endswith(w) for c in cmd))
                ran.append(name)
                if name == "configure":
                    self.assertEqual(cmd[-3:], ["/maker.sh", "--configure", T])

                class Child:
                    def wait(self):
                        return (rcs or {}).get(name, 0)
                return Child()
            svc.spawn = spawn
            with mock.patch.dict(os.environ, {"JAH_SPEC_WORKTREE_CMD": "/maker.sh"}):
                head, body = svc.build_phase(jobs.new_job("J4", "build", T, tips, list(args), "toy", "at"),
                                             os.path.join(S, "logs", "x.log"), T, False)
            return ran, head, body
        self.assertEqual(phase()[:2], (["fork", "configure", "build", "index"], None))
        self.assertEqual(phase(args=["--fork"])[:2], (["fork"], None))
        self.assertEqual(phase({"configure": 1}), (["fork", "configure"], "RED",
                                                   ["build: the configure failed", f"build: {T}/.configure.log"]))
        self.assertEqual(phase({"fork": 137}), (["fork"], "NO VERDICT: the fork build exit 137", [f"build: {T}/build-ogre.log"]))
        os.mkdir(os.path.join(T, "build-linux"))
        open(os.path.join(T, "build-linux", "build.ninja"), "w").close()   # (control: a configured tree builds alone)
        self.assertEqual(phase()[:2], (["build", "index"], None))

    def test_the_rebase_door_is_the_land_jobs_rebase_step_on_its_tree(self):
        # queue_step(st, 2): open only while a running land job's record names the spec at its step `rebase` on ITS tree, the
        # service alive (the record is on disk before the step's child starts: item (2))
        S = tempfile.mkdtemp(prefix="s5-jobs-")
        self.addCleanup(shutil.rmtree, S, True)
        jobd.ensure(S)
        with open(os.path.join(S, "jobd.pid"), "w") as f:
            f.write(f"{os.getpid()} {jobd.start_of(os.getpid())}\n")

        def at(step, tree="/t"):
            jobd.write_atomic(S, "running", "J5.json", json.dumps({"id": "J5", "kind": "land", "landing": {
                "spec": "LANE-X", "seq": 4, "tree": tree, "step": step}}))
            return spec.queue_step({"spec": "LANE-X", "worktree": "/t"}, 2)
        with mock.patch.dict(os.environ, {"JAH_JOBS_ROOT": S}):
            self.assertIsNone(at("rebase"))
            self.assertIn("not rebase", at("check"))
            self.assertIn("not /t", at("rebase", tree="/u"))


class Merged(unittest.TestCase):   # (S5 (3f): queue.sh's report and revert under the server's client)
    def test_job_report_landings_and_revert_run_the_lead_repos_queue_py(self):
        # (the lead repo's refs.sh look / queue.sh halves of this case stay in its own tests/unit/test_s5_merges.py)
        execs = []
        with mock.patch.object(jobd.os, "execv", side_effect=lambda exe, argv: execs.append(argv[3:])):
            jobd.main(["report", "--landings", "--since", "2026-12-01"])
            jobd.main(["revert", "3", "TOY-RA"])
        self.assertEqual([(a[0], a[1:]) for a in execs],
                         [(os.path.join(jobd.LEAD_LIB, "queue.py"), ["report", "--since", "2026-12-01"]),
                          (os.path.join(jobd.LEAD_LIB, "queue.py"), ["revert", "3", "TOY-RA"])])
        self.assertEqual(jobd.LEAD_LIB, os.path.join(jobd.LEAD, "scripts", "lead", "lib"))


if __name__ == "__main__":
    unittest.main()
