// engine.material_table_parity (PHOTON-S1 c; irisgl engine/src/MaterialTable.h) - THE MATERIAL TABLE AND THE REFERENCE
// AGREE: two INDEPENDENT derivations of one material, field by field. The table's: PbrParams -> applyPbr -> HlmsPbs's own
// 272-byte record (copied at PBS's upload), the maps' logical array ids and the permutation block -> the ray tier's
// published buffer -> decoded from the row ALONE (decodeMaterialRow). The reference's: PbrParams -> ReferenceTables
// (buildReferenceTables, never the table: the design's ruling 4). Scene::materialTableParity returns both.
// THE LADDER (one quad a material, every rung a different law): a Lambert; a metal; half metal at roughness 0 (the 1e-4
// floor); SpecularAsFresnel with a separate F0 colour and a non-white specular; SpecularAsFresnel from an IOR (a scalar
// F0); a uv transform (scale, offset, rotation); an emissive with a normal-map weight; a cutout (the alpha test on, its
// threshold); a TRANSPARENT glass (Transparent mode: kD pre-multiplied by alpha^2 and F0 by alpha at upload - the decode
// undoes both, the lead's ruling (a)); a textured albedo (its array id present and IN THE SET the ray tier binds); an
// albedo map made from pixels (Scene::createTexture, outside Ogre's pools: entered as its own array, PHOTON-S1 d - the
// same two checks).
// THE BARS (derived; u = 2^-24, the float unit roundoff):
//   - EXACT (bit for bit) where both derivations make the same float by the same operations: metalness (F0.x IS the
//     metalness), the metallic F0 (the shader's constant 0.04 both sides), a non-transparent F0 (applyPbr's and the
//     reference's float formula), roughness (max(r, 1e-4) both), emissive, the normal-map weight, the alpha test's
//     threshold where the test is on, the cutout bit, the uv scale, bias, cos and sin (one double formula, then float),
//     the bound base maps, the specular colour (kS as authored under the one BRDF, PbsBrdf::Default: setSpecular).
//   - albedo: the record holds x * c (setDiffuse under PbsBrdf::Default: c = 0.318309886f) and the decode takes
//     kD * pi_f - two roundings, plus the constants' own product pi_f * c != 1; in the Transparent mode two more (x
//     alpha^2 at upload, / alpha^2 at the decode; alpha^2 is the same float on both sides). So
//     |decoded - x| <= |x| (|pi_f c - 1| + 4u) (first order; the second-order terms are below 1e-14 |x|).
//   - a transparent F0: x * alpha at upload, / alpha at the decode: |decoded - x| <= 2u |x|.
// THE CONTROL: rung 0's table against rung 1's reference disagrees on fields (a comparison that can fail), and the
// textured rung's map is in the set while the untextured rungs have none.
// RED ONCE (spikes/photon-s1c/red-once/engine.material_table_parity.txt): the decode's uv bias dropped (read as 0): the
// uv-transform and textured rungs FAIL on the bias, every other rung passes. The created-map rung (PHOTON-S1 d,
// spikes/photon-s1d/red-once/engine.material_table_parity.txt): the texture table's entry of a map outside the pools
// removed - the rung FAILS (no array id: the base maps disagree with the reference's).
// The fewest frames: 3 (the tier opens in a frame; PBS uploads the records in a pass; the next frame's sync publishes).
#include "jahshaka/engine/Engine.h"
#include "jahshaka/engine/Materials.h"
#include "../../irisgl/tests/support/enginetesthelpers.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace jahshaka::engine;

static int failures = 0;
#define CHECK(cond, ...) do { if (cond) { std::printf("ok:   "); std::printf(__VA_ARGS__); std::printf("\n"); } \
    else { std::printf("FAIL: "); std::printf(__VA_ARGS__); std::printf("\n"); ++failures; } std::fflush(stdout); } while (0)

