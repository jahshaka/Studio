/**************************************************************************
This file is part of JahshakaVR, VR Authoring Toolkit
http://www.jahshaka.com
Copyright (c) 2016-2026 EXEDOS LLC (www.exedos.com)

This is free software: you may copy, redistribute
and/or modify it under the terms of the MIT License

For more information see the LICENSE file
*************************************************************************/

#ifndef WORLDAAPROPERTYWIDGET_H
#define WORLDAAPROPERTYWIDGET_H

#include <QWidget>
#include "ui/controls/accordionbladewidget.h"
#include "irisgl/irisglfwd.h"

class ComboBoxWidget;
struct StudioServices;

/**
 * World-panel "Anti-Aliasing" section (AA-PROFILES-1): THE PROFILE, one method per output - the desktop's (every view
 * a person looks at on the computer) and the headset's (the VR eye pair): None or SMAA. The choice lives on the
 * document (scene->aaDesktop / aaHeadset, saved with the scene), edited through the World rows `aaDesktop` and
 * `aaHeadset` - the exact path world.setAntiAliasing() takes. The method's quality is the render tier's: no row here.
 */
class WorldAaPropertyWidget : public AccordianBladeWidget
{
    Q_OBJECT

public:
    WorldAaPropertyWidget();
    void setScene(std::shared_ptr<iris::Scene> scene);
    /// The undo stack: the profile rows are quality-registry rows, so their edits are WorldModeCommand steps (value +
    /// pin). Nullable.
    void setServices(StudioServices *s) { services = s; }

private:
    /// The rows, built ONCE. Selecting a scene and undoing an edit both go through refreshRows() instead of rebuilding
    /// the blade (debt L6): the combo the user just used is never deleted under its own signal.
    void build();
    void refreshRows();
    void onMethodChanged(int which, int index);

    static constexpr const char *kRowIds[2] = { "aaDesktop", "aaHeadset" };
    std::shared_ptr<iris::Scene> scene;
    StudioServices *services = nullptr;
    bool loading = false;
    ComboBoxWidget *methodSelectors[2] = { nullptr, nullptr };
};

#endif // WORLDAAPROPERTYWIDGET_H
