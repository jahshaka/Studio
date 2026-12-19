#pragma once
// THE OUTSIDE LAW's ARITHMETIC (PHOTON-REBUILD S0; std only): the Student-t tail, the reference's variance at each
// judged pixel pooled over its LIKE neighbours, and the bar. ONE law with two callers: src/referee/referencelaw.h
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

constexpr double kOutsideLikeRatio = 4.0;   ///< a like neighbour's SE^2 lies within this factor of the CLASSIFIER (OUTSIDE)
constexpr int kOutsideLikeMin = 4;          ///< the like neighbours a pool needs; fewer: the pixel's own SE

/// THE OUTSIDE LAW's reference variance (OUTSIDE, above), ONE law with two callers (judgeAgainstReference and the
/// reference's own rows): at each judged pixel of a w x h picture (row-major, se2 = SE_ref^2, judged[i] != 0) the mean SE^2
/// of its like neighbours, or its own when it has fewer than kOutsideLikeMin; P, the mean of the judged pixels' tails at k.
/// THE CLASSIFIER (PHOTON-S0R): a neighbour j is LIKE when SE_ref,j^2 lies within kOutsideLikeRatio of c_i, the MEDIAN
/// SE^2 of i's judged 3 x 3 neighbours (i left out; none judged: SE_ref,i^2 itself). WHY NOT i's OWN SE: a skewed pixel's
/// SE rises and falls with its own mean, so a like set chosen by it carries that coupling back into s_i - measured at
/// 256^2 on the furnace's batch means (the lead repo's spikes/photon-s0r/pool2.py): 2-px noise stripes of 2x read 0.70 %
/// against P 0.29 % and a bar of 0.35 %, 4-px stripes of 1.6x 0.36 %; a TIGHTER RATIO makes it worse (ratio 2: smooth 0.35
/// %, the set then follows the pixel's own SE more closely). With the median classifier s_i is INDEPENDENT of pixel i,
/// so the share's excess at dense noise edges is the variance misestimate alone - which the reference's own halves
/// measure (outsideNullShare, below): the bar takes it (outsideBar).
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
            double near[8];
            int nn = 0;
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx) {
                    const int xx = x + dx, yy = y + dy;
                    if ((dx == 0 && dy == 0) || xx < 0 || yy < 0 || xx >= w || yy >= h) continue;
                    const size_t j = size_t(yy) * size_t(w) + size_t(xx);
                    if (judged[j]) near[nn++] = se2[j];
                }
            std::sort(near, near + nn);
            const double vi = nn == 0 ? se2[i] : (nn & 1) ? near[nn / 2] : 0.5 * (near[nn / 2 - 1] + near[nn / 2]);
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
                o.var[i] = se2[i];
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
/// THE MEASURED NULL (PHOTON-S0R): `nullShare` N0 is the share of the judged pixels whose REFERENCE noise alone passes
/// their threshold, |(RA - RB) / 2| > thr_i - the halves' contrast has exactly the reference's variance SE_ref,i^2 and,
/// with s_i independent of pixel i (the median classifier), the same exceedance law as d's reference part. Where the pool
/// misreads a dense noise edge, N0 reads the same excess (pool2.py at 256^2: 2-px stripes 2x 1.09 / the share 1.06 %, 1-px
/// stripes 1.67 / 1.66 %, an 8-px checker 2x 0.41 / 0.41 %), so the bar stands on max(P, N0); N0 is a measured share, its
/// binomial error added in quadrature when it is the one taken. Below 0: not measured (P alone).
inline double outsideBar(double P, double n, double k, double clusterSe, double nullShare)
{
    const double err = std::max(std::sqrt(P * (1.0 - P) / n), clusterSe);
    if (!(nullShare > P)) return P + k * err;
    return nullShare + k * std::sqrt(err * err + nullShare * (1.0 - nullShare) / n);
}

/// P(|K - lambda| > k sqrt(lambda)) for K ~ Poisson(lambda), by its pmf (THE HIT-COUNT FLOOR, referencelaw.h OUTSIDE):
/// exact to lambda 1e4, beyond it the normal's 2 Phi(-k) (the Poisson's skew 1 / sqrt(lambda) under 1 %). 0 at lambda 0:
/// a pixel no BRDF draw can carry to a lamp has no lamp-hit part.
inline double poissonTwoSidedTail(double lambda, double k)
{
    if (!(lambda > 0.0)) return 0.0;
    if (lambda > 1e4) return std::erfc(k / std::sqrt(2.0));
    const double half = k * std::sqrt(lambda);
    const long lo = std::max(0L, long(std::ceil(lambda - half))), hi = long(std::floor(lambda + half));
    double inside = 0.0;
    for (long K = lo; K <= hi; ++K)
        inside += std::exp(double(K) * std::log(lambda) - lambda - std::lgamma(double(K) + 1.0));
    return std::min(std::max(1.0 - inside, 0.0), 1.0);
}

/// THE DERIVED FLOOR: the least lambda on a grid of 50 a decade (1e-3 .. 1e4) above which the Poisson tail stays at or
/// under `target` (the bar P + its allowance): a take's pixels with expected hits under it are where a lamp's rare
/// whole-value hits break the near-Gaussian premise (the tail oscillates with lambda: the grid is read from the top down).
inline double poissonHitFloor(double k, double target)
{
    double floorAt = 1e-3;
    for (int j = 350; j >= -150; --j) {
        const double lambda = std::pow(10.0, double(j) / 50.0);
        if (poissonTwoSidedTail(lambda, k) > target) {
            floorAt = std::pow(10.0, double(j + 1) / 50.0);
            break;
        }
    }
    return floorAt;
}

} // namespace enginetest
