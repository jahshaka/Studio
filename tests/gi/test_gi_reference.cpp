// gi.reference_lambert_limit / gi.reference_separable / gi.reference_lookup (GATHER-TRUTH-1 stage 0) - THE LOBE-TRUE
// REFERENCE's OWN LAWS, on the CPU: the generator's code (tests/gi/reference/, run by hand by run.sh, never a row) compiled
// into one row a part (the argument). Pure arithmetic: no engine, no display.
//   lambert_limit: THE LAMBERTIAN LIMIT IS THE CLOSED FORM - the generator's Lambertian mode (f = a' / pi, a' the rows'
//     CoupledLobe whole lobe) solves (1) the sealed box (E 0.1, rho 0.9) to L* = E / (1 - a') at every compared cell: a
//     sealed room of one emission and one a' holds L* exactly at every point, so the solve's own error is all that is
//     left - GMRES to 1e-11 of the fixed point times the contraction's 1 / (1 - a') ~ 10: the bar 1e-9 of L*; and (2) the
//     concentric pair to its two-surface closed form L2 = a2 F21 E1 / (1 - a2 (1 - F21) - a1 a2 F21), L1 = E1 + a1 L2
//     (F21 = (r1 / r2)^2), the Nystrom solve exact for a constant kernel up to its dense solve's rounding: 1e-12. The
//     Lambertian closed forms the closed-box row's law comments carried live here.
//   separable: FORM B's DIFFUSE IS SEPARABLE - g = (1 - Es(mu_l)) (1 - Es(mu_v)) / (1 - Es-bar) is one product, so the
//     generator's separable mode (A_s(mi) A_s(mo) / (pi a')) with the specular off IS its exact lobe, diffuse only: the
//     two agree pointwise to 1e-12 of the value and through the pair's solve to 1e-9 (the identity: lobe.h's derivation).
//   lookup: EVERY FIXTURE VOXEL MAPS TO A DATA FILE's CELL - every inner-skin cell (refcells::innerSkin, the fixtures'
//     own predicate) of a voxel lattice whose centres sit at (k + 0.5) C, at each data file's cell size, has its row
//     (box_feedback.ref, room_bounce_series.ref by refcells::boxKey; mirror_room.ref by mirrorKey, the mirror's face
//     excluded; pair_feedback.ref's and pair_small_feedback.ref's two surfaces, mirror_room.ref's two grid means), and
//     every data file's header carries
//     the sources' sha as run.sh hashes them (sha256 of the concatenated sources, its first 16 hex digits): a source
//     edited since the files were written is a red here.
#include "reference/box.h"
#include "reference/pair.h"
#include "reference/ref_cells.h"

#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

static int failures = 0;
#define CHECK(cond, msg)                                                                                              \
    do {                                                                                                              \
        if (cond) std::printf("  ok   %s\n", msg);                                                                    \
        else { std::printf("  FAIL %s\n", msg); ++failures; }                                                         \
    } while (0)

namespace {
// SHA-256 (FIPS 180-4): run.sh's `sha256sum` of the concatenated sources
std::string sha256Hex(const std::string &msg)
{
    static const std::uint32_t K[64] = {
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01,
        0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc,
        0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147,
        0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
        0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116, 0x1e376c08,
        0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208,
        0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2 };
    std::uint32_t h[8] = { 0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19 };
    std::string m = msg;
    const std::uint64_t bits = std::uint64_t(msg.size()) * 8u;
    m.push_back(char(0x80));
    while (m.size() % 64 != 56) m.push_back(char(0));
    for (int i = 7; i >= 0; --i) m.push_back(char((bits >> (8 * i)) & 0xff));
    const auto rotr = [](std::uint32_t x, int n) { return (x >> n) | (x << (32 - n)); };
    for (size_t off = 0; off < m.size(); off += 64) {
        std::uint32_t w[64];
        for (int i = 0; i < 16; ++i)
            w[i] = (std::uint32_t(std::uint8_t(m[off + 4 * i])) << 24) | (std::uint32_t(std::uint8_t(m[off + 4 * i + 1])) << 16) |
                   (std::uint32_t(std::uint8_t(m[off + 4 * i + 2])) << 8) | std::uint32_t(std::uint8_t(m[off + 4 * i + 3]));
        for (int i = 16; i < 64; ++i) {
            const std::uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
            const std::uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }
        std::uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], k = h[7];
        for (int i = 0; i < 64; ++i) {
            const std::uint32_t t1 = k + (rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25)) + ((e & f) ^ (~e & g)) + K[i] + w[i];
            const std::uint32_t t2 = (rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
            k = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
        }
        h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e; h[5] += f; h[6] += g; h[7] += k;
    }
    char out[65];
    for (int i = 0; i < 8; ++i) std::snprintf(out + 8 * i, 9, "%08x", h[i]);
    return std::string(out, 64);
}

