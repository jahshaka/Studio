// THE FACING PAIR: two concentric spheres, the inner (radius r1, faces outward, emission E1, albedo rho1) inside the
// outer (radius r2, faces inward, E2, rho2). By the symmetry every point of a sphere sees the same incident field, and
// it is symmetric about the point's normal, so a sphere's outgoing radiance is a function of the exit cosine alone:
//   Lo_k(mo) = E_k + 2 pi INT_0^1 f0_k(mi, mo) Lin_k(mi) mi dmi,     f0 = the lobe's azimuthal mean
// with Lin_1(mi) = Lo_2(sqrt(1 - q^2 (1 - mi^2)))       (q = r1 / r2: a chord from the inner meets the outer there)
//      Lin_2(mi) = Lo_2(mi)                    mi < mc  (the outer sees itself: a chord's two ends share the cosine)
//                = Lo_1(sqrt(1 - (1 - mi^2) / q^2)) mi > mc = sqrt(1 - q^2) (the inner, in its own cosine mu1, where
//                  mi dmi = q^2 mu1 dmu1 - the inner's silhouette's square root moved out of the integrand).
// Nystrom on Gauss nodes: the unknowns are Lo at the cosines the incident integrals read; one dense solve.
#pragma once
#include "quad.h"
#include "linalg.h"
#include <cstdio>

namespace pair {
struct Scene {
    double r1 = 1.0, r2 = 3.0, E1 = 0.1, E2 = 0.0;
    lobe::Material m1, m2;
};
struct Result {
    double M1 = 0, M2 = 0;      // the cosine-weighted mean outgoing radiance (exitance / pi) of each sphere
    double I1 = 0, I2 = 0;      // the irradiance / pi
    double emitted = 0, absorbed = 0;
    double LoNormal1 = 0, LoNormal2 = 0, LoGrazing1 = 0, LoGrazing2 = 0;
};

inline Result solve(const Scene &sc, int n, int nphi)
{
    const double q = sc.r1 / sc.r2, mc = std::sqrt(1.0 - q * q);
    std::vector<double> g, gw;
    // the incident nodes: [0] the inner's (on the outer), [1] the outer's on itself, [2] the outer's on the inner (in mu1)
    std::vector<double> inMu[3], inW[3], hitMu[3];
    int hitBlock[3];
    quad::gauss(n, 0.0, 1.0, g, gw);
    for (int a = 0; a < n; ++a) {
        inMu[0].push_back(g[a]);
        inW[0].push_back(gw[a] * g[a]);
        hitMu[0].push_back(std::sqrt(1.0 - q * q * (1.0 - g[a] * g[a])));
    }
    quad::gauss(n, 0.0, mc, g, gw);
    for (int a = 0; a < n; ++a) {
        inMu[1].push_back(g[a]);
        inW[1].push_back(gw[a] * g[a]);
        hitMu[1].push_back(g[a]);
    }
    quad::gauss(n, 0.0, 1.0, g, gw);
    for (int a = 0; a < n; ++a) {
        const double mu1 = g[a];
        inMu[2].push_back(std::sqrt(1.0 - q * q * (1.0 - mu1 * mu1)));
        inW[2].push_back(gw[a] * q * q * mu1);
        hitMu[2].push_back(mu1);
    }
    // X = [Lo_2 at hitMu[0], Lo_2 at hitMu[1], Lo_1 at hitMu[2]]: block b holds the radiance block b's rays read
    hitBlock[0] = 2;   // (the sphere each block's VALUES belong to: block 0 and 1 the outer's Lo, block 2 the inner's)
    hitBlock[1] = 2;
    hitBlock[2] = 1;
    const int N = 3 * n;
    linalg::Matrix A(N, 1.0);
    linalg::Vector e(N);
    // the incident blocks each sphere's Lo integrates: the inner over block 0, the outer over blocks 1 and 2
    const auto rows = [&](int b, int a, const lobe::Material &m, double E, std::initializer_list<int> blocks) {
        const int row = b * n + a;
        e(row) = E;
        for (int c : blocks)
            for (int j = 0; j < n; ++j)
                A(row, c * n + j) -= 2.0 * lobe::kPi * inW[c][j] * quad::azimuthalMean(m, inMu[c][j], hitMu[b][a], nphi);
    };
    for (int a = 0; a < n; ++a) {
        rows(0, a, sc.m2, sc.E2, { 1, 2 });
        rows(1, a, sc.m2, sc.E2, { 1, 2 });
        rows(2, a, sc.m1, sc.E1, { 0 });
    }
    (void)hitBlock;
    const linalg::Vector X = linalg::solve(A, e);
    // the means, by Nystrom: Lo_k at Gauss cosines from the solved incident values
    Result r;
    std::vector<double> o, ow;
    quad::gauss(n, 0.0, 1.0, o, ow);
    const auto Lo = [&](int sphere, double mo) {
        double s = sphere == 1 ? sc.E1 : sc.E2;
        const lobe::Material &m = sphere == 1 ? sc.m1 : sc.m2;
        // (a vector: an initializer_list chosen by ?: dangles past its full-expression - GCC 15's -Wdangling-pointer)
        const std::vector<int> bl = sphere == 1 ? std::vector<int>{ 0 } : std::vector<int>{ 1, 2 };
        for (int c : bl)
            for (int j = 0; j < n; ++j) s += 2.0 * lobe::kPi * inW[c][j] * quad::azimuthalMean(m, inMu[c][j], mo, nphi) * X(c * n + j);
        return s;
    };
    for (int a = 0; a < n; ++a) {
        r.M1 += 2.0 * ow[a] * o[a] * Lo(1, o[a]);
        r.M2 += 2.0 * ow[a] * o[a] * Lo(2, o[a]);
    }
    for (int j = 0; j < n; ++j) {
        r.I1 += 2.0 * inW[0][j] * X(0 * n + j);
        r.I2 += 2.0 * (inW[1][j] * X(1 * n + j) + inW[2][j] * X(2 * n + j));
    }
    r.LoNormal1 = Lo(1, 1.0);
    r.LoNormal2 = Lo(2, 1.0);
    r.LoGrazing1 = Lo(1, 1e-6);
    r.LoGrazing2 = Lo(2, 1e-6);
    // ENERGY: emitted = pi E A over the emitters; absorbed = INT (irradiance - pi (M - E)) dA
    const double A1 = 4.0 * lobe::kPi * sc.r1 * sc.r1, A2 = 4.0 * lobe::kPi * sc.r2 * sc.r2;
    r.emitted = lobe::kPi * (sc.E1 * A1 + sc.E2 * A2);
    r.absorbed = lobe::kPi * ((r.I1 - (r.M1 - sc.E1)) * A1 + (r.I2 - (r.M2 - sc.E2)) * A2);
    return r;
}
}   // namespace pair
