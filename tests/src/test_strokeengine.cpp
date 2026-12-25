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
#include "strokeengine.h"
#include "strokeprofile.h"

namespace
{
StrokeParameters penParameters(qreal width, qreal pressure)
{
    StrokeParameters parameters;
    parameters.width = width;
    parameters.pressure = pressure;
    return parameters;
}

StrokeStyle withoutPressure(const StrokeStyle& style)
{
    StrokeStyle result = style;
    result.pressureAffectsSize = false;
    result.pressureAffectsFlow = false;
    return result;
}

StrokeToolProperties propertiesFor(const StrokeProfile& profile)
{
    StrokeToolProperties properties;
    properties.toolProperties().insertProperties(profile.propertyInfo);
    return properties;
}
}

TEST_CASE("StrokeEngine style definitions preserve Pen and Brush behavior", "[StrokeEngine]")
{
    const StrokeStyle pen = StrokeStyle::pen(true);
    REQUIRE(pen.tip == StrokeStyle::Tip::SOLID);
    REQUIRE(pen.antialiasing == true);
    REQUIRE(pen.pressureAffectsSize == true);
    REQUIRE(pen.pressureAffectsFlow == false);
    REQUIRE(pen.alwaysFeather == false);
    REQUIRE(pen.compositionMode == QPainter::CompositionMode_Source);

    const StrokeStyle penNoAA = StrokeStyle::pen(false);
    REQUIRE(penNoAA.antialiasing == false);

    const StrokeStyle brush = StrokeStyle::brush();
    REQUIRE(brush.tip == StrokeStyle::Tip::SOFT);
    REQUIRE(brush.antialiasing == false);
    REQUIRE(brush.pressureAffectsSize == true);
    REQUIRE(brush.pressureAffectsFlow == true);
    REQUIRE(brush.pressureFlowScale == Approx(0.5));
    REQUIRE(brush.alwaysFeather == true);
    REQUIRE(brush.compositionMode == QPainter::CompositionMode_SourceOver);
}

TEST_CASE("StrokeEngine::dabAt reproduces Pen dabs", "[StrokeEngine]")
{
    const StrokeStyle style = StrokeStyle::pen(true);
    const StrokeDab dab = StrokeEngine::dabAt(QPointF(3, 4), penParameters(20, 0.5), style);

    REQUIRE(dab.point == QPointF(3, 4));
    REQUIRE(dab.width == Approx(10.0));
    REQUIRE(dab.flow == Approx(1.0));
    REQUIRE(dab.opacity == Approx(1.0));
    REQUIRE(dab.useFeather == false);
    REQUIRE(dab.antialiasing == true);
    REQUIRE(dab.compositionMode == QPainter::CompositionMode_Source);

    SECTION("pressure disabled ignores pressure") {
        const StrokeDab noPressure = StrokeEngine::dabAt(QPointF(0, 0), penParameters(20, 0.5),
                                                         withoutPressure(style));
        REQUIRE(noPressure.width == Approx(20.0));
        REQUIRE(noPressure.flow == Approx(1.0));
        REQUIRE(noPressure.opacity == Approx(1.0));
    }

    SECTION("antialiasing comes from the style") {
        const StrokeDab noAA = StrokeEngine::dabAt(QPointF(0, 0), penParameters(20, 1.0), StrokeStyle::pen(false));
        REQUIRE(noAA.antialiasing == false);
    }
}

TEST_CASE("StrokeEngine::dabAt reproduces Brush dabs", "[StrokeEngine]")
{
    const StrokeStyle style = StrokeStyle::brush();

    StrokeParameters parameters = penParameters(20, 0.5);
    parameters.feather = 48;
    const StrokeDab dab = StrokeEngine::dabAt(QPointF(3, 4), parameters, style);

    REQUIRE(dab.width == Approx(10.0));
    REQUIRE(dab.flow == Approx(0.25));
    REQUIRE(dab.opacity == Approx(1.0));
    REQUIRE(dab.feather == Approx(48.0));
    REQUIRE(dab.useFeather == true);
    REQUIRE(dab.antialiasing == false);
    REQUIRE(dab.compositionMode == QPainter::CompositionMode_SourceOver);

    SECTION("pressure disabled uses full width and flow") {
        const StrokeDab full = StrokeEngine::dabAt(QPointF(0, 0), penParameters(20, 0.5),
                                                   withoutPressure(style));
        REQUIRE(full.width == Approx(20.0));
        REQUIRE(full.flow == Approx(1.0));
        REQUIRE(full.opacity == Approx(1.0));
    }
}

