// test_scale — THE SCALE SUITES (lane D1-SCALE-FIXTURES; SPECS/briefs/D1-SCALE-FIXTURES.md
// §4.4). ONE BINARY, ONE MODE PER WALL of SPECS/audits/V2_ATOM_PHOTON_STRATEGY_2026-09-25.md
// §3; each ctest row `scale.<wall>` runs one mode. A mode PRINTS its numbers and FAILS when
// the measurement itself could not be taken (no world, no records) or a bar its head states is missed.
//
// The wall's ANCHOR (re-verified at d-build 129c9e82c / irisgl b496aba) sits at the top of
// each mode. GPU milliseconds come from the frame monitor's own timestamp pairs; they are
// absolute and therefore depend on the device's clock state — the ctest rows run under the
// GPU-timing lock, and a number quoted in a report states whether the clocks were locked.
#include "scale_world.h"
#include "app/qtstdgui.h"
#include "jahshaka/engine/EngineInspect.h"   // the engine\'s record of what the fixture pushed (U3 stage 2)

#include "bridge/sceneworkerthreads.h"
#include "jahshaka/engine/GpuSubstrate.h"

#include "irisgl/document/assets/mesh.h"
#include "irisgl/document/materials/pbrmaterial.h"
#include "irisgl/document/scenegraph/cameranode.h"
#include "irisgl/document/scenegraph/lightnode.h"
#include "irisgl/document/scenegraph/meshnode.h"
#include "irisgl/document/scenegraph/scene.h"

#include <QColor>
#include <QElapsedTimer>
#include <QGuiApplication>

#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <string>
#include <vector>
#include "jahshaka/engine/Atom.h"
#include "jahshaka/engine/Culling.h"
#include "jahshaka/engine/GiCards.h"
#include "jahshaka/engine/GiStatus.h"
#include "jahshaka/engine/GiVoxels.h"
#include "jahshaka/engine/Ids.h"
#include "jahshaka/engine/Math.h"
#include "jahshaka/engine/Mesh.h"
#include "jahshaka/engine/Monitor.h"
#include "jahshaka/engine/Pictures.h"
#include "jahshaka/engine/PostFx.h"
#include "jahshaka/engine/Published.h"
#include "jahshaka/engine/RayQuery.h"
#include "jahshaka/engine/Stats.h"

using namespace scale;

static int failures = 0;
#define REQUIRE(cond, ...)                                                        \
    do {                                                                          \
        if (cond) { std::printf("ok:   "); std::printf(__VA_ARGS__); std::printf("\n"); } \
        else { std::printf("FAIL: "); std::printf(__VA_ARGS__); std::printf("\n"); ++failures; } \
        std::fflush(stdout);                                                      \
    } while (0)

// ---------------------------------------------------------------------------
// record helpers
// ---------------------------------------------------------------------------

static float stageMs(const MonitorRecord &r, const char *name)
{
    float ms = 0.0f;
    for (const FrameStage &s : r.stages)
        if (s.name == name) ms += s.ms;
    return ms;
}

static const FramePass *passNamed(const MonitorRecord &r, const char *name)
{
    for (const FramePass &p : r.passes)
        if (p.pass == name) return &p;
    return nullptr;
}

/// Run `body`, then `tail` more frames, and return exactly the records of frames
/// rendered from the call on (records arrive late: attributed by frame number).
/// A path longer than the monitor's ring (kRingCapacity, 4,096 frames)
/// drains into collect()'s buffer as it goes (midDrain), or its first frames are lost.
static std::vector<MonitorRecord> *g_midDrain = nullptr;
static void midDrain(Env &env)
{
    if (!g_midDrain) return;
    for (MonitorRecord &r : drain(env)) g_midDrain->push_back(std::move(r));
}
static std::vector<MonitorRecord> collect(Env &env, const std::function<void()> &body, int tail = 8)
{
    frame(env, 4);
    unsigned long long before = 0;
    for (const MonitorRecord &r : drain(env)) before = std::max(before, r.frame);
    std::vector<MonitorRecord> mid;
    g_midDrain = &mid;
    body();
    frame(env, tail);
    midDrain(env);
    g_midDrain = nullptr;
    std::vector<MonitorRecord> out;
    for (MonitorRecord &r : mid)
        if (r.frame > before) out.push_back(std::move(r));
    std::sort(out.begin(), out.end(), [](const MonitorRecord &a, const MonitorRecord &b) { return a.frame < b.frame; });
    return out;
}

struct Stats {
    size_t n = 0;
    double median = -1, p95 = -1, max = -1, mean = -1;
};
static Stats stats(std::vector<double> v)
{
    Stats s;
    s.n = v.size();
    if (v.empty()) return s;
    std::sort(v.begin(), v.end());
    s.median = v[v.size() / 2];
    s.p95 = v[std::min(v.size() - 1, size_t(double(v.size()) * 0.95))];
    s.max = v.back();
    double sum = 0;
    for (double x : v) sum += x;
    s.mean = sum / double(v.size());
    return s;
}

// ---------------------------------------------------------------------------
// THE STILL CAMERA PATH (brief §4.1), on the fixed clock
// ---------------------------------------------------------------------------

static void pathStill(Env &env, int frames)
{
    setCamera(env, worldEye() + iris::Vec3(0, 0, 0), worldEye() + iris::Vec3(0, 0, -10));
    frame(env, frames);
}

/// `settleCap`: the frames the world may wait for GI to rest (buildWorld's loop). 0 for a row whose law reads no GI or ray
/// state: the dense world rests at ~430 frames (scale.gi_rest; it never did before GT1-LAMPS), a wait such a law never needs.
static bool bootWorld(Env &env, World &w, const char *log, WorldSpec spec = WorldSpec(), int settleCap = 600)
{
    if (!boot(env, log)) return false;
    if (!buildWorld(env, spec, w, settleCap)) return false;
    armMonitor(env);
    return true;
}

// ===========================================================================
// THE LARGE ASSET for W3 / W4: THE 10 M SHELL from the shared scale cache (requireShell —
// a missing shell is the row's FAIL, never a smaller asset measured in its place; the
// box-prep tool scripts/scale-shells.sh bakes it once per bake format for the whole box).
// ===========================================================================
static constexpr size_t kLargeAsset = 10000000;

/// Attach every piece of a model under one group node at `pos`, scaled by `k`.
static std::vector<iris::MeshNodePtr> placeModel(Env &env, const QList<iris::MeshPtr> &pieces, iris::Vec3 pos, float k)
{
    std::vector<iris::MeshNodePtr> out;
    auto mat = iris::PbrMaterial::create();
    mat->setValue("baseColor", qtstd::colourValue(QColor(180, 170, 160)));
    mat->setValue("roughness", 0.6f);
    mat->setValue("metallic", 0.0f);
    for (const iris::MeshPtr &m : pieces) {
        auto n = iris::MeshNode::create();
        n->setMesh(m);
        n->setLocalPos(pos);
        n->setLocalScale(iris::Vec3(k, k, k));
        n->setMaterial(mat);
        env.doc->getRootNode()->addChild(n);
        out.push_back(n);
    }
    return out;
}

/// An empty High-tier document with GI OFF (the geometry walls are the id pass's, and
/// voxelising a 10 M model is W1's cost, not these) and one sun.
static void geometryDoc(Env &env)
{
    env.doc = iris::Scene::create();
    env.mirror->setSource(env.doc);
    env.doc->skyType = iris::SkyType::SINGLE_COLOR;
    env.doc->skyColor = iris::SrgbColor(60, 60, 70);
    worldmodes::setMode(env.doc, worldmodes::Mode::High);
    worldmodes::setPhoton(env.doc, false, worldmodes::PhotonTier::High);
    auto sun = iris::LightNode::create();
    sun->setLightType(iris::LightType::Directional);
    sun->setLocalRot(iris::Quat::fromEulerAngles(-50.0f, 30.0f, 0.0f));
    env.doc->getRootNode()->addChild(sun);
    sun->setPropertyValue("intensity", 2.0f);
}

/// The id pass's drawn triangles and GPU ms, and the decode's GPU ms, over `frames`
/// still frames (medians; the id pass row's triangles are the GPU's own count).
/// THE DECODE'S MS is the OPAQUE SIDE: the screen decode pass in front of the opaque
/// pass (ATOM-DECODE-CLASS-1, "Jahshaka atom decode": the classifier when no prepass
/// ran, and the bucket draws) PLUS the opaque pass — the one number that reads the
/// same before the classification (the bucket draws were the opaque pass's first)
/// and after it. `decodePassMs` is the decode pass alone.
struct IdRead {
    double tris = -1, idMs = -1, decodeMs = -1, decodePassMs = -1;
    /// The occlusion's LATE list ("Jahshaka atom id late": what the first cull rejected
    /// against the previous frame's pyramid and this frame's found visible) — the id
    /// pass's second row; `tris + lateTris` is the two-pass total. 0 with occlusion off.
    double lateTris = 0;
    /// The id pass's four cull jobs, each its monitor row per frame (summed over the
    /// frame's early and late culls): test, compact, cut, emit. -1 = unsampled.
    double cullMs[4] = { -1, -1, -1, -1 };
    unsigned survivors = 0;
};
/// The opaque side of one frame (see IdRead): negative when the opaque pass carries
/// no GPU sample.
static double opaqueSideMs(const MonitorRecord &r, double *decodePassMs = nullptr)
{
    const FramePass *o = passNamed(r, "Jahshaka opaque");
    if (!o || o->gpuMs < 0) return -1;
    const FramePass *d = passNamed(r, "Jahshaka atom decode");
    if (decodePassMs) *decodePassMs = d && d->gpuMs >= 0 ? d->gpuMs : -1;
    return o->gpuMs + (d && d->gpuMs >= 0 ? d->gpuMs : 0.0);
}
/// A GPU reading for a report line: its ms, or "unsampled" (never a -1 as a number).
static std::string msText(double ms)
{
    if (ms < 0) return "unsampled";
    char b[32];
    std::snprintf(b, sizeof(b), "%.3f ms", ms);
    return b;
}

