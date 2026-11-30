# THE ENGINEERING USAGE TALLY (USAGE-STATS-1, SPECS/USAGE_STATS_1_SPEC.md stage 1): the store, the verbs, the two writes
# and the test-build switch. Every row is driven (a test records only through usage.setEnabled, or a service built in
# the test itself). THE RECORDING ROWS (usage.verbs, usage.session_rows, usage.debug_twin) assert what a Debug build
# records, so they are registered ONLY in a recording configuration (the lead's ruling, 2026-11-30); the Release row
# usage.release_records_nothing is registered in every tree (its target defines NDEBUG itself).
find_package(Qt6 REQUIRED COMPONENTS Core Concurrent)
set(_usage_records TRUE)
if(CMAKE_BUILD_TYPE MATCHES "^(Release|RelWithDebInfo|MinSizeRel)$")
    set(_usage_records FALSE)
endif()

# usage.store — the store alone on scratch files (one transaction, the bound, the size, absolute writes). CPU.
add_executable(test_usage_store test_usage_store.cpp ${CMAKE_SOURCE_DIR}/src/data/usagestore.cpp)
target_link_libraries(test_usage_store PRIVATE jahshaka_db)
add_test(NAME usage.store COMMAND test_usage_store WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(usage.store PROPERTIES TIMEOUT 60 LABELS "usage")
jah_no_display(usage.store)

# usage.engine_fold — the engine fold alone on hand-built structs (the totals exact, the misses by reason, the closed
# sets, the layers, the gate) and its facts written to a scratch store that holds no path or name. CPU.
add_executable(test_usage_fold test_usage_fold.cpp ${CMAKE_SOURCE_DIR}/src/services/usagefold.cpp
               ${CMAKE_SOURCE_DIR}/src/data/usagestore.cpp)
target_include_directories(test_usage_fold PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/irisgl/engine/include)
target_link_libraries(test_usage_fold PRIVATE jahshaka_db IrisCore)   # Ids.h's core/ids.h is IrisCore's
add_test(NAME usage.engine_fold COMMAND test_usage_fold WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(usage.engine_fold PROPERTIES TIMEOUT 60 LABELS "usage")
jah_no_display(usage.engine_fold)

# usage.release_records_nothing / usage.debug_twin — ONE body (test_usage_release.cpp), two targets that compile the
# usage sources THEMSELVES (never a Debug copy linked into the Release one: the notes are inline): the Release target
# with NDEBUG defined whatever the tree's configuration (the release-config compile the owner's ruling 3 asks for), its
# twin without (the control and the OFF arm). CPU.
set(_usage_sources
    ${CMAKE_SOURCE_DIR}/src/services/usagetally.cpp
    ${CMAKE_SOURCE_DIR}/src/services/usageservice.cpp
    ${CMAKE_SOURCE_DIR}/src/services/machinefacts.cpp
    ${CMAKE_SOURCE_DIR}/src/data/usagestore.cpp)
function(_usage_release_target _t)
    add_executable(${_t} test_usage_release.cpp ${_usage_sources})
    set_target_properties(${_t} PROPERTIES AUTOMOC ON)
    target_include_directories(${_t} PRIVATE ${CMAKE_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/src)
    target_link_libraries(${_t} PRIVATE jahshaka_db Qt6::Core Qt6::Concurrent)
endfunction()
_usage_release_target(test_usage_release)
target_compile_definitions(test_usage_release PRIVATE NDEBUG)
add_test(NAME usage.release_records_nothing COMMAND test_usage_release WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(usage.release_records_nothing PROPERTIES TIMEOUT 60 LABELS "usage")
jah_no_display(usage.release_records_nothing)

if(_usage_records)
    # usage.open_timeline — LoadTimeline::end hands each run to a tally: the open, its entries, the bound, no label, OFF
    # (stage 3). CPU: the ledger compiled with the tally and its leaf log.
    add_executable(test_usage_timeline test_usage_timeline.cpp
        ${CMAKE_SOURCE_DIR}/src/services/loadtimeline.cpp
        ${CMAKE_SOURCE_DIR}/src/services/usagetally.cpp
        ${CMAKE_SOURCE_DIR}/src/services/jahlog.cpp
        ${CMAKE_SOURCE_DIR}/src/data/settingsstore.cpp)
    target_include_directories(test_usage_timeline PRIVATE ${CMAKE_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/src)
    target_link_libraries(test_usage_timeline PRIVATE IrisCore Qt6::Core)
    set(_home ${CMAKE_CURRENT_BINARY_DIR}/home-usage-timeline)
    file(MAKE_DIRECTORY ${_home}/run)
    add_test(NAME usage.open_timeline COMMAND sh ${JAH_FRESH_HOME} ${_home} -- $<TARGET_FILE:test_usage_timeline>
             WORKING_DIRECTORY ${_home}/run)
    set_tests_properties(usage.open_timeline PROPERTIES TIMEOUT 60 LABELS "usage" ENVIRONMENT "HOME=${_home}")
    jah_no_display(usage.open_timeline)

    _usage_release_target(test_usage_debug_twin)
    add_test(NAME usage.debug_twin COMMAND test_usage_debug_twin WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(usage.debug_twin PROPERTIES TIMEOUT 60 LABELS "usage")
    jah_no_display(usage.debug_twin)

    # usage.verbs — the two verbs in a driven headless session (the NULL render system: no shader cache). A fresh home
    # per run (fresh_home.sh wipes it before and after).
    set(_home ${CMAKE_CURRENT_BINARY_DIR}/home-usage-verbs)
    file(MAKE_DIRECTORY ${_home}/run)
    add_test(NAME usage.verbs
             COMMAND sh ${JAH_FRESH_HOME} ${_home} --
                     $<TARGET_FILE:${CMAKE_PROJECT_NAME}> --script ${CMAKE_CURRENT_SOURCE_DIR}/scripts/usage_verbs.js --headless
             WORKING_DIRECTORY ${_home}/run)
    set_tests_properties(usage.verbs PROPERTIES
        ENVIRONMENT "HOME=${_home};JAHSHAKA_DATA_ROOT=${_home}/.local/share/Jahshaka"
        JAHSHAKA_HEADLESS TRUE   # the NULL render system (testing_rules R13)
        LABELS "usage;scripting" TIMEOUT 60)
    jah_no_display(usage.verbs)

    # usage.session_rows — ONE headless MCP boot (the driver, tests/support/mcpharness.h) writes the store's two kinds of
    # row, then the driver reads them (its laws in its header).
    find_package(Qt6 REQUIRED COMPONENTS Network)
    set(_home ${CMAKE_CURRENT_BINARY_DIR}/home-usage-session-rows)
    file(MAKE_DIRECTORY ${_home}/run)
    add_executable(test_usage_session_rows test_usage_session_rows.cpp)
    target_include_directories(test_usage_session_rows PRIVATE ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_usage_session_rows PRIVATE jahshaka_db Qt6::Core Qt6::Network)
    target_compile_definitions(test_usage_session_rows PRIVATE JAHSHAKA_BINARY="$<TARGET_FILE:${CMAKE_PROJECT_NAME}>")
    # The home: wiped before (the fixture's setup) and after (its cleanup); the driver is the row's command, so the
    # selector reads the verbs it calls from its source (a harness compiled with JAHSHAKA_BINARY: testing_rules R5).
    jah_fresh_home_fixture(usage.session_rows.fresh_home usageSessionRowsHome "${_home}" LABELS "usage")
    jah_no_display(usage.session_rows.fresh_home)
    add_test(NAME usage.session_rows COMMAND test_usage_session_rows WORKING_DIRECTORY ${_home}/run)
    set_tests_properties(usage.session_rows PROPERTIES
        ENVIRONMENT "HOME=${_home};JAHSHAKA_DATA_ROOT=${_home}/.local/share/Jahshaka"
        FIXTURES_REQUIRED usageSessionRowsHome
        JAHSHAKA_HEADLESS TRUE   # the NULL render system (testing_rules R13)
        LABELS "usage;scripting" TIMEOUT 60)
    jah_no_display(usage.session_rows)
    add_test(NAME usage.session_rows.clean COMMAND sh ${JAH_FRESH_HOME} ${_home})
    set_tests_properties(usage.session_rows.clean PROPERTIES TIMEOUT 60 LABELS "usage" FIXTURES_CLEANUP usageSessionRowsHome)
    jah_no_display(usage.session_rows.clean)

    # usage.session_live — ONE MCP boot ON THE CARD (stage 2): its script (the session's verbs, run as one run_script:
    # the row's subject) creates and closes the world template, then app.quit; the store's engine facts read back (its
    # laws in the driver's header). A warm fresh home (the fixture seeds it warm, the row's green run promotes).
    set(_home ${CMAKE_CURRENT_BINARY_DIR}/home-usage-session-live)
    file(MAKE_DIRECTORY ${_home}/run)
    add_executable(test_usage_session_live test_usage_session_live.cpp)
    target_include_directories(test_usage_session_live PRIVATE ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_usage_session_live PRIVATE jahshaka_db Qt6::Core Qt6::Network)
    target_compile_definitions(test_usage_session_live PRIVATE JAHSHAKA_BINARY="$<TARGET_FILE:${CMAKE_PROJECT_NAME}>")
    jah_fresh_home_fixture(usage.session_live.fresh_home usageSessionLiveHome "${_home}" WARM LABELS "usage")
    jah_no_display(usage.session_live.fresh_home)
    # FRAMES 63: the session's own frames_rendered over one warm run (the driver prints it).
    jah_gpu_row(usage.session_live WARM_HOME "${_home}" CLASS app TIER low NEEDS NONE FRAMES 63
             COMMAND $<TARGET_FILE:test_usage_session_live> ${CMAKE_CURRENT_SOURCE_DIR}/scripts/usage_session_live.js
             WORKING_DIRECTORY ${_home}/run)
    set_tests_properties(usage.session_live PROPERTIES
        ENVIRONMENT "HOME=${_home};JAHSHAKA_DATA_ROOT=${_home}/.local/share/Jahshaka"
        FIXTURES_REQUIRED usageSessionLiveHome
        LABELS "usage;scripting" TIMEOUT 60)
    add_test(NAME usage.session_live.clean COMMAND sh ${JAH_FRESH_HOME} ${_home})
    set_tests_properties(usage.session_live.clean PROPERTIES TIMEOUT 60 LABELS "usage" FIXTURES_CLEANUP usageSessionLiveHome)
    jah_no_display(usage.session_live.clean)

    # usage.per_boundary — counts at boundaries only (stage 3, R8's dynamic half): N opens counted, editor.frame(100)
    # adds nothing. ON THE CARD: editor.frame renders (the NULL render system refuses it), on its own wiped home with
    # warm caches. FRAMES 44: the session's own rendered frames over one warm run (the script prints app.frameStats).
    set(_home ${CMAKE_CURRENT_BINARY_DIR}/home-usage-per-boundary)
    jah_gpu_row(usage.per_boundary CLASS app TIER document FRAMES 44
        COMMAND sh "${JAH_FRESH_HOME}" --warm "${_home}" --
                $<TARGET_FILE:${CMAKE_PROJECT_NAME}> --script ${CMAKE_CURRENT_SOURCE_DIR}/scripts/usage_per_boundary.js
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(usage.per_boundary PROPERTIES
        ENVIRONMENT "HOME=${_home};JAHSHAKA_DATA_ROOT=${_home}/.local/share/Jahshaka"
        LABELS "usage;scripting" TIMEOUT 60)

    # usage.no_strings — ONE headless MCP boot (stage 3, R5): a secret project and node name, two meshes on one material
    # asset, a save, a close, the quit; the store's bytes hold no name and no path (its laws in the driver's header).
    set(_home ${CMAKE_CURRENT_BINARY_DIR}/home-usage-no-strings)
    file(MAKE_DIRECTORY ${_home}/run)
    add_executable(test_usage_app test_usage_app.cpp)
    target_include_directories(test_usage_app PRIVATE ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_usage_app PRIVATE jahshaka_db Qt6::Core Qt6::Network)
    target_compile_definitions(test_usage_app PRIVATE JAHSHAKA_BINARY="$<TARGET_FILE:${CMAKE_PROJECT_NAME}>")
    jah_fresh_home_fixture(usage.no_strings.fresh_home usageNoStringsHome "${_home}" LABELS "usage")
    jah_no_display(usage.no_strings.fresh_home)
    add_test(NAME usage.no_strings COMMAND test_usage_app WORKING_DIRECTORY ${_home}/run)
    set_tests_properties(usage.no_strings PROPERTIES
        ENVIRONMENT "HOME=${_home};JAHSHAKA_DATA_ROOT=${_home}/.local/share/Jahshaka"
        FIXTURES_REQUIRED usageNoStringsHome
        JAHSHAKA_HEADLESS TRUE   # the NULL render system (testing_rules R13)
        LABELS "usage;scripting" TIMEOUT 60)
    jah_no_display(usage.no_strings)
    add_test(NAME usage.no_strings.clean COMMAND sh ${JAH_FRESH_HOME} ${_home})
    set_tests_properties(usage.no_strings.clean PROPERTIES TIMEOUT 60 LABELS "usage" FIXTURES_CLEANUP usageNoStringsHome)
    jah_no_display(usage.no_strings.clean)

    # usage.boundaries_unit — the two shell boundaries compiled with a tally (stage 4): undo pushes by class, a run's
    # edits, a refused push, an action's trigger, and OFF. CPU, offscreen (ActionHost is a QObject in a widgets file).
    add_executable(test_usage_boundaries test_usage_boundaries.cpp
        ${CMAKE_SOURCE_DIR}/src/services/undoservice.cpp
        ${CMAKE_SOURCE_DIR}/src/services/usagetally.cpp
        ${CMAKE_SOURCE_DIR}/src/shell/actionhost.cpp
        ${CMAKE_SOURCE_DIR}/src/services/shortcutregistry.cpp
        ${CMAKE_SOURCE_DIR}/src/data/settingsstore.cpp)
    set_target_properties(test_usage_boundaries PROPERTIES AUTOMOC ON)
    target_include_directories(test_usage_boundaries PRIVATE ${CMAKE_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/src
                               ${CMAKE_SOURCE_DIR}/irisgl)
    target_link_libraries(test_usage_boundaries PRIVATE Qt6::Widgets IrisCore)
    add_test(NAME usage.boundaries_unit COMMAND test_usage_boundaries WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(usage.boundaries_unit PROPERTIES TIMEOUT 60 ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
                         LABELS "usage")
    jah_no_display(usage.boundaries_unit)

    # usage.note_cost — what a note and a full snapshot cost (stage 4; U0c's body): a MEASURE row (tests/CMakeLists.txt
    # JAH_MEASURE_ROWS: it runs at the sprint's ship and in LONG only, never in a gate). CPU.
    add_executable(test_usage_note_cost test_usage_note_cost.cpp ${CMAKE_SOURCE_DIR}/src/services/usagetally.cpp)
    target_include_directories(test_usage_note_cost PRIVATE ${CMAKE_SOURCE_DIR}/src)
    add_test(NAME usage.note_cost COMMAND test_usage_note_cost WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(usage.note_cost PROPERTIES TIMEOUT 60 LABELS "usage")
    jah_no_display(usage.note_cost)

    # WHAT EACH SCRIPT ROW HERE NEEDS BUILT beyond the binaries on its command line (jah_builds, tests/CMakeLists.txt): nothing.
    jah_builds(none ROWS usage.open_timeline usage.verbs usage.session_rows.clean usage.session_live.clean
               usage.no_strings.clean)
endif()
