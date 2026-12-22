"""BUILD-SERVER-1 STAGE 2b, THE MOVE (the server's home is the Studio repo's buildserver/): the ONE variable that reaches the lead
repo, `job.sh install` from the trunk's integration tree, and the four Studio scripts that call `build-run` by a repo-relative
path - fed inputs, temp dirs and this tree's own files only (no box, no card, no service, no clock).
Run: python3 -I -m unittest discover -s buildserver/tests/unit -v"""
import os
import shutil
import subprocess
import sys
import tempfile
import threading
import unittest
from unittest import mock

SERVER = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(SERVER, "lib"))
import jobd  # noqa: E402   (first: it puts the lead repo's lib, JAH_LEAD_ROOT's, after its own)
import jobs  # noqa: E402

# a toy lead repo's lib: a local.py the server imports, and a DECOY jobs.py (the lead repo's own copy until its deletion lands):
# the server's modules must win over a lead module of the same name
TOY_LOCAL = "def path(*parts, lead=None):\n    return '/toy-local/' + '/'.join(parts)\n"
DECOY = "raise ImportError('a lead repo module was imported in place of the server own')\n"
PROBE = ("import os, sys; sys.path.insert(0, sys.argv[1]); import jobd, jobs; "
         "import owner; print(jobd.LEAD); print(jobd.queue_sh()); print(os.path.dirname(jobs.__file__)); "
         "print(os.path.dirname(owner.__file__)); print(jobd.spool())")   # (owner: imported late, as jobd.owner_running does)


class LeadRoot(unittest.TestCase):
    def test_one_variable_else_the_passwd_homes_developer(self):
        self.assertEqual(jobs.lead_root({"JAH_LEAD_ROOT": "/toy/lead"}, "/home/toy"), "/toy/lead")
        self.assertEqual(jobs.lead_root({"HOME": "/data/root"}, "/home/toy"), "/home/toy/Developer")   # (never $HOME)
        self.assertEqual(jobs.lead_root({"JAH_LEAD_ROOT": ""}, "/home/toy"), "/home/toy/Developer")

    def test_the_server_calls_the_lead_repo_by_it_and_its_own_modules_win(self):
        T = tempfile.mkdtemp(prefix="s2b-lead-")
        self.addCleanup(shutil.rmtree, T, True)
        lib = os.path.join(T, "scripts", "lead", "lib")
        os.makedirs(lib)
        for name, text in (("local.py", TOY_LOCAL), ("jobs.py", DECOY), ("owner.py", DECOY)):
            with open(os.path.join(lib, name), "w") as f:
                f.write(text)
        env = {k: v for k, v in os.environ.items() if not k.startswith("JAH_")}
        env["JAH_LEAD_ROOT"] = T
        p = subprocess.run([sys.executable, "-I", "-B", "-c", PROBE, os.path.join(SERVER, "lib")], capture_output=True, text=True,
                           env=env, cwd=T)
        self.assertEqual(p.returncode, 0, p.stderr)
        self.assertEqual(p.stdout.splitlines(), [T, os.path.join(T, "scripts", "lead", "queue.sh"), os.path.join(SERVER, "lib"),
                                                 os.path.join(SERVER, "lib"), "/toy-local/jobs"])


