#!/bin/bash
# lab.card_set_binds (PHOTON-7 stage 10-3, F3 and its fit; HISTORY-1 stage 3) - THE REST SET IS THE POSE's AT ONE FRUSTUM,
# BY THREE PATHS, WHERE THE ATLAS BINDS. atom-street (40 facades: its demand fills the 256 pages) at 1920 x 1080: path A
# rests at the street's pose (400 frames); then a teleport 172 m down the street (400 frames: its own rest decision) and
# back to the same pose (400 frames): path B; then the far pose again for 401 frames - every later frame one cache frame
# off B's, so the read-back period (4) meets the pose's rest at the other phase - and back (400 frames): path C. THE LAWS:
#   (1) the atlas BINDS at every rest (pagesUsed == pages), or the row measures nothing;
#   (2) every rest's STORES are at rest after its decision (gi.settleStage >= 1, the settle arbiter's stage 1: the cards'
#       decision and its rounds done, no store owed, the frame complete - the card set's own state; the reflection's stop
#       and the screen's AA, the arbiter's later stages, are not this row's law: SETTLE-C2, the lead's ruling);
#   (3) the resident set at B and at C is A's (cards.residentHash), and the far pose's is not (the path went somewhere else);
#   (4) the decision's candidates are its rest's alone: the cards the fit refused are as many at A, B and C, and at both far
#       rests (an earlier rest's faces never count: the rest masks' epoch).
# THE DEFECTS (red before): the face mark was written only when no card answered a hit, so the demand followed the
# cache's capture state; and the decision admitted into FREE room only, so with the atlas full its set followed the
# history of what was resident. Now every hit marks its face bucket, and the decision's set is the cards of the buckets
# hit in the rest span, ranked by one run-independent key (the rest indices that marked it, size, node, index), the
# longest prefix the packer fits. B and C rest after the far pose's rest: a face only the far pose hit holds that rest's
# indices, and they never count at the pose's decision (the rest masks' epoch, OgreSurfaceCache.cpp restMaskOf).
# usage: card_set_binds.sh <jahlab> <work dir>
set -u
LAB=${1:?jahlab}; WD=${2:?work dir}
[ -n "${DISPLAY:-}" ] || { echo "FAIL: no DISPLAY (the rig's)"; exit 1; }
rm -rf "$WD"; mkdir -p "$WD"
printf 'camera 0,3,22,0,3,-400\nframes 400\nstatus %s/s.txt\ncamera 0,3,-150,0,3,-400\nframes 400\nstatus %s/s.txt\ncamera 0,3,22,0,3,-400\nframes 400\nstatus %s/s.txt\ncamera 0,3,-150,0,3,-400\nframes 401\nstatus %s/s.txt\ncamera 0,3,22,0,3,-400\nframes 400\nstatus %s/s.txt\nquit\n' \
    "$WD" "$WD" "$WD" "$WD" "$WD" > "$WD/b.lab"
"$LAB" --headless --no-stdin --data-root "$WD/data" --env atom-street --script "$WD/b.lab" > "$WD/b.log" 2>&1
rc=$?
grep -E '^LAB (SCRIPT STOPPED|END)' "$WD/b.log"
[ $rc -eq 0 ] || { echo "FAIL: jahlab exited $rc"; tail -5 "$WD/b.log"; exit 1; }
python3 -I - "$WD/s.txt" <<'PY'
import json, sys
L = [json.loads(l) for l in open(sys.argv[1]) if l.strip().startswith('{')]
if len(L) != 5:
    print("FAIL: %d status lines, want 5" % len(L)); sys.exit(1)
names = ("A (the pose)", "the far pose", "B (the pose again)", "the far pose at 401", "C (the pose, the other phase)")
fails = []
for n, d in zip(names, L):
    c = d["gi"]["cards"]
    print("card_set_binds: %s: %d cards on %d of %d pages, settle stage %d, %d rest decision(s), %d refused by the fit; set %s"
          % (n, c["cardsResident"], c["pagesUsed"], c["pages"], d["gi"]["settleStage"], c["restDecisions"],
             c["decisionRefused"], c["residentHash"]), flush=True)
    if c["pagesUsed"] != c["pages"]:
        fails.append("%s: the atlas does not bind (%d of %d pages): the row measures nothing" % (n, c["pagesUsed"], c["pages"]))
    if d["gi"]["settleStage"] < 1:
        fails.append("%s: the stores not at rest (settle stage %d)" % (n, d["gi"]["settleStage"]))
a, q, b, q2, c = (d["gi"]["cards"]["residentHash"] for d in L)
if a == q or a == q2:
    fails.append("the far pose rests at A's set: the path went nowhere")
if a != b:
    fails.append("THE REST SET FOLLOWED THE PATH: %s at A, %s back at the same pose (B)" % (a, b))
if a != c:
    fails.append("THE REST SET FOLLOWED THE PATH: %s at A, %s back at the same pose at the other phase (C)" % (a, c))
# (4) THE DECISION's CANDIDATES ARE THE POSE's REST'S ALONE: the faces hit in a rest span are a function of the pose and the
# rest indices, so the cards the fit refused are as many at A, B and C, and at the two far rests - a face only an EARLIER
# rest hit (its older epoch's indices) counted at a later decision adds candidates there (the resident prefix can hide it)
ra, rq, rb, rq2, rc = (d["gi"]["cards"]["decisionRefused"] for d in L)
if not (ra == rb == rc):
    fails.append("AN EARLIER REST's FACES COUNTED: the pose's decision refused %d at A, %d at B, %d at C" % (ra, rb, rc))
if rq != rq2:
    fails.append("AN EARLIER REST's FACES COUNTED: the far pose's decision refused %d, then %d" % (rq, rq2))
for f in fails: print("FAIL: " + f, flush=True)
if fails: sys.exit(1)
print("ok: one rest set at one pose by three paths, the atlas full", flush=True)
PY
