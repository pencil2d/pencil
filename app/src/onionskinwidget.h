/*

Vibe2D - Traditional Animation Software

Copyright (C) 2012-2020 Matthew Chiawen Chang

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; version 2 of the License.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

*/

#ifndef ONIONSKINWIDGET_H
#define ONIONSKINWIDGET_H

#include "basedockwidget.h"

namespace Ui
{
    class OnionSkin;
}

class Editor;
class OnionFrameStrip;
class QTimer;
class QToolButton;
class ViewManager;

class OnionSkinWidget : public BaseDockWidget
{
    Q_OBJECT

public:
    explicit OnionSkinWidget(QWidget* parent);
    virtual ~OnionSkinWidget() override;

    void initUI() override;
    void updateUI() override;

private slots:
    void playbackStateChanged(int);
    void choosePrevColor();
    void chooseNextColor();
    void onionTintChange(int);
    void onionSkinModeChange(int);
    void onionSkinMultipleLayersEnabled(bool value);
    void resetOnionOpacity();

private:
    void applyGaussianOpacities();
    void makeConnections();
    void updateStrip();
    void styleTint(int percent);
    void chooseColor(bool previous);
    void styleColorButton(QToolButton* button, const QString& color);
    void flushPendingSettings();
    void scheduleSave();
    Ui::OnionSkin* ui = nullptr;
    OnionFrameStrip* mStrip = nullptr;
    // Dragging changes many times per second; settings are saved in batches
    QTimer* mSaveTimer = nullptr;
    QString mPendingOpacities;
    QString mPendingEnabled;
    int mPendingTint = 100;
    bool mTintDirty = false;
    int mPendingGlobal = 100;
    bool mGlobalDirty = false;
};

#endif // ONIONSKINWIDGET_H
