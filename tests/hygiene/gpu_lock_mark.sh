#!/bin/bash
# tooling.gpu_lock_mark - A ctest UNDER THE CARD's LOCK MARKS ITS TREE (TEST-STREAMLINE-1 block D's collision, 2026-11-03: a hand
# `gpu-exclusive.sh ctest --test-dir <build>` set no check mark, a builder relinked the tree's app 4 min into the run, the call
# void). scripts/gpu-exclusive.sh on a PRIVATE lock, a toy git tree and a fake `ctest` on PATH (no GPU):
#   (1) `ctest --test-dir <build in the tree>`: <gitdir>/jah-check.pid holds the lock's pid while ctest runs, gone after;
#   (2) `nice -n 10 ctest` from a cwd inside the tree (no --test-dir): the same;
#   (3) an OUTER mark of a live ANCESTOR (the check this call runs inside: spec.sh test's, width_pair's): kept through the
#       call and after it, never overwritten, the call runs;
#   (4) a STALE mark (a dead pid): taken, then removed;
#   (5) a command that is not ctest: no mark;
#   (6) an exit 75 (the card stayed held past --wait-max): no mark left behind;
#   (7) a live mark of ANOTHER process (a second check in the tree): REFUSED, exit 2, ctest never run, the mark untouched,
#       no ticket left (the landing audit's LOW, 2026-11-04: check-then-write let a second one overwrite it);
#   (8) TWO marked ctests started together in one tree: the first takes the mark (atomically, under the take's flock), the
#       second is refused (exit 2) - never both marked, never the first's mark removed under it.
#   (9) MARK-CLAIM-1 (the lead's ruling 19): the mark is THREE fields - the pid, ITS start ticks, the time - the form the lead
#       tools' one liveness reads (calls.mark_live); width_pair.py's CheckMark writes the same;
#       (cases (3) and (7) write the three-field mark; MARK-STRICT-1: the script reads it by scripts/mark_live.py, the Studio
#       tree's one liveness - the lead tools write three fields since lane-r-tools-4)
#  (10) a PRICE CLAIM (the lead tools' reprice, <local>/load/price): a NEW hold waits for it - past --wait-max nothing runs
#       (exit 75, said); a hold under the claim's own call runs; the claim ended, the hold runs;
#  (11) a claim that CANNOT BE JUDGED (its directory unreadable): REFUSED, exit 2, nothing run - fail closed.
#  (12) MARK-STRICT-1: a mark naming a LIVE process at ANOTHER start (a reused pid) and an older TWO-field mark are no check -
#       taken and run; width_pair.py's CheckMark the same; a mark that cannot be judged (unreadable) refuses, exit 2;
#  (13) a TOY lock (JAH_GPU_LOCK) keeps its price claims BESIDE it (<lock>.price): a claim under JAH_LOCAL_ROOT is not read - a
#       toy of a toy lock never reads the box's claims, whatever its environment.
#  Every case runs on the toy's own local root (JAH_LOCAL_ROOT: a toy never reads the live box's claims, CODING_RULES § 6).
#  (red on the script before MARK-CLAIM-1: (9), (10), (11); before MARK-STRICT-1: (12) the reused pid and the two-field mark
#  refused as checks, the unreadable mark ignored; (13) the claim under JAH_LOCAL_ROOT held the toy's hold)
# usage: gpu_lock_mark.sh <the tree's scripts/gpu-exclusive.sh>
set -u
LOCKSH=${1:?gpu-exclusive.sh}
T=$(mktemp -d "${TMPDIR:-/tmp}/gpu-lock-mark.XXXXXX")
trap 'kill $OUT 2> /dev/null; rm -rf "$T"' EXIT
export HOME="$T" JAH_GPU_LOCK="$T/lock" JAH_GPU_SWEEP_GRACE=1 JAH_GPU_NO_SCOPE=1 JAH_LOCAL_ROOT="$T/local"   # (every case: the toy's own root)
unset JAH_GPU_LOCK_HELD JAH_GPU_HOLD JAH_GPU_HOLD_LOG
git init -q "$T/tree" && mkdir -p "$T/tree/build" "$T/bin"
G=$(git -C "$T/tree" rev-parse --absolute-git-dir); M="$G/jah-check.pid"
printf '#!/bin/sh\ncat "%s" > "%s/seen" 2> /dev/null || : > "%s/seen"\n[ -n "${FAKE_CTEST_SLEEP:-}" ] && sleep "$FAKE_CTEST_SLEEP"\nexit 0\n' "$M" "$T" "$T" > "$T/bin/ctest"; chmod +x "$T/bin/ctest"
export PATH="$T/bin:$PATH"
fails=0; OUT=""
want() { if [ "$1" = 1 ]; then echo "  ok   $2"; else echo "  FAIL $2"; fails=$((fails + 1)); fi; }
live_pid_seen() { read -r p t < "$T/seen" 2> /dev/null && [ -n "$p" ] && [ -n "${t:-}" ]; }
# (1)
"$LOCKSH" --label one ctest --test-dir "$T/tree/build" -R x > /dev/null 2>&1
want "$(live_pid_seen && [ ! -e "$M" ] && echo 1)" "(1) ctest --test-dir: the mark held while it ran ($(cat "$T/seen")), gone after"
# (2)
: > "$T/seen"; ( cd "$T/tree/build" && "$LOCKSH" --label two nice -n 10 ctest -R x > /dev/null 2>&1 )
want "$(live_pid_seen && [ ! -e "$M" ] && echo 1)" "(2) nice -n 10 ctest from a cwd in the tree: marked ($(cat "$T/seen")), gone after"
# (3) the outer check: a shell that holds the mark and runs the lock as its child
: > "$T/seen"
bash -c 'echo "$$" > "$1/outer"; echo "$$ $(cut -d" " -f22 /proc/$$/stat) 2026-11-03T22:30:00+0100" > "$2"; "$3" --label three ctest --test-dir "$1/tree/build" > /dev/null 2>&1; rc=$?
         read -r q _ < "$2" && [ "$q" = "$$" ] && echo $rc > "$1/outer.rc"' _ "$T" "$M" "$LOCKSH"
