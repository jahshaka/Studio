// THE SEALED BOX: six planar walls of one material, emission E, no sky. The transport is solved for the outgoing
// radiance Lo(z, w) of every wall point in every direction, written in the lobe's separable basis (expand.h):
//   Lo(z, w) = E + SUM_k h_k(w) c_k(z),   c_k(x) = INT g_k(w_i) Lin(x, w_i) cos dw_i,   Lin(x, w_i) = Lo(z(x, w_i), -w_i)
// (h_k = q_f(mu) trig(m phi), g_k = lambda_f q_f(mu) trig(m phi) in the wall's own frame). c lives on Gauss nodes of
// panels graded toward the box's edges (the radiosity's corner singularity) and is read anywhere by the panel's
// Lagrange interpolant. The incident integral at x is taken WALL BY WALL in area form,
//   INT over wall W of g(w) Lo(z, -w) cos_x cos_z / r^2 dA_z,
// by composite Gauss rules graded geometrically about x's foot on W's plane (the 1/r^2 peak of an adjacent wall), so
// no integrand crosses an edge of the box. THE FOLD: the box's symmetry (x -> -x, z -> -z, y -> H - y, and the x <-> z
// swap when HX = HZ) maps every wall point and direction onto two patches, the floor's quarter F and the -x wall's
// quarter S; the floor's own diagonal (x <-> z) is NOT imposed and is one of the symmetry checks. --nofold solves the
// six whole walls instead (the other check). The linear system X = b + T X is solved by GMRES.
#pragma once
#include "expand.h"
#include <array>
#include <cstdio>
#include <vector>

