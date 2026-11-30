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
//                same tier stores ZERO World-tiered values and exactly the 4 untiered rows (the derivation is real).
#include "irisgl/core/value.h"
#include "irisgl/document/animation/animation.h"
#include "irisgl/document/format/format.h"
#include "irisgl/document/format/worldstored.h"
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

#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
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
        SAY(tiered == 0 && int(st.values.size()) == untiered && untiered == 4 && st.pinned.empty(),
            "CONTROL: %s stores %d tiered value(s), %zu value(s) in all (the %d untiered rows), %zu pin(s)",
            worldmodes::modeName(m).c_str(), tiered, st.values.size(), untiered, st.pinned.size());
    }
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
