#!/bin/bash
# tooling.warm_app_cache (URGENT #52) - scripts/warm-app-cache.sh's NO-OP PATH: warm at its key it answers at once and
# boots nothing; cold (no stamp, a moved key, a replaced cache) it says so - for each of its FOUR boots, the app rows' and
# the engine rows' caches with the driver's cache off and each exe's driver cache after it (PHOTON-7 11-2; the two-boot
# law #100/#102b; one boot a call, the card's wait bounded per boot, #106). On a scratch tests dir (--tests-dir), never
# the tree's shared cache; the boot itself is the script's own (not a test: once, uncapped, when the key moved).
# TEN ROWS, ONE SCRIPT (TEST-STREAMLINE-1: the whole ran 35.8 s quiet at 8a8503057 against a CPU row's 10-s budget and a
# 6.48-s price line - split by proof): <part> = boots (tooling.warm_app_cache: the four boots' answers and the stamps, what
# --check says without a boot), fake (tooling.warm_fake_boots: the fake boots, the budget and the bounded wait - split from
# boots by proof, ROW-BUDGET-3), short (tooling.warm_short: the boot's own printed wall, the hold's label - split from
# boots by proof, TE-WARM-C), cold (tooling.warm_cold_rows: the cold-on runner's rows - one at a time, the
# crashed prime, the seeds), coldcall (tooling.warm_cold_calls: a call's own bounds - the held card, the deadline, the logs)
# keys (tooling.warm_key: the key's terms, no top-up, the path-free stamps) or share (tooling.warm_cold_share: the cold rows'
# primes shared by identity in the box's state) or seed (tooling.warm_cold_seed: the cold prime's seed, H7 laws 1-3c) or store (tooling.warm_store: the box's warm store) or offmemo
# (tooling.warm_off_first_memo: every promoted -off boot writes the memo and publishes its product) or offtake
# (tooling.warm_off_taken: a tree whose box cache another key replaced takes its key's product back - no boot, no hold) or
# offtorn (tooling.warm_off_torn: a torn product never taken, and the published products' own cap); none = all twelve, a hand run.
# usage: warm_app_cache.sh <source-dir> <build-dir> [boots|fake|short|cold|coldcall|keys|share|seed|store|offmemo|offtake|offtorn]
set -u
# (the boots' DISPLAY is :99 - a RIG number, URGENT #195: warm-app-cache.sh refuses any other; the fakes connect to nothing)
SRC=${1:?source}; BUILD=${2:?build}; PART=${3:-all}
case "$PART" in all|boots|fake|short|cold|coldcall|keys|share|seed|store|offmemo|offtake|offtorn) ;; *) echo "warm_app_cache.sh: <part> is boots, fake, short, cold, coldcall, keys, share, seed, store, offmemo, offtake or offtorn, not $PART" >&2; exit 64 ;; esac
want() { [ "$PART" = all ] || [ "$PART" = "$1" ]; }
W="$SRC/scripts/warm-app-cache.sh"
# THE CARD IS FED, NEVER READ (CODING_RULES § 6: a toy never reads the live box): every call below keys on this one toy card
# (name, driver, PCI id - nvidia-smi's own csv; a law that needs another card sets its own)
export JAH_GPU_FAKE="Toy Card, 1.0, 0xAAAA"
T=${KEEP_T:-$(mktemp -d)}; [ -n "${KEEP_T:-}" ] || trap 'rm -rf "$T"' EXIT   # (KEEP_T=<dir>: a hand debug run keeps its toys)
CK="$SRC/irisgl/tests/support/shadercache_check.py"
# A TOY CACHE THAT IS ONE GENERATION (URGENT #117): its two files and a manifest naming them at their length and the
# engine's hash - the warm reads a cache that fails its own manifest as cold
# toy_cache <dir> <saved> <shaders> [<pipeline bytes added>]
toy_cache() {
    mkdir -p "$1"; printf '0123456789' > "$1/hlms.1.bin"; printf 'abcdefghijklmnopqrst' > "$1/pipeline.cache"
    [ -n "${4:-}" ] && head -c "$4" /dev/zero >> "$1/pipeline.cache"
    printf 'JAHCOMP1' > "$1/compute.bin"
    printf 'jahshaka-shader-cache 2\nsaved %s\nshaders %s\nfile hlms.1.bin 10 %s k1\nfile pipeline.cache %s %s k2\nfile compute.bin 8 %s k1\n' "$2" "$3" \
        "$(python3 -I "$CK" --hash "$1/hlms.1.bin")" "$(stat -c %s "$1/pipeline.cache")" "$(python3 -I "$CK" --hash "$1/pipeline.cache")" \
        "$(python3 -I "$CK" --hash "$1/compute.bin")" > "$1/cache-manifest.txt"
}
# THE FORK's SOURCE, as the real build names it (CMakeCache OGRE_NEXT_SOURCE): the cold key hashes its Hlms implementation
# (TE-WARM-C), so every toy build the key is computed on carries the line
OGRE_LINE=$(grep -m1 '^OGRE_NEXT_SOURCE:PATH=' "$BUILD/CMakeCache.txt")
toy_cache "$T/.shadercache" 1 2
toy_cache "$T/.shadercache-engine" 1 2
# THE KEY IS THE ENGINE's PRINTED IDENTITY (WARM-SHARE-1 S2; jahlab prints it, 4B.6: no app) AND THE STARTUP PASS's TWO GENERATED
# IDS: a toy build's bin/jahlab prints the real build's identity lines, its generated/ holds the real header (pass_moves edits it)
# (<toy>/identity.txt, a toy moves a line there) with the `media` line its own staged media's digest, as the engine's is
"$BUILD/bin/jahlab" --print-shader-identity > "$T/realid.txt" || { echo "warm_app_cache.sh: no identity from $BUILD/bin/jahlab"; exit 1; }
pass_moves() { sed -i "s/^\(#define JAH_STARTUP_PASS_${3:-SOURCES}_ID \"\)/\1$2/" "$1/generated/jah_startup_pass_id.h"; }   # <toy build> <hex digit> [CODE]
fake_print() {   # <toy build>
    mkdir -p "$1/bin" "$1/generated"; cp "$T/realid.txt" "$1/identity.txt"
    cp "$BUILD/generated/jah_startup_pass_id.h" "$1/generated/"
    printf '#!/bin/sh\n[ "$1" = --print-shader-identity ] || exit 0\nb=$(cd "$(dirname "$0")/.." && pwd)\nm=$(cd "$b/bin/media" 2>/dev/null && find . -type f | LC_ALL=C sort | xargs -r cat | sha256sum | cut -c1-32)\nsed "s/^media .*/media ${m:-none}/" "$b/identity.txt"\n' > "$1/bin/jahlab"
    chmod +x "$1/bin/jahlab"
}
toy_tree() {   # <dir>: a toy build the key reads (the keys, store and off parts), a cold row under it
    local b="$1/build"
    mkdir -p "$b/engine/generated" "$b/bin/media/Hlms" "$b/bin/media/Photon" "$b/bin/media/x" "$b/tests/row" "$b/tests/.shadercache"
    cp "$BUILD/engine/generated/jahshaka_engine_build_id.h" "$b/engine/generated/"
    printf 'CMAKE_BUILD_TYPE:STRING=Debug\n%s\n' "$OGRE_LINE" > "$b/CMakeCache.txt"; fake_print "$b"
    printf 'h' > "$b/bin/media/Hlms/a.any"; printf 'p' > "$b/bin/media/Photon/b.any"; printf 'x' > "$b/bin/media/x/c.png"
    printf '#!/bin/sh\nmkdir -p "$__GL_SHADER_DISK_CACHE_PATH"; echo b > "$__GL_SHADER_DISK_CACHE_PATH/p.bin"\nexit 0\n' > "$b/tests/row/fx"
    chmod +x "$b/tests/row/fx"   # (its prime's bytes: a stamp says warm only when they exist, REDS-C5)
    printf 'p.cold\t%s\t-JAH_X\tenv\t__GL_SHADER_DISK_CACHE_PATH=%s\t%s\t--in\t%s\n' "$b/tests/row" "$b/tests/row/dc" "$b/tests/row/fx" \
        "$b/tests/row/in.js" > "$b/tests/rows.txt"
}
fail=0
# an -off stamp written by hand carries its boot's list as the warm-up writes it (<stamp>.used: the boot's own microcode keys)
used_by_hand() { printf '%s\n' 01000000000000000200000000000000 > "$1.used"; printf 'JAHMODS1\000\000\000\000' > "$1.used.modules"; }
ok() { echo "  ok: $1"; }
no() { echo "  FAIL: $1"; fail=$((fail + 1)); }
# the exes the -on stamps name (the driver's per-exe key is the exe's name): two fakes, the same in every call below
printf '#!/bin/sh\nexit 0\n' > "$T/app"; printf '#!/bin/sh\nexit 0\n#lab\n' > "$T/lab"; chmod +x "$T/app" "$T/lab"
cp "$T/app" "$T/app2"
: > "$T/cold-none"   # no cold row: cold-on has nothing to warm (its own cases at the end)
X=(--app "$T/app" --lab "$T/lab" --cold-rows "$T/cold-none")
eid() { basename "$1"; }
key=$("$W" "$BUILD" --key)   # the build's key (each part reads it; the boots part proves --check names it)
# the app-off stamp's third line: the digest of the rows' test tiers (<build>/tests/test-boot-sets.txt)
SD="sets $( [ -f "$BUILD/tests/test-boot-sets.txt" ] && sha256sum < "$BUILD/tests/test-boot-sets.txt" | cut -c1-16 || echo none)"
# THE STAMP ONLY ON A PROMOTION (the lead's gap, #52): a FAKE app (--app; it compiles nothing, touches no card - the
# lock is declared held - and needs no display) grows the home's cache; fresh_home's own rules promote it or not.
# A scratch build-shaped dir: fresh_home shares a cache only under a `tests` dir beside a CMakeCache.txt.
B="$T/b"; mkdir -p "$B/tests/.shadercache" "$B/tests/.shadercache-engine"; touch "$B/CMakeCache.txt"
toy_cache "$B/tests/.shadercache" 1 2
toy_cache "$B/tests/.shadercache-engine" 1 2
cat > "$T/fake-app" <<'APP'
#!/bin/sh
# the fake boot: the home's cache grows (a NEW manifest - its seeded one is a hard link of the shared one); with
# FAKE_RACE set, another home's promotion lands first (the shared manifest rewritten at the same keys)
# (the file lines kept as seeded: the linked files are the shared cache's, one generation)
c="$HOME/.local/share/Jahshaka/shadercache"
mkdir -p "$c"; files=$(grep '^file ' "$c/cache-manifest.txt"); rm -f "$c/cache-manifest.txt"
printf 'jahshaka-shader-cache 2\nsaved 2\nshaders %s\n%s\n' "${FAKE_SHADERS:-3}" "$files" > "$c/cache-manifest.txt"   # (FAKE_SHADERS: the boot's shader count)
[ -z "${FAKE_TORN:-}" ] || echo "file missing.bin 3 0000000000000000 k1" >> "$c/cache-manifest.txt"   # (FAKE_TORN: the home fails its own manifest)
if [ -n "${FAKE_RACE:-}" ]; then
    rm -f "$FAKE_RACE/cache-manifest.txt"
    printf 'jahshaka-shader-cache 2\nsaved 9\nshaders 4\n%s\n' "$files" > "$FAKE_RACE/cache-manifest.txt"
fi
# THE PROCESS's COMPILE REPORT on its stdout (SHADER-SYSTEM-1 stage 8), the lab's through its console's prefix
case " $* " in *" --headless "*) p="LAB JS LOG: " ;; *) p="" ;; esac
echo "${p}compile-report: fake $*"
# THE LAUNCH's OWN STAMPS (the engine's entry-uses.bin, EntryUses.h; by rename, as the engine writes - the seeded file is a link of
# the shared one): launch 7 used the microcode entries (1,2) and (3,4); (5,6) was last used at launch 3; (7,8) is a compute
# record. FAKE_NO_USES: this launch writes none (the home keeps the seeded link)
[ -n "${FAKE_NO_USES:-}" ] || python3 -I -c 'import os, struct, sys
e = [(1, 1, 2, 7), (1, 3, 4, 7), (1, 5, 6, 3), (2, 7, 8, 7)]
b = b"JAHUSES2" + struct.pack("<IQ", 7, len(e)) + b"".join(struct.pack("<BQQI", *x) for x in e) + bytes(16)
open(sys.argv[1] + ".t", "wb").write(b); os.replace(sys.argv[1] + ".t", sys.argv[1])' "$c/entry-uses.bin"
exit 0
APP
chmod +x "$T/fake-app"
F=(--app "$T/fake-app" --lab "$T/fake-app" --cold-rows "$T/cold-none")
# THE COLD ROWS' FAKES (the cold and coldcall parts): a fake that records how it ran and exits with its own red on a cold cache
# (green on the cache its first run made, as a cold row's law is: E1), and a
# fake that records its start and end (0.3 s apart: the one-at-a-time law reads their order, not their length)
CR="$T/cold-rows"; mkdir -p "$T/cwd"; CS="$B/tests/.cold-rows"
# (their build is a TOY's, $CB: a stamp says warm only when the bytes it names exist - REDS-C5 - so each fake, as a COLD engine
# row does (irisgl/tests/cmake/rows.cmake _jah_cold_driver_cache), writes its private driver cache under the build: never the live one)
toy_tree "$T/ct"; CB="$T/ct/build"; ckey=$("$W" "$CB" --key); S="$CB/tests/s"
dcl() { printf 'env\t__GL_SHADER_DISK_CACHE_PATH=%s/tests/dc/%s' "$CB" "$1"; }   # <row>: the line's private driver cache words
DCW='mkdir -p "$__GL_SHADER_DISK_CACHE_PATH/GLCache"; echo b > "$__GL_SHADER_DISK_CACHE_PATH/GLCache/p.bin"'   # a fake's driver cache
printf '#!/bin/sh\n[ -f "$__GL_SHADER_DISK_CACHE_PATH/GLCache/p.bin" ] && w=1\n%s\necho "$PWD|$1|${JAHSHAKA_SHADER_CACHE_DIR:-unset}|${__GL_SHADER_DISK_CACHE:-on}|${JAH_TIER_X:-none}|${JAH_GONE_X:-unset}" > "%s/cold-ran"\necho run >> "%s/cold-runs"\n[ -n "$w" ] && exit 0\necho "FAIL: its own law"\nexit 3\n' "$DCW" "$T" "$T" > "$T/coldfx"
chmod +x "$T/coldfx"
printf 'x.cold\t%s\tJAH_TIER_X=epic photon\x1f-JAH_GONE_X\t%s\t%s\targ1\n' "$T/cwd" "$(dcl x.cold)" "$T/coldfx" > "$CR"
C=(--app "$T/fake-app" --lab "$T/fake-app" --cold-rows "$CR")
printf '#!/bin/sh\n%s\necho "start $(basename "$PWD") $(date +%%s%%N)" >> "%s/order"; sleep 0.3; echo "end $(basename "$PWD") $(date +%%s%%N)" >> "%s/order"\nexit 0\n' "$DCW" "$T" "$T" > "$T/seqfx"
chmod +x "$T/seqfx"; mkdir -p "$T/y" "$T/z"
# THE OTHER BUILD's RECORD TOY (the fake part's P): a toy build warm at its key whose app cache's startup-pass record names
# pass aaaa.. while the build's pass id is bbbb.. (sets B4, k4, i4)
b4_toy() {
    B4="$T/b4"; rm -rf "$B4"; mkdir -p "$B4/tests" "$B4/engine/generated" "$B4/generated" "$B4/bin/media"; echo "$OGRE_LINE" > "$B4/CMakeCache.txt"; toy_cache "$B4/tests/.shadercache" 1 2; fake_print "$B4"
    cp "$BUILD/engine/generated/jahshaka_engine_build_id.h" "$B4/engine/generated/"; cp -r "$BUILD/bin/media/Hlms" "$BUILD/bin/media/Photon" "$B4/bin/media/" 2>/dev/null
    printf '#define JAH_STARTUP_PASS_CODE_ID "%s"\n' bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb > "$B4/generated/jah_startup_pass_id.h"
    grep '^#define JAH_STARTUP_PASS_SOURCES_ID ' "$BUILD/generated/jah_startup_pass_id.h" >> "$B4/generated/jah_startup_pass_id.h"
    printf 'pass=%s|media=m|cache=c\n' aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa > "$B4/tests/.shadercache/warm-pass.key"
    k4=$("$W" "$B4" --key); printf '%s\n%s\n%s\n' "$k4" "k1 k2 " "sets none" > "$B4/tests/.shadercache.warm-key"; used_by_hand "$B4/tests/.shadercache.warm-key"
    i4=$(stat -c %i "$B4/tests/.shadercache/hlms.1.bin")
}
if want boots; then
used_by_hand "$T/.shadercache.warm-key"; used_by_hand "$T/.shadercache-engine.warm-key"
out=$("$W" "$BUILD" --check --tests-dir "$T" "${X[@]}"); rc=$?
key=$(echo "$out" | sed -n 's/^cold at \([0-9a-f]*\): .*/\1/p')
[ $rc = 3 ] && [ -n "$key" ] && echo "$out" | grep -q "the app rows' cache (app-off): no warm-up recorded" &&
    echo "$out" | grep -q "the lab exe's driver cache (engine-on): no driver-cache boot recorded" &&
    ok "no stamp: cold at $key, every boot named, exit 3" || no "no stamp: '$out' rc $rc"
[ "$("$W" "$BUILD" --check --tests-dir "$T" "${X[@]}" | sed -n 's/^cold at \([0-9a-f]*\):.*/\1/p')" = "$key" ] &&
    ok "the key is the build's, the same twice" || no "the key moved between two reads"
printf '%s\n%s\n' "$key" "k1 k2 " > "$T/.shadercache.warm-key"
out=$("$W" "$BUILD" --check --tests-dir "$T" "${X[@]}" --only app-off); rc=$?
[ $rc = 3 ] && echo "$out" | grep -q "the rows' test tiers changed since" &&
    ok "an app-off stamp without the rows' test tiers: cold, exit 3" || no "no sets line: '$out' rc $rc"
printf '%s\n%s\n%s\n' "$key" "k1 k2 " "$SD" > "$T/.shadercache.warm-key"
out=$("$W" "$BUILD" --check --tests-dir "$T" "${X[@]}" --only app-off); rc=$?
[ $rc = 0 ] && [ "$out" = "warm at $key" ] && ok "--only app-off answers for that boot alone: warm, exit 0" ||
    no "--only app-off: '$out' rc $rc"
# THE LAYER KEY IS THE MANIFEST's FIFTH FIELD (ROW-BUDGET-3): a version-3 manifest (SHADER-SYSTEM-1 7.10, the zstd layers) adds a
# sixth, the layer's raw length. Read as the last field, every green row's promotion that grew a layer at the SAME key read
# "replaced at another key since", and the take-back re-installed the warm-up's product over the row's promoted permutations:
# gi.card_residency.walk compiled 14 in its frames on every run. The same stamp and keys with the sixth field added: still warm
cp "$T/.shadercache/cache-manifest.txt" "$T/man.v2"
sed -i 's/^\(file .*\)$/\1 777/' "$T/.shadercache/cache-manifest.txt"
out=$("$W" "$BUILD" --check --tests-dir "$T" "${X[@]}" --only app-off); rc=$?
mv "$T/man.v2" "$T/.shadercache/cache-manifest.txt"
[ $rc = 0 ] && [ "$out" = "warm at $key" ] && ok "a version-3 manifest (a sixth field, the raw length) at the stamp's layer keys: warm, exit 0" ||
    no "the v3 manifest's layer keys: '$out' rc $rc"
out=$("$W" "$BUILD" --check --tests-dir "$T" "${X[@]}" --only app); rc=$?
[ $rc = 3 ] && [ "$out" = "cold at $key: the app exe's driver cache (app-on): no driver-cache boot recorded" ] &&
    ok "the app's -off boot warm, its -on boot unstamped: the pair reads cold, exit 3" || no "app-on unstamped: '$out' rc $rc"
printf '%s\n%s\n' "$key" "$(eid "$T/app")" > "$T/.shadercache.driver-key"
out=$("$W" "$BUILD" --check --tests-dir "$T" "${X[@]}"); rc=$?
[ $rc = 3 ] && [ "$out" = "cold at $key: the engine rows' cache (engine-off): no warm-up recorded; the lab exe's driver cache (engine-on): no driver-cache boot recorded" ] &&
    ok "the app's two boots warm, the engine's unstamped: cold, exit 3" || no "engine unstamped: '$out' rc $rc"
printf '%s\n%s\n' "$key" "k1 k2 " > "$T/.shadercache-engine.warm-key"
printf '%s\n%s\n' "$key" "$(eid "$T/lab")" > "$T/.shadercache-engine.driver-key"
out=$("$W" "$BUILD" --check --tests-dir "$T" "${X[@]}"); rc=$?
[ $rc = 0 ] && [ "$out" = "warm at $key" ] && ok "all four stamps at the key: warm, exit 0" || no "warm stamps: '$out' rc $rc"
# THE BOOT's OWN LIST (NONDET-1 stage 4): the shared cache is a union of every tree's forms, so an -off stamp without the list of
# the modules its boot used is cold - a row of the SPIR-V reads only that list (red before: warm without it)
mv "$T/.shadercache-engine.warm-key.used" "$T/used.keep"
out=$("$W" "$BUILD" --check --tests-dir "$T" "${X[@]}" --only engine-off); rc=$?
mv "$T/used.keep" "$T/.shadercache-engine.warm-key.used"
[ $rc = 3 ] && echo "$out" | grep -q "(engine-off): no list of the warm-up's own modules beside its stamp" &&
    ok "an -off stamp at the key without its boot's list of modules: cold, exit 3" || no "no list: '$out' rc $rc"
