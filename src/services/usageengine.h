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

// THE ENGINE's FACTS AT A BOUNDARY (USAGE-STATS-1 stages 2-3): what the usage service records of the engine and the
// boot, read ONCE at a world's close and at the session's end (never per frame). THE ENGINE's READS GO THROUGH ONE
// Engine::request (RV2 / C2): its job copies the memory, the shader cache's stats, the compile report, the validation
// status and the open world's Atom draw and folds them (services/usagefold.h) on the render thread; only the fold's
// rows return. Beside it, the FREE reads: the device's constants (Engine::deviceInfo, a cached member), the published
// frames (the engine's and the scene's), the render driver's counts, the error pump's and the watchdog's, the boot
// report's index gate, the startup gate's record and the document's walks. UI thread.

#include "data/usagestore.h"
#include "irisgl/irisglfwd.h"

struct BootReport;
namespace jahshaka::engine { class Scene; }

namespace usageengine {

/// The facts now; `boot` may be null (its index gate then unmeasured). Nothing engine-side without a running engine.
/// `row` (null: none) is the open world's scene row, filled by the same read from its document `doc` and its engine
/// scene `scene` (either may be null: their columns then stay unmeasured).
usage::EngineFacts read(const BootReport *boot, const iris::ScenePtr &doc, jahshaka::engine::Scene *scene,
                        usage::Scene *row);

}   // namespace usageengine

#endif // SERVICES_USAGEENGINE_H
