"""SERVER-UPG-8 (1): THE LAND JOB FAILS EARLY - what a land job can know before its whole build and its check is judged at the
first point it can be known, with no worker held (jobs.early_turn after the dry-run, the rebase and trunk-six; jobs.trunk_guard
before code-whole and the check). Fed inputs only - no box, no tree, no clock.
Run: python3 -I -m unittest discover -s buildserver/tests/unit -v"""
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
if not os.environ.get("JAH_LOCAL_ROOT"):   # (a toy local root: never the box's)
    _LOCAL = tempfile.mkdtemp(prefix="upg8-local-")
    atexit.register(shutil.rmtree, _LOCAL, True)
    os.environ["JAH_LOCAL_ROOT"] = _LOCAL
    with open(os.path.join(_LOCAL, "box.md"), "w") as _f:   # (a toy box: a later module imports spec.py, which asks for one)
        _f.write("# The box toy (a toy)\n## Answered by hand\n" + "".join(f"- {k}: a toy\n" for k in jobd.local.hand_fields()))

GREEN = {"id": "c0", "v": 2, "exit": 0, "reds": []}
BASE = ["REFUSE", "base", "NOT A FAST-FORWARD in Studio - needs `spec.sh rebase TOY`"]
MADE = (["REFUSE", "whole", "no `spec.sh test TOY --code --whole` at the tip"], ["REFUSE", "six", "THE SIX: no record at the tip"],
        ["REFUSE", "feature-end", "THE FEATURE END: none at the tip"])


def dry(*objections):
    return {"seq": 7, "result": True, "objections": [list(o) for o in objections], "on_trunk": True, "parent": "PHOTON-7",
            "trunk": "/t/photon-7"}


def walk(steps=None, early=None, held=None):
    """THE LAND JOB's ORDER as jobd.Service.land runs it, fed: before a TRUNK_GUARDED step its trunk guard (`held`: {step: bool}),
    the step's land_turn (`steps`: {step: (rc, out)}), then for a step of EARLY the judgement copied forward (`early`: {step: (rc,
    facts)}) - (the steps run, the end or None)."""
    steps, early, held = steps or {}, early or {}, held or {}
    ran = []
    for step in jobs.LAND_STEPS:
        moved = jobs.trunk_guard(step, held.get(step, True), "p" * 40, "t" * 40)
        if moved:
            return ran, (moved, [], None)
        ran.append(step)
        rc, out = steps.get(step, (0, {"rec": GREEN} if step in ("code-whole", "check") else dry() if step == "dry-run" else {}))
        head, body, state = jobs.land_turn(step, rc, out)
        if head is None and step in jobs.EARLY:
            head, body, state = jobs.early_turn(step, *early.get(step, (0, {"moved": False} if step == "rebase" else {})))
        if head is not None:
            return ran, (head, body, state)
    return ran, None


LANDED = {"warm": (0, {"parent": "PHOTON-7", "tip": "d" * 40})}
MOVED = {"moved": True, "result": True, "log": "/s/logs/j.early-rebase.out"}


