// engine.hit_shading_normal (FLAT-MIRROR-1 stage 3) — A RAY's HIT IS SHADED BY ITS MESH's VERTEX NORMALS: the shipped
// jah_shading_normal.glsl (the arithmetic jahHitShadingNormal hands the three corners to; C2 and the near-mirror
// continuation read it at every hit) compiled as C++ (irisgl/tests/support/glsl_as_cpp.h), against closed forms:
//   (1) the interpolated normal: on a known triangle whose three corner normals differ (the CONTROL: they differ by over
//       0.3, else the law reads the geometric normal too), at three barycentric points the result is
//       normalize( n0 (1 - u - v) + n1 u + n2 v ) within 1e-5;
//   (2) the facing: the same hit seen from below (g = -z: a two-sided surface's back) is the same normal turned to g;
//   (3) the instance's linear part: under a non-uniform scale diag( 2, 0.5, 1 ) the normal is the inverse transpose's,
//       normalize( diag( 1/2, 2, 1 ) o ), within 1e-5 - and that differs from the naive M o by over 0.05 (the control);
//   (4) the view's floor: a viewer the interpolated normal turns from (n . V < 0) sees the lifted normal's side,
//       n . V >= floor / sqrt( 1 + floor^2 ) (the lift's own bound: |s + l V|^2 = 1 + l (2 floor - l)), still on g's side;
//   (5) a vanishing interpolation (three zero normals) returns false and g.
// RED ONCE (spikes/flat-mirror-1/red-once/engine.hit_shading_normal.txt): the function returning the geometric normal.
// CPU only.
#include <cmath>
#include <cstdio>

#include "glsl_as_cpp.h"

namespace jahglsl {
#include "jah_shading_normal_text.h"
}   // namespace jahglsl

using namespace jahglsl;

namespace {

int gFail = 0;

void check(bool ok, const char *what)
{
    std::printf("  %s: %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++gFail;
}

float dist(vec3 a, vec3 b) { return std::sqrt(dot(a - b, a - b)); }

}   // namespace

int main()
{
    const vec3 g(0.0f, 0.0f, 1.0f);   // the triangle (0,0,0) (1,0,0) (0,1,0): its wound normal +z
    const vec3 n0 = normalize(vec3(-0.3f, -0.3f, 1.0f)), n1 = normalize(vec3(0.5f, 0.0f, 1.0f)),
               n2 = normalize(vec3(0.0f, 0.5f, 1.0f));
    const vec3 V = normalize(vec3(0.2f, 0.1f, 1.0f));
    const vec3 I0(1, 0, 0), I1(0, 1, 0), I2(0, 0, 1);
    char line[256];
    std::snprintf(line, sizeof line, "CONTROL: the corner normals differ (|n0 - n1| %.3f, |n1 - n2| %.3f, |n0 - n2| %.3f > 0.3)",
                  dist(n0, n1), dist(n1, n2), dist(n0, n2));
    check(dist(n0, n1) > 0.3f && dist(n1, n2) > 0.3f && dist(n0, n2) > 0.3f, line);
    const vec2 bs[3] = { vec2(0.2f, 0.3f), vec2(0.6f, 0.1f), vec2(1.0f / 3.0f, 1.0f / 3.0f) };
    for (const vec2 &b : bs) {
        const vec3 want = normalize(n0 * (1.0f - b.x - b.y) + n1 * b.x + n2 * b.y);
        vec3 n;
        const bool ok = jahShadingNormal(n0, n1, n2, b, I0, I1, I2, g, V, n);
        std::snprintf(line, sizeof line, "(1) bary (%.3f, %.3f): (%.5f %.5f %.5f) against the closed form (%.5f %.5f %.5f), "
                      "|d| %.2e <= 1e-5, its geometric distance %.3f", b.x, b.y, n.x, n.y, n.z, want.x, want.y, want.z,
                      dist(n, want), dist(n, g));
        check(ok && dist(n, want) <= 1e-5f, line);
        vec3 m;
        const bool okb = jahShadingNormal(n0, n1, n2, b, I0, I1, I2, -g, -V, m);
        std::snprintf(line, sizeof line, "(2) seen from below: (%.5f %.5f %.5f) = -(the closed form), |d| %.2e <= 1e-5",
                      m.x, m.y, m.z, dist(m, -want));
        check(okb && dist(m, -want) <= 1e-5f, line);
    }
    {
        const vec2 b(0.2f, 0.3f);
        const vec3 o = n0 * (1.0f - b.x - b.y) + n1 * b.x + n2 * b.y;
        const vec3 want = normalize(vec3(o.x / 2.0f, o.y * 2.0f, o.z));
        const vec3 naive = normalize(vec3(o.x * 2.0f, o.y * 0.5f, o.z));
        vec3 n;
        const bool ok = jahShadingNormal(n0, n1, n2, b, vec3(2, 0, 0), vec3(0, 0.5f, 0), vec3(0, 0, 1), g, V, n);
        std::snprintf(line, sizeof line, "(3) scaled diag(2, 0.5, 1): (%.5f %.5f %.5f) against the inverse transpose's "
                      "(%.5f %.5f %.5f), |d| %.2e <= 1e-5; CONTROL the naive M o is %.3f away (> 0.05)", n.x, n.y, n.z,
                      want.x, want.y, want.z, dist(n, want), dist(naive, want));
        check(ok && dist(n, want) <= 1e-5f && dist(naive, want) > 0.05f, line);
    }
    {
        // a viewer grazing the triangle from the -x side: the interpolated normal at corner 1 (+x tilt) turns from it
        const vec3 Vg = normalize(vec3(-1.0f, 0.0f, 0.15f));
        const vec2 b(1.0f, 0.0f);
        const float before = dot(n1, Vg);
        vec3 n;
        const bool ok = jahShadingNormal(n0, n1, n2, b, I0, I1, I2, g, Vg, n);
        const float bound = kShadingViewFloor / std::sqrt(1.0f + kShadingViewFloor * kShadingViewFloor);
        std::snprintf(line, sizeof line, "(4) the view's floor: n1 . V %.4f < 0 lifted to n . V %.5f >= %.5f, n . g %.4f > 0",
                      before, dot(n, Vg), bound, dot(n, g));
        check(ok && before < 0.0f && dot(n, Vg) >= bound - 1e-6f && dot(n, g) > 0.0f &&
              std::fabs(dot(n, n) - 1.0f) < 1e-5f, line);
    }
    {
        vec3 n(9, 9, 9);
        const bool ok = jahShadingNormal(vec3(0.0f), vec3(0.0f), vec3(0.0f), vec2(0.3f, 0.3f), I0, I1, I2, g, V, n);
        std::snprintf(line, sizeof line, "(5) no interpolation (three zero normals): false and g (%.1f %.1f %.1f)", n.x, n.y, n.z);
        check(!ok && dist(n, g) == 0.0f, line);
    }
    if (gFail) std::printf("engine.hit_shading_normal: FAILED (%d)\n", gFail);
    else std::printf("engine.hit_shading_normal: PASSED\n");
    return gFail ? 1 : 0;
}
