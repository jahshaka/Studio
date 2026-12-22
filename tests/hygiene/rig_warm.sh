#!/bin/bash
# tooling.rig_warm - A ROW RUN BY HAND GETS ITS WARM-UPS INSIDE THE HOLD, BEFORE IT (URGENT #261): scripts/row_boots.py, the ONE
# law of which warm-up boots a row needs (the lead's spec.sh asks it too), and its --warm step that rig.sh run puts inside the
# hold. A toy tree: the tree's row_boots.py, row_targets.py and gate_graph.py beside a FAKE warm-up (it logs its arguments and the
# cache root it was given, exits $TOY_WARM_RC) and a fake row-env.sh; a toy build whose CTestTestfile's rows log a line. No GPU,
# no app, no box root (JAH_SHADER_CACHE_ROOT unset unless a case sets it): the order is read from the one log.
#   (a) a cold engine row run by ctest: the warm-up asked for engine-off,engine-on at the tree's RECORDED root, then the row;
#   (b) a row of no class that seeds nothing: no warm-up, the row;
#   (c) a row that requires an app fixture: the fixture's boots (app-off,app-on);
#   (d) a warm-up that refuses (exit 2): the call ends 2, no row run;
#   (e) a HAND row (row-env.sh <build> <row> --run): its boots warmed, then row-env.sh;
#   (f) JAH_SHADER_CACHE_ROOT set but empty (a box with none) is passed as is, never replaced by the recorded root;
#   (g) the law's answer (row_boots.py <build>, rows on stdin): a COLD row cold-on alone, an unnamed row both pairs;
#   (h) rig.sh run wraps its command in the step (row_boots.py --warm);
#   (k) a cold row's cold-on is asked for the cold rows the run reaches alone (--cold-of; REDS-C2: one row primed all 37);
#   (p) a command that names NO row (a measuring script) gets both boot pairs at the build its words name, no cold-on, and
#       says so (SERVER-UPG-7's final read: it got none - fresh_home.sh --warm refuses a cold cache);
#   (m) a RELATIVE ctest --test-dir names its rows (warmed and built), a selection that cannot be read is REFUSED;
#   (n) a RELATIVE direct binary path builds its target; a program path that resolves to nothing is REFUSED;
#   (o) a long call BUILDS the warm-up's binaries BEFORE its hold (row_boots.py --build-first; the lead's ruling 27 (b)) and its
#       warm-up inside the hold builds nothing (JAH_BUILT_FIRST=1);
#   (q) so does a long call of a script that names no row (the both pairs (p) warms: their binaries built before the hold);
#   (l) rig.sh run --short warms BEFORE its hold (row_boots.py --warm-only): the short hold's span is the row alone; a long
#       call's warm-up stays inside its hold; a refusing warm-up asks no hold.
#   (r) no CPU set: rig.sh cpus is REFUSED, naming box.sh check and running nothing.
# Red once with the step removed (spikes/lane-c/red-once/tooling.rig_warm.txt); (l) red once on the rig.sh and row_boots.py
# before it (spikes/rig-short-warm-1/red-once/tooling.rig_warm.txt).
# usage: rig_warm.sh <the tree's scripts directory>
set -u
S=${1:?scripts dir}
T=$(mktemp -d "${TMPDIR:-/tmp}/rig-warm.XXXXXX")
trap 'rm -rf "$T"' EXIT
export HOME="$T"
unset DISPLAY JAH_SHADER_CACHE_ROOT TOY_WARM_RC CTEST_PARALLEL_LEVEL
fails=0
ok() { echo "  ok   $1"; }
bad() { echo "  FAIL $1"; fails=$((fails + 1)); }
mkdir -p "$T/tree/scripts" "$T/b/tests"
cp "$S/row_boots.py" "$S/row_targets.py" "$S/gate_graph.py" "$T/tree/scripts/"
L=$T/log
printf '#!/bin/bash\necho "warm $* root=${JAH_SHADER_CACHE_ROOT-unset}" >> "%s"\necho "${JAH_BUILT_FIRST-unset}" > "%s"\nexit "${TOY_WARM_RC:-0}"\n' "$L" "$T/bf" > "$T/tree/scripts/warm-app-cache.sh"
printf '#!/bin/bash\necho "row-env $2" >> "%s"\n' "$L" > "$T/tree/scripts/row-env.sh"
chmod +x "$T/tree/scripts/warm-app-cache.sh" "$T/tree/scripts/row-env.sh"
row() { printf 'add_test(%s "/bin/sh" "-c" "echo row-%s >> %s")\n' "$1" "$1" "$L"; }
{ row e1; echo 'set_tests_properties(e1 PROPERTIES JAH_CLASS "engine")'
  row p1
  row s1; echo 'set_tests_properties(s1 PROPERTIES JAH_CLASS "app" FIXTURES_SETUP "fa")'
  row a1; echo 'set_tests_properties(a1 PROPERTIES FIXTURES_REQUIRED "fa")'
  row c1; echo 'set_tests_properties(c1 PROPERTIES JAH_CLASS "engine")'; } > "$T/b/CTestTestfile.cmake"