t0=$(date +%s%N)
out=$("$W" "$BUILD" --tests-dir "$T" "${X[@]}"); rc=$?
ms=$(( ($(date +%s%N) - t0) / 1000000 ))
[ $rc = 0 ] && [ "$out" = "warm at $key" ] && [ $ms -lt 5000 ] && ok "THE NO-OP: warm at $key, exit 0, nothing booted, $ms ms" ||
    no "the no-op path: '$out' rc $rc in $ms ms"
touch -d '2001-01-01' "$T/app"
out=$("$W" "$BUILD" --check --tests-dir "$T" "${X[@]}" --only app); rc=$?
[ $rc = 0 ] && ok "a relinked app exe of the same name: its driver cache still warm (the driver keys on the name), exit 0" ||
    no "relinked exe: '$out' rc $rc"
out=$("$W" "$BUILD" --check --tests-dir "$T" --app "$T/app2" --lab "$T/lab" --only app); rc=$?
[ $rc = 3 ] && echo "$out" | grep -q "(app-on): stored for another exe (app)" && ok "an exe of another name: its driver cache reads cold, exit 3" ||
    no "another exe: '$out' rc $rc"
printf '%s\n%s\n' "$key" "$(eid "$T/app")" > "$T/.shadercache.driver-key"
printf '%s\n%s\n' "0123456789abcdef" "k1 k2 " > "$T/.shadercache.warm-key"
out=$("$W" "$BUILD" --check --tests-dir "$T" "${X[@]}"); rc=$?
[ $rc = 3 ] && echo "$out" | grep -q 'the key moved (warmed at 0123456789abcdef)' && ok "a stamp at another key: cold, exit 3" || no "moved key: '$out' rc $rc"
printf '%s\n%s\n' "$key" "0123456789abcdef" > "$T/.shadercache.driver-key"
out=$("$W" "$BUILD" --tests-dir "$T" "${X[@]}" --only app-on); rc=$?
[ $rc = 3 ] && echo "$out" | grep -q 'call --only app-off first; nothing booted' &&
    ok "an -on boot asked for alone on a cold -off cache: refused, nothing booted, exit 3" || no "-on before -off: '$out' rc $rc"
printf '%s\n%s\n%s\n' "$key" "k1 k2 " "$SD" > "$T/.shadercache.warm-key"
printf '%s\n%s\n' "$key" "$(eid "$T/app")" > "$T/.shadercache.driver-key"
# A TORN SHARED CACHE (URGENT #117): every stamp at the key and the layer keys as recorded, but a file of other bytes
# than its manifest's hash (the same length) - the engine boots cold on it, so the warm reads it cold
cp "$T/.shadercache-engine/pipeline.cache" "$T/pipeline.good"
printf 'ABCDEFGHIJKLMNOPQRST' > "$T/.shadercache-engine/pipeline.cache"
out=$("$W" "$BUILD" --check --tests-dir "$T" "${X[@]}"); rc=$?
[ $rc = 3 ] && echo "$out" | grep -q "the engine rows' cache (engine-off): the shared cache fails its own manifest (pipeline.cache: its hash" &&
    ! echo "$out" | grep -q '(app-off)' &&
    ok "a TORN shared cache (a file of other bytes, the stamps and keys as recorded): that boot cold, exit 3" ||
    no "torn cache: '$out' rc $rc"
mv "$T/pipeline.good" "$T/.shadercache-engine/pipeline.cache"
rm "$T/.shadercache-engine/hlms.1.bin"
out=$("$W" "$BUILD" --check --tests-dir "$T" "${X[@]}" --only engine-off); rc=$?
[ $rc = 3 ] && echo "$out" | grep -q "hlms.1.bin: named by the manifest, not there" && ok "...and one missing a file its manifest names: cold, exit 3" ||
    no "missing file: '$out' rc $rc"
toy_cache "$T/.shadercache-engine" 1 2
sed -i 's/ k2$/ k3/' "$T/.shadercache/cache-manifest.txt"
out=$("$W" "$BUILD" --check --tests-dir "$T" "${X[@]}"); rc=$?
[ $rc = 3 ] && echo "$out" | grep -q 'replaced at another key' && ok "the shared cache replaced at another layer key: cold, exit 3" || no "replaced cache: '$out' rc $rc"
rm -rf "$T/.shadercache"
out=$("$W" "$BUILD" --check --tests-dir "$T" "${X[@]}"); rc=$?
[ $rc = 3 ] && echo "$out" | grep -q 'the shared cache is gone' && ok "no shared cache: cold, exit 3" || no "gone cache: '$out' rc $rc"
"$W" "$BUILD" --check --tests-dir "$T" --only app-of > /dev/null 2>&1; rc=$?
[ $rc = 64 ] && ok "a bad --only value: exit 64" || no "a bad --only: rc $rc"
fi
if want fake; then
# THE FAKE BOOTS (tooling.warm_fake_boots; split from boots by proof, ROW-BUDGET-3: the two ran 9.3-12.6 s against a CPU row's
# 10 s): what a call that BOOTS does - the promotion fresh_home makes or refuses, each process's compile report, the boot's own
# list of modules, the tree's rig as the display, the walls, the budget, the card's bounded wait, no top-up, the pass record,
# the coverage profile's prefix. The boots part above proves what --check answers without a boot.
out=$(FAKE_RACE="$B/tests/.shadercache" DISPLAY=:99 JAH_GPU_LOCK_HELD=1 "$W" "$BUILD" --tests-dir "$B/tests" "${F[@]}"); rc=$?
[ $rc = 0 ] && echo "$out" | grep -q 'NOT promoted' && [ ! -e "$B/tests/.shadercache.warm-key" ] &&
    ok "a promotion fresh_home does not make (its rule 3's merge refused - here no jahlab in the toy build: NOT merged): the boot passed, NO stamp" || no "skipped promotion: '$out' rc $rc"
[ ! -e "$B/tests/.shadercache.driver-key" ] && echo "$out" | grep -q 'app-on waits for the app rows. cache' &&
    ok "...and the app's -on boot does not run on the unpromoted cache: not stamped" || no "app-on after a skip: '$out'"
[ -e "$B/tests/.shadercache-engine.warm-key" ] && [ -e "$B/tests/.shadercache-engine.driver-key" ] &&
    grep -q 'shaders 3' "$B/tests/.shadercache-engine/cache-manifest.txt" &&
    ok "...while the engine rows' cache, booted by the lab and promoted, is stamped, and its -on boot after it" || no "the engine boots: '$out'"
# THE WARM-UP PRINTS EVERY PROCESS's COMPILE REPORT (SHADER-SYSTEM-1 stage 8): the lab's two boots (off, on), their lines as
# the lab prints them (red before: the boots' report lines were in their logs only)
[ "$(echo "$out" | grep -c '^LAB JS LOG: compile-report: fake --headless ')" = 2 ] &&
    ok "the warm-up shows the compile report of each lab boot (engine-off, engine-on)" || no "the lab boots' reports: '$out'"
out=$("$W" "$BUILD" --check --tests-dir "$B/tests" "${F[@]}"); rc=$?
[ $rc = 3 ] && echo "$out" | grep -q 'no warm-up recorded' && ok "...so the next call reads cold and warms again" || no "after the skip: '$out' rc $rc"
out=$(DISPLAY=:99 JAH_GPU_LOCK_HELD=1 "$W" "$BUILD" --tests-dir "$B/tests" "${F[@]}"); rc=$?
[ $rc = 0 ] && echo "$out" | grep -q "warm-app-cache: warm at $key" && [ -e "$B/tests/.shadercache.warm-key" ] &&
    [ -e "$B/tests/.shadercache.driver-key" ] && [ "$(sed -n 3p "$B/tests/.shadercache.warm-key")" = "$SD" ] &&
    echo "$out" | grep -q "^warm_app_boot: test tier " && grep -q 'shaders 3' "$B/tests/.shadercache/cache-manifest.txt" &&
    ok "a promotion that lands (the shared cache replaced by the boot's grown one): stamped, then the -on boot" ||
    no "landed promotion: '$out' rc $rc"
# ...and of each app process: the self-test of app-off and of app-on, and every tier boot of app-off (passed through
# warm_app_boot.sh from its log)
nt=0; [ -f "$BUILD/tests/test-boot-sets.txt" ] && nt=$(grep -c '^[^|]' "$BUILD/tests/test-boot-sets.txt")
[ "$(echo "$out" | grep -c '^compile-report: fake --engine-selftest ')" = 2 ] &&
    [ "$(echo "$out" | grep -c '^compile-report: fake --script .*/warm_tier\.js$')" = "$nt" ] &&
    ok "the warm-up shows the compile report of each app process (2 self-tests, $nt tier boots)" || no "the app boots' reports ($nt tiers): '$out'"
out=$("$W" "$BUILD" --check --tests-dir "$B/tests" "${F[@]}"); rc=$?
[ $rc = 0 ] && [ "$out" = "warm at $key" ] && ok "...and the next call reads warm" || no "after the landing: '$out' rc $rc"
own=$(printf '%s\n' 01000000000000000200000000000000 03000000000000000400000000000000)
[ "$(cat "$B/tests/.shadercache.warm-key.used" 2>&1)" = "$own" ] && [ "$(cat "$B/tests/.shadercache-engine.warm-key.used" 2>&1)" = "$own" ] &&
    ok "...each -off stamp carries its boot's OWN list: the microcode keys its launch stamped (not one an earlier launch used, not a compute record)" ||
    no "the boot's list: [$(tr '\n' ' ' < "$B/tests/.shadercache.warm-key.used" 2>&1)]"
rm -f "$B/tests/.shadercache.warm-key" "$B/tests/.shadercache.warm-key.used"
out=$(FAKE_NO_USES=1 DISPLAY=:99 JAH_GPU_LOCK_HELD=1 "$W" "$BUILD" --tests-dir "$B/tests" "${F[@]}" --only app-off); rc=$?
[ $rc = 0 ] && echo "$out" | grep -q "the app-off boot passed but wrote no list of its own modules" && [ ! -e "$B/tests/.shadercache.warm-key" ] &&
    [ ! -e "$B/tests/.shadercache.warm-key.used" ] &&
    ok "a boot whose home still holds the seeded table (its launch wrote none: an earlier launch's stamps): no list, NOT stamped" ||
    no "a boot with no table of its own: rc $rc '$(echo "$out" | tail -2)'"
out=$(DISPLAY=:99 JAH_GPU_LOCK_HELD=1 "$W" "$BUILD" --tests-dir "$B/tests" "${F[@]}" --only app-off); rc=$?
[ $rc = 0 ] && [ -s "$B/tests/.shadercache.warm-key.used" ] && ok "...and the next boot that writes its table is stamped with its list" ||
    no "the re-warm: rc $rc '$(echo "$out" | tail -2)'"
# THE DISPLAY IS THE TREE's RIG (WORKFLOW-STREAMLINE-1 5.8: one way to get a display): with no DISPLAY a boot runs on
# `rig.sh up --env` and the rig it started comes down at the end. Hermetic: a tree of links to this one's scripts and tests (its
# rig-xvfb.pid there, never in the real tree; no lane's live rig reused) and a FAKE X server (a script named Xvfb on PATH, its
# files in a private X dir). (red on the old script: it started its own Xvfb, a real one, recorded by `$!` of its wrapper)
mkdir -p "$T/rt/scripts" "$T/xr" "$T/xbin"; ln -s "$SRC"/scripts/* "$T/rt/scripts/"; ln -s "$SRC/tests" "$T/rt/tests"; ln -s "$SRC/irisgl" "$T/rt/irisgl"
printf '%s\n' '#!/bin/bash' 'n=${1#:}; d=${JAH_RIG_XDIR:?}' 'printf "%10d\n" $$ > "$d/.X$n-lock"; mkdir -p "$d/.X11-unix"; : > "$d/.X11-unix/X$n"' \
    'trap '"'"'rm -f "$d/.X$n-lock" "$d/.X11-unix/X$n"; exit 0'"'"' TERM' 'for i in $(seq 300); do sleep 0.2; done' > "$T/xbin/Xvfb"; chmod +x "$T/xbin/Xvfb"
rm -f "$B/tests/.shadercache.driver-key"
out=$(env -u DISPLAY PATH="$T/xbin:$PATH" JAH_RIG_XDIR="$T/xr" JAH_GPU_LOCK_HELD=1 "$T/rt/scripts/warm-app-cache.sh" "$BUILD" --tests-dir "$B/tests" "${F[@]}" --only app-on); rc=$?
[ $rc = 0 ] && echo "$out" | grep -q 'booting the app exe.s driver cache (app-on): .* on :60 ' && [ -e "$B/tests/.shadercache.driver-key" ] \
    && [ ! -e "$T/xr/.X60-lock" ] && [ ! -e "$T/rt/rig-xvfb.pid" ] \
    && ok "no DISPLAY: the boot ran on the tree's rig (rig.sh up --env, :60), stamped, and the rig it started is down (no pid file, no server)" \
    || no "the boot on the rig: rc $rc '$(echo "$out" | head -4)' pid file $(cat "$T/rt/rig-xvfb.pid" 2>&1)"
awk '{ n[$1] = 1 } END { exit (n["app-off"] && n["app-on"] && n["engine-off"] && n["engine-on"]) ? 0 : 1 }' "$B/tests/.warm-walls" &&
    ok "each boot's wall recorded (.warm-walls: the next call's estimate)" || no "the walls: $(cat "$B/tests/.warm-walls" 2>&1)"
# THE BUDGET (#106): a boot that no longer fits the call's budget is not started - exit 75, the boots left named
rm -f "$B/tests/.shadercache.warm-key" "$B/tests/.shadercache.driver-key"
echo "app-on 1000" >> "$B/tests/.warm-walls"
out=$(DISPLAY=:99 JAH_GPU_LOCK_HELD=1 "$W" "$BUILD" --tests-dir "$B/tests" "${F[@]}" --only app --budget 100); rc=$?
[ $rc = 75 ] && echo "$out" | grep -q 'the app-on boot (est. 1000 s) does not fit this call.s budget' &&
    echo "$out" | grep -q 'call again: --only app-on$' && [ -e "$B/tests/.shadercache.warm-key" ] &&
    [ ! -e "$B/tests/.shadercache.driver-key" ] &&
    ok "the -off boot ran, the -on boot past the budget not started: exit 75, 'call again: --only app-on'" ||
    no "the budget: '$out' rc $rc"
# THE CARD's WAIT BOUNDED PER BOOT (#106): the card held past the boot's wait - exit 75, nothing ran
# (this shell holds the lock on its own descriptor: no holder process outlives the row)
exec 8>"$T/gpu.lock"; flock 8
t0=$(date +%s)
# (JAH_GPU_LOCK_HELD unset: a row run under a holder - spec.sh test, gpu-exclusive.sh - inherits it, and the script
# under test would take the held card for its own and boot)
# (A BOOT THAT FITS DECLARES A SHORT HOLD, CARD-QUEUE-1: app-on's measured own wall 20 s -> --short 50, its ticket - kept as the
# exit 75's reservation - named <n>.s50)
cp "$B/tests/.warm-walls" "$T/walls.keep" 2> /dev/null; echo "app-on 20" > "$B/tests/.warm-walls"
out=$(env -u JAH_GPU_LOCK_HELD DISPLAY=:99 JAH_GPU_LOCK="$T/gpu.lock" "$W" "$BUILD" --tests-dir "$B/tests" "${F[@]}" --only app-on --budget 10); rc=$?
s=$(( $(date +%s) - t0 ))
exec 8>&-
if [ -e "$T/walls.keep" ]; then mv "$T/walls.keep" "$B/tests/.warm-walls"; else rm -f "$B/tests/.warm-walls"; fi
ls "$T/gpu.lock.q" 2> /dev/null | grep -qE '^[0-9]{12}\.s50$' && ok "a boot that fits a short hold declares one: app-on (own wall 20 s) took ticket <n>.s50" \
    || no "app-on with an own wall of 20 s did not declare --short 50: $(ls "$T/gpu.lock.q" 2> /dev/null | tr '\n' ' ')"
[ $rc = 75 ] && echo "$out" | grep -q 'the card stayed held 1 s' && echo "$out" | grep -q 'call again: --only app-on$' &&
    [ ! -e "$B/tests/.shadercache.driver-key" ] && [ $s -lt 10 ] &&
    ok "the card held past the boot's wait (a tenth of a 10-s budget): exit 75 in $s s, nothing booted" ||
    no "the held card: '$out' rc $rc in $s s"
# NO TOP-UP (WARM-SHARE-1 ruling 5; spikes/warm-share/drop-hlms.md: the top-up's --drop-hlms left the PBS recipes 41 -> 0 and
# every row compiled again): the startup pass's own code moved alone (its generated `pass-sources` id, a KEY term since
# TEST-COST-1 stage A; no layer key moved) - the key moves and ONE app-off boot runs ON THE UNION: its hlms and compute layers kept (the same inodes),
# nothing dropped; the next call is warm. (red on the old script: "a TOP-UP", a boot whose promotion dropped the hlms and compute
# layers) This toy build has NO generated pass id: its record is not judged (the moved pass id is P1-P3 below)
B2="$T/b2"; mkdir -p "$B2/tests" "$B2/engine/generated" "$B2/bin/media"; echo "$OGRE_LINE" > "$B2/CMakeCache.txt"; toy_cache "$B2/tests/.shadercache" 1 2; fake_print "$B2"
cp "$BUILD/engine/generated/jahshaka_engine_build_id.h" "$B2/engine/generated/"; cp -r "$BUILD/bin/media/Hlms" "$BUILD/bin/media/Photon" "$B2/bin/media/" 2>/dev/null
k2=$("$W" "$B2" --key); printf '%s\n%s\n%s\n' "$k2" "k1 k2 " "sets none" > "$B2/tests/.shadercache.warm-key"; used_by_hand "$B2/tests/.shadercache.warm-key"
pass_moves "$B2" f; k2b=$("$W" "$B2" --key)
i2=$(stat -c %i "$B2/tests/.shadercache/hlms.1.bin")
out=$(DISPLAY=:99 JAH_GPU_LOCK_HELD=1 "$W" "$B2" --tests-dir "$B2/tests" "${F[@]}" --only app-off); rc=$?
o2=$(DISPLAY=:99 JAH_GPU_LOCK_HELD=1 "$W" "$B2" --tests-dir "$B2/tests" "${F[@]}" --only app-off --check)
[ $rc = 0 ] && [ "$k2b" != "$k2" ] && echo "$out" | grep -q "cold at $k2b: .*(app-off): the key moved (warmed at $k2" &&
    grep -q '^file hlms\.1\.bin' "$B2/tests/.shadercache/cache-manifest.txt" && grep -q '^file compute\.bin' "$B2/tests/.shadercache/cache-manifest.txt" &&
    [ "$(stat -c %i "$B2/tests/.shadercache/hlms.1.bin")" = "$i2" ] && [ "$o2" = "warm at $k2b" ] &&
    ok "NO TOP-UP: the pass's code moved alone (its generated pass-sources id) - the key moves, ONE app-off boot on the union, its hlms and compute layers kept (the same inode), then warm" ||
    no "no top-up: rc $rc '$out' then '$o2' $(tr '\n' ';' < "$B2/tests/.shadercache/cache-manifest.txt")"
# THE STARTUP PASS's RECORD IS NO TERM OF WARMTH (SHADER-REDS 0d750ac4f: the app's gate runs its global pass on EVERY launch and
# never reads <cache>/warm-pass.key): a cache warm at the key whose record names ANOTHER build's pass id is WARM - --check answers
# "warm at" and the call boots nothing, the cache untouched (the same inode). (red on the script before: --check exit 3, "the
# startup pass's record is another build's", and one app-off boot to refresh a record no launch reads)
b4_toy
out=$(DISPLAY=:99 JAH_GPU_LOCK_HELD=1 "$W" "$B4" --tests-dir "$B4/tests" "${F[@]}" --only app-off --check); rc=$?
out2=$(DISPLAY=:99 JAH_GPU_LOCK_HELD=1 "$W" "$B4" --tests-dir "$B4/tests" "${F[@]}" --only app-off); rc2=$?
[ $rc = 0 ] && [ "$out" = "warm at $k4" ] && [ $rc2 = 0 ] && [ "$out2" = "warm at $k4" ] &&
    [ "$(stat -c %i "$B4/tests/.shadercache/hlms.1.bin")" = "$i4" ] && grep -q '^pass=aaaaaaaa' "$B4/tests/.shadercache/warm-pass.key" &&
    ok "P: a record of another build's pass id is no term of warmth - warm at the key, nothing booted, the cache untouched" ||
    no "P the record: --check rc $rc '$out'; the call rc $rc2 '$(echo "$out2" | tail -2)'"
# A COVERAGE BUILD's BOOT WRITES ITS PROFILE UNDER coverage/boots/<boot> (the 2a audit's finding 1; red before: nothing set it)
B3="$T/b3"; mkdir -p "$B3/tests"; printf 'JAH_COVERAGE:BOOL=ON\n%s\n' "$OGRE_LINE" > "$B3/CMakeCache.txt"; toy_cache "$B3/tests/.shadercache" 1 2; fake_print "$B3"
printf '#!/bin/sh\necho "$GCOV_PREFIX" > %s/b3.prefix\nexit 0\n' "$T" > "$T/covapp"; chmod +x "$T/covapp"
mkdir -p "$B3/engine/generated" "$B3/bin/media"; cp "$BUILD/engine/generated/jahshaka_engine_build_id.h" "$B3/engine/generated/"
cp -r "$BUILD/bin/media/Hlms" "$BUILD/bin/media/Photon" "$B3/bin/media/" 2>/dev/null
DISPLAY=:99 JAH_GPU_LOCK_HELD=1 "$W" "$B3" --tests-dir "$B3/tests" --app "$T/covapp" --lab "$T/covapp" --cold-rows "$T/cold-none" --only app-on > /dev/null 2>&1
printf '%s\n%s\n%s\n' "$("$W" "$B3" --key)" "k1 k2 " "sets none" > "$B3/tests/.shadercache.warm-key"; used_by_hand "$B3/tests/.shadercache.warm-key"
DISPLAY=:99 JAH_GPU_LOCK_HELD=1 "$W" "$B3" --tests-dir "$B3/tests" --app "$T/covapp" --lab "$T/covapp" --cold-rows "$T/cold-none" --only app-on > /dev/null 2>&1
[ "$(cat "$T/b3.prefix" 2>/dev/null)" = "$B3/coverage/boots/app-on" ] && [ -d "$B3/coverage/boots/app-on" ] &&
    ok "a JAH_COVERAGE build's boot writes its profile under coverage/boots/<boot>" || no "the boot's GCOV_PREFIX: '$(cat "$T/b3.prefix" 2>/dev/null)'"
fi
if want short; then
# THE BOOT's OWN WALL AND THE HOLD's LABEL (split from boots by proof, TE-WARM-C: the boots part ran 13.5 s against a CPU row's
# 10-s budget): what a warm-up's line PRINTS (the boot's own wall, the card's wait apart; the hold's label carries the key). (The
# predicted nothing-built boot's short hold, TE-WARM-WHY (B), went with the pass record's judgement: SHADER-REDS 0d750ac4f)
# THE BOOT's OWN WALL (block A, 2026-11-03: "the boot 75 s" was 27.5 s of the card's wait + 47.5 s of boot): another holder keeps
# the card 2 s past the call's ticket, the toy boot takes ~0 s - the line prints the boot's own wall and the wait beside it (red
# before: "the boot 3 s")
B4="$T/b4"; mkdir -p "$B4/tests"; echo "$OGRE_LINE" > "$B4/CMakeCache.txt"; toy_cache "$B4/tests/.shadercache" 1 2; fake_print "$B4"   # (cold: no warm-up recorded)
# (RED ONCE UNDER -j4, 2026-11-03, two races: (1) the walls were whole seconds and the wait floored - "own = wall - wait"
# read 2 s for a 0.4-s boot when the 2.1 s spanned three second boundaries; both are tenths now; (2) "sleep 0.3" assumed the
# holder had the lock by then - a loaded box can start the call first (wait 0): the call now starts only once the holder has
# written its mark under the lock, at most 5 s)
# THE LAW, RE-DERIVED (WS1-FIX2 item 9, 2026-11-20: red in PHOTON-7's first --code call at load ~40, "the boot 2.1 s (the card's
# wait 1.2 s)"). The old bar "the printed boot is UNDER the printed wait" compared two FORK-BOUND quantities: the toy boot
# (fresh_home + five fake processes: 0.3-0.6 s at load ~20, 2.1 s at ~40 under ctest -j12) against the holder's 2-s sleep MINUS
# the script's own start-up to its lock request (0.3-0.6 s at ~20, ~0.8 s at ~40) - its margin was forks, which CODING_RULES §6
# forbids (a toy holds its margin to a bar in SLEEPS). The rig is not in it: DISPLAY is given, so rig.sh is never called.
# What the line must prove is that the printed boot is the boot's OWN wall, the wait apart: the two printed figures SPLIT the
# call - boot + wait <= the call's own wall measured here (each printed figure is floored to tenths, so their sum never exceeds
# the true wall). The old defect printed the boot WITH the wait in it: boot + wait = wall + wait, over the call's wall by the
# whole wait. THE WAIT IS A SLEEP, never sleep-minus-start-up: the holder keeps the card until the call's TICKET is in the
# queue (<lock>.q/<n>, written by gpu-exclusive.sh just before its wait clock starts; a glob poll, no fork), THEN sleeps 2 s - so
# the printed wait is ~2 s however long the script takes to reach its lock request (a fixed 2-s or 3-s hold left 0 s of wait on
# one CPU shared with three busy loops: the start-up outlasted it). So the bar's margin is the holder's sleep alone.
# ITS DIRECTION: load only ADDS to the call's wall, never to the printed sum of a correct line, so load cannot make this bar a
# false red (measured on one CPU shared with three busy loops: boot 8.4 + wait 1.5 <= wall 11.8). What load can do is hide the
# defect: the defect overshoots by the wait (~2 s) and the call's own start-up and tail sit in its wall as slack - at a quiet
# box the defect reads red (boot 2.4 + wait 2.2 > wall 2.8), at that 1/4-CPU squeeze its slack (1.8 s) passed it. A regression
# is caught on any normal run; no load is a false red.
rm -f "$T/held4"
( flock 7; : > "$T/held4"
  for _ in $(seq 300); do set -- "$T/gpu4.lock.q"/[0-9]*; [ -e "$1" ] && break; sleep 0.05; done; sleep 2 ) 7>"$T/gpu4.lock" & hp=$!
for _ in $(seq 50); do [ -e "$T/held4" ] && break; sleep 0.1; done
tc0=$(date +%s%N)
out=$(env -u JAH_GPU_LOCK_HELD DISPLAY=:99 JAH_GPU_LOCK="$T/gpu4.lock" "$W" "$BUILD" --tests-dir "$B4/tests" "${F[@]}" --only app-off --budget 300); rc=$?
cw=$(( ($(date +%s%N) - tc0) / 100000000 ))   # the call's own wall, tenths (floored: the bar below is the stricter for it, +1)
wait $hp
ln=$(echo "$out" | grep "warm at $key - the boot")
bw=$(echo "$ln" | sed -n "s/.*the boot \([0-9]*\)\.\([0-9]\) s (the card's wait \([0-9]*\)\.\([0-9]\) s).*/\1\2 \3\4/p")
[ $rc = 0 ] && [ -e "$T/held4" ] && [ -n "$bw" ] && [ "${bw#* }" -ge 10 ] && [ "$(( 10#${bw% *} + 10#${bw#* } ))" -le "$(( cw + 1 ))" ] &&
    ok "the boot's printed wall is its own, the card's wait beside it, in tenths: boot ${bw% *} + wait ${bw#* } <= the call's wall $cw (+1)" ||
    no "the boot's wall: rc $rc '$ln', the call's wall $cw tenths (the holder's mark: $([ -e "$T/held4" ] && echo set || echo NOT set))"
