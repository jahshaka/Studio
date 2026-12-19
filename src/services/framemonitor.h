/**************************************************************************
This file is part of JahshakaVR, VR Authoring Toolkit
http://www.jahshaka.com
Copyright (c) 2016-2026 EXEDOS LLC (www.exedos.com)

This is free software: you may copy, redistribute
and/or modify it under the terms of the MIT License

For more information see the LICENSE file
*************************************************************************/

#ifndef FRAMEMONITOR_H
#define FRAMEMONITOR_H

// FrameMonitor — THE HOST HALF of the render-loop monitor
// (SPECS/RENDER_LOOP_MONITOR_SPEC.md §4.8, lane MON-P1b).
//
// The engine records what each frame DID and why (Engine::setFrameMonitor,
// popMonitorRecords, popMonitorEvents, captureSnapshot — lane MON-P1a). This
// object is everything around that:
//
//   * the CAPTURE STATE MACHINE — idle -> recording -> writing -> idle, with a
//     length (20 s by default) and an early stop;
//   * the HOST'S OWN STAGES — the driver's tick, the gap between ticks split
//     into idle and UI work, the viewport's document tick / mirror / env /
//     camera, and the mirror's sub-stages — pushed through
//     Engine::noteHostStage so `frames.jsonl` carries ONE stage tree per frame
//     rather than two half-trees nobody can add up;
//   * the CAPTURE BUNDLE writer (§4.8): machine.json, snapshot_start.json,
//     snapshot_end.json, frames.jsonl, events.jsonl, trace.json, ogre.log.
//
// WHAT IT IS NOT. It judges nothing (owner, 2026-09-12: "we aren't really
// looking at targets, we are looking for problems ... the profiler shouldn't
// care about the targets"), it computes no verdict, and it draws NOTHING. The
// only thing a user ever sees is two toasts — one when a capture starts and one
// naming the bundle when it stops — and this object does not show them either:
// it asks (toastRequested) and the shell answers.
//
// OFF BY DEFAULT, AND FREE WHEN OFF. `framemonitor::active()` is one plain
// bool, read on the frame path; every hook below is an early return on it, and
// nothing is allocated, connected or timed until a capture starts. Forward
// only: a capture records the frames that come AFTER the key, never a history.
//
// WHY A SINGLETON. The frame path is spread across the render driver, the
// editor viewport and (through the engine's own hook) the mirror; they have no
// common owner to be injected from, exactly like EngineHost. One capture at a
// time, one process, one UI thread — the engine's own contract.
//
// THREAD AFFINITY: the UI thread, like every engine call (Engine.h).

#include <QElapsedTimer>
#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

#include <map>
#include <memory>
#include <string>
#include <vector>

class QTimer;

namespace jahshaka { namespace engine { class Engine; } }

namespace framemonitor {

namespace detail {
/// THE ONE BRANCH ON THE FRAME PATH, and it lives in the HEADER (an inline
/// variable) rather than in framemonitor.cpp for a build reason worth stating:
/// the frame-cause tag in bridge/stableoffscreenrender.h is read by several
/// test targets that link the engine and Qt but nothing of the shell, and a
/// call into the service's TU would drag EngineHost, the settings manager and
/// the session log into each of them. An inline bool costs those targets
/// nothing and reads identically.
///
/// NOT ATOMIC, deliberately: every reader and the only writer are on the UI
/// thread (Engine.h's thread-affinity contract), and a fence here would sit in
/// the middle of the frame path guarding a value nothing else can touch.
inline bool gActive = false;
}   // namespace detail

/// True only while a capture is recording. Read it before doing anything that
/// costs a clock read.
inline bool active() { return detail::gActive; }

/// A host stage, exclusive of its children (the spec's stage tree). Measures
/// only while a capture runs; otherwise it is a constructor and a destructor
/// that test one bool.
///
///     { framemonitor::Stage s("host.mirror"); mMirror->sync(); }
///
/// Nested scopes subtract: an inner scope's wall time is removed from its
/// parent's, so the stages of one frame sum to the frame without
/// double-counting. Stages are folded into the NEXT frame record when they end
/// outside a frame (which is the normal case: the host syncs, then renders).
class Stage
{
public:
    explicit Stage(const char *name);
    ~Stage();
    Stage(const Stage &) = delete;
    Stage &operator=(const Stage &) = delete;

