"""SERVER-UPG-6 (5) THE TREE-USE COUNT VOIDS READ-ONLY NEIGHBOURS (the lead 2026-12-08: two runners' card jobs on the trunk tree,
20261208T103942.593747Z-2375715 and 105117.504522Z-2391990, each NO VERDICT "1 phase(s) of other jobs": X built, Y built - a
no-op - then X's card grant voided Y, Y's build voided X). The count rises only for a grant that can CHANGE the tree (A), and a
build phase that PASSED and changed nothing - its BUILT_FROM state equal and known before and after - is withdrawn (B, the Head
of Build and Test's ruling 12:17). A fed spool, the service's own used() / build_phase() with their children mocked at the spawn
seam; the stamp a file in a scratch tree - no box, no card. Run: python3 -I -B -m unittest discover -s buildserver/tests/unit"""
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
VOID = "NO VERDICT: its tree was used by another job while it waited for its worker (1 phase(s) of other jobs) - submit again"


def stamp(content="c0ffee", stale="0", targets="Jahshaka,all", studio="s" * 40):
    return (f"studio={studio}\nirisgl={'i' * 40}\ndirty=0\nfork_dirty=0\ncontent={content}\nstale={stale}\nstale_fork=0\n"
            f"stale_files=\ntargets={targets}\n")


class Tree(unittest.TestCase):
    def setUp(self):
        self.S = tempfile.mkdtemp(prefix="upg6-spool-")
        self.addCleanup(shutil.rmtree, self.S, True)
        jobd.ensure(self.S)
        self.svc = jobd.Service(self.S)
        self.addCleanup(os.close, self.svc.r)
        self.addCleanup(os.close, self.svc.w)
        self.T = tempfile.mkdtemp(prefix="upg6-tree-")
        self.addCleanup(shutil.rmtree, self.T, True)
        os.mkdir(os.path.join(self.T, "build-linux"))
        open(os.path.join(self.T, "build-linux", "build.ninja"), "w").close()   # (a configured tree)
        import util
        for p in (mock.patch.object(util, "build_dir_of", lambda t: os.path.join(t, "build-linux")),
                  mock.patch.object(jobd.local, "warm_store", return_value="/ws")):
            p.start()
            self.addCleanup(p.stop)

    def write_stamp(self, text):
        with open(os.path.join(self.T, "build-linux", "BUILT_FROM"), "w") as f:
            f.write(text)

    def card(self, n, kind="card"):
        args = ["--", "python3", "x.py"] if kind == "card" else ["--subsystem", "gi"]
        return jobs.new_job(jobs.job_id(f"20261208T1200{n:02d}.000000Z", 600000 + n), kind, self.T, TIPS, args, "toy", "at")

    def grant(self, j, *holds):
        j["holds"] = list(holds)
        with self.svc.lock:
            self.svc.used(j)

    def card_grant(self, j):
        """its card phase granted: (the job's tree_used answer)"""
        seen = j["tree_use"]
        self.grant(j, "card")
        return jobs.tree_used(seen, j["tree_use"], int(jobs.changes_tree(j)))

    def build_phase(self, j, rc=0, after=None):
        """the service's own build phase of `j`: its build child exits `rc` and leaves the stamp `after` (None: untouched)"""
        test = self

        class Child:
            def __init__(self, code):
                self.code = code

            def wait(self):
                return self.code

        def spawn(job, cmd, log, cwd, out=None):
            if "build-child" in cmd:
                open(cmd[-1], "a").close()   # (its build log)
                if after is not None:
                    test.write_stamp(after)
                return Child(rc)
            return Child(0)
        self.svc.spawn = spawn
        return self.svc.build_phase(j, os.path.join(self.S, "logs", j["id"] + ".log"), self.T, True)


class ACardPhaseThatBuildsNothingIsNoUse(Tree):
    def test_another_card_jobs_card_phase_never_voids_a_waiting_job(self):
        for kind, want in (("card", None), ("test", VOID)):   # (control: a check's card phase - its `spec.sh test` builds first)
            self.svc.uses.clear()
            y, x = self.card(1, kind), self.card(2)
            self.grant(y, "build")                 # (Y built first, then waits for the card)
            self.grant(x, "build")                 # (X built; X waits)
            self.grant(y, "card")                  # (Y's card phase runs)
            self.assertEqual(self.card_grant(x), want, kind)


class ABuildBetweenAJobsPhasesStillVoidsIt(Tree):
    def test_a_build_that_changed_the_tree_voids_the_waiting_job(self):
        self.write_stamp(stamp())
        x, y = self.card(1), self.card(2)
        self.grant(x, "build")
        self.assertIsNone(self.build_phase(x)[0])
        self.grant(y, "build")
        self.assertIsNone(self.build_phase(y, after=stamp(content="beef01"))[0])   # (an edit built: the content moved)
        self.assertEqual(self.card_grant(x), VOID)
        self.assertIsNone(self.card_grant(y))                                     # (Y runs on its own build)


