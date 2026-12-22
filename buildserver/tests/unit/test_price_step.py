"""SERVER-UPG-1 (3): THE PRICE STEP (jobd.price_child, Service.price_step and its calls) - a toy local root, a toy runs dir, a toy
tree holding a toy budget law and a toy inventory; nothing of the box. Run: python3 -I -B -m unittest discover -s
buildserver/tests/unit"""
import atexit
import json
import os
import shutil
import sys
import tempfile
import unittest
from unittest import mock

sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "lib"))
import jobd  # noqa: E402   (first: it puts the lead repo's lib, JAH_LEAD_ROOT's, after its own)
import jobs  # noqa: E402
import prices  # noqa: E402
if not os.environ.get("JAH_LOCAL_ROOT"):   # (a toy local root: never the box's)
    _LOCAL = tempfile.mkdtemp(prefix="upg-local-")
    atexit.register(shutil.rmtree, _LOCAL, True)
    os.environ["JAH_LOCAL_ROOT"] = _LOCAL
    with open(os.path.join(_LOCAL, "box.md"), "w") as _f:   # (a toy box: a later module imports spec.py, which asks for one)
        _f.write("# The box toy (a toy)\n## Answered by hand\n" + "".join(f"- {k}: a toy\n" for k in jobd.local.hand_fields()))

ENV = {"card": "c0ffee", "fields": {"driver": "1.0"}}
LAW = '''def over(tests, prices):   # (a toy budget law: every test over its BUDGET property)
    return sorted([(t["name"], prices[t["name"]], float(t["budget"])) for t in tests
                   if t["name"] in prices and prices[t["name"]] > float(t["budget"])], key=lambda x: -x[1])
'''
INV = '''import json
def ctest_inventory(build):   # (a toy inventory: two rows, budgets 10 and 60, and a session declaring two verdicts)
    return json.dumps({"tests": [{"name": "f.row", "budget": 10}, {"name": "a.row", "budget": 60},
                                 {"name": "s.row", "budget": 60, "properties": [{"name": "JAH_VERDICTS", "value": "v1;v2"}]}]}), None
'''


def rec(suite, s, ts):
    return {"source": "run", "suite": suite, "arm": None, "seconds": s, "ts": f"2026-12-07T{ts}+01:00", "verdict": "PASS",
            "declaration": {"hash": "d"}, "data_hash": "h", "inframe": 0, "env": ENV, "run": "r" + ts, "config": {"build_type": "Debug"}}


