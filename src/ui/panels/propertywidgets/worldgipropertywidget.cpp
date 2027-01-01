/**************************************************************************
This file is part of JahshakaVR, VR Authoring Toolkit
http://www.jahshaka.com
Copyright (c) 2016-2026 EXEDOS LLC (www.exedos.com)

This is free software: you may copy, redistribute
and/or modify it under the terms of the MIT License

For more information see the LICENSE file
*************************************************************************/

#include "irisgl/core/math/vec.h"
#include "ui/panels/propertywidgets/panelrefresh.h"
#include "ui/panels/propertyrows.h"
#include "ui/panels/propertywidgets/worldgipropertywidget.h"
#include "app/qtstd.h"
#include "services/editgate.h"

#include "irisgl/document/scenegraph/scene.h"
#include "irisgl/document/scenegraph/worldmodes.h"
#include "irisgl/document/scenegraph/lightnode.h"

#include "ui/controls/checkboxwidget.h"
#include "ui/controls/comboboxwidget.h"
#include "ui/controls/hfloatsliderwidget.h"
#include "ui/controls/labelwidget.h"
#include "viewport/ieditorviewport.h"
#include "ui/controls/dragvaluewidgets.h"
#include "services/services.h"
#include "services/undoservice.h"
#include "irisgl/document/scenegraph/scenenode.h"
#include "ui_hfloatsliderwidget.h"

#include <QPointer>
#include <QPushButton>
#include <QSignalBlocker>

namespace {
// Combo rows in display order -> document modes (rows are NOT the enum values).
// Instant Radiosity's row went with the technique (PHOTON_SPEC E2 (4)).
const iris::GiMode kGiRows[] = {
    iris::GiMode::OFF, iris::GiMode::VCT,
};
const int kGiRowCount = int(sizeof(kGiRows) / sizeof(kGiRows[0]));

int giRowFor(iris::GiMode m)
{
    for (int i = 0; i < kGiRowCount; ++i)
        if (kGiRows[i] == m) return i;
    return 0;
}

/// A row the tier would have set differently wears the same marker the World
/// Mode panel uses for a pinned row.
QString pinMark(const iris::ScenePtr &scene, const char *rowId)
{
    return scene && scene->worldOverrides.find(rowId)
        ? QStringLiteral(" *") : QString();
}
}

WorldGiPropertyWidget::WorldGiPropertyWidget()
{
}

void WorldGiPropertyWidget::setScene(std::shared_ptr<iris::Scene> scene)
{
    if (!!scene) {
        this->scene = scene;
        rebuild();
    } else {
        this->scene.reset();
    }
}

