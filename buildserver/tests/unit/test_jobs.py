"""THE BUILD SERVER's PURE DECISIONS (BUILD-SERVER-1 stage 1, lib/jobs.py): fed inputs only - no box, no card, no tree, no clock.
Run: python3 -I -m unittest discover -s buildserver/tests/unit -v"""
import json
import os
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "lib"))
import jobs  # noqa: E402

TIPS = {"studio": "a" * 40, "irisgl": "b" * 40, "fork": "c" * 40}


def job(n, kind, args=()):   # (each toy job a lane of its own: its own tree - one job a tree, SERVER-UPG-2)
    return jobs.new_job(jobs.job_id(f"20261207T1200{n:02d}.000000Z", 100 + n), kind, f"/t/{n}", TIPS, list(args), "toy", "at")


class StateMachine(unittest.TestCase):
    def test_submit_pending_running_done(self):
        j = job(1, "test", ["--code"])
        s = "pending"
        s = jobs.move(s, "start")
        self.assertEqual(s, "running")
        self.assertEqual(jobs.move(s, "finish"), "done")
        with self.assertRaises(ValueError):
            jobs.move("done", "start")   # a done job never runs again
        with self.assertRaises(ValueError):
            jobs.move("pending", "finish")   # nothing finishes that did not run
        self.assertEqual(j["kind"], "test")

    def test_crash_requeues(self):
        self.assertEqual(jobs.recover(["20261207T120002.000000Z-7", "20261207T120001.000000Z-9"]),
                         [("20261207T120001.000000Z-9", "pending"), ("20261207T120002.000000Z-7", "pending")])

    def test_cancel_pending_only(self):
        self.assertIsNone(jobs.move("pending", "cancel"))
        with self.assertRaisesRegex(ValueError, "PENDING job only"):
            jobs.move("running", "cancel")
        with self.assertRaises(ValueError):
            jobs.move("done", "cancel")

    def test_moved_tree_is_no_verdict(self):
        self.assertIsNone(jobs.moved(TIPS, dict(TIPS)))
        got = jobs.moved(TIPS, dict(TIPS, irisgl="d" * 40))
        self.assertTrue(got.startswith("NO VERDICT: the tree moved (irisgl bbbbbbbbbbbb -> dddddddddddd)"), got)
        self.assertEqual(jobs.exit_of(jobs.result_text(got, [], "/l")), 3)


