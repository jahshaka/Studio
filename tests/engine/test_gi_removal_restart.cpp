// gi.removal_restart (GATHER-TRUTH-1 stages 9a and 9a2; spikes/gather-truth-1/residue/GROUND.md D-REMOVE, R-TEX) - A
// LIGHTING WRITE THE GATHER's HITS READ RESTARTS ITS SETTLE: a light's removal, and a texture that lands late.
//
// THE LAW: the gather's settled history holds samples of what its hits read; a change of that is a discontinuity the
// history cannot follow, and the scene's restart key (PhotonComponent::gatherRestartKey) moves with it, so the frame
// after it publishes GatherStatus::sinceRestart == 0.
//   (R) A REMOVAL: the removed lamp's light leaves every hit. It moves the scene's removal count, never its write
//       serial (EnginePrivate.h, mLightsRemoved: "a reader of the light set gates on the pair"); giLightingSerial
//       folds the pair.
//   (T) A LATE TEXTURE on a CARDED material: the cards captured while the map streamed hold the fallback. TWO folds
//       of gatherRestartKey each restart the gather at the landing, either one enough: the landing re-queues the cards
//       (PhotonGi.cpp settleTextureResidency -> the surface cache's noteMaterialChanged), which moves the cards'
//       invalidMaterial; and the frame becomes complete (OgreScene.cpp: a material awaiting its texture is term 8 of
//       the completeness; its end moves completionSerial). The law is the restart by any path, so the case's red-once
//       drops both. A roughness map: not a voxel input (OgreMaterials.cpp setPbrTexture), so no cascade rebuild
//       restarts it on the way. (The hits' own
//       material read, the voxeliser's pool, waits for the map's data before it copies it: PhotonVoxelMaterial.cpp
//       getPoolSliceIdxForTexture's waitForData - it never holds the fallback.)
// THE FIXTURE: a carded floor and one point lamp at Low, one small offscreen view; the gather over the store (declared).
//   CONTROL (a write restarts): at rest sinceRestart reads ABOVE zero; setLight on the lamp, one frame -> 0.
//   (T): the map bound under textures.residencyHold (the bind's own restart), held until the gather settles again
//   (sinceRestart >= settleFrames, ABOVE zero: the material still awaits its map); released: a restart within the frames
//   to the landing (the material awaits nothing) and one more.
//   (R): at rest again sinceRestart reads above zero; removeLight on the same lamp, one frame -> 0.
// THE BOUND: each wait for the rest stops at 40 x gather.settleFrames + 400 frames and reds if no rest came; the
// landing's watch stops at kLandBound frames.
// A fixture (the engine alone). Counted in frames.
#include "jahshaka/engine/Engine.h"
#include "jahshaka/engine/GiParams.h"
#include "jahshaka/engine/GiStatus.h"
#include "jahshaka/engine/Materials.h"
#include "jahshaka/engine/Published.h"
#include "../../irisgl/tests/support/enginetesthelpers.h"

#include <cstdio>
#include <string>
#include <vector>

using namespace jahshaka::engine;

static int failures = 0;
#define CHECK(cond, msg)                                                                                              \
    do {                                                                                                              \
        if (cond) std::printf("  ok   %s\n", msg);                                                                    \
        else { std::printf("  FAIL %s\n", msg); ++failures; }                                                         \
    } while (0)

/// The landing's watch: the arm is latched at a frame's start, the landing is the next settle's, the status a frame late.
static constexpr unsigned kLandBound = 8u;

