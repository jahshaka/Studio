"""THE CANARY, the last module of the unit pass (BUILD-SERVER-1 S5 (0)): every .git/config test_0_isolation.py recorded before the
first test is unmoved after the last; a moved one is RESTORED and named (the commit gate's own guard, commitgate.check_tools, holds
the gate's pass; this holds a pass run by hand)."""
import unittest

import test_0_isolation as iso


class Canary(unittest.TestCase):
    def test_zz_no_repo_config_moved_by_the_pass(self):
        self.assertEqual(iso.moved(iso.BEFORE), [],
                         "the unit pass CHANGED a repo's .git/config (a toy's git reached a real repo) - restored; find the test "
                         "(the pass module by module) before any commit")
