// engine.material_table_frame (PHOTON-S1 d; irisgl engine/src/OgreMaterialTable.h, RayQueryTier::syncMaterialTable) -
// THE MATERIAL TABLE THE RAY READS IS THE FRAME's OWN: the lead's rulings for PHOTON-S1 d (SPECS/PHOTON_S1_DESIGN.md
// "RULED FOR (d)"). PBS uploads the frame's material edits BEFORE the ray tier publishes its table
// (ScenePbs::uploadScheduledMaterials in OgreEngine::updateRayQuery), so the ray jobs read, in the frame, the records the
// raster shades with in that frame; the publish copies only the rows written since the ring slot's own copy; Ogre's
// setters that change only the permutation schedule an upload (the fork's PHOTON-S1 d commit).
// THE LAWS:
//   (1) THE SAME FRAME: a material's edit (Scene::setPbrMaterial) is in the published row after ONE frame - its
//       albedo decoded within the parity row's derived bar (|x| (|pi_f c - 1| + 2u)) of the edit's, and off the old one.
//   (2) A MATERIAL MADE IN THE FRAME (on a released slot when PBS reuses one: a datablock destroyed, another created) is
//       in the published row after ONE frame, its own surface (never its predecessor's, never "not published").
//   (3) ITS OWN ROW: a scrolling material (a user value written every frame: applyScrollOffsets) among nine static
//       ones: once every ring slot has its copy, a frame's publish copies exactly ONE row (RayQueryStatus::
//       materialRowsCopied); the CONTROL: the first publish after the ten materials were made copies ten or more.
//       THE WHOLE SLOT (PHOTON-S1 d piece 2, piece 1's final read): at each of those frames every live material's
//       published row equals its CPU row byte for byte - a publish that SKIPS a row a refilled slot lacks fails here,
//       where the copy count alone would pass.
//   (4) THE FIVE PERMUTATION SETTERS (workflow, alpha-test compare, a map's uv set, diffuse as grayscale, emissive as a
//       lightmap) each leave the datablock waiting for an upload (Scene::materialSetterSchedules). THE CONTROL: after a
//       setPbrMaterial (setDiffuse schedules, Ogre's own) the door refuses - its dirty test reads a real upload.
//   (5) THE EMISSIVE-AS-LIGHTMAP BIT (PHOTON-S1 d piece 3, the lead's ruling): the published row's permutation bit 11,
//       decoded alone, is on the frame after the fifth setter turned it on and off the frame after setPbrMaterial
//       turned it off (the raster reads that emissive map untransformed: the ray reader does the same).
// RED ONCE (spikes/photon-s1d/red-once/engine.material_table_frame.txt): the early upload removed, the publish copying
// every row and the fork's setters without their schedule - (1), (2), (3) and (4) FAIL. (spikes/photon-s1e/red-once/
// engine.material_table_frame.txt: the slot's own serial replaced by the table's - the whole slot FAILS; the fork's
// emissive-as-lightmap setter without its schedule - (4)'s fifth FAILS. spikes/photon-s1f/red-once/
// engine.material_table_frame.txt: the decode reading bit 10 for bit 11 - (5) FAILS.)
// The fewest frames: 3 to open the tier and publish; one a law; 6 for the scroll's ring.
#include "jahshaka/engine/Engine.h"
#include "jahshaka/engine/Materials.h"
#include "jahshaka/engine/Published.h"
#include "../../irisgl/tests/support/enginetesthelpers.h"

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

using namespace jahshaka::engine;

static int failures = 0;
#define CHECK(cond, ...) do { if (cond) { std::printf("ok:   "); std::printf(__VA_ARGS__); std::printf("\n"); } \
    else { std::printf("FAIL: "); std::printf(__VA_ARGS__); std::printf("\n"); ++failures; } std::fflush(stdout); } while (0)

static int finish()
{
    if (failures) std::printf("engine.material_table_frame: FAILED (%d)\n", failures);
    else std::printf("engine.material_table_frame: PASSED\n");
    std::fflush(stdout);
    return failures ? 1 : 0;
}

