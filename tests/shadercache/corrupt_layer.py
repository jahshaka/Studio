#!/usr/bin/env python3
"""shadercache.corrupt_layer - A LAYER WHOSE COUNTS DISAGREE WITH ITS BYTES IS REFUSED, NEVER A HANG OR A CRASH
(SHADER-SYSTEM-1 7.10's red once: the fork's GpuProgramManager::loadMicrocodeCache trusted the count it read).

THE LOADERS (CODING_RULES 2: every data-driven loop bounded): every count a cache loader reads - the microcode loader's
entry count and lengths (fork OgreMain/src/OgreGpuProgramManager.cpp loadMicrocodeCache), the Hlms disk cache's lists and
strings (fork OgreMain/src/OgreHlmsDiskCache.cpp loadFrom and its readers), the compute layer's records (irisgl
engine/src/ComputeRecord.cpp readComputeLayer) - is checked against the bytes present before it drives a loop or an
allocation. The layers here are VALID STORED FILES (a zstd frame, the manifest's length, hash and raw size rewritten to
match) whose CONTENT lies: the checks the stored form has (the hash, zstd's checksum) pass, the loaders' own decide.
THE BOOTS (jahengine, script_compressed.js - shadercache.compressed's boot: a Pbs floor and the voxel GI, so every layer
has entries - each a process of its own, BOUNDED at 15 s against its ~2 s, on a cache directory of the part's own:
JAHSHAKA_SHADER_CACHE_DIR, never the box's shared cache). THE ROW IS SPLIT BY PROOF (CODING_RULES 5: an engine row's
class budget is 10 s; seven boots were 14 s), ONE CHAIN on one cache's bytes (CODING_RULES 6):
  `cold` (the FIXTURES_SETUP) - boot 0, COLD on an empty directory: it compiles (the count every refused generation must
         compile again) and saves; its whole cache and that count are kept for the parts;
  `count` (the hang and count cases A-D), `enum` (E), `ceiling` (F) - one boot per case, each on a copy of boot 0's whole
         cache (one case's red never hides the next);
  `clean` (the FIXTURES_CLEANUP, no boot) - boot 0's cache removed.
THE CASES:
  A. microcode.cache, its entry count raised to 0xFFFFFFFF (the found hang: ~4.3 billion iterations);
  B. microcode.cache, its content TRUNCATED in the middle of an entry's microcode (the length read exceeds the bytes);
  C. the largest hlms.N.bin, its recipe count raised to 0xFFFFFFFF (an allocation from it: std::length_error, a crash);
  D. compute.bin, its record count raised to 2^64-1;
  E. the largest hlms.N.bin, its first PSO's first vertex element's TYPE raised to 0xFFFFFFFF (an enum no enumerator
     names: fork OgreHlmsDiskCache.cpp loadFrom checks every enum and bool byte before use);
  F. microcode.cache replaced by a crafted zstd frame that DECLARES 2^62 bytes, its manifest's raw size the same (the
     two agree): past the raw ceiling every layer is held to (OgreShaderCache.cpp kMaxLayerRawBytes), refused before
     the allocation (unbounded, it was std::bad_alloc out of the load: a crash).
THE LAWS:
  (0) `cold`: boot 0 compiles above zero (the CONTROL of law (2));
  (1) BOUNDED: every boot exits 0 within its bound and prints its line;
  (2) EVERY CASE REFUSED, THE GENERATION COLD ONCE (spec :95, ONE RULE FOR EVERY LAYER, the compute layer's too:
      "load failed (...) - starting cold"): the case's layer named in layersNotLoaded, no microcode, no Hlms layer and no
      compute record loaded, and it compiles exactly boot 0's count (nothing of the refused generation reached Ogre: the
      CONTROL above zero); a compute case's save files boot 0's record count again (its CONTROL above zero);
  (3) ...AND EACH SAVE MAKES IT WHOLE: after every boot the directory is one consistent generation (shadercache_check)
      whose case layer decodes to its manifest's raw size.
RED ONCE (spikes/shader-system-1/w2b/red-once/shadercache.corrupt_layer.<part>.txt): each part at its loaders unchecked.
Run: corrupt_layer.py cold|count|enum|ceiling <jahengine> <script_compressed.js> <tests/support/shadercache_read.py>
     <tests/support/shadercache_check.py>   |   corrupt_layer.py clean
"""
import importlib.util
import os
import re
import shutil
import struct
import subprocess
import sys

