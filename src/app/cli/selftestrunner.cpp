/**************************************************************************
This file is part of JahshakaVR, VR Authoring Toolkit
http://www.jahshaka.com
Copyright (c) 2016-2026 EXEDOS LLC (www.exedos.com)

This is free software: you may copy, redistribute
and/or modify it under the terms of the MIT License

For more information see the LICENSE file
*************************************************************************/

#include "app/cli/selftestrunner.h"

#include <cmath>
#include <cstdio>

#include <QApplication>
#include <QColor>
#include <QCryptographicHash>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QSize>
#include <QStringList>
#include <QWidget>

#include "bridge/enginehost.h"
#include "viewport/enginerenderdriver.h"
#include "irisgl/document/assets/mesh.h"
#include "irisgl/document/scenegraph/meshnode.h"
#include "irisgl/document/scenegraph/scene.h"
#include "scripting/scriptengine.h"
#include "shell/mainwindow.h"
#include "viewport/ieditorviewport.h"
#include "jahshaka/engine/Monitor.h"
#include "jahshaka/engine/Published.h"
#include "jahshaka/engine/Shaders.h"

namespace {

/// The Basic template's floor (MainWindow::createDefaultScene): the root's
/// mesh child that wears the default floor material (`defaultFloor`).
iris::MeshNodePtr findDefaultGround(const iris::ScenePtr &scene)
{
    if (!scene || !scene->getRootNode()) return iris::MeshNodePtr();
    for (const auto &child : scene->getRootNode()->children()) {
        if (!child || child->getSceneNodeType() != iris::SceneNodeType::Mesh) continue;
        auto mesh = std::static_pointer_cast<iris::MeshNode>(child);
        if (mesh->defaultFloor) return mesh;
    }
    return iris::MeshNodePtr();
}

/// The sha256 of the FILE, so it is the number `sha256sum <png>` prints — the
/// hash CLAUDE.md's law is stated in, and the one a lane A/Bs against a base
/// binary by hand.
QString fileSha256(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return QString();
    QCryptographicHash h(QCryptographicHash::Sha256);
    if (!h.addData(&f)) return QString();
    return QString::fromLatin1(h.result().toHex());
}

/// `out.png` -> `out.pose2.png` (and `out` -> `out.pose2.png`): the second pose
/// is a SECOND FILE beside the first, so the first one's bytes — and therefore
/// its hash — are exactly what they always were.
QString posePath(const QString &outPng)
{
    const QFileInfo fi(outPng);
    const QString suffix = fi.completeSuffix();
    const QString base = suffix.isEmpty() ? outPng : outPng.left(outPng.size() - suffix.size() - 1);
    return base + QStringLiteral(".pose2.") + (suffix.isEmpty() ? QStringLiteral("png") : suffix);
}

int countNodes(const iris::SceneNodePtr &node)
{
    if (!node) return 0;
    int n = 1;
    for (const auto &child : node->children()) n += countNodes(child);
    return n;
}

/// `out.png` -> `out.B1.png` — the same rule posePath() uses, for any tag.
QString taggedPath(const QString &outPng, const QString &tag)
{
    const QFileInfo fi(outPng);
    const QString suffix = fi.completeSuffix();
    const QString base = suffix.isEmpty() ? outPng : outPng.left(outPng.size() - suffix.size() - 1);
    return base + QStringLiteral(".") + tag + QStringLiteral(".")
           + (suffix.isEmpty() ? QStringLiteral("png") : suffix);
}

/// THE SHOT WAITS FOR THE GATHER'S SETTLED HISTORY (PHOTON-GATHER-1d). A shot is
/// its own offscreen view, and where the screen-probe gather runs that view has a
/// pixel history of its own that starts young — a two-frame shot would photograph
/// the raw estimate. So, exactly where the gather runs, the shot settles through
/// its own view until GiStatus::giAtRest (whose fourth term is that history) holds,
/// as editor.screenshot does. Where it does not run nothing is rendered and the
/// shot is the one it always was — which is what keeps the gather-off arm's four
/// lines byte-identical to the pre-gather picture.
/// THE SHOT'S SETTLE, SAID (PHOTON-7 stage 10, the giAtRest contract): how many frames the last shot rendered before
/// its readback and whether it ended AT REST - a settle that stopped at its cap photographed GI still moving, and fails
/// the selftest (a cap is never the way out).
bool reportShotSettle(MainWindow &window, const char *pose)
{
    const int frames = window.viewport()->lastScreenshotSettleFrames();
    if (frames < 0) return true;   // (no settle asked: the shot as it always was)
    const bool atRest = window.viewport()->lastScreenshotAtRest();
    // (...and whether the readers held: the hold's bound reached is a published state of the shot, never a failure -
    // HISTORY-1 stage 3, the lead's ruling (B))
    const bool held = window.viewport()->lastScreenshotHeld();
    std::fprintf(stderr, "engine-selftest: %s shot settled %d frames, %s, %s\n", pose, frames,
                atRest ? "at rest" : "AT THE CAP (GI still moving)", held ? "held" : "the hold's bound reached (unheld)");
    {   // MEASURING ARM (OLDWAYS-O1, the lead's ruling 2026-12-11; reverted by its own commit): the shot's pixels
        // starved of a rest sample at the hold = the relaxed reads shown there (GatherStatus::shotStarvedDiffuse)
        const auto g = window.viewport()->giStatus().gather;
        std::fprintf(stderr, "engine-selftest: ARM %s shot at the hold: starved diffuse (relaxed) %d, starved rough %d "
                     "(shot %s)\n", pose, g.shotStarvedDiffuse, g.shotStarvedRough, g.shotValid ? "valid" : "NOT VALID");
    }
    if (!atRest)
        std::fprintf(stderr, "engine-selftest: %s's shot settled to its cap, not to rest (%d frames)\n", pose, frames);
    return atRest;
}

void settleShotIfGathering(MainWindow &window)
{
    ScriptEngine *host = window.scripting();
    if (!host) return;
    const ScriptResult r =
        host->evaluate(QStringLiteral("world.giStatus().gather.running === true"),
                       QStringLiteral("selftest-gather-running"), true, 0, ScriptRunPolicy::Off);
    if (r.ok && r.value.toBool()) window.viewport()->settleGiBeforeNextScreenshot(2000);
}

// ---------------------------------------------------------------------------
// POSE PAIR B — A FENCE THAT CAN SEE LIGHTING (PHOTON phase A, A1 section 1.1;
// lane FENCE-1)
// ---------------------------------------------------------------------------
//
// WHY. Poses 1 and 2 are the DEFAULT SCENE. It has no reflective pixel, no
// cascade crossing, no emissive above 1.0 and no ray-traced anything, so not one
// defect the PHOTON build exists to fix — and not one regression it could
// introduce — can move either hash. Six lanes in a row have had to prove "the
// hashes are exact" about code whose subject the hashes cannot see.
//
// WHAT FIXTURE B IS, and every element is there for a term:
//   * an EMPTY project (never a shipped sample: a sample is content that moves
//     for content reasons, and a fence must not);
//   * the realistic sky + ONE directional light, which is the sun role — the
//     environment term and the direct term;
//   * a 60 x 60 m GLOSSY floor (metallic 1, roughness 0.2): the reflection
//     terms. The template's floor is matte by design, so it is a
//     `plane` primitive (DOCS/traps/ENGINE.md, "a moved camera is not a new
//     view" — the fixture that shows reflection defects is a glossy FLOOR at a
//     grazing angle with occluders standing on it);
//   * seven 1 x 3 x 1 m pillars across the view, of which #4 is EMISSIVE at
//     radiance 3.0 (above the voxel material store's 1.0 clip — VOXEL-CLIP-1's
//     witness in a hash) and #7 is a MIRROR (metallic 1, roughness 0);
//   * a matte white wall 12 x 4 m at z = -9, so a bounce off the sunlit floor
//     has a receiver BEYOND cascade 0's face (cascade 0's half-extent is 5 m at
//     every tier — `giQualityFacts`);
//   * `world.photon({enabled:true, tier:"high"})` and a camera at (0,5,14)
//     looking at (0,1,0): the view spans cascade 0's face, the floor mirrors the
//     pillars and the sky, the mirror pillar holds a reflection, the emissive
//     lights the floor.
//
// BUILT THROUGH THE SCRIPTING VERBS, in this process, API-first: the fixture is
// a sequence of verbs the editor itself offers, so it cannot drift from what the
// application can express, and every verb it needs already existed.
const char *const kFixtureBScript = R"JS(
// A FREE NAME (PROJECT-NAMES-1): names are unique in a library, and a data root
// that has run the self-test before already holds a "selftest-fixture-B".
var g = project.create(project.nextFreeName("selftest-fixture-B"), { template: "empty" });
if (!g || g.length < 10) throw new Error("project.create refused");

// The sun FIRST: the realistic sky takes its sun position from the scene's sun
// (the first directional light), so the light has to exist before the sky is
// asked for. A fixed rotation, because a fence may not depend on a default.
var sun = scene.addLight("directional", { position: { x: 0, y: 12, z: 0 },
                                          rotation: { x: -52, y: 28, z: 0 },
                                          intensity: 3.0 });
if (!sun) throw new Error("scene.addLight(directional) refused");
if (!world.sky("realistic", {}))
    throw new Error("world.sky(realistic) refused");

// THE GLOSSY FLOOR, 60 x 60 m, lifted 2 cm so it is unambiguously above y = 0.
var floor = scene.addPrimitive("plane", { position: { x: 0, y: 0.02, z: 0 },
                                         scale: { x: 60, y: 1, z: 60 } });
if (!material.set(floor, { baseColor: "#d8d8d8", metallic: 1.0, roughness: 0.2 }))
    throw new Error("material.set(floor) refused");

// SEVEN PILLARS at x = -12 .. 12 step 4, z = -2. #4 (index 3) is the emissive
// above the clip; #7 (index 6) is the mirror.
var cols = ["#ff3030", "#30ff30", "#3060ff", "#ffffff", "#ff30ff", "#20e0e0", "#ffffff"];
for (var i = 0; i < 7; ++i) {
    var c = scene.addPrimitive("cube", { position: { x: -12 + i * 4, y: 1.5, z: -2 },
                                        scale: { x: 1, y: 3, z: 1 } });
    if (i === 3) {
        if (!material.set(c, { baseColor: "#101010", roughness: 0.9,
                               emissiveColor: "#ffffff", emissiveIntensity: 3.0 }))
            throw new Error("material.set(emissive pillar) refused");
    } else if (i === 6) {
        if (!material.set(c, { baseColor: "#ffffff", metallic: 1.0, roughness: 0.0 }))
            throw new Error("material.set(mirror pillar) refused");
    } else {
        if (!material.set(c, { baseColor: cols[i], roughness: 0.6 }))
            throw new Error("material.set(pillar) refused");
    }
}

// THE MATTE WALL at z = -9: a receiver for the floor's bounce BEYOND cascade 0's
// 5 m half-extent.
var wall = scene.addPrimitive("cube", { position: { x: 0, y: 2, z: -9 },
                                       scale: { x: 12, y: 4, z: 0.3 } });
if (!material.set(wall, { baseColor: "#f0f0f0", metallic: 0.0, roughness: 1.0 }))
    throw new Error("material.set(wall) refused");

var ph = world.photon({ enabled: true, tier: "high" });
if (!ph || ph.enabled !== true || ph.tier !== "high")
    throw new Error("world.photon(high) did not take: " + JSON.stringify(ph));
// SCREEN-SPACE REFLECTIONS ON, EXPLICITLY. The row being ON is what B1 needs: an
// SSR row that is off is honoured at every tier — no trace, no march — and the
// `ssr` row's tier column is the WORLD MODE's, not Photon's, so a Photon tier
// does not set it. Its VALUE shapes nothing at High: the trace runs at
// the tier's own resolution whatever lq/hq says (GiQualityFacts::reflectTrace,
// D4-PHOTON-TIERS).
var ssr = world.override({ id: "ssr", value: "hq" });
if (world.settings().ssr.valueId !== "hq")
    throw new Error("world.override(ssr=hq) did not take: " + JSON.stringify(ssr));
editor.setCamera({ position: { x: 0, y: 5, z: 14 }, lookAt: { x: 0, y: 1, z: 0 } });

// SETTLE IN FRAMES, on the fixed clock, and generously: the cascade scheduler
// spends one cascade per frame, the incremental settle pays one injection per
// frame after that, and the ray tier's history has its own warm-up. 300 frames
// is many times what any of them owes.
editor.frame(300);
"ok"
)JS";

