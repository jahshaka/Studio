# MirrorPrune.cmake — A BUILD's MEDIA IN bin/ IS A MIRROR OF ITS SOURCE SET (TEST-ARCHIVE-1, the lead's ruling 2026-12-03;
# forward-only: a file removed from the source is gone from every build, not only from a fresh one).
#
#   cmake -DSRC=<source dir> -DDST=<copy dir> [-DSET=<the set's hash>] -P MirrorPrune.cmake
#
# removes every file and directory under DST that SRC no longer has (SET is not read: CopyResources.cmake passes the
# source set's hash so that a removal changes the command and re-runs it). CopyResources.cmake runs it before its
# `copy_directory`, which only ever ADDS: without it the retired Showroom.zip stayed in bin/scenes/ of every build made
# before its removal, and ProjectManager::sampleNames() (it lists bin/scenes/*.zip) kept offering it.
# Its toy: source.mirror_prune (tests/hygiene/mirror_prune.sh).
if(NOT SRC OR NOT DST)
    message(FATAL_ERROR "MirrorPrune.cmake: -DSRC=<source dir> -DDST=<copy dir> are required")
endif()
if(NOT IS_DIRECTORY "${DST}")
    return()
endif()
file(GLOB_RECURSE _copied LIST_DIRECTORIES true RELATIVE "${DST}" "${DST}/*")
foreach(_rel IN LISTS _copied)
    if(NOT EXISTS "${SRC}/${_rel}" AND NOT IS_SYMLINK "${SRC}/${_rel}")
        file(REMOVE_RECURSE "${DST}/${_rel}")
    endif()
endforeach()
