// THE SAVED FAMILY's CODEC, BELOW THE EDITOR (SAVED-SCENE-FORMAT-1 stage 2). One executable, ONE PROOF A ROW: each row
// runs it with `--case <name>` (tests/document/CMakeLists.txt). It links IrisDocument ALONE (document.standalone's shape)
// and every case first asserts the process loaded no Qt, IrisGL or engine library.
//
//  world_stored  (document.world_stored) THE WORLD AS STORED: for each picked mode (four tiers and Custom) x Photon (off,
//                each tier) x one row pinned at an off-tier value (shadowResolution 3000 - legal off the row's table -
//                and a giMode pin included) x one unpinned deviation: applyStored(storedOf(S)) on a fresh scene gives every
//                row's get equal to S's; its overrides are S's pins plus the deviating rows (CALL 4: a deviation is
//                stored as a pin), each with S's value; and storedOf of the rebuilt scene is the same record (the fixed
//                point). With Photon OFF every Photon-tiered value is stored plainly and none is a pin (the lead's
//                ruling (B): readers see them with Photon off). A `photon` id in `pinned` installs no pin. CONTROL: a scene at a plain tier with Photon at the
//                same tier stores ZERO World-tiered values and exactly the 6 untiered rows (the derivation is real;
//                AA-PROFILES-1 added the two anti-aliasing profile rows).
//  material_list_order  (document.material_list_order) every PbrMaterial List row's labels equal the frozen list (the
//                file stores the INDEX: CALL 6). CONTROL: the List rows compared.
//  scene_roundtrip  (document.scene_roundtrip) D = every node type with EVERY field off its default; D0 = the same shape
//                at the constructors'. COVERAGE (the control): every leaf of encode(D) differs from encode(D0)'s;
//                FIXED POINT: the text of encode(decode(encode(D))) is encode(D)'s; ABSENT = CONSTRUCTOR: each member of
//                encode(D0) removed, the trip gives encode(D0) back; THE INVALID colour is null and reads invalid; three
//                names in three scripts survive. No binder: no reference is lost when nothing resolves.
//  scene_tree    (document.scene_tree) a chain 200 deep round-trips; N nodes over D materials store D; the bytes grow
//                linearly in N; a bad parent, an out-of-table material, another format and another version are each
//                REFUSED by name with a null result.
//  scene_nonfinite  (document.scene_nonfinite) a NaN and an infinity are written null and counted (the first path
//                named); the decode reads the constructors' values. CONTROL: a finite document counts 0.
//  asset_keys    (document.asset_keys) on D with every asset slot (the scene level and skyCubeFaces included) a fresh
//                guid: collectAssetRefs returns each one (CONTROL: the count equals the slots set); remapAssetGuids of
//                all of them leaves no old guid in the text and moves no node guid.
//  scene_codec_cost (document.scene_codec_cost, label `measure`) a REPORT on stage 1's harness shape: walk, intern
//                and text ms, bytes; asserts bytes and the material table's 2x gain (the premise's STOP).
#include "irisgl/core/guid.h"
#include "irisgl/core/json.h"
#include "irisgl/core/value.h"
#include "irisgl/document/animation/animation.h"
#include "irisgl/document/animation/keyframeanimation.h"
#include "irisgl/document/animation/locomotion.h"
#include "irisgl/document/animation/propertyanim.h"
#include "irisgl/document/animation/skeletalanimation.h"
#include "irisgl/document/format/assetkeys.h"
#include "irisgl/document/format/format.h"
#include "irisgl/document/format/scenecodec.h"
#include "irisgl/document/format/treecodec.h"
#include "irisgl/document/format/worldstored.h"
#include "irisgl/document/mapvalue.h"
#include "irisgl/document/materials/material.h"
#include "irisgl/document/physics/avatarmovement.h"
#include "irisgl/document/physics/physicsproperties.h"
#include "irisgl/document/scenegraph/cameralens.h"
#include "irisgl/document/scenegraph/looks.h"
#include "irisgl/document/scenegraph/vrworldrows.h"
#include "irisgl/document/materials/pbrmaterial.h"
#include "irisgl/document/properties/property.h"
#include "irisgl/document/properties/valueshapes.h"
#include "irisgl/document/scenegraph/cameranode.h"
#include "irisgl/document/scenegraph/decalnode.h"
#include "irisgl/document/scenegraph/lightnode.h"
#include "irisgl/document/scenegraph/meshnode.h"
#include "irisgl/document/scenegraph/particlesystemnode.h"
#include "irisgl/document/scenegraph/scene.h"
#include "irisgl/document/scenegraph/worldmodes.h"

#include <link.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <functional>
#include <limits>
#include <map>
#include <set>
#include <string>
#include <vector>

static int failures = 0;
static int checks = 0;
#define CHECK(cond, ...) do { ++checks; if (!(cond)) { ++failures; std::printf("FAIL: "); std::printf(__VA_ARGS__); \
                              std::printf("\n"); } } while (0)
#define SAY(cond, ...) do { ++checks; std::printf((cond) ? "ok:   " : "FAIL: "); std::printf(__VA_ARGS__); \
                            std::printf("\n"); if (!(cond)) ++failures; } while (0)

// ---- the link: IrisDocument alone (document.standalone's law (a)) ----
static int collect(dl_phdr_info *info, size_t, void *data)
{
    static_cast<std::vector<std::string> *>(data)->push_back(info->dlpi_name ? info->dlpi_name : "");
    return 0;
}

static void linksDocumentAlone()
{
    std::vector<std::string> loaded;
    dl_iterate_phdr(collect, &loaded);
    const char *bad[] = {"libQt", "libIrisGL", "libOgre", "libJahshaka"};
    int ours = 0;
    for (const std::string &l : loaded) {
        const std::string base = l.substr(l.rfind('/') + 1);
        if (base.rfind("libIrisDocument", 0) == 0 || base.rfind("libIrisCore", 0) == 0) ++ours;
        for (const char *b : bad)
            if (base.rfind(b, 0) == 0) SAY(false, "a library this program must not load: %s", l.c_str());
    }
    SAY(ours == 2, "the process links IrisDocument and IrisCore alone (%d of %zu objects are ours)", ours,
        loaded.size());
    // stage 2's FIRST STEP, kept: every node type the codec carries constructs on IrisDocument alone
    const iris::ScenePtr s = iris::Scene::create();
    s->getRootNode()->addChild(iris::CameraNode::create());
    s->getRootNode()->addChild(iris::ParticleSystemNode::create());
    s->getRootNode()->addChild(iris::DecalNode::create());
    s->getRootNode()->addChild(iris::LightNode::create());
    const iris::MeshNodePtr mesh = iris::MeshNode::create();
    s->getRootNode()->addChild(mesh);
    mesh->addAnimation(iris::Animation::create("clip"));
    SAY(s->getRootNode()->children().size() == 5, "a camera, an emitter, a decal, a light and a mesh with an animation "
        "construct with no engine");
}

// ---- world_stored ----
using worldmodes::Mode;
using worldmodes::PhotonTier;
using worldmodes::Row;
using worldmodes::TierSpace;

static int offValue(const Row &r, int current)
{
    if (r.id == "shadowResolution") return 3000;   // legal off the row's table (worldmodes.h: pinRowValue)
    switch (r.type) {
    case worldmodes::RowType::Bool: return current ? 0 : 1;
    case worldmodes::RowType::Enum:
        for (const worldmodes::EnumOption &o : r.options)
            if (o.value != current) return o.value;
        return current;
    case worldmodes::RowType::Int: return current != r.maxValue ? r.maxValue : r.minValue;
    }
    return current;
}

static std::map<std::string, int> gets(const iris::ScenePtr &s)
{
    std::map<std::string, int> out;
    for (const Row &r : worldmodes::rows())
        if (r.get) out[r.id] = r.get(s);
    return out;
}

static bool sameStored(const iris::format::WorldStored &a, const iris::format::WorldStored &b)
{
    return a.mode == b.mode && a.photonOn == b.photonOn && a.photonTier == b.photonTier && a.values == b.values &&
           a.pinned == b.pinned;
}

