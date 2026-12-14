

# gi.coalesce (archived: archive/tests/gi) — the drag-a-light gate (spec §5 / P2). Links the MIRROR as well
# as the engine (like tests/mirror) because the coalescing gate is mirror-side
# and the cheap light-only path is engine-side; the contract is the pair.
find_package(Qt6 REQUIRED COMPONENTS Gui)

# PHOTON's tier table, pins and migration (GI_UNIFIED_SPEC.md §2 / P2).
#
# The odd one out in this directory, deliberately: it links no engine of its
# own and renders nothing. Photon's phase-2 subject is RESOLUTION — which
# technique, quality and irradiance-field state a tier and its pins produce —
# and the renderer's half of that is already gated by gi.modes (archived: archive/tests/gi), gi.pcc_mirror (archived: archive/tests/gi)
# and gi.ddgi (archived: archive/tests/gi), none of which this phase touches. Keeping the resolution suite
# beside them is what makes "gi.* is green" mean the whole GI surface.
#
# It compiles the registry straight in (the services layer is not a library),
# exactly like services.memory compiles the two registries it tests, and runs
# with no display at all.
find_package(Qt6 REQUIRED COMPONENTS Gui)

# photon.tiers — THE SETTINGS TRUTH FOR PHOTON (D4-PHOTON-TIERS): every row x tier
# has a value, the sentences are generated from the one table, the SSR row reads
# "Traced" at a ray tier, the gather row, the tri-state resolved one way, Epic as a
# quality row, the probe grid's VRAM budget arithmetic and the declared offscreen
# picture table. Pure tables: no display.
add_executable(test_photon_tiers test_photon_tiers.cpp)
set_target_properties(test_photon_tiers PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
target_include_directories(test_photon_tiers PRIVATE
    ${CMAKE_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/irisgl
    ${CMAKE_SOURCE_DIR}/irisgl/thirdparty/bullet3/src
    ${CMAKE_SOURCE_DIR}/irisgl/engine/include)
target_link_libraries(test_photon_tiers PRIVATE IrisGL Qt6::Gui)
jah_document_graph(test_photon_tiers)
add_test(NAME photon.tiers COMMAND test_photon_tiers
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(photon.tiers PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    LABELS "document" TIMEOUT 60)
set_tests_properties(photon.tiers PROPERTIES JAHSHAKA_TEST_FRAMES 0)
jah_no_display(photon.tiers)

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

# gi.rayquery — THE HARDWARE RAY-QUERY TIER (PHOTON_SPEC §7 R1; restored by TEST-COST-1 stage C from archive/tests/gi): the
# plain row every landing runs; its sanitised twin below runs the same laws at the stage close. Its fixture declares its
# views' routes (R16).
add_executable(test_gi_rayquery test_gi_rayquery.cpp)
set_target_properties(test_gi_rayquery PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_gi_rayquery PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/"
    JAH_RQ_LOG_TAG="plain")
target_link_libraries(test_gi_rayquery PRIVATE JahshakaEngine)
add_dependencies(test_gi_rayquery JahshakaEngineMedia)
jah_gpu_row(gi.rayquery CLASS engine COMMAND test_gi_rayquery
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.rayquery PROPERTIES TIMEOUT 60 LABELS "engine"
    RESOURCE_LOCK gi_chain COST ${JAH_COST_GI_CHAIN})
# 180 + case 10's control: at most 30 frames (its settle's bound)
set_tests_properties(gi.rayquery PROPERTIES JAHSHAKA_TEST_FRAMES 210)

# THE SANITISED TWIN, WITH THE RAYS ON (PHOTON_SPEC §7 R1). The tier is the
# newest code in the engine and it hand-manages Vulkan memory, so it is exactly
# what a sanitizer is for. It runs at all only because `protect_shadow_gap=0`
# (tests/CMakeLists.txt) lets the driver create a ray-tracing device under ASan;
# the first cut of this lane booted every ASan suite with the tier OFF, which
# bought a green gate by never sanitising the new code.
if(JAHSHAKA_ASAN)
    add_executable(test_gi_rayquery_asan test_gi_rayquery.cpp)
    set_target_properties(test_gi_rayquery_asan PROPERTIES
        AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
        CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
        BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
        INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
    target_compile_definitions(test_gi_rayquery_asan PRIVATE
        JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
        JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/"
        JAH_RQ_LOG_TAG="asan")
    target_link_libraries(test_gi_rayquery_asan PRIVATE JahshakaEngineAsan)
    jah_on_demand(test_gi_rayquery_asan)   # out of the default build: built by the rows that run it (tests/CMakeLists.txt)
    add_dependencies(test_gi_rayquery_asan JahshakaEngineMedia)
    target_compile_options(test_gi_rayquery_asan PRIVATE -fsanitize=address -fno-omit-frame-pointer)
    target_link_options(test_gi_rayquery_asan PRIVATE -fsanitize=address)
    jah_gpu_row(gi.rayquery_asan CLASS engine COMMAND test_gi_rayquery_asan
             WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
    # `long` (TEST-COST-1 stage C): the stage-close full job runs it; gi.rayquery at every landing
    set_tests_properties(gi.rayquery_asan PROPERTIES TIMEOUT 60 LABELS "engine;long"
        RESOURCE_LOCK gi_chain COST ${JAH_COST_GI_CHAIN}
        ENVIRONMENT "${JAH_ASAN_ENGINE_OPTIONS}")
    # 180 + case 10's control: at most 30 frames (its settle's bound)
    set_tests_properties(gi.rayquery_asan PROPERTIES JAHSHAKA_TEST_FRAMES 210)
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

# VRAM (GATE-ADMIT-1): test_gi_voxel_coverage peaked 2.8 GB -> 3 tokens.


# gi.ray_level_fixed — ONE RAY LEVEL PER MESH (PHOTON-7 stage 6): a 4 m camera walk builds no bottom-level structure
# and re-points no near copy, every near copy is level 0, and walk vs a teleport 150 m away: every slot's near copy the
# same structure by its device address (READ_A W5; test_ray_level_fixed.cpp states the law and the base's red). 105 frames.
add_executable(test_ray_level_fixed test_ray_level_fixed.cpp)
set_target_properties(test_ray_level_fixed PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_ray_level_fixed PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_ray_level_fixed PRIVATE JahshakaEngine)
add_dependencies(test_ray_level_fixed JahshakaEngineMedia)
jah_gpu_row(gi.ray_level_fixed CLASS engine COMMAND test_ray_level_fixed
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.ray_level_fixed PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
                     TIMEOUT 60 LABELS "engine")
set_tests_properties(gi.ray_level_fixed PROPERTIES JAHSHAKA_TEST_FRAMES 105)

# gi.card_sun_lift — A CARD'S SUN RAY STARTS OUTSIDE THE LEVEL IT TRACES (PHOTON-7 stage 6, READ_A finding 3): a
# convex 10.3 m cylinder cap carded at its coarse level (split 4 x 2, 2 cm texels; the level 5.4 cm inside the arc), the
# sun overhead - every texel's sun ray lifted past the captured level's measured bound, none self-shadowed
# (test_card_sun_lift.cpp states the law and the base's red). 49 frames.
# gi.sun_contact_acne — THE SUN CONTACT NEVER SHADOWS A SURFACE BY ITSELF, AND ITS LIFT IS NO SMALLER THAN THE LAW
# (PHOTON-7 stage 6, READ_A W1, READ_B F5): a two-level sphere drawn at its coarse level, whose facets' sag is 1.8x the
# level's STORED bound (a drift inside the bake's 2x law), seen where half the law's lift is under the sag and the law
# over it: the lit hemisphere with the contact job on equals it off; HALF the drawn term (rays.originCut 0.5) and none
# of it (0) both red (test_sun_contact_acne.cpp). 65 frames.
add_executable(test_card_sun_lift test_card_sun_lift.cpp)
set_target_properties(test_card_sun_lift PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_card_sun_lift PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_card_sun_lift PRIVATE JahshakaEngine)
add_dependencies(test_card_sun_lift JahshakaEngineMedia)
jah_gpu_row(gi.card_sun_lift CLASS engine COMMAND test_card_sun_lift
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.card_sun_lift PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
                     TIMEOUT 60 LABELS "engine")
set_tests_properties(gi.card_sun_lift PROPERTIES JAHSHAKA_TEST_FRAMES 49)
# gi.card_contact_lift — A CARD'S SUN RAY STARTS ON ITS SURFACE (PHOTON-7 stage 10-3, R10 / B1): a 10-cm slab on a
# carded 16 m floor under a 12-degree sun - its whole analytic contact shadow on the floor's card, nothing past its
# edge shadowed, the planar floor's lift its depth quantum alone (test_card_contact_lift.cpp states the laws and the
# base's red: 39 of 129 umbra points lit while the lift carried a card texel).
add_executable(test_card_contact_lift test_card_contact_lift.cpp)
set_target_properties(test_card_contact_lift PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_card_contact_lift PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_card_contact_lift PRIVATE JahshakaEngine)
add_dependencies(test_card_contact_lift JahshakaEngineMedia)
jah_gpu_row(gi.card_contact_lift CLASS engine COMMAND test_card_contact_lift
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.card_contact_lift PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
                     TIMEOUT 60 LABELS "engine")
set_tests_properties(gi.card_contact_lift PROPERTIES JAHSHAKA_TEST_FRAMES 108)
# gi.card_truth — THE TWO WORLD CACHES AGAINST THE ANALYTIC DIRECT AND A BRUTE-FORCE HEMISPHERE (PHOTON-7 stage 10-3,
# R12): a lamp-lit wall read by a small patch - each cache's answer to a gather ray against the wall's closed-form
# radiance toward it, and the patch card's gather against the same rays and a dense hemisphere traced on the CPU through
# the fixture's boxes (test_gi_card_truth.cpp states the laws, the declared red and the red before the kD format fix).
add_executable(test_gi_card_truth test_gi_card_truth.cpp)
set_target_properties(test_gi_card_truth PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_gi_card_truth PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_gi_card_truth PRIVATE JahshakaEngine)
add_dependencies(test_gi_card_truth JahshakaEngineMedia)
jah_gpu_row(gi.card_truth CLASS engine COMMAND test_gi_card_truth
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.card_truth PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
                     TIMEOUT 60 LABELS "engine")
set_tests_properties(gi.card_truth PROPERTIES JAHSHAKA_TEST_FRAMES 261)
# gi.card_closed_form — THE CARDS CONVERGE TO THE SERIES' LIMIT INSIDE A SEALED ROOM, AND NOTHING REACHES THE OUTSIDE
# (PHOTON-7 stage 10-3, R12): bounce_series' emitting room with the cards on at the ray tier - the inner faces' area mean
# within q of E / (1 - a') (a' by direct integration); an outer face within q of E. A SESSION, ONE VERDICT A PROOF
# (REDS-BUDGET-3: the unnamed process of both read 10.44 s against the fixture's 10): `tier` the tier's 16 rays, `truth`
# the truth door's 128, each run to its cards' rest decision and not past it (test_gi_card_closed_form.cpp: the laws, the
# fewest frames).
add_executable(test_gi_card_closed_form test_gi_card_closed_form.cpp)
set_target_properties(test_gi_card_closed_form PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_gi_card_closed_form PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_gi_card_closed_form PRIVATE JahshakaEngine)
add_dependencies(test_gi_card_closed_form JahshakaEngineMedia)
jah_gpu_row(gi.card_closed_form CLASS engine FRAMES 276 VERDICTS tier truth
         COMMAND ${JAH_SESSION_RUN} --row gi.card_closed_form --class engine
                 -- $<TARGET_FILE:test_gi_card_closed_form> gi.card_closed_form -- tier truth
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
jah_builds(test_gi_card_closed_form ROWS gi.card_closed_form)
set_tests_properties(gi.card_closed_form PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
                     TIMEOUT 60 LABELS "engine")
# gi.mirror_closed_form — A MIRROR WALL CONSERVES ENERGY IN THE STORE (PHOTON-7 11-2 (7)): card_closed_form's emitting
# room twice, all matte and with one wall a near-mirror; the matte faces' mean ratio within q of a seeded path-traced
# reference's (test_gi_mirror_closed_form.cpp states the law).
add_executable(test_gi_mirror_closed_form test_gi_mirror_closed_form.cpp)
set_target_properties(test_gi_mirror_closed_form PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_gi_mirror_closed_form PRIVATE
    JAH_GI_REFERENCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/reference/"
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_gi_mirror_closed_form PRIVATE JahshakaEngine)
# (the reference path trace is the row's CPU half: optimised, so the row keeps its 10 s budget in a Debug tree)
target_compile_options(test_gi_mirror_closed_form PRIVATE -O2)
add_dependencies(test_gi_mirror_closed_form JahshakaEngineMedia)
jah_gpu_row(gi.mirror_closed_form CLASS engine COMMAND test_gi_mirror_closed_form
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.mirror_closed_form PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
                     TIMEOUT 60 LABELS "engine")
set_tests_properties(gi.mirror_closed_form PROPERTIES JAHSHAKA_TEST_FRAMES 196)
add_executable(test_sun_contact_acne test_sun_contact_acne.cpp)
set_target_properties(test_sun_contact_acne PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_sun_contact_acne PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_sun_contact_acne PRIVATE JahshakaEngine)
add_dependencies(test_sun_contact_acne JahshakaEngineMedia)
jah_gpu_row(gi.sun_contact_acne CLASS engine COMMAND test_sun_contact_acne
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.sun_contact_acne PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
                     TIMEOUT 60 LABELS "engine")
set_tests_properties(gi.sun_contact_acne PROPERTIES JAHSHAKA_TEST_FRAMES 65)

# gi.tiers_one_reflection — ONE REFLECTION AT EVERY TIER (OLDWAYS-O4; it re-states gi.probe_court, whose subject - which
# probes of Ogre's cubemap grid a placement keeps - no tier has any more): at each tier's technique (VCT) with the SSR
# row on, at each of the four tiers the view runs the ray reflection from frame 1 (declared through
# engine.view.declareRoutes, judged on the first frame) on gi.probe_court's sealed room. (Its grid counters went with the
# grid's bodies, OLDWAYS-O5.) tiers_one_reflection.js run by jahengine (the engine's own script host). 4 scenes x 10 frames.
jah_gpu_row(gi.tiers_one_reflection CLASS engine FRAMES 40
         COMMAND jahengine --script "${CMAKE_CURRENT_SOURCE_DIR}/tiers_one_reflection.js" --name gi.tiers_one_reflection
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.tiers_one_reflection PROPERTIES TIMEOUT 60 LABELS "engine")

# gi.tiers_reflection_mean — THE REFLECTION's MEAN DOES NOT DEPEND ON THE TIER (OLDWAYS-O4, the design's O4 test's second
# half): a mirror ball's reflected radiance (the rays alone, the rest's unfiltered reference) averaged over the ball reads
# at Low and Medium (the half-resolution trace) what it reads at Epic, within max(4 x the paired SE, 1 % of the mean);
# CONTROL: Epic with the wall only the rays see turned white differs by more than 4 SE (tiers_reflection_mean.js says the derivation and the
# red-once). Four views, 600 frames.
jah_gpu_row(gi.tiers_reflection_mean CLASS engine FRAMES 600
         COMMAND jahengine --script "${CMAKE_CURRENT_SOURCE_DIR}/tiers_reflection_mean.js" --test-doors --name gi.tiers_reflection_mean
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.tiers_reflection_mean PROPERTIES TIMEOUT 60 LABELS "engine")
jah_builds(jahengine ROWS gi.tiers_one_reflection gi.tiers_reflection_mean)   # jahengine --script <row>.js (the scripts read from the source tree)

# gi.back_face_blocks (GATHER-TRUTH-1 stage 9b; the architect's back-face law) — THE BACK OF A ONE-SIDED SURFACE IS THE
# INSIDE OF A SOLID: it blocks and answers no light in every reader (jah_rq_hit_radiance.glsl jahHitIsBack, one test). A
# closed room whose +z wall is one emissive one-sided quad facing OUT: (1) the room reads the codes of the same room with
# the quad's emission 0 at every pixel (the screen gather on the matte floor, the reflection's rays on the mirror floor);
# (2) CONTROL: its two-sided twin lights both; (3) a FAR hit (93 m, past the near length) on a one-sided back reads its
# two-sided twin's codes, above zero (back_face_blocks.js says the fixture and the red-once). Five views, 40 frames + 5
# read frames.
jah_gpu_row(gi.back_face_blocks CLASS engine FRAMES 45
         COMMAND jahengine --script "${CMAKE_CURRENT_SOURCE_DIR}/back_face_blocks.js" --test-doors --name gi.back_face_blocks
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.back_face_blocks PROPERTIES TIMEOUT 60 LABELS "engine")
jah_builds(jahengine ROWS gi.back_face_blocks)   # jahengine --script back_face_blocks.js (the script read from the source tree)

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

# gi.light_order (PHOTON-7 stage 1's read F3, F4) — THE SCENE'S LIGHT ORDER IS THE WORLD'S: twenty lamps of one key (more
# than a voxel's sixteen) created in two orders leave cascade 0's direct term bit-equal (ties by the world, never by
# creation order); 132 lamps in range of both boxes count the box over its 128 light slots. A fixture.
add_executable(test_gi_light_order test_gi_light_order.cpp)
set_target_properties(test_gi_light_order PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_gi_light_order PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_gi_light_order PRIVATE JahshakaEngine)
add_dependencies(test_gi_light_order JahshakaEngineMedia)
jah_gpu_row(gi.light_order CLASS engine COMMAND test_gi_light_order
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.light_order PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
                     TIMEOUT 60 LABELS "engine")
set_tests_properties(gi.light_order PROPERTIES JAHSHAKA_TEST_FRAMES 45)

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

# gi.changed_regions (PHOTON-7 stage 3, AB S1; L2) — ONE CHANGED-REGION LIST A FRAME SAYS WHERE THE WORLD CHANGED: a
# settled scene lists nothing for 600 frames; a lamp step lists exactly its old sphere joined with its new; a mover its
# swept box, its sun shadow (the box and the header's direction) and its lamp's sphere; a script move its old and new
# box and a material edit its wearer's box, re-voxelising only the cascades that hold it (A19 deleted); a sun change is
# the sun's overflow and a > 4x sun or sky step restarts; 129 movers merge at the cap and never overflow; a scroll's
# commit lists its injection boxes; the light passes' brick mask marks a lamp step's change only inside its spheres'
# cover (test_gi_changed_regions.cpp says the laws). A fixture.
add_executable(test_gi_changed_regions test_gi_changed_regions.cpp)
set_target_properties(test_gi_changed_regions PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_gi_changed_regions PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_gi_changed_regions PRIVATE JahshakaEngine)
add_dependencies(test_gi_changed_regions JahshakaEngineMedia)
jah_gpu_row(gi.changed_regions CLASS engine COMMAND test_gi_changed_regions
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.changed_regions PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
                     TIMEOUT 60 LABELS "engine")
set_tests_properties(gi.changed_regions PROPERTIES JAHSHAKA_TEST_FRAMES 1071)

# gi.card_oracle (PHOTON-7 stage 5, 5-1) — THE CARDS REFINE ONLY WHAT CHANGED, AND WHAT THEY KEEP IS STILL RIGHT: a lamp
# step on a carded court against an ORACLE (the same final state solved whole: the GI torn down and built again) - every
# lit texel of every resident card within one code of the oracle, the relit and the kept alike; the step relit the
# lamp's props and not every card; the far prop's direct half, outside the lamp's range, untouched
# (test_gi_card_oracle.cpp says the laws). A fixture.
add_executable(test_gi_card_oracle test_gi_card_oracle.cpp)
set_target_properties(test_gi_card_oracle PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_gi_card_oracle PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_gi_card_oracle PRIVATE JahshakaEngine)
add_dependencies(test_gi_card_oracle JahshakaEngineMedia)
jah_gpu_row(gi.card_oracle CLASS engine COMMAND test_gi_card_oracle
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.card_oracle PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
                     TIMEOUT 60 LABELS "engine")
set_tests_properties(gi.card_oracle PROPERTIES JAHSHAKA_TEST_FRAMES 355)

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

# gi.card_residency (PHOTON-7 stage 5, 5-2) — THE CARDS RESIDENT ARE THE ONES THE READERS READ, AND A WALK EQUALS A
# TELEPORT ON THEM: two sealed carded rooms that do not both fit the atlas, the gather's hits the readers; a walk from one
# to the other and a teleport compared at the second - its pillars carded, no outer face read, the first room's unread
# cards evicted, the read set resident in both runs (the values of the cards resident in both PRINTED, not yet a law:
# the cascades' placements are path-dependent until STORE-PLACEMENT-1), and the atlas compacting on a crowded
# room's arrivals (test_gi_card_residency.cpp says the laws). A fixture.
add_executable(test_gi_card_residency test_gi_card_residency.cpp)
set_target_properties(test_gi_card_residency PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_gi_card_residency PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_gi_card_residency PRIVATE JahshakaEngine)
add_dependencies(test_gi_card_residency JahshakaEngineMedia)
# TWO SESSIONS THAT SHARE A BOOT, A VERDICT A RUN (TEST-COST-1 B2, the lead's ruling (b) 2026-12-08; the fixture's header
# says each run's laws; tests/support/session.h prints each verdict's ARM lines, session_run.py restarts the process after
# a verdict that crashed or timed out): the runs were one process before PHOTON-7
# stage 10's split (V2 plan 0.2: 12.4-16.9 s a row then; each its own row since, 4.7-10.6 s, each on its own boot):
#   gi.card_residency       walk (writes walk.snapshot), teleport ((1) (2) (3) against it; writes teleport.snapshot), pinned
#                           ((6) against walk.snapshot), late ((5) against teleport.snapshot)
#   gi.card_residency_held  in (writes held_in.snapshot), out ((8) L1 against it), crowded ((4))
# A verdict that reads another's snapshot is NOT RUN behind it when that one did not pass; each verdict holds the fixture's
# 10 s by its own ARM ms (call 9). RENAMED: gi.card_residency_pinned -> gi.card_residency.pinned, gi.card_residency_late ->
# gi.card_residency.late, gi.card_residency_crowded -> gi.card_residency_held.crowded. FRAMES: the split rows' own counts
# (2026-12-03, ROW-BUDGET-2's tip) summed: walk 333 + teleport 239 + pinned 239 + late 239; in 265 + out 258 + crowded 327.
set(_snaps "${CMAKE_CURRENT_BINARY_DIR}/work/card_residency")
file(MAKE_DIRECTORY "${_snaps}")
jah_gpu_row(gi.card_residency CLASS engine FRAMES 1050 VERDICTS walk teleport pinned late
         COMMAND ${JAH_SESSION_RUN} --row gi.card_residency --class engine
                 -- $<TARGET_FILE:test_gi_card_residency> gi.card_residency "${_snaps}" -- walk teleport pinned late
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
jah_gpu_row(gi.card_residency_held CLASS engine FRAMES 850 VERDICTS in out crowded
         COMMAND ${JAH_SESSION_RUN} --row gi.card_residency_held --class engine
                 -- $<TARGET_FILE:test_gi_card_residency> gi.card_residency_held "${_snaps}" -- in out crowded
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
jah_builds(test_gi_card_residency ROWS gi.card_residency gi.card_residency_held)
set_tests_properties(gi.card_residency gi.card_residency_held PROPERTIES TIMEOUT 60 LABELS "engine")
set_property(TEST gi.card_residency gi.card_residency_held APPEND PROPERTY ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

# gi.gather_sliver (PHOTON-7 stage 10) — THE GRID ANSWERS EVERY PIXEL: a 1-px sliver of a wall seen past two black
# plates (between them, and at the view's edge) is answered by a probe on every settling frame, its noise within the
# open wall's, and held within a code of the plate-free view's; the placement's ms printed at 1080p, High and Epic
# (test_gi_gather_sliver.cpp says the laws). A fixture.
add_executable(test_gi_gather_sliver test_gi_gather_sliver.cpp)
set_target_properties(test_gi_gather_sliver PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_gi_gather_sliver PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_gi_gather_sliver PRIVATE JahshakaEngine)
add_dependencies(test_gi_gather_sliver JahshakaEngineMedia)
jah_gpu_row(gi.gather_sliver CLASS engine COMMAND test_gi_gather_sliver
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.gather_sliver PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
                     TIMEOUT 60 LABELS "engine")
set_tests_properties(gi.gather_sliver PROPERTIES JAHSHAKA_TEST_FRAMES 833)

# gi.card_lamp_shadow (PHOTON-7 stage 5, 5-3) — THE CARDS SEE LAMP SHADOWS, TRACED: a blocker between a lamp and a
# carded floor - the card's direct half 0 in the umbra and the lamp's closed form past it (R12), and
# the shadow following the moved MOVER (the movable channel: its LampShadow region, inside the lamp's range) within a
# code of a whole re-solve
# (test_gi_card_lamp_shadow.cpp says the laws). A fixture.
add_executable(test_gi_card_lamp_shadow test_gi_card_lamp_shadow.cpp)
set_target_properties(test_gi_card_lamp_shadow PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_gi_card_lamp_shadow PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_gi_card_lamp_shadow PRIVATE JahshakaEngine)
add_dependencies(test_gi_card_lamp_shadow JahshakaEngineMedia)
# (TWO ROWS, PHOTON-7 stage 7: whole past a fixture's 10 s budget - each part its own fixture: the lamp's two shadows
# (1), (2); `_area` the area light's form factor, penumbra and pixel arms (3)-(8) (the no-ray route's (9), (10) archived
# by NO-RAY-CUT-1, 2026-10-30);
# every bar unchanged.)
jah_gpu_row(gi.card_lamp_shadow CLASS engine COMMAND test_gi_card_lamp_shadow lamp
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
jah_gpu_row(gi.card_lamp_shadow_area CLASS engine COMMAND test_gi_card_lamp_shadow area
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.card_lamp_shadow gi.card_lamp_shadow_area PROPERTIES
                     ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60 LABELS "engine")
set_tests_properties(gi.card_lamp_shadow PROPERTIES JAHSHAKA_TEST_FRAMES 283)
set_tests_properties(gi.card_lamp_shadow_area PROPERTIES JAHSHAKA_TEST_FRAMES 893)

# gi.area_follow (PHOTON-7 stage 8B, B2; a builder's row, archived at the merge) — THE AREA LIGHT'S VISIBILITY RESTS
# PER TEXEL: a movable block slides under an area light; the far penumbra of a still plate keeps its rest bit for bit
# through the move, the block's shadow follows it, the view holds again within n^2 + 8 frames
# (test_gi_area_follow.cpp says the laws). A fixture.
add_executable(test_gi_area_follow test_gi_area_follow.cpp)
set_target_properties(test_gi_area_follow PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_gi_area_follow PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_gi_area_follow PRIVATE JahshakaEngine)
add_dependencies(test_gi_area_follow JahshakaEngineMedia)
jah_gpu_row(gi.area_follow CLASS engine COMMAND test_gi_area_follow
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.area_follow PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60 LABELS "engine")
set_tests_properties(gi.area_follow PROPERTIES JAHSHAKA_TEST_FRAMES 420)

# gi.soft_mover_ghost / gi.mover_bus_sky (PHOTON-7 stage 8A, A1; ONE_PICTURE B2) — A MOVER IS GI GEOMETRY, by region:
# a door opened in play leaves no closed-door voxel or bounce (the store at rest is a fresh build's - geometry bit for
# bit, light within a code), and a bus 10 m away occludes the floor's sky share (the store took it where it stopped,
# the floor beside it darker than the empty court's), the region's price printed; and a mover removed with GI off is
# owed to no chain (gi.mover_gi_off_removal, NONDET-1 1a)
# (test_gi_mover_geometry.cpp says the laws). A fixture, five rows (one proof each, each under the fixture's 10 s).
add_executable(test_gi_mover_geometry test_gi_mover_geometry.cpp)
set_target_properties(test_gi_mover_geometry PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_gi_mover_geometry PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_gi_mover_geometry PRIVATE JahshakaEngine)
add_dependencies(test_gi_mover_geometry JahshakaEngineMedia)
jah_gpu_row(gi.soft_mover_ghost CLASS engine COMMAND test_gi_mover_geometry ghost
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
jah_gpu_row(gi.mover_bus_geometry CLASS engine COMMAND test_gi_mover_geometry bus_geometry
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
jah_gpu_row(gi.mover_bus_sky CLASS engine COMMAND test_gi_mover_geometry bus
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
jah_gpu_row(gi.mover_lamp_step CLASS engine COMMAND test_gi_mover_geometry lamp
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
jah_gpu_row(gi.mover_gi_off_removal CLASS engine COMMAND test_gi_mover_geometry gi_off_removal
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.soft_mover_ghost gi.mover_bus_geometry gi.mover_bus_sky gi.mover_lamp_step gi.mover_gi_off_removal PROPERTIES
                     ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60 LABELS "engine")
set_tests_properties(gi.soft_mover_ghost PROPERTIES JAHSHAKA_TEST_FRAMES 249)
set_tests_properties(gi.mover_bus_geometry PROPERTIES JAHSHAKA_TEST_FRAMES 234)
set_tests_properties(gi.mover_bus_sky PROPERTIES JAHSHAKA_TEST_FRAMES 234)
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

# gi.feedback_closed_box.* and gi.feedback_facing_pair.* (BISTRO-REST-1, the owner's order 2026-11-02: "create a real test
# and test it with that first") - PHOTON'S FEEDBACK AGAINST CLOSED FORMS AT THE RAY TIER, the voxel store read directly;
# test_gi_feedback_closed_box.cpp derives each law. One step a row (the fixture's 10 s budget). Fixtures.
#   (i)   THE FIXED POINT IS THE OPERATOR's (rows .fixed of the box and the pair; GATHER-TRUTH-1 stage 0): at the first
#         rest, the Jacobi door on cascade 0 with the write hold lifted inside it, N traced passes (a tenth of a code of
#         truncation), every surface voxel within the lobe-true reference's bound + a code + the orbit floor
#         0.5 / (1 - rho) steps of its reference cell (tests/gi/reference/box_feedback.ref, pair_feedback.ref).
#   (ii') MONOTONE TO THE NEW FIXED POINT, per voxel - after a step up the old fixed point is a sub-solution of a positive
#         operator, so every update in any order keeps each voxel non-decreasing and at most its new fixed point (a step
#         down the mirror), within one store step. The box's and the pair's steps are material swaps (setNodeMaterial),
#         the lamp's relights. The pair's up and down parts at an outer albedo 0.7 (their frames' derivation in the fixture).
#   (iii) A REST IS A REST - for 2 x lightWorkFrames + 2 frames nothing owed, no brick resumed or passed, the half store the
#         same word for word (Scene::giHalfStoreWords). Every row; green everywhere.
#   THE PICTURE after the lamp's step up, judged by tests/support/rise_law.py (gi.hold_after_stop (f)'s law) in the wrapper
#         feedback_lamp.sh, on the real gather (StillPicture): .lamp.up at 64 x 64 and .room at gi.hold_after_stop's
#         960 x 540 with the cards - green (guards).
#   .room_geom: the room part in photon-room's shell (gi.hold_after_stop (f)'s reproduction, BISTRO-REST-1): 8 m tall, its
#         ceiling in cascade 1 alone at Epic; the picture's rise law after the lamp step. DECLARED RED to FEEDBACK-ORDER-1
#         (the lead, 2026-11-02): the brick scheduler - an outer cascade budget-starved and passed in cursor order
#         (cascade 1 at 113 bricks a frame over ~3000 active: a sweep of ~28 frames) delivers its input to cascade 0 in
#         waves, and the picture bursts as each lands; photon-7's own (red there too, (ii') with it), shown here because
#         the level-0 hit read reads the ceiling's own cascade-1 half (B's footprint read hid it). gi.hold_after_stop (f)
#         is the same red on photon-room. The set-aside first fix and its numbers: spikes/feedback-order-1/.
#   ROUTES (declared in the fixture, asserted on the first frame - URGENT #146): the picture parts (.lamp.*, .room,
#         .room_geom) StillPicture - the screen-probe gather, the store, the field (and .room's the cards); the store parts
#         (.up, .down, .scroll, the pair) Live - the screen-probe gather (since ROUTE-ROWS-1 stage 0) and the store
#         (store laws only; the view exists to tick the frame). GI live at the shipped default updateBudget 1 everywhere.
#   (iv)  A HALF IS HIDDEN ONLY WHERE ITS START LIES INSIDE CLOSED GEOMETRY (row .open, GATHER-TRUTH-1 stage 1's control):
#         the emitting floor slab under a one-sided open quad whose BACK it sees - every floor-top half under the quad keeps
#         at least its emission (0 halves lost); red under a back-face rule ("any ray met a back face": 4096 of 4096 lost).
#   (v)   A RELIGHT KEEPS THE MARK (row .relight, GATHER-TRUTH-1 stage 1): a lamp switched on in the sealed box at its first
#         rest (a whole injection of both stores) - every half hidden before it holds nothing in either store on the first
#         frame the relight lands (the light injection reads the mark; red without it: 8,101 halves back).
#   (i')  THE MARK in .fixed: every inner-skin half holds its light; the slabs' hidden halves (above zero) hold nothing in
#         either store.
#   .scroll: gi.scroll_slab G's two-cascade chain at High, a pinned cascade-0 scroll bringing an emissive panel in - it comes
#         to rest and (iii) holds after it.
add_executable(test_gi_feedback_closed_box test_gi_feedback_closed_box.cpp)
set_target_properties(test_gi_feedback_closed_box PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_gi_feedback_closed_box PRIVATE
    JAH_GI_REFERENCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/reference/"
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_gi_feedback_closed_box PRIVATE JahshakaEngine)
add_dependencies(test_gi_feedback_closed_box JahshakaEngineMedia)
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
# gi.feedback_facing_pair ONE SESSION ON ONE BOOT, A VERDICT PER PART (TEST-COST-1 B2, the lead's ruling 2026-12-08; the
# fixture's --session mode through tests/support/session_run.py): fixed ((i) at the first rest: 797 frames, the engine's own
# rest predicate - no fewer - read 10.07 s as its own row, over the 10-s class; the boot is the session's now), small
# (OPEN_REDS: declared, its verdict judged by its name), up, down - each its own view and scene, each verdict held to the
# fixture's 10 s by its own ARM ms. FRAMES: 797 + 196 + 252 + 371.
jah_gpu_row(gi.feedback_facing_pair CLASS engine FRAMES 1616 VERDICTS fixed small up down
         COMMAND ${JAH_SESSION_RUN} --row gi.feedback_facing_pair --class engine
                 -- $<TARGET_FILE:test_gi_feedback_closed_box> --session gi.feedback_facing_pair pair -- fixed small up down
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
jah_builds(test_gi_feedback_closed_box ROWS gi.feedback_facing_pair)
set_tests_properties(gi.feedback_facing_pair PROPERTIES TIMEOUT 60 LABELS "engine")
set_property(TEST gi.feedback_facing_pair APPEND PROPERTY ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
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

# gi.reference_lambert_limit / gi.reference_separable / gi.reference_lookup (GATHER-TRUTH-1 stage 0) - THE LOBE-TRUE
# REFERENCE's OWN LAWS on the CPU (test_gi_reference.cpp states them): the generator's Lambertian mode is the closed forms
# (the box's E / (1 - a') within a tenth of a store step, the pair's two-surface form to 1e-12); Form B's separable mode
# is its exact lobe, diffuse only (1e-12 pointwise, 1e-9 through the pair's solve); every inner-skin voxel of the
# fixtures' lattice has its data file's row and every data file carries the sources' sha. The generator's code
# (tests/gi/reference/, run by hand by run.sh) compiled into one row a part. Pure arithmetic: no display.
add_executable(test_gi_reference test_gi_reference.cpp)
set_target_properties(test_gi_reference PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
target_include_directories(test_gi_reference PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(test_gi_reference PRIVATE JAH_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
# (the generator's solves at -O2, so the row keeps its budget in a Debug tree; its OpenMP pragmas run single-threaded)
target_compile_options(test_gi_reference PRIVATE -O2 -Wno-unknown-pragmas)
foreach(_part lambert_limit separable lookup)
    add_test(NAME gi.reference_${_part} COMMAND test_gi_reference ${_part} WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
    set_tests_properties(gi.reference_${_part} PROPERTIES LABELS "gi" TIMEOUT 60 JAHSHAKA_TEST_FRAMES 0)
    jah_no_display(gi.reference_${_part})
endforeach()

# gi.card_law (BISTRO-REST-1) - A CARD TEXEL NEVER SENDS NEGATIVE LIGHT, AND ITS MOVE RULE READS EVERY VALID REFERENCE AS
# ONE: the shipped stored terms, read and move (jah_card_view.glsl, through Engine::giLaw's test-only job) - the read never
# negative, the cut's residual within F's one rounding, no 3e38 from a finite reference, an unchanged re-march silent
# (test_gi_card_law.cpp says the laws). An engine fixture: one dispatch.
add_executable(test_gi_card_law test_gi_card_law.cpp)
set_target_properties(test_gi_card_law PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_gi_card_law PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_gi_card_law PRIVATE JahshakaEngine)
add_dependencies(test_gi_card_law JahshakaEngineMedia)
jah_gpu_row(gi.card_law CLASS engine FRAMES 2 COMMAND test_gi_card_law
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.card_law PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60 LABELS "engine")

# gi.lobe_parity (MATERIAL-ENERGY-1 stage 4) - THE COUPLED DIFFUSE LOBE THE RAY JOBS COMPILE IS THE PIXEL'S: the fork's
# JahBrdf / JahSpecularAlbedo as the build unwraps them for the ray jobs and the card's read (jah_card_view.glsl), on the
# GPU through Engine::giLaw's test-only job, against the same fork text compiled as C++ (tests/support/lobe_energy.h) and
# the card's store-and-read route against the pixel's lobe (test_gi_lobe_parity.cpp says the laws). An engine fixture: one
# dispatch.
include(${CMAKE_SOURCE_DIR}/tests/support/glsl_as_cpp.cmake)
add_executable(test_gi_lobe_parity test_gi_lobe_parity.cpp)
set_target_properties(test_gi_lobe_parity PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_gi_lobe_parity PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_include_directories(test_gi_lobe_parity PRIVATE ${CMAKE_SOURCE_DIR}/irisgl/engine/src)
jah_glsl_as_cpp(test_gi_lobe_parity OUT jah_lobe_pieces.h
    PIECES "${OGRE_NEXT_HLMS_SOURCE_DIR}/Pbs/Any/JahBrdf_piece_all.any"
           "${OGRE_NEXT_HLMS_SOURCE_DIR}/Pbs/Any/JahSpecularAlbedo_piece_all.any"
    OUT_PARAMS 12 ARRAYS 0)
target_link_libraries(test_gi_lobe_parity PRIVATE JahshakaEngine)
add_dependencies(test_gi_lobe_parity JahshakaEngineMedia)
jah_gpu_row(gi.lobe_parity CLASS engine FRAMES 2 COMMAND test_gi_lobe_parity
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.lobe_parity PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60 LABELS "engine")

# gi.leak_room (restored for PHOTON-7 stage 5, 5-3; held at 163d90223 in archive/tests/gi) — THE LEAK THROUGH A WALL,
# the field's and THE CARDS': a sealed room with a lamp inside and a red one outside, the red that reaches the inside
# is the leak (test_gi_leak_room.cpp says the laws). A fixture.
add_executable(test_gi_leak_room test_gi_leak_room.cpp)
set_target_properties(test_gi_leak_room PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_gi_leak_room PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_gi_leak_room PRIVATE JahshakaEngine)
add_dependencies(test_gi_leak_room JahshakaEngineMedia)
# ONE ROW A PROOF (V2 plan 0.2, the lead's ruling 2026-11-21: the three proofs in one process ran 10.4 s): .bars (the leak
# through a wall at four thicknesses, the field on the chain), .seam (the fold's seam: a curved single-sided surface is one
# surface), .cards (the leak on a carded wall, card against the store). Each part builds its own scenes from nothing: none
# REQUIRES another. FRAMES each part's own count (its fixture prints it).
foreach(_pf "bars|80" "seam|96" "cards|248")
    string(REPLACE "|" ";" _p "${_pf}")
    list(GET _p 0 _part)
    list(GET _p 1 _f)
    jah_gpu_row(gi.leak_room.${_part} CLASS engine FRAMES ${_f} COMMAND test_gi_leak_room ${_part}
             WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
    set_tests_properties(gi.leak_room.${_part} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60 LABELS "engine")
endforeach()

# gi.relight_credit (stage 5's read B1) — A LAMP'S RELIGHT AFTER A SHADER WAIT SPENDS ONE FRAME'S COUNT: the test door
# gi.relightShaderHold holds every cascade's relight 40 frames over a lamp step; then no frame relights more than the
# count plus the spending cascades' credit caps (test_gi_relight_credit.cpp says the laws). A fixture.
add_executable(test_gi_relight_credit test_gi_relight_credit.cpp)
set_target_properties(test_gi_relight_credit PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_gi_relight_credit PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_gi_relight_credit PRIVATE JahshakaEngine)
add_dependencies(test_gi_relight_credit JahshakaEngineMedia)
jah_gpu_row(gi.relight_credit CLASS engine FRAMES 410 COMMAND test_gi_relight_credit
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.relight_credit PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60 LABELS "engine")

# gi.opaque_bindings (PHOTON-7 stage 7, 7-1) — THE OPAQUE PASSES READ ONLY SCREEN-SPACE GI (L4): the door
# (PhotonStatus.h photonPassBindings) lists every Photon texture each named colour pass binds; at every tier on a ray
# chain and a live offscreen chain (the no-ray chain's arm archived by NO-RAY-CUT-1, 2026-10-30) the opaque passes list
# only the five screen products, and the refractives pass (the
# control) a world cache (test_gi_opaque_bindings.cpp says the laws). Red on the base; the ray arms green at 7-5, the
# live arms at 7-6. A fixture.
add_executable(test_gi_opaque_bindings test_gi_opaque_bindings.cpp)
set_target_properties(test_gi_opaque_bindings PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_gi_opaque_bindings PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_gi_opaque_bindings PRIVATE JahshakaEngine)
add_dependencies(test_gi_opaque_bindings JahshakaEngineMedia)
jah_gpu_row(gi.opaque_bindings CLASS engine FRAMES 249 COMMAND test_gi_opaque_bindings
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.opaque_bindings PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60 LABELS "engine")

# gi.emitter_energy (PHOTON-7 stage 10-3, R2; energy is conserved) - AN EMITTER OVER THE OLD MERGE CAP KEEPS ITS LIGHT:
# bounce_series' sealed room with every slab emitting E = 100 and 1000 (High); the emissive stores hold E and the
# room's radiance over E is the same in both (test_gi_emitter_energy.cpp says the laws). RED before: every emitter over 16
# entered the voxels at 16. A fixture.
add_executable(test_gi_emitter_energy test_gi_emitter_energy.cpp)
set_target_properties(test_gi_emitter_energy PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_gi_emitter_energy PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_gi_emitter_energy PRIVATE JahshakaEngine)
add_dependencies(test_gi_emitter_energy JahshakaEngineMedia)
jah_gpu_row(gi.emitter_energy CLASS engine FRAMES 102 COMMAND test_gi_emitter_energy
            WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.emitter_energy PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60 LABELS "engine")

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
# tests/gi/reference/room_bounce_series.ref over the voxels read; the escape e MEASURED by its sky-leak arm, printed), and
# the operator's own arm (the sky held at E / (1 - a')) converging to it (test_gi_bounce_series.cpp says the laws). A fixture.
add_executable(test_gi_bounce_series test_gi_bounce_series.cpp)
set_target_properties(test_gi_bounce_series PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_gi_bounce_series PRIVATE
    JAH_GI_REFERENCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/reference/"
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_gi_bounce_series PRIVATE JahshakaEngine)
add_dependencies(test_gi_bounce_series JahshakaEngineMedia)
# (High and Epic: ONE SESSION A TIER on ONE boot, A VERDICT PER PART (TEST-COST-1 B2, the lead's ruling 2026-12-08; the
# fixture's `<tier> --session <row> <part>...` through tests/support/session_run.py): whole they passed the fixture's 10 s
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

# gi.sealed_hall (PHOTON-7 stage 10-3, R3; L9: a sky read with no visibility is light through a
# wall) - A SEALED HALL WIDER THAN THE FIELD'S WINDOW IS DARK INSIDE in every frame from the GI's build to rest, an area
# light over its roof and the sky outside (test_gi_sealed_hall.cpp says the laws). RED before: the ray tier's integrate
# fell back to the environment's diffuse past the field's window. The ray tier (its no-ray row archived by NO-RAY-CUT-1,
# 2026-10-30). A fixture.
add_executable(test_gi_sealed_hall test_gi_sealed_hall.cpp)
set_target_properties(test_gi_sealed_hall PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_gi_sealed_hall PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_gi_sealed_hall PRIVATE JahshakaEngine)
add_dependencies(test_gi_sealed_hall JahshakaEngineMedia)
jah_gpu_row(gi.sealed_hall CLASS engine FRAMES 430 COMMAND test_gi_sealed_hall ray
            WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.sealed_hall PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60 LABELS "engine")

# gi.long_hall (PHOTON-7 stage 10-3, R4; L9: "ran out of distance" is not a miss) - A SEALED HALL LONGER THAN THE
# CASCADES' REACH IS DARK IN ITS SURFACE CACHE: no inner-face card texel holds one code of the roof's (the cards' rays
# run to the world's exit; test_gi_long_hall.cpp says the law). RED before: a ray that reached the outermost cascade's
# radius read the sky. A fixture.
add_executable(test_gi_long_hall test_gi_long_hall.cpp)
set_target_properties(test_gi_long_hall PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_gi_long_hall PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_gi_long_hall PRIVATE JahshakaEngine)
add_dependencies(test_gi_long_hall JahshakaEngineMedia)
jah_gpu_row(gi.long_hall CLASS engine FRAMES 510 COMMAND test_gi_long_hall
            WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.long_hall PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60 LABELS "engine")

# gi.sealed_sky (PHOTON-7 stage 10; L9) — THE SKY CANNOT LIGHT A SEALED ROOM, on every store that carries it: a closed box
# under a uniform sky at High and Epic, its control the roof (test_gi_sealed_sky.cpp says the laws; red on the base: the
# card relight's sixteen-cone sky share passed the walls, 10-0's P1). A fixture. 10-3 item 1: the pixel's diffuse and
# specular (two metal panels), the teleport into the box (every frame of the window read) -
# RED where a path still leaks (10-3 item 2's table).
add_executable(test_gi_sealed_sky test_gi_sealed_sky.cpp)
set_target_properties(test_gi_sealed_sky PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_gi_sealed_sky PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_gi_sealed_sky PRIVATE JahshakaEngine)
add_dependencies(test_gi_sealed_sky JahshakaEngineMedia)
# ONE ROW A TIER (10-3, the lead's ruling: each within the fixture's 10 s with margin): gi.sealed_sky the ray tier
# (High and Epic; the no-ray tier's gi.sealed_sky_noray archived by NO-RAY-CUT-1, 2026-10-30);
# gi.sealed_sky_shift (VOXEL-R13 stage 1, the lead's ruling (3)) the ray tier at High with the box moved so cascade 2's
# cells hold whole slabs - the halves' law (3) where c2 cells hold an inner and an outer face. VOXEL-R13 stage 2: the ray
# tier SPLIT by tier (gi.sealed_sky High, gi.sealed_sky_epic Epic with the captured cube) - each within the fixture's
# 10 s (the halves' law reads every cascade).
foreach(_row ray epic shift)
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
set_tests_properties(gi.sealed_sky PROPERTIES JAHSHAKA_TEST_FRAMES 160)
set_tests_properties(gi.sealed_sky_epic PROPERTIES JAHSHAKA_TEST_FRAMES 218)
set_tests_properties(gi.sealed_sky_shift PROPERTIES JAHSHAKA_TEST_FRAMES 151)

# gi.card_trace_calls (RELIGHT-A, the relight budget's sub-step A) - THE CARDS' GATHER COUNTS ITS TRACE CALLS AND THE COUNT
# IS CONSERVED: in a closed room with no light and no specular every call is a texel's buried test or one of its trips
# (exact), the cards' own words sum to the total, a card's record carries its count; the control the specular on (the
# hits' lobe rays counted above). Prints the calls a texel and the GPU time a call (test_gi_card_trace_calls.cpp).
add_executable(test_gi_card_trace_calls test_gi_card_trace_calls.cpp)
set_target_properties(test_gi_card_trace_calls PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_gi_card_trace_calls PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_gi_card_trace_calls PRIVATE JahshakaEngine)
add_dependencies(test_gi_card_trace_calls JahshakaEngineMedia)
jah_gpu_row(gi.card_trace_calls CLASS engine FRAMES 104 COMMAND test_gi_card_trace_calls
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.card_trace_calls PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60 LABELS "engine")

# gi.card_relight_budget (RELIGHT-B, the relight budget's sub-step B) - THE CARDS' GATHER IS CHARGED IN TRACE CALLS AGAINST
# THE TIER's BUDGET T: over a lamp step in a closed room at Medium no frame's plan charges, and no dispatch the kernel
# counts starts, more than T calls (a lone card aside), and the bounce follows within K frames derived from T, the
# round's calls W and the read-back's lag (test_gi_card_relight_budget.cpp says the derivation).
add_executable(test_gi_card_relight_budget test_gi_card_relight_budget.cpp)
set_target_properties(test_gi_card_relight_budget PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_gi_card_relight_budget PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_gi_card_relight_budget PRIVATE JahshakaEngine)
add_dependencies(test_gi_card_relight_budget JahshakaEngineMedia)
jah_gpu_row(gi.card_relight_budget CLASS engine FRAMES 540 COMMAND test_gi_card_relight_budget
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.card_relight_budget PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60 LABELS "engine")

# gi.glass_pass (PHOTON-7 10-4, R6; L9) — A PANE IS SHADED BY THE LIGHT THAT REACHES IT, NEVER BY THE SURFACE BEHIND IT: a
# pane before a lamp-lit niche in a black world, its four blending modes against the hole (test_gi_glass_pass.cpp says the
# laws; red on the base: Glass, Additive and Modulate drew in the opaque pass and read the screen products of the wall
# behind them). A fixture, the ray tier (its no-ray row archived by NO-RAY-CUT-1, 2026-10-30).
add_executable(test_gi_glass_pass test_gi_glass_pass.cpp)
set_target_properties(test_gi_glass_pass PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_gi_glass_pass PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_gi_glass_pass PRIVATE JahshakaEngine)
add_dependencies(test_gi_glass_pass JahshakaEngineMedia)
jah_gpu_row(gi.glass_pass CLASS engine COMMAND test_gi_glass_pass ray
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.glass_pass PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
                     TIMEOUT 60 LABELS "engine")
set_tests_properties(gi.glass_pass PROPERTIES JAHSHAKA_TEST_FRAMES 328)

# gi.glass_escape (PHOTON-7 10-4, the R4 carry, design (D); L9) — A BLENDED PANE'S REFLECTION OF WHAT LIES BEYOND THE VOXEL
# CHAIN IS WHAT IS THERE: a metal mirror pane in a black world turned onto an emissive wall 120 m out (past the outermost
# cascade); Blend, Glass and Refractive at alpha 1 against the same pane opaque (the traced reflection's answer), and the
# stacked-glass limit measured (test_gi_glass_escape.cpp says the laws; red before (D): the blended pane's escapes read the
# black environment). A fixture, the ray tier.
add_executable(test_gi_glass_escape test_gi_glass_escape.cpp)
set_target_properties(test_gi_glass_escape PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_gi_glass_escape PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_gi_glass_escape PRIVATE JahshakaEngine)
add_dependencies(test_gi_glass_escape JahshakaEngineMedia)
jah_gpu_row(gi.glass_escape CLASS engine COMMAND test_gi_glass_escape trace
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.glass_escape PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
                     TIMEOUT 60 LABELS "engine" JAHSHAKA_TEST_FRAMES 548)
# ...and its WEIGHT half (a row of its own: each fixture under the 10 s budget): the record's weight against the fragment's
# own environment term, the bright sky and the sky past the fixed point's top (the fix round's F11)
jah_gpu_row(gi.glass_escape_weight CLASS engine COMMAND test_gi_glass_escape weight
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.glass_escape_weight PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
                     TIMEOUT 60 LABELS "engine" JAHSHAKA_TEST_FRAMES 422)

# gi.photon_window (PHOTON-7 10-4, item 2; L9) — A WINDOW PASSES THE LIGHT ITS MATERIAL PASSES, ON EVERY PATH: gi.sealed_sky's
# room with a 1 m pane in its roof (Glass / Blend / Refractive at alpha 0.1) against a hole, under a white sky and a sun
# through the opening; every reader (the sun patch, the room's diffuse and the mirror's specular in the pixel, the cards, the
# voxels, the field) = (1 - alpha) x the hole's within the paired readings' 2 SE + a code (test_gi_photon_window.cpp says the
# laws; red on the base on every traced path: the caches, the shadow maps and the traced sun hold the pane opaque). A
# fixture, the ray tier.
add_executable(test_gi_photon_window test_gi_photon_window.cpp)
set_target_properties(test_gi_photon_window PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_gi_photon_window PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_gi_photon_window PRIVATE JahshakaEngine)
add_dependencies(test_gi_photon_window JahshakaEngineMedia)
# One row a light: gi.photon_window the sky and the sun (R8's sun patch), gi.photon_window_sky the sky alone (R7's
# transmission of the sky's light), gi.photon_window_wall the sky alone through the window turned into the +z wall (the
# pane's faces along z: GT-1 stage 7's voxel-ray z-face misread, NONDET-1's class); the ray tier (the no-ray rows archived
# by NO-RAY-CUT-1, 2026-10-30).
foreach(_light sun sky wall)
    set(_name gi.photon_window)
    if(NOT _light STREQUAL "sun")
        string(APPEND _name "_${_light}")
    endif()
    jah_gpu_row(${_name} CLASS engine COMMAND test_gi_photon_window ray ${_light}
             WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
    set_tests_properties(${_name} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
                         TIMEOUT 60 LABELS "engine")
endforeach()
set_tests_properties(gi.photon_window PROPERTIES JAHSHAKA_TEST_FRAMES 368)
set_tests_properties(gi.photon_window_sky PROPERTIES JAHSHAKA_TEST_FRAMES 329)
set_tests_properties(gi.photon_window_wall PROPERTIES JAHSHAKA_TEST_FRAMES 243)

# gi.voxel_casters.object / .light (GATHER-TRUTH-1 stage 7, the lead's ruling (b) and the owner's word 2026-11-30) — WHAT
# CASTS IN THE RASTER SUN CASTS IN THE VOXELS' DIRECT: "object": a castShadows=false slab leaves the floor under it at the
# open floor's direct (>= 0.98), a casting one shadows it (<= 0.02; the control) - the light injection's shadow ray
# (jah_voxel_ray.glsl under JAH_VOX_RAY_CASTERS) reads the caster share; "light": a sun whose castShadows is off leaves
# both floors unshadowed (>= 0.98) - the injection takes no shadow ray for it (test_gi_voxel_casters.cpp says the law).
# A fixture.
add_executable(test_gi_voxel_casters test_gi_voxel_casters.cpp)
set_target_properties(test_gi_voxel_casters PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_gi_voxel_casters PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_gi_voxel_casters PRIVATE JahshakaEngine)
add_dependencies(test_gi_voxel_casters JahshakaEngineMedia)
foreach(_arm object light)
    jah_gpu_row(gi.voxel_casters.${_arm} CLASS engine COMMAND test_gi_voxel_casters ${_arm}
             WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
    set_tests_properties(gi.voxel_casters.${_arm} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
                         TIMEOUT 60 LABELS "engine" JAHSHAKA_TEST_FRAMES 32)
endforeach()

# gi.pane_stack (PHOTON-7 10-4 fix round, the one read's F4; L9) — A RAY THROUGH MORE PANES THAN A LIST HOLDS IS NEVER
# BLOCKED BY THEIR COUNT: twelve glass slabs over a floor, a Forward+ lamp above them - the floor reads T^12 of the hole
# (test_gi_pane_stack.cpp says the laws; red on the base: the ninth pane was confirmed opaque, the floor read 0); the GI on,
# a reading ray through them is counted past its list (rayQuery.panesOverflow). A fixture.
# ITS PRICE (GATHER-HANG-1, the final re-read's (c)): each run compiles four VCT/LightVctBounceInject compute permutations in its
# frames (its GI-on arm's; the warm-up's scenes never instance them and a row's own compiles are not promoted to the shared
# cache), so its ~2.6 s solo is its honest warm price, not a cold one.
add_executable(test_gi_pane_stack test_gi_pane_stack.cpp)
set_target_properties(test_gi_pane_stack PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_gi_pane_stack PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_gi_pane_stack PRIVATE JahshakaEngine)
add_dependencies(test_gi_pane_stack JahshakaEngineMedia)
jah_gpu_row(gi.pane_stack CLASS engine COMMAND test_gi_pane_stack ray
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.pane_stack PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
                     TIMEOUT 60 LABELS "engine" JAHSHAKA_TEST_FRAMES 19)
# ...and its CARDS arm (the one read's F3): the cards' direct half through the stack (T^12) and through one pane at 0.3
# (0.7) - red on the base: a table lamp through glass read 1 above T 0.5 and 0 below it
jah_gpu_row(gi.pane_stack_cards CLASS engine COMMAND test_gi_pane_stack cards
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.pane_stack_cards PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
                     TIMEOUT 60 LABELS "engine" JAHSHAKA_TEST_FRAMES 197)
# ...and its CUT arm (GATHER-HANG-1 stage 2, the lead's ruling (B): a cut ray answers as occluded; test_gi_pane_cut.cpp, its
# own file: its view declares its route): a mirror floor under four
# slabs and an emissive ceiling, the reflection's rays alone - uncut the floor reads T^4 of the hole; the door
# rayquery.stepBound 2 cuts every reflection ray: every texel finite, the floor exactly 0, the counter 2. Red on the base:
# the status field (rayQuery.proceedStepsMax) and the door do not exist.
add_executable(test_gi_pane_cut test_gi_pane_cut.cpp)
set_target_properties(test_gi_pane_cut PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_gi_pane_cut PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_gi_pane_cut PRIVATE JahshakaEngine)
add_dependencies(test_gi_pane_cut JahshakaEngineMedia)
jah_gpu_row(gi.pane_stack_cut CLASS engine COMMAND test_gi_pane_cut cut
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.pane_stack_cut PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
                     TIMEOUT 60 LABELS "engine" JAHSHAKA_TEST_FRAMES 55)
# gi.ray_nan_refused (GATHER-HANG-1 stage 2; jah_rq_alpha.glsl JAH_RQ_INIT): the same scene - a healthy scene refuses no
# ray (rayQuery.raysRefused 0); the door rayquery.nanRay traces invocation 0's rays from a NaN origin: the frames end,
# every such ray is refused and counted, every texel finite. Red on the base: the status field and the door do not exist.
jah_gpu_row(gi.ray_nan_refused CLASS engine COMMAND test_gi_pane_cut nanray
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.ray_nan_refused PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
                     TIMEOUT 60 LABELS "engine" JAHSHAKA_TEST_FRAMES 39)
# gi.lamps_outside (PHOTON-7 10-4, R9; L9) — SEVENTEEN LAMPS OUTSIDE A SEALED BOX LIGHT NOTHING INSIDE IT: a closed box in a
# black world, seventeen casting point lamps around it, the shadow-map budget at 2 (fifteen Forward+ lamps); through an
# opening they light the inside (the control), sealed every pixel inside reads 0 within a code (test_gi_lamps_outside.cpp
# says the laws; red on the base: a Forward+ lamp had no visibility). A fixture, the ray tier and its cards arm.
add_executable(test_gi_lamps_outside test_gi_lamps_outside.cpp)
set_target_properties(test_gi_lamps_outside PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_gi_lamps_outside PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_gi_lamps_outside PRIVATE JahshakaEngine)
add_dependencies(test_gi_lamps_outside JahshakaEngineMedia)
jah_gpu_row(gi.lamps_outside CLASS engine COMMAND test_gi_lamps_outside ray
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.lamps_outside PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
                     TIMEOUT 60 LABELS "engine" JAHSHAKA_TEST_FRAMES 17)
# ...and its CARDS arm (R9 (3)): twelve green lamps inside beside the seventeen red outside - more than sixteen lamps reach
# the floor's cards, each its own traced bit in the 48-lamp table: no red reaches the floor's card texels
jah_gpu_row(gi.lamps_outside_cards CLASS engine COMMAND test_gi_lamps_outside cards
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.lamps_outside_cards PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
                     TIMEOUT 60 LABELS "engine" JAHSHAKA_TEST_FRAMES 120)

# gi.card_build_late (COLD-BOOT-1 item 3) - THE REST LAW's INPUT IS A COMPLETE FRAME: a closed room on the Streaming pace,
# its view asynchronous. .late / .pso / .texture hold a card reader's build, every object's permutation, the floor's texture
# past the cache's demand window - no rest decision and giAtRest false while held, then the SAME resident set as a control;
# .unasked holds a build no reader asks for - the room rests and its landing changes nothing; .psofail / .buildfail /
# .corrupt force a FAILURE - final, never pending: the room comes to rest on the picture it can draw
# (test_gi_card_build_late.cpp says the laws). A fixture, one row a law.
add_executable(test_gi_card_build_late test_gi_card_build_late.cpp)
set_target_properties(test_gi_card_build_late PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_gi_card_build_late PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_gi_card_build_late PRIVATE JahshakaEngine)
add_dependencies(test_gi_card_build_late JahshakaEngineMedia)
jah_gpu_row(gi.card_build_late.late CLASS engine COMMAND test_gi_card_build_late late
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.card_build_late.late PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
                     TIMEOUT 60 LABELS "engine" JAHSHAKA_TEST_FRAMES 293)
jah_gpu_row(gi.card_build_late.unasked CLASS engine COMMAND test_gi_card_build_late unasked
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.card_build_late.unasked PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
                     TIMEOUT 60 LABELS "engine" JAHSHAKA_TEST_FRAMES 146)
jah_gpu_row(gi.card_build_late.pso CLASS engine COMMAND test_gi_card_build_late pso
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
         COLD "its subject is a permutation still compiling: the room's must be cold in the process (the fixture's shaderCacheOff)")
set_tests_properties(gi.card_build_late.pso PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
                     TIMEOUT 60 LABELS "engine" JAHSHAKA_TEST_FRAMES 283)
jah_gpu_row(gi.card_build_late.texture CLASS engine COMMAND test_gi_card_build_late texture
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.card_build_late.texture PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
                     TIMEOUT 60 LABELS "engine" JAHSHAKA_TEST_FRAMES 239)
# .texture_lands (REDS-C2, the lead's red at 1.6): a map that lands after its wearer's cards were captured re-captures them.
# A new row: priced from its solo run, never SHIP.
jah_gpu_row(gi.card_build_late.texture_lands CLASS engine COMMAND test_gi_card_build_late texture_lands
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.card_build_late.texture_lands PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
                     TIMEOUT 60 LABELS "engine" JAHSHAKA_TEST_FRAMES 189)
jah_gpu_row(gi.card_build_late.psofail CLASS engine COMMAND test_gi_card_build_late psofail
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.card_build_late.psofail PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
                     TIMEOUT 60 LABELS "engine" JAHSHAKA_TEST_FRAMES 281)
jah_gpu_row(gi.card_build_late.buildfail CLASS engine COMMAND test_gi_card_build_late buildfail
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.card_build_late.buildfail PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
                     TIMEOUT 60 LABELS "engine" JAHSHAKA_TEST_FRAMES 92)
jah_gpu_row(gi.card_build_late.corrupt CLASS engine COMMAND test_gi_card_build_late corrupt
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.card_build_late.corrupt PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
                     TIMEOUT 60 LABELS "engine" JAHSHAKA_TEST_FRAMES 233)
# .window (COLD-BOOT-1's leftover L2, built by SHADER-SYSTEM-1): a frame that turns incomplete between the rest decision's
# schedule and its fire takes no decision (the door frames.incompleteHold). A new row: priced from its solo run, never SHIP.
jah_gpu_row(gi.card_build_late.window CLASS engine COMMAND test_gi_card_build_late window
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.card_build_late.window PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
                     TIMEOUT 60 LABELS "engine" JAHSHAKA_TEST_FRAMES 372)
# .failwait (COLD-BOOT-1's leftover L1, built by SHADER-SYSTEM-1): an object whose own permutation FAILED while its
# placeholder still compiles is a pending skip - the frame is incomplete until its answer lands. A new row: never SHIP.
jah_gpu_row(gi.card_build_late.failwait CLASS engine COMMAND test_gi_card_build_late failwait
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
         COLD "its subject is a placeholder still compiling: the room's must be cold in the process (the fixture's shaderCacheOff)")
set_tests_properties(gi.card_build_late.failwait PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
                     TIMEOUT 60 LABELS "engine" JAHSHAKA_TEST_FRAMES 215)

# .silent (SHADER-SYSTEM-1 stage 7, the lead's ruling P1): EVERY ray consumer refused by its build in flight marks its
# scene's frame incomplete (bit 2) - the card gather, the card movers and the voxel sides refused silently before. A new
# row: priced from its solo run, never SHIP.
jah_gpu_row(gi.card_build_late.silent CLASS engine COMMAND test_gi_card_build_late silent
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.card_build_late.silent PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
                     TIMEOUT 60 LABELS "engine" JAHSHAKA_TEST_FRAMES 135)

# .complete (SHADER-SYSTEM-1 stage 7, call 3; the lead's ruling P1): a ray build in flight is never joined on a COMPLETE
# frame of an asynchronous room (its frames incomplete by bit 2); a synchronous room joins it, on purpose (the control).
# A new row: priced from its solo run, never SHIP.
jah_gpu_row(gi.card_build_late.complete CLASS engine COMMAND test_gi_card_build_late complete
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.card_build_late.complete PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
                     TIMEOUT 60 LABELS "engine" JAHSHAKA_TEST_FRAMES 60)

# gi.route_landing.gather (SHADER-SYSTEM-1 stage 7, P3; the lead's ruling): A RAY ROUTE JOINS A FRAME ONLY WHEN ITS
# PIPELINE AND ITS LANDED SET ARE BOTH BUILT - the gather's build held while the room draws, then released: its landing and
# the frames after it build nothing in a frame, draw no placeholder, skip nothing (RED before P3: 30 pending skips, the
# picture cut to black); at rest 0 ahead passes (the arm shaders.aheadPassOff's picture compare is OWED: no verdict in this
# room). COLD: its subject is permutations still unbuilt. A new row: priced from its solo run, never SHIP.
jah_gpu_row(gi.route_landing.gather CLASS engine COMMAND test_gi_card_build_late landing_gather
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
         COLD "its subject is the landed pass's permutations still unbuilt: the room's must be cold in the process (the fixture's shaderCacheOff)")
set_tests_properties(gi.route_landing.gather PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
                     TIMEOUT 60 LABELS "engine" JAHSHAKA_TEST_FRAMES 1100)

# gi.route_landing.order (SHADER-SYSTEM-1 stage 7; the owner 2026-11-23: "faster loading over correctness when loading in
# shaders"): THE FRAME's OWN REQUESTS ARE SERVED FIRST - a cold room with both ray routes held (the ahead pass and the
# request-only hit decode running), two engines in one process. THREE LAWS: (1) THE ORDER, a count: with P3 ON, 0
# ahead-class jobs taken by the service while the frame's own queue held a job (the fork's count in its take, exact; 0 by
# the take's construction, so it guards those lines against an edit), its control ON's ahead class ran jobs (> 0) and
# OFF's none; (2) the two held pictures within ONE DISPLAY CODE a pixel (a rest seeded from its moving history weighs
# the seed at most 8.3e-4 at a stop: 0.21 code - the derivation in the test); (3) THE OWNER's LAW, the time: the room's
# held picture with P3 ON no later than OFF + 132 frames (twice the OFF spread of five solo runs). RED with the take
# serving the ahead class first (the count > 0), on a flipped input ((2): the OFF floor's albedo, 4,096 pixels up to 7
# codes) and with the ahead class removed (ON 763 against OFF 505: the time). COLD: its subject is the room's
# permutations still unbuilt. A new row: priced from its solo run, never SHIP.
jah_gpu_row(gi.route_landing.order CLASS engine COMMAND test_gi_card_build_late landing_order
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
         COLD "its subject is the order the room's permutations are built in, from unbuilt: cold in the process (the fixture's shaderCacheOff)")
set_tests_properties(gi.route_landing.order PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
                     TIMEOUT 60 LABELS "engine" JAHSHAKA_TEST_FRAMES 1350)

# gi.route_landing.capture (SHADER-SYSTEM-1 stage 7, item 2 (A)): THE CARD CAPTURE's PERMUTATIONS ARE ASKED BEFORE THE
# LANDING THAT COMPLETES THE FRAME - the first cards are captured only then (an arrival needs an open demand window, opened
# by the completion serial's edge; a held route keeps the frame incomplete). Both ray routes held until the service is
# empty, the reflection released and drawn, the service empty again, then the gather released: its landing completes the
# frame, and over it and 30 frames the service is asked for 0 GRAPHICS permutations (compute printed beside); controls: the
# gather drawn within 4 frames, the cards captured (> 0); at rest 0 slot passes. RED without the slot: the capture pass's
# PBS pair first asked at the landing. COLD. A new row: priced from its solo run, never SHIP.
jah_gpu_row(gi.route_landing.capture CLASS engine COMMAND test_gi_card_build_late landing_capture
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
         COLD "its subject is the capture pass's permutations still unbuilt: the room's must be cold in the process (the fixture's shaderCacheOff)")
set_tests_properties(gi.route_landing.capture PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
                     TIMEOUT 60 LABELS "engine" JAHSHAKA_TEST_FRAMES 1000)

# gi.route_landing.ahead_picture (SHADER-SYSTEM-1 stage 7, item 3): THE AHEAD PASS CHANGES NO PICTURE - the room with a Sky
# Light, World fog and a blended pane in view (a leaked stand-in is invisible in a closed grey room and visible where users
# build: the blended pass's fog sky-visibility stand-in); both ray routes held (the gather owed: its ahead pass runs every
# frame) until the service is empty and the picture still; frame A with the ahead pass running, B with the measuring arm
# shaders.aheadPassOff on, A' with it off again, ONE process: A == B == A' exactly. RED with the ahead pass's stand-ins
# left bound for the real pass.
# COLD by design (the fixture owns its state). A new row: priced from its solo run, never SHIP.
jah_gpu_row(gi.route_landing.ahead_picture CLASS engine COMMAND test_gi_card_build_late ahead_picture
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
         COLD "the fixture owns its state: the room's permutations unbuilt in the process (shaderCacheOff), no warm-up boot holds them")
set_tests_properties(gi.route_landing.ahead_picture PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
                     TIMEOUT 60 LABELS "engine" JAHSHAKA_TEST_FRAMES 1065)

# gi.fog_shaft / gi.fog_sealed (PHOTON-7 10-4, R11; L9) - A MEDIUM IS LIT BY WHAT REACHES IT: a black room, the World
# fog the picture's only light, a sun through a roof opening - the opening lights the fog, the roof closed leaves it dark,
# a pane passes (1 - alpha) of the shaft; and the sealed room with the sun and a Sky Light dark at the ray tier, its control
# (the sky alone through the opening) lit (test_gi_fog_inscatter.cpp says the laws; red on the base: the fog scattered its
# colour with no visibility). A fixture, one row a law.
add_executable(test_gi_fog_inscatter test_gi_fog_inscatter.cpp)
set_target_properties(test_gi_fog_inscatter PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_gi_fog_inscatter PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_gi_fog_inscatter PRIVATE JahshakaEngine)
add_dependencies(test_gi_fog_inscatter JahshakaEngineMedia)
jah_gpu_row(gi.fog_shaft CLASS engine COMMAND test_gi_fog_inscatter shaft
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.fog_shaft PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
                     TIMEOUT 60 LABELS "engine" JAHSHAKA_TEST_FRAMES 25)
jah_gpu_row(gi.fog_sealed CLASS engine COMMAND test_gi_fog_inscatter sealed
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.fog_sealed PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
                     TIMEOUT 60 LABELS "engine" JAHSHAKA_TEST_FRAMES 118)
# ...and THE SEALED HALL PAST THE SHADOW DISTANCE (the one read's F9): its far fog is dark - the march past its last split
# takes the sun's TLAS ray (red on the base: the sun read open past 500 m)
jah_gpu_row(gi.fog_far_hall CLASS engine COMMAND test_gi_fog_inscatter far
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.fog_far_hall PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
                     TIMEOUT 60 LABELS "engine" JAHSHAKA_TEST_FRAMES 17)

# gi.hit_list_demand (PHOTON-2 stage 2's tail, 1.6 A2; PHOTON-7 stage 0: its forced-overflow arm only) — A DROPPED HIT
# RECORD IS NO SAMPLE: jahlab on photon-room with every gather ray a record (gather.decodeHits); the overflow arm
# rq.hitListCap holding the records to a third FORCES drops and the floor stays within one code (the picture's
# quantum) of the undropped session (hit_list_demand.sh says the law and the base). 960x540; two sessions of 151 frames.
if(TARGET jahlab)
    jah_gpu_row(gi.hit_list_demand CLASS engine FRAMES 302
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/hit_list_demand.sh $<TARGET_FILE:jahlab>
                ${CMAKE_CURRENT_BINARY_DIR}/work/hit_list_demand
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(gi.hit_list_demand PROPERTIES TIMEOUT 60 LABELS "engine")
endif()

# gi.light_is_world (PHOTON-7 stage 1, L1: LIGHT IS A WORLD FUNCTION) — the direct term of a world voxel is the same at two
# placements of its cascade (the occluders in cascade 1's and 2's shells, a cut-out partial plane, a lamp in range of one
# placement only), a pinned chain neither aborts nor moves when the eye or the pin moves, and the floor under an 8 m
# plate is dark at every tier (the march through the chain to the last cascade's exit). jahlab's `pin` and `voxels`
# doors on photon-shells and photon-roof (light_is_world.sh says the arms, the band and the base). 960x540; two sessions,
# 125 + 67 frames (LAB END, 2026-10-23).
if(TARGET jahlab)
    jah_gpu_row(gi.light_is_world CLASS engine FRAMES 192
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/light_is_world.sh $<TARGET_FILE:jahlab>
                ${CMAKE_CURRENT_BINARY_DIR}/work/light_is_world
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(gi.light_is_world PROPERTIES TIMEOUT 60 LABELS "engine")
endif()

# gi.sealed_store_sky (SKY-LEAK-1 stage 3, the lead's P9 D3) — A SEALED ROOM's STORE IS THE SAME UNDER ANY SKY INSIDE THE
# ROOM: every level-0 half of cascades 1-3 in a cell whose centre lies inside photon-sealed's room holds the same light
# under two skies (its control: the shell's outer halves move). jahlab's `voxels <c> halves` door, three sessions (the
# first sky twice: the store's first-frames noise) - sealed_store_sky.sh says the law, the bar and the base. 960x540;
# FRAMES counted from the runs (LAB END 49 + 49 + 48, 2026-12-04).
if(TARGET jahlab)
    jah_gpu_row(gi.sealed_store_sky CLASS engine FRAMES 146
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/sealed_store_sky.sh $<TARGET_FILE:jahlab>
                ${CMAKE_CURRENT_BINARY_DIR}/work/sealed_store_sky
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(gi.sealed_store_sky PROPERTIES TIMEOUT 60 LABELS "engine")
endif()

# gi.first_frames (FIRST-FRAMES-FIX; plan 1.6) — TWO PROCESSES AT AN EQUAL INPUT DRAW EQUAL CODES FROM THE FIRST FRAME:
# jahlab twice on photon-sealed, frames 1..8 shot from the first frame (before the GI arm exists and while it builds), every
# shot EXACT; its control: a third process with the camera 1 cm aside differs at every frame (first_frames.sh says the law
# and the base: a full hit list kept its records in the GPU's order). 960x540; FRAMES counted from the runs (LAB END 9 x 3).
if(TARGET jahlab)
    jah_gpu_row(gi.first_frames CLASS engine FRAMES 27
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/first_frames.sh $<TARGET_FILE:jahlab>
                ${CMAKE_CURRENT_BINARY_DIR}/work/first_frames
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(gi.first_frames PROPERTIES TIMEOUT 60 LABELS "engine")
endif()

# gi.card_edge_furnace (GATHER-TRUTH-1 stage 9f item 2) — A CARD's TEXEL AT A CONTACT EDGE HOLDS THE OPEN SURFACE's
# RADIANCE: jahlab on photon-furnace (a closed box of pure emitters on one Lambert floor, two contact edges placed inside
# a card texel), the floor's card read at 1 mm .. 10 texels from each edge at rho E within one code; its controls: a hit
# in a straddling texel, the interior at the law; and its SEALED CASE (one wall overlapped through the floor, a sky of
# radiance 4 outside): every texel of the floor's top face holds rho E or nothing (card_edge_furnace.sh says the law,
# the controls and the base).
if(TARGET jahlab)
    jah_gpu_row(gi.card_edge_furnace CLASS engine FRAMES 131
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/card_edge_furnace.sh $<TARGET_FILE:jahlab>
                ${CMAKE_CURRENT_BINARY_DIR}/work/card_edge_furnace
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(gi.card_edge_furnace PROPERTIES TIMEOUT 60 LABELS "engine")
endif()

# gi.walk_court / gi.walk_glass (PHOTON-7 stage 0, L6: THE WALK IS THE PRODUCT) — THE WALKING ROWS, ONE A SCENE (ONE ROW
# PER PROOF, the lead's ruling 2026-10-28: the combined gi.walk's frames were already the fewest its laws need and its
# wall reached 70-87 s on a loaded box): jahlab's stillness door on photon-court's 15 m crossing and on photon-glass's
# 2.4 m walk, each a LIVE and two GI-FROZEN walks on one warm cache (a prime session first); M1 per class (live less
# frozen per pixel: mean / p99 / share over one code) and the hitch law on the wall and the GPU clock PRINTED - the bars
# are the later stages'; each asserts only its instrument's laws: frozen = frozen, the arms start equal, the classes
# cover the counted pixels (walk.sh says the laws and the base). 960x540; four sessions each: the prime's 7 frames and
# three walks of the hold + teleport + hold:1 + the 60-frame walk + the 8-frame window + 1 (LAB END: the court 231; the
# glass: its chain below). ALL THE CARD'S SLOTS (TOKENS 8): their GPU clocks are read alone.
if(TARGET jahlab)
    jah_gpu_row(gi.walk_court CLASS engine TOKENS 8 SHIP FRAMES 700
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/walk.sh $<TARGET_FILE:jahlab> ${CMAKE_CURRENT_BINARY_DIR}/work/walk_court
                --court
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(gi.walk_court PROPERTIES TIMEOUT 60 LABELS "engine")
    # gi.walk_glass ONE SESSION, A VERDICT PER PROOF (TEST-COST-1 B2; walk.sh --glass, tests/support/session.sh): live (the
    # prime + the live walk; its clocks alone) -> frozen (the frozen walk + M1; NOT RUN behind live) -> frozen2 (the second
    # frozen walk + L1; NOT RUN behind frozen), each by its split row's name (call 8: OPEN_REDS and intermittent_rows.txt name
    # gi.walk_glass.frozen / .frozen2). Each walk from `rest 1200 held` (every reader held - the glass holds ~1,000 rest
    # frames in since 11-2 (8)); the walks boot on ONE cache's bytes (the live walk's primed cache, restored before each
    # frozen walk); EACH WALKS FROM ITS OWN HOLD and L1 / L2 compare two holds by the two-holds law (TESTS-TRUE: the held
    # picture is a function of its sample history; walk.sh, walk_m1.py --two-holds) - never byte for byte.
    # Not SHIP (draft B keeps gi.walk_court as gi's row). Frames at photon-7 188268ffc: the rest 828, each walk 903 (the live
    # one + the prime's 7) - the whole row was 2,020 then (HARNESS-3 (f) split it at 600-frame holds).
    jah_gpu_row(gi.walk_glass CLASS engine TOKENS 8 FRAMES 2716 VERDICTS live frozen frozen2
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/walk.sh $<TARGET_FILE:jahlab> ${CMAKE_CURRENT_BINARY_DIR}/work/walk_glass
                --glass
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(gi.walk_glass PROPERTIES TIMEOUT 60 LABELS "engine")
endif()

# gi.walk_rough (PHOTON-7 stage 7, 7-3; R12) — THE ROUGH SPECULAR'S WALK LAGS ITS CONVERGED PICTURE BY NO MORE THAN ITS
# MEMORY AND ITS NOISE: rough_lag.sh on photon-rough (its four rough metal strips, the lobe alone): at walk frame k per rough
# pixel |walk - conv| <= (1 - 1/n_eff)(|conv(k) - conv(k - h)| + 1) + 3 sd + 1, breaking <= 1 % (the lag law, RE-DERIVED in
# ROUGH-LOBE-HISTORY-1 stage 2C: the EMA's own lag from the slope h frames behind, n_eff = min(n + 1/2, h); sd the spread
# of walk - conv, sigma sqrt(V(n) + 1/R); h and R read from the walk's record; derived in rough_lag.sh's header, its
# arithmetic checked by gi.walk_rough.law); and THE SEAM LAW (ROUGH-LOBE-HISTORY-1 2A: the seam pixels break that law
# no more often than the interior's, 3 SE of two proportions - a seam remembers its own surface; RED-ONCE (RLH1-S4, the
# pictures read before SMAA): the own-surface pick off, 4.80 / 4.55 %, spikes/rlh1-s4/red-once/; the strip corner's residue
# (stage 3: 0.106 / 0.115 %) was SMAA's, not the history's: read before it, 0.0000 / 0.0000 %). ONE SESSION, A VERDICT PER
# PROOF (TEST-COST-1 B2; tests/support/session.sh; the verdicts by the names its split rows had, call 8): walk (the walk
# session, its dump kept at frames 14 / 28 / 59), then ONE converged session for k = 14 and 28 (the poses k - h and k, the
# twelve raw frames at k), k14 / k28 (the law at each k; NOT RUN behind walk), seam (on k14's and k28's kept law.npz; NOT
# RUN behind either); gi.walk_rough.k59 its OWN ROW (its own walk, then its law: the three k in one session read 49.52 s,
# over the 45-s quiet cap - the lead's ruling). The walk's arm door: ROUGH_LAG_WALK_ARM (rough_lag.sh's header).
# CONVERGED is the lab's `rest 600` (GiStatus::giAtRest). 960x540; FRAMES the split rows' (stage 2C's run): 350 + 454 + 438;
# k59's 350 + 420.
if(TARGET jahlab)
    jah_gpu_row(gi.walk_rough CLASS engine TOKENS 8 FRAMES 1242 VERDICTS walk k14 k28 seam
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/rough_lag.sh $<TARGET_FILE:jahlab> ${CMAKE_CURRENT_BINARY_DIR}/work/walk_rough
                session
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(gi.walk_rough PROPERTIES TIMEOUT 60 LABELS "engine")
    jah_gpu_row(gi.walk_rough.k59 CLASS engine TOKENS 8 FRAMES 770
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/rough_lag.sh $<TARGET_FILE:jahlab> ${CMAKE_CURRENT_BINARY_DIR}/work/walk_rough_k59
                k59 ${CMAKE_CURRENT_BINARY_DIR}/work/walk_rough_k59_law
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(gi.walk_rough.k59 PROPERTIES TIMEOUT 60 LABELS "engine")
    # gi.walk_rough.nm (RLH1-S4, the lead's rulings 8 / 13 / 15) — THE SAME LAG LAW ON A NORMAL-MAPPED WALK (photon-rough-nm:
    # the strips' strong normal map): the walk and its k = 14 law in one row, its own dirs. It holds only where the lobe's
    # history is transported to this pixel's normal and widened roughness (rough_lag.sh's header); RED on the R8 key alone
    # (spikes/rlh1-s4/red-once/gi.walk_rough.nm.txt).
    jah_gpu_row(gi.walk_rough.nm CLASS engine TOKENS 8 FRAMES 804
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/rough_lag.sh $<TARGET_FILE:jahlab> ${CMAKE_CURRENT_BINARY_DIR}/work/walk_rough_nm
                nm ${CMAKE_CURRENT_BINARY_DIR}/work/walk_rough_nm_k14
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(gi.walk_rough.nm PROPERTIES TIMEOUT 60 LABELS "engine")
    # gi.walk_rough.nm_starts (RLH1-S4, the lead's ruling 15) — THE OWN-SURFACE RESTARTS of the normal-mapped walk within
    # the control's order (2 x its mean; derived in rough_lag.sh's header), the control in the same session (the strips'
    # normal maps taken off). RED with the old key (the widened byte): spikes/rlh1-s4/red-once/gi.walk_rough.nm_starts.txt.
    jah_gpu_row(gi.walk_rough.nm_starts CLASS engine TOKENS 8 FRAMES 700
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/rough_lag.sh $<TARGET_FILE:jahlab> ${CMAKE_CURRENT_BINARY_DIR}/work/walk_rough_starts
                starts
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(gi.walk_rough.nm_starts PROPERTIES TIMEOUT 60 LABELS "engine")
endif()
# gi.walk_rough.law (ROUGH-LOBE-HISTORY-1 stage 2C) — THE LAG LAW's ARITHMETIC IS THE EMA's: `rough_lag.sh law` runs the
# k rows' own allowance (LAW_PY, derived in its header) on synthetic ramps through the shader's history rule - the closed
# form (h - 1) s exact, the bound (1 - 1/n_eff) h s under refusals and fast cuts, the allowance read from two 8-bit
# pictures h frames apart a bound at every slope and offset and no looser than their rounding (h itself is read by the k
# rows from the walk record's history_frames column, never derived). RED for the old forward-step form (granted 0 for a
# 2.7-code lag). No card, no display.
add_test(NAME gi.walk_rough.law COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/rough_lag.sh law)
set_tests_properties(gi.walk_rough.law PROPERTIES LABELS "gi" TIMEOUT 60)
set_tests_properties(gi.walk_rough.law PROPERTIES JAHSHAKA_TEST_FRAMES 0)
jah_no_display(gi.walk_rough.law)

# gi.walk_area (PHOTON-7 stage 7: the walk 7-A owed, at the stage's master check) — THE AREA LIGHT'S PENUMBRA WALK:
# walk.sh --area on photon-area (a plate's 3 m penumbra across the floor, a glossy strip through it): M1 and the live
# residual per class printed (the area visibility's history stepping while the camera moves); the walk's own laws
# asserted. 960x540; three sessions.
if(TARGET jahlab)
    jah_gpu_row(gi.walk_area CLASS engine TOKENS 8 FRAMES 1342
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/walk.sh $<TARGET_FILE:jahlab> ${CMAKE_CURRENT_BINARY_DIR}/work/walk_area --area
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(gi.walk_area PROPERTIES TIMEOUT 60 LABELS "engine")
endif()

# gi.rough_lobe_quadrature / gi.rough_reference (PHOTON-7 stage 7, 7-3) — THE ROUGH SPECULAR'S TWO LAWS (rough_spec.sh):
# the split sum's own error - the shipped read against the brute-force quadrature of the same probe map, within a code -
# and the lobe at rest against the traced reflection's 4,096-sample reference, its energy within the reference's SE + 1
# code (R12; declared red - rough_spec.sh says why).
if(TARGET jahlab)
    jah_gpu_row(gi.rough_lobe_quadrature CLASS engine TOKENS 8 FRAMES 270
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/rough_spec.sh $<TARGET_FILE:jahlab> ${CMAKE_CURRENT_BINARY_DIR}/work/rough_quad --quadrature
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(gi.rough_lobe_quadrature PROPERTIES TIMEOUT 60 LABELS "engine")
    jah_gpu_row(gi.rough_reference CLASS engine TOKENS 8 FRAMES 4560
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/rough_spec.sh $<TARGET_FILE:jahlab> ${CMAKE_CURRENT_BINARY_DIR}/work/rough_ref --reference
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(gi.rough_reference PROPERTIES TIMEOUT 60 LABELS "engine")
endif()

# gi.low_gather (PHOTON-7 stage 7, 7-4) — LOW GAINS THE GATHER: low_gather.sh on photon-court, Low against Medium within
# their sampling noise (at Medium, its own gather row against Low's by the arms, each converged at two rest seeds), the Low
# tier's gather shape asserted, the gather's GPU rows over a 30-frame walk and its VRAM printed. 960x540; two sessions.
if(TARGET jahlab)
    jah_gpu_row(gi.low_gather CLASS engine TOKENS 8 FRAMES 1650
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/low_gather.sh $<TARGET_FILE:jahlab> ${CMAKE_CURRENT_BINARY_DIR}/work/low_gather
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(gi.low_gather PROPERTIES TIMEOUT 60 LABELS "engine")
endif()

# gi.walk_bistro is ARCHIVED (PHOTON-7 stage 5, the lead's ruling): its laws cannot fit 60 s at Bistro's ~25 ms a frame in
# Debug - measured warm (scripts/lab/warm.sh), its hold cut to the frozen arm's minimum (the reflection held from frame
# 611: 620), the live session 28.5 s, the frozen 16.5 s, then M1 past the cap. A MEASURE run by hand once at the master
# check: walk.sh <jahlab> <work dir> --bistro <BistroExterior.fbx> <data root> under scripts/gpu-exclusive.sh, after
# scripts/lab/warm.sh --tier epic at the walk's two poses on that data root (walk.sh says them; a stamp is keyed on the tier and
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

# gi.fast_update (PHOTON-7 stage 8B, B5's acceptance: LUMEN's FAST UPDATE) - photon-glass's mover slid 1.5 m in 60
# frames in the gather's own picture (480x270): the probes the motion's hits reach counted (moving rays; their own F past
# one half), and the settle to the bar after the motion at most HALF the fast update's off (8 frames, measured once with
# the arm). fast_update.sh says the law and derives our N' from Lumen's. One jahlab session: 720 frames.
if(TARGET jahlab)
    jah_gpu_row(gi.fast_update CLASS engine FRAMES 720
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/fast_update.sh $<TARGET_FILE:jahlab>
                ${CMAKE_CURRENT_BINARY_DIR}/work/fast_update
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(gi.fast_update PROPERTIES TIMEOUT 60 LABELS "engine")
    # gi.fast_update.smoothed (AA-PROFILES-1 stage 3, the queue's BACK): the same session on the PRODUCT's picture (the
    # smoothed SMAA, no pin) under the same law - a moved object shows at once (fast_update.sh says it).
    jah_gpu_row(gi.fast_update.smoothed CLASS engine FRAMES 720
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/fast_update.sh $<TARGET_FILE:jahlab>
                ${CMAKE_CURRENT_BINARY_DIR}/work/fast_update_smoothed smoothed
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(gi.fast_update.smoothed PROPERTIES TIMEOUT 60 LABELS "engine")
endif()

# gi.hold_after_stop (PHOTON-2 stage 2 and its round, rev 8's H4 as rev 9 restated it) — THE GATHER SETTLES, THEN HOLDS:
# jahlab's stillness door on photon-room (a walk inside one cell; a lamp step from an UNPACED rest, judged PACED: no
# reversal past 3 codes, the rounds contract by rate, 0 codes after the hold - RELIGHT-B's re-statement) and
# photon-court's 15 m crossing (no post-stop frame changes more than the walk's largest, 0 codes once the stores read
# settled and after the hold, the hold <= the last input write + 17, the field's last write <= 40 frames, a follow frame's extra GPU <= 3 ms and its entering planes' fill
# frames stepping no more pixels than the same crossing with them inline - J1's fade) and THE FOLIAGE CLASS (K5).
# hold_after_stop.sh says the law and the base.
# (f) DECLARED RED to FEEDBACK-ORDER-1 (BISTRO-REST-1, the lead's ruling 2026-11-02): photon-room's ceiling lies in
# cascade 1 alone, whose input reaches cascade 0 in its scheduler's sweeps (the cursor-ordered passes of a budget-starved
# outer cascade) - reproduced as gi.feedback_closed_box.room_geom, red on photon-7 and on this lane's tip by the same
# wave; green on B (4a31da26f) only because its footprint hit read hid it.
# 960x540; TWO ROWS BY SCENE (URGENT #147, 2026-11-02: the five sessions in one row were 38-40 s quiet and timed out at
# 60.06 s in a master under the shared box's load, the frame lines identical - split by proof, nothing cut):
#   gi.hold_after_stop        - photon-room: the sub-cell walk (1), (2), the plaster; the lamp step's (f); 393 + 451 frames.
#   gi.hold_after_stop.court  - photon-court: the crossing (a), (b), (c), (g), (d) and the foliage class (K5, L8): the
#                               crossing, its gather.classOff twin and its gi.fieldEnterInline twin; 3 x 483 frames.
if(TARGET jahlab)
    jah_gpu_row(gi.hold_after_stop CLASS engine FRAMES 844
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/hold_after_stop.sh $<TARGET_FILE:jahlab>
                ${CMAKE_CURRENT_BINARY_DIR}/work/hold_after_stop room
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(gi.hold_after_stop PROPERTIES TIMEOUT 60 LABELS "engine")
    jah_gpu_row(gi.hold_after_stop.court CLASS engine FRAMES 1449
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/hold_after_stop.sh $<TARGET_FILE:jahlab>
                ${CMAKE_CURRENT_BINARY_DIR}/work/hold_after_stop_court court
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(gi.hold_after_stop.court PROPERTIES TIMEOUT 60 LABELS "engine")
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

# gi.card_face_index (GT1-CARDINDEX) — THE GRID CARD PICK IS THE FULL SCAN's, BIT FOR BIT: over generated instances and
# hits, the pick that reads only the hit's cell of each face grid and its neighbour within 1/64 cell of an edge (holes
# where a card is not held), ties to the lower card index, takes the full scan's card on every hit
# (test_gi_card_face_index.cpp says the law, its bound and its controls). Pure geometry: no display.
add_executable(test_gi_card_face_index test_gi_card_face_index.cpp)
set_target_properties(test_gi_card_face_index PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
target_include_directories(test_gi_card_face_index PRIVATE ${CMAKE_SOURCE_DIR})
add_test(NAME gi.card_face_index COMMAND test_gi_card_face_index WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.card_face_index PROPERTIES LABELS "gi" TIMEOUT 60)
set_tests_properties(gi.card_face_index PROPERTIES JAHSHAKA_TEST_FRAMES 0)
jah_no_display(gi.card_face_index)

# gi.card_light_list (GT1-LAMPS; OPEN_REDS 1.15) — A CARD'S LIGHTS ARE A FUNCTION OF THE CARD, NEVER OF ITS BATCH: over
# generated worlds (twins whose shares tie, cards 0.2-40 m, any axis), every card relit in random batches of 16 gets the
# same list and lamp table as its own top 64 of the world by (share, index) (test_gi_card_light_list.cpp says the law and
# its controls; the engine's own pick, irisgl engine/src/CardLightList.h). Pure arithmetic: no display.
add_executable(test_gi_card_light_list test_gi_card_light_list.cpp)
set_target_properties(test_gi_card_light_list PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
target_include_directories(test_gi_card_light_list PRIVATE ${CMAKE_SOURCE_DIR})
add_test(NAME gi.card_light_list COMMAND test_gi_card_light_list WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.card_light_list PROPERTIES LABELS "gi" TIMEOUT 60)
set_tests_properties(gi.card_light_list PROPERTIES JAHSHAKA_TEST_FRAMES 0)
jah_no_display(gi.card_light_list)

# gi.hit_specular_mobility (PHOTON-7 11-2 (3), C2: THE HIT'S OWN SPECULAR) — A SURFACE SEEN IN A REFLECTION REFLECTS THE
# WORLD THE SAME STILL AND AS A MOVER, AND CONTINUOUSLY IN ITS METALNESS: a glossy slab under an emissive ceiling panel,
# seen in a mirror; (1) still against a mover within q + 3 SE, (2) metalness 0.49 against 0.51 within 5 % + q + 3 SE
# (test_gi_hit_specular_mobility.cpp; RED before C2: the still hit's store held the indirect specular only as its lobe's
# integral, and the metal switch decoded 0.51). Four arms, a scene each, in one process; 256x144.
add_executable(test_gi_hit_specular_mobility test_gi_hit_specular_mobility.cpp)
set_target_properties(test_gi_hit_specular_mobility PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_gi_hit_specular_mobility PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_gi_hit_specular_mobility PRIVATE JahshakaEngine)
add_dependencies(test_gi_hit_specular_mobility JahshakaEngineMedia)
jah_gpu_row(gi.hit_specular_mobility CLASS engine COMMAND test_gi_hit_specular_mobility
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.hit_specular_mobility PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
                     TIMEOUT 60 LABELS "engine")
set_tests_properties(gi.hit_specular_mobility PROPERTIES JAHSHAKA_TEST_FRAMES 895)

# WHAT A SCRIPT ROW HERE NEEDS BUILT beyond its command line (jah_builds, tests/CMakeLists.txt): the walk's law part checks
# its own arithmetic (rough_lag.sh law), nothing the build makes.
jah_builds(none ROWS gi.walk_rough.law)
# gi.async_arm_cold (SHADER-SYSTEM-1 7a, fixes B, C, D) - THE LIGHTING ARM OF AN ASYNCHRONOUS SCENE NEVER COMPILES IN A
# FRAME: no shader cache, an offscreen Live view compiling in the background on the Streaming pace, a floor, a box, a sun
# and the voxel GI; the deferred path ran, 0 compute templates parsed and 0 pipelines built in any frame, the arm lands
# once the compiler is empty (test_gi_async_arm_cold.cpp says the laws). A fixture.
add_executable(test_gi_async_arm_cold test_gi_async_arm_cold.cpp)
set_target_properties(test_gi_async_arm_cold PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_gi_async_arm_cold PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_gi_async_arm_cold PRIVATE JahshakaEngine)
add_dependencies(test_gi_async_arm_cold JahshakaEngineMedia)
jah_gpu_row(gi.async_arm_cold CLASS engine FRAMES 900 COMMAND test_gi_async_arm_cold
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
         COLD "its subject is the arm's permutations compiling: they must be cold in the process (the fixture's shaderCacheOff)")
set_tests_properties(gi.async_arm_cold PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60 LABELS "engine")
# gi.async_arm_warm (SHADER-SYSTEM-1 7a, fix D) - the same law on the rig's shared warm cache: every compute record a hit,
# so the arm's codes are KNOWN and their pipelines must be requested on the background compiler, never built in a frame.
jah_gpu_row(gi.async_arm_warm CLASS engine FRAMES 900 COMMAND test_gi_async_arm_cold warm
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.async_arm_warm PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60 LABELS "engine")
# gi.async_same_picture (SHADER-SYSTEM-1 7a, R2 (c); re-derived at 7.1, BATCH 3) - A LATE COMPUTE PERMUTATION CHANGES WHEN AN
# ASYNCHRONOUS SCENE's PICTURE ARRIVES, NEVER WHICH: an asynchronous scene with the background compiler held slow (the test
# door shaders.serviceSlow) defers (it never joins), each frame that leaves work pending waits on the service (the
# published state, an event), and it SETTLES on the picture a synchronous one settles on, within a code; its picture
# before it is complete differs (the control). On the ray tier (NO-RAY-CUT-1 stage 0; test_gi_async_same_picture.cpp).
add_executable(test_gi_async_same_picture test_gi_async_same_picture.cpp)
set_target_properties(test_gi_async_same_picture PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_gi_async_same_picture PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_gi_async_same_picture PRIVATE JahshakaEngine)
add_dependencies(test_gi_async_same_picture JahshakaEngineMedia)
jah_gpu_row(gi.async_same_picture CLASS engine FRAMES 110 COMMAND test_gi_async_same_picture
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.async_same_picture PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60 LABELS "engine")
