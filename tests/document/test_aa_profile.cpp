// THE ANTI-ALIASING PROFILE's DOCUMENT HALF (AA-PROFILES-1 stage 1; the spec's rows (a)'s CPU half, (b) and (c)). One
// binary, a row per proof (its first argument):
//   kind        engine.aa_profile_chain.kind - THE VIEW's OUTPUT PICKS ITS PROFILE: iris::aaMethodFor answers aaHeadset
//               for the eye pair and aaDesktop for every other view, for each method in each slot (the mirror's one
//               rule; the eye's EFFECTIVE method after the VR policy is test_engine's case, the stereo picture U.8's).
//   round_trip  document.aa_profile_round_trip - the file's keys (sceneformat::writeAa / readAa, what SceneWriter and
//               SceneReader call): each method by NAME round-trips in each slot; an ABSENT key reads the
//               CONSTRUCTOR's value (the reader-defaults trap); an UNKNOWN name is REFUSED by name and moves nothing;
//               the quality is the render tier's, written through by each tier (worldmodes::setMode), Custom keeping
//               the last tier's.
//   camera      camera.aa_override - a camera's `aa` override takes None (the chain without its AA: compositor shape)
//               and refuses every other method (a per-camera method would rebuild the chain on every cut).
// CPU only: the document's own types on the headless engine (NULL render system, irisgl/tests/support/documentgraph.h).
#include "irisgl/document/scenegraph/aamethod.h"
#include "irisgl/document/scenegraph/cameranode.h"
#include "irisgl/document/scenegraph/scene.h"
#include "irisgl/document/scenegraph/worldmodes.h"
#include "io/sceneformat.h"

#include "../../irisgl/tests/support/documentgraph.h"

#include <QGuiApplication>
#include <QJsonObject>
#include <cstdio>
#include <cstring>

static int failures = 0;
#define CHECK(cond, ...) do { if (cond) { std::printf("ok:   "); std::printf(__VA_ARGS__); std::printf("\n"); } \
    else { std::printf("FAIL: "); std::printf(__VA_ARGS__); std::printf("\n"); ++failures; } std::fflush(stdout); } while (0)

static const iris::AaMethod kMethods[] = { iris::AaMethod::None, iris::AaMethod::Smaa, iris::AaMethod::SmaaSmoothed };

static void kind()
{
    auto scene = iris::Scene::create();
    for (iris::AaMethod d : kMethods)
        for (iris::AaMethod h : kMethods) {
            scene->aaDesktop = d;
            scene->aaHeadset = h;
            CHECK(iris::aaMethodFor(*scene, false) == d && iris::aaMethodFor(*scene, true) == h,
                  "desktop %s, headset %s: a presenting view takes %s, the eye pair %s", iris::aaMethodName(d),
                  iris::aaMethodName(h), iris::aaMethodName(iris::aaMethodFor(*scene, false)),
                  iris::aaMethodName(iris::aaMethodFor(*scene, true)));
        }
}

