/**************************************************************************
This file is part of JahshakaVR, VR Authoring Toolkit
http://www.jahshaka.com
Copyright (c) 2016-2026 EXEDOS LLC (www.exedos.com)

This is free software: you may copy, redistribute
and/or modify it under the terms of the MIT License

For more information see the LICENSE file
*************************************************************************/

#include "services/framemonitor.h"
#include "jah_provenance.h"   // the commits a bundle names (generated; SPEED-CPU B2)

#include <QAbstractEventDispatcher>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QScreen>
#include <QTimer>

#include <algorithm>
#include <chrono>
#include <cmath>

#include "bridge/enginehost.h"
#include "data/settingsmanager.h"
#include "services/apppaths.h"
#include "services/jahlog.h"
#include "services/sessionheader.h"
#include "viewport/enginerenderdriver.h"

#include "jahshaka/engine/Engine.h"
#include "jahshaka/engine/Monitor.h"
#include "jahshaka/engine/Published.h"
#include "jahshaka/engine/Snapshot.h"
#include "jahshaka/engine/Stats.h"

using namespace jahshaka::engine;

namespace {
/// One quantity's GPU ms over a capture (FrameMonitor::lastGpuSummary): the records it appeared in, the times that came
/// back, their median, p95 (nearest rank), max and mean.
QVariantMap gpuStats(std::vector<float> v, unsigned long long frames)
{
    std::sort(v.begin(), v.end());
    const size_t n = v.size();
    double sum = 0.0;
    for (float x : v) sum += double(x);
    QVariantMap m{ { QStringLiteral("frames"), double(frames) }, { QStringLiteral("n"), double(n) } };
    if (n == 0) return m;
    m.insert(QStringLiteral("median"), n % 2 ? double(v[n / 2]) : 0.5 * (double(v[n / 2 - 1]) + double(v[n / 2])));
    m.insert(QStringLiteral("p95"), double(v[size_t(std::ceil(0.95 * double(n))) - 1]));
    m.insert(QStringLiteral("max"), double(v.back()));
    m.insert(QStringLiteral("mean"), sum / double(n));
    return m;
}

QVariantMap gpuSummary(const std::vector<float> &frameMs, const std::vector<float> &busyMs, unsigned long long frames,
                       const std::map<std::string, std::vector<float>> &passMs,
                       const std::map<std::string, unsigned long long> &passFrames)
{
    QVariantMap passes;
    for (const auto &kv : passFrames) {
        const auto it = passMs.find(kv.first);
        passes.insert(QString::fromStdString(kv.first),
                      gpuStats(it == passMs.end() ? std::vector<float>() : it->second, kv.second));
    }
    return QVariantMap{ { QStringLiteral("frame"), gpuStats(frameMs, frames) }, { QStringLiteral("busy"), gpuStats(busyMs, frames) },
                        { QStringLiteral("passes"), passes } };
}
} // namespace


// ---------------------------------------------------------------------------
// The one branch on the frame path, and the host stage stack
// ---------------------------------------------------------------------------
namespace {

/// THE flag lives in the header as an inline variable (framemonitor.h
/// explains why); this is the name the rest of this TU uses for it.
bool &gActive = framemonitor::detail::gActive;

/// The innermost open host stage, so a nested scope can subtract itself from
/// its parent and the stages of one frame stay EXCLUSIVE (they sum to the
/// frame instead of counting the same milliseconds twice).
framemonitor::Stage *gOpenStage = nullptr;

qint64 steadyNs()
{
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
               std::chrono::steady_clock::now().time_since_epoch()).count();
}

// ---- enum names (the bundle is read by humans and by scripts) -------------
const char *bucketName(PassBucket b)
{
    switch (b) {
    case PassBucket::Main:          return "main";
    case PassBucket::Post:          return "post";
    case PassBucket::ShadowView:    return "shadow.view";
    case PassBucket::ShadowReflect: return "shadow.reflect";
    case PassBucket::ShadowProbe:   return "shadow.probe";
    case PassBucket::Planar:        return "planar";
    case PassBucket::ProbeFace:     return "probe.face";
    case PassBucket::Other:         break;
    }
    return "other";
}

const char *cacheName(CacheKind c)
{
    switch (c) {
    case CacheKind::Probe:     return "probe";
    case CacheKind::ShadowMap: return "shadowMap";
    case CacheKind::Gi:        return "gi";
    case CacheKind::Planar:    return "planar";
    case CacheKind::Shader:    return "shader";
    case CacheKind::Texture:   return "texture";
    case CacheKind::Atmosphere: return "atmosphere";
    case CacheKind::Cull:       return "cull";
    case CacheKind::Video:      return "video";
    }
    return "?";
}

const char *reasonName(WorkReason r)
{
    switch (r) {
    case WorkReason::None:        return "none";
    case WorkReason::Build:       return "build";
    case WorkReason::Rebuild:     return "rebuild";
    case WorkReason::Refresh:     return "refresh";
    case WorkReason::Sweep:       return "sweep";
    case WorkReason::Moved:       return "moved";
    case WorkReason::Caster:      return "caster";
    case WorkReason::Light:       return "light";
    case WorkReason::Material:    return "material";
    case WorkReason::Sky:         return "sky";
    case WorkReason::Ambient:     return "ambient";
    case WorkReason::Fog:         return "fog";
    case WorkReason::Mobility:    return "mobility";
    case WorkReason::Added:       return "added";
    case WorkReason::Removed:     return "removed";
    case WorkReason::Bounds:      return "bounds";
    case WorkReason::Resolution:  return "resolution";
    case WorkReason::Camera:      return "camera";
    case WorkReason::Permutation: return "permutation";
    case WorkReason::Request:     return "request";
    }
    return "?";
}

const char *causeName(FrameCause c)
{
    switch (c) {
    case FrameCause::Driver:    return "driver";
    case FrameCause::Scripted:  return "scripted";
    case FrameCause::Offscreen: return "offscreen";
    case FrameCause::Player:    return "player";
    case FrameCause::Unknown:   break;
    }
    return "unknown";
}

const char *eventName(MonitorEventKind k)
{
    switch (k) {
    case MonitorEventKind::GiRebuild:        return "gi.rebuild";
    case MonitorEventKind::GiRefresh:        return "gi.refresh";
    case MonitorEventKind::ProbeGridBuild:   return "probe.grid";
    case MonitorEventKind::AtlasRebuild:     return "shadow.atlas";
    case MonitorEventKind::WorkspaceRebuild: return "workspace.rebuild";
    case MonitorEventKind::ShaderCompile:    return "shader.compile";
    case MonitorEventKind::TextureLoad:      return "texture.load";
    case MonitorEventKind::VramFlush:        return "vram.flush";
    case MonitorEventKind::DeviceLost:       return "device.lost";
    case MonitorEventKind::ViewDestroyed:    return "view.destroyed";
    case MonitorEventKind::Host:             return "host";
    }
    return "?";
}

const char *giModeName(GiMode m)
{
    switch (m) {
    case GiMode::Off:              return "off";
    case GiMode::Vct:              return "vct";
    }
    return "?";
}

const char *giQualityName(GiQuality q)
{
    switch (q) {
    case GiQuality::Low:    return "low";
    case GiQuality::Medium: return "medium";
    case GiQuality::High:   return "high";
    case GiQuality::Epic:   return "epic";
    }
    return "?";
}

const char *toggleName(GiToggle t)
{
    switch (t) {
    case GiToggle::Auto: return "auto";
    case GiToggle::Off:  return "off";
    case GiToggle::On:   return "on";
    }
    return "?";
}

const char *lightTypeName(LightType t)
{
    switch (t) {
    case LightType::Directional: return "directional";
    case LightType::Point:       return "point";
    case LightType::Spot:        return "spot";
    case LightType::Area:        return "area";
    }
    return "?";
}

QString qs(const std::string &s) { return QString::fromStdString(s); }

QJsonObject vec3(const Vec3 &v)
{
    return QJsonObject{ { "x", double(v.x) }, { "y", double(v.y) }, { "z", double(v.z) } };
}

/// One JSON line, compact — jsonl is read a line at a time by everything that
/// reads it, and pretty-printing would triple a 20 s capture.
QByteArray line(const QJsonObject &o)
{
    return QJsonDocument(o).toJson(QJsonDocument::Compact) + '\n';
}

/// A directory-name-safe version of a scene or scenario name.
QString slug(const QString &in)
{
    QString out;
    for (const QChar c : in) {
        if (c.isLetterOrNumber())      out += c.toLower();
        else if (!out.endsWith('-'))   out += QLatin1Char('-');
    }
    while (out.endsWith('-')) out.chop(1);
    while (out.startsWith('-')) out.remove(0, 1);
    return out.left(48);
}

/// The default size cap for a whole bundle. A 20 s Epic capture of a heavy
/// scene is a few hundred passes per frame at 60 fps; this is generous enough
/// to hold one and small enough that a session of captures cannot fill a disk.
/// Whatever it cuts is REPORTED (machine.json "truncation"), never silently
/// dropped — a capture that lies about being complete is worse than a short one.
constexpr qint64 kDefaultCapBytes = 192ll * 1024 * 1024;

}   // namespace

namespace framemonitor {

Stage::Stage(const char *name)
{
    if (!gActive) return;
    mName = name;
    mStart = steadyNs();
    mParent = gOpenStage;
    gOpenStage = this;
    mOpen = true;
}

void Stage::end()
{
    if (!mOpen) return;
    mOpen = false;
    gOpenStage = mParent;
    const qint64 elapsed = steadyNs() - mStart;
    // The parent counts our WHOLE span as a child, so its own number stays
    // exclusive; we report ours minus our own children, for the same reason.
    if (mParent) mParent->mChildrenNs += elapsed;
    const double ms = double(elapsed - mChildrenNs) / 1.0e6;
    if (auto engine = FrameMonitor::instance().engine())
        engine->noteHostStage(std::string(mName), float(ms));
}

Stage::~Stage() { end(); }

}   // namespace framemonitor

// ---------------------------------------------------------------------------
// FrameMonitor::Bundle — the capture bundle writer (§4.8)
// ---------------------------------------------------------------------------
//
// STREAMING, not buffering: frames.jsonl, events.jsonl and trace.json are
// written as the records arrive, so a capture's memory cost is flat however
// long it runs and a crash mid-capture leaves readable files behind. The size
// cap is enforced per file, and what it cut is counted and written into
// machine.json.
class FrameMonitor::Bundle
{
public:
    Bundle(const QString &dir, qint64 capBytes, bool trace)
        : mDir(dir), mCap(capBytes > 0 ? capBytes : kDefaultCapBytes), mWantTrace(trace)
    {
        mFrames.setFileName(QDir(dir).filePath(QStringLiteral("frames.jsonl")));
        mEvents.setFileName(QDir(dir).filePath(QStringLiteral("events.jsonl")));
        mTrace.setFileName(QDir(dir).filePath(QStringLiteral("trace.json")));
        mOk = mFrames.open(QIODevice::WriteOnly | QIODevice::Truncate)
              && mEvents.open(QIODevice::WriteOnly | QIODevice::Truncate)
              && (!mWantTrace || mTrace.open(QIODevice::WriteOnly | QIODevice::Truncate));
        if (mOk && mWantTrace) {
            // Chrome Trace Event Format, array form — Perfetto and
            // chrome://tracing both open it as is.
            mTrace.write("[\n");
            mTraceBytes = 2;
            traceMeta();
        }
        mWall.start();
        mStartedAt = QDateTime::currentDateTime();
        mOgreLog = JahLog::ogreFilePath();
        mOgreLogStart = mOgreLog.isEmpty() ? -1 : QFileInfo(mOgreLog).size();
    }

