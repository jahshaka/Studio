// THE SCALE FIXTURES — see scale_world.h for what they are and why they are built
// this way.
#include "scale_world.h"
#include "app/qtstdgui.h"
#include "jahshaka/engine/EngineInspect.h"   // the engine\'s record of what the fixture pushed (U3 stage 2)

#include "../../irisgl/tests/support/proceduralshell.h"

#include "irisgl/document/assets/mesh.h"
#include "irisgl/document/assets/texture2d.h"
#include "irisgl/document/materials/pbrmaterial.h"
#include "irisgl/document/scenegraph/cameranode.h"
#include "irisgl/document/scenegraph/lightnode.h"
#include "irisgl/document/scenegraph/meshnode.h"
#include "irisgl/document/scenegraph/scene.h"
#include "irisgl/document/scenegraph/scenenode.h"
#include "irisgl/import/meshbake.h"

#include <QColor>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include <QCoreApplication>
#include <QMutex>
#include <QRegularExpression>

#include <cerrno>
#include <csignal>
#include <sys/types.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <fstream>
#include <random>
#include "../../irisgl/tests/support/enginetesthelpers.h"
#include "../../irisgl/tests/support/mirrorframe.h"
#include "jahshaka/engine/Camera.h"
#include "jahshaka/engine/Config.h"
#include "jahshaka/engine/GiStatus.h"
#include "jahshaka/engine/Ids.h"
#include "jahshaka/engine/Math.h"
#include "jahshaka/engine/Monitor.h"
#include "jahshaka/engine/PostFx.h"
#include "jahshaka/engine/Published.h"
#include "jahshaka/engine/Stats.h"

