# tests/rtreflect - THE ROWS OF THIS FOLDER THAT STAY IN STUDIO's SUITE (they need the app, or die with the old module); the engine's
# rows, and the targets and sources both use, are irisgl/tests/rtreflect (WORKSPACE-CLEANUP 4B.5).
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

if(TARGET jahlab)
    # rtreflect.mirror_room_holds (the settle rebuild, sub-step C: the design's settle_bound) - A STILL MIRROR ROOM SETTLES
    # WITHIN THE STOP's BOUND: jahlab's mirror-hold at 960x540, the eye still from frame 1 - every texel stopped within
    # 1,024 + 3 rest frames of the stop windows' open (both rests), 0 codes moved after the hold, every settled texel's SE
    # within the shown pixel's bar, every capped texel's within a bounded value's variance bound (mirror_room_holds.sh says
    # the derivations; the capped count, share and SE printed). FRAMES: the two waits' caps and the 257 frames between.
    jah_gpu_row(rtreflect.mirror_room_holds CLASS engine FRAMES 4711
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/mirror_room_holds.sh $<TARGET_FILE:jahlab>
                ${CMAKE_CURRENT_BINARY_DIR}/work/mirror_room_holds
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(rtreflect.mirror_room_holds PROPERTIES TIMEOUT 60 LABELS "engine")
    jah_builds(none ROWS rtreflect.mirror_room_holds)   # (jahlab, its command's binary, alone)
    # rtreflect.settled_is_held (the settle rebuild, sub-step C: THE ARBITER) - SETTLED IS HELD, THE SCREEN INCLUDED: with
    # the product's AA on, from the frame the scene's arbiter reads settled (giAtRest) 0 px of the shown picture move
    # through the smoothed SMAA's own bound after it (settled_is_held.sh says the laws). 960x540, mirror-hold; one
    # session: the teleport, a 200-frame hold, a 30-frame walk in and a 700-frame still window.
    jah_gpu_row(rtreflect.settled_is_held CLASS engine FRAMES 932
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/settled_is_held.sh $<TARGET_FILE:jahlab>
                ${CMAKE_CURRENT_BINARY_DIR}/work/settled_is_held
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(rtreflect.settled_is_held PROPERTIES TIMEOUT 60 LABELS "engine")
    jah_builds(none ROWS rtreflect.settled_is_held)   # (jahlab, its command's binary, alone)
endif()

# rtreflect.shot_is_view (MIRROR-M1; DECISION-flat-mirror-decode.md ADDENDUM 4 point 2) - THE SHOT IS THE VIEW: at one pose
# of a still harness mirror scene (an empty project, the realistic sky, a polished mirror panel and two matte objects it
# reflects), the converged SCENE-grade editor.screenshot (the user's Screenshot button: a NEWBORN offscreen view that waits
# for its own reflection) on the new Photon equals the settled viewport's presented frame on the mirror within 3 SE (at
# most 1 % of its pixels over) and keeps its reflected edges' width (shot_is_view.py says the laws and derivations).
# RED-ONCE: ~/Developer/spikes/mirror-m1/red-once/rtreflect.shot_is_view.txt. FRAMES: the run's own (the viewport's
# settle 258 + the shot's 184 + the presented frame, the fold's frames and the project's boot; 14.1 s solo at 6799b9e90+).
set(_siv_home ${CMAKE_CURRENT_BINARY_DIR}/shot-is-view-home)
file(MAKE_DIRECTORY ${_siv_home}/run)
jah_gpu_row(rtreflect.shot_is_view WARM_HOME "${_siv_home}" CLASS app TIER epic NEEDS photon TEST_WINDOW FRAMES 3200
    COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/shot_is_view.sh $<TARGET_FILE:${CMAKE_PROJECT_NAME}> ${_siv_home}/run/work
    WORKING_DIRECTORY ${_siv_home}/run)
set_tests_properties(rtreflect.shot_is_view PROPERTIES TIMEOUT 60 LABELS "engine"
    ENVIRONMENT "HOME=${_siv_home};JAHSHAKA_DATA_ROOT=${_siv_home}/.local/share/Jahshaka")
jah_fresh_home_fixture(rtreflect.shot_is_view.fresh_home rtreflectShotIsViewHome "${_siv_home}" WARM LABELS "engine")
set_property(TEST rtreflect.shot_is_view APPEND PROPERTY FIXTURES_REQUIRED rtreflectShotIsViewHome)
jah_builds(none ROWS rtreflect.shot_is_view)   # (the app, its command's binary, alone)
