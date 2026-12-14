// flat-mirror-texel — THE HIT SHADED AT THE HIT's FIXTURE (MIRROR-M2; SPECS/team/architect/DECISION-flat-mirror-decode.md
// ADDENDUM 5 (e): "a checker floor whose card texel is >= 2 px in the mirror, the Mirror Room's case in a lab env").
//
// flat-mirror's world (flat_mirror.cpp: photon-room's shell, the white roughness-0 ONE-SIDED metal panel at z -1, the
// polished torus) with ONE difference: THE CHECKER IS ONE OBJECT, ONE MATERIAL - a single 8 x 8 m quad 1 mm over the
// shell's floor whose base colour map holds the 0.5 m squares (Builder::checker: 0.8 and 0.2, flat-mirror's two albedos).
// flat-mirror's checker is two meshes, one albedo each, so every card texel holds ONE albedo and the store resolves the
// squares at any size; here a card texel on a checker line holds the two squares' mean, as the Mirror Room's default floor
// does - the blocks a mirror shows where its footprint is under the texel.
// THE CAMERA: close to the panel, looking down at the reflected floor (the eye 0.6 m in front, the unfolded path to the
// floor ~2 m: a pixel at 480x270 is ~6 mm there, a floor card texel 8 m / 512 = 1.6 cm, ~2.5 px). The geometry is
// flat-mirror's to the millimetre, so tests/rtreflect/flat_mirror.py's analytic labels serve this env at this pose.
#include "envbuild.h"

#include "irisgl/document/scenegraph/scene.h"
#include "irisgl/document/scenegraph/scenenode.h"

namespace lab {
namespace envs {

namespace {

constexpr float kMirrorZ = -1.0f;
constexpr float kMirrorX0 = -1.2f, kMirrorX1 = 1.2f, kMirrorY0 = 0.2f, kMirrorY1 = 2.0f;
constexpr float kChecker = 0.5f;   ///< the floor's square, metres
constexpr float kFloorHalf = 4.0f;

Built buildFlatMirrorTexel(unsigned seed, bool bake)
{
    Builder b("flat-mirror-texel", seed, bake);
    const iris::MeshPtr unit = unitBox(b);
    roomShell(b, unit, b.material(0.5f, 0.5f, 0.5f, 1.0f));
    using V = iris::Vec3;
    const float y = 0.001f;   // (1 mm over the shell's floor: never coplanar with it)
    Arrays floor;
    floor.quad(V(-kFloorHalf, y, kFloorHalf), V(kFloorHalf, y, kFloorHalf), V(kFloorHalf, y, -kFloorHalf),
               V(-kFloorHalf, y, -kFloorHalf), V(0, 1, 0));
    b.instance(b.mesh(floor), "floor", "ground", V(0, 0, 0), 0.0f, V(1, 1, 1),
               b.checker(0.8f, 0.2f, int(2.0f * kFloorHalf / kChecker)));
    Arrays panel;
    panel.quad(V(kMirrorX0, kMirrorY0, kMirrorZ), V(kMirrorX1, kMirrorY0, kMirrorZ), V(kMirrorX1, kMirrorY1, kMirrorZ),
               V(kMirrorX0, kMirrorY1, kMirrorZ), V(0, 0, 1));
    b.instance(b.mesh(panel), "mirror", "subject", V(0, 0, 0), 0.0f, V(1, 1, 1), b.material(1.0f, 1.0f, 1.0f, 0.0f, 1.0f));
    Arrays ring;
    ring.torus(0.4f, 0.12f, 48, 24);
    b.instance(b.mesh(ring), "torus", "subject", V(1.3f, 0.7f, 0.2f), 0.0f, V(1, 1, 1),
               b.material(0.95f, 0.75f, 0.35f, 0.15f, 1.0f));
    return b.finish();
}

void stopFlatMirrorTexel(double, iris::Vec3 &eye, iris::Vec3 &target)
{
    eye = iris::Vec3(0.0f, 0.5f, -0.4f);
    target = iris::Vec3(0.0f, 0.3f, kMirrorZ);
}

std::vector<Prediction> expectFlatMirrorTexel(const Built &, const Optics &)
{
    return { { "checkerPeriod", double(kChecker), "metres: one material's map, flat-mirror's squares" } };
}

std::string describeFlatMirrorTexel()
{
    return "flat-mirror-texel: flat-mirror with its checker as ONE object and ONE material (a 0.5 m checker map), the "
           "camera close to the panel looking at the reflected floor (MIRROR-M2: a card texel ~2.5 px in the mirror).";
}

}   // namespace

Env flatMirrorTexel()
{
    return Env{ "flat-mirror-texel", describeFlatMirrorTexel, buildFlatMirrorTexel, stopFlatMirrorTexel,
                expectFlatMirrorTexel, 500.0f, false };
}

}   // namespace envs
}   // namespace lab
