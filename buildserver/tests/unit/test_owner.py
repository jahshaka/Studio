"""THE OWNER's TREE IS NEVER REBUILT UNDER HIM (CLAUDE.md THE PROTECTIONS; the lead's rulings 2026-12-22 on S3 and S4 of the tool faults):
a new job that would build in the tree his instance runs from is REFUSED, a land job past its check WAITS at its `land` and `warm`
steps until he has closed it, and his closing it wakes the scheduler. His instance here is a record in a scratch local root and a
fake /proc (JAH_PROC_ROOT): no display, no app, no process of the box. Run: python3 -I -B -m unittest discover -s
buildserver/tests/unit"""
import contextlib
import io
import os
import select
import shutil
import subprocess
import sys
import tempfile
import threading
import unittest
from unittest import mock

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import test_price_step as tps  # noqa: E402   (it sets the toy local root first)
import jobd  # noqa: E402
import jobs  # noqa: E402
import owner  # noqa: E402

TIPS = {"studio": "s" * 40}
HIS, OTHER = "/w/his", "/w/other"


def job(n, kind, args=(), tree=HIS):
    return jobs.new_job(jobs.job_id(f"20261222T1200{n:02d}.000000Z", 100 + n), kind, tree, TIPS, list(args), "toy", "at")


class Box(unittest.TestCase):
    """a scratch /proc and the owner's record in the toy local root"""
    def setUp(self):
        self.T = tempfile.mkdtemp(prefix="owner-")
        self.addCleanup(shutil.rmtree, self.T, True)
        self.proc = os.path.join(self.T, "proc")
        os.makedirs(self.proc)
        self.pid_file = jobd.local.path("queue", "owner.pid", lead=jobd.LEAD)
        os.makedirs(os.path.dirname(self.pid_file), exist_ok=True)
        self.addCleanup(lambda: os.path.exists(self.pid_file) and os.remove(self.pid_file))
        env = mock.patch.dict(os.environ, {"JAH_PROC_ROOT": self.proc})
        env.start()
        self.addCleanup(env.stop)

    def process(self, pid, exe, start="77", comm="jahlab", display=":90"):
        d = os.path.join(self.proc, str(pid))
        os.makedirs(d)
        for name, text in (("stat", f"{pid} ({comm}) S " + " ".join(["0"] * 18) + f" {start} 0 0\n"), ("comm", comm + "\n"),
                           ("environ", f"HOME=/h\0DISPLAY={display}\0")):
            with open(os.path.join(d, name), "w") as f:
                f.write(text)
        os.symlink(exe, os.path.join(d, "exe"))

    def record(self, text):
        with open(self.pid_file, "w") as f:
            f.write(text)

    def lives(self, tree=HIS):
        self.process(4242, tree + "/build-linux/bin/Jahshaka")
        self.record("4242 77\n")

    def closed(self):
        shutil.rmtree(os.path.join(self.proc, "4242"))


class TheReader(Box):
    def test_his_recorded_instance_and_the_tree_it_runs_from(self):
        self.lives()
        self.assertEqual(owner.owner_running(self.pid_file),
                         ("the owner's instance, pid 4242 (queue/owner.pid), is alive", 4242, {HIS}))

    def test_an_app_on_his_display_with_no_record_and_a_binary_replaced_since(self):
        self.process(51, "/w/a/build-linux/bin/Jahshaka (deleted)", comm="Jahshaka", display=":0")
        self.process(52, "/w/b/build-linux/bin/Jahshaka", comm="Jahshaka", display=":90")   # (a rig's: not his)
        self.assertEqual(owner.owner_running(self.pid_file), ("a process named Jahshaka (pid 51) runs on DISPLAY=:0", 51, {"/w/a"}))

    def test_a_recorded_wrapper_never_hides_the_app_and_its_tree(self):
        self.process(4242, "/usr/bin/bash", comm="bash")
        self.process(51, "/w/a/build-linux/bin/Jahshaka", comm="Jahshaka", display=":0")
        self.record("4242 77\n")
        self.assertEqual(owner.owner_running(self.pid_file)[1:], (4242, {"/w/a"}))

    def test_a_record_whose_process_is_gone_is_removed(self):
        self.record("4242 77\n")
        self.assertIsNone(owner.owner_running(self.pid_file))
        self.assertFalse(os.path.exists(self.pid_file))
        self.process(4242, "/usr/bin/sleep", start="99", comm="sleep")   # (its number reused by a stranger)
        self.record("4242 77\n")
        self.assertIsNone(owner.owner_running(self.pid_file))
        self.assertFalse(os.path.exists(self.pid_file))

    def test_the_tree_the_kernel_spells_through_the_links_target_is_the_jobs_tree(self):
        # /proc/<pid>/exe names the link's target (/mnt/work/Developer/...), a job ~/Developer/...: one tree
        os.makedirs(os.path.join(self.T, "disk"))
        os.symlink(os.path.join(self.T, "disk"), os.path.join(self.T, "Developer"))
        with mock.patch.dict(os.environ, {"HOME": self.T}):
            self.lives(os.path.join(os.path.realpath(self.T), "disk", "lane"))
            why, _, trees = jobd.owner_running()
        self.assertEqual(trees, {os.path.join(self.T, "Developer", "lane")})
        self.assertTrue(jobs.owner_refusal(job(1, "build", tree=os.path.join(self.T, "Developer", "lane")), why, trees))

    def test_a_bare_pid_is_no_record(self):
        self.process(4242, "/usr/bin/sleep", comm="sleep")
        self.record("4242\n")
        self.assertIsNone(owner.owner_running(self.pid_file))


