// engine.reference_tables (PHOTON-REBUILD S0 a2; SPECS/team/architect/DESIGN-photon-S0.md § 5 "a2"; CPU, no engine) -
// THE REFERENCE's TABLES ARE THE RASTER's OWN MATERIAL AND LIGHTS, AND WHAT THEY CANNOT CARRY IS REFUSED BY NAME
// (irisgl engine/src/ReferenceTables.h). The laws, each read off the code that shades the raster:
//   (1) A PbrParams LADDER ROUND-TRIPS FIELD BY FIELD into its row as the datablock holds it: albedo, emissive, kS and
//       the normal-map weight exactly; roughness max(r, 1e-4) (OgreMaterials.cpp applyPbr); the metallic workflow's
//       metalness with the shader's dielectric F0 0.04 (800.PixelShader_piece_ps.any:361); SpecularAsFresnel's F0 from
//       the IOR, ((1 - ior) / (1 + ior))^2 with ior >= 1, or from the F0 colour - its RED channel alone unless separate
//       (OgreHlmsPbsDatablock.cpp setFresnel), with metalness 0 (that workflow never lerps); the uv transform as applyPbr
//       resolves it - at the identity the bias IS the offset bit for bit, at 90 degrees the closed form (0.5 - oy,
//       0.5 + ox) with oy, ox the offset less 0.5; the five maps' address modes two bits each; the alpha mode and cutoff.
//   (2) THE TEXTURES are numbered by first use across the materials; a row's bytes name them; an unbound slot reads 0xFF;
//       a bound map is READ (S0 a4 (3)): nothing refused; a Fresnel workflow's separate F0 is the row's bit 10.
//   (3) THE SLOTS: the instance's TLAS slot holds its material row, its tangent lane and its face cull as the raster resolves it
//       (Material -> Back: OgreScene::resolveCull) - Back 0, Front 1, TwoSided 2 above the row's 30 bits; every other
//       slot none.
//   (4) A LIGHT's ROW: intensity = diffuse colour x power scale; the spot packed as HlmsPbs packs it,
//       (1 / (cos(inner / 2) - cos(outer / 2)), cos(outer / 2), falloff); an AREA light read, not refused (S0 a4 (2)):
//       its half axes and its two faces in its row, a point's none.
//   (5) EVERY REFUSAL BY ITS NAME: a scene with one refused feature is refused for that feature alone, and the CONTROL -
//       the default material on a mesh, a shadowed point light - is refused for nothing; light channels refuse only
//       where a light and an object share no bit.
//   (6) THE CONSTANT SKY is the uniform ambient's radiance, sh[0..2] (Scene::setAmbientSh: a uniform environment of
//       radiance L is sh[0..2] = L, the rest zero); none given is black. A sky that is NOT constant - any other
//       coefficient (a band-1 one and a band-2 one each), or a drawn sky or dome - is never refused by the tables (the
//       lead's ruling (5), 2026-12-14: the trace refuses only a path that reaches it, ReferenceRefusal::SkyNotRead)
//       and is marked not constant, its radiance unread; the drawn ATMOSPHERE is marked read (S0 a4 (4)).
// RED ONCE (spikes/photon-s0a/red-once/engine.reference_tables.txt, this text): the cull left out of the slot's word,
// the custom piece's check removed, the sky's coefficient test removed - each red by its own law and nothing else.
// (spikes/photon-s0a3/red-once/engine.reference_tables.txt: the constancy's band-1 test removed - red by (6) alone.)
#include "ReferenceTables.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

using namespace jahshaka::engine;

static int gFailures = 0;
#define CHECK(cond, ...) do { if (cond) { std::printf("ok:   "); std::printf(__VA_ARGS__); std::printf("\n"); } \
    else { std::printf("FAIL: "); std::printf(__VA_ARGS__); std::printf("\n"); ++gFailures; } std::fflush(stdout); } while (0)

static bool same(float a, float b) { return std::memcmp(&a, &b, sizeof a) == 0; }
static bool near(double a, double b) { return std::fabs(a - b) <= 1e-6 * std::max(1.0, std::fabs(b)); }

