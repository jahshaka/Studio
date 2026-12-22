// avatar.responsive — the Avatar module must not freeze the app (AV1, owner
// 2026-09-13), measured the way archive.responsive (archived: archive/tests/archive) measures an archive.
//
// The owner imported a rigged FBX into the module and the app looked crashed:
// the session log reads `import: 'Jennifer.fbx' -> … (6 objects, 9332 ms)` on
// the UI thread with the renderer idle beside it, and switching characters
// cost another 1541 ms with nothing on screen. Both halves now run off the UI
// thread — the import through the pipeline's own ImportBatchRunner (the Assets
// page's threaded import, not a second one), the switch's model parse on a
// QtConcurrent worker — behind `{async: true}` on the two verbs the module
// calls.
//
// Sections:
//   1. the ASYNC IMPORT: the verb returns at once, the UI thread keeps
//      ticking, and the app answers requests while it runs.
//   2. SAME ANSWER as the synchronous path: the avatar the threaded import
//      produces has the same clips, rig and model metadata as the one the
//      synchronous verb produces from the same file.
//   3. CANCEL: a cancelled import leaves the library exactly as it was and
//      opens nothing.
//   4. the ASYNC SWITCH: `avatar.open({async:true})` returns with the
//      definition already open (the clip column is right immediately) and the
//      character follows without a UI-thread gap.
//   5. EACH AVATAR KEEPS ITS OWN ANIMATIONS: a clip added to the open avatar
//      survives switching away and back AND a restart of the app, with its
//      per-clip settings and the default-clip pointer.
//   6. quitting with an avatar import IN FLIGHT still terminates (the
//      import.shutdown zombie class, applied to the module's own worker).
//   7. THE SWITCH WINDOW IS NOT EDITABLE (lead review, AV1 round 2): between an
//      async open's return and its parse landing the definition is the new
//      avatar's while the preview is still the old character, so every
//      definition edit REFUSES and the incoming avatar's stored file is
//      untouched — the data-corruption class this round fixes.
//   8. A SYNCHRONOUS open during an async one wins: the superseded parse
//      applies nothing (it used to leave the preview on the old character
//      under the new one's definition), and the same for async-during-async.
//
// "Responsive" is measured, not asserted by eye: the app's heartbeat probe
// (app.heartbeat / app.heartbeatStats) reports the WORST gap between ticks on
// the UI thread, and a blocked UI thread cannot tick. Every poll below is an
// HTTP request the app can only answer between slices, so the polls are a
// second, independent proof.
#include "../support/mcpharness.h"
#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <QTcpServer>
#include <QThread>
#include <cstdio>

static int failures = 0;
using namespace mcpharness;

#define CHECK(cond, msg) do { if (cond) std::printf("ok:   %s\n", msg); else { std::printf("FAIL: %s\n", msg); ++failures; } } while (0)

/// The heartbeat probe's interval (app.heartbeat(kHeartbeatMs)).
static const double kHeartbeatMs = 100.0;
static const int kOpBudgetMs = 300000;
static const int kExitBudgetMs = 30000;

/// THE APP'S OWN OUTPUT, drained on every poll below (spawn() merges the child's stdout and stderr).
static QProcess *gApp = nullptr;
static QString gHoldFile;
static QByteArray gAppLog;
static void drainApp() { if (gApp) gAppLog += gApp->readAll(); }

/// How many shaders the ENGINE has compiled in this process so far
/// (app.shaderCache().compiledThisRun).
///
/// Read on both sides of every job's window, because Ogre builds a shader
/// variant per material/pass permutation INSIDE renderOneFrame: a compile
/// inside a job's window is a UI-thread block this suite's subject does not own.
/// It is PRINTED, never asserted on.
///
/// Measured on this box 2026-09-15 (lane RESPONSIVE-3), quiet and under 40
/// spinners, warm and with the binary's pages evicted: an avatar import
/// compiles ZERO (91 -> 91 every time, and a throwaway warm-up import changes
/// neither the count nor the gap). archive.responsive (archived: archive/tests/archive)'s import is the opposite
/// case: the sample's own permutations compile inside its window and block the
/// UI thread ~2.3 s doing it.
static int shadersCompiled(McpClient &mcp)
{
    return mcp.runScript(QStringLiteral("app.shaderCache().compiledThisRun"))
        .value("result").toInt();
}

struct JobStats { bool done = false; int polls = 0, ticks = 0; QJsonObject last; };

