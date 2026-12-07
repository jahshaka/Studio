#!/usr/bin/env python3
# THE SHADER CACHE's ENTRIES AND ONE WARM-UP's OWN SET (NONDET-1 stage 4, the lead's ruling 2026-11-29) - the one reader of an
# Ogre microcode.cache of JRL0 frames, and of the list of the modules ONE boot used.
#
# WHY A LIST: the box's shared cache is a UNION (scripts/warm-app-cache.sh "NO TOP-UP": a boot never drops a layer; dead
# permutations leave only by the engine's size cap) and its directory is keyed by the cache code and the GPU, not by the media:
# every tree on the box at that cache id grows the same files, so it holds the old forms of a rewritten shader and other trees'
# modules beside this build's. A row that reads it whole (a validation, a census) proves something about a set no build made.
# THE LIST is the microcode keys the warm-up's -off boot ITSELF used: that boot's entry-uses.bin (irisgl engine/src/EntryUses.h,
# OgreShaderCache.cpp writeUseTable: "JAHUSES2", the launch that wrote it, the count, per entry the layer byte, h0, h1 and the
# launch it was last used in, a 128-bit checksum), the microcode layer's entries (layer 1) stamped with the table's own launch.
# fresh_home.sh --used writes it from the boot's home before the promotion; warm-app-cache.sh keeps it beside the -off stamp
# (<stamp>.used) and in the memo; a stamp without it is cold. LIMIT (named): a sidecar the boot found damaged is rebuilt with
# every entry at its launch, so that list is the whole union (too many modules, never too few).
#
#   shadercache_entries.py used <cache dir> <out>   the boot's own microcode keys, one hex key a line, sorted; exit 1 (nothing
#                                                   written) when the dir holds no readable entry-uses.bin or it names none
# As a module: read_cache, stage_of, warm_modules (the readers' one set: the two caches' listed entries and the ray built-ins).
import os, struct, sys

HERE = os.path.dirname(os.path.abspath(__file__))
JRL0 = 0x304C524A
USES_MAGIC = b"JAHUSES2"
LAYER_MICROCODE = 1


def read_cache(path):
    """[(hash hex, spirv bytes)] of an Ogre microcode.cache of JRL0 frames as stored (SHADER-SYSTEM-1 7.10: one zstd frame,
    decoded by shadercache_read.read_layer, the python rows' one reader of a layer's contents; then uint32 count; per entry
    the 16-byte hash, a uint32 length, the blob: OgreVulkanProgram.cpp's frame - 'JRL0', the per-binding-type array-range
    keys, the SPIR-V); raises ValueError naming the first thing the parser cannot read (a stored frame that does not decode
    whole, a short file, a frame with no JRL0 magic, a SPIR-V size past its blob, trailing bytes)."""
    if HERE not in sys.path:
        sys.path.insert(0, HERE)  # (the CLI runs under python3 -I: no script directory on the path)
    import shadercache_read
    data = shadercache_read.read_layer(path)
    if len(data) < 4:
        raise ValueError("%s: %d bytes, no entry count" % (path, len(data)))
    n = struct.unpack_from("<I", data, 0)[0]
    off, out = 4, []
    for i in range(n):
        if off + 20 > len(data):
            raise ValueError("%s: entry %d of %d starts past the end (%d of %d bytes)" % (path, i, n, off, len(data)))
        h = data[off:off + 16].hex()
        ln = struct.unpack_from("<I", data, off + 16)[0]
        off += 20
        blob = data[off:off + ln]
        if len(blob) != ln:
            raise ValueError("%s: entry %d (%s) declares %d bytes, %d left" % (path, i, h[:16], ln, len(blob)))
        off += ln
        if len(blob) < 8 or struct.unpack_from("<I", blob, 0)[0] != JRL0:
            raise ValueError("%s: entry %d (%s) is not a JRL0 frame" % (path, i, h[:16]))
        o, nt = 8, struct.unpack_from("<I", blob, 4)[0]
        for _ in range(nt):
            c = struct.unpack_from("<I", blob, o)[0]
            o += 4 + 4 * c
        sz = struct.unpack_from("<I", blob, o)[0]
        o += 4
        if o + sz != len(blob):
            raise ValueError("%s: entry %d (%s): its SPIR-V (%d bytes at %d) does not end its frame (%d)" % (
                path, i, h[:16], sz, o, len(blob)))
        out.append((h, blob[o:o + sz]))
    if off != len(data):
        raise ValueError("%s: %d trailing bytes after %d entries" % (path, len(data) - off, n))
    return out


