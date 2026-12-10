"""GATE-EXPOSED (c): THE PRICE STEP's DOOR ROW (Service.land after the check); and the lead's RULING 2: a test job's judgement
of an own red through the land gate's one door, gate.exposed (TheTestJobsJudgement). A row the lead's check record names in
`own_door` (a changed row of a tests-only range: the lead's spec.py) that is RED at the check leaves the UNPRICED stop and is
said owed to the landing that greens it - the land gate's C4 door judged its red; a door row that is not red, and a record
with no `own_door`, take today's path byte for byte. Fed check records through test_price_step's toy land loop - nothing
of the box.
Run: python3 -I -B -m unittest discover -s buildserver/tests/unit"""
import os
import sys
import unittest
from unittest import mock

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import test_price_step as tps  # noqa: E402   (its toy land loop; it sets the toy local root first)
import jobd  # noqa: E402
import jobs  # noqa: E402

DOOR_LINE = ("UNPRICED m.row: an exposed defect's row (the lead's record: own_door / own_changed) - its price is owed to the "
             "landing that greens it")
TODAY_HEAD = ("NO VERDICT: prices: the lane's own row(s) with no price at their version: m.row - judged neither at another "
              "run's version nor passed")
TODAY_BODY = ["seq 7", "UNPRICED (ran with no price fact of its own and no table line at its own record's version; never "
                       "judged): m.row"]


def check(**more):
    """the check step's output: its call record (one own row m.row, ran, red unless `reds` says otherwise) + `more`"""
    r = {"id": "c", "v": 2, "exit": 1, "ran": 1, "served": 0, "selected": ["m.row"], "own": ["m.row"], "ran_rows": ["m.row"],
         "reds": ["m.row"]}
    r.update(more)
    return {"rec": {k: v for k, v in r.items() if v is not None}, "landing": {"door": {"seq": 7}, "record": {}}}


class TheDoorRow(unittest.TestCase):
    def setUp(self):   # (a fixture table: no declared red - never lead main's committed one)
        p = mock.patch.object(jobd, "committed_declared", return_value={})
        p.start()
        self.addCleanup(p.stop)

    def land(self, c):
        return tps.land(self, c, [], {"m.row": "ran"})

    def test_a_red_door_row_leaves_the_stop_and_is_said_owed(self):
        L = self.land(check(own_door=["m.row"]))
        self.assertEqual((L["head"], L["state"]), ("PASS", "landed"), L)
        self.assertIn(DOOR_LINE, L["body"])
        # (a session's verdicts by their `<row>::<v>` names leave with their row)
        L = tps.land(self, check(own_door=["m.row"]), [], {"m.row::seam": "ran"})
        self.assertEqual(L["head"], "PASS", L)
        self.assertIn(DOOR_LINE, L["body"])

    def test_a_green_unpriced_door_row_stays_no_verdict(self):
        L = self.land(check(own_door=["m.row"], reds=None, exit=0))
        self.assertEqual((L["head"], L["body"]), (TODAY_HEAD, TODAY_BODY))
        self.assertNotIn(DOOR_LINE, L["body"])

    def test_a_red_row_not_in_the_door_stays_no_verdict(self):
        L = self.land(check(own_door=["other.row"]))
        self.assertEqual((L["head"], L["body"]), (TODAY_HEAD, TODAY_BODY))

    def test_no_own_door_key_is_todays_answer_byte_for_byte(self):
        L = self.land(check())
        self.assertEqual((L["head"], L["body"], L["state"]), (TODAY_HEAD, TODAY_BODY, "none"))
        # (an EMPTY own_door - a lone ordinary lane, or a batch - reads the same)
        E = self.land(check(own_door=[]))
        self.assertEqual((E["head"], E["body"], E["state"]), (L["head"], L["body"], L["state"]))


