# Particle mirroring: engine billboard verbs (BillboardSet2) + the SceneMirror
# branch that pushes document-simulated particles into them, verified by pixels.
# Links IrisGL (Qt) AND JahshakaEngine like the mirror suite.
find_package(Qt6 REQUIRED COMPONENTS Gui OpenGL)
add_executable(test_particles test_particles.cpp ${CMAKE_SOURCE_DIR}/irisgl/mirror/scenemirror.cpp)
set_target_properties(test_particles PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF CXX_STANDARD 17
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_include_directories(test_particles PRIVATE ${CMAKE_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/src
   ${CMAKE_SOURCE_DIR}/irisgl
    ${CMAKE_SOURCE_DIR}/irisgl/thirdparty/bullet3/src)
target_compile_definitions(test_particles PRIVATE
    JAHSHAKA_SOURCE_DIR="${CMAKE_SOURCE_DIR}" JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}" JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_particles PRIVATE IrisGL JahshakaEngine Qt6::Gui Qt6::OpenGL)
add_dependencies(test_particles JahshakaEngineMedia)
jah_gpu_row(particles.document_to_engine SHIP CLASS engine COMMAND test_particles WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(particles.document_to_engine PROPERTIES JAHSHAKA_TEST_FRAMES 357)   # the frames it renders, counted 2026-10-12 (TESTING-SPEED-B4)
set_tests_properties(particles.document_to_engine PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60 LABELS "particles")

# particles.ring_full_handles — a full ParticleFX2 ring never hands one slot to two allocations (OGRE-BUMP-2; upstream
# c5d535f3c): setBillboards' shape (fill to capacity, free from the back, grow again) on a never-initialised billboard
# definition. Pure OgreMain and a bare Root: no engine, no render system, no display, no GPU - display-free and in the
# leak lane; sub-second (the header of test_particles_ring.cpp says what each check proves).
add_executable(test_particles_ring test_particles_ring.cpp)
set_target_properties(test_particles_ring PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    BUILD_RPATH   "${OGRE_NEXT_PREFIX}/lib"
    INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_link_libraries(test_particles_ring PRIVATE OgreNext)
# THE SHIFT LAW (case (f)): the header's bitset searches compile into this target; a shift by the type's width aborts it.
target_compile_options(test_particles_ring PRIVATE -fsanitize=shift -fno-sanitize-recover=shift)
target_link_options(test_particles_ring PRIVATE -fsanitize=shift)
add_test(NAME particles.ring_full_handles COMMAND test_particles_ring
         WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(particles.ring_full_handles PROPERTIES TIMEOUT 60 LABELS "particles")
jah_no_display(particles.ring_full_handles)
jah_lsan_lane(particles.ring_full_handles)

# engine.particles_pfx2 — THE PLAIN ROW (restored by TEST-COST-1 stage C from archive/tests/engine): every landing runs
# the suite's laws here; its sanitised twin below runs them at the stage close.
add_executable(test_particles_pfx2 test_particles_pfx2.cpp)
set_target_properties(test_particles_pfx2 PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_include_directories(test_particles_pfx2 PRIVATE ${CMAKE_SOURCE_DIR})
target_compile_definitions(test_particles_pfx2 PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}" JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_particles_pfx2 PRIVATE JahshakaEngine Qt6::Gui)
add_dependencies(test_particles_pfx2 JahshakaEngineMedia)
jah_gpu_row(engine.particles_pfx2 CLASS engine COMMAND test_particles_pfx2
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(engine.particles_pfx2 PROPERTIES JAHSHAKA_TEST_FRAMES 1062)   # the frames it renders, counted 2026-10-12 (TESTING-SPEED-B4)
set_tests_properties(engine.particles_pfx2 PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60 LABELS "particles")

# The same suite over the SANITISED copy of the backend (tests/engine defines
# JahshakaEngineAsan; tests/ adds engine before particles). Particle definitions
# outlive their nodes by design and their datablocks are destroyed after the
# SceneManager — exactly the shape of lifecycle that hides read-after-destroy, so it
# gets the same treatment the engine suite gets.
if(JAHSHAKA_ASAN)
    add_executable(test_particles_pfx2_asan test_particles_pfx2.cpp)
    set_target_properties(test_particles_pfx2_asan PROPERTIES
        AUTOMOC OFF AUTOUIC OFF AUTORCC OFF CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
        BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
    target_include_directories(test_particles_pfx2_asan PRIVATE ${CMAKE_SOURCE_DIR})
    target_compile_definitions(test_particles_pfx2_asan PRIVATE
        JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}" JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
    target_compile_options(test_particles_pfx2_asan PRIVATE -fsanitize=address -fno-omit-frame-pointer)
    target_link_options(test_particles_pfx2_asan PRIVATE -fsanitize=address)
    target_link_libraries(test_particles_pfx2_asan PRIVATE JahshakaEngineAsan Qt6::Gui)
    jah_on_demand(test_particles_pfx2_asan)   # out of the default build: built by the rows that run it (tests/CMakeLists.txt)
    add_dependencies(test_particles_pfx2_asan JahshakaEngineMedia)
    jah_gpu_row(engine.particles_pfx2_asan CLASS engine COMMAND test_particles_pfx2_asan
             WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
    set_tests_properties(engine.particles_pfx2_asan PROPERTIES JAHSHAKA_TEST_FRAMES 1062)   # the frames it renders, counted 2026-10-12 (TESTING-SPEED-B4)
    # Leak detection off for the same reason the engine suite turns it off: the
    # only leaks are libdbus allocations behind the Vulkan loader.
    # `long` (TEST-COST-1 stage C): the sanitised twin runs in the stage-close full job; engine.particles_pfx2 at every
    # landing.
    set_tests_properties(engine.particles_pfx2_asan PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;${JAH_ASAN_ENGINE_OPTIONS}"
        TIMEOUT 60 LABELS "particles;long")
endif()

