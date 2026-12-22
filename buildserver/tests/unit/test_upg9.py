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


def rec(suite, s, ts, tip, data="h", verdict="PASS", inframe=0, arm=None, run=None, tree=None, bt="Debug"):
    return {"source": "run", "suite": suite, "arm": arm, "seconds": s, "ts": f"2026-12-09T{ts}+01:00", "verdict": verdict,
            "declaration": {"hash": "d"}, "data_hash": data, "inframe": inframe, "env": tps.ENV, "run": run or f"r{ts}-{tip[:4]}",
            "config": {"build_type": bt, "options": {"JAH_CONFIGURED_SOURCE_DIR": tree} if tree else {}},
            "tip": {"studio": tip}}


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

    def child(self, job=None, unpriced=False):
        out = os.path.join(self.T, "o.json")
        argv = [self.tree, out]
        if job is not None:
            rf = os.path.join(self.T, "ran.json")
            with open(rf, "w") as f:
                json.dump(job, f)
            argv = [self.tree, "--ran", rf, out]
        self.assertEqual(jobd.price_child(argv), 0)
        o = read(out, json.load)
        return (o["over"], o["unpriced"]) if unpriced else o["over"]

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

    def test_a_ran_row_with_no_price_of_its_own_is_named_never_judged_at_another_version(self):
        # (a failed run, or a call record whose tip wrote no record since the job began: no own price, no own version - never
        # another tree's line; NAMED, never silently skipped: FINAL-READ-5c3779538)
        self.assertEqual(self.child({"ran": ["f.row"], "secs": {}, "tip": None, "since": None}, unpriced=True),
                         ([["a.row", 70.0, 60.0]], {"f.row": "ran"}))
        job = {"ran": ["f.row"], "secs": None, "tip": LANE[:12], "since": "2026-12-09T19:00:00+01:00"}
        self.assertEqual(self.child(job, unpriced=True), ([["a.row", 70.0, 60.0]], {"f.row": "ran"}))
        # this job's own record compiled in its frames (no fact) at ITS version 3c32, OVER its budget on that run (12 > 10: the
        # compile may be the 2 s - it proves nothing); another tree's run of the old code f806 came after it, before the price
        # step: the table's line is f806's 10.18 - never this job's judgement
        self.write_runs("2026-12-09-spec-b3d361954b.jsonl", rec("f.row", 12.0, "19:30:00", LANE, data="3c32", inframe=2))
        self.write_runs("2026-12-09-spec-69fb3a7f5b.jsonl", rec("f.row", 10.18, "19:31:00", OTHER, data="f806"))
        job = {"ran": ["f.row"], "secs": None, "tip": LANE[:12], "since": "2026-12-09T19:29:00+01:00"}
        self.assertEqual(self.child(job, unpriced=True), ([["a.row", 70.0, 60.0]], {"f.row": "compiled"}))


