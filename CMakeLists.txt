cmake_minimum_required(VERSION 3.16 FATAL_ERROR)
add_compile_options($<$<CXX_COMPILER_ID:MSVC>:/MP>)
foreach(p CMP0071) # 3.10: Let AUTOMOC and AUTOUIC process GENERATED files
    if(POLICY ${p})
        cmake_policy(SET ${p} NEW)
    endif()
endforeach()

# macOS deployment floor. MUST be set before project() — CMake stamps it into
# every Mach-O's LC_BUILD_VERSION at first compiler test. Left unset, the
# toolchain uses the *SDK's* version (minos 26.0 on an Xcode 17 box), and the
# redistributable bundle then refuses to launch on anything older, for no
# reason of ours. 13.0 is the Qt 6.11.2 kit's own floor (MoltenVK ships 12.0),
# so it is the lowest we can honestly claim; irisgl/scripts/build-ogre.sh
# passes the same value to Ogre-Next. Non-APPLE builds never see this.
if(APPLE AND NOT CMAKE_OSX_DEPLOYMENT_TARGET)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "13.0" CACHE STRING "macOS deployment target")
endif()

# Compiler cache (2026-09-11): every tree and lane worktree shares one on-disk ccache
# (~/.config/ccache/ccache.conf: base_dir = the workspace, hash_dir = false), so a lane's
# first build reuses what the main tree and earlier lanes already compiled. Opt out with
# -DJAH_NO_CCACHE=ON; an explicit CMAKE_<LANG>_COMPILER_LAUNCHER always wins. THE OPT-OUT IS FOR A FRESH BUILD DIR
# (TOOLING-3, measured): the launcher below is FORCE'd into the CACHE, and a cache entry outlives the option that wrote
# it — -DJAH_NO_CCACHE=ON on a configured tree leaves every compile behind ccache. To opt out there, drop the entries
# too: `cmake -DJAH_NO_CCACHE=ON -UCMAKE_C_COMPILER_LAUNCHER -UCMAKE_CXX_COMPILER_LAUNCHER <build dir>` (or configure
# a new build dir with the option on).
option(JAH_NO_CCACHE "Do not use ccache even when it is installed" OFF)
find_program(JAH_CCACHE_PROGRAM ccache)
# THE LAUNCHER PINS THE BUILD DIR'S SPELLING (TOOLING-2, measured): ccache's base_dir rewrites every depfile path
# relative to the compile's working directory, which it reads from $PWD only when $PWD names the real cwd — and ninja
# runs each compile in the build dir with whatever $PWD the caller had (a /mnt/work cwd: ~/Developer is a symlink to
# it, `ninja -C`, `cmake --build` from the tree). Then ninja's deps log spelled every header
# `../../../../../../../../home/…`, a node no rule produces: a generated header (ui_*.h, the ray jobs' SPIR-V) was no
# input of its includers and went stale for one build. `env PWD=<the build dir as configured>` holds on every route
# (ninja always runs the compile there); an older cache's bare ccache launcher is upgraded. It must be the ONLY ccache
# call: irisgl/CMakeLists.txt turns assimp's GLOBAL RULE_LAUNCH_COMPILE ccache off (a second ccache in front of
# this one sees `env` as the compiler and caches nothing).
if(JAH_CCACHE_PROGRAM AND NOT JAH_NO_CCACHE)
    set(_jah_launcher /usr/bin/env "PWD=${CMAKE_BINARY_DIR}" "${JAH_CCACHE_PROGRAM}")
    foreach(_jah_lang C CXX)
        if(NOT CMAKE_${_jah_lang}_COMPILER_LAUNCHER OR "${CMAKE_${_jah_lang}_COMPILER_LAUNCHER}" STREQUAL "${JAH_CCACHE_PROGRAM}")
            set(CMAKE_${_jah_lang}_COMPILER_LAUNCHER "${_jah_launcher}" CACHE STRING "${_jah_lang} compiler launcher" FORCE)
        endif()
    endforeach()
endif()

project(Jahshaka)
include(cmake/OneSpelling.cmake)   # a configured tree is never re-configured under a second spelling (URGENT #129)
# EVERY CONFIGURE EXPORTS compile_commands.json (TEST-STREAMLINE-1, the final CPU audit's finding 5): source.testing_rules R17,
# source.debug_hot_loops and source.gpu_rows_closure read it, and a tree configured as docs/BUILDING_LINUX.md or
# DOCS/MACOS_BUILD.md says (no -DCMAKE_EXPORT_COMPILE_COMMANDS=ON) would red them all. source.testing_rules checks this line.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(APP_OUTPUT_NAME "Jahshaka")

# Bundle identity (MACOS_BUNDLE_SPEC §1.8): CMake's MacOSXBundleInfo.plist.in
# template fills CFBundleIdentifier/Name/Version from these. Left unset they
# expand to empty strings and codesign falls back to Jahshaka-<hash> with
# "Info.plist=not bound". The packaging script rewrites the plist wholesale,
# but the built bundle should be correct on its own.
set(JAHSHAKA_VERSION "0.9.0")
set(MACOSX_BUNDLE_GUI_IDENTIFIER "com.jahshaka.studio")
set(MACOSX_BUNDLE_BUNDLE_NAME "Jahshaka")
set(MACOSX_BUNDLE_EXECUTABLE_NAME "${APP_OUTPUT_NAME}")
set(MACOSX_BUNDLE_BUNDLE_VERSION "${JAHSHAKA_VERSION}")
set(MACOSX_BUNDLE_SHORT_VERSION_STRING "${JAHSHAKA_VERSION}")
set(MACOSX_BUNDLE_LONG_VERSION_STRING "${JAHSHAKA_VERSION}")
set(MACOSX_BUNDLE_INFO_STRING "Jahshaka Studio")
set(MACOSX_BUNDLE_COPYRIGHT "Copyright (c) 2016-2026 EXEDOS LLC")

# RPATH, not RUNPATH, on Linux.
#
# Modern binutils emits DT_RUNPATH, which the loader applies ONLY to a binary's
# OWN DT_NEEDED entries — it is not inherited by their dependencies. Every rpath
# we set points at the Ogre install prefix, and Ogre's own libraries carry no
# rpath at all, so the moment one Ogre component depends on another that is not
# in the default search path the load fails with a misleading "cannot open
# shared object file" naming the INNER library.
#
# That is not hypothetical: enabling the PlanarReflections component made
# libOgreNextHlmsPbs depend on libOgreNextPlanarReflections, and every binary in
# the tree stopped loading. DT_RPATH is inherited, so one flag fixes the whole
# family and every future Ogre component. (The real fix belongs upstream of us —
# build-ogre.sh should install Ogre with CMAKE_INSTALL_RPATH=$ORIGIN, the way its
# macOS branch already bakes @loader_path — but this makes us robust either way.)
if(UNIX AND NOT APPLE)
    add_link_options(-Wl,--disable-new-dtags)

    # -rdynamic: readable crash logs (STABILITY_PROGRAM_SPEC Lane 7).
    #
    # crashhandler.cpp writes its backtrace with backtrace_symbols_fd(), which
    # resolves addresses through dladdr() — and dladdr() can only see an
    # executable's DYNAMIC symbol table. Without this flag a PIE executable
    # exports nothing, so every frame of every crash-*.log printed as
    # `./Jahshaka(+0x1234ab) [0x5566...]`: module plus offset, no names.
    # (Verified before the change: `readelf --dyn-syms bin/Jahshaka |
    # grep -c MainWindow` == 0.)
    #
    # -rdynamic puts every extern-linkage symbol in .dynsym, so the frames now
    # read `./Jahshaka(_ZN10MainWindow...+0x2a)`. It does NOT help statics or
    # anonymous-namespace functions — those never reach .dynsym — which is why
    # scripts/debug-crash.sh still runs addr2line over the raw offsets; DWARF
    # resolves those and gives file:line as well. Keep both.
    #
    # Cost: a bigger .dynsym and slightly slower symbol lookup at load. Nothing
    # about linking or the loader's search order changes.
    add_link_options(-rdynamic)
endif()

set(CMAKE_MODULE_PATH ${CMAKE_CURRENT_SOURCE_DIR}/cmake)

