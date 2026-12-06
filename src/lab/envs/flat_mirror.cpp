// flat-mirror — THE FLAT MIRROR's PAR FIXTURE (FLAT-MIRROR-1 stage 2; SPECS/FLAT_MIRROR_1_SPEC.md: the ray mirror against
// the law, never against the planar picture).
//
// photon-room's shell (envbuild.h roomShell: the 8 m matte room, its 1 x 1 m opening, its lamp 6 m up) with:
//   * A CHECKER FLOOR of known period (0.5 m squares, matte albedo 0.8 and 0.2, x and z in [-4, 4]) 1 mm over the
//     shell's floor;
//   * THE MIRROR: a white (base colour 1, F0 1) roughness-0 metal PANEL, a ONE-SIDED quad (2.4 x 1.8 m, x in [-1.2, 1.2],
//     y in [0.2, 2.0]) in the plane z = kMirrorZ (-1) facing +z. One-sided BY DESIGN: the reference camera stands
//     behind it and the raster culls its back face, while the TLAS keeps it for every ray (no per-view mask exists: the
//     start preflight's section 4, S2);
//   * A SMOOTH TORUS (major radius 0.4 m, minor 0.12 m, 48 x 24 quads, its VERTEX NORMALS the analytic ones), POLISHED
//     METAL (perceptual roughness 0.15: alpha 0.0225, over the packing floor 0.0011, so its hit's own specular in the
//     mirror is C2's stochastic draw - the hit the moving row's memory law needs), standing in the mirror's view and out
//     of the camera's direct line to the mirror.
// (An open world first: its reflection never held - 18,734 texels still active after 531 rest frames, the stop asking
// 545,425 samples of one: spikes/flat-mirror-1/s123/diag1. photon-glass's room holds.)
// Nothing stands between the mirror and the room's far wall 3 m behind it but the floor (below every ray through the
// panel), so the MIRRORED CAMERA - the camera reflected about z = kMirrorZ, inside the room - sees through the culled
// panel exactly the world the mirror reflects.
// THE EXPECTATION (the law, exact for a flat mirror): THE MIRROR's IMAGE IS THE MIRRORED CAMERA's PICTURE, flipped in x
// (a look-at camera with up +Y reflected about a plane of normal z: its right vector reverses, so the real view's pixel
// (i, j) on the panel sees what the mirrored view's (W - 1 - i, j) sees, at one exposure: the world's manual exposure);
// the checker's edges in the mirror are the floor's lines x = 0.5 k, z = 0.5 k seen from the mirrored camera (their
// closed form). Predicted at the stop: the panel's pixels (the laws' N) and the checker's period.
#include "envbuild.h"

#include "irisgl/document/scenegraph/scene.h"
#include "irisgl/document/scenegraph/scenenode.h"

#include <cmath>

