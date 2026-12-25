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

#ifndef BRUSHTOOL_H
#define BRUSHTOOL_H

#include "stroketool.h"
#include "brushtexture.h"
#include <QColor>

class Layer;

class BrushTool : public StrokeTool
{
    Q_OBJECT

public:
    explicit BrushTool(QObject* parent = 0);

    ToolType type() const override;

    ToolProperties& toolProperties() override { return mSettings.toolProperties(); }
    const StrokeToolProperties& strokeToolProperties() const override { return mSettings; }

    void loadSettings() override;
    QCursor cursor() override;

    void pointerMoveEvent(PointerEvent*) override;
    void pointerPressEvent(PointerEvent*) override;
    void pointerReleaseEvent(PointerEvent*) override;

    void drawStroke();
    void paintVectorStroke(Layer* layer);
    void paintAt(QPointF point);

    /// Loads the texture image and remembers its path. An empty path or a failed
    /// load clears the texture. Returns true when the texture is valid.
    bool setTexturePath(const QString& path);
    QString texturePath() const { return mTexture.path(); }
    bool hasValidTexture() const { return mTexture.isValid(); }

signals:
    void texturePathChanged(const QString& path);

protected:
    QPointF mLastBrushPoint;
    QPointF mMouseDownPoint;

    QColor mCurrentPressuredColor;
    qreal mOpacity = 1.0;

    StrokeToolProperties mSettings;

private:
    /// Fills the texture fields of the stroke parameters from the current settings.
    void applyTexture(StrokeParameters& parameters) const;

    BrushTexture mTexture;
};

#endif // BRUSHTOOL_H
