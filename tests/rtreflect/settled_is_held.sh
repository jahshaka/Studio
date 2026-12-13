#!/bin/bash
# rtreflect.settled_is_held (the settle rebuild, sub-step C: THE ARBITER; SPECS/team/architect/DECISION-settle-rebuild.md 6)
# - SETTLED MEANS HELD, THE SCREEN INCLUDED: from the frame the scene's arbiter first reads settled (GiStatus::giAtRest,
# settleStage 4) not one pixel of the shown picture moves, WITH THE PRODUCT's AA ON (the smoothed SMAA, whose weights
# converge on their own clock after the last change under them: JahSmaaSmooth_ps.glsl). ONE SESSION, 960x540, jahlab's
# mirror-hold, ENTERED BY A WALK (the stillness door's teleport 1 m short of the pose, a 200-frame hold, a 30-frame walk to
# the pose) and a still window of 700 frames, every frame's change from the one before it in display codes (all_max) and
# the arbiter's stage (settle_stage). WHY THIS SESSION: without the arbiter's screen term (spikes/settle-c2/probe/arm/)
# the reflection holds at window frame 321 and the AA then moves 1 code on 7-21 px every few frames to frame 417 (96
# frames after the hold); photon-glass, the session SETTLE-C reproduced the AA's late moves in, no longer moves after
# its hold on this tree, and mirror-hold reached still from frame 0 does not either: the walk in is what leaves edges
# for the smoothed weights to converge on after the reflection stops.
# THE LAWS (settled_is_held.py):
#   (1) THE SCENE SETTLES inside the window and stays settled to its end (a still scene owes nothing after its hold).
#   (2) THE WINDOW READS THE AA's WHOLE BOUND after it: at least smaaConvergeFrames() = 139 frames follow the settled
#       frame (EnginePrivate.h's SettleArbiter derives it from the shader's law: a weight's UNORM16 history steps
#       ceil(d / 16) codes toward its target, 65,535 codes walked in 139 frames). A weight short of its target at the
#       settled frame reaches it - and moves the pixel - inside those frames, monotonically: a later frame never undoes
#       it, so a window shorter than the bound could miss it (a harness bound, FAILED when short).
#   (3) 0 PIXELS MOVE from the settled frame to the window's end: every frame's all_max == 0 (exact codes).
#   ITS CONTROL: the same per-frame comparison reads a move (all_max > 0) on a frame of the window before the settle.
#   PRINTED: the frames from the reflection's hold (refl_held from then to the end) to settled - the AA's share.
#   THE RED-ONCE: spikes/settle-c2/red-once/rtreflect.settled_is_held.txt (the arbiter without its screen term).
# usage: settled_is_held.sh <jahlab> <work dir>
set -u
LAB=${1:?jahlab}; WD=${2:?work dir}
[ -n "${DISPLAY:-}" ] || { echo "FAIL: no DISPLAY (the rig's)"; exit 1; }
HERE=$(cd "$(dirname "$0")" && pwd)
rm -rf "$WD"; mkdir -p "$WD"
POSE=4,2.7,4,0,1.31,-0.26
{
    echo "routes gather reflection store"
    echo "stillness teleport:3,2.7,4,0,1.31,-0.26/hold:200/walk:$POSE:30 700 trail=1 out=still"
    echo "quit"
} > "$WD/run.lab"
"$LAB" --headless --no-stdin --size 960x540 --data-root "$WD/data" --env mirror-hold --script "$WD/run.lab" > "$WD/run.log" 2>&1
rc=$?
[ $rc -eq 0 ] || { echo "FAIL: jahlab exited $rc"; grep -E 'LAB (REFUSED|FAILED)|ERROR' "$WD/run.log" | head -5; tail -3 "$WD/run.log"; echo "rtreflect.settled_is_held: FAILED (1)"; exit 1; }
python3 -I "$HERE/settled_is_held.py" "$WD/data/stillness/still.tsv" 139
rc=$?
echo "rtreflect.settled_is_held: $([ $rc -eq 0 ] && echo PASSED || echo "FAILED (1)")"
exit $rc