# ThreadSanitizer: the race lane (deep audit 2026-09, area 3 finding 4).
#
# TSan is all-or-nothing in a way ASan is not — it only sees the memory accesses
# and the synchronisation of code it instrumented, so a partial build produces
# FALSE races (a happens-before edge established inside an uninstrumented
# library is invisible to it). Hence a global flag rather than the per-target
# opt-in JAHSHAKA_ASAN uses, and hence its own build directory: the two runtimes
# cannot coexist in one process, and every TU has to be recompiled anyway.
#
#     (scripts/sanitize.sh configures it: build-tsan-clang, clang required — CC/CXX clang + the system GCC's libstdc++)
#     ./scripts/sanitize.sh tsan
#
# Ogre-Next, Qt and the Vulkan driver stay uninstrumented (we link installed
# shared libraries) — scripts/tsan.supp documents what that costs. Placed before
# add_subdirectory(irisgl) so the flags reach every target in the tree.
option(JAHSHAKA_TSAN "Build the whole tree with ThreadSanitizer (use a separate build dir)" OFF)
if(JAHSHAKA_TSAN)
    if(JAHSHAKA_ASAN)
        message(FATAL_ERROR
            "JAHSHAKA_TSAN and JAHSHAKA_ASAN cannot be combined — the two runtimes "
            "refuse to load into one process. Configure a separate build directory.")
    endif()
    if(NOT (CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang"))
        message(FATAL_ERROR "JAHSHAKA_TSAN needs GCC or Clang")
    endif()
    # -g so the reports carry file:line; frame pointers so the stacks are whole.
    add_compile_options(-fsanitize=thread -fno-omit-frame-pointer -g)
    add_link_options(-fsanitize=thread)
    message(STATUS "ThreadSanitizer: ON (whole tree; Ogre/Qt remain uninstrumented)")
endif()

# THE COVERAGE BUILD (TEST-STREAMLINE-1 stage 2, the coverage map): JahshakaEngine alone instrumented (gcov, its counters
# updated atomically - the engine is threaded), every target linked with libgcov and with _Exit WRAPPED so a process that
# ends in _Exit - every one we own - still writes its profile (cmake/coverage/gcov_exit_wrap.c says why, with the toy that
# proved it). Its own build directory: another configuration (its records never serve the Debug tree's, gate_graph's
# config hash), the default build's bytes untouched (OFF). Each row writes under <build>/coverage/rows/<row>
# (GCOV_PREFIX, tests/CMakeLists.txt); scripts/coverage_map.py reads them into the map.
option(JAH_COVERAGE "Instrument JahshakaEngine for the per-row coverage map (a separate build dir)" OFF)
if(JAH_COVERAGE)
    if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        message(FATAL_ERROR "JAH_COVERAGE needs GCC (gcov)")
    endif()
    # the wrapper compiled HERE, at configure, into one object on every link line (a target linked through link_libraries
    # would enter the vendored libraries' install(EXPORT) sets, which CMake refuses: assimp, zip)
    set(_jah_gcov_wrap "${CMAKE_BINARY_DIR}/coverage/gcov_exit_wrap.o")
    file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/coverage")
    execute_process(COMMAND "${CMAKE_C_COMPILER}" -O2 -c "${CMAKE_SOURCE_DIR}/cmake/coverage/gcov_exit_wrap.c" -o "${_jah_gcov_wrap}"
                    RESULT_VARIABLE _jah_gcov_rc)
    if(NOT _jah_gcov_rc EQUAL 0)
        message(FATAL_ERROR "JAH_COVERAGE: the _Exit wrapper does not compile (${_jah_gcov_rc})")
    endif()
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/cmake/coverage/gcov_exit_wrap.c")
    add_link_options(--coverage "LINKER:--wrap=_Exit" "${_jah_gcov_wrap}")
    message(STATUS "THE COVERAGE BUILD: JahshakaEngine instrumented, _Exit wrapped (TEST-STREAMLINE-1 stage 2)")
endif()

find_package(OpenGL REQUIRED) # is this needed?
find_package(Qt6 REQUIRED COMPONENTS Concurrent Network Widgets Svg Multimedia Qml HttpServer)

include(UseModernCpp)
include(AddExternalSubdirectories)
include(BuildType)

set_property(GLOBAL PROPERTY USE_FOLDERS TRUE)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
# The remapped tree keeps .ui files beside their widgets; cross-directory
# ui_*.h includes (e.g. accordionbladewidget uses propertywidget's) need the
# search path to span every .ui directory.
set(CMAKE_AUTOUIC_SEARCH_PATHS
    ${CMAKE_CURRENT_SOURCE_DIR}/src/shell
    ${CMAKE_CURRENT_SOURCE_DIR}/src/ui/pages
    ${CMAKE_CURRENT_SOURCE_DIR}/src/ui/panels
    ${CMAKE_CURRENT_SOURCE_DIR}/src/ui/panels/timeline
    ${CMAKE_CURRENT_SOURCE_DIR}/src/ui/panels/presets
    ${CMAKE_CURRENT_SOURCE_DIR}/src/ui/panels/propertywidgets
    ${CMAKE_CURRENT_SOURCE_DIR}/src/ui/controls
    ${CMAKE_CURRENT_SOURCE_DIR}/src/ui/dialogs
    ${CMAKE_CURRENT_SOURCE_DIR}/src/ui/dialogs/preferences)
set(CMAKE_AUTORCC ON)
set(CMAKE_INCLUDE_CURRENT_DIR ON)

set_property(GLOBAL PROPERTY AUTOGEN_TARGETS_FOLDER AutoMocFolder)

# Ogre-Next must be resolved BEFORE irisgl is added: the document library now
# owns the scene graph (SPECS/SCENEGRAPH_SPEC.md D2) and its one Ogre-private
# translation unit — irisgl/document/scenegraph/nodegraph.cpp — links OgreNext.
# Nothing else changes: this file only defines the OgreNext INTERFACE target and
# the media/plugin paths.
include(IncludeOgre)

# ---- CCACHE ACROSS TREES (SPEED-CPU, perf audit B2) --------------------------
# Every lane worktree and rc tree shares one ccache (base_dir = the workspace). Its
# DIRECT mode — a hash of the command line and the included files, no preprocessor
# run — hits across trees only when no argument names THIS tree. base_dir rewrites
# path ARGUMENTS (-I, the source file) but not the values of -D's, so:
#   * a -D whose value is an absolute path lives only on the TUs that read it
#     (enginehost.cpp's engine defaults below; the suites' own sources in tests/,
#     jah_scope_path_defines there), and the commit values are a generated header;
#   * -ffile-prefix-map takes the tree out of __FILE__ and the debug info: every
#     object then names its sources relative to the tree it was built in, and an
#     object served from another tree's compile no longer points gdb at that tree
#     (a dead worktree, often). gdb: `directory <tree>` once, or run from the tree.
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options("-ffile-prefix-map=${CMAKE_SOURCE_DIR}/=")
endif()
set(JAH_GENERATED_DIR "${CMAKE_BINARY_DIR}/generated")
include_directories(${JAH_GENERATED_DIR})

add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/irisgl)

add_subdirectory_with_folder("Extras" ${CMAKE_CURRENT_SOURCE_DIR}/extras/downloader)

set(downloaderProject downloader)

set(SRCS
    src/app/main.cpp
    src/app/crashhandler.cpp
    src/app/cli/clioptions.cpp
    src/app/cli/scriptrunner.cpp
    src/app/cli/selftestrunner.cpp
    src/shell/mainwindow.cpp 
    src/shell/mainwindowdialogs.cpp
    src/ui/controls/colorvaluewidget.cpp 
    src/ui/controls/colorpickerwidget.cpp 
    src/ui/dialogs/preferencesdialog.cpp 
    src/ui/dialogs/aboutdialog.cpp 
    src/ui/dialogs/noticesdialog.cpp
    src/ui/dialogs/preferences/worldsettingswidget.cpp 
    src/ui/panels/timeline/animationwidget.cpp 
    src/ui/panels/timeline/keyframewidget.cpp 
    src/ui/panels/timeline/timelinewidget.cpp 
    src/data/project.cpp 
    src/data/settingsmanager.cpp
    src/data/settingsstore.cpp
    src/data/usagestore.cpp
    src/viewport/editorcameracontroller.cpp 
    src/viewport/engineviewwidget.cpp
    irisgl/mirror/scenemirror.cpp
    src/viewport/enginesceneviewport.cpp
    src/viewport/recordingview.cpp
    src/viewport/scenepicker.cpp
    src/viewport/gizmooverlay.cpp
    src/viewport/enginerenderdriver.cpp
    src/bridge/enginehost.cpp
    src/bridge/renderroute.cpp
    src/scripting/apimodule.cpp
    src/scripting/apiregistry.cpp
    src/scripting/scriptworker.cpp
    src/scripting/scriptengine.cpp
    src/ui/panels/scriptconsole.cpp
    src/scripting/modules/projectapi.cpp
    src/scripting/modules/sceneapi.cpp
    src/scripting/modules/nodeapi.cpp
    src/scripting/modules/editorapi.cpp
    src/scripting/modules/appapi.cpp
    src/scripting/modules/desktopapi.cpp
    src/scripting/modules/worldapi.cpp
    src/scripting/modules/assetsapi.cpp
    src/scripting/modules/particlesapi.cpp
    src/scripting/modules/animapi.cpp
    src/scripting/modules/cameraapi.cpp
    src/scripting/modules/inputapi.cpp
    src/scripting/modules/logapi.cpp
    src/scripting/modules/textureapi.cpp
    src/scripting/modules/previewsapi.cpp
    src/scripting/modules/usageapi.cpp
    src/scripting/modules/videoapi.cpp
    src/scripting/modules/clipboardapi.cpp
    src/scripting/modules/perfapi.cpp
    src/scripting/modules/engineapi.cpp
    src/modules/materials/api/materialsapi.cpp
    src/modules/materials/materialsmodule.cpp
    src/modules/publish/publishapi.cpp
    src/modules/publish/publishmodule.cpp
    src/modules/publish/publishrecord.cpp
    src/modules/vr/editorvr.cpp
    src/modules/vr/vrapi.cpp
    src/modules/vr/vrarc.cpp
    src/modules/vr/vrinteraction.cpp
    src/modules/vr/vrmodule.cpp
    src/modules/capture/capturemodule.cpp
    src/modules/capture/captureapi.cpp
    src/modules/capture/videorecorder.cpp
    src/modules/capture/mp4faststart.cpp
    src/modules/avatar/avatarmodule.cpp
    src/modules/avatar/avatarpage.cpp
    src/modules/avatar/avatarpreviewmodel.cpp
    src/modules/avatar/avatarspace.cpp
    src/modules/avatar/avatarsockets.cpp
    src/modules/avatar/api/avatarapi.cpp
    src/bridge/avatarpreviewscene.cpp
    src/bridge/avatarpreview.cpp
    src/viewport/boneoverlay.cpp
    src/export/gltfexporter.cpp
    src/export/exportservice.cpp
    src/export/previewlauncher.cpp
    src/export/embeddedpreview.cpp
    src/export/walkers/scenewalker.cpp
    src/export/walkers/meshbufferreader.cpp
    src/export/walkers/materialtexturereader.cpp
    src/export/exportmanifest.cpp
    src/export/exportcontentsource.cpp
    src/export/rawexporter.cpp
    src/scripting/modules/studiomodules.cpp
    src/scripting/mcp/mcpserver.cpp
    src/scripting/mcp/mcptools.cpp
    src/scripting/mcp/mcplog.cpp
    src/scripting/claude/claudecliprobe.cpp
    src/scripting/claude/claudelaunchconfig.cpp
    src/scripting/claude/claudestreamparser.cpp
    src/scripting/claude/claudechathost.cpp
    src/scripting/claude/claudeassistant.cpp
    src/ui/windows/claudechatwindow.cpp
    src/ui/dialogs/preferences/mcpsettingswidget.cpp
    src/ui/dialogs/preferences/scriptingsettingswidget.cpp
    src/ui/dialogs/preferences/cachesettingswidget.cpp
    src/ui/dialogs/preferences/perfsettingswidget.cpp
    src/ui/dialogs/preferences/assetssettingswidget.cpp
    src/services/assetimporter.cpp
    src/services/import/assetimportservice.cpp
    src/services/import/assetimporters.cpp
    src/services/import/importbatchrunner.cpp
    src/services/projectassets.cpp
    src/services/openreads.cpp
    src/services/projectmembership.cpp
    src/services/defaultfloormaterial.cpp
    src/services/materialdefaults.cpp
    src/services/shippedassets.cpp
    src/services/engineerrorpump.cpp
    src/services/framepacing.cpp
    src/services/outlinesettings.cpp
    src/services/nodenaming.cpp
    src/services/ogresamples.cpp
    src/services/jahlog.cpp
    src/services/scenestats.cpp
    src/services/sessionmarkers.cpp
    src/services/perfsampler.cpp
    src/services/usagetally.cpp
    src/services/usageservice.cpp
    src/services/usagefold.cpp
    src/services/usageengine.cpp
    src/services/machinefacts.cpp
    src/services/framemonitor.cpp
    src/services/sessionheader.cpp
    src/services/loadtimeline.cpp
    src/services/uistep.cpp
    src/services/meshbakestore.cpp
    src/services/primitiveassets.cpp
    src/services/primitiveseed.cpp
    src/services/mainthreadheartbeat.cpp
    src/services/mainthreadwatchdog.cpp
    src/services/processexit.cpp
    src/shell/shutdownorder.cpp
    src/shell/pagehost.cpp
    src/shell/actionhost.cpp
    src/shell/modulehub.cpp
    src/shell/shelllifecycle.cpp
    src/shell/shellview.cpp
    src/shell/viewcontroller.cpp
    src/shell/sceneissuewatch.cpp
    src/shell/editordocks.cpp
    src/shell/shellscripting.cpp
    src/shell/shellheader.cpp
    src/shell/editorpage.cpp
    src/shell/editortoolbar.cpp
    src/shell/shellactions.cpp
    src/shell/shellservices.cpp
    src/services/projectrunner.cpp
    src/services/mediahardware.cpp
    src/services/scenetemplatebuilder.cpp
    src/modules/moduleregistry.cpp
    src/services/sceneopenrunner.cpp
    src/services/imagematerial.cpp
    src/services/materialbundle.cpp
    src/services/presetedit.cpp
    src/services/materialpresetassets.cpp
    src/services/materialpresetseeder.cpp
    src/services/materialmembers.cpp
    src/services/memberstamp.cpp
    src/services/assetshare.cpp
    src/services/bundlestage.cpp
    src/services/bundlewriter.cpp
    src/services/projectarchiver.cpp
    src/io/ziphelper.cpp
    src/services/assetmetadata.cpp
    src/services/libraryassetnode.cpp
    src/services/libraryreset.cpp
    src/services/libraryresetkeep.cpp
    src/services/librarygeneration.cpp
    src/services/rigsignature.cpp
    src/services/animationfile.cpp
    src/services/avatarassets.cpp
    src/services/iesprofile.cpp
    src/services/lightbindings.cpp
    src/services/assetcas.cpp
    src/services/assettray.cpp
    src/services/projectfolders.cpp
    src/services/assetdelete.cpp
    src/services/assetgc.cpp
    src/services/assetmigration.cpp
    src/services/assetstore.cpp
    src/services/assetstorepaths.cpp
    src/services/audiopeaks.cpp
    src/services/videoutils.cpp
    src/services/livetextures.cpp
    src/services/livevideo.cpp
    src/services/assetservice.h
    src/services/projectservice.cpp
    src/services/folderremoval.cpp
    src/services/materialpreviewservice.cpp
    src/services/sceneeditservice.cpp
    src/services/clipboardservice.cpp
    src/services/clipboardbackend.cpp
    src/services/clipboardresolver.cpp
    src/services/assetclosure.cpp
    src/io/assetrefs.cpp
    src/io/clipboardformat.cpp
    src/services/undoservice.cpp
    src/services/selectionservice.cpp
    src/services/shortcutregistry.cpp
    src/services/sceneextents.cpp
    src/services/sceneissues.cpp
    src/ui/controls/sceneissuebar.cpp
    src/services/looks.cpp
    src/services/vrworld.cpp
    src/services/testtier.cpp
    src/services/planarreflectors.cpp
    src/services/physicsconstraints.cpp
    src/services/ambienceservice.cpp
    src/services/animationedits.cpp
    src/services/playerservice.cpp
    src/services/playbackservice.cpp
    src/ui/panels/presets/assetmodelpanel.cpp 
    src/ui/panels/presets/assetmaterialpanel.cpp 
    src/ui/controls/accordionbladewidget.cpp 
    src/ui/panels/transformeditor.cpp 
    src/ui/controls/dragspinbox.cpp 
    src/ui/controls/dragvaluewidgets.cpp
    src/ui/controls/rowfit.cpp
    src/ui/controls/propertiestabstrip.cpp
    src/ui/panels/scenehierarchywidget.cpp 
    src/ui/panels/scenetreewidget.cpp
    src/viewport/cameracontrollerbase.cpp 
    src/viewport/gizmo.cpp
    src/viewport/snapsettings.cpp
    src/viewport/cameraspeed.cpp
    src/viewport/gizmomeshes.cpp 
    src/viewport/translationgizmo.cpp 
    src/viewport/scalegizmo.cpp 
    src/viewport/rotationgizmo.cpp 
    src/ui/panels/presets/skypresets.cpp 
    src/viewport/orbitalcameracontroller.cpp 
    src/ui/panels/scenenodepropertieswidget.cpp 
    src/ui/panels/propertywidgets/lightpropertywidget.cpp 
    src/ui/panels/propertywidgets/decalpropertywidget.cpp 
    src/ui/panels/propertywidgets/materialpropertywidget.cpp 
    src/ui/panels/propertywidgets/skypropertywidget.cpp 
    src/ui/panels/propertywidgets/worldgipropertywidget.cpp
    src/ui/panels/propertywidgets/rowundo.cpp
    src/ui/panels/propertywidgets/panelundo.cpp
    src/ui/panels/propertywidgets/lookstackeditor.cpp
    src/ui/panels/propertywidgets/worldpostfxpropertywidget.cpp
    src/ui/panels/propertywidgets/worldvrpropertywidget.cpp
    src/ui/panels/propertywidgets/camerapostfxpropertywidget.cpp
    src/ui/panels/propertywidgets/worldaapropertywidget.cpp
    src/ui/panels/propertywidgets/worldmodespropertywidget.cpp
    src/ui/panels/propertywidgets/worldshadowpropertywidget.cpp
    src/ui/panels/propertywidgets/worldpropertywidget.cpp 
    src/ui/panels/propertywidgets/physicspropertywidget.cpp 
    src/ui/panels/propertywidgets/cubemapwidget.cpp 
    src/io/scenewriter.cpp 
    src/services/thumbnailmanager.cpp 
    src/ui/panels/propertywidgets/fogpropertywidget.cpp 
    src/ui/panels/propertywidgets/worldcloudspropertywidget.cpp 
    src/ui/panels/propertywidgets/worldheightfogpropertywidget.cpp 
    src/io/assetiobase.cpp 
    src/io/materialpresetreader.cpp
    src/io/materialpresets.cpp
    src/ui/panels/timeline/keyframelabeltreewidget.cpp 
    src/viewport/keyboardstate.cpp 
    src/io/scenereader.cpp 
    src/io/skyassetdefinition.cpp
    src/ui/panels/propertywidgets/emitterpropertywidget.cpp 
    src/ui/controls/labelwidget.cpp
    src/ui/controls/checkboxwidget.cpp 
    src/ui/controls/nodeicons.cpp
    src/ui/controls/fonticons.cpp
    src/ui/controls/lightchannelswidget.cpp
    src/ui/controls/textinputwidget.cpp 
    src/ui/controls/comboboxwidget.cpp 
    src/ui/controls/hfloatsliderwidget.cpp 
    src/ui/controls/particlerampwidget.cpp
    src/ui/controls/texturepickerwidget.cpp 
    src/io/builtinmaterials.cpp
    src/io/materialreader.cpp 
    src/ui/controls/filepickerwidget.cpp 
    src/ui/panels/propertywidgets/meshpropertywidget.cpp
    src/ui/panels/propertywidgets/mobilitypropertywidget.cpp
    src/ui/panels/propertywidgets/componentspropertywidget.cpp
    src/ui/panels/propertywidget.cpp
    src/ui/panels/propertyrows.cpp 
    src/ui/dialogs/newprojectdialog.cpp 
    src/ui/panels/assetwidget.cpp 
    src/io/assetmanager.cpp 
    src/ui/controls/assetpickerwidget.cpp
    src/ui/controls/libraryassetpicker.cpp 
    src/ui/panels/timeline/keyframelabel.cpp 
    src/ui/panels/timeline/keyframecurvewidget.cpp 
    src/ui/dialogs/cleardatabasedialog.cpp 
    src/ui/dialogs/getnamedialog.cpp 
    src/ui/dialogs/importsettingsdialog.cpp
    src/ui/panels/timeline/createanimationwidget.cpp 
    src/data/database/database.cpp 
    src/data/database/databasereads.cpp
    src/data/database/projectdatabase.cpp 
    src/commands/transformscenenodecommand.cpp 
    src/commands/changematerialpropertycommand.cpp
    src/commands/changematerialcommand.cpp
    src/commands/pinassetcommand.cpp
    src/commands/presetcopycommand.cpp
    src/commands/projectmaterialcopycommand.cpp
    src/commands/projectfoldercommand.cpp
    src/commands/resetmaterialcommand.cpp
    src/commands/addscenenodecommand.cpp
    src/commands/deletescenenodecommand.cpp
    src/commands/reparentscenenodecommand.cpp
    src/commands/scenefoldercommand.cpp
    src/commands/scenelookscommand.cpp
    src/commands/worldmodecommand.cpp
    src/commands/setnodepropertycommand.cpp
    src/commands/scenepropertycommand.cpp
    src/commands/nodeeditcommand.cpp
    src/commands/animationcommands.cpp
    src/commands/structuralundo.cpp
    src/commands/staticstate.cpp
    src/ui/dialogs/progressdialog.cpp 
    src/ui/dialogs/bundleexportdialog.cpp
    src/ui/dialogs/screenshotwidget.cpp 
    src/ui/pages/projectmanager.cpp 
    src/ui/controls/dynamicgrid.cpp
    src/ui/controls/itemgridwidget.cpp
    src/ui/controls/tilecache.cpp
    src/ui/controls/librarymodel.cpp
    src/ui/controls/sliderlayoutmodel.cpp
    src/ui/dialogs/renameprojectdialog.cpp 
    src/services/previewkey.cpp
    src/services/previewwriter.cpp
    src/services/previewservice.cpp
    src/services/previewdemand.cpp
    src/bridge/enginepreviewscene.cpp
    src/bridge/previewenvironment.cpp
    src/bridge/enginethumbnailrenderer.cpp 
    src/ui/dialogs/donatedialog.cpp
    src/ui/pages/assetview.cpp
    src/ui/pages/importviewertail.cpp
    src/bridge/engineassetscene.cpp
    src/ui/pages/engineassetviewer.cpp
    src/bridge/enginematerialpreviewscene.cpp
    src/bridge/enginematerialpreview.cpp
    src/ui/controls/assetdrag.cpp
    src/ui/controls/drawertreewidget.cpp
    src/ui/controls/videopreviewwidget.cpp
    src/ui/controls/waveformwidget.cpp
    src/data/constants.cpp
    src/app/updatechecker.cpp
    src/ui/dialogs/softwareupdatedialog.cpp
    src/services/assethelper.cpp
    src/services/subscriber.cpp
    src/services/scenenodehelper.cpp
    src/app/notices.cpp
    thirdparty/qtawesome/QtAwesome.cpp
    thirdparty/qtawesome/QtAwesomeAnim.cpp
    src/ui/style/stylesheet.cpp
    src/ui/style/classicsheets.cpp
    src/ui/style/thememanager.cpp
    src/ui/controls/colorview.cpp
    src/ui/dialogs/toast.cpp
    src/ui/dialogs/buildtoast.cpp
    src/ui/controls/tooltip.cpp
    # player
    src/player/playerwidget.cpp
    src/player/playermodule.cpp
    src/player/api/playerapi.cpp
    src/player/engineplayerscene.cpp
    src/player/playervr.cpp
    src/player/engineplayerview.cpp
    src/player/playermousecontroller.cpp
    src/player/playback.cpp
)

set(HEADERS
    src/shell/dockstate.h
    src/shell/mainwindow.h 
    src/ui/controls/colorvaluewidget.h 
    src/ui/controls/colorpickerwidget.h 
    src/ui/dialogs/preferencesdialog.h 
    src/ui/dialogs/aboutdialog.h 
    src/ui/dialogs/noticesdialog.h
    src/ui/dialogs/preferences/worldsettingswidget.h 
    src/services/collisionhelper.h 
    src/ui/panels/timeline/animationwidget.h 
    src/ui/panels/timeline/keyframewidget.h
    src/ui/panels/timeline/timelinewidget.h 
    src/data/project.h 
    src/data/settingsmanager.h 
    src/data/settingsstore.h
    src/data/settingkeys.h
    src/viewport/editorcameracontroller.h 
    src/viewport/engineviewwidget.h
    irisgl/mirror/scenemirror.h
    irisgl/mirror/scenecommands.h
    src/viewport/enginesceneviewport.h
    src/viewport/headlesseditorviewport.h
    src/viewport/ieditorviewport.h
    src/viewport/scenepicker.h
    src/viewport/gizmooverlay.h
    src/viewport/enginerenderdriver.h
    src/bridge/enginehost.h
    src/scripting/scripthost.h
    src/scripting/apimodule.h
    src/scripting/apiregistry.h
    src/scripting/scriptworker.h
    src/scripting/scriptengine.h
    src/ui/panels/scriptconsole.h
    src/scripting/modules/moduleshared.h
    src/scripting/modules/projectapi.h
    src/scripting/modules/sceneapi.h
    src/scripting/modules/nodeapi.h
    src/scripting/modules/editorapi.h
    src/scripting/modules/clipboardapi.h
    src/scripting/modules/appapi.h
    src/scripting/modules/desktopapi.h
    src/scripting/modules/worldapi.h
    src/scripting/modules/particlesapi.h
    src/scripting/modules/animapi.h
    src/scripting/modules/cameraapi.h
    src/scripting/modules/assetsapi.h
    src/scripting/modules/textureapi.h
    src/scripting/modules/previewsapi.h
    src/scripting/modules/videoapi.h
    src/modules/materials/api/materialsapi.h
    src/modules/materials/materialsmodule.h
    src/modules/publish/publishapi.h
    src/modules/publish/publishmodule.h
    src/modules/publish/publishrecord.h
    src/modules/vr/editorvr.h
    src/modules/vr/vrapi.h
    src/modules/vr/vrarc.h
    src/modules/vr/vrgrab.h
    src/modules/vr/vrinteraction.h
    src/modules/vr/vrmodule.h
    src/modules/avatar/avatarmodule.h
    src/modules/avatar/avatarpage.h
    src/modules/avatar/avatarpreviewmodel.h
    src/modules/avatar/avatarpreviewwidget.h
    src/modules/avatar/avatarsockets.h
    src/modules/avatar/api/avatarapi.h
    src/bridge/avatarpreviewscene.h
    src/bridge/avatarpreview.h
    src/viewport/boneoverlay.h
    src/export/gltfexporter.h
    src/export/exportservice.h
    src/export/previewlauncher.h
    src/export/embeddedpreview.h
    src/export/walkers/scenewalker.h
    src/export/walkers/meshbufferreader.h
    src/export/walkers/materialtexturereader.h
    src/export/exportmanifest.h
    src/export/exportcontentsource.h
    src/export/rawexporter.h
    src/modules/studiomodule.h
    src/modules/moduleregistry.h
    src/shell/pagehost.h
    src/shell/actionhost.h
    src/shell/modulehub.h
    src/shell/shelllifecycle.h
    src/shell/shellview.h
    src/shell/viewcontroller.h
    src/shell/sceneissuewatch.h
    src/shell/editordocks.h
    src/shell/shellscripting.h
    src/shell/shellheader.h
    src/shell/editorpage.h
    src/shell/editortoolbar.h
    src/shell/shellactions.h
    src/shell/shellservices.h
    src/services/projectrunner.h
    src/services/scenetemplatebuilder.h
    src/shell/spaces.h
    src/ui/ishellview.h
    src/scripting/claude/claudeassistant.h
    src/scripting/modules/studiomodules.h
    src/scripting/mcp/mcpserver.h
    src/scripting/mcp/mcptools.h
    src/scripting/claude/claudecliprobe.h
    src/scripting/claude/claudelaunchconfig.h
    src/scripting/claude/claudestreamparser.h
    src/scripting/claude/claudechathost.h
    src/ui/windows/claudechatwindow.h
    src/ui/dialogs/preferences/mcpsettingswidget.h
    src/ui/dialogs/preferences/scriptingsettingswidget.h
    src/ui/dialogs/preferences/cachesettingswidget.h
    src/ui/dialogs/preferences/perfsettingswidget.h
    src/ui/dialogs/preferences/assetssettingswidget.h
    src/services/services.h
    src/services/bootreport.h
    src/services/assetimporter.h
    src/services/assetmetadata.h
    src/services/libraryassetnode.h
    src/services/libraryreset.h
    src/services/librarygeneration.h
    src/services/rigsignature.h
    src/services/animationfile.h
    src/services/avatarassets.h
    src/services/assetcas.h
    src/services/assetdelete.h
    src/services/assetgc.h
    src/services/assetmigration.h
    src/services/assetstore.h
    src/services/apppaths.h
    src/services/vrorigin.h
    src/services/assetstorepaths.h
    src/data/database/casschema.h
    src/services/audiopeaks.h
    src/services/videoutils.h
    src/services/livetextures.h
    src/services/livevideo.h
    src/services/projectservice.h
    src/services/imagematerial.h
    src/services/sceneeditservice.h
    src/services/nodeexport.h
    src/services/clipboardservice.h
    src/services/clipboardbackend.h
    src/services/clipboardresolver.h
    src/services/assetclosure.h
    src/io/assetrefs.h
    src/io/clipboardformat.h
    src/services/undoservice.h
    src/services/selectionservice.h
    src/services/shortcutregistry.h
    src/services/vrworld.h
    src/services/testtier.h
    src/services/scenefolders.h
    src/services/planarreflectors.h
    src/services/physicsconstraints.h
    src/services/ambienceservice.h
    src/services/animationedits.h
    src/services/playbackservice.h
    src/ui/panels/presets/assetpanel.h 
    src/ui/panels/presets/assetmodelpanel.h 
    src/ui/panels/singledragowner.h
    src/viewport/cameraspeed.h
    src/ui/panels/presets/assetmaterialpanel.h 
    src/ui/controls/accordionbladewidget.h 
    src/ui/panels/transformeditor.h 
    src/ui/controls/dragspinbox.h 
    src/ui/controls/dragvaluewidgets.h
    src/ui/panels/scenehierarchywidget.h 
    src/ui/panels/scenetreewidget.h
    src/viewport/orbitalcameracontroller.h 
    src/viewport/previeworbit.h
    src/viewport/cameracontrollerbase.h 
    src/ui/panels/presets/skypresets.h 
    src/ui/panels/propertywidgets/lightpropertywidget.h 
    src/ui/panels/propertywidgets/decalpropertywidget.h 
    src/ui/panels/propertywidgets/materialpropertywidget.h 
    src/ui/panels/propertywidgets/worldgipropertywidget.h 
    src/ui/panels/propertywidgets/rowundo.h
    src/ui/panels/propertywidgets/panelundo.h
    src/ui/panels/propertywidgets/lookstackeditor.h
    src/ui/panels/propertywidgets/worldpostfxpropertywidget.h
    src/ui/panels/propertywidgets/worldvrpropertywidget.h
    src/ui/panels/propertywidgets/camerapostfxpropertywidget.h 
    src/ui/panels/propertywidgets/worldaapropertywidget.h
    src/ui/panels/propertywidgets/worldmodespropertywidget.h
    src/ui/panels/propertywidgets/worldshadowpropertywidget.h
    src/ui/panels/propertywidgets/skypropertywidget.h 
    src/ui/panels/scenenodepropertieswidget.h 
    src/ui/panels/propertywidgets/worldpropertywidget.h 
    src/ui/panels/propertywidgets/physicspropertywidget.h 
    src/ui/panels/propertywidgets/cubemapwidget.h
    src/io/scenewriter.h 
    src/io/scenereader.h 
    src/io/skyassetdefinition.h
    src/services/thumbnailmanager.h 
    src/ui/panels/propertywidgets/fogpropertywidget.h 
    src/io/assetiobase.h 
    src/data/materialpreset.h 
    src/io/materialpresetreader.h 
    src/ui/panels/timeline/keyframelabeltreewidget.h 
    src/io/materialpresetreader.h 
    src/viewport/gizmo.h 
    src/viewport/gizmomeshes.h 
    src/viewport/translationgizmo.h 
    src/viewport/rotationgizmo.h 
    src/viewport/scalegizmo.h 
    src/viewport/keyboardstate.h 
    src/viewport/editordata.h 
    src/ui/panels/propertywidgets/emitterpropertywidget.h 
    src/ui/controls/labelwidget.h
    src/ui/controls/checkboxwidget.h 
    src/ui/controls/lightchannelswidget.h
    src/ui/controls/textinputwidget.h 
    src/ui/controls/comboboxwidget.h 
    src/ui/controls/hfloatsliderwidget.h 
    src/ui/controls/particlerampwidget.h
    src/ui/controls/texturepickerwidget.h 
    src/io/builtinmaterials.h
    src/io/materialreader.h 
    src/ui/controls/filepickerwidget.h 
    src/ui/panels/propertywidgets/meshpropertywidget.h 
    src/ui/panels/propertywidget.h 
    src/ui/controls/basewidget.h 
    src/ui/dialogs/newprojectdialog.h 
    src/ui/panels/assetwidget.h 
    src/io/assetmanager.h 
    src/ui/controls/assetpickerwidget.h 
    src/data/constants.h 
    src/ui/panels/timeline/keyframelabel.h 
    src/ui/panels/timeline/keyframecurvewidget.h 
    src/ui/panels/timeline/animationwidgetdata.h 
    src/ui/dialogs/cleardatabasedialog.h 
    src/ui/dialogs/getnamedialog.h 
    src/ui/dialogs/importsettingsdialog.h
    src/ui/panels/timeline/createanimationwidget.h 
    src/data/database/database.h 
    src/data/database/projectdatabase.h 
    src/commands/transformscenenodecommand.h 
    src/commands/changematerialpropertycommand.h
    src/commands/changematerialcommand.h
    src/commands/pinassetcommand.h
    src/commands/projectfoldercommand.h
    src/commands/addscenenodecommand.h
    src/commands/deletescenenodecommand.h
    src/commands/reparentscenenodecommand.h
    src/commands/scenefoldercommand.h
    src/commands/worldmodecommand.h
    src/commands/setnodepropertycommand.h
    src/commands/scenepropertycommand.h
    src/commands/nodeeditcommand.h
    src/commands/structuralundo.h
    src/commands/staticstate.h
    src/io/sceneformat.h
    src/ui/dialogs/progressdialog.h 
    src/ui/dialogs/screenshotwidget.h 
    src/ui/pages/projectmanager.h 
    src/ui/controls/dynamicgrid.h
    src/ui/controls/pendingtiles.h
    src/ui/controls/itemgridwidget.h
    src/ui/controls/tilecache.h
    src/ui/controls/librarymodel.h
    src/ui/controls/sliderlayoutmodel.h
    src/ui/dialogs/renameprojectdialog.h 
    src/services/previewkey.h
    src/services/previewwriter.h
    src/services/previewservice.h
    src/services/previewdemand.h
    src/ui/dialogs/donatedialog.h
    src/ui/pages/assetview.h
    src/ui/pages/importviewertail.h
    src/ui/pages/previewrouter.h
    src/ui/pages/iassetviewer.h
    src/ui/pages/headlessassetviewer.h
    src/bridge/enginepreviewscene.h
    src/bridge/engineassetscene.h
    src/ui/pages/engineassetviewer.h
    src/bridge/enginematerialpreviewscene.h
    src/bridge/enginematerialpreview.h
    src/ui/controls/drawertreewidget.h
    src/ui/controls/videopreviewwidget.h
    src/ui/controls/waveformwidget.h
    src/app/breakpad.h
    src/app/notices.h
    src/app/qtstdgui.h
    src/app/keynames.h
    src/app/updatechecker.h
    src/ui/dialogs/softwareupdatedialog.h
    src/services/assethelper.h
    src/services/subscriber.h
    src/services/scenenodehelper.h
    thirdparty/qtawesome/QtAwesome.h
    thirdparty/qtawesome/QtAwesomeAnim.h 
    src/ui/style/stylesheet.h
    src/ui/style/thememanager.h
    src/ui/style/themeroles.h
    src/ui/controls/colorview.h
    src/ui/dialogs/toast.h
    src/ui/dialogs/buildtoast.h
    src/ui/controls/tooltip.h

    # player
    src/player/playerwidget.h
    src/player/engineplayerscene.h
    src/player/playervr.h
    src/player/engineplayerview.h
    src/player/playermousecontroller.h
    src/player/playback.h
)

# Todo - trim these down to nothing eventually
set(WIDGETS
    src/shell/mainwindow.ui 
    src/ui/controls/colorvaluewidget.ui 
    src/ui/controls/colorpickerwidget.ui 
    src/ui/dialogs/preferencesdialog.ui 
    src/ui/dialogs/aboutdialog.ui 
    src/ui/panels/timeline/animationwidget.ui 
    src/ui/controls/accordionbladewidget.ui 
    src/ui/panels/scenehierarchywidget.ui 
    src/ui/panels/presets/skypresets.ui 
    src/ui/panels/timeline/keyframelabeltreewidget.ui 
    src/ui/controls/labelwidget.ui 
    src/ui/controls/checkboxwidget.ui 
    src/ui/controls/textinputwidget.ui 
    src/ui/controls/comboboxwidget.ui 
    src/ui/controls/hfloatsliderwidget.ui 
    src/ui/controls/texturepickerwidget.ui 
    src/ui/controls/filepickerwidget.ui 
    src/ui/panels/propertywidget.ui 
    src/ui/panels/assetwidget.ui 
    src/ui/controls/assetpickerwidget.ui 
    src/ui/panels/timeline/keyframelabel.ui 
    src/ui/panels/timeline/keyframecurvewidget.ui 
    src/ui/dialogs/getnamedialog.ui 
    src/ui/panels/timeline/createanimationwidget.ui 
    src/ui/dialogs/progressdialog.ui 
    src/ui/dialogs/screenshotwidget.ui 
    src/ui/pages/projectmanager.ui 
    src/ui/dialogs/renameprojectdialog.ui 
    src/ui/dialogs/donate.ui
    src/ui/dialogs/softwareupdatedialog.ui
)

# THE ENGINE VERSION STUDIO IS BUILT FOR (WORKSPACE-CLEANUP 4B.3; the law: irisgl/engine/include/jahshaka/engine/Version.h):
# its MAJOR.MINOR, named here and nowhere else; an engine whose MAJOR.MINOR differs stops the configure.
set(JAHSHAKA_ENGINE_REQUIRED "0.1")
file(STRINGS ${CMAKE_CURRENT_SOURCE_DIR}/irisgl/engine/include/jahshaka/engine/Version.h _jah_engine_version_lines
     REGEX "^#define JAHSHAKA_ENGINE_VERSION_(MAJOR|MINOR) [0-9]+$")
string(REGEX REPLACE ".*_MAJOR ([0-9]+).*_MINOR ([0-9]+).*" "\\1.\\2" _jah_engine_version "${_jah_engine_version_lines}")
if(NOT _jah_engine_version STREQUAL JAHSHAKA_ENGINE_REQUIRED)
    message(FATAL_ERROR "the engine is version ${_jah_engine_version} (irisgl/engine/include/jahshaka/engine/Version.h); "
                        "Studio is built for ${JAHSHAKA_ENGINE_REQUIRED} (JAHSHAKA_ENGINE_REQUIRED)")
endif()

# The engine abstraction lives in the IrisGL repo (owner decision 2026-08-30:
# Studio = the app; IrisGL = document + engine). It stays a separate library —
# the document never links it — and keeps build-linux/engine as its binary dir
# so test and tooling paths are unchanged.
add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/irisgl/engine ${CMAKE_CURRENT_BINARY_DIR}/engine)
if(JAH_COVERAGE)   # (THE COVERAGE BUILD, the option's block above: the engine's own sources alone carry the counters)
    target_compile_options(JahshakaEngine PRIVATE --coverage -fprofile-update=atomic)
