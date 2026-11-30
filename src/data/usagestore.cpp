/**************************************************************************
This file is part of JahshakaVR, VR Authoring Toolkit
http://www.jahshaka.com
Copyright (c) 2016-2026 EXEDOS LLC (www.exedos.com)

This is free software: you may copy, redistribute
and/or modify it under the terms of the MIT License

For more information see the LICENSE file
*************************************************************************/

#include "data/usagestore.h"

#include "data/db/connection.h"
#include "data/db/statement.h"
#include "data/db/transaction.h"

#include <filesystem>
#include <system_error>

namespace usage {
namespace {

// THE SCHEMA, version 1 (the spec's "THE STORE": every table, each column filled by the stage the spec names).
const char *const kSchema = R"SQL(
CREATE TABLE meta(key TEXT PRIMARY KEY, value);
CREATE TABLE session(id INTEGER PRIMARY KEY, day TEXT, seconds REAL, ended INTEGER, app_version TEXT, os TEXT, cpu TEXT,
    cpu_threads INTEGER, ram_gib INTEGER, cpu_user_s REAL, cpu_sys_s REAL, peak_rss_mib REAL,
    gpu_vendor TEXT, gpu_device TEXT, gpu_driver TEXT, vk_api TEXT, vram_mib REAL, end_rss_mib REAL, end_gpu_pool_mib REAL,
    max_gpu_pool_mib REAL, report_feedback INTEGER, report_dropped INTEGER, async_completed INTEGER, async_failed INTEGER,
    cache_bytes INTEGER, cache_files INTEGER, pipeline_reason INTEGER, seed_state INTEGER, compute_rejected INTEGER,
    compute_stale INTEGER, index_gate_ms REAL, index_built INTEGER, gate_pass_ran INTEGER, gate_ms REAL,
    first_present_ms REAL, frames_rendered INTEGER, slow_frames INTEGER, worst_frame_ms REAL, engine_errors INTEGER,
    engine_errors_suppressed INTEGER, frames_with_error INTEGER, messages_refused INTEGER, device_lost INTEGER,
    gpu_fault INTEGER, validation_active INTEGER, ui_stalls INTEGER, vr_available INTEGER, vr_runtime TEXT, vr_system TEXT,
    vr_refresh_hz REAL, opens INTEGER, open_ms_total REAL, open_ms_max REAL);
CREATE TABLE compile(session INTEGER NOT NULL, kind INTEGER NOT NULL, outcome INTEGER NOT NULL, n INTEGER, ms REAL,
    host_ms REAL, PRIMARY KEY(session, kind, outcome)) WITHOUT ROWID;
CREATE TABLE compile_miss(session INTEGER NOT NULL, kind INTEGER NOT NULL, reason INTEGER NOT NULL, n INTEGER, ms REAL,
    PRIMARY KEY(session, kind, reason)) WITHOUT ROWID;
CREATE TABLE cache_layer(session INTEGER NOT NULL, layer INTEGER NOT NULL, bytes INTEGER, read_ms REAL, load_ms REAL,
    loaded INTEGER, PRIMARY KEY(session, layer)) WITHOUT ROWID;
CREATE TABLE gate_phase(session INTEGER NOT NULL, ordinal INTEGER NOT NULL, name INTEGER, ended INTEGER, frames INTEGER,
    compiled INTEGER, ms REAL, PRIMARY KEY(session, ordinal)) WITHOUT ROWID;
CREATE TABLE scene(session INTEGER NOT NULL, ordinal INTEGER NOT NULL, nodes INTEGER, meshes INTEGER, lights INTEGER,
    cameras INTEGER, particles INTEGER, decals INTEGER, other INTEGER, materials INTEGER, triangles INTEGER, rss_mib REAL,
    gpu_pool_mib REAL, gi_on INTEGER, gi_tier INTEGER, atom_on INTEGER, gi_pushes INTEGER, gi_resolves INTEGER,
    gi_settles INTEGER, gi_settle_frames_total INTEGER, gi_settle_frames_max INTEGER,
    PRIMARY KEY(session, ordinal)) WITHOUT ROWID;
CREATE TABLE open_stage(session INTEGER NOT NULL, open_ordinal INTEGER NOT NULL, entry INTEGER NOT NULL, stage TEXT,
    ms REAL, items INTEGER, PRIMARY KEY(session, open_ordinal, entry)) WITHOUT ROWID;
CREATE TABLE "count"(session INTEGER NOT NULL, kind INTEGER NOT NULL, key TEXT NOT NULL, n INTEGER,
    PRIMARY KEY(session, kind, key)) WITHOUT ROWID;
INSERT INTO meta(key, value) VALUES('schema_version', 1);
)SQL";

/// Every table keyed by a session (the prune deletes a pruned session's rows from each).
const char *const kChildTables[] = {"compile", "compile_miss", "cache_layer", "gate_phase", "scene", "open_stage",
                                    "\"count\""};

bool failed(const db::Error &e, std::string *error)
{
    if (error) *error = e.message;
    return false;
}

db::Connection openStore(const std::string &path, db::Error *e)
{
    db::Options options;
    options.busyMs = 2000;
    options.name = "usage";
    return db::Connection::open(path, options, e);
}

bool createSchema(db::Connection &conn, std::string *error)
{
    db::Error e;
    db::Transaction tx(conn, "usage schema");
    if (!conn.exec(kSchema, &e)) return failed(e, error);
    if (!tx.commit(&e)) return failed(e, error);
    return true;
}

/// The store at version 1 on `conn`: a new file gets the schema; a file of another version (or none) is DELETED and
/// recreated (usage counts are not a user's work: CODING_RULES § 1).
bool schemaReady(db::Connection &conn, const std::string &path, std::string *error)
{
    db::Error e;
    std::int64_t objects = 0;
    {
        db::Statement count(conn, "SELECT COUNT(*) FROM sqlite_master");
        if (!count.step(&e)) return failed(e, error);
        objects = count.int64(0);
    }
    if (objects == 0) return createSchema(conn, error);
    {
        db::Statement version(conn, "SELECT value FROM meta WHERE key = 'schema_version'");
        const bool row = version.step(&e);
        if (!e && row && version.int64(0) == kSchemaVersion) return true;
    }
    conn = db::Connection();
    std::error_code removed;
    std::filesystem::remove(path, removed);
    std::filesystem::remove(path + "-journal", removed);
    conn = openStore(path, &e);
    if (e) return failed(e, error);
    return createSchema(conn, error);
}

void bindOptional(db::Statement &s, std::string_view name, const std::optional<double> &value)
{
    if (value) s.bindReal(name, *value);
    else s.bindNull(name);
}

void bindSession(db::Statement &s, const Session &session)
{
    s.bindText(":day", session.day)
        .bindReal(":seconds", session.seconds)
        .bindInt(":ended", session.ended ? 1 : 0)
        .bindText(":app_version", session.appVersion)
        .bindText(":os", session.machine.os)
        .bindText(":cpu", session.machine.cpu)
        .bindInt(":cpu_threads", session.machine.cpuThreads)
        .bindInt(":ram_gib", session.machine.ramGib);
    bindOptional(s, ":cpu_user_s", session.cpuUserS);
    bindOptional(s, ":cpu_sys_s", session.cpuSysS);
    bindOptional(s, ":peak_rss_mib", session.peakRssMib);
    s.bindInt(":opens", session.opens).bindReal(":open_ms_total", session.openMsTotal)
        .bindReal(":open_ms_max", session.openMsMax);
}

void bindOptional(db::Statement &s, int index, const std::optional<std::int64_t> &value)
{
    if (value) s.bindInt(index, *value);
    else s.bindNull(index);
}

void bindOptional(db::Statement &s, int index, const std::optional<double> &value)
{
    if (value) s.bindReal(index, *value);
    else s.bindNull(index);
}

/// The session row: updated in place when `*id` names one, else inserted (its id answered).
bool putSession(db::Connection &conn, const Session &session, std::int64_t *id, db::Error *e)
{
    if (*id) {
        db::Statement update(conn, "UPDATE session SET day = :day, seconds = :seconds, ended = :ended, "
                                   "app_version = :app_version, os = :os, cpu = :cpu, cpu_threads = :cpu_threads, "
                                   "ram_gib = :ram_gib, cpu_user_s = :cpu_user_s, cpu_sys_s = :cpu_sys_s, "
                                   "peak_rss_mib = :peak_rss_mib, opens = :opens, open_ms_total = :open_ms_total, "
                                   "open_ms_max = :open_ms_max WHERE id = :id");
        bindSession(update, session);
        update.bindInt(":id", *id);
        if (!update.run(e)) return false;
        if (conn.changes() == 1) return true;
        // The row is gone (the store was replaced, or pruned): the session starts a new row.
    }
    db::Statement insert(conn, "INSERT INTO session(day, seconds, ended, app_version, os, cpu, cpu_threads, ram_gib, "
                               "cpu_user_s, cpu_sys_s, peak_rss_mib, opens, open_ms_total, open_ms_max) VALUES(:day, "
                               ":seconds, :ended, :app_version, :os, :cpu, :cpu_threads, :ram_gib, :cpu_user_s, "
                               ":cpu_sys_s, :peak_rss_mib, :opens, :open_ms_total, :open_ms_max)");
    bindSession(insert, session);
    if (!insert.run(e)) return false;
    *id = conn.lastInsertRowid();
    return true;
}

bool putCounts(db::Connection &conn, std::int64_t id, const std::vector<Count> &counts, db::Error *e)
{
    {
        db::Statement clear(conn, "DELETE FROM \"count\" WHERE session = ?1");
        clear.bindInt(1, id);
        if (!clear.run(e)) return false;
    }
    db::Statement insert(conn, "INSERT INTO \"count\"(session, kind, key, n) VALUES(?1, ?2, ?3, ?4)");
    for (const Count &count : counts) {
        insert.reset();
        insert.bindInt(1, id).bindInt(2, count.kind).bindText(3, count.key).bindInt(4, count.n);
        if (!insert.run(e)) return false;
    }
    return true;
}

bool putScenes(db::Connection &conn, std::int64_t id, const std::vector<Scene> &scenes, db::Error *e)
{
    db::Statement put(conn, "INSERT OR REPLACE INTO scene(session, ordinal, nodes, meshes, lights, cameras, particles, "
                            "decals, other, materials, triangles, rss_mib, gpu_pool_mib, gi_on, gi_tier, atom_on, "
                            "gi_pushes, gi_resolves, gi_settles, gi_settle_frames_total, gi_settle_frames_max) "
                            "VALUES(?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12, ?13, ?14, ?15, ?16, ?17, ?18, ?19, "
                            "?20, ?21)");
    for (const Scene &s : scenes) {
        put.reset();
        put.bindInt(1, id).bindInt(2, s.ordinal);
        int i = 3;
        for (const Scene::Int *v : {&s.nodes, &s.meshes, &s.lights, &s.cameras, &s.particles, &s.decals, &s.other,
                                    &s.materials, &s.triangles})
            bindOptional(put, i++, *v);
        bindOptional(put, i++, s.rssMib);
        bindOptional(put, i++, s.gpuPoolMib);
        for (const Scene::Int *v : {&s.giOn, &s.giTier, &s.atomOn, &s.giPushes, &s.giResolves, &s.giSettles,
                                    &s.giSettleFramesTotal, &s.giSettleFramesMax})
            bindOptional(put, i++, *v);
        if (!put.run(e)) return false;
    }
    return true;
}

/// The kept opens' timelines, replaced whole (absolute: the session's list so far).
bool putOpens(db::Connection &conn, std::int64_t id, const std::vector<Open> &opens, db::Error *e)
{
    {
        db::Statement clear(conn, "DELETE FROM open_stage WHERE session = ?1");
        clear.bindInt(1, id);
        if (!clear.run(e)) return false;
    }
    db::Statement insert(conn, "INSERT INTO open_stage(session, open_ordinal, entry, stage, ms, items) "
                               "VALUES(?1, ?2, ?3, ?4, ?5, ?6)");
    for (std::size_t o = 0; o < opens.size(); ++o) {
        for (std::size_t n = 0; n < opens[o].size(); ++n) {
            const OpenEntry &entry = opens[o][n];
            insert.reset();
            insert.bindInt(1, id).bindInt(2, std::int64_t(o)).bindInt(3, std::int64_t(n)).bindText(4, entry.stage)
                .bindReal(5, entry.ms);
            bindOptional(insert, 6, entry.items);
            if (!insert.run(e)) return false;
        }
    }
    return true;
}

// THE ENGINE's COLUMNS, each named once (the session row's stage-2 columns, EngineFacts' members).
template <typename T>
struct Column
{
    const char *name = nullptr;
    std::optional<T> EngineFacts::*member = nullptr;
};
const Column<std::string> kTextColumns[] = {
    {"gpu_vendor", &EngineFacts::gpuVendor}, {"gpu_device", &EngineFacts::gpuDevice},
    {"gpu_driver", &EngineFacts::gpuDriver}, {"vk_api", &EngineFacts::vkApi},
    {"vr_runtime", &EngineFacts::vrRuntime}, {"vr_system", &EngineFacts::vrSystem}};
const Column<double> kRealColumns[] = {
    {"vram_mib", &EngineFacts::vramMib}, {"end_rss_mib", &EngineFacts::endRssMib},
    {"end_gpu_pool_mib", &EngineFacts::endGpuPoolMib}, {"max_gpu_pool_mib", &EngineFacts::maxGpuPoolMib},
    {"index_gate_ms", &EngineFacts::indexGateMs}, {"gate_ms", &EngineFacts::gateMs},
    {"first_present_ms", &EngineFacts::firstPresentMs}, {"worst_frame_ms", &EngineFacts::worstFrameMs},
    {"vr_refresh_hz", &EngineFacts::vrRefreshHz}};
const Column<std::int64_t> kIntColumns[] = {
    {"report_feedback", &EngineFacts::reportFeedback}, {"report_dropped", &EngineFacts::reportDropped},
    {"async_completed", &EngineFacts::asyncCompleted}, {"async_failed", &EngineFacts::asyncFailed},
    {"cache_bytes", &EngineFacts::cacheBytes}, {"cache_files", &EngineFacts::cacheFiles},
    {"pipeline_reason", &EngineFacts::pipelineReason}, {"seed_state", &EngineFacts::seedState},
    {"compute_rejected", &EngineFacts::computeRejected}, {"compute_stale", &EngineFacts::computeStale},
    {"index_built", &EngineFacts::indexBuilt}, {"gate_pass_ran", &EngineFacts::gatePassRan},
    {"frames_rendered", &EngineFacts::framesRendered}, {"slow_frames", &EngineFacts::slowFrames},
    {"engine_errors", &EngineFacts::engineErrors}, {"engine_errors_suppressed", &EngineFacts::engineErrorsSuppressed},
    {"frames_with_error", &EngineFacts::framesWithError}, {"messages_refused", &EngineFacts::messagesRefused},
    {"device_lost", &EngineFacts::deviceLost}, {"gpu_fault", &EngineFacts::gpuFault},
    {"validation_active", &EngineFacts::validationActive}, {"ui_stalls", &EngineFacts::uiStalls},
    {"vr_available", &EngineFacts::vrAvailable}};

/// The session row's engine columns (every one of them: an unmeasured one is written NULL), then its four child tables
/// replaced: the facts are ABSOLUTE, the newest read of the whole session.
bool putEngine(db::Connection &conn, std::int64_t id, const EngineFacts &f, db::Error *e)
{
    std::string sql = "UPDATE session SET ";
    const auto set = [&sql](const char *name) { sql += std::string(sql.back() == ' ' ? "" : ", ") + name + " = :" + name; };
    for (const auto &c : kTextColumns) set(c.name);
    for (const auto &c : kRealColumns) set(c.name);
    for (const auto &c : kIntColumns) set(c.name);
    sql += " WHERE id = :id";
    {
        db::Statement update(conn, sql);
        const auto key = [](const char *name) { return std::string(":") + name; };
        for (const auto &c : kTextColumns) {
            if (const auto &v = f.*c.member) update.bindText(key(c.name), *v);
            else update.bindNull(key(c.name));
        }
        for (const auto &c : kRealColumns) bindOptional(update, key(c.name), f.*c.member);
        for (const auto &c : kIntColumns) {
            if (const auto &v = f.*c.member) update.bindInt(key(c.name), *v);
            else update.bindNull(key(c.name));
        }
        update.bindInt(":id", id);
        if (!update.run(e)) return false;
    }
    for (const char *table : {"compile", "compile_miss", "cache_layer", "gate_phase"}) {
        db::Statement clear(conn, std::string("DELETE FROM ") + table + " WHERE session = ?1");
        clear.bindInt(1, id);
        if (!clear.run(e)) return false;
    }
    db::Statement compile(conn, "INSERT INTO compile(session, kind, outcome, n, ms, host_ms) VALUES(?1, ?2, ?3, ?4, ?5, ?6)");
    for (const CompileRow &r : f.compile) {
        compile.reset();
        compile.bindInt(1, id).bindInt(2, r.kind).bindInt(3, r.outcome).bindInt(4, r.n).bindReal(5, r.ms).bindReal(6, r.hostMs);
        if (!compile.run(e)) return false;
    }
    db::Statement miss(conn, "INSERT INTO compile_miss(session, kind, reason, n, ms) VALUES(?1, ?2, ?3, ?4, ?5)");
    for (const CompileMissRow &r : f.compileMiss) {
        miss.reset();
        miss.bindInt(1, id).bindInt(2, r.kind).bindInt(3, r.reason).bindInt(4, r.n).bindReal(5, r.ms);
        if (!miss.run(e)) return false;
    }
    db::Statement layer(conn, "INSERT INTO cache_layer(session, layer, bytes, read_ms, load_ms, loaded) "
                              "VALUES(?1, ?2, ?3, ?4, ?5, ?6)");
    for (const CacheLayerRow &r : f.cacheLayers) {
        layer.reset();
        layer.bindInt(1, id).bindInt(2, r.layer).bindInt(3, r.bytes).bindReal(4, r.readMs).bindReal(5, r.loadMs)
            .bindInt(6, r.loaded ? 1 : 0);
        if (!layer.run(e)) return false;
    }
    db::Statement phase(conn, "INSERT INTO gate_phase(session, ordinal, name, ended, frames, compiled, ms) "
                              "VALUES(?1, ?2, ?3, ?4, ?5, ?6, ?7)");
    for (const GatePhaseRow &r : f.gatePhases) {
        phase.reset();
        phase.bindInt(1, id).bindInt(2, r.ordinal).bindInt(3, r.name).bindInt(4, r.ended).bindInt(5, r.frames)
            .bindInt(6, r.compiled).bindReal(7, r.ms);
        if (!phase.run(e)) return false;
    }
    return true;
}

/// THE PRUNE: every session older than the newest kSessionsKept goes, with every child row.
bool prune(db::Connection &conn, db::Error *e)
{
    std::int64_t oldestKept = 0;
    {
        db::Statement nth(conn, "SELECT id FROM session ORDER BY id DESC LIMIT 1 OFFSET ?1");
        nth.bindInt(1, kSessionsKept - 1);
        const bool row = nth.step(e);
        if (*e) return false;
        if (!row) return true;
        oldestKept = nth.int64(0);
    }
    for (const char *table : kChildTables) {
        db::Statement drop(conn, std::string("DELETE FROM ") + table + " WHERE session < ?1");
        drop.bindInt(1, oldestKept);
        if (!drop.run(e)) return false;
    }
    db::Statement drop(conn, "DELETE FROM session WHERE id < ?1");
    drop.bindInt(1, oldestKept);
    return drop.run(e);
}

std::int64_t readOne(db::Connection &conn, const char *sql, db::Error *e)
{
    db::Statement s(conn, sql);
    return s.step(e) ? s.int64(0) : 0;
}

}   // namespace

