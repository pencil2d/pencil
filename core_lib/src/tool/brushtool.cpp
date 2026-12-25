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

#include "brushtool.h"

#include <cmath>
#include <QSettings>
#include <QPixmap>
#include <QPainter>
#include <QColor>

#include "beziercurve.h"
#include "strokeengine.h"
#include "vectorimage.h"
#include "editor.h"
#include "colormanager.h"
#include "layermanager.h"
#include "viewmanager.h"
#include "selectionmanager.h"
#include "undoredomanager.h"
#include "scribblearea.h"
#include "pointerevent.h"


BrushTool::BrushTool(QObject* parent) : StrokeTool(parent)
{
}

ToolType BrushTool::type() const
{
    return BRUSH;
}

void BrushTool::loadSettings()
{
    StrokeTool::loadSettings();

    mPropertyUsed[StrokeToolProperties::WIDTH_VALUE] = { Layer::BITMAP, Layer::VECTOR };
    mPropertyUsed[StrokeToolProperties::FEATHER_VALUE] = { Layer::BITMAP };
    mPropertyUsed[StrokeToolProperties::PRESSURE_ENABLED] = { Layer::BITMAP, Layer::VECTOR };
    mPropertyUsed[StrokeToolProperties::INVISIBILITY_ENABLED] = { Layer::VECTOR };
    mPropertyUsed[StrokeToolProperties::STABILIZATION_VALUE] = { Layer::BITMAP, Layer::VECTOR };
    mPropertyUsed[StrokeToolProperties::ANTI_ALIASING_ENABLED] = { Layer::BITMAP };
    mPropertyUsed[StrokeToolProperties::TIP_TYPE] = { Layer::BITMAP };
    mPropertyUsed[StrokeToolProperties::OPACITY_VALUE] = { Layer::BITMAP };
    mPropertyUsed[StrokeToolProperties::FLOW_VALUE] = { Layer::BITMAP };
    mPropertyUsed[StrokeToolProperties::SPACING_VALUE] = { Layer::BITMAP };
    mPropertyUsed[StrokeToolProperties::SPACING_PRESSURE_ENABLED] = { Layer::BITMAP };
    mPropertyUsed[StrokeToolProperties::PRESSURE_OPACITY_ENABLED] = { Layer::BITMAP };
    mPropertyUsed[StrokeToolProperties::ALWAYS_FEATHER_ENABLED] = { Layer::BITMAP };
    mPropertyUsed[StrokeToolProperties::COMPOSITION_MODE] = { Layer::BITMAP };
    mPropertyUsed[StrokeToolProperties::TEXTURE_MODE] = { Layer::BITMAP };
    mPropertyUsed[StrokeToolProperties::TEXTURE_SCALE] = { Layer::BITMAP };
    mPropertyUsed[StrokeToolProperties::TEXTURE_STRENGTH] = { Layer::BITMAP };

    QSettings pencilSettings(VIBE2D, VIBE2D);

    QHash<int, PropertyInfo> info;
    info[StrokeToolProperties::WIDTH_VALUE] = { WIDTH_MIN, WIDTH_MAX, 24.0 };
    info[StrokeToolProperties::FEATHER_VALUE] = { FEATHER_MIN, FEATHER_MAX, 48.0 };
    info[StrokeToolProperties::FEATHER_ENABLED] = true;
    info[StrokeToolProperties::PRESSURE_ENABLED] = true;
    info[StrokeToolProperties::INVISIBILITY_ENABLED] = false;
    info[StrokeToolProperties::STABILIZATION_VALUE] = { StabilizationLevel::NONE, StabilizationLevel::STRONG, StabilizationLevel::STRONG } ;
    info[StrokeToolProperties::ANTI_ALIASING_ENABLED] = false;
    info[StrokeToolProperties::TIP_TYPE] = PropertyInfo(0, 1, 1);
    info[StrokeToolProperties::PRESSURE_OPACITY_ENABLED] = true;
    info[StrokeToolProperties::ALWAYS_FEATHER_ENABLED] = true;
    info[StrokeToolProperties::COMPOSITION_MODE] = PropertyInfo(0, 1, 1);
    info[StrokeToolProperties::OPACITY_VALUE] = { 1.0, 100.0, 100.0 };
    info[StrokeToolProperties::FLOW_VALUE] = { 1.0, 100.0, 100.0 };
    info[StrokeToolProperties::SPACING_VALUE] = { 1.0, 300.0, 12.5 };
    info[StrokeToolProperties::SPACING_PRESSURE_ENABLED] = false;
    info[StrokeToolProperties::TEXTURE_MODE] = PropertyInfo(0, 2, 0);
    info[StrokeToolProperties::TEXTURE_SCALE] = PropertyInfo(10.0, 300.0, 100.0);
    info[StrokeToolProperties::TEXTURE_STRENGTH] = PropertyInfo(0.0, 100.0, 100.0);

    toolProperties().insertProperties(info);
    toolProperties().loadFrom(typeName(), pencilSettings);

    // The texture image path is not a numeric property, so it is stored in the
    // same settings group as the rest of the brush options.
    pencilSettings.beginGroup(typeName());
    const QString texturePath = pencilSettings.value("TexturePath").toString();
    pencilSettings.endGroup();
    mTexture.load(texturePath);

    if (toolProperties().requireMigration(pencilSettings, ToolProperties::VERSION_1)) {
        toolProperties().setBaseValue(StrokeToolProperties::WIDTH_VALUE, pencilSettings.value("brushWidth", 24.0).toReal());
        toolProperties().setBaseValue(StrokeToolProperties::FEATHER_VALUE, pencilSettings.value("brushFeather", 48.0).toReal());
        toolProperties().setBaseValue(StrokeToolProperties::PRESSURE_ENABLED, pencilSettings.value("brushPressure", true).toBool());
        toolProperties().setBaseValue(StrokeToolProperties::INVISIBILITY_ENABLED, pencilSettings.value("brushInvisibility", false).toBool());
        toolProperties().setBaseValue(StrokeToolProperties::STABILIZATION_VALUE, pencilSettings.value("brushLineStabilization", StabilizationLevel::STRONG).toInt());

        pencilSettings.remove("brushWidth");
        pencilSettings.remove("brushFeather");
        pencilSettings.remove("brushPressure");
        pencilSettings.remove("brushInvisibility");
        pencilSettings.remove("brushLineStabilization");
    }

    // The stroke engine options are no longer exposed in the UI, so force the
    // brush defaults in case an older saved value is present.
    toolProperties().setBaseValue(StrokeToolProperties::TIP_TYPE, 1);            // Soft
    toolProperties().setBaseValue(StrokeToolProperties::COMPOSITION_MODE, 1);    // Source Over

    mQuickSizingProperties.insert(Qt::ShiftModifier, StrokeToolProperties::WIDTH_VALUE);
    mQuickSizingProperties.insert(Qt::ControlModifier, StrokeToolProperties::FEATHER_VALUE);
}

