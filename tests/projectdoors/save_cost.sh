#!/usr/bin/env bash
#
# project.save_cost — THE SAVE's COST ON OUR HARNESS SCENE (SAVED-SCENE-FORMAT-1 stage 1; label `measure`: a REPORT,
# run only in the LONG pass; it gates nothing). One --headless process builds the scene by verbs and times five
# blocking project.save() calls from the script's own clock (save_cost.js); this shell reads the blob's bytes from
# the row and prints `SAVECOST median_ms spread_ms bytes nodes materials`. Its only asserts are THE CONTROL:
# nodes >= 2,000 and bytes > 0.
#
# $1 = the Jahshaka binary, $2 = the JS half (save_cost.js), $3 = --headless, $4 = tests/scripting/fixtures
set -u
BIN="$1"; JS="$2"; MODE="${3:?the run mode (--headless)}"; FIX="${4:?the fixture images directory}"
: "${JAHSHAKA_DATA_ROOT:?the row must run with its own data root}"
case "$PWD" in
    */projectdoors-home-savecost/run) find "$PWD" -mindepth 1 -maxdepth 1 -exec rm -rf {} + 2>/dev/null ;;
    *) echo "FAIL: refusing to wipe $PWD (the row runs in */projectdoors-home-savecost/run)"; exit 1 ;;
esac

{ echo "var kFixtures = \"$FIX\";"; cat "$JS"; echo "run();"; } > cost.run.js
"$BIN" "$MODE" --script "$PWD/cost.run.js" > cost.log 2>&1
rc=$?
grep -E "assert failed" cost.log
grep -q "save_cost: ALL OK" cost.log || { echo "project.save_cost: FAILED (1) - the script did not reach its end (exit $rc)"; exit 1; }

times=$(grep -m1 "^SAVETIMES " cost.log)
bytes=$(python3 -I -c "import sqlite3,sys; c=sqlite3.connect(sys.argv[1]); print(c.execute(\"SELECT length(scene) FROM projects WHERE name = 'Save Cost'\").fetchone()[0])" "$JAHSHAKA_DATA_ROOT/JahLibrary.db")
nodes=$(echo "$times" | grep -o "nodes=[0-9]*" | cut -d= -f2)
echo "SAVECOST $(echo "$times" | cut -d' ' -f2-3) bytes=$bytes $(echo "$times" | cut -d' ' -f4-5)"
if [ "${nodes:-0}" -ge 2000 ] && [ "${bytes:-0}" -gt 0 ]; then
    echo "project.save_cost: PASSED"
else
    echo "project.save_cost: FAILED (1) - the control: nodes ${nodes:-none} (>= 2000), bytes ${bytes:-none} (> 0)"
    exit 1
fi
