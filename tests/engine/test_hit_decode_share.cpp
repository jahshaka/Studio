// engine.hit_decode_share (FLAT-MIRROR-1 stage 5; carried by MIRROR-M2) — A HIT WHOSE FOOTPRINT IS UNDER THE CARD's TEXEL IS
// SHADED AT THE HIT AT A WEIGHT CONTINUOUS IN THE FOOTPRINT (never a threshold, never a coin): the shipped jah_decode_share.glsl
// (the weight jah_rq_hit_radiance.glsl jahHitStoreRead takes on a reflection's ray) compiled as C++ (tests/support/glsl_as_cpp.h),
// against its derivation (jah_decode_share.glsl: the store resolves the pixel at T <= F; one octave finer the decode answers;
// between, the two levels' blend - the fractional level log2( T / F )):
//   (1) the ends: share 1 at and under F / T = 1/2 (one octave finer), 0 at and over F / T = 1 (the texel no wider than the
//       footprint), at the two ends and at 0.25 / 4;
//   (2) THE SHARE IS CONTINUOUS (the owner's no-pop): over F / T in [0, 2] at 1/4096 steps it moves between neighbours at
//       most its steepest slope x the step x 1.0001 - the slope of log2( T / F ) in F / T is 1 / ( r ln 2 ), at most
//       2 / ln 2 = 2.885 on the ramp (r >= 1/2) - where a threshold moves 1; the CONTROL: it takes at least 1,000 distinct
//       values inside the ramp (a step takes two);
//   (3) the blend is the fractional LEVEL: at F / T = 2^-0.25, 2^-0.5, 2^-0.75 it reads 0.25, 0.5, 0.75 within 1e-6, and
//       it falls monotonically;
//   (4) no store (texel 0), a footprint of 0 or below and a NaN footprint or texel: share 0.
// RED ONCE (spikes/flat-mirror-1/red-once/engine.hit_decode_share.txt): the share a threshold (F < T: 1, else 0).
// CPU only.
#include <cmath>
#include <cstdio>
#include <limits>
#include <set>

#include "glsl_as_cpp.h"

namespace jahglsl {
#include "jah_decode_share_text.h"
}   // namespace jahglsl

using namespace jahglsl;

namespace {

int gFail = 0;

void check(bool ok, const char *what)
{
    std::printf("  %s: %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++gFail;
}

}   // namespace

int main()
{
    char line[256];
    const float T = 0.015625f;   // a card texel: 64 texels a metre
    // (1) the ends
    for (const float r : { 0.01f, 0.25f, 0.5f }) {
        const float p = jahHitDecodeShare(r * T, T);
        std::snprintf(line, sizeof line, "(1) F / T %.2f: share %.6f == 1", r, p);
        check(p == 1.0f, line);
    }
    for (const float r : { 1.0f, 2.0f, 4.0f }) {
        const float p = jahHitDecodeShare(r * T, T);
        std::snprintf(line, sizeof line, "(1) F / T %.2f: share %.6f == 0", r, p);
        check(p == 0.0f, line);
    }
    // (2) continuity, and (3) monotone
    const int steps = 8192;
    float worst = 0.0f, prev = jahHitDecodeShare(1e-6f * T, T);
    bool monotone = true;
    std::set<float> inside;
    for (int i = 1; i <= steps; ++i) {
        const float r = 2.0f * float(i) / float(steps);
        const float p = jahHitDecodeShare(r * T, T);
        worst = std::fmax(worst, std::fabs(p - prev));
        if (p > prev) monotone = false;
        if (r > 0.5f && r < 1.0f) inside.insert(p);
        prev = p;
    }
    const float bound = (2.0f / std::log(2.0f)) * (2.0f / float(steps)) * 1.0001f;
    std::snprintf(line, sizeof line, "(2) the largest move between neighbours %.6f <= %.6f (2 / ln 2 x the step; a threshold "
                  "moves 1)", worst, bound);
    check(worst <= bound, line);
    std::snprintf(line, sizeof line, "(2) CONTROL: %zu distinct shares inside the ramp >= 1000 (a step takes 2)", inside.size());
    check(inside.size() >= 1000u, line);
    for (const float q : { 0.25f, 0.5f, 0.75f }) {
        const float p = jahHitDecodeShare(std::exp2(-q) * T, T);
        std::snprintf(line, sizeof line, "(3) F / T 2^-%.2f: share %.6f == %.2f within 1e-6 (the fractional level)", q, p, q);
        check(std::fabs(p - q) <= 1e-6f, line);
    }
    std::snprintf(line, sizeof line, "(3) falling over [0, 2]: %s", monotone ? "yes" : "no");
    check(monotone, line);
    // (4) no share
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const float p0 = jahHitDecodeShare(0.1f * T, 0.0f), p1 = jahHitDecodeShare(-T, T), p2 = jahHitDecodeShare(0.0f, T),
                p3 = jahHitDecodeShare(nan, T), p4 = jahHitDecodeShare(0.1f * T, nan);
    std::snprintf(line, sizeof line, "(4) texel 0 %.1f, footprint < 0 %.1f, footprint 0 %.1f, NaN footprint %.1f, NaN texel %.1f: "
                  "all 0", p0, p1, p2, p3, p4);
    check(p0 == 0.0f && p1 == 0.0f && p2 == 0.0f && p3 == 0.0f && p4 == 0.0f, line);
    if (gFail)
        std::printf("engine.hit_decode_share: FAILED (%d)\n", gFail);
    else
        std::printf("engine.hit_decode_share: PASSED\n");
    std::fflush(stdout);
    return gFail ? 1 : 0;
}