class FailsEarly(unittest.TestCase):
    def test_every_early_judgement_passing_is_the_plan_unchanged(self):
        # control: the facts all clean (the rebase moved the lane, the gate again clean but for what a later step makes) - every
        # step in order, PASS
        ran, end = walk(dict(LANDED, **{"dry-run": (0, dry(BASE))}),
                        {"dry-run": (0, {}), "rebase": (2, dict(MOVED, objections=list(MADE))), "trunk-six": (0, {"look": ""})})
        self.assertEqual(ran, list(jobs.LAND_STEPS))
        self.assertEqual(end[0], "PASS")

    def test_a_rebase_that_would_refuse_ends_at_the_first_step(self):
        # (a merge the replay cannot drop, the tree dirty, a live check: `spec.sh rebase` exit 2 - today said only at the rebase
        # step, after the build worker's wait) `spec.sh rebase --dry-run` exit 2 right after the dry-run: REFUSED, no rebase
        ran, (head, body, state) = walk(early={"dry-run": (2, {"log": "/s/logs/j.early-dry-run.out"})})
        self.assertEqual(ran, ["dry-run"])
        self.assertTrue(head.startswith("REFUSED: `spec.sh rebase --dry-run` exit 2"), head)
        self.assertEqual((body, state), (["its output: /s/logs/j.early-dry-run.out"], None))
        # its other exits are NO VERDICT, never a refusal
        self.assertTrue(jobs.early_turn("dry-run", 64, {})[0].startswith("NO VERDICT"))

    def test_a_read_that_does_not_carry_to_the_rebased_tip_ends_before_any_build(self):
        # the final read judged again at the REBASED tip: one that does not carry (by patch identity) is refused before code-whole -
        # `spec.sh land` said it with exit 2 only after the build and the check
        carry = ["REFUSE", "verdict", "THE VERDICT spikes/x/FINAL-READ-aaa.md at aaa does not carry to bbb"]
        ran, (head, body, state) = walk(early={"rebase": (2, dict(MOVED, objections=[*MADE, carry]))})
        self.assertEqual(ran, ["dry-run", "rebase"])
        self.assertEqual(head, "REFUSED: PAPERWORK REFUSE verdict: " + carry[2] + " - at the rebased tip, before any build")
        self.assertEqual((body, state), (["its output: /s/logs/j.early-rebase.out"], None))

    def test_the_branches_moved_base_is_judged_after_the_rebase(self):
        # `base` (NOT A FAST-FORWARD: landings 98 and 99, `spec.sh land` exit 2 after 90 and 104 min) is the rebase's to make: excused
        # at the dry-run, JUDGED at the rebased tip
        ran, (head, _, _) = walk(early={"rebase": (2, dict(MOVED, objections=[BASE]))})
        self.assertEqual((ran, head), (["dry-run", "rebase"], "REFUSED: PAPERWORK REFUSE base: " + BASE[2]
                                       + " - at the rebased tip, before any build"))
        self.assertEqual(jobs.refusals([BASE], True, None, None), [])   # (control: at the dry-run it is no refusal)

    def test_the_trunk_moved_under_the_landing_stops_before_the_long_steps(self):
        # the trunk's tip no longer under the lane's (a move by hand: THE LANDING keeps the job's own kind out) - NO VERDICT before
        # the check, never after it
        for step in jobs.TRUNK_GUARDED:
            ran, (head, body, state) = walk(held={step: False})
            self.assertEqual(ran[-1], jobs.LAND_STEPS[jobs.LAND_STEPS.index(step) - 1])
            self.assertTrue(head.startswith("NO VERDICT: the trunk moved under the landing"), head)
            self.assertIn(f"before {step}", head)
        self.assertIsNone(jobs.trunk_guard("check", None, None, None))   # (unknown: the land step's own test decides)
        self.assertIsNone(jobs.trunk_guard("land", False, "p", "t"))      # (the land step judges itself)

    def test_done_not_at_the_tip_is_bookkeeping_its_product_is_judged(self):
        # after a moving rebase `spec.sh done` is never at the tip: its WARN goes on (land.py:550-554); done's PRODUCT causes refuse
        warn = ["WARN", "done", "the spec is not done at the tree's tip (state done, done at aaa, the tree at bbb)"]
        self.assertEqual(jobs.early_turn("rebase", 0, dict(MOVED, objections=[warn, *MADE])), (None, [], None))
        team = ["REFUSE", "team", "no builders recorded (`spec.sh done --team`)"]
        head = jobs.early_turn("rebase", 2, dict(MOVED, objections=[warn, team]))[0]
        self.assertEqual(head, "REFUSED: PAPERWORK REFUSE team: " + team[2] + " - at the rebased tip, before any build")

    def test_the_look_owed_is_said_once_the_trunk_six_exists(self):
        # (REDS-C8's land job 20261208T015156.656703Z-3470479: LOOK OWED after a 49-min run; the dry-run's look leaves a trunk with no
        # six at its tip to the check, and every landing leaves the next one so) after trunk-six: REFUSED, PAPERWORK, as the dry-run
        owed = "LOOK OWED: B1, mover moved on the trunk with no pair - refs.sh look build"
        ran, (head, body, state) = walk(early={"trunk-six": (0, {"look": owed, "log": "/s/l.out"})})
        self.assertEqual(ran, ["dry-run", "rebase", "trunk-six"])
        self.assertEqual((head, state), ("REFUSED: PAPERWORK REFUSE look: " + owed, None))
        self.assertTrue(jobs.early_turn("trunk-six", 1, {"look": ""})[0].startswith("NO VERDICT"))

    def test_a_rebase_that_moved_nothing_is_not_judged_again(self):
        self.assertEqual(jobs.early_turn("rebase", 0, {"moved": False}), (None, [], None))
        self.assertTrue(jobs.early_turn("rebase", 2, {"moved": True})[0].startswith("NO VERDICT"))   # (no gate result)


