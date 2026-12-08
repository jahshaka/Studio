"""BUILD-SERVER-1 STAGE 3's PURE DECISIONS (lib/jobs.py): the hold split by phase, the slice scheduler, the full job's plan and
verdict, the build worker's steps, the card job's verdict, a RED's fixer first, the install's restart - fed inputs only (no box,
no card, no tree, no clock). Run: python3 -I -m unittest discover -s buildserver/tests/unit -v"""
import os
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "lib"))
import jobs  # noqa: E402

TIPS = {"studio": "a" * 40, "irisgl": "b" * 40, "fork": "c" * 40}
OWNER = "the owner's instance, pid 4242 (queue/owner.pid), is alive"


def job(n, kind, args=(), tree=None):   # (each toy job a lane of its own: its own tree - one job a tree, SERVER-UPG-2)
    return jobs.new_job(jobs.job_id(f"20261207T1200{n:02d}.000000Z", 100 + n), kind, tree or f"/t/{n}", TIPS, list(args), "toy", "at")


def running(j, holds=None, want=None):
    """a running job as the service feeds it: the workers it holds now, the worker it asks next"""
    r = dict(j, holds=list(holds or []))
    return dict(r, want=want) if want else r


def ids(grants):
    return [g["id"] for g in grants]


NAMES = """## gi: 3 row(s)
gi.a  to run
gi.b  served
gi.c  to run
## atom: 2 row(s)
atom.x  served
atom.y  served
## tooling: 1 row(s)
tooling.z  to run
## the code rows that need the WHOLE build: 1
tooling.z  (declared `all`: it reads the whole default build)
"""


class SliceScheduler(unittest.TestCase):   # (acceptance: 3, + the window.landing_first law)
    def test_a_short_job_between_two_slices(self):
        full = running(job(1, "full"), want="card")             # a full job between two slices: its card worker given up
        short = running(job(2, "card", ["--short", "30", "--", "ctest", "-R", "^a$"]), want="card")   # (its rows' build done)
        grants, waits = jobs.pick([], [full, short], None)
        self.assertEqual(ids(grants), [short["id"]])           # the short goes before the full job's next slice
        self.assertEqual(grants[0]["holds"], ["card", "short"])
        self.assertEqual(waits[full["id"]], "waits: the card worker")
        grants, _ = jobs.pick([], [full], None)                # (control: none waiting - the next slice at once)
        self.assertEqual((ids(grants), grants[0]["holds"]), ([full["id"]], ["card"]))

    def test_two_short_jobs_in_arrival_order(self):
        full = running(job(1, "full"), want="card")
        # (their builds done: every card job builds its tree first - SERVER-UPG-3 (2))
        s1, s2 = (running(job(2, "card", ["--short", "20", "--", "a"]), want="card"),
                  running(job(3, "card", ["--short", "20", "--", "b"]), want="card"))
        grants, waits = jobs.pick([], [full, s2, s1], None)    # (fed out of order: the id is the arrival)
        self.assertEqual(ids(grants), [s1["id"]])
        self.assertEqual(waits[s2["id"]], "waits: a short card job runs")
        grants, waits = jobs.pick([], [full, s2], None)        # s1 done: s2 before the slice again
        self.assertEqual(ids(grants), [s2["id"]])
        self.assertIn(full["id"], waits)

    def test_none_inside_a_slice(self):
        full = running(job(1, "full"), holds=["card"])         # a slice runs
        short = running(job(2, "card", ["--short", "30", "--", "ctest"]), want="card")   # (its rows' build done)
        grants, waits = jobs.pick([], [full, short], None)
        self.assertEqual(grants, [])
        self.assertEqual(waits[short["id"]], "waits: the card worker (a slice of the full job: its end)")
        check = running(job(3, "test"), holds=["card"])        # (control: beside a check, which is no slice, it starts -
        grants, _ = jobs.pick([], [check, short], None)        #  the lock grants it at the check's next release)
        self.assertEqual((ids(grants), grants[0]["holds"]), ([short["id"]], ["short"]))

    def test_the_full_job_yields_to_a_landing_between_slices(self):
        # (the window's window.landing_first, carried by FINAL-READ-983643a80: a landing goes before the full job's next slice)
        full = running(job(1, "full"), want="card")
        land = running(job(2, "land"), holds=["land"], want="card")   # a land job at its check asks the card
        grants, waits = jobs.pick([], [full, land], None)
        self.assertEqual((ids(grants), grants[0]["holds"]), ([land["id"]], ["card"]))
        self.assertEqual(waits[full["id"]], "waits: the card worker")
        check = job(3, "test", tree="/other")                         # (a check's card phase, the same: before the slice)
        grants, _ = jobs.pick([], [full, running(check, want="card")], None)
        self.assertEqual(ids(grants), [check["id"]])