    bool ok() const { return mOk; }
    QString dir() const { return mDir; }

    void setPlanned(double seconds) { mPlannedSeconds = seconds; }
    void setRequest(const QString &label, double seconds) { mLabel = label; mRequested = seconds; }
    /// THE FRAME-COUNTED WINDOW (PERF-CAPTURE-SCRIPT-1). A hard limit on the
    /// records this bundle will write, so `frames: 60` means sixty lines in
    /// frames.jsonl rather than "sixty-ish, depending on where the drain landed
    /// and how many the engine's holding queue handed back at the stop".
    void setFrameBudget(unsigned long long frames) { mRequestedFrames = frames; mFrameLimit = frames; }
    unsigned long long frameBudget() const { return mRequestedFrames; }
    bool frameBudgetSpent() const { return mFrameLimit > 0 && mFrameCount >= mFrameLimit; }

    unsigned long long frames() const { return mFrameCount; }
    unsigned long long events() const { return mEventCount; }

    void writeFrame(const MonitorRecord &r);
    void writeEvent(const MonitorEvent &e);
    void writeSnapshot(const EngineSnapshot &s, const QString &file);
    /// GPU timing marks the engine's query pool could not hold over this
    /// capture (MonitorStatus::gpuMarksDropped, cumulative — see
    /// FrameMonitor::drain) — reported in machine.json's truncation block,
    /// because incomplete GPU times are a truncation like any other. Each
    /// frame's own count is in frames.jsonl (`gpuMarksDropped`).
    void noteGpuMarksDropped(unsigned long long n) { mGpuMarksDropped = qMax(mGpuMarksDropped, n); }
    /// What the ENGINE dropped: ring records nobody drained in time, and events
    /// past the event queue's cap. Both are counted on the engine's side of the
    /// boundary and neither is visible in the files — so a bundle that did not
    /// write them could certify itself complete while it had holes in it (the
    /// review's first item, lane MON-P1b). Monotonic counters: the last read
    /// before the monitor goes off is the capture's total.
    void noteEngineDrops(unsigned long long frames, unsigned long long events)
    { mEngineFramesDropped = frames; mEngineEventsDropped = events; }
    /// Everything that closes the bundle: the trace's tail, the ogre.log
    /// window, machine.json (which carries the truncation note).
    void close(bool early);

    qint64 bytes() const;

private:
    void traceMeta();
    void traceFrame(const MonitorRecord &r);
    void traceEvent(const MonitorEvent &e);
    /// Appends to `f` unless the cap for it is already spent. Returns false
    /// when the write was refused, which is what the truncation counters count.
    bool append(QFile &f, qint64 &written, qint64 cap, const QByteArray &data);
    void writeOgreLogWindow();
    void writeMachine(bool early);

    QString mDir;
    qint64  mCap = 0;
    QFile   mFrames, mEvents, mTrace;
    /// Chrome-trace timeline requested? (Request::trace — off by default.)
    bool    mWantTrace = false;
    qint64  mFrameBytes = 0, mEventBytes = 0, mTraceBytes = 0, mOgreBytes = 0;
    bool    mOk = false;
    bool    mTraceFirst = true;
    /// Where each reconstructed trace track has been laid up to, µs (see
    /// traceFrame: the strips must not overlap on their own thread).
    double  mStageCursorUs = 0.0, mPassCursorUs = 0.0;
    int     mAsyncId = 0;        ///< ids for the events track's async spans
    unsigned long long mFrameCount = 0, mEventCount = 0;
    unsigned long long mFramesCut = 0, mEventsCut = 0, mTraceCut = 0;
    bool    mOgreCut = false;
    unsigned long long mGpuMarksDropped = 0;
    unsigned long long mEngineFramesDropped = 0, mEngineEventsDropped = 0;
    QElapsedTimer mWall;
    QDateTime mStartedAt;
    double  mPlannedSeconds = 0.0, mRequested = 0.0;
    /// What was asked for, and what the writer still has room for. Both 0 on a
    /// timed capture, which is the shape that writes every record it is given.
    unsigned long long mRequestedFrames = 0, mFrameLimit = 0;
    QString mLabel;
    QString mOgreLog;
    qint64  mOgreLogStart = -1;
    QStringList mSnapshots;
    unsigned mWorkspacesAtStart = 0;
};

qint64 FrameMonitor::Bundle::bytes() const
{
    return mFrameBytes + mEventBytes + mTraceBytes + mOgreBytes;
}

bool FrameMonitor::Bundle::append(QFile &f, qint64 &written, qint64 cap, const QByteArray &data)
{
    if (written + data.size() > cap) return false;
    const qint64 before = written;
    const qint64 n = f.write(data);
    if (n == data.size()) { written += n; return true; }
    // A SHORT WRITE (a full disk is the realistic one) MUST NOT LEAVE HALF A
    // LINE BEHIND: a bundle whose last jsonl line does not parse is a bundle
    // every reader has to special-case. Roll the file back to the last complete
    // record and count this one as dropped, which is what the caller does with
    // a false. (Review item, lane MON-P1b: this used to advance `written` by
    // the partial count AND report the record dropped — the worst of both.)
    f.flush();
    f.resize(before);
    f.seek(before);
    written = before;
    return false;
}

void FrameMonitor::Bundle::writeFrame(const MonitorRecord &r)
{
    QJsonArray stages;
    for (const FrameStage &s : r.stages)
        stages.append(QJsonObject{ { "name", qs(s.name) }, { "ms", double(s.ms) } });

    QJsonArray passes;
    unsigned passDraws = 0;
    for (const FramePass &p : r.passes) {
        passDraws += p.draws;
        QJsonObject o{
            { "workspace", qs(p.workspace) },
            { "node", qs(p.node) },
            { "pass", qs(p.pass) },
            { "bucket", QLatin1String(bucketName(p.bucket)) },
            { "draws", int(p.draws) },
            { "batches", int(p.batches) },
            { "instances", int(p.instances) },
            { "triangles", double(p.triangles) },
            { "cpuMs", double(p.cpuMs) },
            // A pass that never reported its end (a workspace boundary closed
            // it): its times and counts are UNKNOWN, not zero, and seeing one
            // is itself the finding (Monitor.h FramePass::orphaned).
            { "orphaned", p.orphaned },
            // NEGATIVE means NOT MEASURED, in both of these, and it is written
            // as the negative number rather than dropped: "no GPU timing" and
            // "0 ms on the GPU" are different facts (Types.h).
            { "shadowMs", double(p.shadowMs) },
            { "gpuMs", double(p.gpuMs) },
            // A top-level row (its gpuMs adds to the frame's) and a GI reader (ENGINE-UPGRADE-ASYNC-3:
            // the frame's first and last bound the async compute window).
            { "top", p.topLevel },
            { "readsGi", p.readsGi },
        };
        if (p.shadowMapIdx != FramePass::kNoShadowMap) o.insert("shadowMap", int(p.shadowMapIdx));
        passes.append(o);
    }

    QJsonArray work;
    for (const CacheWork &w : r.cacheWork) {
        work.append(QJsonObject{
            { "cache", QLatin1String(cacheName(w.cache)) },
            { "reason", QLatin1String(reasonName(w.reason)) },
            { "id", double(w.id) },
            { "detail", qs(w.detail) },
            { "units", int(w.units) },
            { "ms", double(w.ms) },
            // NEGATIVE = not measured, the same contract the passes carry. A
            // GI dispatch is the only GPU time in a capture that is NOT in a
            // pass (Monitor.h CacheWork::gpuMs), so this is where it shows.
            { "gpuMs", double(w.gpuMs) },
        });
    }

    // THE REPLAYED-FRAME MARKER (Monitor.h, FramePass). A frame that executed
    // passes and whose passes counted NO draws at all. Ogre replays a cached
    // command buffer when a render queue has not changed and only feeds its
    // metrics on the build path, which is the known reason a complete picture
    // can count zero — and lane MON-P1a measured a second, configuration-
    // dependent under-count it deliberately did not guess at. So this flag says
    // exactly one thing, and the bundle's readers must take it that way: THE
    // RENDERER COUNTED NOTHING IN THIS FRAME'S PASSES. It never means "nothing
    // was drawn", and `metricsRecording` below says whether the counters were
    // even live.
    const bool replayed = !r.passes.empty() && r.draws == 0;

    QJsonObject o{
        { "frame", double(r.frame) },
        // the hand-over's serial (ENGINE-UPGRADE-U3): the host's stages in this record rode the hand-over it names
        { "serial", double(r.serial) },
        { "tMs", r.startMs },
        { "totalMs", double(r.totalMs) },
        { "cause", QLatin1String(causeName(r.cause)) },
        { "onscreen", r.onscreen },
        { "replayed", replayed },
        { "scenesUpdated", int(r.scenesUpdated) },
        { "inputMoved", int(r.inputMoved) },
        { "inputGesture", r.inputGesture },
        { "inputFieldsApplied", int(r.inputFieldsApplied) },
        { "draws", int(r.draws) },
        { "batches", int(r.batches) },
        { "instances", int(r.instances) },
        { "triangles", double(r.triangles) },
        { "passDraws", int(passDraws) },
        // PHOTON: cascade re-voxelisations in this frame. The scheduler's whole
        // contract is "at most one", so it is a first-class frame counter and
        // not something a reader has to reconstruct from the cacheWork rows.
        { "cascadeRebuilds", int(r.cascadeRebuilds) },
        { "shadowPasses", int(r.shadowPasses) },
        { "shadowPassesReflect", int(r.shadowPassesReflect) },
        { "shadowPassesProbe", int(r.shadowPassesProbe) },
        { "planarRenders", int(r.planarRenders) },
        { "shaderCompiles", int(r.shaderCompiles) },
        // the process's failed program loads so far (above 0: a dead shader in the running app, URGENT #83)
        { "shaderCompileErrors", double(r.shaderCompileErrors) },
        // the scenes this frame drew whose frame was INCOMPLETE (a placeholder, a pending skip, a reader waiting on its
        // build, a texture loading) and their longest incomplete run: a scene that never completes never rests
        { "incompleteScenes", int(r.incompleteScenes) },
        { "incompleteFramesMax", double(r.incompleteFramesMax) },
        // Was the render system COUNTING while this frame rendered? Recording
        // is off in Ogre until something asks for renderStats(), and a frame
        // rendered with it off reports zeros for every geometry counter.
        { "metricsRecording", r.metricsRecording },
        // Passes closed by a workspace boundary rather than by their own end
        // callback: non-zero means THIS FRAME'S PASS TREE IS INCOMPLETE.
        { "orphanedPasses", int(r.orphanedPasses) },
        { "textureWaitMs", double(r.textureWaitMs) },
        { "gpuMs", double(r.gpuMs) },
        // The frame's own GPU span, the GPU's wait for submissions inside it, and the
        // GPU work no row accounts for (lane TEST-1, F5).
        { "frameGpuMs", double(r.frameGpuMs) },
        { "gpuIdleMs", double(r.gpuIdleMs) },
        { "unattributedGpuMs", double(r.unattributedGpuMs) },
        { "overheadMs", double(r.overheadMs) },
        { "gpuMarksDropped", int(r.gpuMarksDropped) },
        { "stages", stages },
        { "passes", passes },
        { "cacheWork", work },
    };
    // THE FRAME-COUNTED WINDOW IS CLOSED AT THE WRITER (PERF-CAPTURE-SCRIPT-1),
    // not only at the drain: the engine's holding queue hands its tail back
    // AFTER the monitor goes off (finish() pops it after the stop for exactly that
    // reason), so a budget enforced only by "stop when the count is reached"
    // would still let the tail past it. A record over the budget is NOT a
    // truncation — nothing was cut, the window simply ended — so it is not
    // counted in mFramesCut either.
    if (mFrameLimit > 0 && mFrameCount >= mFrameLimit) return;
    if (append(mFrames, mFrameBytes, mCap / 2, line(o))) ++mFrameCount;
    else ++mFramesCut;
    if (mWantTrace) traceFrame(r);
}

