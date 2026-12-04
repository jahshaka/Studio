#!/bin/sh
# fresh_home.sh — A SUITE'S HOME, FRESH FOR EVERY RUN (lane D6B-GATE-SHAPE; the suites audit
# SPECS/audits/GATE_SUITES_AUDIT_2026-09-26.md §9 H1) — AND GONE AFTER IT (TESTING-SPEED-A item 7). The ONE
# implementation of the wipe: it replaced 27 hand-copied `sh -c "rm -rf …"` fixtures and tests/samples/freshhome.cmake,
# and it is every pool's and one-script row's default.
#
#   fresh_home.sh [--warm [--cache <key>]] [--keep-home] [--reset <dir>]... [--rm <file>]... [--mkdir <dir>]... <home>
#                 [-- <command> [args...]]
#   fresh_home.sh --promote [--cache <key>] <home> -- <command> [args...]
#
# WHY. A suite home that survives its run ACCUMULATES: measured on the main tree,
# e2e-home-full_surface held 61 projects and a 220 MB store, e2e-home-export_web 1.1 GB, and
# open.responsive's create arm went red by RUN COUNT, not by tree (DOCS/traps/GATE_AND_RIG.md).
# A suite that asserts a list length or a first launch asserts it against a library the
# previous run left behind. AND A HOME THAT SURVIVES A GREEN RUN IS 5 GB PER TREE (2026-10-12: bloom-1's build held 144
# homes, 5.1 GB, 111 private shader caches; 11,949 images under build-linux/tests).
#
#   <home>          removed and recreated with <home>/run — the library database, the asset
#                   store, the projects, the settings: everything a run writes.
#   --warm          ...and the boot's shader cache comes WARM from THE TREE'S ONE SHARED CACHE
#                   (<build>/tests/.shadercache — the build tree's tests/ dir above <home>): hard-linked into
#                   <home>/.local/share/Jahshaka/shadercache (the cache writes by rename, never in place, so a link is
#                   never written through; its writer lock file is never linked), and the shared cache's GENERATION
#                   (its manifest's hash) stamped beside it (<home>/.shadercache-seed). A GREEN run's cache REPLACES the
#                   shared one (a rename, under the shared cache's lock) when (1) a layer both hold carries ANOTHER KEY
#                   (the shared one is stale: an engine rebuild, a media edit), or (2) the keys are equal and the shared
#                   cache is still the generation this home was seeded from (the home's cache is that union plus what
#                   this run compiled); (3) equal keys and ANOTHER home promoted since the seed: MERGED - the engine's
#                   union of the two (`jahlab --merge-shader-cache`, beside the build's tests/: WARM-SHARE-1 call 7) on a
#                   linked copy, swapped in as (1) and (2) are; a merge the engine refuses promotes nothing, and says why.
#                   SIZE DECIDES NOTHING (urgent #36: a replace-by-size kept a stale 70 MB union for a day - after a key
#                   change no single fixture's fresh cache outgrew it, and every engine row compiled cold). A cache that
#                   fails its own manifest (a file missing, short, or of other bytes: the engine's load check) is NEVER
#                   promoted, by any rule (URGENT #117: one torn shared cache booted eight rows cold in turn). A cold cache
#                   costs ~4 s a boot and is its own measurement — a suite that asserts ON the cold cache (the VR
#                   warm-up, the shadow cache probes) runs without --warm.
#   --cache <key>   (with --warm) the tree's shared cache NAMED <key>: <build>/tests/.shadercache-<key>, its own lock —
#                   a set of rows that boots a different shader set keeps its own union (ENGINE-UPGRADE-1: the engine
#                   fixtures' `engine` cache beside the app rows' 268 MB one, whose replay cost a fixture 0.4-0.8 s a boot
#                   and which sits at the engine's 256 MB cap). [a-z0-9_] only.
#   --keep-home     (with a command) keep the home after the run — the old behaviour; a fixture row's own use.
#   --setup         a FIXTURES_SETUP row (jah_fresh_home_fixture): wipe before, run THEN, exit with its code — no wipe
#                   after (the home is wiped at its next setup), no cache promotion.
#   --promote       A WARM FIXTURE's CONSUMER (HARNESS-1, 2026-10-29): the home is NOT touched before or after - its WARM
#                   fixture's setup (--setup --warm, jah_fresh_home_fixture) wiped and seeded it - the command runs in
#                   place, and when it exits 0 the home's grown cache is promoted by the three rules above, THROUGH HARD
#                   LINKS (the home keeps its cache whole for whatever reads it next; the cache writes by rename, so a
#                   link is never written through). WHY: a --setup home has no exit to judge, so the 33 rows a WARM
#                   fixture seeds never promoted, and each run rebuilt its own content (measured: log.engine's cube, 3
#                   pbs permutations, 146,859 bytes of pipelines a run). A red run promotes nothing and leaves the home
#                   as it is. The rows take it through WARM_HOME (tests/CMakeLists.txt); source.testing_rules R14 holds
#                   every WARM fixture's consumer to it.
#   --seed <dir>    THE HOME SEEDED WITH A STARTUP SEED, NEVER PROMOTED (URGENT #139, 2026-11-02): after the wipe, <dir> - a
#                   shader cache a boot-and-quit launch left (shader.async_after_open.seed's, keyed on the tree's shader key,
#                   made by its COLD seed row and the warm-up's cold-on boot) - is LINKED into the home's cache by --warm's
#                   own link pass (the cache writes by rename: a link is never written through); refused when <dir> is
#                   missing or fails its own manifest (exit 1). Not --warm: the home never takes the shared app cache and
#                   never promotes, so what a run compiles beyond the startup set (scripting.e2e.sky_swap_transient's arms:
#                   the subject) compiles cold every run.
#   (--warm, THE WARM-UP's STAMP CHECKED FIRST, URGENT #140, 2026-11-02: a GPU row run by hand with ctest on a build no warm-up
#                   warmed compiled its pipelines under its cap and TIMED OUT at 60 s saying nothing - the Bistro builder lost
#                   ~10 min to ten such, a 1-s fixture among them. Before it links, a --warm home reads the stamp
#                   scripts/warm-app-cache.sh writes for its cache - app-off's <tests>/.shadercache.warm-key and app-on's
#                   .shadercache.driver-key for the app cache, engine-off's .shadercache-engine.warm-key (and engine-on's
#                   driver-key when the command runs jahlab) for --cache engine - against this build's key (`warm-app-cache.sh
#                   <build> --key`, ~0.15 s; the same key spec.sh's warm-up reads), and REFUSES (exit 1, in a second) a cold one:
#                   "this build's <boot> is not warmed ...: env -u DISPLAY [JAH_SHADER_CACHE_ROOT=<root>] warm-app-cache.sh
#                   <build> --only <boot>" - ONE command (URGENT #261).
#                   spec.sh test, merge and sprint.sh ship warm first, so their rows pass it; the warm-up's own boots set
#                   JAH_WARM_CHECK=0; a build whose key cannot be read (a toy) is not checked.)
#   --used <file>   (with --warm) a GREEN run writes <file> BEFORE its promotion: the microcode keys THIS run's own launch
#                   used, read from the home's entry-uses.bin (shadercache_entries.py used) - the warm-up's -off boots' list of
#                   their own modules (NONDET-1 stage 4: the shared cache is a union no build made); none readable = no file.
#   --reset <dir>   also removed and recreated (a suite's export target beside its home).
#   --rm <file>     also removed.
#   --mkdir <dir>   also created.
#   JAH_KEEP_HOME=1 (the environment; TOOLING-6 item 3) a DIAGNOSIS run: a green run's home is KEPT where it is (its
#                   grown cache still promoted), its path printed — a passing row's output and files are read without
#                   repeating the run by hand; the next run of the row wipes it as always. Never set by a row or a verb.
#   -- <command>    run, in the directory the caller started in — re-entered by path, because the wipe may have
#                   deleted it (a ctest WORKING_DIRECTORY inside <home>). THE WIPE AFTER (item 7, the default): when the
#                   command exits 0 the home is deleted (its empty run/ re-created: a row's working directory); on any other exit it MOVES to <build>/tests/.evidence/<home's
#                   name>/, replacing that home's previous evidence (one red kept per row). Without a command it is a
#                   fixture row (a FIXTURES_SETUP home is wiped at its next setup).
set -eu
warm=0; keep=0; setup=0; key=""; promote=0; seed=""; used=""
resets=""; rms=""; mkdirs=""
while [ $# -gt 0 ]; do
    case "$1" in
        --warm)  warm=1; shift ;;
        --keep-home) keep=1; shift ;;
        --cache) key="${2:-}"; shift 2
                 case "$key" in ""|*[!a-z0-9_]*) echo "fresh_home.sh: --cache needs a key of [a-z0-9_]" >&2; exit 2 ;; esac ;;
        --setup) setup=1; shift ;;
        --promote) promote=1; shift ;;
        --seed)  seed="${2:?--seed needs a cache directory}"; shift 2 ;;
        --used)  used="${2:?--used needs a file}"; shift 2 ;;
        --reset) resets="$resets