class PriceStep(unittest.TestCase):
    def setUp(self):
        self.T = tempfile.mkdtemp(prefix="upg-price-")
        self.addCleanup(shutil.rmtree, self.T, True)
        self.tree = os.path.join(self.T, "tree")
        for d, name, text in (("tests/hygiene", "row_budget.py", LAW), ("scripts", "gate_graph.py", INV)):
            os.makedirs(os.path.join(self.tree, d))
            with open(os.path.join(self.tree, d, name), "w") as f:
                f.write(text)
        self.runs = jobd.local.path("runs", lead=jobd.LEAD)
        os.makedirs(self.runs, exist_ok=True)
        self.table = os.path.join(self.T, "prices.txt")
        self.env = mock.patch.dict(os.environ, {"JAH_ROW_PRICES": self.table})
        self.env.start()
        self.addCleanup(self.env.stop)
        sys.modules.pop("gate_graph", None)

    def write_runs(self, name, *records):
        with open(os.path.join(self.runs, name), "w") as f:
            f.write("".join(json.dumps(r) + "\n" for r in records))
        self.addCleanup(os.remove, os.path.join(self.runs, name))

    def test_the_child_folds_the_records_writes_the_table_and_judges_by_the_trees_law(self):
        self.write_runs("2026-12-07-spec-x.jsonl", rec("f.row", 12.0, "10:00:00"), rec("a.row", 30.0, "10:00:00"))
        out = os.path.join(self.T, "o.json")
        self.assertEqual(jobd.price_child([self.tree, out]), 0)
        o = json.load(open(out))
        self.assertEqual(o["over"], [["f.row", 12.0, 10.0]])
        self.assertEqual(o["verdicts"], {"s.row": ["v1", "v2"]})   # (a claimed `<row>.<v>` is a verdict only when declared)
        self.assertEqual(prices.prices(prices.parse(open(self.table).read())), {"f.row": 12.0, "a.row": 30.0})
        # the next step folds only what is new: a lower PASS lowers the price, the old file's records are not re-read
        self.write_runs("2026-12-07-spec-y.jsonl", rec("f.row", 9.0, "11:00:00"))
        self.assertEqual(jobd.price_child([self.tree, out]), 0)
        self.assertEqual(json.load(open(out))["over"], [])
        self.assertEqual(prices.prices(prices.parse(open(self.table).read()))["f.row"], 9.0)

    def test_no_law_in_the_tree_is_said_the_table_still_written(self):
        os.remove(os.path.join(self.tree, "tests", "hygiene", "row_budget.py"))
        self.write_runs("2026-12-07-spec-z.jsonl", rec("f.row", 12.0, "10:00:00"))
        out = os.path.join(self.T, "o.json")
        self.assertEqual(jobd.price_child([self.tree, out]), 0)
        o = json.load(open(out))
        self.assertIsNone(o["over"])
        self.assertTrue(o["why"])
        self.assertTrue(os.path.isfile(self.table))

    def test_a_land_jobs_own_row_one_percent_over_is_a_warn_and_it_lands(self):
        # THE PRICE IS A WARN, NEVER A LANDING's RED (WORKSPACE-CLEANUP R2; landings 186 and 200 bounced RED on `OVER
        # gi.feedback_facing_pair::fixed 10.138 > 10 - the lane's own row: RED`): the job's verdict does not move
        L = land(self, {"rec": {"id": "c", "v": 2, "exit": 0, "ran": 3, "served": 0, "own": ["f.row"]}},
                 [["f.row", 10.1, 10.0], ["x.other", 11.0, 10.0]])
        self.assertEqual((L["head"], L["state"]), ("PASS", "landed"))
        self.assertIn("WARN price: f.row 10.1 > 10", L["body"])
        self.assertEqual(L["steps"], ["dry-run", "rebase", "code-whole", "check", "price-step", "land", "warm", "end"])
        self.assertNotIn("OVER x.other 11 > 10", L["body"])   # (another row is listed only when the job ran or served it)

    def test_a_land_jobs_own_row_with_no_price_is_a_warn_and_it_lands(self):
        # (R2, addendum 4.1 F5: today NO VERDICT `prices: the lane's own row(s) with no price at their version`)
        L = land(self, {"rec": {"id": "c", "v": 2, "exit": 0, "ran": 1, "served": 0, "own": ["f.row"], "ran_rows": ["f.row"]}},
                 [], {"f.row": "ran"})
        self.assertEqual((L["head"], L["state"]), ("PASS", "landed"))
        self.assertIn("WARN price: f.row unpriced", L["body"])

    def test_a_check_record_with_no_own_prices_every_selected_row_its_own(self):
        # (SERVER-UPG-4's final read 7402a9fbc: spec.lane_reach writes no `own` when it cannot read the lane's added rows; the
        # price step read the empty set and every own row over its budget was QUIET) the rows the check selected are priced as the
        # lane's own - its WARN (R2), and said
        over = [["f.row", 12.0, 10.0], ["x.other", 11.0, 10.0]]
        L = land(self, {"rec": {"id": "c", "v": 2, "exit": 0, "ran": 1, "served": 0, "selected": ["f.row"]}}, over)
        self.assertEqual((L["head"], L["state"]), ("PASS", "landed"))
        self.assertIn("WARN price: f.row 12 > 10", L["body"])
        self.assertTrue(any("names no `own`" in x for x in L["body"]), L["body"])
        self.assertNotIn("OVER x.other 11 > 10", L["body"])   # (a row the check did not select: not the lane's)
        # control: `own` written EMPTY (the lane owns no row) - its selected row over budget is listed bare; the land goes on
        L = land(self, {"rec": {"id": "c", "v": 2, "exit": 0, "ran": 1, "served": 0, "selected": ["f.row"], "own": []}}, over)
        self.assertEqual((L["head"], L["state"], L["steps"][-2:]), ("PASS", "landed", ["warm", "end"]))
        self.assertIn("OVER f.row 12 > 10", L["body"])
        self.assertFalse(any("names no `own`" in x for x in L["body"]), L["body"])

    def test_a_claimed_price_red_closes_at_the_price_step_or_goes_back(self):
        # (REDS-SYSTEM-1 stage 3 walk 5: queue.claims OWES a claimed `<row> (over its budget)` to the price step in the working
        # record's `reds_claim_owed`) still OVER at the landing: REFUSED, back, named in the landing record's `reds_claimed_red`
        c = "f.row (over its budget)"

        def check(**rec):
            W = {"reds_closed": {}, "reds_claimed_red": {}, "reds_claim_owed": {c: "a PRICE red: the price step's"}}
            return {"rec": dict({"id": "c", "v": 2, "exit": 0, "ran": 1, "served": 0, "selected": ["f.row"], "own": [],
                                 "ran_rows": ["f.row"]}, **rec),
                    "landing": {"door": {"seq": 7}, "record": W}}
        L = land(self, check(), [["f.row", 12.0, 10.0]])
        self.assertTrue(L["head"].startswith(jobs.CLAIM_REFUSED), L["head"])
        self.assertIn("OVER f.row 12 > 10 at the landing", L["head"])
        self.assertEqual((L["state"], L["steps"][-1]), ("back", "end"))
        self.assertIn(c, L["record"]["reds_claimed_red"])
        self.assertNotIn("reds_claim_owed", L["record"])   # (judged: owed no more)
        # (the price step answered nothing: its missing OVER line proves nothing - back too)
        L = land(self, check(), None)
        self.assertEqual((L["head"].startswith(jobs.CLAIM_REFUSED), L["state"]), (True, "back"))
        self.assertIn("answered no budget judgement", L["record"]["reds_claimed_red"][c])
        # (FINAL-READ-6e72ff763: the row SERVED - selected, not in `ran_rows` - or a record with no `ran_rows`: back too)
        L = land(self, check(ran=0, served=1, ran_rows=[]), [])
        self.assertEqual((L["head"].startswith(jobs.CLAIM_REFUSED), L["state"]), (True, "back"))
        self.assertIn("did not run in the landing's check", L["record"]["reds_claimed_red"][c])
        L = land(self, check(ran_rows=None), [])
        self.assertEqual((L["head"].startswith(jobs.CLAIM_REFUSED), L["state"]), (True, "back"))
        # control: run and within its budget - CLOSED, in `reds_closed`, and the land goes on
        L = land(self, check(), [])
        self.assertEqual((L["head"], L["state"]), ("PASS", "landed"))
        self.assertEqual(L["record"]["reds_closed"], {c: {"row": "f.row", "price": "within its budget at the landing"}})
        self.assertEqual(L["record"]["reds_claimed_red"], {})


