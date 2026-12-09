// jahlab - THE START SEGMENT's TWO HOLES (FLAT-MIRROR-1 stage 5b's MEASURE FIRST, RAVI r2; the arm rays.originSegment):
// two scratch environments of the arm's commit, reverted with it (spikes/fm1-s5b/arm/ holds the analysis).
//
// origin-sheet (hole (i)): A TWO-SIDED SHEET HAS NO BACK FACE. A two-sided white roughness-0 metal sheet (the floor, y
// kSheetY) under two-sided matte BLACK strips kStripGap above it (along x, period kStripPeriod, width kStripWidth, z in
// [kStripZ0, kStripZ1]); a pure emitter panel over the far wall fills every reflected direction that clears the strips.
// A floor point between two strips whose reflected ray passes UNDER the next strip must read the strip's black
// underside: the second sheet occludes. The proposed rule ("the nearest two-sided hit inside the segment and the drawn
// bound's slab is the point's own") passes the strip where the floor's own sheet is not met (the start above it).
//
// origin-bumps (hole (ii)): LEVEL 0 BULGING ABOVE A DRAWN LOD AHEAD OF A GRAZING RAY. A welded, chained mirror floor of
// smooth sine bumps (amplitude kBumpA, wavelength kBumpL, 5 cm cells: its level chain and cluster DAG baked, so Atom
// draws it) with a +Y shading normal (the relief moves no reflection's direction), under photon-contact's emitter
// panel; drawn at a coarse cut (`row atomPixelError 8`) and seen at grazing, a ray from the coarse surface meets level
// 0's bumps ahead as front faces inside its start segment.
#include "envbuild.h"

#include <cmath>

namespace lab {
namespace envs {

namespace {

constexpr float kSheetY = 0.02f;
constexpr float kStripGap = 0.005f;
constexpr float kStripPeriod = 0.2f, kStripWidth = 0.1f, kStripZ0 = -3.0f, kStripZ1 = 1.0f;

Built buildSheet(unsigned seed, bool bake)
{
    Builder b("origin-sheet", seed, bake);
    const iris::MeshPtr unit = unitBox(b);
    roomShell(b, unit, b.material(0.5f, 0.5f, 0.5f, 1.0f), false, false);
    using V = iris::Vec3;
    Arrays sheet;
    sheet.quad(V(-3.9f, kSheetY, 3.9f), V(3.9f, kSheetY, 3.9f), V(3.9f, kSheetY, -3.9f), V(-3.9f, kSheetY, -3.9f), V(0, 1, 0));
    b.instance(b.mesh(sheet), "sheet", "subject", V(0, 0, 0), 0.0f, V(1, 1, 1), b.material(1.0f, 1.0f, 1.0f, 0.0f, 1.0f),
               true, true);
    Arrays strips;
    const float y = kSheetY + kStripGap;
    for (float z = kStripZ0; z < kStripZ1 - 1e-4f; z += kStripPeriod)
        strips.quad(V(-3.9f, y, z + kStripWidth), V(3.9f, y, z + kStripWidth), V(3.9f, y, z), V(-3.9f, y, z), V(0, 1, 0));
    b.instance(b.mesh(strips), "strips", "subject", V(0, 0, 0), 0.0f, V(1, 1, 1), b.material(0.0f, 0.0f, 0.0f, 1.0f),
               true, true);
    fixedBox(b, unit, "panel", V(-3.9f, 0.03f, -3.99f), V(3.9f, 7.9f, -3.95f), b.pureEmitter(1.0f));
    return b.finish();
}

/// D: the camera's height over the sheet's middle, looking down the strips toward the panel
void stopSheet(double d, iris::Vec3 &eye, iris::Vec3 &target)
{
    const float h = d > 0.0 ? float(d) : 1.0f;
    eye = iris::Vec3(0.0f, h, 2.2f);
    target = iris::Vec3(0.0f, 0.0f, -1.0f);
}

constexpr float kBumpA = 0.015f, kBumpL = 0.5f, kBumpCell = 0.05f;

Built buildBumps(unsigned seed, bool bake)
{
    Builder b("origin-bumps", seed, bake);
    const iris::MeshPtr unit = unitBox(b);
    roomShell(b, unit, b.material(0.5f, 0.5f, 0.5f, 1.0f), false, false);
    using V = iris::Vec3;
    Arrays grid;
    const float x0 = -3.9f, x1 = 3.9f, z0 = -3.9f, z1 = 3.9f;
    const int nx = int(std::lround((x1 - x0) / kBumpCell)), nz = int(std::lround((z1 - z0) / kBumpCell));
    const float k = 6.28318531f / kBumpL;
    for (int j = 0; j <= nz; ++j)
        for (int i = 0; i <= nx; ++i) {
            const float x = x0 + (x1 - x0) * float(i) / float(nx), z = z0 + (z1 - z0) * float(j) / float(nz);
            grid.p.insert(grid.p.end(), { x, kSheetY + kBumpA * std::sin(k * x) * std::sin(k * z), z });
            grid.n.insert(grid.n.end(), { 0.0f, 1.0f, 0.0f });
            grid.uv.insert(grid.uv.end(), { float(i) / float(nx), float(j) / float(nz) });
        }
    for (int j = 0; j < nz; ++j)
        for (int i = 0; i < nx; ++i) {
            const unsigned a = unsigned(j * (nx + 1) + i), c = a + 1u, d = a + unsigned(nx + 1), e = d + 1u;
            grid.idx.insert(grid.idx.end(), { d, e, c, d, c, a });   // counter-clockwise seen from +Y (photon-contact's)
        }
    b.instance(b.mesh(grid), "bumps", "subject", V(0, 0, 0), 0.0f, V(1, 1, 1), b.material(1.0f, 1.0f, 1.0f, 0.0f, 1.0f));
    fixedBox(b, unit, "panel", V(-3.9f, 0.05f, -3.99f), V(3.9f, 7.9f, -3.95f), b.pureEmitter(1.0f));
    return b.finish();
}

/// D: the camera's height, 3.4 m back from the panel's middle line, looking at the floor 3 m ahead (grazing)
void stopBumps(double d, iris::Vec3 &eye, iris::Vec3 &target)
{
    const float h = d > 0.0 ? float(d) : 0.4f;
    eye = iris::Vec3(0.0f, h, 3.4f);
    target = iris::Vec3(0.0f, 0.0f, 0.0f);
}

std::vector<Prediction> expectNone(const Built &, const Optics &) { return {}; }

std::string describeSheet()
{
    return "origin-sheet: a two-sided roughness-0 metal sheet under two-sided black strips 5 mm above it, a pure emitter "
           "panel over the far wall (FLAT-MIRROR-1 stage 5b's hole (i), a scratch env of the arm rays.originSegment).";
}

std::string describeBumps()
{
    return "origin-bumps: a chained mirror floor of 1.5 cm sine bumps (0.5 m wavelength, 5 cm cells, +Y shading normal) "
           "under a pure emitter panel (FLAT-MIRROR-1 stage 5b's hole (ii), a scratch env of the arm rays.originSegment).";
}

}   // namespace

Env originSheet() { return Env{ "origin-sheet", describeSheet, buildSheet, stopSheet, expectNone, 500.0f, false }; }
Env originBumps() { return Env{ "origin-bumps", describeBumps, buildBumps, stopBumps, expectNone, 500.0f, false }; }

}   // namespace envs
}   // namespace lab
