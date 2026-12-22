// gi.rayquery and its sanitised twin gi.rayquery_asan — THE HARDWARE RAY-QUERY TIER (SPECS/PHOTON_SPEC.md §7 R1).
//
// The tier keeps a ray-traceable copy of the scene: one bottom-level
// acceleration structure per mesh, one top-level structure over the instances,
// built from the SAME Ogre vertex and index buffers the raster draws
// (fork d014b064f+b028638c1+1a81f866a (was 0038/0039/0040)) and recorded into the frame's own command
// buffer. Nothing in the picture consumes it yet — R2 (probe visibility),
// R3 (sun contact) and R5 (reflections) are the consumers, and each reads this
// same structure. So this suite cannot assert a pixel; it asserts GEOMETRY,
// which is the only thing the tier claims to know.
//
// What each case proves, and why it is the case that matters:
//
//   1. THE TIER COMES UP: a structure over exactly the world's two items. (Its
//      picture against the tier switched off, and case 6 - the no-rays switch -
//      archived by NO-RAY-CUT-1, 2026-10-30: the minimum GPU traces, and the Off
//      mode goes with the cleanup.)
//
//   2. A RAY ANSWERS THE ANALYTIC DISTANCE. The honest proof that a ray tier
//      works is a ray whose hit can be compared with arithmetic: a known point,
//      a known direction, a known box. Not shading, not a probe — geometry.
//      It also proves the BLAS arithmetic (pool address + buffer start +
//      element offset) is right, because a wrong offset reads someone else's
//      triangles and lands somewhere else entirely.
//
//   3. THE TRACED SET IS THE WORLD, NOT THE EDITOR. The S3 spike traced every
//      Item the SceneManager held — gizmo arrows, light icons, the backdrop
//      (audit C-4) — and skinned Items at bind pose (C-5). A helper must not be
//      hittable, and hiding an object must remove it from the structure.
//
//   4. A STILL SCENE COSTS NOTHING. The tier gates on the same movement epoch
//      the shadow caster walk does. If it rebuilt every frame it would be a
//      permanent tax on a 60 Hz editor that nothing is yet consuming.
//
//
//   6. A MOVER MOVES ITS HIT. The point of a per-frame structure: move the box,
//      and the same ray reports the new distance.
//
//   7. TWO DRAWN SCENES IN ONE FRAME — the ordinary product case (the editor
//      plus a material-preview or thumbnail scene). Each must keep its own
//      structures and its own timings; the tier's frame accounting must not
//      count a per-SCENE call as a frame, or every "wait N frames in flight"
//      guard waits half as long as it claims and a scratch arena is freed
//      while the build that reads it is still queued (round 2, finding 3).
//
//   9. AN ALPHA-TEST FLIP MOVES THE TRACED SET ON A STILL SCENE. Alpha-tested
//      items are kept OUT of the structure, and the material edit that makes an
//      item cut-out changes no transform and no render queue — so without an
//      explicit epoch bump a still scene kept tracing the old set indefinitely
//      (round 3, finding 3).
//
//  10. A PARKED SCENE'S COMPACTION SLOTS ARE NOT STOLEN. A scene that drew,
//      queued compaction size queries and was then hidden before reading them
//      holds those slots; the ring must route around them rather than reset and
//      rewrite them, which would make the reader return another structure's
//      size and compact into a buffer sized for it (round 3, finding 1).
//
//   8. A DESTROYED SCENE TAKES ITS STRUCTURES WITH IT. Without this the tier
//      held every preview scene's BLASes — and the MeshPtrs under them — for
//      the process's life, and a recycled OgreScene address inherited a dead
//      scene's structures (round 2, finding 2).
//
// FAILED, NEVER SKIPPED, without ray-query hardware: the minimum GPU has Vulkan
// ray query (CODING_RULES § 1), so a device that does not advertise
// VK_KHR_ray_query is not a supported platform (enginetest::requireRays).
//
// Its own binary like every GI suite: an engine per process (Ogre::Root is a
// singleton).
#include "jahshaka/engine/Engine.h"
#include "jahshaka/engine/Materials.h"
#include "jahshaka/engine/Mesh.h"
#include "jahshaka/engine/Published.h"
#include "jahshaka/engine/RayQuery.h"
#include "../../irisgl/tests/support/enginetesthelpers.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

using namespace jahshaka::engine;

static int failures = 0;
#define CHECK(cond, msg)                                                        \
    do {                                                                        \
        if (cond) std::printf("ok: %s\n", msg);                                 \
        else { std::printf("FAIL: %s\n", msg); ++failures; }                    \
    } while (0)

