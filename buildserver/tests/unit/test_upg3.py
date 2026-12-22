"""SERVER-UPG-3 (BUILD_SERVER_1_SPEC.md, THE SERVER's UPGRADE LIST): a fed spool and the service's own work(), its phases mocked
at their seams - no tree, no box, no card. Run: python3 -I -B -m unittest discover -s buildserver/tests/unit"""
import os
import shutil
import sys
import tempfile
import unittest
from unittest import mock

sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "lib"))
import jobd  # noqa: E402
import jobs  # noqa: E402

TIPS = {"studio": "s" * 40, "irisgl": "i" * 40, "fork": "f" * 40}


class Svc(unittest.TestCase):
    def setUp(self):
        self.S = tempfile.mkdtemp(prefix="upg3-")
        self.addCleanup(shutil.rmtree, self.S, True)
        jobd.ensure(self.S)
        self.svc = jobd.Service(self.S)
        self.addCleanup(os.close, self.svc.r)
        self.addCleanup(os.close, self.svc.w)


class ACardJobBuildsFirst(Svc):
    """(2) TEST-COST-1-B1's void card job ...1708846 (a python script) ran on whatever build the tree had - a stale measuring-arm
    build: a card job whose command is not ctest went straight to the card. Every card job builds the tree at its tips first (the
    build worker), then takes the card."""

    def run_card(self, cmd):
        j = dict(jobs.new_job("J-card", "card", "/w/lane", TIPS, ["--short", "30", "--", *cmd], "toy", "at"), tree_use=1)
        order = []
        with mock.patch.object(jobd, "tips", return_value=TIPS), \
                mock.patch.object(jobd.subprocess, "run", return_value=mock.Mock(returncode=0)), \
                mock.patch.object(jobd.Service, "build_phase", lambda s, j, log, tree, cf: order.append(("build", cf)) or
                                  (None, ["build: toy.log"])), \
                mock.patch.object(jobd.Service, "take", lambda s, j, w: order.append(("take", w)) or j.update(tree_use=j.get("tree_use", 0) + 1) or True), \
                mock.patch.object(jobd.Service, "card", lambda s, j, log: order.append(("card",)) or ("PASS", [], False, set())), \
                mock.patch.object(jobd.Service, "price_step", lambda s, j, log, tree, **kw: []):
            head, body, again = self.svc.work(j, os.path.join(self.S, "logs", "J-card.log"))
        return order, head, body

    def test_a_card_job_that_is_no_ctest_builds_the_tree_first(self):
        order, head, body = self.run_card(["python3", "-I", "scripts/measure.py"])
        self.assertEqual(order, [("build", True), ("take", "card"), ("card",)])
        self.assertEqual((head, body), ("PASS", ["build: toy.log"]))
        self.assertEqual(jobs.phases(jobs.new_job("J2", "card", "/w", TIPS, ["--", "nvidia-smi"], "toy", "at")), ["build", "card"])

    def test_a_failed_build_ends_the_card_job_before_the_card(self):
        j = jobs.new_job("J-card", "card", "/w/lane", TIPS, ["--", "python3", "x.py"], "toy", "at")
        with mock.patch.object(jobd, "tips", return_value=TIPS), \
                mock.patch.object(jobd.Service, "build_phase", lambda s, j, log, tree, cf: ("RED", ["build: the error"])), \
                mock.patch.object(jobd.Service, "take", side_effect=AssertionError("the card asked on a failed build")), \
                mock.patch.object(jobd.Service, "card", side_effect=AssertionError("the card ran on a failed build")):
            self.assertEqual(self.svc.work(j, os.path.join(self.S, "logs", "J-card.log")), ("RED", ["build: the error"], False))

    def test_control_a_ctest_card_job_builds_first_as_before(self):
        order, head, _ = self.run_card(["ctest", "-R", "^a$"])
        self.assertEqual((order, head), ([("build", True), ("take", "card"), ("card",)], "PASS"))

    def built(self, args):
        """the build child's command a card job of `args` spawns in its build phase (the spawn faked: every child exits 0)"""
        j = jobs.new_job("J-card", "card", "/w/lane", TIPS, args, "toy", "at")
        cmds = []
        self.svc.spawn = lambda job, cmd, log, cwd, out=None: cmds.append(cmd) or Child()
        head, _ = self.svc.build_phase(j, os.path.join(self.S, "logs", "J-card.log"), "/w/lane", True)
        self.assertIsNone(head)
        return [c[c.index("build-child") + 3:] for c in cmds if "build-child" in c]

    def test_a_card_job_with_targets_builds_only_those(self):
        # (STEP-4B-DESIGN-4B.2 ruling C1, THE ENGINE GATE: `card --targets engine_suite -- ctest ...` builds that target group,
        # never the tree's whole default build - today every card job built the default build, jobd.py build_phase)
        self.assertEqual(self.built(["--short", "30", "--targets", "engine_suite,jahlab", "--", "python3", "x.py"]),
                         [["--targets", "engine_suite,jahlab"]])
        self.assertEqual(jobs.card_split(["--targets", "a,b", "--", "ctest"]), jobs.Card(None, ["ctest"], ["a", "b"]))
        # the two flags in either order; a list that names no target is refused, never the default build in silence
        self.assertEqual(jobs.card_split(["--targets", "x", "--short", "30", "--", "cmd"]), jobs.Card(30, ["cmd"], ["x"]))
        for bad in (["--targets", "--", "x"], ["--targets", ""], ["--targets"], ["--targets", ",", "--", "x"]):
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                jobs.card_split(bad)

    def test_control_a_card_job_without_targets_builds_the_default(self):
        self.assertEqual(self.built(["--", "python3", "x.py"]), [[]])


