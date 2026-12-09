// engine.build_sets_live (SHADER-SYSTEM-1 stage 7.4a) - THE SETS' COUNTS AS THE ENGINE PUBLISHES THEM, LIVE: an
// asynchronous scene (an offscreen Live view compiling in the background, no shader cache: its permutations are new to
// the process), the service held kServiceSlowMs a job (the test door shaders.serviceSlow) so its work stays in flight
// for frames; THREE NEW MATERIALS (an opaque, a cutout and a blended cube) added at once; then the ray tier's every
// ahead build launched (Engine::prepareRayPipelines, the script's engine.shaders.prepareRays), every build held unjoined
// until all its pipelines are created (the test door rays.buildHold: created, awaiting their join), then released.
// Every frame reads engine.published().shaders.sets. THE LAWS:
//  (1) NOTHING FALLS: no batch's landed or total falls, frame to frame (a batch is followed across the opening of the
//      next: it moves to batches[1]); the Materials batch's total is FIXED at its intake's close and it ends landed ==
//      total;
//  (2) THE NEVER-ZERO LAW: on every frame where a batch's inFlight > 0 the remaining a reader computes,
//      max(total - landed, inFlight, 1 while inFlight), is >= 1;
//  (3) THE RAY TABLE: the Ray tracing batch, joined: landed == total == the kAheadPipelines sum (kRayPipelines: the
//      reflection's six, the cards' gather and movers, the voxel sides, the glass escape's two, the gather's ten),
//      nothing in flight, rayTableMisfits 0.
//  CONTROLS (the zero-pass rule): the Materials batch's total >= 3 (the three materials were asked); the never-zero
//      case was MET - at least one frame with a batch whole (landed == total) while its set still had work in flight
//      (RED ONCE with the remaining computed as total - landed: it reads 0 on those frames).
#include "jahshaka/engine/Engine.h"
#include "jahshaka/engine/Published.h"
#include "jahshaka/engine/Shaders.h"
#include "../support/enginetesthelpers.h"

#include <algorithm>
#include <cstdio>
#include <string>

using namespace jahshaka::engine;
using Batch = AsyncShaderStats::BuildSet::Batch;

static int failures = 0;
#define CHECK(cond, ...) do { if (cond) { std::printf("ok:   "); std::printf(__VA_ARGS__); std::printf("\n"); } \
    else { std::printf("FAIL: "); std::printf(__VA_ARGS__); std::printf("\n"); ++failures; } std::fflush(stdout); } while (0)

/// The door's hold on each background compile (ms): an injected slowness whose only job is to keep the Materials
/// batch's jobs in flight for frames (law (1)'s fixed total is read across them).
static constexpr double kServiceSlowMs = 20.0;
/// The ray builds held unjoined until every pipeline is created (the test door rays.buildHold, in frames): their
/// pipelines land while the builds are still in flight - the never-zero case the CONTROL requires - then released.
/// THE ARM's MAXIMUM (kArms' rays.buildHold row, OgreFrameMonitor.cpp: [0, 100000]): a value outside it is REFUSED
/// (ArmRegistry::set answers false and the arm stays 0) - 1e9 was, so no build was ever held and the held reading
/// raced the frame's harvest against the last create (URGENT #255: red or green by the prime's timing).
static constexpr double kHoldForever = 100000.0;
/// The hang guard of the creates' wait, under the hold (a build held past it would be joined and the held reading
/// lost) - never the law's bar. A primed row's creates take milliseconds; a cold driver compile of the reflection is
/// 64-73 s of wall time on this box (the reflect and reflect-compact creates of the cold-on primes,
/// spikes/reds-c3/repro-engine.build_sets_live/), past these frames: the cold prime's first run reads (2) held red and pays
/// the compile at the end's join (below); its second run, on that cache, is the prime's verdict (tests/support/warm_cold_rows.sh).
static constexpr int kCreateCap = 90000;
/// The kAheadPipelines sum (irisgl engine/src/OgreRayQuery.cpp): 7 + 1 + 1 + 1 + 2 + 10 (the reflection's 7: the shown
/// pixel's walk, REDS-C8).
static constexpr unsigned kRayPipelines = 22u;
/// The hang guard of each wait (never a bar).
static constexpr int kFrameCap = 1200;
enum { kMaterials = 0, kRays = 2 };

/// The remaining a reader shows (the domain's rule; 7.4b-1 writes the one function the hosts call).
static unsigned remaining(const Batch &b)
{
    const unsigned open = b.total > b.landed ? b.total - b.landed : 0u;
    return std::max({ open, b.inFlight, b.inFlight > 0u ? 1u : 0u });
}
static bool done(const Batch &b) { return b.total > 0u && !b.intakeOpen && remaining(b) == 0u; }