/// CHECK with the measurement in the line, so a failure says what it saw.
#define CHECK_MSG(cond, ...)                                                    \
    do {                                                                        \
        std::printf((cond) ? "ok: " : "FAIL: ");                                 \
        std::printf(__VA_ARGS__);                                                \
        std::printf("\n");                                                       \
        if (!(cond)) ++failures;                                                 \
    } while (0)

static const unsigned kSize = 128;

static void render(Engine *e, int frames = 1)
{
    enginetest::frames(e, frames);
}

/// One ray in the batch layout Scene::traceRays takes: origin.xyz + tMin,
/// direction.xyz + tMax, then the instance mask and three unused words.
static void pushRay(std::vector<float> &rays, const Vec3 &o, const Vec3 &d, float tMin, float tMax,
                    unsigned mask = 0xFFu)
{
    rays.insert(rays.end(), { o.x, o.y, o.z, tMin, d.x, d.y, d.z, tMax });
    // The mask word is read as an unsigned in the shader; it travels through a
    // float array, so it is BIT-COPIED rather than converted (a cast would turn
    // 0xFF into 255.0f and back into 255 by luck, but not every mask is small).
    float bits;
    const unsigned m = mask;
    std::memcpy(&bits, &m, sizeof(bits));
    rays.insert(rays.end(), { bits, 0.0f, 0.0f, 0.0f });
}

struct Hit { float distance; int node; int primitive; bool hit; };

static Hit hitAt(const std::vector<float> &hits, size_t i)
{
    return Hit{ hits[i * 4 + 0], int(hits[i * 4 + 1]), int(hits[i * 4 + 2]),
                hits[i * 4 + 3] > 0.5f };
}

/// A subdivided grid, `n` quads a side, lying in the XZ plane with its top at
/// y = +0.5 — thousands of triangles rather than a cube's twelve. Case 10 needs
/// meshes whose COMPACTED SIZES differ by orders of magnitude: if every mesh in
/// the scene is the same cube, a compaction slot read from the wrong structure
/// returns a numerically identical answer and the defect it is meant to catch
/// passes unnoticed.
static MeshData gridMesh(unsigned n)
{
    MeshData d;
    for (unsigned z = 0; z <= n; ++z)
        for (unsigned x = 0; x <= n; ++x) {
            const float fx = float(x) / float(n) - 0.5f;
            const float fz = float(z) / float(n) - 0.5f;
            d.positions.insert(d.positions.end(), { fx, 0.5f, fz });
            d.normals.insert(d.normals.end(), { 0.0f, 1.0f, 0.0f });
        }
    for (unsigned z = 0; z < n; ++z)
        for (unsigned x = 0; x < n; ++x) {
            const unsigned a = z * (n + 1) + x, b = a + 1, c = a + n + 1, e2 = c + 1;
            d.indices.insert(d.indices.end(), { a, c, b, b, c, e2 });
        }
    return d;
}


