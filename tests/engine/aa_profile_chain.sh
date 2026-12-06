#!/bin/bash
# engine.aa_profile_chain.passthrough (AA-PROFILES-1 stage 1) - aa_profile_chain.js on the lab's WINDOW (jahlab without
# --headless, the rig's display): the script's checks are the row's laws (its header says them). The lab's own first
# 2 frames run under its world (atom-flat at Low, the lightest; the mirror's fixed window count of 2), then the script
# takes the window and draws 6.
# usage: aa_profile_chain.sh <jahlab> <work dir>
set -u
LAB=${1:?jahlab}; WD=${2:?work dir}
HERE=$(cd "$(dirname "$0")" && pwd)
ROW=engine.aa_profile_chain.passthrough
[ -n "${DISPLAY:-}" ] || { echo "FAIL: no DISPLAY (the rig's)"; echo "$ROW: FAILED (1)"; exit 1; }
rm -rf "$WD"; mkdir -p "$WD"
printf 'frames 2\njs load %s\njs run\nquit\n' "$HERE/aa_profile_chain.js" > "$WD/run.lab"
"$LAB" --no-stdin --size 320x180 --data-root "$WD/data" --env atom-flat --tier low --script "$WD/run.lab" > "$WD/run.log" 2>&1
rc=$?
grep -E '^LAB (JS|END|REFUSED|FAILED)' "$WD/run.log"
n=$(grep -c '^LAB JS FAIL: ' "$WD/run.log")
grep -q '^LAB JS END .* ok ' "$WD/run.log" || n=$((n + 1))
[ "$rc" -eq 0 ] || { echo "FAIL: jahlab exited $rc"; n=$((n + 1)); }
if [ "$n" -eq 0 ]; then echo "$ROW: PASSED"; exit 0; fi
echo "$ROW: FAILED ($n)"; exit 1
