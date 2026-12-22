#!/usr/bin/env python3
"""shadercache.merge_refusals - THE CACHE MERGE's UNION AND ITS REFUSALS, at the CLI fresh_home.sh's promotion runs
(`jahlab --merge-shader-cache <into> <from>`; mergeShaderCache, irisgl/engine/include/jahshaka/engine/Engine.h). CPU: no
display, no card - two toy caches in the engine's own container, format 3 (a manifest whose lines carry each file's length
and the engine's hash AS STORED, its layer key and its raw size; a microcode layer in Ogre's format - a count, then per
blob its 16-byte hash, its length, its bytes - stored as the engine stores it, one zstd frame: tests/support/
shadercache_read.py). The live union of every layer is shadercache.merge's.

THE LAWS:
  1  THE UNION: into {h1, h2} + from {h2, h3} -> exit 0, "microcode 3 (+1)"; into's layer holds h1 h2 h3 once each, in
     the hash's order, byte for byte the inputs' records; its manifest is one generation (shadercache_check); from is
     untouched (the CONTROL: the arm whose count is above zero)
  2  CORRUPT: a byte of from's stored layer flipped (its manifest as it was) -> REFUSED (exit 1) naming from and the file
  3  FOREIGN IDENTITY: from's microcode layer at another key -> REFUSED naming the key
  4  NO CACHE: from without a manifest -> REFUSED
  5  NOT WHOLE: a layer whose count claims a blob it does not hold (its manifest consistent) -> REFUSED
  6  IN USE: into's writer lock held by another process -> REFUSED
  and after every refusal INTO is byte-identical, nothing added (a lock file aside: the engine's own).
usage: merge_refusals.py <jahlab binary> <irisgl/tests/support/shadercache_check.py> <irisgl/tests/support/shadercache_read.py>"""
import fcntl
import importlib.util
import os
import shutil
import struct
import subprocess
import sys
import tempfile

lab, check_py, read_py = sys.argv[1], sys.argv[2], sys.argv[3]
def load(name, path):
    s = importlib.util.spec_from_file_location(name, path)
    m = importlib.util.module_from_spec(s)
    s.loader.exec_module(m)
    return m


ck = load("shadercache_check", check_py)
sr = load("shadercache_read", read_py)
fails = []
KEY = "0123456789abcdef0123456789abcdef"


def law(ok, text):
    print(("  ok   " if ok else "  FAIL ") + text, flush=True)
    if not ok:
        fails.append(text)


def record(h0, h1, blob):
    return struct.pack("<QQI", h0, h1, len(blob)) + blob


def cache(d, records, key=KEY, count=None, saved=1):
    """A toy cache: microcode.cache of `records` (its count `count`, default theirs) and its manifest."""
    os.makedirs(d, exist_ok=True)
    raw = struct.pack("<I", len(records) if count is None else count) + b"".join(records)
    data = sr.pack("microcode.cache", raw)
    with open(os.path.join(d, "microcode.cache"), "wb") as f:
        f.write(data)
    with open(os.path.join(d, "cache-manifest.txt"), "w") as f:
        f.write("jahshaka-shader-cache 3\nsaved %d\nshaders 3\nfile microcode.cache %d %s %s %d\n"
                % (saved, len(data), ck.murmur_py(data), key, len(raw)))


def snapshot(d):
    out = {}
    for n in sorted(os.listdir(d)):
        if n != "cache.lock":
            with open(os.path.join(d, n), "rb") as f:
                out[n] = f.read()
    return out


def merge(into, frm):
    env = {k: v for k, v in os.environ.items() if k not in ("DISPLAY", "WAYLAND_DISPLAY")}
    return subprocess.run([lab, "--merge-shader-cache", into, frm], capture_output=True, text=True, timeout=25, env=env)


r1, r2, r3 = record(1, 1, b"spirv-one"), record(2, 0, b"spirv-two"), record(3, 7, b"spirv-three")
t = tempfile.mkdtemp(prefix="merge_refusals.")
try:
    into, frm = os.path.join(t, "into"), os.path.join(t, "from")
    cache(into, [r1, r2])
    cache(frm, [r2, r3], saved=2)
    before_from = snapshot(frm)
    r = merge(into, frm)
    try:
        data = sr.read_layer(os.path.join(into, "microcode.cache"))
    except (OSError, ValueError) as e:   # (the law below reads it as no layer and says so)
        data = str(e).encode()
    law(r.returncode == 0 and "microcode 3 (+1)" in r.stdout, "1  the union: exit 0, microcode 3 (+1) (%d %s%s)"
        % (r.returncode, r.stdout.strip(), r.stderr.strip()))
    law(data == struct.pack("<I", 3) + r1 + r2 + r3, "1  into holds h1 h2 h3 once each, in the hash's order, the records' "
        "bytes (%d bytes)" % len(data))
    law(ck.check(into)[0] == 0 and snapshot(frm) == before_from,
        "1  into's manifest is one generation (%s); from untouched" % ck.check(into)[1])

    # every refusal below starts from this into and must leave it byte-identical
    cache(into, [r1, r2])
    pristine = snapshot(into)

    def refused(n, frm_dir, want, text, held=False):
        fd = None
        if held:
            fd = os.open(os.path.join(into, "cache.lock"), os.O_RDWR | os.O_CREAT, 0o644)
            fcntl.lockf(fd, fcntl.LOCK_EX | fcntl.LOCK_NB)
        try:
            r = merge(into, frm_dir)
        finally:
            if fd is not None:
                os.close(fd)
        law(r.returncode == 1 and "REFUSED" in r.stderr and all(w in r.stderr for w in want) and snapshot(into) == pristine,
            "%d  %s: REFUSED (exit %d), into byte-identical (%s)" % (n, text, r.returncode, r.stderr.strip()[-200:]))

    bad = os.path.join(t, "corrupt")
    cache(bad, [r2, r3])
    b = bytearray(open(os.path.join(bad, "microcode.cache"), "rb").read())   # (the stored frame)
    b[-1] ^= 1
    open(os.path.join(bad, "microcode.cache"), "wb").write(bytes(b))
    refused(2, bad, ["CORRUPT", bad, "microcode.cache"], "a byte of from's layer flipped")
    foreign = os.path.join(t, "foreign")
    cache(foreign, [r3], key="f" * 32)
    refused(3, foreign, ["FOREIGN IDENTITY", "ffffffffffffffff"], "from's layer at another key")
    empty = os.path.join(t, "empty")
    os.makedirs(empty)
    refused(4, empty, ["CORRUPT", "cache-manifest.txt"], "from holds no manifest")
    short = os.path.join(t, "short")
    cache(short, [r3], count=2)
    refused(5, short, ["CORRUPT", "is no microcode layer"], "a count over its blobs")
    refused(6, frm, ["IN USE"], "into's writer lock held", held=True)
finally:
    shutil.rmtree(t, ignore_errors=True)
print("shadercache.merge_refusals: %s" % ("FAILED (%d)" % len(fails) if fails else "PASSED"), flush=True)
sys.exit(1 if fails else 0)
