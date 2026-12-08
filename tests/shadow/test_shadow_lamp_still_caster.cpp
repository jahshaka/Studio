// shadow.lamp_still_caster (LAMP-SHADOW-1) - A STILL CASTER PRESENT FROM THE FIRST FRAME CASTS ITS POINT LAMP's SHADOW.
// A point lamp's map is CACHED (OgreLights.cpp cacheableLamp): it is drawn once after the clear-strategy flip and kept
// while nothing in the lamp's reach changes, so a caster that is there from boot and never edited is in the map only if
// that one render drew it. shadow.pane_lamp reaches its casters through material edits (each one re-dirties the map);
// this row reads the case it never reads - the flat-mirror env's torus (spikes/flat-mirror-1/s5/LAMP-SHADOW-VERIFY.md:
// the floor under it lit through the raster's shadow, M1: still lit after the lamp moved).
//
// THE FIXTURE: shadow.pane_lamp's black world (no sky, no ambient, GI off, ssr 0: the direct light and the shadow maps
// alone) - a floor slab (8 x 8 m, top at y 0, albedo 0.5, roughness 1) and a point lamp of intensity 8 and range 20 at
// (0, 3, 0), casting by default. Two casters, each BAKED by the product's own bake (tests/atom/cluster_fixtures: the
// cluster DAG and the level table an import stores - what a user's mesh is) and placed at scale 1, present from the
// first frame and never edited: a 0.6 m box at (0, 1.5, 0), and the flat-mirror env's torus (src/lab/envs/flat_mirror.cpp
// torus(): major 0.4, minor 0.12, 48 x 24, its ring in the xy plane) at (0, 1.8, -1). The eye low at the side, under
// both casters, so it sees the floor beneath them without looking through either.
//
// THE LAWS, from the HDR readback (linear radiance before any grade; the brightest channel), past the flip's debounce
// and the map's one render (two settles, then two equal reads):
//   (1) THE BOX's UMBRA: the floor around (0, 0, 0), +-0.15 m (every lamp-to-floor segment there crosses the box: the
//       box spans y 1.2..1.8, so a segment ending 0.15 m out passes x <= 0.09 at y 1.2), reads 0 within one code at the
//       control's level (shadow.pane_lamp's oneCodeAt: the display's sRGB code width there) - every point, not a mean.
//   (2) THE TORUS's UMBRA: the floor around (0, 0, -1.875), +-0.1 m, the same bar. (0, 0, -1.875) is where the segment
//       from the lamp through the tube's lowest centre, (0, 1.4, -1), meets the floor: t = 3 / 1.6; every segment ending
//       within 0.2 m of it crosses the polygonal tube (its inscribed radius 0.12 cos(pi/24) cos(pi/48), sampled 4000
//       steps a segment: spikes/lamp-shadow-1/torus_umbra.py), so +-0.1 keeps a 0.1 m margin for the map's filter.
//   CONTROL (a zero is no proof): the lit floor at (1.5, 0, 0), whose segment to the lamp meets neither caster, reads
//   its CLOSED FORM within one code. d = sqrt(1.5^2 + 3^2) = 3.3541, mu_l = 3 / d = 0.8944, the window
//   W = saturate(1 - (d / 20)^4)^2 = 0.99842 (lightfalloff.h, the one falloff). A light of intensity I lights a facing
//   Lambert surface of albedo rho to rho I at 1 m (powerScale = I pi, the diffuse / pi: DOCS/traps/engine/
//   scene-lights-and-shadows.md), so its Lambert part is rho I mu_l W / d^2 = 0.5 x 8 x 0.8944 x 0.99842 / 11.25 =
//   0.3175. THE PIXEL's lobe is BRDF_Default's - the coupled diffuse (Form B: g = (1 - Es(mu_l)) (1 - Es(mu_v)) /
//   (1 - Es-bar), relative to rho / pi) plus the GGX specular toward the eye (F0 0.04, roughness 1) - so the bar is
//   pi I W / d^2 x mu_l x (rho / pi x g + jahSpecularLobe), the SHIPPED text compiled as C++ (tests/support/lobe_energy.h,
//   lobe_picture's direct term); both printed.
// RED BEFORE LAMP-SHADOW-1's FIX: (see the report, spikes/lamp-shadow-1/REPORT.md; the red run kept in red-once/).
// PRINTED (the caster cut's own record of the point map's faces, AtomDrawStatus::casterPerMap; the route split): what
// each cube face drew - the row's diagnosis, not a law.
// A fixture (the engine alone, one small offscreen view). Counted in frames.
#include "jahshaka/engine/Atom.h"
#include "jahshaka/engine/Engine.h"
#include "jahshaka/engine/GiParams.h"
#include "jahshaka/engine/Published.h"
#include "jahshaka/engine/Stats.h"
#include "jahshaka/engine/Materials.h"
#include "jahshaka/engine/Mesh.h"
#include "jahshaka/engine/Pictures.h"
#include "../atom/cluster_fixtures.h"
#include "../support/enginetesthelpers.h"
#include "../support/lightfalloff.h"
#include "../support/lobe_energy.h"