class FullPlan(unittest.TestCase):   # (acceptance: 2; the full job at a stage's close)
    def test_the_plan_from_a_fed_inventory(self):
        plan = jobs.full_plan(jobs.inventory_of(NAMES))
        self.assertEqual(plan, [("rows gi", ["--inventory", "--no-solo", "--subsystem", "gi"]),
                                ("rows tooling", ["--inventory", "--no-solo", "--subsystem", "tooling"]),
                                ("never selected (measure, long)", ["--inventory", "--measure", "--no-solo"]),
                                ("six", ["--six"])])

    def test_a_served_subsystem_is_no_slice_and_the_whole_build_section_is_none(self):
        inv = jobs.inventory_of(NAMES)
        self.assertEqual(list(inv), ["gi", "atom", "tooling"])   # (the whole-build section is not a subsystem)
        self.assertEqual(inv["gi"], {"run": ["gi.a", "gi.c"], "served": ["gi.b"]})
        self.assertEqual(inv["atom"], {"run": [], "served": ["atom.x", "atom.y"]})
        self.assertEqual(inv["tooling"]["run"], ["tooling.z"])
        self.assertNotIn("rows atom", [n for n, _ in jobs.full_plan(inv)])


class Owner(unittest.TestCase):   # (acceptance: 1)
    def test_the_owner_defers_full_and_card(self):
        full, card, build = job(1, "full"), job(2, "card", ["--", "ctest"]), job(3, "build", tree="/other")
        short = job(4, "card", ["--short", "10", "--", "ctest"])
        grants, waits = jobs.pick([full, card, short, build], [], OWNER)
        self.assertEqual(ids(grants), [build["id"]])            # (a build of another tree runs during his session)
        for j in (full, card, short):
            self.assertEqual(waits[j["id"]], f"waits: {OWNER}")
        between = running(job(5, "full"), want="card")          # a full job between slices: its next slice waits too
        grants, waits = jobs.pick([], [between], OWNER)
        self.assertEqual((grants, waits[between["id"]]), ([], f"waits: {OWNER}"))
        grants, waits = jobs.pick([full, card], [], None)       # (control: he is gone - the ctest card job starts with its rows'
        self.assertEqual({g["id"]: g["holds"] for g in grants}, {card["id"]: ["build"]})   # build (the full job ranks last), the
        self.assertEqual(waits[full["id"]], "waits: the build worker")                       # full job's build waits for it)


class BuildWorker(unittest.TestCase):   # (acceptance: 2)
    def walk(self, rcs, card_follows):
        step, ran, head = "build", [], None
        while step:
            ran.append(step)
            step, head = jobs.build_turn(step, rcs.get(step, 0), card_follows)
            if head:
                break
        return ran, head

    def test_build_then_warm_then_index(self):
        self.assertEqual(self.walk({}, True), (["build", "warm", "index"], None))
        self.assertEqual(self.walk({}, False), (["build", "index"], None))   # no card row follows: NO warm-up (the audit's Q3)
        self.assertEqual(self.walk({"warm": 75}, True), (["build", "warm", "index"], None))   # (a failed warm-up: said, on)

    def test_a_failed_build_skips_both(self):
        self.assertEqual(self.walk({"build": 1}, True), (["build"], "RED"))
        self.assertEqual(self.walk({"build": 2}, True), (["build"], "NO VERDICT: the build exit 2"))