want "$(read -r o < "$T/outer" && read -r p _ < "$T/seen" && [ "$p" = "$o" ] && [ "$(cat "$T/outer.rc" 2> /dev/null)" = 0 ] && echo 1)" \
     "(3) an outer live mark of an ancestor: the call ran under it ($(cat "$T/seen")), kept after (rc $(cat "$T/outer.rc" 2> /dev/null))"
rm -f "$M"
# (7) a live mark of another process: refused
sleep 30 & OUT=$!; echo "$OUT $(sed 's/.*) //' /proc/$OUT/stat | cut -d' ' -f20) 2026-11-03T22:30:00+0100" > "$M"; : > "$T/seen"
"$LOCKSH" --label seven ctest --test-dir "$T/tree/build" > "$T/seven.out" 2>&1; rc=$?
want "$([ $rc = 2 ] && [ ! -s "$T/seen" ] && read -r q _ < "$M" && [ "$q" = "$OUT" ] && grep -q "REFUSED (exit 2): another check is running in this tree" "$T/seven.out" \
        && [ -z "$(ls "$JAH_GPU_LOCK.q" 2> /dev/null | grep -v "^counter$")" ] && echo 1)" \
     "(7) another live check's mark: refused (rc $rc), ctest not run, the mark kept ($(cat "$M")), no ticket left"
kill $OUT 2> /dev/null; wait $OUT 2> /dev/null; OUT=""; rm -f "$M"
# (8) two marked ctests together
FAKE_CTEST_SLEEP=1 "$LOCKSH" --label eight-a ctest --test-dir "$T/tree/build" > /dev/null 2>&1 & A=$!
sleep 0.3
"$LOCKSH" --label eight-b ctest --test-dir "$T/tree/build" > "$T/eight.out" 2>&1; rb=$?
pa=""; read -r pa _ < "$M" 2> /dev/null; wait $A; ra=$?
want "$([ $ra = 0 ] && [ $rb = 2 ] && [ "$pa" = "$A" ] && [ ! -e "$M" ] && echo 1)" \
     "(8) two marked ctests together: the first ran marked (rc $ra, the mark $pa during the second's call), the second refused (rc $rb), gone after"
