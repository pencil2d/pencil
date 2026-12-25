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

#include "catch.hpp"

#include <QColor>
#include <QImage>
#include <QPointF>
#include <QRect>

#include "bitmapimage.h"
#include "scribblearea.h"
#include "strokeengine.h"
#include "strokeprofile.h"
#include "tile.h"
#include "tiledbuffer.h"
#include "toolproperties.h"

namespace
{
StrokeToolProperties propertiesFor(const StrokeProfile& profile)
{
    StrokeToolProperties properties;
    properties.toolProperties().insertProperties(profile.propertyInfo);
    return properties;
}

StrokeStyle styleFor(const StrokeProfile& profile, StrokeToolProperties& properties)
{
    return StrokeEngine::styleFor(profile, properties);
}

StrokeParameters parametersFor(qreal width, qreal pressure)
{
    StrokeParameters parameters;
    parameters.width = width;
    parameters.pressure = pressure;
    return parameters;
}

QRgb tileCenterColor(const TiledBuffer& buffer)
{
    const auto tiles = buffer.tiles();
    REQUIRE(!tiles.isEmpty());
    const Tile* tile = tiles.begin().value();
    REQUIRE(tile != nullptr);
    const QImage image = tile->pixmap().toImage();
    const QPoint local = QPoint(32, 32) - tile->pos();
    return image.pixel(local);
}
}

TEST_CASE("Legacy Pen pressure behavior is documented", "[LegacyBehavior]")
{
    const StrokeProfile& profile = StrokeProfiles::pen();
    StrokeToolProperties properties = propertiesFor(profile);
    const StrokeStyle style = styleFor(profile, properties);

    REQUIRE(style.pressureAffectsSize == true);
    REQUIRE(style.pressureAffectsFlow == false);
    REQUIRE(style.compositionMode == QPainter::CompositionMode_Source);

    SECTION("Pressure 0..1 scales dab width and never changes opacity")
    {
        StrokeParameters parameters = parametersFor(20.0, 0.0);
        parameters.opacity = 0.6;
        parameters.flow = 0.8;
        const StrokeDab zero = StrokeEngine::dabAt(QPointF(0, 0), parameters, style);
        REQUIRE(zero.width == Approx(0.0));
        REQUIRE(zero.flow == Approx(0.8));
        REQUIRE(zero.opacity == Approx(0.6));

        parameters.pressure = 0.5;
        const StrokeDab half = StrokeEngine::dabAt(QPointF(0, 0), parameters, style);
        REQUIRE(half.width == Approx(10.0));
        REQUIRE(half.flow == Approx(0.8));
        REQUIRE(half.opacity == Approx(0.6));

        parameters.pressure = 1.0;
        const StrokeDab full = StrokeEngine::dabAt(QPointF(0, 0), parameters, style);
        REQUIRE(full.width == Approx(20.0));
        REQUIRE(full.flow == Approx(0.8));
        REQUIRE(full.opacity == Approx(0.6));
    }

    SECTION("Out-of-range pressure is clamped")
    {
        StrokeParameters parameters = parametersFor(20.0, -1.0);
        const StrokeDab low = StrokeEngine::dabAt(QPointF(0, 0), parameters, style);
        REQUIRE(low.width == Approx(0.0));

        parameters.pressure = 2.0;
        const StrokeDab high = StrokeEngine::dabAt(QPointF(0, 0), parameters, style);
        REQUIRE(high.width == Approx(20.0));
    }

    SECTION("Disabling pressure size leaves the width untouched")
    {
        properties.toolProperties().setBaseValue(StrokeToolProperties::PRESSURE_ENABLED, false);
        const StrokeStyle noPressure = styleFor(profile, properties);
        const StrokeDab dab = StrokeEngine::dabAt(QPointF(0, 0), parametersFor(20.0, 0.25), noPressure);
        REQUIRE(dab.width == Approx(20.0));
    }

    SECTION("Enabling pressure flow routes pressure to flow, not opacity")
    {
        properties.toolProperties().setBaseValue(StrokeToolProperties::PRESSURE_OPACITY_ENABLED, true);
        const StrokeStyle pressureFlow = styleFor(profile, properties);
        REQUIRE(pressureFlow.pressureAffectsFlow == true);

        StrokeParameters parameters = parametersFor(20.0, 0.5);
        parameters.opacity = 0.7;
        parameters.flow = 0.8;
        const StrokeDab dab = StrokeEngine::dabAt(QPointF(0, 0), parameters, pressureFlow);
        REQUIRE(dab.flow == Approx(0.4));
        REQUIRE(dab.opacity == Approx(0.7));
    }
}

