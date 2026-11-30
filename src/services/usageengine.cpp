/**************************************************************************
This file is part of JahshakaVR, VR Authoring Toolkit
http://www.jahshaka.com
Copyright (c) 2016-2026 EXEDOS LLC (www.exedos.com)

This is free software: you may copy, redistribute
and/or modify it under the terms of the MIT License

For more information see the LICENSE file
*************************************************************************/

#include "services/usageengine.h"

#include "bridge/enginehost.h"
#include "jahshaka/engine/Engine.h"
#include "jahshaka/engine/Monitor.h"
#include "jahshaka/engine/Published.h"
#include "jahshaka/engine/Shaders.h"
#include "jahshaka/engine/Stats.h"
#include "services/bootreport.h"
#include "services/engineerrorpump.h"
#include "services/livecompiles.h"
#include "services/machinefacts.h"
#include "services/mainthreadwatchdog.h"
#include "services/scenestats.h"
#include "services/sessionmarkers.h"
#include "services/usagefold.h"
#include "viewport/enginerenderdriver.h"

#include "irisgl/document/scenegraph/scene.h"

#include <QVariantMap>

#include <optional>
#include <string>
#include <vector>

namespace {

constexpr double kMiB = 1024.0 * 1024.0;

/// A product string the engine says, cut (R5); an empty one is not reported.
std::optional<std::string> product(const std::string &s)
{
    if (s.empty()) return std::nullopt;
    return machinefacts::cut(s);
}

}   // namespace

usage::EngineFacts usageengine::read(const BootReport *boot, const iris::ScenePtr &doc, jahshaka::engine::Scene *scene,
                                     usage::Scene *row)
{
    usage::EngineFacts f;
    // THE BOOT: the startup gate's record and the library's index gate (the UI thread's own state).
    const livecompiles::State::GateEnd &gate = livecompiles::gateEnd();
    std::vector<usage::fold::GatePhaseIn> phases;
    for (const livecompiles::State::GateEnd::Phase &p : gate.phases)
        phases.push_back({p.name, p.ended, p.frames, p.compiled, p.ms});
    usage::fold::gate(gate.noted, gate.passRan, phases, gate.firstPresentMs, &f);
    if (boot) {
        f.indexGateMs = double(boot->indexGate.ms);
        f.indexBuilt = boot->indexGate.built;
    }
    // THE SESSION's HEALTH, only where the app already counts it (the signing ruling 3).
    if (const EngineRenderDriver *driver = EngineHost::instance().driver()) {
        const EngineRenderDriver::Stats s = driver->stats();
        f.framesRendered = std::int64_t(s.rendered);
        f.slowFrames = std::int64_t(s.slowFrames);
        f.worstFrameMs = s.worstMs;
    }
    const QVariantMap pump = EngineErrorPump::instance().report();
    f.engineErrors = pump.value(QStringLiteral("recorded")).toLongLong();
    f.engineErrorsSuppressed = pump.value(QStringLiteral("suppressed")).toLongLong();
    f.uiStalls = MainThreadWatchdog::stats().value(QStringLiteral("reports")).toLongLong();

    // THE SCENE ROW's DOCUMENT HALF: the counts and the authored triangles (one walk each, UI thread: U0b <= 0.44 ms
    // on the world template) and the GI as the document says it.
    if (row) {
        const SessionMarkers::SceneCounts c = SessionMarkers::sceneCounts(doc);
        row->nodes = c.nodes;
        row->meshes = c.meshes;
        row->lights = c.lights;
        row->cameras = c.cameras;
        row->particles = c.particles;
        row->decals = c.decals;
        row->other = c.other;
        row->materials = c.materials;
        row->triangles = std::int64_t(scenestats::sceneGeometry(doc).triangles);
        if (doc) {
            row->giOn = doc->giMode != iris::GiMode::OFF ? 1 : 0;
            row->giTier = int(doc->giQuality);
        }
    }

    const std::shared_ptr<jahshaka::engine::Engine> engine = EngineHost::instance().engine();
    if (!engine) return f;
    // THE DEVICE: its constants, fixed once with it (a cached member).
    const jahshaka::engine::DeviceInfo device = engine->deviceInfo();
    f.gpuVendor = product(device.vendor);
    f.gpuDevice = product(device.deviceName);
    f.gpuDriver = product(device.driverVersion);
    f.vkApi = product(device.apiVersion);
    f.vramMib = double(device.vramBytes) / kMiB;   // 0 under the NULL render system
    // THE PUBLISHED FRAME (the host's latched snapshot: free).
    const jahshaka::engine::PublishedEngineFrame &published = engine->published();
    f.asyncCompleted = std::int64_t(published.shaders.completed);
    f.asyncFailed = std::int64_t(published.shaders.failed);
    f.framesWithError = std::int64_t(published.framesWithError);
    f.messagesRefused = std::int64_t(published.input.messagesRefused);
    f.deviceLost = published.deviceLost ? 1 : 0;
    f.gpuFault = int(published.gpuFault);
    f.vrAvailable = published.vrInfo.available ? 1 : 0;
    f.vrRuntime = product(published.vrInfo.runtime);
    f.vrSystem = product(published.vrInfo.system);
    if (published.vrInfo.refreshHz > 0.0f) f.vrRefreshHz = double(published.vrInfo.refreshHz);
    // THE ONE REQUEST: the job copies and folds on the render thread; only the fold's rows come back. The open world's
    // Atom draw is read in it (engine side, atomDrawOn is a member read: never a second round trip).
    bool atomOn = false;
    engine->request([&f, &atomOn, scene, row](jahshaka::engine::Engine &e) {
        jahshaka::engine::MemoryStats memory;
        if (e.memoryStats(memory)) usage::fold::memory(memory, &f);
        usage::fold::cache(e.shaderCacheStats(), &f);
        usage::fold::compile(e.compileReport(), &f);
        f.validationActive = e.validation().active ? 1 : 0;
        if (row && scene) atomOn = scene->atomDrawOn();
    });
    if (!row) return f;
    // ...the scene row's engine half: the boundary's memory, Atom, and the published frame's GI counts (free).
    row->rssMib = f.endRssMib;
    row->gpuPoolMib = f.endGpuPoolMib;
    if (scene) {
        row->atomOn = atomOn ? 1 : 0;
        const jahshaka::engine::GiStatus &gi = scene->published().gi;
        row->giPushes = std::int64_t(gi.schedulerPushes);
        row->giResolves = std::int64_t(gi.schedulerResolves);
        row->giSettles = std::int64_t(gi.settles);
        row->giSettleFramesTotal = std::int64_t(gi.settleFramesTotal);
        row->giSettleFramesMax = std::int64_t(gi.settleFramesMax);
    }
    return f;
}
