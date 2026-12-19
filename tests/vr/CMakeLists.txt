# THE VR SUITES (SPECS/VR_SPEC.md §6). (`vr.spike_1a`, phase 1a's external-device
# spike, was deleted by VR-START-1 with the route it proved: the engine no longer
# boots on a runtime-made device; `vr.session` (archived: archive/tests/vr) is the session's suite.)
#
# EVERYTHING BELOW THE FIRST GUARD IS OPTIONAL. Without libopenxr-dev, without
# the Vulkan render system, or on macOS, none of the RUNTIME suites is built and
# none is registered; without monado-service on the box the registered ones SKIP
# (exit 77). A box with no VR stack is a supported box.
#
# `vr.grab_maths` (archived: archive/tests/vr) (stage 1, immediately below) is the exception and is
# registered FIRST, before any guard: it is pure arithmetic with no runtime, no
# display and no GPU in it, so it runs everywhere — see its own note.

if(NOT UNIX OR APPLE)
    return()
endif()

find_package(OpenXR QUIET)
find_package(Vulkan QUIET)
if(NOT OpenXR_FOUND OR NOT Vulkan_FOUND OR NOT OGRE_NEXT_VULKAN_RS_LIB)
    message(STATUS "Jahshaka: the VR runtime suites NOT built — openxr=${OpenXR_FOUND} "
                   "vulkan=${Vulkan_FOUND} vulkanRs='${OGRE_NEXT_VULKAN_RS_LIB}'")
    return()
endif()

# The manifest is named EXPLICITLY and the runtime's name is asserted by the
# suites (JAH_VR_EXPECT_RUNTIME): the USER-level manifest (~/.config/openxr/1/) is WiVRn's and is
# rewritten whenever the owner plugs a headset in (VR_SPEC §2.6, §7 item 10).
set(JAH_MONADO_MANIFEST "/usr/share/openxr/1/openxr_monado.json"
    CACHE FILEPATH "OpenXR manifest of the simulated-HMD runtime the VR gate uses")

# THE VR RUNTIME ROWS RUN AT THE SHIP (TESTING-SPEED-B4; SPECS/TESTING_SPEED_ROWS.md, vr): every row
# below that starts a Monado runtime — vr.session (archived: archive/tests/vr), vr.gather_stereo (archived: archive/tests/vr), vr.no_picture_start (archived: archive/tests/vr), vr.mirror_live,
# vr.start_recovery (archived: archive/tests/vr), vr.start_press (archived: archive/tests/vr), vr.start_broken (archived: archive/tests/vr) (a broken manifest, but its wrapper still SKIPs
# without Monado: it moves with them), vr.input_session (archived: archive/tests/vr), vr.warmup (archived: archive/tests/vr), vr.warmup_control (archived: archive/tests/vr), vr.eye_grade (archived: archive/tests/vr) and
# the two pools pool.vr_session (archived: archive/tests/pool) / pool.vr_validation (archived: archive/tests/pool) — carries `stage-close` (the SHIP run only); their
# fresh-home fixtures carry it with them. Rows, locks, budgets and bars unchanged. vr.session_undithered (archived: archive/tests/vr)
# (7 s, the byte-identical eyes) and vr.grab_maths (archived: archive/tests/vr) stay in the merge tier; the no-runtime VR fixtures
# (pool.vr_noruntime (archived: archive/tests/pool)) are tests/scripting's.

# ---------------------------------------------------------------------------
# vr_session.verbs_session — the `vr.*` verbs through the APP, against the simulated
# runtime (VR_SPEC §6 / §4.6). The other half of vr_noruntime.vr_verbs, which proves the
# same verbs refuse cleanly with no runtime at all.
#
# vr_session.player_session — THE PLAYER IN THE HEADSET (SPECS/VR_SPEC.md §4.5, phase 3):
# the app with `--vr`, a real session, the Player page up, the mirror on the player's own
# view, the rig placed on the play camera and flown by the verb the fly keys call. The
# no-runtime half is vr_noruntime.player_vr; the rig's arithmetic is `player.vr` (archived: archive/tests/player).
#
# vr_session.photon_view — THE PHOTON VIEW WITH A HEADSET UP (PHOTON-VIEW-1 fix round,
# F6): while a stereo view draws the scene, Ogre's voxel and probe visualizers (low-level
# materials the pin's instanced stereo does not serve) are refused, naming stereo; every
# other mode stays; the refusal ends with the session.
#
# All three (and vr_session.sample_open, below) are arms of ONE pool row: one Monado
# runtime, one `--vr` process (the pool is declared at the end of this file).

