# FRAMES (TESTING-SPEED-B1, 2026-10-12): every row here states JAHSHAKA_TEST_FRAMES — the frames its process(es) render,
# COUNTED on the Debug tree (an LD_PRELOAD count of Ogre::Root::_updateAllRenderTargets per row; an _asan twin = its
# twin's count; 0 = no engine frame): spikes/testing-speed-b1/frames.json, framecount/.
# SceneMirror tests: iris:: document -> engine, verified by pixels. Links IrisGL
# (Qt) AND JahshakaEngine — the only suite that spans the boundary, on purpose.
find_package(Qt6 REQUIRED COMPONENTS Gui OpenGL)
add_executable(test_scene_mirror test_scene_mirror.cpp ${CMAKE_SOURCE_DIR}/irisgl/mirror/scenemirror.cpp)
set_target_properties(test_scene_mirror PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF CXX_STANDARD 17
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_include_directories(test_scene_mirror PRIVATE ${CMAKE_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/src
   ${CMAKE_SOURCE_DIR}/irisgl
    ${CMAKE_SOURCE_DIR}/irisgl/thirdparty/bullet3/src)
target_compile_definitions(test_scene_mirror PRIVATE
    JAHSHAKA_SOURCE_DIR="${CMAKE_SOURCE_DIR}" JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}" JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_scene_mirror PRIVATE IrisGL JahshakaEngine Qt6::Gui Qt6::OpenGL)
add_dependencies(test_scene_mirror JahshakaEngineMedia)
jah_gpu_row(mirror.document_to_engine SHIP CLASS engine COMMAND test_scene_mirror WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(mirror.document_to_engine PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60 LABELS "mirror")
set_tests_properties(mirror.document_to_engine PROPERTIES JAHSHAKA_TEST_FRAMES 856)
# ...and on the new Photon (the switch-over gives it the row's name)
jah_gpu_row(mirror.document_to_engine_photon CLASS engine FRAMES 857 COMMAND test_scene_mirror photon WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(mirror.document_to_engine_photon PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60 LABELS "mirror")

# mirror.vr_proxies (archived: archive/tests/mirror) — THE WEARER, DRAWN AT THE DESK AND IN EVERY EYE (VR_SPEC
# §5 phase 4, lane VR-4). The two HAND markers the editor's VR preview shows
# (there is no head marker, by the owner's rule), the two-bit helper rule that
# decides which picture draws which furniture, and the proof that a helper-less
# picture — the Player's desktop window, a thumbnail, a user's screenshot — is
# byte-identical to one with no session at all.
#
# NEEDS NO RUNTIME: setVrProxies takes a VrStatus as data, so the suite hands it
# three poses and never asks OpenXR anything. The runtime half is vr.session (archived: archive/tests/vr).
# THE APP'S OWN MODEL RESOURCES, compiled into this suite (claim H, phase 4b
# stage 1): the mirror's default controller-model path is a qrc path
# (":/content/vr/meta-quest-touch-pro/left.obj"), so the suite that asserts the
# model is drawn must carry the same resource the app ships or it would be
# testing a path the product does not use.
qt6_add_resources(_vr_proxies_qrc ${CMAKE_SOURCE_DIR}/app/models.qrc)

# mirror.shader_clock_steps — THE MIRROR's CLOCKS COUNT GRID STEPS, NEVER SYNC CALLS (ONE-FRAME-1 stage 0, V2 plan 2.1;
# test_shader_clock.cpp says the law): the step cursor (a pure function of the clock), the shader clock through a real
# SceneMirror and focus smoothing's dt — a sync with no new step advances 0 (red on the base: +1 step per bare sync).
# The NULL render system and the offscreen platform: no display, no card.
add_executable(test_shader_clock test_shader_clock.cpp ${CMAKE_SOURCE_DIR}/irisgl/mirror/scenemirror.cpp)
set_target_properties(test_shader_clock PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF CXX_STANDARD 17
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
target_include_directories(test_shader_clock PRIVATE ${CMAKE_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/irisgl ${CMAKE_SOURCE_DIR}/irisgl/thirdparty/bullet3/src)
target_link_libraries(test_shader_clock PRIVATE IrisGL Qt6::Gui)
jah_document_graph(test_shader_clock)
add_test(NAME mirror.shader_clock_steps COMMAND test_shader_clock WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(mirror.shader_clock_steps PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60 LABELS "mirror")
jah_no_display(mirror.shader_clock_steps)

# mirror.final_refusal — A REFUSAL THE ENGINE WILL GIVE AGAIN IS TAKEN ONCE (SCRIPT-IN-ENGINE-1 2e e1, the audit's finding
# 1; test_mirror_final_refusal.cpp says the law): a document spot light naming a missing .ies, synced 8 times, is pushed
# and refused ONCE; a changed value is pushed again. A real SceneMirror on the NULL engine: no display, no card.
add_executable(test_mirror_final_refusal test_mirror_final_refusal.cpp ${CMAKE_SOURCE_DIR}/irisgl/mirror/scenemirror.cpp)
set_target_properties(test_mirror_final_refusal PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF CXX_STANDARD 17
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
target_include_directories(test_mirror_final_refusal PRIVATE ${CMAKE_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/irisgl ${CMAKE_SOURCE_DIR}/irisgl/thirdparty/bullet3/src)
target_link_libraries(test_mirror_final_refusal PRIVATE IrisGL Qt6::Gui)
jah_document_graph(test_mirror_final_refusal)
add_test(NAME mirror.final_refusal COMMAND test_mirror_final_refusal WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(mirror.final_refusal PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60 LABELS "mirror")
jah_no_display(mirror.final_refusal)

# mirror.final_refusal_asan — ITS SANITIZER TWIN (the confirm 3's E1, the lead's ruling): the same source and the mirror
# built with AddressSanitizer as its own target - the freed-lamp case (the confirm's D1: a fallback reading a document
# node that left and was freed) reads a freed block WITHOUT failing in the plain row; this twin is what goes red. The
# shape is skeletal.share_asan's (tests/skeletal/CMakeLists.txt:58-72): out of the default build, run through on_demand.sh;
# `long`: a feature's end and LONG, never the code loop (CODING_RULES § 5). The engine and IrisGL stay plain: the read
# is in this target's own objects (scenemirror.cpp), the free anywhere (the runtime intercepts every free).
if(JAHSHAKA_ASAN)
    add_executable(test_mirror_final_refusal_asan test_mirror_final_refusal.cpp ${CMAKE_SOURCE_DIR}/irisgl/mirror/scenemirror.cpp)
    set_target_properties(test_mirror_final_refusal_asan PROPERTIES
        AUTOMOC OFF AUTOUIC OFF AUTORCC OFF CXX_STANDARD 17
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
    target_include_directories(test_mirror_final_refusal_asan PRIVATE ${CMAKE_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/src
        ${CMAKE_SOURCE_DIR}/irisgl ${CMAKE_SOURCE_DIR}/irisgl/thirdparty/bullet3/src)
    target_link_libraries(test_mirror_final_refusal_asan PRIVATE IrisGL Qt6::Gui)
    jah_document_graph(test_mirror_final_refusal_asan)
    target_compile_options(test_mirror_final_refusal_asan PRIVATE -fsanitize=address -fno-omit-frame-pointer)
    target_link_options(test_mirror_final_refusal_asan PRIVATE -fsanitize=address)
    jah_on_demand(test_mirror_final_refusal_asan)   # out of the default build: built by the rows that run it (tests/CMakeLists.txt)
    _jah_on_demand_run(test_mirror_final_refusal_asan _run)
    add_test(NAME mirror.final_refusal_asan COMMAND ${_run} WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
    set_property(TEST mirror.final_refusal_asan PROPERTY JAH_BUILD_TARGETS ${_run_TARGET})
    set_tests_properties(mirror.final_refusal_asan PROPERTIES TIMEOUT 60 LABELS "mirror;long"
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;${JAH_ASAN_ENGINE_OPTIONS}")
    jah_no_display(mirror.final_refusal_asan)
endif()
