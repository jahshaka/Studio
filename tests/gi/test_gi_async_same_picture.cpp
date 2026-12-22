// gi.async_same_picture — A LATE COMPUTE PERMUTATION CHANGES WHEN AN ASYNCHRONOUS SCENE's PICTURE ARRIVES, NEVER WHICH PICTURE
// (SHADER-SYSTEM-1 7a R2 (c); its laws re-derived at 7.1, BATCH 3). THE ONE ASYNC-SHADER RULE (the spec's domain rule): a
// SYNCHRONOUS scene joins what is in flight; an ASYNCHRONOUS scene never joins and never drains - what is not ready is
// deferred and marks a completeness term (term 64: a compute dispatch deferred), at ANY pace. The frame head says so in
// ONE place (irisgl OgreEngine.cpp: HlmsCompute::_jahSetFrameOwesPicture only when a synchronous scene draws in the frame;
// source.compute_pace_one_place). A DEFERRED JOB IS NEVER LOST: it runs on the service and is published at a frame head
// (Root -> HlmsManager::_publishAsyncCompiles), and the site that deferred it dispatches it at its next try - its dependent
// (the atmosphere's next table, the lighting arm's next stage) is first requested then (measured, frames only:
// spikes/shader-system-1/w2/batch3/measureB.txt, every job landed, S at rest at frame 874, 1.0 s of service time).
// THE SCRIPT, ON THE RAY TIER (NO-RAY-CUT-1 stage 0: no rays-off route is supported; the row ran the rays off until then):
// a floor, a box, a shadowing sun, an atmosphere sky and the voxel GI at High with bounces, in a 64 x 64 offscreen Live
// view on the rig's shared cache, every frame on the default COMPLETE pace, twice in one process: R, the REFERENCE - a
// SYNCHRONOUS view (nothing is ever put off: every frame's picture is the one it owes); S, the SLOW SERVICE - an
// ASYNCHRONOUS view with every background compile held kServiceSlowMs before it runs (the test door shaders.serviceSlow:
// a loaded box or a cold driver, made on demand). Each run first draws a PRIMING view and scene of the same content
// (the ray pipelines launched - Engine::prepareRayPipelines - and THE PRIMING SETTLE, below), then destroys them and
// measures a fresh view and scene: no ray build is in flight when the measured frames start.
// THE WAIT IS ON THE PUBLISHED STATE (the lead's ruling, BATCH 3): the service's arrival is wall time, so a frame after
// which work is still pending (AsyncShaderStats::pending > 0) is followed by Engine::waitForAsyncShaders - an EVENT, the
// service drained - before the next frame: S's frames still defer (no frame joins), and its arrival is a function of its
// frames (each wait lands one level of every dependency chain), never of the service's speed.
// WHY LAW (1) IS A SETTLED PICTURE, NOT A FIXED FRAME (the lead's ruling, 2026-11-29): a ray scene's views gather, and
// the gather is a ray consumer under P1's door (RayAheadDoor.h:35): a scene on the service whose route's landed set is
// not built is refused at any pace, and the landed set is PER SCENE (RayQueryTier::routeSetBuilt, OgreRayQuery.cpp:
// 3094-3098), while a synchronous scene never reads it (RayAheadDoor.h:31). So S's fresh scene reads term 4 on its first
// frames (measured: frames 2 and 3) after the priming landed every ray build, and its gather starts later than R's: at a
// fixed frame the two differ by the door's design (2432 of 4096 px at frame 8, measured). The law the row stands for:
// ASYNCHRONOUS BUILDING CHANGES WHEN THE PICTURE ARRIVES, NEVER WHICH PICTURE.
// THE LAWS: (1) S's picture, once its scene reads complete (no completeness term: no 4, no 64) and has stopped moving
// (THE SETTLE, below: kStill equal frames, bounded at kSettleCap), is R's settled picture within one display code on
// every pixel (one code: the display's quantum; a held picture is exact, so a code is the rounding of an equal radiance
// reached through another history, never a different picture).
// SUPERSEDED BY 7.1 AND DELETED (BATCH 3): the old law (2), "S's Complete frames put no compute dispatch off", and its
// control "S joined an in-flight request (computeJoins > 0)" stated the pre-7.1 rule (an asynchronous scene's Complete
// frame joined); an asynchronous scene now never joins, so both read their opposite by design.
// THE CONTROL: S's picture at its first INCOMPLETE frame is NOT R's settled picture (> 0 px over one code) - the
// comparison of (1) made before S is complete fails, so (1) is not a run where S was never late (the row's red-once).
#include "jahshaka/engine/Engine.h"
#include "jahshaka/engine/GiParams.h"
#include "jahshaka/engine/Pictures.h"
#include "jahshaka/engine/Published.h"
#include "jahshaka/engine/Shaders.h"
#include "jahshaka/engine/Sky.h"
#include "../../irisgl/tests/support/enginetesthelpers.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>
using namespace jahshaka::engine;

