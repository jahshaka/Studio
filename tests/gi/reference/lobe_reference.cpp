// GATHER-TRUTH-1 stage 0: THE LOBE-TRUE REFERENCE for the closed scenes (gi.feedback_closed_box's box and pair,
// gi.bounce_series' room). CPU only; run by hand (run.sh), never a row. The method and its bound: box.h, pair.h, expand.h.
#include "lobe.h"
#include "quad.h"
#include "pair.h"
#include "box.h"
#include "ref_cells.h"
#include <chrono>
#include <map>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <tuple>
#include <vector>

// AN INDEPENDENT CHECK of the pair's Nystrom solve: a Monte Carlo walk of the same transport. By the symmetry a path
// state is (the sphere, the exit cosine toward the previous vertex); the next incident direction is drawn by the cosine
// (mu = sqrt(u)) at a uniform azimuth relative to the exit's, weighted pi f; its chord gives the next sphere and exit
// cosine analytically. M_k = (1/pi) INT Lo mo dwo: the first exit cosine is drawn by the cosine too.
#include <omp.h>
#include <random>
static void pairMonteCarlo(const pair::Scene &sc, long long paths, double &M1, double &M2, double &s1, double &s2)
{
    const double q = sc.r1 / sc.r2, mc = std::sqrt(1.0 - q * q);
    double acc[2] = { 0, 0 }, acc2[2] = { 0, 0 };
    for (int k = 0; k < 2; ++k) {
        double a = 0, a2 = 0;
#pragma omp parallel reduction(+ : a, a2)
        {
            std::mt19937_64 rng(1234567ull + 7919ull * (unsigned long long)omp_get_thread_num() + 104729ull * k);
            std::uniform_real_distribution<double> U(0.0, 1.0);
#pragma omp for schedule(static)
            for (long long p = 0; p < paths; ++p) {
                int s = k;                                   // 0 the inner, 1 the outer
                double mo = std::sqrt(U(rng)), thr = 1.0, val = 0.0;
                for (int b = 0; b < 400; ++b) {
                    val += thr * (s == 0 ? sc.E1 : sc.E2);
                    const double mi = std::sqrt(U(rng)), cd = std::cos(2.0 * lobe::kPi * U(rng));
                    thr *= lobe::kPi * lobe::eval(s == 0 ? sc.m1 : sc.m2, mi, mo, cd);
                    if (thr < 0.05) {                         // Russian roulette, unbiased
                        if (U(rng) > thr / 0.05) break;
                        thr = 0.05;
                    }
                    if (s == 0) { mo = std::sqrt(1.0 - q * q * (1.0 - mi * mi)); s = 1; }
                    else if (mi > mc) { mo = std::sqrt(std::fmax(0.0, 1.0 - (1.0 - mi * mi) / (q * q))); s = 0; }
                    else { mo = mi; }
                }
                a += val;
                a2 += val * val;
            }
        }
        acc[k] = a / paths;
        acc2[k] = std::sqrt(std::fmax(0.0, a2 / paths - acc[k] * acc[k]) / paths);
    }
    M1 = acc[0]; M2 = acc[1]; s1 = acc2[0]; s2 = acc2[1];
}

