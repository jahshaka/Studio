# tests/sky - THE ROWS OF THIS FOLDER THAT STAY IN STUDIO's SUITE (they need the app, or die with the old module); the engine's
# rows, and the targets and sources both use, are irisgl/tests/sky (WORKSPACE-CLEANUP 4B.5).
# sky.emits_what_it_shows — THE SKY LIGHT IS ONE GAIN ON THE SKY ITSELF (PHOTON-7 stage 10-3, R5): with no Sky Light
# the sky lights the scene (gain 1), and at every gain the sky and its light move together; R5b's dome arms (the author
# tool) and the drag then no sky. Mirror-linked: the
# document's Sky Light through the mirror is the product's path. The file header carries the laws.
add_executable(test_sky_emits test_sky_emits.cpp
    ${CMAKE_SOURCE_DIR}/irisgl/mirror/scenemirror.cpp)
set_target_properties(test_sky_emits PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_include_directories(test_sky_emits PRIVATE ${CMAKE_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/irisgl
    ${CMAKE_SOURCE_DIR}/irisgl/thirdparty/bullet3/src)
target_compile_definitions(test_sky_emits PRIVATE
    JAHSHAKA_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_sky_emits PRIVATE IrisGL JahshakaEngine Qt6::Gui)
add_dependencies(test_sky_emits JahshakaEngineMedia)
jah_gpu_row(sky.emits_what_it_shows CLASS engine COMMAND test_sky_emits
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(sky.emits_what_it_shows PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
                     TIMEOUT 60 LABELS "engine")
set_tests_properties(sky.emits_what_it_shows PROPERTIES JAHSHAKA_TEST_FRAMES 48)
# ...and on the new Photon (the switch-over gives it the row's name): with the GI off the metal's sky cube is its light
jah_gpu_row(sky.emits_what_it_shows_photon CLASS engine FRAMES 48 COMMAND test_sky_emits photon
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(sky.emits_what_it_shows_photon PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60 LABELS "engine")
