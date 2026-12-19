#!/bin/bash
# reference_measure.sh <jahlab> <work dir> <env> <file> <term> - ONE REFERENCE MEASURE ROW (PHOTON-REBUILD S0 b1; the lead's
# ruling of 2026-12-19 "HOW THE REFEREE JUDGES PHOTON": in S0 the reference comparisons of Photon land as MEASURE rows -
# the full check and on demand, never gating a landing - printing their LAW triples as PHOTON's BASELINE; each LAW outside
# its bar is a (finding) in SPECS/OPEN_REDS.md naming its row and the stage that rebuilds its part, and that stage turns the
# row into a gating one (its exit law E2)).
# The environment at its stop, 256 x 256 (the stored take's view), its world's height fog OFF (`fog off`: the referee
# traces no fog and refuses a fogged scene by name - the take is of the same fogless scene), the engine's own picture of the term shown FIRST
# (`photon off|diffuse|reflections`: the whole picture, the opaque surfaces' indirect diffuse alone, their specular
# environment alone - labreference.cpp showTerm) so the scene rests once, then `rest` (THE SCENE SETTLED, the engine's own
# predicate; bound 3000 frames) and `reference compare <store>/<file>.jref <term>`: the view's linear radiance, three takes
# 5 x the gather's published history apart, against the stored take by the one law (src/referee/referencelaw.h) - the LAW
# lines ref.<file>.<term>.<r|g|b>.bias / .outside / .null / .structure / .se_ref / .pure (+ .hits / .hits_floor) printed
# for the record. The row's verdict is every judged law held (the lab's own: a law outside its bar fails the run).
# THE STORE is the box's, reached ONLY through the injected JAH_REFERENCE_STORE (CODING_RULES § 6: a test never reads the
# live box): unset, a missing take, a stale key or another environment REFUSES the row by name - never green by default,
# never a take inside a row - naming the command that takes it.
set -u
LAB=${1:?jahlab}; WD=${2:?work dir}; ENV=${3:?env}; FILE=${4:?file}; TERM_=${5:?term}
ROW="reference.$FILE.$TERM_"
TAKE="buildserver/job.sh submit <tree> card -- bash tests/reference/reference_takes.sh build-linux/bin/jahlab ~/Developer/local/reference $ENV"
verdict() { echo "$ROW: $1"; exit "$2"; }
STORE=${JAH_REFERENCE_STORE:-}
[ -n "$STORE" ] || { echo "REFUSED: no reference store - JAH_REFERENCE_STORE is not set (the box's store is injected, never read)"; verdict "FAILED (1)" 1; }
[ -f "$STORE/$FILE.jref" ] || { echo "REFUSED: no stored take $STORE/$FILE.jref - take it: $TAKE"; verdict "FAILED (1)" 1; }
case "$TERM_" in whole) VIEW=off ;; indirect_d) VIEW=diffuse ;; indirect_s) VIEW=reflections ;;
    *) echo "REFUSED: the engine has no picture of $TERM_ alone"; verdict "FAILED (1)" 1 ;; esac
rm -rf "$WD"; mkdir -p "$WD"
printf 'fog off\nphoton %s\nrest 3000\nreference compare %s/%s.jref %s\nquit\n' "$VIEW" "$STORE" "$FILE" "$TERM_" > "$WD/row.lab"
"$LAB" --headless --no-stdin --size 256x256 --data-root "$WD/data" --env "$ENV" --script "$WD/row.lab" > "$WD/row.log" 2>&1
rc=$?
grep -E '^(LAW |LAB (REST|REFERENCE|REFUSED|FAILED|SCRIPT))' "$WD/row.log"
if grep -q -E '^LAB (REFUSED|FAILED) reference: .*(no take|stale|another environment|not a jref)' "$WD/row.log"; then
    echo "REFUSED: the stored take does not answer this scene, kernel or box - take it again: $TAKE"
fi
rm -rf "$WD/data"
[ $rc -eq 0 ] && verdict PASSED 0
verdict "FAILED (1)" 1
