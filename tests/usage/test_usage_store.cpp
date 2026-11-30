/**************************************************************************
This file is part of JahshakaVR, VR Authoring Toolkit
http://www.jahshaka.com
Copyright (c) 2016-2026 EXEDOS LLC (www.exedos.com)

This is free software: you may copy, redistribute
and/or modify it under the terms of the MIT License

For more information see the LICENSE file
*************************************************************************/

// usage.store (USAGE-STATS-1 stage 1) — the usage store (src/data/usagestore.h) alone, on scratch files of its own:
//   1. ABSOLUTE: two writes of one session leave the second's rows (its counts replaced, its session row updated);
//   2. ONE TRANSACTION: a write whose LAST count row fails (a PRIMARY KEY conflict: the store's keys are texts, so the
//      failing row repeats the first row's key) answers false with SQLite's text and leaves the previous CONTENT
//      equal - an ordered dump of every table the write touches, never the file's bytes (a rolled-back unit may still
//      touch pages);
//   3. THE BOUND: 205 sessions written leave exactly the newest 200, and no child row of a pruned session;
//   4. THE SIZE: 200 worst-case sessions (THE BOUND's derivation re-derived with verbs counted, the lead's ruling
//      2026-11-30: 224 + 621 count keys, 36 compile, 18 miss, 4 layer, 16 phase, 64 scene and 64 x 32 open rows each)
//      give a file <= 50,110,000 bytes; the size and the worst write's ms PRINTED (a wall time is never a row's bar:
//      the stage's report reads it against the quit's 3-s drain). The scene rows (every column) and the opens'
//      timelines go through the write; the engine's child tables are filled through the layer beside each write;
//      one more session then proves the prune reaches every child table.
//   CONTROL above zero: after the size arm's writes, `SELECT COUNT(*) FROM session` = 200.

#include "data/usagestore.h"

#include "data/db/connection.h"
#include "data/db/statement.h"
#include "data/db/transaction.h"

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

namespace {

int failures = 0;
void check(bool ok, const std::string &what)
{
    std::printf("%s %s\n", ok ? "ok:  " : "FAIL:", what.c_str());
    std::fflush(stdout);
    if (!ok) ++failures;
}

std::string scratch(const char *name)
{
    const std::string path = (std::filesystem::current_path() / name).string();
    std::error_code ignored;
    std::filesystem::remove(path, ignored);
    std::filesystem::remove(path + "-journal", ignored);
    return path;
}

db::Connection openRead(const std::string &path)
{
    db::Error e;
    db::Options options;
    options.name = "usage.store test";
    return db::Connection::open(path, options, &e);
}

std::int64_t one(db::Connection &conn, const std::string &sql)
{
    db::Error e;
    db::Statement s(conn, sql);
    if (!s.step(&e)) return -1;
    return s.int64(0);
}

/// Every row the store's write touches, in key order, as text.
std::string dump(const std::string &path)
{
    db::Connection conn = openRead(path);
    std::string out;
    const char *const queries[] = {
        "SELECT quote(id)||'|'||quote(day)||'|'||quote(seconds)||'|'||quote(ended)||'|'||quote(app_version)||'|'||"
        "quote(os)||'|'||quote(cpu)||'|'||quote(cpu_threads)||'|'||quote(ram_gib)||'|'||quote(cpu_user_s)||'|'||"
        "quote(cpu_sys_s)||'|'||quote(peak_rss_mib) FROM session ORDER BY id",
        "SELECT quote(session)||'|'||quote(kind)||'|'||quote(key)||'|'||quote(n) FROM \"count\" "
        "ORDER BY session, kind, key",
        "SELECT quote(session)||'|'||quote(ordinal) FROM scene ORDER BY session, ordinal"};
    for (const char *sql : queries) {
        db::Error e;
        db::Statement s(conn, sql);
        while (s.step(&e)) out += s.text(0) + "\n";
        if (e) out += "READ FAILED: " + e.message + "\n";
        out += "--\n";
    }
    return out;
}

usage::Record record(const std::string &day, double seconds, std::vector<usage::Count> counts, int scenes)
{
    usage::Record r;
    r.session.day = day;
    r.session.seconds = seconds;
    r.session.appVersion = "test";
    r.session.machine = {"TestOS 1 / kernel 1", "Test CPU", 8, 16};
    r.counts = std::move(counts);
    for (int i = 0; i < scenes; ++i) r.scenes.push_back({i});
    return r;
}

std::string key(const char *stem, int i)
{
    std::string k = std::string(stem) + "." + std::to_string(i);
    k.resize(64, 'x');   // THE BOUND's ~100 B a count row: a 64-byte key
    return k;
}

/// The worst session's rows of the tables stage 1's store has no writer for yet, through the layer.
bool fillWorstChildren(const std::string &path, std::int64_t session)
{
    db::Connection conn = openRead(path);
    db::Error e;
    db::Transaction tx(conn, "usage.store worst children");
    // (session, a, b) rows of one table, one prepared statement reused: ?1 session, ?2 and ?3 the key's other columns
    auto fill = [&](const char *sql, int as, int bs) {
        db::Statement s(conn, sql);
        for (int a = 0; a < as; ++a)
            for (int b = 0; b < bs; ++b) {
                s.reset();
                s.bindInt(1, session).bindInt(2, a).bindInt(3, b);
                if (!s.run(&e)) return false;
            }
        return true;
    };
    return fill("INSERT INTO compile VALUES(?1, ?2, ?3, 123456, 98765.4321, 12345.678)", 6, 6)
        && fill("INSERT INTO compile_miss VALUES(?1, ?2, ?3, 123456, 98765.4321)", 6, 3)
        && fill("INSERT INTO cache_layer VALUES(?1, ?2 + ?3, 268435456, 123.456, 789.012, 1)", 1, 4)
        && fill("INSERT INTO gate_phase VALUES(?1, ?2 + ?3, 3, 2, 1234, 567, 8901.234)", 1, 16)
        && tx.commit(&e);
}

/// The worst scene row (every column measured, wide values) and the worst open (32 entries, a long stage name).
usage::Scene worstScene(int ordinal)
{
    usage::Scene s;
    s.ordinal = ordinal;
    for (usage::Scene::Int *v : {&s.nodes, &s.meshes, &s.lights, &s.cameras, &s.particles, &s.decals, &s.other,
                                 &s.materials, &s.triangles, &s.giOn, &s.giTier, &s.atomOn, &s.giPushes, &s.giResolves,
                                 &s.giSettles, &s.giSettleFramesTotal, &s.giSettleFramesMax})
        *v = 123456789;
    s.rssMib = 23456.789;
    s.gpuPoolMib = 12345.678;
    return s;
}
usage::Open worstOpen()
{
    usage::Open open;
    for (int n = 0; n < usage::kEntriesPerOpen; ++n)
        open.push_back({"counter:boundaryFrame:install.x", 12345.678, std::int64_t(123456)});
    return open;
}

}   // namespace

