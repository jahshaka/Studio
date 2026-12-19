# THE REFEREE's ROWS (PHOTON-REBUILD S0: the lead repo's SPECS/PHOTON_REBUILD_SPEC.md and SPECS/team/architect/DESIGN-photon-S0.md):
# a picture of the engine judged against a converged reference of the same view.

# reference.law_arithmetic.<proof> (S0 a1) - the law's arithmetic (src/referee/referencelaw.h: bias, outside, structure,
# the key) on SYNTHETIC pictures, ONE ROW PER PROOF (test_reference_law.cpp's head: which arms each runs; every arm and
# every seed kept): terms (each defect fails by its own term, pure noise and an exact engine by none), key (a stale or
# missing key and a reference with no two halves refuse), correlated / correlatedwide (correlated take noise: 0 false reds
# in 80 and 60 counted seeds), cards (STRUCTURE sees the cards' pattern under correlated and frozen error), frozen (a shared
# white error is OUTSIDE's and BIAS's, never STRUCTURE's), skew (OUTSIDE's like-neighbour pool holds a right tracer's SKEWED
# batch means, smooth and at sharp noise edges, and fails an engine whose noise is 3x its stated SE). CPU only; the
# derivations in the header and the row.
add_executable(test_reference_law test_reference_law.cpp)
set_target_properties(test_reference_law PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
target_include_directories(test_reference_law PRIVATE ${CMAKE_SOURCE_DIR}/src/referee
                           ${CMAKE_SOURCE_DIR}/irisgl/engine/include)   # displaycode.h's one home: Reference.h (std only)
# PHOTON-S0R: stripes (OUTSIDE at dense noise edges, 256^2: the median classifier and the halves' measured null), fireflies
# (a published-SE take with clustered outliers: OUTSIDE refused by name; its Gaussian control judged), hits (THE HIT-COUNT
# FLOOR: the Poisson tail's closed form; the 1 cm lamp's 0.05 hits refused by name, red with the floor removed).
foreach(_proof terms key correlated correlatedwide cards frozen skew stripes fireflies hits)
  add_test(NAME reference.law_arithmetic.${_proof} COMMAND test_reference_law --row ${_proof})
  set_tests_properties(reference.law_arithmetic.${_proof} PROPERTIES TIMEOUT 60 LABELS "reference")
  jah_no_display(reference.law_arithmetic.${_proof})
endforeach()

# reference.material_parity.<light> (S0 a4; the design's § 6 "THE ONE MEASUREMENT") - THE RASTER's DIRECT LIGHT AGAINST
# THE REFERENCE: a plane filling the view wears each of a twelve-material ladder (dielectric and metal, roughness 0.1 /
# 0.5 / 0.9, albedo light and dark) under ONE light of the row's type (a directional, a point and a spot as their
# sized spheres, a rect area light); the raster's linear radiance (GI off, no reflection, a black sky, shadows on, no occluder) against the
# reference's emit + direct_d + direct_s by the one law: the bias over the ladder within 1 % + its own error, each
# channel; each material's numbers printed; a control (the reference without direct_s) outside the bar.
# test_reference_material_parity.cpp derives each part. One light type a row.
add_executable(test_reference_material_parity test_reference_material_parity.cpp)
set_target_properties(test_reference_material_parity PROPERTIES
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    BUILD_RPATH "${OGRE_NEXT_PREFIX}/lib" INSTALL_RPATH "${OGRE_NEXT_PREFIX}/lib")
target_compile_definitions(test_reference_material_parity PRIVATE
    JAHSHAKA_TEST_PLUGIN_DIR="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_TEST_MEDIA_DIR="${JAHSHAKA_MEDIA_DIR}/")
target_link_libraries(test_reference_material_parity PRIVATE JahshakaEngine)
add_dependencies(test_reference_material_parity JahshakaEngineMedia)
foreach(_light directional point spot rect)
  jah_gpu_row(reference.material_parity.${_light} CLASS engine FRAMES 49 COMMAND test_reference_material_parity ${_light}
           WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
  set_tests_properties(reference.material_parity.${_light} PROPERTIES TIMEOUT 60 LABELS "reference")
endforeach()