namespace box {
struct Scene {
    double HX = 4.0, HZ = 4.0, H = 4.0, E = 0.1;
    lobe::Material mat;
};
struct Wall {
    int axis = 0;
    double plane = 0.0;
    int sign = 1;          // the inward normal = sign x e_axis
    int a = 0, b = 0;      // the in-plane axes
    double a0 = 0, a1 = 0, b0 = 0, b1 = 0;
};
inline std::array<Wall, 6> walls(const Scene &s)
{
    std::array<Wall, 6> w;
    w[0] = { 1, 0.0, +1, 0, 2, -s.HX, s.HX, -s.HZ, s.HZ };    // the floor
    w[1] = { 1, s.H, -1, 0, 2, -s.HX, s.HX, -s.HZ, s.HZ };    // the ceiling
    w[2] = { 0, -s.HX, +1, 2, 1, -s.HZ, s.HZ, 0.0, s.H };     // -x
    w[3] = { 0, s.HX, -1, 2, 1, -s.HZ, s.HZ, 0.0, s.H };      // +x
    w[4] = { 2, -s.HZ, +1, 0, 1, -s.HX, s.HX, 0.0, s.H };     // -z
    w[5] = { 2, s.HZ, -1, 0, 1, -s.HX, s.HX, 0.0, s.H };      // +z
    return w;
}

// one axis of a patch: panels between breakpoints, p Gauss nodes each
struct Axis {
    std::vector<double> brk;
    int p = 6;
    std::vector<double> ref, refW, bary;    // the reference nodes on [-1, 1], their Gauss weights, barycentric weights
    std::vector<double> node, weight;       // every node and its integration weight
    int panels() const { return int(brk.size()) - 1; }
    int n() const { return panels() * p; }
    void init(const std::vector<double> &b, int pp)
    {
        brk = b;
        p = pp;
        quad::gauss(p, -1.0, 1.0, ref, refW);
        bary.assign(p, 1.0);
        for (int j = 0; j < p; ++j)
            for (int k = 0; k < p; ++k)
                if (k != j) bary[j] /= (ref[j] - ref[k]);
        node.clear();
        weight.clear();
        for (int k = 0; k < panels(); ++k) {
            const double c = 0.5 * (brk[k] + brk[k + 1]), h = 0.5 * (brk[k + 1] - brk[k]);
            for (int j = 0; j < p; ++j) {
                node.push_back(c + h * ref[j]);
                weight.push_back(h * refW[j]);
            }
        }
    }
    // the Lagrange weights of x's panel (l[0..p)); returns the panel's first node
    int weights(double x, double *l) const
    {
        int k = 0;
        while (k < panels() - 1 && x > brk[k + 1]) ++k;
        const double c = 0.5 * (brk[k] + brk[k + 1]), h = 0.5 * (brk[k + 1] - brk[k]);
        const double u = (x - c) / h;
        double sum = 0.0;
        for (int j = 0; j < p; ++j) {
            const double d = u - ref[j];
            if (std::fabs(d) < 1e-14) {
                for (int i = 0; i < p; ++i) l[i] = i == j ? 1.0 : 0.0;
                return k * p;
            }
            l[j] = bary[j] / d;
            sum += l[j];
        }
        for (int j = 0; j < p; ++j) l[j] /= sum;
        return k * p;
    }
};

struct Patch {
    int wall = 0;
    Axis A, B;
    double n[3] = { 0, 0, 0 }, t1[3] = { 0, 0, 0 }, t2[3] = { 0, 0, 0 };
    int offset = 0;     // its first node
    int mult = 1;       // the wall area it stands for, as a multiple of its own
};

// the knobs the error bound is demonstrated over
struct Resolution {
    int p = 6;           // nodes a panel
    int grade = 4;       // the halvings toward an edge (panels: grade + 1 a half-axis)
    int ng = 8;          // Gauss points an interval of the incident rule
    double first = 1.0;  // the incident rule's first interval about the foot, in units of the height
    int mMax = 8;        // the lobe's azimuthal orders
    double tol = 1e-4;   // the lobe's eigenvalue cut (of the largest)
};

// a half-axis [0, L] graded toward the edge at L (toEdgeAtHi) or at 0
inline std::vector<double> halfAxis(double L, int grade, bool edgeAtHi)
{
    std::vector<double> b{ 0.0 };
    for (int g = 1; g <= grade; ++g) b.push_back(L * (1.0 - std::ldexp(1.0, -g)));
    b.push_back(L);
    if (!edgeAtHi) {
        std::vector<double> r;
        for (auto it = b.rbegin(); it != b.rend(); ++it) r.push_back(L - *it);
        b = r;
    }
    return b;
}
// a whole axis [lo, hi] graded toward both ends (the unfolded walls)
inline std::vector<double> wholeAxis(double lo, double hi, int grade)
{
    const double L = 0.5 * (hi - lo), c = 0.5 * (hi + lo);
    const std::vector<double> h = halfAxis(L, grade, true);
    std::vector<double> b;
    for (auto it = h.rbegin(); it != h.rend(); ++it) b.push_back(c - *it);
    for (size_t i = 1; i < h.size(); ++i) b.push_back(c + h[i]);
    return b;
}

struct Rule {
    std::vector<double> x, w;
};

struct Solver {
    Scene sc;
    std::array<Wall, 6> W;
    bool fold = true;
    Resolution res;
    const expand::Basis *B = nullptr;
    std::vector<Patch> P;
    int N = 0, K = 0;
    std::vector<double> refG, refGW;     // the incident rule's reference Gauss nodes