class NeverPricedRowsArePriced(unittest.TestCase):
    """FINAL-READ-060415b57's RED: names that could NEVER be a fact - a COLD session's verdicts (their arm records carry no
    coldRow: the box's shadercache.corrupt_layer) and a row that compiles in its frames on every run (engine.lod_rule_parity,
    samples.cold_open.open, scripting.e2e.sky_swap_transient) - were UNPRICED on every land: NO VERDICT for good. The lead's
    ruling: (1) an arm of a COLD row is priced as its row is; (2) a run that compiled in its frames is judged at its own seconds
    at or under its budget (a compile only adds time), listed; over it, UNPRICED "compiled"."""
    write_runs = tps.PriceStep.write_runs
    child = TheFact.child
    CC = "cccccccccccc" + "0" * 28

    def setUp(self):
        tps.PriceStep.setUp(self)

    def cold_session(self, ts, run, s=19.0):
        return [dict(rec("s.row", s, ts, self.CC, inframe=357, run=run), coldRow=True),
                rec("s.row", 2.7, ts, self.CC, arm="s.row.v1", inframe=None, run=run),
                rec("s.row", 2.7, ts, self.CC, arm="s.row.v2", inframe=None, run=run)]

    def test_a_cold_sessions_verdicts_are_facts(self):
        recs = self.cold_session("19:10:00", "R")
        self.assertEqual(prices.own_prices(recs, self.CC[:12], at("19:00:00"), ["s.row"]),
                         {"s.row": 19.0, "s.row::v1": 2.7, "s.row::v2": 2.7})
        # (the table too: fold prices them by the same fact)
        self.assertEqual(prices.prices(prices.fold(prices.parse(""), recs)), {"s.row": 19.0, "s.row::v1": 2.7, "s.row::v2": 2.7})
        # control: the row not COLD and its run compiled - its verdicts are no fact
        warm = [dict(r, coldRow=None) for r in recs]
        self.assertEqual(prices.own_prices(warm, self.CC[:12], at("19:00:00"), ["s.row"]), {})

    def test_a_run_that_compiled_within_its_budget_is_judged_at_its_own_seconds(self):
        self.write_runs("2026-12-09-spec-ccccccccc.jsonl", rec("f.row", 4.4, "19:10:00", self.CC, inframe=2))
        job = {"ran": ["f.row"], "secs": None, "tip": self.CC[:12], "since": "2026-12-09T19:00:00+01:00"}
        out = os.path.join(self.T, "o.json")
        self.assertEqual(self.child(job, unpriced=True), ([], {}))
        self.assertEqual(read(out, json.load)["compiled"], ["f.row"])
        # over its budget with a compile: UNPRICED "compiled", never OVER on it, never passed
        self.write_runs("2026-12-09-spec-cccccccc2.jsonl", rec("f.row", 10.5, "19:11:00", "dddddddddddd" + "0" * 28, inframe=2))
        job = dict(job, tip="dddddddddddd")
        self.assertEqual(self.child(job, unpriced=True), ([], {"f.row": "compiled"}))

    def test_the_readers_four_kinds_read_priced(self):
        # (final-read-2/test_reader_neverlands.py's records: three earlier runs and the land's, all of the same shape)
        for k, ts in enumerate(("17:00:00", "18:00:00", "19:10:00")):
            self.write_runs(f"2026-12-09-spec-ccccccccc{k}.jsonl", *self.cold_session(ts, f"R{k}"),
                            rec("f.row", 3.0, ts, self.CC, inframe=2, run=f"F{k}"))
        job = {"ran": ["s.row", "f.row"], "secs": None, "tip": self.CC[:12], "since": "2026-12-09T19:00:00+01:00",
               "own": ["s.row", "f.row"], "spec": None}
        self.assertEqual(self.child(job, unpriced=True), ([], {}))

    def test_a_land_names_the_compile_in_its_warn(self):
        check = ALandJobsOwnUnpricedRowIsAWarn.check(self, ["f.row"])
        L = tps.land(self, check, [], {"f.row": "compiled"})
        self.assertIn("WARN price: f.row unpriced (compiled in its frames, over its budget)", L["body"])


class NoPriceOfItsOwnAtItsVersion(unittest.TestCase):
    """FINAL-READ-5c3779538's RED: a land check's own row ran, PASS, compiled in its frames (no price fact); the lane's earlier job
    priced it at 70 s at the SAME version - the base judged it OVER, the first tip let it land unjudged. The lead's ruling: the
    table's line judges it when that line is at the version of THIS job's own record of it"""
    write_runs = tps.PriceStep.write_runs
    child = TheFact.child
    PRE, LANDED = "aaaaaaaaaaaa" + "0" * 28, "bbbbbbbbbbbb" + "0" * 28

    def setUp(self):
        tps.PriceStep.setUp(self)
        self.write_runs("2026-12-09-spec-aaaaaaaaa.jsonl", rec("f.row", 70.0, "17:00:00", self.PRE))   # (a fact, 70 s)
        self.write_runs("2026-12-09-spec-bbbbbbbbb.jsonl", rec("f.row", 75.0, "19:10:00", self.LANDED, inframe=2))

    def test_judged_at_the_tables_line_at_its_own_records_version(self):
        job = {"ran": ["f.row"], "secs": None, "tip": self.LANDED[:12], "since": "2026-12-09T19:00:00+01:00"}
        self.assertEqual(self.child(job, unpriced=True), ([["f.row", 70.0, 10.0]], {}))