namespace scale {

bool openRigWindow(unsigned w, unsigned h, void **display, unsigned long *window);
void closeRigWindow(void *display, unsigned long window);

using Clock = std::chrono::steady_clock;
static double msSince(Clock::time_point t0)
{
    return std::chrono::duration<double, std::milli>(Clock::now() - t0).count();
}

// ---------------------------------------------------------------------------
// memory
// ---------------------------------------------------------------------------

static unsigned long long statusKb(const char *key)
{
    std::ifstream f("/proc/self/status");
    std::string line;
    const size_t n = std::strlen(key);
    while (std::getline(f, line))
        if (line.compare(0, n, key) == 0) return std::strtoull(line.c_str() + n + 1, nullptr, 10);
    return 0;
}
unsigned long long peakRssKb() { return statusKb("VmHWM"); }
unsigned long long rssKb() { return statusKb("VmRSS"); }

// ---------------------------------------------------------------------------
// the bake cache
// ---------------------------------------------------------------------------

/// A scope's private bake directory (scale.bake (archived: archive/tests/scale)'s forced bake: a measurement that must
/// never delete or race the SHARED blob another tree is reading). Empty = the shared cache.
static QString g_cacheOverride;

QString cacheRoot()
{
    const QByteArray env = qgetenv("JAH_SCALE_ASSET_CACHE");
    return env.isEmpty() ? QStringLiteral(SCALE_ASSET_CACHE_ROOT) : QString::fromLocal8Bit(env);
}

QString cacheDir()
{
    if (!g_cacheOverride.isEmpty()) {
        QDir().mkpath(g_cacheOverride);
        return g_cacheOverride;
    }
    // ONE DIRECTORY PER BAKE FORMAT VERSION (V2-P0A fix round, the lead's call): a blob's
    // FILE NAME carries only the source's identity; the producer lives in the fingerprint
    // inside it, which every reader checks from the header (MeshBake::headerMatches). A
    // blob another producer baked is STALE: the fixture row re-bakes it IN PLACE (atomic
    // rename), so the cache heals itself and a bake-touching lane costs one re-bake, not a
    // new 1.1 GB directory. A format bump starts a fresh directory; delete the old by hand.
    const QString d = cacheRoot() + QStringLiteral("/v%1").arg(iris::MeshBake::formatVersion());
    QDir().mkpath(d);
    return d;
}

ScopedCacheDir::ScopedCacheDir(const QString &dir) : previous(g_cacheOverride) { g_cacheOverride = dir; }
ScopedCacheDir::~ScopedCacheDir() { g_cacheOverride = previous; }

/// Write `bytes` to `path` so a reader never sees half a file: a temp beside it, then
/// rename(2) over the target (atomic on one filesystem; the shared cache is read by every
/// tree's suites at once).
static bool writeAtomically(const QString &path, const std::function<bool(const QString &)> &writer)
{
    const QString tmp = path + QStringLiteral(".tmp-%1").arg(QCoreApplication::applicationPid());
    if (!writer(tmp)) { QFile::remove(tmp); return false; }
    if (std::rename(QFile::encodeName(tmp).constData(), QFile::encodeName(path).constData()) != 0) {
        QFile::remove(tmp);
        return false;
    }
    return true;
}

static QString fileOid(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return QString();
    QCryptographicHash h(QCryptographicHash::Sha256);
    h.addData(&f);
    return QString::fromLatin1(h.result().toHex());
}

static void fillInfo(BakeInfo &info, const QList<iris::MeshPtr> &meshes)
{
    info.pieces = meshes.size();
    info.triangles = 0;
    info.levels = 0;
    info.cards = info.clusters = info.groups = 0;
    info.coarsestTriangles = 0;
    info.level7Triangles = 0;
    for (const iris::MeshPtr &mesh : meshes) {
        if (!mesh) continue;
        const iris::IndexBufferPtr ib = mesh->getIndexBuffer();
        info.triangles += ib ? size_t(ib->dataSize) / sizeof(unsigned) / 3u : 0u;
        info.levels = std::max(info.levels, int(mesh->lodIndices.size()) + 1);
        info.cards += mesh->cards.size();
        info.clusters += mesh->clusterDag.clusters.size();
        info.groups += mesh->clusterDag.groups.size();
        const auto tris = [&](int level) -> size_t {
            if (level <= 0) return ib ? size_t(ib->dataSize) / sizeof(unsigned) / 3u : 0u;
            return size_t(mesh->lodIndices[level - 1].size()) / 3u;
        };
        const int last = int(mesh->lodIndices.size());
        info.coarsestTriangles += tris(last);
        info.level7Triangles += tris(std::min(last, 7));
    }
}

/// The DAG stage's time as the bake measured it (its own stats on the Model: a tool never reads a log line), summed
/// over the pieces that got a DAG; each such piece printed with the bake's own figures (clusters, groups, depth, the
/// lock's retries and the groups it made TERMINAL — W4's reading, V2-P0A).
static double dagMsOf(const iris::MeshBake::Model &m, const QString &sourcePath)
{
    double ms = 0.0;
    for (size_t i = 0; i < m.dagStats.size(); ++i) {
        const iris::MeshBake::ClusterDagStats &st = m.dagStats[i];
        if (st.clusters <= 0) continue;
        ms += st.msTotal;
        std::printf("   cluster DAG %s (mesh %zu): %d clusters, %d groups, depth %d; %.1f ms (leaves %.1f, groups %.1f, "
                    "reduce %.1f); ladder: %d reductions, %d carried, %d retries, %d pieces pruned\n",
                    qPrintable(QFileInfo(sourcePath).fileName()), i, st.clusters, st.groups, st.depth, st.msTotal,
                    st.msLeaves, st.msGroups, st.msReduce, st.reductions, st.carried, st.retries, st.prunedPieces);
    }
    std::fflush(stdout);
    return ms;
}

static QList<iris::MeshPtr> bakeOrRead(const QString &sourcePath, const QString &name, const QString &oid,
                                       BakeInfo *infoOut, bool forceBake)
{
    BakeInfo info;
    info.name = name;
    const QString fp = iris::MeshBake::fingerprintFor(oid);
    const QString blob = cacheDir() + "/" + name + "-" + iris::MeshBake::fileNameFor(oid);
    info.blobPath = blob;
    QList<iris::MeshPtr> mesh;
    if (!forceBake && QFileInfo::exists(blob)) {
        const auto t0 = Clock::now();
        iris::MeshBake::Model m = iris::MeshBake::read(blob, fp);
        info.readMs = msSince(t0);
        if (m.valid && !m.meshes.isEmpty()) {
            mesh = m.meshes;
            info.fromCache = true;
            // THE BAKE'S OWN RECORD, written beside the blob when it was made: a
            // cache hit still reports what the bake cost (W11's row).
            QFile side(blob + ".json");
            if (side.open(QIODevice::ReadOnly)) {
                const QJsonObject o = QJsonDocument::fromJson(side.readAll()).object();
                info.bakeMs = o.value("bakeMs").toDouble();
                info.dagMs = o.value("dagMs").toDouble();
                info.peakRssKb = (unsigned long long)o.value("peakRssKb").toDouble();
            }
        }
    }
    if (mesh.isEmpty()) {
        if (sourcePath.isEmpty() || !QFileInfo::exists(sourcePath)) {
            if (infoOut) *infoOut = info;
            return mesh;
        }
        const QString extract = cacheDir() + "/extract-" + name + QStringLiteral("-%1").arg(QCoreApplication::applicationPid());
        QDir().mkpath(extract);
        iris::MeshBake::Model m;
        // THE BAKE'S OWN PEAK: VmHWM is the process's high-water mark, so reset it first
        // (clear_refs 5) — a tool baking four shells in turn then records each one's.
        { std::ofstream clear("/proc/self/clear_refs"); clear << "5"; }
        {
            const auto t0 = Clock::now();
            m = iris::MeshBake::buildFromFile(sourcePath, fp, extract);
            info.bakeMs = msSince(t0);
            info.dagMs = dagMsOf(m, sourcePath);
        }
        info.peakRssKb = peakRssKb();
        QDir(extract).removeRecursively();
        if (!m.valid || m.meshes.isEmpty()) {
            std::printf("FAIL: the bake of %s produced nothing\n", qPrintable(sourcePath));
            if (infoOut) *infoOut = info;
            return mesh;
        }
        // THE SIDE RECORD FIRST, then the blob: a reader that finds the blob finds its record.
        QJsonObject o;
        o["bakeMs"] = info.bakeMs;
        o["dagMs"] = info.dagMs;
        o["peakRssKb"] = double(info.peakRssKb);
        o["source"] = sourcePath;
        o["bakeThreads"] = iris::MeshBake::bakeThreads();
        {
            BakeInfo t;
            fillInfo(t, m.meshes);
            o["pieces"] = t.pieces;
            o["triangles"] = double(t.triangles);
            o["levels"] = t.levels;
            o["cards"] = t.cards;
            o["coarsest"] = double(t.coarsestTriangles);
        }
        writeAtomically(blob + ".json", [&](const QString &tmp) {
            QFile side(tmp);
            return side.open(QIODevice::WriteOnly) && side.write(QJsonDocument(o).toJson()) > 0;
        });
        QString err;
        if (!writeAtomically(blob, [&](const QString &tmp) { return iris::MeshBake::write(tmp, m, &err); }))
            std::printf("   (the bake cache could not be written: %s)\n", qPrintable(err));
        mesh = m.meshes;
    }
    info.blobBytes = QFileInfo(blob).size();
    fillInfo(info, mesh);
    // A RECORD WITHOUT THE BAKE TABLE'S FIELDS (written before they were) is completed
    // from the blob just read, so the fixture row's no-op path never reads a blob again.
    if (info.fromCache && !mesh.isEmpty()) {
        QFile side(blob + ".json");
        QJsonObject o;
        if (side.open(QIODevice::ReadOnly)) o = QJsonDocument::fromJson(side.readAll()).object();
        side.close();
        if (!o.isEmpty() && !o.contains("pieces")) {
            o["pieces"] = info.pieces;
            o["triangles"] = double(info.triangles);
            o["levels"] = info.levels;
            o["cards"] = info.cards;
            o["coarsest"] = double(info.coarsestTriangles);
            writeAtomically(blob + ".json", [&](const QString &tmp) {
                QFile f(tmp);
                return f.open(QIODevice::WriteOnly) && f.write(QJsonDocument(o).toJson()) > 0;
            });
        }
    }
    if (infoOut) *infoOut = info;
    return mesh;
}

iris::MeshPtr bakedMesh(const QString &sourcePath, const QString &name, BakeInfo *info, bool forceBake)
{
    const QList<iris::MeshPtr> ms = bakeOrRead(sourcePath, name, fileOid(sourcePath), info, forceBake);
    return ms.isEmpty() ? iris::MeshPtr() : ms.first();
}

/// The shell's oid is its GENERATOR's identity, not its bytes: the same parameters
/// always write the same file, so the key is known without writing the 290 MB PLY.
/// proceduralShellKey hashes the version constant AND every shape parameter, so a
/// shape change can never reuse an old blob.
static QString shellOid(size_t triangles)
{
    return QString::fromLatin1(QCryptographicHash::hash(
        QByteArray::fromStdString(enginetest::proceduralShellKey(triangles)), QCryptographicHash::Sha256).toHex());
}

static QString shellFingerprint(size_t triangles) { return iris::MeshBake::fingerprintFor(shellOid(triangles)); }

ShellState shellState(size_t triangles)
{
    const QString blob = shellBlobPath(triangles);
    if (!QFileInfo::exists(blob)) return ShellState::Missing;
    return iris::MeshBake::headerMatches(blob, shellFingerprint(triangles)) ? ShellState::Current : ShellState::Stale;
}

bool shellRecord(size_t triangles, BakeInfo *info)
{
    if (shellState(triangles) != ShellState::Current) return false;
    if (!info) return true;
    *info = BakeInfo();
    info->name = QStringLiteral("shell-%1").arg(qulonglong(triangles));
    info->blobPath = shellBlobPath(triangles);
    info->fromCache = true;
    info->blobBytes = QFileInfo(info->blobPath).size();
    QFile side(info->blobPath + ".json");
    if (side.open(QIODevice::ReadOnly)) {
        const QJsonObject o = QJsonDocument::fromJson(side.readAll()).object();
        info->bakeMs = o.value("bakeMs").toDouble();
        info->dagMs = o.value("dagMs").toDouble();
        info->peakRssKb = (unsigned long long)o.value("peakRssKb").toDouble();
        info->pieces = o.value("pieces").toInt();
        info->triangles = size_t(o.value("triangles").toDouble());
        info->levels = o.value("levels").toInt();
        info->cards = o.value("cards").toInt();
        info->coarsestTriangles = size_t(o.value("coarsest").toDouble());
    }
    return true;
}

void sweepStaleTemps()
{
    // A KILLED BAKER LEAVES ITS PIECES (a ~290 MB PLY, a half-written blob, an extract
    // directory), each named by its pid: whatever names a pid no longer alive goes.
    QDir d(cacheDir());
    static const QRegularExpression re(QStringLiteral("(?:-|\\.tmp-)(\\d+)(?:\\.ply)?$"));
    for (const QFileInfo &fi : d.entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot)) {
        const QString n = fi.fileName();
        if (!(n.endsWith(".ply") || n.contains(".tmp-") || n.startsWith("extract-"))) continue;
        const auto m = re.match(n);
        if (!m.hasMatch()) continue;
        const long pid = m.captured(1).toLong();
        if (pid <= 0 || (::kill(pid_t(pid), 0) != 0 && errno == ESRCH)) {
            std::printf("   sweeping %s (its baker, pid %ld, is gone)\n", qPrintable(n), pid);
            if (fi.isDir()) QDir(fi.filePath()).removeRecursively();
            else QFile::remove(fi.filePath());
        }
    }
}