    /// Ends the stage early (the destructor then does nothing). For the one
    /// case a scope cannot express: a stage that ends inside a branch.
    void end();

private:
    const char *mName = nullptr;
    qint64      mStart = 0;      ///< steady nanoseconds
    qint64      mChildrenNs = 0; ///< accumulated by nested scopes
    Stage      *mParent = nullptr;
    bool        mOpen = false;
};

}   // namespace framemonitor

class FrameMonitor : public QObject
{
    Q_OBJECT
public:
    static FrameMonitor &instance();

    enum class Phase { Idle, Recording, Writing };

    /// What a capture was asked for. Everything has a default; the verb, the
    /// key and the MCP tool all come through here.
    struct Request {
        /// THE WINDOW, COUNTED IN FRAMES — the form every scripted capture uses
        /// (PERF-CAPTURE-SCRIPT-1, lane FENCE-1). 0 = count seconds instead.
        ///
        /// WHY, MEASURED: under `--script` the run policy is `ScriptRunPolicy::
        /// Off`, which makes the render driver SKIP EVERY TICK for the whole run
        /// BY DESIGN (scriptengine.h) — the only frames drawn are the ones
        /// `editor.frame(n)` renders. So a wall-clock window over a scripted run
        /// measures a clock against a loop that contains no driver frames at
        /// all, and it fails in two measured ways: a script that steps nothing
        /// records ZERO frames and closes itself (`perf.stop()` then answers "no
        /// capture is running"), and a script that DOES step frames is cut off
        /// mid-loop when the seconds run out (1 s / 300 stepped frames wrote 88
        /// and lost 212). Counting frames is the same window for both the
        /// driver's tick and a scripted `editor.frame`, because both end at
        /// `noteTickEnd`.
        ///
        /// The bundle holds EXACTLY this many frame records: the writer refuses
        /// the ones past the limit, so "60 frames" is a guarantee and not the
        /// luck of where the drain landed.
        unsigned long long frames = 0;
        /// 0 = the preference (20 s by default). Ignored when `frames` is set;
        /// this is the INTERACTIVE window — Ctrl+F4, the owner watching a live
        /// loop — where the driver is the thing that draws.
        double  seconds = 0.0;
        QString label;              ///< names the bundle directory; "" = the scene's name
        QString outDir;             ///< "" = <capture root>/<date>-<time>-<label>
        qint64  maxBytes = 0;       ///< 0 = the default cap (§4.8 "size-capped")
        /// WRITE trace.json? OFF BY DEFAULT since lane ENGINE-7 item 3.
        ///
        /// The timeline is a RECONSTRUCTION of what frames.jsonl already holds
        /// (traceFrame says so in its own header: the records carry exclusive
        /// milliseconds, not timestamps, so the strips are laid end to end),
        /// and it is the most expensive thing a capture does on the UI thread:
        /// one QJsonDocument per stage and per pass per frame, measured at
        /// 0.54-0.60 ms of the monitor's 1.11-1.14 ms per frame on an
        /// 8,404-node scene. Both rigs that have ever read a bundle — the
        /// render review's and RR2's — delete trace.json before archiving.
        /// So it is asked for when it is wanted, and machine.json says whether
        /// a bundle has one.
        bool    trace = false;
    };

    // ---- the state machine ------------------------------------------------
    /// Starts a capture. False (with `error` filled) when one is already
    /// running, there is no engine, or the bundle directory cannot be made.
    bool start(const Request &request, QString *error = nullptr);
    /// Stops early and writes the bundle. False when nothing was running.
    bool stop(QString *error = nullptr);
    bool isRecording() const { return mPhase == Phase::Recording; }
    Phase phase() const { return mPhase; }

    /// `perf.status()` — the whole state, including the engine's MonitorStatus
    /// and the last bundle's path and size.
    QVariantMap status() const;

    /// A named instant in the record (`perf.mark`). Refused (false) when no
    /// capture is running: a mark nobody records is a lie, not a no-op.
    bool mark(const QString &label);

    QString lastBundlePath() const { return mLastBundle; }

    /// THE LAST FRAME'S PASSES, as `app.renderStats().perPass` reports them:
    /// one {name, triangles, draws} per compositor pass of the most recent
    /// frame this object drained from the engine (owner review 2026-09-18 —
    /// the breakdown that answers "why is an empty world 4,611 triangles").
    ///
    /// EMPTY UNLESS A CAPTURE IS RECORDING, and that is the honest shape: the
    /// engine's per-pass counters need a listener on every workspace and a
    /// clock read per pass, which is why the monitor is off by default and free
    /// when off (Engine.h). Nothing here turns it on — a read verb that armed
    /// an instrument would change what it measures.
    ///
    /// `name` is "workspace/node/pass", the same three fields frames.jsonl
    /// carries, joined so one string identifies a pass.
    QVariantList lastFramePasses() const { return mLastPasses; }