printf 'c1\tits own cold cache\n' > "$T/b/tests/test-cold-rows.txt"
echo "$T/store" > "$T/b/tests/.shadercache-root"
RB=$T/tree/scripts/row_boots.py
go() { : > "$L"; (cd "$T/b" && python3 "$RB" --warm -- "$@" > "$T/out" 2>&1); }
log() { tr '\n' '|' < "$L"; }

go ctest -R '^e1$'; rc=$?
[ $rc = 0 ] && [ "$(log)" = "warm $T/b --only engine-off,engine-on root=$T/store|row-e1|" ] \
    && ok "(a) a cold engine row: engine-off,engine-on warmed at the recorded root, then the row" \
    || bad "(a) rc $rc, log '$(log)' (want the warm-up, then row-e1) $(tr '\n' '|' < "$T/out")"
go ctest -R '^p1$'; rc=$?
[ $rc = 0 ] && [ "$(log)" = "row-p1|" ] && ok "(b) a row that needs no boot: no warm-up asked" || bad "(b) rc $rc, log '$(log)'"
go ctest -R '^a1$'; rc=$?
[ $rc = 0 ] && [ "$(log)" = "warm $T/b --only app-off,app-on root=$T/store|row-s1|row-a1|" ] \
    && ok "(c) a row requiring an app fixture: the fixture's app-off,app-on, then the setup and the row" \
    || bad "(c) rc $rc, log '$(log)'"
export TOY_WARM_RC=2; go ctest -R '^e1$'; rc=$?; unset TOY_WARM_RC
[ $rc = 2 ] && [ "$(log)" = "warm $T/b --only engine-off,engine-on root=$T/store|" ] && grep -q "no row run" "$T/out" \
    && ok "(d) a refusing warm-up: exit 2, no row run" || bad "(d) rc $rc, log '$(log)' $(tr '\n' '|' < "$T/out")"
go "$T/tree/scripts/row-env.sh" "$T/b" e1 --run; rc=$?
[ $rc = 0 ] && [ "$(log)" = "warm $T/b --only engine-off,engine-on root=$T/store|row-env e1|" ] \
    && ok "(e) a hand row (row-env.sh --run): its boots warmed, then the row" || bad "(e) rc $rc, log '$(log)'"
export JAH_SHADER_CACHE_ROOT=; go ctest -R '^e1$'; rc=$?; unset JAH_SHADER_CACHE_ROOT
[ $rc = 0 ] && [ "$(log)" = "warm $T/b --only engine-off,engine-on root=|row-e1|" ] \
    && ok "(f) a root set but empty is passed as is (a box with none)" || bad "(f) rc $rc, log '$(log)'"
