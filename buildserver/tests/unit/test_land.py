"""THE LAND JOB's PURE DECISIONS (BUILD-SERVER-1 stage 2, lib/jobs.py): the land sequence as a plan (jobs.LAND_STEPS, land_turn),
the PAPERWORK / CODE table, the trunk's hold, two land jobs in order. Fed inputs only - no box, no card, no tree, no clock.
Run: python3 -I -m unittest discover -s buildserver/tests/unit -v"""
import os
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "lib"))
import jobs  # noqa: E402

TIPS = {"studio": "a" * 40, "irisgl": "b" * 40, "fork": "c" * 40}
WARN = ["WARN", "price", "a stale price"]
BASE = ["REFUSE", "base", "NOT A FAST-FORWARD in studio - needs `spec.sh rebase TOY`"]


def dry(*objections, on_trunk=True):
    """A fed `spec.sh land --dry-run --json` RESULT, as the dry-run step hands it on."""
    return {"seq": 7, "result": True, "objections": [list(o) for o in objections], "on_trunk": on_trunk, "parent": "PHOTON-7",
            "trunk": "/t/photon-7"}


GREEN = {"id": "c0", "v": 2, "exit": 0, "reds": []}   # (a passing call record: --code --whole's or the check's)


def walk(results):
    """THE PLAN WALKED: each step of LAND_STEPS fed its (rc, out) until land_turn ends the job - (the steps run, its end)."""
    ran = []
    for step in jobs.LAND_STEPS:
        ran.append(step)
        rc, out = results.get(step, (0, {"rec": GREEN} if step in ("code-whole", "check") else {}))
        head, body, state = jobs.land_turn(step, rc, out)
        if head is not None:
            return ran, (head, body, state)
    return ran, None


def job(n, kind, args=()):   # (each toy job a lane of its own: its own tree - one job a tree, SERVER-UPG-2)
    return jobs.new_job(jobs.job_id(f"20261207T1200{n:02d}.000000Z", 100 + n), kind, f"/t/{n}", TIPS, list(args), "toy", "at")