endif()
# The HOST's compile-time defaults for the engine's plugin and media directories
# (EngineHost::resolveConfig tries <exe dir>/media and the env overrides first) —
# on the ONE TU that reads them, never on the engine's interface (SPEED-CPU B2:
# an absolute path on every engine-linking TU defeats ccache's direct mode).
set_property(SOURCE src/bridge/enginehost.cpp APPEND PROPERTY COMPILE_DEFINITIONS
    JAHSHAKA_OGRE_PLUGIN_DIR_DEFAULT="${OGRE_NEXT_PLUGIN_DIR}"
    JAHSHAKA_OGRE_MEDIA_DIR_DEFAULT="${JAHSHAKA_MEDIA_DIR}/")

# jahlab — the engine-only harness (LAB-1, src/lab/CMakeLists.txt): the engine + irisgl, nothing of Studio's src/.
add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/src/lab ${CMAKE_CURRENT_BINARY_DIR}/lab)

# Headless engine tests (tests/). include(CTest) defines BUILD_TESTING and calls
# enable_testing() at top level, which add_test in a subdirectory requires.

# libxcb (Linux only): EmbeddedWebPreview walks the X window tree on Qt's own
# xcb connection to adopt the Chrome preview window into the Publish page.
# Optional — without it the publish preview always uses the companion window
# (JAH_HAVE_XCB unset). Detected before tests/ so test targets see it too.
if(UNIX AND NOT APPLE)
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(JAH_XCB QUIET IMPORTED_TARGET xcb)
        if(JAH_XCB_FOUND)
            add_compile_definitions(JAH_HAVE_XCB)
        endif()
    endif()