void FrameMonitor::Bundle::writeEvent(const MonitorEvent &e)
{
    QJsonObject o{
        { "kind", QLatin1String(eventName(e.kind)) },
        { "frame", double(e.frame) },
        { "tMs", e.startMs },
        { "ms", double(e.ms) },
        { "reason", QLatin1String(reasonName(e.reason)) },
        { "label", qs(e.label) },
        { "detail", qs(e.detail) },
        { "value", double(e.value) },
    };
    if (append(mEvents, mEventBytes, mCap / 10, line(o))) ++mEventCount;
    else ++mEventsCut;
    if (mWantTrace) traceEvent(e);
}

void FrameMonitor::Bundle::traceMeta()
{
    const QJsonArray meta{
        QJsonObject{ { "name", "process_name" }, { "ph", "M" }, { "pid", 1 }, { "tid", 0 },
                     { "args", QJsonObject{ { "name", "Jahshaka" } } } },
        QJsonObject{ { "name", "thread_name" }, { "ph", "M" }, { "pid", 1 }, { "tid", 1 },
                     { "args", QJsonObject{ { "name", "frame" } } } },
        QJsonObject{ { "name", "thread_name" }, { "ph", "M" }, { "pid", 1 }, { "tid", 2 },
                     { "args", QJsonObject{ { "name", "stages" } } } },
        QJsonObject{ { "name", "thread_name" }, { "ph", "M" }, { "pid", 1 }, { "tid", 3 },
                     { "args", QJsonObject{ { "name", "passes" } } } },
        QJsonObject{ { "name", "thread_name" }, { "ph", "M" }, { "pid", 1 }, { "tid", 4 },
                     { "args", QJsonObject{ { "name", "events" } } } },
    };
    for (const QJsonValue &v : meta) {
        QByteArray data = (mTraceFirst ? QByteArray() : QByteArray(",\n"))
                          + QJsonDocument(v.toObject()).toJson(QJsonDocument::Compact);
        if (append(mTrace, mTraceBytes, mCap * 35 / 100, data)) mTraceFirst = false;
    }
}

void FrameMonitor::Bundle::traceFrame(const MonitorRecord &r)
{
    // A RECONSTRUCTION, and it says so here: the records carry EXCLUSIVE
    // milliseconds per stage and per pass, not timestamps, so the timeline lays
    // them end to end. Durations and order are real; the start time of a stage
    // inside its frame is not, and no analysis should read one as a timestamp.
    //
    // TWO TRACKS, EACH NON-OVERLAPPING. A trace's "X" events on one thread must
    // nest, never overlap, so each strip starts where the previous frame's
    // strip ended if laying it at the frame's own start would collide. The
    // stage strip also begins BEFORE the frame: a frame record's first stages
    // are the GAP since the previous tick, which happened before the frame
    // opened.
    const double frameUs = r.startMs * 1000.0;
    double gapUs = 0.0;
    for (const FrameStage &s : r.stages)
        if (s.name.rfind("gap.", 0) == 0) gapUs += double(s.ms) * 1000.0;
    QByteArray out;
    // ONE GUARD for every entry this function writes: the separator is emitted
    // only when something precedes it. An unconditional ",\n" on any single
    // entry writes `[\n,\n{...}` — invalid JSON — whenever everything before it
    // was refused by the cap (review item, lane MON-P1b).
    auto emitObj = [&](const QJsonObject &o) {
        out += (mTraceFirst && out.isEmpty() ? QByteArray() : QByteArray(",\n"))
               + QJsonDocument(o).toJson(QJsonDocument::Compact);
    };
    auto emitX = [&](int tid, const QString &name, double tsUs, double durUs,
                     const QJsonObject &args) {
        QJsonObject o{ { "name", name }, { "ph", "X" }, { "pid", 1 }, { "tid", tid },
                       { "ts", tsUs }, { "dur", durUs } };
        if (!args.isEmpty()) o.insert("args", args);
        emitObj(o);
    };

    emitX(1, QStringLiteral("frame %1 (%2)").arg(r.frame).arg(QLatin1String(causeName(r.cause))),
          frameUs, double(r.totalMs) * 1000.0,
          QJsonObject{ { "draws", int(r.draws) }, { "onscreen", r.onscreen },
                       { "gpuMs", double(r.gpuMs) } });
    double cursor = qMax(frameUs - gapUs, mStageCursorUs);
    for (const FrameStage &s : r.stages) {
        const double dur = qMax(0.0, double(s.ms) * 1000.0);
        emitX(2, qs(s.name), cursor, dur, QJsonObject{});
        cursor += dur;
    }
    mStageCursorUs = cursor;
    cursor = qMax(frameUs, mPassCursorUs);
    for (const FramePass &p : r.passes) {
        const double dur = qMax(0.0, double(p.cpuMs) * 1000.0);
        emitX(3, QStringLiteral("%1/%2").arg(qs(p.node), qs(p.pass)), cursor, dur,
              QJsonObject{ { "workspace", qs(p.workspace) },
                           { "bucket", QLatin1String(bucketName(p.bucket)) },
                           { "draws", int(p.draws) }, { "gpuMs", double(p.gpuMs) } });
        cursor += dur;
    }
    mPassCursorUs = cursor;
    // Counter tracks — what a timeline is actually read for.
    QJsonObject counters{ { "draws", int(r.draws) },
                          { "shadowPasses", int(r.shadowPasses + r.shadowPassesReflect
                                                 + r.shadowPassesProbe) } };
    emitObj(QJsonObject{ { "name", "counters" }, { "ph", "C" }, { "pid", 1 },
                         { "tid", 0 }, { "ts", frameUs }, { "args", counters } });

    if (append(mTrace, mTraceBytes, mCap * 35 / 100, out)) mTraceFirst = false;
    else ++mTraceCut;
}

void FrameMonitor::Bundle::traceEvent(const MonitorEvent &e)
{
    const QString name = QStringLiteral("%1 %2").arg(QLatin1String(eventName(e.kind)),
                                                     qs(e.label)).trimmed();
    const QJsonObject args{ { "reason", QLatin1String(reasonName(e.reason)) },
                            { "detail", qs(e.detail) },
                            { "value", double(e.value) } };
    const double ts = e.startMs * 1000.0;
    QByteArray data;
    auto emitObj = [&](const QJsonObject &o) {
        data += (mTraceFirst && data.isEmpty() ? QByteArray() : QByteArray(",\n"))
                + QJsonDocument(o).toJson(QJsonDocument::Compact);
    };
    if (e.ms >= 0.0f) {
        // AN ASYNC SPAN (ph b/e), not a complete "X" event, because these
        // OVERLAP by nature: the start toast lives for 1.65 s while GI
        // rebuilds, texture loads and UI gaps happen inside it, and overlapping
        // X events on one track are ill-formed in the Trace Event Format.
        const int id = ++mAsyncId;
        emitObj(QJsonObject{ { "name", name }, { "ph", "b" }, { "cat", "event" },
                             { "id", id }, { "pid", 1 }, { "tid", 4 },
                             { "ts", ts }, { "args", args } });
        emitObj(QJsonObject{ { "name", name }, { "ph", "e" }, { "cat", "event" },
                             { "id", id }, { "pid", 1 }, { "tid", 4 },
                             { "ts", ts + double(e.ms) * 1000.0 } });
    } else {
        emitObj(QJsonObject{ { "name", name }, { "ph", "i" }, { "s", "g" },
                             { "pid", 1 }, { "tid", 4 }, { "ts", ts },
                             { "args", args } });
    }
    if (append(mTrace, mTraceBytes, mCap * 35 / 100, data)) mTraceFirst = false;
    else ++mTraceCut;
}