j=$(printf 'c1\nzz\n' | python3 "$RB" "$T/b")
python3 -c 'import json,sys; d=json.loads(sys.argv[1]); sys.exit(0 if d["rows"]["c1"]==["cold-on"] and d["rows"]["zz"]==["app-off","app-on","engine-off","engine-on"] and d["boots"]==["app-off","app-on","engine-off","engine-on","cold-on"] else 1)' "$j" \
    && ok "(g) the law: a COLD row cold-on alone, an unnamed row both pairs, in the warm-up's order" || bad "(g) $j"
go ctest -R '^c1$'; rc=$?
[ $rc = 0 ] && [ "$(log)" = "warm $T/b --only cold-on --cold-of c1 root=$T/store|row-c1|" ] \
    && ok "(k) a COLD row run by ctest: cold-on asked for THAT row alone (--cold-of c1), never every cold row" \
    || bad "(k) rc $rc, log '$(log)' (want cold-on --cold-of c1, then row-c1)"
mkdir -p "$T/b/bin" && : > "$T/b/bin/jahlab" && printf 'default all\n' > "$T/b/build.ninja"
go sh -c "echo script-ran >> $L" "$T/b/bin/jahlab"; rc=$?
[ $rc = 0 ] && [ "$(log)" = "warm $T/b --only app-off,app-on,engine-off,engine-on root=$T/store|script-ran|" ] \
    && grep -q "names no row (no ctest, no row-env.sh): both boot pairs warmed for $T/b, no cold-on" "$T/out" \
    && ok "(p) a script that names no row: both boot pairs at its jahlab's build, no cold-on, said" \
    || bad "(p) rc $rc, log '$(log)' $(tr '\n' '|' < "$T/out")"
rm -rf "$T/b/bin" "$T/b/build.ninja"
grep -q 'row_boots.py" --warm -- ' "$S/rig.sh" && ok "(h) rig.sh run puts the step inside its hold" || bad "(h) rig.sh has no row_boots.py --warm"
# (l) A SHORT HOLD HOLDS ONLY ITS ROW (LANE-R-TOOLS-2; P1-NRC1-S5: a cold warm-up inside a `--short 60` hold held the card 111 s):
# the tree's rig.sh run on a FAKE X server (a script named Xvfb on PATH, its lock files in a private JAH_RIG_XDIR) and a FAKE lock
# (gpu-exclusive.sh logging the hold's begin and end around its command) - `--short 60` on a cold engine row: the warm-up, THEN
# the hold holding the row alone; a long call (the control): the hold, the warm-up and the row inside it; `--short` with a
# refusing warm-up: its exit, no hold asked, no row
mkdir -p "$T/tree/scripts" "$T/x" "$T/bin"; cp "$S/rig.sh" "$T/tree/scripts/"
printf '#!/bin/bash\nwhile [ "$#" -gt 0 ]; do case "$1" in --label) shift 2; break ;; *) shift ;; esac; done\necho hold-begin >> "%s"; "$@"; rc=$?; echo hold-end >> "%s"; exit $rc\n' "$L" "$L" > "$T/tree/scripts/gpu-exclusive.sh"
printf '%s\n' '#!/bin/bash' 'n=${1#:}; d=${JAH_RIG_XDIR:?}' 'printf "%10d\n" $$ > "$d/.X$n-lock"; mkdir -p "$d/.X11-unix"; : > "$d/.X11-unix/X$n"' \
    'trap '"'"'rm -f "$d/.X$n-lock" "$d/.X11-unix/X$n"; exit 0'"'"' TERM' 'while [ -e "$d/.X$n-lock" ]; do sleep 0.2; done' > "$T/bin/Xvfb"   # (its end: rig down, else the toy's rm of $T)
