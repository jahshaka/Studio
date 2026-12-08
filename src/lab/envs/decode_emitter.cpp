// decode-emitter — A DECODE-ANSWERED EMITTER (FLAT-MIRROR-1 stage 5's first commit, item (g); spikes/flat-mirror-1/RULINGS.md
// 6: the row OPEN_REDS' finding "no row reaches a decode-answered emitter" asks for, built by the stage that needs it).
//
// photon-room's shell (envbuild.h roomShell: the 8 m matte room, its opening, its lamp 6 m up) with:
//   * THE MIRROR: flat-mirror's white (base colour 1, F0 1) roughness-0 metal panel, a ONE-SIDED quad facing +z at
//     z = kMirrorZ (-1), x in [-1, 1], y in [0.4, 1.8];
//   * A PURE EMITTER (Builder::pureEmitter: its emission alone - black base, no specular - so what any ray sees of it is its
//     emission, one uniform image): a one-sided 0.4 x 0.3 m quad 0.5 m in front of the mirror, FACING THE MIRROR (-z), off
//     the camera's axis.
// WHY IT IS DECODED: the real camera sees the emitter IN THE MIRROR at a short leg - the eye 1.7 m from the mirror point, the
// emitter 0.5 m past it: the mirror ray's footprint there is the pixel's cone over 2.2 m, 6.8 mm at 480x270 (45 degrees over
// 270 rows: 3.07 mrad), under half a card texel (64 texels a metre: 15.6 mm) - FLAT-MIRROR-1 stage 5's decode share is 1
// (jah_decode_share.glsl): the mirror's image of the emitter is THE DECODE's, its emission the decode's emission term (the
// record's delta where the NEE is on, the decode's own emissive where it is off: rq_reflect.comp, REFLECT-ESTIMATOR-1 11').
// THE EXPECTATION (exact for a flat mirror, flat_mirror.cpp's law): the mirror's image IS the MIRRORED CAMERA's picture
// flipped in x - the camera reflected about z = -1 sees the emitter's FRONT directly through the culled panel, its emission
// by the raster (the decode's own text, never through the hit list); a white metal at roughness 0 reflects it whole (F0 1:
// F 1 at every angle). So the emitter's pixels in the mirror equal the mirrored view's within their noise.
// Predicted at the stop: the emitter's pixels in the mirror, and the mirror ray's footprint over the card texel there.
#include "envbuild.h"

#include "irisgl/document/scenegraph/scene.h"
#include "irisgl/document/scenegraph/scenenode.h"

#include <cmath>

