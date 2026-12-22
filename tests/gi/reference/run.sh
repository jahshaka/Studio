#!/bin/bash
# GATHER-TRUTH-1 stage 0: build the lobe-true reference generator and write the scenes' data files (run by hand, never a
# row; the lobe Form B: lobe.h on irisgl/lab/ggx_albedo.h; the dense solves linalg.h, no third-party).
#   run.sh [outdir]          the data files (CPUs 10-19): pair_feedback.ref, pair_small_feedback.ref, box_feedback.ref,
#                            room_bounce_series.ref, mirror_room.ref
#   run.sh check [outdir]    + the convergence's check level, the angular check, the unfolded solve, the separable
#                            lobe and the Monte Carlo cross-checks (their paths read Es from lobe.h's cosine table,
#                            its error printed beside their sigma)
#   (every run also writes mirror_room.ref: gi.mirror_closed_form's room by a seeded trace on the exact lobe)
# CPU only, CPUs 10-19 at nice 19 (the card is never touched). Every CHECK line is printed to <outdir>/run.log.
set -u
here=$(cd "$(dirname "$0")" && pwd)
check=0
if [ "${1:-}" = "check" ]; then check=1; shift; fi
out=${1:-$here}
root=$(cd "$here/../../.." && pwd)
mkdir -p "$out"
work=$(mktemp -d)
log=$out/run.log
: > "$log"
cpu="taskset -c 10-19 nice -n 19"
export OMP_NUM_THREADS=10
sha=$(cat "$here"/lobe.h "$here"/quad.h "$here"/expand.h "$here"/pair.h "$here"/box.h "$here"/linalg.h "$here"/ref_cells.h "$here"/lobe_reference.cpp "$root"/irisgl/lab/ggx_albedo.h | sha256sum | cut -c1-16)
echo "sources sha256 $sha" | tee -a "$log"
$cpu g++ -O3 -march=native -fopenmp -std=c++20 -I"$root" "$here"/lobe_reference.cpp -o "$work"/lobe_reference
status=$?
if [ $status -ne 0 ]; then echo "BUILD FAILED"; exit 1; fi
bin=$work/lobe_reference
L0="--p 5 --grade 3 --ng 6 --mmax 4 --tol 1e-3"
L1="--p 6 --grade 5 --ng 10 --first 0.5 --mmax 8 --tol 1e-4"
L2="--p 8 --grade 6 --ng 14 --first 0.25 --mmax 8 --tol 1e-4"
LA="--p 6 --grade 5 --ng 10 --first 0.5 --mmax 12 --tol 1e-5"

# THE PAIR
$cpu "$bin" pair --out "$out"/pair_feedback.ref --sha "$sha" $([ $check = 1 ] && echo mc 200000000) >> "$log" 2>&1
# THE SMALL PAIR (GATHER-TRUTH-1 stage 4: a small bright inner, the gather's NEE row): r1 0.1 m, E1 10, the outer's
# albedo 0.9 (the row's door passes: N 67 at the operator's radius 0.902, against 348 at the base outer's 0.98)
$cpu "$bin" pair --r1 0.1 --E1 10 --rho2 0.9 --row gi.feedback_facing_pair.small --out "$out"/pair_small_feedback.ref --sha "$sha" >> "$log" 2>&1
# THE BOXES: the closed box (E 0.1, rho 0.9; Epic's cell) and bounce_series' room (E 1, rho 0.5; High/Epic's and Low/Medium's)
box() {
    local name=$1 scene=$2; shift 2
    $cpu "$bin" box --quiet --lambert "$@" >> "$log" 2>&1
    $cpu "$bin" box --quiet $L0 "$@" --out "$work/$name.L0" >> "$log" 2>&1
    $cpu "$bin" box --quiet $L1 "$@" --out "$work/$name.L1" >> "$log" 2>&1
    local extra=""
    if [ $check = 1 ]; then
        $cpu "$bin" box --quiet $L2 "$@" --out "$work/$name.L2" >> "$log" 2>&1
        $cpu "$bin" box --quiet $LA "$@" --out "$work/$name.LA" >> "$log" 2>&1
        $cpu "$bin" box --quiet $L0 "$@" --nofold --out "$work/$name.NF" >> "$log" 2>&1
        $cpu "$bin" box --quiet --separable $L1 "$@" >> "$log" 2>&1
        python3 "$here"/compare.py "$work/$name.L0" "$work/$name.L1" "$name L0 -> L1 (the bound)" >> "$log"
        python3 "$here"/compare.py "$work/$name.L1" "$work/$name.L2" "$name L1 -> L2 (the check level)" >> "$log"
        python3 "$here"/compare.py "$work/$name.L1" "$work/$name.LA" "$name L1 -> the lobe's terms mMax 12, tol 1e-5" >> "$log"
        python3 "$here"/compare.py "$work/$name.L0" "$work/$name.NF" "$name the fold -> the six walls unfolded (L0)" >> "$log"
        extra="$work/$name.L2"
    fi
    python3 "$here"/make_ref.py "$work/$name.L0" "$work/$name.L1" "$out/$name.ref" "$sha" "$scene" $extra >> "$log"
}
box box_feedback "gi.feedback_closed_box part box: the sealed 8 x 4 x 8 m box, every inner face E 0.1, albedo 0.9, roughness 1, no sky" \
    --E 0.1 --rho 0.9 --cells 0.078125
box room_bounce_series "gi.bounce_series' room: the sealed 8 x 4 x 8 m box, every inner face E 1, albedo 0.5, roughness 1, no sky (the main and the operator's arms)" \
    --E 1 --rho 0.5 --cells 0.078125,0.15625
if [ $check = 1 ]; then $cpu "$bin" boxmc 100000000 >> "$log" 2>&1; fi
# THE MIRROR ROOM (gi.mirror_closed_form): its grid means and its skin cells at High's cascade-0 cell
$cpu "$bin" mirror --grid 32768 --cell 8192 --C 0.078125 --out "$out"/mirror_room.ref --sha "$sha" >> "$log" 2>&1
grep -E "CHECK|CELLS|wrote|cells:|lobe n  96 nphi 512|SEPARABLE|L\* =|GRID|SKIN|MIRROR" "$log"
rm -rf "$work"