chmod +x "$T/tree/scripts/gpu-exclusive.sh" "$T/bin/Xvfb"
rig() { PATH=$T/bin:$PATH JAH_RIG_XDIR=$T/x JAH_CPUS=$(taskset -pc $$ | sed 's/.*: //; s/[-,].*//') "$T/tree/scripts/rig.sh" "$@"; }
rig up > "$T/up.out" 2>&1 || bad "(l) rig.sh up on the fake server: $(tr '\n' '|' < "$T/up.out")"
: > "$L"; rig run toy-short --short 60 -- "$T/tree/scripts/row-env.sh" "$T/b" e1 --run > "$T/out" 2>&1; rc=$?
[ $rc = 0 ] && [ "$(log)" = "warm $T/b --only engine-off,engine-on root=$T/store|hold-begin|row-env e1|hold-end|" ] \
    && ok "(l) --short on a cold row: the warm-up BEFORE the hold, the hold's span the row alone" \
    || bad "(l) --short: rc $rc, log '$(log)' (want the warm-up, then hold-begin|row-env e1|hold-end) $(tr '\n' '|' < "$T/out")"
: > "$L"; rig run toy-long -- "$T/tree/scripts/row-env.sh" "$T/b" e1 --run > "$T/out" 2>&1; rc=$?
[ $rc = 0 ] && [ "$(log)" = "hold-begin|warm $T/b --only engine-off,engine-on root=$T/store|row-env e1|hold-end|" ] \
    && ok "(l) a long call (control): the warm-up inside its hold, before the row" || bad "(l) long: rc $rc, log '$(log)' $(tr '\n' '|' < "$T/out")"
: > "$L"; TOY_WARM_RC=2 rig run toy-short2 --short 60 -- "$T/tree/scripts/row-env.sh" "$T/b" e1 --run > "$T/out" 2>&1; rc=$?
[ $rc = 2 ] && [ "$(log)" = "warm $T/b --only engine-off,engine-on root=$T/store|" ] \
    && ok "(l) --short with a refusing warm-up: exit 2, no hold asked, no row" || bad "(l) --short refused: rc $rc, log '$(log)' $(tr '\n' '|' < "$T/out")"
rig down > /dev/null 2>&1; read -r xp _ 2> /dev/null < "$T/tree/rig-xvfb.pid" && kill "$xp" 2> /dev/null   # (down kept it: its recorded pid)
# (m) A RELATIVE --test-dir NAMES ITS ROWS (RLH1-S3, 2026-12-04: `rig.sh run -- ctest --test-dir build-linux -R ...` built nothing
# and warmed nothing - row_targets' ctest -N ran IN the test dir with --test-dir again, <dir>/<dir>, no rows - and the card
# measured a STALE jahlab): from the toy's root, `ctest --test-dir b -R '^e1$'` - its warm-up asked, then the row; and
# row_targets.py --ensure on a build with build.ninja: the rows' targets built (ninja's own answer: current), and a selection
# whose rows cannot be read REFUSED (exit 2, named), never run on unchecked binaries.
: > "$L"; (cd "$T" && python3 "$RB" --warm -- ctest --test-dir b -R '^e1$' > "$T/out" 2>&1); rc=$?
[ $rc = 0 ] && [ "$(log)" = "warm $T/b --only engine-off,engine-on root=$T/store|row-e1|" ] \
    && ok "(m) ctest --test-dir <relative>: its rows read, the warm-up asked, then the row" || bad "(m) --test-dir b: rc $rc, log '$(log)' $(tr '\n' '|' < "$T/out")"
