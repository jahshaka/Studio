// gi.settle_frames (USAGE-STATS-1 stage 3, CALL 11) - THE SETTLE IS THE FRAMES FROM THE LAST FRAME THAT BROKE GI's REST TO
// THE REST, published as GiStatus' cumulative counts (settles, settleFramesLast / Total / Max).
//
// THE STAMPS (the engine sub-step): A = the scene's settle start, moved at EVERY frame that broke the rest (a view's
// gather restart or a moved frame, OgreScreenProbeGather.cpp; the field's write, PhotonGi.cpp; the rest's true -> false
// edge, OgreScene::publishFrame); B = at the published frame where giAtRest goes false -> true, settleFramesLast = that
// frame - A, ++settles.
// THE FIXTURE: a floor and a lamp at Low, one small offscreen view, settled first. The frames are stepped ONE AT A TIME
// and every published frame number read (PublishedFrame::frame), so the test counts both ends itself: the BREAKS it sees
// are its own writes' frames, the drag's frames, a gather restart (gather.sinceRestart == 0) and a field write
// (ifdIntegrations moved); S = the newest break before the rest R.
// THE LAWS:
//   (1) ONE WRITE: a lamp step lands on the next published frame W; then settles += 1, S >= W and
//       settleFramesLast == R - S;
//   (2) A SECOND WRITE BEFORE THE REST MOVES THE START: a step at W1, another at W2 (W1 < W2, still not at rest): one
//       settle, S >= W2, settleFramesLast == R2 - S;
//   (3) A DRAG, THEN A STOP: the floor moved a little on each of 12 frames (its last frame D): S >= D (never inside the
//       drag), settleFramesLast == R3 - S;
//   (4) THE TOTALS: settleFramesTotal grew by the three spans, settleFramesMax >= each;
//   (5) A FIELD WRITE ALONE MOVES THE START (the lead's ruling): in at least one wait S was a field write's frame with
//       no restart in it (the field on: GiToggle ddgi On).
// CONTROL above zero: settleFramesLast >= gather.settleFrames - 1 (the rest's own terms; derived at the check). THE BOUND: each wait stops at 40 x gather.settleFrames + 400 frames and reds if no rest came.
// A fixture (the engine alone). Counted in frames.
#include "jahshaka/engine/Engine.h"
#include "jahshaka/engine/Photon.h"
#include "jahshaka/engine/PhotonStatus.h"
#include "jahshaka/engine/Published.h"
#include "../../irisgl/tests/support/enginetesthelpers.h"

#include <cstdio>
#include <string>

using namespace jahshaka::engine;

static int failures = 0;
#define CHECK(cond, msg)                                                                                              \
    do {                                                                                                              \
        if (cond) std::printf("  ok   %s\n", msg);                                                                    \
        else { std::printf("  FAIL %s\n", msg); ++failures; }                                                         \
    } while (0)