# ---------------------------------------------------------------------------
# vr.mirror_live — THE DESKTOP FOLLOWS THE RUNTIME (lane MIRROR-LIVE-1; the
# owner's finding F2 of the push-#50 smoke, SPECS/VR_SPEC.md §5 phase 4).
#
# The app half of the rule `vr.session` (archived: archive/tests/vr) asserts on pixels: while the runtime
# draws eyes the editor's own View draws nothing (one render pipeline) and the
# moment it stops the desktop takes its own camera back, live — which on a real
# headset is exactly when the wearer lifts it to look at the desk. Plus the
# owner's page rule: leaving the page that hosts a session ends that session,
# in both hosts.
#
# THE BLINK HOOK IS WHAT MAKES IT ASSERTABLE. Monado never answers "no picture"
# in the middle of a live session, so the pump is told to (the frames are really
# waited for, begun and ended — only the runtime's answer is replaced):
# _BLINK_EVERY is how often, _BLINK_FRAMES how long. Twelve frames every thirty
# is a doff; ONE frame is a reprojection hiccup, and the hysteresis that tells
# them apart is `vr.session` (archived: archive/tests/vr)'s case.
set(_vr_mirror_home "${CMAKE_CURRENT_BINARY_DIR}/vr-mirror-live-home")
jah_gpu_row(vr.mirror_live WARM_HOME "${CMAKE_CURRENT_BINARY_DIR}/vr-mirror-live-home" SHIP CLASS vr TIER epic NEEDS photon
         COMMAND "${CMAKE_CURRENT_SOURCE_DIR}/run_vr_app.sh"
                 "$<TARGET_FILE:${CMAKE_PROJECT_NAME}>" "${JAH_MONADO_MANIFEST}"
                 "${CMAKE_SOURCE_DIR}/tests/scripting/scripts/e2e_vr_mirror_live.js"
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
# THE FRAMES ITS LAW NEEDS (TOOLING-7 stage 2; the derivations in the script): the per-frame window is three blink cycles
# (90 frames, was 200) and the Player's hand-back two (60, was 120): 859 frames (2026-10-12, TESTING-SPEED-B4) -> 671,
# counted 2026-10-20 (B3's meter, one solo run: 46.4 s, was 62.5 s on the same fresh tree's cold cache).
set_tests_properties(vr.mirror_live PROPERTIES JAHSHAKA_TEST_FRAMES 671)
# TESTING-CLEANUP-2B item 2: TIMEOUT 60 (URGENT #48: was 330) = 6 x the run log's quiet median 53.9 s (46 quiet PASS runs since 2026-10-01, worst 168.6 s);
# declared 300 was below the policy, honest only with the +900 s widening (now deleted).
set_tests_properties(vr.mirror_live PROPERTIES
    LABELS "scripting"
    TIMEOUT 60
    RESOURCE_LOCK monado COST ${JAH_COST_MONADO}
    SKIP_RETURN_CODE 77
    ENVIRONMENT "${JAH_TEST_DISPLAY_ENV}HOME=${_vr_mirror_home};JAHSHAKA_DATA_ROOT=${_vr_mirror_home}/.local/share/Jahshaka;JAHSHAKA_VR_TEST_BLINK_EVERY=30;JAHSHAKA_VR_TEST_BLINK_FRAMES=12")

# vr.hit_list_stereo (PHOTON-2 stage 2's tail, 1.6 A2; PHOTON-7 stage 0's read R4: the stereo view's OWN list, through
# giStatus().rayQuery.hitViews) — THE STEREO VIEW'S HIT LIST HOLDS BOTH EYES' DEMAND: a live session against Monado with
# every gather ray a hit record (gather.decodeHits); the stereo list's first reading holds 0.5625 x W x H x 2 eyes, and
# after its first growth it drops no record (e2e_vr_hit_list.js says the laws and the base).
set(_vr_hit_home "${CMAKE_CURRENT_BINARY_DIR}/vr-hit-list-home")
jah_gpu_row(vr.hit_list_stereo WARM_HOME "${CMAKE_CURRENT_BINARY_DIR}/vr-hit-list-home" CLASS vr TIER epic NEEDS photon
         COMMAND "${CMAKE_CURRENT_SOURCE_DIR}/run_vr_app.sh"
                 "$<TARGET_FILE:${CMAKE_PROJECT_NAME}>" "${JAH_MONADO_MANIFEST}"
                 "${CMAKE_SOURCE_DIR}/tests/scripting/scripts/e2e_vr_hit_list.js"
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(vr.hit_list_stereo PROPERTIES
    LABELS "scripting"
    TIMEOUT 60
    RESOURCE_LOCK monado COST ${JAH_COST_MONADO}
    SKIP_RETURN_CODE 77
    ENVIRONMENT "${JAH_TEST_DISPLAY_ENV}HOME=${_vr_hit_home};JAHSHAKA_DATA_ROOT=${_vr_hit_home}/.local/share/Jahshaka")
# THE FRAMES (R7): the script's pump, counted by it - 73 editor frames (10 + 63 pumps for 60 eye frames, read from the
# first; PHOTON-7 stage 0's read R4, 2026-10-23, one run, :71) + PHOTON-7-9A's shape control: the pumps to one eye frame
# under the arm reflect.shapeMismatch (1 when the runtime draws each pump, as the 63-for-60 read says) + the arm-off loop's
# 10 + the session end's loop's 10 (e2e_vr_hit_list.js: the final read's D4 - the second loop was not counted) = 94
set_tests_properties(vr.hit_list_stereo PROPERTIES JAHSHAKA_TEST_FRAMES 94)
# vr.upscale_target_sizes (UPSCALER-U1, the brief's law (1), its stereo half) — THE INTERNAL RESOLUTION IN BOTH EYES: a
# live session against Monado at 333 x 187 an eye, the session's render scale 0.5 then 0.8: the 3D frame and every
# internal target at ceil(eye x scale) x 2 layers, every display target at the eye's (e2e_vr_upscale_sizes.js says the law).
set(_vr_upscale_home "${CMAKE_CURRENT_BINARY_DIR}/vr-upscale-sizes-home")
jah_gpu_row(vr.upscale_target_sizes WARM_HOME "${CMAKE_CURRENT_BINARY_DIR}/vr-upscale-sizes-home" CLASS vr TIER epic NEEDS photon
         COMMAND "${CMAKE_CURRENT_SOURCE_DIR}/run_vr_app.sh"
                 "$<TARGET_FILE:${CMAKE_PROJECT_NAME}>" "${JAH_MONADO_MANIFEST}"
                 "${CMAKE_SOURCE_DIR}/tests/scripting/scripts/e2e_vr_upscale_sizes.js"
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(vr.upscale_target_sizes PROPERTIES
    LABELS "scripting"
    TIMEOUT 60
    RESOURCE_LOCK monado COST ${JAH_COST_MONADO}
    SKIP_RETURN_CODE 77
    ENVIRONMENT "${JAH_TEST_DISPLAY_ENV}HOME=${_vr_upscale_home};JAHSHAKA_DATA_ROOT=${_vr_upscale_home}/.local/share/Jahshaka")
# THE FRAMES (R7): the script's pump, counted by it - 10 + two sessions' pumps to their first read (at most 200 each: 4
# and 4) + their pumps to the stereo hit list's first reading (at most 60 each: 1 and 1) + 12 after each end = 44, its
# green run (job 20261214T160908.143016Z-3019080; the row prints it)
set_tests_properties(vr.upscale_target_sizes PROPERTIES JAHSHAKA_TEST_FRAMES 44)
# vr.eye_radiance_stereo (PHOTON-S0E; PHOTON_REBUILD_SPEC S0 (e)) — THE REFEREE SEES BOTH EYES: vr.eyeRadiance reads both
# eyes' linear radiance of ONE frame of the stereo chain: a uniform colour backdrop is the sky texel's decode in every
# pixel of both eyes (exact half-float codes), and a panel left of centre reads the two eyes apart by the parallax the
# IPD gives (e2e_vr_eye_radiance.js says the laws and their bars).
set(_vr_radiance_home "${CMAKE_CURRENT_BINARY_DIR}/vr-eye-radiance-home")
jah_gpu_row(vr.eye_radiance_stereo WARM_HOME "${CMAKE_CURRENT_BINARY_DIR}/vr-eye-radiance-home" CLASS vr TIER epic NEEDS photon
         COMMAND "${CMAKE_CURRENT_SOURCE_DIR}/run_vr_app.sh"
                 "$<TARGET_FILE:${CMAKE_PROJECT_NAME}>" "${JAH_MONADO_MANIFEST}"
                 "${CMAKE_SOURCE_DIR}/tests/scripting/scripts/e2e_vr_eye_radiance.js"
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(vr.eye_radiance_stereo PROPERTIES
    LABELS "scripting"
    TIMEOUT 60
    RESOURCE_LOCK monado COST ${JAH_COST_MONADO}
    SKIP_RETURN_CODE 77
    ENVIRONMENT "${JAH_TEST_DISPLAY_ENV}HOME=${_vr_radiance_home};JAHSHAKA_DATA_ROOT=${_vr_radiance_home}/.local/share/Jahshaka")
# THE FRAMES (R7): the script's pump, counted by it - 10 + the mono shot's settle (17) + the pumps to the eyes' first read
# (5) + the pumps to the panel's third eye frame (3) + 5 after the end = 40 (its first green run, card job
# 20261217T124743.234582Z-1459939; bounds 200 and 100 on the two waits)
set_tests_properties(vr.eye_radiance_stereo PROPERTIES JAHSHAKA_TEST_FRAMES 40)
# (its script runs the app its command line hands it and reads nothing else of the build: tests/CMakeLists.txt jah_builds)
jah_builds(none ROWS vr.eye_radiance_stereo)
# vr.photon_term_stereo (PHOTON-7-9A, the final read's M4; CODING_RULES 1: MULTIVIEW IS THE TARGET) — THE PHOTON VIEW'S TERM
# RUNS IN THE STEREO VIEW, IN ONE MULTIVIEW PASS: a live session against Monado with world.setPhotonView('reflections'):
# the eyes drawn, the stereo view's chain running its ray work, no shape refusal (e2e_vr_photon_term.js says the laws).
set(_vr_term_home "${CMAKE_CURRENT_BINARY_DIR}/vr-photon-term-home")
jah_gpu_row(vr.photon_term_stereo WARM_HOME "${CMAKE_CURRENT_BINARY_DIR}/vr-photon-term-home" CLASS vr TIER epic NEEDS photon
         COMMAND "${CMAKE_CURRENT_SOURCE_DIR}/run_vr_app.sh"
                 "$<TARGET_FILE:${CMAKE_PROJECT_NAME}>" "${JAH_MONADO_MANIFEST}"
                 "${CMAKE_SOURCE_DIR}/tests/scripting/scripts/e2e_vr_photon_term.js"
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(vr.photon_term_stereo PROPERTIES
    LABELS "scripting"
    TIMEOUT 60
    RESOURCE_LOCK monado COST ${JAH_COST_MONADO}
    SKIP_RETURN_CODE 77
    ENVIRONMENT "${JAH_TEST_DISPLAY_ENV}HOME=${_vr_term_home};JAHSHAKA_DATA_ROOT=${_vr_term_home}/.local/share/Jahshaka")
# THE FRAMES (R7): the script's pump, counted by it - 10 + the pre-term pumps to the stereo list's first reading (7) + 30
# pumps for 30 eye frames = 47 (its run of 2026-11-21 with law (4); the first run's 33 pumps for 30 frames: 50 at most)
set_tests_properties(vr.photon_term_stereo PROPERTIES JAHSHAKA_TEST_FRAMES 50)

# ---------------------------------------------------------------------------
# THE HEADSET-SIZE FRAME-LAW HARNESS (UPSCALER-U1 f; DESIGN-photon-frame-law.md § 6's GAP): tests/support/vr_frame_law.js,
# built once, its header the contract (a held-head session at 2160 x 2376 an eye, the engine's GPU timestamps through
# perf.stop().gpu, frames counted). jah_vr_frame_law_row(<row> <script> FRAMES <n> TIER <tier>) registers a row whose script
# is the harness followed by <script> (the app's scripting has no include): every stereo frame law (the upscaler's here,
# stage S7's per part) is one call.
function(jah_vr_frame_law_row _row _script)
    cmake_parse_arguments(F "" "FRAMES;TIER" "" ${ARGN})
    set(_harness "${CMAKE_SOURCE_DIR}/tests/support/vr_frame_law.js")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_harness}" "${_script}")
    file(READ "${_harness}" _h)
    file(READ "${_script}" _s)
    set(_out "${CMAKE_CURRENT_BINARY_DIR}/${_row}.js")
    file(GENERATE OUTPUT "${_out}" CONTENT "${_h}\n${_s}")
    set(_home "${CMAKE_CURRENT_BINARY_DIR}/${_row}-home")
    jah_gpu_row(${_row} WARM_HOME "${_home}" CLASS vr TIER ${F_TIER} NEEDS photon
             COMMAND "${CMAKE_CURRENT_SOURCE_DIR}/run_vr_app.sh"
                     "$<TARGET_FILE:${CMAKE_PROJECT_NAME}>" "${JAH_MONADO_MANIFEST}" "${_out}"
             WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
    set_tests_properties(${_row} PROPERTIES
        LABELS "scripting"
        TIMEOUT 60
        RESOURCE_LOCK monado COST ${JAH_COST_MONADO}
        SKIP_RETURN_CODE 77
        JAHSHAKA_TEST_FRAMES ${F_FRAMES}
        ENVIRONMENT "${JAH_TEST_DISPLAY_ENV}HOME=${_home};JAHSHAKA_DATA_ROOT=${_home}/.local/share/Jahshaka")
    # (its script runs the app its command line hands it and reads nothing else of the build: tests/CMakeLists.txt jah_builds)
    jah_builds(none ROWS ${_row})
    string(REPLACE "." "_" _fx "${_row}FreshHome")
    jah_fresh_home_fixture(${_row}.fresh_home ${_fx} "${_home}" WARM LABELS "scripting;vr")
    set_property(TEST ${_row} APPEND PROPERTY FIXTURES_REQUIRED ${_fx})
endfunction()

# vr.frame_law_upscale (UPSCALER-U1 f) — THE UPSCALER's FRAME LAW IN THE HEADSET: native, the tier's VR scale (read from the
# tier table) and the control at 0.5, each a held-head session at 2160 x 2376 an eye on the harness room at Medium; L1 HELD,
# L2 PRESENCE, L3 PAYS (the script's head says the laws); the frame's GPU ms and the upscale's ns a pixel printed, never gated.
# THE FRAMES (R7): the script's pump, counted by it - the room's 10 + per arm (two while the column reads 1) its settle and
# counted eye frames (24 + 48, at most 4 pumps each) + 12 after the end: 10 + 2 x (4 x 72 + 12) = 610 at most (the row
# prints its own count)
jah_vr_frame_law_row(vr.frame_law_upscale "${CMAKE_CURRENT_SOURCE_DIR}/vr_frame_law_upscale.js" FRAMES 610 TIER medium)

# vr.open_cover (SHADER-SYSTEM-1 7.6) — THE HEADSET: LOAD, THEN SWAP: an open in place with the wearer in the headset
# ends the session with the old world and begins it again at the open's step start, under the cover (no eye, no
# layer: the runtime's black at its own rate) until THE REVEAL; then the eyes are the world's, every frame; no frame
# compiles a shader. The laws, the control and H3's printed numbers are e2e_vr_open_cover.js's head.
# TWO LAUNCHES (open_cover.sh, as project.open_dialog's): project.open_dialog's fixture world (K = 8 permutations),
# opened in a home whose cache never built them, so the open's step outlasts the session's start. NEVER PROMOTED.
set(_vr_cover_home "${CMAKE_CURRENT_BINARY_DIR}/vr-open-cover-home")
file(MAKE_DIRECTORY ${_vr_cover_home}/run)
jah_gpu_row(vr.open_cover WARM_HOME "${_vr_cover_home}" CLASS vr TIER low NEEDS NONE
         NO_PROMOTE "its subject is an open's compile of 8 permutations no other row draws: a promoted run caches them"
         COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/open_cover.sh"
                 "$<TARGET_FILE:${CMAKE_PROJECT_NAME}>" "${JAH_MONADO_MANIFEST}"
                 "${CMAKE_SOURCE_DIR}/tests/openasync/e2e_open_dialog_fixture.js"
                 "${CMAKE_SOURCE_DIR}/tests/scripting/scripts/e2e_vr_open_cover.js"
         WORKING_DIRECTORY "${_vr_cover_home}/run")
set_tests_properties(vr.open_cover PROPERTIES
    LABELS "scripting"
    TIMEOUT 60
    RESOURCE_LOCK monado COST ${JAH_COST_MONADO}
    SKIP_RETURN_CODE 77
    ENVIRONMENT "${JAH_TEST_DISPLAY_ENV}HOME=${_vr_cover_home};JAHSHAKA_DATA_ROOT=${_vr_cover_home}/.local/share/Jahshaka")
# THE FRAMES (R7): BOUNDS, the script's own - 10 + the control's wait (200 at most) + 30, the open's boundary frames,
# 30 after the reveal + the service's drain (600 at most)
set_tests_properties(vr.open_cover PROPERTIES JAHSHAKA_TEST_FRAMES 900)

# vr.start_broken (archived: archive/tests/vr) (VR-START-1 case d): the active manifest's runtime library cannot be
# loaded. The runner still owns a private runtime (unused); the manifest is ours.
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/broken-openxr-runtime.json"
     "{ \"file_format_version\": \"1.0.0\", \"runtime\": { \"name\": \"Broken\", \"library_path\": \"/nonexistent/libopenxr_broken.so\" } }\n")

# vr.frame_budget (archived: archive/tests/vr) — THE 90 Hz BAR'S RIG ARMS (lane V1-RIG item 5;
# SPECS/PHOTON_SPEC.md §11 item 8, MASTER_QUEUE §681-C).
#
# Split in two like perf.capture_bundle (archived: archive/tests/perf), and for the same reason: the app
# RECORDS (vr_frame_budget.js drives a session at the Quest Pro's eye size and
# writes two capture bundles) and a reader JUDGES what it wrote, because the
# scripting engine has no file access. The reader prints the budget lines the
# ledger wants and asserts only the rig-independent one — no frame over three
# times the run's own median. Its header says why a red against 11.1 ms on an
# Xvfb rig with free clocks would be a red about the rig.
# STAGE-CLOSE and in the GPU-timing lock (lane D6B-GATE-SHAPE; audit §3c/R3, verdict STAGE-CLOSE):
# 105 s of two capture bundles whose one assertion is a timing ratio — a measurement,
# so `quiet-box` too: no scoped gate runs it on a shared box.
set(JAH_VR_BUDGET_DIR "${CMAKE_CURRENT_BINARY_DIR}/vr-budget-bundles")
set(JAH_VR_BUDGET_SHOWROOM "${CMAKE_SOURCE_DIR}/scenes/Showroom.zip")
configure_file("${CMAKE_CURRENT_SOURCE_DIR}/vr_frame_budget.js.in"
               "${CMAKE_CURRENT_BINARY_DIR}/vr_frame_budget.js" @ONLY)

# ---------------------------------------------------------------------------
# vr.eye_grade (archived: archive/tests/vr) — THE WEARER'S PICTURE IS THE PROJECT'S PICTURE (lane
# EYE-GRADE-1; SPECS/VR_SPEC.md §6).
#
# The only suite in the tree that looks at what the RUNTIME DISPLAYS. Every
# other VR suite runs Monado with no compositor at all (XRT_COMPOSITOR_NULL),
# which is right when the subject is the session's arithmetic and useless when
# the subject is colour: the two defects the #50 smoke found were the eye
# ignoring the project's grade (the session wrote its own PostFxDesc) and the
# swapchain's colour contract being inverted (a UNORM swapchain tells an OpenXR
# runtime our bytes are linear, so it encoded them a second time). Its runner
# therefore starts the compositor with an X window and captures it with xwd.
#
# THREE PIECES, like vr.frame_budget (archived: archive/tests/vr): the app RECORDS (its own eye picture, the
# desktop's screenshot, and the descriptions it asserts itself), the runner
# CAPTURES the runtime's window while the script holds a picture still, and a
# Qt reader JUDGES the files — a script cannot open a PNG.
set(JAH_EYE_GRADE_DIR "${CMAKE_CURRENT_BINARY_DIR}/vr-eye-grade-out")

get_property(_vr_rows DIRECTORY PROPERTY TESTS)
foreach(_t IN LISTS _vr_rows)
    set_property(TEST ${_t} APPEND PROPERTY LABELS vr)
endforeach()

if(TEST vr.hit_list_stereo)
    jah_fresh_home_fixture(vr.hit_list_stereo.fresh_home vrHitListFreshHome "${CMAKE_CURRENT_BINARY_DIR}/vr-hit-list-home" WARM LABELS "scripting;vr")
    set_property(TEST vr.hit_list_stereo APPEND PROPERTY FIXTURES_REQUIRED vrHitListFreshHome)
endif()
if(TEST vr.photon_term_stereo)
    jah_fresh_home_fixture(vr.photon_term_stereo.fresh_home vrPhotonTermFreshHome "${CMAKE_CURRENT_BINARY_DIR}/vr-photon-term-home" WARM LABELS "scripting;vr")
    set_property(TEST vr.photon_term_stereo APPEND PROPERTY FIXTURES_REQUIRED vrPhotonTermFreshHome)
endif()
if(TEST vr.open_cover)
    jah_fresh_home_fixture(vr.open_cover.fresh_home vrOpenCoverFreshHome "${CMAKE_CURRENT_BINARY_DIR}/vr-open-cover-home" WARM LABELS "scripting;vr")
    set_property(TEST vr.open_cover APPEND PROPERTY FIXTURES_REQUIRED vrOpenCoverFreshHome)
endif()
if(TEST vr.mirror_live)
    jah_fresh_home_fixture(vr.mirror_live.fresh_home vrMirrorLiveFreshHome "${CMAKE_CURRENT_BINARY_DIR}/vr-mirror-live-home" WARM LABELS "scripting;vr")
    set_property(TEST vr.mirror_live APPEND PROPERTY FIXTURES_REQUIRED vrMirrorLiveFreshHome)
endif()
if(TEST vr.upscale_target_sizes)
    jah_fresh_home_fixture(vr.upscale_target_sizes.fresh_home vrUpscaleSizesFreshHome "${CMAKE_CURRENT_BINARY_DIR}/vr-upscale-sizes-home" WARM LABELS "scripting;vr")
    set_property(TEST vr.upscale_target_sizes APPEND PROPERTY FIXTURES_REQUIRED vrUpscaleSizesFreshHome)
endif()
if(TEST vr.eye_radiance_stereo)
    jah_fresh_home_fixture(vr.eye_radiance_stereo.fresh_home vrEyeRadianceFreshHome "${CMAKE_CURRENT_BINARY_DIR}/vr-eye-radiance-home" WARM LABELS "scripting;vr")
    set_property(TEST vr.eye_radiance_stereo APPEND PROPERTY FIXTURES_REQUIRED vrEyeRadianceFreshHome)
endif()