# THE BUILD's WIDTH (BUILD-PLACE-1, RULINGS 20): the tree's buildserver/job.sh is a STUB here (a toy never reads the live box) -
# it logs its call and runs the command it is given; (m) and (n) build through it: `build-run <tree> --build <b> -- nice ...
# ninja -C <b> <targets>`
mkdir -p "$T/tree/buildserver"; SL=$T/slot.log
printf '#!/bin/bash\necho "slot $*" >> "%s"\nwhile [ $# -gt 0 ] && [ "$1" != -- ]; do shift; done\nshift\nexec "$@"\n' "$SL" > "$T/tree/buildserver/job.sh"
ens() { (cd "$T" && python3 "$T/tree/scripts/row_targets.py" --ensure -- "$@"); }
printf 'rule t\n  command = touch $out\nbuild stamp: t\nbuild all: phony stamp\ndefault all\n' > "$T/b/build.ninja"
ens ctest --test-dir b -R '^e1$' > "$T/en1.out" 2>&1; e1=$?
ens ctest --test-dir b -R '^nope$' > "$T/en2.out" 2>&1; e2=$?
rm -f "$T/b/build.ninja" "$T/b/stamp" "$T/b/.ninja_log" "$T/b/.row-targets.pickle"
[ $e1 = 0 ] && grep -q '^row_targets: the targets of what it runs (1: all) built first: REBUILT' "$T/en1.out" \
    && grep -q "^slot build-run $T/tree --build .*/b -- nice -n 19 ionice -c 3 ninja -C .*/b all\$" "$SL" \
    && [ $e2 = 2 ] && grep -q "^row_targets: REFUSED (exit 2): the rows .ctest --test-dir b -R ^nope\$. selects in $T/b cannot be read" "$T/en2.out" \
    && ok "(m) --ensure with a relative --test-dir: the rows' targets built through the tree's build-run (buildserver/job.sh; all: REBUILT); rows that cannot be read REFUSED, nothing run" \
    || bad "(m) --ensure: rc $e1/$e2 $(tr '\n' '|' < "$T/en1.out") $(tr '\n' '|' < "$T/en2.out") slot: $(tr '\n' '|' < "$SL" 2> /dev/null)"
# (n) A RELATIVE DIRECT BINARY PATH IS BUILT FIRST (LAB-PATHS-1, the lead's ruling 12; REDS-C8: `rig.sh run` of a relative
# binary path ran it STALE - row_targets looked up absolute words only): from the toy's root, `--ensure -- b/bin/toolx --x`
# builds its target toolx (a phony edge names the artefact, as CMake writes; ninja: REBUILT); a program path that resolves
# to nothing is REFUSED (exit 2, named),
# never run unchecked. (red on row_targets before: (n) nothing built, exit 0 - the stale binary would have run)
mkdir -p "$T/b/bin"; : > "$T/b/bin/toolx"
printf 'rule t\n  command = touch $out\nbuild bin/toolx: t\nbuild toolx: phony bin/toolx\nbuild all: phony toolx\ndefault all\n' > "$T/b/build.ninja"
: > "$SL"; ens b/bin/toolx --x > "$T/en3.out" 2>&1; e3=$?
ens b/bin/nosuch --x > "$T/en4.out" 2>&1; e4=$?
rm -rf "$T/b/build.ninja" "$T/b/bin" "$T/b/.ninja_log" "$T/b/.row-targets.pickle"
[ $e3 = 0 ] && grep -q '^row_targets: the targets of what it runs (1: toolx) built first: REBUILT' "$T/en3.out" \
    && grep -q "^slot build-run $T/tree --build .*/b -- nice -n 19 ionice -c 3 ninja -C .*/b toolx\$" "$SL" \
    && [ $e4 = 2 ] && grep -q "^row_targets: REFUSED (exit 2): the program .b/bin/nosuch. resolves to nothing from $T" "$T/en4.out" \
    && ok "(n) --ensure with a RELATIVE binary path: its target built (toolx: REBUILT); a program path that resolves to nothing REFUSED, nothing run" \
    || bad "(n) --ensure: rc $e3/$e4 $(tr '\n' '|' < "$T/en3.out") $(tr '\n' '|' < "$T/en4.out")"
