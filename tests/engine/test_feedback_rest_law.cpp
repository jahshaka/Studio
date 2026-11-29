// engine.feedback_rest_law — THE REST LAW OF THE VOXEL STORE as pure functions (MATERIAL-SWAP-1 stage 0;
// irisgl/engine/src/FeedbackRestLaw.h). No device, no Ogre.
// LAWS: (1) the header's constants are the shaders' own: each expression the stop, the resume and the write hold run is
// read from the shader source BY ITS EXPRESSION (never by line) as the header's constants spell it - red if one differs;
// (2) the band's values: B = 2 q + h / (1 - r) at the box's coupled lobe a' 0.902 (the row's own printed a': 7.084 q)
// and at the spec's worked a' 0.654 (2.408 q); (3) the hold is capped at 0.8 q; (4) B rises with r.
// usage: test_feedback_rest_law <PhotonBrickFeedback_cs.glsl> <LightVctBounceInject_piece_cs.any>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include "FeedbackRestLaw.h"

namespace rl = jahshaka::engine::detail::restlaw;
static int gFail = 0;
static void check(bool ok, const char *what) { std::printf("%s: %s\n", ok ? "ok" : "FAIL", what); if (!ok) ++gFail; }

static std::string slurp(const char *path)
{
    std::ifstream f(path);
    std::stringstream s;
    s << f.rdbuf();
    return s.str();
}
static std::string fmt(const char *f, double v)
{
    char b[160];
    std::snprintf(b, sizeof b, f, v);
    return b;
}

int main(int argc, char **argv)
{
    if (argc < 3) { std::printf("usage: test_feedback_rest_law <feedback glsl> <bounce inject piece>\n"); return 2; }
    const std::string fb = slurp(argv[1]), inj = slurp(argv[2]);
    check(!fb.empty() && !inj.empty(), "both shader sources read");
    // (1) THE SHADERS' EXPRESSIONS, spelled from the header's constants
    struct Expr { const std::string *src; std::string text; const char *what; };
    const Expr exprs[] = {
        { &fb, fmt("%.1f * d * r < 1.0 - r", rl::kStopScale), "the stop (POST)" },
        { &fb, "if( accum >= 1.0 - r )", "the resume" },
        { &inj, fmt("%.1f / ( 1.0 - jahRho )", rl::kOrbitHalf), "the hold's orbit term" },
        { &inj, fmt("min( float3( jahOrbitSteps ), %.1f * code / step )", rl::kHoldCapCodes), "the hold's code cap" },
        { &inj, fmt("const float3 code = %.2f * max(", rl::kCodeOfValue), "a code: 1 % of the value" },
        { &inj, fmt("jahFloor ) ) ) - %.1f );", -double(rl::kStepLog2)), "a store step: 2^(floor(log2 v) - 10)" },
    };
    for (const Expr &x : exprs) {
        const bool found = x.src->find(x.text) != std::string::npos;
        check(found, (std::string(x.what) + " reads \"" + x.text + "\" in the shader").c_str());
    }
    // NEGATIVE CONTROL: the source check can fail - a stop spelled from a moved constant is not in the shader
    check(fb.find(fmt("%.1f * d * r < 1.0 - r", rl::kStopScale + 1.0)) == std::string::npos,
          "negative control: a stop of 101 d r is not found (the check reads the expression, not its shape)");
    // (2) THE BAND's VALUES (the derivation in FeedbackRestLaw.h; by hand: h = 0.5 / 0.098 steps x 0.0977 q = 0.498 q,
    // h / (1 - r) = 5.084 q, B = 7.084 q; at 0.654: 1.445 steps = 0.141 q, / 0.346 = 0.408 q, B = 2.408 q)
    const double bBox = rl::bandCodes(0.902), bOld = rl::bandCodes(0.654);
    std::printf("the band: a' 0.902 (the box): hold %.3f steps = %.4f q, B = %.3f q, two histories 2B = %.3f q\n",
                rl::holdSteps(0.902), rl::holdCodes(0.902), bBox, 2.0 * bBox);
    std::printf("the band: a' 0.98038 (the pair's outer): hold %.3f steps, capped %.4f q, B = %.3f q, 2B = %.3f q\n",
                rl::holdSteps(0.98038), rl::holdCodes(0.98038), rl::bandCodes(0.98038), 2.0 * rl::bandCodes(0.98038));
    check(std::fabs(bBox - 7.084) < 0.002, "B at the box's a' 0.902 = 7.084 q");
    check(std::fabs(bOld - 2.408) < 0.002, "B at the spec's worked a' 0.654 = 2.408 q");
    // (3) THE CAP: past r = 1 - 0.5 x 0.0977 / 0.8 = 0.939 the hold is 0.8 q
    check(rl::holdCodes(0.95) == rl::kHoldCapCodes && rl::holdCodes(0.999) == rl::kHoldCapCodes,
          "the hold is capped at 0.8 q (r 0.95, 0.999)");
    check(rl::holdCodes(0.0) == rl::kStepCodes, "the hold is one step at least (r 0)");
    // (4) MONOTONE in r over [0, 0.999]
    bool mono = true;
    for (int i = 1; i <= 999; ++i) mono = mono && rl::bandCodes(i / 1000.0) >= rl::bandCodes((i - 1) / 1000.0);
    check(mono, "B rises with r over [0, 0.999]");
    std::printf("%s\n", gFail ? "engine.feedback_rest_law: FAILED" : "engine.feedback_rest_law: PASSED");
    return gFail ? 1 : 0;
}
