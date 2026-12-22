// engine.compute_share_throw — A COMPUTE CREATE THAT THROWS GIVES ITS SHARE CLAIM BACK (SHADER-SYSTEM-1, batch 2's final
// read R3). The Vulkan render system's compute create (fork VulkanRenderSystem::_hlmsComputePipelineStateObjectCreated,
// stage 7.7's share) CLAIMS the content's entry (`building`) before it makes the root layout's handles and the driver's
// pipeline; a waiter for the same content sleeps until the claim is given back. createVulkanHandles THROWS on a root
// layout the global binding table cannot hold (OgreVulkanRootLayout.cpp: a set's texture range past NUM_BIND_TEXTURES,
// 128): before the exit guard that throw kept the claim, and the next create of the same content waited forever.
// THE INPUT: a compute program whose root layout's one set (not baked) needs 129 texture slots - the table holds 128.
// THE SCRIPT: one engine (an offscreen view, so the device is whole); the program compiled; its create on the main thread
// (it throws), then the same create on a worker thread while the main thread renders frames.
// THE LAWS:
//  CONTROL: the first create THROWS the layout's refusal (its text names the root layout's set) - else nothing below
//      is the case.
//  (1) THE CLAIM GIVEN BACK: the second create of the same content, on a worker, RETURNS (by the same refusal) before
//      the main thread has rendered kFrameCap frames - THE BOUND IS AN EVENT OF THE ROW's OWN (its frames), never a wall
//      margin; it returns before the first. RED with the guard removed: the worker waits on the share for ever; the
//      row prints its FAIL and ends the process at once (the waiter cannot be joined).
#include "jahshaka/engine/Engine.h"
#include "../../irisgl/tests/support/enginetesthelpers.h"

#include <OgreException.h>
#include <OgreHighLevelGpuProgram.h>
#include <OgreHighLevelGpuProgramManager.h>
#include <OgreHlmsPso.h>
#include <OgreRenderSystem.h>
#include <OgreResourceGroupManager.h>
#include <OgreRoot.h>
#include <OgreRootLayout.h>

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>

using namespace jahshaka::engine;

static int failures = 0;
#define CHECK(cond, ...) do { if (cond) { std::printf("ok:   "); std::printf(__VA_ARGS__); std::printf("\n"); } \
    else { std::printf("FAIL: "); std::printf(__VA_ARGS__); std::printf("\n"); ++failures; } std::fflush(stdout); } while (0)

/// The worker's bound, in the main thread's frames (the fixed create returns before the first).
static constexpr int kFrameCap = 120;

static const char *kSource =
    "#version 450\n"
    "layout( local_size_x = 1, local_size_y = 1, local_size_z = 1 ) in;\n"
    "void main() {}\n";

enum CreateEnd { Running = 0, Refused, Made, OtherThrow };

/// One create of `pso`'s content: how it ended, and the refusal's text.
static CreateEnd createOnce(Ogre::HlmsComputePso &pso, std::string &what)
{
    try {
        Ogre::Root::getSingleton().getRenderSystem()->_hlmsComputePipelineStateObjectCreated(&pso);
        return Made;
    } catch (const Ogre::Exception &e) {
        what = e.getDescription();
        return what.find("Root layout set") != std::string::npos ? Refused : OtherThrow;
    }
}

int main()
{
    std::printf("== engine.compute_share_throw: a compute create that throws gives its share claim back\n");
    EngineConfig cfg = enginetest::testEngineConfig("test-compute-share-throw-ogre.log");
    std::string err;
    auto engine = Engine::create(cfg, err);
    CHECK(engine != nullptr, "engine created (%s)", err.c_str());
    if (!engine) return 1;
    Engine *e = engine.get();
    View *v = e->createOffscreenView("compute-share-throw", 64, 64, Colour(0, 0, 0), OffscreenContract::Live);
    Scene *s = v ? e->createScene("compute-share-throw") : nullptr;
    CHECK(s != nullptr, "an offscreen view and its scene (%s)", e->lastError().c_str());
    if (!s) return 1;
    v->setScene(s);
    v->setCamera(enginetest::testCameraDescLookAt(Vec3(0.0f, 1.6f, 3.0f), Vec3(0.0f, 0.5f, 0.0f)));
    enginetest::frames(e, 1);

    // THE INPUT: one set, not baked, its texture range ending at 129 (the table holds NUM_BIND_TEXTURES = 128)
    Ogre::HighLevelGpuProgramPtr gp = Ogre::HighLevelGpuProgramManager::getSingleton().createProgram(
        "jahshaka/test/compute_share_throw", Ogre::ResourceGroupManager::INTERNAL_RESOURCE_GROUP_NAME, "glslvk",
        Ogre::GPT_COMPUTE_PROGRAM);
    gp->setSource(kSource);
    {
        Ogre::RootLayout rootLayout;
        rootLayout.mCompute = true;
        rootLayout.mBaked[0] = false;
        rootLayout.mDescBindingRanges[0][Ogre::DescBindingTypes::Texture].end = 129u;
        gp->setRootLayout(gp->getType(), rootLayout);
    }
    gp->load();
    CHECK(gp->isLoaded() && !gp->hasCompileError(), "the program compiled (an empty compute main)");
    if (!gp->isLoaded() || gp->hasCompileError()) return 1;

    Ogre::HlmsComputePso first;
    first.initialize();
    first.computeShader = gp;
    std::string whatFirst;
    const CreateEnd endFirst = createOnce(first, whatFirst);
    std::printf("    the first create: %s (%s)\n",
                endFirst == Refused ? "refused" : endFirst == Made ? "made" : "another throw", whatFirst.c_str());
    CHECK(endFirst == Refused, "CONTROL: the first create throws the root layout's refusal");
    if (endFirst != Refused) return 1;

    // (1) the same content again, on a worker: it must not wait on the first create's claim
    std::atomic<int> endSecond{ Running };
    std::string whatSecond;
    Ogre::HlmsComputePso second;
    second.initialize();
    second.computeShader = gp;
    std::thread worker([&] { endSecond.store(createOnce(second, whatSecond)); });
    int f = 0;
    for (; f < kFrameCap && endSecond.load() == Running; ++f) enginetest::frames(e, 1);
    const int end = endSecond.load();
    std::printf("    the second create (a worker): %s after %d frame(s) of the main thread\n",
                end == Running ? "STILL WAITING" : end == Refused ? "refused" : end == Made ? "made" : "another throw", f);
    CHECK(end != Running, "(1) the second create of the same content returned within %d frames (it waited on no claim)",
          kFrameCap);
    if (end == Running) {
        // the waiter cannot be joined: the verdict now, the process ended where it stands
        std::printf("engine.compute_share_throw: FAIL (%d)\n", failures);
        std::fflush(stdout);
        std::_Exit(1);
    }
    worker.join();
    CHECK(end == Refused, "(1) it returned by the same refusal (%s)", whatSecond.c_str());

    Ogre::HighLevelGpuProgramManager::getSingleton().remove(gp->getHandle());
    enginetest::poseRegistry().erase(s);
    if (failures) std::printf("engine.compute_share_throw: FAIL (%d)\n", failures);
    else std::printf("engine.compute_share_throw: PASS\n");
    return failures ? 1 : 0;
}