bool write(const std::string &path, const Record &record, std::int64_t *sessionId, Stored *stored, std::string *error)
{
    std::error_code made;
    std::filesystem::create_directories(std::filesystem::path(path).parent_path(), made);
    if (made) {
        if (error) *error = "the store's folder cannot be made: " + made.message();
        return false;
    }
    db::Error e;
    db::Connection conn = openStore(path, &e);
    if (e) return failed(e, error);
    if (!schemaReady(conn, path, error)) return false;

    std::int64_t id = sessionId ? *sessionId : 0;
    {
        db::Transaction tx(conn, "usage write");
        if (!putSession(conn, record.session, &id, &e)) return failed(e, error);
        if (!putCounts(conn, id, record.counts, &e)) return failed(e, error);
        if (!putScenes(conn, id, record.scenes, &e)) return failed(e, error);
        if (!putOpens(conn, id, record.opens, &e)) return failed(e, error);
        if (record.engine && !putEngine(conn, id, *record.engine, &e)) return failed(e, error);
        if (!prune(conn, &e)) return failed(e, error);
        if (!tx.commit(&e)) return failed(e, error);
    }
    if (sessionId) *sessionId = id;
    if (stored) {
        // Read after the commit: a failed read here leaves `stored` as it was (nothing is written after it).
        const std::int64_t sessions = readOne(conn, "SELECT COUNT(*) FROM session", &e);
        const std::int64_t pages = e.code ? 0 : readOne(conn, "PRAGMA page_count", &e);
        const std::int64_t pageBytes = e.code ? 0 : readOne(conn, "PRAGMA page_size", &e);
        if (!e) *stored = Stored{sessions, pages * pageBytes};
    }
    return true;
}

}   // namespace usage
