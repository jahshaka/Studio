"""BUILD-SERVER-1 STAGE 4, the server's half (moved from the lead repo's tests/unit/test_s4.py and test_s4_ports.py at stage 2b): the
builds stage 3 left outside the server take its build worker, the on-demand targets' build phase, the land job's state in its
spool record - fed inputs only (a temp dir, fed strings and dicts; no tree, no box, no card, no clock).
Run: python3 -I -m unittest discover -s buildserver/tests/unit -v"""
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

TIPS = {"studio": "s" * 40, "irisgl": "i" * 40, "fork": "f" * 40}


def job(n, kind, args=(), tree="/t"):
    return jobs.new_job(jobs.job_id(f"20261207T1300{n:02d}.000000Z", 200 + n), kind, tree, TIPS, list(args), "toy", "at")


class CarriedBuilds(unittest.TestCase):   # the two builds stage 3 left outside the server; the on-demand targets' build phase
    def test_the_land_jobs_rebase_step_takes_the_build_worker(self):
        land = dict(job(1, "land"), holds=["land"], want="build")   # (its rebase: build-ogre.sh when the fork pin moved)
        other = dict(job(2, "build", tree="/other"), holds=["build"])
        grants, waits = jobs.pick([], [land, other], None)
        self.assertEqual((grants, waits[land["id"]]), ([], "waits: the build worker"))
        grants, _ = jobs.pick([], [land], None)
        self.assertEqual([g["id"] for g in grants], [land["id"]])
        self.assertEqual(jobs.LAND_WORKER["rebase"], "build")

    def test_a_build_job_builds_its_targets_or_the_default(self):
        self.assertEqual(jobs.build_targets([]), [])
        self.assertEqual(jobs.build_targets(["--targets", "a_asan,b"]), ["a_asan", "b"])
        self.assertEqual(job(3, "build", ["--targets", "x"])["args"], ["--targets", "x"])
        for bad in (["--code"], ["--targets"], ["--targets", "-x"], ["--targets", "a", "b"]):
            with self.assertRaises(ValueError):
                job(4, "build", bad)

    def test_a_check_and_a_ctest_card_job_build_their_rows_targets_in_the_build_phase(self):
        self.assertEqual(jobs.rows_listing(job(5, "test"), "/L", "S")[-4:], ["test", "S", "--list", "--names"])
        self.assertEqual(jobs.rows_listing(job(6, "test", ["--inventory"]), "/L", "S")[-3:], ["--inventory", "--list", "--names"])
        self.assertEqual(jobs.rows_listing(dict(job(7, "land"), kind="test", args=[]), "/L", "S")[-2:], ["--list", "--names"])
        self.assertIsNone(jobs.rows_listing(job(8, "test", ["--code"]), "/L", "S"))
        self.assertEqual(jobs.rows_listing(job(9, "card", ["--", "ctest", "-R", "x_asan"]), "/L", "", "/b"),
                         ["ctest", "--test-dir", "/b", "-R", "x_asan", "-N", "--show-only=json-v1"])
        self.assertIsNone(jobs.rows_listing(job(10, "card", ["--", "sh", "-c", "true"]), "/L", ""))
        self.assertEqual(jobs.build_steps(True, rows=True), ["build", "rows", "warm", "index"])
        self.assertEqual(jobs.build_turn("rows", 1, True, True), (None, "RED"))
        self.assertEqual(jobs.build_turn("rows", 0, True, True), ("warm", None))

    def test_the_rows_a_listing_names(self):
        names = ("## gi: 2 row(s)\ngi.a  to run\ngi.b  served\n## asan: 1 row(s)\ngi.a_asan  to run\n"
                 "## the code rows that need the WHOLE build: 1\nsrc.x  (why)\n")
        out = "the check ...\n  --names: every row by name -> /f/list.txt\n"
        self.assertEqual(jobs.rows_listed(job(11, "test"), out, lambda f: names if f == "/f/list.txt" else ""),
                         ["gi.a", "gi.a_asan"])
        self.assertIsNone(jobs.rows_listed(job(12, "test"), "no names line", lambda f: names))
        ct = job(13, "card", ["--", "ctest", "-R", "x"])
        self.assertEqual(jobs.rows_listed(ct, json.dumps({"tests": [{"name": "x_asan"}, {"name": "x"}]}), None), ["x_asan", "x"])
        self.assertIsNone(jobs.rows_listed(ct, "not json", None))


