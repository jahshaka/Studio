# jahlab's rows (LAB-1; SPECS/LAB_1_SPEC.md stage 1). The lab is a binary of its own (irisgl/lab), so its rows run IT:
# each is a short driver script over the real jahlab, on the rig's display (Ogre-Next's Vulkan connects to $DISPLAY
# at boot even for an offscreen view), booting warm on the fixtures' shared shader cache (CLASS engine: the harness
# hands JAHSHAKA_SHADER_CACHE_DIR over and jahlab honours it).
if(NOT TARGET jahlab)
    return()
endif()

# lab.boots_and_shoots — `jahlab --headless --script` on the kit-bashed box set (tests/meshbake's kitBash() as an OBJ,
# kitbash_obj.py): loads, bakes into the lab's data root, Triangles view, 30 frames, a PNG, the status JSON (the cut
# drew, its pixels are on screen); a second run of the same script hits the bake cache (no parse, no bake) and cuts the
# same. Two runs of 41 frames.
jah_gpu_row(lab.boots_and_shoots SHIP CLASS engine FRAMES 82
    COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/boots_and_shoots.sh $<TARGET_FILE:jahlab>
            ${CMAKE_CURRENT_BINARY_DIR}/work/boots_and_shoots
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(lab.boots_and_shoots PROPERTIES TIMEOUT 60 LABELS "lab")

# lab.monitor (PHOTON-7, the step before stage 10) — `jahlab monitor`: the engine's own frame monitor per frame from the
# lab on photon-area (Epic, rays on): every GI phase named with a positive time, and every frame's top-level passes and
# rows adding up to its busy GPU span (monitor.sh). The boot's 30 frames, a 60-frame settle, a lamp step's 30.
# LAW (4) IS JUDGED ON THIS PROCESS's OWN TIMESTAMP SPANS - A FOREIGN CONTEXT's SLICE IS NOT A GAP (the landing audit's
# F6, 2026-11-04; the derivation in monitor.sh): a slice of another context is one contiguous interval, so it lands in ONE of
# our spans - (4a) the frame's unnamed time less its widest gap, per frame; (4b) the widest gap and each enclosing row's own
# time by their median over the judged frames. It replaces block C's relabel to `measure` (the row read FAIL alone on a card
# a desktop browser shared: an excluded row, CODING_RULES §1); a guard again, run where its diff reaches it.
jah_gpu_row(lab.monitor CLASS engine FRAMES 127
    COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/monitor.sh $<TARGET_FILE:jahlab> ${CMAKE_CURRENT_BINARY_DIR}/work/monitor
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(lab.monitor PROPERTIES TIMEOUT 60 LABELS "lab")

# lab.card_set_binds (PHOTON-7 stage 10-3, F3 and its fit; HISTORY-1 stage 3) - THE REST SET IS THE POSE's AT ONE FRUSTUM,
# BY THREE PATHS, WHERE THE ATLAS BINDS: atom-street at 1920 x 1080 (its demand fills the 256 pages), at rest at the
# street's pose, then a far pose and back, then the far pose a frame longer and back (the other read-back phase); the set
# back at the pose is the first rest's both times (card_set_binds.sh). 2001 frames.
jah_gpu_row(lab.card_set_binds CLASS engine FRAMES 2001
    COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/card_set_binds.sh $<TARGET_FILE:jahlab> ${CMAKE_CURRENT_BINARY_DIR}/work/card_set_binds
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(lab.card_set_binds PROPERTIES TIMEOUT 60 LABELS "lab")

# lab.script_stops (URGENT #50) — A REFUSED SCRIPT LINE STOPS THE SCRIPT, nonzero, naming the line and its reason; a
# `try` line opts out (script_stops.sh). Three sessions of a frame on photon-contact at 320x180.
jah_gpu_row(lab.script_stops CLASS engine FRAMES 3
    COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/script_stops.sh $<TARGET_FILE:jahlab>
            ${CMAKE_CURRENT_BINARY_DIR}/work/script_stops
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(lab.script_stops PROPERTIES TIMEOUT 60 LABELS "lab")

# lab.verb_files (LAB-PATHS-1, the lead's ruling 13) — A VERB's FILE IS THE DATA ROOT's AND EXISTS ONLY WHEN THE VERB ANSWERED:
# from an empty cwd, colourpick and histdump whose checks fail leave no file anywhere; sideshares, pick, and colourpick and
# histdump with their arms on (LAB-PATHS-2) write under the data root, never the cwd; a refused monitor and a cards read with
# the surface cache off (LAB-PATHS-3) leave no file, cards after frames answers (verb_files.sh). One session of 15
# frames on photon-contact at 320x180.
jah_gpu_row(lab.verb_files CLASS engine FRAMES 15
    COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/verb_files.sh $<TARGET_FILE:jahlab> ${CMAKE_CURRENT_BINARY_DIR}/work/verb_files
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(lab.verb_files PROPERTIES TIMEOUT 60 LABELS "lab")

# lab.envs_build (stage 2) — `jahlab --env-check` per environment, the eight in parallel (envs_build.sh): each builds
# (its meshes through the bake's stages) under 5 s, and rebuilds AND re-bakes deterministically: the same seed gives
# the same triangle count, scene hash and bake hash (the bake pool's threaded output), the next seed another hash. CPU.
add_test(NAME lab.envs_build COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/envs_build.sh $<TARGET_FILE:jahlab>
         WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(lab.envs_build PROPERTIES TIMEOUT 60 LABELS "lab" JAHSHAKA_TEST_FRAMES 0)
jah_no_display(lab.envs_build)

# lab.sky_verb (PHOTON-7-9A) — THE SKY VERB's grammar and value rule (test_lab_sky_verb.cpp says the law): `sky
# brightness|rayleigh <v>` parses, its value a plain decimal in the document's 0..10, refused outside it, never clamped.
# The parser compiles alone (irisgl/lab/labcommands.cpp): a CPU code row.
add_executable(test_lab_sky_verb test_lab_sky_verb.cpp ${CMAKE_SOURCE_DIR}/irisgl/lab/labcommands.cpp)
set_target_properties(test_lab_sky_verb PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
target_include_directories(test_lab_sky_verb PRIVATE ${CMAKE_SOURCE_DIR}/irisgl/lab)
add_test(NAME lab.sky_verb COMMAND test_lab_sky_verb)
set_tests_properties(lab.sky_verb PROPERTIES TIMEOUT 60 LABELS "lab" JAHSHAKA_TEST_FRAMES 0)
jah_no_display(lab.sky_verb)

# lab.routes_verb (PHOTON-7-9A) — THE LAB's ROUTE DECLARATION (test_lab_routes_verb.cpp says the law: enginetest::
# requireRoutes' own - the chain and the pause exact, a declared product live by the 16th frame). The parser and the judge
# compile alone (irisgl/lab/labcommands.cpp): a CPU code row.
add_executable(test_lab_routes_verb test_lab_routes_verb.cpp ${CMAKE_SOURCE_DIR}/irisgl/lab/labcommands.cpp)
set_target_properties(test_lab_routes_verb PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
target_include_directories(test_lab_routes_verb PRIVATE ${CMAKE_SOURCE_DIR}/irisgl/lab)
add_test(NAME lab.routes_verb COMMAND test_lab_routes_verb)
set_tests_properties(lab.routes_verb PROPERTIES TIMEOUT 60 LABELS "lab" JAHSHAKA_TEST_FRAMES 0)
jah_no_display(lab.routes_verb)

# lab.js_verbs (LAB-SCRIPTS-1 stage 1) — THE `js` VERB's grammar and its keys (test_lab_js_verbs.cpp says the law): `js load
# <path> | run | next | clear` parse, their wrong shapes are refused with a reason, F9 / F10 are `js run` / `js next`. The
# parser compiles alone (irisgl/lab/labcommands.cpp): a CPU code row.
add_executable(test_lab_js_verbs test_lab_js_verbs.cpp ${CMAKE_SOURCE_DIR}/irisgl/lab/labcommands.cpp)
set_target_properties(test_lab_js_verbs PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
target_include_directories(test_lab_js_verbs PRIVATE ${CMAKE_SOURCE_DIR}/irisgl/lab)
add_test(NAME lab.js_verbs COMMAND test_lab_js_verbs)
set_tests_properties(lab.js_verbs PROPERTIES TIMEOUT 60 LABELS "lab" JAHSHAKA_TEST_FRAMES 0)
jah_no_display(lab.js_verbs)

# lab.strip_hits (LAB-SCRIPTS-1 stage 2) — THE BUTTON STRIP's GEOMETRY (test_lab_strip_hits.cpp says the law): a click's
# strip pixel maps to its button's command line - Run `js run`, Load `js next`, Clear `js clear` - its edges exact, nothing
# between the buttons or off the strip. The table compiles alone (irisgl/lab/labcommands.cpp): a CPU code row.
add_executable(test_lab_strip_hits test_lab_strip_hits.cpp ${CMAKE_SOURCE_DIR}/irisgl/lab/labcommands.cpp)
set_target_properties(test_lab_strip_hits PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
target_include_directories(test_lab_strip_hits PRIVATE ${CMAKE_SOURCE_DIR}/irisgl/lab)
add_test(NAME lab.strip_hits COMMAND test_lab_strip_hits)
set_tests_properties(lab.strip_hits PROPERTIES TIMEOUT 60 LABELS "lab" JAHSHAKA_TEST_FRAMES 0)
jah_no_display(lab.strip_hits)

# lab.until_verb (LAB-UNTIL) — THE UNTIL VERB WAITS ON ONE PUBLISHED FIELD (test_lab_until_verb.cpp says the law):
# `until <status key> >=|== <number> <bound>` parses, reads the number at its dotted key of the `status` verb's JSON line,
# and returns on the frame the field first satisfies the comparison - refused past the bound. The parser and the wait
# compile alone (irisgl/lab/labcommands.cpp): a CPU code row.
add_executable(test_lab_until_verb test_lab_until_verb.cpp ${CMAKE_SOURCE_DIR}/irisgl/lab/labcommands.cpp)
set_target_properties(test_lab_until_verb PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
target_include_directories(test_lab_until_verb PRIVATE ${CMAKE_SOURCE_DIR}/irisgl/lab)
add_test(NAME lab.until_verb COMMAND test_lab_until_verb)
set_tests_properties(lab.until_verb PROPERTIES TIMEOUT 60 LABELS "lab" JAHSHAKA_TEST_FRAMES 0)
jah_no_display(lab.until_verb)

# lab.js_folder (LAB-SCRIPTS-1 stage 2, the lead's ruling on Load) — THE SCRIPTS FOLDER Load walks (test_lab_js_folder.cpp
# says the law): every .js in bytewise order, re-read at every press (files added or deleted between presses seen),
# wrapping; an empty folder answers `no scripts in <folder>`. irisgl/lab/labscripts.cpp compiles alone: a CPU code row.
add_executable(test_lab_js_folder test_lab_js_folder.cpp ${CMAKE_SOURCE_DIR}/irisgl/lab/labscripts.cpp)
set_target_properties(test_lab_js_folder PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
target_include_directories(test_lab_js_folder PRIVATE ${CMAKE_SOURCE_DIR}/irisgl/lab)
add_test(NAME lab.js_folder COMMAND test_lab_js_folder)
set_tests_properties(lab.js_folder PROPERTIES TIMEOUT 60 LABELS "lab" JAHSHAKA_TEST_FRAMES 0)
jah_no_display(lab.js_folder)

# lab.building_rows (SHADER-SYSTEM-1 lab 0.4) — THE LAB SAYS WHAT IT BUILDS (test_lab_building_rows.cpp says the law): the
# overlay's building row and the LAB BUILDING lines are words over the engine's ONE rule's rows - hidden at no work, never
# "0 left" or "done" while work remains, printed once per change, a batch's end seen once (lab 0.5's save). The overlay and
# the rule compile alone (irisgl/lab/laboverlay.cpp, irisgl/engine/src/BuildProgress.cpp): a CPU code row.
add_executable(test_lab_building_rows test_lab_building_rows.cpp ${CMAKE_SOURCE_DIR}/irisgl/lab/laboverlay.cpp
               ${CMAKE_SOURCE_DIR}/irisgl/engine/src/BuildProgress.cpp)
set_target_properties(test_lab_building_rows PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
target_include_directories(test_lab_building_rows PRIVATE ${CMAKE_SOURCE_DIR}/irisgl/lab ${CMAKE_SOURCE_DIR}/irisgl/engine/include)
add_test(NAME lab.building_rows COMMAND test_lab_building_rows)
set_tests_properties(lab.building_rows PROPERTIES TIMEOUT 60 LABELS "lab" JAHSHAKA_TEST_FRAMES 0)
jah_no_display(lab.building_rows)

# lab.strip_click (LAB-SCRIPTS-1 stage 2) — THE STRIP's RUN BUTTON RUNS THE SCRIPT: the lab in a WINDOW on the rig's display,
# a real click (xdotool) on Run is `js run` through the one parser; F9 is the control (strip_click.sh says the law). The
# first frame and 2 x 3 frames after the inputs - EXACTLY (--no-idle-frames: the window draws only what is asked).
jah_gpu_row(lab.strip_click CLASS engine FRAMES 7
    COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/strip_click.sh $<TARGET_FILE:jahlab> ${CMAKE_CURRENT_BINARY_DIR}/work/strip_click
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(lab.strip_click PROPERTIES TIMEOUT 60 LABELS "lab")

# lab.js_window_view (LAB-SCRIPTS-1 stage 1) — AN ENGINE SCRIPT DRAWS IN THE LAB's OWN VIEW: `jahlab --headless --js
# demo_spiral.js` on an empty lab world takes the view by lab.view(), draws its spiral and reads it; the lab's own shot
# after the run shows the same centre; 30 of the lab's frames read no folder; a second script drives the handed-in view
# and its destroy is refused (js_window_view.sh says the laws). The first frame, 240 of the script's, its read, 30 + 1 of
# the lab's own.
jah_gpu_row(lab.js_window_view CLASS engine FRAMES 273
    COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/js_window_view.sh $<TARGET_FILE:jahlab>
            ${CMAKE_CURRENT_BINARY_DIR}/work/js_window_view
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(lab.js_window_view PROPERTIES TIMEOUT 60 LABELS "lab")

# lab.js_rerun (LAB-SCRIPTS-1 stage 1) — A RUN IS A FRESH HOST: one lab runs a script twice, the file rewritten between;
# run 2 reads the new file in a fresh realm (js_rerun.sh says the laws). The lab's first frame only.
jah_gpu_row(lab.js_rerun CLASS engine FRAMES 1
    COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/js_rerun.sh $<TARGET_FILE:jahlab> ${CMAKE_CURRENT_BINARY_DIR}/work/js_rerun
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(lab.js_rerun PROPERTIES TIMEOUT 60 LABELS "lab")

# lab.js_run_twice (LAB-SCRIPTS-1, the lead's ask: THE TWICE-PRESSED DEMO) — RUN PRESSED TWICE STARTS CLEAN: the demo run
# twice in one lab draws the same 240th frame, every byte (js_run_twice.sh says the laws). The first frame, then twice
# the demo's 240 and its read.
jah_gpu_row(lab.js_run_twice CLASS engine FRAMES 483
    COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/js_run_twice.sh $<TARGET_FILE:jahlab> ${CMAKE_CURRENT_BINARY_DIR}/work/js_run_twice
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(lab.js_run_twice PROPERTIES TIMEOUT 60 LABELS "lab")

# lab.js_scene_held (LAB-SCRIPTS-1, the audit's item 5) — BETWEEN RUNS THE LAB HOLDS THE SCRIPT's LAST FRAME STILL: its
# own frames at +1 and +120 equal the script's last frame, every byte (js_scene_held.sh says the law). The first frame,
# js_cube.js's 3, then 1 + 119 of the lab's own.
jah_gpu_row(lab.js_scene_held CLASS engine FRAMES 124
    COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/js_scene_held.sh $<TARGET_FILE:jahlab> ${CMAKE_CURRENT_BINARY_DIR}/work/js_scene_held
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(lab.js_scene_held PROPERTIES TIMEOUT 60 LABELS "lab")

# lab.js_error_survives (LAB-SCRIPTS-1 stage 1) — A SCRIPT's ERROR NEVER ENDS THE LAB: a throwing script fails its run (and
# the process's exit), naming its line; the next script runs (js_error_survives.sh says the laws). The first frame only.
jah_gpu_row(lab.js_error_survives CLASS engine FRAMES 1
    COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/js_error_survives.sh $<TARGET_FILE:jahlab>
            ${CMAKE_CURRENT_BINARY_DIR}/work/js_error_survives
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(lab.js_error_survives PROPERTIES TIMEOUT 60 LABELS "lab")

# lab.js_view_given_back (LAB-SCRIPTS-1, the audit's F1) — A SCRIPT THAT TAKES THE VIEW AND FAILS BEFORE IT BINDS A SCENE
# GIVES IT BACK: the lab's world is shown again (its shot equal to the one before the run) and the overlay drawn over it
# (js_world_back.sh scene-less says the laws). On photon-room (low, gi off), NOT the empty world: an empty world is its
# background alone, which a scene-less view clears to as well - it cannot tell "given back" from "background only". The
# first frame, 2, then 1 + 1 of the lab's.
jah_gpu_row(lab.js_view_given_back CLASS engine FRAMES 5
    COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/js_world_back.sh $<TARGET_FILE:jahlab>
            ${CMAKE_CURRENT_BINARY_DIR}/work/js_view_given_back scene-less
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(lab.js_view_given_back PROPERTIES TIMEOUT 60 LABELS "lab")

# lab.js_clear_restores (LAB-SCRIPTS-1, ruling 8's sibling) — `js clear` PUTS THE LAB's WORLD BACK: its shot after the
# clear equals its shot before the script took the view, every byte (js_world_back.sh clear says the laws). On
# photon-room (low, gi off), NOT the empty world (lab.js_view_given_back says why). The first frame, 2, js_cube.js's 3,
# then 1 of the lab's own.
jah_gpu_row(lab.js_clear_restores CLASS engine FRAMES 7
    COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/js_world_back.sh $<TARGET_FILE:jahlab>
            ${CMAKE_CURRENT_BINARY_DIR}/work/js_clear_restores clear
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(lab.js_clear_restores PROPERTIES TIMEOUT 60 LABELS "lab")

# lab.js_world_neutral (LAB-SCRIPTS-1, the audit's F2) — A SCRIPT's PICTURE DOES NOT DEPEND ON THE LAB's WORLD: the demo's
# 240th frame is the same picture on an empty world and on photon-room (js_world_neutral.sh says the law). Two labs of
# the first frame, the demo's 240 and its read.
jah_gpu_row(lab.js_world_neutral CLASS engine FRAMES 484
    COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/js_world_neutral.sh $<TARGET_FILE:jahlab>
            ${CMAKE_CURRENT_BINARY_DIR}/work/js_world_neutral
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(lab.js_world_neutral PROPERTIES TIMEOUT 60 LABELS "lab")

# lab.js_no_overlay (LAB-SCRIPTS-1, the audit's F3) — A SCRIPTED FRAME NEVER CARRIES THE LAB's OVERLAY: js_cube.js's last
# frame is the same picture with the lab's overlay off and on (js_no_overlay.sh says the law). Two labs of the first
# frame, js_cube.js's 3 and 1 of the lab's own.
jah_gpu_row(lab.js_no_overlay CLASS engine FRAMES 10
    COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/js_no_overlay.sh $<TARGET_FILE:jahlab> ${CMAKE_CURRENT_BINARY_DIR}/work/js_no_overlay
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(lab.js_no_overlay PROPERTIES TIMEOUT 60 LABELS "lab")

# lab.js_log_prefixed (LAB-SCRIPTS-1, the lead's ruling on the audit's L4) — A SCRIPT's OUTPUT CANNOT FAKE THE LAB's LINES:
# every line it prints reads `LAB JS LOG: ...`; END, RUN, ok: and FAIL: are the lab's alone (js_log_prefixed.sh says
# the laws). The first frame only.
jah_gpu_row(lab.js_log_prefixed CLASS engine FRAMES 1
    COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/js_log_prefixed.sh $<TARGET_FILE:jahlab> ${CMAKE_CURRENT_BINARY_DIR}/work/js_log_prefixed
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(lab.js_log_prefixed PROPERTIES TIMEOUT 60 LABELS "lab")

# lab.js_watched_no_checks (LAB-SCRIPTS-1, ruling 8's window half) — IN THE WINDOW A SCRIPT THAT CHECKS NOTHING READS
# `ran: no checks`, the exit untouched (js_watched_no_checks.sh says the laws). The first frame only (--no-idle-frames).
jah_gpu_row(lab.js_watched_no_checks CLASS engine FRAMES 1
    COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/js_watched_no_checks.sh $<TARGET_FILE:jahlab>
            ${CMAKE_CURRENT_BINARY_DIR}/work/js_watched_no_checks
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(lab.js_watched_no_checks PROPERTIES TIMEOUT 60 LABELS "lab")

# lab.env_expectation_printed (stage 2) — `jahlab --env-list` prints every environment's law and its closed-form
# expectation at each dolly stop (22 / 88 / 177 / 354 m), every value a finite number. CPU only.
find_package(Python3 REQUIRED COMPONENTS Interpreter)

# lab.dolly_matches_probe (stage 3) — scripts/lab/dolly.sh on the kit-bashed box set at two stops: the dolly's table
# equals the engine's AtomDrawStatus at each stop (cut triangles, clusters, occluded objects) and the cut probe's drawn
# triangles equal that cut, +- 0. On the rig's display; the dolly takes the card's lock (re-entrant under a holder).
jah_gpu_row(lab.dolly_matches_probe CLASS engine FRAMES 30
    COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/dolly_matches_probe.sh $<TARGET_FILE:jahlab>
            ${CMAKE_CURRENT_BINARY_DIR}/work/dolly_matches_probe
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(lab.dolly_matches_probe PROPERTIES TIMEOUT 60 LABELS "lab")

# lab.stillness_runs (PHOTON-2 stage 0) — the stillness door through jahlab's `stillness` verb on photon-glass, with the
# path check, then the `move` and `lamp` verbs (stillness_runs.sh says what it asserts: the door's shape, never a bar).
# 960x540; 51 frames of move (the stop its last), 2 x 20 window frames, the 5-frame bridge, 7 frames of the verbs after.
jah_gpu_row(lab.stillness_runs CLASS engine FRAMES 104
    COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/stillness_runs.sh $<TARGET_FILE:jahlab>
            ${CMAKE_CURRENT_BINARY_DIR}/work/stillness_runs
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(lab.stillness_runs PROPERTIES TIMEOUT 60 LABELS "lab")

# lab.stillness_control (PHOTON-2 stage 0's fix round; RESTATED in PHOTON-7 stage 10) — THE NOTHING-MOVED CONTROL: from
# a teleport into photon-room, AFTER THE VIEW'S FIRST HOLD NOTHING CHANGES (every frame held, 0 codes, no GI row, its mask
# the held frame's own history count), the hold waits for the stop's one rest decision, and it comes within R3's own
# bound (stillness_control.sh says the laws). 960x540; a 300-frame window from the teleport.
jah_gpu_row(lab.stillness_control CLASS engine FRAMES 315
    COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/stillness_control.sh $<TARGET_FILE:jahlab>
            ${CMAKE_CURRENT_BINARY_DIR}/work/stillness_control
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(lab.stillness_control PROPERTIES TIMEOUT 60 LABELS "lab")

# lab.camera_cut (PHOTON-2 round 2, N3) — A CAMERA CUT RESTARTS THE HISTORIES (Lumen's rule: a view axis turning > 75
# degrees or the eye moving > 100 m in a frame): on photon-glass a 150 m teleport and a 90 degree snap step the gather's
# and the reflection's cut counters by one, a 50 m teleport by none (camera_cut.sh). Three door runs of 26 frames.
jah_gpu_row(lab.camera_cut CLASS engine FRAMES 78
    COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/camera_cut.sh $<TARGET_FILE:jahlab>
            ${CMAKE_CURRENT_BINARY_DIR}/work/camera_cut
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(lab.camera_cut PROPERTIES TIMEOUT 60 LABELS "lab")

# lab.no_self_drain (PHOTON-7's walk hitch) — NO DRAIN (the hitch step's bar): on photon-glass (boot 40 + a walk of 80
# under `monitor`) the walk crosses a field follow and a card capture, and the graphics queue counts no self-drain on any
# frame (the fork's JahQueueCounters); the submissions inside gi.plan / cards.tables(.pass) are printed (no_self_drain.sh).
jah_gpu_row(lab.no_self_drain CLASS engine FRAMES 120
    COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/no_self_drain.sh $<TARGET_FILE:jahlab>
            ${CMAKE_CURRENT_BINARY_DIR}/work/no_self_drain
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(lab.no_self_drain PROPERTIES TIMEOUT 60 LABELS "lab")

# lab.commit_reach (PHOTON-7's walk hitch, 2) — A SCROLL COMMIT COMPUTES ITS SLAB AND THE VOXELS WHOSE MARCH TOWARD A LIGHT
# MEETS A MOVED FACE: on photon-court (its sun, no lamp) a straight -z walk under `monitor`; every inner commit computes at
# most one face's band past its slab, where the light-blind rule computed two (commit_reach.sh).
jah_gpu_row(lab.commit_reach CLASS engine FRAMES 180
    COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/commit_reach.sh $<TARGET_FILE:jahlab>
            ${CMAKE_CURRENT_BINARY_DIR}/work/commit_reach
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(lab.commit_reach PROPERTIES TIMEOUT 60 LABELS "lab")

# lab.cold_first_frame (SHADER-SYSTEM-1 lab 0.3) — THE WATCHED WINDOW IS LIVE AT ONCE: a windowed jahlab drawing idle frames
# on a cold app cache is asynchronous, its ray pipelines started at boot; with every ray build held 60 frames
# (rays.buildHold) the window has presented >= 30 frames when the first one lands, and no frame joined one
# (cold_first_frame.sh says the laws and the control).
jah_gpu_row(lab.cold_first_frame CLASS engine FRAMES 121
    COLD "its subject is a windowed boot on a cold app cache: the lab's own, in a new data root"
    COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/cold_first_frame.sh $<TARGET_FILE:jahlab>
            ${CMAKE_CURRENT_BINARY_DIR}/work/cold_first_frame
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(lab.cold_first_frame PROPERTIES TIMEOUT 60 LABELS "lab")

# lab.warm_second_boot (SHADER-SYSTEM-1 lab 0.5) — THE LAB READS THE BOX's CACHE: two headless boots of photon-glass at
# Epic, each in a new data root; A (the control, no cache handed over) compiles and finds no pipeline blob; B, handed A's
# cache by --shader-cache-from, copies it in and compiles 0 shaders, its pipeline blob accepted with every layer loaded,
# A's directory unwritten (warm_second_boot.sh says the laws).
jah_gpu_row(lab.warm_second_boot CLASS engine FRAMES 42
    COLD "the cache is the subject: two boots on new data roots, the second seeded from the first's own cache"
    COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/warm_second_boot.sh $<TARGET_FILE:jahlab>
            ${CMAKE_CURRENT_BINARY_DIR}/work/warm_second_boot
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(lab.warm_second_boot PROPERTIES TIMEOUT 60 LABELS "lab")

# WHAT EACH SCRIPT ROW HERE NEEDS BUILT beyond the binary on its command line (jah_builds, tests/CMakeLists.txt): nothing.
jah_builds(none ROWS lab.envs_build)

# lab.reference_verb (PHOTON-REBUILD S0 a5) - THE REFEREE's VERB HOLDS ITS GUARDS (test_lab_reference_verb.cpp says each
# law): the lab's `reference` lines - parsed by labcommands.cpp, run by labreference.cpp, both compiled in - against an
# engine fixture's furnace with a lamp inside: the view's pinhole exact, a take converged and stored, the take against
# itself at bias and outside 0 exactly with the keys agreeing, an unconverged take refused, a comparison after the lamp
# moved refused for its stale key. The LAW lines ref.furnace.whole.<r|g|b>.* in the record. 4 frames.
if(UNIX AND NOT APPLE)
    add_executable(test_lab_reference_verb test_lab_reference_verb.cpp ${CMAKE_SOURCE_DIR}/irisgl/lab/labcommands.cpp
                   ${CMAKE_SOURCE_DIR}/irisgl/lab/labreference.cpp)
    set_target_properties(test_lab_reference_verb PROPERTIES
        AUTOMOC OFF AUTOUIC OFF AUTORCC OFF CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
        BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
    target_include_directories(test_lab_reference_verb PRIVATE ${CMAKE_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/irisgl/lab
                               ${CMAKE_SOURCE_DIR}/irisgl)   # labreference.cpp's "referee/..." (irisgl's own spelling)
    target_compile_definitions(test_lab_reference_verb PRIVATE
        JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
        JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
    target_link_libraries(test_lab_reference_verb PRIVATE JahshakaEngine)
    add_dependencies(test_lab_reference_verb JahshakaEngineMedia)
    jah_gpu_row(lab.reference_verb CLASS engine FRAMES 4
        COMMAND test_lab_reference_verb ${CMAKE_CURRENT_BINARY_DIR}/work/reference_verb
        WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
    set_tests_properties(lab.reference_verb PROPERTIES TIMEOUT 60 LABELS "lab")
endif()
