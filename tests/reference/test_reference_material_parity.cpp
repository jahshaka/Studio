// reference.material_parity.<light> (PHOTON-REBUILD S0 a4; the lead repo's SPECS/team/architect/DESIGN-photon-S0.md § 5
// row a4 and § 6 "LEAST SURE, AND THE ONE MEASUREMENT") - THE RASTER's DIRECT LIGHT AGAINST THE REFERENCE, PER LIGHT TYPE.
// Whether every whole-picture reference row can judge Photon depends on this: if the raster's direct light at the primary
// hit is off the truth by more than 1 % for a light type, every whole-picture row is red for a reason that is not
// Photon's, and Photon's rows are stated on the indirect terms alone.
// THE COMPARISON: the RASTER's picture (View::readPixelsHdr: the scene's linear radiance before the tonemap; GI off, no
// reflection - the routes declared NONE and asserted on frame 1 - no screen-space pass, a black sky, shadows ON as the
// product draws them, no occluder) against the REFERENCE's emit + direct_d + direct_s of the same view
// (View::referenceCamera, Scene::reference: the scene's own structure, materials and lights) by THE ONE LAW
// (irisgl/referee/referencelaw.h judgeAgainstReference), each channel apart, over the pure pixels.
// THE SCENE: ONE PLANE (a 20 x 1 x 20 slab, its top y = 0) filling the view, seen from (0, 2.5, 3) toward the origin
// (vertical fov 45, square, 144 x 144), under ONE light of the row's type, aimed so its highlight falls at the view's
// centre; the plane wears each of the TWELVE MATERIALS of the ladder in turn - dielectric (metalness 0, the default F0)
// and metal (metalness 1), roughness 0.1 / 0.5 / 0.9, albedo light (0.85, 0.70, 0.50) and dark (0.10, 0.08, 0.06) -
// each one raster picture and one reference answer.
// WHY A PLANE, AND 144 px: the raster shades ONE sample a pixel (its centre) where the reference integrates the pixel. A
// sum of point samples on a grid equals the integral of a peak up to its aliasing term (the Poisson summation: the
// peak's Fourier transform at the grid's frequency), so the picture-wide BIAS is blind to the one-sample rule only when
// every highlight spans a few pixels. A pixel here subtends 2 tan(22.5 deg) / 144 = 5.75 mrad: at the origin, 3.9 m away
// and seen 39.8 deg above the plane, 22 mm across and 35 mm along the view. The narrowest lobe (roughness 0.1, alpha
// = max(r^2, 0.001) = 0.01, JahBrdf) halves its D at a half-vector slope of alpha sqrt(sqrt 2 - 1) = 0.0064; the half
// vector turns by half the sum of the view's and the light's turn as the point moves (the view's 0.164 rad a metre
// along the view, 0.256 across; a lamp 3.1 m away 0.205 and 0.32), so the sun's highlight is ~4.5 px wide (half width
// at half maximum 2.2 px) and a point lamp's ~1.9 px (0.97 px). GGX's core 1 / (1 + r^2 / a^2)^2 has a transform that
// falls only as (1 + 2 pi a) exp(-2 pi a): summed on the pixel centres at every sub-pixel offset its worst error is
// under 1e-4 of its energy at a half width of 1.29 px and above, 1.3e-3 at 0.97 px (this view's lamp highlight: on the
// smooth materials alone, the point's metal r0.1 a fifth of its type's light, so under 0.03 % of the type's bias),
// 2.0e-3 at 0.92 (136 px) and 3.6e-3 at 0.86 (128 px) - computed, ~/Developer/spikes/photon-s0p/alias.py.
// On a SPHERE the same lobe is under a pixel (its curvature shrinks the image): the one-sample rule, not the light,
// would be measured.
// THE BUDGET (about half the engine class's 10 s: a loaded box read a 7.3 s row at 10.1 s): the row's WALL is the
// boot (~1.3 s), the raster's settle (~0.1 s), the reference (Scene::reference blocks on every batch and folds each on
// the CPU: its cost goes with the PIXELS x the 32 batches, hardly with the paths) and the law (with the pixels), each
// printed. 256 px x 32 x 32 paths read 11.4-11.6 s; 192 px x 32 x 16 7.0-7.1 s (the reference 3.3 s); 160 px x 32 x
// 12 5.5-6.8 s (the reference 2.4-3.2 s, the law 1.5-1.8 s, at fewer paths); 144 px x 32 x 32 4.8-4.9 s (the
// reference 2.2 s, the law 1.2-1.3 s). So the cut is the VIEW, and the paths, nearly free, go UP: the reference's work
// is 1.125x 192 px x 16's, its error term predicted 0.94x; measured, the types' bars (directional / point / spot, red)
// read 1.072 / 1.210 / 1.321 % (192 px x 16: 1.056 / 1.385 / 1.588; 256 px x 32: 1.023 / 1.116 / 1.177): the smallest
// bias each row catches. The bar takes the larger of the published SE and the halves' tile SE (referencelaw.h).
// WHY THE INDIRECT TERMS ARE ZERO, EXACTLY: a plane under a black sky sees nothing of itself, so every bounce off it
// leaves to black (a lamp it meets from the primary vertex is that vertex's direct light, the kernel's MIS); the row
// CHECKS indirect_d = indirect_s = 0 at every pixel (no occluder, no second surface), and so the Whole term's SE and
// halves ARE emit + direct_d + direct_s's.
// THE TAKES: the raster is deterministic (no history at GI off: the picture is read once still - two reads 2 frames
// apart byte-equal on a complete frame), so its three takes are one picture: the law's eta = 0, its error all bias,
// which it is (referencelaw.h: frozen takes).
// THE LAW OF A TYPE: the bias over the twelve materials' pure pixels together, each channel, |bias| <= 1 % + 3 x its
// own error (judgeAgainstReference's BIAS: the published SEs and the reference halves' tile SE) - the design's bar.
// Each material's bias by the same law over its own pixels, its OUTSIDE and STRUCTURE beside them, are PRINTED (the
// numbers per material the hand-back owes), never the row's verdict. So is the type's OUTSIDE: under the point and the
// spot it is far over its bar at roughness 0.1 because the raster draws a POINT's highlight where the reference draws
// the lamp's 0.1 m sphere - the same energy, a different picture a pixel (the lead repo's SPECS/OPEN_REDS.md "(finding)
// the raster's point and spot specular is a point"): printed here, judged by that finding's own row, not this law.
// THE LIGHTS (each casting shadows, as the product's do; the reference refuses one that does not): directional - the
// sun toward (0, 2.5, -3) (the camera's mirror: its highlight at the origin), intensity 2; point - a sphere of the
// product's default source radius 0.1 m at (0, 2, -2.4) (the mirror point of the camera through the origin at height
// 2: t = 2.5 / 4.5 = 3 / (3 + 2.4)), intensity 10, range 20; spot - the same lamp aimed at the origin, a 30-degree half
// cone, softness 0.3; rect - an area light 1.0 x 0.6 m at the same point facing the origin, one-sided, intensity 40
// (the raster's LTC: AreaLights_LTC_piece_ps.any; its highlight is the rectangle's image, wider than any lamp's).
// THE CONTROL (CODING_RULES § 6: the comparison is not vacuous): the same law with the reference's direct_s left out
// must be OUTSIDE its bar on every type (the ladder's specular share is several % of the light).
// RED ONCE (~/Developer/spikes/photon-s0p/red-once/, one file a row): the row's light type's units broken in a scratch
// arm (its power read without its pi on the reference's side): the row FAILS at (1 + its bias) x pi - 1, ~+213 %.
// The rect's (~/Developer/spikes/photon-s0q/red-once/): each of the fork's two LTC fixes put back alone (PHOTON-S0Q:
// the specular's 1 / pi; the table read at the lobe's perceptual roughness, not its alpha).
#include "jahshaka/engine/Engine.h"
#include "jahshaka/engine/GiModes.h"
#include "jahshaka/engine/GiParams.h"
#include "jahshaka/engine/Lights.h"
#include "jahshaka/engine/Materials.h"
#include "jahshaka/engine/Pictures.h"
#include "jahshaka/engine/PostFx.h"
#include "jahshaka/engine/Reference.h"
#include "../../irisgl/tests/support/enginetesthelpers.h"
#include "../../irisgl/referee/displaycode.h"
#include "../../irisgl/referee/referencelaw.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

