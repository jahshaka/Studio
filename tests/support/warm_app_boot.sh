#!/bin/bash
# warm_app_boot.sh <app> <png> <sets-file> <log-dir> — THE APP CACHE's -off BOOT, ITS PROCESSES (HARNESS-1;
# scripts/warm-app-cache.sh runs it inside fresh_home.sh --warm, the driver's cache off, under the card's lock):
#   1. `<app> --engine-selftest <png>` - the startup gate's born World at Epic with every feature, and the self-test's six
#      poses (the GLSL dump it wrote for source.shaders_spirv_valid is gone: the row reads the microcode caches);
#   2. then ONE `--script tests/support/warm_tier.js` boot per line of <sets-file> (<tier>|<needs>: every test tier the
#      app and VR rows declare, tests/CMakeLists.txt) - a row's tier draws its own permutations of the born World, which
#      the all-features self-test never builds (log.engine: 3 pbs permutations, 256,658 bytes of pipelines a run).
# All in ONE home, in order: each process loads the cache the one before it saved; the boot's promotion is fresh_home's.
# Each process prints its COMPILE REPORT on stdout (`compile-report: {...}`, SHADER-SYSTEM-1 stage 8); a tier boot's line
# is passed through to this script's stdout, its whole output kept in its log.
# Exit: the first failing process's code.
set -u
APP=${1:?app}; PNG=${2:?png}; SETS=${3:?sets file}; LOGD=${4:?log dir}   # (each tier boot's log: <log-dir>/warm-tier-<n>.log)
HERE=$(cd "$(dirname "$0")" && pwd)
. "$HERE/../../irisgl/tests/support/owner_home_guard.sh"
jah_owner_root_refused "$APP" && exit 2     # every process below boots the app on this environment's data root
"$APP" --engine-selftest "$PNG" || exit $?
[ -f "$SETS" ] || { echo "warm_app_boot: no test-boot sets ($SETS) - the self-test alone"; exit 0; }
n=0
while IFS='|' read -r tier needs; do
    [ -n "$tier" ] || continue
    n=$((n + 1))
    t0=$(date +%s)
    JAHSHAKA_TEST_TIER="$tier" JAHSHAKA_TEST_NEEDS="$needs" "$APP" --script "$HERE/warm_tier.js" 2>&1 |
        tee "$LOGD/warm-tier-$n.log" | grep '^compile-report: '
    rc=${PIPESTATUS[0]}
    echo "warm_app_boot: test tier $tier, needs '$needs': exit $rc, $(( $(date +%s) - t0 )) s"
    [ $rc = 0 ] || { tail -20 "$LOGD/warm-tier-$n.log"; exit $rc; }
done < "$SETS"
exit 0