# THE HOLD's LABEL CARRIES THE KEY IT WARMS (WARM-SHARE-1 S2: a hit - no hold - and a miss - a hold at that key - are read from
# the hold log; red before: "warm-app-cache (app-off)", no key)
grep -q "	warm-app-cache (app-off) at $key	" "$T/gpu4.lock.holds" &&
    ok "the warm-up's hold is logged with the key it warms: 'warm-app-cache (app-off) at $key'" ||
    no "the hold's label: $(cut -f6 "$T/gpu4.lock.holds" 2>/dev/null | sort -u | tr '\n' '|')"
fi
if want cold; then
# THE COLD ROWS (cold-on, URGENT #119; SHIP-CUT-2 0b): a row declared COLD makes its own cache, so cold-on runs each listed
# command once, uncapped, in its row's working directory, the shared-cache variable unset, ONE ROW AT A TIME, EACH ITS OWN HOLD
# (the lock declared held here: nested, at once), and stamps EACH ROW it judged PRIMED (.cold-rows/<row>.driver-key: the key, the
# row's line, the built digest). A FAKE cold row records where and how it ran, then exits 3 on its cold cache - a row's own red
# - and 0 on the cache that run made: its run on that cache, in a second hold, is the prime's verdict (E1: a failed prime never
# stamps) - PRIMED, the cold run's red printed. (red before E1: one run, "exit 3", PRIMED on the red)
out=$("$W" "$CB" --check --tests-dir "$B/tests" "${C[@]}" --only cold-on); rc=$?
[ $rc = 3 ] && echo "$out" | grep -q "the cold rows' own caches (cold-on): 1 of 1 to prime: x.cold (no prime recorded)" &&
    ok "a cold row listed, never primed at the key: cold-on cold, the row named, exit 3" || no "cold-on unstamped: '$out' rc $rc"
printf '# toy prices\nx.cold 12.6  a toy line\n' > "$T/prices.txt"
out=$(JAH_ROW_PRICES="$T/prices.txt" JAH_GONE_X=1 JAHSHAKA_SHADER_CACHE_DIR=/x __GL_SHADER_DISK_CACHE=0 DISPLAY=:99 JAH_GPU_LOCK_HELD=1 "$W" "$CB" --tests-dir "$B/tests" "${C[@]}" --only cold-on); rc=$?
# (URGENT #204: what it will prime and for how long, said before its first hold)
echo "$out" | grep -q "^warm-app-cache: booting .* (cold-on): 1 of 1 row(s) on :99, .*, expected ~13 s by the rows' prices (prices.txt): x.cold$" &&
    ok "cold-on says what it will prime before its first hold: the rows, their count, ~13 s by the price file (#204)" ||
    no "cold-on's line (#204): $(echo "$out" | grep 'booting' | head -1)"
[ $rc = 0 ] && echo "$out" | grep -q '^warm_cold_rows: x.cold: PRIMED - its run [0-9]* s (exit 0; .*its cold run was RED (exit 3: FAIL: its own law), its run on the cache it made green' &&
    [ "$(grep -c . "$T/cold-runs" 2>/dev/null)" = 2 ] &&
    [ "$(sed -n 1p "$CS/x.cold.driver-key" 2>/dev/null)" = "$("$W" "$CB" --cold-key)" ] &&   # (the cold rows' own key: TE-WARM-WHY (C))
    [ "$(cat "$T/cold-ran" 2>/dev/null)" = "$T/cwd|arg1|unset|on|epic photon|unset" ] &&
    ok "cold-on runs the row's command in its working directory with its args and its test tier (set and unset), the shared cache unset, the driver's cache on; its cold run's red printed, run once more on the cache it made - green: PRIMED and stamped" ||
    no "cold-on run: '$out' rc $rc ran: $(cat "$T/cold-ran" 2>&1)"
out=$("$W" "$CB" --check --tests-dir "$B/tests" "${C[@]}" --only cold-on); rc=$?
[ $rc = 0 ] && [ "$out" = "warm at $ckey" ] && ok "...and the next call reads cold-on warm" || no "cold-on after: '$out' rc $rc"
touch -d '2001-01-02' "$T/fake-app" "$T/coldfx"
out=$("$W" "$CB" --check --tests-dir "$B/tests" "${C[@]}" --only cold-on); rc=$?
[ $rc = 0 ] && [ "$out" = "warm at $ckey" ] &&
    ok "the app and a cold row's exe relinked (no shader moved): cold-on stays warm (URGENT #125: a relink is not a shader change)" ||
    no "a relinked app: '$out' rc $rc"
k2=$("$W" "$CB" --key); rc=$?
[ $rc = 0 ] && [ "$k2" = "$ckey" ] && ok "--key prints the tree's shader key alone ($k2), exit 0" || no "--key: '$k2' rc $rc"
# ONE AT A TIME, ONLY WHAT IS NOT PRIMED: two more rows (each records its start and end) - the primed x.cold is not run again,
# y and z run one after the other, never together
rm -f "$T/cold-ran"
printf 'y.cold\t%s\t\t%s\t%s\nz.cold\t%s\t\t%s\t%s\n' "$T/y" "$(dcl y.cold)" "$T/seqfx" "$T/z" "$(dcl z.cold)" "$T/seqfx" >> "$CR"
out=$("$W" "$CB" --check --tests-dir "$B/tests" "${C[@]}" --only cold-on); rc=$?
[ $rc = 3 ] && echo "$out" | grep -q '2 of 3 to prime: y.cold (no prime recorded); z.cold (no prime recorded)' &&
    ok "two rows newly registered COLD: cold-on cold for those two alone, exit 3" || no "new cold rows: '$out' rc $rc"
out=$(DISPLAY=:99 JAH_GPU_LOCK_HELD=1 "$W" "$CB" --tests-dir "$B/tests" "${C[@]}" --only cold-on); rc=$?
[ $rc = 0 ] && [ ! -e "$T/cold-ran" ] && [ -e "$CS/y.cold.driver-key" ] && [ -e "$CS/z.cold.driver-key" ] &&
    [ "$(cut -d' ' -f1,2 "$T/order" | tr '\n' '|')" = "start y|end y|start z|end z|" ] &&
    ok "...run ONE AT A TIME (y ended before z started), the primed x.cold not run again, each stamped" ||
    no "one at a time: '$out' rc $rc order: $(tr '\n' '|' < "$T/order" 2>&1)"
# A PRIME THAT CRASHED IS NEVER STAMPED (URGENT #155: .cold's prime died out of GPU memory and the stamp was written over it)
printf '#!/bin/sh\necho "VkResult = VK_ERROR_OUT_OF_DEVICE_MEMORY"\necho "*** Jahshaka crashed"\nexit 1\n' > "$T/oomfx"; chmod +x "$T/oomfx"
printf 'o.cold\t%s\t\t%s\n' "$T/cwd" "$T/oomfx" >> "$CR"
out=$(DISPLAY=:99 JAH_GPU_LOCK_HELD=1 "$W" "$CB" --tests-dir "$B/tests" "${C[@]}" --only cold-on); rc=$?
[ $rc = 1 ] && echo "$out" | grep -q '^warm_cold_rows: o.cold: NOT PRIMED - its run CRASHED (exit 1, VK_ERROR_OUT_OF_DEVICE_MEMORY)' &&
    [ "$(echo "$out" | tail -1 | grep -c 'the cold-on boot FAILED after [0-9]* s - A PRIME FAILED, NOT STAMPED: o.cold (its run CRASHED: exit 1, VK_ERROR_OUT_OF_DEVICE_MEMORY)')" = 1 ] && [ ! -e "$CS/o.cold.driver-key" ] &&
    "$W" "$CB" --check --tests-dir "$B/tests" "${C[@]}" --only cold-on | grep -q '1 of 4 to prime: o.cold (no prime recorded)' &&
    ok "a prime whose run CRASHED (the engine's OOM line): NOT PRIMED, exit 1, the call's LAST line names the row and its exit, no stamp - the next call primes it again" ||
    no "a crashed prime: '$out' rc $rc"
sed -i '/^o\.cold/d' "$CR"
# A PRIME THAT ENDED WITH A RAY BUILD IN FLIGHT IS NEVER STAMPED (REDS-C3, URGENT #255: engine.build_sets_live's prime ended red
# with six reflection creates in flight, the engine's join-free exit detached them, nothing was stored, and it was stamped
# PRIMED): a fake row that prints its own red and the engine's abandon line
printf '#!/bin/sh\necho "FAIL: its own law"\necho "rayquery: the process end ABANDONED 6 ray pipelines still in flight - their compiles are not stored"\nexit 3\n' > "$T/abandonfx"; chmod +x "$T/abandonfx"
printf 'a.cold\t%s\t\t%s\n' "$T/cwd" "$T/abandonfx" >> "$CR"
out=$(DISPLAY=:99 JAH_GPU_LOCK_HELD=1 "$W" "$CB" --tests-dir "$B/tests" "${C[@]}" --only cold-on); rc=$?
[ $rc = 1 ] && echo "$out" | grep -q '^warm_cold_rows: a.cold: NOT PRIMED - its builds ABANDONED (exit 3, 6 ray pipelines in flight at its end)' &&
    [ "$(echo "$out" | tail -1 | grep -c 'the cold-on boot FAILED after [0-9]* s - A PRIME FAILED, NOT STAMPED: a.cold (its builds ABANDONED: exit 3, 6 ray pipelines in flight at its end)')" = 1 ] && [ ! -e "$CS/a.cold.driver-key" ] &&
    ok "a prime that ended with ray builds in flight (the engine's abandon line, its own red beside it): NOT PRIMED, exit 1, the call's LAST line names the row, no stamp" ||
    no "an abandoned prime: '$out' rc $rc"
sed -i '/^a\.cold/d' "$CR"
# A FAILED PRIME NEVER STAMPS (TEST-COST-1 E1; app.window_answers and engine.build_sets_live were stamped PRIMED red at every new
# key, landings 117 / 122 / 123): a fake row red on its cold cache AND on the cache its first run made - NOT PRIMED, exit 1, the
# call's LAST line names it, no stamp, no entry published; both runs ran (red before: one run, PRIMED and stamped on the red)
printf '#!/bin/sh\n%s\necho run >> "%s/red-runs"\necho "FAIL: its own law, warm or cold"\nexit 3\n' "$DCW" "$T" > "$T/redfx"; chmod +x "$T/redfx"
printf 'r.cold\t%s\t\t%s\t%s\n' "$T/cwd" "$(dcl r.cold)" "$T/redfx" >> "$CR"
out=$(DISPLAY=:99 JAH_GPU_LOCK_HELD=1 "$W" "$CB" --tests-dir "$B/tests" "${C[@]}" --only cold-on); rc=$?
[ $rc = 1 ] && echo "$out" | grep -q '^warm_cold_rows: r.cold: NOT PRIMED - its run ended RED (exit 3, on the cache it made) after [0-9]* s: FAIL: its own law, warm or cold - its cold run exit 3: FAIL: its own law, warm or cold' &&
    [ "$(echo "$out" | tail -1 | grep -c 'the cold-on boot FAILED after [0-9]* s - A PRIME FAILED, NOT STAMPED: r.cold (its run ended RED: exit 3, on the cache it made)')" = 1 ] &&
    [ ! -e "$CS/r.cold.driver-key" ] && [ "$(grep -c . "$T/red-runs" 2>/dev/null)" = 2 ] &&
    ok "a prime red on its cold cache and again on the cache it made: NOT PRIMED, exit 1, the call's LAST line names the row, no stamp (E1)" ||
    no "a red prime: '$out' rc $rc runs $(grep -c . "$T/red-runs" 2>/dev/null)"
sed -i '/^r\.cold/d' "$CR"
# A STALE STARTUP SEED IS RE-MADE BY THE WARM-UP (SHIP-CUT-2 0d): a seed row primed at the key whose own --seed-check says stale
# (a new Studio build) runs again; it is PRIMED only when its --seed-check says fresh after the run
# (the fake seeds only under the warm-up's JAH_COLD_PRIME=1, as the real seed row does since SHIP-CUT-2 0d: every PRIMED below is
# the runner passing it; a stale seed met outside the warm-up fails at once)
printf '#!/bin/sh\ncase "$1" in --seed-check) [ -f fresh ] && exit 0; exit 3 ;; --seed) [ -f fresh ] && exit 0; [ "$JAH_COLD_PRIME" = 1 ] || { echo "FAIL: stale, the warm-up makes it"; exit 1; }; [ -n "$SEED_FAILS" ] || { touch fresh; mkdir -p seed-x; echo k > seed-x/tree-key.txt; }; echo PASS; exit 0 ;; esac\nexit 64\n' > "$T/seedfx"
chmod +x "$T/seedfx"; mkdir -p "$S"
printf 's.seed\t%s\t\t%s\t--seed\n' "$S" "$T/seedfx" >> "$CR"
out=$(DISPLAY=:99 JAH_GPU_LOCK_HELD=1 SEED_FAILS=1 "$W" "$CB" --tests-dir "$B/tests" "${C[@]}" --only cold-on); rc=$?
[ $rc = 1 ] && echo "$out" | grep -q '^warm_cold_rows: s.seed: NOT PRIMED - the seed is not fresh after its run' && [ ! -e "$CS/s.seed.driver-key" ] &&
    ok "a seed row whose run left its seed stale: NOT PRIMED, no stamp, exit 1" || no "a seed left stale: '$out' rc $rc"
out=$(DISPLAY=:99 JAH_GPU_LOCK_HELD=1 "$W" "$CB" --tests-dir "$B/tests" "${C[@]}" --only cold-on); rc=$?
[ $rc = 0 ] && echo "$out" | grep -q '^warm_cold_rows: s.seed: PRIMED' && [ -e "$CS/s.seed.driver-key" ] && [ -f "$S/fresh" ] &&
    ok "...its run made it fresh: PRIMED and stamped" || no "a seed made: '$out' rc $rc"
rm -f "$S/fresh"
out=$("$W" "$CB" --check --tests-dir "$B/tests" "${C[@]}" --only cold-on); rc=$?
[ $rc = 3 ] && echo "$out" | grep -q '1 of 4 to prime: s.seed (its startup seed is stale (a new Studio build))' &&
    ok "a seed row stamped at the key whose --seed-check says stale (a new Studio build): cold-on cold for it alone, exit 3" ||
    no "a stale seed: '$out' rc $rc"
out=$(DISPLAY=:99 JAH_GPU_LOCK_HELD=1 "$W" "$CB" --tests-dir "$B/tests" "${C[@]}" --only cold-on); rc=$?
[ $rc = 0 ] && [ -f "$S/fresh" ] && echo "$out" | grep -q 'warm_cold_rows: s.seed: PRIMED' && ! echo "$out" | grep -q 'warm_cold_rows: [xyz].cold: PRIMED' &&
    ok "...and the warm-up re-makes it before any row (the other rows not run again)" || no "the stale seed re-made: '$out' rc $rc"
rm -f "$S/fresh"; out=$(cd "$S" && "$T/seedfx" --seed); rc=$?
[ $rc = 1 ] && [ ! -f "$S/fresh" ] && ok "a stale seed met OUTSIDE the warm-up (no JAH_COLD_PRIME) fails at once, nothing seeded (the row never re-seeds under its cap)" ||
    no "the seed outside the warm-up: '$out' rc $rc"