struct Watch {
    Batch prev[5];
    int fell = 0, zeroWithWork = 0, caseMet = 0, frames = 0;
    unsigned materialsClosedTotal = 0;   // the Materials batch's total at its intake's close
    bool materialsClosed = false;
    std::string building;
    void sample(Engine *e)
    {
        ++frames;
        const AsyncShaderStats s = e->published().shaders;
        for (unsigned i = 0; i < 5u; ++i) {
            const Batch &n = s.sets[i].batches[0], &o = s.sets[i].batches[1];
            // the newest batch is the one before unless a NEW one opened (a closed batch never reopens): then it is
            // batches[1]
            const bool opened = n.intakeOpen && !prev[i].intakeOpen && prev[i].total > 0u;
            const Batch &same = opened ? o : n;
            if (same.landed < prev[i].landed || same.total < prev[i].total) {
                if (!fell) std::printf("    set %u fell: %u of %u -> %u of %u\n", i, prev[i].landed, prev[i].total,
                                       same.landed, same.total);
                ++fell;
            }
            for (const Batch &b : s.sets[i].batches) {
                if (b.inFlight > 0u && remaining(b) == 0u) ++zeroWithWork;
                if (b.total > 0u && b.landed == b.total && b.inFlight > 0u) ++caseMet;
            }
            prev[i] = n;
        }
        if (!s.sets[2].building.empty()) building = s.sets[2].building;
    }
};

