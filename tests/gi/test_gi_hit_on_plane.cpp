// gi.hit_on_plane (SKY-LEAK-1, the lead's ruling 12) — A HIT ON A TEXEL PLANE READS THE FACE'S OWN LIGHT; A HIT OFF IT
// READS ITS OWN TEXEL. The hit's store read (jah_rq_hit.glsl jahVoxelRadiance, the shipped include, through
// Engine::giLaw's test-only job rq_share_law.comp, mode 2) takes the texel holding the hit and the texel across ONLY for
// a hit ON the plane the two share (within 1e-4 of a texel), the one whose half facing the ray covers more. The voxeliser
// is half-open: a face ON a texel plane belongs to the texel ABOVE it, so a hit computed a float's breadth below that
// plane lies in the texel below and must still read the face (the case gi.hit_voxel guarded until TEST-CUT-1 stage 4;
// HIT-SHADE-1's F-A: a crate's face on a texel plane read the empty interior). Off the plane, every face of the texel
// across lies at least the hit's distance away - never the surface hit - so the hit reads its own texel (SKY-LEAK-1:
// the texel across a sealed room's inner face held the shell's sky-lit outer face).
// THE FIXTURE STORE (rq_share_law.comp mode 2): one cascade of 16^3 cells; a +y face ON the plane between cells 7 and 8,
// in cell 8 (its +y half: coverage 1, radiance 1), over cell 7, whose +y half holds another surface (coverage 0.5,
// radiance 0.25) and whose -y half is OPAQUE (coverage 1): the ray's opacity, which counts both halves, TIES the two
// cells (1 and 1) where the facing halves do not (1 against 0.5) - so the pick by the facing half (ruling 7) and the
// deleted pick by the ray's opacity answer differently (the lead's ruling 14). A hit with normal +y at height y. THE LAWS
// (exact: each read is one half's radiance, premultiplied over its coverage):
//   (on)    the plane itself and a hit a float's breadth below it (inside cell 7): radiance 1 - the face's own light;
//   (off)   1e-3 of a cell below the plane, the middle and the low part of cell 7: radiance 0.25 - its own texel;
//   (above) the middle of cell 8: radiance 1;
//   (far)   THE SAME PLANE 50 m and 100 m from the world origin at cascade 0's cell (0.078125 m, Epic's: the lead's ruling
//           15 - VR worlds are large): a hit THREE ULPS of its height below the plane (inside the four-ulp bound of a hit's
//           float error, jah_rq_finite.glsl kRayFloatUlps) reads the face (1); one 2e-3 of a cell below reads its own
//           texel (0.25).
// RED ONCE (spikes/sky-leak-1/red-once/): gi.hit_on_plane.txt - the on-plane branch removed: the float's-breadth hit read
// cell 7's 0.25; gi.hit_on_plane-criterion.txt - the pick back to the ray's opacity: the tie keeps cell 7 (0.25);
// gi.hit_on_plane-far.txt - the window a fixed 1e-4 of a texel: the far hits read 0.25.
#include "jahshaka/engine/Engine.h"
#include "jahshaka/engine/PhotonStatus.h"
#include "../../irisgl/tests/support/enginetesthelpers.h"

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

using namespace jahshaka::engine;

int main()
{
    std::string err;
    const auto cfg = enginetest::testEngineConfig("test-gi-hit-on-plane-ogre.log");
    auto engine = Engine::create(cfg, err);
    if (!engine) { std::printf("FAIL: engine create: %s\n", err.c_str()); return 1; }
    Engine *e = engine.get();
    View *view = e->createOffscreenView("onplane", 64, 64, Colour(0, 0, 0), OffscreenContract::Live);
    Scene *scene = e->createScene("onplane");
    view->setScene(scene);
    // THE ROUTE (R16): the view runs none - an empty scene; the law is the fixture job's, dispatched on its own
    enginetest::declareRoutes(view, scene, enginetest::Routes());
    enginetest::frames(e, 2);   // (the ray tier opens in a frame)

    struct Case { float y, y0, cell, want; std::string law; };
    std::vector<Case> cases = {
        { 8.0f, 0.0f, 1.0f, 1.0f, "on: the plane itself" },
        { 8.0f - 5e-5f, 0.0f, 1.0f, 1.0f, "on: a float's breadth below the plane (inside cell 7)" },
        { 8.0f - 1e-3f, 0.0f, 1.0f, 0.25f, "off: 1e-3 of a cell below the plane" },
        { 7.5f, 0.0f, 1.0f, 0.25f, "off: the middle of cell 7" },
        { 7.2f, 0.0f, 1.0f, 0.25f, "off: low in cell 7" },
        { 8.5f, 0.0f, 1.0f, 1.0f, "above: the middle of cell 8" },
    };
    const float c0 = 0.078125f;   // (cascade 0's cell at Epic)
    for (const float y0 : { 50.0f, 100.0f }) {
        const float plane = y0 + 8.0f * c0;
        float below = plane;
        for (int u = 0; u < 3; ++u) below = std::nextafter(below, 0.0f);
        char law[160];
        std::snprintf(law, sizeof(law), "far: %.0f m, three ulps (%.3g m) below the plane", double(y0), double(plane - below));
        cases.push_back({ below, y0, c0, 1.0f, law });
        std::snprintf(law, sizeof(law), "far: %.0f m, 2e-3 of a cell below the plane", double(y0));
        cases.push_back({ plane - 2e-3f * c0, y0, c0, 0.25f, law });
    }
    std::vector<GiLawQuestion> qs;
    for (const Case &c : cases) {
        GiLawQuestion q;
        q.q[0] = c.y;
        q.q[1] = c.y0;
        q.q[2] = c.cell;
        q.u[0] = 2u;
        qs.push_back(q);
    }
    std::vector<GiLawAnswer> as;
    if (!e->giLaw(GiLaw::Share, qs, as) || as.size() != qs.size()) {
        std::printf("FAIL: giLaw(Share): %s\n", e->takeLastError().c_str());
        return 1;
    }
    int fails = 0;
    for (size_t i = 0; i < qs.size(); ++i) {
        const Case &c = cases[i];
        const float got = as[i].a[0];
        // (exact up to the read's float arithmetic: premultiplied light over its coverage, times the plane's opacity
        // over the same coverage - a few ulps)
        const bool ok = std::fabs(got - c.want) <= 1e-5f * c.want;
        std::printf("%s (%s) y %.6f: radiance %.7f, the law %.4f\n", ok ? "ok:" : "FAIL:", c.law.c_str(), double(c.y),
                    double(got), double(c.want));
        fails += !ok;
    }
    std::printf("gi.hit_on_plane: %s\n", fails ? "FAIL" : "PASS");
    std::fflush(stdout);
    return fails ? 1 : 0;
}