# A ROW THAT REQUIRES A FIXTURE GETS ITS SETUP FIRST (REDS-C5; lane A's find: shadercache.corrupt_layer.ceiling, primed alone,
# copied a cache its .cold had never made and exited 1): the toy build's own ctest inventory (a CTestTestfile.cmake: f.setup
# FIXTURES_SETUP Fz, f.part FIXTURES_REQUIRED Fz), the cold row f.part whose fake reds when the setup's product is missing.
# F1 the setup runs first, inside the row's hold, by ctest (its order: setup, then part), the row PRIMED; F2 a setup that
# fails leaves the row NOT PRIMED, the call exit 1, its last line naming the row and the setup. (red when the runner runs the
# row alone: F1's order "part", its own red printed)
cat > "$CB/CTestTestfile.cmake" <<CT
add_test([=[f.setup]=] "/bin/sh" "-c" "[ ! -e $T/fx-fail ] || exit 1; echo setup >> $T/fx-order; mkdir -p $T/fxs; echo made > $T/fxs/made")
set_tests_properties([=[f.setup]=] PROPERTIES FIXTURES_SETUP "Fz")
add_test([=[f.part]=] "/bin/true")
set_tests_properties([=[f.part]=] PROPERTIES FIXTURES_REQUIRED "Fz")
CT
printf '#!/bin/sh\n%s\necho part >> "%s/fx-order"\n[ -f "%s/fxs/made" ] || { echo "FAIL: its setup never ran"; exit 3; }\nexit 0\n' "$DCW" "$T" "$T" > "$T/partfx"
chmod +x "$T/partfx"; CR2="$T/cold-rows-fx"
printf 'f.part\t%s\t\t%s\t%s\n' "$T/cwd" "$(dcl f.part)" "$T/partfx" > "$CR2"
rm -rf "$T/fx-order" "$T/fxs"; out=$(DISPLAY=:99 JAH_GPU_LOCK_HELD=1 "$W" "$CB" --tests-dir "$B/tests" --app "$T/fake-app" --lab "$T/fake-app" --cold-rows "$CR2" --only cold-on); rc=$?
[ $rc = 0 ] && [ "$(tr '\n' ' ' < "$T/fx-order" 2>/dev/null)" = "setup part " ] && echo "$out" | grep -q '^warm_cold_rows: f.part: PRIMED - its run [0-9]* s (exit 0;' &&
    ok "F1: a cold row that requires a fixture gets its setup first (ctest's own inventory, in the row's hold): setup then part, PRIMED" ||
    no "F1 the setup first: rc $rc order [$(tr '\n' ' ' < "$T/fx-order" 2>/dev/null)] '$(echo "$out" | grep '^warm_cold_rows' | tail -1)'"
