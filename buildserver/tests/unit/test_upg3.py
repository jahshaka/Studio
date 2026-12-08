"""SERVER-UPG-3 (BUILD_SERVER_1_SPEC.md, THE SERVER's UPGRADE LIST): a fed spool and the service's own work(), its phases mocked
at their seams - no tree, no box, no card. Run: python3 -I -B -m unittest discover -s buildserver/tests/unit"""
import os
import shutil
import sys
import tempfile
import unittest
from unittest import mock

sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "lib"))
import jobd  # noqa: E402
import jobs  # noqa: E402

TIPS = {"studio": "s" * 40, "irisgl": "i" * 40, "fork": "f" * 40}


class Svc(unittest.TestCase):
    def setUp(self):
        self.S = tempfile.mkdtemp(prefix="upg3-")
        self.addCleanup(shutil.rmtree, self.S, True)
        jobd.ensure(self.S)
        self.svc = jobd.Service(self.S)
        self.addCleanup(os.close, self.svc.r)
        self.addCleanup(os.close, self.svc.w)


class ACardJobBuildsFirst(Svc):
    """(2) TEST-COST-1-B1's void card job ...1708846 (a python script) ran on whatever build the tree had - a stale measuring-arm
    build: a card job whose command is not ctest went straight to the card. Every card job builds the tree at its tips first (the
    build worker), then takes the card."""

    def run_card(self, cmd):
        j = jobs.new_job("J-card", "card", "/w/lane", TIPS, ["--short", "30", "--", *cmd], "toy", "at")
        order = []
        with mock.patch.object(jobd, "tips", return_value=TIPS), \
                mock.patch.object(jobd.subprocess, "run", return_value=mock.Mock(returncode=0)), \
                mock.patch.object(jobd.Service, "build_phase", lambda s, j, log, tree, cf: order.append(("build", cf)) or
                                  (None, ["build: toy.log"])), \
                mock.patch.object(jobd.Service, "take", lambda s, j, w: order.append(("take", w)) or True), \
                mock.patch.object(jobd.Service, "card", lambda s, j, log: order.append(("card",)) or ("PASS", [], False)), \
                mock.patch.object(jobd.Service, "price_step", lambda s, j, log, tree, own=None: (False, [])):
            head, body, again = self.svc.work(j, os.path.join(self.S, "logs", "J-card.log"))
        return order, head, body

    def test_a_card_job_that_is_no_ctest_builds_the_tree_first(self):
        order, head, body = self.run_card(["python3", "-I", "scripts/measure.py"])
        self.assertEqual(order, [("build", True), ("take", "card"), ("card",)])
        self.assertEqual((head, body), ("PASS", ["build: toy.log"]))
        self.assertEqual(jobs.phases(jobs.new_job("J2", "card", "/w", TIPS, ["--", "nvidia-smi"], "toy", "at")), ["build", "card"])

    def test_a_failed_build_ends_the_card_job_before_the_card(self):
        j = jobs.new_job("J-card", "card", "/w/lane", TIPS, ["--", "python3", "x.py"], "toy", "at")
        with mock.patch.object(jobd, "tips", return_value=TIPS), \
                mock.patch.object(jobd.Service, "build_phase", lambda s, j, log, tree, cf: ("RED", ["build: the error"])), \
                mock.patch.object(jobd.Service, "take", side_effect=AssertionError("the card asked on a failed build")), \
                mock.patch.object(jobd.Service, "card", side_effect=AssertionError("the card ran on a failed build")):
            self.assertEqual(self.svc.work(j, os.path.join(self.S, "logs", "J-card.log")), ("RED", ["build: the error"], False))

    def test_control_a_ctest_card_job_builds_first_as_before(self):
        order, head, _ = self.run_card(["ctest", "-R", "^a$"])
        self.assertEqual((order, head), ([("build", True), ("take", "card"), ("card",)], "PASS"))


class AWaitSurvivesARestart(unittest.TestCase):
    """(3) lane C's SERVER: line: `job.sh wait` answered NO VERDICT ("the service is not running") when the service restarted
    while its job was pending, though the job then ran. The wait ends on the job's RESULT FILE alone - an event - never on the
    service's pid: here the service is down (and its pid never asked to be waited on), and the result is written by the fed
    watcher's first wake - the event the test controls."""

    def setUp(self):
        self.S = tempfile.mkdtemp(prefix="upg3-wait-")
        self.addCleanup(shutil.rmtree, self.S, True)
        jobd.ensure(self.S)
        jobd.write_atomic(self.S, "pending", "J-wait.json", "{}")
        self.wakes = 0

    def watcher(self, result_at):
        test = self

        class Fed:
            def __init__(self, *dirs):
                pass

            def wait(self, *fds):
                test.wakes += 1
                if fds:
                    raise AssertionError("the wait watched a pid")
                if test.wakes == result_at:   # (the job ran after the restart: its result)
                    jobd.write_atomic(test.S, "done", "J-wait.result", "PASS\nlog: toy.log\n")
                return [0]
        return Fed

    def wait(self, service, result_at=1):
        with mock.patch.dict(os.environ, {"JAH_JOBS_ROOT": self.S}), mock.patch.object(jobd, "service", service), \
                mock.patch.object(jobd, "Inotify", self.watcher(result_at)), \
                mock.patch("sys.stdout", new_callable=__import__("io").StringIO) as out, \
                mock.patch("sys.stderr", new_callable=__import__("io").StringIO) as err:
            rc = jobd.wait(["J-wait"])
        return rc, out.getvalue(), err.getvalue()

    def test_a_wait_across_a_service_restart_ends_on_the_result(self):
        # the service up, then down (the restart), then up: the wait never reads its end as the job's
        states = iter([(1, "1"), None, (2, "2"), None, (2, "2")])
        rc, out, _ = self.wait(lambda S: next(states, (2, "2")), result_at=3)
        self.assertEqual((rc, out, self.wakes), (0, "PASS\nlog: toy.log\n", 3))

    def test_a_wait_with_the_service_down_says_so_and_waits_on(self):
        rc, out, err = self.wait(lambda S: None)
        self.assertEqual((rc, out), (0, "PASS\nlog: toy.log\n"))
        self.assertIn("the service is not running - job J-wait (pending) runs at the next start", err)

    def test_control_no_such_job_is_no_verdict(self):
        os.remove(os.path.join(self.S, "pending", "J-wait.json"))
        rc, out, _ = self.wait(lambda S: (1, "1"))
        self.assertEqual((rc, self.wakes), (3, 0))
        self.assertIn("NO VERDICT: no job J-wait", out)


if __name__ == "__main__":
    unittest.main()