static int runPair(int argc, char **argv)
{
    pair::Scene sc;
    sc.m1.rho = 0.9;
    sc.m2.rho = 0.98;
    // the scene's inner: --r1 <m> --E1 <radiance> (GATHER-TRUTH-1 stage 4: the small pair r1 0.1, E1 10); the outer's
    // albedo --rho2 (the small pair's 0.9: its operator's radius 0.902, the fewest door passes its law needs); --row its row
    std::string row = "gi.feedback_facing_pair";
    for (int i = 1; i + 1 < argc; ++i) {
        if (std::string(argv[i]) == "--r1") sc.r1 = std::atof(argv[i + 1]);
        if (std::string(argv[i]) == "--E1") sc.E1 = std::atof(argv[i + 1]);
        if (std::string(argv[i]) == "--rho2") sc.m2.rho = std::atof(argv[i + 1]);
        if (std::string(argv[i]) == "--row") row = argv[i + 1];
    }
    const double aRow1 = quad::rowLobe(sc.m1.rho), aRow2 = quad::rowLobe(sc.m2.rho);
    // the inner's view factor from the outer, F21 = (r1 / r2)^2 (the Lambertian check's)
    const double q2 = (sc.r1 / sc.r2) * (sc.r1 / sc.r2);
    const double L2c = aRow2 * q2 * sc.E1 / (1.0 - aRow2 * (1.0 - q2) - aRow1 * aRow2 * q2), L1c = sc.E1 + aRow1 * L2c;
    std::printf("the row's a': a1 %.7f a2 %.7f; the Lambertian closed form L1 %.7f L2 %.7f\n", aRow1, aRow2, L1c, L2c);
    // the exact a' of the lobe (by Gauss)
    {
        std::vector<double> x, w;
        quad::gauss(96, 0.0, 1.0, x, w);
        double h1 = 0, h2 = 0;
        for (int i = 0; i < 96; ++i) {
            h1 += 2.0 * w[i] * x[i] * quad::albedo(sc.m1, x[i]);
            h2 += 2.0 * w[i] * x[i] * quad::albedo(sc.m2, x[i]);
        }
        std::printf("the lobe's exact a' (Gauss 96 x 2 panels x 512 phi): a1 %.7f a2 %.7f\n", h1, h2);
    }
    // THE LAMBERTIAN LIMIT
    {
        pair::Scene l = sc;
        l.m1.lambert = l.m2.lambert = true;
        l.m1.lambertAlbedo = aRow1;
        l.m2.lambertAlbedo = aRow2;
        const pair::Result r = pair::solve(l, 64, 64);
        std::printf("CHECK lambert limit: M1 %.8f (%+.2e rel)  M2 %.8f (%+.2e rel)  energy (abs-emit)/emit %+.2e\n", r.M1,
                    r.M1 / L1c - 1.0, r.M2, r.M2 / L2c - 1.0, r.absorbed / r.emitted - 1.0);
    }
    {
        pair::Scene l = sc;
        l.m1.separable = l.m2.separable = true;
        const pair::Result r = pair::solve(l, 96, 64);
        std::printf("the audit's SEPARABLE lobe, solved exactly: M1 %.9f (%+.4f %%)  M2 %.9f (%+.4f %%)\n", r.M1,
                    100 * (r.M1 / L1c - 1), r.M2, 100 * (r.M2 / L2c - 1));
    }
    for (int n : { 24, 48, 96 })
        for (int nphi : { 256, 512 }) {
            const pair::Result r = pair::solve(sc, n, nphi);
            std::printf("lobe n %3d nphi %3d: M1 %.9f (%+.4f %%)  M2 %.9f (%+.4f %%)  energy %+.2e  Lo1(1) %.6f Lo1(0) %.6f "
                        "Lo2(1) %.6f Lo2(0) %.6f\n", n, nphi, r.M1, 100 * (r.M1 / L1c - 1), r.M2, 100 * (r.M2 / L2c - 1),
                        r.absorbed / r.emitted - 1.0, r.LoNormal1, r.LoGrazing1, r.LoNormal2, r.LoGrazing2);
        }
    // the data file: --out <file> --sha <sha>
    std::string outPath, sha = "unset";
    for (int i = 1; i + 1 < argc; ++i) {
        if (std::string(argv[i]) == "--out") outPath = argv[i + 1];
        if (std::string(argv[i]) == "--sha") sha = argv[i + 1];
    }
    if (!outPath.empty()) {
        const pair::Result r = pair::solve(sc, 96, 512), c = pair::solve(sc, 24, 256);
        const double b1 = std::fabs(r.M1 - c.M1), b2 = std::fabs(r.M2 - c.M2);
        FILE *fp = std::fopen(outPath.c_str(), "w");
        std::fprintf(fp, "# GATHER-TRUTH-1 stage 0: THE LOBE-TRUE REFERENCE - gi.feedback_closed_box part pair (%s)\n", row.c_str());
        std::fprintf(fp, "# generator: tests/gi/reference/ (lobe_reference.cpp lobe.h quad.h expand.h box.h pair.h linalg.h ref_cells.h; irisgl/lab/ggx_albedo.h), sources sha256 %s; "
                         "run.sh writes this file\n", sha.c_str());
        std::fprintf(fp, "# scene: concentric spheres, the inner r1 %.3f m (faces outward) E1 %.4f albedo %.3f, the outer r2 %.3f m (faces "
                         "inward) E2 %.4f albedo %.3f; roughness 1, F0 0.04, metalness 0; nothing else (ideal spheres: the row's "
                         "96 x 48 meshes are not modelled)\n", sc.r1, sc.E1, sc.m1.rho, sc.r2, sc.E2, sc.m2.rho);
        std::fprintf(fp, "# THE LOBE: HlmsPbs BRDF_Default (lobe.h). THE QUANTITY: M = the exitance / pi of each sphere, uniform on it by "
                         "the symmetry. THE METHOD: Lo(mu) on each sphere by Nystrom in the exit cosine (pair.h), n 96, 512 azimuths.\n");
        std::fprintf(fp, "# the bound: |M(n 96, 512) - M(n 24, 256)| (the solve is converged to 1e-9; for the base pair an independent Monte Carlo of 2e8 "
                         "paths agrees within 1.4 sigma, sigma 1.1e-5 / 8e-5 relative)\n");
        std::fprintf(fp, "# the row's a' %.8f / %.8f; the Lambertian closed form L1 %.8f L2 %.8f; the reference %+.4f %% / %+.4f %% of it\n",
                     aRow1, aRow2, L1c, L2c, 100 * (r.M1 / L1c - 1), 100 * (r.M2 / L2c - 1));
        std::fprintf(fp, "# columns: surface (0 the inner, 1 the outer: the row's Reading::surface) M bound\n");
        std::fprintf(fp, "0 %.9f %.2e\n1 %.9f %.2e\n", r.M1, b1, r.M2, b2);
        std::fclose(fp);
        std::printf("wrote %s\n", outPath.c_str());
    }
    if (argc > 1 && std::string(argv[1]) == "mc") {
        const long long paths = argc > 2 ? std::atoll(argv[2]) : 20000000ll;
        double M1, M2, s1, s2;
        pair::Scene t = sc;   // (the paths draw fresh cosines: Es from the cosine table, its error printed)
        t.m1.tabulated = t.m2.tabulated = true;
        std::printf("CHECK the cosine table at roughness %.2f: %d nodes, its largest error %.2e (A and B at every midpoint)\n",
                    sc.m1.r, lobe::EsTable::kTableNodes, lobe::esTable(sc.m1.r).err);
        pairMonteCarlo(t, paths, M1, M2, s1, s2);
        const pair::Result r = pair::solve(sc, 96, 512);
        std::printf("CHECK Monte Carlo (%lld paths a sphere): M1 %.7f +- %.7f (Nystrom %.7f: %+.2f sigma)  M2 %.7f +- %.7f "
                    "(Nystrom %.7f: %+.2f sigma)\n", paths, M1, s1, r.M1, (M1 - r.M1) / s1, M2, s2, r.M2, (M2 - r.M2) / s2);
    }
    return 0;
}

