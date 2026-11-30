/**************************************************************************
This file is part of JahshakaVR, VR Authoring Toolkit
http://www.jahshaka.com
Copyright (c) 2016-2026 EXEDOS LLC (www.exedos.com)

This is free software: you may copy, redistribute
and/or modify it under the terms of the MIT License

For more information see the LICENSE file
*************************************************************************/

#include "services/usageservice.h"

#include "services/machinefacts.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QFile>
#include <QThreadPool>
#include <QtConcurrent/QtConcurrentRun>

#include <mutex>
#include <optional>
#include <utility>

#if defined(__unix__) || defined(__APPLE__)
#include <sys/resource.h>
#endif

struct UsageService::Writer
{
    /// One write in waiting: a plain copy of the session so far (nothing that lives on the UI thread).
    struct Pending
    {
        std::uint64_t epoch = 0;
        QFuture<usage::Machine> facts;
        UsageTally::Snapshot tally;
        usage::Session session;
        std::vector<usage::Scene> scenes;
        std::optional<usage::EngineFacts> engine = std::nullopt;
    };

    std::mutex mutex;
    std::string path;
    std::optional<Pending> pending = std::nullopt;
    bool running = false;
    // The job's own (read and written only under the mutex):
    std::uint64_t epoch = 0;
    std::int64_t sessionId = 0;
    usage::Stored stored;
};

namespace {

/// THE WRITER JOB (Qt's global pool): writes until nothing is pending. The facts future is waited for here, off the UI
/// thread (CALL 8: the pool may run a facts job not yet started instead of waiting on it; it is 2 wide either way).
void runWriter(UsageService::Writer &w)
{
    for (;;) {
        UsageService::Writer::Pending p;
        std::int64_t id = 0;
        {
            std::lock_guard<std::mutex> lock(w.mutex);
            if (!w.pending) {
                w.running = false;
                return;
            }
            p = std::move(*w.pending);
            w.pending.reset();
            if (w.epoch != p.epoch) {   // a new recording start: a new session row
                w.epoch = p.epoch;
                w.sessionId = 0;
            }
            id = w.sessionId;
        }
        usage::Record record;
        record.session = std::move(p.session);
        record.session.machine = p.facts.result();
        record.session.opens = p.tally.opens;
        record.session.openMsTotal = p.tally.openMsTotal;
        record.session.openMsMax = p.tally.openMsMax;
        record.counts = UsageTally::counts(p.tally);
        record.opens = std::move(p.tally.openList);
        record.scenes = std::move(p.scenes);
        record.engine = std::move(p.engine);
        usage::Stored stored;
        std::string error;
        if (!usage::write(w.path, record, &id, &stored, &error)) {
            // A NAMED error, never a dialog (our counts never interrupt a person's work); the next write starts over.
            qWarning("usage store: %s", error.c_str());
            continue;
        }
        std::lock_guard<std::mutex> lock(w.mutex);
        w.sessionId = id;
        w.stored = stored;
    }
}

}   // namespace

UsageService::UsageService(bool driven, const QString &storeDir, std::function<iris::ScenePtr()> scene,
                           EngineFactsRead engineFacts, QObject *parent)
    : QObject(parent), mDriven(driven), mStorePath(QFile::encodeName(storeDir + QStringLiteral("/usage.db")).toStdString()),
      mScene(std::move(scene)), mEngineFacts(std::move(engineFacts)), mWriter(std::make_shared<Writer>())
{
    mWriter->path = mStorePath;
    if constexpr (UsageTally::kRecords) {
        if (!mDriven) start();   // a PERSON's Debug session records from boot (no preference: the owner's ruling 4)
    }
}

UsageService::~UsageService() = default;

void UsageService::start()
{
    mTally.start();
    mStart = std::chrono::steady_clock::now();
    mDay = QDateTime::currentDateTimeUtc().date().toString(Qt::ISODate).toStdString();
    mAppVersion = QCoreApplication::applicationVersion().toStdString();
    ++mEpoch;
    mSpace = nullptr;
    mScenes.clear();
    mMaxGpuPoolMib.reset();
    mFacts = QtConcurrent::run(&machinefacts::read);
}

bool UsageService::setEnabled(bool on)
{
    if constexpr (!UsageTally::kRecords) return false;
    if (on && !enabled()) start();
    else if (!on) {
        mTally.stop();
        mScenes.clear();
    }
    return enabled();
}

void UsageService::noteSpace(const char *from, const char *to)
{
    if (!enabled()) return;
    const auto now = std::chrono::steady_clock::now();
    mTally.note(UsageTally::Kind::SpaceMs, from,
                std::chrono::duration_cast<std::chrono::milliseconds>(now - (mSpace ? mSpaceAt : mStart)).count());
    mTally.note(UsageTally::Kind::SpaceEnter, to);
    mSpace = to;
    mSpaceAt = now;
}

UsageTally::Snapshot UsageService::snapshot() const
{
    UsageTally::Snapshot out = mTally.snapshot();
    // The space on screen: its time so far, its start unmoved (counts() merges it with the space's banked ms).
    if (mSpace) {
        const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - mSpaceAt);
        out.counts[std::size_t(UsageTally::Kind::SpaceMs)].emplace_back(mSpace, std::int64_t(ms.count()));
    }
    return out;
}

void UsageService::sceneClosing()
{
    if (!enabled()) return;
    sceneRowAndWrite(false);
}

