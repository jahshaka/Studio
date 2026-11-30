/**************************************************************************
This file is part of JahshakaVR, VR Authoring Toolkit
http://www.jahshaka.com
Copyright (c) 2016-2026 EXEDOS LLC (www.exedos.com)

This is free software: you may copy, redistribute
and/or modify it under the terms of the MIT License

For more information see the LICENSE file
*************************************************************************/

#ifndef DATA_USAGESTORE_H
#define DATA_USAGESTORE_H

// THE USAGE STORE (USAGE-STATS-1 R4, SPECS/USAGE_STATS_1_SPEC.md "THE STORE" and "THE BOUND"): `<dataRoot>/usage/usage.db`,
// a SQLite file of its own through the library's layer (src/data/db). Written ONLY in a Debug build, by the usage
// service's writer job on Qt's global pool: each write opens its own connection on the job's thread, runs ONE
// transaction (the session row upserted, its count rows replaced, its scene rows put by ordinal, the prune) and closes.
// A failed write leaves the previous content standing; the next write tries again from scratch. Std only.
//
// PRIVACY (R5): the record holds counts, durations, sizes, enums, closed-set keys the binary defines and PRODUCT strings
// of the machine (each cut to 128 bytes) - never a path, a name, the user's text or a machine identity.
//
// The whole schema is created here (version 1, `meta.schema_version`); the columns and tables a later stage fills stay
// NULL / empty until it lands. A store of another version is DELETED and recreated: usage counts are not a user's work.

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace usage {

constexpr int kSchemaVersion = 1;
/// THE BOUND: the newest 200 sessions are kept (every write prunes the rest, with every child row).
constexpr int kSessionsKept = 200;
/// THE BOUND: at most 64 scene rows a session (the service stops adding past it).
constexpr int kScenesPerSession = 64;
/// THE BOUND: at most 64 opens' timelines a session (the tally keeps the first 64; `opens` still counts them all),
/// at most 32 entries an open (the 32nd is `counter:other`, the sum of the rest).
constexpr int kOpensPerSession = 64;
constexpr int kEntriesPerOpen = 32;
/// THE BOUND's bar (the lead's ruling 2026-11-30, verbs counted: 200,440 B a session worst x 200 x 1.25 page slack).
constexpr std::int64_t kWorstStoreBytes = 50110000;
/// A product string's cut (R5).
constexpr std::size_t kProductBytes = 128;

/// The machine (R2): read once when recording starts (services/machinefacts.h).
struct Machine
{
    std::string os;        ///< the OS's pretty name and kernel version
    std::string cpu;       ///< the CPU model ("" where the platform does not say)
    int cpuThreads = 0;    ///< the box's hardware threads (iris::threadBudget().hardware)
    int ramGib = 0;        ///< physical RAM, rounded to GiB
};

struct Session
{
    std::string day;           ///< the session's UTC date, YYYY-MM-DD (never a time of day: CALL 15)
    double seconds = 0.0;      ///< the session's length at this write
    bool ended = false;        ///< the session-end write only (a crashed session's row stays 0)
    std::string appVersion;
    Machine machine;
    /// The session end's ONE getrusage(RUSAGE_SELF): absent from a scene close's write.
    std::optional<double> cpuUserS = std::nullopt;
    std::optional<double> cpuSysS = std::nullopt;
    std::optional<double> peakRssMib = std::nullopt;
    /// THE OPENS (LoadTimeline::end): every open, create and failed open of the session, their total and largest ms.
    std::int64_t opens = 0;
    double openMsTotal = 0.0;
    double openMsMax = 0.0;
};

/// One entry of an open's timeline: a stage's name ("counter:<name>" for a counter), a closed set the binary defines
/// (never the open's label). `items` is a counter's (a stage has none: NULL).
struct OpenEntry
{
    std::string stage;
    double ms = 0.0;
    std::optional<std::int64_t> items = std::nullopt;
};
/// One open's timeline, in the ledger's order (its stages, then its counters).
using Open = std::vector<OpenEntry>;

/// One count: (kind, key) -> n; kind is UsageTally::Kind's int.
struct Count
{
    int kind = 0;
    std::string key;
    std::int64_t n = 0;
};

/// One closed scene (and the scene still open at a quit): its ordinal in the session and what the world held at the
/// boundary. std::nullopt = NOT MEASURED (the column stays NULL); each name is the column's.
struct Scene
{
    using Int = std::optional<std::int64_t>;
    using Real = std::optional<double>;
    int ordinal = 0;
    /// The document's counts (SessionMarkers::sceneCounts) and its authored triangles (scenestats::sceneGeometry).
    Int nodes = std::nullopt, meshes = std::nullopt, lights = std::nullopt, cameras = std::nullopt,
        particles = std::nullopt, decals = std::nullopt, other = std::nullopt, materials = std::nullopt,
        triangles = std::nullopt;
    /// The process and the GPU pool at the boundary (the ONE request's memory read).
    Real rssMib = std::nullopt, gpuPoolMib = std::nullopt;
    /// The document's GI (on, its tier: iris::GiQuality's int), Atom's draw (the ONE request), the published GI counts.
    Int giOn = std::nullopt, giTier = std::nullopt, atomOn = std::nullopt, giPushes = std::nullopt,
        giResolves = std::nullopt, giSettles = std::nullopt, giSettleFramesTotal = std::nullopt,
        giSettleFramesMax = std::nullopt;
};

/// THE ENGINE's FACTS (stage 2): every closed-set field is an ORDINAL of the fold's fixed list (services/usagefold.h),
/// its last value "other" - never the engine's text.
/// One `compile` row: the compile report's exact total of a (kind, outcome).
struct CompileRow
{
    int kind = 0;
    int outcome = 0;
    std::int64_t n = 0;
    double ms = 0.0;
    double hostMs = 0.0;
};
/// One `compile_miss` row: the report's entries that missed, by (kind, reason) - exact while report_dropped = 0.
struct CompileMissRow
{
    int kind = 0;
    int reason = 0;
    std::int64_t n = 0;
    double ms = 0.0;   ///< the entries' ms that are known (a pipeline without the driver's feedback adds none)
};
/// One `cache_layer` row: a cache layer's read at boot.
struct CacheLayerRow
{
    int layer = 0;
    std::int64_t bytes = 0;
    double readMs = 0.0;
    double loadMs = 0.0;
    bool loaded = false;
};
/// One `gate_phase` row: a core step of the startup gate, in its order.
struct GatePhaseRow
{
    int ordinal = 0;
    int name = 0;
    int ended = 0;
    int frames = 0;
    std::int64_t compiled = 0;
    double ms = 0.0;
};

/// The session row's stage-2 columns and its child rows. std::nullopt = NOT MEASURED (the column stays NULL, never a
/// false 0); each name is the column's.
struct EngineFacts
{
    using Text = std::optional<std::string>;   ///< a product string, cut to kProductBytes
    using Real = std::optional<double>;
    using Int = std::optional<std::int64_t>;
    Text gpuVendor = std::nullopt, gpuDevice = std::nullopt, gpuDriver = std::nullopt, vkApi = std::nullopt;
    Real vramMib = std::nullopt, endRssMib = std::nullopt, endGpuPoolMib = std::nullopt, maxGpuPoolMib = std::nullopt;
    Int reportFeedback = std::nullopt, reportDropped = std::nullopt, asyncCompleted = std::nullopt,
        asyncFailed = std::nullopt;
    Int cacheBytes = std::nullopt, cacheFiles = std::nullopt, pipelineReason = std::nullopt, seedState = std::nullopt,
        computeRejected = std::nullopt, computeStale = std::nullopt;
    Real indexGateMs = std::nullopt;
    Int indexBuilt = std::nullopt, gatePassRan = std::nullopt;
    Real gateMs = std::nullopt, firstPresentMs = std::nullopt;
    Int framesRendered = std::nullopt, slowFrames = std::nullopt;
    Real worstFrameMs = std::nullopt;
    Int engineErrors = std::nullopt, engineErrorsSuppressed = std::nullopt, framesWithError = std::nullopt,
        messagesRefused = std::nullopt, deviceLost = std::nullopt, gpuFault = std::nullopt,
        validationActive = std::nullopt, uiStalls = std::nullopt, vrAvailable = std::nullopt;
    Text vrRuntime = std::nullopt, vrSystem = std::nullopt;
    Real vrRefreshHz = std::nullopt;
    std::vector<CompileRow> compile;
    std::vector<CompileMissRow> compileMiss;
    std::vector<CacheLayerRow> cacheLayers;
    std::vector<GatePhaseRow> gatePhases;
};

/// One write: ABSOLUTE values of the whole session so far (never deltas), so a replaced pending write loses nothing.
struct Record
{
    Session session;
    std::vector<Count> counts;
    std::vector<Scene> scenes;
    /// The kept opens' timelines (at most kOpensPerSession), the open_stage rows by (ordinal, entry).
    std::vector<Open> opens;
    /// The engine's facts (the session end's ONE request and its free reads): absent = the write leaves them as stored.
    std::optional<EngineFacts> engine = std::nullopt;
};

/// What the store holds after a write (usage.summary's `stored`).
struct Stored
{
    std::int64_t sessions = 0;
    std::int64_t bytes = 0;    ///< page_count x page_size
};

/// THE WRITE: `record` into the store at `path` (its folder created), as session `*sessionId` (0: a new session row,
/// its id answered in `*sessionId` once committed). False with SQLite's text in `*error` when it failed: nothing of it
/// was written. `stored` is filled after a commit.
bool write(const std::string &path, const Record &record, std::int64_t *sessionId, Stored *stored, std::string *error);

}   // namespace usage

#endif // DATA_USAGESTORE_H
