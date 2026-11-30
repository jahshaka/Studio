/**************************************************************************
This file is part of JahshakaVR, VR Authoring Toolkit
http://www.jahshaka.com
Copyright (c) 2016-2026 EXEDOS LLC (www.exedos.com)

This is free software: you may copy, redistribute
and/or modify it under the terms of the MIT License

For more information see the LICENSE file
*************************************************************************/

// usage.release_records_nothing and usage.debug_twin (USAGE-STATS-1 stage 1; the owner's ruling 3) — ONE body, two
// targets that compile the usage sources themselves (tests/usage/CMakeLists.txt):
//   RELEASE (NDEBUG defined whatever the tree's configuration: UsageTally::kRecords false): a service built NOT driven
//     on a scratch store folder is off; setEnabled(true) answers false; 10 notes leave the summary its OFF shape;
//     sceneClosing + sessionEnded + the pool's drain leave NO store folder.
//   THE DEBUG TWIN (no NDEBUG: kRecords true; registered only in a recording configuration), the CONTROL and the OFF arm:
//     (a) NOT driven: ON from construction, the notes counted, and the two writes leave the store with ONE session row,
//         ended = 1, the CPU times read, peak_rss_mib > 0, the machine filled, ONE scene row (the close's);
//     (b) DRIVEN and never enabled: the notes count nothing and the two writes leave NO store folder.

#include "services/usageservice.h"

#include "data/db/connection.h"
#include "data/db/statement.h"

#include <QCoreApplication>
#include <QThreadPool>

#include <cstdio>
#include <filesystem>
#include <string>

namespace {

// WHICH ROW THIS BINARY IS comes from its COMPILE (NDEBUG), never from UsageTally::kRecords - the switch under test: a
// switch forced on in the Release target must red the Release row, not turn it into the twin.
#ifdef NDEBUG
constexpr bool kReleaseRow = true;
#else
constexpr bool kReleaseRow = false;
#endif

int failures = 0;
void check(bool ok, const std::string &what)
{
    std::printf("%s %s\n", ok ? "ok:  " : "FAIL:", what.c_str());
    std::fflush(stdout);
    if (!ok) ++failures;
}

std::string freshDir(const char *name)
{
    const std::filesystem::path dir = std::filesystem::current_path() / name;
    std::error_code ignored;
    std::filesystem::remove_all(dir, ignored);
    return dir.string();
}

void tenNotes(UsageService &service)
{
    static const char *const kKeys[] = {"a", "b", "c", "d", "e"};
    for (const char *k : kKeys) {
        service.tally().note(UsageTally::Kind::Action, k);
        service.tally().note(UsageTally::Kind::Verb, k);
    }
}

/// The two writes a session makes, then the drain shutdown step 2 runs.
void bothWrites(UsageService &service)
{
    service.sceneClosing();
    service.sessionEnded();
    QThreadPool::globalInstance()->waitForDone();
}

std::int64_t one(db::Connection &conn, const char *sql)
{
    db::Error e;
    db::Statement s(conn, sql);
    if (!s.step(&e)) return -1;
    return s.int64(0);
}

}   // namespace

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    const char *row = kReleaseRow ? "usage.release_records_nothing" : "usage.debug_twin";
    auto noScene = [] { return iris::ScenePtr(); };

    if constexpr (kReleaseRow) {
        check(!UsageTally::kRecords, "the Release compile's switch is OFF (UsageTally::kRecords false)");
        const std::string dir = freshDir("usage-release");
        UsageService service(false, QString::fromStdString(dir), noScene);
        check(!service.enabled(), "a Release build's person session is OFF from construction");
        check(!service.setEnabled(true) && !service.enabled(), "setEnabled(true) answers false and records nothing");
        tenNotes(service);
        const QVariantMap s = service.summary();
        check(s.size() == 3 && s.value("records").toBool() == false && !s.contains("counts"),
              "10 notes later the summary is the OFF shape {enabled, records: false, driven} (" + std::to_string(s.size()) + " keys)");
        bothWrites(service);
        check(!std::filesystem::exists(dir), "sceneClosing + sessionEnded + the pool's drain leave NO store folder");
    } else {
        check(UsageTally::kRecords, "the Debug compile's switch is ON (UsageTally::kRecords true)");
        // (a) the CONTROL: a person's Debug session.
        const std::string dir = freshDir("usage-twin-on");
        {
            UsageService service(false, QString::fromStdString(dir), noScene);
            check(service.enabled(), "(a) a Debug person's session is ON from construction");
            tenNotes(service);
            const QVariantMap counts = service.summary().value("counts").toMap();
            check(counts.value("action").toMap().size() == 5 && counts.value("verb").toMap().value("a").toLongLong() == 1,
                  "(a) the notes are counted (5 action keys, verb a = 1)");
            bothWrites(service);
        }
        const std::string path = dir + "/usage.db";
        check(std::filesystem::exists(path), "(a) the two writes made the store");
        db::Error e;
        db::Options options;
        options.name = "usage.debug_twin";
        db::Connection conn = db::Connection::open(path, options, &e);
        check(one(conn, "SELECT COUNT(*) FROM session") == 1 && one(conn, "SELECT ended FROM session") == 1,
              "(a) ONE session row, ended = 1");
        // (a 20-ms process can read 0 s of user CPU: the unit's law is that the session end TOOK the reading; the
        // app's boot, seconds of CPU, holds cpu_user_s > 0 in usage.session_rows)
        check(one(conn, "SELECT cpu_user_s IS NOT NULL AND cpu_sys_s IS NOT NULL AND peak_rss_mib > 0 FROM session") == 1,
              "(a) the session end's getrusage: cpu_user_s and cpu_sys_s read, peak_rss_mib > 0");
        check(one(conn, "SELECT cpu_threads > 0 AND ram_gib >= 1 AND length(os) BETWEEN 1 AND 128 FROM session") == 1,
              "(a) the machine filled (threads, RAM, OS <= 128 bytes)");
        check(one(conn, "SELECT COUNT(*) FROM scene") == 1, "(a) ONE scene row (the close's; no scene open at the end)");
        check(one(conn, "SELECT COUNT(*) FROM \"count\"") == 10, "(a) the 10 notes' count rows");

        // (b) the OFF arm: a driven session never enabled.
        const std::string off = freshDir("usage-twin-off");
        {
            UsageService service(true, QString::fromStdString(off), noScene);
            check(!service.enabled() && service.driven(), "(b) a driven session is OFF at construction");
            tenNotes(service);
            check(service.summary().size() == 3, "(b) 10 notes later the summary is the OFF shape");
            bothWrites(service);
        }
        check(!std::filesystem::exists(off), "(b) the two writes leave NO store folder");
        std::error_code ignored;
        std::filesystem::remove_all(dir, ignored);
    }

    if (failures) {
        std::printf("%s: FAILED (%d)\n", row, failures);
        return 1;
    }
    std::printf("%s: PASSED\n", row);
    return 0;
}
