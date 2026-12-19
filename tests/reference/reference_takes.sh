#!/bin/bash
# reference_takes.sh <jahlab> <store> [scene] - THE STORED TAKES of the referee's measure rows (PHOTON-REBUILD S0 b1; the
# lead's ruling of 2026-12-19: the takes live in the box's store, the box-local root's reference/, reached by the rows only
# through the injected JAH_REFERENCE_STORE; run as ONE `card` job; a row never takes):
#   buildserver/job.sh submit <tree> card -- bash tests/reference/reference_takes.sh build-linux/bin/jahlab <the box's reference store>
# Each scene's take is traced ONCE at the measure rows' own view (the environment's stop, 256 x 256, its world's height
# fog off: the referee refuses fog) and stored as
# <store>/<file>.jref with its KEY and its ENVIRONMENT (labreference.h THE FILE): a row compares against it while the
# scene, the kernel and the box are the ones it was taken of, and is refused by name otherwise.
# THE PATHS (the hit-count floor, src/referee/referencelaw.h OUTSIDE): a sized lamp met by its BRDF draws fewer than ~30
# times a pixel breaks OUTSIDE's Gaussian premise; the take prints its forecast (`LAB REFERENCE hits`) and a take UNDER THE
# FLOOR is refused here, never stored (`paths` raised by the factor it names). Per scene `paths` a pixel a batch over the
# 32-batch first look (the SE target 0.5 codes is met long before):
#   photon-room   the room's 0.1 m lamp 6 m up: ~0.7 hits at 2048 paths (S0A5's final read) - 48x: paths 3072 (98,304)
#   flat-mirror   the same shell and lamp, the checker and the mirror: the same lamp - paths 3072
# Each take's paths a pixel and its WALL time are printed (the lead's brief: minutes are fine).
# Exit: 0 every take stored; 1 a take refused (its line printed); 64 usage.
set -u
LAB=${1:-}; STORE=${2:-}; ONLY=${3:-}
[ -n "$LAB" ] && [ -n "$STORE" ] || { echo "usage: reference_takes.sh <jahlab> <store> [photon-room|flat-mirror]"; exit 64; }
[ -x "$LAB" ] || { echo "reference_takes: no jahlab at $LAB"; exit 64; }
mkdir -p "$STORE" || exit 1
WD=$(mktemp -d "${TMPDIR:-/tmp}/reference-takes-XXXX") || exit 1
rc=0
take() {   # <env> <file> <paths>
    [ -z "$ONLY" ] || [ "$ONLY" = "$1" ] || return 0
    printf 'fog off\nframes 2\nreference take %s/%s.jref se 0.5 cap 1024 paths %s\nquit\n' "$STORE" "$2" "$3" > "$WD/$2.lab"
    local t0 t1 out
    t0=$(date +%s%N)
    "$LAB" --headless --no-stdin --size 256x256 --data-root "$WD/data" --env "$1" --script "$WD/$2.lab" > "$WD/$2.log" 2>&1
    local x=$?
    t1=$(date +%s%N)
    out=$(grep -E '^LAB (REFERENCE|REFUSED|FAILED|SCRIPT)' "$WD/$2.log")
    echo "$out" | sed "s/^/  $2: /"
    if [ $x -ne 0 ] || ! echo "$out" | grep -q '^LAB REFERENCE TAKE '; then
        echo "TAKE $1: REFUSED (jahlab exit $x)"; rc=1; return
    fi
    if echo "$out" | grep -q 'UNDER THE FLOOR'; then
        rm -f "$STORE/$2.jref"
        echo "TAKE $1: REFUSED - under the hit-count floor (raise its paths by the factor named): not stored"; rc=1; return
    fi
    echo "TAKE $1: stored $STORE/$2.jref - $(echo "$out" | grep -o '([0-9]* paths a pixel)'), $(( (t1 - t0) / 1000000 )) ms wall"
}
take photon-room photon_room 3072
take flat-mirror flat_mirror 3072
rm -rf "${WD:?}"
echo "reference_takes: $([ $rc -eq 0 ] && echo PASSED || echo 'FAILED (1)')"
exit $rc
