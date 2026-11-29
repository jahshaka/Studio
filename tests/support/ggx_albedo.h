// THE SPECULAR LOBE'S DIRECTIONAL ALBEDO, CONVERGED (MATERIAL-ENERGY-1 stage 3a, the lead's P7): the instrument that
// GENERATES the shipped table (tests/support/spec_albedo_table.cpp -> irisgl PhotonSpecularAlbedo.h) and that
// engine.lobe_energy's L1 holds the table's read against. ONE source for both (the lead's call 5).
//
// THE LOBE: HlmsPbs's BRDF_Default specular (200.BRDFs_piece_ps.any; JahBrdf's jahSpecularLobe states it): GGX D with
// alpha = max( r^2, 0.001 ) (the pixel's clamp), the height-correlated Smith visibility, Schlick's Fresnel on V.H;
// E( v ) = F0 A( v, r ) + B( v, r ), A the ( 1 - Fc ) part, B the Fc part, Fc = ( 1 - V.H )^5; the view cosine floored
// at 1e-3 (the table's node v = 0 is that limit).
//
// WHY A NEW INSTRUMENT: enginetest::ggxSpecularAlbedo's stratified half-vector grid converges only as about 1 / sqrt( n )
// at grazing views with F0 -> 1 (its n 1024 / 2048 / 4096 still move by 1e-3 at r 0.1, v 0.0156:
// spikes/material-energy-1/stage1/l1_reference_convergence.txt) - the lit region's edge (L below the horizon) cuts its
// cells. HERE THE EDGE IS SOLVED, NOT SAMPLED. With V = ( sv, 0, v ) and the half vector drawn by D( h ) cos( h ) - u
// uniform, cos^2 th_h = ( 1 - u ) / ( 1 + ( a^2 - 1 ) u ), so that D cos dw_h = du dphi / 2 pi and the D cancels from
// f cos_l / pdf - the light L = 2 ( V.H ) H - V is above the surface iff
//     V.H > v / ( 2 cos th_h ),   V.H = sv sin th_h cos phi + v cos th_h,
// which holds iff cos phi > c( u ) = ( v / ( 2 cos th_h ) - v cos th_h ) / ( sv sin th_h ) (V.H > 0 follows). The
// lobe is even in phi, so
//     E = ( 1 / pi ) int_0^1 du int_0^phiMax( u ) w( u, phi ) dphi,   phiMax = acos( clamp( c ) ),
//     w = Vis cos_l 4 ( V.H ) / cos th_h = 2 ( V.H ) cos_l / ( cos th_h ( lv + ll ) ),
// smooth on each inner interval. Both integrals by GLOBALLY adaptive Gauss-Kronrod 7-15 (the part with the largest
// | K15 - G7 | is split until their sum is under the tolerance), from PANELS at the lobe's known scales: in u, cos th_h
// leaves 1 where 1 - u ~ a^2 (panels at 1 - a^2 4^k); in phi, the visibility's edge, where L's cosine falls through
// alpha toward 0 at phiMax (panels where it is a 4^k) - an adaptive rule steps over a feature narrower than its first
// panel. The inner tolerance is a tenth of the outer, so the inner results' own error is no noise the outer chases.
// Its convergence is the caller's to state: one tolerance against a tighter one (the generator prints it, and an
// independent direct quadrature over L where the lobe is smooth).
#pragma once

#include <algorithm>
#include <cmath>
#include <queue>
#include <vector>

