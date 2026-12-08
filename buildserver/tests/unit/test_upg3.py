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


if __name__ == "__main__":
    unittest.main()
