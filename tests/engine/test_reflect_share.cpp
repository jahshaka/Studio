// engine.reflect_share_distinct (REFLECT-ESTIMATOR-1 stage 6 (a)) — THE STOP's SHARE COUNTS EACH DISTINCT TEXEL ONCE: the
// shipped jah_reflect_share.glsl (jahShareDistinctQ, the filter's one call) compiled as C++ (tests/support/glsl_as_cpp.h),
// against closed forms. A pixel's displayed rest mean is ( sum_i c_i M_t(i) ) / W; its variance sum_t C_t^2 SE_t^2 over the
// distinct texels t, C_t the sum of the coefficients of the taps on t - so the share's factor W / sqrt( Q ) takes
// Q = sum_t C_t^2:
//   (1) THE CLAMPED CORNER: the centre's four bilinear taps clamped onto ONE texel (0.25 each), no disk (W = 1): Q = 1 and
//       the factor is exactly 1.0 (the per-tap sum read 0.25 - a factor 2, a share twice too loose);
//   (2) A DISK COLLISION: one centre tap (1.0) on texel A, disk taps 0.5 and 0.3 on texel B and 0.2 on A, W = 2: Q =
//       1.2^2 + 0.8^2 = 2.08, the factor 2 / sqrt( 2.08 );
//   (3) THE SCAN's REACH: the same collision with B's two taps' radii 0.5 apart under a reach of 1 is found; with a third
//       tap between them on another texel it still is (the scan passes over a non-match);
//   (CONTROL) no two taps on one texel: Q = sum c_i^2, the per-tap sum, unchanged - and it differs from (1)'s and (2)'s
//       distinct sums (the cases can tell the two forms apart).
// RED ONCE (spikes/reflect-estimator-1/red-once/engine.reflect_share_distinct.txt): the piece's pair term removed (Q the
// per-tap sum). CPU only.
#include <cmath>
#include <cstdio>

#include "glsl_as_cpp.h"

namespace {
struct Tap { int x, y; float c, r; };
const Tap *gTaps = nullptr;
}   // namespace

#define JAH_SHARE_TEXEL( i ) ivec2( gTaps[i].x, gTaps[i].y )
#define JAH_SHARE_COEF( i ) gTaps[i].c
#define JAH_SHARE_RADIUS( i ) gTaps[i].r

namespace jahglsl {
#include "jah_reflect_share_text.h"
}   // namespace jahglsl

using namespace jahglsl;

namespace {

int gFail = 0;

void check(bool ok, const char *what, double got, double want)
{
    std::printf("  %s %s: %.7f (closed form %.7f)\n", ok ? "ok:  " : "FAIL:", what, got, want);
    if (!ok) ++gFail;
}

float qOf(const Tap *taps, int nCentre, int n, float reach)
{
    gTaps = taps;
    return jahShareDistinctQ(nCentre, n, reach);
}

}   // namespace

int main()
{
    // (1) the clamped corner: four centre taps on texel (0, 0)
    const Tap corner[] = { { 0, 0, 0.25f, 0.0f }, { 0, 0, 0.25f, 0.0f }, { 0, 0, 0.25f, 0.0f }, { 0, 0, 0.25f, 0.0f } };
    const float qc = qOf(corner, 4, 4, 2.0f);
    check(std::fabs(1.0f / std::sqrt(qc) - 1.0f) < 1e-6f, "(1) the clamped corner's factor W / sqrt( Q )", 1.0 / std::sqrt(qc), 1.0);
    // (2) a disk collision: centre A (1.0); disk B 0.5 (r 2.0), A 0.2 (r 2.4), B 0.3 (r 2.6)
    const Tap disk[] = { { 5, 5, 1.0f, 0.0f }, { 7, 5, 0.5f, 2.0f }, { 5, 5, 0.2f, 2.4f }, { 7, 5, 0.3f, 2.6f } };
    const float qd = qOf(disk, 1, 4, 1.0f);
    const double qdWant = 1.2 * 1.2 + 0.8 * 0.8;
    check(std::fabs(qd - qdWant) < 1e-5, "(2) a disk collision's Q", qd, qdWant);
    check(std::fabs(2.0 / std::sqrt(qd) - 2.0 / std::sqrt(qdWant)) < 1e-5, "(2) its factor", 2.0 / std::sqrt(qd),
          2.0 / std::sqrt(qdWant));
    // (3) the reach: B's taps 0.6 apart, a tap on C between them, reach 1 - still matched
    const Tap reach[] = { { 5, 5, 1.0f, 0.0f }, { 7, 5, 0.5f, 2.0f }, { 9, 9, 0.4f, 2.3f }, { 7, 5, 0.3f, 2.6f } };
    const float qr = qOf(reach, 1, 4, 1.0f);
    const double qrWant = 1.0 + 0.8 * 0.8 + 0.4 * 0.4;
    check(std::fabs(qr - qrWant) < 1e-5, "(3) a match past a non-match within the reach", qr, qrWant);
    // (CONTROL) no collision: the per-tap sum
    const Tap apart[] = { { 5, 5, 1.0f, 0.0f }, { 7, 5, 0.5f, 2.0f }, { 9, 9, 0.4f, 2.3f }, { 3, 2, 0.3f, 2.6f } };
    const float qa = qOf(apart, 1, 4, 1.0f);
    const double qaWant = 1.0 + 0.25 + 0.16 + 0.09;
    check(std::fabs(qa - qaWant) < 1e-5, "(CONTROL) no shared texel: the per-tap sum", qa, qaWant);
    const double perTapCorner = 4 * 0.0625, perTapDisk = 1.0 + 0.25 + 0.04 + 0.09;
    check(std::fabs(perTapCorner - 1.0) > 0.5 && std::fabs(perTapDisk - qdWant) > 0.5,
          "(CONTROL) the per-tap sums differ from the distinct ones (corner, disk)", perTapCorner, 1.0);
    if (gFail) {
        std::printf("engine.reflect_share_distinct: FAILED (%d)\n", gFail);
        return 1;
    }
    std::printf("engine.reflect_share_distinct: PASSED\n");
    return 0;
}
