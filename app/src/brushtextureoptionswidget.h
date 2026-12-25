/*

Vibe2D - Traditional Animation Software

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; version 2 of the License.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

*/

#ifndef BRUSHTEXTUREOPTIONSWIDGET_H
#define BRUSHTEXTUREOPTIONSWIDGET_H

#include "basewidget.h"

class BrushTool;
class Editor;
class QComboBox;
class QLabel;
class QPushButton;
class SpinSlider;

/// Texture settings of the Brush tool (stamp tip or paper pattern).
/// Shown in the Options panel, under the stroke settings, only for the Brush tool.
class BrushTextureOptionsWidget : public BaseWidget
{
    Q_OBJECT
public:
    explicit BrushTextureOptionsWidget(Editor* editor, QWidget* parent = nullptr);

    void initUI() override;
    void updateUI() override;

private:
    BrushTool* brushTool() const;
    void onModeSelected(int index);
    void onChooseImage();
    void onClearImage();
    void updateFileLabel();

    Editor* mEditor = nullptr;
    QComboBox* mModeCombo = nullptr;
    QLabel* mFileLabel = nullptr;
    QLabel* mStatusLabel = nullptr;
    QPushButton* mChooseButton = nullptr;
    QPushButton* mClearButton = nullptr;
    SpinSlider* mScaleSlider = nullptr;
    SpinSlider* mStrengthSlider = nullptr;
};

#endif // BRUSHTEXTUREOPTIONSWIDGET_H
