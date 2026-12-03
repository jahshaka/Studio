// The shader cache as the APPLICATION exposes it: the verbs, the CLI flag, and
// the startup shader build that now runs behind the launch screen.
//
// The container suite next door proves the file format survives abuse. This one
// proves the product-level contract, and it does it the only way that is worth
// anything — by launching the REAL binary into a scratch HOME and reading what
// `app.shaderCache()` says each time (the import.shutdown / open.responsive
// pattern). ONE ROW A LAUNCH (TESTING-SPEED-B3 made two of one row of five launches; HARNESS-4 split the
// first by proof, 2026-10-29: three launches priced 48.36 s, over a row's 45-s law, and 60.09 s
// TIMEOUT on 8B's loaded check; URGENT #136 split runs 1 and 2, 2026-11-02: shadercache.app.coldwarm,
// 32.08 s quiet, timed out at 60.02 s and 60.11 s on two loaded master checks - each part keeps the laws
// of the launch it holds), a fixture chain on one home:
//
// shadercache.app.cold (`--cold`) — run 1 on a wiped data root; it keeps the numbers run 2's laws read
//                 (its app.shaderCache() object, cold-run.json in the home) - FIXTURES_SETUP;
// shadercache.app.warm (`--warm`) — run 2 alone on the home run 1 left (it refuses a home with no cache
//                 or no cold-run.json): its laws read run 1's numbers from that file - FIXTURES_SETUP for
// shadercache.app.warm_saved (`--warm-saved`) — run 2b alone, on the home run 2 saved (it refuses a home with no
//                 global-pass record): a warm launch whose record holds its key - the user's every launch from the
//                 second - laws: the gate's pass ran and drew what the editor draws - FIXTURES_SETUP for
// shadercache.app.cleared (`--cleared`) — run 3 alone, on the home run 2b left warm (it refuses a home
//                 with no cache to clear);
// shadercache.app.cold_gate_gap / .warm_gate_gap (`--gap cold|warm`, no launch) — THE GATE's GAP LAW read from run 1's /
//                 run 2's kept numbers (cold-run.json / warm-run.json, written before any law of the run): its own row, so
//                 its red never silences the chain (gateGapLaw);
// app.window_at_once (`--window-at-once`, no launch) — run 1's window shown at the UI thread's first turn after the
//                 gate (windowAtOnceLaw);
// shadercache.app.clean (`--clean`, no launch) — the FIXTURES_CLEANUP: the home removed after every
//                 part that ran (ctest's order, URGENT #133):
//   run 1, cold : the cache reports itself enabled and located, the startup
//                 gate builds shaders BEFORE the window (compiledThisRun > 0),
//                 app.saveShaderCache() writes files, app.clearShaderCache()
//                 removes them, and the session survives its own cache being
//                 deleted underneath it.
//   run 2, warm : after run 1 has quit and saved, a second launch serves its
//                 shaders from the cache and compiles NOTHING AT ALL — the
//                 steady state every launch after the first sees. (It was a
//                 third launch of its own until TESTING-SPEED-B3: the recorded
//                 warm-up SET, whose replay used to add a handful of permutations
//                 to the first warm launch, was deleted in WARMUPSET-2, so the
//                 first warm launch IS the steady state; its compiled == 0 bar
//                 is asserted here.) This is the whole feature, asserted.
//   run 3       : --clear-shader-cache makes a warm launch cold again, and the
//                 run still succeeds. Our r.InvalidateCachedShaders.
//
// shadercache.app.churn (archived: archive/tests/shadercache) (`--churn`, stage-close) — its own home: a cold launch
// seeds the cache (the state the churn ran on as run 5 of the old row), then
// THE SAVE UNDER CHURN. Every World post row through every
//                 value, the player in and out, 300 SKY CHANGES, a save after
//                 each step — the path that crashed three instances on
//                 2026-09-14. Asserts the process survives it AND that neither
//                 fork d6348decd (was 0035)'s guard nor its pass-cache overflow warning
//                 ever had to fire. The sky phase is the one that makes this
//                 run a REGRESSION test rather than a hope: before the fix
//                 (lane shadercache-2) those 300 captures minted 300 permanent
//                 Hlms pass-cache entries and the warning fired at 256.
//                 (The field is 13 bits since fork d6348decd (was 0046) and the
//                 churn asserts the live count instead of the warning. And it
//                 asserts a DELTA across the sky loop, not an absolute after
//                 it: the absolute is that delta plus a baseline nobody
//                 controls, so a legitimate new pass property used to red this
//                 suite with no regression in it.)
#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QRegularExpression>
#include <cstdio>

static int failures = 0;
#define CHECK(cond, msg) do { if (cond) std::printf("ok:   %s\n", msg); \
    else { std::printf("FAIL: %s\n", msg); ++failures; } } while (0)

