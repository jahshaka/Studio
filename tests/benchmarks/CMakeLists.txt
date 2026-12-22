# tests/benchmarks - THE ROWS OF THIS FOLDER THAT STAY IN STUDIO's SUITE (they need the app, or die with the old module); the engine's
# rows, and the targets and sources both use, are irisgl/tests/benchmarks (WORKSPACE-CLEANUP 4B.5).
find_package(Qt6 REQUIRED COMPONENTS Gui)
execute_process(COMMAND git -C "${CMAKE_SOURCE_DIR}" rev-parse --short=8 HEAD
                OUTPUT_VARIABLE JAH_BENCH_COMMIT OUTPUT_STRIP_TRAILING_WHITESPACE
                ERROR_QUIET)
if(NOT JAH_BENCH_COMMIT)
    set(JAH_BENCH_COMMIT "unknown")
endif()

add_executable(bench_scenegraph bench_scenegraph.cpp
               ${CMAKE_SOURCE_DIR}/irisgl/mirror/scenemirror.cpp)
set_target_properties(bench_scenegraph PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_include_directories(bench_scenegraph PRIVATE ${CMAKE_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/irisgl
    ${CMAKE_SOURCE_DIR}/irisgl/thirdparty/bullet3/src)
target_compile_definitions(bench_scenegraph PRIVATE
    JAHSHAKA_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/"
    BENCH_GIT_COMMIT="${JAH_BENCH_COMMIT}"
    BENCH_BUILD_TYPE="${CMAKE_BUILD_TYPE}"
    BENCH_COMPILER="${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION}"
    BENCH_BASELINE_FILE="${CMAKE_CURRENT_SOURCE_DIR}/baseline-linux.json")
target_link_libraries(bench_scenegraph PRIVATE IrisGL JahshakaEngine Qt6::Gui)
add_dependencies(bench_scenegraph JahshakaEngineMedia)

jah_gpu_row(scenegraph.smoke SHIP CLASS engine COMMAND bench_scenegraph --smoke
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/smoke")
file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/smoke")
# NOT RUN_SERIAL, deliberately: --smoke asserts nothing about time, so a
# parallel schedule cannot change its answer. Its own working directory because
# both rows write an Ogre log.
set_tests_properties(scenegraph.smoke PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60 LABELS "benchmark-smoke")

foreach(_row_frames
        "scenegraph.smoke=370"
        )
    string(REPLACE "=" ";" _rf "${_row_frames}")
    list(GET _rf 0 _r)
    list(GET _rf 1 _n)
    if(TEST ${_r})
        set_tests_properties(${_r} PROPERTIES JAHSHAKA_TEST_FRAMES ${_n})
    endif()
endforeach()
