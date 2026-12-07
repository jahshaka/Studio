"""THE UNIT PASS NEVER REACHES THE CALLER's REPO (BUILD-SERVER-1 S5 (0)). `unittest discover` imports its modules in name order, every
one before any test runs: this one sorts first. At its import it records the .git/config of every repo the pass could reach (the one
holding these tests, the caller's directory's, an inherited GIT_DIR's), removes every GIT_* variable from the pass's environment and
moves the pass to `/` (a toy's empty or relative path then names no repo). test_zz_canary.py, the last module, fails if a recorded
config moved, and restores it.
THE CAUSE (2026-12-07, the lead repo found core.bare=true; kept: spikes/build-server-1/s5/core-bare-repro.txt): a commit in a WORKTREE
gives its pre-commit hook GIT_DIR=<main>/.git/worktrees/<w>; a toy's `git -C <toy> init` under that GIT_DIR re-initialises the
worktree's gitdir, and git guesses a gitdir whose name is not `.git` to be BARE: core.bare=true lands in the shared .git/config."""
import os
import shutil
import subprocess
import tempfile
import unittest


def common_config(gitdir):
    """the config file a gitdir writes: a worktree's gitdir writes its common dir's (read from the files, never by a git)"""
    cd = os.path.join(gitdir, "commondir")
    if os.path.isfile(cd):
        with open(cd) as f:
            gitdir = os.path.normpath(os.path.join(gitdir, f.read().strip()))
    return os.path.join(gitdir, "config")


def config_of(d):
    """the .git/config of the repo holding the directory `d`, or None"""
    d = os.path.abspath(d)
    while True:
        g = os.path.join(d, ".git")
        if os.path.isdir(g):
            return common_config(g)
        if os.path.isfile(g):
            with open(g) as f:
                return common_config(os.path.normpath(os.path.join(d, f.read().strip().removeprefix("gitdir:").strip())))
        if os.path.dirname(d) == d:
            return None
        d = os.path.dirname(d)


def snapshot(configs):
    """{config: its bytes} of each existing file of `configs`"""
    out = {}
    for c in configs:
        if c and os.path.isfile(c):
            with open(c, "rb") as f:
                out[c] = f.read()
    return out


def moved(before):
    """the configs of `before` whose bytes moved, each RESTORED to its recorded bytes"""
    out = []
    for c, b in sorted(before.items()):
        with open(c, "rb") as f:
            now = f.read()
        if now != b:
            with open(c, "wb") as f:
                f.write(b)
            out.append(c)
    return out


def isolate(env):
    """`env` with no GIT_* variable (in place)"""
    for k in [k for k in env if k.startswith("GIT_")]:
        del env[k]
    return env


BEFORE = snapshot([config_of(os.path.dirname(os.path.abspath(__file__))), config_of(os.getcwd())]
                  + ([common_config(os.path.abspath(os.environ["GIT_DIR"]))] if os.environ.get("GIT_DIR") else []))
isolate(os.environ)
os.chdir("/")


class Isolation(unittest.TestCase):
    def test_the_pass_runs_with_no_git_variable_outside_any_repo(self):
        self.assertEqual(isolate({"GIT_DIR": "/x/.git/worktrees/w", "GIT_INDEX_FILE": "/x/i", "HOME": "/h"}), {"HOME": "/h"})
        self.assertEqual([k for k in os.environ if k.startswith("GIT_")], [])
        self.assertEqual((os.getcwd(), config_of(os.getcwd())), ("/", None))

    def test_the_canary_reads_a_worktrees_shared_config_moved_and_restores_it(self):
        # a toy repo R with a worktree W: W's config IS R/.git/config; a moved byte is named and put back; control: an unmoved one
        T = tempfile.mkdtemp(prefix="s5-canary-")
        self.addCleanup(shutil.rmtree, T, True)
        R, W = os.path.join(T, "R"), os.path.join(T, "W")
        g = ["git", "-c", "user.name=toy", "-c", "user.email=toy@toy", "-c", "commit.gpgsign=false"]
        for a in (["init", "-q", "-b", "main", R], ["-C", R, "commit", "-q", "--allow-empty", "-m", "base"],
                  ["-C", R, "worktree", "add", "-q", "-b", "w", W]):
            subprocess.run(g + a, check=True, capture_output=True, env=isolate(dict(os.environ)))
        cfg = os.path.join(R, ".git", "config")
        self.assertEqual(config_of(W), cfg)
        before = snapshot([config_of(W)])
        self.assertEqual(moved(before), [])
        with open(cfg, "ab") as f:
            f.write(b"[core]\n\tbare = true\n")
        self.assertEqual(moved(before), [cfg])
        with open(cfg, "rb") as f:
            self.assertEqual(f.read(), before[cfg])