TEST_CASE("StrokeEngine separates pressure from size, flow and stroke opacity", "[StrokeEngine]")
{
    SECTION("Pressure can drive size and flow independently") {
        StrokeParameters parameters = penParameters(20, 0.5);
        parameters.opacity = 0.6;
        parameters.flow = 0.4;

        StrokeStyle style = StrokeStyle::brush();
        style.pressureAffectsSize = true;
        style.pressureAffectsFlow = false;
        const StrokeDab sizeOnly = StrokeEngine::dabAt(QPointF(0, 0), parameters, style);
        REQUIRE(sizeOnly.width == Approx(10.0));
        REQUIRE(sizeOnly.flow == Approx(0.4));
        REQUIRE(sizeOnly.opacity == Approx(0.6));

        style.pressureAffectsSize = false;
        style.pressureAffectsFlow = true;
        style.pressureFlowScale = 1.0;
        const StrokeDab flowOnly = StrokeEngine::dabAt(QPointF(0, 0), parameters, style);
        REQUIRE(flowOnly.width == Approx(20.0));
        REQUIRE(flowOnly.flow == Approx(0.2));
        REQUIRE(flowOnly.opacity == Approx(0.6));
    }

    SECTION("Stroke opacity is not modulated by pressure") {
        StrokeParameters parameters = penParameters(20, 0.25);
        parameters.opacity = 0.75;
        parameters.flow = 1.0;

        const StrokeDab dab = StrokeEngine::dabAt(QPointF(0, 0), parameters, StrokeStyle::pen(true));
        REQUIRE(dab.width == Approx(5.0));
        REQUIRE(dab.flow == Approx(1.0));
        REQUIRE(dab.opacity == Approx(0.75));
    }

    SECTION("Opacity and flow are clamped to the unit range") {
        StrokeParameters parameters = penParameters(20, 1.0);
        parameters.opacity = 1.5;
        parameters.flow = 2.0;

        const StrokeDab dab = StrokeEngine::dabAt(QPointF(0, 0), parameters, StrokeStyle::pen(true));
        REQUIRE(dab.opacity == Approx(1.0));
        REQUIRE(dab.flow == Approx(1.0));

        parameters.opacity = -0.5;
        parameters.flow = -1.0;
        const StrokeDab clamped = StrokeEngine::dabAt(QPointF(0, 0), parameters, StrokeStyle::pen(true));
        REQUIRE(clamped.opacity == Approx(0.0));
        REQUIRE(clamped.flow == Approx(0.0));
    }
}

TEST_CASE("StrokeEngine::segmentDabs reproduces the dab stepping", "[StrokeEngine]")
{
    SECTION("Pen") {
        QPointF anchor(0, 0);
        const QVector<StrokeDab> dabs = StrokeEngine::segmentDabs(anchor, QPointF(10, 0),
                                                                  penParameters(4, 1.0),
                                                                  StrokeStyle::pen(true));

        // width = 4, step = 0.125 * 4 = 0.5, distance = 10, steps = 20.
        REQUIRE(dabs.size() == 20);
        REQUIRE(dabs.first().point.x() == Approx(0.5));
        REQUIRE(dabs.first().point.y() == Approx(0.0));
        REQUIRE(dabs[1].point.x() - dabs[0].point.x() == Approx(0.5));
        REQUIRE(dabs.last().point.x() == Approx(10.0));
        REQUIRE(anchor == QPointF(10, 0));
    }

    SECTION("Brush") {
        QPointF anchor(0, 0);
        const QVector<StrokeDab> dabs = StrokeEngine::segmentDabs(anchor, QPointF(10, 0),
                                                                  penParameters(20, 0.5),
                                                                  StrokeStyle::brush());

        // width = 10, step = 1.25, distance = 10, steps = 8.
        REQUIRE(dabs.size() == 8);
        REQUIRE(dabs.first().width == Approx(10.0));
        REQUIRE(dabs.first().flow == Approx(0.25));
        REQUIRE(dabs.first().opacity == Approx(1.0));
        REQUIRE(dabs.first().point.x() == Approx(1.25));
        REQUIRE(dabs[1].point.x() - dabs[0].point.x() == Approx(1.25));
        REQUIRE(dabs.last().point.x() == Approx(10.0));
        REQUIRE(anchor == QPointF(10, 0));
    }

    SECTION("Spacing controls the distance between dabs") {
        QPointF anchor(0, 0);
        StrokeParameters parameters = penParameters(20, 1.0);
        parameters.spacing = 0.25;

        const QVector<StrokeDab> dabs = StrokeEngine::segmentDabs(anchor, QPointF(20, 0),
                                                                  parameters,
                                                                  StrokeStyle::pen(true));
        // width = 20, step = 5, distance = 20, steps = 4.
        REQUIRE(dabs.size() == 4);
        REQUIRE(dabs.first().point.x() == Approx(5.0));
        REQUIRE(dabs[1].point.x() - dabs[0].point.x() == Approx(5.0));
        REQUIRE(dabs.last().point.x() == Approx(20.0));
        REQUIRE(anchor == QPointF(20, 0));
    }

    SECTION("Zero length segment produces no dabs and keeps the anchor") {
        QPointF anchor(7, 7);
        const QVector<StrokeDab> dabs = StrokeEngine::segmentDabs(anchor, QPointF(7, 7),
                                                                  penParameters(4, 1.0),
                                                                  StrokeStyle::pen(true));
        REQUIRE(dabs.isEmpty());
        REQUIRE(anchor == QPointF(7, 7));
    }
}

