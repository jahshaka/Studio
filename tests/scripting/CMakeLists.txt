# Scripting engine tests (SCRIPTING_SPEC.md phase 0+).
#
# scripting.engine (archived: archive/tests/scripting) — unit test of the QJSEngine host: evaluation, error line
# numbers, console capture, undo-macro wrapping, registry metadata validation.
# Links ONLY the scripting core (no MainWindow, no engine): the core is designed
# to have zero Studio dependencies (ScriptHost carries std::function probes).
# Runs offscreen.
#
# The end-to-end --script suites (full app binary, engine up) live below as
# scripting.e2e.* — added in phase 1.
find_package(Qt6 REQUIRED COMPONENTS Widgets Qml)

# ---- end-to-end: the real app binary running --script (phase 1) ----
#
# HOME is redirected to a per-test scratch dir so the runs get a FRESH
# JahLibrary.db and projects folder and can never touch the user's live
# library. XAUTHORITY/DISPLAY are inherited from the session (the engine needs
# a reachable X display; XWayland on :0 in CI-like runs, lavapipe covers no-GPU).
#
# FRESH EVERY RUN, NOT ONLY THE FIRST (lane D6B-GATE-SHAPE; audit §9 H1): the row's
# command is `${JAH_FRESH_HOME} --warm <home> -- <app> --script …`, so the home is wiped
# before every run — library, store, projects, settings — while the shader caches stay
# warm (a cold cache is ~4 s a boot and its own measurement). The homes used to
# accumulate: 61 projects and a 220 MB store in e2e-home-full_surface, 1.1 GB in
# e2e-home-export_web, measured on the main tree.
# (add_script_e2e, the one-row-per-script helper, went with its last caller: every e2e script
# is a pool ARM since SUITE-POOL-1, and a row of its own is a hand-written add_test with its
# reason — TEST-TIER-1 deleted the dead function.)

# ---- THE RUN POLICY (SCRIPTING_LIVE_SPEC §3.1) --------------------------
#
# scripting.live — the script run with --script-live: the render loop DRAWS between the script's verbs (which the
# UI-thread engine could not do at all). Its "off" twin (the same script without the flag: it draws NOTHING between
# them) was archived by TEST-CUT-1 (archive/tests/scripting/).
set(_home ${CMAKE_CURRENT_BINARY_DIR}/e2e-home-live_feedback_live)
file(MAKE_DIRECTORY ${_home})
file(MAKE_DIRECTORY ${_home}/run)
jah_gpu_row(scripting.live CLASS app TIER low NEEDS NONE TEST_WINDOW
         COMMAND ${JAH_FRESH_HOME} --warm ${_home} --
                 $<TARGET_FILE:${CMAKE_PROJECT_NAME}>
                 --script ${CMAKE_CURRENT_SOURCE_DIR}/scripts/e2e_live_feedback.js --script-live
         WORKING_DIRECTORY ${_home}/run)
set_tests_properties(scripting.live PROPERTIES
    ENVIRONMENT "HOME=${_home};JAHSHAKA_DATA_ROOT=${_home}/.local/share/Jahshaka"
    LABELS "scripting"
    TIMEOUT 60)
jah_ship_row(scripting.live)   # THE SHIP SET (TEST-CUT-1)

# host.sync_getters — THE DOOR, COUNTED (ENGINE-UPGRADE-U3 stage 2): 600 editor frames — 300 driver ticks (--script-live,
# the owner's mode: one after each script frame) and 300 lockstep frames, an object moving and selected — make ZERO
# synchronous reads of the engine (engine.syncGetters: every getter that stays counts the host's
# calls; what the editor reads per frame is the published snapshot, what it set it keeps). A count, in frames.
set(_hsgHome ${CMAKE_CURRENT_BINARY_DIR}/e2e-home-host_sync_getters)
file(MAKE_DIRECTORY ${_hsgHome}/run)
jah_gpu_row(host.sync_getters CLASS app TIER low NEEDS NONE FRAMES 630
         NEEDS_WHY "a count of the host's synchronous engine entries, the capture inside the window is a subject, its picture no claim"
         COMMAND ${JAH_FRESH_HOME} --warm ${_hsgHome} --
                 $<TARGET_FILE:${CMAKE_PROJECT_NAME}>
                 --script ${CMAKE_CURRENT_SOURCE_DIR}/scripts/host_sync_getters.js --script-live
         WORKING_DIRECTORY ${_hsgHome}/run)
set_tests_properties(host.sync_getters PROPERTIES
    ENVIRONMENT "HOME=${_hsgHome};JAHSHAKA_DATA_ROOT=${_hsgHome}/.local/share/Jahshaka"
    LABELS "scripting"
    TIMEOUT 60)

# engine.descriptorIndexing (PHOTON-S1 a) — AN ARM OF pool.host_low (tests/sockets): the verb reads the device's reported
# and enabled descriptor-indexing bits and the driver's version as a result (scripts/engine_descriptor_indexing.js).
jah_pool_arm(host_low descriptor_indexing ${CMAKE_CURRENT_SOURCE_DIR}/scripts/engine_descriptor_indexing.js 1)

# host.error_door (archived: archive/tests/host) — THE HOST'S ERROR DOOR NEVER TOUCHES THE FRAME'S SINK (ENGINE-UPGRADE-U3 decision 44, D1): 300
# FREE-RUNNING driver frames (JAH_FREE_RUNNING=1) with every scene message refused (engine.arm messages.refuse) and
# one posted per frame, the error pump draining every tick; every refusal reaches it through the snapshot. A count,
# in frames (the race it guards is TSan's to see: the 47 arm).
set(_hedHome ${CMAKE_CURRENT_BINARY_DIR}/e2e-home-host_error_door)
file(MAKE_DIRECTORY ${_hedHome}/run)
jah_tsan_blocked(host.sync_getters )   # TSAN-GCC15-THREAD-REGISTRY under GCC and clang alike (U3 decision 49): the D1 proof is engine.error_door

# editor.drag_latency — A DRAG IN THE EDITOR IS ON SCREEN THE NEXT FRAME (ENGINE-UPGRADE-U3 stage 5's acceptance,
# decision 50): FREE-RUNNING (JAH_FREE_RUNNING=1), a translate drag through the real viewport path (editor.pointer on
# the gizmo's X arrow, 60 moves, the driver ticking between them): every move written by the gizmo, every tick's record
# drawn by the next frame the render thread began (none merged into the next tick's), zero synchronous engine reads.
set(_edlHome ${CMAKE_CURRENT_BINARY_DIR}/e2e-home-editor_drag_latency)
file(MAKE_DIRECTORY ${_edlHome}/run)
jah_gpu_row(editor.drag_latency CLASS app TIER low NEEDS NONE FRAMES 260
         COMMAND ${JAH_FRESH_HOME} --warm ${_edlHome} --
                 $<TARGET_FILE:${CMAKE_PROJECT_NAME}>
                 --script ${CMAKE_CURRENT_SOURCE_DIR}/scripts/editor_drag_latency.js --script-live
         WORKING_DIRECTORY ${_edlHome}/run)
set_tests_properties(editor.drag_latency PROPERTIES
    ENVIRONMENT "HOME=${_edlHome};JAHSHAKA_DATA_ROOT=${_edlHome}/.local/share/Jahshaka;JAH_FREE_RUNNING=1"
    LABELS "scripting"
    TIMEOUT 60)

jah_pool_arm(editor build_scene ${CMAKE_CURRENT_SOURCE_DIR}/scripts/e2e_build_scene.js 8)
# EDITOR_MULTISELECT_SPEC §5: the selection SET's semantics (primary, Ctrl
# toggle with topmost promotion, the owner's Shift range, the World root rule)
# and its EDITS (D5-reduced delete/duplicate/copy/paste, placement, fresh
# guids). Document verbs only -> --headless: no engine, no display.

jah_pool_arm(editor undo_macro ${CMAKE_CURRENT_SOURCE_DIR}/scripts/e2e_undo_macro.js 7)
# REFLECT-MODE-1 (PHOTON-7 stage 6): world.reflections - the scene property, one undo step, the refusals, the rows.
jah_pool_arm(editor world_reflections ${CMAKE_CURRENT_SOURCE_DIR}/scripts/e2e_world_reflections.js 9)
# SCENEGRAPH_SPEC §3 step 4: the v2 scene format's fragment pair
# (node.serialize/node.deserialize) and the persisted SCENE_STATIC override,
# driven through the verbs against the real database and a real save/reopen.
jah_pool_arm(editor fragments ${CMAKE_CURRENT_SOURCE_DIR}/scripts/e2e_fragments.js 3)

