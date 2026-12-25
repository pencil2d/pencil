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

#include "strokeengine.h"

#include <QLineF>

#include "strokeprofile.h"
#include "toolproperties.h"

StrokeStyle StrokeStyle::pen(bool antialiasing)
{
    StrokeStyle style;
    style.tip = Tip::SOLID;
    style.antialiasing = antialiasing;
    style.pressureAffectsSize = true;
    style.pressureAffectsFlow = false;
    style.alwaysFeather = false;
    style.compositionMode = QPainter::CompositionMode_Source;
    return style;
}

StrokeStyle StrokeStyle::brush()
{
    StrokeStyle style;
    style.tip = Tip::SOFT;
    style.antialiasing = false;
    style.pressureAffectsSize = true;
    style.pressureAffectsFlow = true;
    // Legacy Brush mapped pressure to half of the dab alpha.
    style.pressureFlowScale = 0.5;
    style.alwaysFeather = true;
    style.compositionMode = QPainter::CompositionMode_SourceOver;
    return style;
}

StrokeStyle StrokeEngine::styleFor(const StrokeProfile& profile, const StrokeToolProperties& properties)
{
    StrokeStyle style = profile.style;

    if (profile.tipFromSettings)
        style.tip = properties.tipType() == 1 ? StrokeStyle::Tip::SOFT : StrokeStyle::Tip::SOLID;
    if (profile.antialiasingFromSettings)
        style.antialiasing = properties.AntiAliasingEnabled();
    if (profile.pressureSizeFromSettings)
        style.pressureAffectsSize = properties.pressureEnabled();
    if (profile.pressureOpacityFromSettings)
        style.pressureAffectsFlow = properties.pressureOpacityEnabled();
    if (profile.spacingPressureFromSettings)
        style.pressureAffectsSpacing = properties.spacingPressureEnabled();
    if (profile.alwaysFeatherFromSettings)
        style.alwaysFeather = properties.alwaysFeatherEnabled();
    if (profile.compositionFromSettings)
    {
        style.compositionMode = properties.compositionMode() == 1
                ? QPainter::CompositionMode_SourceOver
                : QPainter::CompositionMode_Source;
    }
    if (profile.textureFromSettings)
    {
        switch (properties.textureMode())
        {
        case 1:  style.textureMode = TextureMode::Stamp; break;
        case 2:  style.textureMode = TextureMode::Pattern; break;
        default: style.textureMode = TextureMode::Off; break;
        }
    }

    return style;
}

StrokeDab StrokeEngine::dabAt(QPointF point, const StrokeParameters& parameters, const StrokeStyle& style)
{
    const qreal pressure = qBound(0.0, parameters.pressure, 1.0);
    const qreal sizeFactor = style.pressureAffectsSize ? pressure : 1.0;
    const qreal flowFactor = style.pressureAffectsFlow ? pressure * style.pressureFlowScale : 1.0;

    StrokeDab dab;
    dab.point = point;
    dab.width = parameters.width * sizeFactor;
    dab.flow = qBound(0.0, parameters.flow * flowFactor, 1.0);
    dab.opacity = qBound(0.0, parameters.opacity, 1.0);
    dab.feather = parameters.feather;
    dab.useFeather = style.alwaysFeather || (style.tip == StrokeStyle::Tip::SOFT && parameters.featherEnabled);
    dab.antialiasing = style.antialiasing;
    dab.compositionMode = style.compositionMode;
    dab.textureMode = style.textureMode;
    dab.textureScale = parameters.textureScale;
    dab.textureStrength = parameters.textureStrength;
    dab.texture = parameters.texture;
    return dab;
}

QVector<StrokeDab> StrokeEngine::segmentDabs(QPointF& anchor,
                                             QPointF currentPoint,
                                             const StrokeParameters& parameters,
                                             const StrokeStyle& style)
{
    QVector<StrokeDab> dabs;

    const StrokeDab firstDab = dabAt(anchor, parameters, style);
    qreal spacing = qMax(0.01, parameters.spacing);
    if (style.pressureAffectsSpacing)
    {
        spacing *= qBound(0.1, parameters.pressure, 1.0);
    }
    // The 0.25 px floor matches the legacy step floor and avoids runaway dabs.
    const qreal dabStep = qMax(0.25, spacing * firstDab.width);

    const qreal distance = QLineF(currentPoint, anchor).length();
    if (distance <= 0.0)
    {
        return dabs;
    }
    const int steps = qRound(distance / dabStep);

    for (int i = 0; i < steps; i++)
    {
        const QPointF point = anchor + (i + 1) * dabStep * (currentPoint - anchor) / distance;
        dabs.append(dabAt(point, parameters, style));
        if (i == (steps - 1))
        {
            anchor = currentPoint;
        }
    }

    return dabs;
}

BezierCurve StrokeEngine::bezierCurve(const QList<QPointF>& points,
                                      const QList<qreal>& pressures,
                                      qreal tolerance,
                                      const VectorStrokeParameters& parameters)
{
    BezierCurve curve(points, pressures, tolerance);
    curve.setWidth(parameters.width);
    curve.setFeather(parameters.feather);
    curve.setFilled(false);
    curve.setInvisibility(parameters.invisible);
    curve.setVariableWidth(parameters.pressureEnabled);
    curve.setColorNumber(parameters.colorNumber);
    return curve;
}

qreal StrokeEngine::accumulateFlow(qreal mask, qreal coverage, qreal flow)
{
    const qreal add = qBound(0.0, coverage, 1.0) * qBound(0.0, flow, 1.0);
    return qBound(0.0, mask + add * (1.0 - mask), 1.0);
}

qreal StrokeEngine::incrementalAlpha(qreal oldAlpha, qreal newAlpha)
{
    const qreal a0 = qBound(0.0, oldAlpha, 1.0);
    const qreal a1 = qBound(0.0, newAlpha, 1.0);
    if (a1 <= a0 || a0 >= 1.0)
    {
        return 0.0;
    }
    return (a1 - a0) / (1.0 - a0);
}
