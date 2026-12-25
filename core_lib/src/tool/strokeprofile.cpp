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

#include "strokeprofile.h"

namespace
{
// Ranges used by the legacy tools for width and feather.
const qreal kWidthMin = 1.0;
const qreal kWidthMax = 200.0;
const qreal kFeatherMin = 1.0;
const qreal kFeatherMax = 99.0;

StrokeProfile makePencilProfile()
{
    StrokeProfile profile;
    profile.id = StrokeProfileId::Pencil;
    profile.toolType = PENCIL;
    profile.name = "pencil";
    profile.effect = StrokeEffect::Paint;

    // Pencil always paints a soft, feathered dab without antialiasing and
    // composites with SourceOver. Pressure drives size and flow separately.
    profile.style.tip = StrokeStyle::Tip::SOFT;
    profile.style.antialiasing = false;
    profile.style.pressureAffectsSize = true;
    profile.style.pressureAffectsFlow = true;
    profile.style.pressureFlowScale = 0.5;
    profile.style.alwaysFeather = true;
    profile.style.compositionMode = QPainter::CompositionMode_SourceOver;
    profile.pressureSizeFromSettings = true;
    profile.pressureOpacityFromSettings = true;

    profile.propertyUsed[StrokeToolProperties::WIDTH_VALUE] = { Layer::BITMAP };
    profile.propertyUsed[StrokeToolProperties::PRESSURE_ENABLED] = { Layer::BITMAP };
    profile.propertyUsed[StrokeToolProperties::PRESSURE_OPACITY_ENABLED] = { Layer::BITMAP };
    profile.propertyUsed[StrokeToolProperties::FILLCONTOUR_ENABLED] = { Layer::VECTOR };
    profile.propertyUsed[StrokeToolProperties::STABILIZATION_VALUE] = { Layer::BITMAP, Layer::VECTOR };
    profile.propertyUsed[StrokeToolProperties::OPACITY_VALUE] = { Layer::BITMAP };
    profile.propertyUsed[StrokeToolProperties::FLOW_VALUE] = { Layer::BITMAP };
    profile.propertyUsed[StrokeToolProperties::SPACING_VALUE] = { Layer::BITMAP };

    profile.propertyInfo[StrokeToolProperties::WIDTH_VALUE] = PropertyInfo(kWidthMin, kWidthMax, 4.0);
    profile.propertyInfo[StrokeToolProperties::FEATHER_VALUE] = PropertyInfo(kFeatherMin, kFeatherMax, 50.0);
    profile.propertyInfo[StrokeToolProperties::PRESSURE_ENABLED] = PropertyInfo(true);
    profile.propertyInfo[StrokeToolProperties::PRESSURE_OPACITY_ENABLED] = PropertyInfo(true);
    profile.propertyInfo[StrokeToolProperties::OPACITY_VALUE] = PropertyInfo(1.0, 100.0, 100.0);
    profile.propertyInfo[StrokeToolProperties::FLOW_VALUE] = PropertyInfo(1.0, 100.0, 100.0);
    profile.propertyInfo[StrokeToolProperties::SPACING_VALUE] = PropertyInfo(1.0, 100.0, 12.5);
    profile.propertyInfo[StrokeToolProperties::FEATHER_ENABLED] = PropertyInfo(false);
    profile.propertyInfo[StrokeToolProperties::STABILIZATION_VALUE] = PropertyInfo(StabilizationLevel::NONE, StabilizationLevel::STRONG, StabilizationLevel::STRONG);
    profile.propertyInfo[StrokeToolProperties::FILLCONTOUR_ENABLED] = PropertyInfo(false);

    return profile;
}

StrokeProfile makePenProfile()
{
    StrokeProfile profile;
    profile.id = StrokeProfileId::Pen;
    profile.toolType = PEN;
    profile.name = "pen";
    profile.effect = StrokeEffect::Paint;

    profile.tipFromSettings = true;
    profile.antialiasingFromSettings = true;
    profile.pressureSizeFromSettings = true;
    profile.pressureOpacityFromSettings = true;
    profile.alwaysFeatherFromSettings = true;
    profile.compositionFromSettings = true;

    profile.propertyUsed[StrokeToolProperties::WIDTH_VALUE] = { Layer::BITMAP, Layer::VECTOR };
    profile.propertyUsed[StrokeToolProperties::PRESSURE_ENABLED] = { Layer::BITMAP, Layer::VECTOR };
    profile.propertyUsed[StrokeToolProperties::OPACITY_VALUE] = { Layer::BITMAP };
    profile.propertyUsed[StrokeToolProperties::FLOW_VALUE] = { Layer::BITMAP };
    profile.propertyUsed[StrokeToolProperties::SPACING_VALUE] = { Layer::BITMAP };
    profile.propertyUsed[StrokeToolProperties::ANTI_ALIASING_ENABLED] = { Layer::BITMAP };
    profile.propertyUsed[StrokeToolProperties::STABILIZATION_VALUE] = { Layer::BITMAP, Layer::VECTOR };
    profile.propertyUsed[StrokeToolProperties::TIP_TYPE] = { Layer::BITMAP };
    profile.propertyUsed[StrokeToolProperties::PRESSURE_OPACITY_ENABLED] = { Layer::BITMAP };
    profile.propertyUsed[StrokeToolProperties::ALWAYS_FEATHER_ENABLED] = { Layer::BITMAP };
    profile.propertyUsed[StrokeToolProperties::COMPOSITION_MODE] = { Layer::BITMAP };

    profile.propertyInfo[StrokeToolProperties::WIDTH_VALUE] = PropertyInfo(kWidthMin, kWidthMax, 12.0);
    profile.propertyInfo[StrokeToolProperties::PRESSURE_ENABLED] = PropertyInfo(true);
    profile.propertyInfo[StrokeToolProperties::ANTI_ALIASING_ENABLED] = PropertyInfo(true);
    profile.propertyInfo[StrokeToolProperties::STABILIZATION_VALUE] = PropertyInfo(StabilizationLevel::NONE, StabilizationLevel::STRONG, StabilizationLevel::STRONG);
    profile.propertyInfo[StrokeToolProperties::TIP_TYPE] = PropertyInfo(0, 1, 0);
    profile.propertyInfo[StrokeToolProperties::PRESSURE_OPACITY_ENABLED] = PropertyInfo(false);
    profile.propertyInfo[StrokeToolProperties::ALWAYS_FEATHER_ENABLED] = PropertyInfo(false);
    profile.propertyInfo[StrokeToolProperties::COMPOSITION_MODE] = PropertyInfo(0, 1, 0);
    profile.propertyInfo[StrokeToolProperties::OPACITY_VALUE] = PropertyInfo(1.0, 100.0, 100.0);
    profile.propertyInfo[StrokeToolProperties::FLOW_VALUE] = PropertyInfo(1.0, 100.0, 100.0);
    profile.propertyInfo[StrokeToolProperties::SPACING_VALUE] = PropertyInfo(1.0, 100.0, 12.5);

    return profile;
}

StrokeProfile makeBrushProfile()
{
    StrokeProfile profile;
    profile.id = StrokeProfileId::Brush;
    profile.toolType = BRUSH;
    profile.name = "brush";
    profile.effect = StrokeEffect::Paint;

    profile.tipFromSettings = true;
    profile.antialiasingFromSettings = true;
    profile.pressureSizeFromSettings = true;
    profile.pressureOpacityFromSettings = true;
    profile.spacingPressureFromSettings = true;
    profile.alwaysFeatherFromSettings = true;
    profile.compositionFromSettings = true;
    profile.textureFromSettings = true;

    profile.propertyUsed[StrokeToolProperties::WIDTH_VALUE] = { Layer::BITMAP, Layer::VECTOR };
    profile.propertyUsed[StrokeToolProperties::FEATHER_VALUE] = { Layer::BITMAP };
    profile.propertyUsed[StrokeToolProperties::TEXTURE_MODE] = { Layer::BITMAP };
    profile.propertyUsed[StrokeToolProperties::TEXTURE_SCALE] = { Layer::BITMAP };
    profile.propertyUsed[StrokeToolProperties::TEXTURE_STRENGTH] = { Layer::BITMAP };
    profile.propertyUsed[StrokeToolProperties::OPACITY_VALUE] = { Layer::BITMAP };
    profile.propertyUsed[StrokeToolProperties::FLOW_VALUE] = { Layer::BITMAP };
    profile.propertyUsed[StrokeToolProperties::SPACING_VALUE] = { Layer::BITMAP };
    profile.propertyUsed[StrokeToolProperties::PRESSURE_ENABLED] = { Layer::BITMAP, Layer::VECTOR };
    profile.propertyUsed[StrokeToolProperties::INVISIBILITY_ENABLED] = { Layer::VECTOR };
    profile.propertyUsed[StrokeToolProperties::STABILIZATION_VALUE] = { Layer::BITMAP, Layer::VECTOR };
    profile.propertyUsed[StrokeToolProperties::ANTI_ALIASING_ENABLED] = { Layer::BITMAP };
    profile.propertyUsed[StrokeToolProperties::TIP_TYPE] = { Layer::BITMAP };
    profile.propertyUsed[StrokeToolProperties::PRESSURE_OPACITY_ENABLED] = { Layer::BITMAP };
    profile.propertyUsed[StrokeToolProperties::ALWAYS_FEATHER_ENABLED] = { Layer::BITMAP };
    profile.propertyUsed[StrokeToolProperties::COMPOSITION_MODE] = { Layer::BITMAP };

    profile.propertyInfo[StrokeToolProperties::WIDTH_VALUE] = PropertyInfo(kWidthMin, kWidthMax, 24.0);
    profile.propertyInfo[StrokeToolProperties::FEATHER_VALUE] = PropertyInfo(kFeatherMin, kFeatherMax, 48.0);
    profile.propertyInfo[StrokeToolProperties::FEATHER_ENABLED] = PropertyInfo(true);
    profile.propertyInfo[StrokeToolProperties::TEXTURE_MODE] = PropertyInfo(0, 2, 0);
    profile.propertyInfo[StrokeToolProperties::TEXTURE_SCALE] = PropertyInfo(10.0, 300.0, 100.0);
    profile.propertyInfo[StrokeToolProperties::TEXTURE_STRENGTH] = PropertyInfo(0.0, 100.0, 100.0);
    profile.propertyInfo[StrokeToolProperties::PRESSURE_ENABLED] = PropertyInfo(true);
    profile.propertyInfo[StrokeToolProperties::INVISIBILITY_ENABLED] = PropertyInfo(false);
    profile.propertyInfo[StrokeToolProperties::STABILIZATION_VALUE] = PropertyInfo(StabilizationLevel::NONE, StabilizationLevel::STRONG, StabilizationLevel::STRONG);
    profile.propertyInfo[StrokeToolProperties::ANTI_ALIASING_ENABLED] = PropertyInfo(false);
    profile.propertyInfo[StrokeToolProperties::TIP_TYPE] = PropertyInfo(0, 1, 1);
    profile.propertyInfo[StrokeToolProperties::PRESSURE_OPACITY_ENABLED] = PropertyInfo(true);
    profile.propertyInfo[StrokeToolProperties::ALWAYS_FEATHER_ENABLED] = PropertyInfo(true);
    profile.propertyInfo[StrokeToolProperties::COMPOSITION_MODE] = PropertyInfo(0, 1, 1);
    profile.propertyInfo[StrokeToolProperties::OPACITY_VALUE] = PropertyInfo(1.0, 100.0, 100.0);
    profile.propertyInfo[StrokeToolProperties::FLOW_VALUE] = PropertyInfo(1.0, 100.0, 100.0);
    profile.propertyInfo[StrokeToolProperties::SPACING_VALUE] = PropertyInfo(1.0, 300.0, 12.5);

    return profile;
}

StrokeProfile makeEraserProfile()
{
    StrokeProfile profile;
    profile.id = StrokeProfileId::Eraser;
    profile.toolType = ERASER;
    profile.name = "eraser";
    profile.effect = StrokeEffect::Paint;

    // Eraser paints white over the bitmap using a soft tip. It always feathers
    // when the feather toggle is on. Pressure drives size and flow separately.
    profile.style.tip = StrokeStyle::Tip::SOFT;
    profile.style.antialiasing = true;
    profile.style.pressureAffectsSize = true;
    profile.style.pressureAffectsFlow = true;
    profile.style.pressureFlowScale = 0.5;
    profile.style.alwaysFeather = false;
    profile.style.compositionMode = QPainter::CompositionMode_SourceOver;
    profile.antialiasingFromSettings = true;
    profile.pressureSizeFromSettings = true;
    profile.pressureOpacityFromSettings = true;
    profile.forcedColor = QColor(255, 255, 255, 255);

    profile.propertyUsed[StrokeToolProperties::WIDTH_VALUE] = { Layer::BITMAP, Layer::VECTOR };
    profile.propertyUsed[StrokeToolProperties::FEATHER_VALUE] = { Layer::BITMAP };
    profile.propertyUsed[StrokeToolProperties::FEATHER_ENABLED] = { Layer::BITMAP };
    profile.propertyUsed[StrokeToolProperties::PRESSURE_ENABLED] = { Layer::BITMAP, Layer::VECTOR };
    profile.propertyUsed[StrokeToolProperties::PRESSURE_OPACITY_ENABLED] = { Layer::BITMAP };
    profile.propertyUsed[StrokeToolProperties::STABILIZATION_VALUE] = { Layer::BITMAP, Layer::VECTOR };
    profile.propertyUsed[StrokeToolProperties::ANTI_ALIASING_ENABLED] = { Layer::BITMAP };
    profile.propertyUsed[StrokeToolProperties::OPACITY_VALUE] = { Layer::BITMAP };
    profile.propertyUsed[StrokeToolProperties::FLOW_VALUE] = { Layer::BITMAP };
    profile.propertyUsed[StrokeToolProperties::SPACING_VALUE] = { Layer::BITMAP };

    profile.propertyInfo[StrokeToolProperties::WIDTH_VALUE] = PropertyInfo(kWidthMin, kWidthMax, 24.0);
    profile.propertyInfo[StrokeToolProperties::FEATHER_VALUE] = PropertyInfo(kFeatherMin, kFeatherMax, 48.0);
    profile.propertyInfo[StrokeToolProperties::FEATHER_ENABLED] = PropertyInfo(true);
    profile.propertyInfo[StrokeToolProperties::PRESSURE_ENABLED] = PropertyInfo(true);
    profile.propertyInfo[StrokeToolProperties::PRESSURE_OPACITY_ENABLED] = PropertyInfo(true);
    profile.propertyInfo[StrokeToolProperties::OPACITY_VALUE] = PropertyInfo(1.0, 100.0, 100.0);
    profile.propertyInfo[StrokeToolProperties::FLOW_VALUE] = PropertyInfo(1.0, 100.0, 100.0);
    profile.propertyInfo[StrokeToolProperties::SPACING_VALUE] = PropertyInfo(1.0, 100.0, 12.5);
    profile.propertyInfo[StrokeToolProperties::STABILIZATION_VALUE] = PropertyInfo(StabilizationLevel::NONE, StabilizationLevel::STRONG, StabilizationLevel::NONE);
    profile.propertyInfo[StrokeToolProperties::ANTI_ALIASING_ENABLED] = PropertyInfo(true);

    return profile;
}

StrokeProfile makeSmudgeProfile()
{
    StrokeProfile profile;
    profile.id = StrokeProfileId::Smudge;
    profile.toolType = SMUDGE;
    profile.name = "smudge";
    profile.effect = StrokeEffect::BufferEffect;

    profile.propertyUsed[StrokeToolProperties::WIDTH_VALUE] = { Layer::BITMAP };
    profile.propertyUsed[StrokeToolProperties::FEATHER_VALUE] = { Layer::BITMAP };

    profile.propertyInfo[StrokeToolProperties::WIDTH_VALUE] = PropertyInfo(kWidthMin, kWidthMax, 24.0);
    profile.propertyInfo[StrokeToolProperties::FEATHER_VALUE] = PropertyInfo(kFeatherMin, kFeatherMax, 48.0);

    return profile;
}
}

namespace StrokeProfiles
{
const StrokeProfile& pencil()
{
    static const StrokeProfile profile = makePencilProfile();
    return profile;
}

const StrokeProfile& pen()
{
    static const StrokeProfile profile = makePenProfile();
    return profile;
}

const StrokeProfile& brush()
{
    static const StrokeProfile profile = makeBrushProfile();
    return profile;
}

const StrokeProfile& eraser()
{
    static const StrokeProfile profile = makeEraserProfile();
    return profile;
}

const StrokeProfile& smudge()
{
    static const StrokeProfile profile = makeSmudgeProfile();
    return profile;
}

const StrokeProfile& forToolType(ToolType type)
{
    switch (type)
    {
    case PENCIL: return pencil();
    case PEN:    return pen();
    case BRUSH:  return brush();
    case ERASER: return eraser();
    case SMUDGE: return smudge();
    default:     return pen();
    }
}
}