void FrameMonitor::Bundle::writeSnapshot(const EngineSnapshot &s, const QString &file)
{
    // PHOTON's chain, built before the object literal below because a
    // QJsonArray cannot be built inside one.
    QJsonArray cascades;
    for (const auto &c : s.gi.cascades)
        cascades.append(QJsonObject{
            { "halfSize", double(c.halfSize) },
            { "resolution", c.resolution },
            { "cell", double(c.cell) },
            { "step", double(c.step) },
            { "centre", vec3(c.centre) },
            { "rebuilds", double(c.rebuilds) },
            { "pending", c.pending },
            { "items", c.items },
            { "attached", int(c.attached) },
            { "lastCpuMs", double(c.lastCpuMs) } });
    QJsonObject o{
        { "live", s.live },
        { "label", qs(s.label) },
        { "scene", qs(s.scene) },
        { "frame", double(s.frame) },
        { "atMs", s.atMs },
        { "device", QJsonObject{
            { "renderSystem", qs(s.device.renderSystem) },
            { "vendor", qs(s.device.vendor) },
            { "deviceName", qs(s.device.deviceName) },
            { "driverVersion", qs(s.device.driverVersion) },
            { "apiVersion", qs(s.device.apiVersion) } } },
        { "giParams", QJsonObject{
            { "mode", QLatin1String(giModeName(s.giParams.mode)) },
            { "quality", QLatin1String(giQualityName(s.giParams.quality)) },
            { "bounces", s.giParams.bounces },
            { "updateBudget", s.giParams.updateBudget },
            { "ddgi", QLatin1String(toggleName(s.giParams.ddgi)) } } },
        { "gi", QJsonObject{
            { "mode", QLatin1String(giModeName(s.gi.mode)) },
            { "vctBound", s.gi.vctBound },
            { "boundsMin", vec3(s.gi.boundsMin) },
            { "boundsMax", vec3(s.gi.boundsMax) },
            { "voxelMetres", double(s.gi.voxelMetres) },
            { "reusedLastRefresh", s.gi.reusedLastRefresh },
            { "ifdBound", s.gi.ifdBound },
            { "ifdProbes", s.gi.ifdProbes },
            { "ifdOwedRestarts", int(s.gi.ifdOwedRestarts) },
            { "ifdOwedRefines", int(s.gi.ifdOwedRefines) },
            { "giAtRest", s.gi.giAtRest },
            // THE CACHE'S OWN HISTORY (audit D6). The snapshot described what
            // the GI arm IS and never what it has been DOING, so a bundle could
            // not answer the one question the cache policy exists for: how much
            // work did this scene's GI do, and why. All additive keys — the
            // snapshot is an object and `machine.json`'s format does not move.
            { "rebuilds", double(s.gi.rebuilds) },
            { "giScans", double(s.gi.giScans) },
            { "giScanMicros", double(s.gi.giScanMicros) },
            { "giAabbReads", double(s.gi.giAabbReads) },
            { "probeGateCrossings", double(s.gi.probeGateCrossings) },
            // ...and the Photon chain as BUILT (empty in the single-volume arm).
            { "cascades", cascades },
            // "the chain is wanted but no view has tracked a camera yet" — an
            // empty `cascades` with this false means something failed instead.
            { "cascadesAwaitingCamera", s.gi.cascadesAwaitingCamera },
            { "cascadeFullRebuilds", double(s.gi.cascadeFullRebuilds) },
            { "cascadeDeferrals", double(s.gi.cascadeDeferrals) },
            { "cascadeDirtyMajority", double(s.gi.cascadeDirtyMajority) },
            // THE SURFACE CACHE (SURFACE-CACHE phase 2), as two rows: what the
            // last frame SPENT on captures, and what the atlas is HOLDING. The
            // capture runs inside the frame — the monitor attaches its
            // listeners at the frame's head, so between-frame work is timed by
            // nobody — and its workspace is in `monitorWorkspaces`, so the
            // per-pass CPU and GPU milliseconds cover it beside these counters.
            { "cardsCapture", QJsonObject{
                { "capturesLastFrame", int(s.gi.cards.capturesLastFrame) },
                { "texelsLastFrame", int(s.gi.cards.texelsLastFrame) },
                { "budgetTexels", int(s.gi.cards.budgetTexels) },
                { "queue", int(s.gi.cards.queueLength) },
                { "cpuMs", double(s.gi.cards.captureMs) },
                { "captures", double(s.gi.cards.captures) },
                { "invalidTransform", double(s.gi.cards.invalidTransform) },
                { "invalidMaterial", double(s.gi.cards.invalidMaterial) },
                { "invalidSun", double(s.gi.cards.invalidSun) } } },
            { "cardsResident", QJsonObject{
                { "built", s.gi.cards.built },
                { "pages", int(s.gi.cards.pages) },
                { "pagesUsed", int(s.gi.cards.pagesUsed) },
                { "pageSize", int(s.gi.cards.pageSize) },
                { "instances", int(s.gi.cards.instancesResident) },
                { "cards", int(s.gi.cards.cardsResident) },
                { "admitted", double(s.gi.cards.admitted) },
                { "evicted", double(s.gi.cards.evicted) },
                { "compactionMoves", double(s.gi.cards.compactionMoves) },
                { "bytesPerTexel", int(s.gi.cards.bytesPerTexel) },
                { "megabytes", double(s.gi.cards.bytes) / (1024.0 * 1024.0) },
                { "emissiveFormat", qs(s.gi.cards.emissiveFormat) } } },
            // ...THE STILL WORLD'S SUN TERM (ATOM-S3-CARDCAP): the traced cards,
            // texels and GPU milliseconds, the stale cards past the budget, and the
            // still casters' re-traces...
            { "cardsStill", QJsonObject{
                { "tracedLastFrame", int(s.gi.cards.stillTracedLastFrame) },
                { "texelsLastFrame", int(s.gi.cards.stillTexelsLastFrame) },
                { "pending", int(s.gi.cards.stillPending) },
                { "traces", double(s.gi.cards.stillTraces) },
                { "casterRetraces", double(s.gi.cards.casterRetraces) },
                { "traceGpuMs", double(s.gi.cards.stillGpuMs) } } },
            // ...and THE MOVERS' SHADOW ON THEM (PHOTON-CARDS-4): the traced
            // term's cards, texels and GPU milliseconds (with the relight's) and
            // the cards past the budget.
            { "cardsMovers", QJsonObject{
                { "movers", int(s.gi.cards.moverCasters) },
                { "tracedLastFrame", int(s.gi.cards.moverTracedLastFrame) },
                { "texelsLastFrame", int(s.gi.cards.moverTexelsLastFrame) },
                { "pending", int(s.gi.cards.moverPending) },
                { "pendingAgeFrames", int(s.gi.cards.moverPendingAge) },
                { "traces", double(s.gi.cards.moverTraces) },
                { "retired", double(s.gi.cards.moverRetired) },
                { "traceGpuMs", double(s.gi.cards.moverGpuMs) },
                { "relightGpuMs", double(s.gi.cards.relightGpuMs) } } } } },
        { "shaderCache", QJsonObject{
            { "enabled", s.shaderCache.enabled },
            { "dir", qs(s.shaderCache.dir) },
            { "fingerprint", qs(s.shaderCache.fingerprint) },
            { "sizeBytes", double(s.shaderCache.sizeBytes) },
            { "files", int(s.shaderCache.files) },
            { "pipelineCacheLoaded", s.shaderCache.pipelineCacheLoaded },
            { "pipelineCacheReason", qs(s.shaderCache.pipelineCacheReason) },
            { "microcodeEntries", int(s.shaderCache.microcodeEntries) },
            { "compiledThisRun", int(s.shaderCache.compiledThisRun) },
            { "loadedThisRun", int(s.shaderCache.loadedThisRun) } } },
        { "objects", QJsonObject{
            { "views", int(s.objects.views) },
            { "enabledViews", int(s.objects.enabledViews) },
            { "scenes", int(s.objects.scenes) },
            { "updatedScenes", int(s.objects.updatedScenes) },
            { "nodes", int(s.objects.nodes) },
            { "meshes", int(s.objects.meshes) },
            { "materials", int(s.objects.materials) },
            { "textures", int(s.objects.textures) },
            { "datablocks", int(s.objects.datablocks) } } },
        { "memory", QJsonObject{
            { "gpuPoolCapacityBytes", double(s.memory.gpuPoolCapacityBytes) },
            { "gpuPoolFreeBytes", double(s.memory.gpuPoolFreeBytes) },
            { "gpuPools", int(s.memory.gpuPools) },
            { "gpuPoolsIncludeTextures", s.memory.gpuPoolsIncludeTextures },
            { "sceneManagers", int(s.memory.sceneManagers) },
            { "simdNodes", int(s.memory.simdNodes) },
            { "simdObjects", int(s.memory.simdObjects) },
            { "residentBytes", double(s.memory.residentBytes) } } },
        { "threading", QJsonObject{
            { "multithreadedShaderCompilation", s.threading.multithreadedShaderCompilation },
            { "shaderThreadingMode", int(s.threading.shaderThreadingMode) },
            { "hlmsThreads", int(s.threading.hlmsThreads) } } },
        { "mobility", QJsonObject{
            { "movableItems", double(s.mobility.movableItems) },
            { "movableLights", double(s.mobility.movableLights) },
            { "movableNodes", double(s.mobility.movableNodes) } } },
        { "render", QJsonObject{
            { "metricsRecording", s.render.metricsRecording },
            { "fps", s.render.fps },
            { "frameMs", s.render.frameMs },
            { "p95Ms", s.render.p95Ms },
            { "p99Ms", s.render.p99Ms },
            { "draws", double(s.render.draws) },
            { "batches", double(s.render.batches) },
            { "triangles", double(s.render.triangles) },
            { "instances", double(s.render.instances) },
            { "forwardPlusLights", int(s.render.forwardPlusLights) },
            { "forwardPlusBudget", int(s.render.forwardPlusBudget) },
            { "forwardPlusOverBudget", int(s.render.forwardPlusOverBudget) },
            { "incompletePsoRequests", int(s.render.incompletePsoRequests) } } },
        { "textures", QJsonObject{
            { "doneStreaming", s.texturesDoneStreaming },
            { "pending", int(s.texturesPending) } } },
    };

    QJsonObject shadow{
        { "live", s.shadow.live },
        { "resolution", int(s.shadow.resolution) },
        { "maps", int(s.shadow.maps) },
        { "pssmSplits", int(s.shadow.pssmSplits) },
        { "focusedMaps", int(s.shadow.focusedMaps) },
        { "lightSlots", int(s.shadow.lightSlots) },
        { "casters", int(s.shadow.casters) },
        { "budget", int(s.shadow.budget) },
        { "requestedBudget", int(s.shadow.requestedBudget) },
        { "atlasWidth", int(s.shadow.atlasWidth) },
        { "atlasHeight", int(s.shadow.atlasHeight) },
        { "atlasBytes", double(s.shadow.atlasBytes) },
        { "reflectAtlasBytes", double(s.shadow.reflectAtlasBytes) },
        { "probeAtlasBytes", double(s.shadow.probeAtlasBytes) },
        { "shadowPassesLastFrame", int(s.shadow.shadowPassesLastFrame) },
        { "cachedMapRendersLastFrame", int(s.shadow.cachedMapRendersLastFrame) },
        { "reflectPassesLastFrame", int(s.shadow.reflectPassesLastFrame) },
        { "probePassesLastFrame", int(s.shadow.probePassesLastFrame) },
        { "cachedInstances", int(s.shadow.cachedInstances) },
        { "uncachedInstances", int(s.shadow.uncachedInstances) },
        { "viewCached", s.shadow.viewCached },
        { "mapsDirtiedLastFrame", int(s.shadow.mapsDirtiedLastFrame) },
    };
    QJsonArray mapped;
    for (const ShadowMapInfo &m : s.shadow.mapped)
        mapped.append(QJsonObject{ { "slot", int(m.slot) }, { "node", double(m.node) },
                                   { "cached", m.isCached }, { "dirty", m.dirty },
                                   { "pssm", m.pssm },
                                   { "passesLastFrame", int(m.passesLastFrame) } });
    shadow.insert("mapped", mapped);
    QJsonArray unmapped;
    for (NodeId n : s.shadow.unmapped) unmapped.append(double(n));
    shadow.insert("unmapped", unmapped);
    o.insert("shadow", shadow);

    QJsonArray datablocks;
    for (const auto &kv : s.hlmsDatablocks)
        datablocks.append(QJsonObject{ { "block", qs(kv.first) }, { "count", int(kv.second) } });
    o.insert("hlmsDatablocks", datablocks);

    QJsonArray workers;
    for (const auto &kv : s.threading.sceneWorkerThreads)
        workers.append(QJsonObject{ { "scene", qs(kv.first) }, { "threads", int(kv.second) } });
    o.insert("sceneWorkerThreads", workers);

    QJsonArray textures;
    for (const TextureMemoryEntry &t : s.textures)
        textures.append(QJsonObject{ { "name", qs(t.name) }, { "resource", qs(t.resource) },
                                     { "width", int(t.width) }, { "height", int(t.height) },
                                     { "slices", int(t.slices) }, { "mipmaps", int(t.mipmaps) },
                                     { "msaa", int(t.msaa) }, { "format", qs(t.format) },
                                     { "bytes", double(t.bytes) },
                                     { "renderTarget", t.renderTarget }, { "uav", t.uav },
                                     { "manual", t.manual }, { "pooled", t.pooled },
                                     { "residency", qs(t.residency) } });
    o.insert("textureMemory", textures);
    // The list is capped (largest first) so a bundle is not dominated by it —
    // and it says how many there really were and how many were dropped, so a
    // reader is never silently handed a partial list.
    o.insert("textureCount", int(s.textureCount));
    o.insert("texturesTruncated", int(s.texturesTruncated));

    QJsonArray lights;
    for (const SnapshotLight &l : s.lights) {
        QJsonObject lo{ { "node", double(l.node) },
                        { "type", QLatin1String(lightTypeName(l.type)) },
                        { "castShadow", l.castShadow }, { "cached", l.cached },
                        { "dirty", l.dirty }, { "range", double(l.range) },
                        { "intensity", double(l.intensity) }, { "position", vec3(l.position) } };
        if (l.shadowSlot != 0xFFFFFFFFu) lo.insert("shadowSlot", int(l.shadowSlot));
        lights.append(lo);
    }
    o.insert("lights", lights);

    // THE COMPOSITOR GRAPH — the one thing in a snapshot nothing else in the
    // app can see, and the line a capture is usually read for (which workspace
    // renders which scene, and which shadow node each scene pass recalculates).
    QJsonArray workspaces;
    for (const CompositorWorkspaceInfo &w : s.workspaces) {
        QJsonArray nodes;
        for (const CompositorNodeInfo &n : w.nodes) {
            QJsonArray passes;
            for (const CompositorPassInfo &p : n.passes) {
                QJsonObject po{ { "type", qs(p.type) }, { "profilingId", qs(p.profilingId) },
                                { "camera", qs(p.camera) }, { "shadowNode", qs(p.shadowNode) },
                                { "numInitialPasses", int(p.numInitialPasses) } };
                if (p.shadowMapIdx != FramePass::kNoShadowMap)
                    po.insert("shadowMap", int(p.shadowMapIdx));
                passes.append(po);
            }
            nodes.append(QJsonObject{ { "name", qs(n.name) }, { "passes", passes } });
        }
        workspaces.append(QJsonObject{ { "name", qs(w.name) }, { "owner", qs(w.owner) },
                                       { "scene", qs(w.scene) }, { "enabled", w.enabled },
                                       { "width", int(w.width) }, { "height", int(w.height) },
                                       { "listeners", int(w.listeners) },
                                       { "nodes", nodes } });
    }
    o.insert("workspaces", workspaces);
    if (mSnapshots.isEmpty()) mWorkspacesAtStart = unsigned(s.workspaces.size());

    QFile f(QDir(mDir).filePath(file));
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        // PRETTY here, unlike the jsonl streams: a snapshot is read by a human
        // (and diffed between start and end) far more often than parsed.
        f.write(QJsonDocument(o).toJson(QJsonDocument::Indented));
        f.close();
        mSnapshots << file;
    }
}

