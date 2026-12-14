#!/bin/bash
# rtreflect.shot_is_view (MIRROR-M1) - THE SHOT IS THE VIEW: the settled editor.screenshot at the SCENE grade shows the
# mirror the settled viewport presents (shot_is_view.js builds and takes both pictures; shot_is_view.py says the laws).
# usage: shot_is_view.sh <jahshaka binary> <work dir>   (HOME: the row's fresh home)
set -u
BIN=${1:?binary}; WD=${2:?work dir}
HERE=$(cd "$(dirname "$0")" && pwd)
[ -n "${DISPLAY:-}" ] || { echo "FAIL: no DISPLAY (the rig's)"; echo "rtreflect.shot_is_view: FAILED (1)"; exit 1; }
rm -rf "$WD"; mkdir -p "$WD"
cd "$WD" || exit 1
"$BIN" --script "$HERE/shot_is_view.js" > run.log 2>&1
rc=$?
line=$(grep -m1 '^SHOTVIEW ' run.log)
if [ $rc -ne 0 ] || [ -z "$line" ]; then
    echo "FAIL: the app exited $rc"; grep -E 'Error|error:' run.log | head -5 | cut -c1-300
    echo "rtreflect.shot_is_view: FAILED (1)"; exit 1
fi
printf '%s\n' "${line#SHOTVIEW }" > shotview.json
python3 -I "$HERE/shot_is_view.py" view.png shot.png shotview.json
rc=$?
echo "rtreflect.shot_is_view: $([ $rc -eq 0 ] && echo PASSED || echo "FAILED (1)")"
exit $rc