$2"; shift 2 ;;
        --rm)    rms="$rms
$2"; shift 2 ;;
        --mkdir) mkdirs="$mkdirs
$2"; shift 2 ;;
        --)      echo "fresh_home.sh: no <home> before --" >&2; exit 2 ;;
        *)       break ;;
    esac
done
[ $# -ge 1 ] || { echo "fresh_home.sh: usage: [--warm] [--keep-home] [--reset d] [--rm f] [--mkdir d] <home> [-- cmd...]" >&2; exit 2; }
home="$1"; shift
# A wipe of a shallow path is a bug, never a request (the suites' own env sets HOME=<home>,
# so $HOME is no guide): an absolute path at least four components deep.
case "$home" in
    /*/*/*/*) ;;
    *) echo "fresh_home.sh: refusing to wipe '$home' (not an absolute path 4+ deep)" >&2; exit 2 ;;
esac
start="$(/bin/pwd -P 2>/dev/null || echo /)"
here="$(cd "$(dirname "$0")" && /bin/pwd -P)"   # this script's directory: shadercache_check.py beside it
. "$here/owner_home_guard.sh"                     # jah_owner_root_refused: never the owner's own data root

# THE TREE'S tests/ DIR: the nearest ancestor of <home> named `tests` whose parent is a configured build (CMakeCache.txt)
# — the shared cache and the evidence live there; none (a home outside a build tree) = no sharing, no evidence move
tests_dir=""
d="$(dirname "$home")"
while [ "$d" != "/" ] && [ -n "$d" ]; do
    if [ "$(basename "$d")" = tests ] && [ -f "$(dirname "$d")/CMakeCache.txt" ]; then tests_dir="$d"; break; fi
    d="$(dirname "$d")"
done
# NO ROW ON A DISPLAY THAT IS NOT A RIG (URGENT #195, 2026-11-21): every GPU row runs through this script, and a bare
# `ctest` in an agent's shell hands it the inherited DISPLAY=:0 - the OWNER's. A DISPLAY outside :60-:99 is REFUSED before
# anything runs; an empty one passes (a headless row; an engine that needs a display stops by itself). (scripts/display-guard.sh)
srcroot="$(cd "$here/../.." && /bin/pwd -P)"
. "$srcroot/scripts/display-guard.sh"
if [ -n "${DISPLAY:-}" ] && ! jah_rig_display "$DISPLAY"; then
    echo "fresh_home.sh: REFUSED (exit 2): DISPLAY=$DISPLAY is not a rig display (60-99; :0 is the OWNER's) - nothing run." \
         "Run the row on your rig: $srcroot/scripts/rig.sh up, then $srcroot/scripts/rig.sh run <label> -- <your ctest line>" >&2
    exit 2
fi
cache_rel=.local/share/Jahshaka/shadercache
shared=""
# THE BOX's ONE CACHE PER KIND (WARM-SHARE-1 S2): with a box root - JAH_SHADER_CACHE_ROOT (set but empty: none), else when it is
# unset the one the tree's warm-up recorded (<tests>/.shadercache-root: a row run by hand) - the app and engine caches are the
# box's, named by the warm-up's own formula for THIS run's display state (`warm-app-cache.sh <build> --where <kind>`); else the
# tree's own
if [ -n "$tests_dir" ] && { [ -z "$key" ] || [ "$key" = engine ]; }; then
    root="${JAH_SHADER_CACHE_ROOT-$(head -1 "$tests_dir/.shadercache-root" 2>/dev/null || true)}"
    if [ -n "$root" ]; then
        shared=$(JAH_SHADER_CACHE_ROOT="$root" bash "$srcroot/scripts/warm-app-cache.sh" "$(dirname "$tests_dir")" --where "${key:-app}") ||
            { echo "fresh_home.sh: the box cache root $root named no cache (warm-app-cache.sh --where) - nothing run" >&2; exit 2; }
        mkdir -p "$(dirname "$shared")"
    fi
fi
[ -n "$tests_dir" ] && [ -z "$shared" ] && shared="$tests_dir/.shadercache${key:+-$key}"
# A CACHE'S GENERATION: the hash of its manifest (every save rewrites it: `saved <ms>`), `none` without a manifest. The
# startup gate's record beside it (warm-pass.key) is no term: the gate runs its global pass on every launch and never
# reads it (SHADER-REDS 0d750ac4f), so a run that only rewrote the record has nothing to promote
generation() {
    if [ -f "$1/cache-manifest.txt" ]; then
        sha256sum < "$1/cache-manifest.txt" | cut -c1-64
    else
        echo none
    fi
}
# A LAYER BOTH CACHES HOLD UNDER ANOTHER KEY (exit 0): the manifests' file lines carry each file's layer key (the fifth
# field); the layers are pipeline.cache, microcode.cache and the hlms.N.bin files (one key)
keys_differ() {
    awk 'FNR == 1 { f++ }
         $1 == "file" { l = $2; sub(/^hlms\..*/, "hlms", l); layer[f, l] = 1; k[f, l, $5] = 1 }
         END { for (x in k) { split(x, p, SUBSEP); o = 3 - p[1]
                              if (layer[o, p[2]] && !((o, p[2], p[3]) in k)) d = 1 }
               exit d ? 0 : 1 }' "$1/cache-manifest.txt" "$2/cache-manifest.txt"
}

