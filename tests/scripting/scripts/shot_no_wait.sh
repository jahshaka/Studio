#!/bin/bash
# editor.shot_no_wait - the shot delivered later (the live run) beside the one drawn inside the call (the run that owns the
# loop): shot_no_wait.js takes both, shot_no_wait.py says the laws. usage: shot_no_wait.sh <jahshaka binary> <work dir> --script <shot_no_wait.js>
set -u
BIN=${1:?binary}; WD=${2:?work dir}; JS=${4:?--script <js>}
HERE=$(cd "$(dirname "$0")" && pwd)
rm -rf "$WD"; mkdir -p "$WD"; cd "$WD" || exit 1
for form in later now; do
    flag=(); [ $form = later ] && flag=(--script-live)
    "$BIN" --script "$JS" "${flag[@]}" > $form.log 2>&1
    rc=$?
    line=$(grep -m1 '^SHOT ' $form.log)
    if [ $rc -ne 0 ] || [ -z "$line" ]; then
        echo "FAIL: the $form run exited $rc"; grep -E 'rror' $form.log | head -5 | cut -c1-300
        echo "editor.shot_no_wait: FAILED (1)"; exit 1
    fi
    printf '%s\n' "${line#SHOT }" > $form.json
done
exec python3 -I "$HERE/shot_no_wait.py" later.png later.json now.png now.json
