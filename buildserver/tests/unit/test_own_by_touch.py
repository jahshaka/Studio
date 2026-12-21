"""A test job's judgement of a declared red (jobd.declared_judged), OWN-ROW BY LAW, NOT BY TOUCH (WORKSPACE-CLEANUP R4, its
server half R4b; the land gate's gate.judge_record is the lead's half): a red of a row the lane ADDED is the job's red,
declared or not; a declared red of a row the lane only CHANGED (the record's `own_changed`) is judged as any declared red,
with a `WARN own-by-touch` line (jobs.test_verdict) for the final read. The land gate's one judgement (gate.judge_declared) is
patched, so the toy reads what the server hands, never a second judge - nothing of the box.
Run: python3 -I -B -m unittest discover -s buildserver/tests/unit"""
import os
import sys
import unittest
from unittest import mock

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import test_price_step  # noqa: E402,F401   (it sets the toy local root first)
import jobd  # noqa: E402
import jobs  # noqa: E402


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


class OwnRowByLawNotByTouch(unittest.TestCase):
    """R4b: the record's `own` less its `own_changed` (the rows the lane ADDED; a batch's whole `own`) is never handed to the
    judgement; a CHANGED row's declared red is judged as any declared red (landings 185 and 190 bounced on an include line:
    "the door refused ... the lane BROUGHT it") and the job says `WARN own-by-touch: <row>`; the door (gate.exposed) is never
    called (patched to raise)"""
    DECL = {"m.row": {"line": 30, "stage": "1.13", "band": "fails"}}

    def judged(self, rec, answer=(True, "  red m.row: DECLARED ...")):
        import gate
        calls = []

        def judge_declared(P, r, declared, tree, tip, frm=None, **kw):
            calls.append(r)
            return answer

        def exposed(*a, **k):
            raise AssertionError("the door ran")
        with mock.patch.object(jobd, "committed_declared", return_value=dict(self.DECL)), \
                mock.patch.object(jobd, "tips", return_value={"studio": "t" * 40}), \
                mock.patch.object(gate, "judge_declared", side_effect=judge_declared), \
                mock.patch.object(gate, "exposed", side_effect=exposed, create=True):
            out = jobd.declared_judged("/t", rec)
        return out, calls, jobs.test_verdict(1, dict(rec, exit=1), declared=out)

    def test_a_changed_rows_declared_red_passes_with_the_warn(self):
        out, calls, (head, words) = self.judged({"reds": ["m.row"], "own": ["m.row"], "own_changed": ["m.row"],
                                                 "own_base": "b" * 40})
        self.assertEqual((out, calls, head), ({"m.row": None}, ["m.row"], "PASS"))
        self.assertTrue(any(w.startswith("WARN own-by-touch: m.row") for w in words), words)

    def test_a_changed_rows_red_its_judgement_refuses_is_the_jobs_red_with_the_warn(self):
        out, _, (head, words) = self.judged({"reds": ["m.row"], "own": ["m.row"], "own_changed": ["m.row"]},
                                            (False, "REFUSE row: m.row ended CRASH, not FAIL"))
        self.assertEqual((out, head), ({"m.row": "REFUSE row: m.row ended CRASH, not FAIL"}, "RED"))
        self.assertTrue(any(w.startswith("WARN own-by-touch: m.row") for w in words), words)

    def test_control_an_added_rows_red_is_the_jobs_red_declared_or_not(self):
        for rec in ({"reds": ["m.row"], "own": ["m.row"]}, {"reds": ["m.row"], "own": ["m.row"], "own_changed": []},
                    {"reds": ["m.row"], "own": ["m.row"], "own_changed": ["other.row"]}):
            with self.subTest(rec=rec):
                out, calls, (head, words) = self.judged(rec)
                self.assertEqual((out, calls, head), ({}, [], "RED"))
                self.assertFalse(any(w.startswith("WARN own-by-touch") for w in words), words)


if __name__ == "__main__":
    unittest.main()
