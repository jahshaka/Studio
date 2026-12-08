"""SERVER-UPG-1 (3): THE ROW PRICES (lib/prices.py; the lead repo's SPECS/TEST_COST_1_SPEC.md stage D, ruled calls 4-6) - fed records
and table texts only (no runs dir, no box, no clock). Run: python3 -I -B -m unittest discover -s buildserver/tests/unit"""
import os
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "lib"))
import prices  # noqa: E402

ENV = {"card": "d7446d5d9673ea94", "fields": {"driver": "615.71.09"}}


def rec(suite, s, ts, verdict="PASS", decl="d1", data="h1", inframe=0, env=ENV, **kw):
    return dict({"source": "run", "suite": suite, "arm": None, "seconds": s, "ts": f"2026-12-07T{ts}+01:00", "verdict": verdict,
                 "declaration": {"hash": decl}, "data_hash": data, "inframe": inframe, "env": env, "run": f"r{ts}",
                 "config": {"build_type": "Debug"}}, **kw)


def table(*records, text=""):
    return prices.prices(prices.fold(prices.parse(text), list(records)))


class ThePrice(unittest.TestCase):
    """call 4: the LOWEST PASS seconds of record for the row's CURRENT version at this box's card and driver, no in-frame compile
    unless COLD"""

    def test_the_lowest_pass_of_the_current_version(self):
        self.assertEqual(table(rec("a.row", 9.0, "10:00:00"), rec("a.row", 7.5, "11:00:00"), rec("a.row", 8.0, "12:00:00")),
                         {"a.row": 7.5})
        # a FAIL, a served record and a run with in-frame compiles are no price
        self.assertEqual(table(rec("a.row", 9.0, "10:00:00"), rec("a.row", 1.0, "11:00:00", verdict="FAIL"),
                               dict(rec("a.row", 2.0, "11:30:00"), source="served from x"),
                               rec("a.row", 3.0, "12:00:00", inframe=6)), {"a.row": 9.0})

    def test_a_cold_row_prices_with_its_compiles(self):
        self.assertEqual(table(rec("c.cold", 30.0, "10:00:00", inframe=53, coldRow=True)), {"c.cold": 30.0})

    def test_a_new_version_restarts_the_price(self):
        old = [rec("a.row", 5.0, "10:00:00"), rec("a.row", 9.0, "12:00:00", decl="d2")]
        self.assertEqual(table(*old), {"a.row": 9.0})   # (the newest record's declaration: d2's own PASS alone)
        self.assertEqual(table(rec("a.row", 5.0, "10:00:00"), rec("a.row", 9.0, "12:00:00", data="h2")), {"a.row": 9.0})
        # the current version with no PASS yet: unpriced
        self.assertEqual(table(rec("a.row", 5.0, "10:00:00"), rec("a.row", 9.0, "12:00:00", decl="d2", verdict="FAIL")), {})

    def test_another_card_or_driver_is_not_this_box(self):
        other = {"card": "ffff", "fields": {"driver": "615.71.09"}}
        self.assertEqual(table(rec("a.row", 1.0, "10:00:00", env=other), rec("a.row", 5.0, "11:00:00")), {"a.row": 5.0})
        # the newest record names a new driver: the table restarts, the old driver's lines dropped
        t = prices.text(prices.fold(prices.parse(""), [rec("a.row", 5.0, "10:00:00"), rec("b.row", 2.0, "10:00:00")]))
        nd = {"card": "d7446d5d9673ea94", "fields": {"driver": "620.01"}}
        self.assertEqual(table(rec("a.row", 6.0, "13:00:00", env=nd), text=t), {"a.row": 6.0})

    def test_an_arm_prices_pool_and_session_by_its_short_name(self):
        arms = [rec("pool.editor", 20.0, "10:00:00", run="R1"),
                rec("pool.editor", 1.67, "10:00:00", run="R1", arm="editor.build_scene", inframe=None),
                rec("rtreflect.lag_law", 0.9, "10:00:00", arm="rtreflect.lag_law.k14")]
        self.assertEqual(table(*arms), {"pool.editor": 20.0, "pool.editor::build_scene": 1.67, "rtreflect.lag_law::k14": 0.9})
        # an arm counts no compiles of its own: its row's record of the same run answers for it
        busy = [rec("pool.editor", 20.0, "10:00:00", run="R2", inframe=4),
                rec("pool.editor", 1.67, "10:00:00", run="R2", arm="editor.build_scene", inframe=None)]
        self.assertEqual(table(*busy), {})


