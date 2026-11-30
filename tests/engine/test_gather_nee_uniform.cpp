// engine.gather_nee_uniform (GATHER-TRUTH-1 stage 4) - THE GATHER's NEE: THE SELF-NORMALISED COMBINATION RETURNS A UNIFORM
// FIELD EXACTLY, AND A SMALL EMITTER THE COSINE SET NEVER MEETS AT ITS SHARE. CPU only: the shipped texts
// jah_gather_nee.glsl (jahGatherNeeU, the fixed draws; jahGatherNeeWeight, the balance weight; jahConeDraw, the draw in the
// target's cone) and jah_ray_set.glsl (jahRayCosineDir, the n fixed cosine rays) COMPILED as C++ (tests/support/
// glsl_as_cpp.h, the engine's own unwrap step). The gathers' loops (jah_gather_trip.glsl) sum w L / sum w over the n + M
// trips; this row does the same over ONE target - a sphere's cone CENTRED on the normal, of half-angle t, whose light
// density is the pick's for a single target, p_l = Lmax / W = 1 / Omega inside its set (jah_rq_emitters.glsl THE STRATEGY),
// 0 outside.
//
// THE LAWS (n 16 the tiers' cosine count, M kJahGatherNeeDraws):
// (u) A UNIFORM FIELD RETURNS THE FIELD: L = 1 on every trip gives sum w / sum w = 1 for ANY weights - exact by
//     construction (the reason for the self-normalised form, CODING_RULES section 2); within 4 u. A control of the form,
//     not the red (the weights-off sum is also 1).
// (c) A CENTRED CAP OF SHARE s AT RADIANCE Le OVER A BLACK FIELD, NO COSINE RAY INSIDE IT (s < u_0 = 1 / ( 2 n )): its
//     cosine-weighted share s = sin^2 t. The k = 0 cosine rays inside leave the n outside at weight 1 (p_l 0). Draw j lies
//     at cos theta_j = 1 - u_j ( 1 - cos t ), u_j the midpoints, so its weight is x_j / ( 1 + x_j ),
//     x_j = n p_c,j Omega / M, p_c = cos / pi; the midpoint rule is exact on the linear cos, so
//         sum_j x_j = n Omega ( 1 + cos t ) / ( 2 pi ) = n s     (Omega = 2 pi ( 1 - cos t )),
//     and A = sum_j x_j / ( 1 + x_j ) lies in [ n s / ( 1 + x_max ), n s ], x_max = n Omega / ( pi M ). The estimate
//     A Le / ( A + n ) rises with A, so
//         s Le / ( 1 + s + x_max ) <= estimate <= s Le / ( 1 + s ),
//     the bound the row asserts (with 8 u of its float arithmetic). Two caps: the small pair's inner, s = ( 0.1 / 3 )^2
//     = 1 / 900 (gi.feedback_facing_pair.small: -0.33 % at M 8, step 0 spikes/m1d/gt1-s4/step0-norm-run.txt:20), and
//     s 0.03, the largest the 16 rays never meet.
// CONTROL above zero: the weights-off estimate ( M Le / ( n + M ) ) of each cap printed and its error > 0 - the balance
// weights are what bring a draw set that always lands on the target down to the target's share.
// RED ONCE (spikes/m1d/red-once/engine.gather_nee_uniform.txt): jahGatherNeeWeight returning 1 reds (c) (both caps at
// M / ( n + M ) = 1 / 3); (u) cannot red on it (the form is exact for any weights).
#include <cmath>
#include <cstdio>
#include <initializer_list>

#include "glsl_as_cpp.h"

namespace jahglsl {
#include "jah_gather_nee_texts.h"
}

