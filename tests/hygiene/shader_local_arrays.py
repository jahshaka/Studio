#!/usr/bin/env python3
# source.shader_local_arrays (NONDET-1 stage 4, V2 plan 0.1) - THE MODULES THAT INDEX A LOCAL ARRAY BY DATA ONLY FALL.
# WHY: NVIDIA 615.71.09 on the RTX 5060 Ti miscompiled the voxel injection while its local arrays were indexed with a
# non-constant index (DOCS/traps/engine/vulkan-and-gpu-resources.md: what miscompiles, the pattern to avoid); NONDET-1 stage 3
# rewrote the injection with constant indices (an Hlms foreach, switches with literal cases). Every other module of the same
# pattern is rewritten as a later stage touches it: this row holds the count to a ceiling that only falls.
#
# WHAT IT READS (shadercache_entries.warm_modules, the set source.shaders_spirv_valid validates): THIS BUILD's WARM-UP's OWN
# modules - of the app-off and engine-off boots' microcode caches, the entries each boot's list names (the box's shared cache is
# a union of every tree's forms at its cache id: a census of it would count rewritten forms and other trees' modules), and the
# ray tier's built-in SPIR-V - each module once, by its bytes.
# THE LAW, BY REFLECTION OF THE SPIR-V (never a grep of names: an array the compiler scalarised has no name left): a module
# COUNTS when one OpAccessChain / OpInBoundsAccessChain / OpPtrAccessChain whose base pointer is in the Function or Private
# storage class (a local array, a function's array parameter, a module-scope array) applies an index that is not a constant
# (OpConstant*, OpSpecConstant*) at an OpTypeArray level of the pointee type, followed through struct members, nested arrays
# and chains of chains. A vector or matrix component indexed by data is not this class.
# FIRST, THE CONTROLS (the build's glslang, the same reflection): a local array indexed by a uniform COUNTS (named), the same
# array indexed by constants does NOT, an array parameter indexed by data inside its function COUNTS, a module-scope const
# array indexed by data COUNTS - a census that misjudges one cannot see the class it holds.
# THE CEILING (shader_local_arrays_ceiling.txt, `modules <n>`, written by --write only): over = RED, every counting module
# listed; under = RED "lower the ceiling to M in the same commit" (a fall is recorded and cannot creep back); equal = green.
#
#   shader_local_arrays.py <source-root> <build> [<glslangValidator>] [--list | --write]
#     --list   every counting module (its source, cache hash, stage, the arrays it indexes by data), then the verdict
#     --write  rewrite the ceiling to the count found (the stage that lowers it commits that diff, naming the module it rewrote)
import os, shutil, struct, subprocess, sys, tempfile

args = [a for a in sys.argv[1:] if not a.startswith("--")]
flags = {a for a in sys.argv[1:] if a.startswith("--")}
src, build = args[0], args[1]
glslang = args[2] if len(args) > 2 else (shutil.which("glslangValidator") or "/usr/bin/glslangValidator")
sys.path.insert(0, os.path.join(src, "irisgl", "tests", "support"))
from shadercache_entries import warm_modules  # noqa: E402  (the one set the SPIR-V rows read)

NAME = "source.shader_local_arrays"
CEILING = os.path.join(src, "tests", "hygiene", "shader_local_arrays_ceiling.txt")
FUNCTION, PRIVATE = 7, 6
CONST_OPS = {41, 42, 43, 44, 46, 48, 49, 50, 51, 52}   # OpConstantTrue..OpConstantNull, OpSpecConstant*
CHAIN_OPS = {65: 0, 66: 0, 67: 1, 70: 1}               # access chains -> the operands before the indices (Ptr*: the element)


def verdict(n_red):
    print("%s: %s" % (NAME, "PASSED" if n_red == 0 else "FAILED (%d)" % n_red))
    sys.exit(0 if n_red == 0 else 1)


