/*

Vibe2D - Traditional Animation Software
Copyright (C) 2005-2007 Patrick Corrieri & Pascal Naidon
Copyright (C) 2012-2020 Matthew Chiawen Chang

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; version 2 of the License.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

*/

#ifndef LAYERPANEL_H
#define LAYERPANEL_H

#include "basedockwidget.h"
#include "layer.h"

class QCheckBox;
class QComboBox;
class QListWidget;
class QListWidgetItem;
class QMenu;
class QSlider;
class QSpinBox;
class QToolButton;
class QWidget;
class KeyFrame;

/**
 * Dedicated panel that lists the layers of the project.
 * Top layers are shown at the top of the list (like Photoshop / Krita),
 * i.e. the list is the reverse of the internal layer index order.
 * A horizontal bar above the list edits the opacity of the current
 * layer's keyframe at the current frame.
 */
class LayerPanel : public BaseDockWidget
{
    Q_OBJECT

public:
    explicit LayerPanel(QWidget* parent);

    void initUI() override;
    void updateUI() override;

signals:
    void deleteCurrentLayerClick();
    void duplicateLayerClick();
    void moveLayerUpClick();
    void moveLayerDownClick();
    void newBitmapLayer();
    void newGroupLayer();
    void groupLayerClick();
    void ungroupLayerClick();
    void newVectorLayer();
    void newSoundLayer();
    void newCameraLayer();

private slots:
    void rebuild();
    void onItemClicked(QListWidgetItem* item);
    void onItemDoubleClicked(QListWidgetItem* item);
    void renameCurrentLayer();
    void renameLayerWithDialog(int layerId);
    void onCurrentLayerChanged();
    void toggleVisibility(int layerIndex);
    void onOpacitySpinChanged(int value);
    void onBlendModeChanged(int index);

private:
    // Type filter ("Types") always filters the list. Isolate only affects the canvas.
    void pushIsolateToCanvas();
    void scheduleRebuild();
    void updateMoveButtons();
    void selectCurrentLayerRow();
    void updateOpacityControls();
    void updateBlendControls();
    static QString blendModeName(Layer::BlendMode mode);
    void applyOpacity(int percent);
    KeyFrame* currentKeyFrame() const;
    QString opacityText(int layerIndex) const;

    QToolButton* mLayerDeleteButton = nullptr;
    QToolButton* mMoveUpButton = nullptr;
    QToolButton* mMoveDownButton = nullptr;
    QListWidget* mList = nullptr;
    QMenu* mGroupMenu = nullptr;
    QComboBox* mTypeFilter = nullptr;
    QCheckBox* mIsolateCheck = nullptr;
    QSpinBox* mOpacitySpin = nullptr;
    QComboBox* mBlendCombo = nullptr;
    bool mRebuildPending = false;
};

#endif // LAYERPANEL_H