static IdRead readIdPass(Env &env, int frames)
{
    // FRAME-COUNTED RE-READS, never a CPU pause. A record now waits for its GPU
    // samples however heavy its frame (MONITOR-RETIRE-1 — before it, 0-4 of 38 records
    // inside the 10 M shell's bounds carried an id time); the loop stays as the bound on
    // a reading that never lands (a lost device): batches of `frames` are read until
    // each pass holds kWant samples or kMaxFrames have been drawn, and a reading that
    // never landed is UNSAMPLED (negative) and printed as such.
    static const size_t kWant = 8;
    static const int kMaxFrames = 600;
    IdRead out;
    std::vector<double> tris, late, id, dec, decPass, cull[4];
    static const char *kCullRows[4] = { "id.cull.test", "id.cull.compact", "id.cull.cut", "id.cull.emit" };
    int drawn = 0;
    unsigned dropped = 0;
    size_t records = 0;
    while (drawn < kMaxFrames) {
        const auto recs = collect(env, [&] { frame(env, frames); }, 8);
        drawn += frames + 12;
        records += recs.size();
        for (const MonitorRecord &r : recs) {
            dropped += r.gpuMarksDropped;
            if (const FramePass *p = passNamed(r, "Jahshaka atom id")) {
                tris.push_back(double(p->triangles));
                if (p->gpuMs >= 0) id.push_back(p->gpuMs);
            }
            if (const FramePass *p = passNamed(r, "Jahshaka atom id late")) late.push_back(double(p->triangles));
            double dp = -1;
            const double ms = opaqueSideMs(r, &dp);
            if (ms >= 0) dec.push_back(ms);
            if (dp >= 0) decPass.push_back(dp);
            for (int k = 0; k < 4; ++k) {
                double sum = -1;
                for (const CacheWork &w : r.cacheWork)
                    if (w.detail == kCullRows[k] && w.gpuMs >= 0) sum = (sum < 0 ? 0 : sum) + w.gpuMs;
                if (sum >= 0) cull[k].push_back(sum);
            }
        }
        if (id.size() >= kWant && dec.size() >= kWant) break;
    }
    out.tris = stats(tris).median;
    out.lateTris = late.empty() ? 0.0 : stats(late).median;
    out.idMs = stats(id).median;
    out.decodeMs = stats(dec).median;
    out.decodePassMs = decPass.empty() ? -1.0 : stats(decPass).median;
    for (int k = 0; k < 4; ++k) out.cullMs[k] = cull[k].empty() ? -1.0 : stats(cull[k]).median;
    if (id.size() < kWant || dec.size() < kWant)
        std::printf("   (GPU samples short after %d frames: %zu records, id %zu, decode %zu, %u GPU marks dropped)\n",
                    drawn, records, id.size(), dec.size(), dropped);
    return out;
}

/// The LEVEL RULE's answer for one piece at the view's eye: the cluster cut the DAG
/// gives at the id pass's own tolerance — Mesh.h clusterCut, the GLSL twin's arithmetic.
/// THE TOLERANCE IS THE ENGINE'S, READ BACK, never a literal (ATOM-3 stage 1): the id pass
/// cuts at Scene::pixelTolerance() x lodBias() (OgreAtomIdPass.cpp, req.pixelTolerance), the
/// World Mode's atomPixelError row the mirror pushed — geometryDoc's High is 2 px, so the
/// kLodBudgetPixels (1 px) reference drew ~1.8x the id pass's cut (0.56x at 1.3 R, 0.58x at 5 R).
/// Mesh.h clusterCut over the model's pieces at the view's eye. `root`: an unbounded
/// tolerance and no frustum — the DAG's ROOT, the coarsest cut the DAG can draw.
/// The cut's view of one instance (uniform scale k at `pos`) through the view's own camera and the scene's tolerance - the
/// cut job's inputs (fillCullView). `root`: the tolerance infinite, no frustum (the root cut).
static ClusterCutView cutView(Env &env, const GpuCullRequest &req, const iris::Vec3 &pos, float k, bool root)
{
    ClusterCutView v;
    v.worldRow[0][0] = k; v.worldRow[0][3] = pos.x();
    v.worldRow[1][1] = k; v.worldRow[1][3] = pos.y();
    v.worldRow[2][2] = k; v.worldRow[2][3] = pos.z();
    v.scale = k;
    std::memcpy(v.eye, req.eye, sizeof(v.eye));
    std::memcpy(v.axis, req.axis, sizeof(v.axis));
    v.outputScale = req.outputScale;
    const auto *applied = jahshaka::engine::inspect::scene(env.scene);
    v.tolerance = root ? 1e30f : applied->pixelTolerance() * applied->lodBias();
    v.projScaleY = req.projScaleY;
    v.viewportHeight = req.viewportHeight;
    // ...and the view's frustum, cluster by cluster, as the cut job tests it
    // (SPEED-VR-MEM, Mesh.h clusterInFrustum).
    v.cullPlanes = !root;
    for (int i = 0; i < 6; ++i)
        for (int c = 0; c < 4; ++c) v.planes[i][c] = req.planes[i * 4 + c];
    return v;
}

static size_t cutTriangles(Env &env, const QList<iris::MeshPtr> &pieces, const iris::Vec3 &pos, float k,
                           bool root = false)
{
    GpuCullRequest req;
    if (!env.engine->fillCullView(env.view, req)) return 0;
    size_t total = 0;
    for (const iris::MeshPtr &m : pieces) {
        MeshData d;
        if (!SceneMirror::toMeshData(m.get(), d) || d.clusters.empty()) continue;
        std::vector<unsigned> drawn;
        total += clusterCut(d.clusterGroups, d.clusters, cutView(env, req, pos, k, root), drawn);
    }
    return total;
}

/// THE EMPTY TOP'S DISTANCE (W4 (b)): the eye's distance from `pos` past which the rule affords EVERY piece's empty top,
/// derived from the rule and the shell's own error (scale.levels' comment carries the derivation). Per piece, the top is
/// the DAG's largest finite error (the bake's errors are monotone up the DAG); a piece with no finite group counts no
/// distance (its cut can never empty, and the row's CPU-cut law then reads it). `topError` returns the largest top error
/// in world metres (error x k). Negative = no view.
static double emptyTopDistance(Env &env, const QList<iris::MeshPtr> &pieces, const iris::Vec3 &pos, float k,
                               double &topError)
{
    topError = 0.0;
    GpuCullRequest req;
    if (!env.engine->fillCullView(env.view, req)) return -1.0;
    const ClusterCutView v = cutView(env, req, pos, k, false);
    if (!(v.tolerance > 0.0f) || !(v.projScaleY > 0.0f) || !(v.viewportHeight > 0.0f)) return -1.0;
    double need = 0.0;
    for (const iris::MeshPtr &m : pieces) {
        MeshData d;
        if (!SceneMirror::toMeshData(m.get(), d) || d.clusters.empty()) continue;
        int top = -1;
        for (size_t g = 0; g < d.clusterGroups.size(); ++g)
            if (d.clusterGroups[g].error < kClusterTerminal && (top < 0 || d.clusterGroups[g].error > d.clusterGroups[size_t(top)].error))
                top = int(g);
        if (top < 0) continue;
        const MeshClusterGroup &G = d.clusterGroups[size_t(top)];
        const double centreFromPos = double(k) * std::sqrt(double(G.centre[0]) * G.centre[0] +
                                                           double(G.centre[1]) * G.centre[1] + double(G.centre[2]) * G.centre[2]);
        const double past = centreFromPos + double(G.radius) * k +
                            double(G.error) * k * double(v.projScaleY) * double(v.viewportHeight) / (2.0 * double(v.tolerance));
        need = std::max(need, past);
        topError = std::max(topError, double(G.error) * k);
    }
    return need;
}