namespace {
int gFail = 0;
void check(bool ok, const char *what)
{
    std::printf("%s: %s\n", ok ? "ok" : "FAIL", what);
    if (!ok) ++gFail;
}
const double kU = 1.0 / 16777216.0;   // 2^-24
const double kPi = 3.14159265358979323846;

struct Est {
    double withW;     // sum w L / sum w
    double withoutW;  // every trip weight 1 (the control)
    int inside;       // cosine rays inside the cap
};

// THE GATHER over one centred cap of half-angle t: L = Le inside the cap, `outside` elsewhere
Est gather(double t, double Le, double outside, int n, int M)
{
    using namespace jahglsl;
    const double cosT = std::cos(t);
    const double omega = 2.0 * kPi * (1.0 - cosT);
    const float pl = float(1.0 / omega);
    double sw = 0.0, swl = 0.0, s1 = 0.0, s1l = 0.0;
    Est e{ 0.0, 0.0, 0 };
    for (int i = 0; i < n; ++i) {
        const vec3 d = jahRayCosineDir(i, n);   // (the frame's third axis the normal: the cap's axis)
        const bool in = d.z >= cosT;
        e.inside += in ? 1 : 0;
        const double w = jahGatherNeeWeight(d.z, in ? pl : 0.0f, n, M);
        const double L = in ? Le : outside;
        sw += w; swl += w * L; s1 += 1.0; s1l += L;
    }
    const vec3 axis(0.0f, 0.0f, 1.0f), T(1.0f, 0.0f, 0.0f), B(0.0f, 1.0f, 0.0f);
    for (int j = 0; j < M; ++j) {
        const vec3 u = jahGatherNeeU(j, M);
        const vec3 d = jahConeDraw(axis, T, B, float(cosT), u.y, u.z);
        const double w = jahGatherNeeWeight(d.z, pl, n, M);
        sw += w; swl += w * Le; s1 += 1.0; s1l += Le;
    }
    e.withW = swl / sw;
    e.withoutW = s1l / s1;
    return e;
}
}   // namespace

int main()
{
    const int n = 16, M = jahglsl::kJahGatherNeeDraws;
    std::printf("engine.gather_nee_uniform: n %d cosine rays, M %d draws (jah_gather_nee.glsl)\n", n, M);
    // (u) THE UNIFORM FIELD, over the caps the stage meets (the small pair's inner, the base pair's s 1/9, a wide one)
    {
        double worst = 0.0;
        for (double s : { 1.0 / 900.0, 0.03, 1.0 / 9.0, 0.5 }) {
            const Est e = gather(std::asin(std::sqrt(s)), 1.0, 1.0, n, M);
            worst = std::fmax(worst, std::fabs(e.withW - 1.0));
            std::printf("   (u) s %.6f: sum w L / sum w %.9f\n", s, e.withW);
        }
        check(worst <= 4.0 * kU, "(u) A UNIFORM FIELD RETURNS THE FIELD (self-normalised: exact for any fixed set)");
    }
    // (c) THE SMALL CAP, black elsewhere
    for (double s : { 1.0 / 900.0, 0.03 }) {
        const double t = std::asin(std::sqrt(s));
        const double Le = 10.0;
        const Est e = gather(t, Le, 0.0, n, M);
        const double omega = 2.0 * kPi * (1.0 - std::cos(t));
        const double xMax = n * omega / (kPi * M);
        const double lo = s * Le / (1.0 + s + xMax), hi = s * Le / (1.0 + s);
        const double slack = 8.0 * kU * s * Le;
        std::printf("   (c) s %.6f (half-angle %.4f rad, %d cosine rays inside): estimate %.9f, its bound [%.9f, %.9f] "
                    "(%+.3f .. %+.3f %% of s Le %.6f) -> %+.3f %%; weights off %.6f (%+.1f %%: the control)\n",
                    s, t, e.inside, e.withW, lo, hi, 100.0 * (lo / (s * Le) - 1.0), 100.0 * (hi / (s * Le) - 1.0), s * Le,
                    100.0 * (e.withW / (s * Le) - 1.0), e.withoutW, 100.0 * (e.withoutW / (s * Le) - 1.0));
        char what[200];
        std::snprintf(what, sizeof what, "(c) s %.6f: the case's premise - no cosine ray inside the cap", s);
        check(e.inside == 0, what);
        std::snprintf(what, sizeof what, "(c) s %.6f: A SMALL EMITTER returns s Le within its derived bound", s);
        check(e.withW >= lo - slack && e.withW <= hi + slack, what);
        std::snprintf(what, sizeof what, "(c) s %.6f: CONTROL - the weights-off estimate errs (> 0)", s);
        check(std::fabs(e.withoutW - s * Le) > 0.0, what);
    }
    if (gFail) std::printf("engine.gather_nee_uniform: FAILED (%d)\n", gFail);
    else std::printf("engine.gather_nee_uniform: PASSED\n");
    return gFail ? 1 : 0;
}
