// rtreflect.sphere_glint_energy — A SPHERE LIGHT'S GLINT REFLECTS THE SPHERE'S FLUX (PHOTON-7 stage 11; the law re-derived
// by MATERIAL-ENERGY-1 stage 3c, the lead's P8 (c): a lamp's size widens its glint's distribution, never what it reflects).
// CPU: the fork's SHIPPED jahSphereLightWiden (JahSpecularAlbedo_piece_all.any, compiled as C++ with JahBrdf through
// irisgl/tests/support/glsl_as_cpp.h, on irisgl's shipped table: irisgl/tests/support/lobe_energy.h) against integrals taken
// independently of the table by the converged instrument (irisgl/lab/ggx_albedo.h).
//
// THE DERIVATION. A uniform sphere of radiance L_e and angular radius s, its centre at cosine mu and wholly above the
// horizon, gives the irradiance E = pi L_e sin^2 s mu (the point's at its centre). What the surface reflects of it over
// every view, per unit area (Fubini; f is reciprocal), is
//     Phi_exact = int_cone L_e cos th Es( cos th, alpha ) dw,    Es( v, alpha ) = int_V f_s( L, V ) cos V dw_V = F0 A + w B
// (A, B: the lobe's directional albedo split by Schlick's Fc; w the Fresnel's F90, 1 in the pixel). The pixel draws the
// lobe at the widened alpha' toward the centre, times norm, so it reflects
//     Phi_shipped = E norm Es( mu, alpha' ),   and norm = Es( mu, alpha ) / Es( mu, alpha' ) makes it E Es( mu, alpha ):
// the point's flux, which the coupled diffuse's 1 - Es( mu ) at the same centre completes to E on a white lobe.
// THE LAWS, per channel, on F0 0.04 (a dielectric) and 1 (a metal), w 1, roughness 0.05 / 0.2, cos 0.6 / 0.9 / 1,
// R / d 0.01 / 0.04 / 0.1 / 0.3:
//   (1) THE LAMP's FURNACE: | Phi_shipped / E - Es( mu, alpha ) | <= ( F0 kErrA + w kErrB ) ( 1 + norm ) - the table's
//       derived read error (irisgl PhotonSpecularAlbedo.h, per band of v) on norm's numerator and denominator;
//   (2) THE SPHERE: | Phi_shipped - Phi_exact | / E <= 1 % (the furnace's unit: of what the lamp delivers). Phi_exact -
//       E Es( mu ) is second order in s (Es's curvature over the cone): on this grid at most 0.1 % of E but on a smooth
//       dielectric at R / d 0.3, where it is 0.8 % of E at cos 0.6 - there the residual is PRINTED, not gated: the same
//       term as an area light's coupling at one direction (engine.lobe_energy's ruling 3), its true fix the coupling over
//       the light's solid angle (a later item). With (1)'s 0.52 % read bound at v >= 0.2 the bar holds a margin.
// THE NEGATIVE CONTROL (it must read above zero): the IMAGE-SPACE normaliser T( alpha ) / T( alpha' ), T = int_V D Vis dw
// with no view cosine, misses (2) by more than 1 % on the metal at roughness 0.05 (it keeps the glint's energy in the
// image, not its flux: -29 % at R / d 0.3).
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

#include "lobe_energy.h"
#include "../../irisgl/lab/ggx_albedo.h"

static int failures = 0;
#define CHECK_MSG(cond, ...)                                                    \
    do {                                                                        \
        std::printf((cond) ? "ok: " : "FAIL: ");                                 \
        std::printf(__VA_ARGS__);                                                \
        std::printf("\n");                                                       \
        if (!(cond)) ++failures;                                                 \
    } while (0)

