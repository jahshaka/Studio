"""BUILD-SERVER-1 STAGE 3, ROUND 2 (spikes/tools-audit/RULINGS.md 20-25): a script's own build through `job.sh build-run` (no job),
the landing check that runs no declared red, `spec.sh new`'s build through the server - fed inputs only (no box, no card, no
tree, no service); the fix round of FINAL-READ-S3: the undeclared skip refused at exit 0, a ctest card job's build on the build
worker, the per-chunk junit's ancestry (the declared rows' own law and the gate's refusal are the lead repo's tests/unit/test_s3r2.py).
Run: python3 -I -m unittest discover -s buildserver/tests/unit -v"""
import contextlib
import os
import subprocess
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "lib"))
import jobd  # noqa: E402   (first: it puts the lead repo's lib, JAH_LEAD_ROOT's, after its own)
import buildslot  # noqa: E402
import gate  # noqa: E402
import jobs  # noqa: E402
import reds  # noqa: E402
import util  # noqa: E402


class BuildRun(unittest.TestCase):   # (RULINGS 20: the bridge's logic is the server's verb, no job)
    def test_the_verbs_arguments(self):
        self.assertEqual(jobs.build_run_args(["/t", "--", "cmake", "--build", "/t/b"]), ("/t", None, ["cmake", "--build", "/t/b"]))
        self.assertEqual(jobs.build_run_args(["/t", "--build", "/f/b", "--", "ninja", "-C", "/f/b"]),
                         ("/t", "/f/b", ["ninja", "-C", "/f/b"]))
        for bad in (["/t", "cmake"], ["/t", "--"], ["--", "cmake"], ["/t", "/u", "--", "x"], ["/t", "--build", "--", "x"],
                    ["/t", "--jobs", "--", "x"]):
            with self.assertRaises(ValueError, msg=bad):
                jobs.build_run_args(bad)

    def test_the_width_closes_the_command(self):
        w = ["-j6", "--", "-l20"]
        self.assertEqual(jobs.width_cmd(["nice", "cmake", "--build", "/b"], w), ["nice", "cmake", "--build", "/b", "-j6", "--", "-l20"])
        self.assertEqual(jobs.width_cmd(["nice", "/usr/bin/ninja", "-C", "/b", "t"], w), ["nice", "/usr/bin/ninja", "-C", "/b", "t", "-j6", "-l20"])
        self.assertEqual(jobs.width_cmd(["cmake", "--build", "/b"], ["-j3"]), ["cmake", "--build", "/b", "-j3"])

    def test_one_ninja_a_dir_first_then_the_command_at_the_width(self):
        seen = []
        saved = (buildslot.wait_same, buildslot.jobs, buildslot.limit, util.Paths, subprocess.run)
        try:
            buildslot.wait_same = lambda tree, say, build=None: seen.append(("wait", tree, build))
            buildslot.jobs = lambda P, tree: (seen.append(("jobs", tree)) or (6, "build width -j6"))
            buildslot.limit = lambda P: (20, "load throttle ninja -l20")
            util.Paths = lambda: None
            subprocess.run = lambda cmd, **k: (seen.append(("run", cmd)) or subprocess.CompletedProcess(cmd, 3))
            rc = jobd.build_run(["/t", "--build", "/f/b", "--", "cmake", "--build", "/f/b"])
        finally:
            buildslot.wait_same, buildslot.jobs, buildslot.limit, util.Paths, subprocess.run = saved
        self.assertEqual(rc, 3)   # (the command's own exit)
        self.assertEqual(seen[0], ("wait", "/t", "/f/b"))   # URGENT #66: the dir's other ninja waited for BEFORE anything runs
        self.assertEqual(seen[-1], ("run", ["cmake", "--build", "/f/b", "-j6", "--", "-l20"]))
        self.assertEqual(len([s for s in seen if s[0] == "run"]), 1)


