/**************************************************************************
This file is part of JahshakaVR, VR Authoring Toolkit
http://www.jahshaka.com
Copyright (c) 2016-2026 EXEDOS LLC (www.exedos.com)

This is free software: you may copy, redistribute
and/or modify it under the terms of the MIT License

For more information see the LICENSE file
*************************************************************************/

#include "services/usagefold.h"

#include "jahshaka/engine/Shaders.h"
#include "jahshaka/engine/Stats.h"

#include <map>
#include <utility>

namespace usage { namespace fold {

namespace {
constexpr double kMiB = 1024.0 * 1024.0;
}

void compile(const jahshaka::engine::CompileReport &report, EngineFacts *out)
{
    out->reportFeedback = report.feedback ? 1 : 0;
    out->reportDropped = std::int64_t(report.dropped);
    // Two engine strings outside a list fold into one "other" row: summed, so the key stays one row.
    std::map<std::pair<int, int>, CompileRow> totals;
    for (const jahshaka::engine::CompileTotal &t : report.totals) {
        CompileRow &row = totals[{ordinal(t.kind, kKinds), ordinal(t.outcome, kOutcomes)}];
        row.n += std::int64_t(t.count);
        row.ms += t.ms;
        row.hostMs += t.hostMs;
    }
    out->compile.clear();
    for (auto &[key, row] : totals) {
        row.kind = key.first;
        row.outcome = key.second;
        out->compile.push_back(row);
    }
    // THE MISSES BY REASON come from the ENTRIES (the totals carry no reason): exact while dropped = 0.
    std::map<std::pair<int, int>, CompileMissRow> misses;
    for (const jahshaka::engine::CompileEntry &e : report.entries) {
        if (ordinal(e.outcome, kOutcomes) != 0) continue;   // "miss"
        CompileMissRow &row = misses[{ordinal(e.kind, kKinds), ordinal(e.reason, kReasons)}];
        ++row.n;
        if (e.ms >= 0.0) row.ms += e.ms;   // -1: a pipeline without the driver's feedback (unknown)
    }
    out->compileMiss.clear();
    for (auto &[key, row] : misses) {
        row.kind = key.first;
        row.reason = key.second;
        out->compileMiss.push_back(row);
    }
    std::map<int, CacheLayerRow> layers;
    for (const jahshaka::engine::CompileLayerRead &l : report.layers) {
        const int layer = ordinal(l.layer, kLayers);
        const bool first = layers.find(layer) == layers.end();
        CacheLayerRow &row = layers[layer];
        row.layer = layer;
        row.bytes += std::int64_t(l.bytes);
        row.readMs += l.readMs;
        row.loadMs += l.loadMs;
        row.loaded = first ? l.loaded : (row.loaded && l.loaded);
    }
    out->cacheLayers.clear();
    for (const auto &[layer, row] : layers) out->cacheLayers.push_back(row);
}

void cache(const jahshaka::engine::ShaderCacheStats &stats, EngineFacts *out)
{
    out->cacheBytes = std::int64_t(stats.sizeBytes);
    out->cacheFiles = std::int64_t(stats.files);
    out->pipelineReason = ordinal(stats.pipelineCacheReason, kPipelineReasons);
    out->seedState = ordinal(stats.seedState, kSeedStates);
    out->computeRejected = std::int64_t(stats.computeRecordsRejected);
    out->computeStale = std::int64_t(stats.computeRecordsStale);
}

void memory(const jahshaka::engine::MemoryStats &stats, EngineFacts *out)
{
    if (stats.residentBytes > 0) out->endRssMib = double(stats.residentBytes) / kMiB;
    out->endGpuPoolMib = double(stats.gpuPoolCapacityBytes) / kMiB;
}

void gate(bool noted, bool passRan, const std::vector<GatePhaseIn> &phases, long long firstPresentMs, EngineFacts *out)
{
    out->gatePhases.clear();
    if (firstPresentMs >= 0) out->firstPresentMs = double(firstPresentMs);
    if (!noted) return;   // the gate never returned (a boot that has none): not measured
    out->gatePassRan = passRan ? 1 : 0;
    double ms = 0.0;
    for (const GatePhaseIn &p : phases) {
        GatePhaseRow row;
        row.ordinal = int(out->gatePhases.size());
        row.name = ordinal(p.name, kPhaseNames);
        row.ended = ordinal(p.ended, kPhaseEnds);
        row.frames = p.frames;
        row.compiled = std::int64_t(p.compiled);
        row.ms = double(p.ms);
        ms += row.ms;
        out->gatePhases.push_back(row);
    }
    out->gateMs = ms;
}

}}   // namespace usage::fold