/// THE MOVER (TESTING-CLEANUP-2 H5): after B1, settled again, then a glossy
/// sphere moved 0.1 m a frame for 30 frames on the fixed clock. The moving paths (the march's object motion, the
/// trace's mover branches, a history reprojected by velocity) run in the EDITOR view's 30 frames, which nothing hashes;
/// the hashed shot is the scene AT REST after that motion (the picture service settles a gathering scene to rest:
/// EngineSceneViewport::takeScreenshot, its settle printed as "pose mover shot settled N frames"). The sphere is
/// DECLARED Movable (ENGINE-UPGRADE-1 U0 3c): a mover by declaration — the engine no longer guesses a drag from motion,
/// and a script moving an undeclared still object is an edit each frame.
const char *const kFixtureMoverScript = R"JS(
editor.frame(120);
var mover = scene.addPrimitive("sphere", { position: { x: -3, y: 0.6, z: 3 } });
if (!mover) throw new Error("the mover sphere was not added");
if (!material.set(mover, { baseColor: "#e04020", metallic: 0.0, roughness: 0.15 }))
    throw new Error("the mover's material was refused");
if (node.setProperty(mover, "mobility", "movable") !== true)
    throw new Error("the mover's Movable declaration was refused");
editor.frame(30);
for (var i = 1; i <= 30; ++i) {
    node.transform(mover, { position: { x: -3 + 0.1 * i, y: 0.6, z: 3 } });
    editor.frame(1);
}
"ok"
)JS";

}   // namespace