static int caseWorldStored()
{
    const Mode modes[] = {Mode::Low, Mode::Medium, Mode::High, Mode::Epic, Mode::Custom};
    int scenes = 0, giModePins = 0, offTable = 0, deviationsStored = 0;
    for (Mode m : modes) {
        for (int p = -1; p < 4; ++p) {   // -1: Photon off; 0..3: on at that tier
            for (const Row &pin : worldmodes::rows()) {
                if (pin.id == worldmodes::photonRowId() || !pin.set) continue;
                const iris::ScenePtr s = iris::Scene::create();
                worldmodes::setMode(s, m);
                worldmodes::setPhoton(s, p >= 0, PhotonTier(p >= 0 ? p : 3));
                // one pin at an off-tier value, through the setters' path (written, then pinned)
                const int pv = offValue(pin, worldmodes::resolved(s, pin));
                pin.set(s, pv);
                worldmodes::pinRowValue(s, pin.id, pv);
                // one unpinned deviation on a World-tiered row the pin is not
                const Row *dev = worldmodes::row(pin.id == "bloom" ? "hdr" : "bloom");
                dev->set(s, offValue(*dev, worldmodes::resolved(s, *dev)));
                ++scenes;
                giModePins += pin.id == "giMode" && s->worldOverrides.find("giMode");
                offTable += pin.id == "shadowResolution" && s->shadowResolution == 3000;

                const iris::format::WorldStored st = iris::format::storedOf(s);
                const iris::ScenePtr f = iris::Scene::create();
                iris::format::applyStored(f, st);
                const std::string at = "mode " + worldmodes::modeName(m) + ", photon " +
                                       (p < 0 ? std::string("off") : worldmodes::photonTierName(PhotonTier(p))) +
                                       ", pin " + pin.id;
                const auto gs = gets(s), gf = gets(f);
                for (const auto &g : gs)
                    CHECK(gf.at(g.first) == g.second, "%s: row %s reads %d after the trip, %d before", at.c_str(),
                          g.first.c_str(), gf.at(g.first), g.second);
                // the overrides: S's pins, each with its value, plus the stored deviations
                iris::Value want = s->worldOverrides;
                for (const std::string &id : st.pinned)
                    if (!s->worldOverrides.find(id)) {
                        (void)want.set(id, iris::Value(worldmodes::resolved(s, *worldmodes::row(id))));
                        ++deviationsStored;
                    }
                CHECK(iris::sameMembers(f->worldOverrides, want), "%s: the overrides after the trip are S's pins "
                      "plus the deviations (%zu members, want %zu)", at.c_str(), f->worldOverrides.asObject().size(),
                      want.asObject().size());
                CHECK(sameStored(iris::format::storedOf(f), st), "%s: storedOf the rebuilt scene is the same record",
                      at.c_str());
            }
        }
    }
    SAY(failures == 0, "%d scenes (5 modes x 5 Photon states x every row pinned) round-trip every row's value, the "
        "overrides and the record", scenes);
    SAY(giModePins > 0 && offTable > 0, "the fixture holds a giMode pin (%d scenes) and an off-table shadow resolution "
        "of 3000 (%d scenes)", giModePins, offTable);
    SAY(deviationsStored > 0, "an unpinned deviation is stored as a pin (%d)", deviationsStored);

    // a `photon` id in `pinned` installs no pin (5 of the 21 sample archives carried one)
    iris::format::WorldStored hostile = iris::format::storedOf(iris::Scene::create());
    hostile.pinned.push_back(worldmodes::photonRowId());
    hostile.values.emplace_back(worldmodes::photonRowId(), 1);
    const iris::ScenePtr h = iris::Scene::create();
    iris::format::applyStored(h, hostile);
    SAY(!h->worldOverrides.find(worldmodes::photonRowId()), "a stored `photon` pin is ignored: no photon pin after "
        "the apply");

    // PHOTON OFF (the lead's ruling (B)): every Photon-tiered value stored plainly, none of them a pin
    {
        const iris::ScenePtr s = iris::Scene::create();
        worldmodes::setMode(s, Mode::Low);
        worldmodes::setPhoton(s, false, PhotonTier::Epic);
        const iris::format::WorldStored st = iris::format::storedOf(s);
        int photonValues = 0, photonPins = 0, photonRows = 0;
        for (const Row &r : worldmodes::rows()) photonRows += r.tierSpace == TierSpace::Photon;
        for (const auto &v : st.values) photonValues += worldmodes::row(v.first)->tierSpace == TierSpace::Photon;
        for (const auto &id : st.pinned) photonPins += worldmodes::row(id)->tierSpace == TierSpace::Photon;
        SAY(photonRows > 0 && photonValues == photonRows && photonPins == 0, "Photon off: all %d Photon-tiered values "
            "stored (%d), none pinned (%d)", photonRows, photonValues, photonPins);
    }

    // CONTROL: a plain tier stores no World-tiered value, and exactly the untiered rows
    int untiered = 0;
    for (const Row &r : worldmodes::rows()) untiered += r.tierSpace == TierSpace::None;
    for (Mode m : {Mode::Low, Mode::Medium, Mode::High, Mode::Epic}) {
        const iris::ScenePtr s = iris::Scene::create();
        worldmodes::setMode(s, m);
        const iris::format::WorldStored st = iris::format::storedOf(s);
        int tiered = 0;
        for (const auto &v : st.values) tiered += worldmodes::row(v.first)->tierSpace != TierSpace::None;
        SAY(tiered == 0 && int(st.values.size()) == untiered && untiered == 6 && st.pinned.empty(),
            "CONTROL: %s stores %d tiered value(s), %zu value(s) in all (the %d untiered rows), %zu pin(s)",
            worldmodes::modeName(m).c_str(), tiered, st.values.size(), untiered, st.pinned.size());
    }
    return failures;
}

// ---- the codec's fixtures (scene_roundtrip, scene_tree, scene_nonfinite, scene_codec_cost) ----
static std::string pretty(const iris::Value &v)
{
    std::string out, why;
    if (!iris::json::writePretty(v, out, why)) return "UNWRITABLE: " + why;
    return out;
}

/// Every leaf of `v` (a scalar, an empty array or object) by its path, as its compact text.
static void leaves(const iris::Value &v, const std::string &path, std::map<std::string, std::string> &out)
{
    if (v.kind() == iris::Kind::Object && !v.asObject().empty()) {
        for (const auto &m : v.asObject()) leaves(m.second, path + "." + m.first, out);
    } else if (v.kind() == iris::Kind::Array && !v.asArray().empty()) {
        for (std::size_t i = 0; i < v.asArray().size(); ++i) leaves(v.asArray()[i], path + "[" + std::to_string(i) + "]", out);
    } else {
        std::string text, why;
        iris::json::write(v, text, why);
        out[path] = text;
    }
}

/// Every leaf of a block moved off its value (a number scaled or nudged, an integer + 1, a bool flipped, a string
/// suffixed): a whole block set "off its default" without naming its fields.
static iris::Value perturb(const iris::Value &v)
{
    switch (v.kind()) {
    case iris::Kind::Bool: return iris::Value(!v.asBool());
    case iris::Kind::Int: return iris::Value(v.asInt() + 1);
    case iris::Kind::Number: return iris::Value(v.asNumber() != 0.0 ? v.asNumber() * 0.75 : 0.125);
    case iris::Kind::String: return iris::Value(v.asString() + "-x");
    case iris::Kind::Array: {
        iris::Value::Array a;
        for (const iris::Value &e : v.asArray()) a.push_back(perturb(e));
        return iris::Value(std::move(a));
    }
    case iris::Kind::Object: {
        iris::Value::Object o;
        for (const auto &m : v.asObject()) o.emplace_back(m.first, perturb(m.second));
        return iris::Value(std::move(o));
    }
    default: return v;
    }
}

/// A value of `r` other than `a` and `b` (an Enum's option, a Bool's other state, an Int inside its range).
static int otherThan(const Row &r, int a, int b)
{
    if (r.type == worldmodes::RowType::Enum)
        for (const worldmodes::EnumOption &o : r.options)
            if (o.value != a && o.value != b) return o.value;
    if (r.type == worldmodes::RowType::Bool) return a ? 0 : 1;
    for (int v = r.minValue; v <= r.maxValue; ++v)
        if (v != a && v != b) return v;
    return a;
}

