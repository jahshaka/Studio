// photon.tiers — THE SETTINGS TRUTH FOR PHOTON (D4-PHOTON-TIERS §2.1).
//
// ONE tier table: the engine's `giQualityFacts` (what each quality row physically
// is) and worldmodes' row table (which row each tier writes), where every
// Photon-facing number is READ from the engine's table rather than copied. This
// suite holds the claims that make that true:
//
//   1. EVERY ROW x EVERY TIER HAS A VALUE, and it is one the row can hold (an
//      Enum row's option, an Int row's range) — no cell is left to a default.
//   2. THE SENTENCE IS GENERATED FROM THE TABLE: each tier's description names its
//      own chain (count, innermost resolution) and its own gather row.
//   3. THE SSR ROW'S MEANING AT A RAY TIER: where the rays are the reflection the
//      row reads "Traced", and the trace resolution the renderer uses there is the
//      engine's (reflectTrace), which is the row's own High/Epic column — so the
//      shipped pictures do not move.
//   4. THE GATHER HAS NO ROW (PHOTON-7 7-5: never turn a core stage off), every
//      tier's sentence names its gather from the engine's table, Low at twice
//      Medium's stride, and the VR column is the desktop's.
//   5. THE TRI-STATE, RESOLVED ONE WAY: the field's column is a projection of the
//      engine's `fieldDefault` (the answer GiParams::ddgi's Auto resolves to), every
//      tier application writes a concrete 0/1 through, and a document's untouched
//      -1 reads as the tier's answer — never as "off".
//   6. EPIC IS A QUALITY ROW OF ITS OWN (GiQuality::Epic): High's chain, four times
//      the gather's probes, its own bounce column.
//   7. THE OFFSCREEN PICTURE CONTRACT IS DECLARED: every capture kind names the
//      picture it renders, and only a declared kind renders a lower one.
//   8. THE RENDER SCALE's COLUMNS (UPSCALER-U1 f): the desktop native at every tier, every VR cell a scale the engine
//      draws as written (0.5-1 a side, finite).
//
// No display: the tables are pure functions (the engine's is header-only).
#include <QGuiApplication>
#include <cmath>
#include <cstdio>

#include "irisgl/irisglfwd.h"
#include "irisgl/document/scenegraph/scene.h"

#include "irisgl/document/scenegraph/worldmodes.h"
#include "jahshaka/engine/GiModes.h"
#include "jahshaka/engine/GiParams.h"

#include "../../irisgl/tests/support/documentgraph.h"
#include "app/qtstd.h"

static int failures = 0;
#define CHECK(cond, msg) do { if (cond) std::printf("ok:   %s\n", msg); \
    else { std::printf("FAIL: %s\n", msg); ++failures; } } while (0)

using worldmodes::PhotonTier;
using jahshaka::engine::GiQuality;
using jahshaka::engine::giQualityFacts;

static const PhotonTier kTiers[4] = { PhotonTier::Low, PhotonTier::Medium, PhotonTier::High,
                                      PhotonTier::Epic };

static bool validCell(const worldmodes::Row &r, int v)
{
    if (r.type == worldmodes::RowType::Bool) return v == 0 || v == 1;
    if (r.type == worldmodes::RowType::Enum) {
        for (const worldmodes::EnumOption &o : r.options)
            if (o.value == v) return true;
        return false;
    }
    return v >= r.minValue && v <= r.maxValue;
}

