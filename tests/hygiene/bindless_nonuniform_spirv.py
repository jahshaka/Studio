#!/usr/bin/env python3
# source.bindless_nonuniform_spirv (PHOTON-S1 a, the final read's proposal (a), the lead's ruling 2026-12-17) - THE BINDLESS
# READ's IMAGE OPERAND IS NonUniform IN THE BUILT SPIR-V.
# WHY: the one bindless read (irisgl/engine/src/rayquery/include/jah_bindless.glsl) indexes an unsized array of texture
# arrays by an index that differs lane to lane. Vulkan's rule (VUID-RuntimeSpirv-subgroupSize-10149, the box's registry
# validusage.json): an instruction that accesses memory through a resource that is not uniform has THAT RESOURCE's operand
# (the image / sampled image operand) decorated NonUniform. glslang does not carry nonuniformEXT on the index through the
# sampler2DArray constructor, so a fetch can read an undecorated image although its index is marked. NVIDIA reads the right
# array either way (engine.bindless_nonuniform stays green), and neither spirv-val nor the validation layer checks the rule:
# a driver that honours only the operand's decoration may read one lane's array for the whole subgroup. This row is the proof
# that can fail on this box.
#
# WHAT IT READS (no card, no warm-up): THIS BUILD's ray-tier SPIR-V - the *_spv.h build.ninja OUTPUTS under
# engine/generated/rayquery (shadercache_entries.ray_headers, the set source.shaders_spirv_valid reads of the ray tier) - and
# each header's glslang depfile (<header>.d, written by the build's own `glslangValidator --depfile`): the modules that
# include the one bindless read are its USERS.
# THE LAW, BY REFLECTION OF THE SPIR-V WORDS (OpDecorate NonUniform; the value chain OpLoad / access chains / OpCopyObject /
# OpSampledImage / OpImage): every image instruction that accesses memory (sample, fetch, gather, read, write, texel pointer,
# their sparse forms) whose image operand is DERIVED from a NonUniform value (a marked index, the chain into the array, the
# load) carries NonUniform on that operand itself. Applied to every ray-tier module.
# THE CLOSURE: every engine shader source that #includes jah_bindless.glsl is a source of a module this row reads (a user it
# cannot read is RED: extend the row to its modules), and the users hold at least one bindless read (the arm that reads
# above zero: a census that finds nothing proves nothing).
# FIRST, THE CONTROLS (the build's glslang, the build's flags, the same reflection): the fetch through the constructor with
# only the index marked COUNTS one unmarked operand; the same fetch with the constructed image marked counts none; a sample
# through the constructor COUNTS; a constant index reads no bindless image - a census that misjudges one cannot see its class.
#
#   bindless_nonuniform_spirv.py <source-root> <build> [<glslangValidator>]
import os, re, shutil, struct, subprocess, sys, tempfile

args = sys.argv[1:]
src, build = os.path.realpath(args[0]), args[1]
glslang = args[2] if len(args) > 2 else (shutil.which("glslangValidator") or "/usr/bin/glslangValidator")
sys.path.insert(0, os.path.join(src, "irisgl", "tests", "support"))
from shadercache_entries import ray_headers  # noqa: E402  (the build's own ray-tier outputs)

NAME = "source.bindless_nonuniform_spirv"
INCLUDE = "jah_bindless.glsl"
NONUNIFORM = 5300
# image instructions that access memory -> the index of the resource operand among the operands (after the opcode word)
IMAGE_OPS = {op: 2 for op in list(range(87, 99)) + list(range(305, 316)) + [320, 60]}   # sample..read, sparse, texel ptr
IMAGE_OPS[99] = 0                                                                       # OpImageWrite: no result
OPNAMES = {60: "OpImageTexelPointer", 87: "OpImageSampleImplicitLod", 88: "OpImageSampleExplicitLod", 95: "OpImageFetch",
           96: "OpImageGather", 98: "OpImageRead", 99: "OpImageWrite"}