QString shellBlobPath(size_t triangles)
{
    return cacheDir() + "/" + QStringLiteral("shell-%1").arg(qulonglong(triangles)) + "-" +
           iris::MeshBake::fileNameFor(shellOid(triangles));
}

QList<iris::MeshPtr> shellAsset(size_t triangles, BakeInfo *info, bool bakeIfMissing)
{
    const QString name = QStringLiteral("shell-%1").arg(qulonglong(triangles));
    const QString oid = shellOid(triangles);
    // A cached blob another producer baked (its header's fingerprint differs) is STALE,
    // not an answer: the caller that bakes re-bakes it in place.
    if (shellState(triangles) == ShellState::Current) {
        QList<iris::MeshPtr> cached = bakeOrRead(QString(), name, oid, info, false);
        if (!cached.isEmpty()) return cached;
    }
    if (!bakeIfMissing) {
        if (info) { *info = BakeInfo(); info->name = name; info->blobPath = shellBlobPath(triangles); }
        return QList<iris::MeshPtr>();
    }
    // ONE BAKER PER SHELL across every tree on the box: the 10 M bake is minutes and
    // gigabytes, and two trees' fixture rows may start it together. The second waits on
    // the lock and then reads what the first wrote.
    QLockFile lock(cacheDir() + "/" + name + ".lock");
    lock.setStaleLockTime(0);
    lock.lock();
    if (shellState(triangles) == ShellState::Current) {
        QList<iris::MeshPtr> cached = bakeOrRead(QString(), name, oid, info, false);
        if (!cached.isEmpty()) return cached;
    }
    const QString ply = cacheDir() + "/" + name + QStringLiteral("-%1.ply").arg(QCoreApplication::applicationPid());
    {
        const enginetest::ShellMesh s = enginetest::proceduralShell(triangles);
        if (!enginetest::writeBinaryPly(s, ply.toStdString())) {
            std::printf("FAIL: could not write %s\n", qPrintable(ply));
            return QList<iris::MeshPtr>();
        }
    }
    QList<iris::MeshPtr> mesh = bakeOrRead(ply, name, oid, info, true);
    QFile::remove(ply);
    return mesh;
}

