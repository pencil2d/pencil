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
#include "pentool.h"

#include <QPixmap>
#include <QSettings>

#include "vectorimage.h"
#include "layervector.h"
#include "strokeengine.h"
#include "colormanager.h"
#include "layermanager.h"
#include "viewmanager.h"
#include "undoredomanager.h"
#include "selectionmanager.h"
#include "editor.h"
#include "scribblearea.h"
#include "blitrect.h"
#include "pointerevent.h"


PenTool::PenTool(QObject* parent) : StrokeTool(parent)
{
}

void PenTool::loadSettings()
{
    StrokeTool::loadSettings();

    QSettings pencilSettings(VIBE2D, VIBE2D);

    mPropertyUsed[StrokeToolProperties::WIDTH_VALUE] = { Layer::BITMAP, Layer::VECTOR };
    mPropertyUsed[StrokeToolProperties::PRESSURE_ENABLED] = { Layer::BITMAP, Layer::VECTOR };
    mPropertyUsed[StrokeToolProperties::ANTI_ALIASING_ENABLED] = { Layer::BITMAP };
    mPropertyUsed[StrokeToolProperties::STABILIZATION_VALUE] = { Layer::BITMAP, Layer::VECTOR };
    mPropertyUsed[StrokeToolProperties::TIP_TYPE] = { Layer::BITMAP };
    mPropertyUsed[StrokeToolProperties::OPACITY_VALUE] = { Layer::BITMAP };
    mPropertyUsed[StrokeToolProperties::FLOW_VALUE] = { Layer::BITMAP };
    mPropertyUsed[StrokeToolProperties::SPACING_VALUE] = { Layer::BITMAP };
    mPropertyUsed[StrokeToolProperties::PRESSURE_OPACITY_ENABLED] = { Layer::BITMAP };
    mPropertyUsed[StrokeToolProperties::ALWAYS_FEATHER_ENABLED] = { Layer::BITMAP };
    mPropertyUsed[StrokeToolProperties::COMPOSITION_MODE] = { Layer::BITMAP };

    QHash<int, PropertyInfo> info;

    info[StrokeToolProperties::WIDTH_VALUE] = { WIDTH_MIN, WIDTH_MAX, 12.0 };
    info[StrokeToolProperties::PRESSURE_ENABLED] = true;
    info[StrokeToolProperties::ANTI_ALIASING_ENABLED] = true;
    info[StrokeToolProperties::STABILIZATION_VALUE] = { StabilizationLevel::NONE, StabilizationLevel::STRONG, StabilizationLevel::STRONG };
    info[StrokeToolProperties::TIP_TYPE] = PropertyInfo(0, 1, 0);
    info[StrokeToolProperties::PRESSURE_OPACITY_ENABLED] = false;
    info[StrokeToolProperties::ALWAYS_FEATHER_ENABLED] = false;
    info[StrokeToolProperties::COMPOSITION_MODE] = PropertyInfo(0, 1, 0);
    info[StrokeToolProperties::OPACITY_VALUE] = { 1.0, 100.0, 100.0 };
    info[StrokeToolProperties::FLOW_VALUE] = { 1.0, 100.0, 100.0 };
    info[StrokeToolProperties::SPACING_VALUE] = { 1.0, 100.0, 12.5 };

    toolProperties().insertProperties(info);
    toolProperties().loadFrom(typeName(), pencilSettings);

    if (toolProperties().requireMigration(pencilSettings, ToolProperties::VERSION_1)) {
        toolProperties().setBaseValue(StrokeToolProperties::WIDTH_VALUE, pencilSettings.value("penWidth", 12.0).toReal());
        toolProperties().setBaseValue(StrokeToolProperties::PRESSURE_ENABLED, pencilSettings.value("penPressure", true).toBool());
        toolProperties().setBaseValue(StrokeToolProperties::ANTI_ALIASING_ENABLED, pencilSettings.value("penAA", true).toBool());
        toolProperties().setBaseValue(StrokeToolProperties::STABILIZATION_VALUE, pencilSettings.value("penLineStablization", StabilizationLevel::STRONG).toInt());

        pencilSettings.remove("penWidth");
        pencilSettings.remove("penPressure");
        pencilSettings.remove("penAA");
        pencilSettings.remove("penLineStablization");
    }

    mQuickSizingProperties.insert(Qt::ShiftModifier, StrokeToolProperties::WIDTH_VALUE);
}

QCursor PenTool::cursor()
{
    if (mEditor->preference()->isOn(SETTING::TOOL_CURSOR))
    {
        return QCursor(QPixmap(":icons/general/cursor-pen.svg"), 5, 14);
    }
    return QCursor(QPixmap(":icons/general/cross.png"), 10, 10);
}

void PenTool::pointerPressEvent(PointerEvent *event)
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

void PenTool::pointerMoveEvent(PointerEvent* event)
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

void PenTool::pointerReleaseEvent(PointerEvent *event)
{
    mInterpolator.pointerReleaseEvent(event);
    if (handleQuickSizing(event)) {
        return;
    }

    if (event->inputType() != mCurrentInputType) return;

    mEditor->backup(typeName());

    Layer* layer = mEditor->layers()->currentLayer();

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
void PenTool::paintAt(QPointF point)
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

        const StrokeDab dab = StrokeEngine::dabAt(point, parameters, strokeStyle());
        mCurrentWidth = dab.width;
        mScribbleArea->drawDab(dab, mEditor->color()->frontColor());
    }
}

void PenTool::drawStroke()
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
        qreal pressure = (mSettings.pressureEnabled()) ? mCurrentPressure : 1.0;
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

void PenTool::paintVectorStroke(Layer* layer)
{
    if (mStrokePoints.empty())
        return;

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
