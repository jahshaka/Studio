/**************************************************************************
This file is part of JahshakaVR, VR Authoring Toolkit
http://www.jahshaka.com
Copyright (c) 2016-2026 EXEDOS LLC (www.exedos.com)

This is free software: you may copy, redistribute
and/or modify it under the terms of the MIT License

For more information see the LICENSE file
*************************************************************************/

#include "services/usagetally.h"

#include "data/usagestore.h"

#include <map>
#include <string>

const char *UsageTally::kindName(int kind)
{
    static const char *const kNames[kKinds] = {"action", "edit", "scriptEdit", "spaceEnter", "spaceMs", "verb"};
    return kind >= 0 && kind < kKinds ? kNames[kind] : "";
}

UsageTally::Snapshot UsageTally::snapshot() const
{
    assertUiThread();
    Snapshot out;
    for (int kind = 0; kind < kKinds; ++kind)
        out.counts[std::size_t(kind)].assign(mCounts[std::size_t(kind)].begin(), mCounts[std::size_t(kind)].end());
    out.opens = mOpens;
    out.openMsTotal = mOpenMsTotal;
    out.openMsMax = mOpenMsMax;
    return out;
}

std::vector<usage::Count> UsageTally::counts(const Snapshot &snapshot)
{
    std::vector<usage::Count> out;
    for (int kind = 0; kind < kKinds; ++kind) {
        // Two pointers may carry one text (a key interned in two places): merged here, off the UI thread.
        std::map<std::string, std::int64_t> merged;
        for (const auto &[key, n] : snapshot.counts[std::size_t(kind)])
            if (key) merged[key] += n;
        for (const auto &[key, n] : merged) out.push_back({kind, key, n});
    }
    return out;
}
