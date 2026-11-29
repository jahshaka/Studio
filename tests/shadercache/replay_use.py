#!/usr/bin/env python3
"""shadercache.replay_use - A REPLAY IS NO USE; A DRAW's FIRST FIND IS (SHADER-SYSTEM-1, the use defect; spec block
"WAVE 2's REST AND WAVE 3").

THE DEFECT (the lighting lane's measurement, spikes/nondet-1/s4b/cmp-A-B.txt: 245 modules with the replay, 64 without):
the cache's replay marked every replayed recipe's microcode USED (fork GpuProgramManager getMicrocodeFromCache /
addMicrocodeToCache), so no undrawn permutation ever aged out. NOW a replay's finds and adds mark none (a per-thread
GpuProgramManager::JahReplayScope in HlmsDiskCache's compile threads and HlmsCompute's replay code job), and a draw's or a
dispatch's FIRST find of a replayed recipe marks its programs' microcode.
THE BOOTS (jahengine; each cache a directory of the row's own, JAHSHAKA_SHADER_CACHE_DIR, made EMPTY - the row never
rests on what the box's shared cache holds):
  1. DRAW  (script_replay_use_draw.js) on an empty cache: a Pbs floor and the voxel GI in a SYNCHRONOUS view, every frame
           complete (so a cold and a warm boot do the same work), every program compiled; the teardown saves;
  2. IDLE  (script_replay_use_idle.js) on boot 1's cache: loaded and replayed, NO FRAME;
  3. IDLE  on a second empty cache: nothing to replay - what the view alone uses;
  4. DRAW  on boot 1's cache: every recipe and record found replayed, none compiled.
Each prints "REPLAY_USE used=<microcodeUsedThisRun> entries=<loaded> hlms=<layers> compute=<records> ...".
THE LAWS:
  CONTROL: boot 2 loaded microcode (entries > 0) and replayed both kinds (hlms layers > 0, compute records > 0), its
           compute replay resolving every request (> 0) before the read;
  (1) A REPLAY IS NO USE: boot 2 used EXACTLY what boot 3 used (the view's own builds: a replay adds none);
  (2) THE FIRST FIND MARKS: boot 4, finding every program replayed, used exactly what boot 1 compiled and used, and
      more than boot 2.
RED ONCE (spikes/shader-system-1/w2/red-once/shadercache.replay_use.txt): the scope removed - (1) red.
Run: replay_use.py <jahengine> <draw.js> <idle.js>
"""
import os
import re
import shutil
import subprocess
import sys

ROW = "shadercache.replay_use"
LINE = re.compile(r"REPLAY_USE used=(\d+) entries=(\d+) hlms=(\d+) compute=(\d+)(?: replay=(\d+)/(\d+))?")


def boot(args, what, env=None):
    run = subprocess.run(args, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace", env=env)
    sys.stdout.write(run.stdout)
    m = None
    for line in run.stdout.splitlines():
        m = LINE.search(line) or m
    ok = run.returncode == 0 and m is not None
    print(("ok:   " if ok else "FAIL: ") + "%s: jahengine exited %d%s" % (
        what, run.returncode, "" if m else ", no REPLAY_USE line"), flush=True)
    return tuple(int(g or 0) for g in m.groups()) if ok else None


def main():
    if len(sys.argv) != 4:
        print(__doc__.strip().splitlines()[-1], flush=True)
        print(ROW + ": FAILED (1)", flush=True)
        return 1
    jahengine, draw, idle = sys.argv[1:]
    caches = [os.path.abspath("replay-use-cache"), os.path.abspath("replay-use-empty-cache")]
    for c in caches:
        shutil.rmtree(c, ignore_errors=True)
        os.makedirs(c)
    own, empty = (dict(os.environ, JAHSHAKA_SHADER_CACHE_DIR=c) for c in caches)
    b1 = boot([jahengine, "--script", draw, "--name", ROW + ".draw1"], "boot 1, the draw on an empty cache", own)
    b2 = b1 and boot([jahengine, "--script", idle, "--name", ROW + ".idle"], "boot 2, idle on boot 1's cache", own)
    b3 = b2 and boot([jahengine, "--script", idle, "--name", ROW + ".cold"], "boot 3, idle on an empty cache", empty)
    b4 = b3 and boot([jahengine, "--script", draw, "--name", ROW + ".draw2"], "boot 4, the draw on boot 1's cache", own)
    for c in caches:
        shutil.rmtree(c, ignore_errors=True)
    failures = 0
    if not b4:
        failures += 1
    else:
        print("info: used - draw %d, idle %d, idle cold %d, draw again %d" % (b1[0], b2[0], b3[0], b4[0]), flush=True)
        checks = [
            (b2[1] > 0 and b2[2] > 0 and b2[3] > 0 and b2[5] > 0 and b2[4] >= b2[5],
             "CONTROL: boot 2 loaded %d microcode entries, %d hlms layer(s), %d compute record(s), and its replay "
             "resolved %d of %d requests" % b2[1:6]),
            (b2[0] == b3[0], "(1) A REPLAY IS NO USE: idle on the cache used %d, idle on an empty cache %d" % (b2[0], b3[0])),
            (b4[0] == b1[0] and b4[0] > b2[0],
             "(2) THE FIRST FIND MARKS: the draw again used %d, the first draw %d, idle %d" % (b4[0], b1[0], b2[0])),
        ]
        for ok, what in checks:
            print(("ok:   " if ok else "FAIL: ") + what, flush=True)
            failures += 0 if ok else 1
    print(ROW + (": FAILED (%d)" % failures if failures else ": PASSED"), flush=True)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
