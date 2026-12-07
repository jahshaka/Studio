# FRAMES (TESTING-SPEED-B1, 2026-10-12): every row here states JAHSHAKA_TEST_FRAMES — the frames its process(es) render,
# COUNTED on the Debug tree (an LD_PRELOAD count of Ogre::Root::_updateAllRenderTargets per row; an _asan twin = its
# twin's count; 0 = no engine frame): spikes/testing-speed-b1/frames.json, framecount/.
# Ray-traced reflections (SPECS/PHOTON_SPEC.md §7 R5) — headless, framework-free,
# links JahshakaEngine only. Same runtime requirements as tests/ssr and
# tests/gi: a reachable DISPLAY and a Vulkan driver.
#
# The traced picture (`gi.rt_reflect`, and `gi.rt_reflect_asan` the sanitised entry). No rays-off picture is supported (CODING_RULES § 1):
# a machine without ray queries FAILS every row here by name (enginetest::requireRays), never skips.
function(jahshaka_rt_reflect_test target)
    add_executable(${target} test_rt_reflect.cpp)
    set_target_properties(${target} PROPERTIES
        AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
        CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
        BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
        INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
    target_compile_definitions(${target} PRIVATE
        JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
        JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
    add_dependencies(${target} JahshakaEngineMedia)
endfunction()

# gi.rt_reflect — THE PLAIN ROW (restored by TEST-COST-1 stage C from archive/tests/gi): every landing runs the traced
# picture's laws here; its sanitised twin below runs them at the stage close.
jahshaka_rt_reflect_test(test_rt_reflect)
target_link_libraries(test_rt_reflect PRIVATE JahshakaEngine)
jah_gpu_row(gi.rt_reflect CLASS engine COMMAND test_rt_reflect
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.rt_reflect PROPERTIES TIMEOUT 60 LABELS "engine")
set_tests_properties(gi.rt_reflect PROPERTIES JAHSHAKA_TEST_FRAMES 951)

if(JAHSHAKA_ASAN)
    # THE SANITISED TWIN for the new pass. `protect_shadow_gap=0` is already in
    # JAH_ASAN_ENGINE_OPTIONS and is load-bearing here: the NVIDIA driver
    # refuses vkCreateDevice with the ray-tracing feature bits enabled under
    # ASan's default shadow gap (PHOTON R1, deviation (a)) — with the gap
    # unprotected the device comes up and the 1,900-line raw-Vulkan tier gets
    # the coverage R1 had to do without.
    jahshaka_rt_reflect_test(test_rt_reflect_asan)
    target_link_libraries(test_rt_reflect_asan PRIVATE JahshakaEngineAsan)
    jah_on_demand(test_rt_reflect_asan)   # out of the default build: built by the rows that run it (tests/CMakeLists.txt)
    target_compile_options(test_rt_reflect_asan PRIVATE -fsanitize=address -fno-omit-frame-pointer)
    target_link_options(test_rt_reflect_asan PRIVATE -fsanitize=address)
    jah_gpu_row(gi.rt_reflect_asan CLASS engine COMMAND test_rt_reflect_asan
             WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
    # `long` (TEST-COST-1 stage C): the stage-close full job runs it; gi.rt_reflect at every landing
    set_tests_properties(gi.rt_reflect_asan PROPERTIES
                         TIMEOUT 60 LABELS "engine;long"
                         ENVIRONMENT "${JAH_ASAN_ENGINE_OPTIONS}")
    set_tests_properties(gi.rt_reflect_asan PROPERTIES JAHSHAKA_TEST_FRAMES 951)
endif()


# rtreflect.history_detectors — THE REFLECTION HISTORY'S TWO DETECTORS (PHOTON-5 stage 4): a lamp step reaches a
# still glossy floor's reflection within N + due of its source (R12: the moving window's 95 % time, 35 frames at
# MaxFrames 12, after the source's own arrival); a 0.25 m slide lags its HELD converged picture by no more than the lag
# law allows per floor pixel, (M - 1) Delta + 3 sqrt(SE_walk^2 + 1) + 1 with Delta over a 10-frame baseline, breaking share
# <= 1 % (PHOTON-7-9A stage 2; the picked 1-code mean bar deleted).
add_executable(test_rtreflect_history_detectors test_rtreflect_history_detectors.cpp)
set_target_properties(test_rtreflect_history_detectors PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_rtreflect_history_detectors PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_rtreflect_history_detectors PRIVATE JahshakaEngine)
add_dependencies(test_rtreflect_history_detectors JahshakaEngineMedia)
jah_gpu_row(rtreflect.history_detectors CLASS engine COMMAND test_rtreflect_history_detectors
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(rtreflect.history_detectors PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
                     TIMEOUT 60 LABELS "engine")
set_tests_properties(rtreflect.history_detectors PROPERTIES JAHSHAKA_TEST_FRAMES 578)
jah_ship_row(rtreflect.history_detectors)   # THE SHIP SET: PHOTON-5's end-to-end row (the lead's promotion at the merge)

# rtreflect.slew_law (REDS-C8, the lead's rulings 8' and 19) - THE SHOWN PIXEL's WALK MOVES WHAT IS SHOWN BY AT MOST ONE
# DISPLAYED CODE A FRAME IN EVERY CHANNEL, AND ARRIVES: the shipped jahWalkStep (jah_reflect_walk.glsl, the walk's) through
# Engine::giLaw's test-only job (rq_slew_law.comp), walked frame by frame on the half store against the tonemap pass's
# colour path ported as the oracle, greys and colours (test_slew_law.cpp says the laws). An engine fixture: one dispatch
# a frame of the walks.
add_executable(test_slew_law test_slew_law.cpp)
set_target_properties(test_slew_law PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_slew_law PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_slew_law PRIVATE JahshakaEngine)
add_dependencies(test_slew_law JahshakaEngineMedia)
jah_gpu_row(rtreflect.slew_law CLASS engine FRAMES 2 COMMAND test_slew_law
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(rtreflect.slew_law PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60 LABELS "engine")

# rtreflect.emitters — THE EMITTER TABLE (PHOTON-7 stage 11, 11-1a): the reflection's NEE targets as the hit table carries
# them - seven emissive pillars are seven targets (their row's radiance bit for bit, their world box's sphere, ordered by
# slot); a move is no new set; the pillars dark are zero (the negative control); the tier's cap keeps the brightest and
# counts the rest.
add_executable(test_rtreflect_emitters test_rtreflect_emitters.cpp)
set_target_properties(test_rtreflect_emitters PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_rtreflect_emitters PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_rtreflect_emitters PRIVATE JahshakaEngine)
add_dependencies(test_rtreflect_emitters JahshakaEngineMedia)
jah_gpu_row(rtreflect.emitters CLASS engine COMMAND test_rtreflect_emitters
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(rtreflect.emitters PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
                     TIMEOUT 60 LABELS "engine")
set_tests_properties(rtreflect.emitters PROPERTIES JAHSHAKA_TEST_FRAMES 57)

# rtreflect.sphere_glint — A LAMP HAS A SIZE (PHOTON-7 stage 11, the sphere-light glint): a polished metal floor under one
# point lamp, the pixel's direct specular alone; the glint's half-maximum disc at R 0.1 m within 0.8-2.0 x the lamp's
# angular radius through the mirror, R 0.1 against R 0.05 1.5-2.5 x, a point (R 0.001) under half R 0.05's.
add_executable(test_sphere_glint test_sphere_glint.cpp)
set_target_properties(test_sphere_glint PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_sphere_glint PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_sphere_glint PRIVATE JahshakaEngine)
add_dependencies(test_sphere_glint JahshakaEngineMedia)
jah_gpu_row(rtreflect.sphere_glint CLASS engine COMMAND test_sphere_glint
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(rtreflect.sphere_glint PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
                     TIMEOUT 60 LABELS "engine")
set_tests_properties(rtreflect.sphere_glint PROPERTIES JAHSHAKA_TEST_FRAMES 37)
# rtreflect.sphere_glint_energy (CPU; MATERIAL-ENERGY-1 stage 3c) — A SPHERE LIGHT'S GLINT REFLECTS THE SPHERE'S FLUX: the
# fork's shipped jahSphereLightWiden (JahSpecularAlbedo, compiled with JahBrdf as C++: tests/support/glsl_as_cpp.*) on the
# shipped table, against the converged instrument (src/lab/ggx_albedo.h): the lamp's furnace within the table's
# derived read error, the exact sphere within 1 % of E; the image-space normaliser out of it (the negative control).
include(${CMAKE_SOURCE_DIR}/tests/support/glsl_as_cpp.cmake)
add_executable(test_sphere_glint_energy test_sphere_glint_energy.cpp)
set_target_properties(test_sphere_glint_energy PROPERTIES CXX_STANDARD 17 RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
target_include_directories(test_sphere_glint_energy PRIVATE ${CMAKE_SOURCE_DIR}/irisgl/engine/src)
jah_glsl_as_cpp(test_sphere_glint_energy OUT jah_lobe_pieces.h
    PIECES "${OGRE_NEXT_HLMS_SOURCE_DIR}/Pbs/Any/JahBrdf_piece_all.any"
           "${OGRE_NEXT_HLMS_SOURCE_DIR}/Pbs/Any/JahSpecularAlbedo_piece_all.any"
    OUT_PARAMS 12 ARRAYS 0)
add_test(NAME rtreflect.sphere_glint_energy COMMAND test_sphere_glint_energy WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(rtreflect.sphere_glint_energy PROPERTIES LABELS "engine" TIMEOUT 60)
jah_no_display(rtreflect.sphere_glint_energy)

# rtreflect.far_record (PHOTON-7 stage 6, READ_B finding 1) — A FAR HIT IS RECORDED AS A FAR HIT: a mirror's reflection of a
# two-level sphere 93 m behind the camera (past the 50 m near length: the far copies, a record) against the sphere seen
# directly from the mirrored camera - its lit and dark halves where they are, not the shuffled level-0 triangles a
# near-flagged record decodes. 256x144, 66 frames.
add_executable(test_far_record test_far_record.cpp)
set_target_properties(test_far_record PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_far_record PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_far_record PRIVATE JahshakaEngine)
add_dependencies(test_far_record JahshakaEngineMedia)
jah_gpu_row(rtreflect.far_record CLASS engine COMMAND test_far_record
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(rtreflect.far_record PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
                     TIMEOUT 60 LABELS "engine")
set_tests_properties(rtreflect.far_record PROPERTIES JAHSHAKA_TEST_FRAMES 66)

# rtreflect.pane_record (PHOTON-7 10-4 fix round, the one read's F6) — A REFLECTION'S RECORD SEEN THROUGH GLASS IS SHADED
# THROUGH IT: a mirror's far block (a record) behind a glass slab shows T of the block's light (test_pane_record.cpp says
# the law; red on the base: a record behind a pane was no sample). 256x144, 121 frames.
add_executable(test_pane_record test_pane_record.cpp)
set_target_properties(test_pane_record PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_pane_record PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_pane_record PRIVATE JahshakaEngine)
add_dependencies(test_pane_record JahshakaEngineMedia)
jah_gpu_row(rtreflect.pane_record CLASS engine COMMAND test_pane_record
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(rtreflect.pane_record PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
                     TIMEOUT 60 LABELS "engine")
set_tests_properties(rtreflect.pane_record PROPERTIES JAHSHAKA_TEST_FRAMES 121)

# rtreflect.tilted_normal (PHOTON-7 stage 6, READ_B finding 6) — A SHADING NORMAL FAR FROM THE SURFACE NEVER VOIDS THE
# FOLD: a mirror floor whose vertex normals tilt 70 degrees still reflects the wall its drawn plane faces (the geometric
# normal falls back to the shading one only where the depth's reconstruction fails), against the untilted control.
# 256x144, 61 frames.
add_executable(test_tilted_normal test_tilted_normal.cpp)
set_target_properties(test_tilted_normal PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_tilted_normal PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_tilted_normal PRIVATE JahshakaEngine)
add_dependencies(test_tilted_normal JahshakaEngineMedia)
jah_gpu_row(rtreflect.tilted_normal CLASS engine COMMAND test_tilted_normal
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(rtreflect.tilted_normal PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
                     TIMEOUT 60 LABELS "engine")
set_tests_properties(rtreflect.tilted_normal PROPERTIES JAHSHAKA_TEST_FRAMES 61)

# rtreflect.hit_area_shadow (PHOTON-7, 7-H at the photon-7r merge; L9) — AN AREA LIGHT SEEN IN A REFLECTION IS SHADOWED BY
# THE STRATA LAW: a matte floor under a screen with a 0.1 m hole on an area light's centre line, seen in a mirror, reads
# the unscreened floor times the analytic form-factor ratio through the hole (R12; declared red: the reflection's
# history under-reads the sparse sample - test_hit_area_shadow.cpp) - RED before 7-H, whose one ray to the centre
# passed the hole. Two arms (the screen hidden, shown) in one process; 256x144.
add_executable(test_hit_area_shadow test_hit_area_shadow.cpp)
set_target_properties(test_hit_area_shadow PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_hit_area_shadow PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_hit_area_shadow PRIVATE JahshakaEngine)
add_dependencies(test_hit_area_shadow JahshakaEngineMedia)
jah_gpu_row(rtreflect.hit_area_shadow CLASS engine COMMAND test_hit_area_shadow
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(rtreflect.hit_area_shadow PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
                     TIMEOUT 60 LABELS "engine")
set_tests_properties(rtreflect.hit_area_shadow PROPERTIES JAHSHAKA_TEST_FRAMES 160)

# rtreflect.odd_size (PHOTON-7 stage 6 commit 7; an ENGINE SCRIPT since SCRIPT-IN-ENGINE-1) — EVERY PIXEL OF THE REFLECTION IS
# WRITTEN EVERY FRAME: an odd 257 x 145 view at half-resolution rays, its remainder column and row against their neighbours
# over a glossy floor's reflection. odd_size.js run by jahengine (the engine's own script host: no C++ fixture, no Qt;
# --test-doors for its arm reflect.screenOff; --name: its verdict line names the row); its route declared through
# engine.view.declareRoutes and judged by every frame. 90 frames.
jah_gpu_row(rtreflect.odd_size CLASS engine FRAMES 90
         COMMAND jahengine --script "${CMAKE_CURRENT_SOURCE_DIR}/odd_size.js" --test-doors --name rtreflect.odd_size
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(rtreflect.odd_size PROPERTIES TIMEOUT 60 LABELS "engine")

# rtreflect.composed_read_letterbox (REFLECT-ESTIMATOR-1 stage 0d; the M3 leftover) — A LETTERBOXED VIEW's REFLECTION NEVER
# READS THE COMPOSED PICTURE, THE SAME VIEW WITHOUT BARS DOES: what recordReflect's one call of the M3 rule DID, read from
# the published RayQueryStatus::HitListView::composedRead (engine.chain_reflect_sources tests the rule's function, never
# its call). composed_read_letterbox.js run by jahengine; 16 frames (8 unboxed - the control - and 8 letterboxed).
jah_gpu_row(rtreflect.composed_read_letterbox CLASS engine FRAMES 16
         COMMAND jahengine --script "${CMAKE_CURRENT_SOURCE_DIR}/composed_read_letterbox.js" --name rtreflect.composed_read_letterbox
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(rtreflect.composed_read_letterbox PROPERTIES TIMEOUT 60 LABELS "engine")

# rtreflect.planar_continues (REFLECT-ESTIMATOR-1 stage 3b; the lead's ruling 8 (b) on stage 1's B2) — A PLANAR MIRROR
# REFLECTS FOR EVERY READER: stage 1's B2 fixture (a glossy floor, a rough metal plate, a mirror ceiling and a lamp) in
# three scenes rendered together - the mirror ARMED (engine.planar.setReflector), DISARMED, and NONE - each view's
# rest reference (1,200 frames: not complete - the two streams' own noise stays in the paired SE), the rays alone; the armed and disarmed references agree in radiance within 4 x their
# paired SE over the plate seen in the floor (C2 at the plate) and the plate seen directly (the probes' rays); CONTROL:
# the disarmed against no mirror differs by more than 4 SE in both (planar_continues.js). 1,200 frames (the fewest its law
# needs: at 4,400 the row ran 12.04 s over the engine class's 10; at 1,200 the red reads -25.96 / -38.44 SE, the controls
# +32.26 / +67.03).
jah_gpu_row(rtreflect.planar_continues CLASS engine FRAMES 1200
         COMMAND jahengine --script "${CMAKE_CURRENT_SOURCE_DIR}/planar_continues.js" --test-doors --name rtreflect.planar_continues
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(rtreflect.planar_continues PROPERTIES TIMEOUT 60 LABELS "engine")

# rtreflect.nee_pane_pair (REFLECT-ESTIMATOR-1 ruling 11, the final read's F1) — THE REFLECTION's NEE AND ITS BRDF DRAW
# ESTIMATE ONE LIGHT BEHIND A PANE: a glossy floor reflecting a small bright emitter through a fade pane (T 0.5), three
# views one after another (NEE on, NEE off, NEE on without the pane), each its own rest reference, the rays alone; NEE
# on = off in radiance within 4 x their paired SE over the floor's band; CONTROL: without the pane the band reads brighter
# by more than 4 SE (nee_pane_pair.js). 3 x 1,200 frames.
jah_gpu_row(rtreflect.nee_pane_pair CLASS engine FRAMES 3600
         COMMAND jahengine --script "${CMAKE_CURRENT_SOURCE_DIR}/nee_pane_pair.js" --test-doors --name rtreflect.nee_pane_pair
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(rtreflect.nee_pane_pair PROPERTIES TIMEOUT 60 LABELS "engine")

# rtreflect.walk_world / rtreflect.walk_world_hybrid (PHOTON-7 stage 6 commit 7; the lead's rulings: two arms after
# REFLECT-MOVING-1, round 5's measures; PHOTON-7-9A: the hybrid - screen first, then rays - is the one shape) — THE REFLECTION'S
# WALKING BARS: gi.walk_glass's walk with THE WORLD HELD (gi.freeze = 2: no cache work, the gather held, the reflections
# live), seeds 0 and 7919, against the frozen walk - GLOSSY by the NOISE MAP (rA - rB) / sqrt 2 and THE MIRROR by whole
# M1, each p99 <= 2 codes and share over one code <= 1 % (whole glossy M1 printed as information: the noise plus the
# signal) (walk_world.sh, walk_noise.py). One arm a row: walk_world = the hits flattened and the screen silent (reflect.flatHits, PHOTON-7-9A ruling (A)): the ray
# estimator and denoiser alone, the caches out - the stereo chain's route (stage 6's own bar); walk_world_hybrid = the hybrid on real hits, the product's walking reflection (no other walking row reads its hits: walk_world
# flattens them, gi.walk_glass is the unfrozen world). 960x540; four jahlab sessions each: the prime's 7 + three walks
# from `rest 1200 held` (HARNESS-3 (f); was 500 frames): flat 3 x 312 (rest 241) + 7 - each arm split by proof below.
if(TARGET jahlab)
    # rtreflect.walk_world SPLIT BY PROOF too (HARNESS-3 (f)): whole it ran 47.85 s, then 60.07 s (TIMEOUT) on a loaded box
    # at photon-7 188268ffc - the same chain as the real-hit arm's below.
    jah_gpu_row(rtreflect.walk_world.frozen CLASS engine TOKENS 8 FRAMES 319
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/walk_world.sh $<TARGET_FILE:jahlab> ${CMAKE_CURRENT_BINARY_DIR}/work/walk_world
                raysflat frozen
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(rtreflect.walk_world.frozen PROPERTIES TIMEOUT 60 LABELS "engine"
                         FIXTURES_SETUP rtreflect_walk_world_frozen)
    jah_gpu_row(rtreflect.walk_world.worldA CLASS engine TOKENS 8 FRAMES 312
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/walk_world.sh $<TARGET_FILE:jahlab> ${CMAKE_CURRENT_BINARY_DIR}/work/walk_world
                raysflat worldA
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(rtreflect.walk_world.worldA PROPERTIES TIMEOUT 60 LABELS "engine"
                         FIXTURES_SETUP rtreflect_walk_world_worldA
                         FIXTURES_REQUIRED rtreflect_walk_world_frozen DEPENDS rtreflect.walk_world.frozen)
    jah_gpu_row(rtreflect.walk_world.worldB CLASS engine TOKENS 8 FRAMES 312
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/walk_world.sh $<TARGET_FILE:jahlab> ${CMAKE_CURRENT_BINARY_DIR}/work/walk_world
                raysflat worldB
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(rtreflect.walk_world.worldB PROPERTIES TIMEOUT 60 LABELS "engine"
                         FIXTURES_REQUIRED "rtreflect_walk_world_frozen;rtreflect_walk_world_worldA"
                         DEPENDS rtreflect.walk_world.worldA)
    # rtreflect.walk_world_hybrid SPLIT BY PROOF (HARNESS-3 (f)): each walk from `rest 1200 held` (walk_world.sh says why) no
    # longer fits three in a row - a fixture chain on one work dir: .frozen (the prime + the frozen walk) -> .worldA (seed 0)
    # -> .worldB (seed 7919, then the noise map and the mirror's M1).
    # (each part by name: a loop's variable sends the selector to the whole directory - HARNESS-2's rule)
    jah_gpu_row(rtreflect.walk_world_hybrid.frozen CLASS engine TOKENS 8 FRAMES 906
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/walk_world.sh $<TARGET_FILE:jahlab>
                ${CMAKE_CURRENT_BINARY_DIR}/work/walk_world_hybrid hybrid frozen
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(rtreflect.walk_world_hybrid.frozen PROPERTIES TIMEOUT 60 LABELS "engine"
                         FIXTURES_SETUP rtreflect_walk_world_hybrid_frozen)
    jah_gpu_row(rtreflect.walk_world_hybrid.worldA CLASS engine TOKENS 8 FRAMES 899
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/walk_world.sh $<TARGET_FILE:jahlab>
                ${CMAKE_CURRENT_BINARY_DIR}/work/walk_world_hybrid hybrid worldA
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(rtreflect.walk_world_hybrid.worldA PROPERTIES TIMEOUT 60 LABELS "engine"
                         FIXTURES_SETUP rtreflect_walk_world_hybrid_worldA
                         FIXTURES_REQUIRED rtreflect_walk_world_hybrid_frozen DEPENDS rtreflect.walk_world_hybrid.frozen)
    jah_gpu_row(rtreflect.walk_world_hybrid.worldB CLASS engine TOKENS 8 FRAMES 869
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/walk_world.sh $<TARGET_FILE:jahlab>
                ${CMAKE_CURRENT_BINARY_DIR}/work/walk_world_hybrid hybrid worldB
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(rtreflect.walk_world_hybrid.worldB PROPERTIES TIMEOUT 60 LABELS "engine"
                         FIXTURES_REQUIRED "rtreflect_walk_world_hybrid_frozen;rtreflect_walk_world_hybrid_worldA"
                         DEPENDS rtreflect.walk_world_hybrid.worldA)
    # rtreflect.lag_law (PHOTON-7 stage 6, REFLECT-MOVING-1's row) — THE MOVING REFLECTION LAGS ITS CONVERGED PICTURE BY
    # NO MORE THAN ITS MEMORY AND ITS NOISE: the glass walk with the hits flattened and the screen silent (the ray estimator
    # and denoiser alone, the caches out: the stereo route - PHOTON-7-9A ruling (A)) and the world held, per glossy
    # pixel |walk - conv| <= (N - 1) |conv(k+1) - conv(k)| + 3 SE_walk + 1 at walk frames 14 / 28 / 59, the breaking
    # share <= 1 % (lag_law.sh; SE_walk through the door: the arm reflect.historyReadback's moving SE). 960x540.
    # SPLIT BY PROOF (URGENT #131, 2026-11-02: one row of 4,955 frames, 28.31 s solo, ran 56.27 s and timed out at 60.06 s
    # under two builds' load - #96's class, a row at the cap with no margin): ONE ROW PER WALK FRAME's LAW on one work
    # dir, ONE FIXTURE - .walk SETS IT UP (the prime + the world-held walk: its mode label and its dumps at k = 14 / 28 /
    # 59 kept, the shader cache snapshotted; 715 frames); .k14, .k28 and .k59 each REQUIRE it, in any order (each: the
    # world settled and held, its two converged poses on the walk's cache bytes, the law at its k; 1,840 frames);
    # .clean CLEANS IT UP (the dumps and the snapshot; no card) - ctest runs it after every part that ran, and `-R k28`
    # runs .walk, .k28, .clean. (URGENT #133: no DEPENDS between the parts - source.testing_rules R6.)
    # (each part by name: a loop's variable sends the selector to the whole directory - HARNESS-2's rule)
    jah_gpu_row(rtreflect.lag_law.walk CLASS engine TOKENS 8 FRAMES 715
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/lag_law.sh $<TARGET_FILE:jahlab> ${CMAKE_CURRENT_BINARY_DIR}/work/lag_law walk
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(rtreflect.lag_law.walk PROPERTIES TIMEOUT 60 LABELS "engine"
                         FIXTURES_SETUP rtreflect_lag_law_walk)
    jah_gpu_row(rtreflect.lag_law.k14 CLASS engine TOKENS 8 FRAMES 1840
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/lag_law.sh $<TARGET_FILE:jahlab> ${CMAKE_CURRENT_BINARY_DIR}/work/lag_law 14
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(rtreflect.lag_law.k14 PROPERTIES TIMEOUT 60 LABELS "engine"
                         FIXTURES_REQUIRED rtreflect_lag_law_walk)
    jah_gpu_row(rtreflect.lag_law.k28 CLASS engine TOKENS 8 FRAMES 1840
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/lag_law.sh $<TARGET_FILE:jahlab> ${CMAKE_CURRENT_BINARY_DIR}/work/lag_law 28
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(rtreflect.lag_law.k28 PROPERTIES TIMEOUT 60 LABELS "engine"
                         FIXTURES_REQUIRED rtreflect_lag_law_walk)
    jah_gpu_row(rtreflect.lag_law.k59 CLASS engine TOKENS 8 FRAMES 1840
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/lag_law.sh $<TARGET_FILE:jahlab> ${CMAKE_CURRENT_BINARY_DIR}/work/lag_law 59
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(rtreflect.lag_law.k59 PROPERTIES TIMEOUT 60 LABELS "engine"
                         FIXTURES_REQUIRED rtreflect_lag_law_walk)
    add_test(NAME rtreflect.lag_law.clean
             COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/lag_law.sh - ${CMAKE_CURRENT_BINARY_DIR}/work/lag_law clean)
    set_tests_properties(rtreflect.lag_law.clean PROPERTIES TIMEOUT 60 LABELS "engine"
                         FIXTURES_CLEANUP rtreflect_lag_law_walk)
    jah_no_display(rtreflect.lag_law.clean)
endif()

# rtreflect.still_after_stop (PHOTON-2 stage 1, its fix round and round 2's R1, rev 6's bars; split in round 4) — THE
# GLASS IS STILL AFTER A STOP: jahlab's stillness door on photon-glass after a walk inside one lattice cell and the
# path's teleport at equal placements — (a) no rise to the hold (the rise law), (a2) the lag law at the stop (each frame
# within its noise of the hold, R12), (b') the hold inside the window, 0 codes from it, no capped texel at it, (c) the mirror's estimator
# fixed, (d) walk vs teleport on the glossy panes; (f), the 4,096-sample reference, is a measurement over a row's
# minute (still_after_stop.sh says the law and the base). 960x540; two rows since 8B B2 (below).
# rtreflect.lamp_step_held (rev 6's (e), split out of the row above in round 4 so each runs its law under a minute) —
# a small lamp step held at rest against a session converged at the new light, each through the door's 1,200-frame
# window (HARNESS-3 (f); was 600 - the holds measured 522 / 622 at photon-7 188268ffc), each hold with no capped texel
# (lamp_step_held.sh). 960x540; two jahlab sessions, two rows: the reference's 1,222 frames, the step's `rest 1200`
# (234) + its door's 1,203 = 1,437.
if(TARGET jahlab)
    # rtreflect.still_after_stop SPLIT BY PROOF (PHOTON-7 8B B2: the hold at 828 since the stop counts samples - the
    # walk's 1,000-frame window and the path's two windows no longer fit one row): .hold (the walk alone: (a), (a2),
    # (b'), (c), (g); 231 + 500 + 1 frames - the 500-frame span PHOTON-7-9A's (b') law needs) and .path ((d), the walk and the teleport at equal placements at an equal
    # rest index before the hold - 450 frames each, per-index determinism; 231 + 2 x 450 + the bridge).
    jah_gpu_row(rtreflect.still_after_stop.hold CLASS engine FRAMES 732
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/still_after_stop.sh $<TARGET_FILE:jahlab>
                ${CMAKE_CURRENT_BINARY_DIR}/work/still_after_stop_hold hold
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    jah_gpu_row(rtreflect.still_after_stop.path CLASS engine FRAMES 1136
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/still_after_stop.sh $<TARGET_FILE:jahlab>
                ${CMAKE_CURRENT_BINARY_DIR}/work/still_after_stop_path path
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(rtreflect.still_after_stop.hold rtreflect.still_after_stop.path PROPERTIES TIMEOUT 60 LABELS "engine")
    # rtreflect.lamp_step_held SPLIT BY PROOF (HARNESS-3 (f): two 1,200-frame door windows - lamp_step_held.sh says the
    # sizing): .ref (the reference session + its own laws) -> .step (the step session's laws + (e)).
    jah_gpu_row(rtreflect.lamp_step_held.ref CLASS engine FRAMES 1222
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/lamp_step_held.sh $<TARGET_FILE:jahlab>
                ${CMAKE_CURRENT_BINARY_DIR}/work/lamp_step_held ref
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(rtreflect.lamp_step_held.ref PROPERTIES TIMEOUT 60 LABELS "engine"
                         FIXTURES_SETUP rtreflect_lamp_step_held_ref)
    jah_gpu_row(rtreflect.lamp_step_held.step CLASS engine FRAMES 1437
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/lamp_step_held.sh $<TARGET_FILE:jahlab>
                ${CMAKE_CURRENT_BINARY_DIR}/work/lamp_step_held step
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(rtreflect.lamp_step_held.step PROPERTIES TIMEOUT 60 LABELS "engine"
                         FIXTURES_REQUIRED rtreflect_lamp_step_held_ref DEPENDS rtreflect.lamp_step_held.ref)
    # rtreflect.nee_firefly (PHOTON-7 stage 11, 11-1b) - THE REFLECTION FINDS ITS EMITTERS BY NEXT-EVENT ESTIMATION:
    # photon-firefly (one small bright emitter over a rough metal plate), Both, the arm reflect.nee on and off: (a) the
    # table's one emitter, NEE rays with it on and none off, the cone's hit rate printed; (b) at rest frame 300 NEE's
    # still-converging texels at most a quarter of the BRDF-only's; (c) NEE's hold inside the window with no capped
    # texel, the control's none (nee_firefly.sh). 480x270; two jahlab sessions - about 1,500 frames.
    jah_gpu_row(rtreflect.nee_firefly CLASS engine FRAMES 1500
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/nee_firefly.sh $<TARGET_FILE:jahlab>
                ${CMAKE_CURRENT_BINARY_DIR}/work/nee_firefly
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(rtreflect.nee_firefly PROPERTIES TIMEOUT 60 LABELS "engine")
    # rtreflect.nee_pair (REFLECT-ESTIMATOR-1 stage 0b) - THE NEE + MIS HAS THE BRDF-ONLY ESTIMATOR's EXPECTATION, the
    # card guard of the shipped gate (engine.reflect_mis_expectation models it): photon-rough 480x270, the rays alone,
    # the rest's 4,096-sample reference with reflect.nee 1 and 0 - every strip's mean within 4 x the two references'
    # combined SE; CONTROL: NEE rays drawn and meeting the emitter on, none off (nee_pair.sh). Two jahlab sessions,
    # about 8,700 frames.
    jah_gpu_row(rtreflect.nee_pair CLASS engine FRAMES 8700
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/nee_pair.sh $<TARGET_FILE:jahlab>
                ${CMAKE_CURRENT_BINARY_DIR}/work/nee_pair
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(rtreflect.nee_pair PROPERTIES TIMEOUT 60 LABELS "engine")
    # rtreflect.c2_pair (REFLECT-ESTIMATOR-1 stage 0c; the lead's calls E and 4) - THE HIT's OWN SPECULAR WITH ITS PICKS
    # HAS ITS BRDF DRAW's EXPECTATION, AND THE PORTALS ARE PUBLISHED WHERE THE ROOM IS OPEN: photon-glass 480x270 (both
    # panes roughened to 1 and seen in the mirror, the sky at 10, the lamp on), the rest's 4,096-sample reference with
    # reflect.c2Picks 1 and 0 - the panes' mean IN RADIANCE (the linear shot; the lead's ruling 6) within 4 x the
    # references' combined SE; photon-glass publishes a portal holding the opening's centre, photon-sealed none; CONTROLS:
    # C2's portal and image parts > 0 at a pane pixel's pick (c2_pair.sh). Three jahlab sessions, about 9,100 frames.
    jah_gpu_row(rtreflect.c2_pair CLASS engine FRAMES 9100
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/c2_pair.sh $<TARGET_FILE:jahlab>
                ${CMAKE_CURRENT_BINARY_DIR}/work/c2_pair
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(rtreflect.c2_pair PROPERTIES TIMEOUT 60 LABELS "engine")
    # rtreflect.contact (PHOTON-7 stage 6, AB E15 / ONE_PICTURE C3; READ_A findings 1-2) - THE CONTACT MEETS ITS
    # REFLECTION AND NO RAY HITS ITS OWN SURFACE: the post foot's reflection starts at the contact line and its top edge
    # lies where the mirror puts it (the lifted mirror), within 1 px, from
    # 2.4 m and 1 m on photon-ramp; on photon-contact's CHAINED, CORRUGATED floor (parts of Atom's cut lie below level 0)
    # and the FLAT level-0 mirror beside it the seam, no dark pixel where the floors reflect the panel, no dark line
    # along a crease (its HELD picture: the shot at the rest, every reader held); at EACH distance rays.originCut 0
    # green on both level-0 floors (the float-only control) and rays.originPoint 0 red on the chained floor at 2.4 m
    # (contact.sh). ONE ROW PER PROOF (the lead's ruling on GATHER-TRUTH-1 launch 42): .seam laws (a)-(c), 1920x1080,
    # two jahlab sessions, eight shots of 50 frames - 400 frames; .crease law (d), its own session, the rest from a
    # fresh boot, every reader held (LAB REST after 379 frames).
    jah_gpu_row(rtreflect.contact.seam CLASS engine FRAMES 400
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/contact.sh $<TARGET_FILE:jahlab>
                ${CMAKE_CURRENT_BINARY_DIR}/work/contact_seam seam
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(rtreflect.contact.seam PROPERTIES TIMEOUT 60 LABELS "engine")
    jah_gpu_row(rtreflect.contact.crease CLASS engine FRAMES 380
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/contact.sh $<TARGET_FILE:jahlab>
                ${CMAKE_CURRENT_BINARY_DIR}/work/contact_crease crease
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(rtreflect.contact.crease PROPERTIES TIMEOUT 60 LABELS "engine")
    # rtreflect.mirror_blend (PHOTON-7 stage 6, READ_B F2; RESTORED by PHOTON-7-9A - the hybrid's own blend) - THE MIRROR
    # TAKES THE COIN'S EXPECTATION: on photon-glass's mirror, seen from 3 m up at three poses of a slow pan (where the
    # camera-reversal fade crosses one half inside it), the screen's share of the hybrid picture (B - R, R the ray's own
    # picture under the test arm reflect.screenOff, taken twice - the control) never steps from nothing to the whole
    # screen-ray difference between neighbouring pixels away from the ray picture's edges; the base's fixed coin did,
    # along a seam (mirror_blend.sh). 960x540; one jahlab session, 156 frames.
    jah_gpu_row(rtreflect.mirror_blend CLASS engine FRAMES 156
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/mirror_blend.sh $<TARGET_FILE:jahlab>
                ${CMAKE_CURRENT_BINARY_DIR}/work/mirror_blend
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(rtreflect.mirror_blend PROPERTIES TIMEOUT 60 LABELS "engine")
    # rtreflect.sky_invariant (PHOTON-7-9A, the lead's ruling R6) - A SEALED ROOM IS THE SAME UNDER ANY SKY: photon-sealed
    # (photon-glass's fixture in the closed shell) under two skies (`sky brightness 4` + `sky rayleigh 3`) gives EXACT equal
    # codes (sky_invariant.sh says the physics). ONE ROW PER PROOF: .first = a new scene's build frames k1..k8 on ONE
    # schedule (every sky set by verbs), bounded by the first frames' own noise measured in the same run (a third session
    # of the first sky's lines; + the control: photon-glass, whose 1 m opening lets the sky in, must differ at k8; five
    # sessions, 16 frames each), .hold = the hold (`rest 1200 held`, two sessions: exact codes). Each session declares its
    # route through the lab's `routes` verb. 960x540. FRAMES counted from the runs (LAB END): .first 5 sessions x 17 = 85
    # (2026-11-30); .hold 543 + 560 = 1103 (each rest + 3, the rest past its release: REDS-C8, 2026-12-04).
    jah_gpu_row(rtreflect.sky_invariant.first CLASS engine FRAMES 85
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/sky_invariant.sh $<TARGET_FILE:jahlab>
                ${CMAKE_CURRENT_BINARY_DIR}/work/sky_invariant_first first
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    jah_gpu_row(rtreflect.sky_invariant.hold CLASS engine FRAMES 1103
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/sky_invariant.sh $<TARGET_FILE:jahlab>
                ${CMAKE_CURRENT_BINARY_DIR}/work/sky_invariant_hold hold
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(rtreflect.sky_invariant.first rtreflect.sky_invariant.hold PROPERTIES TIMEOUT 60 LABELS "engine")
    # rtreflect.flat_mirror (FLAT-MIRROR-1 stage 2; the lead's rulings spikes/flat-mirror-1/RULINGS.md 1 and 3) - A FLAT
    # MIRROR's IMAGE IS THE MIRRORED CAMERA's PICTURE: jahlab's flat-mirror at 480x270, the real view against the camera
    # reflected about the panel's plane, flipped in x (flat_mirror.sh says the derivations, flat_mirror.py the laws).
    # SPLIT BY PROOF (RULINGS.md 3): .held SETS UP the fixture - one session holding both views twice, the second time on
    # the lobe draw's seed 7919 (8,561 frames, LAB END); .image (the share over 2 codes within the same run's noise pair),
    # .edges (the mirrored checker off its analytic edges) and .sparkles (LAW 1's family-wise max at rest) each REQUIRE it
    # and read its pictures, booting nothing; .clean (no card) removes them after every part that ran. .moving stands
    # alone: the walk's seed twins (two sessions). (each part by name: a loop's variable sends the selector to the whole
    # directory - HARNESS-2's rule)
    jah_gpu_row(rtreflect.flat_mirror.held CLASS engine FRAMES 8561
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/flat_mirror.sh $<TARGET_FILE:jahlab> ${CMAKE_CURRENT_BINARY_DIR}/work/flat_mirror held
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(rtreflect.flat_mirror.held PROPERTIES TIMEOUT 60 LABELS "engine"
                         FIXTURES_SETUP rtreflect_flat_mirror_held)
    jah_gpu_row(rtreflect.flat_mirror.image CLASS engine FRAMES 0
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/flat_mirror.sh $<TARGET_FILE:jahlab> ${CMAKE_CURRENT_BINARY_DIR}/work/flat_mirror image
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    jah_gpu_row(rtreflect.flat_mirror.edges CLASS engine FRAMES 0
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/flat_mirror.sh $<TARGET_FILE:jahlab> ${CMAKE_CURRENT_BINARY_DIR}/work/flat_mirror edges
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    jah_gpu_row(rtreflect.flat_mirror.sparkles CLASS engine FRAMES 0
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/flat_mirror.sh $<TARGET_FILE:jahlab> ${CMAKE_CURRENT_BINARY_DIR}/work/flat_mirror sparkles
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(rtreflect.flat_mirror.image rtreflect.flat_mirror.edges rtreflect.flat_mirror.sparkles PROPERTIES
                         TIMEOUT 60 LABELS "engine" FIXTURES_REQUIRED rtreflect_flat_mirror_held)
    add_test(NAME rtreflect.flat_mirror.clean
             COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/flat_mirror.sh - ${CMAKE_CURRENT_BINARY_DIR}/work/flat_mirror clean)
    set_tests_properties(rtreflect.flat_mirror.clean PROPERTIES TIMEOUT 60 LABELS "engine"
                         FIXTURES_CLEANUP rtreflect_flat_mirror_held)
    jah_no_display(rtreflect.flat_mirror.clean)
    jah_gpu_row(rtreflect.flat_mirror.moving CLASS engine FRAMES 3012
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/flat_mirror.sh $<TARGET_FILE:jahlab> ${CMAKE_CURRENT_BINARY_DIR}/work/flat_mirror_moving moving
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(rtreflect.flat_mirror.moving PROPERTIES TIMEOUT 60 LABELS "engine")
    # rtreflect.release_no_pop (REDS-C8, the lead's rulings 1, 4 and 15) - A REST's RELEASE DOES NOT POP, AND ITS RE-REST IS
    # NO SLOWER THAN THE REST: photon-sealed at sky_invariant's view, one stillness window from the stop, two cases (the room
    # as built; the lamp at 100x with the mirror white); a rest that saw an input owed releases on the frame it would hold
    # (every texel re-rests on the settled inputs), across the release and the re-rest the shown picture moves by at most
    # one code a frame (the shown pixel's walk), and the re-rest takes no more frames than the rest it replaces - with its
    # controls: a release ran, and the view holds after it in the window (release_no_pop.sh says the laws). The picture
    # judged is the AA's input (`row aaDesktop 0`, the lead's ruling 7: SMAA's edge amplification is U.6's). 960x540; two
    # sessions, FRAMES counted from the run (LAB END: 654 + 814).
    jah_gpu_row(rtreflect.release_no_pop CLASS engine FRAMES 1468
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/release_no_pop.sh $<TARGET_FILE:jahlab>
                ${CMAKE_CURRENT_BINARY_DIR}/work/release_no_pop
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(rtreflect.release_no_pop PROPERTIES TIMEOUT 60 LABELS "engine")
    # rtreflect.release_no_pop.pane (REDS-C8, the lead's ruling 23) - the release behind a plain alpha-blended box (a = 0.25)
    # is walked: a blended surface keeps the composite's alpha (only particles and billboards mark coverage).
    jah_gpu_row(rtreflect.release_no_pop.pane CLASS engine FRAMES 683
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/release_no_pop.sh $<TARGET_FILE:jahlab>
                ${CMAKE_CURRENT_BINARY_DIR}/work/release_no_pop_pane pane
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(rtreflect.release_no_pop.pane PROPERTIES TIMEOUT 60 LABELS "engine")
    # rtreflect.walk_real_change.step / .particles (REDS-C8, the lead's rulings 17 (i), 17'' and 20 (a)) - A REAL CHANGE IS
    # NEVER LAGGED BY THE SHOWN PIXEL's WALK (rq_reflect_walk.comp), one case a row: .step - the lamp stepped 4x mid-walk
    # shows on the mirror in its first frame (> 1 code) and the walk stays off until the rest stops again; .particles - an
    # emitter playing before the mirror at rest (the bloom off) is never walked nor smeared and the release fires under it
    # (the coverage mark, ruling 22'); a frozen session measures the step a cover leaves unwalked; .clocked - a scrolling
    # material keeps the wait (the walk never runs, the release waits).
    # walk_real_change.sh says the laws and controls. The AA's input judged (`row aaDesktop 0`). 960x540; FRAMES from the runs.
    jah_gpu_row(rtreflect.walk_real_change.step CLASS engine FRAMES 1153
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/walk_real_change.sh $<TARGET_FILE:jahlab>
                ${CMAKE_CURRENT_BINARY_DIR}/work/walk_real_change_step step
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    jah_gpu_row(rtreflect.walk_real_change.particles CLASS engine FRAMES 1426
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/walk_real_change.sh $<TARGET_FILE:jahlab>
                ${CMAKE_CURRENT_BINARY_DIR}/work/walk_real_change_particles particles
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    jah_gpu_row(rtreflect.walk_real_change.clocked CLASS engine FRAMES 713
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/walk_real_change.sh $<TARGET_FILE:jahlab>
                ${CMAKE_CURRENT_BINARY_DIR}/work/walk_real_change_clocked clocked
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(rtreflect.walk_real_change.step rtreflect.walk_real_change.particles
                         rtreflect.walk_real_change.clocked PROPERTIES TIMEOUT 60 LABELS "engine")
endif()