class TheServiceAsksFirst(unittest.TestCase):
    """THE WIRING (jobd.Service.land with its spawn faked): each judgement copied forward is ASKED by the service with no worker -
    the verb's exit, its --json and its stdout fed - and ends the job there, the lane put back by `end`."""

    def land(self, rebase_dry=0, gate=None, look="", held=True):
        S = tempfile.mkdtemp(prefix="upg8-spool-")
        self.addCleanup(shutil.rmtree, S, True)
        jobd.ensure(S)
        svc = jobd.Service(S)
        self.addCleanup(os.close, svc.r)
        self.addCleanup(os.close, svc.w)
        L = {"steps": [], "asked": [], "released": []}

        class Child:
            def __init__(self, rc=0):
                self.rc = rc

            def wait(self):
                return self.rc

        def spawn(job, cmd, log, cwd, out=None):
            if "land-step" in cmd:
                name = cmd[cmd.index("land-step") + 1]
                L["steps"].append(name)
                if name == "end":
                    L["state"] = cmd[cmd.index("--state") + 1]
                o = {"dry-run": {"seq": 7, "result": True, "objections": [], "on_trunk": True, "ptree": "/w/photon-2",
                                 "landing": {"door": {"seq": 7, "verdict": "spikes/x/FINAL-READ-aaa.md"}, "record": {}}},
                     "check": {"rec": {"id": "c", "v": 2, "exit": 0, "ran": 2, "served": 0, "own": [], "selected": ["a"]}},
                     "code-whole": {"rec": {"id": "w", "v": 2, "exit": 0, "ran": 3, "served": 0}},
                     "warm": {"parent": "P", "tip": "d" * 40}}.get(name, {})
                with open(cmd[cmd.index("--json") + 1], "w") as f:
                    json.dump(o, f)
                return Child()
            if "price-step" in cmd:
                with open(cmd[-1], "w") as f:
                    json.dump({"over": []}, f)
                return Child()
            if cmd[1:4] == ["rebase", "LANE-X", "--dry-run"]:
                L["asked"].append("rebase --dry-run")
                return Child(rebase_dry)
            if cmd[1:4] == ["land", "LANE-X", "--dry-run"]:
                L["asked"].append("land --dry-run")
                with open(cmd[cmd.index("--json") + 1], "w") as f:
                    json.dump(gate or {"objections": []}, f)
                return Child(2 if (gate or {}).get("objections") else 0)
            if "-c" in cmd and cmd[cmd.index("-c") + 1] == jobd.LOOK_PY:
                L["asked"].append(("look", cmd[-2], cmd[-1]))
                with open(out, "w") as f:
                    f.write(look + "\n")
                return Child()
            return Child()
        svc.spawn = spawn
        svc.take = lambda *a: True
        svc.release = lambda j, w: L["released"].append(w)
        svc.rows_step = lambda *a, **k: (0, [], None)
        svc.trunk_held = lambda tree, ptree: (held, "p" * 40, "r" * 40)
        j = jobs.new_job(jobs.job_id("20261209T130001.000000Z", 801), "land", "/t", {"studio": "s" * 40}, [], "toy", "at")
        with mock.patch.object(jobd, "tips", return_value={"studio": "r" * 40}), \
                mock.patch.object(jobd, "committed_declared", return_value={}):   # (the rebase moved the lane: s -> r; no table read)
            L["head"], L["body"], _ = svc.land(j, os.path.join(S, "logs", "x.log"), "/t", "LANE-X")
        return L

    def test_all_clean_lands(self):
        L = self.land()
        self.assertEqual(L["head"], "PASS")
        self.assertEqual(L["asked"], ["rebase --dry-run", "land --dry-run",
                                      ("look", "spikes/x/FINAL-READ-aaa.md", jobd.canon("/w/photon-2"))])

    def test_the_rebase_dry_run_refusal_ends_it_at_the_first_step(self):
        L = self.land(rebase_dry=2)
        self.assertEqual((L["steps"], L["state"]), (["dry-run", "end"], "none"))
        self.assertTrue(L["head"].startswith("REFUSED: `spec.sh rebase --dry-run` exit 2"), L["head"])

    def test_the_gate_at_the_rebased_tip_ends_it_before_code_whole(self):
        carry = ["REFUSE", "verdict", "THE VERDICT: no final read at or under the tip rrr"]
        L = self.land(gate={"objections": [carry, ["REFUSE", "whole", "none at the tip"]]})
        self.assertEqual(L["steps"], ["dry-run", "rebase", "end"])
        self.assertTrue(L["head"].startswith("REFUSED: PAPERWORK REFUSE verdict: THE VERDICT"), L["head"])

    def test_the_look_owed_ends_it_after_trunk_six(self):
        L = self.land(look="LOOK OWED: B1 moved on the trunk with no pair - refs.sh look build")
        self.assertEqual(L["steps"], ["dry-run", "rebase", "trunk-six", "end"])
        self.assertEqual(L["head"], "REFUSED: PAPERWORK REFUSE look: LOOK OWED: B1 moved on the trunk with no pair - refs.sh look build")

    def test_the_trunk_moved_ends_it_before_code_whole_its_worker_given_back(self):
        L = self.land(held=False)
        self.assertEqual(L["steps"], ["dry-run", "rebase", "trunk-six", "end"])
        self.assertTrue(L["head"].startswith("NO VERDICT: the trunk moved under the landing"), L["head"])
        self.assertEqual(L["released"][-1], "build")   # (code-whole's worker, granted then given back)