static int finish()
{
    if (failures) std::printf("engine.material_table_parity: FAILED (%d)\n", failures);
    else std::printf("engine.material_table_parity: PASSED\n");
    std::fflush(stdout);
    return failures ? 1 : 0;
}

namespace {

constexpr double kU = 1.0 / 16777216.0;   // 2^-24
/// |pi_f c - 1|: the decode's pi (MaterialTable.h) times Ogre's 1 / pi (OgreHlmsPbsDatablock.cpp setDiffuse)
const double kPiC = std::fabs(double(3.14159265358979f) * double(0.318309886f) - 1.0);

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

uint32_t bitsOf(float f) { uint32_t u; std::memcpy(&u, &f, sizeof u); return u; }

/// One field: `bar` 0 = bit for bit, else |t - r| <= bar. Counts the misses into `miss`; prints the first one.
struct Fields {
    const char *rung;
    int miss = 0;
    bool quiet = false;
    void cmp(const char *what, float t, float r, double bar) {
        const bool ok = bar == 0.0 ? bitsOf(t) == bitsOf(r) : std::fabs(double(t) - double(r)) <= bar;
        if (ok) return;
        ++miss;
        if (!quiet)
            std::printf("    %s: %s table %.9g reference %.9g (|d| %.3g, bar %.3g)\n", rung, what, double(t), double(r),
                        std::fabs(double(t) - double(r)), bar);
    }
};

/// Every field of `t` (the table) against `r` (the reference): the bars above; `transparent` the Transparent rung.
int compare(const char *rung, const MaterialRowFields &t, const MaterialRowFields &r, bool transparent, bool quiet)
{
    Fields f{rung};
    f.quiet = quiet;
    const double colourBar = kPiC + (transparent ? 4.0 : 2.0) * kU;
    for (int c = 0; c < 3; ++c) {
        f.cmp("albedo", t.albedo[c], r.albedo[c], std::fabs(double(r.albedo[c])) * colourBar);
        f.cmp("specular", t.specular[c], r.specular[c], 0.0);
        f.cmp("f0", t.f0[c], r.f0[c], transparent ? 2.0 * kU * std::fabs(double(r.f0[c])) : 0.0);
        f.cmp("emissive", t.emissive[c], r.emissive[c], 0.0);
    }
    f.cmp("metalness", t.metalness, r.metalness, 0.0);
    f.cmp("roughness", t.roughness, r.roughness, 0.0);
    f.cmp("normal-map weight", t.normalMapWeight, r.normalMapWeight, 0.0);
    f.cmp("cutout", t.cutout ? 1.0f : 0.0f, r.cutout ? 1.0f : 0.0f, 0.0);
    if (r.cutout) f.cmp("alpha threshold", t.alphaCutoff, r.alphaCutoff, 0.0);
    f.cmp("uv scale x", t.uvScale[0], r.uvScale[0], 0.0);
    f.cmp("uv scale y", t.uvScale[1], r.uvScale[1], 0.0);
    f.cmp("uv bias x", t.uvBias[0], r.uvBias[0], 0.0);
    f.cmp("uv bias y", t.uvBias[1], r.uvBias[1], 0.0);
    f.cmp("uv cos", t.uvCos, r.uvCos, 0.0);
    f.cmp("uv sin", t.uvSin, r.uvSin, 0.0);
    f.cmp("base maps", float(t.baseMaps), float(r.baseMaps), 0.0);
    return f.miss;
}

}   // namespace