// ===========================================================================
// scale.cut_cost (a LONG measure row again: ATOM-TESTS-BACK-1 stage 5) — D1's decision number (ATOM-CLUSTER-CUT, SPECS/v2/CLUSTER_CUT_DESIGN.md
// D1): THE FLAT CUT'S COST AT 10k INSTANCES. The world fixture, the id pass's own request
// (visible | Atom, one sample x the LOD bias, mode 3) at five poses across it. THE GPU
// NUMBER IS THE ID PASS'S OWN ROW (the monitor's timestamp pair around the pass: the four
// cull jobs AND the draw), which bounds the cut from above — and each cull job is its own
// row inside it (lane TEST-1: "id.cull.cut" ...; the wall-clock "slopes" that stood here
// measured the CPU's recording and submission, not the GPU, and are deleted).
// The design owes the hierarchical traversal (E) IF the flat evaluation reads above 0.5 ms.
// ===========================================================================
static int cutCostMain()
{
    Env env;
    World w;
    // MEASURED WITH THE WORLD's GI NOT AT REST; THIS LAW DOES NOT READ IT (settleCap 0). Its timings are the id pass's cull
    // jobs' OWN GPU timestamp spans (the monitor rows id.cull.*): GI work still converging runs in other passes, outside them;
    // what it can still move is the GPU they share (an async queue's overlap, caches) - UNVERIFIED for this world.
    if (!bootWorld(env, w, "test-scale-cut-cost-ogre.log", WorldSpec(), 0)) return 1;
    frame(env, 10);
    std::vector<double> cutMs, emitMs, testMs, compactMs, idMs, evaluated, clusters, tris, indices;
    unsigned overflow = 0, sampled = 0;
    for (int s = 0; s < 5; ++s) {
        const float x = -120.0f + 60.0f * float(s);
        setCamera(env, iris::Vec3(x, 12.0f, 60.0f), iris::Vec3(x + 20.0f, 0.0f, -60.0f));
        frame(env, 6);
        const IdRead ir = readIdPass(env, 20);
        GpuCullRequest req;
        if (!env.engine->fillCullView(env.view, req)) continue;
        req.flagsRequired = 1u | 512u;   // visible | ATOM (GpuSceneEntry::flags, GpuSceneRecords.h)
        req.pixelTolerance = kLodBudgetPixels * jahshaka::engine::inspect::scene(env.scene)->lodBias();
        req.mode = 3u;
        GpuCullResult r;
        if (!env.engine->gpuCull(env.scene, env.view, req, false, r)) continue;
        ++sampled;
        overflow += r.cutOverflow;
        if (ir.cullMs[0] >= 0) testMs.push_back(ir.cullMs[0]);
        if (ir.cullMs[1] >= 0) compactMs.push_back(ir.cullMs[1]);
        if (ir.cullMs[2] >= 0) cutMs.push_back(ir.cullMs[2]);
        if (ir.cullMs[3] >= 0) emitMs.push_back(ir.cullMs[3]);
        if (ir.idMs >= 0) idMs.push_back(ir.idMs);
        evaluated.push_back(r.cutEvaluated);
        clusters.push_back(r.cutClusters);
        tris.push_back(r.cutTriangles);
        indices.push_back(r.cutIndices);
        std::printf("CUT pose %d: %u of %u instances survive, %u (instance, cluster) pairs evaluated, %u clusters / %u "
                    "tris / %u indices drawn (budget %u, overflow %u) | test %s compact %s CUT %s emit %s GPU "
                    "(the id pass's rows) | the id pass %s GPU\n",
                    s, r.survivors, r.instances, r.cutEvaluated, r.cutClusters, r.cutTriangles, r.cutIndices,
                    r.cutIndexBudget, r.cutOverflow, msText(ir.cullMs[0]).c_str(), msText(ir.cullMs[1]).c_str(),
                    msText(ir.cullMs[2]).c_str(), msText(ir.cullMs[3]).c_str(), msText(ir.idMs).c_str());
    }
    REQUIRE(sampled >= 3, "the cut was measured at %u poses", sampled);
    REQUIRE(overflow == 0, "no pose overflowed the cut's stream (%u)", overflow);
    std::printf("D1 the id pass's other cull jobs, median GPU ms: test %s compact %s\n",
                msText(testMs.empty() ? -1.0 : stats(testMs).median).c_str(),
                msText(compactMs.empty() ? -1.0 : stats(compactMs).median).c_str());
    // THE CUT'S OWN GPU MS (lane TEST-1: the job's monitor row inside the id pass; it was a
    // CPU recording slope, so the trend steps here once — a re-definition, not a regression).
    target("D1", cutMs.empty() ? -1.0 : stats(cutMs).median, "ms",
           "the cut job's GPU ms per frame (its monitor row inside the id pass)");
    target("D1", emitMs.empty() ? -1.0 : stats(emitMs).median, "ms", "the emit job's, likewise");
    target("D1", stats(evaluated).median, "pairs", "(instance, cluster) pairs the rule evaluated");
    target("D1", stats(tris).median, "tris", "triangles the cut draws");
    target("D1", stats(indices).median, "indices", "the compacted stream per frame");
    if (!idMs.empty())
        target("D1", stats(idMs).median, "ms", "THE GPU BOUND: the id pass (the four cull jobs + the draw), the "
               "monitor's row, locked clocks (the flat cut's ms at 10k instances is below it)");
    shutdown(env);
    return failures ? 1 : 0;
}

// ===========================================================================
// scale.levels (a LONG measure row again: ATOM-TESTS-BACK-1 stage 5) — W4: THE COARSEST END IS REACHABLE. Until ATOM-CLUSTER-CUT only the
// finest 8 LEVELS reached the GPU path (GpuScene::kLevelsPerMesh); the id pass now draws
// the cut, whose terminal groups' clusters are drawn when nothing finer is affordable.
// Number: the triangles the id pass draws for the asset at 1 km against the chain's
// coarsest level (the level table keeps 8 levels for the voxeliser and the casters, D6).
// THE LAWS (re-derived by ATOM-TESTS-BACK-1 stage 5, the lead's ruling 2026-11-22; the old "the cut reaches the DAG's root
// within 1.2x" is DELETED: since the empty top (v26: every DAG ends in a top that draws nothing, atom-and-lod.md) the root
// at an infinite tolerance is 0 triangles by construction, so no cut above 0 could meet it):
//   (a) the id pass draws the CPU cut at 1 km (within 1.2x: the id pass's own count against the rule's);
//   (b) THE EMPTY TOP IS REACHED - the coarsest end the DAG has (D8, irisgl/import/atomdag/build.cpp: every triangle
//       mesh's chain closes in an EMPTY TOP, a group that produces nothing, its error max(the largest stored error it
//       closes over, the piece's level-0 box diagonal)). THE DISTANCE, DERIVED FROM THE RULE: a group g is affordable
//       when error_g < t F_g / s (Mesh.h clusterGroupAffordable, allowedWorldError), F_g = 2 d_g / (P11 H)
//       (clusterGroupFootprint), d_g the sphere's least depth x its least cosine (clusterGroupDistance), s = the
//       instance's scale, t = the scene's tolerance x the LOD bias; so the top is afforded once d_top > E = error_top s P11
//       H / (2 t). The camera looks at the instance's position from D, and the sphere lies within R = |c_top - pos| + r_top s
//       of it: every depth is at least D - R and every sine at most R / D, so d_top >= (D - R) sqrt(1 - (R / D)^2). On the
//       axis of a small sphere that is D - R > E; the row's 1.25 covers the cosine: at D = 1.25 (R + E), with x = R / (R +
//       E), (1.25 - x) sqrt(1 - 0.64 x^2) > 1 - x for every x in [0, 1]. So every piece's top is afforded at 1.25 of
//         D_top = max over pieces of ( |c_top - pos| + r_top s + error_top s P11 H / (2 t) )   (emptyTopDistance),
//       the shell's own top errors read from its DAG and P11, H, t from the view's own request (fillCullView). Afforded
//       tops afford everything under them (the bake's errors are monotone and its spheres nested, Types.h's "WHY IT IS
//       ONE CUT"), so every cluster's own group is affordable and none is drawn (clusterDrawn): THE CUT IS EMPTY. The
//       row stands at 1.25 D_top (the strict `<` kept off the float edge; the camera looks at the asset, its far plane
//       moved past it) on the 1 km pose's ray, and asserts: the CPU cut is 0 triangles (the derivation's own
//       check), and THE DEVICE draws 0 triangles of the asset (the id pass's own triangle rows, early + late) while its
//       cut job EVALUATED the instance's clusters (cutEvaluated > 0: the 0 is the cut's, not an instance cull's) and
//       culled none for covering no pixel centre (cutPixelCulled 0: not the pixel cull's either), with no overflow (the
//       coarse reserve would draw the last clusters). A device cut that never takes the empty top draws (or
//       pixel-culls) the last cluster there: red. (The old (b), "no drawn cluster's member group affordable", was true
//       by construction - the cut is built FROM those verdicts - and is deleted: the final read's F1.)
//   (c) MONOTONE: the cut's triangle count never rises as the distance grows, over 100 / 250 / 500 / 1000 m (the rule
//       affords a group when error x s < tolerance x F, and F shrinks as the eye moves away: a group afforded nearer
//       stays afforded farther, so the cut only coarsens).
// ===========================================================================
static int levelsMain()
{
    Env env;
    if (!boot(env, "test-scale-levels-ogre.log")) return 1;
    BakeInfo info;
    const QList<iris::MeshPtr> shell = requireShell(kLargeAsset, &info);
    if (shell.isEmpty()) { REQUIRE(false, "the large asset (the 10 M shell)"); return 1; }
    std::printf("W4 asset %s: %d pieces, %zu level-0 triangles, chain %d levels (longest piece), level 7 = %zu "
                "tris, coarsest = %zu tris\n",
                qPrintable(info.name), info.pieces, info.triangles, info.levels, info.level7Triangles,
                info.coarsestTriangles);
    geometryDoc(env);
    const float radius = 10.0f;
    const iris::Vec3 at(0, radius, 0);
    placeModel(env, shell, at, radius);
    env.doc->getRootNode()->applyStaticDefaults();
    armMonitor(env);
    // The document camera's far plane is 500 m by default (CameraNode) — the
    // editor's own view ends there; 1 km needs it moved for this one pose.
    env.camera->farClip = 5000.0f;
    // (c) MONOTONE over the distances (the CPU cut at each pose, the view's own camera)
    size_t prevCut = 0, rises = 0;
    for (float dist : { 100.0f, 250.0f, 500.0f }) {
        setCamera(env, at + iris::Vec3(0, 0.05f * dist, dist), at);
        frame(env, 2);
        const size_t c = cutTriangles(env, shell, at, radius);
        std::printf("W4 at %.0f m: the CPU cut %zu tris\n", double(dist), c);
        if (prevCut && c > prevCut) ++rises;
        prevCut = c;
    }
    setCamera(env, at + iris::Vec3(0, 50.0f, 1000.0f), at);
    frame(env, 10);
    const IdRead r = readIdPass(env, 30);
    const AtomDrawStatus st = env.scene->atomDrawStatus();
    const size_t cut = cutTriangles(env, shell, at, radius);
    if (prevCut && cut > prevCut) ++rises;
    const double drawn = r.tris + r.lateTris;
    std::printf("W4 at 1 km: the id pass draws %.0f tris (early %.0f + late %.0f; overflow %u) | the CPU cut at the "
                "same pose %zu | the LOD chain's coarsest level %zu (a different structure: the voxeliser's and the "
                "casters')\n",
                drawn, r.tris, r.lateTris, st.cutOverflow, cut, info.coarsestTriangles);
    target("W4", double(info.levels), "levels", "the asset's chain length (longest piece, level 0 included)");
    target("W4", drawn, "tris", "triangles the id pass's CUT draws for the asset at 1 km");
    REQUIRE(cut > 0 && drawn <= 1.2 * double(cut) && drawn * 1.2 >= double(cut),
            "W4: at 1 km the id pass draws %.0f tris, within 1.2x of the CPU cut's %zu", drawn, cut);
    REQUIRE(rises == 0u, "W4 (c): the cut never rises as the distance grows (100 / 250 / 500 / 1000 m: %zu rises)", rises);
    REQUIRE(st.cutOverflow == 0 && st.cutMissing == 0, "W4: the cut fits its stream (%u overflowed, %u missing)",
            st.cutOverflow, st.cutMissing);
    // (b) THE EMPTY TOP IS REACHED: at 1.25 D_top on the 1 km pose's ray (the derivation: this row's comment)
    double topError = 0.0;
    const double dTop = emptyTopDistance(env, shell, at, radius, topError);
    const double dEmpty = 1.25 * dTop;
    const iris::Vec3 ray = iris::Vec3(0.0f, 0.05f, 1.0f).normalized();
    env.camera->farClip = float(2.0 * dEmpty);
    setCamera(env, at + ray * float(dEmpty), at);
    frame(env, 10);
    const IdRead er = readIdPass(env, 30);
    const AtomDrawStatus est = env.scene->atomDrawStatus();
    const size_t emptyCut = cutTriangles(env, shell, at, radius);
    const double emptyDrawn = er.tris + er.lateTris;
    std::printf("W4 the empty top: D_top %.1f m (the largest top error %.4f m, the tolerance x bias %.4f px), the eye at "
                "%.1f m: the CPU cut %zu tris | the id pass draws %.0f tris (early %.0f + late %.0f); its cut evaluated "
                "%u (instance, cluster) pairs, pixel-culled %u clusters, overflow %u, missing %u\n",
                dTop, topError, double(jahshaka::engine::inspect::scene(env.scene)->pixelTolerance() *
                                       jahshaka::engine::inspect::scene(env.scene)->lodBias()),
                dEmpty, emptyCut, emptyDrawn, er.tris, er.lateTris, est.cutEvaluated, est.cutPixelCulled,
                est.cutOverflow, est.cutMissing);
    REQUIRE(dTop > 0.0 && emptyCut == 0u,
            "W4 (b): past D_top (%.1f m, derived from the rule and the shell's top errors) the CPU cut is EMPTY (%zu tris)",
            dTop, emptyCut);
    REQUIRE(emptyDrawn == 0.0 && est.cutEvaluated > 0u && est.cutPixelCulled == 0u && est.cutOverflow == 0u &&
                est.cutMissing == 0u,
            "W4 (b): at %.1f m THE DEVICE draws 0 tris of the asset (%.0f) while its cut evaluated its clusters (%u pairs), "
            "pixel-culled none (%u) and overflowed none (%u, %u missing)",
            dEmpty, emptyDrawn, est.cutEvaluated, est.cutPixelCulled, est.cutOverflow, est.cutMissing);
    // THE 100-LEVEL CASE (brief §4.4): the chain halves until 128 triangles
    // (meshbake.cpp kRatio 0.5, kMinTriangles 128, kMaxLevels 254), so a chain reaches
    // log2(T/128)+1 levels: 17 at 10 M in ONE mesh — and the import splits above 1 M
    // (see BakeInfo::pieces), so a real piece stops at ~13. A 100-level chain would need
    // 128 * 2^99 triangles; no content reaches it, and none is measured.
    std::printf("   (a 100-level chain needs 128 x 2^99 triangles under the halving rule — not a reachable case)\n");
    shutdown(env);
    return failures ? 1 : 0;
}