int runEngineSelftest(MainWindow &window, QApplication &app, const QString &outPng)
{
    // The background compiler's counts BEFORE the selftest's own frames: the startup gate's
    // tier sweep draws placeholders on purpose (it builds them), in its own scenes.
    jahshaka::engine::AsyncShaderStats asyncAtStart;
    // ...and the frames the engine has rendered on the STREAMING pace so far (the startup gate's own): the selftest's add none.
    unsigned long long streamingAtStart = 0;
    if (const auto eng = EngineHost::instance().engine()) {
        asyncAtStart = eng->published().shaders;
        streamingAtStart = eng->published().streamingFrames;
    }
    window.show();
    app.processEvents();
    // THE SELFTEST OWNS THE LOOP (TESTING-CLEANUP-2 H5). Every frame it hashes is a frame IT asked
    // for, on the fixed clock: the render driver's own timer is stopped for the whole run, so an
    // event-loop turn (a resize delivered, a fixture step ended) can never slip a wall-clock frame
    // between two counted ones. (The pumps below used to be 40 x processEvents + msleep(16) and 12 x
    // the same — how many frames the driver drew in them was the box's business; §1771/§1830's B1/B2
    // nondeterminism under load is that.)
    EngineRenderDriver *selftestDriver = EngineHost::instance().driver();
    if (selftestDriver) selftestDriver->stop();

    QString why;
    if (!window.enterEditorOnNewScene(why)) {
        std::fprintf(stderr, "engine-selftest: %s\n", qPrintable(why));
        return 1;
    }
    // EVERY exit from here on tears down the way the passing one always did.
    // The failure returns below used to skip it, and a failing self-test then
    // HUNG at process exit after its last shutdown step instead of exiting 1
    // (found by the broken-ground arm: ctest's 180 s timeout, not an exit code).
    struct EndSelftest {
        MainWindow &window;
        ~EndSelftest() { window.leaveEditorSpace(); EngineHost::instance().shutdown(); }
    } endSelftest{ window };

    // THE DEFAULT SCENE MUST BE THE DEFAULT SCENE (smoke L10 item 3). A floor
    // whose mesh fails to load leaves a groundless scene, and the pixel check
    // below only asks that the centre is not the CLEAR colour, which the sky
    // answers on its own. So the scene is checked before a frame is pumped —
    // the Basic template's Floor exists and carries geometry.
    //
    // JAHSHAKA_SELFTEST_BREAK_GROUND is the test-only arm that proves this bites
    // (app.engine_selftest_validation): it drops the floor's mesh, which leaves
    // the node exactly as a failed bake read does — a mesh path and no mesh.
    // Read here and nowhere else.
    const iris::ScenePtr scene = window.getScene();
    const iris::MeshNodePtr ground = findDefaultGround(scene);
    if (ground && qEnvironmentVariableIsSet("JAHSHAKA_SELFTEST_BREAK_GROUND"))
        ground->setMesh(iris::MeshPtr());   // a mesh path and no mesh: the parse/seed failure
    const iris::MeshPtr groundMesh = ground ? ground->getMesh() : iris::MeshPtr();
    if (!groundMesh || groundMesh->numVerts <= 0) {
        std::fprintf(stderr, "engine-selftest: the default scene's ground did not load (%s) — "
                             "a groundless scene is not the default scene; see the model "
                             "error in the log\n",
                     !ground ? "no Floor node" : qPrintable(QStringLiteral("mesh '%1' has no geometry")
                                                                .arg(ground->meshPath)));
        return 1;
    }
    std::fprintf(stderr, "engine-selftest: default scene: %d nodes, ground %d vertices\n",
                 countNodes(scene->getRootNode()) - 1, groundMesh->numVerts);

    // THE VALIDATION LAYER'S PROOF (TESTING-CLEANUP-2 H4; Engine::validation). One line, read by
    // app.engine_selftest_validation (tests/app/engine_selftest.sh): a layered run whose layer
    // never loaded prints no "Validation Error" and would otherwise read as clean.
    if (const auto eng = EngineHost::instance().engine()) {
        jahshaka::engine::ValidationStatus v;
        eng->request([&](jahshaka::engine::Engine &e) { v = e.validation(); });   // a REQUEST (U3 stage 3)
        QStringList layers;
        for (const std::string &l : v.layers) layers << QString::fromStdString(l);
        std::fprintf(stderr, "engine-selftest: validation requested %s active %s (vkCmdDraw -> %s; layers: %s)\n",
                     v.requested ? "yes" : "no", v.active ? "yes" : "no",
                     v.drawEntry.empty() ? "no Vulkan device" : v.drawEntry.c_str(),
                     layers.isEmpty() ? "none" : qPrintable(layers.join(QStringLiteral(", "))));
    }

    // THE SUN CONTACT ARM (PHOTON-RAYS-1): `JAHSHAKA_SELFTEST_SUN_CONTACT` turns
    // world.sunContact on for the default scene and for fixture B, so the four
    // hash lines of the row ON can be quoted beside the shipped (off) four. A
    // MEASUREMENT switch, not a mode: read here and nowhere else, and without
    // it this function runs exactly the verbs it always ran.
    const bool sunContactArm = qEnvironmentVariableIsSet("JAHSHAKA_SELFTEST_SUN_CONTACT");
    // THE SHORT RUN (app.engine_selftest_validation, PHOTON-7 stage 10; the row was 58-60 s against its 60 s at every
    // commit): the validation layer guards the Vulkan API the poses exercise, not their pictures - its hashes are printed,
    // never asserted - so the GENEROUS fixed frame counts before a settle shrink to a quarter (pose 2's document frames,
    // fixture B's settle frames with the rays and without, the mover's warm-up). Every settle to rest stays whole, so a
    // pose still reaches the same paths at rest. The shipped hashes are the plain run's, which this never touches.
    const bool shortRun = qEnvironmentVariableIsSet("JAHSHAKA_SELFTEST_SHORT");
    if (sunContactArm) {
        ScriptEngine *armHost = window.scripting();
        const ScriptResult r = armHost
            ? armHost->evaluate(QStringLiteral("world.sunContact({enabled:true}).enabled ? 'ok' : "
                                               "(function(){ throw new Error('refused'); })()"),
                                QStringLiteral("selftest-sun-contact"), true, 0, ScriptRunPolicy::Off)
            : ScriptResult();
        if (!armHost || !r.ok) {
            std::fprintf(stderr, "engine-selftest: the sun contact arm could not turn the row on\n");
            return 1;
        }
        std::fprintf(stderr, "engine-selftest: SUN CONTACT ARM - world.sunContact is ON\n");
    }

    // THE CLEAR AS THE SHOT SHOWS IT (SRGB-ENCODE-1): the view clears to the LINEAR
    // (0.10, 0.11, 0.14) and the shot is a display picture, so the guard compares
    // against the sRGB encode of that clear — (89, 93, 105) — not the linear bytes.
    const auto encode = [](double v) {
        return v <= 0.0031308 ? v * 12.92 : 1.055 * std::pow(v, 1.0 / 2.4) - 0.055;
    };
    const QColor clear = QColor::fromRgbF(float(encode(0.10)), float(encode(0.11)), float(encode(0.14)));
    const int tolerance = 2;
    const auto isPicture = [&](const QImage &im) {
        const QColor c = im.pixelColor(im.width() / 2, im.height() / 2);
        return qAbs(c.red() - clear.red()) > tolerance ||
               qAbs(c.green() - clear.green()) > tolerance ||
               qAbs(c.blue() - clear.blue()) > tolerance;
    };
    // THE HALVES (the lead's ruling, 2026-10-28: ONE ROW PER PROOF - app.engine_selftest_validation was a cap item at
    // 54-60 s, the validation layer's own cost on the six poses): JAHSHAKA_SELFTEST_POSES=default runs the default scene's
    // poses (1, 2, motion: with the on-screen view's resizes), =fixture pose pair B and the mover (the scripting verbs'
    // fixture); unset, all six - the shipped six-hash run, unchanged. Anything else is refused.
    const QByteArray posesSel = qgetenv("JAHSHAKA_SELFTEST_POSES");
    if (!posesSel.isEmpty() && posesSel != "default" && posesSel != "fixture") {
        std::fprintf(stderr, "engine-selftest: JAHSHAKA_SELFTEST_POSES='%s' - default, fixture or unset\n",
                     posesSel.constData());
        return 1;
    }
    const bool runDefault = posesSel != "fixture", runFixture = posesSel != "default";
    if (!runDefault || !runFixture)
        std::fprintf(stderr, "engine-selftest: the %s half of the poses (JAHSHAKA_SELFTEST_POSES)\n", posesSel.constData());

    if (runDefault) {
        // Forty frames on the fixed clock, the resizes delivered between them.
        QElapsedTimer clock;
        clock.start();
        // Resize twice on the way (the layout does this to the viewport in real use):
        // the engine must survive a swapchain rebuild without a stale depth buffer.
        QSize afterFirstResize, afterSecondResize;
        QSize widgetAfterFirst, widgetAfterSecond;
        for (int frame = 0; frame < 40; ++frame) {
            if (frame == 10) window.resize(1100, 760);
            if (frame == 25) window.resize(700, 520);
            if (frame == 20) { afterFirstResize  = window.viewport()->renderTargetSize();
                               widgetAfterFirst  = window.viewport()->asWidget()->size(); }
            if (frame == 35) { afterSecondResize = window.viewport()->renderTargetSize();
                               widgetAfterSecond = window.viewport()->asWidget()->size(); }
            app.processEvents();                                   // the resize, delivered
            window.viewport()->renderFrames(1, 1.0f / 60.0f);      // ONE frame, one clock step
        }
        app.processEvents();

        // On-screen coverage that does NOT assert pixels (MACOS_VIEWPORT_SPEC §5.1):
        // the pixel assertion below deliberately goes through a separate OFFSCREEN
        // view, so without this the selftest would pass just as happily with a blank
        // widget. Platforms where the on-screen path is a swapchain window must prove
        // the view is not offscreen and that it survived both resizes with a real size.
    //
    // LINUX TOO since the swapchain lane (deep audit area 7 F3). renderTargetSize()
    // used to report the values the widget had pushed down, so this block could only
    // ever have compared them with themselves; it now reads the live render target,
    // which is what makes the size comparison below an assertion rather than a
    // tautology. Windows joins when it grows a window backend.
    #if defined(Q_OS_MACOS) || defined(Q_OS_LINUX)
        if (window.viewport()->isOffscreen()) {
            std::fprintf(stderr, "engine-selftest: the editor viewport is OFFSCREEN — the on-screen "
                                 "window backend did not take\n");
            return 1;
        }
        if (afterFirstResize.isEmpty() || afterSecondResize.isEmpty()) {
            std::fprintf(stderr, "engine-selftest: viewport lost its render target across a resize "
                                 "(%dx%d then %dx%d)\n",
                         afterFirstResize.width(), afterFirstResize.height(),
                         afterSecondResize.width(), afterSecondResize.height());
            return 1;
        }
        // THE assertion: the render target tracks the widget. Not "the two resizes
        // produced different numbers" — a window manager is entitled to refuse a
        // resize, and then the widget did not change either and there is nothing to
        // report. What must never happen is the swapchain being a different size
        // from the window it presents into: that is the stale-swapchain state the
        // viewport gets stuck in when nothing but Ogre's OUT_OF_DATE self-heal is
        // driving the rebuild.
        if (afterFirstResize != widgetAfterFirst || afterSecondResize != widgetAfterSecond) {
            std::fprintf(stderr,
                         "engine-selftest: the render target did not follow the viewport across a "
                         "resize — target %dx%d vs widget %dx%d, then target %dx%d vs widget %dx%d\n",
                         afterFirstResize.width(), afterFirstResize.height(),
                         widgetAfterFirst.width(), widgetAfterFirst.height(),
                         afterSecondResize.width(), afterSecondResize.height(),
                         widgetAfterSecond.width(), widgetAfterSecond.height());
            return 1;
        }
        std::fprintf(stderr, "engine-selftest: on-screen view survived resizes: %dx%d then %dx%d "
                             "(widget %dx%d then %dx%d)\n",
                     afterFirstResize.width(), afterFirstResize.height(),
                     afterSecondResize.width(), afterSecondResize.height(),
                     widgetAfterFirst.width(), widgetAfterFirst.height(),
                     widgetAfterSecond.width(), widgetAfterSecond.height());
    #endif

        settleShotIfGathering(window);
        QImage img = window.viewport()->takeScreenshot(256, 256);
        if (img.isNull()) {
            std::fprintf(stderr, "engine-selftest: takeScreenshot returned a null image after %lld ms\n",
                         static_cast<long long>(clock.elapsed()));
            return 1;
        }
        if (!reportShotSettle(window, "pose 1")) return 1;
        if (!img.save(outPng, "PNG")) {
            std::fprintf(stderr, "engine-selftest: could not save %s\n", qPrintable(outPng));
            return 1;
        }
        const QColor centre = img.pixelColor(img.width() / 2, img.height() / 2);
        const bool differs = isPicture(img);
        std::fprintf(stderr, "engine-selftest: %dx%d image, centre pixel (%d,%d,%d), clear (%d,%d,%d) -> %s\n",
                     img.width(), img.height(), centre.red(), centre.green(), centre.blue(),
                     clear.red(), clear.green(), clear.blue(), differs ? "PASS" : "FAIL");
        const QString hash1 = fileSha256(outPng);
        std::fprintf(stderr, "engine-selftest: pose 1 sha256 %s (%s)\n",
                     qPrintable(hash1), qPrintable(outPng));
        if (!differs) return 1;
        // THE READ PICTURE IS OPAQUE (REDS-C8, the lead's ruling 22''): a picture read back carries no alpha of the
        // composite's (OgreView::readPixels forces 255, as the frame capture does) - the default scene's blended pixels
        // read 191 before it (215 of pose 1's), and the walk's coverage mark rides that channel.
        {
            const QImage rgba = img.convertToFormat(QImage::Format_RGBA8888);
            long long translucent = 0;
            for (int y = 0; y < rgba.height(); ++y) {
                const uchar *row = rgba.constScanLine(y);
                for (int x = 0; x < rgba.width(); ++x) translucent += row[x * 4 + 3] != 255u;
            }
            std::fprintf(stderr, "engine-selftest: pose 1 alpha: %lld pixel(s) below 255 (the presented frame is "
                                 "opaque) -> %s\n", translucent, translucent == 0 ? "PASS" : "FAIL");
            if (translucent != 0) return 1;
        }

        // ---- THE SECOND POSE (lane ENGINE-SMALL-B item 5) ----------------------
        //
        // WHY A SECOND POSE AT ALL. The hash CLAUDE.md's law is stated in describes
        // ONE picture of the default scene from ONE camera that has never moved, so
        // the whole camera-relative half of this renderer is outside it: a cascade
        // chain that has scrolled, a probe/field placement that has followed, and
        // the settle that a re-voxelisation owes are all invisible to it. Six lanes
        // in a row have had to prove "the hash is exact" about code whose subject
        // the hash cannot see. This adds the cheapest possible second observation:
        // the same scene, one camera move, one turn, settled, hashed.
        //
        // FIVE METRES AND A TURN, and the number is not arbitrary: the innermost
        // cascade's step at the default (Medium) tier is 5 m, so this crosses at
        // least cascade 0's step plane and re-centres it — the scroll path — while
        // the turn puts different geometry in front of the camera. The frames after
        // it are the SETTLE: the scheduler spends one cascade per frame and
        // LAMPREST-3's incremental settle pays one injection per frame after that,
        // so a short pump would hash a picture that is still converging (and would
        // be a flake, not a gate). 240 frames on the fixed clock is many times
        // what either owes.
        //
        // IT CANNOT MOVE THE FIRST POSE'S HASH: the first image is saved, read and
        // hashed above, and the second pose writes a SECOND FILE.
        const QString pose2Png = posePath(outPng);
        EditorCameraPose pose;
        pose.position = iris::Vec3(5.0f, 5.0f, 14.0f);
        pose.hasPosition = true;
        pose.lookAt = iris::Vec3(-2.0f, 0.5f, -3.0f);
        pose.hasLookAt = true;
        if (!window.viewport()->setCameraPose(pose)) {
            std::fprintf(stderr, "engine-selftest: the viewport refused the second pose — "
                                 "no editor camera\n");
            return 1;
        }
        if (!window.viewport()->canRenderFrames()) {
            std::fprintf(stderr, "engine-selftest: the viewport cannot render frames — "
                                 "the second pose cannot settle\n");
            return 1;
        }
        window.viewport()->renderFrames(shortRun ? 60 : 240, 1.0f / 60.0f);
        // ...AND UNTIL GI IS AT REST (PHOTON-FIELD-ROTATE-1): the 240 frames move the
        // document; the ONE settle predicate then decides when the picture has stopped
        // moving - the cascade steps, the chain's settle and the irradiance field's
        // refinement passes all paid. At dt 0, so the document's clock stays where
        // the 240 frames left it. (Pose 2 used to be captured at a fixed frame count
        // with a 23-40 frame margin over the field's convergence - determinism by
        // luck, not by construction.)
        int restFrames = 0;
        for (; restFrames < 4000 && !window.viewport()->giStatus().giAtRest; ++restFrames)
            window.viewport()->renderFrames(1, 0.0f);
        if (!window.viewport()->giStatus().giAtRest) {
            std::fprintf(stderr, "engine-selftest: pose 2's GI never came to rest (%d frames)\n",
                         restFrames);
            return 1;
        }
        std::fprintf(stderr, "engine-selftest: pose 2's GI at rest after %d frames\n", restFrames);
        app.processEvents();
        settleShotIfGathering(window);
        QImage img2 = window.viewport()->takeScreenshot(256, 256);
        if (img2.isNull() || !img2.save(pose2Png, "PNG")) {
            std::fprintf(stderr, "engine-selftest: could not take or save the second pose (%s)\n",
                         qPrintable(pose2Png));
            return 1;
        }
        if (!reportShotSettle(window, "pose 2")) return 1;
        const QColor centre2 = img2.pixelColor(img2.width() / 2, img2.height() / 2);
        const bool differs2 = isPicture(img2);
        const QString hash2 = fileSha256(pose2Png);
        std::fprintf(stderr, "engine-selftest: pose 2 sha256 %s (%s)\n",
                     qPrintable(hash2), qPrintable(pose2Png));
        std::fprintf(stderr, "engine-selftest: pose 2 (camera +5 m in x, turned, 240 frames + GI at rest): "
                             "%dx%d image, centre pixel (%d,%d,%d) -> %s\n",
                     img2.width(), img2.height(), centre2.red(), centre2.green(), centre2.blue(),
                     differs2 ? "PASS" : "FAIL");
        if (!differs2) return 1;
        // A MOVED CAMERA THAT PRODUCES THE SAME BYTES DID NOT MOVE. The pose could
        // be refused silently by a viewport that returns true and ignores it, and a
        // second hash equal to the first would then be a gate on nothing.
        if (!hash1.isEmpty() && hash1 == hash2) {
            std::fprintf(stderr, "engine-selftest: the two poses hash IDENTICALLY — the camera move "
                                 "did not take\n");
            return 1;
        }

        // ---- THE MOTION POSE (TESTING-CLEANUP-2 H5) -----------------------------
        // Poses 1 and 2 are pictures AT REST; every per-frame path the renderer runs while the camera
        // MOVES (the cascade scroll mid-step, the field's follow, a temporal history that has not
        // converged) is invisible to both. So a WALK: from pose 2's place, 0.1 m along -x per frame for
        // 30 frames on the fixed clock, the shot taken at the 30th with NO settle — a picture
        // in motion, deterministic because every frame before it is a counted, fixed-step frame.
        const QString motionPng = taggedPath(outPng, QStringLiteral("motion"));
        for (int step = 1; step <= 30; ++step) {
            EditorCameraPose walk;
            walk.position = iris::Vec3(5.0f - 0.1f * float(step), 5.0f, 14.0f);
            walk.hasPosition = true;
            walk.lookAt = iris::Vec3(-2.0f - 0.1f * float(step), 0.5f, -3.0f);
            walk.hasLookAt = true;
            window.viewport()->setCameraPose(walk);
            window.viewport()->renderFrames(1, 1.0f / 60.0f);
        }
        {   // MEASURING ARM (OLDWAYS-O1; reverted by its own commit): pose 2's shot at the hold, its fold published
            const auto g = window.viewport()->giStatus().gather;
            std::fprintf(stderr, "engine-selftest: ARM pose 2's own shot at the hold (read in the walk): starved diffuse "
                         "(relaxed) %d, starved rough %d (shot %s)\n", g.shotStarvedDiffuse, g.shotStarvedRough,
                         g.shotValid ? "valid" : "NOT VALID");
        }
        QImage imgMotion = window.viewport()->takeScreenshot(256, 256);
        if (imgMotion.isNull() || !imgMotion.save(motionPng, "PNG")) {
            std::fprintf(stderr, "engine-selftest: could not take or save the motion pose (%s)\n",
                         qPrintable(motionPng));
            return 1;
        }
        const QString hashMotion = fileSha256(motionPng);
        std::fprintf(stderr, "engine-selftest: pose motion sha256 %s (%s)\n",
                     qPrintable(hashMotion), qPrintable(motionPng));
        // THE SCROLLS THE TWO MOVING POSES PAID (ENGINE-UPGRADE-U5, the reader's decision 11 e): each a
        // count and the frames its slabs took - every one commits in its first frame here (the spread is a
        // pure function of the scene), which is why the hashes above hold; a change in these is a change in
        // when the voxels land.
        {
            const auto gi = window.viewport()->giStatus();
            for (int i = 0; i < gi.cascades.size(); ++i)
                std::fprintf(stderr, "engine-selftest: cascade %d: %llu scrolls over %llu chunk frames, %llu rebuilds\n", i,
                             (unsigned long long)gi.cascades[i].scrolls, (unsigned long long)gi.cascades[i].scrollFrames,
                             (unsigned long long)gi.cascades[i].rebuilds);
            // ...AND NO COMMIT WAITED ON A COMPILE'S WALL TIME (PHOTON-7 stage 2's read D3): the selftest's scenes compile in
            // the frame, so a scroll's commit lands on a frame count, never on how fast a background compile ran.
            std::fprintf(stderr, "engine-selftest: default scene's commit shader waits %llu (%s)\n",
                         (unsigned long long)gi.cascadeCommitShaderWaits, gi.cascadeCommitShaderWaits == 0 ? "PASS" : "FAIL");
            // THE SIDES' PASSES THAT WAITED ON THEIR RAY STRUCTURE (NO-RAY-CUT-1 stage 3): a count, read beside the hashes.
            std::fprintf(stderr, "engine-selftest: default scene's voxel sides: %llu dispatches, %llu waits\n",
                         (unsigned long long)gi.voxelSideDispatches, (unsigned long long)gi.voxelSideWaits);
            if (gi.cascadeCommitShaderWaits != 0) return 1;
        }
        if (!isPicture(imgMotion) || hashMotion == hash2) {
            std::fprintf(stderr, "engine-selftest: the motion pose is %s\n",
                         !isPicture(imgMotion) ? "the CLEAR COLOUR" : "pose 2's picture — the walk did not take");
            return 1;
        }

    }
    if (runFixture) {
        // ---- POSE PAIR B (lane FENCE-1) ---------------------------------------
        // See kFixtureBScript's header for what the fixture is and why each element
        // of it is there. It runs LAST and writes its own files, so it cannot move
        // poses 1 and 2: both are saved, read and hashed above.
        ScriptEngine *scripting = window.scripting();
        if (!scripting) {
            std::fprintf(stderr, "engine-selftest: no scripting host — fixture B is built through the "
                                 "verbs and cannot be built without one\n");
            return 1;
        }
        const auto runFixtureStep = [&](const char *source, const char *what) {
            // ScriptRunPolicy::Off, like `--script`: the driver takes no tick of its
            // own, so the ONLY frames drawn are the ones `editor.frame(n)` asks for.
            // That is what makes a hash of this fixture a statement about a frame
            // count rather than about how fast this box happens to be.
            const ScriptResult r = scripting->evaluate(QString::fromUtf8(source),
                                                      QStringLiteral("selftest-fixture-B"), true, 0,
                                                      ScriptRunPolicy::Off);
            if (!r.ok) {
                std::fprintf(stderr, "engine-selftest: fixture B (%s) failed: %s\n", what,
                             qPrintable(r.toString()));
                if (!r.stack.isEmpty()) std::fprintf(stderr, "%s\n", qPrintable(r.stack));
            }
            return r.ok;
        };
        // A REAL VIEWPORT FIRST. Pose 2 leaves the window at 700x520 and the
        // viewport at 726x131 — the two deliberate resizes above are a swapchain
        // test, and what they leave behind is a 131-pixel-tall view. Fixture B is
        // about SCREEN-SPACE reflections and a ray prepass that rides them, so it
        // gets a window of a stated size, and the size is part of the fence.
        // ...AND THE VIEW'S SIZE IS STATED, NOT LEFT TO THE LAYOUT'S HISTORY (URGENT #157). The window's size does not
        // fix the editor view's: the main window's layout keeps a regrown central width after a squeeze, so at
        // 1280x800 the view was 733x291 in a fresh window and 748x291 after pose 2's 700x520. The editor view's frames
        // are this scene's path - its traces stamp the cards' rest demand, so the resident set the mover's rest reads
        // is decided at the view's size - and the mover's hash differed by that size alone (122cb3a8 / 2d88c4ee;
        // measured: the window resizes with no frames drawn reproduced the six-pose run's whole residency sequence and
        // its hash). So the viewport widget is pinned at 748x291 (the six-pose record's own geometry) for the fixture,
        // and a view that does not render at it fails the run.
        window.resize(1280, 800);
        QWidget *fixtureView = window.viewport()->asWidget();
        const QSize kFixtureViewSize(748, 291);
        struct UnpinView {
            QWidget *w = nullptr;
            ~UnpinView() { if (w) { w->setMinimumSize(0, 0); w->setMaximumSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX); } }
        } unpinView{ fixtureView };
        if (fixtureView) fixtureView->setFixedSize(kFixtureViewSize);
        for (int frame = 0; frame < 12; ++frame) {
            app.processEvents();
            window.viewport()->renderFrames(1, 1.0f / 60.0f);
        }
        std::fprintf(stderr, "engine-selftest: fixture B renders at %dx%d (window 1280x800, the view pinned at %dx%d)\n",
                     window.viewport()->renderTargetSize().width(),
                     window.viewport()->renderTargetSize().height(), kFixtureViewSize.width(), kFixtureViewSize.height());
        if (window.viewport()->renderTargetSize() != kFixtureViewSize) {
            std::fprintf(stderr, "engine-selftest: fixture B's view is not at its stated %dx%d - its hashes would be "
                                 "another size's picture\n", kFixtureViewSize.width(), kFixtureViewSize.height());
            return 1;
        }

        // The arm's row, set before the fixture's 300 settling frames so B1 is
        // taken after the same frame count as the shipped one.
        QByteArray fixtureB(kFixtureBScript);
        if (shortRun) fixtureB.replace("editor.frame(300);", "editor.frame(75);");
        if (sunContactArm)
            fixtureB.replace(shortRun ? "editor.frame(75);" : "editor.frame(300);",
                             shortRun ? "world.sunContact({ enabled: true });\neditor.frame(75);"
                                      : "world.sunContact({ enabled: true });\neditor.frame(300);");
        if (!runFixtureStep(fixtureB.constData(), "build + settle")) return 1;
        app.processEvents();
        if (window.viewport()->renderTargetSize() != kFixtureViewSize) {   // (the project's panels opened around it)
            std::fprintf(stderr, "engine-selftest: fixture B's view left its stated %dx%d (%dx%d) after the build\n",
                         kFixtureViewSize.width(), kFixtureViewSize.height(),
                         window.viewport()->renderTargetSize().width(), window.viewport()->renderTargetSize().height());
            return 1;
        }

        // THE GRADE IS PART OF THE FENCE, and this is the one thing about fixture B
        // that had to be discovered rather than designed.
        //
        // `takeScreenshot(w, h)` is the TONEMAP grade (EngineSceneViewport's
        // two-argument door: the deterministic filmic grade at the scene's exposure,
        // display-encoded since SRGB-ENCODE-1, and nothing else). Poses 1 and 2 are
        // such shots, and that is right for them: they are exactly reproducible.
        // But that minimal chain has no SSR prepass, and the RAY tier rides that
        // prepass — measured on this tree: a fixture B with a glossy floor, a
        // mirror pillar and the ray tier on hashed IDENTICALLY with rays on and off
        // in the minimal grade, 0 of 65,536 pixels different. Such a hash
        // structurally cannot see the half of this renderer PHOTON's P3 and P5
        // exist to change.
        //
        // So B1 and the mover are the VIEWPORT grade: the scene's whole chain — SSAO, SSR, the
        // ray tier, bloom, SMAA, the looks stack, HDR and the tonemap — with the
        // exposure RE-SEEDED from the description rather than carried over from the
        // on-screen view. `Scene` would have been the other candidate and is the
        // wrong one here: it pins the shot to the on-screen view's MEASURED exposure,
        // which is a temporal filter's state, and a fence may not depend on one.
        // Viewport is deterministic by construction (`resetExposureHistory`).
        const QString b1Png = taggedPath(outPng, QStringLiteral("B1"));
        settleShotIfGathering(window);
        QImage imgB1 = window.viewport()->takeScreenshot(256, 256,
                                                         IEditorViewport::ScreenshotGrade::Viewport);
        if (imgB1.isNull() || !imgB1.save(b1Png, "PNG")) {
            std::fprintf(stderr, "engine-selftest: could not take or save pose B1 (%s)\n",
                         qPrintable(b1Png));
            return 1;
        }
        if (!reportShotSettle(window, "pose B1")) return 1;
        const QString hashB1 = fileSha256(b1Png);
        std::fprintf(stderr, "engine-selftest: pose B1 (rays) sha256 %s (%s)\n",
                     qPrintable(hashB1), qPrintable(b1Png));
        if (!isPicture(imgB1)) {
            std::fprintf(stderr, "engine-selftest: fixture B rendered the CLEAR COLOUR — the fixture "
                                 "did not reach the screen\n");
            return 1;
        }
        // ---- THE MOVER POSE (TESTING-CLEANUP-2 H5) ------------------------------
        // B1 is a still fixture: the moving-object paths (the march's object motion, the trace's
        // mover branches, the velocity a history reprojects by) never run in it. Settled on the fixed
        // clock, then a glossy sphere crosses the floor 0.1 m per frame for 30
        // editor frames (the moving paths run there), and the VIEWPORT-grade shot is the scene AT REST
        // after the motion: the picture service settles a gathering scene (EngineSceneViewport::
        // takeScreenshot), and the settle is reported and must end at rest, as B1's.
        QByteArray fixtureMover(kFixtureMoverScript);
        if (shortRun) fixtureMover.replace("editor.frame(120);", "editor.frame(30);");
        if (!runFixtureStep(fixtureMover.constData(), "mover")) return 1;
        app.processEvents();
        const QString moverPng = taggedPath(outPng, QStringLiteral("mover"));
        QImage imgMover = window.viewport()->takeScreenshot(256, 256,
                                                            IEditorViewport::ScreenshotGrade::Viewport);
        if (imgMover.isNull() || !imgMover.save(moverPng, "PNG")) {
            std::fprintf(stderr, "engine-selftest: could not take or save the mover pose (%s)\n",
                         qPrintable(moverPng));
            return 1;
        }
        if (!reportShotSettle(window, "pose mover")) return 1;
        const QString hashMover = fileSha256(moverPng);
        std::fprintf(stderr, "engine-selftest: pose mover sha256 %s (%s)\n",
                     qPrintable(hashMover), qPrintable(moverPng));
        if (!isPicture(imgMover) || hashMover == hashB1) {
            std::fprintf(stderr, "engine-selftest: the mover pose is %s\n",
                         !isPicture(imgMover) ? "the CLEAR COLOUR" : "B1's picture — the sphere did not reach it");
            return 1;
        }
        {   // MEASURING ARM (OLDWAYS-O1, the lead's ruling 2026-12-11; reverted by its own commit), after every hash:
            // (1) the mover shot's starved-at-hold count (its fold publishes on the next frames); (2) THE CONVERGED
            // REFERENCE of the mover pose: the same shot with a probe every 2 px (gather.stride's floor) and a 512-frame
            // rest, kept beside the lane's look pairs.
            window.viewport()->renderFrames(2, 0.0f);
            const auto g = window.viewport()->giStatus().gather;
            std::fprintf(stderr, "engine-selftest: ARM pose mover's own shot at the hold: starved diffuse (relaxed) %d, "
                         "starved rough %d (shot %s)\n", g.shotStarvedDiffuse, g.shotStarvedRough,
                         g.shotValid ? "valid" : "NOT VALID");
            const ScriptResult a = scripting->evaluate(
                QStringLiteral("[engine.arm('gather.stride', 2), engine.arm('gather.restFrames', 512)].join(' ')"),
                QStringLiteral("selftest-reference-arm"), true, 0, ScriptRunPolicy::Off);
            std::fprintf(stderr, "engine-selftest: ARM reference (gather.stride 2, restFrames 512): %s (%s)\n",
                         a.ok ? "ok" : "REFUSED", qPrintable(a.value.toString()));
            const QString refPng = QDir::homePath() + QStringLiteral("/Developer/spikes/oldways-o1/six/ref.mover.png");
            QImage imgRef = window.viewport()->takeScreenshot(256, 256, IEditorViewport::ScreenshotGrade::Viewport);
            const bool saved = !imgRef.isNull() && imgRef.save(refPng, "PNG");
            std::fprintf(stderr, "engine-selftest: ARM reference mover shot settled %d frames, %s, %s -> %s\n",
                         window.viewport()->lastScreenshotSettleFrames(),
                         window.viewport()->lastScreenshotAtRest() ? "at rest" : "AT THE CAP",
                         saved ? "saved" : "NOT SAVED", qPrintable(refPng));
            scripting->evaluate(QStringLiteral("engine.arm('gather.stride', 0); engine.arm('gather.restFrames', 0)"),
                                QStringLiteral("selftest-reference-arm-off"), true, 0, ScriptRunPolicy::Off);
        }
    }
    // THE RAYS ARE LIVE OR THE SELF-TEST FAILS (the minimum GPU has Vulkan ray query, CODING_RULES § 1): every
    // pose above is the ray tier's picture, and a run without it hashes something else. The engine is the
    // authority: a host-side guess would be a second source of truth.
    {
        bool raysLive = false;
        if (const auto eng = EngineHost::instance().engine())
            raysLive = eng->rayQueryAvailable();
        std::fprintf(stderr, "engine-selftest: rays live %s\n", raysLive ? "PASS" : "FAIL");
        if (!raysLive) return 1;
    }
    // THE PICTURES ARE COMPLETE (ASYNC-SHADERS-1): no frame of the selftest drew the background
    // compiler's placeholder or skipped a draw for a shader still building. Its views compile
    // inside the frame (they never turn View::setAsyncShaders on), so anything else here means
    // a placeholder could reach a hash.
    if (const auto eng = EngineHost::instance().engine()) {
        const jahshaka::engine::AsyncShaderStats a = eng->published().shaders;
        const unsigned long long ph = a.placeholderDraws - asyncAtStart.placeholderDraws;
        const unsigned long long skips = a.pendingSkips - asyncAtStart.pendingSkips;
        std::fprintf(stderr, "engine-selftest: placeholder draws %llu, pending skips %llu (%s)\n",
                     ph, skips, ph == 0 && skips == 0 ? "PASS" : "FAIL");
        if (ph != 0 || skips != 0) return 1;
        // THE PICTURES ARE WHOLE FRAMES TOO (COLD-BOOT-1): every frame of the selftest ran on the Complete pace. The pace is
        // in force until set again (Engine::setFramePace), so a caller that held Streaming and never gave Complete back -
        // the startup gate did, and a later arm then built a stage a frame - shows here, whoever it is.
        const unsigned long long streaming = eng->published().streamingFrames - streamingAtStart;
        std::fprintf(stderr, "engine-selftest: frames on the Streaming pace %llu (%s)\n", streaming,
                     streaming == 0 ? "PASS" : "FAIL");
        if (streaming != 0) return 1;
    }
    if (runFixture) {
        // ...and fixture B's commits waited on no compile either (read D3).
        {
            const auto gi = window.viewport()->giStatus();
            std::fprintf(stderr, "engine-selftest: fixture B's commit shader waits %llu (%s)\n",
                         (unsigned long long)gi.cascadeCommitShaderWaits, gi.cascadeCommitShaderWaits == 0 ? "PASS" : "FAIL");
            // (a waiting side keeps its last value: no fallback exists to dispatch - source.no_ray_route v3 holds it)
            std::fprintf(stderr, "engine-selftest: fixture B's voxel sides: %llu dispatches, %llu waits\n",
                         (unsigned long long)gi.voxelSideDispatches, (unsigned long long)gi.voxelSideWaits);
            if (gi.cascadeCommitShaderWaits != 0) return 1;
        }
    }
    // THE BOOT's COMPILE REPORT ON STDOUT (SHADER-SYSTEM-1 stage 8: the warm-up prints it - scripts/warm-app-cache.sh shows
    // the line of every process it boots): app.compileReport()'s totals and cache-layer reads with its entries COUNTED (4096
    // entries are no line), the projection tests/support/warm_tier.js and warm_report.js print. A RESULT, never a log line.
    if (ScriptEngine *scripting = window.scripting()) {
        const ScriptResult r = scripting->evaluate(
            QStringLiteral("(r => JSON.stringify({feedback: r.feedback, cap: r.cap, dropped: r.dropped, entries: r.entries.length, "
                           "totals: r.totals, layers: r.layers}))(app.compileReport())"),
            QStringLiteral("selftest-compile-report"), true, 0, ScriptRunPolicy::Off);
        if (!r.ok) {
            std::fprintf(stderr, "engine-selftest: the compile report could not be read: %s\n", qPrintable(r.toString()));
            return 1;
        }
        std::printf("compile-report: %s\n", qPrintable(r.value.toString()));
        std::fflush(stdout);
    }
    // EVERY SHADER COMPILED (URGENT #83): the engine logs a program that fails to compile and survives it, so a
    // compute job whose shader fails never dispatches and the pictures above are merely wrong - a piece left out of
    // the light injection's list moved three hashes while every line here read PASS. Counted since the boot.
    if (const auto eng = EngineHost::instance().engine()) {
        const unsigned long long failed = eng->published().shaders.compileErrors;
        std::fprintf(stderr, "engine-selftest: shader compile failures %llu (%s)\n", failed,
                     failed == 0 ? "PASS" : "FAIL");
        if (failed != 0) return 1;
    }
    return 0;
}
