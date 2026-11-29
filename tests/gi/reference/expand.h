// THE LOBE AS A SUM OF SEPARABLE TERMS (the box's angular basis). f depends on the two cosines and the azimuths'
// difference only, and it is reciprocal (f(L, V) = f(V, L): the coupled diffuse's product, the height-correlated visibility and
// Schlick on V.H are all symmetric), so per azimuthal order m
//   f(mi, mo, dphi) = SUM_m f_m(mi, mo) cos(m dphi),   f_m = (eps_m / 2pi) INT f cos(m dphi) d(dphi)  (eps_0 = 1, else 2)
// and each f_m, weighted by the cosine measure, is a symmetric kernel: K_m = W f_m W (W^2 = the Gauss weight of
// mu dmu, in theta) = SUM_s lambda_s Q_s Q_s^T. Kept: every eigenpair over tol x the largest. The eigenfunctions are
// extended to any cosine by Nystrom (q_s(theta) = (1/lambda_s) SUM_a Q_as W_a f_m(theta_a, theta)) and tabulated in
// theta for a cubic read. The diffuse alone is EXACTLY finite (Form B: order 0, rank 1); the specular is not, and its
// truncation (tol, mMax) is one of the bound's knobs.
#pragma once
#include "quad.h"
#include "linalg.h"
#include <algorithm>
#include <cstdio>
#include <vector>

namespace expand {
struct Basis {
    int nt = 0;                        // the table: nt points uniform in theta over [0, pi/2]
    double dt = 0.0;
    int nf = 0;                        // the functions (one per kept (m, s))
    std::vector<int> m;                // their order
    std::vector<double> lambda;        // their eigenvalue
    std::vector<double> table;         // [t * nf + f]
    std::vector<double> albedo;        // the exact directional albedo A(theta) = 2 pi INT f0 mi dmi, [t]
    double albedoHemi = 0.0;           // a' = 2 INT A mu dmu
    int K = 0;                         // the coefficients a node holds: 1 per m = 0 function, 2 (cos, sin) per m > 0
    std::vector<int> kFun, kTrig;      // coefficient k -> its function, 0 cos / 1 sin
    double reconstructionError = 0.0;  // the largest |f - f~| / max f on a test grid (printed)

