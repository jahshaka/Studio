/**************************************************************************
This file is part of JahshakaVR, VR Authoring Toolkit
http://www.jahshaka.com
Copyright (c) 2016-2026 EXEDOS LLC (www.exedos.com)

This is free software: you may copy, redistribute
and/or modify it under the terms of the MIT License

For more information see the LICENSE file
*************************************************************************/

#ifndef SERVICES_USAGETALLY_H
#define SERVICES_USAGETALLY_H

// THE USAGE TALLY (USAGE-STATS-1, SPECS/USAGE_STATS_1_SPEC.md "THE DOMAIN's RULES"): the session's engineering counts in
// memory between the store's writes - counts, never an event log. STD ONLY, UI THREAD ONLY (asserted in Debug against
// the thread that built it). A note is INLINE and reads one bool first, so a boundary pays one null test and one bool
// while recording is off. A count's KEY is a `const char *` that lives for the process (a closed set the binary
// defines): the tally keys on the pointer (no allocation per action once a key is seen, no hash of text), and the
// texts are merged off the UI thread (counts()).

#include <array>
#include <cassert>
#include <cstdint>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

#include "data/usagestore.h"

class UsageTally
{
public:
    // THE TEST-BUILD SWITCH (the owner's ruling 3) and the UI-thread assert below are the two uses of NDEBUG here:
    // CMake's Debug is the one standard configuration without it, and a Debug build is the one that records. A
    // Release build compiles every collection point and pays nothing at it: every note returns at compile time.
#ifndef NDEBUG
    static constexpr bool kRecords = true;
#else
    static constexpr bool kRecords = false;
#endif

    /// THE KINDS (closed; stored as the int): a new kind is a spec change.
    enum class Kind : int { Action = 0, Edit, ScriptEdit, SpaceEnter, SpaceMs, Verb };
    static constexpr int kKinds = 6;
    /// The kind's name in usage.summary() ("action", "edit", "scriptEdit", "spaceEnter", "spaceMs", "verb").
    static const char *kindName(int kind);

    UsageTally() : mThread(std::this_thread::get_id()) {}

    bool on() const { return mOn; }
    /// Recording starts (a Debug build only): the tally is empty.
    void start()
    {
        if constexpr (!kRecords) return;
        clear();
        mOn = true;
    }
    /// Recording stops and the tally is cleared.
    void stop()
    {
        mOn = false;
        clear();
    }

    void note(Kind kind, const char *key, std::int64_t n = 1)
    {
        if constexpr (!kRecords) return;
        if (!mOn) return;
        assertUiThread();
        mCounts[std::size_t(kind)][key] += n;
    }
    /// One open (an open, a create or a failed open), at LoadTimeline::end: its total ms and its timeline's entries.
    /// THE BOUND: the first kOpensPerSession opens keep their timeline, each its first kEntriesPerOpen - 1 entries and
    /// `counter:other`, the sum of the rest.
    void noteOpen(double ms, usage::Open entries)
    {
        if constexpr (!kRecords) return;
        if (!mOn) return;
        assertUiThread();
        ++mOpens;
        mOpenMsTotal += ms;
        if (ms > mOpenMsMax) mOpenMsMax = ms;
        if (int(mOpenList.size()) >= usage::kOpensPerSession) return;
        if (int(entries.size()) > usage::kEntriesPerOpen) {
            usage::OpenEntry other = {"counter:other", 0.0, std::int64_t(0)};
            for (std::size_t i = usage::kEntriesPerOpen - 1; i < entries.size(); ++i) {
                other.ms += entries[i].ms;
                *other.items += entries[i].items.value_or(0);
            }
            entries.resize(usage::kEntriesPerOpen - 1);
            entries.push_back(std::move(other));
        }
        mOpenList.push_back(std::move(entries));
    }

    /// A plain copy of the tally (UI thread): (key pointer, count) per kind and the open totals. Nothing Qt in it,
    /// so it crosses to the writer's thread as it is.
    struct Snapshot
    {
        std::array<std::vector<std::pair<const char *, std::int64_t>>, kKinds> counts;
        std::int64_t opens = 0;
        double openMsTotal = 0.0;
        double openMsMax = 0.0;
        std::vector<usage::Open> openList;
    };
    Snapshot snapshot() const;
    /// The snapshot's counts as texts, equal texts merged, sorted by (kind, key): any thread.
    static std::vector<usage::Count> counts(const Snapshot &snapshot);

private:
    void assertUiThread() const { assert(std::this_thread::get_id() == mThread); }
    void clear()
    {
        for (auto &kind : mCounts) kind.clear();
        mOpens = 0;
        mOpenMsTotal = 0.0;
        mOpenMsMax = 0.0;
        mOpenList.clear();
    }

    std::thread::id mThread;
    bool mOn = false;
    std::array<std::unordered_map<const char *, std::int64_t>, kKinds> mCounts;
    std::int64_t mOpens = 0;
    double mOpenMsTotal = 0.0;
    double mOpenMsMax = 0.0;
    std::vector<usage::Open> mOpenList;
};

#endif // SERVICES_USAGETALLY_H