TEST_CASE("StrokeEngine helpers accumulate flow and compute incremental alpha", "[StrokeEngine]")
{
    SECTION("Flow accumulation approaches one without overshooting") {
        REQUIRE(StrokeEngine::accumulateFlow(0.0, 0.5, 0.5) == Approx(0.25));
        REQUIRE(StrokeEngine::accumulateFlow(0.25, 1.0, 0.5) == Approx(0.625));
        REQUIRE(StrokeEngine::accumulateFlow(0.5, 0.0, 1.0) == Approx(0.5));
        REQUIRE(StrokeEngine::accumulateFlow(0.5, 1.0, 0.0) == Approx(0.5));
        REQUIRE(StrokeEngine::accumulateFlow(0.0, 2.0, 2.0) == Approx(1.0));
        REQUIRE(StrokeEngine::accumulateFlow(0.7, -1.0, 0.5) == Approx(0.7));
    }

    SECTION("Incremental alpha raises overlay alpha to the new value") {
        REQUIRE(StrokeEngine::incrementalAlpha(0.2, 0.5) == Approx(0.375));
        REQUIRE(StrokeEngine::incrementalAlpha(0.0, 0.5) == Approx(0.5));
        REQUIRE(StrokeEngine::incrementalAlpha(0.5, 0.5) == Approx(0.0));
        REQUIRE(StrokeEngine::incrementalAlpha(0.6, 0.4) == Approx(0.0));
        REQUIRE(StrokeEngine::incrementalAlpha(1.0, 1.0) == Approx(0.0));
    }
}

TEST_CASE("StrokeEngine::bezierCurve applies vector stroke parameters", "[StrokeEngine]")
{
    const QList<QPointF> points = { QPointF(0, 0), QPointF(10, 10) };
    const QList<qreal> pressures = { 0.5, 0.75 };

    VectorStrokeParameters parameters;
    parameters.width = 12;
    parameters.feather = 48;
    parameters.pressureEnabled = true;
    parameters.invisible = true;
    parameters.colorNumber = 3;

    const BezierCurve curve = StrokeEngine::bezierCurve(points, pressures, 1.0, parameters);

    REQUIRE(curve.getWidth() == Approx(12.0));
    REQUIRE(curve.getFeather() == Approx(48.0));
    REQUIRE(curve.getVariableWidth() == true);
    REQUIRE(curve.isInvisible() == true);
    REQUIRE(curve.getColorNumber() == 3);
    REQUIRE(curve.isFilled() == false);
    // The first point is stored as the origin, the rest are vertices.
    REQUIRE(curve.getOrigin() == QPointF(0, 0));
    REQUIRE(curve.getVertexSize() == 1);
    REQUIRE(curve.getVertex(0) == QPointF(10, 10));
}