// ===========================================================================
// scale.residency (a LONG measure row again: ATOM-TESTS-BACK-1 stage 5) — W5: EVERYTHING RESIDENT, UNCOMPRESSED.
// Anchor: irisgl/engine/src/OgreMesh.cpp:858-866 (48 B vertices: float3 pos, float3
// normal, float4 tangent, float2 uv) and :1000-1011 (the shadow chain beside the levels).
// Number: the VRAM each shell takes when attached, measured through the ENGINE'S OWN STATS
// (MemoryStats: the VaoManager's pools, capacity - free) — there is no vmaStats door on this
// boundary — beside the 48 B/vertex formula.
// THE FIRST MESH PAYS THE ENGINE'S ONE-TIME ALLOCATIONS (V2-P0A: the "24.6 -> 87.4 MB at
// 250 k rise" was this): the first asset a process attaches allocates the cut's and the
// casters' buffers every later asset shares, so D1's 250 k row (measured FOURTH, after the
// 10 M) read the formula exactly while every run since (the big shells uncached, the 250 k
// measured FIRST) read the formula + the one-time term (63 MB, ~14 MB of it arrived with
// ATOM-SHADOWS-1's caster buffers). So the row attaches the 250 k shell once COLD (its delta
// less its warm delta is the one-time term), releases it, and then measures every shell WARM.
// THE BARS: each shell's warm VRAM within 1.15x of the formula. The one-time term is printed, measured, no law (its
// empirical bar deleted by ATOM-TESTS-BACK-1 stage 5: below).
// ENGINE-UPGRADE-U5 stage 4 (the light's own depth) changed two premises, both measured
// (spikes/ship-fff575ecb/ATOM-REPORT.md):
//  * THE SCENE'S SUN-MAP PYRAMIDS ride every shell here: a sun map of a scene with Atom casters
//    keeps a farthest-depth pyramid of its rectangle (OgreAtomCasterPass.cpp lightPyramidFor:
//    R32F, the full chain) and a receiver grid (buildReceiverGrid: one uint per 8 x 8-texel tile,
//    the full chain), made by the scene's FIRST Atom caster and swept two frames after its LAST
//    (sweepPyramids, kPyramidIdleFrames) - and each shell is attached to an empty scene and
//    released again, so each pays them. Not a per-mesh cost: the formula carries it as the scene
//    term, from the published atlas base R (ShadowStatus::resolution; the PSSM rectangles are
//    R x R, R/2 x R/2, R/2 x R/2, OgreShadow.cpp planShadowAtlas). At R = 2048: 21.33 + 5.33 +
//    5.33 MiB of pyramid + (87,381 + 2 x 21,845) x 4 B of grid = 32.5 MiB, the +32.5 MB every
//    shell read over the old formula at the ship (fff575ecb).
// THE FIRST MESH's ONE-TIME ALLOCATIONS are printed as MEASURED, NO LAW (its old empirical bar deleted: below).
// ===========================================================================
static int residencyMain()
{
    Env env;
    if (!boot(env, "test-scale-residency-ogre.log")) return 1;
    geometryDoc(env);
    armMonitor(env);
    setCamera(env, iris::Vec3(0, 12, 40), iris::Vec3(0, 10, 0));
    frame(env, 20);
    struct Delta { double used = 0, capacity = 0, formula = 0; };
    // Attach `t`'s shell, read the pool's growth and the formula, release it again.
    auto measure = [&](size_t t, const char *how, Delta &d) -> bool {
        BakeInfo info;
        QList<iris::MeshPtr> shell = requireShell(t, &info);
        if (shell.isEmpty()) return false;
        MemoryStats m0;
        env.engine->memoryStats(m0);
        auto nodes = placeModel(env, shell, iris::Vec3(0, 10, 0), 10.0f);
        env.doc->getRootNode()->applyStaticDefaults();
        frame(env, 20);
        MemoryStats m1;
        env.engine->memoryStats(m1);
        const double used0 = double(m0.gpuPoolCapacityBytes - m0.gpuPoolFreeBytes);
        const double used1 = double(m1.gpuPoolCapacityBytes - m1.gpuPoolFreeBytes);
        // THE FORMULA, from what the engine receives (SceneMirror::toMeshData): 48 B a
        // vertex; 4 B an index for level 0 and every chain level; the shadow chain's
        // copy of the levels in a position-only layout (12 B a vertex + the indices
        // again, OgreMesh.cpp:1000-1007); the cluster stream's own index copy.
        size_t verts = 0, levelIdx = 0, clusterIdx = 0;
        for (const iris::MeshPtr &m : shell) {
            MeshData md;
            if (!SceneMirror::toMeshData(m.get(), md)) continue;
            verts += md.positions.size() / 3;
            levelIdx += md.indices.size();
            for (const auto &l : md.lodIndices) levelIdx += l.size();
            clusterIdx += md.clusterIndices.size();
        }
        const double mainMB = (double(verts) * 48.0 + double(levelIdx) * 4.0) / 1048576.0;
        const double shadowMB = (double(verts) * 12.0 + double(levelIdx) * 4.0) / 1048576.0;
        const double clusterMB = double(clusterIdx) * 4.0 / 1048576.0;
        // THE SCENE TERM (U5 stage 4, the header): the three sun maps' pyramids and receiver grids.
        double sceneMB = 0.0;
        {
            const unsigned R = env.engine->published().shadow.resolution, H = R / 2u;
            auto chainWords = [](unsigned w, unsigned h) {
                double n = 0.0;
                for (;;) {
                    n += double(w) * double(h);
                    if (w <= 1u && h <= 1u) break;
                    w = std::max(1u, w >> 1u);
                    h = std::max(1u, h >> 1u);
                }
                return n;
            };
            for (unsigned side : { R, H, H })
                if (side) sceneMB += (chainWords(side, side) + chainWords((side + 7u) / 8u, (side + 7u) / 8u)) * 4.0;
            sceneMB /= 1048576.0;
        }
        d.used = (used1 - used0) / 1048576.0;
        d.capacity = double(m1.gpuPoolCapacityBytes - m0.gpuPoolCapacityBytes) / 1048576.0;
        d.formula = mainMB + shadowMB + clusterMB + sceneMB;
        std::printf("W5 %-14s %-5s %d pieces %10zu tris %9zu verts | pool used +%8.1f MB (capacity +%8.1f MB) | "
                    "formula: levels %.1f + shadow chain %.1f + cluster stream %.1f + the scene's sun-map pyramids %.1f "
                    "= %.1f MB | over it %+.1f MB | RSS %.0f MB\n",
                    qPrintable(info.name), how, info.pieces, info.triangles, verts, d.used, d.capacity, mainMB,
                    shadowMB, clusterMB, sceneMB, d.formula, d.used - d.formula, double(rssKb()) / 1024.0);
        std::fflush(stdout);
        for (auto &n : nodes) n->removeFromParent();
        nodes.clear();
        shell.clear();
        frame(env, 20);
        return true;
    };
    Delta cold;
    if (!measure(250000, "COLD", cold)) { ++failures; shutdown(env); return 1; }
    int measured = 0;
    for (size_t t : { size_t(250000), size_t(1000000), size_t(5000000), size_t(10000000) }) {
        Delta d;
        if (!measure(t, "warm", d)) { ++failures; continue; }
        ++measured;
        const std::string what = "VRAM (pool used) per " + std::to_string(t) + "-triangle shell, warm";
        target("W5", d.used, "MB", what.c_str(), "<= 1.15x the formula");
        REQUIRE(d.used <= 1.15 * d.formula, "W5 %zu: warm VRAM %.1f MB within 1.15x of the formula's %.1f MB", t, d.used,
                d.formula);
        if (t == 250000) {
            // MEASURED, NO LAW (ATOM-TESTS-BACK-1 stage 5, the lead's ruling 2026-11-22): the old bar "<= 72 MB + the late
            // caster list" was an empirical constant, not a closed form, and is DELETED; the engine publishes no list of
            // its one-time pools (MemoryStats: the pool totals only) from which a closed form could be summed.
            std::printf("W5 the first mesh's one-time allocations: %.1f MB (the 250 k shell cold %.1f, warm %.1f) - "
                        "measured, no law\n", cold.used - d.used, cold.used, d.used);
            target("W5", cold.used - d.used, "MB", "the engine's one-time allocations the FIRST mesh a process "
                   "attaches pays (the cut's and casters' buffers: the 250 k shell cold less warm)", "measured, no law");
        }
    }
    REQUIRE(measured == 4, "the four shells were measured warm (%d)", measured);
    shutdown(env);
    return failures ? 1 : 0;
}