class ResultText(unittest.TestCase):
    def test_pass(self):
        rec = {"id": "2026-12-07T120000+0100-42", "exit": 0}
        head, words = jobs.test_verdict(0, rec)
        t = jobs.result_text(head, [f"call: {rec['id']}"] + words, "/spool/logs/x.log")
        self.assertEqual(t.splitlines(), ["PASS", "call: 2026-12-07T120000+0100-42", "log: /spool/logs/x.log"])
        self.assertEqual(jobs.exit_of(t), 0)

    def test_red_one_row(self):
        rec = {"id": "x-42", "exit": 1, "reds": ["gi.light_is_world"]}
        head, words = jobs.test_verdict(1, rec)
        self.assertEqual(head, "RED")
        log = ["1/2 Test #7: gi.light_is_world ......***Failed  3.10 sec", "boot ok", "gi.light_is_world: FAIL luma 0.41 > 0.40",
               "2/2 Test #8: gi.other .........   Passed    1.00 sec"]
        line = jobs.first_fail(log, "gi.light_is_world")
        t = jobs.result_text(head, words + [f"gi.light_is_world: {line} - /b/spec-logs/c/001-gi.log"], "/l")
        self.assertEqual(t.splitlines()[1], "gi.light_is_world: gi.light_is_world: FAIL luma 0.41 > 0.40 - /b/spec-logs/c/001-gi.log")
        self.assertEqual(jobs.exit_of(t), 1)

    def test_red_forty_rows_cut(self):
        body = [f"row.{i}: FAIL {i}" for i in range(40)]
        lines = jobs.result_text("RED", body, "/l").splitlines()
        self.assertEqual(len(lines), 30)
        self.assertEqual(len(lines) - 1, 29)
        self.assertEqual(lines[0], "RED")
        self.assertEqual(lines[27], "row.26: FAIL 26")
        self.assertEqual(lines[28], "... and 13 more line(s): the job's log")

    def test_no_verdict_from_exit_2_75_and_void(self):
        for rc in (2, 75):
            head, _ = jobs.test_verdict(rc, {"id": "x-1", "exit": rc, "reds": ["a.b"]})
            self.assertEqual(head, f"NO VERDICT: spec.sh test exit {rc}", rc)
        head, words = jobs.test_verdict(1, {"id": "x-1", "exit": 1, "reds": ["a.b"], "void": "the warm-up failed"})
        self.assertEqual(head, "NO VERDICT: the check is VOID (the warm-up failed)")
        self.assertEqual(jobs.test_verdict(0, None)[0], "NO VERDICT: spec.sh test exit 0 and no call record")
        self.assertEqual(jobs.test_verdict(1, {"id": "x-1", "exit": 1})[0],
                         "NO VERDICT: exit 1 and the call record names no red row and no failed build")
        self.assertEqual(jobs.exit_of(jobs.result_text(head, words, "/l")), 3)

    def test_red_from_the_record_build_failed(self):
        # a failed build is a RESULT of the call (spec.py build_failed -> the record's `build_failed`), never a log's digest
        head, words = jobs.test_verdict(1, {"id": "x-1", "exit": 1, "build_failed": True})
        self.assertEqual(head, "RED")
        self.assertEqual(jobs.exit_of(jobs.result_text(head, ["build: digest: /b/reach-build.digest.log: FAILED"], "/l")), 1)
        self.assertEqual(jobs.test_verdict(2, {"id": "x-1", "exit": 2, "build_failed": True})[0], "NO VERDICT: spec.sh test exit 2")

    def test_exit_1_with_neither_is_no_verdict(self):
        # the final read's reproduction: a check whose only fault is a row with no verdict (a cold TIMEOUT), its build CLEAN
        rec = {"id": "x-1", "exit": 1, "no_verdict": {"a.row": "TIMEOUT on an overloaded box"}}
        head, words = jobs.test_verdict(1, rec)
        self.assertTrue(head.startswith("NO VERDICT: exit 1"), head)
        self.assertEqual(words, ["a.row: no verdict - TIMEOUT on an overloaded box"])
        self.assertEqual(jobs.test_verdict(1, dict(rec, not_run={"b.row": ["a.row"]}))[0][:10], "NO VERDICT")

    def test_last_line_is_the_log(self):
        for body in ([], ["a"], [f"r{i}" for i in range(28)], [f"r{i}" for i in range(29)], [f"r{i}" for i in range(500)]):
            lines = jobs.result_text("RED", body, "/spool/logs/j.log").splitlines()
            self.assertLessEqual(len(lines), 30, len(body))
            self.assertEqual(lines[-1], "log: /spool/logs/j.log", len(body))
        with self.assertRaises(ValueError):
            jobs.result_text("GREEN", [], "/l")


class Scheduler(unittest.TestCase):
    def test_first_come_first_served(self):
        a, b, c = job(1, "test", ["--code"]), job(2, "build"), job(3, "six")
        starts, waits = jobs.pick([c, b, a], [], None)   # (fed out of order: the id is the arrival)
        self.assertEqual([j["id"] for j in starts], [a["id"]])
        self.assertEqual(set(waits), {b["id"], c["id"]})
        starts, waits = jobs.pick([b, c], [a], None)      # the build worker busy: both wait, in their order
        self.assertEqual(starts, [])
        self.assertEqual(waits[c["id"]], "waits: the build worker")
        starts, _ = jobs.pick([c], [], None)              # the build worker free: the six starts
        self.assertEqual([j["id"] for j in starts], [c["id"]])

    def test_no_card_work_while_owner_lives(self):
        owner = "the owner's instance, pid 4242 (queue/owner.pid), is alive"
        code, six, check = job(1, "test", ["--code"]), job(2, "six"), job(4, "test")
        starts, waits = jobs.pick([code, six, check], [], owner)
        self.assertEqual([j["id"] for j in starts], [code["id"]])
        for j in (six, check):
            self.assertEqual(waits[j["id"]], f"waits: {owner}")
        starts, _ = jobs.pick([six, check], [], None)
        self.assertEqual([j["id"] for j in starts], [six["id"]])

    def test_no_head_of_line_behind_the_owner(self):
        # a job that needs the card, waiting for the owner's instance, holds NO worker: a build and a --code test of other trees run
        owner = "the owner's instance, pid 4242 (queue/owner.pid), is alive"
        check, six = job(1, "test"), job(2, "six")
        build = jobs.new_job(jobs.job_id("20261207T120003.000000Z", 103), "build", "/other", TIPS, [], "toy", "at")
        starts, waits = jobs.pick([check, six, build], [], owner)
        self.assertEqual([j["id"] for j in starts], [build["id"]])
        self.assertEqual(waits[check["id"]], f"waits: {owner}")
        code = jobs.new_job(jobs.job_id("20261207T120004.000000Z", 104), "test", "/other", TIPS, ["--code"], "toy", "at")
        starts, _ = jobs.pick([check, code], [], owner)
        self.assertEqual([j["id"] for j in starts], [code["id"]])


