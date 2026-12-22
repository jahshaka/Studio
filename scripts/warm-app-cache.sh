#!/bin/bash
# warm-app-cache.sh <build-dir> [--check] [--only <boot>[,...]] [--budget <s>] [--tests-dir <dir>] — THE TREE'S TWO SHARED
# SHADER CACHES, AND THE DRIVER CACHES OF THE EXES THAT USE NEITHER, WARM AT THEIR KEY
# (URGENT #52, 2026-10-24; the engine rows' cache and the ray tier's SPIR-V in the key: PHOTON-7 11-2, 2026-10-28).
#
# WHY. Every app row boots on the tree's ONE shared app cache (<build>/tests/.shadercache; irisgl/tests/support/fresh_home.sh
# --warm) and a GREEN run promotes what it compiled. Under the 60 s cap (URGENT #48) a row whose boot compiles cold past
# the cap times out, and a timed-out run promotes nothing: after an input of the cache's key moves (a fork bump, an
# engine rebuild, a media edit, a driver), no row can warm the cache for itself (the photon-7r merge's master check:
# app.engine_selftest_validation and avatar.responsive timed out cold, app.test_needs_boot ran 56 s of its 60).
# This is not a test: it boots the app ONCE, UNCAPPED, when the key moved, and leaves the shared cache warm for the rows.
#
# THE KEY IS WHAT THE SHADERS ARE MADE OF (TEST-COST-1 stage A; WARM-SHARE-1 S2 before it: the engine says what its cache
# is made of, this script re-derives none of it): NAMED lines of what `<build>/bin/jahlab --print-shader-identity` prints
# with no device (the engine's shaderIdentityText) - the four layer keys (each the producer of its layer), the cache
# fingerprint, the ray SPIR-V, the staged media by content -, the startup pass's OWN sources (`pass-sources`: the build's
# generated/jah_startup_pass_id.h, cmake/startup_pass_id.py) and the GPU (name and driver - the one term the print cannot see: the layers whose engine
# key holds the device are dropped at load). sha256 of those, its first 16 hex digits. NOT the engine's build id (`engine`,
# `engine-identity`, `pass-code`, `identity` carry it): the engine's caches are keyed by CONTENT (a C++ decision that changes
# an Hlms property makes a NEW entry in the first green row that draws it, never a stale one: shadercache.property_regenerates),
# so an engine edit that touches no shader input leaves the warm-up WARM (TEST-COST-1's baseline: two engine re-keys of
# 391 s and 1146 s of card re-made 0 SPIR-V modules, spikes/test-cost-1/a/). A build that cannot print a named line gives
# NO key (exit 2). The COLD rows' key keeps the full print (below: their driver compiles are counted by no record).
# THE BOX's ONE CACHE PER KIND (WARM-SHARE-1 S2; ruling 2): with JAH_SHADER_CACHE_ROOT named (box data: the lead tools set it;
# this repo names no box path) a tree's shared caches are <root>/<app|engine>/<cache fingerprint>-<gpu>.<display|headless>/ -
# (<root>/<kind>/<cache fingerprint>-<media digest, 16>-<gpu>.<state>: THE STAGED MEDIA TOO - URGENT #272, lane B's measure
# 2026-11-30, spikes/shader-reds/repro-inframe/: two lanes whose staged media differ resolved to ONE engine store, each load
# pruned the other's records and each green run's promotion replaced the shared cache, so each lane's rows parsed again; a
# lane that edits media warms its own store once)
# the engine's printed layer-key fingerprint, the GPU, and THE DISPLAY STATE (the driver reports another pipelineCacheUUID with
# and without a display, so a blob primed in one state is refused in the other: DOCS/traps/engine/vulkan-and-gpu-resources.md;
# the warm-up's boots always have one) - linked and promoted by fresh_home.sh exactly as the tree's own were (`--where <kind>`
# prints it: the one formula, fresh_home's too; the tree records its root in <tests>/.shadercache-root so a row run by hand finds
# the same cache). Without a root the tree's <tests>/.shadercache(-engine) as before (a toy, a box with none).
# THE MEMO (ruling 4, as WORKFLOW-REDESIGN-1 S2D re-ruled it 2026-12-01): <root>/memo/<key>.display.<boot> - a copy of the boot's
# stamp, written (temp, then rename) by EVERY -off boot that PASSED AND WAS PROMOTED (its stamp written; the latest at a key wins):
# the box cache then holds every form that boot drew, and a form no boot drew compiles ONCE in the first green row that draws it and is promoted
# (ruling 5). A tree cold at a key whose memo exists TAKES it as its stamp - warm, no boot, no card - and judges it like any stamp
# (the layer keys still the box cache's, the cache passing its own manifest, the test tiers equal).
# THE PRODUCT, PUBLISHED (S2D (a2)): the box cache is ONE directory per cache id, not per key, so another KEY's promotion replaces
# it and the memo is refused ("replaced at another key since"). The same boot publishes its PRODUCT - the box cache as its stamp
# names it, the stamp, its .used and .used.modules - to <root>/state/off/<key>.<boot>/ (temp, then rename); a tree still cold
# after the memo TAKES its key's product back: the WHOLE entry copied privately, the COPY checked (one generation by its own
# manifest, its stamp at this key and its layer keys), only then installed into the box directory under that directory's own lock
# (fresh_home's promotion lock) - no boot, no card - and stamped from the copy. Kept under its own cap JAH_SHADER_OFF_CAP_MB (default 4096), the least
# recently used first, apart from the cold rows' state (JAH_SHADER_STATE_CAP_MB) so neither pushes the other out.
# NO TOP-UP (WARM-SHARE-1 ruling 5, MEASURED first: spikes/warm-share/drop-hlms.md): a boot never drops a layer. The shared cache is used AS IT IS: its layers are keyed by content (an entry is never served wrong; a template
# change is re-parsed by Ogre), a permutation it lacks compiles ONCE in the first green row that draws it and is promoted (a
# row run twice: 12 compiles, then 0), and dead permutations leave by the engine's own size cap (one mechanism, the
# engine's: DOCS/traps/WORKTREES_AND_FORK.md "THE SHADER CACHE EVICTS BY SIZE"). The top-up it replaces REPLACED the union
# with the warm-up's own set (PBS recipes 41 -> 0, user Hlms 73 -> 12: every row then compiled its permutations again), and
# cost 11 boots and ~32 min of queue in two days (one 596.5-s wait for a boot that compiled 0).
# WARM AT THE KEY = for an -off boot, its stamp (<shared>.warm-key, written after the boot was promoted) names this key
# AND the shared cache's manifest still carries the layer keys it recorded then (a later promotion at the same key only
# grows the union; one at another key replaced it) AND the cache passes the engine's own load check - every file its
# manifest names there at its length and hash (irisgl/tests/support/shadercache_check.py; URGENT #117: a torn shared cache
# read "warm" here by its keys while every engine row seeded from it booted cold, eight timed out in turn; the -off
# boot on it boots cold and its promotion replaces it, fresh_home's rule 2); for an -on boot, its stamp (<shared>.driver-key) names this key and
# the exe as it is now (the two-boot law, below).
#
#   (no flag)        warm: prints "warm at <key>", exits 0 at once. Cold: prints "cold at <key>: <why>", then runs the cold
#                    boots named (--only; all four by default) in order, each once through fresh_home.sh --warm (the
#                    shared cache seeded in, a green boot's grown cache promoted by fresh_home's own rules), each under
#                    scripts/gpu-exclusive.sh for itself (re-entrant under a holder), on the caller's DISPLAY or its own
#                    Xvfb (60-99, 1920x1080x24, killed by its recorded pid); prints each boot's wall and the cache's size;
#                    exits 0 when every boot passed (a failed boot's log kept under <tests-dir>/.evidence by fresh_home).
#   --check          the answer alone, never a boot: exit 0 warm, 3 cold. READ-ONLY, like --where, --key and --cold-key: it
#                    writes and deletes nothing; with JAH_SHADER_CACHE_ROOT unset it reads the root the tree recorded.
#   --no-store       boot cold with no box cache root named, on purpose (a box with none). Without it, a call that would boot a
#                    cache cold with JAH_SHADER_CACHE_ROOT unset is REFUSED (exit 2) with the line to run (the errors audit B13).
#   --where <kind>   THE SHARED CACHE's DIRECTORY for <kind> (app or engine) in the box root, printed, exit 0 - the display state
#                    the CALLER's (DISPLAY set: display, else headless), or the one named: <kind>.display (the warm-up's - its
#                    boots always have one) or <kind>.headless; exit 3 with no root (the tree's own then). fresh_home.sh's one
#                    way to name it.
#   --rig            a DISPLAY that is not a rig (outside :60-:99 - :0 is the OWNER's) is set aside and the tree's rig taken;
#                    without it such a DISPLAY is REFUSED (exit 2) before any boot (URGENT #195; scripts/display-guard.sh).
#   --key           THE TREE's SHADER KEY alone (below), printed, exit 0 - its one definition, read by a row that keeps
#                    a cache of its own (shader.async_after_open.seed's stamp, URGENT #125), never a second formula.
#   --cold-key       THE COLD ROWS' KEY alone, printed, exit 0 (WARM-SHARE-1 S3: the KEY's lines - the engine's printed identity
#                    and the GPU with its driver - and the fork's Hlms implementation by content: "THE COLD ROWS' KEY" below);
#                    both keys exit 2 on an unbuilt tree (no identity printed, no fork Hlms implementation found).
#   --tests-dir <d>  the shared cache's directory (default <build>/tests) - the guard row's own scratch.
#   --app <exe>      the app the boot runs (default <build>/bin/Jahshaka) - the guard row's fake, which compiles nothing.
#   --cold-rows <f>  the cold rows' list cold-on runs (default <build>/tests/test-cold-rows.txt) - the guard
#                    row's fake.
#   --cold-of <rows> cold-on for THESE rows of that list alone (a comma list; rig.sh run's step names the cold rows it runs)
#   --only <boots>   THE BOOTS THIS CALL MAY RUN, one or a comma list (URGENT #103 + #106): app-off, app-on, engine-off,
#                    engine-on, cold-on; `app` = app-off,app-on and `engine` = engine-off,engine-on (the pairs, for a hand
#                    run that accepts both waits in one call); none = all five, in that order. ONE BOOT A CALL is the form a caller
#                    with a foreground limit uses (the lead's util.warm_app_cache: four calls): a cold tree's boots measured
#                    382 s + 332 s with the driver cache off (#103), and `--only app` (both of the app's boots) ran 9 m 37 s,
#                    226 s of it the card's wait, 25 s short of the harness's 10-minute call (#106). With --check it answers
#                    for the named boots alone.
#   --budget <s>     the call's whole bound (default 1170: a 1200-s call window less 30 s — RUN IT IN THE BACKGROUND; the card is
#                    shared and one hold runs up to 10 min, so a boot's wait must cover a full hold, URGENT #130). THE CARD's WAIT IS
#                    NEVER INSIDE A BOOT's BUDGET: each boot takes the lock for itself (scripts/gpu-exclusive.sh) and waits at
#                    most the budget left less the boot's own estimate (its last measured wall, <tests-dir>/.warm-walls; the
#                    first warm of a tree the cold walls measured below), never under a tenth of the budget (at most 60 s)
#                    for the call's first boot (the smallest call there is); the card held past it = exit 75, nothing
#                    more booted - call again (once; a second 75 is a finding). A later boot that no longer fits the budget left is not started: exit 75 with
#                    the boots left named.
# EXITS: 0 warm, or every boot asked for passed; 1 a boot failed (its log named); 2 an unbuilt tree; 3 cold under --check,
# or an `-on` boot asked for without its `-off` boot's cache warm (nothing booted); 64 a bad flag; 75 the card stayed held
# or the budget ran out (call again).
# THE STAMP IS WRITTEN ONLY WHEN THE SHARED CACHE HOLDS THE BOOT's: promoted (fresh_home.sh: "REPLACED", or its rule (2)
# silently), merged (its rule (3): "MERGED"), or nothing to promote (the boot compiled nothing the shared cache lacked). A
# promotion fresh_home did not make - its rule (3)'s merge refused ("NOT merged"), or its lock not had ("no promotion") -
# leaves the stamp unwritten: the cache stays cold at the key and the next call warms again (exit 0: the boot passed).
# THE TWO-BOOT LAW (URGENT #100 + #102b, 2026-10-28; each boot its own call since #106): a cache is warmed by TWO boots of
# the SAME exe, in order, each only where it is cold:
#   <cache>-off  the driver's disk cache OFF (__GL_SHADER_DISK_CACHE=0): every pipeline is compiled by the driver INTO the
#                engine's VkPipelineCache, the one every exe loads - a pipeline the NVIDIA driver served from its own disk
#                cache was never written into it, and the first engine row after a "warm" verdict compiled 67 s of ray
#                pipelines and timed out (#100). Stamp <shared>.warm-key: this key and the shared cache's layer keys.
#   <cache>-on   the driver's disk cache ON, the engine's cache warm now: the driver keeps its cache PER EXECUTABLE
#                (GLCache/<...>/<exe key>.bin) and the -off boot stores nothing in it, so after a shader change the first
#                rows of this exe compiled every pipeline in the driver from cold - past the 60-s cap AT BOOT, and a row
#                killed at the cap stores nothing: the loop (#102b, 8 app rows on urgent-102). This boot stores the
#                driver's compile DURING the run (measured: written mid-run; the exit-only teardown loses nothing). Stamp
#                <shared>.driver-key: this key and the exe's NAME - the driver keys its per-exe cache on the name, not
#                the path or the build: measured (HARNESS-1, 2026-10-29), this tree's new Jahshaka (another path,
#                another ELF build id) grew the same GLCache .bin another tree's Jahshaka had written 30 min before, so
#                a relink at the same key needs no -on boot; NVIDIA documents nothing (the rest of its key unverified).
#                THE RESIDUE: every other exe (each test fixture) keeps a cold driver cache after a shader change and
#                pays that compile ONCE on its first run - stored during the run, never awaited at its exit
#                (irisgl/tests/support/enginetesthelpers.h).
# THE COLD ROWS (cold-on; URGENT #119 + #122, HARNESS-4): a row declared COLD makes its own cache, so no boot above
#   reaches it. An ENGINE row so declared (its fixture states its own cache: frame.streaming_picture's shaderCacheOff,
#   frame.monitor_pop's own dir) boots on NO shared pipeline cache, so every pipeline it creates is the NVIDIA driver's,
#   from that exe's own driver cache alone (keyed per executable): after a shader change rq_reflect's ahead build took
#   117-121 s in nvvm (BUGS-8's gdb: the teardown joins it), the 60-s cap killed the row, nothing was stored, red at
#   every run. An APP row so declared keeps a cache keyed on the shaders (shader.async_after_open.seed: its startup
#   seed, a 64-s boot of the epic World Mode whenever its stamp is stale, timed out at 60.04 s on 8B's check, the row
#   behind it NOT RUN). The cold-on boot runs every command of <build>/tests/test-cold-rows.txt (written at generate
#   time from the COLD registrations with each row's test tier, irisgl/tests/cmake/rows.cmake _jah_cold_row) once, UNCAPPED (the
#   call's end, never the 60-s cap), the driver's cache ON, ONE ROW AT A TIME, EACH ITS OWN HOLD (tests/support/
#   warm_cold_rows.sh; SHIP-CUT-2 0b, URGENT #155: run all at once, a prime died out of GPU memory and was stamped).
#   A STAMP PER ROW, written only for a run the runner judged PRIMED (it ended GREEN on the cache it made - a failed prime never
#   stamps, TEST-COST-1 E1; a seed fresh after it) whose
#   own state holds bytes (REDS-C5: prime_carries - a COLD engine row's driver cache is its own, irisgl/tests/cmake/rows.cmake
#   _jah_cold_driver_cache; a stamp whose bytes have gone reads cold):
#   <tests>/.cold-rows/<row>.driver-key - the COLD key (--cold-key; NOT COVERED: a fork edit outside ShaderCompilePath.txt and
#   Components/Hlms that changes shader text - "THE COLD ROWS' KEY" below), the row's line digest (its command: a new or changed
#   COLD row reads cold) and the BUILT digest, every staged media file by content: what a row's own cache stamp keys on beyond
#   this key (the seed's stamp is this key, all of bin/media by content and the fork's BUILT_FROM; never a binary's bytes -
#   URGENT #125). Only the rows not primed at the key run; the prime's cost is printed per row. THE BOX's STATE (WARM-SHARE-1
#   S3; with a root): each PRIMED row's prime - its stamp, its private driver cache, its startup seed - is published to
#   <root>/state/cold/<the stamp's hash>/ by temp-then-rename, and a tree cold for a row whose entry exists COPIES it in (the
#   driver writes its cache in place) - no boot, no card; the seeded library template the same, <root>/state/seedhome/<seed key>/;
#   the state kept under JAH_SHADER_STATE_CAP_MB (default 8192), its oldest entries (by last use) removed first. A row on the
#   shared cache needs none of it - measured, with an EMPTY driver cache rtreflect.sphere_glint built all 13 ray
#   pipelines through the shared VkPipelineCache in 1.04 s. A fixture that states its own cache while registered warm is
#   refused at its start (enginetesthelpers.h), so this list cannot miss one of those.
# THE CACHES:
#   app     <tests-dir>/.shadercache (the app rows', fresh_home --warm): `Jahshaka --engine-selftest` - the app's own
#           startup warm-up gate (the born World's set: Epic, every feature) PLUS the self-test's five poses (the default
#           scene's two, the motion pose, fixture B on its rays, the mover) - a superset of the warm-up path, and
#           the set of the row the cap broke first (app.engine_selftest_validation) - THEN, in the same home, one
#           `--script tests/support/warm_tier.js` boot per test tier the rows declare (<build>/tests/test-boot-sets.txt,
#           written at configure; tests/support/warm_app_boot.sh): a row's tier draws its own permutations of the born
#           World (HARNESS-1, measured: log.engine at epic + photon built 3 pbs permutations and 256,658 bytes of
#           pipelines on every run, and the 31 rows a WARM fixture seeds never promote). The stamp's third line is the
#           sets file's digest: a new tier reads cold.
#   engine  <tests-dir>/.shadercache-engine (the CLASS engine rows', fresh_home --warm --cache engine, irisgl/tests/cmake/rows.cmake
#           jah_gpu_row): jahlab on photon-rough at Epic, a few frames - the ray tier's every pipeline (the
#           gather, the reflection and its compact pass, the resolve, the temporal, the filter) and the photon envs' Hlms
#           set the lab rows share (--lab <exe>, default <build>/bin/jahlab).
# EVERY PROCESS A BOOT RUNS PRINTS ITS COMPILE REPORT (SHADER-SYSTEM-1 stage 8) on its stdout, ONE result line each:
# `compile-report: {feedback, cap, dropped, entries (counted), totals, layers}` - the self-test at its end, each tier boot
# (warm_tier.js), the lab's boots through tests/support/warm_report.js (`LAB JS LOG: compile-report: ...`); the warm-up
# shows every one (REPORT_LINE).
# What a row draws beyond its tier's born World (its own scene, a sample, an engine fixture's content) it compiles once
# more: a row wrapped by fresh_home.sh --warm promotes it on its own green run (every engine row; GPU rows run one at a
# time, so the generation is its seed's); a row seeded by a WARM fixture (fresh_home.sh --setup) never promotes - its
# content beyond the born World compiles on every run (the residue named, HARNESS-1). ONE answer for the boots named: "warm at <key>" when every one is, else "cold at <key>:
# <each cold boot's why>" (exit 3 under --check; else their boots, in order).
set -u
BUILD=""; CHECK=0; KEYONLY=0; COLDKEYONLY=0; TESTS=""; APP=""; LAB=""; ONLY=""; BUDGET=1170; COLDROWS=""
ARGV=("$0" "$@"); TAKE_RIG=0; FAKED=""; NOSTORE=0; WHERE=""; COLDOF=""; COLDOF_SET=0  # (URGENT #195: the call as given, for the refusal's safe line)
while [ $# -gt 0 ]; do
    case "$1" in
        --check) CHECK=1; shift ;;
        --rig) TAKE_RIG=1; shift ;;
        --key) KEYONLY=1; shift ;;
        --no-store) NOSTORE=1; shift ;;
        --cold-key) KEYONLY=1; COLDKEYONLY=1; shift ;;
        --where) WHERE="${2:?--where needs app or engine}"; shift 2
                 case "$WHERE" in app|engine|app.display|app.headless|engine.display|engine.headless) ;;
                     *) echo "warm-app-cache: --where app|engine[.display|.headless], not $WHERE" >&2; exit 64 ;; esac ;;
        --tests-dir) TESTS="${2:?--tests-dir needs a directory}"; FAKED="$FAKED --tests-dir"; shift 2 ;;
        --app) APP="${2:?--app needs an executable}"; FAKED="$FAKED --app"; shift 2 ;;
        --lab) LAB="${2:?--lab needs an executable}"; FAKED="$FAKED --lab"; shift 2 ;;
        --cold-rows) COLDROWS="${2:?--cold-rows needs a file}"; FAKED="$FAKED --cold-rows"; shift 2 ;;
        --cold-of) COLDOF="${2?--cold-of needs rows}"; COLDOF_SET=1; shift 2 ;;
        --only) ONLY="${2:?--only needs a boot}"; shift 2 ;;
        --budget) BUDGET="${2:?--budget needs seconds}"; shift 2
                  case "$BUDGET" in ""|*[!0-9]*) echo "warm-app-cache: --budget <seconds>, not $BUDGET" >&2; exit 64 ;; esac ;;
        -*) echo "warm-app-cache: unknown flag $1" >&2; exit 64 ;;
        *) BUILD="$1"; shift ;;
    esac