TEST_CASE("Legacy Brush pressure behavior is documented", "[LegacyBehavior]")
{
    const StrokeProfile& profile = StrokeProfiles::brush();
    StrokeToolProperties properties = propertiesFor(profile);
    const StrokeStyle style = styleFor(profile, properties);

    REQUIRE(style.tip == StrokeStyle::Tip::SOFT);
    REQUIRE(style.alwaysFeather == true);
    REQUIRE(style.compositionMode == QPainter::CompositionMode_SourceOver);
    REQUIRE(style.pressureAffectsSize == true);
    REQUIRE(style.pressureAffectsFlow == true);

    // Current profile resolution leaves the default multiplier at 1.0. The
    // legacy factory still carries 0.5; this discrepancy is pre-existing and
    // is also reported by test_strokeengine.cpp.
    REQUIRE(StrokeStyle::brush().pressureFlowScale == Approx(0.5));
    REQUIRE(style.pressureFlowScale == Approx(1.0));

    SECTION("Pressure scales size and flow, opacity is independent")
    {
        StrokeParameters parameters = parametersFor(20.0, 0.5);
        parameters.opacity = 0.75;
        parameters.flow = 0.8;
        parameters.feather = 48.0;
        const StrokeDab dab = StrokeEngine::dabAt(QPointF(0, 0), parameters, style);
        REQUIRE(dab.width == Approx(10.0));
        REQUIRE(dab.flow == Approx(0.4));
        REQUIRE(dab.opacity == Approx(0.75));
        REQUIRE(dab.useFeather == true);
    }

    SECTION("Disabling pressure flow uses the base flow")
    {
        properties.toolProperties().setBaseValue(StrokeToolProperties::PRESSURE_OPACITY_ENABLED, false);
        const StrokeStyle noFlowPressure = styleFor(profile, properties);
        StrokeParameters parameters = parametersFor(20.0, 0.25);
        parameters.flow = 0.8;
        const StrokeDab dab = StrokeEngine::dabAt(QPointF(0, 0), parameters, noFlowPressure);
        REQUIRE(dab.width == Approx(5.0));
        REQUIRE(dab.flow == Approx(0.8));
    }
}