class LandPlan(unittest.TestCase):
    def test_the_step_list_from_a_fed_dry_run(self):
        # a clean dry-run (a WARN and the `base` objection - the job rebases - are no refusal): every step in order, PASS at the end
        ran, end = walk({"dry-run": (0, dry(WARN, BASE)), "warm": (0, {"parent": "PHOTON-7", "tip": "d" * 40})})
        self.assertEqual(ran, ["dry-run", "rebase", "code-whole", "check", "land", "warm"])
        self.assertEqual(end, ("PASS", ["LANDED on PHOTON-7 at dddddddddddd"], "landed"))

    def test_paperwork_first_no_build_no_card(self):
        # (the harness audit: 85 card-minutes on landings refused for paperwork AFTER their check) a PAPERWORK objection stands at
        # the dry-run: the job ends there - no rebase, no build, no check
        ran, (head, body, state) = walk({"dry-run": (2, dry(["REFUSE", "verdict", "THE VERDICT: no final read"], WARN))})
        self.assertEqual(ran, ["dry-run"])
        self.assertEqual(head, "REFUSED: PAPERWORK REFUSE verdict: THE VERDICT: no final read")
        self.assertIsNone(state)   # (nothing was landed or sent back: no landing record)

    def test_the_owed_look_is_paperwork_at_the_dry_run(self):
        # (SERVER-UPG-3 (1): REDS-C8's land job 20261208T015156.656703Z-3470479 ran its whole check, then said LOOK OWED) the lead's
        # dry-run step objects with kind `look` when the lane's read names moves and the trunk owes a look: REFUSED there, PAPERWORK,
        # beside the rebase's own `base` objection - no rebase, no build, no card
        look = ["REFUSE", "look", "LOOK OWED: B1, mover moved on the trunk with no pair - refs.sh look build"]
        ran, (head, body, state) = walk({"dry-run": (1, dry(WARN, BASE, look))})
        self.assertEqual(ran, ["dry-run"])
        self.assertEqual(head, "REFUSED: PAPERWORK REFUSE look: " + look[2])
        self.assertEqual((jobs.kind_class("look"), "look" in jobs.STEP_MADE, state), ("PAPERWORK", False, None))

    def test_stops_at_the_first_refused(self):
        ran, (head, body, _) = walk({"dry-run": (2, dry(["REFUSE", "trailers", "a Co-Authored-By line"],
                                                          ["REFUSE", "build", "THE WHOLE BUILD FAILED"]))})
        self.assertEqual(ran, ["dry-run"])
        self.assertEqual(head, "REFUSED: PAPERWORK REFUSE trailers: a Co-Authored-By line")
        self.assertEqual(body[0], "CODE REFUSE build: THE WHOLE BUILD FAILED")   # (every objection, each its class first)

    def test_what_a_later_step_makes_is_no_refusal_at_the_dry_run(self):
        # (the first real use, job 20261207T215115.474212Z-2537538: its dry-run REFUSED `feature-end` - exactly what its own
        # code-whole step makes) it alone: the job goes on to the rebase; its own step decides it
        made = (["REFUSE", "feature-end", "THE FEATURE END (a tool lane): no `spec.sh test TOY --code --whole` that stands at the tip"],)
        ran, end = walk({"dry-run": (2, dry(*made)), "warm": (0, {"parent": "PHOTON-7", "tip": "d" * 40})})
        self.assertEqual(ran, ["dry-run", "rebase", "code-whole", "check", "land", "warm"])
        self.assertEqual(end[0], "PASS")
        # control: a real paperwork objection beside them stops the job at the dry-run, PAPERWORK, naming that one alone
        ran, end = walk({"dry-run": (2, dry(*made, ["REFUSE", "verdict", "THE VERDICT: no final read"]))})
        self.assertEqual(ran, ["dry-run"])
        self.assertEqual(end, ("REFUSED: PAPERWORK REFUSE verdict: THE VERDICT: no final read", [], None))

    def test_no_step_makes_a_six_its_objection_stands_at_the_dry_run(self):
        # THE FIVE ARE NOT A LANDING CONDITION (WORKSPACE-CLEANUP R3): no trunk-six step, and the check runs no six (the lead's
        # spec.master_check), so a `six` REFUSE (a moved pose the read names no cause for) is judged at the dry-run as it stands
        self.assertNotIn("trunk-six", jobs.LAND_STEPS)
        self.assertNotIn("six", jobs.STEP_MADE)
        ran, end = walk({"dry-run": (2, dry(["REFUSE", "six", "THE SIX MOVED at the tip and the verdict names no cause for B1"]))})
        self.assertEqual(ran, ["dry-run"])
        self.assertTrue(end[0].startswith("REFUSED: PAPERWORK REFUSE six: THE SIX MOVED"), end)

    def test_a_conflict(self):
        ran, (head, body, state) = walk({"dry-run": (0, dry()), "rebase": (1, {"log": "/q/logs/7/2-rebase.out"})})
        self.assertEqual(ran, ["dry-run", "rebase"])
        self.assertTrue(head.startswith("REFUSED: CONFLICT"), head)
        self.assertEqual((body, state), (["its output: /q/logs/7/2-rebase.out"], "back"))

    def test_a_red_at_code_whole(self):
        red = "RED: `spec.sh test TOY --code --whole` exit 1 (call c1): red a.one: NOT DECLARED"
        rec = {"id": "c1", "v": 2, "exit": 1, "reds": ["a.one"]}
        ran, (head, body, state) = walk({"dry-run": (0, dry()), "code-whole": (1, {"rec": rec, "red": red})})
        self.assertEqual(ran[-1], "code-whole")
        self.assertEqual((head, body[0], state), ("RED", red, "back"))

    def test_a_red_at_the_check(self):
        red = "RED: `spec.sh test TOY` exit 1 (call c2): red a.two: NOT DECLARED"
        rec = {"id": "c2", "v": 2, "exit": 1, "reds": ["a.two"]}
        ran, (head, body, state) = walk({"dry-run": (0, dry()), "check": (1, {"rec": rec, "red": red})})
        self.assertEqual(ran, ["dry-run", "rebase", "code-whole", "check"])
        self.assertEqual((head, body[0], state), ("RED", red, "back"))
        # control: a declared red passed by the judge (no `red`) goes on to the land
        ran, _ = walk({"dry-run": (0, dry()), "check": (1, {"rec": rec, "red": None})})
        self.assertEqual(ran[-1], "warm")

    def test_a_refused_claim_goes_back_the_lanes(self):
        # (REDS-SYSTEM-1 C2, the lead's ruling 2026-12-08: a claimed red the landing did not close - queue.claims at an exit-0
        # check - is the lane's: it claimed a fix it did not make; the landing record says `back`, never None as paperwork)
        why = ("REFUSED: the lane claimed a fix it did not make (REDS-SYSTEM-1 C2) - gi.x: its row gi.x is still red "
               "(fix it, or `spec.sh claim TOY --drop <red>`)")
        rec = {"v": 2, "exit": 0}
        ran, (head, body, state) = walk({"dry-run": (0, dry()), "check": (0, {"rec": rec, "red": why})})
        self.assertEqual((ran[-1], head, state), ("check", why, "back"))
        # control: no refusal - the land goes on; another REFUSED at the check (lead main's paperwork, before its stage 3 merge)
        # ends the job with no landing record, as before
        self.assertEqual(jobs.land_turn("check", 0, {"red": None, "rec": rec}), (None, [], None))
        self.assertEqual(jobs.land_turn("check", 0, {"red": "REFUSED: the table", "rec": rec}), ("REFUSED: the table", [], None))

    def test_a_check_that_is_no_proof_is_no_verdict_never_back(self):
        # (S2's read: queue.judge turned every gate reason into RED) the reader's five fed records - each with the judge's why as
        # `red` - are NO VERDICT, no landing record, the lane never sent back; at --code --whole and at the check alike
        five = {
            "a row of no verdict": (1, {"id": "t-1", "v": 2, "exit": 1, "reds": [], "no_verdict": {"a.row": "a timeout"}}),
            "a row not run": (1, {"id": "t-2", "v": 2, "exit": 1, "reds": [], "not_run": {"b.row": ["c.row"]}}),
            "a VOID check": (1, {"id": "t-3", "v": 2, "exit": 1, "reds": ["a.one"], "void": "the tree was rebuilt"}),
            "an exit-2 refusal": (2, {"id": "t-4", "v": 2, "exit": 2}),
            "no record": (1, None),
        }
        for step in ("code-whole", "check"):
            for what, (rc, rec) in five.items():
                head, _, state = jobs.land_turn(step, rc, {"rec": rec, "red": f"RED: `spec.sh test X` exit {rc}: the judge's why"})
                self.assertTrue(head.startswith("NO VERDICT"), (step, what, head))
                self.assertIsNone(state, (step, what))
        # control: a red row with a row not run BEHIND it is a proof - the undeclared red is RED, back; a failed build is RED
        rec = {"id": "t-5", "v": 2, "exit": 1, "reds": ["a.one"], "not_run": {"b.row": ["a.one"]}}
        self.assertEqual(jobs.land_turn("check", 1, {"rec": rec, "red": "red a.one: NOT DECLARED"})[::2], ("RED", "back"))
        rec = {"id": "t-6", "v": 2, "exit": 1, "build_failed": True}
        self.assertEqual(jobs.land_turn("code-whole", 1, {"rec": rec, "red": None})[::2], ("RED", "back"))