TEST_CASE("StrokeProfiles expose the legacy tool defaults", "[StrokeProfile]")
{
    SECTION("Pencil") {
        const StrokeProfile& profile = StrokeProfiles::pencil();
        const StrokeToolProperties properties = propertiesFor(profile);
        REQUIRE(profile.toolType == PENCIL);
        REQUIRE(profile.name == std::string("pencil"));
        REQUIRE(properties.width() == Approx(4.0));
        REQUIRE(properties.feather() == Approx(50.0));
        REQUIRE(properties.pressureEnabled() == true);
        REQUIRE(properties.opacity() == Approx(100.0));
        REQUIRE(properties.flow() == Approx(100.0));
        REQUIRE(properties.spacing() == Approx(12.5));
        REQUIRE(profile.propertyUsed[StrokeToolProperties::WIDTH_VALUE].contains(Layer::BITMAP));
        REQUIRE_FALSE(profile.propertyUsed[StrokeToolProperties::WIDTH_VALUE].contains(Layer::VECTOR));
        REQUIRE(profile.propertyUsed[StrokeToolProperties::FILLCONTOUR_ENABLED].contains(Layer::VECTOR));
        REQUIRE(profile.propertyUsed[StrokeToolProperties::OPACITY_VALUE].contains(Layer::BITMAP));
        REQUIRE(profile.propertyUsed[StrokeToolProperties::FLOW_VALUE].contains(Layer::BITMAP));
        REQUIRE(profile.propertyUsed[StrokeToolProperties::SPACING_VALUE].contains(Layer::BITMAP));
    }

    SECTION("Pen") {
        const StrokeProfile& profile = StrokeProfiles::pen();
        const StrokeToolProperties properties = propertiesFor(profile);
        REQUIRE(profile.toolType == PEN);
        REQUIRE(properties.width() == Approx(12.0));
        REQUIRE(properties.pressureEnabled() == true);
        REQUIRE(properties.AntiAliasingEnabled() == true);
        REQUIRE(properties.tipType() == 0);
        REQUIRE(properties.pressureOpacityEnabled() == false);
        REQUIRE(properties.alwaysFeatherEnabled() == false);
        REQUIRE(properties.compositionMode() == 0);
        REQUIRE(properties.opacity() == Approx(100.0));
        REQUIRE(properties.flow() == Approx(100.0));
        REQUIRE(properties.spacing() == Approx(12.5));
        REQUIRE(profile.propertyUsed[StrokeToolProperties::WIDTH_VALUE].contains(Layer::VECTOR));
    }

    SECTION("Brush") {
        const StrokeProfile& profile = StrokeProfiles::brush();
        const StrokeToolProperties properties = propertiesFor(profile);
        REQUIRE(profile.toolType == BRUSH);
        REQUIRE(properties.width() == Approx(24.0));
        REQUIRE(properties.feather() == Approx(48.0));
        REQUIRE(properties.featherEnabled() == true);
        REQUIRE(properties.pressureEnabled() == true);
        REQUIRE(properties.tipType() == 1);
        REQUIRE(properties.pressureOpacityEnabled() == true);
        REQUIRE(properties.alwaysFeatherEnabled() == true);
        REQUIRE(properties.compositionMode() == 1);
        REQUIRE(properties.opacity() == Approx(100.0));
        REQUIRE(properties.flow() == Approx(100.0));
        REQUIRE(properties.spacing() == Approx(12.5));
        REQUIRE(profile.propertyUsed[StrokeToolProperties::OPACITY_VALUE].contains(Layer::BITMAP));
        REQUIRE(profile.propertyUsed[StrokeToolProperties::FLOW_VALUE].contains(Layer::BITMAP));
        REQUIRE(profile.propertyUsed[StrokeToolProperties::SPACING_VALUE].contains(Layer::BITMAP));
        REQUIRE(profile.propertyUsed[StrokeToolProperties::INVISIBILITY_ENABLED].contains(Layer::VECTOR));
    }

    SECTION("Eraser") {
        const StrokeProfile& profile = StrokeProfiles::eraser();
        const StrokeToolProperties properties = propertiesFor(profile);
        REQUIRE(profile.toolType == ERASER);
        REQUIRE(properties.width() == Approx(24.0));
        REQUIRE(properties.feather() == Approx(48.0));
        REQUIRE(properties.featherEnabled() == true);
        REQUIRE(properties.pressureEnabled() == true);
        REQUIRE(properties.AntiAliasingEnabled() == true);
        REQUIRE(properties.opacity() == Approx(100.0));
        REQUIRE(properties.flow() == Approx(100.0));
        REQUIRE(properties.spacing() == Approx(12.5));
        REQUIRE(profile.forcedColor == QColor(255, 255, 255, 255));
    }

    SECTION("Smudge") {
        const StrokeProfile& profile = StrokeProfiles::smudge();
        const StrokeToolProperties properties = propertiesFor(profile);
        REQUIRE(profile.toolType == SMUDGE);
        REQUIRE(profile.effect == StrokeEffect::BufferEffect);
        REQUIRE(properties.width() == Approx(24.0));
        REQUIRE(properties.feather() == Approx(48.0));
        REQUIRE(StrokeProfiles::forToolType(SMUDGE).id == StrokeProfileId::Smudge);
    }
}

