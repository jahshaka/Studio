// engine.custom_piece_cached — A GRAPH MATERIAL's PERMUTATIONS COME BACK FROM THE SHADER CACHE (SHADER-REDS, plan 0.9's
// in-frame compile class). A custom piece (the shader graph's emitted file, Scene::setMaterialCustomPiece) lives where
// the host registers it when a material sets it, so a boot's cache load cannot reach it: the fork's HlmsDiskCache::applyTo
// keeps the entries that name it aside (Hlms::mDiskCacheDeferred). Before the fix nothing gave them back when the
// material registered the piece, and every launch compiled the material's permutations in its frames (pieces.mirror:
// pbr_41 twice on every run, shadergraph.emitter_parity 88 lines; spikes/shader-reds/repro-inframe/).
// THE SCRIPT: two engines, one after the other, on the fixture's OWN shader cache (emptied at the start: the control
// must compile). Each: a lit cube on a synchronous offscreen view (a fixture's and the selftest's kind: every compile
// is the frame's), phase A frames until quiet, then the piece set on the cube's material, phase B frames until quiet.
// The first engine's teardown saves the cache; the second loads it (the piece's entries kept aside at its load).
// THE LAW: (1) the second engine's phase B compiled 0 shaders in its frames (the published graphicsCompiledInFrame, a
// process total read before and after the phase). THE CONTROL: (2) the first engine's phase B compiled at least one
// (the piece's permutations, on an empty cache) - else (1) proves nothing.
#include "jahshaka/engine/Engine.h"
#include "jahshaka/engine/Materials.h"
#include "jahshaka/engine/Published.h"
#include "jahshaka/engine/Shaders.h"
#include "../../irisgl/tests/support/enginetesthelpers.h"
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
using namespace jahshaka::engine;

static int failures = 0;
#define CHECK(cond, ...) do { if (cond) { std::printf("ok:   "); std::printf(__VA_ARGS__); std::printf("\n"); } \
    else { std::printf("FAIL: "); std::printf(__VA_ARGS__); std::printf("\n"); ++failures; } std::fflush(stdout); } while (0)

/// A phase is over when nothing is pending and no graphics pipeline was built for this many frames in a row.
static constexpr int kQuietFrames = 3;
/// The hang guard of a phase (never a bar): the ray tier's pipeline builds are `pending` too.
static constexpr int kPhaseCap = 3000;

/// The piece: an emissive term, the emitter's own hook (pieceemitter.cpp, custom_ps_emissive). Its file name is fixed
/// and its content never changes (the backend refuses one name with two contents).
static const char *kPiece =
    "@piece( custom_ps_emissive )\n"
    "{\n"
    "\tfinalColour += midf3_c( float3( 0.25, 0.0, 0.0 ) );\n"
    "}\n"
    "@end\n";

struct Phase { unsigned long long compiled = 0; int frames = 0; bool quiet = false; };

/// THE BASELINE IS THE PROCESS's LAST READING (`total`): graphicsCompiledInFrame is a process total, and an engine
/// publishes nothing before its first frame (a default 0) - the second engine's phase A read the first engine's 4
/// compiles as its own (spikes/shader-reds/custom_piece_cached.green.log:1979).
static Phase runPhase(Engine *e, unsigned long long &total)
{
    const AsyncShaderStats before = e->published().shaders;
    Phase p;
    unsigned long long lastPsos = before.graphicsPsos;
    int quiet = 0;
    for (; p.frames < kPhaseCap; ++p.frames) {
        enginetest::frames(e, 1);
        const AsyncShaderStats now = e->published().shaders;
        quiet = (now.pending == 0u && now.graphicsPsos == lastPsos) ? quiet + 1 : 0;
        lastPsos = now.graphicsPsos;
        if (p.frames >= kQuietFrames && quiet >= kQuietFrames) { p.quiet = true; ++p.frames; break; }
    }
    const unsigned long long now = e->published().shaders.graphicsCompiledInFrame;
    p.compiled = now - total;
    total = now;
    return p;
}

