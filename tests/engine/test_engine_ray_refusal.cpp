// engine.ray_refusal — A RENDERING DEVICE THAT FAILS A FACT THE RAY TIER NEEDS IS REFUSED ON EVERY PATH THAT MAKES IT
// (NO-RAY-CUT-1 stages 3 and 5). There is no rays-off route, so no engine path may hand back a view, a scene or a VR
// connection on such a device: createView (the window's device), createOffscreenView (the surfaceless window's), the
// POSTED createOffscreenView (EngineConfig::hostRecords: the app's path, adopted at the drain - adoptOffscreenView),
// createScene before any view (prepareDevice) and vrConnect (reached by vrProbe) each refuse with the ONE sentence naming
// the fact (RayPredicate.h kRayFacts), in lastError (in vrInfo's reason, its failure NoRayQuery; on the posted path in
// the frame's published refusal). Before stage 3 only prepareDevice refused; before stage 5 the facts RayQueryTier::open
// refused itself (the subgroup operations among them) were asked only after the view was made, and the frame drew on
// with no ray tier.
// THE DEVICE THAT FAILS A FACT is the fault injection JAHSHAKA_RAY_DENY=<fact> (OgreEngine::deviceRayQuery): the storage
// formats for paths (1)-(5) (the posted path is (5)), the compute subgroup operations - a fact the tier's open used to
// refuse - for (6). The CONTROL - the same paths without the deny, each SUCCEEDING, the posted view adopted with no
// refusal published - runs in a forked child before any engine exists. Each refused path is tested as the FIRST maker of
// its engine's device (a fresh engine), and then the other paths on the window's engine once the device is known.
#include "jahshaka/engine/Engine.h"
#include "jahshaka/engine/Vr.h"
#include "RayPredicate.h"
#include "../../irisgl/tests/support/enginetesthelpers.h"
#include <cstdio>
#include <cstdlib>
#include <string>
#include <sys/wait.h>
#include <unistd.h>
using namespace jahshaka::engine;

namespace streamingpicture {
bool openWindow(unsigned w, unsigned h, void **display, unsigned long *window);
void closeWindow(void *display, unsigned long window);
}

static int failures = 0;
#define CHECK(cond, ...) do { if (cond) { std::printf("ok:   "); std::printf(__VA_ARGS__); std::printf("\n"); } \
    else { std::printf("FAIL: "); std::printf(__VA_ARGS__); std::printf("\n"); ++failures; } std::fflush(stdout); } while (0)

static const detail::RayFactText &kStorage = detail::kRayFacts[unsigned(detail::RayFact::StorageFormats)];
static const detail::RayFactText &kSubgroup = detail::kRayFacts[unsigned(detail::RayFact::SubgroupOps)];
static const std::string kSentence = kStorage.sentence;

static std::unique_ptr<Engine> makeEngine(const char *log, void *display, bool vr, bool hostRecords = false)
{
    enginetest::EngineOverrides o;
    o.realDestroy();
    if (display) o.display(static_cast<NativeDisplayHandle>(reinterpret_cast<unsigned long long>(display)));
    if (vr) o.vr();
    EngineConfig cfg = enginetest::testEngineConfig(log, o);
    cfg.hostRecords = hostRecords;
    std::string err;
    auto e = Engine::create(cfg, err);
    if (!e) std::printf("FAIL: engine create: %s\n", err.c_str());
    return e;
}

static View *windowView(Engine *e, unsigned long window)
{
    return e->createView("refusal-window", static_cast<NativeWindowHandle>(window), 64u, 64u, Colour(0, 0, 0));
}

static View *offscreen(Engine *e)
{
    return e->createOffscreenView("refusal-offscreen", 64u, 64u, Colour(0, 0, 0), OffscreenContract::Live);
}

/// THE POSTED CREATE (the app's path): the handle at once, its adoption at the next frame's drain. The refusals the
/// frame published that carry `sentence`, and the running count of refused messages.
static int postedRefusals(Engine *e, const std::string &sentence, unsigned long long &refused)
{
    View *handle = offscreen(e);
    CHECK(handle != nullptr, "(posted) createOffscreenView hands back its handle at once (%s)", e->lastError().c_str());
    enginetest::frames(e, 1);
    int carrying = 0;
    for (const auto &r : e->published().refusals) carrying += r.text == sentence ? 1 : 0;
    refused = e->published().input.messagesRefused;
    return carrying;
}

/// THE CONTROL (a child process, no deny): every path succeeds - the row reads the paths at all, and the device has rays.
static int controlArm()
{
    void *display = nullptr;
    unsigned long window = 0;
    if (!streamingpicture::openWindow(64u, 64u, &display, &window)) { std::printf("FAIL: (control) no X display\n"); return 1; }
    {
        auto engine = makeEngine("test-engine-ray-refusal-control-ogre.log", display, false);
        if (!engine) return 1;
        Engine *e = engine.get();
        CHECK(windowView(e, window) != nullptr, "(control) createView makes a view without the deny (%s)", e->lastError().c_str());
        CHECK(e->rayQueryAvailable(), "(control) the device answers ray query without the deny");
        CHECK(offscreen(e) != nullptr, "(control) createOffscreenView makes a view (%s)", e->lastError().c_str());
        CHECK(e->createScene("refusal-scene") != nullptr, "(control) createScene makes a scene (%s)", e->lastError().c_str());
    }
    {
        auto engine = makeEngine("test-engine-ray-refusal-control-posted-ogre.log", nullptr, false, true);
        if (!engine) return 1;
        unsigned long long refused = 0;
        const int carrying = postedRefusals(engine.get(), kSentence, refused);
        CHECK(carrying == 0 && refused == 0 && engine->rayQueryAvailable(),
              "(control) the POSTED view is adopted: no refusal published (%d carrying the sentence, %llu refused), the "
              "device answers ray query", carrying, refused);
    }
    streamingpicture::closeWindow(display, window);
    // (vrProbe's control would reach the OpenXR runtime: VR is off on the rig - its refusal is read against the sentence)
    return failures;
}