int main()
{
    std::string err;
    const auto cfg = enginetest::testEngineConfig("test-gi-settle-frames-ogre.log");
    auto engine = Engine::create(cfg, err);
    if (!engine) { std::printf("FAIL: engine create: %s\n", err.c_str()); return 1; }
    Engine *e = engine.get();
    int frames = 1;
    View *view = e->createOffscreenView("settle_frames", 96, 96, Colour(0, 0, 0), OffscreenContract::Live);
    Scene *scene = e->createScene("settle_frames");
    if (!view || !scene) { std::printf("FAIL: view/scene\n"); return 1; }
    view->setScene(scene);
    scene->setAmbient(Colour(0, 0, 0), Colour(0, 0, 0));
    const Colour white(0.6f, 0.6f, 0.6f);
    const NodeId floor = enginetest::leakroom::addSlab(scene, white, Vec3(0, -0.1f, 0), Vec3(8.0f, 0.2f, 8.0f));
    const NodeId lamp = scene->createNode();
    scene->setNodeTransform(lamp, Vec3(0.0f, 2.0f, 0.0f), Quat(), Vec3(1, 1, 1));
    LightDesc l;
    l.type = LightType::Point;
    l.colour = Colour(1.0f, 1.0f, 1.0f);
    l.intensity = 4.0f;
    l.range = 8.0f;
    scene->setLight(lamp, l);
    enginetest::testCameraLookAt(view, Vec3(0.0f, 3.0f, 4.0f), Vec3(0.0f, 0.0f, 0.0f));
    GiParams gi;
    gi.mode = GiMode::Vct;
    gi.quality = GiQuality::Low;
    gi.ddgi = GiToggle::On;   // THE FIELD on: its writes are stamp A's second signal
    if (!scene->setGlobalIllumination(gi)) { std::printf("FAIL: the GI builds\n"); return 1; }
    // THE DECLARED ROUTE (CODING_RULES § 6): the view runs the GATHER over the voxel store, asserted on frame 1.
    enginetest::declareRoutes(view, scene, enginetest::Routes().gather().store(), "gi.settle_frames' view");
    e->waitForAsyncShaders();

    const auto step = [&] {
        enginetest::frames(e, 1);
        ++frames;
        return scene->published();
    };
    unsigned bound = 400u;
    // THE BREAKS THE TEST SEES ITSELF on each published frame: a gather RESTART (gather.sinceRestart == 0, the views'
    // fold) and a FIELD WRITE (ifdIntegrations moved: the count the harvest compares). `last` = the newest break frame.
    unsigned long long last = 0ull, integrations = scene->published().gi.ifdIntegrations;
    int fieldMoves = 0;   // the waits whose newest break was a field write alone (no restart and no write of ours)
    int fieldWrites = 0, fieldOnRestart = 0;
    const auto see = [&](const PublishedFrame &p) {
        bool field = false;
        if (p.gi.ifdIntegrations != integrations) { integrations = p.gi.ifdIntegrations; field = true; }
        if (field) ++fieldWrites;
        if (field && p.gi.gather.sinceRestart == 0u) ++fieldOnRestart;
        if (field || p.gi.gather.sinceRestart == 0u) last = p.frame;
        return field && p.gi.gather.sinceRestart != 0u;
    };
    // THE REST (bounded): the published frame number of the first frame at rest, 0 if none came within the bound.
    const auto rest = [&]() -> unsigned long long {
        bool fieldLast = false;
        for (unsigned f = 0; f < bound; ++f) {
            const PublishedFrame &p = step();
            if (p.gi.giAtRest) {
                if (fieldLast) ++fieldMoves;
                return p.frame;
            }
            const unsigned long long before = last;
            const bool fieldAlone = see(p);
            if (last != before) fieldLast = fieldAlone;
        }
        return 0ull;
    };
    if (!rest()) { std::printf("FAIL: the scene never came to rest first\n"); return 1; }
    const unsigned n = scene->published().gi.gather.settleFrames;
    bound = 40u * n + 400u;
    std::printf("   gather.settleFrames %u; the bound %u frames a wait\n", n, bound);
    const GiStatus g0 = scene->published().gi;

    // (1) ONE WRITE
    // A write of ours: the next published frame breaks the rest (its frame is a break whatever the gather says).
    const auto write = [&](float intensity) {
        l.intensity = intensity;
        scene->setLight(lamp, l);
        const PublishedFrame p = step();
        see(p);
        last = p.frame;
        return p;
    };
    const unsigned long long w = write(8.0f).frame;
    const unsigned long long r = rest();
    const unsigned long long s1 = last;   // the newest break before the rest (the write, a restart or a field write)
    const GiStatus g1 = scene->published().gi;
    std::printf("   (1) write at f%llu, newest break f%llu, rest at f%llu: settleFramesLast %llu, settles %llu -> %llu\n",
                w, s1, r, g1.settleFramesLast, g0.settles, g1.settles);
    CHECK(r != 0ull, "(1) THE REST CAME within the bound");
    CHECK(g1.settles == g0.settles + 1ull && s1 >= w && g1.settleFramesLast == r - s1,
          "(1) ONE WRITE: settles += 1, settleFramesLast = the rest's frame - the newest break's (the write or later)");
    // CONTROL above zero, from the rest's own terms (PhotonGi.cpp giStatus): a gather restart holds the rest N published
    // frames (`gather.settled` = sinceRestart >= N); the field's write holds it while giWriterFrame() - mIfdWriteFrame < N,
    // its frame taken at the readback's harvest, which the published count sees one frame later: N - 1.
    CHECK(n > 0u && g1.settleFramesLast + 1u >= n, "CONTROL: settleFramesLast >= gather.settleFrames - 1");

    // (2) A SECOND WRITE BEFORE THE REST
    const unsigned long long w1 = write(4.0f).frame;
    for (int i = 0; i < 3; ++i) see(step());
    const PublishedFrame p2 = write(6.0f);
    const unsigned long long w2 = p2.frame;
    const bool notYet = !p2.gi.giAtRest;
    const unsigned long long r2 = rest();
    const unsigned long long s2 = last;
    const GiStatus g2 = scene->published().gi;
    std::printf("   (2) writes at f%llu and f%llu, newest break f%llu, rest at f%llu: settleFramesLast %llu\n", w1, w2, s2,
                r2, g2.settleFramesLast);
    CHECK(r2 != 0ull && notYet && w1 < w2, "(2) the second write came before the rest, and the rest came");
    CHECK(g2.settles == g1.settles + 1ull && s2 >= w2 && g2.settleFramesLast == r2 - s2,
          "(2) THE SECOND WRITE MOVES THE START: one settle, from the second write or later");

    // (3) A DRAG, THEN A STOP
    unsigned long long d = 0ull;
    for (int i = 1; i <= 12; ++i) {
        scene->setNodeTransform(floor, Vec3(0.02f * float(i), -0.1f, 0), Quat(), Vec3(1, 1, 1));
        const PublishedFrame p = step();
        see(p);
        d = last = p.frame;   // a moved frame breaks the rest (the gather's !restStill)
    }
    const unsigned long long r3 = rest();
    const unsigned long long s3 = last;
    const GiStatus g3 = scene->published().gi;
    std::printf("   (3) the drag's last frame f%llu, newest break f%llu, rest at f%llu: settleFramesLast %llu\n", d, s3,
                r3, g3.settleFramesLast);
    CHECK(r3 != 0ull && g3.settles == g2.settles + 1ull && s3 >= d && g3.settleFramesLast == r3 - s3,
          "(3) A DRAG, THEN A STOP: the settle starts at the drag's last frame or later, never inside it");

    // (4) THE TOTALS
    const unsigned long long spans = (r - s1) + (r2 - s2) + (r3 - s3);
    CHECK(g3.settleFramesTotal - g0.settleFramesTotal == spans && g3.settleFramesMax >= r - s1 &&
              g3.settleFramesMax >= r2 - s2 && g3.settleFramesMax >= r3 - s3,
          "(4) THE TOTALS: the total grew by the three spans, the max holds each");
    // (5) A FIELD WRITE ALONE MOVES THE START (the lead's ruling): a wait whose newest break was a field write with no
    // restart that frame - its span (checked by (1)-(3)) starts at that write.
    std::printf("   (5) field writes seen %d (%d on a restart's frame); waits whose start a field write alone moved: %d\n",
                fieldWrites, fieldOnRestart, fieldMoves);
    CHECK(fieldMoves > 0, "(5) A FIELD WRITE ALONE MOVED THE START in at least one wait");

    std::printf("\nframes %d\n%s (%d failure%s)\n", frames, failures ? "FAILED" : "PASSED", failures,
                failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}
