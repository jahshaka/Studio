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
def ctest_inventory(build):   # (a toy inventory: two rows, budgets 10 and 60)
    return json.dumps({"tests": [{"name": "f.row", "budget": 10}, {"name": "a.row", "budget": 60}]}), None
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

    def test_a_land_job_is_red_for_its_own_row_over_after_the_check(self):
        S = tempfile.mkdtemp(prefix="upg-spool-")
        self.addCleanup(shutil.rmtree, S, True)
        jobd.ensure(S)
        svc = jobd.Service(S)
        self.addCleanup(os.close, svc.r)
        self.addCleanup(os.close, svc.w)
        steps = []

        class Child:
            def wait(self):
                return 0

        def spawn(job, cmd, log, cwd, out=None):
            if "land-step" in cmd:
                name = cmd[cmd.index("land-step") + 1]
                steps.append(name)
                o = {"dry-run": {"seq": 7, "result": True, "objections": [], "on_trunk": True},
                     "check": {"rec": {"id": "c", "v": 2, "exit": 0, "ran": 3, "served": 0, "own": ["f.row"]}},
                     "code-whole": {"rec": {"id": "w", "v": 2, "exit": 0, "ran": 3, "served": 0}}}.get(name, {})
                with open(cmd[cmd.index("--json") + 1], "w") as f:
                    json.dump(o, f)
            elif "price-step" in cmd:
                steps.append("price-step")
                with open(cmd[-1], "w") as f:
                    json.dump({"over": [["f.row", 12.0, 10.0], ["x.other", 11.0, 10.0]]}, f)
            return Child()
        svc.spawn = spawn
        svc.take = lambda *a: True
        svc.release = lambda *a: None
        svc.rows_step = lambda *a, **k: (0, [], None)
        j = jobs.new_job(jobs.job_id("20261207T130001.000000Z", 301), "land", "/t", {"studio": "s" * 40}, [], "toy", "at")
        with mock.patch.object(jobd, "tips", return_value={"studio": "s" * 40}):
            head, body, again = svc.land(j, os.path.join(S, "logs", "x.log"), "/t", "LANE-X")
        self.assertEqual(steps, ["dry-run", "rebase", "trunk-six", "code-whole", "check", "price-step", "end"])
        self.assertEqual(head, "RED")
        self.assertIn("OVER f.row 12 > 10 - the lane's own row: RED", body)
        self.assertNotIn("OVER x.other 11 > 10", body)   # (another row is listed - never the lane's red)


if __name__ == "__main__":
    unittest.main()
