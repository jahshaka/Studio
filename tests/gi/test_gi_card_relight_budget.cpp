// gi.card_relight_budget (RELIGHT-B, sub-step B of SPECS/team/architect/DECISION-relight-budget.md; PHOTON_AUDIT_PLAN
// step 4) - THE CARDS' GATHER IS CHARGED IN TRACE CALLS AGAINST THE TIER's BUDGET T, AND THE BOUNCE FOLLOWS A LAMP STEP
// WITHIN A BOUND DERIVED FROM T.
//
// THE PLAN (OgreSurfaceCache.cpp planRelights, list 1): the stale cards are taken in order while their charges fit T
// (GiQualityFacts::cardIndirectTraces, published as CardCacheStatus::indirectBudgetTraces); a card is charged its LAST
// gather's trace calls (RELIGHT-A's per-card count, read back), a card never gathered the first-gather estimate; a frame's
// first card always passes. THE SCENE: a closed 4 x 3 x 4 m room of 0.4 m slabs and four blocks, one rough matte material
// of albedo 0.5 with no specular, one point lamp inside, at MEDIUM (T = 742,500 calls: the scene's whole round W is
// several T, so the budget binds; no single card reaches T - a 128^2 card at ~17 calls a texel is ~280k). After the
// room rests, the lamp STEPS (intensity x4, the lamp stays on: no call appears or vanishes - every card's draws are keyed
// to its surface, so its calls equal its last gather's and the charge is exact). THE LAWS, over every frame of the step:
//   (0) the run is the product's PACE: every arm at its default (the test door gi.cardsUnpaced at 0) and
//       CardCacheStatus::paced;
//   (1) the budget is the tier's: indirectBudgetTraces == giQualityFacts(Medium).cardIndirectTraces;
//   (2) THE PLAN STOPS AT T: the calls the plan charged a frame's gathered cards (indirectTracesLastFrame) <= T, or the
//       frame gathered ONE card (the first card always passes) - exact integers;
//   (3) THE ENGINE's OWN READBACK (CardCacheStatus::gather: the kernel's count of every query it started): every
//       dispatch read back alone (dispatches + 1 between two frames) started <= T calls - exact integers (the charge is
//       the card's last count and the step changes no call: (2) carries over to the GPU);
//   (4) THE BOUNCE FOLLOWS WITHIN K frames of the step - its last indirect relight (indirectRelights moving), then 30
//       quiet frames - with
//         K = (2 x lightWorkFrames + L + 1) + (R + 1) x (ceil(W / T) + L + 1).
//       THE DERIVATION: a ROUND is a gather of the listed cards (at most every captured card: W = indirectResidentTraces,
//       the charges summed) at T a frame, ceil(W / T) frames, then the read-back of what it moved: the GPU's listing is
//       harvested at a fixed lag of L = frames in flight + 1 (harvestIndirectReports), and the plan takes it the frame
//       after. The step's DIRECT round (the lamp's region relights every card it reaches, list 2, at cardLightTexels a
//       frame) is no longer than a gather round: at Medium T / cardLightTexels = 742,500 / 131,072 = 5.7 calls a texel,
//       below any texel's calls (16 rays + its buried test) - so it is the "+ 1" round. R is THE ROUNDS THE ENGINE
//       COUNTED (CardCacheStatus::workRound, R3 (c): a relight listed card to card by a round n - 1 move is round n; the
//       deepest over the step): how many rounds a step takes is the bounce's convergence, not the budget's - this law is
//       the budget's PACE, at most ceil(W / T) + L + 1 frames a round. (REVIEWED, RELIGHT-B's first run: the design's R =
//       ceil(log2 D) + 1 with D the readers' largest move in DISPLAY codes (moveCodesLast: 85 -> R 8) under-counts - a
//       card is listed in its OWN sensitivity code, its lit texels' lowest radiance (JahCardIndirect_cs), finer than a
//       display code: the step's charged work read 13.6 W. The halving at albedo 0.5 stands; its unit is the
//       listing's.) The voxel store's own relight of the lamp's change runs beside them, its whole chain within 2 x lightWorkFrames frames (GiParams' floor law; its
//       bounces off here: one relight, no feedback rounds), and lists the cards that read it once more after its lag:
//       the first term, before the rounds (a sum bounds the two chains' max).
// THE CONTROL (reads above zero): the step's charged calls summed exceed T (the budget spread the work over frames: the
// law is not vacuous) and at least two frames gathered.
// RED ONCE (spikes/relight-b/red-once/gi.card_relight_budget.txt): the charge put back on texels (size^2 against T):
// the plan then takes the whole stale set in one frame and (2) and (3) read it over T.
// A fixture (the engine alone, one small offscreen view). Counted in frames.
#include "jahshaka/engine/Engine.h"
#include "jahshaka/engine/GiCards.h"
#include "jahshaka/engine/GiParams.h"
#include "jahshaka/engine/GiStatus.h"
#include "jahshaka/engine/GpuSubstrate.h"
#include "jahshaka/engine/Materials.h"
#include "jahshaka/engine/Mesh.h"
#include "jahshaka/engine/Published.h"
#include "../support/enginetesthelpers.h"