void FrameMonitor::Bundle::writeOgreLogWindow()
{
    // THE WINDOW, not the file: the bytes the engine's log grew by while the
    // capture ran. Recording the start offset is what makes this exact — a
    // timestamp filter would depend on the log's format, which is Ogre's.
    QFile out(QDir(mDir).filePath(QStringLiteral("ogre.log")));
    if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate)) return;
    const qint64 cap = mCap / 20;
    if (mOgreLog.isEmpty() || mOgreLogStart < 0) {
        out.write("(no ogre log for this run)\n");
        out.close();
        return;
    }
    QFile in(mOgreLog);
    if (!in.open(QIODevice::ReadOnly)) {
        out.write("(the ogre log could not be read)\n");
        out.close();
        return;
    }
    in.seek(qMin(mOgreLogStart, in.size()));
    const QByteArray window = in.readAll();
    if (window.size() > cap) {
        // KEEP THE TAIL: the end of a capture's log window is where the thing
        // the owner pressed the key for usually is.
        out.write("(truncated: the head of this window was cut to fit the bundle's cap)\n");
        out.write(window.right(cap));
        mOgreBytes = cap;
        mOgreCut = true;
    } else if (window.isEmpty()) {
        // AN EMPTY WINDOW IS AN ANSWER — the engine logged nothing while the
        // capture ran — and a zero-byte file that does not say so reads like a
        // writer that failed.
        out.write("(the engine logged nothing during this capture's window)\n");
    } else {
        out.write(window);
        mOgreBytes = window.size();
    }
    out.close();
}

void FrameMonitor::Bundle::writeMachine(bool early)
{
    QJsonObject machine;
    // THE SESSION HEADER, whole: version, build id, build type, Qt, platform,
    // command line, data root, the log paths — plus every provider group the
    // app registered (the GPU block, the shader cache). One call, and it cannot
    // drift from what the session log says about the same run.
    QJsonObject session;
    for (const SessionHeader::Row &row : SessionHeader::allRows())
        session.insert(row.first, row.second);
    machine.insert("session", session);

    machine.insert("studioCommit", QStringLiteral(GIT_COMMIT_HASH));
    machine.insert("studioCommitDate", QStringLiteral(GIT_COMMIT_DATE));
    machine.insert("irisglCommit", QStringLiteral(IRISGL_COMMIT_HASH));
    // The ogre-next submodule's commit — since the fork (2026-09-22) that single
    // sha IS every engine change in this build. The `ogrePatchStack` array that
    // used to list 88 patch filenames beside it is deleted with the stack.
    machine.insert("ogrePin", QStringLiteral(OGRE_PIN_HASH));
#ifdef QT_DEBUG
    machine.insert("buildType", QStringLiteral("Debug"));
#else
    machine.insert("buildType", QStringLiteral("Release"));
#endif
#if defined(__SANITIZE_ADDRESS__)
    machine.insert("asan", true);
#elif defined(__has_feature)
#  if __has_feature(address_sanitizer)
    machine.insert("asan", true);
#  else
    machine.insert("asan", false);
#  endif
#else
    machine.insert("asan", false);
#endif

    // The display the owner was actually looking at, and how the loop was paced.
    QJsonObject display;
    if (auto *gui = qobject_cast<QGuiApplication *>(QCoreApplication::instance())) {
        if (QScreen *s = gui->primaryScreen()) {
            display.insert("name", s->name());
            display.insert("width", s->geometry().width());
            display.insert("height", s->geometry().height());
            display.insert("refreshHz", s->refreshRate());
            display.insert("devicePixelRatio", s->devicePixelRatio());
        }
        display.insert("screens", gui->screens().size());
    }
    machine.insert("display", display);
    if (EngineRenderDriver *d = EngineHost::instance().driver()) {
        machine.insert("pacing", QJsonObject{
            { "mode", framepacing::modeName(d->pacingMode()) },
            { "intervalMs", d->intervalMs() },
            { "refreshHz", d->refreshHz() },
            { "running", d->isRunning() } });
    }

    QJsonObject capture{
        { "label", mLabel },
        { "requestedSeconds", mRequested },
        { "plannedSeconds", mPlannedSeconds },
        // THE FRAME-COUNTED WINDOW (PERF-CAPTURE-SCRIPT-1): 0 on a timed
        // capture, so a reader can tell which of the two windows this bundle
        // was taken under without guessing from the numbers.
        { "requestedFrames", double(mRequestedFrames) },
        { "plannedFrames", double(mRequestedFrames) },
        { "actualSeconds", double(mWall.elapsed()) / 1000.0 },
        { "stoppedEarly", early },
        { "framesWritten", double(mFrameCount) },
        { "eventsWritten", double(mEventCount) },
        // THE CAPTURE'S OWN TIMESTAMP IS WHEN IT STARTED, not when it was
        // written: this block is composed at the stop, and reading the clock
        // here dated every bundle by its end (review item, lane MON-P1b).
        { "startedAt", mStartedAt.toString(Qt::ISODate) },
        { "snapshots", QJsonArray::fromStringList(mSnapshots) },
        { "workspacesAtStart", int(mWorkspacesAtStart) },
        // DOES THIS BUNDLE HAVE A TIMELINE? (lane ENGINE-7 item 3.) trace.json
        // is opt-in — `perf.capture({trace:true})` — because writing it is the
        // most expensive thing a capture does on the UI thread (0.54-0.60 ms
        // of the monitor's 1.11-1.14 ms per frame on an 8,404-node scene) and
        // it reconstructs what frames.jsonl already holds. A reader must be
        // able to tell "no timeline was asked for" from "the timeline is
        // missing", so the bundle says which.
        { "trace", mWantTrace },
    };
    machine.insert("capture", capture);

    // THE HONEST CAP (the brief's word): what the limit cut, per file, by name.
    // Zeroes everywhere mean the bundle is complete, and that is a statement
    // the bundle makes about itself rather than one a reader has to infer from
    // file sizes.
    machine.insert("truncation", QJsonObject{
        { "capBytes", double(mCap) },
        { "bytesWritten", double(bytes()) },
        { "frameRecordsDropped", double(mFramesCut) },
        { "eventRecordsDropped", double(mEventsCut) },
        { "traceRecordsDropped", double(mTraceCut) },
        { "ogreLogTruncated", mOgreCut },
        { "gpuMarksDropped", double(mGpuMarksDropped) },
        // THE ENGINE'S OWN LOSSES, which no file in the bundle could reveal:
        // frame records the ring overwrote before the host drained them, and
        // events past the engine's event-queue cap.
        { "engineFramesDropped", double(mEngineFramesDropped) },
        { "engineEventsDropped", double(mEngineEventsDropped) },
        // COMPLETE MEANS COMPLETE. Every way a record can be lost — the
        // writer's caps, the engine's ring, the engine's event queue, the GPU
        // query pool and the log window — is ANDed in here. A bundle must never
        // claim a completeness it cannot prove (review item, lane MON-P1b).
        { "complete", mFramesCut == 0 && mEventsCut == 0 && mTraceCut == 0 && !mOgreCut
                          && mGpuMarksDropped == 0
                          && mEngineFramesDropped == 0 && mEngineEventsDropped == 0 },
        { "note", QStringLiteral(
              "Per-file caps: frames.jsonl 50%, trace.json 35%, events.jsonl 10%, "
              "ogre.log 5% of capBytes. A dropped record is counted here and never "
              "half-written; ogre.log keeps its TAIL when it is cut.") },
    });

    QFile f(QDir(mDir).filePath(QStringLiteral("machine.json")));
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        f.write(QJsonDocument(machine).toJson(QJsonDocument::Indented));
        f.close();
    }
}