namespace {

/// The last run's merged stdout+stderr, for the assertions that are about what
/// the app SAID rather than about what app.shaderCache() reported.
QString gLastOutput;

/// The LAST `<marker> {json}` line of a run's output, as an object. The marker
/// prefix keeps it findable in a log the engine also writes to; a run may print
/// several different markers (run 5 samples the cache either side of its sky
/// loop), so the scan is parameterised.
QJsonObject markerObject(const QString &out, const QString &marker)
{
    QJsonObject last;
    for (const QString &line : out.split('\n')) {
        const int at = line.indexOf(marker);
        if (at < 0) continue;
        last = QJsonDocument::fromJson(line.mid(at + marker.size()).toUtf8()).object();
    }
    return last;
}

/// THE GATE DRAWS WHAT THE EDITOR DRAWS (SHADER-SYSTEM-1 stage 7a): what the editor's frames built IN A FRAME since the
/// startup gate returned - `after` (app.asyncShaders() once the script's frames left nothing pending) against its
/// `atGate` (the totals as the gate returned). Graphics permutations and low-level pipelines: 0 each (red before the
/// gate warmed the editor's sample count, its HUD and its sky-less first state: >= 3 + the HUD,
/// spikes/shader-system/ss7/gate-measure). The compute counters are printed beside them: the scripted editor's view is
/// SYNCHRONOUS (main.cpp, livecompiles::setAsyncPolicy) and owes every frame whole, so a new scene's per-job convolution
/// pipelines are joined in its frame (its price, ~0.05 ms) - reported, not barred.
/// THE LAW's WINDOW is the editor's frames after the gate until nothing is pending. The HUD's two permutations
/// (Jahshaka/OverlayFill, Fonts/DebugFont) are built at SHUTDOWN in this run (the scene-less frame after the world is
/// destroyed) before the gate drew the cover once; since it does (a blank frame in the window's shape), they are barred
/// at 0 below. The stats readout's first user-visible draw (another pass) stays stage 8's line.
void gateDrawsWhatTheEditorDraws(const char *run, const QJsonObject &after)
{
    const QJsonObject at = after.value("atGate").toObject();
    const auto since = [&](const char *k) {
        return qlonglong(after.value(k).toDouble()) - qlonglong(at.value(k).toDouble());
    };
    std::printf("   %s, the editor's frames since the gate (pending %d): graphics built in a frame %lld (compiled %lld), "
                "low-level pipelines %lld; compute parsed %lld, compute PSOs %lld\n", run, after.value("pending").toInt(),
                since("graphicsBuiltInFrame"), since("graphicsCompiledInFrame"), since("lowLevelBuiltInFrame"),
                since("computeParsedInFrame"), since("computePsoInFrame"));
    CHECK(!at.isEmpty(), "the gate's totals are recorded (app.asyncShaders().atGate)");
    // (the graphics / low-level law itself is its OWN ROW's: gateGapLaw, --gap - see there)
    // THE GATE DRAWS INTO THE WINDOW's SHAPE (R4 (A)): the passes that write the editor's FINAL target - the display
    // encode and SMAA's blend - key their pipeline on its format and samples. The gate's final-target frames are drawn
    // into an offscreen target of the window's shape (Engine::windowTargetShape), so the editor's frames build none of
    // them (red before: the gate drew into RGBA8 while the window is the surface's own format - 1 + 1 built after the
    // gate, spikes/shader-system/ss7/r4/remeasure-red.log; the control, the gate's frame in the old format, reads them
    // again). Counted
    // from the engine's own line for each low-level pipeline built in a frame, after the gate's summary line.
    {
        const QString gateEnd = QStringLiteral("startup shader build: ");
        const QString built = QStringLiteral("' built its pipeline in the frame");
        int lastGateLine = -1;
        const QStringList lines = gLastOutput.split('\n');
        for (int i = 0; i < lines.size(); ++i)
            if (lines[i].contains(gateEnd) && lines[i].contains(QStringLiteral(" from cache) in "))) lastGateLine = i;
        int encode = 0, blend = 0;
        for (int i = lastGateLine + 1; lastGateLine >= 0 && i < lines.size(); ++i) {
            if (!lines[i].contains(built)) continue;
            if (lines[i].contains(QStringLiteral("material 'Jahshaka/DisplayEncode'"))) ++encode;
            if (lines[i].contains(QStringLiteral("material 'SMAA/NeighborhoodBlending"))) ++blend;   // + "/P<preset>"
        }
        std::printf("   %s, the final target's pipelines built in the editor's frames: DisplayEncode %d, "
                    "SMAA/NeighborhoodBlending %d\n", run, encode, blend);
        CHECK(lastGateLine >= 0, "the gate's summary line is in the run's output");
        // THE EDITOR's WINDOW IS BORN AT ITS WORLD's SHAPE (SHADER-SYSTEM-1 7a): created once, at the count the gate
        // asked the window system for (both SceneMirror::windowPass), never recreated for it (red before: born at 1
        // sample, its covered frames drew at 1 - DisplayEncode and ShadowTransmitRelease built for a shape it never
        // kept - then recreated at 2 with its swapchain; spikes/shader-system/ss7/r4/green-cold.log). The control: the
        // world's count (2) is not the config's default (1), so a window born at the default reads red here.
        int created = 0, recreated = 0, bornSamples = -1, askedSamples = -1;
        const QRegularExpression made(QStringLiteral("Jahshaka view 'editor-viewport-[^']*': its window target is "
                                                     "[A-Z0-9_]+, (\\d+) sample\\(s\\)( \\(recreated\\))?"));
        const QRegularExpression asked(QStringLiteral("a window's target shape \\(a temporary surface\\): [A-Z0-9_]+, "
                                                      "(\\d+) sample"));
        for (const QString &line : lines) {
            if (line.contains(QStringLiteral("[shutdown]"))) break;
            const QRegularExpressionMatch a = asked.match(line);
            if (a.hasMatch() && askedSamples < 0) askedSamples = a.captured(1).toInt();
            const QRegularExpressionMatch m = made.match(line);
            if (!m.hasMatch()) continue;
            if (m.captured(2).isEmpty()) { ++created; bornSamples = m.captured(1).toInt(); }
            else ++recreated;
        }
        // NO FRAME OF A WORLD THE MIRROR HAS NOT SYNCED (the lead's ruling): the window's first, covered frames are
        // presented BEFORE its scene is bound - the blank chain, the clear and the cover - never a scene pass of an
        // engine scene with nothing of the document in it (red before: 2, the two covered frames of showEvent). And the
        // cover's HUD pair is the gate's (it draws one blank frame with the cover in the window's shape): built 0 times
        // after the gate, the scene-less frames of the shutdown included.
        int unsyncedFrames = 0, hudBuilt = 0;
        for (int i = lastGateLine + 1; lastGateLine >= 0 && i < lines.size(); ++i) {
            if (lines[i].contains(QStringLiteral("a covered frame drew its scene before the mirror's first sync")))
                ++unsyncedFrames;
            if (lines[i].contains(QStringLiteral("built in the frame")) &&
                (lines[i].contains(QStringLiteral("datablock 'Jahshaka/OverlayFill'")) ||
                 lines[i].contains(QStringLiteral("datablock 'Fonts/DebugFont'"))))
                ++hudBuilt;
        }
        std::printf("   %s, the editor's window: created %d, recreated %d, born at %d sample(s), the gate asked %d; "
                    "frames of an unsynced scene %d; the cover's HUD built after the gate %d\n",
                    run, created, recreated, bornSamples, askedSamples, unsyncedFrames, hudBuilt);
        CHECK(unsyncedFrames == 0, "no frame drew the editor's scene before the mirror's first sync");
        CHECK(hudBuilt == 0, "the cover's HUD pair was the gate's: built 0 times after it");
        CHECK(created == 1 && recreated == 0 && bornSamples == askedSamples && askedSamples > 1,
              "the editor's window was created once, at its world's count (the gate's), and never recreated");
        CHECK(encode == 0 && blend == 0,
              "the editor's frames built no final-target pipeline (the gate drew into the window's format and samples)");
        // THE GATE DRAWS THE WINDOW's ROUTE (SHADER-SYSTEM-1 stage 7a, the lead's ruling): the warm view is a PRESENTED
        // STAND-IN, so it gathers as the window does - each world's warm view and the editor's window SAY the routes the
        // engine published for them, and they are equal, the gather on (red before: the gate's Live view drew another
        // route - gather 0 - while the window gathered: its gather permutations built in its first frames,
        // spikes/shader-system/ss7/r4/).
        const QRegularExpression gateRoute(QStringLiteral("the (\\w+) world's warm view drew the routes (gather=\\d "
                                                          "reflect=\\d)"));
        const QRegularExpression windowRoute(QStringLiteral("editor viewport: its window's routes (gather=\\d "
                                                            "reflect=\\d)"));
        QStringList gateRoutes;
        QString editorRoute;
        for (const QString &line : lines) {
            const QRegularExpressionMatch g = gateRoute.match(line);
            if (g.hasMatch()) gateRoutes << g.captured(1) + QStringLiteral(" ") + g.captured(2);
            const QRegularExpressionMatch w = windowRoute.match(line);
            if (w.hasMatch() && editorRoute.isEmpty()) editorRoute = w.captured(1);
        }
        bool equal = !gateRoutes.isEmpty() && !editorRoute.isEmpty();
        for (const QString &g : gateRoutes) equal = equal && g.section(QLatin1Char(' '), 1) == editorRoute;
        std::printf("   %s, the routes: the gate's %s; the editor's window %s\n", run,
                    qPrintable(gateRoutes.join(QStringLiteral(", "))), qPrintable(editorRoute));
        CHECK(equal && editorRoute.startsWith(QStringLiteral("gather=1")),
              "the gate's warm view drew the editor window's routes, the gather on (both read back from the engine)");
    }
}

/// THE PART's MARKERS (ORPHAN-REDS-1 item 6, 2026-11-03): `part-<mode>.started` at a part's start, `.green` at its green
/// end - a part the cap KILLED leaves `.started` alone, and the cleanup keeps that home's logs (see --clean).
QString gPartMarker;
int finish(int rc)
{
    if (rc == 0 && !gPartMarker.isEmpty()) {
        QFile g(gPartMarker + QStringLiteral(".green"));
        if (g.open(QIODevice::WriteOnly | QIODevice::Truncate)) g.write("green\n");
    }
    return rc;
}

/// Runs the app with `--script`, returns the app.shaderCache() object the
/// script printed. THE APP's LINES ARE FORWARDED AS THEY ARRIVE (ORPHAN-REDS-1 item 6): each line on this row's own
/// stdout (line-buffered, prefixed "    | "), so a launch the 60-s cap kills leaves every number it measured in the
/// row's log - the cold run's 60-s TIMEOUTs on two master checks recorded an EMPTY output (this launcher printed only
/// after the app exited, into a fully buffered pipe).
QJsonObject runApp(const QString &home, const QString &script, const QStringList &extraArgs,
                   int *exitCodeOut, const QByteArray &killOn = QByteArray(), bool *killedOut = nullptr)
{
    QProcess app;
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert("HOME", home);
    // The data-root override (hygiene batch, 2026-09-09) moves the settings file
    // beside the DB/store/cache. Without it a QT_DEBUG build writes
    // build-linux/bin/jahsettings.ini — the OWNER's file — from this suite (the
    // final gate of 2026-09-09 caught it as the last remaining writer).
    env.insert("JAHSHAKA_DATA_ROOT", home + "/.local/share/Jahshaka");
    // The NVIDIA driver keeps a shader cache of its own and it is worth ~9% of
    // a launch (SHADER_CACHE_SPEC §2.6). It cannot change this test's PASS/FAIL
    // — we assert compile COUNTS, not wall time — but pinning it keeps the
    // suite from writing into the user's real cache directory.
    env.insert("XDG_CACHE_HOME", home + "/cache");
    // THE DATA ROOT'S CACHE IS THIS ROW'S SUBJECT, never the build's seed (COLD-BOOT-1 S1): a build whose bin/ carries
    // a shadercache-seed would serve run 1's and run 3's "cold" launches from it (compiled 0, microcodeLoaded true).
    // The seed's own rows are shadercache.seed and shadercache.seed_boot.
    env.insert("JAHSHAKA_SHADER_SEED", "none");
    app.setProcessEnvironment(env);
    app.setWorkingDirectory(home + "/run");
    app.setProcessChannelMode(QProcess::MergedChannels);
    QElapsedTimer launch;   // printed per launch (the row's price is its launches: TESTING-SPEED-B3)
    launch.start();
    app.start(QStringLiteral(JAHSHAKA_BINARY), QStringList() << extraArgs << "--script" << script);
    if (!app.waitForStarted(20000)) { std::printf("FAIL: app did not start\n"); ++failures; return {}; }
    QByteArray all;
    // THE HARNESS's KILL (shadercache.app.killed): SIGKILL the moment the app prints `killOn` - no quit, no save, no
    // exit handler; what is on disk then is what the app had written by that line.
    bool killed = false;
    const auto forward = [&all, &app, &killOn, &killed](bool rest) {
        while (app.canReadLine() || (rest && app.bytesAvailable() > 0)) {
            const QByteArray line = app.canReadLine() ? app.readLine() : app.readAll();
            all += line;
            if (!killed && !killOn.isEmpty() && line.contains(killOn)) {
                app.kill();
                killed = true;
                std::printf("    | ---- the harness KILLED the app on this line ----\n");
            }
            if (line.contains("Freetype returned null")) continue;   // (the overlay font's 160 lines of noise)
            std::printf("    | %s%s", line.constData(), line.endsWith('\n') ? "" : "\n");
        }
    };
    bool exited = false;
    // THE HANG GUARD, never a budget: inside a row the 60-s cap ends a launch long before it; it bounds only the uncapped
    // runs - the warm-up's cold-on prime of the rows' own driver cache (item 4), where a cold driver compiles the ray
    // pipelines for 4-6 minutes (measured 2026-11-03: a 240-s guard killed the prime at 241 s, the cache left partial)
    while (launch.elapsed() < 900000) {
        exited = app.waitForFinished(100) || app.state() == QProcess::NotRunning;   // (false once already finished)
        forward(exited);
        if (exited) break;
    }
    if (!exited) {
        std::printf("FAIL: app did not exit\n"); ++failures; app.kill(); app.waitForFinished(5000);
        return {};
    }
    forward(true);
    if (killedOut) *killedOut = killed;
    if (exitCodeOut) *exitCodeOut = app.exitCode();
    std::printf("   launch %s: %.1f s\n", qPrintable(QFileInfo(script).fileName()), launch.elapsed() / 1000.0);
    const QString out = QString::fromUtf8(all);
    gLastOutput = out;
    const QJsonObject last = markerObject(out, QStringLiteral("SHADERCACHE "));
    if (last.isEmpty()) std::printf("   (no SHADERCACHE line in the app's output: it is forwarded above)\n");
    return last;
}

int warmLaws(const QString &home, const QString &scripts, const QJsonObject &cold);

/// THE GATE's GAP, ITS OWN ROW (SHADER-SYSTEM-1 7.0, the lead's ruling 2026-11-23: one row per proof). The law: the
/// editor's frames since the gate built NO graphics permutation and NO low-level pipeline the gate did not - read from a
/// run's kept numbers (`asyncAfterFrames`: app.asyncShaders() once the script's frames left nothing pending, with its
/// `atGate`). shadercache.app.cold_gate_gap reads run 1's (cold-run.json), shadercache.app.warm_gate_gap run 2's
/// (warm-run.json). WHY ITS OWN ROW: the default floor's permutations (the scene's own material: the open's set,
/// stages 7.1/7.3) keep it red until then, and as a law of the launch rows a red here made ctest skip every row of the
/// fixture chain behind them (.warm, .cleared: a FAILED setup) - two rows silenced by a law not theirs. THE CONTROL: a run
/// file that is missing, or lacks the field or the gate's totals, FAILS - the row never passes on nothing.
int gateGapLaw(const QString &home, const QString &which)
{
    const QString file = home + (which == QStringLiteral("cold") ? QStringLiteral("/cold-run.json")
                                                                 : QStringLiteral("/warm-run.json"));
    const QString run = which == QStringLiteral("cold") ? QStringLiteral("run 1 (cold)") : QStringLiteral("run 2 (warm)");
    std::printf("== shadercache.app.%s_gate_gap: the editor's frames since the gate built nothing the gate did not (%s, "
                "%s)\n", qPrintable(which), qPrintable(run), qPrintable(file));
    QFile f(file);
    const QJsonObject runObj = f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll()).object() : QJsonObject();
    const QJsonObject after = runObj.value("asyncAfterFrames").toObject();
    const QJsonObject at = after.value("atGate").toObject();
    CHECK(!runObj.isEmpty(), "the run's numbers were kept (its run file exists and reads)");
    CHECK(!after.isEmpty() && !at.isEmpty() && after.contains("graphicsBuiltInFrame") &&
              at.contains("graphicsBuiltInFrame") && after.contains("lowLevelBuiltInFrame") &&
              at.contains("lowLevelBuiltInFrame"),
          "the run kept the editor's frames' counts and the gate's totals (asyncAfterFrames, its atGate)");
    const auto since = [&](const char *k) {
        return qlonglong(after.value(k).toDouble()) - qlonglong(at.value(k).toDouble());
    };
    std::printf("   %s, the editor's frames since the gate (pending %d): graphics built in a frame %lld (compiled %lld), "
                "low-level pipelines %lld\n", qPrintable(run), after.value("pending").toInt(),
                since("graphicsBuiltInFrame"), since("graphicsCompiledInFrame"), since("lowLevelBuiltInFrame"));
    CHECK(!after.isEmpty() && since("graphicsBuiltInFrame") == 0 && since("lowLevelBuiltInFrame") == 0,
          "the editor's frames built no graphics permutation and no low-level pipeline the gate did not (the gate "
          "draws what the editor draws)");
    std::printf(failures ? "RESULT: %d FAILURE(S)\n" : "RESULT: PASS\n", failures);
    return failures ? 1 : 0;
}