static void expectRefused(Engine *e, bool refused, const char *what, const std::string &sentence = kSentence)
{
    CHECK(refused, "%s is refused", what);
    CHECK(e->lastError() == sentence, "...with the one sentence (lastError: \"%s\")", e->lastError().c_str());
}

int main()
{
    std::printf("== engine.ray_refusal: a rendering device that fails a fact the ray tier needs is refused on every path "
                "that makes it\n");
    std::fflush(stdout);
    unsetenv("JAHSHAKA_RAY_DENY");
    const pid_t child = fork();   // before any engine, window or thread exists in this process
    if (child == 0) std::exit(controlArm() ? 1 : 0);
    int status = 0;
    const bool waited = child > 0 && waitpid(child, &status, 0) == child;
    CHECK(waited && WIFEXITED(status) && WEXITSTATUS(status) == 0,
          "(control) the paths succeed on the same device without the deny (child exit %d)",
          waited && WIFEXITED(status) ? WEXITSTATUS(status) : -1);

    void *display = nullptr;
    unsigned long window = 0;
    if (!streamingpicture::openWindow(64u, 64u, &display, &window)) {
        std::printf("FAIL: no X display (DISPLAY must name the rig's Xvfb)\n");
        std::printf("engine.ray_refusal: FAILED (%d)\n", failures + 1);
        return 1;
    }
    setenv("JAHSHAKA_RAY_DENY", kStorage.name, 1);
    {   // (1) createView makes the device: refused; then the other three on the same (known) device
        auto engine = makeEngine("test-engine-ray-refusal-window-ogre.log", display, true);
        if (!engine) return 1;
        Engine *e = engine.get();
        expectRefused(e, windowView(e, window) == nullptr, "(1) createView (the window's device)");
        CHECK(!e->rayQueryAvailable() && e->rayQueryWhy() == kSentence,
              "(1) the device's answer: no ray query, its why the sentence");
        expectRefused(e, offscreen(e) == nullptr, "(1b) createOffscreenView on the refused device");
        expectRefused(e, e->createScene("refusal-scene") == nullptr, "(1c) createScene on the refused device");
        const bool vr = e->vrProbe();
        CHECK(!vr && e->vrInfo().failure == VrFailure::NoRayQuery && e->vrInfo().reason == kSentence,
              "(1d) vrProbe (vrConnect) on the refused device: refused, failure NoRayQuery, reason the sentence (\"%s\")",
              e->vrInfo().reason.c_str());
    }
    {   // (2) createOffscreenView makes the device (the surfaceless window)
        auto engine = makeEngine("test-engine-ray-refusal-offscreen-ogre.log", nullptr, false);
        if (!engine) return 1;
        expectRefused(engine.get(), offscreen(engine.get()) == nullptr, "(2) createOffscreenView as the device's first maker");
    }
    {   // (3) createScene before any view (prepareDevice)
        auto engine = makeEngine("test-engine-ray-refusal-scene-ogre.log", nullptr, false);
        if (!engine) return 1;
        expectRefused(engine.get(), engine->createScene("refusal-scene") == nullptr,
                      "(3) createScene before any view (prepareDevice)");
    }
    {   // (4) vrConnect makes the device (a host that asks before its first view)
        auto engine = makeEngine("test-engine-ray-refusal-vr-ogre.log", nullptr, true);
        if (!engine) return 1;
        const bool vr = engine->vrProbe();
        CHECK(!vr && engine->vrInfo().failure == VrFailure::NoRayQuery && engine->vrInfo().reason == kSentence,
              "(4) vrProbe (vrConnect) as the device's first maker: refused, failure NoRayQuery, reason the sentence (\"%s\")",
              engine->vrInfo().reason.c_str());
    }
    {   // (5) THE POSTED create (hostRecords, the app's path): the view is never adopted, the frame publishes the refusal
        auto engine = makeEngine("test-engine-ray-refusal-posted-ogre.log", nullptr, false, true);
        if (!engine) return 1;
        unsigned long long refused = 0;
        const int carrying = postedRefusals(engine.get(), kSentence, refused);
        CHECK(carrying == 1 && refused == 1 && !engine->rayQueryAvailable(),
              "(5) the POSTED createOffscreenView (adoptOffscreenView at the drain) is refused: one published refusal "
              "carrying the sentence (%d), %llu refused, the device answers no ray query", carrying, refused);
    }
    setenv("JAHSHAKA_RAY_DENY", kSubgroup.name, 1);
    {   // (6) A FACT THE TIER's OPEN USED TO REFUSE (the compute subgroup operations): refused at the first view now,
        // its sentence naming the fact
        auto engine = makeEngine("test-engine-ray-refusal-subgroup-ogre.log", nullptr, false);
        if (!engine) return 1;
        Engine *e = engine.get();
        expectRefused(e, offscreen(e) == nullptr, "(6) createOffscreenView on a device without the subgroup operations",
                      kSubgroup.sentence);
        CHECK(!e->rayQueryAvailable() && e->rayQueryWhy() == kSubgroup.sentence,
              "(6) the device's answer: no ray query, its why the subgroup fact's sentence (\"%s\")", e->rayQueryWhy().c_str());
    }
    streamingpicture::closeWindow(display, window);
    if (failures) std::printf("engine.ray_refusal: FAILED (%d)\n", failures);
    else std::printf("engine.ray_refusal: PASSED\n");
    return failures ? 1 : 0;
}