def launch_keys(uses_path):
    """The microcode keys (the cache file's 16-byte hash, hex: HashResult's two uint64, little-endian) the table's own launch
    stamped; None when the file is not a whole table of this format (its checksum is the engine's to judge: the sizes here)."""
    try:
        data = open(uses_path, "rb").read()
    except OSError:
        return None
    head, entry, tail = 8 + 4 + 8, 1 + 8 + 8 + 4, 16
    if len(data) < head + tail or data[:8] != USES_MAGIC:
        return None
    launch, count = struct.unpack_from("<IQ", data, 8)
    if head + count * entry + tail != len(data):
        return None
    keys = set()
    for i in range(count):
        layer, h0, h1, stamp = struct.unpack_from("<BQQI", data, head + i * entry)
        if layer == LAYER_MICROCODE and stamp == launch:
            keys.add(struct.pack("<QQ", h0, h1).hex())
    return keys


def read_list(path):
    """The keys of a list `used` wrote; None when there is none."""
    try:
        return {ln.strip() for ln in open(path) if ln.strip()}
    except OSError:
        return None


MODELS = {0: "vert", 1: "tesc", 2: "tese", 3: "geom", 4: "frag", 5: "comp", 5267: "task", 5268: "mesh"}


def stage_of(spv):
    """The first OpEntryPoint's execution model, else '?'."""
    if len(spv) < 20 or struct.unpack_from("<I", spv, 0)[0] != 0x07230203:
        return "?"
    o = 20
    while o + 4 <= len(spv):
        w = struct.unpack_from("<I", spv, o)[0]
        wc, op = w >> 16, w & 0xFFFF
        if wc == 0:
            return "?"
        if op == 15:
            return MODELS.get(struct.unpack_from("<I", spv, o + 4)[0], "?")
        o += 4 * wc
    return "?"


# (kind, the tree's own dir under <build>/tests, the -off boot that fills it)
CACHES = (("app", ".shadercache", "app-off"), ("engine", ".shadercache-engine", "engine-off"))


def ray_headers(src, build):
    """[path] of the ray tier's built-in SPIR-V headers THIS build makes: the *_spv.h build.ninja OUTPUTS under
    engine/generated/rayquery (gate_graph.outputs) - never the directory, where a header another build left stays (ITEM 33)."""
    if os.path.join(src, "scripts") not in sys.path:
        sys.path.insert(0, os.path.join(src, "scripts"))
    import gate_graph
    try:
        out = gate_graph.outputs(build)
    except OSError:   # (no build.ninja: no build - warm_modules names it)
        return []
    return sorted(os.path.join(build, o) for o in out
                  if os.path.dirname(o) == os.path.join("engine", "generated", "rayquery") and o.endswith("_spv.h"))


def warm_modules(src, build):
    """THE MODULES THIS BUILD's WARM-UP MADE, the set a row of the SPIR-V reads (source.shaders_spirv_valid, the local-array
    census): of each of the two -off boots, THE TREE's OWN COPY of the modules its list names (<build>/tests/<own>.warm-key.used
    and .used.modules, written from the boot's own home by `shadercache_entries.py used`) - never the box's SHARED cache, which
    another tree's promotion may replace mid-call (URGENT #254: B5-TRAIN's census rows read "replaced at another key" twice a
    call) - the stamp at THIS build's key (`warm-app-cache.sh --key`), every listed key present; and THE RAY TIER's built-in
    SPIR-V (the *_spv.h build.ninja OUTPUTS under engine/generated/rayquery - the build's own graph, never the directory: a stale
    header another build left there is no module of THIS build, ITEM 33; compiled from the tree at build time, one form by
    construction).
    -> ({spirv sha256: [stage, [(source, hash)], spv]}, the built-ins' count); raises ValueError naming what is not warm, not
    listed or not readable."""
    import hashlib, re, subprocess
    warm = os.path.join(src, "scripts", "warm-app-cache.sh")
    tests = os.path.join(build, "tests")
    k = subprocess.run(["bash", warm, build, "--key"], capture_output=True, text=True)
    key = k.stdout.strip().splitlines()[-1] if k.returncode == 0 and k.stdout.strip() else None
    if not key:
        raise ValueError("warm-app-cache.sh %s --key answered rc %d (%s): build the tree" % (build, k.returncode,
                                                                                          k.stderr.strip()[:200]))
    modules = {}
    for name, own, boot in CACHES:
        stamp = os.path.join(tests, own + ".warm-key")
        try:
            at = open(stamp).readline().strip()
        except OSError:
            at = None
        if at != key:
            raise ValueError("the %s warm-up is not at this build's key %s (%s): run scripts/warm-app-cache.sh %s --only %s - "
                             "its boot writes its list and its modules" % (
                                 name, key, "no stamp" if at is None else "stamped at " + at, build, boot))
        lst = stamp + ".used"
        keys = read_list(lst)
        if not keys:
            raise ValueError("no list of the %s warm-up's own modules at %s although it is stamped at the key" % (name, lst))
        entries = [(h, spv) for h, spv in read_modules(lst + ".modules") if h in keys]
        gone = keys - {h for h, _ in entries}
        if gone:
            raise ValueError("%d of the %s warm-up's %d listed modules are not in its own copy %s.modules: delete %s and run "
                             "scripts/warm-app-cache.sh %s --only %s" % (len(gone), name, len(keys), lst, stamp, build, boot))
        for h, spv in entries:
            modules.setdefault(hashlib.sha256(spv).hexdigest(), [stage_of(spv), [], spv])[1].append((name, h[:16]))
    rq = ray_headers(src, build)
    if not rq:
        raise ValueError("no ray-tier SPIR-V under %s/engine/generated/rayquery (build the tree)" % build)
    for f in rq:
        words = [int(x, 16) for x in re.findall(r"0x[0-9a-fA-F]{8}", open(f).read())]
        spv = struct.pack("<%dI" % len(words), *words)
        modules.setdefault(hashlib.sha256(spv).hexdigest(), [stage_of(spv), [], spv])[1].append(
            ("rayquery", os.path.basename(f)[:-6]))
    return modules, len(rq)