class BuildTargets(unittest.TestCase):
    def test_a_list_that_names_no_target_is_refused(self):
        # (`build --targets ,` built the default in silence; its twin card_split refuses it: test_upg3)
        self.assertEqual(jobs.build_targets(["--targets", "a, ,b"]), ["a", "b"])
        self.assertEqual((jobs.build_targets([]), jobs.build_targets(["--fork"])), ([], None))
        for bad in (["--targets", ","], ["--targets", " , "], ["--targets", ""], ["--targets"], ["--targets", "-x"], ["a"]):
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                jobs.new_job("J", "build", "/t", TIPS, bad, "toy", "at")


class CallRecord(unittest.TestCase):
    def test_recycled_pid_never_matches_an_old_record(self):
        old = json.dumps({"id": "2026-12-07T120000+0100-42", "exit": 1, "reds": ["a.b"]})
        other = json.dumps({"id": "2026-12-07T130001+0100-142", "exit": 0})          # pid 142 is not pid 42
        since = "2026-12-07T130000+0100"                                           # the job spawned its call here
        self.assertIsNone(jobs.record_of([old, other], 42, since))                 # pid 42 recycled: the old call is not this one
        new = json.dumps({"id": "2026-12-07T130000+0100-42", "exit": 0})
        self.assertEqual(jobs.record_of([old, other, new, "not json"], 42, since)["exit"], 0)


class Gaps(unittest.TestCase):   # (RULINGS 17: the process audit's gaps G5 and G14, S2's)
    def test_no_spec_record_is_a_named_no_verdict(self):
        st, why = jobs.spec_of_tree([{"spec": "OTHER", "worktree": "/w/other"}], "/w/scratch")
        self.assertIsNone(st)
        self.assertTrue(why.startswith("NO VERDICT: no open spec record has the tree /w/scratch"), why)
        st, why = jobs.spec_of_tree([{"spec": "OTHER", "worktree": "/w/other"}], "/w/other")   # (control: its record)
        self.assertEqual((st["spec"], why), ("OTHER", None))

    def test_a_pass_names_its_deferred_rows(self):
        head, words = jobs.test_verdict(0, {"id": "x", "exit": 0, "deferred": ["a.whole", "b.whole"]})
        self.assertEqual((head, words), ("PASS", ["deferred: 2 row(s) need the whole build (`--code --whole`): a.whole, b.whole"]))
        self.assertEqual(jobs.test_verdict(0, {"id": "x", "exit": 0}), ("PASS", []))   # (control: none deferred, no line)

    def test_retry_is_a_new_job_of_the_same_kind_tree_and_args(self):
        old = job(1, "land", ["--fixes", "12"])
        new = jobs.retry_job(old, "20261207T130000.000000Z-9", dict(TIPS, studio="d" * 40), "lead", "later")
        self.assertEqual((new["kind"], new["tree"], new["args"], new["retry_of"]), ("land", old["tree"], ["--fixes", "12"], old["id"]))
        self.assertEqual((new["id"], new["tips"]["studio"]), ("20261207T130000.000000Z-9", "d" * 40))   # (its tips NOW)


class Install(unittest.TestCase):
    def test_install_writes_the_canonical_spelling(self):
        tpl = "ExecStart=/usr/bin/python3 -I -B @SERVER@/lib/jobd.py serve\n"
        link, target = "/home/toy/Developer", "/mnt/work/Developer"
        want = "ExecStart=/usr/bin/python3 -I -B /home/toy/Developer/jahshaka/buildserver/lib/jobd.py serve\n"
        self.assertEqual(jobs.unit_text(tpl, "/mnt/work/Developer/jahshaka/buildserver", link, target), want)   # (the lead's install, 2026-12-07)
        self.assertEqual(jobs.unit_text(tpl, link + "/jahshaka/buildserver", link, target), want)                     # (already canonical: unchanged)
        self.assertIn("/mnt/work/Developer2/", jobs.unit_text(tpl, "/mnt/work/Developer2", link, target))   # (a prefix only)


if __name__ == "__main__":
    unittest.main()