QList<iris::MeshPtr> requireShell(size_t triangles, BakeInfo *info)
{
    const ShellState state = shellState(triangles);
    QList<iris::MeshPtr> m = shellAsset(triangles, info, false);
    if (m.isEmpty()) {
        std::printf("FAIL: the %zu-triangle shell is %s in the scale cache %s (bake format v%d, producer %s): "
                    "a scale row measures the REAL asset or nothing. Bake it once a box and a bake producer with the "
                    "box-prep tool `scripts/scale-shells.sh <build-dir> %zu` (every shell when no count is given; a "
                    "stale one is re-baked in place).\n",
                    triangles, state == ShellState::Stale ? "STALE (another bake producer made it)" : "missing",
                    qPrintable(cacheDir()), iris::MeshBake::formatVersion(),
                    qPrintable(iris::MeshBake::producerHash().left(12)), triangles);
        std::fflush(stdout);
    } else if (info) {
        std::printf("ASSET: %s = %zu triangles in %d pieces, read from the scale cache in %.0f ms (%s)\n",
                    qPrintable(info->name), info->triangles, info->pieces, info->readMs,
                    qPrintable(info->blobPath));
        std::fflush(stdout);
    }
    return m;
}

// ---------------------------------------------------------------------------
// the environment
// ---------------------------------------------------------------------------