int lambertLimit()
{
    // (1) THE BOX: the Lambertian mode at a coarse level (the limit is exact at any level up to the solve's own error)
    box::Scene sc;
    sc.E = 0.1;
    sc.mat.rho = 0.9;
    const double aRow = quad::rowLobe(sc.mat.rho), Lstar = sc.E / (1.0 - aRow);
    sc.mat.lambert = true;
    sc.mat.lambertAlbedo = aRow;
    box::Resolution res;
    res.p = 5;
    res.grade = 3;
    res.ng = 6;
    res.mMax = 0;
    const expand::Basis basis = expand::build(sc.mat, 0, 1e-4, 96, 2049, 512, true);
    box::Solver S;
    S.init(sc, basis, res, true);
    std::vector<double> c;
    S.solve(c, 1e-11, 60, true);
    double worst = 0.0;
    int cells = 0;
    for (int w : { 0, 2 })
        for (double u = 0.0; u <= 3.0; u += 0.75)
            for (double v = (w == 0 ? 0.0 : 1.0); v <= (w == 0 ? 3.0 : 3.0); v += 0.5) {
                const box::Wall &Wl = S.W[w];
                double X[3], n[3] = { 0, 0, 0 }, t1[3] = { 0, 0, 0 }, t2[3] = { 0, 0, 0 };
                X[Wl.axis] = Wl.plane;
                X[Wl.a] = u;
                X[Wl.b] = v;
                n[Wl.axis] = Wl.sign;
                t1[Wl.a] = 1.0;
                t2[Wl.b] = 1.0;
                std::vector<double> out(S.K);
                double I = 0.0, M = 0.0;
                S.gather(w, X, n, t1, t2, c.data(), out.data(), I, M);
                worst = std::fmax(worst, std::fabs(M / Lstar - 1.0));
                ++cells;
            }
    std::printf("   THE BOX (E %.2f, rho %.2f): a' %.8f, L* = E / (1 - a') = %.8f; the Lambertian mode at %d points (p %d grade "
                "%d ng %d, %d nodes): the worst |M / L* - 1| %.2e\n", sc.E, sc.mat.rho, aRow, Lstar, cells, res.p, res.grade,
                res.ng, S.N, worst);
    const double bar = 0.1 * std::ldexp(1.0, int(std::floor(std::log2(Lstar))) - 10) / Lstar;
    std::printf("   the bar: a tenth of a store step at L*, %.2e of it\n", bar);
    CHECK(cells > 0 && worst <= bar, "(1) THE LAMBERTIAN LIMIT OF THE BOX IS E / (1 - a') at every point, within a tenth of a store step");
    // (2) THE PAIR
    pair::Scene p;
    p.m1.rho = 0.9;
    p.m2.rho = 0.98;
    const double a1 = quad::rowLobe(p.m1.rho), a2 = quad::rowLobe(p.m2.rho), F21 = (p.r1 / p.r2) * (p.r1 / p.r2);
    const double L2 = a2 * F21 * p.E1 / (1.0 - a2 * (1.0 - F21) - a1 * a2 * F21), L1 = p.E1 + a1 * L2;
    p.m1.lambert = p.m2.lambert = true;
    p.m1.lambertAlbedo = a1;
    p.m2.lambertAlbedo = a2;
    const pair::Result r = pair::solve(p, 24, 64);
    const double e1 = std::fabs(r.M1 / L1 - 1.0), e2 = std::fabs(r.M2 / L2 - 1.0);
    std::printf("   THE PAIR: a1 %.8f a2 %.8f F21 %.6f; the closed form L1 %.9f L2 %.9f; the Lambertian mode %.9f / %.9f "
                "(%.2e / %.2e)\n", a1, a2, F21, L1, L2, r.M1, r.M2, e1, e2);
    CHECK(e1 <= 1e-12 && e2 <= 1e-12, "(2) THE LAMBERTIAN LIMIT OF THE PAIR IS ITS CLOSED FORM, to 1e-12 (the dense solve's rounding)");
    return 0;
}

int separable()
{
    lobe::Material exact;
    exact.rho = 0.9;
    exact.specular = false;
    lobe::Material sep = exact;
    sep.separable = true;
    double worst = 0.0;
    for (double mi = 0.05; mi <= 1.0; mi += 0.15)
        for (double mo = 0.05; mo <= 1.0; mo += 0.15)
            for (double cd = -1.0; cd <= 1.0; cd += 0.5) {
                const double fe = lobe::eval(exact, mi, mo, cd), fs = lobe::eval(sep, mi, mo, cd);
                worst = std::fmax(worst, std::fabs(fs - fe) / fe);
            }
    std::printf("   POINTWISE (rho %.2f, the specular off): the separable against the exact lobe, the worst relative %.2e\n",
                exact.rho, worst);
    CHECK(worst <= 1e-12, "(1) FORM B's DIFFUSE IS SEPARABLE: the separable mode equals the exact lobe pointwise, to 1e-12");
    pair::Scene pe, ps;
    pe.m1 = exact;
    pe.m2 = exact;
    pe.m2.rho = 0.98;
    ps.m1 = sep;
    ps.m2 = sep;
    ps.m2.rho = 0.98;
    const pair::Result re = pair::solve(pe, 24, 16), rs = pair::solve(ps, 24, 16);
    const double e1 = std::fabs(rs.M1 / re.M1 - 1.0), e2 = std::fabs(rs.M2 / re.M2 - 1.0);
    std::printf("   THE PAIR (diffuse only): exact %.12f / %.12f, separable %.12f / %.12f (%.2e / %.2e)\n", re.M1, re.M2, rs.M1,
                rs.M2, e1, e2);
    CHECK(e1 <= 1e-9 && e2 <= 1e-9, "(2) ...and through the pair's solve, to 1e-9 (the identity)");
    return 0;
}