endif()

# THE LIBRARY's SQLITE LAYER (NOQT-DATABASE-1, src/data/db/): std only, the one place that calls
# sqlite3_*; a library of its own so the app and every suite that builds the Database link the same
# objects. Defined before tests/ so their targets see it.
find_package(SQLite3 REQUIRED)
add_library(jahshaka_db STATIC src/data/db/connection.cpp src/data/db/statement.cpp src/data/db/transaction.cpp)
target_include_directories(jahshaka_db PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_features(jahshaka_db PUBLIC cxx_std_17)
target_link_libraries(jahshaka_db PUBLIC SQLite::SQLite3)

option(JAHSHAKA_BUILD_TESTS "Build the headless engine test suite" ON)
if(JAHSHAKA_BUILD_TESTS)
    include(CTest)
    add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/tests)
endif()

# Qlementine (thirdparty/qlementine, MIT © Olivier Cléro): the app-wide QStyle that
# replaces the per-widget dark stylesheets. VENDORED SOURCE since 2026-09-08 — it was a
# submodule pinned to upstream v1.4.2, it is now ordinary tracked files we edit
# (provenance + divergence log: thirdparty/qlementine/PROVENANCE.md). Library only —
# QLEMENTINE_SANDBOX/QLEMENTINE_SHOWCASE stay off.
add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/thirdparty/qlementine)

