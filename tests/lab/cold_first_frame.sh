#!/bin/bash
# lab.cold_first_frame (SHADER-SYSTEM-1 lab 0.3) - THE WATCHED WINDOW IS LIVE AT ONCE: a windowed jahlab drawing idle frames
# (LAB-2's ruling 11: asynchronous whenever it draws idle frames, a --script in it included) on a COLD app cache (a new data
# root: the lab's own shader cache empty) presents its frames from the first one on, INDEPENDENT OF THE RAY BUILDS: every
# ray pipeline is started at boot and none is joined by a frame (a cold start was 148 s of black window, the owner's
# owner-lab.log of 2026-11-22: the first frame compiled every permutation and joined every ray build inside itself).
# THE RAY BUILDS HELD BY FRAMES, NEVER BY TIME: `--arm rays.buildHold=60` counts every ray build IN FLIGHT until 60 frames
# after its launch (the engine's test door; a frame that joins in its frame lands it at once: a hold is never a wait), so
# the law reads the same on a warm or a cold driver cache. jahlab --env photon-glass at Epic (the reflection and the cards'
# gather trace), 480x270, the script `frames 120`, the join (below), then `quit`.
# EVERY RAY BUILD THE RUN LAUNCHED IS JOINED BEFORE ITS END (URGENT #255's class, as engine.build_sets_live): the lab's
# end is the engine's join-free exit (OgreEngine::shutdownRayQuery -> RayQueryTier::abandonAhead: a build in flight is
# detached and stores nothing), so a run that ended with ray builds in flight left the exe's driver cache cold - its own
# cold-on prime included (NOT PRIMED: 2 abandoned; 20 on an empty driver cache). After the 120 measured frames a one-line
# engine script joins them (engine.shaders.wait: Engine::waitForAsyncShaders joins the ray builds); script lines run
# back to back, so no frame is drawn after it and every arrival line the laws read is the measured frames' own.
# THE LAWS (the lab's own lines, never a timing):
#   (1) `LAB ASYNCHRONOUS:` - the window took the mode the ruling gives it; and `LAB FIRST FRAME` was printed;
#   (2) THE WINDOW DID NOT WAIT ON A RAY BUILD: when the FIRST ray build landed (`LAB RAYS landed ... at frame F (presented
#       P ...)`), the window had already presented P >= 30 frames, at frame F >= 30;
#   (3) no frame joined an unfinished ray build: `joined waiting 0` on every arrival line;
#   (4) `LAB END ... exit 0`.
# CONTROL (reads above zero): at least one arrival line - the builds landed inside the run (the hold ends at frame 60 of
#   120), so law (2) measured a landing, never an absence.
# RED with its guard removed (the window's view left synchronous: the first frame joins every ray build, the first arrival
# at frame 1): spikes/shader-system-1/w1/red-once/lab.cold_first_frame.txt.
# usage: cold_first_frame.sh <jahlab> <work dir>
set -u
LAB=${1:?jahlab}; WD=${2:?work dir}
[ -n "${DISPLAY:-}" ] || { echo "FAIL: no DISPLAY (the rig's)"; echo "lab.cold_first_frame: FAILED (1)"; exit 1; }
rm -rf "$WD"; mkdir -p "$WD"
printf '%s\n' 'engine.shaders.wait();' > "$WD/join.js"
printf '%s\n' 'frames 120' "js load $WD/join.js" 'js run' 'quit' > "$WD/c.lab"
# THE COLD APP CACHE: the lab's own, in the new data root (a handed-over cache dir would WIN: labsession.cpp boot)
env -u JAHSHAKA_SHADER_CACHE_DIR "$LAB" --no-stdin --size 480x270 --data-root "$WD/data" --env photon-glass --tier epic \
    --arm rays.buildHold=60 --script "$WD/c.lab" > "$WD/run.log" 2>&1
rc=$?
# (and the engine's abandon line, passed through: a cold prime that printed it is NOT PRIMED - tests/support/warm_cold_rows.sh;
# source.abandon_line_pinned holds the text)
grep -E '^(LAB (ASYNCHRONOUS|FIRST FRAME|RAYS|JS END|END|SCRIPT STOPPED|REFUSED|FAILED)|rayquery: the process end ABANDONED)' "$WD/run.log"
python3 -I - "$WD" "$rc" <<'PY'
import os, re, sys
wd, rc = sys.argv[1], int(sys.argv[2])
log = open(os.path.join(wd, "run.log")).read()
fails = []
if not re.search(r"^LAB ASYNCHRONOUS:", log, re.M):
    fails.append("(1) no `LAB ASYNCHRONOUS:` line - the watched window stayed synchronous")
if not re.search(r"^LAB FIRST FRAME \d+ ms since start", log, re.M):
    fails.append("(1) no `LAB FIRST FRAME` line")
rays = [(int(m.group(1)), int(m.group(2)), int(m.group(3)), int(m.group(4)), int(m.group(5))) for m in re.finditer(
    r"^LAB RAYS landed (\d+) of (\d+) at frame (\d+) \(presented (\d+), joined waiting (\d+)\)$", log, re.M)]
if not rays:
    fails.append("CONTROL: no `LAB RAYS` arrival line - no ray build landed in 120 frames (the hold ends at 60)")
else:
    landed, launched, frame, presented, _ = rays[0]
    print("the first ray build landed at frame %d, %d frames presented before it (%d of %d)" % (frame, presented, landed,
                                                                                               launched))
    if frame < 30 or presented < 30:
        fails.append("(2) the first ray build landed at frame %d with %d frames presented (the law: >= 30 each) - a "
                     "frame waited on a ray build" % (frame, presented))
    for r in rays:
        if r[4]:
            fails.append("(3) frame %d: %d join(s) of an unfinished ray build" % (r[2], r[4]))
            break
if not re.search(r"^LAB END frames \d+, \d+ ms, exit 0$", log, re.M) or rc != 0:
    fails.append("(4) the lab's exit is not 0 (its code %d)" % rc)
for f in fails:
    print("FAIL: " + f)
print("lab.cold_first_frame: " + ("FAILED (%d)" % len(fails) if fails else "PASSED"), flush=True)
sys.exit(1 if fails else 0)
PY