    /// THE LAST CAPTURE'S GPU SUMMARY (UPSCALER-U1 f; `perf.stop().gpu`): the engine's own GPU timestamps over the
    /// capture's frames, as a RESULT a row reads (never the bundle's file): {frame, busy, passes:{<profiling id>: ...}}, each
    /// {frames, n, median, p95, max, mean} in ms - `frames` the records it appears in, `n` those whose GPU time came
    /// back (a pass's ms a frame is the SUM of its rows of that id: two views' upscale are one id twice); `frame` is the
    /// frame's GPU SPAN (MonitorRecord::frameGpuMs: the GPU's waits for the CPU inside it), `busy` the span less those
    /// waits (frameGpuMs - gpuIdleMs: the GPU's work, what a frame law budgets). Empty until a
    /// capture has finished; cleared when one starts.
    QVariantMap lastGpuSummary() const { return mLastGpu; }

    /// The capture-length preference (`perf/captureSeconds`), and its default.
    static double defaultSeconds();
    static double preferredSeconds();
    static void setPreferredSeconds(double seconds);
    /// Where bundles are written: $JAHSHAKA_PERF_ROOT, else the `perf/captureRoot`
    /// preference, else `<AppPaths::dataRoot()>/perf` — so captures follow
    /// `--data-root` exactly as the library, the asset store and the shader
    /// cache do. Real disk, never /tmp, per the scratch law.
    static QString captureRoot();

    /// THE SWEEP, run once at the start of every capture: bundles older than
    /// `keepDays`, and the oldest bundles past a `keepBytes` total, are
    /// removed. Only directories that contain a machine.json are touched (a
    /// mis-set root cannot eat a user's folder), and the NEWEST bundle is never
    /// swept. Returns how many went. Public because it is also the seam the
    /// suite drives.
    static int sweepOldBundles(const QString &root, double keepDays, qint64 keepBytes);
    /// The sweep's defaults (`perf/keepDays`, `perf/keepBytes`).
    static double defaultKeepDays();
    static qint64 defaultKeepBytes();

    // ---- the host's hooks (all no-ops unless a capture is running) --------
    /// The render driver, at the top of a tick: closes the gap since the last
    /// tick ended and splits it into idle (the event loop was blocked, waiting)
    /// and UI (the event loop was busy with something else).
    ///
    /// `willRender` IS LOAD-BEARING, not a hint. The driver keeps ticking while
    /// nothing is showing (every viewport hidden — the owner pressed Ctrl+F4
    /// and switched to the Desktop page), and a gap pushed on each of those
    /// ticks would bank two stage entries and an event per tick for the rest of
    /// the capture, then hand the lot to the first frame that did render, as
    /// one enormous record charged to the wrong frame (lane MON-P1b review,
    /// 2026-09-13). False pushes nothing and does not re-arm the clock, so the
    /// gap the owner eventually sees is the whole time away, on the frame that
    /// ends it — which is the interesting number anyway.
    void noteTickStart(bool willRender);
    /// The end of a tick — the render driver's, and the viewport's scripted
    /// `editor.frame` loop, which renders with the driver idle. Drains what the
    /// engine has published and re-arms the gap clock, so the "gap" is always
    /// the time since anything last RENDERED.
    ///
    /// `rendered` false (the driver skipped the tick because nothing is
    /// showing) leaves the clock alone: the whole time away then arrives as ONE
    /// gap stage on the frame that ends it — which is the number worth having,
    /// and one entry instead of two per skipped tick.
    void noteTickEnd(bool rendered = true);
    /// The shell, after it really showed a toast this object asked for — so the
    /// event log carries the toast's LIFETIME and analysis knows which frames
    /// it overlapped (owner, 2026-09-12).
    void noteToastShown(const QString &title, const QString &text, int holdMs);

    /// The engine, or null when none is running. Public because the perf verbs
    /// report the engine's own MonitorStatus.
    std::shared_ptr<jahshaka::engine::Engine> engine() const;

signals:
    /// A capture started; `seconds` is its planned length.
    void started(double seconds);
    /// A capture finished and the bundle at `path` is complete.
    void stopped(const QString &path);
    /// SHOW THIS, please — the monitor's only visible output, and the shell's
    /// job (this object owns no widgets). `holdMs` 0 = the toast's own default.
    void toastRequested(const QString &title, const QString &text, int holdMs);

private:
    FrameMonitor();
    ~FrameMonitor() override;

