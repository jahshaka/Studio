// gi.hit_on_plane (SKY-LEAK-1, the lead's ruling 12) — A HIT ON A TEXEL PLANE READS THE FACE'S OWN LIGHT; A HIT OFF IT
// READS ITS OWN TEXEL. The hit's store read (jah_rq_hit.glsl jahVoxelRadiance, the shipped include, through
// Engine::giLaw's test-only job rq_share_law.comp, mode 2) takes the texel holding the hit and the texel across ONLY for
// a hit ON the plane the two share (within 1e-4 of a texel), the one whose half facing the ray covers more. The voxeliser
// is half-open: a face ON a texel plane belongs to the texel ABOVE it, so a hit computed a float's breadth below that
// plane lies in the texel below and must still read the face (the case gi.hit_voxel guarded until TEST-CUT-1 stage 4;
// HIT-SHADE-1's F-A: a crate's face on a texel plane read the empty interior). Off the plane, every face of the texel
// across lies at least the hit's distance away - never the surface hit - so the hit reads its own texel (SKY-LEAK-1:
// the texel across a sealed room's inner face held the shell's sky-lit outer face).
// THE FIXTURE STORE (rq_share_law.comp mode 2): one cascade of 16^3 unit cells; a +y face ON the plane y = 8 in cell 8
// (its +y half: coverage 1, radiance 1) over cell 7, whose +y half holds another surface (coverage 0.5, radiance 0.25).
// A hit with normal +y at height y. THE LAWS (exact: each read is one half's radiance, premultiplied over its coverage):
//   (on)    y = 8 and y = 8 - 5e-5 (ON the plane, the second a float's breadth below it, inside cell 7): radiance 1;
//   (off)   y = 8 - 1e-3, 7.5 and 7.2 (inside cell 7, off the plane): radiance 0.25 - its own texel, never the face above;
//   (above) y = 8.5: radiance 1.
// RED ONCE (spikes/sky-leak-1/red-once/gi.hit_on_plane.txt): with the on-plane branch removed the y = 8 - 5e-5 hit read
// cell 7's 0.25.
#include "jahshaka/engine/Engine.h"
#include "jahshaka/engine/GiCards.h"
#include "../support/enginetesthelpers.h"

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

    struct Case { float y; float want; const char *law; };
    const Case cases[] = {
        { 8.0f, 1.0f, "on: the plane itself" },
        { 8.0f - 5e-5f, 1.0f, "on: a float's breadth below the plane (inside cell 7)" },
        { 8.0f - 1e-3f, 0.25f, "off: 1e-3 of a cell below the plane" },
        { 7.5f, 0.25f, "off: the middle of cell 7" },
        { 7.2f, 0.25f, "off: low in cell 7" },
        { 8.5f, 1.0f, "above: the middle of cell 8" },
    };
    std::vector<GiLawQuestion> qs;
    for (const Case &c : cases) {
        GiLawQuestion q;
        q.q[0] = c.y;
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
        std::printf("%s (%s) y %.6f: radiance %.7f, the law %.4f\n", ok ? "ok:" : "FAIL:", c.law, double(c.y),
                    double(got), double(c.want));
        fails += !ok;
    }
    std::printf("gi.hit_on_plane: %s\n", fails ? "FAIL" : "PASS");
    std::fflush(stdout);
    return fails ? 1 : 0;
}
