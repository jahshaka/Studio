#!/bin/bash
# source.display_guard - NO TOOL BOOTS ON A DISPLAY THAT IS NOT A RIG (URGENT #195, 2026-11-21): an agent's shell inherits
# DISPLAY=:0, the OWNER's, and warm-app-cache.sh booted jahlab there ("booting ... jahlab on :0"). CPU only: fakes for the
# app, jahlab and Xvfb, a private lock, a scratch tree; nothing connects to any X server and the card is never taken.
#   (1) the one definition: scripts/display-guard.sh check - :60-:99 (a screen suffix allowed) a rig, empty 1, all else 2;
#   (2) THE CENSUS: every file under scripts/, tests/support/ and irisgl/tests/support/ that USES DISPLAY in code is in the table below with its
#       class, and the class's own check holds (guard: it sources or calls display-guard.sh; own: its own 60-99 test; unset:
#       it runs with `-u DISPLAY`); a new user of DISPLAY outside the table is red until it is classed;
#   (3) warm-app-cache.sh under DISPLAY=:0: REFUSED, exit 2, the safe line (env -u DISPLAY <abs path> ...) printed, nothing
#       booted; with --rig the tree's rig is taken (a fake Xvfb) and the boot is handed THAT display, never :0;
#   (4) gpu-exclusive.sh: a command under the lock sees DISPLAY=:0 UNSET (said on one line), a rig display kept;
#   (5) fresh_home.sh under DISPLAY=:0: REFUSED, exit 2, its command never run; with no DISPLAY the command runs;
#   (6) scripts/lab/smoke.sh (the owner's desktop smoke) opens a non-rig display ONLY with --desktop (the lead's ruling);
#   (7) rig.sh run from a shell with DISPLAY=:0: its command and the lock both see the rig's display.
# usage: display_guard.sh <source dir> <build dir>
set -u
SRC=${1:?source dir}; BUILD=${2:?build dir}
T=${KEEP_T:-$(mktemp -d "${TMPDIR:-/tmp}/display-guard.XXXXXX")}; [ -n "${KEEP_T:-}" ] || trap 'rm -rf "$T"' EXIT   # (KEEP_T=<dir>: a hand debug run keeps its toys)
fails=0
want() { if [ "$1" = 1 ]; then echo "  ok   $2"; else echo "  FAIL $2"; fails=$((fails + 1)); fi; }
G="$SRC/scripts/display-guard.sh"
# (1)
got=""; for v in :60 :99 :99.0 :61.1 "" :0 :0.0 :1 :59 :100 localhost:10.0 :fake; do bash "$G" check "$v"; got="$got$?"; done
want "$([ "$got" = 000012222222 ] && echo 1)" "(1) check: :60 :99 :99.0 :61.1 a rig (0), empty 1, :0 :0.0 :1 :59 :100 localhost:10.0 :fake refused (2) - got $got"
# (2) THE CENSUS (file: class). guard = sources/calls display-guard.sh; own = its own 60-99 test; unset = runs with -u DISPLAY;
# maker = rig.sh (it MAKES the rig display); reads = records or prints it, boots nothing; desktop = the OWNER's smoke on his
# own display, ONLY with --desktop (scripts/lab/smoke.sh, the lead's ruling 2026-11-21); note = a comment only
read -r -d '' TABLE <<'TAB'
scripts/display-guard.sh def
scripts/warm-app-cache.sh guard
scripts/gpu-exclusive.sh guard
scripts/row-env.sh guard
scripts/sanitize.sh guard
scripts/threading/texture-ab.sh guard
scripts/threading/warmup-ab.sh guard
irisgl/tests/support/fresh_home.sh guard
scripts/perf-ab.py own
scripts/width_pair.py own
irisgl/scripts/lab/dolly.sh own
irisgl/scripts/lab/warm.sh own
irisgl/tests/support/display_guard.cpp own
scripts/regen-api-docs.sh unset
irisgl/tests/support/seed_home.sh unset
scripts/rig.sh maker
scripts/gate_runlog.py reads
scripts/lab/smoke.sh desktop
irisgl/tests/support/documentgraph.h note
TAB
users=$(cd "$SRC" && grep -rlE '\$\{?DISPLAY\b|\bDISPLAY=|["'"'"']DISPLAY["'"'"']|-u DISPLAY' scripts tests/support irisgl/tests/support irisgl/scripts | grep -v '\.md$' | LC_ALL=C sort)
listed=$(printf '%s\n' "$TABLE" | awk 'NF{print $1}' | LC_ALL=C sort)
new=$(comm -23 <(printf '%s\n' "$users") <(printf '%s\n' "$listed")); gone=$(comm -13 <(printf '%s\n' "$users") <(printf '%s\n' "$listed"))
want "$([ -z "$new" ] && [ -z "$gone" ] && echo 1)" "(2) the census: $(printf '%s\n' "$users" | wc -l) users of DISPLAY, each classed (unclassed: [${new//$'\n'/ }]; classed but no longer a user: [${gone//$'\n'/ }])"
badc=""
while read -r f c; do
    [ -n "$f" ] || continue; p="$SRC/$f"
    case "$c" in
        guard) grep -q 'display-guard\.sh' "$p" || badc="$badc $f(no display-guard.sh)" ;;
        own) grep -qE '6\[0-9\]|\[6-9\]\[0-9\]|60 <= ' "$p" || badc="$badc $f(no 60-99 test)" ;;
        unset) grep -q -- '-u DISPLAY' "$p" || badc="$badc $f(no -u DISPLAY)" ;;
        desktop) grep -q 'display-guard\.sh' "$p" && grep -q -- '--desktop' "$p" || badc="$badc $f(no --desktop gate)" ;;
    esac