class SplitTheHold(unittest.TestCase):
    def test_a_check_holds_the_build_only_for_its_build(self):
        check = job(1, "test")
        self.assertEqual(jobs.phases(check), ["build", "card"])
        self.assertEqual(jobs.phases(job(2, "test", ["--code"])), ["build"])
        rows = running(check, holds=["card"])                   # the check's rows run: its build worker is free
        b = job(3, "build", tree="/other")
        grants, _ = jobs.pick([b], [rows], None)
        self.assertEqual(ids(grants), [b["id"]])
        asks = running(check, want="card")                      # (its build done, it asks the card a later six holds)
        six = running(job(4, "six", tree="/other"), holds=["card"])
        grants, waits = jobs.pick([], [asks, six], None)
        self.assertEqual((grants, waits[check["id"]]), ([], "waits: the card worker"))
        building = running(check, holds=["build"])              # (control: during its build the build worker is its)
        grants, waits = jobs.pick([b], [building], None)
        self.assertEqual((grants, waits[b["id"]]), ([], "waits: the build worker"))

    def test_a_land_job_holds_the_landing_and_each_step_its_worker(self):
        a, b = job(1, "land"), job(2, "land")
        grants, _ = jobs.pick([a], [], None)
        self.assertEqual(grants[0]["holds"], ["land"])          # (its dry-run needs no worker)
        checking = running(a, holds=["land", "card"])
        code = job(3, "test", ["--code"], tree="/other")
        grants, waits = jobs.pick([b, code], [checking], None)
        self.assertEqual(ids(grants), [code["id"]])             # its check holds the card: a build runs beside it
        self.assertEqual(waits[b["id"]], "waits: the land worker")   # never two landings
        self.assertEqual(jobs.LAND_WORKER, {"rebase": "build", "trunk-six": "card", "code-whole": "build", "check": "card", "land": "build",
                                            "warm": "build"})


class FixerFirst(unittest.TestCase):
    def test_a_reds_fixer_first(self):
        a, fix = job(1, "build"), job(2, "test", ["--fixes", "gi.walk_area", "--code"], tree="/fix")
        self.assertEqual((fix["fixes"], fix["args"]), ("gi.walk_area", ["--code"]))   # (spec.sh test never sees --fixes)
        grants, waits = jobs.pick([a, fix], [], None)
        self.assertEqual(ids(grants), [fix["id"]])              # the later fixer first on the build worker
        self.assertEqual(waits[a["id"]], "waits: the build worker")
        other = job(3, "test", ["--code"], tree="/fix")         # (control: no --fixes - first come, first served)
        grants, _ = jobs.pick([a, other], [], None)
        self.assertEqual(ids(grants), [a["id"]])
        self.assertEqual(jobs.retry_job(fix, "20261207T130000.000000Z-9", TIPS, "lead", "later")["fixes"], "gi.walk_area")
        with self.assertRaises(ValueError):
            job(4, "test", ["--fixes"])


