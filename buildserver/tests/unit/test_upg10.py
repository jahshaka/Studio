"""SERVER-UPG-10: A LAND JOB's SERVED OWN ROW IS PRICED FROM ITS TREE's OWN RECORDS. The fact (landing 126, TEST-COST-1-E1; the lead
repo's spikes/test-cost-1/e1/TRIAGE-126.md): the lane's calls ran its 12 own rows at its version (22:00-22:02); its land check
served them; another tree's `test --code` ran the same 12 at the trunk's version during the land (22:22-22:23); the table's ONE
line a row moved to that version and the land's price step found no price at the lane's: 12 UNPRICED, NO VERDICT. The law: a
served row is priced from THIS tree's own newest record of it (prices.tree_prices) - the table answers only for a name the tree
never priced, and for the lane's own row only at that record's version. Fed records, a toy tree - nothing of the box.
Run: python3 -I -B -m unittest discover -s buildserver/tests/unit"""
import json
import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import test_price_step as tps  # noqa: E402   (its toy tree, toy table and toy runs dir; it sets the toy local root first)
import test_upg9 as u9  # noqa: E402
import jobd  # noqa: E402
import prices  # noqa: E402

ROWS = [f"w.row{k:02d}" for k in range(12)]   # (the 12 own rows of the fact, budget 10 each)
INV = '''import json
def ctest_inventory(build):   # (a toy inventory: the fact's 12 rows at budget 10, f.row 10, a session s.row 60 with two verdicts)
    return json.dumps({"tests": [{"name": n, "budget": 10} for n in %r] + [{"name": "f.row", "budget": 10},
                                 {"name": "s.row", "budget": 60, "properties": [{"name": "JAH_VERDICTS", "value": "v1;v2"}]}]}), None
''' % (ROWS,)
LANE, OTHER = u9.LANE, u9.OTHER   # (the lane's tree's tip; the other tree's)


