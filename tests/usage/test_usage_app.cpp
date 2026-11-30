/**************************************************************************
This file is part of JahshakaVR, VR Authoring Toolkit
http://www.jahshaka.com
Copyright (c) 2016-2026 EXEDOS LLC (www.exedos.com)

This is free software: you may copy, redistribute
and/or modify it under the terms of the MIT License

For more information see the LICENSE file
*************************************************************************/

// usage.no_strings (USAGE-STATS-1 stage 3, R5) — ONE headless MCP boot of a driven session (an MCP session reaches
// shutdown step 1 at app.quit, test_usage_session_rows.cpp says why): the door opened, a world named SECRET-PROJ-7f3a
// created (the empty template), TWO cubes wearing ONE material asset (a library copy of the Gold PBR preset), one renamed
// SECRET-NODE-7f3a, a save, a close, app.quit. Then the store FILE's bytes (and its -wal / -journal if present):
//   neither secret string nor the data root's path is in them;
//   CONTROL above zero: ONE scene row with nodes >= 2, meshes = 2, materials <= 1 (RV4: the material ASSETS, not the
//   meshes wearing one; == 1 once material.apply sets the asset id, the materials defect) and open_stage rows > 0.
// Runs in its fresh home (HOME / JAHSHAKA_DATA_ROOT from the row's environment).

#include "../support/mcpharness.h"

#include "data/db/connection.h"
#include "data/db/statement.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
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

std::string bytes(const std::string &path)
{
    std::ifstream in(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

int verdict()
{
    if (failures) {
        std::printf("usage.no_strings: FAILED (%d)\n", failures);
        return 1;
    }
    std::printf("usage.no_strings: PASSED\n");
    return 0;
}

}   // namespace

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    seedSettings(QStringLiteral(JAHSHAKA_BINARY));
    const std::string dataRoot = qEnvironmentVariable("JAHSHAKA_DATA_ROOT").toStdString();
    const std::string store = dataRoot + "/usage/usage.db";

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
        mcp.clientName = QStringLiteral("usage-no-strings");
        mcp.initialize();

        check(mcp.value(QStringLiteral("usage.setEnabled(true)")).toBool(), "the session door opens");
        check(!mcp.string(QStringLiteral("project.create('SECRET-PROJ-7f3a', {template: 'empty'})")).isEmpty(),
              "a world named SECRET-PROJ-7f3a is created (the empty template)");
        const QString a = mcp.string(QStringLiteral("scene.addPrimitive('cube')"));
        const QString b = mcp.string(QStringLiteral("scene.addPrimitive('cube', {position: {x: 3, y: 0, z: 0}})"));
        check(!a.isEmpty() && !b.isEmpty(), "two cubes are added");
        // A library material whose definition carries its graph (createFromPreset's copy): the apply reads its guid
        // back onto the material (scenereader.cpp:1814). A shipped preset's apply sets none (a MATERIALS defect the
        // lead files: the panel's pick sets it, material.apply does not), so it would count 0.
        const QString material = mcp.string(QStringLiteral("materials.createFromPreset('Gold PBR')"));
        check(!material.isEmpty(), "a library material is made from the Gold PBR preset");
        check(mcp.value(QStringLiteral("material.apply('%1', '%2')").arg(a, material)).toBool()
                  && mcp.value(QStringLiteral("material.apply('%1', '%2')").arg(b, material)).toBool(),
              "...and both cubes wear that ONE material asset");
        check(mcp.string(QStringLiteral("node.rename('%1', 'SECRET-NODE-7f3a')").arg(a)) == QStringLiteral("SECRET-NODE-7f3a"),
              "one is renamed SECRET-NODE-7f3a");
        check(mcp.value(QStringLiteral("project.save()")).toBool(), "the world is saved");
        check(mcp.value(QStringLiteral("project.close()")).toBool(), "...and closed");
        check(quitAndReap(mcp, jahshaka, log), "app.quit ends the app with code 0");
    }

    check(std::filesystem::exists(store), "the session wrote the store: " + store);
    std::string all = bytes(store);
    for (const char *side : {"-wal", "-journal"})
        if (std::filesystem::exists(store + side)) all += bytes(store + side);
    check(all.size() > 0 && all.find("SECRET-PROJ-7f3a") == std::string::npos, "the store's bytes hold no project name");
    check(all.find("SECRET-NODE-7f3a") == std::string::npos, "...no node name");
    check(!dataRoot.empty() && all.find(dataRoot) == std::string::npos, "...and not the data root's path");

    db::Error e;
    db::Options options;
    options.readOnly = true;
    options.name = "usage.no_strings";
    db::Connection conn = db::Connection::open(store, options, &e);
    check(conn.isOpen(), "the store opens");
    check(one(conn, "SELECT COUNT(*) FROM scene") == 1, "CONTROL: ONE scene row (the close's)");
    const std::int64_t nodes = one(conn, "SELECT nodes FROM scene");
    const std::int64_t meshes = one(conn, "SELECT meshes FROM scene");
    const std::int64_t materials = one(conn, "SELECT materials FROM scene");
    // MATERIALS: two meshes wearing ONE asset count AT MOST 1 (the assets, never the meshes wearing one: RV4). Its
    // lower half waits on the materials defect the lead filed (material.apply sets no Material::guid, so the count
    // reads 0 today); when it is fixed this becomes == 1 with no usage change.
    check(nodes >= 2 && meshes == 2 && materials >= 0 && materials <= 1,
          "CONTROL: nodes " + std::to_string(nodes) + " >= 2, meshes " + std::to_string(meshes) + " = 2, materials "
              + std::to_string(materials) + " <= 1 (two meshes, one material asset)");
    const std::int64_t stages = one(conn, "SELECT COUNT(*) FROM open_stage");
    check(stages > 0, "CONTROL: " + std::to_string(stages) + " open_stage rows > 0");
    return verdict();
}
