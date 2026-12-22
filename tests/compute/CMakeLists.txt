# AN APP ROW (STEP-4B-DESIGN D2 (a), as cloud_2d.energy): it bakes the app's shipped meshes, app/content/primitives. Its fixtures are
# the engine suite's, irisgl/tests/atom and irisgl/tests/support.

# engine.lod_rule_parity (a SHIP row from ATOM-5 to draft B, TEST-STREAMLINE-1 4a; LONG since) — the quality currency's C++ half against its GLSL half,
# over 10,000 evaluations of the REAL cull shader on the device.
# ATOM stage 2 (lane ATOM-CLUSTER-1) added the FOURTH copy — the cluster cut's C++
# rule against the product GLSL piece JahClusterCut.glsl, over the harness meshes'
# baked DAGs (irisgl/tests/support/clustermesh.h, proceduralshell.h, the product's primitives). That arm needs the bake (IrisGL), the mirror's hand-off, the
# cluster fixtures and the harness's device runner (tests/atom/cluster_*), and the
# harness reaches EnginePrivate.h and links Ogre, as tests/shadow's spike does.
find_package(Qt6 REQUIRED COMPONENTS Gui OpenGL)
# The suite's own TU names a local `slots` (the GPU table's slot count); with Qt's
# headers in it now, Qt's `slots` keyword macro would eat it.
set_source_files_properties(test_lod_rule_parity.cpp PROPERTIES COMPILE_DEFINITIONS QT_NO_KEYWORDS)

# engine.lod_rule_parity — REVIVED BY ATOM-5 (archived at 163d90223), promoted into the ship set at its merge (out at draft B): the cut's
# C++ twin and the device's rule are held equal here (a change to one side without the other reds it — the subsystem's guard);
# the quality currency's C++ half against its GLSL half - the ONE walk piece through both of its users, the cull's
# job 1 (and its mode-2 draw writer) and the voxel gather's job, over two mesh entries (ATOM-HOUSE-1) - and the cluster
# cut's exact rule in the fourth copy (the GLSL piece over the harness meshes' DAGs) and the fifth (the product's cut
# job), cell-identical to clusterCut, whose cut is ONE cut by atom.cut_partition (tests/atom: the CPU laws).
add_executable(test_lod_rule_parity test_lod_rule_parity.cpp
    ${JAH_IRISGL_DIR}/tests/atom/cluster_draw.cpp
    ${JAH_IRISGL_DIR}/tests/atom/cluster_fixtures.cpp
    ${JAH_IRISGL_DIR}/mirror/scenemirror.cpp)
set_target_properties(test_lod_rule_parity PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_include_directories(test_lod_rule_parity PRIVATE ${CMAKE_SOURCE_DIR} ${JAH_IRISGL_DIR}/thirdparty/bullet3/src ${JAH_IRISGL_DIR}/tests/atom "${JAH_IRISGL_DIR}/engine/src" "${JAHSHAKA_ENGINE_BUILD_ID_DIR}")
target_compile_definitions(test_lod_rule_parity PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/"
    JAHSHAKA_TEST_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
    CLUSTER_TEST_MEDIA_DIR="${JAH_IRISGL_DIR}/tests/atom/media")
target_link_libraries(test_lod_rule_parity PRIVATE IrisGL JahshakaEngine OgreNext Qt6::Gui Qt6::OpenGL)
add_dependencies(test_lod_rule_parity JahshakaEngineMedia)
jah_gpu_row(engine.lod_rule_parity CLASS engine FRAMES 15 COMMAND test_lod_rule_parity
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.lod_rule_parity PROPERTIES TIMEOUT 60 LABELS "engine")