TEST_CASE("Legacy dab stepping, short strokes and direction changes", "[LegacyBehavior]")
{
    const StrokeStyle pen = StrokeStyle::pen(true);

    SECTION("Short segment below half a step emits no dabs and keeps the anchor")
    {
        QPointF anchor(0, 0);
        const QVector<StrokeDab> dabs = StrokeEngine::segmentDabs(anchor, QPointF(0.2, 0),
                                                                   parametersFor(4.0, 1.0), pen);
        REQUIRE(dabs.isEmpty());
        REQUIRE(anchor == QPointF(0, 0));
    }

    SECTION("Segment of exactly one step emits one dab at the endpoint")
    {
        QPointF anchor(0, 0);
        const QVector<StrokeDab> dabs = StrokeEngine::segmentDabs(anchor, QPointF(0.5, 0),
                                                                   parametersFor(4.0, 1.0), pen);
        REQUIRE(dabs.size() == 1);
        REQUIRE(dabs.first().point.x() == Approx(0.5));
        REQUIRE(anchor == QPointF(0.5, 0));
    }

    SECTION("Long segment emits evenly spaced dabs and ends at the target")
    {
        QPointF anchor(0, 0);
        const QVector<StrokeDab> dabs = StrokeEngine::segmentDabs(anchor, QPointF(20, 0),
                                                                   parametersFor(4.0, 1.0), pen);
        REQUIRE(dabs.size() == 40);
        REQUIRE(dabs.first().point.x() == Approx(0.5));
        REQUIRE(dabs.last().point.x() == Approx(20.0));
        REQUIRE(anchor == QPointF(20, 0));
    }

    SECTION("Spacing floor is 0.25 px and spacing is relative to dab width")
    {
        StrokeParameters parameters = parametersFor(4.0, 1.0);
        parameters.spacing = 0.0;
        QPointF anchor(0, 0);
        const QVector<StrokeDab> floorDabs = StrokeEngine::segmentDabs(anchor, QPointF(4, 0), parameters, pen);
        REQUIRE(floorDabs.size() == 16);
        REQUIRE(floorDabs.first().point.x() == Approx(0.25));

        parameters.spacing = 1.0;
        anchor = QPointF(0, 0);
        const QVector<StrokeDab> wideDabs = StrokeEngine::segmentDabs(anchor, QPointF(16, 0), parameters, pen);
        REQUIRE(wideDabs.size() == 4);
        REQUIRE(wideDabs.first().point.x() == Approx(4.0));
    }

    SECTION("Direction changes advance the anchor across segments")
    {
        QPointF anchor(0, 0);
        const QVector<StrokeDab> first = StrokeEngine::segmentDabs(anchor, QPointF(4, 0),
                                                                    parametersFor(4.0, 1.0), pen);
        REQUIRE(first.size() == 8);
        REQUIRE(anchor == QPointF(4, 0));

        const QVector<StrokeDab> second = StrokeEngine::segmentDabs(anchor, QPointF(4, 4),
                                                                     parametersFor(4.0, 1.0), pen);
        REQUIRE(second.size() == 8);
        REQUIRE(second.first().point.x() == Approx(4.0));
        REQUIRE(second.first().point.y() == Approx(0.5));
        REQUIRE(second.last().point == QPointF(4, 4));
        REQUIRE(anchor == QPointF(4, 4));

        const QVector<StrokeDab> third = StrokeEngine::segmentDabs(anchor, QPointF(0, 4),
                                                                    parametersFor(4.0, 1.0), pen);
        REQUIRE(third.size() == 8);
        REQUIRE(third.first().point.x() == Approx(3.5));
        REQUIRE(third.last().point == QPointF(0, 4));
    }

    SECTION("A single segment applies one pressure value to every dab")
    {
        StrokeParameters parameters = parametersFor(20.0, 0.5);
        QPointF anchor(0, 0);
        const QVector<StrokeDab> dabs = StrokeEngine::segmentDabs(anchor, QPointF(10, 0), parameters, pen);
        REQUIRE(!dabs.isEmpty());
        for (const StrokeDab& dab : dabs)
        {
            REQUIRE(dab.width == Approx(10.0));
        }
    }
}

TEST_CASE("Legacy TiledBuffer overlap and composition semantics", "[LegacyBehavior]")
{
    const QColor halfRed(255, 0, 0, 128);
    const QBrush brush(halfRed, Qt::SolidPattern);
    const QPointF center(32, 32);

    SECTION("Source mode replaces the previous dab in the buffer")
    {
        TiledBuffer buffer;
        buffer.drawBrush(center, 10.0, Qt::NoPen, brush, QPainter::CompositionMode_Source, false);
        const int firstAlpha = qAlpha(tileCenterColor(buffer));
        REQUIRE(firstAlpha == Approx(128).margin(2));

        buffer.drawBrush(center, 10.0, Qt::NoPen, brush, QPainter::CompositionMode_Source, false);
        const int secondAlpha = qAlpha(tileCenterColor(buffer));
        REQUIRE(secondAlpha == firstAlpha);
    }

    SECTION("SourceOver mode accumulates overlapping dabs in the buffer")
    {
        TiledBuffer buffer;
        buffer.drawBrush(center, 10.0, Qt::NoPen, brush, QPainter::CompositionMode_SourceOver, false);
        const int firstAlpha = qAlpha(tileCenterColor(buffer));
        REQUIRE(firstAlpha == Approx(128).margin(2));

        buffer.drawBrush(center, 10.0, Qt::NoPen, brush, QPainter::CompositionMode_SourceOver, false);
        const int secondAlpha = qAlpha(tileCenterColor(buffer));
        REQUIRE(secondAlpha > firstAlpha);
        REQUIRE(secondAlpha == Approx(192).margin(3));
    }

    SECTION("clear removes every tile and resets bounds")
    {
        TiledBuffer buffer;
        buffer.drawBrush(center, 10.0, Qt::NoPen, brush, QPainter::CompositionMode_SourceOver, false);
        REQUIRE(buffer.isValid());
        REQUIRE(!buffer.bounds().isEmpty());

        buffer.clear();
        REQUIRE_FALSE(buffer.isValid());
        REQUIRE(buffer.bounds().isEmpty());
    }
}

