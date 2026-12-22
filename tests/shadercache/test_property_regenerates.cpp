// shadercache.property_regenerates — A C++ DECISION THAT CHANGES AN HLMS PROPERTY MAKES A NEW SHADER, NEVER A STALE ONE
// (TEST-COST-1 stage A, its guard row: SPECS/TEST_COST_1_SPEC.md "Stage A" step 2). The warm-up's key no longer holds the
// engine's build id (stage A step 3): an engine edit that changes what the engine's C++ hands Hlms leaves the warm-up WARM,
// and the engine's own cache must then make the new permutation by its content (the merged properties are its key) - the
// first row that draws it compiles it once, in its frames. This row is that law on one real decision.
// THE DECISION: the kArms row `atom.discriminate` (EnginePrivate.h's arm list; HlmsAtom::preparePassHash sets the PASS
// property atom_discriminate from it - the census of the arms that act through an Hlms property found three, all in
// HlmsAtom; this one has a closed form). The SAME datablock, the same scene, the same build and the same cache directory:
//   boot 1  the arm 0 (shipped): the Atom decode shades the cube's face with stock PBS - saved;
//   boot 2  the arm 1, on boot 1's cache: the decode paints every valid pixel with the discriminator's code 0 instead.
// Each boot its own PROCESS (this binary re-run with --boot), as each row is, on a SYNCHRONOUS offscreen view (a
// permutation the cache lacks is built in the frame).
// THE LAW (boot 2): (a) it compiled at least one graphics shader IN A FRAME (the property is a new key: the cache made it,
// never served boot 1's); (b) every pixel of the window inside the face reads, in LINEAR radiance (readPixelsHdr, before
// the tonemap), EXACTLY the code-0 colour of 800.Atom_piece_ps.any's atomCodeColour: code 0 -> v = 1 -> base-3 digits
// (1, 0, 0) -> (0.15, 0, 0) in float32, STORED in the RGBA16F target by the device's float -> half conversion, which
// Vulkan leaves to the implementation between round-to-nearest-even and round-toward-zero: R is EXACTLY one of the two
// halves that bracket float32(0.15) = 1228.8 x 2^-13 - 1229 x 2^-13 = 0.1500244140625 (nearest) or 1228 x 2^-13 =
// 0.14990234375 (toward zero: what this box's card stores, measured: card job 20261209T121228.449279Z-3707444, boot B's
// centre 0.149902344) - G and B exactly 0. (Re-derived from the store's rule: the first bar took the nearest only.)
// THE CONTROL (the zero-pass rule): boot 1's window reads the shaded face - its pixels are NOT the code colour and their G
// is above zero (a grey face under a sun) - so (b) is a reading the decision made, never a face that was red already.
// RED ONCE (CODING_RULES § 6): a scratch arm in the fork's Hlms shader-code lookup that drops atom_discriminate from the
// merged properties it compares: boot 2 finds boot 1's shader, compiles 0 in its frames, draws the shaded face - red.
// COLD: the cache is the subject (its own directory, made empty at the start).
#include "jahshaka/engine/Engine.h"
#include "jahshaka/engine/GiModes.h"
#include "jahshaka/engine/GiParams.h"
#include "jahshaka/engine/Pictures.h"
#include "jahshaka/engine/PostFx.h"
#include "jahshaka/engine/Published.h"
#include "jahshaka/engine/Shaders.h"
#include "../../irisgl/tests/support/enginetesthelpers.h"

#include <sys/wait.h>
#include <unistd.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

using namespace jahshaka::engine;
namespace fs = std::filesystem;

static int failures = 0;
#define CHECK(cond, ...) do { if (cond) { std::printf("ok:   "); std::printf(__VA_ARGS__); std::printf("\n"); } \
    else { std::printf("FAIL: "); std::printf(__VA_ARGS__); std::printf("\n"); ++failures; } std::fflush(stdout); } while (0)

