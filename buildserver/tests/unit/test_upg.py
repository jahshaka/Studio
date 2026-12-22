"""SERVER-UPG-1 - the build server's upgrades (the lead repo's SPECS/briefs/SERVER-UPG-1-build.md): fed inputs, temp dirs and toy
repos only (no tree, no box, no card, no clock). Run: python3 -I -B -m unittest discover -s buildserver/tests/unit"""
import atexit
import json
import os
import shutil
import subprocess
import sys
import tempfile
import unittest
from unittest import mock

sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "lib"))
import jobd  # noqa: E402   (first: it puts the lead repo's lib, JAH_LEAD_ROOT's, after its own)
import jobs  # noqa: E402
if not os.environ.get("JAH_LOCAL_ROOT"):   # (a toy local root: never the box's)
    _LOCAL = tempfile.mkdtemp(prefix="upg-local-")
    atexit.register(shutil.rmtree, _LOCAL, True)
    os.environ["JAH_LOCAL_ROOT"] = _LOCAL
    with open(os.path.join(_LOCAL, "box.md"), "w") as _f:   # (a toy box: util.Paths asks for one)
        _f.write("# The box toy (a toy)\n## Answered by hand\n" + "".join(f"- {k}: a toy\n" for k in jobd.local.hand_fields()))

# the first real use's record (job 20261207T220346.296117Z-2778501: RED on three declared atom rows alone)
ATOM = ["atom.cut_closed.multi_mesh", "atom.no_pop.corner", "atom.no_pop.every_tier"]
REC = {"id": "2026-12-07T230346+0100-2778537", "exit": 1, "reds": ATOM, "sreds": {r: "4c55d318f" for r in ATOM}}


def built(build_dir):
    """a toy path read as a configured build dir (its build.ninja is there)"""
    real = os.path.exists
    return mock.patch.object(os.path, "exists", lambda p: p == os.path.join(build_dir, "build.ninja") or real(p))