/// app.gate_core (SHADER-SYSTEM-1 stage 7.2; `--gate-core`, no launch) - THE GATE IS THE CORE SET, read from run 1's kept
/// numbers (cold-run.json: the app's own gate on a cold app cache, its driver cache primed - shadercache.app.cold's
/// launch, so the proof costs no second cold boot). The laws:
///   (1) atGate.phases are the five core steps in order - window, sky, placeholders, editor helpers, recorder - each
///       ended on "predicate" or "bound" (none skipped: a cold cache runs the pass); no step for a template world, the
///       tile or a tier's GI loop;
///   (2) the splash bar's values (atGate.progress) never fall, and never read 0 while the step's work remained.
///   CONTROL: the steps' compiles sum above 0 (a cold gate compiled) and passRan. A missing run file or field FAILS.
int gateCoreLaw(const QString &home)
{
    const QString file = home + QStringLiteral("/cold-run.json");
    std::printf("== app.gate_core: the startup gate is the core set (run 1, cold: %s)\n", qPrintable(file));
    QFile f(file);
    const QJsonObject runObj = f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll()).object() : QJsonObject();
    const QJsonObject at = runObj.value("async").toObject().value("atGate").toObject();
    const QJsonArray phases = at.value("phases").toArray(), progress = at.value("progress").toArray();
    CHECK(!at.isEmpty() && !phases.isEmpty() && !progress.isEmpty(),
          "run 1 kept the gate's record (async.atGate: its phases and its bar's values)");
    static const char *const kCore[] = { "window", "sky", "placeholders", "editor helpers", "recorder" };
    QStringList names;
    bool endedLawful = true;
    long long compiledSum = 0;
    for (const QJsonValue &v : phases) {
        const QJsonObject p = v.toObject();
        const QString ended = p.value("ended").toString();
        names << p.value("name").toString();
        endedLawful = endedLawful && (ended == QStringLiteral("predicate") || ended == QStringLiteral("bound"));
        compiledSum += p.value("compiled").toInteger();
        std::printf("   step %s: ended on its %s, %d frames, %lld compiled, %lld ms\n", qPrintable(names.last()),
                    qPrintable(ended), p.value("frames").toInt(), p.value("compiled").toInteger(),
                    p.value("ms").toInteger());
    }
    QStringList core;
    for (const char *n : kCore) core << QString::fromLatin1(n);
    const QByteArray order = "(1) the steps are the five core steps in order (" + names.join(QStringLiteral(", ")).toUtf8() + ")";
    CHECK(names == core, order.constData());
    CHECK(endedLawful, "(1) each ended on its predicate or its bound (none skipped on a cold cache)");
    int lastValue = 0, falls = 0, zeroWhileWork = 0;
    for (const QJsonValue &v : progress) {
        const QJsonObject s = v.toObject();
        const int value = s.value("value").toInt();
        if (value < lastValue) ++falls;
        if (value == 0 && s.value("remaining").toInt() > 0) ++zeroWhileWork;
        lastValue = value;
    }
    std::printf("   the bar: %lld value(s) shown, the last %d of 1000; %d fall(s), %d zero(s) while work remained\n",
                static_cast<long long>(progress.size()), lastValue, falls, zeroWhileWork);
    CHECK(falls == 0, "(2) the bar's values never fall");
    CHECK(zeroWhileWork == 0, "(2) the bar never reads 0 while the step's work remained");
    const QByteArray control = "CONTROL: the pass ran and the steps compiled " + QByteArray::number(compiledSum) +
                               " shader(s) (a cold gate compiled)";
    CHECK(at.value("passRan").toBool() && compiledSum > 0, control.constData());
    std::printf(failures ? "RESULT: %d FAILURE(S)\n" : "RESULT: PASS\n", failures);
    return failures ? 1 : 0;
}

