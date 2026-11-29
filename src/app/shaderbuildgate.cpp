#include "bridge/sceneworkerthreads.h"
#include "app/shaderbuildgate.h"

#include "app/versionsplashscreen.h"
#include "bridge/enginehost.h"
#include "data/settingsmanager.h"
#include "jah_startup_pass_id.h"   // JAH_STARTUP_PASS_CODE_ID (cmake/startup_pass_id.py)
#include "app/startuppasskey.h"
#include "app/gatesettle.h"   // the settle on published state (COLD-BOOT-1 stage 4)
#include "app/gateprogress.h"   // the bar: step i of n (SHADER-SYSTEM-1 7.2)
#include "services/livecompiles.h"
#include "services/openset.h"   // a core step ends on the open's predicate
#include <QCoreApplication>
#include "services/defaultfloormaterial.h"
#include "irisgl/document/scenegraph/worldmodes.h"
#include "services/testtier.h"
#include "bridge/secondarysurfacetonemap.h"
#include "irisgl/document/scenegraph/scene.h"
#include "irisgl/document/materials/pbrmaterial.h"
#include "irisgl/mirror/scenemirror.h"
#include "irisgl/document/scenegraph/cameranode.h"
#include "irisgl/document/scenegraph/meshnode.h"
#include "irisgl/core/guid.h"
#include "services/scenetemplate.h"
#include "services/scenetemplatebuilder.h"
#include "viewport/gizmooverlay.h"
#include "viewport/snapsettings.h"
#include "viewport/translationgizmo.h"
#include "viewport/recordingview.h"

#include <algorithm>
#include <functional>
#include <future>
#include <optional>

#include <QApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QThread>

#include <cstdio>
#include "jahshaka/engine/Camera.h"
#include "jahshaka/engine/FrameInput.h"
#include "jahshaka/engine/GiModes.h"
#include "jahshaka/engine/GiParams.h"
#include "jahshaka/engine/GiStatus.h"
#include "jahshaka/engine/Ids.h"
#include "jahshaka/engine/Lights.h"
#include "jahshaka/engine/Materials.h"
#include "jahshaka/engine/Math.h"
#include "jahshaka/engine/Mesh.h"
#include "jahshaka/engine/Monitor.h"
#include "jahshaka/engine/Pictures.h"
#include "jahshaka/engine/PostFx.h"
#include "jahshaka/engine/Published.h"
#include "jahshaka/engine/Shaders.h"
#include "jahshaka/engine/Sky.h"
#include "jahshaka/engine/Overlay.h"

using namespace jahshaka::engine;

namespace {

/// Puts `doc` on the World a new scene of this process is born with: Epic (the product), or
/// the process's test tier with every switchable feature its JAHSHAKA_TEST_NEEDS does not name
/// off (TEST-TIER-1, TEST-NEEDS-1: worldmodes::applyTestTier, the same call MainWindow::setScene
/// makes) — the state the warm-up must compile for, so a test process neither compiles in its
/// test what the warm-up skipped nor warms what it never draws. (WORLD-MODE-1's shape.)
void applyBornWorld(const iris::ScenePtr &doc)
{
    if (testtier::active()) worldmodes::applyTestTier(doc);
    else worldmodes::setMode(doc, worldmodes::Mode::Epic);
}

/// THE CORE SET (SHADER-SYSTEM-1 stage 7.2): what the startup gate builds is a CONSTANT - everything else streams (a
/// world's own materials behind its open's step, 7.1; the GI's compute set of every tier and the ray pipelines in the
/// frames that first ask for them). Five steps, in this order:
///   (1) the window: the editor window's chain, its overlay and the loading cover, scene-less, in the window's shape
///       (the editor's window presents its first frames so: EngineSceneViewport::showEvent);
///   (2) the sky: the analytic sky's environment - its capture, its convolution and its SH become every PBS datablock's
///       reflection cube, which is in a permutation's hash and root layout;
///   (3) placeholders: the grey placeholder an object waits under, a permutation of each tier's PASS, for EVERY tier
///       (a tier change has nothing to draw its waiting objects with until the placeholder's own compile lands);
///   (4) the editor helpers: the editor's world as the editor draws it - the outline, the light wires, the camera
///       bodies, the grid and the gizmo - at the tier a new scene is born with;
///   (5) the recorder: the video recorder's view and its NV12 job, armed as a recording draws it (VIDEO-REC-2: the
///       session's first recording compiled it on the UI thread, a 585-ms click).
/// EACH STEP ENDS ON THE OPEN's PREDICATE over its own scene (services/openset.h: the mirror owes no attach, the frame
/// sets' intake closed, the frame drew no placeholder and skipped no draw, the sky's environment landed) or at
/// kPhaseFrames, LOUDLY. Steps 3-5 are the GLOBAL PASS: a warm cache whose pass key holds skips them (runPass). The ray
/// pipelines start at the gate's first frame and are never waited for. Before a scene goes, its requests land first
/// (drain: destroying a compute job cancels its request on the background compiler, fork HlmsCompute::destroyComputeJob).
enum CoreStep { kStepWindow, kStepSky, kStepPlaceholders, kStepHelpers, kStepRecorder, kCoreSteps };
constexpr const char *kCoreStepNames[kCoreSteps] = { "window", "sky", "placeholders", "editor helpers", "recorder" };
/// A step's bound: kPhaseFrames frames with NOTHING on the background compiler, or the settle's stall or ceiling
/// while permutations are on it
/// (gatesettle::StepBound says why), past which the gate goes on with a FAIL line.
constexpr int kPhaseFrames = 600;

/// The warm-up view. Small on purpose: nothing about which SHADERS get built
/// depends on the resolution, and a 32x32 render target costs nothing.
constexpr unsigned kWarmUpSize = 32;

/// Frames to render through the warm-up view. One is enough to force the
/// compositor chain to execute; a few more cost microseconds and cover any pass
/// that only runs on a later frame.
constexpr int kWarmUpFrames = 4;

/// THE GATE's FRAME (COLD-BOOT-1 stage 4): every gate frame is on the STREAMING pace. A frame on the Complete pace owes
/// the whole picture, so every consumer JOINS what it needs (OgreScene::compilesInBackground is false under it); that is
/// the reveal law of every view a user sees, and the editor's frames keep it (the viewport sets its own pace). The gate's
/// frames are shown to nobody but the splash: here, and only here, a compile lands frames later. The pace is IN FORCE
/// UNTIL SET AGAIN (Engine::setFramePace; the engine never lowers it), so the gate gives it back with everything else it
/// changed: GateScope. (source.gate_pace: nothing else sets Streaming, every gate frame is this one, the gate's scope
/// restores the pace, and a core step ends on its predicate or its bound - never on Complete frames.)
void gateFrame(Engine &engine)
{
    engine.setFramePace(FramePace::Streaming);
    engine.renderOneFrame();
}

/// THE GATE LEAVES THE ENGINE AS IT FOUND IT (COLD-BOOT-1, the leak of stage 4's gate): on every way out, the pace back
/// to Complete (the state of an engine no driver has paced - the gate runs before any viewport frame) and the kept warm
/// view back to blocking compiles (its state at creation). Left as they were, every later frame of the session - the
/// editor's, a script's, the selftest's six - rendered on the Streaming pace, its lighting arm built one stage a frame
/// (PhotonComponent: a Complete frame builds it whole), and the kept view counted as compiling in the background.
struct GateScope {
    Engine &engine;
    View *warmView = nullptr;
    ~GateScope()
    {
        engine.setFramePace(FramePace::Complete);
        if (warmView) warmView->setAsyncShaders(false);
    }
};

/// THE GATE's STEPS AND ITS BAR: the step being run, its work (the frame sets' batches opened inside it, fed by the
/// gate's poll after every frame: app/gateprogress.h) and its end, written into the gate's record (GateEnd::phases).
struct CoreSteps {
    Engine &engine;
    livecompiles::State::GateEnd &record;
    const gatesettle::Settle &settle;   ///< the gate's settle, fed by the poll after every frame
    int current = -1;          ///< the step being run (the bar's index); -1 before the first
    int frames = 0;            ///< its frames (the poll counts every gate frame)
    unsigned compiledAt = 0;   ///< the shaders compiled when it began
    bool hitBound = false;
    QElapsedTimer wall;
    gateprogress::Work work;
    gateprogress::Bar bar;
    /// THE WHOLE GATE's counts the splash says (the owner, 2026-11-29: "Preparing shaders — N of M"): the steps
    /// before this one's landed and totals, summed at each begin()
    unsigned gateLanded = 0, gateTotal = 0;

