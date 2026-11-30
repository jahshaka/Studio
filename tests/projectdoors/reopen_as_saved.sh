#!/usr/bin/env bash
#
# project.reopen_as_saved — A NODE's VISIBILITY AFTER A SAVE AND A REOPEN IS WHAT WAS SAVED, for each of the six
# types the verbs add (empty, camera, mesh primitive, light, emitter, decal) — SAVED-SCENE-FORMAT-1 stage 1.
# Process 1 hides one node of each type beside a VISIBLE control of each and saves; process 2 reopens and prints
# one RESULT line a node. The law: the six hidden read hidden. THE CONTROL: the six visible read visible, and
# exactly 12 RESULT lines are read (a run that reads no node cannot pass).
# RED AT THE BASE (photon-7 142aaa44c, the per-type reads): the empty and the camera came back visible -
#   RESULT hidden_empty visible=true / RESULT hidden_camera visible=true (the other four hidden read false).
# Two --headless processes, no clock.
#
# $1 = the Jahshaka binary, $2 = the JS half (reopen_as_saved.js), $3 = --headless (forwarded to both)
set -u
BIN="$1"; JS="$2"; MODE="${3:?the run mode (--headless)}"
fail=0
check() { if [ "$1" = "0" ]; then echo "ok:   $2"; else echo "FAIL: $2"; fail=$((fail + 1)); fi }

: "${JAHSHAKA_DATA_ROOT:?the row must run with its own data root}"
case "$PWD" in
    */projectdoors-home-reopen/run) find "$PWD" -mindepth 1 -maxdepth 1 -exec rm -rf {} + 2>/dev/null ;;
    *) echo "FAIL: refusing to wipe $PWD (the row runs in */projectdoors-home-reopen/run)"; exit 1 ;;
esac

{ cat "$JS"; echo "make();"; } > make.run.js
"$BIN" "$MODE" --script "$PWD/make.run.js" > make.log 2>&1
rc=$?
grep -E "^ok:|assert failed" make.log
check $rc "process 1 (twelve nodes, six hidden, saved) passes (exit $rc)"
grep -q "make: ALL OK" make.log
check $? "process 1 reached its end"
[ $fail = 0 ] || { echo "project.reopen_as_saved: FAILED ($fail)"; exit 1; }

{ cat "$JS"; echo "reopen();"; } > reopen.run.js
"$BIN" "$MODE" --script "$PWD/reopen.run.js" > reopen.log 2>&1
rc=$?
grep -E "^RESULT |assert failed" reopen.log
check $rc "process 2 (the reopen) passes (exit $rc)"
grep -q "reopen: ALL OK" reopen.log
check $? "process 2 reached its end"

count=$(grep -c "^RESULT " reopen.log)
[ "$count" = "12" ]
check $? "the CONTROL: twelve nodes were read back ($count)"
for type in empty camera mesh light emitter decal; do
    grep -qx "RESULT hidden_$type visible=false" reopen.log
    check $? "the hidden $type reopens hidden"
    grep -qx "RESULT visible_$type visible=true" reopen.log
    check $? "the visible $type reopens visible"
done
[ $fail = 0 ] && echo "project.reopen_as_saved: PASSED" || echo "project.reopen_as_saved: FAILED ($fail)"
[ $fail = 0 ]