done
ALL="app-off app-on engine-off engine-on cold-on"
SEL=""
for o in $(echo "${ONLY:-$ALL}" | tr ',' ' '); do
    case "$o" in
        app) SEL="$SEL app-off app-on" ;;
        engine) SEL="$SEL engine-off engine-on" ;;
        app-off|app-on|engine-off|engine-on|cold-on) SEL="$SEL $o" ;;
        *) echo "warm-app-cache: --only takes app-off, app-on, engine-off, engine-on, cold-on (or the pairs app, engine), not $o" >&2
           exit 64 ;;
    esac
done
SEL=$(for b in $ALL; do case " $SEL " in *" $b "*) printf '%s ' "$b" ;; esac; done)
USAGE="usage: warm-app-cache.sh <build-dir> [--check] [--rig] [--only <boot>[,<boot>...]] [--budget <s>] [--tests-dir <dir>] [--app <exe>] [--lab <exe>] [--cold-rows <file>] [--cold-of <row>[,<row>...]]"
[ -n "$BUILD" ] && [ -d "$BUILD" ] || { echo "$USAGE" >&2; exit 64; }
BUILD=$(cd "$BUILD" && pwd)
HERE=$(cd "$(dirname "$0")" && pwd)
SRC=$(cd "$HERE/.." && pwd)
# THE WARM-UP's OWN BOOTS run on the caches they are warming: fresh_home.sh --warm's stamp check (URGENT #140) is not theirs
export JAH_WARM_CHECK=0
# THE SHIPPED SEED OFF (URGENT #143): the warm-up compiles the build's own pipelines into the shared caches every row links,
# never serves a tree's bin/shadercache-seed - the rows boot with JAHSHAKA_SHADER_SEED=none (irisgl/tests/cmake/vram_rows.cmake)
export JAHSHAKA_SHADER_SEED=none
TESTS=${TESTS:-$BUILD/tests}
# A READ-ONLY CALL (--check, --where, --key, --cold-key) WRITES AND DELETES NOTHING (B2-TRAIN's red, 2026-11-29: a --check run
# with the root unset deleted the tree's record of the box root, and every later row of that call booted on no shared cache)
RO=0; { [ "$CHECK" = 1 ] || [ -n "$WHERE" ] || [ "$KEYONLY" = 1 ]; } && RO=1

# ---- THE KEY: THE ENGINE's PRINTED IDENTITY (the header) ------------------------------------------------------------
# THE CARD - its name, driver and PCI id - READ ONCE A CALL, by ONE query (the key's `gpu` line, the box directories' names,
# the seed's environment; each box_dir re-queried it: 90 nvidia-smi a tooling.warm_off_taken run, its price over a CPU row's
# 10 s at landing 123). A TOY FEEDS IT (CODING_RULES § 6: a toy never reads the live box): JAH_GPU_FAKE="<name>, <driver>,
# <pci id>", the query's own csv. A FED CARD IS A TOY's INPUT, NEVER A REAL CALL's (TEST-COST-1 E1; FINAL-READ-b3d361954.md item 1:
# honoured by every call and counted as no fake, an operator's box-wide export would key the real store on a toy card with no
# line): a call that WRITES (not --check/--where/--key) with it is a toy's shape (FAKED: no build-first, the box root unused
# unless the toy says the root is its own scratch, JAH_CACHE_ROOT_ALLOW_FAKES=1), and one with no other toy input and no such
# word - a REAL warm-up - is REFUSED (exit 2) before it reads the card or writes a byte. A read-only call writes nothing: it
# answers for the fed card's directory and key (the root toys' fresh_home.sh --where, under the toy's own root)
if [ -n "${JAH_GPU_FAKE+set}" ] && [ "$RO" = 0 ]; then
    if [ -z "$FAKED" ] && [ "${JAH_CACHE_ROOT_ALLOW_FAKES:-}" != 1 ]; then
        echo "warm-app-cache: REFUSED (exit 2): JAH_GPU_FAKE is set (\"$JAH_GPU_FAKE\") on a REAL warm-up of $BUILD - a fed card is a" \
             "toy's input (CODING_RULES § 6); a real warm-up reads the card itself: env -u JAH_GPU_FAKE ${ARGV[*]}" >&2
        exit 2
    fi
    FAKED="$FAKED JAH_GPU_FAKE"