static size_t countOf(const ReferenceTables &t, ReferenceRefusal r)
{
    size_t n = 0;
    for (const ReferenceRefused &x : t.refusals) n += x.what == r;
    return n;
}

static ReferenceSceneIn oneMaterial(const ReferenceMaterialIn &m)
{
    ReferenceSceneIn s;
    s.materials.push_back(m);
    ReferenceInstanceIn n;
    n.meshHasTangents = true;
    s.instances.push_back(n);
    s.lights.push_back(ReferenceLightIn{});
    return s;
}

/// The scene with ONE feature refused: refused for that name, and for nothing else.
static void refusedAlone(const char *what, const ReferenceSceneIn &s, ReferenceRefusal r)
{
    const ReferenceTables t = buildReferenceTables(s);
    CHECK(countOf(t, r) >= 1 && countOf(t, r) == t.refusals.size(), "(5) %s: refused as \"%s\" alone (%zu refusals)",
          what, referenceRefusalName(r), t.refusals.size());
}

int main()
{
    // ---- (1) THE LADDER --------------------------------------------------------------------------------------------
    {
        ReferenceSceneIn s;
        PbrParams a;   // rung 0: the default (metallic, albedo 0.8, roughness 0.6)
        PbrParams b;   // rung 1: a polished coloured metal
        b.albedo = Colour(0.9f, 0.5f, 0.1f); b.metalness = 1.0f; b.roughness = 0.0f;
        b.emissive = Colour(2.0f, 3.0f, 40.0f); b.specularColour = Colour(0.5f, 0.25f, 1.0f); b.normalMapWeight = 0.4f;
        PbrParams c;   // rung 2: SpecularAsFresnel from an IOR, metalness set (ignored by the workflow)
        c.workflow = PbrParams::Workflow::SpecularAsFresnel; c.ior = 1.33f; c.metalness = 0.7f; c.roughness = 0.35f;
        PbrParams d;   // rung 3: an IOR under 1, clamped to 1: F0 0
        d.workflow = PbrParams::Workflow::SpecularAsFresnel; d.ior = 0.5f;
        PbrParams e;   // rung 4: an F0 colour, scalar
        e.workflow = PbrParams::Workflow::SpecularAsFresnel; e.useFresnelColour = true;
        e.fresnelColour = Colour(0.9f, 0.6f, 0.3f);
        PbrParams f = e;   // rung 5: the same, separate
        f.separateFresnel = true;
        PbrParams g;   // rung 6: the uv transform at the identity's rotation, address modes, cutoff
        g.uvScale[0] = 2.0f; g.uvScale[1] = 3.0f; g.uvOffset[0] = 0.25f; g.uvOffset[1] = -0.5f; g.alphaCutoff = 0.3f;
        g.address[size_t(PbrTextureSlot::Albedo)] = PbrParams::AddressMode::Clamp;
        g.address[size_t(PbrTextureSlot::Emissive)] = PbrParams::AddressMode::Mirror;
        g.address[size_t(PbrTextureSlot::Roughness)] = PbrParams::AddressMode::Border;
        g.address[size_t(PbrTextureSlot::Metalness)] = PbrParams::AddressMode::Wrap;
        g.address[size_t(PbrTextureSlot::Normal)] = PbrParams::AddressMode::Clamp;
        PbrParams h = g;   // rung 7: the same at 90 degrees
        h.uvRotation = 90.0f;
        for (const PbrParams *p : {&a, &b, &c, &d, &e, &f, &g, &h}) {
            ReferenceMaterialIn m;
            m.params = *p;
            s.materials.push_back(m);
        }
        const ReferenceTables t = buildReferenceTables(s);
        CHECK(t.materials.size() == 8 && t.refusals.empty(), "(1) eight rungs, eight rows, nothing refused (%zu, %zu)",
              t.materials.size(), t.refusals.size());
        if (t.materials.size() == 8) {
            for (size_t i = 0; i < 8; ++i) {
                const PbrParams &p = s.materials[i].params;
                const ReferenceMaterialRow &r = t.materials[i];
                CHECK(same(r.albedo[0], p.albedo.r) && same(r.albedo[1], p.albedo.g) && same(r.albedo[2], p.albedo.b) &&
                      same(r.emissive[0], p.emissive.r) && same(r.emissive[1], p.emissive.g) &&
                      same(r.emissive[2], p.emissive.b) && same(r.specular[0], p.specularColour.r) &&
                      same(r.specular[1], p.specularColour.g) && same(r.specular[2], p.specularColour.b) &&
                      same(r.normalMapWeight, p.normalMapWeight) && same(r.alphaCutoff, p.alphaCutoff) &&
                      same(r.roughness, std::max(p.roughness, 1e-4f)),
                      "(1) rung %zu: albedo, emissive, kS, normal weight, cutoff exact; roughness %g", i, r.roughness);
                CHECK(same(r.uvScale[0], p.uvScale[0]) && same(r.uvScale[1], p.uvScale[1]),
                      "(1) rung %zu: the uv scale", i);
                const bool fresnel = p.workflow != PbrParams::Workflow::Metallic;
                CHECK(same(r.metalness, fresnel ? 0.0f : p.metalness) && (((r.bits >> 9) & 1u) == (fresnel ? 1u : 0u)),
                      "(1) rung %zu: metalness %g, the fresnel bit %u", i, r.metalness, (r.bits >> 9) & 1u);
                CHECK((r.bits >> 8 & 1u) == 0u && r.textures == 0xFFFFFFFFu && (r.bits & 0xFFu) == 0xFFu,
                      "(1) rung %zu: opaque, no map", i);
            }
            const ReferenceMaterialRow &ra = t.materials[0], &rb = t.materials[1];
            CHECK(ra.f0[0] == 0.04f && ra.f0[1] == 0.04f && ra.f0[2] == 0.04f && rb.f0[0] == 0.04f,
                  "(1) metallic: the dielectric F0 0.04");
            CHECK(rb.roughness == 1e-4f, "(1) roughness 0 reads the datablock's 1e-4");
            const double fc = (1.0 - 1.33) / (1.0 + 1.33);
            const ReferenceMaterialRow &rc = t.materials[2], &rd = t.materials[3];
            CHECK(near(rc.f0[0], fc * fc) && rc.f0[0] == rc.f0[1] && rc.f0[1] == rc.f0[2],
                  "(1) ior 1.33: F0 %.7f against %.7f", rc.f0[0], fc * fc);
            CHECK(rd.f0[0] == 0.0f && rd.f0[2] == 0.0f, "(1) ior 0.5 clamps to 1: F0 0");
            const ReferenceMaterialRow &re = t.materials[4], &rf = t.materials[5];
            CHECK(re.f0[0] == 0.9f && re.f0[1] == 0.9f && re.f0[2] == 0.9f, "(1) a scalar F0 colour: its red channel (%g %g %g)",
                  re.f0[0], re.f0[1], re.f0[2]);
            CHECK(rf.f0[0] == 0.9f && rf.f0[1] == 0.6f && rf.f0[2] == 0.3f, "(1) a separate F0 colour: per channel");
            const ReferenceMaterialRow &rg = t.materials[6], &rh = t.materials[7];
            CHECK(rg.uvCos == 1.0f && rg.uvSin == 0.0f && same(rg.uvBias[0], 0.25f) && same(rg.uvBias[1], -0.5f),
                  "(1) rotation 0: R = I and the bias is the offset bit for bit (%g, %g)", rg.uvBias[0], rg.uvBias[1]);
            CHECK(near(rh.uvCos, 0.0) && near(rh.uvSin, 1.0) && near(rh.uvBias[0], 0.5 - (-0.5 - 0.5)) &&
                  near(rh.uvBias[1], 0.5 + (0.25 - 0.5)),
                  "(1) rotation 90: R = (0, -1; 1, 0), bias (%g, %g) against (1.5, 0.25)", rh.uvBias[0], rh.uvBias[1]);
            const uint32_t address = rg.bits >> 16;
            CHECK((address & 3u) == 1u && (address >> 2 & 3u) == 2u && (address >> 4 & 3u) == 3u &&
                  (address >> 6 & 3u) == 0u && (address >> 8 & 3u) == 1u,
                  "(1) the five address modes, two bits each (0x%x)", address);
        }
    }
    // ---- (2) THE TEXTURES, (3) THE SLOTS --------------------------------------------------------------------------
    {
        ReferenceSceneIn s;
        ReferenceMaterialIn m0, m1;
        m0.texture[size_t(PbrTextureSlot::Albedo)] = 7;
        m0.texture[size_t(PbrTextureSlot::Normal)] = 9;
        m1.texture[size_t(PbrTextureSlot::Albedo)] = 9;
        m1.texture[size_t(PbrTextureSlot::Emissive)] = 7;
        m1.texture[size_t(PbrTextureSlot::Roughness)] = 11;
        m1.texture[size_t(PbrTextureSlot::Metalness)] = 11;
        s.materials = {m0, m1};
        ReferenceInstanceIn i0, i1, i2, i3;
        i0.slot = 5; i0.material = 1; i0.meshHasTangents = true; i0.cull = FaceCull::TwoSided; i0.tangentOffset = 24;
        i1.slot = 2; i1.material = 0; i1.meshHasTangents = true;   // FaceCull::Material, the default
        i2.slot = 3; i2.material = 0; i2.meshHasTangents = true; i2.cull = FaceCull::Front;
        i3.slot = 0; i3.material = 1; i3.meshHasTangents = true; i3.cull = FaceCull::Back;
        s.instances = {i0, i1, i2, i3};
        const ReferenceTables t = buildReferenceTables(s);
        CHECK(t.textures.size() == 3 && t.textures[0] == 7 && t.textures[1] == 9 && t.textures[2] == 11,
              "(2) three textures numbered by first use (7, 9, 11)");
        CHECK(t.materials.size() == 2 && t.materials[0].textures == 0xFFFFFF00u && (t.materials[0].bits & 0xFFu) == 1u &&
              t.materials[1].textures == 0x02020001u && (t.materials[1].bits & 0xFFu) == 0xFFu,
              "(2) the rows' bytes (0x%08x, 0x%08x)", t.materials.empty() ? 0u : t.materials[0].textures,
              t.materials.size() < 2 ? 0u : t.materials[1].textures);
        CHECK(t.slots.size() == 6 && t.slots[5] == (1u | 2u << 30) && t.slots[2] == 0u && t.slots[3] == (0u | 1u << 30) &&
              t.slots[0] == 1u && t.slots[1] == kReferenceNoRow && t.slots[4] == kReferenceNoRow,
              "(3) slot 5 = row 1 two-sided, slot 2 = row 0 Material read as Back, slot 3 = row 0 front-culled, slot 0 = "
              "row 1 back-culled, the others none (0x%08x 0x%08x 0x%08x 0x%08x)", t.slots.size() > 5 ? t.slots[5] : 0u,
              t.slots.size() > 2 ? t.slots[2] : 0u, t.slots.size() > 3 ? t.slots[3] : 0u, t.slots.empty() ? 0u : t.slots[0]);
        CHECK(t.slotTangents.size() == 6 && t.slotTangents[5] == 24u && t.slotTangents[2] == kReferenceNoRow &&
                  t.slotTangents[1] == kReferenceNoRow,
              "(3) slot 5's tangent lane 24, slot 2's none, an unheld slot none");
        CHECK(t.refusals.empty(), "(2) bound base maps are read: nothing refused (%zu)", t.refusals.size());
        ReferenceMaterialIn f;
        f.params.workflow = PbrParams::Workflow::SpecularAsFresnel;
        f.params.separateFresnel = true;
        const ReferenceTables tf = buildReferenceTables(oneMaterial(f));
        f.params.separateFresnel = false;
        const ReferenceTables tg = buildReferenceTables(oneMaterial(f));
        CHECK(tf.materials.size() == 1 && (tf.materials[0].bits & (1u << 10)) != 0u && tg.materials.size() == 1 &&
                  (tg.materials[0].bits & (1u << 10)) == 0u && (tg.materials[0].bits & (1u << 9)) != 0u,
              "(2) a Fresnel workflow's separate F0 sets bit 10, a scalar one clears it");
    }
    // ---- (4) THE LIGHTS ---------------------------------------------------------------------------------------------
    {
        ReferenceSceneIn s;
        ReferenceLightIn p;
        p.type = LightType::Point; p.position[0] = 1.0f; p.position[1] = 2.0f; p.position[2] = 3.0f;
        p.diffuse = p.specular = Colour(1.0f, 0.5f, 0.25f); p.powerScale = 3.0f * 3.14159265f;
        p.range = 7.0f; p.sourceRadius = 0.05f;
        ReferenceLightIn q;
        q.type = LightType::Spot; q.direction[0] = 0.0f; q.direction[1] = -1.0f; q.direction[2] = 0.0f;
        q.spotInner = 20.0f * 3.14159265f / 180.0f; q.spotOuter = 40.0f * 3.14159265f / 180.0f; q.spotFalloff = 2.0f;
        ReferenceLightIn d;
        d.type = LightType::Directional; d.diffuse = d.specular = Colour(2.0f, 2.0f, 2.0f);
        ReferenceLightIn r;   // an area light: read (S0 a4 (2)), its rectangle and its faces in the row
        r.type = LightType::Area; r.castShadows = false; r.doubleSided = true;
        r.rectHalfX[0] = 0.25f; r.rectHalfX[1] = 0.0f; r.rectHalfY[1] = 0.0f; r.rectHalfY[2] = -0.75f;
        s.lights = {p, q, d, r};
        const ReferenceTables t = buildReferenceTables(s);
        CHECK(t.lights.size() == 4 && t.refusals.empty(), "(4) four lights, four rows, nothing refused (an area light read)");
        if (t.lights.size() == 4) {
            const ReferenceLightRow &a = t.lights[0], &b = t.lights[1], &c = t.lights[2], &e = t.lights[3];
            CHECK(e.type == uint32_t(LightType::Area) && e.rectHalfX[0] == 0.25f && e.rectHalfY[2] == -0.75f &&
                  e.doubleSided == 1.0f && a.doubleSided == 0.0f && a.rectHalfX[0] == 0.0f,
                  "(4) the area light's half axes and its two faces in its row (a point's none)");
            CHECK(a.type == uint32_t(LightType::Point) && a.position[0] == 1.0f && a.position[2] == 3.0f &&
                  a.range == 7.0f && a.sourceRadius == 0.05f && near(a.intensity[0], 3.0 * 3.14159265) &&
                  near(a.intensity[1], 1.5 * 3.14159265) && near(a.intensity[2], 0.75 * 3.14159265) &&
                  a.spot[0] == 0.0f && a.spot[1] == 0.0f,
                  "(4) the point: position, range, source, intensity colour x power (%g %g %g)",
                  a.intensity[0], a.intensity[1], a.intensity[2]);
            const double kDeg = 3.14159265358979 / 180.0;
            const double s0 = 1.0 / (std::cos(10.0 * kDeg) - std::cos(20.0 * kDeg)), s1 = std::cos(20.0 * kDeg);
            CHECK(b.type == uint32_t(LightType::Spot) && b.direction[1] == -1.0f &&
                  std::fabs(b.spot[0] - s0) <= 1e-4 * s0 && near(b.spot[1], s1) && b.spot[2] == 2.0f,
                  "(4) the spot packed as HlmsPbs packs it (%g %g %g) against (%g %g 2)", b.spot[0], b.spot[1], b.spot[2],
                  s0, s1);
            CHECK(c.type == uint32_t(LightType::Directional) && c.intensity[0] == 2.0f, "(4) the directional's irradiance");
        }
    }
    // ---- (5) EVERY REFUSAL BY ITS NAME -----------------------------------------------------------------------------
    {
        const ReferenceTables control = buildReferenceTables(oneMaterial(ReferenceMaterialIn{}));
        CHECK(control.refusals.empty() && control.materials.size() == 1 && control.lights.size() == 1,
              "(5) THE CONTROL: the default material on a mesh under a shadowed point light refuses nothing");
        bool named = true;
        for (unsigned k = 0; k < unsigned(ReferenceRefusal::Count); ++k) {
            const std::string name = referenceRefusalName(ReferenceRefusal(k));
            named = named && name != "?";
            for (unsigned j = 0; j < k; ++j) named = named && name != referenceRefusalName(ReferenceRefusal(j));
        }
        CHECK(named, "(5) %u refusals, each its own name", unsigned(ReferenceRefusal::Count));

        struct Mat { const char *what; ReferenceRefusal r; void (*set)(ReferenceMaterialIn &); };
        const Mat mats[] = {
            {"Blend", ReferenceRefusal::AlphaBlend, [](ReferenceMaterialIn &m) { m.params.alphaMode = PbrAlphaMode::Blend; }},
            {"Glass", ReferenceRefusal::AlphaGlass, [](ReferenceMaterialIn &m) { m.params.alphaMode = PbrAlphaMode::Glass; }},
            {"Additive", ReferenceRefusal::AlphaAdditive,
             [](ReferenceMaterialIn &m) { m.params.alphaMode = PbrAlphaMode::Additive; }},
            {"Modulate", ReferenceRefusal::AlphaModulate,
             [](ReferenceMaterialIn &m) { m.params.alphaMode = PbrAlphaMode::Modulate; }},
            {"Refractive", ReferenceRefusal::AlphaRefractive,
             [](ReferenceMaterialIn &m) { m.params.alphaMode = PbrAlphaMode::Refractive; }},
            {"a cut-out traced opaque", ReferenceRefusal::CutoutTracedOpaque,
             [](ReferenceMaterialIn &m) { m.params.alphaMode = PbrAlphaMode::Cutout; }},
            {"clear coat", ReferenceRefusal::ClearCoat, [](ReferenceMaterialIn &m) { m.params.clearCoat = 0.5f; }},
            {"a detail map", ReferenceRefusal::DetailLayer,
             [](ReferenceMaterialIn &m) { m.texture[size_t(PbrTextureSlot::DetailWeight)] = 3; }},
            {"uv velocity", ReferenceRefusal::UvVelocity, [](ReferenceMaterialIn &m) { m.params.uvVelocity[1] = 0.1f; }},
            {"Specular", ReferenceRefusal::SpecularWorkflow,
             [](ReferenceMaterialIn &m) { m.params.workflow = PbrParams::Workflow::Specular; }},
            {"Unlit", ReferenceRefusal::Unlit, [](ReferenceMaterialIn &m) { m.params.shadingModel = ShadingModel::Unlit; }},
            {"Distortion", ReferenceRefusal::Distortion,
             [](ReferenceMaterialIn &m) { m.params.shadingModel = ShadingModel::Distortion; }},
            {"a reflection cubemap", ReferenceRefusal::ReflectionCubemap,
             [](ReferenceMaterialIn &m) { m.texture[size_t(PbrTextureSlot::Reflection)] = 4; }},
            {"receive shadows off", ReferenceRefusal::ReceiveShadowsOff,
             [](ReferenceMaterialIn &m) { m.params.receiveShadows = false; }},
            {"a custom shader piece", ReferenceRefusal::CustomPiece, [](ReferenceMaterialIn &m) { m.customPiece = true; }},
        };
        for (const Mat &c : mats) {
            ReferenceMaterialIn m;
            c.set(m);
            refusedAlone(c.what, oneMaterial(m), c.r);
        }
        {   // the lightmap flag is read only with an emissive map: inert without one, refused with one (beside the map)
            ReferenceMaterialIn m;
            m.params.emissiveAsLightmap = true;
            CHECK(buildReferenceTables(oneMaterial(m)).refusals.empty(), "(5) emissive-as-lightmap with no map: inert");
            m.texture[size_t(PbrTextureSlot::Emissive)] = 2;
            const ReferenceTables t = buildReferenceTables(oneMaterial(m));
            CHECK(countOf(t, ReferenceRefusal::EmissiveAsLightmap) == 1, "(5) emissive-as-lightmap with a map: \"%s\"",
                  referenceRefusalName(ReferenceRefusal::EmissiveAsLightmap));
        }
        {   // a cut-out on an ALPHA-TESTED instance is read: its row's cut-out bit, nothing refused
            ReferenceMaterialIn m;
            m.params.alphaMode = PbrAlphaMode::Cutout;
            m.params.alphaCutoff = 0.5f;
            ReferenceSceneIn s = oneMaterial(m);
            s.instances[0].alphaTested = true;
            const ReferenceTables t = buildReferenceTables(s);
            CHECK(t.refusals.empty() && t.materials.size() == 1 && (t.materials[0].bits & (1u << 8)) != 0u &&
                      t.materials[0].alphaCutoff == 0.5f,
                  "(5) a cut-out on an alpha-tested instance: read, its bit and cutoff in its row");
        }
        {   // a normal map on a mesh without tangents
            ReferenceMaterialIn m;
            m.texture[size_t(PbrTextureSlot::Normal)] = 2;
            ReferenceSceneIn s = oneMaterial(m);
            s.instances[0].meshHasTangents = false;
            const ReferenceTables t = buildReferenceTables(s);
            CHECK(countOf(t, ReferenceRefusal::NormalMapWithoutTangents) == 1 && t.refusals.size() == 1,
                  "(5) \"%s\"", referenceRefusalName(ReferenceRefusal::NormalMapWithoutTangents));
        }
        {   // 33 distinct textures
            ReferenceSceneIn s;
            for (uint32_t k = 0; k < 33; ++k) {
                ReferenceMaterialIn m;
                m.texture[size_t(PbrTextureSlot::Albedo)] = 100 + k;
                s.materials.push_back(m);
            }
            const ReferenceTables t = buildReferenceTables(s);
            CHECK(countOf(t, ReferenceRefusal::TooManyTextures) == 1 && (t.materials.back().textures & 0xFFu) == 0xFFu &&
                  (t.materials[31].textures & 0xFFu) == 31u,
                  "(5) \"%s\": the 33rd has no binding", referenceRefusalName(ReferenceRefusal::TooManyTextures));
        }
        struct Lit { const char *what; ReferenceRefusal r; void (*set)(ReferenceLightIn &); };
        const Lit lits[] = {
            {"an IES profile", ReferenceRefusal::IesProfile, [](ReferenceLightIn &l) { l.profile = true; }},
            {"a specular colour", ReferenceRefusal::LightSpecularColour,
             [](ReferenceLightIn &l) { l.specular = Colour(1.0f, 0.9f, 1.0f); }},
            {"no shadow", ReferenceRefusal::LightCastsNoShadow, [](ReferenceLightIn &l) { l.castShadows = false; }},
            {"a light's channel", ReferenceRefusal::LightChannels, [](ReferenceLightIn &l) { l.lightMask = 0u; }},
        };
        for (const Lit &c : lits) {
            ReferenceSceneIn s = oneMaterial(ReferenceMaterialIn{});
            c.set(s.lights[0]);
            refusedAlone(c.what, s, c.r);
        }
        {
            ReferenceSceneIn s = oneMaterial(ReferenceMaterialIn{});
            s.instances[0].castShadows = false;
            refusedAlone("an object that casts no shadow", s, ReferenceRefusal::ObjectCastsNoShadow);
        }
        {
            ReferenceSceneIn s = oneMaterial(ReferenceMaterialIn{});
            s.instances[0].traced = false;
            refusedAlone("an object drawn but not traced (a backdrop)", s, ReferenceRefusal::DrawnNotTraced);
        }
        {   // channels: refused only where a light and an object share no bit
            ReferenceSceneIn s = oneMaterial(ReferenceMaterialIn{});
            s.lights[0].lightMask = 0x3u;
            s.instances[0].lightMask = 0x2u;
            CHECK(buildReferenceTables(s).refusals.empty(), "(5) channels sharing a bit: nothing refused");
            s.instances[0].lightMask = 0x4u;
            refusedAlone("an object's channel", s, ReferenceRefusal::LightChannels);
        }
        {
            ReferenceSceneIn s = oneMaterial(ReferenceMaterialIn{});
            s.lights.assign(65, ReferenceLightIn{});
            refusedAlone("65 lights", s, ReferenceRefusal::TooManyLights);
            s.lights.resize(64);
            CHECK(buildReferenceTables(s).refusals.empty(), "(5) 64 lights: nothing refused");
        }
        {
            ReferenceSceneIn s = oneMaterial(ReferenceMaterialIn{});
            s.fog = true;
            refusedAlone("fog", s, ReferenceRefusal::Fog);
            s.fog = false; s.particles = true;
            refusedAlone("particles", s, ReferenceRefusal::Particles);
            s.particles = false; s.billboards = true;
            refusedAlone("billboards", s, ReferenceRefusal::Billboards);
            s.billboards = false; s.decals = true;
            refusedAlone("decals", s, ReferenceRefusal::Decals);
        }
    }
    // ---- (6) THE CONSTANT SKY ---------------------------------------------------------------------------------------
    {
        ReferenceSceneIn s = oneMaterial(ReferenceMaterialIn{});
        const ReferenceTables black = buildReferenceTables(s);
        CHECK(black.sky[0] == 0.0f && black.sky[1] == 0.0f && black.sky[2] == 0.0f && black.skyConstant &&
                  !black.skyDrawn && black.refusals.empty(),
              "(6) no ambient given: a constant black sky, nothing refused");
        s.ambientSh[0] = 0.5f; s.ambientSh[1] = 0.25f; s.ambientSh[2] = 1.5f;
        const ReferenceTables flat = buildReferenceTables(s);
        CHECK(flat.sky[0] == 0.5f && flat.sky[1] == 0.25f && flat.sky[2] == 1.5f && flat.skyConstant &&
                  flat.refusals.empty(),
              "(6) a uniform ambient: a constant sky, its sh[0..2] (%g %g %g)", flat.sky[0], flat.sky[1], flat.sky[2]);
        // NOT CONSTANT, never refused here: a band-1 term (y, red), a band-2 term (x^2 - y^2, blue), a drawn sky
        const auto notConstant = [&](const char *what, const ReferenceSceneIn &in, bool drawn) {
            const ReferenceTables t = buildReferenceTables(in);
            CHECK(!t.skyConstant && t.skyDrawn == drawn && t.sky[0] == 0.0f && t.sky[1] == 0.0f && t.sky[2] == 0.0f &&
                      t.refusals.empty(),
                  "(6) %s: not constant (drawn %d), its radiance unread, nothing refused (%zu refusals)", what,
                  int(t.skyDrawn), t.refusals.size());
        };
        ReferenceSceneIn band1 = s;
        band1.ambientSh[3] = 0.01f;
        notConstant("an ambient with a band-1 term", band1, false);
        ReferenceSceneIn band2 = s;
        band2.ambientSh[26] = 0.01f;
        notConstant("an ambient with a band-2 term", band2, false);
        ReferenceSceneIn drawn = s;
        drawn.skyDrawn = true;
        notConstant("a drawn sky over a uniform ambient", drawn, true);
        // the drawn ATMOSPHERE is read (S0 a4 (4)); the flag alone, with no sky drawn, reads nothing
        ReferenceSceneIn air = drawn;
        air.skyAtmosphere = true;
        const ReferenceTables ta = buildReferenceTables(air);
        ReferenceSceneIn bare = s;
        bare.skyAtmosphere = true;
        const ReferenceTables tb = buildReferenceTables(bare);
        CHECK(ta.skyAtmosphere && !ta.skyConstant && ta.refusals.empty() && !tb.skyAtmosphere && tb.skyConstant,
              "(6) a drawn atmosphere is marked read; the flag with no sky drawn reads nothing");
    }

    if (gFailures) std::printf("\nengine.reference_tables: FAILED (%d)\n", gFailures);
    else std::printf("\nengine.reference_tables: PASSED\n");
    return gFailures ? 1 : 0;
}
