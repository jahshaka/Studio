"""SERVER-UPG-2 (the coordinator's fault of 2026-12-08: "two running jobs both hold ['build']"): a running job's spool record follows
its workers - a fed spool, the service's own take / release / schedule, no tree, no box. Run: python3 -I -B -m unittest discover -s
buildserver/tests/unit"""
import json
import os
import shutil
import sys
import tempfile
import threading
import unittest
from unittest import mock

sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "lib"))
import jobd  # noqa: E402
import jobs  # noqa: E402


class TheRecordFollowsTheWorkers(unittest.TestCase):
    """THE REPRODUCTION (the spool at 01:22:21): card job 20261208T002124.349282Z-366160 (`card --short 50 -- ctest ...`) ended its
    build phase, gave the build worker up and waited for the card (status: `waits: a short card job runs`); the scheduler gave the
    build worker to build job 20261208T002221.124235Z-388168 - right, in memory - but 366160's running/ record, written last by
    its index step's spawn, still said holds ["build"]: two `build` holders read from the spool."""

    def setUp(self):
        self.S = tempfile.mkdtemp(prefix="upg-hold-")
        self.addCleanup(shutil.rmtree, self.S, True)
        jobd.ensure(self.S)
        self.svc = jobd.Service(self.S)
        self.addCleanup(os.close, self.svc.r)
        self.addCleanup(os.close, self.svc.w)

    def on_disk(self, jid):
        with open(os.path.join(self.S, "running", jid + ".json")) as f:
            return json.load(f)

    def builders_on_disk(self):
        return sorted(j["id"] for j in jobd.listed(self.S, "running") if "build" in jobs.holds(j))

    def test_a_job_that_gives_the_build_worker_up_says_so_on_the_spool(self):
        card = jobs.new_job("J-card", "card", "/t", {"studio": "s" * 40}, ["--short", "50", "--", "ctest", "-R", "^a$"], "toy", "at")
        card.update(holds=["build"], started="at")
        self.svc.record(card)
        with self.svc.lock:
            self.svc.running[card["id"]] = card
        self.assertEqual(self.builders_on_disk(), ["J-card"])
        t = threading.Thread(target=self.svc.take, args=(card, "card"))
        t.start()
        with self.svc.cv:   # (until take has asked: its `want` set)
            while card.get("want") != "card":
                self.svc.cv.wait(0.05)
        rec = self.on_disk("J-card")
        self.assertEqual((rec["holds"], rec.get("want")), ([], "card"))   # (it waits for the card, holding nothing)
        self.assertEqual(self.builders_on_disk(), [])                      # (a build job may now start: one builder)
        with mock.patch.object(jobd, "owner_running", return_value=None), mock.patch.object(jobd, "trunk_hold", return_value={}):
            self.svc.schedule()   # (the card is free: its next phase granted)
        t.join(5)
        self.assertFalse(t.is_alive())
        rec = self.on_disk("J-card")
        self.assertEqual((rec["holds"], rec.get("want")), (["card", "short"], None))
        self.svc.release(card, "card")
        self.assertEqual(self.on_disk("J-card")["holds"], ["short"])


if __name__ == "__main__":
    unittest.main()