class TheSecondProofsRow(unittest.TestCase):
    """the second proof (the lead's ruling on DECISION-declared-row-edit; server-3): a changed row of a PRODUCT range (the
    record's `own_changed`, `own_door` empty) that is RED at the check and proven (the land gate passed it: the price step runs
    only after the gate) leaves the UNPRICED stop; a GREEN unpriced one, and one in neither list, stay NO VERDICT as today"""
    def setUp(self):
        p = mock.patch.object(jobd, "committed_declared", return_value={})
        p.start()
        self.addCleanup(p.stop)

    def land(self, c):
        return tps.land(self, c, [], {"m.row": "ran"})

    def test_a_red_changed_row_of_a_product_range_leaves_the_stop(self):
        L = self.land(check(own_door=[], own_changed=["m.row"], own_base="b" * 40))
        self.assertEqual((L["head"], L["state"]), ("PASS", "landed"), L)
        self.assertIn(DOOR_LINE, L["body"])

    def test_a_green_unpriced_changed_row_stays_no_verdict(self):
        L = self.land(check(own_door=[], own_changed=["m.row"], own_base="b" * 40, reds=None, exit=0))
        self.assertEqual((L["head"], L["body"]), (TODAY_HEAD, TODAY_BODY))

    def test_a_red_row_in_neither_list_stays_no_verdict(self):
        L = self.land(check(own_door=[], own_changed=["other.row"], own_base="b" * 40))
        self.assertEqual((L["head"], L["body"]), (TODAY_HEAD, TODAY_BODY))


class TheDirtyCodeCallsJudgement(unittest.TestCase):
    """jobd.declared_judged of a DIRTY --code call (no run record, #182): a declared red it RAN is handed to the land gate's
    judge_declared with the record's `ran_reds` entry as `ran` (patched here, so the toy reads what the server hands, never a
    second judge); an undeclared red is never handed; a record with no `ran_reds` calls it as before"""
    DECL = {"m.row": {"line": 12, "stage": "1.9", "band": {"law": "class_energy", "lo": -2.0, "hi": -1.5, "unit": "codes"}}}
    RAN = {"verdict": "FAIL", "laws": {"class_energy": {"value": -1.8, "unit": "codes"}}}

    def judged(self, rec, answer):
        import gate
        calls = []

        def judge_declared(P, r, declared, tree, tip, frm=None, **kw):
            calls.append((r, frm, kw))
            return answer
        with mock.patch.object(jobd, "committed_declared", return_value=dict(self.DECL)), \
                mock.patch.object(jobd, "tips", return_value={"studio": "t" * 40}), \
                mock.patch.object(gate, "judge_declared", side_effect=judge_declared):
            out = jobd.declared_judged("/t", rec)
        return out, calls, jobs.test_verdict(1, dict(rec, exit=1), declared=out)[0]

    def test_a_declared_red_it_ran_of_its_kind_passes_as_declared(self):
        out, calls, head = self.judged({"reds": ["m.row"], "own": [], "ran_reds": {"m.row": self.RAN}},
                                       (True, "  red m.row: DECLARED ... (judged on this call's own run ...)"))
        self.assertEqual((out, calls, head), ({"m.row": None}, [("m.row", None, {"ran": self.RAN})], "PASS"))

    def test_the_wrong_kind_is_the_jobs_red(self):
        out, _, head = self.judged({"reds": ["m.row"], "own": [], "ran_reds": {"m.row": dict(self.RAN, verdict="CRASH")}},
                                   (False, "REFUSE row: m.row ended CRASH at ttttttttt, not FAIL"))
        self.assertEqual((out, head), ({"m.row": "REFUSE row: m.row ended CRASH at ttttttttt, not FAIL"}, "RED"))

    def test_an_undeclared_red_is_never_handed_and_is_the_jobs_red(self):
        out, calls, head = self.judged({"reds": ["u.row"], "own": [], "ran_reds": {"u.row": self.RAN}}, (True, ""))
        self.assertEqual((out, calls, head), ({}, [], "RED"))

    def test_a_record_with_no_ran_reds_calls_it_as_before(self):   # (a clean tip, a land job: the record path)
        _, calls, _ = self.judged({"reds": ["m.row"], "own": []}, (True, ""))
        self.assertEqual(calls, [("m.row", None, {})])