class ServedOwnRowsPricedFromTheTree(unittest.TestCase):
    write_runs = tps.PriceStep.write_runs
    child = u9.TheFact.child

    def setUp(self):
        tps.PriceStep.setUp(self)
        with open(os.path.join(self.tree, "scripts", "gate_graph.py"), "w") as f:
            f.write(INV)
        calls = jobd.local.path("calls", "lane-x.jsonl", lead=jobd.LEAD)
        os.makedirs(os.path.dirname(calls), exist_ok=True)
        with open(calls, "w") as f:
            f.write(json.dumps({"id": "c1", "tip": LANE[:12]}) + "\n")
        self.addCleanup(os.remove, calls)

    def land(self, own):
        """the land check's hand-off: it ran nothing of `own` (served them all), at its rebased tip"""
        return {"ran": [], "secs": None, "tip": "f" * 12, "since": "2026-12-09T22:19:37+01:00", "own": own, "spec": "LANE-X"}

    def mine(self, suite, s, ts, data, **kw):
        return u9.rec(suite, s, ts, LANE, data=data, tree=self.tree, **kw)

    def other(self, suite, s, ts, data, **kw):
        return u9.rec(suite, s, ts, OTHER, data=data, tree="/another/tree", **kw)

    def test_a_the_fact_another_trees_later_run_never_unprices_the_lanes_rows(self):
        # the lane's runs at its version 62ea (2.5-6.5 s, its last row 10.5), then the other tree's at the trunk's 3c32 DURING the
        # land (1.0 s each, the newest records of the rows)
        self.write_runs("2026-12-09-a-b3d361954.jsonl",
                        *[self.mine(n, 10.5 if k == 11 else 2.5 + k * 0.4, f"22:0{k % 3}:{10 + k:02d}", "62ea")
                          for k, n in enumerate(ROWS)])
        self.write_runs("2026-12-09-a-69fb3a7f5.jsonl",
                        *[self.other(n, 1.0, f"22:23:{10 + k:02d}", "3c32") for k, n in enumerate(ROWS)])
        out = os.path.join(self.T, "o.json")
        # 12 of 12 priced (none UNPRICED), each at the LANE's own seconds: its 10.5 OVER, never the other tree's 1.0
        self.assertEqual(self.child(self.land(ROWS), unpriced=True), ([[ROWS[11], 10.5, 10.0]], {}))
        self.assertEqual(u9.read(out, json.load)["compiled"], [])
        # (the race happened: the table's line of every row IS the other tree's, at 3c32)
        self.assertEqual({v.split(".")[1] for _, v, _ in prices.parse(u9.read(self.table, lambda f: f.read()))["rows"].values()},
                         {"3c32"})

    def test_b_an_older_version_of_the_lanes_own_is_never_used(self):
        # the lane priced f.row at 5.0 at 62ea; then changed its file (9a9a) and the row's run there FAILED; the other tree then
        # ran 62ea's code (the table's line back at 62ea, 4.0): neither 62ea price is the lane's - UNPRICED, it must run
        self.write_runs("2026-12-09-a-b3d361954.jsonl", self.mine("f.row", 5.0, "21:00:00", "62ea"),
                        self.mine("f.row", 3.0, "22:00:00", "9a9a", verdict="FAIL"))
        self.write_runs("2026-12-09-a-69fb3a7f5.jsonl", self.other("f.row", 4.0, "22:22:50", "62ea"))
        self.assertEqual(self.child(self.land(["f.row"]), unpriced=True), ([], {"f.row": "served"}))
        # control that reads non-zero: the lane's run at 9a9a passes in 10.5 - priced at it, OVER
        self.write_runs("2026-12-09-b-b3d361954.jsonl", self.mine("f.row", 10.5, "22:01:00", "9a9a"))
        self.assertEqual(self.child(self.land(["f.row"]), unpriced=True), ([["f.row", 10.5, 10.0]], {}))
        self.assertEqual(prices.tree_prices([self.mine("f.row", 5.0, "21:00:00", "62ea"),
                                             self.mine("f.row", 10.5, "22:01:00", "9a9a")]), ({"f.row": 10.5}, {}))

    def test_c_a_failed_or_timeout_never_prices_cold_and_compiled_as_ruled(self):
        # (FAIL and TIMEOUT at the lane's version, lower than its PASS: never its price)
        recs = [self.mine("f.row", 1.0, "22:00:00", "62ea", verdict="FAIL"),
                self.mine("f.row", 0.5, "22:00:01", "62ea", verdict="TIMEOUT"), self.mine("f.row", 6.0, "22:00:02", "62ea")]
        self.assertEqual(prices.tree_prices(recs), ({"f.row": 6.0}, {}))
        self.assertEqual(prices.tree_prices(recs[:2]), ({}, {}))
        # (a COLD session: the row and its verdicts are facts at their seconds, compiled or not - SERVER-UPG-9 round 2)
        cold = [dict(self.mine("s.row", 19.0, "22:00:00", "62ea", inframe=357, run="R"), coldRow=True),
                self.mine("s.row", 2.7, "22:00:00", "62ea", arm="s.row.v1", inframe=None, run="R")]
        self.assertEqual(prices.tree_prices(cold), ({"s.row": 19.0, "s.row::v1": 2.7}, {}))
        # (a run that COMPILED IN ITS FRAMES: no fact - the compiled door, as for a ran row: judged at its own seconds within its
        # budget, listed; over it UNPRICED "compiled", never judged)
        self.write_runs("2026-12-09-a-b3d361954.jsonl", self.mine("f.row", 4.4, "22:00:00", "62ea", inframe=2))
        self.write_runs("2026-12-09-a-69fb3a7f5.jsonl", self.other("f.row", 4.0, "22:22:50", "3c32"))
        out = os.path.join(self.T, "o.json")
        self.assertEqual(self.child(self.land(["f.row"]), unpriced=True), ([], {}))
        self.assertEqual(u9.read(out, json.load)["compiled"], ["f.row"])
        self.write_runs("2026-12-09-b-b3d361954.jsonl", self.mine("f.row", 10.5, "22:01:00", "77aa", inframe=2))
        self.assertEqual(self.child(self.land(["f.row"]), unpriced=True), ([], {"f.row": "compiled"}))
        # (a FAILED run at the lane's version alone, the other tree's PASS at that same version: the table's line at it judges,
        # never the FAIL's 1.0)
        self.write_runs("2026-12-09-c-b3d361954.jsonl", self.mine("f.row", 1.0, "22:02:00", "88bb", verdict="FAIL"))
        self.write_runs("2026-12-09-b-69fb3a7f5.jsonl", self.other("f.row", 12.0, "22:23:00", "88bb"))
        self.assertEqual(self.child(self.land(["f.row"]), unpriced=True), ([["f.row", 12.0, 10.0]], {}))

    def test_d_an_own_row_over_by_its_own_record_is_still_over(self):
        # the lane's own 11 s at 62ea; the other tree's 4 s at the SAME version, later (the table's line 4.0 at 62ea): the lane
        # is judged at its own 11 - OVER; the other tree's at another version changes nothing either
        self.write_runs("2026-12-09-a-b3d361954.jsonl", self.mine("f.row", 11.0, "22:00:00", "62ea"))
        self.write_runs("2026-12-09-a-69fb3a7f5.jsonl", self.other("f.row", 4.0, "22:22:50", "62ea"))
        self.assertEqual(self.child(self.land(["f.row"]), unpriced=True), ([["f.row", 11.0, 10.0]], {}))
        self.assertEqual(prices.parse(u9.read(self.table, lambda f: f.read()))["rows"]["f.row"][0], 4.0)
        self.write_runs("2026-12-09-b-69fb3a7f5.jsonl", self.other("f.row", 4.0, "22:23:50", "3c32"))
        self.assertEqual(self.child(self.land(["f.row"]), unpriced=True), ([["f.row", 11.0, 10.0]], {}))

    def test_e_another_environments_record_never_prices(self):
        # (FINAL-READ-36c7ff3f2's K5) the lane's PASS 4.0 at 62ea under an older card/driver, then its PASS 11.0 at 62ea under the
        # box's (the record the check served): judged at 11 - OVER; never the other environment's 4.0
        old = dict(self.mine("f.row", 4.0, "21:00:00", "62ea"), env={"card": "0ld", "fields": {"driver": "0.9"}})
        new = self.mine("f.row", 11.0, "22:00:00", "62ea")
        self.assertEqual(prices.tree_prices([old, new]), ({"f.row": 11.0}, {}))
        self.write_runs("2026-12-09-a-b3d361954.jsonl", old, new)
        self.assertEqual(self.child(self.land(["f.row"]), unpriced=True), ([["f.row", 11.0, 10.0]], {}))
        # control: the newest record prices, whichever is the lower
        self.assertEqual(prices.tree_prices([dict(old, ts="2026-12-09T23:00:00+01:00"), new]), ({"f.row": 4.0}, {}))

    def test_f_another_trees_record_at_the_same_sha_and_version_never_prices_through_the_tree(self):
        # (the TREE filter of jobd.tree_records: a record at the lane's tip whose build is ANOTHER tree's) another tree at the same
        # sha and version ran the row in 4.0, then the lane's own run in 11.0 (the table's line at 62ea is the lowest of both, 4.0):
        # the tree path holds the lane's own 11 alone - OVER
        self.write_runs("2026-12-09-a-b3d361954.jsonl", u9.rec("f.row", 4.0, "21:00:00", LANE, data="62ea", tree="/another/tree"),
                        self.mine("f.row", 11.0, "22:00:00", "62ea"))
        self.assertEqual([r["seconds"] for r in jobd.tree_records(self.tree, "LANE-X", ["f.row"])], [11.0])
        self.assertEqual(self.child(self.land(["f.row"]), unpriced=True), ([["f.row", 11.0, 10.0]], {}))

    def test_g_a_row_the_lane_made_slow_is_over_at_the_landing(self):
        # (landing 220: scripts/census.py ran 0.3 -> 11 s by the lane's CMake edit; the row's version - its declaration and data -
        # did not move, the check served it, it was not the lane's `own`: judged at the table's 0.16 s, no line) a served row of
        # the check's selection is judged at the tree's NEWEST record: its fast run of an earlier commit is another input's
        fast, slow = self.mine("f.row", 0.3, "21:00:00", "62ea"), self.mine("f.row", 11.0, "22:00:00", "62ea")
        self.write_runs("2026-12-09-a-b3d361954.jsonl", fast, slow)
        job = dict(self.land([]), selected=["f.row", ROWS[0]])
        self.assertEqual(self.child(job, unpriced=True), ([["f.row", 11.0, 10.0]], {}))
        self.assertEqual(self.child(self.land(["f.row"]), unpriced=True), ([["f.row", 11.0, 10.0]], {}))   # (its own row too)
        # controls: a row not selected is the table's (the lowest PASS, 0.3: within); the slowness fixed, no line
        self.assertEqual(self.child(self.land([]), unpriced=True), ([], {}))
        self.write_runs("2026-12-09-b-b3d361954.jsonl", self.mine("f.row", 0.4, "22:30:00", "62ea"))
        self.assertEqual(self.child(job, unpriced=True), ([], {}))
        # a selected row that is not the lane's and that the tree never priced: the table's line at any version (another tree's
        # 12.0), never UNPRICED "it must run"
        self.write_runs("2026-12-09-a-69fb3a7f5.jsonl", self.other(ROWS[0], 12.0, "22:40:00", "3c32"))
        self.assertEqual(self.child(job, unpriced=True), ([[ROWS[0], 12.0, 10.0]], {}))

    def test_h_an_over_line_names_the_row_it_ran_beside(self):
        # (landing 220: gi.glass_escape 14.25 s beside gi.hit_list_demand - 14 of 18 such runs over 9 s, 0 of 31 others - and eleven
        # OVER lines of it showed no pattern) f.row ran 21:59:49-22:00:00; ROWS[1] overlaps it 9 s, ROWS[2] 2 s, ROWS[3] ended
        # before it, ROWS[4] is another call's
        lane = [self.mine("f.row", 11.0, "22:00:00", "62ea", run="R"), self.mine(ROWS[1], 30.0, "21:59:58", "62ea", run="R"),
                self.mine(ROWS[2], 2.0, "21:59:51", "62ea", run="R"), self.mine(ROWS[3], 5.0, "21:59:40", "62ea", run="R"),
                self.mine(ROWS[4], 40.0, "22:00:00", "62ea", run="Q")]
        self.write_runs("2026-12-09-a-b3d361954.jsonl", *lane)
        self.write_runs("2026-12-09-a-69fb3a7f5.jsonl", self.other("f.row", 3.2, "21:00:00", "62ea"))
        job = dict(self.land([]), selected=["f.row"])
        over = self.child(job)
        self.assertIn(["f.row", 11.0, 10.0], over)
        notes = u9.read(os.path.join(self.T, "o.json"), json.load)["beside"]
        self.assertEqual(prices.over_lines(over, own=set(), mine={"f.row"}, notes=notes),
                         [f"OVER f.row 11 > 10 (beside {ROWS[1]} for 9 s; the table: 3.2 at this version)"])
        # controls: alone in its call; the price of no record of the tree (the table's own line) says nothing
        self.assertEqual(prices.beside("f.row", 11.0, lane[:1] + lane[4:], {}),
                         " (beside no other row; the table: no price at this version)")
        self.assertEqual(prices.beside("f.row", 12.0, lane, {}), "")


if __name__ == "__main__":
    unittest.main()
