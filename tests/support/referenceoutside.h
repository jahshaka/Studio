#pragma once
// THE OUTSIDE LAW's ARITHMETIC (PHOTON-REBUILD S0; std only): the Student-t tail, the reference's variance at each
// judged pixel pooled over its LIKE neighbours, and the bar. ONE law with two callers: tests/support/referencelaw.h
// (judgeAgainstReference, whose head holds the law and its derivation: OUTSIDE) and the reference's own rows against
// closed forms (tests/engine/test_engine_reference.cpp, which link no Qt: hence this header of its own).
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace enginetest {

/// P(|T| > x) for Student's t with nu >= 1 degrees of freedom, exact for integer nu (Abramowitz & Stegun 26.7.3-4: a finite
/// sum in theta = atan(x / sqrt(nu))).
inline double studentTwoSidedTail(double x, int nu)
{
    const double th = std::atan(std::fabs(x) / std::sqrt(double(nu)));
    const double s = std::sin(th), c = std::cos(th), c2 = c * c;
    const double twoOverPi = 0.63661977236758134308;
    double a = 0.0;
    if (nu % 2 == 0) {
        double term = 1.0, sum = 1.0;
        for (int j = 1; j <= (nu - 2) / 2; ++j) {
            term *= c2 * (2.0 * j - 1.0) / (2.0 * j);
            sum += term;
        }
        a = s * sum;
    } else if (nu == 1) {
        a = twoOverPi * th;
    } else {
        double term = c, sum = c;
        for (int j = 1; j <= (nu - 3) / 2; ++j) {
            term *= c2 * (2.0 * j) / (2.0 * j + 1.0);
            sum += term;
        }
        a = twoOverPi * (th + s * sum);
    }
    return std::max(1.0 - a, 0.0);
}

constexpr double kOutsideLikeRatio = 4.0;   ///< a like neighbour's SE^2 lies within this factor of the pixel's (OUTSIDE)
constexpr int kOutsideLikeMin = 4;          ///< the like neighbours a pool needs; fewer: the pixel's own SE

/// THE OUTSIDE LAW's reference variance (OUTSIDE, above), ONE law with two callers (judgeAgainstReference and the
/// reference's own rows): at each judged pixel of a w x h picture (row-major, se2 = SE_ref^2, judged[i] != 0) the mean SE^2
/// of its like neighbours, or its own when it has fewer than kOutsideLikeMin; P, the mean of the judged pixels' tails at k.
struct OutsideSigma {
    std::vector<double> var;   ///< s_i^2 at each judged pixel (0 elsewhere)
    double tail = 0.0;         ///< P: the mean over the judged pixels of P(|t_nu_i| > k)
    long n = 0, own = 0;       ///< the judged pixels; those on their own SE
};

inline OutsideSigma outsideSigma(int w, int h, const std::vector<double> &se2, const std::vector<uint8_t> &judged,
                                 int batches, double k)
{
    OutsideSigma o;
    o.var.assign(size_t(w) * size_t(h), 0.0);
    const long nuOwn = std::max(batches - 1, 1);
    std::vector<double> tails;   // P(|t_nu| > k) by nu, each computed once
    double sumTail = 0.0;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const size_t i = size_t(y) * size_t(w) + size_t(x);
            if (!judged[i]) continue;
            ++o.n;
            const double vi = se2[i];
            double s = 0.0, s4 = 0.0;
            long m = 0;
            for (int dy = -2; dy <= 2; ++dy)
                for (int dx = -2; dx <= 2; ++dx) {
                    const int xx = x + dx, yy = y + dy;
                    if ((dx == 0 && dy == 0) || xx < 0 || yy < 0 || xx >= w || yy >= h) continue;
                    const size_t j = size_t(yy) * size_t(w) + size_t(xx);
                    const double vj = se2[j];
                    if (!judged[j] || !(vj <= kOutsideLikeRatio * vi) || !(vj * kOutsideLikeRatio >= vi)) continue;
                    s += vj;
                    s4 += vj * vj;
                    ++m;
                }
            long nu = nuOwn;
            if (m >= kOutsideLikeMin) {   // Satterthwaite's count over the pool (every member nuOwn degrees)
                o.var[i] = s / double(m);
                nu = s4 > 0.0 ? long(std::floor(s * s / (s4 / double(nuOwn)))) : m * nuOwn;
            } else {
                o.var[i] = vi;
                ++o.own;
            }
            if (size_t(nu) >= tails.size()) tails.resize(size_t(nu) + 1, -1.0);
            if (tails[size_t(nu)] < 0.0) tails[size_t(nu)] = studentTwoSidedTail(k, int(nu));
            sumTail += tails[size_t(nu)];
        }
    o.tail = o.n ? sumTail / double(o.n) : 0.0;
    return o;
}

/// OUTSIDE's bar, a fraction: P + k x the share's own error, the larger of the binomial's over n independent pixels and a
/// cluster SE (the judge's tile SE of the noise alone's exceedances; 0 where the pixels are independent by construction).
inline double outsideBar(double P, double n, double k, double clusterSe)
{
    return P + k * std::max(std::sqrt(P * (1.0 - P) / n), clusterSe);
}

} // namespace enginetest
