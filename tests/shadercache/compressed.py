#!/usr/bin/env python3
"""shadercache.compressed - OUR SHADER CACHE FILES ARE STORED COMPRESSED, AND READ BACK WHOLE (SHADER-SYSTEM-1 7.10;
irisgl engine/src/OgreShaderCache.cpp: storedCompressed, packLayer, readVerifiedAt).

THE STORED FORM: the hlms, microcode and compute layers are ONE zstd frame each (level 3, the frame checksum on);
pipeline.cache raw. The manifest (format 3) names each file's STORED length and hash, its layer key and its RAW size.
THE BOOTS (jahengine, script_compressed.js: a Pbs floor and the voxel GI in a synchronous view, each a process of its
own on ONE cache directory of the row's own, made EMPTY - JAHSHAKA_SHADER_CACHE_DIR - never the box's shared cache):
  1. COLD on the empty directory: it compiles and its teardown saves;
  2. WARM on boot 1's directory: it reads what boot 1 saved;
  3. after ONE FLIPPED BYTE in the middle of the stored microcode.cache (its manifest as it was).
Each prints "COMPRESSED compiled=<compiledThisRun> microcode=<0|1> hlms=<n> compute=<n> notLoaded=<layers|->".
THE LAWS:
  (1) STORED SMALLER: after boot 1 the manifest is format 3 and names every compressed layer (microcode.cache, compute.bin,
      at least one hlms.N.bin), each decoding (Python's own zstd) to exactly its raw size; together they are stored in
      fewer bytes than raw, and so are microcode.cache and compute.bin each (the layers boot 2 reads entries from). A
      layer with no entries (an Hlms header alone, 49 bytes measured) cannot shrink - a frame costs its magic, header, block
      header and checksum - so each layer's own bar is zstd's worst case, ZSTD_COMPRESSBOUND (zstd.h:249: n + n/256 +
      (128 KiB - n)/2048 below 128 KiB); pipeline.cache's raw size is its stored size;
  (2) THE ROUND TRIP: boot 2 loaded the microcode, at least one hlms layer and compute records, and compiled NOTHING;
  (3) A FLIPPED BYTE IS REFUSED BY NAME: boot 3 does not load the microcode (layersNotLoaded names it), the generation
      cold once - it compiles (the CONTROL above zero);
  (4) ...AND ITS SAVE MAKES IT WHOLE: after boot 3 the directory is one consistent generation (shadercache_check: every
      file's stored length and hash its manifest's) and its microcode layer decodes to its raw size again.
RED ONCE (spikes/shader-system-1/w2b/red-once/shadercache.compressed.txt): the decompress removed - boot 2 refuses every
layer ((2) red).
Run: compressed.py <jahengine> <script_compressed.js> <irisgl/tests/support/shadercache_read.py> <irisgl/tests/support/shadercache_check.py>
"""
import importlib.util
import os
import re
import shutil
import subprocess
import sys

ROW = "shadercache.compressed"
LINE = re.compile(r"COMPRESSED compiled=(\d+) microcode=(\d) hlms=(\d+) compute=(\d+) notLoaded=(\S+)")
FAILS = []
# A COLD PRIME WAITS FOR THE ENGINE's OWN EXIT (the lead's ruling 27 (a), FINAL-READ-641a4a2b9.md B1: the prime of this row cut
# its own engine at the bound, so a cold driver stored 15 s of compiles a run - REDS-C8's warm-up NOT PRIMED three runs in a row):
# under JAH_COLD_PRIME=1 (tests/support/warm_cold_rows.sh, its row's or its setup's run in the prime) no bound of the row's own -
# the prime's deadline bounds the run (warm_cold_rows.sh's `timeout`; a setup's, its ctest TIMEOUT). The row's own run keeps it.
BOUND_S = None if os.environ.get("JAH_COLD_PRIME") == "1" else 15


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
    # (each boot BOUNDED, 15 s against its ~1.5 s: a boot that hangs - Ogre's loader handed bytes it cannot read trusts
    # their count - is named, not left to the row's cap)
    try:
        run = subprocess.run([jahengine, "--script", script, "--name", ROW + "." + what.split()[1].rstrip(",")],
                             stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace", env=env,
                             timeout=BOUND_S)
    except subprocess.TimeoutExpired as e:
        sys.stdout.write((e.stdout or b"").decode(errors="replace") if isinstance(e.stdout, bytes) else (e.stdout or ""))
        law(False, "%s: jahengine did not exit within its bound (%d s)" % (what, BOUND_S))
        return None
    sys.stdout.write(run.stdout)
    m = None
    for line in run.stdout.splitlines():
        m = LINE.search(line) or m
    law(run.returncode == 0 and m is not None,
        "%s: jahengine exited %d%s" % (what, run.returncode, "" if m else ", no COMPRESSED line"))
    if run.returncode != 0 or m is None:
        return None
    return {"compiled": int(m.group(1)), "microcode": m.group(2) == "1", "hlms": int(m.group(3)),
            "compute": int(m.group(4)), "notLoaded": [] if m.group(5) == "-" else m.group(5).split(",")}


