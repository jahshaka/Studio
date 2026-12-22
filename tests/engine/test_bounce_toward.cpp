// engine.bounce_toward (GATHER-TRUTH-1 stage 3) - THE STORE's BOUNCE PART GOES TOWARD ITS VIEWER AS AN ISOTROPIC FIELD
// RETURNS: THE WHOLE LOBE's DIRECTIONAL ALBEDO. CPU only: the shipped text jah_hit_bounce.glsl (jahHitBounceToward, the
// voxel answer's one call site jah_rq_hit_radiance.glsl jahHitStoreRead) COMPILED as C++ beside the fork's JahBrdf /
// JahSpecularAlbedo pieces it reads (irisgl/tests/support/glsl_as_cpp.h, the engine's own unwrap step), the table #included
// (irisgl PhotonSpecularAlbedo.h); irisgl/tests/support/lobe_energy.h.
//
// THE QUANTITY. A store of one value a half holds what a surface re-emitted of the field it gathered, by the lobes'
// HEMISPHERICAL albedos: a' = rho ( 1 - Es-bar ) + Es-bar (per channel; rho the diffuse albedo after the metallic
// workflow, Es = kS ( F0 A + B ) the specular lobe's directional albedo, Es-bar its cosine-weighted mean). It can only
// assume that field isotropic, and an isotropic field of radiance 1 returns toward a viewer at cosine mu the WHOLE lobe's
// directional albedo (Helmholtz reciprocity; engine.lobe_energy's furnace form, test_lobe_energy.cpp:6-11):
//     A( mu ) = rho ( 1 - Es( mu ) ) + Es( mu ).
// So per unit of stored bounce the hit sends A( mu ) / a' toward V.
// THE LAWS:
// (L1) THE RETURN IS THE WHOLE LOBE's, WITHIN THE TABLE's DERIVED BOUND: jahHitBounceToward( 1, ... ) against A( mu ) / a'
//      taken INDEPENDENTLY - the lobe integrated by the converged instrument (irisgl/lab/ggx_albedo.h coupledLobe: A, B at
//      257 cosines k / 256 by adaptive Gauss-Kronrod at tolerance kRowTol, Es-bar their moment; the coupled diffuse's
//      albedo 1 - Es( mu ) is its own closed form there), never the line's own formula. THE BAR, derived: the shipped
//      read errs by | dEs | <= eA = kS ( F0 kErrA[ band( mu ) ] + kErrB[ band( mu ) ] ) + 2 kRefErr (PhotonSpecularAlbedo.h's
//      bounds per band of v, engine.lobe_energy L1's), its hemispherical rows - the exact moment of its own bilinear read
//      (engine.lobe_energy P1) - by | dEs-bar | <= eBar = the bands' bounds weighted by their share of 2 mu dmu ( ( 1/31 )^2,
//      0.2^2 - ( 1/31 )^2, 1 - 0.2^2 ) + 2 kRefErr + kRefBar; A and a' move by ( 1 - rho ) times those, so
//          | f - A / a' | <= ( 1 - rho ) ( eA a' + A eBar ) / ( a' ( a' - ( 1 - rho ) eBar ) ) + 32 u A / a'
//      (u = 2^-24: the text's float arithmetic). THE INSTRUMENT FIRST: its move between kRowTol and kRowTol / 100 must be
//      <= kRefErr, and its Es-bar's error (4/3 of its move from 257 to 513 cosines: a linear interpolant's moment errs as
//      h^2) <= kRefBar - a reference error is never read as a line's.
// (L2) ENERGY-NEUTRAL: 2 int f( mu ) mu dmu = 1 within kL2Bar - over a cosine-weighted view the store returns exactly what it
//      holds. With the table's Es linear in mu on each of its 31 cells and Es-bar their exact moment, f mu is quadratic on
//      a cell and 2-point Gauss in each cell integrates it exactly: 1 to the float rounding of the reads and the stored
//      rows (P1: one float rounding), kL2Bar = 64 u.
// (L3) A READER THAT TRACES THE LOBE, AND A NEAR-MIRROR (r^2 <= 0.0011), receive the diffuse share alone:
//      rho ( 1 - Es( mu ) ) / a' on the table's own reads, within 32 u of it.
// THE GRID: engine.lobe_energy's materials (the specular workflow at rho 1, F0 0.02 ... 1, kS 1 and 0.5; the metallic
// workflow rho 1 0.9 0.6 0.3 x metalness 0 0.5 1), r 0.05 ... 1 (L3 also r 0 and 0.03), mu 0, 0.001, k / 64.
// CONTROL above zero: max | Es( mu ) - Es-bar | over the grid > 0.01 - the view dependence the law states is there.
// RED ONCE (spikes/m1d/red-once/engine.bounce_toward.txt): the Es-bar line restored (the specular share kept as its
// integral) reds L1 by max | Es( mu ) - Es-bar | ( 1 - rho ) / a'; L2 cannot red on that defect (both forms are
// energy-neutral), so its own red once drops the / whole normalisation.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