bool boot(Env &env, const char *logFile, int w, int h)
{
    const bool window = qgetenv("JAH_SCALE_WINDOW") == "1";
    std::string err;
    NativeDisplayHandle display = 0;
    if (window) {
        if (!openRigWindow(unsigned(w), unsigned(h), &env.xDisplay, &env.xWindow)) {
            std::printf("FAIL: no X display (DISPLAY must name the rig's Xvfb)\n");
            return false;
        }
        display = static_cast<NativeDisplayHandle>(reinterpret_cast<unsigned long long>(env.xDisplay));
    }
    const auto cfg = enginetest::testEngineConfig(logFile, enginetest::EngineOverrides().display(display));
    env.engine = Engine::create(cfg, err);
    if (!env.engine) { std::printf("FAIL: engine create: %s\n", err.c_str()); return false; }
    // WIRED EXACTLY AS THE APP WIRES IT (src/bridge/enginehost.cpp): the document's
    // nodes live in the engine's staging scene, and the renderer learns "nothing
    // moved" from the document's transform-write counter — without it every frame
    // re-scans every item (and a document write never moves the ray tier's epoch).
    env.width = w;
    env.height = h;
    env.view = window ? env.engine->createView("scale", static_cast<NativeWindowHandle>(env.xWindow),
                                               unsigned(w), unsigned(h), Colour(0, 0, 0))
                      : env.engine->createOffscreenView("scale", unsigned(w), unsigned(h), Colour(0, 0, 0), jahshaka::engine::OffscreenContract::Live);
    if (!env.view) { std::printf("FAIL: createView: %s\n", env.engine->lastError().c_str()); return false; }
    env.scene = env.engine->createScene("scale", env.sceneWorkers);
    env.view->setScene(env.scene);
    if (!window) {
        env.envView = env.engine->createOffscreenView("scale-env", 64, 64, Colour(0, 0, 0), jahshaka::engine::OffscreenContract::Live);
        env.envView->setScene(env.scene);
        env.envView->setEnabled(false);
    }
    env.doc = iris::Scene::create();
    env.mirror.reset(new SceneMirror(env.scene));
    env.mirror->setSource(env.doc);
    std::printf("VIEW: %s %dx%d\n", window ? "WINDOW (JAH_SCALE_WINDOW=1)" : "offscreen + the viewport's post chain",
                w, h);
    env.camera = iris::CameraNode::create();
    setCamera(env, iris::Vec3(0, 20, 60), iris::Vec3(0, 0, 0));
    return env.view && env.scene;
}

void setCamera(Env &env, const iris::Vec3 &pos, const iris::Vec3 &lookAt)
{
    env.camera->setLocalPos(pos);
    env.camera->lookAt(lookAt);
    env.camera->update(0.0f);
}

void frame(Env &env, int count)
{
    for (int i = 0; i < count; ++i) {
        env.doc->refresh();
        env.mirror->sync();
        if (env.envView) {
            // THE OFFSCREEN CHAIN (the editor screenshot's door, PostFxDesc::
            // allowOffscreen): the document's environment is applied every frame —
            // its scene half (the GI settle, the lamp re-inject) as the editor runs
            // it — through a DISABLED stand-in view, and the world's post
            // description is copied onto the measured view with the flag set. The
            // mirror builds a fresh description each call, so pushing it onto the
            // measured view directly and then setting the flag would rebuild that
            // view's workspace twice a frame.
            env.mirror->sync(mirrorframe::environment(env.envView));
            PostFxDesc fx = jahshaka::engine::inspect::view(env.envView)->postFx();
            fx.allowOffscreen = true;
            if (env.fxOverride) env.fxOverride(fx);
            if (fx != jahshaka::engine::inspect::view(env.view)->postFx()) env.view->setPostFx(fx);
            if (!jahshaka::engine::inspect::view(env.view)->shadows()) env.view->setShadows(true);   // (the mirror's: always on)
        } else {
            env.mirror->sync(mirrorframe::environment(env.view));
            if (env.fxOverride) {
                // A MEASUREMENT'S OWN POST FLAGS (W7's depth pyramid) on a window
                // view: pushed over the world's description after it — a rebuild
                // only on the frame the flag first differs, then the same value.
                PostFxDesc fx = jahshaka::engine::inspect::view(env.view)->postFx();
                env.fxOverride(fx);
                if (fx != jahshaka::engine::inspect::view(env.view)->postFx()) env.view->setPostFx(fx);
            }
        }
        env.mirror->sync(mirrorframe::camera(env.view, env.camera));
        enginetest::frames(env.engine, 1);
    }
}

void shutdown(Env &env)
{
    if (env.mirror) env.mirror->setSource(iris::ScenePtr());
    env.mirror.reset();
    env.doc.reset();
    env.camera.reset();
    // THE ROW'S FRAMES (its JAHSHAKA_TEST_FRAMES, tests/scale/CMakeLists.txt: the frames the process closed)
    if (env.engine) std::printf("FRAMES %llu (frames the engine closed)\n", env.engine->published().frame);
    env.engine.reset();
    if (env.xDisplay) {
        closeRigWindow(env.xDisplay, env.xWindow);
        env.xDisplay = nullptr;
        env.xWindow = 0;
    }
}

