/**************************************************************************
This file is part of JahshakaVR, VR Authoring Toolkit
http://www.jahshaka.com
Copyright (c) 2016-2026 EXEDOS LLC (www.exedos.com)

This is free software: you may copy, redistribute
and/or modify it under the terms of the MIT License

For more information see the LICENSE file
*************************************************************************/

#include "scripting/modules/engineapi.h"

#include "bridge/enginehost.h"
#include "jahshaka/engine/Engine.h"
#include "jahshaka/engine/Monitor.h"

QVector<VerbInfo> EngineApi::verbs() const
{
    return {
        { "arm", "engine.arm(name, value?) -> number | null",
          "A MEASUREMENT ARM: a named switch the engine reads once per frame, for paired A/B "
          "measurements in one process (scripts/perf-ab.py drives these). With `value` it SETS the "
          "arm and answers the value set — the engine LATCHES it at the top of the next frame, so a "
          "frame never sees two values of one arm and the change shows from the next "
          "editor.frame(); an unknown name, a value outside the arm's range or a TEST arm (a "
          "fixture's door that makes the engine misbehave on purpose: shaders.asyncFail, "
          "frames.incompleteHold, rays.buildHold, rays.buildHoldIds, rays.buildFail, "
          "textures.residencyHold) is refused (null, the reason in app.lastError()) and changes nothing. Without `value` it READS the value "
          "the current frame uses. engine.arms() lists every arm with its default, range and what "
          "it changes. Nothing in the product sets an arm: every default is the shipped picture, "
          "and an arm left set is a measurement left running.",
          Needs::Engine },
        { "arms", "engine.arms() -> [{name, value, default, min, max, what}]",
          "Every registered measurement arm: its `name` (engine.arm's key), the `value` the "
          "current frame reads, its `default` (the shipped picture), its `min`/`max` and `what` it "
          "changes, with the suite that measures it.",
          Needs::Engine },
        { "validation", "engine.validation() -> {requested, active, layers, drawEntry}",
          "THE VALIDATION LAYER'S PROOF. `requested`: the process environment asked the Vulkan "
          "loader for the Khronos validation layer (VK_INSTANCE_LAYERS or VK_LOADER_LAYERS_ENABLE). "
          "`active`: the engine's device really runs through it — its vkCmdDraw resolves into the "
          "layer's library (`drawEntry` names the library it resolves into). `layers`: every Vulkan "
          "layer library the process loaded. A script run under the layer asserts `requested && "
          "active`: a layer that never loaded reports no error and reads as a clean run.",
          Needs::Engine },
        { "descriptorIndexing",
          "engine.descriptorIndexing() -> {renderSystem, device, vendor, driverVersion, reported:{runtimeDescriptorArray, "
          "sampledImageNonUniformIndexing, partiallyBound, variableDescriptorCount, sampledImageUpdateAfterBind}, "
          "enabled:{...the same five}}",
          "THE DEVICE's DESCRIPTOR-INDEXING BITS, fixed when the device was made (Engine::deviceInfo; no engine call). "
          "`reported`: what the driver reported; `enabled`: what the device was created with. The first four are what a "
          "bindless read of texture arrays needs (one unsized, partially bound, variable-count binding indexed "
          "non-uniformly): the engine enables each as reported and REFUSES a device that lacks one (engine.rayQuery's "
          "why names the fact \"descriptor-indexing\"); `sampledImageUpdateAfterBind` is reported only, never enabled. "
          "All false on the NULL render system (a headless engine) and before the first view makes the device. "
          "`driverVersion` is the live driver's, as the render system decodes it.",
          Needs::Engine },
        { "syncGetters", "engine.syncGetters() -> {total, getters:{name: calls}}",
          "THE DOOR, COUNTED (host.sync_getters, ENGINE-UPGRADE-U3): every synchronous getter of the engine that is "
          "still a read of its state on the caller's thread, with the calls the HOST made of it since the process "
          "started (a call inside one of the render loop's frames is the engine's own and is not counted). A host "
          "path reads the per-frame snapshot instead; a script differences two readings around the frames it "
          "measures. Itself not counted.",
          Needs::Engine },
    };
}

