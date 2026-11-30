/**************************************************************************
This file is part of JahshakaVR, VR Authoring Toolkit
http://www.jahshaka.com
Copyright (c) 2016-2026 EXEDOS LLC (www.exedos.com)

This is free software: you may copy, redistribute
and/or modify it under the terms of the MIT License

For more information see the LICENSE file
*************************************************************************/

// usage.session_live (USAGE-STATS-1 stage 2; card) — ONE boot of the app on the card's Vulkan over MCP (an MCP session
// keeps its event loop, so app.quit reaches shutdown step 1: test_usage_session_rows.cpp's header says why a --script
// run cannot): the session's script (argv[1], scripts/usage_session_live.js, ONE run_script) opens the door, creates the
// "world" template and closes it; then app.quit. Then the store, read through
// the db layer - the session end's ONE engine request and its free reads reached it:
//   vram_mib > 0 (the device's local heaps), end_gpu_pool_mib > 0 (the request's memory read), compile rows > 0 (its
//   compile report), 4 cache_layer rows (the boot's four layer reads), device_lost = 0;
//   CONTROL above zero: the compile rows' summed n.
// Runs in its warm fresh home (HOME / JAHSHAKA_DATA_ROOT from the row's environment).

#include "../support/mcpharness.h"

#include "data/db/connection.h"
#include "data/db/statement.h"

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

double real(db::Connection &conn, const char *sql)
{
    db::Error e;
    db::Statement s(conn, sql);
    if (!s.step(&e)) return -1.0;
    return s.real(0);
}

int verdict()
{
    if (failures) {
        std::printf("usage.session_live: FAILED (%d)\n", failures);
        return 1;
    }
    std::printf("usage.session_live: PASSED\n");
    return 0;
}

}   // namespace

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    if (argc != 2) {
        check(false, "usage: test_usage_session_live <usage_session_live.js>");
        return verdict();
    }
    seedSettings(QStringLiteral(JAHSHAKA_BINARY));
    const std::string store = qEnvironmentVariable("JAHSHAKA_DATA_ROOT").toStdString() + "/usage/usage.db";

    {
        QProcess jahshaka;
        QString token;
        QByteArray log;
        const quint16 port = freePort();
        const bool booted = spawn(jahshaka, port, &token, &log);
        check(booted, "the app booted on the card and printed its MCP token");
        if (!booted) return verdict();
        McpClient mcp;
        mcp.url = QUrl(QStringLiteral("http://127.0.0.1:%1/mcp").arg(port));
        mcp.token = token;
        mcp.attach(jahshaka, log);
        mcp.clientName = QStringLiteral("usage-session-live");
        mcp.initialize();

        // THE SESSION is the row's script (its verbs are what selects the row): one run_script, its answer checked.
        QFile file(QString::fromLocal8Bit(argv[1]));
        check(file.open(QIODevice::ReadOnly), "the session's script opens: " + std::string(argv[1]));
        const QJsonObject answer = QJsonDocument::fromJson(mcp.string(QString::fromUtf8(file.readAll())).toUtf8()).object();
        check(answer.value(QStringLiteral("opened")).toBool(), "the session door opens");
        check(answer.value(QStringLiteral("created")).toBool(), "the world template is created");
        check(answer.value(QStringLiteral("closed")).toBool(), "...and closed");
        check(quitAndReap(mcp, jahshaka, log), "app.quit ends the app with code 0");
    }

    check(std::filesystem::exists(store), "the session wrote the store: " + store);
    db::Error e;
    db::Options options;
    options.readOnly = true;
    options.name = "usage.session_live";
    db::Connection conn = db::Connection::open(store, options, &e);
    check(conn.isOpen(), "the store opens");
    check(real(conn, "SELECT COUNT(*) FROM session") == 1.0 && real(conn, "SELECT ended FROM session") == 1.0,
          "ONE session row, ended = 1");
    const double vram = real(conn, "SELECT vram_mib FROM session");
    check(vram > 0.0, "vram_mib " + std::to_string(vram) + " > 0 (the device's local heaps)");
    const double pool = real(conn, "SELECT end_gpu_pool_mib FROM session");
    check(pool > 0.0, "end_gpu_pool_mib " + std::to_string(pool) + " > 0 (the request's memory read)");
    const double rows = real(conn, "SELECT COUNT(*) FROM compile");
    const double compiled = real(conn, "SELECT COALESCE(SUM(n), 0) FROM compile");
    check(rows > 0.0 && compiled > 0.0, "compile rows " + std::to_string(int(rows)) + " > 0, their summed n " +
                                            std::to_string(int(compiled)) + " > 0 (CONTROL)");
    const double layers = real(conn, "SELECT COUNT(*) FROM cache_layer");
    check(layers == 4.0, "4 cache_layer rows (" + std::to_string(int(layers)) + ")");
    check(real(conn, "SELECT device_lost FROM session") == 0.0, "device_lost = 0");
    std::printf("info: the session rendered %d frame(s) (frames_rendered: the row's FRAMES)\n",
                int(real(conn, "SELECT frames_rendered FROM session")));
    return verdict();
}