static float nudge(float v) { return v != 0.0f ? v * 0.75f + 0.0625f : 0.375f; }

static iris::AnimationPtr fullAnimation(const char *name)
{
    const iris::AnimationPtr anim = iris::Animation::create(name);
    auto *alpha = new iris::FloatPropertyAnim();
    alpha->setName("alpha");
    auto *key = alpha->getKeyFrame(0)->addKey(0.5f, 0.25);
    key->leftSlope = 0.5f;
    key->rightSlope = -0.5f;
    key->leftTangent = iris::TangentType::Linear;
    key->rightTangent = iris::TangentType::Constant;
    key->handleMode = iris::HandleMode::Broken;
    anim->addPropertyAnim(alpha);
    auto *pos = new iris::Vector3DPropertyAnim();
    pos->setName("position");
    for (int i = 0; i < 3; ++i) pos->getKeyFrame(i)->addKey(float(i) + 1.5f, 0.75);
    anim->addPropertyAnim(pos);
    auto *colour = new iris::ColorPropertyAnim();
    colour->setName("colour");
    for (int i = 0; i < 4; ++i) colour->getKeyFrame(i)->addKey(0.25f * float(i) + 0.1f, 1.25);
    anim->addPropertyAnim(colour);
    const iris::SkeletalAnimationPtr clip = iris::SkeletalAnimation::create();
    clip->name = "Run";
    clip->assetGuid = "clip-guid";
    anim->setSkeletalAnimation(clip);
    anim->setLooping(!anim->getLooping());
    anim->setLength(7.5f);   // last, as the decode sets it
    return anim;
}

/// Every row of a material off its default (its texture rows each name an asset).
static iris::PbrMaterialPtr fullMaterial()
{
    const iris::PbrMaterialPtr m = iris::PbrMaterial::create();
    for (iris::Property *p : m->properties()) {
        switch (p->type) {
        case iris::PropertyType::Bool:
            m->setValue(p->name, iris::Value(!static_cast<iris::BoolProperty *>(p)->value));
            break;
        case iris::PropertyType::Float: {
            const auto *fp = static_cast<iris::FloatProperty *>(p);
            const float lo = fp->minValue, hi = fp->maxValue > fp->minValue ? fp->maxValue : fp->value + 4.0f;
            float v = lo + (hi - lo) * 0.37f;
            if (v == fp->value) v = lo + (hi - lo) * 0.61f;
            m->setValue(p->name, iris::Value(double(v)));
            break;
        }
        case iris::PropertyType::List: {
            const auto *lp = static_cast<iris::ListProperty *>(p);
            m->setValue(p->name, iris::Value(int((lp->value + 1) % int(lp->labels.size()))));
            break;
        }
        case iris::PropertyType::Color:
            m->setValue(p->name, iris::colourRowValue(iris::SrgbColor::fromRgbF(0.25f, 0.5f, 0.75f, 0.5f)));
            break;
        case iris::PropertyType::Texture:
            m->setValue(p->name, iris::Material::textureRef(std::string(), "tex-" + p->name));
            break;
        default:
            break;
        }
    }
    m->setValue("textureVelocityU", iris::Value(0.5));
    m->setValue("textureVelocityV", iris::Value(-0.25));
    m->setGuid("graph-guid");
    m->setName("Café material");
    return m;
}

struct Fixture {
    iris::ScenePtr scene;
    iris::SceneNodePtr empty, mesh, light, camera, emitter, decal;
};