done <<< "$TABLE"
want "$([ -z "$badc" ] && echo 1)" "(2) each class's check holds (guard: display-guard.sh named; own: a 60-99 test; unset: -u DISPLAY)${badc:+ - RED:$badc}"
# (3) warm-app-cache.sh: fakes that write the DISPLAY they were handed; a scratch tree whose scripts are the real ones
mkdir -p "$T/rt/scripts" "$T/x" "$T/bin" "$T/tests"; ln -s "$SRC"/scripts/* "$T/rt/scripts/"; ln -s "$SRC/tests" "$T/rt/tests"; ln -s "$SRC/irisgl" "$T/rt/irisgl"
printf '#!/bin/sh\necho "DISPLAY=${DISPLAY:-none}" >> %s/seen\nexit 0\n#lab\n' "$T" > "$T/lab"; cp "$T/lab" "$T/app"; chmod +x "$T/lab" "$T/app"
: > "$T/cold-none"
printf '%s\n' '#!/bin/bash' 'n=${1#:}; d=${JAH_RIG_XDIR:?}' \
    '[ -e "$d/.X$n-lock" ] && { echo "Server is already active for display $n" >&2; exit 1; }' \
    'printf "%10d\n" $$ > "$d/.X$n-lock"; mkdir -p "$d/.X11-unix"; : > "$d/.X11-unix/X$n"' \
    'trap '"'"'rm -f "$d/.X$n-lock" "$d/.X11-unix/X$n"; exit 0'"'"' TERM' 'for i in $(seq 300); do sleep 0.2; done' > "$T/bin/Xvfb"
chmod +x "$T/bin/Xvfb"
W=(--tests-dir "$T/tests" --app "$T/app" --lab "$T/lab" --cold-rows "$T/cold-none" --only engine-off)
out=$(DISPLAY=:0 JAH_GPU_LOCK_HELD=1 HOME="$T" "$T/rt/scripts/warm-app-cache.sh" "$BUILD" "${W[@]}" 2>&1); rc=$?
want "$([ $rc = 2 ] && [ ! -e "$T/seen" ] && grep -q "REFUSED (exit 2): DISPLAY=:0 is not a rig display" <<< "$out" \
        && grep -q "env -u DISPLAY $T/rt/scripts/warm-app-cache.sh $BUILD --tests-dir" <<< "$out" && echo 1)" \
     "(3) warm-app-cache.sh under DISPLAY=:0: exit $rc, nothing booted, the safe line printed ($(grep -m1 REFUSED <<< "$out" | cut -c1-120))"
out=$(DISPLAY=:0 JAH_GPU_LOCK_HELD=1 HOME="$T" PATH="$T/bin:$PATH" JAH_RIG_XDIR="$T/x" JAH_CPUS=0 \
      "$T/rt/scripts/warm-app-cache.sh" "$BUILD" "${W[@]}" --rig 2>&1); rc=$?
seen=$(cat "$T/seen" 2>/dev/null | tr '\n' ' ')
want "$(grep -qE '^DISPLAY=:(6[0-9]|[7-9][0-9]) $' <<< "$seen" && grep -q -- '--rig: the tree.s rig is used instead' <<< "$out" \
        && [ ! -e "$T/rt/rig-xvfb.pid" ] && echo 1)" \
     "(3) --rig under DISPLAY=:0: the boot handed the tree's rig [$seen] (exit $rc: the fake lab grows no cache), the rig down after"
# (4) gpu-exclusive.sh on a private lock: what its command sees
pd() { "$SRC/scripts/gpu-exclusive.sh" --label display-guard sh -c 'echo "${DISPLAY:-none}"' 2> "$T/g.err"; }
a=$(DISPLAY=:0 HOME="$T" JAH_GPU_LOCK="$T/lock" pd); b=$(DISPLAY=:61 HOME="$T" JAH_GPU_LOCK="$T/lock" pd)
want "$([ "$a" = none ] && [ "$b" = :61 ] && echo 1)" "(4) under the lock DISPLAY=:0 reaches the command as [$a] (unset), :61 as [$b]"
DISPLAY=:0 HOME="$T" JAH_GPU_LOCK="$T/lock" pd > /dev/null
want "$(grep -q 'gpu-lock: DISPLAY=:0 is not a rig display (60-99; :0 is the OWNER.s) - unset for this command' "$T/g.err" && echo 1)" \
     "(4) ...and the lock says so on one line"
# (6) smoke.sh, the owner's desktop smoke: under DISPLAY=:0 refused without --desktop (its jahlab never run); with it, it runs
printf '#!/bin/sh\necho "LAB $*" >> %s/smoke\nexit 0\n' "$T" > "$T/jl"; chmod +x "$T/jl"
DISPLAY=:0 JAHLAB="$T/jl" bash "$SRC/scripts/lab/smoke.sh" --env atom-street > "$T/s0.out" 2>&1; r0=$?
DISPLAY=:0 JAHLAB="$T/jl" bash "$SRC/scripts/lab/smoke.sh" --desktop --env atom-street > "$T/s1.out" 2>&1; r1=$?
want "$([ $r0 = 2 ] && grep -q 'smoke.sh --desktop --env atom-street' "$T/s0.out" && [ $r1 = 0 ] && [ "$(cat "$T/smoke" 2>/dev/null)" = "LAB --env atom-street" ] && echo 1)" \
     "(6) smoke.sh under DISPLAY=:0: refused without --desktop (exit $r0, the line with the flag printed), run with it (exit $r1)"
# (7) rig.sh run from a shell that inherited DISPLAY=:0: the command runs on the rig's display and the lock sees the rig's
# too - no "unset" line (red on 31a0f1a16's rig.sh: the lock said it on every run)
# (the toy tree's buildserver/job.sh a STUB - a toy never reads the live box: it logs its call and runs the build it is given,
# BUILD-PLACE-1, RULINGS 20)
mkdir -p "$T/rt/buildserver"
printf '#!/bin/bash\necho "slot $*" >> "%s"\nwhile [ $# -gt 0 ] && [ "$1" != -- ]; do shift; done\nshift\nexec "$@"\n' "$T/slot.log" > "$T/rt/buildserver/job.sh"
JR=(env PATH="$T/bin:$PATH" JAH_RIG_XDIR="$T/x" JAH_CPUS=0 HOME="$T" JAH_GPU_LOCK="$T/lock7")
"${JR[@]}" bash "$T/rt/scripts/rig.sh" up > "$T/r7up.out" 2>&1
r7=$(DISPLAY=:0 "${JR[@]}" bash "$T/rt/scripts/rig.sh" run dg7 -- sh -c 'echo "ran on $DISPLAY"' 2>&1)
# (7b) A WARM-UP UNDER rig.sh run's HOLD IS REFUSED (WARM-SHARE-1, DEV_ERRORS 63: a hold waited 1952.9 s for a warm-up that
# needed no card): exit 2, named, the warm-up never run and no hold logged - bare or behind env/bash (red on the old rig.sh: run)
mkdir -p "$T/w7"; printf '#!/bin/sh
echo ran >> %s/w7/ran
' "$T" > "$T/w7/warm-app-cache.sh"; chmod +x "$T/w7/warm-app-cache.sh"
"${JR[@]}" bash "$T/rt/scripts/rig.sh" run dg7b -- "$T/w7/warm-app-cache.sh" build --check > "$T/r7b1.out" 2>&1; r7b1=$?
"${JR[@]}" bash "$T/rt/scripts/rig.sh" run dg7b -- env A=1 bash "$T/w7/warm-app-cache.sh" build > "$T/r7b2.out" 2>&1; r7b2=$?
want "$([ $r7b1 = 2 ] && [ $r7b2 = 2 ] && [ ! -e "$T/w7/ran" ] && grep -q 'a warm-up takes the card itself, per cold boot: run it bare' "$T/r7b1.out" \
        && grep -q 'a warm-up takes the card itself' "$T/r7b2.out" && ! grep -q 'dg7b' "$T/lock7.holds" 2>/dev/null && echo 1)" \
     "(7b) rig.sh run of a warm-up (bare, or behind env/bash) REFUSED, exit $r7b1/$r7b2, never run, no hold ($(head -1 "$T/r7b1.out" | cut -c1-100))"
"${JR[@]}" bash "$T/rt/scripts/rig.sh" down > /dev/null 2>&1
want "$(grep -qE '^ran on :(6[0-9]|[7-9][0-9])$' <<< "$r7" && ! grep -q 'gpu-lock: DISPLAY=' <<< "$r7" && echo 1)" \
     "(7) rig.sh run under DISPLAY=:0: the command on the rig's display, the lock silent ($(tr '\n' ' ' <<< "$r7" | cut -c1-120))"
# (8) THE CARD's HOLDER, CHECKED (URGENT #244: status named a DEAD pid as the holder - the lock never removes its holder line):
# a private lock's holder line naming a gone pid, then a live stand-in whose start is AFTER the line's since (a reused pid):
# both STALE, never HELD; the stand-in under a line written after it started: HELD; `rig.sh down` removes a STALE line and
# keeps a LIVE one. The stand-in is killed by its recorded pid.
L8=$T/lock8; dead=$(sh -c 'echo $$')
r8() { "${JR[@]}" JAH_GPU_LOCK="$L8" bash "$T/rt/scripts/rig.sh" "$@" 2>&1; }
echo "pid $dead m2-pair-down since $(date '+%F %T') ticketed" > "$L8.holder"
s1=$(r8 status | grep '^the card:')
sleep infinity & si=$!
echo "pid $si reused since 2000-01-01 00:00:00 ticketed" > "$L8.holder"
s2=$(r8 status | grep '^the card:')
d2=$(r8 down); g2=$([ -e "$L8.holder" ] && echo kept || echo removed)
echo "pid $si dg8 since $(date '+%F %T') ticketed" > "$L8.holder"
s3=$(r8 status | grep '^the card:')
r8 down > /dev/null; g3=$([ -e "$L8.holder" ] && echo kept || echo removed)
kill "$si" 2> /dev/null; wait "$si" 2> /dev/null
want "$(grep -q "the card: no live holder - its holder line is STALE: pid $dead is gone" <<< "$s1" \
        && grep -q "the card: no live holder - its holder line is STALE: pid $si is now 'sleep', started after the hold's since" <<< "$s2" \
        && [ "$g2" = removed ] && grep -q "holder line was STALE" <<< "$d2" \
        && grep -q "the card: HELD by pid $si dg8 since" <<< "$s3" && [ "$g3" = kept ] && echo 1)" \
     "(8) rig.sh status: a gone pid and a reused one STALE, a live holder HELD; down removes only the STALE line ($s1 | $s2 | $g2 | $s3 | $g3)"
# (9) THE TARGETS OF WHAT rig.sh run RUNS, BUILT FIRST (URGENT #248: M2 ran a GPU fixture's row twice on a STALE binary): a
# toy ninja build (one executable, toyx, printing its source's version) with one ctest row; its source moves to v2 after the
# build - `rig.sh run -- ctest -R '^toy.row$'` and `rig.sh run -- sh <script> <toyx>` (an artefact handed to a script) each
# run v2, the rebuild said; a source that does not compile is REFUSED (exit 2), nothing run, no hold logged
B9=$T/b9; mkdir -p "$B9"
printf 'int main(void){ return puts("toyx v1") < 0; }\n' | sed 's/^/#include <stdio.h>\n/' > "$B9/toy.c"
printf 'rule C_COMPILER__toy\n  command = cc -c $in -o $out\nrule C_EXECUTABLE_LINKER__toy\n  command = cc $in -o $out\nbuild toy.o: C_COMPILER__toy %s/toy.c\nbuild toyx: C_EXECUTABLE_LINKER__toy toy.o\nbuild all: phony toyx\ndefault all\n' "$B9" > "$B9/build.ninja"
printf 'add_test(toy.row "%s/toyx")\n' "$B9" > "$B9/CTestTestfile.cmake"
ninja -C "$B9" > /dev/null 2>&1
sed -i 's/toyx v1/toyx v2/' "$B9/toy.c"; touch -d '+2 seconds' "$B9/toy.c"
printf '"$1"\n' > "$T/run9.sh"
"${JR[@]}" bash "$T/rt/scripts/rig.sh" up > /dev/null 2>&1
o9a=$(cd "$B9" && "${JR[@]}" bash "$T/rt/scripts/rig.sh" run dg9 -- ctest -R '^toy.row$' -V 2>&1)
sed -i 's/toyx v2/toyx v3/' "$B9/toy.c"; touch -d '+4 seconds' "$B9/toy.c"
o9b=$("${JR[@]}" bash "$T/rt/scripts/rig.sh" run dg9 -- sh "$T/run9.sh" "$B9/toyx" 2>&1)
echo 'int main(void){ return nope; }' > "$B9/toy.c"; touch -d '+6 seconds' "$B9/toy.c"
o9c=$("${JR[@]}" bash "$T/rt/scripts/rig.sh" run dg9c -- sh "$T/run9.sh" "$B9/toyx" 2>&1); r9c=$?
"${JR[@]}" bash "$T/rt/scripts/rig.sh" down > /dev/null 2>&1
want "$(grep -q 'toyx v2' <<< "$o9a" && grep -q 'built first: REBUILT' <<< "$o9a" && grep -q 'toyx v3' <<< "$o9b" \
        && grep -q -- "^slot build-run $T/rt --build .*/b9 -- nice -n 19 ionice -c 3 ninja -C .*/b9 toyx$" "$T/slot.log" \
        && [ $r9c = 2 ] && grep -q 'REFUSED: the targets of what it runs did not build' <<< "$o9c" && ! grep -q 'toyx v' <<< "$o9c" \
        && ! grep -q 'dg9c' "$T/lock7.holds" 2>/dev/null && echo 1)" \
     "(9) rig.sh run builds the targets of what it runs first, through the tree's build-run (buildserver/job.sh): the ctest row ran v2, the script's artefact v3, a broken source refused (exit $r9c) ($(grep -m1 'toyx v\|REFUSED' <<< "$o9a$o9b" | cut -c1-80))"