# material.live_roundtrip.author / .import / .restore — LIVE-PERSIST-1: ANY live graph material is a complete, persistent
# bundle. A cut-out (baked) + live-emissive (piece) graph material survives save -> reopen with its piece cache DELETED
# -> export -> import into an EMPTY library, one process a stage with scratch HOME/XDG_CACHE_HOME; the frames agree and
# the cut-out is visible (a solid control frame); deleted and restored, the graph comes back live.
# REBUILT TO ITS LAW (TEST-CUT-1; CLAUDE.md Testing: every row at most 60 s): the law is FIVE processes — a process
# boundary is what proves the bundle carries what a session held in memory — and each stage's frames are already a
# settle predicate (frame(): 30-frame steps until two probe readings agree), so nothing is cut: the one row (85 s,
# 2,342 frames) runs as a FIXTURE CHAIN of three, in its old order on its old data — author (author + reopen and its
# export) -> import (into an empty library, the four frames compared) -> restore (drop, the catalog put back, restore).
# Measured once each (2026-10-20, solo, the card lock held): author 39.3 s / 1,135 frames, import 21.2 s / 1,084,
# restore 12.5 s / 92. TIMEOUT max(6 x the solo run, the 120 s floor), rounded up.
foreach(_row author import restore)
    jah_gpu_row(material.live_roundtrip.${_row} CLASS app TIER epic NEEDS photon
             COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/scripts/material_live_roundtrip.sh $<TARGET_FILE:${CMAKE_PROJECT_NAME}>
                     ${CMAKE_CURRENT_SOURCE_DIR}/scripts/material_live_roundtrip.js.in
                     ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/cutout_checker.png
                     ${CMAKE_CURRENT_BINARY_DIR}/material-live-roundtrip ${_row}
             WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
endforeach()
set_tests_properties(material.live_roundtrip.author PROPERTIES LABELS "scripting" TIMEOUT 60
    FIXTURES_SETUP material_live_roundtrip_author)
set_tests_properties(material.live_roundtrip.import PROPERTIES LABELS "scripting" TIMEOUT 60
    FIXTURES_SETUP material_live_roundtrip_import
    FIXTURES_REQUIRED material_live_roundtrip_author DEPENDS material.live_roundtrip.author)
set_tests_properties(material.live_roundtrip.restore PROPERTIES LABELS "scripting" TIMEOUT 60
    FIXTURES_REQUIRED "material_live_roundtrip_author;material_live_roundtrip_import"
    DEPENDS "material.live_roundtrip.author;material.live_roundtrip.import")
# scripting.e2e.editor_controls.timing — the per-selection 11 ms frame bar, stage-close (lane
# D6B-GATE-SHAPE; audit §5 F17 FIX-TIME): a generated copy of the script with the bar armed
# (jah_timing_script), its own home WIPED IN THE ROW (fresh_home.sh --warm, the shared shader cache linked in: the
# home survived every run before TOOLING-7 — source.testing_rules R12), quiet box, the GPU-timing lock.
set(_ect_home ${CMAKE_CURRENT_BINARY_DIR}/e2e-home-editor_controls-timing)
file(MAKE_DIRECTORY ${_ect_home}/run)
jah_timing_script(${CMAKE_CURRENT_SOURCE_DIR}/scripts/e2e_editor_controls.js
                  ${CMAKE_CURRENT_BINARY_DIR}/e2e_editor_controls.timing.js)
jah_gpu_exclusive_test(NAME scripting.e2e.editor_controls.timing CLASS app TIER document   RUN_TIMEOUT 60
    COMMAND sh "${JAH_FRESH_HOME}" --warm "${_ect_home}" --
            $<TARGET_FILE:${CMAKE_PROJECT_NAME}> --script ${CMAKE_CURRENT_BINARY_DIR}/e2e_editor_controls.timing.js
    WORKING_DIRECTORY ${_ect_home}/run)
set_tests_properties(scripting.e2e.editor_controls.timing PROPERTIES
    ENVIRONMENT "HOME=${_ect_home};JAHSHAKA_DATA_ROOT=${_ect_home}/.local/share/Jahshaka"
    LABELS "scripting;measure")

# gi_verbs.offscreen_contract — D4-PHOTON-TIERS §2.2: the declared offscreen picture table
# (world.tierTable().offscreen) held against the renderer on Showroom at High — the scene-grade
# screenshot runs the tier's gather and traced reflections, the plain grade (declared lower)
# runs neither. A pixel claim, in the Epic pool.
set(JAH_OFFSCREEN_SHOWROOM "${CMAKE_SOURCE_DIR}/scenes/Showroom.zip")
# gi_verbs.planar_records — PLANAR-RECORDS-1: the hit decode's list on the Mirror Room at Epic
# and on a planar mirror floor under 30 movers — no record dropped, the counts printed.
set(JAH_PLANAR_RECORDS_MIRROR "${CMAKE_SOURCE_DIR}/scenes/Mirror Room.zip")

set(_texmiss_home ${CMAKE_CURRENT_BINARY_DIR}/e2e-home-texture_missing)
file(MAKE_DIRECTORY ${_texmiss_home}/run)
set(_arriving_home ${CMAKE_CURRENT_BINARY_DIR}/e2e-home-arriving_line)
file(MAKE_DIRECTORY ${_arriving_home}/run)
# scripting.e2e.pump_defer (archived: archive/tests/scripting) — a UI-thread operation's pump delivers no other work
# (STUDIO-D1 fix round; services/uithreadwait.h). Arm 1, in-process: an MCP
# request landing in a real operation's pump with no MCP dispatch running is
# deferred, then answered. Arm 2, the app: two MCP clients, B asking while A's
# imports run is answered after A, and A is never held by a nested
# waitForScriptIdle (its 30 s ceiling).
# Arm 1 (DBUILD-FIX-1) runs the REAL McpServer in-process inside a REAL UiThreadWait operation (the
# deferral door no MCP client can reach: mBusy orders two clients whatever the pump does), so the
# server and its log are linked here; its tools are stubbed in the test (the request is a ping).
find_package(Qt6 REQUIRED COMPONENTS HttpServer Concurrent Widgets)
set(_pumpdefer_home ${CMAKE_CURRENT_BINARY_DIR}/e2e-home-pump_defer)
file(MAKE_DIRECTORY ${_pumpdefer_home}/run)
# THE ENVIRONMENT LANDS AS ONE SET (PHOTON-SKY-TRANSIENT-1): the first frame
# after a sky power change, a sun move, a sky type change either way and the
# cloud layer on/off equals the frame after it within 2/255 — the change frame
# used to sample a reflection cube nothing had written, with the SH one host
# push behind it — and, with the Photon chain on, the picture settled after a
# haze change equals the one settled a frame later (no part of the change lands
# behind it: the sun's tint once did, PHOTON-7 stage 7). Engine UP (a picture);
# the home is WIPED first, so no cached shader or face stands between a change
# and its first frame. THE STARTUP SET IS SEEDED, THE ARMS COMPILE COLD (URGENT #139, the lead's ruling (A), 2026-11-02:
# the row ran 51.9 s and timed out at 60.6-60.7 s - 33.7 s of it the cold boot, 27.3 s the startup shader build's 307
# compiles, which no assertion reads): the wiped home is seeded with THIS TIER's STARTUP SEED (a boot-and-quit cache,
# test_async_after_open.cpp's seed code - the second instance, at this row's TIER/NEEDS - keyed on the tree's shader key,
# the Studio build the app's global pass keys on, and the tier; irisgl/tests/support/fresh_home.sh --seed: linked, never
# promoted), so the boot compiles 0 and SKIPS the global pass (the lead's ruling (A'): one seed boot a Studio commit, in
# the warm-up's cold-on - never inside this row), while every change's own shaders still compile at the change - the
# subject - and the script ASSERTS it all: 0 startup compiles, clouds_on and the chain's switch > 0 (a startup set that
# grew to hold them reds the row, never a silent pass).
jah_gpu_row(scripting.e2e.sky_swap_transient.seed CLASS app TIER epic NEEDS photon
         COLD "this tier's startup seed is a cache keyed on the shaders and the Studio build that only its own boot may make"
         COMMAND $<TARGET_FILE:test_async_after_open> --seed --seed-dir e2e-sky-swap-transient-seed
         WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(scripting.e2e.sky_swap_transient.seed PROPERTIES TIMEOUT 60 LABELS "scripting"
    FIXTURES_SETUP skySwapTransientSeed)
set(_sstHome ${CMAKE_CURRENT_BINARY_DIR}/e2e-home-sky_swap_transient)
jah_fresh_home_fixture(scripting.e2e.sky_swap_transient.fresh_home skySwapTransientFreshHome "${_sstHome}"
    ARGS --seed ${CMAKE_CURRENT_BINARY_DIR}/e2e-sky-swap-transient-seed/shadercache LABELS "scripting")
set_tests_properties(scripting.e2e.sky_swap_transient.fresh_home PROPERTIES FIXTURES_REQUIRED skySwapTransientSeed)
jah_gpu_row(scripting.e2e.sky_swap_transient CLASS app TIER epic NEEDS photon
         COMMAND $<TARGET_FILE:${CMAKE_PROJECT_NAME}> --script
                 ${CMAKE_CURRENT_SOURCE_DIR}/scripts/e2e_sky_swap_transient.js
         WORKING_DIRECTORY ${_sstHome}/run)
set_tests_properties(scripting.e2e.sky_swap_transient PROPERTIES
    # (THE DRIVER'S CACHE STAYS THE USER'S: the wiped home is the APP's shader cache, the subject; the NVIDIA driver's
    # layer below it was warm when the row was priced, until its 1 GiB cap filled on 10-20 - URGENT #91. The driver
    # appends GLCache to this path.)
    ENVIRONMENT "HOME=${_sstHome};JAHSHAKA_DATA_ROOT=${_sstHome}/.local/share/Jahshaka;__GL_SHADER_DISK_CACHE_PATH=$ENV{HOME}/.cache/nvidia"
    FIXTURES_REQUIRED skySwapTransientFreshHome
    LABELS "scripting" TIMEOUT 60
    # the cold change is the subject (above): its root boots on the startup seed, never the shared warm cache - source.testing_rules R13
    JAHSHAKA_COLD_BY_SUBJECT TRUE)

# phase 2: full surface (assets/materials/graph/world). The script needs real
# repo paths (a mesh to import, a shipped .effect) — configured in.
set(SOURCE_DIR ${CMAKE_SOURCE_DIR})

# AI_SURFACE_PROGRAM_SPEC lane D #14: node.physics / node.physicsInfo — the last
# UI-with-no-verb domain. Every scalar and both enums round-trip, every refusal
# is loud, the values survive a reopen, AND the settings reach Bullet (two
# identical spheres, one made dynamic and one static by the verb, simulated in
# the same world — one falls, one does not). ENGINE UP, not --headless: the
# physics stepper lives in the engine viewport's syncFrame and the headless
# stand-in's startPhysicsSimulation is an empty override.
jah_pool_arm(editor physics ${CMAKE_CURRENT_SOURCE_DIR}/scripts/e2e_physics.js 7)
# scripting.e2e.save_during_play — a save during Play writes the EDITED scene (STUDIO-HYGIENE-1): a body stepped,
# saved or closed mid-fall under the editor's run, the Player's run, both at once, Simulate, and Simulate then Play,
# reopened at its edit pose exactly; a node added during Play keeps the scene unsaved (e2e_save_during_play.js).
jah_pool_arm(editor save_during_play ${CMAKE_CURRENT_SOURCE_DIR}/scripts/e2e_save_during_play.js 4)   # 3.96 s solo in pool.editor (2026-11-21)

# Video assets (ASSET_MEDIA_SPEC §1): importFile(mp4) → Video row + frame-grab
# thumbnail + probed metadata block. Qt Multimedia's ffmpeg backend decodes
# with no display (verified under QT_QPA_PLATFORM=offscreen), so this runs
# --headless like the drawers/metadata suites.
configure_file(scripts/e2e_video.js.in ${CMAKE_CURRENT_BINARY_DIR}/e2e_video.js @ONLY)

# Relocatable store root (ASSET_PIPELINE_SPEC §3.1.1/§3.1.2 phase 1):
# storeRoot/setStoreRoot/storeStatus round-trip — Move Store copy-verify-flip
# with the old tree retained, offline mode (catalog usable, byte actions fail
# cleanly), Use Existing sanity check + force, reset to default. Document
# verbs only -> --headless. The script resets assets/storeRoot on exit
# (jahsettings.ini beside the binary is shared across this build dir's
# suites).
set(_home ${CMAKE_CURRENT_BINARY_DIR}/e2e-home-store_root)
set(STORE_MOVE_TARGET ${_home}/store-moved)
set(STORE_EMPTY_TARGET ${_home}/store-empty)
set(STAMP e2e)

# IMAGE_PLANE_SPEC option A: scene.addImagePlane — aspect-correct plane
# (long side 1 m), camera-facing at creation, image as baseColorMap
# (roughness 1 / metallic 0, alpha images blend), dependency row. Engine up
# (no --headless): the camera-facing assertion reads editor.camera(), an
# engine verb. Fixture paths configured in.
configure_file(scripts/e2e_image_plane.js.in ${CMAKE_CURRENT_BINARY_DIR}/e2e_image_plane.js @ONLY)
jah_pool_arm(editor image_plane ${CMAKE_CURRENT_BINARY_DIR}/e2e_image_plane.js 1)

# Plan item 15c: SHIPPED ASSETS THROUGH THE CAS. The default ground's tile, the
# default particle image, a material preset's maps and a sky preset's faces are
# pinned library textures saved by guid (one row per library), and nothing
# copies a shipped file into a project folder or the working directory. The
# wrapper runs the document half (--headless), the rigged-model arm (a placed
# rig keeps its clips after its source file is gone — the one real consumer the
# deleted by-name lookup had) and then sweeps the disk.
set(_home ${CMAKE_CURRENT_BINARY_DIR}/e2e-home-shipped_assets)
file(MAKE_DIRECTORY ${_home}/run)

# scripting.e2e.clip_ref — a skeletal clip is referenced by its ASSET GUID
# (CLIP-REF-1): an avatar with embedded clips + a loaded clip and a placed model
# with its own clip keep every clip, with zero issues, across save -> switch ->
# reopen (twice) with the projects outside the data root, and again from a
# COPY of the data root opened with --data-root. Two --headless processes.
set(_home ${CMAKE_CURRENT_BINARY_DIR}/e2e-home-clip_ref)
file(MAKE_DIRECTORY ${_home}/run)
add_test(NAME scripting.e2e.clip_ref
         COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/clip_ref.sh
                 $<TARGET_FILE:${CMAKE_PROJECT_NAME}>
                 ${CMAKE_SOURCE_DIR}/tests/avatar/fixtures/rig2.glb
                 ${CMAKE_SOURCE_DIR}/tests/avatar/fixtures/rig2_walk_anim.glb
                 ${CMAKE_SOURCE_DIR}/irisgl/tests/skeletal/fixtures/mixamo_tpose.fbx
                 ${CMAKE_CURRENT_SOURCE_DIR}/scripts/e2e_clip_ref.js
         WORKING_DIRECTORY ${_home}/run)
set_tests_properties(scripting.e2e.clip_ref PROPERTIES
    JAHSHAKA_HEADLESS TRUE   # clip_ref.sh runs the app --headless only: the NULL render system (testing_rules R13)
    ENVIRONMENT "HOME=${_home};JAHSHAKA_DATA_ROOT=${_home}/.local/share/Jahshaka"
    LABELS "scripting"
    TIMEOUT 60)   # two processes: 98 s measured on a cold shader cache, 8 s warm

# scripting.e2e.tex_ref — a texture is referenced by its ASSET GUID (TEX-REF-1):
# a cube's maps bound from a file and by guid, an imported textured model and an
# emitter's image keep their assets, with zero issues, across save -> switch ->
# reopen (twice) with the projects outside the data root; again from a COPY of the
# data root (--data-root); and a THIRD copy with one map's object deleted raises
# texture.missing and keeps writing the same guid. Three --headless processes.
set(_home ${CMAKE_CURRENT_BINARY_DIR}/e2e-home-tex_ref)
file(MAKE_DIRECTORY ${_home}/run)
add_test(NAME scripting.e2e.tex_ref
         COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/tex_ref.sh
                 $<TARGET_FILE:${CMAKE_PROJECT_NAME}>
                 ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/implane_wide.png
                 ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/implane_tall.png
                 ${CMAKE_SOURCE_DIR}/tests/importer/fixtures/textured_pbr_quad.glb
                 ${CMAKE_CURRENT_SOURCE_DIR}/scripts/e2e_tex_ref.js
         WORKING_DIRECTORY ${_home}/run)
set_tests_properties(scripting.e2e.tex_ref PROPERTIES
    JAHSHAKA_HEADLESS TRUE   # tex_ref.sh runs the app --headless only: the NULL render system (testing_rules R13)
    ENVIRONMENT "HOME=${_home};JAHSHAKA_DATA_ROOT=${_home}/.local/share/Jahshaka"
    LABELS "scripting"
    TIMEOUT 60)   # three processes, like clip_ref's two (98 s cold, 8 s warm)

# scripting.e2e.perf_capture_frames — THE CAPTURE WINDOW IS COUNTED IN FRAMES
# (PERF-CAPTURE-SCRIPT-1, lane FENCE-1). Two halves like perf.capture_bundle (archived: archive/tests/perf):
# the app records, the shell half reads frames.jsonl and machine.json, because
# "exactly 60 records" is a line count and not a counter the app reports about
# itself. JAHSHAKA_PERF_ROOT: `out` is confined to the capture root, so the
# suite says where its own root is.
set(_home ${CMAKE_CURRENT_BINARY_DIR}/e2e-home-perf_capture_frames)
file(MAKE_DIRECTORY ${_home}/run)
set(JAH_TEST_BUNDLE ${_home}/perf/bundle)
configure_file(scripts/e2e_perf_capture_frames.js.in
               ${CMAKE_CURRENT_BINARY_DIR}/e2e_perf_capture_frames.js @ONLY)
jah_gpu_row(scripting.e2e.perf_capture_frames WARM_HOME "${CMAKE_CURRENT_BINARY_DIR}/e2e-home-perf_capture_frames" CLASS app TIER low NEEDS NONE NEEDS_WHY "the capture window is counted in frames, giStatus is a recorded field (no GI claim)"
         COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/perf_capture_frames.sh
                 $<TARGET_FILE:${CMAKE_PROJECT_NAME}>
                 ${CMAKE_CURRENT_BINARY_DIR}/e2e_perf_capture_frames.js
                 ${JAH_TEST_BUNDLE}
         WORKING_DIRECTORY ${_home}/run)
set_tests_properties(scripting.e2e.perf_capture_frames PROPERTIES
    ENVIRONMENT "HOME=${_home};JAHSHAKA_DATA_ROOT=${_home}/.local/share/Jahshaka;JAHSHAKA_PERF_ROOT=${_home}/perf"
    LABELS "scripting"
    TIMEOUT 60)

# assets_import.bundle_export_{texture,material,pack,sky} — JAF-EXPORTS-1: the Assets tray's exports
# are the share file (assets.exportBundle, one entry or a pack); each kind's file re-imports into
# an emptied library with its members, and a cube wearing the landed material samples the
# fixture's own texel. One template, configured per kind. Engine up.
foreach(BUNDLE_KIND texture material pack sky)
    configure_file(scripts/e2e_bundle_export.js.in ${CMAKE_CURRENT_BINARY_DIR}/e2e_bundle_export_${BUNDLE_KIND}.js @ONLY)
endforeach()

# The home is WIPED before every run: which ROW a picture answers depends on
# which rows already hold those bytes (the by-content dedup), so the cases are
# only meaningful on a library that has never seen them.
set(_home ${CMAKE_CURRENT_BINARY_DIR}/e2e-home-assets_scope)
file(MAKE_DIRECTORY ${_home}/run)

# scripting.e2e.thumbnails_order (archived: archive/tests/scripting) — THE OWNER'S ORDER (THUMBS-1, 2026-09-18).
# A material thumbnail FIRST, a model import SECOND: the renderer named its
# offscreen View with a fixed string and a second instance could not create it,
# so every model imported after the session's first material/shader thumbnail
# stored a NULL image and said nothing ("View 'thumbs' already exists" in the
# owner's log, and a Qt null-pixmap warning where the tile should have been).
# Also pins every type's rebuild in one process (object, material, shader,
# AVATAR — which had no branch at all), the EDITOR TRAY's import (which never
# asked for a model thumbnail) and the bulk repair for rows already grey.
# Engine up (no --headless): every assertion is about a render.
set(SOURCE_DIR ${CMAKE_SOURCE_DIR})
set(_home ${CMAKE_CURRENT_BINARY_DIR}/e2e-home-thumbnails_order)
# A VIRGIN LIBRARY: the run counts what a sweep finds and which rows a tray
# import added, and a home carried over from the last run answers both with
# yesterday's assets.
file(MAKE_DIRECTORY ${_home}/run)

# scripting.e2e.import_dialog — THE IMPORT DIALOG, DRIVEN
# (SPECS/IMPORT_DIALOG_SPEC.md §8/§9). ui.import_dialog (archived: archive/tests/ui) pins the record the
# widgets produce and scripting.e2e.import_settings pins the verbs; this pins
# the JOIN — the dialog's own OK button, on a real library asset, re-bakes it,
# the open scene follows at scale 1, and the record it writes is byte-identical
# to the one the verb writes. Needs the editor window (app.dialog) -> no
# --headless.
set(SOURCE_DIR ${CMAKE_SOURCE_DIR})

# THE LOOKS STACK (POST_LOOKS_SPEC.md §4.1): the catalogue, the six verbs, the
# one-instance-per-look rule, clamping, undo and the save/open round trip. The
# pixel half of the program is the looks.engine suite; these are all document
# verbs -> --headless.

# DISPLAY-FREE, ENFORCED (SPECS/SCENEGRAPH_SPEC.md §3b). Every `--headless`
# script run boots the NULL render system now: no display connection, no driver,
# no window. These entries are therefore run with DISPLAY and WAYLAND_DISPLAY
# REMOVED, which is what turns "document verbs only" from a comment into a test.
# The suites NOT listed here (full_surface, samples, image_plane, import_render,
# shader_thumbnail, avatar, skinning, physics, particles, …) render pixels and
# keep their display requirement, honestly and permanently.

# The DEFAULT AVATAR fixture's contract: beta_mannequin.dae (generated by
# tests/avatar from the shipped Skeletal Animation sample — Mixamo Beta, full
# bare-named Mixamo skeleton, baked clip STRIPPED) imports, spawns, resolves
# its skeleton (the positive complement of sockets.e2e's rig2 fail-soft), kept
# its cm unit scale, and is NEUTRAL — zero clips, zero roles, empty machine.
# Document verbs only -> --headless. The path is set here explicitly (not via
# the tests/avatar cache var) because tests/avatar configures AFTER this dir.
set(JAHSHAKA_MANNEQUIN_DAE "${CMAKE_BINARY_DIR}/tests/avatar/fixtures/beta_mannequin.dae")

# The Avatar module AS VERBS (verb-coverage audit F15) plus avatar.loadClip
# (F5): spawn -> possess -> setMovement clamping -> setLocomotionAsset's six
# refusal classes -> locomotionState -> loadClip, and the save + reopen that
# proves a loaded clip is a real project asset rather than a path on the
# author's disk. Both fixtures are generated by tests/avatar (which configures
# AFTER this dir, so the paths are spelled out here exactly as the mannequin
# suite's is).
set(JAHSHAKA_BETA_WALK_DAE "${CMAKE_BINARY_DIR}/tests/avatar/fixtures/beta_walk.dae")

# ONE ASSET IN THE EDITOR (smoke S9, owner rule 2026-09-11): the tray collapse
# (assets.list({tray:true})), the placement of repeated adds, the outliner's
# one-row-per-asset rule (editor.outlinerRows) and the clip-reuse rule, all as
# VERBS — the same ones the tray, the viewport drop and the Avatar page call.
# Fixtures come from tests/avatar (which configures AFTER this dir, so the paths
# are spelled out exactly as the mannequin suite's are).
set(JAHSHAKA_MANNEQUIN_DAE "${CMAKE_BINARY_DIR}/tests/avatar/fixtures/beta_mannequin.dae")
set(JAHSHAKA_BETA_WALK_DAE "${CMAKE_BINARY_DIR}/tests/avatar/fixtures/beta_walk.dae")
configure_file(scripts/e2e_one_asset.js.in ${CMAKE_CURRENT_BINARY_DIR}/e2e_one_asset.js @ONLY)
# A FRESH home per run: this suite asserts ABSOLUTE row counts ("one tray row",
# "one animation row"), and a home that persists across gates accumulates a
# second copy of everything.
set(_home ${CMAKE_CURRENT_BINARY_DIR}/e2e-home-one_asset)
jah_fresh_home_fixture(scripting.e2e.one_asset.fresh_home one_asset_home "${_home}" LABELS "scripting")   # NULL render system (--headless): no shader cache - no warm-up product (TEST-STREAMLINE-1 1b)
file(MAKE_DIRECTORY ${_home}/run)
add_test(NAME scripting.e2e.one_asset
         COMMAND $<TARGET_FILE:${CMAKE_PROJECT_NAME}> --script ${CMAKE_CURRENT_BINARY_DIR}/e2e_one_asset.js --headless
         WORKING_DIRECTORY ${_home}/run)
set_tests_properties(scripting.e2e.one_asset PROPERTIES
    ENVIRONMENT "HOME=${_home};JAHSHAKA_DATA_ROOT=${_home}/.local/share/Jahshaka"
    FIXTURES_REQUIRED one_asset_home
    LABELS "scripting"
    TIMEOUT 60)

# scripting.e2e.tray_panel — the asset tray shows EVERY ASSET A SCENE USES,
# once (owner 2026-09-12, lane L13): the tray PANEL (editor.trayAssets reads
# the widget) against assets.list({tray:true}) after verb pins and uses, and
# each shipped sample's tray against the scene's asset closure read off the
# document. Engine-up — the tray is a widget — so it needs the rig's display.
# AN ARM OF pool.editor (TEST-COST-1 B1): its exact tile sets are each of ITS OWN projects' (a fresh project, the
# samples it imports - no other arm of the pool imports a sample), so the pool's shared home changes none of them.
configure_file(scripts/e2e_tray_panel.js.in ${CMAKE_CURRENT_BINARY_DIR}/e2e_tray_panel.js @ONLY)
jah_pool_arm(editor tray_panel ${CMAKE_CURRENT_BINARY_DIR}/e2e_tray_panel.js 8)   # 7062 ms in the pool (2026-12-08)

# gi.one_writer — ONE WRITER PER VOXEL VOLUME (PHOTON-WRITER-1): a drag and a
# lamp moving while the camera walks, on Showroom, read against the engine's
# own books (world.giStatus's chainInjectionRefusals / chainInjectionsPeakFrame).
# A FRESH home per run (the sample is imported).
set(JAH_ONE_WRITER_SHOWROOM "${CMAKE_SOURCE_DIR}/scenes/Showroom.zip")
configure_file(scripts/gi_one_writer.js.in ${CMAKE_CURRENT_BINARY_DIR}/gi_one_writer.js @ONLY)
set(_home ${CMAKE_CURRENT_BINARY_DIR}/e2e-home-one_writer)
# THE HOME VIRGIN, THE SHADER CACHE WARM (PHOTON-7 stage 11, the lead's ruling): the row's law is the one-writer rule,
# not a cold boot (COLD-BOOT's rows own that) - cold, it compiled 113 shaders in 21.8 s of its 60 and timed out once a
# fork bump grew every PBS permutation (the glint's table).
jah_fresh_home_fixture(gi.one_writer.fresh_home one_writer_home "${_home}" WARM LABELS scripting)
file(MAKE_DIRECTORY ${_home}/run)
jah_host_args(gi.one_writer _host)   # (the headless host's command once block B switches it on: TEST-STREAMLINE-1 3a)
jah_gpu_row(gi.one_writer WARM_HOME "${_home}" CLASS app TIER epic NEEDS photon
         COMMAND $<TARGET_FILE:${CMAKE_PROJECT_NAME}> --script ${CMAKE_CURRENT_BINARY_DIR}/gi_one_writer.js ${_host}
         WORKING_DIRECTORY ${_home}/run)
# STAGE-CLOSE (TESTING-SPEED-B2; SPECS/TESTING_SPEED_ROWS.md MOVE): the ship and the stage close only.
set_tests_properties(gi.one_writer PROPERTIES
    ENVIRONMENT "HOME=${_home};JAHSHAKA_DATA_ROOT=${_home}/.local/share/Jahshaka"
    FIXTURES_REQUIRED one_writer_home
    LABELS "scripting"
    TIMEOUT 60)

# gi.chain_converge_scenes (archived: archive/tests/gi) — ONE AT-REST SWEEP IS THE CHAIN'S FIXED POINT on the
# default scene and Showroom at High (PHOTON-WRITER-1 SWEEPS-3; the room half is
# gi.chain_converge (archived: archive/tests/gi)): from a perturbed history a second sweep changes no byte of
# any cascade's light (world.giVoxelStats's lightDigest). Fresh home per run.
# STAGE-CLOSE (lane D6B-GATE-SHAPE; audit §3c, verdict STAGE-CLOSE): 80 s for the claim gi.chain_converge (archived: archive/tests/gi)
# (9 s) holds at every push; an engine change still selects it in its own scoped gate.
set(JAH_CONVERGE_SHOWROOM "${CMAKE_SOURCE_DIR}/scenes/Showroom.zip")
set(_home ${CMAKE_CURRENT_BINARY_DIR}/e2e-home-chain_converge_scenes)
file(MAKE_DIRECTORY ${_home}/run)

# ANIMATION CLIPS AS A LIBRARY TYPE (ModelTypes::Animation): the import that
# used to be refused with a wrong message, the type-filtered listing, the
# avatar consumers (loadClip by asset guid, avatar.animations) and the archive.
#
# TWO tests, because PROJECT PORTABILITY cannot be proved inside one library:
# the first exports an archive into a shared directory, the second imports it
# in a FRESH HOME whose library is empty and reads the clip table back out of
# the transported bytes. ctest fixtures order them.
#
# Fixtures come from tests/avatar (which configures AFTER this dir, so the
# paths are spelled out exactly as the mannequin suite's are).
set(JAHSHAKA_MANNEQUIN_DAE "${CMAKE_BINARY_DIR}/tests/avatar/fixtures/beta_mannequin.dae")
set(JAHSHAKA_BETA_WALK_DAE "${CMAKE_BINARY_DIR}/tests/avatar/fixtures/beta_walk.dae")
set(JAHSHAKA_ANIMATION_ARCHIVE "${CMAKE_CURRENT_BINARY_DIR}/animation_assets_export/clips.zip")
file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/animation_assets_export")
# A FRESH home per run for BOTH halves (the mcp.e2e.fresh_home pattern): these
# two assert on absolute row counts — "one animation asset", "an EMPTY library"
# — and a home that persists across gates accumulates a second copy of
# everything, so the suite would go red on nothing.
set(_home ${CMAKE_CURRENT_BINARY_DIR}/e2e-home-animation_assets)
file(MAKE_DIRECTORY ${_home}/run)

set(_home ${CMAKE_CURRENT_BINARY_DIR}/e2e-home-animation_assets_import)
file(MAKE_DIRECTORY ${_home}/run)

jah_no_display(
    scripting.e2e.clip_ref
    scripting.e2e.tex_ref)

# scripting.e2e.avatar_assets — AVATAR_ASSET_SPEC §9 gate T14.
#
# The owner's whole story in one run, as VERBS: import a rigged model, mint an
# avatar asset from it, publish a library version, add it to a project (a PIN,
# not a copy), spawn a LINKED instance, edit the PROJECT's version and watch
# the instance follow without a reopen, save + reopen the scene, and publish
# the project's version back to the library.
#
# --headless: every verb here is Needs::Document — the definition, the pins,
# the scene edits and the spawn all run on the NULL render system, so this
# whole model is provable with no GPU and no display.
#
# The fixture pair is generated by tests/avatar (which configures AFTER this
# directory, so the paths are spelled out exactly as the other avatar suites
# spell them).
set(JAHSHAKA_BETA_WALK_DAE "${CMAKE_BINARY_DIR}/tests/avatar/fixtures/beta_walk.dae")
set(JAHSHAKA_MANNEQUIN_DAE "${CMAKE_BINARY_DIR}/tests/avatar/fixtures/beta_mannequin.dae")

# --- multi-selection (EDITOR_MULTISELECT_SPEC §5) ---------------------------
# Both are document-only, so they run --headless (offscreen platform, NULL
# render system, DISPLAY unset) — the selection set, its verbs and its edits
# never touch a pixel.
# node.rename (plan item 15): the sibling-unique copy rule and ONE recorded undo
# step per rename; the undo itself is asserted in mcp.e2e (a --script run's
# macro never closes). Document verbs only -> --headless.

foreach(_ms multiselect multiselect_edit)
endforeach()

# scripting.e2e.ogre_ports (archived: archive/tests/scripting) — THE PORTS (SPECS/OGRE_SAMPLES_TAB_SPEC.md §3): the
# archives the Ogre-Samples tab's tiles open, imported into a VIRGIN home,
# opened, rendered and measured. ogre_samples above is the verb half (the
# inventory and the launch refusal); this is the content half.
#
# ENGINE-UP and display-bound, unlike its sibling: a port that imports but does
# not render is exactly the failure this has to catch. A virgin HOME per run
# for the same reason samples.cleanstart has one — the import step must be an
# import and not a re-import.
#
# ONE PROCESS FOR ALL THREE ports: they share a base scene and a harness, so
# back-to-back imports into one library is also the cross-archive dedup case,
# at a third of the launches.
set(_home ${CMAKE_CURRENT_BINARY_DIR}/e2e-home-ogre_ports)

# --- THE DEEP CLIPBOARD (SPECS/CLIPBOARD_SPEC.md P0 + P1) --------------------
#
# clipboard        the payload and the paste: one self-identifying TEXT envelope
#                  on the system clipboard, fresh guids + the Cube->Cube2 rule,
#                  cut, the editor.* aliases onto the same clipboard, and the
#                  tolerance rules (an unknown item kind is skipped with a
#                  reason; junk is refused without clobbering the payload).
# clipboard_xproject  the CLOSURE and its RESOLUTION: a textured cube copied in
#                  project A and pasted into project B pins the texture as a
#                  binding; a payload rewritten in JavaScript to carry only the
#                  content id still resolves out of this machine's store
#                  (§3.4 step 3); an unfindable oid is MISSING, the item that
#                  needs it is refused, and allowMissing opts into Unreal's
#                  paste-with-holes.
# clipboard_assets library TILES: the row + its bytes travel, and pasting into a
#                  library that does not know the guid registers it UNDER THAT
#                  GUID (identity, invariant I1) — idempotently.
#
# All three are document verbs only -> --headless, no display, no GPU.
foreach(_clip clipboard_xproject clipboard_assets)
    configure_file(scripts/e2e_${_clip}.js.in ${CMAKE_CURRENT_BINARY_DIR}/e2e_${_clip}.js @ONLY)
endforeach()
# doc_assets.hold_refused — assets.holdBakes refuses in a process with no test tier (this pool has none).
foreach(_clip clipboard_xproject clipboard_assets)
endforeach()

# scripting.e2e.clipboard_budget — THE COPY UNDER THE INLINE BUDGET (STAGE-CLOSE-TRIAGE-1 rounds 7-8):
# a row's node tree is never budgeted (a 600-part model copies under a 64 KB budget, its file by
# reference, and pastes into a foreign library with the source's node count); a budget under its
# 64 KB floor refuses copy and cut with that reason (nothing deleted). A ROW of its own, not a
# doc_assets arm: the budget is a SETTING the process reads from its data root's jahsettings.ini,
# seeded per process by the shell half. Three --headless processes.
set(_cbud_home ${CMAKE_CURRENT_BINARY_DIR}/e2e-home-clipboard_budget)
file(MAKE_DIRECTORY ${_cbud_home}/run)
# THE COMMAND: the one fresh-home implementation wipes the home every run (no hand-kept rm list), and
# `--headless` stands VISIBLY on the command line (gate-scope reads a row as a headless script from its
# command; every one of the script's three processes is --headless, the flag forwarded to each) — so
# a change to the copy, the floor or the paste selects this row (read 8 F1).
add_test(NAME scripting.e2e.clipboard_budget
         COMMAND sh "${JAH_FRESH_HOME}" "${_cbud_home}" --   # (no --warm: --headless is the NULL render system, no shader cache)
                 bash ${CMAKE_CURRENT_SOURCE_DIR}/clipboard_budget.sh $<TARGET_FILE:${CMAKE_PROJECT_NAME}> --headless
                 ${CMAKE_CURRENT_SOURCE_DIR}/scripts/e2e_clipboard_budget.js
         WORKING_DIRECTORY ${_cbud_home}/run)
set_tests_properties(scripting.e2e.clipboard_budget PROPERTIES
    ENVIRONMENT "HOME=${_cbud_home}"
    LABELS "scripting"
    # TIMEOUT 60 (URGENT #48: was 120): the policy's floor (tests/CMakeLists.txt) — 6x the measured 13.35 s (n=4, 13.33-13.86 s,
    # 2026-10-11, three processes, solo on :72, the gate slot free) is 80 s, under it.
    TIMEOUT 60)
set_property(TEST scripting.e2e.clipboard_budget APPEND PROPERTY ENVIRONMENT_MODIFICATION
             "JAHSHAKA_DATA_ROOT=unset:")
jah_no_display(scripting.e2e.clipboard_budget)

# THE DUAL IMAGE ON A CURVED MIRROR (lane SSR-2; the owner's push #35 smoke).
# The script's own header says why this lives here and not in tests/ssr: the
# defect needs a parallax-corrected PROBE GRID whose answer disagrees with the
# screen's, and every fixture in the engine suite falls back to the same
# analytic sky the trace is looking at. The Mirror Room sample is the scene the
# owner photographed. Engine-up and on-screen, like the grades suite beside it.
set(SOURCE_DIR ${CMAKE_SOURCE_DIR})
set(_ssrhome ${CMAKE_CURRENT_BINARY_DIR}/e2e-home-ssr_mirror)
file(MAKE_DIRECTORY ${_ssrhome}/run)

# ATOM STAGE 1 — DETERMINISTIC LEVEL SELECTION (SPECS/NANITE_SPEC.md §7.3).
# The import-time LOD chain, end to end: assets.meshLods reports what the bake
# built — BOTH lengths, the measured `bound` the renderer selects on and the
# simplifier's `error` beside it — editor.setLodBias walks the renderer through
# every level of it in ONE
# camera pose, the triangle count falls at each step, the DRAW COUNT does not
# move (finding B — the levels share a vertex buffer and an index pool, so they
# share a vaoName and the render queue advances numDraws), and bias 0 returns to
# the finest level exactly.
#
# ENGINE-UP AND ON-SCREEN, not --headless: the subject is what the renderer
# selects and draws. The fixture is the shipped gizmo sphere (960 triangles,
# static, measured to simplify to 480 and 240), configured in by path.
set(SOURCE_DIR ${CMAKE_SOURCE_DIR})

# 300 like the other open-and-render suites: it imports an archive and opens it.

set(_home ${CMAKE_CURRENT_BINARY_DIR}/e2e-home-player_no_editor)
file(MAKE_DIRECTORY ${_home}/run)

# scripting.e2e.player_bounce — THE REFUSAL PATH (SMOKE-FIX-1's fix round, F3).
#
# The one suite that drives `EnginePlayerView::start` returning false and
# everything that hangs off it: the bounce back to a page that draws, the
# reason reaching `app.space()`, the play-mode undo, and the session log's
# PLAY START / PLAY STOP staying a pair. It needs the attach to fail on a box
# where it always succeeds, so it sets JAHSHAKA_PLAYER_TEST_NO_ATTACH=1 — the
# script says why at length, and so does EnginePlayerScene::attach.
configure_file(scripts/e2e_player_bounce.js.in
               ${CMAKE_CURRENT_BINARY_DIR}/e2e_player_bounce.js @ONLY)
set(_home ${CMAKE_CURRENT_BINARY_DIR}/e2e-home-player_bounce)
file(MAKE_DIRECTORY ${_home}/run)
jah_gpu_row(scripting.e2e.player_bounce CLASS app TIER epic NEEDS photon
         COMMAND ${JAH_FRESH_HOME} --warm ${_home} --
                 $<TARGET_FILE:${CMAKE_PROJECT_NAME}> --script ${CMAKE_CURRENT_BINARY_DIR}/e2e_player_bounce.js
         WORKING_DIRECTORY ${_home}/run)
set_tests_properties(scripting.e2e.player_bounce PROPERTIES
    ENVIRONMENT "HOME=${_home};JAHSHAKA_DATA_ROOT=${_home}/.local/share/Jahshaka;JAHSHAKA_PLAYER_TEST_NO_ATTACH=1"
    LABELS "scripting"
    TIMEOUT 60)

# scripting.e2e.new_scene — project.create(name, {template, location}), which IS
# the New Scene dialog's two controls (WORLD-MODEL-1: Basic / Empty / World) (owner review R1 / R1b, lane
# SMALL-UI-A). Engine up: the default template's sky is a RENDERER fact as much
# as a document one, and the empty world has to be built by the same route.
jah_pool_arm(editor new_scene ${CMAKE_CURRENT_SOURCE_DIR}/scripts/e2e_new_scene.js 16)

# THE SKY LIGHT's SOURCE VERB (PHOTON-7 10-3 R5b): node.setSkyLightSource - its default, refusals, one undo step
# (e2e_sky_sources.js.in says which). Its physics is sky.emits_what_it_shows (3).
configure_file(scripts/e2e_sky_sources.js.in ${CMAKE_CURRENT_BINARY_DIR}/e2e_sky_sources.js @ONLY)
jah_pool_arm(editor sky_sources ${CMAKE_CURRENT_BINARY_DIR}/e2e_sky_sources.js 3)

# scripting.e2e.primitives — the ONE primitive table through the VERB (owner
# review R6 / answer Q4). The table's own contract — the meshes, the tangents,
# the tile icons, the old-guid mapping — is defaults.primitive_table (archived: archive/tests/defaults); this is
# "every name the drawer offers is a name the verb accepts", plus the retired
# four refused by name, plus the Mirror Room still opening with its teapot.
jah_pool_arm(editor primitives ${CMAKE_CURRENT_SOURCE_DIR}/scripts/e2e_primitives.js 8)

# scripting.e2e.add_primitive — ATOM P2's acceptance for the VERB: a primitive is a
# baked library asset, so the node it adds reports a real LOD chain in
# `app.renderStats().perObject` (a renderer reading, so the chain is proven all the
# way through the mirror and the upload), and a bias of 0 pins every object at its
# finest level. Needs the engine: no --headless.
jah_pool_arm(editor add_primitive ${CMAKE_CURRENT_SOURCE_DIR}/scripts/e2e_add_primitive.js 2)

# scripting.e2e.material_tabs (archived: archive/tests/scripting) — MATERIALS_TABS_SPEC §5: SEVERAL MATERIALS OPEN
# AT ONCE. It needs the PAGE (the five tab verbs are the page's own entry
# points), so no --headless; its own home, wiped before the run, because the
# tab set it leaves behind is what the relaunch half reads.
set(_mtHome ${CMAKE_CURRENT_BINARY_DIR}/e2e-home-material_tabs)
file(MAKE_DIRECTORY ${_mtHome}/run)

# scripting.e2e.material_bundle (archived: archive/tests/scripting) — MATERIAL_BUNDLE_SPEC phase 1, the acceptance
# flow the spec names: pick an image from disk -> ONE tile -> export -> an
# EMPTY library -> it still resolves. Two processes, because "an empty library"
# is not something a verb can fake: the first exports an archive from a normal
# session, the second runs on its OWN home and data root, wiped before it
# starts, and is given nothing but that archive.
set(SOURCE_DIR ${CMAKE_SOURCE_DIR})
set(_mbHome ${CMAKE_CURRENT_BINARY_DIR}/e2e-home-material_bundle)
file(MAKE_DIRECTORY ${_mbHome}/run)

# scripting.e2e.material_share — MATERIAL_BUNDLE_SPEC phase 2 (owner Q5): ONE
# material as a self-contained share file. Two processes for the same reason
# the bundle pair needs two: "a library that has never seen it" is not
# something a verb can fake.
# THE SHARE FILE IS THE WRITER's, IN THE WRITER's HOME (TEST-STREAMLINE-1 3a, the lead's ruling): written under
# e2e-home-material_share/share by scripting.e2e.material_share (FIXTURES_SETUP materialShareFile) and read by
# scripting.e2e.material_share_import (FIXTURES_REQUIRED materialShareFile) - never a fixed file beside the homes. The
# writer's own home fixture wipes it at every run's start, so the reader can read only THIS run's file: absent, it fails
# by name (no stale bundle from an earlier run, nothing another row writes).
set(_msHome ${CMAKE_CURRENT_BINARY_DIR}/e2e-home-material_share)
set(SHARE_PATH ${_msHome}/share/material_share.jbundle)
configure_file(scripts/e2e_material_share.js.in ${CMAKE_CURRENT_BINARY_DIR}/e2e_material_share.js @ONLY)
jah_fresh_home_fixture(scripting.e2e.material_share.fresh_home materialShareHome "${_msHome}" ARGS --mkdir "${_msHome}/share" LABELS "scripting")   # NULL render system (--headless): no shader cache - no warm-up product (TEST-STREAMLINE-1 1b)
file(MAKE_DIRECTORY ${_msHome}/run)
add_test(NAME scripting.e2e.material_share
         COMMAND $<TARGET_FILE:${CMAKE_PROJECT_NAME}> --script ${CMAKE_CURRENT_BINARY_DIR}/e2e_material_share.js --headless
         WORKING_DIRECTORY ${_msHome}/run)
set_tests_properties(scripting.e2e.material_share PROPERTIES
    ENVIRONMENT "HOME=${_msHome};JAHSHAKA_DATA_ROOT=${_msHome}/.local/share/Jahshaka"
    FIXTURES_REQUIRED materialShareHome
    FIXTURES_SETUP materialShareFile
    LABELS "scripting"
    TIMEOUT 60)

configure_file(scripts/e2e_material_share_import.js.in
               ${CMAKE_CURRENT_BINARY_DIR}/e2e_material_share_import.js @ONLY)
set(_msiHome ${CMAKE_CURRENT_BINARY_DIR}/e2e-home-material_share_import)
jah_fresh_home_fixture(scripting.e2e.material_share_import.fresh_home materialShareImportHome "${_msiHome}" LABELS "scripting")   # NULL render system (--headless): no shader cache - no warm-up product (TEST-STREAMLINE-1 1b)
file(MAKE_DIRECTORY ${_msiHome}/run)
add_test(NAME scripting.e2e.material_share_import
         COMMAND $<TARGET_FILE:${CMAKE_PROJECT_NAME}> --script ${CMAKE_CURRENT_BINARY_DIR}/e2e_material_share_import.js --headless
         WORKING_DIRECTORY ${_msiHome}/run)
set_tests_properties(scripting.e2e.material_share_import PROPERTIES
    ENVIRONMENT "HOME=${_msiHome};JAHSHAKA_DATA_ROOT=${_msiHome}/.local/share/Jahshaka"
    FIXTURES_REQUIRED "materialShareImportHome;materialShareFile"
    LABELS "scripting"
    TIMEOUT 60)

# The far side: a library that has never seen the material, the image or the
# project, and one archive.
set(ARCHIVE_PATH ${CMAKE_CURRENT_BINARY_DIR}/material_bundle.zip)
set(_mbiHome ${CMAKE_CURRENT_BINARY_DIR}/e2e-home-material_bundle_import)
file(MAKE_DIRECTORY ${_mbiHome}/run)

# scripting.e2e.preset_apply — MATERIAL_BUNDLE_SPEC phase 3: a preset is a
# READ-ONLY LIBRARY BUNDLE and applying one PINS it. Three applies add ZERO
# rows after the first seeds the bundle, no "Presets" folder and no
# matgen.material are minted, a write to a preset is refused by the WRITER,
# and R18's Customise mints "<Preset>-1" sharing the preset's own maps.
# Document verbs only -> --headless. A FRESH HOME, because the load-bearing
# first assertion is that NOTHING is seeded until a preset is used.
set(_paHome ${CMAKE_CURRENT_BINARY_DIR}/e2e-home-preset_apply)
jah_fresh_home_fixture(scripting.e2e.preset_apply.fresh_home presetApplyHome "${_paHome}" LABELS "scripting")   # NULL render system (--headless): no shader cache - no warm-up product (TEST-STREAMLINE-1 1b)
file(MAKE_DIRECTORY ${_paHome}/run)
add_test(NAME scripting.e2e.preset_apply
         COMMAND $<TARGET_FILE:${CMAKE_PROJECT_NAME}> --script ${CMAKE_CURRENT_SOURCE_DIR}/scripts/e2e_preset_apply.js --headless
         WORKING_DIRECTORY ${_paHome}/run)
set_tests_properties(scripting.e2e.preset_apply PROPERTIES
    ENVIRONMENT "HOME=${_paHome};JAHSHAKA_DATA_ROOT=${_paHome}/.local/share/Jahshaka"
    FIXTURES_REQUIRED presetApplyHome
    LABELS "scripting"
    TIMEOUT 60)

# scripting.e2e.material_from_node — PREVIEWS-1 stage 0: materials.createFromNode (the editor's Create Material)
# mints a MATERIAL BUNDLE: its definition a store object read back onto a second node, the project's own row pinned
# and filed in the folder given, its map a member and an edge, named after the node and unique, a light refused.
# Document verbs only -> --headless. A FRESH HOME: the unique-name arm reads every material's name.
set(_mfnHome ${CMAKE_CURRENT_BINARY_DIR}/e2e-home-material_from_node)
set(JAH_MFN_PNG "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/implane_wide.png")
set(JAH_MFN_EXPORT "${_mfnHome}/export")
configure_file(scripts/e2e_material_from_node.js.in ${CMAKE_CURRENT_BINARY_DIR}/e2e_material_from_node.js @ONLY)
jah_fresh_home_fixture(scripting.e2e.material_from_node.fresh_home materialFromNodeHome "${_mfnHome}" LABELS "scripting")   # NULL render system (--headless): no shader cache
file(MAKE_DIRECTORY ${_mfnHome}/run)
add_test(NAME scripting.e2e.material_from_node
         COMMAND $<TARGET_FILE:${CMAKE_PROJECT_NAME}> --script ${CMAKE_CURRENT_BINARY_DIR}/e2e_material_from_node.js --headless
         WORKING_DIRECTORY ${_mfnHome}/run)
set_tests_properties(scripting.e2e.material_from_node PROPERTIES
    ENVIRONMENT "HOME=${_mfnHome};JAHSHAKA_DATA_ROOT=${_mfnHome}/.local/share/Jahshaka"
    FIXTURES_REQUIRED materialFromNodeHome
    LABELS "scripting"
    TIMEOUT 60)
jah_no_display(scripting.e2e.material_from_node)

# scripting.e2e.previews_state — PREVIEWS-1 stage 1: previews.state, by keys, headless - every row once with its type,
# 'none' for nothing to draw (Sky, platform furniture); materials.create 'missing', addTexture and graph.save MOVE
# its key; a Texture import 'ok' after previews.settle; a material's headless render fails and changes nothing; the
# type and scope filters; a model's Mesh row 'missing' with a key its new bake moves. RED ON THE BASE: no previews
# module. A FRESH HOME.
set(_pvsHome ${CMAKE_CURRENT_BINARY_DIR}/e2e-home-previews_state)
set(JAH_PREVIEWS_PNG "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/implane_wide.png")
# THE MESH PRESET's model (stage 2): a tetrahedron written here at configure (no binary mesh in the tree; bytes no
# shipped primitive has, so no re-list or member claim answers its import).
set(JAH_PREVIEWS_OBJ "${CMAKE_CURRENT_BINARY_DIR}/fixtures/previews_tetra.obj")
file(WRITE "${JAH_PREVIEWS_OBJ}" "# previews_tetra.obj - written by tests/scripting/CMakeLists.txt (PREVIEWS-1 stage 2)
o Tetra
v 0 0.6 0
v -0.5 -0.3 0.4
v 0.5 -0.3 0.4
v 0 -0.3 -0.55
f 1 2 3
f 1 3 4
f 1 4 2
f 2 4 3
")
configure_file(scripts/e2e_previews_state.js.in ${CMAKE_CURRENT_BINARY_DIR}/e2e_previews_state.js @ONLY)
jah_fresh_home_fixture(scripting.e2e.previews_state.fresh_home previewsStateHome "${_pvsHome}" LABELS "scripting")   # NULL render system (--headless): no shader cache
file(MAKE_DIRECTORY ${_pvsHome}/run)
add_test(NAME scripting.e2e.previews_state
         COMMAND $<TARGET_FILE:${CMAKE_PROJECT_NAME}> --script ${CMAKE_CURRENT_BINARY_DIR}/e2e_previews_state.js --headless
         WORKING_DIRECTORY ${_pvsHome}/run)
set_tests_properties(scripting.e2e.previews_state PROPERTIES
    ENVIRONMENT "HOME=${_pvsHome};JAHSHAKA_DATA_ROOT=${_pvsHome}/.local/share/Jahshaka"
    FIXTURES_REQUIRED previewsStateHome
    LABELS "scripting"
    TIMEOUT 60)
jah_no_display(scripting.e2e.previews_state)

# scripting.e2e.preview_keeps_on_fail — PREVIEWS-1 stage 1 (spec call 3): a Texture rendered 'ok', its store taken
# OFFLINE by assets.setStoreRoot (an empty root the fixture makes), previews.render fails with its reason and the stored
# picture and key are unchanged; the store back, 'ok' again. Headless (the CPU branch). RED ON THE BASE: no previews
# module. A FRESH HOME.
set(_pkfHome ${CMAKE_CURRENT_BINARY_DIR}/e2e-home-preview_keeps_on_fail)
set(JAH_PREVIEWS_OFFLINE "${_pkfHome}/offline-store")
configure_file(scripts/e2e_preview_keeps_on_fail.js.in ${CMAKE_CURRENT_BINARY_DIR}/e2e_preview_keeps_on_fail.js @ONLY)
jah_fresh_home_fixture(scripting.e2e.preview_keeps_on_fail.fresh_home previewKeepsHome "${_pkfHome}"
    ARGS --mkdir "${JAH_PREVIEWS_OFFLINE}" LABELS "scripting")   # NULL render system (--headless): no shader cache
file(MAKE_DIRECTORY ${_pkfHome}/run)
add_test(NAME scripting.e2e.preview_keeps_on_fail
         COMMAND $<TARGET_FILE:${CMAKE_PROJECT_NAME}> --script ${CMAKE_CURRENT_BINARY_DIR}/e2e_preview_keeps_on_fail.js --headless
         WORKING_DIRECTORY ${_pkfHome}/run)
set_tests_properties(scripting.e2e.preview_keeps_on_fail PROPERTIES
    ENVIRONMENT "HOME=${_pkfHome};JAHSHAKA_DATA_ROOT=${_pkfHome}/.local/share/Jahshaka"
    FIXTURES_REQUIRED previewKeepsHome
    LABELS "scripting"
    TIMEOUT 60)
jah_no_display(scripting.e2e.preview_keeps_on_fail)

# scripting.e2e.preset_edit (archived: archive/tests/scripting) — PRESET-EDIT-1: A PRESET A PROJECT HOLDS IS THE
# PROJECT'S TO EDIT, and the FIRST EDIT is what makes the copy (the owner's
# rule, 2026-09-21). The copy keeps the preset's NAME, the project's pin moves
# onto it, the meshes follow, the library master and every other project are
# untouched — and with no project open the master is still locked, which is
# the only lock left. Document verbs only -> --headless. A FRESH HOME, because
# the arms count library rows.
set(_peHome ${CMAKE_CURRENT_BINARY_DIR}/e2e-home-preset_edit)
file(MAKE_DIRECTORY ${_peHome}/run)

# scripting.e2e.preset_seed_boot (archived: archive/tests/scripting) — THE FIRST-RUN SEED ON THE ROUTE A PERSON
# TAKES (SEED-STAMP-1). preset_apply above seeds through
# `materials.seedPresets()`, which mints each map inside `definitionFor` and
# stamps it there; a LAUNCH runs `MaterialPresetSeeder`, which mints the maps
# ahead of the row pass — so `definitionFor` found existing rows, answered
# `minted = false`, and the stamp never fired. Thirty-one preset maps stood in
# the tray and on the Assets page as the user's own tiles (owner review R10.2,
# measured 31 members / 0 stamped before the fix). Two arms over ONE data root:
#   1. user_first — no seed (no JAHSHAKA_SEED_PRESETS here): the user imports
#      one picture a preset also uses, so arm 2 can prove a seed stamps only
#      the rows it MINTS (V-2's other half). Document verbs -> --headless.
#   2. the launch seed itself, which needs the WINDOW that starts it (and so
#      the gate's display) with JAHSHAKA_SEED_PRESETS=1 — the env that lets a
#      driven session take the seed a person's launch runs.
set(SOURCE_DIR ${CMAKE_SOURCE_DIR})
set(_psHome ${CMAKE_CURRENT_BINARY_DIR}/e2e-home-preset_seed_boot)
file(MAKE_DIRECTORY ${_psHome}/run)

# scripting.e2e.preset_seed_race (archived: archive/tests/scripting) — THE USER'S IMPORT *DURING* THAT SEED
# (SEED-SMALL-1). The two arms above are a BEFORE and an AFTER, one importer at
# a time by construction; this one runs both at once, which is the case the
# seed's own by-content check cannot answer (it is asked once, for all
# thirty-one maps, before the first of them is imported). Every user door now
# stands the seeder down first — the Assets page, the editor tray, and the
# verbs through AssetService — so there is still exactly one row for those
# bytes and it is the user's, unstamped, with the preset resolving to it.
#
# Its OWN fresh data root: it seeds and imports, and it must not move the
# censuses the two arms above compare. A window (the seeder is started by
# MainWindow) and JAHSHAKA_SEED_PRESETS=1, like the boot arm. JAHSHAKA_SEED_HOLD=1
# makes the race DETERMINISTIC (ASYNC-SHADERS-1): the seed parks after hashing until the
# user's import stands it down — its timing was the startup gate's, and a longer gate let
# the whole seed finish inside the splash.
set(_prHome ${CMAKE_CURRENT_BINARY_DIR}/e2e-home-preset_seed_race)
file(MAKE_DIRECTORY ${_prHome}/run)

# <pool>.tier — THE POOL'S DECLARATION IS THE PROCESS'S (lanes TEST-TIER-1, TEST-NEEDS-1;
# services/testtier.h): in a `TIER low NEEDS NONE` pool app.testTier() is {tier:"low", needs:[]},
# a new scene AND an opened one (saved at Medium) are put on Low with Photon off, and the window
# booted 1280x720; in a `TIER document` pool the same script finds no test tier, a new scene at
# the document's Epic and the reopened one at the Medium it saved. One arm in a pool of each.
jah_pool_arm(editor tier ${CMAKE_CURRENT_SOURCE_DIR}/scripts/e2e_pool_tier.js 3)
# THE SPLIT BY TIER (TEST-TIER-1, measured arm by arm, spikes/test-tier-1/okcount.md): editor,
# player, assets_import, avatar_anim, vr_noruntime, cameras run Low — the same verdict and the
# same count of `ok` lines as at Epic. editor_view is Epic: gizmo_rings (clickable handles at the
# boot window), render_stats (the Epic pre-pass), hierarchy_visibility (asserts the Epic GI) and
# the two arms moved into it (full_surface, play_select) are red at Low; particles, red at Low
# and short of its line after editor_view's window-changing arms, moved to shading_live.

# ---- THE POOLS (lane SUITE-POOL-1; tests/CMakeLists.txt, jah_pool_arm/jah_add_pool) --------
# One row, one process per family; every arm is declared beside the comment that says what it
# claims (above, and in tests/app, tests/shadergraph and tests/atom, which configure before this
# directory). THE POOL BUDGET (TESTING-SPEED-B2; SPECS/TESTING_SPEED_SPEC.md §3 B1): <= 60 s of ARMS
# per pool plus its boot, at the arms' measured prices (the box's price table, pool.X::arm). A family
# over it is SPLIT into pools of <= 60 s of arms (gi_verbs/gi_verbs_b, editor_view/_b/_c,
# shading_live/_b, world_sky/_b/_c — every arm keeps its name, its script, its assertions), and an
# arm that measures a whole scene (a Showroom / Mirror Room import) or alone runs over the
# budget moves to the family's `<pool>_stage` pool, labelled stage-close (the SHIP and the stage
# close only). The suffix is an underscore, never a dot: the run log keys an arm as
# <row>::<arm after the first dot>.

jah_add_pool(editor TIER low NEEDS NONE NEEDS_WHY "editor verbs and their screenshots at Low with Photon off, as TEST-TIER-1 measured them (no GI claim)" TEST_WINDOW LABELS scripting)

# editor.material_drop — MATERIAL-DROP-1 + TRAY-DUPLICATE-1 (the owner, 2026-09-28): a LIBRARY
# drop is a fresh, pristine project copy ("Wood PBR", "Wood PBR 2", …), a PROJECT-tray drop
# assigns, assets.duplicate copies the project's own version by the same naming, and the
# viewport's real drag does the same. Engine up (the gesture), the Low tier, pool.editor's boot (its 1280x720 window).
# ITS OWN ROW, never a pool arm (TEST-COST-1 B1, the clean-state law at pool.editor): its drop pixel moved with the
# process's history - cube D at [340,20] after save_during_play's Player round trip, [330,20] alone: that trip narrows
# the editor's right column 315 -> 307 px (the docks re-laid from their sizeHint, the column widths applied once a
# session: src/shell/editordocks.cpp:527-540), and the pool's reset restores only the window. FRAMES metered
# (Ogre::Root::_fireFrameEnded: spikes/test-cost-1/b1/frames.editor.material_drop.txt).
configure_file(scripts/e2e_material_drop.js.in ${CMAKE_CURRENT_BINARY_DIR}/e2e_material_drop.js @ONLY)
set(_mdHome ${CMAKE_CURRENT_BINARY_DIR}/e2e-home-material_drop)
jah_fresh_home_fixture(editor.material_drop.fresh_home materialDropHome "${_mdHome}" WARM LABELS "scripting")
file(MAKE_DIRECTORY ${_mdHome}/run)
jah_gpu_row(editor.material_drop WARM_HOME "${_mdHome}" CLASS app TIER low NEEDS NONE TEST_WINDOW FRAMES 84
    NEEDS_WHY "editor verbs and the viewport's drop pick at Low with Photon off, as pool.editor ran it (no GI claim)"
    COMMAND $<TARGET_FILE:${CMAKE_PROJECT_NAME}> --script ${CMAKE_CURRENT_BINARY_DIR}/e2e_material_drop.js
    WORKING_DIRECTORY ${_mdHome}/run)
set_tests_properties(editor.material_drop PROPERTIES
    ENVIRONMENT "HOME=${_mdHome};JAHSHAKA_DATA_ROOT=${_mdHome}/.local/share/Jahshaka"
    FIXTURES_REQUIRED materialDropHome
    LABELS "scripting" TIMEOUT 60)

if(TEST scripting.e2e.clip_ref)
    jah_fresh_home_fixture(scripting.e2e.clip_ref.fresh_home scriptingE2eClipRefFreshHome "${CMAKE_CURRENT_BINARY_DIR}/e2e-home-clip_ref" LABELS "scripting")   # NULL render system (--headless): no shader cache - no warm-up product (TEST-STREAMLINE-1 1b)
    set_property(TEST scripting.e2e.clip_ref APPEND PROPERTY FIXTURES_REQUIRED scriptingE2eClipRefFreshHome)
endif()
if(TEST scripting.e2e.tex_ref)
    jah_fresh_home_fixture(scripting.e2e.tex_ref.fresh_home scriptingE2eTexRefFreshHome "${CMAKE_CURRENT_BINARY_DIR}/e2e-home-tex_ref" LABELS "scripting")   # NULL render system (--headless): no shader cache - no warm-up product (TEST-STREAMLINE-1 1b)
    set_property(TEST scripting.e2e.tex_ref APPEND PROPERTY FIXTURES_REQUIRED scriptingE2eTexRefFreshHome)
endif()
if(TEST scripting.e2e.perf_capture_frames)
    jah_fresh_home_fixture(scripting.e2e.perf_capture_frames.fresh_home scriptingE2ePerfCaptureFramesFreshHome "${CMAKE_CURRENT_BINARY_DIR}/e2e-home-perf_capture_frames" WARM LABELS "scripting")
    set_property(TEST scripting.e2e.perf_capture_frames APPEND PROPERTY FIXTURES_REQUIRED scriptingE2ePerfCaptureFramesFreshHome)
endif()

# THE FRAMES EACH ROW RENDERS (TESTING-SPEED-B2; SPECS/TESTING_SPEED_SPEC.md §2 A8): the test property
# JAHSHAKA_TEST_FRAMES, MEASURED — every engine frame (Engine::renderOneFrame) of every process the row starts,
# the boot's startup-gate frames included, counted on this tree's Debug build on 2026-10-12 (the count and its
# method: spikes/testing-speed-b2/frames_pass1.tsv). A pool's is the sum over its arms. A headless row renders
# the one empty frame a headless engine walks.
if(TEST gi.one_writer)
    set_property(TEST gi.one_writer PROPERTY JAHSHAKA_TEST_FRAMES 1152)
endif()
if(TEST material.live_roundtrip.author)
    set_property(TEST material.live_roundtrip.author PROPERTY JAHSHAKA_TEST_FRAMES 1135)
    set_property(TEST material.live_roundtrip.import PROPERTY JAHSHAKA_TEST_FRAMES 1084)
    set_property(TEST material.live_roundtrip.restore PROPERTY JAHSHAKA_TEST_FRAMES 92)
endif()
if(TEST pool.editor)
    # + tray_panel's row's measured 569 (TEST-COST-1 B1); material_drop's share of the 1139 was never counted apart
    # (it joined after the count), so its leaving takes nothing off: the figure over-counts by that share
    set_property(TEST pool.editor PROPERTY JAHSHAKA_TEST_FRAMES 1708)
endif()
if(TEST scripting.e2e.clip_ref)
    set_property(TEST scripting.e2e.clip_ref PROPERTY JAHSHAKA_TEST_FRAMES 2)
endif()
if(TEST scripting.e2e.clipboard_budget)
    set_property(TEST scripting.e2e.clipboard_budget PROPERTY JAHSHAKA_TEST_FRAMES 3)
endif()
if(TEST scripting.e2e.material_share)
    set_property(TEST scripting.e2e.material_share PROPERTY JAHSHAKA_TEST_FRAMES 1)
endif()
if(TEST scripting.e2e.material_share_import)
    set_property(TEST scripting.e2e.material_share_import PROPERTY JAHSHAKA_TEST_FRAMES 1)
endif()
if(TEST scripting.e2e.one_asset)
    set_property(TEST scripting.e2e.one_asset PROPERTY JAHSHAKA_TEST_FRAMES 1)
endif()
if(TEST scripting.e2e.perf_capture_frames)
    set_property(TEST scripting.e2e.perf_capture_frames PROPERTY JAHSHAKA_TEST_FRAMES 528)
endif()
if(TEST scripting.e2e.player_bounce)
    set_property(TEST scripting.e2e.player_bounce PROPERTY JAHSHAKA_TEST_FRAMES 508)
endif()
if(TEST scripting.e2e.preset_apply)
    set_property(TEST scripting.e2e.preset_apply PROPERTY JAHSHAKA_TEST_FRAMES 1)
endif()
if(TEST scripting.e2e.sky_swap_transient)
    # (URGENT #139: 1083 less the startup build's 531 the seeded boot skips - the GI warm-up's 243, the Basic template's 151,
    # the World template's 137, each logged by its boot; the arms' frames unchanged. Derived from those log lines, not metered)
    set_property(TEST scripting.e2e.sky_swap_transient PROPERTY JAHSHAKA_TEST_FRAMES 552)
endif()
if(TEST scripting.e2e.sky_swap_transient.seed)
    # (URGENT #139: the boot-and-quit's startup build at this tier from an empty home - 243 + 151 + 137 frames, logged)
    set_property(TEST scripting.e2e.sky_swap_transient.seed PROPERTY JAHSHAKA_TEST_FRAMES 531)
endif()
if(TEST scripting.e2e.tex_ref)
    set_property(TEST scripting.e2e.tex_ref PROPERTY JAHSHAKA_TEST_FRAMES 3)
endif()
if(TEST scripting.live)
    set_property(TEST scripting.live PROPERTY JAHSHAKA_TEST_FRAMES 606)
endif()
if(TEST scripting.e2e.editor_controls.timing)
    set_property(TEST scripting.e2e.editor_controls.timing PROPERTY JAHSHAKA_TEST_FRAMES 2581)
endif()

# scripting.e2e.resize_history.a / .b (PHOTON-7 stage 10-3; L1) — A WINDOW's RESIZE HISTORY LEAVES NO TRACE IN THE PICTURE
# AT REST, AT ONE VIEWPORT: the self-test's fixture B in two boots after one window history (700 x 520, then 1280 x 800),
# boot b's window through it again with the scene live; the viewports required equal, the two viewport-grade shots
# within one code (resize_history_boot.js.in says the defect: the gather's starved pixels held their pre-rest EMA; and
# why the old form measured the layout). One boot a row, a fixture chain (the runner: scripts/resize_history_boots.sh).
foreach(_k a b)
    # (FRAMES ESTIMATED, not counted: the mirror-room boot's measured shape - its boot and open about 500 frames - plus
    # the resizes, fixture B's 300 settle frames and its shot's settle; no frame counter reaches a script row)
    jah_gpu_row(scripting.e2e.resize_history.${_k} CLASS app TIER epic NEEDS photon FRAMES 900
             COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/scripts/resize_history_boots.sh $<TARGET_FILE:${CMAKE_PROJECT_NAME}>
                     ${CMAKE_CURRENT_SOURCE_DIR}/scripts/resize_history_boot.js.in ${CMAKE_CURRENT_BINARY_DIR}/resize-history ${_k}
             WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
endforeach()
set_tests_properties(scripting.e2e.resize_history.a PROPERTIES LABELS "scripting" TIMEOUT 60
    FIXTURES_SETUP scripting_resize_history_a)
set_tests_properties(scripting.e2e.resize_history.b PROPERTIES LABELS "scripting" TIMEOUT 60
    FIXTURES_REQUIRED scripting_resize_history_a DEPENDS scripting.e2e.resize_history.a)

# scripting.e2e.resize_rest.a / .b / .c (PHOTON-7 stage 10-3; L1) - A WINDOW's RESIZE LEAVES THE SURFACE CACHE THE REST
# SET OF THE FRUSTUM IT ENDS AT: the Mirror Room in three boots at one viewport size, boot a opened at 1280 x 800 (the
# control), boot b at 700 x 520 then 1280 x 800 inside the open's settle (F1: the readers timed stale on Ogre's frame
# count, the decision on an empty demand), boot c rested and then 1280 x 800 (F2: a resize was no demand change); b and c
# require boot a's viewport, a decision armed with both readers, boot a's resident set and a shot within one code
# (resize_rest_boot.js.in). One boot a row, a fixture chain (scripts/resize_rest_boots.sh).
foreach(_k a b c)
    # (FRAMES ESTIMATED, not counted: the mirror-room boot's measured shape - its boot and open about 500 frames - plus the
    # rests, about 440 frames each, and the shot's settle; no frame counter reaches a script row)
    jah_gpu_row(scripting.e2e.resize_rest.${_k} CLASS app TIER epic NEEDS photon FRAMES 1000
             COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/scripts/resize_rest_boots.sh $<TARGET_FILE:${CMAKE_PROJECT_NAME}>
                     ${CMAKE_CURRENT_SOURCE_DIR}/scripts/resize_rest_boot.js.in ${CMAKE_CURRENT_BINARY_DIR}/resize-rest ${_k}
             WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
endforeach()
set_tests_properties(scripting.e2e.resize_rest.a PROPERTIES LABELS "scripting" TIMEOUT 60
    FIXTURES_SETUP scripting_resize_rest_a)
set_tests_properties(scripting.e2e.resize_rest.b scripting.e2e.resize_rest.c PROPERTIES LABELS "scripting" TIMEOUT 60
    FIXTURES_REQUIRED scripting_resize_rest_a DEPENDS scripting.e2e.resize_rest.a)

# scripting.e2e.world_stillness (PHOTON-2 stage 0) — THE STILLNESS DOOR THROUGH THE SCRIPTING HOST (API-first: the verb a
# Bistro measurement drives): world.stillness on a new Basic project, a 0.5 m walk, the stop, a 120-frame window and the
# path check — the door's shape and its invariants (e2e_world_stillness.js says which) and THE HOLD (PHOTON-2 K6: each
# window holds, the settle after its last GI write; a window that never holds fails). A fresh home (its own data root:
# the verb writes its TSV there). 31 frames of move, 2 x 120 window frames, the 5-frame bridge. ITS OWN ROW, never a pool
# arm (TEST-COST-1 B1, the clean-state law at pool.host_epic: its printed hold frames moved with what ran before it in the
# process - the walk window's gather / reflection / view 105 / 91 / 105 first, 108 / 94 / 108 last: a fresh boot is its law).
set(_wsHome ${CMAKE_CURRENT_BINARY_DIR}/e2e-home-world_stillness)
jah_fresh_home_fixture(scripting.e2e.world_stillness.fresh_home worldStillnessHome "${_wsHome}" WARM LABELS "scripting")
file(MAKE_DIRECTORY ${_wsHome}/run)
jah_host_args(scripting.e2e.world_stillness _host)
jah_gpu_row(scripting.e2e.world_stillness WARM_HOME "${_wsHome}" CLASS app TIER epic NEEDS photon FRAMES 276
    COMMAND $<TARGET_FILE:${CMAKE_PROJECT_NAME}> --script ${CMAKE_CURRENT_SOURCE_DIR}/scripts/e2e_world_stillness.js ${_host}
    WORKING_DIRECTORY ${_wsHome}/run)
set_tests_properties(scripting.e2e.world_stillness PROPERTIES
    ENVIRONMENT "HOME=${_wsHome};JAHSHAKA_DATA_ROOT=${_wsHome}/.local/share/Jahshaka"
    FIXTURES_REQUIRED worldStillnessHome
    LABELS "scripting" TIMEOUT 60)

# scripting.e2e.change_then_shot (PHOTON-7 stage 10-3; L1, liveness) - A SCREENSHOT TAKEN AT ONCE AFTER A CAMERA MOVE
# SETTLES TO REST, NEVER TO ITS CAP: the default scene at the self-test's second pose, at rest, the camera 5 cm along x and
# the shot at once (its own view the cards' only reader). RED before the fix: the cards' demand window held open by a
# reader whose clock froze after one graze, the shot at its 2,002-frame cap. 240 frames, the rest, the shot's settle.
# An arm of pool.host_epic (below).

# scripting.e2e.second_project_capture (PHOTON-7 stage 10-3, R0) - A SECOND PROJECT IN ONE SESSION, SHOT AT ONCE, NEVER
# LOSES THE DEVICE: fixture B built in a new project and shot, then again in a second new project and shot (the shot's
# capture workspace in its first frame against new textures). RED before the fix: Xid 13 and VK_ERROR_DEVICE_LOST at the
# second shot (a new D32 written only by its render-pass clear, loaded read-only by the next pass; the script says the
# whole cause). 2 x (12 + 120) frames and the shots' settles; a device loss exits 3 and fails the row.
set(_spcHome ${CMAKE_CURRENT_BINARY_DIR}/e2e-home-second_project_capture)
jah_fresh_home_fixture(scripting.e2e.second_project_capture.fresh_home secondProjectCaptureHome "${_spcHome}" WARM LABELS "scripting")
file(MAKE_DIRECTORY ${_spcHome}/run)
jah_gpu_row(scripting.e2e.second_project_capture WARM_HOME "${_spcHome}" CLASS app TIER epic NEEDS photon FRAMES 600
    COMMAND $<TARGET_FILE:${CMAKE_PROJECT_NAME}> --script ${CMAKE_CURRENT_SOURCE_DIR}/scripts/e2e_second_project_capture.js
    WORKING_DIRECTORY ${_spcHome}/run)
set_tests_properties(scripting.e2e.second_project_capture PROPERTIES
    ENVIRONMENT "HOME=${_spcHome};JAHSHAKA_DATA_ROOT=${_spcHome}/.local/share/Jahshaka"
    FIXTURES_REQUIRED secondProjectCaptureHome
    LABELS "scripting" TIMEOUT 60)

# scripting.e2e.paused_shot (PHOTON-7 stage 10-3, the lead's ruling) - A SHOT OF A PAUSED ANIMATED SCENE IS AT REST: a
# lamp's intensity animated in play-in-place; the shot freezes the document clock while it settles, so it ends at rest
# and equals, to the code, a shot of the scene stopped and posed at the same document time. 60 + 37 + 10 frames and the
# two shots' settles. An arm of pool.host_epic (below).

# pool.host_epic — THE HEADLESS HOST, ONE PROCESS FOR TWO EPIC+PHOTON SHOT ROWS (TEST-STREAMLINE-1 3a item 3): the
# arms are scripting.e2e.change_then_shot's and .paused_shot's scripts, unchanged, on `--headless --render-offscreen`.
# Each arm makes its own scene (change_then_shot the boot's default Basic world through project.create - the lead's
# ruling: no arm depends on being first), so any order runs the same scenes. A pool since TE7 (2026-11-04:
# its clean-state law HOLDS once red (b) made a lockstep frame one grid step); the arms' seconds are their measured ARM
# walls rounded up (1.98 / 1.95 and 3.02 / 2.97 s, forward / reversed: card/te7/b2-host_epic.out) - were 10 / 12 estimates.
# THE frame_step ARM (the landing audit's F5, 2026-11-04): A SCRIPTED FRAME IS ONE GRID STEP AT THE DOOR - play, then
# editor.frame(37) moves the clock exactly 37 steps and a played lamp 37/60 s, editor.frame(10, 1/30) exactly 20, a negative
# or past-the-bound dt refused with the clock unmoved (e2e_frame_step.js). It needs an engine (editor.frame refuses on the
# NULL headless route: requireEngine), so it is a host arm; this pool already plays and steps (paused_shot), and the arm
# makes its own project, so no order changes it. Replaces app.frame_step (a CPU loop that never reached a door). Its 1 s is
# its measured ARM wall rounded up to the whole second (333 / 331 ms alone / beside lab.monitor, card/te9 2026-11-04).
jah_pool_arm(host_epic change_then_shot ${CMAKE_CURRENT_SOURCE_DIR}/scripts/e2e_change_then_shot.js 2)
jah_pool_arm(host_epic paused_shot ${CMAKE_CURRENT_SOURCE_DIR}/scripts/e2e_paused_shot.js 4)
jah_pool_arm(host_epic frame_step ${CMAKE_CURRENT_SOURCE_DIR}/scripts/e2e_frame_step.js 1)
# THE GROUND PLANE WIDGET (NO-RAY-CUT-1 stage 1, the lead's ruling 2026-11-29; e2e_ground_plane.js says the law): one
# switch; ON it draws one backdrop node and never reaches the light (the shadow casters, the traced instances, the
# cards and the lit voxels equal on and off); no pick either way. Here because its readers need Photon at a ray tier
# with the cards: this pool's epic. Its seconds its measured ARM wall rounded up.
jah_pool_arm(host_epic ground_plane ${CMAKE_CURRENT_SOURCE_DIR}/scripts/e2e_ground_plane.js 2)
jah_add_pool(host_epic TIER epic NEEDS photon APP_ARGS ${JAH_HOST_ARGS} LABELS "scripting")
set_property(TEST pool.host_epic PROPERTY JAHSHAKA_TEST_FRAMES 1027)   # the two rows' measured 400 + 400, + frame_step's 47 (its 37 + 10 editor frames; its project's boundary frames uncounted), + ground_plane's 3 x 60 editor frames

# picture.advances_nothing (ONE-FRAME-1 stage 2; e2e_picture_still.js says the law): A PICTURE ADVANCES NOTHING - across
# editor.screenshot the scene's time, its grid serial, the shader clock and the document clock are exactly unchanged
# (a photon-gathering scene: the shot's settle draws many frames); the next scripted frame moves them one step. On the
# headless host (editor.frame needs an engine) at epic + photon. ITS OWN ROW, never a pool arm (TEST-COST-1 B1, the
# clean-state law at pool.host_epic: the scene time and the grid serial it prints moved with what ran before it in the
# process - 1.0833 s / serial 65 fifth, 1.1333 s / serial 69 first). FRAMES: every frame of its process (Ogre::Root::
# _fireFrameEnded metered at a4cb578d3: spikes/test-cost-1/b1/frames.picture.advances_nothing.txt).
set(_panHome ${CMAKE_CURRENT_BINARY_DIR}/e2e-home-picture_advances_nothing)
jah_fresh_home_fixture(picture.advances_nothing.fresh_home pictureAdvancesNothingHome "${_panHome}" WARM LABELS "scripting")
file(MAKE_DIRECTORY ${_panHome}/run)
jah_host_args(picture.advances_nothing _host)
jah_gpu_row(picture.advances_nothing WARM_HOME "${_panHome}" CLASS app TIER epic NEEDS photon FRAMES 344
    COMMAND $<TARGET_FILE:${CMAKE_PROJECT_NAME}> --script ${CMAKE_CURRENT_SOURCE_DIR}/scripts/e2e_picture_still.js ${_host}
    WORKING_DIRECTORY ${_panHome}/run)
set_tests_properties(picture.advances_nothing PROPERTIES
    ENVIRONMENT "HOME=${_panHome};JAHSHAKA_DATA_ROOT=${_panHome}/.local/share/Jahshaka"
    FIXTURES_REQUIRED pictureAdvancesNothingHome
    LABELS "scripting" TIMEOUT 60)

# editor.shot_no_wait (P5 commit 5; shot_no_wait.py says the laws): the shot is delivered later, the editor draws every tick
# meanwhile, and the picture is the converged one. Two runs of one script. FRAMES: the script's own, 1,650 a run (the bound of
# its four objects' cards and far probes); 29 s.
set(_snwHome ${CMAKE_CURRENT_BINARY_DIR}/e2e-home-shot_no_wait)
jah_fresh_home_fixture(editor.shot_no_wait.fresh_home shotNoWaitHome "${_snwHome}" WARM LABELS "scripting")
file(MAKE_DIRECTORY ${_snwHome}/run)
jah_gpu_row(editor.shot_no_wait WARM_HOME "${_snwHome}" CLASS app TIER epic NEEDS photon TEST_WINDOW FRAMES 3300
    COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/scripts/shot_no_wait.sh $<TARGET_FILE:${CMAKE_PROJECT_NAME}> ${_snwHome}/run/work
            --script ${CMAKE_CURRENT_SOURCE_DIR}/scripts/shot_no_wait.js
    WORKING_DIRECTORY ${_snwHome}/run)
set_tests_properties(editor.shot_no_wait PROPERTIES
    ENVIRONMENT "HOME=${_snwHome};JAHSHAKA_DATA_ROOT=${_snwHome}/.local/share/Jahshaka"
    FIXTURES_REQUIRED shotNoWaitHome
    LABELS "scripting" TIMEOUT 60)
jah_builds(none ROWS editor.shot_no_wait)   # (the app, its command's binary, alone)

# WHAT EACH SCRIPT ROW HERE NEEDS BUILT beyond the binary on its command line (jah_builds, tests/CMakeLists.txt): nothing.
jah_builds(none ROWS scripting.e2e.clip_ref scripting.e2e.tex_ref scripting.e2e.clipboard_budget)

# scripting.e2e.aa_profile (AA-PROFILES-1 stage 1, the final read's B1) — THE ANTI-ALIASING PROFILE's VERBS BY NAME:
# world.antiAliasing / setAntiAliasing (the answer's shape, a set and its pin, an unknown output and an unknown method
# each refused by name with nothing moved) and camera.postFx's `aa` ("none" taken by name, "smaa" refused).
# e2e_aa_profile.js says the laws. Document verbs only -> --headless, a fresh home.
set(_aaHome ${CMAKE_CURRENT_BINARY_DIR}/e2e-home-aa_profile)
jah_fresh_home_fixture(scripting.e2e.aa_profile.fresh_home aaProfileHome "${_aaHome}" LABELS "scripting")   # NULL render system (--headless): no shader cache - no warm-up product (TEST-STREAMLINE-1 1b)
file(MAKE_DIRECTORY ${_aaHome}/run)
add_test(NAME scripting.e2e.aa_profile
         COMMAND $<TARGET_FILE:${CMAKE_PROJECT_NAME}> --script ${CMAKE_CURRENT_SOURCE_DIR}/scripts/e2e_aa_profile.js --headless
         WORKING_DIRECTORY ${_aaHome}/run)
set_tests_properties(scripting.e2e.aa_profile PROPERTIES
    ENVIRONMENT "HOME=${_aaHome};JAHSHAKA_DATA_ROOT=${_aaHome}/.local/share/Jahshaka"
    FIXTURES_REQUIRED aaProfileHome
    LABELS "scripting"
    TIMEOUT 60)