// ---------------------------------------------------------------------------
// the world
// ---------------------------------------------------------------------------

/// The world's meshes: the sixteen shipped primitives, each through the bake (buildWorld adds the two
/// procedural shells after them).
static std::vector<std::pair<QString, QString>> worldMeshSources()
{
    std::vector<std::pair<QString, QString>> out;
    const QDir prim(QStringLiteral(JAHSHAKA_SOURCE_DIR "/app/content/primitives"));
    for (const QString &f : prim.entryList({ "*.obj" }, QDir::Files, QDir::Name)) {
        if (f == QLatin1String("endlessplane.obj") || f == QLatin1String("plane.obj")) continue;
        out.push_back({ prim.filePath(f), QFileInfo(f).baseName() });
    }
    return out;
}

/// A tiny distinct texture per index — a real picture a real material binds, so
/// each one is its own decode bucket (HlmsAtom::BucketKey::textures).
static QString textureFile(int i)
{
    const QString dir = cacheDir() + "/textures";
    QDir().mkpath(dir);
    const QString path = dir + QStringLiteral("/tex-%1.png").arg(i, 4, 10, QLatin1Char('0'));
    if (!QFileInfo::exists(path)) {
        QImage img(16, 16, QImage::Format_RGB888);
        const int r = (i * 97) % 200 + 40, g = (i * 57) % 200 + 40, b = (i * 31) % 200 + 40;
        for (int y = 0; y < 16; ++y)
            for (int x = 0; x < 16; ++x)
                img.setPixelColor(x, y, ((x / 4 + y / 4) & 1) ? QColor(r, g, b) : QColor(b, r, g));
        writeAtomically(path, [&](const QString &tmp) { return img.save(tmp, "PNG"); });
    }
    return path;
}

static iris::PbrMaterialPtr worldMaterial(int i, const std::vector<QString> &texFiles)
{
    auto mat = iris::PbrMaterial::create();
    const int c = i * 37;
    mat->setValue("baseColor", iris::colourToValue(qtstd::toSrgbColor(QColor(90 + c % 160, 90 + (c / 3) % 160, 90 + (c / 7) % 160))));
    mat->setValue("roughness", 0.35f + 0.5f * float((i * 13) % 10) / 10.0f);
    mat->setValue("metallic", (i % 11) == 0 ? 1.0f : 0.0f);
    if (!texFiles.empty()) mat->setValue("baseColorMap", iris::Value(texFiles[size_t(i) % texFiles.size()].toStdString()));
    return mat;
}

void applyMaterials(World &world, int materials, int textures)
{
    std::vector<QString> texFiles;
    for (int t = 0; t < textures; ++t) texFiles.push_back(textureFile(t));
    std::vector<iris::PbrMaterialPtr> pool;
    for (int i = 0; i < materials; ++i) pool.push_back(worldMaterial(i, texFiles));
    for (size_t i = 0; i < world.items.size(); ++i)
        world.items[i]->setMaterial(pool.empty() ? worldMaterial(int(i), texFiles) : pool[i % pool.size()]);
    world.spec.materials = materials;
    world.spec.textures = textures;
}

static float meshExtent(const iris::MeshPtr &m)
{
    const iris::AABB b = m->getAABB();
    const iris::Vec3 d = b.getMax() - b.getMin();
    return std::max(d.x(), std::max(d.y(), d.z()));
}

