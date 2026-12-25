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

#include "brushtextureoptionswidget.h"

#include <QComboBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QLabel>
#include <QPushButton>
#include <QSignalBlocker>
#include <QVBoxLayout>

#include "brushtool.h"
#include "editor.h"
#include "spinslider.h"
#include "toolmanager.h"

BrushTextureOptionsWidget::BrushTextureOptionsWidget(Editor* editor, QWidget* parent) :
    BaseWidget(parent),
    mEditor(editor)
{
    mModeCombo = new QComboBox;
    // The item index is the TextureMode value stored in the brush properties.
    mModeCombo->addItem(tr("No texture"));
    mModeCombo->addItem(tr("Texture tip (stamp)"));
    mModeCombo->addItem(tr("Paper pattern"));

    mChooseButton = new QPushButton(tr("Choose image..."));
    mClearButton = new QPushButton(tr("Clear"));
    mFileLabel = new QLabel;
    mFileLabel->setWordWrap(true);
    mStatusLabel = new QLabel;
    mStatusLabel->setWordWrap(true);

    mScaleSlider = new SpinSlider;
    mStrengthSlider = new SpinSlider;

    QVBoxLayout* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(mModeCombo);
    layout->addWidget(mChooseButton);
    layout->addWidget(mClearButton);
    layout->addWidget(mFileLabel);
    layout->addWidget(mStatusLabel);
    layout->addWidget(mScaleSlider);
    layout->addWidget(mStrengthSlider);
}

BrushTool* BrushTextureOptionsWidget::brushTool() const
{
    if (!mEditor || !mEditor->tools()) {
        return nullptr;
    }
    return static_cast<BrushTool*>(mEditor->tools()->getTool(BRUSH));
}

void BrushTextureOptionsWidget::initUI()
{
    mScaleSlider->init(tr("Scale"), SpinSlider::LINEAR, 10.0, 300.0);
    mStrengthSlider->init(tr("Strength"), SpinSlider::LINEAR, 0.0, 100.0);

    connect(mModeCombo, static_cast<void (QComboBox::*)(int)>(&QComboBox::activated),
            this, &BrushTextureOptionsWidget::onModeSelected);
    connect(mChooseButton, &QPushButton::clicked, this, &BrushTextureOptionsWidget::onChooseImage);
    connect(mClearButton, &QPushButton::clicked, this, &BrushTextureOptionsWidget::onClearImage);

    connect(mScaleSlider, &SpinSlider::valueChanged, this, [this](qreal value) {
        if (BrushTool* tool = brushTool()) { tool->setTextureScale(value); }
    });
    connect(mStrengthSlider, &SpinSlider::valueChanged, this, [this](qreal value) {
        if (BrushTool* tool = brushTool()) { tool->setTextureStrength(value); }
    });

    updateUI();
}

void BrushTextureOptionsWidget::updateUI()
{
    BrushTool* tool = brushTool();
    if (!tool) {
        return;
    }

    const StrokeToolProperties& props = tool->strokeToolProperties();

    {
        QSignalBlocker blocker(mModeCombo);
        mModeCombo->setCurrentIndex(props.textureMode());
    }
    {
        QSignalBlocker blocker(mScaleSlider);
        mScaleSlider->setValue(props.textureScale());
    }
    {
        QSignalBlocker blocker(mStrengthSlider);
        mStrengthSlider->setValue(props.textureStrength());
    }

    const bool hasImage = tool->hasValidTexture();
    mClearButton->setEnabled(hasImage);
    updateFileLabel();
}

void BrushTextureOptionsWidget::updateFileLabel()
{
    BrushTool* tool = brushTool();
    const QString path = tool ? tool->texturePath() : QString();
    mFileLabel->setText(path.isEmpty()
                        ? tr("No image loaded")
                        : tr("Image: %1").arg(QFileInfo(path).fileName()));
}

void BrushTextureOptionsWidget::onModeSelected(int index)
{
    if (BrushTool* tool = brushTool()) {
        tool->setTextureMode(index);
    }
}

void BrushTextureOptionsWidget::onChooseImage()
{
    BrushTool* tool = brushTool();
    if (!tool) {
        return;
    }

    const QString path = QFileDialog::getOpenFileName(
        this,
        tr("Choose texture image"),
        QString(),
        tr("Images (*.png *.jpg *.jpeg *.bmp *.gif *.tif *.tiff *.webp)"));
    if (path.isEmpty()) {
        return;
    }

    if (!tool->setTexturePath(path)) {
        mStatusLabel->setText(tr("Could not load this image."));
        updateFileLabel();
        return;
    }

    mStatusLabel->clear();
    // Picking an image is an explicit request to use it, so enable the texture
    // when the mode is still off.
    if (tool->strokeToolProperties().textureMode() == 0) {
        tool->setTextureMode(1);
    }
    updateUI();
}

void BrushTextureOptionsWidget::onClearImage()
{
    if (BrushTool* tool = brushTool()) {
        tool->setTexturePath(QString());
        mStatusLabel->clear();
        updateUI();
    }
}
