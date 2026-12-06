/**************************************************************************
This file is part of JahshakaVR, VR Authoring Toolkit
http://www.jahshaka.com
Copyright (c) 2016-2026 EXEDOS LLC (www.exedos.com)

This is free software: you may copy, redistribute
and/or modify it under the terms of the MIT License

For more information see the LICENSE file
*************************************************************************/

#include "ui/panels/propertywidgets/worldaapropertywidget.h"
#include "ui/panels/propertyrows.h"

#include "irisgl/document/scenegraph/scene.h"

#include "ui/controls/comboboxwidget.h"
#include "irisgl/document/scenegraph/worldmodes.h"
#include "ui/panels/propertywidgets/panelundo.h"

#include <QSignalBlocker>

WorldAaPropertyWidget::WorldAaPropertyWidget()
{
}

void WorldAaPropertyWidget::setScene(std::shared_ptr<iris::Scene> scene)
{
    if (!!scene) {
        this->scene = scene;
        build();
        refreshRows();
    } else {
        this->scene.reset();
    }
}

void WorldAaPropertyWidget::build()
{
    if (methodSelectors[0]) return;   // the rows are built once and refilled
    // ONE COMBO A PROFILE ROW, its entries the row's own options (worldmodes: aaDesktop, aaHeadset).
    for (int i = 0; i < 2; ++i) {
        const worldmodes::Row *r = worldmodes::row(kRowIds[i]);
        if (!r) continue;
        ComboBoxWidget *combo = this->addComboBox(QString::fromStdString(r->label));
        PropertyRows::identify(combo, QStringLiteral("world.") + QLatin1String(kRowIds[i]),
                               { QStringLiteral("aa"), QStringLiteral("anti-aliasing"), QStringLiteral("antialiasing"),
                                 QStringLiteral("smaa") });
        combo->setToolTip(QString::fromStdString(r->cost));
        for (const worldmodes::EnumOption &o : r->options)
            combo->addItem(QString::fromStdString(o.label), o.value);
        connect(combo, QOverload<int>::of(&ComboBoxWidget::currentIndexChanged), this,
                [this, i](int index) { onMethodChanged(i, index); });
        methodSelectors[i] = combo;
    }
}

void WorldAaPropertyWidget::refreshRows()
{
    if (!scene) return;
    loading = true;
    for (int i = 0; i < 2; ++i) {
        const worldmodes::Row *r = worldmodes::row(kRowIds[i]);
        if (!methodSelectors[i] || !r || !r->get) continue;
        const QSignalBlocker quiet(methodSelectors[i]);
        methodSelectors[i]->setCurrentIndex(methodSelectors[i]->findData(r->get(scene)));
    }
    loading = false;
}

void WorldAaPropertyWidget::onMethodChanged(int which, int index)
{
    if (loading || !scene || index < 0 || !methodSelectors[which]) return;
    const int value = methodSelectors[which]->getItemData(index).toInt();
    const std::string id = kRowIds[which];
    // THROUGH THE REGISTRY: the write AND the pin, as one undo step (POST_CHAIN_SPEC §9.1).
    panelundo::runWorldModeEdit(services, scene, tr("Anti-Aliasing"),
        [this, id, value]() { worldmodes::setRowValue(scene, id, value); },
        [this]() { refreshRows(); });
}
