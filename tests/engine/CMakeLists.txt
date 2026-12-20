# Engine abstraction tests — headless, framework-free, link JahshakaEngine ONLY.
#
# Runtime requirements (both documented in spikes/headless-vulkan/README.md):
#  * A reachable X server (DISPLAY=:0, XWayland or Xvfb) even though every test is
#    offscreen: Ogre's VulkanXcbSupport connects at PLUGIN LOAD and throws if it
#    cannot. Not fixable from our side.
#  * A Vulkan driver. For a no-GPU CI box the same tests pass under lavapipe
#    (~30 s per test):  VK_DRIVER_FILES=/usr/share/vulkan/icd.d/lvp_icd.json
#  * ...except test_engine_headless, which boots EngineConfig::headless (the NULL
#    RenderSystem) and therefore needs NEITHER: it runs with DISPLAY unset. What
#    it cannot do is render — the NULL RenderSystem cannot create the RTT depth
#    buffer and its readback ticket never sets TextureBox::data, which is why
#    headless engines refuse both kinds of View instead of pretending.
#
# The teardown defect this suite guards (a MeshPtr outliving Root) reproduced in
# only 3 of 9 plain runs, so a single green run proves little:
#     ctest --repeat until-fail:5 --output-on-failure
# JAHSHAKA_ASAN=ON adds a second, sanitised build of the suite (test_engine_asan)
# compiled straight from the backend sources, leaving the app's engine library alone.

