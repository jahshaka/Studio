# Sockets (CAMERAS_SPEC §5 / phase 4 — owner decision D9).
#
# sockets.document (archived: archive/tests/sockets)  the socket maths against hand-computed matrices, the
#                   bind-pose fallback (no engine at all), every refusal, the
#                   stale cases, duplication, the scene's attachment
#                   registry, and the avatar module's bone-name table. Pure
#                   iris:: + avatarsockets.cpp, offscreen.
# sockets.render (archived: archive/tests/sockets)    the same thing through the WHOLE chain — engine pose ->
#                   mirror read-back -> resolver -> applyCamera -> pixels. A
#                   camera on an animated bone must photograph a different shot
#                   as the rig moves, and a detached one must not.
# sockets.e2e       the verbs in the real binary: node.addSocket / sockets /
#                   attachToSocket / detachFromSocket / removeSocket,
#                   avatar.addSockets, camera.screenshot, the refusals, undo,
#                   and the save/close/open round trip through the real writer
#                   and reader.

find_package(Qt6 REQUIRED COMPONENTS Gui OpenGL)

# ---- sockets.e2e (an arm of pool.host_low, below) ---------------------------
# The script is CONFIGURED, not copied: a --script run has no way to read the
# environment, and the rigged fixture lives in the source tree, which a build
# tree has no fixed relation to.
set(JAHSHAKA_SOCKETS_RIG "${CMAKE_SOURCE_DIR}/tests/avatar/fixtures/rig2.glb")
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/scripts/e2e_sockets.js.in
               ${CMAKE_CURRENT_BINARY_DIR}/e2e_sockets.js @ONLY)

# pool.host_low — THE HEADLESS HOST FOR A LOW / NO-NEEDS VERB ROW (TEST-STREAMLINE-1 3a item 3): the arm is
# sockets.e2e's script, unchanged, on `--headless --render-offscreen`. Registered HERE: the sockets script is configured
# by this directory. A pool since block B; the arm's second is block B's MEASURED arm wall in the pool
# (0.90 s, rounded up). Its second arm, offscreen_isolation, is declared in tests/perf (TEST-COST-1 B1).
jah_pool_arm(host_low sockets ${CMAKE_CURRENT_BINARY_DIR}/e2e_sockets.js 1)
jah_add_pool(host_low TIER low NEEDS NONE NEEDS_WHY "socket verbs, camera.screenshot returns a shot (no picture claim)"
             APP_ARGS ${JAH_HOST_ARGS} LABELS "scripting")
set_property(TEST pool.host_low PROPERTY JAHSHAKA_TEST_FRAMES 996)   # the row's measured 509, + perf.offscreen_isolation's row's 487 (TEST-COST-1 B1)
# THE SHIP SET (the lead's ruling, TEST-COST-1 B1): the pool carries its arms' ship rows' laws - perf.offscreen_isolation's,
# and sockets.e2e's, which left the ship set when it joined this pool.
jah_ship_row(pool.host_low)

