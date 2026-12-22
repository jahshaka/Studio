"""SERVER-UPG-4 (BUILD_SERVER_1_SPEC.md, THE SERVER's UPGRADE LIST): a fed spool, the scheduler fed its jobs and the service's own
run() with its build phase mocked at its seam - no tree, no box, no card. Run: python3 -I -B -m unittest discover -s
buildserver/tests/unit"""
import io
import os
import select
import shutil
import sys
import tempfile
import threading
import unittest
from unittest import mock

sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "lib"))
import jobd  # noqa: E402
import jobs  # noqa: E402

TIPS = {"studio": "s" * 40, "irisgl": "i" * 40, "fork": "f" * 40}
B2 = "/w/test-cost-1-b2"


def job(n, kind, tree=B2, args=()):
    return jobs.new_job(jobs.job_id(f"20261208T0500{n:02d}.000000Z", 500000 + n), kind, tree, TIPS, list(args), "toy", "at")


def card(n, tree=B2):
    return job(n, "card", tree, ["--", "ctest", "-R", "^gi\\.walk_rough$"])


class AJobBetweenItsPhasesHoldsNoWorker(unittest.TestCase):
    """(2) B2's SERVER: line, 2026-12-08: B2's card job, its build phase done, waited ~2 h for the card worker behind two landings
    and `job.sh cancel` refused it as running. A running job BETWEEN ITS PHASES holds no WORKER and can be cancelled; it keeps its
    TREE (SERVER-UPG-8 (2), the brief's ruling: the build-and-card pair one unit - test_upg8.ATreesSecondJobWaits)."""

    def test_a_job_between_its_phases_holds_no_worker_but_its_tree(self):
        waiting = dict(card(1), holds=[], want="card")              # (its build phase done: it gave the build worker up)
        landing = dict(job(2, "land", "/w/reds-c8"), holds=["card", "land"])   # (a landing runs its check on the card)
        build, other = job(3, "build"), job(4, "build", "/w/other")
        grants, waits = jobs.pick([build, other], [waiting, landing], None)
        self.assertEqual([(g["id"], g["holds"]) for g in grants], [(other["id"], ["build"])])   # (another tree's build runs)
        self.assertEqual(waits[waiting["id"]], "waits: the card worker")
        self.assertEqual(waits[build["id"]], f"waits: its tree runs job {waiting['id']} (one job a tree)")

    def test_the_next_phase_holds_no_worker_while_it_waits(self):
        waiting = dict(card(1), holds=[], want="card")
        busy = dict(card(6, "/w/busy"), holds=["card"])              # (the card taken elsewhere)
        other = dict(card(4, "/w/other"), holds=[], want="build")    # (another tree's job behind it, wanting the build worker)
        grants, waits = jobs.pick([], [waiting, busy, other], None)
        self.assertEqual([(g["id"], g["holds"]) for g in grants], [(other["id"], ["build"])])
        self.assertEqual(waits[waiting["id"]], "waits: the card worker")
        # (the card free: its card phase starts in its own tree; a new job of the tree waits)
        late = job(5, "build")
        grants, waits = jobs.pick([late], [waiting], None)
        self.assertEqual([g["id"] for g in grants], [waiting["id"]])
        self.assertEqual(waits[late["id"]], f"waits: its tree runs job {waiting['id']} (one job a tree)")

    def test_control_a_landing_and_a_running_phase_keep_their_tree(self):
        build = job(3, "build")
        for running in (dict(job(2, "land"), holds=["land"], want="card"),   # (a landing between its steps: THE LANDING held)
                        dict(card(1), holds=["card"]),                       # (a card phase that runs)
                        dict(job(6, "full"), holds=[], want="card")):        # (the full job between two slices)
            _, waits = jobs.pick([build], [running], None)
            self.assertEqual(waits[build["id"]], f"waits: its tree runs job {running['id']} (one job a tree)", running["kind"])
        self.assertFalse(jobs.between_phases(dict(card(1), holds=["card"], want="card")))