// THE BOX: options --rho --E --p --grade --ng --first --mmax --tol --nofold --lambert --cells C1,C2 --out file
static int runBox(int argc, char **argv)
{
    std::map<std::string, std::string> o;
    for (int i = 1; i < argc; ++i) {
        std::string k = argv[i];
        if (k.rfind("--", 0) != 0) continue;
        k = k.substr(2);
        if (k == "nofold" || k == "lambert" || k == "quiet" || k == "separable") o[k] = "1";
        else if (i + 1 < argc) o[k] = argv[++i];
    }
    const auto num = [&](const char *k, double d) { return o.count(k) ? std::atof(o[k].c_str()) : d; };
    box::Scene sc;
    sc.E = num("E", 0.1);
    sc.mat.rho = num("rho", 0.9);
    box::Resolution res;
    res.p = int(num("p", 6));
    res.grade = int(num("grade", 4));
    res.ng = int(num("ng", 8));
    res.first = num("first", 1.0);
    res.mMax = int(num("mmax", 8));
    res.tol = num("tol", 1e-4);
    const bool fold = !o.count("nofold"), quiet = o.count("quiet") > 0;
    const double aRow = quad::rowLobe(sc.mat.rho);
    if (o.count("lambert")) {
        sc.mat.lambert = true;
        sc.mat.lambertAlbedo = aRow;
        res.mMax = 0;
    }
    if (o.count("separable")) {
        sc.mat.separable = true;
        res.mMax = 0;
    }
    const double Lstar = sc.E / (1.0 - aRow);
    std::printf("THE BOX 8 x 4 x 8: E %.4f rho %.4f roughness %.2f F0 %.3f%s; the row's a' %.7f, L* = E / (1 - a') = %.7f\n", sc.E,
                sc.mat.rho, sc.mat.r, sc.mat.F0, sc.mat.lambert ? " (THE LAMBERTIAN LIMIT: f = a' / pi)" : sc.mat.separable ? " (THE AUDIT's SEPARABLE LOBE)" : "", aRow, Lstar);
    std::printf("resolution: p %d grade %d ng %d first %.3f mMax %d tol %.1e fold %d\n", res.p, res.grade, res.ng, res.first,
                res.mMax, res.tol, fold ? 1 : 0);
    const auto t0 = std::chrono::steady_clock::now();
    const expand::Basis basis = expand::build(sc.mat, res.mMax, res.tol, 96, 2049, 512, false);
    box::Solver S;
    S.init(sc, basis, res, fold);
    std::printf("   nodes %d x coefficients %d = %d unknowns\n", S.N, S.K, S.N * S.K);
    std::vector<double> c;
    const int its = S.solve(c, 1e-11, 60, quiet);
    std::vector<double> f, In, Mn;
    long long pts = 0;
    S.apply(c, f, &In, &Mn, &pts);
    double fix = 0.0, cn = 0.0;
    for (size_t i = 0; i < c.size(); ++i) { fix = std::fmax(fix, std::fabs(f[i] - c[i])); cn = std::fmax(cn, std::fabs(c[i])); }
    const auto t1 = std::chrono::steady_clock::now();
    std::printf("   GMRES %d iterations; the fixed point's residual |F(c) - c| %.2e of max|c| %.2e; %lld incident points a "
                "pass; %.1f s\n", its, fix, cn, pts, std::chrono::duration<double>(t1 - t0).count());
    // ENERGY: emitted = pi E x the walls' area; absorbed = INT pi (I - (M - E)) dA, over the nodes' Gauss weights
    {
        double em = 0.0, ab = 0.0, area = 0.0;
        for (const auto &q : S.P) {
            const int na = q.A.n(), nb = q.B.n();
            for (int ia = 0; ia < na; ++ia)
                for (int ib = 0; ib < nb; ++ib) {
                    const int node = q.offset + ia * nb + ib;
                    const double dA = q.mult * q.A.weight[ia] * q.B.weight[ib];
                    area += dA;
                    em += lobe::kPi * sc.E * dA;
                    ab += lobe::kPi * (In[node] - (Mn[node] - sc.E)) * dA;
                }
        }
        std::printf("CHECK energy: area %.6f m^2, emitted %.8f, absorbed %.8f: (absorbed - emitted) / emitted %+.2e\n", area,
                    em, ab, ab / em - 1.0);
    }
    // THE COMPARED CELLS (the row's read, test_gi_feedback_closed_box.cpp:156-192): cell k of a world-anchored grid of size
    // C is [kC, (k+1)C); the floor's (and the ceiling's) at |x|, |z| <= HX - 1 of the centre, the walls' at |t| <= HX - 1,
    // 1 <= y <= H - 1. By the symmetry the tables hold the folded quarter: the floor's (kx, kz) for kx, kz >= 0 and a
    // wall's (kt, ky), kt >= 0 the along-wall cell of |t|, ky the height's. M = the exitance / pi averaged over the cell's
    // face by 2 x 2 Gauss points (the centroid's value printed beside).
    std::vector<double> cells;
    {
        std::string cl = o.count("cells") ? o["cells"] : "0.078125";
        size_t a = 0;
        while (a < cl.size()) {
            size_t b = cl.find(',', a);
            if (b == std::string::npos) b = cl.size();
            cells.push_back(std::atof(cl.substr(a, b - a).c_str()));
            a = b + 1;
        }
    }
    const double g2 = 0.5 / std::sqrt(3.0);
    const auto Mat = [&](int w, double u, double v) {
        const box::Wall &Wl = S.W[w];
        double X[3], n[3] = { 0, 0, 0 }, t1[3] = { 0, 0, 0 }, t2[3] = { 0, 0, 0 };
        X[Wl.axis] = Wl.plane;
        X[Wl.a] = u;
        X[Wl.b] = v;
        n[Wl.axis] = Wl.sign;
        t1[Wl.a] = 1.0;
        t2[Wl.b] = 1.0;
        std::vector<double> out(S.K);
        double I, M;
        S.gather(w, X, n, t1, t2, c.data(), out.data(), I, M);
        return M;
    };
    FILE *fp = o.count("out") ? std::fopen(o["out"].c_str(), "w") : nullptr;
    if (fp) {
        std::fprintf(fp, "# lobe_reference box: E %.6f rho %.6f roughness %.3f F0 %.3f lambert %d\n", sc.E, sc.mat.rho, sc.mat.r,
                     sc.mat.F0, sc.mat.lambert ? 1 : 0);
        std::fprintf(fp, "# resolution p %d grade %d ng %d first %.4f mMax %d tol %.2e fold %d; nodes %d, coefficients %d\n",
                     res.p, res.grade, res.ng, res.first, res.mMax, res.tol, fold ? 1 : 0, S.N, S.K);
        std::fprintf(fp, "# the row's a' %.8f, L* %.8f\n", aRow, Lstar);
    }
    for (double C : cells) {
        const int nIn = int(std::floor((sc.HX - 1.0) / C - 0.5)) + 1;          // kx = 0 .. nIn-1: (k + 0.5) C <= HX - 1
        int ky0 = int(std::ceil(1.0 / C - 0.5)), ky1 = int(std::floor((sc.H - 1.0) / C - 0.5));
        struct Cell { int w, k1, k2; double M, Mc; };
        std::vector<Cell> list;
        for (int i = 0; i < nIn; ++i)
            for (int k = 0; k < nIn; ++k) list.push_back({ 0, i, k, 0, 0 });
        for (int i = 0; i < nIn; ++i)
            for (int j = ky0; j <= ky1; ++j) list.push_back({ 2, i, j, 0, 0 });
#pragma omp parallel for schedule(dynamic)
        for (int e = 0; e < int(list.size()); ++e) {
            Cell &L = list[e];
            // the floor's cell (x, z) at (k1, k2); the -x wall's (z, y) at (k1, k2)
            const double u0 = (L.k1 + 0.5) * C, v0 = (L.k2 + 0.5) * C;
            double s = 0.0;
            for (int a = -1; a <= 1; a += 2)
                for (int b = -1; b <= 1; b += 2) s += 0.25 * Mat(L.w, u0 + a * g2 * C, v0 + b * g2 * C);
            L.M = s;
            L.Mc = Mat(L.w, u0, v0);
        }
        double lo = 1e30, hi = -1e30, mean = 0.0, cen = 0.0, wsum = 0.0;
        for (const Cell &L : list) {
            const double wt = L.w == 0 ? 2.0 * 4.0 : 4.0 * 2.0;   // (each folded cell stands for 8 of the row's)
            lo = std::fmin(lo, L.M);
            hi = std::fmax(hi, L.M);
            mean += wt * L.M;
            wsum += wt;
            cen = std::fmax(cen, std::fabs(L.M - L.Mc));
        }
        mean /= wsum;
        std::printf("CELLS C %.6f: %d floor + %d wall folded cells (the row's %d); the mean %.8f (%+.4f %% of L*), the range "
                    "%.8f .. %.8f (%+.4f .. %+.4f %%); the centroid against the face mean at most %.2e\n", C, nIn * nIn,
                    nIn * (ky1 - ky0 + 1), 8 * (nIn * nIn + nIn * (ky1 - ky0 + 1)), mean, 100 * (mean / Lstar - 1), lo, hi,
                    100 * (lo / Lstar - 1), 100 * (hi / Lstar - 1), cen);
        // THE SYMMETRY CHECKS at the cells: the floor's diagonal (not imposed), and every cell gathered again on the
        // other walls and quadrants (the gather's geometry is the real box; only the field is folded)
        {
            double diag = 0.0, other = 0.0;
            std::map<std::pair<int, int>, double> fl;
            for (const Cell &L : list) if (L.w == 0) fl[{ L.k1, L.k2 }] = L.M;
            for (const Cell &L : list) if (L.w == 0) diag = std::fmax(diag, std::fabs(L.M - fl[{ L.k2, L.k1 }]));
            std::vector<double> dev(list.size(), 0.0);
#pragma omp parallel for schedule(dynamic)
            for (int e = 0; e < int(list.size()); e += 7) {
                const Cell &L = list[e];
                const double u0 = (L.k1 + 0.5) * C, v0 = (L.k2 + 0.5) * C;
                double d = 0.0;
                if (L.w == 0) {
                    d = std::fmax(d, std::fabs(Mat(1, -u0, v0) - L.Mc));            // the ceiling, -x
                    d = std::fmax(d, std::fabs(Mat(0, u0, -v0) - L.Mc));            // the floor, -z
                } else {
                    d = std::fmax(d, std::fabs(Mat(3, -u0, sc.H - v0) - L.Mc));    // +x, -z, y mirrored
                    d = std::fmax(d, std::fabs(Mat(4, u0, v0) - L.Mc));            // -z wall (its x = this z)
                    d = std::fmax(d, std::fabs(Mat(5, -u0, v0) - L.Mc));           // +z wall
                }
                dev[e] = d;
            }
            for (double d : dev) other = std::fmax(other, d);
            std::printf("CHECK symmetry C %.6f: the floor's diagonal (not imposed) %.2e; the cells re-gathered on the other "
                        "walls and quadrants %.2e (of L %.4f)\n", C, diag, other, mean);
        }
        if (fp) {
            std::fprintf(fp, "# cells C %.6f: floor rows 'F kx kz M Mcentroid', wall rows 'W kt ky M Mcentroid'\n", C);
            for (const Cell &L : list)
                std::fprintf(fp, "%c %d %d %.10f %.10f\n", L.w == 0 ? 'F' : 'W', L.k1, L.k2, L.M, L.Mc);
        }
    }
    if (fp) std::fclose(fp);
    std::printf("total %.1f s\n", std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
    return 0;
}

// AN INDEPENDENT CHECK of the box: a Monte Carlo path trace of the same transport at a few wall points (the real box
// geometry, the exact lobe at every vertex in its real azimuth). M(x) = E + (1/pi) INT Lin A(mu_i) cos dw: the first
// direction by the cosine weighted by the exact albedo, every later one by the cosine weighted pi f; Russian roulette.
static int runBoxMc(int argc, char **argv)
{
    const long long paths = argc > 1 ? std::atoll(argv[1]) : 10000000ll;
    box::Scene sc;
    const expand::Basis basis = expand::build(sc.mat, 4, 1e-3, 96, 2049, 512, true);
    box::Resolution res;
    res.p = 5; res.grade = 3; res.ng = 6; res.mMax = 4; res.tol = 1e-3;
    if (argc > 5) { res.p = std::atoi(argv[2]); res.grade = std::atoi(argv[3]); res.ng = std::atoi(argv[4]); res.first = std::atof(argv[5]); }
    box::Solver S;
    S.init(sc, basis, res, true);
    std::vector<double> c;
    S.solve(c, 1e-11, 60, true);
    const double HX = sc.HX, HZ = sc.HZ, H = sc.H;
    struct Pt { int w; double u, v; };
    const Pt pts[] = { { 0, 0.0, 0.0 }, { 0, 2.5, 1.0 }, { 0, 2.95, 2.95 }, { 2, 0.0, 2.0 }, { 2, 2.5, 1.2 }, { 2, 2.95, 1.05 } };
    lobe::Material mt = sc.mat;   // (the paths draw fresh cosines: Es from the cosine table, its error printed)
    mt.tabulated = true;
    std::printf("CHECK the cosine table at roughness %.2f: %d nodes, its largest error %.2e (A and B at every midpoint)\n",
                mt.r, lobe::EsTable::kTableNodes, lobe::esTable(mt.r).err);
    const unsigned long long salt = argc > 6 ? std::strtoull(argv[6], nullptr, 10) : 0ull;
    const int only = argc > 7 ? std::atoi(argv[7]) : -1;
    int ptIndex = -1;
    for (const Pt &pt : pts) {
        if (only >= 0 && ++ptIndex != only) continue;
        const box::Wall &Wl = S.W[pt.w];
        double X[3], n[3] = { 0, 0, 0 }, t1[3] = { 0, 0, 0 }, t2[3] = { 0, 0, 0 };
        X[Wl.axis] = Wl.plane; X[Wl.a] = pt.u; X[Wl.b] = pt.v;
        n[Wl.axis] = Wl.sign; t1[Wl.a] = 1.0; t2[Wl.b] = 1.0;
        std::vector<double> out(S.K);
        double I, Mref;
        S.gather(pt.w, X, n, t1, t2, c.data(), out.data(), I, Mref);
        if (paths <= 0) { std::printf("the solve at wall %d (%.2f, %.2f): %.8f\n", pt.w, pt.u, pt.v, Mref); continue; }
        double a = 0.0, a2 = 0.0;
#pragma omp parallel reduction(+ : a, a2)
        {
            std::mt19937_64 rng(99991ull + 1000003ull * salt + 7919ull * (unsigned long long)omp_get_thread_num() + 31337ull * pt.w + (unsigned long long)(pt.u * 1000 + pt.v));
            std::uniform_real_distribution<double> U(0.0, 1.0);
            const auto frame = [](const double *nn, double *ta, double *tb) {
                const double h[3] = { std::fabs(nn[0]) < 0.9 ? 1.0 : 0.0, std::fabs(nn[0]) < 0.9 ? 0.0 : 1.0, 0.0 };
                ta[0] = h[1] * nn[2] - h[2] * nn[1]; ta[1] = h[2] * nn[0] - h[0] * nn[2]; ta[2] = h[0] * nn[1] - h[1] * nn[0];
                const double l = std::sqrt(ta[0] * ta[0] + ta[1] * ta[1] + ta[2] * ta[2]);
                for (int k = 0; k < 3; ++k) ta[k] /= l;
                tb[0] = nn[1] * ta[2] - nn[2] * ta[1]; tb[1] = nn[2] * ta[0] - nn[0] * ta[2]; tb[2] = nn[0] * ta[1] - nn[1] * ta[0];
            };
#pragma omp for schedule(static)
            for (long long p = 0; p < paths; ++p) {
                double o[3] = { X[0], X[1], X[2] }, nn[3] = { n[0], n[1], n[2] }, ta[3], tb[3];
                frame(nn, ta, tb);
                double val = sc.E, thr = 1.0, wo[3] = { 0, 0, 0 };
                bool first = true;
                for (int b = 0; b < 500; ++b) {
                    const double mu = std::sqrt(U(rng)), ph = 2.0 * lobe::kPi * U(rng), s = std::sqrt(std::fmax(0.0, 1.0 - mu * mu));
                    double d[3];
                    for (int k = 0; k < 3; ++k) d[k] = mu * nn[k] + s * (std::cos(ph) * ta[k] + std::sin(ph) * tb[k]);
                    if (first) { thr *= basis.evalAlbedo(mu); first = false; }
                    else {
                        const double muo = wo[0] * nn[0] + wo[1] * nn[1] + wo[2] * nn[2];
                        double ot[3], it[3], lo = 0, li = 0, dt = 0;
                        for (int k = 0; k < 3; ++k) { ot[k] = wo[k] - muo * nn[k]; it[k] = d[k] - mu * nn[k]; }
                        for (int k = 0; k < 3; ++k) { lo += ot[k] * ot[k]; li += it[k] * it[k]; dt += ot[k] * it[k]; }
                        const double cd = (lo > 0 && li > 0) ? dt / std::sqrt(lo * li) : 1.0;
                        thr *= lobe::kPi * lobe::eval(mt, mu, muo, cd);
                    }
                    if (thr < 0.05) {
                        if (U(rng) > thr / 0.05) break;
                        thr = 0.05;
                    }
                    // the box: the nearest wall along d
                    double tbest = 1e30; int ax = 0; double sg = 1;
                    const double lo3[3] = { -HX, 0.0, -HZ }, hi3[3] = { HX, H, HZ };
                    for (int k = 0; k < 3; ++k) {
                        if (d[k] > 1e-15) { const double t = (hi3[k] - o[k]) / d[k]; if (t < tbest) { tbest = t; ax = k; sg = -1; } }
                        else if (d[k] < -1e-15) { const double t = (lo3[k] - o[k]) / d[k]; if (t < tbest) { tbest = t; ax = k; sg = 1; } }
                    }
                    for (int k = 0; k < 3; ++k) o[k] += tbest * d[k];
                    o[ax] = sg > 0 ? lo3[ax] : hi3[ax];
                    nn[0] = nn[1] = nn[2] = 0.0; nn[ax] = sg;
                    frame(nn, ta, tb);
                    for (int k = 0; k < 3; ++k) wo[k] = -d[k];
                    val += thr * sc.E;
                }
                a += val;
                a2 += val * val;
            }
        }
        const double m = a / paths, sig = std::sqrt(std::fmax(0.0, a2 / paths - m * m) / paths);
        std::printf("CHECK box Monte Carlo at wall %d (%.2f, %.2f): %.7f +- %.7f against the solve's %.7f (%+.2f sigma, %+.2e)\n",
                    pt.w, pt.u, pt.v, m, sig, Mref, (m - Mref) / sig, m / Mref - 1.0);
        std::fflush(stdout);
    }
    return 0;
}

// THE MIRROR ROOM (gi.mirror_closed_form's: bounce_series' sealed room, every inner face E 1, the matte walls albedo 0.5 at
// roughness 1, F0 0.04; its -z wall a near-mirror - metal, F0 0.95, roughness 0 - still emitting E), by a SEEDED PATH
// TRACE ON THE EXACT LOBE: a matte point's M = E + (1/pi) INT Lin(w) A(mu) cos dw (A the lobe's directional albedo,
// rho (1 - Es) + Es: the first direction by the cosine weighted by it), every later matte vertex by the cosine weighted
// pi f (the coupled diffuse and the GGX lobe, lobe.h, Es from the cosine table), the mirror by its delta: the reflected
// direction weighted R(mu) = F0 A(mu, 0) + B(mu, 0) (BRDF_Default at alpha 1e-3 by directional(), the table at r 0) -
// every wall adding E where a path meets it. Russian roulette, unbiased. Two sets: THE GRID (mirrorGrid's 896 points:
// the cards' law (1)), the mean of each room; THE SKIN (the mirror room's inner-skin cells at C, refcells::innerSkin:
// the voxel store's law (2)), each folded cell's M at its face point.
static int runMirror(int argc, char **argv)
{
    std::map<std::string, std::string> o;
    for (int i = 1; i + 1 < argc; i += 2) o[std::string(argv[i]).substr(2)] = argv[i + 1];
    const long long perPoint = o.count("grid") ? std::atoll(o["grid"].c_str()) : 65536ll;
    const long long perCell = o.count("cell") ? std::atoll(o["cell"].c_str()) : 16384ll;
    const double C = o.count("C") ? std::atof(o["C"].c_str()) : 0.078125;
    const double E = 1.0, F0m = 0.95;
    lobe::Material m;
    m.rho = 0.5;
    m.tabulated = true;
    const lobe::EsTable &tm = lobe::esTable(1.0), &t0 = lobe::esTable(0.0);
    const double esBar = lobe::EsBar(m);
    std::printf("THE MIRROR ROOM: E %.1f, the matte walls rho %.2f r 1 F0 0.04 (a' %.7f), the -z wall metal F0 %.2f r 0; the "
                "cosine tables' largest errors %.2e (r 1) / %.2e (r 0)\n", E, m.rho, m.rho * (1.0 - esBar) + esBar, F0m,
                tm.err, t0.err);
    const auto R = [&](double mu) { return F0m * t0.read(t0.A, mu) + t0.read(t0.B, mu); };
    const auto A = [&](double mu) { return lobe::DA(m, mu) + lobe::Es(m, mu); };
    const double lo3[3] = { -refcells::kHalfX, 0.0, -refcells::kHalfZ }, hi3[3] = { refcells::kHalfX, refcells::kHeight, refcells::kHalfZ };
    const auto frame = [](const double *nn, double *ta, double *tb) {
        const double h[3] = { std::fabs(nn[0]) < 0.9 ? 1.0 : 0.0, std::fabs(nn[0]) < 0.9 ? 0.0 : 1.0, 0.0 };
        ta[0] = h[1] * nn[2] - h[2] * nn[1]; ta[1] = h[2] * nn[0] - h[0] * nn[2]; ta[2] = h[0] * nn[1] - h[1] * nn[0];
        const double l = std::sqrt(ta[0] * ta[0] + ta[1] * ta[1] + ta[2] * ta[2]);
        for (int k = 0; k < 3; ++k) ta[k] /= l;
        tb[0] = nn[1] * ta[2] - nn[2] * ta[1]; tb[1] = nn[2] * ta[0] - nn[0] * ta[2]; tb[2] = nn[0] * ta[1] - nn[1] * ta[0];
    };
    // one path from a matte point X (inward normal n): its M estimate
    const auto path = [&](const double *X, const double *n, bool mirror, std::mt19937_64 &rng) {
        std::uniform_real_distribution<double> U(0.0, 1.0);
        double o3[3] = { X[0], X[1], X[2] }, nn[3] = { n[0], n[1], n[2] }, ta[3], tb[3], wo[3] = { 0, 0, 0 }, d[3];
        frame(nn, ta, tb);
        double val = E, thr = 1.0;
        bool first = true, specular = false;
        for (int b = 0; b < 2000; ++b) {
            if (!specular) {
                const double mu = std::sqrt(U(rng)), ph = 2.0 * lobe::kPi * U(rng), s = std::sqrt(std::fmax(0.0, 1.0 - mu * mu));
                for (int k = 0; k < 3; ++k) d[k] = mu * nn[k] + s * (std::cos(ph) * ta[k] + std::sin(ph) * tb[k]);
                if (first) { thr *= A(mu); first = false; }
                else {
                    const double muo = wo[0] * nn[0] + wo[1] * nn[1] + wo[2] * nn[2];
                    double ot[3], it[3], lo = 0, li = 0, dt = 0;
                    for (int k = 0; k < 3; ++k) { ot[k] = wo[k] - muo * nn[k]; it[k] = d[k] - mu * nn[k]; }
                    for (int k = 0; k < 3; ++k) { lo += ot[k] * ot[k]; li += it[k] * it[k]; dt += ot[k] * it[k]; }
                    const double cd = (lo > 0 && li > 0) ? dt / std::sqrt(lo * li) : 1.0;
                    thr *= lobe::kPi * lobe::eval(m, mu, muo, cd);
                }
            }
            if (thr < 0.05) {
                if (U(rng) > thr / 0.05) break;
                thr = 0.05;
            }
            double tbest = 1e30, sg = 1;
            int ax = 0;
            for (int k = 0; k < 3; ++k) {
                if (d[k] > 1e-15) { const double t = (hi3[k] - o3[k]) / d[k]; if (t < tbest) { tbest = t; ax = k; sg = -1; } }
                else if (d[k] < -1e-15) { const double t = (lo3[k] - o3[k]) / d[k]; if (t < tbest) { tbest = t; ax = k; sg = 1; } }
            }
            for (int k = 0; k < 3; ++k) o3[k] += tbest * d[k];
            o3[ax] = sg > 0 ? lo3[ax] : hi3[ax];
            nn[0] = nn[1] = nn[2] = 0.0;
            nn[ax] = sg;
            val += thr * E;
            specular = mirror && ax == 2 && sg > 0;   // (the -z wall: its inward normal +z)
            if (specular) {
                const double mu = -d[2];
                thr *= R(mu);
                d[2] = -d[2];
            } else {
                frame(nn, ta, tb);
                for (int k = 0; k < 3; ++k) wo[k] = -d[k];
            }
        }
        return val;
    };
    // THE GRID, each room
    struct Pt { double X[3], n[3]; };
    std::vector<Pt> grid;
    refcells::mirrorGrid([&](int, float x, float y, float z, float nx, float ny, float nz) {
        grid.push_back({ { x, y, z }, { nx, ny, nz } });
    });
    double gridM[2] = { 0, 0 }, gridS[2] = { 0, 0 };
    for (int room = 0; room < 2; ++room) {
        double a = 0.0, a2 = 0.0;
#pragma omp parallel for schedule(dynamic) reduction(+ : a, a2)
        for (int i = 0; i < int(grid.size()); ++i) {
            std::mt19937_64 rng(0x9E3779B97F4A7C15ull * unsigned(i + 1) + 7919ull * unsigned(room));
            double s = 0.0, s2 = 0.0;
            for (long long p = 0; p < perPoint; ++p) { const double v = path(grid[i].X, grid[i].n, room == 1, rng); s += v; s2 += v * v; }
            a += s;
            a2 += s2;
        }
        const double N = double(perPoint) * double(grid.size());
        gridM[room] = a / N;
        gridS[room] = std::sqrt(std::fmax(0.0, a2 / N - gridM[room] * gridM[room]) / N);
        std::printf("GRID %s: %zu points x %lld paths: the mean M %.7f +- %.7f\n", room ? "the mirror room" : "all matte",
                    grid.size(), perPoint, gridM[room], gridS[room]);
        std::fflush(stdout);
    }
    const double ratio = gridM[1] / gridM[0];
    std::printf("THE GRID's RATIO (mirror / all matte) %.7f +- %.7f\n", ratio,
                ratio * std::sqrt(std::pow(gridS[0] / gridM[0], 2) + std::pow(gridS[1] / gridM[1], 2)));
    // THE SKIN: the mirror room's folded cells at C (a face's cells once: the lattice's two layers meet one face point)
    std::map<std::tuple<char, int, int>, Pt> cells;
    const int lim = int(std::ceil((refcells::kHalfX + 2.0 * C) / C));
    for (int i = -lim; i <= lim; ++i)
        for (int j = -2; j <= int(std::ceil((refcells::kHeight + 2.0 * C) / C)); ++j)
            for (int k = -lim; k <= lim; ++k) {
                const float p[3] = { float((i + 0.5) * C), float((j + 0.5) * C), float((k + 0.5) * C) };
                float in[3];
                refcells::Key key;
                if (!refcells::innerSkin(p, float(C), in) || !refcells::mirrorKey(p, in, C, key)) continue;
                Pt pt{ { std::fabs(p[0]), p[1], p[2] }, { in[0] != 0.0f ? 1.0 : 0.0, in[1] != 0.0f ? 1.0 : 0.0, double(in[2]) } };
                if (key.face == 'F') pt.X[1] = 0.0;
                else if (key.face == 'X') pt.X[0] = -refcells::kHalfX;   // (the folded wall: x = -HX, inward +x)
                else pt.X[2] = refcells::kHalfZ;
                cells.emplace(std::make_tuple(key.face, key.k1, key.k2), pt);
            }
    std::vector<std::pair<std::tuple<char, int, int>, Pt>> list(cells.begin(), cells.end());
    std::vector<double> cm(list.size()), cs(list.size());
#pragma omp parallel for schedule(dynamic)
    for (int e = 0; e < int(list.size()); ++e) {
        std::mt19937_64 rng(0x5EED5EEDull * unsigned(e + 7));
        double s = 0.0, s2 = 0.0;
        for (long long p = 0; p < perCell; ++p) { const double v = path(list[e].second.X, list[e].second.n, true, rng); s += v; s2 += v * v; }
        cm[e] = s / double(perCell);
        cs[e] = std::sqrt(std::fmax(0.0, s2 / double(perCell) - cm[e] * cm[e]) / double(perCell));
    }
    double mean = 0.0, sig = 0.0;
    for (size_t e = 0; e < list.size(); ++e) { mean += cm[e]; sig += cs[e] * cs[e]; }
    mean /= double(list.size());
    sig = std::sqrt(sig) / double(list.size());
    std::printf("SKIN C %.6f: %zu folded cells x %lld paths: their mean %.7f +- %.7f\n", C, list.size(), perCell, mean, sig);
    if (o.count("out")) {
        FILE *fp = std::fopen(o["out"].c_str(), "w");
        std::fprintf(fp, "# GATHER-TRUTH-1 stage 0: THE LOBE-TRUE REFERENCE - gi.mirror_closed_form's room: the sealed 8 x 4 x 8 m box, every "
                         "inner face E 1; the matte walls albedo 0.5 roughness 1 F0 0.04, the -z wall a near-mirror (metal F0 0.95, "
                         "roughness 0) still emitting; no sky\n");
        std::fprintf(fp, "# generator: tests/gi/reference/ (lobe_reference.cpp lobe.h quad.h expand.h box.h pair.h linalg.h ref_cells.h; irisgl/lab/ggx_albedo.h), sources sha256 %s; "
                         "run.sh writes this file\n", o.count("sha") ? o["sha"].c_str() : "unset");
        std::fprintf(fp, "# THE LOBE: the matte walls HlmsPbs BRDF_Default at metalness 0 (lobe.h: the coupled diffuse, Form B, + GGX), "
                         "the mirror R(mu) = F0 A(mu, 0) + B(mu, 0) along the mirror direction (alpha 1e-3); Es and R from the cosine "
                         "tables, their largest errors %.2e / %.2e\n", tm.err, t0.err);
        std::fprintf(fp, "# THE QUANTITY: M = the exitance / pi of a matte point, E + (1/pi) INT Lin A(mu) cos dw - what a card texel and "
                         "a half hold. THE METHOD: a seeded path trace on the exact lobe (lobe_reference.cpp runMirror); bound = the "
                         "standard error\n");
        std::fprintf(fp, "# GRID rows 'G<room> M bound': the mean over the five matte faces' 0.5 m grid (refcells::mirrorGrid, %zu "
                         "points x %lld paths), room 0 all matte, 1 the mirror room; their ratio %.7f\n", grid.size(), perPoint, ratio);
        std::fprintf(fp, "G0 %.9f %.2e\nG1 %.9f %.2e\n", gridM[0], gridS[0], gridM[1], gridS[1]);
        std::fprintf(fp, "# cells C %.6f: %zu folded cells of the mirror room's inner skin x %lld paths; their mean %.7f +- %.7f\n",
                     C, list.size(), perCell, mean, sig);
        std::fprintf(fp, "# LOOKUP: refcells::mirrorKey - floor and ceiling 'F' (floor(|x| / C), floor(z / C)), the +-x walls 'X' "
                         "(floor(z / C), floor(y / C)), the +z wall 'Z' (floor(|x| / C), floor(y / C))\n");
        std::fprintf(fp, "# columns: F|X|Z k1 k2 M bound\nC %.6f\n", C);
        for (size_t e = 0; e < list.size(); ++e)
            std::fprintf(fp, "%c %d %d %.9f %.2e\n", std::get<0>(list[e].first), std::get<1>(list[e].first),
                         std::get<2>(list[e].first), cm[e], cs[e]);
        std::fclose(fp);
        std::printf("wrote %s\n", o["out"].c_str());
    }
    return 0;
}

int main(int argc, char **argv)
{
    // THE PROOF's FLIPPED ARMS (linalg.h): `lobe_reference --flip sweeps1|pivot <mode> ...` - never a data run's
    if (argc > 2 && std::string(argv[1]) == "--flip") {
        const std::string f = argv[2];
        if (f == "sweeps1") linalg::gSweeps = 1;
        else if (f == "pivot") linalg::gPivotSign = -1;
        else { std::fprintf(stderr, "lobe_reference: --flip sweeps1|pivot\n"); return 2; }
        std::fprintf(stderr, "lobe_reference: THE FLIPPED ARM %s (a proof's red, never data)\n", f.c_str());
        argc -= 2;
        argv += 2;
    }
    const std::string mode = argc > 1 ? argv[1] : "";
    if (mode == "pair") return runPair(argc - 1, argv + 1);
    if (mode == "box") return runBox(argc - 1, argv + 1);
    if (mode == "boxmc") return runBoxMc(argc - 1, argv + 1);
    if (mode == "mirror") return runMirror(argc - 1, argv + 1);
    std::fprintf(stderr, "usage: lobe_reference pair|box|boxmc|mirror ...\n");
    return 2;
}
