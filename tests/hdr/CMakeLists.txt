# tests/hdr - THE ROWS OF THIS FOLDER THAT STAY IN STUDIO's SUITE (they need the app, or die with the old module); the engine's
# rows, and the targets and sources both use, are irisgl/tests/hdr (WORKSPACE-CLEANUP 4B.5).
# hdr.bloom_showroom — NO FULL-WIDTH BAND IN THE PRODUCT (BLOOM-1, the app half of
# hdr.bloom_isotropic): Showroom from its own camera, the editor's "scene" shot with
# bloom and at bloomAmount 0; every row's two end pixels agree within 2 codes unless a
# pixel bright enough to bloom lies within a halo's reach of them. An app run on the
# rig's display; a FRESH home per run (the sample is imported). A whole-scene proof: a
# stage-close row (hdr.bloom_isotropic is the seconds-long merge guard of the same claim).
# TIER document: the sample opens at its own saved World (the product's picture,
# which a test tier would rewrite before the shot).
set(JAH_BLOOM_SHOWROOM "${CMAKE_SOURCE_DIR}/scenes/Showroom.zip")
configure_file(scripts/bloom_showroom.js.in ${CMAKE_CURRENT_BINARY_DIR}/bloom_showroom.js @ONLY)
set(_bloom_home ${CMAKE_CURRENT_BINARY_DIR}/e2e-home-bloom_showroom)
# (WARM: the boot's shader cache from the tree's shared app cache - cold, the row compiled every shader and ray
# pipeline it draws and sat at its 60 s cap on a loaded box; PHOTON-7 10-4: timed out there)
jah_fresh_home_fixture(hdr.bloom_showroom.fresh_home bloomShowroomHome "${_bloom_home}" WARM LABELS "scripting")
jah_host_args(hdr.bloom_showroom _host)   # (the headless host's command once block B switches it on: TEST-STREAMLINE-1 3a)
jah_gpu_row(hdr.bloom_showroom WARM_HOME "${_bloom_home}" SHIP CLASS app TIER document
         COMMAND $<TARGET_FILE:${CMAKE_PROJECT_NAME}> --script ${CMAKE_CURRENT_BINARY_DIR}/bloom_showroom.js ${_host}
         WORKING_DIRECTORY ${_bloom_home}/run)
set_tests_properties(hdr.bloom_showroom PROPERTIES
    FIXTURES_REQUIRED bloomShowroomHome
    TIMEOUT 60 LABELS "scripting"
    ENVIRONMENT "HOME=${_bloom_home};JAHSHAKA_DATA_ROOT=${_bloom_home}/.local/share/Jahshaka")
set_tests_properties(hdr.bloom_showroom PROPERTIES JAHSHAKA_TEST_FRAMES 413)