class AWaitSurvivesARestart(unittest.TestCase):
    """(3) lane C's SERVER: line: `job.sh wait` answered NO VERDICT ("the service is not running") when the service restarted
    while its job was pending, though the job then ran. The wait ends on the job's RESULT FILE alone - an event - never on the
    service's pid: here the service is down (and its pid never asked to be waited on), and the result is written by the fed
    watcher's first wake - the event the test controls."""

    def setUp(self):
        self.S = tempfile.mkdtemp(prefix="upg3-wait-")
        self.addCleanup(shutil.rmtree, self.S, True)
        jobd.ensure(self.S)
        jobd.write_atomic(self.S, "pending", "J-wait.json", "{}")
        self.wakes = 0

    def watcher(self, result_at):
        test = self

        class Fed:
            def __init__(self, *dirs):
                pass

            def wait(self, *fds):
                test.wakes += 1
                if fds:
                    raise AssertionError("the wait watched a pid")
                if test.wakes == result_at:   # (the job ran after the restart: its result)
                    jobd.write_atomic(test.S, "done", "J-wait.result", "PASS\nlog: toy.log\n")
                return [0]
        return Fed

    def wait(self, service, result_at=1):
        with mock.patch.dict(os.environ, {"JAH_JOBS_ROOT": self.S}), mock.patch.object(jobd, "service", service), \
                mock.patch.object(jobd, "Inotify", self.watcher(result_at)), \
                mock.patch("sys.stdout", new_callable=__import__("io").StringIO) as out, \
                mock.patch("sys.stderr", new_callable=__import__("io").StringIO) as err:
            rc = jobd.wait(["J-wait"])
        return rc, out.getvalue(), err.getvalue()

    def test_a_wait_across_a_service_restart_ends_on_the_result(self):
        # the service up, then down (the restart), then up: the wait never reads its end as the job's
        states = iter([(1, "1"), None, (2, "2"), None, (2, "2")])
        rc, out, _ = self.wait(lambda S: next(states, (2, "2")), result_at=3)
        self.assertEqual((rc, out, self.wakes), (0, "PASS\nlog: toy.log\n", 3))

    def test_a_wait_with_the_service_down_says_so_and_waits_on(self):
        rc, out, err = self.wait(lambda S: None)
        self.assertEqual((rc, out), (0, "PASS\nlog: toy.log\n"))
        self.assertIn("the service is not running - job J-wait (pending) runs at the next start", err)

    def test_control_no_such_job_is_no_verdict(self):
        os.remove(os.path.join(self.S, "pending", "J-wait.json"))
        rc, out, _ = self.wait(lambda S: (1, "1"))
        self.assertEqual((rc, self.wakes), (3, 0))
        self.assertIn("NO VERDICT: no job J-wait", out)