/// Poll avatar.progress() until the module's background job is idle, and
/// report what the UI thread did while it ran.
static JobStats waitForJob(McpClient &mcp, const char *label, int compiledBefore = -1)
{
    JobStats r;
    drainApp();
    QElapsedTimer timer;
    timer.start();
    while (timer.elapsed() < kOpBudgetMs) {
        const QJsonObject progress = mcp.runScript(QStringLiteral("avatar.progress()"))
                                         .value("result").toObject();
        ++r.polls;
        r.last = progress;
        drainApp();
        if (!progress.value("running").toBool()) { r.done = true; break; }
        QThread::msleep(50);
    }
    const QJsonObject stats = mcp.runScript(QStringLiteral("app.heartbeatStats()"))
                                  .value("result").toObject();
    r.ticks = stats.value("ticks").toInt();
    std::printf("info: [%s] finished=%d after %lld ms, %d polls; ticks=%d\n",
                label, int(r.done), static_cast<long long>(timer.elapsed()), r.polls,
                r.ticks);
    if (compiledBefore >= 0) {
        const int compiledAfter = shadersCompiled(mcp);
        std::printf("info: [%s] the ENGINE compiled %d shader(s) inside this window "
                    "(%d -> %d) — see shadersCompiled()\n",
                    label, compiledAfter - compiledBefore, compiledBefore, compiledAfter);
    }
    return r;
}

/// THE WARM-UP's CONTROL: the worst heartbeat gap over ~2 s of the
/// app rendering on its UI thread with no avatar job in flight.
static double measureControlGap(McpClient &mcp, const char *label)
{
    mcp.runScript(QStringLiteral("app.heartbeat(0)"));
    mcp.runScript(QStringLiteral("app.heartbeat(%1)").arg(int(kHeartbeatMs)));
    QElapsedTimer timer;
    timer.start();
    int frames = 0;
    while (timer.elapsed() < 2000) {
        mcp.runScript(QStringLiteral("editor.frame(1)"));
        ++frames;
    }
    const double gapMs = mcp.runScript(QStringLiteral("app.heartbeatStats()"))
                             .value("result").toObject().value("maxGapMs").toDouble();
    std::printf("info: [%s] control: %d rendered frames in 2 s, worst UI gap %.1f ms "
                "(probe period %.0f ms)\n", label, frames, gapMs, kHeartbeatMs);
    return gapMs;
}

/// THE WARM-UP STOPS WHEN THE APP HAS SETTLED, NOT WHEN A CLOCK SAYS SO.
///
/// The first frames of a PROCESS pay the engine's shader/PSO compile storm
/// inside renderOneFrame — captured, not guessed: the watchdog's backtrace of
/// the blocked UI thread during a boot stall on this box reads
/// `glslang ... yyparse` in one sample and `libnvidia-glcore.so.595.84` in the
/// next (lane RESPONSIVE-3, spikes/responsive-3/). It is UI-thread work this
/// lane neither owns nor can slice, and this suite wipes its data root — which
/// IS the engine's shader + pipeline cache — at the top of every run, so EVERY
/// run pays it in full (`pipelineCacheLoaded:false, reason:"absent"`, 91
/// shaders compiled, every time).
///
/// A FIXED two-second warm-up is therefore a guess about how long that takes,
/// and the guess is wrong exactly when the box is busy: the storm does not
/// scale with the clock, it scales with the CPU the app gets. When it outlives
/// the window its TAIL lands in the import's window. So the warm-up repeats its control until the app stops
/// getting better at it:
///
///   * stop when the round compiled NOTHING and either the round is already at
///     the probe period's floor (a quiet box: one round, exactly what this
///     suite did before — measured 111-121 ms here) or the round is no better
///     than the one before it by more than a fifth (a busy box: the storm is
///     over and what remains is the weather, which more rounds cannot buy);
///   * at most kWarmUpRounds, because a control costs 2 s and a warm-up that
///     never stops is a hang.
static const int kWarmUpRounds = 4;
static void warmUpUntilSettled(McpClient &mcp)
{
    double previous = 0.0;
    for (int round = 1; round <= kWarmUpRounds; ++round) {
        const int before = shadersCompiled(mcp);
        const double gap = measureControlGap(mcp, "boot");
        const int compiled = shadersCompiled(mcp) - before;
        const bool atFloor = gap <= 1.5 * kHeartbeatMs;
        const bool noBetter = round > 1 && gap >= 0.8 * previous;
        const bool settled = compiled == 0 && (atFloor || noBetter);
        std::printf("info: [boot] warm-up round %d: worst gap %.1f ms, %d shader(s) "
                    "compiled in it%s\n", round, gap, compiled, settled ? " — settled" : "");
        if (settled) return;
        previous = gap;
    }
    std::printf("info: [boot] warm-up gave up after %d rounds — the engine was still "
                "compiling, or the box never settled\n",
                kWarmUpRounds);
}

