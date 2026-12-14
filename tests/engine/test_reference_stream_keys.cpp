// engine.reference_stream_keys (PHOTON-REBUILD S0 a4 (1); irisgl engine/src/rayquery/include/jah_ref_random.glsl) - NO
// TWO PATHS OF A 1080p TAKE SHARE A RANDOM STREAM: a counted check on the keys, on the CPU, through THE KERNEL's OWN TEXT
// (the hash file rq_reference.comp includes, compiled here as C++).
//
// A path's STREAM is the sequence of hash words its key (pixel, path index, dimension, seed) gives at dimensions 0, 1, 2,
// ...; two paths share a stream when those sequences agree - then their pixels' estimates are correlated and every
// picture-wide law (a bias over N pixels, a share of N) understates its error.
// THE COUNT: the keys of a 1080p STEREO take (2 x 1920 x 1080 = 4,147,200 pixels, camera-major as the kernel numbers
// them) at path indices 0..3 and seed 1 - n = 16,588,800 paths; each path's FINGERPRINT is its words at dimensions 0 and
// 1 (64 bits); the fingerprints are sorted and every equal neighbour counted: the pairs of DIFFERENT paths (of any two
// pixels, or two paths of one pixel) that agree.
// THE LAW: 0. Derivation: the hash is a bijection of its 128-bit key (the file's header), so two different keys agree
// on 64 bits only by chance: the expected count over n keys is n^2 / 2^65 = 7.5e-6 - one pair is a structure, never
// chance (and a shared stream agrees at EVERY dimension, not at two).
// THE CONTROL THAT READS ABOVE ZERO: the same count over S0 a3's state - the stream pcg( pcg( pcg( pixel ) ^ path ) ^
// pcg( seed + 0x9E3779B9 ) ), the number pcg( stream ^ pcg( dim ) ), kept here as the control's input only - must find
// pairs: it shares a stream wherever pcg( pA ) ^ pcg( pB ) = i ^ j for two path indices i, j < 4, about
// N^2 / 2 x 12 / 2^32 = 24,000 pairs (spikes/photon-s0a4: 24,268 counted by numpy).
// RED ONCE (spikes/photon-s0a4/red-once/engine.reference_stream_keys.txt): the hash file's body replaced by a3's state.
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace refrandom {
using uint = std::uint32_t;
#include "rayquery/include/jah_ref_random.glsl"
}   // namespace refrandom

namespace {

int gFailures = 0;

/// S0 a3's state (rq_reference.comp at irisgl a768d4c2, :102-115, :322): the control's input only.
std::uint32_t pcg(std::uint32_t v)
{
    const std::uint32_t state = v * 747796405u + 2891336453u;
    const std::uint32_t word = ((state >> ((state >> 28u) + 4u)) ^ state) * 277803737u;
    return (word >> 22u) ^ word;
}
std::uint32_t a3Hash(std::uint32_t pixel, std::uint32_t path, std::uint32_t dim, std::uint32_t seed)
{
    const std::uint32_t stream = pcg(pcg(pcg(pixel) ^ path) ^ pcg(seed + 0x9E3779B9u));
    return pcg(stream ^ pcg(dim));
}

/// The pairs of different paths whose fingerprints agree, over the 1080p stereo take's keys at path indices 0..3.
template <typename Hash>
unsigned long long sharedPairs(Hash hash)
{
    constexpr std::uint32_t kPixels = 2u * 1920u * 1080u, kPaths = 4u, kSeed = 1u;
    std::vector<std::uint64_t> fp;
    fp.reserve(size_t(kPixels) * kPaths);
    for (std::uint32_t path = 0; path < kPaths; ++path)
        for (std::uint32_t pixel = 0; pixel < kPixels; ++pixel)
            fp.push_back((std::uint64_t(hash(pixel, path, 0u, kSeed)) << 32) | hash(pixel, path, 1u, kSeed));
    std::sort(fp.begin(), fp.end());
    unsigned long long pairs = 0;
    for (size_t i = 1; i < fp.size(); ++i)
        if (fp[i] == fp[i - 1]) ++pairs;
    return pairs;
}

void check(bool ok, const char *what, unsigned long long n)
{
    std::printf("%s %s: %llu\n", ok ? "ok:  " : "FAIL:", what, n);
    std::fflush(stdout);
    if (!ok) ++gFailures;
}

}   // namespace

int main()
{
    const unsigned long long control = sharedPairs(a3Hash);
    check(control > 0u, "the control - S0 a3's state shares streams over the same keys (want above 0)", control);
    const unsigned long long shared = sharedPairs(refrandom::jahRefHash);
    std::printf("LAW reference.stream_keys.shared_pairs %llu x <= 0\n", shared);
    check(shared == 0u, "jah_ref_random.glsl - pairs of paths of a 1080p stereo take that share a stream (want 0)", shared);
    if (gFailures) std::printf("\nengine.reference_stream_keys: FAILED (%d)\n", gFailures);
    else std::printf("\nengine.reference_stream_keys: PASSED\n");
    return gFailures ? 1 : 0;
}