set(LIBS Qt6::Concurrent Qt6::Svg Qt6::Widgets Qt6::Network Qt6::Multimedia Qt6::Qml Qt6::HttpServer IrisGL JahshakaEngine qlementine ${OPENGL_LIBRARIES})
if(JAH_XCB_FOUND)
    list(APPEND LIBS PkgConfig::JAH_XCB)
endif()

include(IncludeBreakpad)
include(IncludeMaterialsModule)

# THE THIRD-PARTY NOTICES (NOTICES-1): one .qrc GENERATED from
# app/notices.json, carrying each vendored component's licence text read out of
# its own tree — never a copy in this repository. See cmake/Notices.cmake.
include(Notices)
jah_generate_notices(JAH_NOTICES_QRC)

set (QRCS
    ${CMAKE_SOURCE_DIR}/app/fonts.qrc
    ${CMAKE_SOURCE_DIR}/app/icons.qrc
    ${CMAKE_SOURCE_DIR}/app/images.qrc
    ${CMAKE_SOURCE_DIR}/app/models.qrc
    ${CMAKE_SOURCE_DIR}/app/platform.qrc
    ${CMAKE_SOURCE_DIR}/app/themes.qrc
    ${JAH_NOTICES_QRC}
    ${CMAKE_SOURCE_DIR}/src/export/viewer/viewer.qrc
    ${CMAKE_SOURCE_DIR}/src/scripting/claude/claudeskills.qrc
)