rm -rf "$T/fx-order" "$T/fxs" "$CS/f.part.driver-key"; : > "$T/fx-fail"
out=$(DISPLAY=:99 JAH_GPU_LOCK_HELD=1 "$W" "$CB" --tests-dir "$B/tests" --app "$T/fake-app" --lab "$T/fake-app" --cold-rows "$CR2" --only cold-on); rc=$?
rm -f "$T/fx-fail"
[ $rc = 1 ] && echo "$out" | grep -q "^warm_cold_rows: f.part: NOT PRIMED - its fixture's setup FAILED (f.setup, ctest exit 8)" &&
    [ "$(echo "$out" | tail -1 | grep -c "A PRIME FAILED, NOT STAMPED: f.part (its fixture's setup FAILED: f.setup, ctest exit 8)")" = 1 ] &&
    [ ! -e "$CS/f.part.driver-key" ] && [ ! -e "$T/fx-order" ] &&
    ok "F2: a setup that fails leaves its row NOT PRIMED - not run, no stamp, the call exit 1 naming the row and the setup" ||
    no "F2 a failed setup: rc $rc order [$(cat "$T/fx-order" 2>/dev/null)] '$(echo "$out" | tail -2)'"
# F3 A SETUP THAT IS ITSELF A COLD ROW IS PRIMED BEFORE ITS DEPENDENTS, at a fresh key (the lead's ruling): a.part (requires Fq)
# sorts before z.setup (its setup, itself a cold row); z.setup's ctest run fails until its own prime has warmed it (the
# marker its prime writes, as a cold driver cache). The call primes z.setup first, then a.part (its setup now warm): both
# PRIMED, exit 0. (red in file order: a.part's setup runs cold - NOT PRIMED, the call exit 1, at every new key)
cat >> "$CB/CTestTestfile.cmake" <<CT
add_test([=[z.setup]=] "/bin/sh" "-c" "[ -f $T/zwarm ] || exit 1; echo made > $T/zmade")
set_tests_properties([=[z.setup]=] PROPERTIES FIXTURES_SETUP "Fq")
add_test([=[a.part]=] "/bin/true")
set_tests_properties([=[a.part]=] PROPERTIES FIXTURES_REQUIRED "Fq")
CT
printf '#!/bin/sh\n%s\necho z >> "%s/zorder"; : > "%s/zwarm"; echo made > "%s/zmade"\nexit 0\n' "$DCW" "$T" "$T" "$T" > "$T/zfx"
printf '#!/bin/sh\n%s\necho a >> "%s/zorder"\n[ -f "%s/zmade" ] || { echo "FAIL: its setup never ran"; exit 3; }\nexit 0\n' "$DCW" "$T" "$T" > "$T/afx"
chmod +x "$T/zfx" "$T/afx"; CR3="$T/cold-rows-order"
printf 'a.part\t%s\t\t%s\t%s\nz.setup\t%s\t\t%s\t%s\n' "$T/cwd" "$(dcl a.part)" "$T/afx" "$T/cwd" "$(dcl z.setup)" "$T/zfx" > "$CR3"
rm -f "$T/zwarm" "$T/zmade" "$T/zorder"
out=$(DISPLAY=:99 JAH_GPU_LOCK_HELD=1 "$W" "$CB" --tests-dir "$B/tests" --app "$T/fake-app" --lab "$T/fake-app" --cold-rows "$CR3" --only cold-on); rc=$?
[ $rc = 0 ] && [ "$(tr '\n' ' ' < "$T/zorder" 2>/dev/null)" = "z a " ] && [ -e "$CS/a.part.driver-key" ] && [ -e "$CS/z.setup.driver-key" ] &&
    echo "$out" | grep -q '^warm_cold_rows: a.part: its fixture.s setup passed earlier in this call (z.setup) - run directly' &&
    ok "F3: at a fresh key a setup that is itself a cold row is primed before its dependent (order z, a), both PRIMED, exit 0" ||
    no "F3 the prime's order: rc $rc order [$(tr '\n' ' ' < "$T/zorder" 2>/dev/null)] '$(echo "$out" | grep -E '^warm_cold_rows|FAILED' | tr '\n' '|' | cut -c1-300)'"
# F4 A SETUP RUNS ONCE A CALL (the re-read's ruling): two rows require Fm, its setup m.setup (no cold row) appends m to the
# order: m b1 b2 - the second dependent runs directly, said; and F3's z (a cold row) primed green made a.part run directly
# too (its ctest setup, which would fail without z's warmth, never ran). (red without the memory: m b1 m b2)
cat >> "$CB/CTestTestfile.cmake" <<CT
add_test([=[m.setup]=] "/bin/sh" "-c" "echo m >> $T/morder; echo made > $T/mmade")
set_tests_properties([=[m.setup]=] PROPERTIES FIXTURES_SETUP "Fm")
add_test([=[b1.part]=] "/bin/true")
set_tests_properties([=[b1.part]=] PROPERTIES FIXTURES_REQUIRED "Fm")
add_test([=[b2.part]=] "/bin/true")
set_tests_properties([=[b2.part]=] PROPERTIES FIXTURES_REQUIRED "Fm")
CT
printf '#!/bin/sh\n%s\nbasename "$PWD" >> "%s/morder"\n[ -f "%s/mmade" ] || { echo "FAIL: its setup never ran"; exit 3; }\nexit 0\n' "$DCW" "$T" "$T" > "$T/bfx"
chmod +x "$T/bfx"; mkdir -p "$T/b1" "$T/b2"; CR4="$T/cold-rows-once"
printf 'b1.part\t%s\t\t%s\t%s\nb2.part\t%s\t\t%s\t%s\n' "$T/b1" "$(dcl b1.part)" "$T/bfx" "$T/b2" "$(dcl b2.part)" "$T/bfx" > "$CR4"
rm -f "$T/morder" "$T/mmade"
out=$(DISPLAY=:99 JAH_GPU_LOCK_HELD=1 "$W" "$CB" --tests-dir "$B/tests" --app "$T/fake-app" --lab "$T/fake-app" --cold-rows "$CR4" --only cold-on); rc=$?
[ $rc = 0 ] && [ "$(tr '\n' ' ' < "$T/morder" 2>/dev/null)" = "m b1 b2 " ] &&
    echo "$out" | grep -q '^warm_cold_rows: b2.part: its fixture.s setup passed earlier in this call (m.setup) - run directly' &&
    ok "F4: a setup runs once a call - m b1 b2, the second dependent run directly (said)" ||
    no "F4 once a call: rc $rc order [$(tr '\n' ' ' < "$T/morder" 2>/dev/null)] '$(echo "$out" | grep '^warm_cold_rows' | tr '\n' '|' | cut -c1-300)'"
# F5 THE INVENTORY FAILS CLOSED (the lead's ruling): a ctest that errors (a fake one first on PATH, exit 2) - the call FAILS,
# nothing primed, the reason said; never a prime without its setups (red when cold_setups.py read an error as "no test")
mkdir -p "$T/badct"; printf '#!/bin/sh\necho "ctest: broken" >&2\nexit 2\n' > "$T/badct/ctest"; chmod +x "$T/badct/ctest"
rm -f "$T/morder" "$T/mmade" "$CS/b1.part.driver-key" "$CS/b2.part.driver-key"
out=$(PATH="$T/badct:$PATH" DISPLAY=:99 JAH_GPU_LOCK_HELD=1 "$W" "$CB" --tests-dir "$B/tests" --app "$T/fake-app" --lab "$T/fake-app" --cold-rows "$CR4" --only cold-on); rc=$?
[ $rc = 1 ] && [ ! -e "$T/morder" ] && echo "$out" | grep -q "^warm_cold_rows: NOTHING PRIMED - the rows' fixture setups cannot be read: cold_setups: ctest's inventory of .* cannot be read (ctest exit 2" &&
    ok "F5: a ctest inventory that errors fails the call (exit 1), nothing primed, the reason said" ||
    no "F5 fail closed: rc $rc order [$(cat "$T/morder" 2>/dev/null)] '$(echo "$out" | grep -E '^warm_cold_rows|FAILED' | head -3 | tr '\n' '|')'"
fi
if want coldcall; then
# THE CALL's OWN CASES (tooling.warm_cold_calls) start from every listed cold row primed - alone, its three rows listed first
[ "$PART" = coldcall ] && printf 'y.cold\t%s\t\t%s\t%s\nz.cold\t%s\t\t%s\t%s\n' "$T/y" "$(dcl y.cold)" "$T/seqfx" "$T/z" "$(dcl z.cold)" "$T/seqfx" >> "$CR"
DISPLAY=:99 JAH_GPU_LOCK_HELD=1 "$W" "$CB" --tests-dir "$B/tests" "${C[@]}" --only cold-on > /dev/null 2>&1
# EACH ROW ITS OWN HOLD: the card held past a row's wait - that row NOT RUN, exit 75, nothing stamped, the next call primes it
rm -f "$CS/z.cold.driver-key"
exec 8>"$T/gpu.lock"; flock 8
out=$(env -u JAH_GPU_LOCK_HELD JAH_COLD_MIN_LEFT=5 DISPLAY=:99 JAH_GPU_LOCK="$T/gpu.lock" "$W" "$CB" --tests-dir "$B/tests" "${C[@]}" --only cold-on --budget 22); rc=$?   # (the least budget whose row still starts: its card wait ~2 s, the law the same)
exec 8>&-
[ $rc = 75 ] && echo "$out" | grep -q '^warm_cold_rows: z.cold: NOT RUN - the card stayed held' && [ ! -e "$CS/z.cold.driver-key" ] &&
    echo "$out" | grep -q 'call again: --only cold-on$' &&
    ok "the card held past the row's own wait: that row NOT RUN, exit 75 (call again), not stamped" || no "a held row: '$out' rc $rc"
# THE CALL's END (the bound): an exe still running at the call's deadline is killed and named - exit 75 (the next call primes it)
printf '#!/bin/sh\nsleep 30\n' > "$T/slowfx"; chmod +x "$T/slowfx"
printf 'z.slow\t%s\t\t%s\n' "$T/cwd" "$T/slowfx" > "$T/slow-rows"
t0=$(date +%s)
out=$(JAH_GPU_LOCK_HELD=1 JAH_COLD_MIN_LEFT=0 bash "$SRC/tests/support/warm_cold_rows.sh" "$T/slow-rows" $(( $(date +%s) + 1 )) "$T/slow-logs"); rc=$?
[ $rc = 75 ] && echo "$out" | grep -q 'z.slow: NOT PRIMED - killed at the call.s end' && [ $(( $(date +%s) - t0 )) -lt 15 ] &&
    ok "an exe past the call's end (its deadline) is killed and named - NOT PRIMED, exit 75" || no "the bound: '$out' rc $rc"
# EACH CALL's LOGS KEPT (SHIP-CUT-2 0c): two calls that boot leave two log directories, each with its rows' logs
rm -f "$CS/x.cold.driver-key"; out1=$(DISPLAY=:99 JAH_GPU_LOCK_HELD=1 "$W" "$CB" --tests-dir "$B/tests" "${C[@]}" --only cold-on)
rm -f "$CS/x.cold.driver-key"; out2=$(DISPLAY=:99 JAH_GPU_LOCK_HELD=1 "$W" "$CB" --tests-dir "$B/tests" "${C[@]}" --only cold-on)
l1=$(echo "$out1" | sed -n "s/^warm-app-cache: this call's logs: //p"); l2=$(echo "$out2" | sed -n "s/^warm-app-cache: this call's logs: //p")
[ -n "$l1" ] && [ -n "$l2" ] && [ "$l1" != "$l2" ] && [ -f "$l1/cold-on/x.cold.log" ] && [ -f "$l2/cold-on/x.cold.log" ] && [ -f "$l1/cold-on.log" ] &&
    ok "two calls leave two sets of logs (each call's directory, its rows' logs in it)" || no "two calls' logs: [$l1] [$l2]"
# NO PRICE TABLE IS NO PRICES (TEST-COST-1 call 6; FINAL-READ-7eec55d77's BACK): JAH_ROW_PRICES unset - the expected-seconds line
# reads NOTHING, never the call's stdin (awk skips an empty file argument and reads stdin: a fed price, or a hang on a held one)
rm -f "$CS/x.cold.driver-key"
out=$(printf 'x.cold 12.6\n' | env -u JAH_ROW_PRICES DISPLAY=:99 JAH_GPU_LOCK_HELD=1 "$W" "$CB" --tests-dir "$B/tests" "${C[@]}" --only cold-on)
echo "$out" | grep -q "^warm-app-cache: booting .* (cold-on): 1 of [0-9]* row(s) on :99, .*, expected ~0 s by the rows' prices (no price table; unpriced: x.cold): x.cold$" &&
    ok "no price table: cold-on's line says no price table, x.cold unpriced - a price on stdin is never read (call 6)" ||
    no "no price table (call 6): $(echo "$out" | grep 'booting' | head -1)"
fi
if want keys; then
# A COLD STAMP CARRIES NO TREE PATH (CODING_RULES §6; TEST-STREAMLINE-1, measured before the fix: ship-cut-2 and photon-2 at
# one key held 6 of 6 cold stamps apart in lines 2 and 3): two toy trees at two paths, the same content, each primes the same
# cold row (its line spelled with its own tree) - their stamps are EQUAL; a media file's TIME moved reads warm, its CONTENT
# moved reads "the staged media rebuilt since"
toy_tree "$T/tA"; toy_tree "$T/tB"; touch -d '2001-01-01' "$T/tB/build/bin/media/x/c.png"
for t in tA tB; do
    DISPLAY=:99 JAH_GPU_LOCK_HELD=1 "$W" "$T/$t/build" --app "$T/fake-app" --lab "$T/fake-app" --cold-rows "$T/$t/build/tests/rows.txt" \
        --only cold-on > "$T/$t.out" 2>&1
done
sa=$(sed -n 2,3p "$T/tA/build/tests/.cold-rows/p.cold.driver-key" 2>/dev/null); sb=$(sed -n 2,3p "$T/tB/build/tests/.cold-rows/p.cold.driver-key" 2>/dev/null)
[ -n "$sa" ] && [ "$sa" = "$sb" ] && ok "two trees at two paths, one content: their cold stamps equal (the row's line with <build>, the media by content, a file's time apart)" ||
    no "path-free stamps: [$sa] vs [$sb] ($(tail -3 "$T/tA.out"))"
out=$("$W" "$T/tB/build" --check --app "$T/fake-app" --lab "$T/fake-app" --cold-rows "$T/tB/build/tests/rows.txt" --only cold-on); rc=$?
[ $rc = 0 ] && ok "...and a staged file touched (its time alone): cold-on warm" || no "a touched media file: '$out' rc $rc"
# THE OTHER SPELLING (the stage-1 audit's finding 11): the same tree called through a symlink (~/Developer -> /mnt/work/Developer
# on this box) reads its stamps warm - its lines' spelling stripped whichever way it was called (red on the base: stale)
ln -s "$T/tB" "$T/tB-link"
out=$("$W" "$T/tB-link/build" --check --app "$T/fake-app" --lab "$T/fake-app" --cold-rows "$T/tB/build/tests/rows.txt" --only cold-on); rc=$?
[ $rc = 0 ] && ok "...and called through another spelling of its path (a symlink): cold-on still warm" || no "another spelling: '$out' rc $rc"
printf 'y' > "$T/tB/build/bin/media/x/c.png"
out=$("$W" "$T/tB/build" --check --app "$T/fake-app" --lab "$T/fake-app" --cold-rows "$T/tB/build/tests/rows.txt" --only cold-on); rc=$?
[ $rc = 3 ] && echo "$out" | grep -q 'p.cold (the cold key moved (primed at [0-9a-f]* - moved: media))' && ok "...a staged file's content moved: cold-on cold, the row named (the identity's media term)" ||
    no "a media content change: '$out' rc $rc"
# --cold-of NARROWS cold-on TO THE COLD ROWS A CALL RUNS (REDS-C2: rig.sh run asked cold-on for one row and primed all 37, ~4 min
# of card): the cold p.cold unnamed - cold-on warm; named beside a row that is no cold row - cold, "1 of 1", p.cold; no list left
out=$("$W" "$T/tB/build" --check --app "$T/fake-app" --lab "$T/fake-app" --cold-rows "$T/tB/build/tests/rows.txt" --only cold-on \
      --cold-of other.row); rc=$?
[ $rc = 0 ] && ok "--cold-of a row that is no cold row: cold-on warm though p.cold is cold" || no "--cold-of other.row: '$out' rc $rc"
out=$("$W" "$T/tB/build" --check --app "$T/fake-app" --lab "$T/fake-app" --cold-rows "$T/tB/build/tests/rows.txt" --only cold-on \
      --cold-of other.row,p.cold); rc=$?
[ $rc = 3 ] && echo "$out" | grep -q '1 of 1 to prime: p.cold (' && [ -z "$(ls -A "$T/tB/build/tests" | grep -F .cold-rows-of)" ] &&
    ok "...--cold-of naming it: cold-on cold for p.cold alone (1 of 1), its narrowed list removed" || no "--cold-of p.cold: '$out' rc $rc"
# THE KEY IS THE ENGINE's PRINT (WARM-SHARE-1 S2; ruling 9: the rig's own hash went), AND SO IS THE COLD KEY with the fork's Hlms
# implementation (S3): on a toy tree warmed by hand at its key - a line of the print moved (the engine's build id; the staged
# media, which the print digests): the KEY moves, every -off/-on boot cold, and the cold rows re-prime naming the line; a byte
# of a ray-tier SPIR-V header or the build-id header (read by no key now: the print says them) moves nothing; the fork commit
# (compile_commands.json) moves neither. (red on S2's script: the cold rows warm at a moved print, cold at a header byte)
toy_tree "$T/tK"; KB="$T/tK/build"; KT="$KB/tests"; mkdir -p "$KB/engine/generated/rayquery"; printf 'spv1' > "$KB/engine/generated/rayquery/rq_x_spv.h"
printf '[{"command": "c++ -DJAHSHAKA_OGRE_FORK_COMMIT=%s -c x.cpp"}]\n' 1111111111111111111111111111111111111111 > "$KB/compile_commands.json"
kk=$("$W" "$KB" --key); ck=$("$W" "$KB" --cold-key)
KX=(--app "$T/app" --lab "$T/lab" --cold-rows "$KB/tests/rows.txt" --tests-dir "$KT")
toy_cache "$KT/.shadercache" 1 2; toy_cache "$KT/.shadercache-engine" 1 2
printf '%s\n%s\n%s\n' "$kk" "k1 k2 " "sets none" > "$KT/.shadercache.warm-key"; printf '%s\n%s\n' "$kk" "k1 k2 " > "$KT/.shadercache-engine.warm-key"
used_by_hand "$KT/.shadercache.warm-key"; used_by_hand "$KT/.shadercache-engine.warm-key"
printf '%s\n%s\n' "$kk" app > "$KT/.shadercache.driver-key"; printf '%s\n%s\n' "$kk" lab > "$KT/.shadercache-engine.driver-key"
DISPLAY=:99 JAH_GPU_LOCK_HELD=1 "$W" "$KB" "${KX[@]}" --only cold-on > /dev/null 2>&1
# WHY A CALL BOOTS, KEPT (TE-WARM-WHY (A)): the cold-on call's own log dir holds why.txt - its "cold at <key>: <why>" line and the
# key's inputs, one line a term (red before (A): no why.txt)
wy=$(ls -1t "$KT"/warm-logs/*/why.txt 2> /dev/null | head -1)
[ -n "$wy" ] && grep -q "^cold at $kk: the cold rows' own caches (cold-on): 1 of 1 to prime: p.cold (no prime recorded)" "$wy" &&
    grep -q '^inputs:$' "$wy" && grep -q '^layer\.hlms [0-9a-f]' "$wy" && grep -q '^pass-sources [0-9a-f]' "$wy" && grep -q '^media [0-9a-f]' "$wy" &&
    grep -q '^gpu ' "$wy" && ok "A2: a booting call keeps why.txt in its log dir - the cold-at line and the key's inputs (the print's lines), a term a line" ||
    no "A2 why.txt: [${wy:-none}] $(tr '\n' '|' < "${wy:-/dev/null}" | cut -c1-300)"
out=$("$W" "$KB" --check "${KX[@]}"); rc=$?
[ $rc = 0 ] && [ "$out" = "warm at $kk" ] && ok "the toy tree warm at its printed key $kk (every boot)" || no "the toy tree warm: '$out' rc $rc"
# K1 THE KEY IS WHAT THE SHADERS ARE MADE OF (TEST-COST-1 stage A): an ENGINE edit that touches no shader input moves the print's
# engine build id and every term that holds it (engine, engine-identity, pass-code) - the KEY stays EQUAL (every
# -off/-on boot warm), the COLD key moves (call 11: its rows re-prime, naming the terms). (red on the old key: every boot cold)
cp "$KB/identity.txt" "$T/ident.bak"
sed -i 's/^engine \([0-9a-f]\)/engine f\1/; s/^engine-identity engine=\([0-9a-f]\)/engine-identity engine=f\1/' "$KB/identity.txt"
cp "$KB/generated/jah_startup_pass_id.h" "$T/pid.bak"; pass_moves "$KB" f CODE
o=$("$W" "$KB" --check "${KX[@]}"); r=$?
[ $r = 3 ] && [ "$("$W" "$KB" --key)" = "$kk" ] && [ "$("$W" "$KB" --cold-key)" != "$ck" ] && ! echo "$o" | grep -q '(app-off)\|(app-on)\|(engine-off)\|(engine-on)' &&
    echo "$o" | grep -q "(cold-on): 1 of 1 to prime: p.cold (the cold key moved (primed at $ck - moved: engine, engine-identity, pass-code))" &&
    ok "K1: the engine's build id moved alone (engine, engine-identity, pass-code): the KEY equal - every -off/-on boot warm; the cold key moves, the cold row re-primes naming the terms" ||
    no "K1 the engine id alone: '$o' rc $r"
cp "$T/ident.bak" "$KB/identity.txt"; cp "$T/pid.bak" "$KB/generated/jah_startup_pass_id.h"
# K2 EACH NAMED TERM MOVES BOTH KEYS: a layer key, the ray SPIR-V, the pass's own sources (the media: the nonce below)
# (the term is named on the cold-on line: its stamp carries its inputs; this toy's -off stamps are hand-written with none)
for term in layer.hlms ray-spirv pass-sources; do
    if [ $term = pass-sources ]; then pass_moves "$KB" f; else sed -i "s/^$term \([0-9a-f]\)/$term f\1/" "$KB/identity.txt"; fi
    o=$("$W" "$KB" --check "${KX[@]}"); r=$?
    [ $r = 3 ] && [ "$("$W" "$KB" --key)" != "$kk" ] && [ "$("$W" "$KB" --cold-key)" != "$ck" ] && echo "$o" | grep -q "(app-off): the key moved (warmed at $kk" &&
        echo "$o" | grep -q "(cold-on): 1 of 1 to prime: p.cold (the cold key moved (primed at $ck - moved: $term))" &&
        ok "K2: the named term $term moved: both keys move, every boot cold, the cold row re-primes naming it" || no "K2 $term: '$o' rc $r"
    cp "$T/ident.bak" "$KB/identity.txt"; cp "$T/pid.bak" "$KB/generated/jah_startup_pass_id.h"
done
# K3 A NAMED TERM THE BUILD LACKS GIVES NO KEY (exit 2, naming it): an older build's print, its ray-spirv line gone; the startup
# pass's generated header without its sources id (4B.6: the pass's ids are read there, not from the app)
sed -i '/^ray-spirv /d' "$KB/identity.txt"
e0=$("$W" "$KB" --key 2>&1 >/dev/null); r0=$?
cp "$T/ident.bak" "$KB/identity.txt"
[ $r0 = 2 ] && echo "$e0" | grep -q 'no `ray-spirv` line' && ok "K3: a print without a named line (ray-spirv): no key, exit 2 naming it" ||
    no "K3 the missing line: rc $r0 '$e0'"
sed -i '/ JAH_STARTUP_PASS_SOURCES_ID /d' "$KB/generated/jah_startup_pass_id.h"
e=$("$W" "$KB" --key 2>&1 >/dev/null); r=$?
cp "$T/pid.bak" "$KB/generated/jah_startup_pass_id.h"
[ $r = 2 ] && echo "$e" | grep -q 'no startup pass ids (pass-code, pass-sources) in ' && [ "$("$W" "$KB" --key)" = "$kk" ] &&
    ok "K3: the generated header without the pass's sources id: no key, exit 2 naming the header" || no "K3 the missing id: rc $r '$e'"
cp "$KB/bin/media/Hlms/a.any" "$T/nonce.bak"; printf '// nonce' >> "$KB/bin/media/Hlms/a.any"
o=$("$W" "$KB" --check "${KX[@]}"); r=$?
[ $r = 3 ] && [ "$("$W" "$KB" --key)" != "$kk" ] && echo "$o" | grep -q '(app-on): the key moved' &&
    echo "$o" | grep -q "(cold-on): 1 of 1 to prime: p.cold (the cold key moved (primed at $ck - moved: media))" &&
    ok "a NONCE in the staged Hlms media: the printed media digest and so the KEY move, every boot cold, the prime's stamp names its term (media)" ||
    no "the nonce in the staged media: '$o' rc $r"
cp "$T/nonce.bak" "$KB/bin/media/Hlms/a.any"
# C1 THE FORK COMMIT IS IN NO KEY (TE-WARM-WHY (C); WARM-SHARE-1 ruling 9), NOR ANY GENERATED HEADER (S3: the print says them): a
# fork-only move (the commit), a ray-tier SPIR-V header's byte and the build-id header's code id leave every boot WARM and both
# keys equal. (red on S2's script: the cold rows re-primed at the header bytes)
cp "$KB/compile_commands.json" "$T/cc.bak"; sed -i 's/=1111111111111111111111111111111111111111/=2222222222222222222222222222222222222222/' "$KB/compile_commands.json"
cp "$KB/engine/generated/rayquery/rq_x_spv.h" "$T/spv.bak"; printf '1' >> "$KB/engine/generated/rayquery/rq_x_spv.h"
cp "$KB/engine/generated/jahshaka_engine_build_id.h" "$T/id.bak"
sed -i 's/^#define JAHSHAKA_SHADER_CACHE_CODE_ID "\([0-9a-f]\)/#define JAHSHAKA_SHADER_CACHE_CODE_ID "e\1/' "$KB/engine/generated/jahshaka_engine_build_id.h"
o=$("$W" "$KB" --check "${KX[@]}"); r=$?
[ $r = 0 ] && [ "$o" = "warm at $kk" ] && [ "$("$W" "$KB" --cold-key)" = "$ck" ] &&
    ok "C1: a fork-only move (the commit), a ray SPIR-V header byte, the build-id header's code id: every boot warm, both keys equal - the print is the key" ||
    no "C1 the fork-only move: '$o' rc $r"
cp "$T/cc.bak" "$KB/compile_commands.json"; cp "$T/spv.bak" "$KB/engine/generated/rayquery/rq_x_spv.h"; cp "$T/id.bak" "$KB/engine/generated/jahshaka_engine_build_id.h"
mv "$KB/bin/jahlab" "$KB/bin/jahlab.gone"
e=$("$W" "$KB" --key 2>&1 >/dev/null); r=$?; e2=$("$W" "$KB" --cold-key 2>&1 >/dev/null); r2=$?; mv "$KB/bin/jahlab.gone" "$KB/bin/jahlab"
[ $r = 2 ] && [ $r2 = 2 ] && echo "$e" | grep -q 'no shader identity from' && echo "$e2" | grep -q 'no shader identity from' && [ "$("$W" "$KB" --key)" = "$kk" ] &&
    ok "a build whose jahlab prints no identity: no key and no cold key, exit 2 naming it - the key is the engine's, never re-derived" || no "no print: rc $r/$r2 '$e'"
# C4 THE FORK's Hlms IMPLEMENTATION IS A TERM OF THE COLD KEY (the lead's ruling 2026-11-23, from the final read: OgreHlmsPbs.cpp
# and OgreHlmsUnlit.cpp WRITE shader text - setProperty/setPiece - and are in no compile-path id): the toy build's fork is a toy
# tree (OGRE_NEXT_SOURCE) - an edit of a fork file OUTSIDE Components/Hlms (OgreMain) leaves the cold key equal; an edit of
# Components/Hlms/*/src and of */include moves it, a cold row naming the term (hlms-impl); a fork with no Components/Hlms gives
# no key (exit 2, failed closed). (red before: the src edit moved nothing, the missing tree gave a key)
FK="$T/fork4"; mkdir -p "$FK/OgreMain/src" "$FK/Components/Hlms/Pbs/src" "$FK/Components/Hlms/Pbs/include"
printf 'log 1' > "$FK/OgreMain/src/OgreLog.cpp"; printf 'pbs 1' > "$FK/Components/Hlms/Pbs/src/OgreHlmsPbs.cpp"
printf 'hdr 1' > "$FK/Components/Hlms/Pbs/include/OgreHlmsPbs.h"
cp "$KB/CMakeCache.txt" "$T/kcache.bak"; printf 'CMAKE_BUILD_TYPE:STRING=Debug\nOGRE_NEXT_SOURCE:PATH=%s\n' "$FK" > "$KB/CMakeCache.txt"
c40=$("$W" "$KB" --cold-key); k40=$("$W" "$KB" --key)
printf 'log 2' > "$FK/OgreMain/src/OgreLog.cpp"; c41=$("$W" "$KB" --cold-key)
printf 'pbs 2' > "$FK/Components/Hlms/Pbs/src/OgreHlmsPbs.cpp"; c42=$("$W" "$KB" --cold-key)
o=$("$W" "$KB" --check "${KX[@]}" --only cold-on)
printf 'hdr 2' > "$FK/Components/Hlms/Pbs/include/OgreHlmsPbs.h"; c43=$("$W" "$KB" --cold-key); k43=$("$W" "$KB" --key)
mv "$FK/Components" "$FK/Components.gone"; e=$("$W" "$KB" --cold-key 2>&1 >/dev/null); r=$?
mv "$FK/Components.gone" "$FK/Components"; cp "$T/kcache.bak" "$KB/CMakeCache.txt"
[ -n "$c40" ] && [ "$c41" = "$c40" ] && [ "$c42" != "$c41" ] && [ "$c43" != "$c42" ] && [ "$k43" = "$k40" ] &&
    echo "$o" | grep -q "moved: .*hlms-impl" && [ $r = 2 ] && echo "$e" | grep -q "no fork Hlms implementation" &&
    ok "C4: the fork's Hlms implementation is a cold-key term - an OgreMain edit leaves it equal, a Components/Hlms src or include edit moves it (named hlms-impl), the rig key unmoved by either; no Components/Hlms: exit 2" ||
    no "C4 the Hlms implementation term: keys [$c40 $c41 $c42 $c43] rig [$k40 $k43] '$(echo "$o" | head -1 | cut -c1-200)' missing rc $r '$e'"
# C5 THE CARD IS READ ONCE A CALL, AND A TOY FEEDS IT (TEST-COST-1 A's second fix round: every box_dir re-queried nvidia-smi - 90
# queries a tooling.warm_off_taken run, its price over a CPU row's 10 s at landing 123; CODING_RULES § 6): a counting nvidia-smi
# first on PATH - a --where call (the key's gpu line, then a box directory named by the card) with no fed card queries it ONCE
# and names the shim's card; with JAH_GPU_FAKE set it queries NOTHING and names the fed card. (red before: 2 queries, then 1)
mkdir -p "$T/smibin"; printf '#!/bin/sh\necho q >> %s/smi-calls\necho "Shim Card, 9.9, 0xCCCC"\n' "$T" > "$T/smibin/nvidia-smi"; chmod +x "$T/smibin/nvidia-smi"
nsmi() { { cat "$T/smi-calls" 2>/dev/null || true; } | grep -c q; }
rm -f "$T/smi-calls"; w1=$(env -u JAH_GPU_FAKE PATH="$T/smibin:$PATH" JAH_SHADER_CACHE_ROOT="$T/c5root" "$W" "$KB" --where app.display); n1=$(nsmi)
rm -f "$T/smi-calls"; w2=$(PATH="$T/smibin:$PATH" JAH_SHADER_CACHE_ROOT="$T/c5root" "$W" "$KB" --where app.display); n2=$(nsmi)
gs=$(printf 'gpu Shim Card, 9.9\n' | sha256sum | cut -c1-16); gt=$(printf 'gpu %s\n' "${JAH_GPU_FAKE%, *}" | sha256sum | cut -c1-16)
[ "$n1" = 1 ] && [ "$n2" = 0 ] && [ "${w1##*-}" = "$gs.display" ] && [ "${w2##*-}" = "$gt.display" ] &&
    ok "C5: the card read once a call (1 query for the key and a box directory), and a fed card (JAH_GPU_FAKE) read with no query - each names its own card" ||
    no "C5 the card's reads: queries $n1 then $n2 (want 1, 0) boxes [${w1##*/}] [${w2##*/}] want [*-$gs.display] [*-$gt.display]"
# C6 A FED CARD IS A TOY's INPUT, NEVER A REAL CALL's (TEST-COST-1 E1; FINAL-READ-b3d361954.md item 1): a warm-up that would
# write a tree with JAH_GPU_FAKE set and no other toy input is REFUSED (exit 2) - no card query, nothing written; the control:
# the same call saying it is a root toy (JAH_CACHE_ROOT_ALLOW_FAKES=1) is not refused and writes its tests dir. (red before:
# the refused call ran on and wrote the tree)
rm -f "$T/smi-calls"; mkdir -p "$T/c6"; cp -r "$KB" "$T/c6/b"; rm -rf "$T/c6/b/tests"
o6=$(PATH="$T/smibin:$PATH" JAH_SHADER_CACHE_ROOT="$T/c6root" "$W" "$T/c6/b" --only cold-on 2>&1); r6=$?; n6=$(nsmi)
[ -e "$T/c6/b/tests" ] || [ -e "$T/c6root" ]; t6=$?
c6=$(PATH="$T/smibin:$PATH" JAH_CACHE_ROOT_ALLOW_FAKES=1 JAH_SHADER_CACHE_ROOT="$T/c6root" "$W" "$T/c6/b" --only cold-on 2>&1)
[ $r6 = 2 ] && echo "$o6" | grep -q 'REFUSED (exit 2): JAH_GPU_FAKE is set' && [ "$n6" = 0 ] && [ $t6 = 1 ] &&
    ! echo "$c6" | grep -q 'JAH_GPU_FAKE is set' && [ -d "$T/c6/b/tests" ] &&
    ok "C6: a fed card on a warm-up that writes a tree with no toy input: REFUSED exit 2, no query, nothing written; the root toy's same call runs (the control)" ||
    no "C6 the fed card's refusal: rc $r6 queries $n6 '$(echo "$o6" | head -2)' tests dir or root written: $t6 (want 1, none); control '$(echo "$c6" | head -2)'"
fi
if want share || want seed; then   # (the share and seed parts' toy trees and helpers)
# THE COLD ROWS' PRIMES SHARED BY IDENTITY (WARM-SHARE-1 S3; the box's state, <root>/state): toy trees at the real printed identity
# under a scratch root, one cold row whose run writes its private driver cache (400 KB) and its startup seed beside its dir.
# H1 the first tree's prime is published (its stamp, its driver cache, its seed); H2 a second tree at the same identity, another
# path, primes 0 rows - no run, NO LOCK (the card held by another process all through), under 5 s - its state COPIED (never a
# link: the driver writes it in place), warm after; H3 a row whose digest differs primes alone (another entry); H4 a torn entry
# (its stamp cut short) is never taken - the tree primes, and its prime replaces it; H5 over the size cap the least recently
# used entry goes first; H6 the seeded library template is taken at its seed key. (red on S2's script: every tree primed itself)
SR2="$T/share-root"; mkdir -p "$SR2"
s_tree() {   # <dir> [<its command's last word>]: a toy build at the real identity, one cold row; its driver cache dc-<word>
    local b="$1/build" w=${2:-in.js}   # and its seed seed-<word> (a path's bytes are stored once a path, whatever row names it)
    mkdir -p "$b/bin/media/x" "$b/tests/row"
    printf 'CMAKE_BUILD_TYPE:STRING=Debug\n%s\n' "$OGRE_LINE" > "$b/CMakeCache.txt"; fake_print "$b"; printf 'x' > "$b/bin/media/x/c.png"
    printf '#!/bin/sh\nd=$(dirname "$0"); echo "$d" >> %s/share-ran\nmkdir -p "$__GL_SHADER_DISK_CACHE_PATH" "$d/seed-%s"; head -c 409600 /dev/zero > "$__GL_SHADER_DISK_CACHE_PATH/GLCache.bin"; echo k > "$d/seed-%s/tree-key.txt"\n' "$T" "$w" "$w" > "$b/tests/row/fx"
    chmod +x "$b/tests/row/fx"
    printf 'p.cold\t%s\t-JAH_X\tenv\t__GL_SHADER_DISK_CACHE_PATH=%s\t%s\t--in\t%s\n' "$b/tests/row" "$b/tests/row/dc-$w" "$b/tests/row/fx" "$w" > "$b/tests/rows.txt"
}
stored() { find "$SR2/state/cold-files" -path "*/files/$1" 2>/dev/null | head -1; }   # <build-relative file>: its stored copy
pentry() { local f; f=$(stored "$1"); echo "${f%%/files/*}"; }   # <build-relative file>: the path entry holding it
SH() { local b="$1/build"; shift; DISPLAY=:99 JAH_GPU_LOCK_HELD=1 JAH_CACHE_ROOT_ALLOW_FAKES=1 JAH_SHADER_CACHE_ROOT="$SR2" "$W" "$b" --app "$T/app" \
           --lab "$T/lab" --cold-rows "$b/tests/rows.txt" --only cold-on "$@"; }
entries() { ls -1 "$SR2/state/cold" 2>/dev/null | grep -c .; }
fi
if want share; then
s_tree "$T/hP"; rm -f "$T/share-ran"; out=$(SH "$T/hP"); rc=$?
e1=$(ls -1d "$SR2"/state/cold/*/ 2>/dev/null | head -1); e1=${e1%/}
[ $rc = 0 ] && [ "$(entries)" = 1 ] && [ -f "$(stored tests/row/dc-in.js/GLCache.bin)" ] && [ -f "$(stored tests/row/seed-in.js/tree-key.txt)" ] &&
    [ "$(cat "$e1/stamp")" = "$(cat "$T/hP/build/tests/.cold-rows/p.cold.driver-key")" ] && [ -f "$e1/stamp.inputs" ] &&
    printf 'tests/row/dc-in.js\ntests/row/seed-in.js\n' | cmp -s - "$e1/paths" &&
    ok "H1: a tree's PRIMED row is published to the box's state - its stamp and paths; its private driver cache and its startup seed stored by path" ||
    no "H1 publish: rc $rc entries $(entries) '$(echo "$out" | tail -2)'"
s_tree "$T/hC"; rm -f "$T/share-ran" "$T/gpuS.lock.holds"
( exec 8>"$T/gpuS.lock"; flock 8; : > "$T/gpuS.held"; sleep 8 ) & hp=$!
for _ in $(seq 50); do [ -e "$T/gpuS.held" ] && break; sleep 0.1; done
t0=$(date +%s%N)
out=$(env -u JAH_GPU_LOCK_HELD DISPLAY=:99 JAH_GPU_LOCK="$T/gpuS.lock" JAH_CACHE_ROOT_ALLOW_FAKES=1 JAH_SHADER_CACHE_ROOT="$SR2" "$W" "$T/hC/build" \
      --app "$T/app" --lab "$T/lab" --cold-rows "$T/hC/build/tests/rows.txt" --only cold-on --budget 20 2>&1); rc=$?
ms=$(( ($(date +%s%N) - t0) / 1000000 ))
kill -0 $hp 2>/dev/null; held=$?; kill $hp 2>/dev/null; wait $hp 2>/dev/null; rm -f "$T/gpuS.held"
cg="$T/hC/build/tests/row/dc-in.js/GLCache.bin"
[ $rc = 0 ] && [ $held = 0 ] && [ ! -e "$T/share-ran" ] && [ ! -s "$T/gpuS.lock.holds" ] && [ "$ms" -lt 5000 ] &&
    echo "$out" | grep -q "TAKEN from the box's state at the cold key $(SH "$T/hC" --cold-key): p.cold" &&
    [ -f "$cg" ] && [ "$(stat -c %i "$cg")" != "$(stat -c %i "$(stored tests/row/dc-in.js/GLCache.bin)")" ] && [ -f "$T/hC/build/tests/row/seed-in.js/tree-key.txt" ] &&
    [ "$(SH "$T/hC" --check)" = "warm at $(SH "$T/hC" --key)" ] &&
    ok "H2: a second tree at the same identity primes 0 rows - no run, NO lock (the card held all through), ${ms} ms; its state copied, never linked; warm after" ||
    no "H2 the take: rc $rc held $held ran [$(cat "$T/share-ran" 2>/dev/null)] holds [$(cat "$T/gpuS.lock.holds" 2>/dev/null)] ${ms} ms '$(echo "$out" | tail -2)'"
s_tree "$T/hD" other.js; rm -f "$T/share-ran"; out=$(SH "$T/hD"); rc=$?
[ $rc = 0 ] && [ "$(cat "$T/share-ran" 2>/dev/null)" = "$T/hD/build/tests/row" ] && [ "$(entries)" = 2 ] &&
    ok "H3: a row whose digest differs (its command) primes alone - another entry" || no "H3 another digest: rc $rc ran [$(cat "$T/share-ran" 2>/dev/null)] entries $(entries)"
cp "$e1/stamp" "$T/stamp.keep"; head -c 5 "$T/stamp.keep" > "$e1/stamp"
s_tree "$T/hE"; rm -f "$T/share-ran"; out=$(SH "$T/hE"); rc=$?
[ $rc = 0 ] && [ "$(cat "$T/share-ran" 2>/dev/null)" = "$T/hE/build/tests/row" ] && ! echo "$out" | grep -q TAKEN &&
    [ "$(cat "$e1/stamp")" = "$(cat "$T/stamp.keep")" ] &&
    ok "H4: a torn entry (its stamp cut short) is never taken - the tree primes, and its prime replaces the entry" ||
    no "H4 the torn entry: rc $rc ran [$(cat "$T/share-ran" 2>/dev/null)] '$(echo "$out" | tail -1)'"
p1=$(pentry tests/row/dc-in.js/GLCache.bin); eD=$(pentry tests/row/dc-other.js/GLCache.bin)
touch -d '2001-01-01' "$p1"; touch -d '2002-01-01' "$eD"
s_tree "$T/hF" third.js; out=$(JAH_SHADER_STATE_CAP_MB=1 SH "$T/hF"); rc=$?
[ $rc = 0 ] && [ -n "$p1" ] && [ ! -e "$p1" ] && [ -d "$eD" ] && [ "$(entries)" = 3 ] && echo "$out" | grep -q "the box's state over its cap (1024 KB): $p1 removed" &&
    ok "H5: over the size cap (1 MB, three 400-KB primes) the least recently used entry goes first, the rest kept" ||
    no "H5 the cap: rc $rc [$p1] [$eD] entries $(entries) '$(echo "$out" | grep -i cap)'"
# H5b THE STATE's CAP NEVER COUNTS THE PUBLISHED -off PRODUCTS (WORKFLOW-REDESIGN-1 S2D: state/off keeps its own cap; the final
# read's F3): a 3-MB product in <root>/state/off, the two 400-KB primes kept above, a third tree's prime under a 2-MB state cap -
# the cold primes (1.2 MB) are under it, nothing removed. (red when state_evict measures all of state/ again: 4.2 MB, a prime out)
mkdir -p "$SR2/state/off/toykey.engine-off/cache"; head -c 3000000 /dev/zero > "$SR2/state/off/toykey.engine-off/cache/big"
s_tree "$T/hG" fourth.js; out=$(JAH_SHADER_STATE_CAP_MB=2 SH "$T/hG"); rc=$?
[ $rc = 0 ] && [ -d "$eD" ] && [ "$(entries)" = 4 ] && ! echo "$out" | grep -q "over its cap" &&
    ok "H5b: the state's cap (2 MB) counts the cold primes only (1.2 MB) - a 3-MB published product beside them removes no prime" ||
    no "H5b the cap's direction: rc $rc entries $(entries) '$(echo "$out" | grep -i cap)'"
rm -rf "${SR2:?}/state/off"
# H6 THE SEEDED LIBRARY TEMPLATE PER SEED KEY: a tree whose template is at its seed key publishes it; a second tree at the same key
# takes it (copied) before seed_home.sh make, which then has nothing to make (the fake app would fail its NULL boot)
seed_tree() {   # <dir>: a toy tests dir with seed key inputs (a producer line: no file)
    s_tree "$1"; printf 'root %s\nproducer toy-1\n' "$1" > "$1/build/tests/seed-key-inputs.txt"
}
seed_tree "$T/hS1"; seed_tree "$T/hS2"; bk=$(sh "$SRC/irisgl/tests/support/seed_home.sh" key "$T/hS1/build/tests")
mkdir -p "$T/hS1/build/tests/.seedhome/data"; printf '%s\n1 shipped meshes\n' "$bk" > "$T/hS1/build/tests/.seedhome/seed-key"; echo db > "$T/hS1/build/tests/.seedhome/data/JahLibrary.db"
DISPLAY=:99 JAH_GPU_LOCK_HELD=1 JAH_CACHE_ROOT_ALLOW_FAKES=1 JAH_SHADER_CACHE_ROOT="$SR2" "$W" "$T/hS1/build" --app "$T/fake-app" --lab "$T/lab" \
    --cold-rows "$T/hS1/build/tests/rows.txt" --only app-off > "$T/hS1.out" 2>&1
out=$(DISPLAY=:99 JAH_GPU_LOCK_HELD=1 JAH_CACHE_ROOT_ALLOW_FAKES=1 JAH_SHADER_CACHE_ROOT="$SR2" "$W" "$T/hS2/build" --app "$T/fake-app" --lab "$T/lab" \
      --cold-rows "$T/hS2/build/tests/rows.txt" --only app-off 2>&1)
sd="$T/hS2/build/tests/.seedhome/data/JahLibrary.db"
[ -n "$bk" ] && [ -f "$SR2/state/seedhome/$bk/data/JahLibrary.db" ] && echo "$out" | grep -q "the seeded library template TAKEN from the box's state" &&
    [ -f "$sd" ] && [ "$(stat -c %i "$sd")" != "$(stat -c %i "$SR2/state/seedhome/$bk/data/JahLibrary.db")" ] &&
    ok "H6: the seeded library template is published at its seed key and a second tree takes it (copied) - nothing made" ||
    no "H6 the template: key [$bk] '$(grep -i -E 'seed|template' "$T/hS1.out" | head -2)' '$(echo "$out" | grep -i -E 'seed|template' | head -2)'"
# H7 A STAMP SAYS WARM ONLY WHEN THE BYTES IT NAMES EXIST (REDS-C5, the lead's ruling 2026-12-03: 736 of the box's 1253 entries
# held no paths - a stamp alone, its prime's product in the box's shared driver cache, which a process outside a hold trims;
# gi.route_landing.* were red at a "warm" cache). H7a a row whose prime carried no bytes (its private driver cache left empty)
# is PRIMED by the runner but NOT stamped, nothing published, and THE CALL FAILS (exit 1, the row named: as an abandoned
# prime - the final read's ruling (a): a cold line back on the box's shared cache primes no bytes), the next --check cold; H7b an entry of NO paths (the old stamp
# alone) is never taken - the tree primes, and its prime replaces the entry with its bytes; H7c a stamped tree whose private
# bytes have gone reads cold, named. (red on the old script: H7a stamped and published, H7b TAKEN with nothing copied, H7c warm)
s_tree "$T/h7a" h7a.js; printf '#!/bin/sh\nmkdir -p "$__GL_SHADER_DISK_CACHE_PATH"\n' > "$T/h7a/build/tests/row/fx"
n0=$(entries); out=$(SH "$T/h7a"); rc=$?; o2=$(SH "$T/h7a" --check); r2=$?
[ $rc = 1 ] && echo "$out" | grep -q "^warm-app-cache: p.cold: PRIMED but NOT STAMPED - its prime carried no bytes (its own state: tests/row/dc-h7a.js)" &&
    [ "$(echo "$out" | tail -1 | grep -c "the cold-on boot FAILED after [0-9]* s - A PRIME CARRIED NO BYTES, NOT STAMPED: p.cold ")" = 1 ] &&
    [ ! -e "$T/h7a/build/tests/.cold-rows/p.cold.driver-key" ] && [ "$(entries)" = "$n0" ] && [ $r2 = 3 ] &&
    ok "H7a: a prime that carried no bytes (its driver cache empty) is not stamped, nothing published, the call FAILS naming it (exit 1, its last line), the next --check cold" ||
    no "H7a no bytes: rc $rc entries $n0 -> $(entries) check rc $r2 '$(echo "$out" | grep -v '^warm_cold_rows' | tail -2)'"
s_tree "$T/h7b" h7b.js; SH "$T/h7b" > /dev/null 2>&1; e7=$(ls -1td "$SR2"/state/cold/*/ | head -1); e7=${e7%/}
: > "$e7/paths"
s_tree "$T/h7c" h7b.js; rm -f "$T/share-ran"; out=$(SH "$T/h7c"); rc=$?
[ $rc = 0 ] && [ "$(cat "$T/share-ran" 2>/dev/null)" = "$T/h7c/build/tests/row" ] && ! echo "$out" | grep -q TAKEN &&
    grep -qx "tests/row/dc-h7b.js" "$e7/paths" && [ -s "$(stored tests/row/dc-h7b.js/GLCache.bin)" ] &&
    ok "H7b: an entry of no paths (a stamp alone) is never taken - the tree primes, its prime replaces the entry with its bytes" ||
    no "H7b the empty entry: rc $rc ran [$(cat "$T/share-ran" 2>/dev/null)] paths [$(cat "$e7/paths" 2>/dev/null)] '$(echo "$out" | tail -1)'"
rm -rf "${T:?}/h7c/build/tests/row/dc-h7b.js" "${T:?}/h7c/build/tests/row/seed-h7b.js"; mkdir "$T/h7c/build/tests/row/dc-h7b.js"
out=$(SH "$T/h7c" --check); rc=$?
[ $rc = 3 ] && echo "$out" | grep -q "p.cold (its prime's bytes are gone (none in: tests/row/dc-h7b.js))" &&
    ok "H7c: a stamped tree whose private bytes have gone reads cold, the row and its paths named" ||
    no "H7c bytes gone: rc $rc '$out'"
# H8 ONE EXECUTABLE's ROWS SHARE ONE DRIVER CACHE, STORED ONCE (REDS-C5, the lead's ruling 2026-12-03: a COLD engine row's driver
# cache is its exe's): two rows naming one path. H8a a tree primes both, one at a time: two row entries, ONE stored copy of the
# path holding both primes; H8b a second tree takes both rows with one copy - no run; H8c a tree whose path already holds bytes
# of its own prime takes nothing over them - its rows prime into it. (red when a take replaces a tree's own bytes: H8c)
s8_tree() {   # <dir>: two cold rows of one exe, one driver cache (dc-shared); a run appends its row's word to it
    local b="$1/build"
    s_tree "$1" h8.js
    printf '#!/bin/sh\necho "$(dirname "$0")" >> %s/share-ran\nmkdir -p "$__GL_SHADER_DISK_CACHE_PATH"; echo "$2" >> "$__GL_SHADER_DISK_CACHE_PATH/GLCache.bin"\n' "$T" > "$b/tests/row/fx"
    printf '%s\t%s\t\tenv\t__GL_SHADER_DISK_CACHE_PATH=%s\t%s\t--in\t%s\n' p.cold "$b/tests/row" "$b/tests/row/dc-shared" "$b/tests/row/fx" p8 \
        q.cold "$b/tests/row" "$b/tests/row/dc-shared" "$b/tests/row/fx" q8 > "$b/tests/rows.txt"
}
n0=$(entries); s8_tree "$T/h8a"; rm -f "$T/share-ran"; out=$(SH "$T/h8a"); rc=$?
nst=$(find "$SR2/state/cold-files" -path "*/files/tests/row/dc-shared/GLCache.bin" | grep -c .)
[ $rc = 0 ] && [ "$(entries)" = $((n0 + 2)) ] && [ "$nst" = 1 ] && [ "$(cat "$(stored tests/row/dc-shared/GLCache.bin)" | tr '\n' ' ')" = "p8 q8 " ] &&
    ok "H8a: two rows of one exe primed one at a time: two row entries, ONE stored copy of their driver cache holding both" ||
    no "H8a one path: rc $rc entries $n0 -> $(entries) stored $nst [$(cat "$(stored tests/row/dc-shared/GLCache.bin)" 2>/dev/null | tr '\n' ' ')]"
s8_tree "$T/h8b"; rm -f "$T/share-ran"; out=$(SH "$T/h8b"); rc=$?
[ $rc = 0 ] && [ ! -e "$T/share-ran" ] && echo "$out" | grep -q "TAKEN from the box's state at the cold key .*: p.cold q.cold - no boot" &&
    [ "$(tr '\n' ' ' < "$T/h8b/build/tests/row/dc-shared/GLCache.bin")" = "p8 q8 " ] &&
    ok "H8b: a second tree takes both rows of the exe with the one copy - no run" ||
    no "H8b the shared take: rc $rc ran [$(cat "$T/share-ran" 2>/dev/null)] '$(echo "$out" | tail -1)'"
s8_tree "$T/h8c"; mkdir -p "$T/h8c/build/tests/row/dc-shared"; echo own > "$T/h8c/build/tests/row/dc-shared/GLCache.bin"
rm -f "$T/share-ran"; out=$(SH "$T/h8c"); rc=$?
[ $rc = 0 ] && ! echo "$out" | grep -q TAKEN && [ "$(grep -c . "$T/share-ran" 2>/dev/null)" = 2 ] &&
    [ "$(tr '\n' ' ' < "$T/h8c/build/tests/row/dc-shared/GLCache.bin")" = "own p8 q8 " ] &&
    ok "H8c: a tree whose driver cache holds bytes of its own takes nothing over them - its two rows prime into it" ||
    no "H8c own bytes kept: rc $rc ran [$(cat "$T/share-ran" 2>/dev/null | tr '\n' ' ')] [$(tr '\n' ' ' < "$T/h8c/build/tests/row/dc-shared/GLCache.bin" 2>/dev/null)] '$(echo "$out" | tail -1)'"
# H9 AN ENTRY ONE OF WHOSE STORED PATHS IS GONE IS TORN (WARMUP-CLASS-1, 2026-12-04: state_evict removes a path's stored copy by
# its own last use while the row entries naming it stay; shadercache.app.cold's entry kept its seed's copy, its app-driver-cache's
# was gone - every tree at the key tried the take (`cp: cannot stat`), primed the row (79 s of card) and its publish kept the entry
# as whole, so the copy was never stored again: spikes/warmup-class-1/repro-torn-entry/). A row entry of two paths, the stored
# copy of its driver cache removed: a second tree takes nothing (no failed copy), primes the row, and its publish stores the
# missing copy again; a third tree then takes it. (red on the old script: the copy tried and failed, the copy still missing)
s_tree "$T/h9a" h9.js; SH "$T/h9a" > /dev/null 2>&1
p9=$(pentry tests/row/dc-h9.js/GLCache.bin); [ -n "$p9" ] && rm -rf "${p9:?}"
s_tree "$T/h9b" h9.js; rm -f "$T/share-ran"; out=$(SH "$T/h9b" 2>&1); rc=$?
s_tree "$T/h9c" h9.js; out3=$(SH "$T/h9c" 2>&1); r3=$?
[ -n "$p9" ] && [ $rc = 0 ] && [ "$(cat "$T/share-ran" 2>/dev/null)" = "$T/h9b/build/tests/row" ] && ! echo "$out" | grep -qE "TAKEN|cannot stat" &&
    [ -s "$(stored tests/row/dc-h9.js/GLCache.bin)" ] && [ $r3 = 0 ] && echo "$out3" | grep -q "TAKEN from the box's state at the cold key .*: p.cold - no boot" &&
    ok "H9: an entry whose stored driver cache was evicted is torn - never taken (no failed copy), the row primes and its publish stores the copy again; the next tree takes it" ||
    no "H9 the evicted copy: [$p9] rc $rc ran [$(cat "$T/share-ran" 2>/dev/null)] stored [$(stored tests/row/dc-h9.js/GLCache.bin)] '$(echo "$out" | grep -E 'TAKEN|cannot stat' | head -2)' third rc $r3 '$(echo "$out3" | tail -1)'"
fi
if want seed; then   # (split from share by proof, TEST-COST-1 A's fix round: share ran 16.0 s against a CPU row's 10 s)
# H7 THE COLD PRIME's SEED (TEST-COST-1 stage A, the lead's ruling (3)): a fresh tree at ANOTHER cold key (its pass-sources moved)
# whose row's private driver cache is empty STARTS its prime from the box's newest stored copy of the same path - its fixture
# finds the seed's bytes when it starts - and the prime still RUNS and stamps itself (law 1); a copy recorded at another card
# (its PCI id) or with no record is REFUSED (law 2); a seeded prime that FAILS is never stamped nor published - the row stays
# cold (law 3: no verdict is served from a seed; its fixture CRASHES - a row's own red, exit 1, still primes by design:
# warm_cold_rows.sh's NOT PRIMED classes). (red before: no seed - the fixture starts on an empty cache every time)
SR7="$T/seed-root"; mkdir -p "$SR7"
s7() {   # <dir> <pass-sources prefix>: s_tree whose fixture notes whether its driver cache held bytes when it started
    s_tree "$1"; pass_moves "$1/build" "$2"
    printf '#!/bin/sh\nd=$(dirname "$0"); [ -s "$__GL_SHADER_DISK_CACHE_PATH/GLCache.bin" ] && echo seeded >> %s/seed-saw || echo empty >> %s/seed-saw\n[ -e %s/seed-fail ] && kill -TERM $$\nmkdir -p "$__GL_SHADER_DISK_CACHE_PATH" "$d/seed-in.js"; head -c 409600 /dev/zero > "$__GL_SHADER_DISK_CACHE_PATH/GLCache.bin"; echo k > "$d/seed-in.js/tree-key.txt"\n' "$T" "$T" "$T" > "$1/build/tests/row/fx"
}
S7() { local b="$1/build"; shift; DISPLAY=:99 JAH_GPU_LOCK_HELD=1 JAH_CACHE_ROOT_ALLOW_FAKES=1 JAH_SHADER_CACHE_ROOT="$SR7" JAH_GPU_FAKE="Toy Card, 1.0, ${PCI:-0xAAAA}" \
           "$W" "$b" --app "$T/app" --lab "$T/lab" --cold-rows "$b/tests/rows.txt" --only cold-on "$@"; }
rm -f "$T/seed-saw" "$T/seed-fail"; s7 "$T/g1" a; S7 "$T/g1" > /dev/null 2>&1
s7 "$T/g2" b; out=$(S7 "$T/g2"); rc=$?
[ "$(S7 "$T/g2" --cold-key)" != "$(S7 "$T/g1" --cold-key)" ] && [ $rc = 0 ] && [ "$(cat "$T/seed-saw")" = "$(printf 'empty\nseeded')" ] &&
    echo "$out" | grep -q "SEEDED from the box's newest stored copy of the same path .* p.cold:tests/row/dc-in.js" &&
    echo "$out" | grep -q "primed at the cold key $(S7 "$T/g2" --cold-key) - 1 row(s)" &&
    [ "$(S7 "$T/g2" --check)" = "warm at $(S7 "$T/g2" --key)" ] &&
    ok "H7 law 1: a fresh tree at another cold key starts its prime from the newest stored copy of the same path - the prime still ran and stamped itself" ||
    no "H7 law 1: rc $rc saw [$(tr '\n' ' ' < "$T/seed-saw" 2>/dev/null)] '$(echo "$out" | grep -E 'SEEDED|primed|FAILED' | head -3)'"
rm -f "$T/seed-saw"; s7 "$T/g3" c; out=$(PCI=0xBBBB S7 "$T/g3"); rc=$?
mv "$SR7/state/cold-files" "$T/cf.keep"; mkdir -p "$SR7/state/cold-files"; cp -a "$T/cf.keep/." "$SR7/state/cold-files/"
find "$SR7/state/cold-files" -name env -delete
s7 "$T/g4" d; out4=$(S7 "$T/g4"); rc4=$?
rm -rf "$SR7/state/cold-files"; mv "$T/cf.keep" "$SR7/state/cold-files"
[ $rc = 0 ] && [ $rc4 = 0 ] && [ "$(cat "$T/seed-saw")" = "$(printf 'empty\nempty')" ] && ! echo "$out$out4" | grep -q SEEDED &&
    ok "H7 law 2: a stored copy recorded at another card (PCI 0xAAAA, this one 0xBBBB) or with no record is REFUSED - the prime starts empty" ||
    no "H7 law 2: rc $rc/$rc4 saw [$(tr '\n' ' ' < "$T/seed-saw" 2>/dev/null)] '$(echo "$out$out4" | grep SEEDED | head -2)'"
rm -f "$T/seed-saw"; : > "$T/seed-fail"; s7 "$T/g5" e; n0=$(ls "$SR7/state/cold" | grep -c .); out=$(S7 "$T/g5"); rc=$?; rm -f "$T/seed-fail"
S7 "$T/g5" --check > /dev/null; chk=$?
[ $rc = 1 ] && echo "$out" | grep -q "A PRIME FAILED, NOT STAMPED: p.cold (its run CRASHED" && [ $chk = 3 ] && [ "$(cat "$T/seed-saw")" = seeded ] && [ ! -e "$T/g5/build/tests/.cold-rows/p.cold.driver-key" ] &&
    [ "$(ls "$SR7/state/cold" | grep -c .)" = "$n0" ] &&
    ok "H7 law 3: a seeded prime that FAILS is never stamped nor published - the row stays cold (no verdict served from a seed)" ||
    no "H7 law 3: rc $rc check $chk saw [$(tr '\n' ' ' < "$T/seed-saw" 2>/dev/null)] stamp [$(ls "$T/g5/build/tests/.cold-rows" 2>/dev/null)] entries $n0 -> $(ls "$SR7/state/cold" | grep -c .)"
# H7 law 3b A SEEDED ROW's OLD STAMP NEVER READS WARM (TEST-COST-1 A's final read of 38bbe4b50): a tree g6 primed and stamped at
# its cold key; the box's state evicted (its LRU cap); g7 at another cold key publishes its copy of the same path; g6's bytes
# gone - its stamp, at the CURRENT cold key, reads cold ("its prime's bytes are gone"); g6's warm-up SEEDS the row and its prime
# CRASHES. The seed removed the row's stamp before its prime ran, so the row stays cold: no stamp, --check exit 3 (a row is
# stamped only by a prime that ran to its end). (red on 38bbe4b50: the old stamp kept, the seeded 409600 bytes read it warm)
SR7="$T/seed-root-b"; mkdir -p "$SR7"; rm -f "$T/seed-saw" "$T/seed-fail"
s7 "$T/g6" f; S7 "$T/g6" > /dev/null 2>&1; k6=$(S7 "$T/g6" --cold-key)
rm -rf "${SR7:?}/state"; s7 "$T/g7" 9; S7 "$T/g7" > /dev/null 2>&1
rm -rf "$T/g6/build/tests/row/dc-in.js" "$T/g6/build/tests/row/seed-in.js"; pre=$(S7 "$T/g6" --check)
rm -f "$T/seed-saw"; : > "$T/seed-fail"; out=$(S7 "$T/g6" 2>&1); rc=$?; rm -f "$T/seed-fail"
post=$(S7 "$T/g6" --check); chk=$?
echo "$pre" | grep -q "p.cold (its prime's bytes are gone" &&
    [ "$k6" != "$(S7 "$T/g7" --cold-key)" ] && [ $rc = 1 ] && echo "$out" | grep -q "SEEDED from the box's newest stored copy .* p.cold:tests/row/dc-in.js" &&
    echo "$out" | grep -q "A PRIME FAILED, NOT STAMPED: p.cold (its run CRASHED" && [ "$(cat "$T/seed-saw")" = seeded ] &&
    [ $chk = 3 ] && [ ! -e "$T/g6/build/tests/.cold-rows/p.cold.driver-key" ] &&
    ok "H7 law 3b: a row stamped at the current cold key, its bytes gone, SEEDED and its prime CRASHED - its old stamp removed by the seed, the row cold" ||
    no "H7 law 3b: pre '$pre' rc $rc check $chk '$post' saw [$(tr '\n' ' ' < "$T/seed-saw" 2>/dev/null)] stamp [$(head -1 "$T/g6/build/tests/.cold-rows/p.cold.driver-key" 2>/dev/null)] cold key $k6"
# H7 law 3c THE SAME WITHOUT A SEED: a tree g8 primed and stamped, the box's state evicted (nothing to seed or take), its bytes
# gone; its re-prime writes PART of its driver cache and CRASHES - its own partial bytes never make the old stamp read warm.
# (red on 38bbe4b50: the old stamp kept, the crashed prime's 4096 bytes read it warm)
SR7="$T/seed-root-c"; mkdir -p "$SR7"
s7 "$T/g8" f; S7 "$T/g8" > /dev/null 2>&1; rm -rf "${SR7:?}/state" "$T/g8/build/tests/row/dc-in.js" "$T/g8/build/tests/row/seed-in.js"
printf '#!/bin/sh\nmkdir -p "$__GL_SHADER_DISK_CACHE_PATH"; head -c 4096 /dev/zero > "$__GL_SHADER_DISK_CACHE_PATH/GLCache.bin"; kill -TERM $$\n' > "$T/g8/build/tests/row/fx"
pre=$(S7 "$T/g8" --check); out=$(S7 "$T/g8" 2>&1); rc=$?; post=$(S7 "$T/g8" --check); chk=$?
echo "$pre" | grep -q "p.cold (its prime's bytes are gone" && [ $rc = 1 ] && ! echo "$out" | grep -q SEEDED &&
    echo "$out" | grep -q "A PRIME FAILED, NOT STAMPED: p.cold (its run CRASHED" && [ -s "$T/g8/build/tests/row/dc-in.js/GLCache.bin" ] &&
    [ $chk = 3 ] && [ ! -e "$T/g8/build/tests/.cold-rows/p.cold.driver-key" ] &&
    ok "H7 law 3c: a row stamped at the current cold key, its bytes gone, its re-prime CRASHED after writing part of its cache - the old stamp removed before the prime, the row cold" ||
    no "H7 law 3c: pre '$pre' rc $rc check $chk '$post' stamp [$(head -1 "$T/g8/build/tests/.cold-rows/p.cold.driver-key" 2>/dev/null)]"
fi
if want store; then
# THE BOX's ONE CACHE PER KIND AND ITS MEMO (WARM-SHARE-1 S2; URGENT #193's class): JAH_SHADER_CACHE_ROOT names the box root (the
# lead's tools set it; this repo names no box path). R1 a tree's boots run ON THE BOX's cache (<root>/<kind>/<fingerprint>-<gpu>
# .display, the tree's own never made) and a promoted boot writes the memo (WORKFLOW-REDESIGN-1 S2D; the first-memo law is
# tooling.warm_off_first_memo's); R2 a second tree at the SAME printed identity is warm from the memo - no boot, NO LOCK (the card held by
# another process all through), its stamps the memo's; R3 one byte of the identity differs: a miss that boots; another layer-key
# fingerprint: another directory, the first untouched; R4 a memo half-written (its temp name left) is never read; R5 the root
# unset: a call that would boot cold is REFUSED (B13), --no-store boots as before; R6 a toy-shaped call under an inherited root
# writes nothing there; R7 fresh_home.sh links the box cache OF ITS OWN DISPLAY STATE (display / headless: the driver's
# pipelineCacheUUID differs) from the root the tree's warm-up recorded; R8 ONE FILESYSTEM: a shared cache on another is not
# linked (said) - never a copy. (red on the old harness: the tree's own caches and the store's per-KEY copies, no memo)
SR="$T/root"; mkdir -p "$SR"
printf '#!/bin/sh\necho "BOOTED $*" >> %s/s-booted\nexec %s "$@"\n' "$T" "$T/fake-app" > "$T/s-app"; chmod +x "$T/s-app"
# (the root toys drive the script with fakes: they say so - JAH_CACHE_ROOT_ALLOW_FAKES=1, with THEIR OWN scratch root - or the
# root refuses a call of a toy's shape, R6)
SX() { local b="$1"; shift; DISPLAY=:99 JAH_GPU_LOCK_HELD=1 JAH_CACHE_ROOT_ALLOW_FAKES=1 JAH_SHADER_CACHE_ROOT="$SR" "$W" "$b" --app "$T/s-app" \
           --lab "$T/s-app" --cold-rows "$T/cold-none" --only app-off,app-on,engine-off,engine-on "$@"; }
where() { DISPLAY=${3-:99} JAH_SHADER_CACHE_ROOT="$SR" "$W" "$1" --where "$2"; }   # <build> <kind> [<display>]
toy_tree "$T/sP"; PB="$T/sP/build"; PT="$PB/tests"; rm -rf "$PT/.shadercache"
pk=$("$W" "$PB" --key); PA=$(where "$PB" app); PE=$(where "$PB" engine)
toy_cache "$PA" 1 2; toy_cache "$PE" 1 2; rm -f "$T/s-booted"
out=$(FAKE_SHADERS=2 SX "$PB"); rc=$?
[ $rc = 0 ] && case "$PA" in "$SR/app/"*-*.display) true ;; *) false ;; esac && [ ! -e "$PT/.shadercache" ] &&
    [ "$(grep -c BOOTED "$T/s-booted" 2>/dev/null)" = 4 ] && [ "$(head -1 "$PT/.shadercache-root")" = "$SR" ] &&
    [ -f "$SR/memo/$pk.display.app-off" ] && [ -f "$SR/memo/$pk.display.engine-off" ] && [ -f "$SR/memo/$pk.display.app-on" ] &&
    echo "$out" | grep -q "the box's memo written at $pk (app-off: the boot was promoted)" &&
    ok "R1: a tree's four boots ran on the box's caches ($SR/app/<fingerprint>-<gpu>.display), the tree's own never made, the root recorded; the promoted boots wrote the memo" ||
    no "R1 the box's boots: rc $rc booted [$(grep -c BOOTED "$T/s-booted" 2>/dev/null)] dir [$PA] memo [$(ls "$SR/memo" 2>/dev/null | tr '\n' ' ')] '$(echo "$out" | tail -3)'"
sN() { toy_tree "$T/sN$1"; rm -f "$T/s-booted" "$T/gpuN.lock.holds"
       ( exec 8>"$T/gpuN.lock"; flock 8; : > "$T/gpuN.held"; sleep 8 ) & np=$!
       for _ in $(seq 50); do [ -e "$T/gpuN.held" ] && break; sleep 0.1; done
       out=$(env -u JAH_GPU_LOCK_HELD DISPLAY=:99 JAH_GPU_LOCK="$T/gpuN.lock" JAH_CACHE_ROOT_ALLOW_FAKES=1 ${2:+JAH_SHADER_CACHE_ROOT="$2"} "$W" "$T/sN$1/build" \
             --app "$T/s-app" --lab "$T/s-app" --cold-rows "$T/cold-none" --only app-off,app-on,engine-off,engine-on --budget 20 2>&1); rc=$?
       kill -0 $np 2>/dev/null; still=$?; kill $np 2>/dev/null; wait $np 2>/dev/null; rm -f "$T/gpuN.held"; }
sN 1 "$SR"
[ $rc = 0 ] && [ $still = 0 ] && echo "$out" | grep -q "TAKEN from the box's memo at $pk: app-off app-on engine-off engine-on" &&
    echo "$out" | grep -q "from the box's memo, nothing booted" && [ ! -e "$T/s-booted" ] && [ ! -s "$T/gpuN.lock.holds" ] &&
    [ "$(SX "$T/sN1/build" --check)" = "warm at $pk" ] &&
    ok "R2: a second tree at the same printed identity is warm from the memo - nothing booted, NO lock taken (the card held all through), no hold logged" ||
    no "R2 the memo: rc $rc still-held $still booted [$(cat "$T/s-booted" 2>/dev/null)] holds [$(cat "$T/gpuN.lock.holds" 2>/dev/null)] '$(echo "$out" | tail -2)'"
toy_tree "$T/sK"; KB="$T/sK/build"; pass_moves "$KB" f; rm -f "$T/s-booted"
out=$(FAKE_SHADERS=2 SX "$KB" --only engine-off); rc=$?
pm=$(md5sum < "$PE/cache-manifest.txt")
toy_tree "$T/sF"; FB="$T/sF/build"; sed -i 's/^cache \([0-9a-f]\)/cache f\1/' "$FB/identity.txt"; FE=$(where "$FB" engine)
o3=$(SX "$FB" --only engine-off); r3=$?
[ $rc = 0 ] && [ -e "$T/s-booted" ] && ! echo "$out" | grep -q "TAKEN" && [ $r3 = 0 ] && [ "$FE" != "$PE" ] && [ -f "$FE/cache-manifest.txt" ] &&
    [ "$(md5sum < "$PE/cache-manifest.txt")" = "$pm" ] &&
    ok "R3: one byte of the identity differs - a memo miss that boots; another layer-key fingerprint - another directory, the first untouched" ||
    no "R3 a miss: rc $rc booted [$(cat "$T/s-booted" 2>/dev/null)] '$(echo "$out" | tail -1)' / rc $r3 [$FE] '$(echo "$o3" | tail -1)'"
# R3b THE STORE IS THE STAGED MEDIA's TOO (URGENT #272: two lanes whose staged media differ shared ONE engine store, each load
# pruning the other's records, each green promotion replacing it): one staged Hlms file's content moved - the printed media
# digest moves - another directory for both kinds; the control: a tree at the first one's identity (sN1) names the first's
toy_tree "$T/sM"; MB="$T/sM/build"; printf 'h-272' > "$MB/bin/media/Hlms/a.any"; MA=$(where "$MB" app); ME=$(where "$MB" engine)
[ -n "$MA" ] && [ "$MA" != "$PA" ] && [ -n "$ME" ] && [ "$ME" != "$PE" ] && [ "$(where "$T/sN1/build" engine)" = "$PE" ] &&
    ok "R3b: another staged media content - another store for app and engine ($ME); the same identity - the same store" ||
    no "R3b the media in the store's name: app [$MA] vs [$PA], engine [$ME] vs [$PE], the same identity's [$(where "$T/sN1/build" engine)]"
mv "$SR/memo/$pk.display.engine-off" "$T/memo.keep"; head -c 3 "$T/memo.keep" > "$SR/memo/$pk.display.engine-off.4242"
mv "$SR/state/off/$pk.engine-off" "$T/off.keep"   # (the key's published product set aside too: the memo's law alone)
toy_tree "$T/sH"; rm -f "$T/s-booted"; out=$(SX "$T/sH/build" --only engine-off); rc=$?
mv "$T/memo.keep" "$SR/memo/$pk.display.engine-off"; rm -f "$SR/memo/$pk.display.engine-off.4242"
rm -rf "${SR:?}/state/off/$pk.engine-off"; mv "$T/off.keep" "$SR/state/off/$pk.engine-off"
[ $rc = 0 ] && [ -e "$T/s-booted" ] && ! echo "$out" | grep -q "TAKEN" &&
    ok "R4: a memo half-written (its temp name left, truncated) is never read - the tree boots" || no "R4 the torn memo: rc $rc '$(echo "$out" | tail -1)'"
toy_tree "$T/sU"; UB="$T/sU/build"; rm -f "$T/s-booted"
out0=$(env -u JAH_SHADER_CACHE_ROOT bash -c "$(declare -f SX); W='$W'; T='$T'; SR=''; SX '$UB' --only engine-off" 2>&1); rc0=$?
booted0=$([ -e "$T/s-booted" ] && echo y || echo n)
out=$(env -u JAH_SHADER_CACHE_ROOT DISPLAY=:99 JAH_GPU_LOCK_HELD=1 JAH_CACHE_ROOT_ALLOW_FAKES=1 "$W" "$UB" --app "$T/s-app" --lab "$T/s-app" \
      --cold-rows "$T/cold-none" --only engine-off --no-store 2>&1); rc=$?
[ $rc0 = 2 ] && [ $booted0 = n ] && echo "$out0" | grep -q "REFUSED (exit 2) - this call would boot cold" && echo "$out0" | grep -q -- "--no-store" \
    && [ $rc = 0 ] && [ -e "$T/s-booted" ] && [ -f "$UB/tests/.shadercache-engine/cache-manifest.txt" ] && [ ! -e "$UB/tests/.shadercache-root" ] \
    && ok "R5: JAH_SHADER_CACHE_ROOT unset - a call that would boot cold is REFUSED (exit 2, the lines to run named; B13); with --no-store the tree boots on its own cache as before" ||
    no "R5 unset: rc $rc0 booted $booted0 '$out0' // rc $rc '$out'"
# R6 THE NEGATIVE CONTROL (URGENT #193's own red, 2026-11-21 16:01): a toy run under an INHERITED real-looking root - the script
# on the REAL build dir (its real key), fakes, a scratch tests dir, no ALLOW - writes NOTHING there, warm or cold
RS="$T/real-looking-root"; mkdir -p "$RS"; RB="$T/s7"; mkdir -p "$RB/tests"
o1=$(DISPLAY=:99 JAH_GPU_LOCK_HELD=1 JAH_SHADER_CACHE_ROOT="$RS" "$W" "$BUILD" --tests-dir "$RB/tests" "${F[@]}" --only engine-off 2>&1)
o2=$(DISPLAY=:99 JAH_GPU_LOCK_HELD=1 JAH_SHADER_CACHE_ROOT="$RS" "$W" "$PB" --app "$T/s-app" --lab "$T/s-app" --cold-rows "$T/cold-none" \
     --only app-off,engine-off 2>&1)
[ -z "$(ls -A "$RS")" ] && echo "$o1" | grep -q "the box cache root is NOT used - this call overrides" &&
    echo "$o2" | grep -q "the box cache root is NOT used" && ok "R6: a toy-shaped call under an inherited root (the real build's key, fakes) writes NOTHING there, warm or cold" ||
    no "R6 the inherited root: $(ls -A "$RS" | head -3) // $(echo "$o1" | tail -1) // $(echo "$o2" | tail -1)"
# R7 THE DISPLAY STATE (the driver's pipelineCacheUUID: DOCS/traps/engine/vulkan-and-gpu-resources.md): fresh_home.sh with no root in
# its environment links the box cache the tree's record names, for ITS display state - with DISPLAY the .display one (the
# warm-up's), without it the .headless one (another directory: a blob primed in one state is refused in the other)
PH=$(where "$PB" app ""); toy_cache "$PH" 3 7
oD=$(env -u JAH_SHADER_CACHE_ROOT DISPLAY=:99 JAH_WARM_CHECK=0 sh "$SRC/irisgl/tests/support/fresh_home.sh" --warm --keep-home "$PT/hD" -- true 2>&1); rD=$?
oH=$(env -u JAH_SHADER_CACHE_ROOT -u DISPLAY JAH_WARM_CHECK=0 sh "$SRC/irisgl/tests/support/fresh_home.sh" --warm --keep-home "$PT/hH" -- true 2>&1); rH=$?
c="$PT/hD/.local/share/Jahshaka/shadercache"; ch="$PT/hH/.local/share/Jahshaka/shadercache"
[ $rD = 0 ] && [ $rH = 0 ] && [ "$PH" != "$PA" ] && case "$PH" in *.headless) true ;; *) false ;; esac &&
    [ "$(stat -c %i "$c/hlms.1.bin")" = "$(stat -c %i "$PA/hlms.1.bin")" ] && [ "$(stat -c %i "$ch/hlms.1.bin")" = "$(stat -c %i "$PH/hlms.1.bin")" ] &&
    ok "R7: fresh_home.sh links the box cache of its own display state from the tree's recorded root - .display with DISPLAY, .headless without" ||
    no "R7 the display state: rc $rD/$rH [$PA] [$PH] '$oD' '$oH'"