static void roundTrip()
{
    const auto fresh = iris::Scene::create();
    // EACH METHOD BY NAME, in each slot, through the writer and the reader.
    for (iris::AaMethod d : kMethods)
        for (iris::AaMethod h : kMethods) {
            QJsonObject o;
            sceneformat::writeAa(o, d, h, 2);
            iris::AaMethod rd = fresh->aaDesktop, rh = fresh->aaHeadset;
            int q = fresh->aaQuality;
            const QString why = sceneformat::readAa(o, rd, rh, q);
            CHECK(why.isEmpty() && rd == d && rh == h && q == 2 &&
                      o.value(QStringLiteral("aaDesktop")).toString() == QLatin1String(iris::aaMethodName(d)),
                  "desktop %s, headset %s, quality 2: written by name ('%s') and read back (%s, %s, %d)",
                  iris::aaMethodName(d), iris::aaMethodName(h),
                  qPrintable(o.value(QStringLiteral("aaDesktop")).toString()), iris::aaMethodName(rd),
                  iris::aaMethodName(rh), q);
        }
    // ABSENT = THE CONSTRUCTOR's: the reader is handed the fresh document's own values and keeps them.
    {
        iris::AaMethod rd = fresh->aaDesktop, rh = fresh->aaHeadset;
        int q = fresh->aaQuality;
        const QString why = sceneformat::readAa(QJsonObject(), rd, rh, q);
        CHECK(why.isEmpty() && rd == fresh->aaDesktop && rh == fresh->aaHeadset && q == fresh->aaQuality,
              "absent keys read the constructor's: desktop %s, headset %s, quality %d", iris::aaMethodName(rd),
              iris::aaMethodName(rh), q);
        CHECK(fresh->aaDesktop == iris::AaMethod::SmaaSmoothed && fresh->aaHeadset == iris::AaMethod::Smaa,
              "the constructor's profile is the smoothed SMAA on the desktop, SMAA on the headset (the domain's "
              "stage-3 defaults)");
    }
    // AN UNKNOWN NAME IS REFUSED BY NAME and moves nothing.
    {
        QJsonObject o;
        o[QStringLiteral("aaDesktop")] = QStringLiteral("msaa8");
        iris::AaMethod rd = iris::AaMethod::Smaa, rh = iris::AaMethod::Smaa;
        int q = 3;
        const QString why = sceneformat::readAa(o, rd, rh, q);
        CHECK(why.contains(QStringLiteral("aaDesktop")) && why.contains(QStringLiteral("'msaa8'")) &&
                  rd == iris::AaMethod::Smaa && rh == iris::AaMethod::Smaa && q == 3,
              "an unknown name is refused by name ('%s') and the field keeps its value", qPrintable(why));
    }
    // THE QUALITY IS THE TIER's: each World Mode writes its column; Custom keeps the last tier's.
    {
        auto scene = iris::Scene::create();
        const worldmodes::Mode modes[] = { worldmodes::Mode::Low, worldmodes::Mode::Medium, worldmodes::Mode::High,
                                           worldmodes::Mode::Epic };
        const int want[] = { 1, 1, 2, 3 };   // Low = Medium's preset: spikes/aa-profiles-1/s0 U5 (the edge-heavy arm)
        for (int i = 0; i < 4; ++i) {
            worldmodes::setMode(scene, modes[i]);
            CHECK(scene->aaQuality == want[i], "tier %d writes the quality %d (%d)", i, want[i], scene->aaQuality);
        }
        worldmodes::setMode(scene, worldmodes::Mode::Medium);
        worldmodes::setMode(scene, worldmodes::Mode::Custom);
        CHECK(scene->aaQuality == 1, "Custom keeps the last tier's quality (%d)", scene->aaQuality);
        scene->aaDesktop = iris::AaMethod::None;
        worldmodes::setMode(scene, worldmodes::Mode::Epic);
        CHECK(scene->aaDesktop == iris::AaMethod::None, "a tier never writes the method (it stays none)");
    }
}

static void camera()
{
    auto cam = iris::CameraNode::create();
    CHECK(cam->setPostOverride("aa", iris::Value(int(iris::AaMethod::None))) &&
              cam->postOverride("aa") == iris::Value(int(iris::AaMethod::None)),
          "a camera's aa override takes none");
    const iris::Value before = cam->postOverrides;
    CHECK(!cam->setPostOverride("aa", iris::Value(int(iris::AaMethod::Smaa))) &&
              !cam->setPostOverride("aa", iris::Value(7)) && cam->postOverrides == before,
          "and refuses smaa (a per-camera method rebuilds the chain on every cut) and any other value, nothing moved");
    CHECK(!cam->setPostOverride("smaa", iris::Value(-1)), "the old key `smaa` is no override any more");
}

int main(int argc, char **argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QGuiApplication app(argc, argv);
    enginetest::DocumentGraph graph("aa-profile-ogre.log");
    if (!graph.require()) return 1;
    const char *part = argc > 1 ? argv[1] : "";
    const char *row = nullptr;
    if (std::strcmp(part, "kind") == 0) { row = "engine.aa_profile_chain.kind"; kind(); }
    else if (std::strcmp(part, "round_trip") == 0) { row = "document.aa_profile_round_trip"; roundTrip(); }
    else if (std::strcmp(part, "camera") == 0) { row = "camera.aa_override"; camera(); }
    else { std::printf("FAIL: usage: test_aa_profile kind|round_trip|camera\ntest_aa_profile: FAILED (1)\n"); return 2; }
    if (failures) std::printf("%s: FAILED (%d)\n", row, failures);
    else std::printf("%s: PASSED\n", row);
    return failures ? 1 : 0;
}