# Disable compiler specific warnings if we are building with MSVC
# NOMINMAX - http://www.suodenjoki.dk/us/archive/2010/min-max.htm
if(MSVC)
    add_definitions("-D_CRT_SECURE_NO_WARNINGS" "-DNOMINMAX")
    # Disable ZERO_CHECK if need be
    # set(CMAKE_SUPPRESS_REGENERATION true)
endif()

if(WIN32 AND CMAKE_BUILD_TYPE STREQUAL Release)
    set(CMAKE_WIN32_EXECUTABLE ON)
endif()

set(APP_OUTPUT_DIR ${CMAKE_BINARY_DIR}/bin)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${APP_OUTPUT_DIR})
set(DestDir ${APP_OUTPUT_DIR})

# git commit hash macro
execute_process(
    COMMAND git log -1 --pretty=format:%h
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
    OUTPUT_VARIABLE GIT_COMMIT_HASH
    OUTPUT_STRIP_TRAILING_WHITESPACE
)

execute_process(
    COMMAND git log -1 --pretty=format:%cd
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
    OUTPUT_VARIABLE GIT_COMMIT_DATE
    OUTPUT_STRIP_TRAILING_WHITESPACE
)

# ---- THE TREE'S PROVENANCE, for a perf capture's machine.json ---------------
# RENDER_LOOP_MONITOR_SPEC §4.8 asks every capture bundle to name the Studio and
# irisgl commits, the Ogre pin and the patch stack that produced the binary that
# recorded it — a capture the lead reads days later is worth what its provenance
# is worth. Computed here, where GIT_COMMIT_HASH already is, because none of it
# can be read at runtime from a shipped app. Each one degrades to "unknown"
# rather than failing a configure on a tarball with no .git.
execute_process(
    COMMAND git log -1 --pretty=format:%h
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}/irisgl
    OUTPUT_VARIABLE IRISGL_COMMIT_HASH
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET
)
if(NOT IRISGL_COMMIT_HASH)
    set(IRISGL_COMMIT_HASH "unknown")