# R8 ONE FILESYSTEM: a tree's shared cache on another filesystem (/dev/shm, a tmpfs) - fresh_home.sh links none of it into a home
# and says so (never a copy)
XS=$(mktemp -d /dev/shm/warm-root-toy.XXXXXX)
mkdir -p "$T/b8/tests"; touch "$T/b8/CMakeCache.txt"; toy_cache "$XS/fh" 1 2; f8=$(find "$XS/fh" -type f | wc -l); ln -s "$XS/fh" "$T/b8/tests/.shadercache"
o8=$(env -u DISPLAY -u JAH_SHADER_CACHE_ROOT JAH_WARM_CHECK=0 sh "$SRC/irisgl/tests/support/fresh_home.sh" --warm --keep-home "$T/b8/tests/h8" -- true 2>&1)
n8=$(find "$T/b8/tests/h8/.local/share/Jahshaka/shadercache" -type f 2>/dev/null | wc -l)
rm -rf "$XS"
echo "$o8" | grep -q "$f8 file(s) of $T/b8/tests/.shadercache NOT linked into the home" && [ "$n8" = 0 ] &&
    ok "R8: ONE FILESYSTEM - a shared cache on another is not linked by fresh_home.sh (said) - never a copy" ||
    no "R8 one filesystem: fresh_home '$o8' files $n8"
