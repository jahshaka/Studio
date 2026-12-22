#!/usr/bin/env python3
"""source.build_graph_reads - WHAT A BUILD MADE IS READ FROM THE BUILD's OWN RECORD, NEVER A LISTING OF ITS DIRECTORY (ITEM 33,
the lead 2026-12-07; URGENT #240's class: QUEUE-72 went red on two SPIR-V headers ANOTHER candidate's build left in the queue
tree's build dir, counted by a directory glob). A build dir is a cache every build of the tree shares: a file in it is no proof
this build made it. Each reader moved off its listing is proved here on a TOY build dir (no real build, no box) holding a STALE
file of another build beside the build's own:
  G1 scripts/gate_graph.outputs: build.ninja's outputs - explicit, implicit (`| ${cmake_ninja_workdir}...`), absolute, `$ `
     escaped, across a `$` continuation - and never the stale file on disk
  G2 tests/hygiene/no_qt_below.built_images: the images bin/ the graph outputs, present - never a stale image, never an output
     not built yet
  G3 irisgl/tests/support/shadercache_entries.ray_headers: the ray tier's *_spv.h the graph outputs - never a stale header
  G4 scripts/ci_gate_check.reach_key: its inventory term is ctest's subdirs() chain - a deep chained CTestTestfile moves the
     key (the old glob read two levels), a stale one in a dropped directory does not (URGENT #166's rule)
  G5 scripts/gate_runlog.configured_cxx: the compiler of the CMake version CMakeCache.txt names - never an older CMake's
     directory that sorts after it ("3.9.0" > "3.28.3")
  G6 scripts/gate-scope.py binary_dirs: the build directories of a source directory are the graph's `# Folder:` sections - a
     stale directory a removed add_subdirectory left, its cmake_install.cmake naming that source, never one (item 34 (b))
usage: build_graph_reads.py <source dir>"""
import os
import shutil
import sys
import tempfile

src = os.path.realpath(sys.argv[1])
for d in ("scripts", os.path.join("irisgl", "tests", "support"), os.path.join("tests", "hygiene")):
    sys.path.insert(0, os.path.join(src, d))
import gate_graph  # noqa: E402

fails = []


def law(ok, text):
    print(("  ok   " if ok else "  FAIL ") + text, flush=True)
    if not ok:
        fails.append(text)


def put(path, text=""):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w") as f:
        f.write(text)


