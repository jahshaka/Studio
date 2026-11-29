// spec_albedo_table (MATERIAL-ENERGY-1 stage 3a; a TOOL, no row) - THE GENERATOR of irisgl's PhotonSpecularAlbedo.h, the
// specular lobe's albedo table every reader of the lobe's integral takes (the pixel's environment term, the Photon jobs,
// the ray hit, the card relight, Atom). Run by hand:   spec_albedo_table <out PhotonSpecularAlbedo.h>
//
// WHAT IT MAKES TRUE BY CONSTRUCTION (the lead's P1 and P7):
//  1 THE NODES ARE THE INTEGRAL: entry ( i, j ) = A, B at v = i / 31, r = j / 31 by the converged instrument
//    (src/lab/ggx_albedo.h) at tolerance kTol; its own error is measured here against kTol / 100 and stated.
//  2 THE HEMISPHERICAL ROWS ARE THE EXACT MOMENT OF THE BILINEAR DIRECTIONAL TABLE (P1): what the read returns, integrated,
//    so Form B's furnace holds exactly for every F0 and kS (engine.lobe_energy's L2). The moment of the read along v is
//    linear in the nodes: on cell i, v = h ( i + t ), A = a_i ( 1 - t ) + a_( i+1 ) t, so
//        2 int_cell A v dv = 2 h^2 [ a_i ( i / 2 + 1 / 6 ) + a_( i+1 ) ( i / 2 + 1 / 3 ) ],
//    summed in double over the 31 cells of the STORED float nodes; and the read lerps rows j, j + 1 in r with the weight
//    it lerps the nodes, so the moment holds at every r.
//  3 THE TABLE's ERROR IS DERIVED, NOT CLAIMED: the bilinear read (as jahSpecularAlbedo computes it) against the
//    instrument at every cell's 9 x 9 lattice (fractions 0, 1/8 ... 1 in v and in r: its nodes, edges and interior, the
//    interpolant's error peaking inside), the worst | dA | and | dB | per band of v - the first cell v < 1 / 31 (where a
//    polished lobe's albedo turns steeply toward grazing), 1 / 31 <= v < 0.2, v >= 0.2 - written into the header as
//    kErrA / kErrB. | dEs | <= kS ( F0 kErrA + kErrB ) then holds for every F0 and kS (Es is linear in both), and
//    engine.lobe_energy's L1 gates the read at exactly that, on its own grid.
// Every float is written with nine significant digits: the stored value is the computed float, bit for bit.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

#include "../../src/lab/ggx_albedo.h"

namespace {
constexpr int kGrid = 32;
constexpr double kTol = 1e-10;   // the nodes' integration tolerance
constexpr double kCheckTol = 1e-8;   // the lattice's (its move against kTol is printed)
constexpr int kSub = 8;

int band(double v) { return v < 1.0 / 31.0 ? 0 : (v < 0.2 ? 1 : 2); }

// a bound written at three significant digits, rounded UP: never under its measure
double up3(double x)
{
    if (!(x > 0.0)) return 0.0;
    const double s = std::pow(10.0, std::floor(std::log10(x)) - 2.0);
    return std::ceil(x / s) * s;
}

// jahSpecularAlbedo's read (JahSpecularAlbedo_piece_all.any), in double on the stored floats
void readTable(const std::vector<float> &t, double v, double r, double &A, double &B)
{
    const double x = std::min(1.0, std::max(0.0, v)) * 31.0, y = std::min(1.0, std::max(0.0, r)) * 31.0;
    const int i0 = std::min(int(x), 30), j0 = std::min(int(y), 30);
    const double fx = x - i0, fy = y - j0;
    const int k00 = 2 * (32 * j0 + i0), k01 = k00 + 64;
    auto mix = [](double a, double b, double f) { return a + (b - a) * f; };
    A = mix(mix(t[k00], t[k00 + 2], fx), mix(t[k01], t[k01 + 2], fx), fy);
    B = mix(mix(t[k00 + 1], t[k00 + 3], fx), mix(t[k01 + 1], t[k01 + 3], fx), fy);
}
}   // namespace

