#!/bin/bash
# warm_cold_rows.sh <rows-file> <deadline> <log-dir> - THE COLD ROWS' COMMANDS, EACH RUN ONCE UNCAPPED (URGENT #119 +
# #122, HARNESS-4; scripts/warm-app-cache.sh's cold-on boot runs it under the card's lock, the driver's cache ON):
# <rows-file> is <build>/tests/test-cold-rows.txt (tests/CMakeLists.txt _jah_cold_row: one row declared COLD a line,
# <row> TAB <working dir> TAB <env: VAR=value or -VAR, joined by 0x1F> TAB <exe> [TAB <arg>]...). Such a row makes its
# own cache: an engine row's every pipeline comes from the NVIDIA driver's PER-EXECUTABLE disk cache (after a shader
# change rq_reflect's ahead build alone took 117-121 s, BUGS-8's gdb); an app row keeps a cache keyed on the shaders
# (shader.async_after_open.seed: a 64-s boot when its seed is stale). The 60-s cap kills either and nothing is stored.
# Run here to its own end - the driver stores its compiles DURING the run (measured, #102b); the seed row makes its
# seed - so the rows then run warm under the cap. Each with its row's test tier (the env field), as ctest gives it.
# ONE ROW AT A TIME, EACH ITS OWN HOLD OF THE CARD (SHIP-CUT-2 0b, URGENT #155): the exes ran AT ONCE under one hold, and
# in photon-7's tree (2026-11-03 03:52) six of them - four full app boots: both seeds re-seeding, shadercache.app.cold,
# samples.cold_open.import - shared the card: .cold's prime died VK_ERROR_OUT_OF_DEVICE_MEMORY 35 s in (2.5 GB its own),
# the stamp was written over it, and the row then met a 4.5-MB driver cache and timed out at 60.11 s in every call. Every
# GPU row takes the whole card (irisgl/tests/cmake/vram_rows.cmake, #44), and so does a prime: each row's command runs alone,
# through scripts/gpu-exclusive.sh (--wait-max $JAH_COLD_WAIT, default 600; the Unreal session's holds fit between two
# rows), in its row's working directory as ctest runs it, bounded by <deadline> (the unix second the call's budget ends,
# read after ITS card wait - never the 60-s cap).
# EACH ROW JUDGED (one line each, the stamp's to write - scripts/warm-app-cache.sh): "PRIMED" when its run reached its own
# end GREEN - exit 0; a run red of its own law is run ONCE MORE, in its own hold, on the cache the first made, and that run is
# the verdict (TEST-COST-1 E1: a failed prime never stamps - the loop below says why); a SEED row (`--seed`) only when
# its own `--seed-check` then says fresh (the run carries JAH_COLD_PRIME=1: a seed row seeds only here, SHIP-CUT-2 0d). "NOT PRIMED" otherwise: killed at the call's end, a signal, the engine's own
# crash or device-loss line in its output (`Jahshaka crashed`, VK_ERROR_OUT_OF_DEVICE_MEMORY, VK_ERROR_DEVICE_LOST), or
# its builds ABANDONED: a run that ends with a ray build in flight stores NOTHING for it (the engine's join-free exit
# detaches it and prints `rayquery: the process end ABANDONED <n> ...`, irisgl OgreRayQuery.cpp abandonAhead; URGENT #255:
# engine.build_sets_live ended red with six reflection creates in flight and was stamped PRIMED) - the row must join its builds.
# THE CONTRACT: the line is read from the ROW's output, so a row whose command wraps the engine and keeps its stdout passes
# any line starting `rayquery: the process end ABANDONED` through to its own; source.abandon_line_pinned holds the engine's
# text and this grep, and runs every cold row that wraps the engine (found in the rows file, never a list) with a fake engine.
# A ROW THAT REQUIRES A FIXTURE GETS ITS SETUP FIRST (REDS-C5; lane A's find, spikes/shader-reds-2/triage-corrupt_layer.ceiling.txt:
# shadercache.corrupt_layer.ceiling, run alone, copied a cache its .cold had never made and exited 1, printing nothing): with
# JAH_COLD_CTEST_DIR (the build; scripts/warm-app-cache.sh sets it) a row's fixture setups are ctest's own
# (tests/support/cold_setups.py), run INSIDE the row's hold before its command, through ctest itself (`ctest -R ^(<setups>)$
# -FC .*`: their own setups included, no cleanup - the setup's product is what the row reads); a setup that fails leaves the
# row NOT PRIMED ("its fixture's setup FAILED": exit 1 below, the row named). Without the variable (a toy) none is looked for.
# EXIT: 0 every row run PRIMED; 1 a prime CRASHED, ABANDONED its builds, its fixture's setup FAILED or it ended RED on the cache it
# made (a defect: the row's own, never environmental); 75
# the card stayed held past a row's wait or the call's end came - the rows left are named and the next call primes them.
# THE STARTUP SEEDS' OWN FRESHNESS (URGENT #139): a seed row (its command `... --seed [--seed-dir <name>]`) keys its seed on
# the Studio build too (the app's global pass), so a Studio commit makes it stale while the cold-on stamp still holds:
#   warm_cold_rows.sh --stale-seeds <rows-file>  prints the seed rows whose `--seed-check` (the same command, ~0.2 s, no card)
#                                                says stale, one a line - scripts/warm-app-cache.sh's cold-on reads it;
#   JAH_COLD_ONLY="<row> ..." (the environment)  runs those rows alone (the stamp held: only the stale seeds re-seed, the
#                                                other cold rows' caches are this key's already).
set -u
each_row() {   # <rows-file> <fn>: fn row wd cmd... with the row's env applied (the env field), for every line
    local rows=$1 fn=$2 line row wd
    while IFS= read -r line; do
        [ -n "$line" ] || continue
        readarray -t -d $'\t' f < <(printf '%s' "$line")
        row=${f[0]}; wd=${f[1]}
        unsets=(-u JAHSHAKA_SHADER_CACHE_DIR -u __GL_SHADER_DISK_CACHE); sets=()
        readarray -t -d $'\x1f' ev < <(printf '%s' "${f[2]}")
        for e in "${ev[@]}"; do
            case "$e" in "") ;; -*) unsets+=(-u "${e#-}") ;; *) sets+=("$e") ;; esac
        done
        "$fn" "$row" "$wd" "${f[@]:3}"
    done < "$rows"
}
if [ "${1:-}" = "--stale-seeds" ]; then
    stale_check() {   # row wd cmd...: the row printed when its seed is stale
        local row=$1 wd=$2; shift 2
        local cmd=() a seedrow=0
        for a in "$@"; do [ "$a" = --seed ] && { a=--seed-check; seedrow=1; }; cmd+=("$a"); done
        [ "$seedrow" = 1 ] || return 0
        ( cd "$wd" 2>/dev/null && exec env "${unsets[@]}" "${sets[@]}" "${cmd[@]}" ) < /dev/null > /dev/null 2>&1 || echo "$row"
    }
    [ -s "${2:?rows file}" ] && each_row "$2" stale_check
    exit 0