// PHOTON (GI_UNIFIED_SPEC.md §2): three rows, then everything else behind a
// disclosure. The panel is rebuilt on every edit (like the sky panel), which is
// what lets the visible rows change shape — the tier row gains a "Custom" entry
// while a pin deviates, the Advanced rows follow the chosen technique.
void WorldGiPropertyWidget::rebuild()
{
    clearPanel();
    // The rows just retired (deleteLater): every pointer below is to one of them.
    photonSwitch = nullptr; tierSelector = nullptr; modeSelector = nullptr;
    quality = nullptr;
    updateBudget = nullptr;
    advancedButton = nullptr; resetAdvancedButton = nullptr;
    if (!scene) return;

    const bool on = worldmodes::photonEnabled(scene);
    const worldmodes::PhotonTier tier = worldmodes::photonTier(scene);
    const QStringList deviations = qtstd::toQStringList(worldmodes::photonDeviations(scene));

    // ---- 1. THE SWITCH ------------------------------------------------------
    photonSwitch = this->addCheckBox(QStringLiteral("Photon"), on);
    PropertyRows::identify(photonSwitch, QStringLiteral("world.photon"),
                           { QStringLiteral("gi"), QStringLiteral("global illumination"),
                             QStringLiteral("indirect"), QStringLiteral("bounce") });
    // addCheckBox ignores its `value` argument (accordionbladewidget.cpp never
    // calls setValue) — every panel that cares sets it itself.
    photonSwitch->setValue(on);
    photonSwitch->setToolTip(
        tr("Photon — realtime global illumination.\n\n"
           "Light that bounces off surfaces and colours everything it lands on, recomputed "
           "live rather than baked. Off is the renderer doing no indirect light at all; the "
           "quality below is remembered, so switching back on brings it back."));
    connect(photonSwitch, &CheckBoxWidget::valueChanged,
            this, &WorldGiPropertyWidget::onPhotonToggled);

    // ---- 2. THE QUALITY TIER ------------------------------------------------
    tierSelector = this->addComboBox(QStringLiteral("Quality"));
    PropertyRows::identify(tierSelector, QStringLiteral("world.photonTier"),
                           { QStringLiteral("gi"), QStringLiteral("photon") });
    const QStringList tierNames = qtstd::toQStringList(worldmodes::photonTierNames());
    tierSelector->addItem(QStringLiteral("Low"));
    tierSelector->addItem(QStringLiteral("Medium"));
    tierSelector->addItem(QStringLiteral("High"));
    tierSelector->addItem(QStringLiteral("Epic"));
    if (!deviations.isEmpty()) {
        // The registry's own pattern (the World Mode combo shows "Custom" the
        // same way): shown, never chosen. Advanced > Reset is the way back.
        tierSelector->addItem(QStringLiteral("Custom"));
        tierSelector->setCurrentIndex(tierNames.size());
    } else {
        tierSelector->setCurrentIndex(int(tier));
    }
    // GENERATED FROM THE TABLES (worldmodes::photonTierSummary → the engine's
    // giQualityFacts). Every sentence that used to be here described a
    // renderer that no longer existed — Low as "one light bounced off the
    // scene" (it was Instant Radiosity, deleted), Epic as "dynamic reflection
    // probes" (deleted with R2) — which is the defect render audit A5 names.
    QString tierTip = tr("How much machinery Photon uses, and what each tier actually runs:\n\n")
                      + QString::fromStdString(worldmodes::photonTierSummary())
                      + tr("\n\nNew scenes start at Epic.");
    if (!deviations.isEmpty())
        tierTip += tr("\n\nCUSTOM: %1 %2 been set by hand and no longer follow the tier. They stay "
                      "that way through tier switches; Advanced > Reset Advanced Settings hands "
                      "them back.")
                       .arg(deviations.join(QStringLiteral(", ")),
                            deviations.size() == 1 ? tr("has") : tr("have"));
    tierSelector->setToolTip(tierTip);
    tierSelector->setEnabled(on);
    connect(tierSelector, QOverload<int>::of(&ComboBoxWidget::currentIndexChanged),
            this, &WorldGiPropertyWidget::onTierChanged);

    // ---- 3. THE UPDATE BUDGET ----------------------------------------------
    // NOT tier-driven, on purpose (owner decision D5): the tier answers "how
    // much machinery", the budget answers "how fast may it keep up", and a
    // scene that wants GI paused wants it paused at every quality.
    {
        // THE EXPLANATION IS A TOOLTIP, NOT A ROW VALUE (the World Mode rows'
        // pattern, worldmodespropertywidget.cpp). It used to be passed as the
        // label row's VALUE, and a 700-character value in a non-wrapping QLabel
        // demanded 3674 px of a 315 px dock — which stretched every row in the
        // panel and pushed the World section's controls right off the visible
        // dock. That is the defect the owner reported as "the World blades show
        // no controls"; LabelWidget wraps now as well, so neither half can come
        // back.
        auto *budgetRow = this->addLabel(tr("GI Update Budget"),
                                         tr("0 pauses · 1 is realtime"));
        const QString budgetTip =
            tr("How much work global illumination may spend per frame keeping "
               "up with the scene. 0 PAUSES it: nothing re-solves until "
               "world.refreshGi() asks. 1 (the default) is a realtime editor.");
        if (budgetRow) budgetRow->setToolTip(budgetTip);
        updateBudget = this->addFloatValueSlider(QString(), 0.0f, 8.0f,
                                                 float(qBound(0, scene->giUpdateBudget, 8)));
        updateBudget->setToolTip(budgetTip);
        // Shown even with Photon off — it is one of the three rows this section
        // promises — but there is nothing to budget then, so it greys out the
        // same way the tier does.
        updateBudget->setEnabled(on);
        // The slider tops out at 8 because a row is a row; the VERB takes 0..512
        // for scripts that want a whole grid live for a capture.
        wirePlainRow(updateBudget, QStringLiteral("giUpdateBudget"), tr("Photon Update Budget"),
                     [](const QVariant &v) { return QVariant(qBound(0, qRound(v.toFloat()), 8)); });
    }

    // ---- THE ADVANCED DISCLOSURE -------------------------------------------
    // Everything the tier consumes lives here (owner decision D3, "as Unreal
    // does for Lumen"). Nothing is deleted and nothing is read-only: every row
    // writes the same backing field it always did and PINS itself, so the tier
    // stops overwriting it.
    advancedButton = new QPushButton(advancedOpen ? tr("▾  Advanced") : tr("▸  Advanced"));
    advancedButton->setCheckable(true);
    advancedButton->setChecked(advancedOpen);
    advancedButton->setToolTip(tr("Everything the quality tier sets for you, one setting at a "
                                  "time. Changing one PINS it: it keeps its value through tier "
                                  "switches until you reset it."));
    connect(advancedButton, &QPushButton::toggled, this, &WorldGiPropertyWidget::onAdvancedToggled);
    this->addWidgetToContent(advancedButton, tr("Advanced"),
                             { QStringLiteral("photon"), QStringLiteral("gi") });
    if (!advancedOpen) return;

    // The technique. Off is reachable here too — it is the same field the
    // switch above writes, and that is deliberate: there is no second flag.
    modeSelector = this->addComboBox(tr("Technique") + pinMark(scene, "giMode"));
    // THE ROWS ARE kGiRows, in order — "Bounced Light" (Instant Radiosity) went
    // with the technique (PHOTON_SPEC §7 E2 (4)).
    // ONE TEXT SOURCE (STUDIO-CRUD-1 item 6): the names are the giMode row's
    // own (worldmodes::optionLabel — the same call the World Modes section and
    // world.modeTable make), the tooltips the registry rows' own texts.
    if (const worldmodes::Row *modeRow = worldmodes::row((QStringLiteral("giMode")).toStdString()))
        for (const worldmodes::EnumOption &o : modeRow->options)
            modeSelector->addItem(QString::fromStdString(worldmodes::optionLabel(*modeRow, o, scene)));
    modeSelector->setCurrentIndex(giRowFor(scene->giMode));
    auto rowTip = [](const char *id) {
        const worldmodes::Row *r = worldmodes::row(QString::fromLatin1(id).toStdString());
        return r ? QString::fromStdString(r->cost) : QString();
    };
    modeSelector->setToolTip(rowTip("giMode"));
    connect(modeSelector, QOverload<int>::of(&ComboBoxWidget::currentIndexChanged),
            this, &WorldGiPropertyWidget::modeChanged);

    switch (scene->giMode) {
    case iris::GiMode::OFF:
        break;

    case iris::GiMode::VCT: {
        // Voxel Lighting: the scene is voxelized over the bounds and every
        // surface cone-traces bounced light out of the volume. Live in the
        // engine viewport.
        quality = this->addComboBox(tr("Quality") + pinMark(scene, "giQuality"));
        // (The voxel resolutions per tier are the engine's, not this file's:
        // world.tierTable() / worldmodes::photonTierVoxelPhrase report them.)
        quality->addItem(tr("Low"));
        quality->addItem(tr("Medium"));
        quality->addItem(tr("High"));
        quality->addItem(tr("Epic"));
        quality->setCurrentIndex(qBound(0, static_cast<int>(scene->giQuality), 3));
        quality->setToolTip(rowTip("giQuality"));
        connect(quality, QOverload<int>::of(&ComboBoxWidget::currentIndexChanged),
                this, &WorldGiPropertyWidget::onQualityChanged);

        // NO BOUNDS ROWS (owner decision D8, 2026-09-13): the lit volume is the
        // renderer's own fit to the scene's content, always, and there is
        // nothing here for a user to type. What the fit DECIDED is a reading,
        // and it is reported by world.giStatus().

        break;
    }
    }

    // Only worth offering when there is something to hand back — the same rule
    // the World Mode panel's "Reset All Pinned Rows" follows.
    if (advancedResettable()) addResetAdvancedButton();
}