int main()
{
    std::printf("== engine.build_sets_live: the sets' counts as published, live\n");
    EngineConfig cfg = enginetest::testEngineConfig("test-engine-build-sets-live-ogre.log",
                                                    enginetest::EngineOverrides().shaderCacheOff());
    std::string err;
    auto engine = Engine::create(cfg, err);
    CHECK(engine != nullptr, "engine created (%s)", err.c_str());
    if (!engine) return 1;
    Engine *e = engine.get();
    View *view = e->createOffscreenView("sets", 64, 64, Colour(0, 0, 0), OffscreenContract::Live);
    Scene *scene = e->createScene("sets");
    if (!view || !scene) { std::printf("FAIL: view/scene (%s)\n", e->lastError().c_str()); return 1; }
    view->setAsyncShaders(true);
    view->setScene(scene);
    view->setCamera(enginetest::testCameraDescLookAt(Vec3(0.0f, 1.0f, 4.0f), Vec3(0.0f, 0.5f, 0.0f)));
    CHECK(enginetest::addDirectionalLight(scene, Vec3(0.0f, -1.0f, -0.6f), 2.0f) != 0, "a sun");
    Watch w;
    int f = 0;
    // THE SCENE SETTLES FIRST: the open's own permutations land (its batches done), so the three materials' batch
    // is their own
    for (f = 0; f < kFrameCap && !(f > 4 && e->published().shaders.pending == 0u); ++f) {
        enginetest::frames(e, 1);
        w.sample(e);
    }
    e->setArm("shaders.serviceSlow", kServiceSlowMs);
    const PbrAlphaMode modes[3] = { PbrAlphaMode::Opaque, PbrAlphaMode::Cutout, PbrAlphaMode::Blend };
    bool added = true;
    for (unsigned i = 0; i < 3u; ++i) {
        const NodeId node = scene->createNode();
        const MeshId mesh = scene->createMesh(enginetest::unitCubeMesh());
        PbrParams p;
        p.albedo = Colour(0.2f + 0.3f * float(i), 0.5f, 0.7f);
        p.alphaMode = modes[i];
        p.alpha = 0.5f;
        const MaterialId mat = scene->createPbrMaterial(p);
        added = added && node && mesh && mat && scene->attachMesh(node, mesh, mat);
        enginetest::poseRegistry()[scene][node] = enginetest::NodePose{};
        enginetest::setNodePosition(scene, node, Vec3(-1.5f + 1.5f * float(i), 0.5f, 0.0f));
    }
    CHECK(added, "three cubes, three new materials (opaque, cutout, blended) (%s)", e->lastError().c_str());
    Batch materials;
    for (f = 0; f < kFrameCap; ++f) {
        enginetest::frames(e, 1);
        w.sample(e);
        const Batch &m = e->published().shaders.sets[kMaterials].batches[0];
        if (!w.materialsClosed && m.total > 0u && !m.intakeOpen) {
            w.materialsClosed = true;
            w.materialsClosedTotal = m.total;
        }
        materials = m;
        if (done(m)) break;
    }
    e->setArm("shaders.serviceSlow", 0.0);
    const Batch raysBefore = e->published().shaders.sets[kRays].batches[0];
    CHECK(e->setArm("rays.buildHold", kHoldForever), "the hold's arm taken (rays.buildHold %.0f frames)", kHoldForever);
    e->prepareRayPipelines();
    // every pipeline CREATED while every build is held unjoined (the driver's creates are wall-clock work: the wait is
    // on the published state, bounded)
    Batch rays, held;
    for (f = 0; f < kCreateCap; ++f) {
        enginetest::frames(e, 1);
        w.sample(e);
        held = e->published().shaders.sets[kRays].batches[0];
        if (held.total > 0u && held.landed == held.total) break;
    }
    CHECK(e->setArm("rays.buildHold", 0.0), "the hold released");   // the next frames join them
    for (f = 0; f < kFrameCap; ++f) {
        enginetest::frames(e, 1);
        w.sample(e);
        rays = e->published().shaders.sets[kRays].batches[0];
        if (done(rays)) break;
    }
    // EVERY BUILD THIS ROW LAUNCHED IS JOINED BEFORE ITS END (URGENT #255's cause): the process's end is the join-free
    // exit (OgreEngine::shutdownRayQuery -> RayQueryTier::abandonAhead: a create in flight is detached and stores
    // nothing), so a row that ended with the reflection's cold create in flight left its exe's driver cache cold - its
    // own cold-on prime included (its cold run red; warm_cold_rows.sh's verdict is its second run, on that cache) - and every later run met
    // the same 64-73-s create past kCreateCap: red for good. Joined here (Engine::waitForAsyncShaders joins the ray
    // builds), the prime stores the reflection; a primed run has nothing left to join. Law (3) is read before it.
    const bool joinedInFlight = !done(rays);
    if (joinedInFlight) {
        e->waitForAsyncShaders();
        std::printf("    the builds still in flight at the laws' reading joined before the end (%u pipelines; a cold "
                    "driver cache's prime)\n", rays.inFlight);
    }
    const AsyncShaderStats s = e->published().shaders;
    std::printf("    %d frames sampled; Materials %u of %u (closed at %u); Ray tracing before the launch %u of %u, "
                "after %u of %u (%u in flight), the longest create seen: '%s'; misfits %llu\n", w.frames,
                materials.landed, materials.total, w.materialsClosedTotal, raysBefore.landed, raysBefore.total,
                rays.landed, rays.total, rays.inFlight, w.building.c_str(), s.rayTableMisfits);
    CHECK(materials.total >= 3u, "CONTROL: the Materials batch took the three materials in (total %u >= 3)",
          materials.total);
    CHECK(w.fell == 0, "(1) no batch's landed or total fell (%d falls over %d frames)", w.fell, w.frames);
    CHECK(w.materialsClosed && w.materialsClosedTotal == materials.total && done(materials),
          "(1) the Materials batch's total fixed at its close (%u, at the end %u) and it ends done, %u of %u",
          w.materialsClosedTotal, materials.total, materials.landed, materials.total);
    CHECK(w.caseMet > 0, "CONTROL: the never-zero case met on %d batch-frame(s) (a batch whole, its set's work in "
                         "flight)", w.caseMet);
    CHECK(w.zeroWithWork == 0, "(2) the never-zero law: %d batch-frame(s) with work in flight read a remaining of 0",
          w.zeroWithWork);
    CHECK(raysBefore.total == 0u, "(3) the precondition: no ray build launched before the prepare (%u)",
          raysBefore.total);
    CHECK(held.landed == held.total && held.inFlight > 0u && remaining(held) >= 1u,
          "(2) held: every pipeline created (%u of %u), %u of them still in flight - the remaining reads %u, never 0",
          held.landed, held.total, held.inFlight, remaining(held));
    CHECK(done(rays) && rays.landed == kRayPipelines && rays.total == kRayPipelines && s.rayTableMisfits == 0ull,
          "(3) the Ray tracing batch joined: %u of %u (the kAheadPipelines sum %u), %u in flight, misfits %llu",
          rays.landed, rays.total, kRayPipelines, rays.inFlight, s.rayTableMisfits);
    enginetest::poseRegistry().erase(scene);
    if (failures) std::printf("engine.build_sets_live: FAILED (%d)\n", failures);
    else std::printf("engine.build_sets_live: PASSED\n");
    return failures ? 1 : 0;
}