tmp = tempfile.mkdtemp(prefix="build_graph_reads.")
try:
    bd = os.path.join(tmp, "build")
    rq = "engine/generated/rayquery/"
    put(os.path.join(bd, "build.ninja"),
        "rule CUSTOM_COMMAND\n  command = $COMMAND\n"
        "build bin/Jahshaka: CXX_EXECUTABLE_LINKER__Jahshaka_Debug src/main.o\n"
        "build %s/bin/libIrisGLd.so: CXX_SHARED_LIBRARY_LINKER__IrisGL_Debug a.o\n" % bd
        + "build %sa_spv.h | ${cmake_ninja_workdir}%sa_spv.h: CUSTOM_COMMAND a.comp\n" % (rq, rq)
        + "build engine/x.o | %sb_spv.h: CXX_COMPILER__x_Debug $\n    ../src/x.cpp\n" % rq
        + "build bin/jahlab: CXX_EXECUTABLE_LINKER__jahlab_Debug lab.o\n"
        + "build out/a$ b.txt: CUSTOM_COMMAND in.txt\n")
    for f in ("bin/Jahshaka", "bin/libIrisGLd.so", rq + "a_spv.h", rq + "b_spv.h", "out/a b.txt"):   # (bin/jahlab: not built yet)
        put(os.path.join(bd, f), "x\n")
    for f in ("bin/libIrisGLold.so", rq + "stale_spv.h"):    # ANOTHER build's leftovers: no edge of this graph makes them
        put(os.path.join(bd, f), "stale\n")
    o = gate_graph.outputs(bd)
    want = {"bin/Jahshaka", "bin/libIrisGLd.so", rq + "a_spv.h", rq + "b_spv.h", "bin/jahlab", "out/a b.txt", "engine/x.o"}
    law(want <= o and not ({"bin/libIrisGLold.so", rq + "stale_spv.h"} & o),
        "G1 gate_graph.outputs: every output form read (missing %s), the stale files not (%s)"
        % (sorted(want - o), sorted({"bin/libIrisGLold.so", rq + "stale_spv.h"} & o)))

    import no_qt_below  # noqa: E402
    imgs = [os.path.relpath(p, bd) for p in no_qt_below.built_images(src, bd, "libIrisGL*.so")]
    law(imgs == ["bin/libIrisGLd.so"], "G2 no_qt_below.built_images: the graph's image, never the stale one (%s)" % imgs)
    law(no_qt_below.built_images(src, bd, "jahlab") == [], "G2 ...and never an output not built yet (bin/jahlab)")

    import shadercache_entries  # noqa: E402
    hs = [os.path.relpath(p, bd) for p in shadercache_entries.ray_headers(src, bd)]
    law(hs == [rq + "a_spv.h", rq + "b_spv.h"], "G3 shadercache_entries.ray_headers: the graph's two, never the stale (%s)" % hs)

    import ci_gate_check  # noqa: E402
    cb = os.path.join(tmp, "ctest")
    put(os.path.join(cb, "CTestTestfile.cmake"), 'subdirs("tests")\n')
    put(os.path.join(cb, "tests", "CTestTestfile.cmake"), 'subdirs("a")\n')
    put(os.path.join(cb, "tests", "a", "CTestTestfile.cmake"), 'subdirs("b")\n')
    put(os.path.join(cb, "tests", "a", "b", "CTestTestfile.cmake"), 'subdirs("c")\n')
    put(os.path.join(cb, "tests", "a", "b", "c", "CTestTestfile.cmake"), "add_test(t.one x)\n")
    put(os.path.join(cb, "tests", "old", "CTestTestfile.cmake"), "add_test(t.gone x)\n")   # a dropped directory's leftover
    k0 = ci_gate_check.reach_key(cb, "a", "b")
    put(os.path.join(cb, "tests", "old", "CTestTestfile.cmake"), "add_test(t.gone x)\nadd_test(t.gone2 x)\n")
    k1 = ci_gate_check.reach_key(cb, "a", "b")
    put(os.path.join(cb, "tests", "a", "b", "c", "CTestTestfile.cmake"), "add_test(t.one x)\nadd_test(t.two x)\n")
    k2 = ci_gate_check.reach_key(cb, "a", "b")
    law(k1 == k0, "G4 ci_gate_check.reach_key: a stale CTestTestfile outside ctest's chain moves nothing (%s -> %s)" % (k0, k1))
    law(k2 != k1, "G4 ...a chained one four levels down (tests/a/b/c) moves the key (%s -> %s)" % (k1, k2))

    import gate_runlog  # noqa: E402
    gb = os.path.join(tmp, "cfg")
    put(os.path.join(gb, "CMakeCache.txt"), "CMAKE_CACHE_MAJOR_VERSION:INTERNAL=3\nCMAKE_CACHE_MINOR_VERSION:INTERNAL=28\n"
        "CMAKE_CACHE_PATCH_VERSION:INTERNAL=3\n")
    put(os.path.join(gb, "CMakeFiles", "3.28.3", "CMakeCXXCompiler.cmake"),
        'set(CMAKE_CXX_COMPILER_ID "GNU")\nset(CMAKE_CXX_COMPILER_VERSION "15.2.0")\n')
    put(os.path.join(gb, "CMakeFiles", "3.9.0", "CMakeCXXCompiler.cmake"),     # an older CMake's directory, left behind
        'set(CMAKE_CXX_COMPILER_ID "GNU")\nset(CMAKE_CXX_COMPILER_VERSION "9.4.0")\n')
    cc = gate_runlog.configured_cxx(gb)
    law(cc == "GNU 15.2.0", "G5 gate_runlog.configured_cxx: the cache's CMake version's compiler, never the stale dir's (%s)" % cc)

    import importlib.util  # noqa: E402
    import types  # noqa: E402
    spec_ = importlib.util.spec_from_file_location("gate_scope", os.path.join(src, "scripts", "gate-scope.py"))
    gs = importlib.util.module_from_spec(spec_)
    spec_.loader.exec_module(gs)
    sb = os.path.join(tmp, "folders")
    for sub, srcdir in (("", ""), ("engine", "irisgl/engine"), ("old", "irisgl/engine/gone")):   # (old: a stale directory)
        put(os.path.join(sb, sub, "cmake_install.cmake"), "# Install script for directory: %s\n" % os.path.join(gs.ROOT, srcdir))
    put(os.path.join(sb, "build.ninja"), "# Folder: %s\n\n# Folder: %s\n" % (sb, os.path.join(sb, "engine")))
    me = types.SimpleNamespace(graph=types.SimpleNamespace(build=sb))
    got = [os.path.relpath(b, sb) for b in gs.Selection.binary_dirs(me, "irisgl/engine")]
    law(got == ["engine"], "G6 gate-scope binary_dirs: the graph's folders only - the stale `old` (its source irisgl/engine/gone) "
        "never a build dir of irisgl/engine (%s)" % got)
finally:
    shutil.rmtree(tmp, ignore_errors=True)

print("source.build_graph_reads: " + ("PASSED" if not fails else "FAILED (%d)" % len(fails)))
sys.exit(1 if fails else 0)