fi
[ "$RO" = 1 ] || mkdir -p "$TESTS"
CARD=${JAH_GPU_FAKE-$(nvidia-smi --query-gpu=name,driver_version,pci.device_id --format=csv,noheader 2>/dev/null | head -1)}
GPU_LINE="gpu ${CARD%, *}"; [ -n "$CARD" ] || GPU_LINE="gpu unknown"
GPU_PCI=""; [ -z "$CARD" ] || GPU_PCI=${CARD##*, }
# THE KEY's ONE READER (4B.6: a warm-up of engine boots needs no app): the engine's lines are jahlab's print - the app prints the
# same bytes (shadercache.identity_print, law 4) - and the startup pass's two ids are the build's generated header, which the
# app's own print reads them from (cmake/startup_pass_id.py). The app's `identity` line is not a term: it composes pass-code,
# media and cache (startuppass::passKey, src/app/startuppasskey.h), each a line of its own here
identity_inputs() {   # the build's own lab prints them (never --lab: a guard row's fake boots, the build says what it is)
    local p x="$BUILD/bin/jahlab" h="$BUILD/generated/jah_startup_pass_id.h" ids
    p=$("$x" --print-shader-identity 2>/dev/null) && printf '%s\n' "$p" | grep -q '^engine-identity ' ||
        { echo "warm-app-cache: no shader identity from $x --print-shader-identity (build the tree first)" >&2; return 1; }
    ids=$(sed -n 's/^#define JAH_STARTUP_PASS_CODE_ID "\([0-9a-f]*\)"$/pass-code \1/p
                  s/^#define JAH_STARTUP_PASS_SOURCES_ID "\([0-9a-f]*\)"$/pass-sources \1/p' "$h" 2>/dev/null)
    case "$ids" in "pass-code "?*"
pass-sources "?*) ;; *) echo "warm-app-cache: no startup pass ids (pass-code, pass-sources) in $h (build the target JahStartupPassId)" >&2; return 1 ;; esac
    printf '%s\n' "$p" | grep -v '^shader-identity '
    printf '%s\n' "$ids"
    printf '%s\n' "$GPU_LINE"
}
# THE BINARIES IT KEYS ON AND BOOTS, BUILT FIRST (URGENT #248, GT-1 launch 21: a `--code` relinked the app but not jahlab, and
# the engine-off boot - jahlab's - stamped the box store warm at the app's identity with the OLD ray SPIR-V): jahlab and the
# startup pass's generated id (the key's two sources; jahlab boots the engine's pair), and the app when an app boot is
# selected (--only; a cold row boots it when the engine's suite did not register it: its directory is not under tests/irisgl) - by scripts/row_targets.py --ensure (a current target is ninja's no-op). A read-only call builds nothing, and nor does
# a TOY's call (any of --tests-dir/--app/--lab/--cold-rows: it boots its fakes, and its build dir may be a real tree's). Nor does
# a call INSIDE A CARD's HOLD whose binaries were built before it (JAH_BUILT_FIRST=1: rig.sh run's warm-up, row_boots.py
# --build-first; the lead's ruling 27 (b) - a build inside the hold asked a build place with the card held and idle)
if [ "$RO" = 0 ] && [ -z "$FAKED" ] && [ "${JAH_BUILT_FIRST:-}" != 1 ]; then
    FIRST=("$BUILD/bin/jahlab" "$BUILD/generated/jah_startup_pass_id.h")
    case " $SEL" in *" app-"*) FIRST+=("$BUILD/bin/Jahshaka") ;;
        *" cold-on "*) awk -F '\t' -v set="$COLDOF_SET" -v want=",$COLDOF," '(set == 0 || index(want, "," $1 ",")) && index($2 "/", "/tests/irisgl/") == 0 { n++ }
                                 END { exit !n }' "$BUILD/tests/test-cold-rows.txt" 2>/dev/null && FIRST+=("$BUILD/bin/Jahshaka") ;;
    esac
    python3 "$SRC/scripts/row_targets.py" --ensure -- "${FIRST[@]}" \
        | sed 's/^row_targets: /warm-app-cache: /' >&2
    [ "${PIPESTATUS[0]}" = 0 ] || { echo "warm-app-cache: REFUSED (exit 2): the binaries it boots did not build - nothing booted" >&2; exit 2; }
fi
FULL=$(identity_inputs) || exit 2
# THE KEY's NAMED LINES (the header), in this order; one missing = no key
KEY_TERMS="layer.pipeline layer.microcode layer.hlms layer.compute cache ray-spirv media pass-sources gpu"
INPUTS=$(for t in $KEY_TERMS; do printf '%s\n' "$FULL" | grep -m1 "^$t " || { echo "warm-app-cache: no \`$t\` line in $BUILD/bin/jahlab --print-shader-identity (a build older than the key's terms: build the tree)" >&2; echo MISSING; }; done)
case "$INPUTS" in *MISSING*) exit 2 ;; esac
KEY=$(printf '%s\n' "$INPUTS" | sha256sum | cut -c1-16)
# THE BOX ROOT (the header): refused to a toy's shape unless the toy says the root is its own scratch (URGENT #193's class: a toy
# under an inherited root wrote toy caches where every tree reads). A READ-ONLY call with the root UNSET (set but empty = none)
# reads the one the tree's warm-up recorded (<tests>/.shadercache-root), as fresh_home.sh does: it answers for the cache the
# warm-up put there (a row under jah_no_warm_store, a hand run), never for a tree-local cache the box store replaced
if [ -n "${JAH_SHADER_CACHE_ROOT+set}" ]; then ROOT=$JAH_SHADER_CACHE_ROOT
elif [ "$RO" = 1 ]; then ROOT=$(head -1 "$TESTS/.shadercache-root" 2>/dev/null || true)
else ROOT=""; fi
if [ -n "$ROOT" ] && [ -n "$FAKED" ] && [ "${JAH_CACHE_ROOT_ALLOW_FAKES:-}" != 1 ]; then
    [ -n "$WHERE" ] || echo "warm-app-cache: the box cache root is NOT used - this call overrides$FAKED (a toy's shape; a root toy sets JAH_CACHE_ROOT_ALLOW_FAKES=1 with its own scratch root)"
    ROOT=""
fi
# (the boots' fresh_home.sh reads the root it is HANDED, set but empty = none - never the tree's record behind a refused root)
export JAH_SHADER_CACHE_ROOT="$ROOT"
box_dir() {   # <kind> <display|headless>
    echo "$ROOT/$1/$(printf '%s\n' "$INPUTS" | sed -n 's/^cache //p')-$(printf '%s\n' "$INPUTS" | sed -n 's/^media //p' | cut -c1-16)-$(printf '%s\n' "$GPU_LINE" | sha256sum | cut -c1-16).$2"
}
if [ -n "$WHERE" ]; then
    [ -n "$ROOT" ] || exit 3
    # (<kind>.display / <kind>.headless: that state's directory - the warm-up's boots always have a display - else the caller's)
    case "$WHERE" in
        *.*) box_dir "${WHERE%.*}" "${WHERE#*.}" ;;
        *) box_dir "$WHERE" "$([ -n "${DISPLAY:-}" ] && echo display || echo headless)" ;;
    esac
    exit 0