bool WorldGiPropertyWidget::advancedResettable() const
{
    if (!scene) return false;
    bool anyPin = !worldmodes::photonDeviations(scene).empty();
    for (const std::string &id : worldmodes::photonRowIds())
        anyPin = anyPin || scene->worldOverrides.find(id);
    return anyPin;
}

void WorldGiPropertyWidget::addResetAdvancedButton()
{
    if (resetAdvancedButton) return;
    resetAdvancedButton = new QPushButton(tr("Reset Advanced Settings"));
    resetAdvancedButton->setToolTip(tr("Drops the settings you pinned here (*) and lets the "
                                       "quality tier decide them again."));
    connect(resetAdvancedButton, &QPushButton::clicked,
            this, &WorldGiPropertyWidget::onResetAdvancedClicked);
    // The button is the LAST thing rebuild() adds, so appending it later lands
    // it in the same place.
    this->addWidgetToContent(resetAdvancedButton, tr("Reset Advanced"),
                             { QStringLiteral("pinned"), QStringLiteral("photon") });
}

// A REGISTRY edit: through worldmodes (the write AND the pin), as ONE
// WorldModeCommand, and then a rebuild — every row here decides which OTHER
// rows exist, so the panel's shape follows the document.
void WorldGiPropertyWidget::editRegistry(const QString &text, const std::function<void()> &edit)
{
    if (!scene) return;
    QPointer<WorldGiPropertyWidget> self(this);
    panelundo::runWorldModeEdit(services, scene, text, edit, [self]() {
        if (!self) return;
        // Apply first, so the read-only Reflections row rebuild() fills reports
        // what the renderer did with THIS edit.
        self->rebuild();
        // ...and again once the next two frames have drawn it (U3 stage 2: the post-edit render is deleted).
        if (self->sceneView && self->sceneView->isInitialized())
            panelrefresh::afterFrames(self, self->sceneView, 2, [self]() { if (self) self->rebuild(); });
        // The sibling sections (World Mode above all, which lists every one of
        // these rows with its pin mark) display what was just written.
        emit self->worldSettingsChanged();
    });
}