class DeclaredRedsAreNotTheTestJobsRed(unittest.TestCase):
    """(1) a `test` job is NOT RED for rows DECLARED in lead main's committed SPECS/OPEN_REDS.md: it names them as declared; RED
    only for an undeclared red or a failed build"""

    def test_every_red_declared_passes_and_names_them(self):
        head, words = jobs.test_verdict(1, REC, declared=dict.fromkeys(ATOM))
        self.assertEqual(head, "PASS")
        self.assertEqual([w.split(":")[0] for w in words], ATOM)
        self.assertTrue(all("DECLARED in lead main's committed SPECS/OPEN_REDS.md" in w for w in words), words)

    def test_one_undeclared_red_is_red(self):
        head, words = jobs.test_verdict(1, dict(REC, reds=ATOM + ["gi.mine"]), declared=dict.fromkeys(ATOM))
        self.assertEqual(head, "RED")
        self.assertEqual(len([w for w in words if "DECLARED" in w]), 3)   # (the declared ones still named so)

    def test_a_failed_build_is_red_whatever_is_declared(self):
        self.assertEqual(jobs.test_verdict(1, dict(REC, build_failed=True), declared=dict.fromkeys(ATOM))[0], "RED")

    def test_every_red_declared_and_a_row_with_no_verdict_is_no_verdict(self):
        head, words = jobs.test_verdict(1, dict(REC, no_verdict={"a.row": "TIMEOUT cold"}), declared=dict.fromkeys(ATOM))
        self.assertTrue(head.startswith("NO VERDICT: exit 1, every red declared, and 1 row(s) with no verdict (a.row)"), head)
        # (a row NOT RUN behind a declared red is that red's: the job still passes)
        self.assertEqual(jobs.test_verdict(1, dict(REC, not_run={"b.row": [ATOM[0]]}), declared=dict.fromkeys(ATOM))[0], "PASS")

    def test_a_lanes_own_declared_red_is_the_jobs_red(self):
        # (SPECS/REDS_SYSTEM_1_SPEC.md C4: the record's `own` - the rows the lane's diff adds or reaches through their own files -
        # is never declared away; the land gate's own judgement and lead main's table are fed)
        rec = {"reds": ["a.row"], "own": ["a.row"], "exit": 1}
        with mock.patch.object(jobd, "committed_declared", return_value={"a.row": {"line": 9, "stage": "1.1", "band": "fails"}}), \
                mock.patch.object(jobd, "tips", return_value={"studio": "s" * 40}), \
                mock.patch("gate.judge_declared", return_value=(True, "")):
            judged = jobd.declared_judged("/t", rec)
            self.assertEqual(judged, {})
            self.assertEqual(jobs.test_verdict(1, rec, declared=judged)[0], "RED")
            control = jobd.declared_judged("/t", dict(rec, own=[]))   # (not the lane's own: the declared pass)
            self.assertEqual(control, {"a.row": None})
            self.assertEqual(jobs.test_verdict(1, dict(rec, own=[]), declared=control)[0], "PASS")

    def test_not_judged_so_stays_red(self):
        # (control: a land step, a full slice - `declared` None - and an unreadable table keep every red the job's)
        self.assertEqual(jobs.test_verdict(1, REC)[0], "RED")
        self.assertEqual(jobs.test_verdict(1, REC, proof=True)[0], "RED")

    def test_the_service_judges_a_test_job_by_lead_mains_committed_table(self):
        S = tempfile.mkdtemp(prefix="upg-spool-")
        self.addCleanup(shutil.rmtree, S, True)
        jobd.ensure(S)
        svc = jobd.Service(S)
        self.addCleanup(os.close, svc.r)
        self.addCleanup(os.close, svc.w)
        calls = jobd.local.path("calls", "lane-x.jsonl", lead=jobd.LEAD)
        os.makedirs(os.path.dirname(calls), exist_ok=True)
        self.addCleanup(lambda: os.path.exists(calls) and os.remove(calls))   # (spawn below writes it)

        class Child:
            pid = 2778537

            def wait(self):
                return 1

        def spawn(job, cmd, log, cwd, out=None):
            job["child"] = {"since": "2026-12-07T230300+0100"}
            with open(calls, "w") as f:
                f.write(json.dumps(REC) + "\n")
            return Child()
        svc.spawn = spawn
        j = jobs.new_job("J1", "test", "/nonexistent-tree", {"studio": "s" * 40}, ["--code"], "toy", "at")
        with mock.patch.object(jobd, "declared_judged", return_value=dict.fromkeys(ATOM)):
            head, body, rc = svc.call(j, os.path.join(S, "logs", "x.log"), "/nonexistent-tree", "LANE-X", ["--code"],
                                      judge_declared=True)
            self.assertEqual((head, rc), ("PASS", 1))
            self.assertEqual(len([b for b in body if "DECLARED" in b]), 3, body)
            # a full slice is not judged so: the stage's close reports every red
            self.assertEqual(svc.call(j, os.path.join(S, "logs", "x.log"), "/nonexistent-tree", "LANE-X", ["--code"])[0], "RED")
        with mock.patch.object(jobd, "declared_judged", return_value=None):   # (lead main unreadable: said, every red the job's)
            head, body, _ = svc.call(j, os.path.join(S, "logs", "x.log"), "/nonexistent-tree", "LANE-X", ["--code"],
                                     judge_declared=True)
            self.assertEqual(head, "RED")
            self.assertTrue(any(b.startswith("declared reds: lead main's committed") for b in body), body)

    def test_a_test_and_a_six_job_ask_for_the_declared_judgement(self):
        S = tempfile.mkdtemp(prefix="upg-spool-")
        self.addCleanup(shutil.rmtree, S, True)
        jobd.ensure(S)
        svc = jobd.Service(S)
        self.addCleanup(os.close, svc.r)
        self.addCleanup(os.close, svc.w)
        asked = []
        svc.call = lambda j, log, tree, spec, args, judge_declared=False: asked.append((j["kind"], judge_declared)) or ("PASS", [], 0)
        svc.build_phase = lambda *a: (None, [])
        svc.take = lambda j, w: j.update(tree_use=j.get("tree_use", 0) + 1) or True   # (the grant: its own use of the tree, the next)
        svc.price_step = lambda *a, **k: []
        tips = {"studio": "s" * 40}
        with mock.patch.object(jobd, "tips", return_value=tips), mock.patch.object(jobd, "canon", side_effect=lambda p: p), \
                mock.patch.object(jobd, "listed_specs", return_value=[{"spec": "LANE-X", "worktree": "/t"}]):
            for kind, args in (("test", ["--code"]), ("six", [])):
                svc.work(dict(jobs.new_job("J" + kind, kind, "/t", tips, args, "toy", "at"), tree_use=1), os.path.join(S, "logs", "x.log"))
        self.assertEqual(asked, [("test", True), ("six", True)])

    def test_a_declared_red_its_judgement_refuses_is_red(self):
        # (the lead's ruling on FINAL-READ-a601cd083 point 1: the land gate's own judgement - outside its band is the member's red)
        why = "REFUSE row: atom.no_pop.corner moved out of its band luma 0.1..0.2 ratio: 0.35"
        head, words = jobs.test_verdict(1, REC, declared=dict(dict.fromkeys(ATOM), **{ATOM[1]: why}))
        self.assertEqual(head, "RED")
        self.assertIn(f"{ATOM[1]}: red, declared but its judgement refuses it: {why}", words)
        self.assertEqual(len([w for w in words if "DECLARED in lead main" in w]), 2)

    def test_the_service_judges_a_declared_red_by_its_band(self):
        # (FINAL-READ-7ec2812ed's assertion: jobd.declared_judged asks the LAND GATE's judgement - a banded declared row outside its
        # band at the record it ran red in is the job's RED; inside it passes. Its flip, a name-only judgement, goes red here.)
        import reds
        import util
        L = tempfile.mkdtemp(prefix="upg-lead-")
        self.addCleanup(shutil.rmtree, L, True)
        env = dict(os.environ, GIT_AUTHOR_NAME="t", GIT_AUTHOR_EMAIL="t@t", GIT_COMMITTER_NAME="t", GIT_COMMITTER_EMAIL="t@t")
        os.makedirs(os.path.join(L, "SPECS"))
        head = "| " + " | ".join(reds.COLUMNS) + " |\n|" + "---|" * len(reds.COLUMNS) + "\n"
        with open(os.path.join(L, "SPECS", "OPEN_REDS.md"), "w") as f:
            f.write("# toy\n\n" + head + f"| {ATOM[0]} | law | 1 | 2026-12-01 | RED B | 1.1 | luma 0.1..0.2 ratio |\n")
        for a in (["init", "-q", "-b", "main"], ["add", "-A"], ["commit", "-q", "-m", "toy"]):
            subprocess.run(["git", "-C", L, *a], check=True, capture_output=True, env=env, stdin=subprocess.DEVNULL)
        rec = dict(REC, reds=[ATOM[0]], sreds={})
        for value, want in ((0.35, "REFUSE row: atom.cut_closed.multi_mesh moved out of its band luma 0.1..0.2 ratio: 0.35"),
                            (0.15, None)):
            with mock.patch.object(jobd, "LEAD", L), mock.patch.object(jobd, "tips", return_value={"studio": "s" * 40}), \
                    mock.patch.object(util, "records", return_value={ATOM[0]: {"verdict": "FAIL",   # (REDS-SYSTEM-1 C3: the kind
                                                                               "laws": {"luma": {"value": value, "unit": "ratio"}}}}):
                got = jobd.declared_judged("/nonexistent", rec)
            self.assertEqual(got, {ATOM[0]: want}, value)
            self.assertEqual(jobs.test_verdict(1, rec, declared=got)[0], "RED" if want else "PASS")

    def test_declared_reds_reads_lead_mains_commit_never_the_working_copy(self):
        import reds
        L = tempfile.mkdtemp(prefix="upg-lead-")
        self.addCleanup(shutil.rmtree, L, True)
        env = dict(os.environ, GIT_AUTHOR_NAME="t", GIT_AUTHOR_EMAIL="t@t", GIT_COMMITTER_NAME="t", GIT_COMMITTER_EMAIL="t@t")

        def g(*a):
            subprocess.run(["git", "-C", L, *a], check=True, capture_output=True, env=env, stdin=subprocess.DEVNULL)

        def table(*rows):
            head = "| " + " | ".join(reds.COLUMNS) + " |\n|" + "---|" * len(reds.COLUMNS) + "\n"
            with open(os.path.join(L, "SPECS", "OPEN_REDS.md"), "w") as f:
                f.write("# toy\n\n" + head + "".join(f"| {r} | law | 1 | 2026-12-01 | RED B | 1.1 | fails |\n" for r in rows))
        g("init", "-q", "-b", "main")
        os.makedirs(os.path.join(L, "SPECS"))
        table(ATOM[0], ATOM[1])
        g("add", "-A")
        g("commit", "-q", "-m", "toy")
        table(ATOM[0], ATOM[1], ATOM[2])   # (the working copy declares a third: not committed, not read)
        import util
        fails = {r: {"verdict": "FAIL"} for r in ATOM}   # (the records it ran red in: the kind `fails` declares - REDS-SYSTEM-1 C3)
        with mock.patch.object(jobd, "LEAD", L), mock.patch.object(jobd, "tips", return_value={"studio": "s" * 40}), \
                mock.patch.object(util, "records", side_effect=lambda P, at, rows=None: {r: fails[r] for r in rows or fails}):
            self.assertEqual(jobd.declared_judged("/nonexistent", REC), {ATOM[0]: None, ATOM[1]: None})
        E = tempfile.mkdtemp(prefix="upg-nolead-")
        self.addCleanup(shutil.rmtree, E, True)
        with mock.patch.object(jobd, "LEAD", E):   # (no lead main: None, never an empty set that would read as "none declared")
            self.assertIsNone(jobd.declared_judged("/nonexistent", REC))


