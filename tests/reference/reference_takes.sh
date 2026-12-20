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
# FLOOR is refused here, never stored (`paths` raised by the factor it names). Per scene `paths` a pixel a batch and the
# CAP in batches (the take stops at its first doubling look - 32, 64, ... - that holds 99 % of the pure pixels at 0.5
# codes, or at the cap; unconverged there it is refused, never stored):
#   photon-room   the room's 0.1 m lamp 6 m up: ~0.7 hits at 2048 paths (S0A5's final read) - 48x: paths 3072; it
#                 converges at the first look (32 batches: 98,304 paths a pixel, ~15 s)
#   flat-mirror   the same shell and lamp, the checker and the mirror - paths 3072, CAP 6144 (18.9 M paths a pixel): the
#                 lamp's light through the mirror onto the floor (a caustic, lamp -> mirror -> floor, met by BRDF draws
#                 alone) holds 2/3 of the pixels still over 0.5 codes at 1024 batches; their 99th percentile SE / 0.5 code
#                 2.17 asks x4.71 = 4,830 batches (spikes/photon-s0s/m2/diag.txt; the lead's ruling 2026-12-19: traced to
#                 convergence once, never a refusal of the caustic): the look at 4096 short of it, the cap 6144 (~1 h)
# Each take's paths a pixel and its WALL time are printed (the lead's brief: minutes are fine).
# Exit: 0 every take stored; 1 a take refused (its line printed); 64 usage.
set -u
LAB=${1:-}; STORE=${2:-}; ONLY=${3:-}
[ -n "$LAB" ] && [ -n "$STORE" ] || { echo "usage: reference_takes.sh <jahlab> <store> [photon-room|flat-mirror]"; exit 64; }
[ -x "$LAB" ] || { echo "reference_takes: no jahlab at $LAB"; exit 64; }
mkdir -p "$STORE" || exit 1
WD=$(mktemp -d "${TMPDIR:-/tmp}/reference-takes-XXXX") || exit 1
rc=0
take() {   # <env> <file> <paths> <cap>
    [ -z "$ONLY" ] || [ "$ONLY" = "$1" ] || return 0
    printf 'fog off\nframes 2\nreference take %s/%s.jref se 0.5 cap %s paths %s\nquit\n' "$STORE" "$2" "$4" "$3" > "$WD/$2.lab"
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
take photon-room photon_room 3072 1024
take flat-mirror flat_mirror 3072 6144
rm -rf "${WD:?}"
echo "reference_takes: $([ $rc -eq 0 ] && echo PASSED || echo 'FAILED (1)')"
exit $rc