void FrameMonitor::Bundle::close(bool early)
{
    if (mTrace.isOpen()) {
        mTrace.write("\n]\n");
        mTrace.close();
    }
    mFrames.close();
    mEvents.close();
    writeOgreLogWindow();
    writeMachine(early);
}

// ---------------------------------------------------------------------------
// FrameMonitor — the capture state machine
// ---------------------------------------------------------------------------

FrameMonitor &FrameMonitor::instance()
{
    static FrameMonitor monitor;
    return monitor;
}

FrameMonitor::FrameMonitor() = default;
FrameMonitor::~FrameMonitor() = default;

std::shared_ptr<Engine> FrameMonitor::engine() const
{
    return EngineHost::instance().engine();
}

double FrameMonitor::defaultSeconds() { return 20.0; }

double FrameMonitor::preferredSeconds()
{
    if (auto *settings = SettingsManager::getDefaultManager())
        return qBound(1.0, settings->getValue(QStringLiteral("perf/captureSeconds"),
                                              defaultSeconds()).toDouble(), 600.0);
    return defaultSeconds();
}

void FrameMonitor::setPreferredSeconds(double seconds)
{
    if (auto *settings = SettingsManager::getDefaultManager())
        settings->setValue(QStringLiteral("perf/captureSeconds"),
                           qBound(1.0, seconds, 600.0));
}

QString FrameMonitor::captureRoot()
{
    // REAL DISK, never /tmp (the scratch law, CLAUDE.md): a capture is evidence
    // the lead reads later, and /tmp here is RAM.
    const QByteArray env = qgetenv("JAHSHAKA_PERF_ROOT");
    if (!env.isEmpty()) return QString::fromLocal8Bit(env);
    if (auto *settings = SettingsManager::getDefaultManager()) {
        const QString stored =
            settings->get(settingkeys::perfCaptureRoot).trimmed();
        if (!stored.isEmpty()) return stored;
    }
    // THE DEFAULT IS THIS RUN'S DATA DIRECTORY (CLEANUP-1 item 11). It used to
    // be a compiled-in `~/Developer/spikes/perf` — one developer's workspace
    // path, in shipping code, which on a user's machine is a folder that does
    // not exist and on a test rig is outside the run's own sandbox. It follows
    // `--data-root` / JAHSHAKA_DATA_ROOT like the library, the asset store and
    // the shader cache do, so a hermetic run's captures land inside its
    // scratch. The developer path is still one line of Preferences (or
    // $JAHSHAKA_PERF_ROOT) away.
    return QDir(AppPaths::dataRoot()).filePath(QStringLiteral("perf"));
}

double FrameMonitor::defaultKeepDays() { return settingkeys::perfKeepDays.fallback; }
qint64 FrameMonitor::defaultKeepBytes() { return settingkeys::perfKeepBytes.fallback; }

// THE SWEEP (item 11). Captures used to accumulate forever in a directory
// nothing ever looked at — a 20 s bundle of a busy scene is tens of megabytes,
// and the owner is asked to press Ctrl+F4 whenever something feels wrong. Run
// once per capture START (never on the frame path), oldest first, and NEVER on
// a directory it did not write: only children that carry a machine.json are
// considered, so a mis-set root cannot take a user's folder with it.
int FrameMonitor::sweepOldBundles(const QString &rootPath, double keepDays, qint64 keepBytes)
{
    QDir root(rootPath);
    if (!root.exists()) return 0;
    struct Bundle { QString path; QDateTime when; qint64 bytes; };
    QVector<Bundle> bundles;
    const QFileInfoList children =
        root.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::NoSort);
    for (const QFileInfo &info : children) {
        const QString machine = QDir(info.absoluteFilePath()).filePath(QStringLiteral("machine.json"));
        if (!QFile::exists(machine)) continue;   // not ours: leave it entirely alone
        qint64 bytes = 0;
        const QFileInfoList files = QDir(info.absoluteFilePath())
                                        .entryInfoList(QDir::Files | QDir::NoDotAndDotDot);
        for (const QFileInfo &f : files) bytes += f.size();
        bundles.append({ info.absoluteFilePath(), QFileInfo(machine).lastModified(), bytes });
    }
    std::sort(bundles.begin(), bundles.end(),
              [](const Bundle &a, const Bundle &b) { return a.when > b.when; });   // newest first

    const QDateTime cutoff = QDateTime::currentDateTime().addSecs(qint64(-keepDays * 86400.0));
    qint64 running = 0;
    int removed = 0;
    for (int i = 0; i < bundles.size(); ++i) {
        running += bundles[i].bytes;
        // THE NEWEST BUNDLE IS NEVER SWEPT, whatever the rules say: the one the
        // owner just took is the one they are about to be asked for.
        const bool tooOld = i > 0 && bundles[i].when.isValid() && bundles[i].when < cutoff;
        const bool overCap = i > 0 && keepBytes > 0 && running > keepBytes;
        if (!tooOld && !overCap) continue;
        if (QDir(bundles[i].path).removeRecursively()) {
            ++removed;
            running -= bundles[i].bytes;
        }
    }
    if (removed)
        JAH_LOG(JahLog::perf, Display,
                QStringLiteral("[perf] swept %1 old capture bundle(s) from %2")
                    .arg(removed).arg(rootPath));
    return removed;
}

bool FrameMonitor::start(const Request &request, QString *error)
{
    auto fail = [error](const QString &why) {
        if (error) *error = why;
        return false;
    };
    if (mPhase == Phase::Recording) return fail(QStringLiteral("a capture is already running"));
    if (mPhase == Phase::Writing)   return fail(QStringLiteral("the previous capture is still being written"));
    auto eng = engine();
    if (!eng) return fail(QStringLiteral("no engine is running"));

    // THE TWO WINDOWS, and `frames` wins when both are given. A frame-counted
    // capture arms NO wall-clock timer at all: the point of it is that the
    // window does not end until the frames that were asked for have been drawn,
    // however long the loop that draws them takes (PERF-CAPTURE-SCRIPT-1).
    const unsigned long long frames = request.frames > 0
                                          ? qMin<unsigned long long>(request.frames, 1000000ull)
                                          : 0ull;
    const double seconds = frames > 0 ? 0.0
                           : request.seconds > 0.0 ? qBound(0.1, request.seconds, 600.0)
                                                   : preferredSeconds();

    // The START snapshot comes FIRST, because it is what names the bundle: the
    // engine knows which scene is on screen and the caller usually does not.
    // ONE REQUEST (FRAME-MONITOR-DOOR-1 stage 3): the snapshot walks Ogre, so it is asked between two frames on the
    // render thread — never read from the UI thread while a free frame draws. Once per capture, not on the tick path.
    EngineSnapshot startSnapshot;
    bool haveSnapshot = false;
    eng->request([&](jahshaka::engine::Engine &e) { haveSnapshot = e.captureSnapshot(startSnapshot, "start", nullptr); });
    QString label = request.label;
    if (label.isEmpty() && haveSnapshot) label = qs(startSnapshot.scene);
    if (slug(label).isEmpty()) label = QStringLiteral("scene");

    const QDir root(QDir::cleanPath(captureRoot()));
    // THE SWEEP, before this capture takes its own space (item 11). Once per
    // capture, never on the frame path, and only over directories that carry a
    // machine.json.
    {
        double keepDays = defaultKeepDays();
        qint64 keepBytes = defaultKeepBytes();
        if (auto *settings = SettingsManager::getDefaultManager()) {
            keepDays = qBound(0.0, settings->get(settingkeys::perfKeepDays), 3650.0);
            keepBytes = qMax(qint64(0), settings->get(settingkeys::perfKeepBytes));
        }
        sweepOldBundles(root.absolutePath(), keepDays, keepBytes);
    }
    QString dir = request.outDir;
    if (dir.isEmpty()) {
        const QDateTime now = QDateTime::currentDateTime();
        // MILLISECONDS in the name, because two scripted captures in the same
        // second used to land in the same directory and the second one
        // truncated the first (review item, lane MON-P1b). The uniqueness loop
        // below covers the rest.
        dir = root.filePath(QStringLiteral("%1-%2-%3")
                                .arg(now.toString(QStringLiteral("yyyyMMdd")),
                                     now.toString(QStringLiteral("HHmmsszzz")), slug(label)));
        for (int n = 2; QFile::exists(QDir(dir).filePath(QStringLiteral("machine.json")));
             ++n)
            dir = root.filePath(QStringLiteral("%1-%2-%3-%4")
                                    .arg(now.toString(QStringLiteral("yyyyMMdd")),
                                         now.toString(QStringLiteral("HHmmsszzz")),
                                         slug(label), QString::number(n)));
    } else {
        // A GIVEN PATH IS CONFINED TO THE CAPTURE ROOT. `out` reaches this from
        // a script AND from the MCP tool, and it creates directories and
        // TRUNCATES three files in whatever it is pointed at — a source tree, a
        // project, someone else's bundle (review item, lane MON-P1b). The root
        // itself is configurable (JAHSHAKA_PERF_ROOT, `perf/captureRoot`),
        // which is how a suite writes into its own scratch home.
        dir = QDir::cleanPath(QDir(dir).isAbsolute() ? dir : root.filePath(dir));
        const QString rootPath = root.absolutePath();
        if (!(dir == rootPath || dir.startsWith(rootPath + QLatin1Char('/'))))
            return fail(QStringLiteral("'out' must be inside the capture root (%1): %2")
                            .arg(rootPath, dir));
    }
    // NEVER OVERWRITE A BUNDLE. The three streams open with Truncate, so
    // pointing a capture at an existing bundle destroyed it silently.
    if (QFile::exists(QDir(dir).filePath(QStringLiteral("machine.json"))))
        return fail(QStringLiteral("a capture bundle already exists at %1").arg(dir));
    if (!QDir().mkpath(dir))
        return fail(QStringLiteral("could not create the bundle directory: %1").arg(dir));

    mBundle.reset(new Bundle(dir, request.maxBytes, request.trace));
    if (!mBundle->ok()) {
        mBundle.reset();
        return fail(QStringLiteral("could not open the bundle's files in %1").arg(dir));
    }
    mBundle->setRequest(label, request.seconds);
    mBundle->setPlanned(seconds);
    mBundle->setFrameBudget(frames);
    if (haveSnapshot) mBundle->writeSnapshot(startSnapshot, QStringLiteral("snapshot_start.json"));

    mPlannedSeconds = seconds;
    mPlannedFrames = frames;
    mFramesDrawn = 0;
    mGpuMarksDropped = 0;
    mEngineFramesDropped = mEngineEventsDropped = 0;
    // A breakdown from the PREVIOUS capture must not be readable as this
    // frame's (app.renderStats().perPass).
    mLastPasses.clear();
    mGpuFrameMs.clear(); mGpuBusyMs.clear(); mGpuFrames = 0; mGpuPassMs.clear(); mGpuPassFrames.clear(); mLastGpu.clear();
    mPhase = Phase::Recording;
    // FORWARD ONLY, from this instant: the engine starts recording the frames
    // that come after this call, and there is no history behind it.
    // THE START IS THE ENGINE'S BEFORE THE VERB RETURNS (U3 stage 4b): the host's call — its record of the level is
    // written at the call (decision 45 D5: the engine side never writes a host record), the message rides the stream —
    // then an empty request, which applies the pending messages first: the monitor is live and the snapshot says so
    // for the next read.
    eng->setFrameMonitor(MonitorLevel::Review);
    eng->request([](jahshaka::engine::Engine &) {});
    // THE WINDOW COUNTS THE ENGINE'S FRAMES (FRAME-MONITOR-DOOR-1, the lead's ruling 2): every frame after this one
    // carries a record; the snapshot the request republished names the last frame drawn without the monitor.
    mStartFrame = eng->published().frame;
    gActive = true;
    mBlockedNs = 0;
    mBlockedAt = 0;
    mSinceTickEnd.start();
    connectDispatcher();

    if (frames == 0) {
        if (!mAutoStop) {
            mAutoStop = new QTimer(this);
            mAutoStop->setSingleShot(true);
            mAutoStop->setTimerType(Qt::PreciseTimer);
            connect(mAutoStop, &QTimer::timeout, this, [this] { finish(false); });
        }
        mAutoStop->start(int(seconds * 1000.0));
    } else if (mAutoStop) {
        // A frame-counted capture must not inherit a previous timed one's
        // armed timer (the object is reused between captures).
        mAutoStop->stop();
    }
    if (!mDrainTimer) {
        mDrainTimer = new QTimer(this);
        // A SLOW SAFETY NET, not the drain path: the driver's tick end drains
        // every frame. This one exists so a capture in which the loop stalls
        // (or never ticks — a page with no viewport) still moves its records
        // out of the engine's ring before the ring overwrites them.
        connect(mDrainTimer, &QTimer::timeout, this, [this] { drainAndCharge(); });
    }
    mDrainTimer->start(250);

    MonitorEvent startedEvent;
    startedEvent.kind = MonitorEventKind::Host;
    startedEvent.reason = WorkReason::Request;
    startedEvent.label = "capture.start";
    startedEvent.detail = dir.toStdString();
    eng->noteMonitorEvent(startedEvent);

    emit started(seconds);
    // THE FIRST OF THE TWO TOASTS, and the only thing drawn for a capture. It
    // names the window that is really running — a "Recording 0 s…" on a
    // frame-counted capture would be a lie the owner would have to decode.
    emit toastRequested(tr("Render Monitor"),
                        frames > 0 ? tr("Recording %1 frames…").arg(frames)
                                   : tr("Recording %1 s…").arg(seconds, 0, 'g', 3), 0);
    JAH_LOG(JahLog::perf, Display,
            frames > 0
                ? QStringLiteral("[perf] capture started: %1 frames -> %2").arg(frames).arg(dir)
                : QStringLiteral("[perf] capture started: %1 s -> %2").arg(seconds).arg(dir));
    // THE CAPTURE'S OWN START COST, measured and TAGGED (item 6). Everything
    // after mSinceTickEnd.start() above — arming two timers, connecting the
    // dispatcher, and the START TOAST, which the shell really does show from
    // that signal — happens inside the first gap, so the first frame of every
    // capture carried it as anonymous `gap.ui` and could trip the >=16 ms Host
    // event as if the application had stalled. It is now its own named stage on
    // that frame, subtracted from the gap, and the frame carries
    // `host.capture_start` so an analyser can exclude it outright.
    mStartWorkNs = mSinceTickEnd.isValid() ? mSinceTickEnd.nsecsElapsed() : 0;
    mTagStartFrame = true;
    return true;
}

