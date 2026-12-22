// quadratures and the row's own lobe integrals (a' as tests/support/enginetesthelpers.h:619-707 computes it)
#pragma once
#include "lobe.h"
#include <cmath>
#include <vector>

namespace quad {
// Gauss-Legendre on [a, b]
inline void gauss(int n, double a, double b, std::vector<double> &x, std::vector<double> &w)
{
    x.assign(n, 0.0);
    w.assign(n, 0.0);
    for (int i = 0; i < (n + 1) / 2; ++i) {
        double z = std::cos(lobe::kPi * (i + 0.75) / (n + 0.5)), pp = 0.0;
        for (int it = 0; it < 100; ++it) {
            double p1 = 1.0, p2 = 0.0;
            for (int j = 0; j < n; ++j) {
                const double p3 = p2;
                p2 = p1;
                p1 = ((2.0 * j + 1.0) * z * p2 - j * p3) / (j + 1.0);
            }
            pp = n * (z * p1 - p2) / (z * z - 1.0);
            const double dz = p1 / pp;
            z -= dz;
            if (std::fabs(dz) < 1e-16) break;
        }
        const double xm = 0.5 * (b + a), xl = 0.5 * (b - a);
        x[i] = xm - xl * z;
        x[n - 1 - i] = xm + xl * z;
        w[i] = w[n - 1 - i] = 2.0 * xl / ((1.0 - z * z) * pp * pp);
    }
}

// the azimuthal mean of the lobe, (1/2pi) INT f(mi, mo, cos phi) dphi - the trapezoid (periodic and even: spectral)
inline double azimuthalMean(const lobe::Material &m, double mi, double mo, int nphi)
{
    if (m.lambert || m.separable) return lobe::eval(m, mi, mo, 1.0);
    double s = 0.0;
    for (int j = 0; j < nphi; ++j) s += lobe::eval(m, mi, mo, std::cos(2.0 * lobe::kPi * (j + 0.5) / nphi));
    return s / nphi;
}

// the directional albedo A(mo) = INT f mi dw_i, by Gauss in mi (split at the corner region) and the trapezoid in phi
inline double albedo(const lobe::Material &m, double mo, int n = 96, int nphi = 512)
{
    std::vector<double> x, w;
    double s = 0.0;
    // (two panels: the grazing corner where 1/(mi + mo) lives, and the rest)
    const double cut = std::fmin(0.5, std::fmax(4.0 * mo, 0.02));
    for (int p = 0; p < 2; ++p) {
        gauss(n, p ? cut : 0.0, p ? 1.0 : cut, x, w);
        for (int i = 0; i < n; ++i) s += w[i] * x[i] * 2.0 * lobe::kPi * azimuthalMean(m, x[i], mo, nphi);
    }
    return s;
}

// THE ROW's a' (test_gi_feedback_closed_box.cpp:119 and test_gi_bounce_series.cpp:131: irisgl/lab/ggx_albedo.h's
// CoupledLobe at r 1, the default dielectric) - the rows' own instrument, for the Lambertian limit's check
inline double rowLobe(double rho) { return ggxalbedo::coupledLobe(1.0).whole(rho); }
}   // namespace quad