/// D (`full`): a document with every node type and EVERY field set off its default; D0: the same shape (the same
/// node types in the same places, the mesh with a fresh material, the empty with an avatar and a physics body) at the
/// constructors' values.
static Fixture buildDocument(bool full)
{
    Fixture fx;
    const iris::ScenePtr s = iris::Scene::create();
    fx.scene = s;
    fx.empty = iris::SceneNode::create();
    fx.mesh = iris::MeshNode::create();
    fx.light = iris::LightNode::create();
    fx.camera = iris::CameraNode::create();
    fx.emitter = iris::ParticleSystemNode::create();
    fx.decal = iris::DecalNode::create();
    s->getRootNode()->addChild(fx.empty, false);
    fx.empty->addChild(fx.mesh, false);
    s->getRootNode()->addChild(fx.light, false);
    s->getRootNode()->addChild(fx.camera, false);
    s->getRootNode()->addChild(fx.emitter, false);
    fx.emitter->addChild(fx.decal, false);
    auto &mesh = static_cast<iris::MeshNode &>(*fx.mesh);
    mesh.setMaterial(full ? fullMaterial() : iris::PbrMaterial::create());
    fx.empty->setAvatarComponent(iris::AvatarMovementPtr(new iris::AvatarMovement()));
    fx.empty->isPhysicsBody = true;
    if (!full) return fx;

    // ---- the World node and every node's common keys ----
    const iris::SceneNodePtr all[] = {s->getRootNode(), fx.empty, fx.mesh, fx.light, fx.camera, fx.emitter, fx.decal};
    int i = 0;
    for (const iris::SceneNodePtr &n : all) {
        ++i;
        n->setAttached(!n->isAttached());
        n->setPickable(!n->isPickable());
        n->setScaleLock(!n->getScaleLock());
        n->setVisible(!n->isVisible());
        n->_setMobility(i % 2 ? iris::Mobility::Static : iris::Mobility::Movable);
        n->setPlanarReflector(!n->getPlanarReflector());
        n->setProbeGridExcluded(!n->getProbeGridExcluded());
        n->setShadowCastingEnabled(!n->getShadowCastingEnabled());
        n->setLightMask(0x5u + std::uint32_t(i));
        n->setSocketAttachment("owner-" + std::to_string(i), "socket-" + std::to_string(i));
        n->collisionEnabled = !n->collisionEnabled;
        if (n != s->getRootNode()) {   // the World node's transform is the identity the graph is expressed in
            n->setLocalPos(iris::Vec3(1.5f * i, -2.0f, 0.25f));
            n->setLocalRot(iris::Quat(0.9f, 0.1f * i, 0.2f, 0.3f).normalized());
            n->setLocalScale(iris::Vec3(2.0f, 0.5f, 1.25f + i));
        }
        const iris::AnimationPtr anim = fullAnimation("walk");
        n->addAnimation(fullAnimation("idle"));
        n->addAnimation(anim);
        n->setAnimation(anim);
    }
    s->getRootNode()->setName("World of 🎨");
    fx.empty->setName("Café");
    fx.mesh->setName("漢字");
    fx.light->setName("🎨");
    fx.camera->setName("camera");
    fx.emitter->setName("emitter");
    fx.decal->setName("decal");

    // ---- the empty's components ----
    {
        iris::AvatarMovementParams p;
        float *fields[] = {&p.walkSpeed, &p.runSpeed, &p.maxAcceleration, &p.brakingDeceleration, &p.groundFriction,
                           &p.jumpVelocity, &p.coyoteTime, &p.jumpReArm, &p.airControl, &p.gravityScale,
                           &p.maxStepHeight, &p.walkableFloorAngle, &p.rotationRate, &p.capsuleRadius, &p.capsuleHeight};
        for (float *f : fields) *f = nudge(*f);
        p.jumpCount += 2;
        p.orientRotationToMovement = !p.orientRotationToMovement;
        p.capsuleAuto = !p.capsuleAuto;
        fx.empty->avatar()->setParams(p);
        fx.empty->avatarLink.asset = "avatar-guid";
        fx.empty->avatarLink.version = "avatar-oid";
        fx.empty->avatarLink.name = "Avatar";
        auto loco = iris::AvatarLocomotionPtr(new iris::AvatarLocomotion());
        iris::ClipRoles roles;
        for (int r = 0; r < iris::kClipRoleCount; ++r) roles.set(iris::ClipRole(r), "clip" + std::to_string(r));
        loco->markRolesFromFile(roles, false);
        std::string err;
        loco->setAssetPreservingDefaultFlag(iris::buildDefaultLocomotionAsset(roles, 2.0f, 5.0f), &err);
        fx.empty->setLocomotionComponent(loco);
        iris::PhysicsProperty &ph = fx.empty->physicsProperty;
        ph.centerOfMass = iris::Vec3(0.1f, 0.2f, 0.3f);
        ph.pivotPoint = iris::Vec3(0.4f, 0.5f, 0.6f);
        ph.isStatic = !ph.isStatic;
        ph.objectCollisionMargin = nudge(ph.objectCollisionMargin);
        ph.objectDamping = nudge(ph.objectDamping);
        ph.objectMass = nudge(ph.objectMass);
        ph.objectFriction = nudge(ph.objectFriction);
        ph.objectRestitution = nudge(ph.objectRestitution);
        ph.shape = iris::PhysicsCollisionShape::ConvexHull;
        ph.type = iris::PhysicsType::RigidBody;
        iris::ConstraintProperty c;
        c.constraintFrom = "from-guid";
        c.constraintTo = "to-guid";
        c.constraintType = iris::PhysicsConstraintType::Dof6;
        ph.constraints.push_back(c);
    }
    // ---- the mesh ----
    mesh.meshPath = "mesh-guid";
    mesh.meshIndex = 3;
    mesh.setFaceCullingMode(iris::FaceCullingMode::Front);
    mesh.defaultFloor = true;
    {
        iris::Socket socket;
        socket.name = "grip";
        socket.boneName = "hand";
        socket.position = iris::Vec3(0.1f, 0.2f, 0.3f);
        socket.rotation = iris::Quat(0.8f, 0.2f, 0.3f, 0.4f).normalized();
        socket.scale = iris::Vec3(1.5f, 1.5f, 1.5f);
        socket.builtIn = true;
        mesh.setSockets({socket});
    }
    // ---- the light (a sky light with a cubemap dome) ----
    {
        auto &l = static_cast<iris::LightNode &>(*fx.light);
        l.setLightType(iris::LightType::Sky);
        float *fields[] = {&l.intensity, &l.distance, &l.sourceRadius, &l.spotCutOff, &l.spotCutOffSoftness,
                           &l.spotFalloff, &l.rectWidth, &l.rectHeight};
        for (float *f : fields) *f = nudge(*f);
        l.doubleSided = !l.doubleSided;
        l.forwardShadingPriority = 2;
        l.followsAtmosphere = !l.followsAtmosphere;
        l.iesProfileGuid = "ies-guid";
        l.skySource = iris::SkyLightSource::Cubemap;
        iris::Value::Object faces;
        for (const char *face : {"front", "back", "left", "right", "top", "bottom"})
            faces.emplace_back(face, iris::Value(std::string("face-") + face));
        l.skyCubeFaces = iris::Value(std::move(faces));
        l.color = iris::SrgbColor::fromRgbF(0.1f, 0.2f, 0.3f, 0.5f);
        l.shadowMap.shadowType = iris::ShadowMapType::Hard;
        l.shadowMap.setResolution(l.shadowMap.resolution == 1024 ? 2048 : 1024);
    }
    // ---- the camera ----
    {
        auto &c = static_cast<iris::CameraNode &>(*fx.camera);
        c.angle = 33.0f;
        c.nearClip = 0.5f;
        c.farClip = 512.0f;
        c.aspectRatio = 2.25f;
        c.setOrthagonalZoom(7.0f);
        c.setProjection(iris::CameraProjection::Orthogonal);
        c.sensorWidth = 24.5f;
        c.sensorHeight = 18.5f;
        c.authorMode = iris::CameraAuthorMode::Millimeters;
        c.sensorFit = iris::CameraSensorFit::Horizontal;
        c.anamorphicSqueeze = 1.5f;
        c.lensShiftX = 0.25f;
        c.lensShiftY = -0.25f;
        c.constrainAspect = !c.constrainAspect;
        c.dofEnabled = !c.dofEnabled;
        c.focusMode = iris::CameraFocusMode::Track;
        c.focusDistance = 4.5f;
        c.focusTarget = "target-guid";
        c.fStop = 2.75f;
        c.focusOffset = 0.3f;
        c.smoothFocus = !c.smoothFocus;
        c.focusSmoothingSpeed = 2.5f;
        c.minFocusDistance = 0.7f;
        c.bladeCount = 9;
        c.focusPlaneVisible = !c.focusPlaneVisible;
        c.outputHeight = 720;
        c.bodyVisible = !c.bodyVisible;
        c.exposureMode = iris::CameraExposureMode::Manual;
        c.exposure = 1.5f;
        c.exposureMin = -2.5f;
        c.exposureMax = 5.5f;
        int count = 0;
        const iris::CameraPostKey *keys = iris::cameraPostKeys(count);
        for (int k = 0; k < count; ++k) {
            if (keys[k].type == iris::CameraPostKeyType::Number) { c.setPostOverride(keys[k].id, iris::Value(0.75)); break; }
        }
    }
    // ---- the emitter: every field, one fade THE INVALID colour ----
    {
        auto &p = static_cast<iris::ParticleSystemNode &>(*fx.emitter);
        float *fields[] = {&p.particlesPerSecond, &p.particleScale, &p.gravityComplement, &p.lifeLength, &p.speed,
                           &p.speedError, &p.lifeError, &p.scaleError, &p.coneAngle, &p.turbulence,
                           &p.rotationSpeedMin, &p.rotationSpeedMax, &p.burstDuration, &p.burstRepeatDelay,
                           &p.startDelay, &p.colourFadeSwitch, &p.scaleRate};
        for (float *f : fields) *f = nudge(*f);
        p.dissipate = !p.dissipate;
        p.dissipateInv = !p.dissipateInv;
        p.randomRotation = !p.randomRotation;
        p.useAdditive = !p.useAdditive;
        p.alphaHash = !p.alphaHash;
        p.distortion = !p.distortion;
        p.scaleRateMultiply = !p.scaleRateMultiply;
        p.maxParticles += 7;
        p.textureGuid = "particle-guid";
        p.shape = iris::ParticleEmitterShape::Ring;
        p.orientation = iris::ParticleOrientation::StretchedVelocity;
        p.preset = iris::ParticlePreset::Smoke;
        p.extents = iris::Vec3(3.0f, 4.0f, 5.0f);
        p.innerExtents = iris::Vec3(0.5f, 0.75f, 1.0f);
        p.wind = iris::Vec3(0.25f, 0.0625f, -1.0f);
        p.emitColourStart = iris::SrgbColor::fromRgbF(0.9f, 0.8f, 0.7f, 0.6f);
        p.emitColourEnd = iris::SrgbColor::fromRgbF(0.1f, 0.2f, 0.3f, 0.4f);
        p.colourFade1 = iris::SrgbColor();   // THE INVALID colour (the open red: null, never {0,0,0,1})
        p.colourFade2 = iris::SrgbColor::fromRgbF(0.5f, 0.25f, 0.125f, 0.75f);
        p.colourRampGuid = "ramp-guid";
        p.colourKeys = {{0.25f, 0.1f, 0.2f, 0.3f, 0.4f}, {0.75f, 0.5f, 0.6f, 0.7f, 0.8f}};
        p.scaleKeys = {{0.5f, 2.0f}};
    }
    // ---- the decal ----
    {
        auto &d = static_cast<iris::DecalNode &>(*fx.decal);
        d.textureGuid = "decal-guid";
        d.normalGuid = "decal-normal-guid";
        d.emissiveGuid = "decal-emissive-guid";
        float *fields[] = {&d.width, &d.height, &d.depth, &d.metalness, &d.roughness};
        for (float *f : fields) *f = nudge(*f);
        d.ignoreAlphaDiffuse = !d.ignoreAlphaDiffuse;
    }

    // ---- the World's keys ----
    s->setSkyRealistic(iris::Scene::skyRealisticFromJson(perturb(iris::Scene::skyRealisticJson(iris::SkyRealistic()))));
    s->skyType = iris::SkyType::REALISTIC;
    for (const char *block : {"SingleColor", "Gradient"})
        s->skyData.insert_or_assign(block, perturb(iris::valueOr(s->skyData, block)));
    s->skyData.insert_or_assign("Equirectangular", iris::Value(iris::Value::Object{{"equiSkyGuid", iris::Value("equi-guid")}}));
    {
        iris::Value::Object cube;
        for (const char *face : {"front", "back", "left", "right", "top", "bottom"})
            cube.emplace_back(face, iris::Value(std::string("cube-") + face));
        s->skyData.insert_or_assign("Cubemap", iris::Value(std::move(cube)));
    }
    s->skyGuid = "sky-guid";
    s->sunLightGuid = "sun-guid";
    s->sunDiscVisible = !s->sunDiscVisible;
    s->sunDiscInProbes = !s->sunDiscInProbes;
    s->sunDiscSize = 2.5f;
    for (const vrworldrows::Row &r : vrworldrows::rows()) {
        const double v = r.get(s);
        if (r.kind == vrworldrows::Kind::Number) r.set(s, v != r.minValue ? r.minValue + 0.5 : r.maxValue - 0.5);
        else if (r.kind == vrworldrows::Kind::Flag) r.set(s, v != 0.0 ? 0.0 : 1.0);
        else for (const vrworldrows::Option &o : r.options) if (o.value != int(v)) { r.set(s, o.value); break; }
    }
    s->clouds = iris::CloudLayer::fromJson(perturb(iris::CloudLayer().toJson()));
    s->clouds.weatherMapGuid = "weather-guid";
    s->heightFog = iris::HeightFog::fromJson(perturb(iris::HeightFog().toJson()));
    s->sunContact = iris::SunContact::fromJson(perturb(iris::SunContact().toJson()));
    s->ambientMusicGuid = "music-guid";
    s->ambientMusicVolume = 42.0f;
    s->setWorldGravity(-3.5f);
    s->fogColor = iris::SrgbColor::fromRgbF(0.25f, 0.5f, 0.75f, 0.5f);
    s->sunContact.resolution = s->sunContact.resolution == iris::SunContactResolution::Half
                                   ? iris::SunContactResolution::Full : iris::SunContactResolution::Half;
    s->fogEnabled = !s->fogEnabled;
    s->fogDensity = nudge(s->fogDensity);
    s->fogHeightDensity = nudge(s->fogHeightDensity);
    s->fogHeightFalloff = nudge(s->fogHeightFalloff);
    s->fogHeightLevel = nudge(s->fogHeightLevel);
    s->particleTimeScale = 0.5f;
    s->exposure = 1.25f;
    s->exposureMin = -3.0f;
    s->exposureMax = 4.0f;
    s->exposureMeterLowPercent = 15.0f;
    s->exposureMeterHighPercent = 85.0f;
    s->bloomThreshold = nudge(s->bloomThreshold);
    s->bloomKnee = nudge(s->bloomKnee);
    s->bloomAmount = 1.5f;
    const iris::ScenePtr ctor = iris::Scene::create();
    for (int k = 0; k < iris::lens::ImageParamCount; ++k) {
        const iris::lens::ImageParamDef &d = iris::lens::imageParams()[k];
        s->image[k] = d.minValue + (d.maxValue - d.minValue) * 0.37f;
        if (s->image[k] == ctor->image[k]) s->image[k] = d.minValue + (d.maxValue - d.minValue) * 0.61f;
    }
    s->ssaoPower = 2.5f;
    s->ssaoRadius = 3.5f;
    s->ssrMarch = (s->ssrMarch + 1) % 3;
    s->distortionStrength = 2.5f;
    {
        int count = 0;
        const iris::LookDef *looks = iris::lookCatalogue(count);
        s->looks = iris::normalizeLookStack(iris::Value(iris::Value::Array{iris::makeLookEntry(looks[0])}));
    }
    s->planarReflectionResolution = 512;
    s->giUpdateBudget = 77;
    s->giPccGrid = iris::Vec3(4.0f, 5.0f, 6.0f);
    s->giProbeHdr = s->giProbeHdr == 1 ? 0 : 1;
    s->giProbeShadows = s->giProbeShadows == 1 ? 0 : 1;
    s->giProbeOverlap = 2.5f;
    s->giProbeSnapDeviation = 0.3f;
    s->giProbeSnapSidesMin = 1.5f;
    s->giProbeSnapSidesMax = 6.5f;
    s->giCascadeInstanceCap = 999;
    s->giCardBudgetTexels = 4096;
    s->giDragMoverChannel = 1 - s->giDragMoverChannel;
    s->giCascadeSet = {iris::Vec3(8.0f, 64.0f, 1.0f), iris::Vec3(16.0f, 64.0f, 2.0f)};
    s->setActiveCamera(fx.camera->getGUID());
    s->setPlayMode(iris::ScenePlayMode::Camera);
    // ---- the World as authored: a tier, Photon at another, the untiered rows moved, a W pin off the table, a P pin
    const iris::ScenePtr &fresh = ctor;
    worldmodes::setMode(s, Mode::Low);
    worldmodes::setPhoton(s, true, PhotonTier::Medium);
    for (const Row &r : worldmodes::rows()) {
        if (r.tierSpace != TierSpace::None || !r.set) continue;
        r.set(s, otherThan(r, worldmodes::resolved(s, r), worldmodes::resolved(fresh, r)));
    }
    worldmodes::row("shadowResolution")->set(s, 3000);
    worldmodes::pinRowValue(s, "shadowResolution", 3000);
    {
        const Row &q = *worldmodes::row("giQuality");
        const int v = otherThan(q, worldmodes::resolved(s, q), worldmodes::resolved(fresh, q));
        q.set(s, v);
        worldmodes::pinRowValue(s, "giQuality", v);
    }
    return fx;
}

