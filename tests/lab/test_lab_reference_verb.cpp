// lab.reference_verb (PHOTON-REBUILD S0 a5; the lead repo's SPECS/team/architect/DESIGN-photon-S0.md § 5 row a5) - THE
// REFEREE's VERB HOLDS ITS GUARDS. The lab's `reference` lines (labcommands.cpp parses them, labreference.cpp runs them,
// both compiled in) against an engine fixture: the furnace of tests/engine/test_engine_reference.cpp (a sealed box of
// albedo 0.5 emitting 0.25, seen from inside) with a point lamp inside it, a 64 x 64 offscreen view. Each law exact:
//   camera     - View::referenceCamera is the pinhole the view drew with: a camera at the origin looking down -Z, 90
//                degrees, square: x = (1, 0, 0), y = (0, 1, 0), z = (0, 0, -1), origin 0 - each within 1e-5 (the float
//                projection's arithmetic; tan 45 = 1).
//   take       - `reference take furnace se 1 cap 512` converges (99 % of the pure pixels at one code: a path's sd
//                ~0.42 - a3's measure - against a code of ~0.006 at 0.5 needs ~5,000 paths, the look at 128 batches of
//                64) and stores the take.
//   self       - `reference compare furnace whole self`, the take against ITSELF: d = 0 at every pixel, so BIAS is 0 % and
//                OUTSIDE 0 % EXACTLY, each channel, and the keys agree (the live key rebuilt equals the stored one: THE
//                CONTROL - the key is not a value that differs every time). The lamp's 1 cm sphere is met by ~0.3 BRDF
//                draws a pixel: UNDER THE HIT-COUNT FLOOR (referencelaw.h), so OUTSIDE is refused by that name and
//                every law judged holds (PHOTON-S0R).
//   term       - `reference compare furnace direct_d`: the engine has no picture of a direct term alone (its picture of
//                a term is its own term view: whole, indirect_d the Diffuse view, indirect_s the Reflections view) -
//                REFUSED by name (PHOTON-S0S).
//   environment- the take's header with another driver (`elsewhere`), compared: REFUSED by name ("another
//                environment": a take is the truth of the driver and card it was traced on; PHOTON-S0S).
//   unconverged- `reference take tight se 0.01 cap 32` - 0.01 codes needs ~2,500 x 50^2 paths a pixel, 32 batches give
//                2,048: REFUSED by name ("unconverged"), and no file stored.
//   stale      - the lamp moved 0.3 m (one frame drawn), `reference compare furnace whole self`: the light rows moved,
//                so the key: REFUSED by name ("stale key"), never judged.
//   sky        - THE KEY HOLDS THE SKY THE KERNEL READS (S0 a4's atmosphere and sun disc colour, merged with a5's key):
//                the atmosphere over the sealed furnace, `reference take sky`, then `compare sky whole self` judged (the
//                control: its constants and its sky-view table's texels the same frame to frame); its brightness 1 -> 2
//                (the sky pass's radiance scale) and the same comparison REFUSED by name ("stale key"). Red once
//                (spikes/photon-s0v/red-once/lab.reference_verb.sky.txt): the atmosphere's constants and table out of
//                the key - the stale comparison judged.
// The LAW lines (ref.furnace.whole.<r|g|b>.*) print to stdout, so the gate's record keeps them.
// RED ONCE (the lead repo's spikes/photon-s0v/red-once/lab.reference_verb.txt): one scratch arm removes the three guards
// at once - the live key taken as the stored one, the unconverged take stored, the self comparison's take the even half -
// and stale, unconverged and self each FAIL.
#include "jahshaka/engine/Engine.h"
#include "jahshaka/engine/Lights.h"
#include "jahshaka/engine/Reference.h"
#include "jahshaka/engine/Sky.h"
#include "../support/enginetesthelpers.h"
#include "labcommands.h"
#include "labreference.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

using namespace jahshaka::engine;

static int gFailures = 0;
#define CHECK(cond, ...) do { if (cond) { std::printf("ok:   "); std::printf(__VA_ARGS__); std::printf("\n"); } \
    else { std::printf("FAIL: "); std::printf(__VA_ARGS__); std::printf("\n"); ++gFailures; } std::fflush(stdout); } while (0)

namespace {

void slab(Scene *s, MaterialId mat, const Vec3 &pos, const Vec3 &scale)
{
    const NodeId node = s->createNode();
    const MeshId mesh = s->createMesh(enginetest::unitCubeMesh());
    s->attachMesh(node, mesh, mat);
    s->setNodeTransform(node, pos, Quat(), scale);
}

lab::ReferenceOutcome run(const lab::ReferenceContext &ctx, const std::string &line)
{
    lab::Command c;
    std::string err;
    if (!lab::parse(line, c, err)) {
        std::printf("FAIL: '%s' does not parse: %s\n", line.c_str(), err.c_str());
        ++gFailures;
        return lab::ReferenceOutcome{true, "parse", false};
    }
    lab::ReferenceCommand rc;
    lab::parseReference(c.args, rc, err);
    std::printf("LAB LINE %s\n", line.c_str());
    return lab::runReference(ctx, rc);
}

}   // namespace

