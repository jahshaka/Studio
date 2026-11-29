// engine.ray_refusal — A RENDERING DEVICE WITHOUT RAY QUERY IS REFUSED ON EVERY PATH THAT MAKES IT (NO-RAY-CUT-1 stage 3,
// R1). There is no rays-off route, so no engine path may hand back a view, a scene or a VR connection on such a device:
// createView (the window's device), createOffscreenView (the surfaceless window's), createScene before any view
// (prepareDevice) and vrConnect (reached by vrProbe) each refuse with the ONE sentence (RayPredicate.h kRayQueryRefusal), in lastError
// (and in vrInfo's reason, its failure DeviceMismatch). Before the stage only prepareDevice refused: createOffscreenView drew frames
// on a refused device (test_rt_reflect's deleted --format-check: "the frames draw either way").
// THE DEVICE WITHOUT RAY QUERY is the stage-2 fault injection JAHSHAKA_RAY_DENY_STORAGE_FORMAT=R32G32_UINT (the device
// cannot store the reflection's state texel: OgreRayQuery.cpp rayStorageFormatRefused). The device's answer is asked once
// per PROCESS (a static per physical device), so the CONTROL - the same paths without the deny, each SUCCEEDING - runs in a
// forked child before any engine exists. Each refused path is tested as the FIRST maker of its engine's device (a fresh
// engine), and then the other paths on the window's engine once the device is known.
#include "jahshaka/engine/Engine.h"
#include "jahshaka/engine/Vr.h"
#include "RayPredicate.h"
#include "../support/enginetesthelpers.h"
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

static const std::string kSentence = detail::kRayQueryRefusal;

static std::unique_ptr<Engine> makeEngine(const char *log, void *display, bool vr)
{
    enginetest::EngineOverrides o;
    o.realDestroy();
    if (display) o.display(static_cast<NativeDisplayHandle>(reinterpret_cast<unsigned long long>(display)));
    if (vr) o.vr();
    std::string err;
    auto e = Engine::create(enginetest::testEngineConfig(log, o), err);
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

/// THE CONTROL (a child process, no deny): every path succeeds - the row reads the paths at all, and the device has rays.
static int controlArm()
{
    void *display = nullptr;
    unsigned long window = 0;
    if (!streamingpicture::openWindow(64u, 64u, &display, &window)) { std::printf("FAIL: (control) no X display\n"); return 1; }
    auto engine = makeEngine("test-engine-ray-refusal-control-ogre.log", display, false);
    if (!engine) return 1;
    Engine *e = engine.get();
    CHECK(windowView(e, window) != nullptr, "(control) createView makes a view without the deny (%s)", e->lastError().c_str());
    CHECK(e->rayQueryAvailable(), "(control) the device answers ray query without the deny");
    CHECK(offscreen(e) != nullptr, "(control) createOffscreenView makes a view (%s)", e->lastError().c_str());
    CHECK(e->createScene("refusal-scene") != nullptr, "(control) createScene makes a scene (%s)", e->lastError().c_str());
    engine.reset();
    streamingpicture::closeWindow(display, window);
    // (vrProbe's control would reach the OpenXR runtime: VR is off on the rig - its refusal is read against the sentence)
    return failures;
}

static void expectRefused(Engine *e, bool refused, const char *what)
{
    CHECK(refused, "%s is refused", what);
    CHECK(e->lastError() == kSentence, "...with the one sentence (lastError: \"%s\")", e->lastError().c_str());
}

int main()
{
    std::printf("== engine.ray_refusal: a rendering device without ray query is refused on every path that makes it\n");
    std::fflush(stdout);
    unsetenv("JAHSHAKA_RAY_DENY_STORAGE_FORMAT");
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
    setenv("JAHSHAKA_RAY_DENY_STORAGE_FORMAT", "R32G32_UINT", 1);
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
        CHECK(!vr && e->vrInfo().failure == VrFailure::DeviceMismatch && e->vrInfo().reason == kSentence,
              "(1d) vrProbe (vrConnect) on the refused device: refused, failure DeviceMismatch, reason the sentence (\"%s\")",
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
        CHECK(!vr && engine->vrInfo().failure == VrFailure::DeviceMismatch && engine->vrInfo().reason == kSentence,
              "(4) vrProbe (vrConnect) as the device's first maker: refused, failure DeviceMismatch, reason the sentence (\"%s\")",
              engine->vrInfo().reason.c_str());
    }
    streamingpicture::closeWindow(display, window);
    if (failures) std::printf("engine.ray_refusal: FAILED (%d)\n", failures);
    else std::printf("engine.ray_refusal: PASSED\n");
    return failures ? 1 : 0;
}