/// The keys every document shares by its shape (the header, the tree's structure, a node's type, a material's class)
/// and the World node's transform (the identity the graph is expressed in: never read back, scenereader.cpp:711-719).
static bool structural(const std::string &path)
{
    static const char *const keys[] = {".format", ".formatVersion", ".parent", ".type", ".materialType", ".material"};
    for (const char *k : keys) {
        const std::string key(k);
        if (path.size() >= key.size() && path.compare(path.size() - key.size(), key.size(), key) == 0) return true;
    }
    return path.rfind(".scene.tree.nodes[0].pos", 0) == 0 || path.rfind(".scene.tree.nodes[0].rot", 0) == 0 ||
           path.rfind(".scene.tree.nodes[0].scale", 0) == 0;
}

static iris::Value encodeOf(const iris::ScenePtr &s)
{
    iris::format::EncodeReport r;
    return iris::format::encodeScene(s, nullptr, r);
}

static iris::Value trip(const iris::Value &member, std::string &why)
{
    iris::format::DecodeReport dr;
    const iris::ScenePtr back = iris::format::decodeScene(member, dr, why);
    return back ? encodeOf(back) : iris::Value();
}

/// Every object member's path under `v` (containers included), and a copy of `v` with the member at `path` removed.
static void memberPaths(const iris::Value &v, const std::string &path, std::vector<std::string> &out)
{
    if (v.kind() == iris::Kind::Object)
        for (const auto &m : v.asObject()) { out.push_back(path + "." + m.first); memberPaths(m.second, path + "." + m.first, out); }
    else if (v.kind() == iris::Kind::Array)
        for (std::size_t i = 0; i < v.asArray().size(); ++i) memberPaths(v.asArray()[i], path + "[" + std::to_string(i) + "]", out);
}

static bool removeAt(iris::Value &v, const std::string &path)
{
    // path: ".a.b[2].c" - walk to the parent object of the last member
    std::size_t at = 0;
    iris::Value *cur = &v;
    while (at < path.size()) {
        if (path[at] == '.') {
            const std::size_t end = path.find_first_of(".[", at + 1);
            const std::string name = path.substr(at + 1, end == std::string::npos ? std::string::npos : end - at - 1);
            if (end == std::string::npos) return cur->erase(name);
            iris::Value *next = nullptr;
            for (auto &m : cur->asObject()) if (m.first == name) next = &m.second;
            if (!next) return false;
            cur = next;
            at = end;
        } else {   // '['
            const std::size_t end = path.find(']', at);
            cur = &cur->asArray()[std::stoul(path.substr(at + 1, end - at - 1))];
            at = end + 1;
        }
    }
    return false;
}