# THE PROMOTION (a GREEN run): the home's cache replaces the shared one by the three rules (the --warm help above; size
# decides nothing). <how>: move (the home is wiped after) or link (--promote: the home keeps its cache, hard links)
# ONLY A CACHE THAT IS ONE GENERATION (URGENT #117, HARNESS-4): the home's cache must pass the engine's own load check -
# every file its manifest names there, at the manifest's length and hash (shadercache_check.py, the engine's
# MurmurHash3 through its own library). The engine drops a cache that fails it WHOLE and boots cold, so a torn cache
# promoted made every row seeded from it compile everything under the cap (BUGS-8's run: eight rtreflect rows timed out
# in turn on one shared cache whose hlms.4.bin failed its manifest); it is never promoted, and says so.
promote_cache() {
    how="$1"
    [ -n "$shared" ] && [ -f "$home/$cache_rel/cache-manifest.txt" ] || return 0
    # A RUN WITH VULKAN LAYERS OR GPU CHECKPOINTS ON NEVER PROMOTES (2026-11-20: a debug-layer run's cache was promoted as the
    # tree's): a layer (the validation's GPU-assisted mode instruments every shader) or the checkpoint marks build that run's
    # pipelines under conditions no row runs in - its cache is the run's own, never the shared one every row boots on
    if [ -n "${VK_INSTANCE_LAYERS:-}" ] || [ -n "${VK_LOADER_LAYERS_ENABLE:-}" ] || [ "${JAHSHAKA_GPU_CHECKPOINTS:-0}" = 1 ]; then
        echo "fresh_home.sh: this home's cache NOT promoted - the run had Vulkan layers or GPU checkpoints on" \
             "(VK_INSTANCE_LAYERS='${VK_INSTANCE_LAYERS:-}' VK_LOADER_LAYERS_ENABLE='${VK_LOADER_LAYERS_ENABLE:-}'" \
             "JAHSHAKA_GPU_CHECKPOINTS='${JAHSHAKA_GPU_CHECKPOINTS:-}'): its pipelines are that run's, never the rows'" >&2
        return 0
    fi
    # (its stdout is the verdict; its stderr - the pure-Python fallback's one line, URGENT #132 - reaches the row's output)
    if ! torn=$(python3 -I "$here/shadercache_check.py" "$home/$cache_rel"); then
        echo "fresh_home.sh: this home's cache NOT promoted - it fails its own manifest ($torn); the engine would boot" \
             "every row seeded from it cold (URGENT #117)" >&2
        return 0
    fi
    [ "$how" = link ] || rm -f "$home/$cache_rel/cache.lock"
    seed=$(cat "$home/.shadercache-seed" 2>/dev/null || echo none)
    # THE PROMOTION UNDER THE TREE'S CACHE LOCK, EXCLUSIVE (fix round item 7): no --warm links from a cache half
    # swapped, two promotions never interleave, and the swap's leftovers (a .shadercache-next.* of a run that died
    # mid-swap) go under the same lock; a lock not had in 60 s = no promotion (the run stays green)
    (
        flock -w 60 9 || { echo "fresh_home.sh: the shared cache's lock not had in 60 s - no promotion" >&2; exit 0; }
        for o in "$shared"-next.*; do [ -e "$o" ] && rm -rf "$o"; done
        mine=$(generation "$home/$cache_rel"); theirs=$(generation "$shared")
        [ "$mine" = "$theirs" ] && exit 0   # the run saved nothing: the home holds the shared cache as linked
        why=""; merge=0
        if [ "$theirs" = none ]; then
            why="there was no shared cache"
        elif keys_differ "$home/$cache_rel" "$shared"; then
            why="a layer's key differs (the shared cache was stale)"
        elif [ "$theirs" != "$seed" ]; then
            merge=1
        fi
        nxt="$shared-next.$$"
        if [ "$merge" = 1 ]; then
            # RULE (3), THE MERGE (WARM-SHARE-1 call 7): the engine's union, written into a LINKED copy of the shared cache
            # (the merge replaces a file by rename: the shared cache's own files are never written), swapped in below;
            # a refusal (a corrupt or foreign-identity input) promotes nothing and says the engine's reason
            lab="$(dirname "$tests_dir")/bin/jahlab"; said=""
            if ! { [ -x "$lab" ] && cp -al "$shared" "$nxt" && rm -f "$nxt/cache.lock" &&
                   said=$("$lab" --merge-shader-cache "$nxt" "$home/$cache_rel" 2>&1) && rm -f "$nxt/cache.lock"; }; then
                echo "fresh_home.sh: the shared cache NOT merged - ${said:-no jahlab at $lab (it builds with the tree)}" >&2
                rm -rf "$nxt"
                exit 0
            fi
        elif [ "$how" = link ]; then
            cp -al "$home/$cache_rel" "$nxt" && rm -f "$nxt/cache.lock"
        else
            mv "$home/$cache_rel" "$nxt"
        fi \
            && { [ ! -d "$shared" ] || mv "$shared" "$nxt.old"; } \
            && mv "$nxt" "$shared" && rm -rf "$nxt.old"
        if [ "$merge" = 1 ]; then
            echo "fresh_home.sh: the shared cache MERGED with this home's (another home promoted since this one was seeded):" \
                 "$said" >&2
        elif [ -n "$why" ] || [ "$how" != move ]; then
            echo "fresh_home.sh: the shared cache REPLACED by this home's - ${why:-this run's additions (the seed's generation)}" >&2
        fi
        exit 0
    ) 9>"$shared.lock" || true
}