class TheTable(unittest.TestCase):
    def test_an_update_folds_only_what_is_new_and_round_trips(self):
        t1 = prices.fold(prices.parse(""), [rec("a.row", 5.0, "10:00:00"), rec("b.row", 2.0, "10:00:00")])
        text = prices.text(t1)
        self.assertEqual(prices.parse(text), t1)
        # a reader takes the first two fields (the price file's form)
        self.assertEqual({ln.split()[0]: float(ln.split()[1]) for ln in text.splitlines() if ln and not ln.startswith("#")},
                         {"a.row": 5.0, "b.row": 2.0})
        # a record older than `through` is not folded again; a newer lower one is; folding twice changes nothing
        t2 = prices.fold(prices.parse(text), [rec("a.row", 1.0, "09:00:00"), rec("a.row", 4.0, "11:00:00")])
        self.assertEqual(prices.prices(t2), {"a.row": 4.0, "b.row": 2.0})
        self.assertEqual(prices.fold(t2, [rec("a.row", 4.0, "11:00:00")]), t2)

    def test_no_records_no_prices(self):
        # call 6: no prices means none - an empty table is empty, never an error
        self.assertEqual(table(), {})
        self.assertEqual(prices.parse(""), {"env": None, "through": None, "rows": {}})


class TheBudgetLaw(unittest.TestCase):
    """call 5: the budget law (Studio's tests/hygiene/row_budget.py `over`, its one definition) is the price step's judge: a row the
    LAND job's lane added or changed over its budget is RED, any other is listed"""

    def test_own_rows_over_are_red_others_listed(self):
        over = [("f.slow", 12.0, 10.0), ("a.slow", 61.0, 60.0)]
        red, lines = prices.over_lines(over, own={"f.slow"})
        self.assertTrue(red)
        self.assertEqual(lines, ["OVER f.slow 12 > 10 - the lane's own row: RED", "OVER a.slow 61 > 60"])
        self.assertEqual(prices.over_lines(over), (False, ["OVER f.slow 12 > 10", "OVER a.slow 61 > 60"]))   # (not a land job)
        self.assertEqual(prices.over_lines([], own={"f.slow"}), (False, []))

    def test_a_verdict_over_its_budget_is_listed_and_red_by_its_row(self):
        # (TEST-COST-1 B2's FINAL-READ-32ef21020 S1: a session verdict's price is `<row>::<verdict>`, judged against its own
        # budget - it was neither listed nor red, the job's rows being ROW names)
        over = [("gi.bounce_series.high::fade", 11.92, 10.0)]
        row = {"gi.bounce_series.high"}
        self.assertEqual(prices.over_lines(over, own=row, mine=row),
                         (True, ["OVER gi.bounce_series.high::fade 11.92 > 10 - the lane's own row: RED"]))
        self.assertEqual(prices.over_lines(over, mine=row), (False, ["OVER gi.bounce_series.high::fade 11.92 > 10"]))
        # (control: another row's verdict is not this job's)
        self.assertEqual(prices.over_lines(over, own={"gi.other"}, mine={"gi.other"}), (False, []))

    def test_a_declared_price_is_quiet_only_where_the_diff_does_not_reach(self):
        # (SPECS/REDS_SYSTEM_1_SPEC.md call C5, the owner's: an OWN row or verdict over its budget is RED with NO declared door; a
        # declared price is quiet only for a row the lane's diff does not reach - `<row>::<v>` matched as the declared `<row>.<v>`,
        # the first cell's name before its " (" note)
        names = prices.declared_names({"gi.bounce_series.high.fade (over its budget)": {}, "gi.walk_rough.seam": {}})
        self.assertEqual(names, {"gi.bounce_series.high.fade", "gi.walk_rough.seam"})
        over = [("gi.bounce_series.high::fade", 11.92, 10.0)]
        row = {"gi.bounce_series.high"}
        # not reached: listed DECLARED, never red
        self.assertEqual(prices.over_lines(over, own=set(), mine=row, declared=names),
                         (False, ["OVER gi.bounce_series.high::fade 11.92 > 10 - DECLARED"]))
        # reached (the lane's own), declared or not: RED - listed though its check did not select it (the landing skip)
        for decl in (names, set(), None):
            self.assertEqual(prices.over_lines(over, own=row, mine=set(), declared=decl),
                             (True, ["OVER gi.bounce_series.high::fade 11.92 > 10 - the lane's own row: RED"]))
        # not reached, undeclared: listed bare
        self.assertEqual(prices.over_lines(over, own=set(), mine=row, declared=set()),
                         (False, ["OVER gi.bounce_series.high::fade 11.92 > 10"]))