namespace {

constexpr double kU = 1.0 / 16777216.0;   // 2^-24
/// the albedo's bar (engine.material_table_parity's derivation): |pi_f c - 1| + 2u, relative
const double kAlbedoBar = std::fabs(double(3.14159265358979f) * double(0.318309886f) - 1.0) + 2.0 * kU;

MeshData quadMesh(float h)
{
    MeshData d;
    d.positions = {-h, 0.0f, -h, h, 0.0f, -h, h, 0.0f, h, -h, 0.0f, h};
    d.normals = {0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0};
    d.uvs = {0, 0, 1, 0, 1, 1, 0, 1};
    d.tangents = {1, 0, 0, 1, 1, 0, 0, 1, 1, 0, 0, 1, 1, 0, 0, 1};
    d.indices = {0, 2, 1, 0, 3, 2};
    return d;
}

/// The published row's albedo against `want` within the bar.
bool albedoIs(const MaterialRowFields &t, const Colour &want)
{
    const float w[3] = {want.r, want.g, want.b};
    for (int c = 0; c < 3; ++c)
        if (std::fabs(double(t.albedo[c]) - double(w[c])) > std::fabs(double(w[c])) * kAlbedoBar) return false;
    return true;
}

}   // namespace

int main()
{
    std::printf("== engine.material_table_frame: the ray's material table is the frame's own\n");
    std::fflush(stdout);
    std::string err;
    auto engine = Engine::create(enginetest::testEngineConfig("test-engine-material-table-frame-ogre.log"), err);
    if (!engine) { std::printf("FAIL: engine create: %s\n", err.c_str()); ++failures; return finish(); }
    Engine *e = engine.get();
    View *view = e->createOffscreenView("material-table-frame", 64u, 64u, Colour(0, 0, 0), OffscreenContract::Live);
    CHECK(view != nullptr, "an offscreen view makes the device (%s)", e->lastError().c_str());
    if (!view) return finish();
    Scene *scene = e->createScene("material-table-frame");
    view->setScene(scene);

    // A DRAWN QUAD with material M (the tier opens on a drawn frame)
    PbrParams pm;
    pm.albedo = Colour(0.5f, 0.25f, 0.75f);
    pm.roughness = 0.6f;
    const MaterialId m = scene->createPbrMaterial(pm);
    const NodeId node = scene->createNode();
    const MeshId mesh = scene->createMesh(quadMesh(0.5f));
    CHECK(m && node && mesh && scene->attachMesh(node, mesh, m), "the quad and its material (%s)", e->lastError().c_str());
    enginetest::frames(e, 3);   // (the tier opens; the table is published)

    // (1) THE SAME FRAME
    {
        MaterialRowFields t, q;
        const bool before = scene->materialTableParity(m, t, q) && albedoIs(t, pm.albedo);
        CHECK(before, "(1) before the edit: the published row holds the material's albedo");
        PbrParams edited = pm;
        edited.albedo = Colour(0.125f, 0.875f, 0.375f);
        CHECK(scene->setPbrMaterial(m, edited), "(1) the edit (%s)", e->lastError().c_str());
        enginetest::frames(e, 1);
        const bool read = scene->materialTableParity(m, t, q);
        CHECK(read && albedoIs(t, edited.albedo) && !albedoIs(t, pm.albedo),
              "(1) ONE frame after the edit the published row holds the EDITED albedo (%.6f %.6f %.6f; %s)",
              double(t.albedo[0]), double(t.albedo[1]), double(t.albedo[2]), read ? "read" : e->takeLastError().c_str());
    }

    // (2) A MATERIAL MADE IN THE FRAME, after one was destroyed (its slot released for reuse)
    MaterialId liveB = 0;
    {
        PbrParams pa;
        pa.albedo = Colour(0.9f, 0.1f, 0.1f);
        const MaterialId a = scene->createPbrMaterial(pa);
        enginetest::frames(e, 1);
        CHECK(a && scene->destroyMaterial(a), "(2) material A made and destroyed (%s)", e->lastError().c_str());
        PbrParams pb;
        pb.albedo = Colour(0.1f, 0.2f, 0.9f);
        pb.roughness = 0.25f;
        const MaterialId b = scene->createPbrMaterial(pb);
        liveB = b;
        enginetest::frames(e, 1);
        MaterialRowFields t, q;
        const bool read = b && scene->materialTableParity(b, t, q);
        CHECK(read && albedoIs(t, pb.albedo) && t.roughness == q.roughness,
              "(2) a material made in the frame is published in that frame as ITSELF (%s; albedo %.6f %.6f %.6f)",
              read ? "read" : e->takeLastError().c_str(), double(t.albedo[0]), double(t.albedo[1]), double(t.albedo[2]));
    }

    // (3) A SCROLLING MATERIAL's OWN ROW (nine static materials beside it; none attached: the table holds every
    // datablock, drawn or not)
    {
        std::vector<MaterialId> live = {m, liveB};
        for (int i = 0; i < 9; ++i) {
            PbrParams p;
            p.albedo = Colour(0.1f * float(i), 0.5f, 0.5f);
            live.push_back(scene->createPbrMaterial(p));
            CHECK(live.back() != 0, "(3) static material %d", i);
        }
        PbrParams ps;
        ps.uvVelocity[0] = 0.25f;
        live.push_back(scene->createPbrMaterial(ps));
        CHECK(live.back() != 0, "(3) the scrolling material");
        float t = 0.0f;
        std::vector<unsigned> copied;
        unsigned staleFrames = 0u;
        for (int f = 0; f < 6; ++f) {
            t += 1.0f / 60.0f;
            scene->setShaderTime(t);
            enginetest::frames(e, 1);
            copied.push_back(scene->published().rayQuery.materialRowsCopied);
            // THE WHOLE SLOT: every live material's published row is its CPU row byte for byte (materialTableParity's
            // memcmp) - a skipped row left in a refilled ring slot holds an older copy and fails here
            unsigned stale = 0u;
            for (const MaterialId id : live) {
                MaterialRowFields tf, qf;
                if (!scene->materialTableParity(id, tf, qf)) {
                    e->takeLastError();
                    ++stale;
                }
            }
            if (stale) {
                std::printf("  frame %d: %u of %zu live rows not the CPU table's\n", f, stale, live.size());
                ++staleFrames;
            }
        }
        CHECK(staleFrames == 0u, "(3) THE WHOLE SLOT: at each scroll frame every live row (%zu) published as the CPU "
              "table holds it (%u frame(s) off)", live.size(), staleFrames);
        std::printf("  rows copied a frame: %u %u %u %u %u %u\n", copied[0], copied[1], copied[2], copied[3], copied[4],
                    copied[5]);
        CHECK(copied[0] >= 10u, "(3) CONTROL: the first publish after ten materials were made copies ten or more (%u)",
              copied[0]);
        CHECK(copied[3] == 1u && copied[4] == 1u && copied[5] == 1u,
              "(3) once each ring slot has its copy, a frame copies the scrolling row ALONE (%u %u %u)", copied[3],
              copied[4], copied[5]);
    }

    // (4) THE FIVE PERMUTATION SETTERS SCHEDULE AN UPLOAD
    {
        PbrParams p;
        const MaterialId s = scene->createPbrMaterial(p);
        enginetest::frames(e, 1);
        const char *const names[5] = {"the workflow", "the alpha test's compare", "the albedo map's uv set",
                                      "the diffuse map as grayscale", "the emissive map as a lightmap"};
        for (unsigned k = 0; k < 5u; ++k) {
            bool scheduled = false;
            const bool ok = scene->materialSetterSchedules(s, k, scheduled);
            CHECK(ok && scheduled, "(4) %s changed alone: the datablock waits for an upload (%s)", names[k],
                  ok ? (scheduled ? "scheduled" : "NOT scheduled") : e->takeLastError().c_str());
            enginetest::frames(e, 1);
        }
        // (5) THE EMISSIVE-AS-LIGHTMAP BIT (word 84 bit 11) as the ray reads it: ON in the published row the frame after
        // the fifth setter turned it on (the material was made without it), OFF the frame after setPbrMaterial turns
        // it off again - read from the published buffer and decoded alone (MaterialTable.h decodeMaterialRow)
        MaterialRowFields on, off, q;
        const bool readOn = scene->materialTableParity(s, on, q);
        if (!readOn) e->takeLastError();
        p.albedo = Colour(0.3f, 0.3f, 0.3f);
        bool scheduled = false;
        const bool refused = scene->setPbrMaterial(s, p) && !scene->materialSetterSchedules(s, 0u, scheduled);
        if (refused) e->takeLastError();
        CHECK(refused, "(4) CONTROL: after setPbrMaterial (Ogre's own schedule) the door reads the datablock waiting");
        enginetest::frames(e, 1);
        const bool readOff = scene->materialTableParity(s, off, q);
        if (!readOff) e->takeLastError();
        CHECK(readOn && on.emissiveAsLightmap && readOff && !off.emissiveAsLightmap,
              "(5) the published row's emissive-as-lightmap bit: on after the setter (%s), off after setPbrMaterial (%s)",
              readOn ? (on.emissiveAsLightmap ? "on" : "OFF") : "not read",
              readOff ? (off.emissiveAsLightmap ? "ON" : "off") : "not read");
    }
    engine.reset();
    return finish();
}
