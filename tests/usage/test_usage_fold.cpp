/**************************************************************************
This file is part of JahshakaVR, VR Authoring Toolkit
http://www.jahshaka.com
Copyright (c) 2016-2026 EXEDOS LLC (www.exedos.com)

This is free software: you may copy, redistribute
and/or modify it under the terms of the MIT License

For more information see the LICENSE file
*************************************************************************/

// usage.engine_fold (USAGE-STATS-1 stage 2) — the engine fold (src/services/usagefold.h) alone, on hand-built structs:
//   THE TOTALS: a compile report of 3 kinds x 2 outcomes (6 totals) and 40 entries, 10 of them misses (4 cold, 6 new):
//     the `compile` rows equal its totals exactly (n, ms, host ms by kind and outcome) and the `compile_miss` rows read
//     cold 4 / new 6 (from the ENTRIES: the totals carry no reason); the same report with dropped = 5 -> report_dropped
//     5 and the totals still exact.
//   THE CLOSED SETS: a string outside a list folds to its "other" ordinal (the list's size).
//   PRIVACY: a ShaderCacheStats whose dir, fingerprint and seedDir hold SECRET-PATH-7f3a and a report whose entries'
//     name / vsKey / psKey / thread hold SECRET-NAME-7f3a: the facts, written to a scratch store, leave neither string
//     in the store's bytes (the store is what is kept).
//   THE LAYERS: 4 layers -> 4 `cache_layer` rows, `loaded` as given; THE GATE: 3 phases -> 3 `gate_phase` rows in order
//     and gate_ms = their sum; first present -1 -> not measured.
//   CONTROL above zero: the miss counts and the phase count above. CPU, std + the store.

#include "services/usagefold.h"

#include "data/db/connection.h"
#include "data/db/statement.h"
#include "jahshaka/engine/Shaders.h"
#include "jahshaka/engine/Stats.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

using namespace jahshaka::engine;

namespace {

int failures = 0;
void check(bool ok, const std::string &what)
{
    std::printf("%s %s\n", ok ? "ok:  " : "FAIL:", what.c_str());
    std::fflush(stdout);
    if (!ok) ++failures;
}

const char *const kSecretPath = "SECRET-PATH-7f3a";
const char *const kSecretName = "SECRET-NAME-7f3a";

/// 3 kinds x 2 outcomes; 40 entries: 10 misses of "shader" (4 cold, 6 new), 30 hits spread over the kinds.
CompileReport report()
{
    CompileReport r;
    r.feedback = true;
    r.cap = 4096;
    const char *kinds[] = {"shader", "graphics", "compute"};
    for (int k = 0; k < 3; ++k) {
        r.totals.push_back({kinds[k], "miss", 10ull + k, 100.0 + k, 110.0 + k});
        r.totals.push_back({kinds[k], "hit", 20ull + k, 2.0 + k, 3.0 + k});
    }
    for (int i = 0; i < 40; ++i) {
        CompileEntry e;
        e.name = kSecretName;
        e.vsKey = kSecretName;
        e.psKey = kSecretName;
        e.thread = kSecretName;
        e.kind = kinds[i % 3];
        if (i < 10) {
            e.kind = "shader";
            e.outcome = "miss";
            e.reason = i < 4 ? "cold" : "new";
            e.ms = 1.5;
        } else {
            e.outcome = "hit";
            e.reason = "hit";
            e.ms = 0.25;
        }
        r.entries.push_back(e);
    }
    const char *layers[] = {"pipeline", "microcode", "hlms", "compute"};
    for (int l = 0; l < 4; ++l) r.layers.push_back({layers[l], 1000ull * (l + 1), 1.0 + l, 2.0 + l, l != 2});
    return r;
}

std::int64_t one(db::Connection &conn, const std::string &sql)
{
    db::Error e;
    db::Statement s(conn, sql);
    if (!s.step(&e)) return -1;
    return s.int64(0);
}

int verdict()
{
    if (failures) {
        std::printf("usage.engine_fold: FAILED (%d)\n", failures);
        return 1;
    }
    std::printf("usage.engine_fold: PASSED\n");
    return 0;
}

}   // namespace