bool buildWorld(Env &env, const WorldSpec &spec, World &world, int settleCap)
{
    world = World();
    world.spec = spec;
    iris::ScenePtr doc = env.doc;

    // ---- the meshes, through the bake (the cache makes a process pay a read) --
    auto t0 = Clock::now();
    std::vector<iris::MeshPtr> meshes;
    std::vector<float> extents;
    for (const auto &src : worldMeshSources()) {
        BakeInfo info;
        iris::MeshPtr m = bakedMesh(src.first, src.second, &info);
        if (!m) { std::printf("FAIL: world mesh %s\n", qPrintable(src.second)); return false; }
        meshes.push_back(m);
        extents.push_back(std::max(1e-3f, meshExtent(m)));
        world.meshes.push_back(info);
    }
    // THE TWO DENSE MESHES (ATOM-TESTS-BACK-1 stage 1: no sample model): the procedural shell at the 68,220-triangle
    // class (the Matcaps dragon's, the world's before) and the 4,936-triangle class (the Physics sample's model's), baked
    // through the same door into the shared cache once (shellAsset).
    for (const size_t tris : { size_t(68220), size_t(4936) }) {
        BakeInfo info;
        const QList<iris::MeshPtr> ms = shellAsset(tris, &info, /*bakeIfMissing=*/true);
        if (ms.isEmpty()) { std::printf("FAIL: world mesh shell-%zu\n", tris); return false; }
        meshes.push_back(ms.first());
        extents.push_back(std::max(1e-3f, meshExtent(ms.first())));
        world.meshes.push_back(info);
    }
    BakeInfo groundInfo;
    iris::MeshPtr groundMesh =
        bakedMesh(QStringLiteral(JAHSHAKA_SOURCE_DIR "/tests/meshbake/fixtures/flat_grid_100m.obj"), "ground", &groundInfo);
    if (!groundMesh) { std::printf("FAIL: the ground mesh\n"); return false; }
    world.bakeOrReadMs = msSince(t0);

    // ---- the document --------------------------------------------------------
    t0 = Clock::now();
    // The new-scene template's sky and lights (MainWindow's new scene): the
    // realistic sky with the sun following it, the Sky Light's fill.
    doc->skyType = iris::SkyType::REALISTIC;
    doc->setSkyRealistic(iris::SkyRealistic::defaults());
    doc->skyColor = iris::SrgbColor(96, 96, 96);
    doc->fogColor = iris::SrgbColor(96, 96, 96);
    worldmodes::setMode(doc, worldmodes::Mode(int(spec.tier)));
    worldmodes::setPhoton(doc, true, spec.tier);

    // THE GROUND: the old 100 m ground plane (a meshbake test fixture since
    // SAMPLES-1 retired it from the app)
    // with a matte tile, scaled to the spec's size — this fixture's own floor.
    {
        auto g = iris::MeshNode::create();
        g->setName("Ground");
        g->setMesh(groundMesh);
        const float k = spec.groundSize / std::max(1e-3f, meshExtent(groundMesh));
        g->setLocalPos(iris::Vec3(0, 1e-4f, 0));
        g->setLocalScale(iris::Vec3(k, 1.0f, k));
        g->setShadowCastingEnabled(false);
        auto mat = iris::PbrMaterial::create();
        mat->setValue("baseColor", iris::colourToValue(qtstd::toSrgbColor(QColor(255, 255, 255))));
        mat->setValue("baseColorMap", iris::Value(QStringLiteral(JAHSHAKA_SOURCE_DIR "/app/content/textures/tile.png").toStdString()));
        mat->setValue("roughness", 0.9f);
        mat->setValue("metallic", 0.0f);
        g->setMaterial(mat);
        doc->getRootNode()->addChild(g);
        world.ground = g;
    }

    // THE SUN (the template's first directional) and THE SKY LIGHT.
    {
        auto sun = iris::LightNode::create();
        sun->setLightType(iris::LightType::Directional);
        sun->setName("Sun");
        sun->setLocalPos(iris::Vec3(4, 4, 0));
        sun->setLocalRot(iris::Quat::fromEulerAngles(-50.0f, 30.0f, 0.0f));
        doc->getRootNode()->addChild(sun);
        sun->setPropertyValue("intensity", 1.0f);
        world.sun = sun;
        auto sky = iris::LightNode::create();
        sky->setLightType(iris::LightType::Sky);
        sky->setName("Sky Light");
        doc->getRootNode()->addChild(sky);
        sky->setPropertyValue("intensity", 1.0f);
    }

    // THE INSTANCES: a jittered grid centred on the origin, the meshes cycled,
    // three scales (0.5 m, 1 m, 2.5 m largest axis). Deterministic (a fixed seed).
    std::mt19937 rng(20260926u);
    std::uniform_real_distribution<float> jit(-0.3f, 0.3f), yaw(0.0f, 360.0f);
    const int side = std::max(1, int(std::ceil(std::sqrt(double(spec.instances)))));
    const float half = 0.5f * spec.spacing * float(side - 1);
    static const float kScales[3] = { 0.5f, 1.0f, 2.5f };
    for (int i = 0; i < spec.instances; ++i) {
        const int gx = i % side, gz = i / side;
        const size_t mi = size_t(i) % meshes.size();
        auto n = iris::MeshNode::create();
        n->setName((QStringLiteral("item%1").arg(i)).toStdString());
        n->setMesh(meshes[mi]);
        const float size = kScales[(i / int(meshes.size())) % 3];
        const float k = size / extents[mi];
        const iris::AABB b = meshes[mi]->getAABB();
        const float x = float(gx) * spec.spacing - half + jit(rng) * spec.spacing;
        const float z = float(gz) * spec.spacing - half + jit(rng) * spec.spacing;
        n->setLocalPos(iris::Vec3(x, -b.getMin().y() * k, z));   // standing on the ground
        n->setLocalRot(iris::Quat::fromEulerAngles(0.0f, yaw(rng), 0.0f));
        n->setLocalScale(iris::Vec3(k, k, k));
        // (materials are assigned below, all at once — applyMaterials)
        doc->getRootNode()->addChild(n);
        world.items.push_back(n);
    }

    applyMaterials(world, spec.materials, spec.textures);

    // THE LAMPS: `lights` on a lightGrid-metre grid over the populated square (centred),
    // 4 m up, 15 m range; every fourth a spot pointing down.
    const int lside = std::max(1, int(std::ceil(std::sqrt(double(spec.lights)))));
    const float lhalf = 0.5f * spec.lightGrid * float(lside - 1);
    for (int i = 0; i < spec.lights; ++i) {
        auto l = iris::LightNode::create();
        const bool spot = (i % 4) == 3;
        l->setLightType(spot ? iris::LightType::Spot : iris::LightType::Point);
        l->setName((QStringLiteral("lamp%1").arg(i)).toStdString());
        l->setLocalPos(iris::Vec3(float(i % lside) * spec.lightGrid - lhalf, 4.0f,
                                  float(i / lside) * spec.lightGrid - lhalf));
        if (spot) l->setLocalRot(iris::Quat::fromEulerAngles(-90.0f, 0.0f, 0.0f));
        doc->getRootNode()->addChild(l);
        l->setPropertyValue("intensity", 2.0f);
        l->setPropertyValue("distance", 15.0f);
        l->setPropertyValue("lightColor",
                            qtstd::colourValue(QColor(255, 200 + (i * 7) % 55, 160 + (i * 13) % 95)));
        world.lights.push_back(l);
    }
    doc->getRootNode()->applyStaticDefaults();
    world.documentMs = msSince(t0);

    // ---- the first sync + frame, then GI to rest ------------------------------
    env.camera->farClip = spec.farClip;
    g_targetWorld = spec.name ? spec.name : "";
    setCamera(env, worldEye() + iris::Vec3(0, 8.0f, 30.0f), worldEye());
    t0 = Clock::now();
    frame(env, 1);
    world.firstSyncMs = msSince(t0);
    int f = 0;
    for (; f < settleCap; ++f) {
        if (env.scene->published().gi.giAtRest) break;
        frame(env, 1);
    }
    world.settleFrames = f;
    const GiStatus gi = env.scene->published().gi;
    std::printf("WORLD: %d instances of %zu baked meshes at a %.0f m pitch (a %.0f m square) + ground %.0f m, "
                "far plane %.0f m, %d lamps on %.0f m, "
                "tier %s, %s materials, %d textures | meshes %.0f ms (%s), document %.0f ms, "
                "first sync+frame %.0f ms, settle %d frames (atRest %d) | cascades %zu, rss %.0f MB\n",
                spec.instances, meshes.size(), spec.spacing, spec.spacing * float(side - 1), spec.groundSize,
                double(env.camera->farClip), spec.lights, spec.lightGrid,
                worldmodes::photonTierName(spec.tier).c_str(),
                spec.materials ? qPrintable(QString::number(spec.materials)) : "per-instance", spec.textures,
                world.bakeOrReadMs, world.meshes.empty() || world.meshes[0].fromCache ? "cache" : "baked",
                world.documentMs, world.firstSyncMs, f, int(gi.giAtRest), gi.cascades.size(),
                double(rssKb()) / 1024.0);
    std::fflush(stdout);
    return true;
}