// ===========================================================================
// scale.occlusion (a LONG measure row again: ATOM-TESTS-BACK-1 stage 5) — W7, CLOSED BY ATOM-OCCLUSION-1: THE ID PASS DRAWS WHAT THE CAMERA CAN SEE.
// The id pass culls the Atom queue against the depth pyramid in the two-pass form
// (OgreAtomIdPass.cpp: the previous frame's pyramid, then the rejected set again against
// the one built from the first pass's depth). Three arms over the SAME 8 poses of the walk,
// one process (the measuring door world.setAtomOcclusion = Scene::setAtomOcclusionEnabled):
//   OFF  the door shut: the frustum-only id pass (before this lane), with the view's own
//        pyramid of the COMPLETE depth switched on so that THE REFERENCE can be taken —
//        the id pass's own request (the cut, mode 3) replayed through Engine::gpuCull
//        against that pyramid: what a single cull against this frame's whole depth keeps;
//   ON   the product: the door open, no pyramid of the view's own (the id pass's alone);
//   (ON+, the door open WITH the view's complete-depth pyramid rebuilt after the opaque pass - the design question "does
//   the first cull gain from the complete depth" - is DELETED by ATOM-TESTS-BACK-1 stage 5 to bring the row under its
//   cap: it was printed, never asserted, and its answer is in: it drew exactly ON's triangles at all 8 poses.)
// THE BAR (brief §1): the ON arm draws within 1.25x of the reference (median over the
// walk), and its SETTLED id image equals the OFF arm's word for word at every pose. The
// frame-by-frame proof — the first frame after a camera cut included — is
// atom.occlusion_exact (archived: archive/tests/atom)'s (two worlds in lockstep): this world's first frames after a jump
// are not a picture of the pose even frustum-only (settledIds says why).
// ===========================================================================
static bool readIdsAt(Env &env, std::vector<uint32_t> &ids)
{
    unsigned w = 0, h = 0;
    return env.engine->readAtomIds(env.view, ids, w, h) && !ids.empty();
}
static size_t idDiff(const std::vector<uint32_t> &a, const std::vector<uint32_t> &b, size_t &missing)
{
    missing = 0;
    if (a.size() != b.size()) return ~size_t(0);
    size_t d = 0;
    for (size_t p = 0; p + 1 < a.size(); p += 2)
        if (a[p] != b[p] || a[p + 1] != b[p + 1]) {
            ++d;
            if (a[p] == 0xFFFFFFFFu) ++missing;
        }
    return d;
}
/// THE SETTLED ID IMAGE at a still pose: frames until two CONSECUTIVE images are equal
/// (at most 40). NOT a formality — the finding this lane reports: on the base (cee4f48fd)
/// the 10k world's id image is intermittently GARBAGE for a few frames after a camera jump
/// (frames 1, 4, 7 after it; up to the whole image; both readback routes), with the
/// occlusion door shut as well — so one read after N frames is not a picture of the pose.
/// `unstable` counts the reads that disagreed with the frame after them.
static bool settledIds(Env &env, std::vector<uint32_t> &ids, unsigned &unstable)
{
    std::vector<uint32_t> prev;
    frame(env, 1);
    if (!readIdsAt(env, prev)) return false;
    for (int f = 0; f < 40; ++f) {
        frame(env, 1);
        if (!readIdsAt(env, ids)) return false;
        size_t m = 0;
        if (idDiff(ids, prev, m) == 0) return true;
        ++unstable;
        prev.swap(ids);
    }
    return false;
}

static int occlusionMain()
{
    Env env;
    World w;
    // D1's DENSE WORLD: the bar is a ratio on a dense scene, not a scale stick (V2-P0A).
    // MEASURED WITH THE WORLD's GI NOT AT REST; THIS LAW DOES NOT READ IT (settleCap 0): ids and triangle counts only.
    if (!bootWorld(env, w, "test-scale-occlusion-ogre.log", denseWorld(), 0)) return 1;
    const int kPoses = 8, kSettle = 10;
    auto pose = [&](int s) {
        const float x = -90.0f + 25.0f * float(s);
        setCamera(env, iris::Vec3(x, 1.7f, 0.0f), iris::Vec3(x + 10.0f, 1.7f, -2.0f));
    };
    std::vector<std::vector<uint32_t>> offIds(kPoses);
    std::vector<double> offTris(kPoses, 0.0), refTris(kPoses, 0.0), onTris(kPoses, 0.0);
    std::vector<unsigned> occluded(kPoses, 0u), disoccluded(kPoses, 0u), refOccluded(kPoses, 0u);
    unsigned bad = 0, missingPx = 0, comparedPoses = 0, unstableOff = 0, unstableOn = 0;

    // ---- OFF + the reference ------------------------------------------------------
    env.scene->setAtomOcclusionEnabled(false);
    env.fxOverride = [](PostFxDesc &fx) { fx.hzb = true; fx.hzbFarthest = true; };
    frame(env, 10);
    for (int s = 0; s < kPoses; ++s) {
        pose(s);
        frame(env, kSettle);
        const AtomDrawStatus st = env.scene->atomDrawStatus();
        offTris[s] = double(st.cutTriangles);
        if (!settledIds(env, offIds[s], unstableOff)) offIds[s].clear();
        HzbStatus hz;
        GpuCullRequest req;
        if (env.engine->hzbStatus(env.view, hz) && hz.primed && env.engine->fillCullView(env.view, req)) {
            req.flagsRequired = 1u | 512u;   // visible | ATOM (GpuSceneEntry::flags, GpuSceneRecords.h): the id pass's
            req.pixelTolerance = kLodBudgetPixels * jahshaka::engine::inspect::scene(env.scene)->lodBias();
            req.mode = 3u;
            req.hzbLevels = hz.levels;
            GpuCullResult ref;
            if (env.engine->gpuCull(env.scene, env.view, req, false, ref)) {
                refTris[s] = double(ref.cutTriangles);
                refOccluded[s] = ref.occluded;
            }
        }
    }
    // ---- ON (the product) -----------------------------------------------------------
    env.scene->setAtomOcclusionEnabled(true);
    env.fxOverride = nullptr;
    frame(env, 10);
    for (int s = 0; s < kPoses; ++s) {
        pose(s);
        frame(env, kSettle);
        const AtomDrawStatus st = env.scene->atomDrawStatus();
        onTris[s] = double(st.cutTriangles);
        occluded[s] = st.occluded;
        disoccluded[s] = st.disoccluded;
        std::vector<uint32_t> settled;
        const bool ok = settledIds(env, settled, unstableOn);
        size_t m = 0;
        const size_t d = ok && !offIds[s].empty() ? idDiff(settled, offIds[s], m) : ~size_t(0);
        if (d != ~size_t(0)) ++comparedPoses;
        if (d) ++bad;
        missingPx += unsigned(m);
        std::printf("W7 x %6.1f: frustum-only %9.0f tris | reference (one cull, this frame's whole depth) %9.0f "
                    "(%u rejected) | two-pass %9.0f (occluded %u, disoccluded %u) = %.2fx the reference, %.2fx fewer "
                    "than frustum-only | id image vs frustum-only: %zu px differ (%zu empty with the occlusion)\n",
                    -90.0 + 25.0 * s, offTris[s], refTris[s], refOccluded[s], onTris[s], occluded[s], disoccluded[s],
                    refTris[s] > 0 ? onTris[s] / refTris[s] : 0.0, onTris[s] > 0 ? offTris[s] / onTris[s] : 0.0,
                    d == ~size_t(0) ? size_t(0) : d, m);
    }
    std::vector<double> ratio, gain;
    for (int s = 0; s < kPoses; ++s) {
        if (refTris[s] > 0 && onTris[s] > 0) {
            ratio.push_back(onTris[s] / refTris[s]);
            gain.push_back(offTris[s] / onTris[s]);
        }
    }
    std::printf("W7 settle: reads that disagreed with the next frame's before two agreed — frustum-only %u, two-pass %u "
                "(the base's id-image transient after a jump; see settledIds)\n", unstableOff, unstableOn);
    const double medRatio = stats(ratio).median;
    REQUIRE(comparedPoses == unsigned(kPoses), "every pose's settled id images were read in both arms (%u of %d)",
            comparedPoses, kPoses);
    REQUIRE(bad == 0u,
            "the settled id image with the occlusion equals the frustum-only one at every pose (%u differ; %u pixels "
            "empty with the occlusion)", bad, missingPx);
    REQUIRE(!ratio.empty() && medRatio <= 1.25,
            "the two-pass id pass draws within 1.25x of the reference cull (median %.3fx over %zu poses)", medRatio,
            ratio.size());
    target("W7", stats(offTris).median, "tris", "drawn per frame on the walk, frustum only (the door shut)");
    target("W7", stats(refTris).median, "tris", "the reference: one cull against this frame's whole depth");
    target("W7", stats(onTris).median, "tris", "drawn per frame on the walk, the two-pass occlusion (the product)");
    target("W7", stats(gain).median, "x", "frustum-only / two-pass, median over the walk");
    target("W7", medRatio, "x", "two-pass / the reference, median over the walk", "<= 1.25");
    shutdown(env);
    return failures ? 1 : 0;
}

