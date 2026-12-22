// The Assets page viewer on the engine, headless: a cube with a coloured
// PbrMaterial goes through EngineAssetScene (assets Scene + SceneMirror +
// the preview document and its orbit camera) into an offscreen View. The cube
// must fill the centre from the framing camera with the corner showing the
// background; orbiting 180 degrees must change the picture but keep the cube
// at the centre; a second material colour must show; the RTT preview must
// match the view; release() must detach cleanly.
#include "../support/previewdump.h"
#include "irisgl/document/srgbcolor.h"
#include "../../irisgl/tests/support/thumbnailgrade.h"

#include "../support/testmesh.h"
#include "irisgl/core/math/vec.h"
#include <QGuiApplication>
#include <QColor>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

#include "irisgl/irisglfwd.h"
#include "irisgl/document/scenegraph/scene.h"
#include "irisgl/document/scenegraph/scenenode.h"
#include "irisgl/document/scenegraph/meshnode.h"
#include "irisgl/document/scenegraph/cameranode.h"
#include "irisgl/document/materials/pbrmaterial.h"
#include "irisgl/document/scenegraph/lightnode.h"
#include "irisgl/core/math/quat.h"
#include "jahshaka/engine/Engine.h"
#include "jahshaka/engine/Pictures.h"
#include "jahshaka/engine/Published.h"
#include "../../irisgl/tests/support/enginetesthelpers.h"
#include "bridge/engineassetscene.h"
#include "viewport/previewframing.h"
#include "io/skyassetdefinition.h"
#include <QDir>
#include <QHash>
#include <QImage>
#include <QJsonObject>

using namespace jahshaka::engine;
static int failures = 0;
#define CHECK(cond, msg) do { if (cond) std::printf("ok:   %s\n", msg); else { std::printf("FAIL: %s\n", msg); ++failures; } } while (0)

// The preview document's sky is (25,25,25): dark grey, no hue.
static bool isBackground(const Colour &c)
{
    return c.r < 0.2f && c.g < 0.2f && c.b < 0.2f && std::fabs(c.r - c.g) < 0.05f && std::fabs(c.g - c.b) < 0.05f;
}
static bool isRed(const Colour &c)   { return c.r > 0.12f && c.r > c.b * 1.5f && c.r > c.g * 1.5f; }
static bool isGreen(const Colour &c) { return c.g > 0.12f && c.g > c.r * 1.5f && c.g > c.b * 1.5f; }
static Colour at(const Image &i, int x, int y) { return i.at(unsigned(x), unsigned(y)); }
static void show(const char *tag, const Image &i, int x, int y)
{
    previewdump::save(tag, i);
    const Colour c = at(i, x, y), k = at(i, 2, 2);
    std::printf("    %-34s (%d,%d) %3.0f %3.0f %3.0f   corner %3.0f %3.0f %3.0f\n", tag, x, y,
                c.r*255, c.g*255, c.b*255, k.r*255, k.g*255, k.b*255);
}
static int maxAbsDiff(const Image &a, const Image &b)
{
    float d = 0;
    for (unsigned y = 0; y < a.height; ++y) for (unsigned x = 0; x < a.width; ++x) {
        const Colour p = a.at(x, y), q = b.at(x, y);
        d = std::max({d, std::fabs(p.r - q.r), std::fabs(p.g - q.g), std::fabs(p.b - q.b)});
    }
    return int(d * 255);
}
static Image render(EngineAssetScene &assets, Engine &engine, View *view, int frames)
{
    for (int i = 0; i < frames; ++i) {
        assets.step(1.0f / 60.0f, int(view->published().width), int(view->published().height));
        enginetest::frames(engine, 1);
    }
    Image img;
    view->readPixels(img);
    return img;
}
static Image fromQImage(const QImage &q)
{
    Image img;
    if (q.isNull()) return img;
    const QImage rgba = q.convertToFormat(QImage::Format_RGBA8888);
    img.width = unsigned(rgba.width()); img.height = unsigned(rgba.height());
    img.rgba.assign(rgba.constBits(), rgba.constBits() + size_t(rgba.sizeInBytes()));
    return img;
}