static void testEveryCell()
{
    std::printf("\n-- 1. every row x every tier has a value it can hold --\n");
    int rows = 0, cells = 0, bad = 0;
    for (const worldmodes::Row &r : worldmodes::rows()) {
        if (!r.available) continue;
        ++rows;
        for (int t = 0; t < 4; ++t) {
            ++cells;
            if (!validCell(r, r.tier[t])) {
                ++bad;
                std::printf("   row %s tier %d holds %d, not one of its values\n",
                            r.id.c_str(), t, r.tier[t]);
            }
        }
    }
    std::printf("   %d rows, %d cells\n", rows, cells);
    CHECK(bad == 0, "every cell of every row is a value the row can hold");
    // The Photon rows are the table's own columns, cell by cell.
    const QStringList ids = qtstd::toQStringList(worldmodes::photonRowIds());
    CHECK(ids.size() == 4, "four Photon-tiered rows (technique, quality, field, bounces)");
    for (const QString &id : ids) {
        const worldmodes::Row *r = worldmodes::row(id.toStdString());
        CHECK(r && r->tierSpace == worldmodes::TierSpace::Photon,
              qPrintable(QStringLiteral("%1 is a Photon row").arg(id)));
    }
    CHECK(worldmodes::row((QStringLiteral("giCascades")).toStdString()) == nullptr,
          "no cascade row: the chain always runs (the single volume is deleted)");
}

static void testSentences()
{
    std::printf("\n-- 2. the sentence is the table --\n");
    for (PhotonTier t : kTiers) {
        const auto facts = giQualityFacts(GiQuality(worldmodes::photonQuality(t)));
        const QString text = QString::fromStdString(worldmodes::photonTierSentence(t));
        std::printf("   %s\n", qPrintable(text));
        CHECK(text.contains(QString::number(facts.cascadeCount)) &&
                  text.contains(QString::number(facts.cascades[0].resolution)),
              qPrintable(QStringLiteral("%1 names its own chain").arg(worldmodes::photonTierName(t))));
        CHECK(!text.contains(QStringLiteral("scene-fitted")),
              qPrintable(QStringLiteral("%1 describes no fixed volume").arg(worldmodes::photonTierName(t))));
    }
}