QVariant EngineApi::arm(const QString &name, const QVariant &value)
{
    auto engine = EngineHost::instance().engine();
    if (!engine) { fail(QStringLiteral("engine.arm: no engine in this session")); return jsNull(); }
    const std::string key = name.toStdString();
    if (value.isValid() && !value.isNull()) {
        bool ok = false;
        const double v = value.toDouble(&ok);
        if (!ok) { refuse(QStringLiteral("engine.arm: %1 needs a number").arg(name)); return jsNull(); }
        bool armed = false;
        std::string why;
        engine->request([&](jahshaka::engine::Engine &e) {   // a REQUEST (U3 stage 4a): the answer and its reason, read on the engine's side
            // A TEST ARM IS A FIXTURE's DOOR, never the app's (source.test_arms_unreachable)
            for (const jahshaka::engine::ArmInfo &a : e.arms())
                if (a.name == key && a.test) {
                    why = key + " is a TEST arm (a fixture's door, set through Engine::setArm only): the app cannot set it";
                    return;
                }
            armed = e.setArm(key, v);
            if (!armed) why = e.takeLastError();
        });
        if (!armed) {
            refuse(QStringLiteral("engine.arm: %1").arg(QString::fromStdString(why)));
            return jsNull();
        }
        return v;
    }
    for (const jahshaka::engine::ArmInfo &a : engine->arms())
        if (a.name == key) return a.value;
    refuse(QStringLiteral("engine.arm: no arm named '%1' (engine.arms() lists them)").arg(name));
    return jsNull();
}

QVariantList EngineApi::arms()
{
    QVariantList out;
    auto engine = EngineHost::instance().engine();
    if (!engine) { fail(QStringLiteral("engine.arms: no engine in this session")); return out; }
    for (const jahshaka::engine::ArmInfo &a : engine->arms())
        out.push_back(QVariantMap{ { QStringLiteral("name"), QString::fromStdString(a.name) },
                                   { QStringLiteral("value"), a.value },
                                   { QStringLiteral("default"), a.defaultValue },
                                   { QStringLiteral("min"), a.minValue },
                                   { QStringLiteral("max"), a.maxValue },
                                   { QStringLiteral("what"), QString::fromStdString(a.what) } });
    return out;
}

QVariantMap EngineApi::validation()
{
    auto engine = EngineHost::instance().engine();
    if (!engine) { fail(QStringLiteral("engine.validation: no engine in this session")); return {}; }
    jahshaka::engine::ValidationStatus v;
    engine->request([&](jahshaka::engine::Engine &e) { v = e.validation(); });   // a REQUEST (U3 stage 3): a library walk
    QVariantList layers;
    for (const std::string &l : v.layers) layers.push_back(QString::fromStdString(l));
    return { { QStringLiteral("requested"), v.requested },
             { QStringLiteral("active"), v.active },
             { QStringLiteral("layers"), layers },
             { QStringLiteral("drawEntry"), QString::fromStdString(v.drawEntry) } };
}

QVariantMap EngineApi::descriptorIndexing()
{
    auto engine = EngineHost::instance().engine();
    if (!engine) { fail(QStringLiteral("engine.descriptorIndexing: no engine in this session")); return {}; }
    const jahshaka::engine::DeviceInfo dev = engine->deviceInfo();   // a cached member: no engine call
    const auto bits = [](const jahshaka::engine::DescriptorIndexingBits &b) {
        return QVariantMap{ { QStringLiteral("runtimeDescriptorArray"), b.runtimeDescriptorArray },
                            { QStringLiteral("sampledImageNonUniformIndexing"), b.sampledImageNonUniformIndexing },
                            { QStringLiteral("partiallyBound"), b.partiallyBound },
                            { QStringLiteral("variableDescriptorCount"), b.variableDescriptorCount },
                            { QStringLiteral("sampledImageUpdateAfterBind"), b.sampledImageUpdateAfterBind } };
    };
    return { { QStringLiteral("renderSystem"), QString::fromStdString(dev.renderSystem) },
             { QStringLiteral("device"), QString::fromStdString(dev.deviceName) },
             { QStringLiteral("vendor"), QString::fromStdString(dev.vendor) },
             { QStringLiteral("driverVersion"), QString::fromStdString(dev.driverVersion) },
             { QStringLiteral("reported"), bits(dev.indexingReported) },
             { QStringLiteral("enabled"), bits(dev.indexingEnabled) } };
}

QVariantMap EngineApi::syncGetters()
{
    QVariantMap getters;
    qulonglong total = 0;
    auto engine = EngineHost::instance().engine();
    if (!engine) { fail(QStringLiteral("engine.syncGetters: no engine in this session")); return QVariantMap(); }
    for (const jahshaka::engine::SyncGetterCount &g : engine->syncGetters()) {
        getters.insert(QString::fromStdString(g.name), QVariant::fromValue(qulonglong(g.calls)));
        total += qulonglong(g.calls);
    }
    return QVariantMap{ { QStringLiteral("total"), QVariant::fromValue(total) },
                        { QStringLiteral("getters"), getters } };
}
