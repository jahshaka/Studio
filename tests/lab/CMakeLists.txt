# tests/lab - THE ROWS OF THIS FOLDER THAT STAY IN STUDIO's SUITE (they need the app, or die with the old module); the engine's
# rows, and the targets and sources both use, are irisgl/tests/lab (WORKSPACE-CLEANUP 4B.5).
find_package(Python3 REQUIRED COMPONENTS Interpreter)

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

# lab.commit_reach (PHOTON-7's walk hitch, 2) — A SCROLL COMMIT COMPUTES ITS SLAB AND THE VOXELS WHOSE MARCH TOWARD A LIGHT
# MEETS A MOVED FACE: on photon-court (its sun, no lamp) a straight -z walk under `monitor`; every inner commit computes at
# most one face's band past its slab, where the light-blind rule computed two (commit_reach.sh).
jah_gpu_row(lab.commit_reach CLASS engine FRAMES 180
    COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/commit_reach.sh $<TARGET_FILE:jahlab>
            ${CMAKE_CURRENT_BINARY_DIR}/work/commit_reach
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(lab.commit_reach PROPERTIES TIMEOUT 60 LABELS "lab")