class Child:
    def wait(self):
        return 0


class OverLinesOfTheJobsOwnRows(Svc):
    """(4) TEST-COST-1-B1's SERVER: line: a card job's result listed OVER lines for rows the job never ran (the budget law runs
    over the tree's whole inventory). A job lists OVER only for the rows IT ran or served: a ctest card job its junit's rows, a
    test or six job its call record's `selected`, a land job its check's `selected` (its lane's own rows a WARN: R2); the
    full job every row. The over table is fed through the price-step child's seam (spawn)."""

    OVER = [["a.ran", 12.0, 10.0], ["b.other", 11.0, 10.0], ["f.own", 13.0, 10.0]]

    def setUp(self):
        super().setUp()
        self.steps = []

        def spawn(job, cmd, log, cwd, out=None):
            if "price-step" in cmd:
                self.steps.append("price-step")
                with open(cmd[-1], "w") as f:
                    jobd.json.dump({"over": self.OVER}, f)
            elif "land-step" in cmd:
                name = cmd[cmd.index("land-step") + 1]
                self.steps.append(name)
                o = {"dry-run": {"seq": 7, "result": True, "objections": [], "on_trunk": True, "ptree": "/w/photon-2"},
                     "check": {"rec": {"id": "c", "v": 2, "exit": 0, "ran": 2, "served": 0, "own": self.own,
                                       "selected": ["a.ran", "f.own"]}},
                     "code-whole": {"rec": {"id": "w", "v": 2, "exit": 0, "ran": 3, "served": 0}},
                     "warm": {"parent": "P", "tip": "d" * 40}}.get(name, {})
                with open(cmd[cmd.index("--json") + 1], "w") as f:
                    jobd.json.dump(o, f)
            return Child()
        self.svc.spawn = spawn
        self.svc.take = lambda j, w: j.update(tree_use=j.get("tree_use", 0) + 1) or True   # (the grant: its own use of the tree, the next)
        self.svc.release = lambda *a: None
        self.svc.build_phase = lambda *a: (None, [])
        self.svc.rows_step = lambda *a, **k: (0, [], None)
        self.svc.early = lambda *a: (0, {})   # (SERVER-UPG-8 (1)'s judgements copied forward: all clean here - test_upg8's own)
        self.own = []
        p = mock.patch.object(jobd, "committed_declared", return_value={})   # (lead main's committed table, fed: declares nothing)
        p.start()
        self.addCleanup(p.stop)

    def overs(self, body):
        return [x for x in body if x.startswith("OVER ")]

    def test_the_law_lists_only_the_jobs_rows(self):
        import prices
        over = [tuple(x) for x in self.OVER]
        self.assertEqual(prices.over_lines(over, mine={"a.ran"}), ["OVER a.ran 12 > 10"])
        self.assertEqual(prices.over_lines(over, mine=set()), [])   # (a command that is no ctest ran no row)
        self.assertEqual(len(prices.over_lines(over)), 3)            # (control: the full job - every row)
        self.assertEqual(prices.over_lines(over, own={"f.own"}, mine={"a.ran"}),
                         ["OVER a.ran 12 > 10", "WARN price: f.own 13 > 10"])

    def test_a_ctest_card_job_lists_its_junits_rows(self):
        j = dict(jobs.new_job("J-card", "card", "/w/lane", TIPS, ["--short", "30", "--", "ctest", "-R", "^a\\.ran$"], "toy", "at"),
                 tree_use=1)
        self.svc.card = lambda j, log: ("PASS", [], False, {"a.ran"})
        with mock.patch.object(jobd, "tips", return_value=TIPS), \
                mock.patch.object(jobd.subprocess, "run", return_value=mock.Mock(returncode=0)):
            head, body, _ = self.svc.work(j, os.path.join(self.S, "logs", "J-card.log"))
        self.assertEqual((head, self.overs(body)), ("PASS", ["OVER a.ran 12 > 10"]))

    def test_a_test_job_lists_its_calls_selection(self):
        j = dict(jobs.new_job("J-test", "test", "/w/lane", TIPS, ["--subsystem", "a"], "toy", "at"), tree_use=1)

        def call(j, log, tree, spec, args, judge_declared=False):
            j["rec"] = {"selected": ["a.ran"]}
            return "PASS", [], 0
        self.svc.call = call
        with mock.patch.object(jobd, "tips", return_value=TIPS), \
                mock.patch.object(jobd, "listed_specs", return_value=[{"spec": "LANE", "worktree": "/w/lane"}]):
            head, body, _ = self.svc.work(j, os.path.join(self.S, "logs", "J-test.log"))
        self.assertEqual((head, self.overs(body)), ("PASS", ["OVER a.ran 12 > 10"]))

    def test_a_land_job_lists_its_checks_selection(self):
        j = jobs.new_job(jobs.job_id("20261208T050001.000000Z", 401), "land", "/t", {"studio": "s" * 40}, [], "toy", "at")
        with mock.patch.object(jobd, "tips", return_value={"studio": "s" * 40}):
            head, body, _ = self.svc.land(j, os.path.join(self.S, "logs", "x.log"), "/t", "LANE-X")
        self.assertEqual(head, "PASS")
        self.assertEqual(self.overs(body), ["OVER a.ran 12 > 10", "OVER f.own 13 > 10"])
        self.own = ["f.own"]   # (the lane's own row over its budget: its WARN, the land goes on - R2)
        head, body, _ = self.svc.land(dict(j, id=jobs.job_id("20261208T050002.000000Z", 402)), os.path.join(self.S, "logs", "y.log"),
                                      "/t", "LANE-X")
        self.assertEqual((head, self.overs(body)), ("PASS", ["OVER a.ran 12 > 10"]))
        self.assertIn("WARN price: f.own 13 > 10", body)

    def test_a_land_jobs_own_declared_row_is_a_warn(self):
        # (the lane's own row over its budget is a WARN with NO declared door - R2; a declared row the diff does not reach is
        # listed DECLARED)
        self.own = ["f.own"]
        decl = {"f.own (over its budget)": {"line": 9}, "a.ran (over its budget)": {"line": 8}}
        j = jobs.new_job(jobs.job_id("20261208T050003.000000Z", 403), "land", "/t", {"studio": "s" * 40}, [], "toy", "at")
        with mock.patch.object(jobd, "tips", return_value={"studio": "s" * 40}), \
                mock.patch.object(jobd, "committed_declared", return_value=decl):
            head, body, _ = self.svc.land(j, os.path.join(self.S, "logs", "z.log"), "/t", "LANE-X")
        self.assertEqual((head, self.overs(body)), ("PASS", ["OVER a.ran 12 > 10 - DECLARED"]))
        self.assertIn("WARN price: f.own 13 > 10", body)


    def test_a_land_job_holds_the_trunk_tree_in_its_trunk_steps(self):
        # (landing 107: the land job's `land` step built the trunk tree under the lead's card job) the steps that run in the trunk
        # ask their worker with the trunk tree named (jobs.pick then waits for the job running there); the others do not
        asked = []
        self.svc.take = lambda j, w: asked.append((w, j.get("trunk_step"), j.get("ptree"))) or True
        j = jobs.new_job(jobs.job_id("20261208T050004.000000Z", 404), "land", "/t", {"studio": "s" * 40}, [], "toy", "at")
        with mock.patch.object(jobd, "tips", return_value={"studio": "s" * 40}):
            self.assertEqual(self.svc.land(j, os.path.join(self.S, "logs", "t.log"), "/t", "LANE-X")[0], "PASS")
        P = jobd.canon("/w/photon-2")
        # (rebase, code-whole, check, land, warm: the dry-run named the trunk tree; only land and the warm-up hold it -
        # SERVER-UPG-6 (1): the warm-up asks the build worker with the trunk named, never run under its job; R3: no trunk-six)
        self.assertEqual(asked, [("build", None, P), ("build", None, P), ("card", None, P),
                                 ("build", "land", P), ("build", "warm", P)])
        self.assertNotIn("trunk_step", j)