def dynamic_arrays(spv):
    """The names (or %ids) of the Function/Private arrays this module indexes with a non-constant index; [] for none.
    Raises ValueError on bytes that are not SPIR-V."""
    if len(spv) < 20 or len(spv) % 4 or struct.unpack_from("<I", spv, 0)[0] != 0x07230203:
        raise ValueError("not a SPIR-V module")
    words = struct.unpack_from("<%dI" % (len(spv) // 4), spv)
    names, types, consts, ptr_types, ptrs = {}, {}, set(), {}, {}   # ptrs: id -> (storage, pointee type, root id)
    chains = []
    i = 5
    while i < len(words):
        wc, op = words[i] >> 16, words[i] & 0xFFFF
        if wc == 0 or i + wc > len(words):
            raise ValueError("a malformed instruction at word %d" % i)
        o = words[i + 1:i + wc]
        if op == 5:                                    # OpName
            names[o[0]] = bytes(struct.pack("<%dI" % (len(o) - 1), *o[1:])).split(b"\0")[0].decode(errors="replace")
        elif op == 28:                                 # OpTypeArray
            types[o[0]] = ("array", o[1])
        elif op == 29:                                 # OpTypeRuntimeArray
            types[o[0]] = ("array", o[1])
        elif op == 30:                                 # OpTypeStruct
            types[o[0]] = ("struct", list(o[1:]))
        elif op in (23, 24):                           # OpTypeVector, OpTypeMatrix
            types[o[0]] = ("vector", o[1])
        elif op == 32:                                 # OpTypePointer
            ptr_types[o[0]] = (o[1], o[2])
        elif op in CONST_OPS:
            consts.add(o[1])
            if op == 43:                               # OpConstant: its first word, a struct member's index
                types[("value", o[1])] = o[2]
        elif op in (59, 55):                           # OpVariable, OpFunctionParameter
            if o[0] in ptr_types:
                sc, t = ptr_types[o[0]]
                ptrs[o[1]] = (sc, t, o[1])
        elif op in CHAIN_OPS:
            chains.append((o[0], o[1], o[2], list(o[3 + CHAIN_OPS[op]:])))
        elif op == 83 and o[2] in ptrs:                # OpCopyObject of a pointer
            ptrs[o[1]] = ptrs[o[2]]
        i += wc
    dyn = set()
    for rtype, rid, base, idx in chains:              # (in module order: a chain's base is defined before it)
        if base not in ptrs:
            continue
        sc, t, root = ptrs[base]
        for x in idx:
            kind = types.get(t, ("scalar", None))
            if kind[0] == "array":
                if x not in consts and sc in (FUNCTION, PRIVATE):
                    dyn.add(names.get(root) or "%%%d" % root)
                t = kind[1]
            elif kind[0] == "struct":
                v = types.get(("value", x))
                t = kind[1][v] if v is not None and v < len(kind[1]) else None
            elif kind[0] == "vector":
                t = kind[1]
            else:
                break
        ptrs[rid] = (sc, ptr_types.get(rtype, (sc, t))[1], root)
    return sorted(dyn)


# ---- THE CONTROLS
CONTROLS = (
    ("a local array indexed by a uniform", True, "jahCtlLocal", """
float jahCtlLocal[4] = float[4]( 1.0, 2.0, 3.0, 4.0 );
jahCtlLocal[u.i & 3] += 1.0;
o.v = jahCtlLocal[1];"""),
    ("the same array indexed by constants", False, None, """
float jahCtlLocal[4] = float[4]( 1.0, 2.0, 3.0, 4.0 );
jahCtlLocal[2] += float( u.i );
o.v = jahCtlLocal[1] + jahCtlLocal[2];"""),
    ("an array parameter indexed by data in its function", True, "jahCtlParam", "o.v = jahCtlPick( float[4]( 1.0, 2.0, 3.0, float( u.i ) ), u.i );"),
    # (glslang copies a const array indexed by data into a Function variable it names "indexable")
    ("a module-scope const array indexed by data", True, "indexable", "o.v = jahCtlGlobal[u.i & 3];"),
)
HEAD = """#version 460
layout( local_size_x = 1 ) in;
layout( set = 0, binding = 0, std140 ) uniform U { int i; } u;
layout( set = 0, binding = 1, std430 ) buffer O { float v; } o;
const float jahCtlGlobal[4] = float[4]( 5.0, 6.0, 7.0, 8.0 );
float jahCtlPick( float jahCtlParam[4], int k ) { return jahCtlParam[k & 3]; }
void main()
{"""
bad = []
with tempfile.TemporaryDirectory(prefix="local-arrays-") as d:
    for what, counts, name, body in CONTROLS:
        g, s = os.path.join(d, "c.comp"), os.path.join(d, "c.spv")
        open(g, "w").write(HEAD + body + "\n}\n")
        r = subprocess.run([glslang, "-V", "-o", s, g], capture_output=True, text=True)
        if r.returncode != 0:
            print("FAIL: the control '%s' does not compile with %s: %s" % (what, glslang, r.stdout.strip()[-300:]))
            verdict(1)
        got = dynamic_arrays(open(s, "rb").read())
        if bool(got) != counts or (name and name not in got):
            bad.append("the control '%s' reads %s (expected %s)" % (what, got or "NONE", name or "none"))
        else:
            print("  ok   control: %s -> %s" % (what, " ".join(got) or "not counted"))
for b in bad:
    print("FAIL: %s: the census cannot see the class it holds" % b)
if bad:
    verdict(len(bad))

# ---- THE CENSUS
try:
    modules, nrq = warm_modules(src, build)
except ValueError as e:
    print("FAIL: %s" % e)
    verdict(1)
found = []
for k, (stage, srcs, spv) in sorted(modules.items()):
    try:
        dyn = dynamic_arrays(spv)
    except ValueError as e:
        print("FAIL: module %s (%s) cannot be reflected: %s" % (k[:16], srcs[0], e))
        verdict(1)
    if dyn:
        found.append((stage, srcs, dyn))
n = len(found)
per = {}
for stage, srcs, dyn in found:
    for s in {s for s, _ in srcs}:
        per[s] = per.get(s, 0) + 1
print("  %d distinct modules read (the app and engine warm-ups' own, the ray tier's %d built-ins); %d index a local array "
      "by data (%s)" % (len(modules), nrq, n, ", ".join("%s %d" % kv for kv in sorted(per.items())) or "none"))
if "--write" in flags:
    keep = [ln for ln in open(CEILING)] if os.path.isfile(CEILING) else []
    keep = [ln for ln in keep if ln.startswith("#")]
    open(CEILING, "w").write("".join(keep) + "modules %d\n" % n)
    print("  the ceiling written: modules %d (%s)" % (n, CEILING))
ceiling = None
if os.path.isfile(CEILING):
    for ln in open(CEILING):
        if ln.startswith("modules "):
            ceiling = int(ln.split()[1])
if ceiling is None:
    print("FAIL: no `modules <n>` line in %s (shader_local_arrays.py <src> <build> --write)" % CEILING)
    verdict(1)
if "--list" in flags or n > ceiling:
    for stage, srcs, dyn in sorted(found, key=lambda f: (f[1][0], f[2])):
        print("  %s %s (%s): %s" % (stage, srcs[0][1], ", ".join(sorted({s for s, _ in srcs})), " ".join(dyn)))
if n > ceiling:
    print("RED  ceiling %d, found %d: a module now indexes a local array by data (every one listed above) - write it with "
          "constant indices (an Hlms foreach, a switch with literal cases: NONDET-1)" % (ceiling, n))
    verdict(1)
if n < ceiling:
    print("RED  ceiling %d, found %d - lower the ceiling to %d in the same commit (shader_local_arrays.py <src> <build> --write)"
          % (ceiling, n, n))
    verdict(1)
print("  at the ceiling: %d" % ceiling)
verdict(0)
