// engine.feedback_budget_law — THE FEEDBACK'S BUDGET LAW as pure functions (MATERIAL-SWAP-1 stage 3;
// irisgl/engine/src/FeedbackBudgetLaw.h). No device, no Ogre.
// LAWS, over every chain of 1-8 cascades of 64^3-256^3 voxels (512-32768 bricks) and every share 1-127 frames:
// (1) the count passes the chain in `share` frames (count x share >= chain bricks); (2) the floors fit the count (their
// sum <= count) and the pool is the rest (floors + pool = count); (3) THE AGE BOUND: a cascade's floor alone passes its
// every active brick in its age bound (bound x floor >= active) and the bound is at most 2 x share - the floor rounded UP
// is what holds it (b / floor <= 2 share); (4) the age's bins (to 63) and its word (8 bits, saturating at 255) hold the
// largest bound at the tiers' share (2 x GiQualityFacts::lightWorkFrames <= 63); (5) the shader's floor and pool take the
// oldest first: its key is the age, read by its expression (PhotonBrickFeedback_cs.glsl fbAgeBin) - red if it differs; a
// negative control first.
// usage: test_feedback_budget_law <PhotonBrickFeedback_cs.glsl> <GiParams.h>
#include <cstdio>
#include <fstream>
#include <regex>
#include <sstream>
#include <string>
#include "FeedbackBudgetLaw.h"

namespace bl = jahshaka::engine::detail::budgetlaw;
static int gFail = 0;
static void check(bool ok, const char *what) { std::printf("%s: %s\n", ok ? "ok" : "FAIL", what); if (!ok) ++gFail; }

static std::string slurp(const char *path)
{
    std::ifstream f(path);
    std::stringstream s;
    s << f.rdbuf();
    return s.str();
}

int main(int argc, char **argv)
{
    if (argc < 3) { std::printf("usage: test_feedback_budget_law <feedback glsl> <GiParams.h>\n"); return 2; }
    const std::string fb = slurp(argv[1]);
    check(!fb.empty(), "the shader source read");
    // (5) THE SHADER's KEY: the floor and the pool take the OLDEST first (fbAgeBin, the age word's bits 13-20 to 63).
    // NEGATIVE CONTROL first: a key spelled otherwise is not found
    const std::string key = "return min( ( fbState[FB_W * idx] & FB_AGE ) >> 13u, 63u );";
    check(fb.find("return min( ( fbState[FB_W * idx] & FB_AGE ) >> 12u, 63u );") == std::string::npos,
          "negative control: a key read from the wrong bits is not found (the check reads the expression)");
    check(fb.find(key) != std::string::npos, ("the bin is the age: \"" + key + "\"").c_str());
    check(fb.find("#define FB_AGE 0x1FE000u") != std::string::npos, "the age is word 0's bits 13-20 (FB_AGE 0x1FE000u)");
    check(fb.find("atomicAdd( fbSScan[fbAgeBin( idx )], 1u );") != std::string::npos &&
              fb.find("atomicAdd( fbSScan2[age], 1u );") != std::string::npos,
          "the floor's histogram and the pool's (HIST) both count the age");
    // (1)-(3) THE SWEEP
    const unsigned dims[] = { 8u, 16u, 24u, 32u };   // bricks per axis: 64^3 .. 256^3 voxels
    unsigned long long cases = 0, worstBound = 0;
    unsigned worstShare = 0;
    bool passes = true, fits = true, ages = true, within = true;
    for (unsigned share = 1u; share <= 127u; ++share)
        for (unsigned n = 1u; n <= 8u; ++n)
            for (unsigned mix = 0u; mix < 4u; ++mix) {
                unsigned long long bricks[8], chain = 0ull;
                for (unsigned i = 0; i < n; ++i) {
                    const unsigned long long d = dims[(i + mix) % 4u];
                    bricks[i] = d * d * d;
                    chain += bricks[i];
                }
                const std::uint32_t count = bl::countOf(chain, share);
                passes = passes && (unsigned long long)count * share >= chain;
                unsigned long long floors = 0ull;
                for (unsigned i = 0; i < n; ++i) {
                    const std::uint32_t f = bl::floorOf(count, bricks[i], chain);
                    floors += f;
                    for (unsigned long long active : { 1ull, bricks[i] / 3u + 1u, bricks[i] }) {
                        const std::uint32_t a = bl::ageBound(std::uint32_t(active), f);
                        ages = ages && (unsigned long long)a * f >= active;
                        within = within && a <= 2u * share;
                        if (a > worstBound) { worstBound = a; worstShare = share; }
                    }
                }
                fits = fits && floors <= count && floors + bl::poolOf(count, floors) == count;
                ++cases;
            }
    std::printf("the sweep: %llu chains; the largest age bound %llu frames (at share %u: 2 x share = %u)\n", cases, worstBound,
                worstShare, 2u * worstShare);
    check(passes, "(1) the count passes the chain in share frames");
    check(fits, "(2) the floors fit the count; floors + pool = count");
    check(ages, "(3) a floor passes its every active brick in its age bound");
    check(within, "(3) every age bound <= 2 x share");
    // the base's floor, rounded DOWN, broke (3) at the tiers' share: one 512-brick cascade, share 18
    {
        const std::uint32_t count = bl::countOf(512u, 18u);
        const std::uint32_t down = std::uint32_t((unsigned long long)count * 512u / 1024u);
        std::printf("one 512-brick cascade at share 18: count %u, floor %u (rounded down %u), bound %u (rounded down %u)\n",
                    count, bl::floorOf(count, 512u, 512u), down, bl::ageBound(512u, bl::floorOf(count, 512u, 512u)),
                    bl::ageBound(512u, down));
        check(bl::ageBound(512u, down) > 36u, "control: the rounded-down floor's bound is past 2 x 18 (the law can fail)");
    }
    // (4) THE AGE WORD, at GiQualityFacts' lightWorkFrames read from its header's text (no engine header compiled in)
    unsigned lwf = 0u;
    {
        std::smatch m;
        const std::string gp = slurp(argv[2]);
        if (std::regex_search(gp, m, std::regex("unsigned lightWorkFrames = ([0-9]+)u;"))) lwf = unsigned(std::stoul(m[1]));
    }
    check(lwf > 0u, "GiQualityFacts' lightWorkFrames read from GiParams.h");
    std::printf("lightWorkFrames %u: the largest bound 2 x %u = %u, the bins order to %u, the age word saturates at %u\n", lwf,
                lwf, 2u * lwf, bl::kAgeBinMax, bl::kAgeMax);
    check(2u * lwf <= bl::kAgeBinMax && bl::kAgeBinMax <= bl::kAgeMax,
          "(4) the age's bins (63) and its word (255) hold the bound at the tiers' share");
    check(bl::ageBound(5u, 0u) == 0xFFFFFFFFu, "the Jacobi door (no floor) ages nothing");
    std::printf("%s\n", gFail ? "engine.feedback_budget_law: FAILED" : "engine.feedback_budget_law: PASSED");
    return gFail ? 1 : 0;
}
