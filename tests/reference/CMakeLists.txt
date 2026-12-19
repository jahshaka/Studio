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
# PHOTON-S0R: stripes (OUTSIDE at dense noise edges, 256^2: the median classifier and the halves' measured null), hits
# (THE HIT-COUNT FLOOR: the Poisson tail's closed form; the 1 cm lamp's 0.05 hits refused by name, red with the floor
# removed). The firefly law (a published SE's heavy tail) is S2's: no row here.
foreach(_proof terms key correlated correlatedwide cards frozen skew stripes hits)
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

# reference.<scene>.<term> (S0 b1; the lead's ruling of 2026-12-19, "HOW THE REFEREE JUDGES PHOTON") - PHOTON's BASELINE
# AGAINST THE REFEREE, as MEASURE rows (label `measure`: the full check and on demand, never gating a landing): the
# environment at its stop, 256 x 256, the engine's own picture of the term (whole, indirect_d: the Diffuse view,
# indirect_s: the Reflections view) at rest, against the box's STORED take (tests/reference/reference_takes.sh, a `card`
# job; the store injected as JAH_REFERENCE_STORE) by the one law - the LAW triple bias / outside / structure per channel
# printed. Each LAW outside its bar is a (finding) in the lead repo's SPECS/OPEN_REDS.md naming the row and the stage that
# rebuilds its part (S3 the cards, S5 the gather, S6 the reflection); that stage turns its row into a gating one (E2).
# photon-room: the matte closed-form room (diffuse); flat-mirror: its shell with a roughness-0 mirror and a checker floor.
# reference_measure.sh derives each step.
if(TARGET jahlab)
  # the frames each draws, measured (spikes/photon-s0s/m1): photon-room rests in 291 + 2 (the float readback) + 100 (the
  # takes 5 x the gather's history 10 apart); flat-mirror: its real view holds in ~1,400 frames (tests/rtreflect/
  # flat_mirror.sh's measure) + 2 + 100 - its own rest is measured when its take converges (spikes/photon-s0s/REPORT.md)
  set(_frames_photon_room FRAMES 393)
  set(_frames_flat_mirror FRAMES 1502)
  foreach(_scene "photon-room;photon_room" "flat-mirror;flat_mirror")
    list(GET _scene 0 _env)
    list(GET _scene 1 _file)
    foreach(_term whole indirect_d indirect_s)
      jah_gpu_row(reference.${_file}.${_term} CLASS engine ${_frames_${_file}}
          COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/reference_measure.sh $<TARGET_FILE:jahlab>
                  ${CMAKE_CURRENT_BINARY_DIR}/work/${_file}.${_term} ${_env} ${_file} ${_term})
      set_tests_properties(reference.${_file}.${_term} PROPERTIES TIMEOUT 60 LABELS "measure;reference")
      jah_builds(none ROWS reference.${_file}.${_term})   # (jahlab, its command's binary, alone)
    endforeach()
  endforeach()
endif()