    class Bundle;    ///< the writer (framemonitor.cpp)

    /// Moves everything the engine has queued NOW into the bundle — ONE POP of
    /// each of its two queues (Engine::popMonitorRecords / popMonitorEvents,
    /// FRAME-MONITOR-DOOR-1), never a request, never a loop: it ends because
    /// the pop emptied the queue. Returns how many records and events moved.
    /// Called on every tick end, on a slow timer (so a capture with no ticks
    /// still drains), and once more after the stop — the engine's holding
    /// queue hands back its tail AFTER the monitor goes off.
    unsigned drain();
    /// drain(), timed, published as the `host.monitor` stage — the monitor's
    /// own cost on the UI thread, which nothing could see before (item 6).
    void drainAndCharge();
    /// THE FRAME-COUNTED WINDOW'S END, counted at `noteTickEnd` — i.e. at
    /// the ENGINE'S FRAMES (its published counter since the start), whoever
    /// drew them — never the ticks, and NOT at records already drained.
    /// The two differ: the engine publishes through a ring and a holding queue,
    /// so the drain that runs at the end of frame N typically carries frame
    /// N-3 (measured: 60 stepped frames leave 57 in the bundle and three in the
    /// engine). A window that waited for the sixtieth RECORD would therefore
    /// never close on a script that stepped exactly sixty frames. finish()
    /// pops the tail after the stop, and the writer refuses anything past the
    /// budget, so the bundle ends up holding exactly the frames that were
    /// asked for.
    void finishIfFrameBudgetSpent();
    void finish(bool early);
    void connectDispatcher();
    void disconnectDispatcher();

    Phase   mPhase = Phase::Idle;
    std::unique_ptr<Bundle> mBundle;
    QTimer *mAutoStop = nullptr;
    QTimer *mDrainTimer = nullptr;
    QString mLastBundle;
    /// The most recent drained frame's pass rows (lastFramePasses). Cleared
    /// when a capture starts, so a stale breakdown from an hour ago can never
    /// be read as the current frame's.
    QVariantList mLastPasses;
    /// THE CAPTURE'S GPU TIMES (lastGpuSummary): each record's frame span, and each pass id's ms a record (its rows
    /// summed) with the records it appeared in; summarised into mLastGpu when the capture finishes.
    std::vector<float> mGpuFrameMs, mGpuBusyMs;
    unsigned long long mGpuFrames = 0;
    std::map<std::string, std::vector<float>> mGpuPassMs;
    std::map<std::string, unsigned long long> mGpuPassFrames;
    QVariantMap mLastGpu;
    /// The closed bundle's totals: `status()` must still answer "how many
    /// frames did that capture get" after the writer is gone.
    double  mLastFrames = 0.0, mLastEvents = 0.0;
    double  mPlannedSeconds = 0.0;
    /// The frame-counted window's budget, 0 when the capture is timed, and how
    /// many frames the ENGINE has drawn inside it so far (its published frame
    /// counter since `mStartFrame`, read at each tick end — one record each).
    unsigned long long mPlannedFrames = 0, mFramesDrawn = 0, mStartFrame = 0;
    /// The GPU timing marks the engine dropped during this capture (cumulative),
    /// and what the ENGINE dropped on its own side (ring records nobody drained
    /// in time, events past its queue's cap) — all three go into the bundle's
    /// truncation block and into its `complete` flag.
    unsigned long long mGpuMarksDropped = 0;
    unsigned long long mEngineFramesDropped = 0, mEngineEventsDropped = 0;

    // ---- what the shell last showed, for the verbs (and their suites) -----
    QString mLastToastTitle, mLastToastText;
    int     mLastToastHoldMs = 0;
    int     mToastsShown = 0;

    // ---- the gap between ticks (§4.2 gap.idle / gap.ui) -------------------
    QElapsedTimer mSinceTickEnd;
    /// What start() itself cost after the gap clock armed (timers, the
    /// dispatcher hook, the start toast the shell really shows), and whether
    /// the next frame is the capture's first — it carries that cost as
    /// `host.capture_start` instead of as anonymous `gap.ui`.
    qint64 mStartWorkNs = 0;
    bool   mTagStartFrame = false;
    qint64 mBlockedNs = 0;       ///< time the event dispatcher spent blocked
    qint64 mBlockedAt = 0;
    bool   mDispatcherConnected = false;
    QMetaObject::Connection mAboutToBlock, mAwake;
};

#endif   // FRAMEMONITOR_H
