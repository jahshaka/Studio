/**************************************************************************
This file is part of JahshakaVR, VR Authoring Toolkit
http://www.jahshaka.com
Copyright (c) 2016-2026 EXEDOS LLC (www.exedos.com)

This is free software: you may copy, redistribute
and/or modify it under the terms of the MIT License

For more information see the LICENSE file
*************************************************************************/

#ifndef SERVICES_USAGEFOLD_H
#define SERVICES_USAGEFOLD_H

// THE ENGINE FOLD (USAGE-STATS-1 stage 2): PURE (std only, no engine call). The session end's ONE engine request copies
// the engine's structs and calls these on the render thread; only what they write into usage::EngineFacts leaves it.
//
//   THE CLOSED SETS: every engine string the store keeps is an ORDINAL of a fixed list below, its last value (the
//   list's size) "other" - so no later engine edit can put text into the store (R5). The lists are the classifiers'
//   literals (jahshaka/engine/Shaders.h compileKindName / compileOutcome / compileReason / compileLayerOf), the
//   documented sets of ShaderCacheStats::pipelineCacheReason and ::seedState, and the startup gate's own step names and
//   ends (app/shaderbuildgate.cpp kCoreStepNames). A store reader decodes an ordinal by the same list.
//   PRIVACY: a compile entry's name, vsKey, psKey and thread and the cache's dir, fingerprint and seedDir are never read.

#include "data/usagestore.h"

#include <string_view>
#include <vector>

namespace jahshaka { namespace engine {
struct CompileReport;
struct ShaderCacheStats;
struct MemoryStats;
}}

namespace usage { namespace fold {

inline constexpr const char *kKinds[] = {"shader", "parse", "graphics", "compute", "ray", "atom"};
inline constexpr const char *kOutcomes[] = {"miss", "hit", "shared", "deferred", "failed", "unknown"};
inline constexpr const char *kReasons[] = {"cold", "dropped", "new"};
inline constexpr const char *kLayers[] = {"pipeline", "microcode", "hlms", "compute"};
inline constexpr const char *kPipelineReasons[] = {"absent", "accepted", "outdated", "rejected", "silent", "guard"};
inline constexpr const char *kSeedStates[] = {"off", "unused", "absent", "loaded", "stale", "corrupt", "rejected"};
inline constexpr const char *kPhaseNames[] = {"window", "sky", "placeholders", "editor helpers", "recorder"};
inline constexpr const char *kPhaseEnds[] = {"bound", "predicate", "skipped"};

/// `value`'s index in `list`, or N ("other") when it is none of them.
template <std::size_t N>
int ordinal(std::string_view value, const char *const (&list)[N])
{
    for (std::size_t i = 0; i < N; ++i)
        if (value == list[i]) return int(i);
    return int(N);
}

/// The compile report: its exact totals (`compile`), its entries' misses by reason (`compileMiss`), its layers
/// (`cacheLayers`), report_feedback and report_dropped.
void compile(const jahshaka::engine::CompileReport &report, EngineFacts *out);
/// The cache's size, files and refusals: cache_bytes, cache_files, pipeline_reason, seed_state, compute_rejected,
/// compute_stale.
void cache(const jahshaka::engine::ShaderCacheStats &stats, EngineFacts *out);
/// end_rss_mib (0 bytes = the platform does not say: not measured) and end_gpu_pool_mib.
void memory(const jahshaka::engine::MemoryStats &stats, EngineFacts *out);

/// One core step of the startup gate as its record holds it (services/livecompiles.h GateEnd::Phase).
struct GatePhaseIn
{
    std::string_view name, ended;
    int frames = 0;
    unsigned compiled = 0;
    long long ms = 0;
};
/// The startup gate's record (`noted`: the gate returned): its phases in order, gate_pass_ran, gate_ms (the phases'
/// sum) and first_present_ms (`firstPresentMs` -1 = no window presented: not measured).
void gate(bool noted, bool passRan, const std::vector<GatePhaseIn> &phases, long long firstPresentMs, EngineFacts *out);

}}   // namespace usage::fold

#endif // SERVICES_USAGEFOLD_H