# the value chain: opcode -> the operand indices its value is derived from
CHAIN = {61: (2,), 83: (2,), 86: (2, 3), 100: (2,)}       # OpLoad, OpCopyObject, OpSampledImage, OpImage
CHAIN_TAIL = {65: 2, 66: 2, 67: 2}                        # access chains: the base and every index after it


def verdict(n_red):
    print("%s: %s" % (NAME, "PASSED" if n_red == 0 else "FAILED (%d)" % n_red))
    sys.exit(0 if n_red == 0 else 1)


def unmarked(spv):
    """(bindless image instructions, [those whose image operand lacks NonUniform as 'OpX %id <- image %id']).
    Raises ValueError on bytes that are not SPIR-V."""
    if len(spv) < 20 or len(spv) % 4 or struct.unpack_from("<I", spv, 0)[0] != 0x07230203:
        raise ValueError("not a SPIR-V module")
    words = struct.unpack_from("<%dI" % (len(spv) // 4), spv)
    marked, defs, uses = set(), {}, []
    i = 5
    while i < len(words):
        wc, op = words[i] >> 16, words[i] & 0xFFFF
        if wc == 0 or i + wc > len(words):
            raise ValueError("a malformed instruction at word %d" % i)
        o = words[i + 1:i + wc]
        if op == 71 and len(o) >= 2 and o[1] == NONUNIFORM:   # OpDecorate <id> NonUniform
            marked.add(o[0])
        elif op in CHAIN:
            defs[o[1]] = [o[k] for k in CHAIN[op] if k < len(o)]
        elif op in CHAIN_TAIL:
            defs[o[1]] = list(o[CHAIN_TAIL[op]:])
        if op in IMAGE_OPS and IMAGE_OPS[op] < len(o):
            uses.append((op, o[1] if IMAGE_OPS[op] else None, o[IMAGE_OPS[op]]))
        i += wc
    memo = {}

    def derived(x, depth=0):
        if x in marked:
            return True
        if x in memo or depth > 64:
            return memo.get(x, False)
        memo[x] = False
        memo[x] = any(derived(y, depth + 1) for y in defs.get(x, ()))
        return memo[x]

    n, bad = 0, []
    for op, rid, img in uses:
        if derived(img):
            n += 1
            if img not in marked:
                bad.append("%s %s <- image %%%d" % (OPNAMES.get(op, "Op%d" % op), "%%%d" % rid if rid else "", img))
    return n, bad


def words_of(header):
    words = [int(x, 16) for x in re.findall(r"0x[0-9a-fA-F]{8}", open(header).read())]
    return struct.pack("<%dI" % len(words), *words)


def deps_of(header):
    """The sources glslang's depfile names for `header` (realpaths), or None with no depfile."""
    try:
        text = open(header + ".d").read().replace("\\\n", " ")
    except OSError:
        return None
    return {os.path.realpath(p) for p in text.split(":", 1)[-1].split()} if ":" in text else set()


# ---- THE CONTROLS
HEAD = """#version 460
#extension GL_EXT_nonuniform_qualifier : require
layout( local_size_x = 1 ) in;
layout( set = 0, binding = 0, std430 ) buffer O { vec4 v; uint i; } o;
layout( set = 0, binding = 1 ) uniform sampler s;
layout( set = 0, binding = 2 ) uniform texture2DArray t[];
void main()
{
"""
CONTROLS = (   # (what, bindless reads, unmarked operands, body)
    ("the fetch through the constructor, only the index marked", 1, 1,
     "o.v = texelFetch( sampler2DArray( t[nonuniformEXT( o.i )], s ), ivec3( 0 ), 0 );"),
    ("the same fetch, the constructed image marked", 1, 0,
     "o.v = texelFetch( nonuniformEXT( sampler2DArray( t[nonuniformEXT( o.i )], s ) ), ivec3( 0 ), 0 );"),
    ("a sample through the constructor, only the index marked", 1, 1,
     "o.v = textureLod( sampler2DArray( t[nonuniformEXT( o.i )], s ), vec3( 0.5 ), 0.0 );"),
    ("a constant index", 0, 0, "o.v = texelFetch( sampler2DArray( t[1], s ), ivec3( 0 ), 0 );"),
)
red = []
with tempfile.TemporaryDirectory(prefix="bindless-nonuniform-") as d:
    for what, want_n, want_bad, body in CONTROLS:
        g, s = os.path.join(d, "c.comp"), os.path.join(d, "c.spv")
        open(g, "w").write(HEAD + body + "\n}\n")
        r = subprocess.run([glslang, "-V", "--target-env", "spirv1.4", "-S", "comp", "-o", s, g],
                           capture_output=True, text=True)
        if r.returncode != 0:
            print("FAIL: the control '%s' does not compile with %s: %s" % (what, glslang, r.stdout.strip()[-300:]))
            verdict(1)
        n, bad = unmarked(open(s, "rb").read())
        if (n, len(bad)) != (want_n, want_bad):
            red.append("the control '%s' reads %d bindless, %d unmarked (expected %d, %d): the census cannot see its class"
                       % (what, n, len(bad), want_n, want_bad))
        else:
            print("  ok   control: %s -> %d bindless, %d unmarked" % (what, n, len(bad)))
for b in red:
    print("FAIL: %s" % b)
if red:
    verdict(len(red))

# ---- THE CENSUS of the build's ray tier
headers = ray_headers(src, build)
if not headers:
    print("FAIL: no ray-tier SPIR-V among %s/build.ninja's outputs (build the tree)" % build)
    verdict(1)
covered, users, reads = set(), [], 0
for h in headers:
    name = os.path.basename(h)[:-6]
    try:
        n, bad = unmarked(words_of(h))
    except (OSError, ValueError) as e:
        print("FAIL: %s cannot be reflected: %s" % (name, e))
        verdict(1)
    deps = deps_of(h) or set()
    if any(os.path.basename(p) == INCLUDE for p in deps):
        users.append(name)
        covered |= deps
        reads += n
    for b in bad:
        red.append("%s: %s - the image operand of a bindless read lacks NonUniform (VUID-RuntimeSpirv-subgroupSize-10149): "
                   "mark the constructed image nonuniformEXT in %s" % (name, b, INCLUDE))
    if n:
        print("  %s: %d bindless read(s), %d unmarked" % (name, n, len(bad)))

# THE CLOSURE: every source that includes the one read is a source of a module read above
inc = re.compile(r'^[ \t]*#[ \t]*include[ \t]*[<"]([^>"]*/)?' + re.escape(INCLUDE) + r'[>"]', re.M)
exts = (".comp", ".glsl", ".vert", ".frag", ".geom", ".tesc", ".tese", ".mesh", ".task", ".any", ".rgen", ".rchit",
        ".rmiss", ".rahit", ".rint", ".rcall")
engine = os.path.join(src, "irisgl", "engine")
for top in ("src", "media"):
    for root, _dirs, files in os.walk(os.path.join(engine, top)):
        for f in files:
            p = os.path.realpath(os.path.join(root, f))
            if f == INCLUDE or not f.endswith(exts):
                continue
            try:
                text = open(p, errors="replace").read()
            except OSError:
                continue
            if inc.search(text) and p not in covered:
                red.append("%s includes %s but no module this row reads is built from it: extend the row to its "
                           "modules" % (os.path.relpath(p, src), INCLUDE))
print("  %d ray-tier modules read; the one bindless read's users: %s; %d bindless read(s) in them"
      % (len(headers), ", ".join(users) or "NONE", reads))
if not users or reads == 0:
    red.append("no bindless read found in the users of %s (users: %s): the census reads nothing"
               % (INCLUDE, ", ".join(users) or "none"))
for b in red:
    print("FAIL: %s" % b)
verdict(len(red))
