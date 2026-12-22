#!/bin/sh
# open_dialog.sh <app> <fixture.js> <open.js> <row> — the two launches of project.open_dialog and ui.build_toast
# (e2e_open_dialog.js's head says why): the row's home (HOME, its cwd <home>/run) runs the fixture; the open under test
# runs in a SECOND home inside it, its shader cache hard-linked from the row's cache as its fixture row seeded it (the
# row's fresh_home: the tree's shared cache, fresh every run) BEFORE the fixture ran (the cache writes by rename, never
# in place: irisgl/tests/support/fresh_home.sh), so the fixture's compiles never reach it. The next run's fresh home removes
# both. The first that fails ends the row with its status; the verdict line (<row>'s) last.
set -u
app="$1"
row="$4"
second="$HOME/open-under-test"
mkdir -p "$second/run" "$second/.local/share/Jahshaka" || { echo "$row: FAILED (1)"; exit 1; }
if [ -d "$HOME/.local/share/Jahshaka/shadercache" ]; then
    cp -al "$HOME/.local/share/Jahshaka/shadercache" "$second/.local/share/Jahshaka/shadercache" \
        || { echo "$row: FAILED (1)"; exit 1; }
    rm -f "$second/.local/share/Jahshaka/shadercache/cache.lock"   # never a linked writer's lock (fresh_home.sh)
fi
"$app" --script "$2" || { echo "$row: FAILED (1)"; exit 1; }
HOME="$second" JAHSHAKA_DATA_ROOT="$second/.local/share/Jahshaka" "$app" --script "$3" \
    || { echo "$row: FAILED (1)"; exit 1; }
echo "$row: PASSED"