static void testSsrRow()
{
    std::printf("\n-- 3. the SSR row at a ray tier --\n");
    const worldmodes::Row *ssr = worldmodes::row((QStringLiteral("ssr")).toStdString());
    CHECK(ssr != nullptr, "the SSR row exists");
    if (!ssr) return;
    for (PhotonTier t : kTiers) {
        const auto facts = giQualityFacts(GiQuality(worldmodes::photonQuality(t)));
        // THE RAYS ARE THE REFLECTION AT EVERY TIER (OLDWAYS-O4, the owner's Q1): every tier traces at its own
        // resolution - Epic every pixel (the SSR row's Epic column), Low, Medium and High one ray per 2x2 block.
        const int want = t == PhotonTier::Epic ? 2 : 1;
        CHECK(facts.reflectTrace == want,
              qPrintable(QStringLiteral("%1 traces its reflections at %2 (reads %3)")
                             .arg(worldmodes::photonTierName(t)).arg(want).arg(facts.reflectTrace)));
    }
    for (PhotonTier t : kTiers) {
        auto s = iris::Scene::create();
        worldmodes::setPhoton(s, true, t);
        // THE ENTRIES OFFERED (worldmodes::comboItems, what every panel and
        // world.modeTable list): with Photon on - every tier traces - exactly "Off" (choosable)
        // and ONE disabled "Traced" standing for every non-zero value.
        const auto traced = worldmodes::comboItems(*ssr, s);
        {
            CHECK(traced.size() == 2 && traced[0].value == 0 && traced[0].label == QStringLiteral("Off") &&
                      !traced[0].followsTier && traced[1].label == QStringLiteral("Traced") &&
                      traced[1].followsTier,
                  qPrintable(QStringLiteral("%1: where the scene traces the SSR row offers 'Off' and 'Traced' "
                                            "(Traced follows the tier)").arg(worldmodes::photonTierName(t))));
            CHECK(worldmodes::comboIndexOf(traced, 0) == 0 && worldmodes::comboIndexOf(traced, 1) == 1 &&
                      worldmodes::comboIndexOf(traced, 2) == 1,
                  qPrintable(QStringLiteral("%1: off shows 'Off', either march quality shows 'Traced'")
                                 .arg(worldmodes::photonTierName(t))));
            // THE ROUND TRIP (the Fable read's D1): Off pinned -> Traced chosen ->
            // the pin dropped -> the row reads its tier's value again, non-zero.
            const worldmodes::ComboItem offItem = traced[0], tracedItem = traced[1];
            CHECK(worldmodes::applyComboItem(s, *ssr, offItem) && s->worldOverrides.find("ssr") &&
                      worldmodes::resolved(s, *ssr) == 0,
                  qPrintable(QStringLiteral("%1: choosing Off pins the SSR row at 0").arg(worldmodes::photonTierName(t))));
            const int tierCol = worldmodes::tierValue(*ssr, worldmodes::pickedMode(s), s);
            CHECK(worldmodes::applyComboItem(s, *ssr, tracedItem),
                  qPrintable(QStringLiteral("%1: Traced can be chosen").arg(worldmodes::photonTierName(t))));
            const int after = worldmodes::resolved(s, *ssr);
            CHECK(after > 0 && worldmodes::comboIndexOf(worldmodes::comboItems(*ssr, s), after) == 1 &&
                      (tierCol > 0 ? !s->worldOverrides.find("ssr") && after == tierCol
                                   : after == tracedItem.value),
                  qPrintable(QStringLiteral("%1: choosing Traced drops the pin and the row reads the tier's value "
                                            "(%2; the World column %3), shown as Traced")
                                 .arg(worldmodes::photonTierName(t)).arg(after).arg(tierCol)));
            // ...and where the World mode's own SSR column is OFF, Traced pins its
            // value, so the entry chosen is the state the scene is in.
            worldmodes::setMode(s, worldmodes::Mode(0));
            worldmodes::setPhoton(s, true, t);
            if (worldmodes::tierValue(*ssr, worldmodes::pickedMode(s), s) == 0) {
                CHECK(worldmodes::applyComboItem(s, *ssr, tracedItem) && worldmodes::resolved(s, *ssr) == tracedItem.value &&
                          s->worldOverrides.find("ssr"),
                      qPrintable(QStringLiteral("%1: under a World mode whose SSR column is off, Traced pins %2")
                                     .arg(worldmodes::photonTierName(t)).arg(tracedItem.value)));
            }
        }
        CHECK(worldmodes::reflectionsTraced(s),
              qPrintable(QStringLiteral("%1: reflectionsTraced at every tier (OLDWAYS-O4)")
                             .arg(worldmodes::photonTierName(t))));
        worldmodes::setPhoton(s, false, t);
        CHECK(!worldmodes::reflectionsTraced(s),
              "...and Photon OFF traces no reflections, whatever the quality");
        // WHERE NOTHING IS TRACED (a tier that traces no reflections; Photon off at any tier): the three march
        // entries under their own labels.
        const auto cannot = worldmodes::comboItems(*ssr, s);
        bool own = cannot.size() == ssr->options.size();
        for (int k = 0; own && k < cannot.size(); ++k)
            own = cannot[k].label == ssr->options[k].label && cannot[k].value == ssr->options[k].value &&
                  !cannot[k].followsTier;
        CHECK(own, qPrintable(QStringLiteral("%1: where nothing is traced, the three march entries under their own labels")
                                  .arg(worldmodes::photonTierName(t))));
    }
}

static void testGatherRow()
{
    std::printf("\n-- 4. the gather has no row --\n");
    CHECK(worldmodes::row((QStringLiteral("giGather")).toStdString()) == nullptr,
          "no row turns the screen-probe gather off (PHOTON-7 7-5)");
    for (PhotonTier t : kTiers) {
        const auto gf = worldmodes::photonGather(t);
        const QString text = QString::fromStdString(worldmodes::photonTierSentence(t));
        CHECK(text.contains(QStringLiteral("(%1 rays a probe, a probe per %2x%2 px)")
                                .arg(gf.octRes * gf.octRes).arg(gf.stride)),
              qPrintable(QStringLiteral("%1's sentence names its gather from the table")
                             .arg(worldmodes::photonTierName(t))));
    }
    CHECK(worldmodes::photonGather(PhotonTier::Low).stride == 2u * worldmodes::photonGather(PhotonTier::Medium).stride &&
              worldmodes::photonGather(PhotonTier::Low).octRes == 8u,
          "...Low at twice Medium's stride with the 8x8 map (0.063 rays a pixel: Lumen High's density)");
    CHECK(worldmodes::photonVrGather(PhotonTier::Epic).stride == worldmodes::photonGather(PhotonTier::Epic).stride &&
              worldmodes::photonVrGather(PhotonTier::Epic).octRes == worldmodes::photonGather(PhotonTier::Epic).octRes,
          "...and the VR column follows the desktop's (GA-VR)");
}