QCursor BrushTool::cursor()
{
    if (mEditor->preference()->isOn(SETTING::TOOL_CURSOR))
    {
        return QCursor(QPixmap(":icons/general/cursor-brush.svg"), 4, 14);
    }
    return QCursor(QPixmap(":icons/general/cross.png"), 10, 10);
}

void BrushTool::pointerPressEvent(PointerEvent *event)
{
    mInterpolator.pointerPressEvent(event);
    if (handleQuickSizing(event)) {
        return;
    }

    mMouseDownPoint = getCurrentPoint();
    mLastBrushPoint = getCurrentPoint();

    startStroke(event->inputType());

    StrokeTool::pointerPressEvent(event);
}

void BrushTool::pointerMoveEvent(PointerEvent* event)
{
    mInterpolator.pointerMoveEvent(event);
    if (handleQuickSizing(event)) {
        return;
    }

    if (event->buttons() & Qt::LeftButton && event->inputType() == mCurrentInputType)
    {
        mCurrentPressure = mInterpolator.getPressure();
        drawStroke();
        if (mSettings.stabilizerLevel() != mInterpolator.getStabilizerLevel())
        {
            mInterpolator.setStabilizerLevel(mSettings.stabilizerLevel());
        }
    }

    StrokeTool::pointerMoveEvent(event);
}

void BrushTool::pointerReleaseEvent(PointerEvent *event)
{
    mInterpolator.pointerReleaseEvent(event);
    if (handleQuickSizing(event)) {
        return;
    }

    if (event->inputType() != mCurrentInputType) return;

    Layer* layer = mEditor->layers()->currentLayer();
    mEditor->backup(typeName());

    qreal distance = QLineF(getCurrentPoint(), mMouseDownPoint).length();
    if (distance < 1)
    {
        paintAt(mMouseDownPoint);
    }
    else
    {
        drawStroke();
    }

    if (layer->type() == Layer::VECTOR) {
        paintVectorStroke(layer);
    }

    endStroke();

    StrokeTool::pointerReleaseEvent(event);
}

