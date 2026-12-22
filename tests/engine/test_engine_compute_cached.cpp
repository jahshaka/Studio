// engine.compute_switch_cached / engine.compute_inframe_marked — A COMPUTE JOB's KEY NEVER DEPENDS ON ITS HISTORY, AND A
// COMPUTE BUILD A FRAME WAITED ON IS MARKED SO (SHADER-REDS (5) and (6), plan 0.9's in-frame compile class; the lead's
// rulings 2026-11-30). One executable, two rows, one proof each (its argument: `switch` or `mark`).
// THE SCENE: a floor, a block and a sun under the VCT cascades with a bounce (the voxel injection: ONE pooled compute
// job, "VCT/LightInjection", shared by every cascade), on the fixture's OWN shader cache (emptied at its start), a
// fixed count of frames (every cascade injects in the first frames: measured, 8 injection entries in both engines).
// `switch` (5): THE ORDER FORCED. A guard `if (getProperty(x) != d) setProperty(x, d)` left a 0/1 switch ABSENT until its
// first 1 and PRESENT 0 after - one program under two keys, chosen by the order the injections met. A background
// scene asks the delta injection's permutation (jah_inject_delta 1) after each cascade's first injection
// (PhotonComponent: commitLightReady), a blocking one never does - the app's cold launch (its gate in the background)
// and its warm launch's blocking frames. ENGINE 1, IN THE BACKGROUND, on the empty cache: the cascades after the first
// inject after a 1; its teardown saves the cache. ENGINE 2, BLOCKING, on engine 1's cache: every injection meets the
// switch with no 1 before it, and a key the cache lacks is parsed in its frame (a background frame defers it instead:
// measured, the arm's engine 2 in the background parsed 0 in its frames and deferred 17). THE LAW: (1) engine 2's
// frames parsed no compute template (the published computeParsedInFrame: a key the cache holds is a record's hit with
// no parse). THE CONTROL: (2) engine 1 built the injection (its report names it: the cache was empty) - else (1) proves
// nothing; (3) engine 2 met the injection in every cascade (its report entries naming it, at least 8: two
// permutations, four cascades, measured).
// `mark` (6): one engine, BLOCKING, on the empty cache: every compute build is the dispatch's (HlmsCompute::compileShader,
// on the frame's thread). THE LAW: (1) every compute pipeline built on the frame's thread is marked in-frame in the
// compile report (the fork's compileShader opens the scope Hlms::createShaderCacheEntry opens). THE CONTROL: (2) at
// least one compute pipeline was built on the frame's thread - else (1) proves nothing.
// computeParsedInFrame is the ENGINE's (engine 2 begins at 0 parses); the compile report is the PROCESS's (the fork's
// RenderSystem keeps one from the library's load, never reset), so each engine reads only the entries after its create.
#include "jahshaka/engine/Engine.h"
#include "jahshaka/engine/GiParams.h"
#include "jahshaka/engine/Materials.h"
#include "jahshaka/engine/Mesh.h"
#include "jahshaka/engine/Published.h"
#include "jahshaka/engine/Shaders.h"
#include "../../irisgl/tests/support/enginetesthelpers.h"
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
using namespace jahshaka::engine;

static int failures = 0;
#define CHECK(cond, ...) do { if (cond) { std::printf("ok:   "); std::printf(__VA_ARGS__); std::printf("\n"); } \
    else { std::printf("FAIL: "); std::printf(__VA_ARGS__); std::printf("\n"); ++failures; } std::fflush(stdout); } while (0)

/// The frames each engine draws at least: a blocking engine's cascades all inject in the first 8 (measured).
static constexpr int kFrames = 24;
/// A background engine's hang guard (frames), never a bar: it draws until its published pending count reads 0.
static constexpr int kRunCap = 20000;
/// The injection's pooled job (PhotonVoxelLighting: "VCT/LightInjection").
static const char *kInjection = "LightInjection";
/// A blocking engine's report entries naming the injection: its two permutations, each in the four cascades (measured).
static constexpr unsigned kInjectionEntries = 8u;