class Reconcile(unittest.TestCase):
    def test_a_crash_between_land_and_end_reconciles_from_the_trunk(self):
        it = {"seq": 9, "ptree": "/t/photon-7", "trunk_before": "a" * 40, "lane_tip": "b" * 40}
        self.assertEqual(jobs.reconcile(it, "b" * 40), ("landed", "PASS"))                 # (moved to the lane's tip: LANDED)
        what, head = jobs.reconcile(it, "a" * 40)                                           # (unmoved: NO VERDICT, the lane back)
        self.assertEqual(what, "unmoved")
        self.assertTrue(head.startswith("NO VERDICT"), head)
        for now in ("c" * 40, None):                                                       # (neither, or unreadable: the lead's)
            what, head = jobs.reconcile(it, now)
            self.assertEqual(what, "other")
            self.assertTrue(head.startswith("NO VERDICT"), head)


class ObjectionTable(unittest.TestCase):
    def test_paperwork_kinds(self):
        for k in ("verdict", "record", "done", "trailers", "decision", "ceiling", "team", "red-once", "checkout"):
            self.assertEqual(jobs.kind_class(k), "PAPERWORK", k)

    def test_code_kinds(self):
        for k in ("build", "rows"):
            self.assertEqual(jobs.kind_class(k), "CODE", k)
        self.assertEqual(jobs.refusals([["REFUSE", "build", "THE WHOLE BUILD FAILED"]], True, "P", "/t"),
                         ["CODE REFUSE build: THE WHOLE BUILD FAILED"])

    def test_unknown_kind_is_paperwork(self):
        self.assertEqual(jobs.kind_class("a-kind-the-gate-adds-later"), "PAPERWORK")
        self.assertEqual(jobs.refusals([["NOT CHECKED", "prices", "the rows"]], True, "P", "/t"),
                         ["PAPERWORK NOT CHECKED: prices (needs the rows)"])
        # a parent that is not the trunk: the job moves only the trunk
        self.assertTrue(jobs.refusals([], False, "OTHER-1", "/t/photon-7")[0].startswith("PAPERWORK REFUSE parent: the parent OTHER-1"))