static int failures = 0;
#define CHECK(cond, ...) do { if (cond) { std::printf("ok:   "); std::printf(__VA_ARGS__); std::printf("\n"); } \
    else { std::printf("FAIL: "); std::printf(__VA_ARGS__); std::printf("\n"); ++failures; } std::fflush(stdout); } while (0)

/// THE SETTLE (law (1), the lead's re-statement 2026-11-29): a run's picture is SETTLED at the first frame that ends
/// kStill frames in a row whose scene is complete (completeness terms 0) and whose display codes did not move from the
/// frame before - the hold: a held picture never moves by a code at rest (CODING_RULES § 2, THE REST LAWS), so a still
/// run of kStill equal frames is the rest, not a pause in a drift (one equal pair could be a crossing). THE BOUND,
/// kSettleCap: the gather's settle to its hold is bounded at 120 frames on the rays (gi.cascades.mover, ROUTE-ROWS-1
/// stage 3), plus the door's per-scene landing (2 refused frames measured here) and the still run: 128. A run not
/// settled by then FAILS the row (a picture that never rests is no verdict on (1)).
static constexpr int kStill = 4;
static constexpr int kSettleCap = 128;
/// The door's hold on each background compile (ms): an INJECTED SLOWNESS whose only job is to be longer than a dispatch -
/// a request still in flight when its own frame dispatches it (requested and dispatched in the same frame), so S's
/// first frames defer. THE LAW NEVER RESTS ON ITS LENGTH: the CONTROL (S's picture before complete is not R's) is what
/// proves S was late, and it FAILS THE ROW when it reads 0 (a CHECK, never skipped). A loaded box makes a hold longer,
/// never shorter: the direction is safe.
static constexpr double kServiceSlowMs = 10.0;

/// THE PRIMING SETTLE (the header): a wait for the service before each priming frame, until the priming scene reads
/// complete with every ray build landed - each round lands one level of every chain (measured at 7.1: R complete at its
/// 2nd frame, S at its 11th, batch3/measureB2.txt). R and S follow the same rule, so their counts may differ: the
/// measured phase is a fresh view and scene and (1) compares SETTLED pictures (S's measured history differs from R's
/// anyway: its deferrals). THE BOUND, kPrimeCap: a hang guard, never the law's bar - a priming not complete by then
/// FAILS the row (the premise of (1) not met), never measured.
static constexpr int kPrimeCap = 64;

struct Run {
    Image picture;                 ///< the settled picture (THE SETTLE)
    Image early;                   ///< the picture of the first INCOMPLETE frame (law (1)'s control: S's, before it lands)
    bool ok = false, primed = false, settled = false, earlyOk = false;
    int primeFrames = 0, incompleteFrames = 0, settleFrame = 0, drawn = 0;
};

/// The worst channel difference in display codes between two pictures of one size (256 when they differ in size).
static int worstCode(const Image &a, const Image &b)
{
    if (a.rgba.size() != b.rgba.size() || a.rgba.empty()) return 256;
    int worst = 0;
    for (size_t i = 0; i < a.rgba.size(); ++i)
        if ((i & 3u) != 3u) worst = std::max(worst, std::abs(int(a.rgba[i]) - int(b.rgba[i])));
    return worst;
}
/// The pixels of `b` more than one display code from `a` in any channel.
static int pixelsOverOneCode(const Image &a, const Image &b)
{
    int n = 0;
    for (size_t i = 0; i + 3 < a.rgba.size() && i + 3 < b.rgba.size(); i += 4)
        for (size_t k = 0; k < 3; ++k)
            if (std::abs(int(a.rgba[i + k]) - int(b.rgba[i + k])) > 1) { ++n; break; }
    return n;
}

