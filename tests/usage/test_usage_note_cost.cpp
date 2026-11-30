/**************************************************************************
This file is part of JahshakaVR, VR Authoring Toolkit
http://www.jahshaka.com
Copyright (c) 2016-2026 EXEDOS LLC (www.exedos.com)

This is free software: you may copy, redistribute
and/or modify it under the terms of the MIT License

For more information see the LICENSE file
*************************************************************************/

// usage.note_cost (USAGE-STATS-1 stage 4; a MEASURE row: LONG only, CODING_RULES § 5; U0c's body): what a boundary
// pays to note. A tally of 224 keys (THE BOUND's) is filled, then 1e6 notes cycle over the keys and the kinds, timed in
// 10 batches of 1e5: the median ns per note and its spread (min, max), bar <= 1000 ns. Then the snapshot of the full
// tally, 101 times: its median ms and spread, bar <= 1 ms. WALL time on this thread (steady_clock); the box's load is
// the reader's to quote beside it.

#include "services/usagetally.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <string>
#include <vector>

namespace {

constexpr int kKeys = 224;
constexpr int kBatches = 10;
constexpr int kPerBatch = 100000;
constexpr int kSnapshots = 101;

double median(std::vector<double> v)
{
    std::sort(v.begin(), v.end());
    return v[v.size() / 2];
}

}   // namespace

int main()
{
    if constexpr (!UsageTally::kRecords) {
        std::printf("a release build: the notes compile to nothing, nothing to measure\n");
        std::printf("usage.note_cost: FAILED (1)\n");
        return 1;
    }
    std::vector<std::string> texts;
    for (int i = 0; i < kKeys; ++i) texts.push_back("key." + std::to_string(i));
    std::vector<const char *> keys;
    for (const std::string &t : texts) keys.push_back(t.c_str());

    UsageTally tally;
    tally.start();
    for (int i = 0; i < kKeys; ++i) tally.note(UsageTally::Kind(i % UsageTally::kKinds), keys[std::size_t(i)]);

    std::vector<double> ns;
    for (int b = 0; b < kBatches; ++b) {
        const auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < kPerBatch; ++i) {
            const int k = (b * kPerBatch + i) % kKeys;
            tally.note(UsageTally::Kind(k % UsageTally::kKinds), keys[std::size_t(k)]);
        }
        ns.push_back(std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - t0).count() / kPerBatch);
    }
    std::vector<double> ms;
    std::size_t seen = 0;
    for (int s = 0; s < kSnapshots; ++s) {
        const auto t0 = std::chrono::steady_clock::now();
        const UsageTally::Snapshot snap = tally.snapshot();
        ms.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
        seen = 0;
        for (const auto &kind : snap.counts) seen += kind.size();
    }

    int failures = 0;
    const double noteNs = median(ns);
    const double snapMs = median(ms);
    std::printf("note: median %.1f ns, spread %.1f..%.1f ns over %d batches of %d (bar <= 1000 ns)\n", noteNs,
                *std::min_element(ns.begin(), ns.end()), *std::max_element(ns.begin(), ns.end()), kBatches, kPerBatch);
    std::printf("snapshot of %zu keys: median %.4f ms, spread %.4f..%.4f ms over %d (bar <= 1 ms)\n", seen, snapMs,
                *std::min_element(ms.begin(), ms.end()), *std::max_element(ms.begin(), ms.end()), kSnapshots);
    std::fflush(stdout);
    if (seen != std::size_t(kKeys)) { std::printf("FAIL: the snapshot holds %zu keys, not %d\n", seen, kKeys); ++failures; }
    if (noteNs > 1000.0) { std::printf("FAIL: a note costs %.1f ns, over 1000\n", noteNs); ++failures; }
    if (snapMs > 1.0) { std::printf("FAIL: a snapshot costs %.4f ms, over 1\n", snapMs); ++failures; }
    if (failures) {
        std::printf("usage.note_cost: FAILED (%d)\n", failures);
        return 1;
    }
    std::printf("usage.note_cost: PASSED\n");
    return 0;
}
