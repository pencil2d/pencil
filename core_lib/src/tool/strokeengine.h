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

#ifndef STROKEENGINE_H
#define STROKEENGINE_H

#include <QList>
#include <QPainter>
#include <QPointF>
#include <QVector>

#include "beziercurve.h"

class BrushTexture;

/// How an image texture modulates the dabs of a stroke.
enum class TextureMode
{
    Off,     ///< No texture: the regular solid or feathered dab is used.
    Stamp,   ///< The texture is the shape of each dab (tinted with the stroke color).
    Pattern  ///< The dab is masked by a texture anchored to the canvas (paper grain).
};

/// Describes how a stroke tool turns pointer input into dabs.
///
/// The values encode the exact behavior of the existing Pen and Brush tools.
/// New tools should be added as new factories instead of branching on the
/// tool type inside the engine.
struct StrokeStyle
{
    enum class Tip
    {
        SOLID,
        SOFT
    };

    Tip tip = Tip::SOLID;
    bool antialiasing = true;

    /// Texture mode resolved from the tool settings. Off for every tool but the brush.
    TextureMode textureMode = TextureMode::Off;

    /// Pressure is routed independently to the dab size and to the dab flow.
    bool pressureAffectsSize = false;
    bool pressureAffectsFlow = false;
    /// When true, the dab spacing is scaled by the pressure (higher pressure = wider spacing).
    bool pressureAffectsSpacing = false;
    /// Legacy tools mapped pressure to half of the flow (0.5). New profiles use 1.0.
    qreal pressureFlowScale = 1.0;

    bool alwaysFeather = false;
    QPainter::CompositionMode compositionMode = QPainter::CompositionMode_Source;

    static StrokeStyle pen(bool antialiasing);
    static StrokeStyle brush();
};

/// Values resolved from the tool settings for a single dab/segment.
struct StrokeParameters
{
    qreal width = 1.0;
    qreal feather = 0.0;
    qreal pressure = 1.0;

    /// Stroke-level ceiling (0..1). The accumulated paint of one stroke never
    /// exceeds this value.
    qreal opacity = 1.0;

    /// Paint load deposited by each dab (0..1). Overlapping dabs accumulate
    /// towards the opacity ceiling.
    qreal flow = 1.0;

    /// Distance between dabs as a fraction of the effective dab width.
    /// 0.125 reproduces the legacy fixed stepping.
    qreal spacing = 0.125;

    /// Whether the profile's feather toggle is on. Only consulted for soft tips
    /// whose profile style does not already force feathering (alwaysFeather).
    /// Defaults to false so existing callers keep their previous behavior.
    bool featherEnabled = false;

    /// Texture scale in percent. Stamp: size of the tip relative to the dab width.
    /// Pattern: size of the texture tile relative to the image's native size.
    qreal textureScale = 100.0;

    /// Texture strength in percent (0 = no effect, 100 = full texture).
    qreal textureStrength = 100.0;

    /// Texture to apply. Null means no texture, even if the style asks for one.
    /// Not owned: the caller must keep it alive while the dabs are drawn.
    const BrushTexture* texture = nullptr;
};

/// A single paint dab produced by the engine.
struct StrokeDab
{
    QPointF point;
    qreal width = 0.0;
    /// Paint load deposited by this dab (flow modulated by pressure).
    qreal flow = 1.0;
    /// Stroke-level opacity ceiling (does not depend on pressure).
    qreal opacity = 1.0;
    qreal feather = 0.0;
    bool useFeather = false;
    bool antialiasing = false;
    QPainter::CompositionMode compositionMode = QPainter::CompositionMode_SourceOver;

    TextureMode textureMode = TextureMode::Off;
    qreal textureScale = 100.0;     ///< Percent, see StrokeParameters::textureScale
    qreal textureStrength = 100.0;  ///< Percent, see StrokeParameters::textureStrength
    const BrushTexture* texture = nullptr;
};

/// Values needed to build the vector representation of a stroke.
struct VectorStrokeParameters
{
    qreal width = 0.0;
    qreal feather = 0.0;
    bool pressureEnabled = false;
    bool invisible = false;
    int colorNumber = 0;
};

struct StrokeProfile;
struct StrokeToolProperties;

class StrokeEngine
{
public:
    /// Resolves the style of a stroke from a profile and the tool's properties.
    static StrokeStyle styleFor(const StrokeProfile& profile, const StrokeToolProperties& properties);

    /// Builds the dab for a single click (distance < 1).
    static StrokeDab dabAt(QPointF point, const StrokeParameters& parameters, const StrokeStyle& style);

    /// Builds the dabs needed to cover the segment from anchor to currentPoint.
    /// The anchor is advanced to currentPoint only when at least one dab is produced.
    static QVector<StrokeDab> segmentDabs(QPointF& anchor,
                                          QPointF currentPoint,
                                          const StrokeParameters& parameters,
                                          const StrokeStyle& style);

    /// Builds the vector curve for a stroke using the given parameters.
    static BezierCurve bezierCurve(const QList<QPointF>& points,
                                   const QList<qreal>& pressures,
                                   qreal tolerance,
                                   const VectorStrokeParameters& parameters);

    /// Accumulates a dab coverage into a stroke mask:
    /// mask_new = mask + coverage * flow * (1 - mask).
    static qreal accumulateFlow(qreal mask, qreal coverage, qreal flow);

    /// Incremental SourceOver alpha that raises an existing overlay alpha from
    /// oldAlpha to newAlpha without exceeding the new value.
    static qreal incrementalAlpha(qreal oldAlpha, qreal newAlpha);
};

#endif // STROKEENGINE_H