/// The floor, the box, the sun, the atmosphere sky and the voxel GI at High with bounces.
static bool buildScene(Scene *s)
{
    const NodeId floor = enginetest::addTestCube(s, Colour(0.6f, 0.6f, 0.6f), 0.0f, 0.9f);
    const NodeId box = enginetest::addTestCube(s, Colour(0.8f, 0.3f, 0.2f), 0.0f, 0.6f);
    if (!floor || !box) return false;
    enginetest::setNodePosition(s, floor, Vec3(0.0f, -0.1f, 0.0f));
    enginetest::setNodeScale(s, floor, Vec3(8.0f, 0.2f, 8.0f));
    enginetest::setNodePosition(s, box, Vec3(0.0f, 0.5f, 0.0f));
    if (!enginetest::addDirectionalLight(s, Vec3(0.3f, -1.0f, 0.2f), 2.0f)) return false;
    SkyDesc d;
    d.mode = SkyMode::Atmosphere;   // the atmosphere's tables and the convolution
    if (!s->setSky(d)) return false;
    GiParams gi;
    gi.mode = GiMode::Vct;
    gi.quality = GiQuality::High;
    gi.bounces = true;
    return s->setGlobalIllumination(gi);
}

static Run runOnce(bool slowAsync)
{
    Run r;
    // two engines in one process, one after the other: the real destroy between them (the SMAA picture row's way)
    EngineConfig cfg = enginetest::testEngineConfig(slowAsync ? "test-gi-complete-joins-s-ogre.log"
                                                              : "test-gi-complete-joins-r-ogre.log",
                                                    enginetest::EngineOverrides().realDestroy());
    std::string err;
    auto engine = Engine::create(cfg, err);
    if (!engine) { std::printf("FAIL: engine (%s)\n", err.c_str()); return r; }
    Engine *e = engine.get();
    // THE PRIMING (the header: WHY)
    {
        View *pv = e->createOffscreenView("joins_prime", 64, 64, Colour(0, 0, 0), OffscreenContract::Live);
        Scene *ps = e->createScene("joins_prime");
        if (!pv || !ps) { std::printf("FAIL: the priming view/scene (%s)\n", e->lastError().c_str()); return r; }
        if (!enginetest::requireRays(e, "the scene gathers on the ray tier")) return r;
        pv->setAsyncShaders(slowAsync);
        pv->setScene(ps);
        enginetest::testCameraLookAt(pv, Vec3(0.0f, 2.0f, 5.0f), Vec3(0.0f, 0.5f, 0.0f));
        if (!buildScene(ps)) { std::printf("FAIL: the priming scene (%s)\n", e->lastError().c_str()); return r; }
        enginetest::frames(e, 1);
        e->prepareRayPipelines();
        AsyncShaderStats st = e->published().shaders;
        for (r.primeFrames = 1; r.primeFrames < kPrimeCap && !r.primed; ++r.primeFrames) {
            e->waitForAsyncShaders();
            enginetest::frames(e, 1);
            st = e->published().shaders;
            r.primed = !ps->published().completeness.incomplete && st.rayBuildsInFlight == 0u && st.rayBuildsLanded > 0u;
        }
        std::printf("    %s's priming, %d frames: the scene %s, %llu ray build(s) landed, %u in flight\n",
                    slowAsync ? "S" : "R", r.primeFrames, ps->published().completeness.incomplete ? "INCOMPLETE" : "complete",
                    st.rayBuildsLanded, st.rayBuildsInFlight);
        pv->setScene(nullptr);
        enginetest::destroyView(e, pv);
        enginetest::poseRegistry().erase(ps);
        e->destroyScene(ps);
    }
    View *view = e->createOffscreenView("joins", 64, 64, Colour(0, 0, 0), OffscreenContract::Live);
    Scene *scene = e->createScene("joins");
    if (!view || !scene) { std::printf("FAIL: view/scene (%s)\n", e->lastError().c_str()); return r; }
    view->setAsyncShaders(slowAsync);
    view->setScene(scene);
    enginetest::testCameraLookAt(view, Vec3(0.0f, 2.0f, 5.0f), Vec3(0.0f, 0.5f, 0.0f));
    if (!buildScene(scene)) { std::printf("FAIL: the scene (%s)\n", e->lastError().c_str()); return r; }
    // THE SITES THIS SCENE REACHES (declared, asserted on frame 1): the gather (a ray scene's every view), the store;
    // the voxel GI's arm and record, the atmosphere's tables and the convolution.
    enginetest::declareRoutes(view, scene, enginetest::Routes().gather().store(),
                              slowAsync ? "gi.async_same_picture S's view" : "gi.async_same_picture R's view");
    if (slowAsync) e->setArm("shaders.serviceSlow", kServiceSlowMs);
    Image prev;
    int still = 0;
    r.ok = true;
    for (int f = 1; f <= kSettleCap && r.ok; ++f) {
        // THE WAIT ON THE PUBLISHED STATE (the header): work still pending after the frame before is landed first
        if (e->published().shaders.pending > 0u) e->waitForAsyncShaders();
        enginetest::frames(e, 1);   // the default pace: Complete
        ++r.drawn;
        const unsigned terms = scene->published().completeness.terms;
        Image img;
        r.ok = view->readPixels(img) && !img.rgba.empty();
        if (terms) {
            std::printf("    %s frame %d: incomplete, terms %u\n", slowAsync ? "S" : "R", f, terms);
            ++r.incompleteFrames;
            if (!r.earlyOk) { r.early = img; r.earlyOk = true; }
            still = 0;
        } else {
            still = (!prev.rgba.empty() && worstCode(prev, img) == 0) ? still + 1 : 0;
        }
        prev = img;
        if (still >= kStill - 1) { r.picture = img; r.settled = true; r.settleFrame = f; break; }
    }
    std::printf("    %s: %s at frame %d (%d frames drawn, %d incomplete)\n", slowAsync ? "S" : "R",
                r.settled ? "settled" : "NOT settled", r.settleFrame, r.drawn, r.incompleteFrames);
    if (slowAsync) e->setArm("shaders.serviceSlow", 0.0);
    enginetest::poseRegistry().erase(scene);
    engine.reset();
    return r;
}