#include "lobe_energy.h"
#include "../../irisgl/lab/ggx_albedo.h"

using namespace lobeenergy;

namespace {
int gFail = 0;
void check(bool ok, const char *what)
{
    std::printf("%s: %s\n", ok ? "ok" : "FAIL", what);
    if (!ok) ++gFail;
}
const double kU = 1.0 / 16777216.0;   // 2^-24
const double kRowTol = 1e-7;          // the instrument's tolerance (engine.lobe_energy's)
const double kRefErr = 1e-6;          // ...its directional read's share of the bar
const double kRefBar = 4e-6;          // ...and its Es-bar's (the moment over its cosines)
const double kL2Bar = 64.0 * kU;
const int kNodes = 257;

struct Mat {
    const char *name;
    Channel c;
};
std::vector<Mat> materials()
{
    static char names[64][48];
    std::vector<Mat> m;
    int n = 0;
    for (double kS : { 1.0, 0.5 })
        for (double F0 : { 0.02, 0.04, 0.08, 0.9, 0.6, 0.3, 1.0 }) {
            std::snprintf(names[n], sizeof names[n], "specular F0 %.2f kS %.1f", F0, kS);
            m.push_back({ names[n++], { 1.0, F0, kS } });
        }
    for (double rho : { 1.0, 0.9, 0.6, 0.3 })
        for (double mt : { 0.0, 0.5, 1.0 }) {
            std::snprintf(names[n], sizeof names[n], "metallic rho %.1f metalness %.1f", rho, mt);
            m.push_back({ names[n++], metallic(rho, mt) });
        }
    return m;
}
std::vector<double> muGrid()
{
    std::vector<double> g = { 0.0, 0.001 };
    for (int k = 1; k <= 64; ++k) g.push_back(k / 64.0);
    return g;
}
int band(double v) { return v < 1.0 / 31.0 ? 0 : (v < 0.2 ? 1 : 2); }

/// The shipped line: the return per unit of stored bounce toward a viewer at cosine `mu` (one channel), `traced` the
/// reader's C2 gate
double toward(const Channel &c, double r, double mu, bool traced)
{
    jahglsl::jahHitTracedLobe = traced;
    const float f0kS = float(c.F0 * c.kS);
    const jahglsl::vec3 f = jahglsl::jahHitBounceToward(jahglsl::vec3(1.0f), jahglsl::vec3(float(c.rhoD)), float(r),
                                                        jahglsl::vec4(f0kS, f0kS, f0kS, float(c.kS)), float(mu));
    jahglsl::jahHitTracedLobe = false;
    return f.x;
}
/// The instrument at one roughness: A, B at kNodes cosines and their moments, and the directional read at a cosine off
/// its nodes (mu 0 and 0.001: its floor)
struct Ref {
    ggxalbedo::CoupledLobe lobe;
    ggxalbedo::AB at0;
};
Ref reference(double r)
{
    Ref R;
    R.lobe = ggxalbedo::coupledLobe(r, 0.04, 1.0, kNodes, kRowTol);
    double e = 0.0;
    R.at0 = ggxalbedo::directional(0.001, r, kRowTol, e);
    return R;
}
ggxalbedo::AB refAt(const Ref &R, double mu)
{
    if (mu < 1.0 / 128.0) return R.at0;   // (0 and 0.001: the instrument's floor 1e-3)
    return R.lobe.ab[size_t(std::lround(mu * (kNodes - 1)))];   // (k / 64 is node 4k)
}
}   // namespace