def land(case, check, over, unpriced=None, take=lambda *a: True):
    """THE SERVICE's LAND LOOP on fed steps (Service.land, its spawn faked): `check` the check step's output, `over` the price
    step's answer (None: it answered none), `unpriced` its UNPRICED names {name: "ran" | "served"} - {steps, head, body, state
    (the `end` step's --state), `take` the worker's grant (Service.take), record (the working record the `end` step reads from the job's spool record)}"""
    S = tempfile.mkdtemp(prefix="upg-spool-")
    case.addCleanup(shutil.rmtree, S, True)
    jobd.ensure(S)
    svc = jobd.Service(S)
    case.addCleanup(os.close, svc.r)
    case.addCleanup(os.close, svc.w)
    L = {"steps": []}

    class Child:
        def wait(self):
            return 0

    def spawn(job, cmd, log, cwd, out=None):
        if "land-step" in cmd:
            name = cmd[cmd.index("land-step") + 1]
            L["steps"].append(name)
            if name == "end":
                L["state"] = cmd[cmd.index("--state") + 1]
                L["record"] = (jobd.read_job(S, "running", job["id"]).get("landing") or {}).get("record")
            o = {"dry-run": {"seq": 7, "result": True, "objections": [], "on_trunk": True},
                 "check": check,
                 "code-whole": {"rec": {"id": "w", "v": 2, "exit": 0, "ran": 3, "served": 0}},
                 "warm": {"parent": "PHOTON-7", "tip": "d" * 40}}.get(name, {})
            with open(cmd[cmd.index("--json") + 1], "w") as f:
                json.dump(o, f)
        elif "price-step" in cmd:
            L["steps"].append("price-step")
            with open(cmd[-1], "w") as f:
                json.dump({"over": over, "unpriced": unpriced or {}} if over is not None else
                          {"over": None, "why": "a toy: no answer"}, f)
        return Child()
    svc.spawn = spawn
    svc.take = take
    svc.release = lambda *a: None
    svc.rows_step = lambda *a, **k: (0, [], None)
    svc.early = lambda *a: (0, {})   # (SERVER-UPG-8 (1)'s judgements copied forward: all clean here - test_upg8's own)
    j = jobs.new_job(jobs.job_id("20261207T130001.000000Z", 301), "land", "/t", {"studio": "s" * 40}, [], "toy", "at")
    with mock.patch.object(jobd, "tips", return_value={"studio": "s" * 40}):
        L["head"], L["body"], _ = svc.land(j, os.path.join(S, "logs", "x.log"), "/t", "LANE-X")
    return L


if __name__ == "__main__":
    unittest.main()