class AnEqualStateIsWithdrawn(Tree):
    def test_two_card_jobs_on_one_tree_both_get_verdicts(self):
        # (the runners' order: X built, Y built - a no-op at the same state, its pass adding a target - X's card, Y's card)
        self.write_stamp(stamp())
        x, y = self.card(1), self.card(2)
        self.grant(x, "build")
        self.assertIsNone(self.build_phase(x)[0])
        self.grant(y, "build")
        self.assertIsNone(self.build_phase(y, after=stamp(targets="Jahshaka,all,jahlab"))[0])
        self.assertIsNone(self.card_grant(x))
        self.assertIsNone(self.card_grant(y))
        self.assertEqual(self.svc.uses[os.path.normpath(self.T)], 0)


class AnUnknownStampCounts(Tree):
    def test_content_unknown_or_any_state_not_known_and_equal_counts(self):
        known = jobs.stamp_of(stamp())
        self.assertTrue(jobs.build_changed_nothing(known, jobs.stamp_of(stamp(targets="Jahshaka,all,jahlab"))))   # (control)
        for before, after in ((stamp(content="?"), stamp(content="?")), (stamp(content="?"), stamp()), (stamp(), stamp(content="?")),
                              (stamp(stale="?"), stamp(stale="?")), (stamp(), stamp(stale="1")), (None, stamp()),
                              (stamp(studio="unknown"), stamp(studio="unknown")), (stamp(), stamp(targets="all")),
                              (stamp(targets=""), stamp(targets=""))):
            self.assertFalse(jobs.build_changed_nothing(jobs.stamp_of(before), jobs.stamp_of(after)), (before, after))
        self.write_stamp(stamp(content="?"))   # (the service: built_from.py did not answer - X voided by Y's build)
        x, y = self.card(1), self.card(2)
        self.grant(x, "build")
        self.assertIsNone(self.build_phase(x)[0])
        self.grant(y, "build")
        self.assertIsNone(self.build_phase(y)[0])
        self.assertEqual(self.card_grant(x), VOID)


class AFailedBuildAtAnEqualStampCounts(Tree):
    def test_a_failed_build_is_a_use_whatever_its_stamp_says(self):
        # (the reader's old hole, FINAL-READ-b3e653860: a FAILED build relinked part of the tree and left the stamp as it was)
        self.write_stamp(stamp())
        x, y = self.card(1), self.card(2)
        self.grant(x, "build")
        self.assertIsNone(self.build_phase(x)[0])
        self.grant(y, "build")
        with mock.patch("builddigest.first_error", return_value="toy: error"):
            self.assertEqual(self.build_phase(y, rc=1)[0], "RED")
        self.assertEqual(self.card_grant(x), VOID)


class ALandStepIsAUseOfTheTrunk(Tree):
    def test_a_land_step_that_takes_a_worker_counts_its_dry_run_does_not(self):
        x = self.card(1)
        self.grant(x, "build")
        self.assertIsNone(self.build_phase(x)[0])   # (no stamp: X's build stands as a use)
        land = dict(jobs.new_job("L", "land", "/w/lane", TIPS, [], "toy", "at"), ptree=self.T, trunk_step="land")
        self.grant(land, "land")                      # (its start, the dry-run: no worker, no use)
        self.assertIsNone(self.card_grant(dict(x)))
        self.grant(land, "build", "land")             # (its `land` step: the trunk moved and built)
        self.assertEqual(self.card_grant(x), VOID)


class TheWarmStepHoldsTheTrunk(unittest.TestCase):
    """(1) THE LAND JOB's WARM-UP NEVER RUNS UNDER A JOB IN THE TRUNK TREE (its grant asks with the trunk named: test_upg3's
    test_a_land_job_holds_the_trunk_tree_in_its_trunk_steps; jobs.pick waits for the job there: test_upg4), AND ITS EXIT IS
    SAID (the toolsmith's patrol 2026-12-08 11:23, D3/D5: 12 of 14 landings that re-keyed the warm-up exited 127, spikes/peers/toolsmith/evidence/warm-127.txt,
    and every result read a bare PASS)"""
    P = "/w/photon-2"

    def land(self, **kw):
        return dict(jobs.new_job("L", "land", "/w/lane", TIPS, [], "toy", "at"), ptree=self.P, **kw)

    def test_the_warm_up_is_no_use_of_the_trunk_tree(self):
        # (it boots the built app into the box's store: it neither moves nor builds the tree - a card job waiting there runs)
        self.assertFalse(jobs.changes_tree(self.land(holds=["build", "land"], trunk_step="warm")))
        self.assertTrue(jobs.changes_tree(self.land(holds=["build", "land"], trunk_step="land")))   # (control: the land step)

    def test_a_warm_up_that_exits_non_zero_is_said_and_the_landing_stays_pass(self):
        def out(warm):
            rec = {"warm": warm} if warm is not None else {}
            return {"parent": "PHOTON-7", "tip": "d" * 40, "landing": {"door": None, "record": rec}}
        landed = "LANDED on PHOTON-7 at dddddddddddd"
        self.assertEqual(jobs.land_turn("warm", 0, out({"exit": 127, "log": "/q/logs/109/6-warm.out"})),
                         ("PASS", [landed, "warm-up: exit 127 - the box's store may not hold the trunk's key (its log: "
                                   "/q/logs/109/6-warm.out)"], "landed"))
        for warm in ({"exit": 0, "log": "/q/6-warm.out"}, None):     # (control: a warm-up that passed, or none owed)
            self.assertEqual(jobs.land_turn("warm", 0, out(warm)), ("PASS", [landed], "landed"))