MODS_MAGIC = b"JAHMODS1"


def write_modules(path, entries):
    """THE BOOT's OWN MODULES, KEPT BESIDE ITS LIST (URGENT #254): `entries` [(hash hex, spirv)] as "JAHMODS1", uint32 count, per
    module the 16-byte hash, a uint32 length and the SPIR-V - by temp then rename."""
    tmp = path + ".tmp"
    with open(tmp, "wb") as f:
        f.write(MODS_MAGIC + struct.pack("<I", len(entries)))
        for h, spv in entries:
            f.write(bytes.fromhex(h) + struct.pack("<I", len(spv)) + spv)
    os.replace(tmp, path)


def read_modules(path):
    """[(hash hex, spirv)] of a file write_modules wrote; raises ValueError naming what it cannot read."""
    try:
        data = open(path, "rb").read()
    except OSError as e:
        raise ValueError("no copy of the warm-up's own modules at %s (%s)" % (path, e.strerror))
    if data[:8] != MODS_MAGIC or len(data) < 12:
        raise ValueError("%s is not a JAHMODS1 file" % path)
    n, off, out = struct.unpack_from("<I", data, 8)[0], 12, []
    for i in range(n):
        if off + 20 > len(data):
            raise ValueError("%s: module %d of %d starts past the end" % (path, i, n))
        h, ln = data[off:off + 16].hex(), struct.unpack_from("<I", data, off + 16)[0]
        spv = data[off + 20:off + 20 + ln]
        if len(spv) != ln:
            raise ValueError("%s: module %d (%s) declares %d bytes, %d left" % (path, i, h[:16], ln, len(spv)))
        out.append((h, spv))
        off += 20 + ln
    if off != len(data):
        raise ValueError("%s: %d trailing bytes after %d modules" % (path, len(data) - off, n))
    return out


if __name__ == "__main__":
    if len(sys.argv) != 4 or sys.argv[1] != "used":
        sys.exit("usage: shadercache_entries.py used <cache dir> <out>")
    keys = launch_keys(os.path.join(sys.argv[2], "entry-uses.bin"))
    if not keys:
        print("shadercache_entries: no readable entry-uses.bin naming this launch's modules in %s - no list" % sys.argv[2])
        sys.exit(1)
    # THE MODULES THEMSELVES, FROM THE BOOT's OWN HOME (URGENT #254: the census rows read them from the box's SHARED cache, which
    # another tree's promotion replaced mid-call - B5-TRAIN, both calls): <out>.modules, every listed module the home's cache holds
    # (a home with no microcode cache holds none of them: an empty copy, and the census names every listed key missing)
    mc = os.path.join(sys.argv[2], "microcode.cache")
    try:
        mods = [(h, spv) for h, spv in read_cache(mc) if h in keys] if os.path.exists(mc) else []
    except (OSError, ValueError) as e:
        print("shadercache_entries: the boot's microcode cache in %s cannot be read (%s) - no list" % (sys.argv[2], e))
        sys.exit(1)
    write_modules(sys.argv[3] + ".modules", mods)
    tmp = sys.argv[3] + ".tmp"
    with open(tmp, "w") as f:
        f.write("".join(k + "\n" for k in sorted(keys)))
    os.replace(tmp, sys.argv[3])