#include <QCoreApplication>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
using namespace jahshaka::engine;

namespace {
int g_fail = 0;
void check(bool ok, const char *what)
{
    std::printf("%s %s\n", ok ? "  ok  " : "  FAIL", what);
    std::fflush(stdout);
    if (!ok) ++g_fail;
}
// where a world point lands in a picture from `eye` looking at `at` (testCameraDescLookAt's basis: 45 degrees vertical,
// the view's square aspect; top-left origin) - shadow.pane_lamp's
bool toPixel(const Vec3 &eye, const Vec3 &at, const Vec3 &w, unsigned W, unsigned H, int &px, int &py)
{
    double f[3] = { at.x - eye.x, at.y - eye.y, at.z - eye.z };
    const double fl = std::sqrt(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]);
    for (double &c : f) c /= fl;
    double r[3] = { -f[2], 0.0, f[0] };
    const double rl = std::sqrt(r[0] * r[0] + r[2] * r[2]);
    r[0] /= rl; r[2] /= rl;
    const double u[3] = { r[1] * f[2] - r[2] * f[1], r[2] * f[0] - r[0] * f[2], r[0] * f[1] - r[1] * f[0] };
    const double d[3] = { w.x - eye.x, w.y - eye.y, w.z - eye.z };
    const double xc = d[0] * r[0] + d[1] * r[1] + d[2] * r[2], yc = d[0] * u[0] + d[1] * u[1] + d[2] * u[2],
                 zc = d[0] * f[0] + d[1] * f[1] + d[2] * f[2];
    if (!(zc > 0.0)) return false;
    const double t = std::tan(0.5 * 45.0 * 3.14159265358979 / 180.0), aspect = double(W) / double(H);
    px = int(std::floor((0.5 + 0.5 * xc / (zc * t * aspect)) * W));
    py = int(std::floor((0.5 - 0.5 * yc / (zc * t)) * H));
    return px >= 0 && py >= 0 && px < int(W) && py < int(H);
}
double srgbEncode(double L) { return L <= 0.0031308 ? 12.92 * L : 1.055 * std::pow(L, 1.0 / 2.4) - 0.055; }
double srgbDecode(double v) { return v <= 0.04045 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4); }
double oneCodeAt(double L)
{
    const double code = std::min(std::floor(srgbEncode(std::max(L, 0.0)) * 255.0), 254.0);
    return srgbDecode((code + 1.0) / 255.0) - srgbDecode(code / 255.0);
}
// the flat-mirror env's torus (src/lab/envs/flat_mirror.cpp torus()), the same arrays
void torusArrays(std::vector<float> &p, std::vector<float> &n, std::vector<float> &uv, std::vector<unsigned> &idx,
                 float major, float minor, unsigned nu, unsigned nv)
{
    const float twoPi = 6.28318531f;
    for (unsigned i = 0; i <= nu; ++i) {
        const float u = twoPi * float(i % nu) / float(nu);
        const float cu = std::cos(u), su = std::sin(u);
        for (unsigned j = 0; j <= nv; ++j) {
            const float v = twoPi * float(j % nv) / float(nv);
            const float cv = std::cos(v), sv = std::sin(v);
            p.insert(p.end(), { (major + minor * cv) * cu, (major + minor * cv) * su, minor * sv });
            n.insert(n.end(), { cv * cu, cv * su, sv });
            uv.insert(uv.end(), { float(i) / float(nu), float(j) / float(nv) });
        }
    }
    const unsigned row = nv + 1;
    for (unsigned i = 0; i < nu; ++i)
        for (unsigned j = 0; j < nv; ++j) {
            const unsigned k00 = i * row + j, k10 = (i + 1) * row + j, k11 = (i + 1) * row + j + 1, k01 = i * row + j + 1;
            idx.insert(idx.end(), { k00, k10, k11, k00, k11, k01 });
        }
}
}   // namespace

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    // THE CASTERS, baked by the product's bake
    clusterfix::Fixture boxFix, torusFix;
    {
        const MeshData cube = enginetest::unitCubeMesh();
        std::vector<float> p = cube.positions;
        for (float &c : p) c *= 0.6f;
        std::vector<float> tp, tn, tuv;
        std::vector<unsigned> ti;
        torusArrays(tp, tn, tuv, ti, 0.4f, 0.12f, 48u, 24u);
        if (!clusterfix::bake(boxFix, clusterfix::meshFromArrays(p, cube.normals, {}, cube.indices), "box") ||
            !clusterfix::bake(torusFix, clusterfix::meshFromArrays(tp, tn, tuv, ti), "torus")) {
            std::printf("FAIL: the bake\nshadow.lamp_still_caster: FAILED (1)\n");
            return 1;
        }
        std::printf("the casters baked: the box %zu triangles, %zu clusters, %zu groups; the torus %zu triangles, %zu "
                    "clusters, %zu groups\n", boxFix.triangles, boxFix.data.clusters.size(),
                    boxFix.data.clusterGroups.size(), torusFix.triangles, torusFix.data.clusters.size(),
                    torusFix.data.clusterGroups.size());
    }

    std::string err;
    auto engine = Engine::create(enginetest::testEngineConfig("test-shadow-lamp-still-caster-ogre.log"), err);
    if (!engine) { std::printf("FAIL: engine: %s\nshadow.lamp_still_caster: FAILED (1)\n", err.c_str()); return 1; }
    Engine *e = engine.get();
    int frames = 1;
    const auto run = [&](int n) { enginetest::frames(e, n); frames += n; };
    View *view = e->createOffscreenView("lamp_still", 256, 256, Colour(0, 0, 0), OffscreenContract::StillPicture);
    Scene *scene = e->createScene("lamp_still");
    if (!view || !scene) { std::printf("FAIL: view/scene\nshadow.lamp_still_caster: FAILED (1)\n"); return 1; }
    view->setScene(scene);
    view->setShadows(true);
    {
        PostFxDesc fx;
        fx.allowOffscreen = true;
        fx.hdrReadback = true;
        fx.ssr = 1;   // MEASURING ARM: the chain on (the gather runs)
        view->setPostFx(fx);
    }
    PbrParams matte;
    matte.albedo = Colour(0.5f, 0.5f, 0.5f);
    matte.roughness = 1.0f;
    const MaterialId floorMat = scene->createPbrMaterial(matte);
    PbrParams casterP;   // the flat-mirror torus's material: a polished metal (no caster-relevant property)
    casterP.albedo = Colour(0.95f, 0.75f, 0.35f);
    casterP.metalness = 1.0f;
    casterP.roughness = 0.15f;
    const MaterialId casterMat = scene->createPbrMaterial(casterP);
    const auto place = [&](const MeshData &d, MaterialId mat, const Vec3 &at, const Vec3 &scale) -> NodeId {
        const NodeId node = scene->createNode();
        const MeshId mesh = scene->createMesh(d);
        if (!node || !mesh || !mat || !scene->attachMesh(node, mesh, mat)) return 0;
        enginetest::poseRegistry()[scene][node] = enginetest::NodePose{};
        enginetest::setNodePosition(scene, node, at);
        enginetest::setNodeScale(scene, node, scale);
        return node;
    };
    if (!place(enginetest::unitCubeMesh(), floorMat, Vec3(0.0f, -0.1f, 0.0f), Vec3(8.0f, 0.2f, 8.0f)) ||
        !place(boxFix.data, casterMat, Vec3(0.0f, 1.5f, 0.0f), Vec3(1, 1, 1)) ||
        !place(torusFix.data, casterMat, Vec3(0.0f, 1.8f, -1.0f), Vec3(1, 1, 1))) {
        std::printf("FAIL: the floor and the casters\nshadow.lamp_still_caster: FAILED (1)\n");
        return 1;
    }
    float sh[27] = { 0 };   // no sky, no ambient
    scene->setAmbientSh(sh);
    // MEASURING ARM (LAMP-SHADOW-1, reverted by the next commit): THE GI ON (the env's routes: the gather, the cards, the
    // store), no sun
    GiParams giOn;
    giOn.mode = GiMode::Vct;
    giOn.quality = GiQuality::High;
    giOn.ddgi = GiToggle::Off;
    giOn.cards = true;
    giOn.bounces = true;
    std::printf("ARM: the GI on (%s)\n", scene->setGlobalIllumination(giOn) ? "built" : "FAILED");
    // ...and the casting SUN again (made before the lamp, shining up: it lights no floor point the row reads)
    std::printf("ARM: a casting sun before the lamp (%s)\n",
                enginetest::addDirectionalLight(scene, Vec3(0.1f, 1.0f, 0.05f), 3.0f) ? "made" : "FAILED");
    const Vec3 lampAt(0.0f, 3.0f, 0.0f);
    const NodeId lamp = scene->createNode();
    scene->setNodeTransform(lamp, lampAt, Quat(), Vec3(1, 1, 1));
    LightDesc ld;
    ld.type = LightType::Point;
    ld.colour = Colour(1, 1, 1);
    ld.intensity = 8.0f;
    ld.range = 20.0f;
    ld.castShadows = true;
    if (!scene->setLight(lamp, ld)) { std::printf("FAIL: the lamp\nshadow.lamp_still_caster: FAILED (1)\n"); return 1; }
    const Vec3 eye(3.6f, 0.6f, 1.6f), at(0.4f, 0.0f, -0.7f);
    enginetest::testCameraLookAt(view, eye, at);

    // the brightest channel at a floor point; the largest over a square (every point of an umbra must read 0)
    ImageF img;
    const auto pixel = [&](float x, float z, double &v) {
        int px, py;
        if (!toPixel(eye, at, Vec3(x, 0.0f, z), img.width, img.height, px, py)) return false;
        const Colour c = img.at(unsigned(px), unsigned(py));
        v = std::max(c.r, std::max(c.g, c.b));
        return true;
    };
    const auto squareMax = [&](float cx, float cz, float half, double &worst) {
        worst = 0.0;
        for (float x = cx - half; x <= cx + half + 1e-4f; x += 0.025f)
            for (float z = cz - half; z <= cz + half + 1e-4f; z += 0.025f) {
                double v = 0.0;
                if (!pixel(x, z, v)) return false;
                worst = std::max(worst, v);
            }
        return true;
    };
    struct Read { double box = 0.0, torus = 0.0, control = 0.0; };
    const auto read = [&](Read &r) {
        return view->readPixelsHdr(img) && img.width >= 64u && img.height >= 64u && squareMax(0.0f, 0.0f, 0.15f, r.box) &&
               squareMax(0.0f, -1.875f, 0.1f, r.torus) && pixel(1.5f, 0.0f, r.control);
    };
    // past the clear-strategy flip's debounce (kShadowClearFlipDebounceFrames presented frames) and the cached map's one
    // render; then two reads a settle apart must agree (the engine has no wall clock)
    e->waitForAsyncShaders();
    run(8);
    e->waitForAsyncShaders();
    run(8);
    // MEASURING ARM: the GI at rest (cap 600 frames), then the umbrae's MEANS with the view's shadows on and off
    const auto restGi = [&](const char *what) {
        int n = 0;
        while (n < 600 && !scene->published().gi.giAtRest) { run(1); ++n; }
        std::printf("ARM: %s - the GI at rest %d after %d frames\n", what, int(scene->published().gi.giAtRest), n);
    };
    const auto means = [&](const char *what) {
        double bm = 0.0, tm = 0.0;
        int bn = 0, tn = 0;
        if (!view->readPixelsHdr(img)) { std::printf("ARM: %s: no readback\n", what); return; }
        for (float x = -0.15f; x <= 0.15f + 1e-4f; x += 0.025f)
            for (float z = -0.15f; z <= 0.15f + 1e-4f; z += 0.025f) { double v; if (pixel(x, z, v)) { bm += v; ++bn; } }
        for (float x = -0.1f; x <= 0.1f + 1e-4f; x += 0.025f)
            for (float z = -1.975f; z <= -1.775f + 1e-4f; z += 0.025f) { double v; if (pixel(x, z, v)) { tm += v; ++tn; } }
        double c = 0.0;
        pixel(1.5f, 0.0f, c);
        std::printf("ARM: %s: the box umbra's mean %.6f, the torus umbra's mean %.6f, the control %.6f\n", what,
                    bn ? bm / bn : -1.0, tn ? tm / tn : -1.0, c);
    };
    // each step re-renders the lamp's map (a 1 mm move: a new pose key), then reads at rest and prints the caster cut's
    // record of the faces (the last frame that rendered a map: no sun, so the lamp's)
    float lampDy = 0.0f;
    const auto step = [&](const char *what) {
        lampDy += 0.001f;
        scene->setNodeTransform(lamp, Vec3(lampAt.x, lampAt.y + lampDy, lampAt.z), Quat(), Vec3(1, 1, 1));
        run(4);
        restGi(what);
        run(8);
        means(what);
        const AtomDrawStatus st = scene->atomDrawStatus();
        for (const AtomCasterMapStats &m : st.casterPerMap)
            if (m.map >= 3u)
                std::printf("ARM:    %s: kind %u map %u face %u: instances %u, triangles %llu\n", what, m.kind, m.map,
                            m.face, m.instances, m.triangles);
        e->publishShadowStatus(4);
        run(1);
        const ShadowStatus ss = e->published().shadow;
        std::printf("ARM:    %s: the atlas %u maps (%u focused), %u casters, %zu unmapped; slots:", what, ss.maps,
                    ss.focusedMaps, ss.casters, ss.unmapped.size());
        for (const ShadowMapInfo &mi : ss.mapped)
            std::printf(" [%u node %u%s%s%s passes %u]", mi.slot, unsigned(mi.node), mi.pssm ? " pssm" : "",
                        mi.isCached ? " cached" : "", mi.dirty ? " dirty" : "", mi.passesLastFrame);
        std::printf(" (the lamp node %u)\n", unsigned(lamp));
    };
    step("GI on, ssr 1");
    {
        GiParams off;
        off.mode = GiMode::Off;
        scene->setGlobalIllumination(off);
    }
    step("GI off, ssr 1");
    {
        PostFxDesc fx;
        fx.allowOffscreen = true;
        fx.hdrReadback = true;
        fx.ssr = 0;
        view->setPostFx(fx);
    }
    step("GI off, ssr 0");
    scene->setGlobalIllumination(giOn);
    step("GI on, ssr 0");
    Read a, b;
    bool ok = read(a);
    run(4);
    ok = read(b) && ok;
    const bool still = ok && a.box == b.box && a.torus == b.torus && a.control == b.control;

    // THE CONTROL's CLOSED FORM (the header's derivation)
    const double kPi = lobeenergy::kPi;
    const double cx = 1.5, lx = lampAt.x - cx, ly = lampAt.y, lz = lampAt.z;
    const double d = std::sqrt(lx * lx + ly * ly + lz * lz);
    const double muL = ly / d;
    const double vx = eye.x - cx, vy = eye.y, vz = eye.z, vl = std::sqrt(vx * vx + vy * vy + vz * vz);
    const double muV = vy / vl;
    const double rho = 0.5, rough = 1.0, I = 8.0;
    const lobeenergy::Channel ch = lobeenergy::metallic(rho, 0.0);
    const double g = lobeenergy::formB(ch, muL, muV, rough, lobeenergy::formBNorm(ch, rough));
    const double spec = ch.kS * jahglsl::jahSpecularLobe(jahglsl::vec3(0.0f, 1.0f, 0.0f),
                                                         jahglsl::vec3(float(lx / d), float(ly / d), float(lz / d)),
                                                         jahglsl::vec3(float(vx / vl), float(vy / vl), float(vz / vl)),
                                                         float(rough), jahglsl::vec3(float(ch.F0)), 1.0f).x;
    const double falloff = lightFalloff(d, ld.range, ld.sourceRadius);
    const double lambert = rho * I * muL * falloff;
    const double want = kPi * I * falloff * muL * (ch.rhoD / kPi * g + spec);
    const double code = oneCodeAt(want);

    // THE DIAGNOSIS (printed): the route split and the caster cut's record of the point map's faces
    {
        const AtomDrawStatus st = scene->atomDrawStatus();
        std::printf("routes: atom %u (two-sided %u), pbs %u (notWorld %u notPbs %u customPiece %u blended %u cullFront %u "
                    "planar %u pending %u alphaTested %u skinned %u noRow %u), atomCaster %u, stock %u\n", st.atomItems,
                    st.atomTwoSided, st.pbsItems, st.notWorld, st.notPbs, st.customPiece, st.blended, st.cullFront,
                    st.planar, st.pending, st.alphaTested, st.skinned, st.noRow, st.atomCaster, st.stockItems);
        std::printf("the caster cut (the last frame that rendered a map; valid %d): maps %u, instances %u, clusters %u, "
                    "triangles %llu, overflow %u, missing %u, budget %u\n", int(st.casterValid), st.casterMaps,
                    st.casterInstances, st.casterClusters, st.casterTriangles, st.casterOverflow, st.casterMissing,
                    st.casterIndexBudget);
        for (const AtomCasterMapStats &m : st.casterPerMap)
            std::printf("   kind %u map %u face %u: instances %u (occluded %u), triangles %llu; late %u, %llu\n", m.kind,
                        m.map, m.face, m.instances, m.occluded, m.triangles, m.lateInstances, m.lateTriangles);
    }

    std::printf("== the box's umbra (the largest over +-0.15 m) %.6f, the torus's (+-0.1 m) %.6f; the bar (one code at the "
                "control) %.6f; %d frames\n", a.box, a.torus, code, frames);
    std::printf("== the control %.6f against its closed form %.6f (%+.6f; Lambert alone %.6f; mu_l %.4f mu_v %.4f g %.5f "
                "spec %.5f)\n", a.control, want, a.control - want, lambert, muL, muV, g, spec);
    check(still, "two reads a settle apart agree (the picture is at rest)");
    check(ok && std::fabs(a.control - want) <= code,
          "CONTROL: the lit floor at (1.5, 0, 0) reads its closed form within one code");
    check(ok && a.box <= code, "(1) the floor under the still box, present from the first frame, reads 0 within one code");
    check(ok && a.torus <= code,
          "(2) the floor under the still torus, present from the first frame, reads 0 within one code");
    std::printf("\nshadow.lamp_still_caster: %s\n", g_fail ? ("FAILED (" + std::to_string(g_fail) + ")").c_str() : "PASSED");
    return g_fail ? 1 : 0;
}