namespace lab {
namespace envs {

namespace {

constexpr float kMirrorZ = -1.0f;
constexpr float kMirrorX0 = -1.2f, kMirrorX1 = 1.2f, kMirrorY0 = 0.2f, kMirrorY1 = 2.0f;
constexpr float kChecker = 0.5f;   ///< the floor's square, metres
constexpr float kFloorHalf = 4.0f;

/// The torus about its centre: the ring in the xy plane (its axis +z, facing the mirror), its analytic normals.
void torus(Arrays &a, float major, float minor, unsigned nu, unsigned nv)
{
    const float twoPi = 6.28318531f;
    for (unsigned i = 0; i <= nu; ++i) {
        const float u = twoPi * float(i % nu) / float(nu);
        const float cu = std::cos(u), su = std::sin(u);
        for (unsigned j = 0; j <= nv; ++j) {
            const float v = twoPi * float(j % nv) / float(nv);
            const float cv = std::cos(v), sv = std::sin(v);
            a.p.insert(a.p.end(), { (major + minor * cv) * cu, (major + minor * cv) * su, minor * sv });
            a.n.insert(a.n.end(), { cv * cu, cv * su, sv });
            a.uv.insert(a.uv.end(), { float(i) / float(nu), float(j) / float(nv) });
        }
    }
    // counter-clockwise seen from outside (the normal's side): (i, j) -> (i + 1, j) -> (i + 1, j + 1)
    const unsigned row = nv + 1;
    for (unsigned i = 0; i < nu; ++i)
        for (unsigned j = 0; j < nv; ++j) {
            const unsigned k00 = i * row + j, k10 = (i + 1) * row + j, k11 = (i + 1) * row + j + 1, k01 = i * row + j + 1;
            a.idx.insert(a.idx.end(), { k00, k10, k11, k00, k11, k01 });
        }
}

Built buildFlatMirror(unsigned seed, bool bake)
{
    Builder b("flat-mirror", seed, bake);
    const iris::MeshPtr unit = unitBox(b);
    roomShell(b, unit, b.material(0.5f, 0.5f, 0.5f, 1.0f));
    using V = iris::Vec3;
    const float y = 0.001f;   // (1 mm over the shell's floor: never coplanar with it)
    // THE CHECKER: the light squares and the dark squares as two meshes (one material each), every square facing +y
    Arrays light, dark;
    const int n = int(2.0f * kFloorHalf / kChecker);
    for (int ix = 0; ix < n; ++ix)
        for (int iz = 0; iz < n; ++iz) {
            const float x0 = -kFloorHalf + kChecker * float(ix), z0 = -kFloorHalf + kChecker * float(iz);
            Arrays &s = ((ix + iz) & 1) ? dark : light;
            s.quad(V(x0, y, z0 + kChecker), V(x0 + kChecker, y, z0 + kChecker), V(x0 + kChecker, y, z0), V(x0, y, z0),
                   V(0, 1, 0));
        }
    b.instance(b.mesh(light), "floor-light", "ground", V(0, 0, 0), 0.0f, V(1, 1, 1), b.material(0.8f, 0.8f, 0.8f, 1.0f));
    b.instance(b.mesh(dark), "floor-dark", "ground", V(0, 0, 0), 0.0f, V(1, 1, 1), b.material(0.2f, 0.2f, 0.2f, 1.0f));
    // THE MIRROR: one quad facing +z, one-sided (the instance's default)
    Arrays panel;
    panel.quad(V(kMirrorX0, kMirrorY0, kMirrorZ), V(kMirrorX1, kMirrorY0, kMirrorZ), V(kMirrorX1, kMirrorY1, kMirrorZ),
               V(kMirrorX0, kMirrorY1, kMirrorZ), V(0, 0, 1));
    b.instance(b.mesh(panel), "mirror", "subject", V(0, 0, 0), 0.0f, V(1, 1, 1), b.material(1.0f, 1.0f, 1.0f, 0.0f, 1.0f));
    // THE TORUS: polished gold-tinted metal at (1.3, 0.7, 0.2) - its image in the mirror near x 0.8, out of the camera's
    // direct line to the panel (the stop below)
    Arrays ring;
    torus(ring, 0.4f, 0.12f, 48, 24);
    b.instance(b.mesh(ring), "torus", "subject", V(1.3f, 0.7f, 0.2f), 0.0f, V(1, 1, 1),
               b.material(0.95f, 0.75f, 0.35f, 0.15f, 1.0f));
    return b.finish();
}

/// THE CAMERA: in front of the mirror, a little to the left and above its centre (the mirrored camera: z -> 2 kMirrorZ - z,
/// at z -3.6 inside the room)
void stopFlatMirror(double, iris::Vec3 &eye, iris::Vec3 &target)
{
    eye = iris::Vec3(-0.6f, 1.3f, 1.6f);
    target = iris::Vec3(0.0f, 1.0f, kMirrorZ);
}

/// The panel's pixels at the optics: its four corners projected, the quad's area by the shoelace formula (the panel lies
/// wholly in front of the camera at the stop)
std::vector<Prediction> expectFlatMirror(const Built &, const Optics &o)
{
    const iris::Vec3 f = (o.target - o.eye).normalized();
    const iris::Vec3 right = iris::Vec3::crossProduct(f, iris::Vec3(0, 1, 0)).normalized();
    const iris::Vec3 up = iris::Vec3::crossProduct(right, f);
    const double s = o.pixelScale();
    const iris::Vec3 c[4] = { iris::Vec3(kMirrorX0, kMirrorY0, kMirrorZ), iris::Vec3(kMirrorX1, kMirrorY0, kMirrorZ),
                              iris::Vec3(kMirrorX1, kMirrorY1, kMirrorZ), iris::Vec3(kMirrorX0, kMirrorY1, kMirrorZ) };
    double px[4], py[4];
    for (int i = 0; i < 4; ++i) {
        const iris::Vec3 v = c[i] - o.eye;
        const double z = iris::Vec3::dotProduct(v, f);
        px[i] = s * iris::Vec3::dotProduct(v, right) / z;
        py[i] = s * iris::Vec3::dotProduct(v, up) / z;
    }
    double area = 0.0;
    for (int i = 0; i < 4; ++i) area += px[i] * py[(i + 1) % 4] - px[(i + 1) % 4] * py[i];
    return { { "mirrorPixels", std::fabs(0.5 * area),
               "the panel's projected area (its four corners, the shoelace formula): the N of the par laws - every one of "
               "them is the mirrored camera's pixel (W - 1 - i, j), exact for a flat mirror" },
             { "checkerPeriod", double(kChecker),
               "metres: the mirrored edges are the floor's lines x = 0.5 k, z = 0.5 k seen from the mirrored camera" } };
}

std::string describeFlatMirror()
{
    return "flat-mirror: photon-room's shell, a 0.5 m checker floor, a white roughness-0 metal panel (2.4 x 1.8 m, ONE-SIDED, "
           "facing +z at z -1), a smooth polished metal torus (0.15) in its view, the room's lamp (FLAT-MIRROR-1 stage 2: the "
           "par rows). THE LAW: the mirror's image IS the mirrored camera's picture flipped in x (the camera reflected "
           "about z -1 sees through the culled panel); predicts the panel's pixels and the checker's period.";
}

}   // namespace

Env flatMirror() { return Env{ "flat-mirror", describeFlatMirror, buildFlatMirror, stopFlatMirror, expectFlatMirror, 500.0f, false }; }

}   // namespace envs
}   // namespace lab
