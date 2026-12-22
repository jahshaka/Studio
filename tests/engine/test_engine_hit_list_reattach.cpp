// engine.hit_list_reattach (HISTORY-1 stage 2) — THE HIT LIST IS THE VIEW's, NEVER ITS PAST SCENE's.
// LAW (a discrete state is a pure function of its inputs: HISTORY-1's L3): a scene attached to a view builds the view's
// hit list at the view's CREATION size (kHitListCreateShare x W x H, whole rows of kHitListWidth: OgreView::
// hitListCreateRows): its first read-back's capacity equals the creation records whatever an earlier scene's overflow
// grew the list to and whatever definition rebuild baked those rows (RayQueryStatus::HitListView). THE PATH (red before:
// OgreView::setScene rebuilt the definition only on sceneShapeMoved(), which compares no rows, so a definition rebuilt
// while the list was grown came back grown):
// - scene A GROWS the list. The list grows only when a retired frame's demand passed it (RayQueryTier::readHitCounters'
//   overflow, OgreView::sizeHitList doubling the rows). At the tier's own probe stride the gather's demand is UNDER the
//   creation size even with every hit a record (measured at 320 x 180: 28,160-30,720 records a frame against 32,768
//   created; 0 with the arm off), so it never overflows by itself: the arm gather.decodeHits (every gather hit a record)
//   with gather.stride 4 (3,600 probes: 112,640-117,760 records a frame, the list doubled twice to 131,072) makes it;
// - ONE definition rebuild while grown (setBackground: the chain bakes max(grown, created) rows, OgreView::chainDesc) -
//   without it the definition still holds the creation rows (the growth re-makes the textures in place, never the graph);
// - the arms off; A detached (its rows reset); B, a scene of A's shape, attached.
// CONTROL: A's list grew past its creation size.
#include "jahshaka/engine/Engine.h"
#include "jahshaka/engine/GiParams.h"
#include "jahshaka/engine/PostFx.h"
#include "jahshaka/engine/Published.h"
#include "../../irisgl/tests/support/enginetesthelpers.h"

#include <cstdio>

using namespace jahshaka::engine;

static int failures = 0;
#define CHECK(cond, msg)                                                                                              \
    do {                                                                                                              \
        if (cond) std::printf("  ok   %s\n", msg);                                                                    \
        else { std::printf("  FAIL %s\n", msg); ++failures; }                                                         \
    } while (0)

namespace {
// one shape for both scenes: the closed leak room, its lamps and its camera; GI by the voxel store with the gather
Scene *makeScene(Engine *e, View *view, const char *name)
{
    Scene *s = e->createScene(name);
    if (!s) return nullptr;
    enginetest::leakroom::build(s, view, 0.3f);
    GiParams gi;
    gi.mode = GiMode::Vct;
    gi.quality = GiQuality::Epic;
    if (!s->setGlobalIllumination(gi)) return nullptr;
    return s;
}
const RayQueryStatus::HitListView *hitView(Scene *s)
{
    const auto &v = s->published().rayQuery.hitViews;
    return v.size() == 1 && v[0].capacity ? &v[0] : nullptr;
}
}   // namespace

int main()
{
    std::string err;
    const auto cfg = enginetest::testEngineConfig("test-engine-hit-list-reattach-ogre.log");
    auto engine = Engine::create(cfg, err);
    if (!engine) { std::printf("FAIL: engine create: %s\n", err.c_str()); return 1; }
    Engine *e = engine.get();
    View *view = e->createOffscreenView("reattach", 320, 180, Colour(0, 0, 0), OffscreenContract::Live);
    // (the post chain on the offscreen view, jahlab's opt-in: its prepass carries the hit decode the arm feeds)
    if (view) {
        PostFxDesc fx;
        fx.allowOffscreen = true;
        view->setPostFx(fx);
    }
    Scene *a = view ? makeScene(e, view, "a") : nullptr;
    if (!view || !a) { std::printf("FAIL: the view and scene A\n"); return 1; }
    view->setScene(a);
    enginetest::declareRoutes(view, a, enginetest::Routes().gather().store(), "engine.hit_list_reattach's scene A");
    e->waitForAsyncShaders();
    enginetest::frames(e, 1);
    if (!enginetest::requireRays(e, "engine.hit_list_reattach")) return 1;
    // (1) A GROWS THE LIST (bounded: the list doubles on a frame that overflowed it, read kFramesInFlight frames late;
    // measured: grown by frame 8)
    CHECK(e->setArm("gather.decodeHits", 1.0) && e->setArm("gather.stride", 4.0),
          "the arms gather.decodeHits and gather.stride 4 are on");
    unsigned long long created = 0, grown = 0, records = 0;
    int f = 0;
    for (; f < 40; ++f) {
        enginetest::frames(e, 1);
        if (const RayQueryStatus::HitListView *h = hitView(a)) {
            created = h->firstCapacity;
            grown = h->capacity;
            records = h->records;
            if (grown > created) break;
        }
    }
    std::printf("   scene A: the list created at %llu records, grown to %llu by frame %d (the read-back's demand %llu)\n",
                created, grown, f + 1, records);
    CHECK(created > 0 && grown > created, "(control) scene A's overflow grew its list past the creation size");
    // (2) ONE DEFINITION REBUILD WHILE GROWN (the chain bakes the grown rows), the arms off, A detached
    view->setBackground(Colour(0.05f, 0.05f, 0.05f));
    enginetest::frames(e, 2);
    e->setArm("gather.decodeHits", 0.0);
    e->setArm("gather.stride", 0.0);
    view->setScene(nullptr);
    // (3) B, A's shape, attached: its first read-back's list is the creation size
    Scene *b = makeScene(e, view, "b");
    if (!b) { std::printf("FAIL: scene B\n"); return 1; }
    view->setScene(b);
    enginetest::declareRoutes(view, b, enginetest::Routes().gather().store(), "engine.hit_list_reattach's scene B");
    unsigned long long first = 0, capacity = 0;
    for (f = 0; f < 20; ++f) {
        enginetest::frames(e, 1);
        if (const RayQueryStatus::HitListView *h = hitView(b)) {
            first = h->firstCapacity;
            capacity = h->capacity;
            break;
        }
    }
    std::printf("   scene B (A's shape, re-attached): first read-back at frame %d: first capacity %llu, capacity %llu; "
                "the creation size %llu (A grew to %llu)\n", f + 1, first, capacity, created, grown);
    CHECK(capacity == created && first == created,
          "THE HIT LIST IS THE VIEW's: the re-attached scene's list is the creation size, never its past scene's rows");
    e->destroyScene(a);
    e->destroyScene(b);
    e->destroyView(view);
    enginetest::frames(e, 1);
    std::printf("engine.hit_list_reattach: %s\n", failures ? "FAILED" : "PASSED");
    return failures ? 1 : 0;
}