/// One engine's run: phase A without the piece, phase B with it. Returns phase B's compiles, or -1.
static long long boot(const char *name, const std::string &cacheDir, const std::string &piecePath,
                      unsigned long long &total)
{
    EngineConfig cfg = enginetest::testEngineConfig("test-engine-custom-piece-cached-ogre.log",
                                                    enginetest::EngineOverrides().shaderCacheDir(cacheDir).realDestroy());
    std::string err;
    auto engine = Engine::create(cfg, err);
    if (!engine) { std::printf("FAIL: %s: engine (%s)\n", name, err.c_str()); return -1; }
    Engine *e = engine.get();
    View *view = e->createOffscreenView("piece", 128, 128, Colour(0, 0, 0), OffscreenContract::Live);
    Scene *scene = e->createScene("piece");
    if (!view || !scene) { std::printf("FAIL: %s: view/scene (%s)\n", name, e->lastError().c_str()); return -1; }
    view->setScene(scene);
    enginetest::testCameraLookAt(view, Vec3(0.0f, 1.5f, 4.0f), Vec3(0.0f, 0.5f, 0.0f));
    const NodeId node = scene->createNode();
    const MeshId mesh = scene->createMesh(enginetest::unitCubeMesh());
    PbrParams p;
    p.albedo = Colour(0.8f, 0.3f, 0.2f);
    p.roughness = 0.6f;
    const MaterialId mat = scene->createPbrMaterial(p);
    const bool built = node && mesh && mat && scene->attachMesh(node, mesh, mat) &&
                       enginetest::addDirectionalLight(scene, Vec3(0.3f, -1.0f, 0.2f), 2.0f) != 0;
    if (!built) { std::printf("FAIL: %s: the scene (%s)\n", name, e->lastError().c_str()); return -1; }
    enginetest::poseRegistry()[scene][node] = enginetest::NodePose{};
    const Phase a = runPhase(e, total);
    const bool set = scene->setMaterialCustomPiece(mat, piecePath, CustomPieceStage::PixelPreLights);
    const Phase b = runPhase(e, total);
    std::printf("    %s: phase A %d frames (quiet %d), %llu compiled in frames; the piece set %d (%s); phase B %d frames "
                "(quiet %d), %llu compiled in frames\n", name, a.frames, a.quiet ? 1 : 0, a.compiled, set ? 1 : 0,
                set ? "" : e->lastError().c_str(), b.frames, b.quiet ? 1 : 0, b.compiled);
    const bool ok = set && a.quiet && b.quiet;
    enginetest::poseRegistry().erase(scene);
    engine.reset();   // the real destroy: the cache saved and joined before the next engine loads it
    return ok ? (long long)b.compiled : -1;
}

int main()
{
    std::printf("== engine.custom_piece_cached: a graph material's permutations come back from the shader cache\n");
    const std::string root = std::filesystem::current_path().string() + "/custom-piece-cached";
    const std::string cacheDir = root + "/shadercache";
    const std::string pieceDir = root + "/pieces";
    std::error_code ec;
    std::filesystem::remove_all(root, ec);
    std::filesystem::create_directories(pieceDir, ec);
    const std::string piecePath = pieceDir + "/jah_custom_piece_cached.piece_ps.glsl";
    {
        std::ofstream f(piecePath, std::ios::binary);
        f << kPiece;
    }
    unsigned long long total = 0ull;   // the process's counter: 0 before its first engine
    const long long first = boot("engine 1 (empty cache)", cacheDir, piecePath, total);
    const long long second = boot("engine 2 (engine 1's cache)", cacheDir, piecePath, total);
    CHECK(first >= 0 && second >= 0, "both engines drew the cube with and without the piece, each phase settled");
    if (first >= 0 && second >= 0) {
        CHECK(first > 0, "(2) THE CONTROL: on the empty cache the piece's permutations compiled in the frames (%lld)",
              first);
        CHECK(second == 0, "(1) on the first engine's cache the piece's permutations compiled %lld shader(s) in the "
                           "frames (bar 0: the entries kept aside at the load came back when the piece registered)",
              second);
    }
    std::filesystem::remove_all(root, ec);
    std::printf("engine.custom_piece_cached: %s\n", failures ? "FAIL" : "PASS");
    return enginetest::checkEveryShaderCompiled(failures ? 1 : 0);
}
