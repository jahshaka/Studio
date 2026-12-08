// gi.removal_restart (GATHER-TRUTH-1 stage 9a; spikes/gather-truth-1/residue/GROUND.md D-REMOVE) - A LIGHT's REMOVAL
// RESTARTS THE GATHER's SETTLE, as a light's write does.
//
// THE LAW: the gather's settled history holds samples of every lamp its hits read; a removed lamp's light is a
// discontinuity the history cannot follow, exactly as a write of that lamp's parameters is. So the scene's restart key
// (PhotonComponent::gatherRestartKey, through giLightingSerial) moves at a removal, and the frame after it publishes
// GatherStatus::sinceRestart == 0. The removal moves the scene's removal count, never its write serial (EnginePrivate.h,
// mLightsRemoved: "a reader of the light set gates on the pair"); giLightingSerial folds the pair.
// THE FIXTURE: a floor and one point lamp at Low, one small offscreen view; the gather over the voxel store (declared).
//   CONTROL (a write restarts): at rest sinceRestart reads ABOVE zero; setLight on the lamp, one frame -> 0.
//   THE LAW (a removal restarts): at rest again sinceRestart reads above zero; removeLight on the same lamp, one
//   frame -> 0.
// THE BOUND: each wait for the rest stops at 40 x gather.settleFrames + 400 frames and reds if no rest came.
// A fixture (the engine alone). Counted in frames.
#include "jahshaka/engine/Engine.h"
#include "jahshaka/engine/GiParams.h"
#include "jahshaka/engine/GiStatus.h"
#include "jahshaka/engine/Published.h"
#include "../support/enginetesthelpers.h"

#include <cstdio>
#include <string>

using namespace jahshaka::engine;

static int failures = 0;
#define CHECK(cond, msg)                                                                                              \
    do {                                                                                                              \
        if (cond) std::printf("  ok   %s\n", msg);                                                                    \
        else { std::printf("  FAIL %s\n", msg); ++failures; }                                                         \
    } while (0)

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
    enginetest::leakroom::addSlab(scene, Colour(0.6f, 0.6f, 0.6f), Vec3(0, -0.1f, 0), Vec3(8.0f, 0.2f, 8.0f));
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
    if (!scene->setGlobalIllumination(gi)) { std::printf("FAIL: the GI builds\n"); return 1; }
    // THE DECLARED ROUTE (CODING_RULES § 6): the view runs the GATHER over the voxel store, asserted on frame 1.
    enginetest::declareRoutes(view, scene, enginetest::Routes().gather().store(), "gi.removal_restart's view");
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

    // THE LAW: a REMOVAL of the same lamp restarts it too.
    CHECK(rest(), "the rest came back within the bound after the write");
    const unsigned beforeRemove = scene->published().gi.gather.sinceRestart;
    const bool removed = scene->removeLight(lamp);
    const unsigned afterRemove = step().gi.gather.sinceRestart;
    std::printf("   removeLight: sinceRestart %u -> %u\n", beforeRemove, afterRemove);
    CHECK(removed && beforeRemove > 0u, "at rest before the removal the settle's count reads above zero");
    CHECK(afterRemove == 0u, "A REMOVAL RESTARTS: removeLight restarts the settle on the next frame");

    std::printf("\nframes %d\n", frames);
    if (failures) std::printf("gi.removal_restart: FAILED (%d)\n", failures);
    else std::printf("gi.removal_restart: PASSED\n");
    return failures ? 1 : 0;
}
