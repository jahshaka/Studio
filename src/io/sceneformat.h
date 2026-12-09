/**************************************************************************
This file is part of JahshakaVR, VR Authoring Toolkit
http://www.jahshaka.com
Copyright (c) 2016-2026 EXEDOS LLC (www.exedos.com)

This is free software: you may copy, redistribute
and/or modify it under the terms of the MIT License

For more information see the LICENSE file
*************************************************************************/

#ifndef SCENEFORMAT_H
#define SCENEFORMAT_H

#include <QJsonObject>
#include <QJsonValue>
#include <QString>
#include <QVector>
#include <QtGlobal>

#include "irisgl/document/scenegraph/aamethod.h"

// -----------------------------------------------------------------------------
// THE SCENE FILE FORMAT — version 2 (SPECS/SCENEGRAPH_SPEC.md §3 step 4).
//
// v2 exists because v1 described a graph this program no longer has. Its node
// objects were a snapshot of `iris::SceneNode`'s FIELDS — a position, an euler
// triple, a child list that WAS the hierarchy — written by a walk over that
// list. There is exactly one hierarchy now and it is Ogre's (spec D2), a
// document node is a typed HANDLE onto it, and the file is a record of the
// handles' metadata plus the order the one tree holds them in.
//
// WHAT ACTUALLY CHANGED, and why each change is worth a version number:
//
//  1. `formatVersion`. v1 had no format version at all — `version` was the
//     app's CONTENT_VERSION, which moves for unrelated reasons and told a
//     reader nothing about the shape of what followed. A reader that cannot
//     name the format it is reading has to guess from key presence, which is
//     how "rot" ended up meaning two different things.
//
//  2. ROTATION IS A QUATERNION, once. v1 wrote the rotation TWICE: `rot` as an
//     euler triple (lossy — quaternion→euler→quaternion is not a fixed point in
//     float, so every save/reopen cycle rotated every rotated node a little
//     further) and `rotQuat` as the real thing, with the reader preferring the
//     second. v2 writes `rot` as the quaternion and nothing else, and the
//     reader reads nothing else (an euler triple is not read — FORWARD-ONLY-1).
//
//  3. MOBILITY is persisted, as the USER'S SETTING (iris::Mobility: the
//     "mobility" key, "static" | "movable"). Not the derived answer: the
//     resolution rule runs on every load, and writing its output would freeze
//     today's rule into every document. Only the places a human disagreed with
//     it are written. (The old boolean "static" key is not read.)
//
//  4. One writer per key. v1's type-specific writers reached back into the node
//     object and re-wrote keys the common writer had already written — `guid`
//     (mesh, particles) and `visible` (light, viewer, particles, decal) each had
//     up to four authors, and which one won depended on call order.
//
//  5. FRAGMENTS ARE FIRST CLASS (see SceneFragment). A subtree plus where it
//     belongs is now a named thing the writer produces and the reader consumes,
//     because three separate features want exactly that object: undo v1.5's
//     structural snapshots, the library's Object asset blobs (which have always
//     been a node object in a database row, just without a name), and script
//     copy/paste (`node.serialize` / `node.deserialize`).
//
// WHAT DID NOT CHANGE, deliberately. The node object stays FLAT — `material`,
// `children`, `name`, `type`, `mesh` at the top level — because the same object
// shape is a LIBRARY ASSET BLOB (`SceneWriter::writeSceneNode(blob, node,
// false)` in the import pipeline; `SceneReader::readSceneNode` on the other
// side in the asset viewer) and three more consumers walk those blobs by key
// (assetimporters' texture-guid substitution, AssetHelper::updateNodeMaterial,
// the Assets page's node tree). Regrouping the node object into `flags`/`data`
// sections would have rewritten a database format shipped inside every sample
// archive for a cosmetic gain. Recorded rather than done.
//
// NO BACKWARDS COMPATIBILITY (owner decisions D4 + FORWARD-ONLY-1): the app
// writes v2 and reads v2; nothing converts an older blob.
// -----------------------------------------------------------------------------
namespace sceneformat
{

/// The `format` key's value. A blob that does not carry it is v1 (or a library
/// asset blob, which has never carried a header of any kind).
inline const char *kFormatId() { return "jahshaka.scene"; }

/// What SceneWriter emits today.
constexpr int kVersion = 2;

/// The version of `projectObj`, 1 for anything written before v2 existed.
inline int versionOf(const QJsonObject &projectObj)
{
    const int v = projectObj.value(QStringLiteral("formatVersion")).toInt(0);
    return v > 0 ? v : 1;
}
/// THE VERSION GATE (STUDIO-HYGIENE-1, forward-only): "" when `projectObj` is this build's format, else
/// "format version N, made by a newer|an older Jahshaka; this build reads version 2" — a blob with no
/// formatVersion is v1, the format before v2. Nothing reads another version: a newer one read as this one
/// drops what that build added, an older one (v1: an euler `rot`, which is not read) comes back with every
/// rotation lost, and either is then saved back as v2. The open (openreads::readPlan) and the archive import
/// (Database::importProject) refuse with it, each naming what it read ("its scene is ...").
inline QString versionRefusal(const QJsonObject &projectObj)
{
    const int v = versionOf(projectObj);
    if (v == kVersion) return QString();
    return QStringLiteral("format version %1, made by %2 Jahshaka; this build reads version %3")
        .arg(v)
        .arg(v > kVersion ? QStringLiteral("a newer") : QStringLiteral("an older"))
        .arg(kVersion);
}
/// THE TREE GATE (forward-only): "" when `projectObj`'s scene holds its tree - a `rootNode` object with its `children`
/// array, which SceneWriter always writes - else "missing its tree (...)". A scene without one would open EMPTY and the
/// next save would write that over the row. The same two doors as versionRefusal refuse with it, after it.
inline QString treeRefusal(const QJsonObject &projectObj)
{
    const QJsonValue root = projectObj.value(QStringLiteral("scene")).toObject().value(QStringLiteral("rootNode"));
    if (root.isObject() && root.toObject().value(QStringLiteral("children")).isArray()) return QString();
    return QStringLiteral("missing its tree (no scene.rootNode object with its children array)");
}

/// The reflection roughness cutoff, in whole per cent, out of a scene object:
/// the `reflectionRoughnessCutoff` key (the World row's id, the engine desc's
/// field and the mirror push all share the name), clamped to the row's 5..100.
///
/// ABSENT = 40, which is the renderer's own answer — the reader-defaults trap:
/// an absent-key fallback that disagrees with the constructor ships the whole
/// corpus at the wrong value. document.characterisation asserts both.
inline int readReflectionRoughnessCutoff(const QJsonObject &sceneObj)
{
    return qBound(5, sceneObj.value(QStringLiteral("reflectionRoughnessCutoff")).toInt(40), 100);
}

/// THE ANTI-ALIASING PROFILE (AA-PROFILES-1) out of a scene object: `aaDesktop` and `aaHeadset` by NAME
/// (iris::aaMethodName), `aaQuality` (the render tier's SMAA preset, 0..3) clamped where read. ABSENT = the value the
/// caller passes in, which is the constructor's (the reader-defaults trap; document.aa_profile_round_trip asserts
/// both). AN UNKNOWN NAME IS REFUSED BY NAME: the field keeps the value passed in and the refusal is returned ("" when
/// there is none) - a file never picks a method this build does not have. SceneReader calls exactly this.
inline QString readAa(const QJsonObject &sceneObj, iris::AaMethod &desktop, iris::AaMethod &headset, int &quality)
{
    QString refused;
    const auto method = [&](const char *key, iris::AaMethod &field) {
        if (!sceneObj.contains(QLatin1String(key))) return;
        const QString name = sceneObj.value(QLatin1String(key)).toString();
        bool ok = false;
        const iris::AaMethod m = iris::aaMethodFromName(name.toUtf8().constData(), &ok);
        if (ok) field = m;
        else refused += QStringLiteral("%1%2 '%3' is not a method (%4)")
                            .arg(refused.isEmpty() ? QString() : QStringLiteral("; "), QLatin1String(key), name,
                                 QLatin1String(iris::aaMethodNames()));
    };
    method("aaDesktop", desktop);
    method("aaHeadset", headset);
    quality = qBound(0, sceneObj.value(QStringLiteral("aaQuality")).toInt(quality), 3);
    return refused;
}

/// The profile into a scene object: the two methods by NAME, the quality as the tier wrote it. SceneWriter calls
/// exactly this.
inline void writeAa(QJsonObject &sceneObj, iris::AaMethod desktop, iris::AaMethod headset, int quality)
{
    sceneObj[QStringLiteral("aaDesktop")] = QLatin1String(iris::aaMethodName(desktop));
    sceneObj[QStringLiteral("aaHeadset")] = QLatin1String(iris::aaMethodName(headset));
    sceneObj[QStringLiteral("aaQuality")] = quality;
}

} // namespace sceneformat