static void testTriState()
{
    std::printf("\n-- 5. the tri-state, one way --\n");
    for (int q = 0; q < 4; ++q)
        CHECK(giQualityFacts(GiQuality(q)).fieldDefault,
              qPrintable(QStringLiteral("quality %1: the field's Auto resolves ON").arg(q)));
    for (PhotonTier t : kTiers)
        CHECK(worldmodes::photonDdgi(t) ==
                  (giQualityFacts(GiQuality(worldmodes::photonQuality(t))).fieldDefault ? 1 : 0),
              qPrintable(QStringLiteral("%1's field column IS the engine's fieldDefault")
                             .arg(worldmodes::photonTierName(t))));
    for (PhotonTier t : kTiers) {
        auto s = iris::Scene::create();
        s->giMode = iris::GiMode::VCT;   // a voxel technique: the field has something to be fed by
        CHECK(s->giDdgi == -1, "a bare document holds -1 (the tier's)");
        const worldmodes::Row *r = worldmodes::row((QStringLiteral("giDdgi")).toStdString());
        CHECK(r && r->get(s) == 1, "...and the row resolves it to the tier's answer, ON, never OFF");
        worldmodes::setPhoton(s, true, t);
        CHECK(s->giDdgi == -1 && r &&
                  r->get(s) == (giQualityFacts(GiQuality(int(s->giQuality))).fieldDefault ? 1 : 0),
              qPrintable(QStringLiteral("applying %1 leaves the field AUTO (-1): the engine's fieldDefault "
                                        "is the one resolution, no concrete copy of the column is written")
                             .arg(worldmodes::photonTierName(t))));
    }
    // ONE RESOLUTION (DDGI-AUTO-1): the row's Auto is the engine's — the
    // fieldDefault of the quality the scene RUNS at, its giQuality pinned
    // against every tier — never the tier column's. The mirror hands the engine
    // -1 and OgreScene::ddgiWanted resolves it through giQualityFacts(quality);
    // the row reads the same fact through worldmodes::photonFieldAuto. (Equal
    // everywhere today — fieldDefault is ON at every quality — so this pins the
    // PATH: a per-quality default could not part the two.)
    {
        const worldmodes::Row *r = worldmodes::row((QStringLiteral("giDdgi")).toStdString());
        int checked = 0, agree = 0;
        for (PhotonTier t : kTiers)
            for (int q = 0; q < 4; ++q) {
                auto p = iris::Scene::create();
                p->giMode = iris::GiMode::VCT;
                p->giTier = int(t);
                p->giQuality = iris::GiQuality(q);
                p->giDdgi = -1;
                const int engine = giQualityFacts(GiQuality(q)).fieldDefault ? 1 : 0;
                ++checked;
                agree += (r && r->get(p) == engine && (worldmodes::photonFieldAuto(p) ? 1 : 0) == engine) ? 1 : 0;
            }
        auto off = iris::Scene::create();
        off->giMode = iris::GiMode::OFF;
        CHECK(r && r->get(off) == 0, "with Photon OFF the field's Auto reads OFF (the engine builds no field)");
        CHECK(r && agree == checked,
              qPrintable(QStringLiteral("a pinned giQuality against every tier: the field row's Auto IS the "
                                        "engine's fieldDefault of that quality (%1 of %2)").arg(agree).arg(checked)));
    }
}