# (o) A BUILD NEVER RUNS INSIDE THE CARD's HOLD (the lead's ruling 27 (b), FINAL-READ-641a4a2b9.md R1: the warm-up rig.sh run
# asks inside its hold built the app and jahlab there - a build place asked, on a full box waited for, the card held and idle):
# a long call on a cold engine row - what the warm-up keys on and boots (the toy build's jahlab and the startup pass's
# generated id, not made yet; 4B.6: never the app, which no engine boot runs) built through the tree's
# build-run (its stub buildserver/job.sh logging `slot` in the order log) BEFORE hold-begin; the warm-up inside the hold is told
# JAH_BUILT_FIRST=1.
# (red on rig.sh and row_boots.py before: the hold first, no build before it, the warm-up told nothing -
# spikes/build-place-1/red-once/tooling.rig_warm.build_first.txt)
mkdir -p "$T/b/bin"; : > "$T/b/bin/Jahshaka"; : > "$T/b/bin/jahlab"
printf '#!/bin/bash\necho slot >> "%s"\nwhile [ $# -gt 0 ] && [ "$1" != -- ]; do shift; done\nshift\nexec "$@"\n' "$L" > "$T/tree/buildserver/job.sh"
printf 'rule t\n  command = touch $out\nbuild bin/Jahshaka: t\nbuild Jahshaka: phony bin/Jahshaka\nbuild bin/jahlab: t\nbuild jahlab: phony bin/jahlab\nbuild generated/jah_startup_pass_id.h: t\nbuild JahStartupPassId: phony generated/jah_startup_pass_id.h\nbuild all: phony Jahshaka jahlab\ndefault all\n' > "$T/b/build.ninja"
mkdir -p "$T/b/generated"; printf 'JahStartupPassId=%s\nall=%s\n' "$T/b/generated/jah_startup_pass_id.h" "$T/b/generated/jah_startup_pass_id.h" > "$T/b/built_from_artefacts.txt"
rig up > "$T/up.out" 2>&1 || bad "(o) rig.sh up on the fake server: $(tr '\n' '|' < "$T/up.out")"
: > "$L"; rm -f "$T/bf"; rig run toy-long-built -- "$T/tree/scripts/row-env.sh" "$T/b" e1 --run > "$T/out" 2>&1; rc=$?
rig down > /dev/null 2>&1; read -r xp _ 2> /dev/null < "$T/tree/rig-xvfb.pid" && kill "$xp" 2> /dev/null
[ -f "$T/b/generated/jah_startup_pass_id.h" ] && pass_id=made || pass_id=absent
rm -rf "$T/b/build.ninja" "$T/b/bin" "$T/b/generated" "$T/b/built_from_artefacts.txt" "$T/b/.ninja_log" "$T/b/.row-targets.pickle"
[ $rc = 0 ] && [ $pass_id = made ] && [ "$(log)" = "slot|hold-begin|warm $T/b --only engine-off,engine-on root=$T/store|row-env e1|hold-end|" ] \
    && [ "$(cat "$T/bf" 2> /dev/null)" = 1 ] && grep -q "the warm-up's binaries, before the hold - the targets of what it runs (2: JahStartupPassId, jahlab) built first: REBUILT" "$T/out" \
    && ok "(o) a long call of an engine row: jahlab and the startup pass's id, not the app, built through the tree's build-run BEFORE the hold; the warm-up inside it told JAH_BUILT_FIRST=1 (builds nothing)" \
    || bad "(o) build first: rc $rc, log '$(log)' bf '$(cat "$T/bf" 2> /dev/null)' $(tr '\n' '|' < "$T/out" | cut -c1-400)"
