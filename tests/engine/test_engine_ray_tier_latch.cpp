// engine.ray_tier_latch — A FAILED RAY-TIER OPEN IS PUBLISHED ONCE AND LATCHED (NO-RAY-CUT-1 stage 5; the lead's ruling 2,
// spikes/p1-nrc1-s5/RULINGS.md). The device held every fact the one predicate asks (RayPredicate.h), so what can still fail
// at the tier's open is its own work - its pipelines - and that failure is a published error, latched: the open is
// ATTEMPTED ONCE over the frames, never a new / open / delete on every frame (OgreEngine::ensureRayTier, mRayTierFailed).
// THE FAILURE is the test door's one name that is not a device fact, JAHSHAKA_RAY_DENY=tier-open (RayPredicate.h
// kRayDenyTierOpen: RayQueryTier::open fails before anything is made). THE READING is the published count of attempts,
// RayQueryStatus::tierOpens, over kFrames frames.
//   THE CONTROL (no deny, the same frames): the device traces, the tier opens once (tierOpens 1), no error.
//   THE LAW (the deny): the device still answers ray query (the predicate is untouched), the open is attempted ONCE over
//   kFrames frames (tierOpens 1, not kFrames), and its error is PUBLISHED ONCE: one frame of the kFrames carries it
//   (PublishedEngineFrame::frameErrors, the frames' errors kept - 16 >= kFrames).
#include "jahshaka/engine/Engine.h"
#include "RayPredicate.h"
#include "../../irisgl/tests/support/enginetesthelpers.h"
#include <cstdio>
#include <cstdlib>
#include <string>
using namespace jahshaka::engine;

static int failures = 0;
#define CHECK(cond, ...) do { if (cond) { std::printf("ok:   "); std::printf(__VA_ARGS__); std::printf("\n"); } \
    else { std::printf("FAIL: "); std::printf(__VA_ARGS__); std::printf("\n"); ++failures; } std::fflush(stdout); } while (0)

/// Frames enough that a per-frame retry could not hide: each would count one attempt.
static constexpr int kFrames = 8;

struct Reading {
    bool made = false;
    bool available = false;
    unsigned long long opens = 0;
    int errorFrames = 0;   ///< the published frames whose error names the failed open
    std::string error;     ///< the first such text
};

static Reading run(const char *log)
{
    Reading out;
    enginetest::EngineOverrides o;
    o.realDestroy();
    std::string err;
    auto engine = Engine::create(enginetest::testEngineConfig(log, o), err);
    if (!engine) { std::printf("FAIL: engine create: %s\n", err.c_str()); return out; }
    Engine *e = engine.get();
    View *view = e->createOffscreenView("tier-latch", 64u, 64u, Colour(0, 0, 0), OffscreenContract::Live);
    Scene *scene = e->createScene("tier-latch");
    if (!view || !scene) { std::printf("FAIL: view/scene (%s)\n", e->lastError().c_str()); return out; }
    view->setScene(scene);
    enginetest::testCameraLookAt(view, Vec3(0.0f, 2.0f, 4.0f), Vec3(0.0f, 0.0f, 0.0f));
    enginetest::frames(e, kFrames);
    out.made = true;
    out.available = e->rayQueryAvailable();
    out.opens = scene->published().rayQuery.tierOpens;
    for (const auto &fe : e->published().frameErrors)
        if (fe.text.find("the ray-query tier failed to open") != std::string::npos) {
            if (!out.errorFrames++) out.error = fe.text;
        }
    return out;
}

int main()
{
    std::printf("== engine.ray_tier_latch: a failed ray-tier open is attempted once over %d frames, its error published\n",
                kFrames);
    std::fflush(stdout);
    unsetenv("JAHSHAKA_RAY_DENY");
    const Reading control = run("test-engine-ray-tier-latch-control-ogre.log");
    CHECK(control.made && control.available && control.opens == 1 && control.errorFrames == 0,
          "(control) without the deny the device traces and the tier opens once over %d frames (tierOpens %llu; %d "
          "frame(s) publish a failed open)", kFrames, control.opens, control.errorFrames);

    setenv("JAHSHAKA_RAY_DENY", detail::kRayDenyTierOpen, 1);
    const Reading denied = run("test-engine-ray-tier-latch-ogre.log");
    CHECK(denied.made && denied.available,
          "the tier-open deny leaves the predicate whole: the device still answers ray query (the view is made)");
    CHECK(denied.opens == 1,
          "THE LATCH: the failed open is attempted ONCE over %d frames (tierOpens %llu; a per-frame retry reads at least %d: "
          "the red once read 16, two asks a frame)", kFrames, denied.opens, kFrames);
    CHECK(denied.errorFrames == 1 && denied.error.find("tier-open") != std::string::npos,
          "...and its error is PUBLISHED ONCE: %d of %d frames carry it (\"%s\")", denied.errorFrames, kFrames,
          denied.error.c_str());
    unsetenv("JAHSHAKA_RAY_DENY");

    if (failures) std::printf("engine.ray_tier_latch: FAILED (%d)\n", failures);
    else std::printf("engine.ray_tier_latch: PASSED\n");
    return failures ? 1 : 0;
}