static void testEpic()
{
    std::printf("\n-- 6. Epic is a quality row --\n");
    const auto hi = giQualityFacts(GiQuality::High), ep = giQualityFacts(GiQuality::Epic);
    CHECK(worldmodes::photonQuality(PhotonTier::Epic) == int(GiQuality::Epic),
          "the Epic tier writes GiQuality::Epic");
    bool sameChain = hi.cascadeCount == ep.cascadeCount;
    for (int i = 0; sameChain && i < hi.cascadeCount; ++i)
        sameChain = hi.cascades[i] == ep.cascades[i];
    CHECK(sameChain, "Epic has High's chain");
    CHECK(ep.gather.stride * 2u == hi.gather.stride, "...and four times the gather's probes");
    CHECK(worldmodes::photonBounces(PhotonTier::Epic) == 1 && worldmodes::photonBounces(PhotonTier::High) == 1 &&
              worldmodes::photonBounces(PhotonTier::Medium) == 1 && worldmodes::photonBounces(PhotonTier::Low) == 1,
          "...and the bounces ON at every tier (PHOTON-7 stage 4: converged by feedback - no count of passes exists)");
}

static void testOffscreenContract()
{
    std::printf("\n-- 7. the offscreen picture contract --\n");
    const std::vector<worldmodes::OffscreenPicture> &kinds = worldmodes::offscreenPictures();
    QStringList names;
    for (const worldmodes::OffscreenPicture &k : kinds) {
        names << QString::fromStdString(k.kind);
        std::printf("   %-22s %s%s\n", k.kind.c_str(), k.tierPicture ? "the tier's picture" : "DECLARED LOWER: ",
                    k.tierPicture ? "" : k.renders.c_str());
        CHECK(k.tierPicture || !k.renders.empty(),
              qPrintable(QStringLiteral("%1: a lower picture says what it renders").arg(k.kind)));
    }
    for (const char *want : { "viewport", "screenshot.scene", "screenshot.viewport", "screenshot.plain",
                              "screenshot.tonemap", "projectTile", "cardCapture" })
        CHECK(names.contains(QLatin1String(want)),
              qPrintable(QStringLiteral("the table declares %1").arg(QLatin1String(want))));
    for (const worldmodes::OffscreenPicture &k : kinds)
        if (k.kind == QLatin1String("viewport") || k.kind == QLatin1String("screenshot.scene") ||
            k.kind == QLatin1String("screenshot.viewport"))
            CHECK(k.tierPicture, qPrintable(QStringLiteral("%1 renders the tier's picture").arg(k.kind)));
}

static void testRenderScaleColumn()
{
    // THE RENDER SCALE ROW (UPSCALER-U1 f; GiQualityFacts::renderScale): the desktop's frame is native at every tier, and
    // every VR cell is a scale the engine draws AS WRITTEN - inside RenderScaleLaw's [0.5, 1] a side and finite (a cell
    // outside it would be clamped by the engine, and the table would say a scale no eye draws).
    std::printf("\n-- 8. the render scale's columns --\n");
    for (GiQuality q : { GiQuality::Low, GiQuality::Medium, GiQuality::High, GiQuality::Epic }) {
        const float desk = giQualityFacts(q).renderScale;
        const float vr = giQualityFacts(q, jahshaka::engine::GiViewProfile::Vr).renderScale;
        std::printf("   quality %d: desktop %.4f, VR %.4f\n", int(q), double(desk), double(vr));
        CHECK(desk == 1.0f, qPrintable(QStringLiteral("quality %1: the desktop column is native (1)").arg(int(q))));
        CHECK(std::isfinite(vr) && vr >= 0.5f && vr <= 1.0f,
              qPrintable(QStringLiteral("quality %1: the VR cell is a scale the engine draws as written (0.5-1)")
                             .arg(int(q))));
    }
}

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    enginetest::DocumentGraph graph("photon-tiers-ogre.log");
    if (!graph.require()) return 1;
    testEveryCell();
    testSentences();
    testSsrRow();
    testGatherRow();
    testTriState();
    testEpic();
    testOffscreenContract();
    testRenderScaleColumn();
    std::printf("\n%s (%d failure%s)\n", failures ? "FAILED" : "all ok", failures, failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}
