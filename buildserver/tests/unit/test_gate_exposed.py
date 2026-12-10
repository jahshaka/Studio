"""GATE-EXPOSED (c): THE PRICE STEP's DOOR ROW (Service.land after the check). A row the lead's check record names in `own_door`
(a changed row of a tests-only range: the lead's spec.py) that is RED at the check leaves the UNPRICED stop and is said owed to
the landing that greens it - the land gate's C4 door judged its red; a door row that is not red, and a record with no `own_door`,
take today's path byte for byte. Fed check records through test_price_step's toy land loop - nothing of the box.
Run: python3 -I -B -m unittest discover -s buildserver/tests/unit"""
import os
import sys
import unittest
from unittest import mock

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import test_price_step as tps  # noqa: E402   (its toy land loop; it sets the toy local root first)
import jobd  # noqa: E402

DOOR_LINE = ("UNPRICED m.row: an exposed defect's row (the lead's record: own_door) - its price is owed to the landing that "
             "greens it")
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


if __name__ == "__main__":
    unittest.main()