class AServedRowIsAVerdict(unittest.TestCase):
    """The empty check (TEST-COST-1-D's land job 20261208T034248.378812Z-795743, its check: selected 129, ran 0, served 0): the
    zero-rows rule counts ran + SERVED - an all-served call PASSES; only a call that selected rows and neither ran nor served
    one is NO VERDICT, whether `spec.sh test` exited 0 (before the lead's fix) or 3 (its NOTHING_ANSWERED)."""

    REC = {"id": "c", "v": 2, "exit": 0, "mode": "check", "ran": 0, "served": 0, "selected": [f"r{i}" for i in range(129)]}

    def test_an_all_served_check_passes(self):
        self.assertEqual(jobs.test_verdict(0, dict(self.REC, served=129))[0], "PASS")
        self.assertEqual(jobs.test_verdict(0, dict(self.REC, served=125), proof=True)[0], "PASS")

    def test_a_check_that_answered_none_is_no_verdict_at_exit_0_or_3(self):
        for rc in (0, 3):
            head = jobs.test_verdict(rc, dict(self.REC, exit=rc))[0]
            self.assertTrue(head.startswith("NO VERDICT: the call answered ZERO rows of 129 selected"), (rc, head))


class OneLandingAtATime(Svc):
    """REDS-C8's land job 20261208T024256.920469Z-132910 rebased, ran its whole check (~2.5 h) and was REFUSED at `spec.sh land`
    ("NOT A FAST-FORWARD"): TEST-COST-1-B1's land job (landing 99) LANDED while it checked. The cause: Service.schedule set a
    running job's `holds` to its next phase's grant ALONE, so a land job's first step (take: the build worker for its rebase)
    dropped THE LANDING, and pick granted it to the next land job. A land job holds THE LANDING from its start to its end."""

    def test_a_second_land_job_waits_while_the_first_runs_its_steps(self):
        first = jobs.new_job("J-land-1", "land", "/w/reds-c8", TIPS, [], "toy", "at")
        first.update(holds=["land"], want="build", started="at")   # (take(): its rebase step asks the build worker)
        self.svc.record(first)
        with self.svc.lock:
            self.svc.running[first["id"]] = first
        second = jobs.new_job("J-land-2", "land", "/w/test-cost-1-b1", TIPS, [], "toy", "at")
        jobd.write_atomic(self.S, "pending", "J-land-2.json", jobd.json.dumps(second))
        with mock.patch.object(jobd, "owner_running", return_value=None), mock.patch.object(jobd, "trunk_hold", return_value={}), \
                mock.patch.object(jobd.threading, "Thread") as th:
            self.svc.schedule()   # (the build worker granted to the first; the second asks THE LANDING)
            self.assertEqual(first["holds"], ["build", "land"])
            self.svc.release(first, "build")
            first.update(want="card")
            self.svc.schedule()   # (its check's card phase: still the landing's)
            self.assertEqual(first["holds"], ["card", "land"])
            th.assert_not_called()   # (the second never started)
        self.assertEqual(jobd.where(self.S, "J-land-2"), "pending")
        self.assertEqual(self.svc.waits["J-land-2"], "waits: the land worker")
        first["holds"] = []   # (the first ended: THE LANDING free - control, the second starts)
        with mock.patch.object(jobd, "owner_running", return_value=None), mock.patch.object(jobd, "trunk_hold", return_value={}), \
                mock.patch.object(jobd.threading, "Thread") as th:
            with self.svc.lock:
                self.svc.running.pop(first["id"])
            self.svc.schedule()
            th.assert_called_once()


if __name__ == "__main__":
    unittest.main()
