"""SERVER-UPG-9 (BUILD_SERVER_1_SPEC.md, THE SERVER's UPGRADE LIST): A ROW A JOB RAN IS JUDGED ON THIS JOB's OWN RUN OF IT. The
fact (card job 20261209T182826.757426Z-666739, lane TEST-COST-1-A): its own row tooling.warm_off_taken passed in 5.60 s (its
junit) and the result said `OVER tooling.warm_off_taken 10.18 > 10` - (a) a bare-ctest card job writes no run record, so its
run never reached the price; (c) the table's one line a row is the NEWEST version of ANY tree (prices.fold's `newest`), and a
run of another lane's tree at the row's OLD code (19:19, 10.18 s) came after the lane's own record (18:59, 5.65 s, its own data
hash). The law: a row the job RAN is judged on its own run (a card job's junit seconds; a gate call's records at its tip since
the job started); the box's table answers only for the rows it SERVED. Fed records, a toy tree - nothing of the box.
Run: python3 -I -B -m unittest discover -s buildserver/tests/unit"""
import datetime
import json
import os
import sys
import unittest
from unittest import mock

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import test_price_step as tps  # noqa: E402   (its toy tree, toy table and toy runs dir; it sets the toy local root first)
import jobd  # noqa: E402
import jobs  # noqa: E402
import prices  # noqa: E402

LANE, OTHER = "b3d3619549c2" + "0" * 28, "69fb3a7f5444" + "0" * 28   # (the fact's two trees: the lane's, the other lane's)


def rec(suite, s, ts, tip, data="h", verdict="PASS", inframe=0, arm=None, run=None):
    return {"source": "run", "suite": suite, "arm": arm, "seconds": s, "ts": f"2026-12-09T{ts}+01:00", "verdict": verdict,
            "declaration": {"hash": "d"}, "data_hash": data, "inframe": inframe, "env": tps.ENV, "run": run or f"r{ts}-{tip[:4]}",
            "config": {"build_type": "Debug"}, "tip": {"studio": tip}}


def read(path, how):
    with open(path) as f:
        return how(f)


def at(ts):
    return datetime.datetime.fromisoformat(f"2026-12-09T{ts}+01:00")


class TheFact(unittest.TestCase):
    """the fact on fed records, through the price step's child: the lane's run (18:59, 5.65 s, its data hash), then another
    tree's run of the row's OLD code (19:19, 10.18 s) - the table's line is the other tree's"""
    write_runs = tps.PriceStep.write_runs   # (its toy runs dir; never its tests: they are its module's)

    def setUp(self):
        tps.PriceStep.setUp(self)
        self.write_runs("2026-12-09-spec-b3d361954.jsonl", rec("f.row", 5.65, "18:59:12", LANE, data="3c32"))
        self.write_runs("2026-12-09-spec-69fb3a7f5.jsonl", rec("f.row", 10.18, "19:19:17", OTHER, data="f806"),
                        rec("a.row", 70.0, "19:19:20", OTHER))

    def child(self, job=None):
        out = os.path.join(self.T, "o.json")
        argv = [self.tree, out]
        if job is not None:
            rf = os.path.join(self.T, "ran.json")
            with open(rf, "w") as f:
                json.dump(job, f)
            argv = [self.tree, "--ran", rf, out]
        self.assertEqual(jobd.price_child(argv), 0)
        return read(out, json.load)["over"]

    def test_the_fact_the_table_holds_the_other_trees_run(self):
        # (the fact reproduced - (c): the newest record of any tree set the row's line; and the control that reads non-zero: a
        # job that cannot say what it ran is judged at the table, OVER as the fact's result said)
        self.assertEqual(self.child(), [["a.row", 70.0, 60.0], ["f.row", 10.18, 10.0]])
        self.assertEqual(prices.parse(read(self.table, lambda f: f.read()))["rows"]["f.row"][0], 10.18)

    def test_a_card_job_judges_the_row_it_ran_at_its_junit_seconds(self):
        # ((a): the card job wrote no record; its junit says 5.60 s) - the table's 10.18 is never this job's judgement
        over = self.child({"ran": ["f.row"], "secs": {"f.row": 5.6}, "tip": None, "since": "2026-12-09T19:28:26+01:00"})
        self.assertEqual(over, [["a.row", 70.0, 60.0]])   # (a.row it did not run: the table's, listed by the job's `mine`)
        # its own run over its budget is still OVER, at its own seconds
        self.assertEqual(self.child({"ran": ["f.row"], "secs": {"f.row": 10.5}, "tip": None, "since": None}),
                         [["a.row", 70.0, 60.0], ["f.row", 10.5, 10.0]])

    def test_a_gate_call_judges_the_row_it_ran_at_its_own_record(self):
        # ((c): a test or land job's call wrote the 18:59 record at the lane's tip; the other tree's later record is not its)
        job = {"ran": ["f.row"], "secs": None, "tip": LANE[:12], "since": "2026-12-09T18:58:00+01:00"}
        self.assertEqual(self.child(job), [["a.row", 70.0, 60.0]])
        # the other tree's call at ITS tip: judged at its own 10.18
        job = {"ran": ["f.row", "a.row"], "secs": None, "tip": OTHER[:12], "since": "2026-12-09T19:19:00+01:00"}
        self.assertEqual(self.child(job), [["a.row", 70.0, 60.0], ["f.row", 10.18, 10.0]])

    def test_a_ran_row_with_no_price_of_its_own_is_never_judged_at_the_tables(self):
        # (a failed run, or a call record whose tip wrote no record since the job began: no own price - not another tree's)
        self.assertEqual(self.child({"ran": ["f.row"], "secs": {}, "tip": None, "since": None}), [["a.row", 70.0, 60.0]])
        job = {"ran": ["f.row"], "secs": None, "tip": LANE[:12], "since": "2026-12-09T19:00:00+01:00"}
        self.assertEqual(self.child(job), [["a.row", 70.0, 60.0]])