class TheService(Box):
    def setUp(self):
        super().setUp()
        self.S = tempfile.mkdtemp(prefix="owner-spool-")
        self.addCleanup(shutil.rmtree, self.S, True)
        jobd.ensure(self.S)
        self.svc = jobd.Service(self.S)
        self.addCleanup(os.close, self.svc.r)
        self.addCleanup(os.close, self.svc.w)
        self.watched, self.started = [], []
        self.svc.watch_owner = self.watched.append
        self.svc.run = lambda j: None

    def submit(self, *js):
        for j in js:
            jobd.write_atomic(self.S, "pending", j["id"] + ".json", jobd.json.dumps(j))

    def schedule(self):
        with mock.patch.object(jobd, "trunk_hold", return_value={}):
            self.svc.schedule()

    def head(self, j):
        with open(os.path.join(self.S, "done", j["id"] + ".result")) as f:
            return f.readline().rstrip("\n")

    def test_a_new_build_in_his_tree_is_refused_with_the_reason(self):
        self.lives()
        his = [job(1, "build"), job(2, "test", ["--code"]), job(3, "build", ["--fork"]), job(4, "test", ["--list"])]
        card, other = job(5, "card", ["--", "ctest", "-R", "x"]), job(6, "build", tree=OTHER)
        self.submit(*his, card, other)
        self.schedule()
        for j in his:
            self.assertEqual(self.head(j), "REFUSED: the owner's instance, pid 4242 (queue/owner.pid), is alive and runs from this "
                             "tree - it is never rebuilt under him: submit again when he has closed it")
            self.assertEqual(jobd.where(self.S, j["id"]), "done")
        self.assertEqual(jobd.where(self.S, card["id"]), "pending")     # (a card job waits for him, and builds nothing before)
        self.assertEqual(sorted(self.svc.running), [other["id"]])       # (another tree's build runs beside him)
        self.assertEqual(self.watched, [4242])
        # control: he has closed it - the same build is granted
        self.svc.running.clear()
        jobd.relocate(self.S, card["id"], "pending", "cancel")
        self.closed()
        again = job(7, "build")
        self.submit(again)
        self.schedule()
        self.assertIn(again["id"], self.svc.running)

    def test_a_land_job_past_its_check_waits_at_land_and_at_warm_until_he_has_closed_it(self):
        for step in ("land", "warm"):
            self.lives()
            j = dict(job(8, "land", tree="/w/lane"), holds=["land"], ptree=HIS, trunk_step=step)
            self.svc.running = {j["id"]: j}
            got = []
            t = threading.Thread(target=lambda: got.append(self.svc.take(j, "build")))
            t.start()
            with self.svc.cv:
                while j.get("want") != "build":
                    self.svc.cv.wait(0.05)
            self.schedule()
            self.assertEqual((j.get("want"), j["holds"], got), ("build", ["land"], []), step)
            self.assertIn("runs from the tree this step works in", self.svc.waits[j["id"]])
            self.closed()
            self.schedule()
            t.join(10)
            self.assertEqual((got, j["holds"]), ([True], ["build", "land"]), step)

    def test_a_landing_that_does_not_touch_his_tree_yet_goes_on(self):
        why, _, trees = "why", 1, {HIS}
        lane = dict(job(8, "land", tree="/w/lane"), holds=["land"], want="build", ptree=HIS)   # (its rebase or --code --whole)
        grants, _ = jobs.pick([], [lane], why, None, trees)
        self.assertEqual([g["id"] for g in grants], [lane["id"]])
        own = dict(lane, tree=HIS, ptree="/w/trunk")   # (he runs from the lane's tree: any build step there waits)
        self.assertEqual(jobs.pick([], [own], why, None, trees)[0], [])

    def test_the_end_of_his_instance_wakes_the_scheduler(self):
        del self.svc.watch_owner   # (the service's own)
        p = subprocess.Popen(["cat"], stdin=subprocess.PIPE)   # (a process of this test's, ended by its own end of file)
        self.svc.watch_owner(p.pid)
        self.assertEqual(select.select([self.svc.r], [], [], 0)[0], [])
        p.stdin.close()
        p.wait()
        self.assertEqual(select.select([self.svc.r], [], [], 60)[0], [self.svc.r])

    def test_his_instance_ended_and_not_yet_reaped_is_gone(self):
        # the pidfd wakes at the END, before the parent reaps: read "alive" there, no second wake ever came. A child of this test's
        # is the instance, the only process its /proc shows
        del self.svc.watch_owner
        p = subprocess.Popen(["cat"], stdin=subprocess.PIPE)
        self.addCleanup(p.wait)
        self.addCleanup(p.stdin.close)
        os.symlink(f"/proc/{p.pid}", os.path.join(self.proc, str(p.pid)))
        self.record(f"{p.pid} {jobd.start_of(p.pid)}\n")
        card = job(5, "card", ["--", "ctest", "-R", "x"])
        self.submit(card)
        self.schedule()
        self.assertEqual(jobd.where(self.S, card["id"]), "pending")
        p.stdin.close()
        self.assertEqual(select.select([self.svc.r], [], [], 60)[0], [self.svc.r])
        with open(f"/proc/{p.pid}/stat") as f:
            self.assertEqual(f.read().rsplit(") ", 1)[1][0], "Z")   # (control: ended, not reaped)
        self.schedule()
        self.assertIn(card["id"], self.svc.running)

    def status(self):
        out = io.StringIO()
        with mock.patch.object(jobd, "spool", return_value=self.S), contextlib.redirect_stdout(out):
            jobd.status([])
        return out.getvalue()

    def test_a_land_jobs_waits_for_him_are_on_record(self):
        at = "2026-12-22T19:0{}:00+01:00".format
        del self.svc.run   # (the service's own: it writes the result)
        self.svc.work = lambda j, log: ("PASS" if self.svc.take(j, "build") else "RED", ["landing 7: x"], False)
        j = job(8, "land", tree="/w/lane")
        self.lives()
        with mock.patch.object(jobd, "now_iso", side_effect=lambda: self.now), \
                mock.patch.object(jobd, "queue_sh", return_value="/none"):
            self.now = at(0)
            self.submit(j)
            self.schedule()
            self.now = at(1)
            again = jobd.Service(self.S)                       # (a restart while it waits keeps the start)
            self.addCleanup(os.close, again.r)
            self.addCleanup(os.close, again.w)
            self.assertEqual(again.owner_waits, {j["id"]: [[at(0), None]]})
            self.schedule()
            self.assertIn(f"pending: {j['id']} land  /w/lane - waits: the owner's instance, pid 4242 (queue/owner.pid), is alive "
                          f"(since {at(0)})\n", self.status())
            self.closed()
            self.now = at(2)
            real = self.svc.take

            def take(x, w):   # (past its check: its step works in his tree, and he has started the app again)
                self.lives()
                x.update(ptree=HIS, trunk_step="land")
                return real(x, w)
            self.svc.take = take
            self.schedule()
            with self.svc.cv:
                while self.svc.running[j["id"]].get("want") != "build":
                    self.svc.cv.wait(0.05)
            self.now = at(3)
            self.schedule()
            self.assertIn(f"is alive and runs from the tree this step works in (since {at(3)})\n", self.status())
            self.closed()
            self.now = at(5)
            self.schedule()
            with self.svc.cv:
                while j["id"] in self.svc.running:
                    self.svc.cv.wait(0.05)
        with open(os.path.join(self.S, "done", j["id"] + ".result")) as f:
            self.assertEqual(f.read().splitlines()[:4], [
                "PASS", f"waited for the owner's instance: {at(0)} to {at(2)}, 120 s",
                f"waited for the owner's instance: {at(3)} to {at(5)}, 120 s", "landing 7: x"])

    def test_a_restart_that_finds_a_landing_made_does_not_warm_under_him(self):
        it = {"seq": 7, "ptree": HIS, "trunk_before": "a" * 40, "lane_tip": "b" * 40}
        for lives, steps in ((True, ["end"]), (False, ["warm", "end"])):
            if lives:
                self.lives()
            else:
                self.closed()
            ran = []
            with mock.patch.object(jobd.jobs, "reconcile", return_value=("landed", "PASS")), \
                    mock.patch.object(jobd.subprocess, "run", side_effect=lambda cmd, **k: ran.append(cmd[2])):
                head, body = self.svc.reconcile(dict(job(9, "land", tree="/w/lane"), spec="LANE", intent=it))
            self.assertEqual((head, ran), ("PASS", steps))
            self.assertEqual(any("the warm-up did not run" in x for x in body), lives)


class TheStop(unittest.TestCase):
    def test_a_stop_at_the_warm_ups_turn_never_warms_under_him(self):
        check = {"rec": {"id": "c", "v": 2, "exit": 0, "ran": 1, "served": 0, "own": []}}
        turns = []

        def take(j, w):
            turns.append(j.get("trunk_step"))
            return j.get("trunk_step") != "warm"   # (the service stops while the landing waits for its warm-up's worker)
        for held, last in (("the warm-up did not run: he lives", "price-step"), (None, "warm")):
            with mock.patch.object(jobd.Service, "warm_held", return_value=held):
                L = tps.land(self, check, [], take=take)
            self.assertEqual((L["head"], L["state"], held in L["body"]), ("PASS", "landed", held is not None))
            self.assertEqual("warm" in L["steps"], held is None)
        self.assertIn("warm", turns)


if __name__ == "__main__":
    unittest.main()
