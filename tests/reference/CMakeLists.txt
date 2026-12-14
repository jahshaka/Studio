# THE REFEREE's ROWS (PHOTON-REBUILD S0: the lead repo's SPECS/PHOTON_REBUILD_SPEC.md and SPECS/team/architect/DESIGN-photon-S0.md):
# a picture of the engine judged against a converged reference of the same view.

# reference.law_arithmetic (S0 a1) - the law's arithmetic (tests/support/referencelaw.h: bias, outside, structure, the key)
# on SYNTHETIC pictures: pure noise (white, at 64^2, and spatially correlated: a counted 80-seed sweep) and an exact engine
# pass; a bias, an offset, a scale, structured errors (blocks, the cards' bricks, a patch, 2 x 2 quads, a pixel checker)
# and excess noise each fail by their own term; a stale key refuses. CPU only; the derivations in the header and the row.
add_executable(test_reference_law test_reference_law.cpp)
set_target_properties(test_reference_law PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
target_include_directories(test_reference_law PRIVATE ${CMAKE_SOURCE_DIR}/tests/support)
target_link_libraries(test_reference_law PRIVATE Qt6::Core)
add_test(NAME reference.law_arithmetic COMMAND test_reference_law)
set_tests_properties(reference.law_arithmetic PROPERTIES TIMEOUT 60 LABELS "reference")
jah_no_display(reference.law_arithmetic)