int main(int argc, char **argv)
{
    std::string err;
    // A LOG PER BINARY (JAH_RQ_LOG_TAG: the sanitised twin's own name).
    const auto cfg = enginetest::testEngineConfig("test-gi-rayquery-" JAH_RQ_LOG_TAG "-ogre.log");
    auto engine = Engine::create(cfg, err);
    if (!engine) { std::printf("FAIL: engine create: %s\n", err.c_str()); return 1; }
    Engine *e = engine.get();

    // THE DEVICE DOES NOT EXIST YET. Ogre creates the VkDevice with the first
    // render target, not with Root (the same startup-order law that makes a
    // render window a prerequisite for registerHlms and createSceneManager), so
    // rayQueryAvailable() is only meaningful once a View has been made — asking
    // before that reports false on hardware that has rays.
    View *view = e->createOffscreenView("rayquery", kSize, kSize, Colour(0, 0, 0), jahshaka::engine::OffscreenContract::Live);
    Scene *scene = e->createScene("rayquery");
    view->setScene(scene);
    // THE ROUTES EVERY VIEW HERE RUNS (URGENT #146, source.testing_rules R16): the chain runs neither the gather nor the ray
    // reflection - GI stays at its default Off and no view sets PostFxDesc::ssr - and the scene's cards are built (each
    // view's frame 1 read {cards}, TEST-COST-1 stage C). The suite's subject is the tier's structures, read through
    // Scene::traceRays and RayQueryStatus, never a view's picture. Asserted on each view's first frame against its own record.
    enginetest::declareRoutes(view, scene, enginetest::Routes().cards(), "the editor view");
    scene->setAmbient(Colour(0.3f, 0.3f, 0.35f), Colour(0.2f, 0.2f, 0.25f));
    enginetest::addDirectionalLight(scene, Vec3(-0.4f, -0.8f, -0.45f), 3.0f);

    // A ground slab and ONE target box with an exactly known geometry, so a ray
    // aimed at it has an answer arithmetic can produce.
    const NodeId ground = enginetest::addTestCube(scene, Colour(0.7f, 0.7f, 0.7f), 0.0f, 0.9f);
    enginetest::setNodePosition(scene, ground, Vec3(0.0f, -0.5f, 0.0f));
    enginetest::setNodeScale(scene, ground, Vec3(40.0f, 1.0f, 40.0f));

    // A UNIT cube scaled to 2 m, centred at (0, 1, 0): its +X face is the plane
    // x = 1, its top y = 2. Every distance below is read off those two numbers.
    // Built through the real verbs rather than the helper, because case 9 needs
    // to EDIT this material and the helper keeps its MaterialId to itself.
    const NodeId box = scene->createNode();
    const MeshId boxMesh = scene->createMesh(enginetest::unitCubeMesh());
    PbrParams boxParams;
    boxParams.albedo = Colour(0.8f, 0.2f, 0.2f);
    boxParams.metalness = 0.0f;
    boxParams.roughness = 0.6f;
    const MaterialId boxMaterial = scene->createPbrMaterial(boxParams);
    CHECK(box && boxMesh && boxMaterial && scene->attachMesh(box, boxMesh, boxMaterial),
          "the target box exists with a material of its own");
    enginetest::setNodePosition(scene, box, Vec3(0.0f, 1.0f, 0.0f));
    enginetest::setNodeScale(scene, box, Vec3(2.0f, 2.0f, 2.0f));

    view->setCamera(enginetest::testCameraDescLookAt(Vec3(5.0f, 3.0f, 6.0f), Vec3(0.0f, 1.0f, 0.0f)));
    render(e, 6);

    if (!enginetest::requireRays(e, "the tier's structures are the subject")) return 1;
    std::printf("device advertises hardware ray queries\n");

    // =====================================================================
    // CASE 1 — the tier holds a structure, and the picture did not move
    // =====================================================================
    std::printf("\n== case 1: the tier is up and inert ==\n");
    {
        const RayQueryStatus st = scene->published().rayQuery;
        std::printf("   blas %d, instances %d, triangles %d, blasBytes %llu, tlasBytes %llu\n",
                    st.blasCount, st.instances, st.triangles,
                    (unsigned long long)st.blasBytes, (unsigned long long)st.tlasBytes);
        CHECK(st.available, "the device's answer is available:true");
        CHECK(st.blasCount >= 1, "a bottom-level structure exists");
        CHECK(st.instances == 2, "the traced set is exactly the ground and the box");
        CHECK(st.triangles > 0 && st.blasBytes > 0, "it holds real geometry and real memory");
        CHECK(st.tlasBuilds >= 1, "a top-level structure was built");

    }

    // =====================================================================
    // CASE 2 — a ray answers the analytic distance
    // =====================================================================
    std::printf("\n== case 2: a known ray against a known box ==\n");
    {
        std::vector<float> rays, hits;
        // (a) straight down the -X axis from x = 10 at the box's centre height:
        //     the +X face is at x = 1, so the first hit is at 9.
        pushRay(rays, Vec3(10.0f, 1.0f, 0.0f), Vec3(-1.0f, 0.0f, 0.0f), 0.001f, 100.0f);
        // (b) straight down from above the box's centre: its top is y = 2, from
        //     y = 12 that is 10.
        pushRay(rays, Vec3(0.0f, 12.0f, 0.0f), Vec3(0.0f, -1.0f, 0.0f), 0.001f, 100.0f);
        // (c) the same downward ray displaced 5 m in +X: it clears the box
        //     (half-extent 1) and lands on the ground, whose top is y = 0, so 12.
        pushRay(rays, Vec3(5.0f, 12.0f, 0.0f), Vec3(0.0f, -1.0f, 0.0f), 0.001f, 100.0f);
        // (d) a ray aimed at nothing at all: straight up, above everything.
        pushRay(rays, Vec3(0.0f, 20.0f, 0.0f), Vec3(0.0f, 1.0f, 0.0f), 0.001f, 100.0f);
        CHECK(scene->traceRays(rays, hits), "the batch traced");
        CHECK(hits.size() == 4u * 4u, "...and came back with one answer per ray");
        if (hits.size() == 16u) {
            const Hit a = hitAt(hits, 0), b = hitAt(hits, 1), c = hitAt(hits, 2), d = hitAt(hits, 3);
            std::printf("   (a) %.4f  (b) %.4f  (c) %.4f  (d) %.4f\n",
                        a.distance, b.distance, c.distance, d.distance);
            // A millimetre. The geometry is exact and the arithmetic is exact;
            // the only slack is the traversal's own float precision.
            CHECK(a.hit && std::fabs(a.distance - 9.0f) < 0.001f,
                  "(a) -X from x=10 hits the box's +X face at exactly 9 m");
            CHECK(b.hit && std::fabs(b.distance - 10.0f) < 0.001f,
                  "(b) -Y from y=12 hits the box's top at exactly 10 m");
            CHECK(c.hit && std::fabs(c.distance - 12.0f) < 0.001f,
                  "(c) the same ray 5 m aside misses the box and hits the ground at 12 m");
            CHECK(!d.hit && d.distance < 0.0f, "(d) a ray into the sky reports a miss");
            CHECK(a.node == b.node, "(a) and (b) name the SAME object — both hit the box");
            CHECK(c.node != a.node, "...and (c) names a different one — the ground");
        }
    }

    // =====================================================================
    // CASE 3 — the traced set is the world, not the editor
    // =====================================================================
    std::printf("\n== case 3: what is in the structure ==\n");
    {
        // A HELPER: editor furniture carries its own visibility channel instead
        // of the world's, exactly so captures can exclude it. A gizmo arrow in
        // the acceleration structure is the defect audit C-4 found in the spike.
        const NodeId helper = enginetest::addTestCube(scene, Colour(0.1f, 0.9f, 0.1f), 0.0f, 0.5f);
        enginetest::setNodePosition(scene, helper, Vec3(4.0f, 1.0f, 0.0f));
        scene->setNodeHelper(helper, true);
        render(e, 3);
        CHECK(scene->published().rayQuery.instances == 2,
              "a HELPER does not join the traced set (the spike traced gizmos and light icons)");

        std::vector<float> rays, hits;
        // Aimed straight at where the helper stands: it must not be hit, and the
        // ray must fly on to nothing.
        pushRay(rays, Vec3(10.0f, 1.0f, 0.0f), Vec3(-1.0f, 0.0f, 0.0f), 0.001f, 5.5f);
        CHECK(scene->traceRays(rays, hits) && hits.size() == 4u, "a ray aimed at the helper traced");
        if (hits.size() == 4u)
            CHECK(!hitAt(hits, 0).hit, "...and passes straight through it — a helper is not hittable");

        scene->removeNode(helper);
        render(e, 3);

        // HIDING. An object that is not drawn is not traced: the structure
        // follows what the world shows, one walk, one predicate.
        scene->setNodeVisible(box, false);
        render(e, 3);
        CHECK(scene->published().rayQuery.instances == 1, "a HIDDEN object leaves the traced set");
        {
            std::vector<float> r2, h2;
            pushRay(r2, Vec3(0.0f, 12.0f, 0.0f), Vec3(0.0f, -1.0f, 0.0f), 0.001f, 100.0f);
            if (scene->traceRays(r2, h2) && h2.size() == 4u)
                CHECK(hitAt(h2, 0).hit && std::fabs(hitAt(h2, 0).distance - 12.0f) < 0.001f,
                      "...and the ray that hit it now reaches the ground at 12 m");
        }
        scene->setNodeVisible(box, true);
        render(e, 3);
        CHECK(scene->published().rayQuery.instances == 2, "showing it again puts it back");
    }

    // =====================================================================
    // CASE 4 — a still scene costs nothing
    // =====================================================================
    std::printf("\n== case 4: at rest ==\n");
    {
        render(e, 5);
        const RayQueryStatus before = scene->published().rayQuery;
        render(e, 30);
        const RayQueryStatus after = scene->published().rayQuery;
        std::printf("   tlas builds %llu -> %llu, refits %llu -> %llu, blas %llu -> %llu "
                    "over 30 still frames\n",
                    (unsigned long long)before.tlasBuilds, (unsigned long long)after.tlasBuilds,
                    (unsigned long long)before.tlasRefits, (unsigned long long)after.tlasRefits,
                    (unsigned long long)before.blasBuilds, (unsigned long long)after.blasBuilds);
        CHECK(after.tlasBuilds == before.tlasBuilds && after.tlasRefits == before.tlasRefits,
              "A STILL SCENE REBUILDS NOTHING for 30 frames");
        CHECK(after.blasBuilds == before.blasBuilds,
              "...and builds no new bottom-level structure either");
    }

    // =====================================================================
    // CASE 5 — a mover moves its hit
    // =====================================================================
    std::printf("\n== case 5: the structure follows the world ==\n");
    {
        const RayQueryStatus before = scene->published().rayQuery;
        // 3 m further from the ray's origin along -X: the +X face moves from
        // x = 1 to x = 4, so the hit at 9 becomes a hit at 6.
        enginetest::setNodePosition(scene, box, Vec3(-3.0f, 1.0f, 0.0f));
        render(e, 3);
        std::vector<float> rays, hits;
        pushRay(rays, Vec3(10.0f, 1.0f, 0.0f), Vec3(-1.0f, 0.0f, 0.0f), 0.001f, 100.0f);
        CHECK(scene->traceRays(rays, hits) && hits.size() == 4u, "the ray traced after the move");
        if (hits.size() == 4u) {
            std::printf("   after moving the box 3 m: %.4f\n", hitAt(hits, 0).distance);
            CHECK(hitAt(hits, 0).hit && std::fabs(hitAt(hits, 0).distance - 12.0f) < 0.001f,
                  "the same ray now hits the box's +X face at 12 m — the structure moved with it");
        }
        const RayQueryStatus after = scene->published().rayQuery;
        CHECK(after.tlasBuilds + after.tlasRefits > before.tlasBuilds + before.tlasRefits,
              "...because a MOVED scene did update the top-level structure");
        CHECK(after.blasBuilds == before.blasBuilds,
              "...without rebuilding a bottom-level one (geometry did not change, only its place)");
        enginetest::setNodePosition(scene, box, Vec3(0.0f, 1.0f, 0.0f));
        render(e, 3);
    }

    // =====================================================================
    // CASE 7 — two drawn scenes in one frame
    // =====================================================================
    std::printf("\n== case 7: a second scene ==\n");
    {
        // A preview-sized offscreen view and its own scene, exactly like the
        // material preview and the thumbnail renderer: both are drawn every
        // frame the editor is, and both reach the tier through the same call.
        View *pv = e->createOffscreenView("rayquery-preview", 64, 64, Colour(0, 0, 0), jahshaka::engine::OffscreenContract::Live);
        Scene *ps = e->createScene("rayquery-preview");
        CHECK(pv && ps, "a second view and scene exist");
        if (pv && ps) {
            pv->setScene(ps);
            enginetest::declareRoutes(pv, ps, enginetest::Routes().cards(), "the preview view");
            ps->setAmbient(Colour(0.3f, 0.3f, 0.3f), Colour(0.2f, 0.2f, 0.2f));
            const NodeId a = enginetest::addTestCube(ps, Colour(0.2f, 0.4f, 0.9f), 0.0f, 0.5f);
            enginetest::setNodePosition(ps, a, Vec3(0.0f, 0.0f, 0.0f));
            pv->setCamera(enginetest::testCameraDescLookAt(Vec3(0, 1, 4), Vec3(0, 0, 0)));
            render(e, 6);

            const RayQueryStatus editorSt = scene->published().rayQuery;
            const RayQueryStatus previewSt = ps->published().rayQuery;
            std::printf("   editor: %d instances / %d blas   preview: %d instances / %d blas\n",
                        editorSt.instances, editorSt.blasCount,
                        previewSt.instances, previewSt.blasCount);
            CHECK(previewSt.available && previewSt.instances == 1,
                  "the second scene has its OWN structure, with its own one instance");
            CHECK(editorSt.instances == 2,
                  "...and the editor scene's is untouched by it");

            // AND BOTH STILL GO QUIET. If the frame accounting counted calls
            // rather than frames, the guards below would be the thing that
            // broke first — and silently.
            render(e, 5);
            const RayQueryStatus e0 = scene->published().rayQuery, p0 = ps->published().rayQuery;
            render(e, 30);
            const RayQueryStatus e1 = scene->published().rayQuery, p1 = ps->published().rayQuery;
            CHECK(e1.tlasBuilds == e0.tlasBuilds && p1.tlasBuilds == p0.tlasBuilds,
                  "TWO still scenes rebuild nothing over 30 frames");

            // A ray into each still answers for the right world.
            std::vector<float> r, h;
            pushRay(r, Vec3(10.0f, 1.0f, 0.0f), Vec3(-1.0f, 0.0f, 0.0f), 0.001f, 100.0f);
            const bool traced = scene->traceRays(r, h) && h.size() == 4u;
            CHECK(traced, "the editor scene still traces with a second scene alive");
            CHECK(traced && hitAt(h, 0).hit && std::fabs(hitAt(h, 0).distance - 9.0f) < 0.001f,
                  "...and its ray still answers 9 m");

            // =================================================================
            // CASE 8 — destroying it takes the structures with it
            // =================================================================
            std::printf("\n== case 8: a destroyed scene ==\n");
            const int blasBefore = scene->published().rayQuery.blasCount;
            pv->setScene(nullptr);
            e->destroyScene(ps);
            ps = nullptr;
            render(e, 6);
            CHECK(scene->published().rayQuery.blasCount == blasBefore,
                  "destroying the second scene leaves the editor's structures alone");
            // The editor scene still traces correctly afterwards — the honest
            // proof that nothing of the dead scene's state leaked into it.
            std::vector<float> r2, h2;
            pushRay(r2, Vec3(10.0f, 1.0f, 0.0f), Vec3(-1.0f, 0.0f, 0.0f), 0.001f, 100.0f);
            CHECK(scene->traceRays(r2, h2) && h2.size() == 4u && hitAt(h2, 0).hit &&
                      std::fabs(hitAt(h2, 0).distance - 9.0f) < 0.001f,
                  "...and the editor scene still answers 9 m");
            if (pv) enginetest::destroyView(e, pv);
            render(e, 3);
        }
    }

    // =====================================================================
    // CASE 9 — an alpha-test flip on a STILL scene keeps the item traced
    // =====================================================================
    std::printf("\n== case 9: an alpha-test flip ==\n");
    {
        render(e, 6);
        const int before = scene->published().rayQuery.instances;
        // The box's own material turns cut-out. Nothing moves, no render queue
        // changes, no node is touched — only the datablock's alpha test, in
        // place. SINCE REFLECT-MOVERS-2 A CUT-OUT STAYS IN THE STRUCTURE: its
        // instance turns FORCE_NO_OPAQUE and every ray query tests its candidates
        // against its mask (jah_rq_alpha.glsl; gi.rt_alpha_tested (archived: archive/tests/gi) holds the holes).
        // With no albedo map the raster's test reads the background diffuse's
        // alpha (opaque here): every texel is kept, so the ray still stops.
        PbrParams cut;
        cut.albedo = Colour(0.8f, 0.2f, 0.2f);
        cut.metalness = 0.0f;
        cut.roughness = 0.6f;
        cut.alphaMode = PbrAlphaMode::Cutout;
        cut.alphaCutoff = 0.5f;
        CHECK(scene->setPbrMaterial(boxMaterial, cut), "the box's material turns cut-out");
        render(e, 2);
        const int after = scene->published().rayQuery.instances;
        std::printf("   instances %d -> %d after the alpha-test flip\n", before, after);
        CHECK(after == before, "a CUT-OUT item stays in the traced set (its candidates are tested, not dropped)");
        {
            std::vector<float> r, h;
            pushRay(r, Vec3(10.0f, 1.0f, 0.0f), Vec3(-1.0f, 0.0f, 0.0f), 0.001f, 100.0f);
            CHECK(scene->traceRays(r, h) && h.size() == 4u && hitAt(h, 0).hit &&
                      std::fabs(hitAt(h, 0).distance - 9.0f) < 0.001f,
                  "...and a ray at it stops at 9 m (no mask: the constant answer, solid)");
        }

        PbrParams solid = cut;
        solid.alphaMode = PbrAlphaMode::Opaque;
        CHECK(scene->setPbrMaterial(boxMaterial, solid), "...and back to opaque");
        render(e, 2);
        CHECK(scene->published().rayQuery.instances == before, "...which keeps it, again with nothing moving");
        std::vector<float> r, h;
        pushRay(r, Vec3(10.0f, 1.0f, 0.0f), Vec3(-1.0f, 0.0f, 0.0f), 0.001f, 100.0f);
        CHECK(scene->traceRays(r, h) && h.size() == 4u && hitAt(h, 0).hit &&
                  std::fabs(hitAt(h, 0).distance - 9.0f) < 0.001f,
              "...and the ray finds it at 9 m");
    }

    // =====================================================================
    // CASE 10 — a parked scene's compaction slots survive the editor's churn
    // =====================================================================
    std::printf("\n== case 10: a parked scene ==\n");
    {
        // A scene that draws once — queueing compaction size queries for its
        // meshes — and is then parked before those answers are read. Its slots
        // are owed and must not be handed to anyone else.
        View *pv = e->createOffscreenView("rayquery-parked", 64, 64, Colour(0, 0, 0), jahshaka::engine::OffscreenContract::Live);
        Scene *ps = e->createScene("rayquery-parked");
        CHECK(pv && ps, "a parked view and scene exist");
        if (pv && ps) {
            pv->setScene(ps);
            enginetest::declareRoutes(pv, ps, enginetest::Routes().cards(), "the parked view");
            ps->setAmbient(Colour(0.3f, 0.3f, 0.3f), Colour(0.2f, 0.2f, 0.2f));
            PbrParams heavy;
            heavy.albedo = Colour(0.3f, 0.6f, 0.9f);
            heavy.metalness = 0.0f;
            heavy.roughness = 0.5f;
            // THE SIX GRIDS, built the same way in the parked scene and, below, in
            // the CONTROL scene: the same meshes, material, positions and camera.
            // Returns their triangles by construction (2 n^2 each: 10,232).
            const auto addGrids = [&heavy](Scene *s) {
                const MaterialId mat = s->createPbrMaterial(heavy);
                int tris = 0;
                for (int i = 0; i < 6; ++i) {
                    // 24x24 .. 34x34 quads: 1,152 to 2,312 triangles each, against
                    // the editor's twelve-triangle cubes. A compaction answer taken
                    // from the wrong structure is then wrong by orders of magnitude,
                    // which is what makes the copy land in an undersized buffer
                    // instead of quietly working.
                    const unsigned n = 24u + unsigned(i) * 2u;
                    const NodeId c = s->createNode();
                    const MeshId m = s->createMesh(gridMesh(n));
                    s->attachMesh(c, m, mat);
                    enginetest::setNodePosition(s, c, Vec3(float(i) * 2.0f, 0.0f, 0.0f));
                    tris += int(2u * n * n);
                }
                return tris;
            };
            const int gridTris = addGrids(ps);
            pv->setCamera(enginetest::testCameraDescLookAt(Vec3(0, 3, 10), Vec3(0, 0, 0)));
            render(e, 1);                       // build its BLASes, queue the size queries
            const RayQueryStatus parked = ps->published().rayQuery;
            std::printf("   parked scene holds %d blas\n", parked.blasCount);
            pv->setScene(nullptr);              // PARKED: it never draws again

            // Now churn the editor scene hard enough to want many compaction
            // slots. Every new mesh is a new bottom-level structure.
            for (int i = 0; i < 60; ++i) {
                const NodeId c = enginetest::addTestCube(scene, Colour(0.5f, 0.5f, 0.5f), 0.0f, 0.8f);
                enginetest::setNodePosition(scene, c, Vec3(100.0f + float(i), 0.0f, 0.0f));
                enginetest::setNodeScale(scene, c, Vec3(0.5f, 0.5f, 0.5f));
                if ((i % 10) == 9) render(e, 2);
            }
            render(e, 12);

            // The editor scene must still be CORRECT — that is what a stolen
            // slot would break, by compacting one structure into a buffer
            // sized for another.
            std::vector<float> r, h;
            pushRay(r, Vec3(10.0f, 1.0f, 0.0f), Vec3(-1.0f, 0.0f, 0.0f), 0.001f, 100.0f);
            const bool ok = scene->traceRays(r, h) && h.size() == 4u;
            CHECK(ok, "the editor scene still traces after 60 new meshes beside a parked scene");
            CHECK(ok && hitAt(h, 0).hit && std::fabs(hitAt(h, 0).distance - 9.0f) < 0.001f,
                  "...and still answers 9 m");
            std::printf("   editor now holds %d blas / %d instances\n",
                        scene->published().rayQuery.blasCount, scene->published().rayQuery.instances);

            // UN-PARK IT. This is the half that makes the case bite: the parked
            // scene now runs runCompaction and READS the size queries it queued
            // before it was hidden. If the ring handed those slots to the
            // editor's churn, it reads another structure's compacted size and
            // copies into a buffer sized for it — an undersized COMPACT copy,
            // which is a device loss or silently wrong geometry.
            pv->setScene(ps);
            render(e, 12);
            const RayQueryStatus back = ps->published().rayQuery;
            std::printf("   un-parked: %d blas / %d instances / %d tris, %llu blasBytes, available=%d\n",
                        back.blasCount, back.instances, back.triangles,
                        (unsigned long long)back.blasBytes, int(back.available));
            CHECK(back.available && back.instances == 6,
                  "the UN-PARKED scene reads its own compaction answers and still holds its set");
            {
                std::vector<float> pr, ph;
                // Straight down onto the first grid, whose surface is y = 0.5.
                pushRay(pr, Vec3(0.0f, 10.0f, 0.0f), Vec3(0.0f, -1.0f, 0.0f), 0.001f, 100.0f);
                CHECK(ps->traceRays(pr, ph) && ph.size() == 4u && hitAt(ph, 0).hit &&
                          std::fabs(hitAt(ph, 0).distance - 9.5f) < 0.01f,
                      "...and its geometry is intact after compaction (hit at 9.5 m)");
            }
            // The editor scene is still right too.
            {
                std::vector<float> er, eh;
                pushRay(er, Vec3(10.0f, 1.0f, 0.0f), Vec3(-1.0f, 0.0f, 0.0f), 0.001f, 100.0f);
                CHECK(scene->traceRays(er, eh) && eh.size() == 4u && hitAt(eh, 0).hit &&
                          std::fabs(hitAt(eh, 0).distance - 9.0f) < 0.001f,
                      "...and the editor scene is unharmed");
            }
            pv->setScene(nullptr);

            // AND THOSE ANSWERS ARE ITS OWN — held against a CONTROL, never a
            // vendor's bytes-per-triangle figure. It is a SIZE check because on
            // this driver the corruption is silent: an 86 KB structure compacted
            // into a 1,152-byte buffer neither crashes nor renders visibly wrong,
            // it just records another structure's size.
            // THE LAW: a compacted bottom-level structure's size is what the
            // device's compacted-size query answers for THAT build, a function of
            // its geometry (vertices, indices, their order), its build flags and
            // the device. The control scene below holds the SAME six grids
            // (addGrids: the same meshes, material, positions and camera), built
            // fresh in this process on this device and drawn alone until its
            // compaction ran (no churn, no park). So a parked scene that read ITS
            // OWN compaction answers holds exactly the control's triangles and
            // exactly the control's bytes; one that read another structure's
            // answer (a stolen or neighbouring slot: measured 13.9 B/tri with the
            // old cursor-and-count ring, against 17.5 its own) records that
            // structure's size and the equality breaks. A byte count: no band.
            View *cv = e->createOffscreenView("rayquery-control", 64, 64, Colour(0, 0, 0),
                                              jahshaka::engine::OffscreenContract::Live);
            Scene *cs = e->createScene("rayquery-control");
            CHECK(cv && cs, "a control view and scene exist");
            if (cv && cs) {
                cv->setScene(cs);
                enginetest::declareRoutes(cv, cs, enginetest::Routes().cards(), "the control view");
                cs->setAmbient(Colour(0.3f, 0.3f, 0.3f), Colour(0.2f, 0.2f, 0.2f));
                addGrids(cs);
                cv->setCamera(enginetest::testCameraDescLookAt(Vec3(0, 3, 10), Vec3(0, 0, 0)));
                // THE SETTLE, BOUNDED: frame 1 builds the six structures and asks
                // for their compacted sizes; the answers are read frames later
                // (runCompaction: not before the frames in flight, and only once
                // the query is available), and the status is re-summed on the
                // frame the copies replace the structures. Settled = the bytes
                // fell below the as-built bytes and then held still for
                // kStillFrames; never past kSettleBound frames.
                constexpr int kStillFrames = 4, kSettleBound = 30;
                render(e, 1);
                const unsigned long long built = cs->published().rayQuery.blasBytes;
                unsigned long long last = built;
                int still = 0, frames = 1;
                while (frames < kSettleBound && !(last < built && still >= kStillFrames)) {
                    render(e, 1);
                    ++frames;
                    const unsigned long long b = cs->published().rayQuery.blasBytes;
                    still = (b == last) ? still + 1 : 0;
                    last = b;
                }
                const RayQueryStatus control = cs->published().rayQuery;
                std::printf("   control: %d blas / %d tris, %llu blasBytes (as built %llu), settled in %d frames\n",
                            control.blasCount, control.triangles,
                            (unsigned long long)control.blasBytes, built, frames);
                CHECK_MSG(last < built && still >= kStillFrames,
                          "the control's compaction ran and settled within %d frames (%d)", kSettleBound,
                          frames);
                // THE CONTROL READS ABOVE ZERO, and its geometry is the six grids.
                CHECK_MSG(control.blasBytes > 0ull && control.triangles == gridTris,
                          "the control holds %llu bytes for %d triangles (the six grids: %d)",
                          (unsigned long long)control.blasBytes, control.triangles, gridTris);
                CHECK_MSG(back.triangles == control.triangles && back.blasBytes == control.blasBytes,
                          "...and the parked scene's answers are its OWN: %llu bytes for %d triangles, "
                          "the control %llu for %d",
                          (unsigned long long)back.blasBytes, back.triangles,
                          (unsigned long long)control.blasBytes, control.triangles);
                cv->setScene(nullptr);
            }
            if (cs) e->destroyScene(cs);
            if (cv) enginetest::destroyView(e, cv);

            // Destroying the parked scene hands its slots back, and everything
            // keeps working.
            e->destroyScene(ps);
            ps = nullptr;
            render(e, 6);
            std::vector<float> r2, h2;
            pushRay(r2, Vec3(10.0f, 1.0f, 0.0f), Vec3(-1.0f, 0.0f, 0.0f), 0.001f, 100.0f);
            CHECK(scene->traceRays(r2, h2) && h2.size() == 4u && hitAt(h2, 0).hit &&
                      std::fabs(hitAt(h2, 0).distance - 9.0f) < 0.001f,
                  "...and after the parked scene is destroyed");
            if (pv) enginetest::destroyView(e, pv);
            render(e, 3);
        }
    }

    std::printf("\n%s (%d failure%s)\n", failures ? "FAILED" : "PASSED", failures,
                failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}
