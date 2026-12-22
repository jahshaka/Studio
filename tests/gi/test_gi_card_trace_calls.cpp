// gi.card_trace_calls (RELIGHT-A, sub-step A of SPECS/team/architect/DECISION-relight-budget.md; PHOTON_AUDIT_PLAN step 4)
// - THE CARDS' GATHER COUNTS ITS TRACE CALLS, AND THE COUNT IS CONSERVED.
//
// THE UNIT: the relight budget charges a card in TRACE CALLS - every ray query the gather kernel starts
// (rq_card_gather.comp, counted by jah_rq_alpha.glsl's JAH_RQ_INIT under JAH_RQ_COUNT_TRACES), read back a fixed lag
// later as a COUNT (CardCacheStatus::gather.traces; per card CardSample::gatherTraces) - never a clock.
//
// THE CLOSED FORM (rq_card_gather.comp main, read at its lines): a texel of a card is DRAWN where its depth is > 0; every
// drawn texel starts ONE query, the buried test (jahRayOriginBuried: a lift that crosses a front face). A buried texel
// stops there (counted `buried`); every other drawn texel is GATHERED (counted `texels`) and starts one query a TRIP -
// the n cosine rays and the M NEE draws that pass jahGatherTrip (each counted `rays`, one to one with its JAH_RQ_INIT).
// Past that, a query is started only at a HIT, by the hit's own secondaries: the traced specular lobe (C2:
// jahHitSpecularLobeTraced - one ray when the hit's specular weight is above 0 and its draw stays above the surface,
// and its portal / lamp-image picks), a mirror continuation, and the direct light's shadow rays at a cascade-answered
// hit (a lamp's, the sun's, an area light's strata). So for any scene
//     traces = (texels + buried) + rays + S,     S >= 0 the hits' secondaries,
// and in THIS scene S = 0 EXACTLY: no light at all (no shadow ray anywhere, no NEE target: M = 0), and every surface's
// specular weight 0 (kS = 0: PhotonVoxelMaterial's specularWeight, the hit table's word 13 - jahHitMaterial's metal is
// 0, so jahHitSpecularLobeTraced returns before its ray and no mirror is continued). THE LAWS, exact integers:
//   (1) traces == texels + buried + rays over every dispatch read back (the counter misses no class of call, adds none);
//   (2) tracesByCard == traces: the per-card words (what the plan charges, OgreRayQuery.cpp foldCardGatherCounts) sum
//       to the dispatch's own total (no record's calls lost or double-counted);
//   (3) a carded point of the room reads its card's gatherTraces > 0 (the per-card channel reaches the cache's record).
// THE CONTROL (reads above zero): the same room's material given its default specular (kS = 1) - every front hit whose
// GGX draw stays above the surface now traces its lobe - and over the dispatches of that relight S > 0.
// IT PRINTS the calls a texel and the GPU time a call: the monitor's cards.gather spans (the engine's own timestamps)
// over the same dispatches' calls - a MEASURE (RELIGHT-A's report; no bar: the frame law is sub-step D's row).
// A fixture (the engine alone, one small offscreen view). Counted in frames.
#include "jahshaka/engine/Engine.h"
#include "jahshaka/engine/GiCards.h"
#include "jahshaka/engine/GiParams.h"
#include "jahshaka/engine/GiStatus.h"
#include "jahshaka/engine/Materials.h"
#include "jahshaka/engine/Mesh.h"
#include "jahshaka/engine/Monitor.h"
#include "jahshaka/engine/Published.h"
#include "../../irisgl/tests/support/enginetesthelpers.h"

#include <cstdio>
#include <vector>
using namespace jahshaka::engine;

namespace {
int g_fail = 0;
void check(bool ok, const char *what)
{
    std::printf("%s %s\n", ok ? "  ok  " : "  FAIL", what);
    if (!ok) ++g_fail;
}
NodeId box(Scene *s, const Vec3 &at, const Vec3 &size, MaterialId mat)
{
    const NodeId node = s->createNode();
    MeshData d = enginetest::unitCubeMesh();
    d.cards = enginetest::boxCards(0.5f);
    const MeshId mesh = s->createMesh(d);
    if (!node || !mesh || !mat || !s->attachMesh(node, mesh, mat)) return 0;
    enginetest::poseRegistry()[s][node] = enginetest::NodePose{};
    enginetest::setNodePosition(s, node, at);
    enginetest::setNodeScale(s, node, size);
    return node;
}
/// the gather's counts at one reading
struct Counts {
    unsigned long long dispatches = 0ull, traces = 0ull, byCard = 0ull, rays = 0ull, texels = 0ull, buried = 0ull;
};
Counts countsOf(const GiStatus &g)
{
    Counts c;
    c.dispatches = g.cards.gather.dispatches;
    c.traces = g.cards.gather.traces;
    c.byCard = g.cards.gather.tracesByCard;
    c.rays = g.cards.gather.rays;
    c.texels = g.cards.gather.texels;
    c.buried = g.cards.gather.buried;
    return c;
}
}   // namespace

