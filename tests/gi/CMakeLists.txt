# tests/gi - THE ROWS OF THIS FOLDER THAT STAY IN STUDIO's SUITE (they need the app, or die with the old module); the engine's
# rows, and the targets and sources both use, are irisgl/tests/gi (WORKSPACE-CLEANUP 4B.5).
find_package(Qt6 REQUIRED COMPONENTS Gui)
find_package(Qt6 REQUIRED COMPONENTS Gui)

# THE CASCADE SUITE, PLAIN AND UNDER ASan (ROUTE-ROWS-1 stage 3; TEST-STREAMLINE-1's ruling of 2026-11-03: gi.cascades' laws
# ran ONLY as the gi.cascades_asan.* rows - URGENT #59 - and none was in FAST). ONE SOURCE, TWO BINARIES: test_gi_cascades
# (JahshakaEngine) runs the six parts as gi.cascades.<part>, every pass's guards; test_gi_cascades_asan (JahshakaEngineAsan)
# runs the same six as gi.cascades.<part>_asan, their `long` twins (source.testing_rules R17: one source, one argv, one
# environment but the sanitizer's options, one frame count): FAST drops them, a feature end reaching them and LONG run them.
# WHY A SANITIZER TWIN (PHOTON_SPEC G1, round-2 F1): the per-cascade dirty path replaces a live cascade's VOXELISER under a
# kept VctLighting, and every failure path around that swap is a candidate use-after-free: the lighting holds the voxeliser
# by raw pointer and `fillConstBufferData` walks it on every pass. Case 13 forces a throw on the far side of the swap on
# purpose; a build that deletes the replacement there reads freed memory on the next frame, and the _asan binary says so.
# SIX ROWS, ONE PROOF EACH (HARNESS-2, 2026-10-29; split by proof, the test_engine_asan.partN precedent). The one row
# gi.cascades_asan (deleted) ran all 23 sub-cases in one process: 50.68 s, over the 45-s quiet law. Every case keeps its frames
# and its bars; a part stages the state an earlier case used to leave (test_gi_cascades.cpp's header). Every part runs on the
# rays (the gather: the minimum GPU traces) and declares its route on its chain's first frame.
# FRAMES: the part's own count (it prints "frames rendered"). Each row is the END-TO-END PROOF of one law of the chain:
#   .schedule  THE CAMERA'S SCHEDULE: an open builds once where the camera is, rest costs nothing, a sway inside the band costs
#              nothing, a scroll pays at most one cascade a frame, a teleport is N counted rebuilds and never black, the near
#              field holds over a walk, every centre sits on its quantum's lattice.
#   .faults    A FAILED REBUILD CHANGES NOTHING BUT THE CLOCK (cases 11, 13): the use-after-free class the twin exists for -
#              the failure paths around a cascade's voxeliser.
#   .edits     AN EDIT RE-VOXELISES EXACTLY THE CASCADES THAT HOLD IT, never the whole chain - a boxed edit as REGION
#              rebuilds in every cascade its box reaches, in the frame (A1), one with no box one cascade a frame (case 7's
#              edits, 14's budget, 15/15b's merged dirty boxes and their light resting at a fresh build's).
#   .ambient   THE CHAIN CARRIES THE AMBIENT AS ONE CASCADE DOES, diffuse and open-space specular, each within a code (4, 7).
#   .mover     A DECLARED MOVER IS LIT AT THE POSE IT IS IN, on the gather, at three poses of cascade 0: at rest a fresh
#              build's within a code, and the motion's residue within the history's lag of the rest (case 12's derivation);
#              on the motion's last frame no cell a fresh build lights at the turner is dark in any cascade's store (A2).
#   .still     A STILL TURNED BY SCRIPT: at rest a fresh build's within a code (the mirror's move quantum printed).
# (every row NAMED, never a loop variable: the selector resolves a set_tests_properties by the rows it names, and an
# unresolved name falls back to the whole directory)
add_executable(test_gi_cascades test_gi_cascades.cpp)
set_target_properties(test_gi_cascades PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_gi_cascades PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_gi_cascades PRIVATE JahshakaEngine)
add_dependencies(test_gi_cascades JahshakaEngineMedia)
jah_gpu_row(gi.cascades.schedule CLASS engine COMMAND test_gi_cascades schedule
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
jah_gpu_row(gi.cascades.faults CLASS engine COMMAND test_gi_cascades faults
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
jah_gpu_row(gi.cascades.edits CLASS engine COMMAND test_gi_cascades edits
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
jah_gpu_row(gi.cascades.ambient CLASS engine COMMAND test_gi_cascades ambient
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
jah_gpu_row(gi.cascades.mover CLASS engine COMMAND test_gi_cascades mover
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
jah_gpu_row(gi.cascades.still CLASS engine COMMAND test_gi_cascades still
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
# (TIMEOUT 60, the law's cap; each part priced by the build server from its own runs)
set_tests_properties(gi.cascades.schedule gi.cascades.faults gi.cascades.edits gi.cascades.ambient gi.cascades.mover
                     gi.cascades.still PROPERTIES TIMEOUT 60 LABELS "engine" RESOURCE_LOCK gi_chain COST ${JAH_COST_GI_CHAIN})
set_tests_properties(gi.cascades.schedule PROPERTIES JAHSHAKA_TEST_FRAMES 1077)
set_tests_properties(gi.cascades.faults PROPERTIES JAHSHAKA_TEST_FRAMES 90)
set_tests_properties(gi.cascades.edits PROPERTIES JAHSHAKA_TEST_FRAMES 613)
set_tests_properties(gi.cascades.ambient PROPERTIES JAHSHAKA_TEST_FRAMES 178)
set_tests_properties(gi.cascades.mover PROPERTIES JAHSHAKA_TEST_FRAMES 601)
set_tests_properties(gi.cascades.still PROPERTIES JAHSHAKA_TEST_FRAMES 243)
if(JAHSHAKA_ASAN AND TARGET JahshakaEngineAsan)
    add_executable(test_gi_cascades_asan test_gi_cascades.cpp)
    set_target_properties(test_gi_cascades_asan PROPERTIES
        AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
        CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
        BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
        INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
    target_compile_definitions(test_gi_cascades_asan PRIVATE
        JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
        JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
    target_link_libraries(test_gi_cascades_asan PRIVATE JahshakaEngineAsan)
    jah_on_demand(test_gi_cascades_asan)   # out of the default build: built by the rows that run it (tests/CMakeLists.txt)
    add_dependencies(test_gi_cascades_asan JahshakaEngineMedia)
    target_compile_options(test_gi_cascades_asan PRIVATE -fsanitize=address -fno-omit-frame-pointer)
    target_link_options(test_gi_cascades_asan PRIVATE -fsanitize=address)
    jah_gpu_row(gi.cascades.schedule_asan CLASS engine COMMAND test_gi_cascades_asan schedule
             WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
    jah_gpu_row(gi.cascades.faults_asan CLASS engine COMMAND test_gi_cascades_asan faults
             WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
    jah_gpu_row(gi.cascades.edits_asan CLASS engine COMMAND test_gi_cascades_asan edits
             WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
    jah_gpu_row(gi.cascades.ambient_asan CLASS engine COMMAND test_gi_cascades_asan ambient
             WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
    jah_gpu_row(gi.cascades.mover_asan CLASS engine COMMAND test_gi_cascades_asan mover
             WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
    jah_gpu_row(gi.cascades.still_asan CLASS engine COMMAND test_gi_cascades_asan still
             WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
    # LeakSanitizer off for the same reason test_engine_asan turns it off (the only leaks are inside libdbus via the Vulkan
    # loader's device-select layer); use-after-free detection is the point and stays on.
    set_tests_properties(gi.cascades.schedule_asan gi.cascades.faults_asan gi.cascades.edits_asan gi.cascades.ambient_asan
                         gi.cascades.mover_asan gi.cascades.still_asan PROPERTIES TIMEOUT 60 LABELS "engine;long"
        RESOURCE_LOCK gi_chain COST ${JAH_COST_GI_CHAIN}
        ENVIRONMENT "${JAH_ASAN_ENGINE_OPTIONS}")
    set_tests_properties(gi.cascades.schedule_asan PROPERTIES JAHSHAKA_TEST_FRAMES 1077)
    set_tests_properties(gi.cascades.faults_asan PROPERTIES JAHSHAKA_TEST_FRAMES 90)
    set_tests_properties(gi.cascades.edits_asan PROPERTIES JAHSHAKA_TEST_FRAMES 613)
    set_tests_properties(gi.cascades.ambient_asan PROPERTIES JAHSHAKA_TEST_FRAMES 178)
    set_tests_properties(gi.cascades.mover_asan PROPERTIES JAHSHAKA_TEST_FRAMES 601)
    set_tests_properties(gi.cascades.still_asan PROPERTIES JAHSHAKA_TEST_FRAMES 243)
endif()

# CLOUDS-2D-3: THE CLOUD LAYER'S PHYSICS — a sheet never adds light (a full deck at
# every sun height and density leaves the ground at most as bright as the clear
# sky; a half deck's tile mean likewise, its shadows brighter than a full deck's)
# and (shape) the field's blob sizes, edge ramp in km and period. Mirror-linked:
# the document's clouds block through the mirror is the product's path.
add_executable(test_cloud_2d test_cloud_2d.cpp
    ${CMAKE_SOURCE_DIR}/irisgl/mirror/scenemirror.cpp)
set_target_properties(test_cloud_2d PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_include_directories(test_cloud_2d PRIVATE ${CMAKE_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/irisgl
    ${CMAKE_SOURCE_DIR}/irisgl/thirdparty/bullet3/src)
target_compile_definitions(test_cloud_2d PRIVATE
    JAHSHAKA_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_cloud_2d PRIVATE IrisGL JahshakaEngine Qt6::Gui)
add_dependencies(test_cloud_2d JahshakaEngineMedia)
jah_gpu_row(cloud_2d.energy CLASS engine COMMAND test_cloud_2d energy
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(cloud_2d.energy PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
                     TIMEOUT 60 LABELS "engine")
set_tests_properties(cloud_2d.energy PROPERTIES JAHSHAKA_TEST_FRAMES 329)

# gi.directional_seam (PHOTON-7 stage 1, AB A11; stage 1's read F2) — THE PACKED HALVES OF A DIRECTIONAL VOLUME DO NOT
# BLEED INTO EACH OTHER, AT ANY LEVEL: the hit read at either x face of every cascade, the first half's +x face at levels
# 0 / 0.5 / last / past it, the read past the last level, and a fractional level at a face under a roofed strip
# (test_gi_seam.cpp says the laws; (3) and (4) red on stage 1's tip). A fixture, the High chain.
add_executable(test_gi_seam test_gi_seam.cpp)
set_target_properties(test_gi_seam PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_gi_seam PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_gi_seam PRIVATE JahshakaEngine)
add_dependencies(test_gi_seam JahshakaEngineMedia)
jah_gpu_row(gi.directional_seam CLASS engine COMMAND test_gi_seam
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.directional_seam PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
                     TIMEOUT 60 LABELS "engine")
# THE FRAMES: 24 to the chain's rest, 3 to cascade 0's rebuild under the roof (measured), 12 after it, 2 at the end
set_tests_properties(gi.directional_seam PROPERTIES JAHSHAKA_TEST_FRAMES 41)

# gi.scroll_lag (PHOTON-7 stage 2, THE SCHEDULE) — CASCADE 0 IS NEVER QUEUED BEHIND THE CHAIN: each desktop tier's
# scroll counts (the motion slack at 1.4 m/s) against the stated table; at Epic a 1.4 m/s dolly holds cascade 0's lag
# at most 4 frames and every cascade's within its own slack, a 0.25 m/frame fly cascade 0's at most one step (the
# door: CascadeStatus::lagLast / lagMax). A fixture.
add_executable(test_gi_scroll_lag test_gi_scroll_lag.cpp)
set_target_properties(test_gi_scroll_lag PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_gi_scroll_lag PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_gi_scroll_lag PRIVATE JahshakaEngine)
add_dependencies(test_gi_scroll_lag JahshakaEngineMedia)
jah_gpu_row(gi.scroll_lag CLASS engine COMMAND test_gi_scroll_lag
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.scroll_lag PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
                     TIMEOUT 60 LABELS "engine")
set_tests_properties(gi.scroll_lag PROPERTIES JAHSHAKA_TEST_FRAMES 794)

# gi.field_oracle (PHOTON-7 stage 5, 5-4) — THE FIELD REFINES ONLY WHAT CHANGED, AND WHAT IT KEEPS IS STILL RIGHT: a lamp
# step in the leak room, every probe against a whole re-solve (test_gi_field_oracle.cpp says the laws). A fixture.
add_executable(test_gi_field_oracle test_gi_field_oracle.cpp)
set_target_properties(test_gi_field_oracle PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_gi_field_oracle PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_gi_field_oracle PRIVATE JahshakaEngine)
add_dependencies(test_gi_field_oracle JahshakaEngineMedia)
# (THREE ROWS, PHOTON-7 stage 7: whole past a fixture's 10 s budget - each part its own fixtures: the leak room's step
# against its oracle (1), (2), (7); `_marks` the two sealed rooms and the open step (3), (4); `_shells` the probes outside
# cascade 0 and the cone shells (5), (6); every bar unchanged.)
jah_gpu_row(gi.field_oracle CLASS engine COMMAND test_gi_field_oracle step
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
jah_gpu_row(gi.field_oracle_marks CLASS engine COMMAND test_gi_field_oracle marks
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
jah_gpu_row(gi.field_oracle_shells CLASS engine COMMAND test_gi_field_oracle shells
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
# gi.field_oracle_orbit (REDS-C2 (5)): (7) under the forced orbit (the test door gi.orbitSteps at 500) - the bounce's
# write holds' caps, which no other row reaches (at the real r the caps are inert but at the floor or r > ~0.94).
jah_gpu_row(gi.field_oracle_orbit CLASS engine COMMAND test_gi_field_oracle orbit
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
# gi.cache_level_picture (PHOTON-7 stage 10-3, the lead's ruling): (6c), the picture at cascade 0's two reachable
# placements, the camera still - the caches' camera-independent footprint level held to what reaches a reader.
jah_gpu_row(gi.cache_level_picture CLASS engine COMMAND test_gi_field_oracle picture
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.field_oracle gi.field_oracle_marks gi.field_oracle_shells gi.field_oracle_orbit
                     gi.cache_level_picture PROPERTIES
                     ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60 LABELS "engine")
set_tests_properties(gi.field_oracle PROPERTIES JAHSHAKA_TEST_FRAMES 780)
set_tests_properties(gi.field_oracle_marks PROPERTIES JAHSHAKA_TEST_FRAMES 1508)
set_tests_properties(gi.field_oracle_shells PROPERTIES JAHSHAKA_TEST_FRAMES 949)
set_tests_properties(gi.field_oracle_orbit PROPERTIES JAHSHAKA_TEST_FRAMES 910)
set_tests_properties(gi.cache_level_picture PROPERTIES JAHSHAKA_TEST_FRAMES 666)
jah_gpu_row(gi.mover_bus_geometry CLASS engine COMMAND test_gi_mover_geometry bus_geometry
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
jah_gpu_row(gi.mover_lamp_step CLASS engine COMMAND test_gi_mover_geometry lamp
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
jah_gpu_row(gi.mover_gi_off_removal CLASS engine COMMAND test_gi_mover_geometry gi_off_removal
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")

set_tests_properties(gi.mover_bus_geometry gi.mover_lamp_step gi.mover_gi_off_removal PROPERTIES
                     ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60 LABELS "engine")
set_tests_properties(gi.mover_bus_geometry PROPERTIES JAHSHAKA_TEST_FRAMES 234)
set_tests_properties(gi.mover_lamp_step PROPERTIES JAHSHAKA_TEST_FRAMES 129)
set_tests_properties(gi.mover_gi_off_removal PROPERTIES JAHSHAKA_TEST_FRAMES 143)   # (the fixture's own count, its green run)

# gi.share_law (BISTRO-REST-1) - THE HIT READ's BOUNCE SHARE IS LINEAR IN THE STORE IT READS: the shipped share
# (jah_rq_hit.glsl, through Engine::giShareLaw's test-only job) continuous and monotone across the dim range, the read's
# slope 1, and two halves of one cell reading each other converging to S/(1 - rho F) with no period-2
# (test_gi_share_law.cpp says the laws). An engine fixture: one dispatch.
add_executable(test_gi_share_law test_gi_share_law.cpp)
set_target_properties(test_gi_share_law PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_gi_share_law PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_gi_share_law PRIVATE JahshakaEngine)
add_dependencies(test_gi_share_law JahshakaEngineMedia)
jah_gpu_row(gi.share_law CLASS engine FRAMES 2 COMMAND test_gi_share_law
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.share_law PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60 LABELS "engine")

# gi.hit_on_plane (SKY-LEAK-1, the lead's ruling 12) - A HIT ON A TEXEL PLANE READS THE FACE'S OWN LIGHT; A HIT OFF IT READS
# ITS OWN TEXEL: the hit's store read (jah_rq_hit.glsl, the shipped include) over gi.share_law's fixture job, mode 2 - a face
# on a texel plane read from a float's breadth below it, and hits off the plane (test_gi_hit_on_plane.cpp says the laws).
# The guard gi.hit_voxel was until TEST-CUT-1 stage 4. An engine fixture: one dispatch.
add_executable(test_gi_hit_on_plane test_gi_hit_on_plane.cpp)
set_target_properties(test_gi_hit_on_plane PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_gi_hit_on_plane PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_gi_hit_on_plane PRIVATE JahshakaEngine)
add_dependencies(test_gi_hit_on_plane JahshakaEngineMedia)
jah_gpu_row(gi.hit_on_plane CLASS engine FRAMES 2 COMMAND test_gi_hit_on_plane
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.hit_on_plane PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60 LABELS "engine")
jah_gpu_row(gi.feedback_closed_box.fixed CLASS engine FRAMES 202 COMMAND test_gi_feedback_closed_box box.fixed
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
jah_gpu_row(gi.feedback_closed_box.open CLASS engine FRAMES 37 COMMAND test_gi_feedback_closed_box open
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
# gi.feedback_closed_box.first (GATHER-TRUTH-1 stage 7, the B5 train's chainOwed finding): the box's FIRST build with the
# bounce off, its rest read from the first frame with no grace - the first frame GiStatus::chainOwed reads 0 is a rest,
# every cascade's half store word for word the same over the window after it (a cascade's owed light landing after it is red)
jah_gpu_row(gi.feedback_closed_box.first CLASS engine FRAMES 40 COMMAND test_gi_feedback_closed_box box.first
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
jah_gpu_row(gi.feedback_closed_box.relight CLASS engine FRAMES 80 COMMAND test_gi_feedback_closed_box box.relight
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
jah_gpu_row(gi.feedback_closed_box.up CLASS engine FRAMES 203 COMMAND test_gi_feedback_closed_box box.up
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
jah_gpu_row(gi.feedback_closed_box.down CLASS engine FRAMES 301 COMMAND test_gi_feedback_closed_box box.down
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
# .same (MATERIAL-SWAP-1 stage 0 (c)): the emitters swapped to NEW materials EQUAL to the old at the first rest - the
# inputs unchanged, so the store's rest after it holds within the band's 2B of the first (FeedbackRestLaw.h)
jah_gpu_row(gi.feedback_closed_box.same CLASS engine FRAMES 238 COMMAND test_gi_feedback_closed_box box.same
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
# .wake (the B6 train's final read): a black, non-specular cube lit by the walls' bounce alone, swapped at the first rest to
# the walls' white of the same coverage - a Material swap's bricks are FRESH (their sensitivity measured the old material):
# they wake, and the swap's rest holds within 2B of a whole build's (the fixture's (w))
jah_gpu_row(gi.feedback_closed_box.wake CLASS engine FRAMES 456 COMMAND test_gi_feedback_closed_box box.wake
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
# .wake_ambient (the B6 train's second final read): .wake with a new ambient on every frame of the swap's window - the
# swap's region serviced on a whole activation's frame (an environment change); its bricks are fresh in their own state
# on that path too (the fixture's (w'))
jah_gpu_row(gi.feedback_closed_box.wake_ambient CLASS engine FRAMES 458 COMMAND test_gi_feedback_closed_box box.wake_ambient
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
jah_gpu_row(gi.feedback_closed_box.lamp.down CLASS engine FRAMES 313 COMMAND test_gi_feedback_closed_box lamp.down
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
jah_gpu_row(gi.feedback_closed_box.scroll CLASS engine FRAMES 204 COMMAND test_gi_feedback_closed_box scroll
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
jah_gpu_row(gi.feedback_closed_box.lamp.up CLASS engine FRAMES 210
         COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/feedback_lamp.sh $<TARGET_FILE:test_gi_feedback_closed_box>
                 ${CMAKE_CURRENT_BINARY_DIR}/work/feedback_lamp.up lamp.up
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
jah_gpu_row(gi.feedback_closed_box.room CLASS engine FRAMES 170
         COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/feedback_lamp.sh $<TARGET_FILE:test_gi_feedback_closed_box>
                 ${CMAKE_CURRENT_BINARY_DIR}/work/feedback_room room
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
jah_gpu_row(gi.feedback_closed_box.room_geom CLASS engine FRAMES 148
         COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/feedback_lamp.sh $<TARGET_FILE:test_gi_feedback_closed_box>
                 ${CMAKE_CURRENT_BINARY_DIR}/work/feedback_room_geom room geom
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.feedback_closed_box.fixed gi.feedback_closed_box.open
                     gi.feedback_closed_box.relight gi.feedback_closed_box.first
                     gi.feedback_closed_box.up gi.feedback_closed_box.down gi.feedback_closed_box.same
                     gi.feedback_closed_box.wake gi.feedback_closed_box.wake_ambient
                     gi.feedback_closed_box.lamp.up gi.feedback_closed_box.lamp.down
                     gi.feedback_closed_box.room gi.feedback_closed_box.room_geom
                     gi.feedback_closed_box.scroll
                     PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60 LABELS "engine")

foreach(_pf "bars|80" "seam|96")
    string(REPLACE "|" ";" _p "${_pf}")
    list(GET _p 0 _part)
    list(GET _p 1 _f)
    jah_gpu_row(gi.leak_room.${_part} CLASS engine FRAMES ${_f} COMMAND test_gi_leak_room ${_part}
             WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
    set_tests_properties(gi.leak_room.${_part} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60 LABELS "engine")
endforeach()

# gi.small_emitter (PHOTON-7 stage 10-3; L9 is physics) - A SMALL OBJECT IS GEOMETRY AT EVERY CASCADE: a 0.20 m emitter
# 3 m from a mirror is in cascades 2 and 3 (their stores hold it by its coverage; the view gathers)
# (test_gi_small_emitter.cpp says the law). RED before: the sub-voxel
# cull (rule 2) left it out of c2 and c3. A fixture.
add_executable(test_gi_small_emitter test_gi_small_emitter.cpp)
set_target_properties(test_gi_small_emitter PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_gi_small_emitter PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_gi_small_emitter PRIVATE JahshakaEngine)
add_dependencies(test_gi_small_emitter JahshakaEngineMedia)
jah_gpu_row(gi.small_emitter CLASS engine FRAMES 116 COMMAND test_gi_small_emitter
            WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.small_emitter PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60 LABELS "engine")

# gi.bounce_series.<tier> (PHOTON-7 stage 4; SPECS/PHOTON_7_SPEC.md stage 4) — THE BOUNCES CONVERGE BY FEEDBACK TO THE
# SERIES' LIMIT, read in the voxel store, at High and Epic (a fixture's 10 s budget): a sealed 8 x 4 x 8 m room of emissive
# walls at albedo 0.5 - the feedback at its rest within one code of a 64-pass Jacobi over cascade 0 (the measuring door
# gi.bounceJacobi), the Jacobi within a store step of the sealed room's lobe-true fixed point (GATHER-TRUTH-1 stage 0:
# irisgl/tests/gi/reference/room_bounce_series.ref over the voxels read; the escape e MEASURED by its sky-leak arm, printed), and
# the operator's own arm (the sky held at E / (1 - a')) converging to it (test_gi_bounce_series.cpp says the laws). A fixture.
add_executable(test_gi_bounce_series test_gi_bounce_series.cpp)
set_target_properties(test_gi_bounce_series PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_gi_bounce_series PRIVATE
    JAH_GI_REFERENCE_DIR="${JAH_IRISGL_DIR}/tests/gi/reference/"
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_gi_bounce_series PRIVATE JahshakaEngine)
add_dependencies(test_gi_bounce_series JahshakaEngineMedia)
# (High and Epic: ONE SESSION A TIER on ONE boot, A VERDICT PER PART (TEST-COST-1 B2, the lead's ruling 2026-12-08; the
# fixture's `<tier> --session <row> <part>...` through irisgl/tests/support/session_run.py): whole they passed the fixture's 10 s
# budget (PHOTON-7 stage 7 split them into three rows), so each part keeps its own work and its own verdict, held to 10 s by
# its own ARM ms (the boot is the session's): `series` (the sky-leak, main and operator arms and the resume arm: laws
# (1)-(4), and (8) the voxel sides' TLAS gather on the sky-leak arm); `fade` (the main room and the resume arm's state
# rebuilt, then (5)'s FADE arm and (6), which rides on the fade; read 13.75 / 13.53 s as its own row, T.19); `lamp` (the same
# state, then (5)'s STEP arm and (7), the carried route from the step's end). The rays on: the view gathers (ROUTE-ROWS-1
# stage 2). RENAMED: gi.bounce_series.<tier> (its series part) -> gi.bounce_series.<tier>.series, .<tier>_fade ->
# .<tier>.fade, .<tier>_lamp -> .<tier>.lamp. FRAMES: series 346 + fade 681 (kFadeFrames 258, derived with the store's rounding: 250 -> 200, REDS-C9) + lamp 454 (the lamp part from the feedback's
# rest, on the gather: 454 at High and Epic, 2026-11-29).)
foreach(_tier high epic)
    jah_gpu_row(gi.bounce_series.${_tier} CLASS engine FRAMES 1481 VERDICTS series fade lamp
             COMMAND ${JAH_SESSION_RUN} --row gi.bounce_series.${_tier} --class engine
                     -- $<TARGET_FILE:test_gi_bounce_series> ${_tier} --session gi.bounce_series.${_tier} -- series fade lamp
             WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
    jah_builds(test_gi_bounce_series ROWS gi.bounce_series.${_tier})
    set_tests_properties(gi.bounce_series.${_tier} PROPERTIES TIMEOUT 60 LABELS "engine")
    set_property(TEST gi.bounce_series.${_tier} APPEND PROPERTY ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endforeach()

# gi.scroll_slab (ENGINE-UPGRADE-U5 stage 1; RESTORED AND RE-POINTED by PHOTON-7 stage 2) — A SCROLLED CASCADE IS THE
# CASCADE BUILT WHERE IT IS: three slabs in one scroll, a spread scroll (and a step cut to the scratch's layers), an edit
# in the box being built, two chained scrolls and a live-box edit, a torn shift (and its twice-failed repair) each leave
# cascade 0's store equal, float for float, to a whole build at the same placement; a commit's light (the direct as a
# delta: an unchanged voxel keeps every bit, the voxels lit = the slab's + the changed direct set, counted by the door,
# walk = teleport on the direct); the scratches' VRAM at Epic (test_gi_scroll_slab.cpp says the laws). A fixture, a
# two-cascade 64-cell chain.
add_executable(test_gi_scroll_slab test_gi_scroll_slab.cpp)
set_target_properties(test_gi_scroll_slab PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_gi_scroll_slab PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_gi_scroll_slab PRIVATE JahshakaEngine)
add_dependencies(test_gi_scroll_slab JahshakaEngineMedia)
# TWO ROWS A PROOF GROUP (V2 plan 0.2, the lead's ruling 2026-11-21: the whole ran 10.2 s): .scroll - THE SCROLL IS THE BUILD
# (H, A, B, C, E, F, F2); .light - WHAT THE COMMIT LIGHTS AND OWES (G, B2, I, V). Each part starts at `home` on the same scene
# and chain and every block's law is judged at the placement its own block makes: neither REQUIRES the other.
foreach(_pf "scroll|202" "light|522")
    string(REPLACE "|" ";" _p "${_pf}")
    list(GET _p 0 _part)
    list(GET _p 1 _f)
    jah_gpu_row(gi.scroll_slab.${_part} CLASS engine FRAMES ${_f} COMMAND test_gi_scroll_slab ${_part}
             WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
    set_tests_properties(gi.scroll_slab.${_part} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60 LABELS "engine")
endforeach()

# gi.shell_ends (PHOTON-7 stage 1's read F1) — EVERY CASCADE MARCHES THE WORLD CHAIN'S SHELLS: at the four desktop tiers
# every cascade's shell list (GiStatus::CascadeStatus::shellEnds) equals sum 8 x cell_i over the chain (test_gi_shells.cpp
# says the law; red on the base: an inner entry summed the marching cascade's own cell). A fixture.
add_executable(test_gi_shells test_gi_shells.cpp)
set_target_properties(test_gi_shells PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_gi_shells PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_gi_shells PRIVATE JahshakaEngine)
add_dependencies(test_gi_shells JahshakaEngineMedia)
jah_gpu_row(gi.shell_ends CLASS engine COMMAND test_gi_shells
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.shell_ends PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
                     TIMEOUT 60 LABELS "engine")
set_tests_properties(gi.shell_ends PROPERTIES JAHSHAKA_TEST_FRAMES 27)

# gi.voxel_ray_wall (PHOTON-7 stage 10, 10-1; L9) — THE CACHES' RAY READS OCCUPANCY: a short 0.4 m wall in the outer
# cascade's cells stops a ray at 0-85 degrees off its normal, the wall-ceiling edge cell stops it, the hit reads the side
# facing the ray, and the surface a ray leaves is never its occluder (test_gi_voxel_ray.cpp says the laws; red on the
# base: the harness answered the aperture-0 march - today's ray - which passes 19-59 % through the 1 m wall at every
# angle; the edge cell held on the base, its ray reading both halves). A fixture.
add_executable(test_gi_voxel_ray test_gi_voxel_ray.cpp)
set_target_properties(test_gi_voxel_ray PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_gi_voxel_ray PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_gi_voxel_ray PRIVATE JahshakaEngine)
add_dependencies(test_gi_voxel_ray JahshakaEngineMedia)
jah_gpu_row(gi.voxel_ray_wall CLASS engine COMMAND test_gi_voxel_ray
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.voxel_ray_wall PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
                     TIMEOUT 60 LABELS "engine")
set_tests_properties(gi.voxel_ray_wall PROPERTIES JAHSHAKA_TEST_FRAMES 93)

foreach(_row shift)
    if(_row STREQUAL "ray")
        set(_name gi.sealed_sky)
    else()
        set(_name gi.sealed_sky_${_row})
    endif()
    jah_gpu_row(${_name} CLASS engine COMMAND test_gi_sealed_sky ${_row}
             WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
    set_tests_properties(${_name} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
                         TIMEOUT 60 LABELS "engine")
endforeach()
set_tests_properties(gi.sealed_sky_shift PROPERTIES JAHSHAKA_TEST_FRAMES 151)
# .window (COLD-BOOT-1's leftover L2, built by SHADER-SYSTEM-1): a frame that turns incomplete between the rest decision's
# schedule and its fire takes no decision (the door frames.incompleteHold). A new row: priced from its solo run, never SHIP.
jah_gpu_row(gi.card_build_late.window CLASS engine COMMAND test_gi_card_build_late window
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.card_build_late.window PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
                     TIMEOUT 60 LABELS "engine" JAHSHAKA_TEST_FRAMES 372)

# gi.walk_bistro is ARCHIVED (PHOTON-7 stage 5, the lead's ruling): its laws cannot fit 60 s at Bistro's ~25 ms a frame in
# Debug - measured warm (irisgl/scripts/lab/warm.sh), its hold cut to the frozen arm's minimum (the reflection held from frame
# 611: 620), the live session 28.5 s, the frozen 16.5 s, then M1 past the cap. A MEASURE run by hand once at the master
# check: walk.sh <jahlab> <work dir> --bistro <BistroExterior.fbx> <data root> under scripts/gpu-exclusive.sh, after
# irisgl/scripts/lab/warm.sh --tier epic at the walk's two poses on that data root (walk.sh says them; a stamp is keyed on the tier and
# the cameras).

# gi.rest_oracle_lamp / gi.rest_oracle_mover (PHOTON-7 stage 8B, B1's acceptance: THE ORACLE) - after a change at rest
# (photon-room's lamp step; photon-glass's mover slid 1.5 m over 60 frames - `slide`: the environments carry no
# animation, so `play` moved nothing - its gather's own picture: the photon diffuse view)
# the held picture equals a fresh rest of the final scene (the rest restarted whole, held again) within one code, the
# gather held whole at both shots. rest_oracle.sh says the law. 960x540; one jahlab session each: 902 and 962 frames.
if(TARGET jahlab)
    jah_gpu_row(gi.rest_oracle_lamp CLASS engine FRAMES 902
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/rest_oracle.sh $<TARGET_FILE:jahlab>
                ${CMAKE_CURRENT_BINARY_DIR}/work/rest_oracle_lamp lamp
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(gi.rest_oracle_lamp PROPERTIES TIMEOUT 60 LABELS "engine")
    jah_gpu_row(gi.rest_oracle_mover CLASS engine FRAMES 962
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/rest_oracle.sh $<TARGET_FILE:jahlab>
                ${CMAKE_CURRENT_BINARY_DIR}/work/rest_oracle_mover mover
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(gi.rest_oracle_mover PROPERTIES TIMEOUT 60 LABELS "engine")
endif()

# gi.inject_fold (PHOTON-7's walk hitch, 2) — THE INJECTION's BOXES FOLD PAIR BY PAIR, NEVER INTO THEIR UNION: a two-axis
# step's 22 regions fold to the injection's 16 boxes, every input cell held, the moved faces apart, under half the cascade
# covered (the union spanned it whole: Bistro Interior's c0 / c1 commits at 100 % of 128^3). Pure geometry: no display.
add_executable(test_inject_fold test_inject_fold.cpp)
set_target_properties(test_inject_fold PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
target_include_directories(test_inject_fold PRIVATE ${CMAKE_SOURCE_DIR})
add_test(NAME gi.inject_fold COMMAND test_inject_fold WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.inject_fold PROPERTIES LABELS "gi" TIMEOUT 60)
set_tests_properties(gi.inject_fold PROPERTIES JAHSHAKA_TEST_FRAMES 0)
jah_no_display(gi.inject_fold)
