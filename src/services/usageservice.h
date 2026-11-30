/**************************************************************************
This file is part of JahshakaVR, VR Authoring Toolkit
http://www.jahshaka.com
Copyright (c) 2016-2026 EXEDOS LLC (www.exedos.com)

This is free software: you may copy, redistribute
and/or modify it under the terms of the MIT License

For more information see the LICENSE file
*************************************************************************/

#ifndef SERVICES_USAGESERVICE_H
#define SERVICES_USAGESERVICE_H

// THE USAGE SERVICE (USAGE-STATS-1, SPECS/USAGE_STATS_1_SPEC.md): ENGINEERING data to build and debug the platform, kept
// ONLY in a test (Debug) build and never sent anywhere. It owns the tally (services/usagetally.h), the on/off state, the
// machine-facts future and the store's writer (data/usagestore.h).
//
//   ON, OFF AND DRIVEN (R3, CALL 4): in a Debug build a PERSON's session records from boot; a DRIVEN session (the
//   harness, --script, --mcp-port, the selftest, a forced data root: FirstRun::isDrivenSession) records nothing unless
//   setEnabled(true), the session door, turns it on for that session only. setEnabled(false) stops and clears the
//   tally; it deletes nothing. A RELEASE build is OFF always (UsageTally::kRecords): no snapshot, no writer job, no facts
//   future, no folder.
//   THE TWO WRITES, at boundaries that already exist (never per frame): sceneClosing() at a world's close past its
//   settle (MainWindow::closeWorld) and sessionEnded() at the quit (shutdown step 1, past the close's Cancel branch).
//   THE WRITER: one job on Qt's global pool (the background tier) at a time; a snapshot taken while it runs REPLACES
//   the pending one (absolute values, so the replaced one loses nothing). Shutdown step 2's pool drain joins it. The
//   job touches only its shared state, never this object, so the service may die with a job in flight.

#include <QFuture>
#include <QObject>
#include <QString>
#include <QVariantMap>

#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "data/usagestore.h"
#include "irisgl/irisglfwd.h"
#include "services/usagetally.h"

class UsageService : public QObject
{
    Q_OBJECT
public:
    /// `driven`: FirstRun::isDrivenSession(); `storeDir`: the store's folder (AppPaths::inDataRoot("usage")); `scene`:
    /// the window's open scene (a quit with a scene open takes its row); `engineFacts`: the engine's facts at a
    /// boundary, the open world's scene row filled by the same read when it is given one (services/usageengine.h;
    /// empty = none, a test's service: its rows keep their ordinal only).
    using EngineFactsRead = std::function<usage::EngineFacts(usage::Scene *row)>;
    UsageService(bool driven, const QString &storeDir, std::function<iris::ScenePtr()> scene,
                 EngineFactsRead engineFacts = {}, QObject *parent = nullptr);
    ~UsageService() override;

    bool enabled() const { return mTally.on(); }
    bool driven() const { return mDriven; }
    /// THE SESSION DOOR: answers whether the session records after the call (always false in a Release build).
    bool setEnabled(bool on);

    /// The boundaries' tally (null-free; its notes do nothing while off).
    UsageTally &tally() { return mTally; }
    /// A space switch (MainWindow::switchSpace; the keys are literals that live for the process): the ms spent in
    /// `from` since it was entered (since recording started, for the first switch) and one entry to `to`. A
    /// snapshot adds the space on screen's time so far without moving its start.
    void noteSpace(const char *from, const char *to);

    /// A world closes (past its settle, the scene still whole): its scene row and the engine's facts (the ONE
    /// request), then a write.
    void sceneClosing();
    /// The session ends (shutdown step 1): the open scene's row when one is open, the session's CPU and peak RSS
    /// (one getrusage), the engine's facts (the ONE request), then the final write (`ended` = 1).
    void sessionEnded();

    /// usage.summary(): OFF -> {enabled: false, records, driven}; ON -> also session, machine, counts, opens, stored.
    QVariantMap summary() const;

    struct Writer;   // the writer job's shared state (usageservice.cpp)

private:
    void start();
    /// The tally's snapshot with the space on screen's time so far.
    UsageTally::Snapshot snapshot() const;
    /// A boundary's scene row (a close's, or the open world's at the end) and the engine's facts, then the write.
    void sceneRowAndWrite(bool ended);
    void queueWrite(bool ended, std::optional<usage::EngineFacts> engine = std::nullopt);

    const bool mDriven;
    const std::string mStorePath;
    const std::function<iris::ScenePtr()> mScene;
    const EngineFactsRead mEngineFacts;
    std::optional<double> mMaxGpuPoolMib = std::nullopt;   ///< the largest GPU pool of the session's boundary reads
    UsageTally mTally;
    std::chrono::steady_clock::time_point mStart;
    const char *mSpace = nullptr;   ///< the space on screen since the last switch (none before the first)
    std::chrono::steady_clock::time_point mSpaceAt;
    std::string mDay;
    std::string mAppVersion;
    std::uint64_t mEpoch = 0;   ///< one per recording start: a new epoch is a new session row
    std::vector<usage::Scene> mScenes;
    QFuture<usage::Machine> mFacts;
    std::shared_ptr<Writer> mWriter;
};

#endif // SERVICES_USAGESERVICE_H
