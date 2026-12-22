// engine.view_rebind_camera (OPEN_REDS 2.2, REDS-C3) - A REBOUND VIEW TAKES ITS HOST's CAMERA AGAIN: binding a scene to
// a view gives it a FRESH camera at the engine's defaults (OgreView::setScene), and the host's record re-sends the camera
// it holds, unchanged, every frame (the mirror's way). The drain applies a record's camera only when it differs from the
// one it last applied (OgreEngine::drainFrameInput), so after a detach and a bind the unchanged camera never reached the
// fresh one: the view showed the defaults' picture for good (the lab's world after a script lent its view: 57594 of
// 57600 px moved). THE LAW: the record's camera reaches the picture on the FIRST frame after the rebind.
// THE SCENE: one lit cube far off the default camera's axis (the default looks down -Z from the origin; the cube sits at
// (6, 0.5, 6)), the host's camera aimed at it - so the centre pixel is the cube under the host's camera and the
// background under the default one.
//  CONTROL (the zero-pass rule): before the detach the centre pixel is the cube - its code differs from the corner's
//      (the background) - so the law below can read the background.
//  (1) one frame after the rebind, the same record's camera shows the cube at the centre again (its code differs from
//      the corner's). RED ONCE with the bind's forgetting removed: the centre reads the background.
#include "jahshaka/engine/Engine.h"
#include "jahshaka/engine/FrameInput.h"
#include "jahshaka/engine/Materials.h"
#include "jahshaka/engine/Pictures.h"
#include "../../irisgl/tests/support/enginetesthelpers.h"

#include <cstdio>
#include <string>

using namespace jahshaka::engine;

static int failures = 0;
#define CHECK(cond, ...) do { if (cond) { std::printf("ok:   "); std::printf(__VA_ARGS__); std::printf("\n"); } \
    else { std::printf("FAIL: "); std::printf(__VA_ARGS__); std::printf("\n"); ++failures; } std::fflush(stdout); } while (0)

namespace {

constexpr unsigned kSide = 64;
/// The scene's settle before the control's reading (its shaders compiled, its first frames drawn).
constexpr int kSettle = 8;

struct Pixel { unsigned char r = 0, g = 0, b = 0; };
bool operator!=(const Pixel &a, const Pixel &b) { return a.r != b.r || a.g != b.g || a.b != b.b; }

Pixel at(const Image &img, unsigned x, unsigned y)
{
    const size_t i = (size_t(y) * img.width + x) * 4u;
    Pixel p;
    if (i + 2 < img.rgba.size()) { p.r = img.rgba[i]; p.g = img.rgba[i + 1]; p.b = img.rgba[i + 2]; }
    return p;
}

/// The host's record of one frame: the view's camera, unchanged frame to frame (the mirror re-sends what it holds).
void sendCamera(Engine *e, View *view, const CameraDesc &camera)
{
    FrameInput in;
    FrameInputView part;
    part.view = view;
    part.camera = camera;
    in.views.push_back(part);
    e->submitFrame(in);
}

}   // namespace

int main()
{
    std::printf("== engine.view_rebind_camera: a rebound view takes its host's camera again\n");
    EngineConfig cfg = enginetest::testEngineConfig("test-engine-view-rebind-camera-ogre.log");
    std::string err;
    auto engine = Engine::create(cfg, err);
    CHECK(engine != nullptr, "engine created (%s)", err.c_str());
    if (!engine) return 1;
    Engine *e = engine.get();
    View *view = e->createOffscreenView("rebind", kSide, kSide, Colour(0.05f, 0.06f, 0.08f, 1.0f),
                                        OffscreenContract::Live);
    Scene *scene = view ? e->createScene("rebind") : nullptr;
    if (!view || !scene) { std::printf("FAIL: view/scene (%s)\n", e->lastError().c_str()); return 1; }
    view->setScene(scene);
    CHECK(enginetest::addDirectionalLight(scene, Vec3(-0.4f, -1.0f, -0.55f), 3.14159f) != 0, "a sun");
    const NodeId cube = enginetest::addTestCube(scene, Colour(0.85f, 0.2f, 0.15f), 0.0f, 0.5f);
    CHECK(cube != 0, "the cube (%s)", e->lastError().c_str());
    enginetest::setNodePosition(scene, cube, Vec3(6.0f, 0.5f, 6.0f));
    const CameraDesc camera = enginetest::testCameraDescLookAt(Vec3(6.0f, 1.5f, 9.5f), Vec3(6.0f, 0.5f, 6.0f));

    Image img;
    for (int f = 0; f < kSettle; ++f) { sendCamera(e, view, camera); enginetest::frames(e, 1); }
    const bool before = view->readPixels(img) && img.width == kSide && img.height == kSide;
    const Pixel centre0 = at(img, kSide / 2, kSide / 2), corner0 = at(img, 0, 0);
    std::printf("    before the detach: centre (%u, %u, %u), corner (%u, %u, %u)\n", centre0.r, centre0.g, centre0.b,
                corner0.r, corner0.g, corner0.b);
    CHECK(before && centre0 != corner0, "CONTROL: the host's camera shows the cube at the centre before the detach "
                                        "(its code differs from the background's at the corner)");

    // THE REBIND: the view lent and given back (the lab's giveViewBack), the host's record unchanged
    view->setScene(nullptr);
    CHECK(view->setScene(scene), "the scene bound again (%s)", e->lastError().c_str());
    sendCamera(e, view, camera);
    enginetest::frames(e, 1);
    const bool after = view->readPixels(img) && img.width == kSide && img.height == kSide;
    const Pixel centre1 = at(img, kSide / 2, kSide / 2), corner1 = at(img, 0, 0);
    std::printf("    one frame after the rebind: centre (%u, %u, %u), corner (%u, %u, %u)\n", centre1.r, centre1.g,
                centre1.b, corner1.r, corner1.g, corner1.b);
    CHECK(after && centre1 != corner1, "(1) the record's unchanged camera reached the fresh camera on the first frame "
                                       "after the rebind: the cube at the centre again");

    view->setScene(nullptr);
    e->destroyScene(scene);
    e->destroyView(view);
    if (failures) std::printf("engine.view_rebind_camera: FAILED (%d)\n", failures);
    else std::printf("engine.view_rebind_camera: PASSED\n");
    return failures ? 1 : 0;
}
