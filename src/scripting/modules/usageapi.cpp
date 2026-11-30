/**************************************************************************
This file is part of JahshakaVR, VR Authoring Toolkit
http://www.jahshaka.com
Copyright (c) 2016-2026 EXEDOS LLC (www.exedos.com)

This is free software: you may copy, redistribute
and/or modify it under the terms of the MIT License

For more information see the LICENSE file
*************************************************************************/

#include "scripting/modules/usageapi.h"

#include "services/services.h"
#include "services/usageservice.h"

QVector<VerbInfo> UsageApi::verbs() const
{
    return {
        { "summary", "usage.summary() -> {enabled, records, driven, session: {day, seconds}, machine: {os, cpu, "
                     "cpuThreads, ramGib} | {pending: true}, counts: {action, edit, scriptEdit, spaceEnter, spaceMs, "
                     "verb}, opens: {count, msTotal, msMax}, stored: {sessions, bytes}}",
          "The session's ENGINEERING usage tally, in memory: the data that helps us build, test and debug the "
          "platform, kept ONLY in a test (Debug) build, where it is written to <dataRoot>/usage/usage.db at each "
          "world's close and at the quit; nothing leaves the machine. `records` is whether this build records at all "
          "(false in a Release build, which writes no file). A person's Debug session records from boot; a driven "
          "session (a script, the harness, MCP, a forced data root) records only after usage.setEnabled(true). OFF "
          "answers {enabled: false, records, driven} and nothing else. `session.day` is the UTC date (never a time of "
          "day); `machine` is read on a worker when recording starts ({pending: true} until it is); each `counts` "
          "kind maps a key the app defines to its count; `stored` is what the store held after its last write.",
          Needs::Document },
        { "setEnabled", "usage.setEnabled(on) -> bool",
          "THE SESSION DOOR: turns recording on or off for THIS session only, and answers whether it records now. "
          "On starts an empty tally (a new session row); off stops and clears it and deletes nothing. Always false in "
          "a Release build.",
          Needs::Document },
    };
}

QVariantMap UsageApi::summary()
{
    UsageService *usage = host.services ? host.services->usage : nullptr;
    if (!usage) {
        refuse(QStringLiteral("usage.summary: this host has no usage service"));
        return {};
    }
    return usage->summary();
}

bool UsageApi::setEnabled(bool on)
{
    UsageService *usage = host.services ? host.services->usage : nullptr;
    if (!usage) return refuse(QStringLiteral("usage.setEnabled: this host has no usage service"));
    return usage->setEnabled(on);
}