static int caseSceneRoundtrip()
{
    const Fixture d = buildDocument(true);
    const Fixture d0 = buildDocument(false);
    const iris::Value encD = encodeOf(d.scene), encD0 = encodeOf(d0.scene);

    // COVERAGE (the control): every leaf of encode(D) differs from the same leaf of encode(D0)
    std::map<std::string, std::string> leafD, leafD0;
    leaves(encD, "", leafD);
    leaves(encD0, "", leafD0);
    int compared = 0, same = 0;
    for (const auto &l : leafD) {
        if (structural(l.first)) continue;
        ++compared;
        const auto it = leafD0.find(l.first);
        if (it != leafD0.end() && it->second == l.second) {
            ++same;
            CHECK(false, "COVERAGE: %s is %s in D and in D0 - the fixture does not set it", l.first.c_str(),
                  l.second.c_str());
        }
    }
    SAY(compared > 300 && same == 0, "COVERAGE: %d leaves of encode(D) compared, %d equal to D0's", compared, same);

    // FIXED POINT: text(encode(decode(encode(D)))) == text(encode(D))
    std::string why;
    const iris::Value back = trip(encD, why);
    CHECK(why.empty(), "D decodes (%s)", why.c_str());
    std::map<std::string, std::string> leafBack;
    leaves(back, "", leafBack);
    int moved = 0;
    for (const auto &l : leafD) {
        const auto it = leafBack.find(l.first);
        if (structural(l.first) && l.first.find(".parent") == std::string::npos) continue;
        if (it == leafBack.end() || it->second != l.second) {
            if (++moved <= 12)
                CHECK(false, "FIXED POINT: %s was %s, after the trip %s", l.first.c_str(), l.second.c_str(),
                      it == leafBack.end() ? "ABSENT" : it->second.c_str());
        }
    }
    SAY(pretty(back) == pretty(encD) && moved == 0, "FIXED POINT: the text of encode(decode(encode(D))) equals "
        "encode(D)'s (%zu bytes, %d leaves moved)", pretty(encD).size(), moved);

    // ABSENT = CONSTRUCTOR: each member of encode(D0) removed, the trip gives encode(D0)
    std::vector<std::string> paths;
    memberPaths(encD0, "", paths);
    const std::string want = pretty(encD0);
    int tried = 0, failedAbsent = 0;
    for (const std::string &p : paths) {
        // the header and the tree's structure are refused, never defaulted; a guid absent is MINTED (a node's, and the
        // sky's: the Scene constructor mints its skyGuid); a sky block crosses as the Value it is (walk 6): its members
        // are not keys the codec reads; a colour is ONE value (valueshapes.h: a channel absent reads 0, `a` 1)
        const auto ends = [&p](const char *tail) {
            const std::string t(tail);
            return p.size() >= t.size() && p.compare(p.size() - t.size(), t.size(), t) == 0;
        };
        // a node's name is minted per construction too ("SceneNode<n>"); a component's block IS the component (absent:
        // the node has none - its members are each tested)
        const bool channel = (ends(".r") || ends(".g") || ends(".b") || ends(".a")) && p.find(".colourKeys") == std::string::npos;
        const bool minted = p.rfind(".scene.tree.nodes[", 0) == 0 && ends(".name") && std::count(p.begin(), p.end(), '.') == 4;
        const bool component = ends(".avatar") || ends(".physics") || ends(".locomotion");
        if (structural(p) || ends(".guid") || ends(".skyGuid") || channel || minted || component || p == ".scene" || p == ".scene.tree" ||
            p == ".scene.tree.nodes" || p == ".scene.tree.materials" || p.rfind(".scene.skyData.", 0) == 0)
            continue;
        iris::Value cut = encD0;
        if (!removeAt(cut, p)) continue;
        ++tried;
        std::string w;
        const iris::Value t = trip(cut, w);
        if (pretty(t) != want && ++failedAbsent <= 12) {
            std::map<std::string, std::string> lt, lw;
            leaves(t, "", lt);
            leaves(encD0, "", lw);
            std::string first = "?";
            for (const auto &l : lw)
                if (!lt.count(l.first) || lt[l.first] != l.second) { first = l.first + " " + l.second + " -> " + (lt.count(l.first) ? lt[l.first] : "ABSENT"); break; }
            CHECK(false, "ABSENT = CONSTRUCTOR: without %s the trip moved %s (%s)", p.c_str(), first.c_str(), w.c_str());
        }
    }
    SAY(tried > 100 && failedAbsent == 0, "ABSENT = CONSTRUCTOR: %d keys removed one at a time, %d moved the "
        "document", tried, failedAbsent);

    // THE INVALID COLOUR and THE NAMES, after the trip
    iris::format::DecodeReport dr;
    const iris::ScenePtr s = iris::format::decodeScene(encD, dr, why);
    std::map<std::string, std::string> leafPaths;
    leaves(encD, "", leafPaths);
    const std::string fade = ".scene.tree.nodes[" + std::to_string(5) + "].colourFade1";
    SAY(leafPaths.count(fade) && leafPaths[fade] == "null", "THE INVALID COLOUR: the emitter's fade is null in the "
        "text (%s)", leafPaths.count(fade) ? leafPaths[fade].c_str() : "ABSENT");
    bool invalidBack = false, names = false;
    if (s) {
        std::vector<std::string> got;
        std::function<void(iris::SceneNode &)> walk = [&](iris::SceneNode &n) {
            got.push_back(n.getName());
            if (n.sceneNodeType == iris::SceneNodeType::ParticleSystem)
                invalidBack = !static_cast<iris::ParticleSystemNode &>(n).colourFade1.isValid();
            for (int i = 0; i < n.childCount(); ++i) walk(*n.childAt(i));
        };
        walk(*s->getRootNode());
        names = std::find(got.begin(), got.end(), "Café") != got.end() &&
                std::find(got.begin(), got.end(), "漢字") != got.end() &&
                std::find(got.begin(), got.end(), "🎨") != got.end();
    }
    SAY(invalidBack, "THE INVALID COLOUR: the fade reads invalid after the decode");
    SAY(names, "NAMES: \"Café\", \"漢字\" and \"🎨\" equal after the trip");
    return failures;
}

/// A member of an object, to change it (the fixture's own document: the member exists).
static iris::Value &member(iris::Value &v, const char *name)
{
    for (auto &m : v.asObject())
        if (m.first == name) return m.second;
    static iris::Value none;
    return none;
}

static iris::Value &nodesOf(iris::Value &enc) { return member(member(member(enc, "scene"), "tree"), "nodes"); }

/// `n` mesh nodes whose materials hold `d` distinct values, in rows of 100 under empty parents.
static iris::ScenePtr meshDocument(int n, int d)
{
    const iris::ScenePtr s = iris::Scene::create();
    iris::SceneNodePtr parent;
    for (int i = 0; i < n; ++i) {
        if (i % 100 == 0) {
            parent = iris::SceneNode::create();
            s->getRootNode()->addChild(parent, false);
        }
        const iris::MeshNodePtr m = iris::MeshNode::create();
        m->meshPath = ":cube";
        m->setLocalPos(iris::Vec3(float(i % 100), float(i / 100), 0.5f));
        const iris::PbrMaterialPtr mat = iris::PbrMaterial::create();
        if (i % d) mat->setValue("metallic", iris::Value(0.5 + double(i % d) / double(4 * d)));
        m->setMaterial(mat);
        parent->addChild(m, false);
    }
    return s;
}