    static void readSets(const AsyncShaderStats &as, gateprogress::Set (&out)[gateprogress::kSets])
    {
        for (int i = 0; i < gateprogress::kSets; ++i) {
            const AsyncShaderStats::BuildSet::Batch *b = as.sets[i].batches;
            for (int k = 0; k < 2; ++k) {
                gateprogress::Batch &o = k == 0 ? out[i].newest : out[i].before;
                o.landed = b[k].landed;
                o.total = b[k].total;
                o.inFlight = b[k].inFlight;
                o.intakeOpen = b[k].intakeOpen;
            }
        }
    }
    void begin(int step)
    {
        current = step;
        frames = 0;
        hitBound = false;
        held = openset::Frame();
        bound = gatesettle::StepBound(kPhaseFrames);
        wall.start();
        unsigned c = 0, f = 0, e = 0;
        engine.shaderBuildProgress(c, f, e);
        compiledAt = c;
        gateprogress::Set sets[gateprogress::kSets];
        readSets(engine.published().shaders, sets);
        gateLanded += work.landed();
        gateTotal += work.total();
        work.begin(sets);
    }
    /// `oneFrame` (one gate frame, then the poll) until the open's predicate over `scene` and its `mirror` (null: the
    /// step draws no scene, or none through a mirror) or the step's bound (gatesettle::StepBound: kPhaseFrames frames
    /// with nothing on the background compiler, or the settle's stall or ceiling). `heldTerms`: the completeness terms that hold
    /// it - the placeholders step draws its placeholders BY DESIGN (the compiler's placeholders-only mode), so only a
    /// skipped draw (the placeholder itself still building) holds it there. The predicate is read on TWO frames in a row:
    /// a change pushed in the first (a tier, an armed recorder) may ask for its permutations only in the frame after,
    /// and a step that asked for nothing has no intake to close.
    bool untilLanded(Scene *scene, const SceneMirror *mirror, const std::function<void()> &oneFrame,
                     unsigned heldTerms = openset::kHoldingTerms)
    {
        int inARow = 0;
        for (;;) {
            oneFrame();
            const AsyncShaderStats as = engine.published().shaders;
            openset::Frame f;
            f.attachesOwed = mirror ? unsigned(mirror->attachesOwed()) : 0u;
            f.materialsIntakeOpen = as.sets[0].batches[0].intakeOpen;
            f.lightingIntakeOpen = as.sets[1].batches[0].intakeOpen;
            if (scene) {
                const PublishedFrame sp = scene->published();
                f.terms = sp.completeness.terms & heldTerms;
                f.environmentPending = sp.environmentPending;
            }
            held = f;
            inARow = openset::landed(f) ? inARow + 1 : 0;
            if (inARow >= 2) return true;
            if (bound.feed(settle)) break;
        }
        hitBound = true;
        return false;
    }
    openset::Frame held;                                  ///< the step's last frame as the predicate read it
    gatesettle::StepBound bound{ kPhaseFrames };          ///< the step's bound (begin() restarts it)
    void end()
    {
        unsigned c = 0, f = 0, e = 0;
        engine.shaderBuildProgress(c, f, e);
        const char *name = kCoreStepNames[current];
        record.phases.push_back({ name, hitBound ? "bound" : "predicate", frames, c - compiledAt, wall.elapsed() });
        if (hitBound)
            qWarning("FAIL: shader build gate: core step %d of %d (%s) reached its bound (%d of %d frames with nothing on "
                     "the background compiler%s) before its set landed - attaches owed %u, materials intake %s, lighting "
                     "intake %s, terms %u, environment %s - the gate goes on, the rest streams",
                     current + 1, int(kCoreSteps), name, bound.idleFrames(), kPhaseFrames,
                     settle.pastCeiling() ? "; past the gate's ceiling" : settle.stalled() ? "; nothing landed for the stall" : "",
                     held.attachesOwed, held.materialsIntakeOpen ? "open" : "closed",
                     held.lightingIntakeOpen ? "open" : "closed", held.terms,
                     held.environmentPending ? "pending" : "landed");
        qInfo("startup shader build: core step %d of %d (%s) ended on its %s: %d frames, %lld ms, %u shader(s) compiled",
              current + 1, int(kCoreSteps), name, hitBound ? "bound" : "predicate", frames,
              static_cast<long long>(wall.elapsed()), c - compiledAt);
    }
    void skip(int step) { record.phases.push_back({ kCoreStepNames[step], "skipped", 0, 0u, 0 }); }
};

/// STEPS 3-5, THE CORE WORLD (SHADER-SYSTEM-1 7.2; SHADER-WARM-2's shape): the Basic template's own document - the
/// floor the editor selects, under the world's environment - through a mirror configured as EngineSceneViewport
/// configures its own, the editor's helpers at their defaults (plus the grid and a selected node with its gizmo, so
/// their shaders are in the set too), at the editor's camera pose. ONE world: its tiers' placeholders (3), its helpers
/// (4) and the recorder's view of it (5). Born LOADING like a created world (the parked arm), released at step 4.
void coreWorld(Engine &engine, View *view, Database *db, const std::function<void()> &poll, CoreSteps &steps,
               const std::function<void(const char *, bool)> &drain)
{
    iris::ScenePtr doc = scenetemplate::build(SceneTemplate::Basic, db, nullptr);
    Scene *es = doc && view ? engine.createScene("startup-core-world", sceneworkers::count(sceneworkers::Tier::Primary))
                            : nullptr;
    if (!es) {
        steps.skip(kStepPlaceholders);
        steps.skip(kStepHelpers);
        steps.skip(kStepRecorder);
        return;
    }
    applyBornWorld(doc);
    // The node the editor would have selected: the first mesh (the floor).
    iris::SceneNodePtr selected;
    for (const iris::SceneNodePtr &child : doc->rootNode->children())
        if (child && child->getSceneNodeType() == iris::SceneNodeType::Mesh) { selected = child; break; }
    iris::CameraNodePtr camera = iris::CameraNode::create();
    camera->setLocalPos(iris::Vec3(0, 5, 14));      // EngineSceneViewport's explorer pose
    camera->lookAt(iris::Vec3(0, 0, 0));
    camera->setAspectRatio(16.0f / 9.0f);
    es->setAmbient(Colour(0.25f, 0.27f, 0.32f), Colour(0.15f, 0.15f, 0.18f));   // the editor's
    {
        SceneMirror mirror(es);
        mirror.setGroundPlaneMaterial(defaultfloormaterial::createUnpinned());
        GizmoOverlay overlay(es);
        TranslationGizmo gizmo;
        if (selected) gizmo.setSelectedNode(selected);
        es->setLoading(true);
        mirror.setSource(doc);
        view->setScene(es);
        // THE EDITOR WINDOW's PASS FOR THIS WORLD: the mirror pushes it (buildViewPostFx: SceneMirror::windowPass's
        // samples and shadows to a view that presentsAsWindow - the stand-in does), as it does to the editor's window.
        view->setVrHelpersVisible(true);
        mirror.invalidateEnvironment();
        // pushEditorHelpers at the editor's defaults, and the grid on (a View Options toggle away, so its shader belongs
        // to the set).
        mirror.setHideDefaultFloor(false);
        mirror.setGroundPlane(false);
        mirror.setLightWires(true);
        mirror.setCameraBodies(true);
        mirror.setHighlightWireframe(false);
        mirror.setHighlightedNodes(selected ? QList<iris::SceneNodePtr>{ selected } : QList<iris::SceneNodePtr>{},
                                   selected);
        mirror.setGrid(true, SnapSettings::translateSize(), SceneMirror::GridPlane::Floor);
        // ONE FRAME: the sky and the camera on the warm view (and the recorder's view in step 5), in the frame's input.
        SceneMirror::FrameView recorderView;
        auto frame = [&]() {
            SceneMirror::FrameView fv;
            fv.view = view;
            fv.sky = true;
            fv.camera = camera;
            SceneMirror::FrameViews views{ { fv } };
            if (recorderView.view) views.views.push_back(recorderView);
            mirror.sync(views);
            gizmo.updateSize(camera);
            overlay.update(selected ? &gizmo : nullptr, camera->getGlobalPosition(), iris::Vec3(0, 0, -1),
                           iris::Vec3(0, 0, -1));
            gateFrame(engine);
            poll();
        };
        // THE WORLD'S ENVIRONMENT ONCE, AND ITS WHOLE CHAIN. The stand-in takes the window's chain by its contract; the
        // record also carries the project tile's Scene grade (secondaryfx::applyScene: the fixed exposure) so the tile's
        // form is in the set too - it rides the environment's own record (FrameView::finish): one description per
        // record, so the flags never alternate and the workspace is built once.
        const auto environmentOnce = [&]() {
            SceneMirror::FrameView ev;
            ev.view = view;
            ev.environment = true;
            ev.finish = [](jahshaka::engine::FrameInputView &part, jahshaka::engine::View *v) {
                jahshaka::engine::PostFxDesc fx = part.postFx ? *part.postFx : v->pushedPostFx();
                secondaryfx::applyScene(fx, 0.0f);
                part.postFx = fx;
            };
            mirror.sync(SceneMirror::FrameViews{ { ev } });
        };
        // (3) EVERY TIER's PLACEHOLDERS (ASYNC-SHADERS-1): drawn with the compiler in its placeholders-only mode, every
        // object requests the placeholder for the tier's pass and nothing else. The mode is process-wide: SCOPED, so
        // whatever leaves this block turns it off.
        steps.begin(kStepPlaceholders);
        {
            const worldmodes::PhotonTier born = worldmodes::photonTier(doc);
            const bool photonOn = worldmodes::photonEnabled(doc);
            struct PlaceholdersOnly {
                Engine &e;
                explicit PlaceholdersOnly(Engine &engine_) : e(engine_) { e.setAsyncShaderPlaceholdersOnly(true); }
                ~PlaceholdersOnly() { e.setAsyncShaderPlaceholdersOnly(false); }
            };
            std::optional<PlaceholdersOnly> sweep(std::in_place, engine);
            for (int t = 0; t <= 3; ++t) {
                worldmodes::setPhoton(doc, photonOn, worldmodes::PhotonTier(t));
                environmentOnce();
                if (!steps.untilLanded(es, &mirror, frame, openset::kHoldingTerms & ~1u)) break;
            }
            drain("the placeholders' step", true);   // the mode still on: its requests land before the tier goes
            sweep.reset();
            worldmodes::setPhoton(doc, photonOn, born);
            environmentOnce();
        }
        steps.end();
        // (4) THE EDITOR HELPERS, at the born tier: arriving (the parked arm, the way a create's first frames draw it),
        // then on screen - the arm builds and streams.
        steps.begin(kStepHelpers);
        for (int i = 0; i < kWarmUpFrames; ++i) frame();
        es->setLoading(false);
        steps.untilLanded(es, &mirror, frame);
        drain("the editor helpers' step", false);
        steps.end();
        // (5) THE VIDEO RECORDER'S VIEW (VIDEO-REC-2): the view a recording draws (recordingview::create - the
        // recorder's own builder, at the recording's size), pushed as the recorder pushes it, every frame ARMED so the
        // NV12 compute job dispatches. Scene only - the switch's default; the helpers' shaders are the warm view's.
        steps.begin(kStepRecorder);
        {
            QString why;
            View *rv = recordingview::create(engine, es, "startup-warmup-recording", recordingview::kWidth,
                                             recordingview::kHeight, /*helpers*/ false, &why);
            if (rv) {
                // ...asynchronous like the warm view (a view hands its flag to its scene: OgreView::setScene)
                rv->setAsyncShaders(true);
                jahshaka::engine::VideoFrameNv12 picture;
                recorderView = recordingview::frameView(rv, camera, 0.0f);
                quint64 armed = 0;
                const auto recordedFrame = [&]() {   // one ARMED frame, as the recorder draws it
                    engine.request([&](Engine &) { rv->armVideoFrame(armed++); });   // REQUESTS (U3 4a)
                    frame();
                    engine.request([&](Engine &) { while (rv->takeVideoFrame(picture, false)) {} });
                };
                steps.untilLanded(es, &mirror, recordedFrame);
                drain("the recorder's step", false);
                engine.request([&](Engine &) { while (rv->takeVideoFrame(picture, true)) {} });
                recorderView = SceneMirror::FrameView();
                engine.destroyView(rv);
            } else {
                qWarning("startup shader build: the recorder's view could not be made: %s", qPrintable(why));
            }
        }
        steps.end();
        // THE ROUTE IT DREW, READ BACK (SHADER-SYSTEM-1 stage 7a): the chain's routes of its last frame as the engine
        // published them - the editor's window says its own at its first synced frame (EngineSceneViewport::syncFrame);
        // the app rows hold the two equal, the gather on
        if (const auto *row = engine.published().view(view->id()))
            qInfo("startup shader build: the core world's warm view drew the routes gather=%d reflect=%d",
                  int(row->routeGather), int(row->routeReflect));
        view->setScene(nullptr);
        mirror.setSource(nullptr);
    }
    engine.destroyScene(es);
}

// THE GLOBAL PASS's RECORD LIVES IN THE CACHE IT DESCRIBES (URGENT #104, 2026-10-28). It was the setting
// shader_warm_pass, in the SETTINGS file - and every test row boots on a fresh home (tests/support/fresh_home.sh wipes
// it) with the tree's shared cache linked in, so the record never survived: every app row ran the whole pass over a
// warm cache, 25-31 s under the validation layer (a control on the same exe skipped it in 1.1 s). Here it is a file
// in the shader cache directory: linked and promoted with the cache (fresh_home's generation names it), deleted with
// it (a wipe at a fingerprint change, app.clearShaderCache, the preference's clear), absent when the cache is off -
// a missing record runs the pass. Written by temp + rename, never synced: derived data on the UI thread
// (SHADER-WARM-2), and a lost record costs one pass.
QString warmPassRecordPath()
{
    if (!EngineHost::shaderCacheEnabled()) return QString();
    const QString dir = EngineHost::shaderCacheDirectory();
    return dir.isEmpty() ? QString() : QDir(dir).filePath(QStringLiteral("warm-pass.key"));
}

QString readWarmPassRecord()
{
    QFile f(warmPassRecordPath());
    if (f.fileName().isEmpty() || !f.open(QIODevice::ReadOnly)) return QString();
    return QString::fromUtf8(f.readAll()).trimmed();
}

void writeWarmPassRecord(const QString &key)
{
    const QString path = warmPassRecordPath();
    if (path.isEmpty() || !QDir().mkpath(QFileInfo(path).absolutePath())) return;
    const QString tmp = path + QStringLiteral(".tmp");
    QFile f(tmp);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return;
    const QByteArray bytes = key.toUtf8() + '\n';
    const bool written = f.write(bytes) == bytes.size();
    f.close();
    if (!written || std::rename(QFile::encodeName(tmp).constData(), QFile::encodeName(path).constData()) != 0)
        QFile::remove(tmp);
}

}  // namespace

