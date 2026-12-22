// gi.voxel_casters.object / gi.voxel_casters.light (GATHER-TRUTH-1 stage 7, the lead's ruling (b) and the owner's word,
// 2026-11-30) - WHAT CASTS IN THE RASTER SUN CASTS IN THE VOXELS' DIRECT, AND NOTHING ELSE: the light injection's shadow
// ray is the gathers' occupancy ray (jah_voxel_ray.glsl), and under JAH_VOX_RAY_CASTERS a face that casts no shadow stops
// nothing (FAR-SUN-1's caster share, VoxelMerge_piece_cs.any) - so a castShadows=false OBJECT leaves the floor under it
// lit while a casting one shadows it ("object"), and a light whose castShadows is off is unshadowed in the voxels as in
// the raster pass ("light").
//
// THE SCENE: a matte floor (top at y = 0), two 1.2 x 0.1 x 1.2 m slabs 0.8 m over it side by side - the CASTER at x -1,
// the NON-CASTER (setNodeCastShadow false) at x +1 - and a sun of 3 travelling (0.2, -1, 0.1); the GI's bounce OFF, so
// cascade 0's store holds the DIRECT alone.
// THE LAW. A directional sun has no falloff and the floor one normal and one albedo, so the direct is ONE value
// rho E N.L / pi on every unshadowed floor face, and 0 on a shadowed one (nothing else lights the store: no bounce, no
// emitter). Read as the mean of cascade 0's floor cells (the cells holding y = 0) over three patches - UNDER the caster
// and UNDER the non-caster (each the shadow's footprint, the slab displaced by 0.8 x the sun's slope, less 0.3 m: three
// of cascade 0's cells inside its edge) and OPEN (z 1.3 .. 1.8, past both slabs' shadows) - the ratios to OPEN are 0 or
// 1 up to the store's half-float rounding (2^-11): the bars 0.02 and 0.98 hold that and nothing else.
//   "object": UNDER the non-caster / OPEN >= 0.98 (it casts nothing); its CONTROL, UNDER the caster / OPEN <= 0.02
//   (the shadow ray stops at a caster: the reading is not a store that marches nothing).
//   "light": the sun's castShadows off - UNDER the caster / OPEN >= 0.98 and UNDER the non-caster / OPEN >= 0.98.
// RED FIRST: "object" with JAH_VOX_RAY_CASTERS unbound (the non-caster shadows: under / open 0); "light" before the
// injection read the light's castShadows (the caster shadows: 0). Both kept in spikes/m1d/red-once/.

#include "jahshaka/engine/Engine.h"
#include "jahshaka/engine/GiParams.h"
#include "jahshaka/engine/GiStatus.h"
#include "jahshaka/engine/GiVoxels.h"
#include "jahshaka/engine/Lights.h"
#include "jahshaka/engine/Materials.h"
#include "jahshaka/engine/Published.h"
#include "../../irisgl/tests/support/enginetesthelpers.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
using namespace jahshaka::engine;

namespace {
int g_fail = 0;
void check(bool ok, const char *what)
{
    std::printf("%s %s\n", ok ? "  ok  " : "  FAIL", what);
    if (!ok) ++g_fail;
}
struct Patch {
    double sum = 0.0;
    int n = 0;
    double mean() const { return n > 0 ? sum / n : 0.0; }
};
}   // namespace

