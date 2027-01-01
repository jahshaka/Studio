/**************************************************************************
This file is part of JahshakaVR, VR Authoring Toolkit
http://www.jahshaka.com
Copyright (c) 2016-2026 EXEDOS LLC (www.exedos.com)

This is free software: you may copy, redistribute
and/or modify it under the terms of the MIT License

For more information see the LICENSE file
*************************************************************************/

#ifndef WORLDGIPROPERTYWIDGET_H
#define WORLDGIPROPERTYWIDGET_H

#include "irisgl/core/math/vec.h"
#include <QWidget>
#include "commands/worldmodecommand.h"
#include "ui/panels/propertywidgets/panelundo.h"
#include "ui/controls/accordionbladewidget.h"
#include "ui/controls/bladerow.h"
#include "irisgl/irisglfwd.h"

class ComboBoxWidget;
class HFloatSliderWidget;
class LabelWidget;
class IEditorViewport;
class CheckBoxWidget;
class DragVector3Widget;
class QPushButton;
struct StudioServices;

/**
 * World-panel "Global Illumination" section — PHOTON (GI_UNIFIED_SPEC.md §2).
 *
 * THREE VISIBLE ROWS and nothing else: the Photon switch, the quality tier, and
 * the GI update budget. Everything the tier consumes — the technique picker,
 * the voxel/probe quality — moves under an "Advanced" disclosure,
 * where each row still works exactly as it did and each edit still PINS itself
 * (worldmodes' override model: a pin survives tier switches, and the tier row
 * says "Custom" while one deviates).
 *
 * Nothing was deleted to get here. The tier is a registry row like every other
 * quality row, so this panel writes through worldmodes and the same state is
 * reachable from world.photon, world.gi, world.settings and world.override.
 *
 * UNDO: a registry edit is one WorldModeCommand and a rebuild; a plain row is one ScenePropertyCommand a gesture.
 */
class WorldGiPropertyWidget : public AccordianBladeWidget
{
    Q_OBJECT

signals:
    /// This section wrote a field the SIBLING World sections display — the
    /// technique, the quality, the irradiance field and the tier are World Mode
    /// registry rows, and the World Mode section shows every one of them with
    /// its pin mark. The gap this closes (debt L6 item 4, found by the Photon
    /// lane): the World Mode panel raises this signal when IT writes through,
    /// the GI panel did not, so a Photon edit left the World Mode rows showing
    /// the pre-edit values until the user reselected the world.
    void worldSettingsChanged();

public:
    WorldGiPropertyWidget();
    void setScene(std::shared_ptr<iris::Scene> scene);
    /// The services aggregate, for the undo stack. Nullable (headless hosts,
    /// the panel suite without a stack): the edits still apply, just without
    /// an undo step.
    void setServices(StudioServices *services) { this->services = services; }
    /// The live viewport, for the one READ-ONLY row in this section: where the
    /// scene's reflections are actually coming from. Nullable (headless hosts,
    /// the panel suite) — the row then stays hidden.
    void setSceneView(IEditorViewport *sceneView) { this->sceneView = sceneView; }

protected slots:
    void onPhotonToggled(bool on);
    void onTierChanged(int row);
    void onAdvancedToggled(bool on);
    void modeChanged(int row);
    void onQualityChanged(int row);
    void onResetAdvancedClicked();

private:
    void rebuild();
    /// One quality-registry edit (technique, quality, the tier, the
    /// switch): applied through the registry, recorded as ONE WorldModeCommand,
    /// and followed by a rebuild — these rows change which OTHER rows exist.
    void editRegistry(const QString &text, const std::function<void()> &edit);

    /// Wires one of the rows the TIER DOES NOT OWN (the volume,
    /// the update budget, the field's intensity and source): a plain world
    /// property, one ScenePropertyCommand per gesture, no pin.
    void wirePlainRow(QWidget *row, const QString &key, const QString &text,
                      std::function<QVariant(const QVariant &)> toDocument = {});
    bool advancedResettable() const;
    void addResetAdvancedButton();

private:

    std::shared_ptr<iris::Scene> scene;
    StudioServices *services = nullptr;
    IEditorViewport *sceneView = nullptr;
    RowPtr<CheckBoxWidget> photonSwitch;
    RowPtr<ComboBoxWidget> tierSelector;
    RowPtr<ComboBoxWidget> modeSelector;
    RowPtr<ComboBoxWidget> quality;
    RowPtr<HFloatSliderWidget> updateBudget;
    RowPtr<QPushButton> advancedButton;
    RowPtr<QPushButton> resetAdvancedButton;
    /// Disclosure state, per session (the panel is rebuilt on every edit).
    bool advancedOpen = false;
};

#endif // WORLDGIPROPERTYWIDGET_H
