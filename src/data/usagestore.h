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
};

/// One count: (kind, key) -> n; kind is UsageTally::Kind's int.
struct Count
{
    int kind = 0;
    std::string key;
    std::int64_t n = 0;
};

/// One closed scene (and the scene still open at a quit): its ordinal in the session. Its columns are stage 3's.
struct Scene
{
    int ordinal = 0;
};

/// One write: ABSOLUTE values of the whole session so far (never deltas), so a replaced pending write loses nothing.
struct Record
{
    Session session;
    std::vector<Count> counts;
    std::vector<Scene> scenes;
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