class TheTrunkTreeIsATree(unittest.TestCase):
    """landing 107 (a server fault, 2026-12-08): a land job's `land` step fast-forwarded and BUILT the trunk tree while the lead's
    card job 20261208T082603.342437Z-566354 ran in it - the run voided, the land NO VERDICT at BuiltFrom.cmake:52. A land job's
    TRUNK_STEPS step holds the trunk tree like any tree: it waits for the job running there, and no job starts there under it."""

    P = "/w/photon-2"

    def land(self, **kw):
        return dict(job(2, "land", "/w/lane"), ptree=self.P, **kw)

    def test_a_land_step_in_the_trunk_waits_for_the_job_running_there(self):
        lead_card = dict(card(1, self.P), holds=["card"])                 # (the lead's card job runs in the trunk tree)
        land = self.land(holds=["land"], want="build", trunk_step="land")
        grants, waits = jobs.pick([], [lead_card, land], None)
        self.assertEqual(grants, [])
        self.assertEqual(waits[land["id"]], f"waits: its trunk tree runs job {lead_card['id']} (one job a tree)")
        grants, _ = jobs.pick([], [land], None)                            # (control: the trunk free - the step runs)
        self.assertEqual([g["id"] for g in grants], [land["id"]])

    def test_no_job_starts_in_the_trunk_under_a_land_step(self):
        build = job(3, "build", self.P)
        _, waits = jobs.pick([build], [self.land(holds=["build", "land"], trunk_step="land")], None)
        self.assertEqual(waits[build["id"]], f"waits: its tree runs job {self.land()['id']} (one job a tree)")
        # (control: a land job in a step that is not the trunk's - its check, its code-whole - leaves the trunk tree free)
        grants, _ = jobs.pick([build], [self.land(holds=["card", "land"])], None)
        self.assertEqual([g["id"] for g in grants], [build["id"]])

    def test_a_land_steps_grant_is_a_use_of_the_trunk_tree(self):
        # (a card job of the trunk waiting between its phases then reads NO VERDICT: its tree was used under it)
        S = tempfile.mkdtemp(prefix="upg4-trunk-")
        self.addCleanup(shutil.rmtree, S, True)
        jobd.ensure(S)
        svc = jobd.Service(S)
        self.addCleanup(os.close, svc.r)
        self.addCleanup(os.close, svc.w)
        waiting = card(1, self.P)
        svc.used(waiting)                                                  # (its build phase's grant: 1)
        svc.used(self.land(trunk_step="land", holds=["build", "land"]))    # (the land step's grant: the trunk's 2)
        waiting["holds"] = ["card"]
        svc.used(waiting)                                                  # (its card phase's grant: builds nothing, still 2)
        self.assertEqual(jobs.tree_used(1, waiting["tree_use"]), "NO VERDICT: its tree was used by another job while it waited "
                         "for its worker (1 phase(s) of other jobs) - submit again")


class Svc(unittest.TestCase):
    def setUp(self):
        self.S = tempfile.mkdtemp(prefix="upg4-")
        self.addCleanup(shutil.rmtree, self.S, True)
        jobd.ensure(self.S)
        self.svc = jobd.Service(self.S)
        self.addCleanup(os.close, self.svc.r)
        self.addCleanup(os.close, self.svc.w)


