// mirror-hold — THE STILL MIRROR SCENE's REST (MIRROR-REST: a red of plan 1.13 - a still mirror scene's reflection never
// finished; SPECS/team/architect/DECISION-mirror-room-hold.md). OUR OWN scene, never the Studio sample it stands for: a
// SEALED box (inside x, z in [-4.25, 4.25], y in [0, 3.75]; walls 0.5 m thick, matte, one red and one blue), and in it
//   * A ROUGH GOLD TORUS (metal, perceptual roughness 0.25, base #d9a520; major radius 1.0 m, minor 0.4 m, its axis +z)
//     at (-1.9, 1.4, 1.4) - its lobe sees its own far side and the mirror panel: the glossy-sees-glossy path whose lamp
//     glint on the second surface only the first lobe's BRDF draws find (the decision's addendum (1));
//   * A MIRROR PANEL (metal, 0.02; 5.2 x 3.0 x 0.24 m) standing at (0, 0, -2.2), turned 28 degrees about +y;
//   * A MIRROR SPHERE (metal, 0.03; radius 1.5 m) on the floor at (2.4, 1.5, -1.2);
//   * ONE POINT LAMP (intensity 24.2, source radius 0.1 m) 3.2 m up at the room's centre.
// (The world's sun and sky stand outside the sealed shell: no path reaches the inside but through 0.5 m of wall.)
// THE STILL POSE: the eye at (4, 2.7, 4) looking at (0, 1.31, -0.26), still from the first frame - so the reflection's
// rest begins while the cards' readers and the gather are still owed (its stop windows open after them).
// No expectation of its own: the reflection's rest is measured on it (rtreflect.mirror_room_holds: the hold within the
// stop's bound, the capped texels counted).
#include "envbuild.h"

#include "irisgl/document/scenegraph/lightnode.h"
#include "irisgl/document/scenegraph/scene.h"
#include "irisgl/document/scenegraph/scenenode.h"

#include <cmath>

namespace lab {
namespace envs {

namespace {

/// a UV sphere of radius r about the origin: nu x nv quads, its analytic normals, counter-clockwise from outside
void sphere(Arrays &a, float r, unsigned nu, unsigned nv)
{
    const float pi = 3.14159265f;
    for (unsigned j = 0; j <= nv; ++j) {
        const float t = pi * float(j) / float(nv);   // from +y down
        const float st = std::sin(t), ct = std::cos(t);
        for (unsigned i = 0; i <= nu; ++i) {
            const float u = 2.0f * pi * float(i % nu) / float(nu);
            const float x = st * std::cos(u), z = -st * std::sin(u);
            a.p.insert(a.p.end(), { r * x, r * ct, r * z });
            a.n.insert(a.n.end(), { x, ct, z });
            a.uv.insert(a.uv.end(), { float(i) / float(nu), float(j) / float(nv) });
        }
    }
    const unsigned row = nu + 1;
    for (unsigned j = 0; j < nv; ++j)
        for (unsigned i = 0; i < nu; ++i) {
            const unsigned k00 = j * row + i, k10 = j * row + i + 1, k01 = (j + 1) * row + i, k11 = (j + 1) * row + i + 1;
            // (the pole rows' second triangle would be degenerate: the pole's vertices coincide)
            if (j + 1 < nv) a.idx.insert(a.idx.end(), { k00, k01, k11 });
            if (j > 0) a.idx.insert(a.idx.end(), { k00, k11, k10 });
        }
}

Built buildMirrorHold(unsigned seed, bool bake)
{
    Builder b("mirror-hold", seed, bake);
    const iris::MeshPtr unit = unitBox(b);
    using V = iris::Vec3;
    const float h = 4.25f, t = 0.5f, top = 3.75f;
    const iris::PbrMaterialPtr grey = b.material(0.6f, 0.6f, 0.6f);
    fixedBox(b, unit, "floor", V(-h - t, -t, -h - t), V(h + t, 0, h + t), b.material(0.5f, 0.5f, 0.5f));
    fixedBox(b, unit, "ceiling", V(-h - t, top, -h - t), V(h + t, top + t, h + t), grey);
    fixedBox(b, unit, "wall-x0", V(-h - t, 0, -h - t), V(-h, top, h + t), grey);
    fixedBox(b, unit, "wall-x1", V(h, 0, -h - t), V(h + t, top, h + t), grey);
    fixedBox(b, unit, "wall-blue", V(-h, 0, -h - t), V(h, top, -h), b.material(0.1f, 0.2f, 0.7f));
    fixedBox(b, unit, "wall-red", V(-h, 0, h), V(h, top, h + t), b.material(0.7f, 0.12f, 0.1f));
    b.instance(unit, "mirror-panel", "subject", V(0, 0, -2.2f), 28.0f, V(5.2f, 3.0f, 0.24f),
               b.material(0.95f, 0.95f, 0.95f, 0.02f, 1.0f));
    Arrays ball;
    sphere(ball, 1.5f, 64, 32);
    b.instance(b.mesh(ball), "mirror-sphere", "subject", V(2.4f, 1.5f, -1.2f), 0.0f, V(1, 1, 1),
               b.material(0.95f, 0.95f, 0.95f, 0.03f, 1.0f));
    Arrays ring;
    ring.torus(1.0f, 0.4f, 64, 32);
    b.instance(b.mesh(ring), "gold-torus", "subject", V(-1.9f, 1.4f, 1.4f), 0.0f, V(1, 1, 1),
               b.material(0.851f, 0.647f, 0.125f, 0.25f, 1.0f));
    auto lamp = iris::LightNode::create();
    lamp->setLightType(iris::LightType::Point);
    lamp->setName((QStringLiteral("lamp")).toStdString());
    b.built().doc->getRootNode()->addChild(lamp);
    lamp->setLocalPos(V(0.0f, 3.2f, 0.0f));
    lamp->setPropertyValue("intensity", 24.2f);
    lamp->setPropertyValue("distance", 22.86f);
    lamp->setPropertyValue("sourceRadius", 0.1f);
    return b.finish();
}

void stopMirrorHold(double, iris::Vec3 &eye, iris::Vec3 &target)
{
    eye = iris::Vec3(4.0f, 2.7f, 4.0f);
    target = iris::Vec3(0.0f, 1.31f, -0.26f);
}

std::vector<Prediction> expectMirrorHold(const Built &, const Optics &) { return {}; }

std::string describeMirrorHold()
{
    return "mirror-hold: a sealed matte box (one red, one blue wall), a rough gold torus (metal 0.25) whose lobe sees "
           "itself and a mirror panel (0.02), a mirror sphere (0.03), one point lamp (source radius 0.1 m), the eye still "
           "from the first frame (MIRROR-REST: a still mirror scene's reflection must finish). No prediction: the "
           "reflection's rest is measured on it.";
}

}   // namespace

Env mirrorHold() { return Env{ "mirror-hold", describeMirrorHold, buildMirrorHold, stopMirrorHold, expectMirrorHold, 500.0f, false }; }

}   // namespace envs
}   // namespace lab
