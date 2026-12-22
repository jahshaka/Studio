#!/usr/bin/env python3
# source.shaders_spirv_valid (URGENT #89, PHOTON-7 10-4; REBUILT on the engine's own bytes, NONDET-1's F3, 2026-11-21) - EVERY
# SHADER MODULE THE ENGINE RAN IS VALID SPIR-V, NOT ONLY WHAT THE DRIVER ACCEPTS. An invalid module the NVIDIA driver swallows
# reaches a merge unseen: the fog march's compare tap (irisgl d7582e77) gave the global shadow texture a depth image type that
# getShadow's parameter did not have, five of the self-test's 100 pixel shaders passed a mismatched OpFunctionCall argument,
# and only the validation layer's row (app.engine_selftest_validation, VUID-VkShaderModuleCreateInfo-pCode-08737) saw it.
#
# WHAT IT READS - THE BYTES THE ENGINE CREATED ITS MODULES FROM, at the build's cache key:
#   (1) THIS BUILD's WARM-UP's OWN entries (NONDET-1 stage 4, the lead's ruling 2026-11-29: the box's shared cache is a union
#       of every tree's forms at its cache id; each -off boot's list of the microcode keys it used, <build>/tests/<own>.warm-key
#       .used, irisgl/tests/support/shadercache_entries.py) of the two warm MICROCODE CACHES where the warm-up put them - the box
#       root's directories (warm-app-cache.sh --where), else the tree's <build>/tests/.shadercache/microcode.cache (the app's warm-up) and
#       <build>/tests/.shadercache-engine/microcode.cache (the engine rows'): Ogre's file (uint32 count; per entry a
#       16-byte hash, a uint32 length, the blob), each blob the fork's JRL0 frame (OgreVulkanProgram.cpp:317-430: the magic
#       'JRL0', the per-binding-type array-range keys, the SPIR-V) - vertex, pixel AND COMPUTE (Hlms compute, Photon, the
#       gather's Hlms side): the old row re-compiled the app warm-up's GLSL DUMP, which holds no compute module at all
#       (JAHSHAKA_HLMS_DEBUG_DIR reaches the PBS and Atom Hlms only, OgreEngine.cpp:4296-4298; NONDET-1 F3);
#   (2) THE RAY TIER's BUILT-IN SPIR-V, compiled into the engine at build time (<build>/engine/generated/rayquery/*_spv.h,
#       glslangValidator --target-env spirv1.4): no disk cache holds it.
# A cache whose warm stamp is not this build's key is REFUSED (run scripts/warm-app-cache.sh <build>; spec.sh warms first).
# WHAT IT DOES: each module (deduplicated by its bytes) through spirv-val --relax-block-layout --target-env vulkan1.2 - the
# validation layer's own check - in parallel over our CPUs; its stage read from its OpEntryPoint. Every invalid module is
# RED, named (its source, its cache hash, its stage, spirv-val's line); a frame the parser cannot read is RED (a format the
# row no longer understands validates nothing). FIRST, THE NEGATIVE CONTROLS: the fault's own pattern, compiled by the
# build's glslang and wrapped in a synthetic JRL0 frame of a synthetic cache, must be found INVALID through the same path; a
# truncated cache must be refused.
# WHAT THE DELETED GLSL DUMP PROVED THAT THE BLOBS DO NOT: ONE thing - that each dumped vertex/pixel permutation COMPILES under
# our emulated preamble (a permutation the engine failed to compile leaves no module in any cache; the engine counts its compile
# failures itself: the self-test's line, quoted with the six). Nothing else: its coverage was a subset (the app warm-up's vertex
# and pixel shaders only), and a module no warm-up and no row created is in neither the dump nor a cache.
import concurrent.futures, hashlib, os, shutil, struct, subprocess, sys, tempfile

src, build = sys.argv[1], sys.argv[2]
sys.path.insert(0, os.path.join(src, "irisgl", "tests", "support"))
import shadercache_read   # noqa: E402  (the stored layer, 7.10: the controls write their microcode.cache as the engine stores it)
from shadercache_entries import read_cache, stage_of, warm_modules  # noqa: E402  (the one reader of the cache and of the warm-up's list)
glslang = sys.argv[3] if len(sys.argv) > 3 else (shutil.which("glslangValidator") or "/usr/bin/glslangValidator")
spirv_val = shutil.which("spirv-val")
JRL0 = 0x304C524A


def fail(msg):
    print("FAIL: " + msg)
    sys.exit(1)


if not spirv_val or not os.path.isfile(glslang):
    fail("needs glslangValidator (%s) and spirv-val (spirv-tools)" % glslang)


def validate(spv):
    """None valid; else spirv-val's first two lines."""
    with tempfile.NamedTemporaryFile(suffix=".spv") as f:
        f.write(spv)
        f.flush()
        v = subprocess.run([spirv_val, "--relax-block-layout", "--target-env", "vulkan1.2", f.name], capture_output=True,
                           text=True)
    return None if v.returncode == 0 else " | ".join((v.stderr or v.stdout).strip().split("\n")[:2])