TEST_CASE("StrokeEngine::styleFor reproduces the Pen and Brush legacy styles", "[StrokeEngine]")
{
    SECTION("Pen defaults match StrokeStyle::pen") {
        const StrokeProfile& profile = StrokeProfiles::pen();
        StrokeToolProperties properties = propertiesFor(profile);

        StrokeStyle style = StrokeEngine::styleFor(profile, properties);
        const StrokeStyle legacy = StrokeStyle::pen(true);
        REQUIRE(style.tip == legacy.tip);
        REQUIRE(style.antialiasing == legacy.antialiasing);
        REQUIRE(style.pressureAffectsSize == legacy.pressureAffectsSize);
        REQUIRE(style.pressureAffectsFlow == legacy.pressureAffectsFlow);
        REQUIRE(style.alwaysFeather == legacy.alwaysFeather);
        REQUIRE(style.compositionMode == legacy.compositionMode);

        properties.toolProperties().setBaseValue(StrokeToolProperties::ANTI_ALIASING_ENABLED, false);
        style = StrokeEngine::styleFor(profile, properties);
        REQUIRE(style.antialiasing == false);
    }

    SECTION("Brush defaults match StrokeStyle::brush") {
        const StrokeProfile& profile = StrokeProfiles::brush();
        const StrokeToolProperties properties = propertiesFor(profile);

        const StrokeStyle style = StrokeEngine::styleFor(profile, properties);
        const StrokeStyle legacy = StrokeStyle::brush();
        REQUIRE(style.tip == legacy.tip);
        REQUIRE(style.antialiasing == legacy.antialiasing);
        REQUIRE(style.pressureAffectsSize == legacy.pressureAffectsSize);
        REQUIRE(style.pressureAffectsFlow == legacy.pressureAffectsFlow);
        // El perfil Brush actual usa el multiplicador por defecto (1.0), a diferencia
        // del factory legacy StrokeStyle::brush() (0.5). Ver test_legacybrushbehavior.cpp.
        REQUIRE(style.pressureFlowScale == Approx(1.0));
        REQUIRE(style.alwaysFeather == legacy.alwaysFeather);
        REQUIRE(style.compositionMode == legacy.compositionMode);
    }

    SECTION("Property overrides drive the style") {
        const StrokeProfile& profile = StrokeProfiles::brush();
        StrokeToolProperties properties = propertiesFor(profile);
        properties.toolProperties().setBaseValue(StrokeToolProperties::TIP_TYPE, 0);
        properties.toolProperties().setBaseValue(StrokeToolProperties::PRESSURE_OPACITY_ENABLED, false);
        properties.toolProperties().setBaseValue(StrokeToolProperties::ALWAYS_FEATHER_ENABLED, false);
        properties.toolProperties().setBaseValue(StrokeToolProperties::COMPOSITION_MODE, 0);

        const StrokeStyle style = StrokeEngine::styleFor(profile, properties);
        REQUIRE(style.tip == StrokeStyle::Tip::SOLID);
        REQUIRE(style.pressureAffectsFlow == false);
        REQUIRE(style.alwaysFeather == false);
        REQUIRE(style.compositionMode == QPainter::CompositionMode_Source);
    }
}