// ===========================================================================
// scale.cpu_walks — W13: FOUR O(N) CPU WALKS A FRAME, and ATOM-CPU-WALKS-1's bars.
// The stages: engine.gpuscene (the dirty scan, OgreGpuScene.cpp ensureGpuScene),
// engine.cards (the card candidates — since ATOM-CPU-WALKS-1 the change feed's
// columns, OgreScene::CardFeed; the LIGHT walk it used to hide is its own nested
// stage, engine.cards.lights, printed beside it), engine.atomwords (the split's word
// set — the change feed and the PBS change log, OgreAtomDraw.cpp) and
// engine.rayquery (the ray tier's frame — the instances written on the device by
// the instance job rq_tlas_write.comp, OgreRayQuery.cpp).
// THE GATE (ATOM-CPU-WALKS-1, fix round F2): the change-driven walks visit 0 slots on
// a still frame and at most the moved slot on a mover frame (the change feed's
// notifications, the split's words, the ray tier's feed). Their CPU ms — the brief's
// 0.5 ms still / 1.5 ms mover — are printed `target:` lines: an ms bar under sibling
// lanes' builds is a load flake, the visit count is the property. THE DIRTY SCAN'S BAR
// (ENGINE-UPGRADE-2 stage 1, the substrate): the compose on a mover frame at 10k is at
// most 2 ms — a FAILING assertion (5.36 ms on the base, 2026-10-14). A mover frame still
// compares every item (the only signal is a process-wide write counter; U0's change
// set names the written nodes), so the substrate runs the compare as a
// UniformScalableTask on the scene's workers and the frame's thread, with the
// predicates' scene-wide inputs asked once per walk. THE ROW MEASURES THE OWNER'S
// EDITOR SCENE: its scene is created with the Primary tier's workers (8 on the box;
// Env::sceneWorkers, set by this row only) — on the engine default of 2 workers the
// same walk reads 2.0-2.2 ms (2026-10-14). The bar moves only when stage 4 deletes the
// flags backstop (the seams marking through U0's change set).
// ===========================================================================
static int cpuWalksMain()
{
    Env env;
    // THE EDITOR'S SCENE (the Primary tier: the viewport creates its scene with it):
    // the dirty scan is a UniformScalableTask on the scene's own worker pool, so its
    // bar is read on the pool the owner's scene has, not the engine's default of 2.
    env.sceneWorkers = sceneworkers::count(sceneworkers::Tier::Primary);
    World w;
    // D1's DENSE WORLD: the bars were calibrated on it (V2-P0A).
    if (!bootWorld(env, w, "test-scale-cpu-walks-ogre.log", denseWorld())) return 1;
    pathStill(env, 30);
    iris::MeshNodePtr mover = w.items[w.items.size() / 3];
    mover->setMobility(iris::Mobility::Movable);   // see scale.tlas (archived: archive/tests/scale): a mover the renderer moves every frame
    frame(env, 30);
    const iris::Vec3 home = mover->getLocalPos();
    static const char *kWalks[5] = { "engine.gpuscene", "engine.cards", "engine.atomwords", "engine.rayquery",
                                     "engine.cards.lights" };
    static const char *kWhat[5] = { "the dirty scan", "the card candidates (the card cache's frame)",
                                    "the Atom words (the change feed)", "the ray tier's frame (the TLAS by compute)",
                                    "the card cache's light walk" };
    // THE GATE IS THE WORK, NOT THE CLOCK (ATOM-CPU-WALKS-1 fix round F2): the three
    // change-driven walks are gated on the SLOTS they visit — the change feed's
    // notifications (every consumer is told exactly these), the split's word set and
    // the ray tier's feed — 0 on a still frame and at most one per moved slot per
    // frame on a mover frame. Their milliseconds are printed as `target:` lines: a CPU
    // ms bar reads a sibling lane's -j3 build as much as this code (0.506 against 0.5
    // once, under load).
    struct Visits { unsigned long long feed = 0, words = 0, rays = 0; };
    auto visits = [&] {
        Visits v;
        v.feed = env.scene->published().gpuScene.feedNotifies;
        v.words = env.scene->atomDrawStatus().wordSlotVisits;
        v.rays = env.scene->published().rayQuery.feedSlotVisits;
        return v;
    };
    size_t frames = 0;
    auto measure = [&](const char *label, bool move) {
        std::vector<double> giScan;   // THE GI WALK (giScanMicros: the last scan that RAN; 0 on a skipped frame)
        const auto recs = collect(env, [&] {
            for (int f = 0; f < 120; ++f) {
                if (move) mover->setLocalPos(home + iris::Vec3(0.02f * float(f % 2 ? 1 : -1), 0, 0));
                frame(env, 1);
                giScan.push_back(env.scene->published().gi.giScanMicros);
            }
        });
        std::array<double, 5> med{};
        std::array<size_t, 5> seen{};
        for (int k = 0; k < 5; ++k) {
            std::vector<double> v;
            for (const MonitorRecord &r : recs) {
                bool has = false;
                for (const FrameStage &st : r.stages) has |= st.name == kWalks[k];
                if (has) v.push_back(stageMs(r, kWalks[k]));
            }
            // A STAGE THAT IS NOT FILED DID NOT RUN (the dirty scan skips a frame the
            // transform-write epoch says is still): 0 ms, and the count says so.
            med[size_t(k)] = v.empty() ? 0.0 : stats(v).median;
            seen[size_t(k)] = v.size();
        }
        frames = recs.size();
        std::printf("W13 %-10s frames %3zu | gpuscene %6.3f ms | cards %6.3f ms | atomwords %6.3f ms | rayquery %6.3f ms"
                    " | cards.lights %6.3f ms (medians; frames carrying each: %zu %zu %zu %zu %zu)\n",
                    label, recs.size(), med[0], med[1], med[2], med[3], med[4], seen[0], seen[1], seen[2], seen[3],
                    seen[4]);
        std::printf("W13 %-10s gi walk (giScanMicros) median %8.1f us, max %8.1f us over %zu frames\n", label,
                    giScan.empty() ? 0.0 : stats(giScan).median,
                    giScan.empty() ? 0.0 : *std::max_element(giScan.begin(), giScan.end()), giScan.size());
        return med;
    };
    // THE DIRTY SCAN'S WORK (ENGINE-UPGRADE-2B stage 2): the slots the walk compares and the
    // flags words it recomputes, before and after each arm.
    struct Walked { unsigned long long compared = 0, flags = 0; };
    auto walked = [&] {
        const GpuSubstrateStatus g = gpuSubstrateStatus(*env.scene);
        return Walked{ g.slotsCompared, g.flagsRecomputed };
    };
    const Walked g0 = walked();
    const Visits v0 = visits();
    const auto still = measure("still", false);
    const Visits v1 = visits();
    const Walked g1 = walked();
    const auto moving = measure("one mover", true);
    const Visits v2 = visits();
    const Walked g2 = walked();
    const unsigned long long moverFrames = frames;   // frames of the mover arm (one moved slot each)
    std::printf("W13 visits  still: feed %llu, words %llu, ray tier %llu | mover (%llu frames, 1 mover): feed %llu, "
                "words %llu, ray tier %llu\n",
                v1.feed - v0.feed, v1.words - v0.words, v1.rays - v0.rays, moverFrames, v2.feed - v1.feed,
                v2.words - v1.words, v2.rays - v1.rays);
    // THE COMPOSE'S BAR (the substrate, GpuSceneSubstrate.h): the engine.gpuscene stage's
    // median over the one-mover frames — the walk, the composer and the commit.
    const double kComposeBarMs = 2.0;
    const unsigned walkThreads = gpuSubstrateStatus(*env.scene).workers;
    REQUIRE(v1.feed == v0.feed && v1.words == v0.words && v1.rays == v0.rays,
            "W13 a STILL frame at 10k visits 0 slots (the change feed %llu, the split's words %llu, the ray tier %llu)",
            v1.feed - v0.feed, v1.words - v0.words, v1.rays - v0.rays);
    REQUIRE(v2.feed > v1.feed && v2.feed - v1.feed <= moverFrames && v2.words - v1.words <= moverFrames &&
                v2.rays - v1.rays <= moverFrames,
            "W13 a MOVER frame visits at most the moved slot (feed %llu, words %llu, ray tier %llu over %llu frames)",
            v2.feed - v1.feed, v2.words - v1.words, v2.rays - v1.rays, moverFrames);
    std::printf("W13 the dirty scan's work  still: %llu slots compared, %llu flags recomputed | mover (%llu frames): "
                "%llu compared, %llu flags recomputed\n",
                g1.compared - g0.compared, g1.flags - g0.flags, moverFrames, g2.compared - g1.compared,
                g2.flags - g1.flags);
    // THE BACKSTOP IS GONE (ENGINE-UPGRADE-2B stage 2): the walk visits the NAMED slots — the
    // change set's moved subtrees and the engine's seams — so a still frame compares nothing
    // and a one-mover frame compares the mover's subtree (one slot here) and recomputes at
    // most its flags word. Red before: every slot's transform and the 9,999 unmoved slots'
    // flags, on every mover frame.
    REQUIRE(g1.compared == g0.compared && g1.flags == g0.flags,
            "W13 a STILL frame at 10k: the dirty scan compares 0 slots and recomputes 0 flags (%llu, %llu)",
            g1.compared - g0.compared, g1.flags - g0.flags);
    REQUIRE(g2.compared - g1.compared <= moverFrames && g2.flags - g1.flags <= moverFrames,
            "W13 a ONE-MOVER frame at 10k: the dirty scan compares at most the named slot and recomputes at most "
            "its flags (%llu compared, %llu flags over %llu frames)",
            g2.compared - g1.compared, g2.flags - g1.flags, moverFrames);
    REQUIRE(moving[0] <= kComposeBarMs,
            "W13 THE COMPOSE on a mover frame at 10k is at most %.1f ms (engine.gpuscene median %.3f ms; the "
            "substrate's walk on %u threads)",
            kComposeBarMs, moving[0], walkThreads);
    // THE NAMED WALK'S PRICE, PAIRED (ENGINE-UPGRADE-2B stage 2): the dirty scan's stage on the
    // one-mover frames with the measuring arm `gpuscene.wholeWalk` (the walk before: every slot,
    // the flags backstop) against the shipped named walk, A B B A in this one process.
    {
        double arm[2][2] = {};   // [whole?][pass]
        const int order[4] = { 1, 0, 0, 1 };
        for (int p = 0; p < 4; ++p) {
            env.engine->setArm("gpuscene.wholeWalk", double(order[p]));
            frame(env, 2);   // latched, and the arm's first walk out of the way
            const auto m = measure(order[p] ? "ab whole" : "ab named", true);
            arm[order[p]][p < 2 ? 0 : 1] = m[0];
        }
        env.engine->setArm("gpuscene.wholeWalk", 0.0);
        frame(env, 2);
        std::printf("W13 ABBA the dirty scan (engine.gpuscene median, one mover at 10k): whole walk %.3f / %.3f ms, "
                    "named walk %.3f / %.3f ms\n", arm[1][0], arm[1][1], arm[0][0], arm[0][1]);
        target("W13", 0.5 * (arm[0][0] + arm[0][1]), "ms",
               ("the dirty scan, the named walk (paired: the whole walk " +
                std::to_string(0.5 * (arm[1][0] + arm[1][1])) + " ms)").c_str());
    }
    for (int k = 0; k < 5; ++k) {
        const std::string what = std::string(kWhat[k]) + " (" + kWalks[k] + ") on a mover frame at 10k; still " +
                                 std::to_string(still[size_t(k)]) + " ms" +
                                 ((k >= 1 && k <= 3) ? " (bars 0.5 still / 1.5 mover)" : "");
        target("W13", moving[size_t(k)], "ms", what.c_str());
    }
    shutdown(env);
    return failures ? 1 : 0;
}