int main()
{
    std::string err;
    const auto cfg = enginetest::testEngineConfig("test-gi-removal-restart-ogre.log");
    auto engine = Engine::create(cfg, err);
    if (!engine) { std::printf("FAIL: engine create: %s\n", err.c_str()); return 1; }
    Engine *e = engine.get();
    int frames = 1;
    View *view = e->createOffscreenView("removal_restart", 96, 96, Colour(0, 0, 0), OffscreenContract::Live);
    Scene *scene = e->createScene("removal_restart");
    if (!view || !scene) { std::printf("FAIL: view/scene\n"); return 1; }
    view->setScene(scene);
    scene->setAmbient(Colour(0, 0, 0), Colour(0, 0, 0));
    // THE FLOOR, CARDED, its material kept (the texture case binds a map to it)
    const NodeId floor = scene->createNode();
    MeshData md = enginetest::unitCubeMesh();
    md.cards = enginetest::boxCards(0.5f);
    const MeshId floorMesh = scene->createMesh(md);
    PbrParams fp;
    fp.albedo = Colour(0.6f, 0.6f, 0.6f);
    fp.metalness = 0.0f;
    fp.roughness = 0.9f;
    const MaterialId floorMat = scene->createPbrMaterial(fp);
    if (!floor || !floorMesh || !floorMat || !scene->attachMesh(floor, floorMesh, floorMat)) {
        std::printf("FAIL: the floor\n");
        return 1;
    }
    scene->setNodeTransform(floor, Vec3(0, -0.1f, 0), Quat(), Vec3(8.0f, 0.2f, 8.0f));
    const NodeId lamp = scene->createNode();
    scene->setNodeTransform(lamp, Vec3(0.0f, 2.0f, 0.0f), Quat(), Vec3(1, 1, 1));
    LightDesc l;
    l.type = LightType::Point;
    l.colour = Colour(1.0f, 1.0f, 1.0f);
    l.intensity = 4.0f;
    l.range = 8.0f;
    scene->setLight(lamp, l);
    enginetest::testCameraLookAt(view, Vec3(0.0f, 3.0f, 4.0f), Vec3(0.0f, 0.0f, 0.0f));
    GiParams gi;
    gi.mode = GiMode::Vct;
    gi.quality = GiQuality::Low;
    gi.cards = true;
    if (!scene->setGlobalIllumination(gi)) { std::printf("FAIL: the GI builds\n"); return 1; }
    // THE DECLARED ROUTE (CODING_RULES § 6): the view runs the GATHER over the voxel store and the cards, on frame 1.
    enginetest::declareRoutes(view, scene, enginetest::Routes().gather().store().cards(), "gi.removal_restart's view");
    e->waitForAsyncShaders();

    const auto step = [&] {
        enginetest::frames(e, 1);
        ++frames;
        return scene->published();
    };
    unsigned bound = 400u;
    // THE REST (bounded): true at the first published frame at rest.
    const auto rest = [&] {
        for (unsigned f = 0; f < bound; ++f)
            if (step().gi.giAtRest) return true;
        return false;
    };
    if (!rest()) { std::printf("FAIL: the scene never came to rest first\n"); return 1; }
    const unsigned n = scene->published().gi.gather.settleFrames;
    bound = 40u * n + 400u;
    std::printf("   gather.settleFrames %u; the bound %u frames a wait\n", n, bound);

    // CONTROL: a WRITE of the lamp restarts the settle (the instrument reads a restart it must see).
    const unsigned beforeWrite = scene->published().gi.gather.sinceRestart;
    l.intensity = 8.0f;
    scene->setLight(lamp, l);
    const unsigned afterWrite = step().gi.gather.sinceRestart;
    std::printf("   CONTROL setLight: sinceRestart %u -> %u\n", beforeWrite, afterWrite);
    CHECK(beforeWrite > 0u, "CONTROL: at rest the settle's count reads above zero");
    CHECK(afterWrite == 0u, "CONTROL: setLight on the lamp restarts the settle on the next frame");
    CHECK(rest(), "the rest came back within the bound after the write");

    // (T) A LATE TEXTURE on the carded floor
    e->setArm("textures.residencyHold", 1.0);
    step();   // (an arm is latched at a frame's start: the bind below reads it)
    std::vector<unsigned char> px(16u * 16u * 4u, 64u);
    const TextureId map = scene->createTexture(16u, 16u, px.data(), false);
    const bool mapBound = map && scene->setPbrTexture(floorMat, PbrTextureSlot::Roughness, map);
    // held until the gather settles again with the map still awaited
    unsigned awaiting = 0u, beforeLand = 0u;
    bool settledHeld = false;
    for (unsigned f = 0; f < bound && !settledHeld; ++f) {
        const PublishedFrame &p = step();
        awaiting = e->published().streaming.materialsAwaitingTexture;
        beforeLand = p.gi.gather.sinceRestart;
        settledHeld = awaiting > 0u && beforeLand >= n;
    }
    std::printf("   (T) held: the map bound %d, materials awaiting %u, sinceRestart %u\n", int(mapBound), awaiting, beforeLand);
    CHECK(mapBound && settledHeld && beforeLand > 0u,
          "(T) the map held: the gather settled again (its count above zero) with the material awaiting its map");
    e->setArm("textures.residencyHold", 0.0);   // THE MAP LANDS
    int landedAt = -1, restartAt = -1;
    for (unsigned f = 1; f <= kLandBound && (landedAt < 0 || int(f) <= landedAt + 1); ++f) {
        const PublishedFrame &p = step();
        if (landedAt < 0 && e->published().streaming.materialsAwaitingTexture == 0u) landedAt = int(f);
        if (restartAt < 0 && p.gi.gather.sinceRestart == 0u) restartAt = int(f);
    }
    std::printf("   (T) released: landed at +%d, the gather's restart at +%d\n", landedAt, restartAt);
    CHECK(landedAt > 0, "(T) the map landed within the watch");
    CHECK(restartAt > 0 && restartAt <= landedAt + 1,
          "(T) A LATE TEXTURE RESTARTS: the gather restarts by the frame after the landing");
    CHECK(rest(), "the rest came back within the bound after the landing");

    // (R) A REMOVAL of the lamp restarts it too.
    const unsigned beforeRemove = scene->published().gi.gather.sinceRestart;
    const bool removed = scene->removeLight(lamp);
    const unsigned afterRemove = step().gi.gather.sinceRestart;
    std::printf("   (R) removeLight: sinceRestart %u -> %u\n", beforeRemove, afterRemove);
    CHECK(removed && beforeRemove > 0u, "(R) at rest before the removal the settle's count reads above zero");
    CHECK(afterRemove == 0u, "(R) A REMOVAL RESTARTS: removeLight restarts the settle on the next frame");

    std::printf("\nframes %d\n", frames);
    if (failures) std::printf("gi.removal_restart: FAILED (%d)\n", failures);
    else std::printf("gi.removal_restart: PASSED\n");
    return failures ? 1 : 0;
}