int lookup(const std::string &root)
{
    const std::string ref = root + "/tests/gi/reference/";
    // the sources' sha, as run.sh hashes them (its order)
    std::string all;
    for (const char *f : { "lobe.h", "quad.h", "expand.h", "pair.h", "box.h", "linalg.h", "ref_cells.h", "lobe_reference.cpp" }) {
        std::ifstream in(ref + f, std::ios::binary);
        CHECK(bool(in), (std::string("the source ") + f + " reads").c_str());
        all.append(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    }
    {
        std::ifstream in(root + "/irisgl/lab/ggx_albedo.h", std::ios::binary);
        CHECK(bool(in), "the source irisgl/lab/ggx_albedo.h reads");
        all.append(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    }
    const std::string sha = sha256Hex(all).substr(0, 16);
    std::printf("   the sources' sha (run.sh's): %s\n", sha.c_str());
    struct File { const char *name; std::vector<double> sizes; bool mirror; std::vector<const char *> singles; };
    const File files[] = { { "box_feedback.ref", { 0.078125 }, false, {} },
                           { "room_bounce_series.ref", { 0.078125, 0.15625 }, false, {} },
                           { "mirror_room.ref", { 0.078125 }, true, { "G0", "G1" } },
                           { "pair_feedback.ref", {}, false, { "0", "1" } },
                           { "pair_small_feedback.ref", {}, false, { "0", "1" } } };
    for (const File &f : files) {
        refcells::Table t;
        std::string err;
        const bool ok = refcells::load(ref + f.name, t, err);
        char m[300];
        std::snprintf(m, sizeof m, "%s reads (%s)", f.name, ok ? "ok" : err.c_str());
        CHECK(ok, m);
        if (!ok) continue;
        std::snprintf(m, sizeof m, "%s: its sources sha %s is the sources' %s", f.name, t.sha.c_str(), sha.c_str());
        CHECK(t.sha == sha, m);
        for (const char *s : f.singles) {
            std::snprintf(m, sizeof m, "%s holds its row %s", f.name, s);
            CHECK(t.singles.count(s) == 1, m);
        }
        for (const double C : f.sizes) {
            const int lim = int(std::ceil((refcells::kHalfX + 2.0 * C) / C)), top = int(std::ceil((refcells::kHeight + 2.0 * C) / C));
            size_t skin = 0, missing = 0, offLattice = 0;
            for (int i = -lim; i <= lim; ++i)
                for (int j = -2; j <= top; ++j)
                    for (int k = -lim; k <= lim; ++k) {
                        const float p[3] = { float((i + 0.5) * C), float((j + 0.5) * C), float((k + 0.5) * C) };
                        float in[3];
                        if (!refcells::innerSkin(p, float(C), in)) continue;
                        refcells::Key key;
                        const bool keyed = f.mirror ? refcells::mirrorKey(p, in, C, key) : refcells::boxKey(p, in, C, key);
                        if (f.mirror && in[2] > 0.5f) continue;   // (the mirror's own face: no row, by the law)
                        ++skin;
                        double M = 0.0, b = 0.0;
                        if (!keyed) ++offLattice;
                        else if (!t.find(C, key, M, b)) ++missing;
                    }
            std::printf("   %s at C %.6f: %zu inner-skin cells of the lattice, %zu without a row, %zu off the lattice\n", f.name,
                        C, skin, missing, offLattice);
            std::snprintf(m, sizeof m, "%s at C %.6f: EVERY INNER-SKIN CELL HAS ITS ROW", f.name, C);
            CHECK(skin > 0 && missing == 0 && offLattice == 0, m);
        }
    }
    return 0;
}
}   // namespace

int main(int argc, char **argv)
{
    const std::string part = argc > 1 ? argv[1] : "";
    if (part == "lambert_limit") lambertLimit();
    else if (part == "separable") separable();
    else if (part == "lookup") lookup(JAH_SOURCE_DIR);
    else {
        std::printf("FAIL: the part %s (lambert_limit|separable|lookup)\n", part.c_str());
        return 1;
    }
    if (failures) std::printf("gi.reference_%s: FAILED (%d)\n", part.c_str(), failures);
    else std::printf("gi.reference_%s: PASSED\n", part.c_str());
    return failures ? 1 : 0;
}