int main()
{
    std::printf("== engine.material_table_parity: the material table's row and the reference's row agree field by field\n");
    std::fflush(stdout);
    std::string err;
    auto engine = Engine::create(enginetest::testEngineConfig("test-engine-material-table-ogre.log"), err);
    if (!engine) { std::printf("FAIL: engine create: %s\n", err.c_str()); ++failures; return finish(); }
    Engine *e = engine.get();
    View *view = e->createOffscreenView("material-table", 64u, 64u, Colour(0, 0, 0), OffscreenContract::Live);
    CHECK(view != nullptr, "an offscreen view makes the device (%s)", e->lastError().c_str());
    if (!view) return finish();
    Scene *scene = e->createScene("material-table");
    view->setScene(scene);

    struct Rung {
        const char *name; PbrParams p; bool transparent = false; bool textured = false; bool created = false;
        MaterialId id = 0;
    };
    std::vector<Rung> ladder;
    {
        Rung r{"lambert"};
        r.p.albedo = Colour(0.5f, 0.25f, 0.75f); r.p.metalness = 0.0f; r.p.roughness = 0.6f;
        ladder.push_back(r);
    }
    {
        Rung r{"metal"};
        r.p.albedo = Colour(0.9f, 0.6f, 0.3f); r.p.metalness = 1.0f; r.p.roughness = 0.3f;
        ladder.push_back(r);
    }
    {
        Rung r{"half metal, roughness 0 (the floor)"};
        r.p.albedo = Colour(0.7f, 0.7f, 0.2f); r.p.metalness = 0.5f; r.p.roughness = 0.0f;
        ladder.push_back(r);
    }
    {
        Rung r{"fresnel colour, separate"};
        r.p.workflow = PbrParams::Workflow::SpecularAsFresnel;
        r.p.useFresnelColour = true; r.p.separateFresnel = true; r.p.fresnelColour = Colour(0.1f, 0.2f, 0.3f);
        r.p.specularColour = Colour(0.8f, 0.6f, 0.4f); r.p.albedo = Colour(0.3f, 0.4f, 0.5f);
        ladder.push_back(r);
    }
    {
        Rung r{"fresnel from an ior (scalar)"};
        r.p.workflow = PbrParams::Workflow::SpecularAsFresnel;
        r.p.useFresnelColour = false; r.p.ior = 1.7f; r.p.albedo = Colour(0.2f, 0.6f, 0.4f);
        ladder.push_back(r);
    }
    {
        Rung r{"uv transform"};
        r.p.uvScale[0] = 2.0f; r.p.uvScale[1] = 3.0f; r.p.uvOffset[0] = 0.25f; r.p.uvOffset[1] = 0.1f;
        r.p.uvRotation = 30.0f;
        ladder.push_back(r);
    }
    {
        Rung r{"emissive, normal-map weight"};
        r.p.emissive = Colour(2.0f, 1.0f, 0.5f); r.p.normalMapWeight = 0.35f;
        ladder.push_back(r);
    }
    {
        Rung r{"cutout"};
        r.p.alphaMode = PbrAlphaMode::Cutout; r.p.alphaCutoff = 0.4f;
        ladder.push_back(r);
    }
    {
        Rung r{"transparent glass (fresnel, alpha 0.6)"};
        r.p.alphaMode = PbrAlphaMode::Glass; r.p.alpha = 0.6f;
        r.p.workflow = PbrParams::Workflow::SpecularAsFresnel;
        r.p.useFresnelColour = true; r.p.separateFresnel = true; r.p.fresnelColour = Colour(0.05f, 0.07f, 0.09f);
        r.p.albedo = Colour(0.8f, 0.4f, 0.2f);
        r.transparent = true;
        ladder.push_back(r);
    }
    {
        Rung r{"textured albedo, uv transform"};
        r.p.uvScale[0] = 4.0f; r.p.uvScale[1] = 4.0f; r.p.uvOffset[0] = 0.5f; r.p.uvRotation = 90.0f;
        r.textured = true;
        ladder.push_back(r);
    }
    {
        Rung r{"created albedo map (outside Ogre's pools)"};
        r.textured = true;
        r.created = true;
        ladder.push_back(r);
    }
    // THE MAP A MATERIAL LOADS FROM A FILE (Scene::loadTexture: Ogre's automatic batching, a slice of a pool - the maps
    // the texture table names). A one-line-header P6 of 64 x 64 (test_engine.cpp's srgbkey fixture's form), in the
    // row's own working directory.
    const std::string mapPath = "material_table_albedo.ppm";
    {
        std::FILE *f = std::fopen(mapPath.c_str(), "wb");
        if (f) {
            std::fprintf(f, "P6 64 64 255\n");
            for (int i = 0; i < 64 * 64; ++i) {
                const unsigned char q[3] = {(unsigned char)(i % 2 ? 230 : 40), 128, 64};
                std::fwrite(q, 1, 3, f);
            }
            std::fclose(f);
        }
    }
    const TextureId tex = scene->loadTexture(mapPath, true);
    CHECK(tex != 0, "the albedo map, loaded (%s)", e->lastError().c_str());
    // ...AND A MAP MADE FROM PIXELS (Scene::createTexture: a one-slice Type2DArray outside Ogre's pools, every live
    // texture's kind): the texture table enters it as its own array (PHOTON-S1 d, the lead's ruling)
    std::vector<unsigned char> pixels(32u * 32u * 4u);
    for (size_t i = 0; i < pixels.size(); ++i) pixels[i] = (unsigned char)((i / 4u) % 2u ? 200 : 30);
    const TextureId created = scene->createTexture(32u, 32u, pixels.data(), true, true);
    CHECK(created != 0, "the created albedo map (%s)", e->lastError().c_str());
    float x = 0.0f;
    for (Rung &r : ladder) {
        r.id = scene->createPbrMaterial(r.p);
        const NodeId node = scene->createNode();
        const MeshId mesh = scene->createMesh(quadMesh(0.5f));
        const bool ok = r.id && node && mesh && scene->attachMesh(node, mesh, r.id) &&
                        (!r.textured || scene->setPbrTexture(r.id, PbrTextureSlot::Albedo, r.created ? created : tex));
        scene->setNodeTransform(node, Vec3{x, 0.0f, 0.0f}, Quat(), Vec3{1, 1, 1});
        x += 1.5f;
        CHECK(ok, "%s: the material and its quad (%s)", r.name, e->lastError().c_str());
    }
    enginetest::frames(e, 3);   // (the tier opens; PBS uploads the records in a pass; the next frame publishes)

    // THE MAP's RESIDENCY IS STREAMED: its pool, its slice and so the record's re-upload come when it lands. A BOUNDED
    // settle (at most kSettle more frames) until the textured row names an array - its frames printed.
    constexpr unsigned kSettle = 12u;
    unsigned settled = 0u;
    for (const Rung &r : ladder) {
        if (!r.textured) continue;
        MaterialRowFields t, q;
        while (settled < kSettle && !(scene->materialTableParity(r.id, t, q) && (t.baseMapsInSet & 1u))) {
            enginetest::frames(e, 1);
            ++settled;
        }
    }
    std::printf("  the textured row settled after %u more frame(s) (bound %u)\n", settled, kSettle);
    std::vector<MaterialRowFields> tables(ladder.size()), refs(ladder.size());
    for (size_t i = 0; i < ladder.size(); ++i) {
        const Rung &r = ladder[i];
        if (!scene->materialTableParity(r.id, tables[i], refs[i])) {
            std::printf("FAIL: %s: materialTableParity: %s\n", r.name, e->takeLastError().c_str());
            ++failures;
            continue;
        }
        const int miss = compare(r.name, tables[i], refs[i], r.transparent, false);
        CHECK(miss == 0, "%s: the table's row and the reference's agree on every field (%d off)", r.name, miss);
        if (r.textured)
            CHECK((tables[i].baseMaps & 1u) && (tables[i].baseMapsInSet & 1u),
                  "%s: its albedo map has an array id and that array is in the set the ray tier binds", r.name);
        else
            CHECK(tables[i].baseMaps == 0u && refs[i].baseMaps == 0u, "%s: no map bound on either side", r.name);
    }
    if (ladder.size() > 1u) {
        const int control = compare("control", tables[0], refs[1], false, true);
        CHECK(control > 0, "control: the lambert's row against the metal's reference disagrees (%d fields off)", control);
    }
    engine.reset();
    return finish();
}