class TrunkHold(unittest.TestCase):
    HOLD = {12: "the trunk is HELD (PROCESS § 3 (8)): landing 12 (TOY-RA) brought a.one - 90 min of 120 left"}

    def test_hold_without_fixes_waits(self):
        lj, bj = job(1, "land"), job(2, "test", ["--code"])
        starts, waits = jobs.pick([lj, bj], [], None, self.HOLD)
        self.assertEqual([j["id"] for j in starts], [bj["id"]])   # (it holds no worker: a later build-only job runs)
        self.assertIn("landing 12 (TOY-RA) brought a.one", waits[lj["id"]])
        starts, _ = jobs.pick([lj], [], None, {})                  # (control: no hold - it starts)
        self.assertEqual([j["id"] for j in starts], [lj["id"]])

    def test_hold_passes_its_fixes(self):
        fix, other = job(1, "land", ["--fixes", "12"]), job(2, "land", ["--fixes", "11"])
        starts, waits = jobs.pick([fix, other], [], None, self.HOLD)
        self.assertEqual([j["id"] for j in starts], [fix["id"]])
        self.assertIn(other["id"], waits)
        with self.assertRaises(ValueError):
            job(3, "land", ["--fixes", "x"])   # (a bad form refused at submit, by name)


class TwoLandings(unittest.TestCase):
    def test_one_after_the_other(self):
        a, b = job(1, "land"), job(2, "land")
        starts, waits = jobs.pick([a, b], [], None, {})
        self.assertEqual([j["id"] for j in starts], [a["id"]])
        self.assertIn("worker", waits[b["id"]])                     # (never stacked: one landing in flight)
        starts, _ = jobs.pick([b], [a], None, {})
        self.assertEqual(starts, [])                               # (not while the first runs)
        starts, _ = jobs.pick([b], [], None, {})
        self.assertEqual([j["id"] for j in starts], [b["id"]])     # (then the second)

    def test_the_second_replanned_on_the_new_trunk(self):
        # the first landed: the trunk moved, the second's own tree did not - it is no "moved tree" (its tips are its own), and its
        # dry-run's `base` objection (not a fast-forward of the NEW trunk) is the job's to rebase: it goes on to `rebase`
        b = job(2, "land")
        self.assertIsNone(jobs.moved(b["tips"], dict(TIPS)))
        head, _, _ = jobs.land_turn("dry-run", 2, dry(BASE))
        self.assertIsNone(head)
        ran, _ = walk({"dry-run": (2, dry(BASE)), "rebase": (1, {})})
        self.assertEqual(ran, ["dry-run", "rebase"])   # (and a conflict with the new trunk there: REFUSED CONFLICT, nothing landed)


if __name__ == "__main__":
    unittest.main()