// ===========================================================================
// OWED MEASUREMENTS that are tools, not suites (brief §4.5)
// ===========================================================================

// ---------------------------------------------------------------------------
// scale.shadow_cut (a LONG measure row again: ATOM-TESTS-BACK-1 stage 5) — THE CASTER PASS FROM THE CUT (ATOM-SHADOWS-1): the shadow node's CPU
// and GPU time with the Atom casters drawn by the light's cluster cut (one indirect draw a
// map) against the per-instance stock PBS caster path (the split's door shut: every item
// back on PBS, its caster drawn per instance). PAIRED ARMS in one process, alternated
// (cut, PBS, cut, PBS), each 120 still frames after a 60-frame settle, under the GPU lock.
// THE BARS (the lead's, 2026-09-28):
//   * CPU, D1's world: <= 1/3 of the per-instance path's — the lane's point (the per-instance
//     caster draws gone). The small world (200 objects): <= 2x — four dispatches a map beat
//     200 draws on the GPU's side of the ledger, not the CPU's, so a small scene pays a
//     little more CPU by construction (measured 1.33x).
//   * GPU: ABSOLUTE, per map re-rendered — never a ratio against the old route. The old route
//     drew each caster at the VIEW's level (the pin's shadow passes never compute LOD), i.e.
//     the wrong geometry for the light, so its GPU time is no reference for a correct map
//     (shadow.atom_parity (archived: archive/tests/shadow) is the physics: within a texel of the dense caster, where the old
//     route was 10.7 texels off). Measured over three runs on D1's world: 0.065 / 0.089 / 0.102
//     ms a map (3 PSSM maps), 0.044 on the small one; the bar is 1.5x the WORST seen, rounded:
//     0.15 ms a map, on both worlds (1.27x the worst was a flake candidate under contention).
// The caster pass = every pass of the view's shadow node (PassBucket::ShadowView), its scene
// passes and the caster cut's passes together.
// THE PAIRED-ARM LAW (the lead's ruling on the ship's red, 2026-10-20; spikes/ship-fff575ecb/
// ATOM-REPORT.md): ENGINE-UPGRADE-U5 stages 4 + 4b put a FIXED per-map term into the same pass -
// each sun map's depth pyramid, the late cut against it and the receiver grid - whatever the
// casters cost (measured on fff575ecb, GPU ms over 3 maps: world shipped 0.566 / light-depth off
// 0.412, small 0.420 / 0.173; the small world's off arm is 2026-10-13's 0.057 ms a map). So THREE
// arms alternate in one process: the cut shipped, the cut with shadow.lightDepth 0 (the pre-U5
// pass: none of the three built) and PBS. THE BARS ABOVE, UNCHANGED, are on the casters' own
// cost: the light-depth-off arm against PBS. U5's term (shipped less off, a map) is PRINTED with
// NO bar - a bar fitted to today's reading is forbidden; the engine item that reduces the term
// sets one by derivation. The shipped arm is printed against the same bars, for the record.
static int shadowCutMain()
{
    struct Arm { std::vector<double> cpu, gpu; unsigned passes = 0; };
    auto measure = [&](Env &env, Arm &arm) {
        const auto recs = collect(env, [&] { frame(env, 120); });
        for (const MonitorRecord &r : recs) {
            double cpu = 0, gpu = 0;
            bool gpuOk = true;
            unsigned n = 0;
            for (const FramePass &p : r.passes) {
                if (p.bucket != PassBucket::ShadowView || p.orphaned) continue;
                ++n;
                // A scene pass's cpuMs INCLUDES its nested shadow-node update only for the
                // VIEW's passes; the node's own passes carry their own time.
                cpu += p.cpuMs;
                if (p.gpuMs < 0) gpuOk = false; else gpu += p.gpuMs;
            }
            if (!n) continue;
            arm.passes = std::max(arm.passes, n);
            arm.cpu.push_back(cpu);
            if (gpuOk) arm.gpu.push_back(gpu);
        }
    };
    constexpr double kGpuMsPerMapBar = 0.15;
    auto runWorld = [&](const char *label, WorldSpec spec, double cpuBar, double gpuBarPerMap) {
        Env env;
        World w;
        const std::string log = std::string("test-scale-shadow-cut-") + label + "-ogre.log";
        // MEASURED WITH THE WORLD's GI NOT AT REST; THIS LAW DOES NOT READ IT (settleCap 0). Its numbers are the shadow node's
        // passes' OWN CPU and GPU spans (FramePass cpuMs / gpuMs), the arms alternated in one process (each its own 60-frame
        // settle): GI work converging runs outside those passes, but its worker threads share the CPU and its passes the GPU,
        // so it can stretch a pass's own span - a drift the alternation cancels only where it is common to both arms.
        if (!bootWorld(env, w, log.c_str(), spec, 0)) { ++failures; return; }
        pathStill(env, 60);
        Arm shipped, cut, pbs;   // `cut` = shadow.lightDepth 0, the casters' own cost (the paired-arm law)
        unsigned long long shippedTris = 0ull;
        for (int round = 0; round < 2; ++round) {
            env.scene->setAtomDrawEnabled(true);
            frame(env, 60);
            measure(env, shipped);
            shippedTris = env.scene->atomDrawStatus().casterTriangles;
            env.engine->setArm("shadow.lightDepth", 0.0);
            frame(env, 60);
            measure(env, cut);
            env.engine->setArm("shadow.lightDepth", 1.0);
            env.scene->setAtomDrawEnabled(false);
            frame(env, 60);
            measure(env, pbs);
        }
        env.scene->setAtomDrawEnabled(true);
        env.engine->setArm("shadow.lightDepth", 0.0);
        frame(env, 30);
        const AtomDrawStatus st = env.scene->atomDrawStatus();
        env.engine->setArm("shadow.lightDepth", 1.0);
        const Stats cc = stats(cut.cpu), pc = stats(pbs.cpu), cg = stats(cut.gpu), pg = stats(pbs.gpu);
        const Stats sc = stats(shipped.cpu), sg = stats(shipped.gpu);
        std::printf("SHADOW %-6s atom items %u | caster maps a frame %u, caster triangles %llu, instances %u | "
                    "shadow-node passes cut %u / pbs %u | CPU ms med cut %.3f pbs %.3f (ratio %.3f) | "
                    "GPU ms med cut %.3f pbs %.3f (ratio %.3f) | frames %zu / %zu\n",
                    label, st.atomItems, st.casterMaps, st.casterTriangles, st.casterInstances, cut.passes,
                    pbs.passes, cc.median, pc.median, pc.median > 0 ? cc.median / pc.median : -1.0, cg.median,
                    pg.median, pg.median > 0 ? cg.median / pg.median : -1.0, cc.n, pc.n);
        const double perMap = st.casterMaps ? cg.median / double(st.casterMaps) : -1.0;
        const double maps = double(std::max(1u, st.casterMaps));
        std::printf("target: scale.shadow_cut %s the shipped path (U5's term included): caster triangles %llu, CPU ratio "
                    "%.3f (bar %.2f), GPU %.3f ms a map (bar %.2f) - printed, not asserted\n",
                    label, shippedTris, pc.median > 0 ? sc.median / pc.median : -1.0, cpuBar, sg.median / maps,
                    gpuBarPerMap);
        std::printf("target: scale.shadow_cut %s U5's light-depth term (shipped less shadow.lightDepth 0): CPU %+.3f ms, "
                    "GPU %+.3f ms a map (no bar)\n",
                    label, (sc.median - cc.median) / maps, (sg.median - cg.median) / maps);
        std::printf("target: scale.shadow_cut %s caster CPU ratio %.3f (bar %.2f), GPU %.3f ms a map (bar %.2f; the "
                    "old route's %.3f ms is the view's level, no reference)\n",
                    label, pc.median > 0 ? cc.median / pc.median : -1.0, cpuBar, perMap, gpuBarPerMap,
                    pg.median / double(std::max(1u, st.casterMaps)));
        REQUIRE(st.on && st.atomItems > 0 && st.casterValid && st.casterMissing == 0u && st.casterMaps > 0u,
                "%s: the caster cut drew (%u maps, %u missing)", label, st.casterMaps, st.casterMissing);
        REQUIRE(cc.n >= 100 && pc.n >= 100 && sc.n >= 100, "%s: the three arms measured (%zu, %zu, %zu frames)", label,
                sc.n, cc.n, pc.n);
        REQUIRE(pc.median > 0 && cc.median <= cpuBar * pc.median,
                "%s: the caster pass's CPU from the cut <= %.2fx the per-instance path's (%.3f vs %.3f ms)", label,
                cpuBar, cc.median, pc.median);
        REQUIRE(cg.n > 0 && perMap >= 0.0 && perMap <= gpuBarPerMap,
                "%s: the caster pass's GPU <= %.2f ms a map re-rendered (%.3f ms: %.3f over %u maps)", label,
                gpuBarPerMap, perMap, cg.median, st.casterMaps);
        shutdown(env);
    };
    // BOTH WORLDS IN ONE PROCESS, the big one first: the second boot after a
    // shutdown is itself the regression test of MONITOR-RETIRE-1 F2 (the frame
    // monitor used to outlive its engine and crash the next boot's first frame
    // in FrameMonitor::beginFrame).
    // UNREGISTERED (ATOM-TESTS-BACK-1 stage 5, the lead's ruling 2026-11-22): each world's three-arm law needs 1170 frames
    // (60 still + 2 rounds x 3 arms x (60 + 120) + 30), past a row's 60-s cap on either world; never cut to fit (its sample
    // is its law). Both proofs are OWED together as a fixture chain (the world built once, one arm a row) at the caster
    // cut's item; this mode is their source.
    runWorld("world", denseWorld(), 1.0 / 3.0, kGpuMsPerMapBar);   // calibrated on D1's dense world (V2-P0A)
    WorldSpec small;
    small.instances = 200;
    small.lights = 4;
    small.spacing = 3.0f;
    small.name = "the small world";
    small.farClip = 500.0f;
    runWorld("small", small, 2.0, kGpuMsPerMapBar);
    return failures ? 1 : 0;
}