static int caseSceneTree()
{
    // THE DEPTH LAW: a chain 200 deep (nested `children` could not be written: iris::json refuses past 64 levels)
    const iris::ScenePtr chain = iris::Scene::create();
    iris::SceneNodePtr at = chain->getRootNode();
    for (int i = 0; i < 200; ++i) {
        const iris::SceneNodePtr n = iris::SceneNode::create();
        n->setName("depth " + std::to_string(i));
        at->addChild(n, false);
        at = n;
    }
    std::string text, why;
    const bool wrote = iris::json::write(encodeOf(chain), text, why);
    iris::Value parsed;
    const bool read = wrote && iris::json::parse(text, parsed, why);
    iris::format::DecodeReport dr;
    const iris::ScenePtr back = read ? iris::format::decodeScene(parsed, dr, why) : iris::ScenePtr();
    int depth = 0;
    bool ordered = true;
    for (iris::SceneNode *n = back ? back->getRootNode().get() : nullptr; n && n->childCount() == 1; ++depth) {
        n = n->childAt(0);
        ordered = ordered && n->getName() == "depth " + std::to_string(depth);
    }
    SAY(wrote && read && depth == 200 && ordered, "DEPTH: a chain 200 deep writes, reads and decodes 200 deep in order "
        "(%d, %s)", depth, why.c_str());

    // THE TABLE: N nodes over D distinct materials store exactly D; the bytes grow linearly in N
    const int N = 60, D = 6;
    iris::format::EncodeReport r1, r2;
    const iris::Value e1 = iris::format::encodeScene(meshDocument(N, D), nullptr, r1);
    const iris::Value e2 = iris::format::encodeScene(meshDocument(2 * N, D), nullptr, r2);
    SAY(N > D && D > 0 && r1.materials == D && r2.materials == D, "THE TABLE: %d nodes over %d distinct materials "
        "store %d; %d nodes store %d", N, D, r1.materials, 2 * N, r2.materials);
    std::string t1, t2;
    iris::json::write(e1, t1, why);
    iris::json::write(e2, t2, why);
    std::size_t largest = 0;
    iris::Value e2copy = e2;
    for (const iris::Value &n : nodesOf(e2copy).asArray()) {
        std::string nt;
        iris::json::write(n, nt, why);
        largest = std::max(largest, nt.size());
    }
    SAY(t2.size() - t1.size() <= std::size_t(N) * (largest + 16), "LINEARITY: bytes(2N) - bytes(N) = %zu <= N x "
        "(the largest node %zu + 16) = %zu", t2.size() - t1.size(), largest, std::size_t(N) * (largest + 16));

    // STRUCTURE IS REFUSED BY NAME, with a null result
    const auto refused = [&](iris::Value m, const char *what, const char *words) {
        std::string w;
        iris::format::DecodeReport rr;
        const iris::ScenePtr s = iris::format::decodeScene(m, rr, w);
        SAY(!s && w.find(words) != std::string::npos, "REFUSED: %s - \"%s\"", what, w.c_str());
    };
    {
        iris::Value m = e1;
        (void)nodesOf(m).asArray()[3].set("parent", iris::Value(3));
        refused(m, "a parent that is not an earlier node", "parent");
    }
    {
        iris::Value m = e1;
        (void)nodesOf(m).asArray()[3].set("material", iris::Value(D));
        refused(m, "a material outside the table", "material");
    }
    {
        iris::Value m = e1;
        (void)m.set("format", iris::Value("jahshaka.object"));
        refused(m, "a member of another format", "not a scene");
    }
    {
        iris::Value m = e1;
        (void)m.set("formatVersion", iris::Value(2));
        refused(m, "a member of another version", "format version 2, made by an older Jahshaka");
    }
    {
        iris::Value m = e1;
        (void)member(m, "scene").erase("tree");
        refused(m, "a scene with no tree", "no tree");
    }
    {   // the CONTROL: the same document with its tree decodes, its nodes there
        std::string w;
        iris::format::DecodeReport rr;
        const iris::ScenePtr s = iris::format::decodeScene(e1, rr, w);
        SAY(s && s->getRootNode()->childCount() > 0, "CONTROL: the same scene with its tree decodes with %d top-level "
            "nodes (%s)", s ? s->getRootNode()->childCount() : -1, w.c_str());
    }
    return failures;
}

static int caseSceneNonfinite()
{
    const iris::ScenePtr s = iris::Scene::create();
    const iris::ParticleSystemNodePtr emitter = iris::ParticleSystemNode::create();
    s->getRootNode()->addChild(emitter, false);
    emitter->speed = std::numeric_limits<float>::quiet_NaN();
    s->fogDensity = std::numeric_limits<float>::infinity();
    iris::format::EncodeReport r;
    const iris::Value enc = iris::format::encodeScene(s, nullptr, r);
    std::string text, why;
    const bool wrote = iris::json::write(enc, text, why);
    SAY(wrote, "a NaN and an infinity encode and write (%s)", why.c_str());
    SAY(r.nonFinite == 2 && !r.firstNonFinite.empty(), "the report counts %d non-finite numbers, the first at %s",
        r.nonFinite, r.firstNonFinite.c_str());
    iris::Value copy = enc;
    SAY(member(member(copy, "scene"), "fogDensity").isNull() &&
        member(nodesOf(copy).asArray()[1], "speed").isNull(), "both are null in the member");
    iris::format::DecodeReport dr;
    const iris::ScenePtr back = iris::format::decodeScene(enc, dr, why);
    const auto *e = back && back->getRootNode()->childCount() == 1
                        ? static_cast<iris::ParticleSystemNode *>(back->getRootNode()->childAt(0)) : nullptr;
    SAY(e && e->speed == iris::ParticleSystemNode::create()->speed && back->fogDensity == iris::Scene::create()->fogDensity,
        "the decode reads the constructor's values there");
    iris::format::EncodeReport clean;
    iris::format::encodeScene(iris::Scene::create(), nullptr, clean);
    SAY(clean.nonFinite == 0 && r.nonFinite > 0, "CONTROL: a finite document reports %d, the NaN document %d",
        clean.nonFinite, r.nonFinite);
    return failures;
}

/// THE CODEC's COST (a report; label `measure`): stage 1's harness shape built in C++ - 2,000 mesh nodes, 200 of their
/// materials set apart (201 distinct). Prints the walk, the intern's share, the text, the bytes; asserts the bytes and
/// the premise's gain of the material table (inline bytes / stored bytes >= 2: under it the spec says STOP).
static int caseSceneCodecCost()
{
    const iris::ScenePtr s = meshDocument(2000, 201);
    const auto t0 = std::chrono::steady_clock::now();
    iris::format::EncodeReport r;
    const iris::Value enc = iris::format::encodeScene(s, nullptr, r);
    const auto t1 = std::chrono::steady_clock::now();
    std::string text, why;
    iris::json::write(enc, text, why);
    const auto t2 = std::chrono::steady_clock::now();
    // the same nodes with each material written inline, as the old format did
    iris::Value copy = enc;
    std::vector<std::size_t> matBytes;
    std::size_t table = 0;
    for (const iris::Value &m : member(member(member(copy, "scene"), "tree"), "materials").asArray()) {
        std::string mt;
        iris::json::write(m, mt, why);
        matBytes.push_back(mt.size());
        table += mt.size();
    }
    std::size_t inlined = text.size() - table;
    for (const iris::Value &n : nodesOf(copy).asArray()) {
        const iris::Value *m = n.find("material");
        if (m && m->kind() == iris::Kind::Int && m->asInt() >= 0) inlined += matBytes[std::size_t(m->asInt())];
    }
    const double gain = text.empty() ? 0.0 : double(inlined) / double(text.size());
    const double ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
    std::printf("SCENECODECCOST walk_ms %.1f intern_ms %.1f text_ms %.1f bytes %zu bytes_per_node %.1f nodes %d "
                "materials %d inline_bytes %zu gain %.2f (WALL; Debug)\n", ms, r.internMs,
                std::chrono::duration<double, std::milli>(t2 - t1).count(), text.size(),
                double(text.size()) / double(std::max(1, r.nodes)), r.nodes, r.materials, inlined, gain);
    SAY(text.size() > 0 && r.nodes > 2000, "bytes > 0 (%zu) over %d nodes", text.size(), r.nodes);
    SAY(gain >= 2.0, "THE PREMISE: the material table at least halves the bytes (gain %.2f)", gain);
    if (r.internMs > ms / 4) std::printf("REPORT: the intern is over a quarter of the walk (%.1f of %.1f ms)\n", r.internMs, ms);
    return failures;
}

