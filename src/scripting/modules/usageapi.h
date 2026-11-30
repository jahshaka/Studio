/**************************************************************************
This file is part of JahshakaVR, VR Authoring Toolkit
http://www.jahshaka.com
Copyright (c) 2016-2026 EXEDOS LLC (www.exedos.com)

This is free software: you may copy, redistribute
and/or modify it under the terms of the MIT License

For more information see the LICENSE file
*************************************************************************/

#ifndef SCRIPTING_USAGEAPI_H
#define SCRIPTING_USAGEAPI_H

// usage.* — the session's ENGINEERING usage tally (USAGE-STATS-1 R7: API-first, no UI): `summary` reads it, `setEnabled`
// is the session door a driven session (a test) opens. Kept only in a Debug build; nothing leaves the machine.

#include <QVariantMap>

#include "scripting/apimodule.h"

class UsageApi : public ApiModule
{
    Q_OBJECT
public:
    using ApiModule::ApiModule;

    QString jsName() const override { return QStringLiteral("usage"); }
    QVector<VerbInfo> verbs() const override;

    Q_INVOKABLE QVariantMap summary();
    Q_INVOKABLE bool setEnabled(bool on);
};

#endif // SCRIPTING_USAGEAPI_H