/// app.window_at_once (SHADER-REDS-2, OPEN_REDS 0.9 "no row guards the splash's 1-s wait"; `--window-at-once`, no launch)
/// - THE EDITOR SHOWS AT ONCE AFTER THE STARTUP GATE, read from run 1's kept numbers (cold-run.json: the app's own gate,
/// shadercache.app.cold's launch). The law, by the gate's published state and never a wall clock: the main window was
/// SHOWN at the UI thread's first turn after the gate returned (atGate.windowAtFirstTurn == 1) - every path shows it
/// before the loop turns, and a wait for anything in between turns the loop first (QSplashScreen::finish waited out its
/// 1-s bound there for a window shown later, on every launch: REDS-C2 f763f003e, 1112 -> ~110 ms). CONTROL: the probe
/// ran (the field is present and not -1: the loop turned before the script's first act) - a missing run file or field
/// FAILS.
int windowAtOnceLaw(const QString &home)
{
    const QString file = home + QStringLiteral("/cold-run.json");
    std::printf("== app.window_at_once: the window shows at the UI thread's first turn after the gate (run 1: %s)\n",
                qPrintable(file));
    QFile f(file);
    const QJsonObject runObj = f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll()).object() : QJsonObject();
    const QJsonObject at = runObj.value("async").toObject().value("atGate").toObject();
    const int turn = at.contains("windowAtFirstTurn") ? at.value("windowAtFirstTurn").toInt() : -2;
    std::printf("   atGate.windowAtFirstTurn = %d (1 shown, 0 not yet, -1 the loop never turned, -2 absent)\n", turn);
    CHECK(turn == 0 || turn == 1, "CONTROL: run 1 kept the probe's reading (the loop turned after the gate)");
    CHECK(turn == 1, "the window was shown at the UI thread's first turn after the gate (nothing waited between)");
    std::printf(failures ? "RESULT: %d FAILURE(S)\n" : "RESULT: PASS\n", failures);
    return failures ? 1 : 0;
}

}  // namespace

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    std::setvbuf(stdout, nullptr, _IOLBF, 0);   // every line reaches the row's log as it is printed (item 6)
    const bool churnRow = argc > 1 && QString::fromLocal8Bit(argv[1]) == QStringLiteral("--churn");
    const QString mode = argc > 1 ? QString::fromLocal8Bit(argv[1]) : QString();
    const bool clearedRow = mode == QStringLiteral("--cleared");
    const bool coldRow = mode == QStringLiteral("--cold"), warmRow = mode == QStringLiteral("--warm");
    const bool warmSavedRow = mode == QStringLiteral("--warm-saved");
    const bool killedRow = mode == QStringLiteral("--killed");
    const bool gapRow = mode == QStringLiteral("--gap") && argc > 2 &&
                        (QString::fromLocal8Bit(argv[2]) == QStringLiteral("cold") ||
                         QString::fromLocal8Bit(argv[2]) == QStringLiteral("warm"));
    const bool gateCoreRow = mode == QStringLiteral("--gate-core");
    const bool windowAtOnceRow = mode == QStringLiteral("--window-at-once");
    if (!churnRow && !clearedRow && !coldRow && !warmRow && !warmSavedRow && !killedRow && !gapRow && !gateCoreRow &&
        !windowAtOnceRow && mode != QStringLiteral("--clean")) {
        std::printf("usage: test_shader_cache_app --cold | --warm | --warm-saved | --cleared | --gap cold|warm | --gate-core | "
                    "--window-at-once | --clean | --killed | --churn (one row a launch, URGENT #136; --gap, --gate-core and "
                    "--window-at-once launch nothing)\n");
        return 64;
    }

    const QString home = QDir::current().absoluteFilePath(
        churnRow    ? QStringLiteral("e2e-home-shadercache-churn")
        : killedRow ? QStringLiteral("e2e-home-shadercache-killed")
                    : QStringLiteral("e2e-home-shadercache"));
    // THE GAP ROWS READ, THEY LAUNCH NOTHING (no part marker, no home made: a missing home is their FAIL)
    if (gapRow) return gateGapLaw(home, QString::fromLocal8Bit(argv[2]));
    if (gateCoreRow) return gateCoreLaw(home);
    if (windowAtOnceRow) return windowAtOnceLaw(home);
    if (mode == QStringLiteral("--clean")) {
        // THE FIXTURE's CLEANUP (shadercache.app.clean): the home the cold, warm and cleared rows shared, removed after every
        // part that ran - no launch, no card. A PART THAT DID NOT END GREEN (red, or killed at the cap: its `.started`
        // without its `.green`) KEEPS ITS EVIDENCE (ORPHAN-REDS-1 item 6, fresh_home.sh's rule): the home's app logs and
        // run 1's numbers are copied to <build>/tests/.evidence/e2e-home-shadercache/ (replacing the previous red's) first.
        QStringList red;
        for (const QString &st : QDir(home).entryList({ QStringLiteral("part-*.started") }, QDir::Files))
            if (!QFileInfo::exists(home + "/" + st.chopped(8) + ".green")) red << st.chopped(8).mid(5);
        if (!red.isEmpty()) {
            const QString ev = QDir(home).absoluteFilePath(QStringLiteral("../../.evidence/e2e-home-shadercache"));
            QDir(ev).removeRecursively();
            QDir().mkpath(ev + "/logs");
            int kept = 0;
            for (const QFileInfo &f : QDir(home + "/run/logs").entryInfoList(QDir::Files))
                kept += QFile::copy(f.absoluteFilePath(), ev + "/logs/" + f.fileName()) ? 1 : 0;
            QFile::copy(home + "/cold-run.json", ev + "/cold-run.json");
            QFile::copy(home + "/warm-run.json", ev + "/warm-run.json");
            std::printf("ok: the part(s) that did not end green (%s): %d app log(s) kept in %s\n",
                        qPrintable(red.join(", ")), kept, qPrintable(QDir::cleanPath(ev)));
        }
        const bool gone = QDir(home).removeRecursively();
        std::printf("%s: the home %s removed\nRESULT: %s\n", gone ? "ok" : "FAIL", qPrintable(home), gone ? "PASS" : "FAIL");
        return gone ? 0 : 1;
    }
    QDir().mkpath(home + "/run");
    QDir().mkpath(home + "/cache");
    // A fresh start every time the suite runs, or "cold" would be a lie — THE WHOLE DATA ROOT, not the shader cache
    // alone: a library database left by an older build has an older schema, the app's reset of it keeps the storages
    // and wants their sidecar directory, and an older AssetStore has none, so the app REFUSES the library (exit 4) and
    // run 1 never starts (main's build-linux, 2026-10-20, a home from an earlier schema; FORWARD-BUILDING: app data is
    // wiped at a format bump, and a row owns its own state).
    // (shadercache.app.warm and .cleared keep it: their subject is the cache the row before left)
    if (churnRow || coldRow || killedRow) {
        QDir(home + "/.local/share/Jahshaka").removeRecursively();
        QFile::remove(home + "/cold-run.json");
        QFile::remove(home + "/warm-run.json");
    }

    // THE PART's START (item 6): its `.green` gone, its `.started` written - a kill at the cap leaves exactly this
    gPartMarker = home + "/part-" + mode.mid(2);
    QFile::remove(gPartMarker + QStringLiteral(".green"));
    { QFile st(gPartMarker + QStringLiteral(".started")); if (st.open(QIODevice::WriteOnly | QIODevice::Truncate)) st.write("started\n"); }
    const QString scripts = QStringLiteral(JAHSHAKA_TEST_SOURCE_DIR) +
                            QStringLiteral("/tests/shadercache/scripts/");
    int rc = -1;

    if (churnRow) {
        // THE SEED: the cold launch, its own assertions left to shadercache.app — what the churn
        // needs is a cache on disk for its launch to load and its saves to rewrite.
        runApp(home, scripts + "e2e_shader_cache_cold.js", {}, &rc);
        CHECK(rc == 0, "the seeding cold launch exited cleanly");
        // ---- THE SAVE UNDER CHURN (SMOKE-ENGINE-1 item 3) ------------------------
        // The periodic save crashed the owner's editor and two rig instances on
        // 2026-09-14, inside HlmsDiskCache::copyFrom, which subscripts Ogre's
        // renderable and pass caches with indices unpacked from a shader hash and
        // checks neither (fork d6348decd (was 0035) checks them now). Both indices grow with
        // CHURN — new material/mesh permutations, new pass property sets, and every
        // World post row is a compositor rebuild that produces some.
        //
        // THE CAUSE IS KNOWN SINCE 2026-09-14 (lane shadercache-2) and this run is
        // the regression test for it. It was never a renderable-cache reset: the
        // PASS index has eight bits, `HlmsPbs::preparePassHash` puts the cube
        // render target's NAME in the pass properties (`target_envprobe_map`), and
        // this engine gave every sky capture a fresh name — one permanent pass-cache
        // entry per capture, 1847 of them in the owner's session, and past 256 the
        // pass index spills into the renderable field so copyFrom subscripts
        // mRenderableCache out of range.
        //
        // The script drives that churn — the post rows, the player, and 300 sky
        // changes — and saves after every step. This run asserts:
        //   * the process SURVIVES it (before 0035 an out-of-range index was a
        //     SIGSEGV, not a skipped entry),
        //   * the guard never had to fire, and
        //   * the pass cache stayed SMALL. That last one is the regression: with the
        //     capture cube named uniquely again, 300 sky changes mint 300 permanent
        //     pass-cache entries (measured, A/B).
        //
        // IT IS A NUMBER NOW, NOT THE ABSENCE OF A WARNING (lane HLMSBITS-1).
        // fork d6348decd (was 0046) rebalanced the shader hash to [3][16][13], so the pass
        // field holds 8,192 entries and 300 stray ones would no longer trip any
        // log line — the assertion that caught this regression would have gone
        // quiet while still printing "ok". app.shaderCache() reports the live cache
        // sizes, so the bound is stated directly.
        //
        // AND IT IS A DELTA, NOT A FENCE (lane SMALL-ITEMS D, ledger §417). The
        // absolute count after the churn is two things added together: the sky
        // captures' contribution, which is the regression, and a BASELINE this
        // suite does not control — the World-row churn's compositor rebuilds, the
        // player round trips, and the pass sets the seeding launch left in the disk cache for
        // this run to replay (measured at 115 for a whole session). `< 256`
        // conflated them: the day somebody legitimately adds a pass property the
        // baseline rises and this suite reds with no regression in it, while the
        // regression it guards — one permanent entry per sky capture — is a STEP
        // across the sky loop. So the script samples the cache either side of that
        // loop and the assertion is the difference.
        //
        // THE TOLERANCE IS 8, MEASURED. MEASURED ON THIS TREE, twice, 300 colour-sky
        // captures: 36 -> 36, delta ZERO — which is the point of the recycled
        // capture name, a sky change re-entering pass property sets that already
        // exist. The tolerance is not zero because a sky change is not GUARANTEED
        // free of new sets: the first capture of a run mints the sets for a
        // configuration nothing has drawn yet, and a future sky type or a new pass
        // property could add a handful more. Eight is that handful; the regression's
        // own signature is +300, nearly two orders of magnitude above it.
        //
        // The BASELINE this delta is taken from — 36 here, 115 in a whole editor
        // session — is exactly what the old absolute fence conflated with the
        // regression, and it moves for reasons that have nothing to do with sky
        // captures.
        const QJsonObject churn = runApp(home, scripts + "e2e_shader_cache_churn.js", {}, &rc);
        CHECK(rc == 0, "the churn launch survived the churn and exited cleanly");
        CHECK(!churn.isEmpty(), "the churn launch reported its cache state after the churn");
        CHECK(!gLastOutput.contains(QStringLiteral("skipping shader cache entry")),
              "no shader-cache entry had an out-of-range index or a missing PSO during the churn");
        const QJsonObject preSky = markerObject(gLastOutput, QStringLiteral("SHADERCACHE-PRESKY "));
        const QJsonObject postSky = markerObject(gLastOutput, QStringLiteral("SHADERCACHE-POSTSKY "));
        CHECK(!preSky.isEmpty() && !postSky.isEmpty(),
              "the churn launch reported its cache state either side of the sky loop");
        const int passBefore = preSky.value(QStringLiteral("passCacheEntries")).toInt(-1);
        const int passAfter = postSky.value(QStringLiteral("passCacheEntries")).toInt(-1);
        const int compiledBefore = preSky.value(QStringLiteral("compiledThisRun")).toInt(-1);
        const int compiledAfter = postSky.value(QStringLiteral("compiledThisRun")).toInt(-1);
        const int passEntries = churn.value(QStringLiteral("passCacheEntries")).toInt(-1);
        const int passCapacity = churn.value(QStringLiteral("passCacheCapacity")).toInt(-1);
        std::printf("      pass cache across 300 sky captures: %d -> %d (delta %d); "
                    "compiled %d -> %d (delta %d)\n",
                    passBefore, passAfter, passAfter - passBefore,
                    compiledBefore, compiledAfter, compiledAfter - compiledBefore);
        std::printf("      pass cache after the whole churn: %d of %d\n", passEntries, passCapacity);
        CHECK(passBefore > 0 && passAfter >= passBefore,
              "the pass cache was measured either side of the sky loop and never shrank");
        // THE REGRESSION ASSERTION. Before the fix this delta was 300.
        CHECK(passAfter - passBefore < 8,
              "300 sky captures added fewer than 8 pass-cache entries "
              "(the recycled capture name — before the fix: 300)");
        // The absolute stays PRINTED, and asserted only against the field that
        // actually overflowed. It is a sanity bound on the whole session, not the
        // regression fence it used to be.
        CHECK(passEntries > 0 && passEntries < passCapacity,
              "the whole session's pass cache fits the shader hash's pass field");
        CHECK(passCapacity >= 8192,
              "the shader hash's pass field addresses at least 8192 entries (fork d6348decd (was 0046))");
        CHECK(!gLastOutput.contains(QStringLiteral("distinct pass property combinations")),
              "no Hlms reported its pass cache filling up");
        CHECK(!gLastOutput.contains(QStringLiteral("save already in progress")),
              "no re-entrant save was attempted");
        std::printf(failures ? "RESULT: %d FAILURE(S)\n" : "RESULT: PASS\n", failures);
        return finish(failures ? 1 : 0);
    }

    if (killedRow) {
        // ---- shadercache.app.killed: A FIRST LAUNCH KILLED RIGHT AFTER ITS GATE KEEPS WHAT THE GATE COMPILED -----
        // (SHADER-SYSTEM-1 stage 7a, call 9.) A wiped data root; the harness SIGKILLs the app the moment it prints the
        // gate's last line (no quit, no clean-quit save, no exit handler) and reads the cache directory. Red before the
        // gate's own save: the host's watchdog saves a burst only after three quiet seconds and starts after the gate, so
        // the cold-wipe's first launch, killed 2.4 s after its gate, kept only cache.lock and warm-pass.key (318 compiles
        // lost: spikes/cold-wipe/launch1-appcache-after.txt). Its home is its own: its data root wiped at its start and after a green end.
        bool killed = false;
        runApp(home, scripts + "e2e_shader_cache_killed.js", {}, &rc, QByteArrayLiteral(" from cache) in "), &killed);
        CHECK(killed, "the harness killed the app on the startup gate's last line");
        const QString dir = home + QStringLiteral("/.local/share/Jahshaka/shadercache");
        const QStringList files = QDir(dir).entryList(QDir::Files, QDir::Name);
        std::printf("   on disk after the kill: %s\n", qPrintable(files.join(QStringLiteral(" "))));
        const bool manifest = QFileInfo(dir + QStringLiteral("/cache-manifest.txt")).size() > 0;
        const bool microcode = QFileInfo(dir + QStringLiteral("/microcode.cache")).size() > 0;
        int recipes = 0;
        for (const QString &f : files) recipes += f.startsWith(QStringLiteral("hlms.")) && f.endsWith(QStringLiteral(".bin")) ? 1 : 0;
        CHECK(manifest && microcode && recipes > 0,
              "a launch killed right after its gate kept the gate's layers: the manifest, the microcode, the recipes");
        // THE PRINT IS THE KEY THE GATE WROTE (SHADER-SYSTEM-1 stage 6a): `Jahshaka --print-shader-identity`, run with no
        // display, prints as `identity` exactly the warm-pass.key this launch's gate wrote (startupPassKey, one function).
        {
            QFile rec(dir + QStringLiteral("/warm-pass.key"));
            const QString written = rec.open(QIODevice::ReadOnly) ? QString::fromUtf8(rec.readAll()).trimmed() : QString();
            QProcess print;
            QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
            env.remove(QStringLiteral("DISPLAY"));
            print.setProcessEnvironment(env);
            print.start(QStringLiteral(JAHSHAKA_BINARY), { QStringLiteral("--print-shader-identity") });
            const bool ran = print.waitForFinished(20000) && print.exitCode() == 0;
            QString printed;
            for (const QString &l : QString::fromUtf8(print.readAllStandardOutput()).split(QLatin1Char('\n')))
                if (l.startsWith(QStringLiteral("identity "))) printed = l.mid(9);
            std::printf("   warm-pass.key %s\n   printed       %s\n", qPrintable(written), qPrintable(printed));
            CHECK(ran && !written.isEmpty() && written == printed,
                  "the gate's warm-pass.key is the no-device print's identity, byte for byte");
        }
        if (!failures) QDir(home + QStringLiteral("/.local/share/Jahshaka")).removeRecursively();   // a red keeps it
        std::printf(failures ? "RESULT: %d FAILURE(S)\n" : "RESULT: PASS\n", failures);
        return finish(failures ? 1 : 0);
    }

    if (clearedRow) {
        // ---- run 3: --clear-shader-cache (shadercache.app.cleared) ------------
        // ITS START IS A WARM CACHE: the one run 2 (shadercache.app.warm) loaded and saved (the fixture chain).
        // Without one the row would assert "cold again" on a home that was never warm - refused, not read.
        const QString manifest = home + QStringLiteral("/.local/share/Jahshaka/shadercache/cache-manifest.txt");
        if (!QFileInfo::exists(manifest)) {
            std::printf("FAIL: no warm shader cache in %s - run shadercache.app.warm first (the row's fixture chain "
                        "does)\n", qPrintable(home));
            return 1;
        }
        CHECK(true, "the home holds the warm cache shadercache.app.warm left (its manifest)");
        const QJsonObject cleared = runApp(home, scripts + "e2e_shader_cache_warm.js",
                                           {QStringLiteral("--clear-shader-cache")}, &rc);
        CHECK(rc == 0, "run 3 exited cleanly with --clear-shader-cache");
        CHECK(cleared.value("compiledThisRun").toInt() > 0,
              "--clear-shader-cache made the next launch cold again");
        // NOT "loadedThisRun == 0": that counter also ticks for an IN-PROCESS
        // microcode hit (two shaders generated from identical source — the SMAA
        // materials do it three times every launch), so a genuinely cold run still
        // reports a few. What a cold run cannot do is LOAD A LAYER.
        CHECK(!cleared.value("microcodeLoaded").toBool() &&
              !cleared.value("pipelineCacheLoaded").toBool(),
              "--clear-shader-cache left no layer to load");
        std::printf(failures ? "RESULT: %d FAILURE(S)\n" : "RESULT: PASS\n", failures);
        return finish(failures ? 1 : 0);
    }

    const QString coldFile = home + QStringLiteral("/cold-run.json");
    if (warmRow) {
        // ---- run 2: warm (shadercache.app.warm) -----------------------------
        // ITS START IS THE HOME RUN 1 LEFT (the fixture chain): its cache, and run 1's numbers its laws read. Without them the
        // row would call a launch warm that nothing seeded - refused, not read.
        QFile f(coldFile);
        const QString manifest = home + QStringLiteral("/.local/share/Jahshaka/shadercache/cache-manifest.txt");
        if (!QFileInfo::exists(manifest) || !f.open(QIODevice::ReadOnly)) {
            std::printf("FAIL: no cold run in %s (its cache or cold-run.json) - run shadercache.app.cold first (the row's "
                        "fixture chain does)\n", qPrintable(home));
            return 1;
        }
        const QJsonObject cold = QJsonDocument::fromJson(f.readAll()).object();
        CHECK(cold.value("compiledThisRun").toInt() > 0, "the home holds run 1's cache and its numbers (cold-run.json)");
        return warmLaws(home, scripts, cold);
    }

    if (warmSavedRow) {
        // ---- run 2b: a warm launch on a home a WARM launch saved (shadercache.app.warm_saved) --------------------------
        // THE USER's EVERY LAUNCH FROM THE SECOND (SHADER-REDS, OPEN_REDS 0.9): run 1 clears its own cache, so run 2 meets
        // no global-pass record and runs the pass for its key; its pass writes the record (warm-pass.key) this launch
        // reads EQUAL. A pipeline object is the process's own (no disk layer holds one): the gate's core world is what
        // makes the window-shaped post chain's and the editor's routes' pipelines before the window, so it runs on
        // EVERY launch. Red before (the gate skipped its pass on a held key, shaderbuildgate.cpp): SMAA's blend and the
        // post chain built in the editor's first frames, no route drawn by the gate (spikes/shader-reds/warm10/warm02.txt).
        const QString record = home + QStringLiteral("/.local/share/Jahshaka/shadercache/warm-pass.key");
        if (!QFileInfo::exists(record)) {
            std::printf("FAIL: no global-pass record in %s - run shadercache.app.warm first (the row's fixture chain "
                        "does)\n", qPrintable(home));
            return 1;
        }
        CHECK(true, "the home holds the record run 2's pass wrote (warm-pass.key)");
        const QJsonObject saved = runApp(home, scripts + "e2e_shader_cache_warm.js", {}, &rc);
        CHECK(rc == 0, "run 2b exited cleanly");
        std::printf("   run 2b: compiled %d, loaded %d\n", saved.value("compiledThisRun").toInt(),
                    saved.value("loadedThisRun").toInt());
        CHECK(saved.value("compiledThisRun").toInt() == 0, "run 2b compiled NOTHING AT ALL");
        const QJsonObject after = saved.value("asyncAfterFrames").toObject();
        CHECK(after.value("atGate").toObject().value("passRan").toBool(),
              "the gate's global pass ran on a home whose record held its key (app.asyncShaders().atGate.passRan)");
        gateDrawsWhatTheEditorDraws("run 2b (warm, saved by a warm launch)", after);
        std::printf(failures ? "RESULT: %d FAILURE(S)\n" : "RESULT: PASS\n", failures);
        return finish(failures ? 1 : 0);
    }

    // ---- run 1: cold (shadercache.app.cold) -------------------------------
    const QJsonObject cold = runApp(home, scripts + "e2e_shader_cache_cold.js", {}, &rc);
    // THE NUMBERS RUN 2's LAWS AND THE GAP ROW READ, KEPT FIRST - before any law of this run (their rows read them
    // whatever this run's verdict): this run's app.shaderCache() object, its asyncAfterFrames included
    bool coldKept = false;
    {
        QFile f(coldFile);
        coldKept = f.open(QIODevice::WriteOnly | QIODevice::Truncate)
                   && f.write(QJsonDocument(cold).toJson(QJsonDocument::Compact)) > 0;
    }
    CHECK(rc == 0, "run 1 exited cleanly");
    CHECK(cold.value("enabled").toBool(), "the cache is enabled by default");
    CHECK(cold.value("dir").toString().endsWith(QStringLiteral("/shadercache")),
          "the cache lives in AppDataLocation/shadercache");
    CHECK(cold.value("dir").toString().startsWith(home),
          "the test's cache is inside the scratch HOME, never the user's");
    CHECK(!cold.value("fingerprint").toString().isEmpty(), "a fingerprint is reported");
    // THE OWNER'S REQUIREMENT, asserted: the startup shader build happens
    // before the window, so by the time a script runs, the shaders are built.
    CHECK(cold.value("compiledThisRun").toInt() > 0,
          "run 1 compiled its shaders during startup, before the script ran");
    // THE GATE's WORK IS ON DISK BEFORE THE SCRIPT's FIRST ACT (SHADER-SYSTEM-1 stage 7a, call 9): the object is the
    // script's FIRST verb, read before it saves anything itself. Red before the gate's save: the host's watchdog saves only
    // after three quiet seconds and starts after the gate (written 0, no denominator yet). The save's count is the
    // session's (the next launch's denominator), never more than this run built or served.
    {
        const QJsonObject save = cold.value("save").toObject();
        const int expected = cold.value("expectedShaders").toInt();
        const int total = cold.value("compiledThisRun").toInt() + cold.value("loadedThisRun").toInt();
        std::printf("   run 1 at the script's first act: saves written %d, denominator %d of %d\n",
                    save.value("written").toInt(), expected, total);
        CHECK(save.value("written").toInt() >= 1, "the startup gate's save had landed before the script's first act");
        CHECK(expected > 0 && expected <= total,
              "the gate's save recorded this session's count as the next launch's denominator");
    }
    // The script also asserted save -> files, clear -> no files; it prints its
    // own ok:/FAIL: lines, which the exit code folds in.
    CHECK(cold.value("afterSaveFiles").toInt() > 0, "app.saveShaderCache() wrote files");
    // THE COMPUTE COUNTERS, PRINTED. Their negative control is no longer this launch's (F7 read 0 once SHADER-SYSTEM-1
    // 7a's fixes A-C left a cold launch nothing to parse in a frame): gi.async_arm_cold's law (4) shows the same engine
    // counter fed (> 0) by a synchronous view's Complete frames - the counter run 2 bars at 0 is never a constant.
    {
        const QJsonObject a = cold.value("async").toObject();
        // ...and the waits a destroyed job's running compile cost the frame (F4: the lead rules the content-keyed
        // request on this number and run 2's).
        std::printf("   run 1: compute parsed in a frame %lld, compute PSOs built in a frame %lld; destroy waits %lld "
                    "(%.1f ms)\n",
                    qlonglong(a.value("computeParsedInFrame").toDouble()), qlonglong(a.value("computePsoInFrame").toDouble()),
                    qlonglong(a.value("computeDestroyWaits").toDouble()), a.value("computeDestroyWaitMs").toDouble());
    }
    gateDrawsWhatTheEditorDraws("run 1 (cold)", cold.value("asyncAfterFrames").toObject());
    // EXACTLY ONE FILE SURVIVES A CLEAR, AND IT IS THE LOCK (audit F10).
    //
    // This used to assert 0, because clearShaderCacheOnDisk() called
    // removeRecursively() and took `cache.lock` with everything else. Deleting
    // a locked file releases nothing on Linux: this session keeps its fcntl
    // lock on an unlinked inode, the next process creates a fresh cache.lock,
    // locks THAT, and two processes both believe they are the single writer.
    // So the number is 1, and 1 is the assertion — 0 would mean the regression
    // is back, and 2 would mean something else survived that should not have.
    CHECK(cold.value("afterClearFiles").toInt() == 1,
          "app.clearShaderCache() removed every cache file and kept only the writer lock");
    CHECK(coldKept, "run 1's numbers kept for run 2's row and the gap row (cold-run.json, written before any law)");
    std::printf(failures ? "RESULT: %d FAILURE(S)\n" : "RESULT: PASS\n", failures);
    return finish(failures ? 1 : 0);
}