TEST_CASE("Legacy ScribbleArea::drawDab applies opacity times flow", "[LegacyBehavior]")
{
    ScribbleArea area(nullptr);

    SECTION("Solid dab alpha is opacity * flow")
    {
        StrokeDab dab;
        dab.point = QPointF(32, 32);
        dab.width = 10.0;
        dab.opacity = 0.5;
        dab.flow = 0.5;
        dab.useFeather = false;
        dab.antialiasing = false;
        dab.compositionMode = QPainter::CompositionMode_SourceOver;

        area.drawDab(dab, QColor(0, 0, 255, 255));
        const int alpha = qAlpha(tileCenterColor(area.mTiledBuffer));
        REQUIRE(alpha == Approx(64).margin(2));
    }

    SECTION("Feathered dab uses the radial gradient and fades to transparent")
    {
        StrokeDab dab;
        dab.point = QPointF(32, 32);
        dab.width = 20.0;
        dab.opacity = 1.0;
        dab.flow = 1.0;
        dab.feather = 50.0;
        dab.useFeather = true;
        dab.antialiasing = false;
        dab.compositionMode = QPainter::CompositionMode_SourceOver;

        area.drawDab(dab, QColor(0, 0, 0, 255));
        const auto tiles = area.mTiledBuffer.tiles();
        REQUIRE(!tiles.isEmpty());
        const Tile* tile = tiles.begin().value();
        const QImage image = tile->pixmap().toImage();

        const int centerAlpha = qAlpha(image.pixel(QPoint(32, 32) - tile->pos()));
        const int farAlpha = qAlpha(image.pixel(QPoint(52, 52) - tile->pos()));
        REQUIRE(centerAlpha > 100);
        REQUIRE(centerAlpha < 140);
        REQUIRE(farAlpha == 0);
    }
}

TEST_CASE("Legacy buffer commit uses SourceOver for paint and DestinationOut for eraser", "[LegacyBehavior]")
{
    const QColor halfRed(255, 0, 0, 128);
    const QBrush brush(halfRed, Qt::SolidPattern);

    SECTION("SourceOver paint is blended over the destination bitmap")
    {
        BitmapImage target(QRect(0, 0, 64, 64), QColor(0, 0, 255, 255));
        TiledBuffer buffer;
        buffer.drawBrush(QPointF(32, 32), 10.0, Qt::NoPen, brush, QPainter::CompositionMode_SourceOver, false);

        target.paste(&buffer, QPainter::CompositionMode_SourceOver);
        const QColor result = target.image()->pixelColor(32, 32);
        REQUIRE(result.alpha() == 255);
        REQUIRE(result.red() > 100);
        REQUIRE(result.blue() > 100);
    }

    SECTION("DestinationOut removes destination alpha where the eraser buffer is opaque")
    {
        BitmapImage target(QRect(0, 0, 64, 64), QColor(0, 0, 255, 255));
        TiledBuffer buffer;
        buffer.drawBrush(QPointF(32, 32), 10.0, Qt::NoPen,
                         QBrush(QColor(255, 255, 255, 255), Qt::SolidPattern),
                         QPainter::CompositionMode_SourceOver, false);

        target.paste(&buffer, QPainter::CompositionMode_DestinationOut);
        REQUIRE(target.image()->pixelColor(32, 32).alpha() == 0);
        REQUIRE(target.image()->pixelColor(0, 0).alpha() == 255);
    }
}