fi
# THE COLD ROWS' KEY (WARM-SHARE-1 S3; TE-WARM-WHY (C) before it): a COLD row boots on no shared engine cache - every pipeline is
# the NVIDIA driver's, from that exe's own driver cache, which keys a pipeline on the SPIR-V it is handed (and the GPU and
# driver). Its key is the FULL print (TEST-COST-1 call 11: the engine's build id KEPT - an engine edit can move the SPIR-V a
# cold row hands its driver, and no record counts a driver compile) - the engine's printed identity (the four layer keys: the cache's code id, the three
# compile-path ids, glslang, the build type; the engine's build id; the ray SPIR-V; the staged media; the startup pass) and the
# GPU with its driver version - PLUS the one term the identity does not hold: THE FORK's Hlms IMPLEMENTATION (the lead's ruling
# 2026-11-23, from TE-WARM-C's final read): Components/Hlms/{Pbs,Unlit,Common} WRITE shader text - OgreHlmsPbs.cpp 139
# setProperty/setPiece calls, OgreHlmsUnlit.cpp 50 - and are in no compile-path id (a ShaderCompilePath group would re-parse the
# engine's cache too, which keys on the merged properties and needs no such term). Hashed by content: every file under
# Components/Hlms/*/src and */include of the fork the build names (CMakeCache OGRE_NEXT_SOURCE), by its path under
# Components/Hlms; IT FAILS CLOSED (the lead's ruling 2026-11-23): no such tree gives NO key (exit 2, --key too). NOT COVERED,
# by design and written here for the next reader: a fork edit OUTSIDE ShaderCompilePath.txt and Components/Hlms that changes
# generated shader TEXT - OgreMain's Forward+ family (OgreForwardPlusBase, OgreForward3D, OgreForwardClustered),
# OgreHlmsLowLevel, OgreRadialDensityMask, Components/Atmosphere's OgreAtmosphereNpr (read 2026-11-23) - and the cold row's
# driver then compiles those pipelines under its cap, once (slow, never wrongly green). A cold row caught compiling after a
# move no term saw is a FINDING: its file joins ShaderCompilePath.txt or this key's Hlms term, its toy red first.
cold_inputs() {
    local hd
    printf '%s\n' "$FULL"
    hd="$(sed -n 's/^OGRE_NEXT_SOURCE:PATH=//p' "$BUILD/CMakeCache.txt" 2>/dev/null | head -1)/Components/Hlms"
    [ "$hd" != /Components/Hlms ] && [ -n "$(cd "$hd" 2>/dev/null && find . -mindepth 3 -path './*/src/*' -type f | head -1)" ] ||
        { echo "warm-app-cache: no fork Hlms implementation at $hd (OGRE_NEXT_SOURCE in $BUILD/CMakeCache.txt; build the tree first)" >&2; return 1; }
    echo "hlms-impl $(cd "$hd" && find . -mindepth 3 \( -path './*/src/*' -o -path './*/include/*' \) -type f -print0 | LC_ALL=C sort -z | xargs -0 sha256sum | sha256sum | cut -c1-64)"
}
COLD_INPUTS=$(cold_inputs) || exit 2
CKEY=$(printf '%s\n' "$COLD_INPUTS" | sha256sum | cut -c1-16)
[ "$KEYONLY" = 1 ] && { if [ "$COLDKEYONLY" = 1 ]; then echo "$CKEY"; else echo "$KEY"; fi; exit 0; }
# THE KEY's INPUTS KEPT BESIDE EVERY STAMP (TE-WARM-WHY (A), the lead's ruling 2026-11-22): a stamp names its key, a hash - "the
# key moved" said nothing of WHICH term moved (the engine? the staged media? the ray SPIR-V?). Every stamp written at KEY gets
# <stamp>.inputs, the identity's lines at that moment; a later "the key moved" names the terms whose lines differ.
stamp_inputs() { printf '%s\n' "${2:-$INPUTS}" > "$1.inputs"; }   # <stamp> [<inputs>: the cold rows' own]
moved_terms() {   # <stamp> [<inputs>]: " - moved: <term>, <term>" when its kept inputs differ from this build's, else nothing
    [ -f "$1.inputs" ] || return 0
    local m
    m=$(printf '%s\n' "${2:-$INPUTS}" | awk 'NR == FNR { old[$1] = $0; next } { seen[$1] = 1; if (old[$1] != $0) print $1 }
            END { for (k in old) if (!(k in seen)) print k }' "$1.inputs" - | LC_ALL=C sort -u | tr '\n' ',' | sed 's/,$//; s/,/, /g')
    [ -n "$m" ] && echo " - moved: $m"
}
layer_keys() {   # the shared cache's per-layer keys (its manifest's FIFTH field, as fresh_home.sh keys_differ reads it; a
    # version-3 manifest's sixth is the layer's raw length - read as the key, every same-key promotion that grew a layer read
    # "replaced at another key since": ROW-BUDGET-3), sorted, one line
    [ -f "$1/cache-manifest.txt" ] && awk '$1 == "file" { print $5 }' "$1/cache-manifest.txt" | LC_ALL=C sort -u | tr '\n' ' '
}
cold_why() {   # <shared> <stamp> [<sets digest>]: empty when warm at the key, else why not
    if [ ! -f "$2" ]; then echo "no warm-up recorded"
    elif [ "$(sed -n 1p "$2")" != "$KEY" ]; then echo "the key moved (warmed at $(sed -n 1p "$2")$(moved_terms "$2"))"
    elif [ ! -f "$1/cache-manifest.txt" ]; then echo "the shared cache is gone"
    elif [ "$(sed -n 2p "$2")" != "$(layer_keys "$1")" ]; then echo "the shared cache was replaced at another key since"
    elif ! torn=$(python3 -I "$SRC/irisgl/tests/support/shadercache_check.py" "$1"); then   # its stderr (#132's fallback line) passes
        echo "the shared cache fails its own manifest ($torn) - the engine would boot every row seeded from it cold"
    elif [ $# -ge 3 ] && [ "$(sed -n 3p "$2")" != "$3" ]; then echo "the rows' test tiers changed since (test-boot-sets.txt)"
    elif [ ! -s "$2.used" ]; then echo "no list of the warm-up's own modules beside its stamp (the shared cache is a union: a" \
        "row that reads it reads only that list, NONDET-1 stage 4)"
    elif [ ! -s "$2.used.modules" ]; then echo "no copy of the warm-up's own modules beside its stamp (the census rows read the" \
        "tree's own copy, never the shared cache another tree's promotion replaces: URGENT #254)"
    fi
}
# THE ROWS' TEST TIERS (tests/CMakeLists.txt writes them at configure): the app-off boot boots each once after the self-test
SETS="$BUILD/tests/test-boot-sets.txt"
SETS_DIGEST="sets $( [ -f "$SETS" ] && sha256sum < "$SETS" | cut -c1-16 || echo none)"
APP_SHARED="$TESTS/.shadercache"; APP_STAMP="$TESTS/.shadercache.warm-key"; APP_DSTAMP="$TESTS/.shadercache.driver-key"
ENG_SHARED="$TESTS/.shadercache-engine"; ENG_STAMP="$TESTS/.shadercache-engine.warm-key"
# WITH A ROOT the shared caches are the box's (the warm-up's boots run on a display), the tree's record names the root for its
# rows (fresh_home.sh reads it when JAH_SHADER_CACHE_ROOT is unset: a row run by hand); without one the record goes
MEMO=""
if [ -n "$ROOT" ]; then
    APP_SHARED=$(box_dir app display); ENG_SHARED=$(box_dir engine display); MEMO="$ROOT/memo/$KEY.display"
    if [ "$RO" = 0 ]; then
        mkdir -p "$ROOT/app" "$ROOT/engine" "$ROOT/memo" ||
            { echo "warm-app-cache: the box cache root $ROOT cannot be written" >&2; exit 2; }
        printf '%s\n' "$ROOT" > "$TESTS/.shadercache-root.$$" && mv -f "$TESTS/.shadercache-root.$$" "$TESTS/.shadercache-root"
    fi
elif [ -z "$FAKED" ] && [ "$RO" = 0 ]; then
    rm -f "$TESTS/.shadercache-root"
fi
ENG_DSTAMP="$TESTS/.shadercache-engine.driver-key"
APPX="${APP:-$BUILD/bin/Jahshaka}"; LABX="${LAB:-$BUILD/bin/jahlab}"
REPORT_LINE='^(LAB JS LOG: )?compile-report: '   # a boot's process's compile report (the header's EVERY PROCESS)
COLDROWS="${COLDROWS:-$BUILD/tests/test-cold-rows.txt}"; COLD_SDIR="$TESTS/.cold-rows"
# THE COLD ROWS A CALL IS FOR (REDS-C2: rig.sh run asked cold-on for its one row and primed all 37, ~4 min of card): --cold-of
# <row>[,<row>...] narrows the cold-on boot - its check, its takes from the box and its primes - to those rows of the list (none
# named: none); every other row keeps its stamp. The narrowed list is this call's own file, removed at its exit.
COLDOF_FILE=""
if [ "$COLDOF_SET" = 1 ] && [ -s "$COLDROWS" ]; then
    COLDOF_FILE="$TESTS/.cold-rows-of.$$"; trap 'rm -f "$COLDOF_FILE"' EXIT
    awk -F '\t' -v want=",$COLDOF," 'index(want, "," $1 ",")' "$COLDROWS" > "$COLDOF_FILE" || exit 2
    COLDROWS=$COLDOF_FILE
fi
built_digest() {   # every staged media file's CONTENT, by its path under bin/media - what a cold row's own cache may
    # key on beyond the key (the seed's stamp hashes all of bin/media by content). NOT an exe's or the app's bytes: a relink
    # changes no shader (URGENT #125: keyed on the app's size and time, the seed and this boot re-ran ~160 s at every commit).
    # NOT the files' times or the tree's path (CODING_RULES §6, #154's rule: two trees at one key read 6 of 6 cold stamps
    # apart - a fresh tree's media staged at another time read "rebuilt since"): ~4 MB, ~30 ms
    ( cd "$BUILD/bin/media" 2>/dev/null && find . -type f -print0 | LC_ALL=C sort -z | xargs -0 -r sha256sum )
}
built_key() { echo "built $(built_digest | sha256sum | cut -c1-16)"; }
# EVERY SPELLING of the tree (the stage-1 audit's finding 11: ~/Developer is a symlink to /mnt/work/Developer - a call made
# through the other spelling than the configure's left the lines unstripped and every stamp stale): the logical and the
# physical path of each, and the spellings its CMakeCache records (CMAKE_CACHEFILE_DIR / CMAKE_HOME_DIRECTORY)
tree_neutral() {   # <text>: every spelling of this build written <build>, of this source tree <src>
    local l=$1 x
    for x in "$BUILD" "$(cd "$BUILD" 2>/dev/null && pwd -P)" "$(sed -n 's/^CMAKE_CACHEFILE_DIR:INTERNAL=//p' "$BUILD/CMakeCache.txt" 2>/dev/null)"; do
        [ -n "$x" ] && l=${l//"$x"/<build>}
    done
    for x in "$SRC" "$(cd "$SRC" 2>/dev/null && pwd -P)" "$(sed -n 's/^CMAKE_HOME_DIRECTORY:INTERNAL=//p' "$BUILD/CMakeCache.txt" 2>/dev/null)"; do
        [ -n "$x" ] && l=${l//"$x"/<src>}
    done
    printf '%s' "$l"
}
row_digest() {   # <the row's line>: its command, its tier, its dir - the tree's own paths written <build> and <src> first
    # (CODING_RULES §6: the line carries the tree's spelling, test-cold-rows.txt; a tree path in a stamp made every other
    # tree's stamp read "its registration changed")
    echo "row $(tree_neutral "$1" | sha256sum | cut -c1-16)"
}
cold_stamp() { printf '%s\n%s\n%s\n' "$CKEY" "$(row_digest "$1")" "$BUILT_KEY"; }   # <line>: a primed row's stamp
row_stamp_why() {   # <row> <line>: empty when this row's prime ran at this key, for this command, on this build
    local st="$COLD_SDIR/$1.driver-key"
    if [ ! -f "$st" ]; then echo "no prime recorded"
    elif [ "$(sed -n 1p "$st")" != "$CKEY" ]; then echo "the cold key moved (primed at $(sed -n 1p "$st")$(moved_terms "$st" "$COLD_INPUTS"))"
    elif [ "$(sed -n 2p "$st")" != "$(row_digest "$2")" ]; then echo "its registration changed"
    elif [ "$(sed -n 3p "$st")" != "$BUILT_KEY" ]; then echo "the staged media rebuilt since"
    elif ! row_carries "$2"; then echo "its prime's bytes are gone (none in: $(row_state "$2" | tr '\n' ' ' | sed 's/ $//'))"
    fi
}
# A STAMP SAYS WARM ONLY WHEN THE BYTES IT NAMES EXIST (REDS-C5, the lead's ruling 2026-12-03): a cold row's prime is its own
# state - its private driver cache, its startup seed (row_state) - and a row whose state holds no file with bytes made
# nothing a later run can use. Such a prime was stamped (and published as an entry of no paths, then TAKEN as a stamp alone)
# while its product sat in the box's shared driver cache, which any process outside a hold trims at the driver's default
# 1 GiB cap: after the box's reboot of 2026-12-01 gi.route_landing.{gather,capture,order} were red at a "warm" cache
# (spikes/reds-c5/). Now no stamp is written, no entry published and none taken unless the bytes are there, and a stamp
# whose bytes have gone reads cold.
prime_carries() {   # <base> <rel>...: true when one of the paths under <base> holds a file with bytes
    local base=$1 rel; shift
    for rel in "$@"; do
        [ -n "$rel" ] && [ -n "$(find "$base/$rel" -type f -size +0c -print -quit 2>/dev/null)" ] && return 0
    done
    return 1
}
row_carries() {   # <line>: true when the row's own state in this build holds bytes
    local rels; readarray -t rels < <(row_state "$1")
    prime_carries "$BUILD" "${rels[@]}"
}
stale_seeds() {   # the seed rows whose own freshness check says stale (URGENT #139: a seed keys on the Studio build too)
    bash "$SRC/tests/support/warm_cold_rows.sh" --stale-seeds "$COLDROWS" | tr '\n' ' ' | sed 's/ $//'
}
coldrows_left() {   # "<row> TAB <why>" for every cold row to prime: its stamp not this key's, or a startup seed stale (#139: one
    # re-seed per Studio commit, by the warm-up - uncapped - never inside a capped row: SHIP-CUT-2 0d)
    [ -s "$COLDROWS" ] || return 0
    BUILT_KEY=${BUILT_KEY:-$(built_key)}
    local line row w s
    s=" $(stale_seeds) "
    while IFS= read -r line; do
        [ -n "$line" ] || continue
        row=${line%%$'\t'*}; w=$(row_stamp_why "$row" "$line")
        [ -z "$w" ] && case "$s" in *" $row "*) w="its startup seed is stale (a new Studio build)" ;; esac
        [ -z "$w" ] || printf '%s\t%s\n' "$row" "$w"
    done < "$COLDROWS"
}
coldrows_why() {   # the cold rows: empty when every one is primed at this key and every startup seed among them is fresh
    local l; l=$(coldrows_left)
    [ -n "$l" ] || return 0
    echo "$(printf '%s\n' "$l" | grep -c .) of $(grep -c . "$COLDROWS") to prime: $(printf '%s\n' "$l" | sed 's/\t/ (/; s/$/)/' | tr '\n' ';' | sed 's/;$//; s/;/; /g')"
}
# THE STARTUP PASS's RECORD IS NO TERM OF A CACHE's WARMTH (SHADER-REDS 0d750ac4f, the lead's ruling 2026-11-30): the app's startup
# gate runs its global pass on EVERY launch (a pipeline object is the process's own; src/app/shaderbuildgate.cpp) and never
# reads <cache>/warm-pass.key, so no boot here refreshes it, judges it or promotes for it.
exe_id() {   # <exe>: the name the driver keys its per-exe cache on - its file name (measured below)
    basename "$1"
}
driver_why() {   # <stamp> <exe>: empty when this exe's driver cache was stored at the key, else why not
    if [ ! -f "$1" ]; then echo "no driver-cache boot recorded"
    elif [ "$(sed -n 1p "$1")" != "$KEY" ]; then echo "the key moved (stored at $(sed -n 1p "$1")$(moved_terms "$1"))"
    elif [ "$(sed -n 2p "$1")" != "$(exe_id "$2")" ]; then echo "stored for another exe ($(sed -n 2p "$1"))"
    fi
}
cache_why() {   # <-off boot>: its cache warm at the key (what an -on boot boots on); empty when warm
    case "$1" in
        app-off) cold_why "$APP_SHARED" "$APP_STAMP" "$SETS_DIGEST" ;;
        engine-off) cold_why "$ENG_SHARED" "$ENG_STAMP" ;;
    esac
}
why_of() {   # <boot>: empty when warm
    case "$1" in
        app-off) cache_why app-off ;;
        app-on) driver_why "$APP_DSTAMP" "$APPX" ;;
        engine-off) cold_why "$ENG_SHARED" "$ENG_STAMP" ;;
        engine-on) driver_why "$ENG_DSTAMP" "$LABX" ;;
        cold-on) coldrows_why ;;
    esac
}
what_of() {
    case "$1" in
        app-off) echo "the app rows' cache" ;; app-on) echo "the app exe's driver cache" ;;
        engine-off) echo "the engine rows' cache" ;; engine-on) echo "the lab exe's driver cache" ;;
        cold-on) echo "the cold rows' own caches" ;;
    esac
}
# ---- THE BOX's STATE (WARM-SHARE-1 S3; the header): the cold rows' primes and the seeded library template, shared by key --------
# <root>/state/cold/<hash of a row's stamp>/ = {stamp, stamp.inputs, paths}: a primed row - its stamp and the build-relative
# paths of its own state (row_state), published by temp-then-rename (a half-made entry is a dot-named temp, never read). THE
# BYTES OF A PATH ARE STORED ONCE, HOWEVER MANY ROWS NAME IT (REDS-C5, the lead's ruling 2026-12-03: a COLD engine row's driver
# cache is its EXECUTABLE's, irisgl/tests/cmake/rows.cmake _jah_cold_driver_cache, shared by that exe's rows): <root>/state/cold-files/
# <hash of the cold key, the built digest and the path>/files/<path>, COPIED out of the tree after each prime that grew it and
# installed over the last copy under that entry's own lock (install_dir: <entry>.lock - never two writers).
# <root>/state/seedhome/<seed key>/ the template. A tree TAKES an entry by COPY (take: the driver grows its cache file in
# place, a seed's stamp is written by a test - a link would let one tree write another's), the entry touched (its last use: the
# size cap removes the least recently used first). With no root (a toy, a box with none): nothing published, nothing taken.
STATE=""; [ -n "$ROOT" ] && STATE="$ROOT/state"
take() {   # <src> <dst>: a directory COPIED into a sibling first, then renamed over ours under OUR lock
    local nxt="$2.take.$$"
    mkdir -p "$(dirname "$2")"; rm -rf "${nxt:?}"
    cp -a "$1" "$nxt" || { rm -rf "${nxt:?}"; return 1; }
    install_dir "$nxt" "$2"
}
install_dir() {   # <copy> <dst>: a sibling copy renamed over <dst> under <dst>'s lock; the copy removed when the lock is not had
    ( flock -w 60 9 || exit 1; rm -rf "${2:?}.old.$$"; [ -e "$2" ] && mv "$2" "$2.old.$$"; mv "$1" "$2"; rm -rf "${2:?}.old.$$" ) \
        9>"$2.lock" || { rm -rf "${1:?}"; return 1; }
}
row_state() {   # <line>: the row's own state, one build-relative path a line - its private driver caches (a *CACHE*PATH* value
    # under the build) and its startup seeds (a directory beside its working dir holding tree-key.txt: its own freshness check
    # still judges it, #139)
    local f a v d sd
    readarray -t -d $'\t' f < <(tree_neutral "$1")
    for a in "${f[@]:2}"; do
        for v in $(printf '%s' "$a" | tr '\037' '\n'); do
            case "$v" in *CACHE*PATH*=*) d=${v#*=}; case "$d" in "<build>"/*) [ -d "$BUILD/${d#<build>/}" ] && echo "${d#<build>/}" ;; esac ;; esac
        done
    done
    case "${f[1]}" in "<build>"/*) ;; *) return 0 ;; esac
    for sd in "$BUILD/${f[1]#<build>/}"/*/; do
        sd=${sd%/}; [ -f "$sd/tree-key.txt" ] && echo "${sd#"$BUILD"/}"
    done
    return 0
}
prime_entry() { echo "$STATE/cold/$(cold_stamp "$1" | sha256sum | cut -c1-32)"; }   # <line>
path_entry() { echo "$STATE/cold-files/$(printf '%s\n%s\n%s\n' "$CKEY" "$BUILT_KEY" "$1" | sha256sum | cut -c1-32)"; }   # <path>
entry_carries() {   # <entry>: EVERY path it names has its stored copy and one of them holds bytes (an entry of no paths, or of
    # empty ones, is a stamp alone: never taken, replaced). A PATH WHOSE STORED COPY IS GONE MAKES THE ENTRY TORN (WARMUP-CLASS-1:
    # state_evict removes a path's copy by its own last use while the row entries naming it stay - shadercache.app.cold's entry
    # kept its seed's copy and lost its driver cache's, so every tree at the key tried the copy, primed the row, and its publish
    # kept the entry as whole: the copy was never stored again; spikes/warmup-class-1/repro-torn-entry/)
    local rel some=1
    while IFS= read -r rel; do
        [ -n "$rel" ] || continue
        [ -e "$(path_entry "$rel")/files/$rel" ] || return 1
        prime_carries "$(path_entry "$rel")/files" "$rel" && some=0
    done < "$1/paths"
    return $some
}
state_evict() {   # the state over its cap (JAH_SHADER_STATE_CAP_MB, default 8192): the least recently used entries removed first
    # (the cold primes and the seeded templates only: the -off products under state/off keep their own cap, off_evict)
    local cap=$(( ${JAH_SHADER_STATE_CAP_MB:-8192} * 1024 )) e
    while [ "$(du -skc "$STATE/cold" "$STATE/cold-files" "$STATE/seedhome" 2>/dev/null | tail -1 | cut -f1)" -gt "$cap" ]; do
        e=$(ls -1dtr "$STATE"/cold/*/ "$STATE"/cold-files/*/ "$STATE"/seedhome/*/ 2>/dev/null | head -1)
        [ -n "$e" ] || break
        rm -rf "${e%/}" && echo "warm-app-cache: the box's state over its cap (${cap} KB): ${e%/} removed (the least recently used)"
    done
}
prime_publish() {   # <row> <line>: a row this call PRIMED, its stamp written - its prime into the box's state
    [ -n "$STATE" ] || return 0
    local e tmp rel pe nxt
    seed_hw
    e=$(prime_entry "$2")
    if [ -d "$e" ]; then   # whole (another tree published it): kept; torn (its stamp not this one, no paths, no bytes): set aside first
        [ -f "$e/paths" ] && [ "$(cat "$e/stamp" 2>/dev/null)" = "$(cold_stamp "$2")" ] && entry_carries "$e" && return 0
        mv -T "$e" "$STATE/cold/.torn.$$.${e##*/}" 2>/dev/null && rm -rf "${STATE:?}/cold/.torn.$$.${e##*/}"
    fi
    tmp="$STATE/cold/.tmp.$$.${e##*/}"; rm -rf "${tmp:?}"; mkdir -p "$tmp" || return 0
    row_state "$2" > "$tmp/paths"
    # each path's bytes into its one stored copy FIRST (the row's entry names only what is stored), over the last copy
    while IFS= read -r rel; do
        pe=$(path_entry "$rel"); nxt="$pe.pub.$$"; rm -rf "${nxt:?}"
        mkdir -p "$nxt/files/$(dirname "$rel")" && cp -a "$BUILD/$rel" "$nxt/files/$rel" && seed_env "$rel" > "$nxt/env" &&
            install_dir "$nxt" "$pe" ||
            { rm -rf "${tmp:?}" "${nxt:?}"; return 0; }
    done < "$tmp/paths"
    cp "$COLD_SDIR/$1.driver-key.inputs" "$tmp/stamp.inputs" && cp "$COLD_SDIR/$1.driver-key" "$tmp/stamp" &&
        mv -T "$tmp" "$e" 2>/dev/null || rm -rf "${tmp:?}"
    state_evict
}
state_take() {   # the cold rows this tree has not primed at their stamp: each whose entry the box holds, copied in and stamped
    [ -n "$STATE" ] && [ -s "$COLDROWS" ] || return 0
    BUILT_KEY=${BUILT_KEY:-$(built_key)}
    local line row e rel ok got="" taken=$'\n'
    while IFS= read -r line; do
        [ -n "$line" ] || continue
        row=${line%%$'\t'*}
        [ -n "$(row_stamp_why "$row" "$line")" ] || continue
        e=$(prime_entry "$line")
        [ -f "$e/stamp" ] && [ -f "$e/paths" ] && [ "$(cat "$e/stamp")" = "$(cold_stamp "$line")" ] && entry_carries "$e" || continue
        ok=1
        # A TAKE NEVER REPLACES BYTES THIS TREE's OWN PRIME WROTE (a path its exe's other rows share): a path already taken in
        # this call is the box's copy; one that holds bytes of its own leaves the row to prime itself into it
        while IFS= read -r rel; do
            case "$taken" in *$'\n'"$rel"$'\n'*) continue ;; esac
            if prime_carries "$BUILD" "$rel"; then ok=0; break; fi
            take "$(path_entry "$rel")/files/$rel" "$BUILD/$rel" && touch -c "$(path_entry "$rel")" && taken="$taken$rel"$'\n' || ok=0
        done < "$e/paths"
        [ "$ok" = 1 ] || continue
        mkdir -p "$COLD_SDIR"; cp "$e/stamp.inputs" "$COLD_SDIR/$row.driver-key.inputs"
        cp "$e/stamp" "$COLD_SDIR/$row.driver-key.$$" && mv -f "$COLD_SDIR/$row.driver-key.$$" "$COLD_SDIR/$row.driver-key" &&
            touch -c "$e" && got="$got $row"   # (-c: an entry evicted meanwhile is never re-made as a file)
    done < "$COLDROWS"
    [ -n "$got" ] && echo "warm-app-cache: TAKEN from the box's state at the cold key $CKEY:$got - no boot, no card"
    return 0
}
# THE COLD PRIME's SEED (TEST-COST-1 stage A, the lead's ruling (3) 2026-12-09; the baseline: a fresh tree's first prime at a
# new cold key ran ~100 s a row on an EMPTY driver cache, 927 s for 36 rows, against 159 s on a tree that carried its own):
# a cold row about to be PRIMED whose private driver cache in this tree holds nothing STARTS from the box's newest stored
# copy of THE SAME PATH (state/cold-files/*/files/<path>, any cold key) - copied in, never linked. ITS LAWS: (1) the seed is
# only a START - the prime still runs to its end and is stamped only by its own PRIMED run (cold_boot); seeding writes no
# stamp and publishes nothing; (2) a copy recorded at another driver, card or path is REFUSED - each stored copy carries its
# environment (<entry>/env: seed_env, written at its publish) and only an equal one seeds; a copy with no record (published
# before the record existed) is refused; (3) a row's verdict is never served from it: cold_boot removes the OLD stamp of
# every row it is about to prime BEFORE the seed and the runner, so a row stays cold at its own check until its prime ran to
# its end (a stamp at the current cold key whose bytes had gone read warm on the seeded bytes - or on a crashed prime's own
# partial bytes - when that prime crashed or was cut: the final read of 38bbe4b50; H7 laws 3b and 3c).
# Only the *CACHE*PATH* driver caches seed; a startup seed (tree-key.txt) never does.
SEED_HW=""
seed_hw() {   # the GPU (name, driver: the identity's own gpu line, FULL) and its PCI id (the call's one read of THE CARD)
    [ -n "$SEED_HW" ] || SEED_HW=$(printf 'gpu %s\npci %s' "$(printf '%s\n' "$FULL" | sed -n 's/^gpu //p' | head -1)" "$GPU_PCI")
}
seed_env() { printf '%s\npath %s\n' "$SEED_HW" "$1"; }   # <path>: the environment a stored copy of <path> is good for (seed_hw first)
cold_paths() {   # <line>: the row's declared private driver caches (its *CACHE*PATH* values under the build), present or not
    local f a v d
    readarray -t -d $'\t' f < <(tree_neutral "$1")
    for a in "${f[@]:2}"; do
        for v in $(printf '%s' "$a" | tr '\037' '\n'); do
            case "$v" in *CACHE*PATH*=*) d=${v#*=}; case "$d" in "<build>"/*) echo "${d#<build>/}" ;; esac ;; esac
        done
    done
    return 0
}
cold_seed() {   # <rows>: each named row's empty driver caches seeded from the box's newest stored copy at an equal environment
    [ -n "$STATE" ] && [ -d "$STATE/cold-files" ] || return 0
    local line row rel want e best bt t seeded="" done_=$'\n'
    seed_hw
    while IFS= read -r line; do
        [ -n "$line" ] || continue
        row=${line%%$'\t'*}
        case " $1 " in *" $row "*) ;; *) continue ;; esac
        while IFS= read -r rel; do
            [ -n "$rel" ] || continue
            case "$done_" in *$'\n'"$rel"$'\n'*) continue ;; esac
            done_="$done_$rel"$'\n'
            prime_carries "$BUILD" "$rel" && continue   # this tree's own bytes: the prime runs on them
            want=$(seed_env "$rel"); best=""; bt=0
            for e in "$STATE"/cold-files/*/; do
                e=${e%/}
                [ -f "$e/env" ] && [ "$(cat "$e/env")" = "$want" ] && prime_carries "$e/files" "$rel" || continue
                t=$(stat -c %Y "$e"); [ "$t" -gt "$bt" ] && { bt=$t; best=$e; }
            done
            [ -n "$best" ] || continue
            take "$best/files/$rel" "$BUILD/$rel" && seeded="$seeded $row:$rel(${best##*/})"
        done < <(cold_paths "$line")
    done < "$COLDROWS"
    [ -n "$seeded" ] && echo "warm-app-cache: SEEDED from the box's newest stored copy of the same path (an equal driver, card" \
        "and path; another cold key) - a START only, each prime still runs and stamps itself:$seeded"
    return 0
}
# THE SEEDED LIBRARY TEMPLATE (TEST-STREAMLINE-1 3a item 5; irisgl/tests/support/seed_home.sh): the 17 shipped meshes' library,
# made ONCE per seed key (seed_home.sh key: the bake producer, the assimp pin, the 17 sources...) by one NULL headless boot (no
# card, ~3 s) when the template is missing or at another key - TAKEN from the box's state at that key first, and the one made
# published there - so every --warm home is COPIED a seeded library and its boot seeds nothing (0.93 s a boot). With the app
# boots asked for, never under --check; a tests dir with no seed key inputs (a toy's, the guard rows') makes none, says nothing.
seed_key_of() { head -1 "$1/seed-key" 2>/dev/null; }   # <template dir>
if [ "$CHECK" = 0 ] && [ -f "$TESTS/seed-key-inputs.txt" ] && case " $SEL " in *" app-off "*) true ;; *) false ;; esac; then
    bk=$(sh "$SRC/irisgl/tests/support/seed_home.sh" key "$TESTS")
    if [ -n "$STATE" ] && [ -n "$bk" ] && [ "$(seed_key_of "$TESTS/.seedhome")" != "$bk" ] && [ "$(seed_key_of "$STATE/seedhome/$bk")" = "$bk" ]; then
        take "$STATE/seedhome/$bk" "$TESTS/.seedhome" && touch -c "$STATE/seedhome/$bk" &&
            echo "warm-app-cache: the seeded library template TAKEN from the box's state at its seed key"
    fi
    sh "$SRC/irisgl/tests/support/seed_home.sh" make "$APPX" "$TESTS" || true
    if [ -n "$STATE" ] && [ -n "$bk" ] && [ "$(seed_key_of "$TESTS/.seedhome")" = "$bk" ] && [ ! -d "$STATE/seedhome/$bk" ]; then
        tmp="$STATE/seedhome/.tmp.$$"; rm -rf "${tmp:?}"; mkdir -p "$STATE/seedhome"
        { cp -a "$TESTS/.seedhome" "$tmp" && mv -T "$tmp" "$STATE/seedhome/$bk" 2>/dev/null; } || rm -rf "${tmp:?}"
        state_evict
    fi
