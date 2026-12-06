#!/bin/bash
# lab.verb_files (LAB-PATHS-1, the lead's ruling 13; REDS-C8: `colourpick <file>` wrote into the Studio tree - the process's cwd -
# an untracked file that stamps the build dirty) - A VERB's FILE IS THE DATA ROOT's AND EXISTS ONLY WHEN THE VERB ANSWERED: one
# session on photon-contact at 320x180, run from an EMPTY working directory:
#   (1) `colourpick` and `histdump` whose check fails (their arms off: no ring, no history copy): each its LAB FAILED line, and
#       NO file - neither in the cwd nor under the data root (the file was opened before the check: an empty one was left);
#   (2) the verbs that ANSWER write under the data root, never the cwd: `sideshares ss.txt`; `pick 160 90 2 pk.txt` (it sets its
#       own arm reflect.pick); and, their arms on (`arm colour.pick 368801` = the pixel (160, 90), `arm reflect.historyReadback
#       1`), `colourpick cp2.txt` and `histdump hd2.txt` (LAB-PATHS-2, the lead's item 17: the success of the same verbs);
#   (1b) LAB-PATHS-3, the lab class's last two: `monitor` with a pose that does not parse - LAB REFUSED and NO file (monitor's
#       partial-records failure removes its file too - by the code, labsession.cpp; no script line provokes it); `cards c1.txt`
#       after frames ANSWERS under the data root; then the world row giCards Off (the surface cache freed on the next frame:
#       PhotonGi.cpp updateSurfaceCacheFrame) - `cards c0.txt`'s read fails: its LAB FAILED line and NO file;
#   (3) the cwd holds nothing at the end.
# usage: verb_files.sh <jahlab> <work dir>
set -u
LAB=${1:?jahlab}; WD=${2:?work dir}
[ -n "${DISPLAY:-}" ] || { echo "FAIL: no DISPLAY (the rig's)"; exit 1; }
rm -rf "$WD"; mkdir -p "$WD/cwd"
printf 'try monitor 2 m0.txt 1,2\nframes 2\ntry colourpick cp.txt\ntry histdump hd.txt\nsideshares ss.txt\npick 160 90 2 pk.txt\narm colour.pick 368801\narm reflect.historyReadback 1\nframes 4\ncolourpick cp2.txt\nhistdump hd2.txt\ncards c1.txt\nrow giCards 0\nframes 2\ntry cards c0.txt\nquit\n' > "$WD/v.lab"
(cd "$WD/cwd" && "$LAB" --headless --no-stdin --size 320x180 --data-root "$WD/data" --env photon-contact --script "$WD/v.lab") \
    > "$WD/v.log" 2>&1
rc=$?
grep -E '^LAB (FAILED|REFUSED|SIDESHARES|PICK|COLOURPICK|HISTDUMP|CARDS ->|TRY|SCRIPT STOPPED|END)' "$WD/v.log" | sed 's/^/  /'
fail=0
[ "$rc" = 0 ] || { echo "FAIL: the session exited $rc"; fail=1; }
grep -q '^LAB FAILED colourpick: no ring published' "$WD/v.log" || { echo "FAIL: (1) no LAB FAILED colourpick line (its check)"; fail=1; }
grep -q '^LAB FAILED histdump: no history copy' "$WD/v.log" || { echo "FAIL: (1) no LAB FAILED histdump line (its check)"; fail=1; }
grep -q '^LAB FAILED cards: no card radiance read back (no file written)' "$WD/v.log" || { echo "FAIL: (1b) no LAB FAILED cards line (its read with the surface cache off)"; fail=1; }
grep -q "^LAB REFUSED monitor: '1,2' is not x,y,z,tx,ty,tz" "$WD/v.log" || { echo "FAIL: (1b) no LAB REFUSED monitor line (its pose)"; fail=1; }
for f in cp.txt hd.txt c0.txt m0.txt; do
    [ ! -e "$WD/cwd/$f" ] && [ ! -e "$WD/data/$f" ] || { echo "FAIL: (1) a failed verb left its file $f ($(ls "$WD/cwd" "$WD/data" 2>&1 | tr '\n' ' '))"; fail=1; }
done
grep -q "^LAB SIDESHARES [1-9][0-9]* voxels -> $WD/data/ss.txt " "$WD/v.log" && [ -s "$WD/data/ss.txt" ] \
    || { echo "FAIL: (2) the control: sideshares did not write <data root>/ss.txt"; fail=1; }
grep -q "^LAB PICK (160, 90) [0-9]* frames -> $WD/data/pk.txt$" "$WD/v.log" && [ -s "$WD/data/pk.txt" ] \
    || { echo "FAIL: (2) pick did not write <data root>/pk.txt"; fail=1; }
grep -q "^LAB COLOURPICK [1-9][0-9]* frames, [0-9]* fragments -> $WD/data/cp2.txt$" "$WD/v.log" && [ -s "$WD/data/cp2.txt" ] \
    || { echo "FAIL: (2) colourpick (its arm on) did not write <data root>/cp2.txt"; fail=1; }
grep -q "^LAB HISTDUMP [1-9][0-9]*x[1-9][0-9]* frame [0-9]* -> $WD/data/hd2.txt$" "$WD/v.log" && [ -s "$WD/data/hd2.txt" ] \
    || { echo "FAIL: (2) histdump (its arm on) did not write <data root>/hd2.txt"; fail=1; }
grep -q "^LAB CARDS -> $WD/data/c1.txt$" "$WD/v.log" && grep -q '^LAB CARDS TOTAL [1-9][0-9]* cards' "$WD/data/c1.txt" \
    || { echo "FAIL: (1b) cards (after frames) did not write <data root>/c1.txt with its cards"; fail=1; }
[ -z "$(ls -A "$WD/cwd")" ] || { echo "FAIL: (3) the cwd holds $(ls -A "$WD/cwd" | tr '\n' ' ')"; fail=1; }
echo "lab.verb_files: $([ $fail = 0 ] && echo PASS || echo FAIL)"
exit $fail