# (4)
echo "999999 2026-11-03T22:30:00+0100" > "$M"
"$LOCKSH" --label four ctest --test-dir "$T/tree/build" > /dev/null 2>&1
want "$(read -r p _ < "$T/seen" && [ "$p" != 999999 ] && [ -n "$p" ] && [ ! -e "$M" ] && echo 1)" "(4) a stale mark (a dead pid): taken ($(cat "$T/seen")), removed after"
# (5)
rm -f "$M"
"$LOCKSH" --label five sh -c "[ -e '$M' ] && exit 9; exit 0" > /dev/null 2>&1; rc=$?
want "$([ $rc = 0 ] && [ ! -e "$M" ] && echo 1)" "(5) a command that is not ctest: no mark (rc $rc)"
# (6)
rm -f "$M"
"$LOCKSH" --label hold sleep 1.5 > /dev/null 2>&1 & H=$!
sleep 0.3
"$LOCKSH" --wait-max 1 --label six ctest --test-dir "$T/tree/build" > /dev/null 2>&1; rc=$?
wait $H
want "$([ $rc = 75 ] && [ ! -e "$M" ] && echo 1)" "(6) an exit 75: no mark left (rc $rc)"
# (9) the mark's three fields, the lock's own pid and start; width_pair.py's CheckMark the same
: > "$T/seen"; FAKE_CTEST_SLEEP=0 "$LOCKSH" --label nine ctest --test-dir "$T/tree/build" > /dev/null 2>&1
read -r p9 s9 t9 < "$T/seen" 2> /dev/null
wp9=$(python3 -I -c 'import os, sys; sys.path.insert(0, sys.argv[1]); import width_pair, mark_live
with width_pair.CheckMark(sys.argv[2]) as m:
    w = open(m.path).read().split()
    print("ok" if len(w) == 3 and int(w[0]) == os.getpid() and int(w[1]) == mark_live.start_of(os.getpid()) else "bad " + " ".join(w))' "$(dirname "$LOCKSH")" "$T/tree" 2>&1)
want "$(echo "$p9" | grep -qx '[0-9]*' && echo "$s9" | grep -qx '[0-9][0-9]*' && [ -n "${t9:-}" ] && [ "$wp9" = ok ] && echo 1)" \
     "(9) the mark is '<pid> <start ticks> <time>' ($(cat "$T/seen")); width_pair's CheckMark the same ($wp9)"
rm -f "$M"
# (10) a PRICE CLAIM: the oldest live placed ticket of <local>/load/price (scripts/lead/lib/load.py's form)
PD=$JAH_GPU_LOCK.price; mkdir -p "$PD"   # (a toy lock's claims: beside it, MARK-STRICT-1)
pclaim() { printf '{"seq": 1, "pid": %s, "start": %s, "lane": "toy-lane", "rows": ["a.row"], "at": 0, "state": "claim", "running": []}\n' \
    "$1" "$(sed 's/.*) //' /proc/$1/stat | cut -d' ' -f20)" > "$PD/000000000001-$1.json"; }
sleep 30 & CL=$!; pclaim "$CL"
"$LOCKSH" --wait-max 1 --label eleven sh -c ": > '$T/ran11'" > "$T/eleven.out" 2>&1; rc1=$?
rm -f "$PD"/*.json; pclaim $$
"$LOCKSH" --wait-max 1 --label eleven-own sh -c ": > '$T/ran11own'" > /dev/null 2>&1; rc2=$?
rm -f "$PD"/*.json; pclaim "$CL"; kill $CL; wait $CL 2> /dev/null
"$LOCKSH" --wait-max 5 --label eleven-after sh -c ": > '$T/ran11after'" > /dev/null 2>&1; rc3=$?
want "$([ $rc1 = 75 ] && [ ! -e "$T/ran11" ] && grep -q 'a PRICE CLAIM (pid '"$CL"'.*) held this hold past --wait-max 1 s - nothing ran (exit 75)' "$T/eleven.out" \
        && [ $rc2 = 0 ] && [ -e "$T/ran11own" ] && [ $rc3 = 0 ] && [ -e "$T/ran11after" ] && echo 1)" \
     "(10) a price claim: a NEW hold held past --wait-max (rc $rc1, nothing ran, said); under the claim's own call ran (rc $rc2); the claim ended, ran (rc $rc3)"
# (11) a claim that cannot be judged (its directory unreadable): fail closed
rm -f "$PD"/*.json; chmod 000 "$PD"
"$LOCKSH" --label twelve sh -c ": > '$T/ran12'" > "$T/twelve.out" 2>&1; rc=$?; chmod 755 "$PD"
want "$([ $rc = 2 ] && [ ! -e "$T/ran12" ] && grep -q 'REFUSED (exit 2): the price claim in .* could not be judged (price_claim.py exit' "$T/twelve.out" && echo 1)" \
     "(11) an unjudgeable claim (its directory unreadable): refused (rc $rc), nothing run - fail closed"
rm -f "$PD"/*.json
# (12) the strict reader: a reused pid and a two-field mark are no check; an unjudgeable mark refuses
sleep 30 & OUT=$!
echo "$OUT 1 2026-11-03T22:30:00+0100" > "$M"; : > "$T/seen"
"$LOCKSH" --label twelve-a ctest --test-dir "$T/tree/build" > /dev/null 2>&1; ra=$?; read -r pa _ < "$T/seen"
echo "$OUT 2026-11-03T22:30:00+0100" > "$M"; : > "$T/seen"
"$LOCKSH" --label twelve-b ctest --test-dir "$T/tree/build" > /dev/null 2>&1; rb=$?; read -r pb _ < "$T/seen"
echo "$OUT 1 2026-11-03T22:30:00+0100" > "$M"
wpa=$(python3 -I -c 'import sys; sys.path.insert(0, sys.argv[1]); import width_pair
with width_pair.CheckMark(sys.argv[2]):
    print("ran")' "$(dirname "$LOCKSH")" "$T/tree" 2>&1)
echo "$OUT $(sed 's/.*) //' /proc/$OUT/stat | cut -d' ' -f20) x" > "$M"; chmod 000 "$M"; : > "$T/seen"
"$LOCKSH" --label twelve-c ctest --test-dir "$T/tree/build" > "$T/twelve.out" 2>&1; rc=$?; chmod 644 "$M"
kill $OUT 2> /dev/null; wait $OUT 2> /dev/null; OUT=""; rm -f "$M"
want "$([ $ra = 0 ] && [ "$pa" != "$OUT" ] && [ -n "$pa" ] && [ $rb = 0 ] && [ -n "$pb" ] && [ "$wpa" = ran ] \
        && [ $rc = 2 ] && [ ! -s "$T/seen" ] && grep -q 'could not be judged (mark_live.py exit' "$T/twelve.out" && echo 1)" \
     "(12) a reused pid (rc $ra) and a two-field mark (rc $rb) are no check - taken and run; width_pair the same ($wpa); an unjudgeable mark refused (rc $rc)"
# (13) a toy lock's claims are beside it: a claim under JAH_LOCAL_ROOT is not read
mkdir -p "$T/local/load/price"; sleep 30 & CL=$!
printf '{"seq": 1, "pid": %s, "start": %s, "lane": "toy-lane", "rows": ["a.row"], "at": 0, "state": "claim", "running": []}\n' \
    "$CL" "$(sed 's/.*) //' /proc/$CL/stat | cut -d' ' -f20)" > "$T/local/load/price/000000000001-$CL.json"
"$LOCKSH" --wait-max 1 --label thirteen sh -c ": > '$T/ran13'" > "$T/thirteen.out" 2>&1; rc=$?
kill $CL; wait $CL 2> /dev/null; rm -rf "$T/local/load/price"
want "$([ $rc = 0 ] && [ -e "$T/ran13" ] && echo 1)" "(13) a toy lock: a claim under JAH_LOCAL_ROOT is not its own - the hold ran (rc $rc)"
[ "$fails" = 0 ] && { echo "tooling.gpu_lock_mark: ok"; exit 0; }
echo "tooling.gpu_lock_mark: $fails FAIL"; exit 1