class TheBuildObjectionAtTheDryRun(unittest.TestCase):
    """(2) the land job's dry-run: `done`'s MISSING whole-build record (the lead's kind `whole`, spec.done_product) is made by the
    job's own code-whole step - no refusal; a whole build that FAILED at the tip (kind `build`) stays the lane's CODE
    (FINAL-READ-4c55d318f.md point 1)"""
    MISSING = ["REFUSE", "whole", "no `spec.sh test TOY --code --whole` at the tip aaaaaaaaaaaa whose whole build passed - run it"]
    FAILED = ["REFUSE", "build", "the whole build FAILED at the tip aaaaaaaaaaaa (`spec.sh test TOY --code --whole`, call c-2) - fix"]

    def test_a_missing_whole_record_is_made_by_the_code_whole_step(self):
        self.assertEqual(jobs.refusals([self.MISSING, ["WARN", "done", "not done at the tip"]], True, "P", "/t"), [])
        self.assertEqual(jobs.land_turn("dry-run", 2, {"result": "x", "objections": [self.MISSING], "on_trunk": True}),
                         (None, [], None))

    def test_a_failed_whole_build_is_the_lanes_code(self):
        head, body, state = jobs.land_turn("dry-run", 2, {"result": "x", "objections": [self.MISSING, self.FAILED], "on_trunk": True})
        self.assertEqual(head, "REFUSED: CODE REFUSE build: " + self.FAILED[2])
        self.assertEqual((body, state), ([], None))