class ServedOwnRows(unittest.TestCase):
    """the served side (the lead's ruling (2)): a land job's lane's own row the check SERVED is judged at the table only at THIS
    tree's version of it (its newest record's), never at whichever tree ran the row newest; else UNPRICED, named"""
    write_runs = tps.PriceStep.write_runs
    child = TheFact.child

    def setUp(self):
        tps.PriceStep.setUp(self)
        calls = jobd.local.path("calls", "lane-x.jsonl", lead=jobd.LEAD)
        os.makedirs(os.path.dirname(calls), exist_ok=True)
        with open(calls, "w") as f:
            f.write(json.dumps({"id": "c1", "tip": LANE[:12]}) + "\n")
        self.addCleanup(os.remove, calls)
        self.job = {"ran": ["a.row"], "secs": None, "tip": "f" * 12, "since": "2026-12-09T19:40:00+01:00", "own": ["f.row"],
                    "spec": "LANE-X"}

    def test_at_this_trees_version_the_tables_line_judges(self):
        self.write_runs("2026-12-09-spec-b3d361954.jsonl", rec("f.row", 12.0, "18:59:12", LANE, data="3c32", tree=self.tree))
        self.assertEqual(self.child(self.job, unpriced=True), ([["f.row", 12.0, 10.0]], {"a.row": "ran"}))

    def test_another_trees_newer_version_is_never_this_trees_price(self):
        # (the fact's shape, served: this tree's record 3c32, then another tree's run of the old code f806 - the table's line):
        # judged at this tree's own 12.0 (SERVER-UPG-10: tree_prices), never at the other tree's 4.0
        self.write_runs("2026-12-09-spec-b3d361954.jsonl", rec("f.row", 12.0, "18:59:12", LANE, data="3c32", tree=self.tree),
                        rec("f.row", 4.0, "19:19:00", LANE, data="f806", tree="/another/tree"))   # (another tree, same sha)
        self.assertEqual(self.child(self.job, unpriced=True), ([["f.row", 12.0, 10.0]], {"a.row": "ran"}))
        # (a served row that is not the lane's own: the table's, as before)
        self.assertEqual(self.child(dict(self.job, own=[]), unpriced=True), ([], {"a.row": "ran"}))

    def test_no_price_of_this_trees_own_nor_at_its_version_is_named(self):
        # (this tree's record at 3c32 FAILED: no fact of its own; the table's line is the other tree's f806 - UNPRICED, named)
        self.write_runs("2026-12-09-spec-b3d361954.jsonl",
                        rec("f.row", 2.0, "18:59:12", LANE, data="3c32", tree=self.tree, verdict="FAIL"),
                        rec("f.row", 4.0, "19:19:00", LANE, data="f806", tree="/another/tree"))
        self.assertEqual(self.child(self.job, unpriced=True), ([], {"a.row": "ran", "f.row": "served"}))