class AJobBetweenItsPhasesCancels(Svc):
    """(2) `job.sh cancel` of B2's waiting card job said "running": a job between its phases is cancelled by the service, whose
    thread waits for its worker - its result NO VERDICT (cancelled), then its request removed. The service's run() of the card
    job, its build phase mocked; the request written once the job waits for the card (the take's wake on the service's pipe: the
    event)."""

    def test_the_service_ends_a_job_cancelled_while_it_waits_for_the_card(self):
        j = dict(card(1), args=["--", "python3", "x.py"])
        jobd.write_atomic(self.S, "running", j["id"] + ".json", "{}")
        self.svc.running[j["id"]] = j
        built = []
        with mock.patch.object(jobd, "tips", return_value=TIPS), \
                mock.patch.object(jobd.Service, "build_phase", lambda s, jj, log, tree, cf: built.append(cf) or (None, ["build: toy"])), \
                mock.patch.object(jobd.Service, "card", side_effect=AssertionError("the card ran after the cancel")):
            t = threading.Thread(target=self.svc.run, args=(j,), daemon=True)
            t.start()
            select.select([self.svc.r], [], [])           # (the take's wake: it waits for the card worker now)
            self.assertTrue(jobs.between_phases(j))
            jobd.write_atomic(self.S, "running", j["id"] + ".cancel", "at\n")
            self.svc.cancels()
            t.join(60)                                    # (a bound on a hang only: the cancel's notify ends it at once)
        self.assertFalse(t.is_alive())
        self.assertEqual(built, [True])
        self.assertEqual(open(os.path.join(self.S, "done", j["id"] + ".result")).read().splitlines()[:2],
                         [jobs.CANCELLED_BETWEEN, "build: toy"])
        self.assertFalse(os.path.exists(os.path.join(self.S, "running", j["id"] + ".cancel")))
        self.assertNotIn(j["id"], self.svc.running)

    def test_the_card_phase_reads_the_tips_again(self):
        # (the tree was free while the job waited: a lane commit built by its own build job meanwhile is never run as this job's)
        j = card(1)
        moved = dict(TIPS, studio="t" * 40)
        for now, want in ((moved, (jobs.moved(TIPS, moved), [], False)), (TIPS, None)):   # (control: the same tips - it runs)
            self.svc.used(j)                                       # (its build phase's grant)
            with mock.patch.object(jobd.Service, "take", lambda s, jj, w: s.used(jj) or True), \
                    mock.patch.object(jobd, "tips", return_value=now):
                self.assertEqual(self.svc.card_phase(j, B2), want)

    def test_a_tree_used_by_another_job_while_it_waits_is_no_verdict(self):
        # (THE FINAL READ of b3e653860, BACK: the lane's next job took the free tree, its build relinked part of it and FAILED, so
        # BUILT_FROM stayed (cmake/BuiltFrom.cmake:6-9) and the card phase ran on changed binaries at the old tips. The server's
        # own record decides, never the stamp: the job's own card_phase() waits in take(), then the card phase is granted.
        # SERVER-UPG-8 (2): the real schedule() no longer starts the other job on the tree - it waits behind the pair ("waits");
        # a use counted between the two grants anyway ("hole": the guard, the count) still voids)
        for other in ("waits", "hole", None):   # (control: no other job between - the card phase runs)
            svc = jobd.Service(self.S)
            self.addCleanup(os.close, svc.r)
            self.addCleanup(os.close, svc.w)
            j = dict(card(1), args=["--", "python3", "x.py"], holds=["build"])
            svc.used(j)                                            # (its start: the build phase)
            svc.running[j["id"]] = j
            landing = dict(job(2, "land", "/w/reds-c8"), holds=["card", "land"])   # (the card busy: a landing's check)
            svc.running[landing["id"]] = landing
            k = job(3, "test", args=["--code"])                    # (the lane's next job: its build fails; no stamp written)
            if other:
                jobd.write_atomic(self.S, "pending", k["id"] + ".json", jobd.json.dumps(k))
            got = []
            with mock.patch.object(jobd, "owner_running", return_value=None), \
                    mock.patch.object(jobd, "trunk_hold", return_value={}), mock.patch.object(jobd, "tips", return_value=TIPS):
                t = threading.Thread(target=lambda: got.append(svc.card_phase(j, B2)), daemon=True)
                t.start()
                select.select([svc.r], [], [])                     # (the take's wake: it waits for the card now)
                os.read(svc.r, 4096)
                with mock.patch.object(jobd.threading, "Thread"):
                    svc.schedule()                                 # (k waits behind j's pair; j still waits for the card)
                self.assertNotIn(k["id"], svc.running)
                if other:
                    self.assertEqual(svc.waits[k["id"]], f"waits: its tree runs job {j['id']} (one job a tree)")
                if other == "hole":
                    with svc.lock:
                        svc.used(dict(k, holds=["build"]))         # (a phase of k counted on the tree anyway: the guard's case)
                self.assertEqual(j.get("want"), "card")
                svc.running.pop(landing["id"])                     # (the landing ended: the card free)
                svc.schedule()                                     # (j's card phase granted)
                t.join(60)                                         # (a bound on a hang only: the grant's notify ends it at once)
            self.assertFalse(t.is_alive())
            if other:
                os.remove(os.path.join(self.S, "pending", k["id"] + ".json"))
            if other == "hole":
                self.assertEqual(got, [("NO VERDICT: its tree was used by another job while it waited for its worker (1 phase(s) of "
                                        "other jobs) - submit again", [], False)])
            else:
                self.assertEqual(got, [None])
        self.assertEqual(jobs.tree_used(None, 2), "NO VERDICT: its tree was used by another job while it waited for its worker "
                         "(its use unknown) - submit again")

    def test_a_request_for_a_running_phase_is_refused_by_its_removal(self):
        j = dict(card(1), holds=["card"])                 # (its card phase runs)
        self.svc.running[j["id"]] = j
        jobd.write_atomic(self.S, "running", j["id"] + ".cancel", "at\n")
        self.svc.cancels()
        self.assertFalse(os.path.exists(os.path.join(self.S, "running", j["id"] + ".cancel")))
        self.assertNotIn("cancelled", j)