QString startupPassKey(const QString &mediaDigest)
{
    return startuppass::passKey(QStringLiteral(JAH_STARTUP_PASS_CODE_ID), mediaDigest,
                                QString::fromStdString(jahshaka::engine::shaderIdentity().fingerprint));
}

int printShaderIdentity(const QString &mediaDir)
{
    const std::string media = jahshaka::engine::mediaDigest(mediaDir.toStdString());
    std::printf("%spass-code %s\nidentity %s\n", jahshaka::engine::shaderIdentityText(media).c_str(),
                JAH_STARTUP_PASS_CODE_ID, qPrintable(startupPassKey(QString::fromStdString(media))));
    std::fflush(stdout);
    return 0;
}

unsigned holdSplashForShaderBuild(QApplication &app, VersionSplashScreen &splash, Database *db,
                                  livecompiles::State::GateEnd &record)
{
    auto engine = EngineHost::instance().engine();
    if (!engine) return 0;   // headless: no engine, no shaders, no wait
    // THE STAGED MEDIA's DIGEST, a term of the global pass's key (below), read OFF the UI thread (~4 MB, 17 ms measured in
    // Debug: shadercache.startup_pass_key prints it) while the gate's frames run; joined where the key is formed
    std::future<std::string> mediaDigest = std::async(std::launch::async, jahshaka::engine::mediaDigest,
                                                      (QCoreApplication::applicationDirPath() + QStringLiteral("/media")).toStdString());

    unsigned compiled = 0, cached = 0, expected = 0;
    engine->shaderBuildProgress(compiled, cached, expected);
    const unsigned entryTotal = compiled + cached;

    QElapsedTimer total;      total.start();
    unsigned last = entryTotal;
    bool shown = false;

    // AFTER EVERY FRAME: the settle fed from the published state, the step's work and the bar (the splash moved when
    // they did, each value the splash received kept in the record), and the window's events pumped - every frame, so
    // the window answers throughout (COLD-BOOT-1 stage 4). User input stays out: a click on a QSplashScreen hides it.
    gatesettle::Settle settle;
    CoreSteps steps{ *engine, record, settle };
    int shownBar = -1;
    unsigned shownLanded = 0, shownRequested = 0;
    auto poll = [&]() {
        const AsyncShaderStats as = engine->published().shaders;
        engine->shaderBuildProgress(compiled, cached, expected);
        gatesettle::Sample smp;
        smp.rayBuildsInFlight = as.rayBuildsInFlight;
        smp.hlmsOutstanding = as.pending - std::min(as.pending, as.rayBuildsInFlight);
        smp.replayOutstanding = unsigned(as.replayRequests - std::min(as.replayRequests, as.replayResolved + as.boosted));
        smp.computeDeferred = as.computeDeferred;
        smp.placeholderDraws = as.placeholderDraws;
        smp.pendingSkips = as.pendingSkips;
        smp.completed = unsigned(as.completed);
        smp.compiled = compiled + cached;
        settle.feed(smp, total.elapsed());
        last = compiled + cached;
        if (steps.current >= 0) {
            ++steps.frames;
            gateprogress::Set sets[gateprogress::kSets];
            CoreSteps::readSets(as, sets);
            steps.work.feed(sets);
            const unsigned landed = steps.work.landed(), requested = steps.work.total();
            const unsigned remaining = steps.work.remaining();
            const int bar = steps.bar.feed(steps.current, kCoreSteps, landed, requested, remaining);
            if (record.progress.empty() || record.progress.back().value != bar ||
                (record.progress.back().remaining > 0) != (remaining > 0))
                record.progress.push_back({ bar, remaining });
            const unsigned gateLanded = steps.gateLanded + landed, gateRequested = steps.gateTotal + requested;
            if (!shown || bar != shownBar || gateLanded != shownLanded || gateRequested != shownRequested) {
                shownBar = bar;
                shownLanded = gateLanded;
                shownRequested = gateRequested;
                splash.showGateProgress(gateLanded, gateRequested, bar);
                shown = true;
                splash.repaint();
            }
        }
        app.processEvents(QEventLoop::ExcludeUserInputEvents, 5);
    };
    const auto oneFrame = [&]() {
        gateFrame(*engine);
        poll();
    };
    // BEFORE A SCENE OR A TIER GOES: its requests land first. Destroying a compute job CANCELS its request on the
    // background compiler (fork HlmsCompute::destroyComputeJob -> cancelKey): a step that ended with its permutations
    // still building would lose them (built live in the editor later). Frames until the settle's wait is over; a stall
    // or the ceiling ends it, loudly. `placeholdersByDesign`: the step draws with the compiler in its placeholders-only
    // mode, so its placeholder draws are no unfinished work (gatesettle::Settle::placeholdersByDesign).
    const std::function<void(const char *, bool)> drain = [&](const char *what, bool placeholdersByDesign) {
        settle.placeholdersByDesign(placeholdersByDesign);
        while (!settle.waitOver()) oneFrame();
        const bool failed = settle.failed();
        settle.placeholdersByDesign(false);
        if (failed) qWarning("FAIL: shader build gate: %s did not settle - %s", what, settle.describe().c_str());
    };
    // ---- Drive the build ---------------------------------------------------
    // MEASURED, and the reason this function is not just a wait loop: at this
    // point in startup NOTHING has compiled — not one shader of the ~66 a
    // session needs. MainWindow's constructor creates the viewport WIDGETS, but
    // EngineViewWidget only creates and enables its engine View on its first
    // showEvent (engineviewwidget.cpp:87), and the Hlms is not even registered
    // until the first View exists. So a hidden window renders nothing, compiles
    // nothing, and the whole burst would land on the first frames after the
    // window appears — exactly where the owner does not want it.
    //
    // So the gate makes the work happen itself: a tiny offscreen View and an
    // empty Scene, a handful of frames, then both destroyed. That is enough to
    // reach the state that actually compiles — Hlms registration, the low-level
    // material scripts, the SSAO/HDR/SMAA helper materials and the compositor
    // chain — using nothing but the public engine API.
    //
    // The shaders survive their view: the Hlms shader cache and the microcode
    // map are process-wide, so the editor's real views reuse everything built
    // here (and everything loaded from disk before it).
    // THE WARM VIEW MUST HAVE THE EDITOR'S PASS SHAPE (audit F1b).
    //
    // This used to be a 32x32 view over an EMPTY scene with no lights, no
    // shadows and 1x MSAA, and the recorded set was replayed into it. That is
    // the wrong world twice over: Hlms permutations are a function of the PASS
    // as much as of the renderable — shadows change the shader, and the sample
    // count is literally a shader property (HlmsBaseProp::MsaaSamples, set from
    // the target's sample description at OgreHlms.cpp:3771, consumed at :2919).
    // So the replay compiled zero-light / no-shadow / 1x variants the editor
    // never draws, cached them, and counted them into expectedShaders — the
    // splash denominator — as shaders somebody wanted.
    //
    // THE SHAPE COMES FROM WHERE THE EDITOR's OWN VIEW TAKES IT AT THIS LAUNCH (SHADER-SYSTEM-1 stage 7a; the
    // remembered `shader_warmup_samples` key it replaces warmed 1 sample on a first launch while the editor drew 2):
    // the pass from the document through the mirror's one function (SceneMirror::windowPass - the editor's window
    // view is pushed exactly that), and the TARGET from the window system (Engine::windowTargetShape: the swapchain's
    // own format choice and sample validation on a temporary surface - a final pass's pipeline keys on both: the
    // display encode and SMAA's blend built in the editor's first frame when the gate drew into RGBA8). The window
    // asked about is the SPLASH's: the host's one display connection and the default visual the editor's window also
    // gets (neither is translucent), and a surface's format list follows its window's visual - so the editor's
    // viewport widget never makes its native window early for this.
    const iris::ScenePtr born = iris::Scene::create();
    applyBornWorld(born);
    WindowTargetShape target;
    target.samples = SceneMirror::windowPass(*born).samples;
    if (!engine->windowTargetShape(NativeWindowHandle(splash.winId()), target.samples, target))
        qWarning("startup shader build: the window's target shape is unknown (%s) - the warm view draws RGBA8 at "
                 "%u sample(s)", engine->lastError().c_str(), target.samples);
    View *warmView = engine->createOffscreenView("startup-warmup", kWarmUpSize, kWarmUpSize,
                                                 Colour(0.0f, 0.0f, 0.0f, 1.0f), OffscreenContract::PresentedStandIn,
                                                 target.format);
    const GateScope gateScope{ *engine, warmView };   // before the gate's first frame: every way out gives it all back
    // THE RAY PIPELINES START NOW, ALL OF THEM, the reflection's first (COLD-BOOT-1 stage 4): their cold driver compiles
    // (~100 s of a first launch, serial at their consumers' first frames before) run on their builders beside everything
    // below; the world phases wait for them on the published state before their consumers' frames. And the warm view's
    // scenes compile in the BACKGROUND for the whole gate: a frame never waits for a compile.
    if (warmView) {
        engine->prepareRayPipelines();
        warmView->setAsyncShaders(true);
    }
    // A PRESENTED STAND-IN (OffscreenContract::PresentedStandIn; SHADER-SYSTEM-1 stage 7a): the view STANDS IN FOR THE
    // EDITOR's WINDOW - every engine branch that tells a presented view from an offscreen picture reads it as the window
    // (View::presentsAsWindow): the screen-probe gather by the row (a Live view took the field's screen integrate, a
    // route no product window draws: the editor's first frames built its gather permutations), the window's post chain
    // and overlay, the GI's on-screen driver, the mirror's sample count. Only its target is a texture.
    // PRIMARY, NOT UTILITY, AND THIS IS THE WHOLE OF PHASE P4(a)
    // (SPECS/THREADING_ADOPTION_SPEC.md §3.4a, interaction I-2).
    //
    // Every other one-frame-into-a-texture scene in the app has NO worker pool
    // at all (Tier::MainThread, P5) because the barrier is pure overhead at
    // 32x32 — and that is right for a thumbnail, whose job is to CULL and DRAW
    // a handful of objects. It is exactly wrong for THIS scene, whose job is to
    // COMPILE, because Ogre forks
    // shader compilation across the same per-scene worker pool: the parallel
    // warm-up path is gated on getNumWorkerThreads() > 1
    // (OgreRenderQueue.cpp:588), and getNumWorkerThreads() returns max(n, 1)
    // (OgreSceneManager.cpp:170), so 1 AND 0 both compile serially. A "utility"
    // scene that wants threads is a contradiction in the tier's own terms, and
    // the tier list in bridge/sceneworkerthreads.h says so at the Utility entry.
    //
    // The measured shape this is aimed at: 47 shaders in the first second of a
    // cold start and 19 in the second, all on one core.
    // Worthless without mode 2 — P1 — and free the moment it lands, because the
    // per-scene warm-up on the editor scene (viewport/enginesceneviewport.cpp)
    // already runs at Tier::Primary and always satisfied the predicate.
    if (!warmView) {
        for (int s = 0; s < kCoreSteps; ++s) steps.skip(s);
    } else {
        // (1) THE WINDOW, ONCE, IN THE WINDOW's SHAPE (SHADER-SYSTEM-1 7a): the editor's window presents its first frames
        // scene-less - the blank chain, the clear and the cover (EngineSceneViewport::showEvent) - so the blank chain's
        // pipelines and the cover's HUD pair (Jahshaka/OverlayFill, Fonts/DebugFont) are drawn here first, on this view in
        // the window's format and samples (offscreen views draw an overlay only when they opt in: allowOffscreen).
        steps.begin(kStepWindow);
        {
            warmView->setSampleCount(target.samples);   // the window's samples before its first frame (a view is born at 1)
            ViewOverlayDesc cover;
            cover.cover = ViewOverlayDesc::Cover::Loading;
            cover.coverTitle = "Loading world";
            cover.coverSubtitle = "startup";
            cover.allowOffscreen = true;
            warmView->setOverlay(cover);
            steps.untilLanded(nullptr, nullptr, oneFrame);
            drain("the window's step", false);
            warmView->setOverlay(ViewOverlayDesc());
        }
        steps.end();
        // (2) THE SKY's ENVIRONMENT (SHADER-SYSTEM-1, the final read's item 3b): the analytic sky's capture, its
        // convolution and its SH become every PBS datablock's reflection cube (OgreScene::landEnvironmentIfComplete ->
        // applyReflectionToAll), and the cube is in a permutation's hash and root layout. A scene of its own with no
        // object - the sky, the ambient and one shadow-casting sun, the smallest thing that gives the pass the editor's
        // hash (the window's validated samples and its shadows: no mirror pushes them to this scene) - until the open's
        // predicate reads its environment landed.
        steps.begin(kStepSky);
        if (Scene *skyScene = engine->createScene("startup-warmup", sceneworkers::count(sceneworkers::Tier::Primary))) {
            warmView->setScene(skyScene);
            warmView->setShadows(SceneMirror::windowPass(*born).shadows);
            skyScene->setAmbient(Colour(0.3f, 0.3f, 0.35f), Colour(0.1f, 0.1f, 0.12f));
            // A light points down its node's -Y (the engine's convention): the identity orientation aims it straight down.
            if (const NodeId sun = skyScene->createNode()) {
                LightDesc l;
                l.type = LightType::Directional;
                l.colour = Colour(1.0f, 1.0f, 1.0f);
                l.intensity = 1.0f;
                l.castShadows = SceneMirror::windowPass(*born).shadows;
                skyScene->setLight(sun, l);
            }
            SkyDesc sky;
            sky.mode = SkyMode::Atmosphere;
            skyScene->setSky(sky);
            steps.untilLanded(skyScene, nullptr, oneFrame);
            drain("the sky's step", false);
            warmView->setScene(nullptr);
            engine->destroyScene(skyScene);
        }
        steps.end();
        engine->shaderBuildProgress(compiled, cached, expected);
        // THE GLOBAL PASS RUNS WHEN ITS KEY MOVED, not only when Ogre's cache was cold
        // (the merge read): the cache key never names the Studio code, so a Studio-only
        // change to a preset, a template or a helper shader left Ogre's cache warm and the
        // pass skipped — and the change compiled LIVE. The key of the last COMPLETED pass is
        // WHAT DECIDES ITS BYTES (TEST-STREAMLINE-1 point 3; it named the Studio COMMIT, so every
        // commit re-ran it): this pass's own sources and the engine's full build id
        // (JAH_STARTUP_PASS_CODE_ID), the staged media by content and the cache fingerprint
        // (app/startuppasskey.h, the one definition the test seeds read too); a cold cache runs it as well.
        // ...AND WHEN THE CACHE IT FILLS IS NOT WHOLE (SHADER-SYSTEM-1 stage 6a): the key is CONTENT (startupPassKey: no
        // device term, so `--print-shader-identity` prints it with no GPU), and a driver or a card change is seen where the
        // cache sees it - the layers whose key holds the GPU are dropped at the load (layersNotLoaded). The compile count
        // does not see it: the dropped recipes regenerate from a whole microcode layer and compile nothing.
        const QString passKey = startupPassKey(QString::fromStdString(mediaDigest.get()));
        std::vector<std::string> notLoaded;
        engine->request([&](jahshaka::engine::Engine &e) { notLoaded = e.shaderCacheStats().layersNotLoaded; });   // a REQUEST (U3 stage 3)
        const bool keyMoved = readWarmPassRecord() != passKey;   // the record in the cache it describes (URGENT #104)
        const bool runPass = compiled > 0 || keyMoved || !notLoaded.empty();
        if (keyMoved && compiled == 0)
            qInfo("startup shader build: the global pass's key moved (what it compiles changed: its code, "
                  "the engine, the media or the cache) — running it over a warm cache");
        if (!notLoaded.empty()) {
            std::string names;
            for (const std::string &n : notLoaded) names += (names.empty() ? "" : ", ") + n;
            qInfo("startup shader build: the cache's load left %zu layer(s) empty (%s) - running the global pass",
                  notLoaded.size(), names.c_str());
        }
        // STEPS 3-5, THE GLOBAL PASS: the core world (coreWorld), recorded only once the pass has COMPLETED - a launch
        // killed half way runs it again.
        record.passRan = runPass && db;
        if (record.passRan) {
            coreWorld(*engine, warmView, db, poll, steps, drain);
            writeWarmPassRecord(passKey);
        } else {
            steps.skip(kStepPlaceholders);
            steps.skip(kStepHelpers);
            steps.skip(kStepRecorder);
        }
    }
    steps.current = -1;

    // THE RECORDED SET IS GONE (WARMUPSET-2, 2026-09-21). A replay used to run
    // here: the previous session's permutation list, applied to degenerate
    // 4-vertex buffers so this session's Hlms permutations existed before the
    // window did. It never worked in this app and could not have — a set names
    // each permutation by one representative MATERIAL and resolves it BY NAME
    // in the next process, while this engine names datablocks from a
    // process-unique counter. Measured before the deletion: seven "Can't find
    // HLMS datablock" lines and eight shaders compiled for the DEFAULT
    // datablock on every warm launch, none of them ever bound, and eight
    // permanent entries added to the shader cache. Deleted on the owner's word
    // rather than repaired.
    //
    // What remains on this path is the PROCESS-WIDE half above, which is real:
    // Hlms registration, the low-level material scripts and the compositor
    // chain, compiled in a view shaped like the editor's window (SceneMirror::
    // windowPass + Engine::windowTargetShape, above). The per-world
    // Hlms permutations are compiled behind the loading cover by the open's
    // step instead (SHADER-SYSTEM-1 7.1).
    // The SCENE goes; the VIEW stays, disabled, for the life of the process.
    //
    // That asymmetry is not tidiness, it is a DEFECT WORKAROUND, narrowed by
    // bisection against scripting.e2e.particles:
    //
    //   destroy scene + view : a LATER editor.screenshot() reads back a
    //                          completely black image — not the clear colour,
    //                          zeroes — and the test that photographs a particle
    //                          plume sees nothing at all.
    //   destroy the view only: same failure.
    //   destroy the scene only, keep the view: correct.
    //   destroy nothing:                       correct.
    //
    // So destroying this offscreen View — at the one moment in the process when
    // it is the ONLY view, since the editor's views do not exist until the
    // window is shown — leaves engine state behind that a later offscreen
    // readback trips over. Note EngineSceneViewport::takeScreenshot creates and
    // destroys offscreen views constantly and is fine, so it is specifically
    // "the last view in the process goes away". Adding frames after the destroy
    // does not help, so it is not a pending-command flush.
    //
    // That is an engine defect and it is not this lane's to fix. The price of
    // routing around it is one disabled 32x32 view (a 4 KB render target, a
    // camera and a workspace) held for the session, which renderOneFrame skips.
    if (warmView) warmView->setEnabled(false);
    // THE GATE's WORK IS SAVED WHEN IT RETURNS (SHADER-SYSTEM-1 stage 7a, call 9). The host's watchdog saves a burst only
    // after three quiet seconds, and it starts after the gate (main.cpp): a first launch killed 2.4 s after its gate lost
    // all 318 compiles (spikes/cold-wipe L1). The gate has settled here - the watchdog's own condition - so a gate that
    // COMPILED posts its save now, ONCE: the cache's own job (its copy in chunks on the frames below, its write on the
    // cache's writer), and the gate returns when it has landed (ShaderCacheStats::saveInFlight), frames flowing and the
    // window answering; the watchdog takes it as its baseline (EngineHost::shaderCacheSaved). A gate that compiled
    // nothing saves nothing and adds nothing (its stamps are the watchdog's, as before: the eviction law writes them in
    // the sidecar alone). The wait is BOUNDED by kGateSaveWaitMs - a hang guard on the writer's wall-clock work (an
    // fsync measured up to 403 ms behind writeback), never a settle: past it a FAIL line and the gate opens, the write
    // still landing. A gate that did not settle leaves the save to the watchdog: its work is still landing.
    constexpr long long kGateSaveWaitMs = 10000;
    engine->shaderBuildProgress(compiled, cached, expected);
    if (compiled == 0) {
        qInfo("startup shader build: the gate compiled nothing - no save at the gate (0 frames)");
    } else if (!settle.failed()) {
        engine->saveShaderCache();
        bool inFlight = true;
        int saveFrames = 0;
        QElapsedTimer saveTimer; saveTimer.start();
        while (inFlight && saveTimer.elapsed() < kGateSaveWaitMs && !settle.pastCeiling()) {
            gateFrame(*engine);
            poll();
            ++saveFrames;
            engine->request([&](Engine &e) { inFlight = e.shaderCacheStats().saveInFlight; });   // a REQUEST (U3 stage 3)
            // ...and A YIELD, NOT A SETTLE: while the writer's job runs (its fsync is wall-clock work no frame
            // advances) the UI thread gives up 1 ms between frames instead of spinning empty ones (measured: 3,506
            // frames for a 153-ms save); the copy's chunks still get a frame each, the window's events are pumped
            // (poll), and the end is read from the published state above, never from this wait
            if (inFlight) QThread::msleep(1);
        }
        if (inFlight)
            qWarning("FAIL: shader build gate: its save did not land in %lld ms (%d frames) - the gate opens, the write "
                     "still in flight", kGateSaveWaitMs, saveFrames);
        else
            EngineHost::instance().shaderCacheSaved();
        qInfo("startup shader build: the gate's save of %u compiled shader(s) took %d frames, %lld ms", compiled,
              saveFrames, static_cast<long long>(saveTimer.elapsed()));
    }

    if (shown) splash.showBusy(QString());
    // NOT recorded in LoadTimeline: that ledger belongs to a scene OPEN, and
    // add() is a documented no-op outside begin()/end(). The startup build's
    // numbers live in the Ogre log and, verb-side, in app.shaderCache()'s
    // compiledThisRun / loadedThisRun — which is what the e2e asserts on.
    qInfo("startup shader build: %u shaders (%u compiled, %u from cache) in %lld ms",
          last - entryTotal, compiled, cached, static_cast<long long>(total.elapsed()));
    return last;
}