class LandJobState(unittest.TestCase):   # S2's carry: the door file, record.json and cycle.json are the land job's spool record
    def rec(self, step, seq=7, tree="/t", tip=None, kind="land"):
        land = dict(job(20, kind), landing={"spec": "LANE-X", "seq": seq, "tree": tree, "step": step, "door": {}, "record": {}})
        if tip:
            land["landing"]["tip"] = tip
        return land

    def test_the_check_door_opens_only_for_its_land_jobs_check(self):
        self.assertIsNone(jobs.land_door([self.rec("check")], True, "LANE-X", "check", tree="/t", seq="7"))
        self.assertIn("not running", jobs.land_door([self.rec("check")], False, "LANE-X", "check", tree="/t", seq="7"))
        self.assertIn("not check", jobs.land_door([self.rec("code-whole")], True, "LANE-X", "check", tree="/t", seq="7"))
        self.assertIn("landing 7, not 8", jobs.land_door([self.rec("check")], True, "LANE-X", "check", tree="/t", seq="8"))
        self.assertIn("not /u", jobs.land_door([self.rec("check")], True, "LANE-X", "check", tree="/u", seq="7"))
        self.assertIn("no land job", jobs.land_door([self.rec("check", kind="test")], True, "LANE-X", "check"))
        self.assertIn("no land job", jobs.land_door([], True, "LANE-Y", "check"))

    def test_the_land_door_names_the_members_tip(self):
        r = self.rec("land", tip="a" * 40)
        self.assertIsNone(jobs.land_door([r], True, "LANE-X", "land", tip="a" * 40))
        self.assertIn("names the tip", jobs.land_door([r], True, "LANE-X", "land", tip="b" * 40))

    def test_the_state_carries_the_returned_door_and_the_step_in_flight(self):
        j = self.rec(None)
        got = jobs.land_state(j, "land", {"landing": {"door": {"seq": 7, "tips": {"studio": "x"}}, "record": {"recs": [1]}}}, "t" * 40)
        self.assertEqual((got["step"], got["tip"], got["door"]["tips"], got["record"]["recs"], got["spec"]),
                         ("land", "t" * 40, {"studio": "x"}, [1], "LANE-X"))
        after = jobs.land_state(dict(j, landing=got), "check", None)
        self.assertEqual((after["step"], "tip" in after, after["door"]["seq"]), ("check", False, 7))


class TheLastTwoBuilds(unittest.TestCase):   # (S4, the lead's round) the two builds still outside the server take its build worker
    def test_spec_sh_lands_parent_build_takes_the_build_worker(self):
        tips = {"studio": "s" * 40, "irisgl": "i" * 40, "fork": "f" * 40}
        land = dict(jobs.new_job("J1", "land", "/t", tips, [], "toy", "at"), holds=["land"], want=jobs.LAND_WORKER["land"])
        other = dict(jobs.new_job("J2", "build", "/u", tips, [], "toy", "at"), holds=["build"])
        grants, waits = jobs.pick([], [land, other], None)   # (land.py step 4: util.build of the parent tree at the landed tip)
        self.assertEqual((grants, waits["J1"]), ([], "waits: the build worker"))
        self.assertEqual([g["id"] for g in jobs.pick([], [land], None)[0]], ["J1"])


class LandJobRecord(unittest.TestCase):   # (S4, new) a land step reads its door and working record from its job's spool record
    def test_a_step_reads_its_state_from_the_job_record_and_none_without_it(self):
        # the lead repo's queue.job_landing reads THIS server's spool through the jobd it imports (the one this process holds)
        from test_s3r2 import leadqueue
        landq = leadqueue()
        S = tempfile.mkdtemp(prefix="s4-spool-")
        self.addCleanup(shutil.rmtree, S, True)
        with mock.patch.dict(os.environ, {"JAH_JOBS_ROOT": S}):
            self.assertEqual(jobd.spool(), S)
            jobd.ensure(S)
            jobd.write_atomic(S, "running", "J9.json", '{"id": "J9", "kind": "land", "landing": {"door": {"seq": 3}, "record": {"recs": []}}}')
            self.assertEqual(landq.job_landing("J9"), ({"seq": 3}, {"recs": []}))
            self.assertEqual(landq.job_landing("J-none"), (None, None))
            self.assertEqual(landq.job_landing(None), (None, None))


if __name__ == "__main__":
    unittest.main()