class AZeroPassIsNoVerdict(unittest.TestCase):
    """THE FALSE PASS (card job 20261207T232824.662952Z-3282842, found by the TEST-COST-1 lane): `card -- ctest -j1 -R "^(...)$"`
    ran with the TREE as ctest's cwd - "No tests were found!!!", exit 0, and an empty junit - and answered PASS. (1) a job whose
    ctest ran ZERO rows, or whose selection lists zero, is NO VERDICT; (2) the card kind runs ctest in the tree's build dir."""
    # the false PASS's own junit result, byte for byte (the spool's logs/20261207T232824.662952Z-3282842.junit.xml)
    EMPTY = ('<?xml version="1.0" encoding="UTF-8"?>\n<testsuite name="(empty)"\n\ttests="0"\n\tfailures="0"\n\tdisabled="0"\n'
             '\tskipped="0"\n\thostname=""\n\ttime="0"\n\ttimestamp="2026-12-08T00:28:43"/>\n')

    def test_a_ctest_with_zero_rows_is_no_verdict(self):
        T = tempfile.mkdtemp(prefix="upg-junit-")
        self.addCleanup(shutil.rmtree, T, True)
        p = os.path.join(T, "j.xml")
        with open(p, "w") as f:
            f.write(self.EMPTY)
        cases = jobd.junit_cases(p)
        self.assertEqual(cases, [])
        head, _ = jobs.card_verdict(0, cases, True)
        self.assertTrue(head.startswith("NO VERDICT: ctest exit 0 and its junit result holds ZERO rows"), head)
        self.assertTrue(jobs.card_verdict(0, None, True)[0].startswith("NO VERDICT: ctest exit 0 and no junit result"))
        # control: a ctest that ran a row passes; a command that is not a ctest is its exit
        self.assertEqual(jobs.card_verdict(0, [("a.row", "run", "")], True), ("PASS", []))
        self.assertEqual(jobs.card_verdict(0, None, False), ("PASS", []))

    # a row that SKIPPED itself (exit its SKIP_RETURN_CODE, 77; ctest 4.2.3 exits 0) - the junit ctest wrote for it, byte for byte
    SKIP = ('<?xml version="1.0" encoding="UTF-8"?>\n<testsuite name="(empty)"\n\ttests="1"\n\tfailures="0"\n\tdisabled="0"\n'
            '\tskipped="1"\n\thostname=""\n\ttime="0"\n\ttimestamp="2026-12-08T00:51:16"\n\t>\n'
            '\t<testcase name="vr.mirror_live" classname="vr.mirror_live" time="0.00144618" status="notrun">\n'
            '\t\t<skipped message="SKIP_RETURN_CODE=77"/>\n\t\t<properties/>\n\t\t<system-out></system-out>\n\t</testcase>\n'
            '</testsuite>\n')

    def test_a_ctest_whose_every_row_skipped_is_no_verdict_some_ran_names_the_skips(self):
        # (FINAL-READ-a601cd083's BACK: `card -- ctest -R '^vr\\.mirror_live$'` with no XR runtime answered PASS - ran 0)
        T = tempfile.mkdtemp(prefix="upg-junit-")
        self.addCleanup(shutil.rmtree, T, True)
        p = os.path.join(T, "j.xml")
        with open(p, "w") as f:
            f.write(self.SKIP)
        cases = jobd.junit_cases(p)
        self.assertEqual([c[:2] for c in cases], [("vr.mirror_live", "notrun")])
        head, body = jobs.card_verdict(0, cases, True)
        self.assertTrue(head.startswith("NO VERDICT: ctest exit 0 and every selected row (1) was skipped or not run"), head)
        self.assertEqual(body, ["vr.mirror_live: SKIPPED / not run - not a red, not a green (what it guards is NOT proved here)"])
        head, body = jobs.card_verdict(0, cases + [("a.row", "run", "")], True)   # (one ran: PASS, the skip named, never green)
        self.assertEqual((head, len(body)), ("PASS", 1))

    def test_a_call_whose_every_selected_row_skipped_is_no_verdict(self):
        # (the record side: spec.py counts no SKIPPED row in `ran` and writes `skipped`)
        rec = {"id": "x-3", "exit": 0, "mode": "check", "ran": 0, "served": 0, "selected": ["vr.mirror_live"],
               "skipped": {"vr.mirror_live": "no XR runtime"}}
        head, words = jobs.test_verdict(0, rec)
        self.assertTrue(head.startswith("NO VERDICT: the call answered ZERO rows of 1 selected"), head)
        self.assertIn("vr.mirror_live: SKIPPED (no XR runtime) - not a red, not a green (what it guards is NOT proved here)", words)
        head, words = jobs.test_verdict(0, dict(rec, ran=1, selected=["vr.mirror_live", "a.row"]))   # (one ran: PASS, skip named)
        self.assertEqual((head, len(words)), ("PASS", 1))

    def test_a_ctest_selection_listing_zero_rows_is_no_verdict(self):
        card = jobs.new_job("J1", "card", "/t", {"studio": "s" * 40}, ["--", "ctest", "-R", "^nope$"], "toy", "at")
        self.assertEqual(jobs.rows_listed(card, '{"tests": []}', None), [])
        self.assertTrue(jobs.rows_verdict(card, []).startswith("NO VERDICT: the ctest's selection lists ZERO rows"))
        self.assertIsNone(jobs.rows_verdict(card, ["a.row"]))
        self.assertIsNone(jobs.rows_verdict(card, None))   # (no listing: the card phase's junit answers)
        test = jobs.new_job("J2", "test", "/t", {"studio": "s" * 40}, [], "toy", "at")
        self.assertIsNone(jobs.rows_verdict(test, []))   # (a check whose rows are all served: its call record answers)

    def test_rows_selected_and_none_answered_is_no_verdict(self):
        # (a) a test, check, six, code-whole (a land step) or full slice whose reach SELECTED rows: ran and served both 0
        rec = {"id": "x-1", "exit": 0, "mode": "check", "ran": 0, "served": 0, "selected": ["a.row", "b.row"]}
        for proof in (False, True):
            head, _ = jobs.test_verdict(0, rec, proof=proof)
            self.assertTrue(head.startswith("NO VERDICT: the call answered ZERO rows of 2 selected"), head)
        self.assertEqual(jobs.land_turn("check", 0, {"rec": rec})[0][:10], "NO VERDICT")
        # (a record that names no reach: no proof either)
        self.assertTrue(jobs.test_verdict(0, {k: v for k, v in rec.items() if k != "selected"})[0].startswith("NO VERDICT"))

    def test_a_diff_that_reached_no_row_passes_and_says_so(self):
        # (b) the reach selected NO row (a docs-only change): PASS with its line - the whole build and the six decide a landing
        rec = {"id": "x-2", "exit": 0, "mode": "code", "ran": 0, "served": 0, "selected": []}
        for proof in (False, True):
            self.assertEqual(jobs.test_verdict(0, rec, proof=proof),
                             ("PASS", ["no row reached by the diff (the whole build still decides a landing)"]))
        self.assertEqual(jobs.land_turn("code-whole", 0, {"rec": rec}), (None, [], None))

    def test_a_call_that_answered_rows_is_not_judged_zero(self):
        rec = {"id": "x-1", "exit": 0, "mode": "check", "ran": 0, "served": 0, "selected": ["a.row"]}
        # control: one row ran, or one was served, passes; a --list call runs none by design; a --repeat names its rows
        self.assertEqual(jobs.test_verdict(0, dict(rec, ran=1))[0], "PASS")
        self.assertEqual(jobs.test_verdict(0, dict(rec, served=38))[0], "PASS")
        self.assertEqual(jobs.test_verdict(0, dict(rec, mode="list"))[0], "PASS")
        self.assertEqual(jobs.test_verdict(0, dict(rec, mode="repeat 4", repeat={"a.row": {"runs": 4, "fails": 0}}))[0], "PASS")

    def test_the_card_kind_runs_ctest_in_the_build_dir(self):
        j = jobs.new_job("J3", "card", "/t", {"studio": "s" * 40}, ["--", "ctest", "-j1", "-R", "^a$"], "toy", "at")
        cmd = jobs.card_cmd("/t", j, "/t/build-linux")
        self.assertEqual(cmd[cmd.index("--") + 1:], ["ctest", "--test-dir", "/t/build-linux", "-j1", "-R", "^a$"])
        self.assertEqual(jobs.rows_listing(j, "/L", "", "/t/build-linux"),
                         ["ctest", "--test-dir", "/t/build-linux", "-j1", "-R", "^a$", "-N", "--show-only=json-v1"])
        # its own --test-dir is kept as given; a command that is not a ctest is untouched
        own = jobs.new_job("J4", "card", "/t", {"studio": "s" * 40}, ["--", "ctest", "--test-dir=b2", "-R", "^a$"], "toy", "at")
        self.assertEqual(jobs.card_cmd("/t", own, "/t/build-linux")[4:], ["ctest", "--test-dir=b2", "-R", "^a$"])
        sh = jobs.new_job("J5", "card", "/t", {"studio": "s" * 40}, ["--", "sh", "-c", "true"], "toy", "at")
        self.assertEqual(jobs.card_cmd("/t", sh, "/t/build-linux")[4:], ["sh", "-c", "true"])
        # a relative --output-junit is where ctest writes it: in its test dir (measured, ctest 4.2.3)
        self.assertEqual(jobs.junit_of(cmd + ["--output-junit", "r.xml"], "/x", "/t"), "/t/build-linux/r.xml")

    def test_the_service_passes_the_build_dir_to_the_card_command_and_its_listing(self):
        S = tempfile.mkdtemp(prefix="upg-spool-")
        self.addCleanup(shutil.rmtree, S, True)
        jobd.ensure(S)
        svc = jobd.Service(S)
        self.addCleanup(os.close, svc.r)
        self.addCleanup(os.close, svc.w)
        ran = []

        class Child:
            def wait(self):
                return 0

        def spawn(job, cmd, log, cwd, out=None):
            ran.append(cmd)
            if out:
                with open(out, "w") as f:
                    f.write('{"tests": []}')
            return Child()
        svc.spawn = spawn
        import util
        j = jobs.new_job("J6", "card", "/t", {"studio": "s" * 40}, ["--", "ctest", "-R", "^nope$"], "toy", "at")
        with mock.patch.object(util, "build_dir_of", return_value="/t/build-linux"), built("/t/build-linux"):
            head, body = svc.build_phase(j, os.path.join(S, "logs", "x.log"), "/t", True)
        self.assertTrue(head.startswith("NO VERDICT: the ctest's selection lists ZERO rows"), head)
        self.assertEqual(ran[-1], ["ctest", "--test-dir", "/t/build-linux", "-R", "^nope$", "-N", "--show-only=json-v1"])