bool FrameMonitor::stop(QString *error)
{
    if (mPhase != Phase::Recording) {
        if (error) *error = QStringLiteral("no capture is running");
        return false;
    }
    finish(true);
    return true;
}

void FrameMonitor::finish(bool early)
{
    if (mPhase != Phase::Recording) return;
    auto eng = engine();
    if (mAutoStop) mAutoStop->stop();
    if (mDrainTimer) mDrainTimer->stop();
    disconnectDispatcher();
    mPhase = Phase::Writing;

    if (eng && mBundle) {
        EngineSnapshot endSnapshot;
        // Taken while the monitor is still ON, so it describes the engine the
        // capture recorded rather than the one left after it stopped. ONE
        // REQUEST (stage 3), like the start's: its `frame` is the last frame
        // that closed before the request ran, read live (Engine.h).
        bool haveEnd = false;
        eng->request([&](jahshaka::engine::Engine &e) { haveEnd = e.captureSnapshot(endSnapshot, "end", nullptr); });
        if (haveEnd)
            mBundle->writeSnapshot(endSnapshot, QStringLiteral("snapshot_end.json"));
    }
    drain();
    gActive = false;
    if (eng) {   // the stop, the same: the host's call (its record), then the request that applies it (once a capture)
        eng->setFrameMonitor(MonitorLevel::Off);
        eng->request([](jahshaka::engine::Engine &) {});
    }
    // THE TAIL. Stopping the monitor FLUSHES the engine's holding queue into
    // its hand-back, and the next pop hands it back with the monitor already
    // off (Engine.h popMonitorRecords). The request above applied the stop, and
    // nothing is pushed after it: ONE pop takes the whole tail.
    drain();
    mLastGpu = gpuSummary(mGpuFrameMs, mGpuBusyMs, mGpuFrames, mGpuPassMs, mGpuPassFrames);

    QString path;
    if (mBundle) {
        mBundle->close(early);
        path = mBundle->dir();
        mLastBundle = path;
        JAH_LOG(JahLog::perf, Display,
                QStringLiteral("[perf] capture written: %1 (%2 frames, %3 events)")
                    .arg(path).arg(mBundle->frames()).arg(mBundle->events()));
        mLastFrames = double(mBundle->frames());
        mLastEvents = double(mBundle->events());
        mBundle.reset();
    }
    mPhase = Phase::Idle;
    mPlannedFrames = 0;
    mFramesDrawn = 0;

    emit stopped(path);
    // THE SECOND TOAST NAMES THE BUNDLE — the owner's whole hand-off ("press
    // the key, tell the lead where it is").
    emit toastRequested(tr("Render Monitor"),
                        path.isEmpty() ? tr("Capture failed")
                                       : tr("Capture written to %1").arg(path), 6000);
}

unsigned FrameMonitor::drain()
{
    auto eng = engine();
    if (!eng || !mBundle) return 0;
    // GPU TIMING MARKS THE QUERY POOL COULD NOT HOLD (MonitorStatus). The
    // engine counts them per frame and CUMULATIVELY since the capture began, so
    // this 250 ms drain misses none (it used to read the LAST frame's count and
    // missed every dropping frame between two drains); machine.json states the
    // total: a bundle whose GPU times are incomplete has to say so rather than
    // let analysis discover that some passes have no time.
    const MonitorStatus st = eng->published().monitor;
    if (st.gpuMarksDropped > mGpuMarksDropped) {
        mGpuMarksDropped = st.gpuMarksDropped;
        mBundle->noteGpuMarksDropped(st.gpuMarksDropped);
    }
    // The engine's own losses, sampled on every drain — they are monotonic, and
    // the LAST read while the monitor is still on is the capture's total (the
    // status reads zero once the monitor object is gone).
    if (st.framesDropped || st.eventsDropped) {
        mEngineFramesDropped = st.framesDropped;
        mEngineEventsDropped = st.eventsDropped;
    }
    mBundle->noteEngineDrops(mEngineFramesDropped, mEngineEventsDropped);
    // THE ENGINE'S HAND-BACK, POPPED (FRAME-MONITOR-DOOR-1): what is queued NOW, in one pop, never a request — a
    // request on this per-tick path waited for the frame in flight while the next free frame pushed the next record,
    // and the drain never found the queue empty (128 frame-waits a call, the editor answering every 3.5 s). What a
    // frame retires after this pop is the next tick's.
    unsigned moved = 0;
    std::vector<MonitorRecord> frames;
    moved += eng->popMonitorRecords(frames);
    for (const MonitorRecord &r : frames) {
        mBundle->writeFrame(r);
        // THE GPU SUMMARY's INPUT (lastGpuSummary): the frame's span where it came back, and each pass id's ms this
        // record (its rows summed; a row with no time back is counted as present, not as a time).
        ++mGpuFrames;
        if (r.frameGpuMs >= 0.0f) mGpuFrameMs.push_back(r.frameGpuMs);
        if (r.frameGpuMs >= 0.0f && r.gpuIdleMs >= 0.0f) mGpuBusyMs.push_back(r.frameGpuMs - r.gpuIdleMs);
        std::map<std::string, float> ms;
        std::map<std::string, bool> timed;
        for (const FramePass &p : r.passes) {
            if (p.orphaned) continue;
            bool &t = timed[p.pass];
            if (p.gpuMs >= 0.0f) { ms[p.pass] += p.gpuMs; t = true; }
        }
        for (const auto &kv : timed) {
            ++mGpuPassFrames[kv.first];
            if (kv.second) mGpuPassMs[kv.first].push_back(ms[kv.first]);
        }
    }
    // THE BREAKDOWN `app.renderStats().perPass` READS (owner review
    // 2026-09-18). The bundle is a file a lead opens later; this is the same
    // rows, for the frame that just landed, readable NOW by the verb and the
    // MCP tools. Only the newest record's — a list is a snapshot of one frame
    // or it is not a breakdown of anything — and only while recording, which
    // is the only time the engine fills them at all.
    if (!frames.empty()) {
        const MonitorRecord &r = frames.back();
        QVariantList rows;
        rows.reserve(int(r.passes.size()));
        for (const FramePass &p : r.passes) {
            rows.append(QVariantMap{
                { QStringLiteral("name"),
                  QStringLiteral("%1/%2/%3")
                      .arg(QString::fromStdString(p.workspace),
                           QString::fromStdString(p.node),
                           QString::fromStdString(p.pass)) },
                { QStringLiteral("triangles"), QVariant::fromValue(qulonglong(p.triangles)) },
                { QStringLiteral("draws"), QVariant::fromValue(qulonglong(p.draws)) },
            });
        }
        mLastPasses = rows;
    }
    std::vector<MonitorEvent> events;
    moved += eng->popMonitorEvents(events);
    for (const MonitorEvent &e : events) mBundle->writeEvent(e);
    return moved;
}

// THE MONITOR'S OWN HOST COST (item 6). Draining is two JSON records per pass
// per frame plus three file writes, on the UI thread, every frame of a capture
// — and it used to be charged to NOBODY: it happens after the frame ends and
// before the gap clock is re-armed, so it appeared in neither `totalMs` nor
// `gap.*`, and the one instrument that exists to find host cost could not see
// its own. It is now the `host.monitor` stage.
//
// It lands on the NEXT frame's record, like every stage that ends outside a
// frame (framemonitor.h's contract) — the drain of frame N is bookkeeping for
// frame N, charged where the host can see it, and an analyser summing a capture
// gets the right total either way.
void FrameMonitor::drainAndCharge()
{
    QElapsedTimer clock;
    clock.start();
    drain();
    if (auto eng = engine())
        eng->noteHostStage(std::string("host.monitor"), float(double(clock.nsecsElapsed()) / 1.0e6));
}

