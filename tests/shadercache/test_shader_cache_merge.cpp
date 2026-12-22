// shadercache.merge — THE PROMOTION MERGES, LIVE (WARM-SHARE-1 call 7, the lead's ruling 2026-11-29; SHADER-SYSTEM-1 H2's
// case, spikes/shader-system-1/w1/h2/H2.md: N rows warm one shared cache, each its own set, and a promotion that REPLACED
// it kept only the last one's - the next row compiled the others IN ITS FRAMES).
// THE SCRIPT, each engine its own PROCESS as each row is (this binary re-run with --warm):
//   base     an empty scene - the chain's own shaders - saved; A and B are copies of it (two homes seeded from one cache)
//   A        set 1: an opaque PBS cube
//   B        set 2: an atmosphere sky (the IBL's compute jobs) and an alpha-cutout PBS cube - DISJOINT from set 1
//   merge    `jahlab --merge-shader-cache A B` (the CLI fresh_home.sh's promotion runs; mergeShaderCache, Engine.h)
//   third    sets 1 + 2 on the merged A                 control   sets 1 + 2 on A as it was before the merge
//            (each set in its own view and scene, as its warm boot drew it: in one scene they would be a third set)
// Every boot draws in a SYNCHRONOUS offscreen view (a permutation the cache lacks is built in the frame, on the main
// thread) until its environment has landed and nothing is pending, then saves.
// THE LAW: the third boot builds every permutation from the merged cache - 0 Hlms permutations whose shader COMPILED in
// a frame, 0 compute templates PARSED in a frame (the two lines gate_runlog.py counts as a row's `inframe`), and 0
// glslang compiles (the SPIR-V's union).
// THE CONTROLS (the zero-pass rule): the control boot reads ABOVE zero - the merge is what the third boot's zero is
// made of, never a set that needed nothing - and the merge said it added recipes and compute records from B.
#include "jahshaka/engine/Engine.h"
#include "jahshaka/engine/Materials.h"
#include "jahshaka/engine/Published.h"
#include "jahshaka/engine/Shaders.h"
#include "jahshaka/engine/Sky.h"
#include "../../irisgl/tests/support/enginetesthelpers.h"

#include <sys/wait.h>
#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

using namespace jahshaka::engine;
namespace fs = std::filesystem;

static int failures = 0;
#define CHECK(cond, ...) do { if (cond) { std::printf("ok:   "); std::printf(__VA_ARGS__); std::printf("\n"); } \
    else { std::printf("FAIL: "); std::printf(__VA_ARGS__); std::printf("\n"); ++failures; } std::fflush(stdout); } while (0)