/// What one engine's frames did.
struct Run {
    bool ok = false;
    unsigned long long parsedInFrame = 0;   ///< compute template parses inside its frames
    unsigned injection = 0;                 ///< its report entries naming the injection
    unsigned computeOnFrame = 0;            ///< compute pipelines it built (a miss) on the frame's thread
    unsigned computeOnFrameMarked = 0;      ///< ...of them marked in-frame
};

static Run runEngine(const char *name, const std::string &cacheDir, bool background)
{
    Run r;
    EngineConfig cfg = enginetest::testEngineConfig("test-engine-compute-cached-ogre.log",
                                                    enginetest::EngineOverrides().shaderCacheDir(cacheDir).realDestroy());
    std::string err;
    auto engine = Engine::create(cfg, err);
    if (!engine) { std::printf("FAIL: %s: engine (%s)\n", name, err.c_str()); return r; }
    Engine *e = engine.get();
    // THE REPORT IS THE PROCESS's (the fork's RenderSystem keeps one since the library's load, never reset:
    // OgreRenderSystem.cpp sJahReport): this engine's entries are those after its create
    const size_t reportBase = e->compileReport().entries.size();
    View *view = e->createOffscreenView("compute", 128, 128, Colour(0, 0, 0), OffscreenContract::Live);
    Scene *s = e->createScene("compute");
    if (!view || !s) { std::printf("FAIL: %s: view/scene (%s)\n", name, e->lastError().c_str()); return r; }
    view->setScene(s);
    view->setAsyncShaders(background);
    s->setAmbient(Colour(0.2f, 0.2f, 0.2f), Colour(0.15f, 0.15f, 0.15f));
    const auto box = [s](const Vec3 &at, const Vec3 &size) {
        PbrParams p;
        p.albedo = Colour(0.6f, 0.6f, 0.6f);
        p.roughness = 0.8f;
        const NodeId n = s->createNode();
        if (!n || !s->attachMesh(n, s->createMesh(enginetest::unitCubeMesh()), s->createPbrMaterial(p))) return NodeId(0);
        enginetest::poseRegistry()[s][n] = enginetest::NodePose{};
        enginetest::setNodePosition(s, n, at);
        enginetest::setNodeScale(s, n, size);
        return n;
    };
    GiParams gi;
    gi.mode = GiMode::Vct;
    gi.quality = GiQuality::High;
    gi.bounces = true;
    const bool built = box(Vec3(0.0f, -0.2f, 0.0f), Vec3(12.0f, 0.4f, 12.0f)) &&
                       box(Vec3(0.0f, 1.0f, 0.0f), Vec3(2.0f, 2.0f, 2.0f)) &&
                       enginetest::addDirectionalLight(s, Vec3(0.3f, -1.0f, 0.2f), 2.0f) != 0 &&
                       s->setGlobalIllumination(gi);
    if (!built) { std::printf("FAIL: %s: the scene (%s)\n", name, e->lastError().c_str()); return r; }
    enginetest::testCameraLookAt(view, Vec3(0.0f, 6.0f, 6.0f), Vec3(0.0f, 0.0f, 0.0f));
    // A background engine draws on until its builds landed: its published pending count at 0 (the hang guard kRunCap:
    // never a bar). NOT "unmoved for N frames": a background compile is wall-clock work - measured, two service
    // threads inside one spirv-opt pass each while 120 frames went by (spikes/shader-reds/arm6/trap.txt), and the
    // engine torn down then saved a cache without them
    int frames = 0;
    for (; frames < kFrames || (background && frames < kRunCap && e->published().shaders.pending != 0u); ++frames)
        enginetest::frames(e, 1);
    if (background && frames >= kRunCap) {
        std::printf("FAIL: %s: still building at %d frames (pending %u)\n", name, kRunCap, e->published().shaders.pending);
        return r;
    }
    r.parsedInFrame = e->published().shaders.computeParsedInFrame;
    const CompileReport report = e->compileReport();
    if (report.dropped) {   // past the report's cap an entry is not kept: a count of 0 would prove nothing
        std::printf("FAIL: %s: the compile report dropped %llu entries (its cap %u)\n", name,
                    (unsigned long long)report.dropped, report.cap);
        return r;
    }
    for (size_t i = reportBase; i < report.entries.size(); ++i) {
        const CompileEntry &c = report.entries[i];
        if (c.kind != "compute") continue;
        if (c.name.find(kInjection) != std::string::npos) ++r.injection;
        if (c.outcome == "miss" && c.thread == "render") {
            ++r.computeOnFrame;
            if (c.inFrame) ++r.computeOnFrameMarked;
        }
        if (c.outcome != "shared" && c.name.find(kInjection) != std::string::npos)
            std::printf("    %s: compute %s '%s' (%s)%s\n", name, c.outcome.c_str(), c.name.c_str(), c.thread.c_str(),
                        c.inFrame ? " IN A FRAME" : "");
    }
    std::printf("    %s: %d frames; compute templates parsed in its frames %llu; the injection's entries %u; compute "
                "pipelines built on the frame's thread %u, marked in-frame %u; pending %u\n", name, frames,
                r.parsedInFrame, r.injection, r.computeOnFrame, r.computeOnFrameMarked, e->published().shaders.pending);
    r.ok = true;
    enginetest::poseRegistry().erase(s);
    engine.reset();   // the real destroy: the cache saved and joined before the next engine loads it
    return r;
}

