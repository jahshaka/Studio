"""The shader cache's STORED layers, read and written as the engine does (SHADER-SYSTEM-1 7.10; irisgl
engine/src/OgreShaderCache.cpp, storedCompressed / packLayer / readVerifiedAt).

ONE RULE BY LAYER: hlms.<N>.bin, microcode.cache and compute.bin are stored as ONE zstd frame each (level 3, the frame's
XXH64 content checksum on); pipeline.cache (the driver's blob) and every other file are stored raw. The manifest's
length and hash are of the STORED bytes (shadercache_check.py reads those, no decompress), its sixth column the raw
size. The python rows' one reader of a layer's CONTENTS (the C++ rows': tests/support/shadercache_layer.h).
Python's own zstd (compression.zstd, 3.14+)."""
import os
from compression import zstd

LEVEL = 3


def compressed(name):
    """True when the engine stores the file `name` (a base name) as a zstd frame."""
    return name in ("microcode.cache", "compute.bin") or (name.startswith("hlms.") and name.endswith(".bin"))


def unpack(name, stored):
    """The raw bytes of a layer from its stored bytes; ValueError naming the file when its frame does not decode whole."""
    if not compressed(name):
        return stored
    try:
        return zstd.decompress(stored)
    except zstd.ZstdError as e:
        raise ValueError("%s: its zstd frame does not decode (%s)" % (name, e)) from None


def pack(name, raw):
    """The stored bytes of a layer from its raw bytes (what the engine writes)."""
    if not compressed(name):
        return raw
    return zstd.compress(raw, options={zstd.CompressionParameter.compression_level: LEVEL,
                                       zstd.CompressionParameter.checksum_flag: 1})


def read_layer(path):
    """The raw bytes of the layer stored at `path`; ValueError when it does not decode."""
    with open(path, "rb") as f:
        return unpack(os.path.basename(path), f.read())
