// shader.live_compiles (archived: archive/tests/shader) — a compile on the UI thread after the splash is a named defect
// (SHADER-WARM-2; services/livecompiles.h). Three launches into a scratch home: COLD (the
// shader cache wiped — the owner's first launch after a driver update), WARM, and WARM WITH A
// MOVED GLOBAL-PASS KEY (a Studio-only change: the pass must run, nothing compile live). Each
// creates a Basic and a World project, renders their frames and re-opens the first; the
// script prints app.shaderCache().liveCompiles per phase and this asserts every phase 0.
#include <QCoreApplication>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QFile>
#include <QSettings>
#include <cstdio>

static int failures = 0;
#define CHECK(cond, msg) do { if (cond) std::printf("ok:   %s\n", msg); \
    else { std::printf("FAIL: %s\n", msg); ++failures; } } while (0)

namespace {

QString gLastOutput;

QJsonObject runApp(const QString &home, const QString &script)
{
    QProcess app;
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert("HOME", home);
    env.insert("JAHSHAKA_DATA_ROOT", home + "/.local/share/Jahshaka");
    env.insert("XDG_CACHE_HOME", home + "/cache");
    app.setProcessEnvironment(env);
    app.setWorkingDirectory(home + "/run");
    app.setProcessChannelMode(QProcess::MergedChannels);
    app.start(QStringLiteral(JAHSHAKA_BINARY), QStringList() << "--script" << script);
    if (!app.waitForStarted(20000)) { std::printf("FAIL: app did not start\n"); ++failures; return {}; }
    if (!app.waitForFinished(300000)) {
        std::printf("FAIL: app did not exit\n"); ++failures; app.kill(); app.waitForFinished(5000);
        return {};
    }
    const QString out = QString::fromUtf8(app.readAll());
    gLastOutput = out;
    QJsonObject last;
    for (const QString &line : out.split('\n')) {
        const int at = line.indexOf(QStringLiteral("LIVECOMPILES "));
        if (at >= 0) last = QJsonDocument::fromJson(line.mid(at + 13).toUtf8()).object();
        // The named defect, as the log says it — printed so a red names its stage.
        if (line.contains(QStringLiteral("[shader] ")) && line.contains(QStringLiteral("SHADER-WARM-2")))
            std::printf("    app: %s\n", qPrintable(line.trimmed()));
    }
    if (last.isEmpty()) std::printf("---- app output ----\n%s\n--------------------\n", qPrintable(out));
    return last;
}

void assertRun(const char *name, const QJsonObject &r)
{
    CHECK(!r.isEmpty(), name);
    for (const QJsonValue &v : r.value("phases").toArray()) {
        const QJsonObject p = v.toObject();
        std::printf("    %-8s %-20s live %d  compiled %d\n", name,
                    qPrintable(p.value("phase").toString()), p.value("live").toInt(),
                    p.value("compiled").toInt());
        const QByteArray msg = QByteArray(name) + ": no UI-thread compile in '" +
                               p.value("phase").toString().toUtf8() + "'";
        CHECK(p.value("live").toInt() == 0, msg.constData());
    }
    CHECK(r.value("live").toInt() == 0, "liveCompiles is 0 for the whole session");
}

}  // namespace

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    const QString home = QDir::current().absoluteFilePath(QStringLiteral("e2e-home-livecompiles"));
    QDir(home).removeRecursively();            // a cold cache, an empty library
    QDir().mkpath(home + "/run");
    QDir().mkpath(home + "/cache");
    const QString script = QStringLiteral(JAHSHAKA_TEST_SOURCE_DIR) +
                           QStringLiteral("/tests/shadercache/scripts/e2e_live_compiles.js");

    const QJsonObject cold = runApp(home, script);
    assertRun("cold", cold);
    CHECK(cold.value("compiledAtStart").toInt() > 0, "the cold launch compiled its global set behind the splash");

    const QJsonObject warm = runApp(home, script);
    assertRun("warm", warm);
    CHECK(cold.value("passRan").toBool(), "the cold launch ran the global pass (app.asyncShaders().atGate.passRan)");
    CHECK(!warm.value("passRan").toBool(), "a warm launch with the same key does not run the global pass again");

    // ---- A STUDIO-ONLY CHANGE (the merge read): Ogre's cache stays warm, but the
    // global pass's key — the Studio commit + the cache fingerprint — moved. The pass
    // must run over the warm cache, and nothing may compile live after it. Simulated
    // by a stale record, which is exactly what a new build reads. THE RECORD LIVES IN THE
    // SHADER CACHE IT DESCRIBES (URGENT #104): shadercache/warm-pass.key, linked and promoted
    // with the cache by fresh_home, never the settings file (which a fresh home wipes).
    const QString record = home + "/.local/share/Jahshaka/shadercache/warm-pass.key";
    const auto readRecord = [&]() {
        QFile f(record);
        return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()).trimmed() : QString();
    };
    CHECK(!readRecord().isEmpty(), "the completed pass's record is in the shader cache (shadercache/warm-pass.key)");
    {
        QSettings ini(home + "/.local/share/Jahshaka/jahsettings.ini", QSettings::IniFormat);
        CHECK(!ini.contains(QStringLiteral("shader_warm_pass")), "...and never in the settings file");
    }
    {
        QFile f(record);
        CHECK(f.open(QIODevice::WriteOnly | QIODevice::Truncate) && f.write("an-older-studio-build|0\n") > 0,
              "a stale record written");
    }
    const QJsonObject moved = runApp(home, script);
    assertRun("keymoved", moved);
    CHECK(gLastOutput.contains(QStringLiteral("the global pass's key moved")),
          "a moved key with a warm Ogre cache is SEEN");
    CHECK(moved.value("passRan").toBool(), "...and the global pass RUNS over the warm cache");
    CHECK(!readRecord().isEmpty() && readRecord() != QStringLiteral("an-older-studio-build|0"),
          "...and records the new key once it completed");

    std::printf("%s (%d failure(s))\n", failures ? "FAIL" : "PASS", failures);
    return failures ? 1 : 0;
}