namespace {

constexpr unsigned kW = 256, kH = 144;
/// The hang guard of a boot's wait (never a bar).
constexpr int kFrameCap = 600;

/// The half-float of x > 0 under the store's rounding (the target is RGBA16F; a normal half has 10 mantissa bits):
/// round to nearest (even) or toward zero - the two a Vulkan implementation may choose.
double halfOf(double x, bool towardZero)
{
    const double q = std::ldexp(1.0, int(std::floor(std::log2(x))) - 10);
    return (towardZero ? std::floor(x / q) : std::nearbyint(x / q)) * q;
}

/// What one boot did and read.
struct Boot {
    bool ran = false;
    int frames = 0;
    unsigned long long compiledInFrame = 0;
    unsigned long long resultLines = 0;   ///< the sum of the child's `inframe-compiles <n>` RESULT lines (the engine's runFrame)
    unsigned window = 0, code = 0, lit = 0;
    float cr = 0, cg = 0, cb = 0;   ///< the window's centre pixel, linear (printed: what the face reads)
};

/// THE CHILD: one engine on `dir`, the arm at `armValue`, the cube's face read; its counts into `out`.
int boot(const std::string &what, const std::string &dir, double armValue, const std::string &out)
{
    EngineConfig cfg = enginetest::testEngineConfig("test-property-regenerates-" + what + "-ogre.log",
                                                    enginetest::EngineOverrides().shaderCacheDir(dir));
    std::string err;
    auto engine = Engine::create(cfg, err);
    if (!engine) { std::printf("FAIL: Engine::create: %s\n", err.c_str()); return 1; }
    Engine *e = engine.get();
    View *v = e->createOffscreenView("regen", kW, kH, Colour(0, 0, 0), OffscreenContract::Live);
    Scene *s = v ? e->createScene("regen") : nullptr;
    if (!s) { std::printf("FAIL: the view or the scene\n"); return 1; }
    v->setScene(s);
    v->setAsyncShaders(false);
    v->setShadows(false);
    PostFxDesc fx;
    fx.allowOffscreen = true;
    fx.hdrReadback = true;
    v->setPostFx(fx);
    enginetest::declareRoutes(v, s, enginetest::Routes(), "shadercache.property_regenerates' view");
    {
        GiParams gi;
        gi.mode = GiMode::Off;
        s->setGlobalIllumination(gi);
    }
    s->setAmbient(Colour(0.10f, 0.11f, 0.13f), Colour(0.05f, 0.05f, 0.05f));
    enginetest::addDirectionalLight(s, Vec3(-0.3f, -0.5f, -0.8f), 2.2f);
    // the cube's face toward the eye: 1.5 m at 2.25 m fills ~80 % of a 45-degree frame's height
    const NodeId cube = enginetest::addTestCube(s, Colour(0.5f, 0.5f, 0.5f), 0.0f, 0.6f);
    if (!cube) { std::printf("FAIL: the cube\n"); return 1; }
    enginetest::setNodeScale(s, cube, Vec3(1.5f, 1.5f, 1.5f));
    enginetest::setNodePosition(s, cube, Vec3(0.0f, 0.0f, -3.0f));
    enginetest::testCameraAt(v, Vec3(0.0f, 0.0f, 0.0f));
    s->setAtomDrawEnabled(true);
    if (!e->setArm("atom.discriminate", armValue)) { std::printf("FAIL: setArm atom.discriminate %g\n", armValue); return 1; }
    // drawn until nothing is pending and two reads 2 frames apart are byte-equal (frames, never time)
    Boot b;
    Image prev, img;
    bool still = false;
    while (b.frames < kFrameCap && !still) {
        enginetest::frames(e, 2);
        b.frames += 2;
        if (!v->readPixels(img)) break;
        still = b.frames >= 4 && e->published().shaders.pending == 0u && !prev.rgba.empty() && prev.rgba == img.rgba;
        prev = img;
    }
    const bool atom = s->atomDrawOn();
    ImageF hdr;
    const bool read = still && v->readPixelsHdr(hdr) && hdr.width == kW && hdr.height == kH;
    const double rNear = halfOf(double(0.15f), false), rZero = halfOf(double(0.15f), true);
    // the window: the frame's central fifth each way, inside the face
    for (unsigned y = kH * 2 / 5; read && y < kH * 3 / 5; ++y)
        for (unsigned x = kW * 2 / 5; x < kW * 3 / 5; ++x) {
            const Colour c = hdr.at(x, y);
            ++b.window;
            if ((double(c.r) == rNear || double(c.r) == rZero) && c.g == 0.0f && c.b == 0.0f) ++b.code;
            else if (c.g > 0.0f) ++b.lit;
        }
    if (read) { const Colour c = hdr.at(kW / 2, kH / 2); b.cr = c.r; b.cg = c.g; b.cb = c.b; }
    e->saveShaderCache();
    const bool flushed = e->flushShaderCache(30000);
    const AsyncShaderStats a = e->published().shaders;
    std::ofstream o(out);
    o.precision(9);
    o << (read && atom && flushed ? 1 : 0) << " " << b.frames << " " << a.graphicsCompiledInFrame << " "
                       << b.window << " " << b.code << " " << b.lit << " " << b.cr << " " << b.cg << " " << b.cb << "\n";
    if (!atom) std::printf("FAIL: the visibility buffer is off on this device (no id pass)\n");
    return 0;
}

/// One boot as its own process (this binary, --boot), its counts read back; its stdout passed through, its engine's
/// `inframe-compiles <n>` result lines summed (what scripts/gate_runlog.py's `inframe` reads).
Boot run(const char *what, const std::string &dir, double armValue)
{
    const std::string out = dir + "." + what + ".counts";
    fs::remove(out);
    std::fflush(stdout);
    int fd[2] = {-1, -1};
    if (::pipe(fd) != 0) { CHECK(false, "%s: a pipe for the boot's output", what); return Boot(); }
    const pid_t pid = ::fork();
    if (pid == 0) {
        ::dup2(fd[1], 1);
        ::close(fd[0]);
        ::close(fd[1]);
        const std::string a = std::to_string(armValue);
        ::execl("/proc/self/exe", "test_property_regenerates", "--boot", what, dir.c_str(), a.c_str(), out.c_str(),
                (char *)nullptr);
        std::_Exit(127);
    }
    ::close(fd[1]);
    Boot b;
    if (FILE *in = ::fdopen(fd[0], "r")) {
        char line[4096];
        while (std::fgets(line, sizeof line, in)) {
            std::fputs(line, stdout);
            unsigned long long n = 0;
            char tail = 0;
            if (std::sscanf(line, "inframe-compiles %llu%c", &n, &tail) == 2 && tail == '\n') b.resultLines += n;
        }
        std::fclose(in);
    } else ::close(fd[0]);
    std::fflush(stdout);
    int status = 0;
    if (pid > 0) ::waitpid(pid, &status, 0);
    int ok = 0;
    std::ifstream f(out);
    if (f >> ok >> b.frames >> b.compiledInFrame >> b.window >> b.code >> b.lit >> b.cr >> b.cg >> b.cb) b.ran = ok == 1;
    const bool exited = pid > 0 && WIFEXITED(status) && WEXITSTATUS(status) == 0;
    std::printf("    [%s] atom.discriminate %g: %d frames, %llu compiled in a frame; window %u px: %u the code colour, %u lit; "
                "its centre (%.9g, %.9g, %.9g); its result lines: inframe-compiles %llu\n",
                what, armValue, b.frames, b.compiledInFrame, b.window, b.code, b.lit, b.cr, b.cg, b.cb, b.resultLines);
    CHECK(b.ran && exited, "%s: the boot drew the face on Atom, settled, read its linear picture, saved and exited 0", what);
    return b;
}

}  // namespace