    // the cubic (Catmull-Rom) read of every function at cosine mu: out[f]
    inline void eval(double mu, double *out) const
    {
        const double th = std::acos(std::fmin(1.0, std::fmax(0.0, mu)));
        double x = th / dt;
        int i = int(x);
        if (i > nt - 2) i = nt - 2;
        const double u = x - i;
        const int i0 = i > 0 ? i - 1 : 0, i3 = i + 2 < nt ? i + 2 : nt - 1;
        const double *p0 = &table[size_t(i0) * nf], *p1 = &table[size_t(i) * nf], *p2 = &table[size_t(i + 1) * nf],
                     *p3 = &table[size_t(i3) * nf];
        const double u2 = u * u, u3 = u2 * u;
        const double c0 = -0.5 * u3 + u2 - 0.5 * u, c1 = 1.5 * u3 - 2.5 * u2 + 1.0, c2 = -1.5 * u3 + 2.0 * u2 + 0.5 * u,
                     c3 = 0.5 * u3 - 0.5 * u2;
        for (int f = 0; f < nf; ++f) out[f] = c0 * p0[f] + c1 * p1[f] + c2 * p2[f] + c3 * p3[f];
    }
    inline double evalAlbedo(double mu) const
    {
        const double th = std::acos(std::fmin(1.0, std::fmax(0.0, mu)));
        double x = th / dt;
        int i = int(x);
        if (i > nt - 2) i = nt - 2;
        const double u = x - i;
        const int i0 = i > 0 ? i - 1 : 0, i3 = i + 2 < nt ? i + 2 : nt - 1;
        const double u2 = u * u, u3 = u2 * u;
        return (-0.5 * u3 + u2 - 0.5 * u) * albedo[i0] + (1.5 * u3 - 2.5 * u2 + 1.0) * albedo[i] +
               (-1.5 * u3 + 2.0 * u2 + 0.5 * u) * albedo[i + 1] + (0.5 * u3 - 0.5 * u2) * albedo[i3];
    }
};

// f_m(theta_a, theta') for every m <= mMax at once: one pass of nphi azimuths
inline void projections(const lobe::Material &mat, double mi, double mo, int mMax, int nphi, double *fm)
{
    for (int m = 0; m <= mMax; ++m) fm[m] = 0.0;
    for (int j = 0; j < nphi; ++j) {
        const double ph = 2.0 * lobe::kPi * (j + 0.5) / nphi;
        const double f = lobe::eval(mat, mi, mo, std::cos(ph));
        for (int m = 0; m <= mMax; ++m) fm[m] += f * std::cos(m * ph);
    }
    for (int m = 0; m <= mMax; ++m) fm[m] *= (m == 0 ? 1.0 : 2.0) / nphi;
}

inline Basis build(const lobe::Material &mat, int mMax, double tol, int nth = 96, int nt = 2049, int nphi = 512, bool quiet = false)
{
    Basis B;
    B.nt = nt;
    B.dt = 0.5 * lobe::kPi / (nt - 1);
    std::vector<double> th, tw;
    quad::gauss(nth, 0.0, 0.5 * lobe::kPi, th, tw);
    std::vector<double> W(nth), mu(nth);
    for (int a = 0; a < nth; ++a) {
        mu[a] = std::cos(th[a]);
        W[a] = std::sqrt(tw[a] * std::sin(th[a]) * std::cos(th[a]));
    }
    // the table's cosines (the grazing end at 1e-9: f's limit there, not the lobe's zero at mu = 0)
    std::vector<double> tmu(nt);
    for (int t = 0; t < nt; ++t) tmu[t] = std::fmax(1e-9, std::cos(t * B.dt));
    // f_m on (gauss x gauss) and (gauss x table)
    const int M1 = mMax + 1;
    std::vector<double> FG(size_t(nth) * nth * M1), FT(size_t(nth) * nt * M1);
#pragma omp parallel for schedule(dynamic)
    for (int a = 0; a < nth; ++a) {
        for (int b = 0; b < nth; ++b) projections(mat, mu[a], mu[b], mMax, nphi, &FG[(size_t(a) * nth + b) * M1]);
        for (int t = 0; t < nt; ++t) projections(mat, mu[a], tmu[t], mMax, nphi, &FT[(size_t(a) * nt + t) * M1]);
    }
    // the exact albedo table: A(theta') = 2 pi SUM_a W_a^2 f_0(theta_a, theta')
    B.albedo.assign(nt, 0.0);
    for (int t = 0; t < nt; ++t) {
        double s = 0.0;
        for (int a = 0; a < nth; ++a) s += W[a] * W[a] * FT[(size_t(a) * nt + t) * M1 + 0];
        B.albedo[t] = 2.0 * lobe::kPi * s;
    }
    {
        double s = 0.0;
        for (int a = 0; a < nth; ++a) {
            double sa = 0.0;
            for (int b = 0; b < nth; ++b) sa += W[b] * W[b] * FG[(size_t(b) * nth + a) * M1 + 0];
            s += 2.0 * W[a] * W[a] * 2.0 * lobe::kPi * sa;
        }
        B.albedoHemi = s;
    }
    // the eigenpairs per order
    std::vector<std::vector<double>> funcs;
    double lmax = 0.0;
    std::vector<linalg::Vector> evals(M1);
    std::vector<linalg::Matrix> evecs(M1);
    for (int m = 0; m <= mMax; ++m) {
        linalg::Matrix Km(nth);
        for (int a = 0; a < nth; ++a)
            for (int b = 0; b < nth; ++b) Km(a, b) = W[a] * FG[(size_t(a) * nth + b) * M1 + m] * W[b];
        for (int a = 0; a < nth; ++a)   // the symmetric part (the quadrature's rounding aside, Km is symmetric)
            for (int b = a + 1; b < nth; ++b) Km(a, b) = Km(b, a) = 0.5 * (Km(a, b) + Km(b, a));
        linalg::symmetricEigen(Km, evals[m], evecs[m]);
        for (int s = 0; s < nth; ++s) lmax = std::fmax(lmax, std::fabs(evals[m](s)));
    }
    for (int m = 0; m <= mMax; ++m) {
        int kept = 0;
        std::vector<int> order(nth);   // (keep by magnitude, either sign)
        for (int s = 0; s < nth; ++s) order[s] = s;
        std::sort(order.begin(), order.end(), [&](int x, int y) { return std::fabs(evals[m](x)) > std::fabs(evals[m](y)); });
        for (int s : order) {
            const double l = evals[m](s);
            if (!(std::fabs(l) > tol * lmax)) break;
            std::vector<double> q(nt);
            for (int t = 0; t < nt; ++t) {
                double v = 0.0;
                for (int a = 0; a < nth; ++a) v += evecs[m](a, s) * W[a] * FT[(size_t(a) * nt + t) * M1 + m];
                q[t] = v / l;
            }
            funcs.push_back(q);
            B.m.push_back(m);
            B.lambda.push_back(l);
            ++kept;
        }
        if (!quiet) std::printf("   order %2d: %d terms kept (largest |lambda| %.3e)\n", m, kept, std::fabs(evals[m](order[0])));
    }
    B.nf = int(funcs.size());
    B.table.assign(size_t(nt) * B.nf, 0.0);
    for (int f = 0; f < B.nf; ++f)
        for (int t = 0; t < nt; ++t) B.table[size_t(t) * B.nf + f] = funcs[f][t];
    for (int f = 0; f < B.nf; ++f) {
        B.kFun.push_back(f);
        B.kTrig.push_back(0);
        if (B.m[f] > 0) {
            B.kFun.push_back(f);
            B.kTrig.push_back(1);
        }
    }
    B.K = int(B.kFun.size());
    // THE RECONSTRUCTION's check: f~ = SUM lambda q(mi) q(mo) cos(m dphi) against f on a test grid
    {
        double worst = 0.0, fmax = 0.0;
        std::vector<double> qi(B.nf), qo(B.nf);
        for (int i = 1; i <= 23; ++i)
            for (int o = 1; o <= 23; ++o) {
                const double mi = std::pow(i / 24.0, 1.3), mo = std::pow(o / 24.0, 1.3);
                B.eval(mi, qi.data());
                B.eval(mo, qo.data());
                for (int j = 0; j < 13; ++j) {
                    const double ph = lobe::kPi * j / 12.0;
                    double ft = 0.0;
                    for (int f = 0; f < B.nf; ++f) ft += B.lambda[f] * qi[f] * qo[f] * std::cos(B.m[f] * ph);
                    const double fe = lobe::eval(mat, mi, mo, std::cos(ph));
                    // (weighted by the cosines the transport puts on it)
                    worst = std::fmax(worst, std::fabs(ft - fe) * mi * mo);
                    fmax = std::fmax(fmax, fe * mi * mo);
                }
            }
        B.reconstructionError = worst / fmax;
    }
    if (!quiet)
        std::printf("   the basis: %d functions, %d coefficients a node; the cosine-weighted reconstruction error %.2e of max; "
                    "a' %.7f\n", B.nf, B.K, B.reconstructionError, B.albedoHemi);
    return B;
}
}   // namespace expand