// draw a single paint dab at the given location
void BrushTool::paintAt(QPointF point)
{
    Layer* layer = mEditor->layers()->currentLayer();
    if (layer->type() == Layer::BITMAP)
    {
        StrokeParameters parameters;
        parameters.width = mSettings.width();
        parameters.feather = mSettings.feather();
        parameters.pressure = mCurrentPressure;
        parameters.opacity = mSettings.opacity() / 100.0;
        parameters.flow = mSettings.flow() / 100.0;
        parameters.spacing = mSettings.spacing() / 100.0;
        parameters.featherEnabled = mSettings.featherEnabled();
        applyTexture(parameters);

        const StrokeDab dab = StrokeEngine::dabAt(point, parameters, strokeStyle());
        mCurrentWidth = dab.width;
        mScribbleArea->drawDab(dab, mEditor->color()->frontColor());
    }
}

void BrushTool::drawStroke()
{
    StrokeTool::drawStroke();
    QList<QPointF> p = mInterpolator.interpolateStroke();

    Layer* layer = mEditor->layers()->currentLayer();

    if (layer->type() == Layer::BITMAP)
    {
        StrokeParameters parameters;
        parameters.width = mSettings.width();
        parameters.feather = mSettings.feather();
        parameters.pressure = mCurrentPressure;
        parameters.opacity = mSettings.opacity() / 100.0;
        parameters.flow = mSettings.flow() / 100.0;
        parameters.spacing = mSettings.spacing() / 100.0;
        parameters.featherEnabled = mSettings.featherEnabled();
        applyTexture(parameters);

        const QVector<StrokeDab> dabs = StrokeEngine::segmentDabs(mLastBrushPoint,
                                                                  getCurrentPoint(),
                                                                  parameters,
                                                                  strokeStyle());
        if (!dabs.isEmpty())
        {
            mCurrentWidth = dabs.first().width;
        }

        const QColor color = mEditor->color()->frontColor();
        for (const StrokeDab& dab : dabs)
        {
            mScribbleArea->drawDab(dab, color);
        }
    }
    else if (layer->type() == Layer::VECTOR)
    {
        qreal pressure = (mSettings.pressureEnabled()) ? mCurrentPressure : 1;
        qreal brushWidth = mSettings.width() * pressure;

        QPen pen(mEditor->color()->frontColor(),
                 brushWidth,
                 Qt::SolidLine,
                 Qt::RoundCap,
                 Qt::RoundJoin);

        if (p.size() == 4)
        {
            QPainterPath path(p[0]);
            path.cubicTo(p[1], p[2], p[3]);

            mScribbleArea->drawPath(path, pen, Qt::NoBrush, QPainter::CompositionMode_Source);
        }
    }
}

bool BrushTool::setTexturePath(const QString& path)
{
    const bool loaded = mTexture.load(path);

    QSettings settings(VIBE2D, VIBE2D);
    settings.beginGroup(typeName());
    settings.setValue("TexturePath", mTexture.path());
    settings.endGroup();

    emit texturePathChanged(mTexture.path());
    return loaded;
}

void BrushTool::applyTexture(StrokeParameters& parameters) const
{
    parameters.textureScale = mSettings.textureScale();
    parameters.textureStrength = mSettings.textureStrength();
    const bool active = mTexture.isValid() && strokeStyle().textureMode != TextureMode::Off;
    parameters.texture = active ? &mTexture : nullptr;
}

// This function uses the points from DrawStroke
// and turns them into vector lines.
void BrushTool::paintVectorStroke(Layer* layer)
{
    if (mStrokePoints.empty())
        return;

    if (layer->type() == Layer::VECTOR && mStrokePoints.size() > -1)
    {
        // Clear the temporary pixel path
        mScribbleArea->clearDrawingBuffer();
        qreal tol = mScribbleArea->getCurveSmoothing() / mEditor->view()->scaling();

        VectorStrokeParameters parameters;
        parameters.width = mSettings.width();
        parameters.feather = mSettings.feather();
        parameters.pressureEnabled = mSettings.pressureEnabled();
        parameters.invisible = mSettings.invisibilityEnabled();
        parameters.colorNumber = mEditor->color()->frontColorNumber();

        BezierCurve curve = StrokeEngine::bezierCurve(mStrokePoints, mStrokePressures, tol, parameters);
        addVectorStroke(layer, curve);
    }
}