int main(int argc, char **argv)
{
    if (argc < 2) { std::printf("FAIL: usage: test_lab_reference_verb <work dir>\n"); return 1; }
    const std::string dir = std::string(argv[1]) + "/reference";
    std::filesystem::remove_all(dir);
    std::string err;
    auto engine = Engine::create(enginetest::testEngineConfig("test-lab-reference-verb-ogre.log"), err);
    if (!engine) { std::printf("FAIL: engine create: %s\n", err.c_str()); return 1; }
    Engine *e = engine.get();
    View *view = e->createOffscreenView("reference_verb", 64, 64, Colour(0, 0, 0), OffscreenContract::Live);
    Scene *scene = e->createScene("reference_verb");
    view->setScene(scene);
    scene->setAmbient(Colour(0, 0, 0), Colour(0, 0, 0));   // a constant black sky
    CameraDesc cam;
    cam.position = Vec3(0.0f, 0.0f, 0.0f);
    cam.fovDegrees = 90.0f;
    view->setCamera(cam);
    enginetest::frames(e, 1);
    if (!enginetest::requireRays(e, "the reference traces the scene's own structure")) return 1;

    PbrParams wall;
    wall.albedo = Colour(0.5f, 0.5f, 0.5f);
    wall.metalness = 0.0f;
    wall.roughness = 1.0f;
    wall.specularColour = Colour(0.0f, 0.0f, 0.0f);   // kS 0: Lambert exactly
    wall.emissive = Colour(0.25f, 0.25f, 0.25f);
    const MaterialId mat = scene->createPbrMaterial(wall);
    slab(scene, mat, Vec3{0.0f, -1.1f, 0.0f}, Vec3{2.4f, 0.2f, 2.4f});
    slab(scene, mat, Vec3{0.0f, 1.1f, 0.0f}, Vec3{2.4f, 0.2f, 2.4f});
    slab(scene, mat, Vec3{-1.1f, 0.0f, 0.0f}, Vec3{0.2f, 2.4f, 2.4f});
    slab(scene, mat, Vec3{1.1f, 0.0f, 0.0f}, Vec3{0.2f, 2.4f, 2.4f});
    slab(scene, mat, Vec3{0.0f, 0.0f, -1.1f}, Vec3{2.4f, 2.4f, 0.2f});
    slab(scene, mat, Vec3{0.0f, 0.0f, 1.1f}, Vec3{2.4f, 2.4f, 0.2f});
    const NodeId lamp = scene->createNode();
    scene->setNodeTransform(lamp, Vec3{0.3f, 0.5f, -0.4f}, Quat(), Vec3{1, 1, 1});
    LightDesc l;
    l.type = LightType::Point;
    l.intensity = 0.5f;
    l.range = 10.0f;
    l.sourceRadius = 0.01f;
    l.castShadows = true;
    if (!scene->setLight(lamp, l)) { std::printf("FAIL: setLight\n"); return 1; }
    enginetest::frames(e, 2);   // the structure is built in a frame

    // camera: the view's pinhole
    ReferenceCamera rc;
    const bool camOk = view->referenceCamera(rc);
    const float want[4][3] = { { 0, 0, 0 }, { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, -1 } };
    const float *got[4] = { rc.origin, rc.x, rc.y, rc.z };
    double worst = 0.0;
    for (int v = 0; v < 4; ++v)
        for (int k = 0; k < 3; ++k) worst = std::max(worst, std::fabs(double(got[v][k]) - double(want[v][k])));
    std::printf("LAW lab.reference_verb.camera %.3g x <= 1e-05\n", worst);
    CHECK(camOk && worst <= 1e-5, "camera: View::referenceCamera is the drawn pinhole, the worst component off by %.3g (%s)",
          worst, camOk ? "" : e->lastError().c_str());

    lab::ReferenceContext ctx;
    ctx.engine = e;
    ctx.scene = scene;
    ctx.view = view;
    ctx.width = ctx.height = 64;
    ctx.dir = dir;
    ctx.frames = [e](int n) { enginetest::frames(e, n); };

    // take
    const lab::ReferenceOutcome taken = run(ctx, "reference take furnace se 1 cap 512");
    CHECK(!taken.refused && std::filesystem::exists(dir + "/furnace.jref"), "take: converged and stored (%s)",
          taken.why.c_str());
    // self: the take against itself, the keys agreeing (the control)
    const lab::ReferenceOutcome self = run(ctx, "reference compare furnace whole self");
    CHECK(!self.refused, "self: the live key equals the stored one - judged, not refused (%s)", self.why.c_str());
    // (the fixture's 1 cm lamp: its BRDF hits ~0.3 a pixel are UNDER THE HIT-COUNT FLOOR - OUTSIDE is refused by that
    // name, never judged, and every law judged holds; PHOTON-S0R)
    CHECK(!self.refused && self.bias == 0.0 && self.outside == 0.0 && self.laws &&
              (self.outsideWhy.empty() || self.outsideWhy == "lamp hits under the floor"),
          "self: bias %.6g %% and outside %.6g %% exactly 0, every judged law held (OUTSIDE: %s)", self.bias, self.outside,
          self.outsideWhy.empty() ? "judged" : self.outsideWhy.c_str());
    // term: the engine has no picture of a direct term alone - refused by name before any take of the view
    const lab::ReferenceOutcome direct = run(ctx, "reference compare furnace direct_d");
    CHECK(direct.refused && direct.why.find("no picture of direct_d") != std::string::npos,
          "term: direct_d has no engine picture of its own, refused by name (%s)", direct.why.c_str());
    // environment: the same take with another driver in its header, compared - refused by name, never judged
    {
        std::ifstream in(dir + "/furnace.jref", std::ios::binary);
        std::string bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        const size_t at = bytes.find("\ndriver ");
        const size_t end = at == std::string::npos ? at : bytes.find('\n', at + 1);
        if (end != std::string::npos) bytes.replace(at, end - at, "\ndriver another-driver");
        std::ofstream(dir + "/elsewhere.jref", std::ios::binary | std::ios::trunc) << bytes;
        const lab::ReferenceOutcome other = run(ctx, "reference compare elsewhere whole self");
        CHECK(end != std::string::npos && other.refused && other.why.find("another environment") != std::string::npos,
              "environment: a take of another driver refused by name (%s)", other.why.c_str());
    }
    // unconverged
    const lab::ReferenceOutcome tight = run(ctx, "reference take tight se 0.01 cap 32");
    CHECK(tight.refused && tight.why.find("unconverged") != std::string::npos && !std::filesystem::exists(dir + "/tight.jref"),
          "unconverged: refused by name and not stored (%s)", tight.why.c_str());
    // stale: one light moved
    scene->setNodeTransform(lamp, Vec3{0.3f, 0.5f, -0.1f}, Quat(), Vec3{1, 1, 1});
    enginetest::frames(e, 1);
    const lab::ReferenceOutcome stale = run(ctx, "reference compare furnace whole self");
    CHECK(stale.refused && stale.why == "stale key", "stale: the lamp moved, the comparison refused by name (%s)",
          stale.why.c_str());

    // sky: the atmosphere over the sealed furnace (no path reaches it, so the take stands), taken; the take against
    // itself (THE CONTROL: the atmosphere's key - its constants and its sky-view table's texels - holds from frame to
    // frame); then the sky's one constant moved, its brightness 1 -> 2, and the same comparison
    SkyDesc sky;
    sky.mode = SkyMode::Atmosphere;
    CHECK(scene->setSky(sky), "sky: an atmosphere over the furnace (%s)", e->lastError().c_str());
    enginetest::frames(e, 4);   // (the atmosphere's tables are made by a frame's jobs)
    const lab::ReferenceOutcome skyTaken = run(ctx, "reference take sky se 1 cap 512");
    CHECK(!skyTaken.refused && std::filesystem::exists(dir + "/sky.jref"), "sky: converged and stored (%s)",
          skyTaken.why.c_str());
    enginetest::frames(e, 2);   // (the control's frames: the key is read again two frames on)
    const lab::ReferenceOutcome skySelf = run(ctx, "reference compare sky whole self");
    CHECK(!skySelf.refused, "sky: the atmosphere's key holds from frame to frame - judged, not refused (%s)",
          skySelf.why.c_str());
    sky.atmosphere.skyBrightness = 2.0f;
    CHECK(scene->setSky(sky), "sky: the atmosphere's brightness 2 (%s)", e->lastError().c_str());
    enginetest::frames(e, 4);
    const lab::ReferenceOutcome skyStale = run(ctx, "reference compare sky whole self");
    CHECK(skyStale.refused && skyStale.why == "stale key",
          "sky: the atmosphere's brightness moved, the comparison refused by name (%s)", skyStale.why.c_str());

    std::printf("%s\n", gFailures ?("lab.reference_verb: FAILED (" + std::to_string(gFailures) + ")").c_str()
                                  : "lab.reference_verb: PASSED");
    return gFailures ? 1 : 0;
}
