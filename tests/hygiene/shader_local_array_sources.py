#!/usr/bin/env python3
# source.shader_local_array_sources - NO NEW LOCAL ARRAY INDEXED BY A NON-CONSTANT IN A SHADER'S SOURCE; THE COUNT ONLY FALLS
# (CODING_RULES § 2, the owner and the lead, 2026-11-30).
#
# WHY: a local array indexed by data is the class behind NONDET-1's driver miscompile (shader_local_arrays.py says how). That
# row reads the SPIR-V this build's warm-up compiled - it needs the build and two boots, and sees only the modules a boot used.
# THIS row reads the SOURCE text of every shader of ours and the fork's media, before any build: one proof each, two rows.
#
# THE CENSUS (the DYN-INDEX sweep's, spikes/dyn-index-sweep/tools/srccensus.py, promoted): every array declared in a function
# body, a parameter list, a piece (Hlms .any: its scope is the insertion's) or at module scope (const tables: glslang's
# `indexable`), and every subscript of it whose index is not a literal or an Hlms value (@n, @value, @counter). Uniform,
# buffer, shared and struct-member arrays are not local and are skipped. A heuristic on text (no parser): it counts what the
# sweep counted, and the ceiling holds THAT count.
#
# THE CEILING (shader_local_array_sources_ceiling.txt, `arrays <n>`), WRITTEN BY THIS TOOL ONLY AS IT FALLS: over = RED, every
# counting array listed; under = RED "lower the ceiling in the same commit"; equal = green. --write writes a LOWER count (or the
# first); a rise is refused (exit 2): the new subscript is rewritten with constant indices (an Hlms foreach, a switch with
# literal cases), never written into the ceiling.
# CONTROLS FIRST: synthetic shaders - a local array indexed by a loop counter (counts 1), the same by literals and by @value
# (counts 0), a uniform array indexed by data (counts 0) - so a census that counts nothing cannot pass.
#   shader_local_array_sources.py <source-root> [--list | --write]
import os, re, sys, tempfile

args = [a for a in sys.argv[1:] if not a.startswith("--")]
flags = [a for a in sys.argv[1:] if a.startswith("--")]
if len(args) != 1 or any(f not in ("--list", "--write") for f in flags):
    print("usage: shader_local_array_sources.py <source-root> [--list | --write]")
    sys.exit(64)
SRC = args[0]
CEILING = os.path.join(SRC, "tests", "hygiene", "shader_local_array_sources_ceiling.txt")
FORK = "irisgl/thirdparty/ogre-next/Samples/Media/"
ROOTS = ["irisgl/engine/src/rayquery", "irisgl/engine/src/atomdraw", "irisgl/engine/media", "irisgl/assets/shaders",
         "irisgl/tests/atom/media",
         FORK + "Hlms/Common/Any", FORK + "Hlms/Common/GLSL", FORK + "Hlms/Pbs/Any", FORK + "Hlms/Pbs/GLSL",
         FORK + "Hlms/Unlit/Any", FORK + "Hlms/Unlit/GLSL",
         FORK + "2.0/scripts/materials/Common/Any", FORK + "2.0/scripts/materials/Common/GLSL",
         FORK + "2.0/scripts/materials/HDR/GLSL", FORK + "2.0/scripts/materials/Tutorial_SSAO/GLSL",
         FORK + "2.0/scripts/materials/Tutorial_SMAA/GLSL", FORK + "2.0/scripts/materials/Tutorial_SMAA/Vulkan",
         FORK + "Compute/Tools/Any", FORK + "Compute/Tools/GLSL", FORK + "Compute/Algorithms/IBL"]
EXT = (".comp", ".glsl", ".any", ".frag", ".vert", ".geom")
TYPES = (r"(?:float|int|uint|bool|double|half|midf|vec[234]|ivec[234]|uvec[234]|bvec[234]|mat[234](?:x[234])?|"
         r"float[234](?:x[234])?|int[234]|uint[234]|bool[234]|midf[234](?:x[234])?|half[234]|rshort[234]?|Jah\w+|[A-Z]\w*)")
DECL = re.compile(r"(?<![\w.])(?:const\s+|in\s+|inout\s+|out\s+|highp\s+|mediump\s+|lowp\s+)*(" + TYPES
                  + r")\s+(\w+)\s*\[([^\]\[]*)\]\s*(?:\[[^\]]*\]\s*)?(?=[=;,)])")
DECL2 = re.compile(r"(?<![\w.])(?:const\s+)?(" + TYPES + r")\s*\[([^\]\[]*)\]\s+(\w+)\s*(?=[=;,)])")
SKIP = re.compile(r"\b(uniform|buffer|shared|layout|attribute|varying)\b|^\s*#")
CONSTIDX = re.compile(r"^\s*(\d+[uU]?|@\w+|@value\s*\(\s*\w+\s*\)|@counter\s*\(\s*\w+\s*\)|@\w+\s*\(.*\))\s*$")


def strip(txt):
    txt = re.sub(r"/\*.*?\*/", lambda m: re.sub(r"[^\n]", " ", m.group(0)), txt, flags=re.S)
    return re.sub(r"//[^\n]*", "", txt)


def files(tree):
    for r in ROOTS:
        base = os.path.join(tree, r)
        for dp, _, fn in os.walk(base):
            for f in fn:
                if f.endswith(EXT) or f == "SMAA.hlsl":
                    yield os.path.join(dp, f)


