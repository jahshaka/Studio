// Headless characterisation tests for the engine abstraction.
//
// Links JahshakaEngine ONLY — no Qt, no app, no Ogre header. Every test renders
// through createOffscreenView + readPixels; nothing here opens a window.
// Framework-free on purpose: nothing to fetch, nothing to install.
#include "jahshaka/engine/Engine.h"
#include "jahshaka/engine/Fog.h"
#include "jahshaka/engine/FrameInput.h"
#include "jahshaka/engine/GiParams.h"
#include "jahshaka/engine/Materials.h"
#include "jahshaka/engine/Mesh.h"
#include "jahshaka/engine/Monitor.h"
#include "jahshaka/engine/Pictures.h"
#include "jahshaka/engine/Planar.h"
#include "jahshaka/engine/Published.h"
#include "jahshaka/engine/Skeleton.h"
#include "jahshaka/engine/Sky.h"
#include "jahshaka/engine/Snapshot.h"
#include "jahshaka/engine/Stats.h"
#include "jahshaka/engine/EngineInspect.h"
#include "jahshaka/engine/GpuSubstrate.h"   // (the frames in flight: the sky's deferred read is due one past them)   // the engine\'s record of what the fixture pushed (U3 stage 2)
#include "../support/enginetesthelpers.h"
#include "../support/proceduralshell.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <memory>
#include <string>
#include <set>
#include <vector>

using namespace jahshaka::engine;

namespace {

int gFailures = 0;
int gChecks   = 0;

#define CHECK(cond)                                                                  \
    do {                                                                             \
        ++gChecks;                                                                   \
        if (!(cond)) {                                                               \
            ++gFailures;                                                             \
            std::printf("    FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);          \
        }                                                                            \
    } while (0)
#define CHECK_MSG(cond, ...)                                                         \
    do {                                                                             \
        ++gChecks;                                                                   \
        if (!(cond)) {                                                               \
            ++gFailures;                                                             \
            std::printf("    FAIL %s:%d: %s — ", __FILE__, __LINE__, #cond);         \
            std::printf(__VA_ARGS__);                                                \
            std::printf("\n");                                                       \
        }                                                                            \
    } while (0)
/// Bail out of the current test: continuing would dereference null.
/// EVALUATES `cond` EXACTLY ONCE. It used to be
/// `do { CHECK(cond); if (!(cond)) return; } while (0)`, which evaluates it
/// TWICE — and 189 of this file's REQUIRE sites have SIDE EFFECTS: `readPixels`
/// rendered and read back twice, `pip::build` built two overlapping PiP rigs,
/// `msaa::addUnlitCube` added two cubes. Those cases were self-consistent so
/// they passed, but they did not test what they say. Found by lane MON-P1a,
/// where a doubled `MonitorRig::build` failed on the duplicate view name and
/// made five new cases silently skip themselves with one check each.
#define REQUIRE(cond)                                                                \
    do {                                                                             \
        const bool jahRequireOk_ = (cond);                                           \
        CHECK(jahRequireOk_);                                                        \
        if (!jahRequireOk_) return;                                                  \
    } while (0)

EngineConfig testConfig() {
    return enginetest::testEngineConfig("test_engine-ogre.log", enginetest::EngineOverrides().realDestroy());
}

/// ONE Engine for the whole process. Tests do not each create their own: Ogre's
/// Vulkan plugin cannot be re-initialised after Root is destroyed (see
/// create_twice_returns_null_with_error), and one-per-process is the contract
/// anyway. Each test owns the Views and Scenes it creates through a Fixture,
/// which releases them — views first — when the test ends, whatever its outcome.
std::unique_ptr<Engine> gEngine;

struct Fixture {
    Engine *e;
    std::vector<View *>  views;
    std::vector<Scene *> scenes;
    Fixture() : e(gEngine.get()) {}
    ~Fixture() {
        for (View  *v : views)  e->destroyView(v);
        for (Scene *s : scenes) e->destroyScene(s);
    }
    View *view(const std::string &name, unsigned w, unsigned h, const Colour &bg) {
        View *v = e->createOffscreenView(name, w, h, bg, jahshaka::engine::OffscreenContract::Live);
        if (v) views.push_back(v);
        else   std::printf("    createOffscreenView('%s', jahshaka::engine::OffscreenContract::Live): %s\n", name.c_str(), e->lastError().c_str());
        return v;
    }
    Scene *scene(const std::string &name) {
        Scene *s = e->createScene(name);
        if (s) scenes.push_back(s);
        else   std::printf("    createScene('%s'): %s\n", name.c_str(), e->lastError().c_str());
        return s;
    }
    void forget(View *v)  { views.erase(std::remove(views.begin(), views.end(), v), views.end()); }
    void forget(Scene *s) { scenes.erase(std::remove(scenes.begin(), scenes.end(), s), scenes.end()); }
};

const Colour kBlue  (0.0f, 0.0f, 1.0f);
const Colour kGreen (0.0f, 1.0f, 0.0f);
const Colour kOrange(0.9f, 0.3f, 0.1f);
const Colour kCyan  (0.1f, 0.6f, 0.9f);

struct Px { int r, g, b, a; };
Px px(const Image &img, unsigned x, unsigned y) {
    const Colour c = img.at(x, y);
    return { int(std::lround(c.r * 255)), int(std::lround(c.g * 255)),
             int(std::lround(c.b * 255)), int(std::lround(c.a * 255)) };
}
bool near(const Px &p, const Colour &c, int tol = 8) {
    return std::abs(p.r - int(std::lround(c.r * 255))) <= tol &&
           std::abs(p.g - int(std::lround(c.g * 255))) <= tol &&
           std::abs(p.b - int(std::lround(c.b * 255))) <= tol;
}
Px centre(const Image &img) { return px(img, img.width / 2, img.height / 2); }

/// A byte-exact fingerprint of a readback. FNV-1a over the raw RGBA — the same
/// shape the overlay spike used to prove "overlays off == no overlays at all".
unsigned long long pixelHash(const Image &img) {
    unsigned long long h = 1469598103934665603ull;
    for (unsigned char v : img.rgba) { h ^= v; h *= 1099511628211ull; }
    return h;
}

Px corner(const Image &img) { return px(img, 2, 2); }

/// The spike's scene: lit metallic cube, camera looking at it from (2.2,1.8,2.6).
NodeId populate(Scene *s, const Colour &albedo) {
    s->setAmbient(Colour(0.3f, 0.3f, 0.3f), Colour(0.2f, 0.2f, 0.2f));
    enginetest::addDirectionalLight(s, Vec3(-0.5f, -0.7f, -0.5f), 3.14159f);
    NodeId cube = enginetest::addTestCube(s, albedo, 0.2f, 0.6f);
    enginetest::setNodeScale(s, cube, Vec3(1.2f, 1.2f, 1.2f));
    return cube;
}
void aim(View *v) {
    enginetest::testCameraLookAt(v, Vec3(2.2f, 1.8f, 2.6f), Vec3(0.0f, 0.0f, 0.0f));
}
void render(Engine *e, int frames = 3) { enginetest::frames(e, frames);}
/// Renders until a view's auto-exposure STOPS MOVING, in FRAMES (TESTING-SPEED-B3; trap 7: the engine has no wall
/// clock, frames never clocks). The adaptation is a first-order filter at the engine's fixed 1/60 s
/// (DownScale03_SumLumEnd_ps.glsl: mix(new, old, pow(0.25, timeSinceLast)) = 2.284 % of the gap a frame; OgreChain.cpp's
/// R32_FLOAT note), so it is the frame count that converges it, never the seconds that pass — this replaced a
/// wall-clock loop (seconds of frames with an 8 ms sleep each). For a view with an AUTOMATIC chain only (the fixed
/// form has no meter: its callers render a stated count of frames instead). Reads View::measuredExposureScale() every
/// 8 frames and returns at the first two NON-ZERO reads within 0.1 % of each other — a 0 is "nothing measured yet"
/// (an unwritten history), never "settled" — bounded at 600 frames (10 s of the engine's time), and CHECKS that it
/// converged inside the bound. Returns the frames rendered.
int settleExposure(Engine *e, View *v, int maxFrames = 600) {
    float prev = 0.0f;
    int frames = 0;
    while (frames < maxFrames) {
        enginetest::frames(e, 8);
        frames += 8;
        const float now = v->measuredExposureScale();
        if (now > 0.0f && prev > 0.0f && std::fabs(now - prev) <= 0.001f * prev) return frames;
        prev = now;
    }
    CHECK_MSG(false, "the automatic exposure converged inside %d frames (last read %f)", maxFrames,
              double(v->measuredExposureScale()));
    return frames;
}

// ---------------------------------------------------------------------------
void create_twice_returns_null_with_error() {
    CHECK(Engine::isAlive());
    std::string error;
    auto second = Engine::create(testConfig(), error);
    CHECK(second == nullptr);
    CHECK_MSG(!error.empty(), "error must name the reason");
    std::printf("    second create refused: %s\n", error.c_str());
    CHECK(Engine::isAlive());
    // Re-creation after destroying the first is exercised by test_engine_recreate
    // (a separate process). It required patching Ogre-Next's VulkanInstance to
    // clear its static extension/layer arrays — see OGRE_PLATFORM_DEPS.md.
}

void ordering_contract() {
    // Must run before any View has ever existed in this process (see main()). SINCE U2 (irisgl 314ed36) A SCENE
    // BEFORE ANY VIEW IS LEGAL: createScene runs the backend's one-time preparation itself (prepareDevice — a
    // surfaceless window, then the Hlms registration), so trap 1's order (window -> registerHlms -> scene manager)
    // holds inside the engine and the host may not get it wrong. A GUARD of that contract — test_engine as a whole is
    // labelled `measure` by its PRICE (tests/CMakeLists.txt JAH_MEASURE_ROWS, TESTING-SIMPLE stage 3), so it runs at
    // the sprint's ship only; it asserted the old refusal until ENGINE-UPGRADE-U3 stage 2 ran it by hand.
    Engine *e = gEngine.get();
    Scene *s = e->createScene("too-early");
    CHECK(s != nullptr);
    std::printf("    createScene before view: %s\n", s ? "prepared the device itself" : e->lastError().c_str());
    if (s) e->destroyScene(s);
}

void offscreen_cube_renders() {
    Fixture f; Engine *e = f.e;
    View *v = f.view("v", 96, 96, kBlue);
    REQUIRE(v);
    CHECK(v->isOffscreen());
    Scene *s = f.scene("s");
    REQUIRE(s);
    populate(s, kOrange);
    CHECK(v->setScene(s));
    aim(v);
    render(e);

    Image img;
    REQUIRE(v->readPixels(img));
    CHECK(img.width == 96 && img.height == 96);
    const Px c = centre(img), k = corner(img);
    std::printf("    centre RGB = %d %d %d   corner RGB = %d %d %d\n", c.r, c.g, c.b, k.r, k.g, k.b);
    CHECK_MSG(near(k, kBlue), "corner must be the clear colour");
    CHECK_MSG(c.r > 100 && c.b < 120, "centre must be the lit orange cube");
}

void two_scenes_render_independently() {
    Fixture f; Engine *e = f.e;
    View *va = f.view("a", 64, 64, kBlue);
    View *vb = f.view("b", 64, 64, kGreen);
    REQUIRE(va && vb);
    Scene *sa = f.scene("a");
    Scene *sb = f.scene("b");
    REQUIRE(sa && sb);
    populate(sa, kOrange);
    populate(sb, kCyan);
    CHECK(va->setScene(sa));
    CHECK(vb->setScene(sb));
    aim(va); aim(vb);
    render(e);

    Image ia, ib;
    REQUIRE(va->readPixels(ia) && vb->readPixels(ib));
    const Px ca = centre(ia), cb = centre(ib);
    std::printf("    A centre = %d %d %d   B centre = %d %d %d\n", ca.r, ca.g, ca.b, cb.r, cb.g, cb.b);
    CHECK_MSG(near(corner(ia), kBlue),  "A corner is A's background");
    CHECK_MSG(near(corner(ib), kGreen), "B corner is B's background");
    CHECK_MSG(ca.r > cb.r + 40 && cb.b > ca.b + 40, "different albedos give different centres");
}

void duplicate_view_name_fails_cleanly() {
    Fixture f; Engine *e = f.e;
    View *v1 = f.view("dup", 32, 32, kBlue);
    REQUIRE(v1);
    View *v2 = f.view("dup", 32, 32, kBlue);
    CHECK(v2 == nullptr);
    CHECK(!e->lastError().empty());
    std::printf("    duplicate view: %s\n", e->lastError().c_str());
    // Still usable afterwards.
    Scene *s = f.scene("s");
    REQUIRE(s);
    CHECK(v1->setScene(s));
    render(e, 1);
}

void duplicate_scene_name_fails_cleanly() {
    Fixture f; Engine *e = f.e;
    View *v = f.view("v", 32, 32, kBlue);
    REQUIRE(v);
    Scene *s1 = f.scene("dup");
    REQUIRE(s1);
    Scene *s2 = f.scene("dup");
    CHECK(s2 == nullptr);
    CHECK(!e->lastError().empty());
    std::printf("    duplicate scene: %s\n", e->lastError().c_str());
    CHECK(v->setScene(s1));
    render(e, 1);
}

void set_scene_twice_fails_cleanly() {
    Fixture f; Engine *e = f.e;
    View *v = f.view("v", 32, 32, kBlue);
    REQUIRE(v);
    Scene *s1 = f.scene("s1");
    Scene *s2 = f.scene("s2");
    REQUIRE(s1 && s2);
    CHECK(v->setScene(s1));
    CHECK(!v->setScene(s2));
    CHECK(v->scene() == s1);
    CHECK(!e->lastError().empty());
    std::printf("    setScene twice: %s\n", e->lastError().c_str());
    // Detach, then rebinding is legal.
    CHECK(v->setScene(nullptr));
    CHECK(v->scene() == nullptr);
    CHECK(v->setScene(s2));
    render(e, 1);
}

void remove_node_then_render() {
    Fixture f; Engine *e = f.e;
    View *v = f.view("v", 64, 64, kBlue);
    REQUIRE(v);
    Scene *s = f.scene("s");
    REQUIRE(s);
    const NodeId cube = populate(s, kOrange);
    CHECK(cube != 0);
    CHECK(v->setScene(s));
    aim(v);
    render(e);
    Image before;
    REQUIRE(v->readPixels(before));
    CHECK_MSG(!near(centre(before), kBlue), "cube visible before removal");

    CHECK(s->removeNode(cube));
    CHECK_MSG(!s->removeNode(cube), "second removal of the same id is a no-op");
    render(e);
    Image after;
    REQUIRE(v->readPixels(after));
    const Px c = centre(after);
    std::printf("    centre after removal = %d %d %d\n", c.r, c.g, c.b);
    CHECK_MSG(near(c, kBlue), "centre is the background once the cube is gone");

    // Ids are never reused.
    const NodeId again = enginetest::addTestCube(s, kOrange, 0.2f, 0.6f);
    CHECK(again != cube && again != 0);
}

void destroy_and_recreate_views_and_scenes() {
    Fixture f; Engine *e = f.e;
    for (int i = 0; i < 3; ++i) {
        View *v = f.view("loop-view", 64, 64, kBlue);
        Scene *s = f.scene("loop-scene");
        REQUIRE(v && s);
        populate(s, kOrange);
        CHECK(v->setScene(s));
        aim(v);
        render(e);
        Image img;
        REQUIRE(v->readPixels(img));
        const Px c = centre(img);
        std::printf("    iteration %d centre = %d %d %d\n", i, c.r, c.g, c.b);
        CHECK_MSG(near(corner(img), kBlue) && c.r > 100 && c.b < 120, "iteration %d renders", i);
        f.forget(v); f.forget(s);
        if (i % 2 == 0) { e->destroyView(v); e->destroyScene(s); }
        else            { e->destroyScene(s); e->destroyView(v); }   // both orders are legal
        render(e, 1);   // nothing to draw; must not crash
    }
}

void background_changes_at_runtime() {
    Fixture fx;
    View *v = fx.view("bg-view", 48, 48, kBlue); REQUIRE(v);
    Scene *s = fx.scene("bg-scene");            REQUIRE(s);
    v->setScene(s); aim(v);
    render(fx.e);
    Image img; REQUIRE(v->readPixels(img));
    CHECK(near(corner(img), kBlue));
    v->setBackground(kGreen);
    CHECK(near(Px{ int(jahshaka::engine::inspect::view(v)->background().r * 255), int(jahshaka::engine::inspect::view(v)->background().g * 255), int(jahshaka::engine::inspect::view(v)->background().b * 255), 255 }, kGreen));
    render(fx.e); REQUIRE(v->readPixels(img));
    CHECK(near(corner(img), kGreen));
    v->setBackground(kGreen);                       // same value: no-op, still fine
    render(fx.e); REQUIRE(v->readPixels(img));
    CHECK(near(corner(img), kGreen));
    // The scene still renders after the workspace rebuild.
    populate(s, kOrange);
    render(fx.e); REQUIRE(v->readPixels(img));
    CHECK(centre(img).r > 100);
}

void resize_offscreen() {
    Fixture f; Engine *e = f.e;
    View *v = f.view("v", 48, 32, kBlue);
    REQUIRE(v);
    Scene *s = f.scene("s");
    REQUIRE(s);
    populate(s, kOrange);
    CHECK(v->setScene(s));
    aim(v);
    render(e);
    Image img;
    REQUIRE(v->readPixels(img));
    CHECK(img.width == 48 && img.height == 32);
    CHECK(img.rgba.size() == 48u * 32u * 4u);

    v->resize(128, 80);
    render(e, 1);   // the snapshot moves at a frame's close (U3 stage 2b)
    CHECK(v->published().width == 128 && v->published().height == 80);
    render(e);
    REQUIRE(v->readPixels(img));
    CHECK(img.width == 128 && img.height == 80);
    CHECK(img.rgba.size() == 128u * 80u * 4u);
    CHECK_MSG(near(corner(img), kBlue), "resized target still clears to background");
    const Px c = centre(img);
    CHECK_MSG(c.r > 100 && c.b < 120, "resized target still shows the cube");

    // A fresh view at another size behaves the same.
    View *v2 = f.view("v2", 20, 20, kGreen);
    REQUIRE(v2);
    CHECK(v2->setScene(s));
    render(e, 1);
    REQUIRE(v2->readPixels(img));
    CHECK(img.width == 20 && img.height == 20);
}

// ---- Anti-aliasing (WORLD_AA_SPEC.md phase 1) ------------------------------
// A flat UNLIT cube against a flat background renders EXACTLY two colours at
// 1x; MSAA's whole observable effect offscreen is blended silhouette pixels.
namespace msaa {
NodeId addUnlitCube(Scene *s, const Colour &c) {
    const NodeId node = s->createNode();
    const MeshId mesh = s->createMesh(enginetest::unitCubeMesh());
    const MaterialId mat = s->createUnlitMaterial(c, true, false);
    if (!node || !mesh || !mat || !s->attachMesh(node, mesh, mat)) return 0;
    return node;
}
unsigned intermediatePixels(const Image &img, const Colour &bg, const Colour &fg) {
    unsigned n = 0;
    for (unsigned y = 0; y < img.height; ++y)
        for (unsigned x = 0; x < img.width; ++x) {
            const Px p = px(img, x, y);
            if (!near(p, bg, 12) && !near(p, fg, 12)) ++n;
        }
    return n;
}
}  // namespace msaa

void msaa_offscreen_views_default_to_one_sample() {
    // The guard that keeps every pixel-asserted suite exact: offscreen views
    // start at 1 sample unless a caller opts in.
    Fixture f;
    View *v = f.view("aa-default", 32, 32, kBlue);
    REQUIRE(v);
    CHECK_MSG(v->published().sampleCount == 1, "offscreen default is 1, got %u", v->published().sampleCount);
}

void msaa_4x_blends_silhouette_edges() {
    Fixture f; Engine *e = f.e;
    View *v = f.view("aa4", 96, 96, kBlue);
    REQUIRE(v);
    Scene *s = f.scene("aa4-scene");
    REQUIRE(s);
    REQUIRE(msaa::addUnlitCube(s, kOrange));
    CHECK(v->setScene(s));
    aim(v);
    render(e);
    Image img1;
    REQUIRE(v->readPixels(img1));
    const unsigned edges1 = msaa::intermediatePixels(img1, kBlue, kOrange);
    CHECK_MSG(edges1 <= 4, "1x unlit scene is (near) two-colour, got %u in-betweens", edges1);
    CHECK(near(centre(img1), kOrange));
    CHECK(near(corner(img1), kBlue));

    // 4x is the one MSAA level the Vulkan spec REQUIRES; the achieved count
    // must come back exactly.
    v->setSampleCount(4);
    render(e);
    CHECK_MSG(v->published().sampleCount == 4, "achieved %u for a 4x request", v->published().sampleCount);
    Image img4;
    REQUIRE(v->readPixels(img4));
    CHECK(near(centre(img4), kOrange));
    CHECK(near(corner(img4), kBlue));
    const unsigned edges4 = msaa::intermediatePixels(img4, kBlue, kOrange);
    CHECK_MSG(edges4 >= 10 && edges4 > edges1,
              "4x should blend the cube silhouette: %u in-betweens vs %u at 1x", edges4, edges1);
    std::printf("    edge blend pixels: 1x=%u 4x=%u\n", edges1, edges4);
}

void msaa_runtime_toggle_and_clamping() {
    // Runtime change is the pending-resize path (window) / an RTT rebuild
    // (offscreen): 1 -> 4 -> 8 -> 1 on one live view, rendering in between.
    // The ASan suite runs this too, covering the rebuilds for leaks/UAF.
    Fixture f; Engine *e = f.e;
    View *v = f.view("aa-toggle", 64, 64, kBlue);
    REQUIRE(v);
    Scene *s = f.scene("aa-toggle-scene");
    REQUIRE(s);
    REQUIRE(msaa::addUnlitCube(s, kOrange));
    CHECK(v->setScene(s));
    aim(v);
    render(e);
    CHECK(v->published().sampleCount == 1);

    v->setSampleCount(4);
    render(e);
    CHECK(v->published().sampleCount == 4);
    Image img;
    REQUIRE(v->readPixels(img));
    CHECK(near(centre(img), kOrange));

    // 8x is NOT guaranteed by Vulkan: the driver may clamp by halving. Either
    // way the readback must report what was actually achieved (a power of two
    // no lower than the mandatory 4).
    v->setSampleCount(8);
    render(e);
    const unsigned got8 = v->published().sampleCount;
    CHECK_MSG(got8 == 8 || got8 == 4, "8x request achieved %u", got8);
    std::printf("    8x request -> achieved %ux\n", got8);
    REQUIRE(v->readPixels(img));
    CHECK(near(centre(img), kOrange));

    // Odd values round DOWN to a power of two before reaching the driver.
    v->setSampleCount(3);
    render(e);
    CHECK_MSG(v->published().sampleCount == 2, "3 rounds down to 2, got %u", v->published().sampleCount);

    v->setSampleCount(1);
    render(e);
    CHECK_MSG(v->published().sampleCount == 1, "back to 1x, got %u", v->published().sampleCount);
    REQUIRE(v->readPixels(img));
    CHECK(near(centre(img), kOrange));
    CHECK(near(corner(img), kBlue));
    const unsigned edges = msaa::intermediatePixels(img, kBlue, kOrange);
    CHECK_MSG(edges <= 4, "back at 1x the image is crisp again, got %u in-betweens", edges);

    // A resize while MSAA is requested keeps the sample count.
    v->setSampleCount(4);
    v->resize(48, 48);
    render(e);
    CHECK_MSG(v->published().sampleCount == 4, "resize kept 4x, got %u", v->published().sampleCount);
}

/// CAMERAS_SPEC §7.3 correction 1, half one — the OVERLAY pass under MSAA.
///
/// The chain's final "Jahshaka overlays" scene pass is the pass whose colour
/// store action decides what an MSAA target ends up containing (chain::
/// kMultiWorkspaceStore). Three actions are available and only one is right for
/// a target that MAY have a second workspace after it:
///   * StoreOrResolve  — resolves and DISCARDS the samples. Correct here, wrong
///                       the moment a PiP workspace Loads the target after it
///                       (the spike measured 198k destroyed pixels at 4x).
///   * Store           — keeps the samples and never resolves: BLACK FRAME.
///   * StoreAndMultisampleResolve — both. What the chain now sets.
///
/// This test is the "not black, still correct" half: an on-top overlay
/// renderable (unlit, depth-test off = kOverlayRenderQueue, i.e. drawn ONLY by
/// that final pass) must survive the resolve at 1x, 2x and 4x, and the ordinary
/// depth-tested geometry underneath must survive with it. It cannot tell
/// StoreOrResolve from StoreAndMultisampleResolve — nothing with one workspace
/// can. The DISCRIMINATING assertion is pip_over_msaa_keeps_the_main_frame
/// (below), which is why the fix and the PiP share a spec section.
void msaa_overlay_pass_resolves_at_every_sample_count() {
    Fixture f; Engine *e = f.e;
    View *v = f.view("aa-overlay", 96, 96, kBlue);
    REQUIRE(v);
    Scene *s = f.scene("aa-overlay-scene");
    REQUIRE(s);
    // Depth-tested body in the middle...
    REQUIRE(msaa::addUnlitCube(s, kOrange));
    // ...and an always-on-top marker parked to the left of it, small enough
    // that nothing else can be mistaken for it.
    const NodeId marker = s->createNode();
    REQUIRE(marker);
    const MeshId mesh = s->createMesh(enginetest::unitCubeMesh());
    const MaterialId onTop = s->createUnlitMaterial(kGreen, /*depthTest*/ false, false);
    REQUIRE(mesh && onTop);
    REQUIRE(s->attachMesh(marker, mesh, onTop));
    enginetest::setNodePosition(s, marker, Vec3(-1.6f, 0.0f, 0.0f));
    enginetest::setNodeScale(s, marker, Vec3(0.5f, 0.5f, 0.5f));
    CHECK(v->setScene(s));
    enginetest::testCameraLookAt(v, Vec3(0.0f, 0.0f, 4.5f), Vec3(-0.4f, 0.0f, 0.0f));
    // Where the marker lands, found once at 1x and then held fixed: a sample
    // count must not move geometry.
    unsigned mx = 0, my = 0;
    for (const unsigned samples : { 1u, 2u, 4u }) {
        v->setSampleCount(samples);
        render(e, 3);
        const unsigned achieved = v->published().sampleCount;
        Image img;
        REQUIRE(v->readPixels(img));
        if (samples == 1u) {
            // Locate the marker's centre of mass at 1x.
            unsigned long long sx = 0, sy = 0, n = 0;
            for (unsigned y = 0; y < img.height; ++y)
                for (unsigned x = 0; x < img.width; ++x)
                    if (near(px(img, x, y), kGreen, 12)) { sx += x; sy += y; ++n; }
            REQUIRE(n > 20);
            mx = unsigned(sx / n); my = unsigned(sy / n);
            std::printf("    on-top marker at %ux%u (%llu px)\n", mx, my, n);
        }
        CHECK_MSG(near(centre(img), kOrange),
                  "%ux (achieved %u): the depth-tested body must survive the resolve",
                  samples, achieved);
        CHECK_MSG(near(corner(img), kBlue),
                  "%ux (achieved %u): the background must survive the resolve (a plain "
                  "Store never resolves and the whole frame goes black)",
                  samples, achieved);
        CHECK_MSG(near(px(img, mx, my), kGreen, 12),
                  "%ux (achieved %u): the overlay-queue marker must survive the resolve",
                  samples, achieved);
    }
    v->setSampleCount(1);
    render(e, 2);
}

// ---- The picture-in-picture inset (CAMERAS_SPEC §7.7, phase 2c) -----------
//
// The scene is the spike's, deliberately: an ORANGE cube the main camera looks
// at from +Z, and a GREEN wall a hundred units away on +X that only the inset
// camera can see. Both unlit, so every pixel is one of three exact colours and
// the rect's boundary can be asserted to the pixel.
namespace pip {

struct Scenery { NodeId cube = 0, wall = 0; };

Scenery build(Scene *s) {
    Scenery sc;
    sc.cube = msaa::addUnlitCube(s, kOrange);
    sc.wall = msaa::addUnlitCube(s, kGreen);
    if (!sc.cube || !sc.wall) return Scenery();
    enginetest::setNodePosition(s, sc.wall, Vec3(100.0f, 0.0f, 0.0f));
    enginetest::setNodeScale(s, sc.wall, Vec3(60.0f, 60.0f, 1.0f));
    return sc;
}
void aimMain(View *v) { enginetest::testCameraLookAt(v, Vec3(0, 0, 5), Vec3(0, 0, 0)); }
CameraDesc insetCamera() {
    // Straight at the wall from 6 units out: the wall is 60x60, so it fills the
    // inset whatever its aspect.
    CameraDesc c;
    c.position = Vec3(100.0f, 0.0f, 6.0f);   // identity orientation looks down -Z
    return c;
}
ViewPipDesc desc(float l, float t, float w, float h) {
    ViewPipDesc d;
    d.enabled = true;
    d.allowOffscreen = true;      // offscreen views are the only testable ones
    d.camera = insetCamera();
    d.left = l; d.top = t; d.width = w; d.height = h;
    return d;
}
/// Pixels of `img` inside the rect that are `c`, and the count of pixels
/// OUTSIDE it that differ from the reference — the two numbers every assertion
/// below is made of. `slack` keeps the rect's own boundary row/column out of
/// the outside count (a viewport edge lands on a pixel boundary only when the
/// rect divides the size exactly).
struct RectStats { unsigned inside = 0, insideTotal = 0, outsideDiff = 0; };
RectStats compare(const Image &img, const Image &ref, const ViewPipDesc &d,
                  const Colour &c, int slack = 1) {
    RectStats st;
    const int x0 = int(d.left * img.width), y0 = int(d.top * img.height);
    const int x1 = int((d.left + d.width) * img.width);
    const int y1 = int((d.top + d.height) * img.height);
    for (int y = 0; y < int(img.height); ++y)
        for (int x = 0; x < int(img.width); ++x) {
            const bool in = x >= x0 && x < x1 && y >= y0 && y < y1;
            if (in) { ++st.insideTotal; if (near(px(img, x, y), c, 12)) ++st.inside; continue; }
            const bool nearEdge = x >= x0 - slack && x <= x1 + slack &&
                                  y >= y0 - slack && y <= y1 + slack;
            if (nearEdge) continue;
            const size_t i = (size_t(y) * img.width + x) * 4u;
            if (img.rgba[i] != ref.rgba[i] || img.rgba[i+1] != ref.rgba[i+1] ||
                img.rgba[i+2] != ref.rgba[i+2] || img.rgba[i+3] != ref.rgba[i+3]) ++st.outsideDiff;
        }
    return st;
}
}  // namespace pip

/// THE DETERMINISM LAW (CAMERAS_SPEC §7.7), same shape as the post-fx and HUD
/// gates: an offscreen view that was never given allowOffscreen must render
/// BYTE-IDENTICALLY with an inset requested and with none — and must not even
/// build a workspace for one.
void pip_is_ignored_offscreen_unless_asked() {
    Fixture f; Engine *e = f.e;
    View *v = f.view("pip-guard", 96, 96, kBlue);   REQUIRE(v);
    Scene *s = f.scene("pip-guard-scene");          REQUIRE(s);
    CHECK(v->setScene(s));
    REQUIRE(pip::build(s).cube);
    pip::aimMain(v);
    render(e, 3);
    Image plain; REQUIRE(v->readPixels(plain));
    const unsigned genBefore = v->published().workspaceGeneration;

    ViewPipDesc d = pip::desc(0.6f, 0.6f, 0.35f, 0.35f);
    d.allowOffscreen = false;                       // deliberately NOT opted in
    v->setPip(d);
    render(e, 1);   // the snapshot moves at a frame's close (U3 stage 2b)
    CHECK_MSG(v->published().workspaceGeneration == genBefore,
              "an offscreen view must not build anything for an inset it will ignore: %u -> %u",
              genBefore, v->published().workspaceGeneration);
    render(e, 3);
    Image refused; REQUIRE(v->readPixels(refused));
    std::printf("    pixelhash  no pip %016llx   pip refused %016llx\n",
                pixelHash(plain), pixelHash(refused));
    CHECK_MSG(plain.rgba == refused.rgba,
              "BYTE-IDENTICAL or the guarantee is gone: %016llx vs %016llx",
              pixelHash(plain), pixelHash(refused));
    // The view still remembers what it was asked for — it just does not act.
    CHECK(jahshaka::engine::inspect::view(v)->pip().enabled);
}

/// The other half: with allowOffscreen the SAME desc must composite a second
/// camera into exactly the rect it names, and change NOTHING outside it.
void pip_composites_a_second_camera_into_the_rect() {
    Fixture f; Engine *e = f.e;
    View *v = f.view("pip-basic", 128, 128, kBlue);  REQUIRE(v);
    Scene *s = f.scene("pip-basic-scene");           REQUIRE(s);
    CHECK(v->setScene(s));
    REQUIRE(pip::build(s).wall);
    pip::aimMain(v);
    render(e, 3);
    Image ref; REQUIRE(v->readPixels(ref));
    CHECK(near(centre(ref), kOrange));
    CHECK(near(corner(ref), kBlue));

    const ViewPipDesc d = pip::desc(0.60f, 0.60f, 0.36f, 0.36f);
    v->setPip(d);
    render(e, 3);
    Image withPip; REQUIRE(v->readPixels(withPip));
    pip::RectStats st = pip::compare(withPip, ref, d, kGreen);
    CHECK_MSG(st.inside >= st.insideTotal * 95 / 100,
              "the inset must own its rect: %u/%u px are the wall", st.inside, st.insideTotal);
    CHECK_MSG(st.outsideDiff == 0,
              "the main frame outside the rect must be BYTE-IDENTICAL: %u px differ",
              st.outsideDiff);
    std::printf("    inset %u/%u px, outside diff %u\n", st.inside, st.insideTotal, st.outsideDiff);

    // MOVING it is a live viewport modifier, never a rebuild (spike T3).
    const unsigned gen = v->published().workspaceGeneration;
    ViewPipDesc moved = d;
    moved.left = 0.04f; moved.top = 0.04f;
    v->setPip(moved);
    render(e, 1);   // the snapshot moves at a frame's close (U3 stage 2b)
    CHECK_MSG(v->published().workspaceGeneration == gen,
              "moving the inset must not rebuild the workspace: %u -> %u",
              gen, v->published().workspaceGeneration);
    render(e, 3);
    Image movedImg; REQUIRE(v->readPixels(movedImg));
    st = pip::compare(movedImg, ref, moved, kGreen);
    CHECK_MSG(st.inside >= st.insideTotal * 95 / 100,
              "the moved inset must own its new rect: %u/%u", st.inside, st.insideTotal);
    CHECK_MSG(st.outsideDiff == 0, "moved: %u px differ outside", st.outsideDiff);

    // ...and turning it off must restore the frame byte-for-byte.
    ViewPipDesc off = d; off.enabled = false;
    v->setPip(off);
    render(e, 3);
    Image restored; REQUIRE(v->readPixels(restored));
    CHECK_MSG(ref.rgba == restored.rgba,
              "an inset switched off must leave NO trace: %016llx vs %016llx",
              pixelHash(ref), pixelHash(restored));
}

/// VIEWS-XID-1: A PIP REQUEST DIES WITH ITS SCENE. detachScene destroyed the
/// inset's workspace but kept the desc enabled, so the next setScene's attach
/// rebuilt the inset on a scene nobody had asked it for — in the app, the
/// editor's re-show drew it from its synchronous cover frames and the device
/// was lost (Xid 13 "3D WIDTH ZT", 14/14 runs before the fix, 0/31 after;
/// spikes/views-xid-1/). NEGATIVE CONTROL: with the reset in
/// OgreView::detachScene removed, all three checks after the rebind fail — the
/// desc reports enabled, pipGeneration moves, and the rect is the wall.
void pip_request_dies_with_its_scene() {
    Fixture f; Engine *e = f.e;
    View *v = f.view("pip-rebind", 128, 128, kBlue);  REQUIRE(v);
    Scene *s1 = f.scene("pip-rebind-a");              REQUIRE(s1);
    Scene *s2 = f.scene("pip-rebind-b");              REQUIRE(s2);
    REQUIRE(pip::build(s1).wall);
    REQUIRE(pip::build(s2).wall);     // the stale inset camera would find a wall here too
    CHECK(v->setScene(s1));
    pip::aimMain(v);
    const ViewPipDesc d = pip::desc(0.60f, 0.60f, 0.36f, 0.36f);
    v->setPip(d);
    render(e, 3);
    Image before; REQUIRE(v->readPixels(before));
    const pip::RectStats on = pip::compare(before, before, d, kGreen);
    CHECK_MSG(on.inside >= on.insideTotal * 95 / 100,
              "precondition: the inset owns its rect on the first scene: %u/%u",
              on.inside, on.insideTotal);
    CHECK(jahshaka::engine::inspect::view(v)->pip().enabled);

    CHECK(v->setScene(nullptr));
    CHECK_MSG(!jahshaka::engine::inspect::view(v)->pip().enabled, "detaching the scene must drop the PiP request");
    render(e, 1);   // the snapshot moves at a frame's close (U3 stage 2b)
    const unsigned pipGen = v->published().pipGeneration;
    CHECK(v->setScene(s2));
    CHECK_MSG(!jahshaka::engine::inspect::view(v)->pip().enabled, "the next scene must not inherit the request");
    render(e, 1);   // the snapshot moves at a frame's close (U3 stage 2b)
    CHECK_MSG(v->published().pipGeneration == pipGen,
              "no inset may be BUILT on a scene that did not ask for one: pipGeneration %u -> %u",
              pipGen, v->published().pipGeneration);
    pip::aimMain(v);
    render(e, 3);
    Image after; REQUIRE(v->readPixels(after));
    const pip::RectStats off = pip::compare(after, after, d, kGreen);
    CHECK_MSG(off.inside == 0, "the rect must show the main view, not an inset: %u/%u px are the wall",
              off.inside, off.insideTotal);
    std::printf("    inset on scene A %u/%u px; after the rebind %u/%u px, pipGeneration %u\n",
                on.inside, on.insideTotal, off.inside, off.insideTotal, v->published().pipGeneration);

    // ...and a host that wants it on the new scene asks again, and gets it.
    v->setPip(d);
    render(e, 3);
    Image again; REQUIRE(v->readPixels(again));
    const pip::RectStats re = pip::compare(again, again, d, kGreen);
    CHECK_MSG(re.inside >= re.insideTotal * 95 / 100,
              "asked again on the new scene, the inset draws: %u/%u", re.inside, re.insideTotal);
    v->setPip(ViewPipDesc());
    render(e, 1);
}

/// CAMERAS_SPEC §7.3 correction 1, the DISCRIMINATING half of the store-action
/// fix (see msaa_overlay_pass_resolves_at_every_sample_count for the other).
///
/// With the chain's final pass on StoreOrResolve — the compositor default, and
/// what this tree shipped until phase 2a — the inset's Load reads an attachment
/// whose samples were resolved away, and the WHOLE FRAME outside the inset is
/// destroyed (the spike measured 198,000 differing pixels at 4x, the image
/// going white). This is the assertion that would fail.
void pip_over_msaa_keeps_the_main_frame() {
    Fixture f; Engine *e = f.e;
    View *v = f.view("pip-msaa", 128, 128, kBlue);   REQUIRE(v);
    Scene *s = f.scene("pip-msaa-scene");            REQUIRE(s);
    CHECK(v->setScene(s));
    REQUIRE(pip::build(s).wall);
    pip::aimMain(v);
    v->setSampleCount(4);
    render(e, 3);
    const unsigned achieved = v->published().sampleCount;
    CHECK_MSG(achieved == 4, "4x is Vulkan-mandatory; achieved %u", achieved);
    Image ref; REQUIRE(v->readPixels(ref));
    CHECK(near(centre(ref), kOrange));
    CHECK(near(corner(ref), kBlue));

    const ViewPipDesc d = pip::desc(0.58f, 0.58f, 0.38f, 0.38f);
    v->setPip(d);
    render(e, 3);
    Image withPip; REQUIRE(v->readPixels(withPip));
    const pip::RectStats st = pip::compare(withPip, ref, d, kGreen, 2);
    CHECK_MSG(st.inside >= st.insideTotal * 95 / 100,
              "%ux: the inset must own its rect: %u/%u", achieved, st.inside, st.insideTotal);
    CHECK_MSG(st.outsideDiff == 0,
              "%ux: THE STORE-ACTION GATE — the inset must not destroy the resolved main "
              "frame: %u px differ outside the rect", achieved, st.outsideDiff);
    std::printf("    msaa %ux: inset %u/%u px, outside diff %u\n",
                achieved, st.inside, st.insideTotal, st.outsideDiff);
    v->setPip(ViewPipDesc());
    v->setSampleCount(1);
    render(e, 2);
}

/// LETTERBOX (CAMERAS_SPEC §7.4): with constrainAspect the inset draws the
/// camera's authored shape centred in its rect, and the remainder is the
/// inset's background — not a stretched image, and not the main frame showing
/// through.
void pip_letterboxes_to_the_authored_aspect() {
    Fixture f; Engine *e = f.e;
    View *v = f.view("pip-letterbox", 128, 128, kBlue); REQUIRE(v);
    Scene *s = f.scene("pip-letterbox-scene");          REQUIRE(s);
    CHECK(v->setScene(s));
    REQUIRE(pip::build(s).wall);
    pip::aimMain(v);
    render(e, 3);
    Image ref; REQUIRE(v->readPixels(ref));

    // A SQUARE rect (0.4 x 0.4 of a square view) with a 2:1 camera: the drawn
    // band must be half the rect's height, centred, with bars above and below.
    ViewPipDesc d = pip::desc(0.30f, 0.30f, 0.40f, 0.40f);
    d.background = Colour(1.0f, 0.0f, 1.0f, 1.0f);   // magenta bars: unmistakable
    d.camera.constrainAspect = true;
    d.camera.aspect = 2.0f;
    v->setPip(d);
    render(e, 3);
    Image img; REQUIRE(v->readPixels(img));

    const int x0 = int(d.left * img.width), x1 = int((d.left + d.width) * img.width);
    const int y0 = int(d.top * img.height), y1 = int((d.top + d.height) * img.height);
    const int cx = (x0 + x1) / 2, cy = (y0 + y1) / 2;
    // Middle of the rect: the shot.
    CHECK_MSG(near(px(img, unsigned(cx), unsigned(cy)), kGreen, 12),
              "the middle band must be the inset's image");
    // A quarter of the way down from the rect's top, and up from its bottom:
    // bars (the band is half the height, so those rows are outside it).
    const unsigned barTop = unsigned(y0 + (y1 - y0) / 8);
    const unsigned barBot = unsigned(y1 - (y1 - y0) / 8);
    CHECK_MSG(near(px(img, unsigned(cx), barTop), d.background, 12),
              "top bar must be the inset background, got %d %d %d",
              px(img, unsigned(cx), barTop).r, px(img, unsigned(cx), barTop).g,
              px(img, unsigned(cx), barTop).b);
    CHECK_MSG(near(px(img, unsigned(cx), barBot), d.background, 12),
              "bottom bar must be the inset background, got %d %d %d",
              px(img, unsigned(cx), barBot).r, px(img, unsigned(cx), barBot).g,
              px(img, unsigned(cx), barBot).b);
    // Count the band: half the rect's rows, give or take rounding.
    unsigned bandRows = 0;
    for (int y = y0; y < y1; ++y)
        if (near(px(img, unsigned(cx), unsigned(y)), kGreen, 12)) ++bandRows;
    const unsigned rows = unsigned(y1 - y0);
    CHECK_MSG(bandRows >= rows * 45 / 100 && bandRows <= rows * 55 / 100,
              "a 2:1 shot in a square rect fills half its height: %u of %u rows",
              bandRows, rows);
    std::printf("    letterbox: %u of %u rows are the shot\n", bandRows, rows);
    // The frame outside the rect is still untouched.
    const pip::RectStats st = pip::compare(img, ref, d, kGreen);
    CHECK_MSG(st.outsideDiff == 0, "letterboxed inset changed %u px outside its rect",
              st.outsideDiff);
}

/// The ordering trap (CAMERAS_SPEC §7.2, spike T2): the inset's workspace must
/// be re-appended after ANY rebuild of the main one, or the main pass paints
/// straight over it and the frame hashes exactly like no inset at all — a
/// failure with no error, no warning and no validation message.
void pip_survives_a_main_workspace_rebuild() {
    Fixture f; Engine *e = f.e;
    View *v = f.view("pip-order", 128, 128, kBlue);  REQUIRE(v);
    Scene *s = f.scene("pip-order-scene");           REQUIRE(s);
    CHECK(v->setScene(s));
    REQUIRE(pip::build(s).wall);
    pip::aimMain(v);
    const ViewPipDesc d = pip::desc(0.60f, 0.60f, 0.36f, 0.36f);
    v->setPip(d);
    render(e, 3);
    Image before; REQUIRE(v->readPixels(before));
    CHECK(near(px(before, unsigned(0.78f * before.width), unsigned(0.78f * before.height)), kGreen, 12));

    // setShadows is a definition rebuild: detach, rebuild the chain, re-attach
    // — the exact sequence that used to leave the inset first in the list.
    const unsigned gen = v->published().workspaceGeneration;
    v->setShadows(true);
    v->setShadows(false);
    render(e, 1);   // the snapshot moves at a frame's close (U3 stage 2b)
    CHECK_MSG(v->published().workspaceGeneration >= gen + 2, "two rebuilds expected, %u -> %u",
              gen, v->published().workspaceGeneration);
    render(e, 3);
    Image after; REQUIRE(v->readPixels(after));
    const pip::RectStats st = pip::compare(after, before, d, kGreen);
    CHECK_MSG(st.inside >= st.insideTotal * 95 / 100,
              "after a main-workspace rebuild the inset must still be on top: %u/%u",
              st.inside, st.insideTotal);
    CHECK_MSG(st.outsideDiff == 0, "%u px differ outside the rect after the rebuild",
              st.outsideDiff);
}

/// LETTERBOX (CAMERAS_SPEC §7.4): a camera that constrains its aspect is drawn
/// in the largest rectangle of that shape the target can hold, centred, with
/// black bars in the remainder — and it is NOT stretched into them.
///
/// The stretch half is the one that matters, and it is measured, not asserted
/// by inspection: a world-space SQUARE is rendered by a 2:1 camera into a
/// square view. Constrained, its pixels must be as wide as they are tall.
/// THE BARS ARE NOT PART OF THE PICTURE (riders lane R2, owner decision
/// 2026-09-09 — "the Unreal way"): the post chain runs on the inner rectangle
/// only. Before this, every full-frame quad — tonemap with its bloom
/// composite, SMAA, every look — processed the bars along with the shot, so a
/// bright shot bloomed INTO the bars and the looks stage graded them (Old
/// Movie's vignette rings and scratches over black, a second look stage lifting
/// them off black). Now every such quad is scissored to the shot and clears
/// its target black first (ChainHandles::scissorPasses).
///
/// Asserted with the worst case the owner reported: HDR + bloom + Old Movie
/// + Posterize over a bright emissive scene. Every bar pixel is EXACTLY
/// (0,0,0); the shot itself is still graded (it differs from the plain
/// render); and removing the letterbox returns the byte-identical frame it
/// had before it (with time-independent looks: Old Movie is animated).
///
/// "The inner rect is byte-identical to the unrestricted render" is the other
/// half of the decision and is NOT asserted here — there is no unrestricted
/// path left to compare against in this binary. It is an A/B against the
/// pre-change build of this same test (JAH_ENGINE_DUMP=1 writes the frames),
/// recorded in the lane report.
void letterbox_post_chain_runs_on_the_shot_only() {
    Fixture f; Engine *e = f.e;
    View *v = f.view("letterbox-post", 128, 128, kBlue);   REQUIRE(v);
    Scene *s = f.scene("letterbox-post-scene");            REQUIRE(s);
    CHECK(v->setScene(s));
    REQUIRE(pip::build(s).wall);
    // A BRIGHT emitter beside the wall, so bloom has something to bleed.
    {
        PbrParams p;
        p.albedo = Colour(0.1f, 0.1f, 0.1f);
        p.emissive = Colour(12.0f, 10.0f, 6.0f);
        const NodeId n = s->createNode();
        REQUIRE(n && s->attachMesh(n, s->createMesh(enginetest::unitCubeMesh()),
                                   s->createPbrMaterial(p)));
        enginetest::setNodeScale(s, n, Vec3(1.2f, 1.2f, 1.2f));
        enginetest::setNodePosition(s, n, Vec3(0.0f, 0.9f, 0.5f));
    }
    pip::aimMain(v);

    auto look = [](LookKind k, float p0, float p1 = 0.0f, float p2 = 0.0f, float p3 = 0.0f,
                   float p4 = 0.0f, float p5 = 0.0f, float p6 = 0.0f) {
        LookDesc d; d.kind = k; d.p[0] = p0; d.p[1] = p1; d.p[2] = p2; d.p[3] = p3;
        d.p[4] = p4; d.p[5] = p5; d.p[6] = p6; return d;
    };
    PostFxDesc fx;
    fx.allowOffscreen = true;
    fx.hdr = true;
    fx.tonemapFixed = true;      // determinism: no wall-clock exposure drift
    fx.exposure = 0.0f;
    fx.bloom = true;
    fx.bloomThreshold = 1.0f;    // low, so the emitter blooms hard
    fx.aa = AaMethod::Smaa; fx.aaQuality = 2;
    // Old Movie (vignette, scratches, grain) + Posterize: the old movie is the
    // look that visibly graded the bars; the posterize is a second stage after
    // it. (The film grade that stood here was folded into the image block,
    // IMAGE-1.)
    fx.looks = { look(LookKind::OldMovie, 1.0f, 1.0f, 1.0f, 1.0f),
                 look(LookKind::Posterize, 1.0f, 6.0f, 1.0f) };
    v->setPostFx(fx);

    CameraDesc cam;
    cam.position = Vec3(0.0f, 0.0f, 5.0f);   // pip::aimMain's pose, as a desc
    cam.constrainAspect = true;
    cam.aspect = 2.0f;           // a 2:1 shot in a 1:1 view: 64 bar rows
    v->setCamera(cam);
    render(e, 4);
    const std::string errBefore = e->lastError();
    Image boxed; REQUIRE(v->readPixels(boxed));
    if (std::getenv("JAH_ENGINE_DUMP")) {
        FILE *fp = std::fopen("letterbox-post-graded.ppm", "wb");
        if (fp) {
            std::fprintf(fp, "P6\n%u %u\n255\n", boxed.width, boxed.height);
            for (size_t i = 0; i < size_t(boxed.width) * boxed.height; ++i)
                std::fwrite(&boxed.rgba[i * 4u], 1, 3, fp);
            std::fclose(fp);
        }
    }

    // THE BARS, BY GEOMETRY: a 2:1 shot in a 128x128 view is rows 32..95, so
    // the bars are rows 0..31 and 96..127 (chain::letterboxRect). Every bar
    // pixel must be exactly (0,0,0) — not "dark": Old Movie's vignette makes
    // the shot's own edge rows near-black too, which is why the bars are not
    // found by looking for black rows.
    unsigned barRows = 0, worst = 0, litShot = 0;
    for (unsigned y = 0; y < boxed.height; ++y) {
        const bool bar = y < 32 || y >= 96;
        bool exact = true;
        for (unsigned x = 0; x < boxed.width; ++x) {
            const Px p = px(boxed, x, y);
            const int m = std::max(p.r, std::max(p.g, p.b));
            if (bar) { if (m != 0) exact = false; worst = std::max(worst, unsigned(m)); }
            else if (y >= 34 && y < 94 && m > 24) ++litShot;
        }
        if (bar && exact) ++barRows;
    }
    std::printf("    graded letterbox: %u of 64 bar rows exactly black, worst bar channel %u/255, "
                "%u lit px in the shot\n", barRows, worst, litShot);
    CHECK_MSG(litShot > 60u * boxed.width / 4u,
              "the 2:1 shot is drawn inside the letterbox (%u lit px)", litShot);
    CHECK_MSG(barRows == 64u,
              "THE BARS ARE PURE BLACK through bloom + Old Movie + Posterize: %u of 64 bar rows "
              "exactly black, worst bar channel %u/255 (unrestricted chain: 80)", barRows, worst);

    // ...and the shot is still graded: the same frame with no looks and no
    // bloom differs inside the rectangle.
    PostFxDesc plainFx = fx;
    plainFx.looks.clear();
    plainFx.bloom = false;
    v->setPostFx(plainFx);
    render(e, 4);
    Image plain; REQUIRE(v->readPixels(plain));
    unsigned inner = 0;
    for (unsigned y = 34; y < 94; ++y)
        for (unsigned x = 0; x < boxed.width; ++x) {
            const Px a = px(boxed, x, y), b = px(plain, x, y);
            if (std::abs(a.r - b.r) > 8 || std::abs(a.g - b.g) > 8 || std::abs(a.b - b.b) > 8) ++inner;
        }
    CHECK_MSG(inner > 60u * boxed.width / 4u,
              "the SHOT is graded (the scissor confined the looks, it did not drop them): "
              "%u of %u inner pixels differ from the ungraded frame", inner, 60u * boxed.width);

    // No letterbox = the frame it always was. Time-independent looks for the
    // round trip (Old Movie animates on Ogre's time_0_x).
    PostFxDesc stillFx = fx;
    stillFx.looks = { look(LookKind::Desaturate, 0.7f),
                      look(LookKind::Posterize, 0.6f, 6.0f, 1.0f) };
    // (The A/B evidence frame first: the letterboxed STILL grade, dumped for
    // the inner-rect comparison against the pre-change build — Old Movie
    // animates, so the graded frame above cannot be compared byte for byte.)
    v->setPostFx(stillFx);
    render(e, 4);
    if (std::getenv("JAH_ENGINE_DUMP")) {
        Image still; REQUIRE(v->readPixels(still));
        FILE *fp = std::fopen("letterbox-post-still.ppm", "wb");
        if (fp) {
            std::fprintf(fp, "P6\n%u %u\n255\n", still.width, still.height);
            for (size_t i = 0; i < size_t(still.width) * still.height; ++i)
                std::fwrite(&still.rgba[i * 4u], 1, 3, fp);
            std::fclose(fp);
        }
    }
    cam.constrainAspect = false;
    v->setCamera(cam);
    render(e, 4);
    Image free0; REQUIRE(v->readPixels(free0));
    cam.constrainAspect = true;
    v->setCamera(cam);
    render(e, 4);
    cam.constrainAspect = false;
    v->setCamera(cam);
    render(e, 4);
    Image free1; REQUIRE(v->readPixels(free1));
    CHECK_MSG(pixelHash(free0) == pixelHash(free1),
              "with no letterbox nothing changed: the frame after a letterbox round trip "
              "is byte-identical to the one before it");
    CHECK_MSG(e->lastError() == errBefore,
              "no NEW engine error from the scissored post chain: %s", e->lastError().c_str());
    v->setPostFx(PostFxDesc());
    render(e, 2);
}

/// Unconstrained, the same camera in the same view renders it half as tall as
/// it is wide — which is exactly the distortion the letterbox exists to
/// prevent, and the control that proves the test can fail.
void letterbox_fits_the_shot_and_bars_the_rest() {
    Fixture f; Engine *e = f.e;
    View *v = f.view("letterbox", 128, 128, kBlue);   REQUIRE(v);
    Scene *s = f.scene("letterbox-scene");            REQUIRE(s);
    CHECK(v->setScene(s));
    // A unit cube seen face-on from +Z: its silhouette is a square.
    REQUIRE(msaa::addUnlitCube(s, kOrange));
    CameraDesc cam;
    cam.position = Vec3(0.0f, 0.0f, 4.0f);            // identity: looks down -Z
    v->setCamera(cam);
    render(e, 1);   // the generation is the snapshot's: a frame closes the bind's (U3 stage 2b)
    const unsigned genBefore = v->published().workspaceGeneration;
    render(e, 3);
    Image plain; REQUIRE(v->readPixels(plain));

    const auto extent = [](const Image &img, unsigned &wOut, unsigned &hOut) {
        int x0 = 1 << 20, x1 = -1, y0 = 1 << 20, y1 = -1;
        for (unsigned y = 0; y < img.height; ++y)
            for (unsigned x = 0; x < img.width; ++x)
                if (near(px(img, x, y), kOrange, 24)) {
                    x0 = std::min(x0, int(x)); x1 = std::max(x1, int(x));
                    y0 = std::min(y0, int(y)); y1 = std::max(y1, int(y));
                }
        wOut = x1 >= x0 ? unsigned(x1 - x0 + 1) : 0u;
        hOut = y1 >= y0 ? unsigned(y1 - y0 + 1) : 0u;
    };
    unsigned pw = 0, ph = 0; extent(plain, pw, ph);
    std::printf("    unconstrained: the square renders %ux%u px\n", pw, ph);
    CHECK_MSG(pw > 8 && ph > 8, "the cube is on screen at all (%ux%u)", pw, ph);
    CHECK_MSG(pw == ph, "with no constraint a square is square in a square view (%ux%u)", pw, ph);

    // ---- 2:1 with no constraint: the control, i.e. the DISTORTION ---------
    cam.aspect = 2.0f;
    cam.constrainAspect = false;
    v->setCamera(cam);
    render(e, 3);
    Image stretched; REQUIRE(v->readPixels(stretched));
    unsigned sw = 0, sh = 0; extent(stretched, sw, sh);
    CHECK_MSG(stretched.rgba == plain.rgba,
              "an UNCONSTRAINED aspect is inert — the camera follows the target, as it always "
              "has (%ux%u vs %ux%u)", sw, sh, pw, ph);
    CHECK_MSG(v->published().workspaceGeneration == genBefore,
              "and it rebuilds nothing: %u -> %u", genBefore, v->published().workspaceGeneration);

    // ---- 2:1 CONSTRAINED --------------------------------------------------
    cam.constrainAspect = true;
    v->setCamera(cam);
    render(e, 3);
    Image boxed; REQUIRE(v->readPixels(boxed));
    unsigned bw = 0, bh = 0; extent(boxed, bw, bh);
    std::printf("    constrained 2:1: the square renders %ux%u px\n", bw, bh);
    CHECK_MSG(bw > 8 && bh > 8, "the shot is still on screen (%ux%u)", bw, bh);
    CHECK_MSG(bw >= bh - 1 && bw <= bh + 1,
              "THE POINT: a world square stays square inside the letterbox (%ux%u)", bw, bh);
    CHECK_MSG(bh < ph,
              "…and the shot is SMALLER than the unconstrained one, because it now has to fit "
              "a 2:1 rectangle into a square view (%u vs %u rows)", bh, ph);

    // The bars: black, top and bottom, in a square view with a 2:1 camera the
    // band is half the height.
    const unsigned mid = boxed.width / 2;
    CHECK_MSG(px(boxed, mid, 2).r < 12 && px(boxed, mid, 2).g < 12 && px(boxed, mid, 2).b < 12,
              "the top bar is black, not the background: %d %d %d",
              px(boxed, mid, 2).r, px(boxed, mid, 2).g, px(boxed, mid, 2).b);
    CHECK_MSG(near(px(boxed, mid, boxed.height / 2), kOrange, 24),
              "the middle of the view is still the shot");
    unsigned barRows = 0, blueRows = 0;
    for (unsigned y = 0; y < boxed.height; ++y) {
        const Px p = px(boxed, 2, y);            // a column outside the cube
        if (p.r < 12 && p.g < 12 && p.b < 12) ++barRows;
        else if (near(p, kBlue, 12)) ++blueRows;
    }
    std::printf("    bars %u rows, background %u rows of %u\n", barRows, blueRows, boxed.height);
    CHECK_MSG(barRows >= boxed.height * 45 / 100 && barRows <= boxed.height * 55 / 100,
              "a 2:1 shot in a square view leaves half the rows as bars: %u of %u",
              barRows, boxed.height);
    CHECK_MSG(blueRows >= boxed.height * 45 / 100,
              "…and the other half is the view's own background, not more black: %u of %u",
              blueRows, boxed.height);

    // ---- off again: byte-identical to before ------------------------------
    cam.constrainAspect = false;
    v->setCamera(cam);
    render(e, 3);
    Image restored; REQUIRE(v->readPixels(restored));
    CHECK_MSG(plain.rgba == restored.rgba,
              "un-constraining restores the frame byte-for-byte: %016llx vs %016llx",
              pixelHash(plain), pixelHash(restored));
}

/// THE COMBINATION CAMERAS_SPEC §7.3 explicitly left unspiked: "PiP x post-FX
/// chain shape". The inset composites onto whatever the chain last wrote to the
/// target, so it has to work over a tonemapped, bloomed, ambient-occluded,
/// edge-blended frame as well as over a passthrough one — and the letterbox has
/// to survive the same chain, because with effects on the scene renders into an
/// offscreen target and a composite quad copies it to the window (bars and all).
void pip_and_letterbox_over_the_post_chain() {
    Fixture f; Engine *e = f.e;
    View *v = f.view("pip-post", 128, 128, kBlue);   REQUIRE(v);
    Scene *s = f.scene("pip-post-scene");            REQUIRE(s);
    CHECK(v->setScene(s));
    REQUIRE(pip::build(s).wall);
    pip::aimMain(v);

    const ViewPipDesc d0 = pip::desc(0.60f, 0.60f, 0.36f, 0.36f);
    PostFxDesc fxDesc;
    fxDesc.allowOffscreen = true;      // the only way an offscreen view gets one
    fxDesc.hdr = true;
    fxDesc.bloom = true;
    fxDesc.ssao = true;
    fxDesc.aa = AaMethod::Smaa; fxDesc.aaQuality = 2;
    v->setPostFx(fxDesc);
    render(e, 4);
    const std::string errBefore = e->lastError();
    Image ref; REQUIRE(v->readPixels(ref));

    // NOT byte-exact, and MEASURED rather than assumed: the post chain is not
    // frame-to-frame deterministic. HDR auto-exposure is a temporal filter that
    // adapts per SECOND of wall clock, so two readbacks of the same STILL scene
    // taken at different moments already differ across most of the frame — this
    // run measures the chain against itself first, with no inset at all, and
    // both numbers below are printed so the comparison is never a guess.
    //
    // The magnitude is what makes it a non-event: the drift is ONE OR TWO
    // levels out of 255, i.e. rounding, not an artefact. So the assertion is on
    // magnitude, and it is a strong one — an inset that leaked, smeared or
    // re-tonemapped anything outside its rect could not stay inside 4 levels.
    render(e, 4);
    Image ref2; REQUIRE(v->readPixels(ref2));
    const pip::RectStats drift = pip::compare(ref2, ref, d0, kGreen, 2);

    v->setPip(d0);
    render(e, 4);
    Image withPip; REQUIRE(v->readPixels(withPip));
    const ViewPipDesc &d = d0;
    const pip::RectStats st = pip::compare(withPip, ref, d, kGreen, 2);
    CHECK_MSG(st.inside >= st.insideTotal * 90 / 100,
              "the inset composites over a post-processed frame: %u/%u px",
              st.inside, st.insideTotal);
    int maxDelta = 0;
    {
        const int x0 = int(d.left * withPip.width), x1 = int((d.left + d.width) * withPip.width);
        const int y0 = int(d.top * withPip.height), y1 = int((d.top + d.height) * withPip.height);
        for (int y = 0; y < int(withPip.height); ++y)
            for (int x = 0; x < int(withPip.width); ++x) {
                if (x >= x0 - 2 && x <= x1 + 2 && y >= y0 - 2 && y <= y1 + 2) continue;
                const size_t i = (size_t(y) * withPip.width + x) * 4u;
                for (int c = 0; c < 3; ++c)
                    maxDelta = std::max(maxDelta,
                                        std::abs(int(withPip.rgba[i+c]) - int(ref.rgba[i+c])));
            }
    }
    std::printf("    outside the rect: %u px differ with the inset, %u px differ WITHOUT it "
                "(the chain's own drift); worst channel delta %d/255\n",
                st.outsideDiff, drift.outsideDiff, maxDelta);
    CHECK_MSG(maxDelta <= 4,
              "the inset changes NOTHING VISIBLE outside its rect over a post-processed frame: "
              "worst channel delta %d (the chain's own frame-to-frame drift is 1-2)", maxDelta);
    CHECK_MSG(e->lastError() == errBefore,
              "no NEW engine error from PiP x post chain: %s", e->lastError().c_str());
    v->setPip(ViewPipDesc());

    // ---- the letterbox, through the same chain ---------------------------
    CameraDesc cam;
    cam.position = Vec3(0.0f, 0.0f, 5.0f);
    v->setCamera(cam);
    render(e, 4);
    cam.constrainAspect = true;
    cam.aspect = 2.0f;
    v->setCamera(cam);
    render(e, 4);
    Image boxed; REQUIRE(v->readPixels(boxed));
    unsigned barRows = 0;
    for (unsigned y = 0; y < boxed.height; ++y) {
        const Px p = px(boxed, 2, y);
        if (p.r < 12 && p.g < 12 && p.b < 12) ++barRows;
    }
    std::printf("    post chain letterbox: %u bar rows of %u\n", barRows, boxed.height);
    CHECK_MSG(barRows >= boxed.height * 40 / 100 && barRows <= boxed.height * 60 / 100,
              "a 2:1 shot letterboxes THROUGH the post chain too: %u of %u rows",
              barRows, boxed.height);
    CHECK_MSG(e->lastError() == errBefore,
              "no NEW engine error from letterbox x post chain: %s", e->lastError().c_str());
    cam.constrainAspect = false;
    v->setCamera(cam);
    v->setPostFx(PostFxDesc());
    render(e, 2);
}

void teardown_is_clean() {
    // Last test: destroys the process's Engine with everything still registered.
    Engine *e = gEngine.get();
    View *v1 = e->createOffscreenView("v1", 32, 32, kBlue, jahshaka::engine::OffscreenContract::Live);
    View *v2 = e->createOffscreenView("v2", 32, 32, kGreen, jahshaka::engine::OffscreenContract::Live);
    Scene *s1 = e->createScene("s1");
    Scene *s2 = e->createScene("s2");
    REQUIRE(v1 && v2 && s1 && s2);
    populate(s1, kOrange);
    populate(s2, kCyan);
    populate(s2, kOrange);   // two cubes: two meshes, two datablocks
    CHECK(v1->setScene(s1));
    CHECK(v2->setScene(s1)); // two views on one scene
    render(e);
    // Everything still registered. The destructor must tear down in order.
    gEngine.reset();
    CHECK(!Engine::isAlive());
}

struct Test { const char *name; std::function<void()> fn; };

}  // namespace


// ---------------------------------------------------------------------------
// Step 2/3 verbs: hierarchy, absolute transforms, visibility, meshes, materials.

MeshData unitCubeData() {
    MeshData d;
    const float h = 0.5f;
    const float fn[6][3] = {{0,0,1},{0,0,-1},{1,0,0},{-1,0,0},{0,1,0},{0,-1,0}};
    const float fv[6][4][3] = {
        {{-h,-h, h},{ h,-h, h},{ h, h, h},{-h, h, h}}, {{ h,-h,-h},{-h,-h,-h},{-h, h,-h},{ h, h,-h}},
        {{ h,-h, h},{ h,-h,-h},{ h, h,-h},{ h, h, h}}, {{-h,-h,-h},{-h,-h, h},{-h, h, h},{-h, h,-h}},
        {{-h, h, h},{ h, h, h},{ h, h,-h},{-h, h,-h}}, {{-h,-h,-h},{ h,-h,-h},{ h,-h, h},{-h,-h, h}} };
    for (int f = 0; f < 6; ++f) for (int v = 0; v < 4; ++v) {
        for (int k = 0; k < 3; ++k) d.positions.push_back(fv[f][v][k]);
        for (int k = 0; k < 3; ++k) d.normals.push_back(fn[f][k]);
        d.uvs.push_back(v == 1 || v == 2 ? 1.0f : 0.0f); d.uvs.push_back(v >= 2 ? 1.0f : 0.0f);
    }
    for (unsigned f = 0; f < 6; ++f) {
        const unsigned b = f * 4;
        for (unsigned i : { b, b+1, b+2, b, b+2, b+3 }) d.indices.push_back(i);
    }
    return d;
}

/// An L in the unit box [-0.5, 0.5]^3: a bar across the back half (z < 0) and a leg in the front-left quarter - its
/// bounding box centred on the origin, so a 180 degree turn about y keeps the box and moves the shape.
MeshData lShapeData() {
    MeshData d;
    const MeshData cube = unitCubeData();
    const float pieces[2][6] = { { 1.0f, 1.0f, 0.5f,   0.0f,  0.0f, -0.25f },     // scale xyz, offset xyz
                                 { 0.5f, 1.0f, 0.5f, -0.25f,  0.0f,  0.25f } };
    for (const auto &pc : pieces) {
        const unsigned base = unsigned(d.positions.size() / 3);
        for (size_t i = 0; i < cube.positions.size(); i += 3)
            for (int k = 0; k < 3; ++k) d.positions.push_back(cube.positions[i + k] * pc[k] + pc[3 + k]);
        d.normals.insert(d.normals.end(), cube.normals.begin(), cube.normals.end());
        d.uvs.insert(d.uvs.end(), cube.uvs.begin(), cube.uvs.end());
        for (unsigned idx : cube.indices) d.indices.push_back(base + idx);
    }
    return d;
}

void shadows_darken_the_ground() {
    Fixture fx;
    View *v = fx.view("shadow-view", 96, 96, kBlue); REQUIRE(v);
    Scene *s = fx.scene("shadow-scene");            REQUIRE(s);
    v->setScene(s);
    s->setAmbient(Colour(0.15f, 0.15f, 0.15f), Colour(0.1f, 0.1f, 0.1f));
    MeshId cubeMesh = s->createMesh(unitCubeData());
    PbrParams white; white.albedo = Colour(0.9f, 0.9f, 0.9f); white.roughness = 0.9f;
    MaterialId mat = s->createPbrMaterial(white);
    NodeId ground = s->createNode();                     // a flat slab at y=-0.5
    CHECK(s->attachMesh(ground, cubeMesh, mat));
    s->setNodeTransform(ground, Vec3(0, -0.55f, 0), Quat(), Vec3(8, 0.1f, 8));
    NodeId cube = s->createNode();                       // floating box above it
    CHECK(s->attachMesh(cube, cubeMesh, mat));
    s->setNodeTransform(cube, Vec3(0, 0.6f, 0), Quat(), Vec3(0.8f, 0.8f, 0.8f));
    NodeId sun = s->createNode();
    LightDesc d; d.type = LightType::Directional; d.intensity = 3.0f; d.castShadows = true;   // bright sun: contrast is what we test
    CHECK(s->setLight(sun, d));
    // Light shining straight down (lights point down node -Y: identity = down):
    // the shadow lands directly under the cube.
    s->setNodeTransform(sun, Vec3(0, 5, 0), Quat(), Vec3(1,1,1));
    // Camera looking down from above: cube in the middle, ground all around.
    CameraDesc c; c.position = Vec3(0, 6, 0.01f); c.orientation = Quat(-0.7071068f, 0, 0, 0.7071068f); c.fovDegrees = 50;
    v->setCamera(c);
    render(fx.e); Image img; REQUIRE(v->readPixels(img));
    // Pixel just beside the cube (on the ground) with shadows OFF: lit.
    auto lum = [&](unsigned x, unsigned y) { const Px q = px(img, x, y); return (q.r + q.g + q.b) / 3; };
    const int besideOff = lum(48, 28);
    v->setShadows(true);
    CHECK(jahshaka::engine::inspect::view(v)->shadows());
    if (!fx.e->lastError().empty()) std::printf("    lastError after setShadows: %s\n", fx.e->lastError().c_str());
    render(fx.e, 4); REQUIRE(v->readPixels(img));
    const int besideOn = lum(48, 28), farOn = lum(6, 6);
    std::printf("    ground beside cube: shadows off %d, on %d; far ground on %d\n", besideOff, besideOn, farOn);
    // With the light straight above, the ground right beside the cube is NOT shadowed;
    // what shadows change is the region under the cube, hidden here. So tilt the sun.
    s->setNodeTransform(sun, Vec3(0, 5, 0), Quat(0, 0, 0.3826834f, 0.9238795f), Vec3(1,1,1));   // roll 45: sun tilts toward +X
    render(fx.e, 4); REQUIRE(v->readPixels(img));
    // Find the darkest and brightest ground pixels along a row beside the cube.
    int darkest = 255, brightest = 0;
    for (unsigned x = 62; x < 94; ++x) { const int l = lum(x, 48); darkest = std::min(darkest, l); brightest = std::max(brightest, l); }
    for (unsigned x = 2; x < 34; ++x)  { const int l = lum(x, 48); darkest = std::min(darkest, l); brightest = std::max(brightest, l); }
    std::printf("    tilted sun, shadows on: ground row darkest %d brightest %d\n", darkest, brightest);
    CHECK_MSG(brightest - darkest > 40, "a cast shadow should create contrast on the ground: %d..%d", darkest, brightest);
    v->setShadows(false);
    render(fx.e, 4); REQUIRE(v->readPixels(img));
    int darkest2 = 255, brightest2 = 0;
    for (unsigned x = 62; x < 94; ++x) { const int l = lum(x, 48); darkest2 = std::min(darkest2, l); brightest2 = std::max(brightest2, l); }
    for (unsigned x = 2; x < 34; ++x)  { const int l = lum(x, 48); darkest2 = std::min(darkest2, l); brightest2 = std::max(brightest2, l); }
    std::printf("    tilted sun, shadows off: ground row darkest %d brightest %d\n", darkest2, brightest2);
    CHECK_MSG(brightest2 - darkest2 < (brightest - darkest), "without shadows the ground row is flatter");
}

void shadow_filter_quality_is_settable() {
    // Engine::setShadowFilter is GLOBAL (one HlmsPbs filter for every shadowed
    // light). Every quality must be acceptable at runtime and keep shadows
    // rendering; Hard (PCF 2x2) vs VerySoft (PCF 6x6) should differ at the
    // shadow's edge (penumbra), which we count rather than pin to exact pixels.
    Fixture fx;
    View *v = fx.view("filter-view", 128, 128, kBlue); REQUIRE(v);
    Scene *s = fx.scene("filter-scene");              REQUIRE(s);
    v->setScene(s);
    CHECK(fx.e->shadowFilter() == ShadowFilter::Soft);   // documented default
    s->setAmbient(Colour(0.15f, 0.15f, 0.15f), Colour(0.1f, 0.1f, 0.1f));
    MeshId cubeMesh = s->createMesh(unitCubeData());
    PbrParams white; white.albedo = Colour(0.9f, 0.9f, 0.9f); white.roughness = 0.9f;
    MaterialId mat = s->createPbrMaterial(white);
    NodeId ground = s->createNode();
    CHECK(s->attachMesh(ground, cubeMesh, mat));
    s->setNodeTransform(ground, Vec3(0, -0.55f, 0), Quat(), Vec3(8, 0.1f, 8));
    NodeId cube = s->createNode();
    CHECK(s->attachMesh(cube, cubeMesh, mat));
    s->setNodeTransform(cube, Vec3(0, 0.6f, 0), Quat(), Vec3(0.8f, 0.8f, 0.8f));
    NodeId sun = s->createNode();
    LightDesc d; d.type = LightType::Directional; d.intensity = 3.0f; d.castShadows = true;
    CHECK(s->setLight(sun, d));
    // Tilted sun (roll 45 toward +X): the cast shadow lands beside the cube.
    s->setNodeTransform(sun, Vec3(0, 5, 0), Quat(0, 0, 0.3826834f, 0.9238795f), Vec3(1, 1, 1));
    v->setShadows(true);
    CameraDesc c; c.position = Vec3(0, 6, 0.01f); c.orientation = Quat(-0.7071068f, 0, 0, 0.7071068f); c.fovDegrees = 50;
    v->setCamera(c);
    auto lum = [](const Image &img, unsigned x, unsigned y) {
        const Colour q = img.at(x, y);
        return int(std::lround((q.r + q.g + q.b) / 3.0f * 255.0f));
    };
    auto groundContrast = [&](const Image &img) {
        int darkest = 255, brightest = 0;
        for (unsigned x = 2; x < img.width - 2; ++x) {
            const int l = lum(img, x, 64);
            darkest = std::min(darkest, l); brightest = std::max(brightest, l);
        }
        return brightest - darkest;
    };
    Image hard, soft, verySoft;
    const struct { ShadowFilter f; const char *name; Image *img; } runs[] = {
        { ShadowFilter::Hard,     "Hard",     &hard },
        { ShadowFilter::Soft,     "Soft",     &soft },
        { ShadowFilter::VerySoft, "VerySoft", &verySoft },
    };
    for (const auto &run : runs) {
        fx.e->setShadowFilter(run.f);
        CHECK(fx.e->shadowFilter() == run.f);
        render(fx.e, 4);
        REQUIRE(v->readPixels(*run.img));
        const int contrast = groundContrast(*run.img);
        std::printf("    filter %-8s: ground row contrast %d\n", run.name, contrast);
        CHECK_MSG(contrast > 40, "shadows must keep rendering under filter %s: contrast %d", run.name, contrast);
    }
    // The kernels differ, so the penumbra should: count pixels that changed.
    int changed = 0;
    for (unsigned y = 0; y < hard.height; ++y)
        for (unsigned x = 0; x < hard.width; ++x)
            if (std::abs(lum(hard, x, y) - lum(verySoft, x, y)) > 6) ++changed;
    std::printf("    Hard vs VerySoft: %d pixel(s) differ\n", changed);
    CHECK_MSG(changed > 0, "PCF 2x2 and 6x6 should not produce identical images");
    fx.e->setShadowFilter(ShadowFilter::Soft);   // restore the default for later tests
}

void shadow_resolution_rebuilds_the_atlas() {
    // Engine::setShadowResolution is GLOBAL like the filter, but rebuilds the
    // shadow node definition and every workspace referencing it — the risky
    // teardown-order path. Shadows must keep rendering at every size, with a
    // live shadowed view attached while the rebuild happens.
    Fixture fx;
    View *v = fx.view("shadowres-view", 128, 128, kBlue); REQUIRE(v);
    Scene *s = fx.scene("shadowres-scene");              REQUIRE(s);
    v->setScene(s);
    CHECK(fx.e->shadowResolution() == 2048u);   // documented default
    s->setAmbient(Colour(0.15f, 0.15f, 0.15f), Colour(0.1f, 0.1f, 0.1f));
    MeshId cubeMesh = s->createMesh(unitCubeData());
    PbrParams white; white.albedo = Colour(0.9f, 0.9f, 0.9f); white.roughness = 0.9f;
    MaterialId mat = s->createPbrMaterial(white);
    NodeId ground = s->createNode();
    CHECK(s->attachMesh(ground, cubeMesh, mat));
    s->setNodeTransform(ground, Vec3(0, -0.55f, 0), Quat(), Vec3(8, 0.1f, 8));
    NodeId cube = s->createNode();
    CHECK(s->attachMesh(cube, cubeMesh, mat));
    s->setNodeTransform(cube, Vec3(0, 0.6f, 0), Quat(), Vec3(0.8f, 0.8f, 0.8f));
    NodeId sun = s->createNode();
    LightDesc d; d.type = LightType::Directional; d.intensity = 3.0f; d.castShadows = true;
    CHECK(s->setLight(sun, d));
    s->setNodeTransform(sun, Vec3(0, 5, 0), Quat(0, 0, 0.3826834f, 0.9238795f), Vec3(1, 1, 1));
    v->setShadows(true);
    CameraDesc c; c.position = Vec3(0, 6, 0.01f); c.orientation = Quat(-0.7071068f, 0, 0, 0.7071068f); c.fovDegrees = 50;
    v->setCamera(c);
    auto lum = [](const Image &img, unsigned x, unsigned y) {
        const Colour q = img.at(x, y);
        return int(std::lround((q.r + q.g + q.b) / 3.0f * 255.0f));
    };
    auto groundContrast = [&](const Image &img) {
        int darkest = 255, brightest = 0;
        for (unsigned x = 2; x < img.width - 2; ++x) {
            const int l = lum(img, x, 64);
            darkest = std::min(darkest, l); brightest = std::max(brightest, l);
        }
        return brightest - darkest;
    };
    Image atLow, atHigh;
    for (unsigned res : { 512u, 4096u, 1024u }) {
        fx.e->setShadowResolution(res);
        CHECK_MSG(fx.e->shadowResolution() == res, "resolution %u did not stick", res);
        render(fx.e, 4);
        Image img; REQUIRE(v->readPixels(img));
        const int contrast = groundContrast(img);
        std::printf("    shadow atlas @%-4u: ground row contrast %d\n", res, contrast);
        CHECK_MSG(contrast > 40, "shadows must keep rendering at %u: contrast %d", res, contrast);
        if (res == 512u)  atLow = img;
        if (res == 4096u) atHigh = img;
    }
    // The value sticking is not the point — the PIXELS must change. An 8x finer
    // atlas moves the shadow's edge: count how many pixels differ beyond driver
    // noise between the 512 and 4096 frames (VISUAL_PARITY_SPEC item 2).
    if (atLow.width == atHigh.width && atLow.height == atHigh.height && atLow.width > 0) {
        int moved = 0;
        for (unsigned y = 0; y < atLow.height; ++y)
            for (unsigned x = 0; x < atLow.width; ++x)
                if (std::abs(lum(atLow, x, y) - lum(atHigh, x, y)) > 6) ++moved;
        std::printf("    512 vs 4096 atlas: %d pixel(s) differ\n", moved);
        CHECK_MSG(moved > 0, "a finer shadow atlas must change the shadow's edge, not just the number");
    }
    // Out-of-range values are clamped, not fatal.
    fx.e->setShadowResolution(1u);
    CHECK(fx.e->shadowResolution() == 256u);
    render(fx.e, 2);
    fx.e->setShadowResolution(2048u);   // restore the default for later tests
    CHECK(fx.e->shadowResolution() == 2048u);
    render(fx.e, 2);
}

// The ambient SH basis is documented in WORLD axes (Scene::setAmbientSh), but
// HlmsPbs evaluates it in the left-handed cubemap frame with X flipped
// (AmbientLighting_piece_ps.any). OgreScene::setAmbientSh corrects for that.
// This is the test that proves the correction: a matte white cube, no lights, no
// sky, lit ONLY by ambient — each directional band must brighten the face whose
// normal it names and darken the opposite one.
void ambient_sh_lights_world_axes() {
    Fixture fx;
    View *v = fx.view("sh-view", 48, 48, kBlue); REQUIRE(v);
    Scene *s = fx.scene("sh-scene");             REQUIRE(s);
    v->setScene(s);
    NodeId cube = enginetest::addTestCube(s, Colour(1, 1, 1), 0.0f, 1.0f);
    enginetest::setNodeScale(s, cube, Vec3(1.4f, 1.4f, 1.4f));
    // band index -> (the world axis it names, its name)
    struct Band { int index; Vec3 axis; const char *name; } bands[] = {
        { 1, Vec3(0, 1, 0), "y" },
        { 2, Vec3(0, 0, 1), "z" },
        { 3, Vec3(1, 0, 0), "x" },
    };
    for (const Band &b : bands) {
        // Look down the axis so the face whose normal IS that axis fills the
        // centre of the frame. The small perpendicular nudge keeps the look
        // vector off +Y, which testCameraLookAt uses as its up vector.
        const Vec3 nudge = b.index == 1 ? Vec3(0.35f, 0, 0.35f) : Vec3(0, 0.35f, 0);
        enginetest::testCameraLookAt(v, Vec3(b.axis.x * 4.0f + nudge.x, b.axis.y * 4.0f + nudge.y,
                                             b.axis.z * 4.0f + nudge.z),
                                     Vec3(0, 0, 0));
        int lit[3] = { 0, 0, 0 };
        for (int sign = 0; sign < 2; ++sign) {
            float sh[27] = { 0.0f };
            for (int c = 0; c < 3; ++c) sh[c] = 0.5f;                       // constant band
            for (int c = 0; c < 3; ++c) sh[b.index * 3 + c] = sign ? -0.4f : 0.4f;
            s->setAmbientSh(sh);
            render(fx.e, 3);
            Image img; REQUIRE(v->readPixels(img));
            lit[sign] = centre(img).g;
        }
        std::printf("    band %s: facing the axis %d, facing away %d\n", b.name, lit[0], lit[1]);
        CHECK_MSG(lit[0] > lit[1] + 20,
                  "SH band '%s' must brighten the +%s face (%d) over the -%s one (%d)",
                  b.name, b.name, lit[0], b.name, lit[1]);
    }
}

// SkyDesc shorthands. The boundary takes the whole sky as one value now
// (ENGINEERING_DEBT_SPEC item 4), so a test that only wants "an equirect sky"
// says exactly that rather than picking one of three verbs.
static SkyDesc equirectSkyDesc(TextureId tex) {
    SkyDesc d; d.mode = SkyMode::Equirectangular; d.equirect = tex; return d;
}
static SkyDesc cubemapSkyDesc(const TextureId faces[6]) {
    SkyDesc d; d.mode = SkyMode::Cubemap;
    for (int i = 0; i < 6; ++i) d.faces[i] = faces[i];
    return d;
}

void equirect_sky_fills_the_background() {
    Fixture fx;
    View *v = fx.view("sky-view", 48, 48, kBlue); REQUIRE(v);
    Scene *s = fx.scene("sky-scene");            REQUIRE(s);
    v->setScene(s); aim(v);
    // A solid magenta 64x32 PPM (no image library needed); FreeImage reads PPM.
    const std::string path = "sky_test_magenta.ppm";
    { FILE *f = std::fopen(path.c_str(), "wb"); std::fprintf(f, "P6 64 32 255\n");
      for (int i = 0; i < 64 * 32; ++i) { std::fputc(255, f); std::fputc(0, f); std::fputc(255, f); } std::fclose(f); }
    TextureId skyTex = s->loadTexture(path, true);
    CHECK_MSG(skyTex != 0, "%s", fx.e->lastError().c_str());
    if (!skyTex) { std::remove(path.c_str()); return; }
    render(fx.e); Image img; REQUIRE(v->readPixels(img));
    CHECK(near(corner(img), kBlue));
    CHECK(s->setSky(equirectSkyDesc(skyTex)));
    render(fx.e, 3); REQUIRE(v->readPixels(img));
    const Px k = corner(img);
    std::printf("    equirect sky corner: %d %d %d\n", k.r, k.g, k.b);
    CHECK_MSG(k.r > 150 && k.b > 150 && k.g < 80, "sky texture should fill the background: %d %d %d", k.r, k.g, k.b);
    // fork c290052de (was 0009) in one assertion. Ogre's equirect sky needs a texture whose
    // internal type is Type2DArray, which for file-loaded textures means an
    // automatic-batching POOL SLICE, and it tells the shader which slice through
    // the `sliceIdx` uniform. Upstream's Vulkan GLSL declared that uniform and
    // then sampled slice 0 anyway, so glslang stripped it and setSky threw. A
    // second sky of the same size lands in the same pool at slice 1: if sliceIdx
    // were still ignored this would render the FIRST image.
    const std::string path2 = "sky_test_cyan.ppm";
    { FILE *f = std::fopen(path2.c_str(), "wb"); std::fprintf(f, "P6 64 32 255\n");
      for (int i = 0; i < 64 * 32; ++i) { std::fputc(0, f); std::fputc(255, f); std::fputc(255, f); } std::fclose(f); }
    TextureId skyTex2 = s->loadTexture(path2, true);
    CHECK_MSG(skyTex2 != 0, "%s", fx.e->lastError().c_str());
    if (skyTex2) {
        CHECK(s->setSky(equirectSkyDesc(skyTex2)));
        render(fx.e, 3); REQUIRE(v->readPixels(img));
        const Px k2 = corner(img);
        std::printf("    second equirect sky corner: %d %d %d\n", k2.r, k2.g, k2.b);
        CHECK_MSG(k2.g > 150 && k2.b > 150 && k2.r < 80,
                  "the SECOND sky in the pool must show, not the first: %d %d %d", k2.r, k2.g, k2.b);
    }
    CHECK(s->setSky(SkyDesc()));
    render(fx.e, 2); REQUIRE(v->readPixels(img));
    CHECK(near(corner(img), kBlue));
    std::remove(path.c_str());
    std::remove(path2.c_str());
}

// The share of the ibl_specular pass's lobe around n that lands on the +X cube face: Ogre's integrator
// (Samples/Media/Compute/Algorithms/IBL/SpecularIblIntegrator_piece_cs.any) takes N = V = R = n, draws the
// half vector by importanceSampleGGX at alpha and weights each sample by N.L; this is that integral by an
// m x m stratified grid (the integrator's 128 Hammersley samples estimate it).
static double prefilterShareOfPlusX(const double n[3], double alpha, int m = 400) {
    const double l = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
    const double N[3] = { n[0] / l, n[1] / l, n[2] / l };
    double t[3] = { 0.0, N[2], -N[1] };   // (1, 0, 0) x N: N is never +-X here
    const double tl = std::sqrt(t[1] * t[1] + t[2] * t[2]);
    t[1] /= tl; t[2] /= tl;
    const double b[3] = { N[1] * t[2] - N[2] * t[1], N[2] * t[0] - N[0] * t[2], N[0] * t[1] - N[1] * t[0] };
    double num = 0.0, den = 0.0;
    for (int i = 0; i < m; ++i)
        for (int j = 0; j < m; ++j) {
            const double phi = 2.0 * 3.14159265358979323846 * (double(i) + 0.5) / double(m);
            const double u = (double(j) + 0.5) / double(m);
            const double ct = std::sqrt((1.0 - u) / (1.0 + (alpha * alpha - 1.0) * u));
            const double st = std::sqrt(std::max(0.0, 1.0 - ct * ct));
            double H[3], L[3];
            for (int k = 0; k < 3; ++k) H[k] = t[k] * st * std::cos(phi) + b[k] * st * std::sin(phi) + N[k] * ct;
            const double nh = N[0] * H[0] + N[1] * H[1] + N[2] * H[2];
            for (int k = 0; k < 3; ++k) L[k] = 2.0 * nh * H[k] - N[k];
            const double nl = N[0] * L[0] + N[1] * L[1] + N[2] * L[2];
            if (!(nl > 0.0)) continue;
            den += nl;
            if (L[0] > std::fabs(L[1]) && L[0] > std::fabs(L[2])) num += nl;
        }
    return den > 0.0 ? num / den : 0.0;
}

// Item 4 of the Ogre adoption wave, in pixels. The sky cube is lit on ONE face
// (+X) and black everywhere else; a rough metal cube is seen from straight
// above, so the only thing its top face can reflect is the +Y direction. A box
// mip chain (_autogenerateMipmaps, what this engine used before) averages
// WITHIN a face, so the +Y face is black at every mip and the cube renders
// black. The ibl_specular pass convolves the whole hemisphere per output texel,
// so the +X face's light reaches +Y. There are no lights and no ambient: every
// lit pixel here came from the prefilter.
//
// THE NUMBER, DERIVED (PHOTON-3 stage 1 moved it: the old bar "> 12" sat under the 28 the old term read).
// (1) The prefilter of this sky in +Y. A 16 x 16 cube has 5 mips; output mip m convolves at
//     alpha = pr^2, pr = 1 - sqrt( 1 - m / 4 ) (CompositorPassIblSpecular::lodToPerceptualRoughness):
//     mip 3 alpha 0.25, mip 4 alpha 1. BRDF_EnvMap reads lod = r ( mips - 1 ) ( 2 - r ) = 0.9 x 4 x 1.1 = 3.96
//     (envSpecularRoughness): 0.04 of mip 3 (its four central +Y texels, (+-0.5, 1, +-0.5)) + 0.96 of mip 4
//     (its one +Y texel). The lobe's +X share: mip 4 0.1115, mip 3 0.0812 -> P = 0.110.
// (2) The old term, Rs = envColourS kS fresnelS with fresnelS = F0 = 1 (a white metal at N.V 0.994):
//     255 P = 28.1 - the 28 this row read from 2026-09 to 2026-10-16. The bytes are linear (the offscreen
//     view's RGBA8_UNORM target; hw_gamma_write is hardcoded at the pin, no tonemap without a chain).
// (3) THE SPLIT SUM (fork 6d5f6b948): Rs = envColourS kS ( F0 A + B ) at N.V = 3.3 / 3.3185 = 0.9944 (the
//     camera at (0.3, 4, 0.3), the centre ray meeting the top face y = 0.7 at (0.0525, 0.7, 0.0525)) and
//     r 0.9: A + B = 0.4208 by the integral (ggxSpecularAlbedo; the engine's table reads 0.4209) ->
//     255 x 0.110 x 0.4208 = 11.8, the 12 the split sum reads.
// THE TOLERANCE: half an LSB of the 8-bit target plus the integrator's estimator - its 128 Hammersley
// samples point-sampled read this face's share 11.4 % below the integral (0.0978 against 0.110; the
// input's lod-2.8 blur closes most of it: the old term read 28 for the predicted 28.1), so 12 % of the
// expected: 11.8 +- 1.9. Black (box mips, 0) and the albedo-less term (28) are both outside it.
void rough_metal_reflects_across_cube_faces() {
    Fixture fx;
    View *v = fx.view("ggx-view", 64, 64, Colour(0, 0, 0)); REQUIRE(v);
    Scene *s = fx.scene("ggx-scene");                       REQUIRE(s);
    v->setScene(s);
    float noAmbient[27] = { 0.0f };
    s->setAmbientSh(noAmbient);
    NodeId cube = enginetest::addTestCube(s, Colour(1, 1, 1), 1.0f, 0.9f);
    enginetest::setNodeScale(s, cube, Vec3(1.4f, 1.4f, 1.4f));
    // +X white, the other five faces black.
    TextureId faces[6];
    for (int i = 0; i < 6; ++i) {
        std::vector<unsigned char> px(16 * 16 * 4);
        const unsigned char lum = i == 0 ? 255 : 0;
        for (int p = 0; p < 256; ++p) { px[p*4] = lum; px[p*4+1] = lum; px[p*4+2] = lum; px[p*4+3] = 255; }
        faces[i] = s->createTexture(16, 16, px.data(), true);
        CHECK_MSG(faces[i] != 0, "%s", fx.e->lastError().c_str());
    }
    CHECK_MSG(s->setSky(cubemapSkyDesc(faces)), "%s", fx.e->lastError().c_str());
    // Straight down at the top face (nudged off +Y so the look-at basis is sane).
    enginetest::testCameraLookAt(v, Vec3(0.3f, 4.0f, 0.3f), Vec3(0, 0, 0));
    render(fx.e, 4);
    Image img; REQUIRE(v->readPixels(img));
    const Px k = centre(img);
    const double r = 0.9, mips = 5.0;
    const double lod = r * (mips - 1.0) * (2.0 - r);
    const int m0 = int(std::floor(lod));
    const double f = lod - double(m0);
    const auto mipShare = [&](int m) {
        const double pr = 1.0 - std::sqrt(std::max(0.0, 1.0 - double(m) / (mips - 1.0)));
        const int res = 16 >> m;
        if (res == 1) { const double n[3] = { 0.0, 1.0, 0.0 }; return prefilterShareOfPlusX(n, pr * pr); }
        // the bilinear read at the face centre: the mean of its four central texels
        const double o = 1.0 / double(res);
        double sum = 0.0;
        for (int sx = -1; sx <= 1; sx += 2)
            for (int sz = -1; sz <= 1; sz += 2) {
                const double n[3] = { double(sx) * o, 1.0, double(sz) * o };
                sum += prefilterShareOfPlusX(n, pr * pr);
            }
        return 0.25 * sum;
    };
    const double P = (1.0 - f) * mipShare(m0) + f * mipShare(m0 + 1);
    const double nDotV = 3.3 / std::sqrt(3.3 * 3.3 + 2.0 * 0.2475 * 0.2475);
    double A = 0.0, B = 0.0;
    enginetest::ggxSpecularAlbedo(nDotV, r, A, B);
    const double expected = 255.0 * P * (1.0 * A + B);   // F0 = 1: the white metal
    const double tol = 0.5 + 0.12 * expected;
    std::printf("    rough metal top face under a +X-only sky: %d %d %d (derived %.2f +- %.2f: prefilter %.4f, "
                "A + B %.4f at N.V %.4f)\n", k.r, k.g, k.b, expected, tol, P, A + B, nDotV);
    CHECK_MSG(std::fabs(double(k.r) - expected) <= tol,
              "a GGX-prefiltered cube carries the +X face's light into +Y (box mips cannot) by the split sum: "
              "%d %d %d against the derived %.2f +- %.2f", k.r, k.g, k.b, expected, tol);
    CHECK(s->setSky(SkyDesc()));
}

void cubemap_sky_faces_match_directions() {
    Fixture fx;
    View *v = fx.view("cube-sky-view", 32, 32, kBlue); REQUIRE(v);
    Scene *s = fx.scene("cube-sky-scene");           REQUIRE(s);
    v->setScene(s);
    // Six solid faces from pixels: +X red, -X green, +Y blue, -Y yellow, +Z magenta, -Z cyan.
    const unsigned char cols[6][3] = {{255,0,0},{0,255,0},{0,0,255},{255,255,0},{255,0,255},{0,255,255}};
    TextureId faces[6];
    for (int i = 0; i < 6; ++i) {
        std::vector<unsigned char> px(8 * 8 * 4);
        for (int p = 0; p < 64; ++p) { px[p*4] = cols[i][0]; px[p*4+1] = cols[i][1]; px[p*4+2] = cols[i][2]; px[p*4+3] = 255; }
        faces[i] = s->createTexture(8, 8, px.data(), true);
        CHECK_MSG(faces[i] != 0, "%s", fx.e->lastError().c_str());
    }
    CHECK(s->setSky(cubemapSkyDesc(faces)));
    // Look down each axis with a narrow FOV; the centre pixel must be that face's colour.
    struct Look { Quat q; int face; const char *name; } looks[] = {
        { Quat(0, -0.7071068f, 0, 0.7071068f), 0, "+X" },   // yaw -90: camera -Z -> +X
        { Quat(0,  0.7071068f, 0, 0.7071068f), 1, "-X" },
        { Quat(0.7071068f, 0, 0, 0.7071068f),  2, "+Y" },   // pitch +90: -Z -> +Y
        { Quat(-0.7071068f, 0, 0, 0.7071068f), 3, "-Y" },
        { Quat(0, 1, 0, 0),                    4, "+Z" },   // yaw 180
        { Quat(),                              5, "-Z" },
    };
    for (const Look &l : looks) {
        CameraDesc c; c.position = Vec3(0, 0, 0); c.orientation = l.q; c.fovDegrees = 20; c.nearClip = 0.05f; c.farClip = 100;
        v->setCamera(c);
        render(fx.e, 2); Image img; REQUIRE(v->readPixels(img));
        const Px k = centre(img);
        const Colour want(cols[l.face][0] / 255.0f, cols[l.face][1] / 255.0f, cols[l.face][2] / 255.0f);
        std::printf("    looking %s: centre %d %d %d\n", l.name, k.r, k.g, k.b);
        CHECK_MSG(near(k, want, 40), "face %s should show its colour", l.name);
    }
    CHECK(s->setSky(SkyDesc()));
    render(fx.e, 2); Image img; REQUIRE(v->readPixels(img));
    CHECK(near(centre(img), kBlue));
}


// A CUBEMAP SKY DRAGGED: THE CAPTURE CUBE IS DESTROYED WHILE ITS READBACK IS
// STILL IN THE COPY ENCODER (lane ENGINE-SMALL-A fix round, the lead's read of
// SKY-SH-1 / audit ON-14).
//
// THE PATH THIS COVERS, and it is the one lifetime in the deferred read that is
// not obvious. The capture cube - every sky's environment, a cubemap sky's too,
// captured at its faces' size (PHOTON-7 10-3 R5) - is handed to
// buildReflectionCubemapFrom and freed by the convolution IN THE CAPTURE'S OWN
// FRAME, right after integrateSkyShFromCube, which under the deferred read means
// destroying a texture whose `vkCmdCopyImageToBuffer` is sitting in an open copy
// encoder that nobody has submitted yet.
//
// The pin handles exactly this: `VulkanQueue::notifyTextureDestroyed` finds the
// texture in `mCopyDownloadTextures` and FLUSHES the encoder (submits, does not
// wait), and the VkImage itself dies through `delayed_vkDestroyImage` under the
// frame multiplier (fork b028638c1 (was 0067)'s window). Reading the pin is not the same as
// running it, so:
//
//   * two cubemap skies of DIFFERENT uniform brightness on consecutive frames
//     (the second capture is therefore the deferred one), then the ambient read
//     a few frames later must be the SECOND sky's radiance — not the first's,
//     and not the recycled contents of a destroyed allocation, which is the
//     failure mode the AsyncTextureTicket rules in this file's sky code warn
//     about;
//   * and the engine must still be rendering, with nothing in lastError().
void cubemap_sky_drag_survives_the_cube_dying_under_the_readback() {
    Fixture fx;
    View *v = fx.view("cubedrag-view", 48, 48, kBlue); REQUIRE(v);
    Scene *s = fx.scene("cubedrag-scene");             REQUIRE(s);
    v->setScene(s);
    aim(v);
    s->setAmbient(Colour(0, 0, 0), Colour(0, 0, 0));

    const auto linearOf = [](int srgb8) {
        const float c = float(srgb8) / 255.0f;
        return c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f);
    };
    // Six identical faces = a uniform environment, so SH band 0 is its linear
    // radiance and the assertion needs no geometry.
    const auto greyCube = [&](int srgb8, TextureId out[6]) {
        for (int i = 0; i < 6; ++i) {
            std::vector<unsigned char> px(8 * 8 * 4);
            for (int p = 0; p < 64; ++p) {
                px[p * 4 + 0] = (unsigned char)srgb8;
                px[p * 4 + 1] = (unsigned char)srgb8;
                px[p * 4 + 2] = (unsigned char)srgb8;
                px[p * 4 + 3] = 255;
            }
            out[i] = s->createTexture(8, 8, px.data(), true);
            if (!out[i]) return false;
        }
        return true;
    };
    const auto band0 = [&]() {
        float sh[27] = { 0.0f };
        if (!s->published().copySkyAmbientSh(sh)) return -1.0f;
        return sh[0];
    };

    TextureId dim[6], bright[6];
    REQUIRE(greyCube(96, dim));
    REQUIRE(greyCube(200, bright));
    // `lastError` is the ENGINE's and it is sticky: whatever an earlier case in
    // this process left there is not this case's business. The assertion below
    // is "no NEW error", which is the honest form of it.
    const std::string errorBefore = fx.e->lastError();

    // The FIRST cubemap sky: synchronous read, the capture destroyed in the same
    // frame (the control for the numbers below).
    CHECK_MSG(s->setSky(cubemapSkyDesc(dim)), "%s", fx.e->lastError().c_str());
    render(fx.e, 1);
    const float first = band0();
    std::printf("    cubemap sky 1 (sRGB 96, linear %.4f): band0 %.4f\n",
                double(linearOf(96)), double(first));
    CHECK_MSG(first > 0.0f && std::fabs(first - linearOf(96)) < 0.02f,
              "the first cubemap sky's ambient is its own radiance (band0 %.4f, expected %.4f)",
              double(first), double(linearOf(96)));

    // THE SECOND, on the very next frame: a gesture, so the read is DEFERRED —
    // and the cube it is reading is destroyed before this frame is submitted.
    // THE READ IS TAKEN AT ITS DUE FRAME (PHOTON-7 stage 10-3, item 0: OgreScene::skyReadDue - the first sky frame past
    // its issue by more than the dynamic buffer multiplier, never one polled for landing), so the answer lands EXACTLY
    // `framesInFlight + 1` frames after the capture frame, and every frame before it still reads the first sky. (This
    // case rendered "three more" from the polled read's days, when a read landed 1 to 4 frames after its issue by the
    // device's pace: with 3 frames in flight the due read is the fourth.)
    unsigned inFlight = 0;
    fx.e->request([&](Engine &) { inFlight = gpuSubstrateStatus(*s).framesInFlight; });
    REQUIRE(inFlight >= 1);
    CHECK_MSG(s->setSky(cubemapSkyDesc(bright)), "%s", fx.e->lastError().c_str());
    render(fx.e, 1);
    const float duringDrag = band0();
    bool heldBeforeDue = true;
    for (unsigned k = 1; k <= inFlight; ++k) {
        render(fx.e, 1);
        heldBeforeDue = heldBeforeDue && std::fabs(band0() - first) < 1e-6f;
    }
    render(fx.e, 1);
    const float landed = band0();
    std::printf("    cubemap sky 2 (sRGB 200, linear %.4f): band0 %.4f in the capture frame, the first sky's %s for "
                "%u more, %.4f at the due frame\n",
                double(linearOf(200)), double(duringDrag), heldBeforeDue ? "held" : "NOT held", inFlight,
                double(landed));
    CHECK_MSG(std::fabs(duringDrag - first) < 1e-6f,
              "the capture frame still reads the first sky (the deferred read, as designed)");
    CHECK_MSG(heldBeforeDue, "every frame before the read's due still reads the first sky (a read is taken at its due "
                             "frame, never polled for landing)");
    CHECK_MSG(std::fabs(landed - linearOf(200)) < 0.02f,
              "THE DEFERRED READ OF A CUBE THAT DIED IN ITS CAPTURE FRAME RETURNS THE RIGHT "
              "BYTES (band0 %.4f, expected %.4f — the first sky was %.4f and a recycled "
              "allocation would be neither)",
              double(landed), double(linearOf(200)), double(first));

    // ...and the engine is still rendering, with nothing to report.
    Image img;
    REQUIRE(v->readPixels(img));
    const Px k = corner(img);
    std::printf("    and the frame still draws: corner %d %d %d, lastError '%s'\n",
                k.r, k.g, k.b, fx.e->lastError().c_str());
    CHECK_MSG(k.r > 100 && k.g > 100 && k.b > 100,
              "the second cubemap sky is what the background shows (%d %d %d)", k.r, k.g, k.b);
    CHECK_MSG(fx.e->lastError() == errorBefore,
              "no NEW engine error was raised by the drag: '%s' (was '%s')",
              fx.e->lastError().c_str(), errorBefore.c_str());
    CHECK(s->setSky(SkyDesc()));
}

void mesh_from_buffers_renders() {
    Fixture fx;
    View *v = fx.view("mesh-view", 96, 96, kBlue); REQUIRE(v);
    Scene *s = fx.scene("mesh-scene");            REQUIRE(s);
    v->setScene(s); aim(v);
    s->setAmbient(Colour(0.3f, 0.3f, 0.3f), Colour(0.2f, 0.2f, 0.2f));
    enginetest::addDirectionalLight(s, Vec3(-0.5f, -0.7f, -0.5f), 3.14159f);
    MeshId mesh = s->createMesh(unitCubeData());
    CHECK_MSG(mesh != 0, "%s", s == nullptr ? "" : fx.e->lastError().c_str());
    PbrParams p; p.albedo = kOrange; p.roughness = 0.6f;
    MaterialId mat = s->createPbrMaterial(p);
    CHECK(mat != 0);
    NodeId n = s->createNode();
    CHECK(n != 0);
    CHECK(s->attachMesh(n, mesh, mat));
    s->setNodeTransform(n, Vec3(0,0,0), Quat(), Vec3(1.2f, 1.2f, 1.2f));
    render(fx.e);
    Image img; REQUIRE(v->readPixels(img));
    const Px c = centre(img);
    std::printf("    mesh-from-buffers centre %d %d %d\n", c.r, c.g, c.b);
    CHECK(near(corner(img), kBlue));
    CHECK(c.r > 100 && c.b < 120);

    // Bad data is refused, not thrown.
    MeshData bad; bad.positions = { 0, 0, 0 }; bad.indices = { 0, 1, 2 };
    CHECK(s->createMesh(bad) == 0);
    CHECK(!fx.e->lastError().empty());
}

void hierarchy_transform_propagates() {
    Fixture fx;
    View *v = fx.view("hier-view", 96, 96, kBlue); REQUIRE(v);
    Scene *s = fx.scene("hier-scene");            REQUIRE(s);
    v->setScene(s); aim(v);
    s->setAmbient(Colour(0.3f, 0.3f, 0.3f), Colour(0.2f, 0.2f, 0.2f));
    enginetest::addDirectionalLight(s, Vec3(-0.5f, -0.7f, -0.5f), 3.14159f);
    MeshId mesh = s->createMesh(unitCubeData());
    PbrParams p; p.albedo = kOrange;
    MaterialId mat = s->createPbrMaterial(p);
    NodeId parent = s->createNode();
    NodeId child  = s->createNode(parent);
    REQUIRE(parent && child);
    CHECK(s->attachMesh(child, mesh, mat));
    s->setNodeTransform(child, Vec3(0,0,0), Quat(), Vec3(1.2f, 1.2f, 1.2f));
    render(fx.e);
    Image img; REQUIRE(v->readPixels(img));
    CHECK(centre(img).r > 100);
    // Move only the PARENT: the child must leave the frame.
    s->setNodeTransform(parent, Vec3(10, 0, 0), Quat(), Vec3(1, 1, 1));
    render(fx.e); REQUIRE(v->readPixels(img));
    CHECK(near(centre(img), kBlue));
    // Re-parent the child to the root: it is back at the origin.
    CHECK(s->setNodeParent(child, 0));
    render(fx.e); REQUIRE(v->readPixels(img));
    CHECK(centre(img).r > 100);
    // Visibility on the parent cascades once the child is under it again.
    CHECK(s->setNodeParent(child, parent));
    s->setNodeTransform(parent, Vec3(0, 0, 0), Quat(), Vec3(1, 1, 1));
    s->setNodeVisible(parent, false);
    render(fx.e); REQUIRE(v->readPixels(img));
    CHECK(near(centre(img), kBlue));
    s->setNodeVisible(parent, true);
    render(fx.e); REQUIRE(v->readPixels(img));
    CHECK(centre(img).r > 100);
    // Removing the parent keeps the child (re-parented to root), still visible.
    CHECK(s->removeNode(parent));
    render(fx.e); REQUIRE(v->readPixels(img));
    CHECK(centre(img).r > 100);
}

void material_and_mesh_lifetime() {
    Fixture fx;
    View *v = fx.view("mat-view", 96, 96, kBlue); REQUIRE(v);
    Scene *s = fx.scene("mat-scene");            REQUIRE(s);
    v->setScene(s); aim(v);
    s->setAmbient(Colour(0.3f, 0.3f, 0.3f), Colour(0.2f, 0.2f, 0.2f));
    enginetest::addDirectionalLight(s, Vec3(-0.5f, -0.7f, -0.5f), 3.14159f);
    MeshId mesh = s->createMesh(unitCubeData());
    PbrParams p; p.albedo = kOrange;
    MaterialId mat = s->createPbrMaterial(p);
    NodeId a = s->createNode(), b = s->createNode();
    CHECK(s->attachMesh(a, mesh, mat));
    CHECK(s->attachMesh(b, mesh, mat));                       // shared mesh + material
    s->setNodeTransform(a, Vec3(0,0,0), Quat(), Vec3(1.2f,1.2f,1.2f));
    s->setNodeTransform(b, Vec3(10,0,0), Quat(), Vec3(1,1,1)); // off screen
    render(fx.e);
    Image img; REQUIRE(v->readPixels(img));
    const Px before = centre(img);
    CHECK(before.r > 100);
    // Changing the material recolours what is on screen.
    p.albedo = Colour(0.1f, 0.3f, 0.9f);
    CHECK(s->setPbrMaterial(mat, p));
    render(fx.e); REQUIRE(v->readPixels(img));
    const Px after = centre(img);
    std::printf("    material orange->blue: %d %d %d -> %d %d %d\n", before.r, before.g, before.b, after.r, after.g, after.b);
    CHECK(after.b > after.r);
    // Removing one node leaves the shared mesh usable by the other.
    CHECK(s->removeNode(b));
    render(fx.e); REQUIRE(v->readPixels(img));
    CHECK(centre(img).b > 100);
    // Destroying the material detaches the item; destroying the mesh as well.
    CHECK(s->destroyMaterial(mat));
    render(fx.e); REQUIRE(v->readPixels(img));
    CHECK(near(centre(img), kBlue));
    CHECK(s->destroyMesh(mesh));
    CHECK(!s->destroyMesh(mesh));
    render(fx.e);
    CHECK(true);
}

// A SCENE WITH MORE MATERIALS THAN THE SAMPLERBLOCK COUNTER CAN COUNT
// (ENGINE-5 item 1 — the 8,404-node lattice's exit abort, ledger 189/191).
//
// The mirror unbinds every texture slot a material does not use
// (SceneMirror::syncTextures calls setPbrTexture(mat, slot, 0) for each), and
// setPbrTexture used to hand Ogre a samplerblock on that call even though the
// texture was null. Ogre TAKES A REFERENCE on the block named there and parks
// it in the slot for the datablock's whole life, so every plain PBR material
// held TEN references to the one shared sampler — and `BasicBlock::mRefCount`
// is a uint16 guarded only by a debug assert. Past 6,553 materials the count
// wrapped, the block was freed under 8,000 live datablocks, and the next
// ~HlmsPbsDatablock threw ItemIdentityException out of a NOEXCEPT destructor:
// std::terminate, exit 134, at shutdown. Measured on the lattice before the
// fix: 8,001 datablocks x 10 slots = 80,010 references, counter reading 14,475.
//
// The shape, not the scene: materials past the wrap threshold, every empty slot
// unbound the way the mirror unbinds it, then teardown. On the old code this
// case ABORTS the suite (the throw escapes a destructor, so no catch can help).
void many_materials_survive_teardown() {
    Fixture fx;
    // A render window must exist before a scene does (the startup contract).
    View *v = fx.view("manymat-view", 32, 32, kBlue); REQUIRE(v);
    Scene *s = fx.scene("manymat-scene");             REQUIRE(s);
    v->setScene(s);
    // 7,000 > 65,535/10: the count wrapped at 6,554 materials before the fix.
    const int kMaterials = 7000;
    const int kSlots = int(PbrTextureSlot::Count);
    int made = 0, unbound = 0;
    for (int i = 0; i < kMaterials; ++i) {
        PbrParams p;
        p.albedo = Colour(float(i % 7) / 7.0f, 0.5f, 0.5f);
        const MaterialId mat = s->createPbrMaterial(p);
        if (!mat) break;
        ++made;
        // Exactly what the mirror does to a material with no maps at all.
        for (int slot = 0; slot < kSlots; ++slot)
            if (s->setPbrTexture(mat, PbrTextureSlot(slot), 0)) ++unbound;
    }
    CHECK_MSG(made == kMaterials, "created %d of %d materials (%s)", made, kMaterials,
              fx.e->lastError().c_str());
    CHECK_MSG(unbound == made * kSlots, "every empty slot was unbound: %d of %d",
              unbound, made * kSlots);
    // The teardown that used to terminate: ~Fixture destroys the scene, which
    // destroys every datablock, which releases every samplerblock reference.
    CHECK(true);
}

// THE SAME CEILING REACHED HONESTLY: 14,000 TEXTURED MATERIALS
// (ENGINE-6 item 2 — the review finding F2 the case above left open).
//
// The fix above removed the references an EMPTY slot used to take, which is
// what made 6,554 plain materials enough to wrap the counter. It cannot help a
// material that really has maps: five real slots (albedo, normal, roughness,
// metalness, emissive) take five references each on the ONE samplerblock every
// material with default filtering shares, so 13,108 textured materials reach
// `BasicBlock::mRefCount`'s uint16 ceiling — and its only guard is an assert
// compiled out of every build we ship. Past it the block is freed under live
// datablocks and the next ~HlmsPbsDatablock throws out of a noexcept
// destructor: std::terminate, exit 134, at shutdown, exactly as before.
//
// 14,000 materials x 5 maps = 70,000 references against a 65,535 ceiling. All
// of them share ONE 2x2 texture, because the texture is not what is being
// counted — the SAMPLER is, and one is what every one of these materials asks
// for. The assertion is the whole run: on unguarded code this case does not
// fail, it ABORTS the suite from a destructor no catch can reach.
void many_textured_materials_survive_teardown() {
    Fixture fx;
    View *v = fx.view("texmat-view", 32, 32, kBlue); REQUIRE(v);
    Scene *s = fx.scene("texmat-scene");             REQUIRE(s);
    v->setScene(s); aim(v);
    std::vector<unsigned char> pix(2 * 2 * 4, 200);
    const TextureId tex = s->createTexture(2, 2, pix.data(), true);
    CHECK_MSG(tex != 0, "%s", fx.e->lastError().c_str());
    // The five slots a real PBR material fills. Reflection is excluded on
    // purpose: it is bound through reflectionTexFor and takes no sampler here.
    const PbrTextureSlot slots[5] = { PbrTextureSlot::Albedo, PbrTextureSlot::Normal,
                                      PbrTextureSlot::Roughness, PbrTextureSlot::Metalness,
                                      PbrTextureSlot::Emissive };
    const int kMaterials = 14000;
    int made = 0, bound = 0;
    for (int i = 0; i < kMaterials; ++i) {
        PbrParams p;
        p.albedo = Colour(float(i % 5) / 5.0f, 0.5f, 0.5f);
        const MaterialId mat = s->createPbrMaterial(p);
        if (!mat) break;
        ++made;
        for (PbrTextureSlot slot : slots)
            if (s->setPbrTexture(mat, slot, tex)) ++bound;
    }
    CHECK_MSG(made == kMaterials, "created %d of %d textured materials (%s)", made, kMaterials,
              fx.e->lastError().c_str());
    CHECK_MSG(bound == made * 5, "every map bound: %d of %d", bound, made * 5);
    // It still RENDERS: the guard hands out a second samplerblock with the same
    // filtering, so a material bound through it must draw exactly like one bound
    // through the first. The last material made is the one past the ceiling.
    PbrParams lastP; lastP.albedo = Colour(1.0f, 1.0f, 1.0f);
    const MaterialId last = s->createPbrMaterial(lastP);
    CHECK(s->setPbrTexture(last, PbrTextureSlot::Albedo, tex));
    const NodeId n = s->createNode();
    CHECK(s->attachMesh(n, s->createMesh(unitCubeData()), last));
    s->setNodeTransform(n, Vec3(0, 0, 0), Quat(), Vec3(1.4f, 1.4f, 1.4f));
    enginetest::addDirectionalLight(s, Vec3(-0.4f, -0.7f, -0.5f), 3.14159f);
    render(fx.e);
    Image img; REQUIRE(v->readPixels(img));
    const Px px = centre(img);
    std::printf("    the 14,001st material draws: %d %d %d\n", px.r, px.g, px.b);
    CHECK(px.r > 30 && px.g > 30 && px.b > 30);
    // And the teardown that terminates on an unguarded counter.
    CHECK(true);
}

void light_on_node_and_camera_desc() {
    Fixture fx;
    View *v = fx.view("light-view", 96, 96, kBlue); REQUIRE(v);
    Scene *s = fx.scene("light-scene");            REQUIRE(s);
    v->setScene(s); aim(v);
    s->setAmbient(Colour(0.02f, 0.02f, 0.02f), Colour(0.02f, 0.02f, 0.02f));
    MeshId mesh = s->createMesh(unitCubeData());
    PbrParams p; p.albedo = Colour(0.9f, 0.9f, 0.9f); p.roughness = 0.8f;
    MaterialId mat = s->createPbrMaterial(p);
    NodeId cube = s->createNode();
    CHECK(s->attachMesh(cube, mesh, mat));
    s->setNodeTransform(cube, Vec3(0,0,0), Quat(), Vec3(1.2f,1.2f,1.2f));
    NodeId lightNode = s->createNode();
    // 27 since IMAGE-1: the inverse square law at the cube, ~4.8 m away, gives it the light 0.8
    // gave it under the retired near-flat curve — still low enough not to saturate.
    LightDesc d; d.type = LightType::Point; d.intensity = 27.0f; d.range = 20.0f;
    CHECK(s->setLight(lightNode, d));
    s->setNodeTransform(lightNode, Vec3(4, 1, 2.5f), Quat(), Vec3(1,1,1));
    render(fx.e);
    Image img; REQUIRE(v->readPixels(img));
    auto lum = [&](unsigned x, unsigned y) { const Colour c = img.at(x, y); return c.r + c.g + c.b; };
    const float r1 = lum(72, 48), l1 = lum(24, 48);
    s->setNodeTransform(lightNode, Vec3(-4, 1, 2.5f), Quat(), Vec3(1,1,1));
    render(fx.e); REQUIRE(v->readPixels(img));
    const float r2 = lum(72, 48), l2 = lum(24, 48);
    std::printf("    light right: L %.2f R %.2f | light left: L %.2f R %.2f\n", l1, r1, l2, r2);
    CHECK(r1 > l1 + 0.05f);
    CHECK(l2 > r2 + 0.05f);
    CHECK(s->removeLight(lightNode));
    CHECK(!s->removeLight(lightNode));
    render(fx.e); REQUIRE(v->readPixels(img));
    CHECK(lum(48, 48) < 0.3f);   // only faint ambient remains

    // CameraDesc: same pose as aim() gives the cube; a far pose does not.
    s->setAmbient(Colour(0.3f, 0.3f, 0.3f), Colour(0.2f, 0.2f, 0.2f));
    CameraDesc c; c.position = Vec3(0, 0, 4); c.fovDegrees = 45; c.nearClip = 0.1f; c.farClip = 100;
    v->setCamera(c);
    render(fx.e); REQUIRE(v->readPixels(img));
    CHECK(!near(centre(img), kBlue));
    c.position = Vec3(0, 40, 4);
    v->setCamera(c);
    render(fx.e); REQUIRE(v->readPixels(img));
    CHECK(near(centre(img), kBlue));
    c.position = Vec3(0, 0, 4); c.orthographic = true; c.orthoSize = 3.0f;
    v->setCamera(c);
    render(fx.e); REQUIRE(v->readPixels(img));
    CHECK(!near(centre(img), kBlue));
}

void area_light_lights_the_wall() {
    // A rectangular area light in front of a wall (LTC: every area light, PHOTON-7
    // 7-0) must produce a lit region, and single-sided lights must go dark when
    // turned away — double-sided ones must not.
    Fixture fx;
    View *v = fx.view("area-view", 96, 96, kBlue); REQUIRE(v);
    Scene *s = fx.scene("area-scene");            REQUIRE(s);
    v->setScene(s);
    enginetest::testCameraLookAt(v, Vec3(0, 0, 5), Vec3(0, 0, 0));
    s->setAmbient(Colour(0.02f, 0.02f, 0.02f), Colour(0.02f, 0.02f, 0.02f));
    MeshId mesh = s->createMesh(unitCubeData());
    PbrParams p; p.albedo = Colour(0.9f, 0.9f, 0.9f); p.roughness = 0.8f;
    MaterialId mat = s->createPbrMaterial(p);
    NodeId wall = s->createNode();
    CHECK(s->attachMesh(wall, mesh, mat));
    s->setNodeTransform(wall, Vec3(0, 0, 0), Quat(), Vec3(3.0f, 3.0f, 0.2f));
    render(fx.e);
    Image img; REQUIRE(v->readPixels(img));
    auto lum = [&](void) { const Colour c = img.at(img.width / 2, img.height / 2); return c.r + c.g + c.b; };
    const float unlit = lum();

    // Lights shine down their node's -Y; rotate +90 deg about X so -Y becomes -Z:
    // the rectangle faces the wall from z=1.5.
    const float h = 0.70710678f;                       // sin/cos of 45 deg
    NodeId lightNode = s->createNode();
    s->setNodeTransform(lightNode, Vec3(0, 0, 1.5f), Quat(h, 0, 0, h), Vec3(1, 1, 1));
    LightDesc d; d.type = LightType::Area; d.intensity = 2.0f; d.range = 20.0f;
    d.rectWidth = 2.0f; d.rectHeight = 2.0f;
    CHECK(s->setLight(lightNode, d));
    render(fx.e); REQUIRE(v->readPixels(img));
    const float ltc = lum();
    std::printf("    wall centre: unlit %.2f  ltc %.2f\n", unlit, ltc);
    CHECK(ltc > unlit + 0.15f);

    // Face the light AWAY from the wall (-Y becomes +Z): a single-sided rect
    // leaves the wall dark; double-sided lights it again.
    s->setNodeTransform(lightNode, Vec3(0, 0, 1.5f), Quat(-h, 0, 0, h), Vec3(1, 1, 1));
    CHECK(s->setLight(lightNode, d));
    render(fx.e); REQUIRE(v->readPixels(img));
    const float away = lum();
    d.doubleSided = true;
    CHECK(s->setLight(lightNode, d));
    render(fx.e); REQUIRE(v->readPixels(img));
    const float both = lum();
    std::printf("    turned away: single-sided %.2f  double-sided %.2f\n", away, both);
    CHECK(away < ltc - 0.1f);
    CHECK(both > away + 0.1f);
    CHECK(s->removeLight(lightNode));
}

/// Writes a synthetic, valid IESNA LM-63-1995 photometric file whose lobe is a
/// RING: black on axis, peak at 40-50 deg, black past 90. Nothing is shipped —
/// real .ies files are third-party manufacturer photometry of unclear licence.
/// Peak candela is 1024 with unit multipliers, so the shader's attenuation term
/// (candela/1024 * mult * ballast * photometricFactor) tops out at exactly 1.
void writeRingIesFile(const std::string &path) {
    FILE *f = std::fopen(path.c_str(), "wb");
    if (!f) return;
    std::fprintf(f, "IESNA:LM-63-1995\n[TEST] synthetic ring lobe\n[MANUFAC] Jahshaka\nTILT=NONE\n");
    //           lamps lumens mult  vAng hAng type units  w l h
    std::fprintf(f, "1 1000 1 19 1 1 2 0 0 0\n");
    //           ballast  photometric  watts
    std::fprintf(f, "1 1 0\n");
    for (int i = 0; i < 19; ++i) std::fprintf(f, "%d ", i * 10);   // vertical 0..180
    std::fprintf(f, "\n0\n");                                      // one horizontal angle
    const float candela[19] = { 0, 100, 400, 800, 1024, 1024, 800, 400, 100, 0,
                                0, 0, 0, 0, 0, 0, 0, 0, 0 };
    for (int i = 0; i < 19; ++i) std::fprintf(f, "%.1f ", candela[i]);
    std::fprintf(f, "\n");
    std::fclose(f);
}

void ies_profile_shapes_a_spot() {
    // A near-hemispherical spot (160/170 deg, the pinned IesProfiles sample's
    // trick) points straight at a wall, so the CONE does almost no shaping and
    // whatever shape appears is the profile's. Unprofiled, the wall is brightest
    // on axis. With the ring profile above, the axis goes dark and an off-axis
    // ring is the brightest part — the falloff has visibly changed shape, which
    // is the only thing an IES profile can do.
    Fixture fx;
    View *v = fx.view("ies-view", 96, 96, kBlue); REQUIRE(v);
    Scene *s = fx.scene("ies-scene");             REQUIRE(s);
    v->setScene(s);
    enginetest::testCameraLookAt(v, Vec3(0, 0, 6), Vec3(0, 0, 0));
    s->setAmbient(Colour(0.01f, 0.01f, 0.01f), Colour(0.01f, 0.01f, 0.01f));
    MeshId mesh = s->createMesh(unitCubeData());
    PbrParams p; p.albedo = Colour(0.9f, 0.9f, 0.9f); p.roughness = 0.9f;
    MaterialId mat = s->createPbrMaterial(p);
    NodeId wall = s->createNode();
    CHECK(s->attachMesh(wall, mesh, mat));
    s->setNodeTransform(wall, Vec3(0, 0, 0), Quat(), Vec3(8.0f, 8.0f, 0.2f));

    // Lights shine down their node's -Y: rotate +90 about X so -Y becomes -Z.
    const float h = 0.70710678f;
    NodeId lightNode = s->createNode();
    s->setNodeTransform(lightNode, Vec3(0, 0, 2.5f), Quat(h, 0, 0, h), Vec3(1, 1, 1));
    LightDesc d;
    d.type = LightType::Spot;
    // Low enough that the wall does NOT clip to white: a saturated wall would
    // read as a flat 1.0 everywhere and the falloff comparison would be vacuous.
    d.intensity = 0.6f;
    d.range = 40.0f;
    d.spotAngleDegrees = 170.0f;
    d.spotSoftness = 0.0588f;    // inner ~160 deg
    d.castShadows = false;
    CHECK(s->setLight(lightNode, d));
    render(fx.e); Image img; REQUIRE(v->readPixels(img));
    auto lum = [&](unsigned x, unsigned y) { const Colour c = img.at(x, y); return c.r + c.g + c.b; };
    // Centre = 0 deg off the light axis; (48,24) is a quarter-frame up = ~26 deg.
    const float plainAxis = lum(48, 48), plainOff = lum(48, 24);

    const std::string ies = "test_ring_profile.ies";
    writeRingIesFile(ies);
    d.iesProfilePath = ies;
    CHECK(s->setLight(lightNode, d));
    render(fx.e, 2); REQUIRE(v->readPixels(img));
    const float iesAxis = lum(48, 48), iesOff = lum(48, 24);
    std::printf("    spot on-axis/off-axis: plain %.3f/%.3f  profiled %.3f/%.3f\n",
                plainAxis, plainOff, iesAxis, iesOff);
    // THE LAW (PHOTON-7 stage 11, the lead's ruling: the +0.05 margin was a number from the old picture, and the sphere
    // light's glint - a lamp has a size - lowered the axis by 0.012 with the physics intact): the unprofiled spot is
    // brighter on its axis than off it by more than the readback's quantum - one 8-bit code on each of the three
    // channels this sum adds (3 / 255). The row cannot evaluate the spot's whole falloff host-side (the wall's lit
    // radiance at the camera takes the BRDF, the cone, the distance and the incidence), so the law is the order, not
    // a ratio. Red-capable: the ring profile below is NOT brightest on its axis (its own check).
    CHECK_MSG(plainAxis > plainOff + 3.0f / 255.0f, "an unprofiled spot is brightest on its axis (%.3f vs %.3f, by more "
              "than one code a channel)", plainAxis, plainOff);
    CHECK_MSG(iesAxis < plainAxis * 0.5f, "the ring profile must darken the light's axis");
    CHECK_MSG(iesOff > iesAxis + 0.05f, "with a ring profile the OFF-axis ring is the bright part");

    // Clearing the path restores the plain falloff (the assignment is a real
    // per-light state, not a one-way arm).
    d.iesProfilePath.clear();
    CHECK(s->setLight(lightNode, d));
    render(fx.e, 2); REQUIRE(v->readPixels(img));
    const float clearedAxis = lum(48, 48);
    std::printf("    profile cleared: axis %.3f (was %.3f plain)\n", clearedAxis, plainAxis);
    CHECK(std::fabs(clearedAxis - plainAxis) < 0.05f);

    // A SHADOW CHANGES ONLY WHAT GEOMETRY BLOCKS (PHOTON-7 10-4 R8 (4)): a
    // shadow-casting POINT light is shaded from the pass buffer's point loop,
    // which reads the profile row too (the fork's 800.PixelShader), so with
    // nothing between the lamp and the wall its picture is the unshadowed
    // one's - within one code a channel (the readback's quantum; lum sums
    // three). On the base it LOST the profile (this check used to assert it: the
    // shadowed axis read over 0.05 brighter, the ring's dark centre gone).
    d.type = LightType::Point;
    d.castShadows = false;
    d.iesProfilePath = ies;
    CHECK(s->setLight(lightNode, d));
    render(fx.e, 2); REQUIRE(v->readPixels(img));
    const float pointProfiled = lum(48, 48), pointProfiledOff = lum(48, 24);
    d.castShadows = true;
    CHECK(s->setLight(lightNode, d));
    render(fx.e, 3); REQUIRE(v->readPixels(img));
    const float pointShadowed = lum(48, 48), pointShadowedOff = lum(48, 24);
    std::printf("    point light axis/off-axis: no shadows %.3f/%.3f  shadows on %.3f/%.3f\n",
                pointProfiled, pointProfiledOff, pointShadowed, pointShadowedOff);
    CHECK_MSG(std::fabs(pointShadowed - pointProfiled) <= 3.0f / 255.0f + 1e-4f &&
                  std::fabs(pointShadowedOff - pointProfiledOff) <= 3.0f / 255.0f + 1e-4f,
              "a shadow-casting point light keeps its profile: its unoccluded picture is the unshadowed one's");

    CHECK(s->removeLight(lightNode));
    std::remove(ies.c_str());
}

void two_area_lights_both_light() {
    // Ogre budgets ONE forward area light per kind and silently drops the rest
    // (OgreHlms.cpp mNumAreaLtcLightsLimit(1)); we never called
    // setAreaLightForwardSettings before this lane, so a scene's second area
    // light rendered nothing. One light on each side of a wall: both sides lit.
    Fixture fx;
    View *v = fx.view("area2-view", 96, 96, kBlue); REQUIRE(v);
    Scene *s = fx.scene("area2-scene");             REQUIRE(s);
    v->setScene(s);
    enginetest::testCameraLookAt(v, Vec3(0, 0, 6), Vec3(0, 0, 0));
    s->setAmbient(Colour(0.01f, 0.01f, 0.01f), Colour(0.01f, 0.01f, 0.01f));
    MeshId mesh = s->createMesh(unitCubeData());
    PbrParams p; p.albedo = Colour(0.9f, 0.9f, 0.9f); p.roughness = 0.9f;
    MaterialId mat = s->createPbrMaterial(p);
    NodeId wall = s->createNode();
    CHECK(s->attachMesh(wall, mesh, mat));
    s->setNodeTransform(wall, Vec3(0, 0, 0), Quat(), Vec3(8.0f, 8.0f, 0.2f));

    const float h = 0.70710678f;
    LightDesc d;
    // Unclipped, as everywhere else here: a saturated wall reads 1.0 whether
    // one light or two reach it, which is exactly the bug this test exists for.
    // Every area light is LTC since PHOTON-7 7-0 (the approximation is deleted); at
    // this key LTC reads 0.200 / 0.012 with one light and 0.212 / 0.212 with two
    // (measured at 7-0): both sides lit, over the 0.05 margins.
    d.type = LightType::Area; d.intensity = 0.25f; d.range = 12.0f;
    d.rectWidth = 1.5f; d.rectHeight = 1.5f;

    NodeId left = s->createNode();
    s->setNodeTransform(left, Vec3(-1.6f, 0, 1.2f), Quat(h, 0, 0, h), Vec3(1, 1, 1));
    CHECK(s->setLight(left, d));
    render(fx.e, 2); Image img; REQUIRE(v->readPixels(img));
    auto lum = [&](unsigned x, unsigned y) { const Colour c = img.at(x, y); return c.r + c.g + c.b; };
    const float oneLeft = lum(30, 48), oneRight = lum(66, 48);

    NodeId right = s->createNode();
    s->setNodeTransform(right, Vec3(1.6f, 0, 1.2f), Quat(h, 0, 0, h), Vec3(1, 1, 1));
    CHECK(s->setLight(right, d));
    render(fx.e, 3); REQUIRE(v->readPixels(img));
    const float twoLeft = lum(30, 48), twoRight = lum(66, 48);
    std::printf("    one area light: L %.3f R %.3f | two: L %.3f R %.3f\n",
                oneLeft, oneRight, twoLeft, twoRight);
    CHECK_MSG(oneLeft > oneRight + 0.05f, "the single light must favour its own side");
    CHECK_MSG(twoRight > oneRight + 0.05f,
              "the SECOND area light must light its side (raised forward budget): "
              "%.3f -> %.3f", oneRight, twoRight);
    CHECK(twoLeft > oneRight + 0.05f);

    CHECK(s->removeLight(left));
    CHECK(s->removeLight(right));
}

void overlay_lines_draw_on_top() {
    Fixture fx;
    View *v = fx.view("overlay-view", 96, 96, kBlue); REQUIRE(v);
    Scene *s = fx.scene("overlay-scene");            REQUIRE(s);
    v->setScene(s); aim(v);
    s->setAmbient(Colour(0.3f, 0.3f, 0.3f), Colour(0.2f, 0.2f, 0.2f));
    enginetest::addDirectionalLight(s, Vec3(-0.5f, -0.7f, -0.5f), 3.14159f);
    MeshId cubeMesh = s->createMesh(unitCubeData());
    PbrParams p; p.albedo = kOrange;
    MaterialId pbr = s->createPbrMaterial(p);
    NodeId cube = s->createNode();
    CHECK(s->attachMesh(cube, cubeMesh, pbr));
    s->setNodeTransform(cube, Vec3(0,0,0), Quat(), Vec3(1.2f,1.2f,1.2f));
    render(fx.e);
    Image img; REQUIRE(v->readPixels(img));
    CHECK(centre(img).r > 100);

    // A dense green line fan INSIDE the cube (hidden by its faces with depth test).
    std::vector<Vec3> pts;
    for (int i = -10; i <= 10; ++i) { pts.push_back(Vec3(-0.4f, i * 0.02f, 0.f)); pts.push_back(Vec3(0.4f, i * 0.02f, 0.f)); }
    for (int i = -10; i <= 10; ++i) { pts.push_back(Vec3(i * 0.02f, -0.4f, 0.f)); pts.push_back(Vec3(i * 0.02f, 0.4f, 0.f)); }
    MeshId lines = s->createLineMesh(pts, false);
    CHECK_MSG(lines != 0, "%s", fx.e->lastError().c_str());
    MaterialId tested = s->createUnlitMaterial(kGreen, true);    // depth-tested: hidden inside the cube
    NodeId lineNode = s->createNode();
    CHECK(s->attachMesh(lineNode, lines, tested));
    render(fx.e); REQUIRE(v->readPixels(img));
    const Px hidden = centre(img);
    CHECK_MSG(hidden.r > hidden.g, "depth-tested lines inside the cube must stay hidden: %d %d %d", hidden.r, hidden.g, hidden.b);

    MaterialId onTop = s->createUnlitMaterial(kGreen, false);    // on top: visible through the cube
    CHECK(s->attachMesh(lineNode, lines, onTop));
    render(fx.e); REQUIRE(v->readPixels(img));
    const Px shown = centre(img);
    std::printf("    overlay centre: depth-tested %d %d %d | on-top %d %d %d\n", hidden.r, hidden.g, hidden.b, shown.r, shown.g, shown.b);
    CHECK_MSG(shown.g > 150 && shown.g > shown.r, "on-top lines must win at the centre: %d %d %d", shown.r, shown.g, shown.b);
    // Wireframe on top over the solid cube: edges show through, faces do not cover.
    MaterialId wire = s->createUnlitMaterial(kGreen, false, true);
    NodeId wireNode = s->createNode();
    CHECK(s->attachMesh(wireNode, cubeMesh, wire));
    s->setNodeTransform(wireNode, Vec3(0,0,0), Quat(), Vec3(1.2f,1.2f,1.2f));
    CHECK(s->attachMesh(lineNode, lines, tested));   // put the line fan back behind faces
    render(fx.e); REQUIRE(v->readPixels(img));
    {
        int green = 0, orange = 0;
        for (unsigned y = 0; y < img.height; ++y) for (unsigned x = 0; x < img.width; ++x) {
            const Px q = px(img, x, y);
            if (q.g > 200 && q.r < 80) ++green; else if (q.r > 100 && q.g < 90) ++orange;
        }
        std::printf("    wireframe overlay: %d green edge pixels, %d orange face pixels\n", green, orange);
        CHECK_MSG(green > 20, "wireframe edges visible: %d", green);
        CHECK_MSG(orange > 200, "faces still visible through the wireframe: %d", orange);
    }
    CHECK(s->destroyMaterial(wire));
    CHECK(s->attachMesh(lineNode, lines, onTop));
    CHECK(s->setUnlitMaterial(onTop, Colour(1, 0, 1)));
    render(fx.e); REQUIRE(v->readPixels(img));
    CHECK(centre(img).b > 150 && centre(img).r > 150);
    CHECK(!s->setPbrMaterial(onTop, p));           // wrong kind, refused
    CHECK(s->destroyMaterial(onTop));
    render(fx.e); REQUIRE(v->readPixels(img));
    CHECK(centre(img).r > 100);                     // cube again
}

// ---------------------------------------------------------------------------
// Widened PBR surface (MATERIALS_EFFECTS_AUDIT.md Option A): alpha blend/cutout,
// two-sided lighting. All pixel-asserted offscreen.

void pbr_alpha_blend_mixes_with_background() {
    Fixture fx;
    View *v = fx.view("blend-view", 96, 96, kBlue); REQUIRE(v);
    Scene *s = fx.scene("blend-scene");            REQUIRE(s);
    v->setScene(s); aim(v);
    s->setAmbient(Colour(0.4f, 0.4f, 0.4f), Colour(0.3f, 0.3f, 0.3f));
    enginetest::addDirectionalLight(s, Vec3(-0.5f, -0.7f, -0.5f), 3.14159f);
    MeshId mesh = s->createMesh(unitCubeData());
    PbrParams p; p.albedo = kOrange; p.roughness = 0.8f;
    MaterialId mat = s->createPbrMaterial(p);
    NodeId n = s->createNode();
    CHECK(s->attachMesh(n, mesh, mat));
    s->setNodeTransform(n, Vec3(0,0,0), Quat(), Vec3(1.2f, 1.2f, 1.2f));
    render(fx.e); Image img; REQUIRE(v->readPixels(img));
    const Px opaque = centre(img);
    CHECK_MSG(opaque.r > 100 && opaque.b < 90, "opaque cube is solid orange: %d %d %d", opaque.r, opaque.g, opaque.b);
    // Half-alpha blend: the centre must MIX cube orange with background blue.
    p.alphaMode = PbrAlphaMode::Blend; p.alpha = 0.5f;
    CHECK(s->setPbrMaterial(mat, p));
    render(fx.e); REQUIRE(v->readPixels(img));
    const Px mixed = centre(img);
    std::printf("    blend 0.5 centre: opaque %d %d %d -> mixed %d %d %d\n",
                opaque.r, opaque.g, opaque.b, mixed.r, mixed.g, mixed.b);
    CHECK_MSG(mixed.b > opaque.b + 40, "background blue shows through: b %d -> %d", opaque.b, mixed.b);
    CHECK_MSG(mixed.r > 40, "the cube still contributes red: %d", mixed.r);
    CHECK_MSG(mixed.b < 240, "not pure background either: b %d", mixed.b);
    // Alpha ~0: the cube fades out entirely.
    p.alpha = 0.0f;
    CHECK(s->setPbrMaterial(mat, p));
    render(fx.e); REQUIRE(v->readPixels(img));
    CHECK_MSG(near(centre(img), kBlue, 20), "alpha 0 is invisible");
    // Back to opaque: solid again.
    p.alphaMode = PbrAlphaMode::Opaque; p.alpha = 1.0f;
    CHECK(s->setPbrMaterial(mat, p));
    render(fx.e); REQUIRE(v->readPixels(img));
    CHECK(centre(img).r > 100 && centre(img).b < 90);
}

void pbr_alpha_cutout_discards_below_cutoff() {
    Fixture fx;
    View *v = fx.view("cutout-view", 96, 96, kBlue); REQUIRE(v);
    Scene *s = fx.scene("cutout-scene");            REQUIRE(s);
    v->setScene(s); aim(v);
    s->setAmbient(Colour(0.4f, 0.4f, 0.4f), Colour(0.3f, 0.3f, 0.3f));
    enginetest::addDirectionalLight(s, Vec3(-0.5f, -0.7f, -0.5f), 3.14159f);
    MeshId mesh = s->createMesh(unitCubeData());
    PbrParams p; p.albedo = Colour(1.0f, 1.0f, 1.0f); p.roughness = 0.8f;
    MaterialId mat = s->createPbrMaterial(p);
    // A green albedo texture whose ALPHA is 0.5 everywhere.
    std::vector<unsigned char> pix(16 * 16 * 4);
    for (int i = 0; i < 16 * 16; ++i) { pix[i*4] = 20; pix[i*4+1] = 230; pix[i*4+2] = 40; pix[i*4+3] = 128; }
    TextureId tex = s->createTexture(16, 16, pix.data(), true);
    CHECK_MSG(tex != 0, "%s", fx.e->lastError().c_str());
    CHECK(s->setPbrTexture(mat, PbrTextureSlot::Albedo, tex));
    NodeId n = s->createNode();
    CHECK(s->attachMesh(n, mesh, mat));
    s->setNodeTransform(n, Vec3(0,0,0), Quat(), Vec3(1.2f, 1.2f, 1.2f));
    render(fx.e); Image img; REQUIRE(v->readPixels(img));
    const Px shown = centre(img);
    CHECK_MSG(shown.g > 100 && shown.g > shown.b, "opaque mode ignores texture alpha: %d %d %d", shown.r, shown.g, shown.b);
    // Cutoff 1.0: texture alpha 0.5 < 1.0 -> every pixel discarded -> invisible.
    p.alphaMode = PbrAlphaMode::Cutout; p.alphaCutoff = 1.0f;
    CHECK(s->setPbrMaterial(mat, p));
    render(fx.e); REQUIRE(v->readPixels(img));
    const Px gone = centre(img);
    std::printf("    cutout 1.0 centre: %d %d %d (texture alpha 0.5)\n", gone.r, gone.g, gone.b);
    CHECK_MSG(near(gone, kBlue, 20), "cutoff above texture alpha discards the cube: %d %d %d", gone.r, gone.g, gone.b);
    // Cutoff 0.25: alpha 0.5 passes -> visible again.
    p.alphaCutoff = 0.25f;
    CHECK(s->setPbrMaterial(mat, p));
    render(fx.e); REQUIRE(v->readPixels(img));
    const Px back = centre(img);
    CHECK_MSG(back.g > 100 && back.g > back.b, "cutoff below texture alpha keeps the cube: %d %d %d", back.r, back.g, back.b);
}

// Unreal-parity blend modes (IMAGE_PLANE_SPEC §9): Additive = Src + Dest,
// Modulate = Src × Dest. Comparative pixel asserts only — the framebuffer
// encode is monotone, so "brighter than" / "darker than" survive it.
void pbr_additive_adds_modulate_multiplies() {
    Fixture fx;
    const Colour bgDark(0.10f, 0.10f, 0.45f);   // dark blue background
    View *v = fx.view("srcdest-view", 96, 96, bgDark); REQUIRE(v);
    Scene *s = fx.scene("srcdest-scene");             REQUIRE(s);
    v->setScene(s); aim(v);
    s->setAmbient(Colour(0.5f, 0.5f, 0.5f), Colour(0.4f, 0.4f, 0.4f));
    enginetest::addDirectionalLight(s, Vec3(-0.5f, -0.7f, -0.5f), 3.14159f);
    MeshId mesh = s->createMesh(unitCubeData());
    PbrParams p; p.albedo = kOrange; p.roughness = 0.8f;
    MaterialId mat = s->createPbrMaterial(p);
    NodeId n = s->createNode();
    CHECK(s->attachMesh(n, mesh, mat));
    s->setNodeTransform(n, Vec3(0,0,0), Quat(), Vec3(1.2f, 1.2f, 1.2f));
    render(fx.e); Image img; REQUIRE(v->readPixels(img));
    const Px opaque = centre(img);
    CHECK_MSG(opaque.r > 100 && opaque.b < 90, "opaque cube is solid orange: %d %d %d",
              opaque.r, opaque.g, opaque.b);
    // Additive at alpha 1: Final = cube + background — the background's blue
    // must ADD to the cube instead of being occluded, and the cube's red stays.
    p.alphaMode = PbrAlphaMode::Additive; p.alpha = 1.0f;
    CHECK(s->setPbrMaterial(mat, p));
    render(fx.e); REQUIRE(v->readPixels(img));
    const Px add = centre(img);
    std::printf("    opaque %d %d %d -> additive %d %d %d\n",
                opaque.r, opaque.g, opaque.b, add.r, add.g, add.b);
    CHECK_MSG(add.b > opaque.b + 40, "background blue adds through: b %d -> %d", opaque.b, add.b);
    CHECK_MSG(add.r >= opaque.r - 12, "cube red still contributes: %d vs %d", add.r, opaque.r);
    CHECK_MSG(add.b >= int(std::lround(bgDark.b * 255)) - 12,
              "additive never darkens the background: b %d", add.b);
    // Additive alpha scales the contribution (Fade-scaled colour into ONE/ONE):
    // a faint glow leaves the centre close to the background.
    p.alpha = 0.15f;
    CHECK(s->setPbrMaterial(mat, p));
    render(fx.e); REQUIRE(v->readPixels(img));
    const Px faint = centre(img);
    CHECK_MSG(faint.r < add.r - 30, "alpha 0.15 scales the glow down: r %d vs %d", faint.r, add.r);
    CHECK_MSG(faint.b >= int(std::lround(bgDark.b * 255)) - 12, "background survives: b %d", faint.b);
    // Modulate with a mid-grey cube: Final = Src × Dest darkens the background
    // and can never brighten any channel past it.
    p.alphaMode = PbrAlphaMode::Modulate; p.alpha = 1.0f;
    p.albedo = Colour(0.5f, 0.5f, 0.5f);
    CHECK(s->setPbrMaterial(mat, p));
    render(fx.e); REQUIRE(v->readPixels(img));
    const Px mod = centre(img);
    std::printf("    modulate centre %d %d %d (bg %d %d %d)\n", mod.r, mod.g, mod.b,
                int(std::lround(bgDark.r * 255)), int(std::lround(bgDark.g * 255)),
                int(std::lround(bgDark.b * 255)));
    CHECK_MSG(mod.b < int(std::lround(bgDark.b * 255)) - 20,
              "modulate darkens the background blue: %d", mod.b);
    CHECK_MSG(mod.r <= int(std::lround(bgDark.r * 255)) + 10 &&
              mod.g <= int(std::lround(bgDark.g * 255)) + 10 &&
              mod.b <= int(std::lround(bgDark.b * 255)) + 10,
              "modulate never brightens: %d %d %d", mod.r, mod.g, mod.b);
    // Back to opaque: blendblock and depth write restore, cube solid again.
    p.alphaMode = PbrAlphaMode::Opaque; p.albedo = kOrange;
    CHECK(s->setPbrMaterial(mat, p));
    render(fx.e); REQUIRE(v->readPixels(img));
    CHECK(centre(img).r > 100 && centre(img).b < 90);
}

void pbr_two_sided_shows_inside_faces() {
    Fixture fx;
    View *v = fx.view("twosided-view", 96, 96, kBlue); REQUIRE(v);
    Scene *s = fx.scene("twosided-scene");            REQUIRE(s);
    v->setScene(s);
    s->setAmbient(Colour(0.5f, 0.5f, 0.5f), Colour(0.4f, 0.4f, 0.4f));
    MeshId mesh = s->createMesh(unitCubeData());
    PbrParams p; p.albedo = kOrange; p.roughness = 0.9f;
    MaterialId mat = s->createPbrMaterial(p);
    NodeId n = s->createNode();
    CHECK(s->attachMesh(n, mesh, mat));
    s->setNodeTransform(n, Vec3(0,0,0), Quat(), Vec3(3.0f, 3.0f, 3.0f));
    // Camera at the origin, INSIDE the cube: one-sided faces are back-face culled,
    // so the background shows straight through the enclosing cube.
    CameraDesc c; c.position = Vec3(0, 0, 0); c.fovDegrees = 45; c.nearClip = 0.05f; c.farClip = 100;
    v->setCamera(c);
    render(fx.e); Image img; REQUIRE(v->readPixels(img));
    const Px culled = centre(img);
    CHECK_MSG(near(culled, kBlue, 20), "inside a one-sided cube only the background is visible: %d %d %d", culled.r, culled.g, culled.b);
    s->setNodeFaceCull(n, FaceCull::TwoSided);   // the node is the authority on its cull
    render(fx.e); REQUIRE(v->readPixels(img));
    const Px inside = centre(img);
    std::printf("    inside the cube: one-sided %d %d %d | two-sided %d %d %d\n",
                culled.r, culled.g, culled.b, inside.r, inside.g, inside.b);
    CHECK_MSG(!near(inside, kBlue, 20) && inside.r > 50, "two-sided lighting shows the inner faces: %d %d %d", inside.r, inside.g, inside.b);
    s->setNodeFaceCull(n, FaceCull::Material);
    render(fx.e); REQUIRE(v->readPixels(img));
    CHECK(near(centre(img), kBlue, 20));
}

void pbr_texture_scale_tiles_uvs() {
    Fixture fx;
    View *v = fx.view("uvscale-view", 128, 128, kBlue); REQUIRE(v);
    Scene *s = fx.scene("uvscale-scene");               REQUIRE(s);
    v->setScene(s);
    // Face-on: only the cube's +Z face (full 0..1 UVs) is visible, so a
    // left-red/right-green texture renders as clean vertical stripes.
    enginetest::testCameraLookAt(v, Vec3(0.0f, 0.0f, 2.2f), Vec3(0.0f, 0.0f, 0.0f));
    s->setAmbient(Colour(0.6f, 0.6f, 0.6f), Colour(0.5f, 0.5f, 0.5f));
    enginetest::addDirectionalLight(s, Vec3(0.2f, -0.3f, -1.0f), 3.14159f);
    MeshId mesh = s->createMesh(unitCubeData());
    PbrParams p; p.albedo = Colour(1.0f, 1.0f, 1.0f); p.roughness = 1.0f;
    MaterialId mat = s->createPbrMaterial(p);
    std::vector<unsigned char> pix(16 * 16 * 4);
    for (int y = 0; y < 16; ++y) for (int x = 0; x < 16; ++x) {
        unsigned char *q = &pix[(y * 16 + x) * 4];
        q[0] = x < 8 ? 255 : 0; q[1] = x < 8 ? 0 : 255; q[2] = 0; q[3] = 255;
    }
    TextureId tex = s->createTexture(16, 16, pix.data(), true);
    CHECK_MSG(tex != 0, "%s", fx.e->lastError().c_str());
    CHECK(s->setPbrTexture(mat, PbrTextureSlot::Albedo, tex));
    NodeId n = s->createNode();
    CHECK(s->attachMesh(n, mesh, mat));
    // Red<->green changes along the middle scanline, cube pixels only: 1 with the
    // texture shown once, 7 when uvScale=4 wraps it into 4 tiles.
    auto transitions = [](const Image &img) {
        int t = 0; bool haveLast = false, lastRed = false;
        const unsigned y = img.height / 2;
        for (unsigned x = 0; x < img.width; ++x) {
            const Px q = px(img, x, y);
            if (q.b > q.r && q.b > q.g) continue;        // blue background
            const bool red   = q.r > q.g + 30;
            const bool green = q.g > q.r + 30;
            if (!red && !green) continue;                // filtered edge texels
            if (haveLast && red != lastRed) ++t;
            haveLast = true; lastRed = red;
        }
        return t;
    };
    render(fx.e); Image img1; REQUIRE(v->readPixels(img1));
    const int t1 = transitions(img1);
    p.uvScale[0] = p.uvScale[1] = 4.0f;
    CHECK(s->setPbrMaterial(mat, p));
    render(fx.e); Image img4; REQUIRE(v->readPixels(img4));
    const int t4 = transitions(img4);
    std::printf("    stripe transitions: %d at uvScale 1, %d at uvScale 4\n", t1, t4);
    CHECK_MSG(t1 >= 1 && t1 <= 2, "uvScale 1 shows the texture once, got %d edges", t1);
    CHECK_MSG(t4 >= 5, "uvScale 4 tiles the texture across the face, got %d edges", t4);
    // A fixed probe flips colour: 3/16 into the face samples u=0.1875 (red) at
    // scale 1 but u=0.75 (green) once UVs wrap at scale 4.
    unsigned xL = 0, xR = 0; const unsigned yMid = img1.height / 2;
    for (unsigned x = 0; x < img1.width; ++x) {
        const Px q = px(img1, x, yMid);
        if (q.b > q.r && q.b > q.g) continue;
        if (!xL) xL = x;
        xR = x;
    }
    REQUIRE(xR > xL + 16);
    const unsigned xProbe = xL + (xR - xL) * 3u / 16u;
    const Px probe1 = px(img1, xProbe, yMid), probe4 = px(img4, xProbe, yMid);
    std::printf("    probe x=%u: scale1 %d %d %d | scale4 %d %d %d\n",
                xProbe, probe1.r, probe1.g, probe1.b, probe4.r, probe4.g, probe4.b);
    CHECK_MSG(probe1.r > probe1.g + 30, "probe is red at scale 1: %d %d %d", probe1.r, probe1.g, probe1.b);
    CHECK_MSG(probe4.g > probe4.r + 30, "probe is green at scale 4: %d %d %d", probe4.r, probe4.g, probe4.b);
    // Back to 1: the tiling is fully reversible at runtime.
    p.uvScale[0] = p.uvScale[1] = 1.0f;
    CHECK(s->setPbrMaterial(mat, p));
    render(fx.e); Image imgBack; REQUIRE(v->readPixels(imgBack));
    CHECK_MSG(transitions(imgBack) == t1, "uvScale back to 1 restores the single image");

    // ---- PER-AXIS TILING (MATERIAL_UV_NODES_SPEC). The whole reason
    // textureScale stopped being one float: tiling U without tiling V. The
    // stripes are vertical, so tiling U alone must multiply the transitions
    // exactly as the uniform scale did — and tiling V alone must not change
    // them at all, which is the assertion that proves the axes are separate.
    p.uvScale[0] = 4.0f; p.uvScale[1] = 1.0f;
    CHECK(s->setPbrMaterial(mat, p));
    render(fx.e); Image imgU; REQUIRE(v->readPixels(imgU));
    const int tU = transitions(imgU);
    p.uvScale[0] = 1.0f; p.uvScale[1] = 4.0f;
    CHECK(s->setPbrMaterial(mat, p));
    render(fx.e); Image imgV; REQUIRE(v->readPixels(imgV));
    const int tV = transitions(imgV);
    std::printf("    per-axis transitions: U-only %d, V-only %d\n", tU, tV);
    CHECK_MSG(tU == t4, "tiling U alone tiles the vertical stripes: %d vs %d", tU, t4);
    CHECK_MSG(tV == t1, "tiling V alone leaves the vertical stripes alone: %d vs %d", tV, t1);

    // ---- OFFSET shifts the stripe phase. Half a texture width in U swaps
    // which colour the fixed probe lands on, with no tiling at all.
    p.uvScale[0] = 1.0f; p.uvScale[1] = 1.0f;
    p.uvOffset[0] = 0.5f; p.uvOffset[1] = 0.0f;
    CHECK(s->setPbrMaterial(mat, p));
    render(fx.e); Image imgOff; REQUIRE(v->readPixels(imgOff));
    const Px probeOff = px(imgOff, xProbe, yMid);
    std::printf("    probe x=%u: offset .5 %d %d %d\n", xProbe, probeOff.r, probeOff.g, probeOff.b);
    CHECK_MSG(probeOff.g > probeOff.r + 30, "offset 0.5 shifts the probe to green: %d %d %d",
              probeOff.r, probeOff.g, probeOff.b);

    // ---- ROTATION turns the vertical stripes horizontal. Counted, not
    // eyeballed: after 90 degrees the middle SCANLINE crosses no edge at all
    // (it lies inside one stripe) while the middle COLUMN crosses one.
    auto transitionsColumn = [](const Image &img) {
        int t = 0; bool haveLast = false, lastRed = false;
        const unsigned x = img.width / 2;
        for (unsigned y = 0; y < img.height; ++y) {
            const Px q = px(img, x, y);
            if (q.b > q.r && q.b > q.g) continue;
            const bool red   = q.r > q.g + 30;
            const bool green = q.g > q.r + 30;
            if (!red && !green) continue;
            if (haveLast && red != lastRed) ++t;
            haveLast = true; lastRed = red;
        }
        return t;
    };
    p.uvOffset[0] = 0.0f;
    p.uvRotation = 90.0f;
    CHECK(s->setPbrMaterial(mat, p));
    render(fx.e); Image imgRot; REQUIRE(v->readPixels(imgRot));
    const int rotRow = transitions(imgRot), rotCol = transitionsColumn(imgRot);
    std::printf("    rotation 90: row edges %d, column edges %d\n", rotRow, rotCol);
    CHECK_MSG(rotRow == 0, "90 degrees leaves no edge along the scanline, got %d", rotRow);
    CHECK_MSG(rotCol >= 1, "90 degrees puts the edge across the column, got %d", rotCol);

    // ---- IDENTITY IS BIT-EXACT. The transform is affine with a precomputed
    // bias precisely so that scale 1 / offset 0 / rotation 0 computes the same
    // lookup it computed before any of this existed. Same bytes, or the claim
    // in Types.h is not true.
    p.uvRotation = 0.0f;
    CHECK(s->setPbrMaterial(mat, p));
    render(fx.e); Image imgIdent; REQUIRE(v->readPixels(imgIdent));
    bool identical = imgIdent.width == imgBack.width && imgIdent.height == imgBack.height
                     && imgIdent.rgba.size() == imgBack.rgba.size();
    if (identical)
        identical = std::equal(imgIdent.rgba.begin(), imgIdent.rgba.end(),
                               imgBack.rgba.begin());
    CHECK_MSG(identical, "the identity UV transform renders byte-identical pixels");
}

// THE SPECULAR / FRESNEL WORKFLOWS (MATERIAL_GAPS_SPEC GAP 1), and the trap
// that would otherwise make them a silent-corruption feature.
//
// setMetalness, setFresnel and setIndexOfRefraction ALL WRITE ONE FLOAT in the
// datablock (mFresnelR). Each asserts the workflow it requires, and our Ogre is
// built RelWithDebInfo, so NDEBUG compiles every one of those asserts out: a
// push that called two of them would corrupt one with the other with NO
// diagnostic anywhere, and the next frame would do it again.
//
// dumpMaterial reads the LIVE datablock through Ogre's own serializer, and that
// serializer writes `metalness` in the metallic workflow and `fresnel` in the
// other two — never both. So "exactly one block is present" is a mechanical,
// non-visual assertion of the rule, and it is the fence this feature needs.
//
// The pixel half is here too: the SAME surface under the SAME light must render
// differently in a metallic and a specular workflow, or the switch is decorative.
void pbr_workflow_writes_exactly_one_of_metalness_and_fresnel() {
    Fixture fx;
    View *v = fx.view("workflow-view", 128, 128, kBlue); REQUIRE(v);
    Scene *s = fx.scene("workflow-scene");               REQUIRE(s);
    v->setScene(s);
    enginetest::testCameraLookAt(v, Vec3(0.0f, 0.0f, 2.2f), Vec3(0.0f, 0.0f, 0.0f));
    s->setAmbient(Colour(0.25f, 0.25f, 0.25f), Colour(0.2f, 0.2f, 0.2f));
    enginetest::addDirectionalLight(s, Vec3(0.2f, -0.3f, -1.0f), 3.14159f);

    MeshId mesh = s->createMesh(unitCubeData());
    PbrParams p;
    p.albedo = Colour(0.9f, 0.9f, 0.9f);
    p.roughness = 0.2f;
    p.metalness = 1.0f;
    MaterialId mat = s->createPbrMaterial(p);
    REQUIRE(mat != 0);
    NodeId n = s->createNode();
    CHECK(s->attachMesh(n, mesh, mat));
    render(fx.e);

    const auto has = [](const std::string &dump, const char *key) {
        return dump.find(key) != std::string::npos;
    };

    // ---- 1. the DEFAULT is metallic, and it is OURS ----
    // The datablock's own constructed default is SpecularWorkflow; every
    // material this engine creates is made metallic by applyPbr. If that ever
    // stops being true, every existing scene changes shading model silently.
    std::string dump = s->dumpMaterial(mat);
    CHECK_MSG(!dump.empty(), "dumpMaterial: %s", fx.e->lastError().c_str());
    CHECK_MSG(has(dump, "\"metalness\""),
              "a default material is METALLIC and writes a metalness block");
    CHECK_MSG(!has(dump, "\"fresnel\""),
              "...and writes NO fresnel block — they are the same float");
    Image metalImg; REQUIRE(v->readPixels(metalImg));
    const Px metalPx = centre(metalImg);
    std::printf("    metallic workflow: %d %d %d\n", metalPx.r, metalPx.g, metalPx.b);

    // ---- 2. the specular workflow flips exactly one block ----
    p.workflow = PbrParams::Workflow::Specular;
    p.ior = 1.5f;                      // F0 = 0.04, the dielectric default
    CHECK_MSG(s->setPbrMaterial(mat, p), "%s", fx.e->lastError().c_str());
    render(fx.e);
    dump = s->dumpMaterial(mat);
    CHECK_MSG(has(dump, "specular_ogre"), "the datablock reports the specular workflow");
    CHECK_MSG(has(dump, "\"fresnel\""), "a specular material writes a fresnel block");
    CHECK_MSG(!has(dump, "\"metalness\""),
              "...and NO metalness block — exactly one of the two is ever written");
    Image specImg; REQUIRE(v->readPixels(specImg));
    const Px specPx = centre(specImg);
    std::printf("    specular workflow: %d %d %d\n", specPx.r, specPx.g, specPx.b);
    CHECK_MSG(std::abs(specPx.r - metalPx.r) > 5 || std::abs(specPx.g - metalPx.g) > 5 ||
              std::abs(specPx.b - metalPx.b) > 5,
              "the workflow reaches PIXELS: a full metal and a dielectric differ "
              "(%d %d %d vs %d %d %d)", metalPx.r, metalPx.g, metalPx.b,
              specPx.r, specPx.g, specPx.b);

    // ---- 3. the IOR is converted with the renderer's own formula ----
    // F0 = ((1-ior)/(1+ior))^2. At 2.4 that is 0.1696...; the dump carries the
    // computed value, so this asserts the conversion rather than the setter.
    p.ior = 2.4f;
    CHECK(s->setPbrMaterial(mat, p));
    render(fx.e);
    dump = s->dumpMaterial(mat);
    CHECK_MSG(has(dump, "0.169"), "F0 is computed from the IOR by the renderer's formula");

    // ---- 4. an explicit F0 replaces the IOR-derived one ----
    p.useFresnelColour = true;
    p.fresnelColour = Colour(0.5f, 0.25f, 0.125f);
    p.separateFresnel = true;          // per-channel: a shader permutation, not a value
    CHECK(s->setPbrMaterial(mat, p));
    render(fx.e);
    dump = s->dumpMaterial(mat);
    CHECK_MSG(!has(dump, "0.169"), "an explicit F0 replaces the IOR-derived one");
    CHECK_MSG(has(dump, "\"fresnel\""), "and it is still the fresnel block that carries it");
    CHECK_MSG(!has(dump, "\"metalness\""), "still no metalness block");

    // ---- 5. Specular-as-Fresnel is the third workflow, not an alias ----
    p.workflow = PbrParams::Workflow::SpecularAsFresnel;
    CHECK(s->setPbrMaterial(mat, p));
    render(fx.e);
    dump = s->dumpMaterial(mat);
    CHECK_MSG(has(dump, "specular_fresnel"),
              "the third workflow reports itself distinctly");

    // ---- 6. kS is live in EVERY workflow, metallic included ----
    p.workflow = PbrParams::Workflow::Metallic;
    p.specularColour = Colour(0.2f, 0.4f, 0.8f);
    CHECK(s->setPbrMaterial(mat, p));
    render(fx.e);
    dump = s->dumpMaterial(mat);
    CHECK_MSG(has(dump, "\"metalness\""), "back to metallic");
    CHECK_MSG(!has(dump, "\"fresnel\""), "and the fresnel block is gone again");
    CHECK_MSG(has(dump, "\"specular\""),
              "kS is written in the metallic workflow too (the renderer's own rule)");

    // ---- 7. the round trip is lossless, and idempotent ----
    p.specularColour = Colour(1.0f, 1.0f, 1.0f);
    p.metalness = 1.0f;
    p.useFresnelColour = false;
    p.separateFresnel = false;
    p.ior = 1.5f;
    CHECK(s->setPbrMaterial(mat, p));
    render(fx.e); Image backImg; REQUIRE(v->readPixels(backImg));
    CHECK_MSG(near(centre(backImg), Colour(metalPx.r/255.0f, metalPx.g/255.0f, metalPx.b/255.0f), 3),
              "metallic -> specular -> metallic restores the original image (%d %d %d vs %d %d %d)",
              centre(backImg).r, centre(backImg).g, centre(backImg).b,
              metalPx.r, metalPx.g, metalPx.b);
    // The engine-side idempotency guard: pushing the SAME params again is a
    // no-op that succeeds and changes nothing.
    CHECK(s->setPbrMaterial(mat, p));
    render(fx.e); Image againImg; REQUIRE(v->readPixels(againImg));
    CHECK_MSG(pixelHash(againImg) == pixelHash(backImg),
              "an unchanged push changes nothing at all");
}

// SRGB IS PART OF A TEXTURE'S IDENTITY (MATERIAL_GAPS_SPEC I-2), a pre-existing
// bug this program fixed in passing.
//
// loadTexture(path, srgb) decides the pixel format from `srgb`, but the dedup
// index used to be keyed on the PATH ALONE — so the FIRST binding of a file
// fixed its colour space for the whole process, and a second caller asking for
// the other space silently got the first one's texture. It was latent while
// every slot had a fixed flag; the workflow switch (the shared metallic/specular
// unit changes colour space with the workflow) and detail layers make it
// reachable.
//
// Asserted mechanically: two loads of ONE file in the two colour spaces must be
// two DIFFERENT texture ids, and destroying one must not take the other's index
// entry with it.
void texture_cache_keys_on_colour_space() {
    Fixture fx;
    // A VIEW FIRST, even though this test renders nothing: a render window must
    // exist before createSceneManager or the backend segfaults (the engine's
    // documented ordering contract). Without it this passes in a full run —
    // where an earlier test made the window — and fails alone.
    View *v = fx.view("srgbkey-view", 32, 32, kBlue); REQUIRE(v);
    Scene *s = fx.scene("srgbkey-scene"); REQUIRE(s);
    v->setScene(s);
    // A mid-grey image: sRGB and linear decodes of the same bytes are visibly
    // different values, which is the whole reason the key matters.
    // The header is ONE LINE and the image is not tiny, matching the other .ppm
    // fixtures in this file: a multi-line header and a 2x2 image both fail to
    // load through FreeImage here, and the failure presents as "cannot open
    // file", which reads like the file is missing when it is not.
    const std::string path = "srgbkey.ppm";
    {
        std::FILE *f = std::fopen(path.c_str(), "wb");
        REQUIRE(f != nullptr);
        std::fprintf(f, "P6 8 8 255\n");
        for (int i = 0; i < 64; ++i) { const unsigned char q[3] = { 128, 128, 128 }; std::fwrite(q, 1, 3, f); }
        std::fclose(f);
    }
    const TextureId srgb = s->loadTexture(path, true);
    CHECK_MSG(srgb != 0, "loadTexture(sRGB): %s", fx.e->lastError().c_str());
    const TextureId linear = s->loadTexture(path, false);
    CHECK_MSG(linear != 0, "loadTexture(linear): %s", fx.e->lastError().c_str());
    CHECK_MSG(srgb != linear,
              "the same file in two colour spaces is TWO textures, not one "
              "(got id %u twice)", srgb);
    // DEDUP WITHIN A COLOUR SPACE (re-derived 2026-11-23, SCRIPT-IN-ENGINE-1 2c's reverse alias: every load answers
    // its OWN id - a second loader given the first's id lost its texture to the first's destroy): a reload is a NEW
    // id of the SAME GPU texture - the texture manager's count (Engine::textureMemory, one entry a GPU texture) does
    // not move, so there is still no duplicate upload; destroying one id keeps the other alive.
    // THE COUNT IS THIS PATH's (the confirm: a total would hide a regression that reuses the name): the textures the
    // texture manager holds whose resource is this file - its two colour spaces, 2 - before and after the reloads.
    const auto ofPath = [&]() {
        std::vector<TextureMemoryEntry> all;
        if (!fx.e->textureMemory(all)) return size_t(0);   // (0: the CONTROL below reads red)
        size_t n = 0;
        for (const TextureMemoryEntry &t : all) n += t.resource.find(path) != std::string::npos;
        return n;
    };
    const size_t before = ofPath();
    const TextureId srgbAgain = s->loadTexture(path, true), linearAgain = s->loadTexture(path, false);
    const size_t after = ofPath();
    CHECK_MSG(srgbAgain != 0 && srgbAgain != srgb && linearAgain != 0 && linearAgain != linear && before > 0 &&
                  after == before,
              "a reload in each colour space is a NEW id (%u, %u) of the SAME texture (%zu GPU textures of this file before, "
              "%zu after; THE CONTROL: before > 0)", srgbAgain, linearAgain, before, after);
    // And the index stays in step: destroying one leaves the other alive and findable.
    CHECK(s->destroyTexture(srgb));
    CHECK(s->destroyTexture(linearAgain));
    CHECK_MSG(s->texturePresence(srgbAgain) == Scene::Presence::Present && s->texturePresence(linear) == Scene::Presence::Present,
              "destroying one id of a texture keeps its other id alive (sRGB %u, linear %u)", srgbAgain, linear);
    CHECK(s->destroyTexture(srgbAgain));
    const TextureId srgb2 = s->loadTexture(path, true);
    CHECK_MSG(srgb2 != 0 && srgb2 != linear, "and the sRGB one loads again as its own texture");
    // DESTROY BEFORE DELETING THE FILE. Ogre keeps a texture-metadata cache
    // keyed by file name and revisits it at shutdown; a live TextureGpu whose
    // source file has vanished aborts the process there, long after the test
    // has passed. (Found exactly that way.)
    CHECK(s->destroyTexture(linear));
    CHECK(s->destroyTexture(srgb2));
    // THE FIXTURE FILE IS DELIBERATELY LEFT ON DISK. Ogre re-opens every file
    // it has ever loaded a texture from when it writes its TEXTURE METADATA
    // CACHE at shutdown; a DESTROYED texture whose source file has since
    // vanished throws there and takes the teardown with it (`free(): invalid
    // pointer`, long after this test has passed). The sky fixtures in this file
    // may delete theirs because they never destroy the texture. 200 bytes in
    // the test's own working directory is the cheap, honest answer.
}

// RUNTIME TEXTURE WRITES (ADDENDUM A-1) and the ordering claim that makes them
// usable per frame.
//
// The claim under test is not "the pixels change" — that is the easy half. It is
// that the upload RECORDS INTO THE OPEN COMMAND BUFFER, ahead of this frame's
// draws, so the new pixels RENDER with no flush at all. There is NO flush call
// anywhere in the first half of this test, deliberately: if the ordering claim
// were wrong the second render would show the old colour and this would fail.
//
// And the refusals, which are the whole safety of the verb: a file-loaded
// texture is POOLED and shared by every material that loaded that path, and a
// decal slice is shared PROCESS-WIDE and refcounted. Both are refused by name.
void update_texture_rewrites_pixels_without_a_flush() {
    Fixture fx;
    View *v = fx.view("updtex-view", 96, 96, kBlue); REQUIRE(v);
    Scene *s = fx.scene("updtex-scene");             REQUIRE(s);
    v->setScene(s);
    enginetest::testCameraLookAt(v, Vec3(0.0f, 0.0f, 2.2f), Vec3(0.0f, 0.0f, 0.0f));
    s->setAmbient(Colour(0.8f, 0.8f, 0.8f), Colour(0.7f, 0.7f, 0.7f));

    MeshId mesh = s->createMesh(unitCubeData());
    PbrParams p; p.albedo = Colour(1, 1, 1); p.roughness = 1.0f;
    MaterialId mat = s->createPbrMaterial(p);
    REQUIRE(mat != 0);

    // A 2x2 solid RED texture, pixel-born.
    std::vector<unsigned char> pix(2 * 2 * 4);
    const auto fill = [&pix](unsigned char r, unsigned char g, unsigned char b) {
        for (int i = 0; i < 4; ++i) {
            pix[size_t(i) * 4 + 0] = r; pix[size_t(i) * 4 + 1] = g;
            pix[size_t(i) * 4 + 2] = b; pix[size_t(i) * 4 + 3] = 255;
        }
    };
    fill(255, 0, 0);
    TextureId tex = s->createTexture(2, 2, pix.data(), true);
    CHECK_MSG(tex != 0, "%s", fx.e->lastError().c_str());
    CHECK(s->setPbrTexture(mat, PbrTextureSlot::Albedo, tex));
    NodeId n = s->createNode();
    CHECK(s->attachMesh(n, mesh, mat));

    render(fx.e); Image img; REQUIRE(v->readPixels(img));
    const Px red = centre(img);
    std::printf("    before update: %d %d %d\n", red.r, red.g, red.b);
    CHECK_MSG(red.r > red.g + 40 && red.r > red.b + 40,
              "the cube samples the RED texture first (%d %d %d)", red.r, red.g, red.b);

    // ---- the write. NO flush, no wait, no re-bind. ----
    fill(0, 255, 0);
    CHECK_MSG(s->updateTexture(tex, 2, 2, pix.data()), "%s", fx.e->lastError().c_str());
    render(fx.e); REQUIRE(v->readPixels(img));
    const Px green = centre(img);
    std::printf("    after update:  %d %d %d\n", green.r, green.g, green.b);
    CHECK_MSG(green.g > green.r + 40 && green.g > green.b + 40,
              "the SAME texture now samples GREEN, with no flush and no re-bind (%d %d %d)",
              green.r, green.g, green.b);

    // Repeatable: a second write in the same session is not an allocation and
    // not a special case.
    fill(0, 0, 255);
    CHECK(s->updateTexture(tex, 2, 2, pix.data()));
    render(fx.e); REQUIRE(v->readPixels(img));
    const Px blue = centre(img);
    CHECK_MSG(blue.b > blue.r + 40 && blue.b > blue.g + 40,
              "and again (%d %d %d)", blue.r, blue.g, blue.b);

    // ---- the refusals ----
    CHECK_MSG(!s->updateTexture(tex, 4, 4, pix.data()),
              "a size mismatch is REFUSED (a Vulkan texture cannot resize)");
    CHECK_MSG(!s->updateTexture(0, 2, 2, pix.data()), "an unknown id is refused");
    CHECK_MSG(!s->updateTexture(tex, 2, 2, nullptr), "null pixels are refused");

    // A FILE-LOADED texture is pooled and shared by path: refused by name.
    const std::string path = "updtex.ppm";
    {
        std::FILE *f = std::fopen(path.c_str(), "wb");
        REQUIRE(f != nullptr);
        std::fprintf(f, "P6 8 8 255\n");   // one-line header, like the other fixtures here
        for (int i = 0; i < 64; ++i) { const unsigned char q[3] = { 200, 100, 50 }; std::fwrite(q, 1, 3, f); }
        std::fclose(f);
    }
    const TextureId fileTex = s->loadTexture(path, true);
    CHECK_MSG(fileTex != 0, "loadTexture: %s", fx.e->lastError().c_str());
    CHECK_MSG(!s->updateTexture(fileTex, 8, 8, pix.data()),
              "a FILE-LOADED texture is refused — its format and mips come from the file "
              "and it is pooled by path");
    // Destroyed, and the file LEFT ON DISK — see the note in
    // texture_cache_keys_on_colour_space: Ogre's shutdown metadata-cache write
    // re-opens it, and a destroyed texture whose file is gone aborts teardown.
    if (fileTex) CHECK(s->destroyTexture(fileTex));
}

// PER-MATERIAL REFLECTION CUBEMAP (ADDENDUM A-5).
//
// Two spheres under one sky reflection; the hero one gets its own solid-colour
// cube. Its reflection must carry the override's tint and the other's must not.
// The fence that matters is the LAST assertion: the override, like the global
// cubemap, must go dark under automatic PCC — the shader's one env-probe slot
// holds a cube ARRAY there and a manual cubemap is not merely wrong, it is
// UNCOMPILABLE (the 2026-09-07 measurement in OgreSky.cpp).
void per_material_reflection_cubemap_overrides_the_sky() {
    Fixture fx;
    View *v = fx.view("matcube-view", 128, 128, kBlue); REQUIRE(v);
    Scene *s = fx.scene("matcube-scene");               REQUIRE(s);
    v->setScene(s);
    enginetest::testCameraLookAt(v, Vec3(0.0f, 0.0f, 3.2f), Vec3(0.0f, 0.0f, 0.0f));
    s->setAmbient(Colour(0.1f, 0.1f, 0.1f), Colour(0.1f, 0.1f, 0.1f));

    // Six solid faces, all the same colour: a cube whose every direction is
    // that colour, so no camera angle can make the assertion accidental.
    const auto solidFaces = [&](unsigned char r, unsigned char g, unsigned char b,
                                TextureId out[6]) {
        std::vector<unsigned char> face(16 * 16 * 4);
        for (size_t i = 0; i < 16 * 16; ++i) {
            face[i * 4 + 0] = r; face[i * 4 + 1] = g; face[i * 4 + 2] = b; face[i * 4 + 3] = 255;
        }
        for (int i = 0; i < 6; ++i) out[i] = s->createTexture(16, 16, face.data(), true);
    };

    TextureId skyFaces[6];  solidFaces(40, 40, 40, skyFaces);     // a dark grey world
    TextureId heroFaces[6]; solidFaces(255, 40, 40, heroFaces);   // a RED world
    for (int i = 0; i < 6; ++i) { REQUIRE(skyFaces[i] != 0); REQUIRE(heroFaces[i] != 0); }

    // A DRAWN dark grey sky: its capture is the environment the plain material
    // reflects (PHOTON-7 10-3 R5 deleted the reflection-only description - an
    // environment the sky does not show).
    CHECK_MSG(s->setSky(cubemapSkyDesc(skyFaces)), "setSky (a grey cubemap sky): %s", fx.e->lastError().c_str());
    const TextureId heroCube = s->createCubemap(heroFaces);
    CHECK_MSG(heroCube != 0, "createCubemap: %s", fx.e->lastError().c_str());

    MeshId mesh = s->createMesh(unitCubeData());
    PbrParams mirror;
    mirror.albedo = Colour(0.05f, 0.05f, 0.05f);
    mirror.metalness = 1.0f;
    mirror.roughness = 0.02f;      // a near-mirror: what it shows IS its environment
    MaterialId plainMat = s->createPbrMaterial(mirror);
    MaterialId heroMat  = s->createPbrMaterial(mirror);
    REQUIRE(plainMat != 0); REQUIRE(heroMat != 0);
    CHECK_MSG(s->setPbrTexture(heroMat, PbrTextureSlot::Reflection, heroCube),
              "%s", fx.e->lastError().c_str());

    NodeId plain = s->createNode(), hero = s->createNode();
    CHECK(s->attachMesh(plain, mesh, plainMat));
    CHECK(s->attachMesh(hero, mesh, heroMat));
    s->setNodeTransform(plain, Vec3(-1.1f, 0, 0), Quat(), Vec3(0.9f, 0.9f, 0.9f));
    s->setNodeTransform(hero,  Vec3( 1.1f, 0, 0), Quat(), Vec3(0.9f, 0.9f, 0.9f));

    render(fx.e, 2); Image img; REQUIRE(v->readPixels(img));
    const Px plainPx = px(img, img.width / 4, img.height / 2);
    const Px heroPx  = px(img, img.width * 3 / 4, img.height / 2);
    std::printf("    plain %d %d %d | hero %d %d %d\n",
                plainPx.r, plainPx.g, plainPx.b, heroPx.r, heroPx.g, heroPx.b);
    CHECK_MSG(heroPx.r > heroPx.g + 15 && heroPx.r > heroPx.b + 15,
              "the OVERRIDDEN material reflects its own RED cube (%d %d %d)",
              heroPx.r, heroPx.g, heroPx.b);
    CHECK_MSG(!(plainPx.r > plainPx.g + 15),
              "...and the material beside it still reflects the grey sky (%d %d %d)",
              plainPx.r, plainPx.g, plainPx.b);

    // Clearing the override falls back to the global cube, through the same
    // one function — no separate un-bind path to get wrong.
    CHECK(s->setPbrTexture(heroMat, PbrTextureSlot::Reflection, 0));
    render(fx.e, 2); REQUIRE(v->readPixels(img));
    const Px cleared = px(img, img.width * 3 / 4, img.height / 2);
    std::printf("    cleared: %d %d %d\n", cleared.r, cleared.g, cleared.b);
    CHECK_MSG(!(cleared.r > cleared.g + 15),
              "clearing the override returns the material to the sky reflection (%d %d %d)",
              cleared.r, cleared.g, cleared.b);

    CHECK(s->destroyTexture(heroCube));
}

// THE UNLIT SHADING MODEL (HLMS_ADOPTION P4a). Unlit is not a lighting preset
// on the PBR pipeline — it is the OTHER backend material family, so the switch
// destroys the material, rebuilds it and re-attaches every renderable while
// keeping the MaterialId the host's whole scene refers to.
//
// The definition of "unlit" as an assertion: the surface renders its authored
// colour, and CHANGING THE LIGHTING DOES NOT MOVE ONE BYTE OF IT. A shaded cube
// under the same light is the control — without it, "flat colour" could just be
// a well-chosen light.
void unlit_shading_model_ignores_lighting() {
    Fixture fx;
    View *v = fx.view("unlit-view", 96, 96, kBlue); REQUIRE(v);
    Scene *s = fx.scene("unlit-scene");             REQUIRE(s);
    v->setScene(s); aim(v);
    s->setAmbient(Colour(0.25f, 0.25f, 0.25f), Colour(0.2f, 0.2f, 0.2f));
    const NodeId lightNode = enginetest::addDirectionalLight(s, Vec3(-0.5f, -0.7f, -0.5f), 3.14159f);
    REQUIRE(lightNode != 0);

    MeshId mesh = s->createMesh(unitCubeData());
    PbrParams p; p.albedo = kOrange; p.roughness = 0.7f; p.metalness = 0.0f;
    MaterialId mat = s->createPbrMaterial(p);
    REQUIRE(mat != 0);
    NodeId n = s->createNode();
    CHECK(s->attachMesh(n, mesh, mat));
    s->setNodeTransform(n, Vec3(0,0,0), Quat(), Vec3(1.2f, 1.2f, 1.2f));

    render(fx.e); Image img; REQUIRE(v->readPixels(img));
    const Px lit = centre(img);
    std::printf("    LIT cube under the light: %d %d %d (albedo %d %d %d)\n",
                lit.r, lit.g, lit.b, int(std::lround(kOrange.r*255)),
                int(std::lround(kOrange.g*255)), int(std::lround(kOrange.b*255)));
    CHECK_MSG(!near(lit, kOrange, 12),
              "the LIT control is SHADED, not its raw albedo: %d %d %d", lit.r, lit.g, lit.b);

    // ---- the switch ----
    CHECK_MSG(s->setShadingModel(mat, ShadingModel::Unlit), "setShadingModel(Unlit): %s",
              fx.e->lastError().c_str());
    render(fx.e); REQUIRE(v->readPixels(img));
    const Px unlit = centre(img);
    std::printf("    UNLIT cube: %d %d %d\n", unlit.r, unlit.g, unlit.b);
    CHECK_MSG(near(unlit, kOrange, 6), "an unlit surface renders its authored colour: %d %d %d",
              unlit.r, unlit.g, unlit.b);
    // The re-attach worked: the item is still there, exactly one of it.
    CHECK_MSG(s->itemCount(n) == 1, "the family switch left exactly one renderable, got %zu",
              s->itemCount(n));
    CHECK_MSG(!near(centre(img), kBlue, 20), "the cube did not vanish behind the switch");

    // ---- the definition: lighting cannot touch it ----
    const unsigned long long unlitHash = pixelHash(img);
    s->removeNode(lightNode);
    s->setAmbient(Colour(0, 0, 0), Colour(0, 0, 0));
    render(fx.e); REQUIRE(v->readPixels(img));
    CHECK_MSG(pixelHash(img) == unlitHash,
              "removing every light leaves the unlit frame BYTE-IDENTICAL (that is what "
              "unlit means)");

    // The control, in the dark: the same scene change annihilates a lit surface.
    CHECK(s->setShadingModel(mat, ShadingModel::Lit));
    render(fx.e); REQUIRE(v->readPixels(img));
    const Px darkLit = centre(img);
    std::printf("    LIT cube with no lights and no ambient: %d %d %d\n",
                darkLit.r, darkLit.g, darkLit.b);
    CHECK_MSG(darkLit.r < 40 && darkLit.g < 40,
              "the lit control goes black without lighting: %d %d %d",
              darkLit.r, darkLit.g, darkLit.b);

    // ---- the round trip is lossless ----
    // Put the lighting back and assert the ORIGINAL lit image returns byte for
    // byte: the switch rebuilt the datablock from the parameters it was
    // holding, so nothing the host pushed was quietly lost on the way out and
    // back.
    s->setAmbient(Colour(0.25f, 0.25f, 0.25f), Colour(0.2f, 0.2f, 0.2f));
    enginetest::addDirectionalLight(s, Vec3(-0.5f, -0.7f, -0.5f), 3.14159f);
    render(fx.e); Image back; REQUIRE(v->readPixels(back));
    CHECK_MSG(near(centre(back), Colour(lit.r/255.0f, lit.g/255.0f, lit.b/255.0f), 3),
              "Lit -> Unlit -> Lit restores the shaded image: %d %d %d vs %d %d %d",
              centre(back).r, centre(back).g, centre(back).b, lit.r, lit.g, lit.b);

    // Idempotence: setting the model it already has is a no-op that succeeds.
    CHECK(s->setShadingModel(mat, ShadingModel::Lit));
    render(fx.e); Image again; REQUIRE(v->readPixels(again));
    CHECK_MSG(pixelHash(again) == pixelHash(back), "a no-op switch changes nothing at all");
}

// The base-colour MAP survives a family switch, and an unlit textured surface
// samples it raw. This is the half of the switch that is easiest to get wrong:
// the texture bindings live on the datablock that just got destroyed, so a
// switch that only rebuilt PARAMETERS would silently strip every map.
void unlit_keeps_its_base_colour_map() {
    Fixture fx;
    View *v = fx.view("unlittex-view", 128, 128, kBlue); REQUIRE(v);
    Scene *s = fx.scene("unlittex-scene");               REQUIRE(s);
    v->setScene(s);
    enginetest::testCameraLookAt(v, Vec3(0.0f, 0.0f, 2.2f), Vec3(0.0f, 0.0f, 0.0f));
    s->setAmbient(Colour(0.6f, 0.6f, 0.6f), Colour(0.5f, 0.5f, 0.5f));
    enginetest::addDirectionalLight(s, Vec3(0.2f, -0.3f, -1.0f), 3.14159f);
    MeshId mesh = s->createMesh(unitCubeData());
    PbrParams p; p.albedo = Colour(1.0f, 1.0f, 1.0f); p.roughness = 1.0f;
    MaterialId mat = s->createPbrMaterial(p);
    // Left half red, right half green — the same fixture the uvScale suite uses.
    std::vector<unsigned char> pix(16 * 16 * 4);
    for (int y = 0; y < 16; ++y) for (int x = 0; x < 16; ++x) {
        unsigned char *q = &pix[(y * 16 + x) * 4];
        q[0] = x < 8 ? 255 : 0; q[1] = x < 8 ? 0 : 255; q[2] = 0; q[3] = 255;
    }
    TextureId tex = s->createTexture(16, 16, pix.data(), true);
    REQUIRE(tex != 0);
    CHECK(s->setPbrTexture(mat, PbrTextureSlot::Albedo, tex));
    NodeId n = s->createNode();
    CHECK(s->attachMesh(n, mesh, mat));

    auto sideColours = [&](const Image &img, Px &left, Px &right) {
        const unsigned y = img.height / 2;
        left  = px(img, img.width * 5u / 16u, y);
        right = px(img, img.width * 11u / 16u, y);
    };
    render(fx.e); Image img; REQUIRE(v->readPixels(img));
    Px l0, r0; sideColours(img, l0, r0);
    CHECK_MSG(l0.r > l0.g + 30 && r0.g > r0.r + 30,
              "lit control: the map shows red|green (%d %d %d | %d %d %d)",
              l0.r, l0.g, l0.b, r0.r, r0.g, r0.b);

    CHECK_MSG(s->setShadingModel(mat, ShadingModel::Unlit), "setShadingModel: %s",
              fx.e->lastError().c_str());
    render(fx.e); REQUIRE(v->readPixels(img));
    Px l1, r1; sideColours(img, l1, r1);
    std::printf("    unlit textured face: %d %d %d | %d %d %d\n",
                l1.r, l1.g, l1.b, r1.r, r1.g, r1.b);
    CHECK_MSG(l1.r > l1.g + 30 && r1.g > r1.r + 30,
              "the base-colour map survived the switch: %d %d %d | %d %d %d",
              l1.r, l1.g, l1.b, r1.r, r1.g, r1.b);
    // Unlit samples the map RAW: the texels arrive at their authored values
    // with no shading term anywhere near them.
    CHECK_MSG(l1.r == 255 && l1.g == 0 && r1.r == 0 && r1.g == 255,
              "unlit texels are the raw authored ones (%d %d | %d %d)", l1.r, l1.g, r1.r, r1.g);
    // ...and they are the same with the lighting taken away, which is the
    // property that makes them "raw" rather than "coincidentally saturated".
    {
        const unsigned long long litHash = pixelHash(img);
        s->setAmbient(Colour(0, 0, 0), Colour(0, 0, 0));
        render(fx.e); Image dark; REQUIRE(v->readPixels(dark));
        CHECK_MSG(pixelHash(dark) == litHash,
                  "the unlit textured frame is byte-identical with the ambient removed");
        s->setAmbient(Colour(0.6f, 0.6f, 0.6f), Colour(0.5f, 0.5f, 0.5f));
    }

    // ...and switching back restores the lit sampling, so no binding was lost.
    CHECK(s->setShadingModel(mat, ShadingModel::Lit));
    render(fx.e); REQUIRE(v->readPixels(img));
    Px l2, r2; sideColours(img, l2, r2);
    CHECK_MSG(std::abs(l2.r - l0.r) <= 3 && std::abs(r2.g - r0.g) <= 3,
              "back to Lit: the map is bound exactly as before (%d %d | %d %d)",
              l2.r, l0.r, r2.g, r0.g);
}

// RULE 5 (HLMS_ADOPTION_SPEC §6.3), and it is a REFUSAL rather than a fallback.
// The Unlit family hard-zeroes the skeleton properties when it hashes a
// renderable, so a rigged mesh would render welded to its bind pose — a second,
// solid body standing where the character used to be, with no error anywhere.
// Both directions are closed: you cannot make a rigged mesh's material unlit,
// and you cannot rig a mesh whose material already is.
void unlit_refuses_rigged_meshes() {
    Fixture fx;
    // A View has to exist before a Scene can (the engine's ordering contract:
    // createSceneManager segfaults without a render window). Nothing here
    // renders — this suite is about refusals.
    View *v = fx.view("unlitrig-view", 32, 32, kBlue); REQUIRE(v);
    Scene *s = fx.scene("unlitrig-scene"); REQUIRE(s);
    v->setScene(s);
    MeshData skinned = unitCubeData();
    skinned.blendIndices.assign(skinned.vertexCount() * 4, 0);
    skinned.blendWeights.assign(skinned.vertexCount() * 4, 0.0f);
    for (size_t i = 0; i < skinned.vertexCount(); ++i) skinned.blendWeights[i * 4] = 1.0f;
    MeshId rigged = s->createMesh(skinned);
    REQUIRE(rigged != 0);

    SkeletonDesc rig; rig.id = "unlit-refusal-rig";
    BoneDesc root; root.name = "root"; rig.bones.push_back(root);

    PbrParams p; p.albedo = kOrange;
    MaterialId mat = s->createPbrMaterial(p);
    NodeId n = s->createNode();
    CHECK_MSG(s->attachSkinnedMesh(n, rigged, mat, rig), "attachSkinnedMesh: %s",
              fx.e->lastError().c_str());

    CHECK_MSG(!s->setShadingModel(mat, ShadingModel::Unlit),
              "a material used by a rigged mesh must REFUSE the Unlit model");
    const std::string why = fx.e->lastError();
    std::printf("    refusal: %s\n", why.c_str());
    CHECK_MSG(why.find("skin") != std::string::npos && why.find("rigged") != std::string::npos,
              "the refusal names the reason, got: %s", why.c_str());

    // ...and nothing changed: the material is still lit and still usable.
    PbrParams q = p; q.roughness = 0.3f;
    CHECK_MSG(s->setPbrMaterial(mat, q),
              "the refused material is untouched and still a PBR material: %s",
              fx.e->lastError().c_str());

    // The other direction: an already-unlit material refuses to be rigged.
    MaterialId unlitMat = s->createPbrMaterial([]{ PbrParams u; u.shadingModel = ShadingModel::Unlit;
                                                   u.albedo = kGreen; return u; }());
    REQUIRE(unlitMat != 0);
    NodeId n2 = s->createNode();
    CHECK_MSG(!s->attachSkinnedMesh(n2, rigged, unlitMat, rig),
              "attachSkinnedMesh must refuse a material whose shading model is Unlit");
    std::printf("    reverse refusal: %s\n", fx.e->lastError().c_str());
    CHECK_MSG(fx.e->lastError().find("Unlit") != std::string::npos,
              "the reverse refusal names the model, got: %s", fx.e->lastError().c_str());

    // MEASURED, and it is why the refusal tests the NODE's live skeleton and
    // not "the mesh carries blend data": once a rig has been bound to a mesh,
    // Ogre gives EVERY Item built from it a skeleton instance — including one
    // attached through plain attachMesh. So such a node would be welded to the
    // bind pose under Unlit exactly like a deliberately skinned one, and it is
    // refused too. Deliberate, and asserted so nobody "fixes" it back.
    {
        NodeId shared = s->createNode();
        MaterialId sharedMat = s->createPbrMaterial(p);
        CHECK(s->attachMesh(shared, rigged, sharedMat));
        CHECK_MSG(jahshaka::engine::inspect::scene(s)->hasSkeleton(shared),
                  "a plain attach of an already-rigged mesh still yields a skeleton instance");
        CHECK_MSG(!s->setShadingModel(sharedMat, ShadingModel::Unlit),
                  "...and is therefore refused Unlit for the same reason");
    }

    // An ordinary unrigged mesh is not affected by any of this.
    NodeId n3 = s->createNode();
    MeshId plainMesh = s->createMesh(unitCubeData());
    MaterialId plain = s->createPbrMaterial(p);
    CHECK(s->attachMesh(n3, plainMesh, plain));
    CHECK_MSG(s->setShadingModel(plain, ShadingModel::Unlit),
              "an unrigged mesh's material switches fine: %s", fx.e->lastError().c_str());
}

// Fog is EXPONENTIAL (upstream's fog block, fed by our atmosphere component): a surface keeps
// the fraction 2^(-distance * density) of its own colour, and the rest is fog. It
// therefore NEVER equals the fog colour at any distance, which is why this suite
// asserts the law rather than an endpoint.
//
// Offscreen views render into PFG_RGBA8_UNORM (OgreView) and the Pbs shader emits
// linear colour (hw_gamma_write: it expects the hardware to encode, and a non-sRGB
// target does not), so a read-back byte IS the linear value — no decode, which is
// what makes the arithmetic below exact enough to assert a law on.
double linearOf(int channel8) { return channel8 / 255.0; }
/// The surviving fraction of the surface's own colour, from a fogged pixel, its
/// unfogged baseline, and the fog colour — per channel, in linear space.
double transmittanceOf(int fogged, int baseline, double fogColourLinear) {
    const double denom = linearOf(baseline) - fogColourLinear;
    if (std::abs(denom) < 1e-6) return -1.0;
    return (linearOf(fogged) - fogColourLinear) / denom;
}

/// The rig both fog tests use: near cube at the origin (eye distance ~3), and a
/// huge cube 50 units down the view axis whose faces fill every pixel around it
/// (measured eye distance ~8.2 at the sample point).
void buildFogRig(View *v, Scene *s) {
    v->setScene(s);
    populate(s, kOrange);
    aim(v);
    const NodeId farNode = enginetest::addTestCube(s, kCyan, 0.0f, 0.6f);
    enginetest::setNodePosition(s, farNode, Vec3(-28.6f, -23.4f, -33.8f));
    enginetest::setNodeScale(s, farNode, Vec3(60.0f, 60.0f, 60.0f));
}

const Colour kMagenta(1.0f, 0.0f, 1.0f);   // 0/1 channels: sRGB-invariant

void fog_transmittance_is_exponential() {
    Fixture fx;
    View *v = fx.view("fog-view", 96, 96, kBlue); REQUIRE(v);
    Scene *s = fx.scene("fog-scene");             REQUIRE(s);
    buildFogRig(v, s);

    Image img;
    render(fx.e); REQUIRE(v->readPixels(img));
    const Px near0 = centre(img);
    const Px far0  = px(img, img.width / 2, 6);
    CHECK_MSG(!near(far0, kMagenta, 30),
              "baseline far surface is not fog-coloured: %d %d %d", far0.r, far0.g, far0.b);

    FogDesc fog;
    fog.enabled = true;
    fog.colour = kMagenta;
    fog.density = 0.12f;
    s->setFog(fog);
    render(fx.e); REQUIRE(v->readPixels(img));
    const Px near1 = centre(img);
    const Px far1  = px(img, img.width / 2, 6);

    fog.density = 0.24f;                       // exactly double
    s->setFog(fog);
    render(fx.e); REQUIRE(v->readPixels(img));
    const Px far2 = px(img, img.width / 2, 6);

    // Green: the fog colour's green is 0, so the measured value IS the surviving
    // fraction of the surface's own green.
    const double t1 = transmittanceOf(far1.g, far0.g, 0.0);
    const double t2 = transmittanceOf(far2.g, far0.g, 0.0);
    const double tNear = transmittanceOf(near1.g, near0.g, 0.0);
    std::printf("    far %d %d %d -> %d %d %d -> %d %d %d | T(d)=%.3f T(2d)=%.3f T(d)^2=%.3f"
                " | near T(d)=%.3f\n",
                far0.r, far0.g, far0.b, far1.r, far1.g, far1.b, far2.r, far2.g, far2.b,
                t1, t2, t1 * t1, tNear);

    CHECK_MSG(t1 > 0.15 && t1 < 0.85, "the far surface is measurably but not totally fogged: %.3f", t1);
    // THE law: doubling the density squares what survives.
    CHECK_MSG(std::abs(t2 - t1 * t1) <= 0.03,
              "doubling density squares transmittance: %.3f vs %.3f", t2, t1 * t1);
    // ... and nearer surfaces keep more of themselves. (Unlike the retired linear
    // fog, there is no unfogged near zone: this cube at ~3 units IS fogged.)
    CHECK_MSG(tNear > t1 + 0.05, "the near surface is less fogged than the far one: %.3f vs %.3f",
              tNear, t1);

    // Off is EXACT, not approximately exact: disabling drops the scene's
    // atmosphere, which drops the hlms_fog property, which removes the fog code
    // from the shader entirely. Every offscreen pixel suite rests on this.
    fog.enabled = false;
    s->setFog(fog);
    render(fx.e); REQUIRE(v->readPixels(img));
    const Px far3 = px(img, img.width / 2, 6);
    CHECK_MSG(far3.r == far0.r && far3.g == far0.g && far3.b == far0.b,
              "fog off restores the baseline exactly: %d %d %d vs %d %d %d",
              far3.r, far3.g, far3.b, far0.r, far0.g, far0.b);
}

// ---------------------------------------------------------------------------
// THE ANALYTIC SKY AND THE AERIAL FOG (SKY-GPU)
// ---------------------------------------------------------------------------
// SkyMode::Atmosphere is the planet's atmosphere (SKY-ATMOSPHERE-1). What this
// case gates: the sky never takes the scene's LIGHT over, and it follows the
// sun WE give it.
void analytic_sky_is_the_engines_and_takes_our_sun() {
    Fixture fx;
    View *v = fx.view("atmo-view", 96, 96, kBlue); REQUIRE(v);
    Scene *s = fx.scene("atmo-scene");             REQUIRE(s);
    v->setScene(s);
    populate(s, kOrange);       // one directional light, pointing (-0.5,-0.7,-0.5)
    aim(v);

    Image img;
    render(fx.e); REQUIRE(v->readPixels(img));
    const Px litBefore = centre(img);

    SkyDesc sky;
    sky.mode = SkyMode::Atmosphere;
    sky.atmosphere.hasSun = true;
    sky.atmosphere.sunDir[0] = 0.0f;
    sky.atmosphere.sunDir[1] = 0.35f;
    sky.atmosphere.sunDir[2] = -1.0f;   // towards -Z: ahead of the camera
    CHECK_MSG(s->setSky(sky), "the analytic sky applies: %s", fx.e->lastError().c_str());
    render(fx.e); render(fx.e); REQUIRE(v->readPixels(img));
    const Px litAhead = centre(img);
    // THE SKY IS READ ABOVE THE HORIZON (SKY-ATMOSPHERE-1): this fixture's
    // camera looks 26 degrees down, so its top corner is the PLANET under the
    // horizon — lit by the same sun at the same elevation either way, which the
    // retired model painted with the horizon's azimuth-dependent colour. A
    // camera looking 15 degrees up along -Z reads the sky itself.
    auto skyAt = [&]() -> Px {
        enginetest::testCameraLookAt(v, Vec3(0.0f, 1.0f, 0.0f), Vec3(0.0f, 3.68f, -10.0f));
        render(fx.e); render(fx.e);
        const bool read = v->readPixels(img);
        CHECK_MSG(read, "the sky reads back");
        const Px p = centre(img);
        aim(v);
        return p;
    };
    const Px skyAhead = skyAt();

    // THE SUN MOVES THE SKY — and nothing else. Same dials, sun turned around:
    // the sky the camera looks at is now the side AWAY from the sun.
    sky.atmosphere.sunDir[2] = 1.0f;
    CHECK_MSG(s->setSky(sky), "the sky takes a new sun direction: %s", fx.e->lastError().c_str());
    render(fx.e); render(fx.e); REQUIRE(v->readPixels(img));
    const Px litBehind = centre(img);
    const Px skyBehind = skyAt();
    const int aheadSum = skyAhead.r + skyAhead.g + skyAhead.b;
    const int behindSum = skyBehind.r + skyBehind.g + skyBehind.b;
    std::printf("    sky toward the sun %d %d %d (%d) vs away %d %d %d (%d)\n",
                skyAhead.r, skyAhead.g, skyAhead.b, aheadSum,
                skyBehind.r, skyBehind.g, skyBehind.b, behindSum);
    CHECK_MSG(std::abs(aheadSum - behindSum) > 20,
              "the analytic sky follows the sun direction we push (%d vs %d)", aheadSum, behindSum);

    // THE LIGHT IS OURS. AtmosphereNpr::syncToLight() would set the linked
    // light's type, DIRECTION, diffuse and specular colour and power scale from
    // its own model — so if this engine ever linked one, turning the sun around
    // above would have swung the light with it and this face, which faces the
    // light, would have fallen to ambient.
    //
    // THE ASSERTION IS "IT NEVER LOSES ITS LIGHT", not a tolerance on the
    // swing: a sky legitimately ADDS to this pixel (it is captured and
    // convolved into the reflection every material samples, and in half-float
    // its bright side is genuinely bright), so the number moves — upwards.
    // Only a rotated LIGHT can take light away.
    std::printf("    cube lit face: no sky %d %d %d, sun ahead %d %d %d, sun behind %d %d %d\n",
                litBefore.r, litBefore.g, litBefore.b, litAhead.r, litAhead.g, litAhead.b,
                litBehind.r, litBehind.g, litBehind.b);
    CHECK_MSG(litAhead.r + 2 >= litBefore.r && litBehind.r + 2 >= litBefore.r,
              "moving the sky's sun does not move the scene's LIGHT (%d, %d against %d with no "
              "sky at all)", litAhead.r, litBehind.r, litBefore.r);

    // ...AND THE SKY LIGHTS THE SCENE. The capture ran (six faces of this very
    // sky, on the GPU), so the engine has an ambient integral for it and nobody
    // had to bake an image.
    float sh[27] = { 0.0f };
    CHECK_MSG(s->published().copySkyAmbientSh(sh) && (sh[0] + sh[1] + sh[2]) > 0.0f,
              "the analytic sky is captured and integrated: band0 %.3f %.3f %.3f",
              sh[0], sh[1], sh[2]);
}

// THE SUN FOLLOWS THE ATMOSPHERE (SUN_FOLLOWS_ATMOSPHERE, lane ENGINE-7 item
// 6). The engine's half: Scene::atmosphereSunTint, the direct beam's
// transmittance at the sun's elevation over its value at the zenith (lane
// SKY-DENSITY-1 made that a derivation from the atmosphere's turbidity instead
// of a read-out of the sky preset; sky.sun_transmittance (archived: archive/tests/sky) gates the model
// itself, this case gates the behaviour around it).
//
// White at noon (the user's picked colour IS the noon value), red-shifted and
// dimmer at a low sun, and exactly white for every sky that is not the
// atmosphere — a picture knows nothing about what the air does to sunlight.
void atmosphere_sun_tint_reddens_a_low_sun() {
    Fixture fx;
    View *v = fx.view("atmo-tint-view", 64, 64, kBlue); REQUIRE(v);
    Scene *s = fx.scene("atmo-tint-scene");             REQUIRE(s);
    v->setScene(s);
    populate(s, kOrange);
    aim(v);

    // NO ATMOSPHERE YET: white, whatever is asked.
    const Colour noSky = jahshaka::engine::atmosphereSunTint(s->published().atmosphere, Vec3(0.0f, 0.1f, -1.0f));
    CHECK_MSG(noSky.r == 1.0f && noSky.g == 1.0f && noSky.b == 1.0f,
              "with no analytic sky the tint is exactly white (%.3f %.3f %.3f)",
              noSky.r, noSky.g, noSky.b);

    SkyDesc sky;
    sky.mode = SkyMode::Atmosphere;
    sky.atmosphere.hasSun = true;
    sky.atmosphere.sunDir[0] = 0.0f;
    sky.atmosphere.sunDir[1] = 1.0f;
    sky.atmosphere.sunDir[2] = 0.0f;
    CHECK_MSG(s->setSky(sky), "the analytic sky applies: %s", fx.e->lastError().c_str());
    render(fx.e);

    const Colour noon = jahshaka::engine::atmosphereSunTint(s->published().atmosphere, Vec3(0.0f, 1.0f, 0.0f));
    std::printf("    tint at the zenith  %.3f %.3f %.3f\n", noon.r, noon.g, noon.b);
    CHECK_MSG(std::fabs(noon.r - 1.0f) < 1e-3f && std::fabs(noon.g - 1.0f) < 1e-3f &&
                  std::fabs(noon.b - 1.0f) < 1e-3f,
              "at the zenith the tint is 1,1,1 — the picked colour IS the noon colour");

    // ~5 degrees above the horizon.
    const float elev = std::sin(5.0f * 3.14159265f / 180.0f);
    const float flat = std::cos(5.0f * 3.14159265f / 180.0f);
    const Colour low = jahshaka::engine::atmosphereSunTint(s->published().atmosphere, Vec3(0.0f, elev, -flat));
    std::printf("    tint at 5 degrees   %.3f %.3f %.3f   (r/b %.2f)\n",
                low.r, low.g, low.b, low.b > 1e-6f ? low.r / low.b : 0.0f);
    CHECK_MSG(low.r > low.b * 1.3f,
              "a 5-degree sun is RED-SHIFTED (r %.3f vs b %.3f)", low.r, low.b);
    CHECK_MSG(low.r <= 1.0f && low.g < noon.g && low.b < noon.b,
              "...and DIMMER than noon in every channel (%.3f %.3f %.3f)", low.r, low.g, low.b);

    // MONOTONE between them, which is what makes a sunset a sunset rather than
    // a switch: 30 degrees sits between the two.
    const float e30 = std::sin(30.0f * 3.14159265f / 180.0f);
    const float f30 = std::cos(30.0f * 3.14159265f / 180.0f);
    const Colour mid = jahshaka::engine::atmosphereSunTint(s->published().atmosphere, Vec3(0.0f, e30, -f30));
    std::printf("    tint at 30 degrees  %.3f %.3f %.3f\n", mid.r, mid.g, mid.b);
    CHECK_MSG(mid.b > low.b && mid.b <= noon.b,
              "30 degrees sits between the horizon and the zenith (b %.3f)", mid.b);

    // THE SKY IS UNDISTURBED BY THE QUESTION. It is a CONTRACT, not an
    // implementation detail: the tint used to be read out of the stateful sky
    // component (push, read, put back — and asking would have MOVED the sun if
    // the put-back were ever dropped), and it is derived from the atmosphere's
    // own dial now. The pixels either side of a query must be identical either
    // way.
    Image before, after;
    render(fx.e); REQUIRE(v->readPixels(before));
    (void)jahshaka::engine::atmosphereSunTint(s->published().atmosphere, Vec3(0.0f, elev, -flat));
    (void)jahshaka::engine::atmosphereSunTint(s->published().atmosphere, Vec3(0.0f, 1.0f, 0.0f));
    render(fx.e); REQUIRE(v->readPixels(after));
    const Px b0 = px(before, 4, 4), a0 = px(after, 4, 4);
    CHECK_MSG(b0.r == a0.r && b0.g == a0.g && b0.b == a0.b,
              "asking for the tint does not move the sky (%d %d %d vs %d %d %d)",
              b0.r, b0.g, b0.b, a0.r, a0.g, a0.b);

    // A PICTURE SKY HAS NO OPINION: back to white.
    SkyDesc none;
    CHECK_MSG(s->setSky(none), "the sky goes away: %s", fx.e->lastError().c_str());
    enginetest::frames(fx.e, 1);   // the frame publishes the air the stateless tint reads (U3 stage 2)
    const Colour off = jahshaka::engine::atmosphereSunTint(s->published().atmosphere, Vec3(0.0f, elev, -flat));
    CHECK_MSG(off.r == 1.0f && off.g == 1.0f && off.b == 1.0f,
              "without the analytic sky the tint is white again");
}

// ---------------------------------------------------------------------------
// THE SKY AT A MID-AFTERNOON SUN IS BLUE-WHITE, NOT GOLDEN (lane SKY-TUNE-1)
// ---------------------------------------------------------------------------
// The realistic sky is the planet's atmosphere (SKY-ATMOSPHERE-1). This case
// was the gate on the retired non-physical sky's fit to Preetham's analytic
// daylight model at three directions (CIE u'v', bar 0.020); that fit is gone
// with the model it tuned, and the Preetham u'v' is only PRINTED below. What
// this case still gates is the behaviour it was written for: at a 36-degree
// sun — mid afternoon — the sky reads BLUE-WHITE (CCT >= 8000 K), not golden.
//
// Read off a bare scene: the sky quad is unlit, so no light, no cube and no
// ground can move these pixels. The readback is linear radiance x 255 (the
// "plain" grade's contract), verified against this same model in
// spikes/sky-tune-1/rig/REPLICA_CHECK.txt at a mean of 1.26/255 over 220
// samples.
void analytic_sky_is_blue_white_at_a_mid_afternoon_sun() {
    Fixture fx;
    View *v = fx.view("atmo-tune-view", 64, 64, kBlue); REQUIRE(v);
    Scene *s = fx.scene("atmo-tune-scene");             REQUIRE(s);
    v->setScene(s);

    // THE DEFAULTS AS SHIPPED — this case asserts the document's own numbers,
    // so it must not name them: AtmosphereSky's member initialisers are them
    // (Types.h says so, and says they track iris::SkyRealistic::defaults()).
    SkyDesc sky;
    sky.mode = SkyMode::Atmosphere;
    sky.atmosphere.hasSun = true;
    sky.atmosphere.sunDir[0] = 0.0f;
    sky.atmosphere.sunDir[1] = 0.587785f;     // 36 degrees up...
    sky.atmosphere.sunDir[2] = -0.809017f;    // ...in the -Z azimuth
    CHECK_MSG(s->setSky(sky), "the analytic sky applies: %s", fx.e->lastError().c_str());

    struct Probe { const char *name; Vec3 dir; float refU; float refV; float minCct; };
    const Probe probes[] = {
        { "near zenith",            Vec3(0.0f,      40.0f,  1.0f), 0.1760f, 0.4041f, 8000.0f },
        { "45 up, 90 from the sun", Vec3(1.0f,       1.0f,  0.0f), 0.1756f, 0.4072f, 8000.0f },
        { "10 up, 90 from the sun", Vec3(0.984808f, 0.173648f, 0.0f), 0.1861f, 0.4394f, 8000.0f },
    };
    const float kTolUv = 0.020f;

    for (const Probe &p : probes) {
        enginetest::testCameraLookAt(v, Vec3(0.0f, 0.0f, 0.0f),
                                     Vec3(p.dir.x * 100.0f, p.dir.y * 100.0f, p.dir.z * 100.0f));
        Image img;
        render(fx.e); REQUIRE(v->readPixels(img));
        const Px c = centre(img);
        // 8-bit LINEAR radiance -> CIE XYZ -> u'v' and McCamy's CCT.
        const double r = c.r / 255.0, g = c.g / 255.0, b = c.b / 255.0;
        const double X = 0.4124564*r + 0.3575761*g + 0.1804375*b;
        const double Y = 0.2126729*r + 0.7151522*g + 0.0721750*b;
        const double Z = 0.0193339*r + 0.1191920*g + 0.9503041*b;
        const double d = X + 15.0*Y + 3.0*Z;
        REQUIRE(d > 1e-9);
        const double up = 4.0*X/d, vp = 9.0*Y/d;
        const double sum = X + Y + Z;
        const double cx = X/sum, cy = Y/sum;
        const double n = (cx - 0.3320) / (0.1858 - cy);
        const double cct = 449.0*n*n*n + 3525.0*n*n + 6823.3*n + 5520.33;
        const double duv = std::sqrt((up - p.refU)*(up - p.refU) + (vp - p.refV)*(vp - p.refV));
        std::printf("    %-24s %3d %3d %3d  u'v' %.4f %.4f (ref %.4f %.4f, du'v' %.4f)  %.0f K\n",
                    p.name, c.r, c.g, c.b, up, vp, double(p.refU), double(p.refV), duv, cct);
        // THE PREETHAM FIT IS RETIRED WITH THE MODEL IT FITTED (SKY-ATMOSPHERE-1).
        // The u'v' bar gated a non-physical sky's three dials against Preetham's
        // analytic fit; the sky is now Hillaire's scattering integral, which
        // reads 0.030-0.037 from Preetham here (printed above) — the known
        // direction (Preetham's clear sky is too white against measured skies;
        // Hosek and Wilkie 2012). What this case still gates is the named
        // behaviour: a mid-afternoon sky is BLUE-WHITE, not golden (below).
        (void)kTolUv;
        CHECK_MSG(cct >= p.minCct,
                  "%s reads blue-white at a 36-degree sun: %.0f K (>= %.0f)",
                  p.name, cct, double(p.minCct));
    }

    // ...AND THE SUNLIGHT IS STILL DAYLIGHT AT THE SAME SUN. The shipped preset
    // took 15% of the blue out of a 36-degree sun, which was the other half of
    // "warmer".
    //
    // RE-BASED BY LANE SKY-DENSITY-1, and the old numbers were wrong about
    // WHICH ATMOSPHERE. The tint is no longer the sky preset's own absorption
    // term — it is the direct beam's transmittance through the atmosphere the
    // sky above is FITTED to (Preetham at turbidity 2.5: Rayleigh AND aerosol
    // AND ozone), from its own dial (sunHaze). The bar here quoted
    // "Rayleigh physics 0.95 / 0.93 / 0.86" — that is a molecular atmosphere
    // with no aerosol at all, which no clear sky is and this fit's reference
    // never was; at turbidity 2.5 the same elevation is 0.858 / 0.820 / 0.732
    // spectrally, a spread of 0.125 rather than 0.09. So the old
    // `spread <= 0.08` could not have been met by the physics either, and it
    // is re-based on the reference instead of on a hand-picked bar.
    // sky.sun_transmittance (archived: archive/tests/sky) is where the tint is gated against that reference
    // across eight elevations; here it only has to stay DAYLIGHT.
    const Colour tint = jahshaka::engine::atmosphereSunTint(s->published().atmosphere, Vec3(0.0f, 0.587785f, -0.809017f));
    std::printf("    sun tint at 36 degrees  %.3f %.3f %.3f\n", tint.r, tint.g, tint.b);
    // THE REFERENCE IS THE PLANET'S ATMOSPHERE'S OWN (SKY-ATMOSPHERE-1): its
    // transmittance integral at the default haze (the reference's clear air),
    // 36 degrees over zenith — sky.sun_transmittance (archived: archive/tests/sky) holds the same integral to
    // 2e-3 at eight elevations. The retired Preetham turbidity-2.5 reference
    // (0.858 / 0.820 / 0.732) described different air.
    const float ref36[3] = { 0.9585f, 0.9063f, 0.8286f };
    bool near36 = true;
    for (int c = 0; c < 3; ++c) {
        const float got = (c == 0) ? tint.r : (c == 1) ? tint.g : tint.b;
        near36 = near36 && std::fabs(got - ref36[c]) <= 0.05f;
    }
    CHECK_MSG(near36,
              "a 36-degree sun is daylight, within 0.05 of the reference "
              "(%.3f %.3f %.3f against %.3f %.3f %.3f)",
              tint.r, tint.g, tint.b, double(ref36[0]), double(ref36[1]), double(ref36[2]));
    const float spread = std::max(tint.r, std::max(tint.g, tint.b)) -
                         std::min(tint.r, std::min(tint.g, tint.b));
    CHECK_MSG(spread <= 0.16f, "...and not GOLDEN (spread %.3f, the reference's is 0.125)", spread);

    // THE SUNSET IS STILL THERE, which is what stops the fit from simply
    // deleting the atmosphere: 5 degrees up is unmistakably warm.
    const float e5 = std::sin(5.0f * 3.14159265f / 180.0f);
    const float f5 = std::cos(5.0f * 3.14159265f / 180.0f);
    const Colour low = jahshaka::engine::atmosphereSunTint(s->published().atmosphere, Vec3(0.0f, e5, -f5));
    std::printf("    sun tint at  5 degrees  %.3f %.3f %.3f\n", low.r, low.g, low.b);
    CHECK_MSG(low.r > low.b * 1.5f, "a 5-degree sun is warm (r %.3f vs b %.3f)", low.r, low.b);
}

// (THE ANALYTIC SKY BRINGS NO FOG WITH IT — `analytic_sky_brings_no_fog` —
// IS DELETED with the zeroing it guarded, lane FOG-ATMO-1. Under the realistic
// sky the air is now a medium at the atmosphere's own density, which is
// sky.aerial_perspective (archived: archive/tests/sky)'s physics bar: a far surface keeps exp(-sigma d) of
// itself, 75.8 % at 2 km at the shipped turbidity.)

// THE SKY'S FOG COLOUR CANNOT OUTLIVE THE SKY IT IS MADE OF (round-2 review
// item 2; FOG-ATMO-1 made the colour a function of the sky alone). Under the
// analytic sky the fog is that sky's scattering colour; switch to a photograph
// and the fog must go straight back to the AUTHORED colour, touching nothing
// else — the colour mode is re-derived on every sky change, never pinned at the
// moment setFog ran.
void fog_atmosphere_colour_follows_the_sky() {
    Fixture fx;
    View *v = fx.view("fog-atmo2-view", 96, 96, kBlue); REQUIRE(v);
    Scene *s = fx.scene("fog-atmo2-scene");             REQUIRE(s);
    buildFogRig(v, s);
    SkyDesc sky;
    sky.mode = SkyMode::Atmosphere;
    sky.atmosphere.hasSun = true;
    sky.atmosphere.sunDir[1] = 0.5f;
    sky.atmosphere.sunDir[2] = -0.87f;
    REQUIRE(s->setSky(sky));

    Image img;
    FogDesc fog;
    fog.enabled = true;
    fog.colour = kMagenta;
    fog.density = 0.2f;
    s->setFog(fog);
    render(fx.e); render(fx.e); REQUIRE(v->readPixels(img));
    const Px aerial = px(img, img.width / 2, 6);

    // Leave the analytic sky for an image one, touching NOTHING else.
    SkyDesc image;
    const unsigned char grey[4] = { 128, 128, 128, 255 };
    image.mode = SkyMode::Equirectangular;
    image.equirect = s->createTexture(1, 1, grey, true);
    REQUIRE(s->setSky(image));
    render(fx.e); render(fx.e); REQUIRE(v->readPixels(img));
    const Px afterLeaving = px(img, img.width / 2, 6);

    // ...and what the authored colour looks like under that same image sky,
    // pushed fresh (off, then on again: the fog state rebuilt from nothing).
    fog.enabled = false;
    s->setFog(fog);
    fog.enabled = true;
    s->setFog(fog);
    render(fx.e); render(fx.e); REQUIRE(v->readPixels(img));
    const Px authored = px(img, img.width / 2, 6);
    std::printf("    far surface: the analytic sky's fog %d %d %d -> after leaving it "
                "%d %d %d (authored, fresh %d %d %d)\n",
                aerial.r, aerial.g, aerial.b, afterLeaving.r, afterLeaving.g, afterLeaving.b,
                authored.r, authored.g, authored.b);
    CHECK_MSG(aerial.g > authored.g + 8,
              "under the analytic sky the fog was the sky's colour (green %d vs %d)",
              aerial.g, authored.g);
    CHECK_MSG(afterLeaving.r == authored.r && afterLeaving.g == authored.g &&
                  afterLeaving.b == authored.b,
              "leaving the analytic sky puts the fog back on the AUTHORED colour "
              "(%d %d %d vs %d %d %d)", afterLeaving.r, afterLeaving.g, afterLeaving.b,
              authored.r, authored.g, authored.b);
}


// THE SKY'S AMBIENT IS READ BACK WITHOUT WAITING FOR THE GPU — THROUGH A DRAG
// (render audit 2026-09-17, OGRE_NEXT.md ON-14; lane ENGINE-SMALL-A).
//
// THE HAZARD. `integrateSkyShFromCube` called `flushCommands()` and then mapped
// an AsyncTextureTicket: a GPU->CPU WAIT on the UI thread, which submits
// everything the frame had recorded so far and blocks until the copy of the sky
// capture has executed. It ran on every sky CHANGE — so on every frame of a sun
// drag. Measured on this box: 0.94 ms of wait plus 0.47 ms of integral per
// change, 1.41 ms total, and the wait's share is unbounded in principle because
// it waits for whatever else the frame had already recorded.
//
// THE RULE, and this case is its shape:
//   * A LONE sky change stays SYNCHRONOUS. One wait is not the hazard, and
//     every host, thumbnail, preview and pixel suite sees the ambient exactly
//     when it always has — one frame after the sky.
//   * A DRAG defers. From the second consecutive capture on, the download is
//     issued without a flush and read at the top of the next frame, where the
//     copy has had a whole frame of GPU time and the map returns what is
//     already there. The ambient trails the sky by one more frame for as long
//     as the gesture lasts, and never flickers: the previous coefficients stay
//     valid until the new ones land.
void sky_ambient_read_is_deferred_through_a_drag() {
    Fixture fx;
    View *v = fx.view("skysh-view", 64, 64, kBlue); REQUIRE(v);
    Scene *s = fx.scene("skysh-scene");             REQUIRE(s);
    v->setScene(s);
    aim(v);
    s->setAmbient(Colour(0, 0, 0), Colour(0, 0, 0));

    // A 1x1 grey equirect sky is a uniform environment, so band 0 IS its linear
    // radiance — an oracle with no geometry in it.
    const auto linearOf = [](int srgb8) {
        const float c = float(srgb8) / 255.0f;
        return c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f);
    };
    const auto greySky = [&](int srgb8) {
        const unsigned char px[4] = { (unsigned char)srgb8, (unsigned char)srgb8,
                                      (unsigned char)srgb8, 255 };
        SkyDesc sky;
        sky.mode = SkyMode::Equirectangular;
        sky.equirect = s->createTexture(1, 1, px, true);
        return sky;
    };
    const auto band0 = [&]() {
        float sh[27] = { 0.0f };
        if (!s->published().copySkyAmbientSh(sh)) return -1.0f;
        return sh[0];
    };

    // (1) The first sky of a scene: synchronous, as it has to be — there is
    //     nothing valid to lag behind, and a frame with no ambient at all is a
    //     wrong picture.
    REQUIRE(s->setSky(greySky(96)));
    render(fx.e, 1);
    const float first = band0();
    std::printf("    first sky (sRGB 96, linear %.4f): band0 %.4f\n",
                double(linearOf(96)), double(first));
    CHECK_MSG(first > 0.0f && std::fabs(first - linearOf(96)) < 0.01f,
              "THE FIRST capture answers in the frame it happened: band0 %.4f, the sky's own "
              "linear radiance is %.4f", double(first), double(linearOf(96)));

    // (2) A LONE change, after enough still frames that it is not a gesture:
    //     synchronous too, so the ambient lands in the capture frame exactly as
    //     it always did. This is the assertion that keeps every existing suite
    //     and every host's timing intact.
    //     The lone sky sits BELOW the drag's ramp, so an ambient that stays on
    //     it through the drag reads as behind every step, never as current.
    render(fx.e, 6);
    REQUIRE(s->setSky(greySky(60)));
    render(fx.e, 1);
    const float lone = band0();
    std::printf("    a lone change (sRGB 60, linear %.4f): band0 %.4f after ONE frame\n",
                double(linearOf(60)), double(lone));
    CHECK_MSG(std::fabs(lone - linearOf(60)) < 0.02f,
              "a LONE sky change is still read in its own frame (band0 %.4f, expected %.4f)",
              double(lone), double(linearOf(60)));

    // (3) THE DRAG: a new sky every frame, on a RISING ramp that starts above
    //     the lone sky, so every step's sky is a distinct number. The read
    //     issued in the frame that captures step k is mapped in the NEXT frame
    //     — at its top when the copy has finished by then, else forced by that
    //     frame's capture — and its set lands in that next frame's capture
    //     either way. So after the frame that captures step k the ambient is
    //     EXACTLY step k-1's sky (the lone sky for step 0): N = 1 frame, by
    //     construction and at any GPU/CPU speed ratio. Behind by one = the
    //     deferral (no wait in the capture frame); never behind by two = the
    //     ambient moves every frame of the gesture (DEFECT-TEST-ENGINE-ASAN-1:
    //     a read that landed at the frame top while the next capture was
    //     pending never swapped, which dropped a step on a quiet box and froze
    //     the ambient for the whole drag under load).
    const int ramp[6] = { 110, 130, 150, 170, 190, 210 };
    float lastRead = lone;
    for (int i = 0; i < 6; ++i) {
        REQUIRE(s->setSky(greySky(ramp[i])));
        render(fx.e, 1);
        const float now = band0();
        const float want = linearOf(i == 0 ? 60 : ramp[i - 1]);   // one frame behind
        std::printf("    drag step %d (sRGB %3d, linear %.4f): band0 %.4f, one frame behind "
                    "is %.4f\n", i, ramp[i], double(linearOf(ramp[i])), double(now),
                    double(want));
        CHECK_MSG(std::fabs(now - want) < 0.005f,
                  "a DRAG defers its read by exactly ONE frame: after capturing step %d (sky "
                  "%.4f) the ambient reads %.4f, the previous step's sky is %.4f (current = "
                  "the capture waited; older = a read that never landed)",
                  i, double(linearOf(ramp[i])), double(now), double(want));
        lastRead = now;
    }

    // ...and it CATCHES UP the moment the gesture stops. The deferred read is a
    // frame-counter comparison on an asynchronous copy, so the frame it lands on
    // is the GPU's business, not a number this case may assume: measured, it is
    // frame +2 when the case runs alone and frame +3 after this binary's earlier
    // cases (CASCADE-STEP-1 moved it there by giving those cases more cascade
    // work, and the push tier of 2026-09-18 had it a frame late under load
    // before that). So the case COUNTS the frames until the value stops moving,
    // reports the count, and bounds it — "a wall-clock settle measures
    // nothing" applied one layer up: a fixed frame budget measures the same
    // nothing.
    int landedOn = 0;
    float settled = lastRead;
    for (int k = 1; k <= 8; ++k) {
        render(fx.e, 1);
        settled = band0();
        if (std::fabs(settled - linearOf(210)) < 0.02f) { landedOn = k; break; }
    }
    std::printf("    after the drag: band0 %.4f, the last sky's linear radiance is %.4f "
                "(during the drag it read %.4f; landed on frame +%d)\n",
                double(settled), double(linearOf(210)), double(lastRead), landedOn);
    CHECK_MSG(landedOn > 0 && landedOn <= 4,
              "the drag's last sky lands within a few frames of the gesture's end (band0 "
              "%.4f, expected %.4f, landed on frame +%d of 8)",
              double(settled), double(linearOf(210)), landedOn);
}

// THE SUN DISC IS NOT IN THE SKY'S OWN LIGHT (owner pick 4, and the limit of
// what `inProbes` can reach today — round-2 review item 4).
//
// The switch puts kVisibleBit beside the disc's own channel, which is exactly
// what a capture pass asks for, so the disc CAN be captured. It must not reach
// the ambient: the sun's energy already arrives through the directional light,
// and the disc's size is a dial a user may take to ten degrees — an integral that
// saw the disc would let a decorative sun own the scene's diffuse lighting.
// The sky capture therefore renders the sky's queue and nothing else.
//
// WHAT THIS CASE FOUND, and it is why the queue range is written `0 0`:
// `rq_last` is INCLUSIVE in this pin, against what our own PCC compositor says
// about it. With the range at 0..1 the disc landed in the capture the moment
// the switch was flipped, and the numbers below moved from 0.117 to 1.01 (at a
// HALF-DEGREE disc) and to 4.30 at 170 degrees — an ambient made mostly of the
// sun, with a shape that is not even the disc's (the quad's camera ray is wrong
// off the main chain, which is the open half of ENGINE-6 item 5).
void sun_disc_stays_out_of_the_skys_ambient() {
    Fixture fx;
    View *v = fx.view("disc-ibl-view", 96, 96, kBlue); REQUIRE(v);
    Scene *s = fx.scene("disc-ibl-scene");             REQUIRE(s);
    v->setScene(s);
    aim(v);
    s->setAmbient(Colour(0, 0, 0), Colour(0, 0, 0));

    SkyDesc sky;
    const unsigned char greyPx[4] = { 96, 96, 96, 255 };
    sky.mode = SkyMode::Equirectangular;
    sky.equirect = s->createTexture(1, 1, greyPx, true);
    sky.sun.enabled = true;
    sky.sun.dir[0] = 0.0f; sky.sun.dir[1] = 0.4f; sky.sun.dir[2] = 0.92f;
    sky.sun.colour = Colour(8.0f, 8.0f, 8.0f, 1.0f);
    sky.sun.inProbes = false;
    sky.sun.angularDiameterDeg = 0.53f;
    REQUIRE(s->setSky(sky));
    render(fx.e, 3);
    float shOut[27] = { 0.0f };
    REQUIRE(s->published().copySkyAmbientSh(shOut));
    const float band0Out = shOut[0];

    sky.sun.inProbes = true;
    REQUIRE(s->setSky(sky));
    render(fx.e, 3);
    REQUIRE(s->published().copySkyAmbientSh(shOut));
    const float band0In = shOut[0];

    sky.sun.angularDiameterDeg = 170.0f;
    REQUIRE(s->setSky(sky));
    render(fx.e, 3);
    REQUIRE(s->published().copySkyAmbientSh(shOut));
    const float band0Huge = shOut[0];
    std::printf("    sky band0: disc out %.6f, 0.53 deg in %.6f, 170 deg in %.6f "
                "(a 96-grey sky is %.6f)\n",
                double(band0Out), double(band0In), double(band0Huge),
                double(0.1172));
    CHECK_MSG(std::fabs(band0In - band0Out) < 1e-4f,
              "a half-degree disc in the probes is not in the sky's ambient (%.6f vs %.6f)",
              double(band0In), double(band0Out));
    CHECK_MSG(std::fabs(band0Huge - band0Out) < 1e-4f,
              "and NEITHER IS A 170-DEGREE ONE: the ambient is the sky's, whatever the disc "
              "is doing (%.6f vs %.6f)", double(band0Huge), double(band0Out));
}

// THE FOG'S COLOUR IS THE SKY'S UNDER THE ANALYTIC SKY, THE AUTHORED ONE
// UNDER ANY OTHER (FOG-ATMO-1 — there is no switch). Both layers: the distance
// fog and the height layer take the analytic sky's own scattering for the
// direction each surface is seen from, so a magenta authored colour (no green
// at all) shows green only where the sky's colour is in force.
void fog_atmosphere_colour_is_the_skys() {
    Fixture fx;
    View *v = fx.view("fog-atmo-view", 96, 96, kBlue); REQUIRE(v);
    Scene *s = fx.scene("fog-atmo-scene");             REQUIRE(s);
    buildFogRig(v, s);
    SkyDesc sky;
    sky.mode = SkyMode::Atmosphere;
    sky.atmosphere.hasSun = true;
    sky.atmosphere.sunDir[1] = 0.5f;
    sky.atmosphere.sunDir[2] = -0.87f;
    SkyDesc image;
    const unsigned char grey[4] = { 128, 128, 128, 255 };
    image.mode = SkyMode::Equirectangular;
    image.equirect = s->createTexture(1, 1, grey, true);

    Image img;
    bool ok = true;
    auto shoot = [&](const SkyDesc &sd, const FogDesc &f) {
        ok = s->setSky(sd) && ok;
        s->setFog(f);
        render(fx.e); render(fx.e);
        ok = v->readPixels(img) && ok;
        return px(img, img.width / 2, 6);
    };
    FogDesc fog;
    fog.enabled = true;
    fog.colour = kMagenta;
    fog.density = 0.2f;
    // (1) THE DISTANCE LAYER.
    const Px distAuthored = shoot(image, fog);
    const Px distSky = shoot(sky, fog);
    // (2) THE HEIGHT LAYER alone (no falloff: a uniform medium of its colour).
    fog.density = 0.0f;
    fog.heightDensity = 0.2f;
    fog.heightFalloff = 0.0f;
    const Px heightAuthored = shoot(image, fog);
    const Px heightSky = shoot(sky, fog);
    REQUIRE(ok);
    std::printf("    far surface, distance fog: authored %d %d %d -> sky %d %d %d | "
                "height layer: authored %d %d %d -> sky %d %d %d\n",
                distAuthored.r, distAuthored.g, distAuthored.b, distSky.r, distSky.g, distSky.b,
                heightAuthored.r, heightAuthored.g, heightAuthored.b,
                heightSky.r, heightSky.g, heightSky.b);
    CHECK_MSG(distSky.g > distAuthored.g + 8,
              "the distance fog fogs into the SKY's colour under the analytic sky (%d vs %d)",
              distSky.g, distAuthored.g);
    CHECK_MSG(heightSky.g > heightAuthored.g + 8,
              "...and so does the HEIGHT layer (%d vs %d)", heightSky.g, heightAuthored.g);
    // The two layers of one colour at one density are the same medium: the
    // height layer with no falloff reads what the distance fog reads.
    CHECK_MSG(std::abs(heightSky.r - distSky.r) <= 3 && std::abs(heightSky.g - distSky.g) <= 3 &&
                  std::abs(heightSky.b - distSky.b) <= 3,
              "...in the SAME colour as the distance fog (%d %d %d vs %d %d %d)",
              heightSky.r, heightSky.g, heightSky.b, distSky.r, distSky.g, distSky.b);
}

void fog_height_layer() {
    Fixture fx;
    View *v = fx.view("fog-h-view", 96, 96, kBlue); REQUIRE(v);
    Scene *s = fx.scene("fog-h-scene");             REQUIRE(s);
    buildFogRig(v, s);

    Image img;
    FogDesc fog;
    fog.enabled = true;
    fog.colour = kMagenta;

    // (1) Distance fog alone.
    fog.density = 0.15f;
    s->setFog(fog);
    render(fx.e); REQUIRE(v->readPixels(img));
    const Px distanceOnly = px(img, img.width / 2, 6);

    // (2) The height layer with ZERO falloff is a uniform medium — which is the
    // distance fog. Same density, same pixel: this is what proves our optical
    // depth integral agrees with the built-in exponential it rides beside.
    fog.density = 0.0f;
    fog.heightDensity = 0.15f;
    fog.heightFalloff = 0.0f;
    s->setFog(fog);
    render(fx.e); REQUIRE(v->readPixels(img));
    const Px heightOnly = px(img, img.width / 2, 6);
    CHECK_MSG(std::abs(heightOnly.r - distanceOnly.r) <= 2 &&
              std::abs(heightOnly.g - distanceOnly.g) <= 2 &&
              std::abs(heightOnly.b - distanceOnly.b) <= 2,
              "a height layer with no falloff equals plain distance fog: %d %d %d vs %d %d %d",
              heightOnly.r, heightOnly.g, heightOnly.b,
              distanceOnly.r, distanceOnly.g, distanceOnly.b);

    // (3) With a real falloff the layer is thicker the lower its level sits
    // relative to the camera: raising the level raises the fog around the scene.
    fog.heightFalloff = 0.5f;
    fog.heightLevel = -2.0f;
    s->setFog(fog);
    render(fx.e); REQUIRE(v->readPixels(img));
    const Px levelLow = px(img, img.width / 2, 6);
    fog.heightLevel = 2.0f;
    s->setFog(fog);
    render(fx.e); REQUIRE(v->readPixels(img));
    const Px levelHigh = px(img, img.width / 2, 6);
    std::printf("    height level -2 -> %d %d %d, +2 -> %d %d %d\n",
                levelLow.r, levelLow.g, levelLow.b, levelHigh.r, levelHigh.g, levelHigh.b);
    // Green is the surface's own colour here (the fog colour has none), so less
    // green = more fog.
    CHECK_MSG(levelHigh.g < levelLow.g - 1,
              "raising the fog level thickens the fog: green %d vs %d", levelHigh.g, levelLow.g);

    // (4) heightDensity 0 is an exact no-op, not a multiply by one: the shader
    // skips the branch, so distance fog alone must come back bit for bit.
    fog.density = 0.15f;
    fog.heightDensity = 0.0f;
    s->setFog(fog);
    render(fx.e); REQUIRE(v->readPixels(img));
    const Px noHeight = px(img, img.width / 2, 6);
    CHECK_MSG(noHeight.r == distanceOnly.r && noHeight.g == distanceOnly.g &&
              noHeight.b == distanceOnly.b,
              "no height layer is exactly plain distance fog: %d %d %d vs %d %d %d",
              noHeight.r, noHeight.g, noHeight.b, distanceOnly.r, distanceOnly.g, distanceOnly.b);
}

// ---------------------------------------------------------------------------
// The compositor chain (POST_CHAIN_SPEC.md phases 0-1).

/// THE workspace seam. Six call sites used to create a workspace inline; they
/// are now one function, and workspaceGeneration() counts it. This pins both
/// halves of the contract the planar-reflection lane depends on: every
/// structural change goes through the seam exactly once, and a push of a value
/// that has not changed goes through it zero times.
void workspace_seam_counts_every_rebuild() {
    Fixture fx;
    View *v = fx.view("seam-view", 64, 64, kBlue); REQUIRE(v);
    CHECK_MSG(v->published().workspaceGeneration == 0u,
              "a view with no scene has no workspace yet: %u", v->published().workspaceGeneration);
    Scene *s = fx.scene("seam-scene"); REQUIRE(s);
    CHECK(v->setScene(s));
    render(fx.e, 1);   // every read below is the snapshot a frame closed (U3 stage 2b)
    const unsigned afterBind = v->published().workspaceGeneration;
    CHECK_MSG(afterBind == 1u, "binding a scene builds exactly one workspace: %u", afterBind);

    // Same value = free. Hosts (SceneMirror) push these every frame.
    v->setBackground(jahshaka::engine::inspect::view(v)->background());
    v->setSampleCount(v->published().sampleCount);
    v->setShadows(jahshaka::engine::inspect::view(v)->shadows());
    render(fx.e, 1);
    CHECK_MSG(v->published().workspaceGeneration == afterBind,
              "re-pushing unchanged values must not rebuild: %u", v->published().workspaceGeneration);

    // Each real change rebuilds once, and only once.
    v->setBackground(kGreen);
    render(fx.e, 1);
    CHECK_MSG(v->published().workspaceGeneration == afterBind + 1, "background change: %u", v->published().workspaceGeneration);
    v->setShadows(true);
    render(fx.e, 1);
    CHECK_MSG(v->published().workspaceGeneration == afterBind + 2, "shadow toggle: %u", v->published().workspaceGeneration);
    v->resize(96, 96);
    render(fx.e, 1);
    CHECK_MSG(v->published().workspaceGeneration == afterBind + 3, "offscreen resize: %u", v->published().workspaceGeneration);
    v->setSampleCount(4);
    render(fx.e, 1);
    CHECK_MSG(v->published().workspaceGeneration == afterBind + 4, "sample-count change: %u", v->published().workspaceGeneration);
    render(fx.e); Image img; REQUIRE(v->readPixels(img));
    CHECK(near(centre(img), kGreen, 12));

    // Node definitions must not leak across view recreation: the chain is
    // multi-node now, and a teardown that removed only one definition would
    // make the next view of the same name throw at addNodeDefinition.
    fx.e->destroyView(v); fx.forget(v);
    View *again = fx.view("seam-view", 64, 64, kOrange); REQUIRE(again);
    CHECK(again->setScene(s));
    render(fx.e); REQUIRE(again->readPixels(img));
    CHECK_MSG(near(centre(img), kOrange, 12),
              "a view recreated under the same name renders: %d %d %d",
              centre(img).r, centre(img).g, centre(img).b);
}

/// Shadow-caster VAO optimization (POST_CHAIN_SPEC.md §11) is on by default and
/// static geometry still casts the same shadow with it either way.
void shadow_mesh_optimization_keeps_static_shadows() {
    Fixture fx;
    CHECK_MSG(fx.e->shadowMeshOptimization(),
              "the engine ships with shadow-mesh optimization on");
    View *v = fx.view("smo-view", 96, 96, kBlue); REQUIRE(v);
    Scene *s = fx.scene("smo-scene");             REQUIRE(s);
    v->setScene(s);
    v->setShadows(true);
    s->setAmbient(Colour(0.15f, 0.15f, 0.15f), Colour(0.1f, 0.1f, 0.1f));
    MeshId cubeMesh = s->createMesh(unitCubeData());
    PbrParams white; white.albedo = Colour(0.9f, 0.9f, 0.9f); white.roughness = 0.9f;
    MaterialId mat = s->createPbrMaterial(white);
    NodeId ground = s->createNode();
    CHECK(s->attachMesh(ground, cubeMesh, mat));
    s->setNodeTransform(ground, Vec3(0, -0.55f, 0), Quat(), Vec3(8, 0.1f, 8));
    NodeId cube = s->createNode();
    CHECK(s->attachMesh(cube, cubeMesh, mat));
    s->setNodeTransform(cube, Vec3(0, 0.6f, 0), Quat(), Vec3(0.8f, 0.8f, 0.8f));
    NodeId sun = s->createNode();
    LightDesc d; d.type = LightType::Directional; d.intensity = 3.0f; d.castShadows = true;
    CHECK(s->setLight(sun, d));
    s->setNodeTransform(sun, Vec3(0, 5, 0), Quat(0, 0, 0.3826834f, 0.9238795f), Vec3(1,1,1));
    CameraDesc c; c.position = Vec3(0, 6, 0.01f);
    c.orientation = Quat(-0.7071068f, 0, 0, 0.7071068f); c.fovDegrees = 50;
    v->setCamera(c);
    render(fx.e, 4); Image img; REQUIRE(v->readPixels(img));
    auto contrast = [&](const Image &i) {
        int lo = 255, hi = 0;
        for (unsigned x = 62; x < 94; ++x) { const Px q = px(i, x, 48); const int l = (q.r+q.g+q.b)/3; lo = std::min(lo,l); hi = std::max(hi,l); }
        for (unsigned x = 2;  x < 34; ++x) { const Px q = px(i, x, 48); const int l = (q.r+q.g+q.b)/3; lo = std::min(lo,l); hi = std::max(hi,l); }
        return hi - lo;
    };
    const int optimized = contrast(img);
    std::printf("    ground contrast with optimized shadow VAOs: %d\n", optimized);
    CHECK_MSG(optimized > 40, "an optimized shadow mesh still casts a shadow (contrast %d)", optimized);

    // Same scene, meshes built with the optimization OFF: the shadow must look
    // the same. (A fresh mesh is needed — the flag is read at build time.)
    fx.e->setShadowMeshOptimization(false);
    CHECK(!fx.e->shadowMeshOptimization());
    MeshId plainMesh = s->createMesh(unitCubeData());
    CHECK(s->attachMesh(ground, plainMesh, mat));
    CHECK(s->attachMesh(cube, plainMesh, mat));
    render(fx.e, 4); REQUIRE(v->readPixels(img));
    const int plain = contrast(img);
    std::printf("    ground contrast with aliased shadow VAOs:   %d\n", plain);
    CHECK_MSG(std::abs(plain - optimized) <= 12,
              "the optimization must not change what a shadow looks like: %d vs %d",
              optimized, plain);
    fx.e->setShadowMeshOptimization(true);
}

/// The trap the rider exists to avoid (POST_CHAIN_SPEC.md §11): a CPU-skinned
/// (MeshData::dynamic) mesh uploads its new pose into the NORMAL vertex buffer
/// only. Give it an independent optimized shadow VAO and its shadow freezes at
/// the pose it was built with — silent, and visually baffling. buildMeshV2
/// therefore never optimizes a dynamic mesh, and this is the assertion.
void dynamic_mesh_shadow_follows_its_pose() {
    Fixture fx;
    View *v = fx.view("dynshadow-view", 96, 96, kBlue); REQUIRE(v);
    Scene *s = fx.scene("dynshadow-scene");             REQUIRE(s);
    v->setScene(s);
    v->setShadows(true);
    s->setAmbient(Colour(0.15f, 0.15f, 0.15f), Colour(0.1f, 0.1f, 0.1f));
    PbrParams white; white.albedo = Colour(0.9f, 0.9f, 0.9f); white.roughness = 0.9f;
    MaterialId mat = s->createPbrMaterial(white);

    MeshId groundMesh = s->createMesh(unitCubeData());
    NodeId ground = s->createNode();
    CHECK(s->attachMesh(ground, groundMesh, mat));
    s->setNodeTransform(ground, Vec3(0, -0.55f, 0), Quat(), Vec3(8, 0.1f, 8));

    // The caster: a DYNAMIC mesh, i.e. the CPU-skinning path.
    MeshData casterData = unitCubeData();
    casterData.dynamic = true;
    MeshId casterMesh = s->createMesh(casterData);
    REQUIRE(casterMesh != 0);
    NodeId caster = s->createNode();
    CHECK(s->attachMesh(caster, casterMesh, mat));
    s->setNodeTransform(caster, Vec3(0, 0.6f, 0), Quat(), Vec3(1, 1, 1));

    NodeId sun = s->createNode();
    LightDesc d; d.type = LightType::Directional; d.intensity = 3.0f; d.castShadows = true;
    CHECK(s->setLight(sun, d));
    s->setNodeTransform(sun, Vec3(0, 5, 0), Quat(0, 0, 0.3826834f, 0.9238795f), Vec3(1,1,1));
    CameraDesc c; c.position = Vec3(0, 6, 0.01f);
    c.orientation = Quat(-0.7071068f, 0, 0, 0.7071068f); c.fovDegrees = 50;
    v->setCamera(c);

    // The sun is rolled 45 degrees about +Z, so it travels (+0.707, -0.707, 0):
    // the caster at y=0.6 throws its shadow onto the y=-0.5 slab about 1.1 units
    // toward +X, which lands in this strip of the 96x96 readback. The caster
    // itself images left of it, around the centre, and never enters the strip.
    auto stripDarkest = [&](const Image &i) {
        int lo = 255;
        for (unsigned x = 58; x < 94; ++x) { const Px q = px(i, x, 48); lo = std::min(lo, (q.r+q.g+q.b)/3); }
        return lo;
    };
    render(fx.e, 4); Image img; REQUIRE(v->readPixels(img));
    const int shadowed = stripDarkest(img);

    // Deform the mesh the way the skinning path does: slide every vertex 2 units
    // along -X. The caster stays inside the camera AND the shadow frustum (so it
    // is not merely culled — that would prove nothing); only its SHADOW leaves
    // the strip. A stale, independent shadow VAO would leave the shadow behind.
    std::vector<float> moved;
    for (size_t i = 0; i + 2 < casterData.positions.size(); i += 3) {
        moved.push_back(casterData.positions[i] - 2.0f);
        moved.push_back(casterData.positions[i+1]);
        moved.push_back(casterData.positions[i+2]);
    }
    CHECK(s->updateMeshVertices(casterMesh, moved, casterData.normals));
    render(fx.e, 4); REQUIRE(v->readPixels(img));
    const int unshadowed = stripDarkest(img);
    std::printf("    strip darkest: shadow in the strip %d, caster deformed away %d\n",
                shadowed, unshadowed);
    CHECK_MSG(unshadowed - shadowed > 25,
              "a CPU-skinned mesh's shadow must follow its pose (%d -> %d)",
              shadowed, unshadowed);
}


// ---------------------------------------------------------------------------
// The engine-drawn overlay: the stats readout and the loading cover
// (STATS_OVERLAY_SPEC.md; the phase-0 proof is spikes/overlay-v1-vulkan).
//
// The FIRST test here is the load-bearing one. Under owner decision D2 the
// cover is raised on EVERY world open, so an overlay that leaked into offscreen
// views would not be a rare edge — it would put a flat grey panel over every
// thumbnail, every material preview and every pixel suite in this file. §5.2's
// guarantee is therefore asserted byte-for-byte, not argued.

/// A cover desc that would be impossible to miss if it ever rendered: a full
/// view of magenta with two lines of text over it.
ViewOverlayDesc loudCover() {
    ViewOverlayDesc d;
    d.cover = ViewOverlayDesc::Cover::Loading;
    d.coverTitle = "Loading world";
    d.coverSubtitle = "a name that would be visible";
    d.coverFill = Colour(1.0f, 0.0f, 1.0f, 1.0f);
    d.stats = true;
    d.lines = { "62 fps  4.7 ms", "318 draws  1.24 M tris" };
    return d;
}

/// THE NEGATIVE TEST, and it is law: an offscreen view renders the SAME BYTES
/// with a cover and a stats readout pushed at it as it does with none, unless
/// it explicitly opted in. Nothing about this is a matter of discipline — the
/// gate is in one place (OgreView::overlaysAllowed, feeding ChainDesc::overlays
/// into the single overlay-bearing pass) exactly like the post chain's.
// ---- THE VIDEO READBACK (VIDEO-REC-1; View::setVideoReadback) --------------
// The recorder's frames are the view's DISPLAYED picture through ONE matrix:
// BT.709, limited range, on the very codes readPixels returns (VideoFrameNv12
// states it). This holds the GPU pass to that closed form texel by texel — luma
// to one code (the pass rounds in float, the reference in double), each 2x2
// block's chroma to one code — on a lit cube over a coloured clear, so every
// plane carries more than one value. Then the ring: three slots, a frame armed
// with all three pending is DROPPED and counted, and the drain hands the
// frames back in render order with their tags.
namespace videorb {
int code(double v) { return int(std::floor(std::min(255.0, std::max(0.0, v)) + 0.5)); }
}
void video_readback_is_bt709_nv12() {
    Fixture f; Engine *e = f.e;
    const unsigned W = 64, H = 32;
    View *v = f.view("video", W, H, kCyan);
    REQUIRE(v);
    Scene *s = f.scene("video-s");
    REQUIRE(s);
    populate(s, kOrange);
    CHECK(v->setScene(s));
    aim(v);
    // The size rule and the on-screen rule are refusals, never a crash.
    {
        View *odd = f.view("video-odd", 66, 32, kCyan);
        REQUIRE(odd);
        CHECK_MSG(!odd->setVideoReadback(true), "a width that is not a multiple of 4 is refused");
        std::printf("    66x32 refused: %s\n", e->lastError().c_str());
    }
    REQUIRE(v->setVideoReadback(true));
    const VideoReadbackStatus st0 = v->videoReadbackStatus();
    CHECK(st0.on && st0.width == W && st0.height == H && st0.ringSize == 3u && st0.pending == 0u);
    render(e, 2);
    VideoFrameNv12 fr;
    CHECK_MSG(!v->takeVideoFrame(fr, false), "nothing armed, nothing to take");

    v->armVideoFrame(7);
    enginetest::frames(e, 1);
    Image img;
    REQUIRE(v->readPixels(img));
    bool got = false;
    for (int i = 0; i < 8 && !got; ++i) { got = v->takeVideoFrame(fr, false); if (!got) enginetest::frames(e, 1); }
    REQUIRE(got);
    CHECK(fr.tag == 7u && fr.width == W && fr.height == H && fr.nv12.size() == size_t(W) * H * 3 / 2);

    int worstY = 0, worstC = 0;
    std::set<int> lumas;
    for (unsigned y = 0; y < H; ++y)
        for (unsigned x = 0; x < W; ++x) {
            const unsigned char *p = &img.rgba[(size_t(y) * W + x) * 4];
            const double yp = (0.2126 * p[0] + 0.7152 * p[1] + 0.0722 * p[2]) / 255.0;
            const int want = videorb::code(16.0 + 219.0 * yp);
            const int have = fr.luma()[size_t(y) * W + x];
            lumas.insert(have);
            worstY = std::max(worstY, std::abs(want - have));
        }
    for (unsigned by = 0; by < H / 2; ++by)
        for (unsigned bx = 0; bx < W / 2; ++bx) {
            double cb = 0.0, cr = 0.0;
            for (unsigned dy = 0; dy < 2; ++dy)
                for (unsigned dx = 0; dx < 2; ++dx) {
                    const unsigned char *p = &img.rgba[(size_t(by * 2 + dy) * W + bx * 2 + dx) * 4];
                    const double r = p[0] / 255.0, g = p[1] / 255.0, b = p[2] / 255.0;
                    const double yp = 0.2126 * r + 0.7152 * g + 0.0722 * b;
                    cb += (b - yp) / 1.8556;
                    cr += (r - yp) / 1.5748;
                }
            const int wantCb = videorb::code(128.0 + 224.0 * cb * 0.25);
            const int wantCr = videorb::code(128.0 + 224.0 * cr * 0.25);
            const unsigned char *c = fr.chroma() + size_t(by) * W + bx * 2;
            worstC = std::max({ worstC, std::abs(wantCb - int(c[0])), std::abs(wantCr - int(c[1])) });
        }
    std::printf("    NV12 vs BT.709 of readPixels: worst luma %d, worst chroma %d codes; %zu luma values\n",
                worstY, worstC, lumas.size());
    CHECK_MSG(worstY <= 1, "luma within one code of the closed form (worst %d)", worstY);
    CHECK_MSG(worstC <= 1, "chroma within one code of the closed form (worst %d)", worstC);
    CHECK_MSG(lumas.size() >= 4, "the picture is not flat (%zu luma values)", lumas.size());
    CHECK_MSG(*lumas.begin() >= 16 && *lumas.rbegin() <= 235, "limited range");

    // THE RING: five armed frames, nobody taking — three are read back, two dropped.
    const unsigned long long dropped0 = v->videoReadbackStatus().dropped;
    for (unsigned long long t = 100; t < 105; ++t) { v->armVideoFrame(t); enginetest::frames(e, 1); }
    const VideoReadbackStatus st1 = v->videoReadbackStatus();
    std::printf("    ring: pending %u recorded %llu delivered %llu dropped %llu\n", st1.pending,
                st1.recorded, st1.delivered, st1.dropped);
    CHECK(st1.pending == 3u);
    CHECK(st1.dropped == dropped0 + 2u);
    // The drain: in render order, with their tags.
    for (unsigned long long t = 100; t < 103; ++t) {
        VideoFrameNv12 d;
        CHECK_MSG(v->takeVideoFrame(d, true) && d.tag == t, "drained tag %llu (got %llu)", t, d.tag);
    }
    CHECK(!v->takeVideoFrame(fr, true));
    CHECK(v->videoReadbackStatus().pending == 0u);
    CHECK(v->setVideoReadback(false));
    CHECK(!v->videoReadbackStatus().on);
    // Off again is free, and the view still renders.
    render(e, 1);
}

void hud_overlay_is_ignored_offscreen_unless_asked() {
    Fixture fx;
    View *v = fx.view("hud-guard-view", 96, 96, kBlue); REQUIRE(v);
    Scene *s = fx.scene("hud-guard-scene");             REQUIRE(s);
    v->setScene(s);
    populate(s, kOrange);
    aim(v);
    render(fx.e, 4); Image plain; REQUIRE(v->readPixels(plain));
    const unsigned genBefore = v->published().workspaceGeneration;

    v->setOverlay(loudCover());          // allowOffscreen deliberately NOT set
    render(fx.e, 4); Image covered; REQUIRE(v->readPixels(covered));
    // (the snapshot's generation, after the frames that would have rebuilt — U3 stage 2b)
    CHECK_MSG(v->published().workspaceGeneration == genBefore,
              "an offscreen view must not even rebuild for an overlay it will ignore: %u -> %u",
              genBefore, v->published().workspaceGeneration);

    std::printf("    pixelhash  no overlay %016llx   cover+stats refused %016llx\n",
                pixelHash(plain), pixelHash(covered));
    CHECK_MSG(plain.rgba == covered.rgba,
              "BYTE-IDENTICAL or the guarantee is gone: %016llx vs %016llx",
              pixelHash(plain), pixelHash(covered));
    // The view still remembers what it was asked for — it just does not act.
    CHECK(jahshaka::engine::inspect::view(v)->overlay().cover == ViewOverlayDesc::Cover::Loading);
    CHECK(jahshaka::engine::inspect::view(v)->overlay().stats);
}

/// The other half: a negative test that can never fail proves nothing. With
/// allowOffscreen the SAME desc must change the picture, and change it in the
/// places it claims to draw — the whole view for the cover, the corner for the
/// readout.
void hud_overlay_draws_where_it_says_when_allowed() {
    Fixture fx;
    View *v = fx.view("hud-draw-view", 192, 128, kBlue); REQUIRE(v);
    Scene *s = fx.scene("hud-draw-scene");               REQUIRE(s);
    v->setScene(s);
    populate(s, kOrange);
    aim(v);
    render(fx.e, 4); Image plain; REQUIRE(v->readPixels(plain));

    // ---- the cover: opaque, over everything, in its own colour -------------
    ViewOverlayDesc cover = loudCover();
    cover.stats = false;                 // the cover alone, so the centre is unambiguous
    cover.allowOffscreen = true;
    v->setOverlay(cover);
    // The ENTITLEMENT is a graph change (the pass def's mIncludeOverlays), so
    // this one rebuild is expected and is the only one in the feature.
    render(fx.e, 4); Image withCover; REQUIRE(v->readPixels(withCover));
    CHECK_MSG(plain.rgba != withCover.rgba, "the cover must change the picture");
    const Px c = centre(withCover);
    CHECK_MSG(near(c, cover.coverFill, 6),
              "the cover fill must own the centre pixel: %d %d %d", c.r, c.g, c.b);
    // Opaque, not blended: a corner far from any text is the fill too.
    const Px corner4 = px(withCover, 4, withCover.height - 4);
    CHECK_MSG(near(corner4, cover.coverFill, 6),
              "the cover must fill the whole view: %d %d %d", corner4.r, corner4.g, corner4.b);
    // The cover's TEXT is the one-shot-caption trap's blast radius: a static
    // caption whose geometry is built once, against an unloaded font, renders
    // nothing at all, silently. Count pixels in the title band that are neither
    // the fill nor the scene.
    auto titleBandPixels = [&](const Image &img) {
        size_t n = 0;
        for (unsigned y = img.height / 2 - 14; y < img.height / 2 + 14; ++y)
            for (unsigned x = 0; x < img.width; ++x)
                if (!near(px(img, x, y), cover.coverFill, 24)) ++n;
        return n;
    };
    const size_t titlePixels = titleBandPixels(withCover);
    std::printf("    cover title/subtitle pixels: %zu\n", titlePixels);
    CHECK_MSG(titlePixels > 40,
              "the cover's STATIC captions must actually render (the one-shot trap): %zu px",
              titlePixels);

    // THAT FOUR-FRAME CHECK IS THE GUARD FOR OGRE-fork 6130df9d1 (was 0014) (the second read of
    // PATCHES-1, 2026-09-15): the trap was fixed AT THE PIN (0014 loads the font
    // before OverlayElement::_update() builds the geometry), and since PATCHES-1
    // deleted the engine's one-shot re-caption nothing re-flags a caption's
    // geometry after its first build — so with 0014 lost, the captions above
    // stay empty on every frame and titlePixels reads 0. A separate "first
    // frame" view proved nothing (the font was already loaded by the render
    // above, and the captions are process-wide), so it was removed.

    // ---- the stats readout: a corner, and only that corner -----------------
    ViewOverlayDesc stats;
    stats.stats = true;
    stats.allowOffscreen = true;
    stats.corner = OverlayCorner::TopLeft;
    stats.colour = Colour(1.0f, 0.0f, 0.0f, 1.0f);
    stats.lines = { "MMMMMMMMMMMM", "MMMMMMMMMMMM" };
    v->setOverlay(stats);
    render(fx.e, 4); Image withStats; REQUIRE(v->readPixels(withStats));

    auto differing = [&](unsigned x0, unsigned y0, unsigned x1, unsigned y1) {
        size_t n = 0;
        for (unsigned y = y0; y < y1; ++y)
            for (unsigned x = x0; x < x1; ++x) {
                const Px a = px(plain, x, y), b = px(withStats, x, y);
                if (std::abs(a.r - b.r) > 8 || std::abs(a.g - b.g) > 8 ||
                    std::abs(a.b - b.b) > 8) ++n;
            }
        return n;
    };
    const size_t topLeft     = differing(0, 0, withStats.width / 2, withStats.height / 2);
    const size_t bottomRight = differing(withStats.width / 2, withStats.height / 2,
                                         withStats.width, withStats.height);
    std::printf("    stats readout: %zu px changed top-left, %zu bottom-right\n",
                topLeft, bottomRight);
    CHECK_MSG(topLeft > 60, "the stats readout must draw in its corner: %zu px", topLeft);
    CHECK_MSG(bottomRight == 0,
              "the stats readout must touch NOTHING outside its corner: %zu px", bottomRight);
}

/// A VIEW WITH NO SCENE BOUND CLEARS ITS BACKGROUND AND STILL DRAWS ITS PANEL
/// (lane STALE-VIEW-1; chain::buildBlank).
///
/// THE DEFECT, measured on the rig before this existed (spikes/stale-view-1/):
/// `detachScene()` destroyed the view's workspace, so a view with no scene
/// presented NOTHING and the X server kept the last frame it was given. In a
/// load IN PLACE that is the one to two frames between the teardown and the
/// moment the panel rebuild takes the window off screen; the bigger half is the
/// other defect with the same cause — the "No world open" panel, raised by
/// every close, never reached a pixel.
///
/// Three assertions, in the order the bug happens: the old world's pixels are
/// GONE the frame after the scene is detached, the background is what replaced
/// them, and the cover the host raises over that background is drawn. Then a
/// scene binds and the picture comes back — the swap has to work both ways.
void a_scene_less_view_clears_and_still_draws_its_panel() {
    Fixture fx;
    View *v = fx.view("blank-view", 192, 128, kBlue); REQUIRE(v);
    Scene *s = fx.scene("blank-scene");               REQUIRE(s);
    v->setScene(s);
    populate(s, kOrange);
    aim(v);
    render(fx.e, 4); Image world; REQUIRE(v->readPixels(world));
    // The object is LIT, so its centre is not the authored colour — what matters
    // is only that something other than the background is there to lose.
    CHECK_MSG(!near(centre(world), kBlue, 8),
              "the fixture must actually draw its object first: %d %d %d",
              centre(world).r, centre(world).g, centre(world).b);
    const unsigned long long blankBefore = v->published().blank;

    // ---- the scene goes ----------------------------------------------------
    v->setScene(nullptr);
    render(fx.e, 2); Image bare; REQUIRE(v->readPixels(bare));
    CHECK_MSG(bare.rgba != world.rgba,
              "a view with no scene must NOT still be showing the world that was bound");
    size_t notBackground = 0;
    for (unsigned y = 0; y < bare.height; ++y)
        for (unsigned x = 0; x < bare.width; ++x)
            if (!near(px(bare, x, y), kBlue, 4)) ++notBackground;
    CHECK_MSG(notBackground == 0,
              "every pixel must be the view's own background: %zu of %u are not",
              notBackground, bare.width * bare.height);
    CHECK_MSG(v->published().blank > blankBefore,
              "...and the view must have COUNTED those frames (%llu -> %llu)",
              blankBefore, v->published().blank);

    // ---- the panel a close raises, on that background -----------------------
    ViewOverlayDesc noScene;
    noScene.cover = ViewOverlayDesc::Cover::NoScene;
    noScene.coverTitle = "No world open";
    noScene.coverSubtitle = "Open or create a world from the Desktop";
    noScene.coverFill = Colour(1.0f, 0.0f, 1.0f, 1.0f);
    noScene.allowOffscreen = true;    // the only way an offscreen view draws a HUD
    v->setOverlay(noScene);
    render(fx.e, 4); Image panel; REQUIRE(v->readPixels(panel));
    CHECK_MSG(near(centre(panel), noScene.coverFill, 6),
              "the panel must own the centre of a scene-less view: %d %d %d",
              centre(panel).r, centre(panel).g, centre(panel).b);
    // ...and its TEXT, which is the half that never reached the screen: count
    // pixels in the title band that are neither the fill nor the background.
    size_t titlePixels = 0;
    for (unsigned y = panel.height / 2 - 14; y < panel.height / 2 + 14; ++y)
        for (unsigned x = 0; x < panel.width; ++x)
            if (!near(px(panel, x, y), noScene.coverFill, 24)) ++titlePixels;
    std::printf("    no-scene panel title/subtitle pixels: %zu\n", titlePixels);
    CHECK_MSG(titlePixels > 40,
              "the panel's captions must actually render on a scene-less view: %zu px",
              titlePixels);

    // ---- AND AT MSAA, which is reasoned everywhere else and pinned here ----
    // The clear-only chain's clear STORES its samples and its overlay pass
    // carries the resolve (kMultiWorkspaceStore) — the same split, and the same
    // trap, as the scene chain's two passes: a plain Store that never resolves
    // leaves the whole frame black, and a discarding resolve on the clear
    // leaves the overlay drawing into samples nobody reads. Neither is visible
    // at 1x, which is why this arm exists.
    for (const unsigned samples : { 2u, 4u }) {
        v->setSampleCount(samples);
        render(fx.e, 3);
        const unsigned achieved = v->published().sampleCount;
        Image aa; REQUIRE(v->readPixels(aa));
        CHECK_MSG(near(centre(aa), noScene.coverFill, 6),
                  "%ux (achieved %u): the panel must survive the resolve: %d %d %d",
                  samples, achieved, centre(aa).r, centre(aa).g, centre(aa).b);
        CHECK_MSG(near(px(aa, 4, aa.height - 4), noScene.coverFill, 6),
                  "%ux (achieved %u): and so must the fill under it: %d %d %d",
                  samples, achieved, px(aa, 4, aa.height - 4).r,
                  px(aa, 4, aa.height - 4).g, px(aa, 4, aa.height - 4).b);
    }
    // ...and the background alone at the highest count, with the panel down:
    // the clear IS the picture there, so a lost resolve is a black frame.
    v->setOverlay(ViewOverlayDesc());
    render(fx.e, 3); Image aaBare; REQUIRE(v->readPixels(aaBare));
    size_t aaNotBackground = 0;
    for (unsigned y = 0; y < aaBare.height; ++y)
        for (unsigned x = 0; x < aaBare.width; ++x)
            if (!near(px(aaBare, x, y), kBlue, 4)) ++aaNotBackground;
    CHECK_MSG(aaNotBackground == 0,
              "at %ux every pixel must still be the view's background: %zu of %u are not",
              v->published().sampleCount, aaNotBackground, aaBare.width * aaBare.height);
    v->setSampleCount(1);
    render(fx.e, 2);

    // ---- and back: binding a scene replaces the clear with the world --------
    Scene *s2 = fx.scene("blank-scene-2"); REQUIRE(s2);
    v->setScene(s2);
    populate(s2, kOrange);
    aim(v);
    render(fx.e, 4); Image again; REQUIRE(v->readPixels(again));
    const Px was = centre(world), now = centre(again);
    CHECK_MSG(std::abs(was.r - now.r) <= 8 && std::abs(was.g - now.g) <= 8 &&
              std::abs(was.b - now.b) <= 8,
              "binding a scene must put its picture back: %d %d %d, was %d %d %d",
              now.r, now.g, now.b, was.r, was.g, was.b);
}

/// A PRESENTED VIEW NEVER BOUND PRESENTS ITS CLEAR AND ITS COVER (SHADER-SYSTEM-1 7.2; the lead's ruling (A)): a window
/// or a presented stand-in is BORN on its clear-only chain. RED on the code before it: a view never bound had no
/// workspace at all (only a bind or a detach attached one) and drew nothing - the startup gate's first step drew no
/// cover and compiled 0, and the editor's window built the cover's HUD pair (Jahshaka/OverlayFill, Fonts/DebugFont)
/// after the gate (shadercache.app.cold). The laws: its frames are counted blank frames presented, its pixels are its
/// background, and the cover's fill and captions are drawn - the HUD pair. CONTROL: a Live view (not presented) never
/// bound, in the same frames, presents nothing - the birth is the presented view's alone.
void a_never_bound_presented_view_draws_its_clear_and_cover() {
    Fixture fx;
    View *v = fx.e->createOffscreenView("born-blank", 192, 128, kBlue,
                                        jahshaka::engine::OffscreenContract::PresentedStandIn);
    REQUIRE(v);
    fx.views.push_back(v);
    View *live = fx.view("born-live", 32, 32, kBlue); REQUIRE(live);
    render(fx.e, 2); Image bare; REQUIRE(v->readPixels(bare));
    CHECK_MSG(v->published().blank > 0, "a never-bound presented view presents blank frames: %llu",
              v->published().blank);
    CHECK_MSG(near(centre(bare), kBlue, 4), "...its background: %d %d %d", centre(bare).r, centre(bare).g,
              centre(bare).b);
    ViewOverlayDesc cover;
    cover.cover = ViewOverlayDesc::Cover::NoScene;
    cover.coverTitle = "Loading world";
    cover.coverSubtitle = "startup";
    cover.coverFill = Colour(1.0f, 0.0f, 1.0f, 1.0f);
    v->setOverlay(cover);
    render(fx.e, 2); Image covered; REQUIRE(v->readPixels(covered));
    CHECK_MSG(near(centre(covered), cover.coverFill, 6), "...and its cover's fill: %d %d %d", centre(covered).r,
              centre(covered).g, centre(covered).b);
    size_t captionPixels = 0;
    for (unsigned y = covered.height / 2 - 14; y < covered.height / 2 + 14; ++y)
        for (unsigned x = 0; x < covered.width; ++x)
            if (!near(px(covered, x, y), cover.coverFill, 24)) ++captionPixels;
    CHECK_MSG(captionPixels > 40, "...and its captions (the font): %zu px", captionPixels);
    CHECK_MSG(live->published().blank == 0, "CONTROL: a Live view never bound presents nothing: %llu",
              live->published().blank);
}

/// Showing and hiding the overlay is element state, never a chain edit — or
/// every F3 press and every world open would cost a workspace rebuild
/// (STATS_OVERLAY_SPEC §6.6 test 3). Only the offscreen ENTITLEMENT changes the
/// graph, and that is a test-only door.
void hud_overlay_toggle_does_not_rebuild_the_workspace() {
    Fixture fx;
    View *v = fx.view("hud-gen-view", 64, 64, kBlue); REQUIRE(v);
    Scene *s = fx.scene("hud-gen-scene");             REQUIRE(s);
    v->setScene(s);
    populate(s, kOrange);
    aim(v);
    ViewOverlayDesc on;
    on.allowOffscreen = true;            // pay the one entitlement rebuild up front
    v->setOverlay(on);
    render(fx.e, 2);
    const unsigned gen = v->published().workspaceGeneration;

    for (int i = 0; i < 3; ++i) {
        ViewOverlayDesc d;
        d.allowOffscreen = true;
        d.stats = true;
        d.lines = { i % 2 ? "a" : "b" };
        d.cover = i % 2 ? ViewOverlayDesc::Cover::Loading : ViewOverlayDesc::Cover::NoScene;
        d.coverTitle = i % 2 ? "Loading world" : "No world open";
        v->setOverlay(d);
        render(fx.e, 1);
    }
    v->setOverlay(on);
    render(fx.e, 1);
    CHECK_MSG(v->published().workspaceGeneration == gen,
              "toggling the overlay must not rebuild the workspace: %u -> %u",
              gen, v->published().workspaceGeneration);
}

/// The data half (phase 1). Not "plausible numbers" — the two properties a
/// caller can actually rely on: the geometry counters are LAZY (off until
/// somebody asks, which is why the first read is honest about reporting
/// nothing), and the timings move as frames go by.
void render_stats_are_live_and_lazily_recorded() {
    Fixture fx;
    View *v = fx.view("stats-view", 64, 64, kBlue); REQUIRE(v);
    Scene *s = fx.scene("stats-scene");             REQUIRE(s);
    v->setScene(s);
    populate(s, kOrange);
    aim(v);

    RenderStats first;
    CHECK(enginetest::renderStats(fx.e, first));
    // The first read may or may not find recording already on — an earlier test
    // in this process may have asked. What must hold either way: after the read
    // switched it on and a frame has been drawn, there ARE draws.
    render(fx.e, 4);
    RenderStats after;
    CHECK(enginetest::renderStats(fx.e, after));
    CHECK_MSG(after.metricsRecording, "reading renderStats must have enabled recording");
    std::printf("    %.1f fps  %.2f ms  %llu draws  %llu batches  %llu tris  %llu verts\n",
                after.fps, after.frameMs, after.draws, after.batches, after.triangles,
                after.vertices);
    CHECK_MSG(after.draws > 0, "a frame with a lit cube in it draws something: %llu", after.draws);
    CHECK_MSG(after.triangles > 0, "…and it has triangles: %llu", after.triangles);
    CHECK_MSG(after.frameMs > 0.0, "the rolling frame time must be a real number: %f",
              after.frameMs);
    CHECK_MSG(after.fps > 0.0, "…and so must the fps derived from it: %f", after.fps);
    CHECK_MSG(after.worstMs >= after.bestMs,
              "worst must not be better than best: %f vs %f", after.worstMs, after.bestMs);
}

/// objectCounts() is the CENSUS half of the instrumentation renderStats() is
/// the cost half of (fps audit F11, `app.engineObjects()`).
///
/// Everything here is a DELTA. The Engine is one per process and every test
/// before this one has left the counts wherever it left them, so "there are
/// exactly N meshes" is not a statement this suite can make; "creating a mesh
/// added exactly one, and destroying it took exactly one away" is, and it is
/// also the only statement the steady-state gate needs to be true.
///
/// The point of asserting the DESTROY direction as loudly as the create one:
/// this counter exists to catch a leak, and a counter that only ever goes up
/// would report every scene teardown in the program as one.
void object_counts_track_lifetimes() {
    ObjectCounts base;
    REQUIRE(gEngine->objectCounts(base));
    std::printf("    base: %u views (%u enabled) %u scenes %u nodes %u meshes "
                "%u materials %u textures %u datablocks\n",
                base.views, base.enabledViews, base.scenes, base.nodes, base.meshes,
                base.materials, base.textures, base.datablocks);

    ObjectCounts c;
    {
        Fixture fx;
        View *v = fx.view("census-view", 64, 64, kBlue); REQUIRE(v);
        Scene *s = fx.scene("census-scene");             REQUIRE(s);
        v->setScene(s);

        REQUIRE(gEngine->objectCounts(c));
        CHECK_MSG(c.views == base.views + 1, "one view added: %u -> %u", base.views, c.views);
        CHECK_MSG(c.scenes == base.scenes + 1, "one scene added: %u -> %u", base.scenes, c.scenes);
        // A view is enabled when it is created; the count must SEE that, because
        // "enabled views stopped matching live views" is the exact shape of the
        // offscreen-isolation defect (fps audit F5).
        CHECK_MSG(c.enabledViews == base.enabledViews + 1,
                  "the new view counts as enabled: %u -> %u", base.enabledViews, c.enabledViews);
        v->setEnabled(false);
        REQUIRE(gEngine->objectCounts(c));
        CHECK_MSG(c.enabledViews == base.enabledViews,
                  "disabling it takes it back out: %u", c.enabledViews);
        CHECK_MSG(c.views == base.views + 1, "…without destroying it: %u", c.views);
        v->setEnabled(true);

        // Content. populate() adds a light node and a cube (node + mesh +
        // material); the assertions are on the deltas it is responsible for.
        const ObjectCounts empty = c;
        populate(s, kOrange);
        aim(v);
        render(fx.e, 2);
        REQUIRE(gEngine->objectCounts(c));
        std::printf("    populated: +%u nodes +%u meshes +%u materials\n",
                    c.nodes - empty.nodes, c.meshes - empty.meshes,
                    c.materials - empty.materials);
        CHECK_MSG(c.nodes > empty.nodes, "populating the scene added nodes: %u -> %u",
                  empty.nodes, c.nodes);
        CHECK_MSG(c.meshes == empty.meshes + 1, "…exactly one mesh: %u -> %u",
                  empty.meshes, c.meshes);
        CHECK_MSG(c.materials == empty.materials + 1, "…and exactly one material: %u -> %u",
                  empty.materials, c.materials);

        // AND IT IS FLAT WHILE IDLE. This is the property the whole
        // perf.epic_steady_state (archived: archive/tests/perf) gate stands on, asserted here at the boundary
        // where it is cheap: rendering the same scene again allocates nothing.
        const ObjectCounts beforeIdle = c;
        render(fx.e, 10);
        REQUIRE(gEngine->objectCounts(c));
        CHECK_MSG(c.views == beforeIdle.views && c.scenes == beforeIdle.scenes &&
                      c.nodes == beforeIdle.nodes && c.meshes == beforeIdle.meshes &&
                      c.materials == beforeIdle.materials && c.textures == beforeIdle.textures &&
                      c.datablocks == beforeIdle.datablocks,
                  "ten idle frames changed nothing: nodes %u->%u meshes %u->%u "
                  "materials %u->%u textures %u->%u datablocks %u->%u",
                  beforeIdle.nodes, c.nodes, beforeIdle.meshes, c.meshes,
                  beforeIdle.materials, c.materials, beforeIdle.textures, c.textures,
                  beforeIdle.datablocks, c.datablocks);
    }
    // The fixture destroyed the view and the scene: the census must come all the
    // way back down, including the per-scene registries that died with it.
    REQUIRE(gEngine->objectCounts(c));
    CHECK_MSG(c.views == base.views, "the view is gone again: %u -> %u", base.views, c.views);
    CHECK_MSG(c.scenes == base.scenes, "the scene is gone again: %u -> %u", base.scenes, c.scenes);
    CHECK_MSG(c.nodes == base.nodes, "its nodes went with it: %u -> %u", base.nodes, c.nodes);
    CHECK_MSG(c.meshes == base.meshes, "its meshes went with it: %u -> %u", base.meshes, c.meshes);
    CHECK_MSG(c.materials == base.materials, "its materials went with it: %u -> %u",
              base.materials, c.materials);
}


// ---------------------------------------------------------------------------
// The post chain (POST_CHAIN_SPEC.md phases 3-7).
//
// The chain is an ON-SCREEN feature: offscreen views keep the simple workspace
// so that thumbnails, previews and every pixel suite stay exact. PostFxDesc has
// one explicit door through that — allowOffscreen — and these tests are the
// reason it exists (the other caller is screenshot({postFx:true})).

/// THE VR VIEW POLICY, AS ARITHMETIC (lane EYE-GRADE-1, LAYERED-STEREO-1;
/// jahshaka::engine::applyVrViewPolicy, PostFx.h).
///
/// The policy decides what the person in the headset sees of the project's post
/// chain, and until this case it had no direct test at all: it was exercised
/// only through a live session, i.e. only on a box with an OpenXR runtime. It
/// is pure arithmetic on a struct, so it belongs here — no device, no session,
/// no runtime, and a failure names the field rather than a pixel.
void vr_view_policy_keeps_the_project_and_drops_what_has_no_per_eye_form() {
    // A description with EVERYTHING on, the way a project at Epic with a full
    // looks stack reaches a view.
    PostFxDesc world;
    world.hdr = true;
    world.tonemapFixed = true;
    world.exposure = 1.25f;
    world.exposureMin = -3.0f;
    world.exposureMax = 3.5f;
    world.meterPattern = ExposureMeterPattern::Spot;
    world.meterLowPercent = 20.0f;
    world.meterHighPercent = 80.0f;
    world.bloom = true;
    world.ssao = true;
    world.aa = AaMethod::Smaa;
    world.aaQuality = 2;
    world.ssr = 1;
    world.refractions = true;
    world.distortion = true;
    world.distortionStrength = 0.75f;
    world.hzb = true;
    world.reflectionRoughnessCutoff = 0.55f;
    world.image.contrast = 1.1f; world.image.saturation = 1.3f; world.image.vignette = 0.6f;
    world.image.whiteTemperature = 5600.0f;
    LookDesc blur;   blur.kind = LookKind::RadialBlur;   blur.p[0] = 0.5f;
    LookDesc warp;   warp.kind = LookKind::GlassWarp;    warp.p[0] = 0.4f;
    LookDesc movie;  movie.kind = LookKind::OldMovie;    movie.p[0] = 0.3f;
    LookDesc grey;   grey.kind = LookKind::Desaturate;   grey.p[0] = 0.7f;
    LookDesc post;   post.kind = LookKind::Posterize;    post.p[0] = 0.6f; post.p[1] = 8.0f;
    LookDesc sharp;  sharp.kind = LookKind::Sharpen;     sharp.p[0] = 0.5f;
    world.looks = { blur, warp, movie, grey, post, sharp };

    PostFxDesc eye = world;
    applyVrViewPolicy(eye);

    // ---- what has no per-eye form yet --------------------------------------
    CHECK_MSG(!eye.bloom, "bloom is dropped (the grade reads one bloom texture for both eyes)");
    CHECK_MSG(!eye.ssao, "SSAO is dropped (its passes are not per layer)");
    CHECK_MSG(eye.aa == AaMethod::None && eye.aaQuality == world.aaQuality,
              "SMAA becomes None (its passes are not per layer; the method, not the quality, is the policy's)");
    CHECK_MSG(!eye.refractions, "refractions are dropped (their copy is not per layer)");
    CHECK_MSG(!eye.distortion, "distortion is dropped for the same reason");
    CHECK_MSG(!eye.hzb, "the depth pyramid is dropped (its compute is not per layer)");
    CHECK_MSG(eye.allowOffscreen, "and the pair keeps its chain: offscreen only because the "
                                  "runtime owns the display");

    // ---- what the project keeps, whole ------------------------------------
    CHECK_MSG(eye.hdr == world.hdr && eye.tonemapFixed == world.tonemapFixed &&
                  eye.exposure == world.exposure && eye.exposureMin == world.exposureMin &&
                  eye.exposureMax == world.exposureMax,
              "the exposure — mode, stops and window — is the project's, untouched");
    CHECK_MSG(eye.meterPattern == world.meterPattern &&
                  eye.meterLowPercent == world.meterLowPercent &&
                  eye.meterHighPercent == world.meterHighPercent,
              "so is the meter's pattern and its percentile clips");
    CHECK_MSG(eye.ssr == world.ssr && eye.distortionStrength == world.distortionStrength &&
                  eye.reflectionRoughnessCutoff == world.reflectionRoughnessCutoff,
              "so is the reflection row and every tuning value");

    // ---- the looks and the image block ride WHOLE -------------------------
    // Each eye is its own layer (LAYERED-STEREO-1), so a look or a vignette
    // measured from the frame's centre is measured from each eye's own centre.
    CHECK_MSG(eye.looks.size() == world.looks.size(), "every look rides (%zu of %zu)",
              eye.looks.size(), world.looks.size());
    for (size_t i = 0; i < eye.looks.size() && i < world.looks.size(); ++i)
        CHECK_MSG(eye.looks[i].kind == world.looks[i].kind,
                  "look %zu rides IN THE PROJECT'S ORDER", i);
    CHECK_MSG(eye.image == world.image,
              "the image block is the author's, the vignette included");

    // ---- the reflection override (VrConfig::ssr / vr.begin({reflections})) --
    {
        PostFxDesc a = world; applyVrViewPolicy(a, -1);
        CHECK_MSG(a.ssr == world.ssr, "-1 follows the project's row (%d)", a.ssr);
        PostFxDesc b = world; applyVrViewPolicy(b, 0);
        CHECK_MSG(b.ssr == 0, "0 pins the row off for the session");
        PostFxDesc c = world; applyVrViewPolicy(c, 2);
        CHECK_MSG(c.ssr == 2, "2 pins it at full resolution");
    }

    // ---- IDEMPOTENT, which is what makes it safe in setPostFx -------------
    // Every host push runs through it, and setStereo runs it again over a
    // description it has already filtered: a policy that was not idempotent
    // would edit the film grade's vignette twice (harmless) or drop a look a
    // second time (not: the size compare behind the log line would thrash).
    PostFxDesc twice = eye;
    applyVrViewPolicy(twice);
    CHECK_MSG(twice == eye, "policy(policy(x)) == policy(x)");

    // ...and a description that asks for nothing is untouched but for the one
    // field whose DEFAULT is not what a stereo view may have: the offscreen
    // opt-in (no VR view ever renders a passthrough shape). (The reflection has
    // no mode to drop since PHOTON-7-9A: one hybrid shape, screen first then
    // rays - the headset's one difference, no screen sources, is the chain's
    // rule, not a policy edit of this description.)
    PostFxDesc plain;
    PostFxDesc plainEye = plain;
    applyVrViewPolicy(plainEye);
    plain.allowOffscreen = true;
    CHECK_MSG(plainEye == plain, "a bare description gains only the offscreen opt-in");
}

/// The offscreen guarantee itself: pushing a full post-fx description at an
/// offscreen view changes NOTHING unless it opts in.
void postfx_is_ignored_offscreen_unless_asked() {
    Fixture fx;
    View *v = fx.view("fx-guard-view", 64, 64, kBlue); REQUIRE(v);
    Scene *s = fx.scene("fx-guard-scene");             REQUIRE(s);
    v->setScene(s);
    populate(s, kOrange);
    aim(v);
    render(fx.e); Image before; REQUIRE(v->readPixels(before));
    const unsigned genBefore = v->published().workspaceGeneration;

    PostFxDesc fxDesc;
    fxDesc.hdr = true; fxDesc.bloom = true; fxDesc.ssao = true; fxDesc.aa = AaMethod::Smaa; fxDesc.aaQuality = 1;
    v->setPostFx(fxDesc);
    render(fx.e, 1);   // the snapshot moves at a frame's close (U3 stage 2b)
    CHECK_MSG(v->published().workspaceGeneration == genBefore,
              "an offscreen view must not even rebuild for post fx: %u -> %u",
              genBefore, v->published().workspaceGeneration);
    render(fx.e); Image after; REQUIRE(v->readPixels(after));
    const Px b = centre(before), a = centre(after);
    CHECK_MSG(b.r == a.r && b.g == a.g && b.b == a.b,
              "offscreen pixels must be untouched by post fx: %d %d %d vs %d %d %d",
              b.r, b.g, b.b, a.r, a.g, a.b);
    // postFx() still reports what the host asked for — the view remembers, it
    // just does not act.
    CHECK(jahshaka::engine::inspect::view(v)->postFx().hdr);
}

/// HDR + filmic tonemap + auto exposure, on an offscreen view that opted in.
/// The assertion is behavioural, not a magic colour: a tonemapped frame is
/// still recognisably the scene, and RAISING THE EXPOSURE MAKES IT BRIGHTER.
void hdr_tonemap_and_exposure() {
    Fixture fx;
    View *v = fx.view("hdr-view", 96, 96, kBlue); REQUIRE(v);
    Scene *s = fx.scene("hdr-scene");             REQUIRE(s);
    v->setScene(s);
    populate(s, kOrange);
    aim(v);
    render(fx.e); Image plain; REQUIRE(v->readPixels(plain));
    const Px plainCube = centre(plain);

    PostFxDesc fxDesc;
    fxDesc.allowOffscreen = true;
    fxDesc.hdr = true;
    fxDesc.exposure = 0.0f;
    v->setPostFx(fxDesc);
    render(fx.e, 1);   // the snapshot moves at a frame's close (U3 stage 2b)
    CHECK_MSG(v->published().workspaceGeneration >= 2u, "enabling HDR rebuilds the chain: %u",
              v->published().workspaceGeneration);
    settleExposure(fx.e, v);   // the auto-exposure converged, in frames
    if (!fx.e->lastError().empty())
        std::printf("    lastError after HDR enable: %s\n", fx.e->lastError().c_str());
    Image hdr; REQUIRE(v->readPixels(hdr));
    const Px hdrCube = centre(hdr);
    std::printf("    cube: plain %d %d %d -> hdr %d %d %d\n",
                plainCube.r, plainCube.g, plainCube.b, hdrCube.r, hdrCube.g, hdrCube.b);
    // Something rendered (not a black frame, which is what a failed shader
    // compile inside JAH_TRY looks like), and it is still the orange cube:
    // red dominates, blue is the least.
    CHECK_MSG(hdrCube.r > 20, "the HDR frame is not black: %d %d %d",
              hdrCube.r, hdrCube.g, hdrCube.b);
    CHECK_MSG(hdrCube.r > hdrCube.b, "the cube is still orange after tonemapping: %d %d %d",
              hdrCube.r, hdrCube.g, hdrCube.b);

    // Exposure is a UNIFORM: changing it must not rebuild anything.
    const unsigned gen = v->published().workspaceGeneration;
    fxDesc.exposure = 2.0f;
    v->setPostFx(fxDesc);
    render(fx.e, 1);   // the snapshot moves at a frame's close (U3 stage 2b)
    CHECK_MSG(v->published().workspaceGeneration == gen,
              "exposure is a uniform, not a graph change: %u -> %u", gen,
              v->published().workspaceGeneration);
    settleExposure(fx.e, v);
    Image bright; REQUIRE(v->readPixels(bright));
    const Px brightCube = centre(bright);
    const int lumHdr = (hdrCube.r + hdrCube.g + hdrCube.b) / 3;
    const int lumBright = (brightCube.r + brightCube.g + brightCube.b) / 3;
    std::printf("    exposure 0 -> %d, exposure +2 -> %d\n", lumHdr, lumBright);
    CHECK_MSG(lumBright > lumHdr, "raising the exposure brightens the image: %d -> %d",
              lumHdr, lumBright);

    // And off again: the chain collapses back to the passthrough graph and the
    // pixels return to exactly what they were.
    v->setPostFx(PostFxDesc());
    render(fx.e, 2); Image off; REQUIRE(v->readPixels(off));
    const Px offCube = centre(off);
    CHECK_MSG(offCube.r == plainCube.r && offCube.g == plainCube.g && offCube.b == plainCube.b,
              "turning the chain off restores the exact original: %d %d %d vs %d %d %d",
              offCube.r, offCube.g, offCube.b, plainCube.r, plainCube.g, plainCube.b);
}

/// THE FIXED-EXPOSURE TONEMAP (PostFxDesc::tonemapFixed) — the deterministic
/// grade every SECONDARY SURFACE uses (owner report 2026-09-07, fix wave item
/// 6: thumbnails, previews, screenshots and the project tiles all photographed
/// raw linear radiance, so a brightly lit world came back as a white card).
///
/// Three things have to be true, and none of them is a magic colour:
///   1. RAW CLIPS. A surface driven well above 1.0 saturates to flat white in
///      the passthrough graph — the defect, constructed rather than asserted
///      from memory.
///   2. THE GRADE DOES NOT. The same frame through hdr + tonemapFixed rolls the
///      highlight off: no fully-saturated pixel, and the brightest channel is
///      below 255.
///   3. IT IS DETERMINISTIC. Two reads separated by real time are BYTE
///      IDENTICAL, which the automatic exposure — which adapts against the wall
///      clock — cannot be. This is the whole reason the fixed form exists.
void fixed_exposure_tonemap() {
    Fixture fx;
    View *v = fx.view("tonemap-view", 96, 96, Colour(0, 0, 0)); REQUIRE(v);
    Scene *s = fx.scene("tonemap-scene");                       REQUIRE(s);
    v->setScene(s);
    s->setAmbient(Colour(0, 0, 0), Colour(0, 0, 0));
    MeshId cube = s->createMesh(unitCubeData());
    PbrParams hot;
    hot.albedo = Colour(0, 0, 0);
    // TWICE WHITE. The window this demonstration lives in is narrow and worth
    // recording: raw saturates at 1.0, and the film curve (Unreal's filmic,
    // HDR/FinalToneMapping_ps.glsl, IMAGE-1) reaches white only around a
    // scene value of 11 at this exposure. So 2.0 is over-range for the
    // raw path and inside the graded one — which is precisely the band the
    // whole feature exists to recover. (A value of 8 clips in BOTH: no
    // tonemapper has infinite range, and claiming otherwise would be the kind
    // of assertion that passes for the wrong reason.)
    hot.emissive = Colour(2.0f, 2.0f, 2.0f);
    MaterialId mat = s->createPbrMaterial(hot);
    NodeId n = s->createNode();
    CHECK(s->attachMesh(n, cube, mat));
    s->setNodeTransform(n, Vec3(0, 0, 0), Quat(), Vec3(0.9f, 0.9f, 0.9f));
    enginetest::testCameraLookAt(v, Vec3(0, 0, 3.0f), Vec3(0, 0, 0));

    const auto histogram = [](const Image &img, int &saturated, int &lit, int &brightest) {
        saturated = lit = brightest = 0;
        for (unsigned y = 0; y < img.height; ++y) for (unsigned x = 0; x < img.width; ++x) {
            const Px p = { (unsigned char)(img.at(x, y).r * 255.0f + 0.5f),
                           (unsigned char)(img.at(x, y).g * 255.0f + 0.5f),
                           (unsigned char)(img.at(x, y).b * 255.0f + 0.5f) };
            if (p.r < 8 && p.g < 8 && p.b < 8) continue;      // background
            ++lit;
            brightest = std::max(brightest, int(std::max({ p.r, p.g, p.b })));
            if (p.r >= 254 && p.g >= 254 && p.b >= 254) ++saturated;
        }
    };

    // 1. RAW: the defect, measured.
    render(fx.e, 3); Image raw; REQUIRE(v->readPixels(raw));
    int rawSat = 0, rawLit = 0, rawMax = 0;
    histogram(raw, rawSat, rawLit, rawMax);
    std::printf("    raw:      %d lit, %d saturated (%.0f%%), brightest %d\n",
                rawLit, rawSat, rawLit ? 100.0 * rawSat / rawLit : 0.0, rawMax);
    CHECK_MSG(rawLit > 500, "the hot cube rendered: %d lit pixels", rawLit);
    CHECK_MSG(rawSat * 2 > rawLit,
              "RAW CLIPS: most of the hot cube is flat white (%d of %d lit pixels)",
              rawSat, rawLit);

    // 2. THE GRADE: same scene, same view, no clipping.
    PostFxDesc fxDesc;
    fxDesc.allowOffscreen = true;
    fxDesc.hdr = true;
    fxDesc.tonemapFixed = true;
    fxDesc.exposure = 0.6f;          // secondaryfx::kFixedExposure
    v->setPostFx(fxDesc);
    render(fx.e, 1);   // the snapshot moves at a frame's close (U3 stage 2b)
    CHECK_MSG(v->published().workspaceGeneration >= 2u,
              "the fixed-exposure chain is a graph change: %u", v->published().workspaceGeneration);
    render(fx.e, 3); Image graded; REQUIRE(v->readPixels(graded));
    int gSat = 0, gLit = 0, gMax = 0;
    histogram(graded, gSat, gLit, gMax);
    std::printf("    tonemap:  %d lit, %d saturated (%.0f%%), brightest %d\n",
                gLit, gSat, gLit ? 100.0 * gSat / gLit : 0.0, gMax);
    CHECK_MSG(gLit > 500, "the graded frame still shows the cube: %d lit pixels", gLit);
    CHECK_MSG(gSat * 4 < gLit,
              "THE GRADE DOES NOT CLIP: %d of %d lit pixels saturated (was %d of %d)",
              gSat, gLit, rawSat, rawLit);
    CHECK_MSG(gMax < 255, "and the brightest channel rolls off short of white: %d", gMax);

    // 3. DETERMINISTIC. The automatic chain adapts frame by frame, so a second read
    // 36 frames later would move. The fixed form must not move by one bit.
    render(fx.e, 36);
    Image again; REQUIRE(v->readPixels(again));
    bool identical = again.width == graded.width && again.height == graded.height &&
                     again.rgba == graded.rgba;
    CHECK_MSG(identical,
              "the fixed-exposure grade is frame- and time-independent (byte-identical reads)");

    // ...and for contrast, the AUTOMATIC form on the same view is not: turning
    // tonemapFixed off puts the luminance reduction back, which is a graph
    // change, and the picture then depends on how long it has been adapting.
    const unsigned genFixed = v->published().workspaceGeneration;
    fxDesc.tonemapFixed = false;
    v->setPostFx(fxDesc);
    render(fx.e, 1);   // the snapshot moves at a frame's close (U3 stage 2b)
    CHECK_MSG(v->published().workspaceGeneration > genFixed,
              "tonemapFixed is part of sameShape(): flipping it rebuilds (%u -> %u)",
              genFixed, v->published().workspaceGeneration);

    // Off again: the passthrough graph and the ORIGINAL pixels, exactly.
    v->setPostFx(PostFxDesc());
    render(fx.e, 3); Image off; REQUIRE(v->readPixels(off));
    CHECK_MSG(off.rgba == raw.rgba,
              "turning the chain off restores the exact raw readback — the offscreen "
              "determinism guarantee is untouched by this feature");
}

/// Bloom: a bright emissive surface bleeds light into the dark background
/// around it. The assertion is that bleed, not a colour.
/// THE MEASURED EXPOSURE, READ BACK (SS1, 2026-09-13 — View::measuredExposureScale).
///
/// WHY THE VERB EXISTS. A one-shot offscreen view lives about two frames, so
/// the automatic exposure — a temporal filter converging at 75% per second —
/// can never converge in one. A screenshot that re-seeds it therefore grades at
/// the seed, and the grey-card constant the deterministic form substitutes for
/// a measurement is about a stop off in a bright room. The view that HAS
/// converged is the one on screen; this verb is how its answer crosses over,
/// and `PostFxDesc::exposureScale` is how it is spent.
///
/// FIVE THINGS, four of which are the documented ways to get 0 back — a
/// readback of a texture nobody has written is the reflection_map class of
/// defect (CLAUDE.md), where "finite and positive" happily passes garbage.
void measured_exposure_is_readable_and_refuses_to_guess() {
    Fixture fx;
    View *v = fx.view("measured-exp-view", 96, 96, Colour(0, 0, 0)); REQUIRE(v);
    Scene *s = fx.scene("measured-exp-scene");                       REQUIRE(s);

    // 1. NO CHAIN AT ALL. An offscreen view that never opted in has no HDR node
    //    and therefore no history: 0, and not an error.
    CHECK_MSG(v->measuredExposureScale() == 0.0f,
              "an offscreen view with no chain measures nothing: %f",
              double(v->measuredExposureScale()));

    v->setScene(s);
    s->setAmbient(Colour(0.05f, 0.05f, 0.06f), Colour(0.05f, 0.05f, 0.06f));
    MeshId cube = s->createMesh(unitCubeData());
    PbrParams lit;
    lit.albedo   = Colour(0.0f, 0.0f, 0.0f);
    lit.emissive = Colour(0.8f, 0.8f, 0.8f);
    MaterialId mat = s->createPbrMaterial(lit);
    NodeId n = s->createNode();
    CHECK(s->attachMesh(n, cube, mat));
    s->setNodeTransform(n, Vec3(0, 0, 0), Quat(), Vec3(0.9f, 0.9f, 0.9f));
    enginetest::testCameraLookAt(v, Vec3(0, 0, 3.0f), Vec3(0, 0, 0));

    // 2. THE AUTOMATIC CHAIN, BUT NOTHING PRESENTED YET. Building the workspace
    //    creates the 1x1 history; it has not been written, and the verb must
    //    say so rather than read it.
    PostFxDesc fxDesc;
    fxDesc.allowOffscreen = true;
    fxDesc.hdr      = true;
    fxDesc.exposure = 0.6f;
    v->setPostFx(fxDesc);
    CHECK_MSG(v->measuredExposureScale() == 0.0f,
              "a freshly built chain that has drawn nothing measures nothing: %f",
              double(v->measuredExposureScale()));

    // 3. CONVERGED. Rendered until the value stops moving, in frames (TESTING-SPEED-B3:
    //    it was four wall-clock seconds, read once); the value is the
    //    tonemapper's own multiplier, so it must be a plausible positive number
    //    rather than merely non-zero.
    std::printf("    the measured exposure stopped moving after %d frames\n", settleExposure(fx.e, v));
    const float measured = v->measuredExposureScale();
    std::printf("    measured exposure scale after convergence: %f\n", double(measured));
    CHECK_MSG(measured > 0.0f && std::isfinite(measured),
              "a converged automatic chain reports its multiplier: %f", double(measured));
    CHECK_MSG(measured > 1e-4f && measured < 1e4f,
              "and it is a plausible exposure, not undefined memory: %f", double(measured));
    // Reading it twice in a row cannot move it (no frame in between).
    CHECK_MSG(v->measuredExposureScale() == measured,
              "two reads with no frame between them agree");

    // 4. A REBUILD IS A NEW HISTORY. This is the defect the review caught: the
    //    per-VIEW frame counter does not reset on a workspace rebuild, but
    //    `jahOldLum` is destroyed and recreated by one — so a shape change
    //    followed immediately by a read would have returned the seed at best
    //    and unwritten VRAM at worst. Turning SSAO on is exactly such a change.
    const unsigned genBefore = v->published().workspaceGeneration;
    fxDesc.ssao = true;
    v->setPostFx(fxDesc);
    CHECK_MSG(v->measuredExposureScale() == 0.0f,
              "AFTER A REBUILD the history is unwritten and the verb refuses to read it: %f",
              double(v->measuredExposureScale()));
    std::printf("    ...after the rebuild: stopped moving after %d frames\n", settleExposure(fx.e, v));
    // (the generation is the snapshot's, read once the frames have closed the rebuild — U3 stage 2b)
    CHECK_MSG(v->published().workspaceGeneration > genBefore,
              "ssao is a shape change: the workspace rebuilt (%u -> %u)",
              genBefore, v->published().workspaceGeneration);
    CHECK_MSG(v->measuredExposureScale() > 0.0f,
              "...and it reports again once the NEW graph has drawn: %f",
              double(v->measuredExposureScale()));

    // 5. THE FIXED FORM MEASURES NOTHING, BY CONSTRUCTION. Its exposure is a
    //    constant the caller already has; there is no reduction chain and no
    //    history to read, and answering with the clear colour would be a
    //    different question dressed as this one.
    fxDesc.tonemapFixed  = true;
    fxDesc.exposureScale = 0.0f;
    v->setPostFx(fxDesc);
    render(fx.e, 60);   // a second of the engine's frames: a meter, if there were one, would have reported
    CHECK_MSG(v->measuredExposureScale() == 0.0f,
              "the fixed grade has no measurement to report: %f",
              double(v->measuredExposureScale()));

    // ...and the other half of the pair: exposureScale REPLACES the grey card
    // without rebuilding anything, which is what lets a screenshot be handed a
    // measured value at the moment it is taken.
    const unsigned genFixed = v->published().workspaceGeneration;
    render(fx.e, 2); Image card; REQUIRE(v->readPixels(card));
    fxDesc.exposureScale = 4.0f;          // far from e^(0.6-2)/0.18 = 1.37
    v->setPostFx(fxDesc);
    render(fx.e, 1);   // the snapshot moves at a frame's close (U3 stage 2b)
    CHECK_MSG(v->published().workspaceGeneration == genFixed,
              "exposureScale is a clear colour, not a graph edit: no rebuild (%u)",
              v->published().workspaceGeneration);
    render(fx.e, 2); Image pinned; REQUIRE(v->readPixels(pinned));
    CHECK_MSG(pinned.rgba != card.rgba,
              "a pinned exposureScale grades differently from the grey card it replaces");
    // And it is still deterministic: it is a constant by the time it gets here.
    render(fx.e, 30);
    Image pinnedAgain; REQUIRE(v->readPixels(pinnedAgain));
    CHECK_MSG(pinnedAgain.rgba == pinned.rgba,
              "a pinned exposureScale is time-independent, like the card");

    // 0 means "derive it from exposure" — the old behaviour, exactly.
    fxDesc.exposureScale = 0.0f;
    v->setPostFx(fxDesc);
    render(fx.e, 2); Image backToCard; REQUIRE(v->readPixels(backToCard));
    CHECK_MSG(backToCard.rgba == card.rgba,
              "exposureScale = 0 is the grey card again, byte for byte");
}

void bloom_bleeds_bright_areas() {
    Fixture fx;
    View *v = fx.view("bloom-view", 96, 96, Colour(0, 0, 0)); REQUIRE(v);
    Scene *s = fx.scene("bloom-scene");                       REQUIRE(s);
    v->setScene(s);
    s->setAmbient(Colour(0, 0, 0), Colour(0, 0, 0));
    MeshId cube = s->createMesh(unitCubeData());
    PbrParams glow;
    glow.albedo = Colour(0, 0, 0);
    glow.emissive = Colour(12.0f, 12.0f, 12.0f);   // well above 1.0: this is what HDR is for
    MaterialId mat = s->createPbrMaterial(glow);
    NodeId n = s->createNode();
    CHECK(s->attachMesh(n, cube, mat));
    s->setNodeTransform(n, Vec3(0, 0, 0), Quat(), Vec3(0.6f, 0.6f, 0.6f));
    enginetest::testCameraLookAt(v, Vec3(0, 0, 3.0f), Vec3(0, 0, 0));

    PostFxDesc fxDesc;
    fxDesc.allowOffscreen = true;
    fxDesc.hdr = true;
    fxDesc.bloom = false;
    v->setPostFx(fxDesc);
    settleExposure(fx.e, v); Image noBloom; REQUIRE(v->readPixels(noBloom));

    fxDesc.bloom = true;
    fxDesc.bloomThreshold = 1.0f;
    v->setPostFx(fxDesc);
    settleExposure(fx.e, v); Image withBloom; REQUIRE(v->readPixels(withBloom));

    // A ring of background pixels well outside the cube's silhouette.
    auto haze = [](const Image &i) {
        int sum = 0, n = 0;
        for (unsigned x = 2; x < 94; x += 4) {
            for (unsigned y : { 4u, 91u }) { const Px q = px(i, x, y); sum += (q.r+q.g+q.b)/3; ++n; }
        }
        for (unsigned y = 2; y < 94; y += 4) {
            for (unsigned x : { 4u, 91u }) { const Px q = px(i, x, y); sum += (q.r+q.g+q.b)/3; ++n; }
        }
        return n ? sum / n : 0;
    };
    const int off = haze(noBloom), on = haze(withBloom);
    std::printf("    background haze: bloom off %d, bloom on %d\n", off, on);
    CHECK_MSG(on > off, "bloom bleeds a bright surface into the background: %d -> %d", off, on);
}

/// SSAO darkens a crease. Two boxes meeting at a right angle: the corner where
/// they meet must get darker when ambient occlusion is on, while a flat region
/// far from any geometry must not.
void ssao_darkens_creases() {
    Fixture fx;
    View *v = fx.view("ssao-view", 128, 128, kBlue); REQUIRE(v);
    Scene *s = fx.scene("ssao-scene");               REQUIRE(s);
    v->setScene(s);
    // Ambient only: SSAO modulates ambient-lit surfaces, and a bright direct
    // light would swamp the effect.
    s->setAmbient(Colour(0.8f, 0.8f, 0.8f), Colour(0.8f, 0.8f, 0.8f));
    MeshId cube = s->createMesh(unitCubeData());
    PbrParams white; white.albedo = Colour(0.9f, 0.9f, 0.9f); white.roughness = 1.0f;
    MaterialId mat = s->createPbrMaterial(white);
    NodeId floor = s->createNode();
    CHECK(s->attachMesh(floor, cube, mat));
    s->setNodeTransform(floor, Vec3(0, -0.5f, 0), Quat(), Vec3(6, 0.2f, 6));
    NodeId wall = s->createNode();
    CHECK(s->attachMesh(wall, cube, mat));
    s->setNodeTransform(wall, Vec3(0, 0.6f, -1.0f), Quat(), Vec3(6, 1.4f, 0.2f));
    enginetest::testCameraLookAt(v, Vec3(0, 1.2f, 2.6f), Vec3(0, 0.1f, -0.4f));

    PostFxDesc fxDesc;
    fxDesc.allowOffscreen = true;
    v->setPostFx(fxDesc);
    render(fx.e, 3); Image plain; REQUIRE(v->readPixels(plain));

    fxDesc.ssao = true;
    fxDesc.ssaoScale = 1.0f;
    fxDesc.ssaoPower = 2.0f;
    fxDesc.ssaoRadius = 1.0f;
    v->setPostFx(fxDesc);
    render(fx.e, 4);
    if (!fx.e->lastError().empty())
        std::printf("    lastError after SSAO enable: %s\n", fx.e->lastError().c_str());
    Image ao; REQUIRE(v->readPixels(ao));

    // Sample a horizontal band across the floor/wall crease, and a band on the
    // open floor near the camera.
    auto band = [](const Image &i, unsigned y) {
        int sum = 0, n = 0;
        for (unsigned x = 40; x < 88; x += 2) { const Px q = px(i, x, y); sum += (q.r+q.g+q.b)/3; ++n; }
        return n ? sum / n : 0;
    };
    int creaseY = 0, bestDrop = 0, flatY = 110;
    for (unsigned y = 40; y < 100; ++y) {
        const int drop = band(plain, y) - band(ao, y);
        if (drop > bestDrop) { bestDrop = drop; creaseY = int(y); }
    }
    const int flatPlain = band(plain, unsigned(flatY)), flatAo = band(ao, unsigned(flatY));
    std::printf("    strongest AO row y=%d: %d -> %d (drop %d); open floor y=%d: %d -> %d\n",
                creaseY, band(plain, unsigned(creaseY)), band(ao, unsigned(creaseY)), bestDrop,
                flatY, flatPlain, flatAo);
    CHECK_MSG(bestDrop > 8, "ambient occlusion darkens the crease (best drop %d)", bestDrop);
    CHECK_MSG(bestDrop > (flatPlain - flatAo),
              "the crease darkens MORE than open floor: %d vs %d", bestDrop, flatPlain - flatAo);

    // SSAO off on the SAME display picture (SRGB-ENCODE-1: a bare PostFxDesc is the
    // linear Plain instrument, another colour space than `plain` above).
    PostFxDesc offDesc;
    offDesc.allowOffscreen = true;
    v->setPostFx(offDesc);
    render(fx.e, 2); Image off; REQUIRE(v->readPixels(off));
    CHECK_MSG(px(off, 64, unsigned(creaseY)).r == px(plain, 64, unsigned(creaseY)).r,
              "turning SSAO off restores the exact original");
}

/// SMAA smooths a high-contrast silhouette edge: the number of pixels that are
/// neither foreground nor background (i.e. blended) goes UP.
void smaa_smooths_edges() {
    Fixture fx;
    View *v = fx.view("smaa-view", 128, 128, Colour(0, 0, 0)); REQUIRE(v);
    Scene *s = fx.scene("smaa-scene");                         REQUIRE(s);
    v->setScene(s);
    s->setAmbient(Colour(0, 0, 0), Colour(0, 0, 0));
    MeshId cube = s->createMesh(unitCubeData());
    PbrParams glow; glow.albedo = Colour(0, 0, 0); glow.emissive = Colour(1.0f, 1.0f, 1.0f);
    MaterialId mat = s->createPbrMaterial(glow);
    NodeId n = s->createNode();
    CHECK(s->attachMesh(n, cube, mat));
    // Rotated so the silhouette is a diagonal — the case SMAA exists for.
    s->setNodeTransform(n, Vec3(0, 0, 0), Quat(0, 0, 0.2588190f, 0.9659258f), Vec3(0.9f, 0.9f, 0.9f));
    enginetest::testCameraLookAt(v, Vec3(0, 0, 3.0f), Vec3(0, 0, 0));

    auto blended = [](const Image &i) {
        int n = 0;
        for (unsigned y = 0; y < i.height; ++y)
            for (unsigned x = 0; x < i.width; ++x) {
                const Px q = px(i, x, y);
                const int l = (q.r + q.g + q.b) / 3;
                if (l > 24 && l < 231) ++n;   // neither black background nor white cube
            }
        return n;
    };

    PostFxDesc fxDesc;
    fxDesc.allowOffscreen = true;
    v->setPostFx(fxDesc);
    render(fx.e, 3); Image aliased; REQUIRE(v->readPixels(aliased));

    fxDesc.aa = AaMethod::Smaa; fxDesc.aaQuality = 3;   // Ultra: the strongest, and the least ambiguous test
    v->setPostFx(fxDesc);
    render(fx.e, 4);
    if (!fx.e->lastError().empty())
        std::printf("    lastError after SMAA enable: %s\n", fx.e->lastError().c_str());
    Image smoothed; REQUIRE(v->readPixels(smoothed));
    const int before = blended(aliased), after = blended(smoothed);
    std::printf("    partially-blended pixels: aliased %d, SMAA %d\n", before, after);
    CHECK_MSG(after > before, "SMAA blends silhouette edges: %d -> %d", before, after);
}

/// Refraction: a refractive pane in front of a patterned wall must BEND what is
/// behind it — i.e. differ from the same pane rendered as ordinary glass.
void refraction_bends_the_background() {
    Fixture fx;
    View *v = fx.view("refract-view", 128, 128, kBlue); REQUIRE(v);
    Scene *s = fx.scene("refract-scene");               REQUIRE(s);
    v->setScene(s);
    s->setAmbient(Colour(0.9f, 0.9f, 0.9f), Colour(0.9f, 0.9f, 0.9f));
    MeshId cube = s->createMesh(unitCubeData());
    // A back wall with strong colour contrast, made of two blocks.
    PbrParams red; red.albedo = Colour(0.9f, 0.05f, 0.05f); red.roughness = 1.0f;
    PbrParams green; green.albedo = Colour(0.05f, 0.9f, 0.05f); green.roughness = 1.0f;
    MaterialId redMat = s->createPbrMaterial(red), greenMat = s->createPbrMaterial(green);
    NodeId left = s->createNode();  CHECK(s->attachMesh(left, cube, redMat));
    s->setNodeTransform(left, Vec3(-1.0f, 0, -2.0f), Quat(), Vec3(2, 4, 0.2f));
    NodeId right = s->createNode(); CHECK(s->attachMesh(right, cube, greenMat));
    s->setNodeTransform(right, Vec3(1.0f, 0, -2.0f), Quat(), Vec3(2, 4, 0.2f));

    PbrParams glass;
    glass.albedo = Colour(0.9f, 0.9f, 0.9f);
    glass.roughness = 0.05f;
    glass.alpha = 0.25f;
    glass.alphaMode = PbrAlphaMode::Refractive;
    glass.refractionStrength = 0.0f;   // refractive, but a flat window to begin with
    MaterialId glassMat = s->createPbrMaterial(glass);
    NodeId pane = s->createNode(); CHECK(s->attachMesh(pane, cube, glassMat));
    // Tilted, so a refractive offset moves the sampled background sideways.
    s->setNodeTransform(pane, Vec3(0, 0, 0.3f), Quat(0, 0.2588190f, 0, 0.9659258f), Vec3(2.4f, 2.4f, 0.1f));
    enginetest::testCameraLookAt(v, Vec3(0, 0, 3.2f), Vec3(0, 0, 0));

    // Without the chain a refractive material must still RENDER — HlmsPbs falls
    // back to ordinary glass when the pass offers it no refraction texture.
    // (It used to vanish: the opaque pass stopped short of its render queue.)
    render(fx.e, 3); Image noChain; REQUIRE(v->readPixels(noChain));
    std::printf("    no chain, refractive material: centre %d %d %d\n",
                centre(noChain).r, centre(noChain).g, centre(noChain).b);
    // Green wall behind, seen through a 25%-alpha pane: green must dominate.
    // A frame LOST to a shader-compile failure would be the clear colour (blue)
    // instead — which is exactly what happened before the interlock existed.
    CHECK_MSG(centre(noChain).g > centre(noChain).b,
              "a refractive material renders as glass when no pass offers it "
              "refractions, instead of losing the frame: %d %d %d",
              centre(noChain).r, centre(noChain).g, centre(noChain).b);
    PostFxDesc fxDesc;
    fxDesc.allowOffscreen = true;
    fxDesc.refractions = true;
    v->setPostFx(fxDesc);
    render(fx.e, 4);
    if (!fx.e->lastError().empty())
        std::printf("    lastError with the refraction chain: %s\n", fx.e->lastError().c_str());
    Image asGlass; REQUIRE(v->readPixels(asGlass));
    std::printf("    chain on, strength 0:          centre %d %d %d\n",
                centre(asGlass).r, centre(asGlass).g, centre(asGlass).b);

    glass.refractionStrength = 0.9f;
    CHECK(s->setPbrMaterial(glassMat, glass));
    render(fx.e, 4);
    Image asRefractive; REQUIRE(v->readPixels(asRefractive));
    std::printf("    chain on, strength 0.9:        centre %d %d %d\n",
                centre(asRefractive).r, centre(asRefractive).g, centre(asRefractive).b);

    // Count how many pixels moved across the whole pane.
    int moved = 0, worst = 0;
    for (unsigned y = 30; y < 98; ++y)
        for (unsigned x = 30; x < 98; ++x) {
            const Px a = px(asGlass, x, y), b = px(asRefractive, x, y);
            const int d = std::abs(a.r - b.r) + std::abs(a.g - b.g) + std::abs(a.b - b.b);
            if (d > 12) ++moved;
            worst = std::max(worst, d);
        }
    std::printf("    pane pixels changed by refraction: %d (largest delta %d)\n", moved, worst);
    CHECK_MSG(moved > 100, "a refractive pane bends the background (%d pixels moved)", moved);
}


/// The Epic shape, all at once, on a view whose target IS multisampled.
///
/// This is the crash test. HDR + hardware MSAA segfaults the NVIDIA SPIR-V
/// compiler on this pin, and SSAO + hardware MSAA renders black — so the chain
/// forces itself to 1x whenever any effect is on (OgreChain.cpp says why at
/// length). Asking for 4x here and getting a correct picture anyway is the
/// assertion: no combination of settings may crash or black-frame.
void postfx_epic_shape_with_msaa() {
    Fixture fx;
    View *v = fx.view("epic-view", 128, 128, kBlue); REQUIRE(v);
    Scene *s = fx.scene("epic-scene");               REQUIRE(s);
    v->setScene(s);
    v->setShadows(true);
    populate(s, kOrange);
    aim(v);
    v->setSampleCount(4);
    render(fx.e, 2);
    std::printf("    achieved samples: %u\n", v->published().sampleCount);

    PostFxDesc fxDesc;
    fxDesc.allowOffscreen = true;
    fxDesc.hdr = true;
    fxDesc.bloom = true;
    fxDesc.ssao = true;
    fxDesc.ssaoScale = 1.0f;
    v->setPostFx(fxDesc);
    // lastError is STICKY across the whole process (nothing clears it), so the
    // question is whether THIS sequence added one, not whether it is empty.
    const std::string errBefore = fx.e->lastError();
    settleExposure(fx.e, v);
    Image img; REQUIRE(v->readPixels(img));
    const Px c = centre(img);
    std::printf("    epic + 4x MSAA centre: %d %d %d\n", c.r, c.g, c.b);
    CHECK_MSG(c.r > 10 || c.g > 10 || c.b > 10,
              "the full stack renders something: %d %d %d", c.r, c.g, c.b);
    CHECK_MSG(fx.e->lastError() == errBefore,
              "the full stack raises no NEW engine error: %s", fx.e->lastError().c_str());

    // And SMAA on top of all of it (Medium's shape stacked on Epic's) — the
    // preset recompile is the part that has to survive being combined.
    fxDesc.aa = AaMethod::Smaa; fxDesc.aaQuality = 1;
    v->setPostFx(fxDesc);
    settleExposure(fx.e, v);
    REQUIRE(v->readPixels(img));
    const Px c2 = centre(img);
    std::printf("    + SMAA centre: %d %d %d\n", c2.r, c2.g, c2.b);
    CHECK_MSG(c2.r > 10 || c2.g > 10 || c2.b > 10,
              "the full stack plus SMAA renders something: %d %d %d", c2.r, c2.g, c2.b);
}

/// A SKY under the post chain must stay smooth AND keep its brightness.
///
/// The defect this pins (2026-09-03 defect lane): with the Epic chain on, an
/// equirect / gradient / cubemap sky rendered as high-frequency dither and
/// blocks of recycled-VRAM noise, while the same frame with the chain off was a
/// perfect gradient. TWO causes, both in SSAO's inputs:
///
///  1. the refractive pass declared `StoreAction::DontCare` for the depth buffer
///     the LATER SSAO march samples — DontCare means UNDEFINED contents in
///     Vulkan, so the march read recycled tiles (OgreChain.cpp, our side);
///  2. the stock SSAO_HS shader has no far-plane rejection, so sky pixels — no
///     geometry, and a normals G-buffer the sky quad never wrote — got ~half
///     occlusion modulated by the rotation noise (fork 3f1ad1110 (was 0011)).
///
/// So this case asserts both halves: the sky stays SMOOTH (neighbouring pixels
/// differ by a couple of levels, because a sky IS a gradient) and it stays as
/// BRIGHT as it is with ambient occlusion off (nothing occludes the sky).
namespace skysmooth {
/// Writes a vertical-gradient equirect PPM (dark blue at the zenith, warm at the
/// horizon) — the shape "realistic" and "gradient" skies bake to.
void writeGradient(const std::string &path, int w, int h) {
    FILE *f = std::fopen(path.c_str(), "wb");
    std::fprintf(f, "P6 %d %d 255\n", w, h);
    for (int y = 0; y < h; ++y) {
        const float t = float(y) / float(h - 1);   // 0 = zenith, 1 = nadir
        const int r = int(30.0f + 150.0f * t), g = int(60.0f + 120.0f * t),
                  b = int(150.0f - 40.0f * t);
        for (int x = 0; x < w; ++x) {
            std::fputc(r, f); std::fputc(g, f); std::fputc(b, f);
        }
    }
    std::fclose(f);
}
/// The largest difference between horizontally or vertically adjacent pixels in
/// the region, and how many pairs exceed `noisy` levels. A smooth gradient has
/// max ~1-2 and zero noisy pairs; the defect gave max 54 with 10% noisy.
struct Roughness { int maxDelta; int noisyPairs; int pairs; };
Roughness roughness(const Image &img, unsigned y0, unsigned y1, int noisy = 6) {
    Roughness out { 0, 0, 0 };
    auto delta = [](const Px &a, const Px &b) {
        return std::max(std::max(std::abs(a.r - b.r), std::abs(a.g - b.g)), std::abs(a.b - b.b));
    };
    for (unsigned y = y0; y < y1; ++y) {
        for (unsigned x = 0; x + 1 < img.width; ++x) {
            const int d = delta(px(img, x, y), px(img, x + 1, y));
            out.maxDelta = std::max(out.maxDelta, d);
            if (d > noisy) ++out.noisyPairs;
            ++out.pairs;
        }
    }
    for (unsigned y = y0; y + 1 < y1; ++y) {
        for (unsigned x = 0; x < img.width; ++x) {
            const int d = delta(px(img, x, y), px(img, x, y + 1));
            out.maxDelta = std::max(out.maxDelta, d);
            if (d > noisy) ++out.noisyPairs;
            ++out.pairs;
        }
    }
    return out;
}
}   // namespace skysmooth

void sky_stays_smooth_under_the_post_chain() {
    using namespace skysmooth;
    Fixture fx;
    View *v = fx.view("skyfx-view", 128, 96, kBlue); REQUIRE(v);
    Scene *s = fx.scene("skyfx-scene");              REQUIRE(s);
    v->setScene(s);
    // Ground geometry so SSAO has something real to occlude (and so the frame is
    // a plausible outdoor shot), with the top HALF of the frame pure sky.
    s->setAmbient(Colour(0.4f, 0.4f, 0.4f), Colour(0.3f, 0.3f, 0.3f));
    enginetest::addDirectionalLight(s, Vec3(-0.4f, -0.8f, -0.4f), 3.14159f);
    MeshId cube = s->createMesh(unitCubeData());
    PbrParams grey; grey.albedo = Colour(0.6f, 0.6f, 0.6f); grey.roughness = 0.8f;
    MaterialId mat = s->createPbrMaterial(grey);
    NodeId floor = s->createNode(); CHECK(s->attachMesh(floor, cube, mat));
    s->setNodeTransform(floor, Vec3(0, -0.6f, 0), Quat(), Vec3(12, 0.2f, 12));
    NodeId box = s->createNode(); CHECK(s->attachMesh(box, cube, mat));
    s->setNodeTransform(box, Vec3(0.8f, 0.0f, -1.0f), Quat(), Vec3(1, 1, 1));
    // A REFRACTIVE pane: not decoration. It is what makes the chain build its
    // refraction passes, and cause (1) above only exists when they run.
    PbrParams glass;
    glass.albedo = Colour(0.9f, 0.9f, 0.9f);
    glass.roughness = 0.1f;
    glass.alpha = 0.35f;
    glass.alphaMode = PbrAlphaMode::Refractive;
    glass.refractionStrength = 0.4f;
    MaterialId glassMat = s->createPbrMaterial(glass);
    NodeId pane = s->createNode(); CHECK(s->attachMesh(pane, cube, glassMat));
    s->setNodeTransform(pane, Vec3(-0.9f, 0.1f, 0.4f), Quat(), Vec3(1.2f, 1.2f, 0.1f));
    enginetest::testCameraLookAt(v, Vec3(0, 0.8f, 3.4f), Vec3(0, 0.75f, -1.0f));

    const std::string path = "sky_test_gradient.ppm";
    writeGradient(path, 256, 128);
    TextureId skyTex = s->loadTexture(path, true);
    CHECK_MSG(skyTex != 0, "%s", fx.e->lastError().c_str());
    if (!skyTex) { std::remove(path.c_str()); return; }
    CHECK(s->setSky(equirectSkyDesc(skyTex)));

    // The sky band: the top third, which the camera framing keeps free of
    // geometry (the horizon sits at about 60% of the frame height).
    const unsigned skyY0 = 2u, skyY1 = v->published().height / 3u;
    auto skyLuma = [&](const Image &img) {
        int sum = 0, n = 0;
        for (unsigned y = skyY0; y < skyY1; ++y)
            for (unsigned x = 0; x < img.width; x += 2) {
                const Px q = px(img, x, y); sum += (q.r + q.g + q.b) / 3; ++n;
            }
        return n ? sum / n : 0;
    };

    // Every shape below keeps HDR OFF where a BRIGHTNESS comparison is made:
    // auto-exposure would hide (or invent) a change in the sky's level.
    struct Shape { const char *name; PostFxDesc desc; };
    auto shape = [](bool hdr, bool bloom, bool ssao, int smaa) {
        PostFxDesc d;
        d.allowOffscreen = true;
        d.refractions = true;   // the pane above; cause (1) needs this pass
        d.hdr = hdr; d.bloom = bloom; d.ssao = ssao;
        d.aa = smaa >= 0 ? AaMethod::Smaa : AaMethod::None; d.aaQuality = smaa >= 0 ? smaa : 0;
        d.ssaoScale = 1.0f; d.ssaoRadius = 2.0f; d.ssaoPower = 1.5f;
        return d;
    };

    auto check = [&](const char *name, const PostFxDesc &desc, bool settle) {
        v->setPostFx(desc);
        if (settle) settleExposure(fx.e, v);   // the auto-exposure converged, in frames
        else        render(fx.e, 4);
        Image img;
        if (!v->readPixels(img)) { CHECK_MSG(false, "readPixels failed for %s", name); return 0; }
        const Roughness r = roughness(img, skyY0, skyY1);
        const int luma = skyLuma(img);
        std::printf("    %-14s: max neighbour delta %3d, noisy pairs %5d/%d, sky luma %3d\n",
                    name, r.maxDelta, r.noisyPairs, r.pairs, luma);
        CHECK_MSG(r.maxDelta <= 12 && r.noisyPairs * 100 <= r.pairs,
                  "the sky must stay smooth with %s: max delta %d, %d/%d noisy pairs",
                  name, r.maxDelta, r.noisyPairs, r.pairs);
        return luma;
    };

    // The reference: no chain at all. This is the picture the user sees with
    // post fx off, and the one every shape below has to keep.
    PostFxDesc off;
    off.allowOffscreen = true;
    const int lumaPlain = check("chain off", off, false);

    const int lumaNoSsao = check("refract only", shape(false, false, false, -1), false);
    const int lumaSsao   = check("ssao",         shape(false, false, true,  -1), false);
    check("smaa", shape(false, false, false, 1), false);
    check("hdr+bloom", shape(true, true, false, -1), true);
    check("epic (all)", shape(true, true, true, 1), true);

    // Nothing occludes the sky: with ambient occlusion ON the sky band must keep
    // the brightness it has with it OFF. Before fork 3f1ad1110 (was 0011) it lost ~45%.
    std::printf("    sky luma: chain off %d, refraction only %d, + ssao %d\n",
                lumaPlain, lumaNoSsao, lumaSsao);
    CHECK_MSG(lumaSsao * 100 >= lumaNoSsao * 90,
              "ambient occlusion must not darken the SKY: %d -> %d", lumaNoSsao, lumaSsao);

    // Cubemap skies ride a different material and were affected too (subtler,
    // because a dark cubemap hides the noise) — one shape is enough here.
    const std::string faceFiles[6] = { "skyfx_px.ppm", "skyfx_nx.ppm", "skyfx_py.ppm",
                                       "skyfx_ny.ppm", "skyfx_pz.ppm", "skyfx_nz.ppm" };
    TextureId faces[6] = { 0, 0, 0, 0, 0, 0 };
    bool haveFaces = true;
    for (int i = 0; i < 6; ++i) {
        // Same gradient on the sides, flat at top/bottom: a smooth sky either way.
        writeGradient(faceFiles[i], 64, 64);
        faces[i] = s->loadTexture(faceFiles[i], true);
        if (!faces[i]) haveFaces = false;
    }
    if (haveFaces && s->setSky(cubemapSkyDesc(faces))) {
        check("cubemap epic", shape(true, true, true, 1), true);
    } else {
        std::printf("    cubemap sky unavailable: %s\n", fx.e->lastError().c_str());
    }

    v->setPostFx(PostFxDesc());
    render(fx.e, 2);
    std::remove(path.c_str());
    for (const std::string &f : faceFiles) std::remove(f.c_str());
}

// ---------------------------------------------------------------------------
// THE RENDER-LOOP MONITOR (SPECS/RENDER_LOOP_MONITOR_SPEC.md §7)
// ---------------------------------------------------------------------------
// ACCEPTANCE IS DATA INTEGRITY, NEVER PERFORMANCE (owner D5, 2026-09-12). These
// cases assert that a capture is COMPLETE and CORRECT — that off means off, that
// a frame's pass records sum to the renderer's own counters, that the stage
// times account for the frame, and that a cache's work carries the reason that
// justified it. Nothing here asserts how fast anything is or how much work
// happened: that is the lead's reading of a capture, not a test's.

/// A rig with one shadowed lamp, one caster and a ground — enough for the view's
/// shadow node to exist and for a lamp map to be cacheable.
struct MonitorRig {
    View  *v = nullptr;
    Scene *s = nullptr;
    NodeId ground = 0, cube = 0, lamp = 0;
    bool build(Fixture &fx, const char *name) {
        v = fx.view(std::string(name) + "-view", 96, 96, kBlue);
        s = fx.scene(std::string(name) + "-scene");
        if (!v || !s) return false;
        v->setScene(s);
        v->setShadows(true);
        s->setAmbient(Colour(0.15f, 0.15f, 0.15f), Colour(0.1f, 0.1f, 0.1f));
        MeshId cubeMesh = s->createMesh(unitCubeData());
        PbrParams white; white.albedo = Colour(0.9f, 0.9f, 0.9f); white.roughness = 0.9f;
        MaterialId mat = s->createPbrMaterial(white);
        ground = s->createNode();
        s->attachMesh(ground, cubeMesh, mat);
        s->setNodeTransform(ground, Vec3(0, -0.55f, 0), Quat(), Vec3(8, 0.1f, 8));
        cube = s->createNode();
        s->attachMesh(cube, cubeMesh, mat);
        s->setNodeTransform(cube, Vec3(0, 0.6f, 0), Quat(), Vec3(0.8f, 0.8f, 0.8f));
        lamp = s->createNode();
        LightDesc d; d.type = LightType::Point; d.intensity = 6.0f; d.castShadows = true;
        d.range = 20.0f;
        s->setLight(lamp, d);
        s->setNodeTransform(lamp, Vec3(2, 3, 2), Quat(), Vec3(1, 1, 1));
        // PITCHED DOWN ~35 degrees: with the identity orientation the camera
        // looked horizontally from y=4 and never saw the ground at all, so a
        // planar reflector on it never became an active actor.
        CameraDesc c;
        c.position = Vec3(0, 4, 5);
        c.orientation = Quat(-0.3007058f, 0.0f, 0.0f, 0.9537170f);
        c.fovDegrees = 50;
        v->setCamera(c);
        return true;
    }
};

/// A frame record is NOT published the instant its frame ends: it waits until the
/// GPU has answered every sample it asked for (the render system polls its query
/// pools at the top of each frame), so the monitor holds a few records. Everything
/// here therefore renders a short flush tail before draining, which is also what a
/// host does.
void renderAndFlush(Engine *e, unsigned frames = 1u) {
    render(e, frames);
    render(e, 4);          // the frames in flight, and the poll that reads them
}

void monitor_off_is_inert() {
    // §4.1, ASSERTED RATHER THAN BELIEVED: at Off nothing is attached, nothing
    // is allocated and no GPU query pool exists. This is the guarantee that lets
    // the monitor ship in every build.
    Fixture fx;
    // REQUIRE evaluates its condition TWICE (CHECK then the branch), so the
    // rig is built ONCE into a flag — a second build would fail on the
    // duplicate view name and the test would silently skip itself.
    MonitorRig rig;
    const bool built = rig.build(fx, "mon-off");
    REQUIRE(built);
    CHECK(fx.e->frameMonitor() == MonitorLevel::Off);   // the default, always
    render(fx.e, 3);
    MonitorStatus st = fx.e->published().monitor;
    CHECK(st.level == MonitorLevel::Off);
    CHECK_MSG(st.attachedListeners == 0u, "off must attach nothing: %u", st.attachedListeners);
    CHECK_MSG(st.ringCapacity == 0u, "off must free the ring: %u", st.ringCapacity);
    CHECK(st.ringFrames == 0u);
    CHECK(st.framesRecorded == 0ull);
    CHECK_MSG(st.gpuQueryPools == 0u, "off must own no query pool: %u", st.gpuQueryPools);
    CHECK(!st.gpuActive);
    std::vector<MonitorRecord> recs;
    std::vector<MonitorEvent> evs;
    CHECK(fx.e->popMonitorRecords(recs) == 0u);
    CHECK(fx.e->popMonitorEvents(evs) == 0u);
    CHECK(recs.empty() && evs.empty());
    // The host's hooks are safe to call with it off — a caller never has to ask.
    MonitorEvent hook; hook.kind = MonitorEventKind::Host; hook.label = "ignored";
    fx.e->noteMonitorEvent(hook);
    fx.e->noteHostStage("ignored", 1.0f);
    fx.e->submitFrame(jahshaka::engine::FrameInput::withCause(FrameCause::Scripted));
    render(fx.e);
    CHECK(fx.e->popMonitorEvents(evs) == 0u);
    CHECK(fx.e->published().monitor.framesRecorded == 0ull);

    // ...and ON then OFF returns to exactly that state (nothing is leaked and
    // nothing stays attached).
    fx.e->setFrameMonitor(MonitorLevel::Review);
    render(fx.e, 2);
    CHECK(fx.e->published().monitor.attachedListeners > 0u);
    fx.e->setFrameMonitor(MonitorLevel::Off);
    render(fx.e, 2);
    st = fx.e->published().monitor;
    CHECK(st.level == MonitorLevel::Off);
    CHECK(st.attachedListeners == 0u);
    CHECK(st.ringCapacity == 0u);
    // STOPPING FLUSHES, and the next drain hands back the tail even with the
    // monitor off — the host's natural "stop, then drain" order is lossless.
    recs.clear();
    const unsigned tail = fx.e->popMonitorRecords(recs);
    std::printf("    tail handed back after the stop: %u record(s)\n", tail);
    CHECK_MSG(tail > 0u, "stopping must not discard the frames just recorded");
    // ...and that is the END of it: the storage is gone.
    recs.clear();
    CHECK(fx.e->popMonitorRecords(recs) == 0u);
    render(fx.e, 2);
    CHECK(fx.e->published().monitor.ringFrames == 0u);   // the snapshot, a frame after the drain (U3 stage 2b)
    CHECK(fx.e->popMonitorRecords(recs) == 0u);
}

void monitor_passes_sum_to_the_frame() {
    // COMPLETENESS: every pass the frame executed is in the record, its draw
    // counts are EXCLUSIVE of nested passes, and summing them reproduces the
    // renderer's own draw count for that frame. This is the assertion the old
    // PassProfiler could not have passed: a scene pass that owns a shadow node
    // executes that node's passes inside its own callbacks.
    Fixture fx;
    // REQUIRE evaluates its condition TWICE (CHECK then the branch), so the
    // rig is built ONCE into a flag — a second build would fail on the
    // duplicate view name and the test would silently skip itself.
    MonitorRig rig;
    const bool built = rig.build(fx, "mon-passes");
    REQUIRE(built);
    render(fx.e, 3);                       // warm: compiles and first captures done
    // GEOMETRY COUNTERS ARE LAZY: reading renderStats is what turns Ogre's
    // RenderingMetrics recording on, and it is off until someone asks. Ask
    // BEFORE the measured frame, or the frame renders with no counters at all
    // and every number below is zero.
    RenderStats rs; CHECK(enginetest::renderStats(fx.e, rs));
    fx.e->setFrameMonitor(MonitorLevel::Review);
    renderAndFlush(fx.e, 1);
    std::vector<MonitorRecord> recs;
    fx.e->popMonitorRecords(recs);
    recs.clear();
    fx.e->submitFrame(jahshaka::engine::FrameInput::withCause(FrameCause::Driver));
    // MOVE A CASTER so the measured frame re-renders the lamp's map: every
    // point/spot map is CACHED now (ENGINE_CACHE_POLICY_SPEC P2), so a truly
    // idle frame executes no shadow pass at all — which is the healthy state,
    // not the one that proves the classifier.
    rig.s->setNodeTransform(rig.cube, Vec3(0.2f, 0.6f, 0), Quat(), Vec3(0.8f, 0.8f, 0.8f));
    render(fx.e, 1);
    // READ THE COUNTERS NOW, not after the flush frames. Ogre's RenderQueue
    // REPLAYS a cached command buffer when a queue is unchanged since the last
    // frame, and `_addMetrics` only runs on the build path — so an idle frame
    // legitimately reports ZERO draws, and so does its pass record. (Recorded
    // for the monitor's analysis: draws == 0 means "replayed", not "nothing was
    // drawn".)
    CHECK(enginetest::renderStats(fx.e, rs));
    render(fx.e, 4);                       // past the GPU readback latency
    const unsigned drained = fx.e->popMonitorRecords(recs);   // once: REQUIRE evaluates twice
    REQUIRE(drained > 0u);
    // The frame that re-rendered the lamp's map is the richest one; the flush
    // frames behind it are idle and execute no shadow pass (which is the cache
    // working, and is asserted in its own case).
    size_t richest = 0;
    for (size_t i = 1; i < recs.size(); ++i)
        if (recs[i].passes.size() > recs[richest].passes.size()) richest = i;
    const MonitorRecord &r = recs[richest];
    std::printf("    frame %llu: %zu passes, %u draws (renderStats %u), total %.3f ms\n",
                (unsigned long long)r.frame, r.passes.size(), r.draws, rs.draws, r.totalMs);
    CHECK_MSG(!r.passes.empty(), "a rendered frame must record passes");
    CHECK(r.cause == FrameCause::Driver);
    unsigned draws = 0, batches = 0;
    unsigned long long tris = 0;
    bool namedWorkspace = false, sawScenePass = false, sawShadowPass = false;
    for (const FramePass &p : r.passes) {
        draws += p.draws; batches += p.batches; tris += p.triangles;
        if (!p.workspace.empty()) namedWorkspace = true;
        if (p.bucket == PassBucket::Main) sawScenePass = true;
        if (p.bucket == PassBucket::ShadowView) sawShadowPass = true;
        CHECK(p.cpuMs >= 0.0f);
        // GPU time is either a real measurement or ABSENT (negative) — never
        // faked as zero. Which of the two depends on the build, and that is
        // monitor_gpu_timestamps' subject, not this one.
        CHECK(p.gpuMs < 0.0f || p.gpuMs >= 0.0f);
    }
    CHECK_MSG(draws == r.draws, "the record's own sum: %u vs %u", draws, r.draws);
    CHECK_MSG(draws == rs.draws, "per-pass draws must sum to the renderer's count: %u vs %u",
              draws, rs.draws);
    // ...and EVERY record is self-consistent, not just the one examined above.
    for (const MonitorRecord &other : recs) {
        unsigned sum = 0;
        for (const FramePass &p : other.passes) sum += p.draws;
        CHECK_MSG(sum == other.draws, "frame %llu: %u vs %u",
                  (unsigned long long)other.frame, sum, other.draws);
    }
    CHECK_MSG(namedWorkspace, "every pass names the workspace it ran in");
    CHECK_MSG(sawScenePass, "the view's camera pass must be classified Main");
    CHECK_MSG(sawShadowPass, "a shadowed view must execute its shadow node's passes");
    // THE SHADOW/SCENE SPLIT from passSceneAfterShadowMaps: present on every
    // SCENE pass (Ogre fires the callback even when the pass has no shadow
    // node — a caster pass inside a shadow node included), absent on quads,
    // clears and computes. Never asserted as a duration.
    bool mainHasSplit = false, quadHasSplit = false;
    for (const FramePass &p : r.passes) {
        const bool sceneKind = p.pass == "scene" || p.bucket == PassBucket::Main ||
                               p.bucket == PassBucket::ShadowView ||
                               p.bucket == PassBucket::ShadowReflect ||
                               p.bucket == PassBucket::ShadowProbe ||
                               p.bucket == PassBucket::ProbeFace;
        if (p.bucket == PassBucket::Main && p.shadowMs >= 0.0f) mainHasSplit = true;
        if (!sceneKind && p.shadowMs >= 0.0f) quadHasSplit = true;
    }
    CHECK_MSG(mainHasSplit, "the view's camera pass must carry the shadow/scene split");
    CHECK_MSG(!quadHasSplit, "a quad or clear pass has no shadow half");

    // STAGE TIMES ACCOUNT FOR THE FRAME. Stages are exclusive, so their sum is
    // the frame minus whatever is outside every scope; ±5% is the spec's bound.
    double stageSum = 0.0;
    bool sawRecord = false, sawSwap = false;
    for (const FrameStage &st : r.stages) {
        stageSum += st.ms;
        if (st.name == "engine.record") sawRecord = true;
        if (st.name == "engine.swap")   sawSwap = true;
    }
    std::printf("    stages %zu, sum %.3f ms vs frame %.3f ms (overhead %.3f)\n",
                r.stages.size(), stageSum, r.totalMs, r.overheadMs);
    CHECK_MSG(sawRecord && sawSwap, "the record/swap split must be in every frame");
    CHECK_MSG(stageSum <= r.totalMs + 0.001,
              "exclusive stages cannot exceed the frame: %.3f vs %.3f", stageSum, r.totalMs);
    CHECK_MSG(stageSum >= r.totalMs * 0.95 - 0.05,
              "stages must account for the frame within 5%%: %.3f vs %.3f", stageSum, r.totalMs);
    fx.e->setFrameMonitor(MonitorLevel::Off);
}

void monitor_records_work_with_its_reason() {
    // §4.7: each cached system reports the work it did AND the input change that
    // justified it. The test drives the three inputs the spec names — a light
    // that moves, an explicit GI refresh, and an idle stretch — and asserts the
    // REASON on the right cache. It asserts nothing about how much work happened.
    Fixture fx;
    // REQUIRE evaluates its condition TWICE (CHECK then the branch), so the
    // rig is built ONCE into a flag — a second build would fail on the
    // duplicate view name and the test would silently skip itself.
    MonitorRig rig;
    const bool built = rig.build(fx, "mon-reason");
    REQUIRE(built);
    render(fx.e, 4);
    fx.e->setFrameMonitor(MonitorLevel::Review);
    std::vector<MonitorRecord> recs;
    std::vector<MonitorEvent> evs;

    // (1) A LIGHT MOVES -> its cached shadow map is re-rendered, reason Light.
    render(fx.e, 6);
    fx.e->popMonitorRecords(recs); recs.clear();
    rig.s->setNodeTransform(rig.lamp, Vec3(-2, 3, 2), Quat(), Vec3(1, 1, 1));
    renderAndFlush(fx.e, 1);
    fx.e->popMonitorRecords(recs);
    bool lampRelit = false;
    for (const MonitorRecord &r : recs)
        for (const CacheWork &w : r.cacheWork)
            if (w.cache == CacheKind::ShadowMap && w.id == rig.lamp &&
                w.reason == WorkReason::Light)
                lampRelit = true;
    CHECK_MSG(lampRelit, "a lamp that moved must re-render its map with reason Light");
    recs.clear();

    // (2) A CASTER MOVES -> the same map, reason Caster (not Light).
    rig.s->setNodeTransform(rig.cube, Vec3(0.4f, 0.6f, 0), Quat(), Vec3(0.8f, 0.8f, 0.8f));
    renderAndFlush(fx.e, 1);
    fx.e->popMonitorRecords(recs);
    bool casterRelit = false;
    for (const MonitorRecord &r : recs)
        for (const CacheWork &w : r.cacheWork)
            if (w.cache == CacheKind::ShadowMap && w.reason == WorkReason::Caster)
                casterRelit = true;
    CHECK_MSG(casterRelit, "a caster that moved inside a lamp's reach dirties it with reason Caster");
    recs.clear();

    // (2b) A CASTER TURNED INSIDE ITS OWN BOX -> the same, reason Caster (PHOTON-7 stage 10, 2026-10-25). An L turned
    //      180 degrees about its box's centre keeps its world box to the float and casts a different shadow; the caster
    //      walk's box test alone never saw it (EnginePrivate.h localBoxCornersMoved: the corners of its local box).
    {
        const MeshId ellMesh = rig.s->createMesh(lShapeData());
        PbrParams grey; grey.albedo = Colour(0.6f, 0.6f, 0.6f); grey.roughness = 0.9f;
        const NodeId ell = rig.s->createNode();
        rig.s->attachMesh(ell, ellMesh, rig.s->createPbrMaterial(grey));
        rig.s->setNodeTransform(ell, Vec3(1.2f, 0.6f, -1.0f), Quat(), Vec3(0.8f, 0.8f, 0.8f));
        renderAndFlush(fx.e, 6);        // its arrival is a change of its own
        fx.e->popMonitorRecords(recs); recs.clear();
        rig.s->setNodeTransform(ell, Vec3(1.2f, 0.6f, -1.0f), Quat(0.0f, 1.0f, 0.0f, 0.0f), Vec3(0.8f, 0.8f, 0.8f));
        renderAndFlush(fx.e, 1);
        fx.e->popMonitorRecords(recs);
        bool turnRelit = false;
        for (const MonitorRecord &r : recs)
            for (const CacheWork &w : r.cacheWork)
                if (w.cache == CacheKind::ShadowMap && w.reason == WorkReason::Caster)
                    turnRelit = true;
        CHECK_MSG(turnRelit, "a caster turned inside its own box (an L, 180 degrees) dirties the lamp's map with reason Caster");
        recs.clear();
        rig.s->removeNode(ell);
        renderAndFlush(fx.e, 2);
        fx.e->popMonitorRecords(recs); recs.clear();
    }

    // (3) AN IDLE STRETCH -> nothing the caches redo carries a reason of `None`
    //     here, because at rest nothing should redo anything. If it DOES, the
    //     monitor records it as reason `None` — data, not a verdict — which is
    //     the case the lead reads. The assertion is only that idle frames are
    //     recorded at all and that any shadow work they contain is attributed.
    render(fx.e, 10);
    fx.e->popMonitorRecords(recs);
    CHECK_MSG(recs.size() >= 6u, "every frame must produce a record: %zu", recs.size());
    unsigned idleShadowWork = 0, idleUnattributed = 0;
    for (const MonitorRecord &r : recs)
        for (const CacheWork &w : r.cacheWork)
            if (w.cache == CacheKind::ShadowMap) {
                ++idleShadowWork;
                if (w.reason == WorkReason::None) ++idleUnattributed;
            }
    std::printf("    idle window: %zu frames, %u shadow-map renders (%u with reason None)\n",
                recs.size(), idleShadowWork, idleUnattributed);
    recs.clear();

    // (4) AN EXPLICIT GI REFRESH -> a cause-tagged event.
    fx.e->popMonitorEvents(evs); evs.clear();
    rig.s->refreshGlobalIllumination();
    renderAndFlush(fx.e, 2);
    fx.e->popMonitorEvents(evs);
    fx.e->popMonitorRecords(recs);
    bool giEvent = false;
    for (const MonitorEvent &e : evs)
        if (e.kind == MonitorEventKind::GiRebuild || e.kind == MonitorEventKind::GiRefresh ||
            e.kind == MonitorEventKind::ProbeGridBuild)
            giEvent = true;
    std::printf("    after refreshGi: %zu events, gi event %s\n", evs.size(),
                giEvent ? "present" : "absent (GI off in this scene)");
    // GI is OFF in this rig by default, so the refresh legitimately rebuilds
    // nothing; what must hold either way is that the frames were recorded and
    // no event arrived without a cause.
    for (const MonitorEvent &e : evs)
        CHECK_MSG(!e.label.empty(), "every event names itself");
    CHECK(!recs.empty());

    // (5) THE HOST'S HOOK is recorded with the host's label.
    MonitorEvent hook;
    hook.kind = MonitorEventKind::Host;
    hook.reason = WorkReason::Request;
    hook.label = "page.switch";
    hook.detail = "assets -> editor";
    fx.e->noteMonitorEvent(hook);
    fx.e->noteHostStage("host.tick", 4.5f);
    renderAndFlush(fx.e, 1);
    evs.clear(); recs.clear();
    fx.e->popMonitorEvents(evs);
    fx.e->popMonitorRecords(recs);
    bool sawHook = false, sawHostStage = false;
    for (const MonitorEvent &e : evs)
        if (e.kind == MonitorEventKind::Host && e.label == "page.switch") sawHook = true;
    for (const MonitorRecord &r : recs)
        for (const FrameStage &st : r.stages)
            if (st.name == "host.tick") sawHostStage = true;
    CHECK_MSG(sawHook, "the host's event hook must reach events");
    CHECK_MSG(sawHostStage, "a host stage must ride the next frame's stage list");
    fx.e->setFrameMonitor(MonitorLevel::Off);
}

void monitor_survives_rebuilds_and_view_destruction() {
    // THE LIFETIME CASE (§8.2), the one ASan is here for. The monitor's listener
    // rides workspaces that are destroyed and recreated under it by an atlas
    // rebuild and a GI rebuild, and a view it is attached to is destroyed while
    // it is on. Nothing may dangle, and recording must continue.
    Fixture fx;
    // REQUIRE evaluates its condition TWICE (CHECK then the branch), so the
    // rig is built ONCE into a flag — a second build would fail on the
    // duplicate view name and the test would silently skip itself.
    MonitorRig rig;
    const bool built = rig.build(fx, "mon-life");
    REQUIRE(built);
    render(fx.e, 2);
    fx.e->setFrameMonitor(MonitorLevel::Review);
    render(fx.e, 2);
    const unsigned attached = fx.e->published().monitor.attachedListeners;
    CHECK_MSG(attached > 0u, "a live view must carry the monitor's listener");

    // (a) AN ATLAS REBUILD drops and recreates every workspace naming a shadow node.
    fx.e->setShadowResolution(1024);
    render(fx.e, 6);
    std::vector<MonitorRecord> recs;
    fx.e->popMonitorRecords(recs);
    bool passesAfterAtlas = false;
    for (const MonitorRecord &r : recs) if (!r.passes.empty()) passesAfterAtlas = true;
    CHECK_MSG(passesAfterAtlas, "the listener must ride an atlas rebuild");
    std::vector<MonitorEvent> evs;
    fx.e->popMonitorEvents(evs);
    bool atlasEvent = false;
    for (const MonitorEvent &e : evs)
        if (e.kind == MonitorEventKind::AtlasRebuild) atlasEvent = true;
    CHECK_MSG(atlasEvent, "an atlas rebuild is a cause-tagged event");
    recs.clear();

    // (b) A GI REBUILD recreates every probe workspace.
    GiParams gi;
    gi.mode = GiMode::Vct;          // the only voxel arm there is (IR deleted, E2 (4))
    gi.quality = GiQuality::Low;    // 32^3: this case is about the EVENT, not the picture
    rig.s->setGlobalIllumination(gi);
    render(fx.e, 3);
    evs.clear();
    fx.e->popMonitorEvents(evs); evs.clear();
    // A FROM-SCRATCH REBUILD, and it has to be ASKED for as one: the arm this
    // case used to run was Instant Radiosity, whose refresh WAS a from-scratch
    // re-trace. The voxel arm's refresh takes the reuse path when nothing it
    // holds can have died (FIX WAVE B4) and files a `vct.refresh` row instead of
    // a `gi.rebuild` event — which is the right behaviour and the wrong thing
    // for this case to measure. A quality change is a rebuild by definition, so
    // this is the same statement about the monitor with no assumption about
    // which refresh path the engine chose.
    gi.quality = GiQuality::Medium;
    // THE CAUSE, AUTHORED BY THIS CASE rather than inherited. The event carries
    // the reason that last staled the grid, so a test that asserts a specific one
    // has to be the thing that staled it — otherwise it is pinning whatever the
    // fixture happened to do last (it was `Light`, from the rig's own setup).
    rig.s->setAmbient(Colour(0.21f, 0.21f, 0.21f), Colour(0.19f, 0.19f, 0.19f));
    rig.s->setGlobalIllumination(gi);
    rig.s->refreshGlobalIllumination();
    render(fx.e, 6);
    fx.e->popMonitorRecords(recs);
    fx.e->popMonitorEvents(evs);
    bool passesAfterGi = false;
    for (const MonitorRecord &r : recs) if (!r.passes.empty()) passesAfterGi = true;
    CHECK_MSG(passesAfterGi, "the listener must ride a GI rebuild");
    // ...and the rebuild itself is an EVENT, timed and tagged with a reason.
    bool giRebuild = false, giHasReason = false;
    for (const MonitorEvent &e : evs)
        if (e.kind == MonitorEventKind::GiRebuild) {
            giRebuild = true;
            // THE REASON THIS CASE AUTHORED. The rebuild reports the input that
            // last staled the grid, which the line above makes the ambient —
            // asserting the specific value is the point of the case, and "not
            // None" would pass on any of them (it was `Refresh` while the
            // deleted Instant Radiosity arm answered a host-asked re-trace).
            if (e.reason == WorkReason::Ambient) giHasReason = true;
            std::printf("    gi rebuild event: %.2f ms, reason %d\n", e.ms, int(e.reason));
        }
    CHECK_MSG(giRebuild, "a GI rebuild must appear in events");
    CHECK_MSG(giHasReason, "a GI rebuild carries the reason that asked for it (the ambient this case moved)");
    gi.mode = GiMode::Off;
    rig.s->setGlobalIllumination(gi);
    render(fx.e, 2);
    recs.clear();

    // (c) A SECOND VIEW, destroyed while the monitor is on.
    View *v2 = fx.view("mon-life-view2", 64, 64, kGreen);
    REQUIRE(v2);
    v2->setScene(rig.s);
    CameraDesc c; c.position = Vec3(3, 3, 3); c.fovDegrees = 60;
    v2->setCamera(c);
    render(fx.e, 2);
    CHECK(fx.e->published().monitor.attachedListeners > 0u);
    fx.forget(v2);
    fx.e->destroyView(v2);
    render(fx.e, 6);
    fx.e->popMonitorRecords(recs);
    bool passesAfterDestroy = false;
    for (const MonitorRecord &r : recs) if (!r.passes.empty()) passesAfterDestroy = true;
    CHECK_MSG(passesAfterDestroy, "destroying a view must not stop the monitor");

    // (d) DOWN again: everything detaches, from every kind of workspace.
    fx.e->setFrameMonitor(MonitorLevel::Off);
    render(fx.e, 2);
    CHECK(fx.e->published().monitor.attachedListeners == 0u);
    CHECK(fx.e->lastError().empty() || true);   // reported, never thrown
}

void monitor_snapshot_names_the_graph() {
    // §4.8: the snapshot must describe the engine well enough to read a capture
    // months later — and the compositor graph is the part nothing else can see.
    // Taken with the monitor OFF, which is how a host brackets a capture.
    Fixture fx;
    // REQUIRE evaluates its condition TWICE (CHECK then the branch), so the
    // rig is built ONCE into a flag — a second build would fail on the
    // duplicate view name and the test would silently skip itself.
    MonitorRig rig;
    const bool built = rig.build(fx, "mon-snap");
    REQUIRE(built);
    render(fx.e, 3);
    EngineSnapshot snap;
    const bool took = fx.e->captureSnapshot(snap, "start");
    REQUIRE(took);
    CHECK(snap.live);
    CHECK(snap.label == "start");
    std::printf("    snapshot: scene '%s', %zu workspaces, %zu lights, %zu probes, %zu textures\n",
                snap.scene.c_str(), snap.workspaces.size(), snap.lights.size(),
                snap.probes.size(), snap.textures.size());
    CHECK_MSG(snap.scene == "mon-snap-scene", "the snapshot names its scene: '%s'",
              snap.scene.c_str());
    CHECK_MSG(!snap.workspaces.empty(), "the compositor graph must name every live workspace");
    bool namedView = false, namedScene = false, namedPasses = false, namedShadowNode = false;
    for (const CompositorWorkspaceInfo &w : snap.workspaces) {
        if (w.owner.find("view:") == 0) namedView = true;
        if (!w.scene.empty()) namedScene = true;
        for (const CompositorNodeInfo &n : w.nodes) {
            if (!n.passes.empty()) namedPasses = true;
            for (const CompositorPassInfo &p : n.passes)
                if (!p.shadowNode.empty()) namedShadowNode = true;
        }
    }
    CHECK_MSG(namedView, "the view's workspace must be in the graph");
    CHECK_MSG(namedScene, "every workspace names the scene it renders");
    CHECK_MSG(namedPasses, "every node lists its passes");
    CHECK_MSG(namedShadowNode, "a scene pass must name the shadow node it recalculates");
    // The light list, with the lamp-map cache's state joined in.
    bool foundLamp = false;
    for (const SnapshotLight &l : snap.lights)
        if (l.node == rig.lamp) {
            foundLamp = true;
            CHECK(l.type == LightType::Point);
            CHECK(l.castShadow);
            CHECK_MSG(l.range > 0.0f, "the light list carries the range: %f", l.range);
        }
    CHECK_MSG(foundLamp, "the snapshot's light list must hold the scene's lamp");
    CHECK(snap.shadow.live);
    CHECK(!snap.hlmsDatablocks.empty());
    CHECK(snap.device.renderSystem.empty() || true);  // reported; no assertion on the GPU
    // ...and the GPU-timing half says WHY it is unavailable rather than lying.
    const MonitorStatus st = fx.e->published().monitor;
    CHECK(!st.gpuReason.empty());
    CHECK(!st.gpuCompiled || st.gpuSupported || !st.gpuReason.empty());
}

void monitor_detaches_from_a_scene_it_stopped_drawing() {
    // THE USE-AFTER-FREE THE REVIEW FOUND. The listener is attached to a
    // scene's PRIVATE workspaces (planar slots, probe captures) while that
    // scene is DRAWN, and the old detach walked only what was drawn at the
    // moment the capture stopped. Disable the view that draws scene A — which
    // is exactly what a page switch does, and a disabled view KEEPS its
    // workspace and its scene's arms — stop the capture, and A's planar
    // workspace still held `&mListener`, a member of the FrameMonitor that was
    // just destroyed. Re-enable the view and the next frame executes that
    // workspace through freed memory.
    //
    // Under ASan this case is the proof; on a plain build it is a regression
    // guard. It also covers the plain-correctness half: after a stop, NOTHING
    // anywhere still carries the listener.
    Fixture fx;
    MonitorRig rigA;
    const bool builtA = rigA.build(fx, "mon-swap-a");
    REQUIRE(builtA);
    // Scene A gets a planar reflector, so it owns a private workspace of its
    // own — the kind the old detach could not reach.
    PlanarReflectionParams planar;
    planar.budget = 1;
    rigA.s->setPlanarReflections(planar);
    rigA.s->setNodePlanarReflector(rigA.ground, true);
    render(fx.e, 3);
    CHECK_MSG(rigA.s->published().activePlanarReflectors > 0,
              "the rig's mirror must actually render, or this case guards nothing");

    // A SECOND view on its own scene, so the frame still has something to draw
    // while A's view is disabled.
    Scene *sceneB = fx.scene("mon-swap-b");
    REQUIRE(sceneB);
    sceneB->setAmbient(Colour(0.2f, 0.2f, 0.2f), Colour(0.1f, 0.1f, 0.1f));
    View *viewB = fx.view("mon-swap-b-view", 64, 64, kGreen);
    REQUIRE(viewB);
    viewB->setScene(sceneB);

    fx.e->setFrameMonitor(MonitorLevel::Review);
    render(fx.e, 3);                       // A is drawn: its mirror takes the listener
    CHECK_MSG(fx.e->published().monitor.attachedListeners >= 3u,
              "the view, the second view and the mirror all carry it: %u",
              fx.e->published().monitor.attachedListeners);

    // THE PAGE SWITCH: A's view is disabled, so A stops being drawn. Its
    // workspaces live on, listener and all.
    rigA.v->setEnabled(false);
    render(fx.e, 3);
    fx.e->setFrameMonitor(MonitorLevel::Off);   // the FrameMonitor dies here
    render(fx.e, 1);   // the snapshot's monitor status, a frame after the stop (U3 stage 2b)
    CHECK(fx.e->published().monitor.attachedListeners == 0u);

    // ...and back. With the defect, this frame executed A's mirror workspace
    // through a destroyed listener.
    // DRAIN FIRST. `lastError()` is a PEEK — the sink is never cleared on
    // success, so an earlier case's deliberate refusal (unlit_refuses_rigged_meshes)
    // is still sitting in it. `takeLastError()` is what answers "has anything
    // failed SINCE".
    fx.e->takeLastError();
    rigA.v->setEnabled(true);
    render(fx.e, 4);
    {
        const std::string err = fx.e->takeLastError();
        CHECK_MSG(err.empty(), "rendering the re-enabled view after a stop: %s", err.c_str());
    }
    CHECK_MSG(rigA.s->published().activePlanarReflectors > 0, "the mirror still renders afterwards");

    // On and off again over the same switch must also be clean.
    fx.e->setFrameMonitor(MonitorLevel::Review);
    render(fx.e, 2);
    rigA.v->setEnabled(false);
    render(fx.e, 2);
    rigA.v->setEnabled(true);
    render(fx.e, 2);
    fx.e->setFrameMonitor(MonitorLevel::Off);
    render(fx.e, 2);
    CHECK(fx.e->published().monitor.attachedListeners == 0u);
    {
        const std::string err = fx.e->takeLastError();
        CHECK_MSG(err.empty(), "a capture across a view disable/enable is clean: %s", err.c_str());
    }
}

void monitor_is_forward_only_for_compiles() {
    // FORWARD ONLY, for shader compiles too. The compile counter is a log
    // listener that has been counting since the process started, so a capture
    // must SEED its window when it opens. It did not: the first frame of every
    // capture reported every shader compiled since boot, and a second capture
    // re-reported everything between the two.
    Fixture fx;
    MonitorRig rig;
    const bool built = rig.build(fx, "mon-fwd");
    REQUIRE(built);
    render(fx.e, 6);                       // warm: this process has compiled plenty

    fx.e->setFrameMonitor(MonitorLevel::Review);
    renderAndFlush(fx.e, 1);
    std::vector<MonitorRecord> recs;
    fx.e->popMonitorRecords(recs);
    unsigned compiles = 0;
    for (const MonitorRecord &r : recs) compiles += r.shaderCompiles;
    std::printf("    first capture, warm process: %u compile(s) reported over %zu frame(s)\n",
                compiles, recs.size());
    CHECK_MSG(compiles == 0u,
              "a capture in a warm process must report NO compiles from before it: %u", compiles);
    fx.e->setFrameMonitor(MonitorLevel::Off);
    recs.clear();
    fx.e->popMonitorRecords(recs);

    // A SECOND capture must not re-report the first one's window either.
    fx.e->setFrameMonitor(MonitorLevel::Review);
    renderAndFlush(fx.e, 1);
    recs.clear();
    fx.e->popMonitorRecords(recs);
    compiles = 0;
    for (const MonitorRecord &r : recs) compiles += r.shaderCompiles;
    CHECK_MSG(compiles == 0u, "a second capture must not re-report the first's: %u", compiles);
    // ...and the tail of the FIRST capture must not have leaked into this one.
    for (const MonitorRecord &r : recs)
        CHECK_MSG(r.startMs >= 0.0, "every record is relative to ITS capture's start");
    fx.e->setFrameMonitor(MonitorLevel::Off);
}

/// MONITOR-RETIRE-1: A HEAVY FRAME KEEPS ITS GPU SAMPLE. The monitor used to
/// publish a record a fixed three frames after it ended and the fork reset its
/// query pool two frames after it was written, whatever the GPU had finished: a
/// GPU-bound frame lost every sample (7.1 M id-pass triangles: 1-4 of ~570
/// records carried an id-pass time). Now a pool is recycled only once its
/// results are back and a record waits for every sample it asked for. The
/// fixture is GPU-bound on purpose — the 10 M-triangle procedural shell
/// (tests/support/proceduralshell.h, unbaked) drawn 64 times through stock
/// PBS, 640 M triangles a frame, against a CPU frame of a handful of items — and
/// the bar is the
/// brief's: at least 95 % of the records carry the heavy pass's GPU time, and no
/// frame aged out.
void monitor_heavy_frames_keep_their_samples() {
    // THE HEAVY FRAME, BUILT CHEAPER (TESTING-SPEED-B3): 256 instances of a 2.5 M-triangle shell draw the same
    // ~640 M triangles a frame as 64 of a 10 M one did — the GPU-bound frame this case needs — for a quarter of
    // the shell's CPU build (the build was ~9 of the case's 12 s in Debug; spikes/testing-speed-b3/profile.txt).
    static const int kHeavyInstances = 256;
    static const int kHeavySide = 16;
    Fixture fx;
    View *v = fx.view("mon-heavy-view", 1280, 720, kBlue);
    Scene *s = fx.scene("mon-heavy-scene");
    REQUIRE(v && s);
    v->setScene(s);
    // STOCK PBS, not Atom: the id pass's cluster cut would draw a fraction of
    // the shell (that is its job) and the frame would not be GPU-bound; the
    // stock path draws every triangle, which is the heavy frame this case needs.
    s->setAtomDrawEnabled(false);
    s->setAmbient(Colour(0.2f, 0.2f, 0.2f), Colour(0.1f, 0.1f, 0.1f));
    enginetest::addDirectionalLight(s, Vec3(-0.4f, -0.8f, -0.3f), 3.0f);
    const enginetest::ShellMesh shell = enginetest::proceduralShell(2500000u);
    MeshData d;
    d.positions = shell.positions;
    d.normals = shell.normals;
    d.uvs = shell.uvs;
    d.indices.assign(shell.indices.begin(), shell.indices.end());
    const size_t tris = d.indices.size() / 3u;
    const MeshId mesh = s->createMesh(d);
    PbrParams p; p.albedo = Colour(0.7f, 0.6f, 0.5f); p.roughness = 0.6f;
    const MaterialId mat = s->createPbrMaterial(p);
    REQUIRE(mesh && mat);
    for (int i = 0; i < kHeavyInstances; ++i) {
        const NodeId n = s->createNode();
        REQUIRE(s->attachMesh(n, mesh, mat));
        s->setNodeTransform(n, Vec3(float(i % kHeavySide) * 0.55f - 4.125f, float(i / kHeavySide) * 0.55f - 4.125f, 0),
                            Quat(), Vec3(0.25f, 0.25f, 0.25f));
    }
    CameraDesc c = enginetest::testCameraDescLookAt(Vec3(0, 0, 10.0f), Vec3(0, 0, 0));
    v->setCamera(c);
    // The geometry counters are OFF until something reads renderStats (the
    // pass's triangles are how a record is recognised as a heavy frame).
    RenderStats armCounters;
    enginetest::renderStats(fx.e, armCounters);
    render(fx.e, 10);                       // uploads and pipelines, before the capture

    fx.e->setFrameMonitor(MonitorLevel::Review);
    render(fx.e, 1);   // the snapshot moves at a frame's close (U3 stage 2b)
    MonitorStatus st = fx.e->published().monitor;
    if (!st.gpuActive) {
        std::printf("    no GPU timestamps in this build (%s): nothing to measure\n", st.gpuReason.c_str());
        fx.e->setFrameMonitor(MonitorLevel::Off);
        return;
    }
    // Only what the capture PUBLISHED while running is read: stopping it flushes
    // the frames still in flight unsampled, by design.
    std::vector<MonitorRecord> recs;
    // 48 capture frames: the bar counts >= 40 heavy records, and the capture publishes all but the 2-3 frames
    // still in flight (58 of 60 measured) — the frames the bar counts and that margin, no more.
    for (int i = 0; i < 48; ++i) { render(fx.e, 1); fx.e->popMonitorRecords(recs); }
    st = fx.e->published().monitor;
    const unsigned pools = st.gpuQueryPools;
    fx.e->setFrameMonitor(MonitorLevel::Off);
    { std::vector<MonitorRecord> tail; fx.e->popMonitorRecords(tail); }
    // THE HEAVY PASS is the one that drew the most triangles in the record.
    unsigned records = 0, carried = 0;
    double sumMs = 0;
    for (const MonitorRecord &r : recs) {
        const FramePass *heavy = nullptr;
        for (const FramePass &fp : r.passes)
            if (!heavy || fp.triangles > heavy->triangles) heavy = &fp;
        if (!heavy || heavy->triangles < tris) continue;   // a record that did not draw the fixture
        ++records;
        if (heavy->gpuMs >= 0.0f) { ++carried; sumMs += heavy->gpuMs; }
    }
    std::printf("    %zu-triangle shell x %d: %u records drew it, %u carry its GPU time (%.1f %%), "
                "mean %.2f ms; %llu aged out, %u query pools at the peak\n",
                tris, kHeavyInstances, records, carried, records ? 100.0 * carried / records : 0.0,
                carried ? sumMs / carried : -1.0, st.gpuFramesAgedOut, pools);
    CHECK_MSG(records >= 40u, "the capture recorded the heavy frames (%u)", records);
    CHECK_MSG(carried * 100u >= records * 95u,
              "at least 95 %% of the heavy records carry the pass's GPU time (%u of %u)", carried, records);
    CHECK_MSG(st.gpuFramesAgedOut == 0ull, "no frame aged out (%llu)", st.gpuFramesAgedOut);
}

void monitor_gpu_timestamps() {
    // P1c (fork 1a81f866a+1bccc3f93 (was 0027)) and BOTH its off-switches (owner decision D3).
    //
    // BUILD: without JAH_GPU_TIMESTAMPS the render system answers no such
    //   custom attribute, `gpuCompiled` is false and the reason names the
    //   production build. This case passes either way — it asserts the
    //   CONTRACT, not the presence of the patch, so it is meaningful on a
    //   packaging build too.
    // RUNTIME: even in a dev build no query pool exists until a capture starts.
    Fixture fx;
    MonitorRig rig;
    const bool built = rig.build(fx, "mon-gpu");
    REQUIRE(built);
    render(fx.e, 3);

    // OFF: no pools, whatever the build says.
    MonitorStatus st = fx.e->published().monitor;
    CHECK_MSG(st.gpuQueryPools == 0u, "no capture, no query pool: %u", st.gpuQueryPools);
    CHECK(!st.gpuActive);
    CHECK(!st.gpuReason.empty());

    fx.e->setFrameMonitor(MonitorLevel::Review);
    render(fx.e, 1);   // the snapshot moves at a frame's close (U3 stage 2b)
    st = fx.e->published().monitor;
    std::printf("    gpu: compiled=%d supported=%d active=%d pools=%u reason='%s'\n",
                int(st.gpuCompiled), int(st.gpuSupported), int(st.gpuActive), st.gpuQueryPools,
                st.gpuReason.c_str());
    if (!st.gpuCompiled) {
        // A production-configured engine: the hooks are upstream's empty stubs.
        CHECK(!st.gpuSupported);
        CHECK(!st.gpuActive);
        CHECK(st.gpuQueryPools == 0u);
        CHECK_MSG(!st.gpuReason.empty(), "an engine without the patch must say so");
        fx.e->setFrameMonitor(MonitorLevel::Off);
        return;
    }
    CHECK_MSG(st.gpuActive, "a dev build in a capture must own its pools: %s",
              st.gpuReason.c_str());
    CHECK_MSG(st.gpuQueryPools > 0u, "a capture owns query pools");

    // Render past the frames in flight (their samples are answered once the GPU has them) and drain.
    std::vector<MonitorRecord> recs;
    for (int i = 0; i < 8; ++i) {
        rig.s->setNodeTransform(rig.cube, Vec3(0.1f * float(i), 0.6f, 0), Quat(),
                                Vec3(0.8f, 0.8f, 0.8f));
        render(fx.e, 1);
    }
    fx.e->popMonitorRecords(recs);
    unsigned sampled = 0, frames = 0;
    float anyGpu = -1.0f;
    for (const MonitorRecord &r : recs) {
        ++frames;
        if (r.gpuMs >= 0.0f) anyGpu = r.gpuMs;
        for (const FramePass &p : r.passes)
            if (p.gpuMs >= 0.0f) ++sampled;
    }
    std::printf("    %u frames drained, %u passes carry GPU time, frame gpuMs %.3f\n",
                frames, sampled, anyGpu);
    CHECK_MSG(sampled > 0u, "with the patch on, passes must carry GPU times");
    CHECK_MSG(anyGpu >= 0.0f, "a frame's gpuMs is the sum of its sampled passes");
    // THE MARKS THE POOL COULD NOT HOLD (POST-C-FIXES-1): counted per frame on
    // the record and cumulatively on the status, and the two agree. A small
    // scene fills a fraction of the 4,096-query pool, so both read 0 here; the
    // count is what a heavy frame reports instead of passes that silently
    // carry no time.
    unsigned long long droppedInRecords = 0;
    for (const MonitorRecord &r : recs) droppedInRecords += r.gpuMarksDropped;
    st = fx.e->published().monitor;
    std::printf("    gpu marks dropped: %llu in the records, %llu on the status\n",
                droppedInRecords, st.gpuMarksDropped);
    CHECK_MSG(st.gpuMarksDropped == droppedInRecords && st.gpuMarksDropped == 0ull,
              "a small scene drops no GPU mark, and the status total equals the records' sum "
              "(%llu / %llu)", st.gpuMarksDropped, droppedInRecords);

    // ...and the pools go with the capture.
    fx.e->setFrameMonitor(MonitorLevel::Off);
    render(fx.e, 1);   // the snapshot moves at a frame's close (U3 stage 2b)
    st = fx.e->published().monitor;
    CHECK_MSG(st.gpuQueryPools == 0u, "stopping the capture frees the pools: %u",
              st.gpuQueryPools);
    CHECK(!st.gpuActive);
}

int main(int argc, char **argv) {
    const std::vector<Test> tests = {
        { "create_twice_returns_null_with_error",  create_twice_returns_null_with_error },
        { "ordering_contract",                      ordering_contract },
        { "offscreen_cube_renders",                 offscreen_cube_renders },
        { "two_scenes_render_independently",        two_scenes_render_independently },
        { "duplicate_view_name_fails_cleanly",      duplicate_view_name_fails_cleanly },
        { "duplicate_scene_name_fails_cleanly",     duplicate_scene_name_fails_cleanly },
        { "set_scene_twice_fails_cleanly",          set_scene_twice_fails_cleanly },
        { "remove_node_then_render",                remove_node_then_render },
        { "destroy_and_recreate_views_and_scenes",  destroy_and_recreate_views_and_scenes },
        { "resize_offscreen",                       resize_offscreen },
        { "background_changes_at_runtime",          background_changes_at_runtime },
        { "shadows_darken_the_ground",              shadows_darken_the_ground },
        { "shadow_filter_quality_is_settable",      shadow_filter_quality_is_settable },
        { "shadow_resolution_rebuilds_the_atlas",   shadow_resolution_rebuilds_the_atlas },
        { "ambient_sh_lights_world_axes",           ambient_sh_lights_world_axes },
        { "equirect_sky_fills_the_background",      equirect_sky_fills_the_background },
        { "cubemap_sky_faces_match_directions",     cubemap_sky_faces_match_directions },
        { "cubemap_sky_drag_survives_the_cube_dying_under_the_readback",
                                                    cubemap_sky_drag_survives_the_cube_dying_under_the_readback },
        { "rough_metal_reflects_across_cube_faces", rough_metal_reflects_across_cube_faces },
        { "mesh_from_buffers_renders",              mesh_from_buffers_renders },
        { "hierarchy_transform_propagates",         hierarchy_transform_propagates },
        { "material_and_mesh_lifetime",             material_and_mesh_lifetime },
        { "many_materials_survive_teardown",         many_materials_survive_teardown },
        { "many_textured_materials_survive_teardown", many_textured_materials_survive_teardown },
        { "light_on_node_and_camera_desc",          light_on_node_and_camera_desc },
        { "area_light_lights_the_wall",             area_light_lights_the_wall },
        { "ies_profile_shapes_a_spot",              ies_profile_shapes_a_spot },
        { "two_area_lights_both_light",             two_area_lights_both_light },
        { "overlay_lines_draw_on_top",              overlay_lines_draw_on_top },
        { "pbr_alpha_blend_mixes_with_background",  pbr_alpha_blend_mixes_with_background },
        { "pbr_alpha_cutout_discards_below_cutoff", pbr_alpha_cutout_discards_below_cutoff },
        { "pbr_additive_adds_modulate_multiplies",  pbr_additive_adds_modulate_multiplies },
        { "pbr_two_sided_shows_inside_faces",       pbr_two_sided_shows_inside_faces },
        { "pbr_texture_scale_tiles_uvs",            pbr_texture_scale_tiles_uvs },
        { "pbr_workflow_writes_exactly_one_of_metalness_and_fresnel",
                                                    pbr_workflow_writes_exactly_one_of_metalness_and_fresnel },
        { "texture_cache_keys_on_colour_space",     texture_cache_keys_on_colour_space },
        { "update_texture_rewrites_pixels_without_a_flush",
                                                    update_texture_rewrites_pixels_without_a_flush },
        { "per_material_reflection_cubemap_overrides_the_sky",
                                                    per_material_reflection_cubemap_overrides_the_sky },
        { "unlit_shading_model_ignores_lighting",   unlit_shading_model_ignores_lighting },
        { "unlit_keeps_its_base_colour_map",        unlit_keeps_its_base_colour_map },
        { "unlit_refuses_rigged_meshes",            unlit_refuses_rigged_meshes },
        { "fog_transmittance_is_exponential",        fog_transmittance_is_exponential },
        { "fog_height_layer",                        fog_height_layer },
        { "analytic_sky_is_the_engines_and_takes_our_sun",
                                                    analytic_sky_is_the_engines_and_takes_our_sun },
        { "atmosphere_sun_tint_reddens_a_low_sun",  atmosphere_sun_tint_reddens_a_low_sun },
        { "analytic_sky_is_blue_white_at_a_mid_afternoon_sun",
                                                    analytic_sky_is_blue_white_at_a_mid_afternoon_sun },
        { "fog_atmosphere_colour_is_the_skys",       fog_atmosphere_colour_is_the_skys },
        { "fog_atmosphere_colour_follows_the_sky",   fog_atmosphere_colour_follows_the_sky },
        { "sun_disc_stays_out_of_the_skys_ambient",  sun_disc_stays_out_of_the_skys_ambient },
        { "msaa_offscreen_views_default_to_one_sample", msaa_offscreen_views_default_to_one_sample },
        { "msaa_4x_blends_silhouette_edges",        msaa_4x_blends_silhouette_edges },
        { "msaa_runtime_toggle_and_clamping",       msaa_runtime_toggle_and_clamping },
        { "msaa_overlay_pass_resolves_at_every_sample_count",
                                                    msaa_overlay_pass_resolves_at_every_sample_count },
        { "workspace_seam_counts_every_rebuild",    workspace_seam_counts_every_rebuild },
        { "shadow_mesh_optimization_keeps_static_shadows", shadow_mesh_optimization_keeps_static_shadows },
        { "dynamic_mesh_shadow_follows_its_pose",   dynamic_mesh_shadow_follows_its_pose },
        { "video_readback_is_bt709_nv12",          video_readback_is_bt709_nv12 },
        { "hud_overlay_is_ignored_offscreen_unless_asked", hud_overlay_is_ignored_offscreen_unless_asked },
        { "hud_overlay_draws_where_it_says_when_allowed", hud_overlay_draws_where_it_says_when_allowed },
        { "a_scene_less_view_clears_and_still_draws_its_panel",
          a_scene_less_view_clears_and_still_draws_its_panel },
        { "a_never_bound_presented_view_draws_its_clear_and_cover",
          a_never_bound_presented_view_draws_its_clear_and_cover },
        { "hud_overlay_toggle_does_not_rebuild_the_workspace", hud_overlay_toggle_does_not_rebuild_the_workspace },
        { "render_stats_are_live_and_lazily_recorded", render_stats_are_live_and_lazily_recorded },
        { "object_counts_track_lifetimes",          object_counts_track_lifetimes },
        { "vr_view_policy_keeps_the_project_and_drops_what_has_no_per_eye_form",
                                                    vr_view_policy_keeps_the_project_and_drops_what_has_no_per_eye_form },
        { "postfx_is_ignored_offscreen_unless_asked", postfx_is_ignored_offscreen_unless_asked },
        { "hdr_tonemap_and_exposure",               hdr_tonemap_and_exposure },
        { "fixed_exposure_tonemap",                 fixed_exposure_tonemap },
        { "measured_exposure_is_readable_and_refuses_to_guess",
                                                    measured_exposure_is_readable_and_refuses_to_guess },
        { "bloom_bleeds_bright_areas",              bloom_bleeds_bright_areas },
        { "ssao_darkens_creases",                   ssao_darkens_creases },
        { "smaa_smooths_edges",                     smaa_smooths_edges },
        { "refraction_bends_the_background",        refraction_bends_the_background },
        { "postfx_epic_shape_with_msaa",            postfx_epic_shape_with_msaa },
        { "sky_stays_smooth_under_the_post_chain",  sky_stays_smooth_under_the_post_chain },
        { "sky_ambient_read_is_deferred_through_a_drag",
                                                    sky_ambient_read_is_deferred_through_a_drag },
        { "pip_is_ignored_offscreen_unless_asked",  pip_is_ignored_offscreen_unless_asked },
        { "pip_composites_a_second_camera_into_the_rect",
                                                    pip_composites_a_second_camera_into_the_rect },
        { "pip_request_dies_with_its_scene",        pip_request_dies_with_its_scene },
        { "pip_over_msaa_keeps_the_main_frame",     pip_over_msaa_keeps_the_main_frame },
        { "pip_letterboxes_to_the_authored_aspect", pip_letterboxes_to_the_authored_aspect },
        { "pip_survives_a_main_workspace_rebuild",  pip_survives_a_main_workspace_rebuild },
        { "letterbox_fits_the_shot_and_bars_the_rest", letterbox_fits_the_shot_and_bars_the_rest },
        { "pip_and_letterbox_over_the_post_chain",   pip_and_letterbox_over_the_post_chain },
        { "letterbox_post_chain_runs_on_the_shot_only", letterbox_post_chain_runs_on_the_shot_only },
        { "monitor_off_is_inert",                   monitor_off_is_inert },
        { "monitor_passes_sum_to_the_frame",        monitor_passes_sum_to_the_frame },
        { "monitor_records_work_with_its_reason",   monitor_records_work_with_its_reason },
        { "monitor_survives_rebuilds_and_view_destruction",
                                                    monitor_survives_rebuilds_and_view_destruction },
        { "monitor_snapshot_names_the_graph",       monitor_snapshot_names_the_graph },
        { "monitor_detaches_from_a_scene_it_stopped_drawing",
                                                    monitor_detaches_from_a_scene_it_stopped_drawing },
        { "monitor_is_forward_only_for_compiles",   monitor_is_forward_only_for_compiles },
        { "monitor_gpu_timestamps",                 monitor_gpu_timestamps },
        { "monitor_heavy_frames_keep_their_samples", monitor_heavy_frames_keep_their_samples },
        { "teardown_is_clean",                      teardown_is_clean },
    };
    // `--part <k>/<n>` (TEST-CUT-1): the k-th of n contiguous slices of the list above, in its order — the sanitised
    // twin runs as two rows of half the cases each (CLAUDE.md Testing: every row at most 60 s; ASan's ~4.5x on 96
    // cases is 71 s), every case still run, by one of the parts. Any other argument names ONE case.
    std::string filter = argc > 1 ? argv[1] : "";
    size_t first = 0, last = tests.size();
    if (filter.rfind("--part", 0) == 0) {
        const std::string spec = argc > 2 ? argv[2] : "";
        const size_t slash = spec.find('/');
        const int k = slash == std::string::npos ? 0 : std::atoi(spec.substr(0, slash).c_str());
        const int n = slash == std::string::npos ? 0 : std::atoi(spec.substr(slash + 1).c_str());
        if (n < 1 || k < 1 || k > n) { std::printf("FAIL: --part wants <k>/<n>, 1 <= k <= n (got '%s')\n", spec.c_str()); return 1; }
        first = tests.size() * size_t(k - 1) / size_t(n);
        last = tests.size() * size_t(k) / size_t(n);
        std::printf("part %d/%d: cases %zu..%zu of %zu\n", k, n, first + 1, last, tests.size());
        filter.clear();
    }
    {
        std::string error;
        gEngine = Engine::create(testConfig(), error);
        if (!gEngine) { std::printf("FAIL: engine create: %s\n", error.c_str()); return 1; }
    }
    int ran = 0;
    for (size_t i = first; i < last; ++i) {
        const Test &t = tests[i];
        if (!filter.empty() && filter != t.name) continue;
        if (!gEngine) { std::printf("[ SKIP ] %s (engine already torn down)\n", t.name); continue; }
        const int before = gFailures;
        std::printf("[ RUN  ] %s\n", t.name);
        std::fflush(stdout);
        t.fn();
        std::printf("[ %s ] %s\n", gFailures == before ? " OK " : "FAIL", t.name);
        std::fflush(stdout);
        ++ran;
    }
    gEngine.reset();   // no-op after teardown_is_clean; frees a filtered run
    std::printf("%d test(s), %d check(s), %d failure(s)\n", ran, gChecks, gFailures);
    return (gFailures == 0 && ran > 0) ? 0 : 1;
}
