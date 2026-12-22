// gi.lobe_parity (MATERIAL-ENERGY-1 stage 4) - THE COUPLED DIFFUSE LOBE THE RAY JOBS COMPILE IS THE PIXEL'S, AND THE
// CARD's STORE AND READ GIVE IT BACK.
//
// THIS ROW RUNS THE SHIPPED TEXT ON THE GPU (Engine::giLaw(GiLaw::Lobe): rq_lobe_law.comp compiles the fork's JahBrdf and
// JahSpecularAlbedo as the build unwraps them for every ray job - jah_fork_brdf.glsl, jah_spec_albedo.glsl - and the
// card's read, jah_card_view.glsl, on the shipped table PhotonSpecularAlbedo::kTable) and holds it against the SAME fork
// text compiled as C++ (irisgl/tests/support/lobe_energy.h, engine.lobe_energy's mirror, on the same table). THE LAWS:
//   (1) PARITY: the GPU's coupled lobe g = a b / c, a = 1 - Es( mu_l ), b = 1 - Es( mu_v ), c = 1 - Es-bar, equals the
//       mirror's per channel within FLOAT ROUNDING, propagated: both evaluate the same text in float. Each Es is a
//       bilinear table read (two mixes of two mixes) times F0 and kS plus B - about 10 rounded operations on values
//       <= 1, each within half an ulp of 1, and the device may contract a multiply-add (one rounding fewer, never more) -
//       so each of a, b, c is off by at most d = 12 x 2^-24 ABSOLUTE, and g by ( b da + a db + g dc ) / c plus the
//       product's and the quotient's own roundings (2 x 2^-24 relative): kBar = d ( a + b + g ) / c + 4 x 2^-24 g.
//       The 1/c is the formula's own conditioning: a white mirror's c is 4e-5, where one ulp of Es moves g by 0.15 %.
//   (2) THE CARD's ROUTE: the relight's store at the mean view, 1 - Es( mu_l ) from the capture's encoding of the lobe
//       ( rgb = ( F0 - 0.04 ) kS / 0.96, a = kS; decoded F0 kS = 0.04 a + 0.96 rgb ), times the read's ONE view factor
//       ( 1 - Es( mu_v ) ) / ( 1 - Es-bar ) (jahCardViewRadiance) equals the GPU's own g within the same bar (the encoding's
//       round trip is two more rounded operations on F0 kS, inside d).
//   CONTROL (a pass of zeros is no proof): the lobe is not Lambert - its largest departure from 1 over the grid reads
//   above 0.1 (a white mirror's 1 - Es-bar is 4e-5 of Lambert's; a dielectric's grazing lift is a few %).
// The grid: mu_l, mu_v in { 0, 0.05, 0.3, 0.7, 1 }, r in { 0, 0.25, 0.5, 1 }, kS in { 1, 0.5 }, F0 in { 0.04,
// ( 0.9, 0.6, 0.3 ), 1 } - 600 questions, one dispatch.

#include "jahshaka/engine/Engine.h"
#include "jahshaka/engine/GiCards.h"
#include "../../irisgl/tests/support/enginetesthelpers.h"
#include "../../irisgl/tests/support/lobe_energy.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace jahshaka::engine;

