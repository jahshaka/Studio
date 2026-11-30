/**************************************************************************
This file is part of JahshakaVR, VR Authoring Toolkit
http://www.jahshaka.com
Copyright (c) 2016-2026 EXEDOS LLC (www.exedos.com)

This is free software: you may copy, redistribute
and/or modify it under the terms of the MIT License

For more information see the LICENSE file
*************************************************************************/

// usage.boundaries_unit (USAGE-STATS-1 stage 4): the two shell boundaries compiled with a tally.
//   UndoService::push: with the tally ON, 5 pushes outside a run give `edit` 5 keyed by their classes (3 + 2); 3 pushes
//   inside a run's verb give `scriptEdit` 3; a push the edit gate refuses (a run in flight, no verb) gives nothing.
//   ActionHost::trigger: a row with a handler gives `action[row]` 1; a row with no handler, or with a handler for
//   another space only, gives nothing.
//   OFF: the same calls on a tally never started leave every count 0 (CONTROL above zero: the ON arm's counts).

#include "services/editgate.h"
#include "services/undoservice.h"
#include "services/usagetally.h"
#include "shell/actionhost.h"

#include <QUndoCommand>
#include <QUndoStack>

#include <cstdio>
#include <cstring>
#include <string>
#include <typeinfo>

namespace {

int failures = 0;
void check(bool ok, const std::string &what)
{
    std::printf("%s %s\n", ok ? "ok:  " : "FAIL:", what.c_str());
    std::fflush(stdout);
    if (!ok) ++failures;
}

struct MoveCommand : QUndoCommand { void redo() override {} void undo() override {} };
struct RenameCommand : QUndoCommand { void redo() override {} void undo() override {} };

/// The count of `key` (by text) in `kind`, and the kind's total.
std::int64_t count(const UsageTally &tally, UsageTally::Kind kind, const char *key = nullptr)
{
    std::int64_t n = 0;
    const UsageTally::Snapshot snapshot = tally.snapshot();   // held: a range over a temporary's member dangles
    for (const auto &[k, v] : snapshot.counts[std::size_t(kind)])
        if (!key || std::strcmp(k, key) == 0) n += v;
    return n;
}

std::int64_t total(const UsageTally &tally)
{
    std::int64_t n = 0;
    for (int kind = 0; kind < UsageTally::kKinds; ++kind) n += count(tally, UsageTally::Kind(kind));
    return n;
}

/// The same calls in both arms: 5 hand pushes (3 + 2), 3 pushes in a run's verb, 1 push refused in a run, and three
/// triggers (a handled row, an unknown row, a row handled only in another space). `host` outlives the reads: the
/// tally keeps the pointers of its interned keys.
void drive(UsageTally &tally, ActionHost &host)
{
    editgate::reset();
    QUndoStack stack;
    UndoService undo(&stack);
    undo.setUsage(&tally);
    for (int i = 0; i < 3; ++i) undo.push(new MoveCommand);
    for (int i = 0; i < 2; ++i) undo.push(new RenameCommand);
    editgate::runStarted();
    editgate::enterVerb();
    for (int i = 0; i < 3; ++i) undo.push(new MoveCommand);
    editgate::leaveVerb();
    undo.push(new RenameCommand);   // a hand edit while the run is in flight: refused
    editgate::runFinished();

    host.setUsage(&tally);
    int ran = 0;
    host.handle(QStringLiteral("row.handled"), QString(), [&ran] { ++ran; });
    host.handle(QStringLiteral("row.elsewhere"), QStringLiteral("player"), [&ran] { ++ran; });
    check(host.trigger(QStringLiteral("row.handled")) && ran == 1, "the handled row's trigger ran its handler");
    check(!host.trigger(QStringLiteral("row.unknown")), "an unknown row's trigger ran nothing");
    check(!host.trigger(QStringLiteral("row.elsewhere")) && ran == 1, "a row handled only in another space ran nothing");
    editgate::reset();
}

}   // namespace

int main()
{
    const char *move = typeid(MoveCommand).name();
    const char *rename = typeid(RenameCommand).name();

    UsageTally on;
    on.start();
    ActionHost hostOn(nullptr, nullptr, [] { return QStringLiteral("editor"); });
    drive(on, hostOn);
    check(on.on() == UsageTally::kRecords, "the tally records in this (Debug) build");
    check(count(on, UsageTally::Kind::Edit) == 5 && count(on, UsageTally::Kind::Edit, move) == 3
              && count(on, UsageTally::Kind::Edit, rename) == 2,
          "5 hand pushes: edit 5, keyed by class (" + std::to_string(count(on, UsageTally::Kind::Edit, move)) + " + "
              + std::to_string(count(on, UsageTally::Kind::Edit, rename)) + ")");
    check(count(on, UsageTally::Kind::ScriptEdit) == 3 && count(on, UsageTally::Kind::ScriptEdit, move) == 3,
          "3 pushes in a run's verb: scriptEdit 3 (" + std::to_string(count(on, UsageTally::Kind::ScriptEdit)) + ")");
    check(count(on, UsageTally::Kind::Edit, rename) + count(on, UsageTally::Kind::ScriptEdit, rename) == 2,
          "the refused push counted nothing");
    check(count(on, UsageTally::Kind::Action) == 1 && count(on, UsageTally::Kind::Action, "row.handled") == 1,
          "action: row.handled 1 and nothing else (" + std::to_string(count(on, UsageTally::Kind::Action)) + ")");
    check(total(on) == 9, "ON: 9 counts in all (CONTROL above zero: " + std::to_string(total(on)) + ")");

    UsageTally off;   // never started
    ActionHost hostOff(nullptr, nullptr, [] { return QStringLiteral("editor"); });
    drive(off, hostOff);
    check(total(off) == 0, "OFF: the same calls leave every count 0 (" + std::to_string(total(off)) + ")");

    if (failures) {
        std::printf("usage.boundaries_unit: FAILED (%d)\n", failures);
        return 1;
    }
    std::printf("usage.boundaries_unit: PASSED\n");
    return 0;
}