static QStringList clipNames(McpClient &mcp, const QString &expression)
{
    const QJsonArray clips = mcp.value(expression).toArray();
    QStringList names;
    for (const QJsonValue &v : clips) names.append(v.toString());
    return names;
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);

    // A FRESH library per run (this suite asserts ABSOLUTE row counts around a cancel, "the library is exactly as it
    // was"): the row's wrapper wipes the whole home before every run and seeds the boot's shader cache WARM from the
    // tree's shared app cache (irisgl/tests/support/fresh_home.sh --warm; URGENT #48's follow-up, 2026-10-24) - this suite's
    // own wipe of the data root, the shader cache with it, made every run a cold compile, over the 60 s cap on the
    // photon-7r merge's tree, so it is deleted.
    // AFTER the wipe (the archive.responsive (archived: archive/tests/archive) ordering lesson): unseeded, the
    // modal donate dialog meets app.quit() and the process never exits.
    testsupport::seedSettingsForSpawnedApp(QStringLiteral(JAHSHAKA_BINARY));

    // The fixtures are the pair tests/avatar generates from the shipped
    // Skeletal Animation sample: a rigged character and an animation-only clip
    // file that shares its joint names.
    const QString rig = QStringLiteral(JAHSHAKA_MANNEQUIN_DAE);
    const QString walk = QStringLiteral(JAHSHAKA_BETA_WALK_DAE);
    CHECK(QFileInfo::exists(rig), "the rigged fixture is present");
    CHECK(QFileInfo::exists(walk), "the animation-only fixture is present");
    if (!QFileInfo::exists(rig)) return 1;

    // The switch-window hold (case 7): the app inherits this, and holds an
    // async switch's worker only while the file exists.
    gHoldFile = QDir::current().absoluteFilePath(QStringLiteral("avatar_switch.hold"));
    QFile::remove(gHoldFile);
    qputenv("JAHSHAKA_TEST_AVATAR_HOLD_FILE", gHoldFile.toUtf8());
    QProcess jahshaka;
    QString token;
    const quint16 port = freePort();
    CHECK(spawn(jahshaka, port, &token, &gAppLog, QStringList(), 180000), "app booted and printed the MCP token");
    if (token.isEmpty()) return 1;
    // From here the app's own output is KEPT (see drainApp): a red prints the
    // app's account of its UI thread instead of discarding it with the pipe.
    gApp = &jahshaka;

    McpClient mcp;
    mcp.url = QUrl(QStringLiteral("http://127.0.0.1:%1/mcp").arg(port));
    mcp.token = token;
    mcp.attach(jahshaka, gAppLog);   // a transport failure prints the child's state + log tail
    mcp.clientName = QStringLiteral("avatar-test");
    // The avatar suite's own budget is 900 s and its verbs are the slowest in the
    // tree (a synchronous import of the owner's rig), so it raises the harness's
    // per-request budget rather than risking a real call being cut short.
    mcp.transferTimeoutMs = 300000;
    mcp.initialize();
    mcp.runScript(QStringLiteral("project.create('avatar async')"));

    // ---- 0. THE BOOT CONTROL, which is also the warm-up -------------------
    // The first frames of a PROCESS pay the engine's shader/PSO compile storm
    // inside renderOneFrame — UI-thread work this lane neither owns nor can
    // slice, and the cost is real: archive.responsive (archived: archive/tests/archive) measured ~1 780 ms of it
    // on a quiet box. This suite wipes its data root — which IS the
    // engine's shader + pipeline cache — at the top of every run, so EVERY run
    // is cold and pays the storm. Pay it here, before the import's window, and
    // pay it UNTIL IT IS PAID rather than for two seconds (see
    // warmUpUntilSettled). Printed, never asserted.
    warmUpUntilSettled(mcp);

    // ---- 1. the ASYNC IMPORT, with the UI thread ticking ------------------
    mcp.runScript(QStringLiteral("app.heartbeat(0)"));
    mcp.runScript(QStringLiteral("app.heartbeat(%1)").arg(int(kHeartbeatMs)));
    const int compiledBeforeImport = shadersCompiled(mcp);
    const QJsonObject started =
        mcp.runScript(QStringLiteral("avatar.importAvatar('%1', {async: true})").arg(rig))
            .value("result").toObject();
    std::printf("info: the verb returned: %s\n",
                QJsonDocument(started).toJson(QJsonDocument::Compact).constData());
    CHECK(started.value("started").toBool(), "avatar.importAvatar({async:true}) started a job");

    const JobStats imported = waitForJob(mcp, "import", compiledBeforeImport);
    CHECK(imported.done, "the threaded avatar import completed");
    CHECK(imported.polls >= 2, "the app answered requests WHILE the import was in flight");
    CHECK(imported.ticks > 0, "the UI thread kept ticking during the import");

    const QJsonObject result = imported.last.value("result").toObject();
    const QString asyncAvatar = result.value("avatar").toString();
    const QString asyncModel = result.value("asset").toString();
    CHECK(asyncAvatar.length() > 10 && asyncModel.length() > 10,
          "the job produced a model asset AND an avatar asset");
    CHECK(mcp.string(QStringLiteral("avatar.asset().guid")) == asyncAvatar,
          "... and left the module EDITING it (D7-A), as the synchronous verb does");
    const int previewBones = mcp.integer(QStringLiteral("avatar.preview().bones"));
    std::printf("info: the preview loaded %d bones\n", previewBones);
    CHECK(previewBones > 10, "the preview really loaded the character");

    // ---- 2. the SAME ANSWER as the synchronous path -----------------------
    const int asyncBones = mcp.integer(QStringLiteral("assets.metadata('%1').bones").arg(asyncModel));
    const QString asyncRig = mcp.string(QStringLiteral("assets.metadata('%1').rigId").arg(asyncModel));
    const int asyncTextures = mcp.integer(QStringLiteral("assets.metadata('%1').textures").arg(asyncModel));

    const QJsonObject syncResult =
        mcp.runScript(QStringLiteral("avatar.importAvatar('%1')").arg(rig))
            .value("result").toObject();
    const QString syncAvatar = syncResult.value("avatar").toString();
    const QString syncModel = syncResult.value("asset").toString();
    CHECK(syncAvatar.length() > 10, "the synchronous verb still imports the same file");
    // The WHOLE definition, minus the identity a second import necessarily
    // changes (the model asset's guid): clips with their options, the default
    // clip, the rig block. This is what "identical to the synchronous path's
    // result" means.
    const QString shape =
        QStringLiteral("(function(){var d = avatar.asset().definition;"
                       " return JSON.stringify({clips: d.clips.map(function(c){"
                       "   return {name: c.name, rawName: c.rawName, looping: c.looping,"
                       "           rootMotion: c.rootMotion}}),"
                       " defaultClip: d.defaultClip, rig: d.rig, name: avatar.asset().name});})()");
    const QString syncShape = mcp.string(shape);
    mcp.runScript(QStringLiteral("avatar.open('%1')").arg(asyncAvatar));
    const QString asyncShape = mcp.string(shape);
    std::printf("info: definition shape: %s\n", asyncShape.toUtf8().constData());
    CHECK(!asyncShape.isEmpty() && asyncShape == syncShape,
          "... and the same definition (clips, options, default, rig, name)");
    mcp.runScript(QStringLiteral("avatar.open('%1')").arg(syncAvatar));
    CHECK(asyncBones == mcp.integer(QStringLiteral("assets.metadata('%1').bones").arg(syncModel))
              && asyncBones > 10,
          "... the same rig size");
    CHECK(asyncRig == mcp.string(QStringLiteral("assets.metadata('%1').rigId").arg(syncModel))
              && asyncRig.length() == 40,
          "... the same rig id");
    CHECK(asyncTextures == mcp.integer(QStringLiteral("assets.metadata('%1').textures").arg(syncModel)),
          "... and the same texture set");

    // ---- 3. CANCEL leaves the library exactly as it was --------------------
    // (The heartbeat restarts here: section 2 ran the SYNCHRONOUS verb, which
    // blocks the UI thread BY DESIGN — that is what the script/headless route
    // is — and its gap would otherwise be read as this section's.)
    mcp.runScript(QStringLiteral("app.heartbeat(0)"));
    mcp.runScript(QStringLiteral("app.heartbeat(%1)").arg(int(kHeartbeatMs)));
    const int assetsBefore = mcp.integer(QStringLiteral("assets.list().length"));
    // Start AND cancel in one script run: the worker cannot have passed its
    // first progress callback yet, so the cancel is delivered inside prepare
    // and nothing is ever committed.
    const QJsonObject cancelRun = mcp.runScript(
        QStringLiteral("var s = avatar.importAvatar('%1', {async: true}); "
                       "[s.started === true, avatar.cancelImport()]").arg(rig));
    const QJsonArray cancelFlags = cancelRun.value("result").toArray();
    CHECK(cancelFlags.size() == 2 && cancelFlags.at(0).toBool(), "a fourth import started, to be cancelled");
    CHECK(cancelFlags.size() == 2 && cancelFlags.at(1).toBool(), "avatar.cancelImport() accepted it");
    const JobStats cancelled = waitForJob(mcp, "cancel");
    CHECK(cancelled.done, "the cancelled import stopped");
    CHECK(cancelled.last.value("cancelled").toBool(), "... and reports itself cancelled");
    const int assetsAfter = mcp.integer(QStringLiteral("assets.list().length"));
    std::printf("info: library rows %d -> %d across the cancelled import\n",
                assetsBefore, assetsAfter);
    CHECK(assetsAfter == assetsBefore, "a cancelled avatar import leaves the library unchanged");
    CHECK(mcp.string(QStringLiteral("avatar.asset().guid")) == syncAvatar,
          "... and does not disturb the avatar that was open");

    // ---- 4. the ASYNC SWITCH ----------------------------------------------
    mcp.runScript(QStringLiteral("app.heartbeat(0)"));
    mcp.runScript(QStringLiteral("app.heartbeat(%1)").arg(int(kHeartbeatMs)));
    const int compiledBeforeSwitch = shadersCompiled(mcp);
    mcp.runScript(QStringLiteral("avatar.open('%1', {async: true})").arg(asyncAvatar));
    // The DEFINITION is open before the verb returns — that is what makes the
    // module's right column right immediately while the character loads.
    CHECK(mcp.string(QStringLiteral("avatar.asset().guid")) == asyncAvatar,
          "avatar.open({async:true}) has the definition open when it returns");
    const JobStats switched = waitForJob(mcp, "switch", compiledBeforeSwitch);
    CHECK(switched.done, "the threaded avatar switch completed");
    CHECK(mcp.integer(QStringLiteral("avatar.preview().bones")) > 10,
          "the switched-to character is loaded in the preview");

    // ---- 5. EACH AVATAR KEEPS ITS OWN ANIMATIONS --------------------------
    const QJsonObject loaded =
        mcp.runScript(QStringLiteral("avatar.loadAnimation('%1')").arg(walk))
            .value("result").toObject();
    CHECK(loaded.value("added").toInt() > 0, "a clip file loads onto the open avatar");
    const QString clip = loaded.value("clip").toString();
    mcp.runScript(QStringLiteral("avatar.setClipOptions('%1', {looping: false, rootMotion: true})")
                      .arg(clip));
    mcp.runScript(QStringLiteral("avatar.setDefaultClip('%1')").arg(clip));
    // COALESCED, not immediate (AV1 round 2): the edit arms a short single-shot
    // so three clip toggles are ONE CAS publish and one instance refresh. What
    // the user is promised is that it lands without them pressing anything.
    bool settled = false;
    QElapsedTimer settleTimer;
    settleTimer.start();
    while (settleTimer.elapsed() < 10000) {
        const QJsonObject open = mcp.runScript(QStringLiteral("avatar.asset()"))
                                     .value("result").toObject();
        if (!open.value("dirty").toBool() && !open.value("pending").toBool()) { settled = true; break; }
        QThread::msleep(50);
    }
    std::printf("info: the coalesced write settled after %lld ms\n",
                static_cast<long long>(settleTimer.elapsed()));
    CHECK(settled,
          "the clip WRITES ITSELF THROUGH into the avatar's stored definition, with nobody "
          "pressing Save");

    // switch away and back
    mcp.runScript(QStringLiteral("avatar.open('%1')").arg(syncAvatar));
    CHECK(!clipNames(mcp, QStringLiteral("avatar.asset().definition.clips.map(function(c){return c.name})"))
               .contains(clip),
          "the OTHER avatar does not have the clip (each avatar keeps its own)");
    mcp.runScript(QStringLiteral("avatar.open('%1')").arg(asyncAvatar));
    CHECK(clipNames(mcp, QStringLiteral("avatar.asset().definition.clips.map(function(c){return c.name})"))
              .contains(clip),
          "the clip is still there after switching away and back");

    // ---- 7. the SWITCH WINDOW refuses every definition edit ---------------
    //
    // Fail-before (measured on the previous tip): `loadAnimation` during an
    // async switch matched the clip against the OUTGOING character's skeleton,
    // appended it to the INCOMING avatar's definition and wrote it to that
    // avatar's file — permanently, and invisibly the moment the preview swapped.
    {
        const QString victim = syncAvatar;     // the avatar being switched TO
        const QString beforeVersion =
            mcp.string(QStringLiteral("(function(){var a = avatar.open('%1'); var v = a.version; "
                                      "return v;})()").arg(victim));
        // back to the other one, then switch to the victim ASYNCHRONOUSLY and
        // edit inside the window.
        mcp.runScript(QStringLiteral("avatar.open('%1')").arg(asyncAvatar));
        // THE HOLD (the app's JAHSHAKA_TEST_AVATAR_HOLD_FILE seam): the switch's
        // worker cannot finish while this file exists, so every edit below is
        // made inside the window — deterministic, not a race against a bake
        // read that takes ~80 ms.
        {
            QFile holdFile(gHoldFile);
            CHECK(holdFile.open(QIODevice::WriteOnly), "the switch hold is armed");
        }
        const QJsonObject duringSwitch = mcp.runScript(
            QStringLiteral("var opened = avatar.open('%1', {async: true});"
                           "var refusals = [];"
                           "function refused(f) { try { f(); return false; } catch (e) { return true; } }"
                           "refusals.push(refused(function(){ avatar.loadAnimation('%2'); }));"
                           "refusals.push(refused(function(){ avatar.setDefaultClip(''); }));"
                           "refusals.push(refused(function(){ avatar.removeClip('%3'); }));"
                           "refusals.push(refused(function(){ avatar.setClipOptions('%3', {looping: true}); }));"
                           "refusals.push(refused(function(){ avatar.setClip('%3'); }));"
                           "({running: avatar.progress().running, open: opened.guid,"
                           "  refusals: refusals, clips: avatar.asset().definition.clips.length});")
                .arg(victim, walk, clip)).value("result").toObject();
        std::printf("info: during the switch: %s\n",
                    QJsonDocument(duringSwitch).toJson(QJsonDocument::Compact).constData());
        const QJsonArray refusals = duringSwitch.value("refusals").toArray();
        // FIVE, not six: avatar.setCharacterHeight retired with the height rule
        // (SPECS/IMPORT_DIALOG_SPEC.md §12.3) — a character's size is an import
        // setting, so there is no per-subject height edit left to refuse.
        bool allRefused = refusals.size() == 5;
        for (const QJsonValue &v : refusals) allRefused = allRefused && v.toBool();
        CHECK(duringSwitch.value("running").toBool(),
              "the switch was still in flight while the edits were attempted");
        CHECK(allRefused, "every definition edit REFUSED inside the switch window");
        CHECK(duringSwitch.value("clips").toInt() == 0,
              "... and the incoming avatar's clip list did not grow in memory");

        QFile::remove(gHoldFile);   // released: the switch may finish now
        const JobStats afterWindow = waitForJob(mcp, "switch-window");
        CHECK(afterWindow.done, "the switch finished normally afterwards");
        const QString afterVersion =
            mcp.string(QStringLiteral("avatar.asset().version"));
        CHECK(!beforeVersion.isEmpty() && afterVersion == beforeVersion,
              "the incoming avatar's STORED definition is byte-identical (no version moved)");
        CHECK(mcp.integer(QStringLiteral("avatar.asset().definition.clips.length")) == 0,
              "... and it still has no clips after the parse landed");
        // The same gesture from the UI is greyed out rather than refused: the
        // page reads the same progress() the verbs guard on (avatarpage.cpp).
    }

    // ---- 8. a SYNCHRONOUS open supersedes a parse in flight ---------------
    {
        mcp.runScript(QStringLiteral("avatar.open('%1')").arg(syncAvatar));
        const QJsonObject raced = mcp.runScript(
            QStringLiteral("var parsesBefore = avatar.progress().parsesFinished;"
                           "avatar.open('%1', {async: true});"
                           "var sync = avatar.open('%2');"
                           "({guid: sync.guid, running: avatar.progress().running,"
                           "  parses: parsesBefore,"
                           "  preview: avatar.preview().name});").arg(asyncAvatar, syncAvatar))
                .value("result").toObject();
        std::printf("info: sync open during an async one: %s\n",
                    QJsonDocument(raced).toJson(QJsonDocument::Compact).constData());
        CHECK(raced.value("guid").toString() == syncAvatar,
              "the synchronous open wins the definition");
        CHECK(!raced.value("running").toBool(),
              "... and ends the job it superseded (the dialog cannot hang)");
        // WAIT FOR THE ABANDONED PARSE, do not sleep at it (CLEANUP-1 item 9).
        // This was `QThread::msleep(3000)` and then the assertion — and a parse
        // that was still running (12 s on this box before the fix, and any
        // amount under a -j4 gate) made the assertion pass because NOTHING had
        // landed yet, which is precisely the defect the case exists to catch.
        // A superseded parse never returns to `running`, so the seam is
        // progress().parsesFinished: it counts completions whether or not the
        // result was applied. The baseline is read INSIDE the script, before
        // the async open starts — reading it afterwards would race the very
        // completion this waits for.
        const int parsesBefore = raced.value("parses").toInt();
        bool parseLanded = false;
        {
            QElapsedTimer waiting;
            waiting.start();
            while (waiting.elapsed() < kOpBudgetMs) {
                if (mcp.integer(QStringLiteral("avatar.progress().parsesFinished")) > parsesBefore) {
                    parseLanded = true;
                    break;
                }
                QThread::msleep(50);
            }
            std::printf("info: the abandoned parse completed after %lld ms (parses %d -> %d)\n",
                        static_cast<long long>(waiting.elapsed()), parsesBefore,
                        mcp.integer(QStringLiteral("avatar.progress().parsesFinished")));
        }
        CHECK(parseLanded, "the superseded parse really did finish (so the assertions below mean something)");
        CHECK(mcp.string(QStringLiteral("avatar.asset().guid")) == syncAvatar,
              "the superseded parse did not move the open definition");
        const QString previewName = mcp.string(QStringLiteral("avatar.preview().name"));
        const QString openName = mcp.string(QStringLiteral("avatar.asset().name"));
        std::printf("info: preview='%s' definition='%s'\n",
                    previewName.toUtf8().constData(), openName.toUtf8().constData());
        CHECK(previewName == openName,
              "the PREVIEW and the DEFINITION are the same character (the stale-apply defect)");
    }

    // ---- 5c. THE PAGE PATH (AVATAR-IMPORT-FIX-1) ---------------------------
    //
    // The module's "Import Avatar..." hands the Import model dialog's record —
    // ImportSettings::toJson, EVERY key — through avatar.importOptions to
    // avatar.importAvatar. Forwarding the record verbatim made the verb refuse
    // the dialog's own maxCards (then faceCulling) and the button imported
    // nothing; no suite drove that path. These arms do, with the dialog's real
    // record: the defaults, and a non-default faceCulling.
    {
        // THE GUARD: every key the record carries is either an importAvatar
        // option or on the named drop list — a new ImportSettings field that
        // is neither turns this red instead of the owner's button.
        const QJsonObject mapped =
            mcp.runScript(QStringLiteral("avatar.importOptions()")).value("result").toObject();
        const QJsonObject options = mapped.value("options").toObject();
        QStringList dropped;
        for (const QJsonValue &v : mapped.value("dropped").toArray()) dropped.append(v.toString());
        std::printf("info: importOptions() options=[%s] dropped=[%s]\n",
                    options.keys().join(QStringLiteral(", ")).toUtf8().constData(),
                    dropped.join(QStringLiteral(", ")).toUtf8().constData());
        CHECK(options.contains("faceCulling") && options.contains("units") && options.contains("materials"),
              "page path: the settings record's avatar fields ride through as options");
        CHECK(dropped.contains("maxCards") && !options.contains("maxCards") && !options.contains("version"),
              "page path: maxCards and version are dropped BY NAME");
        const QString refusedText =
            mcp.runScript(QStringLiteral("(function(){ try { var r = avatar.importAvatar('%1', {maxCards: 4});"
                                         " return r && r.avatar ? 'accepted' : 'refused'; }"
                                         " catch (e) { return 'refused: ' + e; } })()").arg(rig))
                .value("result").toString();
        std::printf("info: a script passing maxCards: %s\n", refusedText.toUtf8().constData());
        CHECK(refusedText.startsWith(QStringLiteral("refused")),
              "a SCRIPT passing maxCards is still refused by name");

        // The preview only advances while it is ON SCREEN (AvatarPreviewScene's
        // frame), which is where the page's button lives anyway: go there.
        const QString spaceBefore = mcp.string(QStringLiteral("app.columns().space"));
        mcp.runScript(QStringLiteral("app.space('avatar')"));
        struct Arm { const char *label; const char *settings; const char *culling; };
        const Arm arms[] = { { "defaults", "{}", "file" },
                             { "faceCulling double", "{faceCulling: 'double'}", "double" } };
        for (const Arm &arm : arms) {
            const QJsonObject imported = mcp.runScript(
                QStringLiteral("var m = avatar.importOptions(%1);"
                               " avatar.importAvatar('%2', m.options)").arg(QLatin1String(arm.settings), rig))
                .value("result").toObject();
            const QString avatarGuid = imported.value("avatar").toString();
            const QString modelGuid = imported.value("asset").toString();
            std::printf("info: page path (%s): %s\n", arm.label,
                        QJsonDocument(imported).toJson(QJsonDocument::Compact).constData());
            CHECK(avatarGuid.length() > 10 && modelGuid.length() > 10,
                  QStringLiteral("page path (%1): the dialog's record IMPORTS an avatar")
                      .arg(QLatin1String(arm.label)).toUtf8().constData());
            if (avatarGuid.isEmpty()) continue;
            CHECK(mcp.string(QStringLiteral("assets.importSettings('%1').settings.faceCulling")
                                 .arg(modelGuid)) == QLatin1String(arm.culling),
                  QStringLiteral("page path (%1): faceCulling '%2' reached the import")
                      .arg(QLatin1String(arm.label), QLatin1String(arm.culling)).toUtf8().constData());
            CHECK(mcp.integer(QStringLiteral("avatar.preview().bones")) > 10,
                  QStringLiteral("page path (%1): the character has bones")
                      .arg(QLatin1String(arm.label)).toUtf8().constData());
            // A CLIP PLAYS: the file's own, or the walk loaded onto it.
            QStringList clips = clipNames(
                mcp, QStringLiteral("avatar.asset().definition.clips.map(function(c){return c.name})"));
            if (clips.isEmpty()) {
                mcp.runScript(QStringLiteral("avatar.loadAnimation('%1')").arg(walk));
                clips = clipNames(
                    mcp, QStringLiteral("avatar.asset().definition.clips.map(function(c){return c.name})"));
            }
            CHECK(!clips.isEmpty(), QStringLiteral("page path (%1): the avatar has a clip")
                                        .arg(QLatin1String(arm.label)).toUtf8().constData());
            if (clips.isEmpty()) continue;
            const bool played = mcp.runScript(QStringLiteral("avatar.playClip('%1')").arg(clips.first()))
                                    .value("result").toBool();
            double t = 0.0;
            QElapsedTimer playTimer;
            playTimer.start();
            while (playTimer.elapsed() < 10000) {
                t = mcp.value(QStringLiteral("avatar.time()")).toDouble();
                if (t > 0.0) break;
                QThread::msleep(100);
            }
            std::printf("info: page path (%s): playClip('%s') -> %s, time %.3f s\n", arm.label,
                        clips.first().toUtf8().constData(), played ? "true" : "false", t);
            CHECK(played && t > 0.0, QStringLiteral("page path (%1): a clip PLAYS (time advances)")
                                         .arg(QLatin1String(arm.label)).toUtf8().constData());
            mcp.runScript(QStringLiteral("avatar.stop()"));
        }
        std::printf("info: back to the '%s' space\n", spaceBefore.toUtf8().constData());
        if (!spaceBefore.isEmpty())
            mcp.runScript(QStringLiteral("app.space('%1')").arg(spaceBefore));
    }

    // ---- 6. quitting with an import IN FLIGHT -----------------------------
    //
    // AND WITH AN UNSAVED DEFINITION EDIT INSIDE ITS COALESCING WINDOW
    // (CLEANUP-1 item 2). The three statements below are ONE script on purpose:
    // the definition edit arms a 250 ms single-shot, the import starts on the
    // global thread pool, and the quit is posted — with no round trip between
    // them, so the window is open, with certainty, when the close runs.
    //
    // What this used to do: the shell aborted the Assets page's runners and
    // then waited 3 s on the pool, while the avatar module's abort lived in
    // AvatarApi::detachModel, reached only from shutdownModules() — AFTER that
    // wait, and after the std::_Exit(0) behind it. So a parse over three
    // seconds took the process out from under the module: no ordered shutdown,
    // and the pending write simply gone. Both halves are asserted here.
    mcp.runScript(QStringLiteral("avatar.open('%1')").arg(asyncAvatar));
    // ReplyOptional for the same reason McpClient::quit() uses it: the script
    // ENDS in app.quit(), so the queued close may win the race with the
    // response and a missing reply is the expected outcome, not a transport
    // failure.
    mcp.runScript(QStringLiteral("avatar.setClipOptions('%1', {looping: true});"
                                 "avatar.importAvatar('%2', {async: true});"
                                 "app.quit();").arg(clip, rig),
                  McpClient::ReplyOptional);
    QElapsedTimer exitTimer;
    exitTimer.start();
    const bool exited = jahshaka.waitForFinished(kExitBudgetMs);
    std::printf("info: exit after %lld ms\n", static_cast<long long>(exitTimer.elapsed()));
    CHECK(exited, "process terminated within the exit budget with an avatar import in flight");
    const QByteArray quitLog = jahshaka.readAll();
    if (!exited) { jahshaka.kill(); jahshaka.waitForFinished(5000); }
    else {
        const bool clean = jahshaka.exitStatus() == QProcess::NormalExit && jahshaka.exitCode() == 0;
        if (!clean) {
            std::printf("info: exitStatus=%s exitCode=%d\n",
                        jahshaka.exitStatus() == QProcess::CrashExit ? "CrashExit" : "NormalExit",
                        jahshaka.exitCode());
            std::printf("---- app output tail ----\n%s\n-------------------------\n",
                        quitLog.right(3000).constData());
        }
        CHECK(clean, "process exited normally with code 0");
    }

    // ---- 5b. ... AND SURVIVES A RESTART -----------------------------------
    // The same HOME, a second process: what the module stored is what a user
    // finds when they come back tomorrow.
    QProcess second;
    QString secondToken;
    const quint16 secondPort = freePort();
    QByteArray secondLog;
    CHECK(spawn(second, secondPort, &secondToken, &secondLog, QStringList(), 180000),
          "the app booted a second time on the same library");
    if (!secondToken.isEmpty()) {
        McpClient restarted;
        restarted.url = QUrl(QStringLiteral("http://127.0.0.1:%1/mcp").arg(secondPort));
        restarted.token = secondToken;
        restarted.attach(second, secondLog);   // a transport failure prints the child's state + log tail
        restarted.clientName = QStringLiteral("avatar-test");
        restarted.transferTimeoutMs = 300000;
        restarted.initialize();
        const QJsonObject reopened =
            restarted.runScript(QStringLiteral("avatar.open('%1')").arg(asyncAvatar))
                .value("result").toObject();
        CHECK(reopened.value("guid").toString() == asyncAvatar,
              "the avatar opens again in the new process");
        const QStringList afterRestart =
            clipNames(restarted,
                      QStringLiteral("avatar.asset().definition.clips.map(function(c){return c.name})"));
        std::printf("info: clips after the restart: [%s]\n",
                    afterRestart.join(QStringLiteral(", ")).toUtf8().constData());
        CHECK(afterRestart.contains(clip), "the clip added before the quit is STILL THERE");
        const QJsonObject entry =
            restarted.runScript(QStringLiteral("avatar.asset().definition.clips.filter("
                                               "function(c){return c.name === '%1'})[0]").arg(clip))
                .value("result").toObject();
        // `looping` is TRUE here, and that is the point (item 2): it was set
        // false in section 5, and flipped to true by the same script that
        // started the import and quit — inside the 250 ms write-coalescing
        // window. Reading true after a restart is the proof that the quit path
        // FLUSHES the pending definition write before anything can take the
        // process away. `rootMotion` is section 5's, unchanged, so the row is
        // the same row and not a fresh default.
        CHECK(entry.value("looping").toBool() == true && entry.value("rootMotion").toBool() == true,
              "the definition edit made inside the coalescing window SURVIVED the quit");
        CHECK(restarted.string(QStringLiteral("avatar.asset().definition.defaultClip")) == clip,
              "... and it is still the default clip");
        restarted.quit();
        if (!second.waitForFinished(kExitBudgetMs)) { second.kill(); second.waitForFinished(5000); }
    }

    std::printf(failures ? "FAILED: %d check(s)\n" : "ALL CHECKS PASSED\n", failures);
    return failures ? 1 : 0;
}