ROW = "shadercache.corrupt_layer"
BOOT0 = "corrupt-layer-boot0"   # the chain's one cache (beside it BOOT0 + ".count": boot 0's compiled count), cwd-relative
LINE = re.compile(r"COMPRESSED compiled=(\d+) microcode=(\d) hlms=(\d+) compute=(\d+) notLoaded=(\S+)")
# A COLD PRIME WAITS FOR THE ENGINE's OWN EXIT (the lead's ruling 27 (a), FINAL-READ-641a4a2b9.md B1: the prime of this row cut
# its own engine at the bound, so a cold driver stored 15 s of compiles a run - REDS-C8's warm-up NOT PRIMED three runs in a row):
# under JAH_COLD_PRIME=1 (tests/support/warm_cold_rows.sh, its row's or its setup's run in the prime) no bound of the row's own -
# the prime's deadline bounds the run (warm_cold_rows.sh's `timeout`; a setup's, its ctest TIMEOUT). The row's own run keeps it.
BOUND_S = None if os.environ.get("JAH_COLD_PRIME") == "1" else 15
FAILS = []


def law(ok, what):
    print(("ok:   " if ok else "FAIL: ") + what, flush=True)
    if not ok:
        FAILS.append(what)


def load(name, path):
    s = importlib.util.spec_from_file_location(name, path)
    m = importlib.util.module_from_spec(s)
    s.loader.exec_module(m)
    return m


def boot(jahengine, script, what, env):
    """The boot's read of the cache, or None (a law already said why)."""
    try:
        run = subprocess.run([jahengine, "--script", script, "--name", ROW + "." + what.split(",")[0].replace(" ", "_")],
                             stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace", env=env,
                             timeout=BOUND_S)
    except subprocess.TimeoutExpired as e:
        out = e.stdout or ""
        sys.stdout.write(out.decode(errors="replace") if isinstance(out, bytes) else out)
        law(False, "(1) %s: jahengine did not exit within its bound (%d s)" % (what, BOUND_S))
        return None
    sys.stdout.write(run.stdout)
    m = None
    for line in run.stdout.splitlines():
        m = LINE.search(line) or m
    law(run.returncode == 0 and m is not None,
        "(1) %s: jahengine exited %d within its bound%s" % (what, run.returncode, "" if m else ", no COMPRESSED line"))
    if run.returncode != 0 or m is None:
        return None
    return {"compiled": int(m.group(1)), "microcode": m.group(2) == "1", "hlms": int(m.group(3)),
            "compute": int(m.group(4)), "notLoaded": [] if m.group(5) == "-" else m.group(5).split(",")}


def manifest_lines(d):
    with open(os.path.join(d, "cache-manifest.txt")) as f:
        return f.read().splitlines()


def raw_of(d, name):
    """The manifest's raw size of `name`, or -1."""
    for line in manifest_lines(d):
        p = line.split()
        if len(p) >= 6 and p[0] == "file" and p[1] == name:
            return int(p[5])
    return -1


def rewrite(sr, ck, d, name, raw):
    """`name` stored again from the raw bytes `raw` (or, for a CraftedFrame, its own stored bytes and raw size), its
    manifest line made to match: a VALID stored file."""
    stored = raw.stored if isinstance(raw, CraftedFrame) else sr.pack(name, raw)
    with open(os.path.join(d, name), "wb") as f:
        f.write(stored)
    h = ck.engine_hash(d) or ck.fallback(len(stored))
    out = []
    for line in manifest_lines(d):
        p = line.split()
        if len(p) >= 6 and p[0] == "file" and p[1] == name:
            p[2], p[3], p[5] = str(len(stored)), h(stored), str(len(raw))
            line = " ".join(p)
        out.append(line)
    with open(os.path.join(d, "cache-manifest.txt"), "w") as f:
        f.write("\n".join(out) + "\n")


def micro_count(raw):
    return struct.pack("<I", 0xFFFFFFFF) + raw[4:]


