# The persistent shader cache's container, attacked (SHADER_CACHE_SPEC.md §4.5).
#
# Engine-level, no Qt, no app: it drives Engine::create/saveShaderCache/
# shaderCacheStats directly and mangles the files on disk between cycles. The
# whole test is sequential Engine create/destroy in one process, which only
# works because of fork d014b064f (was 0002) (see test_engine_recreate).
#
# TIMEOUT is 6x the measured run with a 60 s floor, like every other row since
# TEST_GATE_AUDIT.md §3: the corruption cases restore a byte snapshot of the
# seeded cache before each attack instead of re-seeding with another engine
# cycle, which took the plain run from 36 s to ~25 s and the sanitised twin
# (which additionally runs --corruption-only) from 572 s to ~215 s.
# A pipeline the engine builds lazily reaches the disk (PIPELINE-CACHE-1 fix round):
# three engine processes against one directory, the driver's own disk cache off so
# the pipeline layer is the only thing that can make the third one warm.

# The application-level contract: the verbs, --clear-shader-cache, and the
# owner's rule that the startup shader build happens behind the launch screen.
# Spawns the REAL binary into a scratch HOME (the import.shutdown pattern) and reads
# app.shaderCache() from its output. ONE ROW A LAUNCH (TESTING-SPEED-B3 made two of one row of five launches; HARNESS-4 split
# the first BY PROOF, 2026-10-29: three launches priced 48.36 s, over a row's 45-s law, timed out at 60.09 s on 8B's loaded
# check; URGENT #136, 2026-11-02: its cold + warm row, 32.08 s quiet, timed out at 60.11 s (10-30) and 60.02 s (11-02) on
# loaded master checks - a row at the cap with no margin, #96's class), a fixture chain on one home:
#   shadercache.app.cold      `--cold`: run 1 on a wiped data root (enabled, located, the startup build before the window,
#                          save writes files, clear keeps only the lock); its numbers kept for run 2 (cold-run.json) -
#                          FIXTURES_SETUP shadercacheAppCold;
#   shadercache.app.warm      `--warm`: run 2 on that home (the steady state's compiled == 0 is its bar, the first warm
#                          launch IS the steady state since WARMUPSET-2; its laws read run 1's numbers: a fraction of its
#                          compiles, the same fingerprint; it refuses a home with no cold run) - its home left WARM,
#                          FIXTURES_SETUP shadercacheAppWarm;
#   shadercache.app.warm_saved `--warm-saved`: run 2b on the home run 2 saved (its pass's record holds the key) -
#                          FIXTURES_SETUP shadercacheAppWarmSaved;
#   shadercache.app.cleared   `--cleared`: one launch with --clear-shader-cache on that warm home (it refuses a home with no
#                          cache) - cold again, no layer loaded;
#   shadercache.app.clean     `--clean`: the FIXTURES_CLEANUP of both fixtures, the home removed after every part that ran
#                          (no launch, no card; URGENT #133's rule: no DEPENDS chain).
#   shadercache.app.churn (archived: archive/tests/shadercache)  `--churn`, stage-close, its own home: a seeding cold launch, then the save
#                          under churn (the SMOKE-ENGINE-1 crash: the pass-cache delta < 8 across 300 sky
#                          captures, the capacity >= 8192), unchanged.
# WHAT MOVED WITH THE SPLIT, ON RECORD (the read's F2, accepted by the lead 2026-10-12): the old run 3 loaded a cache
# that a WARM launch had saved (run 2's clean-quit save). The merge row no longer has that warm-save -> next-load
# round trip; shadercache.app.churn (archived: archive/tests/shadercache) covers it at the sprint close — its churn launch loads the cache its seeding cold
# launch saved at its clean quit.
find_package(Qt6 REQUIRED COMPONENTS Core)
add_executable(test_shader_cache_app test_shader_cache_app.cpp)
set_target_properties(test_shader_cache_app PROPERTIES CXX_STANDARD 17
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
target_link_libraries(test_shader_cache_app PRIVATE Qt6::Core)
target_compile_definitions(test_shader_cache_app PRIVATE
    JAHSHAKA_TEST_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
    JAHSHAKA_BINARY="$<TARGET_FILE:${CMAKE_PROJECT_NAME}>")
# THE DRIVER's CACHE IS THE ROWS' OWN (ORPHAN-REDS-1 item 4, 2026-11-03; URGENT #152's class): run 1 boots a wiped data
# root (no VkPipelineCache) and run 3 clears it, so their ray pipelines come from the NVIDIA driver's per-executable disk
# cache alone - and the shared one (~/.cache/nvidia, every tree's and every concurrent row's "Jahshaka", the path the
# card's lock exports over the launcher's own XDG_CACHE_HOME) loses them (#152): .cold TIMED OUT at 60.01 s on the
# master checks at a9e64793c and 3f88e1e75 and ran 24.98 s solo with them warm (its startup gate 18.25 s). The three
# launches name <build>/tests/shadercache/app-driver-cache, written by these rows only, one at a time (the fixture
# chain); .cold is registered COLD, so the warm-up's cold-on boot runs it once a key, uncapped, and primes it. The
# variable rides the COMMAND (the cold-on runner reads no ENVIRONMENT property). The subject stays the APP's cache.
set(_scdriver ${CMAKE_CURRENT_BINARY_DIR}/app-driver-cache)
file(MAKE_DIRECTORY ${_scdriver})
jah_gpu_row(shadercache.app.cold SHIP CLASS app TIER document
         COLD "run 1 boots a wiped data root (the subject) - its driver cache is the rows' own, primed here"
         COMMAND env __GL_SHADER_DISK_CACHE_PATH=${_scdriver} $<TARGET_FILE:test_shader_cache_app> --cold
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(shadercache.app.cold PROPERTIES TIMEOUT 60 LABELS "shadercache"
    FIXTURES_SETUP shadercacheAppCold)
jah_gpu_row(shadercache.app.warm SHIP CLASS app TIER document
         COMMAND env __GL_SHADER_DISK_CACHE_PATH=${_scdriver} $<TARGET_FILE:test_shader_cache_app> --warm
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(shadercache.app.warm PROPERTIES TIMEOUT 60 LABELS "shadercache"
    FIXTURES_REQUIRED shadercacheAppCold FIXTURES_SETUP shadercacheAppWarm)
# shadercache.app.warm_saved `--warm-saved` (SHADER-REDS, OPEN_REDS 0.9): run 2b on the home run 2 SAVED - its pass's
# record holds the key, the user's every launch from the second - the gate's pass ran and drew what the editor draws.
# FIXTURES_SETUP shadercacheAppWarmSaved: .cleared requires it, so it runs before the clear (no DEPENDS chain).
jah_gpu_row(shadercache.app.warm_saved CLASS app TIER document
         COMMAND env __GL_SHADER_DISK_CACHE_PATH=${_scdriver} $<TARGET_FILE:test_shader_cache_app> --warm-saved
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(shadercache.app.warm_saved PROPERTIES TIMEOUT 60 LABELS "shadercache"
    FIXTURES_REQUIRED "shadercacheAppCold;shadercacheAppWarm" FIXTURES_SETUP shadercacheAppWarmSaved)
jah_gpu_row(shadercache.app.cleared SHIP CLASS app TIER document
         COMMAND env __GL_SHADER_DISK_CACHE_PATH=${_scdriver} $<TARGET_FILE:test_shader_cache_app> --cleared
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(shadercache.app.cleared PROPERTIES TIMEOUT 60 LABELS "shadercache"
    FIXTURES_REQUIRED "shadercacheAppCold;shadercacheAppWarm;shadercacheAppWarmSaved")
# shadercache.app.cold_gate_gap / .warm_gate_gap (SHADER-SYSTEM-1 7.0, the lead's ruling 2026-11-23: one row per proof) -
# THE GATE DRAWS WHAT THE EDITOR DRAWS, read from run 1's / run 2's kept numbers (cold-run.json / warm-run.json, each written
# before any law of its run): the editor's frames since the gate built no graphics permutation and no low-level pipeline
# the gate did not. NO LAUNCH, NO CARD: the same binary's --gap mode. Their own rows so the default floor's gap (the open's
# set: 7.1/7.3, declared) never fails a SETUP of the chain - ctest skipped .warm and .cleared behind a red .cold. A missing
# run file or field FAILS (gateGapLaw's control). Each requires its run's fixture: ordered after it, before the cleanup.
add_test(NAME shadercache.app.cold_gate_gap COMMAND test_shader_cache_app --gap cold
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(shadercache.app.cold_gate_gap PROPERTIES TIMEOUT 60 LABELS "shadercache"
    FIXTURES_REQUIRED shadercacheAppCold)
add_test(NAME shadercache.app.warm_gate_gap COMMAND test_shader_cache_app --gap warm
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(shadercache.app.warm_gate_gap PROPERTIES TIMEOUT 60 LABELS "shadercache"
    FIXTURES_REQUIRED shadercacheAppWarm)
# app.gate_core (SHADER-SYSTEM-1 stage 7.2) - THE STARTUP GATE IS THE CORE SET, read from run 1's kept numbers
# (cold-run.json: the app's own gate on a cold app cache, its driver cache primed): the five core steps in order, each
# ended on its predicate or its bound; the splash bar's values never fall and never read 0 while work remained; CONTROL:
# the steps compiled above 0. NO LAUNCH, NO CARD (the gap rows' pattern: .cold's boot is the live run).
add_test(NAME app.gate_core COMMAND test_shader_cache_app --gate-core WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(app.gate_core PROPERTIES TIMEOUT 60 LABELS "shadercache"
    FIXTURES_REQUIRED shadercacheAppCold)
jah_no_display(app.gate_core)
# app.window_at_once (SHADER-REDS-2, OPEN_REDS 0.9 "no row guards the splash's 1-s wait") - THE EDITOR SHOWS AT ONCE AFTER
# THE STARTUP GATE, read from run 1's kept numbers (cold-run.json): the main window was shown at the UI thread's first turn
# after the gate returned (app.asyncShaders().atGate.windowAtFirstTurn) - a wait between the gate and the show turns the loop
# first (QSplashScreen::finish's 1-s bound, REDS-C2 f763f003e); CONTROL: the probe ran. NO LAUNCH, NO CARD (the gap rows'
# pattern: .cold's boot is the live run).
add_test(NAME app.window_at_once COMMAND test_shader_cache_app --window-at-once WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(app.window_at_once PROPERTIES TIMEOUT 60 LABELS "shadercache"
    FIXTURES_REQUIRED shadercacheAppCold)
jah_no_display(app.window_at_once)
add_test(NAME shadercache.app.clean COMMAND test_shader_cache_app --clean WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(shadercache.app.clean PROPERTIES TIMEOUT 60 LABELS "shadercache"
    FIXTURES_CLEANUP "shadercacheAppCold;shadercacheAppWarm;shadercacheAppWarmSaved")
jah_no_display(shadercache.app.clean)
jah_no_display(shadercache.app.cold_gate_gap)
jah_no_display(shadercache.app.warm_gate_gap)
jah_ship_row(shadercache.app.clean)   # THE SHIP SET (TEST-CUT-1): the cleanup of two ship rows' fixtures
# shadercache.app.killed (SHADER-SYSTEM-1 stage 7a, call 9) - A FIRST LAUNCH KILLED RIGHT AFTER ITS GATE KEEPS WHAT THE GATE
# COMPILED: a wiped data root, SIGKILLed by the harness on the gate's last line, its cache directory read (the manifest,
# the microcode, the recipes). Its own home and its own driver cache (written by this row only), primed COLD like .cold's.
set(_scdriverkilled ${CMAKE_CURRENT_BINARY_DIR}/app-driver-cache-killed)
file(MAKE_DIRECTORY ${_scdriverkilled})
# FRAMES: the startup gate's frames of a cleared launch (measured 2026-11-22: 425 GI + 1,077 Basic + 438 World + its save's).
jah_gpu_row(shadercache.app.killed CLASS app TIER document FRAMES 2100
         COLD "a wiped data root is the subject (what the gate wrote before the kill) - its driver cache is its own, primed here"
         COMMAND env __GL_SHADER_DISK_CACHE_PATH=${_scdriverkilled} $<TARGET_FILE:test_shader_cache_app> --killed
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(shadercache.app.killed PROPERTIES TIMEOUT 60 LABELS "shadercache")

# shader.async_after_open (ASYNC-SHADERS-1): after a project is open, a new material and a tier
# change compile in the BACKGROUND — 0 UI-thread compiles, the placeholder in the presented
# frames, the pending count up then back to 0, the settled picture the warm launch's.
# THE COLD LAUNCH STARTS FROM THE STARTUP SEED (TESTING-SPEED-B3, the lead's verdict: the subject is the open's
# background compile, not the startup build): test_async_after_open.cpp's header. Its seed lives beside the home
# (e2e-async-after-open-seed/), made by the row when missing or stale. budget 40 s: the measurement — 1,325 frames,
# 33.1 s (load 6) / 34.8-36 s (load 10) at the tip (75 s quiet before). KEPT IN THE MERGE TIER over the 30 s rule (the
# lead, 2026-10-12): the background-compile guard is reached only when the shader service changes, and it is guarded
# nowhere else in the merge tier.
# THE SEED's KEY IS THE PASS KEY's TERMS (TEST-STREAMLINE-1 point 3): the app's src/app/startuppasskey.cpp compiled in (one
# definition of the key), the engine's media digest (linked) and the build's JAH_STARTUP_PASS_CODE_ID header
add_executable(test_async_after_open test_async_after_open.cpp ${CMAKE_SOURCE_DIR}/src/app/startuppasskey.cpp)
target_include_directories(test_async_after_open PRIVATE ${CMAKE_SOURCE_DIR}/src)
add_dependencies(test_async_after_open JahStartupPassId)
set_source_files_properties(test_async_after_open.cpp PROPERTIES OBJECT_DEPENDS "${JAH_STARTUP_PASS_HEADER}")
set_target_properties(test_async_after_open PROPERTIES CXX_STANDARD 17
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
target_link_libraries(test_async_after_open PRIVATE Qt6::Core Qt6::Gui JahshakaEngine)
set_target_properties(test_async_after_open PROPERTIES BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_async_after_open PRIVATE
    JAHSHAKA_TEST_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
    JAHSHAKA_BINARY="$<TARGET_FILE:${CMAKE_PROJECT_NAME}>"
    JAHSHAKA_OGRE_INSTALL="${OGRE_NEXT_PREFIX}")
# THE SEED, ITS OWN ROW (TOOLING-7 stage 2; the derivation in test_async_after_open.cpp's header): the startup build is
# not this row's subject, and a fresh tree (every ship tree) paid it inside the row — 64 s solo, over the minute. The
# seed row boots the SAME World Mode (the tier and features below) and quits, only when the seed is missing; the row
# requires it (a fixture chain: FIXTURES_SETUP + FIXTURES_REQUIRED + DEPENDS, so `-R shader.async_after_open` runs both).
# COLD (URGENT #122, HARNESS-4): the seed is a cache keyed on the shaders (its tree key) that only its own boot may make -
# the row's law needs the open's tier change to compile, and the shared app cache holds tier low - so every shader
# change made this row a 64-s boot at the 60-s cap (8B's check: 60.04 s, the row behind it NOT RUN). Declared COLD, the
# warm-up's cold-on boot runs `--seed` once uncapped with this test tier (scripts/warm-app-cache.sh) and the row finds
# the seed this tree's (0.03 s).
jah_gpu_row(shader.async_after_open.seed CLASS app TIER epic NEEDS photon bloom ssao smaa planar
         COLD "the startup seed is a cache keyed on the shaders that only this row's own boot may make"
         COMMAND test_async_after_open --seed
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(shader.async_after_open.seed PROPERTIES TIMEOUT 60 LABELS "shadercache"   # 6 x its solo 28.2 s
    FIXTURES_SETUP asyncAfterOpenSeed)
jah_gpu_row(shader.async_after_open CLASS app TIER epic NEEDS photon bloom ssao smaa planar COMMAND test_async_after_open
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(shader.async_after_open PROPERTIES TIMEOUT 60 LABELS "shadercache"
    FIXTURES_REQUIRED asyncAfterOpenSeed DEPENDS shader.async_after_open.seed)

# app.build_progress (SHADER-SYSTEM-1 stage 7.4b-1) - THE VERB app.buildProgress(prev), LIVE (scripts/e2e_build_progress.js
# says the laws): K = 8 new permutations in one frame on the background compiler open a Materials batch; every answer with
# its work in flight reads remaining >= 1 (and at least one does: not vacuous); its fraction never falls; gone one answer
# after done; CONTROL at rest: no set. The app's own door only (a test arm is never the app's: no slow-service door).
set(_bp_home ${CMAKE_CURRENT_BINARY_DIR}/e2e-home-build-progress)
file(MAKE_DIRECTORY ${_bp_home}/run)
# NEVER PROMOTED (NO_PROMOTE; the lead's ruling R1, 2026-11-29): its subject is the compile of its K permutations, and a
# promoted green run put them in the shared app cache - its next run requested none (red at its solo run). The row checks
# FIRST that none of them was cached (the batch's total of new requests is K) and fails with a named line if one was.
jah_gpu_row(app.build_progress WARM_HOME "${_bp_home}" CLASS app TIER low NEEDS NONE
         NO_PROMOTE "its subject is the compile of K permutations no other row draws: a promoted run caches them"
         FRAMES 661   # its BOUND: 60 to settle + at most kFrames (300) at rest + at most kFrames + 1 for the batch
         COMMAND $<TARGET_FILE:${CMAKE_PROJECT_NAME}> --script ${CMAKE_CURRENT_SOURCE_DIR}/scripts/e2e_build_progress.js
         WORKING_DIRECTORY ${_bp_home}/run)
set_tests_properties(app.build_progress PROPERTIES
    ENVIRONMENT "HOME=${_bp_home};JAHSHAKA_DATA_ROOT=${_bp_home}/.local/share/Jahshaka"
    TIMEOUT 60 LABELS "shadercache")
jah_tsan_blocked(app.build_progress)   # spawns the app: see jah_tsan_blocked
if(TEST app.build_progress)
    jah_fresh_home_fixture(app.build_progress.fresh_home buildProgressFreshHome "${_bp_home}" WARM LABELS "shadercache")
    set_property(TEST app.build_progress APPEND PROPERTY FIXTURES_REQUIRED buildProgressFreshHome)
endif()

# shadercache.startup_pass_key (TEST-STREAMLINE-1 point 3, CPU: no card, no app) - the startup pass's key and the seeds'
# tree key are WHAT DECIDES THE PASS's BYTES, never the Studio commit: the media digest by content (no path, no time), the
# key's three terms and nothing else, the code id's generator (a listed source and the engine's full id move it, an
# unlisted file does not), the build's list (test_async_after_open.cpp keySelfTest).
add_test(NAME shadercache.startup_pass_key COMMAND test_async_after_open --key-self-test)
set_tests_properties(shadercache.startup_pass_key PROPERTIES TIMEOUT 60 LABELS "shadercache")
jah_no_display(shadercache.startup_pass_key)
# shadercache.identity_print (SHADER-SYSTEM-1 stage 6a, CPU: no card, no display) - `Jahshaka --print-shader-identity` prints
# the startup pass's key with no device: its format, the build's ids, the media digest recomputed, the identity line =
# the record the gate writes (identity_print.py says the laws).
add_test(NAME shadercache.identity_print
         COMMAND ${Python3_EXECUTABLE} -I "${CMAKE_CURRENT_SOURCE_DIR}/identity_print.py"
                 "$<TARGET_FILE:${CMAKE_PROJECT_NAME}>" "$<$<TARGET_EXISTS:jahlab>:$<TARGET_FILE:jahlab>>" "${CMAKE_BINARY_DIR}")
set_tests_properties(shadercache.identity_print PROPERTIES TIMEOUT 60 LABELS "shadercache")
jah_no_display(shadercache.identity_print)
# what it reads of the build beyond the two binaries it is handed: the two generated id headers it compares, the staged media
# the binaries digest
jah_builds(JahshakaEngineBuildId JahStartupPassId JahshakaEngineMedia ROWS shadercache.identity_print)

# THE SHIPPED MICROCODE SEED (COLD-BOOT-1 S1; EngineConfig::shaderCacheSeedDir, <exe dir>/shadercache-seed): a build's
# own warm microcode layer, read only when a launch's cache holds none at this build's key, never written.
# shadercache.seed — the CONTRACT at the engine, every branch an engine cycle on real directories (test_shader_seed.cpp's
# header): off / made by scripts/shadercache/make-seed.sh / loaded (0 compiled) / unused / stale / corrupt / absent, the
# seed byte-identical after them all. 6 cycles x 3 frames.
add_executable(test_shader_seed test_shader_seed.cpp)
set_target_properties(test_shader_seed PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_shader_seed PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/"
    JAHSHAKA_TEST_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
target_link_libraries(test_shader_seed PRIVATE JahshakaEngine libzstd_static)   # (zstd: tests/support/shadercache_layer.h)
add_dependencies(test_shader_seed JahshakaEngineMedia)
jah_gpu_row(shadercache.seed CLASS engine FRAMES 18
         COLD "the seed and the cache are the subject — the suite states its own directories and attacks them"
         COMMAND test_shader_seed WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(shadercache.seed PROPERTIES TIMEOUT 60 LABELS "shadercache")
# shadercache.merge (WARM-SHARE-1 call 7, SHADER-SYSTEM-1 H2's case) - THE PROMOTION MERGES, live (test_shader_cache_merge.cpp
# says the law): each engine its own process - two warm disjoint sets on copies of one base cache, `jahlab
# --merge-shader-cache` joins them, a third boot of both sets on the merge compiles 0 in its frames; the control (the same
# boot on the unmerged cache) reads above zero. COLD: the caches are the subject.
add_executable(test_shader_cache_merge test_shader_cache_merge.cpp)
set_target_properties(test_shader_cache_merge PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_shader_cache_merge PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_shader_cache_merge PRIVATE JahshakaEngine)
add_dependencies(test_shader_cache_merge JahshakaEngineMedia jahlab)
jah_gpu_row(shadercache.merge CLASS engine FRAMES 15
         COLD "the caches are the subject - two warm disjoint sets, the merge, a third boot and its control on their own"
         COMMAND test_shader_cache_merge $<TARGET_FILE:jahlab> WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(shadercache.merge PROPERTIES TIMEOUT 60 LABELS "shadercache")
# shadercache.pipeline_guard (SHADER-SYSTEM-1 7.9) - THE PIPELINE CACHE's CRASH GUARD, live (test_pipeline_guard.cpp says
# the law): four boots on one cache directory, each its own process - prime, the control (nothing planted: accepted), a
# planted empty marker (guard, the microcode stood, the marker gone), the next boot (accepted). Its display is the one that
# wrote its blob (the driver's pipelineCacheUUID differs without one): never jah_no_display. COLD: the cache is the subject.
add_executable(test_pipeline_guard test_pipeline_guard.cpp)
set_target_properties(test_pipeline_guard PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_pipeline_guard PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_pipeline_guard PRIVATE JahshakaEngine)
add_dependencies(test_pipeline_guard JahshakaEngineMedia)
jah_gpu_row(shadercache.pipeline_guard CLASS engine FRAMES 12
         COLD "the cache is the subject - a marker planted beside its blob, four boots on its own directory"
         COMMAND test_pipeline_guard WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(shadercache.pipeline_guard PROPERTIES TIMEOUT 60 LABELS "shadercache")
# shadercache.merge_refusals (CPU: no card, no display) - the merge's union at the CLI and its REFUSALS: a corrupt input, a
# foreign identity, no cache, a layer that does not parse whole, the target's writer lock held - each leaving the target
# byte-identical (merge_refusals.py says the laws).
add_test(NAME shadercache.merge_refusals
         COMMAND ${Python3_EXECUTABLE} -I "${CMAKE_CURRENT_SOURCE_DIR}/merge_refusals.py" "$<TARGET_FILE:jahlab>"
                 "${CMAKE_SOURCE_DIR}/tests/support/shadercache_check.py"
                 "${CMAKE_SOURCE_DIR}/tests/support/shadercache_read.py")
set_tests_properties(shadercache.merge_refusals PROPERTIES TIMEOUT 60 LABELS "shadercache")
jah_no_display(shadercache.merge_refusals)
jah_builds(jahlab ROWS shadercache.merge_refusals)
# shadercache.replay_use (SHADER-SYSTEM-1, the use defect) — A REPLAY IS NO USE; A DRAW's FIRST FIND IS (replay_use.py says
# the laws): four jahengine boots - a Pbs floor and the voxel GI drawn, the same cache replayed with no frame, the same idle
# boot on an empty cache (what the view alone uses), the draw again - read engine.shaderCacheStats().microcodeUsedThisRun:
# the idle boot uses exactly what the empty-cache boot does, the second draw exactly what the first did.
jah_gpu_row(shadercache.replay_use CLASS engine FRAMES 18   # 2 x 8 drawn + each idle boot's 1 (its replay resolved)
         COLD "the cache is the subject - four boots on caches of its own, the first on an empty one compiles every program"
         COMMAND ${Python3_EXECUTABLE} -I "${CMAKE_CURRENT_SOURCE_DIR}/replay_use.py" $<TARGET_FILE:jahengine>
                 "${CMAKE_CURRENT_SOURCE_DIR}/script_replay_use_draw.js"
                 "${CMAKE_CURRENT_SOURCE_DIR}/script_replay_use_idle.js"
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(shadercache.replay_use PROPERTIES TIMEOUT 60 LABELS "shadercache")
jah_builds(jahengine ROWS shadercache.replay_use)
# shadercache.compressed (SHADER-SYSTEM-1 7.10) — OUR SHADER CACHE FILES ARE STORED COMPRESSED AND READ BACK WHOLE
# (compressed.py says the laws): three jahengine boots on one empty cache of the row's own - cold (it saves), warm (the
# round trip: microcode, hlms and compute loaded, nothing compiled; every compressed layer stored smaller than its raw
# size), and after one flipped byte in the stored microcode.cache (refused by name, cold once, its save whole again).
jah_gpu_row(shadercache.compressed CLASS engine FRAMES 24   # 3 boots x 8 drawn
         COLD "the cache is the subject - three boots on a cache of its own, the first on an empty one compiles every program"
         COMMAND ${Python3_EXECUTABLE} -I "${CMAKE_CURRENT_SOURCE_DIR}/compressed.py" $<TARGET_FILE:jahengine>
                 "${CMAKE_CURRENT_SOURCE_DIR}/script_compressed.js"
                 "${CMAKE_SOURCE_DIR}/tests/support/shadercache_read.py" "${CMAKE_SOURCE_DIR}/tests/support/shadercache_check.py"
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(shadercache.compressed PROPERTIES TIMEOUT 60 LABELS "shadercache")
jah_builds(jahengine ROWS shadercache.compressed)
# shadercache.corrupt_layer (SHADER-SYSTEM-1 7.10's red once) — A LAYER WHOSE COUNTS DISAGREE WITH ITS BYTES IS REFUSED,
# NEVER A HANG OR A CRASH (corrupt_layer.py says the laws): jahengine boots, each bounded, SPLIT BY PROOF into one chain
# on one cache's bytes (an engine row's class budget is 10 s): .cold (the setup) boots cold on an empty cache of its own
# and keeps it; .count (the microcode count raised, the microcode truncated mid-entry, an Hlms recipe count raised, the
# compute record count raised), .enum (an Hlms vertex element type no enumerator names) and .ceiling (a frame declaring
# 2^62 raw bytes) each boot on copies of it with ONE valid stored layer whose content lies - refused, the generation
# cold, each save whole again; .clean (the cleanup, no boot) removes the kept cache.
foreach(_part IN ITEMS cold count enum ceiling)
    if(_part STREQUAL "count")
        set(_frames 32)   # 4 boots x 8 drawn
    else()
        set(_frames 8)    # 1 boot x 8 drawn
    endif()
    jah_gpu_row(shadercache.corrupt_layer.${_part} CLASS engine FRAMES ${_frames}
             COLD "the cache is the subject - boots on caches of the chain's own, the first on an empty one compiles every program"
             COMMAND ${Python3_EXECUTABLE} -I "${CMAKE_CURRENT_SOURCE_DIR}/corrupt_layer.py" ${_part} $<TARGET_FILE:jahengine>
                     "${CMAKE_CURRENT_SOURCE_DIR}/script_compressed.js"
                     "${CMAKE_SOURCE_DIR}/tests/support/shadercache_read.py" "${CMAKE_SOURCE_DIR}/tests/support/shadercache_check.py"
             WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
    set_tests_properties(shadercache.corrupt_layer.${_part} PROPERTIES TIMEOUT 60 LABELS "shadercache")
    jah_builds(jahengine ROWS shadercache.corrupt_layer.${_part})
    if(_part STREQUAL "cold")
        set_tests_properties(shadercache.corrupt_layer.cold PROPERTIES FIXTURES_SETUP shadercacheCorruptLayer)
    else()
        set_tests_properties(shadercache.corrupt_layer.${_part} PROPERTIES FIXTURES_REQUIRED shadercacheCorruptLayer)
    endif()
endforeach()
add_test(NAME shadercache.corrupt_layer.clean
         COMMAND ${Python3_EXECUTABLE} -I "${CMAKE_CURRENT_SOURCE_DIR}/corrupt_layer.py" clean
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(shadercache.corrupt_layer.clean PROPERTIES TIMEOUT 60 LABELS "shadercache"
                     FIXTURES_CLEANUP shadercacheCorruptLayer)
jah_no_display(shadercache.corrupt_layer.clean)
jah_builds(none ROWS shadercache.corrupt_layer.clean)
# shadercache.seed_boot.twin + shadercache.seed_boot — THE ACCEPTANCE at the app (test_shader_seed_boot.cpp's header): a
# virgin data root and HOME on THE ONE WARM DRIVER CACHE the warm-up prepares (the lock's; never a cold one inside the cap:
# the lead's ruling P4), the shader cache cold (the twin, whose saved cache make-seed.sh turns into the seed) and seeded
# (glslang <= 5 % of the twin's count, the seed byte-identical after), the gate's wall and longest stall printed side by
# side. A FIXTURE PAIR: each launch is its own proof (COLD-BOOT-1 stage 1: ~15 s unseeded, ~9 s seeded, the driver warm).
# FRAMES: the B3 meter (spikes/testing-speed-b3/framecount) on the builder's first green run, 2026-10-25 — 446 / 445.
add_executable(test_shader_seed_boot test_shader_seed_boot.cpp)
set_target_properties(test_shader_seed_boot PROPERTIES CXX_STANDARD 17
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
target_link_libraries(test_shader_seed_boot PRIVATE Qt6::Core)
target_compile_definitions(test_shader_seed_boot PRIVATE
    JAHSHAKA_TEST_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
    JAHSHAKA_BINARY="$<TARGET_FILE:${CMAKE_PROJECT_NAME}>")
jah_gpu_row(shadercache.seed_boot.twin CLASS app TIER document FRAMES 446 COMMAND test_shader_seed_boot --twin
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(shadercache.seed_boot.twin PROPERTIES TIMEOUT 60 LABELS "shadercache"
    FIXTURES_SETUP shaderSeedBoot)
jah_gpu_row(shadercache.seed_boot CLASS app TIER document FRAMES 445 COMMAND test_shader_seed_boot
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(shadercache.seed_boot PROPERTIES TIMEOUT 60 LABELS "shadercache"
    FIXTURES_REQUIRED shaderSeedBoot DEPENDS shadercache.seed_boot.twin)

# shader.async_soak (archived: archive/tests/shader) (ASYNC-SHADERS-1): 50 applies while flying, a blocking render meeting a pending
# permutation, a scene switch mid-compile and a quit with compiles pending — validation layer on.
# STAGE-CLOSE (TESTING-SPEED-B3): the soak is the ship's; shader.async_after_open is the merge tier's guard of
# the background compile.

# FRAMES — THE FRAMES EACH ROW RENDERS (TESTING-SPEED-B3; SPECS/TESTING_SPEED_SPEC.md §2 A8): the test property
# JAHSHAKA_TEST_FRAMES, measured 2026-10-12 at the lane's tip by spikes/testing-speed-b3/framecount (an LD_PRELOAD meter of
# Ogre::Root::_fireFrameEnded, summed over the row's processes); 0 = a row that renders nothing. The two async rows
# re-counted 2026-10-20 by the same meter at TOOLING-7's split (the seed's boot-and-quit 463, the cold + warm launches
# 918 + 382). The shadercache.app split (HARNESS-4, 2026-10-29) counted by an LD_PRELOAD meter of
# Ogre::Root::_fireFrameEnded() rewritten per frame (the apps _Exit): cold 581 + warm 562, cleared 581 (the 976 of the
# whole row was a 2026-10-12 count of an older script set); cold 581 and warm 562 are their own rows since URGENT #136.
foreach(_row_frames
        "shader.async_after_open=1300"
        "shader.async_after_open.seed=463"
        "shadercache.app.cold=581"
        "shadercache.app.warm=562"
        "shadercache.app.warm_saved=562"   # (SHADER-REDS) .warm's launch: the same script on a warm home, the same gate - its pass runs at both
        "shadercache.app.cleared=581"
        )
    string(REPLACE "=" ";" _rf "${_row_frames}")
    list(GET _rf 0 _r)
    list(GET _rf 1 _n)
    if(TEST ${_r})
        set_tests_properties(${_r} PROPERTIES JAHSHAKA_TEST_FRAMES ${_n})
    endif()
endforeach()
