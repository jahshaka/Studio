# Sourced from https://stackoverflow.com/q/697560/996468
# Copy single files
macro(copy_files files)
foreach(file ${files})
    message(STATUS "Copying resource ${file}")
    file(COPY ${file} DESTINATION ${DestDir})
endforeach()
endmacro()

# Copy full directories
macro(copy_dirs dirs)
foreach(dir ${dirs})
    # Replace / at the end of the path (copy dir content VS copy dir)
    string(REGEX REPLACE "/+$" "" dirclean "${dir}")
    message(STATUS "Copying resource ${dirclean}")
    file(COPY ${dirclean} DESTINATION ${DestDir})
endforeach()
endmacro()

# THE DATA FOLDERS BESIDE THE BINARY ARE A MIRROR OF THE SOURCE SET (TEST-ARCHIVE-1, the lead's ruling 2026-12-03; forward-only:
# a file removed from app/ or scenes/ is gone from EVERY build, not only a fresh one). One target per folder, a dependency of
# the app (a build of the app alone syncs them), re-run when the set changes and only then: a file of it edited (DEPENDS),
# added or removed (the CONFIGURE_DEPENDS glob re-configures; the set's hash is in the command, so a removal re-runs it too).
# MirrorPrune.cmake first removes what the source no longer has, then copy_directory adds and refreshes the rest - the old
# POST_BUILD copy_directory only ever added (the retired Showroom.zip stayed in bin/scenes/ of every older build) and ran
# only when the app relinked.
set(DataDirs app scenes)
foreach(dir ${DataDirs})
	if (APPLE)
		set(_dataDest ${DestDir}/${APP_OUTPUT_NAME}.app/Contents/MacOS/${dir})
	else()
		set(_dataDest ${DestDir}/${dir})
	endif()
	file(GLOB_RECURSE _dataFiles CONFIGURE_DEPENDS LIST_DIRECTORIES false "${PROJECT_SOURCE_DIR}/${dir}/*")
	file(GLOB_RECURSE _dataNames LIST_DIRECTORIES false RELATIVE "${PROJECT_SOURCE_DIR}/${dir}" "${PROJECT_SOURCE_DIR}/${dir}/*")
	string(SHA1 _dataSet "${_dataNames}")   # the set's NAMES, never the tree's path (CODING_RULES § 6)
	set(_dataStamp ${CMAKE_BINARY_DIR}/CMakeFiles/data-mirror-${dir}.stamp)
	add_custom_command(
		OUTPUT ${_dataStamp}
		COMMAND ${CMAKE_COMMAND} -DSRC=${PROJECT_SOURCE_DIR}/${dir} -DDST=${_dataDest} -DSET=${_dataSet}
				-P ${PROJECT_SOURCE_DIR}/cmake/MirrorPrune.cmake
		COMMAND ${CMAKE_COMMAND} -E copy_directory
				${PROJECT_SOURCE_DIR}/${dir}
				${_dataDest}
		COMMAND ${CMAKE_COMMAND} -E touch ${_dataStamp}
		DEPENDS ${_dataFiles} ${PROJECT_SOURCE_DIR}/cmake/MirrorPrune.cmake
		COMMENT "Mirroring ${dir}/ beside the binary"
		VERBATIM)
	add_custom_target(JahshakaData_${dir} DEPENDS ${_dataStamp})
	add_dependencies(${CMAKE_PROJECT_NAME} JahshakaData_${dir})
endforeach()

# The downloader used to be copied into Contents/MacOS/downloader.app. It was
# dead there: src/ui/dialogs/softwareupdatedialog.cpp:31 launches it from
# QDir::currentPath(), not from the bundle, and the update check itself is
# commented out in src/app/main.cpp. What it did do was add a nested application
# bundle that has to be signed, deployed and shipped. The downloader target is
# still built into bin/ — it is simply no longer embedded in the app.
