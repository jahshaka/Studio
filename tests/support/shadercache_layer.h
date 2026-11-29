// The shader cache's STORED layer, read back to its raw bytes (SHADER-SYSTEM-1 7.10; irisgl engine/src/OgreShaderCache.cpp,
// storedCompressed / readVerifiedAt). ONE RULE BY LAYER: hlms.<N>.bin, microcode.cache and compute.bin are stored as ONE
// zstd frame each; pipeline.cache and every other file raw. The C++ rows' one reader of a layer's CONTENTS (the python
// rows': tests/support/shadercache_read.py). A row that includes it links libzstd_static.
#pragma once

#include <zstd.h>

#include <fstream>
#include <iterator>
#include <string>

namespace shadercachetest {

/// True when the engine stores the file `name` (a base name) as a zstd frame.
inline bool storedCompressed(const std::string &name) {
    return name == "microcode.cache" || name == "compute.bin" ||
           (name.compare(0, 5, "hlms.") == 0 && name.size() > 4 && name.compare(name.size() - 4, 4, ".bin") == 0);
}

/// The raw bytes of the layer stored at `path` ("" when the file is missing or its frame does not decode whole).
inline std::string readLayer(const std::string &path) {
    std::ifstream f(path, std::ios::binary);
    const std::string stored((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    const std::string name = path.substr(path.find_last_of('/') + 1);
    if (!storedCompressed(name)) return stored;
    const unsigned long long size = ZSTD_getFrameContentSize(stored.data(), stored.size());
    if (size == ZSTD_CONTENTSIZE_ERROR || size == ZSTD_CONTENTSIZE_UNKNOWN) return std::string();
    std::string raw(size, '\0');
    const size_t n = ZSTD_decompress(raw.data(), raw.size(), stored.data(), stored.size());
    return ZSTD_isError(n) || n != size ? std::string() : raw;
}

}  // namespace shadercachetest
