/**************************************************************************
This file is part of JahshakaVR, VR Authoring Toolkit
http://www.jahshaka.com
Copyright (c) 2016-2026 EXEDOS LLC (www.exedos.com)

This is free software: you may copy, redistribute
and/or modify it under the terms of the MIT License

For more information see the LICENSE file
*************************************************************************/

// usage.session_rows (USAGE-STATS-1 stage 1; the start preflight's row c) — ONE headless boot of a driven session
// (--mcp-port --headless: an MCP session keeps its event loop, so app.quit's deferred close reaches the window's close
// and shutdown step 1 - a --script run ends at its script's end through steps 4-8 only, and writes no session end):
// the door opened, a world created and CLOSED, a second created and LEFT OPEN, app.quit. Then the store it left, read
// through the db layer:
//   ONE session row, ended = 1 (the quit reached step 1), cpu_user_s > 0 and peak_rss_mib > 0 (its getrusage), the
//   machine filled (cpu_threads = iris::threadBudget().hardware, ram_gib >= 1, os 1..128 bytes);
//   TWO scene rows: the close's (closeWorld, C1) and the quit's with the world still open (C4).
// Runs in its fresh home (HOME / JAHSHAKA_DATA_ROOT from the row's environment).

#include "../support/mcpharness.h"

#include "data/db/connection.h"
#include "data/db/statement.h"
#include "irisgl/core/threadbudget.h"

#include <cstdio>
#include <filesystem>
#include <string>

using namespace mcpharness;

namespace {

int failures = 0;
void check(bool ok, const std::string &what)
{
    std::printf("%s %s\n", ok ? "ok:  " : "FAIL:", what.c_str());
    std::fflush(stdout);
    if (!ok) ++failures;
}

std::int64_t one(db::Connection &conn, const char *sql)
{
    db::Error e;
    db::Statement s(conn, sql);
    if (!s.step(&e)) return -1;
    return s.int64(0);
}

int verdict()
{
    if (failures) {
        std::printf("usage.session_rows: FAILED (%d)\n", failures);
        return 1;
    }
    std::printf("usage.session_rows: PASSED\n");
    return 0;
}

}   // namespace

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    seedSettings(QStringLiteral(JAHSHAKA_BINARY));
    const std::string store = qEnvironmentVariable("JAHSHAKA_DATA_ROOT").toStdString() + "/usage/usage.db";

    {
        QProcess jahshaka;
        QString token;
        QByteArray log;
        const quint16 port = freePort();
        const bool booted = spawn(jahshaka, port, &token, &log, {QStringLiteral("--headless")});
        check(booted, "the app booted headless and printed its MCP token");
        if (!booted) return verdict();
        McpClient mcp;
        mcp.url = QUrl(QStringLiteral("http://127.0.0.1:%1/mcp").arg(port));
        mcp.token = token;
        mcp.attach(jahshaka, log);
        mcp.clientName = QStringLiteral("usage-session-rows");
        mcp.initialize();

        check(mcp.value(QStringLiteral("usage.setEnabled(true)")).toBool(), "the session door opens");
        check(!mcp.string(QStringLiteral("project.create('usage rows closed')")).isEmpty(), "a first world is created");
        check(mcp.value(QStringLiteral("project.close({discard: true})")).toBool(), "...and closed");
        check(!mcp.string(QStringLiteral("project.create('usage rows open')")).isEmpty(), "a second world is created and left open");
        check(quitAndReap(mcp, jahshaka, log), "app.quit ends the app with code 0");
    }

    check(std::filesystem::exists(store), "the session wrote the store: " + store);
    db::Error e;
    db::Options options;
    options.readOnly = true;
    options.name = "usage.session_rows";
    db::Connection conn = db::Connection::open(store, options, &e);
    check(conn.isOpen(), "the store opens");
    check(one(conn, "SELECT COUNT(*) FROM session") == 1, "ONE session row");
    check(one(conn, "SELECT ended FROM session") == 1, "...ended = 1 (the quit reached shutdown step 1)");
    check(one(conn, "SELECT cpu_user_s > 0 AND peak_rss_mib > 0 FROM session") == 1,
          "...cpu_user_s > 0 and peak_rss_mib > 0 (the session end's getrusage)");
    const std::int64_t threads = one(conn, "SELECT cpu_threads FROM session");
    check(threads == iris::threadBudget().hardware, "...cpu_threads " + std::to_string(threads) + " = the thread budget's hardware");
    check(one(conn, "SELECT ram_gib >= 1 AND length(os) BETWEEN 1 AND 128 FROM session") == 1, "...ram_gib >= 1, os 1..128 bytes");
    const std::int64_t scenes = one(conn, "SELECT COUNT(*) FROM scene");
    check(scenes == 2, "TWO scene rows: the close's and the quit's with the world open (" + std::to_string(scenes) + ")");
    return verdict();
}