namespace lab {
namespace envs {

namespace {

constexpr float kMirrorZ = -1.0f;
constexpr float kMirrorX0 = -1.0f, kMirrorX1 = 1.0f, kMirrorY0 = 0.4f, kMirrorY1 = 1.8f;
/// the emitter: centre, half extents in x and y, its plane's z (it faces -z, the mirror)
constexpr float kEmitX = 0.6f, kEmitY = 1.2f, kEmitHalfX = 0.2f, kEmitHalfY = 0.15f, kEmitZ = -0.5f;
/// its emission: low enough that twice it (a decode that adds its emission twice) still reads under the display's top
constexpr float kEmission = 0.1f;   // (0.25 read 144 codes: spikes/flat-mirror-1/s5)

Built buildDecodeEmitter(unsigned seed, bool bake)
{
    Builder b("decode-emitter", seed, bake);
    const iris::MeshPtr unit = unitBox(b);
    roomShell(b, unit, b.material(0.5f, 0.5f, 0.5f, 1.0f));
    using V = iris::Vec3;
    Arrays panel;
    panel.quad(V(kMirrorX0, kMirrorY0, kMirrorZ), V(kMirrorX1, kMirrorY0, kMirrorZ), V(kMirrorX1, kMirrorY1, kMirrorZ),
               V(kMirrorX0, kMirrorY1, kMirrorZ), V(0, 0, 1));
    b.instance(b.mesh(panel), "mirror", "subject", V(0, 0, 0), 0.0f, V(1, 1, 1), b.material(1.0f, 1.0f, 1.0f, 0.0f, 1.0f));
    // THE EMITTER, facing -z: counter-clockwise seen from -z
    Arrays glow;
    glow.quad(V(kEmitX + kEmitHalfX, kEmitY - kEmitHalfY, kEmitZ), V(kEmitX - kEmitHalfX, kEmitY - kEmitHalfY, kEmitZ),
              V(kEmitX - kEmitHalfX, kEmitY + kEmitHalfY, kEmitZ), V(kEmitX + kEmitHalfX, kEmitY + kEmitHalfY, kEmitZ),
              V(0, 0, -1));
    b.instance(b.mesh(glow), "emitter", "subject", V(0, 0, 0), 0.0f, V(1, 1, 1), b.pureEmitter(kEmission));
    return b.finish();
}

/// THE CAMERA: in front of the mirror and left of the emitter, level with it (the mirrored camera: z -> 2 kMirrorZ - z)
void stopDecodeEmitter(double, iris::Vec3 &eye, iris::Vec3 &target)
{
    eye = iris::Vec3(-0.3f, 1.2f, 0.6f);
    target = iris::Vec3(0.15f, 1.2f, kMirrorZ);
}

/// The emitter's image in the mirror: its four corners reflected about the mirror's plane and projected (the shoelace
/// area), and the mirror ray's footprint at the emitter's centre over a card texel (1/64 m): under 1/2 = always decoded
std::vector<Prediction> expectDecodeEmitter(const Built &, const Optics &o)
{
    const iris::Vec3 f = (o.target - o.eye).normalized();
    const iris::Vec3 right = iris::Vec3::crossProduct(f, iris::Vec3(0, 1, 0)).normalized();
    const iris::Vec3 up = iris::Vec3::crossProduct(right, f);
    const double s = o.pixelScale();
    const float zr = 2.0f * kMirrorZ - kEmitZ;   // the emitter's mirror image lies behind the panel
    const iris::Vec3 c[4] = { iris::Vec3(kEmitX - kEmitHalfX, kEmitY - kEmitHalfY, zr),
                              iris::Vec3(kEmitX + kEmitHalfX, kEmitY - kEmitHalfY, zr),
                              iris::Vec3(kEmitX + kEmitHalfX, kEmitY + kEmitHalfY, zr),
                              iris::Vec3(kEmitX - kEmitHalfX, kEmitY + kEmitHalfY, zr) };
    double px[4], py[4];
    for (int i = 0; i < 4; ++i) {
        const iris::Vec3 v = c[i] - o.eye;
        const double z = iris::Vec3::dotProduct(v, f);
        px[i] = s * iris::Vec3::dotProduct(v, right) / z;
        py[i] = s * iris::Vec3::dotProduct(v, up) / z;
    }
    double area = 0.0;
    for (int i = 0; i < 4; ++i) area += px[i] * py[(i + 1) % 4] - px[(i + 1) % 4] * py[i];
    const iris::Vec3 image(kEmitX, kEmitY, zr);
    const double path = (image - o.eye).length();   // eye -> mirror -> emitter: the straight line to its image
    return { { "emitterImagePixels", std::fabs(0.5 * area),
               "the emitter's image in the mirror: its corners reflected about z -1 and projected (the shoelace area)" },
             { "footprintOverTexel", path / s / (1.0 / 64.0),
               "the mirror ray's footprint at the emitter (the pixel's cone over eye -> mirror -> emitter) over a card texel "
               "(1/64 m): under 1/2, the decode's share is 1 (jah_decode_share.glsl)" } };
}

std::string describeDecodeEmitter()
{
    return "decode-emitter: photon-room's shell, flat-mirror's white roughness-0 metal panel (2 x 1.4 m, ONE-SIDED, facing +z "
           "at z -1) and a pure emitter (0.4 x 0.3 m) 0.5 m in front of it, facing it (FLAT-MIRROR-1 stage 5 item (g): a "
           "decode-answered emitter). THE LAW: the emitter's image in the mirror IS the mirrored camera's picture of it, "
           "flipped in x (F0 1); predicts its image's pixels and the mirror ray's footprint over a card texel (under 1/2: "
           "decoded).";
}

}   // namespace

Env decodeEmitter() { return Env{ "decode-emitter", describeDecodeEmitter, buildDecodeEmitter, stopDecodeEmitter,
                                  expectDecodeEmitter, 500.0f, false }; }

}   // namespace envs
}   // namespace lab