def manifest(d):
    """(format, {name: (stored bytes, raw bytes)}) of the directory's manifest."""
    fmt, files = None, {}
    with open(os.path.join(d, "cache-manifest.txt")) as f:
        for line in f:
            p = line.split()
            if p and p[0] == "jahshaka-shader-cache":
                fmt = p[1]
            elif p and p[0] == "file" and len(p) >= 6:
                files[p[1]] = (int(p[2]), int(p[5]))
    return fmt, files


def bound(n):
    """zstd's worst-case stored size of n raw bytes (ZSTD_COMPRESSBOUND, irisgl/thirdparty/zstd/lib/zstd.h:249)."""
    return n + (n >> 8) + (((128 << 10) - n) >> 11 if n < (128 << 10) else 0)


def decoded(sr, d, name):
    try:
        return len(sr.read_layer(os.path.join(d, name)))
    except (OSError, ValueError):
        return -1


def main():
    if len(sys.argv) != 5:
        print(__doc__.strip().splitlines()[-1], flush=True)
        print(ROW + ": FAILED (1)", flush=True)
        return 1
    jahengine, script, read_py, check_py = sys.argv[1:]
    sr = load("shadercache_read", read_py)
    ck = load("shadercache_check", check_py)
    cache = os.path.abspath("compressed-cache")
    shutil.rmtree(cache, ignore_errors=True)
    os.makedirs(cache)
    env = dict(os.environ, JAHSHAKA_SHADER_CACHE_DIR=cache)
    try:
        b1 = boot(jahengine, script, "boot 1, cold on an empty cache", env)
        if b1:
            fmt, files = manifest(cache)
            packed = sorted(n for n in files if sr.compressed(n))
            print("info: format %s; stored / raw bytes: %s" % (fmt, ", ".join(
                "%s %d / %d" % (n, files[n][0], files[n][1]) for n in sorted(files))), flush=True)
            law(fmt == "3" and "microcode.cache" in files and "compute.bin" in files and
                any(n.startswith("hlms.") for n in files),
                "(1) the manifest is format 3 (%s) and names microcode.cache, compute.bin and an hlms layer (%s)"
                % (fmt, " ".join(packed)))
            law(packed and all(decoded(sr, cache, n) == files[n][1] and files[n][0] <= bound(files[n][1]) for n in packed),
                "(1) every compressed layer decodes to exactly its raw size, stored within zstd's worst case (%s)"
                % ", ".join("%s %d of bound %d, decodes %d of %d" % (n, files[n][0], bound(files[n][1]),
                                                                     decoded(sr, cache, n), files[n][1]) for n in packed))
            stored, raw = sum(files[n][0] for n in packed), sum(files[n][1] for n in packed)
            law(stored < raw and all(files[n][0] < files[n][1] for n in ("microcode.cache", "compute.bin") if n in files),
                "(1) STORED SMALLER: the compressed layers %d bytes stored of %d raw (%.1fx); microcode.cache %s, "
                "compute.bin %s" % (stored, raw, raw / max(stored, 1), files.get("microcode.cache"), files.get("compute.bin")))
            law("pipeline.cache" not in files or files["pipeline.cache"][0] == files["pipeline.cache"][1],
                "(1) pipeline.cache is stored raw (%s)" % (files.get("pipeline.cache"),))
        b2 = b1 and boot(jahengine, script, "boot 2, warm on boot 1's cache", env)
        if b2:
            law(b2["microcode"] and b2["hlms"] > 0 and b2["compute"] > 0 and b2["compiled"] == 0,
                "(2) THE ROUND TRIP: boot 2 loaded the microcode (%d), %d hlms layer(s), %d compute record(s) and "
                "compiled %d" % (b2["microcode"], b2["hlms"], b2["compute"], b2["compiled"]))
            micro = os.path.join(cache, "microcode.cache")
            with open(micro, "r+b") as f:
                f.seek(0, os.SEEK_END)
                mid = f.tell() // 2
                f.seek(mid)
                c = f.read(1)
                f.seek(mid)
                f.write(bytes([c[0] ^ 0x5A]))
        b3 = b2 and boot(jahengine, script, "boot 3, one byte of the stored microcode.cache flipped", env)
        if b3:
            law(not b3["microcode"] and "microcode" in b3["notLoaded"] and b3["compiled"] > 0,
                "(3) the flipped byte is refused: layersNotLoaded %s, the generation cold once - compiled %d (the "
                "CONTROL above zero)" % (",".join(b3["notLoaded"]) or "-", b3["compiled"]))
            rc, why = ck.check(cache)
            _, files = manifest(cache)
            raw = files.get("microcode.cache", (0, -2))[1]
            law(rc == 0 and decoded(sr, cache, "microcode.cache") == raw,
                "(4) boot 3's save made it whole: %s; microcode.cache decodes to its raw size %d" % (why, raw))
        if not b3:
            FAILS.append("the boots did not all run")
    finally:
        shutil.rmtree(cache, ignore_errors=True)
    print(ROW + (": FAILED (%d)" % len(FAILS) if FAILS else ": PASSED"), flush=True)
    return 1 if FAILS else 0


if __name__ == "__main__":
    sys.exit(main())