int main()
{
    namespace fold = usage::fold;
    const CompileReport r = report();
    usage::EngineFacts f;
    fold::compile(r, &f);

    // THE TOTALS, exactly.
    check(f.compile.size() == 6, "6 compile rows from 6 totals (" + std::to_string(f.compile.size()) + ")");
    int exact = 0;
    for (const CompileTotal &t : r.totals)
        for (const usage::CompileRow &row : f.compile)
            if (row.kind == fold::ordinal(t.kind, fold::kKinds) && row.outcome == fold::ordinal(t.outcome, fold::kOutcomes) &&
                row.n == std::int64_t(t.count) && row.ms == t.ms && row.hostMs == t.hostMs)
                ++exact;
    check(exact == 6, "every compile row equals its total (n, ms, host ms): " + std::to_string(exact) + " of 6");
    std::int64_t cold = 0, fresh = 0, other = 0;
    for (const usage::CompileMissRow &m : f.compileMiss) {
        if (m.reason == fold::ordinal("cold", fold::kReasons)) cold += m.n;
        else if (m.reason == fold::ordinal("new", fold::kReasons)) fresh += m.n;
        else other += m.n;
    }
    check(cold == 4 && fresh == 6 && other == 0,
          "the misses by reason from the entries: cold " + std::to_string(cold) + ", new " + std::to_string(fresh) +
              ", other " + std::to_string(other) + " (CONTROL: above zero)");
    check(f.reportFeedback == 1 && f.reportDropped == 0, "report_feedback 1, report_dropped 0");
    {
        CompileReport dropped = r;
        dropped.dropped = 5;
        usage::EngineFacts d;
        fold::compile(dropped, &d);
        std::int64_t n = 0, want = 0;
        for (const usage::CompileRow &row : d.compile) n += row.n;
        for (const CompileTotal &t : dropped.totals) want += std::int64_t(t.count);
        check(d.reportDropped == 5 && n == want,
              "dropped 5 -> report_dropped " + std::to_string(*d.reportDropped) + ", the totals still exact (" +
                  std::to_string(n) + " = " + std::to_string(want) + ")");
    }
    // THE CLOSED SETS: outside a list = "other".
    check(fold::ordinal("a kind nobody listed", fold::kKinds) == 6 && fold::ordinal("ray", fold::kKinds) == 4,
          "an unlisted kind folds to other (6); \"ray\" to 4");

    // THE LAYERS.
    check(f.cacheLayers.size() == 4, "4 layers -> 4 cache_layer rows (" + std::to_string(f.cacheLayers.size()) + ")");
    int loadedAsGiven = 0;
    for (const usage::CacheLayerRow &l : f.cacheLayers)
        if (l.loaded == (l.layer != fold::ordinal("hlms", fold::kLayers))) ++loadedAsGiven;
    check(loadedAsGiven == 4, "each layer's `loaded` as given (hlms false): " + std::to_string(loadedAsGiven) + " of 4");

    // THE CACHE and THE MEMORY.
    ShaderCacheStats stats;
    stats.enabled = true;
    stats.dir = kSecretPath;
    stats.fingerprint = kSecretPath;
    stats.seedDir = kSecretPath;
    stats.sizeBytes = 123456;
    stats.files = 7;
    stats.pipelineCacheReason = "outdated";
    stats.seedState = "a state nobody listed";
    stats.computeRecordsRejected = 2;
    stats.computeRecordsStale = 3;
    fold::cache(stats, &f);
    check(f.cacheBytes == 123456 && f.cacheFiles == 7 && f.pipelineReason == 2 && f.seedState == 7 &&
              f.computeRejected == 2 && f.computeStale == 3,
          "the cache: bytes, files, pipeline_reason \"outdated\" = 2, an unlisted seed state = other (7), refusals");
    MemoryStats memory;
    memory.residentBytes = 512ull * 1024 * 1024;
    memory.gpuPoolCapacityBytes = 256ull * 1024 * 1024;
    fold::memory(memory, &f);
    check(f.endRssMib == 512.0 && f.endGpuPoolMib == 256.0, "the memory: end_rss_mib 512, end_gpu_pool_mib 256");

    // THE GATE.
    const std::vector<fold::GatePhaseIn> phases = {
        {"window", "predicate", 3, 10u, 40}, {"sky", "bound", 5, 2u, 25}, {"placeholders", "skipped", 0, 0u, 0}};
    fold::gate(true, true, phases, -1, &f);
    bool inOrder = f.gatePhases.size() == 3;
    for (std::size_t i = 0; inOrder && i < 3; ++i)
        inOrder = f.gatePhases[i].ordinal == int(i) && f.gatePhases[i].name == int(i);
    check(inOrder, "3 phases -> 3 gate_phase rows in order, names by ordinal (CONTROL: above zero)");
    check(f.gateMs == 65.0 && f.gatePassRan == 1, "gate_ms = the phases' sum (65), gate_pass_ran 1");
    check(!f.firstPresentMs, "first present -1 -> not measured (NULL)");

    // PRIVACY: what is KEPT holds neither secret.
    const std::string path = (std::filesystem::current_path() / "usage-fold.db").string();
    std::error_code ignored;
    std::filesystem::remove(path, ignored);
    usage::Record record;
    record.session.day = "2026-11-30";
    record.engine = f;
    std::int64_t id = 0;
    std::string error;
    check(usage::write(path, record, &id, nullptr, &error), "the folded facts write to a scratch store (" + error + ")");
    {
        db::Error e;
        db::Options options;
        options.readOnly = true;
        options.name = "usage.engine_fold";
        db::Connection conn = db::Connection::open(path, options, &e);
        check(one(conn, "SELECT COUNT(*) FROM compile") == 6 && one(conn, "SELECT COUNT(*) FROM compile_miss") == 2 &&
                  one(conn, "SELECT COUNT(*) FROM cache_layer") == 4 && one(conn, "SELECT COUNT(*) FROM gate_phase") == 3 &&
                  one(conn, "SELECT cache_files FROM session") == 7 && one(conn, "SELECT first_present_ms IS NULL FROM session") == 1,
              "the store holds the fold's rows (6 compile, 2 compile_miss, 4 cache_layer, 3 gate_phase) and its columns");
    }
    std::ifstream in(path, std::ios::binary);
    const std::string bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    check(!bytes.empty() && bytes.find(kSecretPath) == std::string::npos && bytes.find(kSecretName) == std::string::npos,
          "the store's " + std::to_string(bytes.size()) + " bytes hold neither SECRET-PATH-7f3a nor SECRET-NAME-7f3a");
    std::filesystem::remove(path, ignored);
    return verdict();
}
