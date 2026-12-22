// THE LOBE HlmsPbs RENDERS for the closed scenes' material (metallic workflow, metalness 0, kS white, BRDF "Default",
// roughness r): f(L, V) = (rho / pi) g(N.L, N.V) + D Vis F - THE COUPLED DIFFUSE LOBE (Form B; MATERIAL-ENERGY-1 stages
// 3b-4: the fork's JahBrdf jahCoupledDiffuse, the engine's every store) beside the GGX specular:
//   g   = (1 - Es(N.L)) (1 - Es(N.V)) / (1 - Es-bar),   Es(mu) = F0 kS A(mu, r) + kS B(mu, r),   Es-bar = 2 INT Es mu dmu
//         A, B the specular lobe's directional albedo parts BY DIRECT INTEGRATION of the GGX lobe - irisgl/lab/ggx_albedo.h's
//         directional(), PER COSINE (never the shipped table, never CoupledLobe's 65-node interpolant: so the table's
//         error is measured by the reference, not inherited); its tolerance kEsTol below
//   rho / pi = kD, fresnelD = 1 (BRDF "Default" carries no FLAG_HAS_DIFFUSE_FRESNEL)
//   D   = GGX, alpha = max(r^2, 0.001); Vis = 0.5 / (lambdaV + lambdaL + 1e-6), height-correlated Smith
//   F   = F0 + (1 - V.H)^5 (1 - F0), F0 = 0.04 at metalness 0, kS = 1
//   the pixel's return: N.L (Rs + Rd) - f times the cosine, so f above is the BRDF.
// The diffuse is EXACTLY SEPARABLE (one term: g is a product): its directional albedo is rho (1 - Es(mu)) and its
// re-emission of a uniform field rho (1 - Es-bar) (ggx_albedo.h's derivation); the whole lobe's a' = rho (1 - Es-bar) +
// Es-bar.
#pragma once
#include "irisgl/lab/ggx_albedo.h"
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <unordered_map>
#include <vector>