int main(int argc, char **argv)
{
    if (argc != 2) {
        std::fprintf(stderr, "usage: spec_albedo_table <out PhotonSpecularAlbedo.h>\n");
        return 2;
    }
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    std::vector<float> t(kGrid * kGrid * 2 + kGrid * 2);
    double nodeMove = 0.0, nodeEst = 0.0;
    for (int j = 0; j < kGrid; ++j)
        for (int i = 0; i < kGrid; ++i) {
            double e1 = 0.0, e2 = 0.0;
            const ggxalbedo::AB n = ggxalbedo::directional(i / 31.0, j / 31.0, kTol, e1);
            const ggxalbedo::AB m = ggxalbedo::directional(i / 31.0, j / 31.0, kTol / 100.0, e2);
            nodeMove = std::max(nodeMove, std::max(std::fabs(n.A - m.A), std::fabs(n.B - m.B)));
            nodeEst = std::max(nodeEst, e1);
            t[2 * (32 * j + i)] = float(n.A);
            t[2 * (32 * j + i) + 1] = float(n.B);
        }
    std::printf("the nodes: tolerance %.0e moves by %.3g against %.0e (its own estimate %.3g)\n", kTol, nodeMove, kTol / 100.0,
                nodeEst);

    const double h = 1.0 / 31.0;
    for (int j = 0; j < kGrid; ++j)
        for (int ch = 0; ch < 2; ++ch) {
            double m = 0.0;
            for (int i = 0; i < 31; ++i)
                m += double(t[2 * (32 * j + i) + ch]) * (i / 2.0 + 1.0 / 6.0) + double(t[2 * (32 * j + i + 1) + ch]) * (i / 2.0 + 1.0 / 3.0);
            t[kGrid * kGrid * 2 + 2 * j + ch] = float(2.0 * h * h * m);
        }

    double errA[3] = {}, errB[3] = {}, rel[3][3] = {}, checkMove = 0.0;
    double wA[3][2] = {}, wB[3][2] = {};
    const double F0s[3] = { 0.02, 0.04, 1.0 };
    const int n = 31 * kSub + 1;
    for (int jr = 0; jr < n; ++jr)
        for (int iv = 0; iv < n; ++iv) {
            const double v = double(iv) / (31 * kSub), r = double(jr) / (31 * kSub);
            double e = 0.0;
            const ggxalbedo::AB ref = ggxalbedo::directional(v, r, kCheckTol, e);
            if (iv % kSub == 0 && jr % kSub == 0) {   // a node: the lattice's tolerance against the nodes'
                double eh = 0.0;
                const ggxalbedo::AB hi = ggxalbedo::directional(v, r, kTol, eh);
                checkMove = std::max(checkMove, std::max(std::fabs(ref.A - hi.A), std::fabs(ref.B - hi.B)));
            }
            double A, B;
            readTable(t, v, r, A, B);
            const int b = band(v);
            if (std::fabs(A - ref.A) > errA[b]) { errA[b] = std::fabs(A - ref.A); wA[b][0] = v; wA[b][1] = r; }
            if (std::fabs(B - ref.B) > errB[b]) { errB[b] = std::fabs(B - ref.B); wB[b][0] = v; wB[b][1] = r; }
            for (int f = 0; f < 3; ++f) {
                const double es = F0s[f] * ref.A + ref.B;
                rel[b][f] = std::max(rel[b][f], std::fabs(F0s[f] * A + B - es) / es);
            }
        }
    const char *bandName[3] = { "v < 1/31", "1/31 <= v < 0.2", "v >= 0.2" };
    for (int b = 0; b < 3; ++b)
        std::printf("band %-16s |dA| <= %.3g (v %.4f r %.4f), |dB| <= %.3g (v %.4f r %.4f); |dEs| / Es at F0 0.02 / 0.04 / 1: "
                    "%.3f %% / %.3f %% / %.3f %%\n", bandName[b], errA[b], wA[b][0], wA[b][1], errB[b], wB[b][0], wB[b][1],
                    100.0 * rel[b][0], 100.0 * rel[b][1], 100.0 * rel[b][2]);
    std::printf("the lattice's tolerance %.0e moves by %.3g against the nodes' %.0e\n", kCheckTol, checkMove, kTol);

    FILE *o = std::fopen(argv[1], "w");
    if (!o) {
        std::fprintf(stderr, "cannot write %s\n", argv[1]);
        return 1;
    }
    std::fprintf(o,
        "// THE SPECULAR LOBE, INTEGRATED (METAL-BOUNCE-1, ENGINE-UPGRADE-U5 stage 5; rebuilt by MATERIAL-ENERGY-1 stage 3a).\n"
        "// GENERATED - never edited by hand: Studio's tests/support/spec_albedo_table.cpp writes this file (its text states\n"
        "// how; its target is spec_albedo_table).\n"
        "//\n"
        "// What a surface's specular lobe reflects of the light reaching it from one direction is its\n"
        "// DIRECTIONAL ALBEDO, and for HlmsPbs's lobe (BRDF_Default, 200.BRDFs_piece_ps.any: GGX D, the\n"
        "// height-correlated Smith GGX visibility, Schlick's Fresnel on V.H, alpha = max( r^2, 0.001 ), the view\n"
        "// cosine floored at 0.001) that is linear in F0:\n"
        "//\n"
        "//     E( v, r ) = F0 x A( v, r ) + B( v, r ),\n"
        "//     A = integral over l of ( 1 - Fc ) D Vis cos_l,   B = integral of Fc D Vis cos_l,   Fc = ( 1 - V.H )^5\n"
        "//\n"
        "// (by reciprocity the same function of the light's cosine as of the view's). What it reflects of a\n"
        "// UNIFORM incoming hemisphere is the HEMISPHERICAL mean, A-bar( r ) = 2 x integral of A( mu, r ) mu dmu\n"
        "// and B-bar likewise. The voxel store re-emits the metal's share of the lobe with them, a ray's hit\n"
        "// shades a metal with the directional term, and the pixel's environment term reads it.\n"
        "//\n"
        "// THE NODES ARE THE INTEGRAL: entry ( i, j ) by a converged quadrature (Studio's src/lab/ggx_albedo.h:\n"
        "// the visibility's edge solved, globally adaptive Gauss-Kronrod) at tolerance %.0e - it moves by %.2g\n"
        "// against %.0e. THE HEMISPHERICAL ROWS ARE THE EXACT MOMENT OF THE BILINEAR DIRECTIONAL TABLE: what\n"
        "// jahSpecularAlbedo returns, integrated (2 h^2 [ a_i ( i / 2 + 1 / 6 ) + a_( i+1 ) ( i / 2 + 1 / 3 ) ] per cell,\n"
        "// h = 1 / 31, in double on the stored floats), so a diffuse lobe coupled by 1 - Es over 1 - Es-bar conserves\n"
        "// energy exactly for every F0 (MATERIAL-ENERGY-1's P1).\n"
        "//\n"
        "// THE TABLE's ERROR, DERIVED: the bilinear read against the quadrature on every cell's 9 x 9 lattice\n"
        "// (its nodes, edges and interior), the worst per band of v - kErrA / kErrB below, | dEs | <= kS ( F0\n"
        "// kErrA + kErrB ) for every F0 and kS. As a share of Es at F0 0.02 / 0.04 / 1:\n"
        "//     v < 1 / 31        %.2f %% / %.2f %% / %.2f %%  (a polished lobe's albedo turns steeply toward grazing\n"
        "//                       inside the first cell: the price of a uniform 32-node grid in v)\n"
        "//     1 / 31 <= v < 0.2 %.3f %% / %.3f %% / %.3f %%\n"
        "//     v >= 0.2          %.3f %% / %.3f %% / %.3f %%\n"
        "// A TABLE, NOT A FIT: a polynomial in ( 1 - v, r ) left 1.4 - 2.5 %% at v >= 0.2 with 17 - 20 terms (the\n"
        "// lobe's Fresnel shoulder at low roughness is not polynomial). Ogre's own DFG table (brtfLutDfg.dds) holds\n"
        "// the same two channels but reads up to 2.2 %% below this integral at normal incidence, and HlmsPbs binds it\n"
        "// only beside an area light.\n"
        "//\n"
        "// LAYOUT: directional entry ( i, j ) at [ 2 ( 32 j + i ) ] (A) and [ 2 ( 32 j + i ) + 1 ] (B), at\n"
        "// v = i / 31, r = j / 31; hemispherical entry j at [ 2048 + 2 j ] (A-bar) and + 1 (B-bar), r = j / 31.\n"
        "// The GPU reads both through JahSpecularAlbedo_piece_all.any (the Photon jobs' constant buffer,\n"
        "// PhotonVoxelLighting, and the pixel's) and the ray tier's hit table (OgreRayQuery: the same floats, appended).\n"
        "#ifndef _PhotonSpecularAlbedo_H_\n"
        "#define _PhotonSpecularAlbedo_H_\n"
        "\n"
        "#include <cstddef>\n"
        "\n"
        "namespace Ogre\n"
        "{\n"
        "    namespace PhotonSpecularAlbedo\n"
        "    {\n"
        "        static constexpr size_t kGrid = 32u;\n"
        "        static constexpr size_t kDirectionalFloats = kGrid * kGrid * 2u;\n"
        "        static constexpr size_t kHemisphericalFloats = kGrid * 2u;\n"
        "        /// The directional table then the hemispherical one, one array: what the GPU copies take.\n"
        "        static constexpr size_t kFloats = kDirectionalFloats + kHemisphericalFloats;\n"
        "        /// The bilinear read's worst | dA | and | dB | against the integral, per band of v: [ 0 ] v < 1 / 31,\n"
        "        /// [ 1 ] 1 / 31 <= v < 0.2, [ 2 ] v >= 0.2 (above; engine.lobe_energy's L1 gates the read at them).\n"
        "        inline constexpr double kErrA[3] = { %.3g, %.3g, %.3g };\n"
        "        inline constexpr double kErrB[3] = { %.3g, %.3g, %.3g };\n"
        "\n"
        "        // clang-format off\n"
        "        inline constexpr float kTable[kFloats] = {\n"
        "            // directional: entry (i, j) at [2 (j 32 + i)], v = i / 31, r = j / 31: A then B\n",
        kTol, nodeMove, kTol / 100.0, 100.0 * rel[0][0], 100.0 * rel[0][1], 100.0 * rel[0][2], 100.0 * rel[1][0],
        100.0 * rel[1][1], 100.0 * rel[1][2], 100.0 * rel[2][0], 100.0 * rel[2][1], 100.0 * rel[2][2],
        up3(errA[0]), up3(errA[1]), up3(errA[2]), up3(errB[0]), up3(errB[1]), up3(errB[2]));
    for (std::size_t k = 0; k < t.size(); ++k) {
        if (k == std::size_t(kGrid * kGrid * 2)) std::fprintf(o, "            // hemispherical: entry j at [2048 + 2 j], r = j / 31\n");
        if (k % 6 == 0 || k == std::size_t(kGrid * kGrid * 2)) std::fprintf(o, "           ");
        std::fprintf(o, " %.9gf,", double(t[k]));
        if (k % 6 == 5 || k + 1 == std::size_t(kGrid * kGrid * 2) || k + 1 == t.size()) std::fprintf(o, "\n");
    }
    std::fprintf(o,
        "        };\n"
        "        // clang-format on\n"
        "        static_assert( sizeof( kTable ) == kFloats * sizeof( float ), \"the table is the two grids\" );\n"
        "    }  // namespace PhotonSpecularAlbedo\n"
        "}  // namespace Ogre\n"
        "\n"
        "#endif\n");
    std::fclose(o);
    return 0;
}