using namespace jahshaka::engine;

static int gFailures = 0;
#define CHECK(cond, ...) do { if (cond) { std::printf("ok:   "); std::printf(__VA_ARGS__); std::printf("\n"); } \
    else { std::printf("FAIL: "); std::printf(__VA_ARGS__); std::printf("\n"); ++gFailures; } std::fflush(stdout); } while (0)

namespace {

constexpr unsigned kSize = 144;          // the view's side, px (the header: every highlight's half width past 0.97 px)
constexpr unsigned kBatches = 32;        // the reference's batches (>= 32: the SE's degrees of freedom)
constexpr unsigned kPaths = 32;          // its paths a pixel a batch (the header's THE BUDGET)
constexpr int kCols = 4, kRows = 3;      // the mosaic of the twelve materials, for the type's one judgement
constexpr int kSettleStep = 2, kSettleCap = 60;

struct Material { const char *name; PbrParams p; };

std::vector<Material> ladder()
{
    std::vector<Material> m;
    static const char *const kNames[12] = {
        "dielectric.r0.1.light", "dielectric.r0.1.dark", "dielectric.r0.5.light", "dielectric.r0.5.dark",
        "dielectric.r0.9.light", "dielectric.r0.9.dark", "metal.r0.1.light", "metal.r0.1.dark",
        "metal.r0.5.light", "metal.r0.5.dark", "metal.r0.9.light", "metal.r0.9.dark"};
    const float rough[3] = {0.1f, 0.5f, 0.9f};
    int k = 0;
    for (int metal = 0; metal < 2; ++metal)
        for (int r = 0; r < 3; ++r)
            for (int light = 1; light >= 0; --light) {
                PbrParams p;
                p.metalness = float(metal);
                p.roughness = rough[r];
                p.albedo = light ? Colour(0.85f, 0.70f, 0.50f) : Colour(0.10f, 0.08f, 0.06f);
                m.push_back({kNames[k++], p});
            }
    return m;
}

/// A node at `pos` whose -Y (a light's direction: OgreScene::setLight's child node) points along `dir`
NodeId aimed(Scene *s, const Vec3 &pos, const Vec3 &dir)
{
    const float len = std::sqrt(dir.x * dir.x + dir.y * dir.y + dir.z * dir.z);
    const Vec3 d{dir.x / len, dir.y / len, dir.z / len};
    const Vec3 c{-d.z, 0.0f, d.x};   // (0, -1, 0) x d
    const float dot = -d.y;
    Quat q;
    if (dot < -0.999999f) q = Quat{0.f, 0.f, 1.f, 0.f};
    else {
        const float w = 1.f + dot, n = std::sqrt(w * w + c.x * c.x + c.y * c.y + c.z * c.z);
        q = Quat{c.x / n, c.y / n, c.z / n, w / n};
    }
    const NodeId n = s->createNode();
    if (n) s->setNodeTransform(n, pos, q, Vec3{1, 1, 1});
    return n;
}

/// The row's light (the header's THE LIGHTS)
bool addLight(Scene *s, const std::string &type)
{
    const Vec3 lamp{0.0f, 2.0f, -2.4f};
    LightDesc d;
    NodeId n = 0;
    if (type == "directional") {
        n = aimed(s, Vec3{0.0f, 5.0f, 0.0f}, Vec3{0.0f, -2.5f, 3.0f});
        d.type = LightType::Directional;
        d.intensity = 2.0f;
    } else if (type == "point") {
        n = aimed(s, lamp, Vec3{0.0f, -1.0f, 0.0f});
        d.type = LightType::Point;
        d.intensity = 10.0f;
        d.range = 20.0f;
    } else if (type == "spot") {
        n = aimed(s, lamp, Vec3{-lamp.x, -lamp.y, -lamp.z});
        d.type = LightType::Spot;
        d.intensity = 10.0f;
        d.range = 20.0f;
        d.spotAngleDegrees = 30.0f;
        d.spotSoftness = 0.3f;
    } else if (type == "rect") {
        n = aimed(s, lamp, Vec3{-lamp.x, -lamp.y, -lamp.z});
        d.type = LightType::Area;
        d.intensity = 40.0f;
        d.range = 20.0f;
        d.rectWidth = 1.0f;
        d.rectHeight = 0.6f;
    } else {
        return false;
    }
    d.castShadows = true;
    return n && s->setLight(n, d);
}

/// One material's two pictures: the raster's (E) and the reference's emit + direct_d + direct_s (R, its SE and even
/// half), rgb a pixel; the reference's direct_s alone (the control's).
struct Block {
    std::vector<double> E, R, se, even, odd, specular;
    std::vector<uint8_t> pure;
};

/// Frames until the scene's frame is complete and two HDR reads kSettleStep frames apart are byte-equal (frames, never time)
bool settle(Engine *e, Scene *s, View *v, ImageF &img, int &frames)
{
    ImageF prev;
    frames = 0;
    while (frames < kSettleCap) {
        enginetest::frames(e, kSettleStep);
        frames += kSettleStep;
        if (!v->readPixelsHdr(img)) return false;
        if (!s->published().completeness.incomplete && !prev.rgba.empty() && prev.rgba == img.rgba) return true;
        prev = img;
    }
    return false;
}

/// The planes of one channel of a set of blocks laid out kCols wide (one block: a 1 x 1 mosaic)
enginetest::RefPlane plane(const std::vector<const Block *> &b, int cols, std::vector<double> Block::*field, int c)
{
    const int rows = int((b.size() + size_t(cols) - 1) / size_t(cols));
    enginetest::RefPlane p;
    p.w = int(kSize) * cols;
    p.h = int(kSize) * rows;
    p.v.assign(size_t(p.w) * size_t(p.h), 0.0);
    for (size_t k = 0; k < b.size(); ++k) {
        const int bx = int(k) % cols, by = int(k) / cols;
        for (unsigned y = 0; y < kSize; ++y)
            for (unsigned x = 0; x < kSize; ++x)
                p.v[(size_t(by) * kSize + y) * size_t(p.w) + size_t(bx) * kSize + x] =
                    ((*b[k]).*field)[(size_t(y) * kSize + x) * 3u + size_t(c)];
    }
    return p;
}

/// THE ONE LAW over a set of blocks, channel c; `withSpecular` false = the control (R without direct_s)
enginetest::RefLawResult judge(const std::vector<const Block *> &b, int cols, int c, bool withSpecular)
{
    enginetest::RefLawInput in;
    in.ref = plane(b, cols, &Block::R, c);
    if (!withSpecular) {
        const enginetest::RefPlane s = plane(b, cols, &Block::specular, c);
        for (size_t i = 0; i < in.ref.v.size(); ++i) in.ref.v[i] -= s.v[i];
    }
    in.refSe = plane(b, cols, &Block::se, c);
    in.refHalfA = plane(b, cols, &Block::even, c);
    in.refHalfB = plane(b, cols, &Block::odd, c);
    in.refBatches = int(kBatches);
    in.take1 = plane(b, cols, &Block::E, c);
    in.take2 = in.take1;   // the raster is deterministic: three equal takes (the header's THE TAKES)
    in.take3 = in.take1;
    in.halfCode = in.ref;
    for (double &v : in.halfCode.v) v = 0.5 * enginetest::oneCodeAt(v);
    const int rows = int((b.size() + size_t(cols) - 1) / size_t(cols));
    in.pure.assign(size_t(kSize) * size_t(cols) * kSize * size_t(rows), 0);
    for (size_t k = 0; k < b.size(); ++k) {
        const int bx = int(k) % cols, by = int(k) / cols;
        for (unsigned y = 0; y < kSize; ++y)
            for (unsigned x = 0; x < kSize; ++x)
                in.pure[(size_t(by) * kSize + y) * size_t(kSize) * size_t(cols) + size_t(bx) * kSize + x] =
                    b[k]->pure[size_t(y) * kSize + x];
    }
    in.storedKey = in.liveKey = "live";   // one live answer of the scene as it stands (the lab's `region`)
    return enginetest::judgeAgainstReference(in);
}

}   // namespace

