# THE REFEREE's ROWS (PHOTON-REBUILD S0: the lead repo's SPECS/PHOTON_REBUILD_SPEC.md and SPECS/team/architect/DESIGN-photon-S0.md):
# a picture of the engine judged against a converged reference of the same view.

# reference.law_arithmetic.<proof> (S0 a1) - the law's arithmetic (tests/support/referencelaw.h: bias, outside, structure,
# the key) on SYNTHETIC pictures, ONE ROW PER PROOF (test_reference_law.cpp's head: which arms each runs; every arm and
# every seed kept): terms (each defect fails by its own term, pure noise and an exact engine by none), key (a stale or
# missing key and a reference with no two halves refuse), correlated / correlatedwide (correlated take noise: 0 false reds
# in 80 and 60 counted seeds), cards (STRUCTURE sees the cards' pattern under correlated and frozen error), frozen (a shared
# white error is OUTSIDE's and BIAS's, never STRUCTURE's), skew (OUTSIDE's like-neighbour pool holds a right tracer's SKEWED
# batch means, smooth and at sharp noise edges, and fails an engine whose noise is 3x its stated SE). CPU only; the
# derivations in the header and the row.
add_executable(test_reference_law test_reference_law.cpp)
set_target_properties(test_reference_law PROPERTIES CXX_STANDARD 17 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
target_include_directories(test_reference_law PRIVATE ${CMAKE_SOURCE_DIR}/tests/support)
target_link_libraries(test_reference_law PRIVATE Qt6::Core)
foreach(_proof terms key correlated correlatedwide cards frozen skew)
  add_test(NAME reference.law_arithmetic.${_proof} COMMAND test_reference_law --row ${_proof})
  set_tests_properties(reference.law_arithmetic.${_proof} PROPERTIES TIMEOUT 60 LABELS "reference")
  jah_no_display(reference.law_arithmetic.${_proof})
endforeach()