# R9 A READ-ONLY CALL WRITES NOTHING, AND READS THE ROOT THE TREE RECORDED (B2-TRAIN's red, 2026-11-29: source.shaders_spirv_valid's
# --check, run with the root unset - jah_no_warm_store - DELETED <tests>/.shadercache-root and judged the tree's own cache "gone";
# every later row of that call booted on no shared cache). A toy tree warmed on the box root (its record written): a --check with
# the root named, and one with it UNSET (the record read), answer warm; one with it set but EMPTY (none) judges the tree's own
# cache, cold; --where <kind>.display names the warm-up's directory whatever the caller's display; and the tests dir and the root
# are as they were - every entry's bytes, inode and time
snap() { ( cd "$1" && find . -printf '%y %p %s %i %T@ %l\n' | LC_ALL=C sort && find . -type f -print0 | LC_ALL=C sort -z | xargs -0 -r sha256sum ); }
toy_tree "$T/s9"; B9="$T/s9/build"; T9="$B9/tests"; rm -rf "$T9/.shadercache"
o9=$(FAKE_SHADERS=2 SX "$B9" --only app-off 2>&1); r9=$?
s0=$(snap "$T9"; snap "$SR")
c0=$(env -u DISPLAY JAH_SHADER_CACHE_ROOT="$SR" "$W" "$B9" --check --only app-off 2>&1); r0=$?
c1=$(env -u DISPLAY -u JAH_SHADER_CACHE_ROOT "$W" "$B9" --check --only app-off 2>&1); r1=$?
c2=$(env -u DISPLAY JAH_SHADER_CACHE_ROOT= "$W" "$B9" --check --only app-off 2>&1); r2=$?
w9=$(env -u DISPLAY -u JAH_SHADER_CACHE_ROOT "$W" "$B9" --where app.display 2>&1); r3=$?
s1=$(snap "$T9"; snap "$SR")
[ $r9 = 0 ] && [ $r0 = 0 ] && [ "$c0" = "warm at $pk" ] && [ $r1 = 0 ] && [ "$c1" = "warm at $pk" ] && [ $r2 = 3 ] && [ $r3 = 0 ] &&
    [ "$w9" = "$PA" ] && [ "$s0" = "$s1" ] && [ "$(head -1 "$T9/.shadercache-root" 2>/dev/null)" = "$SR" ] &&
    ok "R9: a --check writes nothing (the tests dir and the root byte-for-byte, inode and time) - the root named or UNSET (the tree's record read): warm; set but empty: the tree's own, cold; --where app.display names the warm-up's cache" ||
    no "R9 a read-only call: warm-up rc $r9 '$(echo "$o9" | tail -1)' / named rc $r0 '$c0' / unset rc $r1 '$c1' / empty rc $r2 '$c2' / where rc $r3 [$w9] [$PA] / record [$(head -1 "$T9/.shadercache-root" 2>/dev/null)] / moved: $(diff <(echo "$s0") <(echo "$s1") | grep '^[<>]' | head -4 | tr '\n' ' ')"
