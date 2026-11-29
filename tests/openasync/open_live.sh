#!/bin/sh
# open_live.sh <app> <fixture.js> <async.js> <control.js> — project.open_live's three launches on one home (the row's
# fresh home, its cwd): the fixture, the open under test, the control - each its own process (a process keeps what it
# once loaded: e2e_open_live.js.in's head). The first that fails ends the row with its status; the verdict line last.
set -u
app="$1"
for phase in "$2" "$3" "$4"; do
    "$app" --script "$phase" || { echo "project.open_live: FAILED (1)"; exit 1; }
done
echo "project.open_live: PASSED"