class CardJob(unittest.TestCase):
    def test_a_ctest_timeout_is_no_verdict(self):   # (parked in S1: spikes/build-server-1/parked-card-kind/)
        head, body = jobs.card_verdict(8, [("a.row", "fail", "Timeout"), ("b.row", "run", "")], True)
        self.assertEqual(head, "NO VERDICT: a TIMEOUT is no verdict (CODING_RULES section 5)")
        self.assertEqual(body, ["a.row: no verdict - TIMEOUT"])
        head, body = jobs.card_verdict(8, [("a.row", "fail", "Timeout"), ("c.row", "fail", "Failed")], True)
        self.assertEqual((head, body[0]), ("RED", "c.row: FAILED - Failed"))   # (a FAILED row beside it: RED)
        self.assertEqual(jobs.card_verdict(8, None, True)[0], "NO VERDICT: ctest exit 8 and no junit result")
        self.assertEqual(jobs.card_verdict(75, None, True)[0][:10], "NO VERDICT")
        self.assertEqual(jobs.card_verdict(1, None, False), ("RED", ["the command exit 1"]))

    def test_the_card_command_passes_no_class_and_its_junit(self):
        j = job(1, "card", ["--short", "40", "--", "ctest", "--test-dir", "build-linux", "-R", "^a$"])
        cmd = jobs.card_cmd("/t", j, "/t/build-linux")   # (its own --test-dir: kept as given)
        self.assertEqual(cmd, ["/t/scripts/rig.sh", "run", f"job-{j['id']}", "--", "ctest", "--test-dir", "build-linux", "-R", "^a$"])
        self.assertEqual(jobs.junit_of(cmd, "/spool/j.junit.xml", "/t"), "/spool/j.junit.xml")   # (the service adds it)
        self.assertEqual(jobs.junit_of(cmd + ["--output-junit", "r.xml"], "/x", "/t"), "/t/build-linux/r.xml")   # (ctest writes it in its test dir)
        self.assertIsNone(jobs.junit_of(["/t/scripts/rig.sh", "run", "x", "--", "true"], "/x", "/t"))
        for bad in (["--short", "91", "--", "x"], ["--short", "5"], []):
            with self.assertRaises(ValueError):
                job(2, "card", bad)


class FullVerdict(unittest.TestCase):
    def test_the_full_job_judged_by_its_slices(self):
        red = jobs.full_verdict([("rows gi", "RED", ["gi.a"]), ("rows atom", "NO VERDICT: spec.sh test exit 75", []),
                                 ("six", "PASS", [])])
        self.assertEqual(red, ("RED", ["gi.a: red (slice rows gi)", "slice rows atom: NO VERDICT: spec.sh test exit 75"]))
        nv = jobs.full_verdict([("rows gi", "PASS", []), ("six", "NO VERDICT: the check is VOID (x)", [])])
        self.assertEqual(nv[0], "NO VERDICT: 1 slice(s) of 2 had no verdict")
        self.assertEqual(jobs.full_verdict([("rows gi", "PASS", []), ("six", "PASS", [])]), ("PASS", ["2 slice(s) green"]))
        with self.assertRaises(ValueError):
            job(1, "full", ["--code"])


class Install(unittest.TestCase):
    def test_install_restarts_a_running_service(self):
        cmds = jobs.install_cmds("jah-build")
        self.assertIn(["systemctl", "--user", "restart", "jah-build"], cmds)   # (S3's AND: `enable --now` left the old code running)
        self.assertNotIn(["systemctl", "--user", "enable", "--now", "jah-build"], cmds)
        self.assertLess(cmds.index(["systemctl", "--user", "daemon-reload"]), cmds.index(["systemctl", "--user", "restart", "jah-build"]))
        self.assertFalse([c for c in cmds if "linger" in " ".join(c)])   # (linger is the owner's switch, never thrown: RULINGS 19)

    def test_the_written_unit_restarts_on_failure(self):
        # RULINGS 19 (the door open for running unattended): the unit file `job.sh install` writes - the repo's template through
        # unit_text, fed paths - restarts the service after a crash (its state is the spool's: the next start re-queues), and a
        # stop's TERM is never cut (KillMode=process, no stop timeout)
        tpl = open(os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "systemd",
                                "jah-build.service")).read()
        text = jobs.unit_text(tpl, "/mnt/work/Developer/jahshaka/buildserver", "/home/toy/Developer", "/mnt/work/Developer")
        service = text.split("[Service]", 1)[1].split("\n[", 1)[0].splitlines()
        for want in ("Restart=on-failure", "KillMode=process", "TimeoutStopSec=infinity",
                     "ExecStart=/usr/bin/python3 -I -B /home/toy/Developer/jahshaka/buildserver/lib/jobd.py serve"):
            self.assertIn(want, service)
        self.assertNotIn("@SERVER@", text)


if __name__ == "__main__":
    unittest.main()