def jrl0_cache(path, spvs):
    """A synthetic microcode.cache of JRL0 frames (no binding-type ranges), stored as the engine stores it - the negative
    controls' input."""
    raw = struct.pack("<I", len(spvs))
    for i, spv in enumerate(spvs):
        blob = struct.pack("<II", JRL0, 0) + struct.pack("<I", len(spv)) + spv
        raw += hashlib.md5(b"%d" % i).digest() + struct.pack("<I", len(blob)) + blob
    with open(path, "wb") as f:
        f.write(shadercache_read.pack("microcode.cache", raw))


# ---- THE NEGATIVE CONTROLS: the fault's own pattern (a global texture used directly in a comparison sampler's constructor
# and passed to a function's texture2D parameter), compiled by the build's glslang, wrapped in a JRL0 frame, read back by
# read_cache and found INVALID; and a truncated cache refused
CONTROL = """#version 460 core
layout( set = 0, binding = 0 ) uniform texture2D texShadowMap0;
layout( set = 0, binding = 1 ) uniform samplerShadow shadowSampler;
layout( location = 0 ) out vec4 outColour;
float tap( texture2D t, samplerShadow s, vec2 uv, float d ) { return texture( sampler2DShadow( t, s ), vec3( uv, d ) ); }
void main()
{
    float direct = texture( sampler2DShadow( texShadowMap0, shadowSampler ), vec3( 0.5, 0.5, 0.5 ) );
    outColour = vec4( direct + tap( texShadowMap0, shadowSampler, vec2( 0.5 ), 0.5 ) );
}
"""
with tempfile.TemporaryDirectory(prefix="spv-control-") as d:
    g, o, c = os.path.join(d, "c.frag"), os.path.join(d, "c.spv"), os.path.join(d, "microcode.cache")
    open(g, "w").write(CONTROL)
    r = subprocess.run([glslang, "-V", "-S", "frag", "-o", o, g], capture_output=True, text=True)
    if r.returncode != 0 or not os.path.isfile(o):
        fail("the negative control does not compile with %s: %s" % (glslang, r.stdout.strip()[-200:]))
    jrl0_cache(c, [open(o, "rb").read()])
    mods = read_cache(c)
    why = validate(mods[0][1]) if len(mods) == 1 else "read %d modules" % len(mods)
    if why is None or stage_of(mods[0][1]) != "frag":
        fail("the negative control (the fog march's fault pattern, in a JRL0 frame) was found VALID or not a pixel shader "
             "(%s): the check cannot see the class it guards" % stage_of(mods[0][1]))
    print("  ok   the negative control (the fault's pattern, framed as the engine frames it) is found invalid: %s" % why[:140])
    data = shadercache_read.read_layer(c)   # (the CONTENT truncated, stored whole: the parser's own law, not zstd's)
    open(c, "wb").write(shadercache_read.pack("microcode.cache", data[:len(data) - 7]))
    try:
        read_cache(c)
        fail("a truncated cache was READ: the parser would validate a part of a module and call it whole")
    except ValueError as e:
        print("  ok   a truncated cache is refused: %s" % str(e).split(": ", 1)[-1][:120])

# ---- THE CACHES: THIS BUILD's WARM-UP's OWN MODULES (shadercache_entries.warm_modules: the two caches' entries the -off boots'
# lists name - the box's shared cache is a union of every tree's forms at its cache id, NONDET-1 stage 4 - and the ray tier's
# built-ins)
try:
    modules, nrq = warm_modules(src, build)
except ValueError as e:
    fail(str(e))
counts = {}
for st, srcs, _ in modules.values():
    for s in {s for s, _ in srcs}:
        counts.setdefault(s, {}).setdefault(st, 0)
        counts[s][st] += 1
if not counts.get("app", {}).get("frag") or not counts.get("engine", {}).get("comp"):
    fail("the caches hold no app pixel shader or no engine compute module (%s): not a warm-up's cache" % counts)
workers = len(os.sched_getaffinity(0)) if hasattr(os, "sched_getaffinity") else (os.cpu_count() or 4)
bad = []
with concurrent.futures.ThreadPoolExecutor(max_workers=workers) as ex:
    for k, why in zip(list(modules), ex.map(lambda k: validate(modules[k][2]), list(modules))):
        if why:
            bad.append((k, why))
for k, why in bad:
    st, srcs, _ = modules[k]
    print("  FAIL %s module %s (%s): %s" % (st, k[:16], ", ".join("%s %s" % s for s in srcs[:3]), why[:300]))
for s in sorted(counts):
    print("  %-8s %s" % (s, ", ".join("%s %d" % (st, n) for st, n in sorted(counts[s].items()))))
print("%s: %d distinct modules (the app and engine warm-ups' own at their keys, the ray tier's %d built-ins), %d invalid" %
      ("FAIL" if bad else "PASS", len(modules), nrq, len(bad)))
sys.exit(1 if bad else 0)
