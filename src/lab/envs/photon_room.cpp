// photon-room — Photon's closed-form room (LAB-1 stage 2), and its reflective sibling photon-glass (PHOTON-2 stage 0,
// below). Not dollied (their laws do not move with the distance); `--env-list` prints the law at every stop, and the
// Photon specs measure them (the stillness door reads them under motion).
//
// photon-room — AN ENCLOSED ROOM. An 8 m cube room (walls 0.3 m thick, inside x, z in [-4, 4], y in [0, 8]) with ONE
// 1 x 1 m opening in its +Z wall, a lamp (kFixtureLampIntensity, 8) 6 m up, every surface matte at albedo rho = 0.5.
// THE EXPECTATION. (1) THE BOUNCE RESIDUAL (ENGINE.md PHOTON-5: "bounces run to a residual"): the light volume's energy
// ratio between two passes r = E2 / E1 is, for an enclosed diffuse room, the fraction of each bounce's light that
// lands on a wall again and is re-emitted: r = rho (1 - A_open / A_inside) = 0.5 x (1 - 1 / 384) = 0.4987, and the
// injection runs n = ceil(log(0.02 (1 - r)) / log r) = 7 passes (at most 8) — the residual of the geometric series
// then under 2 %; the multi-bounce gain 1 / (1 - r) = 1.995. (2) THE PROBE KEEP RULE (kProbeFacesOfGeometry = 2 of six
// faces): every probe inside a sealed room photographs geometry in six directions — ALL of them are kept.
//
#include "envbuild.h"

#include "irisgl/document/materials/pbrmaterial.h"
#include "irisgl/document/scenegraph/lightnode.h"
#include "irisgl/document/scenegraph/scene.h"
#include "irisgl/document/scenegraph/scenenode.h"
#include "irisgl/document/srgbcolor.h"

#include <cmath>