# (10) A LIVE SERVER WITH NO FILES IS TAKEN (SUGGESTIONS R16: rig.sh up judged a display by its two files; a live Xvfb whose
# /tmp files were cleaned still listens on its ABSTRACT socket): a fake X world whose unix-socket table names :60's abstract
# socket and holds no file of it - `rig.sh up` takes :61, `rig.sh up 60` is REFUSED (exit 2) naming the abstract socket
mkdir -p "$T/x10"; echo "0000000000000000: 00000002 00000000 00010000 0001 01 4242 @/tmp/.X11-unix/X60" > "$T/x10/.net-unix"
J10=(env PATH="$T/bin:$PATH" JAH_RIG_XDIR="$T/x10" JAH_CPUS=0 HOME="$T" JAH_GPU_LOCK="$T/lock10")
"${J10[@]}" bash "$T/rt/scripts/rig.sh" up 60 > "$T/r10a.out" 2>&1; r10a=$?
"${J10[@]}" bash "$T/rt/scripts/rig.sh" up > "$T/r10b.out" 2>&1; r10b=$?
"${J10[@]}" bash "$T/rt/scripts/rig.sh" down > /dev/null 2>&1
want "$([ $r10a = 2 ] && grep -q 'display :60 is taken .*abstract socket' "$T/r10a.out" && [ $r10b = 0 ] \
        && grep -q 'DISPLAY=:61 ' "$T/r10b.out" && echo 1)" \
     "(10) a display whose abstract socket is live is taken: up 60 exit $r10a, up took [$(grep -o 'DISPLAY=:[0-9]*' "$T/r10b.out")] (exit $r10b)"
# (5) fresh_home.sh: a home four deep, no build above it (no shared cache)
H="$T/h/o/m/e"; mkdir -p "$H"
DISPLAY=:0 sh "$SRC/irisgl/tests/support/fresh_home.sh" "$H" -- sh -c "touch '$T/ran0'" > "$T/f.out" 2>&1; rc=$?
want "$([ $rc = 2 ] && [ ! -e "$T/ran0" ] && grep -q 'fresh_home.sh: REFUSED (exit 2): DISPLAY=:0 is not a rig display' "$T/f.out" && echo 1)" \
     "(5) fresh_home.sh under DISPLAY=:0: exit $rc, its command not run"
env -u DISPLAY sh "$SRC/irisgl/tests/support/fresh_home.sh" "$H" -- sh -c "touch '$T/ran1'" > "$T/f1.out" 2>&1; rc=$?
want "$([ $rc = 0 ] && [ -e "$T/ran1" ] && echo 1)" "(5) ...with no DISPLAY its command runs (exit $rc)"
[ "$fails" = 0 ] && { echo "source.display_guard: PASSED"; exit 0; }
echo "source.display_guard: $fails FAILED"; exit 1