namespace ggxalbedo {

constexpr double kPi = 3.14159265358979323846;

struct AB {
    double A = 0.0, B = 0.0;
};

/// The integral over [ p[ 0 ], p[ n - 1 ] ] of a two-valued integrand from the panels p (sorted), globally adaptive
/// Gauss-Kronrod 7-15: `err` returns the summed estimate (over `tol` only if `maxParts` stopped it).
template <class F>
AB integrate(const F &f, const double *p, int n, double tol, double &err, int maxParts = 20000)
{
    static const double xk[8] = { 0.991455371120812639, 0.949107912342758525, 0.864864423359769073, 0.741531185599394440,
                                  0.586087235467691130, 0.405845151377397167, 0.207784955007898468, 0.0 };
    static const double wk[8] = { 0.022935322010529225, 0.063092092629978553, 0.104790010322250184, 0.140653259715525919,
                                  0.169004726639267903, 0.190350578064785410, 0.204432940075298892, 0.209482141084727828 };
    static const double wg[4] = { 0.129484966168869693, 0.279705391489276668, 0.381830050505118945, 0.417959183673469388 };
    struct Part {
        double a, b, A, B, err;
        bool operator<(const Part &o) const { return err < o.err; }
    };
    auto rule = [&](double a, double b) {
        const double c = 0.5 * (a + b), h = 0.5 * (b - a);
        const AB fc = f(c);
        double kA = wk[7] * fc.A, kB = wk[7] * fc.B, gA = wg[3] * fc.A, gB = wg[3] * fc.B;
        for (int i = 0; i < 7; ++i) {
            const AB f1 = f(c - h * xk[i]), f2 = f(c + h * xk[i]);
            kA += wk[i] * (f1.A + f2.A);
            kB += wk[i] * (f1.B + f2.B);
            if (i % 2 == 1) {   // the Gauss nodes are the odd Kronrod ones
                gA += wg[i / 2] * (f1.A + f2.A);
                gB += wg[i / 2] * (f1.B + f2.B);
            }
        }
        return Part{ a, b, kA * h, kB * h, std::max(std::fabs(kA - gA) * h, std::fabs(kB - gB) * h) };
    };
    std::priority_queue<Part> parts;
    err = 0.0;
    for (int k = 0; k + 1 < n; ++k)
        if (p[k + 1] > p[k]) {
            const Part q = rule(p[k], p[k + 1]);
            err += q.err;
            parts.push(q);
        }
    while (err > tol && int(parts.size()) < maxParts) {
        const Part w = parts.top();
        parts.pop();
        const double m = 0.5 * (w.a + w.b);
        if (!(m > w.a && m < w.b)) {   // the double cannot split it further: keep it as it is
            parts.push(w);
            break;
        }
        const Part l = rule(w.a, m), r = rule(m, w.b);
        err += l.err + r.err - w.err;
        parts.push(l);
        parts.push(r);
    }
    AB s;
    err = 0.0;
    while (!parts.empty()) {
        s.A += parts.top().A;
        s.B += parts.top().B;
        err += parts.top().err;
        parts.pop();
    }
    return s;
}

/// A( v, r ) and B( v, r ), the summed error estimate under `tol` (`err` returns it; see the header).
inline AB directional(double v, double r, double tol, double &err)
{
    v = std::min(1.0, std::max(1e-3, v));
    const double a = std::max(r * r, 1e-3), a2 = a * a;
    const double sv = std::sqrt(std::max(0.0, 1.0 - v * v));
    const double kv = std::sqrt(v * v * (1.0 - a2) + a2);
    double innerWorst = 0.0;
    auto overU = [&](double u) -> AB {
        const double c2 = (1.0 - u) / (1.0 + (a2 - 1.0) * u);
        const double ch = std::sqrt(c2), sh = std::sqrt(std::max(0.0, 1.0 - c2));
        if (!(ch > 0.0)) return {};
        const double ss = sv * sh;
        // cos phi at which L's cosine is lz: V.H = ( lz + v ) / ( 2 cos th_h )
        auto cosAt = [&](double lz) { return ((lz + v) / (2.0 * ch) - v * ch) / ss; };
        double phiMax;
        if (!(ss > 0.0)) {
            phiMax = (v * ch > v / (2.0 * ch)) ? kPi : 0.0;
        } else {
            const double c = cosAt(0.0);
            phiMax = c <= -1.0 ? kPi : (c >= 1.0 ? 0.0 : std::acos(c));
        }
        if (!(phiMax > 0.0)) return {};
        auto overPhi = [&](double ph) -> AB {
            const double vh = ss * std::cos(ph) + v * ch;
            const double lz = 2.0 * vh * ch - v;
            if (!(lz > 0.0) || !(vh > 0.0)) return {};
            const double lv = lz * kv, ll = v * std::sqrt(lz * lz * (1.0 - a2) + a2);
            const double w = 2.0 * vh * lz / (ch * (lv + ll));
            const double fc = std::pow(1.0 - std::min(1.0, vh), 5.0);
            return { w * (1.0 - fc), w * fc };
        };
        double p[24];
        int n = 0;
        p[n++] = 0.0;
        if (ss > 0.0)
            for (int k = 8; k >= -6; --k) {   // lz = a 4^k, from the largest down: phi rises toward phiMax
                const double c = cosAt(a * std::pow(4.0, k));
                if (c > -1.0 && c < 1.0) {
                    const double ph = std::acos(c);
                    if (ph > p[n - 1] && ph < phiMax) p[n++] = ph;
                }
            }
        p[n++] = phiMax;
        double e = 0.0;
        const AB s = integrate(overPhi, p, n, 0.1 * tol, e);
        innerWorst = std::max(innerWorst, e);
        return s;
    };
    double p[48];
    int n = 0;
    p[n++] = 0.0;
    for (int k = 12; k >= -16; --k) {   // 1 - u = a^2 4^k, rising toward 1
        const double u = 1.0 - a2 * std::pow(4.0, k);
        if (u > p[n - 1] && u < 1.0) p[n++] = u;
    }
    p[n++] = 1.0;
    double outer = 0.0;
    const AB e = integrate(overU, p, n, tol, outer);
    err = (outer + innerWorst) / kPi;   // the inner error integrates over u in [ 0, 1 ] to at most its worst
    return { e.A / kPi, e.B / kPi };
}

}   // namespace ggxalbedo