int main()
{
    std::string err;
    const auto cfg = enginetest::testEngineConfig("test-gi-lobe-parity-ogre.log");
    auto engine = Engine::create(cfg, err);
    if (!engine) { std::printf("FAIL: engine create: %s\n", err.c_str()); return 1; }
    Engine *e = engine.get();
    View *view = e->createOffscreenView("lobeparity", 64, 64, Colour(0, 0, 0), OffscreenContract::Live);
    Scene *scene = e->createScene("lobeparity");
    view->setScene(scene);
    // THE ROUTE (R16): the law is one dispatch of its own, beside the empty scene's live view - which runs no chain route
    // and builds the cards' atlas (the frame's own record, frame 1: {cards})
    enginetest::declareRoutes(view, scene, enginetest::Routes().cards());
    enginetest::frames(e, 2);   // (the ray tier opens in a frame)

    struct Q { float muL, muV, r, kS; float F0[3]; };
    std::vector<Q> grid;
    std::vector<GiLawQuestion> qs;
    const float mus[5] = { 0.0f, 0.05f, 0.3f, 0.7f, 1.0f };
    const float rs[4] = { 0.0f, 0.25f, 0.5f, 1.0f };
    const float kSs[2] = { 1.0f, 0.5f };
    const float F0s[3][3] = { { 0.04f, 0.04f, 0.04f }, { 0.9f, 0.6f, 0.3f }, { 1.0f, 1.0f, 1.0f } };
    for (float muL : mus)
        for (float muV : mus)
            for (float r : rs)
                for (float kS : kSs)
                    for (const auto &f : F0s) {
                        const Q q{ muL, muV, r, kS, { f[0], f[1], f[2] } };
                        grid.push_back(q);
                        GiLawQuestion g;
                        g.q[0] = muL; g.q[1] = muV; g.q[2] = r; g.q[3] = kS;
                        g.u[0] = 0u;
                        std::memcpy(&g.u[1], q.F0, 3u * sizeof(float));
                        qs.push_back(g);
                    }
    std::vector<GiLawAnswer> as;
    if (!e->giLaw(GiLaw::Lobe, qs, as) || as.size() != qs.size()) {
        std::printf("FAIL: giLaw(Lobe): %s\n", e->takeLastError().c_str());
        return 1;
    }
    const double u = std::ldexp(1.0, -24);
    double worst1 = 0.0, worst2 = 0.0, departure = 0.0;
    std::string at1, at2;
    int fails = 0;
    for (size_t i = 0; i < grid.size(); ++i) {
        const Q &q = grid[i];
        const jahglsl::vec3 F0(q.F0[0], q.F0[1], q.F0[2]), kS(q.kS);
        const jahglsl::vec3 one(1.0f);
        const jahglsl::vec3 mirror = jahglsl::jahCoupledDiffuse(one - jahglsl::jahSpecularEs(q.muL, q.r, F0, kS),
                                                                one - jahglsl::jahSpecularEs(q.muV, q.r, F0, kS),
                                                                one - jahglsl::jahSpecularEsBar(q.r, F0, kS));
        const float m[3] = { mirror.x, mirror.y, mirror.z };
        const jahglsl::vec3 ta = one - jahglsl::jahSpecularEs(q.muL, q.r, F0, kS);
        const jahglsl::vec3 tb = one - jahglsl::jahSpecularEs(q.muV, q.r, F0, kS);
        const jahglsl::vec3 tc = one - jahglsl::jahSpecularEsBar(q.r, F0, kS);
        const float fa[3] = { ta.x, ta.y, ta.z }, fb[3] = { tb.x, tb.y, tb.z }, fc[3] = { tc.x, tc.y, tc.z };
        for (int c = 0; c < 3; ++c) {
            const double g = as[i].a[c], card = as[i].b[c];
            // (dg = ( b da + a db + g dc ) / c: the same bound, safe where a or b is 0)
            const double d = 12.0 * u;
            const double bar1 = d * (double(fa[c]) + double(fb[c]) + std::fabs(m[c])) / std::max(double(fc[c]), 1e-6) +
                                4.0 * u * std::fabs(m[c]);
            const double bar2 = bar1;
            const double s1 = std::fabs(g - m[c]) / bar1, s2 = std::fabs(card - g) / bar2;
            char where[160];
            std::snprintf(where, sizeof(where), "mu_l %.2f mu_v %.2f r %.2f kS %.1f F0 %.2f ch %d: gpu %.9g mirror %.9g card %.9g",
                          q.muL, q.muV, q.r, q.kS, q.F0[c], c, g, double(m[c]), card);
            if (!(s1 <= 1.0) || !(s2 <= 1.0)) {
                if (fails < 8) std::printf("FAIL: %s (parity %.3g, card %.3g of the bar)\n", where, s1, s2);
                ++fails;
            }
            if (!(s1 <= worst1)) { worst1 = s1; at1 = where; }
            if (!(s2 <= worst2)) { worst2 = s2; at2 = where; }
            departure = std::max(departure, std::fabs(g - 1.0));
        }
    }
    std::printf("(1) parity: worst %.3f of the bar at %s\n", worst1, at1.c_str());
    std::printf("(2) the card's route: worst %.3f of the bar at %s\n", worst2, at2.c_str());
    std::printf("control: the lobe's largest departure from Lambert %.4f (bar > 0.1)\n", departure);
    if (!(departure > 0.1)) { std::printf("FAIL: the control reads %.4f: the lobe is Lambert everywhere\n", departure); ++fails; }
    std::printf("%d questions, %d channel failures\n", int(grid.size()), fails);
    return fails ? 1 : 0;
}