class LandingCheckSkipsDeclared(unittest.TestCase):   # (RULINGS 22: a landing check runs no row declared in SPECS/OPEN_REDS.md)
    DECL = {"gi.b": {"line": 7, "stage": "1.2", "band": "fails"}, "atom.x": {"line": 9, "stage": "2.1", "band": "fails"}}



    def test_a_passing_check_with_an_undeclared_skip_is_refused_before_land(self):
        # (FINAL-READ-S3's probe, the exact path: queue.judge at EXIT 0, then jobs.land_turn at the check - it must not go on to land)
        q = leadqueue()
        saved = (gate.committed, reds.declared)
        rec = {"v": 2, "id": "c9", "exit": 0, "declared_skip": {"zz.not_declared_anywhere": "SPECS/OPEN_REDS.md:999"}}
        try:
            gate.committed = contextlib.contextmanager(lambda root, ref="main": iter(["/committed"]))
            reds.declared = lambda root: {}   # (lead main's committed table declares nothing)
            why, passed = q.judge("spec.sh test TOY", 0, [rec], "/t", "/p")
            reds.declared = lambda root: {"zz.not_declared_anywhere": {"line": 9, "stage": "1.1", "band": "fails"}}
            ok, _ = q.judge("spec.sh test TOY", 0, [rec], "/t", "/p")
        finally:
            gate.committed, reds.declared = saved
        self.assertTrue(why.startswith("REFUSED: "), why)
        self.assertIn("zz.not_declared_anywhere", why)
        head, body, state = jobs.land_turn("check", 0, {"red": why, "rec": rec})
        self.assertEqual((head, state), (why, None))          # REFUSED (the table: PAPERWORK) - never the next step, `land`
        self.assertIsNone(ok)                                  # (control: the skip declared - the check passes...)
        self.assertEqual(jobs.land_turn("check", 0, {"red": ok, "rec": rec}), (None, [], None))   # (...and the land goes on)


def leadqueue():
    """the lead repo's lib/queue.py, loaded under its own name (the stdlib's `queue` keeps its own) on a toy local root - never the
    box's"""
    import importlib.util
    import tempfile
    if "leadqueue" in sys.modules:
        return sys.modules["leadqueue"]
    d = tempfile.mkdtemp(prefix="s3r2-local-")
    open(os.path.join(d, "box.md"), "w").write("# The box toy-box (a toy)\n## Answered by hand\n- Shared: own\n- Memory and widths: "
                                               "a toy\n- Disks' roles: a toy\n- Reference trees: none\n")
    old = os.environ.get("JAH_LOCAL_ROOT")
    os.environ["JAH_LOCAL_ROOT"] = d
    try:
        spec = importlib.util.spec_from_file_location("leadqueue", os.path.join(jobd.LEAD_LIB, "queue.py"))
        m = importlib.util.module_from_spec(spec)
        sys.modules["leadqueue"] = m
        spec.loader.exec_module(m)
    finally:
        import shutil
        shutil.rmtree(d)   # (read at the import only: queue.P; judge reads P.root)
        if old is None:
            os.environ.pop("JAH_LOCAL_ROOT", None)
        else:
            os.environ["JAH_LOCAL_ROOT"] = old
    return m


class CardJobBuild(unittest.TestCase):   # (FINAL-READ-S3 point 8: a ctest card job's rows' targets are built on the BUILD worker)
    def test_a_ctest_card_job_builds_on_the_build_worker_then_takes_the_card(self):
        ct = jobs.new_job(jobs.job_id("20261207T120001.000000Z", 1), "card", "/t", {}, ["--", "ctest", "-R", "^a$"], "toy", "at")
        other = jobs.new_job(jobs.job_id("20261207T120002.000000Z", 2), "card", "/t", {}, ["--", "nvidia-smi"], "toy", "at")
        self.assertEqual((jobs.phases(ct), jobs.phases(other)), (["build", "card"], ["build", "card"]))   # (SERVER-UPG-3 (2))
        building = dict(jobs.new_job(jobs.job_id("20261207T120000.000000Z", 3), "build", "/u", {}, [], "toy", "at"), holds=["build"])
        grants, waits = jobs.pick([ct], [building], None)
        self.assertEqual((grants, waits[ct["id"]]), ([], "waits: the build worker"))   # never a second build beside it
        grants, _ = jobs.pick([], [dict(ct, holds=[], want="card"), building], None)   # its build done: the card, the build
        self.assertEqual([(g["id"], g["holds"]) for g in grants], [(ct["id"], ["card"])])   # worker left to the other job


class PerChunkJunit(unittest.TestCase):   # (FINAL-READ-S3 point 2: never ONE PIECE on a tree without Studio d4f053aac)
    def test_a_ctest_card_job_on_a_tree_without_the_per_chunk_junit_is_no_verdict(self):
        ct = jobs.new_job(jobs.job_id("20261207T120001.000000Z", 1), "card", "/t", {}, ["--short", "20", "--", "ctest"], "toy", "at")
        other = jobs.new_job(jobs.job_id("20261207T120002.000000Z", 2), "card", "/t", {}, ["--", "true"], "toy", "at")
        why = jobs.chunk_refusal(ct, False)
        self.assertTrue(why.startswith("NO VERDICT: ") and "d4f053aac" in why and "ONE PIECE" in why, why)
        self.assertIsNone(jobs.chunk_refusal(ct, True))       # (control: the tree carries it - the job runs)
        self.assertIsNone(jobs.chunk_refusal(other, False))   # (a command that is no ctest has no junit to split)
        self.assertEqual(jobs.PER_CHUNK_JUNIT[:9], "d4f053aac")


if __name__ == "__main__":
    unittest.main()
