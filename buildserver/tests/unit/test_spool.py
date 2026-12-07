"""THE BUILD SERVER's SPOOL (BUILD-SERVER-1 stage 1, lib/jobd.py): the job id and the atomic rename, on a temp dir.
Run: python3 -I -m unittest discover -s buildserver/tests/unit -v"""
import builtins
import datetime
import json
import os
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "lib"))
import jobd  # noqa: E402
import jobs  # noqa: E402


class Spool(unittest.TestCase):
    def test_id_is_utc_stamp_and_pid_in_arrival_order(self):
        t = datetime.datetime(2026, 12, 7, 13, 0, 0, 5, tzinfo=datetime.timezone(datetime.timedelta(hours=1)))
        a = jobs.job_id(jobd.stamp(t), 4242)
        self.assertEqual(a, "20261207T120000.000005Z-4242")
        b = jobs.job_id(jobd.stamp(t + datetime.timedelta(microseconds=1)), 17)   # later, a smaller pid: still after
        self.assertLess(a, b)
        for bad in ((jobd.stamp(t), None), ("", 1), (jobd.stamp(t), "x")):
            with self.assertRaises(ValueError):
                jobs.job_id(*bad)

    def test_written_by_rename_never_half_a_file(self):
        with tempfile.TemporaryDirectory() as S:
            jobd.ensure(S)
            target = os.path.join(S, "pending", "j.json")
            seen = []
            real = builtins.open

            class Spy:
                def __init__(self, f, path):
                    self.f, self.path = f, path

                def write(self, s):
                    seen.append((self.path, os.path.exists(target)))   # the target must not exist while its bytes are written
                    return self.f.write(s)

                def __enter__(self):
                    return self

                def __exit__(self, *a):
                    return self.f.__exit__(*a)

            jobd.open = lambda p, *a, **k: Spy(real(p, *a, **k), p)
            try:
                jobd.write_atomic(S, "pending", "j.json", json.dumps({"id": "j"}))
            finally:
                del jobd.open
            self.assertTrue(seen)
            self.assertEqual([e for _, e in seen], [False] * len(seen))
            self.assertTrue(all(os.path.dirname(p) == os.path.join(S, "tmp") for p, _ in seen))
            with real(target) as f:
                self.assertEqual(json.load(f), {"id": "j"})
            self.assertEqual(os.listdir(os.path.join(S, "tmp")), [])
            self.assertEqual(jobd.relocate(S, "j", "pending", "start"), "running")
            self.assertEqual(os.listdir(os.path.join(S, "pending")), [])

    def test_the_result_is_written_before_done(self):
        with tempfile.TemporaryDirectory() as S:
            jobd.ensure(S)
            j = {"id": "j", "kind": "build"}
            jobd.write_atomic(S, "running", "j.json", json.dumps(j))
            seen = []
            real = jobd.relocate

            def spy(S_, jid, src, event, job=None):
                seen.append(os.path.exists(os.path.join(S_, "done", jid + ".result")))   # the result must stand at the move
                return real(S_, jid, src, event, job)
            jobd.relocate = spy
            try:
                jobd.finish(S, j, "PASS\nlog: /l\n")
            finally:
                jobd.relocate = real
            self.assertEqual(seen, [True])
            self.assertEqual(sorted(os.listdir(os.path.join(S, "done"))), ["j.json", "j.result"])
            self.assertEqual(os.listdir(os.path.join(S, "running")), [])


if __name__ == "__main__":
    unittest.main()