TEST_CASE("StrokeEngine reproduces Pencil dabs and stepping", "[StrokeEngine]")
{
    const StrokeProfile& profile = StrokeProfiles::pencil();
    const StrokeToolProperties properties = propertiesFor(profile);
    const StrokeStyle style = StrokeEngine::styleFor(profile, properties);

    REQUIRE(style.tip == StrokeStyle::Tip::SOFT);
    REQUIRE(style.antialiasing == false);
    REQUIRE(style.pressureAffectsSize == true);
    REQUIRE(style.pressureAffectsFlow == true);
    REQUIRE(style.pressureFlowScale == Approx(0.5));
    REQUIRE(style.alwaysFeather == true);
    REQUIRE(style.compositionMode == QPainter::CompositionMode_SourceOver);

    StrokeParameters parameters = penParameters(20, 0.5);
    parameters.feather = 50;
    parameters.spacing = 0.125;
    const StrokeDab dab = StrokeEngine::dabAt(QPointF(3, 4), parameters, style);
    REQUIRE(dab.width == Approx(10.0));
    REQUIRE(dab.flow == Approx(0.25));
    REQUIRE(dab.opacity == Approx(1.0));
    REQUIRE(dab.feather == Approx(50.0));
    REQUIRE(dab.useFeather == true);
    REQUIRE(dab.antialiasing == false);
    REQUIRE(dab.compositionMode == QPainter::CompositionMode_SourceOver);

    SECTION("pressure disabled uses full width and flow") {
        const StrokeDab full = StrokeEngine::dabAt(QPointF(0, 0), parameters, withoutPressure(style));
        REQUIRE(full.width == Approx(20.0));
        REQUIRE(full.flow == Approx(1.0));
        REQUIRE(full.opacity == Approx(1.0));
        REQUIRE(full.useFeather == true);
    }

    SECTION("segment stepping matches the legacy pencil loop") {
        QPointF anchor(0, 0);
        const QVector<StrokeDab> dabs = StrokeEngine::segmentDabs(anchor, QPointF(10, 0), parameters, style);

        // width = 10, step = 1.25, distance = 10, steps = 8.
        REQUIRE(dabs.size() == 8);
        REQUIRE(dabs.first().point.x() == Approx(1.25));
        REQUIRE(dabs[1].point.x() - dabs[0].point.x() == Approx(1.25));
        REQUIRE(dabs.last().point.x() == Approx(10.0));
        REQUIRE(anchor == QPointF(10, 0));
    }
}

TEST_CASE("StrokeEngine reproduces Eraser dabs", "[StrokeEngine]")
{
    const StrokeProfile& profile = StrokeProfiles::eraser();
    const StrokeToolProperties properties = propertiesFor(profile);
    const StrokeStyle style = StrokeEngine::styleFor(profile, properties);

    REQUIRE(style.tip == StrokeStyle::Tip::SOFT);
    REQUIRE(style.antialiasing == true);
    REQUIRE(style.pressureAffectsSize == true);
    REQUIRE(style.pressureAffectsFlow == true);
    REQUIRE(style.pressureFlowScale == Approx(0.5));
    REQUIRE(style.alwaysFeather == false);
    REQUIRE(style.compositionMode == QPainter::CompositionMode_SourceOver);

    StrokeParameters parameters = penParameters(20, 0.5);
    parameters.feather = 48;

    SECTION("feather follows the toggle") {
        parameters.featherEnabled = false;
        StrokeDab dab = StrokeEngine::dabAt(QPointF(1, 1), parameters, style);
        REQUIRE(dab.width == Approx(10.0));
        REQUIRE(dab.flow == Approx(0.25));
        REQUIRE(dab.opacity == Approx(1.0));
        REQUIRE(dab.useFeather == false);
        REQUIRE(dab.compositionMode == QPainter::CompositionMode_SourceOver);

        parameters.featherEnabled = true;
        dab = StrokeEngine::dabAt(QPointF(1, 1), parameters, style);
        REQUIRE(dab.useFeather == true);
        REQUIRE(dab.feather == Approx(48.0));
    }

    SECTION("antialiasing follows the setting") {
        StrokeToolProperties noAA = properties;
        noAA.toolProperties().setBaseValue(StrokeToolProperties::ANTI_ALIASING_ENABLED, false);
        const StrokeStyle noAAStyle = StrokeEngine::styleFor(profile, noAA);
        REQUIRE(noAAStyle.antialiasing == false);
        REQUIRE(StrokeEngine::dabAt(QPointF(0, 0), parameters, noAAStyle).antialiasing == false);
    }
}
