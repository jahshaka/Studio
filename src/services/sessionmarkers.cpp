/**************************************************************************
This file is part of JahshakaVR, VR Authoring Toolkit
http://www.jahshaka.com
Copyright (c) 2016-2026 EXEDOS LLC (www.exedos.com)

This is free software: you may copy, redistribute
and/or modify it under the terms of the MIT License

For more information see the LICENSE file
*************************************************************************/

#include "services/sessionmarkers.h"

#include "bridge/enginehost.h"
#include "services/engineerrorpump.h"
#include "services/jahlog.h"
#include "services/playbackservice.h"
#include "viewport/enginerenderdriver.h"

#include "irisgl/document/scenegraph/scene.h"
#include "irisgl/document/scenegraph/scenenode.h"
#include "irisgl/document/scenegraph/meshnode.h"
#include "irisgl/document/materials/material.h"

#include <QDateTime>

#include <string>
#include <unordered_set>

namespace {

EngineRenderDriver::Stats currentFrameStats()
{
    if (auto *driver = EngineHost::instance().driver()) return driver->stats();
    return EngineRenderDriver::Stats {};
}

/// The wall clock this session started on. A static rather than a member so
/// the quit summary can report the duration without being handed the object.
qint64 sessionStartMs()
{
    static const qint64 start = QDateTime::currentMSecsSinceEpoch();
    return start;
}

}   // namespace

void SessionMarkers::attach(PlaybackService *playback)
{
    if (!playback) return;
    sessionStartMs();   // pin the start now, not at the first play
    connect(playback, &PlaybackService::playModeEntered, this, &SessionMarkers::onPlayStart);
    connect(playback, &PlaybackService::editModeEntered, this, &SessionMarkers::onPlayStop);
}

void SessionMarkers::onPlayStart()
{
    // editModeEntered fires on paths that were never in play mode; only a
    // matched pair produces a bracket.
    const EngineRenderDriver::Stats s = currentFrameStats();
    mPlayStartMs = QDateTime::currentMSecsSinceEpoch();
    mRendered = s.rendered;
    mTicks = s.ticks;
    mSlow = s.slowFrames;
    mWorst = s.worstMs;
    mInPlay = true;
    JAH_LOG(JahLog::scene, Display, QStringLiteral("=== PLAY START ==="));
}

void SessionMarkers::onPlayStop()
{
    if (!mInPlay) return;
    mInPlay = false;
    const EngineRenderDriver::Stats s = currentFrameStats();
    const qint64 ms = QDateTime::currentMSecsSinceEpoch() - mPlayStartMs;
    const quint64 rendered = s.rendered - mRendered;
    const double fps = ms > 0 ? double(rendered) * 1000.0 / double(ms) : 0.0;

    // THE DECAY EVIDENCE. A delta across the bracket, not a snapshot: two play
    // sessions in one run become directly comparable, which is exactly the
    // comparison "it was fine when I opened it and slow twenty minutes later"
    // needs and has never had.
    JAH_LOG(JahLog::scene, Display,
            QStringLiteral("=== PLAY STOP === %1 ms | rendered %2 (%3 fps avg) idle ticks %4 | "
                           "workMs %5 worst %6 (session worst %7) | slowFrames +%8")
                // Ticks that drew nothing across the bracket — what `skipped`
                // was before the counter went (owner review answer Q3).
                .arg(ms).arg(rendered).arg(fps, 0, 'f', 1)
                .arg((s.ticks - s.rendered) - (mTicks - mRendered))
                .arg(s.workMs, 0, 'f', 2).arg(mWorst, 0, 'f', 1).arg(s.worstMs, 0, 'f', 1)
                .arg(s.slowFrames - mSlow));
}

void SessionMarkers::logSpaceSwitch(const QString &from, const QString &to)
{
    JAH_LOG(JahLog::ui, Log, QStringLiteral("space: %1 -> %2").arg(from, to));
}

SessionMarkers::SceneCounts SessionMarkers::sceneCounts(const iris::ScenePtr &scene)
{
    SceneCounts c;
    if (!scene) return c;
    c.nodes = int(scene->nodes.size());
    // THE MATERIAL ASSETS (USAGE-STATS-1 RV4): "did the scene get heavier"
    // wants the distinct materials, keyed on the ASSET's id - two meshes
    // wearing one material asset are one material. Only the set's size leaves.
    std::unordered_set<std::string> materials;
    for (auto it = scene->nodes.cbegin(); it != scene->nodes.cend(); ++it) {
        const iris::SceneNodePtr &node = it->second;
        if (!node) continue;
        switch (node->getSceneNodeType()) {
        case iris::SceneNodeType::Mesh: {
            ++c.meshes;
            const iris::MaterialPtr material = std::static_pointer_cast<iris::MeshNode>(node)->getMaterial();
            if (material && !material->guid.empty()) materials.insert(material->guid);
            break;
        }
        case iris::SceneNodeType::Light:          ++c.lights; break;
        case iris::SceneNodeType::Camera:         ++c.cameras; break;
        case iris::SceneNodeType::ParticleSystem: ++c.particles; break;
        case iris::SceneNodeType::Decal:          ++c.decals; break;
        default:                                  ++c.other; break;
        }
    }
    c.materials = int(materials.size());
    return c;
}

QStringList SessionMarkers::sceneStats(const iris::ScenePtr &scene)
{
    QStringList out;
    if (!scene) return out;
    const SceneCounts c = sceneCounts(scene);
    out << QStringLiteral("scene: %1 nodes (%2 mesh, %3 light, %4 camera, %5 particle, "
                          "%6 decal, %7 other), %8 materials")
               .arg(c.nodes).arg(c.meshes).arg(c.lights).arg(c.cameras)
               .arg(c.particles).arg(c.decals).arg(c.other).arg(c.materials);
    return out;
}

void SessionMarkers::logQuitSummary()
{
    const EngineRenderDriver::Stats s = currentFrameStats();
    const qint64 ms = QDateTime::currentMSecsSinceEpoch() - sessionStartMs();
    const QVariantMap errors = EngineErrorPump::instance().report();
    JAH_LOG(JahLog::app, Display,
            // `ticks - rendered` is what the deleted `skipped` counter was
            // (every counted tick either drew or did not), kept here because a
            // session summary is exactly the place a lifetime total belongs.
            QStringLiteral("session: %1 min | frames rendered %2 idle ticks %3 slow %4 | "
                           "worst frame %5 ms | engine errors recorded %6 suppressed %7")
                .arg(double(ms) / 60000.0, 0, 'f', 1)
                .arg(s.rendered).arg(s.ticks - s.rendered).arg(s.slowFrames)
                .arg(s.worstMs, 0, 'f', 1)
                .arg(errors.value(QStringLiteral("recorded")).toULongLong())
                .arg(errors.value(QStringLiteral("suppressed")).toULongLong()));
}