int main()
{
    const std::vector<Mat> mats = materials();
    const std::vector<double> mus = muGrid();
    using Ogre::PhotonSpecularAlbedo::kErrA;
    using Ogre::PhotonSpecularAlbedo::kErrB;
    const double w0 = 1.0 / (31.0 * 31.0), w1 = 0.04 - w0, w2 = 0.96;   // the bands' shares of 2 mu dmu

    // ---- THE INSTRUMENT FIRST --------------------------------------------------------------------------------------
    {
        double tolMove = 0.0, nodeMove = 0.0;
        for (double r : { 0.05, 0.5, 1.0 }) {
            for (double v : { 0.001, 0.5, 1.0 }) {
                double e = 0.0;
                const ggxalbedo::AB a = ggxalbedo::directional(v, r, kRowTol, e);
                const ggxalbedo::AB b = ggxalbedo::directional(v, r, kRowTol / 100.0, e);
                tolMove = std::max(tolMove, std::max(std::fabs(a.A - b.A), std::fabs(a.B - b.B)));
            }
            const ggxalbedo::CoupledLobe l1 = ggxalbedo::coupledLobe(r, 0.04, 1.0, kNodes, kRowTol);
            const ggxalbedo::CoupledLobe l2 = ggxalbedo::coupledLobe(r, 0.04, 1.0, 2 * kNodes - 1, kRowTol);
            nodeMove = std::max(nodeMove, std::max(std::fabs(l1.bar.A - l2.bar.A), std::fabs(l1.bar.B - l2.bar.B)));
        }
        // (the moment of a linear interpolant errs as h^2: the error at kNodes is 4/3 of its move to 2 kNodes - 1)
        std::printf("   the instrument: its move kRowTol -> kRowTol / 100 %.3g (bar %.3g); its Es-bar's error at %d cosines, "
                    "4/3 of its move to %d, %.3g (bar %.3g)\n", tolMove, kRefErr, kNodes, 2 * kNodes - 1, nodeMove * 4.0 / 3.0,
                    kRefBar);
        check(tolMove <= kRefErr && nodeMove * 4.0 / 3.0 <= kRefBar, "THE INSTRUMENT: converged within its share of the bar");
    }

    // ---- L1, L2 and the control --------------------------------------------------------------------------------------
    double worstL1 = 0.0, worstL1Dev = 0.0, worstL1Bar = 0.0, worstL1r = 0.0, worstL1mu = 0.0;
    const char *worstL1Mat = "";
    double worstL2 = 0.0, worstL2r = 0.0;
    const char *worstL2Mat = "";
    double control = 0.0;
    size_t points = 0;
    for (int j = 1; j <= 20; ++j) {
        const double r = 0.05 * j;
        const Ref R = reference(r);
        for (const Mat &m : mats) {
            const Channel &c = m.c;
            const double f0kS = c.F0 * c.kS;
            const double esBarT = f0kS * R.lobe.bar.A + c.kS * R.lobe.bar.B;
            const double aT = c.rhoD * (1.0 - esBarT) + esBarT;
            const double eBar = f0kS * (w0 * kErrA[0] + w1 * kErrA[1] + w2 * kErrA[2]) +
                                c.kS * (w0 * kErrB[0] + w1 * kErrB[1] + w2 * kErrB[2]) + 2.0 * kRefErr + kRefBar;
            for (double mu : mus) {
                const ggxalbedo::AB ab = refAt(R, mu);
                const double esT = f0kS * ab.A + c.kS * ab.B;
                const double AT = c.rhoD * (1.0 - esT) + esT;
                const double f = toward(c, r, mu, false);
                const int b = band(std::max(mu, 1e-3));
                const double eA = c.kS * (c.F0 * kErrA[b] + kErrB[b]) + 2.0 * kRefErr;
                const double bar = (1.0 - c.rhoD) * (eA * aT + AT * eBar) / (aT * (aT - (1.0 - c.rhoD) * eBar)) +
                                   32.0 * kU * AT / aT;
                const double dev = f - AT / aT;
                if (std::fabs(dev) / bar > worstL1) {
                    worstL1 = std::fabs(dev) / bar; worstL1Dev = dev; worstL1Bar = bar; worstL1r = r; worstL1mu = mu;
                    worstL1Mat = m.name;
                }
                control = std::max(control, std::fabs(es(c, mu, r) - esBar(c, r)));
                ++points;
            }
            // L2: 2 int f mu dmu by 2-point Gauss in each of the table's 31 cells
            const double h = 1.0 / 31.0, d = 0.5 * h / std::sqrt(3.0);
            double s = 0.0;
            for (int k = 0; k < 31; ++k) {
                const double mc = h * (k + 0.5);
                s += toward(c, r, mc - d, false) * (mc - d) + toward(c, r, mc + d, false) * (mc + d);
            }
            s *= h;   // 2 x ( h / 2 ) x the two nodes
            if (std::fabs(s - 1.0) > worstL2) { worstL2 = std::fabs(s - 1.0); worstL2r = r; worstL2Mat = m.name; }
        }
    }
    std::printf("   (L1) %zu points: the worst %.3f of its bar (f - A / a' = %+.3g, bar %.3g) at %s, r %.2f, mu %.4f\n", points,
                worstL1, worstL1Dev, worstL1Bar, worstL1Mat, worstL1r, worstL1mu);
    check(worstL1 <= 1.0, "(L1) THE RETURN IS THE WHOLE LOBE's: jahHitBounceToward = A( mu ) / a' within the table's derived bound");
    std::printf("   (L2) the worst | 2 int f mu dmu - 1 | %.3g (bar %.3g) at %s, r %.2f\n", worstL2, kL2Bar, worstL2Mat, worstL2r);
    check(worstL2 <= kL2Bar, "(L2) ENERGY-NEUTRAL: over a cosine-weighted view the store returns what it holds");
    std::printf("   CONTROL: max | Es( mu ) - Es-bar | over the grid %.4f (bar > 0.01)\n", control);
    check(control > 0.01, "CONTROL: the view dependence the law states is there");

    // ---- L3 ------------------------------------------------------------------------------------------------------------
    {
        double worst = 0.0;
        const char *at = "";
        double atR = 0.0, atMu = 0.0;
        bool atTraced = false;
        for (int j = -1; j <= 20; ++j) {
            const double r = j < 0 ? 0.03 : 0.05 * j;
            const bool nearMirror = r * r <= 0.0011;
            for (const Mat &m : mats)
                for (double mu : mus)
                    for (int traced = 0; traced < 2; ++traced) {
                        if (!traced && !nearMirror) continue;
                        const double a = m.c.rhoD * (1.0 - esBar(m.c, r)) + esBar(m.c, r);
                        const double want = m.c.rhoD * (1.0 - es(m.c, mu, r)) / a;
                        const double dev = std::fabs(toward(m.c, r, mu, traced != 0) - want) / (32.0 * kU * std::max(want, 1e-3));
                        if (dev > worst) { worst = dev; at = m.name; atR = r; atMu = mu; atTraced = traced != 0; }
                    }
        }
        std::printf("   (L3) the worst %.3f of its bar at %s, r %.2f, mu %.4f, %s\n", worst, at, atR, atMu,
                    atTraced ? "a traced reader" : "a near-mirror");
        check(worst <= 1.0, "(L3) A TRACED READER AND A NEAR-MIRROR receive the diffuse share alone, rho ( 1 - Es( mu ) ) / a'");
    }
    if (gFail) std::printf("engine.bounce_toward: FAILED (%d)\n", gFail);
    else std::printf("engine.bounce_toward: PASSED\n");
    return gFail ? 1 : 0;
}