class InstallFromTheTrunk(unittest.TestCase):
    def test_the_source_is_the_integration_trees_buildserver(self):
        have = {"/trunk/buildserver/lib/jobd.py", "/trunk/buildserver/systemd/jah-build.service"}
        self.assertEqual(jobs.install_source("/trunk", "jah-build", have.__contains__), ("/trunk/buildserver", None))
        server, why = jobs.install_source(None, "jah-build", have.__contains__)
        self.assertIsNone(server)
        self.assertIn("no integration tree is named", why)
        server, why = jobs.install_source("/old-trunk", "jah-build", have.__contains__)   # (a trunk the server has not landed on)
        self.assertIsNone(server)
        self.assertIn("/old-trunk holds no buildserver/lib/jobd.py", why)

    def test_install_writes_the_trunks_server_whatever_tree_it_is_called_from(self):
        T = tempfile.mkdtemp(prefix="s2b-install-")
        self.addCleanup(shutil.rmtree, T, True)
        trunk = os.path.join(T, "trunk")
        os.makedirs(os.path.join(trunk, "buildserver", "lib"))
        shutil.copytree(os.path.join(SERVER, "systemd"), os.path.join(trunk, "buildserver", "systemd"))
        open(os.path.join(trunk, "buildserver", "lib", "jobd.py"), "w").close()
        home = os.path.join(T, "home")
        ran = []

        def run(c, **k):
            if "show" in c:
                return subprocess.CompletedProcess(c, 0, stdout="4242\n")
            ran.append(c)
            return subprocess.CompletedProcess(c, 0)
        import util
        with mock.patch.object(util, "integration_tree", return_value=trunk), mock.patch.dict(os.environ, {"HOME": home}), \
                mock.patch.object(jobd.subprocess, "run", side_effect=run), \
                mock.patch.object(jobd, "answers", side_effect=lambda S, pid: pid == 4242) as answers:
            self.assertEqual(jobd.install([]), 0)
            answers.side_effect = lambda S, pid: False   # (the new server ended before it answered: never "restarted")
            self.assertEqual(jobd.install([]), 1)
        unit = open(os.path.join(home, ".config", "systemd", "user", "jah-build.service")).read()
        self.assertIn(f"ExecStart=/usr/bin/python3 -I -B {trunk}/buildserver/lib/jobd.py serve\n", unit)
        self.assertNotIn(SERVER + "/lib", unit.replace(trunk + "/buildserver/lib", ""))   # (never this test's own tree)
        self.assertEqual(ran, jobs.install_cmds("jah-build") * 2)
        ran.clear()
        with mock.patch.object(util, "integration_tree", return_value=None), mock.patch.dict(os.environ, {"HOME": home}), \
                mock.patch.object(jobd.subprocess, "run", side_effect=run):
            self.assertEqual(jobd.install([]), 2)   # (no integration tree: refused, nothing run)
        self.assertEqual(ran, [])

    def test_install_waits_for_the_new_servers_answer(self):
        # (`status` right after an install read "NOT RUNNING": the unit is Type=simple, its pid file written later) a toy server
        # that says it serves only when this test lets it, and one that ends without serving
        S = tempfile.mkdtemp(prefix="s2b-answers-")
        self.addCleanup(shutil.rmtree, S, True)
        jobd.ensure(S)
        serve = ("import os, sys; sys.stdin.readline(); s = open('/proc/self/stat').read(); "
                 "open(sys.argv[1] + '/tmp/p', 'w').write('%d %s' % (os.getpid(), s[s.rfind(')') + 2:].split()[19])); "
                 "os.rename(sys.argv[1] + '/tmp/p', sys.argv[1] + '/jobd.pid'); sys.stdin.read()")
        for code, want in ((serve, True), ("import sys; sys.stdin.readline()", False)):
            p = subprocess.Popen([sys.executable, "-I", "-c", code, S], stdin=subprocess.PIPE)
            got = []
            t = threading.Thread(target=lambda: got.append(jobd.answers(S, p.pid)))
            t.start()
            self.assertEqual(got, [])   # (it has not served yet: no answer)
            p.stdin.write(b"\n")
            p.stdin.flush()
            t.join(60)
            self.assertEqual(got, [want])
            p.stdin.close()
            p.wait()


# THE FOUR STUDIO SCRIPTS THAT BUILD BESIDE THE SERVER (RULINGS 20): each calls <its repo>/buildserver/job.sh build-run by a path
# from its own location (the Studio tree; irisgl's build-ogre.sh through its superproject), never the lead repo's bridge
CALLERS = ("irisgl/scripts/build-ogre.sh", "scripts/row_targets.py", "scripts/sanitize.sh", "scripts/scale-shells.sh")


class TheFourCallers(unittest.TestCase):
    def test_each_calls_build_run_by_a_repo_relative_path(self):
        root = os.path.dirname(SERVER)
        for rel in CALLERS:
            with open(os.path.join(root, rel)) as f:
                text = f.read()
            self.assertIn("buildserver/job.sh", text.replace('"buildserver", "job.sh"', "buildserver/job.sh"), rel)
            self.assertIn("build-run", text, rel)
            for gone in ("build-slot", "JAH_LEAD_ROOT", "scripts/lead"):
                self.assertNotIn(gone, text, f"{rel} still names {gone}")


if __name__ == "__main__":
    unittest.main()