def census(tree):
    """[(rel, line, scope, type, name, size, n, first subscripts)]: every local array with a non-constant subscript."""
    rows = []
    for path in sorted(files(tree)):
        rel = os.path.relpath(path, tree)
        lines = strip(open(path, errors="replace").read()).split("\n")
        kinds, scope_at = [], []   # the brace scope of each line: a function body, or a struct / block body (skipped)
        for ln in lines:
            scope_at.append(list(kinds))
            for ch in ln:
                if ch == "{":
                    head = ln.split("{")[0]
                    kinds.append("block" if re.search(r"\b(struct|uniform|buffer|layout)\b", head) else "body")
                elif ch == "}" and kinds:
                    kinds.pop()
        decls = []
        for i, ln in enumerate(lines):
            sc = scope_at[i]
            if SKIP.search(ln) or (sc and sc[-1] == "block"):
                continue
            where = "local" if sc else ("piece" if rel.endswith(".any") else "module")
            for m in DECL.finditer(ln):
                decls.append((i, m.group(2), m.group(1), m.group(3).strip(), where))
                rest, depth, buf = ln[m.end():].split(";")[0], 0, ""
                for ch in rest:
                    depth += {"(": 1, "{": 1, ")": -1, "}": -1}.get(ch, 0)
                    buf += ch if depth == 0 else " "
                for m2 in re.finditer(r",\s*(\w+)\s*\[([^\]\[]*)\]", buf):
                    decls.append((i, m2.group(1), m.group(1), m2.group(2).strip(), where))
            for m in DECL2.finditer(ln):
                decls.append((i, m.group(3), m.group(1), m.group(2).strip(), where))
        seen = set()
        for i, name, typ, size, where in decls:
            if (name, i) in seen or name == "main":
                continue
            seen.add((name, i))
            dyn = []
            pat = re.compile(r"(?<![\w.])" + re.escape(name) + r"\s*\[")
            for j, l2 in enumerate(lines):
                for m in pat.finditer(l2):
                    k, d = m.end(), 1
                    while k < len(l2) and d:
                        d += {"[": 1, "]": -1}.get(l2[k], 0)
                        k += 1
                    idx = l2[m.end():k - 1]
                    if not CONSTIDX.match(idx) and (idx.strip() != size or j != i):
                        dyn.append((j + 1, idx.strip()))
            if dyn:
                rows.append((rel, i + 1, where, typ, name, size, len(dyn), "; ".join("%d:%s" % d for d in dyn[:6])))
    return rows


# ---- the controls: a census that counts nothing never passes
fails = 0
with tempfile.TemporaryDirectory() as d:
    m = os.path.join(d, "irisgl", "engine", "media")
    os.makedirs(m)
    open(os.path.join(m, "dyn.comp"), "w").write(
        "void f()\n{\n    float a[4];\n    for( int i = 0; i < 4; ++i )\n        a[i] = 1.0;\n}\n")
    open(os.path.join(m, "lit.any"), "w").write(
        "@piece(x)\nfloat g()\n{\n    float b[2];\n    b[0] = 1.0;\n    b[@value(k)] = 2.0;\n    return b[1];\n}\n@end\n")
    open(os.path.join(m, "uni.glsl"), "w").write(
        "uniform float u[8];\nfloat h( int i )\n{\n    return u[i];\n}\n")
    got = {r[0].rsplit("/", 1)[1]: r[6] for r in census(d)}
    if got == {"dyn.comp": 1}:
        print("  ok: the controls - a local array by a loop counter counts 1; by literals and @value 0; a uniform array 0")
    else:
        print("  FAIL: the controls counted %s (want dyn.comp 1 alone)" % got)
        fails += 1

rows = census(SRC)
n = len(rows)
nfiles = len({r[0] for r in rows})
print("  the tree: %d local arrays with a non-constant subscript in %d files" % (n, nfiles))
keep, ceiling = [], None
if os.path.isfile(CEILING):
    for ln in open(CEILING):
        if ln.startswith("arrays "):
            ceiling = int(ln.split()[1])
        else:
            keep.append(ln)
if "--write" in flags:
    if ceiling is not None and n > ceiling:
        print("REFUSED (exit 2): the count ROSE %d -> %d - the ceiling only falls; rewrite the new subscript with constant "
              "indices (`--list` names it)" % (ceiling, n))
        sys.exit(2)
    open(CEILING, "w").write("".join(keep) + "arrays %d\n" % n)
    print("  the ceiling written: arrays %d (%s)" % (n, CEILING))
    ceiling = n
if ceiling is None:
    print("  FAIL: no `arrays <n>` line in %s (shader_local_array_sources.py <src> --write)" % CEILING)
    fails += 1
elif "--list" in flags or n > ceiling:
    for r in rows:
        print("  %s:%d %s %s %s[%s] - %d non-constant: %s" % (r[0], r[1], r[2], r[3], r[4], r[5], r[6], r[7]))
if ceiling is not None and n > ceiling:
    print("  FAIL: ceiling %d, found %d: a shader now indexes a local array by data (every one listed above) - write it with "
          "constant indices (an Hlms foreach, a switch with literal cases)" % (ceiling, n))
    fails += 1
elif ceiling is not None and n < ceiling:
    print("  FAIL: ceiling %d, found %d - lower the ceiling in the same commit (shader_local_array_sources.py <src> --write)"
          % (ceiling, n))
    fails += 1
print("source.shader_local_array_sources: %s" % ("PASSED" if not fails else "FAILED (%d)" % fails), flush=True)
sys.exit(1 if fails else 0)