fi
ROWS=${1:?rows file}; DEADLINE=${2:?deadline}; LOGS=${3:?log dir}
LOCK="$(cd "$(dirname "$0")/../.." && pwd)/scripts/gpu-exclusive.sh"; WAITMAX=${JAH_COLD_WAIT:-600}
mkdir -p "$LOGS"
[ -s "$ROWS" ] || { echo "warm_cold_rows: no cold rows ($ROWS)"; exit 0; }
crashed=0; again=0
SETUPS=""
if [ -n "${JAH_COLD_CTEST_DIR:-}" ] && ! SETUPS=$(python3 -I "$(dirname "$0")/cold_setups.py" "$JAH_COLD_CTEST_DIR" "$ROWS" 2> "$LOGS/cold-setups.err"); then
    # (FAIL CLOSED: a prime without its fixtures' setups is the defect a70cecaba fixed - never silently again)
    echo "warm_cold_rows: NOTHING PRIMED - the rows' fixture setups cannot be read: $(tail -1 "$LOGS/cold-setups.err")"
    exit 1
fi
PASSED=$'\n'   # THE SETUPS THAT PASSED IN THIS CALL (the re-read's ruling): a setup runs once a call - its own prime, or one ctest run
# A SETUP THAT IS ITSELF A COLD ROW IS PRIMED BEFORE ITS DEPENDENTS (REDS-C5, the lead's ruling): its prime warms its exe's
# private driver cache, so the dependents' setup runs (capped by ctest at the row's 60 s) meet it warm - in file order a
# dependent sorted before its setup (corrupt_layer.ceiling before .cold) ran that setup cold at every new key and failed.
FIRST=" $(printf '%s\n' "$SETUPS" | cut -f2 | tr '|' ' ' | tr '\n' ' ') "
ORDER=$(awk -F '\t' -v first="$FIRST" 'index(first, " " $1 " ")' "$ROWS"; awk -F '\t' -v first="$FIRST" '!index(first, " " $1 " ")' "$ROWS")
# THE ROW's DEATH IS READ BY ITS OWN SHELL, UNDER THE BOUND (TE-BOX-ROWS): how `timeout` relays a command killed by SIGTERM is
# its implementation's (GNU coreutils exits 143, uutils 0.8.0 exits 15: judge() read a crashed prime as red and ran it twice).
# bash waits for the row and gives a death by signal n as 128 + n, a plain exit either `timeout` passes on. The trap: at the
# bound the shell outlives the TERM its group gets, so the row has its --kill-after grace; --pdeathsig: when the shell is
# killed the row dies with it (uutils sends the KILL to its direct child alone, GNU to the group).
DEATH='trap : TERM; setpriv --pdeathsig KILL "$@"; exit $?'
hold() {   # <setups> <log>: the row's fixture setups, then its command bounded by the call's end, in ONE hold of the card; its exit
    local left_ w
    left_=$(( DEADLINE - $(date +%s) ))
    w=$(( left_ - ${JAH_COLD_MIN_LEFT:-30} )); [ "$w" -ge 1 ] || w=1; [ "$w" -le "$WAITMAX" ] || w=$WAITMAX
    ( cd "$wd" && exec env "${unsets[@]}" "${sets[@]}" JAH_COLD_PRIME=1 "$LOCK" --wait-max "$w" --label "warm-app-cache (cold-on: $row)${JAH_WARM_KEY:+ at $JAH_WARM_KEY}" \
          bash -c 'dl=$1; su=$2; cdir=$3; death=$4; shift 4
              if [ -n "$su" ]; then
                  echo "cold-setup: $su"
                  ctest --test-dir "$cdir" -R "^($(printf "%s" "$su" | sed "s/[.]/[.]/g"))\$" -FC ".*" --output-on-failure ||
                      { echo "cold-setup: FAILED (ctest exit $?)"; exit 1; }
              fi
              b=$(( dl - $(date +%s) )); [ "$b" -ge 1 ] || b=1; exec timeout --kill-after=10 "$b" bash -c "$death" row "$@"' \
          cold-bound "$DEADLINE" "$1" "${JAH_COLD_CTEST_DIR:-}" "$DEATH" "${cmd[@]}" ) < /dev/null > "$2" 2>&1
}
judge() {   # <log> <exit>: the run's class - held, setup, killed, crashed, abandoned, stale (a seed row's seed), red or green
    if [ "$2" = 75 ] && grep -q '^gpu-lock: the card stayed held' "$1"; then echo held
    elif grep -q '^cold-setup: FAILED' "$1"; then echo setup
    elif [ "$2" = 124 ] || [ "$2" = 137 ]; then echo killed
    elif grep -qE 'Jahshaka crashed|VK_ERROR_OUT_OF_DEVICE_MEMORY|VK_ERROR_DEVICE_LOST' "$1" || [ "$2" -ge 128 ]; then echo crashed
    elif gone=$(grep -m1 -oE '^rayquery: the process end ABANDONED [0-9]+' "$1" | grep -oE '[0-9]+$') && [ -n "$gone" ]; then echo abandoned
    elif [ "$seedrow" = 1 ] && ! ( cd "$wd" && exec env "${unsets[@]}" "${sets[@]}" "${chk[@]}" ) < /dev/null > /dev/null 2>&1; then echo stale
    elif [ "$2" != 0 ]; then echo red
    else echo green; fi
}
while IFS= read -r -u 3 line; do
    [ -n "$line" ] || continue
    readarray -t -d $'\t' f < <(printf '%s' "$line")   # empty fields kept (a tab is IFS whitespace: read would drop them)
    row=${f[0]}; wd=${f[1]}; cmd=("${f[@]:3}")
    if [ -n "${JAH_COLD_ONLY:-}" ] && ! printf '%s\n' $JAH_COLD_ONLY | grep -qxF "$row"; then
        echo "warm_cold_rows: $row: skipped (primed at this key)"; continue
    fi
    if [ "$again" = 1 ]; then echo "warm_cold_rows: $row: NOT RUN - left for the next call"; continue; fi
    left=$(( DEADLINE - $(date +%s) ))
    if [ "$left" -lt "${JAH_COLD_MIN_LEFT:-30}" ]; then   # (the knob: tooling.warm_cold_rows and warm_cold_calls toy bounds, seconds)
        echo "warm_cold_rows: $row: NOT RUN - the call's end (${left} s left): the next call primes it"; again=1; continue
    fi
    unsets=(-u JAHSHAKA_SHADER_CACHE_DIR -u __GL_SHADER_DISK_CACHE); sets=()   # env takes its -u options BEFORE any VAR=value
    readarray -t -d $'\x1f' ev < <(printf '%s' "${f[2]}")
    for e in "${ev[@]}"; do
        case "$e" in "") ;; -*) unsets+=(-u "${e#-}") ;; *) sets+=("$e") ;; esac
    done
    log="$LOGS/$row.log"; t0=$(date +%s); rm -f "$LOGS/$row.cold-run.log"
    all=$(printf '%s\n' "$SETUPS" | awk -F '\t' -v r="$row" '$1 == r { print $2 }')   # (its fixture setups, | joined)
    su=""; for s in ${all//|/ }; do case "$PASSED" in *$'\n'"$s"$'\n'*) ;; *) su="$su${su:+|}$s" ;; esac; done
    [ -n "$all" ] && [ -z "$su" ] && echo "warm_cold_rows: $row: its fixture's setup passed earlier in this call ($all) - run directly"
    seedrow=0; chk=(); for a in "${cmd[@]}"; do [ "$a" = --seed ] && { seedrow=1; a=--seed-check; }; chk+=("$a"); done
    ran_su=$su; hold "$su" "$log"; rc=$?; v=$(judge "$log" "$rc")
    first=""
    if [ "$v" = red ]; then
        # A PRIME's VERDICT IS ITS RUN ON THE CACHE IT MADE (TEST-COST-1 E1, the lead's brief: "a failed prime never stamps"):
        # a COLD row's law is read by its own run on its primed cache, so the prime's own run - the cold one - can end red of
        # that law while it stores its compiles: app.window_answers' "longest UI-thread stall 89365 ms" (the cold reflect
        # pipeline the render thread waited 89 s for; its law: under 500 ms on the primed driver cache) and
        # engine.build_sets_live's "(2) held ... 22 still in flight" (the reflection's 92-s cold create past its kCreateCap
        # frames) were stamped PRIMED red at every new key (landings 117, 122, 123: their 6-warm.out / cold-on logs) and no
        # stamp said the row is green on what it primed. Such a red run is followed by ONE more in its own hold, every
        # fixture setup again (the first run consumed their product: window_answers' virgin home), on the cache the first
        # made: THAT run is the prime's verdict - PRIMED only when it is green; red again, the row is red on its own primed
        # cache: NOT PRIMED, never stamped, the call exit 1 naming it (a defect: the row's own)
        first="exit $rc: $(grep -m1 -E '^FAIL|RESULT: [0-9]+ FAILURE' "$log")"
        mv -f "$log" "$LOGS/$row.cold-run.log"
        left=$(( DEADLINE - $(date +%s) ))
        if [ "$left" -lt "${JAH_COLD_MIN_LEFT:-30}" ]; then
            echo "warm_cold_rows: $row: NOT PRIMED - its cold run ended RED ($first) and the call's end came (${left} s left) before its run on the cache it made: the next call primes it"
            again=1; continue
        fi
        ran_su=$all; hold "$all" "$log"; rc=$?; v=$(judge "$log" "$rc")
    fi
    wall=$(( $(date +%s) - t0 ))
    waited=$(sed -n 's/^gpu-lock: waited \([0-9]*\)\(\.[0-9]*\)\{0,1\} s$/\1/p' "$LOGS/$row.cold-run.log" "$log" 2>/dev/null | awk '{ s += $1 } END { print s + 0 }')
    ran=$(( wall - waited ))
    case "$v" in
        held)
            echo "warm_cold_rows: $row: NOT RUN - $(grep -m1 '^gpu-lock: the card stayed held' "$log" | sed 's/^gpu-lock: //')"
            again=1; continue ;;
        setup)
            echo "warm_cold_rows: $row: NOT PRIMED - its fixture's setup FAILED (${first:+its run on the cache it made: }$ran_su, $(grep -m1 '^cold-setup: FAILED' "$log" |
                 sed 's/^cold-setup: FAILED (\(.*\))$/\1/')) after ${ran} s - its log $log"
            crashed=1 ;;
        killed)
            echo "warm_cold_rows: $row: NOT PRIMED - killed at the call's end after ${ran} s (exit $rc): the next call primes it"
            again=1 ;;
        crashed)
            bad=$(grep -m1 -oE 'Jahshaka crashed|VK_ERROR_OUT_OF_DEVICE_MEMORY|VK_ERROR_DEVICE_LOST' "$log")
            echo "warm_cold_rows: $row: NOT PRIMED - its run CRASHED (exit $rc${bad:+, $bad}) after ${ran} s - its log $log"
            crashed=1 ;;
        abandoned)
            echo "warm_cold_rows: $row: NOT PRIMED - its builds ABANDONED (exit $rc, $(grep -m1 -oE '^rayquery: the process end ABANDONED [0-9]+' "$log" | grep -oE '[0-9]+$') ray pipelines in flight at its end) after ${ran} s: nothing stored for them, the row must join its builds - its log $log"
            crashed=1 ;;
        stale)
            echo "warm_cold_rows: $row: NOT PRIMED - the seed is not fresh after its run (exit $rc, ${ran} s) - its log $log"
            crashed=1 ;;
        red)
            echo "warm_cold_rows: $row: NOT PRIMED - its run ended RED (exit $rc, on the cache it made) after ${ran} s: $(grep -m1 -E '^FAIL|RESULT: [0-9]+ FAILURE' "$log") - its cold run $first; its log $log"
            crashed=1 ;;
        *)
            # what PASSED in this call: the setups its hold ran (ctest's pass), and the row itself when it is a setup
            for s in ${all//|/ }; do PASSED="$PASSED$s"$'\n'; done
            case "$FIRST" in *" $row "*) PASSED="$PASSED$row"$'\n' ;; esac
            echo "warm_cold_rows: $row: PRIMED - its run ${ran} s (exit 0; the card's wait ${waited} s)${first:+; its cold run was RED ($first), its run on the cache it made green}" ;;
    esac
done 3< <(printf '%s\n' "$ORDER")
[ "$crashed" = 1 ] && exit 1
[ "$again" = 1 ] && exit 75
exit 0