void WorldGiPropertyWidget::wirePlainRow(QWidget *row, const QString &key, const QString &text,
                                         std::function<QVariant(const QVariant &)> toDocument)
{
    if (!row) return;
    QPointer<WorldGiPropertyWidget> self(this);
    panelundo::SceneRows rows([this]() { return scene; }, [this]() { return services; },
                              [self]() { if (self) self->rebuild(); });
    const rowundo::Binding binding = rows(key, text, std::move(toDocument));
    if (auto *slider = qobject_cast<HFloatSliderWidget *>(row))      rowundo::bind(slider, binding);
    else if (auto *vec = qobject_cast<DragVector3Widget *>(row))     rowundo::bind(vec, binding);
    else if (auto *combo = qobject_cast<ComboBoxWidget *>(row))      rowundo::bind(combo, binding);
}

void WorldGiPropertyWidget::onPhotonToggled(bool on)
{
    if (!scene) return;
    // The switch changed which rows exist (the budget row, the whole Advanced
    // block), so editRegistry's rebuild is not optional here.
    editRegistry(on ? tr("Photon On") : tr("Photon Off"), [this, on]() {
        worldmodes::setPhoton(scene, on, worldmodes::photonTier(scene));
    });
}

void WorldGiPropertyWidget::onTierChanged(int row)
{
    if (!scene) return;
    const QStringList names = qtstd::toQStringList(worldmodes::photonTierNames());
    if (row < 0 || row >= names.size()) return;   // the "Custom" entry is not pickable
    bool ok = false;
    const worldmodes::PhotonTier t = worldmodes::photonTierFromName(names[row].toStdString(), &ok);
    if (!ok) return;
    editRegistry(tr("Photon Quality: %1").arg(names[row]), [this, t]() {
        worldmodes::setPhoton(scene, worldmodes::photonEnabled(scene), t);
    });
}

void WorldGiPropertyWidget::onAdvancedToggled(bool on)
{
    // A disclosure is not a document edit: nothing to record, everything to
    // rebuild.
    advancedOpen = on;
    rebuild();
}

void WorldGiPropertyWidget::modeChanged(int row)
{
    if (!scene || row < 0 || row >= kGiRowCount) return;
    const iris::GiMode mode = kGiRows[row];
    // A direct edit of a backing field is a PIN (POST_CHAIN_SPEC §9.1) — here
    // it is the Photon technique pin: it survives tier switches until reset.
    editRegistry(tr("Photon Technique"), [this, mode]() {
        scene->giMode = mode;
        worldmodes::pinRowValue(scene, (QStringLiteral("giMode")).toStdString(), int(scene->giMode));
    });
}

void WorldGiPropertyWidget::onQualityChanged(int row)
{
    if (!scene) return;
    const int quality = qBound(0, row, 3);
    editRegistry(tr("Photon Quality Detail"), [this, quality]() {
        scene->giQuality = static_cast<iris::GiQuality>(quality);
        worldmodes::pinRowValue(scene, (QStringLiteral("giQuality")).toStdString(), int(scene->giQuality));
    });
}

void WorldGiPropertyWidget::onResetAdvancedClicked()
{
    if (!scene) return;
    // Dropping every Photon pin is the widest edit this section makes — and the
    // one most worth being able to take back.
    editRegistry(tr("Reset Photon Advanced Settings"),
                 [this]() { worldmodes::clearPhotonOverrides(scene); });
}
