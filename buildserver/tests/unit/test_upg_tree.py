"""SERVER-UPG-2 (TEST-COST-1-B1's false REDs, 2026-12-08): ONE JOB A TREE, and a build refused because the tree is in use is NO
VERDICT, never RED - a fed spool and a toy repo, no box. Run: python3 -I -B -m unittest discover -s buildserver/tests/unit"""
import os
import shutil
import subprocess
import sys
import tempfile
import unittest
from unittest import mock

sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "lib"))
import jobd  # noqa: E402
import jobs  # noqa: E402
if not os.environ.get("JAH_LOCAL_ROOT"):   # (a toy local root: never the box's - its WARM_STORE, its records; CODING_RULES § 6)
    import atexit
    _LOCAL = tempfile.mkdtemp(prefix="upg-tree-local-")
    atexit.register(shutil.rmtree, _LOCAL, True)
    os.environ["JAH_LOCAL_ROOT"] = _LOCAL
    with open(os.path.join(_LOCAL, "box.md"), "w") as _f:
        _f.write("# The box toy (a toy)\n## Answered by hand\n" + "".join(f"- {k}: a toy\n" for k in jobd.local.hand_fields()))

TREE = "/w/test-cost-1-b1"
TIPS = {"studio": "s" * 40}


def card(n, tree=TREE):
    return jobs.new_job(jobs.job_id(f"20261208T0021{n:02d}.000000Z", 360000 + n), "card", tree, TIPS,
                        ["--short", "50", "--", "ctest", "--test-dir", f"{tree}/build-linux", "-R", f"^pool\\.r{n}$"], "toy", "at")


class OneJobATree(unittest.TestCase):
    """THE REPRODUCTION: four short ctest card jobs of ONE tree submitted at once (20261208T002122.666120Z-364407, ...366160,
    ...367541, ...368340). The scheduler let a job's build phase BUILD the tree while another job's card phase ran its rows there
    (rig.sh's check mark); BuiltFrom refused the build -> RED x2 (367541, 368340), and the tree's `build` job 337515 the same."""

    def test_four_card_jobs_of_one_tree_run_one_at_a_time(self):
        four = [card(n) for n in (22, 24, 26, 27)]
        grants, waits = jobs.pick(four, [], None)
        self.assertEqual([g["id"] for g in grants], [four[0]["id"]])
        for j in four[1:]:
            self.assertEqual(waits[j["id"]], f"waits: its tree runs job {four[0]['id']} (one job a tree)")
        # the first in its CARD phase: the build worker is free, yet the other three still wait - none builds the tree under it
        first = dict(four[0], holds=["card", "short"])
        grants, waits = jobs.pick(four[1:], [first], None)
        self.assertEqual(grants, [])
        self.assertTrue(all(w.startswith("waits: its tree runs job") for w in waits.values()), waits)

    def test_a_waiting_job_of_a_tree_in_use_holds_no_worker(self):
        busy = dict(card(22), holds=["card", "short"])
        other = jobs.new_job(jobs.job_id("20261208T002230.000000Z", 388168), "build", "/w/server-upg-2", TIPS, [], "toy", "at")
        grants, waits = jobs.pick([card(24), other], [busy], None)
        self.assertEqual([g["id"] for g in grants], [other["id"]])   # (another tree's build takes the free build worker)
        self.assertEqual(grants[0]["holds"], ["build"])

    def test_a_build_refused_because_the_tree_is_in_use_is_no_verdict(self):
        said = "NO VERDICT: the tree is in use - a check runs in it, so its build was refused (never a RED): submit again"
        self.assertEqual(jobs.build_turn("build", jobs.TREE_IN_USE, True), (None, said))   # (its own words: why, and what to do)
        self.assertEqual(jobs.build_turn("rows", jobs.TREE_IN_USE, True, rows=True), (None, said))
        self.assertEqual(jobs.build_turn("build", 1, True)[1], "RED")   # (control: a build that failed on its own is RED)

    def test_the_build_child_refuses_under_a_live_check_mark_and_never_builds(self):
        import calls
        import util
        T = tempfile.mkdtemp(prefix="upg-tree-")
        self.addCleanup(shutil.rmtree, T, True)
        subprocess.run(["git", "init", "-q", T], check=True, capture_output=True, stdin=subprocess.DEVNULL)
        mark = os.path.join(T, ".git", "jah-check.pid")
        log = os.path.join(T, "b.log")
        with mock.patch.object(util, "build", side_effect=AssertionError("built under a check")) as b:
            with open(mark, "w") as f:   # (a live check: this process, at its own start time)
                f.write(f"{os.getpid()} {calls.start_of(os.getpid())} 2026-12-08T01:22:08+0100\n")
            self.assertEqual(jobd.build_child([T, log]), jobs.TREE_IN_USE)
            b.assert_not_called()
        def started_mid_build(*a, **k):   # (a check that began while the build ran: BuiltFrom refused it - the job's case)
            with open(mark, "w") as f:
                f.write(f"{os.getpid()} {calls.start_of(os.getpid())} 2026-12-08T01:22:08+0100\n")
            return False, "FAILED: BUILT_FROM: REFUSED"
        os.remove(mark)
        with mock.patch.object(util, "build", side_effect=started_mid_build):
            self.assertEqual(jobd.build_child([T, log]), jobs.TREE_IN_USE)
        with mock.patch.object(util, "build", return_value=(False, "FAILED")), mock.patch.object(util, "stale_refused",
                                                                                              return_value=False):
            with open(mark, "w") as f:   # (control: a dead mark is no check - the failed build is the tree's RED)
                f.write("1 1 old\n")
            self.assertEqual(jobd.build_child([T, log]), 1)


if __name__ == "__main__":
    unittest.main()