class ATreesSecondJobWaits(unittest.TestCase):
    """SERVER-UPG-8 (2): the 18 "its tree was used by another job" NO VERDICTs of 2026-12-08 (14 on the trunk tree photon-2, 4 in
    lanes, 253 min) were each a short card job voided by a SIBLING of its own tree submitted with it - X built, Y built in the
    tree X had left between its phases, X's card phase then counted Y's phase and voided (and Y X's). A job's build-and-card pair is
    ONE UNIT for its tree: a job between its phases still holds its tree, the second job of the tree waits behind the pair and
    never voids it; the use count (jobs.tree_used) stands as the guard."""

    T = "/w/photon-2"

    def busy(self):   # (another tree's short card job on the card: the pair's card phase waits)
        return dict(jobs.new_job("C", "card", "/w/elsewhere", {"studio": "s" * 40}, ["--short", "90", "--", "true"], "toy", "at"),
                    holds=["card", "short"])

    def card(self, n, **kw):
        return dict(jobs.new_job(jobs.job_id(f"20261208T1039{n:02d}.000000Z", 2375700 + n), "card", self.T,
                                 {"studio": "s" * 40, "irisgl": "i" * 40, "fork": "f" * 40},
                                 ["--short", "90", "--", "python3", "-I", "x.py"], "toy", "at"), **kw)

    def test_the_sibling_waits_behind_the_pair(self):
        x = self.card(1, holds=[], want="card")   # (X: its build phase done, waiting for the card)
        y = self.card(2)                          # (Y: its sibling, submitted with it)
        grants, waits = jobs.pick([y], [x], None)
        self.assertEqual([g["id"] for g in grants], [x["id"]])                       # (X's card phase: its own tree)
        self.assertEqual(waits[y["id"]], f"waits: its tree runs job {x['id']} (one job a tree)")
        # (the card busy: X still waits for it - and Y still waits for X, holding no worker: another tree's build runs)
        other = jobs.new_job(jobs.job_id("20261208T103903.000000Z", 2375703), "build", "/w/lane", x["tips"], [], "toy", "at")
        grants, waits = jobs.pick([y, other], [x, self.busy()], None)
        self.assertEqual([g["id"] for g in grants], [other["id"]])
        self.assertEqual((waits[x["id"]], waits[y["id"]]), ("waits: a short card job runs",
                                                             f"waits: its tree runs job {x['id']} (one job a tree)"))
        # (X done: Y starts - its build phase, then its own card phase)
        grants, _ = jobs.pick([y], [], None)
        self.assertEqual([(g["id"], g["holds"]) for g in grants], [(y["id"], ["build"])])

    def test_a_build_job_of_the_tree_waits_behind_the_pair_too(self):
        x = self.card(1, holds=[], want="card")
        build = jobs.new_job(jobs.job_id("20261208T103904.000000Z", 2375704), "test", self.T, x["tips"], ["--code"], "toy", "at")
        grants, waits = jobs.pick([build], [x, self.busy()], None)   # (X waits for the card)
        self.assertEqual(waits[build["id"]], f"waits: its tree runs job {x['id']} (one job a tree)")
        self.assertTrue(jobs.between_phases(x))   # (still cancellable between its phases: `job.sh cancel` frees the tree)

    def test_a_land_step_in_the_trunk_waits_behind_the_pair(self):
        x = self.card(1, holds=[], want="card")
        land = dict(jobs.new_job("L", "land", "/w/lane", x["tips"], [], "toy", "at"), ptree=self.T, holds=["land"],
                    want="build", trunk_step="land")
        grants, waits = jobs.pick([], [x, land, self.busy()], None)   # (X waits for the card)
        self.assertEqual(waits[land["id"]], f"waits: its trunk tree runs job {x['id']} (one job a tree)")
        grants, waits = jobs.pick([], [x, land], None)   # (no deadlock: the card free, X takes it - the landing then its step)
        self.assertEqual([g["id"] for g in grants], [x["id"]])

    def test_the_two_runners_pair_now_both_answer(self):
        # the service's own order for the pair of 20261208T103942.593747Z-2375715 / 105117.504522Z-2391990: Y never runs a phase
        # between X's two, so X's card grant counts no other job's phase - and Y's build at its turn is its own use
        S = tempfile.mkdtemp(prefix="upg8-pair-")
        self.addCleanup(shutil.rmtree, S, True)
        jobd.ensure(S)
        svc = jobd.Service(S)
        self.addCleanup(os.close, svc.r)
        self.addCleanup(os.close, svc.w)
        x, y = self.card(1), self.card(2)
        order = []
        running, pending = [], [x, y]
        for turn in range(6):   # (the scheduler's turns: grants applied as Service.schedule applies them; the card busy at turn 1)
            grants, _ = jobs.pick(pending, running + ([self.busy()] if turn == 1 else []), None)
            for g in grants:
                j = next(k for k in pending + running if k["id"] == g["id"])
                if j in pending:
                    pending.remove(j)
                    running.append(j)
                j["holds"] = g["holds"]
                j.pop("want", None)
                seen = j.get("tree_use")
                svc.used(j)
                order.append((j["id"][-2:], g["holds"][0], None if "build" in g["holds"] else jobs.tree_used(seen, j["tree_use"], 0)))
                if "build" in g["holds"]:   # (its build phase ends: the build worker given up, the card asked)
                    j.update(holds=[], want="card")
                else:                       # (its card phase ends: the job is done)
                    running.remove(j)
        self.assertEqual(order, [("01", "build", None), ("01", "card", None), ("02", "build", None), ("02", "card", None)])


if __name__ == "__main__":
    unittest.main()
