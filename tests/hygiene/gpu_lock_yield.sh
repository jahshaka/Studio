#!/bin/bash
# tooling.gpu_lock_yield - A LONG HOLD OF MANY ROWS PASSES THE CARD AT ITS ROW BOUNDARIES (URGENT #262): scripts/gpu-exclusive.sh's
# yield door (--yield) under scripts/rig_rows.py (what rig.sh run wraps a ctest in), on PRIVATE locks (JAH_GPU_LOCK in a scratch
# dir; no GPU: the rows are a toy CTestTestfile's bash commands). Every wait is on an EVENT - a row's line in the log, a ticket in
# the queue, a go-file the toy writes - each bounded (20 s), never a wall margin:
#   (a) THE YIELD: a long hold runs rows r1, r2; while r1 runs a LATER long (W2) and then a short (S, within every credit) queue;
#       at the boundary S takes the card and the hold takes it back BEFORE W2 - the grants r1 S r2 W2; the hold's HOLD line for
#       <n>.y1, its DONE lines paired, its end line "passed by 1 short hold(s)";
#   (b) THE LAW: with no allowance (JAH_GPU_PASS_ALLOW_S=0, the toy allowance) the short has no credit - no yield: r1 r2 W2 S;
#   (c) A FIXTURE's ROWS ARE ONE CHUNK: f1 (FIXTURES_SETUP FX) and f2 (FIXTURES_REQUIRED FX) - S never runs between them: f1 f2 S;
#   (d) A BACKGROUND HOLD YIELDS TO ANY WAITER (WORKFLOW-REDESIGN-1 S2B): a --background hold of r1, r2; while r1 runs a LONG W2
#       queues (no credit asked): at the boundary W2 takes the card and the hold takes it back after - r1 W2 r2; its HOLD lines'
#       class `background`, its re-entry <n>.b.y1; (e) its CONTROL: the same hold with nobody waiting - r1 r2, no yield segment.
#   (f) A SERVER CARD JOB IS NEVER ONE PIECE (BUILD-SERVER-1 S3): --output-junit chunks like any run - each chunk its junit,
#       merged into the one file after the last.
# Red once with the door removed (spikes/lane-c/red-once/tooling.gpu_lock_yield.txt): (a) read r1 r2 S W2.
# usage: gpu_lock_yield.sh <the tree's scripts/gpu-exclusive.sh>
set -u
W=${1:?gpu-exclusive.sh}
RR=$(dirname "$W")/rig_rows.py
T=$(mktemp -d "${TMPDIR:-/tmp}/gpu-lock-yield.XXXXXX")
trap 'rm -rf "$T"' EXIT
export HOME="$T"
unset DISPLAY JAH_GPU_LOCK_HELD JAH_GPU_HOLD JAH_GPU_YIELD JAH_GPU_PLACE JAH_GPU_CALLER CTEST_PARALLEL_LEVEL
fails=0
ok() { echo "  ok   $1"; }
bad() { echo "  FAIL $1"; fails=$((fails + 1)); }
until_ok() {   # <what> <test command...>: wait for an event, 200 x 0.1 s at most
    local what=$1 i; shift
    for i in $(seq 200); do "$@" && return 0; sleep 0.1; done
    echo "  (no event in 20 s: $what)"; return 1
}
ticket_of() { grep -qs " $2\$" "$1.q"/[0-9]*; }   # <lock> <label>: its ticket is in the queue
cat > "$T/row.sh" <<'EOF'
#!/bin/bash
# <log> <name> [<go-file>]: the row's line, then (a go-file) the row runs until the toy writes it
echo "$2" >> "$1"
[ -z "${3:-}" ] && exit 0
for i in $(seq 200); do [ -e "$3" ] && exit 0; sleep 0.1; done
exit 1
EOF
build() {   # <dir> <log> <go>: r1 (runs until <go>), r2
    mkdir -p "$1"
    printf 'add_test(r1 "/bin/bash" "%s" "%s" "r1" "%s")\nadd_test(r2 "/bin/bash" "%s" "%s" "r2")\n' \
        "$T/row.sh" "$2" "$3" "$T/row.sh" "$2" > "$1/CTestTestfile.cmake"
}
scene() {   # <lock> <build> <log> <go> [<env words...>]: the long hold of rows, then W2 (long) and S (short) queue while row 1 runs
    local m=$1 b=$2 g=$3 go=$4; shift 4
    env "$@" JAH_GPU_LOCK="$m" "$W" --label L python3 "$RR" -- ctest --test-dir "$b" > "$m.L.out" 2>&1 &
    until_ok "row 1 of L" grep -qs . "$g"
    env "$@" JAH_GPU_LOCK="$m" "$W" --label W2 sh -c "echo W2 >> '$g'" > /dev/null 2>&1 &
    until_ok "W2's ticket" ticket_of "$m" W2
    env "$@" JAH_GPU_LOCK="$m" "$W" --short 5 --label S sh -c "echo S >> '$g'" > /dev/null 2>&1 &
    until_ok "S's ticket" ticket_of "$m" S
    touch "$go"
    wait
}
# (a) and (b) side by side, each on its own lock
build "$T/ba" "$T/ga" "$T/goa"; build "$T/bb" "$T/gb" "$T/gob"
scene "$T/ma" "$T/ba" "$T/ga" "$T/goa" &
scene "$T/mb" "$T/bb" "$T/gb" "$T/gob" JAH_GPU_PASS_ALLOW_S=0 &
# (c) a fixture's two rows
mkdir -p "$T/bc"
printf '%s\n' "add_test(f1 \"/bin/bash\" \"$T/row.sh\" \"$T/gc\" \"f1\" \"$T/goc\")" \
    "set_tests_properties(f1 PROPERTIES FIXTURES_SETUP FX)" \
    "add_test(f2 \"/bin/bash\" \"$T/row.sh\" \"$T/gc\" \"f2\")" \
    "set_tests_properties(f2 PROPERTIES FIXTURES_REQUIRED FX)" > "$T/bc/CTestTestfile.cmake"
