#!/bin/bash
# lab.warm_second_boot (SHADER-SYSTEM-1 lab 0.5) - THE LAB READS THE BOX's CACHE: a boot in a NEW data root handed a cache
# directory (`--shader-cache-from <dir>`: WARM-SHARE-1's root entry, the caller's `warm-app-cache.sh --where engine`)
# copies it into its own data root when its own cache holds nothing yet, and builds NOTHING cold; it never writes <dir>.
# TWO BOOTS, the same run (jahlab --headless --env photon-glass at Epic, 480x270: lockstep, so both ask the engine for
# the same shaders and pipelines frame for frame), each in a new data root:
#   A (the CONTROL, no cache handed over): compiles > 0 shaders and finds no pipeline blob (`absent`) - its ray pipelines
#     built cold; its exit saves its cache into its own data root;
#   B (handed A's cache, the "root"): `LAB SHADER CACHE seeded from <A's cache>`, then THE LAWS:
#     (1) compiledThisRun 0 - no shader compiled cold;
#     (2) the pipeline blob `accepted` and no layer left unloaded - every ray pipeline it built (the compile report's
#         ray entries > 0) was created through the blob A's run filled, none cold;
#     (3) A's cache directory unchanged by B (every file's size and mtime): the root is never written.
# The display state is one (both boots on the rig's DISPLAY: the lab's Vulkan always connects to one), so the blob's
# pipelineCacheUUID is one (DOCS/traps/engine/vulkan-and-gpu-resources.md).
# RED with its guard removed (the copy taken out of the boot: B compiles as A did): spikes/shader-system-1/w1/red-once/lab.warm_second_boot.txt.
# usage: warm_second_boot.sh <jahlab> <work dir>
set -u
LAB=${1:?jahlab}; WD=${2:?work dir}
[ -n "${DISPLAY:-}" ] || { echo "FAIL: no DISPLAY (the rig's)"; echo "lab.warm_second_boot: FAILED (1)"; exit 1; }
rm -rf "$WD"; mkdir -p "$WD"
cat > "$WD/stats.js" <<'JS'
// the cache's figures after the boot's frames (warm_second_boot.sh reads the line); one check: the cache is on
const s = engine.shaderCacheStats();
const rays = engine.shaders.compileReport().entries.filter(e => e.kind === "ray").length;
console.log("CACHE compiled " + s.compiledThisRun + " pipeline " + s.pipelineCacheReason + " notLoaded [" +
            s.layersNotLoaded.join(",") + "] rayPipelines " + rays);
host.check({ok: s.enabled === true, what: "the shader cache is on"});
JS
printf '%s\n' 'frames 20' "js load $WD/stats.js" 'js run' 'quit' > "$WD/s.lab"
boot() {   # <name> [flags...]
    local name=$1; shift
    env -u JAHSHAKA_SHADER_CACHE_DIR "$LAB" --headless --no-stdin --size 480x270 --data-root "$WD/$name" --env photon-glass \
        --tier epic "$@" --script "$WD/s.lab" > "$WD/$name.log" 2>&1
    local rc=$?
    # the engine's abandon line, passed through: a cold prime that printed it is NOT PRIMED (tests/support/warm_cold_rows.sh;
    # source.abandon_line_pinned holds the text)
    grep '^rayquery: the process end ABANDONED' "$WD/$name.log"
    echo "boot $name: exit $rc"
}
boot a
ls -l --time-style=+%s.%N "$WD/a/shadercache" > "$WD/a-before.txt" 2>&1
boot b --shader-cache-from "$WD/a/shadercache"
ls -l --time-style=+%s.%N "$WD/a/shadercache" > "$WD/a-after.txt" 2>&1
grep -E '^LAB (SHADER CACHE|JS LOG|JS END|END|SCRIPT STOPPED|REFUSED|FAILED)' "$WD/a.log" "$WD/b.log"
python3 -I - "$WD" <<'PY'
import os, re, sys
wd = sys.argv[1]
fails = []
def read(name):
    log = open(os.path.join(wd, name + ".log")).read()
    m = re.search(r"^LAB JS LOG: CACHE compiled (\d+) pipeline (\w+) notLoaded \[([^\]]*)\] rayPipelines (\d+)$", log, re.M)
    if not m:
        fails.append("boot %s: no `CACHE` line (did its run reach the script?)" % name)
        return log, None
    if not re.search(r"^LAB END frames \d+, \d+ ms, exit 0$", log, re.M):
        fails.append("boot %s: the lab's exit is not 0" % name)
    return log, (int(m.group(1)), m.group(2), m.group(3), int(m.group(4)))
_, a = read("a")
blog, b = read("b")
if a:
    print("A (no cache handed over): compiled %d, pipeline blob %s, layers not loaded [%s], engine pipelines %d" % a)
    if a[0] <= 0:
        fails.append("CONTROL: boot A compiled %d shaders - a new data root must compile" % a[0])
    if a[1] != "absent":
        fails.append("CONTROL: boot A's pipeline blob is %s, not absent - its ray pipelines were not built cold" % a[1])
if not re.search(r"^LAB SHADER CACHE seeded from \S+/a/shadercache: \d+ files", blog, re.M):
    fails.append("boot B: no `LAB SHADER CACHE seeded from <A's cache>` line")
if b:
    print("B (handed A's cache):     compiled %d, pipeline blob %s, layers not loaded [%s], engine pipelines %d" % b)
    if b[0] != 0:
        fails.append("(1) boot B compiled %d shaders cold (the law: 0)" % b[0])
    if b[1] != "accepted" or b[2]:
        fails.append("(2) boot B's pipeline blob %s, layers not loaded [%s] (the law: accepted, none)" % (b[1], b[2]))
    if b[3] <= 0:
        fails.append("(2) boot B built no engine pipeline (%d): the ray tier did not run, the law measured nothing" % b[3])
if open(os.path.join(wd, "a-before.txt")).read() != open(os.path.join(wd, "a-after.txt")).read():
    fails.append("(3) A's cache directory changed under boot B - the root was written")
for f in fails:
    print("FAIL: " + f)
print("lab.warm_second_boot: " + ("FAILED (%d)" % len(fails) if fails else "PASSED"), flush=True)
sys.exit(1 if fails else 0)
PY