# THE SUITE's BINARY (its rows: the `--part k/2` pair below, and the sanitised twin's pair under JAHSHAKA_ASAN).
function(jahshaka_engine_test target)
    add_executable(${target} test_engine.cpp ${ARGN})
    # Never Qt: the root sets CMAKE_AUTOMOC ON globally.
    set_target_properties(${target} PROPERTIES
        AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
        CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
        # Ogre's shared libraries live in the install prefix; nothing else puts it on the path.
        BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
        INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
    target_compile_definitions(${target} PRIVATE
        JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
        JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
    add_dependencies(${target} JahshakaEngineMedia)
endfunction()

option(JAHSHAKA_ASAN "Also build the engine tests with AddressSanitizer" OFF)   # (its sanitised twin: below)
jahshaka_engine_test(test_engine)
target_link_libraries(test_engine PRIVATE JahshakaEngine)
# THE SUITE's 96 CASES, TWO ROWS IN EVERY CONFIGURATION (TEST-COST-1 stage C): `--part k/2` runs the k-th contiguous half in
# the list's order (part 2 ends with teardown_is_clean), each half a fixture under its 10 s; every landing runs them. Their
# sanitised twins (test_engine.part1_asan/.part2_asan, below, label `long`) run the same halves at the stage close.
foreach(_part 1 2)
    jah_gpu_row(test_engine.part${_part} SHIP CLASS engine COMMAND test_engine --part ${_part}/2
             # The backend writes its log to the working directory.
             WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
    set_tests_properties(test_engine.part${_part} PROPERTIES TIMEOUT 60 LABELS "engine")
endforeach()

# Create/destroy/create in one process — needs the OgreVulkanDevice.cpp patch (OGRE_PLATFORM_DEPS.md).
add_executable(test_engine_recreate test_engine_recreate.cpp)
set_target_properties(test_engine_recreate PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF CXX_STANDARD 17
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_engine_recreate PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}" JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_engine_recreate PRIVATE JahshakaEngine)
add_dependencies(test_engine_recreate JahshakaEngineMedia)
# THE ENGINE's LIFECYCLE ROW IN FAST (the lead, TEST-STREAMLINE-1 4a): test_engine's cases run one engine per half
# (test_engine.part1/.part2); this one runs the engine's whole lifecycle end to end -
# create -> render -> destroy, three times in one process (the startup order and the teardown that mirrors it) - at 4.18 s.
jah_gpu_row(test_engine_recreate SHIP CLASS engine COMMAND test_engine_recreate WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
# meshbake.shadow_vao_alias (archived: archive/tests/meshbake) — THE SHADOW-VAO LIST OF A LOD CHAIN (ATOM P1's AT-A11;
# PHOTON-SCENE-SWITCH-1), as its own ctest name so gate-scope can select it: a
# 6-level mesh must hold one SHRUNK shadow VAO per level over one vertex buffer
# (never a mixed list — the caster pipeline takes the first VAO's layout), must
# destroy without the double free the pin used to throw, and
# `createMesh` must REFUSE a hand-built level that names a vertex the mesh has not.
# The same arm also runs inside test_engine_recreate's three cycles, because a
# destroy that used to throw belongs in the suite that destroys three engines.
set_tests_properties(test_engine_recreate PROPERTIES TIMEOUT 60 LABELS "engine")

# Decals (DECALS_SPEC.md): pixel-asserted projected textures, and the permanent
# home of the phase-0 spike's UV / -Y / pool findings.
add_executable(test_decals test_decals.cpp)
set_target_properties(test_decals PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_decals PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}" JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_decals PRIVATE JahshakaEngine)
add_dependencies(test_decals JahshakaEngineMedia)
jah_gpu_row(decals.engine CLASS engine COMMAND test_decals WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(decals.engine PROPERTIES TIMEOUT 60 LABELS "engine")

file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/frame_input_settle")

# engine.view_rebind_camera (OPEN_REDS 2.2, REDS-C3) — A REBOUND VIEW TAKES ITS HOST's CAMERA AGAIN: a bind makes the
# view a fresh camera at the defaults, and the host's record re-sends its unchanged camera; the drain's "changed since
# I last applied it" must not hold it back. The law: one frame after the rebind the record's camera shows the cube at
# the centre again (test_engine_view_rebind_camera.cpp). 9 frames after the boot.
add_executable(test_engine_view_rebind_camera test_engine_view_rebind_camera.cpp)
set_target_properties(test_engine_view_rebind_camera PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_engine_view_rebind_camera PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_engine_view_rebind_camera PRIVATE JahshakaEngine)
add_dependencies(test_engine_view_rebind_camera JahshakaEngineMedia)
jah_gpu_row(engine.view_rebind_camera CLASS engine FRAMES 9 COMMAND test_engine_view_rebind_camera
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.view_rebind_camera PROPERTIES TIMEOUT 60 LABELS "engine")

# frame.record_determinism — THE RECORD AND ITS SERIAL ARE DETERMINISTIC (ENGINE-UPGRADE-U3 stage 1, the one-thread
# arm; stage 4 adds the two-thread arm on the same script). The render loop's hand-over stamps one serial per frame that
# applied a record (F1: the merge stays — two submits are one hand-over) and an empty frame carries the last (F2); a
# document node moved by its record over 60 frames in TWO processes reads the identical serial sequence and the
# byte-identical picture. Laws in frames and bytes (the closed-form serial, the readback's bytes).
add_executable(test_engine_record_determinism test_engine_record_determinism.cpp)
set_target_properties(test_engine_record_determinism PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_engine_record_determinism PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_engine_record_determinism PRIVATE JahshakaEngine)
add_dependencies(test_engine_record_determinism JahshakaEngineMedia)
# Two engines in sequence (one per child process: Root is a singleton), never at once: the engine class's slots cover it.
jah_gpu_row(frame.record_determinism CLASS engine FRAMES 128 COMMAND test_engine_record_determinism
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/record_determinism")
file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/record_determinism")
set_tests_properties(frame.record_determinism PROPERTIES TIMEOUT 60 LABELS "engine")

# engine.message_order — ONE ORDER ACROSS STREAMS (ENGINE-UPGRADE-U3 decision 46 (1)): a scene message and an engine
# message of one record land in the order they were posted (the shadow resolution's last word). A law in values.
add_executable(test_engine_message_order test_engine_message_order.cpp)
set_target_properties(test_engine_message_order PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_engine_message_order PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_engine_message_order PRIVATE JahshakaEngine)
add_dependencies(test_engine_message_order JahshakaEngineMedia)
jah_gpu_row(engine.message_order CLASS engine FRAMES 7 COMMAND test_engine_message_order
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.message_order PROPERTIES TIMEOUT 60 LABELS "engine")
jah_tsan_render(frame.record_determinism engine.message_order)   # the render thread's TSan arm (U3 decision 47)

# engine.draw_order — THE PICTURE NEVER DEPENDS ON CREATION ORDER (GIZMO-ORDER-1): two coincident on-top parts drawn
# in a stated order (Scene::setNodeDrawOrder) give the same bytes in both creation orders and the higher order shows;
# a blended on-top part still draws after an ordered opaque one; the verb refuses by name. A law in exact codes; 16 frames.
add_executable(test_engine_draw_order test_engine_draw_order.cpp)
set_target_properties(test_engine_draw_order PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_engine_draw_order PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_engine_draw_order PRIVATE JahshakaEngine)
add_dependencies(test_engine_draw_order JahshakaEngineMedia)
jah_gpu_row(engine.draw_order CLASS engine FRAMES 16 COMMAND test_engine_draw_order
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.draw_order PROPERTIES TIMEOUT 60 LABELS "engine")

# frame.interpolation — THE OWNER'S MODE DRAWS BETWEEN THE GRID STATES (ENGINE-UPGRADE-U3 stage 5): a 60 Hz mover at
# a 90 Hz display period, three poses per two steps, x = (2/3) j a closed form; lockstep frames draw the newest
# state exactly. frame.interpolation_apply (archived: archive/tests/frame) (`--apply`, measure): 10,000 nodes' apply on the pool vs the frame's thread.
add_executable(test_engine_interpolation test_engine_interpolation.cpp)
set_target_properties(test_engine_interpolation PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_engine_interpolation PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_engine_interpolation PRIVATE JahshakaEngine)
add_dependencies(test_engine_interpolation JahshakaEngineMedia)
jah_gpu_row(frame.interpolation CLASS engine FRAMES 34 COMMAND test_engine_interpolation   # +14 the rewound-serial case (ONE-FRAME-1: 2 lockstep + 12 free, counted by reading)
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(frame.interpolation PROPERTIES TIMEOUT 60 LABELS "engine")

# frame.drag_latency — A RECORD IS ON SCREEN THE NEXT FRAME (ENGINE-UPGRADE-U3 stage 5): free-running, 120 records,
# each applied by the frame of the hand-over after its submit. A law in frames (hand-overs).
add_executable(test_engine_drag_latency test_engine_drag_latency.cpp)
set_target_properties(test_engine_drag_latency PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_engine_drag_latency PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_engine_drag_latency PRIVATE JahshakaEngine)
add_dependencies(test_engine_drag_latency JahshakaEngineMedia)
jah_gpu_row(frame.drag_latency CLASS engine FRAMES 400 COMMAND test_engine_drag_latency
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(frame.drag_latency PROPERTIES TIMEOUT 60 LABELS "engine")
# frame.streaming_picture — A FRAME WITH A HOLE IS PRESENTED, NEVER A HELD PLATE (BUGS-7 stage 2): a WINDOW view on the
# rig with the background compiler and no shader cache; an empty scene's plate, then a PBS cube (its placeholder) and an
# unlit cube (the hole: unlit has no placeholder) — each frame photographed from the X root: geometry within 3 frames,
# never the plate after. RED on the held frame (the plate stays until the hole's permutations land).
find_package(X11 REQUIRED)
add_executable(test_engine_streaming_picture test_engine_streaming_picture.cpp streaming_picture_x11.cpp)
set_target_properties(test_engine_streaming_picture PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_engine_streaming_picture PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_include_directories(test_engine_streaming_picture PRIVATE ${X11_INCLUDE_DIR})
target_link_libraries(test_engine_streaming_picture PRIVATE JahshakaEngine ${X11_LIBRARIES})
add_dependencies(test_engine_streaming_picture JahshakaEngineMedia)
jah_gpu_row(frame.streaming_picture CLASS engine FRAMES 60
         COLD "the hole IS a cold compile: the unlit cube's permutation must be building while frames are presented (the fixture's shaderCacheOff)"
         COMMAND test_engine_streaming_picture
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(frame.streaming_picture PROPERTIES TIMEOUT 60 LABELS "engine")
# sky.ibl_async_lands — AN ASYNCHRONOUS SCENE's SKY CHANGE GETS ITS REFLECTION (COLD-BOOT-1): an offscreen view in
# asynchronous mode on the Streaming pace, no shader cache (the convolution's permutations cold), an atmosphere sky. Laws
# in frames: the convolution deferred at least once; once the background compiler is empty the environment lands within
# 5 frames (lag + 2, derived in the source); no try after it. RED before the kept workspace (each try's clones cancelled
# their own requests: the startup gate's livelock, spikes/cold-boot-1/S4arm).
add_executable(test_engine_ibl_async_lands test_engine_ibl_async_lands.cpp)
set_target_properties(test_engine_ibl_async_lands PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_engine_ibl_async_lands PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_engine_ibl_async_lands PRIVATE JahshakaEngine)
add_dependencies(test_engine_ibl_async_lands JahshakaEngineMedia)
jah_gpu_row(sky.ibl_async_lands CLASS engine FRAMES 200
         COLD "the convolution's permutations must be cold in the process: the fixture's shaderCacheOff"
         COMMAND test_engine_ibl_async_lands
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(sky.ibl_async_lands PROPERTIES TIMEOUT 60 LABELS "engine")
# sky.atmosphere_deferred_layout (SHADER-SYSTEM-1 7.0; the train's validation red) - A VIEW DRAWN WHILE THE ATMOSPHERE's
# TABLES ARE DEFERRED IS VALID VULKAN AND SAMPLES A DEFINED PLACEHOLDER: no shader cache, an asynchronous offscreen view on
# the Streaming pace, the service held 20 ms a job, an atmosphere sky; under the validation layer (its presence proved in
# the binary, JAH_EXPECT_VALIDATION): the deferral met, the sky pixel (0,0,0) before the first build, the tables land, and
# no "Validation Error" in the run (test_engine_atmosphere_deferred_layout.cpp says the laws).
add_executable(test_engine_atmosphere_deferred_layout test_engine_atmosphere_deferred_layout.cpp)
set_target_properties(test_engine_atmosphere_deferred_layout PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_engine_atmosphere_deferred_layout PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_engine_atmosphere_deferred_layout PRIVATE JahshakaEngine)
add_dependencies(test_engine_atmosphere_deferred_layout JahshakaEngineMedia)
jah_gpu_row(sky.atmosphere_deferred_layout CLASS engine FRAMES 200
         COLD "the table jobs' permutations must be cold in the process: the fixture's shaderCacheOff"
         COMMAND test_engine_atmosphere_deferred_layout
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(sky.atmosphere_deferred_layout PROPERTIES TIMEOUT 60 LABELS "engine"
    ENVIRONMENT "VK_INSTANCE_LAYERS=VK_LAYER_KHRONOS_validation;JAH_EXPECT_VALIDATION=1"
    FAIL_REGULAR_EXPRESSION "Validation Error")
# engine.smaa_up_front (SHADER-SYSTEM-1 7a, the SMAA item) - NO SMAA PROGRAM IS COMPILED IN A FRAME: its own shader
# cache, emptied at every run (an app's first launch), an offscreen Live view compiling in the background with the chain allowed offscreen; SMAA asked at preset 2, then 0, after
# the chain settled: 0 shaders compiled off the background compiler in either phase (every preset compiled where the
# engine parses the materials). Prints the SMAA pipelines each phase built in its frames (test_engine_smaa_up_front.cpp).
add_executable(test_engine_smaa_up_front test_engine_smaa_up_front.cpp)
set_target_properties(test_engine_smaa_up_front PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_engine_smaa_up_front PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_engine_smaa_up_front PRIVATE JahshakaEngine)
add_dependencies(test_engine_smaa_up_front JahshakaEngineMedia)
jah_gpu_row(engine.smaa_up_front CLASS engine FRAMES 380
         COLD "its subject is the SMAA programs compiling: they must be cold in the process (the fixture's own cache, emptied at its start)"
         COMMAND test_engine_smaa_up_front
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.smaa_up_front PROPERTIES TIMEOUT 60 LABELS "engine")
# engine.smaa_preset_picture (SHADER-SYSTEM-1 7a, R1/R3) - AN SMAA PRESET CHANGE REACHES THE PICTURE: four fresh engines
# (0->3, 3->0, 2->0, off->3), each switched picture equal to the fresh picture of its preset, exact codes
# (test_engine_smaa_up_front.cpp `picture`).
jah_gpu_row(engine.smaa_preset_picture CLASS engine FRAMES 32
         COMMAND test_engine_smaa_up_front picture
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.smaa_preset_picture PROPERTIES TIMEOUT 60 LABELS "engine")
# THE SMOOTHED SMAA (AA-PROFILES-1 stage 3; test_engine_smaa_smooth.cpp says each law and its derivation): each row a
# smoothed view beside its plain arm (AaMethod::Smaa) in one process, exact display codes. engine.smaa_smooth_hold - a
# one-code input step's output step <= ceil(F_w / 16) + dIn + 1, and the hold equals plain SMAA within 194 frames;
# engine.smaa_smooth_motion - a moving eye takes plain SMAA on every frame; engine.smaa_smooth_pixel_gate - a pixel whose
# input moves past the dead-band takes plain SMAA in that frame, the rest keeps its history; engine.smaa_smooth_shot - a
# view born PictureHistory::SingleShot asking the smoothed SMAA draws plain SMAA; engine.smaa_smooth_mover - a mover
# sliding along its edge, camera still, stays within the dead-band of plain SMAA on every frame and after the stop (nine
# movers: the wholesale path; engine.smaa_smooth_mover_rect, one mover: the per-region path, filled then letterboxed);
# engine.smaa_smooth_edit - a material edit is a real change: plain SMAA in its frame; engine.smaa_smooth_lamp - so is a
# lamp write.
add_executable(test_engine_smaa_smooth test_engine_smaa_smooth.cpp)
set_target_properties(test_engine_smaa_smooth PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_engine_smaa_smooth PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_engine_smaa_smooth PRIVATE JahshakaEngine)
add_dependencies(test_engine_smaa_smooth JahshakaEngineMedia)
jah_gpu_row(engine.smaa_smooth_hold CLASS engine FRAMES 111
         COMMAND test_engine_smaa_smooth hold
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.smaa_smooth_hold PROPERTIES TIMEOUT 60 LABELS "engine")
jah_gpu_row(engine.smaa_smooth_motion CLASS engine FRAMES 14
         COMMAND test_engine_smaa_smooth motion
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.smaa_smooth_motion PROPERTIES TIMEOUT 60 LABELS "engine")
jah_gpu_row(engine.smaa_smooth_pixel_gate CLASS engine FRAMES 64
         COMMAND test_engine_smaa_smooth pixel_gate
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.smaa_smooth_pixel_gate PROPERTIES TIMEOUT 60 LABELS "engine")
jah_gpu_row(engine.smaa_smooth_shot CLASS engine FRAMES 38
         COMMAND test_engine_smaa_smooth shot
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.smaa_smooth_shot PROPERTIES TIMEOUT 60 LABELS "engine")
jah_gpu_row(engine.smaa_smooth_mover CLASS engine FRAMES 28
         COMMAND test_engine_smaa_smooth mover
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.smaa_smooth_mover PROPERTIES TIMEOUT 60 LABELS "engine")
jah_gpu_row(engine.smaa_smooth_mover_rect CLASS engine FRAMES 56
         COMMAND test_engine_smaa_smooth mover_rect
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.smaa_smooth_mover_rect PROPERTIES TIMEOUT 60 LABELS "engine")
jah_gpu_row(engine.smaa_smooth_edit CLASS engine FRAMES 11
         COMMAND test_engine_smaa_smooth edit
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.smaa_smooth_edit PROPERTIES TIMEOUT 60 LABELS "engine")
jah_gpu_row(engine.smaa_smooth_lamp CLASS engine FRAMES 37
         COMMAND test_engine_smaa_smooth lamp
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.smaa_smooth_lamp PROPERTIES TIMEOUT 60 LABELS "engine")
# engine.custom_piece_cached (SHADER-REDS, the in-frame compile class) - A GRAPH MATERIAL's PERMUTATIONS COME BACK FROM
# THE SHADER CACHE: two engines on the fixture's own cache (emptied at its start), a lit cube, then a custom piece set on
# its material; the second engine's frames compile 0 of the piece's permutations (the entries its load kept aside come
# back when the piece registers: fork Hlms::jahRestoreDeferredEntries), the first's compile them (the control)
# (test_engine_custom_piece_cached.cpp).
add_executable(test_engine_custom_piece_cached test_engine_custom_piece_cached.cpp)
set_target_properties(test_engine_custom_piece_cached PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_engine_custom_piece_cached PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_engine_custom_piece_cached PRIVATE JahshakaEngine)
add_dependencies(test_engine_custom_piece_cached JahshakaEngineMedia)
jah_gpu_row(engine.custom_piece_cached CLASS engine FRAMES 16
         COLD "its subject is a piece's permutations compiling once and coming back from the cache: the fixture's own cache, emptied at its start"
         COMMAND test_engine_custom_piece_cached
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.custom_piece_cached PROPERTIES TIMEOUT 60 LABELS "engine")
# engine.card_relight_asked (SHADER-REDS, the in-frame compile class) - THE CARDS' FIRST RELIGHT COMPILES NOTHING IN ITS
# FRAMES: one scene on the shared warm cache - phase A in the background with no card read (the
# sky in view: none relit), phase B blocking with the floor in view until the first relight; phase B compiled no card job
# in its frames (the relight's jobs and the card-to-card accumulation asked ahead: SurfaceCache::requestRelightJobs),
# phase A built them in the background (the control) (test_engine_card_relight_asked.cpp).
add_executable(test_engine_card_relight_asked test_engine_card_relight_asked.cpp)
set_target_properties(test_engine_card_relight_asked PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_engine_card_relight_asked PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_engine_card_relight_asked PRIVATE JahshakaEngine)
add_dependencies(test_engine_card_relight_asked JahshakaEngineMedia)
jah_gpu_row(engine.card_relight_asked CLASS engine FRAMES 9
         COMMAND test_engine_card_relight_asked
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.card_relight_asked PROPERTIES TIMEOUT 60 LABELS "engine")
# engine.compute_switch_cached / engine.compute_inframe_marked (SHADER-REDS (5) and (6), the in-frame compile class) - A
# COMPUTE JOB's KEY NEVER DEPENDS ON ITS SWITCHES' HISTORY: two engines on the fixture's own cache (emptied at its
# start), a floor, a block and a sun under the VCT cascades; engine 1 in the background (its cascades inject after the
# delta's 1), engine 2 blocking (no 1 first); engine 2 parsed no compute template in a frame, engine 1 built the
# injection (the control). A COMPUTE BUILD A FRAME WAITED ON IS MARKED: one blocking engine on its own empty cache; every compute
# pipeline built on the frame's thread is marked in-frame, at least one was (the control)
# (test_engine_compute_cached.cpp).
add_executable(test_engine_compute_cached test_engine_compute_cached.cpp)
set_target_properties(test_engine_compute_cached PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_engine_compute_cached PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_engine_compute_cached PRIVATE JahshakaEngine)
add_dependencies(test_engine_compute_cached JahshakaEngineMedia)
jah_gpu_row(engine.compute_switch_cached CLASS engine FRAMES 771
         COLD "its subject is a compute key recorded by one engine and met by the next: the fixture's own cache, emptied at its start"
         COMMAND test_engine_compute_cached switch
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.compute_switch_cached PROPERTIES TIMEOUT 60 LABELS "engine")
jah_gpu_row(engine.compute_inframe_marked CLASS engine FRAMES 24
         COLD "its subject is a compute build in a frame: the fixture's own cache, emptied at its start"
         COMMAND test_engine_compute_cached mark
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.compute_inframe_marked PROPERTIES TIMEOUT 60 LABELS "engine")
# sky.clones_share_pipelines (SHADER-SYSTEM-1 7a, R1) - A SECOND SCENE's SKY BUILDS NO LOW-LEVEL PIPELINE: the per-scene
# clones of the sky, sun disc and height fog materials share one pipeline (the low-level key is the content), with
# scene A's builds as the control (test_engine_sky_clones_share.cpp).
add_executable(test_engine_sky_clones_share test_engine_sky_clones_share.cpp)
set_target_properties(test_engine_sky_clones_share PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_engine_sky_clones_share PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_engine_sky_clones_share PRIVATE JahshakaEngine)
add_dependencies(test_engine_sky_clones_share JahshakaEngineMedia)
jah_gpu_row(sky.clones_share_pipelines CLASS engine FRAMES 8
         COMMAND test_engine_sky_clones_share
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(sky.clones_share_pipelines PROPERTIES TIMEOUT 60 LABELS "engine")
# sky.ibl_complete_joins (SHADER-SYSTEM-1 7a, R2 (b)) - A COMPLETE FRAME's CONVOLUTION BUILDS NO PIPELINE: an asynchronous
# scene requests its convolution clones' pipelines on the service as a set when they are made and, never joining (7.1's one
# async-shader rule), defers the dispatch until they land; a synchronous scene is the control (test_engine_ibl_complete_joins.cpp).
add_executable(test_engine_ibl_complete_joins test_engine_ibl_complete_joins.cpp)
set_target_properties(test_engine_ibl_complete_joins PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_engine_ibl_complete_joins PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_engine_ibl_complete_joins PRIVATE JahshakaEngine)
add_dependencies(test_engine_ibl_complete_joins JahshakaEngineMedia)
jah_gpu_row(sky.ibl_complete_joins CLASS engine FRAMES 4
         COMMAND test_engine_ibl_complete_joins
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(sky.ibl_complete_joins PROPERTIES TIMEOUT 60 LABELS "engine")
# engine.compute_key_live (SHADER-SYSTEM-1 7.7; folds engine.compute_parse_once and engine.ibl_pipeline_shared) - THE COMPUTE
# KEY ON WHAT THE COMPILER SEES: a sky's IBL mips parse their template once (records = programs), each mip dispatches its
# own group counts (read at the dispatch), and a second scene's convolution creates no driver pipeline and parses nothing;
# the controls read above zero (test_engine_compute_key_live.cpp). COLD: a cache's records would serve the parses it counts.
# 2 frames (each scene lands in its first; the wait is bounded at 3000).
add_executable(test_engine_compute_key_live test_engine_compute_key_live.cpp)
set_target_properties(test_engine_compute_key_live PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_engine_compute_key_live PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_engine_compute_key_live PRIVATE JahshakaEngine OgreNext)
add_dependencies(test_engine_compute_key_live JahshakaEngineMedia)
jah_gpu_row(engine.compute_key_live CLASS engine FRAMES 2
         COLD "the subject is the parse and the driver pipeline a cache's compute records and pipeline blob would serve"
         COMMAND test_engine_compute_key_live
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.compute_key_live PROPERTIES TIMEOUT 60 LABELS "engine")
# engine.compute_key_lightings (SHADER-REDS-2, OPEN_REDS 0.9 "compute templates RE-PARSED in the frame") - N LIGHTINGS OF
# ONE SIZE ON A SHARED JOB ARE ONE PARSE: a VCT scene on one cold engine, synchronous; its VCT records equal their
# programs; the control: the shared bounce ran in two lightings or more (test_engine_compute_key_live.cpp `lightings`).
# COLD: a cache's records would serve the parses it counts.
jah_gpu_row(engine.compute_key_lightings CLASS engine FRAMES 24
         COLD "the subject is the parse a cache's compute records would serve"
         COMMAND test_engine_compute_key_live lightings
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.compute_key_lightings PROPERTIES TIMEOUT 60 LABELS "engine")
# engine.compute_readset_order (SHADER-REDS-2, the lead's ruling 2026-12-03) - ONE PROGRAM's READ SET IS THE SAME WHATEVER
# THE BUILD ORDER: a VCT scene on one cold engine, then the bounce job given a property its template never reads while the
# keys are salted (its parse finds the program built); every VCT program's records carry one read set; CONTROL: that
# parse ran and found its program built (test_engine_compute_key_live.cpp `readset`). COLD: as compute_key_lightings.
jah_gpu_row(engine.compute_readset_order CLASS engine FRAMES 28
         COLD "the subject is the parse a cache's compute records would serve"
         COMMAND test_engine_compute_key_live readset
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.compute_readset_order PROPERTIES TIMEOUT 60 LABELS "engine")
# engine.compute_share_throw (SHADER-SYSTEM-1, batch 2's final read R3) - A COMPUTE CREATE THAT THROWS GIVES ITS SHARE
# CLAIM BACK: a compute program whose root layout needs 129 texture slots (the table holds 128) - createVulkanHandles
# refuses it inside the share's claim; the same create again, on a worker, returns (by the same refusal) within the main
# thread's frame bound instead of waiting on a build nobody runs (test_engine_compute_share_throw.cpp).
add_executable(test_engine_compute_share_throw test_engine_compute_share_throw.cpp)
set_target_properties(test_engine_compute_share_throw PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_engine_compute_share_throw PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_engine_compute_share_throw PRIVATE JahshakaEngine OgreNext)
add_dependencies(test_engine_compute_share_throw JahshakaEngineMedia)
jah_gpu_row(engine.compute_share_throw CLASS engine FRAMES 2
         COMMAND test_engine_compute_share_throw
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.compute_share_throw PROPERTIES TIMEOUT 60 LABELS "engine")
# engine.build_sets_live (SHADER-SYSTEM-1 7.4a) - THE SETS' COUNTS AS PUBLISHED, LIVE: an asynchronous scene's three new
# materials, then every ray build launched and held a few frames: nothing falls, the Materials total fixed at its close,
# the remaining never 0 while work is in flight (the case met: the control), the Ray tracing batch joined at the
# kAheadPipelines sum (test_engine_build_sets_live.cpp). COLD: a cache's recipes would serve the materials it counts.
# 651 frames on a primed driver cache (its prime pays the ray pipelines' cold compiles once).
add_executable(test_engine_build_sets_live test_engine_build_sets_live.cpp)
set_target_properties(test_engine_build_sets_live PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_engine_build_sets_live PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_engine_build_sets_live PRIVATE JahshakaEngine OgreNext)
add_dependencies(test_engine_build_sets_live JahshakaEngineMedia)
jah_gpu_row(engine.build_sets_live CLASS engine FRAMES 651
         COLD "the subject is the materials' permutations a cache's recipes would serve"
         COMMAND test_engine_build_sets_live
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.build_sets_live PROPERTIES TIMEOUT 60 LABELS "engine")
# engine.placeholders_door (SHADER-SYSTEM-1 7.0, the landing's red gi.card_build_late.pso) - THE PLACEHOLDERS-ONLY TEST DOOR
# REACHES THE COMPILER FROM ANY CALL ORDER: set before any view, the compiler holds it after a view and a frame; off after
# the setter(false); the control, set with the view existing (test_engine_placeholders_door.cpp). 4 frames.
add_executable(test_engine_placeholders_door test_engine_placeholders_door.cpp)
set_target_properties(test_engine_placeholders_door PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_engine_placeholders_door PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_engine_placeholders_door PRIVATE JahshakaEngine)
add_dependencies(test_engine_placeholders_door JahshakaEngineMedia)
jah_gpu_row(engine.placeholders_door CLASS engine FRAMES 4
         COMMAND test_engine_placeholders_door
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.placeholders_door PROPERTIES TIMEOUT 60 LABELS "engine")
# engine.error_door — THE HOST'S ERROR DOOR NEVER TOUCHES THE FRAME'S SINK (ENGINE-UPGRADE-U3 decisions 44 + 49): the D1
# proof as an engine fixture (the app rows cannot boot under TSan); free-running, 300 refused messages, the host's door
# read every frame — and in the TSan arm, zero reports.
add_executable(test_engine_error_door test_engine_error_door.cpp)
set_target_properties(test_engine_error_door PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_engine_error_door PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_engine_error_door PRIVATE JahshakaEngine)
add_dependencies(test_engine_error_door JahshakaEngineMedia)
jah_gpu_row(engine.error_door CLASS engine FRAMES 620 COMMAND test_engine_error_door
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.error_door PROPERTIES TIMEOUT 60 LABELS "engine")
# frame.monitor_pop — THE MONITOR'S RECORDS ARE POPPED, NEVER REQUESTED (FRAME-MONITOR-DOOR-1): the hand-back door as an
# engine fixture (the form the TSan arm runs; perf.capture_free_tick (archived: archive/tests/perf) is the owner's path and cannot boot under TSan):
# free-running, a capture on, the host popping after every frame while the render thread pushes; then lockstep. Laws in
# counts and frames: every recorded record popped once, in frame order, the stop's tail in one pop, nothing dropped; the
# capture's snapshot through one request in both modes; and (stage 4) a shader-cache save posted while frames draw free —
# its copy made on the render thread, the writer serializing beside the frames (its own cold cache, the TSan subject).
add_executable(test_engine_monitor_pop test_engine_monitor_pop.cpp)
set_target_properties(test_engine_monitor_pop PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_engine_monitor_pop PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_engine_monitor_pop PRIVATE JahshakaEngine)
add_dependencies(test_engine_monitor_pop JahshakaEngineMedia)
jah_gpu_row(frame.monitor_pop CLASS engine FRAMES 280
         COLD "the save arm needs shaders this session compiled: its own cache dir, wiped every run (a warm cache saves nothing)"
         COMMAND test_engine_monitor_pop
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(frame.monitor_pop PROPERTIES TIMEOUT 60 LABELS "engine")
jah_tsan_render(engine.error_door frame.monitor_pop)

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

jah_tsan_render(frame.drag_latency frame.interpolation)   # the free-running fixtures: the host reads published() against a publishing render thread (decision 54)

# THE GPU SCENE'S TABLES (lane GPU-SCENE-1; ENGINE V2's V2-2 pulled forward into
# phase A of the Atom and Photon builds). Its own binary because it reads the
# device table back — which flushes the render system's recorded commands — and
# because it drives a table GROW, so it wants a scene it can make big without
# slowing every other arm in test_engine.

# THE ASYNC COMPUTE QUEUE ON THE FORK (ENGINE-UPGRADE-ASYNC stage 1): the fork's Component
# VulkanAsyncComputeQueue — the family it took, an empty bracket per frame on the second queue
# (timeline semaphores G and C), the three arms' one picture, the compute queue's command
# buffers bounded by its slots; the fallback with no compute queue requested; the bracket under
# the Khronos validation layer with synchronization validation on, zero messages. Its own
# binary because it reaches the render system's device (links the Vulkan RS, like
# engine.descriptor_pools (archived: archive/tests/engine)) and because the two other rows set the process environment.
find_package(Vulkan QUIET)

# engine.gpu_walk_parity (archived: archive/tests/engine) — THE NAMED WALK'S GUARD (ENGINE-UPGRADE-2B stage 2): with the arm
# gpuscene.walkParity, every slot is checked against the table after every frame's compose; every
# writer kind of a slot's transform or flags word leaves 0 misses. See the source.
add_executable(test_engine_gpu_walk_parity test_engine_gpu_walk_parity.cpp)
set_target_properties(test_engine_gpu_walk_parity PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_engine_gpu_walk_parity PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_engine_gpu_walk_parity PRIVATE JahshakaEngine)
add_dependencies(test_engine_gpu_walk_parity JahshakaEngineMedia)
# engine.gpuscene_identity — THE PARALLEL COMPOSE IS THE SERIAL ONE, BYTE FOR BYTE (ENGINE-UPGRADE-U4 stage 4): 8 workers,
# 1,024 moving cubes, the compose's digest (every composed slot's index, row and tail in replay order) compared between
# the compose inside the compare's task and the serial arm (gpuscene.serialCompose), ABBA. Also a clang TSan row.
# RAY-FEED-OBSERVER-1: the ray tier live on the view, the ray feed's traced set folded into the digest (a re-level, an
# alpha slot, a rigged slot and a mesh swap in the scene); its lane halves owe the ordered body for <= 10 % of the movers.
jah_gpu_row(engine.gpuscene_identity CLASS engine COMMAND test_engine_gpu_walk_parity --compose-identity
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.gpuscene_identity PROPERTIES TIMEOUT 60 LABELS "engine"
    JAHSHAKA_TEST_FRAMES 18)   # 1 + 6 warm + 10 + 1
jah_tsan_render(engine.gpuscene_identity)

if(JAHSHAKA_ASAN)   # (the option: declared above test_engine)
    # A private, sanitised copy of the backend: the app's JahshakaEngine stays clean. OUT OF THE DEFAULT BUILD (ENGINE-HEADERS-1
    # stage 0: 53 of the 376 objects an edit of Types.h recompiled): built through the `*_asan` executables' on-demand targets.
    add_library(JahshakaEngineAsan STATIC EXCLUDE_FROM_ALL ${JAHSHAKA_ENGINE_SOURCES})   # (the script host: its own archive)
    target_include_directories(JahshakaEngineAsan
        PUBLIC ${CMAKE_SOURCE_DIR}/irisgl/engine/include
        PRIVATE ${CMAKE_SOURCE_DIR}/irisgl/engine/src ${JAHSHAKA_ENGINE_BUILD_ID_DIR})
    # IrisCore as the real library links it (NOQT-CORE-1): the caches' file I/O and core/threadbudget.h's include root.
    target_link_libraries(JahshakaEngineAsan PRIVATE OgreNext ${X11_LIBRARIES} PUBLIC IrisCore)   # (qjs is the script host's: JahshakaScript); IrisCore PUBLIC: Ids.h's node ids are IrisCore's (NOQT-DOCUMENT-1 stage 6)
    target_link_libraries(JahshakaEngineAsan PRIVATE libzstd_static)   # the shader cache's stored layers, as the real library
    # Same shader-cache fingerprint terms as the real library (irisgl/engine/
    # CMakeLists.txt) — OgreShaderCache.cpp will not compile without them. The
    # engine BUILD ID now arrives as a generated header on the include path
    # (LIGHTING_FIX fix 10), so this copy depends on the same custom target
    # rather than baking a second, configure-time value.
    add_dependencies(JahshakaEngineAsan JahshakaEngineBuildId)
    # ...and the generated headers are its objects' inputs, as the real library's (TOOLING-2 stage 3).
    jahshaka_engine_generated_deps(JahshakaEngineAsan)
    # The ray-query tier is NEW code, so the sanitised twin must carry it too
    # (PHOTON_SPEC §7 R1's gate: test_engine and test_engine_asan both green).
    jahshaka_engine_ray_query(JahshakaEngineAsan)
    # ...and the VR session TU, for the same reason (VR_SPEC §6's gate:
    # test_engine and test_engine_asan both green with the new TU compiled in).
    jahshaka_engine_vr(JahshakaEngineAsan)
    target_compile_definitions(JahshakaEngineAsan PRIVATE
        JAHSHAKA_OGRE_FORK_COMMIT="${JAHSHAKA_OGRE_FORK_COMMIT}")
    set_target_properties(JahshakaEngineAsan PROPERTIES AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
    target_compile_options(JahshakaEngineAsan PRIVATE -fsanitize=address -fno-omit-frame-pointer)
    target_link_options(JahshakaEngineAsan PUBLIC -fsanitize=address)

    jahshaka_engine_test(test_engine_asan)
    target_link_libraries(test_engine_asan PRIVATE JahshakaEngineAsan)
    jah_on_demand(test_engine_asan)   # out of the default build: built by the rows that run it (tests/CMakeLists.txt)
    # TWO ROWS, HALF THE CASES EACH (TEST-CUT-1; CLAUDE.md Testing: every row at most 60 s). THE LAW is test_engine's own
    # 96 cases, every one under AddressSanitizer — a use-after-free or an overflow in the backend is a red — and it needs
    # every case once, not one process: each case builds what it reads on the shared engine and tears it down, which is
    # what makes test_engine's single-case filter work. The halves are the plain pair's (test_engine.part1/.part2, above);
    # the FRAMES each half's (counted once per part by spikes/testing-speed-b3/framecount: 490 + 2,416).
    # `long` (TEST-COST-1 stage C): the stage-close full job runs the twins; every landing runs the plain pair.
    foreach(_part 1 2)
        jah_gpu_row(test_engine.part${_part}_asan CLASS engine COMMAND test_engine_asan --part ${_part}/2
                 WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
    # LeakSanitizer is OFF: the only leaks it finds (6 allocations, ~4 KB) are inside
    # libdbus-1, reached from the Vulkan loader's Mesa device-select layer — not ours.
    # Use-after-free / overflow detection is the point here and stays on.
        # TIMEOUT 60 (URGENT #48: was 120) = the floor (6 x the solo runs 9.3 / 18.1 s are under it; TEST-CUT-1 stage 3, 2026-10-20)
        set_tests_properties(test_engine.part${_part}_asan PROPERTIES
            ENVIRONMENT "${JAH_ASAN_ENGINE_OPTIONS}" TIMEOUT 60 LABELS "engine;long")
    endforeach()
    target_compile_options(test_engine_asan PRIVATE -fsanitize=address -fno-omit-frame-pointer)
    target_link_options(test_engine_asan PRIVATE -fsanitize=address)

    # jahengine_asan (SCRIPT-IN-ENGINE-1 2f) - THE SCRIPTED ENGINE UNDER AddressSanitizer: jahengine's own main.cpp over
    # the script host's ASan twin (JahshakaScriptAsan: the host's archive, JAHSHAKA_ENGINE_SCRIPT_SOURCES, sanitised too -
    # a use-after-free in a command or the registry is a red, not only one in the engine) over JahshakaEngineAsan, and the
    # MCP adapter's twin (jahengine links it). Built ON DEMAND (out of the default build) by the rows that run it -
    # atom.component_asan (tests/atom: component.js on jahengine_asan, label `long`).
    add_library(JahshakaScriptAsan STATIC EXCLUDE_FROM_ALL ${JAHSHAKA_ENGINE_SCRIPT_SOURCES})
    target_include_directories(JahshakaScriptAsan PRIVATE ${CMAKE_SOURCE_DIR}/irisgl/engine/src)
    # its value IS the core's (Script.h names iris::Value, core/value.h: NOQT-CORE-1 stage 3), as the plain JahshakaScript
    # links it (irisgl/engine/CMakeLists.txt): IrisCore PUBLIC, the real library, as JahshakaEngineAsan links it above
    target_link_libraries(JahshakaScriptAsan PUBLIC JahshakaEngineAsan IrisCore PRIVATE qjs)
    set_target_properties(JahshakaScriptAsan PROPERTIES AUTOMOC OFF AUTOUIC OFF AUTORCC OFF CXX_STANDARD 17
                                                        CXX_STANDARD_REQUIRED ON)
    target_compile_options(JahshakaScriptAsan PRIVATE -fsanitize=address -fno-omit-frame-pointer)
    get_target_property(_mcp_sources JahshakaEngineMcp SOURCES)   # (absolute: irisgl/engine/CMakeLists.txt names them so)
    add_library(JahshakaEngineMcpAsan STATIC EXCLUDE_FROM_ALL ${_mcp_sources})
    target_include_directories(JahshakaEngineMcpAsan PUBLIC ${CMAKE_SOURCE_DIR}/irisgl/engine/mcp/include)
    target_link_libraries(JahshakaEngineMcpAsan PUBLIC JahshakaScriptAsan)
    set_target_properties(JahshakaEngineMcpAsan PROPERTIES AUTOMOC OFF AUTOUIC OFF AUTORCC OFF CXX_STANDARD 17
                                                           CXX_STANDARD_REQUIRED ON)
    target_compile_options(JahshakaEngineMcpAsan PRIVATE -fsanitize=address -fno-omit-frame-pointer)
    add_executable(jahengine_asan ${CMAKE_SOURCE_DIR}/irisgl/engine/jahengine/main.cpp)
    set_target_properties(jahengine_asan PROPERTIES AUTOMOC OFF AUTOUIC OFF AUTORCC OFF CXX_STANDARD 17
        CXX_STANDARD_REQUIRED ON RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
        BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "$ORIGIN")
    # jahengine's own two (irisgl/engine/CMakeLists.txt), ON ITS SOURCE in this directory: a target-wide path define is
    # moved onto the target's sources under tests/ and dropped elsewhere (tests/CMakeLists.txt, jah_scope_path_defines)
    set_property(SOURCE ${CMAKE_SOURCE_DIR}/irisgl/engine/jahengine/main.cpp APPEND PROPERTY COMPILE_DEFINITIONS
                 JAHENGINE_OGRE_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}" JAHENGINE_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
    target_link_libraries(jahengine_asan PRIVATE JahshakaScriptAsan JahshakaEngineMcpAsan)
    add_dependencies(jahengine_asan JahshakaEngineMedia)
    target_compile_options(jahengine_asan PRIVATE -fsanitize=address -fno-omit-frame-pointer)
    target_link_options(jahengine_asan PRIVATE -fsanitize=address)
    jah_on_demand(jahengine_asan)   # out of the default build: built by the rows that run it (tests/CMakeLists.txt)
endif()

# engine.chain_reflect_sources / engine.reflect_chain_shape — THE REFLECTION CHAIN's RULES as pure functions (PHOTON-7-9A;
# irisgl/engine/src/ReflectChainRules.h, test_chain_reflect.cpp says the laws): the hybrid's screen sources (mono and the
# SSR row on; a stereo chain none - VR's one explicit difference), the raster march, the screen trace's source and the
# composed picture over every combination; and the stereo shape a recording must find (a mismatch is refused and
# counted, never a silent frame). The header only: no device, no Ogre - CPU code rows, one per law.
add_executable(test_chain_reflect test_chain_reflect.cpp)
set_target_properties(test_chain_reflect PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
target_include_directories(test_chain_reflect PRIVATE ${CMAKE_SOURCE_DIR}/irisgl/engine/src)
add_test(NAME engine.chain_reflect_sources COMMAND test_chain_reflect sources)
add_test(NAME engine.reflect_chain_shape COMMAND test_chain_reflect shape)
set_tests_properties(engine.chain_reflect_sources engine.reflect_chain_shape PROPERTIES TIMEOUT 60 LABELS "engine")
jah_no_display(engine.chain_reflect_sources)
jah_no_display(engine.reflect_chain_shape)

# engine.ray_predicate — THE ONE RAY PREDICATE as a pure function (NO-RAY-CUT-1 stages 2 and 5; irisgl/engine/src/
# RayPredicate.h, test_ray_predicate.cpp says the law): the device's answer alone, every fact the ray tier needs - a
# device holding them all traces; the headless NULL engine does not and is never refused; a rendering device failing
# one is REFUSED with the start-up sentence naming that fact (one case per fact), and the test door denies the fact it
# names alone. The header only: no device, no Ogre - a CPU code row.
add_executable(test_ray_predicate test_ray_predicate.cpp)
set_target_properties(test_ray_predicate PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
target_include_directories(test_ray_predicate PRIVATE ${CMAKE_SOURCE_DIR}/irisgl/engine/src)
add_test(NAME engine.ray_predicate COMMAND test_ray_predicate)
set_tests_properties(engine.ray_predicate PROPERTIES TIMEOUT 60 LABELS "engine")
jah_no_display(engine.ray_predicate)
# engine.ray_refusal — A RENDERING DEVICE THAT FAILS A FACT THE RAY TIER NEEDS IS REFUSED ON EVERY PATH THAT MAKES IT
# (NO-RAY-CUT-1 stages 3 and 5; test_engine_ray_refusal.cpp says the laws): createView, createOffscreenView, the POSTED
# createOffscreenView (hostRecords: the app's path), createScene before a view and vrConnect (by vrProbe) each refuse
# with the sentence naming the fact under the fault injection JAHSHAKA_RAY_DENY=<fact> (set by the fixture itself; the
# storage formats, and the compute subgroup operations the tier's open used to refuse); the control, a forked child
# without the deny, makes the view, the offscreen view, the scene and the posted view. A window on the rig's display
# (frame.streaming_picture's Xlib unit). The posted arms draw one frame each (the drain that adopts or refuses).
add_executable(test_engine_ray_refusal test_engine_ray_refusal.cpp streaming_picture_x11.cpp)
set_target_properties(test_engine_ray_refusal PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_engine_ray_refusal PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_include_directories(test_engine_ray_refusal PRIVATE ${CMAKE_SOURCE_DIR}/irisgl/engine/src ${X11_INCLUDE_DIR})
target_link_libraries(test_engine_ray_refusal PRIVATE JahshakaEngine ${X11_LIBRARIES})
add_dependencies(test_engine_ray_refusal JahshakaEngineMedia)
jah_gpu_row(engine.ray_refusal CLASS engine FRAMES 0 COMMAND test_engine_ray_refusal
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.ray_refusal PROPERTIES TIMEOUT 60 LABELS "engine")
# engine.ray_tier_latch — A FAILED RAY-TIER OPEN IS PUBLISHED ONCE AND LATCHED (NO-RAY-CUT-1 stage 5, the lead's ruling 2;
# test_engine_ray_tier_latch.cpp says the laws): under the test door's tier name (JAHSHAKA_RAY_DENY=tier-open, set by the
# fixture itself) the tier's open is attempted ONCE over 8 frames (RayQueryStatus::tierOpens), its error published, the
# device still answering ray query; the control, the same frames without the deny, opens the tier once. An offscreen view.
add_executable(test_engine_ray_tier_latch test_engine_ray_tier_latch.cpp)
set_target_properties(test_engine_ray_tier_latch PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_engine_ray_tier_latch PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_include_directories(test_engine_ray_tier_latch PRIVATE ${CMAKE_SOURCE_DIR}/irisgl/engine/src)
target_link_libraries(test_engine_ray_tier_latch PRIVATE JahshakaEngine)
add_dependencies(test_engine_ray_tier_latch JahshakaEngineMedia)
jah_gpu_row(engine.ray_tier_latch CLASS engine FRAMES 16 COMMAND test_engine_ray_tier_latch
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.ray_tier_latch PROPERTIES TIMEOUT 60 LABELS "engine")
# engine.device_vram — THE DEVICE's MEMORY (USAGE-STATS-1 stage 2, C3; test_engine_device_vram.cpp says the laws): an
# offscreen view's device reports its device-local heaps' sum above 0; the control, a forked NULL-render-system engine,
# reports 0. No frame is drawn.
add_executable(test_engine_device_vram test_engine_device_vram.cpp)
set_target_properties(test_engine_device_vram PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_engine_device_vram PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_include_directories(test_engine_device_vram PRIVATE ${CMAKE_SOURCE_DIR}/irisgl/engine/src)
target_link_libraries(test_engine_device_vram PRIVATE JahshakaEngine)
add_dependencies(test_engine_device_vram JahshakaEngineMedia)
jah_gpu_row(engine.device_vram CLASS engine FRAMES 0 COMMAND test_engine_device_vram
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.device_vram PROPERTIES TIMEOUT 60 LABELS "engine")
# engine.bindless_nonuniform (PHOTON-S1 a; test_engine_bindless_nonuniform.cpp says the laws) - A NON-UNIFORM INDEX INTO
# ONE UNSIZED, PARTIALLY BOUND, VARIABLE-COUNT BINDING OF TEXTURE ARRAYS READS THE ARRAY IT NAMES: the device reports and
# enabled the four descriptor-indexing bits, and every lane of Engine::bindlessLaw's job returns its array's exact code;
# under the validation layer (its presence proved in the binary) with no "Validation Error" and no "Validation Warning" in
# the run (a variable-count set allocated without its count is a warning: the binding at 0, not its bound). Two frames.
add_executable(test_engine_bindless_nonuniform test_engine_bindless_nonuniform.cpp)
set_target_properties(test_engine_bindless_nonuniform PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_engine_bindless_nonuniform PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_engine_bindless_nonuniform PRIVATE JahshakaEngine)
add_dependencies(test_engine_bindless_nonuniform JahshakaEngineMedia)
jah_gpu_row(engine.bindless_nonuniform CLASS engine FRAMES 2 COMMAND test_engine_bindless_nonuniform
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.bindless_nonuniform PROPERTIES TIMEOUT 60 LABELS "engine"
    ENVIRONMENT "VK_INSTANCE_LAYERS=VK_LAYER_KHRONOS_validation;JAH_EXPECT_VALIDATION=1"
    FAIL_REGULAR_EXPRESSION "Validation Error;Validation Warning")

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

# gi.removal_restart — A LIGHTING WRITE THE GATHER's HITS READ RESTARTS ITS SETTLE (GATHER-TRUTH-1 stages 9a, 9a2; the
# laws in test_gi_removal_restart.cpp): at rest, removeLight -> the next frame's gather.sinceRestart is 0; a late
# roughness map on a carded material -> a restart by the frame after its landing; control: setLight.
add_executable(test_gi_removal_restart test_gi_removal_restart.cpp)
set_target_properties(test_gi_removal_restart PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_gi_removal_restart PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_gi_removal_restart PRIVATE JahshakaEngine)
add_dependencies(test_gi_removal_restart JahshakaEngineMedia)
jah_gpu_row(gi.removal_restart CLASS engine FRAMES 130 COMMAND test_gi_removal_restart
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(gi.removal_restart PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60 LABELS "engine")

# engine.route_declarations.forget / .exit — THE ROUTE DECLARATIONS' LIFETIME (PHOTON-7-9A, the reader's audit of R7;
# test_route_declarations.cpp says the laws): a destroyed view's pending declarations are dropped (no read after free),
# each a FAIL by name; one still pending at the process's end exits 1 by name. The helper header only, no engine created:
# CPU code rows, one per law.
add_executable(test_route_declarations test_route_declarations.cpp)
set_target_properties(test_route_declarations PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
target_include_directories(test_route_declarations PRIVATE ${CMAKE_SOURCE_DIR}/irisgl/engine/include)
target_link_libraries(test_route_declarations PRIVATE IrisCore)   # Ids.h's node ids are IrisCore's (core/ids.h: NOQT-DOCUMENT-1 stage 6)
add_test(NAME engine.route_declarations.forget COMMAND test_route_declarations forget)
add_test(NAME engine.route_declarations.exit COMMAND test_route_declarations exit)
set_tests_properties(engine.route_declarations.forget engine.route_declarations.exit PROPERTIES TIMEOUT 60 LABELS "engine")
jah_no_display(engine.route_declarations.forget)
jah_no_display(engine.route_declarations.exit)

# FRAMES — THE FRAMES EACH ROW RENDERS (TESTING-SPEED-B3; SPECS/TESTING_SPEED_SPEC.md §2 A8): the test property
# JAHSHAKA_TEST_FRAMES, measured 2026-10-12 at the lane's tip by spikes/testing-speed-b3/framecount (an LD_PRELOAD meter of
# Ogre::Root::_fireFrameEnded, summed over the row's processes); 0 = a row that renders nothing.
foreach(_row_frames
        "decals.engine=60"
        "test_engine.part1=490"         # TEST-CUT-1: the first half (test_engine --part 1/2, the meter, 2026-10-20)
        "test_engine.part2=2441"        # (test_engine --part 2/2: the heavy-frame and the monitor cases are here; +4: a
                                        # never-bound presented view's case, SHADER-SYSTEM-1 7.2)
        "test_engine.part1_asan=490"    # (each sanitised half: its plain half's)
        "test_engine.part2_asan=2441"
        "test_engine_recreate=48"
        )
    string(REPLACE "=" ";" _rf "${_row_frames}")
    list(GET _rf 0 _r)
    list(GET _rf 1 _n)
    if(TEST ${_r})
        set_tests_properties(${_r} PROPERTIES JAHSHAKA_TEST_FRAMES ${_n})
    endif()
endforeach()

# engine.moving_sample — THE MOVING SAMPLE INDEX's ONE RULE as a pure function (TEST-STREAMLINE-1 3c, URGENT #157;
# test_moving_sample.cpp says the law): a scene bind and a size change restart a view's moving index, a camera cut and a
# held frame keep it, N frames on scene A then a bind to B index exactly as a fresh view on B. The header only: no device,
# no Ogre - a CPU code row.
add_executable(test_moving_sample test_moving_sample.cpp)
set_target_properties(test_moving_sample PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
target_include_directories(test_moving_sample PRIVATE ${CMAKE_SOURCE_DIR}/irisgl/engine/src)
add_test(NAME engine.moving_sample COMMAND test_moving_sample)
set_tests_properties(engine.moving_sample PROPERTIES TIMEOUT 60 LABELS "engine")
jah_no_display(engine.moving_sample)

# script.host — THE ENGINE'S SCRIPT HOST, ITS LAWS ON THE CPU (SCRIPT-IN-ENGINE-1 stage 1; test_script_host.cpp says
# them): the value's kinds, the documented commands, the strict call (an unknown name, a surplus argument, an undeclared
# member, a missing required argument, a non-integral integer FAIL by name), fail against refuse. No card, no display:
# a code row - the engine commands' laws on ONE headless (NULL) engine's real scenes and nodes (2b; the
# engine.exit_only_teardown pattern: the harness's config, its exit-only teardown).
add_executable(test_script_host test_script_host.cpp)
set_target_properties(test_script_host PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_link_libraries(test_script_host PRIVATE JahshakaScript)
# the route declaration's judgement (irisgl/engine/src/script/RouteDeclaration.h: pure, engine-private) proved on the CPU
target_include_directories(test_script_host PRIVATE ${CMAKE_SOURCE_DIR}/irisgl/engine/src ${CMAKE_SOURCE_DIR}/tests/support)
target_compile_definitions(test_script_host PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}" JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
add_dependencies(test_script_host JahshakaEngineMedia)
add_test(NAME script.host COMMAND test_script_host WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(script.host PROPERTIES TIMEOUT 60 LABELS "engine")
jah_no_display(script.host)

# script.commands — THE ENGINE COMMANDS' FAMILY CASES, ON THE CPU (SCRIPT-IN-ENGINE-1 stage 2; test_script_commands.cpp says
# its generic laws, script_commands.h the fixture): every family registered for real (validate empty, every command tagged
# and documented, >= 31), a test door refused at run time, then ONE CASES FILE A FAMILY (each its builder's own: the batch
# never meets in one test file) on a host with no engine and one on ONE headless (NULL) engine. No card, no display.
add_executable(test_script_commands test_script_commands.cpp script_record_shapes.cpp
    commands_cases_scene.cpp commands_cases_node.cpp commands_cases_light.cpp commands_cases_material.cpp
    commands_cases_effects.cpp commands_cases_view.cpp commands_cases_picture.cpp commands_cases_gi.cpp
    commands_cases_gi_read.cpp commands_cases_engine.cpp commands_cases_atom.cpp commands_cases_status.cpp)
set_target_properties(test_script_commands PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_link_libraries(test_script_commands PRIVATE JahshakaScript)
target_include_directories(test_script_commands PRIVATE ${CMAKE_SOURCE_DIR}/irisgl/engine/src ${CMAKE_SOURCE_DIR}/tests/support)
target_compile_definitions(test_script_commands PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}" JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
add_dependencies(test_script_commands JahshakaEngineMedia)
add_test(NAME script.commands COMMAND test_script_commands WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(script.commands PROPERTIES TIMEOUT 60 LABELS "engine")
jah_no_display(script.commands)

# engine.setters_refuse / engine.setters_refuse.posted — THE ENGINE's SETTERS REFUSE BY NAME
# (SCRIPT-IN-ENGINE-1 2e e1; OPEN_REDS:44; test_setters_refuse.cpp says the laws). C++ on purpose (the script host shields
# scripts; only C++ reaches the engine's own path - the mirror's). ONE headless (NULL) engine a row, no card, no display:
# the ten node setters, the VR node lists, a missing IES profile and colour ramp in lockstep; the ten POSTED
# (EngineConfig::hostRecords) published as refusals.
add_executable(test_setters_refuse test_setters_refuse.cpp)
set_target_properties(test_setters_refuse PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_link_libraries(test_setters_refuse PRIVATE JahshakaEngine)
target_include_directories(test_setters_refuse PRIVATE ${CMAKE_SOURCE_DIR})   # irisgl/mirror/scenecommands.h: the app's route
target_compile_definitions(test_setters_refuse PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}" JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
add_dependencies(test_setters_refuse JahshakaEngineMedia)
add_test(NAME engine.setters_refuse COMMAND test_setters_refuse setters WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
add_test(NAME engine.setters_refuse.posted COMMAND test_setters_refuse posted WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.setters_refuse engine.setters_refuse.posted PROPERTIES
    TIMEOUT 60 LABELS "engine")
jah_no_display(engine.setters_refuse)
jah_no_display(engine.setters_refuse.posted)

# script.view_ownership (SCRIPT-IN-ENGINE-1 2b b2) - THE OWNERSHIP LAW's views half (a view needs a device): a view a
# script's command made is destroyed at its host's end; a view the host's owner handed in survives it and is not the
# script's to destroy. The read: a view's name is unique among live views. No frame drawn.
add_executable(test_script_view_ownership test_script_view_ownership.cpp)
set_target_properties(test_script_view_ownership PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_include_directories(test_script_view_ownership PRIVATE ${CMAKE_SOURCE_DIR}/tests/support)
target_compile_definitions(test_script_view_ownership PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}" JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_script_view_ownership PRIVATE JahshakaScript)
add_dependencies(test_script_view_ownership JahshakaEngineMedia)
jah_gpu_row(script.view_ownership CLASS engine FRAMES 0 COMMAND test_script_view_ownership
            WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(script.view_ownership PROPERTIES TIMEOUT 60 LABELS "engine")

# script.batch_equals_single (SCRIPT-IN-ENGINE-1 2a a4) — ONE engine.node.setTransforms CALL PUTS N NODES WHERE N
# engine.node.setTransform CALLS PUT THEM: twin scenes of 64 cubes (+ one set back to the identity, every part left out),
# placed each way, their pictures byte-equal; the control: the cubes are drawn. A script run by jahengine. 32 frames.
jah_gpu_row(script.batch_equals_single CLASS engine FRAMES 32
         COMMAND jahengine --script "${CMAKE_CURRENT_SOURCE_DIR}/script_batch_equals_single.js" --name script.batch_equals_single
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(script.batch_equals_single PROPERTIES TIMEOUT 60 LABELS "engine")

# script.radiance_picture (SCRIPT-IN-ENGINE-1 stage 2 B1; RULED 6 and 10) — THE RADIANCE PICTURE READS THE SCENE's
# LINEAR RADIANCE: a rough dielectric patch under a uniform ambient reads albedo x ambient x (1 - Es) / pi (the coupled
# lobe's environment albedo, MATERIAL-ENERGY-1 stage 3b) within the half float's rounding (one of the two halves that
# bracket it), the patch above zero (the control), frame 16 equal to frame 60 (the settle's bound). A script run by
# jahengine (readPixels' content "radiance", engine.radiance.mean). 60 frames.
jah_gpu_row(script.radiance_picture CLASS engine FRAMES 60
         COMMAND jahengine --script "${CMAKE_CURRENT_SOURCE_DIR}/script_radiance_picture.js" --name script.radiance_picture
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(script.radiance_picture PROPERTIES TIMEOUT 60 LABELS "engine")

# upscale.target_sizes (UPSCALER-U1, the brief's law (1)) — THE INTERNAL RESOLUTION's SIZES, EXACT: at render scale 0.5
# and 0.8 the 3D frame and every internal target are ceil(display x scale x its own factor) and every display target the
# display's, read from the engine's published sizes; each scale a chain rebuild; at 1 every target the display's (the
# control). The script's head says the law. A script run by jahengine; three scales of 3 frames = 9 frames.
jah_gpu_row(upscale.target_sizes CLASS engine FRAMES 9
         COMMAND jahengine --script "${CMAKE_CURRENT_SOURCE_DIR}/script_upscale_target_sizes.js" --name upscale.target_sizes
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(upscale.target_sizes PROPERTIES TIMEOUT 60 LABELS "engine")

# upscale.constant (UPSCALER-U1 c, the design's L1 and its ADDENDUM) — THE UPSCALE KEEPS A CONSTANT FIELD: three uniform HDR
# fields (3.5, 60000 and 65504 at their brightest) at render scale 0.5 and 0.8 read, on every display pixel
# (engine.radiance.range), EXACTLY the same field at scale 1 (a partition of unity, the stores rounded, the sharpen's hull
# [x, x]; the script's head derives the bar). Three fields x three scales of 3 frames = 27 frames.
jah_gpu_row(upscale.constant CLASS engine FRAMES 27
         COMMAND jahengine --script "${CMAKE_CURRENT_SOURCE_DIR}/script_upscale_constant.js" --name upscale.constant
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(upscale.constant PROPERTIES TIMEOUT 60 LABELS "engine")

# upscale.range (UPSCALER-U1 c, the design's L2) — THE UPSCALE's OUTPUT IS FINITE AND NEVER NEGATIVE, read on every display
# pixel of a step from black to a bright HDR slab at render scale 0.5 (the sharpen's hardest case). 3 frames.
jah_gpu_row(upscale.range CLASS engine FRAMES 3
         COMMAND jahengine --script "${CMAKE_CURRENT_SOURCE_DIR}/script_upscale_range.js" --name upscale.range
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(upscale.range PROPERTIES TIMEOUT 60 LABELS "engine")

# upscale.sharpen_hull (UPSCALER-U1 d, DESIGN-upscaler.md's ADDENDUM: the sharpen's law) — THE UPSCALE ADDS NO LIGHT AT AN
# EDGE: an emissive slab E on a background B (two colours, both HDR) at render scale 0.5 and 0.8 reads, on every display
# pixel and channel, inside [B, E] exactly (the sharpen clamped to its five taps' linear hull; the script's head derives
# it). Three scales of 3 frames = 9 frames.
jah_gpu_row(upscale.sharpen_hull CLASS engine FRAMES 9
         COMMAND jahengine --script "${CMAKE_CURRENT_SOURCE_DIR}/script_upscale_sharpen_hull.js" --name upscale.sharpen_hull
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(upscale.sharpen_hull PROPERTIES TIMEOUT 60 LABELS "engine")

# upscale.bounded (UPSCALER-U1 d, the design's L3) — THE UPSAMPLE MAKES NO NEW EXTREME: at render scale 0.5 and 0.8, with
# the sharpen's lobe 0 (the measuring arm upscale.sharpen), every display pixel lies, channel by channel, within the
# least and greatest of its four nearest texels of the 3D frame (re-drawn by a second view of the internal size), EXACTLY
# (engine.radiance.outsideHull: 0; the script's head derives it). Two scales of 3 frames = 6 frames.
jah_gpu_row(upscale.bounded CLASS engine FRAMES 6
         COMMAND jahengine --script "${CMAKE_CURRENT_SOURCE_DIR}/script_upscale_bounded.js" --name upscale.bounded
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(upscale.bounded PROPERTIES TIMEOUT 60 LABELS "engine")

# upscale.edge (UPSCALER-U1 d, the design's L4) — THE UPSAMPLE KEEPS AN EDGE SHARP: a straight edge at 30 degrees
# upsampled from render scale 0.5, the sharpen's lobe 0, keeps its 10-90 % width across the edge under the design's
# inferred bar (no blur) and its crossings' RMS about the fitted line under a derived bar, the two-row along-edge segment's
# average over placings (no jaggies); the script's head
# says both bars and the measure. The upsample, then the shipped kernel: 3 frames each = 6 frames.
jah_gpu_row(upscale.edge CLASS engine FRAMES 6
         COMMAND jahengine --script "${CMAKE_CURRENT_SOURCE_DIR}/script_upscale_edge.js" --name upscale.edge
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(upscale.edge PROPERTIES TIMEOUT 60 LABELS "engine")

# upscale.mip_bias (UPSCALER-U1 e) — THE SPATIAL UPSCALER SHARPENS NO TEXTURE LOOKUP (its mip bias 0): a plane facing the
# camera, its emissive map a texture whose every mip level is one flat grey (30 x (the level + 1): the sampled value IS the
# level of detail), reads at render scale 0.5 and 0.8 the level of detail it reads at 1 plus log2(1/s), within a derived
# bar, through Atom's decode and through PBS (the test door engine.atom.setDraw; the script's head derives the bar). The
# fixture is made by fixtures/make_mip_levels.py.
# Two paths of three scales, each settled in two reads two frames apart: 24 frames.
configure_file(fixtures/upscale_mip_levels.dds ${CMAKE_CURRENT_BINARY_DIR}/upscale_mip_levels.dds COPYONLY)
jah_gpu_row(upscale.mip_bias CLASS engine FRAMES 24
         COMMAND jahengine --script "${CMAKE_CURRENT_SOURCE_DIR}/script_upscale_mip_bias.js" --test-doors --name upscale.mip_bias
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(upscale.mip_bias PROPERTIES TIMEOUT 60 LABELS "engine")

# script.trace_rays_mask (SCRIPT-IN-ENGINE-1 2f, the train's card: P4's red, the lead's ruling) — engine.gi.traceRays's
# INSTANCE MASK IS ITS BITS: a ray down onto a floor 5 m below hits at 5 m with mask 31 (within a millimetre), and misses
# with mask 0 (the control). A script run by jahengine. 4 frames.
jah_gpu_row(script.trace_rays_mask CLASS engine FRAMES 4
         COMMAND jahengine --script "${CMAKE_CURRENT_SOURCE_DIR}/script_trace_rays_mask.js" --name script.trace_rays_mask
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(script.trace_rays_mask PROPERTIES TIMEOUT 60 LABELS "engine")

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

# engine.shader_classes (SHADER-SYSTEM-1 7.E) — THE COUNTS BY CLASS, LIVE: an asynchronous view, two materials and the GI's
# compute permutations requested on the slow service; THE SETTLE waits on the published state (rounds of engine.shaders.wait
# and one frame until a frame asks nothing new, bounded by the sky's chain depth: 7.1's asynchronous frame never joins) -
# per class resolved == requests at rest (no ahead request, no move), the control frame graphics >= 2 and frame compute
# >= 1. A script run by jahengine. 9 frames at most (3 + 6 rounds).
jah_gpu_row(engine.shader_classes CLASS engine FRAMES 9
         COLD "the subject is the compiler's REQUESTS: a permutation a warm cache holds is never requested (jahengine with no cache dir)"
         COMMAND jahengine --script "${CMAKE_CURRENT_SOURCE_DIR}/script_shader_classes.js" --test-doors --name engine.shader_classes
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.shader_classes PROPERTIES TIMEOUT 60 LABELS "engine")

# (script.json - the codec's laws - moved with the codec into the core library: tests/core's core.json, NOQT-CORE-1 stage 3)

# mcp.schema — THE SIGNATURE AS A SCHEMA, ON THE CPU (MCP-ON-HOST-1 stage 1; test_mcp_schema.cpp says the laws): every
# Param form to its expected text, every registered command (no engine) to a structurally valid schema with no unmapped
# field, the three real signatures byte for byte, an unmappable field a named fault. No device: a code row.
add_executable(test_mcp_schema test_mcp_schema.cpp)
set_target_properties(test_mcp_schema PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_link_libraries(test_mcp_schema PRIVATE JahshakaEngineMcp)
target_include_directories(test_mcp_schema PRIVATE ${CMAKE_SOURCE_DIR})   # "irisgl/core/json.h" (source.engine_headers H5)
add_test(NAME mcp.schema COMMAND test_mcp_schema)
set_tests_properties(mcp.schema PROPERTIES TIMEOUT 60 LABELS "engine")
jah_no_display(mcp.schema)

# mcp.session — THE MCP SESSION ON THE CPU (MCP-ON-HOST-1 stage 2; test_mcp_session.cpp says the laws): the protocol
# (revision 2026-07-28), the five tools, the lazy engine host, cancel and progress - the transport-free Session over
# synthetic hosts. No device: a code row.
add_executable(test_mcp_session test_mcp_session.cpp)
set_target_properties(test_mcp_session PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_link_libraries(test_mcp_session PRIVATE JahshakaEngineMcp JahshakaEngine)
target_include_directories(test_mcp_session PRIVATE ${CMAKE_SOURCE_DIR})   # "irisgl/core/json.h" (source.engine_headers H5)
add_test(NAME mcp.session COMMAND test_mcp_session)
set_tests_properties(mcp.session PROPERTIES TIMEOUT 60 LABELS "engine")
jah_no_display(mcp.session)

# engine.png_pixels — THE PNG IS THE HELD PICTURE, PIXEL FOR PIXEL (MCP-ON-HOST-1 stage 3, the lead's ruling on its reader's
# G1; test_png_pixels.cpp says the laws): on the headless (NULL) engine encodePng's PNG is DECODED by the row's own decoder
# (the system zlib's inflate, the five filters undone), never by the codec that encoded: an asymmetric 4 x 4 (colour type 6)
# and its all-opaque twin (type 2) equal their held RGBA, a downscaled picture equals boxDownscale's output. No card, no
# display: a code row. zlib links THIS test target only (nothing of the product links it).
find_package(ZLIB REQUIRED)
add_executable(test_png_pixels test_png_pixels.cpp)
set_target_properties(test_png_pixels PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_link_libraries(test_png_pixels PRIVATE JahshakaEngine ZLIB::ZLIB)
target_include_directories(test_png_pixels PRIVATE ${CMAKE_SOURCE_DIR}/tests/support)
target_compile_definitions(test_png_pixels PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}" JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
add_dependencies(test_png_pixels JahshakaEngineMedia)
add_test(NAME engine.png_pixels COMMAND test_png_pixels WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.png_pixels PROPERTIES TIMEOUT 60 LABELS "engine")
jah_no_display(engine.png_pixels)

# mcp.engine_session (MCP-ON-HOST-1 stage 3) — AN OUTSIDE CLIENT SEES THE ENGINE's PICTURE OVER MCP, EXACTLY:
# `jahengine --mcp` with DISPLAY removed builds rtreflect.odd_size's scene by named calls (without its test arm and its
# route declaration), draws 89 frames and reads the 90th; the picture tool's PNG decodes (the driver's own decoder: colour
# types 2 and 6) to engine.picture.bytes exactly, and `jahengine --script` running the same calls hashes the same picture;
# the server exits 0 at stdin's end. It prints the PNG's bytes and the alpha's min / max. mcp_engine_session.py says the
# laws (its decoder's self-test first). Two boots of 90 frames.
# COLD (its warm state is its OWN, primed by the warm-up's cold-on: frame.monitor_pop's declaration, copied): the row's law
# boots WITHOUT A DISPLAY, and on this card and driver the device's pipelineCacheUUID differs without one
# (spikes/g1-train/TRAP-pipeline-uuid.md), so the shared engine cache - written by displayed boots - is refused ("Pipeline
# cache outdated, not loaded") and every ray pipeline went to the driver's compiler: TIMEOUT 60.1 s twice on G1-TRAIN's
# check, nothing stored. The cold-on boot (scripts/warm-app-cache.sh, tests/support/warm_cold_rows.sh) runs THIS command
# once, UNCAPPED, the driver's per-executable disk cache ON: the same driver, so the same displayless children; its end is
# the driver's own (the script door, run first, joins every ray build by engine.shaders.wait - a build whose consumer the
# 90 frames never call is joined by nothing else: the cards' gather, RELIGHT-A's prime ABANDONED, spikes/relight-a/prime/),
# and it stores jahengine's pipelines in the box's driver cache, which this capped run then reads. No shared engine cache.
jah_gpu_row(mcp.engine_session CLASS engine FRAMES 180
         COLD "its law boots without a display: the shared cache is a displayed boot's (another pipelineCacheUUID), so its pipelines are primed displayless by the cold-on boot into the driver's cache"
         COMMAND ${Python3_EXECUTABLE} -I "${CMAKE_CURRENT_SOURCE_DIR}/mcp_engine_session.py" $<TARGET_FILE:jahengine>
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(mcp.engine_session PROPERTIES TIMEOUT 60 LABELS "engine")
jah_builds(jahengine ROWS mcp.engine_session)

# engine.hit_list_law — THE REFLECTION REST's RECORD ALLOWANCE as a pure function (URGENT #157; test_hit_list_law.cpp says
# the law): a function of the view's target (its hit list's creation capacity) and the rest's batching count, never of
# how large the list once grew; a list smaller than its creation size caps it. The header only: a CPU code row.
# The allowance reads min(the list as built, the creation capacity) (HitListLaw.h, this row), so the PICTURE never
# depends on the list's rows; the list's SIZE across a re-attach (detachScene's reset, setScene's rebuild when the
# definition's rows differ) is engine.hit_list_reattach's (HISTORY-1 stage 2).
# engine.compute_record — THE COMPUTE LAYER's RECORD AND ITS TWO KEYS (COLD-BOOT-1 stage 3; test_compute_record.cpp says
# why): the round trip through compute.bin's bytes, the input key moving with exactly the content a parse reads (its
# negative control: the old permutation key's fields merge two jobs differing only in a C++ piece), the pairing law (a
# record whose source does not hash to its program key is rejected), the program key. CPU only: no card, no engine.
add_executable(test_compute_record test_compute_record.cpp)
set_target_properties(test_compute_record PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
target_include_directories(test_compute_record PRIVATE ${CMAKE_SOURCE_DIR}/irisgl/engine/src)
target_link_libraries(test_compute_record PRIVATE JahshakaEngine)
add_test(NAME engine.compute_record COMMAND test_compute_record)
set_tests_properties(engine.compute_record PROPERTIES TIMEOUT 60 LABELS "engine")
jah_no_display(engine.compute_record)

# engine.compute_layer_prune — THE COMPUTE LAYER's STALE PRUNE RUNS WHERE THE COMPUTE MEDIA IS FOUND (SHADER-SYSTEM-1
# stage 3F, the start preflight's F1; test_compute_layer_prune.cpp says why): the engine's order - the cache's load, then
# the compute media's folders, then the prewarm - keeps a record whose files are staged unchanged and prunes the one whose
# file changed (red before: a prune at load found no file and dropped every record). A NULL Root and a real ShaderCache
# on a scratch directory: no card, no display.
add_executable(test_compute_layer_prune test_compute_layer_prune.cpp)
set_target_properties(test_compute_layer_prune PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
set_source_files_properties(test_compute_layer_prune.cpp PROPERTIES COMPILE_DEFINITIONS QT_NO_KEYWORDS)
target_include_directories(test_compute_layer_prune PRIVATE
    "${CMAKE_SOURCE_DIR}/irisgl/engine/src" "${JAHSHAKA_ENGINE_BUILD_ID_DIR}")
target_compile_definitions(test_compute_layer_prune PRIVATE JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}")
target_link_libraries(test_compute_layer_prune PRIVATE JahshakaEngine OgreNext)
add_test(NAME engine.compute_layer_prune COMMAND test_compute_layer_prune
    WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.compute_layer_prune PROPERTIES TIMEOUT 60 LABELS "engine")
jah_no_display(engine.compute_layer_prune)

# engine.compute_store_chain — THE COMPUTE LAYER END TO END ON THE CPU (SHADER-SYSTEM-1 stage 3F (c);
# test_compute_store_chain.cpp says why): the engine's adapter between the fork's HlmsCompute records and a real
# ShaderCache, three NULL launches in the engine's order - a built permutation's record is saved, the next launch loads it
# (stale 0, rejected 0: the fork's keys are the ones irisgl re-derives) and dispatches with NO parse; an edited template
# prunes it and parses (the negative control). No card, no display.
add_executable(test_compute_store_chain test_compute_store_chain.cpp)
set_target_properties(test_compute_store_chain PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
set_source_files_properties(test_compute_store_chain.cpp PROPERTIES COMPILE_DEFINITIONS QT_NO_KEYWORDS)
target_include_directories(test_compute_store_chain PRIVATE
    "${CMAKE_SOURCE_DIR}/irisgl/engine/src" "${JAHSHAKA_ENGINE_BUILD_ID_DIR}")
target_compile_definitions(test_compute_store_chain PRIVATE JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}")
target_link_libraries(test_compute_store_chain PRIVATE JahshakaEngine OgreNext libzstd_static)   # (zstd: shadercache_layer.h)
add_test(NAME engine.compute_store_chain COMMAND test_compute_store_chain
    WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.compute_store_chain PROPERTIES TIMEOUT 60 LABELS "engine")
jah_no_display(engine.compute_store_chain)

# engine.ray_builder_slots — THE RAY PIPELINE BUILDERS' SLOTS (COLD-BOOT-1 stage 4; RayBuilderSlots.h): the width bounds
# the builders at once; the reflection pair's second builder is taken only if a slot is free NOW (a tier one wide builds
# the pair serially - no width deadlocks); a width below one is one. CPU only: no card, no engine.
add_executable(test_ray_builder_slots test_ray_builder_slots.cpp)
set_target_properties(test_ray_builder_slots PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
target_include_directories(test_ray_builder_slots PRIVATE ${CMAKE_SOURCE_DIR}/irisgl/engine/src)
find_package(Threads REQUIRED)
target_link_libraries(test_ray_builder_slots PRIVATE Threads::Threads)
add_test(NAME engine.ray_builder_slots COMMAND test_ray_builder_slots)
set_tests_properties(engine.ray_builder_slots PROPERTIES TIMEOUT 60 LABELS "engine")
jah_no_display(engine.ray_builder_slots)

# engine.ray_ahead_door — THE RAY CONSUMER's DOOR (SHADER-SYSTEM-1 stage 7, call 3; RayAheadDoor.h): a build still running
# in a scene on the background compiler is never joined, at any pace; a synchronous scene joins it on purpose; a finished
# build is joined at once. CPU only: no card, no engine.
add_executable(test_ray_ahead_door test_ray_ahead_door.cpp)
set_target_properties(test_ray_ahead_door PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
target_include_directories(test_ray_ahead_door PRIVATE ${CMAKE_SOURCE_DIR}/irisgl/engine/src)
add_test(NAME engine.ray_ahead_door COMMAND test_ray_ahead_door)
set_tests_properties(engine.ray_ahead_door PROPERTIES TIMEOUT 60 LABELS "engine")
jah_no_display(engine.ray_ahead_door)

# engine.build_sets — THE SETS' BATCHES (SHADER-SYSTEM-1 stage 7.4a; BuildSets.h): the notice's "n of m" a set - a
# batch's intake closes after two quiet publishes and fixes its total, a later request opens the next, landings fill the
# batches oldest first, nothing falls, and the remaining never reads 0 while work is in flight. CPU only.
add_executable(test_build_sets test_build_sets.cpp ${CMAKE_SOURCE_DIR}/irisgl/engine/src/BuildProgress.cpp)
set_target_properties(test_build_sets PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
target_include_directories(test_build_sets PRIVATE ${CMAKE_SOURCE_DIR}/irisgl/engine/src
                                                   ${CMAKE_SOURCE_DIR}/irisgl/engine/include)
add_test(NAME engine.build_sets COMMAND test_build_sets)
set_tests_properties(engine.build_sets PROPERTIES TIMEOUT 60 LABELS "engine")
jah_no_display(engine.build_sets)
# engine.reference_tables — THE REFERENCE's TABLES (PHOTON-REBUILD S0 a2; irisgl engine/src/ReferenceTables.h): a PbrParams
# ladder round-trips field by field into its row as the datablock holds it, the textures, the slots and the lights' rows
# as HlmsPbs packs them, and every refusal by its name with a control that refuses nothing (test_reference_tables.cpp says
# the laws). CPU only (the tables' one source file compiled in: pure, std and the engine's neutral types).
add_executable(test_reference_tables test_reference_tables.cpp ${CMAKE_SOURCE_DIR}/irisgl/engine/src/ReferenceTables.cpp)
set_target_properties(test_reference_tables PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
target_include_directories(test_reference_tables PRIVATE ${CMAKE_SOURCE_DIR}/irisgl/engine/src
                                                        ${CMAKE_SOURCE_DIR}/irisgl/engine/include ${CMAKE_SOURCE_DIR}/irisgl)
add_test(NAME engine.reference_tables COMMAND test_reference_tables)
set_tests_properties(engine.reference_tables PROPERTIES TIMEOUT 60 LABELS "engine")
jah_no_display(engine.reference_tables)
# engine.reference_stream_keys — THE REFERENCE's RANDOM STREAMS (PHOTON-REBUILD S0 a4 (1); irisgl engine/src/rayquery/
# include/jah_ref_random.glsl, compiled here as C++): over the keys of a 1080p stereo take, no two paths share a stream
# (a counted check: 0), with a3's state as the control that counts above 0. CPU only.
add_executable(test_reference_stream_keys test_reference_stream_keys.cpp)
set_target_properties(test_reference_stream_keys PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
target_include_directories(test_reference_stream_keys PRIVATE ${CMAKE_SOURCE_DIR}/irisgl/engine/src)
add_test(NAME engine.reference_stream_keys COMMAND test_reference_stream_keys)
set_tests_properties(engine.reference_stream_keys PROPERTIES TIMEOUT 60 LABELS "engine")
jah_no_display(engine.reference_stream_keys)
# engine.reference_<proof> — THE REFERENCE AGAINST CLOSED FORMS (PHOTON-REBUILD S0 a3; Scene::reference, rq_reference.comp):
# the furnace (energy conserved: E / (1 - rho)), one point lamp on a Lambert plane (the inverse-square cosine law), a
# mirror of a known emitter (3 F(mu) inside its image, ~0 outside), the SE honest across seeds and falling as 1 / n, the
# pixels independent (a picture-wide error within its pixels' SEs combined, S0 a4), the
# camera vertex's cull, a one-sided surface's back at a later vertex, the sky (a sealed box accepted under a drawn sky,
# a constant sky read, an open plane under a drawn sky refused), the sized lamps (S0 a4 (2): a sphere's and a
# rectangle's NEE, BRDF hits and their balance-heuristic MIS agreeing within the heuristic's variance bound; an area
# light's radiance and its one face), the material's maps (S0 a4 (3): a checker through the uv transform, a normal map in
# the raster's tangent frame, a cut-out on the camera's ray and the shadow ray), the atmosphere read (S0 a4 (4): a plane's
# light equal to the sky the camera rays see, integrated by the cosine; the sun disc; clouds refused). One mode a row;
# test_engine_reference.cpp derives each.
add_executable(test_engine_reference test_engine_reference.cpp)
set_target_properties(test_engine_reference PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_engine_reference PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_engine_reference PRIVATE JahshakaEngine)
add_dependencies(test_engine_reference JahshakaEngineMedia)
jah_gpu_row(engine.reference_furnace CLASS engine FRAMES 3 COMMAND test_engine_reference furnace
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.reference_furnace PROPERTIES TIMEOUT 60 LABELS "engine")
jah_gpu_row(engine.reference_seeds CLASS engine FRAMES 3 COMMAND test_engine_reference seeds
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.reference_seeds PROPERTIES TIMEOUT 60 LABELS "engine")
jah_gpu_row(engine.reference_streams CLASS engine FRAMES 3 COMMAND test_engine_reference streams
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.reference_streams PROPERTIES TIMEOUT 60 LABELS "engine")
jah_gpu_row(engine.reference_lamp_plane CLASS engine FRAMES 3 COMMAND test_engine_reference lamp_plane
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.reference_lamp_plane PROPERTIES TIMEOUT 60 LABELS "engine")
jah_gpu_row(engine.reference_lamp_small CLASS engine FRAMES 3 COMMAND test_engine_reference lamp_small
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.reference_lamp_small PROPERTIES TIMEOUT 60 LABELS "engine")
jah_gpu_row(engine.reference_mirror CLASS engine FRAMES 3 COMMAND test_engine_reference mirror
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.reference_mirror PROPERTIES TIMEOUT 60 LABELS "engine")
jah_gpu_row(engine.reference_cull CLASS engine FRAMES 7 COMMAND test_engine_reference cull
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.reference_cull PROPERTIES TIMEOUT 60 LABELS "engine")
jah_gpu_row(engine.reference_back_face CLASS engine FRAMES 5 COMMAND test_engine_reference back_face
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.reference_back_face PROPERTIES TIMEOUT 60 LABELS "engine")
jah_gpu_row(engine.reference_sky CLASS engine FRAMES 19 COMMAND test_engine_reference sky
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.reference_sky PROPERTIES TIMEOUT 60 LABELS "engine")
jah_gpu_row(engine.reference_lamp_mis CLASS engine FRAMES 8 COMMAND test_engine_reference lamp_mis
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.reference_lamp_mis PROPERTIES TIMEOUT 60 LABELS "engine")
jah_gpu_row(engine.reference_rect_mis CLASS engine FRAMES 6 COMMAND test_engine_reference rect_mis
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.reference_rect_mis PROPERTIES TIMEOUT 60 LABELS "engine")
jah_gpu_row(engine.reference_rect_plane CLASS engine FRAMES 7 COMMAND test_engine_reference rect_plane
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.reference_rect_plane PROPERTIES TIMEOUT 60 LABELS "engine")
jah_gpu_row(engine.reference_texture CLASS engine FRAMES 3 COMMAND test_engine_reference texture
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.reference_texture PROPERTIES TIMEOUT 60 LABELS "engine")
jah_gpu_row(engine.reference_normal_map CLASS engine FRAMES 3 COMMAND test_engine_reference normal_map
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.reference_normal_map PROPERTIES TIMEOUT 60 LABELS "engine")
jah_gpu_row(engine.reference_cutout CLASS engine FRAMES 3 COMMAND test_engine_reference cutout
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.reference_cutout PROPERTIES TIMEOUT 60 LABELS "engine")
# engine.build_progress_rule — THE NOTICE's ROWS (SHADER-SYSTEM-1 stage 7.4b-1; Shaders.h buildProgressRows, the one rule
# app.buildProgress, the dialog, the toast and jahlab call): hidden at zero work, the never-zero law over a batch whose total
# is 0 while its job is queued, a set with nothing open shown done one more answer then omitted. CPU only (the rule's one
# source file compiled in: pure, std only).
add_executable(test_build_progress_rule test_build_progress_rule.cpp ${CMAKE_SOURCE_DIR}/irisgl/engine/src/BuildProgress.cpp)
set_target_properties(test_build_progress_rule PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
target_include_directories(test_build_progress_rule PRIVATE ${CMAKE_SOURCE_DIR}/irisgl/engine/include)
add_test(NAME engine.build_progress_rule COMMAND test_build_progress_rule)
set_tests_properties(engine.build_progress_rule PROPERTIES TIMEOUT 60 LABELS "engine")
jah_no_display(engine.build_progress_rule)
# engine.compile_reasons — THE COMPILE REPORT's CLASSIFIERS (SHADER-SYSTEM-1 stage 8): the fork's raw facts of a compile to
# its outcome (shared, deferred, failed, miss, hit, unknown: a pipeline without the driver's account is never a miss),
# a miss's reason (new, cold, dropped) and its layer. CPU code row.
add_executable(test_compile_reasons test_compile_reasons.cpp ${CMAKE_SOURCE_DIR}/irisgl/engine/src/CompileReasons.cpp)
set_target_properties(test_compile_reasons PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
target_include_directories(test_compile_reasons PRIVATE ${CMAKE_SOURCE_DIR}/irisgl/engine/include)
add_test(NAME engine.compile_reasons COMMAND test_compile_reasons)
set_tests_properties(engine.compile_reasons PROPERTIES TIMEOUT 60 LABELS "engine")
jah_no_display(engine.compile_reasons)
# engine.creation_feedback — THE COMPILE REPORT TAKES A PIPELINE's MS FROM THE DRIVER (SHADER-SYSTEM-1 stage 8;
# creation_feedback.py says the laws): two jahengine boots (a Pbs floor, no GI: no ray gather) on a shader cache
# and a driver cache of the row's own, made empty: boot 1's misses' driver ms equal the fork's own bracket within 5 %, its
# layer entries 0 bytes; boot 2's pipelines hits, every layer read with bytes and ms.
jah_gpu_row(engine.creation_feedback CLASS engine FRAMES 16   # 2 boots x 8 drawn
         COLD "the cache is the subject - two boots on caches of its own, the first on empty ones compiles everything"
         COMMAND ${Python3_EXECUTABLE} -I "${CMAKE_CURRENT_SOURCE_DIR}/creation_feedback.py" $<TARGET_FILE:jahengine>
                 "${CMAKE_CURRENT_SOURCE_DIR}/script_creation_feedback.js"
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.creation_feedback PROPERTIES TIMEOUT 60 LABELS "engine")
jah_builds(jahengine ROWS engine.creation_feedback)
# engine.compiler_class_counts — THE COUNTS BY CLASS's MOVE PATHS (SHADER-SYSTEM-1 7.E, 7.5; the fork's HlmsAsyncCompiler): an
# ahead job promoted and one waited for, a REPLAY job boosted, each re-tagged FRAME and counted; requests - moves = submits,
# the resolves by class; the take order (the other REPLAY job last) and the replay's budget.
# A bare Root (its log) and the test's own compiler, one service thread held by a blocker. CPU code row.
add_executable(test_compiler_class_counts test_compiler_class_counts.cpp)
set_target_properties(test_compiler_class_counts PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_link_libraries(test_compiler_class_counts PRIVATE OgreNext)
add_test(NAME engine.compiler_class_counts COMMAND test_compiler_class_counts WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.compiler_class_counts PROPERTIES TIMEOUT 60 LABELS "engine")
jah_no_display(engine.compiler_class_counts)

# engine.exit_only_teardown — THE FIXTURES' EXIT (COLD-BOOT-1's added item; spikes/exit-race/VERIFY.md): a fixture that
# takes the harness's exit-only teardown ends at its engine's death - a handler registered after the boot never runs, and
# the status is what the run returned; its negative control (no engine: the late handler runs). A headless (NULL) engine
# in a forked child: no card, no display.
add_executable(test_exit_only_teardown test_exit_only_teardown.cpp)
set_target_properties(test_exit_only_teardown PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_include_directories(test_exit_only_teardown PRIVATE ${CMAKE_SOURCE_DIR}/tests/support)
target_compile_definitions(test_exit_only_teardown PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}" JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_exit_only_teardown PRIVATE JahshakaEngine)
add_dependencies(test_exit_only_teardown JahshakaEngineMedia)
add_test(NAME engine.exit_only_teardown COMMAND test_exit_only_teardown WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.exit_only_teardown PROPERTIES TIMEOUT 60 LABELS "engine")
jah_no_display(engine.exit_only_teardown)

add_executable(test_hit_list_law test_hit_list_law.cpp)
set_target_properties(test_hit_list_law PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
target_include_directories(test_hit_list_law PRIVATE ${CMAKE_SOURCE_DIR}/irisgl/engine/src)
add_test(NAME engine.hit_list_law COMMAND test_hit_list_law)
set_tests_properties(engine.hit_list_law PROPERTIES TIMEOUT 60 LABELS "engine")
jah_no_display(engine.hit_list_law)

# engine.render_scale_law — THE RENDER SCALE's CLAMP as a pure function (UPSCALER-U1; RenderScaleLaw.h; the law in
# test_render_scale_law.cpp): a scale in [0.5, 1] untouched, a finite one outside clamped to the bound, a NaN or an
# infinity (by its bits) native - what OgreView::applyPostFx and setVrRenderScaleOverride apply to a C++ caller's scale.
add_executable(test_render_scale_law test_render_scale_law.cpp)
set_target_properties(test_render_scale_law PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
target_include_directories(test_render_scale_law PRIVATE ${CMAKE_SOURCE_DIR}/irisgl/engine/src)
add_test(NAME engine.render_scale_law COMMAND test_render_scale_law)
set_tests_properties(engine.render_scale_law PROPERTIES TIMEOUT 60 LABELS "engine")
jah_no_display(engine.render_scale_law)

# engine.texture_table — THE SCENE TEXTURE TABLE's LOGICAL IDS as a pure structure (PHOTON-S1 b; TextureTable.h says the
# laws, test_texture_table.cpp the cases): one id a pool with Ogre's slices, a freed id held while a frame in flight can
# read it and reused after (the smallest), a set bound's out-of-set count, in the set = written in the last built set
# (PHOTON-S1 c), the generation, a residency move (PHOTON-S1 d). Fake pools, no device: a CPU code row.
add_executable(test_texture_table test_texture_table.cpp)
set_target_properties(test_texture_table PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
target_include_directories(test_texture_table PRIVATE ${CMAKE_SOURCE_DIR}/irisgl/engine/src)
add_test(NAME engine.texture_table COMMAND test_texture_table)
set_tests_properties(engine.texture_table PROPERTIES TIMEOUT 60 LABELS "engine")
jah_no_display(engine.texture_table)
# engine.material_table_parity — THE MATERIAL TABLE AND THE REFERENCE AGREE (PHOTON-S1 c; MaterialTable.h the row,
# test_engine_material_table.cpp the ladder and the derived bars): a ladder of materials (Lambert, metal, the roughness
# floor, SpecularAsFresnel colour and IOR, a uv transform, emissive, a cutout, a Transparent glass, a loaded albedo map,
# a created one outside Ogre's pools: PHOTON-S1 d),
# each read back from the table's published buffer and decoded alone, against the reference's own row from PbrParams
# (Scene::materialTableParity): field by field, exact where both make the same float, within the derived roundings for
# kD (x 1/pi, x pi, the glass's alpha^2). Three frames, a bounded settle for the streamed map.
add_executable(test_engine_material_table test_engine_material_table.cpp)
set_target_properties(test_engine_material_table PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_engine_material_table PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_engine_material_table PRIVATE JahshakaEngine)
add_dependencies(test_engine_material_table JahshakaEngineMedia)
jah_gpu_row(engine.material_table_parity CLASS engine FRAMES 4 COMMAND test_engine_material_table
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.material_table_parity PROPERTIES TIMEOUT 60 LABELS "engine")
# engine.material_table_frame — THE RAY's MATERIAL TABLE IS THE FRAME's OWN (PHOTON-S1 d; the lead's rulings for (d)):
# an edit and a material made in the frame are published after ONE frame (PBS uploads before the ray tier publishes);
# a scrolling material's publish copies its own row alone and leaves every live row the CPU table's; Ogre's five
# permutation-only setters schedule an upload (the fork's commits); the published emissive-as-lightmap bit follows the
# datablock's. test_engine_material_table_frame.cpp says the laws.
add_executable(test_engine_material_table_frame test_engine_material_table_frame.cpp)
set_target_properties(test_engine_material_table_frame PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_engine_material_table_frame PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_engine_material_table_frame PRIVATE JahshakaEngine)
add_dependencies(test_engine_material_table_frame JahshakaEngineMedia)
jah_gpu_row(engine.material_table_frame CLASS engine FRAMES 19 COMMAND test_engine_material_table_frame)
set_tests_properties(engine.material_table_frame PROPERTIES TIMEOUT 60 LABELS "engine")

# engine.frame_ring — THE HOST NEVER REWRITES A RING SLOT A FRAME IN FLIGHT BOUND (PHOTON-S1 d, the lead's ruling of
# 2026-12-19; irisgl engine/src/FrameRing.h, the hit table's and the material table's rings): a job gets a slot's address
# only through the ring's one door, which stamps it; a publish never lowers a stamp; the fourth slot allocates nothing
# under an early reader. The header only: a CPU code row over counted frames.
add_executable(test_frame_ring test_frame_ring.cpp)
set_target_properties(test_frame_ring PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
target_include_directories(test_frame_ring PRIVATE ${CMAKE_SOURCE_DIR}/irisgl/engine/src)
add_test(NAME engine.frame_ring COMMAND test_frame_ring)
set_tests_properties(engine.frame_ring PROPERTIES TIMEOUT 60 LABELS "engine")
jah_no_display(engine.frame_ring)

# engine.own_time_law — A MONITORED ROW's OWN GPU TIME as a pure function (lab.monitor law (5); test_own_time_law.cpp
# says the law): its span less the UNION of its children's intervals (TOP_OF_PIPE siblings overlap: their sum may pass
# the span), a child outside its parent a breach read as minus the time outside. The header only: a CPU code row.
add_executable(test_own_time_law test_own_time_law.cpp)
set_target_properties(test_own_time_law PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
target_include_directories(test_own_time_law PRIVATE ${CMAKE_SOURCE_DIR}/irisgl/engine/src)
add_test(NAME engine.own_time_law COMMAND test_own_time_law)
set_tests_properties(engine.own_time_law PROPERTIES TIMEOUT 60 LABELS "engine")
jah_no_display(engine.own_time_law)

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

# engine.ema_se_law — THE REFLECTION HISTORY's PUBLISHED ERROR (PHOTON-S2 (a), (b); the laws in test_ema_se_law.cpp): the
# shader's header jah_reflect_ema.glsl COMPILED into the row (its count, its folds and the one SE law: v / ( 2 ( N - 1 ) )
# at the cap, v / ( n - 1 ) under it), the pass's calls of it read from rq_reflect_temporal.comp by expression, then
# stationary streams of known sigma: the mean's variance within its chi-square bound of the regime's law (at the cap N 1,
# 2, 12; under it n 4 of 12) and the published SE^2 unbiased; and the gather's per-probe error (jah_probe_error.glsl,
# compiled too) on a fixed field of known per-ray variance: its expectation within its bound. The shader's text its
# input: a CPU code row.
add_executable(test_ema_se_law test_ema_se_law.cpp)
set_target_properties(test_ema_se_law PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
target_include_directories(test_ema_se_law PRIVATE ${CMAKE_SOURCE_DIR}/irisgl/engine/src/rayquery/include)
add_test(NAME engine.ema_se_law COMMAND test_ema_se_law
    ${CMAKE_SOURCE_DIR}/irisgl/engine/src/rayquery/rq_reflect_temporal.comp)
set_tests_properties(engine.ema_se_law PROPERTIES TIMEOUT 60 LABELS "engine")
jah_no_display(engine.ema_se_law)
jah_builds(test_ema_se_law ROWS engine.ema_se_law)

# engine.hit_list_reattach — THE HIT LIST IS THE VIEW's, NEVER ITS PAST SCENE's (HISTORY-1 stage 2; the law and the path in
# test_engine_hit_list_reattach.cpp): a list grown by scene A's overflow and baked by one definition rebuild; A detached;
# B, A's shape, attached: B's first read-back reads the view's creation records.
add_executable(test_engine_hit_list_reattach test_engine_hit_list_reattach.cpp)
set_target_properties(test_engine_hit_list_reattach PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_engine_hit_list_reattach PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_engine_hit_list_reattach PRIVATE JahshakaEngine)
add_dependencies(test_engine_hit_list_reattach JahshakaEngineMedia)
jah_gpu_row(engine.hit_list_reattach CLASS engine FRAMES 16 COMMAND test_engine_hit_list_reattach
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.hit_list_reattach PROPERTIES TIMEOUT 60 LABELS "engine")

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

# engine.compute_job_slots (NONDET-1 1a, fork items iii and iii-b) — A COMPUTE JOB'S SLOT THAT CHANGES TYPE KEEPS ITS
# LISTENERS TRUE: a buffer over a texture slot stops the job listening to that texture; a texture over a buffer slot calls
# nothing on the buffer (the slot is a union). The fork's HlmsComputeJob on the NULL render system: a CPU code row.
add_executable(test_compute_job_slots test_compute_job_slots.cpp)
set_target_properties(test_compute_job_slots PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_compute_job_slots PRIVATE JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}")
target_link_libraries(test_compute_job_slots PRIVATE OgreNext)
add_test(NAME engine.compute_job_slots COMMAND test_compute_job_slots WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.compute_job_slots PROPERTIES TIMEOUT 60 LABELS "engine")
jah_no_display(engine.compute_job_slots)

# engine.compute_record_hit (SHADER-SYSTEM-1 stage 3F (b), the fork half of COLD-BOOT-1 stage 3) — THE COMPUTE CODE
# RECORDS in the fork's HlmsCompute (test_compute_record_hit.cpp says each law): no hook = upstream exactly; a clone of
# equal inputs hits its record (no parse); the hook's key is the only key; a record whose source does not hash to its
# program key is not filed; clearShaderCache clears the file memo; equal text with slots of other types never shares a
# program (F2a); the render system's properties are the key's (F2b); a second launch's prewarmed code serves the first
# dispatch with no parse, and one made BEFORE that code is published joins its code job (no parse: the warm boot's
# atmosphere dispatches); a shared job's asynchronous publish applies and consumes none of its values - each program gets them whole at
# its own first dispatch (stage 7a: the voxel clear's fClearValue ITEM_NOT_FOUND). Four NULL Roots in turn: a CPU code row.
add_executable(test_compute_record_hit test_compute_record_hit.cpp)
set_target_properties(test_compute_record_hit PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_compute_record_hit PRIVATE JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}")
target_link_libraries(test_compute_record_hit PRIVATE OgreNext)
add_test(NAME engine.compute_record_hit COMMAND test_compute_record_hit WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.compute_record_hit PROPERTIES TIMEOUT 60 LABELS "engine")
jah_no_display(engine.compute_record_hit)

# engine.gpu_params_autos (SHADER-SYSTEM-1 7a, R3) — A PROGRAM's AUTO CONSTANTS SURVIVE A COPY BY NAME (the fork's
# copyMatchingNamedConstantsFrom: a program reload, a twin program; test_gpu_params_autos.cpp says each law). CPU, no Root.
add_executable(test_gpu_params_autos test_gpu_params_autos.cpp)
set_target_properties(test_gpu_params_autos PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_link_libraries(test_gpu_params_autos PRIVATE OgreNext)
add_test(NAME engine.gpu_params_autos COMMAND test_gpu_params_autos WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.gpu_params_autos PROPERTIES TIMEOUT 60 LABELS "engine")
jah_no_display(engine.gpu_params_autos)

# engine.shader_cache_keys (SHADER-SYSTEM-1 stage 5) — ONLY A PRODUCER DROPS A LAYER (test_shader_cache_keys.cpp says
# why): the four layer keys as one function of their inputs - the pipeline key's text byte-identical to the one it
# replaced (F5's golden case), each key moving on each of its producer terms and on no other key's, none holding the
# fork's commit or a media tree (NEGATIVE CONTROL: today's composition moves on both), a preprocessor change dropping
# compute records and not recipes; the engine's media digest (law 5: content, the file set, '/' paths, bytewise order).
# CPU only: no card, no engine.
add_executable(test_shader_cache_keys test_shader_cache_keys.cpp)
set_target_properties(test_shader_cache_keys PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_include_directories(test_shader_cache_keys PRIVATE ${CMAKE_SOURCE_DIR}/irisgl/engine/src)
target_link_libraries(test_shader_cache_keys PRIVATE JahshakaEngine OgreNext)
add_test(NAME engine.shader_cache_keys COMMAND test_shader_cache_keys)
set_tests_properties(engine.shader_cache_keys PROPERTIES TIMEOUT 60 LABELS "engine")
jah_no_display(engine.shader_cache_keys)

# engine.shader_cache_uses.{microcode,hlms,compute} (SHADER-SYSTEM-1 F10, the prune's law of the final read's rulings) —
# AGE ALONE NEVER DROPS AN ENTRY (test_shader_cache_uses.cpp says why): per layer, through its real path and a real
# ShaderCache - 100 launches that use nothing drop nothing; over the budget the least recently used go and the just-used
# stay, the backstop wipes only past this launch's own entries; a launch that compiled nothing writes no layer and no
# manifest (the sidecar alone); a torn sidecar prunes nothing and is rewritten whole; and in the hlms row the load seeds
# the template checksum with the preprocessor group's salt (the layer's guard of a changed preprocessor). NULL Roots: CPU
# code rows.
add_executable(test_shader_cache_uses test_shader_cache_uses.cpp)
set_target_properties(test_shader_cache_uses PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
set_source_files_properties(test_shader_cache_uses.cpp PROPERTIES COMPILE_DEFINITIONS QT_NO_KEYWORDS)
target_include_directories(test_shader_cache_uses PRIVATE
    "${CMAKE_SOURCE_DIR}/irisgl/engine/src" "${JAHSHAKA_ENGINE_BUILD_ID_DIR}" "${CMAKE_SOURCE_DIR}")   # "irisgl/core/files.h"
target_compile_definitions(test_shader_cache_uses PRIVATE JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}")
target_link_libraries(test_shader_cache_uses PRIVATE JahshakaEngine OgreNext IrisCore libzstd_static)   # (zstd: shadercache_layer.h)
foreach(_layer microcode hlms compute)
    add_test(NAME engine.shader_cache_uses.${_layer} COMMAND test_shader_cache_uses --${_layer}
        WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
    set_tests_properties(engine.shader_cache_uses.${_layer} PROPERTIES TIMEOUT 60 LABELS "engine")
    jah_no_display(engine.shader_cache_uses.${_layer})
endforeach()
# engine.shader_cache_temps (NOQT-CORE-1 stage 1, the engine link) - A KILLED WRITE's TEMP IS SWEPT AT THE NEXT OPEN, A
# LIVE WRITER's NEVER (test_shader_cache_uses.cpp, law 6): forked writers through iris::files' staged primitives, one
# killed and one alive across a real ShaderCache's open on a NULL Root. CPU code row.
add_test(NAME engine.shader_cache_temps COMMAND test_shader_cache_uses --temps WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.shader_cache_temps PROPERTIES TIMEOUT 60 LABELS "engine")
jah_no_display(engine.shader_cache_temps)

# engine.template_checksum_salt (SHADER-SYSTEM-1 stage 5, ruling 2) — THE PREPROCESSOR GUARD IS OGRE's OWN RE-PARSE
# (test_template_checksum_salt.cpp says why): the fork's per-Hlms salt moves the template checksum (zero = upstream's), and
# the checksum covers a library's pieces and the template - what the hlms layer's key no longer hashes as a media tree. A
# real HlmsUnlit on the NULL render system over scratch folders: a CPU code row.
add_executable(test_template_checksum_salt test_template_checksum_salt.cpp)
set_target_properties(test_template_checksum_salt PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_template_checksum_salt PRIVATE JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}")
target_link_libraries(test_template_checksum_salt PRIVATE OgreNext)
add_test(NAME engine.template_checksum_salt COMMAND test_template_checksum_salt
    WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.template_checksum_salt PROPERTIES TIMEOUT 60 LABELS "engine")
jah_no_display(engine.template_checksum_salt)

# engine.cascade_resolution_law (NONDET-1 D1) — A CASCADE IS BUILT AT A MULTIPLE OF 8 in 16..256, rounded up (Types.h
# giCascadeResolution: the voxel passes run whole bricks with no bound check). The header only: a CPU code row.
add_executable(test_cascade_resolution_law test_cascade_resolution_law.cpp)
set_target_properties(test_cascade_resolution_law PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
target_include_directories(test_cascade_resolution_law PRIVATE ${CMAKE_SOURCE_DIR}/irisgl/engine/include)
add_test(NAME engine.cascade_resolution_law COMMAND test_cascade_resolution_law)
set_tests_properties(engine.cascade_resolution_law PROPERTIES TIMEOUT 60 LABELS "engine")
jah_no_display(engine.cascade_resolution_law)

# engine.param_array (NONDET-1 D2) — AN ARRAY PARAMETER OF OURS LONGER THAN 16 ELEMENTS REACHES ITS SHADER WHOLE
# (PhotonParamArray: Ogre's setManualValue keeps 64 bytes and drops the rest). A real ShaderParams::Param: a CPU code row.
add_executable(test_param_array test_param_array.cpp)
set_target_properties(test_param_array PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_include_directories(test_param_array PRIVATE ${CMAKE_SOURCE_DIR}/irisgl/engine/src)
target_link_libraries(test_param_array PRIVATE OgreNext)
add_test(NAME engine.param_array COMMAND test_param_array)
set_tests_properties(engine.param_array PROPERTIES TIMEOUT 60 LABELS "engine")
jah_no_display(engine.param_array)

# engine.region_grid_law (NONDET-1 H2) — A PASS OVER A REGION DISPATCHES ONLY THE TEXELS THE REGION HOLDS: an empty or
# past-the-end box is no dispatch (photon/voxel/PhotonRegionGrid.h, the arithmetic setRegionGrid sets its job from). The
# header only: a CPU code row.
add_executable(test_region_grid_law test_region_grid_law.cpp)
set_target_properties(test_region_grid_law PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
target_include_directories(test_region_grid_law PRIVATE ${CMAKE_SOURCE_DIR}/irisgl/engine/src)
add_test(NAME engine.region_grid_law COMMAND test_region_grid_law)
set_tests_properties(engine.region_grid_law PROPERTIES TIMEOUT 60 LABELS "engine")
jah_no_display(engine.region_grid_law)

# THE SCENE'S CLOCK (ONE-FRAME-1 stage 1; test_frame_clock.cpp says each law): the pure value type every engine scene
# keeps (irisgl/engine/src/SceneClock.h), driven directly — one binary, one row per proof, CPU only (no engine, no card).
#   frame.clock_once         a serial's steps apply once; an empty frame 0 (red on the base: +0.016667 s); a reassert
#                            keeps the steps, a new document's epoch re-primes (bug 2: red on 8060febd, 0 steps);
#                            the harness steps only never-stamped scenes.
#   frame.two_scenes         two scenes' clocks are independent; a join's count is consumed by the next frame, once.
#   frame.particle_scale     the particles' time = steps x period x particleTimeScale (0.25, 4), the scene's unscaled.
#   frame.clock_drawn_only   an undrawn frame keeps the scene's steps and hands it 0; 36,000 owed arrive as 8 (bug 1).
add_executable(test_frame_clock test_frame_clock.cpp)
set_target_properties(test_frame_clock PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
target_include_directories(test_frame_clock PRIVATE ${CMAKE_SOURCE_DIR}/irisgl/engine/src
    ${CMAKE_SOURCE_DIR}/irisgl/engine/include)
target_link_libraries(test_frame_clock PRIVATE IrisCore)   # Ids.h's node ids are IrisCore's (core/ids.h: NOQT-DOCUMENT-1 stage 6)
foreach(_pair "clock_once;clock-once" "two_scenes;two-scenes" "particle_scale;particle-scale" "clock_drawn_only;drawn-only")
    list(GET _pair 0 _row)
    list(GET _pair 1 _flag)
    add_test(NAME frame.${_row} COMMAND test_frame_clock --${_flag} WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
    set_tests_properties(frame.${_row} PROPERTIES TIMEOUT 60 LABELS "engine")
    jah_no_display(frame.${_row})
endforeach()
# frame.meter_time — THE HDR METER ADAPTS IN ITS VIEWER's TIME (ONE-FRAME-1 stage 1; test_frame_meter.cpp says the law):
# a live view adapts one presented step a frame (stepped or not, any particle scale); a picture has no history (equal
# exposure after 2 and 200 frames).
# A card row (the meter runs on a view).
add_executable(test_frame_meter test_frame_meter.cpp)
set_target_properties(test_frame_meter PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_include_directories(test_frame_meter PRIVATE ${CMAKE_SOURCE_DIR}/tests/support)
target_compile_definitions(test_frame_meter PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_frame_meter PRIVATE JahshakaEngine)
add_dependencies(test_frame_meter JahshakaEngineMedia)
jah_gpu_row(frame.meter_time CLASS engine FRAMES 206 COMMAND test_frame_meter
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(frame.meter_time PROPERTIES TIMEOUT 60 LABELS "engine")
# frame.clock_integration — A FRAME CONSUMES THE STEPS OF THE SCENES IT DRAWS, AND ONLY THEIRS (ONE-FRAME-1, the stage-1
# audit's bug 1; test_frame_integration.cpp says the law): through the real drain and drawn set. A card row.
add_executable(test_frame_integration test_frame_integration.cpp)
set_target_properties(test_frame_integration PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_include_directories(test_frame_integration PRIVATE ${CMAKE_SOURCE_DIR}/tests/support)
target_compile_definitions(test_frame_integration PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_frame_integration PRIVATE JahshakaEngine)
add_dependencies(test_frame_integration JahshakaEngineMedia)
jah_gpu_row(frame.clock_integration CLASS engine FRAMES 5 COMMAND test_frame_integration
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(frame.clock_integration PROPERTIES TIMEOUT 60 LABELS "engine")
# THE PARTICLES RUN ON THEIR SCENE's TIME, AND ONLY IN ITS FRAME (ONE-FRAME-1; test_frame_particles.cpp says the laws).
# Card rows (PFX2 on a drawn scene).
#   frame.particles_per_scene    two scenes, +1 and +3 steps a hand-over: 40 and 120 particles (red with the fork's
#                                override line reverted: both on Ogre's one frame time).
#   frame.particles_once_a_frame a pose resolve between frames advances the particles nothing.
add_executable(test_frame_particles test_frame_particles.cpp)
set_target_properties(test_frame_particles PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_include_directories(test_frame_particles PRIVATE ${CMAKE_SOURCE_DIR}/tests/support)
target_compile_definitions(test_frame_particles PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_frame_particles PRIVATE JahshakaEngine)
add_dependencies(test_frame_particles JahshakaEngineMedia)
jah_gpu_row(frame.particles_per_scene CLASS engine FRAMES 21 COMMAND test_frame_particles --per-scene
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(frame.particles_per_scene PROPERTIES TIMEOUT 60 LABELS "engine")
jah_gpu_row(frame.particles_once_a_frame CLASS engine FRAMES 11 COMMAND test_frame_particles --resolve
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(frame.particles_once_a_frame PROPERTIES TIMEOUT 60 LABELS "engine")
# engine.rough_lobe_transport — THE ROUGH LOBE's HISTORY IS CARRIED TO THE CURRENT VIEW BEFORE IT IS BLENDED (ROUGH-LOBE-HISTORY-1,
# V2 plan 1.8; test_rough_lobe_transport.cpp says the laws): on irisgl's RoughLobeCarry.h (the shader's one-line update as a
# pure function), the carried mean's expectation is L_t on a linear walk, young and at the floor (the bare blend's closed-form
# lags n dL / 2 and (N - 1) dL are its negative control), and without a carry the history and the mean keep their bits.
# source.rough_lobe_transport pins the shader's lines to the header (and holds the per-eye and one-call-site laws). A CPU
# code row.
add_executable(test_rough_lobe_transport test_rough_lobe_transport.cpp)
set_target_properties(test_rough_lobe_transport PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
target_include_directories(test_rough_lobe_transport PRIVATE ${CMAKE_SOURCE_DIR}/irisgl/engine/src)
add_test(NAME engine.rough_lobe_transport COMMAND test_rough_lobe_transport)
set_tests_properties(engine.rough_lobe_transport PROPERTIES TIMEOUT 60 LABELS "engine")
jah_no_display(engine.rough_lobe_transport)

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
# engine.ray_view_cache — THE RAY TIER's VIEW CACHE as a pure structure (GATHER-HANG-1 stage 1; RayQueryViewCache.h says
# the law, test_ray_view_cache.cpp its thirteen cases): one view per (texture, kind) on one image with one set of
# parameters, retired once when its image goes (LostResidency, Deleted, another image or other parameters, close),
# image 0 refused, a failed make caches nothing, one registration per texture. The header only: no device, no Ogre -
# a CPU code row. Red first: cases 2-5 and 7-9 on stage 0's arm J1 (spikes/gather-hang-1/stage1/), 10-11 on irisgl
# 4baf20de's orphan (spikes/gather-hang-1/stage1-gaps/).
add_executable(test_ray_view_cache test_ray_view_cache.cpp)
set_target_properties(test_ray_view_cache PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
target_include_directories(test_ray_view_cache PRIVATE ${CMAKE_SOURCE_DIR}/irisgl/engine/src)
add_test(NAME engine.ray_view_cache COMMAND test_ray_view_cache)
set_tests_properties(engine.ray_view_cache PROPERTIES TIMEOUT 60 LABELS "engine")
jah_no_display(engine.ray_view_cache)

# engine.ray_input_guard — A RAY JOB WITH A NULL INPUT VIEW REFUSES ITS DISPATCH AND SAYS SO ONCE (GATHER-HANG-1 stage 2;
# RayInputGuard.h says the law): refused and counted every time, said the first time per job; the forced non-resident
# input (textureView's image 0 -> the cache's null view -> the job refuses). The headers only: a CPU code row. Red first
# on the base's silent decline (spikes/gather-hang-1/stage2/guard-red-first.txt). AND THE ORDER (6b): every ray job of
# the tier calls the guard before the state its frame advances, read in OgreRayQuery.cpp and OgreScreenProbeGather.cpp,
# its job list derived from them (a 12th job red until named; red first on the base:
# spikes/gather-hang-1/stage2/guard-jobs-red-first.txt).
add_executable(test_ray_input_guard test_ray_input_guard.cpp)
set_target_properties(test_ray_input_guard PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
target_include_directories(test_ray_input_guard PRIVATE ${CMAKE_SOURCE_DIR}/irisgl/engine/src)
add_test(NAME engine.ray_input_guard
         COMMAND test_ray_input_guard "${CMAKE_SOURCE_DIR}/irisgl/engine/src/OgreRayQuery.cpp"
                 "${CMAKE_SOURCE_DIR}/irisgl/engine/src/OgreScreenProbeGather.cpp")
set_tests_properties(engine.ray_input_guard PROPERTIES TIMEOUT 60 LABELS "engine")
jah_no_display(engine.ray_input_guard)

# engine.lobe_energy (MATERIAL-ENERGY-1 stages 1, 3a, 3b, 3c) — THE LOBE RETURNS NO MORE LIGHT THAN IT RECEIVES: the fork's
# shipped JahBrdf / JahSpecularAlbedo text (the coupled diffuse lobe the pixel shades with) COMPILED as C++
# (tests/support/glsl_as_cpp.*: the engine's own unwrap step, two counted rewrites), the table #included; the laws and their
# derivation in test_lobe_energy.cpp. CPU only.
include(${CMAKE_SOURCE_DIR}/tests/support/glsl_as_cpp.cmake)
# THE SHIM's COUNTED REWRITES, CHECKED AT CONFIGURE (REFLECT-ESTIMATOR-1 0-shim; no row): the shipped
# jah_reflect_draw.glsl takes its two `out vec3` and two `out bool` at their counts; the same text at a miscount, and a text
# holding an `out vec2` (a type the shim has no rewrite for), are REFUSED - a shim that took either would feed a row a text
# it never read whole.
function(jah_glsl_as_cpp_case expect what in vec3s bools)
    execute_process(COMMAND ${CMAKE_COMMAND} "-DIN=${in}" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/glsl_as_cpp_case.h"
                            -DOUT_PARAMS=0 -DARRAYS=0 "-DOUT_VEC3=${vec3s}" "-DOUT_BOOL=${bools}"
                            -P "${CMAKE_SOURCE_DIR}/tests/support/glsl_as_cpp.cmake"
                    RESULT_VARIABLE _rc OUTPUT_QUIET ERROR_QUIET)
    if((expect STREQUAL "takes" AND NOT _rc EQUAL 0) OR (expect STREQUAL "refuses" AND _rc EQUAL 0))
        message(FATAL_ERROR "glsl_as_cpp: the shim no longer ${expect} ${what} (exit ${_rc})")
    endif()
endfunction()
set(_jah_draw "${CMAKE_SOURCE_DIR}/irisgl/engine/src/rayquery/include/jah_reflect_draw.glsl")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_jah_draw}")   # (an edit of the text re-checks it)
jah_glsl_as_cpp_case(takes "jah_reflect_draw.glsl at 2 out vec3 and 2 out bool" "${_jah_draw}" 2 2)
jah_glsl_as_cpp_case(refuses "jah_reflect_draw.glsl at 1 out vec3 (a miscount)" "${_jah_draw}" 1 2)
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/glsl_as_cpp_vec2.glsl" "void jahCase( vec3 a, out vec2 b ) { b = a.xy; }\n")
jah_glsl_as_cpp_case(refuses "an out vec2 (no rewrite for it)" "${CMAKE_CURRENT_BINARY_DIR}/glsl_as_cpp_vec2.glsl" 0 0)
set(JAH_LOBE_PIECES
    "${OGRE_NEXT_HLMS_SOURCE_DIR}/Pbs/Any/JahBrdf_piece_all.any"
    "${OGRE_NEXT_HLMS_SOURCE_DIR}/Pbs/Any/JahSpecularAlbedo_piece_all.any")
add_executable(test_lobe_energy test_lobe_energy.cpp)
set_target_properties(test_lobe_energy PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
target_include_directories(test_lobe_energy PRIVATE ${CMAKE_SOURCE_DIR}/irisgl/engine/src)
jah_glsl_as_cpp(test_lobe_energy OUT jah_lobe_pieces.h PIECES ${JAH_LOBE_PIECES} OUT_PARAMS 12 ARRAYS 0)
add_test(NAME engine.lobe_energy COMMAND test_lobe_energy)
set_tests_properties(engine.lobe_energy PROPERTIES TIMEOUT 60 LABELS "engine")
jah_no_display(engine.lobe_energy)

# engine.bounce_toward (GATHER-TRUTH-1 stage 3) — THE STORE's BOUNCE PART GOES TOWARD ITS VIEWER AS AN ISOTROPIC FIELD RETURNS:
# the shipped jah_hit_bounce.glsl (the voxel answer's view factor) compiled as C++ on engine.lobe_energy's pieces, against
# the whole lobe's directional albedo integrated by src/lab/ggx_albedo.h; the laws in test_bounce_toward.cpp. CPU only.
add_executable(test_bounce_toward test_bounce_toward.cpp)
set_target_properties(test_bounce_toward PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
target_include_directories(test_bounce_toward PRIVATE ${CMAKE_SOURCE_DIR}/irisgl/engine/src)
jah_glsl_as_cpp(test_bounce_toward OUT jah_lobe_pieces.h
    PIECES ${JAH_LOBE_PIECES} "${CMAKE_SOURCE_DIR}/irisgl/engine/src/rayquery/include/jah_hit_bounce.glsl"
    OUT_PARAMS 12 ARRAYS 0)
add_test(NAME engine.bounce_toward COMMAND test_bounce_toward)
set_tests_properties(engine.bounce_toward PROPERTIES TIMEOUT 60 LABELS "engine")
jah_no_display(engine.bounce_toward)

# engine.gather_nee_uniform (GATHER-TRUTH-1 stage 4) — THE GATHER's NEE: the self-normalised combination returns a uniform
# field exactly and a small emitter the cosine set never meets at its share, within the derived bound: the shipped
# jah_gather_nee.glsl (the fixed draws, the balance weight, the cone's draw) and jah_ray_set.glsl (the cosine set) compiled
# as C++; the laws in test_gather_nee_uniform.cpp. CPU only.
add_executable(test_gather_nee_uniform test_gather_nee_uniform.cpp)
set_target_properties(test_gather_nee_uniform PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
jah_glsl_as_cpp(test_gather_nee_uniform OUT jah_gather_nee_texts.h
    PIECES "${CMAKE_SOURCE_DIR}/irisgl/engine/src/rayquery/include/jah_ray_set.glsl"
           "${CMAKE_SOURCE_DIR}/irisgl/engine/src/rayquery/include/jah_gather_nee.glsl"
    OUT_PARAMS 0 ARRAYS 0)
add_test(NAME engine.gather_nee_uniform COMMAND test_gather_nee_uniform)
set_tests_properties(engine.gather_nee_uniform PROPERTIES TIMEOUT 60 LABELS "engine")
jah_no_display(engine.gather_nee_uniform)

# engine.reflect_mis_expectation / engine.reflect_white_furnace (REFLECT-ESTIMATOR-1 stage 0b) — THE REFLECTION's LOBE
# ESTIMATOR IS UNBIASED: E[ NEE + MIS ] = E[ BRDF only ] over alpha 0.01-0.6 x mu 0.05-1 at one cone target, and the draw's
# gain integrates a white field to 1 (g = N and a geometric normal tilted 15 degrees): the shipped jah_reflect_draw.glsl,
# jah_gather_nee.glsl and jah_rq_emitters.glsl compiled as C++ (the shim), rq_reflect.comp's gate and combination modelled;
# the laws and the quadratures' own bound in test_reflect_mis.cpp. CPU only (-O2: the quadratures draw millions of times).
# (g) (stage 3: the image drawn by the glint's own lobe) takes the glint from the fork's shipped JahBrdf / JahSpecularAlbedo
# (jahSpecularLobe, jahSphereLightWiden) on irisgl's shipped table.
add_executable(test_reflect_mis test_reflect_mis.cpp)
set_target_properties(test_reflect_mis PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
target_compile_options(test_reflect_mis PRIVATE -O2)
# (jah_rq_emitters.glsl includes jah_gather_nee.glsl by name: found here, its guard already defined by the shim's text)
target_include_directories(test_reflect_mis PRIVATE ${CMAKE_SOURCE_DIR}/irisgl/engine/src/rayquery/include
                                                    ${CMAKE_SOURCE_DIR}/irisgl/engine/src)
jah_glsl_as_cpp(test_reflect_mis OUT jah_reflect_mis_texts.h
    PIECES "${CMAKE_SOURCE_DIR}/irisgl/engine/src/rayquery/include/jah_reflect_draw.glsl"
           "${CMAKE_SOURCE_DIR}/irisgl/engine/src/rayquery/include/jah_gather_nee.glsl"
           "${CMAKE_SOURCE_DIR}/irisgl/engine/src/rayquery/include/jah_rq_emitters.glsl"
           "${OGRE_NEXT_HLMS_SOURCE_DIR}/Pbs/Any/JahBrdf_piece_all.any"
           "${OGRE_NEXT_HLMS_SOURCE_DIR}/Pbs/Any/JahSpecularAlbedo_piece_all.any"
    OUT_PARAMS 13 ARRAYS 0 OUT_VEC3 2 OUT_BOOL 2)
add_test(NAME engine.reflect_mis_expectation COMMAND test_reflect_mis mis)
add_test(NAME engine.reflect_white_furnace COMMAND test_reflect_mis furnace)
set_tests_properties(engine.reflect_mis_expectation engine.reflect_white_furnace PROPERTIES TIMEOUT 60 LABELS "engine")
jah_no_display(engine.reflect_mis_expectation)
jah_no_display(engine.reflect_white_furnace)
jah_builds(test_reflect_mis ROWS engine.reflect_mis_expectation engine.reflect_white_furnace)

# engine.hit_shading_normal (FLAT-MIRROR-1 stage 3) — A RAY's HIT IS SHADED BY ITS MESH's VERTEX NORMALS: the shipped
# jah_shading_normal.glsl (jahHitShadingNormal's arithmetic: the interpolation, the inverse transpose, the facing, the
# view's floor) compiled as C++ (the shim), against closed forms on a known triangle; the laws in
# test_hit_shading_normal.cpp. CPU only.
add_executable(test_hit_shading_normal test_hit_shading_normal.cpp)
set_target_properties(test_hit_shading_normal PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
jah_glsl_as_cpp(test_hit_shading_normal OUT jah_shading_normal_text.h
    PIECES "${CMAKE_SOURCE_DIR}/irisgl/engine/src/rayquery/include/jah_shading_normal.glsl"
    OUT_PARAMS 0 ARRAYS 0 OUT_VEC3 1)
add_test(NAME engine.hit_shading_normal COMMAND test_hit_shading_normal)
set_tests_properties(engine.hit_shading_normal PROPERTIES TIMEOUT 60 LABELS "engine")
jah_no_display(engine.hit_shading_normal)

# engine.reflect_composed_memory (FLAT-MIRROR-1 stage 4) — THE MOVING MIRROR's MEMORY FOLLOWS THE COMPOSED LOBE: the
# shipped jah_reflect_draw.glsl (the hit's draw share, the composed chance, MaxFrames: the one text the temporal pass and
# the filter read) compiled as C++ (the shim); a mirror of a sharp metal keeps one frame, of a rough hit 12, continuously
# between, the cleared message keeps the primary's chance - the laws in test_reflect_composed_memory.cpp. CPU only.
add_executable(test_reflect_composed_memory test_reflect_composed_memory.cpp)
set_target_properties(test_reflect_composed_memory PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
jah_glsl_as_cpp(test_reflect_composed_memory OUT jah_reflect_draw_text.h
    PIECES "${CMAKE_SOURCE_DIR}/irisgl/engine/src/rayquery/include/jah_reflect_draw.glsl"
    OUT_PARAMS 0 ARRAYS 0 OUT_VEC3 2 OUT_BOOL 2)
add_test(NAME engine.reflect_composed_memory COMMAND test_reflect_composed_memory)
set_tests_properties(engine.reflect_composed_memory PROPERTIES TIMEOUT 60 LABELS "engine")
jah_no_display(engine.reflect_composed_memory)
jah_builds(test_reflect_composed_memory ROWS engine.reflect_composed_memory)

# lobe_picture (MATERIAL-ENERGY-1 stage 0; a TOOL, no row) — the owner's before/after PNG of the lobe, rendered through
# engine.lobe_energy's own code path (tests/support/lobe_energy.h) and the viewport's display chain (thumbnailgrade.h).
# Run by hand: lobe_picture <out.png>
add_executable(lobe_picture ${CMAKE_SOURCE_DIR}/tests/support/lobe_picture.cpp)
set_target_properties(lobe_picture PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
target_include_directories(lobe_picture PRIVATE ${CMAKE_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/irisgl/engine/src)
jah_glsl_as_cpp(lobe_picture OUT jah_lobe_pieces.h PIECES ${JAH_LOBE_PIECES} OUT_PARAMS 12 ARRAYS 0)
target_link_libraries(lobe_picture PRIVATE IrisGL Qt6::Gui)

# spec_albedo_table (MATERIAL-ENERGY-1 stage 3a; a TOOL, no row) — THE GENERATOR of irisgl's PhotonSpecularAlbedo.h: the
# nodes by the converged quadrature (src/lab/ggx_albedo.h, engine.lobe_energy's L1 instrument), the hemispherical
# rows as the bilinear table's exact moment, the read's error per band derived and written beside the floats.
# Run by hand: spec_albedo_table irisgl/engine/src/photon/voxel/PhotonSpecularAlbedo.h   (-O2: ~70 k quadratures)
add_executable(spec_albedo_table ${CMAKE_SOURCE_DIR}/tests/support/spec_albedo_table.cpp)
set_target_properties(spec_albedo_table PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
target_compile_options(spec_albedo_table PRIVATE -O2)

# engine.service_priority (SHADER-SYSTEM-1 7.5) — THE SERVICE TAKES IN PRIORITY ORDER; THE REPLAY UNDER A COUNTED BUDGET, LIVE
# (script_service_priority.js says the laws): THE ROW PREPARES ITS OWN REPLAY (service_priority.py, batch 4's fix): a seed
# boot draws the scene's atmosphere sky and files its compute records into the row's home cache; the measured boot's
# records replay as the REPLAY class under the test door shaders.replayHold (armed before the scene exists); the
# atmosphere sky's dispatches find their records queued and BOOST them (boosted >= 1); the frame's jobs land with replay
# jobs still unrun (the order); at most one REPLAY job ever runs at once (the budget); the control replayRequests >= 10.
jah_gpu_row(engine.service_priority CLASS engine FRAMES 120
         COMMAND ${Python3_EXECUTABLE} -I "${CMAKE_CURRENT_SOURCE_DIR}/service_priority.py" $<TARGET_FILE:jahengine>
                 "${CMAKE_CURRENT_SOURCE_DIR}/script_service_priority_seed.js"
                 "${CMAKE_CURRENT_SOURCE_DIR}/script_service_priority.js"
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.service_priority PROPERTIES TIMEOUT 60 LABELS "engine")
jah_builds(jahengine ROWS engine.service_priority)

# engine.cache_refused_device (SHADER-SYSTEM-1, batch 4's fix) — A REFUSED DEVICE LEAVES THE SHADER CACHE AS IT WAS (the
# lead's law: a cache that was never loaded never saves; cache_refused_device.py says the laws): the row's home holds the
# shared warm engine cache, read file by file; jahengine runs a scene before any view under the device fault injection
# (refused: the cache never loaded) and tears down; the files read again are the same, byte for byte. CONTROL: the home's
# cache was warm. Batch 4's feature end: engine.ray_refusal's refused engines emptied the box's shared engine cache.
jah_gpu_row(engine.cache_refused_device CLASS engine FRAMES 0
         COMMAND ${Python3_EXECUTABLE} -I "${CMAKE_CURRENT_SOURCE_DIR}/cache_refused_device.py" $<TARGET_FILE:jahengine>
                 "${CMAKE_CURRENT_SOURCE_DIR}/script_cache_refused_device.js"
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.cache_refused_device PROPERTIES TIMEOUT 60 LABELS "engine")
jah_builds(jahengine ROWS engine.cache_refused_device)

# engine.aa_profile_chain.passthrough (AA-PROFILES-1 stage 1, the spec's row (a): the chain's half; its document half is
# engine.aa_profile_chain.kind, the stereo x method half U.8's stage 2) - EACH METHOD BUILDS ITS CHAIN, AND THE
# PASSTHROUGH's SCENE IS THE PROFILE's, NEVER THE WINDOW's: aa_profile_chain.js on the lab's WINDOW (its samples the
# mirror's fixed 2) says the laws. The lab's 2 frames, then the script's 6.
if(TARGET jahlab)
    jah_gpu_row(engine.aa_profile_chain.passthrough CLASS engine FRAMES 8
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/aa_profile_chain.sh $<TARGET_FILE:jahlab>
                ${CMAKE_CURRENT_BINARY_DIR}/work/aa_profile_chain
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(engine.aa_profile_chain.passthrough PROPERTIES TIMEOUT 60 LABELS "engine")
endif()