(
    JAH_GPU_LOCK="$T/mc" "$W" --label L python3 "$RR" -- ctest --test-dir "$T/bc" > "$T/mc.L.out" 2>&1 &
    until_ok "row f1" grep -qs . "$T/gc"
    JAH_GPU_LOCK="$T/mc" "$W" --short 5 --label S sh -c "echo S >> '$T/gc'" > /dev/null 2>&1 &
    until_ok "S's ticket (c)" ticket_of "$T/mc" S
    touch "$T/goc"
    wait
) &
# (d) a background hold and a long waiter; (e) the background hold alone
build "$T/bd" "$T/gd" "$T/god"; build "$T/be" "$T/ge" "$T/goe"
(
    JAH_GPU_LOCK="$T/md" "$W" --background --label B python3 "$RR" -- ctest --test-dir "$T/bd" > "$T/md.B.out" 2>&1 &
    until_ok "row 1 of B" grep -qs . "$T/gd"
    JAH_GPU_LOCK="$T/md" "$W" --label W2 sh -c "echo W2 >> '$T/gd'" > /dev/null 2>&1 &
    until_ok "W2's ticket (d)" ticket_of "$T/md" W2
    touch "$T/god"
    wait
) &
(
    JAH_GPU_LOCK="$T/me" "$W" --background --label B python3 "$RR" -- ctest --test-dir "$T/be" > "$T/me.B.out" 2>&1 &
    until_ok "row 1 of B (e)" grep -qs . "$T/ge"
    touch "$T/goe"
    wait
) &
wait
ga=$(tr '\n' ' ' < "$T/ga"); gb=$(tr '\n' ' ' < "$T/gb"); gc=$(tr '\n' ' ' < "$T/gc")
[ "$ga" = "r1 S r2 W2 " ] && ok "(a) the long hold passed the card to the waiting short at its row boundary and took it back before the later long: $ga" \
    || bad "(a) the grants '$ga' (want r1 S r2 W2) - L said: $(tr '\n' '|' < "$T/ma.L.out")"