endif()

execute_process(
    COMMAND git log -1 --pretty=format:%h
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}/irisgl/thirdparty/ogre-next
    OUTPUT_VARIABLE OGRE_PIN_HASH
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET
)
if(NOT OGRE_PIN_HASH)
    set(OGRE_PIN_HASH "unknown")
endif()
# ...INTO ONE GENERATED HEADER, not -D's (SPEED-CPU, perf audit B2): the four
# values above were add_definitions on every app TU, so every one of them missed
# ccache's direct mode in any tree at another commit — for macros four files read
# (main.cpp, sessionheader.cpp, framemonitor.cpp and app/shaderbuildgate.cpp — the global
# shader pass's key — include jah_provenance.h). The
# include directory is added before the first subdirectory (JAH_GENERATED_DIR).
configure_file(${CMAKE_SOURCE_DIR}/cmake/jah_provenance.h.in ${JAH_GENERATED_DIR}/jah_provenance.h @ONLY)

# THE GLOBAL STARTUP PASS's CODE ID (TEST-STREAMLINE-1 point 3; the stage-1 audit's finding 5): the pass's key names what decides
# its bytes, not the Studio commit - cmake/startup_pass_id.py hashes the pass's REAL dependency closure (every project header
# the compiler reads for shaderbuildgate.cpp, each with its defining source, plus the sources the pass calls into that no
# header of it names - below) and the engine's full build id, at BUILD time; its depfile re-runs it when any of them moves.
# The list it hashed: <build>/startup-pass-files.txt (source.startup_pass_closure holds it to the compiler's own deps).
find_package(Python3 COMPONENTS Interpreter REQUIRED)
if(NOT JAHSHAKA_ENGINE_BUILD_ID_DIR)
    message(FATAL_ERROR "the startup pass id needs the engine's generated build id (JAHSHAKA_ENGINE_BUILD_ID_DIR)")
endif()
# what the pass draws that no header of it names: the gizmo's meshes and its other handles (their overlay materials)
set(JAH_STARTUP_PASS_EXTRA_SOURCES
    "${CMAKE_SOURCE_DIR}/src/viewport/gizmomeshes.cpp" "${CMAKE_SOURCE_DIR}/src/viewport/rotationgizmo.cpp"
    "${CMAKE_SOURCE_DIR}/src/viewport/scalegizmo.cpp")
