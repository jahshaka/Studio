# session.sh — THE ONE VERDICT CHANNEL OF A SESSION ROW (TEST-COST-1 stage B2; the spec's DOMAIN RULES "THE ONE VERDICT
# CHANNEL" and "DECLARED VERDICTS"). A session is ONE row (the family's stem, `rtreflect.lag_law`) that runs several proofs
# in one process tree and reports each by its own name: the verdict `<row>.<v>` is the name the proof's old split row had
# (call 8). Its verdicts are declared at registration (`jah_gpu_row(<row> ... VERDICTS <v>...)`: the ctest property
# JAH_VERDICTS); scripts/gate_runlog.py records each declared verdict from the lines below - printed: its verdict; begun and
# never ended: CRASH (TIMEOUT when ctest killed the row); never begun: NOTRUN, which is never green.
# The lines are the pools' (tests/support/run_pool.py, gate_runlog.py `_ARM` / `_ARM_BEGIN`): no second format.
#   ARM-BEGIN <row>.<v>
#   ARM <row>.<v> PASS|FAIL <ms> [why]          <ms>: the verdict's own span by the shell's clock (its price, call 9)
#   ARM <row>.<v> NOTRUN 0 behind <row>.<u>     v needs u's product and u did not pass: v is not run
# ORDER: verdicts run in their declared order; a verdict that needs an earlier one's product is skipped behind it when that
# one did not pass (verdict_needs); an independent verdict runs after a FAIL.
# usage (bash; sourced):  . "<tests>/support/session.sh" <row>
#   verdict_run <v> <command...>   begin, run the command, end PASS on exit 0 else FAIL ("exit <rc>")
#   verdict_begin <v> / verdict_end <v> PASS|FAIL [why]   the same by hand, for a proof that is not one command
#   verdict_needs <v> <u>...       0 when every <u> passed; else prints v's NOTRUN behind the first that did not, returns 1
#   session_end                    prints `<row>: PASSED` or `<row>: FAILED (<n>)` (the row's last line) and exits 0 / 1;
#                                  a DECLARED verdict the script never reached is a FAIL of the session's own (jah_gpu_row
#                                  hands the declaration over as JAH_SESSION_VERDICTS, comma-separated: one source, the row's)
JAH_SESSION_ROW=${1:?session.sh: the session row}
declare -A JAH_SESSION_V=()   # <v> -> PASS | FAIL | NOTRUN
JAH_SESSION_ORDER=()
JAH_SESSION_T0=0

_jah_session_us() { local t=${EPOCHREALTIME/[.,]/}; echo "$t"; }

verdict_begin() {
    JAH_SESSION_ORDER+=("$1")
    echo "ARM-BEGIN $JAH_SESSION_ROW.$1"
    JAH_SESSION_T0=$(_jah_session_us)
}

verdict_end() {   # <v> PASS|FAIL [why]
    local v=$1 r=$2 ms
    shift 2
    case $r in PASS|FAIL) ;; *) echo "FAIL: session.sh: verdict_end $v '$r' (PASS or FAIL)"; r=FAIL ;; esac
    ms=$(( ($(_jah_session_us) - JAH_SESSION_T0) / 1000 ))
    JAH_SESSION_V[$v]=$r
    echo "ARM $JAH_SESSION_ROW.$v $r $ms${*:+ $*}"
}

verdict_run() {   # <v> <command...>
    local v=$1 rc
    shift
    verdict_begin "$v"
    "$@"
    rc=$?
    if [ $rc -eq 0 ]; then verdict_end "$v" PASS; else verdict_end "$v" FAIL "exit $rc"; fi
    return $rc
}

verdict_needs() {   # <v> <u>...
    local v=$1 u
    shift
    for u in "$@"; do
        if [ "${JAH_SESSION_V[$u]:-}" != PASS ]; then
            JAH_SESSION_ORDER+=("$v")
            JAH_SESSION_V[$v]=NOTRUN
            echo "ARM $JAH_SESSION_ROW.$v NOTRUN 0 behind $JAH_SESSION_ROW.$u"
            return 1
        fi
    done
    return 0
}

session_end() {
    local v n=0 d
    IFS=',' read -r -a d <<< "${JAH_SESSION_VERDICTS:-}"
    for v in "${d[@]}"; do
        if [ -n "$v" ] && [ -z "${JAH_SESSION_V[$v]:-}" ]; then
            JAH_SESSION_ORDER+=("$v")
            JAH_SESSION_V[$v]=FAIL
            echo "ARM $JAH_SESSION_ROW.$v FAIL 0 declared and never reached by the session's script"
        fi
    done
    for v in "${JAH_SESSION_ORDER[@]}"; do
        [ "${JAH_SESSION_V[$v]:-}" = PASS ] || n=$((n + 1))
    done
    [ ${#JAH_SESSION_ORDER[@]} -gt 0 ] || n=1   # a session that ran no verdict proves nothing
    if [ $n -eq 0 ]; then echo "$JAH_SESSION_ROW: PASSED"; exit 0; fi
    echo "$JAH_SESSION_ROW: FAILED ($n)"
    exit 1
}