void UsageService::sessionEnded()
{
    if (!enabled()) return;
    // A quit with a world open is the usual end of a session, and that path never reaches closeWorld (C4).
    sceneRowAndWrite(true);
}

void UsageService::sceneRowAndWrite(bool ended)
{
    // The scene row (past the bound: none), and THE ENGINE's FACTS: the ONE request (shutdown step 1 still has the
    // render thread: it stops in step 4's engine release) and the free reads, the open world's row filled by the same
    // read. The VRAM peak is the largest GPU pool of the session's boundary reads (each close and the end).
    const bool sceneOpen = !ended || (mScene && mScene());
    usage::Scene row;
    row.ordinal = int(mScenes.size());
    usage::Scene *kept = sceneOpen && row.ordinal < usage::kScenesPerSession ? &row : nullptr;
    std::optional<usage::EngineFacts> engine = std::nullopt;
    if (mEngineFacts) {
        engine = mEngineFacts(kept);
        if (engine->endGpuPoolMib && (!mMaxGpuPoolMib || *engine->endGpuPoolMib > *mMaxGpuPoolMib))
            mMaxGpuPoolMib = engine->endGpuPoolMib;
        engine->maxGpuPoolMib = mMaxGpuPoolMib;
    }
    if (kept) mScenes.push_back(std::move(row));
    queueWrite(ended, std::move(engine));
}

void UsageService::queueWrite(bool ended, std::optional<usage::EngineFacts> engine)
{
    Writer::Pending p;
    p.epoch = mEpoch;
    p.facts = mFacts;
    p.tally = snapshot();
    p.session.day = mDay;
    p.session.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - mStart).count();
    p.session.ended = ended;
    p.session.appVersion = mAppVersion;
#if defined(__unix__) || defined(__APPLE__)
    if (ended) {
        rusage self {};
        if (getrusage(RUSAGE_SELF, &self) == 0) {
            p.session.cpuUserS = double(self.ru_utime.tv_sec) + double(self.ru_utime.tv_usec) / 1e6;
            p.session.cpuSysS = double(self.ru_stime.tv_sec) + double(self.ru_stime.tv_usec) / 1e6;
#if defined(__APPLE__)
            p.session.peakRssMib = double(self.ru_maxrss) / (1024.0 * 1024.0);   // bytes on macOS
#else
            p.session.peakRssMib = double(self.ru_maxrss) / 1024.0;              // KiB on Linux
#endif
        }
    }
#endif
    p.scenes = mScenes;
    p.engine = std::move(engine);

    std::shared_ptr<Writer> writer = mWriter;
    bool startJob = false;
    {
        std::lock_guard<std::mutex> lock(writer->mutex);
        writer->pending = std::move(p);
        startJob = !writer->running;
        writer->running = true;
    }
    if (startJob) QThreadPool::globalInstance()->start([writer] { runWriter(*writer); });
}

QVariantMap UsageService::summary() const
{
    QVariantMap out;
    out.insert(QStringLiteral("enabled"), enabled());
    out.insert(QStringLiteral("records"), UsageTally::kRecords);
    out.insert(QStringLiteral("driven"), mDriven);
    if (!enabled()) return out;

    out.insert(QStringLiteral("session"), QVariantMap{
        {QStringLiteral("day"), QString::fromStdString(mDay)},
        {QStringLiteral("seconds"), std::chrono::duration<double>(std::chrono::steady_clock::now() - mStart).count()}});
    if (mFacts.isFinished()) {
        const usage::Machine m = mFacts.result();
        out.insert(QStringLiteral("machine"), QVariantMap{
            {QStringLiteral("os"), QString::fromStdString(m.os)},
            {QStringLiteral("cpu"), QString::fromStdString(m.cpu)},
            {QStringLiteral("cpuThreads"), m.cpuThreads},
            {QStringLiteral("ramGib"), m.ramGib}});
    } else {
        out.insert(QStringLiteral("machine"), QVariantMap{{QStringLiteral("pending"), true}});
    }

    const UsageTally::Snapshot snapshot = this->snapshot();
    QVariantMap kinds;
    for (int kind = 0; kind < UsageTally::kKinds; ++kind) kinds.insert(QString::fromLatin1(UsageTally::kindName(kind)), QVariantMap());
    for (const usage::Count &count : UsageTally::counts(snapshot)) {
        const QString kind = QString::fromLatin1(UsageTally::kindName(count.kind));
        QVariantMap keys = kinds.value(kind).toMap();
        keys.insert(QString::fromStdString(count.key), qlonglong(count.n));
        kinds.insert(kind, keys);
    }
    out.insert(QStringLiteral("counts"), kinds);
    out.insert(QStringLiteral("opens"), QVariantMap{{QStringLiteral("count"), qlonglong(snapshot.opens)},
                                                    {QStringLiteral("msTotal"), snapshot.openMsTotal},
                                                    {QStringLiteral("msMax"), snapshot.openMsMax}});
    usage::Stored stored;
    {
        std::lock_guard<std::mutex> lock(mWriter->mutex);
        stored = mWriter->stored;
    }
    out.insert(QStringLiteral("stored"), QVariantMap{{QStringLiteral("sessions"), qlonglong(stored.sessions)},
                                                     {QStringLiteral("bytes"), qlonglong(stored.bytes)}});
    return out;
}