int main(int argc, char **argv)
{
    const bool markRow = argc > 1 && std::strcmp(argv[1], "mark") == 0;
    const char *row = markRow ? "engine.compute_inframe_marked" : "engine.compute_switch_cached";
    std::printf("== %s: %s\n", row, markRow ? "a compute build a frame waited on is marked in-frame"
                                            : "a compute job's key never depends on its switches' history");
    const std::string root = std::filesystem::current_path().string() + (markRow ? "/compute-mark" : "/compute-switch");
    const std::string cacheDir = root + "/shadercache";
    std::error_code ec;
    std::filesystem::remove_all(root, ec);
    std::filesystem::create_directories(root, ec);
    if (markRow) {
        const Run a = runEngine("engine (empty cache, blocking)", cacheDir, false);
        CHECK(a.ok, "the engine drew its frames");
        CHECK(a.computeOnFrame > 0u, "(2) THE CONTROL: the blocking frames built %u compute pipeline(s) on the frame's "
                                     "thread", a.computeOnFrame);
        CHECK(a.computeOnFrameMarked == a.computeOnFrame, "(1) %u of %u compute pipelines built on the frame's thread are "
                                                          "marked in-frame (bar: all)", a.computeOnFrameMarked,
              a.computeOnFrame);
    } else {
        const Run a = runEngine("engine 1 (empty cache, background)", cacheDir, true);
        const Run b = runEngine("engine 2 (engine 1's cache, blocking)", cacheDir, false);
        CHECK(a.ok && b.ok, "both engines drew their frames");
        CHECK(a.injection > 0u, "(2) THE CONTROL: engine 1 built the injection (%u entries, an empty cache)", a.injection);
        CHECK(b.injection >= kInjectionEntries, "(3) engine 2 met the injection in every cascade (%u entries, bar %u)",
              b.injection, kInjectionEntries);
        CHECK(b.parsedInFrame == 0u, "(1) engine 2's frames parsed %llu compute template(s) (bar 0: every key it met "
                                     "engine 1 recorded, whatever order its switches took)", b.parsedInFrame);
    }
    std::filesystem::remove_all(root, ec);
    std::printf("%s: %s\n", row, failures ? "FAIL" : "PASS");
    return enginetest::checkEveryShaderCompiled(failures ? 1 : 0);
}