class TheTestJobsJudgement(unittest.TestCase):
    """jobd.declared_judged (a test or six job's reds): an own red of the record's `own_door` is judged by the land gate's ONE
    door, gate.exposed (the lead's RULING 2) - patched here (create: lead main's gate.py has none before the lead half), so the
    toy reads which function the server calls and with what, never a second judge"""
    DECL = {"m.row.seam": {"line": 30, "stage": "1.13", "band": {"law": "seam_pairs", "lo": 1.0, "hi": 1.0, "unit": "pairs"}}}

    def judged(self, rec, answer=None):
        import gate
        calls = []

        def exposed(P, r, declared, tree, tip, frm=None, base=None, tests_only=True):
            calls.append((r, declared, tree, tip, frm) + ((base, tests_only) if base or not tests_only else ()))
            if answer is None:
                raise AssertionError("the door ran")
            return answer
        with mock.patch.object(jobd, "committed_declared", return_value=dict(self.DECL)), \
                mock.patch.object(jobd, "tips", return_value={"studio": "t" * 40}), \
                mock.patch.object(gate, "exposed", side_effect=exposed, create=True):
            return jobd.declared_judged("/t", rec), calls

    def rec(self, **more):
        r = {"reds": ["m.row"], "own": ["m.row"], "own_door": ["m.row"]}
        r.update(more)
        return {k: v for k, v in r.items() if v is not None}

    def test_a_door_row_the_door_passes_is_not_the_jobs_red(self):
        out, calls = self.judged(self.rec(), (True, ["  red m.row: an EXPOSED defect ..."]))
        self.assertEqual(out, {"m.row": None})
        self.assertEqual(calls, [("m.row", self.DECL, "/t", "t" * 40, None)])
        head, _ = jobs.test_verdict(1, {"reds": ["m.row"], "exit": 1}, declared=out)
        self.assertEqual(head, "PASS")

    def test_a_door_row_the_door_refuses_is_the_jobs_red(self):
        out, _ = self.judged(self.rec(), (False, "2 red verdicts (m.row.control, m.row.seam): the door passes EXACTLY ONE"))
        self.assertEqual(out, {"m.row": "2 red verdicts (m.row.control, m.row.seam): the door passes EXACTLY ONE"})
        self.assertEqual(jobs.test_verdict(1, {"reds": ["m.row"], "exit": 1}, declared=out)[0], "RED")

    def test_a_changed_row_of_a_product_range_goes_to_the_door_with_its_base(self):   # (server-3: the second proof)
        out, calls = self.judged(self.rec(own_door=[], own_changed=["m.row"], own_base="b" * 40), (True, ["  red m.row: ..."]))
        self.assertEqual(out, {"m.row": None})
        self.assertEqual(calls, [("m.row", self.DECL, "/t", "t" * 40, None, "b" * 40, False)])
        out, _ = self.judged(self.rec(own_door=[], own_changed=["m.row"], own_base="b" * 40),
                             (False, "m.row reads PASS at the parent's base bbbbbbbbb, FAIL at the tip - the lane BROUGHT it"))
        self.assertEqual(jobs.test_verdict(1, {"reds": ["m.row"], "exit": 1}, declared=out)[0], "RED")

    def test_an_own_red_outside_the_door_is_todays_red(self):
        for rec in (self.rec(own_door=None), self.rec(own_door=[]), self.rec(own_door=["other.row"]),
                    self.rec(own_door=[], own_changed=["other.row"])):
            with self.subTest(rec=rec):
                out, calls = self.judged(rec)   # (the door patched to raise: it never runs)
                self.assertEqual((out, calls), ({}, []))
                self.assertEqual(jobs.test_verdict(1, {"reds": ["m.row"], "exit": 1}, declared=out)[0], "RED")


if __name__ == "__main__":
    unittest.main()
