// engine.device_vram — THE DEVICE's MEMORY IS ONE OF ITS CONSTANTS (USAGE-STATS-1 stage 2, C3): once a Vulkan view has
// made the device, Engine::deviceInfo().vramBytes is the sum of its device-local heaps, above 0 (the usage store's
// `vram_mib`). THE CONTROL: the NULL render system (a headless engine) has no device and reports 0 - run in a forked child
// before any engine exists in this process, as engine.ray_refusal's control is. An offscreen view (the surfaceless window)
// makes the device; no frame is drawn.
#include "jahshaka/engine/Engine.h"
#include "../../irisgl/tests/support/enginetesthelpers.h"
#include <cstdio>
#include <cstdlib>
#include <string>
#include <sys/wait.h>
#include <unistd.h>
using namespace jahshaka::engine;

static int failures = 0;
#define CHECK(cond, ...) do { if (cond) { std::printf("ok:   "); std::printf(__VA_ARGS__); std::printf("\n"); } \
    else { std::printf("FAIL: "); std::printf(__VA_ARGS__); std::printf("\n"); ++failures; } std::fflush(stdout); } while (0)

/// THE CONTROL (a child process): the NULL render system names no device memory.
static int nullArm()
{
    enginetest::EngineOverrides o;
    o.realDestroy().headless();
    std::string err;
    auto engine = Engine::create(enginetest::testEngineConfig("test-engine-device-vram-null-ogre.log", o), err);
    if (!engine) { std::printf("FAIL: (control) headless engine create: %s\n", err.c_str()); return 1; }
    const DeviceInfo dev = engine->deviceInfo();
    CHECK(dev.vramBytes == 0, "(control) the NULL render system (\"%s\") reports vramBytes 0 (%llu)", dev.renderSystem.c_str(),
          dev.vramBytes);
    return failures;
}

int main()
{
    std::printf("== engine.device_vram: the device's local memory is read once with the device\n");
    std::fflush(stdout);
    const pid_t child = fork();   // before any engine or thread exists in this process
    if (child == 0) std::exit(nullArm() ? 1 : 0);
    int status = 0;
    const bool waited = child > 0 && waitpid(child, &status, 0) == child;
    CHECK(waited && WIFEXITED(status) && WEXITSTATUS(status) == 0, "(control) the NULL arm passed (child exit %d)",
          waited && WIFEXITED(status) ? WEXITSTATUS(status) : -1);

    enginetest::EngineOverrides o;
    o.realDestroy();
    std::string err;
    auto engine = Engine::create(enginetest::testEngineConfig("test-engine-device-vram-ogre.log", o), err);
    CHECK(engine != nullptr, "the Vulkan engine is created (%s)", err.c_str());
    if (engine) {
        View *view = engine->createOffscreenView("device-vram", 64u, 64u, Colour(0, 0, 0), OffscreenContract::Live);
        CHECK(view != nullptr, "an offscreen view makes the device (%s)", engine->lastError().c_str());
        const DeviceInfo dev = engine->deviceInfo();
        CHECK(dev.vramBytes > 0, "on \"%s\" (%s) vramBytes = %llu (%.0f MiB) > 0", dev.renderSystem.c_str(),
              dev.deviceName.c_str(), dev.vramBytes, double(dev.vramBytes) / (1024.0 * 1024.0));
    }
    engine.reset();
    if (failures) std::printf("engine.device_vram: FAILED (%d)\n", failures);
    else std::printf("engine.device_vram: PASSED\n");
    return failures ? 1 : 0;
}