class TheFullPlanRunsTheLongRows(unittest.TestCase):
    """(4) the `full` job runs the rows no landing selects (the coordinator's ruling (b), 2026-12-08): its never-selected slice -
    `--inventory --measure`, the tree's gate-scope NEVER_SELECTED: the `measure` rows and, from TEST-COST-1 stage C, the `long`
    sanitizer twins - is ALWAYS in its plan, once; no test or land plan passes --measure"""

    def test_the_never_selected_slice_is_always_in_the_full_plan_once(self):
        every_served = {"gi": {"run": [], "served": ["gi.a"]}}
        for inv in ({}, every_served, {"gi": {"run": ["gi.a"], "served": []}}):
            plan = jobs.full_plan(inv)
            self.assertEqual([n for n, a in plan if "--measure" in a], ["never selected (measure, long)"], inv)
            self.assertEqual(plan[-2:], [("never selected (measure, long)", ["--inventory", "--measure", "--no-solo"]),
                                         ("six", ["--six"])])

    def test_no_test_or_land_plan_passes_measure(self):
        tips = {"studio": "s" * 40}
        for kind, args in (("test", []), ("test", ["--inventory"]), ("test", ["--subsystem", "gi"]), ("land", [])):
            j = jobs.new_job("J" + kind, kind, "/t", tips, args, "toy", "at")
            self.assertNotIn("--measure", jobs.rows_listing(dict(j, kind="test") if kind == "land" else j, "/L", "S") or [])


