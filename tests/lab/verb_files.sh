#!/bin/bash
# lab.verb_files (LAB-PATHS-1, the lead's ruling 13; REDS-C8: `colourpick <file>` wrote into the Studio tree - the process's cwd -
# an untracked file that stamps the build dirty) - A VERB's FILE IS THE DATA ROOT's AND EXISTS ONLY WHEN THE VERB ANSWERED: one
# session on photon-contact at 320x180, run from an EMPTY working directory:
#   (1) `colourpick` and `histdump` whose check fails (their arms off: no ring, no history copy): each its LAB FAILED line, and
#       NO file - neither in the cwd nor under the data root (the file was opened before the check: an empty one was left);
#   (2) the CONTROL that writes: `sideshares ss.txt` answers (LAB SIDESHARES) and its file is <data root>/ss.txt, never the cwd's;
#   (3) the cwd holds nothing at the end.
# usage: verb_files.sh <jahlab> <work dir>
set -u
LAB=${1:?jahlab}; WD=${2:?work dir}
[ -n "${DISPLAY:-}" ] || { echo "FAIL: no DISPLAY (the rig's)"; exit 1; }
rm -rf "$WD"; mkdir -p "$WD/cwd"
printf 'frames 2\ntry colourpick cp.txt\ntry histdump hd.txt\nsideshares ss.txt\nquit\n' > "$WD/v.lab"
(cd "$WD/cwd" && "$LAB" --headless --no-stdin --size 320x180 --data-root "$WD/data" --env photon-contact --script "$WD/v.lab") \
    > "$WD/v.log" 2>&1
rc=$?
grep -E '^LAB (FAILED|SIDESHARES|TRY|SCRIPT STOPPED|END)' "$WD/v.log" | sed 's/^/  /'
fail=0
[ "$rc" = 0 ] || { echo "FAIL: the session exited $rc"; fail=1; }
grep -q '^LAB FAILED colourpick: no ring published' "$WD/v.log" || { echo "FAIL: (1) no LAB FAILED colourpick line (its check)"; fail=1; }
grep -q '^LAB FAILED histdump: no history copy' "$WD/v.log" || { echo "FAIL: (1) no LAB FAILED histdump line (its check)"; fail=1; }
for f in cp.txt hd.txt; do
    [ ! -e "$WD/cwd/$f" ] && [ ! -e "$WD/data/$f" ] || { echo "FAIL: (1) a failed verb left its file $f ($(ls "$WD/cwd" "$WD/data" 2>&1 | tr '\n' ' '))"; fail=1; }
done
grep -q "^LAB SIDESHARES [1-9][0-9]* voxels -> $WD/data/ss.txt " "$WD/v.log" && [ -s "$WD/data/ss.txt" ] \
    || { echo "FAIL: (2) the control: sideshares did not write <data root>/ss.txt"; fail=1; }
[ -z "$(ls -A "$WD/cwd")" ] || { echo "FAIL: (3) the cwd holds $(ls -A "$WD/cwd" | tr '\n' ' ')"; fail=1; }
echo "lab.verb_files: $([ $fail = 0 ] && echo PASS || echo FAIL)"
exit $fail