/// D with EVERY asset slot holding a fresh guid of its own; `set` gets each one.
static Fixture assetDocument(std::vector<std::string> &set)
{
    Fixture fx = buildDocument(true);
    const auto fresh = [&set]() { set.push_back(iris::newGuid()); return set.back(); };
    const iris::ScenePtr &s = fx.scene;
    s->skyGuid = fresh();
    s->ambientMusicGuid = fresh();
    s->skyData.insert_or_assign("Equirectangular", iris::Value(iris::Value::Object{{"equiSkyGuid", iris::Value(fresh())}}));
    {
        iris::Value::Object cube;
        for (const char *face : {"front", "back", "left", "right", "top", "bottom"}) cube.emplace_back(face, iris::Value(fresh()));
        s->skyData.insert_or_assign("Cubemap", iris::Value(std::move(cube)));
    }
    s->clouds.weatherMapGuid = fresh();
    static_cast<iris::MeshNode &>(*fx.mesh).meshPath = fresh();
    auto &p = static_cast<iris::ParticleSystemNode &>(*fx.emitter);
    p.textureGuid = fresh();
    p.colourRampGuid = fresh();
    auto &l = static_cast<iris::LightNode &>(*fx.light);
    l.iesProfileGuid = fresh();
    {
        iris::Value::Object faces;
        for (const char *face : {"front", "back", "left", "right", "top", "bottom"}) faces.emplace_back(face, iris::Value(fresh()));
        l.skyCubeFaces = iris::Value(std::move(faces));
    }
    auto &d = static_cast<iris::DecalNode &>(*fx.decal);
    d.textureGuid = fresh();
    d.normalGuid = fresh();
    d.emissiveGuid = fresh();
    fx.empty->avatarLink.asset = fresh();
    const iris::SceneNodePtr all[] = {s->getRootNode(), fx.empty, fx.mesh, fx.light, fx.camera, fx.emitter, fx.decal};
    for (const iris::SceneNodePtr &n : all)
        for (const iris::AnimationPtr &a : n->getAnimations()) a->getSkeletalAnimation()->assetGuid = fresh();
    const iris::MaterialPtr mat = static_cast<iris::MeshNode &>(*fx.mesh).getMaterial();
    for (const iris::Property *row : mat->properties())
        if (row->type == iris::PropertyType::Texture) mat->setValue(row->name, iris::Material::textureRef(std::string(), fresh()));
    mat->setGuid(fresh());
    return fx;
}

static int caseAssetKeys()
{
    std::vector<std::string> set;
    const Fixture fx = assetDocument(set);
    iris::Value enc = encodeOf(fx.scene);
    const std::vector<iris::format::Ref> refs = iris::format::collectAssetRefs(enc);
    std::set<std::string> found;
    for (const iris::format::Ref &r : refs) found.insert(r.guid);
    int missed = 0;
    for (const std::string &g : set)
        if (!found.count(g) && ++missed <= 8) CHECK(false, "collectAssetRefs misses the slot holding %s", g.c_str());
    SAY(missed == 0 && !set.empty() && refs.size() == set.size(), "CONTROL: collectAssetRefs returns %zu references "
        "for the %zu slots set (missed %d)", refs.size(), set.size(), missed);

    // remap every one: no old guid left in the text, no node guid moved
    std::map<std::string, std::string> map;
    for (const std::string &g : set) map[g] = iris::newGuid();
    std::vector<std::string> nodeGuids;
    for (const iris::Value &n : nodesOf(enc).asArray()) nodeGuids.push_back(iris::stringOr(n, "guid"));
    const int rewritten = iris::format::remapAssetGuids(enc, map);
    std::string text, why;
    iris::json::write(enc, text, why);
    int left = 0;
    for (const std::string &g : set) left += text.find(g) != std::string::npos;
    std::vector<std::string> after;
    for (const iris::Value &n : nodesOf(enc).asArray()) after.push_back(iris::stringOr(n, "guid"));
    SAY(rewritten >= int(set.size()) && left == 0 && after == nodeGuids, "remapAssetGuids rewrote %d values: %d old "
        "guids left in the text, the %zu node guids %s", rewritten, left, nodeGuids.size(),
        after == nodeGuids ? "unchanged" : "MOVED");
    return failures;
}

// ---- material_list_order ----
// THE FROZEN VOCABULARY OF EVERY PbrMaterial List row (CALL 6): the file stores a List row's INDEX, so a label's
// position is part of the format. A reorder or an insertion in the middle re-points every stored material.
static int caseMaterialListOrder()
{
    using Labels = std::vector<std::string>;
    const Labels address = {"Wrap", "Clamp", "Mirror", "Border"};
    const Labels blend = {"NormalNonPremul", "NormalPremul", "Add", "Subtract", "Multiply", "Multiply2x", "Screen",
                          "Overlay", "Lighten", "Darken", "GrainExtract", "GrainMerge", "Difference"};
    const std::map<std::string, Labels> frozen = {
        {"alphaMode", {"Opaque", "Masked", "Translucent", "Glass", "Additive", "Modulate", "Refractive"}},
        {"workflow", {"Metallic", "Specular", "Specular (Fresnel)"}},
        {"shadingModel", {"Lit", "Unlit", "Distortion"}},
        {"anisotropy", {"Off", "2x", "4x", "8x", "16x"}},
    };
    const auto ends = [](const std::string &s, const std::string &tail) {
        return s.size() >= tail.size() && s.compare(s.size() - tail.size(), tail.size(), tail) == 0;
    };
    int compared = 0;
    const iris::PbrMaterialPtr mat = iris::PbrMaterial::create();
    for (const iris::Property *p : mat->properties()) {
        if (p->type != iris::PropertyType::List) continue;
        const auto *list = static_cast<const iris::ListProperty *>(p);
        const auto it = frozen.find(p->name);
        const Labels *want = it != frozen.end() ? &it->second
                           : ends(p->name, "Address") ? &address : ends(p->name, "Blend") ? &blend : nullptr;
        ++compared;
        CHECK(want, "List row %s has no frozen vocabulary: add it to this test (CALL 6: its index is stored)",
              p->name.c_str());
        if (!want) continue;
        CHECK(list->labels == *want, "List row %s: its labels moved from the frozen list - a stored index now names "
              "another choice (CALL 6: append only, or bump the format version)", p->name.c_str());
    }
    SAY(compared > 4, "CONTROL: %d List rows compared against their frozen vocabulary", compared);
    return failures;
}

int main(int argc, char **argv)
{
    std::setvbuf(stdout, nullptr, _IOLBF, 0);   // a killed row keeps every line it printed (CODING_RULES § 5)
    const std::map<std::string, std::pair<const char *, std::function<int()>>> cases = {
        {"world_stored", {"document.world_stored", caseWorldStored}},
        {"material_list_order", {"document.material_list_order", caseMaterialListOrder}},
        {"scene_roundtrip", {"document.scene_roundtrip", caseSceneRoundtrip}},
        {"scene_tree", {"document.scene_tree", caseSceneTree}},
        {"scene_nonfinite", {"document.scene_nonfinite", caseSceneNonfinite}},
        {"scene_codec_cost", {"document.scene_codec_cost", caseSceneCodecCost}},
        {"asset_keys", {"document.asset_keys", caseAssetKeys}},
    };
    const auto it = argc == 3 && std::strcmp(argv[1], "--case") == 0 ? cases.find(argv[2]) : cases.end();
    if (it == cases.end()) {
        std::printf("usage: test_scene_format --case <name>; the cases:");
        for (const auto &c : cases) std::printf(" %s", c.first.c_str());
        std::printf("\n");
        return 64;
    }
    linksDocumentAlone();
    it->second.second();
    std::printf("== %d checks ==\n", checks);
    if (failures) std::printf("%s: FAILED (%d)\n", it->second.first, failures);
    else std::printf("%s: PASSED\n", it->second.first);
    return failures ? 1 : 0;
}
