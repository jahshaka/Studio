# tests/engine - THE ROWS OF THIS FOLDER THAT STAY IN STUDIO's SUITE (they need the app, or die with the old module); the engine's
# rows, and the targets and sources both use, are irisgl/tests/engine (WORKSPACE-CLEANUP 4B.5).
find_package(X11 REQUIRED)

# frame.stillness_monitor (LAB-SCRIPTS-1's feature end, the lead's ruling (b)) — A STILLNESS RUN LEAVES THE FRAME MONITOR AT
# THE LEVEL IT FOUND in the app's shape (render thread, host records): the host's record and the applied level equal
# before, during and after a run, twice in one session, and a host's capture left running (test_engine_stillness_monitor.cpp
# says the laws). An empty scene's 3 frames, then three runs' frames.
add_executable(test_engine_stillness_monitor test_engine_stillness_monitor.cpp)
set_target_properties(test_engine_stillness_monitor PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_engine_stillness_monitor PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_engine_stillness_monitor PRIVATE JahshakaEngine)
add_dependencies(test_engine_stillness_monitor JahshakaEngineMedia)
jah_gpu_row(frame.stillness_monitor CLASS engine FRAMES 19
         COMMAND test_engine_stillness_monitor
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(frame.stillness_monitor PROPERTIES TIMEOUT 60 LABELS "engine")
find_package(Vulkan QUIET)

# gi.settle_frames — THE SETTLE (USAGE-STATS-1 stage 3, CALL 11; test_gi_settle_frames.cpp says the laws): one lamp
# step, a second step before the rest, a drag then a stop, each counted frame by frame against GiStatus' settle counts.
add_executable(test_gi_settle_frames test_gi_settle_frames.cpp)
set_target_properties(test_gi_settle_frames PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_gi_settle_frames PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_gi_settle_frames PRIVATE JahshakaEngine)
add_dependencies(test_gi_settle_frames JahshakaEngineMedia)
jah_gpu_row(gi.settle_frames CLASS engine FRAMES 936 COMMAND test_gi_settle_frames
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.settle_frames PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60 LABELS "engine")

# script.reflector_attach_quiet (SCRIPT-IN-ENGINE-1 2f, the train's card: P14, the lead's ruling) — A MESH ATTACHED TO A
# REFLECTOR THAT CANNOT RE-ARM LEAVES NO ERROR: engine.node.attachMesh on a flagged reflector node made two-sided answers
# true, leaves the engine's error sink empty and publishes no refusal (OgreMaterials.cpp attachMesh's restore: the mirror
# retries its pushes), its re-arm truly failed (active planes 0); THE CONTROL: the plate un-flagged and armed again is
# refused in the reflector's own words. (A verb that DISARMS an armed reflector leaves the reflector's refusal by design:
# CULL-TWIN-DEBTS-1, engine.planar_asan.) A script run by jahengine. 10 frames (3 + 3 + 3 + 1).
jah_gpu_row(script.reflector_attach_quiet CLASS engine FRAMES 10
         COMMAND jahengine --script "${CMAKE_CURRENT_SOURCE_DIR}/script_reflector_attach_quiet.js" --name script.reflector_attach_quiet
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(script.reflector_attach_quiet PROPERTIES TIMEOUT 60 LABELS "engine")
find_package(ZLIB REQUIRED)
find_package(Threads REQUIRED)

add_executable(test_hit_list_law test_hit_list_law.cpp)
set_target_properties(test_hit_list_law PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
target_include_directories(test_hit_list_law PRIVATE ${CMAKE_SOURCE_DIR}/irisgl/engine/src)
add_test(NAME engine.hit_list_law COMMAND test_hit_list_law)
set_tests_properties(engine.hit_list_law PROPERTIES TIMEOUT 60 LABELS "engine")
jah_no_display(engine.hit_list_law)

# engine.feedback_rest_law — THE REST LAW OF THE VOXEL STORE as pure functions (MATERIAL-SWAP-1 stage 0; the law in
# test_feedback_rest_law.cpp): the stop, the resume and the write hold the shaders run, read from their sources by
# expression, and the band B they give. The header only, the two shader files as its input: a CPU code row.
add_executable(test_feedback_rest_law test_feedback_rest_law.cpp)
set_target_properties(test_feedback_rest_law PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
target_include_directories(test_feedback_rest_law PRIVATE ${CMAKE_SOURCE_DIR}/irisgl/engine/src)
add_test(NAME engine.feedback_rest_law COMMAND test_feedback_rest_law
    ${CMAKE_SOURCE_DIR}/irisgl/engine/media/Photon/Voxel/PhotonBrickFeedback_cs.glsl
    ${CMAKE_SOURCE_DIR}/irisgl/engine/media/Photon/Voxel/LightVctBounceInject_piece_cs.any)
set_tests_properties(engine.feedback_rest_law PROPERTIES TIMEOUT 60 LABELS "engine")
jah_no_display(engine.feedback_rest_law)
jah_builds(test_feedback_rest_law ROWS engine.feedback_rest_law)

# engine.portal_codec (REFLECT-ESTIMATOR-1 stage 0a) — THE SIDE-SHARE WORD's FACING ROUND-TRIPS: the six halves the voxel
# sides' gather writes (bits 17-19) decode through irisgl/engine/src/PortalCodec.h to six distinct facings, the writer's
# shift and mask and the halves' convention read from the shaders by expression (the laws in test_portal_codec.cpp). The
# header and the two shader texts its input: a CPU code row.
add_executable(test_portal_codec test_portal_codec.cpp)
set_target_properties(test_portal_codec PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
target_include_directories(test_portal_codec PRIVATE ${CMAKE_SOURCE_DIR}/irisgl/engine/src)
add_test(NAME engine.portal_codec COMMAND test_portal_codec
    ${CMAKE_SOURCE_DIR}/irisgl/engine/src/rayquery/rq_voxel_sides.comp
    ${CMAKE_SOURCE_DIR}/irisgl/engine/src/rayquery/include/jah_voxel_halves.glsl)
set_tests_properties(engine.portal_codec PROPERTIES TIMEOUT 60 LABELS "engine")
jah_no_display(engine.portal_codec)
jah_builds(test_portal_codec ROWS engine.portal_codec)

# engine.feedback_budget_law — THE FEEDBACK'S BUDGET LAW as pure functions (MATERIAL-SWAP-1 stage 3; the laws in
# test_feedback_budget_law.cpp): the count, the floors, the pool and the age bound the selection runs, over a sweep of
# chains and shares, and the shader's age bound and bin tail read by expression. The header only, the feedback shader and
# GiParams.h (its lightWorkFrames, as text) its input: a CPU code row.
add_executable(test_feedback_budget_law test_feedback_budget_law.cpp)
set_target_properties(test_feedback_budget_law PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
target_include_directories(test_feedback_budget_law PRIVATE ${CMAKE_SOURCE_DIR}/irisgl/engine/src)
add_test(NAME engine.feedback_budget_law COMMAND test_feedback_budget_law
    ${CMAKE_SOURCE_DIR}/irisgl/engine/media/Photon/Voxel/PhotonBrickFeedback_cs.glsl
    ${CMAKE_SOURCE_DIR}/irisgl/engine/include/jahshaka/engine/GiParams.h)
set_tests_properties(engine.feedback_budget_law PROPERTIES TIMEOUT 60 LABELS "engine")
jah_no_display(engine.feedback_budget_law)
jah_builds(test_feedback_budget_law ROWS engine.feedback_budget_law)

# engine.settle_window_law — THE REFLECTION ACCUMULATOR's WINDOW as closed forms (the settle rebuild, sub-step A; the laws
# in test_settle_window_law.cpp): the window W = max( N, 1 + v / 2 ) and the SE factor read from jah_reflect_rest.glsl by
# expression, then the weights' sum, the moving blend at v = 0, the forgetting v0 (v0 + 1) / (v (v + 1)), n_eff >= 3 v / 4
# and the SE law conservative over the state's N field. The shader text its input: a CPU code row.
add_executable(test_settle_window_law test_settle_window_law.cpp)
set_target_properties(test_settle_window_law PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
add_test(NAME engine.settle_window_law COMMAND test_settle_window_law
    ${CMAKE_SOURCE_DIR}/irisgl/engine/src/rayquery/include/jah_reflect_rest.glsl)
set_tests_properties(engine.settle_window_law PROPERTIES TIMEOUT 60 LABELS "engine")
jah_no_display(engine.settle_window_law)
jah_builds(test_settle_window_law ROWS engine.settle_window_law)

# engine.cascade_level_bound (GATHER-TRUTH-1 stage 6) — THE LEVEL's BOUND OF A CASCADE's CACHE RAYS as a pure function
# (irisgl/engine/src/photon/CascadeLevelBound.h; test_cascade_level_bound.cpp says the law): the voxelised level's drift
# from the traced level 0 (2 / 256 of the cell with the cascade voxel LOD on, 0 off), never a cell. The header only: a
# CPU code row.
add_executable(test_cascade_level_bound test_cascade_level_bound.cpp)
set_target_properties(test_cascade_level_bound PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
target_include_directories(test_cascade_level_bound PRIVATE ${CMAKE_SOURCE_DIR}/irisgl/engine/src
                                                            ${CMAKE_SOURCE_DIR}/irisgl/engine/include)
add_test(NAME engine.cascade_level_bound COMMAND test_cascade_level_bound)
set_tests_properties(engine.cascade_level_bound PROPERTIES TIMEOUT 60 LABELS "engine")
jah_no_display(engine.cascade_level_bound)

# engine.cascade_resolution_law (NONDET-1 D1) — A CASCADE IS BUILT AT A MULTIPLE OF 8 in 16..256, rounded up (Types.h
# giCascadeResolution: the voxel passes run whole bricks with no bound check). The header only: a CPU code row.
add_executable(test_cascade_resolution_law test_cascade_resolution_law.cpp)
set_target_properties(test_cascade_resolution_law PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
target_include_directories(test_cascade_resolution_law PRIVATE ${CMAKE_SOURCE_DIR}/irisgl/engine/include)
add_test(NAME engine.cascade_resolution_law COMMAND test_cascade_resolution_law)
set_tests_properties(engine.cascade_resolution_law PROPERTIES TIMEOUT 60 LABELS "engine")
jah_no_display(engine.cascade_resolution_law)

# engine.region_grid_law (NONDET-1 H2) — A PASS OVER A REGION DISPATCHES ONLY THE TEXELS THE REGION HOLDS: an empty or
# past-the-end box is no dispatch (photon/voxel/PhotonRegionGrid.h, the arithmetic setRegionGrid sets its job from). The
# header only: a CPU code row.
add_executable(test_region_grid_law test_region_grid_law.cpp)
set_target_properties(test_region_grid_law PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
target_include_directories(test_region_grid_law PRIVATE ${CMAKE_SOURCE_DIR}/irisgl/engine/src)
add_test(NAME engine.region_grid_law COMMAND test_region_grid_law)
set_tests_properties(engine.region_grid_law PROPERTIES TIMEOUT 60 LABELS "engine")
jah_no_display(engine.region_grid_law)

# engine.stillness_history_column — THE STILLNESS RECORD CARRIES THE HISTORY's FLOOR h AND THE REST's LENGTH R
# (ROUGH-LOBE-HISTORY-1; the law in test_stillness_history_column.cpp): StillnessReport::tsv's history_frames and
# rest_length columns (GatherStatus::historyFrames / restLength) beside settle_frames, in both parts of a window - what
# gi.walk_rough.k<k>'s lag law reads (it inverted the settle, then read R from it, before). A CPU
# code row on the record's text: it links the engine, opens no device.
add_executable(test_stillness_history_column test_stillness_history_column.cpp)
set_target_properties(test_stillness_history_column PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
                      BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_link_libraries(test_stillness_history_column PRIVATE JahshakaEngine)
add_test(NAME engine.stillness_history_column COMMAND test_stillness_history_column)
set_tests_properties(engine.stillness_history_column PROPERTIES TIMEOUT 60 LABELS "engine")
jah_no_display(engine.stillness_history_column)
