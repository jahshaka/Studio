#!/usr/bin/env bash
#
# source.mirror_prune — A BUILD's MEDIA IN bin/ IS A MIRROR OF ITS SOURCE SET (TEST-ARCHIVE-1, the lead's ruling
# 2026-12-03). cmake/CopyResources.cmake copies app/ and scenes/ beside the binary with `copy_directory`, which only ever
# adds: the retired scenes/Showroom.zip stayed in bin/scenes/ of every build made before its removal, and
# ProjectManager::sampleNames() (it lists bin/scenes/*.zip) kept offering it. cmake/MirrorPrune.cmake runs first and removes
# what the source no longer has.
#
# THE TOY (its tree is its own: a scratch source set and a scratch copy made here, nothing of the box read): the copy step
# exactly as CopyResources.cmake runs it (MirrorPrune.cmake, then copy_directory) over a copy that holds three entries
# the source dropped (a sample whose name has a space, a file in a kept directory, a whole directory) beside the two the
# source keeps. THE LAW: after the step the copy holds exactly the source's files. THE CONTROL: before it, the copy holds
# the three dropped entries (a zero would prove nothing). And CopyResources.cmake runs the prune before its copy.
#
# $1 = the repo root, $2 = the cmake binary
set -u
ROOT="${1:?usage: mirror_prune.sh <source-root> <cmake>}"
CMAKE="${2:?usage: mirror_prune.sh <source-root> <cmake>}"
fail=0
say() { echo "$1"; }
D=$(mktemp -d) || { echo "source.mirror_prune: FAILED (1) - no scratch directory"; exit 1; }
trap 'rm -rf "${D:?}"' EXIT
mkdir -p "$D/src/sub" "$D/dst/sub" "$D/dst/gone"
printf 'a' > "$D/src/Mirror Room.zip"; printf 'b' > "$D/src/sub/kept.png"
cp "$D/src/Mirror Room.zip" "$D/dst/"; cp "$D/src/sub/kept.png" "$D/dst/sub/"
printf 'x' > "$D/dst/Showroom 2.zip"; printf 'y' > "$D/dst/sub/old.png"; printf 'z' > "$D/dst/gone/x.txt"

listing() { (cd "$1" && find . -mindepth 1 | sort); }
before=$(listing "$D/dst" | grep -c -E '^\./(Showroom 2\.zip|sub/old\.png|gone)$')
if [ "$before" = 3 ]; then
    say "  ok: the control - the copy holds the 3 entries the source dropped before the step"
else
    say "  FAIL: the control - the copy holds $before of the 3 dropped entries before the step"; fail=1
fi

# THE STEP, as CopyResources.cmake runs it
"$CMAKE" -DSRC="$D/src" -DDST="$D/dst" -P "$ROOT/cmake/MirrorPrune.cmake" || { say "  FAIL: MirrorPrune.cmake exited $?"; fail=1; }
"$CMAKE" -E copy_directory "$D/src" "$D/dst" || { say "  FAIL: copy_directory exited $?"; fail=1; }

if [ "$(listing "$D/src")" = "$(listing "$D/dst")" ]; then
    say "  ok: after the step the copy holds exactly the source's files ($(listing "$D/dst" | tr '\n' ' '))"
else
    say "  FAIL: the copy is not the source's mirror - left: $(listing "$D/dst" | tr '\n' ' ')"; fail=1
fi

# ...and the build's own step runs the prune before its copy
cr="$ROOT/cmake/CopyResources.cmake"
p=$(grep -n -F -- '-P ${PROJECT_SOURCE_DIR}/cmake/MirrorPrune.cmake' "$cr" | head -1 | cut -d: -f1)
c=$(grep -n -F -- '-E copy_directory' "$cr" | head -1 | cut -d: -f1)
if [ -n "$p" ] && [ -n "$c" ] && [ "$p" -lt "$c" ]; then
    say "  ok: CopyResources.cmake prunes (:$p) before it copies (:$c)"
else
    say "  FAIL: CopyResources.cmake does not run MirrorPrune.cmake before its copy_directory (prune :${p:-none}, copy :${c:-none})"
    fail=1
fi

if [ $fail = 0 ]; then echo "source.mirror_prune: PASSED"; else echo "source.mirror_prune: FAILED (1)"; fi
exit $fail