#include <algorithm>
#include <cstdio>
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
}   // namespace

int main()
{
    std::string err;
    auto engine = Engine::create(enginetest::testEngineConfig("test-gi-card-relight-budget-ogre.log"), err);
    if (!engine) { std::printf("FAIL: engine: %s\n", err.c_str()); return 1; }
    Engine *e = engine.get();
    int frames = 1;
    const auto run = [&](int n) { enginetest::frames(e, n); frames += n; };
    View *view = e->createOffscreenView("card_relight_budget", 256, 256, Colour(0, 0, 0), OffscreenContract::StillPicture);
    Scene *scene = e->createScene("card_relight_budget");
    if (!view || !scene) { std::printf("FAIL: view/scene\n"); return 1; }
    view->setScene(scene);
    {
        PostFxDesc fx;
        fx.allowOffscreen = true;
        fx.ssr = 0;   // the cards' gather is the subject: no ray reflection beside it
        view->setPostFx(fx);
    }
    // THE ROUTE (CODING_RULES section 6, source.testing_rules R16): the gather (ssr 0), the field (ddgi on), the cards and
    // the store, GI paused (updateBudget 0); asserted on the first frame
    enginetest::declareRoutes(view, scene, enginetest::Routes().gather().field().cards().store().paused(),
                              "gi.card_relight_budget's view");
    PbrParams matte;
    matte.albedo = Colour(0.5f, 0.5f, 0.5f);   // THE ALBEDO 0.5: the rounds halve (the derivation above)
    matte.roughness = 0.9f;
    matte.specularColour = Colour(0.0f, 0.0f, 0.0f);
    const MaterialId mat = scene->createPbrMaterial(matte);
    box(scene, Vec3(0.0f, -0.2f, 0.0f), Vec3(4.8f, 0.4f, 4.8f), mat);
    box(scene, Vec3(0.0f, 3.2f, 0.0f), Vec3(4.8f, 0.4f, 4.8f), mat);
    box(scene, Vec3(-2.2f, 1.5f, 0.0f), Vec3(0.4f, 3.0f, 4.0f), mat);
    box(scene, Vec3(2.2f, 1.5f, 0.0f), Vec3(0.4f, 3.0f, 4.0f), mat);
    box(scene, Vec3(0.0f, 1.5f, -2.2f), Vec3(4.8f, 3.0f, 0.4f), mat);
    box(scene, Vec3(0.0f, 1.5f, 2.2f), Vec3(4.8f, 3.0f, 0.4f), mat);
    box(scene, Vec3(0.9f, 0.4f, -0.9f), Vec3(0.8f, 0.8f, 0.8f), mat);
    box(scene, Vec3(-1.0f, 0.5f, -1.0f), Vec3(0.6f, 1.0f, 0.6f), mat);
    box(scene, Vec3(1.0f, 0.3f, 1.0f), Vec3(0.9f, 0.6f, 0.5f), mat);
    box(scene, Vec3(-0.9f, 0.35f, 1.1f), Vec3(0.5f, 0.7f, 0.9f), mat);
    const NodeId lamp = scene->createNode();
    LightDesc lampDesc;
    lampDesc.type = LightType::Point;
    lampDesc.colour = Colour(1.0f, 1.0f, 1.0f);
    lampDesc.intensity = 1.0f;
    lampDesc.range = 6.0f;
    scene->setNodeTransform(lamp, Vec3(0.0f, 2.0f, 0.0f), Quat(), Vec3(1, 1, 1));
    scene->setLight(lamp, lampDesc);

    // THE REST (gi.card_trace_calls's): the chain owes nothing, and the cache admitted, captured and relit nothing, for 30
    // frames in a row - past the gather counts' read-back lag
    const auto settle = [&] {
        unsigned long long relights = ~0ull, admitted = ~0ull;
        int quiet = 0, f = 0;
        for (; f < 900 && quiet < 30; ++f) {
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
    gi.quality = GiQuality::Medium;
    gi.ddgi = GiToggle::On;
    gi.cards = true;
    gi.bounces = false;   // the store relights the lamp once, no feedback rounds (the derivation's first term)
    gi.updateBudget = 0;
    if (!scene->setGlobalIllumination(gi)) { std::printf("FAIL: the GI builds\n"); return 1; }
    e->waitForAsyncShaders();
    enginetest::testCameraLookAt(view, Vec3(-1.2f, 1.6f, 1.4f), Vec3(1.0f, 0.8f, -1.6f));
    const int rest = settle();
    const GiQualityFacts facts = giQualityFacts(GiQuality::Medium);
    const GiStatus g0 = scene->published().gi;
    const unsigned long long T = g0.cards.indirectBudgetTraces;
    std::printf("   at rest after %d frames: T %llu calls a frame (the tier's %u), W %llu calls (%.2f T), %llu dispatches "
                "so far\n", rest, T, facts.cardIndirectTraces, g0.cards.indirectResidentTraces,
                T ? double(g0.cards.indirectResidentTraces) / double(T) : 0.0, g0.cards.gather.dispatches);
    check(rest >= 0 && g0.cards.built && g0.cards.gather.dispatches > 0ull, "the room rests and its cards' gather ran");
    check(T > 0ull && T == facts.cardIndirectTraces, "(1) the plan's budget is the tier's count in trace calls");
    // (0) THE PRODUCT's PACE: every arm at its default (the test door gi.cardsUnpaced, which a value row's setup and the
    // truth door take, at 0) and the cache says it planned paced (CardCacheStatus::paced) - a run unpaced quotes no
    // budget verdict (the relight budget's design, addendum 2)
    {
        int off = 0;
        for (const ArmInfo &a : e->arms())
            if (a.value != a.defaultValue) {
                std::printf("   an arm off its default: %s = %g (default %g)\n", a.name.c_str(), a.value, a.defaultValue);
                ++off;
            }
        check(off == 0 && g0.cards.paced, "(0) the run is the product's pace: every arm at its default, the plan paced");
    }

    // THE STEP
    lampDesc.intensity = 4.0f;
    scene->setLight(lamp, lampDesc);
    const unsigned long long W = g0.cards.indirectResidentTraces;
    const unsigned L = gpuSubstrateStatus(*scene).framesInFlight + 1u;
    unsigned long long dispatches = g0.cards.gather.dispatches, traces = g0.cards.gather.traces;
    unsigned long long indirect = g0.cards.indirectRelights, charged = 0ull, chargedMax = 0ull, readMax = 0ull,
                       cardMax = 0ull;
    int planOver = 0, readOver = 0, singles = 0, folds = 0, gatherFrames = 0, last = -1, quiet = 0, f = 0;
    float D = 0.0f;
    unsigned rounds = 0u;
    for (; f < 1500 && (last < 0 || quiet < 30); ++f) {
        run(1);
        const GiStatus g = scene->published().gi;
        const CardCacheStatus &c = g.cards;
        // (2) the plan's charge this frame
        if (c.indirectLastFrame) {
            ++gatherFrames;
            charged += c.indirectTracesLastFrame;
            chargedMax = std::max(chargedMax, c.indirectTracesLastFrame);
            cardMax = std::max(cardMax, c.indirectCardTracesLastFrame);
            if (c.indirectTracesLastFrame > T && c.indirectLastFrame > 1u) ++planOver;
        }
        // (3) the kernel's own count, a dispatch read back alone
        const unsigned long long dd = c.gather.dispatches - dispatches, dt = c.gather.traces - traces;
        if (dd == 1ull) {
            ++singles;
            readMax = std::max(readMax, dt);
            if (dt > T) ++readOver;
        } else if (dd > 1ull) {
            ++folds;
            if (dt > dd * T) ++readOver;
        }
        dispatches = c.gather.dispatches;
        traces = c.gather.traces;
        D = std::max(D, c.moveCodesLast);
        if (c.indirectLastFrame) rounds = std::max(rounds, c.workRound);
        if (c.indirectRelights != indirect) { last = f; quiet = 0; } else if (last >= 0) ++quiet;
        indirect = c.indirectRelights;
    }
    const unsigned long long K =
        2ull * facts.lightWorkFrames + L + 1ull + (rounds + 1ull) * (T ? (W + T - 1ull) / T + L + 1ull : 0ull);
    std::printf("   (2) the plan: %d frames gathered, %llu calls charged (%.2f T), the most a frame %llu, the largest card "
                "%llu; %d frames over T with more than one card\n", gatherFrames, charged, T ? double(charged) / double(T) : 0.0,
                chargedMax, cardMax, planOver);
    std::printf("   (3) the readback: %d dispatches read alone (the most %llu calls = %.3f T), %d frames folded more than one, "
                "%d over\n", singles, readMax, T ? double(readMax) / double(T) : 0.0, folds, readOver);
    std::printf("   (4) the bounce's last indirect relight %d frames after the step; K = 2 x %u + %u + 1 + (%u + 1) x "
                "(ceil(%llu / %llu) + %u + 1) = %llu (R the deepest round counted; the readers' largest move D %.1f "
                "display codes)\n", last, facts.lightWorkFrames, L, rounds, W, T, L, K, double(D));
    check(planOver == 0, "(2) THE PLAN STOPS AT T: no frame charged more than T but for a lone card");
    check(cardMax < T, "(2) no single card's charge reaches T in this scene (the grain is a card until the bands)");
    check(singles > 0 && readOver == 0, "(3) THE KERNEL's OWN COUNT: no dispatch started more than T calls");
    check(last >= 0 && rounds > 0u && (unsigned long long)last <= K,
          "(4) THE BOUNCE FOLLOWS the step within the derived K frames (the budget's pace a round)");
    check(charged > T && gatherFrames >= 2, "THE CONTROL: the step's work exceeded one frame's T and spread over frames");
    std::printf("\n%s (%d failures, %d frames)\n", g_fail ? "FAIL" : "PASS", g_fail, frames);
    return g_fail ? 1 : 0;
}