h=$(grep -cP '^HOLD\t\d{12}\.y1\t\d+\t\S+\t[0-9.]+\tL\tlong$' "$T/ma.holds"); d=$(grep -c '^DONE' "$T/ma.holds"); dy=$(grep -cP '^DONE\t\d{12}\.y1\t' "$T/ma.holds")
[ "$h" = 1 ] && [ "$d" = 4 ] && [ "$dy" = 1 ] && grep -q '^rig.sh: passed by 1 short hold(s)' "$T/ma.L.out" \
    && ok "(a) its hold log: HOLD <n>.y1 for L, every hold's DONE (4), the last segment's paired; its end line: $(grep '^rig.sh: passed' "$T/ma.L.out")" \
    || bad "(a) the hold log: HOLD .y1 $h (want 1), DONE $d (want 4), DONE .y1 $dy (want 1); end line: $(grep '^rig.sh: passed' "$T/ma.L.out")"
[ "$gb" = "r1 r2 W2 S " ] && ok "(b) no allowance, no yield: $gb" || bad "(b) the grants '$gb' (want r1 r2 W2 S)"
[ "$gc" = "f1 f2 S " ] && ok "(c) a fixture's rows are one chunk: $gc" || bad "(c) the grants '$gc' (want f1 f2 S)"
gd=$(tr '\n' ' ' < "$T/gd"); ge=$(tr '\n' ' ' < "$T/ge")
hb=$(grep -cP '^HOLD\t\d{12}\.b\t\d+\t\S+\t[0-9.]+\tB\tbackground$' "$T/md.holds"); hy=$(grep -cP '^HOLD\t\d{12}\.b\.y1\t\d+\t\S+\t[0-9.]+\tB\tbackground$' "$T/md.holds")
[ "$gd" = "r1 W2 r2 " ] && [ "$hb" = 1 ] && [ "$hy" = 1 ] \
    && ok "(d) a background hold gave the card to a waiting LONG at its row boundary and took it back after: $gd; HOLD <n>.b and <n>.b.y1, class background" \
    || bad "(d) the grants '$gd' (want r1 W2 r2), HOLD .b $hb .b.y1 $hy (want 1 1) - B said: $(tr '\n' '|' < "$T/md.B.out")"
[ "$ge" = "r1 r2 " ] && [ "$(grep -c '\.y[0-9]' "$T/me.holds")" = 0 ] && [ "$(grep -c '^HOLD' "$T/me.holds")" = 1 ] \
    && ok "(e) the control: a background hold with nobody waiting never yields: $ge, one HOLD line" \
    || bad "(e) the control: '$ge' (want r1 r2), holds: $(tr '\t\n' ' |' < "$T/me.holds")"
# (f) A SERVER CARD JOB IS NEVER ONE PIECE (BUILD-SERVER-1 S3: its `card` job adds --output-junit to a ctest): a hold of three rows
# with --output-junit runs them in three chunks (the yield door between them), each chunk's junit merged into the one file -
# three test cases, tests="3", no chunk file left (red on b6a4b6396: --output-junit made the run ONE piece)
mkdir -p "$T/bf"
printf 'add_test(%s "/bin/bash" "%s" "%s" "%s")\n' f1 "$T/row.sh" "$T/gf" f1 f2 "$T/row.sh" "$T/gf" f2 f3 "$T/row.sh" "$T/gf" f3 \
    > "$T/bf/CTestTestfile.cmake"
JAH_GPU_LOCK="$T/mf" "$W" --label J python3 "$RR" -- ctest --test-dir "$T/bf" --output-junit "$T/f.xml" > "$T/mf.J.out" 2>&1; rf=$?
nf=$(python3 -I -c 'import sys, xml.etree.ElementTree as E; r = E.parse(sys.argv[1]).getroot(); print(len(r.findall("testcase")), r.get("tests"))' "$T/f.xml" 2> /dev/null)
[ $rf = 0 ] && grep -q '^rig.sh: 3 rows in 3 chunk(s)' "$T/mf.J.out" && [ "$nf" = "3 3" ] && ! ls "$T"/f.xml.* > /dev/null 2>&1 \
    && ok "(f) --output-junit is no reason for one piece: 3 rows in 3 chunks, their junit merged (3 cases, tests=3), no chunk file left" \
    || bad "(f) rc $rf, cases/tests '$nf' (want '3 3'), J said: $(tr '\n' '|' < "$T/mf.J.out")"
if [ "$fails" = 0 ]; then echo "tooling.gpu_lock_yield: PASSED"; else echo "tooling.gpu_lock_yield: FAILED ($fails)"; exit 1; fi