def micro_truncate(raw):
    """Cut in the middle of the microcode of the entry that holds the file's midpoint (a hash of 16 bytes, a uint32
    length, the bytes: fork OgreGpuProgramManager.cpp saveMicrocodeCache)."""
    (n,) = struct.unpack_from("<I", raw, 0)
    at = 4
    for _ in range(n):
        (length,) = struct.unpack_from("<I", raw, at + 16)
        data = at + 20
        if data + length >= len(raw) // 2 and length >= 2:
            return raw[:data + length // 2]
        at = data + length
    raise ValueError("microcode.cache: no entry to cut")


def hlms_recipe_count_at(raw):
    """The offset of an hlms.N.bin's recipe count (fork OgreHlmsDiskCache.cpp saveTo; the engine's walk:
    OgreShaderCache.cpp hlmsParts): version, debug-string size, hash bits (3 x u16), the template hash (16), the type
    (u8), the shader profile (a u32-prefixed string), the language (u16), precision and the fast hack (2 x u8), the piece
    files (a u32 count of a 16-byte hash and two strings each), then the recipe count."""
    at = 2 + 2 + 2 + 16 + 1
    at += 4 + struct.unpack_from("<I", raw, at)[0]
    at += 2 + 1 + 1
    (pieces,) = struct.unpack_from("<I", raw, at)
    at += 4
    for _ in range(pieces):
        at += 16
        for _ in range(2):
            at += 4 + struct.unpack_from("<I", raw, at)[0]
    return at


def hlms_count(raw):
    at = hlms_recipe_count_at(raw)
    return raw[:at] + struct.pack("<I", 0xFFFFFFFF) + raw[at + 4:]


def compute_count(raw):
    return raw[:8] + struct.pack("<Q", 0xFFFFFFFFFFFFFFFF) + raw[16:]


STAGES = 5   # fork OgreCommon.h ShaderType: NumShaderTypes


def hlms_first_vertex_type_at(raw):
    """The offset of the first PSO's first vertex element's type in an hlms.N.bin (fork OgreHlmsDiskCache.cpp saveTo,
    read as loadFrom reads it): the recipes (each a RenderableCache and a String per stage), the PSO count, then PSO 0's
    RenderableCache, its pass properties, its vertex buffer count and buffer 0's element count. An IdString is its u32
    hash and, when the file's debug-string size (the header's second u16) is not 0, a u16-prefixed string; a String is
    u32-prefixed; a RenderableCache its properties (a u32 count of an IdString and an int32) and a u32-counted list of
    (IdString, String) per stage."""
    (debug,) = struct.unpack_from("<H", raw, 2)
    at = [hlms_recipe_count_at(raw)]

    def u32():
        (v,) = struct.unpack_from("<I", raw, at[0])
        at[0] += 4
        return v

    def idstring():
        at[0] += 4
        if debug:
            (n,) = struct.unpack_from("<H", raw, at[0])
            at[0] += 2 + n

    def string():
        n = u32()   # (read first: `at[0] += u32()` would add to the offset before the read moved it)
        at[0] += n

    def properties():
        for _ in range(u32()):
            idstring()
            at[0] += 4

    def renderable():
        properties()
        for _ in range(STAGES):
            for _ in range(u32()):
                idstring()
                string()

    for _ in range(u32()):
        renderable()
        for _ in range(STAGES):
            string()
    if u32() == 0:
        raise ValueError("no PSO")
    renderable()
    properties()
    if u32() == 0 or u32() == 0:
        raise ValueError("PSO 0 has no vertex element")
    if at[0] + 4 > len(raw):
        raise ValueError("the walk passed the layer's end")
    return at[0]


def hlms_vertex_type(raw):
    at = hlms_first_vertex_type_at(raw)
    return raw[:at] + struct.pack("<I", 0xFFFFFFFF) + raw[at + 4:]


class CraftedFrame:
    """A zstd frame header alone (RFC 8878 3.1.1: the magic; a descriptor 0xE0 - an 8-byte content size, single
    segment, no checksum, no dictionary; the content size), then one empty last raw block: it DECLARES `raw` bytes."""
    def __init__(self, raw):
        self.raw = raw
        self.stored = struct.pack("<I", 0xFD2FB528) + bytes([0xE0]) + struct.pack("<Q", raw) + bytes([1, 0, 0])

    def __len__(self):
        return self.raw


def micro_past_ceiling(raw):
    return CraftedFrame(1 << 62)


def records(sr, d):
    """compute.bin's record count in the directory `d` (after its 8-byte magic: irisgl ComputeRecord.cpp), or -1."""
    try:
        return struct.unpack_from("<Q", sr.read_layer(os.path.join(d, "compute.bin")), 8)[0]
    except (OSError, ValueError, struct.error):
        return -1


def largest_hlms(d):
    best, size = None, -1
    for line in manifest_lines(d):
        p = line.split()
        if len(p) >= 6 and p[0] == "file" and p[1].startswith("hlms.") and int(p[5]) > size:
            best, size = p[1], int(p[5])
    return best


CASES = {
    "count": [("A", "microcode.cache", "its entry count raised to 0xFFFFFFFF", micro_count, "microcode"),
              ("B", "microcode.cache", "its content truncated mid-entry", micro_truncate, "microcode"),
              ("C", None, "its recipe count raised to 0xFFFFFFFF", hlms_count, "hlms"),
              ("D", "compute.bin", "its record count raised to 2^64-1", compute_count, "compute")],
    "enum": [("E", None, "its first vertex element's type raised to 0xFFFFFFFF", hlms_vertex_type, "hlms")],
    "ceiling": [("F", "microcode.cache", "a crafted frame and manifest line declaring 2^62 raw bytes",
                 micro_past_ceiling, "microcode")],
}


def cold(jahengine, script, env, cache):
    """The FIXTURES_SETUP: boot 0 on the empty `cache`, kept as BOOT0 with its compiled count beside it."""
    pristine = os.path.abspath(BOOT0)
    shutil.rmtree(pristine, ignore_errors=True)
    b0 = boot(jahengine, script, "boot 0, cold on an empty cache", env)
    if not b0:
        law(False, "boot 0 did not run: no part can")
        return
    law(b0["compiled"] > 0, "(0) boot 0 compiled %d (the count a cold generation compiles)" % b0["compiled"])
    shutil.copytree(cache, pristine)
    with open(pristine + ".count", "w") as f:
        f.write("%d\n" % b0["compiled"])


def cases(part, jahengine, script, env, cache, sr, ck):
    """One boot per case of `part`, each on a copy of boot 0's whole cache."""
    pristine = os.path.abspath(BOOT0)
    try:
        with open(pristine + ".count") as f:
            b0 = {"compiled": int(f.read())}
    except (OSError, ValueError) as e:
        law(False, "boot 0's cache is not there (%s): the fixture %s.cold did not run" % (e, ROW))
        return
    ran = 0
    for case, name, how, corrupt, layer in CASES[part]:
        shutil.rmtree(cache, ignore_errors=True)   # each case on boot 0's whole cache: one case's red never hides the next
        shutil.copytree(pristine, cache)
        name = name or largest_hlms(cache)
        try:
            raw = sr.read_layer(os.path.join(cache, name))
            bad = corrupt(raw)
        except (OSError, ValueError, TypeError, struct.error) as e:
            law(False, "case %s: %s cannot be corrupted as the case says (%s)" % (case, name, e))
            continue
        rewrite(sr, ck, cache, name, bad)
        what = "case %s, %s %s" % (case, name, how)
        print("info: %s - raw %d -> %d bytes, stored and its manifest line rewritten" % (what, len(raw), len(bad)),
              flush=True)
        b = boot(jahengine, script, what, env)
        if not b:
            continue
        ran += 1
        law(layer in b["notLoaded"] and not b["microcode"] and b["hlms"] == 0 and b["compute"] == 0 and
            b["compiled"] == b0["compiled"] > 0,
            "(2) case %s REFUSED, THE GENERATION COLD: layersNotLoaded %s, microcode %d, %d hlms layer(s), %d compute "
            "record(s), compiled %d of a cold generation's %d"
            % (case, ",".join(b["notLoaded"]) or "-", b["microcode"], b["hlms"], b["compute"], b["compiled"],
               b0["compiled"]))
        if layer == "compute":
            before, after = records(sr, pristine), records(sr, cache)
            law(after == before > 0, "(2) case %s: its save filed %d compute record(s) again of boot 0's %d (the "
                                     "CONTROL above zero)" % (case, after, before))
        rc, why = ck.check(cache)
        try:
            back = len(sr.read_layer(os.path.join(cache, name)))
        except (OSError, ValueError):
            back = -1
        law(rc == 0 and back == raw_of(cache, name) >= 0,
            "(3) case %s's save made it whole: %s; %s decodes to %d of its raw %d" % (case, why, name, back,
                                                                                    raw_of(cache, name)))
    if ran != len(CASES[part]):
        law(False, "%d of the %d cases ran" % (ran, len(CASES[part])))


def main():
    part = sys.argv[1] if len(sys.argv) > 1 else ""
    if part == "clean" and len(sys.argv) == 2:   # the FIXTURES_CLEANUP: boot 0's cache, by its one name
        pristine = os.path.abspath(BOOT0)
        shutil.rmtree(pristine, ignore_errors=True)
        if os.path.exists(pristine + ".count"):
            os.remove(pristine + ".count")
        law(not os.path.exists(pristine) and not os.path.exists(pristine + ".count"), "boot 0's cache removed")
        print(ROW + ".clean" + (": FAILED (%d)" % len(FAILS) if FAILS else ": PASSED"), flush=True)
        return 1 if FAILS else 0
    if part not in ("cold",) + tuple(CASES) or len(sys.argv) != 6:
        print("\n".join(__doc__.strip().splitlines()[-2:]), flush=True)
        print(ROW + ": FAILED (1)", flush=True)
        return 1
    jahengine, script, read_py, check_py = sys.argv[2:]
    sr = load("shadercache_read", read_py)
    ck = load("shadercache_check", check_py)
    cache = os.path.abspath("corrupt-layer-cache." + part)   # the part's own: the parts may run side by side
    shutil.rmtree(cache, ignore_errors=True)
    os.makedirs(cache)
    env = dict(os.environ, JAHSHAKA_SHADER_CACHE_DIR=cache)
    try:
        if part == "cold":
            cold(jahengine, script, env, cache)
        else:
            cases(part, jahengine, script, env, cache, sr, ck)
    finally:
        shutil.rmtree(cache, ignore_errors=True)
    print(ROW + "." + part + (": FAILED (%d)" % len(FAILS) if FAILS else ": PASSED"), flush=True)
    return 1 if FAILS else 0


if __name__ == "__main__":
    sys.exit(main())