class ALandingIsNotStarvedByShortCardJobsBuilds(unittest.TestCase):
    """THE LANDING's RANK (SERVER-UPG-6, the lead 2026-12-08): land job 20261208T113437.258548Z-3345987 (gt1-s9a) read "waits:
    the build worker" from 11:34 past 14:37 - every short card job's BUILD phase ranked 1, ahead of its step's 2. A short card job
    keeps its rank for its CARD phase only; its build phase is an ordinary build, behind a land job's step."""

    def short(self, n, **kw):
        return dict(jobs.new_job(jobs.job_id(f"20261208T1100{n:02d}.000000Z", 700000 + n), "card", f"/w/runner-{n}", TIPS,
                                 ["--short", "90", "--", "python3", "x.py"], "toy", "at"), **kw)

    def test_a_stream_of_short_card_jobs_keeps_a_land_step_waiting_one_build_phase_at_most(self):
        land = dict(jobs.new_job(jobs.job_id("20261208T113437.000000Z", 800000), "land", "/w/gt1-s9a", TIPS, [], "toy", "at"),
                    holds=["land"], want="build")                          # (its step asks the build worker)
        stream = [self.short(n) for n in range(1, 6)]                      # (submitted BEFORE it: earlier ids)
        building = self.short(0, holds=["build"])                          # (one short card job's build phase runs)
        grants, waits = jobs.pick(stream, [land, building], None)
        self.assertEqual((grants, waits[land["id"]]), ([], "waits: the build worker"))
        grants, waits = jobs.pick(stream, [land], None)                    # (that build phase ended: the landing's step next)
        self.assertEqual([g["id"] for g in grants], [land["id"]])
        self.assertTrue(all(waits[s["id"]] == "waits: the build worker" for s in stream))

    def test_a_short_card_jobs_card_phase_still_goes_first(self):
        # (control: on the card worker the short job keeps its turn - beside a card user, or before a landing's check)
        check = dict(jobs.new_job(jobs.job_id("20261208T113437.000000Z", 800000), "land", "/w/gt1-s9a", TIPS, [], "toy", "at"),
                     holds=["land"], want="card")
        s = self.short(9, holds=[], want="card")
        grants, waits = jobs.pick([], [check, s], None)
        self.assertEqual([g["id"] for g in grants], [s["id"]])
        self.assertEqual(waits[check["id"]], "waits: the card worker")


class ACardJobWarmsOnlyWhatItsRowsNeed(Tree):
    """SERVER-UPG-7 (b): job 20261208T123216.523701Z-3945749 - one row, `ctest -R ^gi[.]card_edge_furnace$` - booted "36 of 36"
    cold rows' caches in its build phase ("uncapped ... 1093 s from now") on the build worker: jobs.warm_cmd ran
    warm-app-cache.sh <build> with no narrowing for every job. A card job asks the tree's row_boots.py --warm-only for ITS
    command's rows (the law rig.sh run asks); a check still warms every boot."""

    def warmed(self, j):
        ran = []

        class Child:
            def wait(self):
                return 0
        self.svc.spawn = lambda job, cmd, log, cwd, out=None: ran.append(cmd) or Child()
        with mock.patch.object(jobs, "rows_listing", return_value=None):
            self.assertIsNone(self.svc.build_phase(j, os.path.join(self.S, "logs", "w.log"), self.T, True)[0])
        return [c for c in ran if "warm-app-cache.sh" in " ".join(c) or "row_boots.py" in " ".join(c)]

    def test_a_card_jobs_warm_up_is_its_rows_own(self):
        bd = os.path.join(self.T, "build-linux")
        j = dict(self.card(1), args=["--short", "60", "--", "ctest", "-R", "^gi[.]card_edge_furnace$"])
        [cmd] = self.warmed(j)
        self.assertEqual(cmd[-10:], ["python3", "-I", os.path.join(self.T, "scripts", "row_boots.py"),
                                                       "--warm-only", "--", "ctest", "--test-dir", bd, "-R",
                                                       "^gi[.]card_edge_furnace$"])
        # (control: a check warms the four shared boots and NO cold-on - TEST-COST-1 E1: its own call primes the cold rows its
        # rows reach; landing 125's build-phase warm-up primed 37 for none following. red before: no --only, every cold row)
        [cmd] = self.warmed(self.card(2, "test"))
        self.assertEqual(cmd[-4:], [os.path.join(self.T, "scripts", "warm-app-cache.sh"), bd,
                                    "--only", "app-off,app-on,engine-off,engine-on"])


if __name__ == "__main__":
    unittest.main()