class TheLandJobsPriceStepReadsTheDeclaredReds(Svc):
    """SPECS/REDS_SYSTEM_1_SPEC.md call C5: a land job's price step (`own` given) reads lead main's committed OPEN_REDS
    (committed_declared, fed here): a declared price of a row the lane's diff does NOT reach is listed DECLARED; the lane's own
    row over its budget is a `WARN price:` line, declared or not (WORKSPACE-CLEANUP R2); unread, said."""

    def step(self, decl, own, unpriced=None):
        def spawn(job, cmd, log, cwd, out=None):
            with open(cmd[-1], "w") as f:
                jobd.json.dump({"over": [["gi.bounce_series.high::fade", 11.92, 10.0]],
                                "unpriced": (unpriced or {}) if job["id"] == "J-land" else {},
                                "beside": self.beside if job["id"] == "J-land" else {}}, f)
            return mock.Mock(wait=lambda: 0)
        self.svc.spawn = spawn
        row = {"gi.bounce_series.high"}
        with mock.patch.object(jobd, "committed_declared", return_value=decl) as read:
            got = self.svc.price_step({"id": "J-land"}, os.path.join(self.S, "logs", "x.log"), B2, own=own, mine=row)
            listing = self.svc.price_step({"id": "J-card"}, os.path.join(self.S, "logs", "y.log"), B2, mine=row)
        self.assertEqual(read.call_count, 1)   # (a land job's step alone reads lead main)
        self.assertEqual(listing, ["OVER gi.bounce_series.high::fade 11.92 > 10"])
        return got

    beside = {}

    def test_the_line_says_what_the_row_ran_beside(self):
        self.beside = {"gi.bounce_series.high::fade": " (beside x.row for 9 s; the table: 3 at this version)"}
        for own, line in ((set(), "OVER"), ({"gi.bounce_series.high"}, "WARN price:")):
            self.assertEqual(self.step({}, own), [f"{line} gi.bounce_series.high::fade 11.92 > 10 (beside x.row for 9 s; the table: 3 "
                                                  "at this version)"])

    DECL = {"gi.bounce_series.high.fade (over its budget)": {"line": 17}}

    def test_a_declared_verdict_the_diff_does_not_reach_is_listed(self):
        self.assertEqual(self.step(self.DECL, set()), ["OVER gi.bounce_series.high::fade 11.92 > 10 - DECLARED"])

    def test_the_lanes_own_verdict_is_a_warn_declared_or_not(self):
        for decl in (self.DECL, {}):
            self.assertEqual(self.step(decl, {"gi.bounce_series.high"}), ["WARN price: gi.bounce_series.high::fade 11.92 > 10"])
        lines = self.step(None, {"gi.bounce_series.high"})   # (lead main unreadable: said)
        self.assertEqual(lines[0], "WARN price: gi.bounce_series.high::fade 11.92 > 10")
        self.assertIn("could not be read", lines[-1])

    def test_a_declared_red_with_no_price_is_said_as_one(self):
        # (landing 220's read: its 11 UNPRICED names were the 11 declared reds - a price is a PASS, a red has none)
        got = self.step({"a.red": {"line": 3}}, set(), {"a.red": "ran", "b.row": "ran"})
        self.assertEqual(got[1:], ["UNPRICED (a declared red: no PASS to price; never judged): a.red",
                                   "UNPRICED (ran with no price fact of its own and no table line at its own record's version; "
                                   "never judged): b.row"])