void FrameMonitor::finishIfFrameBudgetSpent()
{
    if (mPhase != Phase::Recording || mPlannedFrames == 0) return;
    if (mFramesDrawn < mPlannedFrames) return;
    finish(false);
}

void FrameMonitor::noteTickStart(bool willRender)
{
    if (!gActive) return;
    // NOTHING IS SHOWING: the driver is about to skip this tick. Push nothing,
    // and leave the gap clock running so the next rendered frame carries the
    // whole absence as one stage instead of a thousand (see the header).
    if (!willRender) return;
    auto eng = engine();
    if (!eng) return;
    if (mSinceTickEnd.isValid()) {
        const double gapMs = double(mSinceTickEnd.nsecsElapsed()) / 1.0e6;
        // The event loop's OWN split: blocked in the dispatcher = waiting for
        // work (idle), anything else in the gap = the UI thread doing something
        // that is not a frame (a panel rebuild, an offscreen render, a script).
        const double idleMs = qBound(0.0, double(mBlockedNs) / 1.0e6, gapMs);
        double uiMs = gapMs - idleMs;
        // THE CAPTURE'S OWN START (item 6): its own stage, carved out of the
        // gap rather than hidden in it, and a tag on this one frame.
        const bool startFrame = mTagStartFrame;
        if (startFrame) {
            mTagStartFrame = false;
            const double startMs = qBound(0.0, double(mStartWorkNs) / 1.0e6, uiMs);
            eng->noteHostStage(std::string("host.capture_start"), float(startMs));
            uiMs -= startMs;
        }
        eng->noteHostStage(std::string("gap.idle"), float(idleMs));
        eng->noteHostStage(std::string("gap.ui"), float(uiMs));
        // A LONG UI GAP IS AN EVENT, not only a stage: it is the "15 fps that
        // feels like 15" case the monitor exists to tell apart, and analysis
        // should find it without summing stages. NOT on the capture's own first
        // frame: what is left of that gap is this object's setup, and an event
        // blaming the app for it is a lie the owner would be asked about.
        if (uiMs >= 16.0 && !startFrame) {
            MonitorEvent gap;
            gap.kind = MonitorEventKind::Host;
            gap.label = "gap.ui";
            gap.ms = float(uiMs);
            gap.reason = WorkReason::None;
            eng->noteMonitorEvent(gap);
        }
    }
    mBlockedNs = 0;
    mBlockedAt = 0;
}

void FrameMonitor::noteTickEnd(bool rendered)
{
    if (!gActive) return;
    // A SKIPPED TICK IS NOT THE END OF A FRAME: leave the gap clock where it
    // is, so the time spent on a page with no viewport lands as one stage on
    // the frame that comes back (see the header). There is also nothing to
    // drain — no frame was rendered — but the drain timer still runs.
    if (!rendered) return;
    // THE CAPTURE'S START TAG BELONGS ON THE FIRST FRAME AFTER IT, WHOEVER
    // DREW IT (ENGINE-SMALL-B fix round, found by perf.capture_bundle under
    // load). `noteTickStart` writes `host.capture_start`, and only the render
    // DRIVER calls it — so a capture started from a live script run that then
    // steps its own frames (`editor.frame`, which is how every MCP gesture
    // moves the picture) waited for a driver tick to carry its tag. That was
    // already luck; DOUBLE-FRAME-1 made the luck worse, because a script
    // drawing at display rate is now exactly what suppresses those ticks, and
    // the tag could fall outside the captured window ("exactly one frame is
    // tagged host.capture_start (0)").
    //
    // So a SCRIPTED frame closing with the tag still owed carries it here. The
    // value is the same `mStartWorkNs` the tick path would have used — the work
    // the capture's own start cost — and there is no gap to carve it out of on
    // this path, which is the honest shape: a scripted frame has no idle/UI
    // split because nothing waited.
    if (mTagStartFrame) {
        if (auto eng = engine()) {
            mTagStartFrame = false;
            eng->noteHostStage(std::string("host.capture_start"),
                               float(double(mStartWorkNs) / 1.0e6));
        }
    }
    // A FRAME WAS DRAWN. This is the one place both drivers of the picture meet
    // — EngineRenderDriver's tick end and the viewport's scripted
    // `editor.frame` loop — which is what makes "N frames, whoever draws them"
    // expressible at all (PERF-CAPTURE-SCRIPT-1).
    // THE ENGINE'S FRAMES, NOT THE TICKS (FRAME-MONITOR-DOOR-1, ruling 2): in
    // free-running a tick is not a frame — the 100 ms fallback tick draws none,
    // a late tick follows two — so the window counts the frames the engine
    // published since the capture began (one record each), read off the
    // snapshot this tick latched. Not the records POPPED: a record waits for
    // its GPU samples and is popped frames later, so a script that steps
    // exactly N frames would never see the Nth (the stop's flush hands back
    // that tail).
    if (auto eng = engine()) {
        const unsigned long long now = eng->published().frame;
        mFramesDrawn = now > mStartFrame ? now - mStartFrame : 0ull;
    }
    drainAndCharge();
    mSinceTickEnd.restart();
    mBlockedNs = 0;
    mBlockedAt = 0;
    // ...and the window ends here, AFTER the drain, so the last frame inside it
    // has had its chance to reach the bundle before finish() goes for the tail.
    finishIfFrameBudgetSpent();
}

void FrameMonitor::noteToastShown(const QString &title, const QString &text, int holdMs)
{
    mLastToastTitle = title;
    mLastToastText = text;
    mLastToastHoldMs = holdMs;
    ++mToastsShown;
    if (!gActive) return;
    auto eng = engine();
    if (!eng) return;
    // THE START TOAST'S LIFETIME (owner, 2026-09-12): analysis has to know
    // which frames it overlapped, because it is the one thing on screen that
    // the capture itself put there.
    MonitorEvent toast;
    toast.kind = MonitorEventKind::Host;
    toast.label = "toast";
    toast.detail = (title + QStringLiteral(": ") + text).toStdString();
    toast.ms = float(holdMs);
    toast.reason = WorkReason::Request;
    eng->noteMonitorEvent(toast);
}

bool FrameMonitor::mark(const QString &label)
{
    if (mPhase != Phase::Recording) return false;
    auto eng = engine();
    if (!eng) return false;
    MonitorEvent e;
    e.kind = MonitorEventKind::Host;
    e.label = "mark";
    e.detail = label.toStdString();
    e.reason = WorkReason::Request;
    eng->noteMonitorEvent(e);
    return true;
}

void FrameMonitor::connectDispatcher()
{
    if (mDispatcherConnected) return;
    QAbstractEventDispatcher *d = QAbstractEventDispatcher::instance();
    if (!d) return;
    // CONNECTED ONLY WHILE A CAPTURE RUNS (§4.1's structural guarantee): at Off
    // the monitor is not on the event loop's signal list at all.
    mAboutToBlock = connect(d, &QAbstractEventDispatcher::aboutToBlock, this,
                            [this] { mBlockedAt = steadyNs(); });
    mAwake = connect(d, &QAbstractEventDispatcher::awake, this, [this] {
        if (mBlockedAt) mBlockedNs += steadyNs() - mBlockedAt;
        mBlockedAt = 0;
    });
    mDispatcherConnected = true;
}

void FrameMonitor::disconnectDispatcher()
{
    if (!mDispatcherConnected) return;
    disconnect(mAboutToBlock);
    disconnect(mAwake);
    mDispatcherConnected = false;
}

QVariantMap FrameMonitor::status() const
{
    QVariantMap out;
    const char *phase = mPhase == Phase::Recording ? "recording"
                        : mPhase == Phase::Writing ? "writing" : "idle";
    out["phase"] = QLatin1String(phase);
    out["recording"] = mPhase == Phase::Recording;
    out["seconds"] = mPlannedSeconds;
    out["captureSeconds"] = preferredSeconds();
    out["root"] = captureRoot();
    out["bundle"] = mBundle ? mBundle->dir() : QString();
    out["lastBundle"] = mLastBundle;
    // The RUNNING capture's counts while one runs, the last closed bundle's
    // otherwise — so `perf.stop()` can report what it just wrote.
    out["frames"] = mBundle ? double(mBundle->frames()) : mLastFrames;
    out["events"] = mBundle ? double(mBundle->events()) : mLastEvents;
    // WHICH WINDOW IS RUNNING, and how much of it is left. `plannedFrames` is 0
    // on a timed capture and `remainingMs` is absent on a frame-counted one:
    // a frame-counted capture arms no timer, and reporting -1 there would read
    // as "a timer that cannot say", which is a different thing.
    out["plannedFrames"] = double(mPlannedFrames);
    if (mPhase == Phase::Recording && mPlannedFrames > 0)
        out["remainingFrames"] = double(mPlannedFrames - qMin(mPlannedFrames, mFramesDrawn));
    if (mPhase == Phase::Recording && mPlannedFrames == 0 && mSinceTickEnd.isValid())
        out["remainingMs"] = mAutoStop ? mAutoStop->remainingTime() : -1;

    QVariantMap toast;
    toast["title"] = mLastToastTitle;
    toast["text"] = mLastToastText;
    toast["holdMs"] = mLastToastHoldMs;
    toast["shown"] = mToastsShown;
    out["toast"] = toast;

    // THE ENGINE'S OWN STATUS, verbatim — including the four "zero cost when
    // off" assertions a suite checks rather than trusts.
    QVariantMap eng;
    if (auto e = engine()) {
        const MonitorStatus s = e->published().monitor;
        // THE LEVEL IS THE HOST'S OWN RECORD (U3 stage 4a: setFrameMonitor is a message; the snapshot below is the last
        // frame's): what this session asked the engine for, at the call.
        eng["level"] = e->frameMonitor() == MonitorLevel::Review ? QStringLiteral("review")
                                                                 : QStringLiteral("off");
        eng["attachedListeners"] = s.attachedListeners;
        eng["ringCapacity"] = s.ringCapacity;
        eng["ringFrames"] = s.ringFrames;
        eng["pendingEvents"] = s.pendingEvents;
        eng["framesRecorded"] = double(s.framesRecorded);
        eng["framesDropped"] = double(s.framesDropped);
        eng["eventsDropped"] = double(s.eventsDropped);
        eng["overheadMs"] = double(s.overheadMs);
        QVariantMap gpu;
        gpu["compiled"] = s.gpuCompiled;
        gpu["supported"] = s.gpuSupported;
        gpu["active"] = s.gpuActive;
        gpu["queryPools"] = s.gpuQueryPools;
        gpu["reason"] = qs(s.gpuReason);
        gpu["marksDropped"] = double(s.gpuMarksDropped);
        eng["gpu"] = gpu;
    }
    out["gpuMarksDropped"] = double(mGpuMarksDropped);
    out["engineFramesDropped"] = double(mEngineFramesDropped);
    out["engineEventsDropped"] = double(mEngineEventsDropped);
    out["engine"] = eng;
    return out;
}