namespace {

/// The hang guard of a boot's wait (never a bar).
constexpr int kFrameCap = 600;

/// What one boot did: the frames it drew, its in-frame builds and its glslang compiles.
struct Boot {
    bool ran = false;
    int frames = 0;
    unsigned long long compiledInFrame = 0, parsedInFrame = 0;
    unsigned glslang = 0;
};

/// A set's own view and scene (each set is drawn as its warm boot drew it: two sets in one scene would be a third set -
/// their objects' permutations meet the other's sky): set 1 the opaque cube; set 2 the sky and the cutout cube.
Scene *drawSet(Engine *e, int set)
{
    const std::string name = "merge" + std::to_string(set);
    View *v = e->createOffscreenView(name, 64, 64, Colour(0, 0, 0), OffscreenContract::Live);
    Scene *s = v ? e->createScene(name) : nullptr;
    if (!s) return nullptr;
    v->setAsyncShaders(false);
    v->setScene(s);
    v->setCamera(enginetest::testCameraDescLookAt(Vec3(0.0f, 1.6f, 3.0f), Vec3(0.0f, 0.5f, 0.0f)));
    if (set == 1) {
        const NodeId n = enginetest::addTestCube(s, Colour(0.8f, 0.3f, 0.2f), 0.0f, 0.5f);
        if (!n) return nullptr;
        enginetest::setNodePosition(s, n, Vec3(-0.8f, 0.5f, 0.0f));
    }
    if (set == 2) {
        SkyDesc sky;
        sky.mode = SkyMode::Atmosphere;
        s->setSky(sky);
        const NodeId n = s->createNode();
        PbrParams p;
        p.alphaMode = PbrAlphaMode::Cutout;
        const MaterialId m = s->createPbrMaterial(p);
        const MeshId mesh = s->createMesh(enginetest::unitCubeMesh());
        if (!n || !m || !mesh || !s->attachMesh(n, mesh, m)) return nullptr;
        enginetest::setNodePosition(s, n, Vec3(0.8f, 0.5f, 0.0f));
    }
    return s;
}

/// THE CHILD (`what` names its log): one engine on `dir` drawing `set` (0 an empty scene; 1, 2 that set; 3 both, each in
/// its own view), saved; its counts into `out`.
int warm(const std::string &what, const std::string &dir, int set, const std::string &out)
{
    EngineConfig cfg = enginetest::testEngineConfig("test-shader-cache-merge-" + what + "-ogre.log",
                                                    enginetest::EngineOverrides().shaderCacheDir(dir));
    std::string err;
    auto engine = Engine::create(cfg, err);
    if (!engine) { std::printf("FAIL: Engine::create: %s\n", err.c_str()); return 1; }
    Engine *e = engine.get();
    std::vector<Scene *> scenes;
    for (int s : { 0, 1, 2 })
        if (s == set || (set == 3 && s != 0)) scenes.push_back(drawSet(e, s));
    for (Scene *s : scenes)
        if (!s) { std::printf("FAIL: a set's view or scene\n"); return 1; }
    const auto landed = [&] {
        for (Scene *s : scenes)
            if (s->published().environmentPending) return false;
        return e->published().shaders.pending == 0u;
    };
    Boot b;
    for (; b.frames < kFrameCap && (b.frames < 3 || !landed()); ++b.frames) enginetest::frames(e, 1);
    e->saveShaderCache();
    const bool flushed = e->flushShaderCache(30000);
    ShaderCacheStats stats;
    e->request([&](Engine &x) { stats = x.shaderCacheStats(); });
    const AsyncShaderStats a = e->published().shaders;
    std::ofstream(out) << (landed() && flushed ? 1 : 0) << " " << b.frames << " " << a.graphicsCompiledInFrame << " "
                       << a.computeParsedInFrame << " " << stats.compiledThisRun << "\n";
    return 0;
}

/// One boot as its own process (this binary, --warm), its counts read back.
Boot boot(const char *what, const std::string &dir, int set)
{
    const std::string out = dir + ".counts";
    fs::remove(out);
    std::fflush(stdout);
    const pid_t pid = ::fork();
    if (pid == 0) {
        const std::string s = std::to_string(set);
        ::execl("/proc/self/exe", "test_shader_cache_merge", "--warm", what, dir.c_str(), s.c_str(), out.c_str(),
                (char *)nullptr);
        std::_Exit(127);
    }
    int status = 0;
    if (pid > 0) ::waitpid(pid, &status, 0);
    Boot b;
    int ok = 0;
    std::ifstream f(out);
    if (f >> ok >> b.frames >> b.compiledInFrame >> b.parsedInFrame >> b.glslang) b.ran = ok == 1;
    std::printf("    [%-7s] set %d: %d frames, %llu compiled in a frame, %llu parsed in a frame, %u glslang%s\n", what, set,
                b.frames, b.compiledInFrame, b.parsedInFrame, b.glslang,
                b.ran && pid > 0 && WIFEXITED(status) && WEXITSTATUS(status) == 0 ? "" : " (THE BOOT FAILED or never landed)");
    CHECK(b.ran && WIFEXITED(status) && WEXITSTATUS(status) == 0, "%s: the boot landed, saved and exited 0", what);
    return b;
}

bool copyDir(const std::string &from, const std::string &to)
{
    std::error_code ec;
    fs::remove_all(to, ec);
    fs::copy(from, to, fs::copy_options::recursive, ec);
    return !ec;
}

/// `jahlab --merge-shader-cache <into> <from>`: its exit code and its line.
int merge(const std::string &jahlab, const std::string &into, const std::string &from, std::string &said)
{
    const std::string cmd = "'" + jahlab + "' --merge-shader-cache '" + into + "' '" + from + "' 2>&1";
    FILE *p = ::popen(cmd.c_str(), "r");
    if (!p) return -1;
    char buf[512];
    while (std::fgets(buf, sizeof buf, p)) said += buf;
    const int st = ::pclose(p);
    return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}

}  // namespace