class SinceLowered(unittest.TestCase):
    """price_child opens a runs file older than the table's `through` when the job's own records may be in it (jobd.py's lowered
    `since`): another job's price step advanced `through` past the file's last write, after this job began"""
    write_runs = tps.PriceStep.write_runs
    child = TheFact.child

    def test_the_jobs_own_record_in_a_file_older_than_through_is_read(self):
        with open(self.table, "w") as f:
            f.write(f"# env {tps.ENV['card']} {tps.ENV['fields']['driver']}\n# through 2026-12-09T19:20:00+01:00\n"
                    "f.row 5 d.old.Debug r0\n")
        self.write_runs("2026-12-09-spec-b3d361954.jsonl", rec("f.row", 10.5, "19:05:00", LANE))
        mtime = at("19:06:00").timestamp()
        os.utime(os.path.join(self.runs, "2026-12-09-spec-b3d361954.jsonl"), (mtime, mtime))
        job = {"ran": ["f.row"], "secs": None, "tip": LANE[:12], "since": "2026-12-09T19:00:00+01:00"}
        self.assertEqual(self.child(job, unpriced=True), ([["f.row", 10.5, 10.0]], {}))

    setUp = tps.PriceStep.setUp


class OwnPrices(unittest.TestCase):
    """prices.own_prices: only this call's records - its tip, since the job began, of a row it ran, a price's fact"""

    def test_only_this_calls_records_count(self):
        recs = [rec("f.row", 5.65, "18:59:12", LANE), rec("f.row", 4.0, "19:19:17", OTHER),   # (another tree)
                rec("f.row", 3.0, "18:00:00", LANE),                                            # (before the job began)
                rec("f.row", 2.0, "19:00:00", LANE, verdict="FAIL"),                            # (no PASS)
                rec("f.row", 1.0, "19:00:01", LANE, inframe=3),                                 # (compiled in its frames)
                rec("x.row", 1.0, "19:00:02", LANE),                                            # (served, not ran)
                rec("f.row", 0.5, "19:00:04", LANE, bt="Release"),                              # (a Release run: never)
                rec("f.row", 6.0, "19:00:03", LANE)]                                            # (a second run: the lowest)
        self.assertEqual(prices.own_prices(recs, LANE[:12], at("18:58:00"), ["f.row"]), {"f.row": 5.65})
        self.assertEqual(prices.own_prices(recs, OTHER[:12], at("18:58:00"), ["f.row"]), {"f.row": 4.0})
        self.assertEqual(prices.own_prices(recs, None, at("18:58:00"), ["f.row"]), {})   # (no tip: none)

    def test_a_sessions_verdicts_are_its_rows(self):
        recs = [rec("s.row", 30.0, "19:00:00", LANE, run="R"), rec("s.row", 12.0, "19:00:00", LANE, arm="s.row.v1", run="R")]
        self.assertEqual(prices.own_prices(recs, LANE[:12], at("18:58:00"), ["s.row"]), {"s.row": 30.0, "s.row::v1": 12.0})


class Judged(unittest.TestCase):
    def test_a_ran_row_and_its_verdicts_leave_the_table(self):
        rows = {"f.row": (10.18, "f806", "r"), "s.row": (30.0, "v", "r"), "s.row::v1": (12.0, "v", "r"), "a.row": (70.0, "v", "r")}
        table = {n: s for n, (s, _, _) in rows.items()}
        self.assertEqual(prices.judged(rows, {"f.row", "s.row"}, {"f.row": 5.6}, {}), {"f.row": 5.6, "a.row": 70.0})
        self.assertEqual(prices.judged(rows, None, {"f.row": 5.6}, {}), table)   # (cannot say what it ran: the table's)
        self.assertEqual(prices.judged(rows, {"f.row"}, {"x.row": 1.0}, {}), {"s.row": 30.0, "s.row::v1": 12.0, "a.row": 70.0})
        # a held name with no own price: the table's line ONLY at the version `at` names (its own record's) - per name
        self.assertEqual(prices.judged(rows, {"f.row", "s.row"}, {}, {"f.row": "3c32", "s.row": "v", "s.row::v1": "w"}),
                         {"s.row": 30.0, "a.row": 70.0})
        # (an own price beats a same-version line)
        self.assertEqual(prices.judged(rows, {"f.row"}, {"f.row": 5.6}, {"f.row": "f806"})["f.row"], 5.6)

    def test_the_law_names_a_rows_verdicts_never_a_measure_row(self):
        tests = [{"name": "s.row", "properties": [{"name": "JAH_VERDICTS", "value": "v1;v2"}]}, {"name": "f.row"},
                 {"name": "m.row", "properties": [{"name": "LABELS", "value": ["measure"]}]}, {"name": "x.row"}]
        self.assertEqual(prices.law_names(tests, {"s.row", "f.row", "m.row"}), {"s.row", "s.row::v1", "s.row::v2", "f.row"})