namespace lobe {
constexpr double kPi = 3.14159265358979323846;
constexpr double kEsTol = 1e-11;   // directional()'s summed error bar per cosine (the A and B parts)

struct Material {
    double rho = 0.9;        // the albedo
    double r = 1.0;          // the perceptual roughness
    double F0 = 0.04;        // the dielectric's (F0 kS: kS = 1)
    bool diffuse = true, specular = true;
    bool lambert = false;    // THE LAMBERTIAN LIMIT: f = lambertAlbedo / pi (the row's closed form's transport)
    double lambertAlbedo = 0.0;
    // THE SEPARABLE MODEL: f = A_s(mi) A_s(mo) / (pi a'), A_s(mu) = rho (1 - Es(mu)) + S-bar, a' = rho (1 - Es-bar) + S-bar,
    // S-bar = Es-bar with the specular on, 0 without: with the specular off it IS the exact lobe (the identity row's law)
    bool separable = false;
    // THE COSINE TABLE (the Monte Carlo paths: they draw fresh cosines, so Es by directional() per cosine is unbounded):
    // Es read from esTable(r) instead - its error stated by the table itself
    bool tabulated = false;
};

/// A(mu), B(mu) at roughness r by directional(), memoised per thread (the solves ask the same cosines again and again)
inline ggxalbedo::AB directionalAB(double mu, double r)
{
    thread_local std::unordered_map<std::uint64_t, ggxalbedo::AB> memo;
    thread_local double memoR = -1.0;
    if (r != memoR) {
        memo.clear();
        memoR = r;
    }
    std::uint64_t key;
    std::memcpy(&key, &mu, sizeof key);
    const auto it = memo.find(key);
    if (it != memo.end()) return it->second;
    double err = 0.0;
    const ggxalbedo::AB ab = ggxalbedo::directional(mu, r, kEsTol, err);
    memo.emplace(key, ab);
    return ab;
}
/// THE COSINE TABLE at roughness r: A and B at mu = t^2 on kTableNodes uniform t (graded toward grazing, where Es turns
/// fastest), read by the cubic Hermite in t with the nodes' central-difference slopes (one-sided at the ends); `err` the
/// largest |table - directional()| over A and B at every midpoint (the table's own error, measured as it is built)
struct EsTable {
    static constexpr int kTableNodes = 2049;
    double r = -1.0, err = 0.0;
    std::vector<double> A, B;
    double read(const std::vector<double> &y, double mu) const
    {
        const double t = std::sqrt(std::fmin(1.0, std::fmax(0.0, mu))) * (kTableNodes - 1);
        const int i = std::min(kTableNodes - 2, int(t));
        const double s = t - i, h00 = (1 + 2 * s) * (1 - s) * (1 - s), h10 = s * (1 - s) * (1 - s), h01 = s * s * (3 - 2 * s),
                     h11 = s * s * (s - 1);
        const auto slope = [&](int k) {
            return k == 0 ? y[1] - y[0] : k == kTableNodes - 1 ? y[k] - y[k - 1] : 0.5 * (y[k + 1] - y[k - 1]);
        };
        return h00 * y[i] + h10 * slope(i) + h01 * y[i + 1] + h11 * slope(i + 1);
    }
};
inline const EsTable &esTable(double r)
{
    // (BUILT BEFORE THE PATHS' PARALLEL LOOPS - the Monte Carlo callers ask every roughness they read first - so inside
    // them the map is read alone)
    static std::map<double, EsTable> tables;
    const auto it = tables.find(r);
    if (it != tables.end()) return it->second;
    {
        EsTable n;
        n.r = r;
        n.A.resize(EsTable::kTableNodes);
        n.B.resize(EsTable::kTableNodes);
        std::vector<double> midA(EsTable::kTableNodes - 1), midB(EsTable::kTableNodes - 1);
#pragma omp parallel for schedule(dynamic)
        for (int i = 0; i < 2 * EsTable::kTableNodes - 1; ++i) {
            const double t = double(i) / (2.0 * (EsTable::kTableNodes - 1));
            double e = 0.0;
            const ggxalbedo::AB ab = ggxalbedo::directional(t * t, r, kEsTol, e);
            if (i % 2 == 0) { n.A[i / 2] = ab.A; n.B[i / 2] = ab.B; }
            else { midA[i / 2] = ab.A; midB[i / 2] = ab.B; }
        }
        for (int i = 0; i + 1 < EsTable::kTableNodes; ++i) {
            const double t = (i + 0.5) / (EsTable::kTableNodes - 1), mu = t * t;
            n.err = std::fmax(n.err, std::fmax(std::fabs(n.read(n.A, mu) - midA[i]), std::fabs(n.read(n.B, mu) - midB[i])));
        }
        return tables.emplace(r, std::move(n)).first->second;
    }
}
inline double Es(const Material &m, double mu)
{
    if (m.tabulated) {
        const EsTable &t = esTable(m.r);
        return m.F0 * t.read(t.A, mu) + t.read(t.B, mu);
    }
    const ggxalbedo::AB ab = directionalAB(mu, m.r);
    return m.F0 * ab.A + ab.B;
}
/// Es-bar = 2 INT_0^1 Es(mu) mu dmu, by ggx_albedo.h's globally adaptive Gauss-Kronrod over panels graded toward grazing
/// (where Es turns fastest), to kEsTol; memoised per (r, F0)
inline double EsBar(const Material &m)
{
    thread_local double lastR = -1.0, lastF0 = -1.0, last = 0.0;
    if (m.r == lastR && m.F0 == lastF0) return last;
    double p[16];
    int n = 0;
    p[n++] = 0.0;
    for (int k = 12; k >= 1; --k) p[n++] = std::ldexp(1.0, -k);   // 2^-12 .. 2^-1
    p[n++] = 1.0;
    double err = 0.0;
    const ggxalbedo::AB s = ggxalbedo::integrate(
        [&](double mu) {
            const ggxalbedo::AB ab = directionalAB(mu, m.r);
            return ggxalbedo::AB{ 2.0 * ab.A * mu, 2.0 * ab.B * mu };
        },
        p, n, kEsTol, err);
    lastR = m.r;
    lastF0 = m.F0;
    last = m.F0 * s.A + s.B;
    return last;
}
/// the diffuse's directional albedo rho (1 - Es(mu)) and its hemispherical rho (1 - Es-bar)
inline double DA(const Material &m, double mu) { return m.rho * (1.0 - Es(m, mu)); }
inline double DAhemi(const Material &m) { return m.rho * (1.0 - EsBar(m)); }

// the BRDF for a light at cosine mi, a viewer at cosine mo, the cosine of their azimuths' difference cd
inline double eval(const Material &m, double mi, double mo, double cd)
{
    if (!(mi > 0.0) || !(mo > 0.0)) return 0.0;
    if (m.lambert) return m.lambertAlbedo / kPi;
    if (m.separable) {
        const double sb = m.specular ? EsBar(m) : 0.0;
        const double a = (m.diffuse ? DAhemi(m) : 0.0) + sb;
        const double ai = (m.diffuse ? DA(m, mi) : 0.0) + sb, ao = (m.diffuse ? DA(m, mo) : 0.0) + sb;
        return ai * ao / (kPi * a);
    }
    const double si = std::sqrt(std::fmax(0.0, 1.0 - mi * mi)), so = std::sqrt(std::fmax(0.0, 1.0 - mo * mo));
    const double c = mi * mo + si * so * cd;                // L.V
    const double vh2 = std::fmin(1.0, std::fmax(0.0, 0.5 * (1.0 + c)));
    const double vh = std::sqrt(vh2);                       // V.H, H = normalize(L + V)
    double f = 0.0;
    if (m.diffuse) f += m.rho / kPi * (1.0 - Es(m, mi)) * (1.0 - Es(m, mo)) / (1.0 - EsBar(m));
    if (m.specular) {
        const double a = std::fmax(m.r * m.r, 0.001), a2 = a * a;
        const double nh = vh > 0.0 ? std::fmin(1.0, (mi + mo) / (2.0 * vh)) : 1.0;
        const double q = (nh * a2 - nh) * nh + 1.0;
        const double D = a2 / (kPi * q * q);
        const double lv = mi * std::sqrt((-mo * a2 + mo) * mo + a2);
        const double ll = mo * std::sqrt((-mi * a2 + mi) * mi + a2);
        const double vis = 0.5 / (lv + ll + 1e-6);
        const double F = m.F0 + std::pow(1.0 - vh, 5.0) * (1.0 - m.F0);
        f += D * vis * F;
    }
    return f;
}
}   // namespace lobe