int main()
{
    std::printf("== gi.async_same_picture: asynchronous building changes WHEN the picture arrives, never WHICH picture\n");
    const Run ref = runOnce(false);
    const Run slow = runOnce(true);
    CHECK(ref.ok && slow.ok, "both runs drew and read every frame");
    CHECK(ref.primed && slow.primed, "THE BOUND: both primings ended complete within %d frames (R in %d, S in %d), no "
          "ray build in flight", kPrimeCap, ref.primeFrames, slow.primeFrames);
    CHECK(ref.settled && slow.settled, "THE BOUND: both runs settled within %d frames (R at %d, S at %d)", kSettleCap,
          ref.settleFrame, slow.settleFrame);
    if (!ref.ok || !slow.ok || !ref.primed || !slow.primed || !ref.settled || !slow.settled) return 1;
    const int over = pixelsOverOneCode(ref.picture, slow.picture), earlyOver = pixelsOverOneCode(ref.picture, slow.early);
    std::printf("    S (asynchronous, the service held %.0f ms a job): %d incomplete frame(s); settled at frame %d (R at %d), "
                "worst %d code(s) from R's settled picture, %d pixel(s) over one code; its first incomplete frame: %d "
                "pixel(s) over one code\n", kServiceSlowMs, slow.incompleteFrames, slow.settleFrame, ref.settleFrame,
                worstCode(ref.picture, slow.picture), over, earlyOver);
    CHECK(slow.earlyOk && earlyOver > 0, "CONTROL of (1): S's picture BEFORE it is complete is not R's settled one (%d "
                                          "pixels over one code; %d incomplete frames) - the comparison sees a late "
                                          "picture", earlyOver, slow.incompleteFrames);
    CHECK(over == 0, "(1) S's settled picture is R's settled picture within one code on every pixel (%d over)", over);
    if (failures) std::printf("gi.async_same_picture: FAIL (%d)\n", failures);
    else std::printf("gi.async_same_picture: PASS\n");
    return failures ? 1 : 0;
}