int main(int argc, char **argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QGuiApplication app(argc, argv);
    // The preview docks' and the VR slot's seed keys, from the fixture files
    // (the app reads them from its seeded library; tests/support/testmesh.h).
    testmesh::installShippedResolver();

    const auto cfg = enginetest::testEngineConfig("test_engine_asset_viewer-ogre.log");
    std::string err;
    std::shared_ptr<Engine> engine = Engine::create(cfg, err);
    CHECK(engine != nullptr, "engine created");
    if (!engine) { std::printf("    %s\n", err.c_str()); return 1; }

    // The editor viewport exists first in the app; the assets page is another
    // view and another scene on the same engine.
    const int W = 128, H = 128;
    View *editorView = engine->createOffscreenView("editor", 64, 64, Colour(0, 0, 0), jahshaka::engine::OffscreenContract::Live);
    Scene *editorScene = engine->createScene("editor");
    editorView->setScene(editorScene);
    View *view = engine->createOffscreenView("assets", W, H, Colour(0, 0, 1), jahshaka::engine::OffscreenContract::Live);
    CHECK(view != nullptr, "offscreen assets view");
    if (!view) return 1;

    {
        EngineAssetScene assets(engine);
        CHECK(!!assets.document() && !!assets.camera(), "preview document and camera built without GL");
        CHECK(assets.attach(view), "assets scene attached to the view");
        CHECK(view->scene() == assets.engineScene(), "the view renders the ASSETS scene");
        CHECK(assets.engineScene() != editorScene, "the assets scene is its own scene on the engine");

        // ---- 1. preview a mesh with a coloured material ----
        // A hierarchy, as a library model is: the cube plus a small marker cube
        // off to its front-right, so the view from behind is a different picture
        // (a lone cube looks the same from either side).
        auto cube = iris::SceneNode::create();
        cube->setName("model");
        auto red = iris::PbrMaterial::create();
        red->setBaseColor(iris::SrgbColor(204, 40, 30));
        auto body = iris::MeshNode::create();
        body->setName("cube");
        body->setMesh(testmesh::load(":assets/models/cube.obj"));
        CHECK(!!body->getMesh(), "cube.obj loaded into the document (no GL)");
        body->setMaterial(red);
        cube->addChild(body);
        auto marker = iris::MeshNode::create();
        marker->setName("marker");
        marker->setMesh(testmesh::load(":assets/models/cube.obj"));
        marker->setMaterial(red);
        marker->setLocalScale(iris::Vec3(0.3f, 0.3f, 0.3f));
        marker->setLocalPos(iris::Vec3(1.6f, -0.7f, 1.6f));
        cube->addChild(marker);
        assets.setSubject(cube, false, true);
        assets.resetCamera();
        CHECK(assets.subject() == cube, "the model is the previewed subject");
        CHECK(cube->getLocalPos().y() < -3.0f, "the subject was dropped onto the floor (y = -5 - min)");

        Image front = render(assets, *engine, view, 3);
        CHECK(front.width == unsigned(W) && front.height == unsigned(H), "readback has the view's size");
        show("cube, framing camera", front, W / 2, H / 2);
        CHECK(isRed(at(front, W / 2, H / 2)), "centre pixel is dominated by the material colour");
        CHECK(isBackground(at(front, 2, 2)), "corner is the preview background (25,25,25)");
        // THE SHOT IS A TILE, NOT THE INSTRUMENT (SRGB-ENCODE-1): renderImage is
        // the sky asset's thumbnail path (assetview -> engineassetviewer ->
        // EngineAssetScene::renderImage), and it takes the thumbnail grade,
        // display-encoded — the subject's centre reads the grade's code for the
        // light the instrument view above reads there (the same pose and scene).
        {
            const QImage shot = assets.renderImage(W, H);
            // The film runs on the COLOUR (IMAGE-1: Unreal's, in ACEScg): the whole
            // instrument colour goes in, its red channel is compared.
            const Colour ci = at(front, W / 2, H / 2);
            const int inst[3] = { int(ci.r * 255.0f + 0.5f), int(ci.g * 255.0f + 0.5f),
                                  int(ci.b * 255.0f + 0.5f) };
            const int instrument = inst[0];
            const int got = shot.isNull() ? -1 : shot.pixelColor(W / 2, H / 2).red();
            double lo = 0.0, hi = 0.0;
            const bool ok = thumbgrade::matchesRGB(got, inst, 0, assets.document()->exposure, &lo, &hi);
            std::printf("    asset shot centre red: %d (the thumbnail grade of the instrument's %d: "
                        "%.1f..%.1f)\n", got, instrument, lo, hi);
            CHECK(!shot.isNull() && ok,
                  "SRGB-ENCODE-1: the asset shot (the sky tile's path) is the thumbnail grade, "
                  "display-encoded, like every other tile");
        }
        // THE GROUND IS THE EDITOR'S GROUND PLANE WIDGET (WORLD-MODEL-1): on for the
        // lit backdrop, 5 m down where the subject stands, and it fills the bottom
        // of the frame; the dark backdrops take it away.
        {
            float gh = 0.0f;
            const bool shown = assets.groundPlaneShown(&gh);
            std::printf("    ground plane: shown %d at y = %.2f; bottom-left pixel %.3f %.3f %.3f\n",
                        int(shown), double(gh), double(at(front, 2, H - 3).r),
                        double(at(front, 2, H - 3).g), double(at(front, 2, H - 3).b));
            CHECK(shown && std::fabs(gh + 5.0f) < 1e-4f,
                  "the Assets module shows the Ground plane widget, at y = -5 m");
        }
        const iris::Vec3 camPos = assets.camera()->getLocalPos();
        std::printf("    camera %.2f %.2f %.2f\n", double(camPos.x()), double(camPos.y()), double(camPos.z()));
        CHECK(std::fabs(camPos.y() - cube->getLocalPos().y()) < 1.0f, "camera framed at the subject's height");

        // ---- 2. orbit 180 degrees: a different picture, still the cube at the centre ----
        assets.orbit(180.0f, 0.0f);
        Image back = render(assets, *engine, view, 3);
        const iris::Vec3 camBack = assets.camera()->getLocalPos();
        std::printf("    camera %.2f %.2f %.2f\n", double(camBack.x()), double(camBack.y()), double(camBack.z()));
        // Opposite side of the pivot: the two positions straddle the model's
        // footprint and are a full diameter apart.
        const iris::Vec3 mid = (camPos + camBack) * 0.5f;
        CHECK(std::fabs(mid.x()) < 2.0f && std::fabs(mid.z()) < 2.0f && (camBack - camPos).length() > 10.0f,
              "camera moved to the opposite side of the pivot");
        show("cube after 180 deg orbit", back, W / 2, H / 2);
        const int diff = maxAbsDiff(front, back);
        std::printf("    max |front - back| = %d\n", diff);
        CHECK(diff > 20, "the picture changed after the orbit");
        CHECK(isRed(at(back, W / 2, H / 2)), "centre is still the mesh after the orbit");
        CHECK(isBackground(at(back, 2, 2)), "corner is still the background after the orbit");

        // The mouse path: a left drag turns the orbit the same way.
        assets.mouseDown(Qt::LeftButton);
        assets.mouseMove(360, 0);          // 360 px * 0.5 deg/px = 180 deg
        assets.mouseUp(Qt::LeftButton);
        Image dragged = render(assets, *engine, view, 3);
        const int backAgain = maxAbsDiff(front, dragged);
        std::printf("    max |front - after drag| = %d\n", backAgain);
        CHECK(backAgain <= 12, "a 180 degree left drag brings the first picture back");

        // ---- 3. a second material on the preview sphere ----
        auto green = iris::PbrMaterial::create();
        green->setBaseColor(iris::SrgbColor(30, 200, 40));
        auto ball = assets.setMaterialSubject(std::static_pointer_cast<iris::Material>(green));
        assets.resetCamera();
        CHECK(!!ball && assets.subject() == ball, "the material ball replaced the cube as the subject");
        CHECK(!cube->hasParent(), "the previous subject left the document");
        Image mat = render(assets, *engine, view, 3);
        show("second material on the sphere", mat, W / 2, H / 2);
        CHECK(isGreen(at(mat, W / 2, H / 2)), "centre shows the second material's colour");
        CHECK(!isRed(at(mat, W / 2, H / 2)), "the first colour is gone");

        // ---- 4. the RTT preview (takeScreenshot) matches the view ----
        QImage shot = assets.renderImage(W, H);
        CHECK(!shot.isNull() && shot.width() == W && shot.height() == H, "renderImage gives an image of the requested size");
        if (!shot.isNull()) {
            Image s = fromQImage(shot);
            show("renderImage", s, W / 2, H / 2);
            CHECK(isGreen(at(s, W / 2, H / 2)), "the preview image shows the material");
            CHECK(isBackground(at(s, 2, 2)), "the preview image's corner is the background");
            CHECK(view->scene() == assets.engineScene(), "the temporary shot view left the page's view alone");
        }
        QImage big = assets.renderImage(256, 96);
        CHECK(big.width() == 256 && big.height() == 96, "renderImage honours an arbitrary size");

        // ---- 5. scale must not break the preview (ASSETS_AUDIT.md findings 3 + 4) ----
        // 5a. the framing math itself: world bounds include node scale.
        auto giant = iris::MeshNode::create();
        giant->setName("giant");
        giant->setMesh(testmesh::load(":assets/models/cube.obj"));
        auto blue = iris::PbrMaterial::create();
        blue->setBaseColor(iris::SrgbColor(30, 60, 220));
        giant->setMaterial(blue);
        giant->setLocalScale(iris::Vec3(200.0f, 200.0f, 200.0f));
        const iris::AABB gbox = preview::worldBoundingBox(giant);
        std::printf("    giant world box %.1f x %.1f x %.1f\n",
                    double(gbox.getSize().x()), double(gbox.getSize().y()), double(gbox.getSize().z()));
        CHECK(gbox.getSize().x() > 300.0f && gbox.getSize().y() > 300.0f,
              "worldBoundingBox includes node scale (unscaled cube is ~2 units)");

        // 5b. a huge model (world radius ~346, a cm-scaled glb) is framed ~1000
        // units out — beyond iris's default farClip of 500 — and must be seen.
        assets.setSubject(giant, false, true);
        assets.resetCamera();
        const float gr = gbox.getMinimalEnclosingSphere().radius;
        const float gdist = preview::framingDistance(gr, assets.camera()->angle);
        std::printf("    radius %.1f framed at %.1f  near %.2f far %.1f\n", double(gr), double(gdist),
                    double(assets.camera()->nearClip), double(assets.camera()->farClip));
        CHECK(gdist > 500.0f, "the framing distance really is past the old far plane");
        CHECK(assets.camera()->farClip > gdist + gr, "far plane follows the framing distance");
        CHECK(assets.camera()->nearClip < gdist - gr, "near plane leaves the subject in front of it");
        Image huge = render(assets, *engine, view, 3);
        show("giant cube (scale 200)", huge, W / 2, H / 2);
        CHECK(at(huge, W / 2, H / 2).b > 0.12f && at(huge, W / 2, H / 2).b > at(huge, W / 2, H / 2).r * 1.5f,
              "a huge model is visible at the centre (not far-clipped)");
        CHECK(isBackground(at(huge, 2, 2)), "the huge model is framed inside the view");
        // ...and the dark backdrop takes the Ground plane away (WORLD-MODEL-1). Last,
        // because a backdrop switch also moves the fog and shadows the checks above read.
        assets.setBackdrop(1);
        Image dark = render(assets, *engine, view, 3);
        const Colour withPlane = at(huge, 2, H - 3), without = at(dark, 2, H - 3);
        std::printf("    bottom-left: %.3f %.3f %.3f with the plane, %.3f %.3f %.3f on the dark backdrop\n",
                    double(withPlane.r), double(withPlane.g), double(withPlane.b),
                    double(without.r), double(without.g), double(without.b));
        CHECK(!assets.groundPlaneShown() && isBackground(without),
              "a dark backdrop takes the ground plane away (the bottom corner is background)");
        CHECK(std::fabs(withPlane.r - without.r) + std::fabs(withPlane.g - without.g) +
                  std::fabs(withPlane.b - without.b) > 0.02f,
              "...and that corner WAS the ground plane before (it changed)");

        // 5c. the lotus trap: framing a scaled model from its UNSCALED radius
        // put the camera inside/nowhere near it. A cube scaled x3 (world radius
        // ~5.2) framed from the raw mesh radius (~1.7 -> dist 5) has the camera
        // inside the model; the world-space framing backs off ~15 units.
        auto scaled = iris::MeshNode::create();
        scaled->setName("scaled");
        scaled->setMesh(testmesh::load(":assets/models/cube.obj"));
        scaled->setMaterial(red);
        scaled->setLocalScale(iris::Vec3(3.0f, 3.0f, 3.0f));
        assets.setSubject(scaled, false, true);
        assets.resetCamera();
        const iris::Vec3 spivotCam = assets.camera()->getLocalPos();
        Image sm = render(assets, *engine, view, 3);
        show("cube (scale 3)", sm, W / 2, H / 2);
        CHECK(isRed(at(sm, W / 2, H / 2)), "a scaled model is framed from its world-space bounds");
        CHECK(isBackground(at(sm, 2, 2)), "and fits inside the view (camera not inside the model)");
        const iris::AABB sbox = preview::worldBoundingBox(scaled);
        CHECK((spivotCam - sbox.getCenter()).length() > sbox.getMinimalEnclosingSphere().radius,
              "the camera stands outside the scaled model");

        // ---- 7. SKY ASSETS preview on every type (VISUAL_PARITY re-audit F1) ----
        // EngineAssetViewer::applyJafSky used to handle colour/equirect/gradient
        // and drop REALISTIC and CUBEMAP behind a stale "not on the engine yet"
        // comment, so those two library assets previewed as a FLAT BACKGROUND.
        // The switch is skyassets::applyToScene now — exactly what the viewer
        // calls, with only the guid->path lambda left on its side — so this
        // drives the shipped code path with a fixture store on disk.
        {
            auto doc = assets.document();
            assets.setSubject(iris::SceneNodePtr(), false, true);   // sky only

            // A sky asset's blob is the same per-type block the scene format
            // stores. Realistic: the planet's atmosphere's dials
            // (SKY-ATMOSPHERE-1) — a preset that still carries a retired
            // model's keys is simply not read: it opens at the defaults, like
            // any other absent key.
            QJsonObject realistic;
            realistic["aerialScale"] = 0.8;
            realistic["groundAlbedo"] = 0.15;
            realistic["rayleighScale"] = 1.2;
            CHECK(skyassets::applyToScene(doc, iris::SkyType::REALISTIC, realistic,
                                          [](const QString &) { return QString(); }),
                  "sky asset: a REALISTIC definition applies to the preview document");
            CHECK(doc->skyType == iris::SkyType::REALISTIC &&
                  std::fabs(doc->skyRealistic.aerialScale - 0.8f) < 1e-4f &&
                  std::fabs(doc->skyRealistic.rayleighScale - 1.2f) < 1e-4f,
                  "sky asset: the realistic keys land on the document");
            // A key the definition does not carry lands on the model's
            // default, never on an uninitialised float (sunHaze was one).
            CHECK(std::fabs(doc->skyRealistic.sunHaze
                            - iris::SkyRealistic::defaults().sunHaze) < 1e-4f,
                  "sky asset: an absent sunHaze key is the default (1), not garbage");
            // The preview's own sun: the sky takes its direction from the
            // scene's first directional light and from nowhere else.
            {
                auto previewSun = iris::LightNode::create();
                previewSun->setLightType(iris::LightType::Directional);
                previewSun->setName("sun");
                previewSun->setLocalRot(iris::Quat::fromEulerAngles(-65.0f, 180.0f, 0.0f));
                doc->getRootNode()->addChild(previewSun);
            }

            Image sky = render(assets, *engine, view, 4);
            show("realistic sky asset", sky, W / 2, 4);
            // NOT A FLAT BACKGROUND: an analytic sky is a gradient with a sun in
            // it, so the picture must vary top to bottom AND must not be the
            // preview's (25,25,25) clear colour anywhere along that line.
            float lo = 2.0f, hi = -1.0f;
            bool anyNonBackground = false;
            for (unsigned y = 0; y < sky.height; ++y) {
                const Colour c = sky.at(unsigned(W / 2), y);
                const float l = (c.r + c.g + c.b) / 3.0f;
                lo = std::min(lo, l); hi = std::max(hi, l);
                if (!isBackground(c)) anyNonBackground = true;
            }
            std::printf("    %-34s luminance %.3f..%.3f\n", "realistic sky column", lo, hi);
            CHECK(anyNonBackground, "realistic sky asset renders something (not the flat background)");
            CHECK(hi - lo > 0.05f, "realistic sky asset has a real vertical gradient");

            // Cubemap: six texture-asset guids under their face roles, resolved
            // to files by the caller's lambda (the Database/CAS join in the app).
            const QString dir = QDir::current().absolutePath();
            struct Face { const char *role; QColor colour; };
            const Face faces[6] = {
                { "front",  QColor(255,  40,  40) }, { "back",   QColor( 40, 255,  40) },
                { "top",    QColor( 40,  40, 255) }, { "bottom", QColor(255, 255,  40) },
                { "left",   QColor(255,  40, 255) }, { "right",  QColor( 40, 255, 255) },
            };
            QJsonObject cubemap;
            QHash<QString, QString> store;
            for (const Face &f : faces) {
                const QString guid = QStringLiteral("guid-face-%1").arg(QLatin1String(f.role));
                const QString path = QDir(dir).filePath(QStringLiteral("skyasset_%1.png").arg(QLatin1String(f.role)));
                QImage im(32, 32, QImage::Format_RGBA8888);
                im.fill(f.colour);
                im.save(path);
                cubemap[QLatin1String(f.role)] = guid;
                store.insert(guid, path);
            }
            auto resolver = [&store](const QString &guid) { return store.value(guid); };

            CHECK(skyassets::applyToScene(doc, iris::SkyType::CUBEMAP, cubemap, resolver),
                  "sky asset: a CUBEMAP definition applies to the preview document");
            CHECK(doc->skyType == iris::SkyType::CUBEMAP && !!doc->skyTexture &&
                  doc->skyTexture->isCubeMap(),
                  "sky asset: the six faces became a cubemap texture on the document");

            Image cube6 = render(assets, *engine, view, 4);
            show("cubemap sky asset", cube6, W / 2, 4);
            bool sawFace = false;
            for (unsigned y = 0; y < cube6.height && !sawFace; ++y) {
                const Colour c = cube6.at(unsigned(W / 2), y);
                // Any of the six faces is strongly coloured; the background is
                // neutral (25,25,25), so a channel spread is proof of the sky.
                const float spread = std::max({c.r, c.g, c.b}) - std::min({c.r, c.g, c.b});
                if (spread > 0.2f) sawFace = true;
            }
            CHECK(sawFace, "cubemap sky asset renders its faces (not the flat background)");

            // A definition whose textures cannot be resolved is REFUSED, not
            // half-applied: the caller learns the preview will be blank.
            CHECK(!skyassets::applyToScene(doc, iris::SkyType::CUBEMAP, cubemap,
                                           [](const QString &) { return QString(); }),
                  "sky asset: an unresolvable cubemap is refused");
            QJsonObject noFaces;
            noFaces["front"] = QStringLiteral("guid-face-front");
            CHECK(!skyassets::applyToScene(doc, iris::SkyType::CUBEMAP, noFaces, resolver),
                  "sky asset: a PARTIAL cubemap is refused (createCubeMap needs all six)");

            // Back to the flat preview background for whatever runs next.
            doc->skyType = iris::SkyType::SINGLE_COLOR;
            doc->skyColor = iris::SrgbColor(25, 25, 25);
            render(assets, *engine, view, 2);
        }

        // ---- 6. saved orbit round-trips ----
        QJsonObject props = assets.sceneProperties();
        CHECK(props.contains("camera") && props["camera"].toObject().contains("distFromPivot"), "sceneProperties carries the orbit");

        assets.release();
        CHECK(view->scene() == nullptr, "release() detaches the assets scene from the view");
        CHECK(assets.engineScene() == nullptr, "release() dropped the engine scene");
        assets.release();
        CHECK(true, "release() twice is harmless");
    }

    engine->destroyView(view);
    engine->destroyView(editorView);
    engine->destroyScene(editorScene);
    engine.reset();
    std::printf("%s\n", failures ? "FAILED" : "PASSED");
    return failures ? 1 : 0;
}