namespace {

/// Run 2 (shadercache.app.warm): a warm launch on the home run 1 left, its laws against run 1's numbers `cold`.
int warmLaws(const QString &home, const QString &scripts, const QJsonObject &cold)
{
    int rc = -1;
    // ---- run 2: warm ------------------------------------------------------
    // Run 1 cleared its own cache at the end, then quit — and the clean-quit
    // save wrote it back from the session's memory. So run 2 is a genuine warm
    // launch, and it is also a test of that rewrite path.
    QFile::remove(home + QStringLiteral("/warm-run.json"));   // a gap row never reads an earlier chain's run 2
    const QJsonObject warm = runApp(home, scripts + "e2e_shader_cache_warm.js", {}, &rc);
    // THE NUMBERS THE GAP ROW READS (shadercache.app.warm_gate_gap), KEPT FIRST - before any law of this run
    bool warmKept = false;
    {
        QFile f(home + QStringLiteral("/warm-run.json"));
        warmKept = f.open(QIODevice::WriteOnly | QIODevice::Truncate)
                   && f.write(QJsonDocument(warm).toJson(QJsonDocument::Compact)) > 0;
    }
    CHECK(warmKept, "run 2's numbers kept for the gap row (warm-run.json, written before any law)");
    CHECK(rc == 0, "run 2 exited cleanly");
    // The cache did nearly all the work. (This used to allow for a "small,
    // one-off cost": the recorded warm-up SET, replayed on the first warm
    // launch, compiled a handful of permutations of its own. The set is gone —
    // WARMUPSET-2, 2026-09-21 — and so is the allowance's reason; the headroom
    // stays because a driver may still recompile a variant or two.)
    CHECK(warm.value("compiledThisRun").toInt() * 4 < cold.value("compiledThisRun").toInt(),
          "run 2 compiled a small fraction of what the cold run did");
    CHECK(warm.value("loadedThisRun").toInt() > 0, "run 2 served its shaders from the cache");
    CHECK(warm.value("microcodeLoaded").toBool(), "the microcode layer loaded");
    CHECK(warm.value("pipelineCacheLoaded").toBool(), "the pipeline layer loaded");
    CHECK(warm.value("hlmsCachesLoaded").toInt() > 0, "the Hlms layer loaded");
    CHECK(warm.value("expectedShaders").toInt() > 0,
          "the progress counter has a denominator on the second launch");
    // A GATE THAT COMPILED NOTHING SAVES NOTHING AND ADDS NOTHING (SHADER-SYSTEM-1 stage 7a, the lead's condition): no
    // save at the gate - none written before the script's first act, and the gate's own line says so (run 1's gate saved:
    // its first-act law in --cold).
    CHECK(warm.value("compiledThisRun").toInt() > 0 || warm.value("save").toObject().value("written").toInt() == 0,
          "a warm gate that compiled nothing wrote no save before the script's first act");
    CHECK(warm.value("compiledThisRun").toInt() > 0 ||
              gLastOutput.contains(QStringLiteral("the gate compiled nothing - no save at the gate (0 frames)")),
          "a warm gate that compiled nothing says it saved nothing (0 frames added)");
    CHECK(warm.value("fingerprint").toString() == cold.value("fingerprint").toString(),
          "the fingerprint is stable between launches");
    // THE LOG NAMES THE KEYS A RUN READ AT (URGENT #126, HARNESS-4): one line per boot, the directory and this build's
    // three layer keys (a measurement's log says which shaders it measured); between two launches of one build no layer
    // is dropped on its key. The line is printed here so the row's own output carries it.
    {
        QString keyLine;
        for (const QString &line : gLastOutput.split('\n'))
            if (line.contains(QStringLiteral("this build's layer keys pipeline="))) keyLine = line.trimmed();
        if (!keyLine.isEmpty()) std::printf("info: %s\n", keyLine.toUtf8().constData());
        CHECK(!keyLine.isEmpty(), "run 2 logs the cache directory and this build's three layer keys");
        CHECK(!gLastOutput.contains(QStringLiteral("its layer's key changed")),
              "run 2 drops no layer on its key (one build, two launches)");
    }
    // THE MACHINERY IS GONE, AND THE LAUNCH SAYS SO BY SAYING NOTHING
    // (WARMUPSET-2). A warm launch used to replay a recorded permutation set
    // here and log SEVEN "Can't find HLMS datablock material" lines while
    // compiling eight shaders for the DEFAULT datablock — a set names each
    // permutation by one representative MATERIAL and resolves it by name in the
    // next process, and this app's datablock names are process-unique counters
    // ("pbr_18", "unlit_21"), so none of them ever resolved. Both lines are
    // Ogre's, and this is the only place either was ever visible; the assertion
    // is that a warm launch produces NEITHER — not the miss, and not the
    // storage's own line, because nothing replays anything any more.
    CHECK(!gLastOutput.contains(QStringLiteral("Can't find HLMS datablock")),
          "run 2 logs no missing warm-up material");
    CHECK(!gLastOutput.contains(QStringLiteral("VertexFormatWarmUp")),
          "run 2 runs no warm-up-set replay at all (the machinery is deleted)");
    // THE STEADY STATE — NOTHING compiles (a third launch of its own until TESTING-SPEED-B3).
    // THE NUMBER, PRINTED, because "NOTHING AT ALL" with no count sends the next
    // reader back to the logs to find out which shaders they were.
    //
    // It was 3 for the length of one lane (PHOTON-E2 → SHADERCACHE-3, 2026-09-16),
    // and they were `20/33/44LightVctBounceInject_cs` — the 4-, 3- and 2-cascade
    // permutations of the VCT bounce injection. NOT because compute shaders are
    // uncacheable (eighteen of them come out of the microcode cache on every warm
    // launch, the 1-cascade `13LightVctBounceInject_cs` among them) but because
    // those three set `uses_array_bindings`, which made Ogre reflect their own
    // SPIR-V to find their root layout, which upstream's microcode cache refused
    // to hold on either end. fork 5bfe24cd9 (was 0063) stores the reflected bindings beside
    // the SPIR-V and the number is 0 again. If it ever prints 3 once more, that
    // patch is missing from the tree's engine — re-run build-ogre.sh.
    std::printf("   run 2: compiled %d, loaded %d\n", warm.value("compiledThisRun").toInt(),
                warm.value("loadedThisRun").toInt());
    CHECK(warm.value("compiledThisRun").toInt() == 0, "run 2 compiled NOTHING AT ALL");
    gateDrawsWhatTheEditorDraws("run 2 (warm)", warm.value("asyncAfterFrames").toObject());
    // THE COMPUTE LAYER (COLD-BOOT-1 stage 3; SHADER-SYSTEM-1 3F): run 1's records are read back, none stale (F1: the
    // prune runs where the compute media is found), and NO compute template is parsed in any frame of the launch - the
    // gate's and the editor's first 30 (base 22: spikes/cold-boot-1/S1b). The bar's negative control is
    // gi.async_arm_cold's law (4) (the engine's counter fed by a Complete frame). The PSOs built in those frames are
    // REPORTED (F6: the in-frame PSO is stage 7's law).
    {
        const QJsonObject a0 = warm.value("asyncAtStart").toObject(), a1 = warm.value("asyncAfter30").toObject();
        std::printf("   run 2: compute records loaded %d, stale %d, rejected %d; parsed in a frame %lld (gate) -> %lld "
                    "(+30 frames); compute PSOs built in a frame %lld -> %lld; destroy waits %lld (%.1f ms)\n",
                    warm.value("computeRecordsLoaded").toInt(), warm.value("computeRecordsStale").toInt(),
                    warm.value("computeRecordsRejected").toInt(), qlonglong(a0.value("computeParsedInFrame").toDouble()),
                    qlonglong(a1.value("computeParsedInFrame").toDouble()),
                    qlonglong(a0.value("computePsoInFrame").toDouble()), qlonglong(a1.value("computePsoInFrame").toDouble()),
                    qlonglong(a1.value("computeDestroyWaits").toDouble()), a1.value("computeDestroyWaitMs").toDouble());
        CHECK(warm.value("computeRecordsLoaded").toInt() > 0 && warm.value("computeRecordsStale").toInt() == 0,
              "run 2 read run 1's compute records, none stale");
        CHECK(!a1.isEmpty() && a1.value("computeParsedInFrame").toDouble() == 0,
              "run 2 parsed NO compute template in any frame (the gate's and the editor's first 30)");
    }

    std::printf(failures ? "RESULT: %d FAILURE(S)\n" : "RESULT: PASS\n", failures);
    return finish(failures ? 1 : 0);
}

}  // namespace