fi
compute_run() {   # RUN and why: the boots this call asked for that are cold, and why each
    RUN=""; why=""
    local b w
    for b in $SEL; do
        w=$(why_of "$b")
        [ -n "$w" ] || continue
        RUN="$RUN $b"
        why="${why:+$why; }$(what_of "$b") ($b): $w"
    done
    RUN=${RUN# }
}
# ---- THE BOX's MEMO (the header; WARM-SHARE-1 ruling 4, URGENT #193's class: one warm per identity per box). A cold boot whose
# memo exists at this key TAKES it as its stamp - warm, no boot, no card - judged again like any stamp (cold_why: the box cache's
# layer keys, its own manifest, the test tiers; an -on memo only for the same exe NAME: the driver keeps its per-exe cache in the
# one user home every tree's run shares, gpu-exclusive.sh exports it; HARNESS-1 measured it keyed on the name). THE COLD ROWS
# are the box's STATE's (above, WARM-SHARE-1 S3). The root is box data this repo never names (CODING_RULES § 7): the lead tools name it.
memo_take() {   # the cold boots this call asked for, from <root>/memo
    local b st x got=""
    for b in $RUN; do
        case "$b" in
            app-off) st=$APP_STAMP x="" ;; engine-off) st=$ENG_STAMP x="" ;;
            app-on) st=$APP_DSTAMP x=$APPX ;; engine-on) st=$ENG_DSTAMP x=$LABX ;; *) continue ;;
        esac
        [ -f "$MEMO.$b" ] && [ -n "$(why_of "$b")" ] || continue
        [ -z "$x" ] || [ "$(sed -n 2p "$MEMO.$b")" = "$(exe_id "$x")" ] || continue
        if [ -z "$x" ]; then   # an -off memo carries the boot's own list and modules (cold_why), or is not taken
            [ -s "$MEMO.$b.used" ] && [ -s "$MEMO.$b.used.modules" ] || continue
            cp "$MEMO.$b.used.modules" "$st.used.modules.$$" && mv -f "$st.used.modules.$$" "$st.used.modules" || continue
            cp "$MEMO.$b.used" "$st.used.$$" && mv -f "$st.used.$$" "$st.used" || continue
        fi
        cp "$MEMO.$b" "$st.$$" && mv -f "$st.$$" "$st" && stamp_inputs "$st" && got="$got $b"
    done
    [ -n "$got" ] && echo "warm-app-cache: TAKEN from the box's memo at $KEY:$got - no boot, no card"
    return 0
}
memo_write() {   # <boot> <stamp> <why>: the box's record at this key, by temp then rename (a half-written memo is never read)
    [ -n "$MEMO" ] || return 0
    if [ -f "$2.used.modules" ]; then cp "$2.used.modules" "$MEMO.$1.used.modules.$$" && mv -f "$MEMO.$1.used.modules.$$" "$MEMO.$1.used.modules" || return 0; fi
    if [ -f "$2.used" ]; then cp "$2.used" "$MEMO.$1.used.$$" && mv -f "$MEMO.$1.used.$$" "$MEMO.$1.used" || return 0; fi
    cp "$2" "$MEMO.$1.$$" && mv -f "$MEMO.$1.$$" "$MEMO.$1" && echo "warm-app-cache: the box's memo written at $KEY ($1: $3)"
}
# ---- THE -off BOOTS' PRODUCTS, PUBLISHED PER KEY (the header's THE PRODUCT; WORKFLOW-REDESIGN-1 S2D (a2)) ----------------------
# <root>/state/off/<KEY>.<boot>/ = {cache/ (the box cache as the stamp names it), stamp, stamp.used, stamp.used.modules,
# stamp.inputs}: published by temp-then-rename (a dot-named temp is never read), TAKEN by copy (take: the box directory replaced
# under its own lock, as a promotion replaces it), the entry touched (its last use: the cap removes the least recently used first)
OFF=""; [ -n "$ROOT" ] && OFF="$ROOT/state/off"
off_evict() {   # the products over their own cap (JAH_SHADER_OFF_CAP_MB, default 4096): the least recently used removed first
    local cap=$(( ${JAH_SHADER_OFF_CAP_MB:-4096} * 1024 )) e
    while [ "$(du -sk "$OFF" 2>/dev/null | cut -f1)" -gt "$cap" ]; do
        e=$(ls -1dtr "$OFF"/*/ 2>/dev/null | head -1)
        [ -n "$e" ] || break
        rm -rf "${e%/}" && echo "warm-app-cache: the box's published products over their cap (${cap} KB): ${e%/} removed (the least recently used)"
    done
}
off_publish() {   # <boot> <shared> <stamp>: a promoted -off boot's product at this key
    [ -n "$OFF" ] || return 0
    local e="$OFF/$KEY.$1" tmp="$OFF/.tmp.$$.$KEY.$1"
    rm -rf "${tmp:?}"; mkdir -p "$tmp" || return 0
    # the copy under the box directory's lock, SHARED (a promotion takes it exclusive), and only while the box cache still carries
    # the layer keys the stamp recorded (a later promotion at another key: nothing published)
    { ( flock -s -w 60 9 || exit 1; [ "$(sed -n 2p "$3")" = "$(layer_keys "$2")" ] && cp -a "$2" "$tmp/cache" ) 9>"$2.lock" &&
        rm -f "$tmp/cache/cache.lock" && cp "$3" "$tmp/stamp" && cp "$3.used" "$tmp/stamp.used" &&
        cp "$3.used.modules" "$tmp/stamp.used.modules" && cp "$3.inputs" "$tmp/stamp.inputs"; } || { rm -rf "${tmp:?}"; return 0; }
    rm -rf "${e:?}.old.$$"; [ -e "$e" ] && mv -T "$e" "$e.old.$$"
    mv -T "$tmp" "$e" && echo "warm-app-cache: the box's product at $KEY published ($1: $e)"
    rm -rf "${e:?}.old.$$" "${tmp:?}"
    off_evict
}
off_take() {   # the -off boots still cold after the memo: each whose product at this key is published, taken back and stamped
    [ -n "$OFF" ] || return 0
    local b sh st e c got=""
    for b in $RUN; do
        case "$b" in app-off) sh=$APP_SHARED st=$APP_STAMP ;; engine-off) sh=$ENG_SHARED st=$ENG_STAMP ;; *) continue ;; esac
        e="$OFF/$KEY.$b"; c="$sh.offtake.$$"
        [ -d "$e" ] || continue
        # THE WHOLE ENTRY COPIED PRIVATELY, THEN THE COPY CHECKED (the final read's BACK, 2026-12-01: a copy by path while another
        # tree re-publishes the entry can mix two generations, and cp exits 0): the entry touched FIRST (the cap never removes a
        # product being taken), then the copy must be ONE GENERATION (shadercache_check.py, URGENT #117 - fresh_home's own rule
        # for its promotion), its stamp at this KEY, its line 2 the copied cache's layer keys, the app's at the test tiers; only
        # then is it installed under the box directory's lock and stamped FROM THE COPY. Anything else: refused, the copy removed.
        # (`touch -c`: an entry off_evict removed since the test above is never re-made as an empty FILE at its path; the copy
        # then fails and the boot runs. The check's stderr passes: shadercache_check.py's #132 fallback line is never silenced)
        touch -c "$e" 2>/dev/null || continue
        rm -rf "${c:?}"; cp -a "$e" "$c" 2>/dev/null || { rm -rf "${c:?}"; continue; }
        if ! { [ -f "$c/stamp" ] && [ -f "$c/cache/cache-manifest.txt" ] && [ -s "$c/stamp.used" ] && [ -s "$c/stamp.used.modules" ] &&
               [ "$(sed -n 1p "$c/stamp")" = "$KEY" ] && [ "$(sed -n 2p "$c/stamp")" = "$(layer_keys "$c/cache")" ] &&
               { [ "$b" != app-off ] || [ "$(sed -n 3p "$c/stamp")" = "$SETS_DIGEST" ]; } &&
               python3 -I "$SRC/irisgl/tests/support/shadercache_check.py" "$c/cache" > /dev/null; }; then
            rm -rf "${c:?}"; echo "warm-app-cache: the box's published product at $KEY ($b) REFUSED - its copy is not one whole generation at this key; the boot runs"
            continue
        fi
        install_dir "$c/cache" "$sh" || { rm -rf "${c:?}"; continue; }
        cp "$c/stamp.used.modules" "$st.used.modules.$$" && mv -f "$st.used.modules.$$" "$st.used.modules" &&
            cp "$c/stamp.used" "$st.used.$$" && mv -f "$st.used.$$" "$st.used" &&
            cp "$c/stamp" "$st.$$" && mv -f "$st.$$" "$st" && stamp_inputs "$st" && got="$got $b"
        rm -rf "${c:?}"
    done
    [ -n "$got" ] && echo "warm-app-cache: TAKEN from the box's published product at $KEY:$got - no boot, no card"
    return 0
}
compute_run
if [ -z "$RUN" ]; then
    echo "warm at $KEY"
    exit 0
fi
echo "cold at $KEY: $why"
FIRST_WHY=$why
[ "$CHECK" = 1 ] && exit 3
# THE BOX IS READ FOR A COLD BOOT (TE-WARM-WHY's final read, the lead's ruling 2026-11-22); the cold rows are never the box's
box_needed() {
    local b
    for b in $RUN; do
        case "$b" in
            cold-on) ;;
            *) return 0 ;;
        esac
    done
    return 1
}
# A COLD BOOT NEVER RUNS WITH NO ROOT NAMED BY ACCIDENT (the errors audit 2026-11-23 B13; URGENT #215's second half: a hand
# warm-up with no box store named booted cold for 81 s while another tree had warmed the key): a call that could read the box
# (not a toy's shape - or one that says it is a root toy, JAH_CACHE_ROOT_ALLOW_FAKES=1) and would boot a cache cold, with no
# root named, is REFUSED (exit 2) with the line to run; `--no-store` says so on purpose (a box with none, a cold warm-up wanted)
if [ -z "${JAH_SHADER_CACHE_ROOT:-}" ] && [ "$NOSTORE" != 1 ] && { [ -z "$FAKED" ] || [ "${JAH_CACHE_ROOT_ALLOW_FAKES:-}" = 1 ]; } \
   && box_needed; then
    echo "warm-app-cache: REFUSED (exit 2) - this call would boot cold ($FIRST_WHY) with NO box cache root named (JAH_SHADER_CACHE_ROOT unset), so the box's cache at $KEY is never read. Name the box's root (the lead tools' box datum WARM_STORE holds it; the build server's warm-up names it itself): JAH_SHADER_CACHE_ROOT=<the box's root> ${ARGV[*]} - or, a box with none or a cold warm-up on purpose: ${ARGV[*]} --no-store" >&2
    exit 2
fi
if [ -n "$MEMO" ] && box_needed; then
    memo_take
    compute_run
    off_take   # (the -off boots the memo left cold: their box directory replaced at another key, or no memo)
    compute_run
    if [ -z "$RUN" ]; then
        echo "warm-app-cache: warm at $KEY - $(echo "$SEL" | xargs) from the box's memo, nothing booted"
        exit 0
    fi
    echo "warm-app-cache: still cold after the box's memo: $why"
fi
if [ -n "$STATE" ] && case " $RUN " in *" cold-on "*) true ;; *) false ;; esac; then
    state_take
    compute_run
    if [ -z "$RUN" ]; then
        echo "warm-app-cache: warm at $KEY - $(echo "$SEL" | xargs) from the box's state, nothing booted"
        exit 0
    fi
    echo "warm-app-cache: still cold after the box's state: $why"
fi
# AN -on BOOT RUNS ON ITS -off BOOT's CACHE: asked for alone while that cache is cold, nothing boots
for b in $RUN; do
    case "$b" in *-on) off="${b%-on}-off"
        if [ -n "$(cache_why "$off")" ] && ! case " $RUN " in *" $off "*) true ;; *) false ;; esac; then
            echo "warm-app-cache: $b boots on $(what_of "$off"), cold - call --only $off first; nothing booted"
            exit 3
        fi ;;
    esac
done

# ---- THE BOOTS (once each, uncapped: not a test) -------------------------------------------------------------------
# THIS CALL's LOGS, ITS OWN DIRECTORY (SHIP-CUT-2 0c): every boot's log and each cold row's went to one fixed path under
# <tests>, overwritten by the next call - ORPHAN-REDS-1's cold-on per-row logs, the only record of why a prime failed, were
# gone by the time anyone read them. Now <tests>/warm-logs/<time>-<pid>-<boots>/ (JAH_WARM_LOG_DIR names another), the
# newest 40 calls kept; the call prints the directory first.
WLOGS="$TESTS/warm-logs"
LOGS="${JAH_WARM_LOG_DIR:-$WLOGS/$(date +%Y%m%dT%H%M%S)-$$-$(echo "$RUN" | tr ' ' '+')}"
mkdir -p "$LOGS"
ls -1dt "$WLOGS"/*/ 2>/dev/null | tail -n +41 | xargs -r rm -rf
echo "warm-app-cache: this call's logs: $LOGS"
# WHY THIS CALL BOOTS (TE-WARM-WHY (A)): <logs>/why.txt - the "cold at" line as the call first said it, the why after the box's memo,
# and key_inputs' lines (the key's terms; cache.sh status reads it beside the stamps' kept inputs)
{ echo "cold at $KEY: $FIRST_WHY"; [ "$why" = "$FIRST_WHY" ] || echo "after the memo: $why"; echo "inputs:"; printf '%s\n' "$INPUTS"; } > "$LOGS/why.txt"
# THE DISPLAY IS THE TREE's RIG (WORKFLOW-STREAMLINE-1 5.8: one way to get a display): with no DISPLAY given, `rig.sh up --env`
# (its Xvfb by its real pid, a rig already up in the tree reused) and `rig.sh down` at the exit only when this call started it
# (the Xvfb this script once started itself was recorded as `$!` of its wrapper - the class GATE_AND_RIG names - and killed by it)
# (this script a USER of the rig, W1: at the exit `down` when it started the rig, else `release` - the rig comes down at its last user)
RIG_STARTED=""
cleanup() { [ -z "$COLDOF_FILE" ] || rm -f "$COLDOF_FILE"; [ -n "$RIG_STARTED" ] && JAH_RIG_USER=$$ bash "$SRC/scripts/rig.sh" "$([ "$RIG_STARTED" = 1 ] && echo down || echo release)" > /dev/null 2>&1; }
trap cleanup EXIT
# NEVER A DISPLAY THAT IS NOT A RIG (URGENT #195, 2026-11-21): an agent's shell inherits DISPLAY=:0, the OWNER's, and this
# script once took the rig only when DISPLAY was EMPTY - a by-hand engine-off booted jahlab on :0. Now a rig display (:60-:99)
# is kept, an empty one takes the tree's rig, and any other is REFUSED (exit 2, the safe line printed) - or, with --rig, set
# aside for the tree's rig (scripts/display-guard.sh, the one definition; tests/hygiene/display_guard.sh holds it)
. "$SRC/scripts/display-guard.sh"
if ! jah_display_guard warm-app-cache "$TAKE_RIG" -- "${ARGV[@]}"; then
    rigenv=$(JAH_RIG_USER=$$ bash "$SRC/scripts/rig.sh" up --env 2> /dev/null | grep '^DISPLAY=') || { echo "warm-app-cache: no display (scripts/rig.sh up failed)" >&2; exit 2; }
    eval "$rigenv"; export DISPLAY
fi
# A BOOT's ESTIMATE: its last measured wall on this tree, the card's wait apart (<tests-dir>/.warm-walls), else a cold
# tree's: the -off boots 382 s / 332 s (#103, the driver cache off); measured on HARNESS-1's fresh tree (2026-10-29, a
# loaded box, the card's wait apart): app-off 282 s, app-on 29 s, engine-off 204 s, engine-on 2 s (the lab's driver cache
# already held by its name) - the defaults keep #103's colder numbers and a minute or two for an -on boot
WALLS="$TESTS/.warm-walls"
est_of() {
    local w
    w=$(awk -v b="$1" '$1 == b { w = $2 } END { print w }' "$WALLS" 2>/dev/null)
    [ -n "$w" ] && { echo "$w"; return; }
    case "$1" in app-off) echo 400 ;; engine-off) echo 340 ;; app-on) echo 120 ;; engine-on) echo 60 ;; cold-on) echo 330 ;; esac   # cold-on: 306 s measured, three rows, loaded (#122)
}
# A BOOT's OWN WALL IN TENTHS (tooling.warm_app_cache's red under -j4, 2026-11-03): the wall was whole seconds of `date +%s`
# and the wait the lock's tenths FLOORED, so "own = wall - wait" carried up to ~2 s of quantisation - a 1.7-s wait and a
# 0.4-s boot read "the boot 2 s" when the 2.1 s spanned three second boundaries, "1 s" when it spanned two (the toy's bar is
# boot < 2 s: red by the clock's phase, more often under load). Both now in tenths: the wall from date +%s%N, the wait as
# printed (#95: "waited 12.3 s").
waited_of() {   # <log>: the card's wait in TENTHS of a second, 0 when none
    local w; w=$(sed -n 's/^gpu-lock: waited \([0-9]*\)\.\{0,1\}\([0-9]\{0,1\}\)[0-9]* s$/\1 \2/p' "$1" | head -1)
    [ -n "$w" ] || { echo 0; return; }
    echo $(( ${w% *} * 10 + ${w#* }0 / 10 ))
}
now_ns() { date +%s%N; }
tenths_since() { echo $(( ($(now_ns) - $1) / 100000000 )); }   # <t0 in ns>
fmt_tenths() { echo "$(( $1 / 10 )).$(( $1 % 10 ))"; }
note_wall() {
    { grep -v "^$1 " "$WALLS" 2>/dev/null; echo "$1 $2"; } > "$WALLS.tmp" && mv "$WALLS.tmp" "$WALLS"
}
T0=$(date +%s); RAN=0; WAIT=0; SHORT=()
FLOOR=$(( BUDGET / 10 )); [ "$FLOOR" -le 60 ] || FLOOR=60   # the first boot's least wait: 60 s (the default budget 1170 leaves a boot ~830 s of wait, #130)
# room <boot> <boots left>: the card's wait this boot may take (WAIT), or exit 75 when the boot no longer fits the call
room() {
    local est left
    est=$(est_of "$1"); left=$(( BUDGET - ($(date +%s) - T0) ))
    WAIT=$(( left - est ))
    # A BOOT THAT FITS A SHORT HOLD DECLARES ONE (CARD-QUEUE-1, CODING_RULES § 7 SHORT HOLDS PASS): its measured own wall (est) x 2
    # + 10 s within 90 s - an engine-on boot (~1 s) or a warm app-on (~20 s); never a cold one. An overrun is logged by the lock and
    # this warm-up (JAH_GPU_CALLER, its pid) holds long from then on.
    SHORT=(); [ $(( 2 * est + 10 )) -le 90 ] && SHORT=(--short $(( 2 * est + 10 )))
    if [ "$RAN" = 0 ]; then
        [ "$WAIT" -ge "$FLOOR" ] || WAIT=$FLOOR
    elif [ "$WAIT" -lt $(( FLOOR / 2 )) ]; then
        echo "warm-app-cache: the $1 boot (est. ${est} s) does not fit this call's budget (${left} s of ${BUDGET} s left) -" \
             "call again: --only $(echo "$1 $2" | tr -s ' ' ',' | sed 's/,$//')"
        exit 75
    fi
}
# held <log> <boot> <boots left>: the card stayed held past the boot's wait - exit 75, nothing more booted
held() {
    local line
    line=$(grep -m1 '^gpu-lock: the card stayed held' "$1") || return 0
    echo "warm-app-cache: ${line#gpu-lock: } for the $2 boot - call again: --only $(echo "$3" | tr -s ' ' ',' | sed 's/,$//')"
    exit 75
}
# boot <name> <shared> <stamp> <home> <log> <boots left> <command...>: the -off boot through fresh_home (its --warm args
# in FH_ARGS), the stamp only on a promotion; 0 passed (stamped or not), 1 failed
boot() {
    local name=$1 shared=$2 stamp=$3 home=$4 log=$5 rest=$6; shift 6
    room "$name" "$rest"
    echo "warm-app-cache: booting $(what_of "$name") ($name): $(basename "$EXE") on $DISPLAY (home $home;" \
         "the card's wait at most ${WAIT} s)"
    local t0 rc wall skipped waited
    t0=$(now_ns)
    rm -f "$stamp.used.new" "$stamp.used.new.modules"   # THE BOOT's OWN LIST AND MODULES (fresh_home --used): this boot's or none
    # THE HOLD's LABEL NAMES THE KEY IT WARMS (WARM-SHARE-1 S2): a miss is a hold "warm-app-cache (<boot>) at <key>" in the hold
    # log, a hit is none - the saving MEASURED, never predicted
    # THE DRIVER's CACHE OFF for this boot (URGENT #100): every pipeline is compiled into the engine's VkPipelineCache,
    # which every exe loads - a driver-cache hit would leave it out of it
    ( cd "$BUILD/bin" && HOME="$home" JAHSHAKA_DATA_ROOT="$home/.local/share/Jahshaka" QT_QPA_PLATFORM=xcb \
          __GL_SHADER_DISK_CACHE=0 nice -n 10 env JAH_GPU_CALLER=$$ "$SRC/scripts/gpu-exclusive.sh" --wait-max "$WAIT" "${SHORT[@]}" \
          --label "warm-app-cache ($name) at $KEY" env $(cov_env "$name") sh "$SRC/irisgl/tests/support/fresh_home.sh" $FH_ARGS \
          --used "$stamp.used.new" "$home" -- "$@" ) > "$log" 2>&1
    rc=$?
    [ $rc = 75 ] && held "$log" "$name" "$name $rest"
    wall=$(tenths_since "$t0")
    grep -E 'fresh_home.sh|^gpu-lock: waited|^engine-selftest: .*-> (PASS|FAIL)|^warm_app_boot: |^LAB (END|FAILED)' "$log" |
        head -12
    grep -E "$REPORT_LINE" "$log"   # every process's compile report (its stdout's result line), each shown
    RAN=1
    if [ $rc -ne 0 ]; then
        echo "warm-app-cache: the $name boot FAILED (exit $rc) after $(fmt_tenths "$wall") s - its log $log; the cache is not warm"
        return 1
    fi
    waited=$(waited_of "$log"); wall=$(( wall - waited )); [ "$wall" -ge 0 ] || wall=0   # THE BOOT's OWN WALL (block A), tenths
    note_wall "$name" "$(( (wall + 5) / 10 ))"; waited=$(fmt_tenths "$waited"); wall=$(fmt_tenths "$wall")
    if [ ! -f "$shared/cache-manifest.txt" ]; then
        echo "warm-app-cache: the $name boot passed but no shared cache was promoted ($shared) - not warm"
        return 1
    fi
    # (every refusal fresh_home prints: NOT merged, NOT promoted - layers or checkpoints on, a home that fails its own manifest -
    # and no promotion; after any of them the box cache is not this boot's, so no stamp, no memo, no product)
    skipped=$(grep -m1 -E 'fresh_home.sh: the shared cache NOT merged|fresh_home.sh: .*NOT promoted|fresh_home.sh: .*no promotion' "$log")
    if [ -n "$skipped" ]; then
        echo "warm-app-cache: the $name boot passed in ${wall} s (the card's wait ${waited} s) but its cache was NOT promoted (${skipped#fresh_home.sh: }) -" \
             "not stamped: the cache stays cold at $KEY and the next call warms again"
        return 0
    fi
    # THE STAMP CARRIES THE BOOT's OWN LIST (NONDET-1 stage 4, the lead's ruling 2026-11-29): the shared cache is a union of
    # every tree's forms at this cache id, so a row that reads it (source.shaders_spirv_valid, source.shader_local_arrays)
    # reads only the microcode keys this boot used - no list, no stamp
    # ...AND ITS OWN MODULES (URGENT #254: those rows read the shared cache, which another tree's promotion replaced mid-call;
    # they read the tree's own copy now, <stamp>.used.modules - fresh_home --used writes it from the boot's home)
    if [ ! -s "$stamp.used.new" ] || [ ! -s "$stamp.used.new.modules" ]; then
        echo "warm-app-cache: the $name boot passed but wrote no list of its own modules or no copy of them (fresh_home --used:" \
             "no readable entry-uses.bin or microcode cache in its home) - not stamped: its log $log"
        return 0
    fi
    mv -f "$stamp.used.new.modules" "$stamp.used.modules" && mv -f "$stamp.used.new" "$stamp.used"
    if [ "$name" = app-off ]; then
        printf '%s\n%s\n%s\n' "$KEY" "$(layer_keys "$shared")" "$SETS_DIGEST" > "$stamp"
    else
        printf '%s\n%s\n' "$KEY" "$(layer_keys "$shared")" > "$stamp"
    fi
    stamp_inputs "$stamp"
    echo "warm-app-cache: $(what_of "$name") warm at $KEY - the boot ${wall} s (the card's wait ${waited} s), $(du -sh "$shared" | cut -f1)" \
         "($(sed -n 's/^shaders //p' "$shared/cache-manifest.txt") shaders)"
    # THE MEMO AND THE PRODUCT FROM EVERY BOOT THAT PASSED AND WAS PROMOTED, the latest at a key winning (the header;
    # WORKFLOW-REDESIGN-1 S2D (a1), (a2))
    memo_write "$name" "$stamp" "the boot was promoted"
    off_publish "$name" "$shared" "$stamp"
    return 0
}
# driver_boot <name> <dstamp> <exe> <home> <log> <boots left> <command...>: the -on boot (the driver's cache on, the
# engine's warm), stamped with the key and the exe when it passed
driver_boot() {
    local name=$1 dstamp=$2 exe=$3 home=$4 log=$5 rest=$6; shift 6
    room "$name" "$rest"
    echo "warm-app-cache: booting $(what_of "$name") ($name): $(basename "$EXE") on $DISPLAY (the card's wait at most ${WAIT} s)"
    local t0 rc wall b0 b1 dpath waited
    dpath="${__GL_SHADER_DISK_CACHE_PATH:-$(getent passwd "$(id -u)" | cut -d: -f6)/.cache/nvidia}"   # (gpu-exclusive.sh's default)
    b0=$(du -sb "$dpath" 2>/dev/null | cut -f1)
    t0=$(now_ns)
    ( cd "$BUILD/bin" && HOME="$home" JAHSHAKA_DATA_ROOT="$home/.local/share/Jahshaka" QT_QPA_PLATFORM=xcb \
          env -u __GL_SHADER_DISK_CACHE nice -n 10 env JAH_GPU_CALLER=$$ "$SRC/scripts/gpu-exclusive.sh" --wait-max "$WAIT" "${SHORT[@]}" \
          --label "warm-app-cache ($name) at $KEY" env $(cov_env "$name") sh "$SRC/irisgl/tests/support/fresh_home.sh" $FH_ARGS "$home" -- "$@" ) > "$log" 2>&1
    rc=$?
    [ $rc = 75 ] && held "$log" "$name" "$name $rest"
    wall=$(tenths_since "$t0")
    b1=$(du -sb "$dpath" 2>/dev/null | cut -f1)
    grep -E '^gpu-lock: waited' "$log" | head -1
    grep -E "$REPORT_LINE" "$log"
    RAN=1
    if [ $rc -ne 0 ]; then
        echo "warm-app-cache: the $name boot FAILED (exit $rc) after $(fmt_tenths "$wall") s - its log $log"
        return 1
    fi
    waited=$(waited_of "$log"); wall=$(( wall - waited )); [ "$wall" -ge 0 ] || wall=0   # THE BOOT's OWN WALL (block A), tenths
    note_wall "$name" "$(( (wall + 5) / 10 ))"; waited=$(fmt_tenths "$waited"); wall=$(fmt_tenths "$wall")
    printf '%s\n%s\n' "$KEY" "$(exe_id "$exe")" > "$dstamp"; stamp_inputs "$dstamp"
    memo_write "$name" "$dstamp" "the exe's driver cache stored"
    echo "warm-app-cache: $(what_of "$name") stored at $KEY - the boot ${wall} s (the card's wait ${waited} s), the driver cache" \
         "$(( (${b1:-0} - ${b0:-0}) / 1048576 )) MB grown"
    return 0
}
# cold_boot <boots left>: the cold rows not primed at the key, each once, uncapped, the driver's cache on, ONE AT A TIME,
# each its own hold (warm_cold_rows.sh); each row the runner judged PRIMED gets its stamp, the rest are named
cold_boot() {
    local rest=$1 t0 rc wall log="$LOGS/cold-on.log" deadline todo names line row n nobytes rs
    BUILT_KEY=$(built_key)
    todo=$(coldrows_left); names=$(printf '%s\n' "$todo" | cut -f1 | tr '\n' ' ' | sed 's/ *$//')
    room cold-on "$rest"
    # THE EXES' BOUND IS THE CALL's END, read after each row's card wait (the runner subtracts the clock); the end's own
    # 15-s margin comes off the first wait too (#122's proof: the seed finished 1 s inside the bound after a 248-s wait)
    deadline=$(( T0 + BUDGET - 15 ))
    WAIT=$(( WAIT - 15 )); [ "$WAIT" -ge 1 ] || WAIT=1
    # WHAT IT WILL PRIME AND FOR HOW LONG, before the first hold (URGENT #204: a lane waited 745 s behind a 14-row prime it could
    # not see coming): the rows' own prices summed from the box's price table (JAH_ROW_PRICES, the build server's; unset: no
    # prices, every row unpriced), the unpriced named
    local expect=0 unpriced="" r p prices=${JAH_ROW_PRICES:-} ptable
    ptable=${prices##*/}; [ -n "$prices" ] || ptable="no price table"
    for r in $names; do
        p=$(awk -v r="$r" '$1 == r { print $2; exit }' "${prices:-/dev/null}" 2>/dev/null)   # (unset: /dev/null - an empty name makes awk read STDIN)
        case "$p" in ''|*[!0-9.]*) unpriced="$unpriced $r" ;; *) expect=$(awk -v a="$expect" -v b="$p" 'BEGIN { print a + b }') ;; esac
    done
    echo "warm-app-cache: booting $(what_of cold-on) (cold-on): $(printf '%s\n' "$todo" | grep -c .) of $(grep -c . "$COLDROWS")" \
         "row(s) on $DISPLAY, one at a time, each its own hold, uncapped (to the call's end, $(( deadline - $(date +%s) )) s from" \
         "now; each row's card wait at most ${WAIT} s), expected ~$(printf '%.0f' "$expect") s by the rows' prices" \
         "(${ptable}${unpriced:+; unpriced:$unpriced}): $names"
    for r in $names; do rm -f "$COLD_SDIR/$r.driver-key" "$COLD_SDIR/$r.driver-key.inputs"; done   # (a row is stamped only by a
    cold_seed "$names"                                                                            # prime that ran to its end)
    t0=$(date +%s)
    ( H="$TESTS/warm-cold-home"; rm -rf "$H"; mkdir -p "$H"
      HOME="$H" JAH_WARM_KEY="$KEY" JAH_COLD_ONLY="$names" JAH_COLD_WAIT="$WAIT" JAH_COLD_CTEST_DIR="$BUILD" env -u __GL_SHADER_DISK_CACHE $(cov_env cold-on) nice -n 10 \
          bash "$SRC/tests/support/warm_cold_rows.sh" "$COLDROWS" "$deadline" "$LOGS/cold-on"; rc=$?; rm -rf "$H"; exit $rc ) > "$log" 2>&1
    rc=$?
    wall=$(( $(date +%s) - t0 ))
    grep -E '^warm_cold_rows: ' "$log" | grep -v ': skipped (primed' | head -40
    RAN=1
    mkdir -p "$COLD_SDIR"; n=0; nobytes=""
    while IFS= read -r line; do
        [ -n "$line" ] || continue
        row=${line%%$'\t'*}
        if grep -qF "warm_cold_rows: $row: PRIMED" "$log"; then
            if ! row_carries "$line"; then   # (a stamp says warm only when the bytes it names exist: prime_carries)
                rs=$(row_state "$line" | tr '\n' ' ' | sed 's/ $//')
                echo "warm-app-cache: $row: PRIMED but NOT STAMPED - its prime carried no bytes (its own state:" \
                     "${rs:-none - no private driver cache, no seed})"
                nobytes="$nobytes $row"; continue
            fi
            cold_stamp "$line" > "$COLD_SDIR/$row.driver-key"; stamp_inputs "$COLD_SDIR/$row.driver-key" "$COLD_INPUTS"; n=$((n + 1))
            prime_publish "$row" "$line"
        fi
    done < "$COLDROWS"
    note_wall cold-on "$(grep -oE 'PRIMED - its run [0-9]+ s' "$log" | awk '{ s += $(NF - 1) } END { print s + 0 }')"
    # A PRIME THAT CARRIED NO BYTES FAILS THE CALL, as an abandoned one does (REDS-C5's final read, the lead's ruling (a)): a cold
    # line whose own state holds nothing - its private driver cache lost from its registration, the box's SHARED cache under
    # it again - made nothing a later run can use, and a call that returned 0 over it re-primed it at every call unseen
    if [ -n "$nobytes" ]; then
        echo "warm-app-cache: the cold-on boot FAILED after ${wall} s - A PRIME CARRIED NO BYTES, NOT STAMPED:${nobytes}" \
             "(a COLD row's own state - its exe's private driver cache, its seed - holds nothing: irisgl/tests/cmake/rows.cmake" \
             "_jah_cold_driver_cache) - ${n} other row(s) primed and stamped; each row's log in $LOGS/cold-on"
        return 1
    fi
    if [ $rc = 1 ]; then
        echo "warm-app-cache: the cold-on boot FAILED after ${wall} s - A PRIME FAILED, NOT STAMPED: $(grep -E "^warm_cold_rows: .*: NOT PRIMED - (its run CRASHED|the seed is not fresh|its builds ABANDONED|its fixture's setup FAILED|its run ended RED)" "$log" |
             sed -E "s/^warm_cold_rows: ([^:]*): NOT PRIMED - (its run CRASHED|the seed is not fresh after its run|its builds ABANDONED|its fixture's setup FAILED|its run ended RED) \(([^)]*)\).*/\1 (\2: \3)/" | tr '\n' ';' | sed 's/;$//; s/;/; /g')" \
             "- ${n} other row(s) primed and stamped; each row's log in $LOGS/cold-on"
        return 1
    fi
    if [ $rc = 75 ]; then
        echo "warm-app-cache: the cold-on boot primed ${n} row(s) in ${wall} s; the rest wait (the card stayed held past a row's" \
             "wait, or the call's end came) - call again: --only $(echo "cold-on $rest" | tr -s ' ' ',' | sed 's/,$//')"
        exit 75
    fi
    if [ $rc -ne 0 ]; then
        echo "warm-app-cache: the cold-on boot FAILED (exit $rc) after ${wall} s - its log $log"
        return 1
    fi
    echo "warm-app-cache: $(what_of cold-on) primed at the cold key $CKEY - ${n} row(s), the boot ${wall} s"
    return 0
}
# THE WARM-UP's BOOTS WRITE THEIR COVERAGE (TEST-STREAMLINE-1 stage 2, the 2a audit's finding 1, the lead's ruling): in a
# JAH_COVERAGE build each boot's counters go under <build>/coverage/boots/<boot> (scripts/coverage_map.py reads them as the
# producers of the cached artefacts its class's rows load); in every other build nothing
COVERAGE=$(sed -n 's/^JAH_COVERAGE:BOOL=//p' "$BUILD/CMakeCache.txt" 2>/dev/null)
cov_env() {   # <boot>: the GCOV_PREFIX assignments for env, or nothing
    case "$COVERAGE" in ON|on|1|TRUE|true) mkdir -p "$BUILD/coverage/boots/$1"
        echo "GCOV_PREFIX=$BUILD/coverage/boots/$1 GCOV_PREFIX_STRIP=0" ;; esac
}
LABSCRIPT="$TESTS/warm-engine-cache.lab"
left="$RUN"
for b in $RUN; do
    left=${left#"$b"}; left=${left# }
    # an -on boot after its -off boot in this call: only on the cache that boot promoted
    case "$b" in *-on) off="${b%-on}-off"
        if [ -n "$(cache_why "$off")" ]; then
            echo "warm-app-cache: $b waits for $(what_of "$off") (not promoted by this call's $off boot) - the next call warms both"
            continue
        fi ;;
    esac
    case "$b" in
        app-off|app-on)
            [ -x "$APPX" ] || { echo "warm-app-cache: no app at $APPX" >&2; exit 2; }
            H="$TESTS/warm-app-cache-home"; FH_ARGS="--warm"; EXE="$APPX"
            if [ "$b" = app-off ]; then
                # (the GLSL dump this boot once wrote for source.shaders_spirv_valid is gone, 2026-11-21: the row reads the
                # engine's own bytes in the microcode caches - NONDET-1 F3; its tier boots' logs go to this call's logs)
                boot app-off "$APP_SHARED" "$APP_STAMP" "$H" "$LOGS/app-off.log" "$left" \
                    bash "$SRC/tests/support/warm_app_boot.sh" "$APPX" "$H/run/warm.png" "$SETS" "$LOGS" || exit 1
            else
                driver_boot app-on "$APP_DSTAMP" "$APPX" "$H" "$LOGS/app-on.log" "$left" \
                    "$APPX" --engine-selftest "$H/run/warm.png" || exit 1
            fi ;;
        engine-off|engine-on)
            [ -x "$LABX" ] || { echo "warm-app-cache: no lab at $LABX" >&2; exit 2; }
            H="$TESTS/warm-engine-cache-home"; FH_ARGS="--warm --cache engine"; EXE="$LABX"
            printf 'frames 4\njs load %s\njs run\nquit\n' "$SRC/tests/support/warm_report.js" > "$LABSCRIPT"   # (its report's line)
            LABCMD=(env "JAHSHAKA_SHADER_CACHE_DIR=$H/.local/share/Jahshaka/shadercache" JAH_TEXTURE_CACHE=0
                    "$LABX" --headless --no-stdin --size 960x540 --data-root "$H/run/lab" --env photon-rough --tier epic
                    --script "$LABSCRIPT")
            if [ "$b" = engine-off ]; then
                boot engine-off "$ENG_SHARED" "$ENG_STAMP" "$H" "$LOGS/engine-off.log" "$left" "${LABCMD[@]}" || exit 1
            else
                driver_boot engine-on "$ENG_DSTAMP" "$LABX" "$H" "$LOGS/engine-on.log" "$left" \
                    "${LABCMD[@]}" || exit 1
            fi ;;
        cold-on)
            cold_boot "$left" || exit 1 ;;
    esac
done
still=""
for b in $SEL; do [ -z "$(why_of "$b")" ] || still="$still $b"; done
if [ -z "$still" ]; then
    echo "warm-app-cache: warm at $KEY - $(echo $SEL | tr ' ' ',')"
fi
exit 0
