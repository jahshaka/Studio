"""THE SPOOL's REPORT, `job.sh report` (BUILD-SERVER-1 stage 2, the owner's monitor; lib/jobs.py report): a FED spool's done jobs -
their kind, their result's line 1 and their stamps - never a log line. Run: python3 -I -m unittest discover -s buildserver/tests/unit"""
import os
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "lib"))
import jobs  # noqa: E402


def done(kind, head, at, started=None, ended=None):
    j = {"id": f"{at}-{kind}", "kind": kind, "head": head, "at": at}
    j.update({k: v for k, v in (("started", started), ("ended", ended)) if v})
    return j


SPOOL = [
    done("test", "PASS", "2026-12-07T10:00:00+01:00", "2026-12-07T10:00:10+01:00", "2026-12-07T10:01:10+01:00"),
    done("test", "RED", "2026-12-07T10:02:00+01:00", "2026-12-07T10:02:30+01:00", "2026-12-07T10:04:30+01:00"),
    done("test", "NO VERDICT: the tree moved (studio aaaaaaaaaaaa -> bbbbbbbbbbbb)", "2026-12-07T10:05:00+01:00"),
    done("build", "NO VERDICT: the tree moved (irisgl cccccccccccc -> dddddddddddd)", "2026-12-07T10:06:00+01:00"),
    done("land", "PASS", "2026-12-07T11:00:00+01:00", "2026-12-07T11:00:50+01:00", "2026-12-07T11:10:50+01:00"),
    done("land", "RED", "2026-12-07T11:20:00+01:00", "2026-12-07T11:20:20+01:00", "2026-12-07T11:25:20+01:00"),
    done("land", "REFUSED: PAPERWORK REFUSE verdict: THE VERDICT: no final read", "2026-12-07T11:30:00+01:00"),
    done("land", "REFUSED: CONFLICT: `spec.sh rebase` stopped on a conflict, nothing moved", "2026-12-07T11:40:00+01:00"),
    done("land", "NO VERDICT: LOOK OWED: mover moved on the trunk with no pair - queue.sh look build", "2026-12-07T11:50:00+01:00"),
]


class Report(unittest.TestCase):
    def test_counts_by_kind_verdict_cause_and_landing(self):
        r = jobs.report(SPOOL)
        self.assertEqual(r["jobs"], 9)
        self.assertEqual(r["kinds"]["test"], {"PASS": 1, "RED": 1, "NO VERDICT": 1})
        self.assertEqual(r["verdicts"], {"PASS": 2, "RED": 2, "NO VERDICT": 3, "REFUSED": 2})
        self.assertEqual(r["no_verdict"], {"the tree moved": 2, "LOOK OWED": 1})   # (each cause counted, its details cut)
        self.assertEqual(r["land"], {"landed": 1, "back_red": 1, "back_other": {"PAPERWORK": 1, "CONFLICT": 1}, "no_verdict": 1})
        lines = jobs.report_lines(r)
        self.assertIn("land: 1 landed, 3 back (1 a lane's own row RED; 2 not: CONFLICT 1, PAPERWORK 1), 1 no verdict", lines)

    def test_wait_and_run_median_and_max(self):
        r = jobs.report(SPOOL)
        self.assertEqual(r["wait_s"], {"n": 4, "median": 25.0, "max": 50.0})    # (10, 30, 50, 20: submit to start)
        self.assertEqual(r["run_s"], {"n": 4, "median": 210.0, "max": 600.0})   # (60, 120, 600, 300: start to end)

    def test_since(self):
        r = jobs.report(SPOOL, "2026-12-07T11:00:00+01:00")
        self.assertEqual((r["jobs"], set(r["kinds"])), (5, {"land"}))
        self.assertEqual(jobs.report(SPOOL, "2026-12-08")["jobs"], 0)   # (a day: its midnight)


if __name__ == "__main__":
    unittest.main()