class TheCancelVerb(unittest.TestCase):
    """(2) the client: `job.sh cancel` of a running job between its phases asks the service (running/<id>.cancel, the wake) and
    ends on its answer - the result (cancelled) or the request removed (refused). The service and its watcher fed."""

    def setUp(self):
        self.S = tempfile.mkdtemp(prefix="upg4-cancel-")
        self.addCleanup(shutil.rmtree, self.S, True)
        jobd.ensure(self.S)
        self.j = dict(card(1), holds=[], want="card")
        jobd.write_atomic(self.S, "running", self.j["id"] + ".json", jobd.json.dumps(self.j))

    def watcher(self, answer):
        test = self

        class Fed:
            def __init__(self, *dirs):
                pass

            def wait(self, *fds):   # (the service's answer, at the first wake after the request)
                jid = test.j["id"]
                if answer == "cancel":
                    jobd.write_atomic(test.S, "done", jid + ".result", jobs.CANCELLED_BETWEEN + "\nlog: toy.log\n")
                os.remove(os.path.join(test.S, "running", jid + ".cancel"))
                return [0]
        return Fed

    def cancel(self, answer):
        with mock.patch.dict(os.environ, {"JAH_JOBS_ROOT": self.S}), \
                mock.patch.object(jobd, "service", lambda S: (os.getpid(), "fed")), \
                mock.patch.object(jobd.os, "kill") as kill, \
                mock.patch.object(jobd, "Inotify", self.watcher(answer)), \
                mock.patch("sys.stdout", new_callable=io.StringIO) as out, mock.patch("sys.stderr", new_callable=io.StringIO) as err:
            rc = jobd.cancel([self.j["id"]])
        return rc, out.getvalue(), err.getvalue(), kill.call_count

    def test_a_job_between_its_phases_is_cancelled(self):
        self.assertEqual(self.cancel("cancel"), (0, f"cancelled {self.j['id']}\n", "", 1))

    def test_a_phase_that_began_first_is_refused(self):
        rc, _, err, _ = self.cancel("refuse")
        self.assertEqual(rc, 2)
        self.assertIn("next phase began first (never cut)", err)

    def test_control_a_running_phase_is_never_asked(self):
        jobd.write_atomic(self.S, "running", self.j["id"] + ".json", jobd.json.dumps(dict(self.j, holds=["card"])))
        rc, _, err, kills = self.cancel("cancel")
        self.assertEqual((rc, kills), (2, 0))
        self.assertIn("runs a phase (never cut)", err)
        self.assertFalse(os.path.exists(os.path.join(self.S, "done", self.j["id"] + ".result")))


if __name__ == "__main__":
    unittest.main()