int main()
{
    // 1. ABSOLUTE
    {
        const std::string path = scratch("usage-absolute.db");
        std::int64_t id = 0;
        std::string error;
        const bool first = usage::write(path, record("2026-11-30", 1.0, {{0, "a", 1}, {0, "b", 2}}, 1), &id, nullptr, &error);
        const std::int64_t firstId = id;
        usage::Stored stored;
        const bool second = usage::write(path, record("2026-11-30", 2.0, {{0, "a", 5}}, 2), &id, &stored, &error);
        db::Connection conn = openRead(path);
        check(first && second && firstId > 0 && id == firstId, "1: two writes of one session keep its id (" + std::to_string(id) + ")");
        check(one(conn, "SELECT COUNT(*) FROM session") == 1, "1: ONE session row");
        check(one(conn, "SELECT COUNT(*) FROM \"count\"") == 1 && one(conn, "SELECT n FROM \"count\" WHERE key = 'a'") == 5,
              "1: the second write's counts replaced the first's ({a: 5} only)");
        check(one(conn, "SELECT COUNT(*) FROM scene") == 2, "1: the second write's two scene rows");
        check(stored.sessions == 1 && stored.bytes > 0, "1: the write reports what the store holds: 1 session, "
                                                            + std::to_string(stored.bytes) + " bytes");
        check(one(conn, "SELECT value FROM meta WHERE key = 'schema_version'") == usage::kSchemaVersion,
              "1: the store is at schema version 1");
    }

    // 2. ONE TRANSACTION
    {
        const std::string path = scratch("usage-transaction.db");
        std::int64_t id = 0;
        std::string error;
        const bool good = usage::write(path, record("2026-11-30", 1.0, {{0, "a", 1}, {1, "b", 2}}, 1), &id, nullptr, &error);
        const std::string before = dump(path);
        // The bad write moves the session row, replaces the counts with new keys and adds scenes: any statement of it
        // that landed shows in the dump. Its LAST count row repeats its first's (kind, key): the PRIMARY KEY fails there.
        error.clear();
        std::int64_t badId = id;
        const bool bad = usage::write(path, record("2026-12-01", 9.0, {{2, "c", 7}, {3, "d", 8}, {2, "c", 9}}, 3), &badId,
                                      nullptr, &error);
        const std::string after = dump(path);
        check(good && !bad && !error.empty(), "2: a write whose last count row fails answers false, with SQLite's text: " + error);
        check(before == after, "2: ...and the previous content stands (an ordered dump of session, count and scene)");
        if (before != after) std::printf("before:\n%safter:\n%s", before.c_str(), after.c_str());
    }

    // 3. THE BOUND
    {
        const std::string path = scratch("usage-bound.db");
        bool all = true;
        for (int s = 0; s < usage::kSessionsKept + 5; ++s) {
            std::int64_t id = 0;
            std::string error;
            all &= usage::write(path, record("2026-11-30", s, {{0, "k", s}}, 1), &id, nullptr, &error);
        }
        db::Connection conn = openRead(path);
        const std::int64_t kept = one(conn, "SELECT COUNT(*) FROM session");
        const std::int64_t oldest = one(conn, "SELECT MIN(id) FROM session");
        check(all && kept == usage::kSessionsKept, "3: 205 sessions written leave " + std::to_string(kept) + " (the newest 200)");
        check(oldest == 6 && one(conn, "SELECT MAX(id) FROM session") == 205, "3: ...the newest: ids 6..205 (oldest "
                                                                                  + std::to_string(oldest) + ")");
        check(one(conn, "SELECT COUNT(*) FROM \"count\" WHERE session < 6") == 0
                  && one(conn, "SELECT COUNT(*) FROM scene WHERE session < 6") == 0,
              "3: no count or scene row of a pruned session");
        check(one(conn, "SELECT COUNT(*) FROM \"count\"") == usage::kSessionsKept, "3: one count row a kept session");
    }

    // 4. THE SIZE (and the prune over every child table)
    {
        const std::string path = scratch("usage-size.db");
        std::vector<usage::Count> worst;
        for (int i = 0; i < 150; ++i) worst.push_back({0, key("action", i), 123456});
        for (int i = 0; i < 30; ++i) worst.push_back({1, key("edit", i), 123456});
        for (int i = 0; i < 30; ++i) worst.push_back({2, key("edit", i), 123456});
        for (int i = 0; i < 7; ++i) worst.push_back({3, key("space", i), 123456});
        for (int i = 0; i < 7; ++i) worst.push_back({4, key("space", i), 123456789});
        for (int i = 0; i < 621; ++i) worst.push_back({5, key("verb", i), 123456});
        bool all = true;
        double worstMs = 0.0;
        for (int s = 0; s < usage::kSessionsKept; ++s) {
            std::int64_t id = 0;
            std::string error;
            usage::Record r = record("2026-11-30", 86399.5, worst, usage::kScenesPerSession);
            r.session.ended = true;
            r.session.cpuUserS = 12345.678;
            r.session.cpuSysS = 1234.567;
            r.session.peakRssMib = 23456.789;
            r.session.opens = 123456;
            r.session.openMsTotal = 123456789.0;
            r.session.openMsMax = 12345.678;
            for (usage::Scene &scene : r.scenes) scene = worstScene(scene.ordinal);
            r.opens.assign(std::size_t(usage::kOpensPerSession), worstOpen());
            const auto t0 = std::chrono::steady_clock::now();
            all &= usage::write(path, r, &id, nullptr, &error);
            const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
            if (ms > worstMs) worstMs = ms;
            all &= fillWorstChildren(path, id);
        }
        std::error_code sized;
        const std::int64_t bytes = std::int64_t(std::filesystem::file_size(path, sized));
        db::Connection conn = openRead(path);
        check(all, "4: 200 worst-case sessions written (" + std::to_string(worst.size()) + " count keys, 64 scenes, the "
                       "other tables' worst rows each)");
        check(one(conn, "SELECT COUNT(*) FROM session") == usage::kSessionsKept, "4: CONTROL: SELECT COUNT(*) FROM session = 200");
        check(one(conn, "SELECT COUNT(*) FROM open_stage") == std::int64_t(usage::kSessionsKept) * 64 * 32,
              "4: CONTROL: 409,600 open_stage rows stand");
        check(!sized && bytes > 0 && bytes <= usage::kWorstStoreBytes,
              "4: the worst store is " + std::to_string(bytes) + " bytes <= " + std::to_string(usage::kWorstStoreBytes));
        std::printf("usage.store: worst store %lld bytes, worst write %.1f ms (%zu count + 64 scene rows)\n",
                    static_cast<long long>(bytes), worstMs, worst.size());

        std::int64_t id = 0;
        std::string error;
        conn = db::Connection();
        const bool more = usage::write(path, record("2026-12-01", 1.0, {{0, "k", 1}}, 1), &id, nullptr, &error);
        conn = openRead(path);
        std::int64_t left = 0;
        for (const char *table : {"compile", "compile_miss", "cache_layer", "gate_phase", "scene", "open_stage", "\"count\""})
            left += one(conn, std::string("SELECT COUNT(*) FROM ") + table + " WHERE session = 1");
        check(more && one(conn, "SELECT COUNT(*) FROM session WHERE id = 1") == 0 && left == 0,
              "4: the 201st session prunes the first with its rows in every child table (" + std::to_string(left) + " left)");
    }

    for (const char *name : {"usage-absolute.db", "usage-transaction.db", "usage-bound.db", "usage-size.db"}) scratch(name);
    if (failures) {
        std::printf("usage.store: FAILED (%d)\n", failures);
        return 1;
    }
    std::printf("usage.store: PASSED\n");
    return 0;
}