    void init(const Scene &s, const expand::Basis &basis, const Resolution &r, bool folded)
    {
        sc = s;
        W = walls(s);
        B = &basis;
        K = basis.K;
        res = r;
        fold = folded;
        quad::gauss(res.ng, -1.0, 1.0, refG, refGW);
        P.clear();
        if (fold) {
            if (std::fabs(s.HX - s.HZ) > 1e-12) { std::fprintf(stderr, "the fold needs HX = HZ\n"); std::exit(2); }
            Patch F;
            F.wall = 0;
            F.A.init(halfAxis(s.HX, res.grade, true), res.p);
            F.B.init(halfAxis(s.HZ, res.grade, true), res.p);
            F.mult = 8;
            Patch S;
            S.wall = 2;
            S.A.init(halfAxis(s.HZ, res.grade, true), res.p);
            S.B.init(halfAxis(0.5 * s.H, res.grade, false), res.p);
            S.mult = 16;
            P = { F, S };
        } else {
            for (int w = 0; w < 6; ++w) {
                Patch Q;
                Q.wall = w;
                Q.A.init(wholeAxis(W[w].a0, W[w].a1, res.grade), res.p);
                Q.B.init(wholeAxis(W[w].b0, W[w].b1, res.grade), res.p);
                P.push_back(Q);
            }
        }
        N = 0;
        for (auto &q : P) {
            const Wall &w = W[q.wall];
            q.n[w.axis] = w.sign;
            q.t1[w.a] = 1.0;
            q.t2[w.b] = 1.0;
            q.offset = N;
            N += q.A.n() * q.B.n();
        }
    }
    // a node's world position
    void nodePos(int pi, int ia, int ib, double *X) const
    {
        const Patch &q = P[pi];
        const Wall &w = W[q.wall];
        X[w.axis] = w.plane;
        X[w.a] = q.A.node[ia];
        X[w.b] = q.B.node[ib];
    }
    // a wall point and a direction -> the patch that holds it, its in-plane coordinates and the direction there
    void map(int w, const double *p, const double *d, int &pi, double &s, double &t, double *dd) const
    {
        double x[3] = { p[0], p[1], p[2] }, v[3] = { d[0], d[1], d[2] };
        if (!fold) {
            pi = w;
            s = x[W[w].a];
            t = x[W[w].b];
            dd[0] = v[0]; dd[1] = v[1]; dd[2] = v[2];
            return;
        }
        if (w == 1) { x[1] = sc.H - x[1]; v[1] = -v[1]; w = 0; }
        if (w == 3) { x[0] = -x[0]; v[0] = -v[0]; w = 2; }
        if (w == 5) { x[2] = -x[2]; v[2] = -v[2]; w = 4; }
        if (w == 4) { std::swap(x[0], x[2]); std::swap(v[0], v[2]); w = 2; }
        if (w == 0) {
            if (x[0] < 0.0) { x[0] = -x[0]; v[0] = -v[0]; }
            if (x[2] < 0.0) { x[2] = -x[2]; v[2] = -v[2]; }
            pi = 0;
            s = x[0];
            t = x[2];
        } else {
            if (x[2] < 0.0) { x[2] = -x[2]; v[2] = -v[2]; }
            if (x[1] > 0.5 * sc.H) { x[1] = sc.H - x[1]; v[1] = -v[1]; }
            pi = 1;
            s = x[2];
            t = x[1];
        }
        dd[0] = v[0]; dd[1] = v[1]; dd[2] = v[2];
    }
    // the incident rule along one wall axis: graded about the foot f by the height h
    void rule(double lo, double hi, double f, double h, Rule &r) const
    {
        std::vector<double> b{ lo, hi };
        f = std::fmin(hi, std::fmax(lo, f));
        if (f > lo && f < hi) b.push_back(f);
        for (double d = res.first * h; d < 2.0 * (hi - lo); d *= 2.0) {
            if (f - d > lo) b.push_back(f - d);
            if (f + d < hi) b.push_back(f + d);
        }
        std::sort(b.begin(), b.end());
        r.x.clear();
        r.w.clear();
        for (size_t k = 0; k + 1 < b.size(); ++k) {
            const double c = 0.5 * (b[k] + b[k + 1]), hh = 0.5 * (b[k + 1] - b[k]);
            if (!(hh > 0.0)) continue;
            for (int j = 0; j < res.ng; ++j) {
                r.x.push_back(c + hh * refG[j]);
                r.w.push_back(hh * refGW[j]);
            }
        }
    }
    static inline void trig(double c1, double s1, int mMax, double *cm, double *sm)
    {
        cm[0] = 1.0;
        sm[0] = 0.0;
        for (int m = 1; m <= mMax; ++m) {
            cm[m] = cm[m - 1] * c1 - sm[m - 1] * s1;
            sm[m] = sm[m - 1] * c1 + cm[m - 1] * s1;
        }
    }
    // THE GATHER at x (on wall wx, the frame n/t1/t2): out[K] = the coefficients c(x); I = the irradiance / pi;
    // Mx = the exitance / pi by the EXACT directional albedo, E + (1/pi) INT Lin A(mu_i) cos dw
    void gather(int wx, const double *X, const double *n, const double *t1, const double *t2, const double *c,
                double *out, double &I, double &Mx, long long *points = nullptr) const
    {
        const int mMax = res.mMax;
        std::vector<double> qi(B->nf), qo(B->nf), cz(K), la(16), lb(16);
        double cmi[64], smi[64], cmo[64], smo[64];
        for (int k = 0; k < K; ++k) out[k] = 0.0;
        I = 0.0;
        double Mex = 0.0;
        Rule ra, rb;
        long long np = 0;
        for (int w = 0; w < 6; ++w) {
            if (w == wx) continue;
            const Wall &Wl = W[w];
            const double h = std::fmax(1e-9, std::fabs(X[Wl.axis] - Wl.plane));
            rule(Wl.a0, Wl.a1, X[Wl.a], h, ra);
            rule(Wl.b0, Wl.b1, X[Wl.b], h, rb);
            for (size_t i = 0; i < ra.x.size(); ++i)
                for (size_t j = 0; j < rb.x.size(); ++j) {
                    double z[3];
                    z[Wl.axis] = Wl.plane;
                    z[Wl.a] = ra.x[i];
                    z[Wl.b] = rb.x[j];
                    double d[3] = { z[0] - X[0], z[1] - X[1], z[2] - X[2] };
                    const double r2 = d[0] * d[0] + d[1] * d[1] + d[2] * d[2], r = std::sqrt(r2);
                    d[0] /= r; d[1] /= r; d[2] /= r;
                    const double mux = d[0] * n[0] + d[1] * n[1] + d[2] * n[2];
                    const double muz = -d[Wl.axis] * Wl.sign;
                    if (!(mux > 0.0) || !(muz > 0.0)) continue;
                    ++np;
                    const double wgt = ra.w[i] * rb.w[j] * mux * muz / r2;
                    // the radiance z sends toward x
                    const double md[3] = { -d[0], -d[1], -d[2] };
                    int pi;
                    double s, t, dd[3];
                    map(w, z, md, pi, s, t, dd);
                    const Patch &q = P[pi];
                    const double muo = std::fmin(1.0, dd[0] * q.n[0] + dd[1] * q.n[1] + dd[2] * q.n[2]);
                    const double so = std::sqrt(std::fmax(0.0, 1.0 - muo * muo));
                    double co1 = 1.0, so1 = 0.0;
                    if (so > 1e-12) {
                        co1 = (dd[0] * q.t1[0] + dd[1] * q.t1[1] + dd[2] * q.t1[2]) / so;
                        so1 = (dd[0] * q.t2[0] + dd[1] * q.t2[1] + dd[2] * q.t2[2]) / so;
                    }
                    trig(co1, so1, mMax, cmo, smo);
                    B->eval(muo, qo.data());
                    const int ia0 = q.A.weights(s, la.data()), ib0 = q.B.weights(t, lb.data());
                    const int nb = q.B.n(), p = res.p;
                    for (int k = 0; k < K; ++k) cz[k] = 0.0;
                    for (int a = 0; a < p; ++a)
                        for (int bb = 0; bb < p; ++bb) {
                            const double wab = la[a] * lb[bb];
                            const double *cn = c + size_t(q.offset + (ia0 + a) * nb + (ib0 + bb)) * K;
                            for (int k = 0; k < K; ++k) cz[k] += wab * cn[k];
                        }
                    double Lo = sc.E;
                    for (int k = 0; k < K; ++k) {
                        const int f = B->kFun[k], m = B->m[f];
                        Lo += qo[f] * (B->kTrig[k] ? smo[m] : cmo[m]) * cz[k];
                    }
                    // what x gathers of it
                    const double si = std::sqrt(std::fmax(0.0, 1.0 - mux * mux));
                    double ci1 = 1.0, si1 = 0.0;
                    if (si > 1e-12) {
                        ci1 = (d[0] * t1[0] + d[1] * t1[1] + d[2] * t1[2]) / si;
                        si1 = (d[0] * t2[0] + d[1] * t2[1] + d[2] * t2[2]) / si;
                    }
                    trig(ci1, si1, mMax, cmi, smi);
                    B->eval(mux, qi.data());
                    const double wl = wgt * Lo;
                    for (int k = 0; k < K; ++k) {
                        const int f = B->kFun[k], m = B->m[f];
                        out[k] += wl * B->lambda[f] * qi[f] * (B->kTrig[k] ? smi[m] : cmi[m]);
                    }
                    I += wl;
                    Mex += wl * B->evalAlbedo(mux);
                }
        }
        I /= lobe::kPi;
        Mx = sc.E + Mex / lobe::kPi;
        if (points) *points += np;
    }
    // F(c): the gather at every node
    void apply(const std::vector<double> &c, std::vector<double> &out, std::vector<double> *I = nullptr,
               std::vector<double> *M = nullptr, long long *points = nullptr) const
    {
        out.assign(size_t(N) * K, 0.0);
        if (I) I->assign(N, 0.0);
        if (M) M->assign(N, 0.0);
        long long np = 0;
        for (int pi = 0; pi < int(P.size()); ++pi) {
            const Patch &q = P[pi];
            const int na = q.A.n(), nb = q.B.n();
#pragma omp parallel for schedule(dynamic) collapse(2) reduction(+ : np)
            for (int ia = 0; ia < na; ++ia)
                for (int ib = 0; ib < nb; ++ib) {
                    double X[3];
                    nodePos(pi, ia, ib, X);
                    const int node = q.offset + ia * nb + ib;
                    double Ii, Mi;
                    gather(q.wall, X, q.n, q.t1, q.t2, c.data(), &out[size_t(node) * K], Ii, Mi, &np);
                    if (I) (*I)[node] = Ii;
                    if (M) (*M)[node] = Mi;
                }
        }
        if (points) *points = np;
    }
    // GMRES on (I - T) c = b, T c = F(c) - b
    int solve(std::vector<double> &c, double rtol, int maxIt, bool quiet) const
    {
        const size_t n = size_t(N) * K;
        std::vector<double> zero(n, 0.0), b;
        apply(zero, b);
        const auto A = [&](const std::vector<double> &x, std::vector<double> &y) {
            std::vector<double> f;
            apply(x, f);
            y.resize(n);
            for (size_t i = 0; i < n; ++i) y[i] = x[i] - (f[i] - b[i]);
        };
        const auto dot = [&](const std::vector<double> &x, const std::vector<double> &y) {
            double s = 0.0;
            for (size_t i = 0; i < n; ++i) s += x[i] * y[i];
            return s;
        };
        c.assign(n, 0.0);
        const double bn = std::sqrt(dot(b, b));
        const int m = maxIt;
        std::vector<std::vector<double>> V(m + 1, std::vector<double>(n));
        std::vector<std::vector<double>> Hh(m + 1, std::vector<double>(m, 0.0));
        std::vector<double> cs(m), sn(m), g(m + 1, 0.0);
        std::vector<double> r(n), w;
        A(c, w);
        for (size_t i = 0; i < n; ++i) r[i] = b[i] - w[i];
        double beta = std::sqrt(dot(r, r));
        for (size_t i = 0; i < n; ++i) V[0][i] = r[i] / beta;
        g[0] = beta;
        int it = 0;
        for (; it < m; ++it) {
            A(V[it], w);
            for (int j = 0; j <= it; ++j) {
                Hh[j][it] = dot(w, V[j]);
                for (size_t i = 0; i < n; ++i) w[i] -= Hh[j][it] * V[j][i];
            }
            Hh[it + 1][it] = std::sqrt(dot(w, w));
            for (size_t i = 0; i < n; ++i) V[it + 1][i] = w[i] / Hh[it + 1][it];
            for (int j = 0; j < it; ++j) {
                const double t = cs[j] * Hh[j][it] + sn[j] * Hh[j + 1][it];
                Hh[j + 1][it] = -sn[j] * Hh[j][it] + cs[j] * Hh[j + 1][it];
                Hh[j][it] = t;
            }
            const double den = std::hypot(Hh[it][it], Hh[it + 1][it]);
            cs[it] = Hh[it][it] / den;
            sn[it] = Hh[it + 1][it] / den;
            Hh[it][it] = den;
            Hh[it + 1][it] = 0.0;
            g[it + 1] = -sn[it] * g[it];
            g[it] = cs[it] * g[it];
            if (!quiet) std::printf("      GMRES %2d: residual %.3e\n", it + 1, std::fabs(g[it + 1]) / bn);
            std::fflush(stdout);
            if (std::fabs(g[it + 1]) / bn < rtol) { ++it; break; }
        }
        std::vector<double> y(it, 0.0);
        for (int j = it - 1; j >= 0; --j) {
            double s = g[j];
            for (int k = j + 1; k < it; ++k) s -= Hh[j][k] * y[k];
            y[j] = s / Hh[j][j];
        }
        for (int j = 0; j < it; ++j)
            for (size_t i = 0; i < n; ++i) c[i] += y[j] * V[j][i];
        return it;
    }
};
}   // namespace box
