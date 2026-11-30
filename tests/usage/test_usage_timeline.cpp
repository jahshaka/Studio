/**************************************************************************
This file is part of JahshakaVR, VR Authoring Toolkit
http://www.jahshaka.com
Copyright (c) 2016-2026 EXEDOS LLC (www.exedos.com)

This is free software: you may copy, redistribute
and/or modify it under the terms of the MIT License

For more information see the LICENSE file
*************************************************************************/

// usage.open_timeline (USAGE-STATS-1 stage 3, CPU): LoadTimeline::end hands each run to the usage tally.
//   1. ON: begin("SECRET-PROJ-7f3a"), three marks, one add, end() -> opens = 1, ONE open of 3 stages + 1 counter in the
//      ledger's order with the ledger's ms (the counter's ms and items exact), and NO entry holds the label;
//   2. THE BOUND: 40 marks -> 32 entries, the 32nd `counter:other` summing the ms of the 9 the cap dropped (read from
//      the ledger's own lastRun());
//   3. OFF: a run with the tally off adds no open (CONTROL above zero: arm 1's entries).

#include "services/loadtimeline.h"
#include "services/usagetally.h"

#include <QCoreApplication>
#include <QVariantMap>

#include <cmath>
#include <cstdio>
#include <string>

namespace {

int failures = 0;
void check(bool ok, const std::string &what)
{
    std::printf("%s %s\n", ok ? "ok:  " : "FAIL:", what.c_str());
    std::fflush(stdout);
    if (!ok) ++failures;
}

const char *const kLabel = "SECRET-PROJ-7f3a";

}   // namespace

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    UsageTally tally;
    // The shell's wiring (shellservices.cpp): the tally's noteOpen is the opens' sink.
    LoadTimeline::setOpenSink([&tally](double ms, usage::Open entries) { tally.noteOpen(ms, std::move(entries)); });

    // 1. ON
    tally.start();
    LoadTimeline::begin(QStringLiteral("open(script) %1").arg(QLatin1String(kLabel)));
    LoadTimeline::mark(QStringLiteral("read"));
    LoadTimeline::mark(QStringLiteral("build"));
    LoadTimeline::add(QStringLiteral("bake"), 12.5, 3);
    LoadTimeline::mark(QStringLiteral("bind"));
    LoadTimeline::end();
    {
        const UsageTally::Snapshot s = tally.snapshot();
        check(s.opens == 1 && s.openList.size() == 1, "1: opens = 1, one open kept (" + std::to_string(s.opens) + ")");
        const usage::Open open = s.openList.empty() ? usage::Open() : s.openList.front();
        check(open.size() == 4 && open[0].stage == "read" && open[1].stage == "build" && open[2].stage == "bind"
                  && open[3].stage == "counter:bake",
              "1: 3 stages then 1 counter, in the ledger's order (" + std::to_string(open.size()) + " entries)");
        check(open.size() == 4 && !open[0].items && !open[2].items && open[3].items && *open[3].items == 3
                  && open[3].ms == 12.5,
              "1: a stage has no items; the counter's ms 12.5 and items 3 exact");
        const QVariantList ledger = LoadTimeline::lastRun();
        bool sameMs = ledger.size() == 5;
        for (int i = 0; sameMs && i < 3; ++i)
            sameMs = ledger[i + 1].toMap().value(QStringLiteral("ms")).toDouble() == open[std::size_t(i)].ms;
        check(sameMs, "1: each stage's ms is the ledger's");
        check(s.openMsTotal > 0.0 && s.openMsTotal == ledger[0].toMap().value(QStringLiteral("ms")).toDouble(),
              "1: the open's total is the ledger's (" + std::to_string(s.openMsTotal) + " ms)");
        bool labelFree = true;
        for (const usage::OpenEntry &e : open) labelFree &= e.stage.find(kLabel) == std::string::npos;
        check(labelFree, "1: no entry holds the label");
        // CONTROL above zero (the OFF arm's reference).
        check(!open.empty(), "1: CONTROL: the ON arm kept " + std::to_string(open.size()) + " entries");
    }

    // 2. THE BOUND
    LoadTimeline::begin(QStringLiteral("create %1").arg(QLatin1String(kLabel)));
    for (int i = 0; i < 40; ++i) LoadTimeline::mark(QStringLiteral("step"));
    LoadTimeline::end();
    {
        const UsageTally::Snapshot s = tally.snapshot();
        const usage::Open open = s.openList.size() == 2 ? s.openList.back() : usage::Open();
        check(s.opens == 2 && open.size() == std::size_t(usage::kEntriesPerOpen),
              "2: 40 marks keep " + std::to_string(open.size()) + " entries (the bound: 32)");
        const QVariantList ledger = LoadTimeline::lastRun();
        double dropped = 0.0;
        for (int i = 1 + usage::kEntriesPerOpen - 1; i < ledger.size(); ++i)
            dropped += ledger[i].toMap().value(QStringLiteral("ms")).toDouble();
        check(ledger.size() == 41 && !open.empty() && open.back().stage == "counter:other"
                  && std::fabs(open.back().ms - dropped) <= 1e-9 * (1.0 + dropped),
              "2: the 32nd entry is counter:other, the sum of the 9 dropped stages' ms (" + std::to_string(dropped) + ")");
    }

    // 3. OFF
    tally.stop();
    LoadTimeline::begin(QStringLiteral("open(sync) %1").arg(QLatin1String(kLabel)));
    LoadTimeline::mark(QStringLiteral("read"));
    LoadTimeline::end();
    {
        const UsageTally::Snapshot s = tally.snapshot();
        check(s.opens == 0 && s.openList.empty(), "3: OFF: no open noted (" + std::to_string(s.opens) + ")");
    }

    LoadTimeline::setOpenSink({});
    std::printf("usage.open_timeline: %s\n", failures ? ("FAILED (" + std::to_string(failures) + ")").c_str() : "PASSED");
    return failures ? 1 : 0;
}
