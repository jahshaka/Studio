#!/bin/sh
# vr.open_cover's TWO LAUNCHES (SHADER-SYSTEM-1 7.6; the shape of tests/openasync/open_dialog.sh): the fixture
# (e2e_open_dialog_fixture.js: the basic world with K = 8 material permutations, exported into the run directory),
# then the open under test - the app with --vr under run_vr_app.sh (Monado's simulated headset) - in a home of its own
# whose shader cache was seeded BEFORE the fixture ran, so the world it opens has permutations, mono and stereo, it
# never built: the open's step lasts while they build on the service, and the session's cover has frames to cover.
# Usage: open_cover.sh <app> <monado manifest> <fixture.js> <script.js>
set -u
app="$1"
here="$(dirname "$0")"
second="$HOME/open-under-test"
mkdir -p "$second/.local/share/Jahshaka" || { echo "vr.open_cover: FAILED (1)"; exit 1; }
if [ -d "$HOME/.local/share/Jahshaka/shadercache" ]; then
    cp -al "$HOME/.local/share/Jahshaka/shadercache" "$second/.local/share/Jahshaka/shadercache" \
        || { echo "vr.open_cover: FAILED (1)"; exit 1; }
    rm -f "$second/.local/share/Jahshaka/shadercache/cache.lock"   # never a linked writer's lock (fresh_home.sh)
fi
"$app" --script "$3" || { echo "vr.open_cover: FAILED (1)"; exit 1; }
HOME="$second" JAHSHAKA_DATA_ROOT="$second/.local/share/Jahshaka" bash "$here/run_vr_app.sh" "$app" "$2" "$4"
rc=$?
[ "$rc" = 77 ] && exit 77
[ "$rc" = 0 ] || { echo "vr.open_cover: FAILED (1)"; exit 1; }
echo "vr.open_cover: PASSED"