// ===========================================================================
// scale.gi_rest (GT1-LAMPS; OPEN_REDS 1.15) — A STILL SCALE WORLD COMES TO REST: D1's dense world (10k instances, 500
// lamps on a 30 m grid, 15 m range, High) built and held still; THE GI comes to rest within kRestCap frames (the law: a
// still scene's GI rests within a bounded number of frames at any scene size). ITS WAIT IS THE SETTLE ARBITER's STAGE 2
// (GiStatus::settleStage >= 2, OgreScene::stepSettle): the STORES at rest (the chain, the field, the cards' decision and
// their card-to-card rounds) and the GATHER held on them (its history, the field's last write its settle frames old, every
// cell held) - the GI's two halves, the ones whose work grows with the world. NOT giAtRest: since the arbiter (SETTLE-C2)
// that is the whole SCREEN held - the reflection's texels stopped (up to their 1,024-sample cap) and the smoothed SMAA's
// 139 frames past them - per-pixel filters whose frames do not grow with the scene, a law this row does not state (on
// giAtRest the still dense world read 600 frames, the cap; the old giAtRest waited the reflection's hand-over, never its
// stop or the SMAA). RED before GT1-LAMPS (the cards' light list was the frame batch's 64 - a card's lamps moved with
// the cards relit beside it, the card-to-card rounds never ended: "settle 600 frames (atRest 0)" at every boot,
// REDS-C4): each card now sums its own list
// (irisgl engine/src/CardLightList.h). It prints the cards' light books: the lights reaching a frame's relit cards,
// the most one card's list could not hold (the law: 0 - every lamp reaching a card summed), the most point and spot
// lamps one card kept.
// ===========================================================================
static int giRestMain()
{
    // THE BOUND: buildWorld's own settle cap, 600 frames (every scale row's wait).
    constexpr int kRestCap = 600;
    Env env;
    World w;
    // THE WORLD WHOLE (the smaller ones rest under the batch rule too: 2,500 instances / 150 lamps at 405 frames, 5,000 /
    // 300 at 456 - spikes/gt1-lamps), on a 640 x 360 view: the law reads no pixel, and the 1080p view's frames spent 53 s
    // of the 60 s cap on the 427 the rest takes.
    if (!boot(env, "test-scale-gi-rest-ogre.log", 640, 360)) return 1;
    // settleCap 0: the row's own wait (the stage above), from buildWorld's first frame
    if (!buildWorld(env, denseWorld(), w, 0)) return 1;
    int f = 0;
    for (; f < kRestCap && env.scene->published().gi.settleStage < 2u; ++f) frame(env, 1);
    const GiStatus gi = env.scene->published().gi;
    std::printf("REST: settle %d frames (cap %d), settleStage %u | cards: %u resident, lightsInRange %u, lightsDropped %u, "
                "cardLampsMax %u\n",
                f, kRestCap, gi.settleStage, gi.cards.cardsResident, gi.cards.lightsInRange, gi.cards.lightsDropped,
                gi.cards.cardLampsMax);
    std::fflush(stdout);
    REQUIRE(gi.settleStage >= 2u, "the still dense world comes to rest within %d frames (it took %d)", kRestCap, f);
    // EVERY LAMP REACHING A CARD IS SUMMED (the lead's ruling, 2026-12-01: a card's list holds 256; this world's densest
    // card is reached by 133-145): no relit card's list dropped a light over the whole settle (lightsDropped is the most
    // over the cache's life).
    REQUIRE(gi.cards.lightsDropped == 0u, "no relit card of the dense world drops a light from its own list (%u dropped)",
            gi.cards.lightsDropped);
    shutdown(env);
    return failures ? 1 : 0;
}

int main(int argc, char **argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QGuiApplication app(argc, argv);
    const std::string mode = argc > 1 ? argv[1] : "";
    if (mode == "--levels") return levelsMain();
    if (mode == "--cut-cost") return cutCostMain();
    if (mode == "--residency") return residencyMain();
    if (mode == "--occlusion") return occlusionMain();
    if (mode == "--cpu-walks") return cpuWalksMain();
    if (mode == "--shadow-cut") return shadowCutMain();
    if (mode == "--gi-rest") return giRestMain();
    std::printf("usage: test_scale --levels|--cut-cost|--residency|--occlusion|--cpu-walks|--shadow-cut|--gi-rest\n");
    return 2;
}