int main(int argc, char **argv)
{
    const std::string arm = argc > 1 ? argv[1] : "object";
    if (arm != "object" && arm != "light") { std::printf("FAIL: the arm is object or light, not '%s'\n", arm.c_str()); return 2; }
    std::string err;
    auto engine = Engine::create(enginetest::testEngineConfig("test-gi-voxel-casters-ogre.log"), err);
    if (!engine) { std::printf("FAIL: engine: %s\n", err.c_str()); return 1; }
    Engine *e = engine.get();
    int frames = 1;
    const auto run = [&](int n) { enginetest::frames(e, n); frames += n; };
    View *view = e->createOffscreenView("voxel_casters", 128, 128, Colour(0, 0, 0), OffscreenContract::StillPicture);
    Scene *scene = e->createScene("voxel_casters");
    if (!view || !scene) { std::printf("FAIL: view/scene\n"); return 1; }
    view->setScene(scene);
    view->setShadows(true);
    const Colour grey(0.6f, 0.6f, 0.6f);
    enginetest::leakroom::addSlab(scene, grey, Vec3(0.0f, -0.2f, 0.0f), Vec3(8.0f, 0.4f, 8.0f));
    const NodeId caster = enginetest::leakroom::addSlab(scene, grey, Vec3(-1.0f, 0.85f, 0.0f), Vec3(1.2f, 0.1f, 1.2f));
    const NodeId nonCaster = enginetest::leakroom::addSlab(scene, grey, Vec3(1.0f, 0.85f, 0.0f), Vec3(1.2f, 0.1f, 1.2f));
    if (!caster || !nonCaster) { std::printf("FAIL: the slabs\n"); return 1; }
    scene->setNodeCastShadow(nonCaster, false);
    const Vec3 sunDir(0.2f, -1.0f, 0.1f);
    const NodeId sun = enginetest::addDirectionalLight(scene, sunDir, 3.0f);
    if (!sun) { std::printf("FAIL: the sun\n"); return 1; }
    if (arm == "light") {
        // the sun as addDirectionalLight made it, its castShadows off
        LightDesc l;
        l.type = LightType::Directional;
        l.colour = Colour(1.f, 1.f, 1.f);
        l.intensity = 3.0f / 3.14159265358979323846f;
        l.castShadows = false;
        if (!scene->setLight(sun, l)) { std::printf("FAIL: the sun's castShadows\n"); return 1; }
    }
    GiParams gi;
    gi.mode = GiMode::Vct;
    gi.quality = GiQuality::High;
    gi.ddgi = GiToggle::On;
    gi.cards = true;
    gi.bounces = false;   // the store holds the direct alone (THE LAW)
    gi.updateBudget = 0;
    if (!scene->setGlobalIllumination(gi)) { std::printf("FAIL: the GI builds\n"); return 1; }
    const enginetest::Routes measured = enginetest::Routes().gather().field().cards().store().paused();
    enginetest::declareRoutes(view, scene, measured, "the view (the floor)");
    enginetest::testCameraLookAt(view, Vec3(0.0f, 2.5f, 3.5f), Vec3(0.0f, 0.0f, 0.5f));
    e->waitForAsyncShaders();

    // THE REST (gi.photon_window's): the chain owes nothing, the cache admitted and relit nothing, for 30 frames in a row
    unsigned long long relights = ~0ull, admitted = ~0ull;
    int quiet = 0, f = 0;
    for (; f < 1200 && quiet < 30; ++f) {
        run(1);
        const GiStatus g = scene->published().gi;
        const bool cardsStill = g.cards.built && g.cards.relights == relights && g.cards.admitted == admitted &&
                                g.cards.queueLength == 0u;
        relights = g.cards.relights;
        admitted = g.cards.admitted;
        quiet = !g.chainOwed && !g.feedbackOwed && cardsStill && !g.ifdWorking ? quiet + 1 : 0;
    }
    check(quiet >= 30, "the scene comes to rest (bound: 1200 frames)");

    // THE PATCHES: each slab's shadow footprint (its centre displaced by 0.8 m x the sun's slope) less 0.3 m, and OPEN
    const double sx = 0.8 * sunDir.x / -sunDir.y, sz = 0.8 * sunDir.z / -sunDir.y;
    Patch underCaster, underNon, open;
    GiVoxelVolume v;
    if (!scene->giVoxelLight(0, v) || !v.available) { std::printf("FAIL: cascade 0's store\n"); return 1; }
    for (int z = 0; z < v.depth; ++z)
        for (int y = 0; y < v.height; ++y)
            for (int x = 0; x < v.width; ++x) {
                const size_t i = ((size_t(z) * v.height + y) * v.width + x) * 4u;
                const float cOcc = v.light[i + 3];
                if (!(cOcc > 0.0f)) continue;
                const double cx = v.origin[0] + (x + 0.5) * v.cell[0], cy = v.origin[1] + (y + 0.5) * v.cell[1],
                             cz = v.origin[2] + (z + 0.5) * v.cell[2];
                if (!(cy - 0.5 * v.cell[1] <= 0.0 && cy + 0.5 * v.cell[1] > 0.0)) continue;
                const double L = std::max(v.light[i], std::max(v.light[i + 1], v.light[i + 2])) / cOcc;
                if (std::fabs(cz - sz) <= 0.3 && std::fabs(cx - (-1.0 + sx)) <= 0.3) { underCaster.sum += L; ++underCaster.n; }
                else if (std::fabs(cz - sz) <= 0.3 && std::fabs(cx - (1.0 + sx)) <= 0.3) { underNon.sum += L; ++underNon.n; }
                else if (cz >= 1.3 && cz <= 1.8 && std::fabs(cx) <= 1.5) { open.sum += L; ++open.n; }
            }
    std::printf("   cascade 0's floor cells: under the caster %d (mean %.6f), under the non-caster %d (mean %.6f), open %d "
                "(mean %.6f); at rest after %d frames\n",
                underCaster.n, underCaster.mean(), underNon.n, underNon.mean(), open.n, open.mean(), f);
    check(underCaster.n > 0 && underNon.n > 0 && open.n > 0 && open.mean() > 0.0, "every patch read, the open floor lit");
    const double rC = open.mean() > 0.0 ? underCaster.mean() / open.mean() : 0.0;
    const double rN = open.mean() > 0.0 ? underNon.mean() / open.mean() : 0.0;
    std::printf("   under the caster / open %.4f, under the non-caster / open %.4f\n", rC, rN);
    if (arm == "object") {
        check(rN >= 0.98, "a castShadows=false object casts no sun shadow in the voxels' direct (>= 0.98 of the open floor)");
        check(rC <= 0.02, "the control: a casting object shadows it (<= 0.02 of the open floor)");
    } else {
        check(rC >= 0.98, "a light whose castShadows is off: the casting object's floor unshadowed (>= 0.98)");
        check(rN >= 0.98, "...and the non-caster's (>= 0.98)");
    }
    if (g_fail) { std::printf("FAIL (%d failures, %d frames)\n", g_fail, frames); return 1; }
    std::printf("PASS (%d frames)\n", frames);
    return 0;
}
