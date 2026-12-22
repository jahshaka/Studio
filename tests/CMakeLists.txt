# Headless test suites. No Qt, no app: each suite links exactly one library.
#
# THE ON-SCREEN SUITES' DISPLAY is a cache variable, not a literal. A handful of
# suites need a real window (the application self-tests, the WinIdChange one),
# and they used to pin ":0" — which on a developer machine means "the owner's
# live session": a parallel worktree build had no way to run its own gate
# without opening windows on somebody else's desktop. Configure with
# -DJAH_TEST_DISPLAY=:NN to point them at an Xvfb of your own.
#
# DEFAULT CHANGED 2026-09-06: empty = inherit ctest's own DISPLAY. The old ":0"
# default meant a plain `ctest` in ANY worktree opened windows on the owner's
# desktop no matter what DISPLAY the runner exported (three lanes hit it in one
# day — the per-test ENVIRONMENT pin overrides the process environment). An
# explicit value still pins; empty follows the environment, which is what every
# rig-run and every gate actually wants.
set(JAH_TEST_DISPLAY "" CACHE STRING
    "X display the on-screen test suites run on (Linux only; empty = inherit DISPLAY)")
if(JAH_TEST_DISPLAY STREQUAL "")
    set(JAH_TEST_DISPLAY_ENV "")
else()
    set(JAH_TEST_DISPLAY_ENV "DISPLAY=${JAH_TEST_DISPLAY};")
endif()

# EVERY TEST BOOTS THE DESKTOP ROUTE UNLESS IT SAYS OTHERWISE (VR-SETTING-1). The
# app's "Start in VR" preference is ON by default, so an app launched by a test
# with a fresh data root would ask the OpenXR runtime for its boot. This walk runs
# ONCE, after every directory below has registered its tests, and appends
# JAHSHAKA_VR=0 to each test's ENVIRONMENT — the one place, so no suite's own
# ENVIRONMENT line (which REPLACES the property) can forget it. A VR suite passes
# `--vr`, which wins over the environment (CliOptions::resolveVr). A test that
# names JAHSHAKA_VR itself is left alone: `JAHSHAKA_VR=` (empty) is how
# app.start_in_vr (archived: archive/tests/app) lets the preference decide.
function(_jah_vr_off_walk dir)
    get_property(_tests DIRECTORY "${dir}" PROPERTY TESTS)
    foreach(_t IN LISTS _tests)
        get_property(_env TEST "${_t}" DIRECTORY "${dir}" PROPERTY ENVIRONMENT)
        if(NOT _env MATCHES "(^|;)JAHSHAKA_VR=")
            set_property(TEST "${_t}" DIRECTORY "${dir}" APPEND PROPERTY ENVIRONMENT "JAHSHAKA_VR=0")
        endif()
    endforeach()
    get_property(_subs DIRECTORY "${dir}" PROPERTY SUBDIRECTORIES)
    foreach(_s IN LISTS _subs)
        _jah_vr_off_walk("${_s}")
    endforeach()
endfunction()
if(CMAKE_VERSION VERSION_LESS 3.28)
    message(FATAL_ERROR "tests/: CMake 3.28+ is needed (set_property(TEST ... DIRECTORY), the JAHSHAKA_VR=0 walk)")
endif()
cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL _jah_vr_off_walk "${CMAKE_CURRENT_SOURCE_DIR}")

# A RED HOME KEEPS ITS SHADER CACHE ONLY WHERE THE CACHE IS THE SUBJECT (TEST-STREAMLINE-1 1f; irisgl/tests/support/fresh_home.sh's
# red path, scripts/gate_runlog.py prune_evidence): JAH_EVIDENCE_CACHE=keep for the rows labelled `shadercache` and the rows
# registered COLD; every other red home sheds its cache (its manifest kept). The same deferred walk as the VR one.
function(_jah_evidence_cache_walk dir)
    get_property(_cold GLOBAL PROPERTY JAH_COLD_ROWS)
    set(_cold_names "")
    foreach(_l IN LISTS _cold)
        string(REGEX REPLACE "\t.*$" "" _n "${_l}")
        list(APPEND _cold_names "${_n}")
    endforeach()
    get_property(_tests DIRECTORY "${dir}" PROPERTY TESTS)
    foreach(_t IN LISTS _tests)
        get_property(_lab TEST "${_t}" DIRECTORY "${dir}" PROPERTY LABELS)
        if("shadercache" IN_LIST _lab OR _t IN_LIST _cold_names)
            set_property(TEST "${_t}" DIRECTORY "${dir}" APPEND PROPERTY ENVIRONMENT "JAH_EVIDENCE_CACHE=keep")
        endif()
    endforeach()
    get_property(_subs DIRECTORY "${dir}" PROPERTY SUBDIRECTORIES)
    foreach(_s IN LISTS _subs)
        _jah_evidence_cache_walk("${_s}")
    endforeach()
endfunction()
cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL _jah_evidence_cache_walk "${CMAKE_CURRENT_SOURCE_DIR}")

# THE COVERAGE BUILD's ROWS EACH WRITE THEIR OWN PROFILE (TEST-STREAMLINE-1 stage 2; JAH_COVERAGE, the root CMakeLists.txt):
# GCOV_PREFIX=<build>/coverage/rows/<row> (GCOV_PREFIX_STRIP=0: the build's absolute object paths under it), so one row's
# counters never merge into another's; scripts/coverage_map.py collect reads them into the map. Off in every other build.
if(JAH_COVERAGE)
    function(_jah_coverage_walk dir)
        get_property(_tests DIRECTORY "${dir}" PROPERTY TESTS)
        foreach(_t IN LISTS _tests)
            set_property(TEST "${_t}" DIRECTORY "${dir}" APPEND PROPERTY ENVIRONMENT
                         "GCOV_PREFIX=${CMAKE_BINARY_DIR}/coverage/rows/${_t}" "GCOV_PREFIX_STRIP=0")
        endforeach()
        get_property(_subs DIRECTORY "${dir}" PROPERTY SUBDIRECTORIES)
        foreach(_s IN LISTS _subs)
            _jah_coverage_walk("${_s}")
        endforeach()
    endfunction()
    cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL _jah_coverage_walk "${CMAKE_CURRENT_SOURCE_DIR}")
endif()

# THE TIMEOUT (TEST-STREAMLINE-1 5d; the old 6x-with-a-120-s-floor policy, its contention class and its exceptions -
# cameras.e2e, scripting.e2e.space_switch / .sun_light and others no longer registered - deleted): EVERY ROW IS CAPPED AT
# 60 s (CLAUDE.md Testing, the owner's law of 2026-10-20; DOCS/CODING_RULES.md §5): a TIMEOUT of at most 60 on every row and
# no run bound past it (source.timeout_cap), a price of at most 60 s (the build server's price step). A row that needs more is
# rebuilt to the frames its law needs or split by proof, never given a longer TIMEOUT.