/// A SUBTREE, plus where in the document it belongs.
///
/// This is the unit undo v1.5 captures, the unit `node.serialize` returns and
/// the unit the library stores as an Object asset. `node` is exactly what
/// SceneWriter::writeSceneNode produces (and SceneReader::readSceneNode
/// consumes); the rest is the anchor that makes a REBUILD land in the same
/// place the original stood — which is the whole content of audit F5.
struct SceneFragment
{
    /// The subtree, in the node-object shape documented above.
    QJsonObject node;
    /// The guid of the parent the subtree hung under. Empty means the scene's
    /// root node (whose own guid is a per-document value nothing else knows).
    QString parentGuid;
    /// Its DOCUMENT sibling index under that parent (SceneNode::siblingIndex, the store
    /// — engine-owned nodes are never in it). -1 = append.
    int siblingIndex = -1;

    /// The subtree's SESSION identities, in PRE-ORDER (the order both the
    /// writer's child walk and the reader's produce), preserved across a
    /// capture/rebuild pair so that undo of a delete gives back the same
    /// `nodeId`s the rest of the process is still holding — SceneMirror keys
    /// its engine entries on them and the scripting layer hands them out as
    /// `id`. Deliberately NOT part of the scene FILE (`nodeId` is minted per
    /// open and means nothing across runs); it lives here because a fragment is
    /// also an in-memory undo record.
    ///
    /// Pre-order and not a guid map on purpose: node guids are not reliably
    /// unique in content that shipped (the Particles sample carried two nodes
    /// on one guid until it was re-authored), and a map would then hand two
    /// nodes the same id — the exact aliasing SceneMirror's entry table cannot
    /// survive. Empty = mint fresh ids, which is what a PASTE wants.
    QVector<qint64> nodeIds;

    bool isNull() const { return node.isEmpty(); }
};

#endif // SCENEFORMAT_H