class OwnPrices(unittest.TestCase):
    """prices.own_prices: only this call's records - its tip, since the job began, of a row it ran, a price's fact"""

    def test_only_this_calls_records_count(self):
        recs = [rec("f.row", 5.65, "18:59:12", LANE), rec("f.row", 4.0, "19:19:17", OTHER),   # (another tree)
                rec("f.row", 3.0, "18:00:00", LANE),                                            # (before the job began)
                rec("f.row", 2.0, "19:00:00", LANE, verdict="FAIL"),                            # (no PASS)
                rec("f.row", 1.0, "19:00:01", LANE, inframe=3),                                 # (compiled in its frames)
                rec("x.row", 1.0, "19:00:02", LANE),                                            # (served, not ran)
                rec("f.row", 6.0, "19:00:03", LANE)]                                            # (a second run: the lowest)
        self.assertEqual(prices.own_prices(recs, LANE[:12], at("18:58:00"), ["f.row"]), {"f.row": 5.65})
        self.assertEqual(prices.own_prices(recs, OTHER[:12], at("18:58:00"), ["f.row"]), {"f.row": 4.0})
        self.assertEqual(prices.own_prices(recs, None, at("18:58:00"), ["f.row"]), {})   # (no tip: none)

    def test_a_sessions_verdicts_are_its_rows(self):
        recs = [rec("s.row", 30.0, "19:00:00", LANE, run="R"), rec("s.row", 12.0, "19:00:00", LANE, arm="s.row.v1", run="R")]
        self.assertEqual(prices.own_prices(recs, LANE[:12], at("18:58:00"), ["s.row"]), {"s.row": 30.0, "s.row::v1": 12.0})


class Judged(unittest.TestCase):
    def test_a_ran_row_and_its_verdicts_leave_the_table(self):
        table = {"f.row": 10.18, "s.row": 30.0, "s.row::v1": 12.0, "a.row": 70.0}
        self.assertEqual(prices.judged(table, {"f.row", "s.row"}, {"f.row": 5.6}), {"f.row": 5.6, "a.row": 70.0})
        self.assertEqual(prices.judged(table, None, {"f.row": 5.6}), table)   # (cannot say what it ran: the table's)
        self.assertEqual(prices.judged(table, {"f.row"}, {"x.row": 1.0}), {"s.row": 30.0, "s.row::v1": 12.0, "a.row": 70.0})