// ---------------------------------------------------------------------------
// measuring
// ---------------------------------------------------------------------------

void armMonitor(Env &env)
{
    RenderStats rs;
    enginetest::renderStats(env.engine, rs);
    env.engine->setFrameMonitor(MonitorLevel::Review);
}

std::vector<MonitorRecord> drain(Env &env)
{
    std::vector<MonitorRecord> out;
    env.engine->popMonitorRecords(out);
    return out;
}

bool gpuTimed(Env &env)
{
    const MonitorStatus st = env.engine->published().monitor;
    return st.gpuCompiled && st.gpuSupported;
}

float median(std::vector<float> v)
{
    if (v.empty()) return -1.0f;
    std::sort(v.begin(), v.end());
    return v[v.size() / 2];
}

double medianD(std::vector<double> v)
{
    if (v.empty()) return -1.0;
    std::sort(v.begin(), v.end());
    return v[v.size() / 2];
}

std::string g_targetWorld;

void target(const char *wall, double value, const char *unit, const char *whatIn, const char *bar)
{
    // EVERY TARGET NAMES THE WORLD IT WAS MEASURED ON (V2-P0A): a row that built none
    // (a shell, the lights room) names its asset on its ASSET / arm lines instead.
    const std::string whatS = g_targetWorld.empty() ? std::string(whatIn) : std::string(whatIn) + " [" + g_targetWorld + "]";
    const char *what = whatS.c_str();
    // A NEGATIVE READING IS "NOT MEASURED" (the monitor's convention: an unsampled GPU
    // ms, an empty median) and is never printed as a number.
    if (value < 0.0) {
        std::printf("target: unsampled (bar %s) %s %s: %s\n", bar, wall, unit, what);
        std::fflush(stdout);
        return;
    }
    std::printf("target: %.4f (bar %s) %s %s: %s\n", value, bar, wall, unit, what);
    std::fflush(stdout);
}

}   // namespace scale