# (q) A LONG CALL OF A SCRIPT THAT NAMES NO ROW BUILDS ITS WARM-UP's BINARIES BEFORE THE HOLD (SERVER-UPG-7's FINAL-READ-e0d94e83e:
# --warm gave it both pairs under JAH_BUILT_FIRST=1 while --build-first found no boots and built nothing - a stale jahlab booted
# and the store stamped at the new app's key, URGENT #248): a script whose words name only the tree's root (rig.sh's own target
# ensure builds nothing for it) - the tree's own build-linux's Jahshaka and jahlab built through build-run BEFORE hold-begin,
# then both pairs warmed inside the hold told JAH_BUILT_FIRST=1, then the script.
# (red on e0d94e83e's row_boots.py: no slot before the hold - spikes/server-upg-7/red-once/tooling.rig_warm.q.txt)
O=$T/tree/build-linux; mkdir -p "$O/bin"; : > "$O/bin/Jahshaka"; : > "$O/bin/jahlab"
printf 'rule t\n  command = touch $out\nbuild bin/Jahshaka: t\nbuild Jahshaka: phony bin/Jahshaka\nbuild bin/jahlab: t\nbuild jahlab: phony bin/jahlab\nbuild all: phony Jahshaka jahlab\ndefault all\n' > "$O/build.ninja"
rig up > "$T/up.out" 2>&1 || bad "(q) rig.sh up on the fake server: $(tr '\n' '|' < "$T/up.out")"
: > "$L"; rm -f "$T/bf"; rig run toy-long-script -- sh -c "echo script-ran >> $L" "$T/tree" > "$T/out" 2>&1; rc=$?
rig down > /dev/null 2>&1; read -r xp _ 2> /dev/null < "$T/tree/rig-xvfb.pid" && kill "$xp" 2> /dev/null
rm -rf "$O"
[ $rc = 0 ] && [ "$(log)" = "slot|hold-begin|warm $O --only app-off,app-on,engine-off,engine-on root=unset|script-ran|hold-end|" ] \
    && [ "$(cat "$T/bf" 2> /dev/null)" = 1 ] && grep -q "the warm-up's binaries, before the hold - the targets of what it runs (2: Jahshaka, jahlab) built first: REBUILT" "$T/out" \
    && ok "(q) a long call of a script that names no row: the tree's build-linux's Jahshaka and jahlab built BEFORE the hold; both pairs warmed inside it, told JAH_BUILT_FIRST=1" \
    || bad "(q) script build first: rc $rc, log '$(log)' bf '$(cat "$T/bf" 2> /dev/null)' $(tr '\n' '|' < "$T/out" | cut -c1-400)"
# (i) THE LAW BY CLASS (#134's toy, moved here with the law from the lead's spec.py, URGENT #261): an engine row the engine pair,
# an app row the app pair, a COLD row cold-on alone, a classless row none - unless it seeds a shared cache (fresh_home.sh --warm:
# the app's; --cache engine: the engine's) or names a boot (JAH_BOOTS); an unknown class both pairs; a row the listing lacks both
python3 -I - "$T/tree/scripts" "$T/bi" <<'P' && ok "(i) the law by class: engine, app, COLD, classless, seeding, JAH_BOOTS, unknown and unlisted rows each ask exactly their boots" || bad "(i) the law by class"
import json, os, subprocess, sys; sys.path.insert(0, sys.argv[1]); import row_boots as R
b = sys.argv[2]; os.makedirs(os.path.join(b, "tests"))
open(os.path.join(b, "tests", "test-cold-rows.txt"), "w").write("c.cold\t/x\t\tsh\n")
row = lambda n, cls=None, cmd=("sh",), boots=None: {"name": n, "command": list(cmd), "properties":
    ([{"name": "JAH_CLASS", "value": cls}] if cls else []) + ([{"name": "JAH_BOOTS", "value": boots}] if boots else [])}
doc = {"tests": [row("e.one", "engine"), row("a.one", "app"), row("c.cold", "engine"), row("n.one"), row("d.one", boots="app-off"),
                 row("s.app", cmd=("sh", "fresh_home.sh", "--warm", "h")), row("s.eng", cmd=("sh", "fresh_home.sh", "--warm", "--cache", "engine")),
                 row("u.one", "weird")]}
rb = R.row_boots(b, doc)
E, A = ("engine-off", "engine-on"), ("app-off", "app-on")
assert [R.boots_for([r], rb) for r in ("e.one", "a.one", "c.cold", "n.one", "d.one", "s.app", "s.eng")] == \
    [E, A, ("cold-on",), (), ("app-off",), A, E], rb