class TheBuildType(unittest.TestCase):
    def test_the_build_type_is_part_of_the_version(self):
        # (FINAL-READ-8cb56e9d9 (3)(b): a Release run's seconds are never the Debug price - its run restarts the price, its own)
        debug = dict(rec("a.row", 9.0, "10:00:00"), config={"build_type": "Debug"})
        release = dict(rec("a.row", 2.0, "09:00:00"), config={"build_type": "Release"})
        self.assertEqual(table(release, debug), {"a.row": 9.0})
        self.assertNotEqual(prices.version_of(debug), prices.version_of(release))

    def test_a_release_run_never_restarts_the_debug_price(self):
        # (SERVER-UPG-4 (5): A -> B -> A, each folded by its own price step as the server does - the Debug history kept; a
        # Release record alone prices nothing; a record with no build type is no Debug run)
        debug = lambda s, ts: rec("a.row", s, ts)   # noqa: E731 (rec's build type: Debug)
        release = dict(rec("a.row", 2.0, "11:00:00"), config={"build_type": "Release"})
        t = prices.fold(prices.parse(""), [debug(5.0, "10:00:00")])
        t = prices.fold(prices.parse(prices.text(t)), [release])
        self.assertEqual(prices.prices(t), {"a.row": 5.0})
        t = prices.fold(prices.parse(prices.text(t)), [debug(7.0, "12:00:00")])
        self.assertEqual(prices.prices(t), {"a.row": 5.0})
        self.assertEqual(table(release), {})
        self.assertEqual(table(dict(rec("a.row", 2.0, "11:00:00"), config={})), {})


class ClaimedPriceReds(unittest.TestCase):
    """REDS-SYSTEM-1 stage 3 walk 5: a claimed `<row> (over its budget)` closes at the land job's price step when its row RAN in
    the check (the record's `ran_rows`: never a served row), or it is a DECLARED verdict of a row that ran, and has NO OVER line;
    still OVER, not run, or no answer - it stands, the lane's (prices.claimed_closes)"""
    V = {"gi.bounce_series": ["high_fade", "low"]}

    def test_a_claimed_price_red_under_its_budget_and_run_closes(self):
        closed, red = prices.claimed_closes(["gi.a (over its budget)"], [("gi.b", 14.0, 10.0)], {"gi.a", "gi.b"}, {})
        self.assertEqual((closed, red), ({"gi.a (over its budget)": {"row": "gi.a", "price": "within its budget at the landing"}}, {}))

    def test_still_over_or_not_run_stands(self):
        closed, red = prices.claimed_closes(["gi.a (over its budget)", "gi.c (over its budget)"], [("gi.a", 14.0, 10.0)], {"gi.a"},
                                            {})
        self.assertEqual(closed, {})
        self.assertIn("OVER gi.a 14 > 10", red["gi.a (over its budget)"])
        self.assertIn("did not run in the landing's check", red["gi.c (over its budget)"])

    def test_a_session_verdict_by_its_declared_name_and_its_row(self):
        c = "gi.bounce_series.high_fade (over its budget)"
        _, red = prices.claimed_closes([c], [("gi.bounce_series::high_fade", 13.8, 10.0)], {"gi.bounce_series"}, self.V)
        self.assertIn("OVER gi.bounce_series::high_fade 13.8 > 10", red[c])
        closed, _ = prices.claimed_closes([c], [("gi.bounce_series::low", 12.0, 10.0)], {"gi.bounce_series"}, self.V)
        self.assertEqual(list(closed), [c])   # (another verdict's OVER line is that verdict's)

    def test_a_served_row_never_closes_a_claim(self):
        # (FINAL-READ-6e72ff763 arm 2: the check's `selected` is ran + served) a row SELECTED but SERVED is not in `ran_rows`
        closed, red = prices.claimed_closes(["a.row (over its budget)"], [], set(), {})
        self.assertEqual(closed, {})
        self.assertIn("did not run in the landing's check", red["a.row (over its budget)"])

    def test_a_dotted_row_is_no_verdict_of_its_prefix_row(self):
        # (FINAL-READ-6e72ff763 arm 1: 96 row pairs `A` < `A.x` on this box) `app.window_answers.clean` is a ROW of its own -
        # only `app.window_answers` ran (or `.clean` was deleted): its claim stands; a DECLARED verdict of a ran row still closes
        c = "app.window_answers.clean (over its budget)"
        closed, red = prices.claimed_closes([c], [], {"app.window_answers"}, {"app.window_answers": ["dirty"]})
        self.assertEqual(closed, {})
        self.assertIn("did not run in the landing's check", red[c])
        closed, _ = prices.claimed_closes([c], [], {"app.window_answers"}, {"app.window_answers": ["clean"]})
        self.assertEqual(list(closed), [c])

    def test_no_answer_or_no_ran_rows_proves_nothing(self):
        # (the price step answered no budget judgement, or the check's record names no `ran_rows`: nothing is proved - it stands)
        closed, red = prices.claimed_closes(["gi.a (over its budget)"], None, {"gi.a"}, {})
        self.assertEqual(closed, {})
        self.assertIn("answered no budget judgement", red["gi.a (over its budget)"])
        closed, red = prices.claimed_closes(["gi.a (over its budget)"], [], None, {})
        self.assertEqual(closed, {})
        self.assertIn("names no ran rows", red["gi.a (over its budget)"])

    def test_control_a_row_claim_is_not_the_price_steps(self):
        self.assertEqual(prices.claimed_closes(["gi.walk_area"], [("gi.walk_area", 99.0, 10.0)], {"gi.walk_area"}, {}), ({}, {}))


if __name__ == "__main__":
    unittest.main()