namespace {
constexpr double kPi = 3.14159265358979323846;
constexpr double kTol = 1e-7;   // the instrument's tolerance: 1e-4 of the laws' scale

// the instrument's A and B at cosine v, the lobe of GGX alpha a (its r = sqrt( a ): the instrument squares it)
ggxalbedo::AB lobeAB(double v, double a)
{
    double err = 0.0;
    return ggxalbedo::directional(v, std::sqrt(a), kTol, err);
}
// the table's band of v (PhotonSpecularAlbedo.h's kErrA / kErrB rows)
int band(double v) { return v < 1.0 / 31.0 ? 0 : (v < 0.2 ? 1 : 2); }

// THE CONTROL's T: the integral over V of D Vis (F = 1) for a light at cosine mu, NO view cosine - by the GGX's own CDF
// in the half vector (D (N.H) dw_H = du dphi / 2 pi; V = reflect, dw_V = 4 (L.H) dw_H)
double imageEnergy(double a, double mu, int nu = 1200, int nphi = 256)
{
    const double lx = std::sqrt(std::max(0.0, 1.0 - mu * mu)), lz = mu;
    const double a2 = a * a;
    double sum = 0.0;
    for (int i = 0; i < nu; ++i) {
        const double u = (i + 0.5) / nu;
        const double t2 = a2 * u / (1.0 - u);
        const double ct = 1.0 / std::sqrt(1.0 + t2), st = std::sqrt(std::max(0.0, 1.0 - ct * ct));
        for (int j = 0; j < nphi; ++j) {
            const double ph = (j + 0.5) / nphi * 2.0 * kPi;
            const double hx = st * std::cos(ph), hz = ct;
            const double LdH = lx * hx + lz * hz;
            if (!(LdH > 0.0)) continue;
            const double NdV = 2.0 * LdH * hz - lz;
            if (!(NdV > 0.0)) continue;
            const double lv = mu * std::sqrt((-NdV * a2 + NdV) * NdV + a2);
            const double ll = NdV * std::sqrt((-mu * a2 + mu) * mu + a2);
            sum += 0.5 / (lv + ll + 1e-30) * 4.0 * LdH / ct;
        }
    }
    return sum / (double(nu) * nphi);
}
}   // namespace