int main(int argc, char **argv)
{
    if (argc == 6 && std::string(argv[1]) == "--boot") return boot(argv[2], argv[3], std::atof(argv[4]), argv[5]);
    std::printf("== shadercache.property_regenerates: a decision that changes an Hlms property compiles a new shader on the "
                "same cache, and the picture is the new decision's\n");
    const std::string dir = (fs::current_path() / "property-regenerates-cache").string();
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir);
    const Boot a = run("A", dir, 0.0);
    const Boot b = run("B", dir, 1.0);
    CHECK(a.ran && a.window > 0 && a.code == 0 && a.lit == a.window,
          "CONTROL: decision A's window is the shaded face - %u of %u px lit (G > 0), %u the code colour", a.lit, a.window,
          a.code);
    CHECK(b.ran && b.compiledInFrame >= 1,
          "THE LAW (a): on A's cache, decision B compiled %llu graphics shader(s) in its frames (>= 1: a new key, never A's "
          "shader)", b.compiledInFrame);
    CHECK(b.ran && b.compiledInFrame >= 1 && b.resultLines >= b.compiledInFrame,
          "THE RESULT LINE (the lead's call 12): decision B's engine printed inframe-compiles summing %llu (>= the %llu "
          "graphics compiles it published: the line gate_runlog's cold judge reads)", b.resultLines, b.compiledInFrame);
    CHECK(b.ran && b.window > 0 && b.code == b.window,
          "THE LAW (b): decision B's window reads its closed form - %u of %u px exactly (half(0.15) by the store's rounding, "
          "0, 0)", b.code, b.window);
    std::printf("FRAMES %d\n", a.frames + b.frames);
    if (!failures) fs::remove_all(dir, ec);
    if (failures) std::printf("shadercache.property_regenerates: FAILED (%d)\n", failures);
    else std::printf("shadercache.property_regenerates: PASSED\n");
    return failures ? 1 : 0;
}