int main(int argc, char **argv)
{
    const std::string type = argc > 1 ? argv[1] : "";
    if (type != "directional" && type != "point" && type != "spot" && type != "rect") {
        std::printf("FAIL: usage: test_reference_material_parity directional|point|spot|rect\n");
        return 2;
    }
    std::printf("== reference.material_parity.%s: the raster's direct light against the reference's emit + direct_d + "
                "direct_s, the bias over the material ladder within 1 %% + its own error\n", type.c_str());
    std::string err;
    const auto cfg = enginetest::testEngineConfig("test-reference-material-parity-" + type + "-ogre.log");
    auto engine = Engine::create(cfg, err);
    if (!engine) { std::printf("FAIL: engine create: %s\n", err.c_str()); return 1; }
    Engine *e = engine.get();
    View *view = e->createOffscreenView("parity", kSize, kSize, Colour(0, 0, 0), OffscreenContract::Live);
    Scene *scene = e->createScene("parity");
    view->setScene(scene);
    view->setShadows(true);   // as the product draws (the reference refuses a light or object without shadows)
    {
        PostFxDesc fx;
        fx.hdrReadback = true;   // the scene's linear radiance; ssr 0: no screen-space reflection
        view->setPostFx(fx);
        GiParams gi;
        gi.mode = GiMode::Off;
        scene->setGlobalIllumination(gi);
    }
    scene->setAmbient(Colour(0, 0, 0), Colour(0, 0, 0));   // a constant black sky
    enginetest::declareRoutes(view, scene, enginetest::Routes(), "reference.material_parity's view");
    enginetest::frames(e, 1);
    if (!enginetest::requireRays(e, "the reference traces the scene's own structure")) return 1;

    const std::vector<Material> mats = ladder();
    std::vector<MaterialId> ids;
    for (const Material &m : mats) ids.push_back(scene->createPbrMaterial(m.p));
    const NodeId slab = scene->createNode();
    const MeshId mesh = scene->createMesh(enginetest::unitCubeMesh());
    CHECK(slab && mesh && ids.back() && scene->attachMesh(slab, mesh, ids[0]), "the plane and its twelve materials made");
    scene->setNodeTransform(slab, Vec3{0.0f, -0.5f, 0.0f}, Quat(), Vec3{20.0f, 1.0f, 20.0f});
    CHECK(addLight(scene, type), "the %s light (%s)", type.c_str(), e->lastError().c_str());
    enginetest::testCameraLookAt(view, Vec3{0.0f, 2.5f, 3.0f}, Vec3{0.0f, 0.0f, 0.0f});

    std::vector<Block> blocks(mats.size());
    int framesAll = 1;
    double refSeconds = 0.0, rasterSeconds = 0.0, lawSeconds = 0.0;   // WALL, printed (the budget's split)
    for (size_t k = 0; k < mats.size(); ++k) {
        const char *name = mats[k].name;
        Block &b = blocks[k];
        CHECK(scene->setNodeMaterial(slab, ids[k]), "%s: worn", name);
        ImageF img;
        int frames = 0;
        const auto tr = std::chrono::steady_clock::now();
        const bool still = settle(e, scene, view, img, frames);
        rasterSeconds += std::chrono::duration<double>(std::chrono::steady_clock::now() - tr).count();
        framesAll += frames;
        CHECK(still && img.width == kSize && img.height == kSize,
              "%s: the raster's picture still and complete (%d frames, at most %d)", name, frames, kSettleCap);
        ReferenceQuestion q;
        q.width = q.height = kSize;
        q.batches = kBatches;
        q.samplesPerBatch = kPaths;
        q.seed = 1u + unsigned(k);
        const bool cam = view->referenceCamera(q.camera[0]);
        CHECK(cam, "%s: the view's camera (%s)", name, e->lastError().c_str());
        ReferenceAnswer a;
        const auto t0 = std::chrono::steady_clock::now();
        const bool ok = cam && scene->reference(q, a);
        refSeconds += std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        std::string refusals;
        for (const ReferenceRefused &r : a.refusals) refusals += std::string(" \"") + referenceRefusalName(r.what) + "\"";
        CHECK(ok && a.refusals.empty() && a.width == kSize && a.height == kSize,
              "%s: the reference answered, not refused (%s;%s)", name, ok ? "" : e->lastError().c_str(),
              refusals.empty() ? " none" : refusals.c_str());
        if (!ok || !a.refusals.empty() || a.width != kSize || a.height != kSize || !still) {
            std::printf("\n%d CHECK(S) FAILED\n", gFailures);
            return 1;
        }
        const size_t n = size_t(kSize) * kSize;
        const auto &m = a.mean;
        double indirect = 0.0;
        size_t pure = 0;
        b.E.resize(n * 3u);
        b.R.resize(n * 3u);
        b.specular.resize(n * 3u);
        b.even.resize(n * 3u);
        b.odd.resize(n * 3u);
        b.se = a.se[size_t(ReferenceTerm::Whole)];
        b.pure = a.pure;
        for (size_t i = 0; i < n; ++i) {
            pure += a.pure[i] ? 1u : 0u;
            for (size_t c = 0; c < 3; ++c) {
                const size_t j = i * 3u + c;
                b.E[j] = double(img.rgba[i * 4u + c]);
                b.R[j] = m[size_t(ReferenceTerm::Emit)][j] + m[size_t(ReferenceTerm::DirectDiffuse)][j] +
                         m[size_t(ReferenceTerm::DirectSpecular)][j];
                b.specular[j] = m[size_t(ReferenceTerm::DirectSpecular)][j];
                b.even[j] = a.evenMean[size_t(ReferenceTerm::Emit)][j] +
                            a.evenMean[size_t(ReferenceTerm::DirectDiffuse)][j] +
                            a.evenMean[size_t(ReferenceTerm::DirectSpecular)][j];
                b.odd[j] = 2.0 * b.R[j] - b.even[j];
                indirect += std::fabs(m[size_t(ReferenceTerm::IndirectDiffuse)][j]) +
                            std::fabs(m[size_t(ReferenceTerm::IndirectSpecular)][j]);
            }
        }
        CHECK(indirect == 0.0, "%s: the indirect terms are 0 at every pixel (sum |indirect| %.3g): no occluder, no second "
              "surface - Whole's SE is the direct sum's", name, indirect);
        CHECK(pure >= n * 99u / 100u, "%s: %zu of %zu pixels pure (at least 99 %%)", name, pure, n);
        // THE MATERIAL's numbers (printed, never the verdict): the one law over its own pixels, each channel
        const std::vector<const Block *> one{&b};
        double worst = 0.0;
        const auto tl = std::chrono::steady_clock::now();
        for (int c = 0; c < 3; ++c) {
            const enginetest::RefLawResult r = judge(one, 1, c, true);
            const std::string law = std::string("ref.parity_") + type + "." + name + "." + "rgb"[c];
            enginetest::lawLine((law + ".bias").c_str(), r.refused ? NAN : r.bias, "%", "<=", r.biasBar);
            std::printf("     %s %c: bias %+.3f %% (bar %.3f %%, mean R %.5g), outside %.3f %% (bar %.3f), structure %.3f %% "
                        "(bar %.3f, lag %s)%s%s\n", name, "rgb"[c], r.bias, r.biasBar, r.meanR, r.outside, r.outsideBar,
                        r.structure, r.structureBar, r.lag.c_str(), r.refused ? " REFUSED " : "", r.why.c_str());
            if (!r.refused) worst = std::max(worst, std::fabs(r.bias) / r.biasBar);
        }
        lawSeconds += std::chrono::duration<double>(std::chrono::steady_clock::now() - tl).count();
        std::printf("     %s: the worst channel at %.3f of its bar\n", name, worst);
    }
    std::printf("reference.material_parity.%s: %d frames rendered; the reference %.3f s WALL for %zu answers of %ux%u x %u "
                "batches of %u paths\n", type.c_str(), framesAll, refSeconds, mats.size(), kSize, kSize, kBatches, kPaths);

    // THE TYPE's LAW: the twelve materials together, each channel; and the control without direct_s
    std::vector<const Block *> all;
    for (const Block &b : blocks) all.push_back(&b);
    const auto tl = std::chrono::steady_clock::now();
    for (int c = 0; c < 3; ++c) {
        const std::string ch(1, "rgb"[c]);
        const enginetest::RefLawResult r = judge(all, kCols, c, true);
        enginetest::printReferenceLaws(std::string("parity_") + type + "." + ch, r);
        std::printf("     %s %s: bias %+.4f %% (bar %.4f %%), mean R %.5g over %ld pure pixels, outside %.3f %% (bar %.3f), "
                    "structure %.3f %% (bar %.3f, lag %s)\n", type.c_str(), ch.c_str(), r.bias, r.biasBar, r.meanR, r.n,
                    r.outside, r.outsideBar, r.structure, r.structureBar, r.lag.c_str());
        CHECK(!r.refused && r.biasOk(), "%s %s: THE PARITY - the raster's direct light within 1 %% + its error of the "
              "reference's over the ladder: bias %+.4f %%, bar %.4f %%%s%s", type.c_str(), ch.c_str(), r.bias, r.biasBar,
              r.refused ? " - REFUSED: " : "", r.why.c_str());
        const enginetest::RefLawResult ctl = judge(all, kCols, c, false);
        std::printf("LAW ref.parity_%s.%s.control_bias %.9g %% > %.9g\n", type.c_str(), ch.c_str(), std::fabs(ctl.bias),
                    ctl.biasBar);
        CHECK(!ctl.refused && !ctl.biasOk(), "%s %s: THE CONTROL - the reference without direct_s is OUTSIDE the bar "
              "(bias %+.3f %%, bar %.3f %%): the comparison sees the specular term", type.c_str(), ch.c_str(), ctl.bias,
              ctl.biasBar);
    }
    lawSeconds += std::chrono::duration<double>(std::chrono::steady_clock::now() - tl).count();
    std::printf("reference.material_parity.%s: WALL - the raster's settle %.3f s, the reference %.3f s, the law %.3f s\n",
                type.c_str(), rasterSeconds, refSeconds, lawSeconds);
    std::printf(gFailures ? "\n%d CHECK(S) FAILED\n" : "\nall checks passed\n", gFailures);
    return gFailures ? 1 : 0;
}
