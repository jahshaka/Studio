#!/usr/bin/env bash
# grep_control.sh — THE CONTROL OF AN ABSENCE GREP (TEST-ARCHIVE-1 T5; CODING_RULES § 6: a ZERO pass carries an arm that
# must read ABOVE zero). A row that passes when its grep finds nothing cannot fail once the place it scans moves or its
# pattern stops matching the code's spelling: the scan then finds nothing for the wrong reason. Its control is the grep's
# TARGET: a pattern of the SAME shape that must still be FOUND, at the place the law allows it (the one door, the
# exempted file, the class head the row reads), in CODE (a line whose text starts with //, /* or * is a comment, not code).
#
#   sourced (a bash row, after its `cd` to the source root):
#     grep_control <row> <ERE> <min> <path>...   - returns 0 when every <path> exists and <ERE> matches at least <min>
#                                                  code lines under them; else prints "<row>: FAILED (1) - CONTROL ..." and
#                                                  returns 1 (the row exits 1: a row that cannot fail is red)
#   run (a python row):
#     bash grep_control.sh <source-root> <row> <ERE> <min> <path>...   - the same, from <source-root>; its exit code
grep_control() {
    local row="$1" ere="$2" min="$3"
    shift 3
    local p
    for p in "$@"; do
        if [ ! -e "$p" ]; then
            echo "$row: FAILED (1) - CONTROL: $p does not exist - the place this row scans moved, so its scan cannot fail"
            return 1
        fi
    done
    local n
    n=$(grep -rHnE -- "$ere" "$@" 2>/dev/null | grep -cvE '^[^:]*:[0-9]+:[[:space:]]*(//|/\*|\*)')
    if [ "$n" -lt "$min" ]; then
        echo "$row: FAILED (1) - CONTROL: /$ere/ matches $n code line(s) under $* (it must match at least $min) -"
        echo "    the target this row's absence grep is shaped after is gone or renamed, so the grep cannot fail"
        return 1
    fi
    echo "$row: control ok - /$ere/ matches $n code line(s) under $*"
    return 0
}

if [ "${BASH_SOURCE[0]}" = "$0" ]; then
    [ $# -ge 5 ] || { echo "usage: grep_control.sh <source-root> <row> <ERE> <min> <path>..."; exit 64; }
    cd "$1" || { echo "$2: FAILED (1) - CONTROL: no such root $1"; exit 1; }
    shift
    grep_control "$@"
    exit $?
fi
