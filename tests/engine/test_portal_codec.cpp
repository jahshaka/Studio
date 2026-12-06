// engine.portal_codec (REFLECT-ESTIMATOR-1 stage 0a) - THE SIDE-SHARE WORD's FACING ROUND-TRIPS: each of the six halves the
// voxel sides' gather writes (rq_voxel_sides.comp) decodes to its own facing (irisgl/engine/src/PortalCodec.h, the one
// decode scanPortals reads). No device, no Ogre.
// LAWS: (1) the writer and the halves' convention are the codec's: the writer's shift and mask, the half's axis and side
// (q % 3, q / 3) and the side's sign (h 0 = +a) are read from the shader texts BY EXPRESSION, spelled from the codec's
// constants - red if one differs; (2) the six halves round-trip writer -> word -> codec -> (axis, sign) = (q % 3, +1 for
// q / 3 == 0 else -1), every one distinct (the CONTROL: six facings, never one), the word's other bits (the shares, the
// written bit) left whole.
// RED ONCE (spikes/reflect-estimator-1/red-once/engine.portal_codec.txt): the decode before 0a (bits 18-31 read as an
// octahedral normal, its dominant axis) gives one facing for all six.
// usage: test_portal_codec <rq_voxel_sides.comp> <jah_voxel_halves.glsl>
#include <cstdio>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include "PortalCodec.h"

namespace pc = jahshaka::engine::detail::portalcodec;
static int gFail = 0;
static void check(bool ok, const std::string &what)
{
    std::printf("%s: %s\n", ok ? "ok" : "FAIL", what.c_str());
    if (!ok) ++gFail;
}
static std::string slurp(const char *path)
{
    std::ifstream f(path);
    std::stringstream s;
    s << f.rdbuf();
    return s.str();
}

int main(int argc, char **argv)
{
    if (argc < 3) { std::printf("usage: test_portal_codec <rq_voxel_sides.comp> <jah_voxel_halves.glsl>\n"); return 2; }
    const std::string sides = slurp(argv[1]), halves = slurp(argv[2]);
    check(!sides.empty() && !halves.empty(), "both shader sources read");
    // (1) THE WRITER's EXPRESSIONS, spelled from the codec's constants
    char writer[96], moved[96];
    std::snprintf(writer, sizeof writer, "( ( arg & %uu ) << %uu )", unsigned(pc::kHalfMask), unsigned(pc::kHalfShift));
    std::snprintf(moved, sizeof moved, "( ( arg & %uu ) << %uu )", unsigned(pc::kHalfMask), unsigned(pc::kHalfShift + 1u));
    check(sides.find(writer) != std::string::npos, std::string("the writer packs the half: \"") + writer + "\"");
    check(sides.find("( 1u << 16u )") != std::string::npos, "the writer's written bit: \"( 1u << 16u )\"");
    check(sides.find("const int a = q % 3, h = q / 3;") != std::string::npos,
          "the halves' convention in the writer: \"const int a = q % 3, h = q / 3;\"");
    check(halves.find("( h == 0 ? 1.0 : -1.0 )") != std::string::npos,
          "the side's sign (jahHalfNormalDecode): \"( h == 0 ? 1.0 : -1.0 )\" - h 0 looks +a");
    check(sides.find(moved) == std::string::npos,
          "negative control: a writer at shift 18 is not found (the check reads the expression, not its shape)");
    check(((pc::kHalfMask << pc::kHalfShift) & 0x1FFFFu) == 0u, "the half's bits clear the shares and the written bit");
    // (2) THE SIX HALVES ROUND-TRIP
    std::set<std::pair<int, int>> facings;
    for (uint32_t q = 0u; q < 6u; ++q) {
        const uint32_t low = 200u | (90u << 8u) | (1u << 16u);   // a rim's shares, written
        const uint32_t word = low | ((q & pc::kHalfMask) << pc::kHalfShift);
        const pc::Facing f = pc::facingOf(word);
        const int axis = int(q % 3u), sign = q / 3u == 0u ? 1 : -1;
        facings.insert({ f.axis, f.sign });
        char what[160];
        std::snprintf(what, sizeof what, "half %u: axis %d sign %+d (the halves' %d %+d); the low bits whole", unsigned(q),
                      f.axis, f.sign, axis, sign);
        check(f.axis == axis && f.sign == sign && (word & 0x1FFFFu) == low && pc::halfOf(word) == q, what);
    }
    char six[96];
    std::snprintf(six, sizeof six, "CONTROL: six distinct facings (%zu)", facings.size());
    check(facings.size() == 6u, six);
    std::printf("engine.portal_codec: %s\n", gFail ? "FAILED" : "PASSED");
    return gFail ? 1 : 0;
}
