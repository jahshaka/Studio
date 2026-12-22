// shadercache.pipeline_guard (SHADER-SYSTEM-1 7.9) - THE PIPELINE CACHE's CRASH GUARD: the writer puts an EMPTY marker
// `pipeline.cache.loading` beside the blob before the driver is handed it and removes it when the call returns; a
// marker found at a boot means the driver died loading that blob, so the pipeline layer is dropped ALONE (the other
// layers stand) and the boot starts that layer cold once. Each boot its own process (this binary, --boot), on ONE cache
// directory, in THE DISPLAY STATE THAT WROTE ITS BLOB (the row is not jah_no_display: the driver's pipelineCacheUUID
// differs with and without a display - DOCS/traps/engine/vulkan-and-gpu-resources.md - so its own first boot writes it):
//   prime   - a cube drawn, the cache saved (the blob written in this display state);
//   control - the same boot, nothing planted: pipelineCacheReason "accepted" (CONTROL: the guard drops nothing on a clean
//             directory, and the driver takes this blob - else "guard" below would prove nothing);
//   planted - an empty marker planted beside the valid blob: "guard", microcodeLoaded true (the other layers stood), the
//             marker gone (RED ONCE with the guard's check removed: "accepted" - the driver was handed the blob; the
//             marker then goes with the load's own marker, so the reason is the proof, not the file);
//   after   - the next boot: "accepted" (cold once, then warm: the planted boot's save wrote the blob afresh).
#include "jahshaka/engine/Engine.h"
#include "jahshaka/engine/Materials.h"
#include "jahshaka/engine/Published.h"
#include "jahshaka/engine/Shaders.h"
#include "../../irisgl/tests/support/enginetesthelpers.h"

#include <sys/wait.h>
#include <unistd.h>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>

using namespace jahshaka::engine;
namespace fs = std::filesystem;

static int failures = 0;
#define CHECK(cond, ...) do { if (cond) { std::printf("ok:   "); std::printf(__VA_ARGS__); std::printf("\n"); } \
    else { std::printf("FAIL: "); std::printf(__VA_ARGS__); std::printf("\n"); ++failures; } std::fflush(stdout); } while (0)

namespace {

/// The hang guard of a boot's settle (never a bar): a cube's permutations land in its first frames.
constexpr int kFrameCap = 600;

/// THE CHILD: one engine on `dir`, a cube drawn until nothing is pending, the cache saved; its stats into `out`.
int bootChild(const std::string &dir, const std::string &out)
{
    EngineConfig cfg = enginetest::testEngineConfig("test-pipeline-guard-ogre.log",
                                                    enginetest::EngineOverrides().shaderCacheDir(dir));
    std::string err;
    auto engine = Engine::create(cfg, err);
    if (!engine) { std::printf("FAIL: Engine::create: %s\n", err.c_str()); return 1; }
    Engine *e = engine.get();
    View *v = e->createOffscreenView("guard", 64, 64, Colour(0, 0, 0), OffscreenContract::Live);
    Scene *s = v ? e->createScene("guard") : nullptr;
    if (!s) { std::printf("FAIL: view/scene (%s)\n", e->lastError().c_str()); return 1; }
    v->setScene(s);
    v->setCamera(enginetest::testCameraDescLookAt(Vec3(0.0f, 1.6f, 3.0f), Vec3(0.0f, 0.5f, 0.0f)));
    if (!enginetest::addTestCube(s, Colour(0.8f, 0.3f, 0.2f), 0.0f, 0.5f)) { std::printf("FAIL: the cube\n"); return 1; }
    int f = 0;
    for (; f < kFrameCap && (f < 3 || e->published().shaders.pending != 0u); ++f) enginetest::frames(e, 1);
    // the stats of THIS boot's load (its reason is the load's: a save never sets it), before the save
    ShaderCacheStats atLoad;
    e->request([&](Engine &x) { atLoad = x.shaderCacheStats(); });
    e->saveShaderCache();
    const bool flushed = e->flushShaderCache(30000);
    std::ofstream(out) << (flushed ? 1 : 0) << " " << atLoad.pipelineCacheReason << " " << (atLoad.microcodeLoaded ? 1 : 0)
                       << " " << f << "\n";
    return 0;
}

struct Boot {
    bool ran = false;
    std::string reason;
    bool microcode = false;
    int frames = 0;
};

Boot boot(const char *what, const std::string &dir)
{
    const std::string out = dir + ".boot";
    fs::remove(out);
    std::fflush(stdout);
    const pid_t pid = ::fork();
    if (pid == 0) {
        ::execl("/proc/self/exe", "test_pipeline_guard", "--boot", dir.c_str(), out.c_str(), (char *)nullptr);
        std::_Exit(127);
    }
    int status = 0;
    if (pid > 0) ::waitpid(pid, &status, 0);
    Boot b;
    int flushed = 0, micro = 0;
    std::ifstream in(out);
    if (in >> flushed >> b.reason >> micro >> b.frames) b.ran = flushed == 1;
    b.microcode = micro == 1;
    std::printf("    [%-7s] pipelineCacheReason \"%s\", microcodeLoaded %d, %d frames\n", what, b.reason.c_str(), micro,
                b.frames);
    CHECK(b.ran && pid > 0 && WIFEXITED(status) && WEXITSTATUS(status) == 0, "%s: the boot saved and exited 0", what);
    return b;
}

}  // namespace

int main(int argc, char **argv)
{
    if (argc == 4 && std::string(argv[1]) == "--boot") return bootChild(argv[2], argv[3]);
    std::printf("== shadercache.pipeline_guard: a marker left by a driver that died loading the blob drops the pipeline "
                "layer alone\n");
    const std::string dir = (fs::current_path() / "pipeline-guard-work" / "cache").string();
    std::error_code ec;
    fs::remove_all(fs::path(dir).parent_path(), ec);
    fs::create_directories(dir);
    const std::string blob = dir + "/pipeline.cache", marker = dir + "/pipeline.cache.loading";

    boot("prime", dir);
    CHECK(fs::exists(blob) && !fs::exists(marker), "prime: the blob written, no marker left by a load that returned");
    const Boot control = boot("control", dir);
    CHECK(control.reason == "accepted", "CONTROL: nothing planted - \"%s\" (accepted: the driver takes this blob in this "
                                        "display state)", control.reason.c_str());
    std::ofstream(marker).close();   // THE PLANT: an empty marker beside the valid blob
    CHECK(fs::exists(marker) && fs::exists(blob), "the marker planted beside the valid blob");
    const Boot planted = boot("planted", dir);
    CHECK(planted.reason == "guard" && planted.microcode,
          "planted: \"%s\" (guard), microcodeLoaded %d - the pipeline layer dropped alone, the other layers stood",
          planted.reason.c_str(), planted.microcode ? 1 : 0);
    CHECK(!fs::exists(marker), "planted: the marker removed by the writer");
    const Boot after = boot("after", dir);
    CHECK(after.reason == "accepted", "after: \"%s\" (accepted: cold once, then warm)", after.reason.c_str());
    if (failures) std::printf("shadercache.pipeline_guard: FAILED (%d)\n", failures);
    else std::printf("shadercache.pipeline_guard: PASSED\n");
    return failures ? 1 : 0;
}