int main(int argc, char **argv)
{
    if (argc == 6 && std::string(argv[1]) == "--warm") return warm(argv[2], argv[3], std::atoi(argv[4]), argv[5]);
    if (argc != 2) { std::printf("usage: test_shader_cache_merge <jahlab>\n"); return 2; }
    std::printf("== shadercache.merge: two processes warm disjoint sets, the merge, a third boots with 0 in-frame compiles\n");
    const std::string root = (fs::current_path() / "merge-work").string();
    std::error_code ec;
    fs::remove_all(root, ec);
    fs::create_directories(root);
    const std::string base = root + "/base", A = root + "/A", B = root + "/B", A0 = root + "/A-unmerged";

    const Boot b0 = boot("base", base, 0);
    CHECK(copyDir(base, A) && copyDir(base, B), "A and B seeded from the base cache");
    const Boot b1 = boot("A", A, 1);
    const Boot b2 = boot("B", B, 2);
    CHECK(copyDir(A, A0), "A kept as it was before the merge (the control's cache)");
    std::string said;
    const int rc = merge(argv[1], A, B, said);
    std::printf("    [merge  ] rc %d: %s", rc, said.c_str());
    unsigned added[3] = { 0, 0, 0 };
    const size_t at = said.find("microcode ");
    const bool parsed = at != std::string::npos &&
                        std::sscanf(said.c_str() + at, "microcode %*u (+%u), recipes %*u (+%u), compute %*u (+%u)", &added[0],
                                    &added[1], &added[2]) == 3;
    CHECK(rc == 0 && parsed, "jahlab --merge-shader-cache merged B into A (exit %d)", rc);
    CHECK(added[1] > 0 && added[2] > 0, "CONTROL: the merge added B's recipes (+%u) and compute records (+%u) to A (SPIR-V +%u)",
          added[1], added[2], added[0]);
    const Boot third = boot("third", A, 3);
    const Boot control = boot("control", A0, 3);
    CHECK(control.compiledInFrame + control.parsedInFrame > 0 && control.glslang > 0,
          "CONTROL: without the merge the same boot builds set 2 in its frames (%llu compiled, %llu parsed) and compiles "
          "%u shaders", control.compiledInFrame, control.parsedInFrame, control.glslang);
    CHECK(third.ran && third.compiledInFrame == 0 && third.parsedInFrame == 0,
          "THE LAW: on the merged cache the third boot compiles 0 permutations and parses 0 compute templates in its "
          "frames (%llu, %llu)", third.compiledInFrame, third.parsedInFrame);
    CHECK(third.ran && third.glslang == 0, "...and glslang compiles nothing: the SPIR-V is the union's (%u)", third.glslang);
    std::printf("FRAMES %d\n", b0.frames + b1.frames + b2.frames + third.frames + control.frames);
    if (!failures) fs::remove_all(root, ec);
    if (failures) std::printf("shadercache.merge: FAILED (%d)\n", failures);
    else std::printf("shadercache.merge: PASSED\n");
    return failures ? 1 : 0;
}