set(JAH_STARTUP_PASS_HEADER "${JAH_GENERATED_DIR}/jah_startup_pass_id.h")
add_custom_command(
    OUTPUT "${JAH_STARTUP_PASS_HEADER}"
    COMMAND ${Python3_EXECUTABLE} -I "${CMAKE_SOURCE_DIR}/cmake/startup_pass_id.py" "${CMAKE_SOURCE_DIR}" "${CMAKE_BINARY_DIR}"
            "${JAHSHAKA_ENGINE_BUILD_ID_DIR}/jahshaka_engine_build_id.h" "${JAH_STARTUP_PASS_HEADER}"
            "${CMAKE_BINARY_DIR}/startup-pass-id.d" "${CMAKE_BINARY_DIR}/startup-pass-files.txt"
            ${JAH_STARTUP_PASS_EXTRA_SOURCES}
    DEPENDS "${CMAKE_SOURCE_DIR}/src/app/shaderbuildgate.cpp" "${JAHSHAKA_ENGINE_BUILD_ID_DIR}/jahshaka_engine_build_id.h"
            "${CMAKE_SOURCE_DIR}/cmake/startup_pass_id.py" "${CMAKE_BINARY_DIR}/compile_commands.json"
    DEPFILE "${CMAKE_BINARY_DIR}/startup-pass-id.d"
    COMMENT "Hashing the startup shader pass's dependency closure for its key"
    VERBATIM)
add_custom_target(JahStartupPassId DEPENDS "${JAH_STARTUP_PASS_HEADER}")
set_target_properties(JahStartupPassId PROPERTIES JAH_ARTEFACT "${JAH_STARTUP_PASS_HEADER}")   # BUILT_FROM's claims (cmake/BuiltFrom.cmake)

# (OGRE_PATCH_STACK — the 88 patch FILENAMES a capture bundle used to list — is
# DELETED with the patch stack itself, 2026-09-22: the engine source is our fork
# now, so OGRE_PIN_HASH above IS the whole provenance. A bundle that names the
# fork commit names every engine change in it; `git -C irisgl/thirdparty/ogre-next
# log` resolves it, and irisgl/docs/OGRE_BUILD.md maps the old numbers.)

# For convenience, put the shared files built from IrisGL along with the final binary
# (libassimp is IrisGL's PRIVATE runtime dependency — placed beside the binary so
# libIrisGL resolves it, never linked or included by Studio).
# Also note MSVC build path is different from GNU in that it containts the build type
set_target_properties(IrisGL PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set_target_properties(assimp PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set_target_properties(downloader PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

# -----------------------------
# Linux: put executables and shared libraries into bin/
# -----------------------------
if(UNIX)
    # Executables
    set_target_properties(downloader PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )

    # Shared libraries (.so)
    set_target_properties(IrisGL assimp PROPERTIES
        LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )
endif()

set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

# osx icon
# https://stackoverflow.com/questions/22745728/cmake-set-icon-for-a-mac-osx-app

set(MACOSX_BUNDLE_ICON_FILE icon.icns)
set(BUNDLE_ICON ${CMAKE_CURRENT_SOURCE_DIR}/app/icons/icon.icns)

set_source_files_properties(${BUNDLE_ICON} PROPERTIES MACOSX_PACKAGE_LOCATION "Resources")

# https://stackoverflow.com/a/37211780/996468
source_group("Resources" FILES ${QRCS} ${WIDGETS} ${BUNDLE_ICON})

add_executable(${CMAKE_PROJECT_NAME} MACOSX_BUNDLE src/app/main.cpp ${SRCS} ${HEADERS} ${QRCS} ${WIDGETS} app/winapp.rc ${BUNDLE_ICON}
    src/app/cli/clioptions.h
    src/app/cli/scriptrunner.h
    src/app/cli/selftestrunner.h
    src/app/versionsplashscreen.h src/app/versionsplashscreen.cpp
    src/app/shaderbuildgate.h src/app/shaderbuildgate.cpp
    src/app/startuppasskey.h src/app/startuppasskey.cpp)
add_dependencies(${CMAKE_PROJECT_NAME} JahStartupPassId)
set_source_files_properties(src/app/shaderbuildgate.cpp PROPERTIES OBJECT_DEPENDS "${JAH_STARTUP_PASS_HEADER}")

set_target_properties(${PROJECT_NAME} PROPERTIES OUTPUT_NAME ${APP_OUTPUT_NAME})

if(APPLE)
    # The app is a bundle, so applicationDirPath() — where it extracts its app/
    # content tree on first run — is Contents/MacOS inside the bundle. The
    # standalone test binaries live in bin/ and resolve applicationDirPath()/app
    # there. Expose the bundle's tree to them via a symlink (gate-verified:
    # turns thumbnails/assets/materialpreview engine suites green on macOS).
    add_custom_command(TARGET ${CMAKE_PROJECT_NAME} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E create_symlink
                "$<TARGET_FILE_DIR:${CMAKE_PROJECT_NAME}>/app"
                "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/app")
endif()

set_property(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} PROPERTY VS_STARTUP_PROJECT ${CMAKE_PROJECT_NAME})

# The executable finds its bundled shared libs beside itself when installed
# (the tests already set an RPATH; the app never did - audit §5.4.14).
set_target_properties(${CMAKE_PROJECT_NAME} PROPERTIES INSTALL_RPATH "$ORIGIN")

# Minimal install story (audit §5.4.8): the binary and the runtime media tree
# (Hlms shader templates) it resolves relative to itself.
include(GNUInstallDirs)
install(TARGETS ${CMAKE_PROJECT_NAME} RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR} BUNDLE DESTINATION .)
install(DIRECTORY ${JAHSHAKA_MEDIA_DIR} DESTINATION ${CMAKE_INSTALL_BINDIR})
target_include_directories(${PROJECT_NAME} PUBLIC
                            src

                            irisgl
                            thirdparty/breakpad/breakpad/src
                            downloader)

# No assimp here (ENGINEERING_DEBT_SPEC item 5 / L4, complete 2026-09-10):
# assimp is a PRIVATE dependency of IrisGL — no Studio translation unit
# includes one of its headers and this target neither links it nor sees its
# include directories. Model parsing crosses the IrisGL boundary as plain data
# (irisgl/import/modelsceneinfo.h, clipfileinfo.h) or as the opaque
# irisgl/import/scenesource.h. libassimp still ships beside the binary because
# libIrisGL loads it at runtime (the output-directory lines above).

#force build downloader
#luckily, the jahshaka project has all the dependencies of the downloader project
#so we dont need to run windeployqt or macdeployqt on the downloader specifically
add_dependencies(${CMAKE_PROJECT_NAME} ${downloaderProject})

if(USE_BREAKPAD)
    set(LIBS ${LIBS} breakpad)
endif(USE_BREAKPAD)

target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE ${LIBS})
# The library's SQLite layer (above): the one door to SQLite (it links SQLite::SQLite3 itself, PUBLIC).
target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE jahshaka_db)
target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE JAHSHAKA_VERSION="${JAHSHAKA_VERSION}")

# A6: these two warning classes are undefined behaviour, not style - keep them fixed.
if (NOT MSVC)
    target_compile_options(${CMAKE_PROJECT_NAME} PRIVATE -Werror=return-type -Werror=delete-incomplete)
endif()

include(CopyResources)
include(CopyDependencies)

# The Qt-Installer-Framework config has a WIN32 branch and a LINUX branch and
# nothing else: on APPLE it leaves PLATFORM_DATA_DIR undefined and then uses it
# in a copy_directory (deploy/installer/config.cmake:57-66), so a Release
# configure fails outright. macOS ships as a signed .app via
# scripts/make-macos-bundle.sh, not as an IFW installer — exclude it.
if((WIN32 OR (UNIX AND NOT APPLE)) AND CMAKE_BUILD_TYPE STREQUAL "Release")
    string(TIMESTAMP CURRENT_DATE "%Y-%m-%d")
    set(RELEASE_DATE "${CURRENT_DATE}")
    set(CMAKE_PROJECT_VERSION "0.9.0")
    include(${CMAKE_SOURCE_DIR}/deploy/installer/config.cmake)
endif()

# Every AUTOUIC target's .ui forms as inputs of the objects that include their ui_*.h (cmake/UicObjectDepends.cmake)
include(UicObjectDepends)

# LAST: <build>/BUILT_FROM, the commits this build was made from, written after every other target
# (GATE-COST-2 #8 — the run log's records carry it; cmake/BuiltFrom.cmake says why).
include(BuiltFrom)