# R10 THE LAB's WARM-UP IS HANDED THE BOX's CACHE (SHADER-SYSTEM-1 lab 0.5, the lead's ruling): irisgl/scripts/lab/warm.sh on a toy build
# (a fake jahlab that records its arguments, its print the toy's; a private lock) passes `--shader-cache-from <--where engine.display>` when the box
# root names one, and NOTHING when the root is set but empty (none: --where exit 3) - the control, the flag's absence read
mv "$PB/bin/jahlab" "$PB/bin/jahlab.print"   # (the toy build's printer still answers the key)
printf '#!/bin/sh\n[ "$1" = --print-shader-identity ] && exec "$0.print" "$@"\necho "$*" > %s/lab-argv\nexit 0\n' "$T" > "$PB/bin/jahlab"; chmod +x "$PB/bin/jahlab"
wl() { DISPLAY=:99 JAH_CPUS=0 HOME="$T" JAH_GPU_LOCK="$T/gpuW.lock" JAHLAB="$PB/bin/jahlab" JAH_SHADER_CACHE_ROOT="$1" \
       bash "$SRC/irisgl/scripts/lab/warm.sh" --data-root "$T/wl$2" --env toy-env 2>&1; }
oW=$(wl "$SR" a); rW=$?; aW=$(cat "$T/lab-argv" 2>/dev/null); rm -f "$T/lab-argv"
oN=$(wl "" b); rN=$?; aN=$(cat "$T/lab-argv" 2>/dev/null)
PD=$(where "$PB" engine.display "")
[ $rW = 0 ] && [ $rN = 0 ] && [ -n "$PD" ] && case " $aW " in *" --shader-cache-from $PD "*) true ;; *) false ;; esac &&
    case " $aN " in *--shader-cache-from*) false ;; *) true ;; esac &&
    ok "R10: irisgl/scripts/lab/warm.sh hands jahlab the box's engine cache for the warm-up's display state (--shader-cache-from $PD), and nothing with no box root" ||
    no "R10 the lab's warm-up: rc $rW argv [$aW] where [$PD] '$(echo "$oW" | tail -1)' / no root rc $rN argv [$aN] '$(echo "$oN" | tail -1)'"
# R11 THE CENSUS READS THE TREE's OWN COPY (URGENT #254: B5-TRAIN's census rows read the box's SHARED cache, which another tree's
# promotion replaced mid-call - "the shared cache was replaced at another key since", twice a call): a toy tree warm at its key
# (its two -off stamps, each list and its .used.modules copy of two modules; one ray built-in), the box's shared caches then
# REPLACED by another key's promotion (their manifests' layer keys moved) - shadercache_entries.warm_modules still answers the
# tree's own four modules and the built-in; the stamp at another key is refused, named (red on the old reader: the shared
# cache read through --check, "replaced at another key")
toy_tree "$T/sC"; CB="$T/sC/build"; ck=$("$W" "$CB" --key)
CA=$(where "$CB" app.display); CE=$(where "$CB" engine.display); toy_cache "$CA" 1 2; toy_cache "$CE" 1 2
mkdir -p "$CB/engine/generated/rayquery"; printf 'static const unsigned x[] = { 0x07230203, 0x00010000, 0x00000001 };\n' > "$CB/engine/generated/rayquery/x_spv.h"
printf 'build engine/generated/rayquery/x_spv.h: CUSTOM_COMMAND x.comp\n' > "$CB/build.ninja"   # (the built-in is the GRAPH's output: ITEM 33)
python3 -I - "$SRC/irisgl/tests/support" "$CB/tests" "$ck" <<'P'
import os, sys
sys.path.insert(0, sys.argv[1]); import shadercache_entries as s
t, key = sys.argv[2], sys.argv[3]
for own, base in ((".shadercache", 1), (".shadercache-engine", 3)):
    st = os.path.join(t, own + ".warm-key")
    open(st, "w").write("%s\nk1 k2 \nsets none\n" % key)
    keys = ["%02d%030d" % (base + i, 0) for i in range(2)]
    open(st + ".used", "w").write("".join(k + "\n" for k in keys))
    s.write_modules(st + ".used.modules", [(k, b"\x03\x02\x23\x07" + k.encode()) for k in keys])
P
for d in "$CA" "$CE"; do sed -i 's/ k[12]$/ k9/' "$d/cache-manifest.txt"; done   # another key's promotion replaced them
wm() { JAH_SHADER_CACHE_ROOT="$SR" python3 -I -c 'import sys; sys.path.insert(0, sys.argv[1] + "/irisgl/tests/support"); import shadercache_entries as s
try:
    m, n = s.warm_modules(sys.argv[1], sys.argv[2]); print("modules %d built-ins %d" % (len(m), n))
except ValueError as e:
    print("REFUSED %s" % e)' "$SRC" "$CB" 2>&1; }
o11=$(wm); sed -i "1s/.*/0000000000000000/" "$CB/tests/.shadercache.warm-key"; o11b=$(wm)
[ "$o11" = "modules 5 built-ins 1" ] && case "$o11b" in "REFUSED the app warm-up is not at this build's key $ck (stamped at 0000000000000000)"*) true ;; *) false ;; esac &&
    ok "R11: the census reads the tree's OWN copy of its warm-up's modules - the box's shared caches replaced by another key's promotion change nothing ($o11); a stamp at another key is refused, named" ||
    no "R11 the census's own copy: [$o11] [$(echo "$o11b" | cut -c1-160)]"
fi
if want offmemo || want offtake || want offtorn; then
# THE -off BOOTS ONCE PER KEY, PUBLISHED FOR EVERY TREE AT THAT KEY (WORKFLOW-REDESIGN-1 S2D, the lead's ruling 2026-12-01; the
# census: 62 app-off and 73 engine-off holds at a (boot, KEY) already warmed - the memo only from a boot that compiled nothing, and
# one box cache per cache id that another KEY's promotion replaces). A root of their own, a recorder app (each boot a line), a
# PRIVATE lock whose hold log counts the card's holds (no holder: a boot takes it at once)
OR="$T/oroot"; mkdir -p "$OR"
printf '#!/bin/sh\necho "BOOTED $*" >> %s/o-booted\nexec %s "$@"\n' "$T" "$T/fake-app" > "$T/o-app"; chmod +x "$T/o-app"
OX() { local b="$1"; shift; env -u JAH_GPU_LOCK_HELD DISPLAY=:99 JAH_GPU_LOCK="$T/gpuO.lock" JAH_CACHE_ROOT_ALLOW_FAKES=1 \
       JAH_SHADER_CACHE_ROOT="$OR" "$W" "$b" --app "$T/o-app" --lab "$T/o-app" --cold-rows "$T/cold-none" --budget 30 "$@" 2>&1; }
owhere() { DISPLAY=:99 JAH_SHADER_CACHE_ROOT="$OR" "$W" "$1" --where "$2"; }
nholds() { { cat "$T/gpuO.lock.holds" 2>/dev/null || true; } | grep -c '^HOLD'; }
nboots() { { cat "$T/o-booted" 2>/dev/null || true; } | grep -c BOOTED; }
# o_warm <dir> [<pass-sources prefix>]: a toy tree (its own KEY by the prefix) whose two -off boots COMPILE (the box caches at 2
# shaders, each boot leaves 3) - its build dir in OB, its key in ok_, the box caches in OA / OE
o_warm() { toy_tree "$1"; [ -n "${2:-}" ] && pass_moves "$1/build" "$2"
           OB="$1/build"; ok_=$("$W" "$OB" --key); OA=$(owhere "$OB" app.display); OE=$(owhere "$OB" engine.display)
           printf 'app-off 1\nengine-off 1\n' > "$OB/tests/.warm-walls"   # (the toy boots' own walls: each fits the call's budget)
           toy_cache "$OA" 1 2; toy_cache "$OE" 1 2; rm -f "$T/o-booted"; oout=$(FAKE_SHADERS=3 OX "$OB" --only app-off,engine-off); orc=$?; }
fi
if want offmemo; then
# O1 THE MEMO FROM EVERY -off BOOT THAT PASSED AND WAS PROMOTED (not only from one that compiled nothing - WARM-SHARE-1 ruling
# 4's old proof): a toy tree's two -off boots each COMPILE (the box cache's `shaders` 2 -> 3) and are promoted - the memo is written
# at the key for both, and each boot's PRODUCT is published to <root>/state/off/<KEY>.<boot>/: the box cache as its stamp names it
# (the manifest byte-equal), the stamp, its .used and .used.modules. (red on the base: no memo - "compiled nothing" refused it -
# and nothing published)
o_warm "$T/oM"
okm=1; for b in app-off engine-off; do
    d=$OA; [ $b = engine-off ] && d=$OE; st="$OB/tests/.shadercache.warm-key"; [ $b = engine-off ] && st="$OB/tests/.shadercache-engine.warm-key"
    p="$OR/state/off/$ok_.$b"
    [ -f "$OR/memo/$ok_.display.$b" ] && cmp -s "$p/stamp" "$st" && cmp -s "$p/stamp.used" "$st.used" && cmp -s "$p/stamp.used.modules" "$st.used.modules" \
        && cmp -s "$p/cache/cache-manifest.txt" "$d/cache-manifest.txt" && grep -q '^shaders 3$' "$d/cache-manifest.txt" \
        && echo "$oout" | grep -q "the box's memo written at $ok_ ($b: the boot was promoted)" || okm=0
done
[ $orc = 0 ] && [ "$(nboots)" = 2 ] && [ $okm = 1 ] &&
    ok "O1 off_first_memo: two -off boots that COMPILED (shaders 2 -> 3) and were promoted - the memo written at $ok_ for each, each product published (the box cache, its stamp, .used, .used.modules)" ||
    no "O1 off_first_memo: rc $orc boots $(nboots) memo [$(ls "$OR/memo" 2>/dev/null | tr '\n' ' ')] published [$(ls "$OR/state/off" 2>/dev/null | tr '\n' ' ')] '$(echo "$oout" | grep -E 'memo|publish|FAIL' | tail -3)'"
# O1b A BOOT fresh_home DID NOT PROMOTE IS NEVER STAMPED, MEMOED OR PUBLISHED (the final read's F1: its "NOT promoted" refusals -
# layers or checkpoints on, a home that fails its own manifest - left the box cache another key's, which the boot then stamped and
# published under its own KEY): two -off boots whose homes fail their own manifest (FAKE_TORN: a manifest line naming no file) -
# no stamp, no memo, no product. (red on 4c8e90d66: the boot's grep knew only "NOT merged" and "no promotion")
FAKE_TORN=1 o_warm "$T/oN" d
okn=1; for b in app-off engine-off; do
    st="$OB/tests/.shadercache.warm-key"; [ $b = engine-off ] && st="$OB/tests/.shadercache-engine.warm-key"
    [ ! -e "$st" ] && [ ! -e "$OR/memo/$ok_.display.$b" ] && [ ! -e "$OR/state/off/$ok_.$b" ] || okn=0
done
[ $orc = 0 ] && [ $okn = 1 ] && [ "$(echo "$oout" | grep -c "NOT promoted")" -ge 2 ] &&
    ok "O1b off_unpromoted: two -off boots fresh_home refused to promote (their homes fail their own manifest) - no stamp, no memo, no product at $ok_" ||
    no "O1b off_unpromoted: rc $orc memo [$(ls "$OR/memo" 2>/dev/null | tr '\n' ' ')] published [$(ls "$OR/state/off" 2>/dev/null | tr '\n' ' ')] '$(echo "$oout" | grep -E 'promot|memo|publish' | tail -3)'"
fi
if want offtake; then
# O2 A TREE WHOSE BOX CACHE ANOTHER KEY's PROMOTION REPLACED TAKES ITS KEY's PRODUCT BACK (the census's cause (ii): one box directory
# per cache id, its layer keys the last promoter's - "the shared cache was replaced at another key since"): a toy tree warmed at its
# key (its product published), both box caches then replaced by another key's promotion (their manifests' layer keys moved); the
# tree called again TAKES its key's product into the box directory (under the directory's own lock) - 0 holds in the private lock's
# log, nothing booted, warm after, the box cache its key's again. Control: the engine-off product removed and the cache replaced
# again - that boot runs: 1 hold. (red on the base: the memo refused, both boots booted - holds)
o_warm "$T/oT" c; ob=$OB; ok2=$ok_; oa=$OA; oe=$OE
for d in "$oa" "$oe"; do sed -i 's/ k\([12]\)$/ q\1/' "$d/cache-manifest.txt"; done   # another key's promotion replaced them
h0=$(nholds); rm -f "$T/o-booted"; out=$(OX "$ob" --only app-off,engine-off); rc=$?; h1=$(nholds)
[ $rc = 0 ] && [ "$h1" = "$h0" ] && [ ! -e "$T/o-booted" ] && echo "$out" | grep -q "TAKEN from the box's published product at $ok2: app-off engine-off" &&
    [ "$(OX "$ob" --only app-off,engine-off --check)" = "warm at $ok2" ] && ! grep -q ' q[12]$' "$oa/cache-manifest.txt" "$oe/cache-manifest.txt" &&
    ok "O2 off_taken: the box caches replaced at another key - the tree TAKES its key's published product back: 0 holds ($h0 -> $h1), nothing booted, warm after" ||
    no "O2 off_taken: rc $rc holds $h0 -> $h1 booted [$(cat "$T/o-booted" 2>/dev/null | tr '\n' ' ')] '$(echo "$out" | tail -3)'"
sed -i 's/ k\([12]\)$/ q\1/' "$oe/cache-manifest.txt"; rm -rf "${OR:?}/state/off/$ok2.engine-off"
h0=$(nholds); rm -f "$T/o-booted"; out=$(FAKE_SHADERS=3 OX "$ob" --only engine-off); rc=$?; h1=$(nholds)
[ $rc = 0 ] && [ "$((h1 - h0))" = 1 ] && [ "$(nboots)" = 1 ] && ! echo "$out" | grep -q "TAKEN from the box's published product" &&
    ok "O2 control: its product removed - the replaced engine cache boots: 1 hold ($h0 -> $h1)" ||
    no "O2 control: rc $rc holds $h0 -> $h1 boots $(nboots) '$(echo "$out" | tail -2)'"
# O2d THE COPY's CHECK SAYS ITS FALLBACK (the final read's G2: `> /dev/null 2>&1` silenced shadercache_check.py's URGENT #132 line,
# "NEVER SILENTLY"): JAH_OGRE_MAIN_LIB at no file - the take still TAKES (the Python hash is the same function) and its output
# carries the fallback line. (red on c4a95fedb: taken, no line)
# (on O2's tree and key: its app-off product published by o_warm and still there; its box caches replaced again)
okh=$ok2
for d in "$oa" "$oe"; do sed -i 's/ k\([12]\)$/ q\1/' "$d/cache-manifest.txt"; done
out=$(JAH_OGRE_MAIN_LIB="$T/no-such-lib.so" OX "$ob" --only app-off); rc=$?
# (the line BEFORE the take's TAKEN line: the check after the install, cold_why's, says it too - and alone on the base)
nf=$(echo "$out" | grep -n -m1 "^shadercache_check: THE ENGINE's LIBRARY NOT FOUND" | cut -d: -f1)
nt=$(echo "$out" | grep -n -m1 "TAKEN from the box's published product at $okh: app-off" | cut -d: -f1)
[ $rc = 0 ] && [ -n "$nt" ] && [ -n "$nf" ] && [ "$nf" -lt "$nt" ] &&
    ok "O2d off_check_said: the copy's check without the engine's library TAKES and says its Python fallback before the take's line ($nf < $nt)" ||
    no "O2d off_check_said: rc $rc fallback line ${nf:-none}, TAKEN line ${nt:-none} '$(echo "$out" | grep -E 'TAKEN|REFUSED|shadercache_check' | tail -3)'"
# O2c AN ENTRY EVICTED BETWEEN THE TAKE's TEST AND ITS TOUCH IS NEVER RE-MADE AS A FILE (WR1 warm-once's final read G1: `touch "$e"`
# made an empty regular file at state/off/<KEY>.<boot> when off_evict removed the entry in between): a PATH `touch` that removes
# the entry first (the eviction, once: t-evicted, the control that the race was reached) and records FILE when the real touch
# then left a regular file there - none; nothing taken, the boot runs. (red on c4a95fedb: FILE)
# (on O2's tree and key after O2d: the app-off product still there - a take copies it, never moves it)
okg=$ok2
for d in "$oa" "$oe"; do sed -i 's/ k\([12]\)$/ q\1/' "$d/cache-manifest.txt"; done
mkdir -p "$T/tbin"; rt=$(command -v touch)
printf '#!/bin/sh\nfor a; do case "$a" in */state/off/*) [ -e %s/t-evicted ] || { rm -rf "$a"; : > %s/t-evicted; } ;; esac; done\n%s "$@"; r=$?\nfor a; do case "$a" in */state/off/*) [ -f "$a" ] && echo "FILE $a" >> %s/t-made ;; esac; done\nexit $r\n' \
    "$T" "$T" "$rt" "$T" > "$T/tbin/touch"; chmod +x "$T/tbin/touch"
rm -f "$T/t-evicted" "$T/t-made"; out=$(PATH="$T/tbin:$PATH" FAKE_SHADERS=3 OX "$ob" --only app-off); rc=$?
[ $rc = 0 ] && [ -e "$T/t-evicted" ] && [ ! -e "$T/t-made" ] && [ ! -f "$OR/state/off/$okg.app-off" ] && ! echo "$out" | grep -q "TAKEN from the box's published product" &&
    ok "O2c off_evicted: the entry removed between the take's test and its touch - no file made at its path, nothing taken, the boot ran" ||
    no "O2c off_evicted: rc $rc evicted [$(ls "$T/t-evicted" 2>/dev/null)] made [$(cat "$T/t-made" 2>/dev/null)] '$(echo "$out" | grep -E 'REFUSED|TAKEN|FAIL' | tail -2)'"
fi
if want offtorn; then   # (split from offtake by proof, TEST-COST-1 E1: offtake read 9.14 s of its 10 s loaded, 5.6-5.8 s quiet;
# O2b and O3 build their own trees - 1.55 + 1.22 s of its 5.79 s WALL, lawtimes at load 2.4)
# O2b A TORN PRODUCT IS NEVER PUT IN THE BOX DIRECTORY (the final read's BACK: a copy taken while another tree re-publishes the
# entry mixes two generations and cp exits 0): a toy tree's product with one layer byte flipped after its publish (its stamp and
# layer keys still right: only its own manifest's hash catches it), the box caches replaced at another key - the take REFUSES it,
# said; the box directory never holds the flipped byte and passes its own manifest after the call; no private copy left beside it.
# (red on 4c8e90d66: taken - the flipped byte installed as every tree's box cache, stamped warm)
o_warm "$T/oF" e; ob=$OB; okf=$ok_; oa=$OA
for d in "$oa" "$OE"; do sed -i 's/ k\([12]\)$/ q\1/' "$d/cache-manifest.txt"; done
printf 'X' | dd of="$OR/state/off/$okf.app-off/cache/hlms.1.bin" bs=1 seek=0 conv=notrunc 2>/dev/null
out=$(FAKE_SHADERS=3 OX "$ob" --only app-off); rc=$?
[ $rc = 0 ] && echo "$out" | grep -q "the box's published product at $okf (app-off) REFUSED" && ! echo "$out" | grep -q "TAKEN from the box's published product" &&
    ! grep -q X "$oa/hlms.1.bin" && python3 -I "$CK" "$oa" > /dev/null 2>&1 && [ -z "$(ls -d "$oa".offtake.* 2>/dev/null)" ] &&
    ok "O2b off_torn: a product with a flipped layer byte is REFUSED by the take - the box directory keeps whole bytes, no private copy left" ||
    no "O2b off_torn: rc $rc box byte [$(head -c 1 "$oa/hlms.1.bin")] check [$(python3 -I "$CK" "$oa" 2>&1 | head -1)] copies [$(ls -d "$oa".offtake.* 2>/dev/null)] '$(echo "$out" | grep -E 'REFUSED|TAKEN|FAIL' | tail -2)'"
# O3 THE PUBLISHED PRODUCTS' OWN CAP (JAH_SHADER_OFF_CAP_MB, the lead's ruling 4096): over it the least recently used product
# goes first - and never a cold row's prime (<root>/state/cold keeps its own cap, JAH_SHADER_STATE_CAP_MB): a 700-KB cold prime
# in the state; two trees at two keys each publish a 600-KB box cache under a 1-MB cap - the first key's product removed, the
# second's kept, the cold prime kept
mkdir -p "$OR/state/cold/c0/files"; head -c 700000 /dev/zero > "$OR/state/cold/c0/files/big"; : > "$OR/state/cold/c0/paths"
o3() { toy_tree "$1"; pass_moves "$1/build" "$2"; OB="$1/build"; ok_=$("$W" "$OB" --key)
       OE=$(owhere "$OB" engine.display); toy_cache "$OE" 1 2 600000; printf 'engine-off 1\n' > "$OB/tests/.warm-walls"
       JAH_SHADER_OFF_CAP_MB=1 FAKE_SHADERS=3 OX "$OB" --only engine-off > "$1.out"; }
o3 "$T/oC1" a; k31=$ok_; o3 "$T/oC2" b; k32=$ok_
[ "$k31" != "$k32" ] && [ ! -e "$OR/state/off/$k31.engine-off" ] && [ -f "$OR/state/off/$k32.engine-off/stamp" ] && [ -f "$OR/state/cold/c0/files/big" ] &&
    grep -q "over their cap" "$T/oC2.out" &&
    ok "O3 the off cap: over 1 MB the least recently used product ($k31) removed, the newest ($k32) kept, the 700-KB cold prime untouched" ||
    no "O3 the off cap: off [$(ls "$OR/state/off" | tr '\n' ' ')] cold [$(ls "$OR/state/cold" | tr '\n' ' ')] '$(tail -2 "$T/oC2.out")'"
fi
# THE LAST LINE IS THE VERDICT (CODING_RULES § 4: `<name>: PASSED` or `<name>: FAILED (<n>)`, a non-zero exit on failure)
echo "tooling.warm_app_cache ($PART): $([ $fail = 0 ] && echo PASSED || echo "FAILED ($fail)")"
exit $(( fail > 0 ))