class TheBackRoundOfServerUpg2(unittest.TestCase):
    """FINAL-READ-8cb56e9d9 and lane C's find: a --repeat named row that never ran is NO VERDICT; the full job builds the
    never-selected slice's targets on the build worker"""

    def test_a_repeat_whose_named_row_never_ran_is_no_verdict(self):
        rec = {"id": "x-r", "exit": 0, "mode": "repeat 3", "ran": 3, "served": 0, "selected": ["a.ran", "b.never"],
               "repeat": {"a.ran": {"runs": 3, "fails": 0}, "b.never": {"runs": 0, "fails": 0}}}
        head, _ = jobs.test_verdict(0, rec)
        self.assertTrue(head.startswith("NO VERDICT: --repeat: 1 named row(s) never ran (b.never)"), head)
        rec["repeat"]["b.never"]["runs"] = 3   # (control: every named row ran)
        self.assertEqual(jobs.test_verdict(0, rec)[0], "PASS")

    def test_the_full_job_builds_the_never_selected_rows_targets_on_the_build_worker(self):
        S = tempfile.mkdtemp(prefix="upg-full-")
        self.addCleanup(shutil.rmtree, S, True)
        jobd.ensure(S)
        svc = jobd.Service(S)
        self.addCleanup(os.close, svc.r)
        self.addCleanup(os.close, svc.w)
        listed = []

        def rows_step(j, log, tree, listing, blog, as_job=None, tag=""):
            listed.append((listing[-4:], tag))
            return 0, [], ["a.row"]
        svc.rows_step = rows_step

        class Child:
            def wait(self):
                return 0
        svc.spawn = lambda *a, **k: Child()
        j = dict(jobs.new_job("J-full", "full", "/t", {"studio": "s" * 40}, [], "toy", "at"), spec="QUEUE")
        import util
        with mock.patch.object(util, "build_dir_of", return_value="/t/build-linux"), mock.patch.object(util, "Paths"), \
                built("/t/build-linux"):
            head, _ = svc.build_phase(j, os.path.join(S, "logs", "x.log"), "/t", True)
        self.assertIsNone(head)
        self.assertEqual(listed, [(["QUEUE", "--inventory", "--list", "--names"], ""),
                                  (["--inventory", "--measure", "--list", "--names"], ".never")])
        self.assertIsNone(jobs.never_listing(jobs.new_job("J-t", "test", "/t", {"studio": "s" * 40}, [], "toy", "at"), "/L", "S"))


if __name__ == "__main__":
    unittest.main()