# WHITE-BOX IMPORTER SUITES. assimp is IrisGL's PRIVATE dependency (ENGINEERING
# DEBT L4, 2026-09-10): nothing that links libIrisGL sees its headers or its
# symbols. The handful of suites that deliberately drive the vendored importer
# itself — asserting what assimp hands over (a patch regression, a raw-vs-preset
# comparison, the tps a clip file reports) before asserting what IrisGL makes of
# it — declare that here, explicitly, one line per target. A suite that only
# needs "a parsed model" goes through iris::SceneSource and needs nothing.
function(jah_links_assimp _t)
    target_include_directories(${_t} PRIVATE
        ${CMAKE_SOURCE_DIR}/irisgl/thirdparty/assimp/include
        ${CMAKE_BINARY_DIR}/irisgl/thirdparty/assimp/include)
    target_link_libraries(${_t} PRIVATE assimp)
endfunction()

# THE FIXTURE PARSE (SHIPPED-BAKES-1): assimp is import-time only, so the
# "parse a file into iris::Meshes" helper is test support, not IrisGL —
# tests/support/testmesh.cpp, in this static library. Every suite whose sources
# include support/testmesh.h is linked to it automatically at the end of this
# file (jah_link_testmesh_users), so a new suite needs no line of its own.
add_library(jah_testmesh STATIC ${CMAKE_CURRENT_SOURCE_DIR}/support/testmesh.cpp)
set_target_properties(jah_testmesh PROPERTIES AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 POSITION_INDEPENDENT_CODE ON)
target_include_directories(jah_testmesh PRIVATE
    ${CMAKE_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/irisgl)
jah_links_assimp(jah_testmesh)
target_link_libraries(jah_testmesh PUBLIC IrisGL Qt6::Core)

# THE MEASURING ROWS (TESTING-SIMPLE; DOCS/PROCESS.md, Testing). A suite that measures TIME or GPU BUDGET prints a number
# that reads as a red when anything else shares the GPU with it: these suites — and only these — are REGISTERED THROUGH
# scripts/gpu-exclusive.sh (the one lock on the card) on all its slots, and carry the label `measure`: they run at the
# sprint's ship only, alone on the card, and are never served. A suite joins the list by a verdict, never by convenience.
set(JAH_GPU_EXCLUSIVE_SUITES
    # (TEST-CUT-1: the list is the ship set's measuring rows; the rest were archived with their rows)
    archive.responsive.timing.roundtrip
    archive.responsive.timing.lifecycle
    scripting.e2e.editor_controls.timing
    # TESTING-CLEANUP-2 P10f: the recorder's millisecond bars (the count and the bar in one row since the pool went).
    capture.first_recording.timing
    # D1-SCALE-FIXTURES: the scale world's timed walls — scale.cpu_walks is the scale prefix's ship row.
    scale.cpu_walks
    # ATOM-TESTS-BACK-1 stage 5, the lead's verdict 2026-11-22: the LONG measure row that reads GPU time (a row timing the
    # card beside another GPU user measures the other user).
    scale.cut_cost
)
# THE REGISTRATION FAMILY (WORKSPACE-CLEANUP 4B.5): jah_gpu_row and every other registration function and variable both suites use,
# in the engine suite's cmake/rows.cmake. The row harness it names is this repo's scripts/.
set(JAH_HARNESS_DIR "${CMAKE_SOURCE_DIR}/scripts")
include(${CMAKE_SOURCE_DIR}/irisgl/tests/cmake/rows.cmake)

# THE POOLS (lane SUITE-POOL-1; SPECS/audits/SUITE_REDUNDANCY_AUDIT_2026-09-27.md §5; the
# developer's read is docs/TESTING.md). The app runs ONE script per `--script` process, and a
# boot costs ~14 s engine-up on a cold cache (every gate after a rebuild), ~5.5 s warm, ~3.2 s
# headless — so a family of N verb suites paid N boots, and app suites were 77 % of the gate.
# A POOL is ONE ctest row, `pool.<pool>`, whose ONE process runs the family's scripts as named
# ARMS (`Jahshaka --scripts … --pool <pool>`, src/app/cli/scriptrunner.cpp): every arm starts in
# a fresh JavaScript realm; after every arm, green or red, the pool's baseline is restored (its
# BASELINE script, then the window's size, the project closed through `project.close`, the
# deferred deletes), so a later arm starts with NO project open and opens or creates what it
# needs. The driver (tests/support/run_pool.py) prints each arm's final `ARM <pool>.<arm>
# PASS|FAIL|CRASH|TIMEOUT <ms>` once the baseline behind it held; a dead or hung process is the
# CRASH/TIMEOUT of the arm that was running — or of the arm just before, when it died in the
# baseline — and the driver restarts and continues from the next arm. The row is red iff an arm is; its last lines name every arm's verdict;
# `JAH_POOL_ARMS=<pool>.<arm> ctest -R '^pool\.<pool>$'` is the solo retry of one arm.
#
#   jah_pool_arm(<pool> <arm> <script> <seconds> [HEADLESS] [FIRST])
#       — one arm, declared WHERE ITS SUITE'S COMMENT LIVES (the comment says what it claims).
#         Arms run in declaration order; FIRST puts the one arm whose claim is about the
#         PROCESS ("the Player page has never been shown") before every other (one per pool).
#   jah_add_pool(<pool> [HEADLESS] [TIER <tier> NEEDS <features…>|NONE] [CLASS app|vr] [BASELINE <script>] [LABELS <label…>]
#                [ENV <k=v…>] [LAUNCHER <cmd…>] [APP_ARGS <arg…>] [PROPS <property value…>])
#       — the row, after its arms (in the family's CMakeLists, so gate-scope's "a file under
#         tests/<dir>/ selects that dir's rows" keeps holding; an arm declared in another directory
#         is that directory's too: gate-scope's by_dir, TEST-COST-1 B1). LAUNCHER runs the driver inside
#         a fixture process (tests/vr/run_vr_app.sh --launch: a Monado runtime for the pool's
#         life); APP_ARGS are latched by every process the pool starts (--vr); PROPS are extra
#         ctest properties (a RESOURCE_LOCK, a SKIP_RETURN_CODE). BASELINE is a script the app
#         runs after EVERY arm, green or red (--pool-baseline): what the family's arms change in
#         the process and cannot put back on a red path.
#         TIER + NEEDS (TEST-TIER-1, TEST-NEEDS-1; irisgl/tests/cmake/test_boot.cmake) are
#         REQUIRED on an engine-up pool: every process the pool starts boots that World Mode
#         (JAHSHAKA_TEST_TIER: every scene it binds, new or opened, the window 1280x720 —
#         services/testtier.h) with only the NEEDS features on (JAHSHAKA_TEST_NEEDS; NONE =
#         no arm reads a picture). The declaration is the UNION of what the pool's arms claim:
#         an arm whose claim needs a feature the pool does not keep MOVES to a pool that keeps
#         it, never the other way. A headless pool has no chain and takes neither. The
#         declaration is readable as the GLOBAL property JAH_POOL_<pool>_TIER
#         ("<tier> <needs…>" | headless).
#
# <seconds> is the arm's MEASURED time INSIDE its pool (whole seconds, rounded up — the pool's
# `ARM … <ms>` lines are the measurement). THE BUDGETS ARE DERIVED, NEVER TYPED: an arm is
# killed past 6x its measured time (never under 30 s), and the row's TIMEOUT is the sum of the
# arms' budgets plus one boot budget (300 s). A slower arm is re-measured, never re-budgeted.
# The home is fresh every run (fresh_home.sh --warm, as a one-script row); the arms SHARE it, so
# an arm never asserts on what another arm left behind — each pool was proved arm by arm against
# its solo suites before they were deleted (spikes/suite-pool-1/).
#
# THE RULE FOR A NEW TEST (docs/TESTING_GATE.md §8): a lane adds an ARM to its family's pool —
# a script and one jah_pool_arm line. A ROW of its own only for a new fixture or a process
# switch: a fresh home as the claim, an environment variable or flag the process latches at boot
# (--vr, --script-live, JAHSHAKA_TEST_NO_EDITOR_BOOT…), a GPU-lock timing,
# a private display, or a crash-class churn.
set(JAH_RUN_POOL "${CMAKE_SOURCE_DIR}/tests/support/run_pool.py")
set(JAH_POOL_BOOT_BUDGET 300)
function(jah_pool_arm pool arm script secs)
    cmake_parse_arguments(A "HEADLESS;FIRST" "" "" ${ARGN})
    if(NOT secs MATCHES "^[0-9]+$")
        message(FATAL_ERROR "jah_pool_arm(${pool} ${arm}): seconds '${secs}' is not a whole number")
    endif()
    if(NOT EXISTS "${script}")
        message(FATAL_ERROR "jah_pool_arm(${pool} ${arm}): no script at ${script}")
    endif()
    get_property(_names GLOBAL PROPERTY JAH_POOL_${pool}_NAMES)
    if("${arm}" IN_LIST _names)
        message(FATAL_ERROR "jah_pool_arm(${pool} ${arm}): the arm is declared twice")
    endif()
    get_property(_done GLOBAL PROPERTY JAH_POOL_${pool}_ADDED)
    if(_done)
        message(FATAL_ERROR "jah_pool_arm(${pool} ${arm}): declared after jah_add_pool(${pool})")
    endif()
    set(_mode engine)
    if(A_HEADLESS)
        set(_mode headless)
    endif()
    set_property(GLOBAL APPEND PROPERTY JAH_POOL_${pool}_NAMES "${arm}")
    if(A_FIRST)
        get_property(_first GLOBAL PROPERTY JAH_POOL_${pool}_FIRST)
        if(_first)
            message(FATAL_ERROR "jah_pool_arm(${pool} ${arm}): ${_first} is already the pool's FIRST arm")
        endif()
        set_property(GLOBAL PROPERTY JAH_POOL_${pool}_FIRST "${arm}")
        get_property(_arms GLOBAL PROPERTY JAH_POOL_${pool}_ARMS)
        list(PREPEND _arms "${arm}|${script}|${secs}|${_mode}")
        set_property(GLOBAL PROPERTY JAH_POOL_${pool}_ARMS "${_arms}")
    else()
        set_property(GLOBAL APPEND PROPERTY JAH_POOL_${pool}_ARMS "${arm}|${script}|${secs}|${_mode}")
    endif()
endfunction()

function(jah_add_pool pool)
    cmake_parse_arguments(P "HEADLESS;TEST_WINDOW" "BASELINE;CLASS;TIER;NEEDS_WHY" "NEEDS;LABELS;ENV;LAUNCHER;APP_ARGS;PROPS;DATA" ${ARGN})
    get_property(_arms GLOBAL PROPERTY JAH_POOL_${pool}_ARMS)
    if(NOT _arms)
        message(FATAL_ERROR "jah_add_pool(${pool}): no jah_pool_arm(${pool} …) before it")
    endif()
    set(_want engine)
    set(_modeflag)
    # THE CARD'S SLOTS: a pool takes its class's slots for its whole run (irisgl/tests/cmake/test_boot.cmake). A HEADLESS pool
    # boots the NULL render system and takes none. CLASS defaults to app; a VR pool says `CLASS vr`.
    if(NOT P_CLASS)
        set(P_CLASS app)
    endif()
    set(_tier headless)
    set(_vram 0)
    if(P_HEADLESS)
        set(_want headless)
        set(_modeflag --headless)
        if(P_TIER OR P_NEEDS)
            message(FATAL_ERROR "jah_add_pool(${pool}): a HEADLESS pool has no chain and takes no TIER/NEEDS")
        endif()
    else()
        jah_test_boot_check("jah_add_pool(${pool})" "${P_TIER}" ${P_NEEDS})
        jah_card_slots(${P_CLASS} _vram TIER "${P_TIER}" NEEDS ${P_NEEDS})
        string(REPLACE ";" " " _tier "${P_TIER};${P_NEEDS}")
    endif()
    set(_home ${CMAKE_CURRENT_BINARY_DIR}/pool-home-${pool})
    file(MAKE_DIRECTORY ${_home}/run)
    set(_args)
    set(_timeout ${JAH_POOL_BOOT_BUDGET})
    set(_cost 0)
    foreach(_entry IN LISTS _arms)
        string(REPLACE "|" ";" _f "${_entry}")
        list(GET _f 0 _arm)
        list(GET _f 1 _script)
        list(GET _f 2 _secs)
        list(GET _f 3 _mode)
        if(NOT _mode STREQUAL _want)
            message(FATAL_ERROR "jah_add_pool(${pool}): arm ${_arm} is ${_mode}, the pool is ${_want}")
        endif()
        math(EXPR _budget "${_secs} * 6")
        if(_budget LESS 30)
            set(_budget 30)
        endif()
        math(EXPR _timeout "${_timeout} + ${_budget}")
        math(EXPR _cost "${_cost} + ${_secs}")
        list(APPEND _args --arm ${_arm} ${_script} ${_budget})
    endforeach()
    if(_timeout GREATER 60)   # EVERY TEST IS CAPPED AT 60 s (URGENT #48): the pool's whole run, its arms' budgets inside it
        set(_timeout 60)
    endif()
    set(_env "HOME=${_home}" "JAHSHAKA_DATA_ROOT=${_home}/.local/share/Jahshaka" ${P_ENV})
    list(REMOVE_ITEM _env "")
    set(_baseline)
    if(P_BASELINE)
        if(NOT EXISTS "${P_BASELINE}")
            message(FATAL_ERROR "jah_add_pool(${pool}): no BASELINE script at ${P_BASELINE}")
        endif()
        set(_baseline --baseline ${P_BASELINE})
    endif()
    set(_appargs)
    if(P_APP_ARGS)
        set(_appargs -- ${P_APP_ARGS})
    endif()
    add_test(NAME pool.${pool}
             COMMAND sh ${JAH_FRESH_HOME} --warm ${_home} -- ${P_LAUNCHER}
                     ${Python3_EXECUTABLE} ${JAH_RUN_POOL} --pool ${pool}
                     --app $<TARGET_FILE:${CMAKE_PROJECT_NAME}> ${_modeflag}
                     --boot-budget ${JAH_POOL_BOOT_BUDGET}
                     ${_baseline} ${_args} ${_appargs}
             WORKING_DIRECTORY ${_home}/run)
    set_tests_properties(pool.${pool} PROPERTIES
        ENVIRONMENT "${_env}"
        LABELS "pool;${P_LABELS}"
        TIMEOUT ${_timeout}
        COST ${_cost})
    if(P_PROPS)
        set_tests_properties(pool.${pool} PROPERTIES ${P_PROPS})
    endif()
    if(P_HEADLESS)
        _jah_data(pool.${pool} headless ${P_DATA})
    else()
        _jah_data(pool.${pool} ${P_CLASS} ${P_DATA})
    endif()
    set_property(GLOBAL PROPERTY JAH_POOL_${pool}_ADDED TRUE)
    set_property(GLOBAL PROPERTY JAH_POOL_${pool}_TIER "${_tier}")
    if(NOT P_HEADLESS)
        _jah_vram_register(pool.${pool} ${P_CLASS} ${_vram})
        _jah_test_boot_register(pool.${pool} "${P_TIER}" "${P_NEEDS_WHY}" "${P_TEST_WINDOW}" ${P_NEEDS})
    endif()
endfunction()

# THE SEED TEMPLATE's KEY INPUTS (TEST-STREAMLINE-1 3a item 5 + its audit F4): EVERYTHING that decides what a seeded
# library holds, listed in <build>/tests/seed-key-inputs.txt for irisgl/tests/support/seed_home.sh, which hashes the files' CONTENT
# when it is asked (so an edit moves the key at once, no re-configure needed for a file's bytes):
#   producer  irisgl's JAHSHAKA_MESH_BAKE_PRODUCER_ID - the bake producer: kFormatVersion's file and every bake-producing
#             source by content (DOCS/traps/ENGINE.md "THE BAKE KEY");
#   git       the assimp pin (its submodule's HEAD) - the importer the seed's parse runs;
#   file      the 17 shipped source meshes (read from the seed table src/data/primitives.h, ":/x" shipping as "app/x"),
#             the seed table itself, the seed and import code, the library DB's schema, and the assimp patch stack.
# The LIST is configure-time (primitives.h is a configure dependency, so a new seed row re-lists); the bytes are live.
get_property(_jah_bake_key GLOBAL PROPERTY JAH_MESH_BAKE_PRODUCER_ID)
if(NOT _jah_bake_key)
    message(FATAL_ERROR "tests: irisgl published no JAH_MESH_BAKE_PRODUCER_ID (irisgl/CMakeLists.txt) - the seed template needs it")
endif()
file(READ "${CMAKE_SOURCE_DIR}/src/data/primitives.h" _jah_prims)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/src/data/primitives.h")
string(REGEX MATCHALL "\"(:/|app/)[^\"]+\\.(obj|fbx|glb|gltf|dae)\"" _jah_meshes "${_jah_prims}")
set(_jah_seed_inputs "root ${CMAKE_SOURCE_DIR}\nproducer ${_jah_bake_key}\ngit irisgl/thirdparty/assimp\n")
set(_jah_seed_n 0)
foreach(_m IN LISTS _jah_meshes)
    string(REPLACE "\"" "" _m "${_m}")
    string(REGEX REPLACE "^:/" "app/" _m "${_m}")
    if(NOT EXISTS "${CMAKE_SOURCE_DIR}/${_m}")
        message(FATAL_ERROR "tests: the seed table names ${_m}, which is not in the source tree")
    endif()
    string(APPEND _jah_seed_inputs "file ${_m}\n")
    math(EXPR _jah_seed_n "${_jah_seed_n} + 1")
endforeach()
file(GLOB _jah_assimp_patches RELATIVE "${CMAKE_SOURCE_DIR}" "${CMAKE_SOURCE_DIR}/irisgl/thirdparty/assimp-patches/*.patch")
list(SORT _jah_assimp_patches)
foreach(_f src/data/primitives.h src/services/primitiveseed.cpp src/services/primitiveassets.cpp src/services/primitiveassets.h
           src/services/import/assetimportservice.cpp src/data/database/casschema.h src/data/database/database.cpp
           src/services/librarygeneration.cpp src/services/librarygeneration.h ${_jah_assimp_patches})
    string(APPEND _jah_seed_inputs "file ${_f}\n")
endforeach()
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/seed-key-inputs.txt" CONTENT "${_jah_seed_inputs}" @ONLY)
file(REMOVE "${CMAKE_CURRENT_BINARY_DIR}/bake-key.txt")   # (its single-input predecessor, deleted)

# THE HEADLESS HOST's SWITCH (TEST-STREAMLINE-1 stage 3a item 3; ON where card block B proved it, 2026-11-03). The scriptable
# headless host (`--headless --render-offscreen`: the offscreen platform, the engine on Vulkan, the editor viewport a presented
# stand-in - src/bridge/renderroute.h) runs a verbs-only app row with no window and no UI.
#   JAH_HOST_ROWS   rows whose app command takes JAH_HOST_ARGS (each registration asks jah_host_args). B1 (spikes/test-streamline-1/
#                   card/B1-compare.txt): each row run as an app row and as a host row, solo, warm - the SAME verdict and the
#                   same ok:/FAIL:/LAW lines to the character for these four; their walls 28.71 -> 13.44, 4.99 -> 3.90, 19.31 ->
#                   8.37, 7.60 -> 5.88 s. ON SINCE RED (a) (the host's screen is the rig's: clioptions.cpp,
#                   app/platform/host-screen.json): hdr.bloom_showroom, scene.reopen_fidelity, scripting.e2e.world_stillness -
#                   off before it (the host's 800x800 offscreen screen gave a 1265x800 window and a 733x291 view: no-band worst
#                   0 vs 1, the ground 26,27,29 vs 26,26,29, the teleport window 522,060 vs 213,303 px); re-run both ways
#                   2026-11-03 (spikes/test-streamline-1/157/hostrows/), warm, solo: the same verdicts and ok:/LAW lines,
#                   per-run data apart (a guid, a capture's timestamped path, the GPU-ms cost line); walls 12.84 -> 9.13,
#                   22.06 -> 9.86, 23.84 -> 13.35 s.
#   THE HOST POOLS  pools of host rows, ONE process for their arms (jah_add_pool APP_ARGS ${JAH_HOST_ARGS}): pool.host_low,
#                   pool.host_epic, pool.host_document. B2 (the clean-state law, tests/support/clean_state.py --warm, forward and
#                   reversed: each arm first once = alone): host_low HOLDS (pool 6.49 s against its two rows' 21.79 s). host_epic
#                   VIOLATED at block B (paused_shot's play time after editor.frame(37) was the wall's - t 0.350 / 0.367 / 1.100
#                   by order and form) until red (b) (ba38b6234: a lockstep frame is one grid step); RE-RUN 2026-11-04 (TE7,
#                   card/te7/b2-host_epic.out, warm, :74): HOLDS forward and reversed - paused_shot t 0.6166666746139526 (37/60),
#                   at rest in 261 / stopped in 80 frames, 0 px over a code; change_then_shot at rest in 63 frames - identical
#                   lines in both orders; arms 1.98 / 1.95 s and 3.02 / 2.97 s. (Their ON/OFF switch, JAH_HOST_POOLS and
#                   jah_host_pooled, is deleted with its dead single-row branches: TEST-COST-1 B1.)
# The shell-wrapped rows (atom.pass_table, shadow.cutout_caster, scripting.e2e.perf_capture_frames, log.engine,
# material.live_roundtrip.*) stay as they are.
#   (TEST-COST-1 B1: perf.offscreen_isolation and the three scene.reopen_fidelity rows are host POOL arms now -
#   pool.host_low, pool.host_document; scripting.e2e.world_stillness and picture.advances_nothing are host ROWS: the
#   clean-state law at pool.host_epic found their printed numbers moving with the process's history.)
set(JAH_HOST_ROWS gi.one_writer hdr.bloom_showroom scripting.e2e.world_stillness picture.advances_nothing)
set(JAH_HOST_ARGS --headless --render-offscreen)
# jah_host_args(<row> <var>): <var> = JAH_HOST_ARGS when <row> runs on the host, else empty (its command unchanged).
function(jah_host_args row var)
    if(row IN_LIST JAH_HOST_ROWS)
        set(${var} ${JAH_HOST_ARGS} PARENT_SCOPE)
    else()
        set(${var} "" PARENT_SCOPE)
    endif()
endfunction()

# THE ENGINE SUITE: irisgl/tests, its binary directory <build>/tests/irisgl
add_subdirectory(${CMAKE_SOURCE_DIR}/irisgl/tests ${CMAKE_CURRENT_BINARY_DIR}/irisgl)
add_subdirectory(engine)
add_subdirectory(document)
add_subdirectory(math)
add_subdirectory(core)
add_subdirectory(mirror)
add_subdirectory(particles)
add_subdirectory(picking)
add_subdirectory(app)
add_subdirectory(gizmo)
add_subdirectory(thumbnails)
add_subdirectory(previews)
add_subdirectory(player)
add_subdirectory(skeletal)
add_subdirectory(gi)
add_subdirectory(compute)
add_subdirectory(atom)
# jahlab, the engine-only harness (LAB-1, irisgl/lab): its boot + bake-cache law and its one command parser.
add_subdirectory(lab)
add_subdirectory(lights)
add_subdirectory(shadow)
add_subdirectory(planar)
add_subdirectory(ssr)
add_subdirectory(rtreflect)
add_subdirectory(reference)     # the referee's rows (PHOTON-REBUILD S0): a picture judged against a converged reference
add_subdirectory(hdr)
add_subdirectory(defaults)
add_subdirectory(sky)
add_subdirectory(looks)
add_subdirectory(distortion)
add_subdirectory(assets)
add_subdirectory(materialpreview)
add_subdirectory(materialbundle)
add_subdirectory(db)            # the library's SQLite layer (src/data/db/, NOQT-DATABASE-1)
add_subdirectory(desktops)
add_subdirectory(drawers)
add_subdirectory(assettray)
add_subdirectory(audiopeaks)
add_subdirectory(scripting)
add_subdirectory(capture)
add_subdirectory(api)
add_subdirectory(reopen)
add_subdirectory(services)
add_subdirectory(perf)
add_subdirectory(commands)
add_subdirectory(shortcuts)
add_subdirectory(settings)
add_subdirectory(shell)
add_subdirectory(input)
add_subdirectory(mcp)
add_subdirectory(claudechat)
add_subdirectory(theme)
add_subdirectory(export)
add_subdirectory(importer)
add_subdirectory(meshbake)
add_subdirectory(importasync)
add_subdirectory(openasync)
add_subdirectory(archiveasync)
# The project's doors (STUDIO-HYGIENE-1): what the open, the import and the save accept and refuse.
add_subdirectory(projectdoors)
add_subdirectory(avatar)        # the avatar FIXTURES only (beta_mannequin.dae: avatar.responsive, scripting.e2e.one_asset read it)
add_subdirectory(avatarasync)
add_subdirectory(ui)
# The shipped sample scenes on a VIRGIN HOME, one test each — the owner's
# post-wipe first run (samples.cleanstart.*).
add_subdirectory(samples)
# The shader cache's container (SHADER_CACHE_SPEC §4.5). AFTER tests/engine:
# it reuses that directory's JAHSHAKA_ASAN option and its sanitised backend.
add_subdirectory(shadercache)
# Scene cameras (CAMERAS_SPEC phase 1): the document half, the play-routing
# seam in pixels, and the verb + round-trip e2e.
add_subdirectory(cameras)
# Sockets (CAMERAS_SPEC §5 / phase 4, owner decision D9): the socket maths and
# the avatar bone-name table, the whole engine-pose -> socket -> pixels chain,
# and the verbs + round trip in the real binary.
add_subdirectory(sockets)
# THREADING ADOPTION (SPECS/THREADING_ADOPTION_SPEC.md): the frame loop's
# scene gate and the staging-manager race it closes.
add_subdirectory(threading)
# LOD-RACE-1: LodStrategy::lodSet and the ObjectMemoryManager's padding slots (pure OgreMain).
add_subdirectory(lod)
# The scene-graph BENCHMARK GATE (SCENEGRAPH_SPEC §6) — the measurement suite
# that exists BEFORE the swap, so v1 has a recorded baseline to be judged
# against. Labels `stage-close;quiet-box`: minutes, not seconds; the MERGE tier skips it.
add_subdirectory(benchmarks)
# THE SCALE SUITES (lane D1-SCALE-FIXTURES): phase E's measuring stick — one
# `scale.*` suite per wall W1-W14, label `scale-target` (printed, never gating).
# AFTER tests/atom: the world reads that directory's configure-time model extraction.
add_subdirectory(scale)
# The session log (SPECS/SESSION_LOG_SPEC.md): log.core (archived: archive/tests/log) (the sink, no display),
# log.events (archived: archive/tests/log) (verbs + event markers, real binary), log.engine (the Ogre
# listener + device rows) and log.perf (the periodic sampler).
add_subdirectory(log)
# Source-hygiene gates (no binary, no display): source.no_glsl_path guards the
# HLMS_ADOPTION P3 deletion of the document-side GLSL load path.
add_subdirectory(hygiene)
# GENERATED SHADER PIECES (HLMS_ADOPTION P5): the backend mechanism the shader
# graph's emitter targets, and the emitter's own gates.
add_subdirectory(pieces)
# VR phase 1a's external-device route (SPECS/VR_SPEC.md §5/§6). Builds only where
# libopenxr-dev and the Vulkan render system exist; SKIPS where monado-service is
# not installed. Nothing here runs on a box with no VR stack.
add_subdirectory(vr)
add_subdirectory(usage)         # the engineering usage tally (USAGE-STATS-1)

# The tooling suites, and the measuring list's closure: every suite the list names is registered through
# jah_gpu_exclusive_test. (The rows registered only where their tools exist — the private-Xvfb input drivers, the VR
# stack's timing row — and their exemption were archived by TEST-CUT-1.)
add_subdirectory(tooling)
get_property(_gpu_registered GLOBAL PROPERTY JAH_GPU_EXCLUSIVE_REGISTERED)
foreach(_t IN LISTS JAH_GPU_EXCLUSIVE_SUITES)
    if(NOT _t IN_LIST _gpu_registered)
        # FATAL on the box the list was measured on; a port that skips a suite is told, not stopped.
        set(_sev WARNING)
        if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
            set(_sev FATAL_ERROR)
        endif()
        message(${_sev} "JAH_GPU_EXCLUSIVE_SUITES names ${_t}, but it was not registered through "
                            "jah_gpu_exclusive_test() — it would measure beside other GPU rows")
    endif()
endforeach()

# ---------------------------------------------------------------------------
# jah_link_testmesh_users — every target under tests/ whose own sources include
# support/testmesh.h links jah_testmesh (the fixture parse, SHIPPED-BAKES-1).
function(jah_link_testmesh_users _dir)
    get_property(_targets DIRECTORY "${_dir}" PROPERTY BUILDSYSTEM_TARGETS)
    foreach(_t IN LISTS _targets)
        if(_t STREQUAL "jah_testmesh")
            continue()
        endif()
        get_target_property(_type ${_t} TYPE)
        if(NOT _type STREQUAL "EXECUTABLE")
            continue()
        endif()
        get_target_property(_srcs ${_t} SOURCES)
        get_target_property(_sdir ${_t} SOURCE_DIR)
        foreach(_src IN LISTS _srcs)
            if(NOT _src MATCHES "\\.cpp$")
                continue()
            endif()
            if(NOT IS_ABSOLUTE "${_src}")
                set(_src "${_sdir}/${_src}")
            endif()
            if(NOT EXISTS "${_src}" OR NOT _src MATCHES "/tests/")
                continue()
            endif()
            file(STRINGS "${_src}" _hit REGEX "support/testmesh\\.h")
            if(_hit)
                target_link_libraries(${_t} PRIVATE jah_testmesh)
                break()
            endif()
        endforeach()
    endforeach()
    get_property(_subs DIRECTORY "${_dir}" PROPERTY SUBDIRECTORIES)
    foreach(_sub IN LISTS _subs)
        jah_link_testmesh_users("${_sub}")
    endforeach()
endfunction()
jah_link_testmesh_users("${CMAKE_CURRENT_SOURCE_DIR}")
# Every executable under tests/ runs the display guard before main (irisgl/tests/cmake/display_guard.cmake; no target names it).
jah_display_guard_all("${CMAKE_CURRENT_SOURCE_DIR}")

# (rows.cmake: an absolute path in a -D lives on the suite's own sources)
jah_scope_path_defines("${CMAKE_CURRENT_SOURCE_DIR}")

# THE DATA FAMILIES BY DIRECTORY (RUNNER-A2B; rows.cmake says what JAH_DATA is): every row registered under
# tests/<dir>/ whose directory holds a fixtures/ reads it (fixtures/<dir>); the directories whose tests open the shipped
# samples through their compiled-in source path (JAHSHAKA_TEST_SOURCE_DIR "/scenes/…", a script's scenes/ path) read
# `samples`; the lint rows of tests/hygiene read the source tree through the selector's own rules and NOTHING else (NONE,
# unless their directory gave them a set). Needs CMake 3.28's TEST DIRECTORY scope.
set(JAH_DATA_SAMPLE_DIRS archiveasync openasync perf threading scripting meshbake)
set(JAH_DATA_NONE_DIRS hygiene)
function(jah_data_pass _dir)
    file(RELATIVE_PATH _rel "${CMAKE_CURRENT_SOURCE_DIR}" "${_dir}")
    string(REGEX REPLACE "^\\.\\./irisgl/tests/" "" _top "${_rel}")
    string(REGEX MATCH "^[^/]+" _top "${_top}")
    get_property(_tests DIRECTORY "${_dir}" PROPERTY TESTS)
    foreach(_t IN LISTS _tests)
        set(_add)
        if(_rel MATCHES "^\\.\\./irisgl/tests/(.+)$" AND EXISTS "${_dir}/fixtures")
            list(APPEND _add "engine-fixtures/${CMAKE_MATCH_1}")   # (the engine suite's directory: gate_graph.py data_set_paths)
        elseif(_rel AND EXISTS "${_dir}/fixtures")
            list(APPEND _add "fixtures/${_rel}")
        endif()
        if(_top IN_LIST JAH_DATA_SAMPLE_DIRS)
            list(APPEND _add samples)
        endif()
        get_property(_has TEST ${_t} DIRECTORY "${_dir}" PROPERTY JAH_DATA)
        if(NOT _has AND NOT _add AND _top IN_LIST JAH_DATA_NONE_DIRS)
            set(_add NONE)
        endif()
        if(_add)
            set_property(TEST ${_t} DIRECTORY "${_dir}" APPEND PROPERTY JAH_DATA ${_add})
        endif()
    endforeach()
    get_property(_subs DIRECTORY "${_dir}" PROPERTY SUBDIRECTORIES)
    foreach(_sub IN LISTS _subs)
        jah_data_pass("${_sub}")
    endforeach()
endfunction()
jah_data_pass("${CMAKE_CURRENT_SOURCE_DIR}")

# THE MEASURES BY PRICE (TESTING-SIMPLE; DOCS/PROCESS.md, Testing): every guard of a named behaviour whose price
# (the box's price table, its lowest passing run of record) is over its budget — a fixture or a CPU row 10 s, an app row
# 60 s — every soak, churn and scale row, and the setup whose every consumer is one of them: labelled `measure`, run at the sprint's ship only, alone on the card, never
# served. A guard is never lost for its price: a row rewritten to its budget leaves this list (its price the build server's,
# from its runs).
# THE SANITIZER ROWS ARE GUARDS, NOT MEASURES (URGENT #59, 2026-10-25): a sanitizer row (`*_asan`) is deterministic and
# guards named behaviour under the sanitizer, in its own budget class (row_budget.py: a sanitizer row 60 s). Each is
# the `long` twin of a plain row that carries the same laws at every landing (source.testing_rules R17); the twin runs in
# the stage-close full job (TEST-COST-1 stage C). The timing measures - soaks, scale, determinism - stay here.
set(JAH_MEASURE_ROWS
    archive.responsive.timing.roundtrip.fresh_home
    archive.responsive.timing.lifecycle.fresh_home
    gpu.cutout_soak.primitives
    gpu.cutout_soak.tornado
    usage.note_cost
)
set_property(GLOBAL PROPERTY JAH_MEASURE_SEEN "")
function(jah_measure_pass _dir)
    get_property(_tests DIRECTORY "${_dir}" PROPERTY TESTS)
    foreach(_t IN LISTS _tests)
        if(_t IN_LIST JAH_MEASURE_ROWS)
            set_property(TEST ${_t} DIRECTORY "${_dir}" APPEND PROPERTY LABELS measure)
            set_property(GLOBAL APPEND PROPERTY JAH_MEASURE_SEEN ${_t})
        endif()
    endforeach()
    get_property(_subs DIRECTORY "${_dir}" PROPERTY SUBDIRECTORIES)
    foreach(_sub IN LISTS _subs)
        jah_measure_pass("${_sub}")
    endforeach()
endfunction()
jah_measure_pass("${CMAKE_CURRENT_SOURCE_DIR}")
get_property(_seen GLOBAL PROPERTY JAH_MEASURE_SEEN)
foreach(_t IN LISTS JAH_MEASURE_ROWS)
    if(NOT _t IN_LIST _seen)
        message(WARNING "JAH_MEASURE_ROWS names ${_t}, which this build does not register")
    endif()
endforeach()

# THE SHIP SET'S CLOSURE (TEST-CUT-1): a ship row's fixture setups (FIXTURES_SETUP of a fixture it FIXTURES_REQUIRED)
# and DEPENDS parents are part of it — `ctest -R` adds the setups itself, and the archive (spec.sh merge, the cut's
# stage 4) keeps only labelled rows — so each takes the `ship` label too, to a fixed point.
function(_jah_ship_collect _dir)
    get_property(_tests DIRECTORY "${_dir}" PROPERTY TESTS)
    foreach(_t IN LISTS _tests)
        set_property(GLOBAL APPEND PROPERTY JAH_SHIP_ALL "${_t}")
        set_property(GLOBAL PROPERTY JAH_SHIP_DIR_${_t} "${_dir}")
    endforeach()
    get_property(_subs DIRECTORY "${_dir}" PROPERTY SUBDIRECTORIES)
    foreach(_sub IN LISTS _subs)
        _jah_ship_collect("${_sub}")
    endforeach()
endfunction()
function(jah_ship_closure_pass)
    _jah_ship_collect("${CMAKE_CURRENT_SOURCE_DIR}")
    get_property(_all GLOBAL PROPERTY JAH_SHIP_ALL)
    set(_setup_of "")   # "<fixture>=<row>" pairs
    foreach(_t IN LISTS _all)
        get_property(_d GLOBAL PROPERTY JAH_SHIP_DIR_${_t})
        get_property(_fs TEST ${_t} DIRECTORY "${_d}" PROPERTY FIXTURES_SETUP)
        foreach(_f IN LISTS _fs)
            list(APPEND _setup_of "${_f}=${_t}")
        endforeach()
    endforeach()
    set(_moved TRUE)
    while(_moved)
        set(_moved FALSE)
        foreach(_t IN LISTS _all)
            get_property(_d GLOBAL PROPERTY JAH_SHIP_DIR_${_t})
            get_property(_l TEST ${_t} DIRECTORY "${_d}" PROPERTY LABELS)
            if(NOT "ship" IN_LIST _l)
                continue()
            endif()
            get_property(_need TEST ${_t} DIRECTORY "${_d}" PROPERTY FIXTURES_REQUIRED)
            get_property(_deps TEST ${_t} DIRECTORY "${_d}" PROPERTY DEPENDS)
            set(_parents ${_deps})
            foreach(_pair IN LISTS _setup_of)
                string(REPLACE "=" ";" _p "${_pair}")
                list(GET _p 0 _f)
                list(GET _p 1 _r)
                if(_f IN_LIST _need)
                    list(APPEND _parents ${_r})
                endif()
            endforeach()
            foreach(_r IN LISTS _parents)
                get_property(_rd GLOBAL PROPERTY JAH_SHIP_DIR_${_r})
                if(NOT _rd)
                    continue()
                endif()
                get_property(_rl TEST ${_r} DIRECTORY "${_rd}" PROPERTY LABELS)
                if(NOT "ship" IN_LIST _rl)
                    set_property(TEST ${_r} DIRECTORY "${_rd}" APPEND PROPERTY LABELS ship)
                    set(_moved TRUE)
                endif()
            endforeach()
        endforeach()
    endwhile()
endfunction()
jah_ship_closure_pass()

# THE CODE TESTS (TEST-STREAMLINE-1 1b; CODING_RULES §5 "the stage loop"): the label `code` DERIVED here for every row a stage's
# gate (`spec.sh test <spec> --code`: ctest -j12, no card lock, no warm-up) may run - a row that takes NO card: no card
# slots (RESOURCE_GROUPS), no JAH_CLASS, not `measure`, no warm-up product (JAH_BOOTS: source.shaders_spirv_valid reads the
# app-off boot's dump - it runs with the six at a stage's end), not `long` (a sanitizer twin: a feature's end and LONG, never the
# stage loop - CODING_RULES § 5; ENGINE-HEADERS-1 stage 0) - and is no fixture half of a card row (a setup or cleanup
# whose fixture a non-code row requires: `ctest -L code` would run it unlocked), and requires no setup that is not code
# (ctest pulls a required setup in outside -L: a GPU setup would run unlocked), to a fixed point. Never a hand label: a row
# is a code test by what it takes, so a new CPU row is one at once. source.code_rows (tests/hygiene) holds the label to
# this rule on the listing and prints the count; the count at TEST-STREAMLINE-1: 90.
function(jah_code_label_pass)
    get_property(_all GLOBAL PROPERTY JAH_SHIP_ALL)   # (every row with its directory: _jah_ship_collect above)
    set(_code "")
    foreach(_t IN LISTS _all)
        get_property(_d GLOBAL PROPERTY JAH_SHIP_DIR_${_t})
        get_property(_rg TEST ${_t} DIRECTORY "${_d}" PROPERTY RESOURCE_GROUPS)
        get_property(_cl TEST ${_t} DIRECTORY "${_d}" PROPERTY JAH_CLASS)
        get_property(_bt TEST ${_t} DIRECTORY "${_d}" PROPERTY JAH_BOOTS)
        get_property(_lk TEST ${_t} DIRECTORY "${_d}" PROPERTY JAH_CARD_LOCK)   # a CPU row a policy holds to the lock
        get_property(_l TEST ${_t} DIRECTORY "${_d}" PROPERTY LABELS)
        if(NOT _rg AND NOT _cl AND NOT _bt AND NOT _lk AND NOT "measure" IN_LIST _l AND NOT "long" IN_LIST _l)
            list(APPEND _code ${_t})
        endif()
    endforeach()
    set(_moved TRUE)
    while(_moved)
        set(_moved FALSE)
        set(_setups "")    # "<fixture>=<setup or cleanup row>"
        set(_users "")     # "<fixture>=<row that requires it>"
        foreach(_t IN LISTS _all)
            get_property(_d GLOBAL PROPERTY JAH_SHIP_DIR_${_t})
            get_property(_fs TEST ${_t} DIRECTORY "${_d}" PROPERTY FIXTURES_SETUP)
            get_property(_fc TEST ${_t} DIRECTORY "${_d}" PROPERTY FIXTURES_CLEANUP)
            get_property(_fr TEST ${_t} DIRECTORY "${_d}" PROPERTY FIXTURES_REQUIRED)
            foreach(_f IN LISTS _fs _fc)
                list(APPEND _setups "${_f}=${_t}")
            endforeach()
            foreach(_f IN LISTS _fr)
                list(APPEND _users "${_f}=${_t}")
            endforeach()
        endforeach()
        foreach(_t IN LISTS _code)
            get_property(_d GLOBAL PROPERTY JAH_SHIP_DIR_${_t})
            get_property(_fs TEST ${_t} DIRECTORY "${_d}" PROPERTY FIXTURES_SETUP)
            get_property(_fc TEST ${_t} DIRECTORY "${_d}" PROPERTY FIXTURES_CLEANUP)
            get_property(_fr TEST ${_t} DIRECTORY "${_d}" PROPERTY FIXTURES_REQUIRED)
            set(_out FALSE)
            foreach(_pair IN LISTS _users)       # a setup/cleanup of a fixture a non-code row requires
                string(REPLACE "=" ";" _p "${_pair}")
                list(GET _p 0 _f)
                list(GET _p 1 _r)
                if((_f IN_LIST _fs OR _f IN_LIST _fc) AND NOT _r IN_LIST _code)
                    set(_out TRUE)
                endif()
            endforeach()
            foreach(_pair IN LISTS _setups)      # requires a setup that is not code
                string(REPLACE "=" ";" _p "${_pair}")
                list(GET _p 0 _f)
                list(GET _p 1 _r)
                if(_f IN_LIST _fr AND NOT _r IN_LIST _code)
                    set(_out TRUE)
                endif()
            endforeach()
            if(_out)
                list(REMOVE_ITEM _code ${_t})
                set(_moved TRUE)
            endif()
        endforeach()
    endwhile()
    foreach(_t IN LISTS _code)
        get_property(_d GLOBAL PROPERTY JAH_SHIP_DIR_${_t})
        set_property(TEST ${_t} DIRECTORY "${_d}" APPEND PROPERTY LABELS code)
    endforeach()
    list(LENGTH _code _n)
    message(STATUS "THE CODE TESTS: ${_n} rows labelled `code` (TEST-STREAMLINE-1 1b)")
endfunction()
jah_code_label_pass()

# THE ROWS' BOOT SETS (HARNESS-1, 2026-10-29): every distinct test tier + needs an app or VR row boots, one a line
# (<tier>|<needs>), read by scripts/warm-app-cache.sh: its app-off boot boots the app once at each after the self-test.
# WHY: a row's tier compiles its own Hlms permutations of the born World (measured: log.engine at epic + photon built 3
# pbs permutations - pbr_79, pbr_144 - and 256,658 bytes of pipelines the self-test's all-features World never draws),
# and the 31 rows seeded by a WARM fixture (jah_fresh_home_fixture ... WARM, fresh_home.sh --setup) never promote what
# they add, so each run rebuilt them. Written only when it changes (file(CONFIGURE)).
get_property(_jah_sets GLOBAL PROPERTY JAH_TEST_BOOT_SETS)
list(REMOVE_DUPLICATES _jah_sets)
list(SORT _jah_sets)
list(JOIN _jah_sets "\n" _jah_sets)
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/test-boot-sets.txt" CONTENT "${_jah_sets}\n" @ONLY)
# THE COLD ROWS' COMMANDS (URGENT #119 + #122; _jah_cold_row above): the warm-up's cold-on boot runs each once,
# uncapped, with the driver's cache on. Generated (the exes are generator expressions); written when it changes.
get_property(_jah_cold GLOBAL PROPERTY JAH_COLD_ROWS)
list(SORT _jah_cold)
list(JOIN _jah_cold "\n" _jah_cold)
file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/test-cold-rows.txt" CONTENT "${_jah_cold}\n")