namespace lab {
namespace envs {

// THE ROOM'S SHELL (photon-room's, and photon-glass's, photon-ramp's and photon-rough's around their fixtures): the
// eight walls, the opening, the lamp - envbuild.h declares it (photon_rough.cpp shares it).
void roomShell(Builder &b, const iris::MeshPtr &unit, const iris::PbrMaterialPtr &matte, bool withLamp, bool opening)
{
    using V = iris::Vec3;
    const float t = 0.3f, h = 4.0f, top = 8.0f;
    fixedBox(b, unit, "floor", V(-h - t, -t, -h - t), V(h + t, 0, h + t), matte);
    fixedBox(b, unit, "ceiling", V(-h - t, top, -h - t), V(h + t, top + t, h + t), matte);
    // the x walls run the shell's whole depth (z [-h - t, h + t]) so they fill the four vertical corner columns: walls
    // that met only along the inner corner's edge left each corner's two end faces outside, sky-lit, at distance 0 from
    // the inside corner (no 0.3 m of matte between the sky and the room there)
    fixedBox(b, unit, "wall-x0", V(-h - t, 0, -h - t), V(-h, top, h + t), matte);
    fixedBox(b, unit, "wall-x1", V(h, 0, -h - t), V(h + t, top, h + t), matte);
    fixedBox(b, unit, "wall-z0", V(-h, 0, -h - t), V(h, top, -h), matte);
    if (opening) {
        // the +Z wall around its 1 x 1 m opening (x in [-0.5, 0.5], y in [3.5, 4.5])
        fixedBox(b, unit, "wall-z1-left", V(-h, 0, h), V(-0.5f, top, h + t), matte);
        fixedBox(b, unit, "wall-z1-right", V(0.5f, 0, h), V(h, top, h + t), matte);
        fixedBox(b, unit, "wall-z1-below", V(-0.5f, 0, h), V(0.5f, 3.5f, h + t), matte);
        fixedBox(b, unit, "wall-z1-above", V(-0.5f, 4.5f, h), V(0.5f, top, h + t), matte);
    } else {
        // the +Z wall whole (photon-sealed: no path from the sky to the inside but through 0.3 m of matte wall)
        fixedBox(b, unit, "wall-z1", V(-h, 0, h), V(h, top, h + t), matte);
    }
    if (!withLamp) return;
    auto lamp = iris::LightNode::create();
    lamp->setLightType(iris::LightType::Point);
    lamp->setName((QStringLiteral("lamp")).toStdString());
    b.built().doc->getRootNode()->addChild(lamp);
    lamp->setLocalPos(V(0, 6, 0));
    lamp->setPropertyValue("intensity", kFixtureLampIntensity);
    lamp->setPropertyValue("distance", 20.0f);
}

namespace {

constexpr float kRho = 0.5f;

// ---- photon-room ---------------------------------------------------------------------------------------------------

Built buildRoom(unsigned seed, bool bake)
{
    Builder b("photon-room", seed, bake);
    const iris::MeshPtr unit = unitBox(b);
    roomShell(b, unit, b.material(kRho, kRho, kRho, 1.0f));
    return b.finish();
}

// ---- photon-glass (PHOTON-2 stage 0) --------------------------------------------------------------------------------
//
// THE REFLECTIVE FIXTURE OF THE STILLNESS DOOR, in photon-room's sealed shell — a sibling, not photon-room itself:
// photon-room's closed form (the bounce residual r = rho (1 - A_open / A)) holds only while every surface is matte
// rho; a metal pane voids it. What each piece is there for (SPECS/PHOTON_2_SPEC.md stage 0, the preflight's §2):
//   * THE GLOSSY PANE PAIR — two metal floor panes, perceptual roughness 0.1 and 0.3 (both under the 0.4 cut where
//     the ray tier owns the glossy term): the reflection history's motion rules act on them;
//   * FOUR MATTE PILLARS standing on the panes 1.4 m in front of the far wall — THE REFLECTED DEPTH STRUCTURE: a
//     moving eye's reflection history is right only where its virtual point (the surface plus the mean ray length,
//     rq_reflect_temporal.comp's hit history) names the same reflected thing, and the neighbourhood clamp answers
//     where it does not — a pane reflecting one flat wall never tests either; the pillars' silhouettes over the wall
//     8 m behind them do (fixture B's shape: a glossy floor with occluders standing on it);
//   * A MIRROR on the far wall facing the room (metal, roughness 0): a mirror takes each frame whole, so every
//     stochastic term of its hit shading shows raw;
//   * ONE DECLARED MOVER (Movable, standing still): the store holds it at its pose like any geometry (PHOTON-7 8A; the
//     mover hit gate is deleted) and the cards trace it in their movers term; a still mover keeps every cache's rest (a
//     moving one would re-trace the cards' movers term and re-voxelise its region every frame).
// THE EXPECTATION: the keep rule only — every probe of the sealed shell sees geometry in >= 2 faces.
/// photon-glass's fixture (the panes, the pillars, the mirror, the mover) - photon-glass's and photon-sealed's
void glassFixture(Builder &b, const iris::MeshPtr &unit, const iris::PbrMaterialPtr &matte)
{
    using V = iris::Vec3;
    fixedBox(b, unit, "pane-r0.1", V(-3.6f, 0, -3.6f), V(-0.2f, 0.02f, 1.0f), b.material(0.9f, 0.9f, 0.9f, 0.1f, 1.0f));
    fixedBox(b, unit, "pane-r0.3", V(0.2f, 0, -3.6f), V(3.6f, 0.02f, 1.0f), b.material(0.9f, 0.9f, 0.9f, 0.3f, 1.0f));
    const float xs[4] = { -2.6f, -1.3f, 1.3f, 2.6f };
    for (int i = 0; i < 4; ++i)
        fixedBox(b, unit, QStringLiteral("pillar-%1").arg(i), V(xs[i] - 0.15f, 0.02f, -2.75f),
                 V(xs[i] + 0.15f, 2.6f, -2.45f), matte);
    fixedBox(b, unit, "mirror", V(-0.8f, 0.4f, -4.0f), V(0.8f, 2.4f, -3.97f), b.material(0.95f, 0.95f, 0.95f, 0.0f, 1.0f));
    const int mover = fixedBox(b, unit, "mover", V(2.7f, 0.02f, -0.6f), V(3.3f, 0.62f, 0.0f),
                               b.material(0.8f, 0.3f, 0.2f, 0.5f));
    b.setMovable(mover);
}

Built buildGlass(unsigned seed, bool bake)
{
    Builder b("photon-glass", seed, bake);
    const iris::MeshPtr unit = unitBox(b);
    const auto matte = b.material(kRho, kRho, kRho, 1.0f);
    roomShell(b, unit, matte);
    glassFixture(b, unit, matte);
    return b.finish();
}

// ---- photon-sealed (PHOTON-7-9A: the sky-invariance row's scene) -----------------------------------------------------
//
// photon-glass's fixture in a CLOSED shell - roomShell without its opening, the lamp inside: no path from the sky (nor the
// sun) to any inside surface but through 0.3 m of matte wall, so THE PHYSICS SAYS every inside pixel is the same under any
// sky (rtreflect.sky_invariant: two skies, exact codes). photon-glass itself is NOT sealed (its 1 x 1 m opening lets the
// sky in), which is why this is a sibling.
Built buildSealed(unsigned seed, bool bake)
{
    Builder b("photon-sealed", seed, bake);
    const iris::MeshPtr unit = unitBox(b);
    const auto matte = b.material(kRho, kRho, kRho, 1.0f);
    roomShell(b, unit, matte, true, false);
    glassFixture(b, unit, matte);
    return b.finish();
}

// ---- photon-ramp (PHOTON-2 stage 1 fix round: F4's ramp, F2's highlights) -------------------------------------------
//
// photon-room's sealed shell with THE ROUGHNESS RAMP — sixteen metal floor strips, 0.25 m apart side by side across
// the room's middle 4 m, perceptual roughness 0.00, 0.01 ... 0.15 — reflecting THE EDGE, a white emitter PANEL on the
// far wall from y 3.3 m up to 7.9 m (above the stop's view — the eye 3 m up looking down at the strips — so the screen
// march cannot answer it and the band is the ray tier's alone): its LOWER EDGE is a true HALF-PLANE in every strip's
// reflection (PHOTON-2 stage 1b, V7: the 0.3 m bar it replaces was as narrow as the blur from roughness 0.08 up, so a
// 10-90 taken against its falling peak read low). The edge's reflected 10-90 width is the lobe's, against the closed
// form Delta-theta(10-90) = (16/3) alpha t / (d + t) seen from the eye (the GGX slope marginal's 10-90 is (8/3) alpha,
// doubled in the reflected direction; d the eye's distance to the reflection point, t the point's to the edge): it
// must rise with the roughness and step nowhere (fix F4: the fixed estimator, the filter's reach and the hit read's
// mirror cut follow the lobe's footprint at its hit, never an alpha). And THE HIGHLIGHTS: two emitter cubes 0.5 m above the 0.06 strip (a
// lobe ~1.6 trace texels wide at that throw: a stochastic texel whose rays mostly find the spark), 5 and 10 mm
// across — a ~1 px and a ~2 x 2 px image at 5.4 m from the stop's eye — whose reflections the moving history must
// keep (fix F2: the clamp's box holds the texel's own sample). A sibling, not photon-glass itself: the glass
// fixture's measured base (stage 0) stays comparable.
Built buildRamp(unsigned seed, bool bake)
{
    Builder b("photon-ramp", seed, bake);
    const iris::MeshPtr unit = unitBox(b);
    const auto matte = b.material(kRho, kRho, kRho, 1.0f);
    roomShell(b, unit, matte);
    using V = iris::Vec3;
    for (int i = 0; i < 16; ++i) {
        const float x0 = -2.0f + 0.25f * float(i);
        fixedBox(b, unit, QStringLiteral("strip-%1").arg(i, 2, 10, QLatin1Char('0')), V(x0, 0, -3.6f),
                 V(x0 + 0.24f, 0.02f, 1.6f), b.material(0.9f, 0.9f, 0.9f, 0.01f * float(i), 1.0f));
    }
    fixedBox(b, unit, "edge", V(-3.9f, 3.3f, -3.99f), V(3.9f, 7.9f, -3.95f), b.emitter(1.0f));
    const float hx = -2.0f + 0.25f * 6.0f + 0.12f;   // the 0.06 strip's centre line
    fixedBox(b, unit, "spark-1px", V(hx - 0.05f - 0.0025f, 0.4975f, -1.5025f), V(hx - 0.05f + 0.0025f, 0.5025f, -1.4975f),
             b.emitter(10.0f));
    fixedBox(b, unit, "spark-2px", V(hx + 0.05f - 0.005f, 0.495f, -1.505f), V(hx + 0.05f + 0.005f, 0.505f, -1.495f),
             b.emitter(10.0f));
    // THE CONTACT LINES (PHOTON-2 round 2, G5): a 10 cm emitter post STANDING on each strip near the far end, 60 cm
    // tall - its reflection starts at the post's foot (the throw 0) and its two vertical edges blur with the throw, so
    // the fixed cut, which the throw decides (the lobe's footprint at its hit: 4 alpha t against the texel there),
    // crosses every strip from 0.04 up inside the reflection; the picture may not step there. Seen from the contact
    // pose (stopRamp's D = 1); behind the edge bar's band and the sparks from the stop's pose (their rays pass above).
    // THE CONTACT MARK (PHOTON-2 stage 1b, C3's row): the 0.00 strip's post stands on a 10 cm MATTE BLACK FOOT (0.02 to
    // 0.12 m), the emitter above it - a uniform emitter hides the origin's seam (a ray lifted b off the strip shows the
    // face from height b at the contact, and a uniform face looks the same from any height); the foot's reflected top
    // edge must lie where the mirror puts it (y 0.02 - 0.10 under the strip's plane), and its displacement in rows is
    // the seam (the 1/2-cell bias shows the foot b shorter in the reflection).
    for (int i = 0; i < 16; ++i) {
        const float xc = -2.0f + 0.25f * float(i) + 0.12f;
        const QString name = QStringLiteral("post-%1").arg(i, 2, 10, QLatin1Char('0'));
        if (i == 0) {
            fixedBox(b, unit, name + QStringLiteral("-foot"), V(xc - 0.05f, 0.02f, -3.15f), V(xc + 0.05f, 0.12f, -3.0f),
                     b.material(0.02f, 0.02f, 0.02f, 1.0f));
            fixedBox(b, unit, name, V(xc - 0.05f, 0.12f, -3.15f), V(xc + 0.05f, 0.62f, -3.0f), b.emitter(1.0f));
            continue;
        }
        fixedBox(b, unit, name, V(xc - 0.05f, 0.02f, -3.15f), V(xc + 0.05f, 0.62f, -3.0f), b.emitter(1.0f));
    }
    return b.finish();
}

void stopRamp(double d, iris::Vec3 &eye, iris::Vec3 &target)
{
    // D = 2 and 3: THE CONTACT ROW (PHOTON-2 stage 1b, C3's ray origin): the 0.00 strip's post foot from 2.4 m (D = 2:
    // 1.0 m up, 2.2 m in front) and from 1 m (D = 3: 0.6 m up, 0.8 m in front), looking at the foot - the rows between
    // the foot line and its reflection's first row are the origin's seam (the 1/2-cell bias read ~37 px at 2.4 m and ~88
    // px at 1 m to first order: the preflight's estimate).
    const float post00 = -2.0f + 0.12f;   // the 0.00 strip's centre line (its post's)
    if (d >= 2.5) {
        eye = iris::Vec3(post00, 0.62f, -2.2f);
        target = iris::Vec3(post00, 0.1f, -3.0f);
        return;
    }
    if (d >= 1.5) {
        eye = iris::Vec3(post00, 1.02f, -0.8f);
        target = iris::Vec3(post00, 0.1f, -3.0f);
        return;
    }
    if (d >= 0.5) {
        // D = 1: THE CONTACT POSE (G5) - a metre up, 2.2 m in front of the posts, looking down at their feet
        eye = iris::Vec3(0, 1.0f, -0.8f);
        target = iris::Vec3(0, 0.1f, -3.0f);
        return;
    }
    // looking down at the strips: the bar above the view, its reflection in the strips' middle
    eye = iris::Vec3(0, 3.0f, 3.4f);
    target = iris::Vec3(0, 0, -1.0f);
}

std::vector<Prediction> expectRamp(const Built &, const Optics &)
{
    return { { "probesKeptShare", 1.0, "every probe of the sealed shell sees >= 2 faces of geometry: all kept" } };
}

std::string describeRamp()
{
    return "photon-ramp: photon-room's sealed shell with sixteen metal floor strips at perceptual roughness 0.00 to "
           "0.15 reflecting the lower edge of a white emitter panel on the far wall - a half-plane (the lobe's blur per "
           "strip against (16/3) alpha t / (d + t): PHOTON-2 fix F4, stage 1b V7), two "
           "5 / 10 mm emitter sparks above the 0.06 strip (the moving history's highlights: fix F2) and an emitter post "
           "standing on each strip (the contact lines: the fixed cut the throw decides, round 2's G5; envcam 1 looks "
           "at their feet; envcam 2 / 3 at the 0.00 strip's post foot from 2.4 m / 1 m: stage 1b's contact row). "
           "Predicts THE KEEP RULE only: every probe sees >= 2 faces, all kept.";
}

// ---- photon-contact (PHOTON-7 stage 6: the ray origin on CHAINED content, and at a crease) --------------------------
//
// photon-ramp's contact mark - the 10 cm matte black FOOT (0.02 to 0.12 m) under an emitter post, at the 0.00 strip's
// place - standing on a MIRROR FLOOR that is a CHAINED mesh, NON-PLANAR (READ_A finding 2: a flat grid's levels are all
// the same plane, so Atom's cut equals level 0 exactly and the arm could not fail): one welded 26 x 32 grid over the
// room's x -2.2 .. 3.9, z -3.9 .. 3.9 (1,664 triangles, ~24 cm cells - the bake builds its level chain and its cluster
// DAG, the zigzag being every vertex a feature) CORRUGATED - each vertex kCorrugation above or below y 0.02 by a
// HASHED sign (a cut that keeps one parity of a checkerboard lies wholly on one side of it; a hashed sign leaves any
// coarse triangle over a mixture). WHAT ATOM'S CUT DRAWS OF IT FROM THE ROW'S POSES IS LEVEL 0 (measured, round 7: the
// cut probe's visible pixels all at DAG depth 0 from envcams 1, 2 and 3 - the groups' spheres hold the camera, so
// their nearest distance and what it affords are ~0): the floor is a CHAINED level-0 surface there, and no row can make
// it fail for the drawn term (gi.sun_contact_acne does, on the stock route). BESIDE IT, x -3.9 .. -2.2, A FLAT
// MIRROR at level 0 (a box: every level of a plane is the plane), the FLOAT-ONLY control's floor (the lead's round-7
// ruling): with the drawn term off, a ray from it has only the point's own error to clear - the float bound and the
// depth-rebuilt point's term (rays.originPoint: the depth's quantum and the sub-pixel snap) - so it separates float
// acne from the cut's. The shading normal is +Y on both, so the zigzag moves no reflection. On the chained floor
// stands the foot (its contact line within the corrugation's 0.2 mm of y 0.02): its reflection must meet it at the
// contact line within a pixel, from 2.4 m (envcam 1) and 1 m (envcam 2). AN EMITTER PANEL over the far wall (y 0.8 ..
// 7.9) gives both floors a uniformly bright reflection over a wide band, where a ray that hits its own floor reads
// dark. And THE CREASE (READ_A finding 1): a BRIGHT MATTE BLOCK (albedo 0.8, card-lit) standing on the chained floor
// (its face at z -2.17; the base's side pick drew its line on 132 of 747 columns there), whose base, seen from the
// foreshortened side (envcam 3, 3.4 m away, 1.3 m up), the floor's first rows must reflect as the rows below them do -
// a ray whose lift went sideways (the depth's nearer neighbour is across the crease) leaves the origin on the floor's
// own plane, lifted off it by nothing, and hits its own floor: a one-row line along the crease.
// Predicts THE KEEP RULE only.
constexpr float kCorrugation = 0.0002f;
/// Where the flat level-0 mirror ends and the chained floor begins (x, metres): 0.3 m left of the foot's centre line.
constexpr float kContactFlatEnd = -2.2f;

Built buildContact(unsigned seed, bool bake)
{
    Builder b("photon-contact", seed, bake);
    const iris::MeshPtr unit = unitBox(b);
    roomShell(b, unit, b.material(kRho, kRho, kRho, 1.0f));
    using V = iris::Vec3;
    Arrays grid;
    const int nx = 26, nz = 32;
    const float x0 = kContactFlatEnd, x1 = 3.9f, z0 = -3.9f, z1 = 3.9f;
    for (int j = 0; j <= nz; ++j)
        for (int i = 0; i <= nx; ++i) {
            const float x = x0 + (x1 - x0) * float(i) / float(nx), z = z0 + (z1 - z0) * float(j) / float(nz);
            // the hashed sign (the head of this section): one PCG step of the vertex's index
            unsigned h = unsigned(j * (nx + 1) + i) * 747796405u + 2891336453u;
            h = ((h >> ((h >> 28u) + 4u)) ^ h) * 277803737u;
            h = (h >> 22u) ^ h;
            grid.p.insert(grid.p.end(), { x, 0.02f + ((h & 1u) ? kCorrugation : -kCorrugation), z });
            grid.n.insert(grid.n.end(), { 0.0f, 1.0f, 0.0f });
            grid.uv.insert(grid.uv.end(), { float(i) / float(nx), float(j) / float(nz) });
        }
    for (int j = 0; j < nz; ++j)
        for (int i = 0; i < nx; ++i) {
            const unsigned a = unsigned(j * (nx + 1) + i), c = a + 1u, d = a + unsigned(nx + 1), e = d + 1u;
            // counter-clockwise seen from +Y (x right, -z up): (i, j+1) (i+1, j+1) (i+1, j) / (i, j+1) (i+1, j) (i, j)
            grid.idx.insert(grid.idx.end(), { d, e, c, d, c, a });
        }
    b.instance(b.mesh(grid), "floor-chained", "subject", V(0, 0, 0), 0.0f, V(1, 1, 1),
               b.material(0.9f, 0.9f, 0.9f, 0.0f, 1.0f));
    // the flat level-0 mirror beside it (the float-only control's floor), its top at the plane y 0.02
    fixedBox(b, unit, "floor-flat", V(-3.9f, 0.0f, -3.9f), V(kContactFlatEnd, 0.02f, 3.9f),
             b.material(0.9f, 0.9f, 0.9f, 0.0f, 1.0f));
    const float xc = -2.0f + 0.12f;   // photon-ramp's 0.00 strip's centre line
    fixedBox(b, unit, "post-foot", V(xc - 0.05f, 0.02f, -3.15f), V(xc + 0.05f, 0.12f, -3.0f),
             b.material(0.02f, 0.02f, 0.02f, 1.0f));
    fixedBox(b, unit, "post", V(xc - 0.05f, 0.12f, -3.15f), V(xc + 0.05f, 0.62f, -3.0f), b.emitter(1.0f));
    // THE PANEL IS A PURE EMITTER BY DESIGN (PHOTON-7 11-2, the lead's ruling (b)): no diffuse, no specular - its mirror
    // image is one uniform image, so rtreflect.contact's law (c) reads a non-uniform band as the trace's self-hits (a
    // dielectric emitter reflects the floor and what lies behind it: C2 traces that lobe, gi.hit_specular_mobility's proof)
    fixedBox(b, unit, "panel", V(-3.9f, 0.8f, -3.99f), V(3.9f, 7.9f, -3.95f), b.pureEmitter(1.0f));
    // the crease: a bright matte block standing on the chained mirror (its base meets the floor within the corrugation)
    fixedBox(b, unit, "crease-block", V(1.0f, 0.02f, -2.57f), V(2.8f, 0.8f, -2.17f), b.material(0.8f, 0.8f, 0.8f, 0.9f));
    return b.finish();
}

void stopContact(double d, iris::Vec3 &eye, iris::Vec3 &target)
{
    // D = 1: the foot from 2.4 m, D = 2: from 1 m (photon-ramp's D = 2 / 3); D = 3: the crease from 3.4 m; else the
    // room from its middle
    const float post = -2.0f + 0.12f;
    target = iris::Vec3(post, 0.1f, -3.0f);
    if (d >= 2.5) { eye = iris::Vec3(1.9f, 1.3f, 0.45f); target = iris::Vec3(1.9f, 0.1f, -2.75f); return; }
    if (d >= 1.5) { eye = iris::Vec3(post, 0.62f, -2.2f); return; }
    if (d >= 0.5) { eye = iris::Vec3(post, 1.02f, -0.8f); return; }
    eye = iris::Vec3(0, 3.0f, 3.4f);
    target = iris::Vec3(0, 0, -1.0f);
}

std::vector<Prediction> expectContact(const Built &, const Optics &)
{
    return { { "probesKeptShare", 1.0, "every probe of the sealed shell sees >= 2 faces of geometry: all kept" } };
}

std::string describeContact()
{
    return "photon-contact: photon-room's sealed shell with a CHAINED, CORRUGATED mirror floor (a welded 32 x 32 grid, "
           "each vertex 0.2 mm above or below: its level chain and cluster DAG built, its coarse plane under the zigzag's "
           "peaks) under an emitter panel over the far wall, photon-ramp's contact mark on it (a 10 cm matte black foot "
           "under an emitter post) and a bright matte block standing on it - the crease "
           "(PHOTON-7 stage 6, the ray origin: the foot's reflection meets the foot within a pixel, no ray hits its own "
           "floor, the crease's first rows reflect the block; envcam 1 / 2 the foot from 2.4 m / 1 m, envcam 3 the crease "
           "from 3.4 m). Predicts THE KEEP RULE only: every probe sees >= 2 faces, all kept.";
}

// ---- photon-furnace (GATHER-TRUTH-1 stage 9f item 2: a card texel at a contact edge) ---------------------------------
//
// A CLOSED BOX OF PURE EMITTERS (E = 1: no diffuse, no specular - each sends E toward every direction and reflects
// nothing) on ONE MATTE FLOOR, a Lambert lobe (no specular layer: kS 0) of albedo rho - the 8-bit sRGB code 188, linear
// 0.50289 (core/color.h's one decode: a picked colour holds no linear 0.5). Every direction above the floor sees an
// emitter, so the floor's outgoing radiance is rho E EVERYWHERE, at every distance from a contact (a uniform field: the
// self-normalised gather is exact there, jah_gather_nee.glsl). The four walls and the ceiling stand on the floor box
// (y [-0.3, 0], x and z [-2, 2]: its top card two 2 m pages a side, a texel 1/64 m exactly) - CONTACTS, the walls' bottom
// faces on the floor's top face, as photon-room's shell meets. Two edges are placed inside a texel (the grid's lines at
// -2 + k / 64): wall-x0's inner face at x = -2 + 19.8 / 64, so the floor's texel 19 is open over its last 0.2 (a 3.1 mm
// sliver: its four quarter-points all covered, f = 0 on the base); wall-z0's at z = -2 + 19.4 / 64, so texel 19 is open
// over its last 0.6 (two quarter-points open, f = 1/2). The opposite walls mirror them. THE SEALED CASE (the card-edge
// decision's addendum 2): wall-x1 is joined OVERLAPPED, as the room shell's slabs are (it runs down through the floor
// box, its outer face x = 2 flush with the floor's edge), and the sky outside is white, radiance 4: pure emitters reflect
// none of it, so the inside's closed form is unchanged, and a floor texel lit from outside reads up to 4 rho. No lamp;
// the sky and the sun cannot reach in (the shell is closed). gi.card_edge_furnace reads the floor's card along a line
// from each of the two edges inward, and every texel of its top face. Predicts the floor's radiance rho E.
constexpr float kFurnaceEdgeX = -2.0f + 19.8f / 64.0f, kFurnaceEdgeZ = -2.0f + 19.4f / 64.0f, kFurnaceHeight = 3.4f;

Built buildFurnace(unsigned seed, bool bake)
{
    Builder b("photon-furnace", seed, bake);
    const iris::MeshPtr unit = unitBox(b);
    using V = iris::Vec3;
    const auto floorMat = b.material(188.0f / 255.0f, 188.0f / 255.0f, 188.0f / 255.0f, 1.0f);
    floorMat->setSpecularColor(iris::SrgbColor::fromRgbF(0.0f, 0.0f, 0.0f));   // (kS 0: a Lambert lobe)
    const auto glow = b.pureEmitter(1.0f);
    const float xa = kFurnaceEdgeX, xb = -kFurnaceEdgeX, za = kFurnaceEdgeZ, zb = -kFurnaceEdgeZ, h = kFurnaceHeight;
    fixedBox(b, unit, "floor", V(-2.0f, -0.3f, -2.0f), V(2.0f, 0.0f, 2.0f), floorMat);
    fixedBox(b, unit, "ceiling", V(-2.0f, h, -2.0f), V(2.0f, h + 0.3f, 2.0f), glow);
    fixedBox(b, unit, "wall-x0", V(-2.0f, 0.0f, -2.0f), V(xa, h, 2.0f), glow);
    fixedBox(b, unit, "wall-x1", V(xb, -0.3f, -2.0f), V(2.0f, h, 2.0f), glow);   // OVERLAPPED: x = 2 is the floor's edge
    fixedBox(b, unit, "wall-z0", V(xa, 0.0f, -2.0f), V(xb, h, za), glow);
    fixedBox(b, unit, "wall-z1", V(xa, 0.0f, zb), V(xb, h, 2.0f), glow);
    Built out = b.finish();
    // THE SKY OUTSIDE: a white colour sky (linear 1) at its Sky Light's gain 4 - a uniform sky of radiance 4 (Engine.h
    // setEnvironmentLight: every escape holds sky x gain). A texel that gathers from outside the shell reads up to 4 rho.
    out.doc->skyType = iris::SkyType::SINGLE_COLOR;
    out.doc->skyColor = iris::SrgbColor(255, 255, 255);
    out.doc->skyLight()->setPropertyValue("intensity", 4.0f);
    return out;
}

void stopFurnace(double, iris::Vec3 &eye, iris::Vec3 &target)
{
    eye = iris::Vec3(0.6f, 1.7f, 0.6f);
    target = iris::Vec3(-1.2f, 0.0f, -1.2f);
}

std::vector<Prediction> expectFurnace(const Built &, const Optics &)
{
    return { { "probesKeptShare", 1.0, "every probe of the closed box sees >= 2 faces of geometry: all kept" } };
}

std::string describeFurnace()
{
    return "photon-furnace: a closed box of pure emitters (E 1) on one matte Lambert floor (rho 0.50289), the walls "
           "standing on it with two contact edges placed inside a card texel (a 0.2-texel sliver open, f 0 at the quarter "
           "points; a 0.6-texel part open, f 1/2), one wall joined overlapped through the floor, under a white sky of "
           "radiance 4 - gi.card_edge_furnace's scene: the floor's card reads rho E at every distance from a contact "
           "and nothing of the sky. Predicts THE KEEP RULE only: every probe sees >= 2 faces, all kept.";
}

void stopGlass(double, iris::Vec3 &eye, iris::Vec3 &target)
{
    eye = iris::Vec3(0, 1.8f, 3.4f);
    target = iris::Vec3(0, 0.5f, -3.0f);
}

std::vector<Prediction> expectGlass(const Built &, const Optics &)
{
    return { { "probesKeptShare", 1.0, "every probe of the sealed shell sees >= 2 faces of geometry: all kept" } };
}

std::string describeSealed()
{
    return "photon-sealed: photon-glass's fixture (two metal floor panes, four pillars, a mirror, a still mover) in a CLOSED "
           "shell - photon-room's without its opening, the lamp inside: no light path from the sky or the sun to the "
           "inside (PHOTON-7-9A's sky-invariance scene: two skies give the same inside picture). Predicts THE KEEP RULE "
           "only: every probe sees >= 2 faces, all kept.";
}

std::string describeGlass()
{
    return "photon-glass: photon-room's sealed shell with two metal floor panes (roughness 0.1 and 0.3), four matte "
           "pillars standing on them, a mirror on the far wall and one declared (still) mover - the stillness door's "
           "reflective fixture (PHOTON-2). Predicts THE KEEP RULE only: every probe sees >= 2 faces, all kept (the "
           "metal voids photon-room's diffuse residual).";
}

void stopRoom(double, iris::Vec3 &eye, iris::Vec3 &target)
{
    eye = iris::Vec3(0, 2, 3);
    target = iris::Vec3(0, 3, -4);
}

std::vector<Prediction> expectRoom(const Built &, const Optics &)
{
    const double inside = 6.0 * 64.0, open = 1.0;
    const double r = kRho * (1.0 - open / inside);
    const double n = std::ceil(std::log(0.02 * (1.0 - r)) / std::log(r));
    return { { "bounceRatio", r, "r = rho (1 - A_open / A_inside): the energy ratio of two passes" },
             { "passes", std::min(8.0, n), "n = ceil(log(0.02 (1 - r)) / log r), at most 8: the residual under 2 %" },
             { "multiBounceGain", 1.0 / (1.0 - r), "1 / (1 - r): the enclosed room's light over its first bounce" },
             { "probesKeptShare", 1.0, "every probe of a sealed room sees geometry in >= 2 faces: all kept" } };
}

std::string describeRoom()
{
    return "photon-room: an enclosed 8 m room (one 1 x 1 m opening, a lamp, matte walls of albedo 0.5). Predicts the "
           "BOUNCE RESIDUAL — r = rho (1 - A_open/A_inside) = 0.4987, n = ceil(log(0.02 (1-r)) / log r) = 7 passes, "
           "the gain 1/(1-r) = 1.995 — and THE KEEP RULE: every probe inside sees >= 2 faces of geometry, all kept.";
}

}   // namespace

Env photonRoom() { return Env{ "photon-room", describeRoom, buildRoom, stopRoom, expectRoom, 500.0f, false }; }
Env photonGlass() { return Env{ "photon-glass", describeGlass, buildGlass, stopGlass, expectGlass, 500.0f, false }; }
Env photonSealed() { return Env{ "photon-sealed", describeSealed, buildSealed, stopGlass, expectGlass, 500.0f, false }; }
Env photonRamp() { return Env{ "photon-ramp", describeRamp, buildRamp, stopRamp, expectRamp, 500.0f, false }; }
Env photonContact()
{
    return Env{ "photon-contact", describeContact, buildContact, stopContact, expectContact, 500.0f, false };
}
Env photonFurnace()
{
    return Env{ "photon-furnace", describeFurnace, buildFurnace, stopFurnace, expectFurnace, 500.0f, false };
}

}   // namespace envs
}   // namespace lab