int main()
{
    const double rs[2] = { 0.05, 0.2 }, mus[3] = { 0.6, 0.9, 1.0 }, sizes[4] = { 0.01, 0.04, 0.1, 0.3 };
    const double f0s[2] = { 0.04, 1.0 }, w = 1.0;
    double worstFurnace = 0.0, worstSphere = 0.0, worstResidual = 0.0, worstImage = 0.0;
    for (double r : rs)
        for (double mu : mus) {
            const double a = std::max(r * r, 0.001);
            const ggxalbedo::AB point = lobeAB(mu, a);
            // A and B over the widest cone's cosines (R / d 0.3), 129 nodes, read linearly: the cone's integrand
            const double thc = std::acos(mu), sMax = std::asin(sizes[3]);
            const double cLo = std::cos(std::min(thc + sMax, 0.5 * kPi)), cHi = std::cos(std::max(thc - sMax, 0.0));
            const int nc = 129;
            std::vector<ggxalbedo::AB> tab(nc);
            for (int i = 0; i < nc; ++i) tab[i] = lobeAB(cLo + (cHi - cLo) * i / (nc - 1), a);
            auto at = [&](double c) {
                const double f = std::min(std::max((c - cLo) / (cHi - cLo), 0.0), 1.0) * (nc - 1);
                const int i = std::min(int(f), nc - 2);
                const double t = f - i;
                return ggxalbedo::AB{ tab[i].A + (tab[i + 1].A - tab[i].A) * t, tab[i].B + (tab[i + 1].B - tab[i].B) * t };
            };
            for (double size : sizes) {
                const double s = std::asin(size);
                // THE EXACT SPHERE: 64 x 64 directions stratified in solid angle over the cone around the centre
                const double sc = std::sqrt(1.0 - mu * mu);
                const int m = 64;
                double cosSum = 0.0, aSum = 0.0, bSum = 0.0;
                for (int i = 0; i < m; ++i)
                    for (int j = 0; j < m; ++j) {
                        const double ct = 1.0 - (i + 0.5) / m * (1.0 - std::cos(s)), st = std::sqrt(1.0 - ct * ct);
                        const double ph = (j + 0.5) / m * 2.0 * kPi;
                        // the cone's frame: C = ( sc, 0, mu ), t = y x C = ( mu, 0, -sc ), b = C x t = ( 0, 1, 0 )
                        const double wz = mu * ct - sc * st * std::cos(ph);
                        if (!(wz > 0.0)) continue;
                        const ggxalbedo::AB e = at(wz);
                        cosSum += wz;
                        aSum += wz * e.A;
                        bSum += wz * e.B;
                    }
                for (double f0 : f0s) {
                    float wide = 0.0f;
                    const double norm = jahglsl::jahSphereLightWiden(float(a), float(size), 1.0f, float(mu),
                                                                     jahglsl::vec3(float(f0)), float(w), wide).x;
                    const ggxalbedo::AB lw = lobeAB(mu, double(wide));
                    const double esPoint = f0 * point.A + w * point.B, esWide = f0 * lw.A + w * lw.B;
                    const double shipped = norm * esWide;
                    const double exact = (f0 * aSum + w * bSum) / cosSum;
                    const int b = band(mu);
                    const double bar = (f0 * Ogre::PhotonSpecularAlbedo::kErrA[b] + w * Ogre::PhotonSpecularAlbedo::kErrB[b]) *
                                       (1.0 + norm);
                    worstFurnace = std::max(worstFurnace, std::fabs(shipped - esPoint) / bar);
                    CHECK_MSG(std::fabs(shipped - esPoint) <= bar, "(1) THE LAMP's FURNACE: F0 %.2f r %.2f cos %.1f R/d %.2f - "
                              "the glint reflects %.5f of E, the point %.5f (bar %.5f)", f0, r, mu, size, shipped, esPoint, bar);
                    const double dev = std::fabs(shipped - exact);
                    if (f0 == 1.0 || size <= 0.1) {
                        worstSphere = std::max(worstSphere, dev);
                        CHECK_MSG(dev <= 0.01, "(2) THE SPHERE: F0 %.2f r %.2f cos %.1f R/d %.2f - the glint %.5f of E, the exact "
                                  "sphere %.5f (%+.3f %% of E)", f0, r, mu, size, shipped, exact, 100.0 * (shipped - exact));
                    } else {
                        worstResidual = std::max(worstResidual, dev);
                        std::printf("   the stated residual: F0 %.2f r %.2f cos %.1f R/d %.2f - the glint %.5f of E, the exact "
                                    "sphere %.5f (%+.3f %% of E: the centre's cosine for the disc's)\n", f0, r, mu, size,
                                    shipped, exact, 100.0 * (shipped - exact));
                    }
                    if (f0 == 1.0 && r == rs[0] && size == sizes[3]) {
                        const double image = esWide * imageEnergy(a, mu) / imageEnergy(double(wide), mu);
                        worstImage = std::max(worstImage, std::fabs(image - exact));
                        std::printf("   the control: F0 1 r %.2f cos %.1f R/d %.2f - the image-space normaliser reflects %.5f of E "
                                    "(%+.2f %% of E)\n", r, mu, size, image, 100.0 * (image - exact));
                    }
                }
            }
        }
    std::printf("-- worst: (1) %.3f of its bar, (2) %.3f %% of E (bar 1 %%), the stated residual %.3f %% of E\n", worstFurnace,
                100.0 * worstSphere, 100.0 * worstResidual);
    CHECK_MSG(worstImage > 0.01, "THE NEGATIVE CONTROL: the image-space normaliser misses (2) by more than 1 %% of E (worst "
              "%.2f %%)", 100.0 * worstImage);
    std::printf("%s\n", failures ? "rtreflect.sphere_glint_energy: FAILED" : "rtreflect.sphere_glint_energy: PASSED");
    return failures ? 1 : 0;
}