class AClaimedPriceRedOfAnUnpricedRowStands(unittest.TestCase):
    def test_unpriced_stands_priced_closes(self):
        c = "f.row (over its budget)"
        closed, red = prices.claimed_closes({c: "owed"}, [], {"f.row"}, {}, ["f.row"])
        self.assertEqual(closed, {})
        self.assertIn("UNPRICED", red[c])
        # (a verdict's claim by its declared name `<row>.<v>`)
        v = "s.row.v1 (over its budget)"
        self.assertIn(v, prices.claimed_closes({v: "owed"}, [], {"s.row"}, {"s.row": ["v1"]}, ["s.row::v1"])[1])
        # control: priced (no UNPRICED name) and within its budget - closed
        self.assertEqual(prices.claimed_closes({c: "owed"}, [], {"f.row"}, {}, [])[0],
                         {c: {"row": "f.row", "price": "within its budget at the landing"}})


class ALandJobsOwnUnpricedRowIsAWarn(unittest.TestCase):
    """Service.land after the check: an OWN row UNPRICED is a `WARN price: <row> unpriced` line, never a verdict (WORKSPACE-
    CLEANUP R2; it was NO VERDICT); another row's is said; a CLAIMED price red of an unpriced row still stands (a claim, not a
    price verdict: REFUSED, back)"""
    def check(self, own):
        c = "f.row (over its budget)"
        W = {"reds_closed": {}, "reds_claimed_red": {}, "reds_claim_owed": {c: "a PRICE red: the price step's"}}
        return {"rec": {"id": "c", "v": 2, "exit": 0, "ran": 1, "served": 0, "selected": ["f.row"], "own": own,
                        "ran_rows": ["f.row"]}, "landing": {"door": {"seq": 7}, "record": W}}

    def test_own_unpriced_is_a_warn(self):
        L = tps.land(self, self.check(["f.row"]), [], {"f.row": "ran"})
        self.assertTrue(L["head"].startswith(jobs.CLAIM_REFUSED), L["head"])   # (the claim stands: back)
        self.assertEqual((L["state"], L["steps"][-1]), ("back", "end"))
        self.assertIn("WARN price: f.row unpriced", L["body"])
        self.assertTrue(any(x.startswith("UNPRICED") and "f.row" in x for x in L["body"]), L["body"])
        self.assertIn("UNPRICED", L["record"]["reds_claimed_red"]["f.row (over its budget)"])
        # control: the row is not the lane's own - said with no WARN (its claim still stands: REFUSED, back)
        L = tps.land(self, self.check([]), [], {"f.row": "ran"})
        self.assertTrue(L["head"].startswith(jobs.CLAIM_REFUSED), L["head"])
        self.assertTrue(any(x.startswith("UNPRICED") for x in L["body"]), L["body"])
        self.assertFalse(any(x.startswith("WARN price:") for x in L["body"]), L["body"])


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
                                     "tip": None, "since": "2026-12-09T19:28:26+01:00", "own": None,
                                     "selected": ["f.fail", "tooling.warm_off_taken", "v.skip"], "spec": None}])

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
        self.assertEqual(self.ran, [{"ran": ["f.row"], "secs": None, "tip": LANE[:12], "since": "2026-12-09T18:58:00+01:00",
                                     "own": None, "selected": ["f.row", "x.row"], "spec": None}])


if __name__ == "__main__":
    unittest.main()
