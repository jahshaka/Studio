/**************************************************************************
This file is part of JahshakaVR, VR Authoring Toolkit
http://www.jahshaka.com
Copyright (c) 2016-2026 EXEDOS LLC (www.exedos.com)

This is free software: you may copy, redistribute
and/or modify it under the terms of the MIT License

For more information see the LICENSE file
*************************************************************************/

#ifndef SERVICES_USAGEENGINE_H
#define SERVICES_USAGEENGINE_H

// THE ENGINE's FACTS AT A BOUNDARY (USAGE-STATS-1 stage 2): what the usage service records of the engine and the boot,
// read ONCE at the session's end (never per frame). THE ENGINE's READS GO THROUGH ONE Engine::request (RV2 / C2): its
// job copies the memory, the shader cache's stats, the compile report and the validation status and folds them
// (services/usagefold.h) on the render thread; only the fold's rows return. Beside it, the FREE reads: the device's
// constants (Engine::deviceInfo, a cached member), the published frame, the render driver's counts, the error pump's
// and the watchdog's, the boot report's index gate and the startup gate's record. UI thread.

#include "data/usagestore.h"

struct BootReport;

namespace usageengine {

/// The facts now; `boot` may be null (its index gate then unmeasured). Nothing engine-side without a running engine.
usage::EngineFacts read(const BootReport *boot);

}   // namespace usageengine

#endif // SERVICES_USAGEENGINE_H