int main()
{
    std::string err;
    auto engine = Engine::create(enginetest::testEngineConfig("test-gi-card-trace-calls-ogre.log"), err);
    if (!engine) { std::printf("FAIL: engine: %s\n", err.c_str()); return 1; }
    Engine *e = engine.get();
    int frames = 1;
    double gatherMs = 0.0;
    unsigned long long gatherSpans = 0ull;
    const auto drainMonitor = [&] {
        std::vector<MonitorRecord> records;
        while (e->popMonitorRecords(records) > 0) {}
        for (const MonitorRecord &r : records)
            for (const CacheWork &w : r.cacheWork)
                if (w.detail == "cards.gather" && w.gpuMs >= 0.0f) { gatherMs += double(w.gpuMs); ++gatherSpans; }
    };
    const auto run = [&](int n) { enginetest::frames(e, n); frames += n; drainMonitor(); };
    View *view = e->createOffscreenView("card_trace_calls", 256, 256, Colour(0, 0, 0), OffscreenContract::StillPicture);
    Scene *scene = e->createScene("card_trace_calls");
    if (!view || !scene) { std::printf("FAIL: view/scene\n"); return 1; }
    view->setScene(scene);
    {
        PostFxDesc fx;
        fx.allowOffscreen = true;
        fx.ssr = 0;   // the gather's calls are the subject: no ray reflection beside it
        fx.hdrReadback = true;
        view->setPostFx(fx);
    }
    // THE ROUTE (CODING_RULES section 6, source.testing_rules R16): the gather (ssr 0: no ray reflection), the field
    // (ddgi on), the cards and the store, GI paused (updateBudget 0); asserted on the first frame
    enginetest::declareRoutes(view, scene, enginetest::Routes().gather().field().cards().store().paused(),
                              "gi.card_trace_calls's view");
    // THE ROOM: a closed 4 x 3 x 4 m box of 0.4 m slabs, every surface one rough matte material with NO specular (kS 0)
    PbrParams matte;
    matte.albedo = Colour(0.6f, 0.6f, 0.6f);
    matte.roughness = 0.9f;
    matte.specularColour = Colour(0.0f, 0.0f, 0.0f);
    const MaterialId mat = scene->createPbrMaterial(matte);
    box(scene, Vec3(0.0f, -0.2f, 0.0f), Vec3(4.8f, 0.4f, 4.8f), mat);
    box(scene, Vec3(0.0f, 3.2f, 0.0f), Vec3(4.8f, 0.4f, 4.8f), mat);
    box(scene, Vec3(-2.2f, 1.5f, 0.0f), Vec3(0.4f, 3.0f, 4.0f), mat);
    box(scene, Vec3(2.2f, 1.5f, 0.0f), Vec3(0.4f, 3.0f, 4.0f), mat);
    box(scene, Vec3(0.0f, 1.5f, -2.2f), Vec3(4.8f, 3.0f, 0.4f), mat);
    box(scene, Vec3(0.0f, 1.5f, 2.2f), Vec3(4.8f, 3.0f, 0.4f), mat);
    box(scene, Vec3(0.6f, 0.4f, -0.5f), Vec3(0.8f, 0.8f, 0.8f), mat);   // a block on the floor: hits at two depths

    // THE REST (gi.sealed_sky's): the chain owes nothing, and the cache admitted, captured and relit nothing, for 30
    // frames in a row - past the gather counts' read-back lag (OgreRayQuery.cpp foldCardGatherCounts: framesInFlight)
    const auto settle = [&] {
        unsigned long long relights = ~0ull, admitted = ~0ull;
        int quiet = 0, f = 0;
        for (; f < 600 && quiet < 30; ++f) {
            run(1);
            const GiStatus g = scene->published().gi;
            const bool cardsStill = g.cards.built && g.cards.relights == relights && g.cards.admitted == admitted &&
                                    g.cards.queueLength == 0u;
            relights = g.cards.relights;
            admitted = g.cards.admitted;
            quiet = (!g.chainOwed && !g.feedbackOwed && cardsStill && !g.ifdWorking) ? quiet + 1 : 0;
        }
        return quiet >= 30 ? f - quiet : -1;
    };

    GiParams gi;
    gi.mode = GiMode::Vct;
    gi.quality = GiQuality::High;
    gi.ddgi = GiToggle::On;
    gi.cards = true;
    gi.bounces = true;
    gi.updateBudget = 0;
    // THE GPU TIME of every gather dispatch from the first (the monitor's cards.gather spans: the engine's timestamps)
    e->setFrameMonitor(MonitorLevel::Review);
    if (!scene->setGlobalIllumination(gi)) { std::printf("FAIL: the GI builds\n"); return 1; }
    e->waitForAsyncShaders();
    enginetest::testCameraLookAt(view, Vec3(-1.2f, 1.6f, 1.4f), Vec3(1.0f, 0.8f, -1.6f));
    const int rest = settle();
    run(6);   // the GPU samples come back a few frames late
    const Counts a = countsOf(scene->published().gi);
    const double msA = gatherMs;
    const unsigned long long spansA = gatherSpans;
    std::printf("   (1) at rest after %d frames: %llu dispatches (%llu timed), %llu trace calls (by card %llu) = %llu "
                "texels + %llu buried + %llu rays + %lld more\n", rest, a.dispatches, spansA, a.traces, a.byCard,
                a.texels, a.buried, a.rays, (long long)a.traces - (long long)(a.texels + a.buried + a.rays));
    if (a.texels > 0ull && a.traces > 0ull)
        std::printf("   MEASURE calls a texel gathered %.3f; GPU %.3f ms over %llu calls = %.3f ns a call\n",
                    double(a.traces) / double(a.texels), msA, a.traces, 1.0e6 * msA / double(a.traces));
    check(rest >= 0 && a.dispatches > 0ull && a.texels > 0ull && a.rays > 0ull,
          "the room comes to rest and its cards' TLAS gather ran (its counts read back)");
    check(a.traces == a.texels + a.buried + a.rays,
          "(1) THE CLOSED FORM: with no light and no specular every trace call is a texel's buried test or its trip");
    check(a.byCard == a.traces, "(2) CONSERVATION: the cards' own words sum to the dispatches' total");
    {
        // (3) the per-card channel: points on the room's floor read their card's last gather's calls
        unsigned read = 0u, counted = 0u;
        for (int k = 0; k < 8; ++k) {
            CardSample cs;
            const Vec3 at(-1.6f + 0.4f * float(k), 0.0f, 1.2f);
            if (!scene->readCardAt(at, Vec3(0, 1, 0), cs) || !cs.ok) continue;
            ++read;
            if (cs.gatherTraces > 0) ++counted;
        }
        std::printf("   (3) %u floor points carded, %u read their card's trace calls\n", read, counted);
        check(read > 0u && counted == read, "(3) every carded point's card carries its last gather's trace calls");
    }

    // THE CONTROL: the default specular (kS 1) - every front hit whose lobe draw stays above it traces its lobe
    PbrParams spec = matte;
    spec.specularColour = Colour(1.0f, 1.0f, 1.0f);
    if (!scene->setPbrMaterial(mat, spec)) { std::printf("FAIL: the material edit\n"); return 1; }
    const int restC = settle();
    run(6);
    const Counts b = countsOf(scene->published().gi);
    const unsigned long long dT = b.traces - a.traces, dTex = b.texels - a.texels, dBur = b.buried - a.buried,
                             dRays = b.rays - a.rays;
    const long long secondaries = (long long)dT - (long long)(dTex + dBur + dRays);
    std::printf("   (control) at rest after %d frames: %llu dispatches, %llu trace calls = %llu texels + %llu buried + "
                "%llu rays + %lld secondaries\n", restC, b.dispatches - a.dispatches, dT, dTex, dBur, dRays, secondaries);
    if (dTex > 0ull && dT > 0ull)
        std::printf("   MEASURE (specular on) calls a texel gathered %.3f; GPU %.3f ms over %llu calls = %.3f ns a call\n",
                    double(dT) / double(dTex), gatherMs - msA, dT, 1.0e6 * (gatherMs - msA) / double(dT));
    check(restC >= 0 && b.dispatches > a.dispatches && secondaries > 0ll,
          "THE CONTROL: with the specular on, the hits' lobe rays are counted above the closed form's");
    check(b.byCard == b.traces, "(2) CONSERVATION holds over the control's dispatches too");
    e->setFrameMonitor(MonitorLevel::Off);
    std::printf("\n%s (%d failures, %d frames)\n", g_fail ? "FAIL" : "PASS", g_fail, frames);
    return g_fail ? 1 : 0;
}