assert R.boots_for(["u.one"], rb) == A + E and R.boots_for(["gone"], rb) == A + E and R.boots_for(["e.one", "a.one"], rb) == A + E
P
# (j) A ROW NEEDS THE BOOTS OF THE ROWS ctest RUNS WITH IT (ROUGH-LOBE-HISTORY-1's feature end, 2026-11-22: an app row pulled a COLD
# seed two fixtures away): k.use (app) requires kh, set up by k.home (no class) which requires ks, set up by k.seed (COLD); k.tidy
# (engine) cleans kh up - k.use asks every boot; k.home and the seed cold-on; a row beside them with no fixture its own pair
python3 -I - "$T/tree/scripts" "$T/bk" <<'P' && ok "(j) a row asks the boots of every row ctest runs with it - its fixtures' setup and cleanup rows, transitively" || bad "(j) the fixture closure"
import os, sys; sys.path.insert(0, sys.argv[1]); import row_boots as R
b = sys.argv[2]; os.makedirs(os.path.join(b, "tests"))
open(os.path.join(b, "tests", "test-cold-rows.txt"), "w").write("k.seed\t/x\t\tsh\n")
P_ = lambda n, v: {"name": n, "value": v}
doc = {"tests": [{"name": "k.use", "command": ["sh"], "properties": [P_("JAH_CLASS", "app"), P_("FIXTURES_REQUIRED", ["kh"])]},
                 {"name": "k.home", "command": ["sh"], "properties": [P_("FIXTURES_SETUP", ["kh"]), P_("FIXTURES_REQUIRED", ["ks"])]},
                 {"name": "k.seed", "command": ["sh"], "properties": [P_("JAH_CLASS", "app"), P_("FIXTURES_SETUP", ["ks"])]},
                 {"name": "k.tidy", "command": ["sh"], "properties": [P_("JAH_CLASS", "engine"), P_("FIXTURES_CLEANUP", ["kh"])]},
                 {"name": "k.alone", "command": ["sh"], "properties": [P_("JAH_CLASS", "app")]}]}
rb = R.row_boots(b, doc)
assert rb["k.use"] == R.BOOTS and rb["k.home"] == ("cold-on",) and rb["k.seed"] == ("cold-on",), rb
assert rb["k.alone"] == R.APP_BOOTS and R.boots_for(["k.use"], rb) == R.BOOTS, rb
# ...and its cold-on primes the cold rows it reaches, two fixtures away included - none for a row that reaches none (k)
assert R.cold_of(b, ["k.use"], doc) == ["k.seed"] and R.cold_of(b, ["k.alone"], doc) == [], R.cold_of(b, ["k.use"], doc)
P
# (r) A REFUSAL RUNS NOTHING (its remedy once stood in backticks inside double quotes: the refusal RAN box.sh check, which writes
# box data): a stand-in for the lead's tool under the toy's HOME, no CPU set
mkdir -p "$T/Developer/scripts/lead"; printf '#!/bin/bash\necho ran >> "%s"\n' "$L" > "$T/Developer/scripts/lead/box.sh"
chmod +x "$T/Developer/scripts/lead/box.sh"; : > "$L"
JAH_CPUS= JAH_LOCAL_ROOT="$T/none" bash "$S/rig.sh" cpus > "$T/out" 2>&1; rc=$?
[ $rc = 2 ] && [ -z "$(log)" ] && grep -q "no CPU set.*box.sh check writes it" "$T/out" \
    && ok "(r) no CPU set: refused, box.sh check named and not run" || bad "(r) rc $rc, log '$(log)' $(tr '\n' '|' < "$T/out")"
[ $fails = 0 ] && { echo "tooling.rig_warm: PASSED"; exit 0; }
echo "tooling.rig_warm: FAILED ($fails)"; exit 1