# THE WIPE AFTER (item 7): green -> a grown cache promoted, the home deleted; red -> the home moved to the evidence
wipe_after() {
rc="$1"
if [ "$rc" = 0 ]; then
    # a GREEN run: its cache replaces the shared one by the three rules (the --warm help above; size decides nothing)
    # (the run's OWN table: a home whose entry-uses.bin is still the seeded link of the shared one wrote none - that table is
    # an earlier launch's)
    if [ "$warm" = 1 ] && [ -n "$used" ] && ! [ "$home/$cache_rel/entry-uses.bin" -ef "$shared/entry-uses.bin" ]; then
        python3 -I "$here/shadercache_entries.py" used "$home/$cache_rel" "$used" || true
    fi
    if [ "$warm" = 1 ]; then promote_cache move; fi
    if [ "${JAH_KEEP_HOME:-}" = 1 ]; then
        echo "fresh_home.sh: JAH_KEEP_HOME=1 — the green run's home is kept: $home" >&2
    else
        rm -rf "$home"
    fi
else
    # a RED run: the home is the evidence — moved, replacing that home's previous evidence (one red kept per row)
    ev="$tests_dir/.evidence/$(basename "$home")"
    mkdir -p "$tests_dir/.evidence"
    rm -rf "$ev"
    mv "$home" "$ev" 2>/dev/null || rm -rf "$home"
    # ...WITHOUT ITS SHADER CACHE (TEST-STREAMLINE-1 1f: photon-2's .evidence held 21 GB over 90 homes, rtreflect.contact's
    # 461 of 461 MB its cache - bytes that explain no red; its manifest kept: the layer keys it held), unless the row's
    # subject IS the cache (JAH_EVIDENCE_CACHE=keep: the shadercache rows and the COLD rows, tests/CMakeLists.txt) - marked
    # so gate_runlog.py's evidence cap keeps it too
    if [ -d "$ev" ]; then
        if [ "${JAH_EVIDENCE_CACHE:-}" = keep ]; then
            : > "$ev/.evidence-keeps-cache"
        elif [ -d "$ev/$cache_rel" ]; then
            [ -f "$ev/$cache_rel/cache-manifest.txt" ] && cp "$ev/$cache_rel/cache-manifest.txt" "$ev/shadercache-manifest.txt"
            rm -rf "$ev/$cache_rel"
        fi
    fi
fi
# A ROW'S WORKING DIRECTORY SURVIVES THE WIPE (round 5): a pool's ctest WORKING_DIRECTORY is <home>/run (and a row may
# start inside its home): only a configure creates them, so a wipe that took them made the row's NEXT run "Not Run:
# Failed to change working directory". The empty <home>/run — and the caller's start dir when it lies in the home — are
# re-created: no bytes left, the cwd kept.
mkdir -p "$home/run"
case "$start" in "$home"/*|"$home") mkdir -p "$start" ;; esac
}



# --promote: a WARM fixture's consumer - no wipe, the command in place, its green cache promoted through hard links
if [ "$promote" = 1 ]; then
    [ "$warm" = 0 ] && [ "$setup" = 0 ] && [ "$keep" = 0 ] && [ -z "$resets$rms$mkdirs" ] ||
        { echo "fresh_home.sh: --promote takes only --cache, <home> and -- <command>" >&2; exit 2; }
    [ "${1:-}" = "--" ] && [ $# -ge 2 ] || { echo "fresh_home.sh: --promote needs -- <command>" >&2; exit 2; }
    shift
    jah_owner_root_refused "$@" && exit 2
    set +e
    "$@"
    rc=$?
    set -e
    [ "$rc" = 0 ] && promote_cache link
    exit "$rc"
fi
# THE WARM-UP's STAMP (URGENT #140, the header): a cold shared cache refused in a second, never a row timed out at its cap
warm_refuse() {   # <boot> <why>: ONE command (URGENT #261) - the warm-up at the root the rows read (a row run through rig.sh run
    # or spec.sh test is warmed by its hold first: a refusal there is that warm-up's failure, its own line above)
    echo "fresh_home.sh: this build's $1 is not warmed ($2) - a row on it compiles its pipelines under its 60-s cap and times" \
         "out (URGENT #140): env -u DISPLAY ${root:+JAH_SHADER_CACHE_ROOT=$root }$srcroot/scripts/warm-app-cache.sh $(dirname "$tests_dir") --only $1" >&2
    exit 1
}
if [ "$warm" = 1 ] && [ -n "$tests_dir" ] && [ "${JAH_WARM_CHECK:-1}" != 0 ] && { [ -z "$key" ] || [ "$key" = engine ]; }; then
    wsh="$(cd "$here/../.." && /bin/pwd -P)/scripts/warm-app-cache.sh"
    if [ -f "$wsh" ] && cur=$(bash "$wsh" "$(dirname "$tests_dir")" --key 2>/dev/null) && [ -n "$cur" ]; then
        if [ -z "$key" ]; then offs=".shadercache.warm-key:app-off .shadercache.driver-key:app-on"
        else offs=".shadercache-engine.warm-key:engine-off"
             case " $* " in *"/jahlab "*) offs="$offs .shadercache-engine.driver-key:engine-on" ;; esac
        fi
        for o in $offs; do
            st="$tests_dir/${o%%:*}"; boot="${o##*:}"
            if [ ! -f "$st" ]; then warm_refuse "$boot" "no warm-up recorded"
            elif [ "$(sed -n 1p "$st")" != "$cur" ]; then warm_refuse "$boot" "warmed at $(sed -n 1p "$st"), this build's key $cur"
            fi
        done
    fi
fi
if [ "$warm" = 1 ] && [ -d "$home" ]; then
    keepd="$(mktemp -d "$(dirname "$home")/.fresh-home-keep.XXXXXX")"   # same filesystem: a rename
    for c in .nv .cache; do
        if [ -e "$home/$c" ]; then
            mkdir -p "$keepd/$(dirname "$c")"
            mv "$home/$c" "$keepd/$c"
        fi
    done
    rm -rf "$home"
    mkdir -p "$home"
    for c in .nv .cache; do
        if [ -e "$keepd/$c" ]; then
            mkdir -p "$home/$(dirname "$c")"
            mv "$keepd/$c" "$home/$c"
        fi
    done
    rm -rf "$keepd"
else
    rm -rf "$home"
fi
mkdir -p "$home/run"
# THE LINK PASS: every file of a cache directory but its writer lock, HARD-LINKED into the home's cache - the one way (WARM-SHARE-1:
# the box's cache lives on the trees' filesystem; the copy this pass once fell back to went with it). A file not linked (one
# gone mid-promotion, or a cache on another filesystem) is left out, and the count is SAID: the home boots that much colder
link_cache() {
    nl_=$( ( cd "$1" && find . -type f ! -name cache.lock -print ) | while IFS= read -r f; do
        mkdir -p "$home/$cache_rel/$(dirname "$f")"
        ln "$1/$f" "$home/$cache_rel/$f" 2>/dev/null || echo x
    done | wc -l)
    [ "$nl_" = 0 ] || echo "fresh_home.sh: $nl_ file(s) of $1 NOT linked into the home (gone mid-promotion, or another filesystem:" \
                           "a hard link cannot cross one) - the home boots that much colder" >&2
}
if [ -n "$seed" ]; then
    [ "$warm" = 0 ] && [ "$promote" = 0 ] || { echo "fresh_home.sh: --seed is never --warm or --promote (a seeded home never promotes)" >&2; exit 2; }
    [ -d "$seed" ] || { echo "fresh_home.sh: the startup seed $seed is missing - its seed row makes it (the fixture chain)" >&2; exit 1; }
    if ! torn=$(python3 -I "$here/shadercache_check.py" "$seed"); then
        echo "fresh_home.sh: the startup seed $seed fails its own manifest ($torn) - refused" >&2; exit 1
    fi
    mkdir -p "$home/$cache_rel"
    link_cache "$seed"
    echo "fresh_home.sh: the home seeded with the startup seed $seed ($(find "$seed" -type f | wc -l) files; never promoted)"
fi
if [ "$warm" = 1 ] && [ -n "$shared" ] && [ -d "$shared" ]; then
    # THE SHARED CACHE, LINKED (never the writer's lock: a linked lock would be one flock for every home)
    mkdir -p "$home/$cache_rel"
    # THE LINK PASS UNDER THE CACHE LOCK, SHARED (fix round item 7): many --warm homes link at once, a promotion waits for
    # them and they for it — never a half-swapped cache; a lock not had in 60 s or a file gone = a colder cache, never a
    # failed run
    (
        flock -s -w 60 9 || exit 0
        [ -d "$shared" ] || exit 0
        generation "$shared" > "$home/.shadercache-seed"   # the generation linked (the promotion's rule 2)
        link_cache "$shared"
        exit 0
    ) 9>"$shared.lock" || true
fi

# THE SEEDED LIBRARY (TEST-STREAMLINE-1 3a item 5; seed_home.sh): an app home (--warm, the app cache) gets the 17 shipped
# meshes' library COPIED from the warm-up's template when the template is at the build's seed key - its boot then seeds
# nothing; otherwise nothing is copied and the boot seeds as it always did
if [ "$warm" = 1 ] && [ -z "$key" ] && [ -n "$tests_dir" ] && [ "$promote" = 0 ]; then
    sh "$here/seed_home.sh" copy "$tests_dir" "$home/.local/share/Jahshaka" || true
fi

old_ifs="$IFS"; IFS='
'
for d in $resets; do [ -n "$d" ] && rm -rf "$d" && mkdir -p "$d"; done
for f in $rms;    do [ -n "$f" ] && rm -f "$f"; done
for d in $mkdirs; do [ -n "$d" ] && mkdir -p "$d"; done
IFS="$old_ifs"

[ $# -gt 0 ] || exit 0
[ "$1" = "--" ] || { echo "fresh_home.sh: expected -- before the command, got '$1'" >&2; exit 2; }
shift
[ $# -gt 0 ] || { echo "fresh_home.sh: -- with no command" >&2; exit 2; }
jah_owner_root_refused "$@" && exit 2       # never the owner's own data root (owner_home_guard.sh)
mkdir -p "$start" 2>/dev/null || true
cd "$start"
# A FIXTURE'S SETUP (--setup, jah_fresh_home_fixture's row; round 14 addendum 2): the wipe BEFORE, then its THEN, then
# its exit code — never the wipe after (the home is wiped at its next setup)
# and no cache promotion (the setup compiled nothing): a THEN that writes a file the consumer reads keeps it
if [ "$keep" = 1 ] || [ "$setup" = 1 ] || [ -z "$tests_dir" ]; then
    exec "$@"
fi
set +e
"$@"
rc=$?
set -e
cd / 2>/dev/null || true
wipe_after "$rc"
exit "$rc"