class TheJobsHandTheirRunsToThePriceStep(unittest.TestCase):
    """the service's seams: what each job kind writes for its price step's child (--ran)"""
    JUNIT = ('<?xml version="1.0" encoding="UTF-8"?>\n<testsuite name="(empty)" tests="3">\n'
             '<testcase name="tooling.warm_off_taken" classname="tooling.warm_off_taken" time="5.60086" status="run">\n'
             '<properties/><system-out></system-out></testcase>\n'
             '<testcase name="f.fail" classname="f.fail" time="3.1" status="fail"><failure message="Failed"/></testcase>\n'
             '<testcase name="v.skip" classname="v.skip" time="0.001" status="notrun"><skipped message="SKIP"/></testcase>\n'
             '</testsuite>\n')

    def setUp(self):
        self.S = tps.tempfile.mkdtemp(prefix="upg9-")
        self.addCleanup(tps.shutil.rmtree, self.S, True)
        jobd.ensure(self.S)
        self.svc = jobd.Service(self.S)
        self.addCleanup(os.close, self.svc.r)
        self.addCleanup(os.close, self.svc.w)
        self.ran = []

        def spawn(job, cmd, log, cwd, out=None):
            if "price-step" in cmd:
                self.ran.append(read(cmd[cmd.index("--ran") + 1], json.load))
                with open(cmd[-1], "w") as f:
                    json.dump({"over": []}, f)
            return mock.Mock(wait=lambda: 0)
        self.svc.spawn = spawn
        self.svc.build_phase = lambda *a: (None, [])
        self.svc.card_phase = lambda *a: None

    def test_the_junits_rows_and_seconds(self):
        p = os.path.join(self.S, "j.xml")
        with open(p, "w") as f:
            f.write(self.JUNIT)
        self.assertEqual(jobd.junit_run(jobd.junit_cases(p)), {"tooling.warm_off_taken": 5.60086, "f.fail": None})

    def test_a_card_job_hands_its_junit(self):
        tips = {"studio": LANE}
        j = dict(jobs.new_job("J-card", "card", "/w/lane", tips, ["--short", "30", "--", "ctest", "-R", "^x$"], "toy", "at"),
                 started="2026-12-09T19:28:26+01:00")

        def card(j, log):
            j["junit_run"] = {"tooling.warm_off_taken": 5.6, "f.fail": None}
            return "PASS", [], False, {"tooling.warm_off_taken", "f.fail", "v.skip"}
        self.svc.card = card
        with mock.patch.object(jobd, "tips", return_value=tips), \
                mock.patch.object(jobd.subprocess, "run", return_value=mock.Mock(returncode=0)):
            self.svc.work(j, os.path.join(self.S, "logs", "J-card.log"))
        self.assertEqual(self.ran, [{"ran": ["f.fail", "tooling.warm_off_taken"], "secs": {"tooling.warm_off_taken": 5.6},
                                     "tip": None, "since": "2026-12-09T19:28:26+01:00"}])

    def test_a_test_job_hands_its_calls_ran_rows_and_tip(self):
        tips = {"studio": LANE}
        j = dict(jobs.new_job("J-test", "test", "/w/lane", tips, ["--subsystem", "a"], "toy", "at"), tree_use=1,
                 started="2026-12-09T18:58:00+01:00")

        def call(j, log, tree, spec, args, judge_declared=False):
            j["rec"] = {"selected": ["f.row", "x.row"], "ran_rows": ["f.row"], "tip": LANE[:12]}
            return "PASS", [], 0
        self.svc.call = call
        with mock.patch.object(jobd, "tips", return_value=tips), \
                mock.patch.object(jobd, "listed_specs", return_value=[{"spec": "LANE", "worktree": "/w/lane"}]):
            self.svc.work(j, os.path.join(self.S, "logs", "J-test.log"))
        self.assertEqual(self.ran, [{"ran": ["f.row"], "secs": None, "tip": LANE[:12], "since": "2026-12-09T18:58:00+01:00"}])


if __name__ == "__main__":
    unittest.main()
