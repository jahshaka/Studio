#!/usr/bin/env bash
#
# project.refuses_unreadable — A FILE THIS BUILD CANNOT READ IS REFUSED, NEVER HALF-READ (STUDIO-HYGIENE-1
# stage 6, forward-only). Three refusals, each red on the code before the stage:
#   1. an archive whose manifest is version 3 imported -> refused, naming both versions (it was read as v2);
#   2. a project whose scene blob is formatVersion 3 opened -> refused, nothing open (it was read as v2 and
#      the next save wrote it back as v2, without what the newer build added);
#   3. a project whose scene blob does not parse opened -> refused (it opened EMPTY and a save wrote that
#      over the row); and an archive whose scene does not parse imported -> refused (it imported EMPTY);
#   4. (the audit) an OLDER or UNVERSIONED scene opened -> refused (it opened with every rotation lost); a v3
#      scene inside a v2 manifest imported -> refused; the THREADED open refuses too (project.openRefusal),
#      planning nothing (no bake read); after a refusal a save is refused, a second open refused again, and
#      every refused row is byte-for-byte unchanged;
#   5. (plan 0.16's red) a v2 scene MISSING ITS TREE (no scene.rootNode) opened -> refused (it opened as an EMPTY
#      scene, and a save wrote that over the row); an archive whose scene has no tree imported -> refused.
# Plus the control: the v2 source opens with its nodes. Two --headless processes and one python step.
#
# $1 = the Jahshaka binary, $2 = the JS half (project_doors.js), $3 = the fixture maker (rewrite_archive.py),
# $4 = the rigged model the corrupt row pins, $5 = --headless (forwarded to both processes; it is on the row's
# command line for gate-scope to read)
set -u
BIN="$1"; JS="$2"; PY="$3"; RIG="$4"; MODE="${5:?the run mode (--headless)}"
fail=0
check() { if [ "$1" = "0" ]; then echo "ok:   $2"; else echo "FAIL: $2"; fail=1; fi }

: "${JAHSHAKA_DATA_ROOT:?the row must run with its own data root}"
case "$HOME" in
    */projectdoors-home-refuse) ;;
    *) echo "FAIL: refusing to run outside the row's scratch HOME ($HOME)"; exit 1 ;;
esac
# THE WIPE IS GUARDED BY ITS OWN DIRECTORY, not by HOME: a hand run from anywhere else empties nothing.
case "$PWD" in
    */projectdoors-home-refuse/run) find "$PWD" -mindepth 1 -maxdepth 1 -exec rm -rf {} + 2>/dev/null ;;
    *) echo "FAIL: refusing to wipe $PWD (the row runs in */projectdoors-home-refuse/run)"; exit 1 ;;
esac
mkdir -p fixtures

{ cat "$JS"; echo "make(\"$PWD/fixtures\", \"$RIG\");"; } > make.run.js
"$BIN" "$MODE" --script "$PWD/make.run.js" > make.log 2>&1
rc=$?
grep -E "^ok:|assert failed|Error" make.log
check $rc "process 1 (make the source project and its archive) passes (exit $rc)"
grep -q "make: ALL OK" make.log
check $? "process 1 reached its end"
[ $fail = 0 ] || exit 1

python3 -I "$PY" make "$PWD/fixtures/source.zip" "$PWD/fixtures" "$JAHSHAKA_DATA_ROOT/JahLibrary.db"
check $? "the four archives are made from the export, and five library rows rewritten"
[ $fail = 0 ] || exit 1

{ cat "$JS"; echo "refuse(\"$PWD/fixtures\");"; } > refuse.run.js
"$BIN" "$MODE" --script "$PWD/refuse.run.js" > refuse.log 2>&1
rc=$?
grep -E "^ok:|assert failed|manifest v3:|scene v3:|scene garbage:|scene treeless:|Row:|threaded" refuse.log
check $rc "process 2 (the refusals, both routes, and the control) passes (exit $rc)"
grep -q "refuse: ALL OK" refuse.log
check $? "process 2 reached its end"
# THE STAGE'S LAW: a refused open changes nothing — the five refused rows are the bytes they were.
python3 -I "$PY" check "$PWD/fixtures" "$JAHSHAKA_DATA_ROOT/JahLibrary.db"
check $? "every refused row is byte-for-byte unchanged after the process"
[ $fail = 0 ] && echo "project.refuses_unreadable: PASS" || echo "project.refuses_unreadable: FAIL"
exit $fail
